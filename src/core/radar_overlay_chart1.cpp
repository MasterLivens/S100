#include "s100/radar_overlay_chart1.hpp"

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

bool parse_priority_str(std::string_view sv, RocRadarPriority& out) {
  const std::string low = to_lower(trim(sv));
  if (low == "overradar" || low == "over_radar" || low == "over") {
    out = RocRadarPriority::OverRadar;
    return true;
  }
  if (low == "underradar" || low == "under_radar" || low == "under") {
    out = RocRadarPriority::UnderRadar;
    return true;
  }
  return false;
}

void add_issue(RadarOverlayChart1Report& r,
               RocIssueSeverity sev,
               const std::string& code,
               const std::string& subject,
               const std::string& message) {
  r.issues.push_back({sev, code, subject, message});
  if (sev == RocIssueSeverity::Invalid) {
    ++r.invalid_count;
  } else {
    ++r.warning_count;
  }
}

}  // namespace

const char* roc_verdict_name(RocVerdict v) {
  switch (v) {
    case RocVerdict::Valid: return "Valid";
    case RocVerdict::Warning: return "Warning";
    case RocVerdict::Invalid: return "Invalid";
  }
  return "Invalid";
}

const char* roc_radar_priority_name(RocRadarPriority p) {
  switch (p) {
    case RocRadarPriority::OverRadar: return "OverRadar";
    case RocRadarPriority::UnderRadar: return "UnderRadar";
  }
  return "OverRadar";
}

RocScenario builtin_s164_radar_overlay_chart1_scenario() {
  RocScenario s;
  s.scenario_name = "IHO S-164 §4.5 & §4.9.1 Reference Suite";
  s.radar_image_overlay_enabled = true;
  s.high_radar_echo_noise = true;
  s.validate_chart_one = true;
  s.chart_one_setup = RocChartOneSetup{};  // 10 / 5 / 30 / 8 m, Other, all flags true

  // §4.5 RadarOverlay (101AA00X01NE, 3 NM, Day & Dusk)
  s.radar_checks.push_back({"RAD_OWN", "OwnShip", "Day", "DisplayBase+Lights", 3.0,
                            RocRadarPriority::OverRadar, RocRadarPriority::OverRadar, false});
  s.radar_checks.push_back({"RAD_SC", "SafetyContour", "Day", "DisplayBase+Lights", 3.0,
                            RocRadarPriority::OverRadar, RocRadarPriority::OverRadar, false});
  s.radar_checks.push_back({"RAD_ISODGR", "IsolatedDanger", "Day", "Other+HighlightInfo+ShallowWaterDangers", 3.0,
                            RocRadarPriority::OverRadar, RocRadarPriority::OverRadar, false});
  s.radar_checks.push_back({"RAD_LIGHTS", "LightsAndBuoys", "Dusk", "DisplayBase+Lights", 3.0,
                            RocRadarPriority::OverRadar, RocRadarPriority::OverRadar, false});
  s.radar_checks.push_back({"RAD_TRK", "RadarTrackedTarget", "Dusk", "Other+HighlightInfo+ShallowWaterDangers", 3.0,
                            RocRadarPriority::OverRadar, RocRadarPriority::OverRadar, true});
  s.radar_checks.push_back({"RAD_AIS", "AisTarget", "Dusk", "Other+HighlightInfo+ShallowWaterDangers", 3.0,
                            RocRadarPriority::OverRadar, RocRadarPriority::OverRadar, true});
  s.radar_checks.push_back({"RAD_DEPTH", "DepthArea", "Day", "Other+HighlightInfo+ShallowWaterDangers", 3.0,
                            RocRadarPriority::UnderRadar, RocRadarPriority::UnderRadar, false});
  s.radar_checks.push_back({"RAD_LAND", "LandArea", "Dusk", "DisplayBase+Lights", 3.0,
                            RocRadarPriority::UnderRadar, RocRadarPriority::UnderRadar, false});

  // §4.9.1 ChartOne plots (#1 1:60k, #6 1:14k + Accuracy, #11/#13 1:14k + Simplified Point Symbols)
  s.plot_checks.push_back({"PLOT_1", 1, 60000, false, false});
  s.plot_checks.push_back({"PLOT_6", 6, 14000, false, true});
  s.plot_checks.push_back({"PLOT_11", 11, 14000, true, false});
  s.plot_checks.push_back({"PLOT_13", 13, 14000, true, false});

  // §4.9.1 ChartOne2 (>= 3 symbol cursor interrogations)
  s.interrogations.push_back({"INT_1", "ISODGR01", "Isolated danger of depth less than safety contour"});
  s.interrogations.push_back({"INT_2", "BOYLAT14", "Port hand lateral buoy (simplified symbol)"});
  s.interrogations.push_back({"INT_3", "LIGHTS11", "Navigation light sector / flare"});

  return s;
}

