#include "s100/symbols_redraw_legend.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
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

void add_issue(SymbolsRedrawLegendReport& r,
               SrlIssueSeverity sev,
               const std::string& code,
               const std::string& subject,
               const std::string& message) {
  r.issues.push_back({sev, code, subject, message});
  if (sev == SrlIssueSeverity::Invalid) {
    ++r.invalid_count;
  } else {
    ++r.warning_count;
  }
}

}  // namespace

const char* srl_verdict_name(SrlVerdict v) {
  switch (v) {
    case SrlVerdict::Valid: return "Valid";
    case SrlVerdict::Warning: return "Warning";
    case SrlVerdict::Invalid: return "Invalid";
  }
  return "Invalid";
}

SrlScenario builtin_s164_symbols_redraw_legend_scenario() {
  SrlScenario s;
  s.scenario_name = "IHO S-164 §4.7-§4.8 Reference Suite";

  // 1. §4.7.1 SymbolSize & §4.7.2-§4.7.3 ChartSymbols / CheckSym
  s.symbol_checks.push_back({
      "SYM_SIZE_1",
      "BOYLAT14",
      false,
      3.5,
      4.2,
      14,
  });
  s.symbol_checks.push_back({
      "CHKSYM01_1",
      "CHKSYM01",
      true,
      5.0,
      5.2,
      18,
  });

  // 2. §4.7.4 TextSize (Chart, PickReport, MarinersNote @ 1.0 m viewing distance >= 3.5 mm)
  s.text_checks.push_back({"TXT_CHART", "Chart", 1.0, 3.6});
  s.text_checks.push_back({"TXT_PICK", "PickReport", 1.0, 3.5});
  s.text_checks.push_back({"TXT_NOTE", "MarinersNote", 1.0, 3.8});

  // 3. §4.7.5 Redraw (continuous motion < 5.0 s + Lowesmore dense area > 5.0 s with fallback)
  s.redraw_checks.push_back({"REDRAW_NORM", false, 1.8, false, false});
  s.redraw_checks.push_back({"REDRAW_LOWES", true, 5.4, true, true});

  // 4. §4.8 UnitsLegend (15 m selected / 20 m displayed both quoted + optional non-bathy absent)
  SrlLegendCheck leg;
  leg.check_id = "LEGEND_1";
  leg.depth_unit = "m";
  leg.height_unit = "m";
  leg.compilation_scale_den = 25000;
  leg.catzoc_indicator = "ZOC A1";
  leg.non_bathy_quality = "";  // Optional -> Warning NonBathymetricQualityAbsent
  leg.sounding_datum = "LAT";
  leg.vertical_datum = "MHWS";
  leg.uses_feature_level_verdat = false;
  leg.horizontal_datum = "WGS 84";
  leg.safety_depth_m = 10.0;
  leg.selected_safety_contour_m = 15.0;
  leg.displayed_safety_contour_m = 20.0;
  leg.both_safety_contours_quoted = true;
  leg.magvar_text = "2.5E 2023 (0.1E)";
  leg.latest_update_text = "ISDT=20230301 UPDN=3";
  leg.position_unit = "deg-min";
  leg.distance_unit = "NM";
  leg.speed_unit = "kn";
  s.legend_checks.push_back(leg);

  return s;
}

