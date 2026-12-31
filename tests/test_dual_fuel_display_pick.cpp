#include "s100/dual_fuel_display_pick.hpp"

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

bool has_issue(const s100::DualFuelDisplayPickReport& r,
               s100::DfdIssueSeverity sev,
               const std::string& code) {
  return std::any_of(r.issues.begin(), r.issues.end(), [&](const s100::DfdValidationIssue& it) {
    return it.severity == sev && it.code == code;
  });
}

void test_builtin_suite() {
  const auto s = s100::builtin_s164_dual_fuel_display_pick_scenario();
  const auto r = s100::evaluate_dual_fuel_display_pick(s);

  check(r.verdict == s100::DfdVerdict::Warning, "builtin verdict should be Warning");
  check(r.invalid_count == 0, "builtin invalid_count == 0");
  check(r.warning_count == 3, "builtin warning_count == 3");
  check(r.display_check_count == 2, "builtin display_check_count == 2");
  check(r.pick_check_count == 1, "builtin pick_check_count == 1");
  check(r.side_by_side_count == 1, "builtin side_by_side_count == 1");
  check(r.unified_mixed_pick_count == 1, "builtin unified_mixed_pick_count == 1");

  check(has_issue(r, s100::DfdIssueSeverity::Warning, "OlderFormatDataDisplayed"),
        "builtin has OlderFormatDataDisplayed");
  check(has_issue(r, s100::DfdIssueSeverity::Warning, "SideBySideOverlaysOnS101Only"),
        "builtin has SideBySideOverlaysOnS101Only");
  check(has_issue(r, s100::DfdIssueSeverity::Warning, "MixedFormatPickUnified"),
        "builtin has MixedFormatPickUnified");

  const std::string summary = s100::format_dual_fuel_display_pick_summary(r);
  check(summary.find("Verdict: Warning") != std::string::npos, "summary includes Verdict: Warning");
  check(summary.find("MixedFormatPickUnified") != std::string::npos,
        "summary includes MixedFormatPickUnified");
}

void test_clean_valid_s101_only() {
  s100::DfdScenario s;
  s.scenario_name = "Pure S-101 Display";
  s100::DfdDisplayCheck d;
  d.check_id = "DFD_PURE_101";
  d.display_scale_den = 45000;
  d.s101_portrayed = true;
  d.s57_portrayed = false;
  d.s100_overlays_on_s101 = true;
  d.s100_overlays_on_s57 = false;
  s.display_checks.push_back(d);

  const auto r = s100::evaluate_dual_fuel_display_pick(s);
  check(r.verdict == s100::DfdVerdict::Valid, "pure S-101 verdict is Valid");
  check(r.invalid_count == 0 && r.warning_count == 0, "pure S-101 has 0 invalid, 0 warning");
}

