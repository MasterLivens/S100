#include "s100/safety_contour_wla.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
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

bool parse_regime_strict(const std::string& s, ScwCoverageRegime& out) {
  const std::string n = normalize_token(s);
  if (n == "s101only" || n == "s101") {
    out = ScwCoverageRegime::S101Only;
    return true;
  }
  if (n == "s101pluss102only" || n == "s101s102" || n == "s101pluss102") {
    out = ScwCoverageRegime::S101PlusS102Only;
    return true;
  }
  if (n == "s101pluss102pluss104" || n == "s101s102s104") {
    out = ScwCoverageRegime::S101PlusS102PlusS104;
    return true;
  }
  return false;
}

bool parse_contour_list(const std::string& s, std::vector<double>& out) {
  out.clear();
  std::string cur;
  auto flush = [&]() -> bool {
    const std::string t = trim(cur);
    cur.clear();
    if (t.empty()) return true;
    double v = 0.0;
    if (!parse_double_strict(t, v)) return false;
    out.push_back(v);
    return true;
  };
  for (char ch : s) {
    if (ch == ',' || ch == ';' || std::isspace(static_cast<unsigned char>(ch))) {
      if (!flush()) return false;
    } else {
      cur.push_back(ch);
    }
  }
  return flush();
}

double point_to_segment_distance_nm(double plat, double plon,
                                    double alat, double alon,
                                    double blat, double blon) {
  const double ref_lat = (plat + alat + blat) / 3.0;
  const double ref_lon = (plon + alon + blon) / 3.0;
  const double cos_lat = std::max(1e-6, std::cos(ref_lat * kDegToRad));

  const double px = (plon - ref_lon) * kNmPerDegLat * cos_lat;
  const double py = (plat - ref_lat) * kNmPerDegLat;
  const double ax = (alon - ref_lon) * kNmPerDegLat * cos_lat;
  const double ay = (alat - ref_lat) * kNmPerDegLat;
  const double bx = (blon - ref_lon) * kNmPerDegLat * cos_lat;
  const double by = (blat - ref_lat) * kNmPerDegLat;

  const double vx = bx - ax;
  const double vy = by - ay;
  const double len2 = vx * vx + vy * vy;
  if (len2 <= 1e-18) {
    return std::hypot(px - ax, py - ay);
  }
  double t = ((px - ax) * vx + (py - ay) * vy) / len2;
  t = std::max(0.0, std::min(1.0, t));
  return std::hypot(px - (ax + t * vx), py - (ay + t * vy));
}

void add_issue(SafetyContourWlaReport& rep, ScwIssueSeverity sev,
               const std::string& code, const std::string& subject,
               const std::string& msg) {
  rep.issues.push_back({sev, code, subject, msg});
  if (sev == ScwIssueSeverity::Invalid) {
    ++rep.invalid_count;
  } else {
    ++rep.warning_count;
  }
}

bool date_in_window(const std::string& date, const std::string& from, const std::string& to) {
  if (!is_valid_scw_iso_date(date) || !is_valid_scw_iso_date(from) ||
      !is_valid_scw_iso_date(to)) {
    return false;
  }
  return date >= from && date <= to;
}

}  // namespace

const char* scw_verdict_name(ScwVerdict v) {
  switch (v) {
    case ScwVerdict::Valid:
      return "Valid";
    case ScwVerdict::Warning:
      return "Warning";
    case ScwVerdict::Invalid:
      return "Invalid";
  }
  return "Invalid";
}

const char* scw_coverage_regime_name(ScwCoverageRegime r) {
  switch (r) {
    case ScwCoverageRegime::S101Only:
      return "S101Only";
    case ScwCoverageRegime::S101PlusS102Only:
      return "S101PlusS102Only";
    case ScwCoverageRegime::S101PlusS102PlusS104:
      return "S101PlusS102PlusS104";
  }
  return "S101Only";
}

bool is_valid_scw_iso_date(std::string_view date_str) {
  if (date_str.size() != 10) return false;
  if (date_str[4] != '-' || date_str[7] != '-') return false;
  for (size_t i = 0; i < date_str.size(); ++i) {
    if (i == 4 || i == 7) continue;
    if (!std::isdigit(static_cast<unsigned char>(date_str[i]))) return false;
  }
  const int y = std::stoi(std::string(date_str.substr(0, 4)));
  const int m = std::stoi(std::string(date_str.substr(5, 2)));
  const int d = std::stoi(std::string(date_str.substr(8, 2)));
  if (y < 1900 || y > 2200 || m < 1 || m > 12 || d < 1) return false;
  static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const bool leap = ((y % 4 == 0) && (y % 100 != 0)) || (y % 400 == 0);
  const int max_d = (m == 2 && leap) ? 29 : kDays[m - 1];
  return d <= max_d;
}

