#include "s100/safety_depth_shallow_labels.hpp"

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

bool has_issue(const s100::SafetyDepthShallowLabelsReport& r,
               s100::SdlIssueSeverity sev,
               const std::string& code) {
  for (const auto& iss : r.issues) {
    if (iss.severity == sev && iss.code == code) return true;
  }
  return false;
}

}  // namespace

int main() {
  using namespace s100;

  // 1. Direct helper tests: §3.4.2 SafetyDepth
  check(resolve_expected_sounding_state(false, 2.0, 10.0) == SdlSoundingState::Suppressed,
        "spot_soundings_on=false -> Suppressed");
  check(resolve_expected_sounding_state(true, 9.9, 10.0) == SdlSoundingState::Emphasised,
        "depth < safety_depth -> Emphasised");
  check(resolve_expected_sounding_state(true, 10.0, 10.0) == SdlSoundingState::Normal,
        "depth == safety_depth -> Normal");
  check(resolve_expected_sounding_state(true, 11.2, 12.0) == SdlSoundingState::Emphasised,
        "safety_depth > safety_contour (12m/10m): 11.2m -> Emphasised");

  // 2. Direct helper tests: §3.4.3 ShallowPattern
  check(resolve_expected_shallow_pattern(true, 5.0, 10.0), "unsafe max<=SC with pattern ON -> true");
  check(resolve_expected_shallow_pattern(true, 10.0, 10.0), "unsafe boundary max==SC with pattern ON -> true");
  check(!resolve_expected_shallow_pattern(true, 20.0, 10.0), "safe water max>SC with pattern ON -> false");
  check(!resolve_expected_shallow_pattern(false, 5.0, 10.0), "pattern OFF -> false");

  // 3. Direct helper tests: §3.4.4 ContourLabels
  check(!resolve_expected_contour_label(false, true, 10.0, 10.0), "contour_labels=false -> never labelled");
  check(resolve_expected_contour_label(true, false, 10.0, 10.0), "safety contour labelled when contour_labels=true");
  check(!resolve_expected_contour_label(true, false, 20.0, 10.0), "other contour hidden when other_depth_contours=false");
  check(resolve_expected_contour_label(true, true, 20.0, 10.0), "other contour labelled when both switches true");

  // 4. Builtin 6-case reference suite
  {
    const SdlScenario sc = builtin_s164_safety_depth_shallow_labels_scenario();
    check(sc.cases.size() == 6, "builtin suite has 6 cases");
    const auto rep = evaluate_safety_depth_shallow_labels(sc);
    check(rep.verdict == SdlVerdict::Warning, "builtin suite verdict is Warning");
    check(rep.invalid_count == 0, "builtin suite has 0 invalids");
    check(rep.warning_count == 3, "builtin suite has 3 frozen warnings");
    check(rep.case_count == 6, "builtin suite case_count == 6");
    check(rep.emphasised_sounding_count == 5, "builtin suite emphasised_sounding_count == 5");
    check(rep.shallow_pattern_area_count == 2, "builtin suite shallow_pattern_area_count == 2");
    check(rep.labelled_contour_count == 3, "builtin suite labelled_contour_count == 3");
    check(rep.safety_depth_exceeds_contour_count == 1, "builtin suite safety_depth_exceeds_contour_count == 1");
    check(has_issue(rep, SdlIssueSeverity::Warning, "SafetyDepthExceedsSafetyContour"),
          "builtin triggers SafetyDepthExceedsSafetyContour");
    check(has_issue(rep, SdlIssueSeverity::Warning, "ShallowPatternActive"),
          "builtin triggers ShallowPatternActive");
    check(has_issue(rep, SdlIssueSeverity::Warning, "SpotSoundingsHidden"),
          "builtin triggers SpotSoundingsHidden");

    const std::string text = format_safety_depth_shallow_labels_summary(rep);
    check(text.find("S-164 Safety Depth, Shallow Pattern & Contour Labels Report") != std::string::npos,
          "summary header present");
    check(text.find("SafetyDepthExceedsSafetyContour") != std::string::npos, "summary lists warning");
  }

  // 5. Clean Valid scenario (no warnings, no invalids)
  {
    SdlScenario sc;
    sc.scenario_name = "Clean Valid";
    sc.cases.push_back(SdlCase{"C1", "SafetyDepth_10_30", "101AA00X0000.000", 52000,
                               10.0, 30.0, true, false, true, false});
    sc.soundings.push_back(SdlSounding{"S1", "C1", 8.0, SdlSoundingState::Emphasised});
    sc.soundings.push_back(SdlSounding{"S2", "C1", 12.0, SdlSoundingState::Normal});
    sc.depth_areas.push_back(SdlDepthArea{"D1", "C1", 0.0, 10.0, true, false});
    sc.contours.push_back(SdlContour{"K1", "C1", 30.0, true, true});
    sc.contours.push_back(SdlContour{"K2", "C1", 20.0, true, false});
    const auto rep = evaluate_safety_depth_shallow_labels(sc);
    check(rep.verdict == SdlVerdict::Valid, "clean scenario verdict is Valid");
    check(rep.invalid_count == 0 && rep.warning_count == 0, "clean scenario has 0 issues");
  }

  // 6. Negative: SafetyDepthEmphasisMismatch, ShallowPatternRuleViolation, ContourLabelRuleViolation
  {
    SdlScenario sc;
    sc.scenario_name = "Rule Violations";
    sc.cases.push_back(SdlCase{"C_BAD", "Violations", "101AA00X0000.000", 52000,
                               12.0, 10.0, true, true, true, false});
    // 11.0 < 12.0 -> expected Emphasised, observed Normal -> mismatch
    sc.soundings.push_back(SdlSounding{"S_BAD", "C_BAD", 11.0, SdlSoundingState::Normal});
    // safe area [10,20] -> expected false, observed true -> violation
    sc.depth_areas.push_back(SdlDepthArea{"D_BAD", "C_BAD", 10.0, 20.0, true, true});
    // non-safety contour 20m with other_depth_contours=false -> expected false, observed true -> violation
    sc.contours.push_back(SdlContour{"K_BAD", "C_BAD", 20.0, true, true});

    const auto rep = evaluate_safety_depth_shallow_labels(sc);
    check(rep.verdict == SdlVerdict::Invalid, "violations override warning -> Invalid");
    check(has_issue(rep, SdlIssueSeverity::Invalid, "SafetyDepthEmphasisMismatch"),
          "SafetyDepthEmphasisMismatch reported");
    check(has_issue(rep, SdlIssueSeverity::Invalid, "ShallowPatternRuleViolation"),
          "ShallowPatternRuleViolation reported");
    check(has_issue(rep, SdlIssueSeverity::Invalid, "ContourLabelRuleViolation"),
          "ContourLabelRuleViolation reported");
    check(has_issue(rep, SdlIssueSeverity::Warning, "SafetyDepthExceedsSafetyContour"),
          "Warning still coexists with Invalid");
  }

  // 7. Negative: InvalidScenarioConfig, InvalidCaseConfig, InvalidItemDefinition
  {
    SdlScenario empty;
    const auto rep = evaluate_safety_depth_shallow_labels(empty);
    check(rep.verdict == SdlVerdict::Invalid, "empty scenario is Invalid");
    check(has_issue(rep, SdlIssueSeverity::Invalid, "InvalidScenarioConfig"), "InvalidScenarioConfig reported");
  }
  {
    SdlScenario sc;
    sc.cases.push_back(SdlCase{"C1", "BadCase", "", -10, -1.0, 10.0, true, false, false, false});
    sc.cases.push_back(SdlCase{"C1", "DupCase", "101AA00X0000.000", 52000, 10.0, 10.0, true, false, false, false});
    sc.soundings.push_back(SdlSounding{"", "UNKNOWN", std::numeric_limits<double>::quiet_NaN(), SdlSoundingState::Unspecified});
    sc.depth_areas.push_back(SdlDepthArea{"DA1", "C1", 20.0, 10.0, false, false});
    sc.contours.push_back(SdlContour{"CNT1", "C1", -5.0, false, false});
    const auto rep = evaluate_safety_depth_shallow_labels(sc);
    check(rep.verdict == SdlVerdict::Invalid, "malformed config/items is Invalid");
    check(has_issue(rep, SdlIssueSeverity::Invalid, "InvalidCaseConfig"), "InvalidCaseConfig reported");
    check(has_issue(rep, SdlIssueSeverity::Invalid, "InvalidItemDefinition"), "InvalidItemDefinition reported");
  }

  // 8. UTF-8 INI with BOM + temp_directory_path file round-trip + invalid INI rejection
  {
    const std::string ini_with_bom =
        "\xEF\xBB\xBF"
        "# S-164 §3.4.2-§3.4.4 INI\n"
        "[scenario]\n"
        "scenario_name = INI Roundtrip\n"
        "\n[case]\n"
        "case_id = C_INI\n"
        "case_name = SafetyDepth_12_10\n"
        "cell_id = 101AA00X0000.000\n"
        "display_scale = 52000\n"
        "safety_depth_m = 12.0\n"
        "safety_contour_m = 10.0\n"
        "spot_soundings_on = true\n"
        "shallow_pattern_on = true\n"
        "contour_labels = true\n"
        "other_depth_contours = false\n"
        "\n[sounding]\n"
        "item_id = S_INI\n"
        "case_id = C_INI\n"
        "depth_m = 11.5\n"
        "observed_state = Emphasised\n"
        "\n[depth_area]\n"
        "item_id = DA_INI\n"
        "case_id = C_INI\n"
        "min_depth_m = 5.0\n"
        "max_depth_m = 10.0\n"
        "observed_shallow_pattern = true\n"
        "\n[contour]\n"
        "item_id = CNT_INI\n"
        "case_id = C_INI\n"
        "depth_m = 10.0\n"
        "observed_labelled = true\n";

    const auto tmp_path = std::filesystem::temp_directory_path() / "s164_sdl_unit_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      check(static_cast<bool>(ofs), "open temp INI for write");
      ofs << ini_with_bom;
    }

    SdlScenario loaded;
    std::string err;
    check(load_safety_depth_shallow_labels_file(tmp_path.string(), loaded, err), "load UTF-8 BOM INI succeeds");
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    const auto rep = evaluate_safety_depth_shallow_labels(loaded);
    check(rep.verdict == SdlVerdict::Warning, "INI scenario verdict is Warning");
    check(rep.invalid_count == 0, "INI scenario has 0 invalids");
    check(rep.emphasised_sounding_count == 1, "INI scenario emphasised == 1");
    check(rep.shallow_pattern_area_count == 1, "INI scenario shallow_pattern == 1");
    check(rep.labelled_contour_count == 1, "INI scenario labelled_contour == 1");

    SdlScenario bad;
    std::string bad_err;
    check(!parse_safety_depth_shallow_labels_ini("[unknown_sec]\na = 1\n", bad, bad_err),
          "unknown INI section rejected");
    check(!bad_err.empty(), "unknown INI section populates error");
    check(!parse_safety_depth_shallow_labels_ini("[case]\ndisplay_scale = nope\n", bad, bad_err),
          "invalid int literal rejected");
  }

  if (g_failures > 0) {
    std::cerr << "s164_safety_depth_shallow_labels: " << g_failures << " FAILED\n";
    return 1;
  }
  std::cout << "s164_safety_depth_shallow_labels: ALL CHECKS PASSED\n";
  return 0;
}
