#include "s100/senc_permit_lifecycle.hpp"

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

bool has_issue_code(const s100::SencPermitLifecycleReport& r,
                    s100::SplIssueSeverity sev,
                    const std::string& code) {
  return std::any_of(r.issues.begin(), r.issues.end(), [&](const s100::SplValidationIssue& iss) {
    return iss.severity == sev && iss.code == code;
  });
}

} // namespace

int main() {
  // 1. Builtin reference suite: zero Invalid, all 3 frozen Warnings present
  {
    const auto sc = s100::builtin_s164_senc_permit_lifecycle_scenario();
    const auto rep = s100::evaluate_senc_permit_lifecycle(sc);
    check(rep.verdict == s100::SplVerdict::Warning, "builtin verdict must be Warning");
    check(rep.invalid_count == 0, "builtin invalid_count must be 0");
    check(rep.warning_count == 6, "builtin warning_count must be 6");
    check(rep.senc_check_count == 2, "builtin senc_check_count == 2");
    check(rep.permit_check_count == 4, "builtin permit_check_count == 4");
    check(rep.sa_cert_check_count == 2, "builtin sa_cert_check_count == 2");
    check(rep.permit_expiring_soon_count == 1, "builtin permit_expiring_soon_count == 1");
    check(rep.rejected_defect_count == 3, "builtin rejected_defect_count == 3");
    check(rep.sa_cert_updated_count == 1, "builtin sa_cert_updated_count == 1");
    check(has_issue_code(rep, s100::SplIssueSeverity::Warning, "PermitExpiringWithin30Days"),
          "builtin must emit PermitExpiringWithin30Days");
    check(has_issue_code(rep, s100::SplIssueSeverity::Warning, "DefectiveOrExpiredArtifactBlocked"),
          "builtin must emit DefectiveOrExpiredArtifactBlocked");
    check(has_issue_code(rep, s100::SplIssueSeverity::Warning, "SaCertificateUpdatedOrSencSkipped"),
          "builtin must emit SaCertificateUpdatedOrSencSkipped");
    const std::string summary = s100::format_senc_permit_lifecycle_summary(rep);
    check(summary.find("SENC & Permit Lifecycle") != std::string::npos, "summary header present");
    check(summary.find("Verdict: Warning") != std::string::npos, "summary verdict present");
    check(std::string(s100::spl_verdict_name(s100::SplVerdict::Valid)) == "Valid", "verdict name Valid");
    check(std::string(s100::spl_verdict_name(s100::SplVerdict::Invalid)) == "Invalid", "verdict name Invalid");
  }

  // 2. Pure Valid scenario (no warnings, no invalids)
  {
    s100::SplScenario sc;
    sc.scenario_name = "Pure Valid";
    s100::SplSencDeliveryCheck c;
    c.check_id = "S-1";
    c.stage_name = "SENC_BaseLoad";
    sc.senc_checks.push_back(c);
    s100::SplPermitLifecycleCheck p;
    p.check_id = "P-1";
    p.cell_name = "101GB00280100";
    p.days_until_expiry = 90;
    sc.permit_checks.push_back(p);
    s100::SplSaCertificateCheck sa;
    sa.check_id = "SA-1";
    sa.cert_label = "IHO_SA_ROOT";
    sc.sa_cert_checks.push_back(sa);
    const auto rep = s100::evaluate_senc_permit_lifecycle(sc);
    check(rep.verdict == s100::SplVerdict::Valid, "pure valid must be Valid");
    check(rep.invalid_count == 0 && rep.warning_count == 0, "pure valid zero issues");
  }

  // 3. InvalidScenarioConfig: empty scenario, empty/duplicate check_id, empty names
  {
    s100::SplScenario empty_sc;
    const auto rep_empty = s100::evaluate_senc_permit_lifecycle(empty_sc);
    check(rep_empty.verdict == s100::SplVerdict::Invalid, "empty scenario Invalid");
    check(has_issue_code(rep_empty, s100::SplIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty scenario emits InvalidScenarioConfig");

    s100::SplScenario bad_sc;
    s100::SplSencDeliveryCheck c1;
    c1.check_id = "DUP";
    c1.stage_name = "   ";
    bad_sc.senc_checks.push_back(c1);
    s100::SplPermitLifecycleCheck p1;
    p1.check_id = "DUP";
    p1.cell_name = "";
    bad_sc.permit_checks.push_back(p1);
    s100::SplSaCertificateCheck sa1;
    sa1.check_id = "";
    sa1.cert_label = "";
    bad_sc.sa_cert_checks.push_back(sa1);
    const auto rep = s100::evaluate_senc_permit_lifecycle(bad_sc);
    check(rep.verdict == s100::SplVerdict::Invalid, "bad config Invalid");
    check(has_issue_code(rep, s100::SplIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "bad config emits InvalidScenarioConfig");
    check(rep.invalid_count >= 5, "catches dup id, empty id, and empty names");
  }

  // 4. SencDeliveryEquivalenceViolation
  {
    s100::SplScenario sc;
    s100::SplSencDeliveryCheck c;
    c.check_id = "S-BAD";
    c.stage_name = "SENC_Mismatch";
    c.senc_delivery_enabled = true;
    c.result_matches_enc_update = false;
    c.update_mechanism_at_least_enc = true;
    sc.senc_checks.push_back(c);
    const auto rep = s100::evaluate_senc_permit_lifecycle(sc);
    check(rep.verdict == s100::SplVerdict::Invalid, "SENC mismatch Invalid");
    check(has_issue_code(rep, s100::SplIssueSeverity::Invalid, "SencDeliveryEquivalenceViolation"),
          "emits SencDeliveryEquivalenceViolation");
  }

  // 5. PermitDefectNotBlocked (defective permit allowed, or valid permit blocked)
  {
    s100::SplScenario sc;
    s100::SplPermitLifecycleCheck p1;
    p1.check_id = "P-DEFECT-ALLOWED";
    p1.cell_name = "101GB00280100";
    p1.crc_valid = false;
    p1.load_allowed = true;
    p1.error_code_reported = false;
    sc.permit_checks.push_back(p1);

    s100::SplPermitLifecycleCheck p2;
    p2.check_id = "P-VALID-BLOCKED";
    p2.cell_name = "101GB00280200";
    p2.days_until_expiry = 60;
    p2.load_allowed = false;
    sc.permit_checks.push_back(p2);

    const auto rep = s100::evaluate_senc_permit_lifecycle(sc);
    check(rep.verdict == s100::SplVerdict::Invalid, "permit defect violation Invalid");
    check(rep.invalid_count == 2, "both permit defect violations caught");
    check(has_issue_code(rep, s100::SplIssueSeverity::Invalid, "PermitDefectNotBlocked"),
          "emits PermitDefectNotBlocked");
  }

  // 6. PermitExpiryPolicyViolation (expired new install allowed, 30-day expiring without warning)
  {
    s100::SplScenario sc;
    s100::SplPermitLifecycleCheck p1;
    p1.check_id = "P-EXPD-ALLOWED";
    p1.cell_name = "101GB00280300";
    p1.days_until_expiry = -10;
    p1.is_new_install = true;
    p1.load_allowed = true;
    p1.expiry_warning_shown = true;
    sc.permit_checks.push_back(p1);

    s100::SplPermitLifecycleCheck p2;
    p2.check_id = "P-30D-NOWARN";
    p2.cell_name = "101GB00280400";
    p2.days_until_expiry = 20;
    p2.load_allowed = true;
    p2.expiry_warning_shown = false;
    sc.permit_checks.push_back(p2);

    const auto rep = s100::evaluate_senc_permit_lifecycle(sc);
    check(rep.verdict == s100::SplVerdict::Invalid, "expiry violation Invalid");
    check(rep.invalid_count == 2, "both expiry violations caught");
    check(has_issue_code(rep, s100::SplIssueSeverity::Invalid, "PermitExpiryPolicyViolation"),
          "emits PermitExpiryPolicyViolation");
  }

  // 7. SaCertificateComplianceViolation
  {
    s100::SplScenario sc;
    s100::SplSaCertificateCheck sa1;
    sa1.check_id = "SA-BAD-ALLOW";
    sa1.cert_label = "SA_Malformed";
    sa1.format_valid = false;
    sa1.verification_allowed = true;
    sa1.clear_error_reported = false;
    sc.sa_cert_checks.push_back(sa1);

    s100::SplSaCertificateCheck sa2;
    sa2.check_id = "SA-UPD-INACTIVE";
    sa2.cert_label = "IHO_SA_2026";
    sa2.is_certificate_update = true;
    sa2.verification_allowed = true;
    sa2.updated_cert_active = false;
    sc.sa_cert_checks.push_back(sa2);

    const auto rep = s100::evaluate_senc_permit_lifecycle(sc);
    check(rep.verdict == s100::SplVerdict::Invalid, "SA cert violation Invalid");
    check(rep.invalid_count == 2, "both SA cert violations caught");
    check(has_issue_code(rep, s100::SplIssueSeverity::Invalid, "SaCertificateComplianceViolation"),
          "emits SaCertificateComplianceViolation");
  }

  // 8. UTF-8 INI parsing (with BOM) & temp file load via temp_directory_path()
  {
    const std::string ini_text =
        "\xEF\xBB\xBF"
        "# S-164 §2.5-§2.7 INI test\n"
        "[scenario]\n"
        "name = Custom SENC Permit Lifecycle\n"
        "\n"
        "[senc]\n"
        "check_id = INI-S1\n"
        "stage_name = SENC_Disabled\n"
        "senc_delivery_enabled = false\n"
        "\n"
        "[permit]\n"
        "check_id = INI-P1\n"
        "cell_name = 101GB00280200\n"
        "days_until_expiry = 10\n"
        "load_allowed = true\n"
        "expiry_warning_shown = true\n"
        "\n"
        "[sa_cert]\n"
        "check_id = INI-SA1\n"
        "cert_label = IHO_SA_2026\n"
        "is_certificate_update = true\n"
        "verification_allowed = true\n"
        "updated_cert_active = true\n";

    const auto tmp_path = std::filesystem::temp_directory_path() / "s164_senc_permit_lifecycle_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini_text;
    }

    s100::SplScenario loaded;
    std::string err;
    const bool ok = s100::load_senc_permit_lifecycle_file(tmp_path.string(), loaded, err);
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    check(ok, "INI file load should succeed");
    check(loaded.scenario_name == "Custom SENC Permit Lifecycle", "INI scenario name parsed");
    check(loaded.senc_checks.size() == 1 && loaded.permit_checks.size() == 1 && loaded.sa_cert_checks.size() == 1,
          "INI parsed 1 senc, 1 permit, 1 sa_cert");

    const auto rep = s100::evaluate_senc_permit_lifecycle(loaded);
    check(rep.verdict == s100::SplVerdict::Warning, "INI report verdict Warning");
    check(rep.permit_expiring_soon_count == 1, "INI permit_expiring_soon_count == 1");
    check(rep.sa_cert_updated_count == 1, "INI sa_cert_updated_count == 1");

    s100::SplScenario bad;
    check(!s100::parse_senc_permit_lifecycle_ini("[bogus]\na=b\n", bad, err), "unknown section must fail");
    check(!s100::parse_senc_permit_lifecycle_ini("[permit]\ncrc_valid=nope\n", bad, err), "invalid bool must fail");
    check(!s100::parse_senc_permit_lifecycle_ini("[permit]\ndays_until_expiry=xyz\n", bad, err), "invalid int must fail");
    check(!s100::load_senc_permit_lifecycle_file(
              (std::filesystem::temp_directory_path() / "nonexistent_spl_99999.ini").string(), bad, err),
          "nonexistent file must fail");
  }

  if (g_failures > 0) {
    std::cerr << "s164_senc_permit_lifecycle FAILED (" << g_failures << " failures)\n";
    return 1;
  }
  std::cout << "s164_senc_permit_lifecycle PASSED\n";
  return 0;
}
