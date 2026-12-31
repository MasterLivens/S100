#include "s100/interop_portrayal.hpp"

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

bool has_issue(const s100::InteropPortrayalReport& r,
               s100::IopIssueSeverity sev,
               const std::string& code) {
  return std::any_of(r.issues.begin(), r.issues.end(), [&](const s100::IopValidationIssue& it) {
    return it.severity == sev && it.code == code;
  });
}

void test_builtin_suite() {
  const auto s = s100::builtin_s164_interop_portrayal_scenario();
  const auto r = s100::evaluate_interop_portrayal(s);

  check(r.verdict == s100::IopVerdict::Warning, "builtin verdict should be Warning");
  check(r.invalid_count == 0, "builtin invalid_count == 0");
  check(r.warning_count == 4, "builtin warning_count == 4 (1 corrupt reject + 1 transition + 2 L2 active)");
  check(r.install_check_count == 2, "builtin install_check_count == 2");
  check(r.portrayal_check_count == 4, "builtin portrayal_check_count == 4");
  check(r.corrupt_rejected_count == 1, "builtin corrupt_rejected_count == 1");
  check(r.transition_count == 1, "builtin transition_count == 1");
  check(r.level2_active_count == 2, "builtin level2_active_count == 2");

  check(has_issue(r, s100::IopIssueSeverity::Warning, "CorruptCatalogueRejectedSafely"),
        "builtin has CorruptCatalogueRejectedSafely");
  check(has_issue(r, s100::IopIssueSeverity::Warning, "CatalogueLevelTransition"),
        "builtin has CatalogueLevelTransition");
  check(has_issue(r, s100::IopIssueSeverity::Warning, "Level2SubstitutionActive"),
        "builtin has Level2SubstitutionActive");

  const std::string summary = s100::format_interop_portrayal_summary(r);
  check(summary.find("Verdict: Warning") != std::string::npos, "summary includes Verdict: Warning");
  check(summary.find("CorruptCatalogueRejectedSafely") != std::string::npos,
        "summary includes CorruptCatalogueRejectedSafely");
}

void test_clean_valid_scenario() {
  s100::IopScenario s;
  s.scenario_name = "Clean Level 1 Only";

  s100::IopCatalogueInstallCheck c;
  c.check_id = "IC_CLEAN_1";
  c.catalogue_id = "IHO_IC_BASE";
  c.version = "1.1.0";
  c.issue_date = "20260401";
  c.is_corrupt = false;
  c.observed_installed = true;
  c.prior_active_version = "1.0.0";
  c.post_active_version = "1.1.0";
  c.post_active_date = "20260401";
  c.prior_level = 1;
  c.new_level = 1;
  c.suppressed_set_changed = false;
  s.install_checks.push_back(c);

  s100::IopPortrayalCheck p;
  p.check_id = "IOP_CLEAN_L1";
  p.combination_id = "S-124/S-101";
  p.active_level = 1;
  p.expected_interleaving_applied = true;
  p.observed_interleaving_applied = true;
  p.expected_substitution_applied = false;
  p.observed_substitution_applied = false;
  p.expected_suppression_applied = false;
  p.observed_suppression_applied = false;
  s.portrayal_checks.push_back(p);

  const auto r = s100::evaluate_interop_portrayal(s);
  check(r.verdict == s100::IopVerdict::Valid, "clean L1 scenario verdict is Valid");
  check(r.invalid_count == 0 && r.warning_count == 0, "clean L1 has 0 invalid and 0 warning");
}

