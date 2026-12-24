#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace s100 {

enum class WlaRouteMode : std::uint8_t {
  Planned = 1,
  Monitored = 2
};

enum class MonitoredScheduleMode : std::uint8_t {
  PlannedSchedule = 1,
  OwnShipAdjusted = 2
};

enum class S101FeaturePrimitive : std::uint8_t {
  Point = 1,
  Curve = 2,
  Surface = 3
};

enum class S101AdjustedAttrKind : std::uint8_t {
  ValueOfSounding = 1,
  DepthRangeMinimumValue = 2,
  Height = 3,
  VerticalClearanceValue = 4
};

struct WlaRect {
  double min_x{0.0};
  double min_y{0.0};
  double max_x{0.0};
  double max_y{0.0};
};

struct RouteWaypointSpec {
  std::string id;
  double x{0.0};
  double y{0.0};
  double eta_minutes{0.0};               // Offset from scenario base UTC timestamp
};

struct WlaS102CellSpec {
  std::string id;
  WlaRect bounds;
  double depth_m{0.0};                   // Positive downwards
  std::string vertical_datum;
};

struct WlaS104RecordSpec {
  std::string id;
  WlaRect bounds;
  double time_minutes{0.0};              // Offset from scenario base UTC timestamp
  double water_level_m{0.0};             // Height above S-104 vertical datum
  std::string vertical_datum;
};

struct WlaS101FeatureSpec {
  std::string id;
  std::string name;
  S101FeaturePrimitive primitive{S101FeaturePrimitive::Point};
  WlaRect bounds;
  S101AdjustedAttrKind attr_kind{S101AdjustedAttrKind::ValueOfSounding};
  double original_value_m{0.0};
  std::string vertical_datum;
  bool partially_outside_s102{false};
  bool partially_outside_s104{false};
};

struct WlaRouteConfig {
  WlaRouteMode route_mode{WlaRouteMode::Planned};
  bool simultaneous_planned_and_monitored{false}; // Must be rejected if true
  MonitoredScheduleMode monitored_schedule{MonitoredScheduleMode::PlannedSchedule};
  double own_ship_schedule_delta_minutes{0.0};
  double off_schedule_tolerance_minutes{5.0};
  double check_area_half_width{0.0};     // a > 0
  double time_marker_interval_minutes{0.0}; // tu > 0
  std::string base_utc_iso;              // "YYYY-MM-DDTHH:MMZ"
  std::string s101_vertical_datum;
  std::string s102_vertical_datum;
  std::string s104_vertical_datum;
};

struct WlaRouteScenario {
  WlaRouteConfig config;
  std::vector<RouteWaypointSpec> waypoints;
  std::vector<WlaS102CellSpec> s102_cells;
  std::vector<WlaS104RecordSpec> s104_records;
  std::vector<WlaS101FeatureSpec> s101_features;
};

struct WlaAdjustedCellResult {
  std::string cell_id;
  double original_s102_depth_m{0.0};
  double applied_s104_min_wl_m{0.0};
  double adjusted_depth_m{0.0};
  std::size_t corridor_hit_count{0};
  bool overlap_shoaler_applied{false};
};

struct WlaS101FeatureAdjustment {
  std::string feature_id;
  std::string feature_name;
  S101FeaturePrimitive primitive{S101FeaturePrimitive::Point};
  S101AdjustedAttrKind attr_kind{S101AdjustedAttrKind::ValueOfSounding};
  double original_value_m{0.0};
  double adjusted_value_m{0.0};
  bool adjusted{false};
  bool used_s102_only{false};
  bool used_wla{false};
  bool datum_incompatible{false};
  std::string vertical_datum;
  std::string pick_provenance;           // e.g. "Value Of Sounding 12.3 m [S-102]" or "[WLA from ...]"
};

struct WlaRouteReport {
  bool valid{true};
  bool mutual_exclusion_violated{false};
  std::string validation_error;
  WlaRouteConfig config;
  std::string depwl_color_token{"DEPWL"};
  std::string permanent_wla_indication;  // "WLA from HH:MM DD Mon YYYY to HH:MM DD Mon YYYY"
  bool off_schedule_caution{false};
  std::string off_schedule_caution_text;
  bool incompatible_vertical_datums_notified{false};
  std::string incompatible_vertical_datums_text; // "Incompatible vertical datums"
  bool legend_datums_collapsed{false};
  std::string legend_vertical_datum_summary;
  std::size_t time_marker_count{0};
  std::size_t overlap_resolved_count{0};
  std::vector<WlaAdjustedCellResult> depwl_cells;
  std::vector<WlaS101FeatureAdjustment> s101_adjustments;
};

// Formats "HH:MM DD Mon YYYY" from base ISO "YYYY-MM-DDTHH:MMZ" + delta minutes.
std::optional<std::string> format_wla_timestamp(const std::string& base_utc_iso,
                                                double delta_minutes);

// Evaluates S-98 Appendix D-2 (WLA Option 3) and Appendix D-3 (S-101 adjustments).
WlaRouteReport evaluate_wla_route(const WlaRouteScenario& scenario);

// Zero-dependency UTF-8 INI loader for [route], [waypoint], [s102_cell], [s104_record], [s101_feature].
bool parse_wla_route_spec_text(const std::string& text,
                               WlaRouteScenario* out,
                               std::string* error = nullptr);
bool load_wla_route_spec_file(const std::filesystem::path& path,
                              WlaRouteScenario* out,
                              std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-wla-route & CTest.
std::string format_wla_route_text(const WlaRouteReport& report);

} // namespace s100
