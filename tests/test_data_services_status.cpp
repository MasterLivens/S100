#include "s100/data_services_status.hpp"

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

bool has_issue(const s100::DataServicesStatusReport& rep,
               s100::DssIssueSeverity sev, const std::string& code) {
  for (const auto& iss : rep.issues) {
    if (iss.severity == sev && iss.code == code) {
      return true;
    }
  }
  return false;
}

void test_builtin_reference_suite() {
  const auto sc = s100::builtin_s164_data_services_status_scenario();
  const auto rep = s100::evaluate_data_services_status(sc);
  check(rep.verdict == s100::DssVerdict::Warning, "builtin verdict Warning");
  check(rep.invalid_count == 0, "builtin invalid_count == 0");
  check(rep.warning_count == 3, "builtin warning_count == 3");
  check(rep.cancellation_check_count == 3, "builtin cancellation_check_count == 3");
  check(rep.reissue_support_check_count == 2, "builtin reissue_support_check_count == 2");
  check(rep.status_report_check_count == 3, "builtin status_report_check_count == 3");
  check(rep.cancelled_with_warning_count == 1, "builtin cancelled_with_warning_count == 1");
  check(rep.unknown_revision_count == 1, "builtin unknown_revision_count == 1");
  check(rep.multiple_revision_count == 1, "builtin multiple_revision_count == 1");
  check(has_issue(rep, s100::DssIssueSeverity::Warning, "CancelledCellDisplayedWithWarning"),
        "builtin includes CancelledCellDisplayedWithWarning");
  check(has_issue(rep, s100::DssIssueSeverity::Warning, "MissingRevisionMarkedUnknown"),
        "builtin includes MissingRevisionMarkedUnknown");
  check(has_issue(rep, s100::DssIssueSeverity::Warning, "MultipleRevisionIndependentBaseline"),
        "builtin includes MultipleRevisionIndependentBaseline");

  const std::string summary = s100::format_data_services_status_summary(rep);
  check(summary.find("Verdict: Warning") != std::string::npos, "summary includes Verdict: Warning");
  check(summary.find("MissingRevisionMarkedUnknown") != std::string::npos,
        "summary includes MissingRevisionMarkedUnknown");
}

void test_clean_valid_scenario() {
  s100::DssScenario sc;
  sc.scenario_name = "All Valid";
  sc.cancellation_checks.push_back(
      {"C1", "101GB00280200", s100::DssCancelMode::CancelOnly, true, false, false, {}, {}});
  sc.reissue_support_checks.push_back(
      {"R1", "101GB0050162D", true, true, true, true, true, true});
  sc.status_report_checks.push_back(
      {"S1", "101GB00303040", s100::DssProductType::EncS101, s100::DssProductType::EncS101,
       true, true, true, true, false, s100::DssRevisionStatus::UpToDate, s100::DssRevisionStatus::UpToDate});

  const auto rep = s100::evaluate_data_services_status(sc);
  check(rep.verdict == s100::DssVerdict::Valid, "clean scenario verdict Valid");
  check(rep.invalid_count == 0 && rep.warning_count == 0, "clean scenario zero issues");
}