RadarOverlayChart1Report evaluate_radar_overlay_chart1(const RocScenario& scenario) {
  RadarOverlayChart1Report r;
  r.scenario_name = scenario.scenario_name.empty() ? "Unnamed ROC Scenario" : scenario.scenario_name;
  r.radar_check_count = static_cast<int>(scenario.radar_checks.size());
  r.plot_check_count = static_cast<int>(scenario.plot_checks.size());
  r.interrogation_count = static_cast<int>(scenario.interrogations.size());

  const int total_checks = r.radar_check_count + r.plot_check_count + r.interrogation_count;
  if (total_checks == 0) {
    add_issue(r, RocIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario contains no radar_checks, plot_checks, or interrogations");
    r.verdict = RocVerdict::Invalid;
    return r;
  }

  if (!scenario.radar_image_overlay_enabled) {
    add_issue(r, RocIssueSeverity::Warning, "RadarOverlayDisabled", "scenario",
              "Radar image overlay is disabled; over/under radar layer checks are inactive");
  } else if (scenario.high_radar_echo_noise) {
    add_issue(r, RocIssueSeverity::Warning, "HighRadarEchoNoiseScenario", "scenario",
              "High radar echo noise stress scenario active to verify OverRadar legibility");
  }

  std::set<std::string> seen_ids;
  auto register_id = [&](const std::string& id, const std::string& kind) {
    if (id.empty()) {
      add_issue(r, RocIssueSeverity::Invalid, "InvalidScenarioConfig", kind,
                "Check has empty check_id");
    } else if (!seen_ids.insert(id).second) {
      add_issue(r, RocIssueSeverity::Invalid, "InvalidScenarioConfig", id,
                "Duplicate check_id '" + id + "'");
    }
  };

  // §4.5 RadarOverlay checks
  for (const auto& rc : scenario.radar_checks) {
    const std::string subj = rc.check_id.empty() ? "radar_check" : rc.check_id;
    register_id(rc.check_id, "radar_check");

    if (rc.feature_name.empty() || !std::isfinite(rc.range_scale_nm) || rc.range_scale_nm <= 0.0) {
      add_issue(r, RocIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Radar check requires non-empty feature_name and positive range_scale_nm");
      continue;
    }

    if (scenario.radar_image_overlay_enabled) {
      if (rc.observed_priority != rc.expected_priority ||
          (rc.is_tracked_or_ais_target && rc.observed_priority != RocRadarPriority::OverRadar)) {
        add_issue(r, RocIssueSeverity::Invalid, "RadarPriorityViolation", subj,
                  "Feature '" + rc.feature_name + "' observed priority (" +
                      roc_radar_priority_name(rc.observed_priority) + ") violates radar layer order");
      }
    }
  }

  // §4.9.1 ChartOne baseline setup
  if (scenario.validate_chart_one) {
    const auto& st = scenario.chart_one_setup;
    if (!std::isfinite(st.safety_contour_m) || !std::isfinite(st.shallow_contour_m) ||
        !std::isfinite(st.deep_contour_m) || !std::isfinite(st.safety_depth_m)) {
      add_issue(r, RocIssueSeverity::Invalid, "InvalidScenarioConfig", "chart_one_setup",
                "Chart 1 depth setup contains NaN or non-finite value");
    } else {
      const bool setup_ok =
          std::fabs(st.safety_contour_m - 10.0) <= 1e-6 &&
          std::fabs(st.shallow_contour_m - 5.0) <= 1e-6 &&
          std::fabs(st.deep_contour_m - 30.0) <= 1e-6 &&
          std::fabs(st.safety_depth_m - 8.0) <= 1e-6 &&
          st.display_category == "Other" &&
          st.all_text_groups && st.symbolized_boundaries &&
          st.contour_labels && st.four_shades && st.unknown_objects;
      if (!setup_ok) {
        add_issue(r, RocIssueSeverity::Invalid, "ChartOneSetupMismatch", "chart_one_setup",
                  "ECDIS Chart 1 setup deviates from S-164 §4.9.1 normative baseline");
      }
    }
  }

  // §4.9.1 ChartOne plot checks
  for (const auto& pc : scenario.plot_checks) {
    const std::string subj = pc.check_id.empty() ? "plot_check" : pc.check_id;
    register_id(pc.check_id, "plot_check");

    if (pc.plot_number < 1 || pc.compilation_scale_den <= 0) {
      add_issue(r, RocIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Plot check requires plot_number >= 1 and positive compilation_scale_den");
      continue;
    }

    const int expected_scale = (pc.plot_number == 1) ? 60000 : 14000;
    if (pc.compilation_scale_den != expected_scale) {
      add_issue(r, RocIssueSeverity::Invalid, "ChartOnePlotScaleMismatch", subj,
                "Plot #" + std::to_string(pc.plot_number) + " expects compilation scale 1:" +
                    std::to_string(expected_scale));
    }

    const bool is_simplified_plot = (pc.plot_number == 11 || pc.plot_number == 13);
    const bool is_accuracy_plot = (pc.plot_number == 6);
    if ((is_simplified_plot && !pc.simplified_point_symbols) ||
        (!is_simplified_plot && pc.simplified_point_symbols) ||
        (is_accuracy_plot && !pc.accuracy_selected)) {
      add_issue(r, RocIssueSeverity::Invalid, "ChartOnePlotSelectorMismatch", subj,
                "Plot #" + std::to_string(pc.plot_number) +
                    " selector override violates S-164 §4.9.1 (#11/#13 Simplified, #6 Accuracy)");
    } else if ((is_simplified_plot && pc.simplified_point_symbols) ||
               (is_accuracy_plot && pc.accuracy_selected)) {
      ++r.plot_override_count;
      add_issue(r, RocIssueSeverity::Warning, "ChartOnePlotOverrideActive", subj,
                "Plot #" + std::to_string(pc.plot_number) +
                    " normative selector override active");
    }
  }

  // §4.9.1 ChartOne2 interrogations
  if (scenario.validate_chart_one && scenario.interrogations.size() < 3) {
    add_issue(r, RocIssueSeverity::Invalid, "ChartOneInterrogationInsufficient", "interrogations",
              "S-164 §4.9.1 ChartOne2 requires at least 3 symbol interrogations");
  }
  for (const auto& iq : scenario.interrogations) {
    const std::string subj = iq.check_id.empty() ? "interrogation" : iq.check_id;
    register_id(iq.check_id, "interrogation");

    if (iq.symbol_name.empty()) {
      add_issue(r, RocIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Interrogation has empty symbol_name");
    }
    if (iq.preslib_description.empty()) {
      add_issue(r, RocIssueSeverity::Invalid, "ChartOneMissingPreslibDescription", subj,
                "Chart 1 symbol '" + iq.symbol_name + "' missing Presentation Library description");
    }
  }

  if (r.invalid_count > 0) {
    r.verdict = RocVerdict::Invalid;
  } else if (r.warning_count > 0) {
    r.verdict = RocVerdict::Warning;
  } else {
    r.verdict = RocVerdict::Valid;
  }
  return r;
}

bool parse_radar_overlay_chart1_ini(std::string_view text, RocScenario& out, std::string& error) {
  out = RocScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, ChartOneSetup, RadarCheck, PlotCheck, Interrogation };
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
      } else if (name == "chart_one_setup") {
        sec = Section::ChartOneSetup;
      } else if (name == "radar_check") {
        sec = Section::RadarCheck;
        out.radar_checks.emplace_back();
      } else if (name == "plot_check") {
        sec = Section::PlotCheck;
        out.plot_checks.emplace_back();
      } else if (name == "interrogation") {
        sec = Section::Interrogation;
        out.interrogations.emplace_back();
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
      else if (key == "radar_image_overlay_enabled") {
        if (!parse_bool_str(val, out.radar_image_overlay_enabled)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for radar_image_overlay_enabled";
          return false;
        }
      } else if (key == "high_radar_echo_noise") {
        if (!parse_bool_str(val, out.high_radar_echo_noise)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for high_radar_echo_noise";
          return false;
        }
      } else if (key == "validate_chart_one") {
        if (!parse_bool_str(val, out.validate_chart_one)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for validate_chart_one";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::ChartOneSetup) {
      auto& st = out.chart_one_setup;
      if (key == "safety_contour_m") {
        if (!parse_double_str(val, st.safety_contour_m)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for safety_contour_m";
          return false;
        }
      } else if (key == "shallow_contour_m") {
        if (!parse_double_str(val, st.shallow_contour_m)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for shallow_contour_m";
          return false;
        }
      } else if (key == "deep_contour_m") {
        if (!parse_double_str(val, st.deep_contour_m)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for deep_contour_m";
          return false;
        }
      } else if (key == "safety_depth_m") {
        if (!parse_double_str(val, st.safety_depth_m)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for safety_depth_m";
          return false;
        }
      } else if (key == "display_category") {
        st.display_category = val;
      } else if (key == "all_text_groups") {
        if (!parse_bool_str(val, st.all_text_groups)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for all_text_groups";
          return false;
        }
      } else if (key == "symbolized_boundaries") {
        if (!parse_bool_str(val, st.symbolized_boundaries)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for symbolized_boundaries";
          return false;
        }
      } else if (key == "contour_labels") {
        if (!parse_bool_str(val, st.contour_labels)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for contour_labels";
          return false;
        }
      } else if (key == "four_shades") {
        if (!parse_bool_str(val, st.four_shades)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for four_shades";
          return false;
        }
      } else if (key == "unknown_objects") {
        if (!parse_bool_str(val, st.unknown_objects)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for unknown_objects";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [chart_one_setup] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::RadarCheck) {
      auto& rc = out.radar_checks.back();
      if (key == "check_id") rc.check_id = val;
      else if (key == "feature_name") rc.feature_name = val;
      else if (key == "palette") rc.palette = val;
      else if (key == "profile") rc.profile = val;
      else if (key == "range_scale_nm") {
        if (!parse_double_str(val, rc.range_scale_nm)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for range_scale_nm";
          return false;
        }
      } else if (key == "expected_priority") {
        if (!parse_priority_str(val, rc.expected_priority)) {
          error = "Line " + std::to_string(line_no) + ": invalid priority '" + val + "'";
          return false;
        }
      } else if (key == "observed_priority") {
        if (!parse_priority_str(val, rc.observed_priority)) {
          error = "Line " + std::to_string(line_no) + ": invalid priority '" + val + "'";
          return false;
        }
      } else if (key == "is_tracked_or_ais_target") {
        if (!parse_bool_str(val, rc.is_tracked_or_ais_target)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for is_tracked_or_ais_target";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [radar_check] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::PlotCheck) {
      auto& pc = out.plot_checks.back();
      if (key == "check_id") pc.check_id = val;
      else if (key == "plot_number") {
        if (!parse_int_str(val, pc.plot_number)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for plot_number";
          return false;
        }
      } else if (key == "compilation_scale_den") {
        if (!parse_int_str(val, pc.compilation_scale_den)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for compilation_scale_den";
          return false;
        }
      } else if (key == "simplified_point_symbols") {
        if (!parse_bool_str(val, pc.simplified_point_symbols)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for simplified_point_symbols";
          return false;
        }
      } else if (key == "accuracy_selected") {
        if (!parse_bool_str(val, pc.accuracy_selected)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for accuracy_selected";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [plot_check] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Interrogation) {
      auto& iq = out.interrogations.back();
      if (key == "check_id") iq.check_id = val;
      else if (key == "symbol_name") iq.symbol_name = val;
      else if (key == "preslib_description") iq.preslib_description = val;
      else {
        error = "Line " + std::to_string(line_no) + ": unknown [interrogation] key '" + key + "'";
        return false;
      }
    } else {
      error = "Line " + std::to_string(line_no) + ": key outside section";
      return false;
    }
  }

  return true;
}

bool load_radar_overlay_chart1_file(const std::string& path, RocScenario& out, std::string& error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    error = "Failed to open file: " + path;
    return false;
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  return parse_radar_overlay_chart1_ini(ss.str(), out, error);
}

std::string format_radar_overlay_chart1_summary(const RadarOverlayChart1Report& report) {
  std::ostringstream os;
  os << "S-164 Radar Overlay & ECDIS Chart 1 Report\n";
  os << "Scenario: " << report.scenario_name << "\n";
  os << "Verdict: " << roc_verdict_name(report.verdict)
     << " (invalid=" << report.invalid_count
     << ", warning=" << report.warning_count << ")\n";
  os << "Checks: radar=" << report.radar_check_count
     << " | plots=" << report.plot_check_count
     << " | interrogations=" << report.interrogation_count
     << " | plot_overrides=" << report.plot_override_count << "\n";
  if (!report.issues.empty()) {
    os << "Issues:\n";
    for (const auto& iss : report.issues) {
      os << "  [" << (iss.severity == RocIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
         << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
    }
  }
  return os.str();
}

}  // namespace s100
