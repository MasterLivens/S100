#include "s100/multi_provider_permits.hpp"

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

bool has_issue(const s100::MultiProviderPermitsReport& rep,
               s100::MppIssueSeverity sev, const std::string& code) {
  for (const auto& iss : rep.issues) {
    if (iss.severity == sev && iss.code == code) {
      return true;
    }
  }
  return false;
}

void test_builtin_reference_suite() {
  const auto sc = s100::builtin_s164_multi_provider_permits_scenario();
  const auto rep = s100::evaluate_multi_provider_permits(sc);
  check(rep.verdict == s100::MppVerdict::Warning, "builtin verdict Warning");
  check(rep.invalid_count == 0, "builtin invalid_count == 0");
  check(rep.warning_count == 4, "builtin warning_count == 4");
  check(rep.isolation_check_count == 3, "builtin isolation_check_count == 3");
  check(rep.additional_permit_check_count == 1, "builtin additional_permit_check_count == 1");
  check(rep.provider_change_check_count == 2, "builtin provider_change_check_count == 2");
  check(rep.shared_cell_isolated_count == 2, "builtin shared_cell_isolated_count == 2");
  check(rep.permit_merge_expanded_count == 1, "builtin permit_merge_expanded_count == 1");
  check(rep.unlicensed_load_blocked_count == 1, "builtin unlicensed_load_blocked_count == 1");
  check(has_issue(rep, s100::MppIssueSeverity::Warning, "SharedCellIsolatedAcrossProviders"),
        "builtin includes SharedCellIsolatedAcrossProviders");
  check(has_issue(rep, s100::MppIssueSeverity::Warning, "AdditionalPermitsMergedToProvider"),
        "builtin includes AdditionalPermitsMergedToProvider");
  check(has_issue(rep, s100::MppIssueSeverity::Warning, "UnlicensedProviderLoadRejected"),
        "builtin includes UnlicensedProviderLoadRejected");

  const std::string summary = s100::format_multi_provider_permits_summary(rep);
  check(summary.find("Verdict: Warning") != std::string::npos, "summary includes Verdict: Warning");
  check(summary.find("UnlicensedProviderLoadRejected") != std::string::npos,
        "summary includes UnlicensedProviderLoadRejected");
}

void test_clean_valid_scenario() {
  s100::MppScenario sc;
  sc.scenario_name = "All Valid";
  sc.isolation_checks.push_back(
      {"I1", "DS1", "101GB00281000", "CERT-DS1", "CERT-DS1", true, false, true, true});
  sc.provider_change_checks.push_back(
      {"S1", "DS1", "DS2", false, true, true, false, ""});

  const auto rep = s100::evaluate_multi_provider_permits(sc);
  check(rep.verdict == s100::MppVerdict::Valid, "clean scenario verdict Valid");
  check(rep.invalid_count == 0 && rep.warning_count == 0, "clean scenario zero issues");
}

