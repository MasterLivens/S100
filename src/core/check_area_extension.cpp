#include "s100/check_area_extension.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <sstream>
#include <utility>

namespace s100 {

namespace {

constexpr double kPi = 3.14159265358979323846;

std::string trim(const std::string& s) {
  std::size_t b = 0;
  while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  std::size_t e = s.size();
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

std::string to_lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

bool valid_rect(const CheckAreaRect& r) {
  return std::isfinite(r.min_x_m) && std::isfinite(r.min_y_m) &&
         std::isfinite(r.max_x_m) && std::isfinite(r.max_y_m) &&
         r.max_x_m > r.min_x_m && r.max_y_m > r.min_y_m;
}

bool point_in_rect(double x, double y, const CheckAreaRect& r) {
  return x >= r.min_x_m - 1e-9 && x <= r.max_x_m + 1e-9 &&
         y >= r.min_y_m - 1e-9 && y <= r.max_y_m + 1e-9;
}

void add_rect_intersections(double x0, double y0, double x1, double y1,
                            const CheckAreaRect& r, std::vector<double>& ts) {
  const double dx = x1 - x0;
  const double dy = y1 - y0;
  if (std::abs(dx) > 1e-12) {
    for (double xb : {r.min_x_m, r.max_x_m}) {
      const double t = (xb - x0) / dx;
      if (t > 1e-9 && t < 1.0 - 1e-9) {
        const double y = y0 + t * dy;
        if (y >= r.min_y_m - 1e-9 && y <= r.max_y_m + 1e-9) ts.push_back(t);
      }
    }
  }
  if (std::abs(dy) > 1e-12) {
    for (double yb : {r.min_y_m, r.max_y_m}) {
      const double t = (yb - y0) / dy;
      if (t > 1e-9 && t < 1.0 - 1e-9) {
        const double x = x0 + t * dx;
        if (x >= r.min_x_m - 1e-9 && x <= r.max_x_m + 1e-9) ts.push_back(t);
      }
    }
  }
}

double point_to_segment_dist(double px, double py, double x0, double y0, double x1, double y1) {
  const double vx = x1 - x0;
  const double vy = y1 - y0;
  const double len2 = vx * vx + vy * vy;
  if (len2 <= 1e-18) return std::hypot(px - x0, py - y0);
  const double t = std::clamp(((px - x0) * vx + (py - y0) * vy) / len2, 0.0, 1.0);
  return std::hypot(px - (x0 + t * vx), py - (y0 + t * vy));
}

std::string fmt_num(double v) {
  char buf[64];
  std::snprintf(buf, sizeof(buf), "%.2f", std::abs(v) < 1e-9 ? 0.0 : v);
  std::string s(buf);
  while (s.find('.') != std::string::npos && s.back() == '0') s.pop_back();
  if (!s.empty() && s.back() == '.') s.pop_back();
  return s;
}

const char* source_name(ExtensionSource s) {
  switch (s) {
    case ExtensionSource::Disabled: return "Disabled";
    case ExtensionSource::S101Table3: return "S101_Table3";
    case ExtensionSource::S101ExplicitHpu: return "S101_ExplicitHPU";
    case ExtensionSource::S102Qbc: return "S102_QBC";
    case ExtensionSource::S101FallbackFromS102: return "S101_Fallback";
    case ExtensionSource::S102QbcPlusS104: return "S102_QBC+S104";
    case ExtensionSource::S101FallbackPlusS104: return "S101_Fallback+S104";
  }
  return "Disabled";
}

const char* status_name(HazardCheckStatus st) {
  switch (st) {
    case HazardCheckStatus::Clear: return "CLEAR";
    case HazardCheckStatus::BaseHit: return "BASE_HIT";
    case HazardCheckStatus::ExtendedOnly: return "EXTENDED_ONLY";
  }
  return "CLEAR";
}

bool parse_bool(const std::string& raw, bool* out) {
  const std::string v = to_lower(trim(raw));
  if (v == "1" || v == "true" || v == "yes" || v == "on") { *out = true; return true; }
  if (v == "0" || v == "false" || v == "no" || v == "off") { *out = false; return true; }
  return false;
}

bool parse_double(const std::string& raw, double* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  char* endp = nullptr;
  const double v = std::strtod(s.c_str(), &endp);
  if (endp != s.c_str() + s.size() || !std::isfinite(v)) return false;
  *out = v;
  return true;
}

bool parse_catzoc(const std::string& raw, CatzocCategory* out) {
  const std::string v = to_lower(trim(raw));
  if (v == "a1" || v == "1") { *out = CatzocCategory::A1; return true; }
  if (v == "a2" || v == "2") { *out = CatzocCategory::A2; return true; }
  if (v == "b" || v == "3") { *out = CatzocCategory::B; return true; }
  if (v == "c" || v == "4") { *out = CatzocCategory::C; return true; }
  if (v == "d" || v == "5") { *out = CatzocCategory::D; return true; }
  if (v == "u" || v == "6") { *out = CatzocCategory::U; return true; }
  return false;
}

} // namespace

double catzoc_table3_extension_m(CatzocCategory catzoc) {
  switch (catzoc) {
    case CatzocCategory::A1: return 5.0;
    case CatzocCategory::A2: return 20.0;
    case CatzocCategory::B: return 50.0;
    case CatzocCategory::C: return 500.0;
    case CatzocCategory::D: return 500.0;
    case CatzocCategory::U: return 500.0;
  }
  return 500.0;
}

CheckAreaExtensionReport evaluate_check_area_extension(const CheckAreaExtensionScenario& scenario) {
  CheckAreaExtensionReport rep;
  rep.config = scenario.config;

  struct Leg { double x0, y0, x1, y1; };
  std::vector<Leg> legs;
  if (scenario.config.mode == CheckAreaMode::RoutePlan) {
    for (std::size_t i = 0; i + 1 < scenario.waypoints.size(); ++i) {
      legs.push_back({scenario.waypoints[i].x_m, scenario.waypoints[i].y_m,
                      scenario.waypoints[i + 1].x_m, scenario.waypoints[i + 1].y_m});
    }
  } else {
    const auto& os = scenario.own_ship;
    const double dist = (os.lookahead_distance_m > 0.0)
                            ? os.lookahead_distance_m
                            : std::max(0.0, os.speed_mps * os.lookahead_time_s);
    const double rad = os.course_deg * (kPi / 180.0);
    legs.push_back({os.x_m, os.y_m, os.x_m + dist * std::sin(rad), os.y_m + dist * std::cos(rad)});
  }

  double s_accum = 0.0;
  for (std::size_t li = 0; li < legs.size(); ++li) {
    const auto& leg = legs[li];
    const double leg_len = std::hypot(leg.x1 - leg.x0, leg.y1 - leg.y0);
    if (leg_len <= 1e-9) continue;

    std::vector<double> ts = {0.0, 1.0};
    for (const auto& z : scenario.s101_zones) add_rect_intersections(leg.x0, leg.y0, leg.x1, leg.y1, z.bounds, ts);
    for (const auto& z : scenario.s102_zones) add_rect_intersections(leg.x0, leg.y0, leg.x1, leg.y1, z.bounds, ts);
    for (const auto& z : scenario.s104_zones) add_rect_intersections(leg.x0, leg.y0, leg.x1, leg.y1, z.bounds, ts);

    std::sort(ts.begin(), ts.end());
    ts.erase(std::unique(ts.begin(), ts.end(),
                         [](double a, double b) { return std::abs(a - b) <= 1e-9; }),
             ts.end());

    for (std::size_t k = 0; k + 1 < ts.size(); ++k) {
      const double t0 = ts[k], t1 = ts[k + 1];
      if (t1 - t0 <= 1e-9) continue;
      const double tm = 0.5 * (t0 + t1);
      const double mx = leg.x0 + tm * (leg.x1 - leg.x0);
      const double my = leg.y0 + tm * (leg.y1 - leg.y0);

      CheckAreaSegmentResult seg;
      seg.leg_index = li;
      seg.s_start_m = s_accum + t0 * leg_len;
      seg.s_end_m = s_accum + t1 * leg_len;
      seg.start_x_m = leg.x0 + t0 * (leg.x1 - leg.x0);
      seg.start_y_m = leg.y0 + t0 * (leg.y1 - leg.y0);
      seg.end_x_m = leg.x0 + t1 * (leg.x1 - leg.x0);
      seg.end_y_m = leg.y0 + t1 * (leg.y1 - leg.y0);

      if (!scenario.config.take_accuracy_into_account) {
        seg.source = ExtensionSource::Disabled;
        seg.total_extension_m = 0.0;
      } else {
        // S-101 baseline (§12.10.7 & Table 3)
        bool has_s101 = false;
        double best_s101 = 500.0;
        ExtensionSource s101_src = ExtensionSource::S101Table3;
        std::string s101_id;
        for (const auto& z : scenario.s101_zones) {
          if (!point_in_rect(mx, my, z.bounds)) continue;
          const bool expl = z.horizontal_position_uncertainty_m.has_value() &&
                            *z.horizontal_position_uncertainty_m >= 0.0;
          const double val = expl ? *z.horizontal_position_uncertainty_m
                                  : catzoc_table3_extension_m(z.catzoc);
          if (!has_s101 || val > best_s101) {
            best_s101 = val;
            s101_src = expl ? ExtensionSource::S101ExplicitHpu : ExtensionSource::S101Table3;
            s101_id = z.id;
            has_s101 = true;
          }
        }
        seg.s101_zone_id = s101_id;
        seg.s101_ext_m = best_s101;

        if (scenario.config.depth_data_mode == DepthDataMode::S101Only) {
          seg.source = s101_src;
          seg.total_extension_m = best_s101;
        } else {
          // S-102 QBC substitution & fallback (§12.10.8)
          bool has_s102_unc = false;
          double best_s102 = 0.0;
          std::string s102_id;
          for (const auto& z : scenario.s102_zones) {
            if (!point_in_rect(mx, my, z.bounds)) continue;
            if (z.uncertainty_fixed_m.has_value() && *z.uncertainty_fixed_m >= 0.0) {
              if (!has_s102_unc || *z.uncertainty_fixed_m > best_s102) {
                best_s102 = *z.uncertainty_fixed_m;
                s102_id = z.id;
                has_s102_unc = true;
              }
            }
          }
          seg.s102_zone_id = s102_id;
          seg.s102_ext_m = has_s102_unc ? best_s102 : 0.0;

          double base_ext = has_s102_unc ? best_s102 : best_s101;
          bool has_s104_unc = false;
          double best_s104 = 0.0;
          std::string s104_id;
          if (scenario.config.depth_data_mode == DepthDataMode::S102AndS104Adjusted) {
            for (const auto& z : scenario.s104_zones) {
              if (!point_in_rect(mx, my, z.bounds)) continue;
              if (z.uncertainty_fixed_m.has_value() && *z.uncertainty_fixed_m >= 0.0) {
                if (!has_s104_unc || *z.uncertainty_fixed_m > best_s104) {
                  best_s104 = *z.uncertainty_fixed_m;
                  s104_id = z.id;
                  has_s104_unc = true;
                }
              }
            }
          }
          seg.s104_zone_id = s104_id;
          seg.s104_add_m = has_s104_unc ? best_s104 : 0.0;

          if (has_s102_unc && has_s104_unc) {
            seg.source = ExtensionSource::S102QbcPlusS104;
            seg.total_extension_m = base_ext + best_s104;
          } else if (has_s102_unc) {
            seg.source = ExtensionSource::S102Qbc;
            seg.total_extension_m = base_ext;
          } else if (has_s104_unc) {
            seg.source = ExtensionSource::S101FallbackPlusS104;
            seg.total_extension_m = base_ext + best_s104;
          } else {
            seg.source = ExtensionSource::S101FallbackFromS102;
            seg.total_extension_m = base_ext;
          }
        }
      }

      seg.effective_distance_m = scenario.config.base_distance_m + seg.total_extension_m;

      // Merge adjacent identical segments on same leg
      if (!rep.segments.empty() && rep.segments.back().leg_index == seg.leg_index &&
          rep.segments.back().source == seg.source &&
          std::abs(rep.segments.back().total_extension_m - seg.total_extension_m) <= 1e-9 &&
          rep.segments.back().s101_zone_id == seg.s101_zone_id &&
          rep.segments.back().s102_zone_id == seg.s102_zone_id &&
          rep.segments.back().s104_zone_id == seg.s104_zone_id) {
        rep.segments.back().s_end_m = seg.s_end_m;
        rep.segments.back().end_x_m = seg.end_x_m;
        rep.segments.back().end_y_m = seg.end_y_m;
      } else {
        rep.segments.push_back(std::move(seg));
      }
    }
    s_accum += leg_len;
  }

  // Summary counters
  if (!rep.segments.empty()) {
    rep.min_effective_distance_m = rep.segments.front().effective_distance_m;
    rep.max_effective_distance_m = rep.segments.front().effective_distance_m;
  }
  for (std::size_t i = 0; i < rep.segments.size(); ++i) {
    const auto& s = rep.segments[i];
    rep.min_effective_distance_m = std::min(rep.min_effective_distance_m, s.effective_distance_m);
    rep.max_effective_distance_m = std::max(rep.max_effective_distance_m, s.effective_distance_m);
    if (s.source == ExtensionSource::S101FallbackFromS102 ||
        s.source == ExtensionSource::S101FallbackPlusS104) {
      ++rep.s101_fallback_segment_count;
    }
    if (s.source == ExtensionSource::S102QbcPlusS104 ||
        s.source == ExtensionSource::S101FallbackPlusS104) {
      ++rep.s104_additive_segment_count;
    }
    if (i > 0) {
      const auto& prev = rep.segments[i - 1];
      if (prev.source != s.source ||
          std::abs(prev.total_extension_m - s.total_extension_m) > 1e-9) {
        ++rep.boundary_transition_count;
      }
    }
  }

  // Fig 9 Hazard evaluation
  for (const auto& hz : scenario.hazards) {
    CheckAreaHazardResult hr;
    hr.hazard_id = hz.id;
    hr.hazard_name = hz.name;

    double best_overall_dist = std::numeric_limits<double>::infinity();
    std::size_t best_overall_idx = 0;
    double best_base_dist = std::numeric_limits<double>::infinity();
    std::size_t best_base_idx = 0;
    bool hit_base = false;
    double best_ext_dist = std::numeric_limits<double>::infinity();
    std::size_t best_ext_idx = 0;
    bool hit_ext = false;

    for (std::size_t i = 0; i < rep.segments.size(); ++i) {
      const auto& s = rep.segments[i];
      const double d = point_to_segment_dist(hz.x_m, hz.y_m,
                                             s.start_x_m, s.start_y_m,
                                             s.end_x_m, s.end_y_m);
      if (d < best_overall_dist) {
        best_overall_dist = d;
        best_overall_idx = i;
      }
      if (d <= scenario.config.base_distance_m + 1e-9 && d < best_base_dist) {
        best_base_dist = d;
        best_base_idx = i;
        hit_base = true;
      }
      if (d <= s.effective_distance_m + 1e-9 && d < best_ext_dist) {
        best_ext_dist = d;
        best_ext_idx = i;
        hit_ext = true;
      }
    }

    if (hit_base) {
      hr.min_distance_m = best_base_dist;
      hr.controlling_segment_index = best_base_idx;
      hr.segment_effective_distance_m = rep.segments[best_base_idx].effective_distance_m;
      hr.in_base_check_area = true;
      hr.in_extended_check_area = true;
      hr.extended_only = false;
      hr.status = HazardCheckStatus::BaseHit;
      ++rep.base_hit_count;
    } else if (hit_ext) {
      hr.min_distance_m = best_ext_dist;
      hr.controlling_segment_index = best_ext_idx;
      hr.segment_effective_distance_m = rep.segments[best_ext_idx].effective_distance_m;
      hr.in_base_check_area = false;
      hr.in_extended_check_area = true;
      hr.extended_only = true;
      hr.status = HazardCheckStatus::ExtendedOnly;
      ++rep.extended_only_hit_count;
    } else {
      hr.min_distance_m = rep.segments.empty() ? 0.0 : best_overall_dist;
      hr.controlling_segment_index = best_overall_idx;
      hr.segment_effective_distance_m =
          rep.segments.empty() ? scenario.config.base_distance_m
                               : rep.segments[best_overall_idx].effective_distance_m;
      hr.status = HazardCheckStatus::Clear;
    }
    rep.hazards.push_back(std::move(hr));
  }

  return rep;
}

bool parse_check_area_extension_spec_text(const std::string& text,
                                          CheckAreaExtensionScenario* out,
                                          std::string* error) {
  auto fail = [&](const std::string& msg) -> bool {
    if (error) *error = msg;
    return false;
  };
  if (!out) return fail("null output pointer");

  CheckAreaExtensionScenario sc;
  bool has_cfg = false, has_os = false;

  enum class Sec { None, CheckArea, Waypoint, OwnShip, S101Zoc, S102Qbc, S104Unc, Hazard };
  Sec sec = Sec::None;

  CheckAreaWaypoint cur_wp;
  bool wp_x = false, wp_y = false;
  bool os_x = false, os_y = false, os_c = false;
  S101ZocZoneSpec cur_101;
  bool z1_x0 = false, z1_y0 = false, z1_x1 = false, z1_y1 = false;
  S102QbcZoneSpec cur_102;
  bool z2_x0 = false, z2_y0 = false, z2_x1 = false, z2_y1 = false;
  S104UncertaintyZoneSpec cur_104;
  bool z4_x0 = false, z4_y0 = false, z4_x1 = false, z4_y1 = false;
  CheckAreaHazardSpec cur_hz;
  bool hz_x = false, hz_y = false;

  auto flush = [&]() -> bool {
    if (sec == Sec::CheckArea) {
      if (sc.config.base_distance_m <= 0.0) return fail("[check_area] base_distance_m must be > 0");
      has_cfg = true;
    } else if (sec == Sec::Waypoint) {
      if (cur_wp.id.empty() || !(wp_x && wp_y)) return fail("[waypoint] requires id, x_m, y_m");
      sc.waypoints.push_back(std::move(cur_wp));
      cur_wp = CheckAreaWaypoint{};
      wp_x = wp_y = false;
    } else if (sec == Sec::OwnShip) {
      if (!(os_x && os_y && os_c)) return fail("[own_ship] requires x_m, y_m, course_deg");
      const double la = (sc.own_ship.lookahead_distance_m > 0.0)
                            ? sc.own_ship.lookahead_distance_m
                            : (sc.own_ship.speed_mps * sc.own_ship.lookahead_time_s);
      if (la <= 0.0) return fail("[own_ship] requires positive lookahead_distance_m or speed_mps*lookahead_time_s");
      has_os = true;
    } else if (sec == Sec::S101Zoc) {
      if (cur_101.id.empty() || !(z1_x0 && z1_y0 && z1_x1 && z1_y1) || !valid_rect(cur_101.bounds)) {
        return fail("[s101_zoc] invalid bounds or id");
      }
      sc.s101_zones.push_back(std::move(cur_101));
      cur_101 = S101ZocZoneSpec{};
      z1_x0 = z1_y0 = z1_x1 = z1_y1 = false;
    } else if (sec == Sec::S102Qbc) {
      if (cur_102.id.empty() || !(z2_x0 && z2_y0 && z2_x1 && z2_y1) || !valid_rect(cur_102.bounds)) {
        return fail("[s102_qbc] invalid bounds or id");
      }
      sc.s102_zones.push_back(std::move(cur_102));
      cur_102 = S102QbcZoneSpec{};
      z2_x0 = z2_y0 = z2_x1 = z2_y1 = false;
    } else if (sec == Sec::S104Unc) {
      if (cur_104.id.empty() || !(z4_x0 && z4_y0 && z4_x1 && z4_y1) || !valid_rect(cur_104.bounds)) {
        return fail("[s104_unc] invalid bounds or id");
      }
      sc.s104_zones.push_back(std::move(cur_104));
      cur_104 = S104UncertaintyZoneSpec{};
      z4_x0 = z4_y0 = z4_x1 = z4_y1 = false;
    } else if (sec == Sec::Hazard) {
      if (cur_hz.id.empty() || cur_hz.name.empty() || !(hz_x && hz_y)) {
        return fail("[hazard] requires id, name, x_m, y_m");
      }
      sc.hazards.push_back(std::move(cur_hz));
      cur_hz = CheckAreaHazardSpec{};
      hz_x = hz_y = false;
    }
    return true;
  };

  std::istringstream iss(text);
  std::string line;
  int line_no = 0;
  while (std::getline(iss, line)) {
    ++line_no;
    if (line_no == 1 && line.size() >= 3 &&
        static_cast<unsigned char>(line[0]) == 0xEF &&
        static_cast<unsigned char>(line[1]) == 0xBB &&
        static_cast<unsigned char>(line[2]) == 0xBF) {
      line.erase(0, 3);
    }
    const std::string t = trim(line);
    if (t.empty() || t[0] == '#' || t[0] == ';') continue;

    if (t.front() == '[' && t.back() == ']') {
      if (!flush()) return false;
      const std::string name = to_lower(trim(t.substr(1, t.size() - 2)));
      if (name == "check_area") sec = Sec::CheckArea;
      else if (name == "waypoint") sec = Sec::Waypoint;
      else if (name == "own_ship") sec = Sec::OwnShip;
      else if (name == "s101_zoc") sec = Sec::S101Zoc;
      else if (name == "s102_qbc") sec = Sec::S102Qbc;
      else if (name == "s104_unc") sec = Sec::S104Unc;
      else if (name == "hazard") sec = Sec::Hazard;
      else return fail("line " + std::to_string(line_no) + ": unknown section [" + name + "]");
      continue;
    }

    if (sec == Sec::None) return fail("line " + std::to_string(line_no) + ": key outside section");
    const std::size_t eq = t.find('=');
    if (eq == std::string::npos) return fail("line " + std::to_string(line_no) + ": expected key = value");
    const std::string k = to_lower(trim(t.substr(0, eq)));
    const std::string v = trim(t.substr(eq + 1));

    if (sec == Sec::CheckArea) {
      if (k == "mode") {
        const std::string lv = to_lower(v);
        if (lv == "route_plan") sc.config.mode = CheckAreaMode::RoutePlan;
        else if (lv == "route_monitor") sc.config.mode = CheckAreaMode::RouteMonitor;
        else return fail("invalid mode '" + v + "'");
      } else if (k == "depth_mode") {
        const std::string lv = to_lower(v);
        if (lv == "s101_only") sc.config.depth_data_mode = DepthDataMode::S101Only;
        else if (lv == "s102_substituted") sc.config.depth_data_mode = DepthDataMode::S102Substituted;
        else if (lv == "s102_s104_adjusted") sc.config.depth_data_mode = DepthDataMode::S102AndS104Adjusted;
        else return fail("invalid depth_mode '" + v + "'");
      } else if (k == "take_accuracy") {
        if (!parse_bool(v, &sc.config.take_accuracy_into_account)) return fail("invalid take_accuracy");
      } else if (k == "base_distance_m") {
        if (!parse_double(v, &sc.config.base_distance_m) || sc.config.base_distance_m <= 0.0) {
          return fail("invalid base_distance_m");
        }
      } else {
        return fail("line " + std::to_string(line_no) + ": unknown [check_area] key '" + k + "'");
      }
    } else if (sec == Sec::Waypoint) {
      if (k == "id") cur_wp.id = v;
      else if (k == "x_m") { if (!parse_double(v, &cur_wp.x_m)) return fail("invalid x_m"); wp_x = true; }
      else if (k == "y_m") { if (!parse_double(v, &cur_wp.y_m)) return fail("invalid y_m"); wp_y = true; }
      else return fail("line " + std::to_string(line_no) + ": unknown [waypoint] key '" + k + "'");
    } else if (sec == Sec::OwnShip) {
      if (k == "x_m") { if (!parse_double(v, &sc.own_ship.x_m)) return fail("invalid x_m"); os_x = true; }
      else if (k == "y_m") { if (!parse_double(v, &sc.own_ship.y_m)) return fail("invalid y_m"); os_y = true; }
      else if (k == "course_deg") { if (!parse_double(v, &sc.own_ship.course_deg)) return fail("invalid course_deg"); os_c = true; }
      else if (k == "lookahead_distance_m") { if (!parse_double(v, &sc.own_ship.lookahead_distance_m)) return fail("invalid lookahead_distance_m"); }
      else if (k == "speed_mps") { if (!parse_double(v, &sc.own_ship.speed_mps)) return fail("invalid speed_mps"); }
      else if (k == "lookahead_time_s") { if (!parse_double(v, &sc.own_ship.lookahead_time_s)) return fail("invalid lookahead_time_s"); }
      else return fail("line " + std::to_string(line_no) + ": unknown [own_ship] key '" + k + "'");
    } else if (sec == Sec::S101Zoc) {
      if (k == "id") cur_101.id = v;
      else if (k == "min_x") { if (!parse_double(v, &cur_101.bounds.min_x_m)) return fail("invalid min_x"); z1_x0 = true; }
      else if (k == "min_y") { if (!parse_double(v, &cur_101.bounds.min_y_m)) return fail("invalid min_y"); z1_y0 = true; }
      else if (k == "max_x") { if (!parse_double(v, &cur_101.bounds.max_x_m)) return fail("invalid max_x"); z1_x1 = true; }
      else if (k == "max_y") { if (!parse_double(v, &cur_101.bounds.max_y_m)) return fail("invalid max_y"); z1_y1 = true; }
      else if (k == "catzoc") { if (!parse_catzoc(v, &cur_101.catzoc)) return fail("invalid catzoc '" + v + "'"); }
      else if (k == "hpu_m") {
        double hv = 0.0;
        if (!parse_double(v, &hv) || hv < 0.0) return fail("invalid negative or malformed hpu_m");
        cur_101.horizontal_position_uncertainty_m = hv;
      } else return fail("line " + std::to_string(line_no) + ": unknown [s101_zoc] key '" + k + "'");
    } else if (sec == Sec::S102Qbc) {
      if (k == "id") cur_102.id = v;
      else if (k == "min_x") { if (!parse_double(v, &cur_102.bounds.min_x_m)) return fail("invalid min_x"); z2_x0 = true; }
      else if (k == "min_y") { if (!parse_double(v, &cur_102.bounds.min_y_m)) return fail("invalid min_y"); z2_y0 = true; }
      else if (k == "max_x") { if (!parse_double(v, &cur_102.bounds.max_x_m)) return fail("invalid max_x"); z2_x1 = true; }
      else if (k == "max_y") { if (!parse_double(v, &cur_102.bounds.max_y_m)) return fail("invalid max_y"); z2_y1 = true; }
      else if (k == "uncertainty_fixed_m") {
        double uv = 0.0;
        if (!parse_double(v, &uv) || uv < 0.0) return fail("invalid negative or malformed uncertainty_fixed_m");
        cur_102.uncertainty_fixed_m = uv;
      } else return fail("line " + std::to_string(line_no) + ": unknown [s102_qbc] key '" + k + "'");
    } else if (sec == Sec::S104Unc) {
      if (k == "id") cur_104.id = v;
      else if (k == "min_x") { if (!parse_double(v, &cur_104.bounds.min_x_m)) return fail("invalid min_x"); z4_x0 = true; }
      else if (k == "min_y") { if (!parse_double(v, &cur_104.bounds.min_y_m)) return fail("invalid min_y"); z4_y0 = true; }
      else if (k == "max_x") { if (!parse_double(v, &cur_104.bounds.max_x_m)) return fail("invalid max_x"); z4_x1 = true; }
      else if (k == "max_y") { if (!parse_double(v, &cur_104.bounds.max_y_m)) return fail("invalid max_y"); z4_y1 = true; }
      else if (k == "uncertainty_fixed_m") {
        double uv = 0.0;
        if (!parse_double(v, &uv) || uv < 0.0) return fail("invalid negative or malformed uncertainty_fixed_m");
        cur_104.uncertainty_fixed_m = uv;
      } else return fail("line " + std::to_string(line_no) + ": unknown [s104_unc] key '" + k + "'");
    } else if (sec == Sec::Hazard) {
      if (k == "id") cur_hz.id = v;
      else if (k == "name") cur_hz.name = v;
      else if (k == "x_m") { if (!parse_double(v, &cur_hz.x_m)) return fail("invalid x_m"); hz_x = true; }
      else if (k == "y_m") { if (!parse_double(v, &cur_hz.y_m)) return fail("invalid y_m"); hz_y = true; }
      else return fail("line " + std::to_string(line_no) + ": unknown [hazard] key '" + k + "'");
    }
  }

  if (!flush()) return false;
  if (!has_cfg) return fail("missing required [check_area] section");
  if (sc.config.mode == CheckAreaMode::RoutePlan && sc.waypoints.size() < 2) {
    return fail("RoutePlan requires at least 2 [waypoint] sections");
  }
  if (sc.config.mode == CheckAreaMode::RouteMonitor && !has_os) {
    return fail("RouteMonitor requires [own_ship] section");
  }

  *out = std::move(sc);
  return true;
}

bool load_check_area_extension_spec_file(const std::filesystem::path& path,
                                         CheckAreaExtensionScenario* out,
                                         std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "cannot open file: " + path.string();
    return false;
  }
  std::ostringstream ss;
  ss << ifs.rdbuf();
  return parse_check_area_extension_spec_text(ss.str(), out, error);
}

std::string format_check_area_extension_text(const CheckAreaExtensionReport& report) {
  std::ostringstream oss;
  oss << "=== IHO S-98 §12.10.6-§12.10.9 Check Area Accuracy Extension Report ===\n";
  oss << "Mode: " << (report.config.mode == CheckAreaMode::RoutePlan ? "RoutePlan" : "RouteMonitor") << "\n";
  oss << "Depth Mode: "
      << (report.config.depth_data_mode == DepthDataMode::S101Only
              ? "S-101 Only"
              : (report.config.depth_data_mode == DepthDataMode::S102Substituted
                     ? "S-102 Substituted"
                     : "S-102 + S-104 Adjusted"))
      << "\n";
  oss << "Take Accuracy Into Account: "
      << (report.config.take_accuracy_into_account ? "ON" : "OFF") << "\n";
  oss << "Base Distance: " << fmt_num(report.config.base_distance_m) << " m\n";
  oss << "Effective Range: " << fmt_num(report.min_effective_distance_m) << " .. "
      << fmt_num(report.max_effective_distance_m) << " m\n";
  oss << "Boundary Transitions: " << report.boundary_transition_count << "\n";
  oss << "S-101 Fallback Segments: " << report.s101_fallback_segment_count
      << " | S-104 Additive Segments: " << report.s104_additive_segment_count << "\n";
  oss << "Hazards: BaseHit=" << report.base_hit_count
      << " | ExtendedOnly=" << report.extended_only_hit_count << "\n";

  oss << "\n--- Segmented Check Area (Fig 10) ---\n";
  for (std::size_t i = 0; i < report.segments.size(); ++i) {
    const auto& s = report.segments[i];
    oss << "#" << (i + 1) << " [" << fmt_num(s.s_start_m) << ".." << fmt_num(s.s_end_m)
        << " m] src=" << source_name(s.source)
        << " | " << fmt_num(report.config.base_distance_m) << " + "
        << fmt_num(s.total_extension_m) << " = " << fmt_num(s.effective_distance_m) << " m\n";
  }

  oss << "\n--- Hazard Attribution (Fig 9) ---\n";
  if (report.hazards.empty()) {
    oss << "(none)\n";
  } else {
    for (const auto& h : report.hazards) {
      oss << "- " << h.hazard_id << " (" << h.hazard_name << ") | dist="
          << fmt_num(h.min_distance_m) << " m | seg_eff="
          << fmt_num(h.segment_effective_distance_m) << " m | "
          << status_name(h.status) << "\n";
    }
  }
  return oss.str();
}

} // namespace s100
