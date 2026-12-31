#include "s100/date_dependent_display.hpp"

#include <algorithm>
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

bool has_issue(const s100::DateDependentDisplayReport& r,
               s100::DddIssueSeverity sev,
               const std::string& code) {
  return std::any_of(r.issues.begin(), r.issues.end(), [&](const s100::DddValidationIssue& it) {
    return it.severity == sev && it.code == code;
  });
}

void test_builtin_suite() {
  const auto s = s100::builtin_s164_date_dependent_display_scenario();
  const auto r = s100::evaluate_date_dependent_display(s);

  check(r.verdict == s100::DddVerdict::Warning, "builtin verdict should be Warning");
  check(r.invalid_count == 0, "builtin invalid_count == 0");
  check(r.warning_count == 6, "builtin warning_count == 6 (3 NRT + 1 wrap + 2 route alerts)");
  check(r.feature_check_count == 4, "builtin feature_check_count == 4");
  check(r.route_check_count == 3, "builtin route_check_count == 3");
  check(r.non_real_time_active_count == 3, "builtin non_real_time_active_count == 3");
  check(r.periodic_wrap_count == 1, "builtin periodic_wrap_count == 1");
  check(r.active_route_indication_count == 2, "builtin active_route_indication_count == 2");

  check(has_issue(r, s100::DddIssueSeverity::Warning, "DisplayNotRealTimeActive"),
        "builtin has DisplayNotRealTimeActive");
  check(has_issue(r, s100::DddIssueSeverity::Warning, "PeriodicYearWrapActive"),
        "builtin has PeriodicYearWrapActive");
  check(has_issue(r, s100::DddIssueSeverity::Warning, "RouteCheckDateDependentAlert"),
        "builtin has RouteCheckDateDependentAlert");

  const std::string summary = s100::format_date_dependent_display_summary(r);
  check(summary.find("Verdict: Warning") != std::string::npos, "summary includes Verdict: Warning");
  check(summary.find("PeriodicYearWrapActive") != std::string::npos,
        "summary includes PeriodicYearWrapActive");
}

void test_clean_valid_open_ended_current_date() {
  s100::DddScenario s;
  s.scenario_name = "Open-Ended DateStart Current Date";
  s100::DddFeatureCheck f;
  f.check_id = "DDD_OPEN_START";
  f.feature_name = "BuoyLateral";
  f.kind = s100::DddTemporalKind::DateStartEnd;
  f.date_start = "2024-02-29"; // Leap year valid!
  f.date_end = "";             // Open-ended
  f.view_mode = s100::DddViewMode::CurrentDate;
  f.current_date = "2026-12-31";
  f.observed_visible = true;
  f.highlight_date_dependent_on = true;
  f.observed_highlighted = true;
  s.feature_checks.push_back(f);

  const auto r = s100::evaluate_date_dependent_display(s);
  check(r.verdict == s100::DddVerdict::Valid, "open-ended current date verdict is Valid");
  check(r.invalid_count == 0 && r.warning_count == 0, "0 invalid and 0 warning");
}

