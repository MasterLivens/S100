#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class S4vIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class S4vVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class S4vDataDynamicity : std::uint8_t {
  Observation = 1,
  AstronomicalPrediction = 2,
  AnalysisOrHybrid = 3,
  HydrodynamicForecast = 4
};
enum class S4vWaterLevelTrend : std::uint8_t {
  NoData = 0,
  Decreasing = 1,
  Increasing = 2,
  Steady = 3
};

struct S4vMetadataCheck {
  std::string check_id;
  std::string dataset_id;
  std::string product_specification;      // Must be "INT.IHO.S-104.2.0"
  int data_coding_format{2};              // S-104 Ed.2 supports DCF=2 (Regular Grid) or DCF=8 (Fixed Stations)
  int vertical_datum{12};                 // Valid S-100 vertical datum code (> 0, e.g. 12 = MLLW, 23 = LAT)
  std::string horizontal_crs;             // e.g. "EPSG:4326"
  std::string issue_date;                 // YYYYMMDD
  std::string issue_time;                 // HHMMSSZ
  double water_level_trend_threshold{0.2};// Must be > 0.0 (m/h)
  int data_dynamicity{1};                 // 1..4
  int trend_interval_minutes{60};         // Must be > 0 (default 60)
  int time_record_interval_seconds{3600}; // Must be > 0
  double min_dataset_height{0.0};
  double max_dataset_height{0.0};         // Must satisfy min_dataset_height <= max_dataset_height
  bool timestamps_monotonic{true};
};

struct S4vDcfStructureCheck {
  std::string check_id;
  std::string dataset_id;
  int data_coding_format{2};              // 2 or 8; other DCF rejected unless degraded_fallback_reported
  bool degraded_fallback_reported{false}; // Non-standard DCF: false => Invalid, true => Warning
  // DCF=2 Regular Grid fields:
  int num_points_longitudinal{0};         // > 0 for DCF=2
  int num_points_latitudinal{0};          // > 0 for DCF=2
  double grid_spacing_lon{0.0};           // > 0 for DCF=2
  double grid_spacing_lat{0.0};           // > 0 for DCF=2
  std::string start_sequence;             // Non-empty for DCF=2 (e.g. "0,0")
  bool bbox_valid{true};                  // west < east && south < north
  // DCF=8 Fixed Stations Stationwise Time Series fields:
  std::string station_identification;     // Non-empty for DCF=8
  std::string station_name;               // Non-empty for DCF=8
  bool positioning_present{true};         // Required true for DCF=8
  int station_time_series_count{0};       // > 0 for DCF=8
};

struct S4vValueTrendCheck {
  std::string check_id;
  std::string dataset_id;
  double prev_height_m{0.0};
  double curr_height_m{0.0};
  double min_dataset_height{0.0};
  double max_dataset_height{0.0};
  int interval_minutes{60};               // > 0
  double trend_threshold_mph{0.2};        // > 0
  int observed_trend_code{3};             // Must be 0..3
  bool has_uncertainty_band{true};
  double uncertainty_m{0.05};             // >= 0.0 or exact fill -1.0
};

struct S4vScenario {
  std::string scenario_name;
  std::vector<S4vMetadataCheck> metadata_checks;
  std::vector<S4vDcfStructureCheck> dcf_checks;
  std::vector<S4vValueTrendCheck> value_trend_checks;
};

struct S4vValidationIssue {
  S4vIssueSeverity severity{S4vIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct S104DcfValidationReport {
  S4vVerdict verdict{S4vVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int metadata_check_count{0};
  int dcf_check_count{0};
  int value_trend_check_count{0};
  int non_standard_dcf_fallback_count{0};
  int uncertainty_unknown_count{0};
  int trend_mismatch_warning_count{0};
  std::vector<S4vValidationIssue> issues;
};

const char* s4v_verdict_name(S4vVerdict v);
const char* s4v_dynamicity_name(int d);
const char* s4v_trend_name(int t);
S4vScenario builtin_s104_dcf_validation_scenario();
S104DcfValidationReport evaluate_s104_dcf_validation(const S4vScenario& scenario);
bool parse_s104_dcf_validation_ini(std::string_view text, S4vScenario& out, std::string& error);
bool load_s104_dcf_validation_file(const std::string& path, S4vScenario& out, std::string& error);
std::string format_s104_dcf_validation_summary(const S104DcfValidationReport& report);

} // namespace s100
