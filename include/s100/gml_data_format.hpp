#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class GmlIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class GmlVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class GmlMemberKind : std::uint8_t {
  Feature = 1,
  Information = 2,
  Spatial = 3
};

struct GmlDatasetIdentification {
  bool present{false};
  std::string encoding_specification;         // Expected "S-100 Part 10b"
  std::string encoding_specification_edition; // e.g. "1.0"
  std::string product_identifier;             // e.g. "S-122", "S-127"
  std::string product_edition;
  std::string application_profile;            // "1" (base) or "2" (update)
  std::string dataset_file_identifier;        // No '/' or '\'
  std::string dataset_title;
  std::string dataset_reference_date;         // YYYY-MM-DD
  std::string dataset_language;               // 3-char ISO 639-2/T
  std::string dataset_abstract;               // Optional
  std::vector<std::string> topic_categories;  // 1..*, "extraTerrestrial" forbidden
  std::string dataset_purpose;                // "Base" or "Update"
  bool has_update_number{false};
  int update_number{0};
};

struct GmlEnvelope {
  bool present{false};
  std::string srs_name;
  int srs_dimension{0};
  std::string lower_corner;
  std::string upper_corner;
};

struct GmlAssociationSummary {
  std::string property_name;
  std::string href;
  std::string role;
  std::string arcrole;
  bool is_internal_ref{false};
  bool resolved{false};
  bool has_intermediate_class{false};
  std::string intermediate_class_name;
  std::string intermediate_gml_id;
};

struct GmlMemberSummary {
  GmlMemberKind kind{GmlMemberKind::Feature};
  std::string local_name;
  std::string gml_id;
  std::size_t simple_attribute_count{0};
  std::size_t complex_attribute_count{0};
  std::size_t inline_geometry_count{0};
  std::size_t ref_geometry_count{0};
  std::size_t masked_geometry_count{0};
  std::size_t scaled_geometry_count{0};
  std::string effective_srs_name;
  std::vector<std::string> geometry_types;
  std::vector<std::string> interpolations;
  std::vector<GmlAssociationSummary> associations;
};

struct GmlDiagnostic {
  std::string code; // XmlParseError, InvalidRootElement, ReservedElementName,
                    // MissingDatasetIdentification, MissingHeaderField, InvalidFileIdentifier,
                    // InvalidReferenceDate, InvalidLanguageCode, ProhibitedTopicCategory,
                    // UpdateMetadataMismatch, MissingSrsName, NonStandardSrsUri,
                    // DuplicateGmlId, UnresolvedReference, MissingAssociationRole,
                    // UnsupportedGmlConstruct, MissingUpdateGmlId
  GmlIssueSeverity severity{GmlIssueSeverity::Invalid};
  std::string subject;
  std::string detail;
};

struct GmlDatasetReport {
  GmlVerdict verdict{GmlVerdict::Valid};
  int compliance_level{1}; // 1 or 2 (§10b-10.3 Table 10b-2)
  std::string root_local_name;
  GmlDatasetIdentification identification;
  GmlEnvelope envelope;
  std::size_t feature_count{0};
  std::size_t information_count{0};
  std::size_t spatial_count{0};
  std::size_t association_count{0};
  std::size_t intermediate_association_class_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<GmlMemberSummary> members;
  std::vector<GmlDiagnostic> diagnostics;
};

GmlDatasetReport parse_and_validate_gml_dataset(std::string_view xml_text);
bool load_and_validate_gml_dataset(const std::filesystem::path& path,
                                   GmlDatasetReport* out,
                                   std::string* io_error = nullptr);

std::string format_gml_dataset_text(const GmlDatasetReport& report);

} // namespace s100
