#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class ReIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class ReVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

// §2-4.2.1 Six Registers in the IHO GI Registry
enum class ReRegisterKind : std::uint8_t {
  Concept = 1,
  DataDictionary = 2,
  Portrayal = 3,
  Metadata = 4,
  ProductSpecification = 5,
  ProducerCode = 6
};

// §2-8.4 S100_RE_ItemStatus (6 literals)
enum class ReItemStatus : std::uint8_t {
  Processing = 1,
  Valid = 2,
  Superseded = 3,
  NotValid = 4,
  Retired = 5,
  Clarified = 6
};

// §2-8.6 S100_RE_SimilarityToSource (6 literals)
enum class ReSimilarityToSource : std::uint8_t {
  Identical = 1,
  Restyled = 2,
  ContextAdded = 3,
  Generalization = 4,
  Specialization = 5,
  Unspecified = 6
};

// §2-8.9 S100_RE_ProposalType (4 literals)
enum class ReProposalType : std::uint8_t {
  Addition = 1,
  Clarification = 2,
  Supersession = 3,
  Retirement = 4
};

// §2-8.10 S100_RE_ProposalStatus (11 literals)
enum class ReProposalStatus : std::uint8_t {
  NotYetDetermined = 1,
  Transferred = 2,
  Retransferred = 3,
  Accepted = 4,
  Rejected = 5,
  Withdrawn = 6,
  Negotiation = 7,
  Appeal = 8,
  AppealTransferred = 9,
  AppealAccepted = 10,
  AppealRejected = 11
};

struct ReLocale {
  std::string language{"eng"};
  std::string country;
  std::string character_encoding{"utf8"};
};

// §2-5.6.1 / §2-7.2 Qualified Submitting Organization
struct ReSubmittingOrganization {
  std::string org_id;
  std::string name;
  std::string representative_name;    // Required >= 1 appointed representative
  std::string representative_contact; // Required contact info
  bool qualified{true};
};

// §2-8.5 S100_RE_ReferenceSource
struct ReReferenceSource {
  bool present{false};
  std::string reference_identifier;
  std::string source_document; // Required when present
  ReSimilarityToSource similarity{ReSimilarityToSource::Unspecified};
};

// §2-8.7 S100_RE_Reference
struct ReReference {
  std::string reference_identifier;
  std::string source_document; // Required
};

// §2-8.8 S100_RE_ManagementInfo + §2-6.1 / §2-7.1 Governance & Appeal fields
struct ReManagementInfo {
  ReProposalType proposal_type{ReProposalType::Addition};
  std::string submitting_organisation; // Required; must resolve to qualified SubmittingOrganization
  std::string proposed_change;         // Required
  std::string justification;           // Required
  std::string date_proposed;           // Required ISO 8601 YYYY-MM-DD
  std::string date_amended;            // Required ISO 8601 YYYY-MM-DD (>= date_proposed)
  std::string date_accepted;           // Required when proposal_status == Accepted / AppealAccepted
  ReProposalStatus proposal_status{ReProposalStatus::NotYetDetermined};
  std::vector<std::string> control_body_notes;
  // §2-5.7.2 Clarification modified fields (only definition, otherReferences, remarks allowed)
  std::vector<std::string> modified_fields;
  // §2-6.1 Legitimacy flags
  bool within_item_class{true};
  bool within_register_scope{true};
  bool duplicate_proposal{false};
  // §2-6(5) Cross-Register Manager coordination days (<= 14 days)
  bool has_coordination_days{false};
  int coordination_days{0};
  // §2-7.1.2 Appeal mandatory triad (when proposal_status is Appeal*)
  std::string appeal_situation;
  std::string appeal_justification;
  std::string appeal_impact;
};

// §2-8.3 S100_RE_RegisterItem
struct ReRegisterItem {
  int item_identifier{0}; // Required > 0, unique within Register
  std::string name;       // Required
  std::string definition; // Mandatory for Concept, DataDictionary, Portrayal, Metadata
  std::string remarks;
  ReItemStatus item_status{ReItemStatus::Valid};
  std::vector<std::string> aliases;
  std::string camel_case; // Optional; 4 hard rules + Registry uniqueness when present
  bool is_concept{true};
  std::string definition_source;
  std::string reference_text;
  ReReferenceSource reference_source;
  std::vector<ReReference> references;
  std::vector<int> superseded_by_ids;            // Required >= 1 existing newer item_identifier when Superseded
  std::vector<ReManagementInfo> management_info; // Required 1..*
};

// §2-8.2 S100_RE_Register + §2-5.2 Governance
struct ReRegisterSpec {
  std::string name; // Required
  ReRegisterKind kind{ReRegisterKind::Concept};
  ReLocale operating_language;
  std::string content_summary;     // Required
  std::string uri;                 // Required valid URI
  std::string date_of_last_change; // Required ISO 8601 YYYY-MM-DD
  bool has_periodic_report_months{false};
  int periodic_report_months{0}; // §2-5.2(5) <= 12 months
  std::vector<ReSubmittingOrganization> submitting_organizations;
  std::vector<ReRegisterItem> items;
};

struct ReDiagnostic {
  std::string code;
  ReIssueSeverity severity{ReIssueSeverity::Invalid};
  std::string clause;
  std::string subject;
  std::string detail;
};

struct RegisterManagementReport {
  ReVerdict verdict{ReVerdict::Valid};
  std::string register_name;
  ReRegisterKind register_kind{ReRegisterKind::Concept};
  std::string date_of_last_change;
  std::size_t submitting_org_count{0};
  std::size_t item_count{0};
  std::size_t valid_item_count{0};
  std::size_t processing_item_count{0};
  std::size_t superseded_item_count{0};
  std::size_t retired_item_count{0};
  std::size_t clarified_item_count{0};
  std::size_t not_valid_item_count{0};
  std::size_t management_record_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<ReDiagnostic> diagnostics;
};

bool is_valid_register_camel_case(std::string_view value, bool is_concept = true);

RegisterManagementReport evaluate_register_management(const ReRegisterSpec& spec);

bool parse_register_management_ini(std::string_view text,
                                   ReRegisterSpec* out,
                                   std::string* error = nullptr);
bool load_register_management_file(const std::filesystem::path& path,
                                   ReRegisterSpec* out,
                                   std::string* error = nullptr);

std::string format_register_management_text(const RegisterManagementReport& report);

} // namespace s100
