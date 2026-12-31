#include "s100/feature_info_pick.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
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

std::string to_lower(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (char ch : sv) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
  }
  return out;
}

bool parse_bool_str(std::string_view sv, bool& out) {
  const std::string low = to_lower(trim(sv));
  if (low == "1" || low == "true" || low == "yes" || low == "on") {
    out = true;
    return true;
  }
  if (low == "0" || low == "false" || low == "no" || low == "off") {
    out = false;
    return true;
  }
  return false;
}

bool parse_int_str(std::string_view sv, int& out) {
  const std::string s = trim(sv);
  if (s.empty()) return false;
  try {
    std::size_t pos = 0;
    const int val = std::stoi(s, &pos);
    if (pos != s.size()) return false;
    out = val;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_geometry_str(std::string_view sv, FipGeometryKind& out) {
  const std::string low = to_lower(trim(sv));
  if (low == "point") {
    out = FipGeometryKind::Point;
    return true;
  }
  if (low == "curve" || low == "line") {
    out = FipGeometryKind::Curve;
    return true;
  }
  if (low == "surface" || low == "area") {
    out = FipGeometryKind::Surface;
    return true;
  }
  return false;
}

std::vector<std::string> split_csv(std::string_view sv) {
  std::vector<std::string> out;
  std::size_t pos = 0;
  while (pos <= sv.size()) {
    std::size_t comma = sv.find(',', pos);
    std::string tok = trim((comma == std::string_view::npos)
                               ? sv.substr(pos)
                               : sv.substr(pos, comma - pos));
    if (!tok.empty()) out.push_back(tok);
    if (comma == std::string_view::npos) break;
    pos = comma + 1;
  }
  return out;
}

void add_issue(FeatureInfoPickReport& r,
               FipIssueSeverity sev,
               const std::string& code,
               const std::string& subject,
               const std::string& message) {
  r.issues.push_back({sev, code, subject, message});
  if (sev == FipIssueSeverity::Invalid) {
    ++r.invalid_count;
  } else {
    ++r.warning_count;
  }
}

}  // namespace

const char* fip_verdict_name(FipVerdict v) {
  switch (v) {
    case FipVerdict::Valid: return "Valid";
    case FipVerdict::Warning: return "Warning";
    case FipVerdict::Invalid: return "Invalid";
  }
  return "Invalid";
}

const char* fip_geometry_name(FipGeometryKind g) {
  switch (g) {
    case FipGeometryKind::Point: return "Point";
    case FipGeometryKind::Curve: return "Curve";
    case FipGeometryKind::Surface: return "Surface";
  }
  return "Point";
}

FipScenario builtin_s164_feature_info_pick_scenario() {
  FipScenario s;
  s.scenario_name = "IHO S-164 §4.4 Feature Information Suite";
  s.dismiss_clears_text = true;
  s.hover_over_enabled = true;
  s.excluded_param_groups = {"InternalDebug", "VendorRaw"};

  // Priority 8 Point (Buoy Lateral + Light association)
  FipPickItem buoy;
  buoy.item_id = "PICK_BUOY_1";
  buoy.feature_name = "Lateral Buoy";
  buoy.geometry = FipGeometryKind::Point;
  buoy.drawing_priority = 8;
  buoy.layer_enabled = true;
  buoy.is_meta_feature = false;
  buoy.has_visual_symbol = true;
  buoy.spatial_accuracy_applicable = true;
  buoy.has_spatial_accuracy = true;
  buoy.feature_association_expected = true;
  buoy.has_feature_association = true;
  buoy.plain_language_explanation = "Port hand lateral mark with associated flashing red light";
  buoy.attributes.push_back({"Category of Lateral Mark", "Port Hand Lateral Mark", true, false, false, false, false, "", "NavAid"});
  buoy.attributes.push_back({"Light Range", "5 NM", false, false, true, false, true, "NM", "NavAid"});
  s.reported_items.push_back(buoy);

  // Priority 6 Point -> Curve tie-break pair
  FipPickItem light;
  light.item_id = "PICK_LIGHT_1";
  light.feature_name = "Light All Around";
  light.geometry = FipGeometryKind::Point;
  light.drawing_priority = 6;
  light.layer_enabled = true;
  light.spatial_accuracy_applicable = true;
  light.has_spatial_accuracy = true;
  light.plain_language_explanation = "All-around navigation light sector";
  light.attributes.push_back({"Height", "12 m", false, false, true, false, true, "m", "NavAid"});
  s.reported_items.push_back(light);

  FipPickItem fairway;
  fairway.item_id = "PICK_FAIRWAY_1";
  fairway.feature_name = "Recommended Track";
  fairway.geometry = FipGeometryKind::Curve;
  fairway.drawing_priority = 6;
  fairway.layer_enabled = true;
  fairway.spatial_accuracy_applicable = true;
  fairway.has_spatial_accuracy = true;
  fairway.plain_language_explanation = "Two-way recommended track centreline";
  fairway.attributes.push_back({"Orientation Value", "045 deg", false, false, true, false, true, "deg", "Routing"});
  s.reported_items.push_back(fairway);

  // Priority 4 Surface (Depth Area)
  FipPickItem depth_area;
  depth_area.item_id = "PICK_DEPTH_1";
  depth_area.feature_name = "Depth Area";
  depth_area.geometry = FipGeometryKind::Surface;
  depth_area.drawing_priority = 4;
  depth_area.layer_enabled = true;
  depth_area.spatial_accuracy_applicable = true;
  depth_area.has_spatial_accuracy = true;
  depth_area.plain_language_explanation = "Navigable depth area between 10 m and 20 m";
  depth_area.attributes.push_back({"Depth Range Minimum Value", "10 m", false, false, true, false, true, "m", "Depth"});
  s.reported_items.push_back(depth_area);

  // Priority 2 Surface non-visual meta feature (M_SREL / Quality of Bathymetric Data)
  FipPickItem msrel;
  msrel.item_id = "PICK_MSREL_1";
  msrel.feature_name = "Quality of Bathymetric Data (M_SREL)";
  msrel.geometry = FipGeometryKind::Surface;
  msrel.drawing_priority = 2;
  msrel.layer_enabled = true;
  msrel.is_meta_feature = true;
  msrel.has_visual_symbol = false;
  msrel.spatial_accuracy_applicable = false;
  msrel.has_spatial_accuracy = true;
  msrel.plain_language_explanation = "Survey reliability and bathymetric data quality coverage";
  msrel.attributes.push_back({"Category of Zone of Confidence", "Zone of Confidence A1", true, false, false, false, false, "", "Quality"});
  s.reported_items.push_back(msrel);

  // Hover checks (FeatureInformation4)
  s.hover_checks.push_back({"HOV_LIGHT", "Light All Around", true, true});
  s.hover_checks.push_back({"HOV_DEPTH", "Depth Area", false, false});

  return s;
}

FeatureInfoPickReport evaluate_feature_info_pick(const FipScenario& scenario) {
  FeatureInfoPickReport r;
  r.scenario_name = scenario.scenario_name.empty() ? "Unnamed FIP Scenario" : scenario.scenario_name;
  r.item_count = static_cast<int>(scenario.reported_items.size());
  r.hover_check_count = static_cast<int>(scenario.hover_checks.size());

  if (r.item_count == 0 && r.hover_check_count == 0) {
    add_issue(r, FipIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario contains no reported_items and no hover_checks");
    r.verdict = FipVerdict::Invalid;
    return r;
  }

  if (!scenario.dismiss_clears_text) {
    add_issue(r, FipIssueSeverity::Invalid, "PickTextNotClearedOnDismiss", "scenario",
              "Closing pick report does not clear displayed text");
  }

  if (!scenario.hover_over_enabled) {
    add_issue(r, FipIssueSeverity::Warning, "HoverOverDisabled", "scenario",
              "Optional hover-over feature information is disabled");
  }

  std::set<std::string> excluded_groups;
  for (const auto& g : scenario.excluded_param_groups) {
    if (!g.empty()) excluded_groups.insert(to_lower(g));
  }

  std::set<std::string> seen_item_ids;
  for (const auto& item : scenario.reported_items) {
    const std::string subj = item.item_id.empty() ? "item" : item.item_id;
    if (item.item_id.empty()) {
      add_issue(r, FipIssueSeverity::Invalid, "InvalidScenarioConfig", "item",
                "Pick item has empty item_id");
    } else if (!seen_item_ids.insert(item.item_id).second) {
      add_issue(r, FipIssueSeverity::Invalid, "InvalidScenarioConfig", item.item_id,
                "Duplicate item_id '" + item.item_id + "'");
    }
    if (item.feature_name.empty()) {
      add_issue(r, FipIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Pick item has empty feature_name");
    }

    if (!item.layer_enabled) {
      add_issue(r, FipIssueSeverity::Invalid, "DisabledLayerFeatureReturned", subj,
                "Feature '" + item.feature_name + "' belongs to a disabled layer");
    }
    if (item.spatial_accuracy_applicable && !item.has_spatial_accuracy) {
      add_issue(r, FipIssueSeverity::Invalid, "MissingSpatialAccuracy", subj,
                "Missing spatial accuracy attributes (Quality of Position / Positional Accuracy)");
    }
    if (item.feature_association_expected && !item.has_feature_association) {
      add_issue(r, FipIssueSeverity::Invalid, "MissingFeatureAssociation", subj,
                "Expected feature association not reported");
    }
    if (item.plain_language_explanation.empty()) {
      add_issue(r, FipIssueSeverity::Invalid, "MissingPlainLanguageExplanation", subj,
                "Plain-language portrayal symbol explanation is missing");
    }
    if (item.layer_enabled && item.is_meta_feature && !item.has_visual_symbol) {
      ++r.meta_nonvisual_count;
      add_issue(r, FipIssueSeverity::Warning, "MetaFeatureWithoutVisualSymbol", subj,
                "Enabled non-visual meta feature '" + item.feature_name + "' returned in pick report");
    }

    for (const auto& attr : item.attributes) {
      if (attr.attr_name.empty() || attr.displayed_value.empty()) {
        add_issue(r, FipIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                  "Attribute entry has empty attr_name or displayed_value");
        continue;
      }
      if (attr.is_enum && attr.raw_enum_code_shown) {
        add_issue(r, FipIssueSeverity::Invalid, "RawEnumNumberDisplayed", subj,
                  "Attribute '" + attr.attr_name + "' displays raw enumeration code instead of name");
      }
      if (attr.is_numeric && attr.trailing_zero_padded) {
        add_issue(r, FipIssueSeverity::Invalid, "NumericValueZeroPadded", subj,
                  "Attribute '" + attr.attr_name + "' numeric value is padded with trailing zeros");
      }
      if (attr.requires_unit && attr.unit_of_measure.empty()) {
        add_issue(r, FipIssueSeverity::Invalid, "MissingUnitOfMeasure", subj,
                  "Attribute '" + attr.attr_name + "' is missing unit of measure");
      }
      if (!attr.param_group.empty() && excluded_groups.count(to_lower(attr.param_group)) > 0) {
        add_issue(r, FipIssueSeverity::Invalid, "ExcludedParamGroupDisplayed", subj,
                  "Attribute '" + attr.attr_name + "' belongs to excluded user pick group '" +
                      attr.param_group + "'");
      }
    }
  }

  // Deterministic sort check: drawing_priority DESC, then Point < Curve < Surface
  std::vector<std::size_t> indices(scenario.reported_items.size());
  for (std::size_t i = 0; i < indices.size(); ++i) indices[i] = i;
  std::stable_sort(indices.begin(), indices.end(), [&](std::size_t a, std::size_t b) {
    const auto& ia = scenario.reported_items[a];
    const auto& ib = scenario.reported_items[b];
    if (ia.drawing_priority != ib.drawing_priority) {
      return ia.drawing_priority > ib.drawing_priority;
    }
    return static_cast<int>(ia.geometry) < static_cast<int>(ib.geometry);
  });
  for (std::size_t idx : indices) {
    r.expected_sorted_item_ids.push_back(scenario.reported_items[idx].item_id);
  }

  bool sort_violated = false;
  for (std::size_t i = 1; i < scenario.reported_items.size(); ++i) {
    const auto& prev = scenario.reported_items[i - 1];
    const auto& curr = scenario.reported_items[i];
    if (prev.drawing_priority < curr.drawing_priority) {
      sort_violated = true;
    } else if (prev.drawing_priority == curr.drawing_priority) {
      if (static_cast<int>(prev.geometry) > static_cast<int>(curr.geometry)) {
        sort_violated = true;
      } else if (static_cast<int>(prev.geometry) < static_cast<int>(curr.geometry)) {
        ++r.tie_break_pair_count;
        add_issue(r, FipIssueSeverity::Warning, "EqualPriorityGeometricTieBreak",
                  prev.item_id + "/" + curr.item_id,
                  "Equal drawing_priority (" + std::to_string(prev.drawing_priority) +
                      ") resolved via Point -> Curve -> Surface");
      }
    }
  }
  if (sort_violated) {
    add_issue(r, FipIssueSeverity::Invalid, "PickSortOrderViolation", "reported_items",
              "Reported items violate drawing_priority DESC / Point -> Curve -> Surface order");
  }

  // Hover checks (FeatureInformation4)
  std::set<std::string> seen_hover_ids;
  for (const auto& hc : scenario.hover_checks) {
    const std::string subj = hc.check_id.empty() ? "hover" : hc.check_id;
    if (hc.check_id.empty()) {
      add_issue(r, FipIssueSeverity::Invalid, "InvalidScenarioConfig", "hover",
                "Hover check has empty check_id");
    } else if (!seen_hover_ids.insert(hc.check_id).second) {
      add_issue(r, FipIssueSeverity::Invalid, "InvalidScenarioConfig", hc.check_id,
                "Duplicate hover check_id '" + hc.check_id + "'");
    }
    if (hc.feature_name.empty()) {
      add_issue(r, FipIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Hover check has empty feature_name");
    }

    if ((!scenario.hover_over_enabled && hc.hover_displayed) ||
        (scenario.hover_over_enabled && hc.hover_displayed && !hc.feature_eligible)) {
      add_issue(r, FipIssueSeverity::Invalid, "HoverOverRuleViolation", subj,
                "Hover-over displayed when disabled or for ineligible feature '" +
                    hc.feature_name + "'");
    }
  }

  if (r.invalid_count > 0) {
    r.verdict = FipVerdict::Invalid;
  } else if (r.warning_count > 0) {
    r.verdict = FipVerdict::Warning;
  } else {
    r.verdict = FipVerdict::Valid;
  }
  return r;
}

bool parse_feature_info_pick_ini(std::string_view text, FipScenario& out, std::string& error) {
  out = FipScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Item, Attribute, Hover };
  Section sec = Section::None;

  std::size_t line_no = 0;
  std::size_t pos = 0;
  while (pos <= text.size()) {
    ++line_no;
    std::size_t nl = text.find('\n', pos);
    std::string_view raw_line =
        (nl == std::string_view::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
    if (!raw_line.empty() && raw_line.back() == '\r') raw_line.remove_suffix(1);
    const std::string line = trim(raw_line);
    if (nl == std::string_view::npos) {
      pos = text.size() + 1;
    } else {
      pos = nl + 1;
    }

    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      const std::string name = to_lower(trim(std::string_view(line).substr(1, line.size() - 2)));
      if (name == "scenario") {
        sec = Section::Scenario;
      } else if (name == "item") {
        sec = Section::Item;
        out.reported_items.emplace_back();
      } else if (name == "attribute") {
        if (out.reported_items.empty()) {
          error = "Line " + std::to_string(line_no) + ": [attribute] without preceding [item]";
          return false;
        }
        sec = Section::Attribute;
        out.reported_items.back().attributes.emplace_back();
      } else if (name == "hover") {
        sec = Section::Hover;
        out.hover_checks.emplace_back();
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown section [" + name + "]";
        return false;
      }
      continue;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos) {
      error = "Line " + std::to_string(line_no) + ": expected key=value";
      return false;
    }
    const std::string key = to_lower(trim(std::string_view(line).substr(0, eq)));
    const std::string val = trim(std::string_view(line).substr(eq + 1));

    if (sec == Section::Scenario) {
      if (key == "scenario_name" || key == "name") {
        out.scenario_name = val;
      } else if (key == "dismiss_clears_text") {
        if (!parse_bool_str(val, out.dismiss_clears_text)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for dismiss_clears_text";
          return false;
        }
      } else if (key == "hover_over_enabled") {
        if (!parse_bool_str(val, out.hover_over_enabled)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for hover_over_enabled";
          return false;
        }
      } else if (key == "excluded_param_groups") {
        out.excluded_param_groups = split_csv(val);
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Item) {
      auto& it = out.reported_items.back();
      if (key == "item_id") it.item_id = val;
      else if (key == "feature_name") it.feature_name = val;
      else if (key == "geometry") {
        if (!parse_geometry_str(val, it.geometry)) {
          error = "Line " + std::to_string(line_no) + ": invalid geometry '" + val + "'";
          return false;
        }
      } else if (key == "drawing_priority") {
        if (!parse_int_str(val, it.drawing_priority)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for drawing_priority";
          return false;
        }
      } else if (key == "layer_enabled") {
        if (!parse_bool_str(val, it.layer_enabled)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for layer_enabled";
          return false;
        }
      } else if (key == "is_meta_feature") {
        if (!parse_bool_str(val, it.is_meta_feature)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for is_meta_feature";
          return false;
        }
      } else if (key == "has_visual_symbol") {
        if (!parse_bool_str(val, it.has_visual_symbol)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for has_visual_symbol";
          return false;
        }
      } else if (key == "spatial_accuracy_applicable") {
        if (!parse_bool_str(val, it.spatial_accuracy_applicable)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for spatial_accuracy_applicable";
          return false;
        }
      } else if (key == "has_spatial_accuracy") {
        if (!parse_bool_str(val, it.has_spatial_accuracy)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for has_spatial_accuracy";
          return false;
        }
      } else if (key == "feature_association_expected") {
        if (!parse_bool_str(val, it.feature_association_expected)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for feature_association_expected";
          return false;
        }
      } else if (key == "has_feature_association") {
        if (!parse_bool_str(val, it.has_feature_association)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for has_feature_association";
          return false;
        }
      } else if (key == "plain_language_explanation") {
        it.plain_language_explanation = val;
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [item] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Attribute) {
      auto& attr = out.reported_items.back().attributes.back();
      if (key == "attr_name") attr.attr_name = val;
      else if (key == "displayed_value") attr.displayed_value = val;
      else if (key == "is_enum") {
        if (!parse_bool_str(val, attr.is_enum)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for is_enum";
          return false;
        }
      } else if (key == "raw_enum_code_shown") {
        if (!parse_bool_str(val, attr.raw_enum_code_shown)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for raw_enum_code_shown";
          return false;
        }
      } else if (key == "is_numeric") {
        if (!parse_bool_str(val, attr.is_numeric)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for is_numeric";
          return false;
        }
      } else if (key == "trailing_zero_padded") {
        if (!parse_bool_str(val, attr.trailing_zero_padded)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for trailing_zero_padded";
          return false;
        }
      } else if (key == "requires_unit") {
        if (!parse_bool_str(val, attr.requires_unit)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for requires_unit";
          return false;
        }
      } else if (key == "unit_of_measure") attr.unit_of_measure = val;
      else if (key == "param_group") attr.param_group = val;
      else {
        error = "Line " + std::to_string(line_no) + ": unknown [attribute] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Hover) {
      auto& hc = out.hover_checks.back();
      if (key == "check_id") hc.check_id = val;
      else if (key == "feature_name") hc.feature_name = val;
      else if (key == "feature_eligible") {
        if (!parse_bool_str(val, hc.feature_eligible)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for feature_eligible";
          return false;
        }
      } else if (key == "hover_displayed") {
        if (!parse_bool_str(val, hc.hover_displayed)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for hover_displayed";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [hover] key '" + key + "'";
        return false;
      }
    } else {
      error = "Line " + std::to_string(line_no) + ": key outside section";
      return false;
    }
  }

  return true;
}

bool load_feature_info_pick_file(const std::string& path, FipScenario& out, std::string& error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    error = "Failed to open file: " + path;
    return false;
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  return parse_feature_info_pick_ini(ss.str(), out, error);
}

std::string format_feature_info_pick_summary(const FeatureInfoPickReport& report) {
  std::ostringstream os;
  os << "S-164 Feature Information Pick Report\n";
  os << "Scenario: " << report.scenario_name << "\n";
  os << "Verdict: " << fip_verdict_name(report.verdict)
     << " (invalid=" << report.invalid_count
     << ", warning=" << report.warning_count << ")\n";
  os << "Items: " << report.item_count
     << " | HoverChecks: " << report.hover_check_count
     << " | MetaNonVisual: " << report.meta_nonvisual_count
     << " | TieBreaks: " << report.tie_break_pair_count << "\n";
  if (!report.expected_sorted_item_ids.empty()) {
    os << "ExpectedOrder:";
    for (const auto& id : report.expected_sorted_item_ids) {
      os << " " << id;
    }
    os << "\n";
  }
  if (!report.issues.empty()) {
    os << "Issues:\n";
    for (const auto& iss : report.issues) {
      os << "  [" << (iss.severity == FipIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
         << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
    }
  }
  return os.str();
}

}  // namespace s100
