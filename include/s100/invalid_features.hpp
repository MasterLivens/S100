#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

inline constexpr const char* kQuesmrk1Symbol = "SY(QUESMRK1)";

enum class IfIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class IfVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class IfGeometryType : std::uint8_t {
  Point = 1,
  Line = 2,
  Area = 3
};

enum class IfFallbackMode : std::uint8_t {
  Normal = 1,
  BasePlusQuesmrk1 = 2,
  Quesmrk1Only = 3
};

// Known Feature Catalogue entry used to evaluate dataset features
struct IfFeatureSchema {
  std::string feature_code;
  std::vector<std::string> known_attributes;
  std::vector<std::string> mandatory_attributes; // Missing/empty triggers BasePlusQuesmrk1
};

struct IfAttributeEntry {
  std::string code;
  bool has_value{true};
  std::string value; // Empty when has_value == false -> reported as "has no value"
};

struct IfDatasetFeature {
  std::string feature_id;     // Required non-empty, unique
  std::string feature_code;   // Empty or not in schemas -> unrecognised
  IfGeometryType geometry_type{IfGeometryType::Point};
  double lat_deg{0.0};        // [-90.0, 90.0]
  double lon_deg{0.0};        // [-180.0, 180.0]
  std::vector<IfAttributeEntry> attributes;
  bool selected{false};       // Selection-gated Pick Report visibility (§3.2.2)

  // Conformance audit flags (default false; true models non-compliant runtime defects)
  bool dropped_by_renderer{false};
  bool omits_quesmrk1_fallback{false};
  bool pick_shown_while_unselected{false};
  bool pick_retained_after_deselect{false};
};

struct IfDataset {
  std::string dataset_name;
  std::vector<IfFeatureSchema> schemas;
  std::vector<IfDatasetFeature> features;
};

struct IfPickReportEntry {
  bool visible{false};
  std::string display_class; // "unknown feature" when unrecognised with 0 attrs
  double lat_deg{0.0};
  double lon_deg{0.0};
  std::vector<std::string> known_attribute_lines;
  std::vector<std::string> unknown_attribute_lines;
  std::vector<std::string> missing_mandatory_lines;
};

struct IfFeatureEvaluation {
  std::string feature_id;
  std::string feature_code;
  IfGeometryType geometry_type{IfGeometryType::Point};
  bool recognised{false};
  IfFallbackMode fallback_mode{IfFallbackMode::Normal};
  std::string fallback_symbol; // "" or "SY(QUESMRK1)"
  int known_attr_count{0};
  int unknown_attr_count{0};
  int missing_mandatory_count{0};
  IfPickReportEntry pick_report;
};

struct IfValidationIssue {
  IfIssueSeverity severity{IfIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct InvalidFeaturesReport {
  IfVerdict verdict{IfVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  int total_features{0};
  int unrecognised_count{0};
  int quesmrk1_fallback_count{0};
  int unknown_attr_feature_count{0};
  int selected_pick_count{0};
  std::string dataset_name;
  std::vector<IfFeatureEvaluation> evaluations;
  std::vector<IfValidationIssue> issues;
};

const char* if_verdict_name(IfVerdict v);
const char* if_geometry_type_name(IfGeometryType g);
const char* if_fallback_mode_name(IfFallbackMode m);

IfDataset builtin_s164_invalid_features_dataset();
InvalidFeaturesReport evaluate_invalid_features(const IfDataset& dataset);
bool parse_invalid_features_ini(std::string_view text, IfDataset& out, std::string& error);
bool load_invalid_features_file(const std::string& path, IfDataset& out, std::string& error);
std::string format_invalid_features_summary(const InvalidFeaturesReport& report);

} // namespace s100
