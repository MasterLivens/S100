#include "s100/unencrypted_dataset_updates.hpp"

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

bool has_issue_code(const s100::UnencryptedDatasetUpdatesReport& r,
                    s100::UduIssueSeverity sev,
                    const std::string& code) {
  return std::any_of(r.issues.begin(), r.issues.end(), [&](const s100::UduValidationIssue& iss) {
    return iss.severity == sev && iss.code == code;
  });
}

} // namespace

int main() {
  // 1. Builtin reference suite: zero Invalid, all 3 frozen Warnings present
  {
    const auto sc = s100::builtin_s164_unencrypted_dataset_updates_scenario();
    const auto rep = s100::evaluate_unencrypted_dataset_updates(sc);
    check(rep.verdict == s100::UduVerdict::Warning, "builtin verdict must be Warning");
    check(rep.invalid_count == 0, "builtin invalid_count == 0");
    check(rep.warning_count == 5, "builtin warning_count == 5 (3 corrupt/old + 1 outdated + 1 manual)");
    check(rep.load_check_count == 10, "builtin load_check_count == 10");
    check(rep.update_check_count == 6, "builtin update_check_count == 6");
    check(rep.rejection_check_count == 1, "builtin rejection_check_count == 1");
    check(rep.corrupt_or_rejected_count == 3, "builtin corrupt_or_rejected_count == 3");
    check(rep.permanent_outdated_active_count == 1, "builtin permanent_outdated_active_count == 1");
    check(rep.manual_rejection_annotated_count == 1, "builtin manual_rejection_annotated_count == 1");
    check(has_issue_code(rep, s100::UduIssueSeverity::Warning, "CorruptOrEditionMismatchRejected"),
          "builtin emits CorruptOrEditionMismatchRejected");
    check(has_issue_code(rep, s100::UduIssueSeverity::Warning, "ChartNotUpToDateIndicatorActive"),
          "builtin emits ChartNotUpToDateIndicatorActive");
    check(has_issue_code(rep, s100::UduIssueSeverity::Warning, "AutoUpdateRejectedWithManualAnnotation"),
          "builtin emits AutoUpdateRejectedWithManualAnnotation");
    const std::string summary = s100::format_unencrypted_dataset_updates_summary(rep);
    check(summary.find("Unencrypted Dataset & Updates") != std::string::npos, "summary header present");
    check(summary.find("Verdict: Warning") != std::string::npos, "summary verdict present");
    check(std::string(s100::udu_verdict_name(s100::UduVerdict::Valid)) == "Valid", "verdict Valid");
    check(std::string(s100::udu_load_action_name(s100::UduLoadAction::CorruptData)) == "CorruptData", "action CorruptData");
    check(std::string(s100::udu_update_kind_name(s100::UduUpdateKind::ReIssue)) == "ReIssue", "kind ReIssue");
  }

  // 2. Pure Valid scenario (no warnings, no invalids)
  {
    s100::UduScenario sc;
    sc.scenario_name = "Pure Valid";
    s100::UduDatasetLoadCheck c;
    c.check_id = "L-1";
    c.dataset_id = "101AA00X0001.000";
    c.product_id = "S-101";
    c.action = s100::UduLoadAction::InitialPowerUp;
    c.powerup_config_ready = true;
    sc.load_checks.push_back(c);

    s100::UduAutoUpdateCheck u;
    u.check_id = "U-1";
    u.dataset_id = "101AA00X01NE.005";
    u.kind = s100::UduUpdateKind::Sequential;
    u.applied_count = 5;
    u.expected_applied_count = 5;
    sc.update_checks.push_back(u);

    const auto rep = s100::evaluate_unencrypted_dataset_updates(sc);
    check(rep.verdict == s100::UduVerdict::Valid, "pure valid must be Valid");
    check(rep.invalid_count == 0 && rep.warning_count == 0, "pure valid zero issues");
  }

  // 3. InvalidScenarioConfig
  {
    s100::UduScenario empty_sc;
    const auto rep_empty = s100::evaluate_unencrypted_dataset_updates(empty_sc);
    check(rep_empty.verdict == s100::UduVerdict::Invalid, "empty scenario Invalid");
    check(has_issue_code(rep_empty, s100::UduIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty emits InvalidScenarioConfig");

    s100::UduScenario bad_sc;
    s100::UduDatasetLoadCheck c1;
    c1.check_id = "DUP";
    c1.dataset_id = "";
    c1.product_id = "";
    c1.expected_edtn = -1;
    bad_sc.load_checks.push_back(c1);

    s100::UduAutoUpdateCheck u1;
    u1.check_id = "DUP";
    u1.dataset_id = "ds";
    u1.applied_count = -2;
    bad_sc.update_checks.push_back(u1);

    s100::UduManualRejectionCheck m1;
    m1.check_id = "";
    m1.dataset_id = "ds";
    m1.feature_label = "";
    bad_sc.rejection_checks.push_back(m1);

    const auto rep = s100::evaluate_unencrypted_dataset_updates(bad_sc);
    check(rep.verdict == s100::UduVerdict::Invalid, "bad config Invalid");
    check(has_issue_code(rep, s100::UduIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "bad config emits InvalidScenarioConfig");
    check(rep.invalid_count >= 7, "catches dup id, empty ids/labels, negative counts");
  }

  // 4. DatasetLoadOrSysDbViolation
  {
    s100::UduScenario sc;
    s100::UduDatasetLoadCheck c1;
    c1.check_id = "L-PWR-BAD";
    c1.dataset_id = "101AA00X0001.000";
    c1.product_id = "S-101";
    c1.action = s100::UduLoadAction::InitialPowerUp;
    c1.powerup_config_ready = false;
    sc.load_checks.push_back(c1);

    s100::UduDatasetLoadCheck c2;
    c2.check_id = "L-META-BAD";
    c2.dataset_id = "101AA00X0001.000";
    c2.product_id = "S-101";
    c2.action = s100::UduLoadAction::SysDbMetadata;
    c2.expected_edtn = 2;
    c2.observed_edtn = 1;
    sc.load_checks.push_back(c2);

    s100::UduDatasetLoadCheck c3;
    c3.check_id = "L-CORR-BAD";
    c3.dataset_id = "101AA00X0099.000";
    c3.product_id = "S-101";
    c3.action = s100::UduLoadAction::CorruptData;
    c3.warning_shown = false;
    c3.install_rejected = false;
    sc.load_checks.push_back(c3);

    const auto rep = s100::evaluate_unencrypted_dataset_updates(sc);
    check(rep.verdict == s100::UduVerdict::Invalid, "load violations Invalid");
    check(rep.invalid_count == 3, "all 3 load violations caught");
    check(has_issue_code(rep, s100::UduIssueSeverity::Invalid, "DatasetLoadOrSysDbViolation"),
          "emits DatasetLoadOrSysDbViolation");
  }

  // 5. SequentialOrReissueUpdateViolation
  {
    s100::UduScenario sc;
    s100::UduAutoUpdateCheck u1;
    u1.check_id = "U-SEQ-BAD";
    u1.dataset_id = "101AA00X01NE.005";
    u1.kind = s100::UduUpdateKind::Sequential;
    u1.applied_count = 4;
    u1.expected_applied_count = 5;
    u1.summary_5_fields_complete = false;
    sc.update_checks.push_back(u1);

    s100::UduAutoUpdateCheck u2;
    u2.check_id = "U-REIS-BAD";
    u2.dataset_id = "101AA00X01NE.004";
    u2.kind = s100::UduUpdateKind::ReIssue;
    u2.applied_count = 3;
    u2.expected_applied_count = 3;
    u2.permanent_not_up_to_date_shown = true;
    sc.update_checks.push_back(u2);

    const auto rep = s100::evaluate_unencrypted_dataset_updates(sc);
    check(rep.verdict == s100::UduVerdict::Invalid, "seq/reissue violations Invalid");
    check(rep.invalid_count == 2, "both seq/reissue violations caught");
    check(has_issue_code(rep, s100::UduIssueSeverity::Invalid, "SequentialOrReissueUpdateViolation"),
          "emits SequentialOrReissueUpdateViolation");
  }

  // 6. FaultyOrOutOfOrderUpdateViolation
  {
    s100::UduScenario sc;
    s100::UduAutoUpdateCheck u1;
    u1.check_id = "U-OOS-BAD";
    u1.dataset_id = "101AA00X01SE.005";
    u1.kind = s100::UduUpdateKind::InvalidSequence;
    u1.applied_count = 3;
    u1.expected_applied_count = 3;
    u1.rejected_count = 2;
    u1.expected_rejected_count = 2;
    u1.permanent_not_up_to_date_shown = false;
    u1.recovered_and_cleared = false;
    sc.update_checks.push_back(u1);

    s100::UduAutoUpdateCheck u2;
    u2.check_id = "U-OLD-BAD";
    u2.dataset_id = "101AA00X01NW.001";
    u2.kind = s100::UduUpdateKind::OlderEdition;
    u2.rejected_count = 1;
    u2.expected_rejected_count = 1;
    u2.edition_mismatch_reported = false;
    sc.update_checks.push_back(u2);

    const auto rep = s100::evaluate_unencrypted_dataset_updates(sc);
    check(rep.verdict == s100::UduVerdict::Invalid, "faulty/out-of-order violations Invalid");
    check(rep.invalid_count == 2, "both faulty update violations caught");
    check(has_issue_code(rep, s100::UduIssueSeverity::Invalid, "FaultyOrOutOfOrderUpdateViolation"),
          "emits FaultyOrOutOfOrderUpdateViolation");
  }

  // 7. ManualUpdateRejectionViolation
  {
    s100::UduScenario sc;
    s100::UduManualRejectionCheck m;
    m.check_id = "MR-BAD";
    m.dataset_id = "101AA00X01SW.001";
    m.feature_label = "BuoySpecialPurpose";
    m.auto_update_loaded = true;
    m.hard_deleted_silently = true;
    m.feature_retained_visible = false;
    m.manual_delete_annotated = false;
    sc.rejection_checks.push_back(m);

    const auto rep = s100::evaluate_unencrypted_dataset_updates(sc);
    check(rep.verdict == s100::UduVerdict::Invalid, "silent hard delete Invalid");
    check(has_issue_code(rep, s100::UduIssueSeverity::Invalid, "ManualUpdateRejectionViolation"),
          "emits ManualUpdateRejectionViolation");
  }

  // 8. UTF-8 INI parsing (with BOM) & temp file load via temp_directory_path()
  {
    const std::string ini_text =
        "\xEF\xBB\xBF"
        "# S-164 §2.2-§2.3 INI test\n"
        "[scenario]\n"
        "name = Custom Unencrypted Updates Test\n"
        "\n"
        "[load]\n"
        "check_id = INI-L1\n"
        "dataset_id = 101AA00X0099.000\n"
        "product_id = S-101\n"
        "action = CorruptData\n"
        "warning_shown = true\n"
        "install_rejected = true\n"
        "\n"
        "[update]\n"
        "check_id = INI-U1\n"
        "dataset_id = 101AA00X01SE.005\n"
        "kind = InvalidSequence\n"
        "applied_count = 3\n"
        "expected_applied_count = 3\n"
        "rejected_count = 2\n"
        "expected_rejected_count = 2\n"
        "base_chart_preserved = true\n"
        "permanent_not_up_to_date_shown = true\n"
        "recovered_and_cleared = false\n"
        "\n"
        "[manual_rejection]\n"
        "check_id = INI-M1\n"
        "dataset_id = 101AA00X01SW.001\n"
        "feature_label = BuoySpecialPurpose\n"
        "auto_update_loaded = true\n"
        "hard_deleted_silently = false\n"
        "feature_retained_visible = true\n"
        "manual_delete_annotated = true\n";

    const auto tmp_path = std::filesystem::temp_directory_path() / "s164_unencrypted_dataset_updates_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini_text;
    }

    s100::UduScenario loaded;
    std::string err;
    const bool ok = s100::load_unencrypted_dataset_updates_file(tmp_path.string(), loaded, err);
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    check(ok, "INI file load should succeed");
    check(loaded.scenario_name == "Custom Unencrypted Updates Test", "INI scenario name parsed");
    check(loaded.load_checks.size() == 1 && loaded.update_checks.size() == 1 && loaded.rejection_checks.size() == 1,
          "INI parsed 1 load, 1 update, 1 manual_rejection");

    const auto rep = s100::evaluate_unencrypted_dataset_updates(loaded);
    check(rep.verdict == s100::UduVerdict::Warning, "INI report verdict Warning");
    check(rep.corrupt_or_rejected_count == 1, "INI corrupt_or_rejected_count == 1");
    check(rep.permanent_outdated_active_count == 1, "INI permanent_outdated_active_count == 1");
    check(rep.manual_rejection_annotated_count == 1, "INI manual_rejection_annotated_count == 1");

    s100::UduScenario bad;
    check(!s100::parse_unencrypted_dataset_updates_ini("[bogus]\na=b\n", bad, err), "unknown section fails");
    check(!s100::parse_unencrypted_dataset_updates_ini("[load]\naction=UnknownAct\n", bad, err), "invalid action fails");
    check(!s100::parse_unencrypted_dataset_updates_ini("[update]\nkind=UnknownKind\n", bad, err), "invalid kind fails");
    check(!s100::parse_unencrypted_dataset_updates_ini("[load]\nexpected_edtn=abc\n", bad, err), "invalid int fails");
    check(!s100::parse_unencrypted_dataset_updates_ini("[load]\nwarning_shown=maybe\n", bad, err), "invalid bool fails");
    check(!s100::load_unencrypted_dataset_updates_file(
              (std::filesystem::temp_directory_path() / "nonexistent_udu_99999.ini").string(), bad, err),
          "nonexistent file fails");
  }

  if (g_failures > 0) {
    std::cerr << "s164_unencrypted_dataset_updates FAILED (" << g_failures << " failures)\n";
    return 1;
  }
  std::cout << "s164_unencrypted_dataset_updates PASSED\n";
  return 0;
}
