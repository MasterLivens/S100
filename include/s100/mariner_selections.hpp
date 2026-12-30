#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class MsIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class MsVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class MsBoundaryStyle : std::uint8_t {
  Unknown = 0,
  Plain = 1,
  Symbolized = 2,
  Conflicting = 3  // Both plain and symbolized enabled simultaneously -> Invalid
};

enum class MsFeatureKind : std::uint8_t {
  PointSymbol = 1,   // S-164 §3.3.1 (S-98 C-7.2.3)
  AreaBoundary = 2   // S-164 §3.3.2 (S-98 C-7.2.5)
};

enum class MsPortrayalMode : std::uint8_t {
  Unspecified = 0,
  PaperChartPoint = 1,
  SimplifiedPoint = 2,
  PlainBoundary = 3,
  SymbolizedBoundary = 4
};

struct MsInspectionEntry {
  std::string entry_id;          // Required non-empty, unique
  std::string case_name;         // e.g. "SimplifiedSymbolsFalse", "PlainBoundaries"
  std::string cell_id;           // e.g. "101AA00X0001.000"
  MsFeatureKind feature_kind{MsFeatureKind::PointSymbol};
  double lat_deg{0.0};
  double lon_deg{0.0};
  int display_scale{10000};      // > 0 (10000 for §3.3.1, 5000 for §3.3.2)
  bool simplified_points{false}; // Orthogonal to boundary_style
  MsBoundaryStyle boundary_style{MsBoundaryStyle::Symbolized};
  bool all_text_groups_selected{false};
  // When Unspecified, evaluator resolves observed_mode = expected_mode;
  // when explicitly set and != expected_mode, emits SelectionModeMismatch Invalid.
  MsPortrayalMode observed_mode{MsPortrayalMode::Unspecified};
};

struct MsScenario {
  std::string scenario_name;
  std::string display_category{"Other"}; // S-164 common setup: Other
  double safety_contour_m{10.0};         // S-164 common setup: 10 m
  double safety_depth_m{10.0};           // S-164 common setup: 10 m
  std::vector<MsInspectionEntry> entries;
};

struct MsEntryResult {
  std::string entry_id;
  std::string case_name;
  std::string cell_id;
  MsFeatureKind feature_kind{MsFeatureKind::PointSymbol};
  double lat_deg{0.0};
  double lon_deg{0.0};
  int display_scale{0};
  bool simplified_points{false};
  MsBoundaryStyle boundary_style{MsBoundaryStyle::Unknown};
  bool all_text_groups_selected{false};
  MsPortrayalMode expected_mode{MsPortrayalMode::Unspecified};
  MsPortrayalMode effective_mode{MsPortrayalMode::Unspecified};
  bool matched{false};
};

struct MsValidationIssue {
  MsIssueSeverity severity{MsIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct MarinerSelectionsReport {
  MsVerdict verdict{MsVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  std::string display_category;
  double safety_contour_m{0.0};
  double safety_depth_m{0.0};
  int entry_count{0};
  int point_entry_count{0};
  int boundary_entry_count{0};
  int simplified_point_count{0};
  int plain_boundary_count{0};
  int mismatch_count{0};
  std::vector<MsEntryResult> results;
  std::vector<MsValidationIssue> issues;
};

const char* ms_verdict_name(MsVerdict v);
const char* ms_boundary_style_name(MsBoundaryStyle s);
const char* ms_feature_kind_name(MsFeatureKind k);
const char* ms_portrayal_mode_name(MsPortrayalMode m);

MsPortrayalMode resolve_expected_mariner_mode(MsFeatureKind kind,
                                              bool simplified_points,
                                              MsBoundaryStyle boundary_style);
MsScenario builtin_s164_mariner_selections_scenario();
MarinerSelectionsReport evaluate_mariner_selections(const MsScenario& scenario);
bool parse_mariner_selections_ini(std::string_view text, MsScenario& out, std::string& error);
bool load_mariner_selections_file(const std::string& path, MsScenario& out, std::string& error);
std::string format_mariner_selections_summary(const MarinerSelectionsReport& report);

}  // namespace s100