void test_invalid_scenario_config() {
  {
    s100::DssScenario empty;
    const auto rep = s100::evaluate_data_services_status(empty);
    check(rep.verdict == s100::DssVerdict::Invalid, "empty scenario Invalid");
    check(has_issue(rep, s100::DssIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty scenario emits InvalidScenarioConfig");
  }
  {
    s100::DssScenario sc;
    sc.cancellation_checks.push_back(
        {"DUP", "", s100::DssCancelMode::CancelOnly, true, false, false, {}, {}});
    sc.reissue_support_checks.push_back(
        {"DUP", "", false, true, true, false, true, true});
    sc.status_report_checks.push_back(
        {"", "", s100::DssProductType::EncS101, s100::DssProductType::EncS101,
         false, true, true, true, false, s100::DssRevisionStatus::UpToDate, s100::DssRevisionStatus::UpToDate});
    const auto rep = s100::evaluate_data_services_status(sc);
    check(rep.verdict == s100::DssVerdict::Invalid, "malformed config Invalid");
    check(rep.invalid_count >= 5, "malformed config records multiple InvalidScenarioConfig issues");
  }
}

void test_all_five_invalid_rules() {
  s100::DssScenario sc;
  // 2. CancelledCellComplianceViolation (unreported + displayed without S-63 warning)
  sc.cancellation_checks.push_back(
      {"C-UNREP", "101GB00280200", s100::DssCancelMode::CancelOnly, false, true, false, {}, {}});
  // 3. CancelReplaceReportIncomplete
  sc.cancellation_checks.push_back(
      {"C-INCOMP", "101GB00380620", s100::DssCancelMode::FilelessCancelReplace, true, false, false,
       {"101GB00383710", "101GB00383720"}, {"101GB00383710"}});
  // 4. ReissueOrSupplementaryFailure
  sc.reissue_support_checks.push_back(
      {"R-FAIL", "101GB00303040", true, true, false, true, true, false});
  // 5. StatusReportFilterOrRevisionViolation (filter leak, missing rev not Unknown, status mismatch)
  sc.status_report_checks.push_back(
      {"S-FILT", "ENP-01", s100::DssProductType::Enp, s100::DssProductType::EncS101,
       false, true, true, true, false, s100::DssRevisionStatus::UpToDate, s100::DssRevisionStatus::UpToDate});
  sc.status_report_checks.push_back(
      {"S-NOUNK", "101GB00401100", s100::DssProductType::EncS101, s100::DssProductType::EncS101,
       false, true, true, false, false, s100::DssRevisionStatus::Unknown, s100::DssRevisionStatus::UpToDate});
  sc.status_report_checks.push_back(
      {"S-MISM", "101GB00401101", s100::DssProductType::EncS101, s100::DssProductType::EncS101,
       false, true, true, true, true, s100::DssRevisionStatus::OutOfDate, s100::DssRevisionStatus::UpToDate});

  const auto rep = s100::evaluate_data_services_status(sc);
  check(rep.verdict == s100::DssVerdict::Invalid, "all violations verdict Invalid");
  check(has_issue(rep, s100::DssIssueSeverity::Invalid, "CancelledCellComplianceViolation"),
        "CancelledCellComplianceViolation emitted");
  check(has_issue(rep, s100::DssIssueSeverity::Invalid, "CancelReplaceReportIncomplete"),
        "CancelReplaceReportIncomplete emitted");
  check(has_issue(rep, s100::DssIssueSeverity::Invalid, "ReissueOrSupplementaryFailure"),
        "ReissueOrSupplementaryFailure emitted");
  check(has_issue(rep, s100::DssIssueSeverity::Invalid, "StatusReportFilterOrRevisionViolation"),
        "StatusReportFilterOrRevisionViolation emitted");
}

void test_ini_parse_and_file_io() {
  const std::string ini =
      "\xEF\xBB\xBF"
      "# S-164 §2.9-§2.10 INI test\n"
      "[scenario]\n"
      "name = DSS INI Roundtrip\n"
      "\n"
      "[cancellation]\n"
      "check_id = C-FLS\n"
      "cell_name = 101GB00380620\n"
      "mode = FilelessCancelReplace\n"
      "cancellation_reported = true\n"
      "displayed_in_ecdis = false\n"
      "s63_warning_shown = false\n"
      "expected_replacements = 101GB00383710, 101GB00383720\n"
      "reported_replacements = 101GB00383720 , 101GB00383710\n"
      "\n"
      "[cancellation]\n"
      "check_id = C-WRN\n"
      "cell_name = 101GB00280200\n"
      "mode = CancelOnly\n"
      "cancellation_reported = true\n"
      "displayed_in_ecdis = true\n"
      "s63_warning_shown = true\n"
      "\n"
      "[reissue_support]\n"
      "check_id = R-1\n"
      "cell_name = 101GB00303040\n"
      "has_prior_history = true\n"
      "reissue_installed = true\n"
      "subsequent_update_applied = true\n"
      "has_supplementary_update = true\n"
      "supplementary_replaced = true\n"
      "references_intact = true\n"
      "\n"
      "[status_report]\n"
      "check_id = S-UNK\n"
      "cell_name = 101GB00401100\n"
      "product_type = EncS101\n"
      "filter_product = EncS101\n"
      "route_filter_active = false\n"
      "intersects_route = true\n"
      "included_in_report = true\n"
      "revision_info_present = false\n"
      "multiple_revision_sources = false\n"
      "expected_status = Unknown\n"
      "observed_status = Unknown\n"
      "\n"
      "[status_report]\n"
      "check_id = S-MUL\n"
      "cell_name = ENP-01\n"
      "product_type = Enp\n"
      "filter_product = Enp\n"
      "route_filter_active = false\n"
      "intersects_route = false\n"
      "included_in_report = true\n"
      "revision_info_present = true\n"
      "multiple_revision_sources = true\n"
      "expected_status = OutOfDate\n"
      "observed_status = OutOfDate\n";

  const auto tmp_path = std::filesystem::temp_directory_path() / "s164_dss_test_valid.ini";
  {
    std::ofstream ofs(tmp_path, std::ios::binary);
    ofs << ini;
  }

  s100::DssScenario sc;
  std::string err;
  check(s100::load_data_services_status_file(tmp_path.string(), sc, err),
        "load valid INI with UTF-8 BOM succeeds");
  std::filesystem::remove(tmp_path);

  check(sc.scenario_name == "DSS INI Roundtrip", "scenario_name parsed");
  const auto rep = s100::evaluate_data_services_status(sc);
  check(rep.verdict == s100::DssVerdict::Warning, "INI scenario verdict Warning");
  check(rep.invalid_count == 0 && rep.warning_count == 3, "INI scenario 0 invalid, 3 warnings");

  s100::DssScenario bad;
  check(!s100::parse_data_services_status_ini("[unknown]\na=1\n", bad, err),
        "unknown section rejected");
  check(!err.empty(), "error populated on unknown section");
  check(!s100::parse_data_services_status_ini("[cancellation]\nmode=Bogus\n", bad, err),
        "invalid mode enum rejected");
  check(!s100::load_data_services_status_file(
            (std::filesystem::temp_directory_path() / "s164_dss_nonexistent_xyz.ini").string(),
            bad, err),
        "nonexistent file fails cleanly");
}

}  // namespace

int main() {
  test_builtin_reference_suite();
  test_clean_valid_scenario();
  test_invalid_scenario_config();
  test_all_five_invalid_rules();
  test_ini_parse_and_file_io();

  if (g_failures > 0) {
    std::cerr << "s164_data_services_status FAILED with " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "s164_data_services_status PASSED\n";
  return 0;
}
