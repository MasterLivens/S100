#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class LsIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class LsVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class LsEvalMode : std::uint8_t {
  RoutePlanning = 1,   // S-164 §5.2 NavigationalHazardsLS
  RouteMonitoring = 2  // S-164 §5.4 NavigationalHazardsMonLS
};

struct LsEncCell {
  std::string cell_id;        // Required non-empty, unique (e.g. "101AA00OVRVU.000")
  double min_lat_deg{0.0};
  double max_lat_deg{0.0};
  double min_lon_deg{0.0};
  double max_lon_deg{0.0};
  int max_display_scale{0};   // Scale denominator > 0 (smaller = larger scale)
};

struct LsHazardFeature {
  std::string hazard_id;      // Required non-empty, unique
  std::string cell_id;        // Must resolve to a loaded LsEncCell
  std::string feature_class;  // e.g. "UnderwaterRock", "Wreck", "Obstruction", "Sounding"
  double lat_deg{0.0};        // [-90, 90]
  double lon_deg{0.0};        // [-180, 180]
  bool has_depth{true};
  double depth_m{0.0};        // When !has_depth, conservatively treated as shallower than safety contour
};

struct LsWaypoint {
  std::string name;
  double lat_deg{0.0};
  double lon_deg{0.0};
};

struct LsOwnShipState {
  double lat_deg{0.0};
  double lon_deg{0.0};
  double cog_deg{0.0};        // Course over ground [0, 360)
  double sog_kn{0.0};         // Speed over ground >= 0
  double lookahead_min{0.0};  // >= 0
  double lookahead_nm{0.0};   // >= 0; effective distance = max(lookahead_nm, sog_kn * lookahead_min / 60.0)
};

struct LsScenario {
  std::string scenario_name;
  LsEvalMode mode{LsEvalMode::RoutePlanning};
  std::string displayed_cell_id;       // Currently displayed overview cell (e.g. 1:350,000)
  int display_scale{350000};           // Current viewport scale denominator (> 0)
  double corridor_nm{0.5};             // Half-width in NM (>= 0; S-164 ref 0.5 NM)
  double safety_contour_m{30.0};       // Safety contour in metres (>= 0; S-164 ref 30 m)
  double safety_depth_m{30.0};         // Safety depth in metres (>= 0; S-164 ref 30 m)
  bool restrict_to_display_cell{false}; // Audit defect flag: true triggers DisplayScaleFallbackViolation
  std::vector<LsEncCell> cells;
  std::vector<LsHazardFeature> hazards;
  std::vector<LsWaypoint> waypoints;   // Required >= 2 in RoutePlanning
  LsOwnShipState own_ship;             // Used in RouteMonitoring
};

struct LsHazardAlert {
  std::string hazard_id;
  std::string source_cell_id;
  int source_cell_scale{0};
  std::string feature_class;
  int leg_index{0};                    // 0-based leg index (0 for Monitoring look-ahead)
  double distance_to_leg_nm{0.0};
  bool has_depth{true};
  double depth_m{0.0};
  bool overrides_display_cell{false};  // source_cell_scale < display_scale
};

struct LsValidationIssue {
  LsIssueSeverity severity{LsIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct LargestScaleHazardsReport {
  LsVerdict verdict{LsVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  LsEvalMode mode{LsEvalMode::RoutePlanning};
  std::string scenario_name;
  int cell_count{0};
  int hazard_count{0};
  int evaluated_leg_count{0};
  int alert_count{0};
  int largest_scale_override_count{0};
  int superseded_overview_hazard_count{0};
  std::vector<LsHazardAlert> alerts;
  std::vector<LsValidationIssue> issues;
};

const char* ls_verdict_name(LsVerdict v);
const char* ls_eval_mode_name(LsEvalMode m);

// Resolves the cell with the smallest max_display_scale covering (lat_deg, lon_deg);
// returns -1 if no cell covers the point.
int resolve_largest_scale_cell(const std::vector<LsEncCell>& cells,
                               double lat_deg, double lon_deg);

LsScenario builtin_s164_largest_scale_scenario(LsEvalMode mode = LsEvalMode::RoutePlanning);
LargestScaleHazardsReport evaluate_largest_scale_hazards(const LsScenario& scenario);
bool parse_largest_scale_hazards_ini(std::string_view text, LsScenario& out, std::string& error);
bool load_largest_scale_hazards_file(const std::string& path, LsScenario& out, std::string& error);
std::string format_largest_scale_hazards_summary(const LargestScaleHazardsReport& report);

} // namespace s100