void test_all_five_invalid_rules() {
  // 1. InvalidScenarioConfig: empty, duplicate ID, bad leap date, reversed range, open FixedDateRange, bad xtd_nm
  {
    s100::DddScenario empty_s;
    const auto r0 = s100::evaluate_date_dependent_display(empty_s);
    check(r0.verdict == s100::DddVerdict::Invalid, "empty scenario is Invalid");
    check(has_issue(r0, s100::DddIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty emits InvalidScenarioConfig");

    s100::DddScenario bad;
    s100::DddFeatureCheck f1;
    f1.check_id = "DUP";
    f1.feature_name = "";
    f1.current_date = "2023-02-29"; // Non-leap year!
    bad.feature_checks.push_back(f1);

    s100::DddFeatureCheck f2;
    f2.check_id = "BAD_FIXED";
    f2.feature_name = "TSS";
    f2.kind = s100::DddTemporalKind::FixedDateRange;
    f2.date_start = "2023-12-01";
    f2.date_end = "2023-11-01"; // Reversed
    f2.view_mode = s100::DddViewMode::CurrentDate;
    f2.current_date = "2026-12-31";
    bad.feature_checks.push_back(f2);

    s100::DddRouteCheck rc;
    rc.check_id = "DUP";
    rc.feature_name = "Buoy";
    rc.xtd_nm = std::numeric_limits<double>::quiet_NaN();
    rc.viewing_start = "2026-12-31";
    bad.route_checks.push_back(rc);

    const auto r1 = s100::evaluate_date_dependent_display(bad);
    check(r1.verdict == s100::DddVerdict::Invalid, "bad config is Invalid");
    check(r1.invalid_count >= 5, "multiple InvalidScenarioConfig issues emitted");
  }

  // 2. DateDependentVisibilityViolation
  {
    auto s = s100::builtin_s164_date_dependent_display_scenario();
    s.feature_checks[0].observed_visible = true; // Out-of-date buoy wrongly shown
    const auto r = s100::evaluate_date_dependent_display(s);
    check(r.verdict == s100::DddVerdict::Invalid, "visibility mismatch -> Invalid");
    check(has_issue(r, s100::DddIssueSeverity::Invalid, "DateDependentVisibilityViolation"),
          "emits DateDependentVisibilityViolation");
  }

  // 3. DateDependentHighlightViolation
  {
    auto s = s100::builtin_s164_date_dependent_display_scenario();
    s.feature_checks[1].observed_highlighted = false;
    const auto r = s100::evaluate_date_dependent_display(s);
    check(r.verdict == s100::DddVerdict::Invalid, "highlight mismatch -> Invalid");
    check(has_issue(r, s100::DddIssueSeverity::Invalid, "DateDependentHighlightViolation"),
          "emits DateDependentHighlightViolation");
  }

  // 4. MissingNotRealTimeIndication (missing flag OR wrong prefix)
  {
    auto s = s100::builtin_s164_date_dependent_display_scenario();
    s.feature_checks[1].not_real_time_notice_text = "Historical View";
    const auto r = s100::evaluate_date_dependent_display(s);
    check(r.verdict == s100::DddVerdict::Invalid, "wrong NRT prefix -> Invalid");
    check(has_issue(r, s100::DddIssueSeverity::Invalid, "MissingNotRealTimeIndication"),
          "emits MissingNotRealTimeIndication");
  }

  // 5. DateDependentRouteCheckViolation
  {
    auto s = s100::builtin_s164_date_dependent_display_scenario();
    s.route_checks[0].route_indication_raised = false;
    const auto r = s100::evaluate_date_dependent_display(s);
    check(r.verdict == s100::DddVerdict::Invalid, "missed route indication -> Invalid");
    check(has_issue(r, s100::DddIssueSeverity::Invalid, "DateDependentRouteCheckViolation"),
          "emits DateDependentRouteCheckViolation");
  }
}

void test_utf8_ini_roundtrip_and_errors() {
  const std::string ini =
      "\xEF\xBB\xBF"
      "# S-164 §3.3.3 Date Dependent Display INI\n"
      "[scenario]\n"
      "name = INI Date Dependent Test\n\n"
      "[feature]\n"
      "check_id = F_WRAP\n"
      "feature_name = BuoySpecialPurpose\n"
      "kind = PeriodicDateRange\n"
      "date_start = 11-01\n"
      "date_end = 03-31\n"
      "view_mode = SingleDate\n"
      "current_date = 2026-07-01\n"
      "viewing_start = 2026-02-10\n"
      "observed_visible = true\n"
      "highlight_date_dependent_on = true\n"
      "observed_highlighted = true\n"
      "not_real_time_notice_shown = true\n"
      "not_real_time_notice_text = Display Not Real Time (2026-02-10)\n\n"
      "[route]\n"
      "check_id = R_TSS\n"
      "feature_name = TrafficSeparationSchemeLanePart\n"
      "kind = FixedDateRange\n"
      "date_start = 2023-11-01\n"
      "date_end = 2023-12-01\n"
      "view_mode = SingleDate\n"
      "viewing_start = 2023-11-15\n"
      "xtd_nm = 0.20\n"
      "inside_xtd_corridor = true\n"
      "route_indication_raised = true\n";

  const auto tmp_path =
      std::filesystem::temp_directory_path() / "s100_test_date_dependent_display.ini";
  {
    std::ofstream ofs(tmp_path, std::ios::binary);
    ofs << ini;
  }

  s100::DddScenario loaded;
  std::string err;
  const bool ok = s100::load_date_dependent_display_file(tmp_path.string(), loaded, err);
  std::filesystem::remove(tmp_path);

  check(ok && err.empty(), "UTF-8 BOM INI load succeeds");
  const auto r = s100::evaluate_date_dependent_display(loaded);
  check(r.verdict == s100::DddVerdict::Warning, "loaded INI verdict is Warning");
  check(r.invalid_count == 0 && r.warning_count == 3, "loaded INI has 0 invalid, 3 warnings");

  s100::DddScenario bad_out;
  check(!s100::parse_date_dependent_display_ini("[bogus]\na=b\n", bad_out, err) && !err.empty(),
        "unknown section fails with error");
  check(!s100::parse_date_dependent_display_ini("[feature]\nkind=Lunar\n", bad_out, err) && !err.empty(),
        "invalid kind enum fails with error");
  check(!s100::parse_date_dependent_display_ini("[feature]\nview_mode=Weekly\n", bad_out, err) && !err.empty(),
        "invalid view_mode enum fails with error");
  check(!s100::parse_date_dependent_display_ini("[route]\nxtd_nm=wide\n", bad_out, err) && !err.empty(),
        "invalid float fails with error");
  check(!s100::load_date_dependent_display_file(
            (std::filesystem::temp_directory_path() / "s100_nonexistent_ddd_99999.ini").string(),
            bad_out, err),
        "missing file fails cleanly");
}

} // namespace

int main() {
  test_builtin_suite();
  test_clean_valid_open_ended_current_date();
  test_all_five_invalid_rules();
  test_utf8_ini_roundtrip_and_errors();

  if (g_failures > 0) {
    std::cerr << "s164_date_dependent_display FAILED (" << g_failures << " checks)\n";
    return 1;
  }
  std::cout << "s164_date_dependent_display PASSED\n";
  return 0;
}
