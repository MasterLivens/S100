#include "s100/display_settings_extras.hpp"

#include <cmath>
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

bool has_issue(const s100::DisplaySettingsExtrasReport& rep,
               s100::DseIssueSeverity sev, const std::string& code) {
  for (const auto& iss : rep.issues) {
    if (iss.severity == sev && iss.code == code) {
      return true;
    }
  }
  return false;
}

void test_builtin_reference_suite() {
  const auto sc = s100::builtin_s164_display_settings_extras_scenario();
  const auto rep = s100::evaluate_display_settings_extras(sc);
  check(rep.verdict == s100::DseVerdict::Warning, "builtin verdict should be Warning");
  check(rep.invalid_count == 0, "builtin invalid_count should be 0");
  check(rep.warning_count == 3, "builtin warning_count should be 3");
  check(rep.palette_check_count == 3, "builtin palette_check_count == 3");
  check(rep.info_check_count == 3, "builtin info_check_count == 3");
  check(rep.scale_min_check_count == 2, "builtin scale_min_check_count == 2");
  check(rep.light_line_check_count == 2, "builtin light_line_check_count == 2");
  check(rep.language_check_count == 2, "builtin language_check_count == 2");
  check(rep.scale_min_disabled_count == 1, "builtin scale_min_disabled_count == 1");
  check(rep.language_fallback_count == 1, "builtin language_fallback_count == 1");
  check(has_issue(rep, s100::DseIssueSeverity::Warning, "ScaleMinimumDisabled"),
        "builtin should include ScaleMinimumDisabled");
  check(has_issue(rep, s100::DseIssueSeverity::Warning, "FullLightLinesActive"),
        "builtin should include FullLightLinesActive");
  check(has_issue(rep, s100::DseIssueSeverity::Warning, "LanguageFallbackToEnglish"),
        "builtin should include LanguageFallbackToEnglish");

  const std::string summary = s100::format_display_settings_extras_summary(rep);
  check(summary.find("Verdict: Warning") != std::string::npos, "summary includes Verdict: Warning");
  check(summary.find("ScaleMinimumDisabled") != std::string::npos, "summary includes ScaleMinimumDisabled");
}

void test_clean_valid_scenario() {
  s100::DseScenario sc;
  sc.scenario_name = "All Valid";
  sc.palette_checks.push_back({"P1", s100::DsePalette::Day, s100::DsePalette::Day, 225.0});
  sc.palette_checks.push_back({"P2", s100::DsePalette::Dusk, s100::DsePalette::Dusk, 55.0});
  sc.palette_checks.push_back({"P3", s100::DsePalette::Night, s100::DsePalette::Night, 25.0});
  sc.info_checks.push_back({"I1", "LightAllAround", true, true, true, true, true, true});
  sc.scale_min_checks.push_back({"S1", "BuoyLateral", 40000, 50000, true, true});
  sc.light_line_checks.push_back({"L1", "LightSectored", false, false});
  sc.language_checks.push_back({"G1", "PortEntry", "fra", true, true, "fra", "Entree du port"});

  const auto rep = s100::evaluate_display_settings_extras(sc);
  check(rep.verdict == s100::DseVerdict::Valid, "clean scenario verdict Valid");
  check(rep.invalid_count == 0 && rep.warning_count == 0, "clean scenario has zero issues");
}

