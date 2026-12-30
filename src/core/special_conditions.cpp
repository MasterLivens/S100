#include "s100/special_conditions.hpp"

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

Vec2 to_local_nm(const ScPoint& p, double ref_lat_deg, double ref_lon_deg) {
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
  const double proj_x = a.x + t * vx;
  const double proj_y = a.y + t * vy;
  return std::hypot(p.x - proj_x, p.y - proj_y);
}

double segment_to_segment_dist(const Vec2& a, const Vec2& b, const Vec2& c, const Vec2& d) {
  if (segments_intersect(a, b, c, d)) return 0.0;
  double best = point_to_segment_dist(a, c, d);
  best = std::min(best, point_to_segment_dist(b, c, d));
  best = std::min(best, point_to_segment_dist(c, a, b));
  best = std::min(best, point_to_segment_dist(d, a, b));
  return best;
}

bool point_in_polygon(const Vec2& pt, const std::vector<Vec2>& poly) {
  if (poly.size() < 3) return false;
  bool inside = false;
  const size_t n = poly.size();
  for (size_t i = 0, j = n - 1; i < n; j = i++) {
    const Vec2& pi = poly[i];
    const Vec2& pj = poly[j];
    // On boundary counts as inside
    if (point_to_segment_dist(pt, pj, pi) <= 1e-9) return true;
    const bool intersect = ((pi.y > pt.y) != (pj.y > pt.y)) &&
                           (pt.x < (pj.x - pi.x) * (pt.y - pi.y) / (pj.y - pi.y) + pi.x);
    if (intersect) inside = !inside;
  }
  return inside;
}

double segment_to_polygon_distance_nm(const ScPoint& s0, const ScPoint& s1,
                                      const std::vector<ScPoint>& vertices) {
  if (vertices.size() < 3) return std::numeric_limits<double>::infinity();
  double sum_lat = s0.lat_deg + s1.lat_deg;
  double sum_lon = s0.lon_deg + s1.lon_deg;
  for (const auto& v : vertices) {
    sum_lat += v.lat_deg;
    sum_lon += v.lon_deg;
  }
  const double cnt = static_cast<double>(vertices.size() + 2);
  const double ref_lat = sum_lat / cnt;
  const double ref_lon = sum_lon / cnt;

  const Vec2 a = to_local_nm(s0, ref_lat, ref_lon);
  const Vec2 b = to_local_nm(s1, ref_lat, ref_lon);
  std::vector<Vec2> poly;
  poly.reserve(vertices.size());
  for (const auto& v : vertices) {
    poly.push_back(to_local_nm(v, ref_lat, ref_lon));
  }

  if (point_in_polygon(a, poly) || point_in_polygon(b, poly)) {
    return 0.0;
  }

  double best = std::numeric_limits<double>::infinity();
  const size_t n = poly.size();
  for (size_t i = 0; i < n; ++i) {
    const Vec2& c = poly[i];
    const Vec2& d = poly[(i + 1) % n];
    const double dist = segment_to_segment_dist(a, b, c, d);
    if (dist <= 0.0) return 0.0;
    if (dist < best) best = dist;
  }
  return best;
}

ScPoint polygon_centroid(const std::vector<ScPoint>& vertices) {
  ScPoint c{};
  if (vertices.empty()) return c;
  for (const auto& v : vertices) {
    c.lat_deg += v.lat_deg;
    c.lon_deg += v.lon_deg;
  }
  c.lat_deg /= static_cast<double>(vertices.size());
  c.lon_deg /= static_cast<double>(vertices.size());
  return c;
}

ScPoint project_point_nm(const ScPoint& origin, double cog_deg, double dist_nm) {
  const double rad = cog_deg * kDegToRad;
  const double d_north_nm = dist_nm * std::cos(rad);
  const double d_east_nm = dist_nm * std::sin(rad);
  const double d_lat = d_north_nm / kNmPerDegLat;
  const double mid_lat = std::max(-89.9, std::min(89.9, origin.lat_deg + 0.5 * d_lat));
  const double cos_lat = std::max(1e-6, std::cos(mid_lat * kDegToRad));
  const double d_lon = d_east_nm / (kNmPerDegLat * cos_lat);
  ScPoint out{origin.lat_deg + d_lat, origin.lon_deg + d_lon};
  out.lat_deg = std::max(-90.0, std::min(90.0, out.lat_deg));
  while (out.lon_deg > 180.0) out.lon_deg -= 360.0;
  while (out.lon_deg < -180.0) out.lon_deg += 360.0;
  return out;
}