double resolve_s101_discrete_safety_contour(const std::vector<double>& contours_m,
                                            double user_safety_contour_m) {
  bool found = false;
  double best = 0.0;
  double deepest = -std::numeric_limits<double>::infinity();
  for (double c : contours_m) {
    if (!std::isfinite(c)) continue;
    deepest = std::max(deepest, c);
    if (c + 1e-9 >= user_safety_contour_m) {
      if (!found || c < best) {
        best = c;
        found = true;
      }
    }
  }
  if (found) return best;
  if (std::isfinite(deepest)) return deepest;
  return user_safety_contour_m;
}

ScwScenario builtin_s164_safety_contour_wla_scenario() {
  ScwScenario sc;
  sc.scenario_name = "S-164 §7.2.1 SafetyContourWLA Reference Suite";
  sc.user_safety_contour_m = 11.4;
  sc.detection_distance_nm = 0.1;
  sc.wla_enabled = true;
  sc.wla_area_delimited = true;
  sc.permanent_wla_indication_shown = true;
  sc.force_expired_s104 = false;
  sc.system_date = "2022-11-14";

  ScwCoverageZone z1;
  z1.zone_id = "ZONE_S101_ONLY";
  z1.regime = ScwCoverageRegime::S101Only;
  z1.min_lat_deg = 1.20;
  z1.max_lat_deg = 1.40;
  z1.min_lon_deg = 103.80;
  z1.max_lon_deg = 103.90;
  z1.s101_discrete_contours_m = {5.0, 10.0, 15.0, 20.0};
  sc.zones.push_back(z1);

  ScwCoverageZone z2;
  z2.zone_id = "ZONE_S101_S102";
  z2.regime = ScwCoverageRegime::S101PlusS102Only;
  z2.min_lat_deg = 1.20;
  z2.max_lat_deg = 1.40;
  z2.min_lon_deg = 103.90;
  z2.max_lon_deg = 104.00;
  sc.zones.push_back(z2);

  ScwCoverageZone z3;
  z3.zone_id = "ZONE_S101_S102_S104";
  z3.regime = ScwCoverageRegime::S101PlusS102PlusS104;
  z3.min_lat_deg = 1.20;
  z3.max_lat_deg = 1.40;
  z3.min_lon_deg = 104.00;
  z3.max_lon_deg = 104.10;
  z3.s104_water_level_m = -0.8;
  z3.s104_valid_from = "2022-11-13";
  z3.s104_valid_to = "2022-11-15";
  sc.zones.push_back(z3);

  // On the planned route (lat 1.30), within 0.1 NM.
  sc.samples.push_back({"SMP_S101", "ZONE_S101_ONLY", 1.30, 103.85, 12.0});
  sc.samples.push_back({"SMP_S102_DEEP", "ZONE_S101_S102", 1.30, 103.94, 12.0});
  sc.samples.push_back({"SMP_S102_SHALLOW", "ZONE_S101_S102", 1.30, 103.97, 11.0});
  sc.samples.push_back({"SMP_S104_SHOAL", "ZONE_S101_S102_S104", 1.30, 104.04, 12.0});
  sc.samples.push_back({"SMP_S104_DEEP", "ZONE_S101_S102_S104", 1.30, 104.07, 13.0});

  sc.waypoints.push_back({"WP1", 1.30, 103.82});
  sc.waypoints.push_back({"WP2", 1.30, 103.95});
  sc.waypoints.push_back({"WP3", 1.30, 104.08});
  return sc;
}

