#include "s100/interoperability_catalogue.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <set>
#include <sstream>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

namespace s100 {

namespace {

std::string trim(std::string_view sv) {
  std::size_t a = 0;
  while (a < sv.size() && std::isspace(static_cast<unsigned char>(sv[a]))) ++a;
  std::size_t b = sv.size();
  while (b > a && std::isspace(static_cast<unsigned char>(sv[b - 1]))) --b;
  return std::string(sv.substr(a, b - a));
}

std::string to_lower(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

std::vector<std::string> split_csv(const std::string& v) {
  std::vector<std::string> out;
  std::istringstream iss(v);
  std::string item;
  while (std::getline(iss, item, ',')) {
    const std::string t = trim(item);
    if (!t.empty()) out.push_back(t);
  }
  return out;
}

std::vector<std::string> normalize_set(const std::vector<std::string>& items) {
  std::set<std::string> s;
  for (const auto& it : items) {
    const std::string t = trim(it);
    if (!t.empty()) s.insert(t);
  }
  return std::vector<std::string>(s.begin(), s.end());
}

bool parse_bool(const std::string& v, bool* out) {
  const std::string low = to_lower(trim(v));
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

bool parse_int(const std::string& v, int* out) {
  const std::string t = trim(v);
  if (t.empty()) return false;
  try {
    std::size_t idx = 0;
    const int val = std::stoi(t, &idx);
    if (idx != t.size()) return false;
    *out = val;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_primitive(const std::string& v, IcSpatialPrimitive* out) {
  const std::string low = to_lower(trim(v));
  if (low == "any") { *out = IcSpatialPrimitive::Any; return true; }
  if (low == "point") { *out = IcSpatialPrimitive::Point; return true; }
  if (low == "curve") { *out = IcSpatialPrimitive::Curve; return true; }
  if (low == "surface") { *out = IcSpatialPrimitive::Surface; return true; }
  return false;
}

bool parse_kv_pairs(const std::string& v, std::vector<std::pair<std::string, std::string>>* out) {
  std::istringstream iss(v);
  std::string seg;
  while (std::getline(iss, seg, ';')) {
    const std::string t = trim(seg);
    if (t.empty()) continue;
    const std::size_t eq = t.find('=');
    const std::size_t colon = t.find(':');
    const std::size_t sep = (eq != std::string::npos) ? eq : colon;
    if (sep == std::string::npos) return false;
    const std::string k = trim(std::string_view(t).substr(0, sep));
    const std::string val = trim(std::string_view(t).substr(sep + 1));
    if (k.empty()) return false;
    out->emplace_back(k, val);
  }
  return true;
}

const char* verdict_name(IcVerdict v) {
  switch (v) {
    case IcVerdict::Pass: return "PASS";
    case IcVerdict::TieBreakNeeded: return "TIE_BREAK_NEEDED";
    case IcVerdict::FallbackPassThrough: return "FALLBACK_PASS_THROUGH";
  }
  return "PASS";
}

const char* selection_status_name(IcSelectionStatus s) {
  switch (s) {
    case IcSelectionStatus::DisabledLevel0: return "DisabledLevel0";
    case IcSelectionStatus::MatchedSinglePdc: return "MatchedSinglePdc";
    case IcSelectionStatus::MatchedByTieBreak: return "MatchedByTieBreak";
    case IcSelectionStatus::TieBreakRequired: return "TieBreakRequired";
    case IcSelectionStatus::NoMatchingPdc: return "NoMatchingPdc";
  }
  return "DisabledLevel0";
}

const char* disposition_name(IcFeatureDisposition d) {
  switch (d) {
    case IcFeatureDisposition::PassedThrough: return "PassedThrough";
    case IcFeatureDisposition::Interleaved: return "Interleaved";
    case IcFeatureDisposition::SuppressedByClass: return "SuppressedByClass";
    case IcFeatureDisposition::SuppressedByInstance: return "SuppressedByInstance";
    case IcFeatureDisposition::ConsumedByHybrid: return "ConsumedByHybrid";
    case IcFeatureDisposition::EmittedHybrid: return "EmittedHybrid";
  }
  return "PassedThrough";
}

IcOutputFeature make_passthrough(const IcInputFeature& f) {
  IcOutputFeature o;
  o.feature_id = f.feature_id;
  o.product_spec = f.product_spec;
  o.feature_code = f.feature_code;
  o.spatial_primitive = f.spatial_primitive;
  o.plane_id = f.original_plane_id;
  o.plane_order = f.original_plane_order;
  o.above_radar = (f.original_plane_order > 0);
  o.drawing_priority = f.original_priority;
  o.disposition = IcFeatureDisposition::PassedThrough;
  return o;
}

void sort_report_streams(InteroperabilityReport* rep) {
  std::sort(rep->output_features.begin(), rep->output_features.end(),
            [](const IcOutputFeature& a, const IcOutputFeature& b) {
              return std::tie(a.plane_order, a.drawing_priority, a.feature_id) <
                     std::tie(b.plane_order, b.drawing_priority, b.feature_id);
            });
  std::sort(rep->suppressed_features.begin(), rep->suppressed_features.end(),
            [](const IcOutputFeature& a, const IcOutputFeature& b) {
              return a.feature_id < b.feature_id;
            });
  rep->emitted_count = rep->output_features.size();
}

}  // namespace

InteroperabilityReport evaluate_interoperability(const InteroperabilitySpec& spec) {
  InteroperabilityReport rep;
  rep.catalogue_id = spec.catalogue_id;
  rep.catalogue_edition = spec.catalogue_edition;
  rep.requested_level = spec.requested_level;
  rep.radar_overlay_on = spec.radar_overlay_on;
  rep.total_input_features = spec.input_features.size();

  auto emit_all_passthrough = [&]() {
    for (const auto& f : spec.input_features) {
      rep.output_features.push_back(make_passthrough(f));
      ++rep.passed_through_count;
    }
    sort_report_streams(&rep);
  };

  // §16-4.3 Level 0: interoperability disabled, pass everything through unchanged.
  if (spec.requested_level <= 0) {
    rep.selection_status = IcSelectionStatus::DisabledLevel0;
    rep.verdict = IcVerdict::Pass;
    rep.effective_level = 0;
    emit_all_passthrough();
    return rep;
  }

  // §16-4.2 PDC exact product-set matching & max available level <= requested_level.
  const auto norm_loaded = normalize_set(spec.loaded_products);
  std::vector<const IcPredefinedCombination*> eligible;
  int max_level = 0;
  for (const auto& pdc : spec.combinations) {
    if (pdc.interoperability_level <= spec.requested_level &&
        normalize_set(pdc.products) == norm_loaded) {
      eligible.push_back(&pdc);
      if (pdc.interoperability_level > max_level) {
        max_level = pdc.interoperability_level;
      }
    }
  }

  if (eligible.empty()) {
    rep.selection_status = IcSelectionStatus::NoMatchingPdc;
    rep.verdict = IcVerdict::FallbackPassThrough;
    rep.effective_level = 0;
    emit_all_passthrough();
    return rep;
  }

  std::vector<const IcPredefinedCombination*> candidates;
  for (const auto* pdc : eligible) {
    if (pdc->interoperability_level == max_level) {
      candidates.push_back(pdc);
    }
  }
  std::sort(candidates.begin(), candidates.end(),
            [](const IcPredefinedCombination* a, const IcPredefinedCombination* b) {
              return a->pdc_id < b->pdc_id;
            });
  for (const auto* c : candidates) {
    rep.candidate_pdc_ids.push_back(c->pdc_id);
  }

  const IcPredefinedCombination* active_pdc = nullptr;
  if (candidates.size() == 1) {
    active_pdc = candidates[0];
    rep.selection_status = IcSelectionStatus::MatchedSinglePdc;
    rep.verdict = IcVerdict::Pass;
    rep.effective_level = max_level;
    rep.active_pdc_id = active_pdc->pdc_id;
  } else {
    for (const auto* c : candidates) {
      if (!spec.selected_pdc_id.empty() && c->pdc_id == spec.selected_pdc_id) {
        active_pdc = c;
        break;
      }
    }
    if (active_pdc) {
      rep.selection_status = IcSelectionStatus::MatchedByTieBreak;
      rep.verdict = IcVerdict::Pass;
      rep.effective_level = max_level;
      rep.active_pdc_id = active_pdc->pdc_id;
    } else {
      rep.selection_status = IcSelectionStatus::TieBreakRequired;
      rep.verdict = IcVerdict::TieBreakNeeded;
      rep.effective_level = 0;
      emit_all_passthrough();
      return rep;
    }
  }

  // Build lookup tables for planes, rules, and declared products.
  std::unordered_set<std::string> declared_set(spec.declared_products.begin(),
                                               spec.declared_products.end());
  std::unordered_map<std::string, const IcDisplayPlane*> planes_by_id;
  for (const auto& pl : spec.display_planes) planes_by_id[pl.plane_id] = &pl;

  std::unordered_map<std::string, const IcPlaneRule*> plane_rules_by_id;
  for (const auto& r : spec.plane_rules) plane_rules_by_id[r.rule_id] = &r;

  std::unordered_map<std::string, const IcClassSuppressionRule*> cls_rules_by_id;
  for (const auto& r : spec.class_suppression_rules) cls_rules_by_id[r.rule_id] = &r;

  std::unordered_map<std::string, const IcInstanceSuppressionRule*> inst_rules_by_id;
  for (const auto& r : spec.instance_suppression_rules) inst_rules_by_id[r.rule_id] = &r;

  std::unordered_map<std::string, const IcHybridRule*> hyb_rules_by_id;
  for (const auto& r : spec.hybrid_rules) hyb_rules_by_id[r.rule_id] = &r;

  // Prepare working state for all input features.
  struct WorkFeat {
    const IcInputFeature* input{nullptr};
    bool is_declared{false};
    bool suppressed{false};
    IcOutputFeature out;
  };
  std::vector<WorkFeat> work;
  work.reserve(spec.input_features.size());
  for (const auto& f : spec.input_features) {
    WorkFeat wf;
    wf.input = &f;
    wf.is_declared = (declared_set.find(f.product_spec) != declared_set.end());
    wf.out = make_passthrough(f);
    work.push_back(std::move(wf));
  }

  auto has_input_trigger = [&](const std::string& prod, const std::string& fcode) -> bool {
    for (const auto& f : spec.input_features) {
      if (f.product_spec == prod && f.feature_code == fcode) return true;
    }
    return false;
  };

  // Level 1: Display Plane interleaving & priority reassignment.
  if (rep.effective_level >= 1) {
    for (const auto& rid : active_pdc->plane_rule_ids) {
      auto rit = plane_rules_by_id.find(rid);
      if (rit == plane_rules_by_id.end()) continue;
      const auto* r = rit->second;
      auto pit = planes_by_id.find(r->target_plane_id);
      if (pit == planes_by_id.end()) continue;
      const auto* pl = pit->second;
      for (auto& wf : work) {
        if (!wf.is_declared) continue;
        if (wf.input->product_spec == r->product_spec &&
            wf.input->feature_code == r->feature_code) {
          wf.out.plane_id = pl->plane_id;
          wf.out.plane_order = pl->order;
          wf.out.above_radar = (pl->order > 0);
          wf.out.drawing_priority = r->revised_priority;
          wf.out.disposition = IcFeatureDisposition::Interleaved;
          wf.out.applied_rule_id = r->rule_id;
        }
      }
    }
  }

  // Level 2: Class suppression & conditional instance suppression.
  if (rep.effective_level >= 2) {
    for (const auto& rid : active_pdc->class_suppression_ids) {
      auto rit = cls_rules_by_id.find(rid);
      if (rit == cls_rules_by_id.end()) continue;
      const auto* r = rit->second;
      if (rep.effective_level < r->min_level) continue;
      if (!has_input_trigger(r->trigger_product, r->trigger_feature_code)) continue;
      for (auto& wf : work) {
        if (!wf.is_declared || wf.suppressed) continue;
        if (wf.input->product_spec == r->suppressed_product &&
            wf.input->feature_code == r->suppressed_feature_code) {
          wf.suppressed = true;
          wf.out.disposition = IcFeatureDisposition::SuppressedByClass;
          wf.out.applied_rule_id = r->rule_id;
        }
      }
    }

    for (const auto& rid : active_pdc->instance_suppression_ids) {
      auto rit = inst_rules_by_id.find(rid);
      if (rit == inst_rules_by_id.end()) continue;
      const auto* r = rit->second;
      if (rep.effective_level < r->min_level) continue;
      if (!has_input_trigger(r->trigger_product, r->trigger_feature_code)) continue;
      for (auto& wf : work) {
        if (!wf.is_declared || wf.suppressed) continue;
        if (wf.input->product_spec != r->suppressed_product ||
            wf.input->feature_code != r->suppressed_feature_code) {
          continue;
        }
        if (r->spatial_primitive != IcSpatialPrimitive::Any &&
            wf.input->spatial_primitive != r->spatial_primitive) {
          continue;
        }
        bool attr_match = r->attribute_name.empty();
        if (!attr_match) {
          for (const auto& [ak, av] : wf.input->attributes) {
            if (ak == r->attribute_name &&
                std::find(r->attribute_values.begin(), r->attribute_values.end(), av) !=
                    r->attribute_values.end()) {
              attr_match = true;
              break;
            }
          }
        }
        if (attr_match) {
          wf.suppressed = true;
          wf.out.disposition = IcFeatureDisposition::SuppressedByInstance;
          wf.out.applied_rule_id = r->rule_id;
        }
      }
    }
  }

  // Level 3/4: Cross-product HybridFeature synthesis.
  std::vector<IcOutputFeature> emitted_hybrids;
  if (rep.effective_level >= 3) {
    for (const auto& rid : active_pdc->hybrid_rule_ids) {
      auto rit = hyb_rules_by_id.find(rid);
      if (rit == hyb_rules_by_id.end()) continue;
      const auto* r = rit->second;
      if (rep.effective_level < r->min_level) continue;
      if (r->source_products.size() < 2 ||
          r->source_products.size() != r->source_feature_codes.size()) {
        continue;
      }
      auto pit = planes_by_id.find(r->target_plane_id);
      if (pit == planes_by_id.end()) continue;
      const auto* pl = pit->second;

      bool all_present = true;
      std::vector<std::size_t> matched_indices;
      for (std::size_t k = 0; k < r->source_products.size(); ++k) {
        bool found_k = false;
        for (std::size_t wi = 0; wi < work.size(); ++wi) {
          if (!work[wi].is_declared || work[wi].suppressed) continue;
          if (work[wi].input->product_spec == r->source_products[k] &&
              work[wi].input->feature_code == r->source_feature_codes[k]) {
            found_k = true;
            matched_indices.push_back(wi);
          }
        }
        if (!found_k) {
          all_present = false;
          break;
        }
      }
      if (!all_present) continue;

      IcOutputFeature hyb;
      hyb.feature_id = "HYB:" + r->rule_id;
      hyb.product_spec = "HYBRID";
      hyb.feature_code = r->hybrid_feature_code;
      hyb.spatial_primitive = IcSpatialPrimitive::Any;
      hyb.plane_id = pl->plane_id;
      hyb.plane_order = pl->order;
      hyb.above_radar = (pl->order > 0);
      hyb.drawing_priority = r->revised_priority;
      hyb.disposition = IcFeatureDisposition::EmittedHybrid;
      hyb.applied_rule_id = r->rule_id;
      hyb.hybrid_fc_ref = r->hybrid_fc_ref;
      hyb.hybrid_pc_ref = r->hybrid_pc_ref;
      hyb.derived_attributes = r->derived_attributes;
      emitted_hybrids.push_back(std::move(hyb));

      if (r->consume_sources) {
        for (std::size_t wi : matched_indices) {
          if (!work[wi].suppressed) {
            work[wi].suppressed = true;
            work[wi].out.disposition = IcFeatureDisposition::ConsumedByHybrid;
            work[wi].out.applied_rule_id = r->rule_id;
          }
        }
      }
    }
  }

  // Partition into output_features and suppressed_features and tally counts.
  for (auto& wf : work) {
    if (wf.suppressed) {
      if (wf.out.disposition == IcFeatureDisposition::SuppressedByClass) {
        ++rep.suppressed_class_count;
      } else if (wf.out.disposition == IcFeatureDisposition::SuppressedByInstance) {
        ++rep.suppressed_instance_count;
      } else if (wf.out.disposition == IcFeatureDisposition::ConsumedByHybrid) {
        ++rep.consumed_by_hybrid_count;
      }
      rep.suppressed_features.push_back(std::move(wf.out));
    } else {
      if (wf.out.disposition == IcFeatureDisposition::Interleaved) {
        ++rep.interleaved_count;
      } else {
        ++rep.passed_through_count;
      }
      rep.output_features.push_back(std::move(wf.out));
    }
  }
  for (auto& h : emitted_hybrids) {
    ++rep.hybrid_emitted_count;
    rep.output_features.push_back(std::move(h));
  }

  sort_report_streams(&rep);
  return rep;
}

bool parse_interoperability_ini(std::string_view text,
                                InteroperabilitySpec* out,
                                std::string* error) {
  if (!out) {
    if (error) *error = "null InteroperabilitySpec output pointer";
    return false;
  }

  std::string body(text);
  if (body.size() >= 3 &&
      static_cast<unsigned char>(body[0]) == 0xEF &&
      static_cast<unsigned char>(body[1]) == 0xBB &&
      static_cast<unsigned char>(body[2]) == 0xBF) {
    body.erase(0, 3);
  }

  InteroperabilitySpec spec;
  bool seen_catalogue = false;
  enum class Sec { None, Catalogue, Plane, Pdc, PlaneRule, SuppressClass, SuppressInstance, Hybrid, Feature };
  Sec sec = Sec::None;
  IcDisplayPlane cur_plane;
  IcPredefinedCombination cur_pdc;
  IcPlaneRule cur_prule;
  IcClassSuppressionRule cur_cls;
  IcInstanceSuppressionRule cur_inst;
  IcHybridRule cur_hyb;
  IcInputFeature cur_feat;

  auto flush = [&]() -> bool {
    if (sec == Sec::Plane) {
      if (cur_plane.plane_id.empty()) {
        if (error) *error = "[plane.*] missing plane_id";
        return false;
      }
      spec.display_planes.push_back(cur_plane);
    } else if (sec == Sec::Pdc) {
      if (cur_pdc.pdc_id.empty() || cur_pdc.interoperability_level < 1 ||
          cur_pdc.interoperability_level > 4) {
        if (error) *error = "[pdc.*] invalid pdc_id or interoperability_level (must be 1..4)";
        return false;
      }
      spec.combinations.push_back(cur_pdc);
    } else if (sec == Sec::PlaneRule) {
      if (cur_prule.rule_id.empty() || cur_prule.target_plane_id.empty()) {
        if (error) *error = "[plane_rule.*] missing rule_id or target_plane_id";
        return false;
      }
      spec.plane_rules.push_back(cur_prule);
    } else if (sec == Sec::SuppressClass) {
      if (cur_cls.rule_id.empty()) {
        if (error) *error = "[suppress_class.*] missing rule_id";
        return false;
      }
      spec.class_suppression_rules.push_back(cur_cls);
    } else if (sec == Sec::SuppressInstance) {
      if (cur_inst.rule_id.empty()) {
        if (error) *error = "[suppress_instance.*] missing rule_id";
        return false;
      }
      spec.instance_suppression_rules.push_back(cur_inst);
    } else if (sec == Sec::Hybrid) {
      if (cur_hyb.rule_id.empty() || cur_hyb.target_plane_id.empty() ||
          cur_hyb.source_products.size() < 2 ||
          cur_hyb.source_products.size() != cur_hyb.source_feature_codes.size()) {
        if (error) *error = "[hybrid.*] invalid rule_id, target_plane_id, or source_products/source_feature_codes";
        return false;
      }
      spec.hybrid_rules.push_back(cur_hyb);
    } else if (sec == Sec::Feature) {
      if (cur_feat.feature_id.empty() || cur_feat.product_spec.empty()) {
        if (error) *error = "[feature.*] missing feature_id or product_spec";
        return false;
      }
      spec.input_features.push_back(cur_feat);
    }
    return true;
  };

  std::istringstream iss(body);
  std::string raw_line;
  int line_no = 0;
  while (std::getline(iss, raw_line)) {
    ++line_no;
    const std::string line = trim(raw_line);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      if (!flush()) return false;
      const std::string raw_sec = trim(std::string_view(line).substr(1, line.size() - 2));
      const std::string low_sec = to_lower(raw_sec);
      if (low_sec == "catalogue") {
        if (seen_catalogue) {
          if (error) *error = "duplicate [catalogue] section at line " + std::to_string(line_no);
          return false;
        }
        seen_catalogue = true;
        sec = Sec::Catalogue;
      } else if (low_sec.rfind("plane.", 0) == 0 && raw_sec.size() > 6) {
        sec = Sec::Plane;
        cur_plane = IcDisplayPlane{};
        cur_plane.plane_id = raw_sec.substr(6);
      } else if (low_sec.rfind("pdc.", 0) == 0 && raw_sec.size() > 4) {
        sec = Sec::Pdc;
        cur_pdc = IcPredefinedCombination{};
        cur_pdc.pdc_id = raw_sec.substr(4);
      } else if (low_sec.rfind("plane_rule.", 0) == 0 && raw_sec.size() > 11) {
        sec = Sec::PlaneRule;
        cur_prule = IcPlaneRule{};
        cur_prule.rule_id = raw_sec.substr(11);
      } else if (low_sec.rfind("suppress_class.", 0) == 0 && raw_sec.size() > 15) {
        sec = Sec::SuppressClass;
        cur_cls = IcClassSuppressionRule{};
        cur_cls.rule_id = raw_sec.substr(15);
      } else if (low_sec.rfind("suppress_instance.", 0) == 0 && raw_sec.size() > 18) {
        sec = Sec::SuppressInstance;
        cur_inst = IcInstanceSuppressionRule{};
        cur_inst.rule_id = raw_sec.substr(18);
      } else if (low_sec.rfind("hybrid.", 0) == 0 && raw_sec.size() > 7) {
        sec = Sec::Hybrid;
        cur_hyb = IcHybridRule{};
        cur_hyb.rule_id = raw_sec.substr(7);
      } else if (low_sec.rfind("feature.", 0) == 0 && raw_sec.size() > 8) {
        sec = Sec::Feature;
        cur_feat = IcInputFeature{};
        cur_feat.feature_id = raw_sec.substr(8);
      } else {
        if (error) *error = "unknown section [" + raw_sec + "] at line " + std::to_string(line_no);
        return false;
      }
      continue;
    }

    if (sec == Sec::None) {
      if (error) *error = "key-value outside section at line " + std::to_string(line_no);
      return false;
    }
    const std::size_t eq = line.find('=');
    if (eq == std::string::npos) {
      if (error) *error = "malformed line (missing '=') at line " + std::to_string(line_no);
      return false;
    }
    const std::string raw_key = trim(std::string_view(line).substr(0, eq));
    const std::string key = to_lower(raw_key);
    const std::string val = trim(std::string_view(line).substr(eq + 1));

    if (sec == Sec::Catalogue) {
      if (key == "catalogue_id") spec.catalogue_id = val;
      else if (key == "catalogue_edition") spec.catalogue_edition = val;
      else if (key == "requested_level") {
        if (!parse_int(val, &spec.requested_level) || spec.requested_level < 0 || spec.requested_level > 4) {
          if (error) *error = "invalid requested_level '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "selected_pdc_id") spec.selected_pdc_id = val;
      else if (key == "radar_overlay_on") {
        if (!parse_bool(val, &spec.radar_overlay_on)) {
          if (error) *error = "invalid radar_overlay_on '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "loaded_products") spec.loaded_products = split_csv(val);
      else if (key == "declared_products") spec.declared_products = split_csv(val);
      else {
        if (error) *error = "unknown [catalogue] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Sec::Plane) {
      if (key == "plane_id") cur_plane.plane_id = val;
      else if (key == "name") cur_plane.name = val;
      else if (key == "order") {
        if (!parse_int(val, &cur_plane.order)) {
          if (error) *error = "invalid plane order '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "description") cur_plane.description = val;
      else {
        if (error) *error = "unknown [plane.*] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Sec::Pdc) {
      if (key == "pdc_id") cur_pdc.pdc_id = val;
      else if (key == "name") cur_pdc.name = val;
      else if (key == "description") cur_pdc.description = val;
      else if (key == "use_conditions") cur_pdc.use_conditions = val;
      else if (key == "interoperability_level") {
        if (!parse_int(val, &cur_pdc.interoperability_level) ||
            cur_pdc.interoperability_level < 1 || cur_pdc.interoperability_level > 4) {
          if (error) *error = "invalid interoperability_level '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "products") cur_pdc.products = split_csv(val);
      else if (key == "plane_rule_ids") cur_pdc.plane_rule_ids = split_csv(val);
      else if (key == "class_suppression_ids") cur_pdc.class_suppression_ids = split_csv(val);
      else if (key == "instance_suppression_ids") cur_pdc.instance_suppression_ids = split_csv(val);
      else if (key == "hybrid_rule_ids") cur_pdc.hybrid_rule_ids = split_csv(val);
      else {
        if (error) *error = "unknown [pdc.*] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Sec::PlaneRule) {
      if (key == "rule_id") cur_prule.rule_id = val;
      else if (key == "product_spec") cur_prule.product_spec = val;
      else if (key == "feature_code") cur_prule.feature_code = val;
      else if (key == "target_plane_id") cur_prule.target_plane_id = val;
      else if (key == "revised_priority") {
        if (!parse_int(val, &cur_prule.revised_priority)) {
          if (error) *error = "invalid revised_priority '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else {
        if (error) *error = "unknown [plane_rule.*] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Sec::SuppressClass) {
      if (key == "rule_id") cur_cls.rule_id = val;
      else if (key == "min_level") {
        if (!parse_int(val, &cur_cls.min_level) || cur_cls.min_level < 1 || cur_cls.min_level > 4) {
          if (error) *error = "invalid min_level '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "trigger_product") cur_cls.trigger_product = val;
      else if (key == "trigger_feature_code") cur_cls.trigger_feature_code = val;
      else if (key == "suppressed_product") cur_cls.suppressed_product = val;
      else if (key == "suppressed_feature_code") cur_cls.suppressed_feature_code = val;
      else if (key == "reason") cur_cls.reason = val;
      else {
        if (error) *error = "unknown [suppress_class.*] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Sec::SuppressInstance) {
      if (key == "rule_id") cur_inst.rule_id = val;
      else if (key == "min_level") {
        if (!parse_int(val, &cur_inst.min_level) || cur_inst.min_level < 1 || cur_inst.min_level > 4) {
          if (error) *error = "invalid min_level '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "trigger_product") cur_inst.trigger_product = val;
      else if (key == "trigger_feature_code") cur_inst.trigger_feature_code = val;
      else if (key == "suppressed_product") cur_inst.suppressed_product = val;
      else if (key == "suppressed_feature_code") cur_inst.suppressed_feature_code = val;
      else if (key == "spatial_primitive") {
        if (!parse_primitive(val, &cur_inst.spatial_primitive)) {
          if (error) *error = "invalid spatial_primitive '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "attribute_name") cur_inst.attribute_name = val;
      else if (key == "attribute_values") cur_inst.attribute_values = split_csv(val);
      else if (key == "reason") cur_inst.reason = val;
      else {
        if (error) *error = "unknown [suppress_instance.*] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Sec::Hybrid) {
      if (key == "rule_id") cur_hyb.rule_id = val;
      else if (key == "min_level") {
        if (!parse_int(val, &cur_hyb.min_level) || cur_hyb.min_level < 1 || cur_hyb.min_level > 4) {
          if (error) *error = "invalid min_level '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "source_products") cur_hyb.source_products = split_csv(val);
      else if (key == "source_feature_codes") cur_hyb.source_feature_codes = split_csv(val);
      else if (key == "hybrid_feature_code") cur_hyb.hybrid_feature_code = val;
      else if (key == "hybrid_fc_ref") cur_hyb.hybrid_fc_ref = val;
      else if (key == "hybrid_pc_ref") cur_hyb.hybrid_pc_ref = val;
      else if (key == "target_plane_id") cur_hyb.target_plane_id = val;
      else if (key == "revised_priority") {
        if (!parse_int(val, &cur_hyb.revised_priority)) {
          if (error) *error = "invalid revised_priority '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "consume_sources") {
        if (!parse_bool(val, &cur_hyb.consume_sources)) {
          if (error) *error = "invalid consume_sources '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "derived_attributes") {
        if (!parse_kv_pairs(val, &cur_hyb.derived_attributes)) {
          if (error) *error = "invalid derived_attributes '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key.rfind("attr.", 0) == 0 && raw_key.size() > 5) {
        cur_hyb.derived_attributes.emplace_back(raw_key.substr(5), val);
      } else {
        if (error) *error = "unknown [hybrid.*] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Sec::Feature) {
      if (key == "feature_id") cur_feat.feature_id = val;
      else if (key == "product_spec") cur_feat.product_spec = val;
      else if (key == "feature_code") cur_feat.feature_code = val;
      else if (key == "spatial_primitive") {
        if (!parse_primitive(val, &cur_feat.spatial_primitive)) {
          if (error) *error = "invalid spatial_primitive '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "original_plane_id") cur_feat.original_plane_id = val;
      else if (key == "original_plane_order") {
        if (!parse_int(val, &cur_feat.original_plane_order)) {
          if (error) *error = "invalid original_plane_order '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "original_priority") {
        if (!parse_int(val, &cur_feat.original_priority)) {
          if (error) *error = "invalid original_priority '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "attributes") {
        if (!parse_kv_pairs(val, &cur_feat.attributes)) {
          if (error) *error = "invalid attributes '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key.rfind("attr.", 0) == 0 && raw_key.size() > 5) {
        cur_feat.attributes.emplace_back(raw_key.substr(5), val);
      } else {
        if (error) *error = "unknown [feature.*] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    }
  }

  if (!flush()) return false;
  if (!seen_catalogue) {
    if (error) *error = "missing required [catalogue] section";
    return false;
  }

  // Referential integrity validation (§3.4).
  std::unordered_set<std::string> plane_ids, prule_ids, cls_ids, inst_ids, hyb_ids;
  for (const auto& p : spec.display_planes) plane_ids.insert(p.plane_id);
  for (const auto& r : spec.plane_rules) {
    if (plane_ids.find(r.target_plane_id) == plane_ids.end()) {
      if (error) *error = "plane_rule '" + r.rule_id + "' references unknown plane_id '" + r.target_plane_id + "'";
      return false;
    }
    prule_ids.insert(r.rule_id);
  }
  for (const auto& r : spec.class_suppression_rules) cls_ids.insert(r.rule_id);
  for (const auto& r : spec.instance_suppression_rules) inst_ids.insert(r.rule_id);
  for (const auto& r : spec.hybrid_rules) {
    if (plane_ids.find(r.target_plane_id) == plane_ids.end()) {
      if (error) *error = "hybrid rule '" + r.rule_id + "' references unknown plane_id '" + r.target_plane_id + "'";
      return false;
    }
    hyb_ids.insert(r.rule_id);
  }
  for (const auto& pdc : spec.combinations) {
    for (const auto& id : pdc.plane_rule_ids) {
      if (prule_ids.find(id) == prule_ids.end()) {
        if (error) *error = "pdc '" + pdc.pdc_id + "' references unknown plane_rule '" + id + "'";
        return false;
      }
    }
    for (const auto& id : pdc.class_suppression_ids) {
      if (cls_ids.find(id) == cls_ids.end()) {
        if (error) *error = "pdc '" + pdc.pdc_id + "' references unknown class_suppression '" + id + "'";
        return false;
      }
    }
    for (const auto& id : pdc.instance_suppression_ids) {
      if (inst_ids.find(id) == inst_ids.end()) {
        if (error) *error = "pdc '" + pdc.pdc_id + "' references unknown instance_suppression '" + id + "'";
        return false;
      }
    }
    for (const auto& id : pdc.hybrid_rule_ids) {
      if (hyb_ids.find(id) == hyb_ids.end()) {
        if (error) *error = "pdc '" + pdc.pdc_id + "' references unknown hybrid_rule '" + id + "'";
        return false;
      }
    }
  }

  *out = std::move(spec);
  return true;
}

bool load_interoperability_spec(const std::filesystem::path& path,
                                InteroperabilitySpec* out,
                                std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    if (error) *error = "unable to open interoperability spec file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_interoperability_ini(oss.str(), out, error);
}

std::string format_interoperability_text(const InteroperabilityReport& report) {
  std::ostringstream oss;
  oss << "IHO S-100 INTEROPERABILITY CATALOGUE REPORT\n";
  oss << "catalogue_id=" << report.catalogue_id
      << " edition=" << report.catalogue_edition
      << " verdict=" << verdict_name(report.verdict) << "\n";
  oss << "selection_status=" << selection_status_name(report.selection_status)
      << " requested_level=" << report.requested_level
      << " effective_level=" << report.effective_level
      << " active_pdc=" << (report.active_pdc_id.empty() ? "NONE" : report.active_pdc_id)
      << " radar_overlay=" << (report.radar_overlay_on ? "on" : "off") << "\n";
  oss << "counts input=" << report.total_input_features
      << " emitted=" << report.emitted_count
      << " passthrough=" << report.passed_through_count
      << " interleaved=" << report.interleaved_count
      << " suppressed_class=" << report.suppressed_class_count
      << " suppressed_instance=" << report.suppressed_instance_count
      << " hybrid_emitted=" << report.hybrid_emitted_count
      << " consumed_by_hybrid=" << report.consumed_by_hybrid_count << "\n";
  for (const auto& f : report.output_features) {
    oss << "out id=" << f.feature_id
        << " product=" << f.product_spec
        << " code=" << f.feature_code
        << " plane=" << f.plane_id
        << " order=" << f.plane_order
        << " above_radar=" << (f.above_radar ? "true" : "false")
        << " prio=" << f.drawing_priority
        << " disp=" << disposition_name(f.disposition);
    if (!f.applied_rule_id.empty()) oss << " rule=" << f.applied_rule_id;
    if (!f.hybrid_fc_ref.empty()) oss << " fc=" << f.hybrid_fc_ref;
    if (!f.hybrid_pc_ref.empty()) oss << " pc=" << f.hybrid_pc_ref;
    oss << "\n";
  }
  for (const auto& f : report.suppressed_features) {
    oss << "suppressed id=" << f.feature_id
        << " product=" << f.product_spec
        << " code=" << f.feature_code
        << " disp=" << disposition_name(f.disposition)
        << " rule=" << f.applied_rule_id << "\n";
  }
  return oss.str();
}

}  // namespace s100