std::vector<ScPoint> make_box(double min_lat, double min_lon, double max_lat, double max_lon) {
  return {{min_lat, min_lon}, {min_lat, max_lon}, {max_lat, max_lon}, {max_lat, min_lon}};
}

void add_issue(SpecialConditionsReport& rep, ScIssueSeverity sev,
               const std::string& code, const std::string& subject,
               const std::string& msg) {
  rep.issues.push_back({sev, code, subject, msg});
  if (sev == ScIssueSeverity::Invalid) {
    ++rep.invalid_count;
  } else {
    ++rep.warning_count;
  }
}

}  // namespace

const char* sc_verdict_name(ScVerdict v) {
  switch (v) {
    case ScVerdict::Valid:
      return "Valid";
    case ScVerdict::Warning:
      return "Warning";
    case ScVerdict::Invalid:
      return "Invalid";
  }
  return "Invalid";
}

const char* sc_eval_mode_name(ScEvalMode m) {
  switch (m) {
    case ScEvalMode::RoutePlanning:
      return "RoutePlanning";
    case ScEvalMode::RouteMonitoring:
      return "RouteMonitoring";
  }
  return "RoutePlanning";
}

const char* sc_area_category_name(ScAreaCategory c) {
  switch (c) {
    case ScAreaCategory::TrafficSeparationZone:
      return "TrafficSeparationZone";
    case ScAreaCategory::InshoreTrafficZone:
      return "InshoreTrafficZone";
    case ScAreaCategory::RestrictedArea:
      return "RestrictedArea";
    case ScAreaCategory::CautionArea:
      return "CautionArea";
    case ScAreaCategory::OffshoreProductionArea:
      return "OffshoreProductionArea";
    case ScAreaCategory::AreaToBeAvoided:
      return "AreaToBeAvoided";
    case ScAreaCategory::MilitaryPracticeArea:
      return "MilitaryPracticeArea";
    case ScAreaCategory::SeaplaneLandingArea:
      return "SeaplaneLandingArea";
    case ScAreaCategory::SubmarineTransitLane:
      return "SubmarineTransitLane";
    case ScAreaCategory::AnchorageArea:
      return "AnchorageArea";
    case ScAreaCategory::MarineFarmAquaculture:
      return "MarineFarmAquaculture";
    case ScAreaCategory::PSSA:
      return "PSSA";
  }
  return "RestrictedArea";
}

bool parse_sc_area_category(std::string_view name, ScAreaCategory& out) {
  const std::string norm = normalize_token(name);
  if (norm == "trafficseparationzone" || norm == "tsz" || norm == "tss") {
    out = ScAreaCategory::TrafficSeparationZone;
    return true;
  }
  if (norm == "inshoretrafficzone" || norm == "itz") {
    out = ScAreaCategory::InshoreTrafficZone;
    return true;
  }
  if (norm == "restrictedarea" || norm == "resare") {
    out = ScAreaCategory::RestrictedArea;
    return true;
  }
  if (norm == "cautionarea" || norm == "ctnare") {
    out = ScAreaCategory::CautionArea;
    return true;
  }
  if (norm == "offshoreproductionarea" || norm == "ospare") {
    out = ScAreaCategory::OffshoreProductionArea;
    return true;
  }
  if (norm == "areatobeavoided" || norm == "atba") {
    out = ScAreaCategory::AreaToBeAvoided;
    return true;
  }
  if (norm == "militarypracticearea" || norm == "mipare") {
    out = ScAreaCategory::MilitaryPracticeArea;
    return true;
  }
  if (norm == "seaplanelandingarea" || norm == "splare") {
    out = ScAreaCategory::SeaplaneLandingArea;
    return true;
  }
  if (norm == "submarinetransitlane" || norm == "subtln") {
    out = ScAreaCategory::SubmarineTransitLane;
    return true;
  }
  if (norm == "anchoragearea" || norm == "achare") {
    out = ScAreaCategory::AnchorageArea;
    return true;
  }
  if (norm == "marinefarmaquaculture" || norm == "marcul") {
    out = ScAreaCategory::MarineFarmAquaculture;
    return true;
  }
  if (norm == "pssa" || norm == "particularlysensitiveseaarea") {
    out = ScAreaCategory::PSSA;
    return true;
  }
  return false;
}