SafetyContourWlaReport evaluate_safety_contour_wla(const ScwScenario& scenario) {
  SafetyContourWlaReport rep;
  rep.scenario_name = scenario.scenario_name;
  rep.system_date = scenario.system_date;
  rep.user_safety_contour_m = scenario.user_safety_contour_m;
  rep.wla_enabled = scenario.wla_enabled;
  rep.zone_count = static_cast<int>(scenario.zones.size());
  rep.evaluated_leg_count =
      scenario.waypoints.size() >= 2 ? static_cast<int>(scenario.waypoints.size() - 1) : 0;

  if (scenario.zones.empty() || !is_valid_scw_iso_date(scenario.system_date) ||
      !std::isfinite(scenario.user_safety_contour_m) || scenario.user_safety_contour_m < 0.0 ||
      !std::isfinite(scenario.detection_distance_nm) || scenario.detection_distance_nm < 0.0 ||
      scenario.waypoints.size() < 2) {
    add_issue(rep, ScwIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "zones empty, system_date invalid, safety contour/distance invalid, or fewer than 2 waypoints");
  }

  std::set<std::string> zone_ids;
  std::map<std::string, const ScwCoverageZone*> zone_by_id;
  for (const auto& z : scenario.zones) {
    bool bad = false;
    if (z.zone_id.empty() || !zone_ids.insert(z.zone_id).second) bad = true;
    if (!valid_lat(z.min_lat_deg) || !valid_lat(z.max_lat_deg) ||
        !valid_lon(z.min_lon_deg) || !valid_lon(z.max_lon_deg) ||
        z.min_lat_deg > z.max_lat_deg || z.min_lon_deg > z.max_lon_deg) {
      bad = true;
    }
    if (z.regime == ScwCoverageRegime::S101Only) {
      if (z.s101_discrete_contours_m.empty()) bad = true;
      for (double c : z.s101_discrete_contours_m) {
        if (!std::isfinite(c) || c < 0.0) bad = true;
      }
    }
    if (z.regime == ScwCoverageRegime::S101PlusS102PlusS104) {
      if (!is_valid_scw_iso_date(z.s104_valid_from) || !is_valid_scw_iso_date(z.s104_valid_to) ||
          (is_valid_scw_iso_date(z.s104_valid_from) && is_valid_scw_iso_date(z.s104_valid_to) &&
           z.s104_valid_from > z.s104_valid_to) ||
          !std::isfinite(z.s104_water_level_m)) {
        bad = true;
      }
    }
    if (bad) {
      add_issue(rep, ScwIssueSeverity::Invalid, "InvalidZoneDefinition",
                z.zone_id.empty() ? "zone" : z.zone_id,
                "zone id empty/duplicate, bbox invalid, discrete contours invalid, or S-104 window/water level invalid");
    }
    if (!z.zone_id.empty()) zone_by_id[z.zone_id] = &z;
  }

  std::set<std::string> sample_ids;
  for (const auto& s : scenario.samples) {
    bool bad = false;
    if (s.sample_id.empty() || !sample_ids.insert(s.sample_id).second) bad = true;
    if (zone_by_id.find(s.zone_id) == zone_by_id.end()) bad = true;
    if (!valid_lat(s.lat_deg) || !valid_lon(s.lon_deg) || !std::isfinite(s.charted_depth_m)) {
      bad = true;
    }
    if (bad) {
      add_issue(rep, ScwIssueSeverity::Invalid, "InvalidSampleDefinition",
                s.sample_id.empty() ? "sample" : s.sample_id,
                "sample id empty/duplicate, unknown zone, or coordinate/depth invalid");
    }
  }
  for (const auto& wp : scenario.waypoints) {
    if (!valid_lat(wp.lat_deg) || !valid_lon(wp.lon_deg)) {
      add_issue(rep, ScwIssueSeverity::Invalid, "InvalidSampleDefinition",
                wp.name.empty() ? "waypoint" : wp.name,
                "waypoint coordinate invalid");
    }
  }

  bool any_active_wla = false;
  bool any_fallback = false;
  bool any_negative = false;
  bool expired_forced = false;

  for (const auto& z : scenario.zones) {
    ScwZoneEvaluation ev;
    ev.zone_id = z.zone_id;
    ev.declared_regime = z.regime;
    ev.effective_regime = z.regime;
    ev.wla_applied = false;
    ev.applied_water_level_m = 0.0;
    ev.s104_window_valid = false;

    if (z.regime == ScwCoverageRegime::S101Only) {
      ev.effective_threshold_m =
          resolve_s101_discrete_safety_contour(z.s101_discrete_contours_m, scenario.user_safety_contour_m);
      any_fallback = true;
      ++rep.fallback_zone_count;
    } else if (z.regime == ScwCoverageRegime::S101PlusS102Only) {
      ev.effective_threshold_m = scenario.user_safety_contour_m;
      any_fallback = true;
      ++rep.fallback_zone_count;
    } else {
      ev.s104_window_valid =
          date_in_window(scenario.system_date, z.s104_valid_from, z.s104_valid_to);
      if (scenario.wla_enabled && ev.s104_window_valid) {
        ev.effective_regime = ScwCoverageRegime::S101PlusS102PlusS104;
        ev.wla_applied = true;
        ev.applied_water_level_m = z.s104_water_level_m;
        ev.effective_threshold_m = scenario.user_safety_contour_m;
        any_active_wla = true;
        ++rep.active_wla_zone_count;
        if (z.s104_water_level_m < 0.0) {
          any_negative = true;
          ++rep.negative_wl_zone_count;
        }
      } else {
        if (scenario.wla_enabled && !ev.s104_window_valid && scenario.force_expired_s104) {
          expired_forced = true;
        }
        ev.effective_regime = ScwCoverageRegime::S101PlusS102Only;
        ev.wla_applied = false;
        ev.applied_water_level_m = 0.0;
        ev.effective_threshold_m = scenario.user_safety_contour_m;
        any_fallback = true;
        ++rep.fallback_zone_count;
      }
    }
    rep.zone_evaluations.push_back(ev);
  }

  if (scenario.wla_enabled && any_active_wla &&
      (!scenario.permanent_wla_indication_shown || !scenario.wla_area_delimited)) {
    add_issue(rep, ScwIssueSeverity::Invalid, "WlaIndicationMissingViolation", "scenario",
              "WLA is active but permanent indication or WLA area delimitation is missing");
  }
  if (expired_forced) {
    add_issue(rep, ScwIssueSeverity::Invalid, "S104TimestampExpiredViolation", "scenario",
              "S-104 validity window does not cover system_date but expired water level was forced");
  }

  if (any_active_wla && scenario.permanent_wla_indication_shown && scenario.wla_area_delimited) {
    add_issue(rep, ScwIssueSeverity::Warning, "WlaActivePermanentIndication", "scenario",
              "WLA is active; permanent WLA indication and area delimitation are shown");
  }
  if (any_fallback) {
    add_issue(rep, ScwIssueSeverity::Warning, "PartialWlaCoverageFallback", "route",
              "route traverses zones without active S-104 WLA; fell back to S-102-only or S-101 discrete contour");
  }
  if (any_negative) {
    add_issue(rep, ScwIssueSeverity::Warning, "NegativeWaterLevelShoaling", "s104",
              "negative S-104 water level reduces available depth below chart datum");
  }

  std::map<std::string, const ScwZoneEvaluation*> ev_by_id;
  for (const auto& ev : rep.zone_evaluations) {
    ev_by_id[ev.zone_id] = &ev;
  }

  if (scenario.waypoints.size() >= 2) {
    for (const auto& s : scenario.samples) {
      const auto zit = ev_by_id.find(s.zone_id);
      if (zit == ev_by_id.end()) continue;
      if (!valid_lat(s.lat_deg) || !valid_lon(s.lon_deg) || !std::isfinite(s.charted_depth_m)) {
        continue;
      }
      const ScwZoneEvaluation& ev = *zit->second;
      double best_dist = std::numeric_limits<double>::infinity();
      int best_leg = 0;
      for (size_t i = 0; i + 1 < scenario.waypoints.size(); ++i) {
        const auto& a = scenario.waypoints[i];
        const auto& b = scenario.waypoints[i + 1];
        if (!valid_lat(a.lat_deg) || !valid_lon(a.lon_deg) ||
            !valid_lat(b.lat_deg) || !valid_lon(b.lon_deg)) {
          continue;
        }
        const double d = point_to_segment_distance_nm(s.lat_deg, s.lon_deg,
                                                      a.lat_deg, a.lon_deg,
                                                      b.lat_deg, b.lon_deg);
        if (d < best_dist) {
          best_dist = d;
          best_leg = static_cast<int>(i);
        }
      }
      if (!std::isfinite(best_dist) || best_dist > scenario.detection_distance_nm + 1e-9) {
        continue;
      }
      const double effective_depth =
          ev.wla_applied ? (s.charted_depth_m + ev.applied_water_level_m) : s.charted_depth_m;
      if (effective_depth < ev.effective_threshold_m) {
        ScwCrossingAlert al;
        al.sample_id = s.sample_id;
        al.zone_id = s.zone_id;
        al.effective_regime = ev.effective_regime;
        al.leg_index = best_leg;
        al.distance_nm = best_dist;
        al.charted_depth_m = s.charted_depth_m;
        al.applied_water_level_m = ev.applied_water_level_m;
        al.effective_depth_m = effective_depth;
        al.effective_threshold_m = ev.effective_threshold_m;
        al.wla_applied = ev.wla_applied;
        rep.alerts.push_back(al);
      }
    }
  }
  rep.alert_count = static_cast<int>(rep.alerts.size());

  if (rep.invalid_count > 0) {
    rep.verdict = ScwVerdict::Invalid;
  } else if (rep.warning_count > 0) {
    rep.verdict = ScwVerdict::Warning;
  } else {
    rep.verdict = ScwVerdict::Valid;
  }
  return rep;
}

