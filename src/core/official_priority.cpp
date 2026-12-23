#include "s100/official_priority.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace s100 {

namespace {

std::string trim_ascii(const std::string& s) {
  std::size_t start = 0;
  while (start < s.size() &&
         (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
    ++start;
  }
  std::size_t end = s.size();
  while (end > start &&
         (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
    --end;
  }
  return s.substr(start, end - start);
}

std::string to_lower_ascii(std::string s) {
  for (char& ch : s) {
    if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
  }
  return s;
}

std::string to_upper_ascii(std::string s) {
  for (char& ch : s) {
    if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
  }
  return s;
}

bool is_ascii_alpha(char ch) {
  return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
}

bool is_ascii_digit(char ch) {
  return ch >= '0' && ch <= '9';
}

bool is_ascii_alnum(char ch) {
  return is_ascii_alpha(ch) || is_ascii_digit(ch);
}

bool parse_uint64_strict(const std::string& s, std::uint64_t* out) {
  const std::string t = trim_ascii(s);
  if (t.empty()) return false;
  std::uint64_t v = 0;
  for (char ch : t) {
    if (!is_ascii_digit(ch)) return false;
    const std::uint64_t d = static_cast<std::uint64_t>(ch - '0');
    if (v > (UINT64_MAX - d) / 10) return false;
    v = v * 10 + d;
  }
  *out = v;
  return true;
}

bool parse_int_strict(const std::string& s, int* out) {
  const std::string t = trim_ascii(s);
  if (t.empty()) return false;
  try {
    std::size_t pos = 0;
    const int v = std::stoi(t, &pos, 10);
    if (pos != t.size()) return false;
    *out = v;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_bool_strict(const std::string& s, bool* out) {
  const std::string low = to_lower_ascii(trim_ascii(s));
  if (low == "true" || low == "1" || low == "yes" || low == "on") {
    *out = true;
    return true;
  }
  if (low == "false" || low == "0" || low == "no" || low == "off") {
    *out = false;
    return true;
  }
  return false;
}

bool is_catalogue_kind(SignedResourceKind k) {
  return k == SignedResourceKind::FeatureCatalogue || k == SignedResourceKind::PortrayalCatalogue;
}

const char* verdict_str(OfficialTrustVerdict v) {
  switch (v) {
    case OfficialTrustVerdict::Official: return "OFFICIAL";
    case OfficialTrustVerdict::NonOfficial: return "NON_OFFICIAL";
    case OfficialTrustVerdict::RejectedUnsigned: return "REJECTED_UNSIGNED";
    case OfficialTrustVerdict::RejectedCatalogueAuthority: return "REJECTED_CATALOGUE_AUTHORITY";
  }
  return "REJECTED_UNSIGNED";
}

const char* kind_str(SignedResourceKind k) {
  switch (k) {
    case SignedResourceKind::Dataset: return "Dataset";
    case SignedResourceKind::SupportResource: return "Support";
    case SignedResourceKind::S128Dataset: return "S-128";
    case SignedResourceKind::FeatureCatalogue: return "FC";
    case SignedResourceKind::PortrayalCatalogue: return "PC";
  }
  return "Dataset";
}

const char* radar_placement_str(RadarPlacement p) {
  switch (p) {
    case RadarPlacement::RadarOff: return "RADAR_OFF";
    case RadarPlacement::BelowRadar: return "BELOW_RADAR";
    case RadarPlacement::RadarPlane: return "RADAR_PLANE";
    case RadarPlacement::AboveRadar: return "ABOVE_RADAR";
    case RadarPlacement::BelowRadarElevated: return "BELOW_RADAR_ELEVATED";
  }
  return "RADAR_OFF";
}

RadarPlacement compute_radar_placement(const PriorityLayerSpec& layer,
                                       const OfficialPriorityConfig& cfg) {
  if (!cfg.radar_overlay) return RadarPlacement::RadarOff;
  const int rank = static_cast<int>(layer.priority_layer);
  if (cfg.radar_priority_override) {
    if (layer.priority_layer == PriorityLayerRank::EcdisAlerts) {
      return RadarPlacement::AboveRadar;
    }
    if (layer.priority_layer == PriorityLayerRank::RadarAndAis) {
      return RadarPlacement::RadarPlane;
    }
    return RadarPlacement::BelowRadarElevated;
  }
  if (layer.pc_plane_order.has_value()) {
    const int ord = *layer.pc_plane_order;
    if (ord < 0) return RadarPlacement::BelowRadar;
    if (ord > 0) return RadarPlacement::AboveRadar;
    // ord == 0: classify by priority rank
  }
  if (rank >= 1 && rank <= 6) return RadarPlacement::AboveRadar;
  if (rank == 7) return RadarPlacement::RadarPlane;
  return RadarPlacement::BelowRadar;
}

}  // namespace

IhoMrnParts parse_iho_mrn(const std::string& cn) {
  IhoMrnParts out;
  const std::string t = trim_ascii(cn);
  const std::string prefix = "urn:mrn:iho:";
  if (t.size() <= prefix.size()) return out;
  if (to_lower_ascii(t.substr(0, prefix.size())) != prefix) return out;
  const std::string rest = t.substr(prefix.size());
  const std::size_t colon = rest.find(':');
  if (colon == std::string::npos) return out;
  // Must not have extra colons
  if (rest.find(':', colon + 1) != std::string::npos) return out;
  const std::string alpha = rest.substr(0, colon);
  const std::string digits = rest.substr(colon + 1);
  if (alpha.empty() || digits.empty()) return out;
  for (char ch : alpha) {
    if (!is_ascii_alnum(ch)) return out;
  }
  std::uint64_t val = 0;
  if (!parse_uint64_strict(digits, &val)) return out;
  out.valid = true;
  out.alpha_code = alpha;
  out.integer_code = digits;
  out.integer_value = val;
  return out;
}

ResourceTrustAssessment evaluate_resource_trust(const SignedResourceSpec& spec,
                                                bool remove_non_official) {
  ResourceTrustAssessment out;
  out.spec = spec;
  const bool is_cat = is_catalogue_kind(spec.kind);

  auto mark_non_official = [&](NonOfficialReason reason, const std::string& detail) {
    out.verdict = OfficialTrustVerdict::NonOfficial;
    out.reason = reason;
    out.reason_detail = detail;
    out.chcrid01_required = true;
    out.point_symbol = "CHCRID01";
    out.line_style = "CHCRID01";
    out.provenance_tag = spec.is_manual_update ? "ManualUpdate" : "NonOfficialChartData";
    out.removed_by_filter = remove_non_official;
  };

  auto mark_rejected = [&](OfficialTrustVerdict v, NonOfficialReason reason, const std::string& detail) {
    out.verdict = v;
    out.reason = reason;
    out.reason_detail = detail;
    out.chcrid01_required = false;
    out.provenance_tag = "Rejected";
    out.removed_by_filter = false;
  };

  // 1. Mandatory digital signature
  if (!spec.signed_present) {
    mark_rejected(OfficialTrustVerdict::RejectedUnsigned, NonOfficialReason::Unsigned,
                  "Digital signature is missing (mandatory per S-98 §9.1.1)");
    return out;
  }

  // 2. Mandatory X.509 subject fields: C (2 ASCII letters), ST, O, CN
  const std::string c = trim_ascii(spec.cert_c);
  const std::string st = to_upper_ascii(trim_ascii(spec.cert_st));
  const std::string o = trim_ascii(spec.cert_o);
  const std::string cn = trim_ascii(spec.cert_cn);
  const bool c_ok = (c.size() == 2 && is_ascii_alpha(c[0]) && is_ascii_alpha(c[1]));
  if (!c_ok || st.empty() || o.empty() || cn.empty()) {
    if (is_cat) {
      mark_rejected(OfficialTrustVerdict::RejectedCatalogueAuthority,
                    NonOfficialReason::MissingMandatoryField,
                    "Catalogue certificate missing mandatory X.509 field (C/ST/O/CN)");
    } else {
      mark_non_official(NonOfficialReason::MissingMandatoryField,
                        "Certificate missing mandatory X.509 field (C/ST/O/CN)");
    }
    return out;
  }

  // 3. IHO MRN parsing
  out.parsed_mrn = parse_iho_mrn(cn);
  if (!out.parsed_mrn.valid) {
    if (is_cat) {
      mark_rejected(OfficialTrustVerdict::RejectedCatalogueAuthority,
                    NonOfficialReason::InvalidMrn,
                    "Catalogue CN is not a valid IHO MRN (urn:mrn:iho:<alpha>:<int>)");
    } else {
      mark_non_official(NonOfficialReason::InvalidMrn,
                        "Certificate CN is not a valid IHO MRN (urn:mrn:iho:<alpha>:<int>)");
    }
    return out;
  }

  // 4. Catalogue authority check (FC/PC MUST be SCHEME_ADMINISTRATOR)
  if (is_cat) {
    if (st != "SCHEME_ADMINISTRATOR") {
      mark_rejected(OfficialTrustVerdict::RejectedCatalogueAuthority,
                    NonOfficialReason::NonSchemeAdminCatalogue,
                    "Catalogue ST role '" + st + "' is not SCHEME_ADMINISTRATOR");
      return out;
    }
    out.verdict = OfficialTrustVerdict::Official;
    out.reason = NonOfficialReason::None;
    out.reason_detail = "Official catalogue signed by SCHEME_ADMINISTRATOR";
    out.provenance_tag = "OfficialData";
    return out;
  }

  // 5. Producer code consistency with dataset / CATALOG.XML (when provided)
  auto check_producer_pair = [&](const std::string& p_alpha, const std::string& p_int,
                                 const char* src_name) -> bool {
    const std::string pa = trim_ascii(p_alpha);
    const std::string pi = trim_ascii(p_int);
    if (!pa.empty() && to_upper_ascii(pa) != to_upper_ascii(out.parsed_mrn.alpha_code)) {
      mark_non_official(NonOfficialReason::ProducerCodeMismatch,
                        std::string(src_name) + " alpha code '" + pa + "' != CN MRN '" +
                            out.parsed_mrn.alpha_code + "'");
      return false;
    }
    if (!pi.empty()) {
      std::uint64_t pval = 0;
      if (!parse_uint64_strict(pi, &pval) || pval != out.parsed_mrn.integer_value) {
        mark_non_official(NonOfficialReason::ProducerCodeMismatch,
                          std::string(src_name) + " integer code '" + pi + "' != CN MRN '" +
                              out.parsed_mrn.integer_code + "'");
        return false;
      }
    }
    return true;
  };
  if (!check_producer_pair(spec.dataset_producer_alpha, spec.dataset_producer_int, "Dataset")) {
    return out;
  }
  if (!check_producer_pair(spec.catalog_producer_alpha, spec.catalog_producer_int, "CATALOG.XML")) {
    return out;
  }

  // 6. ST Role matrix for Dataset / SupportResource / S128Dataset
  if (st == "DATA_PRODUCER" || st == "DATA_AGGREGATOR") {
    out.verdict = OfficialTrustVerdict::Official;
    out.reason = NonOfficialReason::None;
    out.reason_detail = "Official data signed by " + st;
    out.provenance_tag = "OfficialData";
    return out;
  }
  if (st == "AGGREGATOR" && spec.kind == SignedResourceKind::S128Dataset) {
    out.verdict = OfficialTrustVerdict::Official;
    out.reason = NonOfficialReason::None;
    out.reason_detail = "Official S-128 dataset signed by AGGREGATOR";
    out.provenance_tag = "OfficialData";
    return out;
  }
  if (st == "OTHER_DATA_PRODUCER") {
    mark_non_official(NonOfficialReason::OtherDataProducer,
                      "Signed by OTHER_DATA_PRODUCER (Non-Official per S-98 §9.1.1)");
    return out;
  }

  mark_non_official(NonOfficialReason::UnknownRole,
                    "ST role '" + st + "' is not authorized as Official for " + kind_str(spec.kind));
  return out;
}

OfficialPriorityReport evaluate_official_priority(const OfficialPriorityScenario& scenario) {
  OfficialPriorityReport report;
  report.config = scenario.config;

  // 1. Evaluate resources
  for (const auto& r : scenario.resources) {
    auto a = evaluate_resource_trust(r, scenario.config.remove_non_official);
    if (a.verdict == OfficialTrustVerdict::Official) {
      ++report.official_count;
    } else if (a.verdict == OfficialTrustVerdict::NonOfficial) {
      ++report.non_official_count;
      if (a.removed_by_filter) {
        ++report.removed_non_official_resource_count;
      }
    } else {
      ++report.rejected_count;
    }
    report.resource_assessments.push_back(std::move(a));
  }

  // 2. Filter layers when remove_non_official == true
  std::vector<PriorityLayerSpec> active_layers;
  for (const auto& l : scenario.layers) {
    if (scenario.config.remove_non_official && l.is_non_official) {
      report.removed_non_official_layer_ids.push_back(l.id);
      continue;
    }
    active_layers.push_back(l);
  }

  // 3. Detect priority inversions on requested_draw_z among active layers
  for (std::size_t i = 0; i < active_layers.size(); ++i) {
    for (std::size_t j = 0; j < active_layers.size(); ++j) {
      if (i == j) continue;
      const auto& a = active_layers[i];
      const auto& b = active_layers[j];
      // Lower priority (larger numeric rank) drawn on top of higher priority (smaller numeric rank)
      if (static_cast<int>(a.priority_layer) > static_cast<int>(b.priority_layer) &&
          a.requested_draw_z > b.requested_draw_z) {
        PriorityInversionViolation v;
        v.obscuring_layer_id = a.id;
        v.obscuring_rank = a.priority_layer;
        v.obscured_layer_id = b.id;
        v.obscured_rank = b.priority_layer;
        v.detail = "Layer '" + a.id + "' (P" + std::to_string(static_cast<int>(a.priority_layer)) +
                   ", z=" + std::to_string(a.requested_draw_z) + ") obscures '" + b.id + "' (P" +
                   std::to_string(static_cast<int>(b.priority_layer)) + ", z=" +
                   std::to_string(b.requested_draw_z) + ")";
        report.inversions.push_back(std::move(v));
      }
    }
  }

  // 4. Canonical bottom-to-top priority stack (9 -> 1, then pc_plane_order asc, then id asc)
  std::sort(active_layers.begin(), active_layers.end(),
            [](const PriorityLayerSpec& lhs, const PriorityLayerSpec& rhs) {
              const int lr = static_cast<int>(lhs.priority_layer);
              const int rr = static_cast<int>(rhs.priority_layer);
              if (lr != rr) return lr > rr;  // 9 at bottom (index 0), 1 at top
              const int lo = lhs.pc_plane_order.value_or(0);
              const int ro = rhs.pc_plane_order.value_or(0);
              if (lo != ro) return lo < ro;
              return lhs.id < rhs.id;
            });

  for (std::size_t idx = 0; idx < active_layers.size(); ++idx) {
    PriorityLayerPlacement pl;
    pl.spec = active_layers[idx];
    pl.canonical_draw_index = static_cast<int>(idx);
    pl.radar_placement = compute_radar_placement(active_layers[idx], scenario.config);
    report.canonical_draw_stack.push_back(std::move(pl));
  }

  // 5. Additional notes (Mariner -> Orange, Manufacturer -> Yellow)
  for (const auto& n : scenario.notes) {
    AdditionalNoteAssessment na;
    na.spec = n;
    na.color_name = (n.origin == NoteOrigin::Mariner) ? "Orange" : "Yellow";
    report.note_assessments.push_back(std::move(na));
  }

  return report;
}

bool parse_official_priority_spec_text(const std::string& text,
                                       OfficialPriorityScenario* out,
                                       std::string* error) {
  if (!out) {
    if (error) *error = "output pointer is null";
    return false;
  }
  OfficialPriorityScenario sc;
  std::istringstream iss(text);
  std::string line;
  std::string section;
  int line_no = 0;

  SignedResourceSpec cur_res;
  bool in_res = false;
  bool res_has_kind = false;

  PriorityLayerSpec cur_layer;
  bool in_layer = false;
  bool layer_has_prio = false;

  AdditionalNoteSpec cur_note;
  bool in_note = false;
  bool note_has_origin = false;

  auto flush = [&]() -> bool {
    if (in_res) {
      if (trim_ascii(cur_res.id).empty() || trim_ascii(cur_res.product).empty() || !res_has_kind) {
        if (error) *error = "[resource] missing required id/product/kind";
        return false;
      }
      sc.resources.push_back(std::move(cur_res));
      cur_res = SignedResourceSpec{};
      in_res = false;
      res_has_kind = false;
    }
    if (in_layer) {
      if (trim_ascii(cur_layer.id).empty() || !layer_has_prio) {
        if (error) *error = "[layer] missing required id/priority";
        return false;
      }
      if (cur_layer.label.empty()) cur_layer.label = cur_layer.id;
      sc.layers.push_back(std::move(cur_layer));
      cur_layer = PriorityLayerSpec{};
      in_layer = false;
      layer_has_prio = false;
    }
    if (in_note) {
      if (trim_ascii(cur_note.id).empty() || !note_has_origin) {
        if (error) *error = "[note] missing required id/origin";
        return false;
      }
      sc.notes.push_back(std::move(cur_note));
      cur_note = AdditionalNoteSpec{};
      in_note = false;
      note_has_origin = false;
    }
    return true;
  };

  while (std::getline(iss, line)) {
    ++line_no;
    if (line_no == 1 && line.size() >= 3 &&
        static_cast<unsigned char>(line[0]) == 0xEF &&
        static_cast<unsigned char>(line[1]) == 0xBB &&
        static_cast<unsigned char>(line[2]) == 0xBF) {
      line.erase(0, 3);
    }
    const std::string trimmed = trim_ascii(line);
    if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == ';') continue;

    if (trimmed.front() == '[' && trimmed.back() == ']') {
      if (!flush()) return false;
      section = to_lower_ascii(trim_ascii(trimmed.substr(1, trimmed.size() - 2)));
      if (section == "config") {
        continue;
      } else if (section == "resource") {
        in_res = true;
        cur_res = SignedResourceSpec{};
        res_has_kind = false;
        continue;
      } else if (section == "layer") {
        in_layer = true;
        cur_layer = PriorityLayerSpec{};
        layer_has_prio = false;
        continue;
      } else if (section == "note") {
        in_note = true;
        cur_note = AdditionalNoteSpec{};
        note_has_origin = false;
        continue;
      } else {
        if (error) *error = "unknown section '[" + section + "]' at line " + std::to_string(line_no);
        return false;
      }
    }

    const std::size_t eq = trimmed.find('=');
    if (eq == std::string::npos) {
      if (error) *error = "malformed key=value at line " + std::to_string(line_no);
      return false;
    }
    const std::string key = to_lower_ascii(trim_ascii(trimmed.substr(0, eq)));
    const std::string val = trim_ascii(trimmed.substr(eq + 1));

    if (section == "config") {
      bool b = false;
      if (key == "remove_non_official") {
        if (!parse_bool_strict(val, &b)) {
          if (error) *error = "invalid boolean for remove_non_official at line " + std::to_string(line_no);
          return false;
        }
        sc.config.remove_non_official = b;
      } else if (key == "radar_overlay") {
        if (!parse_bool_strict(val, &b)) {
          if (error) *error = "invalid boolean for radar_overlay at line " + std::to_string(line_no);
          return false;
        }
        sc.config.radar_overlay = b;
      } else if (key == "radar_priority_override") {
        if (!parse_bool_strict(val, &b)) {
          if (error) *error = "invalid boolean for radar_priority_override at line " + std::to_string(line_no);
          return false;
        }
        sc.config.radar_priority_override = b;
      } else {
        if (error) *error = "unknown key '" + key + "' in [config] at line " + std::to_string(line_no);
        return false;
      }
    } else if (section == "resource") {
      if (key == "id") {
        cur_res.id = val;
      } else if (key == "product") {
        cur_res.product = to_upper_ascii(val);
      } else if (key == "kind") {
        const std::string klow = to_lower_ascii(val);
        if (klow == "dataset") cur_res.kind = SignedResourceKind::Dataset;
        else if (klow == "support") cur_res.kind = SignedResourceKind::SupportResource;
        else if (klow == "s128" || klow == "s-128") cur_res.kind = SignedResourceKind::S128Dataset;
        else if (klow == "fc" || klow == "feature_catalogue") cur_res.kind = SignedResourceKind::FeatureCatalogue;
        else if (klow == "pc" || klow == "portrayal_catalogue") cur_res.kind = SignedResourceKind::PortrayalCatalogue;
        else {
          if (error) *error = "invalid resource kind '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
        res_has_kind = true;
      } else if (key == "signed") {
        bool b = false;
        if (!parse_bool_strict(val, &b)) {
          if (error) *error = "invalid boolean for signed at line " + std::to_string(line_no);
          return false;
        }
        cur_res.signed_present = b;
      } else if (key == "c") {
        cur_res.cert_c = val;
      } else if (key == "st") {
        cur_res.cert_st = val;
      } else if (key == "o") {
        cur_res.cert_o = val;
      } else if (key == "cn") {
        cur_res.cert_cn = val;
      } else if (key == "dataset_producer_alpha") {
        cur_res.dataset_producer_alpha = val;
      } else if (key == "dataset_producer_int") {
        cur_res.dataset_producer_int = val;
      } else if (key == "catalog_producer_alpha") {
        cur_res.catalog_producer_alpha = val;
      } else if (key == "catalog_producer_int") {
        cur_res.catalog_producer_int = val;
      } else if (key == "manual_update") {
        bool b = false;
        if (!parse_bool_strict(val, &b)) {
          if (error) *error = "invalid boolean for manual_update at line " + std::to_string(line_no);
          return false;
        }
        cur_res.is_manual_update = b;
      } else {
        if (error) *error = "unknown key '" + key + "' in [resource] at line " + std::to_string(line_no);
        return false;
      }
    } else if (section == "layer") {
      if (key == "id") {
        cur_layer.id = val;
      } else if (key == "label") {
        cur_layer.label = val;
      } else if (key == "priority") {
        int p = 0;
        if (!parse_int_strict(val, &p) || p < 1 || p > 9) {
          if (error) *error = "invalid priority '" + val + "' (must be 1..9) at line " + std::to_string(line_no);
          return false;
        }
        cur_layer.priority_layer = static_cast<PriorityLayerRank>(p);
        layer_has_prio = true;
      } else if (key == "pc_plane_order") {
        int ord = 0;
        if (!parse_int_strict(val, &ord)) {
          if (error) *error = "invalid pc_plane_order '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
        cur_layer.pc_plane_order = ord;
      } else if (key == "non_official") {
        bool b = false;
        if (!parse_bool_strict(val, &b)) {
          if (error) *error = "invalid boolean for non_official at line " + std::to_string(line_no);
          return false;
        }
        cur_layer.is_non_official = b;
      } else if (key == "requested_z") {
        int z = 0;
        if (!parse_int_strict(val, &z)) {
          if (error) *error = "invalid requested_z '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
        cur_layer.requested_draw_z = z;
      } else {
        if (error) *error = "unknown key '" + key + "' in [layer] at line " + std::to_string(line_no);
        return false;
      }
    } else if (section == "note") {
      if (key == "id") {
        cur_note.id = val;
      } else if (key == "origin") {
        const std::string olow = to_lower_ascii(val);
        if (olow == "mariner") cur_note.origin = NoteOrigin::Mariner;
        else if (olow == "manufacturer") cur_note.origin = NoteOrigin::Manufacturer;
        else {
          if (error) *error = "invalid note origin '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
        note_has_origin = true;
      } else if (key == "text") {
        cur_note.text = val;
      } else {
        if (error) *error = "unknown key '" + key + "' in [note] at line " + std::to_string(line_no);
        return false;
      }
    } else {
      if (error) *error = "key '" + key + "' outside section at line " + std::to_string(line_no);
      return false;
    }
  }

  if (!flush()) return false;
  if (sc.resources.empty() && sc.layers.empty()) {
    if (error) *error = "official-priority spec requires at least one [resource] or [layer]";
    return false;
  }

  *out = std::move(sc);
  return true;
}

bool load_official_priority_spec_file(const std::filesystem::path& path,
                                      OfficialPriorityScenario* out,
                                      std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "cannot open file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_official_priority_spec_text(oss.str(), out, error);
}

std::string format_official_priority_text(const OfficialPriorityReport& report) {
  std::ostringstream oss;
  oss << "=== IHO S-98 §9.1.1 / §9.2 / §12.11 Official Data & Display Priority ===\n";
  oss << "Official: " << report.official_count
      << " | NonOfficial: " << report.non_official_count
      << " | Rejected: " << report.rejected_count << "\n";
  oss << "RemoveNonOfficial: " << (report.config.remove_non_official ? "ON" : "OFF")
      << " (removed_resources=" << report.removed_non_official_resource_count
      << ", removed_layers=" << report.removed_non_official_layer_ids.size() << ")\n";
  oss << "RadarOverlay: " << (report.config.radar_overlay ? "ON" : "OFF")
      << " | RadarPriorityOverride: " << (report.config.radar_priority_override ? "ON" : "OFF") << "\n";
  oss << "PriorityInversions: " << report.inversions.size() << "\n";
  oss << "Notes (Mariner=Orange, Manufacturer=Yellow): " << report.note_assessments.size() << "\n";

  oss << "[Resources]\n";
  for (const auto& r : report.resource_assessments) {
    oss << r.spec.id << " | " << r.spec.product << " | " << kind_str(r.spec.kind)
        << " | " << verdict_str(r.verdict)
        << " | ST=" << (r.spec.cert_st.empty() ? "-" : r.spec.cert_st)
        << " | provenance=" << r.provenance_tag;
    if (r.chcrid01_required) {
      oss << " | symbol=" << r.point_symbol;
    }
    if (r.removed_by_filter) {
      oss << " | REMOVED";
    }
    oss << "\n";
  }

  oss << "[Canonical Priority Stack (Bottom -> Top)]\n";
  for (const auto& pl : report.canonical_draw_stack) {
    oss << "#" << pl.canonical_draw_index << " | " << pl.spec.id
        << " | P" << static_cast<int>(pl.spec.priority_layer)
        << " | order=" << (pl.spec.pc_plane_order.has_value()
                               ? std::to_string(*pl.spec.pc_plane_order)
                               : "-")
        << " | " << radar_placement_str(pl.radar_placement)
        << " | " << pl.spec.label << "\n";
  }

  oss << "[Priority Inversions]\n";
  if (report.inversions.empty()) {
    oss << "(none)\n";
  } else {
    for (const auto& v : report.inversions) {
      oss << v.detail << "\n";
    }
  }

  oss << "[Additional Notes]\n";
  if (report.note_assessments.empty()) {
    oss << "(none)\n";
  } else {
    for (const auto& n : report.note_assessments) {
      oss << n.spec.id << " | "
          << (n.spec.origin == NoteOrigin::Mariner ? "Mariner" : "Manufacturer")
          << " | color=" << n.color_name << " | " << n.spec.text << "\n";
    }
  }
  return oss.str();
}

}  // namespace s100
