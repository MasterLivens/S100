#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class MppIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class MppVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

struct MppProviderIsolationCheck {
  std::string check_id;
  std::string provider_id;
  std::string cell_name;
  std::string expected_cert_id;
  std::string used_cert_id;
  bool permit_store_isolated{true};
  bool shared_across_providers{false};
  bool metadata_preserved{true};
  bool decryption_succeeded{true};
};

struct MppAdditionalPermitsCheck {
  std::string check_id;
  std::string target_provider_id;
  std::string applied_provider_id;
  std::vector<std::string> existing_cells;
  std::vector<std::string> added_cells;
  std::vector<std::string> resulting_cells;
};

struct MppProviderChangeCheck {
  std::string check_id;
  std::string from_provider_id;
  std::string to_provider_id;
  bool shared_cells_corrupted{false};
  bool target_has_valid_permits{true};
  bool load_allowed{true};
  bool no_permit_prompt_shown{false};
  std::string prompt_text;
};

struct MppScenario {
  std::string scenario_name;
  std::vector<MppProviderIsolationCheck> isolation_checks;
  std::vector<MppAdditionalPermitsCheck> additional_permit_checks;
  std::vector<MppProviderChangeCheck> provider_change_checks;
};

struct MppValidationIssue {
  MppIssueSeverity severity{MppIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct MultiProviderPermitsReport {
  MppVerdict verdict{MppVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int isolation_check_count{0};
  int additional_permit_check_count{0};
  int provider_change_check_count{0};
  int shared_cell_isolated_count{0};
  int permit_merge_expanded_count{0};
  int unlicensed_load_blocked_count{0};
  std::vector<MppValidationIssue> issues;
};

const char* mpp_verdict_name(MppVerdict v);
MppScenario builtin_s164_multi_provider_permits_scenario();
MultiProviderPermitsReport evaluate_multi_provider_permits(const MppScenario& scenario);
bool parse_multi_provider_permits_ini(std::string_view text, MppScenario& out, std::string& error);
bool load_multi_provider_permits_file(const std::string& path, MppScenario& out, std::string& error);
std::string format_multi_provider_permits_summary(const MultiProviderPermitsReport& report);

}  // namespace s100