void test_all_six_invalid_rules() {
  // 1. InvalidScenarioConfig: empty scenario, duplicate ID, bad version, bad date, bad level.
  {
    s100::IopScenario empty_s;
    const auto r0 = s100::evaluate_interop_portrayal(empty_s);
    check(r0.verdict == s100::IopVerdict::Invalid, "empty scenario is Invalid");
    check(has_issue(r0, s100::IopIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty scenario emits InvalidScenarioConfig");

    s100::IopScenario bad;
    s100::IopCatalogueInstallCheck c1;
    c1.check_id = "DUP";
    c1.catalogue_id = "";
    c1.version = "2";
    c1.issue_date = "2026061";
    c1.prior_level = 3;
    c1.new_level = -1;
    bad.install_checks.push_back(c1);
    s100::IopPortrayalCheck p1;
    p1.check_id = "DUP";
    p1.combination_id = "";
    p1.active_level = 9;
    bad.portrayal_checks.push_back(p1);
    const auto r1 = s100::evaluate_interop_portrayal(bad);
    check(r1.verdict == s100::IopVerdict::Invalid, "bad config is Invalid");
    check(r1.invalid_count >= 6, "multiple InvalidScenarioConfig issues emitted");
  }

  // 2. CorruptCatalogueAccepted (§3.7.1): installed OR prior version clobbered.
  {
    auto s = s100::builtin_s164_interop_portrayal_scenario();
    s.install_checks[0].observed_installed = true;
    const auto r = s100::evaluate_interop_portrayal(s);
    check(r.verdict == s100::IopVerdict::Invalid, "corrupt installed -> Invalid");
    check(has_issue(r, s100::IopIssueSeverity::Invalid, "CorruptCatalogueAccepted"),
          "corrupt installed emits CorruptCatalogueAccepted");

    auto s2 = s100::builtin_s164_interop_portrayal_scenario();
    s2.install_checks[0].post_active_version = "0.0.0";
    const auto r2 = s100::evaluate_interop_portrayal(s2);
    check(has_issue(r2, s100::IopIssueSeverity::Invalid, "CorruptCatalogueAccepted"),
          "clobbered prior version emits CorruptCatalogueAccepted");
  }

  // 3. MissingCorruptCatalogueError (§3.7.1).
  {
    auto s = s100::builtin_s164_interop_portrayal_scenario();
    s.install_checks[0].user_error_shown = false;
    const auto r = s100::evaluate_interop_portrayal(s);
    check(r.verdict == s100::IopVerdict::Invalid, "missing corrupt user error -> Invalid");
    check(has_issue(r, s100::IopIssueSeverity::Invalid, "MissingCorruptCatalogueError"),
          "emits MissingCorruptCatalogueError");
  }

  // 4. UpdatedCatalogueNotApplied (§3.7.2).
  {
    auto s = s100::builtin_s164_interop_portrayal_scenario();
    s.install_checks[1].post_active_date = "20250101";
    const auto r = s100::evaluate_interop_portrayal(s);
    check(r.verdict == s100::IopVerdict::Invalid, "update date mismatch -> Invalid");
    check(has_issue(r, s100::IopIssueSeverity::Invalid, "UpdatedCatalogueNotApplied"),
          "emits UpdatedCatalogueNotApplied");
  }

  // 5. MissingLevel2UserNotice (§3.7.3).
  {
    auto s = s100::builtin_s164_interop_portrayal_scenario();
    s.portrayal_checks[1].level2_notice_shown = false;
    const auto r = s100::evaluate_interop_portrayal(s);
    check(r.verdict == s100::IopVerdict::Invalid, "missing L2 user notice -> Invalid");
    check(has_issue(r, s100::IopIssueSeverity::Invalid, "MissingLevel2UserNotice"),
          "emits MissingLevel2UserNotice");
  }

  // 6. InteroperabilityPortrayalMismatch (§3.7.3): interleaving / substitution / suppression / L1 substitution.
  {
    auto s = s100::builtin_s164_interop_portrayal_scenario();
    s.portrayal_checks[0].expected_substitution_applied = true;
    s.portrayal_checks[0].observed_substitution_applied = true; // Level 1 substitution forbidden!
    const auto r = s100::evaluate_interop_portrayal(s);
    check(r.verdict == s100::IopVerdict::Invalid, "L1 substitution -> Invalid");
    check(has_issue(r, s100::IopIssueSeverity::Invalid, "InteroperabilityPortrayalMismatch"),
          "L1 substitution emits InteroperabilityPortrayalMismatch");

    auto s2 = s100::builtin_s164_interop_portrayal_scenario();
    s2.portrayal_checks[1].observed_interleaving_applied = false;
    s2.portrayal_checks[1].observed_suppression_applied = false;
    const auto r2 = s100::evaluate_interop_portrayal(s2);
    check(has_issue(r2, s100::IopIssueSeverity::Invalid, "InteroperabilityPortrayalMismatch"),
          "interleaving/suppression mismatch emits InteroperabilityPortrayalMismatch");
  }
}

void test_utf8_ini_roundtrip_and_errors() {
  const std::string ini =
      "\xEF\xBB\xBF"
      "# S-164 §3.7 Interoperability INI\n"
      "[scenario]\n"
      "name = INI Interop Test\n"
      "\n"
      "[install]\n"
      "check_id = IC_INI_1\n"
      "catalogue_id = IHO_IC_2026\n"
      "version = 2.1.0\n"
      "issue_date = 20260701\n"
      "is_corrupt = false\n"
      "observed_installed = true\n"
      "user_error_shown = false\n"
      "prior_active_version = 2.0.0\n"
      "post_active_version = 2.1.0\n"
      "post_active_date = 20260701\n"
      "prior_level = 1\n"
      "new_level = 2\n"
      "suppressed_set_changed = true\n"
      "interleaving_changed = true\n"
      "\n"
      "[portrayal]\n"
      "check_id = IOP_INI_1\n"
      "combination_id = S-101/S-102/S-104\n"
      "active_level = 2\n"
      "level2_notice_shown = true\n"
      "expected_interleaving_applied = true\n"
      "observed_interleaving_applied = true\n"
      "expected_substitution_applied = true\n"
      "observed_substitution_applied = true\n"
      "expected_suppression_applied = true\n"
      "observed_suppression_applied = true\n";

  const auto tmp_path =
      std::filesystem::temp_directory_path() / "s100_test_interop_portrayal_valid.ini";
  {
    std::ofstream ofs(tmp_path, std::ios::binary);
    ofs << ini;
  }

  s100::IopScenario loaded;
  std::string err;
  const bool ok = s100::load_interop_portrayal_file(tmp_path.string(), loaded, err);
  std::filesystem::remove(tmp_path);

  check(ok && err.empty(), "UTF-8 BOM INI load succeeds");
  const auto r = s100::evaluate_interop_portrayal(loaded);
  check(r.verdict == s100::IopVerdict::Warning, "loaded INI verdict is Warning");
  check(r.invalid_count == 0 && r.warning_count == 2, "loaded INI has 0 invalid, 2 warnings");

  // Unknown section and bad bool/int errors
  s100::IopScenario bad_out;
  check(!s100::parse_interop_portrayal_ini("[bogus]\nk=v\n", bad_out, err) && !err.empty(),
        "unknown section fails with error");
  check(!s100::parse_interop_portrayal_ini("[install]\nis_corrupt=maybe\n", bad_out, err) && !err.empty(),
        "invalid bool fails with error");
  check(!s100::parse_interop_portrayal_ini("[portrayal]\nactive_level=two\n", bad_out, err) && !err.empty(),
        "invalid int fails with error");
  check(!s100::load_interop_portrayal_file(
            (std::filesystem::temp_directory_path() / "s100_nonexistent_iop_99999.ini").string(),
            bad_out, err),
        "missing file fails cleanly");
}

} // namespace

int main() {
  test_builtin_suite();
  test_clean_valid_scenario();
  test_all_six_invalid_rules();
  test_utf8_ini_roundtrip_and_errors();

  if (g_failures > 0) {
    std::cerr << "s164_interop_portrayal FAILED (" << g_failures << " checks)\n";
    return 1;
  }
  std::cout << "s164_interop_portrayal PASSED\n";
  return 0;
}