void test_all_seven_invalid_rules() {
  // 1. InvalidScenarioConfig: empty, duplicate ID, bad scale, NaN/out-of-range coords, empty class/cell.
  {
    s100::DfdScenario empty_s;
    const auto r0 = s100::evaluate_dual_fuel_display_pick(empty_s);
    check(r0.verdict == s100::DfdVerdict::Invalid, "empty scenario is Invalid");
    check(has_issue(r0, s100::DfdIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty scenario emits InvalidScenarioConfig");

    s100::DfdScenario bad;
    s100::DfdDisplayCheck d;
    d.check_id = "DUP";
    d.display_scale_den = 0;
    d.center_lat_deg = 95.0;
    d.center_lon_deg = std::numeric_limits<double>::quiet_NaN();
    bad.display_checks.push_back(d);
    s100::DfdPickCheck p;
    p.check_id = "DUP";
    p.display_scale_den = -10;
    p.pick_lon_deg = 181.0;
    p.entries.push_back(s100::DfdPickEntry{s100::DfdDataFormat::S101, "", "", true});
    bad.pick_checks.push_back(p);
    const auto r1 = s100::evaluate_dual_fuel_display_pick(bad);
    check(r1.verdict == s100::DfdVerdict::Invalid, "bad config is Invalid");
    check(r1.invalid_count >= 7, "multiple InvalidScenarioConfig issues emitted");
  }

  // 2. MissingOlderFormatNotice (§9.4.1)
  {
    auto s = s100::builtin_s164_dual_fuel_display_pick_scenario();
    s.display_checks[1].older_format_notice_shown = false;
    const auto r = s100::evaluate_dual_fuel_display_pick(s);
    check(r.verdict == s100::DfdVerdict::Invalid, "missing older format notice -> Invalid");
    check(has_issue(r, s100::DfdIssueSeverity::Invalid, "MissingOlderFormatNotice"),
          "emits MissingOlderFormatNotice");
  }

  // 3. MissingDualFuelBoundary (§9.4.1)
  {
    auto s = s100::builtin_s164_dual_fuel_display_pick_scenario();
    s.display_checks[1].format_boundary_shown = false;
    const auto r = s100::evaluate_dual_fuel_display_pick(s);
    check(r.verdict == s100::DfdVerdict::Invalid, "missing dual fuel boundary -> Invalid");
    check(has_issue(r, s100::DfdIssueSeverity::Invalid, "MissingDualFuelBoundary"),
          "emits MissingDualFuelBoundary");
  }

  // 4. S100OverlayOnS57Violation (§9.4.1)
  {
    auto s = s100::builtin_s164_dual_fuel_display_pick_scenario();
    s.display_checks[1].s100_overlays_on_s57 = true;
    const auto r = s100::evaluate_dual_fuel_display_pick(s);
    check(r.verdict == s100::DfdVerdict::Invalid, "S-100 overlay on S-57 -> Invalid");
    check(has_issue(r, s100::DfdIssueSeverity::Invalid, "S100OverlayOnS57Violation"),
          "emits S100OverlayOnS57Violation");
  }

  // 5. DualFuelPickNotUnified (§9.5.1)
  {
    auto s = s100::builtin_s164_dual_fuel_display_pick_scenario();
    s.pick_checks[0].unified_display = false;
    const auto r = s100::evaluate_dual_fuel_display_pick(s);
    check(r.verdict == s100::DfdVerdict::Invalid, "non-unified pick -> Invalid");
    check(has_issue(r, s100::DfdIssueSeverity::Invalid, "DualFuelPickNotUnified"),
          "emits DualFuelPickNotUnified");
  }

  // 6. MissingDualFuelSourceFormat (§9.5.1)
  {
    auto s = s100::builtin_s164_dual_fuel_display_pick_scenario();
    s.pick_checks[0].entries.erase(s.pick_checks[0].entries.begin()); // remove S-57
    const auto r = s100::evaluate_dual_fuel_display_pick(s);
    check(r.verdict == s100::DfdVerdict::Invalid, "missing S-57 in mixed pick -> Invalid");
    check(has_issue(r, s100::DfdIssueSeverity::Invalid, "MissingDualFuelSourceFormat"),
          "emits MissingDualFuelSourceFormat");
  }

  // 7. MissingSourceProvenance (§9.5.1)
  {
    auto s = s100::builtin_s164_dual_fuel_display_pick_scenario();
    s.pick_checks[0].entries[0].provenance_shown = false;
    const auto r = s100::evaluate_dual_fuel_display_pick(s);
    check(r.verdict == s100::DfdVerdict::Invalid, "missing provenance -> Invalid");
    check(has_issue(r, s100::DfdIssueSeverity::Invalid, "MissingSourceProvenance"),
          "emits MissingSourceProvenance");
  }
}

void test_utf8_ini_roundtrip_and_errors() {
  const std::string ini =
      "\xEF\xBB\xBF"
      "# S-164 §9.4 & §9.5 Dual Fuel Display & Pick INI\n"
      "[scenario]\n"
      "name = INI Dual Fuel Test\n\n"
      "[display]\n"
      "check_id = DFD_INI_22K\n"
      "display_scale_den = 22000\n"
      "center_lat_deg = 60.9963\n"
      "center_lon_deg = -32.4806\n"
      "s101_portrayed = true\n"
      "s57_portrayed = true\n"
      "older_format_notice_shown = true\n"
      "format_boundary_shown = true\n"
      "s100_overlays_on_s101 = true\n"
      "s100_overlays_on_s57 = false\n"
      "active_overlays = S-102,S-104,S-124\n\n"
      "[pick]\n"
      "check_id = DFD_INI_PICK\n"
      "display_scale_den = 45000\n"
      "pick_lat_deg = 60.9277\n"
      "pick_lon_deg = -32.4966\n"
      "unified_display = true\n"
      "expect_both_formats = true\n\n"
      "[pick_entry]\n"
      "format = S57\n"
      "feature_class = DRGARE\n"
      "source_cell = GB5X01NW.000\n"
      "provenance_shown = true\n\n"
      "[pick_entry]\n"
      "format = S101\n"
      "feature_class = DredgedArea\n"
      "source_cell = 101AA00X01NW.000\n"
      "provenance_shown = true\n";

  const auto tmp_path =
      std::filesystem::temp_directory_path() / "s100_test_dual_fuel_display_pick.ini";
  {
    std::ofstream ofs(tmp_path, std::ios::binary);
    ofs << ini;
  }

  s100::DfdScenario loaded;
  std::string err;
  const bool ok = s100::load_dual_fuel_display_pick_file(tmp_path.string(), loaded, err);
  std::filesystem::remove(tmp_path);

  check(ok && err.empty(), "UTF-8 BOM INI load succeeds");
  const auto r = s100::evaluate_dual_fuel_display_pick(loaded);
  check(r.verdict == s100::DfdVerdict::Warning, "loaded INI verdict is Warning");
  check(r.invalid_count == 0 && r.warning_count == 3, "loaded INI has 0 invalid, 3 warnings");

  // Orphan [pick_entry], unknown section, invalid format/bool/float
  s100::DfdScenario bad_out;
  check(!s100::parse_dual_fuel_display_pick_ini("[pick_entry]\nformat=S57\n", bad_out, err) && !err.empty(),
        "orphan [pick_entry] fails with error");
  check(!s100::parse_dual_fuel_display_pick_ini("[unknown]\na=b\n", bad_out, err) && !err.empty(),
        "unknown section fails with error");
  check(!s100::parse_dual_fuel_display_pick_ini("[pick]\ncheck_id=P1\n[pick_entry]\nformat=S999\n", bad_out, err) && !err.empty(),
        "invalid format enum fails with error");
  check(!s100::parse_dual_fuel_display_pick_ini("[display]\ncenter_lat_deg=abc\n", bad_out, err) && !err.empty(),
        "invalid float fails with error");
  check(!s100::load_dual_fuel_display_pick_file(
            (std::filesystem::temp_directory_path() / "s100_nonexistent_dfd_99999.ini").string(),
            bad_out, err),
        "missing file fails cleanly");
}

} // namespace

int main() {
  test_builtin_suite();
  test_clean_valid_s101_only();
  test_all_seven_invalid_rules();
  test_utf8_ini_roundtrip_and_errors();

  if (g_failures > 0) {
    std::cerr << "s164_dual_fuel_display_pick FAILED (" << g_failures << " checks)\n";
    return 1;
  }
  std::cout << "s164_dual_fuel_display_pick PASSED\n";
  return 0;
}
