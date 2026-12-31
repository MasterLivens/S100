#include "s100/enc_viewing_groups.hpp"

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

bool has_issue(const s100::EncViewingGroupsReport& rep,
               s100::EvgIssueSeverity sev, const std::string& code) {
  for (const auto& iss : rep.issues) {
    if (iss.severity == sev && iss.code == code) {
      return true;
    }
  }
  return false;
}

void test_builtin_reference_suite() {
  const auto sc = s100::builtin_s164_enc_viewing_groups_scenario();
  const auto rep = s100::evaluate_enc_viewing_groups(sc);
  check(rep.verdict == s100::EvgVerdict::Warning, "builtin verdict should be Warning");
  check(rep.invalid_count == 0, "builtin invalid_count == 0");
  check(rep.warning_count == 4, "builtin warning_count == 4");
  check(rep.category_check_count == 5, "builtin category_check_count == 5");
  check(rep.viewing_group_check_count == 4, "builtin viewing_group_check_count == 4");
  check(rep.text_group_check_count == 3, "builtin text_group_check_count == 3");
  check(rep.base_disable_blocked_count == 1, "builtin base_disable_blocked_count == 1");
  check(rep.unclassified_fallback_count == 1, "builtin unclassified_fallback_count == 1");
  check(rep.group_suppressed_count == 2, "builtin group_suppressed_count == 2");
  check(has_issue(rep, s100::EvgIssueSeverity::Warning, "DisplayBaseDisableBlocked"),
        "builtin includes DisplayBaseDisableBlocked");
  check(has_issue(rep, s100::EvgIssueSeverity::Warning, "UnclassifiedFeatureInOther"),
        "builtin includes UnclassifiedFeatureInOther");
  check(has_issue(rep, s100::EvgIssueSeverity::Warning, "ViewingOrTextGroupSuppressed"),
        "builtin includes ViewingOrTextGroupSuppressed");

  const std::string summary = s100::format_enc_viewing_groups_summary(rep);
  check(summary.find("Verdict: Warning") != std::string::npos, "summary includes Verdict: Warning");
  check(summary.find("UnclassifiedFeatureInOther") != std::string::npos,
        "summary includes UnclassifiedFeatureInOther");
}

void test_clean_valid_scenario() {
  s100::EvgScenario sc;
  sc.scenario_name = "All Valid";
  sc.category_checks.push_back(
      {"C1", "Coastline", s100::EvgDisplayCategory::DisplayBase, s100::EvgDisplayCategory::Standard, false, true});
  sc.viewing_group_checks.push_back(
      {"V1", "StandardBuoys", s100::EvgDisplayCategory::Standard, s100::EvgDisplayCategory::Standard, true, true, false, true});
  sc.text_group_checks.push_back(
      {"T1", "ImportantText", s100::EvgDisplayCategory::Standard, s100::EvgDisplayCategory::Standard, true, true});

  const auto rep = s100::evaluate_enc_viewing_groups(sc);
  check(rep.verdict == s100::EvgVerdict::Valid, "clean scenario verdict Valid");
  check(rep.invalid_count == 0 && rep.warning_count == 0, "clean scenario zero issues");
}

