#include "s100/catalogue_loading_audit.hpp"

#include <algorithm>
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

bool has_issue_code(const s100::CatalogueLoadingAuditReport& r,
                    s100::ClaIssueSeverity sev,
                    const std::string& code) {
  return std::any_of(r.issues.begin(), r.issues.end(), [&](const s100::ClaValidationIssue& iss) {
    return iss.severity == sev && iss.code == code;
  });
}

} // namespace

int main() {
  // 1. Builtin reference suite: zero Invalid, all 3 frozen Warnings present
  {
    const auto sc = s100::builtin_s164_catalogue_loading_scenario();
    const auto rep = s100::evaluate_catalogue_loading_audit(sc);
    check(rep.verdict == s100::ClaVerdict::Warning, "builtin verdict must be Warning");
    check(rep.invalid_count == 0, "builtin invalid_count == 0");
    check(rep.warning_count == 8, "builtin warning_count == 8 (3 rejected + 1 upgraded + 4 new)");
    check(rep.initial_check_count == 2, "builtin initial_check_count == 2");
    check(rep.rejected_check_count == 3, "builtin rejected_check_count == 3");
    check(rep.update_coexistence_check_count == 5, "builtin update_coexistence_check_count == 5");
    check(rep.rejected_preserved_count == 3, "builtin rejected_preserved_count == 3");
    check(rep.upgraded_catalogue_count == 1, "builtin upgraded_catalogue_count == 1");
    check(rep.new_product_coexisting_count == 4, "builtin new_product_coexisting_count == 4");
    check(has_issue_code(rep, s100::ClaIssueSeverity::Warning, "InvalidOrOutOfSeqCatalogueRejected"),
          "builtin emits InvalidOrOutOfSeqCatalogueRejected");
    check(has_issue_code(rep, s100::ClaIssueSeverity::Warning, "CatalogueUpgradedAndDataLoaded"),
          "builtin emits CatalogueUpgradedAndDataLoaded");
    check(has_issue_code(rep, s100::ClaIssueSeverity::Warning, "NewProductCatalogueCoexisting"),
          "builtin emits NewProductCatalogueCoexisting");
    const std::string summary = s100::format_catalogue_loading_audit_summary(rep);
    check(summary.find("Catalogue Loading Audit") != std::string::npos, "summary header present");
    check(summary.find("Verdict: Warning") != std::string::npos, "summary verdict present");
    check(std::string(s100::cla_verdict_name(s100::ClaVerdict::Valid)) == "Valid", "verdict Valid");
    check(std::string(s100::cla_catalogue_kind_name(s100::ClaCatalogueKind::FeatureCatalogue)) == "FeatureCatalogue",
          "kind FC");
    check(std::string(s100::cla_catalogue_kind_name(s100::ClaCatalogueKind::PortrayalCatalogue)) == "PortrayalCatalogue",
          "kind PC");
    check(std::string(s100::cla_reject_reason_name(s100::ClaRejectReason::InvalidFc)) == "InvalidFc", "reason FC");
    check(std::string(s100::cla_reject_reason_name(s100::ClaRejectReason::InvalidPc)) == "InvalidPc", "reason PC");
    check(std::string(s100::cla_reject_reason_name(s100::ClaRejectReason::OutOfSequence)) == "OutOfSequence", "reason Seq");
  }

  // 2. Pure Valid scenario (only valid initial baseline checks)
  {
    s100::ClaScenario sc;
    sc.scenario_name = "Pure Valid Initial";
    s100::ClaInitialCatalogueCheck c;
    c.check_id = "I-1";
    c.product_id = "S-101";
    c.expected_version = "1.1.0";
    c.observed_version = "1.1.0";
    c.expected_issue_date = "2023-03-01";
    c.observed_issue_date = "2023-03-01";
    sc.initial_checks.push_back(c);
    const auto rep = s100::evaluate_catalogue_loading_audit(sc);
    check(rep.verdict == s100::ClaVerdict::Valid, "pure valid must be Valid");
    check(rep.invalid_count == 0 && rep.warning_count == 0, "pure valid zero issues");
  }

  // 3. InvalidScenarioConfig
  {
    s100::ClaScenario empty_sc;
    const auto rep_empty = s100::evaluate_catalogue_loading_audit(empty_sc);
    check(rep_empty.verdict == s100::ClaVerdict::Invalid, "empty scenario Invalid");
    check(has_issue_code(rep_empty, s100::ClaIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty scenario emits InvalidScenarioConfig");

    s100::ClaScenario bad_sc;
    s100::ClaInitialCatalogueCheck c1;
    c1.check_id = "DUP";
    c1.product_id = " ";
    c1.expected_version = "1.1.0";
    c1.observed_version = "1.1.0";
    c1.expected_issue_date = "2023-02-30";
    c1.observed_issue_date = "bad-date";
    bad_sc.initial_checks.push_back(c1);
    s100::ClaRejectedLoadCheck r1;
    r1.check_id = "DUP";
    r1.product_id = "";
    bad_sc.rejected_checks.push_back(r1);
    const auto rep = s100::evaluate_catalogue_loading_audit(bad_sc);
    check(rep.verdict == s100::ClaVerdict::Invalid, "bad config Invalid");
    check(has_issue_code(rep, s100::ClaIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "bad config emits InvalidScenarioConfig");
    check(rep.invalid_count >= 5, "catches dup id, empty product_id, and bad ISO dates");
  }

  // 4. InitialCatalogueBaselineViolation
  {
    s100::ClaScenario sc;
    s100::ClaInitialCatalogueCheck c;
    c.check_id = "INIT-BAD";
    c.product_id = "S-101";
    c.expected_version = "1.1.0";
    c.observed_version = "1.0.0";
    c.expected_issue_date = "2023-03-01";
    c.observed_issue_date = "2023-03-01";
    c.reported_at_startup = false;
    sc.initial_checks.push_back(c);
    const auto rep = s100::evaluate_catalogue_loading_audit(sc);
    check(rep.verdict == s100::ClaVerdict::Invalid, "initial baseline mismatch Invalid");
    check(has_issue_code(rep, s100::ClaIssueSeverity::Invalid, "InitialCatalogueBaselineViolation"),
          "emits InitialCatalogueBaselineViolation");
  }

  // 5. InvalidOrOutOfSeqNotRejected
  {
    s100::ClaScenario sc;
    s100::ClaRejectedLoadCheck r;
    r.check_id = "REJ-BAD";
    r.product_id = "S-101";
    r.reason = s100::ClaRejectReason::OutOfSequence;
    r.install_rejected = false;
    r.user_error_reported = false;
    r.existing_catalogue_preserved = false;
    sc.rejected_checks.push_back(r);
    const auto rep = s100::evaluate_catalogue_loading_audit(sc);
    check(rep.verdict == s100::ClaVerdict::Invalid, "unrejected invalid catalogue Invalid");
    check(has_issue_code(rep, s100::ClaIssueSeverity::Invalid, "InvalidOrOutOfSeqNotRejected"),
          "emits InvalidOrOutOfSeqNotRejected");
  }

  // 6. CatalogueUpgradeViolation
  {
    s100::ClaScenario sc;
    s100::ClaUpdateCoexistenceCheck u;
    u.check_id = "UPD-BAD";
    u.product_id = "S-101";
    u.is_new_product = false;
    u.expected_active_version = "2.0.0";
    u.observed_active_version = "1.1.0";
    u.expected_effective_date = "2024-12-01";
    u.observed_effective_date = "2024-12-01";
    u.companion_dataset_loaded = false;
    sc.update_coexistence_checks.push_back(u);
    const auto rep = s100::evaluate_catalogue_loading_audit(sc);
    check(rep.verdict == s100::ClaVerdict::Invalid, "upgrade violation Invalid");
    check(has_issue_code(rep, s100::ClaIssueSeverity::Invalid, "CatalogueUpgradeViolation"),
          "emits CatalogueUpgradeViolation");
  }

  // 7. NewProductCoexistenceViolation
  {
    s100::ClaScenario sc;
    s100::ClaUpdateCoexistenceCheck u;
    u.check_id = "NEW-BAD";
    u.product_id = "S-102";
    u.is_new_product = true;
    u.expected_active_version = "2.2.0";
    u.observed_active_version = "2.2.0";
    u.expected_effective_date = "2025-01-15";
    u.observed_effective_date = "2025-01-15";
    u.existing_s101_unaffected = false;
    sc.update_coexistence_checks.push_back(u);
    const auto rep = s100::evaluate_catalogue_loading_audit(sc);
    check(rep.verdict == s100::ClaVerdict::Invalid, "new product coexistence violation Invalid");
    check(has_issue_code(rep, s100::ClaIssueSeverity::Invalid, "NewProductCoexistenceViolation"),
          "emits NewProductCoexistenceViolation");
  }

  // 8. UTF-8 INI parsing (with BOM) & temp file load via temp_directory_path()
  {
    const std::string ini_text =
        "\xEF\xBB\xBF"
        "# S-164 §2.1 INI test\n"
        "[scenario]\n"
        "name = Custom Catalogue Loading Test\n"
        "\n"
        "[initial]\n"
        "check_id = INI-I1\n"
        "product_id = S-101\n"
        "kind = FeatureCatalogue\n"
        "expected_version = 1.1.0\n"
        "observed_version = 1.1.0\n"
        "expected_issue_date = 2023-03-01\n"
        "observed_issue_date = 2023-03-01\n"
        "reported_at_startup = true\n"
        "\n"
        "[rejected]\n"
        "check_id = INI-R1\n"
        "product_id = S-101\n"
        "kind = PortrayalCatalogue\n"
        "reason = InvalidPc\n"
        "install_rejected = true\n"
        "user_error_reported = true\n"
        "existing_catalogue_preserved = true\n"
        "\n"
        "[update_coexistence]\n"
        "check_id = INI-U1\n"
        "product_id = S-111\n"
        "kind = FeatureCatalogue\n"
        "is_new_product = true\n"
        "expected_active_version = 2.0.0\n"
        "observed_active_version = 2.0.0\n"
        "expected_effective_date = 2025-01-15\n"
        "observed_effective_date = 2025-01-15\n"
        "companion_dataset_loaded = true\n"
        "existing_s101_unaffected = true\n";

    const auto tmp_path = std::filesystem::temp_directory_path() / "s164_catalogue_loading_audit_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini_text;
    }

    s100::ClaScenario loaded;
    std::string err;
    const bool ok = s100::load_catalogue_loading_audit_file(tmp_path.string(), loaded, err);
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    check(ok, "INI file load should succeed");
    check(loaded.scenario_name == "Custom Catalogue Loading Test", "INI scenario name parsed");
    check(loaded.initial_checks.size() == 1 && loaded.rejected_checks.size() == 1 &&
              loaded.update_coexistence_checks.size() == 1,
          "INI parsed 1 initial, 1 rejected, 1 update_coexistence");

    const auto rep = s100::evaluate_catalogue_loading_audit(loaded);
    check(rep.verdict == s100::ClaVerdict::Warning, "INI report verdict Warning");
    check(rep.rejected_preserved_count == 1, "INI rejected_preserved_count == 1");
    check(rep.new_product_coexisting_count == 1, "INI new_product_coexisting_count == 1");

    s100::ClaScenario bad;
    check(!s100::parse_catalogue_loading_audit_ini("[bogus]\na=b\n", bad, err), "unknown section fails");
    check(!s100::parse_catalogue_loading_audit_ini("[initial]\nkind=BadKind\n", bad, err), "invalid kind fails");
    check(!s100::parse_catalogue_loading_audit_ini("[rejected]\nreason=BadReason\n", bad, err), "invalid reason fails");
    check(!s100::parse_catalogue_loading_audit_ini("[initial]\nexpected_issue_date=2023/03/01\n", bad, err),
          "invalid ISO date fails");
    check(!s100::parse_catalogue_loading_audit_ini("[rejected]\ninstall_rejected=maybe\n", bad, err),
          "invalid bool fails");
    check(!s100::load_catalogue_loading_audit_file(
              (std::filesystem::temp_directory_path() / "nonexistent_cla_99999.ini").string(), bad, err),
          "nonexistent file fails");
  }

  if (g_failures > 0) {
    std::cerr << "s164_catalogue_loading_audit FAILED (" << g_failures << " failures)\n";
    return 1;
  }
  std::cout << "s164_catalogue_loading_audit PASSED\n";
  return 0;
}
