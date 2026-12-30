#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class MpIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class MpVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

// §12-2.1 – §12-2.3 Three mutually exclusive change types
enum class MpChangeType : std::uint8_t {
  Clarification = 1,
  Revision = 2,
  NewEdition = 3
};

// §12-3 Semantic version major.minor.patch (non-negative integers)
struct MpVersion {
  int major{0};
  int minor{0};
  int patch{0};

  bool operator==(const MpVersion& o) const {
    return major == o.major && minor == o.minor && patch == o.patch;
  }
  bool operator!=(const MpVersion& o) const { return !(*this == o); }
};

// Appendix 12-A Location of change (1..* per proposal)
struct MpProposalLocation {
  std::string s100_version;     // Required valid M.m.p
  std::string part_no;          // Required non-empty
  std::string section_no;       // Required non-empty
  std::string proposal_summary; // Required non-empty
};

// Normative Appendix 12-A Change Proposal Form
struct MpChangeProposal {
  std::string proposal_id;      // Optional identifier; unique when non-empty
  std::string organization;     // Required non-empty
  std::string date;             // Required ISO 8601 YYYY-MM-DD
  std::string contact;          // Required non-empty
  std::string email;            // Required valid basic email syntax
  MpChangeType proposal_type{MpChangeType::Clarification};
  bool has_semantic_change{false};       // Anti-bypass (§12-2.1 / §12-2.2)
  bool introduces_new_constructs{false}; // Requires NewEdition (§12-2.3)
  std::vector<MpProposalLocation> locations; // Required 1..*
  std::string change_proposal;  // Required non-empty detailed text
  std::string justification;    // Required non-empty rationale & references
};

// §12-1 – §12-3 S-100 Maintenance Release Package
struct MpMaintenanceRelease {
  std::string release_title;
  std::string coordinating_body{"S-100WG"};
  std::string submission_email{"addt@iho.int"};
  std::string previous_version; // Required valid M.m.p
  std::string target_version;   // Required valid M.m.p matching transition rule
  MpChangeType change_type{MpChangeType::Clarification};

  // Governance flags (§12-1, §12-2)
  bool technically_assessed{false};
  bool commercially_assessed{false};
  bool subordinate_body_approved{false}; // Required for Clarification (§12-2.1)
  bool stakeholder_consulted{false};     // Required for Revision / NewEdition
  bool member_states_approved{false};    // Required for Revision / NewEdition
  bool evaluated_and_tested{false};      // Recommended for Revision / NewEdition (Warning if false)
  bool includes_cumulative_clarifications{false}; // Required for Revision / NewEdition
  bool includes_cumulative_revisions{false};      // Required for NewEdition
  bool backward_compatible{true};                 // Required (§12-1)
  bool has_semantic_change{false};                // Anti-bypass (§12-2.2)
  bool introduces_new_constructs{false};          // Requires NewEdition (§12-2.3)

  std::vector<std::string> change_list;    // Required 1..* (§12-3)
  std::vector<MpChangeProposal> proposals; // 0..* Appendix 12-A forms
};

struct MpValidationIssue {
  MpIssueSeverity severity{MpIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct MaintenanceProceduresReport {
  MpVerdict verdict{MpVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  MpChangeType change_type{MpChangeType::Clarification};
  std::string previous_version;
  std::string target_version;
  std::string expected_target_version;
  int change_list_count{0};
  int proposal_count{0};
  int location_count{0};
  std::vector<MpValidationIssue> issues;
};

bool parse_mp_version(std::string_view text, MpVersion& out);
std::string format_mp_version(const MpVersion& v);
MpVersion expected_next_version(const MpVersion& prev, MpChangeType type);
bool is_valid_mp_iso_date(std::string_view date);
bool is_valid_mp_email(std::string_view email);

const char* mp_verdict_name(MpVerdict v);
const char* mp_change_type_name(MpChangeType t);

MaintenanceProceduresReport validate_maintenance_release(const MpMaintenanceRelease& rel);
bool parse_maintenance_release_ini(std::string_view text, MpMaintenanceRelease& out, std::string& error);
bool load_maintenance_release_file(const std::string& path, MpMaintenanceRelease& out, std::string& error);
std::string format_maintenance_procedures_summary(const MaintenanceProceduresReport& report);

} // namespace s100
