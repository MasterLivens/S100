#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class DqScopeLevel : std::uint8_t {
  Dataset = 1,
  Series = 2,
  Feature = 3,
  FeatureType = 4,
  Attribute = 5,
  AttributeType = 6,
  Tile = 7,
  Model = 8
};

enum class DqCategory : std::uint8_t {
  Completeness = 1,
  LogicalConsistency = 2,
  PositionalAccuracy = 3,
  TemporalAccuracy = 4,
  ThematicAccuracy = 5
};

// All 15 Appendix 4c-C hydrographic quality metadata subclasses
enum class DqElementType : std::uint8_t {
  CompletenessCommission = 1,
  CompletenessOmission = 2,
  ConceptualConsistency = 3,              // accepts DQ_ConceptualConsistancy alias
  DomainConsistency = 4,                  // accepts DQ_DomainConsistancy alias
  FormatConsistency = 5,                  // accepts DQ_FormatConsistancy alias
  TopologicalConsistency = 6,
  AbsoluteExternalPositionalAccuracy = 7,
  RelativeInternalPositionalAccuracy = 8,
  GriddedDataPositionalAccuracy = 9,
  AccuracyOfATimeMeasurement = 10,
  TemporalConsistency = 11,               // accepts DQ_TemporalConsistancy alias
  TemporalValidity = 12,
  ThematicClassificationCorrectness = 13,
  NonQuantitativeAttributeAccuracy = 14,
  QuantitativeAttributeAccuracy = 15
};

enum class DqEvaluationMethodType : std::uint8_t {
  Unspecified = 0,
  DirectInternal = 1,
  DirectExternal = 2,
  Indirect = 3
};

enum class DqThresholdOp : std::uint8_t {
  None = 0,
  LessEqual = 1,    // <=
  Less = 2,         // <
  GreaterEqual = 3, // >=
  Greater = 4       // >
};

enum class DqResultKind : std::uint8_t {
  Conformance = 1,
  Quantitative = 2
};

enum class DqIssueSeverity : std::uint8_t {
  Invalid = 1,        // Structural / cardinality / conditional-mandatory violation
  NonConformant = 2,  // pass == false, quantitative threshold breach, or §4c-3.1 conflict
  Warning = 3         // Non-blocking advisory (e.g. MissingLevelDescription)
};

enum class DqVerdict : std::uint8_t {
  Conformant = 1,
  Warning = 2,
  NonConformant = 3,
  Invalid = 4
};

struct DqScope {
  DqScopeLevel level{DqScopeLevel::Dataset};
  std::string level_description; // Conditionally expected when level != Dataset && level != Series
  std::string extent;            // Optional
};

struct DqProcessStep {
  std::string step_id;
  std::string description; // M [1]
  std::string rationale;
  std::string date_time;   // Optional ISO-8601
  std::string processor;
  std::string source_ref;
};

struct DqSource {
  std::string source_id;
  std::string description;      // C: required if source_extent empty
  std::string source_extent;    // C: required if description empty
  int scale_denominator{0};     // Optional; if has_scale_denominator must be > 0
  bool has_scale_denominator{false};
  std::string reference_system;
  std::string citation;
  std::string source_step_ref;
};

struct DqLineage {
  std::string statement; // C [0..1]
  std::vector<DqProcessStep> process_steps;
  std::vector<DqSource> sources;
};

struct DqResult {
  DqResultKind kind{DqResultKind::Conformance};
  // Conformance fields:
  std::string specification;
  std::string explanation;
  bool pass{true};
  // Quantitative fields:
  std::string value_type;
  std::string value_unit;
  std::vector<double> values;
  std::string error_statistic; // e.g. RMSE, LE90, CE90, CE95, 1Sigma, 2Sigma, 3Sigma
  DqThresholdOp threshold_op{DqThresholdOp::None};
  double threshold{0.0};
};

struct DqElement {
  std::string element_id;
  DqElementType type{DqElementType::CompletenessCommission};
  std::string name_of_measure;
  std::string measure_identification; // IHO_DqMeasure
  std::string measure_description;
  DqEvaluationMethodType evaluation_method_type{DqEvaluationMethodType::Unspecified};
  std::string evaluation_method_description;
  std::string evaluation_procedure;
  std::string date_time;
  std::vector<DqResult> results;      // M [1..2]
};

struct DqRecord {
  std::string record_id;
  std::string parent_id; // Optional §4c-3.2 hierarchy link
  DqScope scope;
  bool has_lineage{false};
  DqLineage lineage;
  std::vector<DqElement> elements;
};

struct DqAuditIssue {
  std::string record_id;
  std::string element_id;
  std::string code;
  DqIssueSeverity severity{DqIssueSeverity::Invalid};
  std::string detail;
};

struct DqElementSummary {
  std::string record_id;
  std::string element_id;
  DqCategory category{DqCategory::Completeness};
  DqElementType type{DqElementType::CompletenessCommission};
  std::string measure_label;
  DqVerdict status{DqVerdict::Conformant};
  std::string result_summary;
};

struct DataQualitySpec {
  std::vector<DqRecord> records;
};

struct DataQualityReport {
  DqVerdict verdict{DqVerdict::Conformant};
  std::size_t total_records{0};
  std::size_t total_elements{0};
  std::size_t lineage_count{0};
  std::size_t conformant_element_count{0};
  std::size_t non_conformant_element_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t non_conformant_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<DqAuditIssue> issues;
  std::vector<DqElementSummary> element_summaries;
};

DqCategory dq_category_of(DqElementType type);
bool parse_dq_element_type(std::string_view name, DqElementType* out);
bool is_valid_iso8601_datetime(std::string_view text);

DataQualityReport evaluate_data_quality(const DataQualitySpec& spec);

bool parse_data_quality_ini(std::string_view text,
                            DataQualitySpec* out,
                            std::string* error = nullptr);
bool load_data_quality_spec(const std::filesystem::path& path,
                            DataQualitySpec* out,
                            std::string* error = nullptr);

std::string format_data_quality_text(const DataQualityReport& report);

}  // namespace s100
