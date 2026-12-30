#include "s100/harmonised_portrayal.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

namespace s100 {

namespace {

std::string trim(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::vector<std::string> split_csv(std::string_view sv) {
  std::vector<std::string> out;
  std::size_t pos = 0;
  while (pos <= sv.size()) {
    const std::size_t comma = sv.find(',', pos);
    const std::string_view tok =
        (comma == std::string_view::npos) ? sv.substr(pos) : sv.substr(pos, comma - pos);
    const std::string t = trim(tok);
    if (!t.empty()) out.push_back(t);
    if (comma == std::string_view::npos) break;
    pos = comma + 1;
  }
  return out;
}

bool parse_bool_strict(std::string_view sv, bool& out) {
  if (sv == "true") {
    out = true;
    return true;
  }
  if (sv == "false") {
    out = false;
    return true;
  }
  return false;
}

bool parse_int_strict(const std::string& s, int& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (!end || *end != '\0') return false;
  out = static_cast<int>(v);
  return true;
}

bool parse_double_strict(const std::string& s, double& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (!end || *end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool parse_system_class_strict(std::string_view sv, HpSystemClass& out) {
  if (sv == "ECDIS") { out = HpSystemClass::Ecdis; return true; }
  if (sv == "INS") { out = HpSystemClass::Ins; return true; }
  if (sv == "NavigationIMO") { out = HpSystemClass::NavigationImo; return true; }
  if (sv == "BridgeNonIMO") { out = HpSystemClass::BridgeNonImo; return true; }
  if (sv == "Other") { out = HpSystemClass::Other; return true; }
  return false;
}

bool parse_operation_mode_strict(std::string_view sv, HpOperationMode& out) {
  if (sv == "RouteMonitoring") { out = HpOperationMode::RouteMonitoring; return true; }
  if (sv == "RoutePlanning") { out = HpOperationMode::RoutePlanning; return true; }
  if (sv == "OtherOperation") { out = HpOperationMode::OtherOperation; return true; }
  return false;
}

bool parse_layer_set_model_strict(std::string_view sv, HpLayerSetModel& out) {
  if (sv == "Fixed") { out = HpLayerSetModel::Fixed; return true; }
  if (sv == "Flexible") { out = HpLayerSetModel::Flexible; return true; }
  return false;
}

bool parse_symbol_source_strict(std::string_view sv, HpSymbolSource& out) {
  if (sv == "IMO_SN243") { out = HpSymbolSource::ImoSn243; return true; }
  if (sv == "IHO_S4") { out = HpSymbolSource::IhoS4; return true; }
  if (sv == "NewSymbology") { out = HpSymbolSource::NewSymbology; return true; }
  return false;
}

bool is_imo_nav_system(HpSystemClass c) {
  return c == HpSystemClass::Ecdis || c == HpSystemClass::Ins || c == HpSystemClass::NavigationImo;
}

} // namespace

const char* hp_verdict_name(HpVerdict v) {
  switch (v) {
    case HpVerdict::Valid: return "Valid";
    case HpVerdict::Warning: return "Warning";
    case HpVerdict::Invalid: return "Invalid";
  }
  return "Invalid";
}

const char* hp_system_class_name(HpSystemClass c) {
  switch (c) {
    case HpSystemClass::Ecdis: return "ECDIS";
    case HpSystemClass::Ins: return "INS";
    case HpSystemClass::NavigationImo: return "NavigationIMO";
    case HpSystemClass::BridgeNonImo: return "BridgeNonIMO";
    case HpSystemClass::Other: return "Other";
  }
  return "Other";
}

const char* hp_operation_mode_name(HpOperationMode m) {
  switch (m) {
    case HpOperationMode::RouteMonitoring: return "RouteMonitoring";
    case HpOperationMode::RoutePlanning: return "RoutePlanning";
    case HpOperationMode::OtherOperation: return "OtherOperation";
  }
  return "OtherOperation";
}

const char* hp_layer_set_model_name(HpLayerSetModel m) {
  switch (m) {
    case HpLayerSetModel::Fixed: return "Fixed";
    case HpLayerSetModel::Flexible: return "Flexible";
  }
  return "Fixed";
}

const char* hp_symbol_source_name(HpSymbolSource s) {
  switch (s) {
    case HpSymbolSource::ImoSn243: return "IMO_SN243";
    case HpSymbolSource::IhoS4: return "IHO_S4";
    case HpSymbolSource::NewSymbology: return "NewSymbology";
  }
  return "IHO_S4";
}

HarmonisedPortrayalReport validate_harmonised_portrayal(const HpHarmonisedProfile& profile) {
  HarmonisedPortrayalReport rep;
  rep.system_class = profile.system_class;
  rep.operation_mode = profile.operation_mode;
  rep.layer_set_model = profile.layer_set_model;
  rep.product_count = static_cast<int>(profile.products.size());
  rep.shared_token_count = static_cast<int>(profile.shared_colour_tokens.size());
  rep.significant_feature_count = static_cast<int>(profile.significant_features.size());
  rep.pick_order_count = static_cast<int>(profile.pick_report_product_order.size());

  auto add = [&](HpIssueSeverity sev, std::string code, std::string subject, std::string msg) {
    rep.issues.push_back(HpValidationIssue{sev, std::move(code), std::move(subject), std::move(msg)});
    if (sev == HpIssueSeverity::Invalid) ++rep.invalid_count;
    else ++rep.warning_count;
  };

  // 1. Product set & uniqueness
  std::map<std::string, const HpProductEntry*> by_id;
  if (profile.products.empty()) {
    add(HpIssueSeverity::Invalid, "InvalidProductRef", "profile.products",
        "harmonised portrayal profile must contain at least one product");
  }
  for (std::size_t i = 0; i < profile.products.size(); ++i) {
    const auto& p = profile.products[i];
    if (p.visible) ++rep.visible_product_count;
    const std::string pid = trim(p.product_id);
    if (pid.empty()) {
      add(HpIssueSeverity::Invalid, "InvalidProductRef", "product[" + std::to_string(i) + "]",
          "product_id must not be empty");
      continue;
    }
    if (!by_id.emplace(pid, &p).second) {
      add(HpIssueSeverity::Invalid, "InvalidProductRef", "product:" + pid,
          "duplicate product_id: " + pid);
    }
  }

  const bool imo_nav = is_imo_nav_system(profile.system_class);

  // Per-product checks (Invalid rules 2, 3, 5, 6; Warning rules 1, 3, 4, 5, 6)
  for (std::size_t i = 0; i < profile.products.size(); ++i) {
    const auto& p = profile.products[i];
    const std::string subj = !trim(p.product_id).empty()
                                 ? ("product:" + trim(p.product_id))
                                 : ("product[" + std::to_string(i) + "]");

    // Rule 2 & Warning 1: S-98 colour conformance
    if (!p.conforms_s98_colours) {
      if (imo_nav) {
        add(HpIssueSeverity::Invalid, "S98ColourNonConformance", subj,
            "IMO navigation system product must conform to S-98 colour tables");
      } else if (profile.system_class == HpSystemClass::BridgeNonImo) {
        add(HpIssueSeverity::Warning, "BridgeNonImoS98Departure", subj,
            "bridge non-IMO system departs from S-98 colour tables");
      }
    }

    // Rule 3: Day / Dusk / Night ambient modes
    if (imo_nav && (!p.supports_day || !p.supports_dusk || !p.supports_night)) {
      add(HpIssueSeverity::Invalid, "MissingAmbientColourMode", subj,
          "IMO navigation system product must support Day, Dusk, and Night modes");
    }

    // Rule 5: ScaleMinMax denominators
    if (p.uses_scale_min_max) {
      if (p.scale_min_denominator < 0 || p.scale_max_denominator < 0) {
        add(HpIssueSeverity::Invalid, "InvalidScaleMinMax", subj,
            "ScaleMinMax denominators must not be negative");
      } else if (p.scale_min_denominator > 0 && p.scale_max_denominator > 0 &&
                 p.scale_min_denominator < p.scale_max_denominator) {
        add(HpIssueSeverity::Invalid, "InvalidScaleMinMax", subj,
            "scale_min_denominator (SCAMIN) must be >= scale_max_denominator (SCAMAX)");
      }
    }

    // Rule 6: Text terminology conflict
    if (p.has_text_conflict) {
      add(HpIssueSeverity::Invalid, "TextTerminologyConflict", subj,
          "product has text or abbreviation conflict with IMO/IHO guidance");
    }

    // Warning 3: Night red symbol ambiguity
    if (p.uses_red_night_symbols && !p.red_symbols_have_distinguishing_shape) {
      add(HpIssueSeverity::Warning, "NightRedSymbolAmbiguity", subj,
          "red night symbols should have distinguishing shapes for night legibility");
    }

    // Warning 4: Missing declutter strategy
    if (p.visible && !p.uses_scale_bands && !p.uses_scale_min_max && !p.uses_interop_catalogue) {
      add(HpIssueSeverity::Warning, "MissingDeclutterStrategy", subj,
          "visible product has no declutter strategy (scale bands, ScaleMinMax, or interop catalogue)");
    }

    // Warning 5: Uncoordinated new symbology
    if (p.symbol_source == HpSymbolSource::NewSymbology &&
        (!p.ncwg_coordinated || !p.combination_tested)) {
      add(HpIssueSeverity::Warning, "UncoordinatedNewSymbology", subj,
          "new symbology should be NCWG-coordinated and combination-tested");
    }

    // Warning 6: Uncoordinated alert specification
    if ((imo_nav || profile.system_class == HpSystemClass::BridgeNonImo) &&
        p.has_alerts && !p.alerts_iho_coordinated) {
      add(HpIssueSeverity::Warning, "UncoordinatedAlertSpec", subj,
          "product alerts should be coordinated through IHO");
    }
  }

  // Shared colour tokens: ref integrity + Warning 2 (ConflictingSharedColourToken)
  std::map<std::string, std::map<std::string, std::set<std::string>>> concept_tokens; // concept -> token -> products
  for (std::size_t i = 0; i < profile.shared_colour_tokens.size(); ++i) {
    const auto& st = profile.shared_colour_tokens[i];
    const std::string subj = "shared_token[" + std::to_string(i) + "]";
    const std::string pid = trim(st.product_id);
    const std::string fc = trim(st.feature_concept);
    const std::string tok = trim(st.colour_token);
    if (pid.empty() || fc.empty() || tok.empty() || by_id.find(pid) == by_id.end()) {
      add(HpIssueSeverity::Invalid, "InvalidProductRef", subj,
          "shared_colour_token must specify a registered product_id, feature_concept, and colour_token");
    } else {
      concept_tokens[fc][tok].insert(pid);
    }
  }
  for (const auto& [concept_name, tok_map] : concept_tokens) {
    if (tok_map.size() > 1) {
      // Check if distinct products disagree
      std::set<std::string> all_prods;
      for (const auto& [tok, prods] : tok_map) {
        all_prods.insert(prods.begin(), prods.end());
      }
      if (all_prods.size() > 1) {
        add(HpIssueSeverity::Warning, "ConflictingSharedColourToken",
            "feature_concept:" + concept_name,
            "different products map feature concept '" + concept_name + "' to conflicting colour tokens");
      }
    }
  }

  // Significant features: ref integrity + Rule 4 (SignificantFeatureCompromised)
  for (std::size_t i = 0; i < profile.significant_features.size(); ++i) {
    const auto& sf = profile.significant_features[i];
    const std::string pid = trim(sf.product_id);
    const std::string fname = trim(sf.feature_name);
    const std::string subj = "significant_feature[" + std::to_string(i) + "]";
    if (pid.empty() || fname.empty() || by_id.find(pid) == by_id.end()) {
      add(HpIssueSeverity::Invalid, "InvalidProductRef", subj,
          "significant_feature must specify a registered product_id and non-empty feature_name");
      continue;
    }
    if (profile.operation_mode == HpOperationMode::RouteMonitoring && (!sf.enabled || sf.obscured)) {
      add(HpIssueSeverity::Invalid, "SignificantFeatureCompromised", pid + ":" + fname,
          "significant feature must remain enabled and unobscured during RouteMonitoring");
    }
  }

  // Rule 7: Pick Report visibility & descending priority order
  std::set<std::string> seen_pick;
  bool have_prev_vis = false;
  int prev_vis_prio = 0;
  std::string prev_vis_id;
  for (std::size_t i = 0; i < profile.pick_report_product_order.size(); ++i) {
    const std::string pid = trim(profile.pick_report_product_order[i]);
    const auto it = by_id.find(pid);
    if (pid.empty() || it == by_id.end()) {
      add(HpIssueSeverity::Invalid, "PickReportInvalidOrder",
          "pick_report_order[" + std::to_string(i) + "]",
          "unknown product_id in pick_report_product_order: " + pid);
      continue;
    }
    if (!seen_pick.insert(pid).second) {
      add(HpIssueSeverity::Invalid, "PickReportInvalidOrder", "pick_report:" + pid,
          "duplicate product_id in pick_report_product_order: " + pid);
      continue;
    }
    const HpProductEntry* prod = it->second;
    if (prod->visible) {
      if (have_prev_vis && prev_vis_prio < prod->screen_layer_priority) {
        add(HpIssueSeverity::Invalid, "PickReportPriorityMismatch", "pick_report:" + pid,
            "visible product '" + pid + "' (priority " + std::to_string(prod->screen_layer_priority) +
                ") appears after lower-priority '" + prev_vis_id + "' (priority " +
                std::to_string(prev_vis_prio) + ")");
      }
      have_prev_vis = true;
      prev_vis_prio = prod->screen_layer_priority;
      prev_vis_id = pid;
    }
  }
  for (const auto& [pid, prod] : by_id) {
    if (prod->visible && seen_pick.find(pid) == seen_pick.end()) {
      add(HpIssueSeverity::Invalid, "PickReportMissingProduct", "pick_report:" + pid,
          "visible product '" + pid + "' is missing from pick_report_product_order");
    }
  }

  // Rule 8: ECDIS RouteMonitoring effective display area >= 270x270 mm
  if (profile.system_class == HpSystemClass::Ecdis &&
      profile.operation_mode == HpOperationMode::RouteMonitoring) {
    if (!std::isfinite(profile.display.width_mm) || !std::isfinite(profile.display.height_mm) ||
        profile.display.width_mm < 270.0 || profile.display.height_mm < 270.0) {
      add(HpIssueSeverity::Invalid, "DisplayAreaTooSmall", "display.size_mm",
          "ECDIS RouteMonitoring requires effective display area >= 270x270 mm");
    }
  }

  // Rule 9: RGB 256 luminance steps
  if (profile.display.r_steps < 256 || profile.display.g_steps < 256 || profile.display.b_steps < 256) {
    add(HpIssueSeverity::Invalid, "InsufficientRgbLuminanceSteps", "display.rgb_steps",
        "display must provide at least 256 luminance steps for each RGB channel");
  }

  // Rule 10: Night black level control & colour discrimination
  if (imo_nav &&
      (!profile.display.blacker_than_black_supported || !profile.display.colour_discrimination_verified)) {
    add(HpIssueSeverity::Invalid, "MissingNightBlackLevelControl", "display.night_control",
        "IMO navigation system requires blacker-than-black support and verified colour discrimination");
  }

  if (rep.invalid_count > 0) rep.verdict = HpVerdict::Invalid;
  else if (rep.warning_count > 0) rep.verdict = HpVerdict::Warning;
  else rep.verdict = HpVerdict::Valid;
  return rep;
}

bool parse_harmonised_portrayal_ini(std::string_view text, HpHarmonisedProfile& out, std::string& error) {
  error.clear();
  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  HpHarmonisedProfile prof;
  enum class Section { None, Profile, Display, Product, SharedToken, SignificantFeature };
  Section sec = Section::None;
  bool seen_profile = false;

  std::istringstream iss{std::string(text)};
  std::string raw;
  int line_no = 0;
  while (std::getline(iss, raw)) {
    ++line_no;
    if (!raw.empty() && raw.back() == '\r') raw.pop_back();
    const std::string line = trim(raw);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      const std::string name = trim(std::string_view(line).substr(1, line.size() - 2));
      if (name == "profile") {
        if (seen_profile) {
          error = "line " + std::to_string(line_no) + ": duplicate [profile] section";
          return false;
        }
        seen_profile = true;
        sec = Section::Profile;
      } else if (name == "display") {
        sec = Section::Display;
      } else if (name == "product") {
        prof.products.emplace_back();
        sec = Section::Product;
      } else if (name == "shared_token") {
        prof.shared_colour_tokens.emplace_back();
        sec = Section::SharedToken;
      } else if (name == "significant_feature") {
        prof.significant_features.emplace_back();
        sec = Section::SignificantFeature;
      } else {
        error = "line " + std::to_string(line_no) + ": unknown section [" + name + "]";
        return false;
      }
      continue;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos || sec == Section::None) {
      error = "line " + std::to_string(line_no) + ": expected key=value inside a section";
      return false;
    }
    const std::string key = trim(std::string_view(line).substr(0, eq));
    const std::string val = trim(std::string_view(line).substr(eq + 1));

    auto parse_display_kv = [&](const std::string& k, const std::string& v) -> int {
      // returns 1=handled ok, 0=not display key, -1=error
      if (k == "width_mm") {
        if (!parse_double_strict(v, prof.display.width_mm)) {
          error = "line " + std::to_string(line_no) + ": invalid width_mm '" + v + "'";
          return -1;
        }
        return 1;
      }
      if (k == "height_mm") {
        if (!parse_double_strict(v, prof.display.height_mm)) {
          error = "line " + std::to_string(line_no) + ": invalid height_mm '" + v + "'";
          return -1;
        }
        return 1;
      }
      if (k == "r_steps") {
        if (!parse_int_strict(v, prof.display.r_steps)) {
          error = "line " + std::to_string(line_no) + ": invalid r_steps '" + v + "'";
          return -1;
        }
        return 1;
      }
      if (k == "g_steps") {
        if (!parse_int_strict(v, prof.display.g_steps)) {
          error = "line " + std::to_string(line_no) + ": invalid g_steps '" + v + "'";
          return -1;
        }
        return 1;
      }
      if (k == "b_steps") {
        if (!parse_int_strict(v, prof.display.b_steps)) {
          error = "line " + std::to_string(line_no) + ": invalid b_steps '" + v + "'";
          return -1;
        }
        return 1;
      }
      if (k == "blacker_than_black_supported") {
        if (!parse_bool_strict(v, prof.display.blacker_than_black_supported)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + v + "'";
          return -1;
        }
        return 1;
      }
      if (k == "colour_discrimination_verified") {
        if (!parse_bool_strict(v, prof.display.colour_discrimination_verified)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + v + "'";
          return -1;
        }
        return 1;
      }
      return 0;
    };

    if (sec == Section::Profile) {
      const int disp = parse_display_kv(key, val);
      if (disp < 0) return false;
      if (disp > 0) continue;
      if (key == "profile_name" || key == "name") prof.profile_name = val;
      else if (key == "system_class") {
        if (!parse_system_class_strict(val, prof.system_class)) {
          error = "line " + std::to_string(line_no) + ": invalid system_class '" + val + "'";
          return false;
        }
      } else if (key == "operation_mode") {
        if (!parse_operation_mode_strict(val, prof.operation_mode)) {
          error = "line " + std::to_string(line_no) + ": invalid operation_mode '" + val + "'";
          return false;
        }
      } else if (key == "layer_set_model") {
        if (!parse_layer_set_model_strict(val, prof.layer_set_model)) {
          error = "line " + std::to_string(line_no) + ": invalid layer_set_model '" + val + "'";
          return false;
        }
      } else if (key == "pick_report_order" || key == "pick_report_product_order") {
        prof.pick_report_product_order = split_csv(val);
      } else {
        error = "line " + std::to_string(line_no) + ": unknown key '" + key + "' in [profile]";
        return false;
      }
    } else if (sec == Section::Display) {
      const int disp = parse_display_kv(key, val);
      if (disp < 0) return false;
      if (disp == 0) {
        error = "line " + std::to_string(line_no) + ": unknown key '" + key + "' in [display]";
        return false;
      }
    } else if (sec == Section::Product) {
      auto& p = prof.products.back();
      if (key == "product_id") p.product_id = val;
      else if (key == "visible") {
        if (!parse_bool_strict(val, p.visible)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "screen_layer_priority") {
        if (!parse_int_strict(val, p.screen_layer_priority)) {
          error = "line " + std::to_string(line_no) + ": invalid screen_layer_priority '" + val + "'";
          return false;
        }
      } else if (key == "conforms_s98_colours") {
        if (!parse_bool_strict(val, p.conforms_s98_colours)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "supports_day") {
        if (!parse_bool_strict(val, p.supports_day)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "supports_dusk") {
        if (!parse_bool_strict(val, p.supports_dusk)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "supports_night") {
        if (!parse_bool_strict(val, p.supports_night)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "uses_red_night_symbols") {
        if (!parse_bool_strict(val, p.uses_red_night_symbols)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "red_symbols_have_distinguishing_shape") {
        if (!parse_bool_strict(val, p.red_symbols_have_distinguishing_shape)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "uses_scale_bands") {
        if (!parse_bool_strict(val, p.uses_scale_bands)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "uses_scale_min_max") {
        if (!parse_bool_strict(val, p.uses_scale_min_max)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "scale_min_denominator") {
        if (!parse_int_strict(val, p.scale_min_denominator)) {
          error = "line " + std::to_string(line_no) + ": invalid scale_min_denominator '" + val + "'";
          return false;
        }
      } else if (key == "scale_max_denominator") {
        if (!parse_int_strict(val, p.scale_max_denominator)) {
          error = "line " + std::to_string(line_no) + ": invalid scale_max_denominator '" + val + "'";
          return false;
        }
      } else if (key == "uses_interop_catalogue") {
        if (!parse_bool_strict(val, p.uses_interop_catalogue)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "symbol_source") {
        if (!parse_symbol_source_strict(val, p.symbol_source)) {
          error = "line " + std::to_string(line_no) + ": invalid symbol_source '" + val + "'";
          return false;
        }
      } else if (key == "ncwg_coordinated") {
        if (!parse_bool_strict(val, p.ncwg_coordinated)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "combination_tested") {
        if (!parse_bool_strict(val, p.combination_tested)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "has_text_conflict") {
        if (!parse_bool_strict(val, p.has_text_conflict)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "has_alerts") {
        if (!parse_bool_strict(val, p.has_alerts)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "alerts_iho_coordinated") {
        if (!parse_bool_strict(val, p.alerts_iho_coordinated)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else {
        error = "line " + std::to_string(line_no) + ": unknown key '" + key + "' in [product]";
        return false;
      }
    } else if (sec == Section::SharedToken) {
      auto& st = prof.shared_colour_tokens.back();
      if (key == "product_id") st.product_id = val;
      else if (key == "feature_concept") st.feature_concept = val;
      else if (key == "colour_token") st.colour_token = val;
      else {
        error = "line " + std::to_string(line_no) + ": unknown key '" + key + "' in [shared_token]";
        return false;
      }
    } else if (sec == Section::SignificantFeature) {
      auto& sf = prof.significant_features.back();
      if (key == "product_id") sf.product_id = val;
      else if (key == "feature_name") sf.feature_name = val;
      else if (key == "enabled") {
        if (!parse_bool_strict(val, sf.enabled)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "obscured") {
        if (!parse_bool_strict(val, sf.obscured)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else {
        error = "line " + std::to_string(line_no) + ": unknown key '" + key + "' in [significant_feature]";
        return false;
      }
    }
  }

  if (!seen_profile) {
    error = "missing [profile] section in harmonised portrayal INI";
    return false;
  }
  out = std::move(prof);
  return true;
}

bool load_harmonised_portrayal_file(const std::string& path, HpHarmonisedProfile& out, std::string& error) {
  std::ifstream in(path, std::ios::in | std::ios::binary);
  if (!in.is_open()) {
    error = "cannot open file: " + path;
    return false;
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  return parse_harmonised_portrayal_ini(ss.str(), out, error);
}

std::string format_harmonised_portrayal_summary(const HarmonisedPortrayalReport& report) {
  std::ostringstream out;
  out << "S-100 Part 16a Harmonised Portrayal Report\n";
  out << "verdict=" << hp_verdict_name(report.verdict) << "\n";
  out << "system_class=" << hp_system_class_name(report.system_class) << "\n";
  out << "operation_mode=" << hp_operation_mode_name(report.operation_mode) << "\n";
  out << "layer_set_model=" << hp_layer_set_model_name(report.layer_set_model) << "\n";
  out << "products=" << report.product_count << "\n";
  out << "visible_products=" << report.visible_product_count << "\n";
  out << "shared_tokens=" << report.shared_token_count << "\n";
  out << "significant_features=" << report.significant_feature_count << "\n";
  out << "pick_order_count=" << report.pick_order_count << "\n";
  out << "invalid_issues=" << report.invalid_count << "\n";
  out << "warning_issues=" << report.warning_count << "\n";
  for (const auto& i : report.issues) {
    out << "issue=" << (i.severity == HpIssueSeverity::Invalid ? "Invalid" : "Warning")
        << "|" << i.code << "|" << i.subject << "|" << i.message << "\n";
  }
  return out.str();
}

} // namespace s100
