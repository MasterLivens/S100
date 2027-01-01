#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class S1pIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class S1pVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

struct S1pDatasetMetaCheck {
  std::string check_id;
  std::string dataset_id;
  int purpose{1};                        // S100_Purpose: 1..5 (1=newDataset,2=newEdition,3=update,4=reissue,5=cancellation)
  std::uint64_t size_bytes{0};           // Non-update <= 10485760 (10 MB); update <= 204800 (200 KB), > 51200 (50 KB) => Warning
  bool has_temporal_extent{false};
  std::string time_instant_begin;        // ISO-8601 UTC; when has_temporal_extent, at least one of begin/end non-empty
  std::string time_instant_end;          // If both non-empty, time_instant_begin <= time_instant_end
};

struct S1pDataCoverageCheck {
  std::string check_id;
  std::string dataset_id;
  std::string coverage_id;
  std::string region_id;                 // Geographic region grouping for cross-dataset scale overlap/gap checks
  int maximum_display_scale{0};          // > 0
  int optimum_display_scale{0};          // > 0; must satisfy maximum <= optimum
  int minimum_display_scale{0};          // 0 (NULL) or one of the 14 S-101 discrete scales; if > 0, optimum <= minimum
  int drawing_index{0};                  // Optional (0 = unset); consistent across DataCoverage in same dataset
  int dataset_optimum_display_scale{0};  // Must equal min(optimum_display_scale) across DataCoverage in same dataset
  bool larger_scale_available{false};    // Larger-scale dataset available at own-ship position
};

struct S1pGeometrySkinCheck {
  std::string check_id;
  std::string dataset_id;
  std::string feature_class;             // Group 1 Skin of the Earth: DepthArea, DredgedArea, LandArea, UnsurveyedArea, DockArea, LockBasin
  bool is_group1_skin{true};
  bool curve_endpoints_valid{true};
  bool curve_self_intersecting{false};
  bool exterior_ring_closed{true};
  bool interior_holes_contained{true};
  bool interior_holes_disjoint{true};
  bool skin_has_uncovered_gap{false};
  bool skin_has_group1_overlap{false};
};

struct S1pScenario {
  std::string scenario_name;
  int msvs_scale{22000};                 // Mariner Selected Viewing Scale denominator (> 0)
  std::vector<S1pDatasetMetaCheck> dataset_checks;
  std::vector<S1pDataCoverageCheck> coverage_checks;
  std::vector<S1pGeometrySkinCheck> geometry_checks;
};

struct S1pValidationIssue {
  S1pIssueSeverity severity{S1pIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct S101PsGovernanceReport {
  S1pVerdict verdict{S1pVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int msvs_scale{0};
  int dataset_check_count{0};
  int coverage_check_count{0};
  int geometry_check_count{0};
  int overscale_count{0};
  int severe_overscale_count{0};
  int larger_scale_available_count{0};
  int update_size_warning_count{0};
  int scale_gap_warning_count{0};
  int overscale_warning_count{0};
  std::vector<S1pValidationIssue> issues;
};

const char* s1p_verdict_name(S1pVerdict v);
bool s1p_is_valid_minimum_display_scale(int scale);
bool s1p_is_group1_skin_feature_class(std::string_view feature_class);
S1pScenario builtin_s101_ps_governance_scenario();
S101PsGovernanceReport evaluate_s101_ps_governance(const S1pScenario& scenario);
bool parse_s101_ps_governance_ini(std::string_view text, S1pScenario& out, std::string& error);
bool load_s101_ps_governance_file(const std::string& path, S1pScenario& out, std::string& error);
std::string format_s101_ps_governance_summary(const S101PsGovernanceReport& report);

}  // namespace s100