void test_invalid_scenario_config() {
  {
    s100::EvgScenario empty;
    const auto rep = s100::evaluate_enc_viewing_groups(empty);
    check(rep.verdict == s100::EvgVerdict::Invalid, "empty scenario Invalid");
    check(has_issue(rep, s100::EvgIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty scenario emits InvalidScenarioConfig");
  }
  {
    s100::EvgScenario sc;
    sc.category_checks.push_back(
        {"DUP", "", s100::EvgDisplayCategory::DisplayBase, s100::EvgDisplayCategory::DisplayBase, false, true});
    sc.viewing_group_checks.push_back(
        {"DUP", "", s100::EvgDisplayCategory::Standard, s100::EvgDisplayCategory::Standard, true, true, false, true});
    sc.text_group_checks.push_back(
        {"", "", s100::EvgDisplayCategory::Standard, s100::EvgDisplayCategory::Standard, true, true});
    const auto rep = s100::evaluate_enc_viewing_groups(sc);
    check(rep.verdict == s100::EvgVerdict::Invalid, "malformed config Invalid");
    check(rep.invalid_count >= 5, "malformed config records multiple InvalidScenarioConfig issues");
  }
}

void test_all_five_invalid_rules() {
  s100::EvgScenario sc;
  // 2. DisplayBaseCannotBeHidden (feature, viewing group, mandatory text group)
  sc.category_checks.push_back(
      {"BASE-HID", "Coastline", s100::EvgDisplayCategory::DisplayBase, s100::EvgDisplayCategory::Other, true, false});
  sc.viewing_group_checks.push_back(
      {"VG-BASE-HID", "BaseDepths", s100::EvgDisplayCategory::DisplayBase, s100::EvgDisplayCategory::Standard, true, false, false, false});
  sc.text_group_checks.push_back(
      {"TG-BASE-HID", "BaseMandatoryText", s100::EvgDisplayCategory::DisplayBase, s100::EvgDisplayCategory::Standard, false, false});
  // 3. DisplayCategoryVisibilityViolation
  sc.category_checks.push_back(
      {"CAT-LEAK", "SeabedArea", s100::EvgDisplayCategory::Other, s100::EvgDisplayCategory::Standard, false, true});
  // 4. ViewingGroupControlViolation (missing HMI, unclassified leak into Standard, toggled-off visible)
  sc.viewing_group_checks.push_back(
      {"VG-NOHMI", "StandardBuoys", s100::EvgDisplayCategory::Standard, s100::EvgDisplayCategory::Standard, false, true, false, true});
  sc.viewing_group_checks.push_back(
      {"VG-UNC-LEAK", "Unclassified", s100::EvgDisplayCategory::Other, s100::EvgDisplayCategory::Standard, true, true, true, true});
  sc.viewing_group_checks.push_back(
      {"VG-MIS", "OtherSeabed", s100::EvgDisplayCategory::Other, s100::EvgDisplayCategory::Other, true, false, false, true});
  // 5. TextGroupingVisibilityViolation
  sc.text_group_checks.push_back(
      {"TG-MIS", "OtherText", s100::EvgDisplayCategory::Other, s100::EvgDisplayCategory::Standard, true, true});

  const auto rep = s100::evaluate_enc_viewing_groups(sc);
  check(rep.verdict == s100::EvgVerdict::Invalid, "all violations verdict Invalid");
  check(has_issue(rep, s100::EvgIssueSeverity::Invalid, "DisplayBaseCannotBeHidden"),
        "DisplayBaseCannotBeHidden emitted");
  check(has_issue(rep, s100::EvgIssueSeverity::Invalid, "DisplayCategoryVisibilityViolation"),
        "DisplayCategoryVisibilityViolation emitted");
  check(has_issue(rep, s100::EvgIssueSeverity::Invalid, "ViewingGroupControlViolation"),
        "ViewingGroupControlViolation emitted");
  check(has_issue(rep, s100::EvgIssueSeverity::Invalid, "TextGroupingVisibilityViolation"),
        "TextGroupingVisibilityViolation emitted");
}

void test_ini_parse_and_file_io() {
  const std::string ini =
      "\xEF\xBB\xBF"
      "# S-164 §3.1 INI test\n"
      "[scenario]\n"
      "name = EVG INI Roundtrip\n"
      "\n"
      "[category]\n"
      "check_id = C-BASE\n"
      "feature_name = Coastline\n"
      "feature_category = DisplayBase\n"
      "active_category = DisplayBase\n"
      "user_attempted_disable = true\n"
      "observed_visible = true\n"
      "\n"
      "[viewing_group]\n"
      "check_id = V-UNC\n"
      "group_name = Unclassified\n"
      "group_category = Other\n"
      "active_category = Other\n"
      "hmi_control_present = true\n"
      "group_toggle_on = true\n"
      "is_unclassified = true\n"
      "observed_visible = true\n"
      "\n"
      "[text_group]\n"
      "check_id = T-SUP\n"
      "text_group_name = OtherText\n"
      "group_category = Other\n"
      "active_category = Other\n"
      "text_group_on = false\n"
      "observed_visible = false\n";

  const auto tmp_path = std::filesystem::temp_directory_path() / "s164_evg_test_valid.ini";
  {
    std::ofstream ofs(tmp_path, std::ios::binary);
    ofs << ini;
  }

  s100::EvgScenario sc;
  std::string err;
  check(s100::load_enc_viewing_groups_file(tmp_path.string(), sc, err),
        "load valid INI with UTF-8 BOM succeeds");
  std::filesystem::remove(tmp_path);

  check(sc.scenario_name == "EVG INI Roundtrip", "scenario_name parsed");
  const auto rep = s100::evaluate_enc_viewing_groups(sc);
  check(rep.verdict == s100::EvgVerdict::Warning, "INI scenario verdict Warning");
  check(rep.invalid_count == 0 && rep.warning_count == 3, "INI scenario 0 invalid, 3 warnings");

  s100::EvgScenario bad;
  check(!s100::parse_enc_viewing_groups_ini("[unknown]\na=1\n", bad, err),
        "unknown section rejected");
  check(!err.empty(), "error populated on unknown section");
  check(!s100::parse_enc_viewing_groups_ini("[category]\nfeature_category=Bogus\n", bad, err),
        "invalid category enum rejected");
  check(!s100::load_enc_viewing_groups_file(
            (std::filesystem::temp_directory_path() / "s164_evg_nonexistent_xyz.ini").string(),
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
    std::cerr << "s164_enc_viewing_groups FAILED with " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "s164_enc_viewing_groups PASSED\n";
  return 0;
}
