#include "s100/scale_nav_purpose.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {

int g_failures = 0;

void check(bool cond, const char* msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << "\n";
    ++g_failures;
  }
}

bool has_issue(const s100::ScaleNavPurposeReport& r,
               s100::SnpIssueSeverity sev,
               const std::string& code) {
  for (const auto& iss : r.issues) {
    if (iss.severity == sev && iss.code == code) return true;
  }
  return false;
}

}  // namespace

int main() {
  using namespace s100;

  // 1. Direct helper tests: overscale factor 1dp & SCAMIN
  check(std::fabs(compute_overscale_factor_1dp(25000, 20000) - 1.3) < 1e-6, "25k/20k -> 1.3");
  check(std::fabs(compute_overscale_factor_1dp(52000, 20000) - 2.6) < 1e-6, "52k/20k -> 2.6");
  check(std::fabs(compute_overscale_factor_1dp(25000, 25000) - 1.0) < 1e-6, "equal scale -> 1.0");
  check(std::fabs(compute_overscale_factor_1dp(25000, 50000) - 1.0) < 1e-6, "underscaled -> 1.0");

  check(resolve_scamin_feature_visible(true, 90000, 119000), "90k <= 119k visible");
  check(resolve_scamin_feature_visible(true, 100000, 119000), "100k <= 119k visible");
  check(!resolve_scamin_feature_visible(true, 200000, 119000), "200k > 119k suppressed");
  check(!resolve_scamin_feature_visible(true, 200000, 179999), "200k > 179999 suppressed");
  check(resolve_scamin_feature_visible(false, 200000, 119000), "SCAMIN disabled -> visible");
  check(resolve_scamin_feature_visible(true, 500000, 0), "no SCAMIN (0) -> visible");

  // 2. Builtin S-164 §3.9 reference suite
  {
    const SnpScenario sc = builtin_s164_scale_nav_purpose_scenario();
    check(sc.cases.size() == 11, "builtin suite has 11 cases");
    check(sc.features.size() == 8, "builtin suite has 8 SCAMIN features");
    const auto rep = evaluate_scale_nav_purpose(sc);
    check(rep.verdict == SnpVerdict::Warning, "builtin suite verdict is Warning");
    check(rep.invalid_count == 0, "builtin suite has 0 invalids");
    check(rep.warning_count == 3, "builtin suite has 3 frozen warnings");
    check(rep.overscale_case_count == 4, "builtin suite overscale_case_count == 4");
    check(rep.larger_scale_case_count == 2, "builtin suite larger_scale_case_count == 2");
    check(rep.overlap_case_count == 1, "builtin suite overlap_case_count == 1");
    check(rep.visible_scamin_feature_count == 6, "builtin suite visible SCAMIN == 6");
    check(rep.suppressed_scamin_feature_count == 2, "builtin suite suppressed SCAMIN == 2");
    check(has_issue(rep, SnpIssueSeverity::Warning, "OverscaleActive"), "OverscaleActive warning");
    check(has_issue(rep, SnpIssueSeverity::Warning, "SameScaleOverlapPresent"), "SameScaleOverlapPresent warning");
    check(has_issue(rep, SnpIssueSeverity::Warning, "ScaleMinimumDisabled"), "ScaleMinimumDisabled warning");

    const std::string text = format_scale_nav_purpose_summary(rep);
    check(text.find("S-164 Scale & Navigation Purpose Report") != std::string::npos, "summary title");
    check(text.find("AP(OVERSC01)") != std::string::npos, "summary mentions AP(OVERSC01)");
  }

  // 3. Clean Valid scenario (no warnings, no invalids)
  {
    SnpScenario sc;
    sc.scenario_name = "Clean Valid";
    SnpCase c;
    c.case_id = "C_OK";
    c.case_name = "CleanScale";
    c.kind = SnpCaseKind::DifferentScaleFill;
    c.cell_id = "101AA00X01NE.000";
    c.display_scale_den = 25000;
    c.max_display_scale_den = 25000;
    c.chart_scale_boundaries = true;
    c.has_adjacent_different_scale = true;
    c.boundary_style = SnpBoundaryStyle::SolidChgrd;
    c.smaller_scale_fill_complete = true;
    sc.cases.push_back(c);
    const auto rep = evaluate_scale_nav_purpose(sc);
    check(rep.verdict == SnpVerdict::Valid, "clean scenario verdict is Valid");
    check(rep.invalid_count == 0 && rep.warning_count == 0, "clean scenario has 0 issues");
  }

  // 4. Negative: all hard Invalid rules
  {
    SnpScenario empty;
    const auto rep = evaluate_scale_nav_purpose(empty);
    check(rep.verdict == SnpVerdict::Invalid, "empty scenario Invalid");
    check(has_issue(rep, SnpIssueSeverity::Invalid, "InvalidScenarioConfig"), "InvalidScenarioConfig");
  }
  {
    SnpScenario sc;
    // Overscale violations
    {
      SnpCase c;
      c.case_id = "BAD_OS";
      c.kind = SnpCaseKind::OverscaleIndication;
      c.cell_id = "101AA00X01NE.000";
      c.display_scale_den = 8000;
      c.max_display_scale_den = 25000;
      c.largest_available_scale_den = 10000;
      c.observed_overscale_indication = false;
      c.observed_overscale_factor = 1.5;
      c.observed_overscale_pattern = false;
      c.observed_larger_scale_indication = false;
      sc.cases.push_back(c);
    }
    // ScaleBoundary + DifferentScaleFill violation
    {
      SnpCase c;
      c.case_id = "BAD_BDY";
      c.kind = SnpCaseKind::DifferentScaleFill;
      c.cell_id = "101AA00X0000.000";
      c.display_scale_den = 45000;
      c.max_display_scale_den = 25000;
      c.chart_scale_boundaries = true;
      c.has_adjacent_different_scale = true;
      c.boundary_style = SnpBoundaryStyle::InvalidStyle;
      c.smaller_scale_fill_complete = false;
      sc.cases.push_back(c);
    }
    // OverlappingData violations
    {
      SnpCase c;
      c.case_id = "BAD_OV";
      c.kind = SnpCaseKind::OverlappingData;
      c.cell_id = "101AA00OVRLP.000";
      c.display_scale_den = 90000;
      c.max_display_scale_den = 90000;
      c.is_same_scale_overlap = true;
      c.displayed_overlap_cell_count = 2;
      c.observed_overlap_indication = false;
      sc.cases.push_back(c);
    }
    // ScaleMinimum violation
    {
      SnpCase c;
      c.case_id = "BAD_SM";
      c.kind = SnpCaseKind::ScaleMinimum;
      c.cell_id = "101AA00SCAMN.000";
      c.display_scale_den = 200000;
      c.max_display_scale_den = 90000;
      c.scale_minimum_enabled = true;
      sc.cases.push_back(c);
      sc.features.push_back(SnpScaminFeature{"F_BAD", "BAD_SM", 119000, true, true});
    }
    // InvalidCaseConfig (bad case + bad feature)
    {
      SnpCase c;
      c.case_id = "BAD_CFG";
      c.cell_id = "";
      c.display_scale_den = 0;
      c.max_display_scale_den = -1;
      sc.cases.push_back(c);
      sc.features.push_back(SnpScaminFeature{"", "UNKNOWN", -5, false, true});
    }

    const auto rep = evaluate_scale_nav_purpose(sc);
    check(rep.verdict == SnpVerdict::Invalid, "all-negative verdict is Invalid");
    check(has_issue(rep, SnpIssueSeverity::Invalid, "MissingOverscaleIndication"), "MissingOverscaleIndication");
    check(has_issue(rep, SnpIssueSeverity::Invalid, "OverscaleFactorMismatch"), "OverscaleFactorMismatch");
    check(has_issue(rep, SnpIssueSeverity::Invalid, "MissingOverscalePattern"), "MissingOverscalePattern");
    check(has_issue(rep, SnpIssueSeverity::Invalid, "MissingLargerScaleIndication"), "MissingLargerScaleIndication");
    check(has_issue(rep, SnpIssueSeverity::Invalid, "InvalidScaleBoundaryStyle"), "InvalidScaleBoundaryStyle");
    check(has_issue(rep, SnpIssueSeverity::Invalid, "SimultaneousOverlapDisplay"), "SimultaneousOverlapDisplay");
    check(has_issue(rep, SnpIssueSeverity::Invalid, "MissingOverlapIndication"), "MissingOverlapIndication");
    check(has_issue(rep, SnpIssueSeverity::Invalid, "ScaleMinimumRuleViolation"), "ScaleMinimumRuleViolation");
    check(has_issue(rep, SnpIssueSeverity::Invalid, "InvalidCaseConfig"), "InvalidCaseConfig");
  }

  // 5. UTF-8 BOM INI round-trip via std::filesystem::temp_directory_path() + invalid INI rejection
  {
    const std::string ini_bom =
        "\xEF\xBB\xBF"
        "# S-164 §3.9 INI\n"
        "[scenario]\n"
        "scenario_name = SNP INI Roundtrip\n"
        "\n[case]\n"
        "case_id = C_OS\n"
        "case_name = OverscaleIndication1\n"
        "kind = OverscaleIndication\n"
        "cell_id = 101AA00X01NE.000\n"
        "display_scale_den = 20000\n"
        "max_display_scale_den = 25000\n"
        "observed_overscale_factor = 1.3\n"
        "\n[case]\n"
        "case_id = C_SM\n"
        "case_name = ScaleMinimum_200k_Off\n"
        "kind = ScaleMinimum\n"
        "cell_id = 101AA00SCAMN.000\n"
        "display_scale_den = 200000\n"
        "max_display_scale_den = 90000\n"
        "scale_minimum_enabled = false\n"
        "\n[feature]\n"
        "feature_id = F1\n"
        "case_id = C_SM\n"
        "scale_minimum = 119000\n"
        "observed_visible = true\n";

    const auto tmp_path = std::filesystem::temp_directory_path() / "s164_snp_unit_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      check(static_cast<bool>(ofs), "open temp INI for write");
      ofs << ini_bom;
    }

    SnpScenario loaded;
    std::string err;
    check(load_scale_nav_purpose_file(tmp_path.string(), loaded, err), "load UTF-8 BOM INI succeeds");
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    const auto rep = evaluate_scale_nav_purpose(loaded);
    check(rep.verdict == SnpVerdict::Warning, "INI scenario verdict is Warning");
    check(rep.invalid_count == 0, "INI scenario has 0 invalids");
    check(rep.overscale_case_count == 1, "INI overscale_case_count == 1");
    check(rep.visible_scamin_feature_count == 1, "INI visible_scamin_feature_count == 1");

    SnpScenario bad;
    std::string bad_err;
    check(!parse_scale_nav_purpose_ini("[bogus]\nk = v\n", bad, bad_err), "unknown section rejected");
    check(!bad_err.empty(), "unknown section populates error");
    check(!parse_scale_nav_purpose_ini("[case]\nkind = NotAKind\n", bad, bad_err), "invalid kind rejected");
  }

  if (g_failures > 0) {
    std::cerr << "s164_scale_nav_purpose: " << g_failures << " FAILED\n";
    return 1;
  }
  std::cout << "s164_scale_nav_purpose: ALL CHECKS PASSED\n";
  return 0;
}
