#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class CmIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class CmVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class CmDateType : std::uint8_t {
  Creation = 1,
  Publication = 2,
  Revision = 3,
  LastUpdate = 4
};

enum class CmResourceScope : std::uint8_t {
  Dataset = 1,
  Series = 2,
  Service = 3,
  NonGeographicDataset = 4,
  Software = 5,
  CollectionHardware = 6,
  CollectionSession = 7,
  Attribute = 8,
  Feature = 9,
  Other = 10
};

enum class CmCouplingType : std::uint8_t {
  Unspecified = 0,
  Loose = 1,
  Mixed = 2,
  Tight = 3
};

struct CmResponsibleParty {
  std::string role;                 // Required (e.g. owner, pointOfContact, custodian, originator, publisher)
  std::string organisation_name;
  std::string individual_name;
  std::string position_name;
  std::string party_identifier;
  std::string logo;                 // Note 5: logo alone is NOT sufficient
  std::string phone;                // Note 6: at least one of phone/address/online_resource/contact_instructions
  std::string address;
  std::string online_resource;
  std::string contact_instructions;
};

struct CmGeographicBoundingBox {
  bool has_west{false};
  double west{0.0};   // [-180, 180]
  bool has_east{false};
  double east{0.0};   // [-180, 180]
  bool has_south{false};
  double south{0.0};  // [-90, 90]
  bool has_north{false};
  double north{0.0};  // [-90, 90], south <= north
};

struct CmSpatialResolution {
  bool has_distance_m{false};
  double distance_m{0.0};            // Must be > 0 and finite when present
  bool has_equivalent_scale{false};
  std::int64_t equivalent_scale{0};  // Must be > 0 when present
};

struct CmDataIdentification {
  std::string title;                     // Required
  std::string reference_date;            // Required YYYY-MM-DD (distinct from metadata_date)
  CmDateType reference_date_type{CmDateType::Publication};
  std::string abstract_text;             // Required
  std::string dataset_language;          // Required for dataset/series (3-char ISO 639-2/T, e.g. eng)
  std::string dataset_character_set{"utf8"};
  std::vector<std::string> topic_categories; // 1..* for dataset/series; reject "extraTerrestrial"
  CmGeographicBoundingBox bounding_box;
  std::string geographic_description;
  CmSpatialResolution spatial_resolution;
};

struct CmServiceIdentification {
  std::string service_type;              // Required when resource_scope == Service
  std::string service_type_version;
  CmCouplingType coupling_type{CmCouplingType::Unspecified};
  std::vector<std::string> coupled_resources; // Required when coupling_type is Tight or Mixed
  std::string access_properties;
};

struct CmCompliancyCapabilities {
  int declared_category{0}; // 0 = undeclared; 1..4 = declared S-100 Compliancy Category
  // Category 1 (IHO S-100 object model compliant)
  bool has_feature_catalogue{false};
  bool compliant_spatial_model{false};
  // Category 2 (+ non-standard encoding)
  bool adheres_part11{false};
  bool has_part4_metadata{false};
  bool has_encoding_mapping{false};
  // Category 3 (+ standard Part 10 encoding)
  bool uses_part10_standard_encoding{false};
  // Category 4 (+ IMO harmonized display)
  bool has_portrayal_catalogue{false};
  bool has_cyber_security_scheme{false};
  bool has_test_material{false};
  bool uses_epsg_part6_crs{false};
  // Optional informational indicators for Category 4
  bool has_alerts_catalogue{false};
  bool compliant_interoperability_catalogue{false};
};

struct CmParentRecord {
  bool present{false};
  std::string metadata_identifier;
};

struct CoreMetadataSpec {
  std::string metadata_identifier;        // Required (§4a-5.7.1 / Table 4a-5)
  std::string metadata_date;              // Required YYYY-MM-DD
  CmDateType metadata_date_type{CmDateType::Creation};
  std::string metadata_language{"eng"};
  std::string metadata_character_set{"utf8"};
  CmResourceScope resource_scope{CmResourceScope::Dataset};
  std::string resource_scope_name;        // Required if resource_scope != Dataset (Table 4a-4 note i)
  bool part_of_series{false};
  std::string parent_metadata_id;         // Required if part_of_series == true (§4a-5.7.2)
  CmParentRecord parent_record;
  CmResponsibleParty contact;
  CmDataIdentification identification;
  CmServiceIdentification service;
  CmCompliancyCapabilities compliancy;
};

struct CmDiagnostic {
  std::string code; // MissingMetadataIdentifier, MissingOrInvalidMetadataDate,
                    // MissingResourceScopeName, MissingParentMetadata, ParentMetadataMismatch,
                    // MissingContactRole, InvalidContactIdentity, MissingContactInfo,
                    // MissingIdentificationField, MissingOrInvalidDatasetLanguage,
                    // MissingOrInvalidTopicCategory, MissingGeographicExtent,
                    // IncompleteOrInvalidBoundingBox, PreferBoundingBoxExtent,
                    // InvalidSpatialResolution, MissingServiceType, MissingCoupledResource,
                    // InvalidDeclaredCategory, CompliancyCategoryOverclaimed
  CmIssueSeverity severity{CmIssueSeverity::Invalid};
  std::string subject;
  std::string detail;
};

struct CoreMetadataReport {
  CmVerdict verdict{CmVerdict::Valid};
  std::string metadata_identifier;
  std::string metadata_date;
  CmResourceScope resource_scope{CmResourceScope::Dataset};
  std::string resource_scope_name;
  std::string title;
  std::string reference_date;
  int achieved_category{0}; // 0..4
  int declared_category{0}; // 0..4
  std::string achieved_category_label;
  std::vector<std::string> category4_notes;
  bool has_bounding_box{false};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<CmDiagnostic> diagnostics;
};

int evaluate_s100_compliancy_category(const CmCompliancyCapabilities& caps);
std::string_view s100_compliancy_category_label(int category);

CoreMetadataReport evaluate_s100_metadata(const CoreMetadataSpec& spec);

bool parse_s100_metadata_ini(std::string_view text,
                             CoreMetadataSpec* out,
                             std::string* error = nullptr);
bool load_s100_metadata_file(const std::filesystem::path& path,
                             CoreMetadataSpec* out,
                             std::string* error = nullptr);

std::string format_s100_metadata_text(const CoreMetadataReport& report);

} // namespace s100
