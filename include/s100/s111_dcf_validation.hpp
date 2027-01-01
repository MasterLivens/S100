#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class S1vIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class S1vVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

struct S1vMetadataCheck {
  std::string check_id;
  std::string dataset_id;
  std::string product_specification;      // Must be "INT.IHO.S-111.2.0"
  int data_coding_format{2};              // Supported: 1, 2, 3, 4, 8
  std::string issue_date;                 // YYYYMMDD
  std::string issue_time;                 // HHMMSSZ
  std::string horizontal_crs;             // e.g. "EPSG:4326"
  int depth_type_index{1};                // 1=heightOrDepth (vertical_datum required), 2=layerAverage
  int vertical_datum{12};                 // Required > 0 when depth_type_index == 1
  double surface_current_depth_m{5.0};
  int data_dynamicity{1};                 // Valid 1..10
  double min_dataset_speed_kn{0.0};       // >= 0.0
  double max_dataset_speed_kn{3.0};       // >= min_dataset_speed_kn
  int time_record_interval_seconds{3600}; // > 0
  bool timestamps_monotonic{true};
  double horiz_pos_uncertainty_m{-1.0};   // >= 0.0 or fill -1.0
  double vert_uncertainty_m{-1.0};        // >= 0.0 or fill -1.0
  double time_uncertainty_s{-1.0};        // >= 0.0 or fill -1.0
};

struct S1vDcfStructureCheck {
  std::string check_id;
  std::string dataset_id;
  int data_coding_format{2};              // 1, 2, 3, 4, 8; other DCF rejected unless degraded_fallback_reported
  bool degraded_fallback_reported{false}; // Non-standard DCF: false => Invalid, true => Warning
  int instance_index{1};                  // SurfaceCurrent.XX >= 1 (multi-instance support)
  int node_or_station_count{0};           // > 0 for DCF=1/3/4/8
  // DCF=2 Regular Grid:
  int num_points_lon{0};                  // > 0 for DCF=2
  int num_points_lat{0};                  // > 0 for DCF=2
  double grid_spacing_lon{0.0};           // > 0 for DCF=2
  double grid_spacing_lat{0.0};           // > 0 for DCF=2
  // DCF=3 Ungeorectified Grid/Point Set:
  int common_point_rule{3};               // Required 3 for DCF=3
  int interpolation_type{10};             // Required 10 for DCF=3
  bool has_1d_compound_values{true};      // Required true for DCF=3
};

struct S1vVectorGovernanceCheck {
  std::string check_id;
  std::string dataset_id;
  double speed_kn{0.0};                   // >= 0.0 and within [min_speed_kn, max_speed_kn]
  double min_speed_kn{0.0};
  double max_speed_kn{5.0};
  double direction_deg{0.0};              // [0.0, 360.0)
  bool has_speed_uncertainty{true};
  double speed_uncertainty_kn{0.1};       // >= 0.0 or fill -1.0
  bool has_direction_uncertainty{true};
  double direction_uncertainty_deg{5.0};  // [0.0, 180.0] or fill -1.0
  std::string observed_symbol_code;       // Must match expected SCAROW01..SCAROW09 band
  double screen_spacing_mm{10.0};         // > 0
  double min_required_spacing_mm{8.0};    // > 0
  bool thinning_applied{true};            // If screen_spacing_mm < min_required_spacing_mm && !thinning_applied => Warning
};

struct S1vScenario {
  std::string scenario_name;
  std::vector<S1vMetadataCheck> metadata_checks;
  std::vector<S1vDcfStructureCheck> dcf_checks;
  std::vector<S1vVectorGovernanceCheck> vector_checks;
};

struct S1vValidationIssue {
  S1vIssueSeverity severity{S1vIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct S111DcfValidationReport {
  S1vVerdict verdict{S1vVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int metadata_check_count{0};
  int dcf_check_count{0};
  int vector_check_count{0};
  int non_standard_dcf_fallback_count{0};
  int uncertainty_unknown_count{0};
  int dense_overlap_warning_count{0};
  std::vector<S1vValidationIssue> issues;
};

const char* s1v_verdict_name(S1vVerdict v);
const char* s1v_expected_scarow_symbol(double speed_kn);
S1vScenario builtin_s111_dcf_validation_scenario();
S111DcfValidationReport evaluate_s111_dcf_validation(const S1vScenario& scenario);
bool parse_s111_dcf_validation_ini(std::string_view text, S1vScenario& out, std::string& error);
bool load_s111_dcf_validation_file(const std::string& path, S1vScenario& out, std::string& error);
std::string format_s111_dcf_validation_summary(const S111DcfValidationReport& report);

} // namespace s100
