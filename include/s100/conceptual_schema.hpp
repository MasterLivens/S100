#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class CslIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class CslVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class CslPrimitiveType : std::uint8_t {
  Integer = 1,
  PositiveInteger = 2,
  NonNegativeInteger = 3,
  Real = 4,
  Boolean = 5,
  CharacterString = 6,
  Date = 7,
  Time = 8,
  DateTime = 9,
  TruncatedDate = 10
};

enum class CslDerivedType : std::uint8_t {
  Uri = 1,
  Url = 2,
  Urn = 3,
  SupportFileUri = 4
};

// Table 1-3 S100_IntervalType (8 closures)
enum class CslIntervalType : std::uint8_t {
  OpenInterval = 1,      // (l, u)
  GeLtInterval = 2,      // [l, u)
  GtLeInterval = 3,      // (l, u]
  ClosedInterval = 4,    // [l, u]
  GtSemiInterval = 5,    // (l, +inf)
  GeSemiInterval = 6,    // [l, +inf)
  LtSemiInterval = 7,    // (-inf, u)
  LeSemiInterval = 8     // (-inf, u]
};

enum class CslIndeterminatePosition : std::uint8_t {
  Unspecified = 0,
  Before = 1,
  After = 2
};

enum class CslStereotype : std::uint8_t {
  None = 0,
  Interface = 1,
  Type = 2,
  Enumeration = 3,
  MetaClass = 4,
  DataType = 5,
  Codelist = 6
};

enum class CslVisibility : std::uint8_t {
  Public = 1,     // '+'
  Protected = 2,  // '#'
  Private = 3,    // '-'
  Derived = 4     // '/'
};

enum class CslCodelistType : std::uint8_t {
  Unspecified = 0,
  OpenEnumeration = 1,
  ClosedDictionary = 2,
  OpenDictionary = 3
};

enum class CslAssociationKind : std::uint8_t {
  Association = 1,
  Aggregation = 2,
  Composition = 3
};

struct CslMultiplicity {
  int lower{0};
  bool infinite_upper{false};
  int upper{1};
};

struct CslNumericRange {
  std::string id;
  CslIntervalType closure{CslIntervalType::ClosedInterval};
  bool has_lower{false};
  double lower{0.0};
  bool has_upper{false};
  double upper{0.0};
};

struct CslUnitOfMeasure {
  std::string name;       // Required
  std::string definition; // Optional
  std::string symbol;     // Optional
};

struct CslMeasure {
  std::string id;
  std::string kind;       // "Measure" | "Length" | "Angle"
  double value{0.0};
  CslUnitOfMeasure uom;
};

struct CslIndeterminateDate {
  std::string id;
  CslIndeterminatePosition position{CslIndeterminatePosition::Unspecified};
  std::string value;      // Must be valid S100_TruncatedDate
};

struct CslTmInstant {
  std::string id;
  std::string date;       // Optional S100_TruncatedDate
  std::string time;       // Optional Time
  std::string date_time;  // Optional DateTime
};

struct CslTmPeriod {
  std::string id;
  CslIntervalType closure{CslIntervalType::ClosedInterval};
  bool has_begin{false};
  CslTmInstant begin;
  bool has_end{false};
  CslTmInstant end;
};

struct CslValueSample {
  std::string id;
  bool is_derived{false};
  CslPrimitiveType primitive_type{CslPrimitiveType::CharacterString};
  CslDerivedType derived_type{CslDerivedType::Uri};
  std::string literal;
};

struct CslAttributeDef {
  std::string name;
  std::string type_name;  // Required (no default type in S-100 UML Profile)
  CslVisibility visibility{CslVisibility::Public};
  bool is_derived{false};
  bool is_read_only{false};
  bool is_ordered{false};
  std::string initial_value;
  CslMultiplicity multiplicity;
};

struct CslClassDef {
  std::string name;
  CslStereotype stereotype{CslStereotype::Type};
  std::vector<std::string> super_classes;
  bool has_operations{false};
  std::vector<CslAttributeDef> attributes;
  // For <<Enumeration>> / <<Codelist>>:
  std::vector<std::string> literals;
  CslCodelistType codelist_type{CslCodelistType::Unspecified};
  std::string codelist_uri;
};

struct CslAssociationEnd {
  std::string class_name;
  std::string role_name;
  CslMultiplicity multiplicity;
  bool is_container{false};
};

struct CslAssociationDef {
  std::string name;
  CslAssociationKind kind{CslAssociationKind::Association};
  bool has_direction{false};
  std::vector<CslAssociationEnd> ends; // Typically 2; >2 triggers NaryAssociationWarning
};

struct ConceptualSchemaSpec {
  std::string package_name;
  std::string version;
  std::vector<CslValueSample> value_samples;
  std::vector<CslNumericRange> ranges;
  std::vector<CslMeasure> measures;
  std::vector<CslIndeterminateDate> indeterminate_dates;
  std::vector<CslTmInstant> instants;
  std::vector<CslTmPeriod> periods;
  std::vector<CslClassDef> classes;
  std::vector<CslAssociationDef> associations;
};

struct CslDiagnostic {
  std::string code; // MissingPackageIdentity, InvalidPrimitiveLiteral, InvalidDerivedLiteral,
                    // InvalidNumericRange, InvalidMeasure, InvalidIndeterminateDate,
                    // InvalidTmInstant, InvalidTmPeriod, ClassHasOperations,
                    // MultipleInheritanceWarning, NonPublicAttributeWarning,
                    // MissingAttributeType, DuplicateAttributeName, ReadOnlyMissingInitialValue,
                    // OrderedMultiplicityInvalid, InvalidMultiplicity,
                    // InvalidEnumerationLiterals, InvalidCodelistProfile,
                    // InvalidAssociationProfile, NaryAssociationWarning
  CslIssueSeverity severity{CslIssueSeverity::Invalid};
  std::string clause; // e.g. "1-4.3", "1-4.4", "1-4.5.2", "1-4.5.3.4", "1-4.6", "1-4.8", "1-4.9"
  std::string subject;
  std::string detail;
};

struct ConceptualSchemaReport {
  CslVerdict verdict{CslVerdict::Valid};
  std::string package_name;
  std::string version;
  std::size_t sample_count{0};
  std::size_t range_count{0};
  std::size_t measure_count{0};
  std::size_t temporal_count{0};
  std::size_t class_count{0};
  std::size_t association_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<CslDiagnostic> diagnostics;
};

bool validate_csl_primitive(CslPrimitiveType type,
                            std::string_view value,
                            std::string* reason = nullptr);
bool validate_csl_derived(CslDerivedType type,
                          std::string_view value,
                          std::string* reason = nullptr);
bool resolve_support_file_uri(std::string_view file_uri,
                              std::string* out_relative_path);
bool interval_contains(const CslNumericRange& range, double x);

ConceptualSchemaReport evaluate_conceptual_schema(const ConceptualSchemaSpec& spec);

bool parse_conceptual_schema_ini(std::string_view text,
                                 ConceptualSchemaSpec* out,
                                 std::string* error = nullptr);
bool load_conceptual_schema_file(const std::filesystem::path& path,
                                 ConceptualSchemaSpec* out,
                                 std::string* error = nullptr);

std::string format_conceptual_schema_text(const ConceptualSchemaReport& report);

} // namespace s100
