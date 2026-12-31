#include "s100/nav_hazards_basic.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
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

bool parse_double_str(std::string_view sv, double& out) {
  const std::string s = trim(sv);
  if (s.empty()) return false;
  try {
    std::size_t pos = 0;
    const double val = std::stod(s, &pos);
    if (pos != s.size() || !std::isfinite(val)) return false;
    out = val;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_mode_str(std::string_view sv, NhbMode& out) {
  const std::string low = to_lower(trim(sv));
  if (low == "routeplan" || low == "route_plan" || low == "plan") {
    out = NhbMode::RoutePlan;
    return true;
  }
  if (low == "monitoring" || low == "mon") {
    out = NhbMode::Monitoring;
    return true;
  }
  return false;
}

bool parse_hazard_class_str(std::string_view sv, NhbHazardClass& out) {
  const std::string low = to_lower(trim(sv));
  if (low == "depthdependent" || low == "depth_dependent" || low == "depth") {
    out = NhbHazardClass::DepthDependent;
    return true;
  }
  if (low == "alwayshazardous" || low == "always_hazardous" || low == "always") {
    out = NhbHazardClass::AlwaysHazardous;
    return true;
  }
  return false;
}

bool parse_alt_str(std::string_view sv, NhbPresentationAlt& out) {
  const std::string low = to_lower(trim(sv));
  if (low == "alternative1" || low == "alternative_1" || low == "alt1" || low == "1") {
    out = NhbPresentationAlt::Alternative1;
    return true;
  }
  if (low == "alternative2" || low == "alternative_2" || low == "alt2" || low == "2") {
    out = NhbPresentationAlt::Alternative2;
    return true;
  }
  return false;
}

void add_issue(NavHazardsBasicReport& r,
               NhbIssueSeverity sev,
               const std::string& code,
               const std::string& subject,
               const std::string& message) {
  r.issues.push_back({sev, code, subject, message});
  if (sev == NhbIssueSeverity::Invalid) {
    ++r.invalid_count;
  } else {
    ++r.warning_count;
  }
}

}  // namespace

const char* nhb_verdict_name(NhbVerdict v) {
  switch (v) {
    case NhbVerdict::Valid: return "Valid";
    case NhbVerdict::Warning: return "Warning";
    case NhbVerdict::Invalid: return "Invalid";
  }
  return "Invalid";
}

const char* nhb_mode_name(NhbMode m) {
  switch (m) {
    case NhbMode::RoutePlan: return "RoutePlan";
    case NhbMode::Monitoring: return "Monitoring";
  }
  return "RoutePlan";
}

const char* nhb_hazard_class_name(NhbHazardClass c) {
  switch (c) {
    case NhbHazardClass::DepthDependent: return "DepthDependent";
    case NhbHazardClass::AlwaysHazardous: return "AlwaysHazardous";
  }
  return "DepthDependent";
}

const char* nhb_presentation_alt_name(NhbPresentationAlt a) {
  switch (a) {
    case NhbPresentationAlt::Alternative1: return "Alternative1";
    case NhbPresentationAlt::Alternative2: return "Alternative2";
  }
  return "Alternative1";
}

NhbScenario builtin_s164_nav_hazards_basic_scenario() {
  NhbScenario s;
  s.scenario_name = "IHO S-164 §5.1 & §5.3 Navigational Hazards Basic Suite";
  s.dataset_id = "101AA00NAVHZ.000";
  s.presentation_alt = NhbPresentationAlt::Alternative2;

  // 0 m baseline constant hazard (OffshorePlatform)
  s.hazard_checks.push_back({
      "HZ_PLAT_0M", "OffshorePlatform", NhbMode::RoutePlan,
      NhbHazardClass::AlwaysHazardous, 0.0, 0.0, false,
      0.04, 0.1, true, true, false, false,
  });
  // Unknown depth conservative hazard
  s.hazard_checks.push_back({
      "HZ_WRECK_UNK", "Wreck", NhbMode::RoutePlan,
      NhbHazardClass::DepthDependent, 10.0, 0.0, true,
      0.06, 0.1, true, true, false, false,
  });
  // Depth-dependent hazard (8 m <= 10 m) with Alt2 unsafe-water highlight
  s.hazard_checks.push_back({
      "HZ_ROCK_8M", "UnderwaterRock", NhbMode::RoutePlan,
      NhbHazardClass::DepthDependent, 10.0, 8.0, false,
      0.05, 0.1, true, true, true, true,
  });
  // Outside 0.1 NM threshold -> safe non-indication
  s.hazard_checks.push_back({
      "HZ_OUT_GATE", "Obstruction", NhbMode::RoutePlan,
      NhbHazardClass::DepthDependent, 10.0, 5.0, false,
      0.18, 0.1, true, false, false, false,
  });
  // Monitoring mode inside lookahead corridor
  s.hazard_checks.push_back({
      "HZ_MON_IN", "UnderwaterRock", NhbMode::Monitoring,
      NhbHazardClass::DepthDependent, 10.0, 9.0, false,
      0.03, 0.1, true, true, false, false,
  });
  // Monitoring mode outside lookahead corridor -> non-indication
  s.hazard_checks.push_back({
      "HZ_MON_OUT", "Wreck", NhbMode::Monitoring,
      NhbHazardClass::AlwaysHazardous, 10.0, 0.0, false,
      0.05, 0.1, false, false, false, false,
  });

  // 15 normative safety contour sweep steps (RoutePlan) + Monitoring consistency sweep
  const double contours[15] = {0, 2, 4, 5, 6, 8, 9, 10, 11, 16, 21, 31, 42, 50, 51};
  const int counts[15] = {2, 3, 4, 5, 6, 8, 9, 11, 12, 14, 16, 18, 19, 20, 20};
  for (int i = 0; i < 15; ++i) {
    s.sweep_steps.push_back({
        "SW_RP_" + std::to_string(static_cast<int>(contours[i])),
        NhbMode::RoutePlan,
        contours[i],
        counts[i],
    });
  }
  s.sweep_steps.push_back({"SW_MON_0", NhbMode::Monitoring, 0.0, 2});
  s.sweep_steps.push_back({"SW_MON_10", NhbMode::Monitoring, 10.0, 11});
  s.sweep_steps.push_back({"SW_MON_51", NhbMode::Monitoring, 51.0, 20});

  return s;
}

NavHazardsBasicReport evaluate_nav_hazards_basic(const NhbScenario& scenario) {
  NavHazardsBasicReport r;
  r.scenario_name = scenario.scenario_name.empty() ? "Unnamed NHB Scenario" : scenario.scenario_name;
  r.dataset_id = scenario.dataset_id.empty() ? "101AA00NAVHZ.000" : scenario.dataset_id;
  r.presentation_alt = scenario.presentation_alt;
  r.hazard_check_count = static_cast<int>(scenario.hazard_checks.size());
  r.sweep_step_count = static_cast<int>(scenario.sweep_steps.size());

  if (r.hazard_check_count == 0 && r.sweep_step_count == 0) {
    add_issue(r, NhbIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario contains no hazard_checks and no sweep_steps");
    r.verdict = NhbVerdict::Invalid;
    return r;
  }

  std::set<std::string> seen_ids;
  bool zero_contour_seen = false;

  for (const auto& hc : scenario.hazard_checks) {
    if (hc.mode == NhbMode::RoutePlan) ++r.route_plan_count;
    else ++r.monitoring_count;

    const std::string subj = hc.check_id.empty() ? "hazard" : hc.check_id;
    if (hc.check_id.empty()) {
      add_issue(r, NhbIssueSeverity::Invalid, "InvalidScenarioConfig", "hazard",
                "Hazard check has empty check_id");
    } else if (!seen_ids.insert(hc.check_id).second) {
      add_issue(r, NhbIssueSeverity::Invalid, "InvalidScenarioConfig", hc.check_id,
                "Duplicate check_id '" + hc.check_id + "'");
    }

    const bool depth_valid =
        hc.depth_unknown || hc.hazard_class == NhbHazardClass::AlwaysHazardous ||
        std::isfinite(hc.hazard_depth_m);
    if (hc.feature_name.empty() ||
        !std::isfinite(hc.safety_contour_m) || hc.safety_contour_m < 0.0 ||
        !depth_valid ||
        !std::isfinite(hc.distance_nm) || hc.distance_nm < 0.0 ||
        !std::isfinite(hc.user_threshold_nm) || hc.user_threshold_nm <= 0.0) {
      add_issue(r, NhbIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Hazard check has invalid feature_name or out-of-range/NaN numeric parameter");
      continue;
    }

    if (std::fabs(hc.safety_contour_m) <= 1e-6) {
      zero_contour_seen = true;
    }

    const bool in_gate = (hc.mode == NhbMode::RoutePlan)
                             ? (hc.distance_nm <= hc.user_threshold_nm + 1e-9)
                             : (hc.in_lookahead_corridor &&
                                hc.distance_nm <= hc.user_threshold_nm + 1e-9);
    const bool is_hazard = (hc.hazard_class == NhbHazardClass::AlwaysHazardous) ||
                           hc.depth_unknown ||
                           (hc.hazard_depth_m <= hc.safety_contour_m + 1e-9);
    const bool expected_indicated = in_gate && is_hazard;
    if (expected_indicated) ++r.expected_indicated_count;

    if (expected_indicated && !hc.observed_indicated) {
      add_issue(r, NhbIssueSeverity::Invalid, "MissedNavigationalHazard", subj,
                "Expected hazard indication for '" + hc.feature_name + "' was missed");
    } else if (!expected_indicated && hc.observed_indicated) {
      add_issue(r, NhbIssueSeverity::Invalid, "FalseNavigationalHazard", subj,
                "False hazard indication raised for '" + hc.feature_name + "'");
    }

    if (hc.alt2_isolated_danger_highlight) {
      if (scenario.presentation_alt != NhbPresentationAlt::Alternative2 ||
          !hc.wholly_in_unsafe_water) {
        add_issue(r, NhbIssueSeverity::Invalid, "Alt2HighlightOutsideUnsafeWater", subj,
                  "Alternative 2 isolated danger highlight used outside Alternative2 or unsafe water");
      } else {
        add_issue(r, NhbIssueSeverity::Warning, "Alternative2UnsafeWaterHighlight", subj,
                  "Alternative 2 isolated danger highlight active wholly in unsafe water");
      }
    }

    if (hc.hazard_class == NhbHazardClass::DepthDependent && hc.depth_unknown && in_gate) {
      add_issue(r, NhbIssueSeverity::Warning, "UnknownDepthConservativeHazard", subj,
                "Unknown depth feature '" + hc.feature_name + "' conservatively treated as hazardous");
    }
  }

  // Sweep steps validation & per-mode monotonicity check
  std::vector<const NhbSweepStep*> rp_steps;
  std::vector<const NhbSweepStep*> mon_steps;
  for (const auto& sw : scenario.sweep_steps) {
    const std::string subj = sw.step_id.empty() ? "sweep" : sw.step_id;
    if (sw.step_id.empty()) {
      add_issue(r, NhbIssueSeverity::Invalid, "InvalidScenarioConfig", "sweep",
                "Sweep step has empty step_id");
    } else if (!seen_ids.insert(sw.step_id).second) {
      add_issue(r, NhbIssueSeverity::Invalid, "InvalidScenarioConfig", sw.step_id,
                "Duplicate step_id '" + sw.step_id + "'");
    }

    if (!std::isfinite(sw.safety_contour_m) || sw.safety_contour_m < 0.0 ||
        sw.depth_hazard_count < 0) {
      add_issue(r, NhbIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Sweep step requires finite safety_contour_m >= 0 and depth_hazard_count >= 0");
      continue;
    }

    if (std::fabs(sw.safety_contour_m) <= 1e-6) {
      zero_contour_seen = true;
    }

    if (sw.mode == NhbMode::RoutePlan) rp_steps.push_back(&sw);
    else mon_steps.push_back(&sw);
  }

  auto check_monotonic = [&](std::vector<const NhbSweepStep*>& steps) {
    std::stable_sort(steps.begin(), steps.end(),
                     [](const NhbSweepStep* a, const NhbSweepStep* b) {
                       return a->safety_contour_m < b->safety_contour_m;
                     });
    for (std::size_t i = 1; i < steps.size(); ++i) {
      if (steps[i]->depth_hazard_count < steps[i - 1]->depth_hazard_count) {
        add_issue(r, NhbIssueSeverity::Invalid, "MonotonicityViolation", steps[i]->step_id,
                  "Depth hazard count decreased at deeper safety contour (" +
                      std::to_string(steps[i]->depth_hazard_count) + " < " +
                      std::to_string(steps[i - 1]->depth_hazard_count) + ")");
      }
    }
  };
  check_monotonic(rp_steps);
  check_monotonic(mon_steps);

  if (zero_contour_seen) {
    add_issue(r, NhbIssueSeverity::Warning, "ZeroSafetyContourBaseline", "scenario",
              "0 m safety contour baseline present (only drying/constant or unknown-depth hazards trigger)");
  }

  if (r.invalid_count > 0) {
    r.verdict = NhbVerdict::Invalid;
  } else if (r.warning_count > 0) {
    r.verdict = NhbVerdict::Warning;
  } else {
    r.verdict = NhbVerdict::Valid;
  }
  return r;
}

bool parse_nav_hazards_basic_ini(std::string_view text, NhbScenario& out, std::string& error) {
  out = NhbScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Hazard, Sweep };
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
      } else if (name == "hazard") {
        sec = Section::Hazard;
        out.hazard_checks.emplace_back();
      } else if (name == "sweep") {
        sec = Section::Sweep;
        out.sweep_steps.emplace_back();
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
      if (key == "scenario_name" || key == "name") out.scenario_name = val;
      else if (key == "dataset_id") out.dataset_id = val;
      else if (key == "presentation_alt") {
        if (!parse_alt_str(val, out.presentation_alt)) {
          error = "Line " + std::to_string(line_no) + ": invalid presentation_alt '" + val + "'";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Hazard) {
      auto& hc = out.hazard_checks.back();
      if (key == "check_id") hc.check_id = val;
      else if (key == "feature_name") hc.feature_name = val;
      else if (key == "mode") {
        if (!parse_mode_str(val, hc.mode)) {
          error = "Line " + std::to_string(line_no) + ": invalid mode '" + val + "'";
          return false;
        }
      } else if (key == "hazard_class") {
        if (!parse_hazard_class_str(val, hc.hazard_class)) {
          error = "Line " + std::to_string(line_no) + ": invalid hazard_class '" + val + "'";
          return false;
        }
      } else if (key == "safety_contour_m") {
        if (!parse_double_str(val, hc.safety_contour_m)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for safety_contour_m";
          return false;
        }
      } else if (key == "hazard_depth_m") {
        if (!parse_double_str(val, hc.hazard_depth_m)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for hazard_depth_m";
          return false;
        }
      } else if (key == "depth_unknown") {
        if (!parse_bool_str(val, hc.depth_unknown)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for depth_unknown";
          return false;
        }
      } else if (key == "distance_nm") {
        if (!parse_double_str(val, hc.distance_nm)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for distance_nm";
          return false;
        }
      } else if (key == "user_threshold_nm") {
        if (!parse_double_str(val, hc.user_threshold_nm)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for user_threshold_nm";
          return false;
        }
      } else if (key == "in_lookahead_corridor") {
        if (!parse_bool_str(val, hc.in_lookahead_corridor)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for in_lookahead_corridor";
          return false;
        }
      } else if (key == "observed_indicated") {
        if (!parse_bool_str(val, hc.observed_indicated)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for observed_indicated";
          return false;
        }
      } else if (key == "wholly_in_unsafe_water") {
        if (!parse_bool_str(val, hc.wholly_in_unsafe_water)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for wholly_in_unsafe_water";
          return false;
        }
      } else if (key == "alt2_isolated_danger_highlight") {
        if (!parse_bool_str(val, hc.alt2_isolated_danger_highlight)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for alt2_isolated_danger_highlight";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [hazard] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Sweep) {
      auto& sw = out.sweep_steps.back();
      if (key == "step_id") sw.step_id = val;
      else if (key == "mode") {
        if (!parse_mode_str(val, sw.mode)) {
          error = "Line " + std::to_string(line_no) + ": invalid mode '" + val + "'";
          return false;
        }
      } else if (key == "safety_contour_m") {
        if (!parse_double_str(val, sw.safety_contour_m)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for safety_contour_m";
          return false;
        }
      } else if (key == "depth_hazard_count") {
        if (!parse_int_str(val, sw.depth_hazard_count)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for depth_hazard_count";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [sweep] key '" + key + "'";
        return false;
      }
    } else {
      error = "Line " + std::to_string(line_no) + ": key outside section";
      return false;
    }
  }

  return true;
}

bool load_nav_hazards_basic_file(const std::string& path, NhbScenario& out, std::string& error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    error = "Failed to open file: " + path;
    return false;
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  return parse_nav_hazards_basic_ini(ss.str(), out, error);
}

std::string format_nav_hazards_basic_summary(const NavHazardsBasicReport& report) {
  std::ostringstream os;
  os << "S-164 Navigational Hazards Basic Report\n";
  os << "Scenario: " << report.scenario_name << " (" << report.dataset_id << ")\n";
  os << "Verdict: " << nhb_verdict_name(report.verdict)
     << " (invalid=" << report.invalid_count
     << ", warning=" << report.warning_count << ")\n";
  os << "Presentation: " << nhb_presentation_alt_name(report.presentation_alt)
     << " | Checks: " << report.hazard_check_count
     << " (RP=" << report.route_plan_count << ", Mon=" << report.monitoring_count << ")"
     << " | ExpectedIndicated=" << report.expected_indicated_count
     << " | SweepSteps=" << report.sweep_step_count << "\n";
  if (!report.issues.empty()) {
    os << "Issues:\n";
    for (const auto& iss : report.issues) {
      os << "  [" << (iss.severity == NhbIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
         << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
    }
  }
  return os.str();
}

}  // namespace s100
