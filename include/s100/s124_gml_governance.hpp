#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class S2gIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class S2gVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class S2gDatasetType : std::uint8_t {
  NewWarning = 1,
  Cancellation = 2,
  ReIssue = 3,
  InForceBulletin = 4,
  TextOnlyNoPosition = 5
};
enum class S2gWarningType : std::uint8_t {
  Navarea = 1,
  SubArea = 2,
  Coastal = 3,
  Local = 4,
  InForceBulletin = 5
};
enum class S2gGeometryKind : std::uint8_t {
  Point = 1,
  MultiPoint = 2,
  Curve = 3,
  CompositeCurve = 4,
  Surface = 5,
  MultiSurface = 6,
  AreaAffected = 7
};
enum class S2gReferenceCategory : std::uint8_t {
  Cancellation = 1,
  InForce = 2,
  Supplementary = 3
};

struct S2gDatasetPreambleCheck {
  std::string check_id;
  std::string dataset_id;
  S2gDatasetType dataset_type{S2gDatasetType::NewWarning};
  int preamble_count{1};                  // Must be exactly 1 (§9.1.2)
  std::string agency_responsible;         // Non-empty
  std::string name_of_series;             // Non-empty
  std::string warning_identifier;         // Non-empty
  int warning_number{1};                  // > 0
  int year{2025};                         // >= 1900 && <= 2100
  S2gWarningType warning_type{S2gWarningType::Navarea};
  std::string navwarn_type_general;       // Non-empty for warning datasets
  std::string navwarn_type_details;       // Must be compatible with general when non-empty
  std::string publication_time;           // YYYY-MM-DDTHH:MM:SSZ
  std::string fixed_date_start;           // Optional YYYYMMDD
  std::string fixed_date_end;             // Optional YYYYMMDD (>= start when both set)
  std::string cancellation_date;          // Required YYYYMMDD for Cancellation
  bool has_text_placement{false};         // Forbidden (Invalid) for InForceBulletin
  bool cancels_previous_bulletin{true};   // Required true for InForceBulletin
  bool text_body_non_empty{true};         // Required true for TextOnlyNoPosition
};

struct S2gGeometryCheck {
  std::string check_id;
  std::string dataset_id;
  S2gGeometryKind kind{S2gGeometryKind::Point};
  int vertex_count{1};                    // Point/MultiPoint >= 1; Curve/CompositeCurve >= 2; Surface/MultiSurface/AreaAffected >= 4
  double min_lat{-10.0};                  // [-90, 90]
  double max_lat{10.0};                   // >= min_lat, [-90, 90]
  double min_lon{-10.0};                  // [-180, 180]
  double max_lon{10.0};                   // >= min_lon, [-180, 180]
  bool ring_closed{true};                 // Required true for Surface/MultiSurface/AreaAffected
  bool non_degenerate{true};              // Required true (non-zero length/area)
  bool has_interior_hole{false};
  bool crosses_antimeridian_unsplit{false}; // If true => Invalid (must be split into E/W parts)
  bool antimeridian_split_clean{false};   // Informational: split cleanly into E/W parts
};

struct S2gMultilingualRefCheck {
  std::string check_id;
  std::string dataset_id;
  std::string source_warning_id;
  S2gWarningType warning_type{S2gWarningType::Navarea};
  std::vector<std::string> language_codes;// ISO 639-2/3 3-letter lowercase codes (e.g. "eng", "fra", "zho")
  bool all_texts_non_empty{true};
  bool has_reference{false};
  S2gReferenceCategory reference_category{S2gReferenceCategory::Cancellation};
  std::string target_warning_id;
  bool target_exists_in_collection{true};
};

struct S2gScenario {
  std::string scenario_name;
  std::vector<S2gDatasetPreambleCheck> preamble_checks;
  std::vector<S2gGeometryCheck> geometry_checks;
  std::vector<S2gMultilingualRefCheck> multilingual_ref_checks;
};

struct S2gValidationIssue {
  S2gIssueSeverity severity{S2gIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct S124GmlGovernanceReport {
  S2gVerdict verdict{S2gVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int preamble_check_count{0};
  int geometry_check_count{0};
  int multilingual_ref_check_count{0};
  int missing_english_navarea_count{0};
  int dangling_reference_count{0};
  int antimeridian_split_count{0};
  std::vector<S2gValidationIssue> issues;
};

const char* s2g_verdict_name(S2gVerdict v);
const char* s2g_dataset_type_name(S2gDatasetType t);
const char* s2g_warning_type_name(S2gWarningType w);
const char* s2g_geometry_kind_name(S2gGeometryKind g);
const char* s2g_reference_category_name(S2gReferenceCategory c);
S2gScenario builtin_s124_gml_governance_scenario();
S124GmlGovernanceReport evaluate_s124_gml_governance(const S2gScenario& scenario);
bool parse_s124_gml_governance_ini(std::string_view text, S2gScenario& out, std::string& error);
bool load_s124_gml_governance_file(const std::string& path, S2gScenario& out, std::string& error);
std::string format_s124_gml_governance_summary(const S124GmlGovernanceReport& report);

} // namespace s100
