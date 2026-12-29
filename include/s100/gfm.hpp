#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace s100 {

enum class GfmIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class GfmVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class GfmAttributeKind : std::uint8_t {
  Simple = 1,
  Complex = 2,
  Spatial = 3
};

enum class GfmMaskIndicator : std::uint8_t {
  Unspecified = 0,
  Truncated = 1,
  Suppressed = 2,
  InvalidValue = 3
};

enum class GfmAssociationKind : std::uint8_t {
  FeatureAssociation = 1,
  InformationAssociation = 2
};

enum class GfmCodelistType : std::uint8_t {
  OpenEnumeration = 1,
  ClosedDictionary = 2,
  OpenDictionary = 3
};

struct GfmMultiplicity {
  int lower{0};
  bool unbounded{false};
  int upper{1};
};

struct GfmMaskReference {
  std::string spatial_ref;
  GfmMaskIndicator mask_indicator{GfmMaskIndicator::Unspecified};
  std::string raw_indicator;
};

struct GfmSpatialAttribute {
  std::string geometry_ref;                   // Required (GM_Object)
  std::vector<std::string> component_refs;    // Valid constituent spatialRef targets
  bool has_scale_minimum{false};
  std::int64_t scale_minimum{0};              // > 0
  bool has_scale_maximum{false};
  std::int64_t scale_maximum{0};              // > 0; scale_minimum >= scale_maximum when both present
  std::vector<GfmMaskReference> mask_references;
};

struct GfmAttributeDef {
  std::string name;
  std::string definition;
  GfmAttributeKind kind{GfmAttributeKind::Simple};
  std::string value_type;                     // e.g. text, integer, real, boolean, URN, codelist:<name>
  std::string codelist_name;
  GfmMultiplicity multiplicity;
  std::vector<std::string> sub_attributes;    // For Complex: >= 1, acyclic
  GfmSpatialAttribute spatial;                // For Spatial
};

struct GfmCodelistDef {
  std::string name;
  GfmCodelistType type{GfmCodelistType::OpenEnumeration};
  std::string uri;                            // Required (http:// | https:// | urn:) for closed/open dictionary
  std::vector<std::string> values;
};

struct GfmNamedTypeDef {
  std::string name;
  std::string definition;
  bool is_abstract{false};
  std::string super_type;                     // 0..1, same metaclass, acyclic
  std::vector<std::string> attributes;
  bool co_identified{false};                  // §3-10.1 requires interoperabilityIdentifier (URN)
};

struct GfmAssociationDef {
  std::string name;
  std::string definition;
  GfmAssociationKind kind{GfmAssociationKind::FeatureAssociation};
  std::string source_type;
  std::string source_role;
  GfmMultiplicity source_multiplicity;
  std::string target_type;
  std::string target_role;
  GfmMultiplicity target_multiplicity;
  std::vector<std::string> attributes;
};

struct GfmConstraintDef {
  std::string name;
  std::string target_type;                    // Must resolve to FeatureType or InformationType
  std::string description;                    // Required non-empty
};

struct GfmInstanceSample {
  std::string id;
  std::string type_name;                      // Must exist and !is_abstract
  bool co_identified{false};
  std::string interoperability_identifier;    // Valid MRN URN when co_identified or non-empty
  std::vector<std::pair<std::string, std::string>> codelist_values; // (codelist_name, value)
};

struct GfmSchemaSpec {
  std::string schema_name;                    // Required (§3-6.2.3)
  std::string version;                        // Required (§3-6.2.3)
  std::string namespace_prefix;
  bool co_identified{false};
  std::vector<GfmAttributeDef> attributes;
  std::vector<GfmCodelistDef> codelists;
  std::vector<GfmNamedTypeDef> feature_types;
  std::vector<GfmNamedTypeDef> info_types;
  std::vector<GfmAssociationDef> associations;
  std::vector<GfmConstraintDef> constraints;
  std::vector<GfmInstanceSample> instances;
};

struct GfmDiagnostic {
  std::string code; // MissingSchemaIdentity, DuplicateNamedType, MissingDefinition,
                    // InvalidInheritance, InvalidInformationType, InvalidAttributeReference,
                    // InvalidComplexAttribute, InvalidMultiplicity, InvalidSpatialAttribute,
                    // InvalidMaskReference, SpatialAttributePartialImplWarning,
                    // InvalidAssociation, InvalidCodelistDefinition, InvalidCodelistValue,
                    // InvalidConstraint, AbstractTypeInstantiated, InvalidMrnUrn,
                    // MissingInteroperabilityIdentifier
  GfmIssueSeverity severity{GfmIssueSeverity::Invalid};
  std::string clause;  // e.g. "3-5.2.4", "3-5.3.5", "3-6.7", "3-10", "3-10.1"
  std::string subject;
  std::string detail;
};

struct GfmReport {
  GfmVerdict verdict{GfmVerdict::Valid};
  std::string schema_name;
  std::string version;
  std::size_t feature_type_count{0};
  std::size_t info_type_count{0};
  std::size_t attribute_count{0};
  std::size_t codelist_count{0};
  std::size_t association_count{0};
  std::size_t constraint_count{0};
  std::size_t instance_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<GfmDiagnostic> diagnostics;
};

bool is_valid_gfm_other_encoding(std::string_view value);
bool is_valid_mrn_urn(std::string_view value);

GfmReport evaluate_gfm_schema(const GfmSchemaSpec& spec);

bool parse_gfm_ini(std::string_view text,
                   GfmSchemaSpec* out,
                   std::string* error = nullptr);
bool load_gfm_file(const std::filesystem::path& path,
                   GfmSchemaSpec* out,
                   std::string* error = nullptr);

std::string format_gfm_text(const GfmReport& report);

} // namespace s100