void test_invalid_scenario_config() {
  // 1. Empty scenario
  {
    s100::DseScenario empty;
    const auto rep = s100::evaluate_display_settings_extras(empty);
    check(rep.verdict == s100::DseVerdict::Invalid, "empty scenario is Invalid");
    check(has_issue(rep, s100::DseIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty scenario emits InvalidScenarioConfig");
  }
  // 2. Duplicate check_id, NaN luma, non-positive scale, bad ISO lang
  {
    s100::DseScenario sc;
    sc.palette_checks.push_back({"DUP", s100::DsePalette::Day, s100::DsePalette::Day,
                                 std::numeric_limits<double>::quiet_NaN()});
    sc.info_checks.push_back({"DUP", "", true, false, true, false, true, false});
    sc.scale_min_checks.push_back({"SM1", "Buoy", 0, 50000, true, false});
    sc.language_checks.push_back({"LG1", "Note", "FR", true, true, "eng", "Text"});
    const auto rep = s100::evaluate_display_settings_extras(sc);
    check(rep.verdict == s100::DseVerdict::Invalid, "bad config is Invalid");
    check(rep.invalid_count >= 5, "multiple InvalidScenarioConfig issues recorded");
    check(has_issue(rep, s100::DseIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "bad config emits InvalidScenarioConfig");
  }
}

void test_palette_violations() {
  // Active != requested
  {
    s100::DseScenario sc;
    sc.palette_checks.push_back({"P1", s100::DsePalette::Night, s100::DsePalette::Day, 220.0});
    const auto rep = s100::evaluate_display_settings_extras(sc);
    check(rep.verdict == s100::DseVerdict::Invalid, "palette mismatch is Invalid");
    check(has_issue(rep, s100::DseIssueSeverity::Invalid, "PaletteComplianceViolation"),
          "palette mismatch emits PaletteComplianceViolation");
  }
  // Night luma >= 60 and non-decreasing hierarchy
  {
    s100::DseScenario sc;
    sc.palette_checks.push_back({"PD", s100::DsePalette::Day, s100::DsePalette::Day, 100.0});
    sc.palette_checks.push_back({"PK", s100::DsePalette::Dusk, s100::DsePalette::Dusk, 85.0});
    sc.palette_checks.push_back({"PN", s100::DsePalette::Night, s100::DsePalette::Night, 90.0});
    const auto rep = s100::evaluate_display_settings_extras(sc);
    check(rep.verdict == s100::DseVerdict::Invalid, "luma violations are Invalid");
    check(rep.invalid_count == 3, "night>=60, dusk>=day-20, night>=dusk -> 3 violations");
  }
}

void test_info_scale_light_lang_violations() {
  s100::DseScenario sc;
  // §3.4.6 violation
  sc.info_checks.push_back({"I-BAD", "Beacon", true, true, true, false, false, true});
  // §3.4.7 violation
  sc.scale_min_checks.push_back({"S-BAD", "Buoy", 100000, 50000, true, true});
  // §3.4.8 violation
  sc.light_line_checks.push_back({"L-BAD", "LightSectored", true, false});
  // §3.4.9 / §3.4.10 violations (empty text, wrong fallback, missing fallback)
  sc.language_checks.push_back({"G-EMPTY", "Item1", "fra", true, true, "fra", ""});
  sc.language_checks.push_back({"G-WRONG", "Item2", "fra", true, true, "eng", "Fallback too early"});
  sc.language_checks.push_back({"G-NOFB", "Item3", "deu", false, false, "deu", "Not english"});

  const auto rep = s100::evaluate_display_settings_extras(sc);
  check(rep.verdict == s100::DseVerdict::Invalid, "combined violations verdict Invalid");
  check(has_issue(rep, s100::DseIssueSeverity::Invalid, "AdditionalInfoHighlightViolation"),
        "AdditionalInfoHighlightViolation emitted");
  check(has_issue(rep, s100::DseIssueSeverity::Invalid, "ScaleMinimumVisibilityViolation"),
        "ScaleMinimumVisibilityViolation emitted");
  check(has_issue(rep, s100::DseIssueSeverity::Invalid, "FullLightLinesMismatch"),
        "FullLightLinesMismatch emitted");
  check(has_issue(rep, s100::DseIssueSeverity::Invalid, "LanguageRenderingViolation"),
        "LanguageRenderingViolation emitted");
}

void test_ini_parse_and_file_io() {
  const std::string ini =
      "\xEF\xBB\xBF"
      "# S-164 §3.4.5-§3.4.10 INI test\n"
      "[scenario]\n"
      "name = INI Roundtrip\n"
      "\n"
      "[palette]\n"
      "check_id = P-DAY\n"
      "requested_palette = Day\n"
      "active_palette = Day\n"
      "measured_luma = 235.5\n"
      "\n"
      "[info]\n"
      "check_id = I-1\n"
      "feature_name = AnchorBerth\n"
      "has_info = true\n"
      "has_document = false\n"
      "highlight_info_on = true\n"
      "highlight_document_on = false\n"
      "observed_info_symbol = true\n"
      "observed_document_symbol = false\n"
      "\n"
      "[scale_min]\n"
      "check_id = SM-1\n"
      "feature_name = BuoyLateral\n"
      "display_scale_den = 100000\n"
      "scale_minimum_den = 50000\n"
      "scale_min_enabled = false\n"
      "observed_visible = true\n"
      "\n"
      "[light_line]\n"
      "check_id = LL-1\n"
      "feature_name = LightSectored\n"
      "full_light_lines_on = true\n"
      "observed_full_length = true\n"
      "\n"
      "[language]\n"
      "check_id = LG-1\n"
      "subject_name = NoteA\n"
      "requested_lang = spa\n"
      "language_pack_installed = false\n"
      "translation_available = false\n"
      "observed_lang = eng\n"
      "observed_text = Caution Area\n";

  const auto tmp_path = std::filesystem::temp_directory_path() / "s164_dse_test_valid.ini";
  {
    std::ofstream ofs(tmp_path, std::ios::binary);
    ofs << ini;
  }

  s100::DseScenario sc;
  std::string err;
  check(s100::load_display_settings_extras_file(tmp_path.string(), sc, err),
        "load valid INI with UTF-8 BOM succeeds");
  std::filesystem::remove(tmp_path);

  check(sc.scenario_name == "INI Roundtrip", "scenario_name parsed");
  const auto rep = s100::evaluate_display_settings_extras(sc);
  check(rep.verdict == s100::DseVerdict::Warning, "INI scenario verdict Warning");
  check(rep.invalid_count == 0 && rep.warning_count == 3, "INI scenario has 0 invalid, 3 warnings");

  // Unknown section and bad enum should fail
  s100::DseScenario bad;
  check(!s100::parse_display_settings_extras_ini("[unknown]\na=1\n", bad, err),
        "unknown section rejected");
  check(!err.empty(), "error populated on unknown section");
  check(!s100::parse_display_settings_extras_ini("[palette]\nrequested_palette=Sunset\n", bad, err),
        "invalid palette enum rejected");
  check(!s100::load_display_settings_extras_file(
            (std::filesystem::temp_directory_path() / "s164_dse_nonexistent_xyz.ini").string(),
            bad, err),
        "nonexistent file fails cleanly");
}

}  // namespace

int main() {
  test_builtin_reference_suite();
  test_clean_valid_scenario();
  test_invalid_scenario_config();
  test_palette_violations();
  test_info_scale_light_lang_violations();
  test_ini_parse_and_file_io();

  if (g_failures > 0) {
    std::cerr << "s164_display_settings_extras FAILED with " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "s164_display_settings_extras PASSED\n";
  return 0;
}