bool parse_safety_contour_wla_ini(std::string_view text, ScwScenario& out, std::string& error) {
  out = ScwScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Zone, Sample, Waypoint };
  Section sec = Section::None;
  ScwCoverageZone cur_zone;
  ScwDepthSample cur_sample;
  ScwWaypoint cur_wp;
  bool has_scenario = false;

  auto flush_section = [&]() {
    if (sec == Section::Zone) {
      out.zones.push_back(cur_zone);
      cur_zone = ScwCoverageZone{};
    } else if (sec == Section::Sample) {
      out.samples.push_back(cur_sample);
      cur_sample = ScwDepthSample{};
    } else if (sec == Section::Waypoint) {
      out.waypoints.push_back(cur_wp);
      cur_wp = ScwWaypoint{};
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
        } else if (sec_name == "zone") {
          sec = Section::Zone;
          cur_zone = ScwCoverageZone{};
        } else if (sec_name == "sample") {
          sec = Section::Sample;
          cur_sample = ScwDepthSample{};
        } else if (sec_name == "waypoint") {
          sec = Section::Waypoint;
          cur_wp = ScwWaypoint{};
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
          } else if (key == "user_safety_contour_m") {
            if (!parse_double_strict(val, out.user_safety_contour_m)) {
              error = "Line " + std::to_string(line_no) + ": invalid user_safety_contour_m";
              return false;
            }
          } else if (key == "detection_distance_nm") {
            if (!parse_double_strict(val, out.detection_distance_nm)) {
              error = "Line " + std::to_string(line_no) + ": invalid detection_distance_nm";
              return false;
            }
          } else if (key == "wla_enabled") {
            if (!parse_bool_strict(val, out.wla_enabled)) {
              error = "Line " + std::to_string(line_no) + ": invalid wla_enabled";
              return false;
            }
          } else if (key == "wla_area_delimited") {
            if (!parse_bool_strict(val, out.wla_area_delimited)) {
              error = "Line " + std::to_string(line_no) + ": invalid wla_area_delimited";
              return false;
            }
          } else if (key == "permanent_wla_indication_shown") {
            if (!parse_bool_strict(val, out.permanent_wla_indication_shown)) {
              error = "Line " + std::to_string(line_no) + ": invalid permanent_wla_indication_shown";
              return false;
            }
          } else if (key == "force_expired_s104") {
            if (!parse_bool_strict(val, out.force_expired_s104)) {
              error = "Line " + std::to_string(line_no) + ": invalid force_expired_s104";
              return false;
            }
          } else if (key == "system_date") {
            out.system_date = val;
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Zone) {
          if (key == "zone_id" || key == "id") {
            cur_zone.zone_id = val;
          } else if (key == "regime") {
            if (!parse_regime_strict(val, cur_zone.regime)) {
              error = "Line " + std::to_string(line_no) + ": invalid regime '" + val + "'";
              return false;
            }
          } else if (key == "min_lat_deg" || key == "min_lat") {
            if (!parse_double_strict(val, cur_zone.min_lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid min_lat";
              return false;
            }
          } else if (key == "max_lat_deg" || key == "max_lat") {
            if (!parse_double_strict(val, cur_zone.max_lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid max_lat";
              return false;
            }
          } else if (key == "min_lon_deg" || key == "min_lon") {
            if (!parse_double_strict(val, cur_zone.min_lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid min_lon";
              return false;
            }
          } else if (key == "max_lon_deg" || key == "max_lon") {
            if (!parse_double_strict(val, cur_zone.max_lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid max_lon";
              return false;
            }
          } else if (key == "s101_contours" || key == "s101_discrete_contours_m") {
            if (!parse_contour_list(val, cur_zone.s101_discrete_contours_m)) {
              error = "Line " + std::to_string(line_no) + ": invalid s101_contours";
              return false;
            }
          } else if (key == "s104_water_level_m") {
            if (!parse_double_strict(val, cur_zone.s104_water_level_m)) {
              error = "Line " + std::to_string(line_no) + ": invalid s104_water_level_m";
              return false;
            }
          } else if (key == "s104_valid_from") {
            cur_zone.s104_valid_from = val;
          } else if (key == "s104_valid_to") {
            cur_zone.s104_valid_to = val;
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [zone] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Sample) {
          if (key == "sample_id" || key == "id") {
            cur_sample.sample_id = val;
          } else if (key == "zone_id") {
            cur_sample.zone_id = val;
          } else if (key == "lat_deg" || key == "lat") {
            if (!parse_double_strict(val, cur_sample.lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid sample lat";
              return false;
            }
          } else if (key == "lon_deg" || key == "lon") {
            if (!parse_double_strict(val, cur_sample.lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid sample lon";
              return false;
            }
          } else if (key == "charted_depth_m" || key == "depth") {
            if (!parse_double_strict(val, cur_sample.charted_depth_m)) {
              error = "Line " + std::to_string(line_no) + ": invalid charted_depth_m";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [sample] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Waypoint) {
          if (key == "name") {
            cur_wp.name = val;
          } else if (key == "lat_deg" || key == "lat") {
            if (!parse_double_strict(val, cur_wp.lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid waypoint lat";
              return false;
            }
          } else if (key == "lon_deg" || key == "lon") {
            if (!parse_double_strict(val, cur_wp.lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid waypoint lon";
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
  if (!has_scenario && out.zones.empty()) {
    error = "INI missing [scenario] or [zone] sections";
    return false;
  }
  return true;
}

bool load_safety_contour_wla_file(const std::string& path, ScwScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Unable to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_safety_contour_wla_ini(oss.str(), out, error);
}

std::string format_safety_contour_wla_summary(const SafetyContourWlaReport& report) {
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(2);
  oss << "S-164 Safety Contour WLA Report (S-164 §7.2.1)\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << scw_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "SystemDate: " << report.system_date
      << " | UserSafetyContour: " << report.user_safety_contour_m << " m"
      << " | WLA: " << (report.wla_enabled ? "enabled" : "disabled") << "\n";
  oss << "Zones: " << report.zone_count
      << " (activeWLA=" << report.active_wla_zone_count
      << ", fallback=" << report.fallback_zone_count
      << ", negativeWL=" << report.negative_wl_zone_count << ")"
      << " | Legs: " << report.evaluated_leg_count
      << " | Alerts: " << report.alert_count << "\n";

  if (!report.zone_evaluations.empty()) {
    oss << "\nZone Evaluations:\n";
    for (const auto& z : report.zone_evaluations) {
      oss << "  - " << z.zone_id
          << " declared=" << scw_coverage_regime_name(z.declared_regime)
          << " effective=" << scw_coverage_regime_name(z.effective_regime)
          << " wla=" << (z.wla_applied ? "yes" : "no")
          << " threshold=" << z.effective_threshold_m << " m"
          << " wl=" << z.applied_water_level_m << " m\n";
    }
  }
  if (!report.alerts.empty()) {
    oss << "\nCrossing Alerts:\n";
    for (const auto& a : report.alerts) {
      oss << "  - " << a.sample_id << " zone=" << a.zone_id
          << " regime=" << scw_coverage_regime_name(a.effective_regime)
          << " leg=" << a.leg_index
          << " dist=" << a.distance_nm << " NM"
          << " charted=" << a.charted_depth_m << " m"
          << " effective=" << a.effective_depth_m << " m"
          << " threshold=" << a.effective_threshold_m << " m\n";
    }
  }
  if (!report.issues.empty()) {
    oss << "\nDiagnostics:\n";
    for (const auto& iss : report.issues) {
      oss << "  - [" << (iss.severity == ScwIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
          << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
    }
  }
  return oss.str();
}

}  // namespace s100
