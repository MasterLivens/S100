#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class MuaIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class MuaVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class MuaOperation : std::uint8_t { Insert = 1, Modify = 2, Move = 3, Delete = 4 };

struct MuaEntryCheck {
  std::string check_id;
  std::string action_code;              // e.g. "a".."j"
  std::string feature_label;            // e.g. "Wreck", "CardinalBuoy", "RestrictedArea", "CautionArea", "Sounding15m", "FogSignal"
  MuaOperation operation{MuaOperation::Insert};
  bool distinguishable_from_official{true};
  bool reviewable_on_demand{true};
  std::string textual_description;      // Must be non-empty and searchable
  bool has_effective_window{false};
  std::string effective_start_iso;      // Optional YYYY-MM-DD (inclusive)
  std::string effective_end_iso;        // Optional YYYY-MM-DD (inclusive)
  std::string viewing_date_iso;         // YYYY-MM-DD when has_effective_window
  bool observed_visible{true};
};

struct MuaRetentionCheck {
  std::string check_id;
  std::string feature_label;
  bool removed_from_display{true};
  int days_since_removal{0};            // <= 90 days must stay retained_for_review && reviewable_on_demand
  bool retained_for_review{true};
  bool reviewable_on_demand{true};
};

struct MuaScenario {
  std::string scenario_name;
  std::vector<MuaEntryCheck> entry_checks;
  std::vector<MuaRetentionCheck> retention_checks;
};

struct MuaValidationIssue {
  MuaIssueSeverity severity{MuaIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct ManualUpdatesAuditReport {
  MuaVerdict verdict{MuaVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int entry_check_count{0};
  int retention_check_count{0};
  int date_gated_hidden_count{0};
  int retained_removed_count{0};
  int archived_post_retention_count{0};
  std::vector<MuaValidationIssue> issues;
};

const char* mua_verdict_name(MuaVerdict v);
const char* mua_operation_name(MuaOperation op);
MuaScenario builtin_s164_manual_updates_scenario();
ManualUpdatesAuditReport evaluate_manual_updates_audit(const MuaScenario& scenario);
bool parse_manual_updates_audit_ini(std::string_view text, MuaScenario& out, std::string& error);
bool load_manual_updates_audit_file(const std::string& path, MuaScenario& out, std::string& error);
std::string format_manual_updates_audit_summary(const ManualUpdatesAuditReport& report);

} // namespace s100
