#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class PsIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class PsVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class PsCompliancyCategory : std::uint8_t {
  Unspecified = 0,
  Category1 = 1,
  Category2 = 2,
  Category3 = 3,
  Category4 = 4,
  Unknown = 5
};

enum class PsContentKind : std::uint8_t {
  Feature = 1,
  Coverage = 2,
  Imagery = 3
};

enum class PsObjectIdStrategy : std::uint8_t {
  Unspecified = 0,
  Mrn = 1,
  NamespaceLocalId = 2
};

enum class PsGmlGeometryEncoding : std::uint8_t {
  Unspecified = 0,
  Inline = 1,
  Reference = 2,
  Either = 3
};

struct PsOverview {
  bool present{false};
  std::string title;            // Required (Table 11-1)
  std::string abstract_text;    // Required
  std::string content;          // Required
  std::string spatial_extent;   // Required
  std::string specific_purpose; // Required
  std::vector<std::string> acronyms;
  std::string temporal_extent;
};

struct PsMetadata {
  std::string title;                  // Required (Table 11-2)
  std::string version;                // Required
  std::string date;                   // Required ISO 8601 YYYY-MM-DD
  std::vector<std::string> languages; // Required 1..*
  std::string contact;                // Required
  std::string identifier;             // Required persistent unique ID (e.g. INT.IHO.S-101.2.0.0)
  std::string maintenance;            // Required
  std::string classification;
  std::string url;                    // Optional; must be valid http/https/ftp URL when provided
  PsCompliancyCategory compliancy_category{PsCompliancyCategory::Unspecified};
  bool is_navigation_product{false};
};

struct PsScope {
  std::string scope_id; // Required, unique within specification (§11-5)
  std::string level;
  std::string level_name;
  std::string level_description;
  std::string coverage;
  std::string extent;
};

struct PsIdentification {
  bool present{false};
  std::string scope_id;               // Optional; must resolve if non-empty
  std::string title;                  // Required (Table 11-4)
  std::string abstract_text;          // Required
  std::string geographic_description; // Required
  std::string spatial_resolution;     // Required
  std::string purpose;                // Required
  std::vector<std::string> languages; // Required 1..* (ISO 639-2 3-letter or "not applicable")
  std::string alternate_title;
  std::vector<std::string> topic_categories;
  std::string classification;
  std::string spatial_representation_type;
  std::vector<std::string> points_of_contact;
  std::string use_limitation;
};

struct PsCoverageEntry {
  std::string coverage_id;   // Required, unique within scope (Table 11-6)
  std::string description;   // Required
  std::string coverage_type; // Required
  std::string specification; // Required
};

struct PsContentStructure {
  std::string scope_id; // Must resolve to PsScope
  PsContentKind kind{PsContentKind::Feature};
  // Feature-based (§11-7.1, Table 11-5):
  std::string application_schema;
  std::string feature_catalogue;
  bool has_machine_readable_fc{true};
  bool has_human_readable_fc{true};
  // Coverage/Imagery-based (§11-7.2, Table 11-6):
  std::vector<PsCoverageEntry> coverages;
  // Reference Systems (§11-7.3, Table 11-7):
  std::vector<std::string> spatial_reference_systems; // >= 1
  // Object Identifiers (§11-7.4 & Appendix 11-E):
  PsObjectIdStrategy object_id_strategy{PsObjectIdStrategy::Unspecified};
  std::string object_id_construction_rule; // Required when NamespaceLocalId
  bool uses_interoperability_identifier{false};
};

struct PsDataQuality {
  std::string scope_id; // Must resolve to PsScope
  std::string overview; // Purpose / lineage summary
  std::string completeness; // Non-empty or "not applicable"
  std::string logical_consistency;
  std::string positional_accuracy;
  std::string temporal_accuracy;
  std::string thematic_accuracy;
};

struct PsDataCapture {
  bool present{false};
  std::string scope_id;
  std::string data_source;        // Required (§11-9)
  std::string production_process; // Required
  std::string reference_url;      // Optional; valid URL when provided
};

struct PsMaintenance {
  bool present{false};
  std::string scope_id;
  std::string update_frequency;   // Required when section present (§11-10)
  std::string data_source;        // Required when section present
  std::string production_process; // Required when section present
};

struct PsPortrayal {
  bool present{false};
  std::string scope_id;
  std::string portrayal_library_citation; // Part 9 citation
};

struct PsEncoding {
  std::string scope_id;                  // Must resolve to PsScope
  std::vector<std::string> format_names; // >= 1 (e.g. ISO/IEC 8211, GML, HDF5)
  std::string character_set;             // Required (e.g. utf8)
  PsGmlGeometryEncoding gml_geometry_encoding{PsGmlGeometryEncoding::Unspecified};
  std::string gml_schema_namespace;
};

struct PsDelivery {
  bool present{false};
  std::string scope_id;
  double transfer_size_mb{0.0};    // Must be > 0 when present (§11-13)
  std::string medium_name;         // Required when present
  std::string other_delivery_info; // Required when present
};

struct PsMetadataSignature {
  bool present{false};
  std::string scope_id;
  bool conforms_part4_metadata{true};
  bool uses_part17_exchange{true};
  std::string signature_scheme{"S100p15"}; // Non-Part15 triggers Warning (§11-16)
};

struct PsAdditionalInfo {
  bool present{false};
  std::string summary;
};

struct ProductSpecificationSpec {
  PsOverview overview;
  PsMetadata metadata;
  std::vector<PsScope> scopes;
  PsIdentification identification;
  std::vector<PsContentStructure> contents;
  std::vector<PsDataQuality> qualities;
  PsDataCapture data_capture;
  PsMaintenance maintenance;
  PsPortrayal portrayal;
  std::vector<PsEncoding> encodings;
  PsDelivery delivery;
  PsMetadataSignature metadata_signature;
  PsAdditionalInfo additional_info;
};

struct PsSectionStatus {
  std::string code;   // "a".."m"
  std::string clause; // "11-4".."11-15"
  std::string title;
  bool mandatory{true};
  bool present{false};
};

struct PsDiagnostic {
  std::string code;
  PsIssueSeverity severity{PsIssueSeverity::Invalid};
  std::string clause;
  std::string subject;
  std::string detail;
};

struct ProductSpecificationReport {
  PsVerdict verdict{PsVerdict::Valid};
  std::string identifier;
  std::string title;
  std::string version;
  PsCompliancyCategory compliancy_category{PsCompliancyCategory::Unspecified};
  std::size_t scope_count{0};
  std::size_t mandatory_sections_present{0};
  std::size_t mandatory_sections_total{10};
  std::size_t optional_sections_present{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<PsSectionStatus> sections; // Fixed 13 entries (a..j mandatory, k..m optional)
  std::vector<PsDiagnostic> diagnostics;
};

ProductSpecificationReport evaluate_product_specification(const ProductSpecificationSpec& spec);

bool parse_product_specification_ini(std::string_view text,
                                     ProductSpecificationSpec* out,
                                     std::string* error = nullptr);
bool load_product_specification_file(const std::filesystem::path& path,
                                     ProductSpecificationSpec* out,
                                     std::string* error = nullptr);

std::string format_product_specification_text(const ProductSpecificationReport& report);

} // namespace s100
