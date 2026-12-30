#include "s100/safety_contour_detection.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <set>
#include <sstream>

namespace s100 {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDegToRad = kPi / 180.0;
constexpr double kNmPerDegLat = 60.0;
constexpr double kDepthEps = 1e-6;

bool valid_lat(double lat) {
  return std::isfinite(lat) && lat >= -90.0 && lat <= 90.0;
}

bool valid_lon(double lon) {
  return std::isfinite(lon) && lon >= -180.0 && lon <= 180.0;
}

std::string trim(std::string_view sv) {
  size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string to_lower_ascii(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (char ch : sv) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
  }
  return out;
}

std::string normalize_token(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (char ch : sv) {
    if (std::isalnum(static_cast<unsigned char>(ch))) {
      out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
  }
  return out;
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
  if (end == s.c_str() || *end != '\0') return false;
  if (v < std::numeric_limits<int>::min() || v > std::numeric_limits<int>::max()) return false;
  out = static_cast<int>(v);
  return true;
}

bool parse_bool_strict(const std::string& s, bool& out) {
  const std::string l = to_lower_ascii(trim(s));
  if (l == "true" || l == "1" || l == "yes" || l == "on") {
    out = true;
    return true;
  }
  if (l == "false" || l == "0" || l == "no" || l == "off") {
    out = false;
    return true;
  }
  return false;
}

std::vector<std::string> split_char(std::string_view sv, char delim) {
  std::vector<std::string> parts;
  size_t start = 0;
  while (start <= sv.size()) {
    const size_t pos = sv.find(delim, start);
    if (pos == std::string_view::npos) {
      parts.push_back(trim(sv.substr(start)));
      break;
    }
    parts.push_back(trim(sv.substr(start, pos - start)));
    start = pos + 1;
  }
  return parts;
}

struct Vec2 {
  double x{0.0};
  double y{0.0};
};

Vec2 to_local_nm(const ScdPoint& p, double ref_lat_deg, double ref_lon_deg) {
  const double cos_lat = std::max(1e-6, std::cos(ref_lat_deg * kDegToRad));
  return {(p.lon_deg - ref_lon_deg) * kNmPerDegLat * cos_lat,
          (p.lat_deg - ref_lat_deg) * kNmPerDegLat};
}

double cross2(const Vec2& a, const Vec2& b, const Vec2& c) {
  return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

bool on_segment(const Vec2& a, const Vec2& b, const Vec2& p) {
  constexpr double kEps = 1e-11;
  return p.x >= std::min(a.x, b.x) - kEps && p.x <= std::max(a.x, b.x) + kEps &&
         p.y >= std::min(a.y, b.y) - kEps && p.y <= std::max(a.y, b.y) + kEps;
}

bool segments_intersect(const Vec2& a, const Vec2& b, const Vec2& c, const Vec2& d) {
  constexpr double kEps = 1e-11;
  const double d1 = cross2(a, b, c);
  const double d2 = cross2(a, b, d);
  const double d3 = cross2(c, d, a);
  const double d4 = cross2(c, d, b);

  if (((d1 > kEps && d2 < -kEps) || (d1 < -kEps && d2 > kEps)) &&
      ((d3 > kEps && d4 < -kEps) || (d3 < -kEps && d4 > kEps))) {
    return true;
  }
  if (std::fabs(d1) <= kEps && on_segment(a, b, c)) return true;
  if (std::fabs(d2) <= kEps && on_segment(a, b, d)) return true;
  if (std::fabs(d3) <= kEps && on_segment(c, d, a)) return true;
  if (std::fabs(d4) <= kEps && on_segment(c, d, b)) return true;
  return false;
}

double point_to_segment_dist(const Vec2& p, const Vec2& a, const Vec2& b) {
  const double vx = b.x - a.x;
  const double vy = b.y - a.y;
  const double len2 = vx * vx + vy * vy;
  if (len2 <= 1e-18) {
    return std::hypot(p.x - a.x, p.y - a.y);
  }
  double t = ((p.x - a.x) * vx + (p.y - a.y) * vy) / len2;
  t = std::max(0.0, std::min(1.0, t));
  return std::hypot(p.x - (a.x + t * vx), p.y - (a.y + t * vy));
}

double segment_to_segment_dist(const Vec2& a, const Vec2& b, const Vec2& c, const Vec2& d) {
  if (segments_intersect(a, b, c, d)) return 0.0;
  double best = point_to_segment_dist(a, c, d);
  best = std::min(best, point_to_segment_dist(b, c, d));
  best = std::min(best, point_to_segment_dist(c, a, b));
  best = std::min(best, point_to_segment_dist(d, a, b));
  return best;
}

double segment_to_polyline_distance_nm(const ScdPoint& s0, const ScdPoint& s1,
                                       const std::vector<ScdPoint>& pts) {
  if (pts.size() < 2) return std::numeric_limits<double>::infinity();
  double sum_lat = s0.lat_deg + s1.lat_deg;
  double sum_lon = s0.lon_deg + s1.lon_deg;
  for (const auto& p : pts) {
    sum_lat += p.lat_deg;
    sum_lon += p.lon_deg;
  }
  const double cnt = static_cast<double>(pts.size() + 2);
  const double ref_lat = sum_lat / cnt;
  const double ref_lon = sum_lon / cnt;

  const Vec2 a = to_local_nm(s0, ref_lat, ref_lon);
  const Vec2 b = to_local_nm(s1, ref_lat, ref_lon);
  double best = std::numeric_limits<double>::infinity();
  for (size_t i = 0; i + 1 < pts.size(); ++i) {
    const Vec2 c = to_local_nm(pts[i], ref_lat, ref_lon);
    const Vec2 d = to_local_nm(pts[i + 1], ref_lat, ref_lon);
    const double dist = segment_to_segment_dist(a, b, c, d);
    if (dist <= 0.0) return 0.0;
    if (dist < best) best = dist;
  }
  return best;
}

ScdPoint polyline_centroid(const std::vector<ScdPoint>& pts) {
  ScdPoint c{};
  if (pts.empty()) return c;
  for (const auto& p : pts) {
    c.lat_deg += p.lat_deg;
    c.lon_deg += p.lon_deg;
  }
  c.lat_deg /= static_cast<double>(pts.size());
  c.lon_deg /= static_cast<double>(pts.size());
  return c;
}

ScdPoint project_point_nm(const ScdPoint& origin, double heading_deg, double dist_nm) {
  const double rad = heading_deg * kDegToRad;
  const double d_north_nm = dist_nm * std::cos(rad);
  const double d_east_nm = dist_nm * std::sin(rad);
  const double d_lat = d_north_nm / kNmPerDegLat;
  const double mid_lat = std::max(-89.9, std::min(89.9, origin.lat_deg + 0.5 * d_lat));
  const double cos_lat = std::max(1e-6, std::cos(mid_lat * kDegToRad));
  const double d_lon = d_east_nm / (kNmPerDegLat * cos_lat);
  ScdPoint out{origin.lat_deg + d_lat, origin.lon_deg + d_lon};
  out.lat_deg = std::max(-90.0, std::min(90.0, out.lat_deg));
  while (out.lon_deg > 180.0) out.lon_deg -= 360.0;
  while (out.lon_deg < -180.0) out.lon_deg += 360.0;
  return out;
}

void add_issue(SafetyContourDetectionReport& rep, ScdIssueSeverity sev,
               const std::string& code, const std::string& subject,
               const std::string& msg) {
  rep.issues.push_back({sev, code, subject, msg});
  if (sev == ScdIssueSeverity::Invalid) {
    ++rep.invalid_count;
  } else {
    ++rep.warning_count;
  }
}

}  // namespace

const char* scd_verdict_name(ScdVerdict v) {
  switch (v) {
    case ScdVerdict::Valid:
      return "Valid";
    case ScdVerdict::Warning:
      return "Warning";
    case ScdVerdict::Invalid:
      return "Invalid";
  }
  return "Invalid";
}

const char* scd_eval_mode_name(ScdEvalMode m) {
  switch (m) {
    case ScdEvalMode::RoutePlanning:
      return "RoutePlanning";
    case ScdEvalMode::RouteMonitoring:
      return "RouteMonitoring";
  }
  return "RoutePlanning";
}

const char* scd_notification_kind_name(ScdNotificationKind k) {
  switch (k) {
    case ScdNotificationKind::Indication:
      return "Indication";
    case ScdNotificationKind::Alarm:
      return "Alarm";
  }
  return "Indication";
}

int resolve_scd_largest_scale_cell(const std::vector<ScdEncCell>& cells,
                                   double lat_deg, double lon_deg) {
  int best_idx = -1;
  int best_scale = std::numeric_limits<int>::max();
  for (size_t i = 0; i < cells.size(); ++i) {
    const auto& c = cells[i];
    if (c.max_display_scale <= 0) continue;
    if (lat_deg >= c.min_lat_deg && lat_deg <= c.max_lat_deg &&
        lon_deg >= c.min_lon_deg && lon_deg <= c.max_lon_deg) {
      if (best_idx < 0 || c.max_display_scale < best_scale) {
        best_idx = static_cast<int>(i);
        best_scale = c.max_display_scale;
      }
    }
  }
  return best_idx;
}

bool resolve_effective_safety_contour_depth(const std::vector<ScdContourLine>& contours,
                                            std::string_view cell_id,
                                            double selected_safety_contour_m,
                                            double& effective_depth_m,
                                            bool& exact_match) {
  exact_match = false;
  bool found_any = false;
  bool found_deeper = false;
  double next_deeper = std::numeric_limits<double>::infinity();
  double deepest = -1.0;

  for (const auto& c : contours) {
    if (c.cell_id != cell_id) continue;
    if (!std::isfinite(c.depth_m) || c.depth_m < 0.0) continue;
    found_any = true;
    if (std::fabs(c.depth_m - selected_safety_contour_m) <= kDepthEps) {
      effective_depth_m = c.depth_m;
      exact_match = true;
      return true;
    }
    if (c.depth_m > selected_safety_contour_m && c.depth_m < next_deeper) {
      next_deeper = c.depth_m;
      found_deeper = true;
    }
    if (c.depth_m > deepest) {
      deepest = c.depth_m;
    }
  }
  if (!found_any) return false;
  effective_depth_m = found_deeper ? next_deeper : deepest;
  exact_match = false;
  return true;
}

ScdScenario builtin_s164_safety_contour_scenario(ScdEvalMode mode) {
  ScdScenario sc;
  sc.mode = mode;
  sc.displayed_cell_id = "101AA00OVRVU.000";
  sc.display_scale = 350000;
  sc.safety_contour_m = 11.0;
  sc.restrict_to_display_cell = false;

  if (mode == ScdEvalMode::RoutePlanning) {
    // S-164 §7.2 SafetyContourLS (101AA00OVRVU.000 + 101AA00ARSPC.000, WP11/WP24/WP25/WP26, 11 m, 0.5 NM)
    sc.scenario_name = "S-164 §7.2 SafetyContourLS (Route Planning)";
    sc.detection_distance_nm = 0.5;
    sc.cells = {
        {"101AA00OVRVU.000", 54.0, 55.5, 10.0, 12.0, 350000},
        {"101AA00ARSPC.000", 54.4, 54.9, 10.4, 11.1, 45000},
    };
    sc.contours = {
        {"SC_0M", "101AA00ARSPC.000", 0.0, {{54.50, 10.52}, {54.70, 10.52}}},
        {"SC_6M", "101AA00ARSPC.000", 6.0, {{54.50, 10.60}, {54.70, 10.60}}},
        {"SC_11M_A", "101AA00ARSPC.000", 11.0, {{54.50, 10.70}, {54.70, 10.70}}},
        {"SC_11M_B", "101AA00ARSPC.000", 11.0, {{54.50, 10.90}, {54.70, 10.90}}},
        {"SC_13M", "101AA00ARSPC.000", 13.0, {{54.50, 10.96}, {54.70, 10.96}}},
        {"SC_43M", "101AA00ARSPC.000", 43.0, {{54.50, 11.02}, {54.70, 11.02}}},
        {"SC_OVRVU_11M", "101AA00OVRVU.000", 11.0, {{54.50, 10.72}, {54.70, 10.72}}},
    };
    sc.waypoints = {
        {"WP11", 54.60, 10.62},
        {"WP24", 54.60, 10.78},
        {"WP25", 54.60, 10.86},
        {"WP26", 54.60, 10.98},
    };
  } else {
    // S-164 §7.3 SafetyContourMonLS (101AA00OVRVU.000 + 101AA00SAFCO.000, 39°40.522'N 105°05.654'W, HDG 112°)
    sc.scenario_name = "S-164 §7.3 SafetyContourMonLS (Route Monitoring)";
    sc.detection_distance_nm = 0.1;
    sc.cells = {
        {"101AA00OVRVU.000", 39.0, 40.5, -106.0, -104.0, 350000},
        {"101AA00SAFCO.000", 39.4, 39.9, -105.4, -104.7, 45000},
    };
    // Own-ship at 39.675367 N, -105.094233 W heading 112° for 3.0 NM -> ends near 39.6566 N, -105.0341 W
    sc.contours = {
        {"SAF_0M", "101AA00SAFCO.000", 0.0, {{39.60, -105.02}, {39.72, -105.02}}},
        {"SAF_6M", "101AA00SAFCO.000", 6.0, {{39.60, -105.04}, {39.72, -105.04}}},
        {"SAF_11M", "101AA00SAFCO.000", 11.0, {{39.60, -105.06}, {39.72, -105.06}}},
        {"SAF_13M", "101AA00SAFCO.000", 13.0, {{39.60, -105.08}, {39.72, -105.08}}},
        {"SAF_43M", "101AA00SAFCO.000", 43.0, {{39.60, -105.12}, {39.72, -105.12}}},
        {"SAF_OVRVU_11M", "101AA00OVRVU.000", 11.0, {{39.60, -105.05}, {39.72, -105.05}}},
    };
    sc.own_ship = {39.675367, -105.094233, 112.0, 12.0, 15.0, 3.0};
  }
  return sc;
}

SafetyContourDetectionReport evaluate_safety_contour_detection(const ScdScenario& scenario) {
  SafetyContourDetectionReport rep;
  rep.mode = scenario.mode;
  rep.scenario_name = scenario.scenario_name.empty() ? "Unnamed Scenario" : scenario.scenario_name;
  rep.selected_safety_contour_m = scenario.safety_contour_m;
  rep.cell_count = static_cast<int>(scenario.cells.size());
  rep.contour_count = static_cast<int>(scenario.contours.size());

  // 1. Scenario-level validation
  if (scenario.cells.empty()) {
    add_issue(rep, ScdIssueSeverity::Invalid, "InvalidScenarioConfig", "cells",
              "At least one ENC cell is required.");
  }
  if (scenario.display_scale <= 0) {
    add_issue(rep, ScdIssueSeverity::Invalid, "InvalidScenarioConfig", "display_scale",
              "display_scale must be > 0.");
  }
  if (!std::isfinite(scenario.safety_contour_m) || scenario.safety_contour_m < 0.0) {
    add_issue(rep, ScdIssueSeverity::Invalid, "InvalidScenarioConfig", "safety_contour_m",
              "safety_contour_m must be finite and >= 0.");
  }
  if (!std::isfinite(scenario.detection_distance_nm) || scenario.detection_distance_nm < 0.0) {
    add_issue(rep, ScdIssueSeverity::Invalid, "InvalidScenarioConfig", "detection_distance_nm",
              "detection_distance_nm must be finite and >= 0.");
  }
  if (scenario.mode == ScdEvalMode::RoutePlanning) {
    if (scenario.waypoints.size() < 2) {
      add_issue(rep, ScdIssueSeverity::Invalid, "InvalidScenarioConfig", "waypoints",
                "RoutePlanning requires at least 2 waypoints.");
    }
  } else {
    const auto& os = scenario.own_ship;
    if (!std::isfinite(os.heading_deg) || !std::isfinite(os.sog_kn) || os.sog_kn < 0.0 ||
        !std::isfinite(os.lookahead_min) || os.lookahead_min < 0.0 ||
        !std::isfinite(os.lookahead_nm) || os.lookahead_nm < 0.0) {
      add_issue(rep, ScdIssueSeverity::Invalid, "InvalidScenarioConfig", "own_ship",
                "own_ship kinematics must be finite and non-negative.");
    } else {
      const double eff_nm = std::max(os.lookahead_nm, os.sog_kn * os.lookahead_min / 60.0);
      if (!(eff_nm > 0.0)) {
        add_issue(rep, ScdIssueSeverity::Invalid, "InvalidScenarioConfig", "own_ship",
                  "Effective lookahead distance must be > 0 NM.");
      }
    }
  }

  // 2. Cell validation
  std::map<std::string, int> cell_index_by_id;
  for (size_t i = 0; i < scenario.cells.size(); ++i) {
    const auto& c = scenario.cells[i];
    const std::string subj = c.cell_id.empty() ? ("cell#" + std::to_string(i)) : c.cell_id;
    bool ok = true;
    if (c.cell_id.empty()) {
      add_issue(rep, ScdIssueSeverity::Invalid, "InvalidCellDefinition", subj,
                "cell_id must be non-empty.");
      ok = false;
    } else if (cell_index_by_id.count(c.cell_id) > 0) {
      add_issue(rep, ScdIssueSeverity::Invalid, "InvalidCellDefinition", subj,
                "Duplicate cell_id.");
      ok = false;
    }
    if (c.max_display_scale <= 0) {
      add_issue(rep, ScdIssueSeverity::Invalid, "InvalidCellDefinition", subj,
                "max_display_scale must be > 0.");
      ok = false;
    }
    if (!valid_lat(c.min_lat_deg) || !valid_lat(c.max_lat_deg) ||
        !valid_lon(c.min_lon_deg) || !valid_lon(c.max_lon_deg) ||
        c.min_lat_deg >= c.max_lat_deg || c.min_lon_deg >= c.max_lon_deg) {
      add_issue(rep, ScdIssueSeverity::Invalid, "InvalidCellDefinition", subj,
                "Invalid cell geographic bounds.");
      ok = false;
    }
    if (ok) {
      cell_index_by_id[c.cell_id] = static_cast<int>(i);
    }
  }

  // 3. Contour validation
  std::set<std::string> seen_contours;
  std::vector<bool> contour_valid(scenario.contours.size(), true);
  for (size_t i = 0; i < scenario.contours.size(); ++i) {
    const auto& ct = scenario.contours[i];
    const std::string subj = ct.contour_id.empty() ? ("contour#" + std::to_string(i)) : ct.contour_id;
    if (ct.contour_id.empty()) {
      add_issue(rep, ScdIssueSeverity::Invalid, "InvalidContourDefinition", subj,
                "contour_id must be non-empty.");
      contour_valid[i] = false;
    } else if (!seen_contours.insert(ct.contour_id).second) {
      add_issue(rep, ScdIssueSeverity::Invalid, "InvalidContourDefinition", subj,
                "Duplicate contour_id.");
      contour_valid[i] = false;
    }
    if (cell_index_by_id.find(ct.cell_id) == cell_index_by_id.end()) {
      add_issue(rep, ScdIssueSeverity::Invalid, "InvalidContourDefinition", subj,
                "Contour cell_id does not resolve to a loaded ENC cell.");
      contour_valid[i] = false;
    }
    if (!std::isfinite(ct.depth_m) || ct.depth_m < 0.0) {
      add_issue(rep, ScdIssueSeverity::Invalid, "InvalidContourDefinition", subj,
                "Contour depth_m must be finite and >= 0.");
      contour_valid[i] = false;
    }
    if (ct.points.size() < 2) {
      add_issue(rep, ScdIssueSeverity::Invalid, "InvalidContourDefinition", subj,
                "Contour polyline requires at least 2 points.");
      contour_valid[i] = false;
    } else {
      for (const auto& pt : ct.points) {
        if (!valid_lat(pt.lat_deg) || !valid_lon(pt.lon_deg)) {
          add_issue(rep, ScdIssueSeverity::Invalid, "InvalidContourDefinition", subj,
                    "Contour vertex out of geographic bounds.");
          contour_valid[i] = false;
          break;
        }
      }
    }
  }

  // 4. Coordinates & legs
  struct EvalLeg {
    int leg_index{0};
    ScdPoint start;
    ScdPoint end;
  };
  std::vector<EvalLeg> legs;
  if (scenario.mode == ScdEvalMode::RoutePlanning) {
    bool coords_ok = true;
    for (size_t i = 0; i < scenario.waypoints.size(); ++i) {
      const auto& wp = scenario.waypoints[i];
      if (!valid_lat(wp.lat_deg) || !valid_lon(wp.lon_deg)) {
        add_issue(rep, ScdIssueSeverity::Invalid, "InvalidCoordinates",
                  wp.name.empty() ? ("WP" + std::to_string(i + 1)) : wp.name,
                  "Waypoint coordinates out of geographic bounds.");
        coords_ok = false;
      }
    }
    if (coords_ok && scenario.waypoints.size() >= 2) {
      for (size_t i = 0; i + 1 < scenario.waypoints.size(); ++i) {
        legs.push_back({static_cast<int>(i),
                        {scenario.waypoints[i].lat_deg, scenario.waypoints[i].lon_deg},
                        {scenario.waypoints[i + 1].lat_deg, scenario.waypoints[i + 1].lon_deg}});
      }
    }
  } else {
    const auto& os = scenario.own_ship;
    if (!valid_lat(os.lat_deg) || !valid_lon(os.lon_deg)) {
      add_issue(rep, ScdIssueSeverity::Invalid, "InvalidCoordinates", "own_ship",
                "Own-ship coordinates out of geographic bounds.");
    } else if (std::isfinite(os.heading_deg) && std::isfinite(os.sog_kn) &&
               std::isfinite(os.lookahead_min) && std::isfinite(os.lookahead_nm)) {
      const double eff_nm = std::max(os.lookahead_nm, os.sog_kn * os.lookahead_min / 60.0);
      if (eff_nm > 0.0) {
        const ScdPoint p0{os.lat_deg, os.lon_deg};
        const ScdPoint p1 = project_point_nm(p0, os.heading_deg, eff_nm);
        legs.push_back({0, p0, p1});
      }
    }
  }
  rep.evaluated_leg_count = static_cast<int>(legs.size());

  if (rep.invalid_count > 0) {
    rep.verdict = ScdVerdict::Invalid;
    return rep;
  }

  // 5. ENC coverage on legs
  for (const auto& leg : legs) {
    const ScdPoint mid{0.5 * (leg.start.lat_deg + leg.end.lat_deg),
                       0.5 * (leg.start.lon_deg + leg.end.lon_deg)};
    const int c0 = resolve_scd_largest_scale_cell(scenario.cells, leg.start.lat_deg, leg.start.lon_deg);
    const int cm = resolve_scd_largest_scale_cell(scenario.cells, mid.lat_deg, mid.lon_deg);
    const int c1 = resolve_scd_largest_scale_cell(scenario.cells, leg.end.lat_deg, leg.end.lon_deg);
    if (c0 < 0 || cm < 0 || c1 < 0) {
      add_issue(rep, ScdIssueSeverity::Warning, "NoEncCoverageOnSegment",
                "leg#" + std::to_string(leg.leg_index),
                "Segment endpoint or midpoint falls outside loaded ENC coverage.");
    }
  }

  // 6. Per-cell effective safety contour depth & authoritative contour evaluation
  struct CellEffective {
    bool valid{false};
    double effective_depth_m{0.0};
    bool exact_match{false};
  };
  std::map<std::string, CellEffective> cell_eff;
  std::set<std::string> authoritative_cells_seen;

  // Identify authoritative contours and track superseded overview contours
  std::vector<bool> contour_authoritative(scenario.contours.size(), false);
  for (size_t i = 0; i < scenario.contours.size(); ++i) {
    if (!contour_valid[i]) continue;
    const auto& ct = scenario.contours[i];
    const ScdPoint centroid = polyline_centroid(ct.points);
    const int auth_idx = resolve_scd_largest_scale_cell(scenario.cells, centroid.lat_deg, centroid.lon_deg);
    if (auth_idx >= 0 && scenario.cells[auth_idx].cell_id != ct.cell_id) {
      ++rep.superseded_overview_contour_count;
      continue;
    }
    contour_authoritative[i] = true;
    authoritative_cells_seen.insert(ct.cell_id);
  }

  for (const auto& cid : authoritative_cells_seen) {
    CellEffective ce;
    ce.valid = resolve_effective_safety_contour_depth(
        scenario.contours, cid, scenario.safety_contour_m, ce.effective_depth_m, ce.exact_match);
    cell_eff[cid] = ce;
    if (ce.valid && !ce.exact_match) {
      std::ostringstream oss;
      oss << std::fixed << std::setprecision(1)
          << "Selected safety contour " << scenario.safety_contour_m
          << " m not in cell " << cid << "; resolved to " << ce.effective_depth_m << " m.";
      add_issue(rep, ScdIssueSeverity::Warning, "SafetyContourValueNotInDataset", cid, oss.str());
    }
  }

  const ScdNotificationKind notif_kind = (scenario.mode == ScdEvalMode::RoutePlanning)
                                             ? ScdNotificationKind::Indication
                                             : ScdNotificationKind::Alarm;
  bool any_largest_scale_override = false;

  for (size_t i = 0; i < scenario.contours.size(); ++i) {
    if (!contour_authoritative[i]) continue;
    const auto& ct = scenario.contours[i];
    const auto it = cell_eff.find(ct.cell_id);
    if (it == cell_eff.end() || !it->second.valid) continue;
    const double eff_depth = it->second.effective_depth_m;
    if (std::fabs(ct.depth_m - eff_depth) > kDepthEps) continue;

    const int cell_idx = cell_index_by_id[ct.cell_id];
    const int source_scale = scenario.cells[cell_idx].max_display_scale;
    const bool overrides_display = (source_scale < scenario.display_scale);

    double best_dist = std::numeric_limits<double>::infinity();
    int best_leg = -1;
    for (const auto& leg : legs) {
      const double d = segment_to_polyline_distance_nm(leg.start, leg.end, ct.points);
      if (d < best_dist) {
        best_dist = d;
        best_leg = leg.leg_index;
      }
    }

    if (best_leg >= 0 && best_dist <= scenario.detection_distance_nm + 1e-12) {
      if (scenario.restrict_to_display_cell && overrides_display) {
        add_issue(rep, ScdIssueSeverity::Invalid, "DisplayScaleFallbackViolation", ct.contour_id,
                  "Scenario restricted detection to displayed cell, missing larger-scale safety contour.");
        continue;
      }
      ScdNotification n;
      n.kind = notif_kind;
      n.contour_id = ct.contour_id;
      n.source_cell_id = ct.cell_id;
      n.source_cell_scale = source_scale;
      n.selected_safety_contour_m = scenario.safety_contour_m;
      n.effective_contour_m = eff_depth;
      n.leg_index = best_leg;
      n.distance_nm = (best_dist <= 1e-12) ? 0.0 : best_dist;
      n.crossed = (n.distance_nm == 0.0);
      n.overrides_display_cell = overrides_display;
      if (n.crossed) ++rep.crossing_count;
      if (overrides_display) {
        ++rep.largest_scale_override_count;
        any_largest_scale_override = true;
      }
      rep.notifications.push_back(std::move(n));
    }
  }

  rep.notification_count = static_cast<int>(rep.notifications.size());

  if (any_largest_scale_override) {
    add_issue(rep, ScdIssueSeverity::Warning, "LargestScaleOverridesDisplayCell",
              scenario.displayed_cell_id.empty() ? "display" : scenario.displayed_cell_id,
              "Safety contour notification(s) generated from larger-scale ENC cell(s) overriding display scale.");
  }

  if (rep.invalid_count > 0) {
    rep.verdict = ScdVerdict::Invalid;
  } else if (rep.warning_count > 0) {
    rep.verdict = ScdVerdict::Warning;
  } else {
    rep.verdict = ScdVerdict::Valid;
  }
  return rep;
}

bool parse_safety_contour_detection_ini(std::string_view text, ScdScenario& out, std::string& error) {
  out = ScdScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, OwnShip, Cell, Contour, Waypoint };
  Section sec = Section::None;
  ScdEncCell cur_cell;
  ScdContourLine cur_contour;
  ScdWaypoint cur_wp;
  bool has_scenario = false;

  auto flush_section = [&]() {
    if (sec == Section::Cell) {
      out.cells.push_back(cur_cell);
      cur_cell = ScdEncCell{};
    } else if (sec == Section::Contour) {
      out.contours.push_back(cur_contour);
      cur_contour = ScdContourLine{};
    } else if (sec == Section::Waypoint) {
      out.waypoints.push_back(cur_wp);
      cur_wp = ScdWaypoint{};
    }
  };

  size_t pos = 0;
  int line_no = 0;
  while (pos <= text.size()) {
    const size_t nl = text.find('\n', pos);
    std::string_view raw_line =
        (nl == std::string_view::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
    if (!raw_line.empty() && raw_line.back() == '\r') raw_line.remove_suffix(1);
    ++line_no;

    const std::string line = trim(raw_line);
    if (!line.empty() && line[0] != '#' && line[0] != ';') {
      if (line.front() == '[' && line.back() == ']') {
        flush_section();
        const std::string sec_name = to_lower_ascii(trim(line.substr(1, line.size() - 2)));
        if (sec_name == "scenario") {
          sec = Section::Scenario;
          has_scenario = true;
        } else if (sec_name == "own_ship") {
          sec = Section::OwnShip;
        } else if (sec_name == "cell") {
          sec = Section::Cell;
          cur_cell = ScdEncCell{};
        } else if (sec_name == "contour") {
          sec = Section::Contour;
          cur_contour = ScdContourLine{};
        } else if (sec_name == "waypoint") {
          sec = Section::Waypoint;
          cur_wp = ScdWaypoint{};
        } else {
          error = "Line " + std::to_string(line_no) + ": unknown section [" + sec_name + "]";
          return false;
        }
      } else {
        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
          error = "Line " + std::to_string(line_no) + ": expected key = value";
          return false;
        }
        const std::string key = to_lower_ascii(trim(line.substr(0, eq)));
        const std::string val = trim(line.substr(eq + 1));

        if (sec == Section::Scenario) {
          if (key == "scenario_name" || key == "name") {
            out.scenario_name = val;
          } else if (key == "mode") {
            const std::string m = normalize_token(val);
            if (m == "routeplanning" || m == "planning") {
              out.mode = ScdEvalMode::RoutePlanning;
            } else if (m == "routemonitoring" || m == "monitoring") {
              out.mode = ScdEvalMode::RouteMonitoring;
            } else {
              error = "Line " + std::to_string(line_no) + ": invalid mode '" + val + "'";
              return false;
            }
          } else if (key == "displayed_cell_id") {
            out.displayed_cell_id = val;
          } else if (key == "display_scale") {
            if (!parse_int_strict(val, out.display_scale)) {
              error = "Line " + std::to_string(line_no) + ": invalid display_scale";
              return false;
            }
          } else if (key == "safety_contour_m") {
            if (!parse_double_strict(val, out.safety_contour_m)) {
              error = "Line " + std::to_string(line_no) + ": invalid safety_contour_m";
              return false;
            }
          } else if (key == "detection_distance_nm") {
            if (!parse_double_strict(val, out.detection_distance_nm)) {
              error = "Line " + std::to_string(line_no) + ": invalid detection_distance_nm";
              return false;
            }
          } else if (key == "restrict_to_display_cell") {
            if (!parse_bool_strict(val, out.restrict_to_display_cell)) {
              error = "Line " + std::to_string(line_no) + ": invalid restrict_to_display_cell";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::OwnShip) {
          if (key == "lat_deg" || key == "lat") {
            if (!parse_double_strict(val, out.own_ship.lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid lat_deg";
              return false;
            }
          } else if (key == "lon_deg" || key == "lon") {
            if (!parse_double_strict(val, out.own_ship.lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid lon_deg";
              return false;
            }
          } else if (key == "heading_deg" || key == "heading") {
            if (!parse_double_strict(val, out.own_ship.heading_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid heading_deg";
              return false;
            }
          } else if (key == "sog_kn" || key == "sog") {
            if (!parse_double_strict(val, out.own_ship.sog_kn)) {
              error = "Line " + std::to_string(line_no) + ": invalid sog_kn";
              return false;
            }
          } else if (key == "lookahead_min") {
            if (!parse_double_strict(val, out.own_ship.lookahead_min)) {
              error = "Line " + std::to_string(line_no) + ": invalid lookahead_min";
              return false;
            }
          } else if (key == "lookahead_nm") {
            if (!parse_double_strict(val, out.own_ship.lookahead_nm)) {
              error = "Line " + std::to_string(line_no) + ": invalid lookahead_nm";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [own_ship] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Cell) {
          if (key == "cell_id" || key == "id") {
            cur_cell.cell_id = val;
          } else if (key == "min_lat_deg" || key == "min_lat") {
            if (!parse_double_strict(val, cur_cell.min_lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid min_lat_deg";
              return false;
            }
          } else if (key == "max_lat_deg" || key == "max_lat") {
            if (!parse_double_strict(val, cur_cell.max_lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid max_lat_deg";
              return false;
            }
          } else if (key == "min_lon_deg" || key == "min_lon") {
            if (!parse_double_strict(val, cur_cell.min_lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid min_lon_deg";
              return false;
            }
          } else if (key == "max_lon_deg" || key == "max_lon") {
            if (!parse_double_strict(val, cur_cell.max_lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid max_lon_deg";
              return false;
            }
          } else if (key == "max_display_scale" || key == "scale") {
            if (!parse_int_strict(val, cur_cell.max_display_scale)) {
              error = "Line " + std::to_string(line_no) + ": invalid max_display_scale";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [cell] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Contour) {
          if (key == "contour_id" || key == "id") {
            cur_contour.contour_id = val;
          } else if (key == "cell_id") {
            cur_contour.cell_id = val;
          } else if (key == "depth_m" || key == "depth") {
            if (!parse_double_strict(val, cur_contour.depth_m)) {
              error = "Line " + std::to_string(line_no) + ": invalid depth_m";
              return false;
            }
          } else if (key == "points") {
            cur_contour.points.clear();
            for (const auto& pair_str : split_char(val, ';')) {
              if (pair_str.empty()) continue;
              const auto xy = split_char(pair_str, ',');
              if (xy.size() != 2) {
                error = "Line " + std::to_string(line_no) + ": invalid point pair '" + pair_str + "'";
                return false;
              }
              double la = 0, lo = 0;
              if (!parse_double_strict(xy[0], la) || !parse_double_strict(xy[1], lo)) {
                error = "Line " + std::to_string(line_no) + ": invalid point coordinates";
                return false;
              }
              cur_contour.points.push_back({la, lo});
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [contour] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Waypoint) {
          if (key == "name") {
            cur_wp.name = val;
          } else if (key == "lat_deg" || key == "lat") {
            if (!parse_double_strict(val, cur_wp.lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid waypoint lat_deg";
              return false;
            }
          } else if (key == "lon_deg" || key == "lon") {
            if (!parse_double_strict(val, cur_wp.lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid waypoint lon_deg";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [waypoint] key '" + key + "'";
            return false;
          }
        } else {
          error = "Line " + std::to_string(line_no) + ": key outside section";
          return false;
        }
      }
    }

    if (nl == std::string_view::npos) break;
    pos = nl + 1;
  }

  flush_section();
  if (!has_scenario && out.cells.empty()) {
    error = "INI missing [scenario] or [cell] sections";
    return false;
  }
  return true;
}

bool load_safety_contour_detection_file(const std::string& path, ScdScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Unable to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_safety_contour_detection_ini(oss.str(), out, error);
}

std::string format_safety_contour_detection_summary(const SafetyContourDetectionReport& report) {
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(2);
  oss << "S-164 Safety Contour Detection Report (S-164 §7.1-§7.3)\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Mode: " << scd_eval_mode_name(report.mode)
      << " | Selected Safety Contour: " << report.selected_safety_contour_m << " m\n";
  oss << "Verdict: " << scd_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Cells: " << report.cell_count
      << " | Contours: " << report.contour_count
      << " | Legs: " << report.evaluated_leg_count
      << " | Notifications: " << report.notification_count
      << " | Crossings: " << report.crossing_count
      << " | Overrides: " << report.largest_scale_override_count
      << " | SupersededOverview: " << report.superseded_overview_contour_count << "\n";

  if (!report.notifications.empty()) {
    oss << "\nNotifications:\n";
    for (const auto& n : report.notifications) {
      oss << "  - [" << scd_notification_kind_name(n.kind) << "] " << n.contour_id
          << " eff=" << n.effective_contour_m << "m"
          << " cell=" << n.source_cell_id << " 1:" << n.source_cell_scale
          << " leg=" << n.leg_index
          << " dist=" << n.distance_nm << " NM"
          << (n.crossed ? " [CROSSED]" : "")
          << (n.overrides_display_cell ? " [OVERRIDE]" : "") << "\n";
    }
  }
  if (!report.issues.empty()) {
    oss << "\nDiagnostics:\n";
    for (const auto& iss : report.issues) {
      oss << "  - [" << (iss.severity == ScdIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
          << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
    }
  }
  return oss.str();
}

}  // namespace s100
