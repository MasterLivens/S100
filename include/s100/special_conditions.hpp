#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class ScIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class ScVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class ScEvalMode : std::uint8_t {
  RoutePlanning = 1,   // S-164 §6.1 / §6.2
  RouteMonitoring = 2  // S-164 §6.3 / §6.4
};

// S-164 §6.1 All 12 IMO / S-164 special-condition area categories
enum class ScAreaCategory : std::uint8_t {
  TrafficSeparationZone = 0,
  InshoreTrafficZone = 1,
  RestrictedArea = 2,
  CautionArea = 3,
  OffshoreProductionArea = 4,
  AreaToBeAvoided = 5,
  MilitaryPracticeArea = 6,
  SeaplaneLandingArea = 7,
  SubmarineTransitLane = 8,
  AnchorageArea = 9,
  MarineFarmAquaculture = 10,
  PSSA = 11
};

inline constexpr std::uint32_t kScAllCategoriesMask = (1u << 12) - 1u;

inline constexpr std::uint32_t sc_category_bit(ScAreaCategory c) {
  return 1u << static_cast<std::uint8_t>(c);
}

struct ScPoint {
  double lat_deg{0.0};
  double lon_deg{0.0};
};

struct ScEncCell {
  std::string cell_id;        // Required non-empty, unique (e.g. "101AA00OVRVU.000", "101AA00ARSPC.000")
  double min_lat_deg{0.0};
  double max_lat_deg{0.0};
  double min_lon_deg{0.0};
  double max_lon_deg{0.0};
  int max_display_scale{0};   // > 0 (smaller denominator = larger scale)
};

struct ScSpecialArea {
  std::string area_id;        // Required non-empty, unique
  std::string cell_id;        // Must resolve to a loaded ScEncCell
  ScAreaCategory category{ScAreaCategory::RestrictedArea};
  std::string name;
  std::vector<ScPoint> vertices; // Polygon ring (>= 3 vertices)
};

struct ScWaypoint {
  std::string name;
  double lat_deg{0.0};
  double lon_deg{0.0};
};

struct ScOwnShipState {
  double lat_deg{0.0};
  double lon_deg{0.0};
  double cog_deg{0.0};
  double sog_kn{0.0};
  double lookahead_min{0.0};
  double lookahead_nm{0.0};   // Effective distance = max(lookahead_nm, sog_kn * lookahead_min / 60.0)
};

struct ScScenario {
  std::string scenario_name;
  ScEvalMode mode{ScEvalMode::RoutePlanning};
  std::string displayed_cell_id;
  int display_scale{350000};
  double threshold_nm{0.1};            // S-164 reference 0.1 NM (>= 0)
  std::uint32_t enabled_categories_mask{kScAllCategoriesMask}; // Per-category Mariner toggle
  bool restrict_to_display_cell{false}; // Audit defect flag -> DisplayScaleFallbackViolation
  std::vector<ScEncCell> cells;
  std::vector<ScSpecialArea> areas;
  std::vector<ScWaypoint> waypoints;   // Required >= 2 in RoutePlanning
  ScOwnShipState own_ship;             // Used in RouteMonitoring
};

struct ScIndication {
  std::string area_id;
  ScAreaCategory category{ScAreaCategory::RestrictedArea};
  std::string area_name;
  std::string source_cell_id;
  int source_cell_scale{0};
  int leg_index{0};
  double distance_nm{0.0};             // 0.0 when intersecting or inside polygon
  bool overrides_display_cell{false};  // source_cell_scale < display_scale
};

struct ScValidationIssue {
  ScIssueSeverity severity{ScIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct SpecialConditionsReport {
  ScVerdict verdict{ScVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  ScEvalMode mode{ScEvalMode::RoutePlanning};
  std::string scenario_name;
  int cell_count{0};
  int area_count{0};
  int evaluated_leg_count{0};
  int indication_count{0};
  int suppressed_by_filter_count{0};
  int largest_scale_override_count{0};
  int superseded_overview_area_count{0};
  std::vector<ScIndication> indications;
  std::vector<ScValidationIssue> issues;
};

const char* sc_verdict_name(ScVerdict v);
const char* sc_eval_mode_name(ScEvalMode m);
const char* sc_area_category_name(ScAreaCategory c);
bool parse_sc_area_category(std::string_view name, ScAreaCategory& out);

// Resolves cell with smallest max_display_scale covering (lat_deg, lon_deg); -1 if none.
int resolve_sc_largest_scale_cell(const std::vector<ScEncCell>& cells,
                                  double lat_deg, double lon_deg);

ScScenario builtin_s164_special_conditions_scenario(ScEvalMode mode = ScEvalMode::RoutePlanning);
SpecialConditionsReport evaluate_special_conditions(const ScScenario& scenario);
bool parse_special_conditions_ini(std::string_view text, ScScenario& out, std::string& error);
bool load_special_conditions_file(const std::string& path, ScScenario& out, std::string& error);
std::string format_special_conditions_summary(const SpecialConditionsReport& report);

}  // namespace s100
