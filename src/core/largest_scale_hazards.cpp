#include "s100/largest_scale_hazards.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace s100 {
namespace {

constexpr double kPi = 3.14159265358979323846;

std::string trim_ws(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string to_lower_ascii(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (char c : sv) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

bool valid_lat_lon(double lat, double lon) {
  return std::isfinite(lat) && std::isfinite(lon) &&
         lat >= -90.0 && lat <= 90.0 && lon >= -180.0 && lon <= 180.0;
}

bool parse_double_strict(const std::string& s, double& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end == s.c_str() || *end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool parse_int_strict(const std::string& s, int& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (end == s.c_str() || *end != '\0' ||
      v < std::numeric_limits<int>::min() || v > std::numeric_limits<int>::max()) {
    return false;
  }
  out = static_cast<int>(v);
  return true;
}

bool parse_bool_strict(const std::string& s, bool& out) {
  const std::string lo = to_lower_ascii(s);
  if (lo == "true" || lo == "1" || lo == "yes") {
    out = true;
    return true;
  }
  if (lo == "false" || lo == "0" || lo == "no") {
    out = false;
    return true;
  }
  return false;
}

bool parse_mode_strict(const std::string& s, LsEvalMode& out) {
  const std::string lo = to_lower_ascii(s);
  if (lo == "routeplanning" || lo == "route_planning" || lo == "planning") {
    out = LsEvalMode::RoutePlanning;
    return true;
  }
  if (lo == "routemonitoring" || lo == "route_monitoring" || lo == "monitoring") {
    out = LsEvalMode::RouteMonitoring;
    return true;
  }
  return false;
}

double point_to_segment_distance_nm(double plat, double plon,
                                    double lat1, double lon1,
                                    double lat2, double lon2) {
  const double mid_lat = (lat1 + lat2) * 0.5;
  const double cos_lat = std::max(1e-6, std::cos(mid_lat * kPi / 180.0));
  const double ax = 0.0;
  const double ay = 0.0;
  const double bx = (lon2 - lon1) * 60.0 * cos_lat;
  const double by = (lat2 - lat1) * 60.0;
  const double px = (plon - lon1) * 60.0 * cos_lat;
  const double py = (plat - lat1) * 60.0;

  const double abx = bx - ax;
  const double aby = by - ay;
  const double len2 = abx * abx + aby * aby;
  double t = 0.0;
  if (len2 > 1e-12) {
    t = ((px - ax) * abx + (py - ay) * aby) / len2;
    t = std::max(0.0, std::min(1.0, t));
  }
  const double cx = ax + t * abx;
  const double cy = ay + t * aby;
  const double dx = px - cx;
  const double dy = py - cy;
  return std::sqrt(dx * dx + dy * dy);
}

void push_issue(LargestScaleHazardsReport& report, LsIssueSeverity sev,
                const std::string& code, const std::string& subject,
                const std::string& message) {
  LsValidationIssue issue;
  issue.severity = sev;
  issue.code = code;
  issue.subject = subject;
  issue.message = message;
  if (sev == LsIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
  report.issues.push_back(std::move(issue));
}

} // namespace

const char* ls_verdict_name(LsVerdict v) {
  switch (v) {
    case LsVerdict::Valid:
      return "Valid";
    case LsVerdict::Warning:
      return "Warning";
    case LsVerdict::Invalid:
      return "Invalid";
  }
  return "Unknown";
}

const char* ls_eval_mode_name(LsEvalMode m) {
  switch (m) {
    case LsEvalMode::RoutePlanning:
      return "RoutePlanning";
    case LsEvalMode::RouteMonitoring:
      return "RouteMonitoring";
  }
  return "Unknown";
}

int resolve_largest_scale_cell(const std::vector<LsEncCell>& cells,
                               double lat_deg, double lon_deg) {
  if (!valid_lat_lon(lat_deg, lon_deg)) return -1;
  int best_idx = -1;
  for (std::size_t i = 0; i < cells.size(); ++i) {
    const auto& c = cells[i];
    if (c.max_display_scale <= 0) continue;
    if (lat_deg >= c.min_lat_deg && lat_deg <= c.max_lat_deg &&
        lon_deg >= c.min_lon_deg && lon_deg <= c.max_lon_deg) {
      if (best_idx < 0) {
        best_idx = static_cast<int>(i);
      } else {
        const auto& b = cells[static_cast<std::size_t>(best_idx)];
        if (c.max_display_scale < b.max_display_scale ||
            (c.max_display_scale == b.max_display_scale && c.cell_id < b.cell_id)) {
          best_idx = static_cast<int>(i);
        }
      }
    }
  }
  return best_idx;
}

LsScenario builtin_s164_largest_scale_scenario(LsEvalMode mode) {
  LsScenario sc;
  sc.mode = mode;
  sc.scenario_name = (mode == LsEvalMode::RoutePlanning)
                         ? "IHO S-164 §5.2 NavigationalHazardsLS (Route Planning)"
                         : "IHO S-164 §5.4 NavigationalHazardsMonLS (Route Monitoring)";
  sc.displayed_cell_id = "101AA00OVRVU.000";
  sc.display_scale = 350000;
  sc.corridor_nm = 0.5;
  sc.safety_contour_m = 30.0;
  sc.safety_depth_m = 30.0;
  sc.restrict_to_display_cell = false;

  sc.cells.push_back(LsEncCell{"101AA00OVRVU.000", -33.00, -32.00, 60.50, 61.80, 350000});
  sc.cells.push_back(LsEncCell{"101AA00NAVHZ.000", -32.70, -32.30, 60.90, 61.40, 45000});

  // Authoritative hazards in the larger-scale 1:45,000 chart
  sc.hazards.push_back(LsHazardFeature{"HZ-ROCK-1", "101AA00NAVHZ.000", "UnderwaterRock",
                                       -32.5000, 61.0600, true, 12.4});
  sc.hazards.push_back(LsHazardFeature{"HZ-WRECK-2", "101AA00NAVHZ.000", "Wreck",
                                       -32.5015, 61.1000, false, 0.0});
  sc.hazards.push_back(LsHazardFeature{"HZ-DEEP-3", "101AA00NAVHZ.000", "Sounding",
                                       -32.5005, 61.1400, true, 42.0});

  // Overview-cell hazard inside the 1:45,000 footprint -> superseded, must not alert
  sc.hazards.push_back(LsHazardFeature{"HZ-OVRVU-OLD", "101AA00OVRVU.000", "Obstruction",
                                       -32.5000, 61.0800, true, 9.0});

  // Route Planning waypoints WP1..WP8 (7 legs)
  sc.waypoints = {
      {"WP1", -32.5000, 60.9500},
      {"WP2", -32.5000, 61.0200},
      {"WP3", -32.5000, 61.0800},
      {"WP4", -32.5000, 61.1300},
      {"WP5", -32.5000, 61.1800},
      {"WP6", -32.5000, 61.2300},
      {"WP7", -32.5000, 61.2800},
      {"WP8", -32.5000, 61.3300},
  };

  // Route Monitoring own-ship look-ahead heading east across HZ-ROCK-1 and HZ-WRECK-2
  sc.own_ship = LsOwnShipState{-32.5000, 61.0200, 90.0, 12.0, 30.0, 6.0};
  return sc;
}

LargestScaleHazardsReport evaluate_largest_scale_hazards(const LsScenario& scenario) {
  LargestScaleHazardsReport report;
  report.mode = scenario.mode;
  report.scenario_name =
      scenario.scenario_name.empty() ? "Unnamed S-164 §5.2/§5.4 Scenario" : scenario.scenario_name;
  report.cell_count = static_cast<int>(scenario.cells.size());
  report.hazard_count = static_cast<int>(scenario.hazards.size());

  // 1. Scenario config checks
  if (scenario.cells.empty()) {
    push_issue(report, LsIssueSeverity::Invalid, "InvalidScenarioConfig", report.scenario_name,
               "Scenario has zero ENC cells.");
  }
  if (scenario.display_scale <= 0 ||
      !std::isfinite(scenario.corridor_nm) || scenario.corridor_nm < 0.0 ||
      !std::isfinite(scenario.safety_contour_m) || scenario.safety_contour_m < 0.0 ||
      !std::isfinite(scenario.safety_depth_m) || scenario.safety_depth_m < 0.0) {
    push_issue(report, LsIssueSeverity::Invalid, "InvalidScenarioConfig", report.scenario_name,
               "Invalid display_scale, corridor_nm, safety_contour_m, or safety_depth_m.");
  }

  // 2. Cell checks
  std::unordered_map<std::string, int> cell_index;
  for (std::size_t i = 0; i < scenario.cells.size(); ++i) {
    const auto& c = scenario.cells[i];
    const std::string subj = c.cell_id.empty() ? ("cell#" + std::to_string(i + 1)) : c.cell_id;
    if (c.cell_id.empty() || !cell_index.emplace(c.cell_id, static_cast<int>(i)).second ||
        c.max_display_scale <= 0 ||
        !valid_lat_lon(c.min_lat_deg, c.min_lon_deg) ||
        !valid_lat_lon(c.max_lat_deg, c.max_lon_deg) ||
        c.min_lat_deg >= c.max_lat_deg || c.min_lon_deg >= c.max_lon_deg) {
      push_issue(report, LsIssueSeverity::Invalid, "InvalidCellDefinition", subj,
                 "Invalid or duplicate ENC cell definition.");
    }
  }

  // 3. Hazard checks
  std::unordered_set<std::string> seen_hazards;
  for (std::size_t i = 0; i < scenario.hazards.size(); ++i) {
    const auto& h = scenario.hazards[i];
    const std::string subj = h.hazard_id.empty() ? ("hazard#" + std::to_string(i + 1)) : h.hazard_id;
    if (h.hazard_id.empty() || !seen_hazards.insert(h.hazard_id).second ||
        cell_index.count(h.cell_id) == 0 ||
        !valid_lat_lon(h.lat_deg, h.lon_deg) ||
        (h.has_depth && !std::isfinite(h.depth_m))) {
      push_issue(report, LsIssueSeverity::Invalid, "InvalidHazardDefinition", subj,
                 "Invalid hazard_id, unresolved cell_id, or non-finite/out-of-range coordinates/depth.");
    }
  }

  // 4. Build legs for RoutePlanning or RouteMonitoring
  struct Leg {
    int index{0};
    double lat1{0.0}, lon1{0.0};
    double lat2{0.0}, lon2{0.0};
  };
  std::vector<Leg> legs;

  if (scenario.mode == LsEvalMode::RoutePlanning) {
    if (scenario.waypoints.size() < 2) {
      push_issue(report, LsIssueSeverity::Invalid, "InvalidScenarioConfig", report.scenario_name,
                 "RoutePlanning requires at least 2 waypoints.");
    } else {
      bool coords_ok = true;
      for (std::size_t i = 0; i < scenario.waypoints.size(); ++i) {
        const auto& wp = scenario.waypoints[i];
        if (!valid_lat_lon(wp.lat_deg, wp.lon_deg)) {
          coords_ok = false;
          push_issue(report, LsIssueSeverity::Invalid, "InvalidCoordinates",
                     wp.name.empty() ? ("WP#" + std::to_string(i + 1)) : wp.name,
                     "Waypoint coordinates out of WGS-84 range or non-finite.");
        }
      }
      if (coords_ok) {
        for (std::size_t i = 0; i + 1 < scenario.waypoints.size(); ++i) {
          legs.push_back(Leg{static_cast<int>(i),
                             scenario.waypoints[i].lat_deg, scenario.waypoints[i].lon_deg,
                             scenario.waypoints[i + 1].lat_deg, scenario.waypoints[i + 1].lon_deg});
        }
      }
    }
  } else {
    const auto& os = scenario.own_ship;
    if (!valid_lat_lon(os.lat_deg, os.lon_deg)) {
      push_issue(report, LsIssueSeverity::Invalid, "InvalidCoordinates", "own_ship",
                 "Own-ship coordinates out of WGS-84 range or non-finite.");
    }
    if (!std::isfinite(os.cog_deg) || !std::isfinite(os.sog_kn) || os.sog_kn < 0.0 ||
        !std::isfinite(os.lookahead_min) || os.lookahead_min < 0.0 ||
        !std::isfinite(os.lookahead_nm) || os.lookahead_nm < 0.0) {
      push_issue(report, LsIssueSeverity::Invalid, "InvalidScenarioConfig", "own_ship",
                 "Invalid own-ship COG/SOG/look-ahead configuration.");
    } else {
      const double eff_nm = std::max(os.lookahead_nm, os.sog_kn * os.lookahead_min / 60.0);
      if (eff_nm <= 0.0) {
        push_issue(report, LsIssueSeverity::Invalid, "InvalidScenarioConfig", "own_ship",
                   "RouteMonitoring effective look-ahead distance must be > 0.");
      } else if (valid_lat_lon(os.lat_deg, os.lon_deg)) {
        const double rad = os.cog_deg * kPi / 180.0;
        const double dlat = (eff_nm / 60.0) * std::cos(rad);
        const double end_lat = std::max(-90.0, std::min(90.0, os.lat_deg + dlat));
        const double mid_lat = 0.5 * (os.lat_deg + end_lat);
        const double cos_lat = std::max(1e-6, std::cos(mid_lat * kPi / 180.0));
        const double dlon = (eff_nm / (60.0 * cos_lat)) * std::sin(rad);
        const double end_lon = std::max(-180.0, std::min(180.0, os.lon_deg + dlon));
        legs.push_back(Leg{0, os.lat_deg, os.lon_deg, end_lat, end_lon});
      }
    }
  }

  report.evaluated_leg_count = static_cast<int>(legs.size());

  // 5. Check ENC coverage on segments
  if (!scenario.cells.empty()) {
    bool any_uncovered = false;
    for (const auto& leg : legs) {
      const double mlat = 0.5 * (leg.lat1 + leg.lat2);
      const double mlon = 0.5 * (leg.lon1 + leg.lon2);
      if (resolve_largest_scale_cell(scenario.cells, leg.lat1, leg.lon1) < 0 ||
          resolve_largest_scale_cell(scenario.cells, mlat, mlon) < 0 ||
          resolve_largest_scale_cell(scenario.cells, leg.lat2, leg.lon2) < 0) {
        any_uncovered = true;
        push_issue(report, LsIssueSeverity::Warning, "NoEncCoverageOnSegment",
                   "leg#" + std::to_string(leg.index),
                   "Segment endpoint or midpoint falls outside all loaded ENC cell footprints.");
      }
    }
    (void)any_uncovered;
  }

  // 6. Evaluate hazards against authoritative largest-scale cell and corridor
  bool any_override_alert = false;
  bool any_unknown_depth_alert = false;

  if (report.invalid_count == 0 && !legs.empty()) {
    for (const auto& h : scenario.hazards) {
      const int auth_idx = resolve_largest_scale_cell(scenario.cells, h.lat_deg, h.lon_deg);
      if (auth_idx < 0) continue;
      const auto& auth_cell = scenario.cells[static_cast<std::size_t>(auth_idx)];
      if (auth_cell.cell_id != h.cell_id) {
        // Superseded by a larger-scale ENC cell covering this position
        ++report.superseded_overview_hazard_count;
        continue;
      }

      // Check depth against safety contour (unknown depth conservatively alerted)
      const bool hazardous_depth = (!h.has_depth) || (h.depth_m < scenario.safety_contour_m);
      if (!hazardous_depth) continue;

      double best_dist = std::numeric_limits<double>::infinity();
      int best_leg = -1;
      for (const auto& leg : legs) {
        const double d = point_to_segment_distance_nm(h.lat_deg, h.lon_deg,
                                                      leg.lat1, leg.lon1, leg.lat2, leg.lon2);
        if (d < best_dist) {
          best_dist = d;
          best_leg = leg.index;
        }
      }

      if (best_leg >= 0 && best_dist <= scenario.corridor_nm) {
        LsHazardAlert al;
        al.hazard_id = h.hazard_id;
        al.source_cell_id = auth_cell.cell_id;
        al.source_cell_scale = auth_cell.max_display_scale;
        al.feature_class = h.feature_class;
        al.leg_index = best_leg;
        al.distance_to_leg_nm = best_dist;
        al.has_depth = h.has_depth;
        al.depth_m = h.depth_m;
        al.overrides_display_cell = (auth_cell.max_display_scale < scenario.display_scale);
        if (al.overrides_display_cell) {
          ++report.largest_scale_override_count;
          any_override_alert = true;
        }
        if (!h.has_depth) {
          any_unknown_depth_alert = true;
        }
        report.alerts.push_back(std::move(al));
      }
    }
  }

  report.alert_count = static_cast<int>(report.alerts.size());

  if (any_override_alert) {
    if (scenario.restrict_to_display_cell) {
      push_issue(report, LsIssueSeverity::Invalid, "DisplayScaleFallbackViolation",
                 scenario.displayed_cell_id.empty() ? report.scenario_name : scenario.displayed_cell_id,
                 "Hazard detection restricted to display cell missed larger-scale ENC hazard(s).");
    } else {
      push_issue(report, LsIssueSeverity::Warning, "LargestScaleOverridesDisplayCell",
                 scenario.displayed_cell_id.empty() ? report.scenario_name : scenario.displayed_cell_id,
                 "Largest-scale available ENC overrode smaller-scale displayed overview cell for hazard detection.");
    }
  }

  if (any_unknown_depth_alert) {
    push_issue(report, LsIssueSeverity::Warning, "UnknownDepthHazard", report.scenario_name,
               "Corridor contains hazard(s) with unknown depth; conservatively alerted per S-164.");
  }

  if (report.invalid_count > 0) {
    report.verdict = LsVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = LsVerdict::Warning;
  } else {
    report.verdict = LsVerdict::Valid;
  }
  return report;
}

bool parse_largest_scale_hazards_ini(std::string_view text, LsScenario& out, std::string& error) {
  out = LsScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, OwnShip, Cell, Hazard, Waypoint };
  Section sec = Section::None;
  LsEncCell cur_cell;
  LsHazardFeature cur_haz;
  LsWaypoint cur_wp;
  bool has_cell = false, has_haz = false, has_wp = false;

  auto flush = [&]() {
    if (sec == Section::Cell && has_cell) {
      out.cells.push_back(std::move(cur_cell));
      cur_cell = LsEncCell{};
      has_cell = false;
    } else if (sec == Section::Hazard && has_haz) {
      out.hazards.push_back(std::move(cur_haz));
      cur_haz = LsHazardFeature{};
      has_haz = false;
    } else if (sec == Section::Waypoint && has_wp) {
      out.waypoints.push_back(std::move(cur_wp));
      cur_wp = LsWaypoint{};
      has_wp = false;
    }
  };

  std::size_t line_no = 0;
  std::size_t pos = 0;
  while (pos <= text.size()) {
    ++line_no;
    const std::size_t nl = text.find('\n', pos);
    std::string_view raw =
        (nl == std::string_view::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
    if (!raw.empty() && raw.back() == '\r') raw.remove_suffix(1);
    const std::string line = trim_ws(raw);

    if (!line.empty() && line[0] != '#' && line[0] != ';') {
      if (line.front() == '[' && line.back() == ']') {
        flush();
        const std::string name = to_lower_ascii(trim_ws(line.substr(1, line.size() - 2)));
        if (name == "scenario") {
          sec = Section::Scenario;
        } else if (name == "own_ship") {
          sec = Section::OwnShip;
        } else if (name == "cell") {
          sec = Section::Cell;
          cur_cell = LsEncCell{};
          has_cell = true;
        } else if (name == "hazard") {
          sec = Section::Hazard;
          cur_haz = LsHazardFeature{};
          has_haz = true;
        } else if (name == "waypoint") {
          sec = Section::Waypoint;
          cur_wp = LsWaypoint{};
          has_wp = true;
        } else {
          error = "Line " + std::to_string(line_no) + ": unknown section '[" + name + "]'";
          return false;
        }
      } else {
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) {
          error = "Line " + std::to_string(line_no) + ": expected key = value";
          return false;
        }
        const std::string key = to_lower_ascii(trim_ws(line.substr(0, eq)));
        const std::string val = trim_ws(line.substr(eq + 1));

        if (sec == Section::Scenario) {
          if (key == "name") {
            out.scenario_name = val;
          } else if (key == "mode") {
            if (!parse_mode_strict(val, out.mode)) {
              error = "Line " + std::to_string(line_no) + ": invalid mode '" + val + "'";
              return false;
            }
          } else if (key == "displayed_cell_id") {
            out.displayed_cell_id = val;
          } else if (key == "display_scale") {
            if (!parse_int_strict(val, out.display_scale)) {
              error = "Line " + std::to_string(line_no) + ": invalid display_scale '" + val + "'";
              return false;
            }
          } else if (key == "corridor_nm") {
            if (!parse_double_strict(val, out.corridor_nm)) {
              error = "Line " + std::to_string(line_no) + ": invalid corridor_nm '" + val + "'";
              return false;
            }
          } else if (key == "safety_contour_m") {
            if (!parse_double_strict(val, out.safety_contour_m)) {
              error = "Line " + std::to_string(line_no) + ": invalid safety_contour_m '" + val + "'";
              return false;
            }
          } else if (key == "safety_depth_m") {
            if (!parse_double_strict(val, out.safety_depth_m)) {
              error = "Line " + std::to_string(line_no) + ": invalid safety_depth_m '" + val + "'";
              return false;
            }
          } else if (key == "restrict_to_display_cell") {
            if (!parse_bool_strict(val, out.restrict_to_display_cell)) {
              error = "Line " + std::to_string(line_no) + ": invalid restrict_to_display_cell '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::OwnShip) {
          if (key == "lat") {
            if (!parse_double_strict(val, out.own_ship.lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid own_ship lat '" + val + "'";
              return false;
            }
          } else if (key == "lon") {
            if (!parse_double_strict(val, out.own_ship.lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid own_ship lon '" + val + "'";
              return false;
            }
          } else if (key == "cog_deg") {
            if (!parse_double_strict(val, out.own_ship.cog_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid cog_deg '" + val + "'";
              return false;
            }
          } else if (key == "sog_kn") {
            if (!parse_double_strict(val, out.own_ship.sog_kn)) {
              error = "Line " + std::to_string(line_no) + ": invalid sog_kn '" + val + "'";
              return false;
            }
          } else if (key == "lookahead_min") {
            if (!parse_double_strict(val, out.own_ship.lookahead_min)) {
              error = "Line " + std::to_string(line_no) + ": invalid lookahead_min '" + val + "'";
              return false;
            }
          } else if (key == "lookahead_nm") {
            if (!parse_double_strict(val, out.own_ship.lookahead_nm)) {
              error = "Line " + std::to_string(line_no) + ": invalid lookahead_nm '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [own_ship] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Cell) {
          if (key == "id" || key == "cell_id") {
            cur_cell.cell_id = val;
          } else if (key == "min_lat") {
            if (!parse_double_strict(val, cur_cell.min_lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid min_lat '" + val + "'";
              return false;
            }
          } else if (key == "max_lat") {
            if (!parse_double_strict(val, cur_cell.max_lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid max_lat '" + val + "'";
              return false;
            }
          } else if (key == "min_lon") {
            if (!parse_double_strict(val, cur_cell.min_lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid min_lon '" + val + "'";
              return false;
            }
          } else if (key == "max_lon") {
            if (!parse_double_strict(val, cur_cell.max_lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid max_lon '" + val + "'";
              return false;
            }
          } else if (key == "max_display_scale" || key == "scale") {
            if (!parse_int_strict(val, cur_cell.max_display_scale)) {
              error = "Line " + std::to_string(line_no) + ": invalid max_display_scale '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [cell] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Hazard) {
          if (key == "id" || key == "hazard_id") {
            cur_haz.hazard_id = val;
          } else if (key == "cell_id") {
            cur_haz.cell_id = val;
          } else if (key == "feature_class" || key == "class") {
            cur_haz.feature_class = val;
          } else if (key == "lat") {
            if (!parse_double_strict(val, cur_haz.lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid hazard lat '" + val + "'";
              return false;
            }
          } else if (key == "lon") {
            if (!parse_double_strict(val, cur_haz.lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid hazard lon '" + val + "'";
              return false;
            }
          } else if (key == "has_depth") {
            if (!parse_bool_strict(val, cur_haz.has_depth)) {
              error = "Line " + std::to_string(line_no) + ": invalid has_depth '" + val + "'";
              return false;
            }
          } else if (key == "depth_m") {
            if (to_lower_ascii(val) == "unknown" || val == "<NO_VALUE>") {
              cur_haz.has_depth = false;
              cur_haz.depth_m = 0.0;
            } else if (!parse_double_strict(val, cur_haz.depth_m)) {
              error = "Line " + std::to_string(line_no) + ": invalid depth_m '" + val + "'";
              return false;
            } else {
              cur_haz.has_depth = true;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [hazard] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Waypoint) {
          if (key == "name") {
            cur_wp.name = val;
          } else if (key == "lat") {
            if (!parse_double_strict(val, cur_wp.lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid waypoint lat '" + val + "'";
              return false;
            }
          } else if (key == "lon") {
            if (!parse_double_strict(val, cur_wp.lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid waypoint lon '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [waypoint] key '" + key + "'";
            return false;
          }
        } else {
          error = "Line " + std::to_string(line_no) + ": key-value pair outside section";
          return false;
        }
      }
    }

    if (nl == std::string_view::npos) break;
    pos = nl + 1;
  }

  flush();
  return true;
}

bool load_largest_scale_hazards_file(const std::string& path, LsScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Failed to open largest-scale-hazards INI file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_largest_scale_hazards_ini(oss.str(), out, error);
}

std::string format_largest_scale_hazards_summary(const LargestScaleHazardsReport& report) {
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(3);
  oss << "IHO S-164 §5.2/§5.4 Largest-Scale Hazards Report\n";
  oss << "scenario=" << report.scenario_name << "\n";
  oss << "mode=" << ls_eval_mode_name(report.mode) << "\n";
  oss << "verdict=" << ls_verdict_name(report.verdict) << "\n";
  oss << "cell_count=" << report.cell_count << "\n";
  oss << "hazard_count=" << report.hazard_count << "\n";
  oss << "evaluated_leg_count=" << report.evaluated_leg_count << "\n";
  oss << "alert_count=" << report.alert_count << "\n";
  oss << "largest_scale_override_count=" << report.largest_scale_override_count << "\n";
  oss << "superseded_overview_hazard_count=" << report.superseded_overview_hazard_count << "\n";
  oss << "invalid_issues=" << report.invalid_count << "\n";
  oss << "warning_issues=" << report.warning_count << "\n";

  for (const auto& al : report.alerts) {
    oss << "alert=" << al.hazard_id
        << "|cell=" << al.source_cell_id
        << "|scale=1:" << al.source_cell_scale
        << "|class=" << al.feature_class
        << "|leg=" << al.leg_index
        << "|dist_nm=" << al.distance_to_leg_nm
        << "|depth=" << (al.has_depth ? (std::to_string(al.depth_m) + "m") : "unknown")
        << "|override=" << (al.overrides_display_cell ? "true" : "false") << "\n";
  }

  for (const auto& iss : report.issues) {
    oss << "issue=" << (iss.severity == LsIssueSeverity::Invalid ? "Invalid" : "Warning")
        << "|" << iss.code
        << "|" << iss.subject
        << "|" << iss.message << "\n";
  }
  return oss.str();
}

} // namespace s100
