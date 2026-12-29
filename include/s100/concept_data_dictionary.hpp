#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class CdIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class CdVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

// §2a-4.2.5 S100_CD_FeatureUseType (4 literals)
enum class CdFeatureUseType : std::uint8_t {
  Geographic = 1,
  Meta = 2,
  Cartographic = 3,
  Theme = 4
};

// §2a-4.2.8 S100_CD_QuantitySpecification (16 literals)
enum class CdQuantitySpecification : std::uint8_t {
  None = 0,
  AngularVelocity = 1,
  Area = 2,
  Density = 3,
  Duration = 4,
  Frequency = 5,
  Length = 6,
  Mass = 7,
  PlaneAngle = 8,
  Power = 9,
  Pressure = 10,
  Salinity = 11,
  Speed = 12,
  Temperature = 13,
  Volume = 14,
  Weight = 15,
  OtherQuantity = 16
};

// §2a-4.2.9 S100_CD_AttributeValueType (13 literals)
enum class CdAttributeValueType : std::uint8_t {
  Boolean = 1,
  Enumeration = 2,
  Integer = 3,
  Real = 4,
  Text = 5,
  Date = 6,
  Time = 7,
  DateTime = 8,
  Uri = 9,
  Url = 10,
  Urn = 11,
  S100CodeList = 12,
  S100TruncatedDate = 13
};

// §2a-4.2.15 S100_Concept (stateless concept in Concept Register)
struct CdConcept {
  int item_identifier{0}; // Required > 0, unique in Concept Register
  std::string name;       // Required
  std::string definition; // Required
  std::string camel_case; // Required, valid camelCase, unique
  std::string item_status{"valid"};
  std::string remarks;
};

// §2a-4.2.10 S100_CD_AttributeConstraints
struct CdAttributeConstraints {
  bool has_string_length{false};
  int string_length{0};             // > 0, valid only for Text
  std::string text_pattern;         // non-empty valid only for Text
  bool has_range{false};
  bool has_range_lower{false};
  double range_lower{0.0};
  bool has_range_upper{false};
  double range_upper{0.0};
  std::string range_closure{"closedInterval"}; // valid only for Integer / Real
  bool has_precision{false};
  int precision{0}; // >= 0, valid only for Real
};

// §2a-4.2.7 S100_CD_SimpleAttribute
struct CdSimpleAttribute {
  int item_identifier{0};
  std::string name;
  std::string definition;
  std::string camel_case;   // Mandatory (NOTE §2a-4.2.6)
  int concept_reference{0}; // Must resolve to CdConcept
  CdAttributeValueType value_type{CdAttributeValueType::Text};
  CdQuantitySpecification quantity_spec{CdQuantitySpecification::None};
  CdAttributeConstraints constraints;
  std::string dictionary_reference; // S100_RE_Reference namespace URI (for S100_CodeList XOR)
};

// §2a-4.2.12 S100_CD_AttributeUsage
struct CdAttributeUsage {
  std::string sub_attribute_camel_case; // Must resolve to SimpleAttribute or ComplexAttribute
  int lower{0};                         // >= 0
  bool unbounded{false};
  int upper{1};                         // >= lower when !unbounded
  bool sequential{false};               // Applicable only when unbounded || upper > 1
};

// §2a-4.2.11 S100_CD_ComplexAttribute
struct CdComplexAttribute {
  int item_identifier{0};
  std::string name;
  std::string definition;
  std::string camel_case;                       // Mandatory (NOTE §2a-4.2.6)
  int concept_reference{0};                     // Must resolve to CdConcept
  std::vector<CdAttributeUsage> sub_attributes; // 1..*, unique, acyclic
};

// §2a-4.2.13 S100_CD_EnumeratedValue
struct CdEnumeratedValue {
  int item_identifier{0};
  std::string name;
  std::string definition;
  int numeric_code{0};              // Required PositiveInteger (> 0), unique per attribute
  std::string associated_attribute; // camelCase of SimpleAttribute (Enumeration or S100_CodeList)
  int concept_reference{0};         // Must resolve to CdConcept
};

// §2a-4.2.4 S100_CD_Feature
struct CdFeature {
  int item_identifier{0};
  std::string name;
  std::string definition;
  std::string camel_case; // Mandatory (NOTE §2a-4.2.4)
  CdFeatureUseType feature_use_type{CdFeatureUseType::Geographic};
  std::vector<std::string> distinctions; // Other CdFeature camelCase (no self-ref)
  int concept_reference{0};              // Must resolve to CdConcept
};

// §2a-4.2.14 S100_CD_Information
struct CdInformation {
  int item_identifier{0};
  std::string name;
  std::string definition;
  std::string camel_case;                // Mandatory (NOTE §2a-4.2.14)
  std::vector<std::string> distinctions; // Other CdInformation camelCase (no self-ref)
  int concept_reference{0};              // Must resolve to CdConcept
};

struct ConceptDataDictionarySpec {
  std::string register_name;
  std::string version;
  std::vector<CdConcept> concepts;
  std::vector<CdFeature> features;
  std::vector<CdInformation> informations;
  std::vector<CdSimpleAttribute> simple_attributes;
  std::vector<CdComplexAttribute> complex_attributes;
  std::vector<CdEnumeratedValue> enumerated_values;
};

struct CdDiagnostic {
  std::string code;
  CdIssueSeverity severity{CdIssueSeverity::Invalid};
  std::string clause;
  std::string subject;
  std::string detail;
};

struct ConceptDataDictionaryReport {
  CdVerdict verdict{CdVerdict::Valid};
  std::string register_name;
  std::string version;
  std::size_t concept_count{0};
  std::size_t feature_count{0};
  std::size_t information_count{0};
  std::size_t simple_attribute_count{0};
  std::size_t complex_attribute_count{0};
  std::size_t enumerated_value_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<CdDiagnostic> diagnostics;
};

ConceptDataDictionaryReport evaluate_concept_data_dictionary(const ConceptDataDictionarySpec& spec);

bool parse_concept_data_dictionary_ini(std::string_view text,
                                       ConceptDataDictionarySpec* out,
                                       std::string* error = nullptr);
bool load_concept_data_dictionary_file(const std::filesystem::path& path,
                                       ConceptDataDictionarySpec* out,
                                       std::string* error = nullptr);

std::string format_concept_data_dictionary_text(const ConceptDataDictionaryReport& report);

} // namespace s100
