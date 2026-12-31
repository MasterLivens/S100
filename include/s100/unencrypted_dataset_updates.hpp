#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class UduIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class UduVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class UduLoadAction : std::uint8_t {
  InitialPowerUp = 1,
  SysDbMetadata = 2,
  AdditionalCell = 3,
  RemoveCell = 4,
  CorruptData = 5
};
enum class UduUpdateKind : std::uint8_t {
  CorruptUpdate = 1,
  Sequential = 2,
  InvalidSequence = 3,
  NewerEdition = 4,
  OlderEdition = 5,
  ReIssue = 6
};

struct UduDatasetLoadCheck {
  std::string check_id;
  std::string dataset_id;             // e.g. "101AA00X0001.000", "102AA00X0001.h5", "124AA00X01NE.gml"
  std::string product_id;             // e.g. "S-101", "S-102", "S-104", "S-111", "S-124", "S-129"
  UduLoadAction action{UduLoadAction::SysDbMetadata};
  bool powerup_config_ready{true};    // §2.2.1 (8m contour/depth, pos 32°29.66'S 060°55.86'E, hdg 234.0°)
  int expected_edtn{1};
  int observed_edtn{1};
  int expected_updn{0};
  int observed_updn{0};
  std::string expected_uadt;          // YYYY-MM-DD
  std::string observed_uadt;
  std::string expected_isdt;          // YYYY-MM-DD
  std::string observed_isdt;
  bool coverage_synced{true};         // §2.2.3 / §2.2.4
  bool warning_shown{false};          // Required true for CorruptData
  bool install_rejected{false};       // Required true for CorruptData
};

struct UduAutoUpdateCheck {
  std::string check_id;
  std::string dataset_id;
  UduUpdateKind kind{UduUpdateKind::Sequential};
  int applied_count{0};               // e.g. 5 for Sequential, 3 for InvalidSequence
  int expected_applied_count{0};
  int rejected_count{0};              // e.g. 2 for InvalidSequence
  int expected_rejected_count{0};
  bool base_chart_preserved{true};    // Must stay true on CorruptUpdate / rejected updates
  bool summary_5_fields_complete{true}; // §2.3.2: authority, updn, dataset, edtn/date, total count
  bool date_range_reviewable{true};   // §2.3.2
  bool permanent_not_up_to_date_shown{false}; // §2.3.3 / §2.3.4 before recovery
  bool recovered_and_cleared{false};  // §2.3.4 after Ed.2 base+update loaded
  bool edition_mismatch_reported{false}; // §2.3.5 e.g. "Incorrect Edition Number 1: expecting 2"
  bool warning_or_error_reported{false};
};

struct UduManualRejectionCheck {
  std::string check_id;
  std::string dataset_id;             // e.g. "101AA00X01SW.001"
  std::string feature_label;
  bool auto_update_loaded{true};
  bool hard_deleted_silently{false};  // Must be false
  bool feature_retained_visible{true};// Must be true
  bool manual_delete_annotated{true}; // Must be true
};

struct UduScenario {
  std::string scenario_name;
  std::vector<UduDatasetLoadCheck> load_checks;
  std::vector<UduAutoUpdateCheck> update_checks;
  std::vector<UduManualRejectionCheck> rejection_checks;
};

struct UduValidationIssue {
  UduIssueSeverity severity{UduIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct UnencryptedDatasetUpdatesReport {
  UduVerdict verdict{UduVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int load_check_count{0};
  int update_check_count{0};
  int rejection_check_count{0};
  int corrupt_or_rejected_count{0};
  int permanent_outdated_active_count{0};
  int manual_rejection_annotated_count{0};
  std::vector<UduValidationIssue> issues;
};

const char* udu_verdict_name(UduVerdict v);
const char* udu_load_action_name(UduLoadAction a);
const char* udu_update_kind_name(UduUpdateKind k);
UduScenario builtin_s164_unencrypted_dataset_updates_scenario();
UnencryptedDatasetUpdatesReport evaluate_unencrypted_dataset_updates(const UduScenario& scenario);
bool parse_unencrypted_dataset_updates_ini(std::string_view text, UduScenario& out, std::string& error);
bool load_unencrypted_dataset_updates_file(const std::string& path, UduScenario& out, std::string& error);
std::string format_unencrypted_dataset_updates_summary(const UnencryptedDatasetUpdatesReport& report);

} // namespace s100
