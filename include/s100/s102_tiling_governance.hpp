#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class S2tIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class S2tVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

struct S2tCoverageInstanceCheck {
  std::string check_id;
  std::string dataset_id;
  std::string product_specification;      // Must be "INT.IHO.S-102.3.0"
  int instance_index{1};                  // BathymetryCoverage.XX >= 1
  std::string horizontal_crs;             // Non-empty (e.g. "EPSG:4326")
  int vertical_datum{12};                 // Valid S-100 vertical datum: 1..30 or 44
  bool positive_down_depth{true};         // Must be true (elevation positive-up rejected)
  double min_depth_m{0.0};
  double max_depth_m{20.0};               // Must satisfy min_depth_m <= max_depth_m
  bool has_uncertainty_band{true};
  bool uncertainty_all_nodata{false};     // Missing or all-nodata => Warning
  double min_uncertainty_m{0.1};          // >= 0.0 or fill -1.0 (negative non-fill => Invalid)
};

struct S2tQobcRatCheck {
  std::string check_id;
  std::string dataset_id;
  std::string group_name;                 // "QualityOfBathymetryCoverage" (Ed.3) or legacy "QualityOfSurvey" (Warning)
  std::vector<int> rat_ids;               // Valid non-empty unique positive IDs in featureAttributeTable
  std::vector<int> raster_quality_codes;  // Every non-zero code must exist in rat_ids
  bool rat_required_columns_present{true};// id, dataAssessment, featuresDetected, fullSeafloorCoverageAchieved, bathyCoverage, zoneOfConfidence, verticalUncertainty, horizontalPositionUncertainty
  bool pc3_coverage_fill_aligned{true};   // BathymetryCoverage CoverageFill -> LookupEntry
  bool pc3_qobc_null_instruction{true};   // QualityOfBathymetryCoverage -> nullInstruction
};

struct S2tTilePyramidCheck {
  std::string check_id;
  std::string tile_id;                    // Unique non-empty
  int lod_level{0};                       // >= 0
  double resolution_m{1.0};               // > 0.0; strictly increasing across lod_level
  int grid_cols{256};                     // > 0
  int grid_rows{256};                     // > 0
  double estimated_mb{4.0};               // >= 0.0
  double viewport_scale{25000.0};         // > 0.0
  bool active_in_viewport{true};
};

struct S2tScenario {
  std::string scenario_name;
  int max_resident_tiles{16};             // > 0
  double memory_budget_mb{128.0};         // > 0.0
  bool eviction_or_lod_downgrade_active{false};
  std::vector<S2tCoverageInstanceCheck> coverage_checks;
  std::vector<S2tQobcRatCheck> qobc_checks;
  std::vector<S2tTilePyramidCheck> tile_checks;
};

struct S2tValidationIssue {
  S2tIssueSeverity severity{S2tIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct S102TilingGovernanceReport {
  S2tVerdict verdict{S2tVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int coverage_check_count{0};
  int qobc_check_count{0};
  int tile_check_count{0};
  int active_tile_count{0};
  double active_memory_mb{0.0};
  int uncertainty_warning_count{0};
  int legacy_qos_warning_count{0};
  int budget_overrun_warning_count{0};
  std::vector<S2tValidationIssue> issues;
};

const char* s2t_verdict_name(S2tVerdict v);
S2tScenario builtin_s102_tiling_governance_scenario();
S102TilingGovernanceReport evaluate_s102_tiling_governance(const S2tScenario& scenario);
bool parse_s102_tiling_governance_ini(std::string_view text, S2tScenario& out, std::string& error);
bool load_s102_tiling_governance_file(const std::string& path, S2tScenario& out, std::string& error);
std::string format_s102_tiling_governance_summary(const S102TilingGovernanceReport& report);

}  // namespace s100
