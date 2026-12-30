#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class ScdIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class ScdVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class ScdEvalMode : std::uint8_t {
  RoutePlanning = 1,   // S-164 §7.1 / §7.2 -> emits Indication
  RouteMonitoring = 2  // SafetyContourMon / §7.3 -> emits Alarm
};

enum class ScdNotificationKind : std::uint8_t {
  Indication = 1,
  Alarm = 2
};

struct ScdPoint {
  double lat_deg{0.0};
  double lon_deg{0.0};
};

struct ScdEncCell {
  std::string cell_id;        // Required non-empty, unique (e.g. "101AA00SAFCO.000", "101AA00OVRVU.000")
  double min_lat_deg{0.0};
  double max_lat_deg{0.0};
  double min_lon_deg{0.0};
  double max_lon_deg{0.0};
  int max_display_scale{0};   // > 0 (smaller denominator = larger scale)
};

struct ScdContourLine {
  std::string contour_id;     // Required non-empty, unique
  std::string cell_id;        // Must resolve to a loaded ScdEncCell
  double depth_m{0.0};        // Contour depth value in metres (>= 0)
  std::vector<ScdPoint> points; // Polyline (>= 2 vertices)
};

struct ScdWaypoint {
  std::string name;
  double lat_deg{0.0};
  double lon_deg{0.0};
};

struct ScdOwnShipState {
  double lat_deg{0.0};
  double lon_deg{0.0};
  double heading_deg{0.0};    // [0, 360)
  double sog_kn{0.0};         // >= 0
  double lookahead_min{0.0};  // >= 0
  double lookahead_nm{0.0};   // Effective distance = max(lookahead_nm, sog_kn * lookahead_min / 60.0)
};

struct ScdScenario {
  std::string scenario_name;
  ScdEvalMode mode{ScdEvalMode::RoutePlanning};
  std::string displayed_cell_id;
  int display_scale{350000};
  double safety_contour_m{11.0};        // Mariner-selected safety contour (>= 0; e.g. 0/6/11/13/43)
  double detection_distance_nm{0.1};    // S-164 §7.1 ref 0.1 NM, §7.2 ref 0.5 NM (>= 0)
  bool restrict_to_display_cell{false}; // Audit defect flag -> DisplayScaleFallbackViolation
  std::vector<ScdEncCell> cells;
  std::vector<ScdContourLine> contours;
  std::vector<ScdWaypoint> waypoints;   // Required >= 2 in RoutePlanning
  ScdOwnShipState own_ship;             // Used in RouteMonitoring
};

struct ScdNotification {
  ScdNotificationKind kind{ScdNotificationKind::Indication};
  std::string contour_id;
  std::string source_cell_id;
  int source_cell_scale{0};
  double selected_safety_contour_m{0.0};
  double effective_contour_m{0.0};      // Exact match or next deeper contour in cell
  int leg_index{0};
  double distance_nm{0.0};              // 0.0 when leg intersects contour
  bool crossed{false};                  // true iff distance_nm == 0.0
  bool overrides_display_cell{false};   // source_cell_scale < display_scale
};

struct ScdValidationIssue {
  ScdIssueSeverity severity{ScdIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct SafetyContourDetectionReport {
  ScdVerdict verdict{ScdVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  ScdEvalMode mode{ScdEvalMode::RoutePlanning};
  std::string scenario_name;
  double selected_safety_contour_m{0.0};
  int cell_count{0};
  int contour_count{0};
  int evaluated_leg_count{0};
  int notification_count{0};
  int crossing_count{0};
  int largest_scale_override_count{0};
  int superseded_overview_contour_count{0};
  std::vector<ScdNotification> notifications;
  std::vector<ScdValidationIssue> issues;
};

const char* scd_verdict_name(ScdVerdict v);
const char* scd_eval_mode_name(ScdEvalMode m);
const char* scd_notification_kind_name(ScdNotificationKind k);

int resolve_scd_largest_scale_cell(const std::vector<ScdEncCell>& cells,
                                   double lat_deg, double lon_deg);
// Resolves effective contour depth in a cell: exact match, else next deeper contour
// (or deepest available if none deeper); sets exact_match accordingly.
bool resolve_effective_safety_contour_depth(const std::vector<ScdContourLine>& contours,
                                            std::string_view cell_id,
                                            double selected_safety_contour_m,
                                            double& effective_depth_m,
                                            bool& exact_match);

ScdScenario builtin_s164_safety_contour_scenario(ScdEvalMode mode = ScdEvalMode::RoutePlanning);
SafetyContourDetectionReport evaluate_safety_contour_detection(const ScdScenario& scenario);
bool parse_safety_contour_detection_ini(std::string_view text, ScdScenario& out, std::string& error);
bool load_safety_contour_detection_file(const std::string& path, ScdScenario& out, std::string& error);
std::string format_safety_contour_detection_summary(const SafetyContourDetectionReport& report);

}  // namespace s100
