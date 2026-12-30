#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class DftIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class DftVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class DftEncFormat : std::uint8_t {
  S101 = 1,
  S57 = 2
};

enum class DftCellStatus : std::uint8_t {
  Active = 1,
  SupersededByS101 = 2
};

enum class DftAlertCategory : std::uint8_t {
  NavigationalHazard = 1,   // S-164 §9.6
  SpecialConditionArea = 2, // S-164 §9.7
  SafetyContourCrossing = 3 // S-164 §9.8
};

struct DftBaseCell {
  std::string cell_id;        // Required non-empty, unique (e.g. "101AA00X0000.000", "GB5X01NW.000")
  DftEncFormat format{DftEncFormat::S101};
  std::string coverage_slot;  // Logical geographic cell slot for §9.3.3 preference matching
  int edtn{1};                // Edition >= 1
  int updn{0};                // Update Number >= 0
  std::string uadt;           // Update Application Date (YYYYMMDD)
  std::string isdt;           // Issue Date (YYYYMMDD)
  double min_lat_deg{0.0};
  double max_lat_deg{0.0};
  double min_lon_deg{0.0};
  double max_lon_deg{0.0};
  int max_display_scale{0};   // > 0
};

struct DftUpdateRecord {
  std::string cell_id;        // Must match an installed DftBaseCell
  DftEncFormat format{DftEncFormat::S101};
  int edtn{1};                // Must equal installed cell's edtn
  int updn{1};                // Must equal installed cell's current updn + 1
  std::string uadt;           // Valid YYYYMMDD
  std::string isdt;           // Valid YYYYMMDD
};

struct DftRouteFeature {
  std::string feature_id;     // Required non-empty, unique
  std::string cell_id;        // Must match a DftBaseCell
  DftAlertCategory category{DftAlertCategory::NavigationalHazard};
  std::string label;
  double lat_deg{0.0};
  double lon_deg{0.0};
};

struct DftWaypoint {
  std::string name;
  double lat_deg{0.0};
  double lon_deg{0.0};
};

struct DftScenario {
  std::string scenario_name;
  bool prefer_s101{true};                 // §9.3.3 default true; false on shared slot -> S101PreferenceViolation
  bool route_check_enabled{true};         // §9.6-§9.8 cross-format single-route seam check
  bool ignore_s57_in_route_check{false};  // Audit defect flag -> CrossFormatAlertDropViolation
  double route_check_distance_nm{0.5};    // >= 0
  std::vector<DftBaseCell> cells;
  std::vector<DftUpdateRecord> updates;
  std::vector<DftRouteFeature> features;
  std::vector<DftWaypoint> waypoints;
};

struct DftInstalledCellState {
  std::string cell_id;
  DftEncFormat format{DftEncFormat::S101};
  std::string coverage_slot;
  DftCellStatus status{DftCellStatus::Active};
  int edtn{1};
  int initial_updn{0};
  int current_updn{0};
  int updates_applied{0};
  std::string uadt;
  std::string isdt;
  int max_display_scale{0};
};

struct DftRouteAlert {
  std::string feature_id;
  std::string source_cell_id;
  DftEncFormat source_format{DftEncFormat::S101};
  DftAlertCategory category{DftAlertCategory::NavigationalHazard};
  std::string label;
  int leg_index{0};
  double distance_nm{0.0};
};

struct DftValidationIssue {
  DftIssueSeverity severity{DftIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct DualFuelTestingReport {
  DftVerdict verdict{DftVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int total_cell_count{0};
  int active_s101_count{0};
  int active_s57_count{0};
  int superseded_s57_count{0};
  int updates_applied_count{0};
  int route_leg_count{0};
  int s101_alert_count{0};
  int s57_alert_count{0};
  int suppressed_s57_alert_count{0};
  int seam_transition_count{0};
  std::vector<DftInstalledCellState> installed_cells;
  std::vector<DftRouteAlert> alerts;
  std::vector<DftValidationIssue> issues;
};

const char* dft_verdict_name(DftVerdict v);
const char* dft_enc_format_name(DftEncFormat f);
const char* dft_cell_status_name(DftCellStatus s);
const char* dft_alert_category_name(DftAlertCategory c);

bool is_valid_dft_yyyymmdd(std::string_view date_str);
DftScenario builtin_s164_dual_fuel_scenario();
DualFuelTestingReport evaluate_dual_fuel_testing(const DftScenario& scenario);
bool parse_dual_fuel_testing_ini(std::string_view text, DftScenario& out, std::string& error);
bool load_dual_fuel_testing_file(const std::string& path, DftScenario& out, std::string& error);
std::string format_dual_fuel_testing_summary(const DualFuelTestingReport& report);

}  // namespace s100
