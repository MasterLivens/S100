#include "s100/dual_fuel.hpp"

#include <cctype>
#include <fstream>
#include <locale>
#include <sstream>
#include <unordered_map>

namespace s100 {

namespace {

std::string trim_ascii(const std::string& s) {
  std::size_t b = 0;
  while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  std::size_t e = s.size();
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

std::string to_upper_ascii(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  }
  return s;
}

std::string to_lower_ascii(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

std::string compact_key(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    if (std::isalnum(static_cast<unsigned char>(c))) {
      out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
  }
  return out;
}

bool parse_bool_strict(const std::string& val, bool* out) {
  const std::string l = to_lower_ascii(trim_ascii(val));
  if (l == "true" || l == "1" || l == "yes" || l == "on") {
    *out = true;
    return true;
  }
  if (l == "false" || l == "0" || l == "no" || l == "off") {
    *out = false;
    return true;
  }
  return false;
}

const char* window_mode_str(DualFuelWindowMode mode) {
  switch (mode) {
    case DualFuelWindowMode::Empty:
      return "EMPTY";
    case DualFuelWindowMode::PureS101:
      return "PURE_S101";
    case DualFuelWindowMode::PureS57:
      return "PURE_S57";
    case DualFuelWindowMode::MixedDualFuel:
      return "MIXED_DUAL_FUEL";
  }
  return "EMPTY";
}

const char* enc_base_str(EncBaseKind k) {
  return (k == EncBaseKind::S101) ? "S-101" : "S-57";
}

const char* domain_str(DualFuelFunctionDomain d) {
  switch (d) {
    case DualFuelFunctionDomain::ImoCommon:
      return "IMO_COMMON";
    case DualFuelFunctionDomain::S100Exclusive:
      return "S100_EXCLUSIVE";
    case DualFuelFunctionDomain::S57Exclusive:
      return "S57_EXCLUSIVE";
  }
  return "S100_EXCLUSIVE";
}

const char* gate_status_str(FunctionGateStatus s) {
  switch (s) {
    case FunctionGateStatus::Active:
      return "ACTIVE";
    case FunctionGateStatus::InactiveByRequest:
      return "INACTIVE";
    case FunctionGateStatus::Deactivated:
      return "DEACTIVATED";
    case FunctionGateStatus::NotApplicable:
      return "N/A";
  }
  return "N/A";
}

const char* interaction_str(OverlayInteractionKind k) {
  switch (k) {
    case OverlayInteractionKind::DisplayOnly:
      return "DISPLAY_ONLY";
    case OverlayInteractionKind::Esc:
      return "ESC";
    case OverlayInteractionKind::Wla:
      return "WLA";
  }
  return "DISPLAY_ONLY";
}

const char* overlay_verdict_str(OverlayVerdict v) {
  switch (v) {
    case OverlayVerdict::FullInteroperability:
      return "FULL_INTEROP";
    case OverlayVerdict::NonInteractingOverlay:
      return "NON_INTERACTING";
    case OverlayVerdict::BlockedOverS57:
      return "BLOCKED_OVER_S57";
  }
  return "BLOCKED_OVER_S57";
}

}  // namespace

DualFuelFunctionDomain classify_dual_fuel_function(const std::string& name) {
  const std::string k = compact_key(name);
  if (k == "scaleboundary" || k == "limitsofdata" || k == "safetycontour" ||
      k == "depthzones" || k == "updateidentification" || k == "legend") {
    return DualFuelFunctionDomain::ImoCommon;
  }
  if (k == "nationallanguage") {
    return DualFuelFunctionDomain::S57Exclusive;
  }
  // Known S-100 exclusive + conservative default for unknown S-100 extensions
  return DualFuelFunctionDomain::S100Exclusive;
}

DualFuelReport evaluate_dual_fuel(const DualFuelScenario& scenario) {
  DualFuelReport report;
  report.viewport_id = scenario.viewport_id.empty() ? "default-viewport" : scenario.viewport_id;
  report.partitions = scenario.partitions;

  std::unordered_map<std::string, EncBaseKind> part_map;
  for (const auto& p : scenario.partitions) {
    part_map[p.id] = p.base_kind;
    if (p.base_kind == EncBaseKind::S101) {
      ++report.s101_partition_count;
    } else {
      ++report.s57_partition_count;
    }
  }

  const bool has_s101 = report.s101_partition_count > 0;
  const bool has_s57 = report.s57_partition_count > 0;
  if (has_s101 && has_s57) {
    report.mode = DualFuelWindowMode::MixedDualFuel;
  } else if (has_s101) {
    report.mode = DualFuelWindowMode::PureS101;
  } else if (has_s57) {
    report.mode = DualFuelWindowMode::PureS57;
  } else {
    report.mode = DualFuelWindowMode::Empty;
  }

  // 1. Function gating & §10.2 language domain segregation
  report.function_assessments.reserve(scenario.functions.size());
  for (const auto& req : scenario.functions) {
    DualFuelFunctionAssessment a;
    a.function_name = trim_ascii(req.name);
    a.domain = classify_dual_fuel_function(a.function_name);
    a.requested_enabled = req.requested_enabled;

    const std::string ck = compact_key(a.function_name);
    if (a.domain == DualFuelFunctionDomain::ImoCommon) {
      a.s101_status = has_s101
                          ? (req.requested_enabled ? FunctionGateStatus::Active
                                                   : FunctionGateStatus::InactiveByRequest)
                          : FunctionGateStatus::NotApplicable;
      a.s57_status = has_s57
                         ? (req.requested_enabled ? FunctionGateStatus::Active
                                                  : FunctionGateStatus::InactiveByRequest)
                         : FunctionGateStatus::NotApplicable;
      a.reason = req.requested_enabled
                     ? "IMO common function active on all present ENC partitions"
                     : "IMO common function disabled by user request";
    } else if (a.domain == DualFuelFunctionDomain::S100Exclusive) {
      a.s101_status = has_s101
                          ? (req.requested_enabled ? FunctionGateStatus::Active
                                                   : FunctionGateStatus::InactiveByRequest)
                          : FunctionGateStatus::NotApplicable;
      if (has_s57) {
        a.s57_status = FunctionGateStatus::Deactivated;
        if (req.requested_enabled) {
          ++report.s57_deactivated_function_count;
        }
      } else {
        a.s57_status = FunctionGateStatus::NotApplicable;
      }

      if (ck == "enhancedsafetycontour" || ck == "esc" ||
          ck == "waterleveladjustment" || ck == "wla") {
        a.reason = "S-98 §18.2: ESC/WLA prohibited over S-57";
      } else if (ck == "preferredlanguage") {
        a.reason = "S-98 §10.2: PreferredLanguage applies to S-100/S-101 only";
      } else {
        a.reason = "S-98 §18.2: S-100-exclusive function deactivated over S-57";
      }
    } else {
      // S57Exclusive (NationalLanguage)
      a.s101_status = FunctionGateStatus::NotApplicable;
      a.s57_status = has_s57
                         ? (req.requested_enabled ? FunctionGateStatus::Active
                                                  : FunctionGateStatus::InactiveByRequest)
                         : FunctionGateStatus::NotApplicable;
      a.reason = "S-98 §10.2: NationalLanguage applies to S-57 ENC only";
    }

    report.function_assessments.push_back(std::move(a));
  }

  // 2. Non-ENC S-100 overlay governance
  report.overlay_assessments.reserve(scenario.overlays.size());
  for (const auto& ov : scenario.overlays) {
    DualFuelOverlayAssessment a;
    a.overlay = ov;
    a.overlay.product = to_upper_ascii(trim_ascii(ov.product));
    auto it = part_map.find(ov.target_partition_id);
    if (it != part_map.end()) {
      a.target_base_kind = it->second;
    } else {
      // Conservative fallback if called programmatically without INI validation
      a.target_base_kind = EncBaseKind::S57;
    }

    if (a.target_base_kind == EncBaseKind::S101) {
      a.verdict = OverlayVerdict::FullInteroperability;
      a.reason = "S-100 overlay over S-101 partition: full interoperability permitted";
    } else {
      if (ov.interaction == OverlayInteractionKind::DisplayOnly) {
        a.verdict = OverlayVerdict::NonInteractingOverlay;
        ++report.non_interacting_overlay_count;
        a.reason = "S-98 §18.2: non-interacting overlay allowed over S-57 (does not modify S-57 base)";
      } else {
        a.verdict = OverlayVerdict::BlockedOverS57;
        ++report.blocked_overlay_count;
        a.reason = "S-98 §18.2: ESC/WLA interaction blocked over S-57";
      }
    }

    report.overlay_assessments.push_back(std::move(a));
  }

  // 3. Combined viewing groups
  report.viewing_group_assessments.reserve(scenario.viewing_groups.size());
  for (const auto& vg : scenario.viewing_groups) {
    DualFuelViewingGroupAssessment a;
    a.group = vg;
    if (vg.scope == ViewingGroupScope::SharedS57AndS100) {
      ++report.shared_viewing_group_count;
      a.s100_effective_enabled = vg.enabled;
      a.s57_effective_enabled = vg.enabled;
      a.s57_applicable = true;
      a.synchronized = (a.s100_effective_enabled == a.s57_effective_enabled);
      a.status_label = "SHARED_SYNC";
      if (!a.synchronized) report.all_shared_viewing_groups_synced = false;
    } else {
      a.s100_effective_enabled = vg.enabled;
      a.s57_effective_enabled = false;
      a.s57_applicable = false;
      a.synchronized = true;
      a.status_label = "S100_ONLY_INACTIVE_S57";
    }
    report.viewing_group_assessments.push_back(std::move(a));
  }

  return report;
}

bool parse_dual_fuel_spec_text(const std::string& text,
                               DualFuelScenario* out,
                               std::string* error) {
  if (!out) {
    if (error) *error = "Null DualFuelScenario output pointer";
    return false;
  }
  *out = DualFuelScenario{};

  enum class SectionKind { None, Viewport, Partition, Overlay, Function, ViewingGroup };
  SectionKind cur = SectionKind::None;

  DualFuelPartition cur_part;
  bool p_id = false, p_base = false;

  DualFuelOverlay cur_ov;
  bool o_id = false, o_prod = false, o_target = false;

  DualFuelFunctionRequest cur_fn;
  bool f_name = false;

  DualFuelViewingGroupRequest cur_vg;
  bool v_id = false, v_scope = false;

  auto flush = [&](int line_no) -> bool {
    if (cur == SectionKind::None || cur == SectionKind::Viewport) return true;
    if (cur == SectionKind::Partition) {
      if (!p_id || !p_base) {
        if (error) {
          *error = "[partition] ending before line " + std::to_string(line_no) +
                   " missing required key(s) (id, base)";
        }
        return false;
      }
      out->partitions.push_back(cur_part);
      return true;
    }
    if (cur == SectionKind::Overlay) {
      if (!o_id || !o_prod || !o_target) {
        if (error) {
          *error = "[overlay] ending before line " + std::to_string(line_no) +
                   " missing required key(s) (id, product, target_partition)";
        }
        return false;
      }
      out->overlays.push_back(cur_ov);
      return true;
    }
    if (cur == SectionKind::Function) {
      if (!f_name) {
        if (error) {
          *error = "[function] ending before line " + std::to_string(line_no) +
                   " missing required key (name)";
        }
        return false;
      }
      out->functions.push_back(cur_fn);
      return true;
    }
    if (cur == SectionKind::ViewingGroup) {
      if (!v_id || !v_scope) {
        if (error) {
          *error = "[viewing_group] ending before line " + std::to_string(line_no) +
                   " missing required key(s) (id, scope)";
        }
        return false;
      }
      out->viewing_groups.push_back(cur_vg);
      return true;
    }
    return true;
  };

  auto reset = [&](SectionKind k) {
    cur = k;
    cur_part = DualFuelPartition{};
    p_id = p_base = false;
    cur_ov = DualFuelOverlay{};
    o_id = o_prod = o_target = false;
    cur_fn = DualFuelFunctionRequest{};
    f_name = false;
    cur_vg = DualFuelViewingGroupRequest{};
    v_id = v_scope = false;
  };

  std::istringstream iss(text);
  std::string line;
  int line_no = 0;
  while (std::getline(iss, line)) {
    ++line_no;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const std::string t = trim_ascii(line);
    if (t.empty() || t[0] == '#' || t[0] == ';') continue;

    if (t.front() == '[' && t.back() == ']') {
      if (!flush(line_no)) return false;
      const std::string sec = to_lower_ascii(trim_ascii(t.substr(1, t.size() - 2)));
      if (sec == "viewport") {
        reset(SectionKind::Viewport);
      } else if (sec == "partition") {
        reset(SectionKind::Partition);
      } else if (sec == "overlay") {
        reset(SectionKind::Overlay);
      } else if (sec == "function") {
        reset(SectionKind::Function);
      } else if (sec == "viewing_group") {
        reset(SectionKind::ViewingGroup);
      } else {
        if (error) *error = "Line " + std::to_string(line_no) + ": unknown section [" + sec + "]";
        return false;
      }
      continue;
    }

    if (cur == SectionKind::None) {
      if (error) *error = "Line " + std::to_string(line_no) + ": key-value pair outside section";
      return false;
    }

    const std::size_t eq = t.find('=');
    if (eq == std::string::npos) {
      if (error) *error = "Line " + std::to_string(line_no) + ": expected key = value";
      return false;
    }
    const std::string key = to_lower_ascii(trim_ascii(t.substr(0, eq)));
    const std::string val = trim_ascii(t.substr(eq + 1));

    if (cur == SectionKind::Viewport) {
      if (key == "id") {
        out->viewport_id = val;
      } else {
        if (error) *error = "Line " + std::to_string(line_no) + ": unknown [viewport] key '" + key + "'";
        return false;
      }
    } else if (cur == SectionKind::Partition) {
      if (key == "id") {
        if (val.empty()) {
          if (error) *error = "Line " + std::to_string(line_no) + ": empty partition id";
          return false;
        }
        cur_part.id = val;
        p_id = true;
      } else if (key == "base") {
        const std::string u = to_upper_ascii(val);
        if (u == "S-101" || u == "S101") {
          cur_part.base_kind = EncBaseKind::S101;
          p_base = true;
        } else if (u == "S-57" || u == "S57") {
          cur_part.base_kind = EncBaseKind::S57;
          p_base = true;
        } else {
          if (error) *error = "Line " + std::to_string(line_no) + ": invalid partition base '" + val + "'";
          return false;
        }
      } else if (key == "area") {
        cur_part.area_label = val;
      } else {
        if (error) *error = "Line " + std::to_string(line_no) + ": unknown [partition] key '" + key + "'";
        return false;
      }
    } else if (cur == SectionKind::Overlay) {
      if (key == "id") {
        if (val.empty()) {
          if (error) *error = "Line " + std::to_string(line_no) + ": empty overlay id";
          return false;
        }
        cur_ov.id = val;
        o_id = true;
      } else if (key == "product") {
        if (val.empty()) {
          if (error) *error = "Line " + std::to_string(line_no) + ": empty overlay product";
          return false;
        }
        cur_ov.product = to_upper_ascii(val);
        o_prod = true;
      } else if (key == "target_partition") {
        if (val.empty()) {
          if (error) *error = "Line " + std::to_string(line_no) + ": empty target_partition";
          return false;
        }
        cur_ov.target_partition_id = val;
        o_target = true;
      } else if (key == "interaction") {
        const std::string l = to_lower_ascii(val);
        if (l == "display_only" || l == "displayonly") {
          cur_ov.interaction = OverlayInteractionKind::DisplayOnly;
        } else if (l == "esc") {
          cur_ov.interaction = OverlayInteractionKind::Esc;
        } else if (l == "wla") {
          cur_ov.interaction = OverlayInteractionKind::Wla;
        } else {
          if (error) *error = "Line " + std::to_string(line_no) + ": invalid interaction '" + val + "'";
          return false;
        }
      } else {
        if (error) *error = "Line " + std::to_string(line_no) + ": unknown [overlay] key '" + key + "'";
        return false;
      }
    } else if (cur == SectionKind::Function) {
      if (key == "name") {
        if (val.empty()) {
          if (error) *error = "Line " + std::to_string(line_no) + ": empty function name";
          return false;
        }
        cur_fn.name = val;
        f_name = true;
      } else if (key == "enabled") {
        bool b = true;
        if (!parse_bool_strict(val, &b)) {
          if (error) *error = "Line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
        cur_fn.requested_enabled = b;
      } else {
        if (error) *error = "Line " + std::to_string(line_no) + ": unknown [function] key '" + key + "'";
        return false;
      }
    } else if (cur == SectionKind::ViewingGroup) {
      if (key == "id") {
        if (val.empty()) {
          if (error) *error = "Line " + std::to_string(line_no) + ": empty viewing_group id";
          return false;
        }
        cur_vg.group_id = val;
        v_id = true;
      } else if (key == "label") {
        cur_vg.label = val;
      } else if (key == "scope") {
        const std::string l = to_lower_ascii(val);
        if (l == "shared" || l == "shared_s57_and_s100") {
          cur_vg.scope = ViewingGroupScope::SharedS57AndS100;
          v_scope = true;
        } else if (l == "s100_only" || l == "s100only") {
          cur_vg.scope = ViewingGroupScope::S100Only;
          v_scope = true;
        } else {
          if (error) *error = "Line " + std::to_string(line_no) + ": invalid viewing_group scope '" + val + "'";
          return false;
        }
      } else if (key == "enabled") {
        bool b = true;
        if (!parse_bool_strict(val, &b)) {
          if (error) *error = "Line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
        cur_vg.enabled = b;
      } else {
        if (error) *error = "Line " + std::to_string(line_no) + ": unknown [viewing_group] key '" + key + "'";
        return false;
      }
    }
  }

  if (!flush(line_no + 1)) return false;

  if (out->partitions.empty()) {
    if (error) *error = "Dual-fuel spec must define at least one [partition]";
    return false;
  }

  // Validate all overlay target_partition references exist
  std::unordered_map<std::string, bool> known_parts;
  for (const auto& p : out->partitions) {
    known_parts[p.id] = true;
  }
  for (const auto& ov : out->overlays) {
    if (known_parts.find(ov.target_partition_id) == known_parts.end()) {
      if (error) {
        *error = "Overlay '" + ov.id + "' references unknown target_partition '" +
                 ov.target_partition_id + "'";
      }
      return false;
    }
  }

  return true;
}

bool load_dual_fuel_spec_file(const std::filesystem::path& path,
                              DualFuelScenario* out,
                              std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "Cannot open dual-fuel spec file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_dual_fuel_spec_text(oss.str(), out, error);
}

std::string format_dual_fuel_text(const DualFuelReport& report) {
  std::ostringstream oss;
  oss.imbue(std::locale::classic());

  oss << "Dual-Fuel Systems Report (IHO S-98 §18 & §10.2)\n";
  oss << "Viewport: " << report.viewport_id
      << " | Mode: " << window_mode_str(report.mode) << "\n";
  oss << "Partitions: S-101=" << report.s101_partition_count
      << ", S-57=" << report.s57_partition_count << "\n";
  oss << "S-57 Deactivated Functions: " << report.s57_deactivated_function_count
      << " | Blocked Overlays: " << report.blocked_overlay_count
      << " | Non-Interacting Overlays: " << report.non_interacting_overlay_count
      << " | Shared Viewing Groups Synced: "
      << (report.all_shared_viewing_groups_synced ? "YES" : "NO")
      << " (" << report.shared_viewing_group_count << ")\n";

  oss << "\n[Partitions]\n";
  for (const auto& p : report.partitions) {
    oss << p.id << " | " << enc_base_str(p.base_kind);
    if (!p.area_label.empty()) oss << " | " << p.area_label;
    oss << "\n";
  }

  oss << "\n[Function Gating]\n";
  for (const auto& f : report.function_assessments) {
    oss << f.function_name << " | " << domain_str(f.domain)
        << " | req=" << (f.requested_enabled ? "ON" : "OFF")
        << " | S-101=" << gate_status_str(f.s101_status)
        << " | S-57=" << gate_status_str(f.s57_status)
        << " | " << f.reason << "\n";
  }

  oss << "\n[Overlays]\n";
  for (const auto& o : report.overlay_assessments) {
    oss << o.overlay.id << " | " << o.overlay.product
        << " | target=" << o.overlay.target_partition_id
        << " (" << enc_base_str(o.target_base_kind) << ")"
        << " | " << interaction_str(o.overlay.interaction)
        << " | " << overlay_verdict_str(o.verdict)
        << " | " << o.reason << "\n";
  }

  oss << "\n[Combined Viewing Groups]\n";
  for (const auto& v : report.viewing_group_assessments) {
    oss << v.group.group_id;
    if (!v.group.label.empty()) oss << " (" << v.group.label << ")";
    oss << " | S-100=" << (v.s100_effective_enabled ? "ON" : "OFF")
        << " | S-57=" << (v.s57_applicable ? (v.s57_effective_enabled ? "ON" : "OFF") : "N/A")
        << " | " << v.status_label << "\n";
  }

  return oss.str();
}

}  // namespace s100
