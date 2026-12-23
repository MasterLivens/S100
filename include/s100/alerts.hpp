#pragma once

#include "s100/dataset.hpp"
#include "s100/drawing_instructions.hpp"
#include "s100/types.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

/** S-98 §12.10 / IMO MSC.530(106) alert priorities (higher numeric value = higher severity). */
enum class AlertPriority : int {
  Indication = 0,
  Caution = 1,
  Warning = 2,
  Alarm = 3,
};

const char* alert_priority_name(AlertPriority p);
bool parse_alert_priority(std::string_view s, AlertPriority& out);

/** Returns true for Alarm / Warning / Caution (S-98 §16 "Alert"), false for Indication. */
inline bool is_alert_priority(AlertPriority p) {
  return p != AlertPriority::Indication;
}

enum class AlertCheckMode {
  Off = 0,
  RoutePlan = 1,
  RouteMonitor = 2,
};

const char* alert_check_mode_name(AlertCheckMode m);
bool parse_alert_check_mode(std::string_view s, AlertCheckMode& out);

struct AlertMessage {
  std::string id;
  std::string name;
  std::string description;
  std::string language;
  std::string text;
};

struct AlertHighlight {
  std::string id;
  std::string style;
  bool optional{false};
  std::string msg_id;
  std::string name;
  std::string description;
  std::vector<int> viewing_groups;
};

struct AlertModeConfig {
  std::string msg_id;
  std::string highlight_id;
  std::string priority_label_id;
  AlertPriority default_priority{AlertPriority::Indication};
  std::vector<AlertPriority> allowed_priorities;
};

struct AlertDefinition {
  std::string id;
  std::string name;
  std::string description;
  AlertModeConfig route_monitor;
  AlertModeConfig route_plan;
};

struct AlertCatalog {
  std::string version;
  std::map<std::string, AlertMessage> messages;
  std::map<std::string, AlertHighlight> highlights;
  std::map<std::string, AlertDefinition> alerts;

  const AlertMessage* find_message(const std::string& id) const;
  const AlertHighlight* find_highlight(const std::string& id) const;
  const AlertDefinition* find_alert(const std::string& id) const;
};

/** Namespace-tolerant parser for S-100 Alert Catalog XML (e.g. AlertCatalog-S101.xml). */
bool load_alert_catalog(const std::filesystem::path& xml_path,
                        AlertCatalog& out,
                        LoadError* err = nullptr);

/** Resolves <alertCatalog><fileName> from pc_root/portrayal_catalogue.xml and loads it. */
bool load_alert_catalog_for_pc(const std::filesystem::path& pc_root,
                               AlertCatalog& out,
                               LoadError* err = nullptr);

struct ParsedAlertReference {
  std::string alert_id;
  std::optional<int> plan_viewing_group;
  std::optional<int> monitor_viewing_group;
  bool valid{false};
};

/** Parses Lua AlertReference payload: "<alertId>" or "<alertId>,<plan_vg>,<monitor_vg>". */
ParsedAlertReference parse_alert_reference(std::string_view raw);

struct OwnShipState {
  double lon{0.0};
  double lat{0.0};
  double course_deg{0.0};
  double speed_kn{0.0};
  double lookahead_min{10.0};
  bool valid{false};
};

struct RouteAlertCheckRequest {
  AlertCheckMode mode{AlertCheckMode::Off};
  std::vector<Point> route;            // >= 2 waypoints for RoutePlan
  OwnShipState own_ship;               // required for RouteMonitor
  double cross_track_m{200.0};         // corridor / look-ahead half-width (meters)
  bool zoc_extend{false};              // opt-in S-98 §12.10.5 Table 3 horizontal accuracy extension
  std::set<int> hidden_viewing_groups; // disabled alert highlight viewing groups
  std::map<std::string, AlertPriority> priority_overrides;  // e.g. ProhAre / NavHazard in RouteMonitor
};

struct ZocExtensionInfo {
  bool applied{false};
  std::string category;  // A1, A2, B, C, D, U, or HPU
  double extension_m{0.0};
  std::size_t intersected_quality_features{0};
};

struct AlertHit {
  std::string alert_id;
  AlertPriority priority{AlertPriority::Indication};
  std::uint64_t feature_id{0};
  std::string feature_type;
  std::string message_id;
  std::string message_text;
  std::string highlight_id;
  std::string highlight_style;
  std::optional<int> viewing_group;
  bool highlight_suppressed{false};
  double min_distance_m{0.0};
  std::vector<Geometry> geometries;
};

struct AlertHighlightDrawItem {
  std::uint64_t feature_id{0};
  std::string alert_id;
  AlertPriority priority{AlertPriority::Indication};
  std::string highlight_id;
  std::string highlight_style;
  bool is_alert{false};  // true for Alarm/Warning/Caution; false for Indication
  std::vector<Geometry> geometries;
};

struct HighlightOffNotice {
  std::string highlight_id;
  std::string message_id;
  std::string message_text;
  int viewing_group{0};
};

struct RouteAlertCheckResult {
  AlertCheckMode mode{AlertCheckMode::Off};
  double base_half_width_m{0.0};
  double effective_half_width_m{0.0};
  double lookahead_distance_m{0.0};
  ZocExtensionInfo zoc;
  std::vector<Point> check_centerline;
  std::vector<Point> base_polygon;
  std::vector<Point> check_polygon;
  std::vector<AlertHit> hits;
  std::vector<AlertHighlightDrawItem> highlights;
  std::vector<HighlightOffNotice> highlight_off_notices;
  std::vector<std::string> warnings;
};

/** S-98 §12.10.5 Table 3 horizontal accuracy defaults (meters) for CATZOC 1..6. */
double zoc_table3_horizontal_accuracy_m(int catzoc_code);
const char* catzoc_code_name(int catzoc_code);

/** Evaluate Route Planning or Route Monitoring alerts against portrayal instructions & Dataset.
 *  Strictly read-only with respect to catalog, dataset, and instructions. */
RouteAlertCheckResult evaluate_route_alerts(const AlertCatalog& catalog,
                                            const Dataset& dataset,
                                            const std::vector<DrawingInstruction>& instructions,
                                            const RouteAlertCheckRequest& request);

/** Deterministic human-readable summary for CLI --dump-alerts and Viewer side panel. */
std::string format_alert_check_text(const RouteAlertCheckResult& result);

}  // namespace s100
