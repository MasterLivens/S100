#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class SnpIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class SnpVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

enum class SnpCaseKind : std::uint8_t {
  OverscaleIndication = 1,  // §3.9.1
  LargerScaleData = 2,      // §3.9.2
  ScaleBoundary = 3,        // §3.9.3
  DifferentScaleFill = 4,   // §3.9.4 DifferentScale1
  OverlappingData = 5,      // §3.9.4 OverlappingData
  ScaleMinimum = 6          // §3.9.7 / §3.4.7
};

enum class SnpBoundaryStyle : std::uint8_t {
  None = 0,
  SolidChgrd = 1,   // LS(SOLD,1,CHGRD)
  Sclbdy51 = 2,     // LC(SCLBDY51)
  InvalidStyle = 3
};

struct SnpScaminFeature {
  std::string feature_id;     // Required non-empty, unique
  std::string case_id;        // Must reference an SnpCase
  int scale_minimum{0};       // >= 0 (0 = no SCAMIN)
  bool observed_supplied{false};
  bool observed_visible{true};
};

struct SnpCase {
  std::string case_id;                 // Required non-empty, unique
  std::string case_name;               // e.g. "OverscaleIndication1", "OverlappingData", "ScaleMinimum_200k"
  SnpCaseKind kind{SnpCaseKind::OverscaleIndication};
  std::string cell_id;                 // Primary cell ID
  int display_scale_den{20000};        // > 0
  int max_display_scale_den{25000};    // > 0
  int largest_available_scale_den{0};  // Optional > 0; if < max_display_scale_den -> larger-scale available
  bool chart_scale_boundaries{false};
  bool has_adjacent_different_scale{false};
  SnpBoundaryStyle boundary_style{SnpBoundaryStyle::None};
  bool smaller_scale_fill_complete{true};
  bool is_same_scale_overlap{false};
  int displayed_overlap_cell_count{1};  // Must be == 1 when is_same_scale_overlap
  bool scale_minimum_enabled{true};
  // Observed indications (default true so clean reference cases pass unless explicitly negated)
  bool observed_overscale_indication{true};
  bool observed_overscale_pattern{true};
  double observed_overscale_factor{-1.0};  // < 0 means auto-resolved
  bool observed_larger_scale_indication{true};
  bool observed_overlap_indication{true};
};

struct SnpScenario {
  std::string scenario_name;
  std::vector<SnpCase> cases;
  std::vector<SnpScaminFeature> features;
};

struct SnpCaseResult {
  std::string case_id;
  std::string case_name;
  SnpCaseKind kind{SnpCaseKind::OverscaleIndication};
  std::string cell_id;
  int display_scale_den{0};
  int max_display_scale_den{0};
  bool overscaled{false};
  double overscale_factor{1.0};
  bool overscale_pattern_required{false};
  bool larger_scale_available{false};
  bool scale_boundary_required{false};
  bool overlap_indication_required{false};
  int visible_feature_count{0};
  int suppressed_feature_count{0};
};

struct SnpValidationIssue {
  SnpIssueSeverity severity{SnpIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct ScaleNavPurposeReport {
  SnpVerdict verdict{SnpVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int case_count{0};
  int overscale_case_count{0};
  int larger_scale_case_count{0};
  int overlap_case_count{0};
  int visible_scamin_feature_count{0};
  int suppressed_scamin_feature_count{0};
  std::vector<SnpCaseResult> results;
  std::vector<SnpValidationIssue> issues;
};

const char* snp_verdict_name(SnpVerdict v);
const char* snp_case_kind_name(SnpCaseKind k);
const char* snp_boundary_style_name(SnpBoundaryStyle s);

double compute_overscale_factor_1dp(int max_display_scale_den, int display_scale_den);
bool resolve_scamin_feature_visible(bool scale_minimum_enabled,
                                    int display_scale_den,
                                    int scale_minimum);
SnpScenario builtin_s164_scale_nav_purpose_scenario();
ScaleNavPurposeReport evaluate_scale_nav_purpose(const SnpScenario& scenario);
bool parse_scale_nav_purpose_ini(std::string_view text, SnpScenario& out, std::string& error);
bool load_scale_nav_purpose_file(const std::string& path, SnpScenario& out, std::string& error);
std::string format_scale_nav_purpose_summary(const ScaleNavPurposeReport& report);

}  // namespace s100
