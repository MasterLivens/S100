#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class EvgIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class EvgVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class EvgDisplayCategory : std::uint8_t { DisplayBase = 1, Standard = 2, Other = 3 };

struct EvgCategoryCheck {
  std::string check_id;
  std::string feature_name;
  EvgDisplayCategory feature_category{EvgDisplayCategory::DisplayBase};
  EvgDisplayCategory active_category{EvgDisplayCategory::Standard};
  bool user_attempted_disable{false};
  bool observed_visible{true};
};

struct EvgViewingGroupCheck {
  std::string check_id;
  std::string group_name;
  EvgDisplayCategory group_category{EvgDisplayCategory::Standard};
  EvgDisplayCategory active_category{EvgDisplayCategory::Standard};
  bool hmi_control_present{true};
  bool group_toggle_on{true};
  bool is_unclassified{false};
  bool observed_visible{true};
};

struct EvgTextGroupCheck {
  std::string check_id;
  std::string text_group_name;
  EvgDisplayCategory group_category{EvgDisplayCategory::Standard};
  EvgDisplayCategory active_category{EvgDisplayCategory::Standard};
  bool text_group_on{true};
  bool observed_visible{true};
};

struct EvgScenario {
  std::string scenario_name;
  std::vector<EvgCategoryCheck> category_checks;
  std::vector<EvgViewingGroupCheck> viewing_group_checks;
  std::vector<EvgTextGroupCheck> text_group_checks;
};

struct EvgValidationIssue {
  EvgIssueSeverity severity{EvgIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct EncViewingGroupsReport {
  EvgVerdict verdict{EvgVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int category_check_count{0};
  int viewing_group_check_count{0};
  int text_group_check_count{0};
  int unclassified_fallback_count{0};
  int base_disable_blocked_count{0};
  int group_suppressed_count{0};
  std::vector<EvgValidationIssue> issues;
};

const char* evg_verdict_name(EvgVerdict v);
const char* evg_category_name(EvgDisplayCategory c);
EvgScenario builtin_s164_enc_viewing_groups_scenario();
EncViewingGroupsReport evaluate_enc_viewing_groups(const EvgScenario& scenario);
bool parse_enc_viewing_groups_ini(std::string_view text, EvgScenario& out, std::string& error);
bool load_enc_viewing_groups_file(const std::string& path, EvgScenario& out, std::string& error);
std::string format_enc_viewing_groups_summary(const EncViewingGroupsReport& report);

}  // namespace s100