void test_invalid_scenario_config() {
  {
    s100::MppScenario empty;
    const auto rep = s100::evaluate_multi_provider_permits(empty);
    check(rep.verdict == s100::MppVerdict::Invalid, "empty scenario Invalid");
    check(has_issue(rep, s100::MppIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty scenario emits InvalidScenarioConfig");
  }
  {
    s100::MppScenario sc;
    sc.isolation_checks.push_back({"DUP", "", "", "C1", "C1", true, false, true, true});
    sc.additional_permit_checks.push_back({"DUP", "", "", {}, {"A"}, {"A"}});
    sc.provider_change_checks.push_back({"", "", "DS2", false, true, true, false, ""});
    const auto rep = s100::evaluate_multi_provider_permits(sc);
    check(rep.verdict == s100::MppVerdict::Invalid, "malformed config Invalid");
    check(rep.invalid_count >= 5, "malformed config records multiple InvalidScenarioConfig issues");
  }
}

void test_all_five_invalid_rules() {
  s100::MppScenario sc;
  // 2. ProviderIsolationViolation
  sc.isolation_checks.push_back(
      {"ISO-BAD", "DS1", "101GB00283000", "CERT-DS1", "CERT-DS2", false, true, false, false});
  // 3. AdditionalPermitsMergeViolation (lost existing cell)
  sc.additional_permit_checks.push_back(
      {"ADD-BAD", "DS1 - GB", "DS1 - GB", {"101GB00283000"}, {"101GB00255000"}, {"101GB00255000"}});
  // 4. ProviderSwitchCorruption + 5. UnlicensedProviderLoadViolation
  sc.provider_change_checks.push_back(
      {"SW-CORR", "DS1", "DS2", true, false, true, false, "wrong prompt"});
  sc.provider_change_checks.push_back(
      {"SW-LIC-DENY", "DS1", "DS2", false, true, false, false, ""});

  const auto rep = s100::evaluate_multi_provider_permits(sc);
  check(rep.verdict == s100::MppVerdict::Invalid, "all violations verdict Invalid");
  check(has_issue(rep, s100::MppIssueSeverity::Invalid, "ProviderIsolationViolation"),
        "ProviderIsolationViolation emitted");
  check(has_issue(rep, s100::MppIssueSeverity::Invalid, "AdditionalPermitsMergeViolation"),
        "AdditionalPermitsMergeViolation emitted");
  check(has_issue(rep, s100::MppIssueSeverity::Invalid, "ProviderSwitchCorruption"),
        "ProviderSwitchCorruption emitted");
  check(has_issue(rep, s100::MppIssueSeverity::Invalid, "UnlicensedProviderLoadViolation"),
        "UnlicensedProviderLoadViolation emitted");
}

void test_ini_parse_and_file_io() {
  const std::string ini =
      "\xEF\xBB\xBF"
      "# S-164 §2.8 INI test\n"
      "[scenario]\n"
      "name = MPP INI Roundtrip\n"
      "\n"
      "[isolation]\n"
      "check_id = I-DS1\n"
      "provider_id = DS1\n"
      "cell_name = 101GB00283000\n"
      "expected_cert_id = CERT-DS1\n"
      "used_cert_id = CERT-DS1\n"
      "permit_store_isolated = true\n"
      "shared_across_providers = true\n"
      "metadata_preserved = true\n"
      "decryption_succeeded = true\n"
      "\n"
      "[additional_permits]\n"
      "check_id = A-1\n"
      "target_provider_id = DS1 - GB\n"
      "applied_provider_id = DS1 - GB\n"
      "existing_cells = 101GB00283000\n"
      "added_cells = 101GB00255000, 101GB00270000\n"
      "resulting_cells = 101GB00270000 , 101GB00283000 , 101GB00255000\n"
      "\n"
      "[provider_change]\n"
      "check_id = P-1\n"
      "from_provider_id = DS1\n"
      "to_provider_id = DS2\n"
      "shared_cells_corrupted = false\n"
      "target_has_valid_permits = false\n"
      "load_allowed = false\n"
      "no_permit_prompt_shown = true\n"
      "prompt_text = No valid permits available for this data provider\n";

  const auto tmp_path = std::filesystem::temp_directory_path() / "s164_mpp_test_valid.ini";
  {
    std::ofstream ofs(tmp_path, std::ios::binary);
    ofs << ini;
  }

  s100::MppScenario sc;
  std::string err;
  check(s100::load_multi_provider_permits_file(tmp_path.string(), sc, err),
        "load valid INI with UTF-8 BOM succeeds");
  std::filesystem::remove(tmp_path);

  check(sc.scenario_name == "MPP INI Roundtrip", "scenario_name parsed");
  const auto rep = s100::evaluate_multi_provider_permits(sc);
  check(rep.verdict == s100::MppVerdict::Warning, "INI scenario verdict Warning");
  check(rep.invalid_count == 0 && rep.warning_count == 3, "INI scenario 0 invalid, 3 warnings");

  s100::MppScenario bad;
  check(!s100::parse_multi_provider_permits_ini("[unknown]\na=1\n", bad, err),
        "unknown section rejected");
  check(!err.empty(), "error populated on unknown section");
  check(!s100::parse_multi_provider_permits_ini("[isolation]\npermit_store_isolated=maybe\n", bad, err),
        "invalid bool rejected");
  check(!s100::load_multi_provider_permits_file(
            (std::filesystem::temp_directory_path() / "s164_mpp_nonexistent_xyz.ini").string(),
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
    std::cerr << "s164_multi_provider_permits FAILED with " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "s164_multi_provider_permits PASSED\n";
  return 0;
}
