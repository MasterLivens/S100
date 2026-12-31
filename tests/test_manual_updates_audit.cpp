#include "s100/manual_updates_audit.hpp"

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

bool has_issue_code(const s100::ManualUpdatesAuditReport& r,
                    s100::MuaIssueSeverity sev,
                    const std::string& code) {
  return std::any_of(r.issues.begin(), r.issues.end(), [&](const s100::MuaValidationIssue& iss) {
    return iss.severity == sev && iss.code == code;
  });
}

s100::MuaEntryCheck make_valid_entry(const std::string& id) {
  s100::MuaEntryCheck e;
  e.check_id = id;
  e.action_code = "a";
  e.feature_label = "Wreck";
  e.operation = s100::MuaOperation::Insert;
  e.distinguishable_from_official = true;
  e.reviewable_on_demand = true;
  e.textual_description = "Manual wreck insertion from NM";
  e.has_effective_window = false;
  e.observed_visible = true;
  return e;
}

} // namespace

int main() {
  // 1. Builtin reference suite: zero Invalid, all 3 frozen Warnings present
  {
    const auto sc = s100::builtin_s164_manual_updates_scenario();
    const auto rep = s100::evaluate_manual_updates_audit(sc);
    check(rep.verdict == s100::MuaVerdict::Warning, "builtin verdict must be Warning");
    check(rep.invalid_count == 0, "builtin invalid_count must be 0");
    check(rep.warning_count == 4, "builtin warning_count must be 4 (2 date-hidden + 1 retained + 1 archived)");
    check(rep.entry_check_count == 8, "builtin entry_check_count must be 8");
    check(rep.retention_check_count == 2, "builtin retention_check_count must be 2");
    check(rep.date_gated_hidden_count == 2, "builtin date_gated_hidden_count must be 2");
    check(rep.retained_removed_count == 1, "builtin retained_removed_count must be 1");
    check(rep.archived_post_retention_count == 1, "builtin archived_post_retention_count must be 1");
    check(has_issue_code(rep, s100::MuaIssueSeverity::Warning, "DateWindowManualUpdateHidden"),
          "builtin must emit DateWindowManualUpdateHidden");
    check(has_issue_code(rep, s100::MuaIssueSeverity::Warning, "RemovedUpdateRetainedWithin90Days"),
          "builtin must emit RemovedUpdateRetainedWithin90Days");
    check(has_issue_code(rep, s100::MuaIssueSeverity::Warning, "RemovedUpdateArchivedAfter90Days"),
          "builtin must emit RemovedUpdateArchivedAfter90Days");
    const std::string summary = s100::format_manual_updates_audit_summary(rep);
    check(summary.find("Manual Updates Audit") != std::string::npos, "summary header present");
    check(summary.find("Verdict: Warning") != std::string::npos, "summary verdict present");
    check(std::string(s100::mua_verdict_name(s100::MuaVerdict::Valid)) == "Valid", "verdict name Valid");
    check(std::string(s100::mua_verdict_name(s100::MuaVerdict::Invalid)) == "Invalid", "verdict name Invalid");
    check(std::string(s100::mua_operation_name(s100::MuaOperation::Insert)) == "Insert", "op Insert");
    check(std::string(s100::mua_operation_name(s100::MuaOperation::Modify)) == "Modify", "op Modify");
    check(std::string(s100::mua_operation_name(s100::MuaOperation::Move)) == "Move", "op Move");
    check(std::string(s100::mua_operation_name(s100::MuaOperation::Delete)) == "Delete", "op Delete");
  }

  // 2. Pure Valid scenario (no warnings, no invalids)
  {
    s100::MuaScenario sc;
    sc.scenario_name = "Pure Valid";
    sc.entry_checks.push_back(make_valid_entry("OK-1"));
    const auto rep = s100::evaluate_manual_updates_audit(sc);
    check(rep.verdict == s100::MuaVerdict::Valid, "pure valid verdict must be Valid");
    check(rep.invalid_count == 0 && rep.warning_count == 0, "pure valid zero issues");
  }

  // 3. InvalidScenarioConfig: empty scenario, duplicate check_id, empty feature_label, negative days, bad date, start > end
  {
    s100::MuaScenario empty_sc;
    const auto rep_empty = s100::evaluate_manual_updates_audit(empty_sc);
    check(rep_empty.verdict == s100::MuaVerdict::Invalid, "empty scenario must be Invalid");
    check(has_issue_code(rep_empty, s100::MuaIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty scenario emits InvalidScenarioConfig");

    s100::MuaScenario dup_sc;
    dup_sc.entry_checks.push_back(make_valid_entry("DUP-1"));
    auto e2 = make_valid_entry("DUP-1");
    e2.feature_label = "   ";
    e2.has_effective_window = true;
    e2.effective_start_iso = "2022-03-01";
    e2.effective_end_iso = "2022-02-01";
    e2.viewing_date_iso = "2022-02-30";
    dup_sc.entry_checks.push_back(e2);
    s100::MuaRetentionCheck rneg;
    rneg.check_id = "RET-NEG";
    rneg.feature_label = "Wreck";
    rneg.days_since_removal = -5;
    dup_sc.retention_checks.push_back(rneg);

    const auto rep = s100::evaluate_manual_updates_audit(dup_sc);
    check(rep.verdict == s100::MuaVerdict::Invalid, "bad config must be Invalid");
    check(has_issue_code(rep, s100::MuaIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "bad config emits InvalidScenarioConfig");
    check(rep.invalid_count >= 4, "bad config catches dup id, empty label, bad date, negative days");
  }

  // 4. OfficialDistinguishabilityViolation
  {
    s100::MuaScenario sc;
    auto e = make_valid_entry("DIST-1");
    e.distinguishable_from_official = false;
    sc.entry_checks.push_back(e);
    const auto rep = s100::evaluate_manual_updates_audit(sc);
    check(rep.verdict == s100::MuaVerdict::Invalid, "indistinguishable must be Invalid");
    check(has_issue_code(rep, s100::MuaIssueSeverity::Invalid, "OfficialDistinguishabilityViolation"),
          "emits OfficialDistinguishabilityViolation");
  }

  // 5. TextDescriptionOrReviewViolation
  {
    s100::MuaScenario sc;
    auto e1 = make_valid_entry("TXT-1");
    e1.textual_description = "   ";
    sc.entry_checks.push_back(e1);
    auto e2 = make_valid_entry("REV-1");
    e2.reviewable_on_demand = false;
    sc.entry_checks.push_back(e2);
    const auto rep = s100::evaluate_manual_updates_audit(sc);
    check(rep.verdict == s100::MuaVerdict::Invalid, "missing text/review must be Invalid");
    check(rep.invalid_count == 2, "both empty text and non-reviewable caught");
    check(has_issue_code(rep, s100::MuaIssueSeverity::Invalid, "TextDescriptionOrReviewViolation"),
          "emits TextDescriptionOrReviewViolation");
  }

  // 6. EffectiveDateVisibilityViolation
  {
    s100::MuaScenario sc;
    // Visible before start date
    auto e1 = make_valid_entry("DATE-1");
    e1.has_effective_window = true;
    e1.effective_start_iso = "2022-02-20";
    e1.viewing_date_iso = "2022-02-19";
    e1.observed_visible = true;
    sc.entry_checks.push_back(e1);

    // Hidden inside active window
    auto e2 = make_valid_entry("DATE-2");
    e2.has_effective_window = true;
    e2.effective_start_iso = "2022-02-20";
    e2.viewing_date_iso = "2022-02-20";
    e2.observed_visible = false;
    sc.entry_checks.push_back(e2);

    // Missing viewing date
    auto e3 = make_valid_entry("DATE-3");
    e3.has_effective_window = true;
    e3.effective_start_iso = "2022-02-20";
    e3.viewing_date_iso = "";
    sc.entry_checks.push_back(e3);

    const auto rep = s100::evaluate_manual_updates_audit(sc);
    check(rep.verdict == s100::MuaVerdict::Invalid, "date mismatch must be Invalid");
    check(rep.invalid_count == 3, "all 3 date visibility violations caught");
    check(has_issue_code(rep, s100::MuaIssueSeverity::Invalid, "EffectiveDateVisibilityViolation"),
          "emits EffectiveDateVisibilityViolation");
  }

  // 7. RetentionPolicyViolation (<= 90 days not retained or not reviewable)
  {
    s100::MuaScenario sc;
    s100::MuaRetentionCheck r1;
    r1.check_id = "RET-BAD-1";
    r1.feature_label = "CautionArea";
    r1.removed_from_display = true;
    r1.days_since_removal = 90;
    r1.retained_for_review = false;
    r1.reviewable_on_demand = true;
    sc.retention_checks.push_back(r1);

    s100::MuaRetentionCheck r2;
    r2.check_id = "RET-BAD-2";
    r2.feature_label = "FogSignal";
    r2.removed_from_display = true;
    r2.days_since_removal = 30;
    r2.retained_for_review = true;
    r2.reviewable_on_demand = false;
    sc.retention_checks.push_back(r2);

    const auto rep = s100::evaluate_manual_updates_audit(sc);
    check(rep.verdict == s100::MuaVerdict::Invalid, "retention violation must be Invalid");
    check(rep.invalid_count == 2, "both retention violations caught");
    check(has_issue_code(rep, s100::MuaIssueSeverity::Invalid, "RetentionPolicyViolation"),
          "emits RetentionPolicyViolation");
  }

  // 8. UTF-8 INI parsing (with BOM) and temp file loading via temp_directory_path()
  {
    const std::string ini_text =
        "\xEF\xBB\xBF"
        "# S-164 §2.4 INI test\n"
        "[scenario]\n"
        "name = Custom Manual Updates Test\n"
        "\n"
        "[entry]\n"
        "check_id = INI-E1\n"
        "action_code = c\n"
        "feature_label = RestrictedArea\n"
        "operation = Insert\n"
        "distinguishable_from_official = true\n"
        "reviewable_on_demand = true\n"
        "textual_description = Effective 2022-02-20\n"
        "has_effective_window = true\n"
        "effective_start_iso = 2022-02-20\n"
        "viewing_date_iso = 2022-02-19\n"
        "observed_visible = false\n"
        "\n"
        "[retention]\n"
        "check_id = INI-R1\n"
        "feature_label = CautionArea\n"
        "removed_from_display = true\n"
        "days_since_removal = 60\n"
        "retained_for_review = true\n"
        "reviewable_on_demand = true\n";

    const auto tmp_path = std::filesystem::temp_directory_path() / "s164_manual_updates_audit_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini_text;
    }

    s100::MuaScenario loaded;
    std::string err;
    const bool ok = s100::load_manual_updates_audit_file(tmp_path.string(), loaded, err);
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    check(ok, "INI file load should succeed");
    check(loaded.scenario_name == "Custom Manual Updates Test", "INI scenario name parsed");
    check(loaded.entry_checks.size() == 1, "INI parsed 1 entry");
    check(loaded.retention_checks.size() == 1, "INI parsed 1 retention");

    const auto rep = s100::evaluate_manual_updates_audit(loaded);
    check(rep.verdict == s100::MuaVerdict::Warning, "INI report verdict Warning");
    check(rep.date_gated_hidden_count == 1, "INI date_gated_hidden_count == 1");
    check(rep.retained_removed_count == 1, "INI retained_removed_count == 1");

    // Unknown section & invalid enum/bool/int must fail
    s100::MuaScenario bad;
    check(!s100::parse_manual_updates_audit_ini("[unknown]\nfoo=bar\n", bad, err),
          "unknown section must fail");
    check(!s100::parse_manual_updates_audit_ini("[entry]\noperation=Teleport\n", bad, err),
          "invalid operation must fail");
    check(!s100::parse_manual_updates_audit_ini("[entry]\nobserved_visible=maybe\n", bad, err),
          "invalid bool must fail");
    check(!s100::parse_manual_updates_audit_ini("[retention]\ndays_since_removal=abc\n", bad, err),
          "invalid int must fail");
    check(!s100::load_manual_updates_audit_file(
              (std::filesystem::temp_directory_path() / "nonexistent_mua_99999.ini").string(), bad, err),
          "nonexistent file must fail");
  }

  if (g_failures > 0) {
    std::cerr << "s164_manual_updates_audit FAILED (" << g_failures << " failures)\n";
    return 1;
  }
  std::cout << "s164_manual_updates_audit PASSED\n";
  return 0;
}
