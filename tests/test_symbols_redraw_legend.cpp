#include "s100/symbols_redraw_legend.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

namespace {

int g_failures = 0;

void check(bool cond, const char* msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << "\n";
    ++g_failures;
  }
}

bool has_issue(const s100::SymbolsRedrawLegendReport& r,
               s100::SrlIssueSeverity sev,
               const std::string& code) {
  for (const auto& iss : r.issues) {
    if (iss.severity == sev && iss.code == code) return true;
  }
  return false;
}

}  // namespace

int main() {
  // 1. Builtin reference suite: 3 frozen warnings, 0 invalid -> Warning
  {
    const auto sc = s100::builtin_s164_symbols_redraw_legend_scenario();
    const auto rep = s100::evaluate_symbols_redraw_legend(sc);
    check(rep.verdict == s100::SrlVerdict::Warning, "builtin verdict Warning");
    check(rep.invalid_count == 0, "builtin invalid_count == 0");
    check(rep.warning_count == 3, "builtin warning_count == 3");
    check(rep.symbol_check_count == 2, "builtin symbol_check_count == 2");
    check(rep.text_check_count == 3, "builtin text_check_count == 3");
    check(rep.redraw_check_count == 2, "builtin redraw_check_count == 2");
    check(rep.legend_check_count == 1, "builtin legend_check_count == 1");
    check(rep.slow_redraw_informed_count == 1, "builtin slow_redraw_informed_count == 1");
    check(rep.dual_contour_legend_count == 1, "builtin dual_contour_legend_count == 1");
    check(has_issue(rep, s100::SrlIssueSeverity::Warning, "SlowRedrawUserInformed"),
          "builtin SlowRedrawUserInformed");
    check(has_issue(rep, s100::SrlIssueSeverity::Warning, "SafetyContourBothQuoted"),
          "builtin SafetyContourBothQuoted");
    check(has_issue(rep, s100::SrlIssueSeverity::Warning, "NonBathymetricQualityAbsent"),
          "builtin NonBathymetricQualityAbsent");
    const std::string txt = s100::format_symbols_redraw_legend_summary(rep);
    check(txt.find("Verdict: Warning") != std::string::npos, "summary has Verdict: Warning");
    check(txt.find("SlowRedrawUserInformed") != std::string::npos,
          "summary has SlowRedrawUserInformed");
  }

  // 2. Pure Valid scenario (all passing, no warnings)
  {
    s100::SrlScenario sc;
    sc.scenario_name = "Pure Valid";
    sc.symbol_checks.push_back({"S1", "CHKSYM01", true, 5.0, 5.0, 16});
    sc.text_checks.push_back({"T1", "Chart", 1.0, 3.5});
    sc.redraw_checks.push_back({"R1", false, 4.9, false, false});
    s100::SrlLegendCheck lc;
    lc.check_id = "L1";
    lc.catzoc_indicator = "ZOC A2";
    lc.non_bathy_quality = "High";
    lc.sounding_datum = "LAT";
    lc.vertical_datum = "MSL";
    lc.selected_safety_contour_m = 10.0;
    lc.displayed_safety_contour_m = 10.0;
    lc.magvar_text = "1.0W 2023 (0.0)";
    lc.latest_update_text = "ISDT=20230301 UPDN=1";
    sc.legend_checks.push_back(lc);
    const auto rep = s100::evaluate_symbols_redraw_legend(sc);
    check(rep.verdict == s100::SrlVerdict::Valid, "pure valid verdict");
    check(rep.invalid_count == 0, "pure valid invalid_count == 0");
    check(rep.warning_count == 0, "pure valid warning_count == 0");
  }

  // 3. Negative cases: symbol min, CHKSYM01 mm & px, text height, redraw, legend
  {
    s100::SrlScenario sc;
    sc.scenario_name = "All Negatives";
    sc.symbol_checks.push_back({"SYM_LOW", "BOYLAT14", false, 4.0, 3.8, 12});
    sc.symbol_checks.push_back({"CHK_BAD", "CHKSYM01", true, 5.0, 5.6, 15});
    sc.text_checks.push_back({"TXT_LOW", "PickReport", 1.2, 4.1});  // needs >= 4.2
    sc.redraw_checks.push_back({"RDR_NORM_BAD", false, 5.0, true, true});
    sc.redraw_checks.push_back({"RDR_DENSE_BAD", true, 6.2, true, false});
    s100::SrlLegendCheck lc;
    lc.check_id = "LEG_BAD";
    lc.depth_unit = "ft";
    lc.horizontal_datum = "NAD83";
    lc.uses_feature_level_verdat = true;
    lc.catzoc_indicator = "ZOC B";
    lc.sounding_datum = "LAT";
    lc.vertical_datum = "MSL";
    lc.selected_safety_contour_m = 12.0;
    lc.displayed_safety_contour_m = 20.0;
    lc.both_safety_contours_quoted = false;
    lc.magvar_text = "1.0E 2023";
    lc.latest_update_text = "UPDN=1";
    sc.legend_checks.push_back(lc);

    const auto rep = s100::evaluate_symbols_redraw_legend(sc);
    check(rep.verdict == s100::SrlVerdict::Invalid, "negatives verdict Invalid");
    check(has_issue(rep, s100::SrlIssueSeverity::Invalid, "SymbolBelowPreslibMin"),
          "SymbolBelowPreslibMin");
    check(has_issue(rep, s100::SrlIssueSeverity::Invalid, "ChkSymMmOutOfRange"),
          "ChkSymMmOutOfRange");
    check(has_issue(rep, s100::SrlIssueSeverity::Invalid, "ChkSymPixelsTooSmall"),
          "ChkSymPixelsTooSmall");
    check(has_issue(rep, s100::SrlIssueSeverity::Invalid, "TextBelowViewingDistanceMin"),
          "TextBelowViewingDistanceMin");
    check(has_issue(rep, s100::SrlIssueSeverity::Invalid, "RedrawExceededWithoutFallback"),
          "RedrawExceededWithoutFallback");
    check(has_issue(rep, s100::SrlIssueSeverity::Invalid, "LegendFieldMissingOrInvalid"),
          "LegendFieldMissingOrInvalid");
  }

  // 4. Empty scenario & duplicate/NaN config errors
  {
    s100::SrlScenario empty_sc;
    const auto rep_e = s100::evaluate_symbols_redraw_legend(empty_sc);
    check(rep_e.verdict == s100::SrlVerdict::Invalid, "empty scenario Invalid");
    check(has_issue(rep_e, s100::SrlIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty InvalidScenarioConfig");

    s100::SrlScenario dup_sc;
    dup_sc.text_checks.push_back({"DUP", "Chart", 1.0, 3.6});
    dup_sc.text_checks.push_back({"DUP", "Chart", std::numeric_limits<double>::quiet_NaN(), 3.6});
    const auto rep_d = s100::evaluate_symbols_redraw_legend(dup_sc);
    check(rep_d.verdict == s100::SrlVerdict::Invalid, "dup/NaN scenario Invalid");
    check(has_issue(rep_d, s100::SrlIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "dup/NaN InvalidScenarioConfig");
  }

  // 5. UTF-8 BOM INI roundtrip via std::filesystem::temp_directory_path() + error handling
  {
    const auto tmp_dir = std::filesystem::temp_directory_path();
    const auto ini_path = tmp_dir / "s164_srl_unit_test.ini";
    {
      std::ofstream out(ini_path, std::ios::binary);
      out << "\xEF\xBB\xBF"
          << "# S-164 §4.7-§4.8 INI test\n"
          << "[scenario]\n"
          << "scenario_name = INI Reference\n\n"
          << "[symbol]\n"
          << "check_id = CHK1\n"
          << "symbol_name = CHKSYM01\n"
          << "is_chksym01 = true\n"
          << "min_preslib_mm = 5.0\n"
          << "rendered_mm = 5.2\n"
          << "height_px = 18\n\n"
          << "[text]\n"
          << "check_id = TXT1\n"
          << "surface = Chart\n"
          << "viewing_distance_m = 1.0\n"
          << "uppercase_mm = 3.6\n\n"
          << "[redraw]\n"
          << "check_id = RDR1\n"
          << "is_heavy_area = true\n"
          << "redraw_s = 5.5\n"
          << "user_informed = true\n"
          << "previous_display_retained = true\n\n"
          << "[legend]\n"
          << "check_id = LEG1\n"
          << "depth_unit = m\n"
          << "height_unit = m\n"
          << "compilation_scale_den = 25000\n"
          << "catzoc_indicator = ZOC A1\n"
          << "non_bathy_quality =\n"
          << "sounding_datum = LAT\n"
          << "vertical_datum = MHWS\n"
          << "uses_feature_level_verdat = false\n"
          << "horizontal_datum = WGS 84\n"
          << "safety_depth_m = 10.0\n"
          << "selected_safety_contour_m = 15.0\n"
          << "displayed_safety_contour_m = 20.0\n"
          << "both_safety_contours_quoted = true\n"
          << "magvar_text = 2.5E 2023 (0.1E)\n"
          << "latest_update_text = ISDT=20230301 UPDN=3\n"
          << "position_unit = deg-min\n"
          << "distance_unit = NM\n"
          << "speed_unit = kn\n";
    }
    s100::SrlScenario parsed;
    std::string err;
    const bool loaded = s100::load_symbols_redraw_legend_file(ini_path.string(), parsed, err);
    check(loaded, "load_symbols_redraw_legend_file succeeded");
    check(err.empty(), "load error empty");
    const auto rep = s100::evaluate_symbols_redraw_legend(parsed);
    check(rep.verdict == s100::SrlVerdict::Warning, "INI roundtrip verdict Warning");
    check(rep.warning_count == 3, "INI roundtrip warning_count == 3");
    std::error_code ec;
    std::filesystem::remove(ini_path, ec);

    // Unknown section & invalid literal
    s100::SrlScenario bad;
    const bool ok_bogus = s100::parse_symbols_redraw_legend_ini("[bogus]\nk=1\n", bad, err);
    check(!ok_bogus, "unknown section rejected");
    check(!err.empty(), "unknown section error non-empty");
    const bool ok_badint = s100::parse_symbols_redraw_legend_ini("[symbol]\nheight_px=abc\n", bad, err);
    check(!ok_badint, "invalid height_px rejected");
    check(!err.empty(), "invalid height_px error non-empty");
  }

  if (g_failures != 0) {
    std::cerr << "s164_symbols_redraw_legend: " << g_failures << " CHECK(S) FAILED\n";
    return 1;
  }
  std::printf("s164_symbols_redraw_legend: ALL CHECKS PASSED\n");
  return 0;
}