SymbolsRedrawLegendReport evaluate_symbols_redraw_legend(const SrlScenario& scenario) {
  SymbolsRedrawLegendReport r;
  r.scenario_name = scenario.scenario_name.empty() ? "Unnamed SRL Scenario" : scenario.scenario_name;
  r.symbol_check_count = static_cast<int>(scenario.symbol_checks.size());
  r.text_check_count = static_cast<int>(scenario.text_checks.size());
  r.redraw_check_count = static_cast<int>(scenario.redraw_checks.size());
  r.legend_check_count = static_cast<int>(scenario.legend_checks.size());

  const int total_checks =
      r.symbol_check_count + r.text_check_count + r.redraw_check_count + r.legend_check_count;
  if (total_checks == 0) {
    add_issue(r, SrlIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario contains no symbol, text, redraw, or legend checks");
    r.verdict = SrlVerdict::Invalid;
    return r;
  }

  std::set<std::string> seen_ids;
  auto register_id = [&](const std::string& id, const std::string& kind) -> bool {
    if (id.empty()) {
      add_issue(r, SrlIssueSeverity::Invalid, "InvalidScenarioConfig", kind,
                "Check has empty check_id");
      return false;
    }
    if (!seen_ids.insert(id).second) {
      add_issue(r, SrlIssueSeverity::Invalid, "InvalidScenarioConfig", id,
                "Duplicate check_id '" + id + "'");
      return false;
    }
    return true;
  };

  // §4.7.1 - §4.7.3 Symbol checks
  for (const auto& sc : scenario.symbol_checks) {
    const std::string subj = sc.check_id.empty() ? "symbol" : sc.check_id;
    register_id(sc.check_id, "symbol");

    if (!std::isfinite(sc.min_preslib_mm) || sc.min_preslib_mm <= 0.0 ||
        !std::isfinite(sc.rendered_mm) || sc.rendered_mm <= 0.0 ||
        sc.height_px <= 0 || sc.symbol_name.empty()) {
      add_issue(r, SrlIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Symbol check requires non-empty symbol_name and positive mm/px values");
      continue;
    }

    if (sc.rendered_mm + 1e-9 < sc.min_preslib_mm) {
      add_issue(r, SrlIssueSeverity::Invalid, "SymbolBelowPreslibMin", subj,
                "Symbol '" + sc.symbol_name + "' rendered size is below IHO Presentation Library minimum");
    }
    if (sc.is_chksym01) {
      if (sc.rendered_mm < 5.0 - 1e-9 || sc.rendered_mm > 5.5 + 1e-9) {
        add_issue(r, SrlIssueSeverity::Invalid, "ChkSymMmOutOfRange", subj,
                  "CHKSYM01 physical height must fall within [5.0, 5.5] mm");
      }
      if (sc.height_px < 16) {
        add_issue(r, SrlIssueSeverity::Invalid, "ChkSymPixelsTooSmall", subj,
                  "CHKSYM01 vertical pixel height must be >= 16 px");
      }
    }
  }

  // §4.7.4 Text size checks
  for (const auto& tc : scenario.text_checks) {
    const std::string subj = tc.check_id.empty() ? "text" : tc.check_id;
    register_id(tc.check_id, "text");

    if (!std::isfinite(tc.viewing_distance_m) || tc.viewing_distance_m <= 0.0 ||
        !std::isfinite(tc.uppercase_mm) || tc.uppercase_mm <= 0.0 ||
        tc.surface.empty()) {
      add_issue(r, SrlIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Text check requires non-empty surface and positive viewing_distance_m/uppercase_mm");
      continue;
    }

    const double min_mm = 3.5 * tc.viewing_distance_m;
    if (tc.uppercase_mm + 1e-9 < min_mm) {
      add_issue(r, SrlIssueSeverity::Invalid, "TextBelowViewingDistanceMin", subj,
                "Uppercase text height on '" + tc.surface + "' is below 3.5 mm/m viewing distance threshold");
    }
  }

  // §4.7.5 Display redraw checks
  for (const auto& rc : scenario.redraw_checks) {
    const std::string subj = rc.check_id.empty() ? "redraw" : rc.check_id;
    register_id(rc.check_id, "redraw");

    if (!std::isfinite(rc.redraw_s) || rc.redraw_s < 0.0) {
      add_issue(r, SrlIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Redraw time must be finite and >= 0");
      continue;
    }

    if (!rc.is_heavy_area) {
      if (rc.redraw_s >= 5.0 - 1e-9) {
        add_issue(r, SrlIssueSeverity::Invalid, "RedrawExceededWithoutFallback", subj,
                  "Continuous navigation redraw time must be strictly < 5.0 s");
      }
    } else {
      if (rc.redraw_s > 5.0 + 1e-9) {
        if (rc.user_informed && rc.previous_display_retained) {
          ++r.slow_redraw_informed_count;
          add_issue(r, SrlIssueSeverity::Warning, "SlowRedrawUserInformed", subj,
                    "Dense area redraw exceeded 5.0 s with user notification and previous display retained");
        } else {
          add_issue(r, SrlIssueSeverity::Invalid, "RedrawExceededWithoutFallback", subj,
                    "Dense area redraw exceeded 5.0 s without informing user and retaining previous display");
        }
      }
    }
  }

  // §4.8 Units & Legend checks
  for (const auto& lc : scenario.legend_checks) {
    const std::string subj = lc.check_id.empty() ? "legend" : lc.check_id;
    register_id(lc.check_id, "legend");

    if (lc.compilation_scale_den <= 0 ||
        !std::isfinite(lc.safety_depth_m) || lc.safety_depth_m < 0.0 ||
        !std::isfinite(lc.selected_safety_contour_m) || lc.selected_safety_contour_m < 0.0 ||
        !std::isfinite(lc.displayed_safety_contour_m) || lc.displayed_safety_contour_m < 0.0) {
      add_issue(r, SrlIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Legend check requires positive compilation_scale_den and valid non-negative depths");
      continue;
    }

    bool legend_invalid = false;
    std::string reason;
    auto fail_legend = [&](const std::string& msg) {
      legend_invalid = true;
      if (!reason.empty()) reason += "; ";
      reason += msg;
    };

    if (lc.depth_unit != "m") fail_legend("depth_unit must be 'm'");
    if (lc.height_unit != "m") fail_legend("height_unit must be 'm'");
    if (lc.horizontal_datum != "WGS 84") fail_legend("horizontal_datum must be 'WGS 84'");
    if (lc.catzoc_indicator.empty()) fail_legend("catzoc_indicator missing");
    if (lc.sounding_datum.empty()) fail_legend("sounding_datum missing");
    if (lc.vertical_datum.empty()) fail_legend("vertical_datum missing");
    if (lc.uses_feature_level_verdat) fail_legend("feature-level VERDAT prohibited in dataset legend");
    if (lc.magvar_text.empty()) fail_legend("magvar_text missing");
    if (lc.latest_update_text.empty()) fail_legend("latest_update_text missing");
    if (lc.position_unit.empty()) fail_legend("position_unit missing");
    if (lc.distance_unit.empty()) fail_legend("distance_unit missing");
    if (lc.speed_unit.empty()) fail_legend("speed_unit missing");

    const bool contours_differ =
        std::fabs(lc.selected_safety_contour_m - lc.displayed_safety_contour_m) > 1e-6;
    if (contours_differ && !lc.both_safety_contours_quoted) {
      fail_legend("both selected and displayed safety contours must be quoted when they differ");
    }

    if (legend_invalid) {
      add_issue(r, SrlIssueSeverity::Invalid, "LegendFieldMissingOrInvalid", subj, reason);
    }

    if (contours_differ && lc.both_safety_contours_quoted) {
      ++r.dual_contour_legend_count;
      add_issue(r, SrlIssueSeverity::Warning, "SafetyContourBothQuoted", subj,
                "Selected safety contour unavailable in ENC; legend quotes both selected and displayed values");
    }

    if (lc.non_bathy_quality.empty() && !lc.catzoc_indicator.empty()) {
      add_issue(r, SrlIssueSeverity::Warning, "NonBathymetricQualityAbsent", subj,
                "Optional non-bathymetric quality attribute absent while bathymetric CATZOC is reported");
    }
  }

  if (r.invalid_count > 0) {
    r.verdict = SrlVerdict::Invalid;
  } else if (r.warning_count > 0) {
    r.verdict = SrlVerdict::Warning;
  } else {
    r.verdict = SrlVerdict::Valid;
  }
  return r;
}

bool parse_symbols_redraw_legend_ini(std::string_view text, SrlScenario& out, std::string& error) {
  out = SrlScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Symbol, Text, Redraw, Legend };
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
      } else if (name == "symbol") {
        sec = Section::Symbol;
        out.symbol_checks.emplace_back();
      } else if (name == "text") {
        sec = Section::Text;
        out.text_checks.emplace_back();
      } else if (name == "redraw") {
        sec = Section::Redraw;
        out.redraw_checks.emplace_back();
      } else if (name == "legend") {
        sec = Section::Legend;
        out.legend_checks.emplace_back();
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
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Symbol) {
      auto& sc = out.symbol_checks.back();
      if (key == "check_id") sc.check_id = val;
      else if (key == "symbol_name") sc.symbol_name = val;
      else if (key == "is_chksym01") {
        if (!parse_bool_str(val, sc.is_chksym01)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for is_chksym01";
          return false;
        }
      } else if (key == "min_preslib_mm") {
        if (!parse_double_str(val, sc.min_preslib_mm)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for min_preslib_mm";
          return false;
        }
      } else if (key == "rendered_mm") {
        if (!parse_double_str(val, sc.rendered_mm)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for rendered_mm";
          return false;
        }
      } else if (key == "height_px") {
        if (!parse_int_str(val, sc.height_px)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for height_px";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [symbol] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Text) {
      auto& tc = out.text_checks.back();
      if (key == "check_id") tc.check_id = val;
      else if (key == "surface") tc.surface = val;
      else if (key == "viewing_distance_m") {
        if (!parse_double_str(val, tc.viewing_distance_m)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for viewing_distance_m";
          return false;
        }
      } else if (key == "uppercase_mm") {
        if (!parse_double_str(val, tc.uppercase_mm)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for uppercase_mm";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [text] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Redraw) {
      auto& rc = out.redraw_checks.back();
      if (key == "check_id") rc.check_id = val;
      else if (key == "is_heavy_area") {
        if (!parse_bool_str(val, rc.is_heavy_area)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for is_heavy_area";
          return false;
        }
      } else if (key == "redraw_s") {
        if (!parse_double_str(val, rc.redraw_s)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for redraw_s";
          return false;
        }
      } else if (key == "user_informed") {
        if (!parse_bool_str(val, rc.user_informed)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for user_informed";
          return false;
        }
      } else if (key == "previous_display_retained") {
        if (!parse_bool_str(val, rc.previous_display_retained)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for previous_display_retained";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [redraw] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Legend) {
      auto& lc = out.legend_checks.back();
      if (key == "check_id") lc.check_id = val;
      else if (key == "depth_unit") lc.depth_unit = val;
      else if (key == "height_unit") lc.height_unit = val;
      else if (key == "compilation_scale_den") {
        if (!parse_int_str(val, lc.compilation_scale_den)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for compilation_scale_den";
          return false;
        }
      } else if (key == "catzoc_indicator") lc.catzoc_indicator = val;
      else if (key == "non_bathy_quality") lc.non_bathy_quality = val;
      else if (key == "sounding_datum") lc.sounding_datum = val;
      else if (key == "vertical_datum") lc.vertical_datum = val;
      else if (key == "uses_feature_level_verdat") {
        if (!parse_bool_str(val, lc.uses_feature_level_verdat)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for uses_feature_level_verdat";
          return false;
        }
      } else if (key == "horizontal_datum") lc.horizontal_datum = val;
      else if (key == "safety_depth_m") {
        if (!parse_double_str(val, lc.safety_depth_m)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for safety_depth_m";
          return false;
        }
      } else if (key == "selected_safety_contour_m") {
        if (!parse_double_str(val, lc.selected_safety_contour_m)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for selected_safety_contour_m";
          return false;
        }
      } else if (key == "displayed_safety_contour_m") {
        if (!parse_double_str(val, lc.displayed_safety_contour_m)) {
          error = "Line " + std::to_string(line_no) + ": invalid double for displayed_safety_contour_m";
          return false;
        }
      } else if (key == "both_safety_contours_quoted") {
        if (!parse_bool_str(val, lc.both_safety_contours_quoted)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for both_safety_contours_quoted";
          return false;
        }
      } else if (key == "magvar_text") lc.magvar_text = val;
      else if (key == "latest_update_text") lc.latest_update_text = val;
      else if (key == "position_unit") lc.position_unit = val;
      else if (key == "distance_unit") lc.distance_unit = val;
      else if (key == "speed_unit") lc.speed_unit = val;
      else {
        error = "Line " + std::to_string(line_no) + ": unknown [legend] key '" + key + "'";
        return false;
      }
    } else {
      error = "Line " + std::to_string(line_no) + ": key outside section";
      return false;
    }
  }

  return true;
}

bool load_symbols_redraw_legend_file(const std::string& path, SrlScenario& out, std::string& error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    error = "Failed to open file: " + path;
    return false;
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  return parse_symbols_redraw_legend_ini(ss.str(), out, error);
}

std::string format_symbols_redraw_legend_summary(const SymbolsRedrawLegendReport& report) {
  std::ostringstream os;
  os << "S-164 Symbols, Redraw & Legend Report\n";
  os << "Scenario: " << report.scenario_name << "\n";
  os << "Verdict: " << srl_verdict_name(report.verdict)
     << " (invalid=" << report.invalid_count
     << ", warning=" << report.warning_count << ")\n";
  os << "Checks: sym=" << report.symbol_check_count
     << " | txt=" << report.text_check_count
     << " | rdr=" << report.redraw_check_count
     << " | leg=" << report.legend_check_count
     << " | slow_informed=" << report.slow_redraw_informed_count
     << " | dual_contour=" << report.dual_contour_legend_count << "\n";
  if (!report.issues.empty()) {
    os << "Issues:\n";
    for (const auto& iss : report.issues) {
      os << "  [" << (iss.severity == SrlIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
         << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
    }
  }
  return os.str();
}

}  // namespace s100
