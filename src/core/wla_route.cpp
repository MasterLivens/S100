#include "s100/wla_route.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <sstream>
#include <tuple>
#include <utility>

namespace s100 {

namespace {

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

bool eq_ci(const std::string& a, const std::string& b) {
  return to_lower(trim(a)) == to_lower(trim(b));
}

bool is_leap(int y) {
  return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int days_in_month(int y, int m) {
  static constexpr int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m < 1 || m > 12) return 0;
  if (m == 2 && is_leap(y)) return 29;
  return kDays[m - 1];
}

// Howard Hinnant civil calendar algorithms (exact, zero timezone dependence)
long long days_from_civil(int y, unsigned m, unsigned d) {
  y -= (m <= 2) ? 1 : 0;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return static_cast<long long>(era) * 146097LL + static_cast<long long>(doe) - 719468LL;
}

std::tuple<int, unsigned, unsigned> civil_from_days(long long z) {
  z += 719468LL;
  const long long era = (z >= 0 ? z : z - 146096LL) / 146097LL;
  const unsigned doe = static_cast<unsigned>(z - era * 146097LL);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int y = static_cast<int>(yoe) + static_cast<int>(era) * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  const unsigned d = doy - (153 * mp + 2) / 5 + 1;
  const unsigned m = mp + (mp < 10 ? 3 : -9);
  y += (m <= 2) ? 1 : 0;
  return {y, m, d};
}

bool valid_rect_nonneg(const WlaRect& r) {
  return std::isfinite(r.min_x) && std::isfinite(r.min_y) &&
         std::isfinite(r.max_x) && std::isfinite(r.max_y) &&
         r.max_x >= r.min_x && r.max_y >= r.min_y;
}

bool rects_intersect(const WlaRect& a, const WlaRect& b) {
  return a.min_x <= b.max_x + 1e-9 && b.min_x <= a.max_x + 1e-9 &&
         a.min_y <= b.max_y + 1e-9 && b.min_y <= a.max_y + 1e-9;
}

double point_to_rect_dist(double px, double py, const WlaRect& r) {
  const double dx = std::max({r.min_x - px, 0.0, px - r.max_x});
  const double dy = std::max({r.min_y - py, 0.0, py - r.max_y});
  return std::hypot(dx, dy);
}

double point_to_segment_dist(double px, double py, double x0, double y0, double x1, double y1) {
  const double vx = x1 - x0;
  const double vy = y1 - y0;
  const double len2 = vx * vx + vy * vy;
  if (len2 <= 1e-18) return std::hypot(px - x0, py - y0);
  const double t = std::clamp(((px - x0) * vx + (py - y0) * vy) / len2, 0.0, 1.0);
  return std::hypot(px - (x0 + t * vx), py - (y0 + t * vy));
}

bool segment_intersects_rect(double x0, double y0, double x1, double y1, const WlaRect& r) {
  // Liang-Barsky
  double t0 = 0.0, t1 = 1.0;
  const double dx = x1 - x0, dy = y1 - y0;
  auto clip = [&](double p, double q) -> bool {
    if (std::abs(p) <= 1e-15) return q >= 0.0;
    const double u = q / p;
    if (p < 0.0) {
      if (u > t1) return false;
      if (u > t0) t0 = u;
    } else {
      if (u < t0) return false;
      if (u < t1) t1 = u;
    }
    return true;
  };
  return clip(-dx, x0 - r.min_x) && clip(dx, r.max_x - x0) &&
         clip(-dy, y0 - r.min_y) && clip(dy, r.max_y - y0);
}

double segment_to_rect_dist(double x0, double y0, double x1, double y1, const WlaRect& r) {
  if (segment_intersects_rect(x0, y0, x1, y1, r)) return 0.0;
  double d = std::min(point_to_rect_dist(x0, y0, r), point_to_rect_dist(x1, y1, r));
  d = std::min(d, point_to_segment_dist(r.min_x, r.min_y, x0, y0, x1, y1));
  d = std::min(d, point_to_segment_dist(r.max_x, r.min_y, x0, y0, x1, y1));
  d = std::min(d, point_to_segment_dist(r.min_x, r.max_y, x0, y0, x1, y1));
  d = std::min(d, point_to_segment_dist(r.max_x, r.max_y, x0, y0, x1, y1));
  return d;
}

std::pair<double, double> interp_route_pos(const std::vector<RouteWaypointSpec>& wps, double t) {
  if (t <= wps.front().eta_minutes) return {wps.front().x, wps.front().y};
  if (t >= wps.back().eta_minutes) return {wps.back().x, wps.back().y};
  for (std::size_t i = 0; i + 1 < wps.size(); ++i) {
    const double t0 = wps[i].eta_minutes;
    const double t1 = wps[i + 1].eta_minutes;
    if (t >= t0 && t <= t1) {
      const double dt = t1 - t0;
      const double u = (dt > 1e-12) ? ((t - t0) / dt) : 0.0;
      return {wps[i].x + u * (wps[i + 1].x - wps[i].x),
              wps[i].y + u * (wps[i + 1].y - wps[i].y)};
    }
  }
  return {wps.back().x, wps.back().y};
}

double corridor_to_rect_dist(const std::vector<RouteWaypointSpec>& wps,
                             double t_lo, double t_hi, const WlaRect& r) {
  const double a = std::max(t_lo, wps.front().eta_minutes);
  const double b = std::min(t_hi, wps.back().eta_minutes);
  if (b < a) {
    const auto p = interp_route_pos(wps, std::clamp(0.5 * (t_lo + t_hi),
                                                    wps.front().eta_minutes,
                                                    wps.back().eta_minutes));
    return point_to_rect_dist(p.first, p.second, r);
  }
  std::vector<double> ts;
  ts.push_back(a);
  for (const auto& w : wps) {
    if (w.eta_minutes > a + 1e-9 && w.eta_minutes < b - 1e-9) {
      ts.push_back(w.eta_minutes);
    }
  }
  ts.push_back(b);
  double best = std::numeric_limits<double>::infinity();
  for (std::size_t i = 0; i + 1 < ts.size(); ++i) {
    const auto p0 = interp_route_pos(wps, ts[i]);
    const auto p1 = interp_route_pos(wps, ts[i + 1]);
    best = std::min(best, segment_to_rect_dist(p0.first, p0.second, p1.first, p1.second, r));
  }
  if (ts.size() == 1) {
    const auto p = interp_route_pos(wps, ts[0]);
    best = point_to_rect_dist(p.first, p.second, r);
  }
  return best;
}

std::string fmt_meters(double v) {
  char buf[64];
  std::snprintf(buf, sizeof(buf), "%.2f", std::abs(v) < 1e-9 ? 0.0 : v);
  std::string s(buf);
  while (s.find('.') != std::string::npos && s.back() == '0') s.pop_back();
  if (!s.empty() && s.back() == '.') s.pop_back();
  return s;
}

const char* attr_display_name(S101AdjustedAttrKind k) {
  switch (k) {
    case S101AdjustedAttrKind::ValueOfSounding: return "Value Of Sounding";
    case S101AdjustedAttrKind::DepthRangeMinimumValue: return "Depth Range Minimum Value";
    case S101AdjustedAttrKind::Height: return "Height";
    case S101AdjustedAttrKind::VerticalClearanceValue: return "Vertical Clearance Value";
  }
  return "Value Of Sounding";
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

} // namespace

std::optional<std::string> format_wla_timestamp(const std::string& base_utc_iso,
                                                double delta_minutes) {
  static constexpr const char* kMon[12] = {
      "Jan", "Feb", "Mar", "Apr", "May", "Jun",
      "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  const std::string s = trim(base_utc_iso);
  if (s.size() != 17 || s[4] != '-' || s[7] != '-' ||
      (s[10] != 'T' && s[10] != 't') || s[13] != ':' ||
      (s[16] != 'Z' && s[16] != 'z')) {
    return std::nullopt;
  }
  auto digits = [](const std::string& t) {
    return std::all_of(t.begin(), t.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
  };
  const std::string ys = s.substr(0, 4), ms = s.substr(5, 2), ds = s.substr(8, 2);
  const std::string hs = s.substr(11, 2), mins = s.substr(14, 2);
  if (!digits(ys) || !digits(ms) || !digits(ds) || !digits(hs) || !digits(mins)) {
    return std::nullopt;
  }
  const int y = std::stoi(ys), m = std::stoi(ms), d = std::stoi(ds);
  const int h = std::stoi(hs), mi = std::stoi(mins);
  if (y < 1 || y > 9999 || m < 1 || m > 12 || d < 1 || d > days_in_month(y, m) ||
      h < 0 || h > 23 || mi < 0 || mi > 59 || !std::isfinite(delta_minutes)) {
    return std::nullopt;
  }

  const long long base_total_min =
      days_from_civil(y, static_cast<unsigned>(m), static_cast<unsigned>(d)) * 1440LL +
      static_cast<long long>(h) * 60LL + static_cast<long long>(mi);
  const long long target_min = base_total_min + std::llround(delta_minutes);
  long long day_idx = target_min / 1440LL;
  long long rem = target_min % 1440LL;
  if (rem < 0) { rem += 1440LL; --day_idx; }
  const int out_h = static_cast<int>(rem / 60LL);
  const int out_m = static_cast<int>(rem % 60LL);
  const auto [oy, om, od] = civil_from_days(day_idx);

  char buf[64];
  std::snprintf(buf, sizeof(buf), "%02d:%02d %02u %s %04d",
                out_h, out_m, od, kMon[om - 1], oy);
  return std::string(buf);
}

WlaRouteReport evaluate_wla_route(const WlaRouteScenario& scenario) {
  WlaRouteReport rep;
  rep.config = scenario.config;
  rep.depwl_color_token = "DEPWL";

  // 1. Single-viewport mutual exclusion (Appendix D-2)
  if (scenario.config.simultaneous_planned_and_monitored) {
    rep.valid = false;
    rep.mutual_exclusion_violated = true;
    rep.validation_error =
        "Planned and Monitored route WLA cannot be active simultaneously in one viewport";
    return rep;
  }
  if (scenario.waypoints.size() < 2) {
    rep.valid = false;
    rep.validation_error = "Route WLA requires at least 2 waypoints";
    return rep;
  }
  if (scenario.config.check_area_half_width <= 0.0 ||
      scenario.config.time_marker_interval_minutes <= 0.0) {
    rep.valid = false;
    rep.validation_error = "check_area_half_width and time_marker_interval_minutes must be > 0";
    return rep;
  }
  if (!format_wla_timestamp(scenario.config.base_utc_iso, 0.0).has_value()) {
    rep.valid = false;
    rep.validation_error = "Invalid base_utc_iso timestamp";
    return rep;
  }

  // 2. Monitored schedule shift & off-schedule caution
  double schedule_shift = 0.0;
  if (scenario.config.route_mode == WlaRouteMode::Monitored) {
    if (scenario.config.monitored_schedule == MonitoredScheduleMode::PlannedSchedule) {
      if (std::abs(scenario.config.own_ship_schedule_delta_minutes) >
          scenario.config.off_schedule_tolerance_minutes) {
        rep.off_schedule_caution = true;
        rep.off_schedule_caution_text =
            "Own ship off planned schedule; actual water level may differ from ECDIS applied WLA";
      }
    } else {
      schedule_shift = scenario.config.own_ship_schedule_delta_minutes;
    }
  }

  // 3. Time markers & corridors [ti - tu/2, ti + tu/2]
  const double tu = scenario.config.time_marker_interval_minutes;
  const double half_tu = 0.5 * tu;
  const double half_w = scenario.config.check_area_half_width;
  const double t_first = scenario.waypoints.front().eta_minutes;
  const double t_last = scenario.waypoints.back().eta_minutes;

  std::vector<double> raw_markers;
  for (double t = t_first; t <= t_last + 1e-9; t += tu) {
    raw_markers.push_back(std::min(t, t_last));
    if (raw_markers.size() > 10000) break;
  }
  if (raw_markers.empty() || raw_markers.back() < t_last - 1e-9) {
    raw_markers.push_back(t_last);
  }
  rep.time_marker_count = raw_markers.size();

  const double eff_start = raw_markers.front() + schedule_shift;
  const double eff_end = raw_markers.back() + schedule_shift;
  const auto ts_from = format_wla_timestamp(scenario.config.base_utc_iso, eff_start);
  const auto ts_to = format_wla_timestamp(scenario.config.base_utc_iso, eff_end);
  rep.permanent_wla_indication = "WLA from " + *ts_from + " to " + *ts_to;

  // Evaluate DEPWL cells with shoaler-wins overlap resolution
  std::map<std::string, WlaAdjustedCellResult> cell_wla_map;
  for (const auto& cell : scenario.s102_cells) {
    WlaAdjustedCellResult res;
    res.cell_id = cell.id;
    res.original_s102_depth_m = cell.depth_m;
    bool any_hit = false;

    for (double raw_ti : raw_markers) {
      const double dist = corridor_to_rect_dist(
          scenario.waypoints, raw_ti - half_tu, raw_ti + half_tu, cell.bounds);
      if (dist > half_w + 1e-9) continue;

      const double eff_ti = raw_ti + schedule_shift;
      const double win_lo = eff_ti - half_tu - 1e-9;
      const double win_hi = eff_ti + half_tu + 1e-9;

      bool has_wl = false;
      double min_wl = std::numeric_limits<double>::infinity();
      for (const auto& rec : scenario.s104_records) {
        if (rec.time_minutes >= win_lo && rec.time_minutes <= win_hi &&
            rects_intersect(rec.bounds, cell.bounds)) {
          min_wl = std::min(min_wl, rec.water_level_m);
          has_wl = true;
        }
      }
      if (!has_wl) continue;

      const double cand_depth = cell.depth_m + min_wl;
      ++res.corridor_hit_count;
      if (!any_hit) {
        res.applied_s104_min_wl_m = min_wl;
        res.adjusted_depth_m = cand_depth;
        any_hit = true;
      } else {
        if (cand_depth < res.adjusted_depth_m) {
          res.adjusted_depth_m = cand_depth;
          res.applied_s104_min_wl_m = min_wl;
        }
        res.overlap_shoaler_applied = true;
      }
    }

    if (any_hit) {
      if (res.overlap_shoaler_applied) ++rep.overlap_resolved_count;
      cell_wla_map[cell.id] = res;
      rep.depwl_cells.push_back(std::move(res));
    }
  }

  // 4. S-101 Feature Adjustments (Appendix D-3)
  const double full_win_lo = eff_start - half_tu - 1e-9;
  const double full_win_hi = eff_end + half_tu + 1e-9;

  for (const auto& feat : scenario.s101_features) {
    WlaS101FeatureAdjustment adj;
    adj.feature_id = feat.id;
    adj.feature_name = feat.name;
    adj.primitive = feat.primitive;
    adj.attr_kind = feat.attr_kind;
    adj.original_value_m = feat.original_value_m;
    adj.adjusted_value_m = feat.original_value_m;
    adj.vertical_datum =
        !feat.vertical_datum.empty() ? feat.vertical_datum : scenario.config.s101_vertical_datum;

    const std::string attr_lbl = attr_display_name(feat.attr_kind);

    if (feat.attr_kind == S101AdjustedAttrKind::ValueOfSounding ||
        feat.attr_kind == S101AdjustedAttrKind::DepthRangeMinimumValue) {
      bool has_s102 = false;
      double shoalest_s102 = std::numeric_limits<double>::infinity();
      bool has_wla = false;
      double shoalest_wla = std::numeric_limits<double>::infinity();

      for (const auto& cell : scenario.s102_cells) {
        if (!rects_intersect(cell.bounds, feat.bounds)) continue;
        has_s102 = true;
        shoalest_s102 = std::min(shoalest_s102, cell.depth_m);
        auto it = cell_wla_map.find(cell.id);
        if (it != cell_wla_map.end()) {
          has_wla = true;
          shoalest_wla = std::min(shoalest_wla, it->second.adjusted_depth_m);
        }
      }

      if (has_wla) {
        double val = shoalest_wla;
        if (feat.partially_outside_s102 || feat.partially_outside_s104) {
          val = std::min(feat.original_value_m, val);
        }
        adj.adjusted_value_m = val;
        adj.adjusted = true;
        adj.used_wla = true;
        adj.pick_provenance =
            attr_lbl + " " + fmt_meters(val) + " m [" + rep.permanent_wla_indication + "]";
      } else if (has_s102) {
        double val = shoalest_s102;
        if (feat.partially_outside_s102) {
          val = std::min(feat.original_value_m, val);
        }
        adj.adjusted_value_m = val;
        adj.adjusted = true;
        adj.used_s102_only = true;
        adj.pick_provenance = attr_lbl + " " + fmt_meters(val) + " m [S-102]";
      } else {
        adj.pick_provenance = attr_lbl + " " + fmt_meters(feat.original_value_m) + " m [S-101]";
      }
    } else {
      // Height / VerticalClearanceValue: vertical datum compatibility + max(s104_wl)
      bool any_s104 = false;
      bool incompatible = false;
      double max_wl = -std::numeric_limits<double>::infinity();

      for (const auto& rec : scenario.s104_records) {
        if (rec.time_minutes < full_win_lo || rec.time_minutes > full_win_hi) continue;
        if (!rects_intersect(rec.bounds, feat.bounds)) continue;
        any_s104 = true;
        const std::string rec_datum =
            !rec.vertical_datum.empty() ? rec.vertical_datum : scenario.config.s104_vertical_datum;
        if (trim(adj.vertical_datum).empty() || trim(rec_datum).empty() ||
            !eq_ci(adj.vertical_datum, rec_datum)) {
          incompatible = true;
          break;
        }
        max_wl = std::max(max_wl, rec.water_level_m);
      }

      if (incompatible) {
        adj.datum_incompatible = true;
        adj.adjusted = false;
        rep.incompatible_vertical_datums_notified = true;
        rep.incompatible_vertical_datums_text = "Incompatible vertical datums";
        adj.pick_provenance =
            attr_lbl + " " + fmt_meters(feat.original_value_m) + " m [Incompatible vertical datums]";
      } else if (any_s104) {
        double val = feat.original_value_m - max_wl;
        if (feat.partially_outside_s104) {
          val = std::min(feat.original_value_m, val);
        }
        adj.adjusted_value_m = val;
        adj.adjusted = true;
        adj.used_wla = true;
        adj.pick_provenance = attr_lbl + " " + fmt_meters(val) + " m " + adj.vertical_datum +
                              " [" + rep.permanent_wla_indication + "]";
      } else {
        adj.pick_provenance = attr_lbl + " " + fmt_meters(feat.original_value_m) + " m [S-101]";
      }
    }

    rep.s101_adjustments.push_back(std::move(adj));
  }

  // 5. Legend vertical datum collapsing
  const std::string d101 = trim(scenario.config.s101_vertical_datum);
  const std::string d102 = trim(scenario.config.s102_vertical_datum);
  const std::string d104 = trim(scenario.config.s104_vertical_datum);
  std::vector<std::string> present;
  if (!d101.empty()) present.push_back(d101);
  if (!d102.empty()) present.push_back(d102);
  if (!d104.empty()) present.push_back(d104);
  if (!present.empty() &&
      std::all_of(present.begin(), present.end(),
                  [&](const std::string& d) { return eq_ci(d, present.front()); })) {
    rep.legend_datums_collapsed = true;
    rep.legend_vertical_datum_summary = present.front() + " (S-101/S-102/S-104)";
  } else {
    rep.legend_datums_collapsed = false;
    rep.legend_vertical_datum_summary =
        "S-101=" + (d101.empty() ? "-" : d101) +
        ", S-102=" + (d102.empty() ? "-" : d102) +
        ", S-104=" + (d104.empty() ? "-" : d104);
  }

  return rep;
}

bool parse_wla_route_spec_text(const std::string& text,
                               WlaRouteScenario* out,
                               std::string* error) {
  auto fail = [&](const std::string& msg) -> bool {
    if (error) *error = msg;
    return false;
  };
  if (!out) return fail("null output pointer");

  WlaRouteScenario sc;
  bool has_route = false;

  enum class Sec { None, Route, Waypoint, S102Cell, S104Record, S101Feature };
  Sec sec = Sec::None;

  RouteWaypointSpec cur_wp;
  bool wp_x = false, wp_y = false, wp_t = false;
  WlaS102CellSpec cur_c;
  bool c_x0 = false, c_y0 = false, c_x1 = false, c_y1 = false, c_d = false;
  WlaS104RecordSpec cur_r;
  bool r_x0 = false, r_y0 = false, r_x1 = false, r_y1 = false, r_t = false, r_w = false;
  WlaS101FeatureSpec cur_f;
  bool f_x0 = false, f_y0 = false, f_x1 = false, f_y1 = false, f_v = false;

  auto flush = [&]() -> bool {
    if (sec == Sec::Route) {
      if (sc.config.base_utc_iso.empty() ||
          !format_wla_timestamp(sc.config.base_utc_iso, 0.0).has_value()) {
        return fail("[route] invalid or missing base_utc");
      }
      if (sc.config.check_area_half_width <= 0.0 ||
          sc.config.time_marker_interval_minutes <= 0.0) {
        return fail("[route] half_width and time_step_min must be > 0");
      }
      has_route = true;
    } else if (sec == Sec::Waypoint) {
      if (cur_wp.id.empty() || !(wp_x && wp_y && wp_t)) {
        return fail("[waypoint] requires id, x, y, eta_min");
      }
      sc.waypoints.push_back(std::move(cur_wp));
      cur_wp = RouteWaypointSpec{};
      wp_x = wp_y = wp_t = false;
    } else if (sec == Sec::S102Cell) {
      if (cur_c.id.empty() || !(c_x0 && c_y0 && c_x1 && c_y1 && c_d) ||
          !valid_rect_nonneg(cur_c.bounds)) {
        return fail("[s102_cell] invalid fields");
      }
      sc.s102_cells.push_back(std::move(cur_c));
      cur_c = WlaS102CellSpec{};
      c_x0 = c_y0 = c_x1 = c_y1 = c_d = false;
    } else if (sec == Sec::S104Record) {
      if (cur_r.id.empty() || !(r_x0 && r_y0 && r_x1 && r_y1 && r_t && r_w) ||
          !valid_rect_nonneg(cur_r.bounds)) {
        return fail("[s104_record] invalid fields");
      }
      sc.s104_records.push_back(std::move(cur_r));
      cur_r = WlaS104RecordSpec{};
      r_x0 = r_y0 = r_x1 = r_y1 = r_t = r_w = false;
    } else if (sec == Sec::S101Feature) {
      if (cur_f.id.empty() || cur_f.name.empty() || !(f_x0 && f_y0 && f_x1 && f_y1 && f_v) ||
          !valid_rect_nonneg(cur_f.bounds)) {
        return fail("[s101_feature] invalid fields");
      }
      sc.s101_features.push_back(std::move(cur_f));
      cur_f = WlaS101FeatureSpec{};
      f_x0 = f_y0 = f_x1 = f_y1 = f_v = false;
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
      if (name == "route") sec = Sec::Route;
      else if (name == "waypoint") sec = Sec::Waypoint;
      else if (name == "s102_cell") sec = Sec::S102Cell;
      else if (name == "s104_record") sec = Sec::S104Record;
      else if (name == "s101_feature") sec = Sec::S101Feature;
      else return fail("line " + std::to_string(line_no) + ": unknown section [" + name + "]");
      continue;
    }

    if (sec == Sec::None) return fail("line " + std::to_string(line_no) + ": key outside section");
    const std::size_t eq = t.find('=');
    if (eq == std::string::npos) return fail("line " + std::to_string(line_no) + ": expected key = value");
    const std::string k = to_lower(trim(t.substr(0, eq)));
    const std::string v = trim(t.substr(eq + 1));

    if (sec == Sec::Route) {
      if (k == "mode") {
        const std::string lv = to_lower(v);
        if (lv == "planned") sc.config.route_mode = WlaRouteMode::Planned;
        else if (lv == "monitored") sc.config.route_mode = WlaRouteMode::Monitored;
        else return fail("invalid route mode '" + v + "'");
      } else if (k == "base_utc") sc.config.base_utc_iso = v;
      else if (k == "half_width") { if (!parse_double(v, &sc.config.check_area_half_width)) return fail("invalid half_width"); }
      else if (k == "time_step_min") { if (!parse_double(v, &sc.config.time_marker_interval_minutes)) return fail("invalid time_step_min"); }
      else if (k == "simultaneous_planned_and_monitored") { if (!parse_bool(v, &sc.config.simultaneous_planned_and_monitored)) return fail("invalid simultaneous_planned_and_monitored"); }
      else if (k == "monitored_schedule") {
        const std::string lv = to_lower(v);
        if (lv == "planned") sc.config.monitored_schedule = MonitoredScheduleMode::PlannedSchedule;
        else if (lv == "own_ship") sc.config.monitored_schedule = MonitoredScheduleMode::OwnShipAdjusted;
        else return fail("invalid monitored_schedule '" + v + "'");
      } else if (k == "own_ship_delta_min") { if (!parse_double(v, &sc.config.own_ship_schedule_delta_minutes)) return fail("invalid own_ship_delta_min"); }
      else if (k == "off_schedule_tolerance_min") { if (!parse_double(v, &sc.config.off_schedule_tolerance_minutes)) return fail("invalid off_schedule_tolerance_min"); }
      else if (k == "s101_datum") sc.config.s101_vertical_datum = v;
      else if (k == "s102_datum") sc.config.s102_vertical_datum = v;
      else if (k == "s104_datum") sc.config.s104_vertical_datum = v;
      else return fail("line " + std::to_string(line_no) + ": unknown [route] key '" + k + "'");
    } else if (sec == Sec::Waypoint) {
      if (k == "id") cur_wp.id = v;
      else if (k == "x") { if (!parse_double(v, &cur_wp.x)) return fail("invalid x"); wp_x = true; }
      else if (k == "y") { if (!parse_double(v, &cur_wp.y)) return fail("invalid y"); wp_y = true; }
      else if (k == "eta_min") { if (!parse_double(v, &cur_wp.eta_minutes)) return fail("invalid eta_min"); wp_t = true; }
      else return fail("line " + std::to_string(line_no) + ": unknown [waypoint] key '" + k + "'");
    } else if (sec == Sec::S102Cell) {
      if (k == "id") cur_c.id = v;
      else if (k == "min_x") { if (!parse_double(v, &cur_c.bounds.min_x)) return fail("invalid min_x"); c_x0 = true; }
      else if (k == "min_y") { if (!parse_double(v, &cur_c.bounds.min_y)) return fail("invalid min_y"); c_y0 = true; }
      else if (k == "max_x") { if (!parse_double(v, &cur_c.bounds.max_x)) return fail("invalid max_x"); c_x1 = true; }
      else if (k == "max_y") { if (!parse_double(v, &cur_c.bounds.max_y)) return fail("invalid max_y"); c_y1 = true; }
      else if (k == "depth_m") { if (!parse_double(v, &cur_c.depth_m)) return fail("invalid depth_m"); c_d = true; }
      else if (k == "datum") cur_c.vertical_datum = v;
      else return fail("line " + std::to_string(line_no) + ": unknown [s102_cell] key '" + k + "'");
    } else if (sec == Sec::S104Record) {
      if (k == "id") cur_r.id = v;
      else if (k == "min_x") { if (!parse_double(v, &cur_r.bounds.min_x)) return fail("invalid min_x"); r_x0 = true; }
      else if (k == "min_y") { if (!parse_double(v, &cur_r.bounds.min_y)) return fail("invalid min_y"); r_y0 = true; }
      else if (k == "max_x") { if (!parse_double(v, &cur_r.bounds.max_x)) return fail("invalid max_x"); r_x1 = true; }
      else if (k == "max_y") { if (!parse_double(v, &cur_r.bounds.max_y)) return fail("invalid max_y"); r_y1 = true; }
      else if (k == "time_min") { if (!parse_double(v, &cur_r.time_minutes)) return fail("invalid time_min"); r_t = true; }
      else if (k == "water_level_m") { if (!parse_double(v, &cur_r.water_level_m)) return fail("invalid water_level_m"); r_w = true; }
      else if (k == "datum") cur_r.vertical_datum = v;
      else return fail("line " + std::to_string(line_no) + ": unknown [s104_record] key '" + k + "'");
    } else if (sec == Sec::S101Feature) {
      if (k == "id") cur_f.id = v;
      else if (k == "name") cur_f.name = v;
      else if (k == "primitive") {
        const std::string lv = to_lower(v);
        if (lv == "point") cur_f.primitive = S101FeaturePrimitive::Point;
        else if (lv == "curve") cur_f.primitive = S101FeaturePrimitive::Curve;
        else if (lv == "surface") cur_f.primitive = S101FeaturePrimitive::Surface;
        else return fail("invalid primitive '" + v + "'");
      } else if (k == "min_x") { if (!parse_double(v, &cur_f.bounds.min_x)) return fail("invalid min_x"); f_x0 = true; }
      else if (k == "min_y") { if (!parse_double(v, &cur_f.bounds.min_y)) return fail("invalid min_y"); f_y0 = true; }
      else if (k == "max_x") { if (!parse_double(v, &cur_f.bounds.max_x)) return fail("invalid max_x"); f_x1 = true; }
      else if (k == "max_y") { if (!parse_double(v, &cur_f.bounds.max_y)) return fail("invalid max_y"); f_y1 = true; }
      else if (k == "attr") {
        const std::string lv = to_lower(v);
        if (lv == "sounding") cur_f.attr_kind = S101AdjustedAttrKind::ValueOfSounding;
        else if (lv == "depth_min") cur_f.attr_kind = S101AdjustedAttrKind::DepthRangeMinimumValue;
        else if (lv == "height") cur_f.attr_kind = S101AdjustedAttrKind::Height;
        else if (lv == "clearance") cur_f.attr_kind = S101AdjustedAttrKind::VerticalClearanceValue;
        else return fail("invalid attr '" + v + "'");
      } else if (k == "value_m") { if (!parse_double(v, &cur_f.original_value_m)) return fail("invalid value_m"); f_v = true; }
      else if (k == "datum") cur_f.vertical_datum = v;
      else if (k == "partial_s102") { if (!parse_bool(v, &cur_f.partially_outside_s102)) return fail("invalid partial_s102"); }
      else if (k == "partial_s104") { if (!parse_bool(v, &cur_f.partially_outside_s104)) return fail("invalid partial_s104"); }
      else return fail("line " + std::to_string(line_no) + ": unknown [s101_feature] key '" + k + "'");
    }
  }

  if (!flush()) return false;
  if (!has_route) return fail("missing required [route] section");
  if (sc.waypoints.size() < 2) return fail("at least 2 [waypoint] sections are required");

  *out = std::move(sc);
  return true;
}

bool load_wla_route_spec_file(const std::filesystem::path& path,
                              WlaRouteScenario* out,
                              std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "cannot open file: " + path.string();
    return false;
  }
  std::ostringstream ss;
  ss << ifs.rdbuf();
  return parse_wla_route_spec_text(ss.str(), out, error);
}

std::string format_wla_route_text(const WlaRouteReport& report) {
  std::ostringstream oss;
  oss << "=== IHO S-98 Appendix D-2/D-3 WLA Route & S-101 Report ===\n";
  oss << "Status: " << (report.valid ? "VALID" : "REJECTED") << "\n";
  if (!report.valid) {
    oss << "Mutual Exclusion Violated: " << (report.mutual_exclusion_violated ? "YES" : "NO") << "\n";
    oss << "Error: " << report.validation_error << "\n";
    return oss.str();
  }
  oss << "Route Mode: " << (report.config.route_mode == WlaRouteMode::Planned ? "Planned" : "Monitored") << "\n";
  oss << "Permanent Indication: " << report.permanent_wla_indication << "\n";
  oss << "DEPWL Token: " << report.depwl_color_token << "\n";
  oss << "Time Markers: " << report.time_marker_count << "\n";
  oss << "DEPWL Cells: " << report.depwl_cells.size()
      << " (Overlap Shoaler Resolved: " << report.overlap_resolved_count << ")\n";
  oss << "Off-Schedule Caution: "
      << (report.off_schedule_caution ? ("ACTIVE (" + report.off_schedule_caution_text + ")") : "OFF") << "\n";
  oss << "Incompatible Vertical Datums: "
      << (report.incompatible_vertical_datums_notified ? report.incompatible_vertical_datums_text : "NONE") << "\n";
  oss << "Legend Vertical Datum: " << report.legend_vertical_datum_summary
      << (report.legend_datums_collapsed ? " [COLLAPSED]" : " [ENUMERATED]") << "\n";

  oss << "\n--- DEPWL Adjusted Cells ---\n";
  if (report.depwl_cells.empty()) {
    oss << "(none)\n";
  } else {
    for (const auto& c : report.depwl_cells) {
      oss << "- " << c.cell_id << " | s102=" << fmt_meters(c.original_s102_depth_m)
          << " m + min_wl=" << fmt_meters(c.applied_s104_min_wl_m)
          << " m -> " << fmt_meters(c.adjusted_depth_m) << " m"
          << " | hits=" << c.corridor_hit_count
          << (c.overlap_shoaler_applied ? " [OVERLAP_SHOALER]" : "") << "\n";
    }
  }

  oss << "\n--- S-101 Adjusted Features (Appendix D-3) ---\n";
  if (report.s101_adjustments.empty()) {
    oss << "(none)\n";
  } else {
    for (const auto& a : report.s101_adjustments) {
      oss << "- " << a.feature_id << " (" << a.feature_name << ") | "
          << fmt_meters(a.original_value_m) << " m -> " << fmt_meters(a.adjusted_value_m) << " m | "
          << a.pick_provenance << "\n";
    }
  }
  return oss.str();
}

} // namespace s100