int resolve_sc_largest_scale_cell(const std::vector<ScEncCell>& cells,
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

ScScenario builtin_s164_special_conditions_scenario(ScEvalMode mode) {
  ScScenario sc;
  sc.scenario_name = (mode == ScEvalMode::RoutePlanning)
                         ? "S-164 §6.1-§6.2 Special Conditions (Route Planning)"
                         : "S-164 §6.3-§6.4 Special Conditions (Route Monitoring)";
  sc.mode = mode;
  sc.displayed_cell_id = "101AA00OVRVU.000";
  sc.display_scale = 350000;
  sc.threshold_nm = 0.1;
  sc.enabled_categories_mask = kScAllCategoriesMask;
  sc.restrict_to_display_cell = false;

  sc.cells = {
      {"101AA00OVRVU.000", 54.0, 55.5, 10.0, 12.0, 350000},
      {"101AA00ARSPC.000", 54.4, 54.9, 10.4, 11.1, 45000},
  };

  // All 12 S-164 §6.1 categories in 101AA00ARSPC.000 (1:45,000),
  // plus 1 superseded overview area in 101AA00OVRVU.000 (1:350,000).
  sc.areas = {
      {"SC01_TSZ", "101AA00ARSPC.000", ScAreaCategory::TrafficSeparationZone,
       "Traffic Separation Zone", make_box(54.58, 10.52, 54.62, 10.58)},
      {"SC02_ITZ", "101AA00ARSPC.000", ScAreaCategory::InshoreTrafficZone,
       "Inshore Traffic Zone", make_box(54.68, 10.52, 54.72, 10.58)},
      {"SC03_RES", "101AA00ARSPC.000", ScAreaCategory::RestrictedArea,
       "Restricted Area North", make_box(54.58, 10.62, 54.62, 10.68)},
      {"SC04_CTN", "101AA00ARSPC.000", ScAreaCategory::CautionArea,
       "Caution Area Shoal", make_box(54.68, 10.62, 54.72, 10.68)},
      {"SC05_OSP", "101AA00ARSPC.000", ScAreaCategory::OffshoreProductionArea,
       "Offshore Production Area", make_box(54.58, 10.72, 54.62, 10.78)},
      {"SC06_ATBA", "101AA00ARSPC.000", ScAreaCategory::AreaToBeAvoided,
       "Area To Be Avoided", make_box(54.68, 10.72, 54.72, 10.78)},
      {"SC07_MIL", "101AA00ARSPC.000", ScAreaCategory::MilitaryPracticeArea,
       "Military Practice Area", make_box(54.58, 10.82, 54.62, 10.88)},
      {"SC08_SPL", "101AA00ARSPC.000", ScAreaCategory::SeaplaneLandingArea,
       "Seaplane Landing Area", make_box(54.68, 10.82, 54.72, 10.88)},
      {"SC09_SUB", "101AA00ARSPC.000", ScAreaCategory::SubmarineTransitLane,
       "Submarine Transit Lane", make_box(54.58, 10.92, 54.62, 10.98)},
      {"SC10_ACH", "101AA00ARSPC.000", ScAreaCategory::AnchorageArea,
       "Anchorage Area East", make_box(54.68, 10.92, 54.72, 10.98)},
      {"SC11_MAR", "101AA00ARSPC.000", ScAreaCategory::MarineFarmAquaculture,
       "Marine Farm Aquaculture", make_box(54.76, 10.55, 54.80, 10.65)},
      {"SC12_PSSA", "101AA00ARSPC.000", ScAreaCategory::PSSA,
       "Particularly Sensitive Sea Area", make_box(54.76, 10.75, 54.80, 10.85)},
      {"SC_OVRVU_SUP", "101AA00OVRVU.000", ScAreaCategory::RestrictedArea,
       "Overview Restricted Area (Superseded)", make_box(54.57, 10.60, 54.63, 10.70)},
  };

  // Route Planning legs cross SC01_TSZ, SC03_RES, SC05_OSP, SC07_MIL, SC09_SUB at lat 54.60.
  sc.waypoints = {
      {"WP1", 54.60, 10.48},
      {"WP2", 54.60, 10.75},
      {"WP3", 54.60, 11.02},
  };

  // Route Monitoring own-ship heading East at lat 54.60 from lon 10.50 with 6.0 NM lookahead
  // (crosses SC01_TSZ and SC03_RES on 101AA00ARSPC.000).
  sc.own_ship = {54.60, 10.50, 90.0, 12.0, 30.0, 6.0};
  return sc;
}

SpecialConditionsReport evaluate_special_conditions(const ScScenario& scenario) {
  SpecialConditionsReport rep;
  rep.mode = scenario.mode;
  rep.scenario_name = scenario.scenario_name.empty() ? "Unnamed Scenario" : scenario.scenario_name;
  rep.cell_count = static_cast<int>(scenario.cells.size());
  rep.area_count = static_cast<int>(scenario.areas.size());

  // 1. Scenario-level validation
  if (scenario.cells.empty()) {
    add_issue(rep, ScIssueSeverity::Invalid, "InvalidScenarioConfig", "cells",
              "At least one ENC cell is required.");
  }
  if (scenario.display_scale <= 0) {
    add_issue(rep, ScIssueSeverity::Invalid, "InvalidScenarioConfig", "display_scale",
              "display_scale must be > 0.");
  }
  if (!std::isfinite(scenario.threshold_nm) || scenario.threshold_nm < 0.0) {
    add_issue(rep, ScIssueSeverity::Invalid, "InvalidScenarioConfig", "threshold_nm",
              "threshold_nm must be finite and >= 0.");
  }
  if (scenario.mode == ScEvalMode::RoutePlanning) {
    if (scenario.waypoints.size() < 2) {
      add_issue(rep, ScIssueSeverity::Invalid, "InvalidScenarioConfig", "waypoints",
                "RoutePlanning requires at least 2 waypoints.");
    }
  } else {
    const auto& os = scenario.own_ship;
    if (!std::isfinite(os.sog_kn) || os.sog_kn < 0.0 ||
        !std::isfinite(os.lookahead_min) || os.lookahead_min < 0.0 ||
        !std::isfinite(os.lookahead_nm) || os.lookahead_nm < 0.0 ||
        !std::isfinite(os.cog_deg)) {
      add_issue(rep, ScIssueSeverity::Invalid, "InvalidScenarioConfig", "own_ship",
                "own_ship kinematics must be finite and non-negative.");
    } else {
      const double eff_nm = std::max(os.lookahead_nm, os.sog_kn * os.lookahead_min / 60.0);
      if (!(eff_nm > 0.0)) {
        add_issue(rep, ScIssueSeverity::Invalid, "InvalidScenarioConfig", "own_ship",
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
      add_issue(rep, ScIssueSeverity::Invalid, "InvalidCellDefinition", subj,
                "cell_id must be non-empty.");
      ok = false;
    } else if (cell_index_by_id.count(c.cell_id) > 0) {
      add_issue(rep, ScIssueSeverity::Invalid, "InvalidCellDefinition", subj,
                "Duplicate cell_id.");
      ok = false;
    }
    if (c.max_display_scale <= 0) {
      add_issue(rep, ScIssueSeverity::Invalid, "InvalidCellDefinition", subj,
                "max_display_scale must be > 0.");
      ok = false;
    }
    if (!valid_lat(c.min_lat_deg) || !valid_lat(c.max_lat_deg) ||
        !valid_lon(c.min_lon_deg) || !valid_lon(c.max_lon_deg) ||
        c.min_lat_deg >= c.max_lat_deg || c.min_lon_deg >= c.max_lon_deg) {
      add_issue(rep, ScIssueSeverity::Invalid, "InvalidCellDefinition", subj,
                "Invalid cell geographic bounds.");
      ok = false;
    }
    if (ok) {
      cell_index_by_id[c.cell_id] = static_cast<int>(i);
    }
  }

  // 3. Area validation
  std::set<std::string> seen_areas;
  std::vector<bool> area_valid(scenario.areas.size(), true);
  for (size_t i = 0; i < scenario.areas.size(); ++i) {
    const auto& a = scenario.areas[i];
    const std::string subj = a.area_id.empty() ? ("area#" + std::to_string(i)) : a.area_id;
    if (a.area_id.empty()) {
      add_issue(rep, ScIssueSeverity::Invalid, "InvalidAreaDefinition", subj,
                "area_id must be non-empty.");
      area_valid[i] = false;
    } else if (!seen_areas.insert(a.area_id).second) {
      add_issue(rep, ScIssueSeverity::Invalid, "InvalidAreaDefinition", subj,
                "Duplicate area_id.");
      area_valid[i] = false;
    }
    if (cell_index_by_id.find(a.cell_id) == cell_index_by_id.end()) {
      add_issue(rep, ScIssueSeverity::Invalid, "InvalidAreaDefinition", subj,
                "Area cell_id does not resolve to a loaded ENC cell.");
      area_valid[i] = false;
    }
    if (a.vertices.size() < 3) {
      add_issue(rep, ScIssueSeverity::Invalid, "InvalidAreaDefinition", subj,
                "Area polygon requires at least 3 vertices.");
      area_valid[i] = false;
    } else {
      for (const auto& v : a.vertices) {
        if (!valid_lat(v.lat_deg) || !valid_lon(v.lon_deg)) {
          add_issue(rep, ScIssueSeverity::Invalid, "InvalidAreaDefinition", subj,
                    "Area polygon vertex out of geographic bounds.");
          area_valid[i] = false;
          break;
        }
      }
    }
  }

  // 4. Coordinates validation & leg construction
  struct EvalLeg {
    int leg_index{0};
    ScPoint start;
    ScPoint end;
  };
  std::vector<EvalLeg> legs;
  if (scenario.mode == ScEvalMode::RoutePlanning) {
    bool coords_ok = true;
    for (size_t i = 0; i < scenario.waypoints.size(); ++i) {
      const auto& wp = scenario.waypoints[i];
      if (!valid_lat(wp.lat_deg) || !valid_lon(wp.lon_deg)) {
        add_issue(rep, ScIssueSeverity::Invalid, "InvalidCoordinates",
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
      add_issue(rep, ScIssueSeverity::Invalid, "InvalidCoordinates", "own_ship",
                "Own-ship coordinates out of geographic bounds.");
    } else if (std::isfinite(os.cog_deg) && std::isfinite(os.sog_kn) &&
               std::isfinite(os.lookahead_min) && std::isfinite(os.lookahead_nm)) {
      const double eff_nm = std::max(os.lookahead_nm, os.sog_kn * os.lookahead_min / 60.0);
      if (eff_nm > 0.0) {
        const ScPoint p0{os.lat_deg, os.lon_deg};
        const ScPoint p1 = project_point_nm(p0, os.cog_deg, eff_nm);
        legs.push_back({0, p0, p1});
      }
    }
  }
  rep.evaluated_leg_count = static_cast<int>(legs.size());

  if (rep.invalid_count > 0) {
    rep.verdict = ScVerdict::Invalid;
    return rep;
  }

  // 5. ENC coverage check on legs
  for (const auto& leg : legs) {
    const ScPoint mid{0.5 * (leg.start.lat_deg + leg.end.lat_deg),
                      0.5 * (leg.start.lon_deg + leg.end.lon_deg)};
    const int c0 = resolve_sc_largest_scale_cell(scenario.cells, leg.start.lat_deg, leg.start.lon_deg);
    const int cm = resolve_sc_largest_scale_cell(scenario.cells, mid.lat_deg, mid.lon_deg);
    const int c1 = resolve_sc_largest_scale_cell(scenario.cells, leg.end.lat_deg, leg.end.lon_deg);
    if (c0 < 0 || cm < 0 || c1 < 0) {
      add_issue(rep, ScIssueSeverity::Warning, "NoEncCoverageOnSegment",
                "leg#" + std::to_string(leg.leg_index),
                "Segment endpoint or midpoint falls outside loaded ENC coverage.");
    }
  }

  // 6. Largest-scale authority & per-category filtering
  bool any_largest_scale_override = false;
  bool any_fallback_violation = false;
  std::set<ScAreaCategory> disabled_categories_triggered;

  for (size_t i = 0; i < scenario.areas.size(); ++i) {
    if (!area_valid[i]) continue;
    const auto& area = scenario.areas[i];
    const ScPoint centroid = polygon_centroid(area.vertices);
    const int auth_idx = resolve_sc_largest_scale_cell(scenario.cells, centroid.lat_deg, centroid.lon_deg);
    if (auth_idx >= 0 && scenario.cells[auth_idx].cell_id != area.cell_id) {
      ++rep.superseded_overview_area_count;
      continue;
    }

    const int cell_idx = cell_index_by_id[area.cell_id];
    const int source_scale = scenario.cells[cell_idx].max_display_scale;
    const bool overrides_display = (source_scale < scenario.display_scale);

    // Find closest leg to this area
    double best_dist = std::numeric_limits<double>::infinity();
    int best_leg = -1;
    for (const auto& leg : legs) {
      const double d = segment_to_polygon_distance_nm(leg.start, leg.end, area.vertices);
      if (d < best_dist) {
        best_dist = d;
        best_leg = leg.leg_index;
      }
    }

    if (best_leg >= 0 && best_dist <= scenario.threshold_nm + 1e-12) {
      const bool enabled = (scenario.enabled_categories_mask & sc_category_bit(area.category)) != 0u;
      if (!enabled) {
        ++rep.suppressed_by_filter_count;
        disabled_categories_triggered.insert(area.category);
        continue;
      }
      if (scenario.restrict_to_display_cell && overrides_display) {
        any_fallback_violation = true;
        add_issue(rep, ScIssueSeverity::Invalid, "DisplayScaleFallbackViolation", area.area_id,
                  "Scenario restricted detection to displayed cell, missing larger-scale special-condition area.");
        continue;
      }

      ScIndication ind;
      ind.area_id = area.area_id;
      ind.category = area.category;
      ind.area_name = area.name;
      ind.source_cell_id = area.cell_id;
      ind.source_cell_scale = source_scale;
      ind.leg_index = best_leg;
      ind.distance_nm = (best_dist <= 1e-12) ? 0.0 : best_dist;
      ind.overrides_display_cell = overrides_display;
      rep.indications.push_back(std::move(ind));
      if (overrides_display) {
        ++rep.largest_scale_override_count;
        any_largest_scale_override = true;
      }
    }
  }

  rep.indication_count = static_cast<int>(rep.indications.size());

  if (any_largest_scale_override) {
    add_issue(rep, ScIssueSeverity::Warning, "LargestScaleOverridesDisplayCell",
              scenario.displayed_cell_id.empty() ? "display" : scenario.displayed_cell_id,
              "Special-condition areas were detected from larger-scale ENC cell(s) overriding display scale.");
  }
  for (ScAreaCategory cat : disabled_categories_triggered) {
    add_issue(rep, ScIssueSeverity::Warning, "SpecialConditionCategoryDisabled",
              sc_area_category_name(cat),
              "Special-condition area within threshold suppressed by Mariner category toggle.");
  }
  (void)any_fallback_violation;

  if (rep.invalid_count > 0) {
    rep.verdict = ScVerdict::Invalid;
  } else if (rep.warning_count > 0) {
    rep.verdict = ScVerdict::Warning;
  } else {
    rep.verdict = ScVerdict::Valid;
  }
  return rep;
}

bool parse_special_conditions_ini(std::string_view text, ScScenario& out, std::string& error) {
  out = ScScenario{};
  error.clear();

  // Strip UTF-8 BOM if present
  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, OwnShip, Cell, Area, Waypoint };
  Section sec = Section::None;
  ScEncCell cur_cell;
  ScSpecialArea cur_area;
  ScWaypoint cur_wp;
  bool has_scenario = false;

  auto flush_section = [&]() {
    if (sec == Section::Cell) {
      out.cells.push_back(cur_cell);
      cur_cell = ScEncCell{};
    } else if (sec == Section::Area) {
      out.areas.push_back(cur_area);
      cur_area = ScSpecialArea{};
    } else if (sec == Section::Waypoint) {
      out.waypoints.push_back(cur_wp);
      cur_wp = ScWaypoint{};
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
          cur_cell = ScEncCell{};
        } else if (sec_name == "area") {
          sec = Section::Area;
          cur_area = ScSpecialArea{};
        } else if (sec_name == "waypoint") {
          sec = Section::Waypoint;
          cur_wp = ScWaypoint{};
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
              out.mode = ScEvalMode::RoutePlanning;
            } else if (m == "routemonitoring" || m == "monitoring") {
              out.mode = ScEvalMode::RouteMonitoring;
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
          } else if (key == "threshold_nm") {
            if (!parse_double_strict(val, out.threshold_nm)) {
              error = "Line " + std::to_string(line_no) + ": invalid threshold_nm";
              return false;
            }
          } else if (key == "restrict_to_display_cell") {
            if (!parse_bool_strict(val, out.restrict_to_display_cell)) {
              error = "Line " + std::to_string(line_no) + ": invalid restrict_to_display_cell";
              return false;
            }
          } else if (key == "enabled_categories") {
            const std::string norm = normalize_token(val);
            if (norm == "all") {
              out.enabled_categories_mask = kScAllCategoriesMask;
            } else if (norm == "none" || norm.empty()) {
              out.enabled_categories_mask = 0u;
            } else {
              std::uint32_t mask = 0u;
              for (const auto& tok : split_char(val, ',')) {
                if (tok.empty()) continue;
                ScAreaCategory cat;
                if (!parse_sc_area_category(tok, cat)) {
                  error = "Line " + std::to_string(line_no) + ": unknown category '" + tok + "'";
                  return false;
                }
                mask |= sc_category_bit(cat);
              }
              out.enabled_categories_mask = mask;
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
          } else if (key == "cog_deg" || key == "cog") {
            if (!parse_double_strict(val, out.own_ship.cog_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid cog_deg";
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
        } else if (sec == Section::Area) {
          if (key == "area_id" || key == "id") {
            cur_area.area_id = val;
          } else if (key == "cell_id") {
            cur_area.cell_id = val;
          } else if (key == "category") {
            if (!parse_sc_area_category(val, cur_area.category)) {
              error = "Line " + std::to_string(line_no) + ": unknown area category '" + val + "'";
              return false;
            }
          } else if (key == "name") {
            cur_area.name = val;
          } else if (key == "bbox") {
            const auto parts = split_char(val, ',');
            if (parts.size() != 4) {
              error = "Line " + std::to_string(line_no) + ": bbox requires 4 values (min_lat,min_lon,max_lat,max_lon)";
              return false;
            }
            double min_la = 0, min_lo = 0, max_la = 0, max_lo = 0;
            if (!parse_double_strict(parts[0], min_la) || !parse_double_strict(parts[1], min_lo) ||
                !parse_double_strict(parts[2], max_la) || !parse_double_strict(parts[3], max_lo)) {
              error = "Line " + std::to_string(line_no) + ": invalid bbox numbers";
              return false;
            }
            cur_area.vertices = make_box(min_la, min_lo, max_la, max_lo);
          } else if (key == "vertices") {
            cur_area.vertices.clear();
            for (const auto& pair_str : split_char(val, ';')) {
              if (pair_str.empty()) continue;
              const auto xy = split_char(pair_str, ',');
              if (xy.size() != 2) {
                error = "Line " + std::to_string(line_no) + ": invalid vertex pair '" + pair_str + "'";
                return false;
              }
              double la = 0, lo = 0;
              if (!parse_double_strict(xy[0], la) || !parse_double_strict(xy[1], lo)) {
                error = "Line " + std::to_string(line_no) + ": invalid vertex coordinates";
                return false;
              }
              cur_area.vertices.push_back({la, lo});
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [area] key '" + key + "'";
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

bool load_special_conditions_file(const std::string& path, ScScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Unable to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_special_conditions_ini(oss.str(), out, error);
}

std::string format_special_conditions_summary(const SpecialConditionsReport& report) {
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(3);
  oss << "S-164 Special Conditions Report (S-164 §6.1-§6.4)\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Mode: " << sc_eval_mode_name(report.mode) << "\n";
  oss << "Verdict: " << sc_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Cells: " << report.cell_count
      << " | Areas: " << report.area_count
      << " | Legs: " << report.evaluated_leg_count
      << " | Indications: " << report.indication_count
      << " | Suppressed: " << report.suppressed_by_filter_count
      << " | Overrides: " << report.largest_scale_override_count
      << " | SupersededOverview: " << report.superseded_overview_area_count << "\n";

  if (!report.indications.empty()) {
    oss << "\nIndications:\n";
    for (const auto& ind : report.indications) {
      oss << "  - [" << ind.area_id << "] " << sc_area_category_name(ind.category)
          << " (" << ind.area_name << ") cell=" << ind.source_cell_id
          << " 1:" << ind.source_cell_scale
          << " leg=" << ind.leg_index
          << " dist=" << ind.distance_nm << " NM"
          << (ind.overrides_display_cell ? " [OVERRIDE]" : "") << "\n";
    }
  }
  if (!report.issues.empty()) {
    oss << "\nDiagnostics:\n";
    for (const auto& iss : report.issues) {
      oss << "  - [" << (iss.severity == ScIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
          << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
    }
  }
  return oss.str();
}

}  // namespace s100
