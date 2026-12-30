#include "s100/dual_fuel_testing.hpp"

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

bool parse_format_strict(const std::string& s, DftEncFormat& out) {
  const std::string n = normalize_token(s);
  if (n == "s101") {
    out = DftEncFormat::S101;
    return true;
  }
  if (n == "s57") {
    out = DftEncFormat::S57;
    return true;
  }
  return false;
}

bool parse_category_strict(const std::string& s, DftAlertCategory& out) {
  const std::string n = normalize_token(s);
  if (n == "navigationalhazard" || n == "hazard") {
    out = DftAlertCategory::NavigationalHazard;
    return true;
  }
  if (n == "specialconditionarea" || n == "specialcondition") {
    out = DftAlertCategory::SpecialConditionArea;
    return true;
  }
  if (n == "safetycontourcrossing" || n == "safetycontour") {
    out = DftAlertCategory::SafetyContourCrossing;
    return true;
  }
  return false;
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

void add_issue(DualFuelTestingReport& rep, DftIssueSeverity sev,
               const std::string& code, const std::string& subject,
               const std::string& msg) {
  rep.issues.push_back({sev, code, subject, msg});
  if (sev == DftIssueSeverity::Invalid) {
    ++rep.invalid_count;
  } else {
    ++rep.warning_count;
  }
}

}  // namespace

const char* dft_verdict_name(DftVerdict v) {
  switch (v) {
    case DftVerdict::Valid:
      return "Valid";
    case DftVerdict::Warning:
      return "Warning";
    case DftVerdict::Invalid:
      return "Invalid";
  }
  return "Invalid";
}

const char* dft_enc_format_name(DftEncFormat f) {
  switch (f) {
    case DftEncFormat::S101:
      return "S-101";
    case DftEncFormat::S57:
      return "S-57";
  }
  return "S-101";
}

const char* dft_cell_status_name(DftCellStatus s) {
  switch (s) {
    case DftCellStatus::Active:
      return "Active";
    case DftCellStatus::SupersededByS101:
      return "SupersededByS101";
  }
  return "Active";
}

const char* dft_alert_category_name(DftAlertCategory c) {
  switch (c) {
    case DftAlertCategory::NavigationalHazard:
      return "NavigationalHazard";
    case DftAlertCategory::SpecialConditionArea:
      return "SpecialConditionArea";
    case DftAlertCategory::SafetyContourCrossing:
      return "SafetyContourCrossing";
  }
  return "NavigationalHazard";
}

bool is_valid_dft_yyyymmdd(std::string_view date_str) {
  if (date_str.size() != 8) return false;
  for (char ch : date_str) {
    if (!std::isdigit(static_cast<unsigned char>(ch))) return false;
  }
  const int y = std::stoi(std::string(date_str.substr(0, 4)));
  const int m = std::stoi(std::string(date_str.substr(4, 2)));
  const int d = std::stoi(std::string(date_str.substr(6, 2)));
  if (y < 1900 || y > 2200 || m < 1 || m > 12 || d < 1) return false;
  static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const bool leap = ((y % 4 == 0) && (y % 100 != 0)) || (y % 400 == 0);
  const int max_d = (m == 2 && leap) ? 29 : kDays[m - 1];
  return d <= max_d;
}

DftScenario builtin_s164_dual_fuel_scenario() {
  DftScenario sc;
  sc.scenario_name = "S-164 §9.3 & §9.6-§9.8 Dual-Fuel Reference Suite";
  sc.prefer_s101 = true;
  sc.route_check_enabled = true;
  sc.ignore_s57_in_route_check = false;
  sc.route_check_distance_nm = 0.5;

  sc.cells = {
      {"101AA00X0000.000", DftEncFormat::S101, "SLOT_OVERLAP", 1, 0, "20190409", "20190409",
       50.0, 50.4, -1.0, -0.5, 45000},
      {"GB5X0000.000", DftEncFormat::S57, "SLOT_OVERLAP", 1, 0, "20190409", "20190409",
       50.0, 50.4, -1.0, -0.5, 45000},
      {"101AA00X01NE.000", DftEncFormat::S101, "SLOT_NE", 1, 0, "20210406", "20210406",
       50.0, 50.5, 0.0, 0.5, 45000},
      {"GB5X01NW.000", DftEncFormat::S57, "SLOT_NW", 1, 0, "20210406", "20210406",
       50.0, 50.5, -0.5, 0.0, 45000},
  };

  sc.updates = {
      {"101AA00X01NE.000", DftEncFormat::S101, 1, 1, "20210501", "20210501"},
      {"GB5X01NW.000", DftEncFormat::S57, 1, 1, "20210501", "20210501"},
  };

  sc.features = {
      {"F_S101_HAZ", "101AA00X01NE.000", DftAlertCategory::NavigationalHazard,
       "S-101 Wreck NE", 50.25, 0.25},
      {"F_S57_SC", "GB5X01NW.000", DftAlertCategory::SpecialConditionArea,
       "S-57 Restricted NW", 50.25, -0.25},
      {"F_S57_SAF", "GB5X01NW.000", DftAlertCategory::SafetyContourCrossing,
       "S-57 10m Contour NW", 50.25, -0.10},
      {"F_S57_SUP", "GB5X0000.000", DftAlertCategory::NavigationalHazard,
       "Superseded S-57 Rock", 50.25, -0.60},
  };

  // Single route crossing SLOT_NE (S-101) -> SLOT_NW (S-57) -> SLOT_OVERLAP (S-101 active, S-57 superseded)
  sc.waypoints = {
      {"WP1", 50.25, 0.40},
      {"WP2", 50.25, -0.35},
      {"WP3", 50.25, -0.70},
  };
  return sc;
}

DualFuelTestingReport evaluate_dual_fuel_testing(const DftScenario& scenario) {
  DualFuelTestingReport rep;
  rep.scenario_name = scenario.scenario_name.empty() ? "Unnamed Scenario" : scenario.scenario_name;
  rep.total_cell_count = static_cast<int>(scenario.cells.size());

  // 1. Scenario-level validation
  if (scenario.cells.empty()) {
    add_issue(rep, DftIssueSeverity::Invalid, "InvalidScenarioConfig", "cells",
              "At least one ENC base cell is required.");
  }
  if (!std::isfinite(scenario.route_check_distance_nm) || scenario.route_check_distance_nm < 0.0) {
    add_issue(rep, DftIssueSeverity::Invalid, "InvalidScenarioConfig", "route_check_distance_nm",
              "route_check_distance_nm must be finite and >= 0.");
  }
  if (scenario.route_check_enabled && scenario.waypoints.size() < 2) {
    add_issue(rep, DftIssueSeverity::Invalid, "InvalidScenarioConfig", "waypoints",
              "route_check_enabled requires at least 2 waypoints.");
  }

  // 2. Base cell validation & ingestion (§9.3.1)
  std::map<std::string, int> cell_idx_by_id;
  for (size_t i = 0; i < scenario.cells.size(); ++i) {
    const auto& c = scenario.cells[i];
    const std::string subj = c.cell_id.empty() ? ("cell#" + std::to_string(i)) : c.cell_id;
    bool ok = true;
    if (c.cell_id.empty()) {
      add_issue(rep, DftIssueSeverity::Invalid, "InvalidCellDefinition", subj,
                "cell_id must be non-empty.");
      ok = false;
    } else if (cell_idx_by_id.count(c.cell_id) > 0) {
      add_issue(rep, DftIssueSeverity::Invalid, "InvalidCellDefinition", subj,
                "Duplicate cell_id.");
      ok = false;
    }
    if (c.coverage_slot.empty()) {
      add_issue(rep, DftIssueSeverity::Invalid, "InvalidCellDefinition", subj,
                "coverage_slot must be non-empty.");
      ok = false;
    }
    if (c.edtn < 1 || c.updn < 0) {
      add_issue(rep, DftIssueSeverity::Invalid, "InvalidCellDefinition", subj,
                "edtn must be >= 1 and updn >= 0.");
      ok = false;
    }
    if (!is_valid_dft_yyyymmdd(c.uadt) || !is_valid_dft_yyyymmdd(c.isdt)) {
      add_issue(rep, DftIssueSeverity::Invalid, "InvalidCellDefinition", subj,
                "uadt and isdt must be valid YYYYMMDD dates.");
      ok = false;
    }
    if (c.max_display_scale <= 0) {
      add_issue(rep, DftIssueSeverity::Invalid, "InvalidCellDefinition", subj,
                "max_display_scale must be > 0.");
      ok = false;
    }
    if (!valid_lat(c.min_lat_deg) || !valid_lat(c.max_lat_deg) ||
        !valid_lon(c.min_lon_deg) || !valid_lon(c.max_lon_deg) ||
        c.min_lat_deg >= c.max_lat_deg || c.min_lon_deg >= c.max_lon_deg) {
      add_issue(rep, DftIssueSeverity::Invalid, "InvalidCellDefinition", subj,
                "Invalid cell geographic bounds.");
      ok = false;
    }
    if (ok) {
      cell_idx_by_id[c.cell_id] = static_cast<int>(rep.installed_cells.size());
      DftInstalledCellState st;
      st.cell_id = c.cell_id;
      st.format = c.format;
      st.coverage_slot = c.coverage_slot;
      st.status = DftCellStatus::Active;
      st.edtn = c.edtn;
      st.initial_updn = c.updn;
      st.current_updn = c.updn;
      st.updates_applied = 0;
      st.uadt = c.uadt;
      st.isdt = c.isdt;
      st.max_display_scale = c.max_display_scale;
      rep.installed_cells.push_back(std::move(st));
    }
  }

  // 3. §9.3.3 S-101 preference on shared coverage_slot
  std::map<std::string, bool> slot_has_s101;
  std::map<std::string, bool> slot_has_s57;
  for (const auto& st : rep.installed_cells) {
    if (st.format == DftEncFormat::S101) slot_has_s101[st.coverage_slot] = true;
    if (st.format == DftEncFormat::S57) slot_has_s57[st.coverage_slot] = true;
  }
  for (auto& st : rep.installed_cells) {
    if (slot_has_s101[st.coverage_slot] && slot_has_s57[st.coverage_slot]) {
      if (st.format == DftEncFormat::S57) {
        if (scenario.prefer_s101) {
          st.status = DftCellStatus::SupersededByS101;
          add_issue(rep, DftIssueSeverity::Warning, "S57SupersededByS101", st.cell_id,
                    "S-57 cell superseded by co-located S-101 cell in slot " + st.coverage_slot + ".");
        } else {
          add_issue(rep, DftIssueSeverity::Invalid, "S101PreferenceViolation", st.coverage_slot,
                    "Shared slot has S-101 and S-57 coverage but prefer_s101 is disabled.");
        }
      }
    }
  }

  for (const auto& st : rep.installed_cells) {
    if (st.status == DftCellStatus::Active) {
      if (st.format == DftEncFormat::S101) {
        ++rep.active_s101_count;
      } else {
        ++rep.active_s57_count;
      }
    } else {
      ++rep.superseded_s57_count;
    }
  }

  // 4. §9.3.2 Sequential mixed updates
  for (size_t i = 0; i < scenario.updates.size(); ++i) {
    const auto& u = scenario.updates[i];
    const std::string subj = u.cell_id.empty() ? ("update#" + std::to_string(i)) : u.cell_id;
    const auto it = cell_idx_by_id.find(u.cell_id);
    if (it == cell_idx_by_id.end()) {
      add_issue(rep, DftIssueSeverity::Invalid, "OrphanUpdateViolation", subj,
                "Update references unknown base cell_id.");
      continue;
    }
    auto& st = rep.installed_cells[it->second];
    if (st.format != u.format) {
      add_issue(rep, DftIssueSeverity::Invalid, "OrphanUpdateViolation", subj,
                "Update format does not match installed base cell format.");
      continue;
    }
    if (!is_valid_dft_yyyymmdd(u.uadt) || !is_valid_dft_yyyymmdd(u.isdt) ||
        u.edtn != st.edtn || u.updn != st.current_updn + 1) {
      add_issue(rep, DftIssueSeverity::Invalid, "UpdateSequenceViolation", subj,
                "Update violates same-EDTN / sequential UPDN+1 / valid YYYYMMDD rules.");
      continue;
    }
    st.current_updn = u.updn;
    st.uadt = u.uadt;
    st.isdt = u.isdt;
    ++st.updates_applied;
    ++rep.updates_applied_count;
  }

  if (!scenario.updates.empty()) {
    for (const auto& st : rep.installed_cells) {
      if (st.status == DftCellStatus::Active && st.updates_applied == 0) {
        add_issue(rep, DftIssueSeverity::Warning, "UnupdatedCellInMixedSet", st.cell_id,
                  "Active base cell received no updates in mixed update exchange set.");
      }
    }
  }

  // 5. Route features & waypoints validation
  std::set<std::string> seen_feat;
  std::vector<bool> feat_valid(scenario.features.size(), true);
  for (size_t i = 0; i < scenario.features.size(); ++i) {
    const auto& f = scenario.features[i];
    const std::string subj = f.feature_id.empty() ? ("feature#" + std::to_string(i)) : f.feature_id;
    if (f.feature_id.empty()) {
      add_issue(rep, DftIssueSeverity::Invalid, "InvalidRouteFeature", subj,
                "feature_id must be non-empty.");
      feat_valid[i] = false;
    } else if (!seen_feat.insert(f.feature_id).second) {
      add_issue(rep, DftIssueSeverity::Invalid, "InvalidRouteFeature", subj,
                "Duplicate feature_id.");
      feat_valid[i] = false;
    }
    if (cell_idx_by_id.find(f.cell_id) == cell_idx_by_id.end()) {
      add_issue(rep, DftIssueSeverity::Invalid, "InvalidRouteFeature", subj,
                "Feature references unknown cell_id.");
      feat_valid[i] = false;
    }
    if (!valid_lat(f.lat_deg) || !valid_lon(f.lon_deg)) {
      add_issue(rep, DftIssueSeverity::Invalid, "InvalidRouteFeature", subj,
                "Feature coordinates out of geographic bounds.");
      feat_valid[i] = false;
    }
  }

  bool wps_ok = true;
  if (scenario.route_check_enabled) {
    for (size_t i = 0; i < scenario.waypoints.size(); ++i) {
      const auto& wp = scenario.waypoints[i];
      if (!valid_lat(wp.lat_deg) || !valid_lon(wp.lon_deg)) {
        add_issue(rep, DftIssueSeverity::Invalid, "InvalidRouteFeature",
                  wp.name.empty() ? ("WP" + std::to_string(i + 1)) : wp.name,
                  "Waypoint coordinates out of geographic bounds.");
        wps_ok = false;
      }
    }
  }

  // 6. §9.6-§9.8 Cross-format single-route seam check
  if (scenario.route_check_enabled && wps_ok && scenario.waypoints.size() >= 2) {
    rep.route_leg_count = static_cast<int>(scenario.waypoints.size() - 1);

    // Map cell_id -> original DftBaseCell bounds for seam detection
    std::map<std::string, const DftBaseCell*> cell_bounds;
    for (const auto& c : scenario.cells) {
      if (cell_idx_by_id.count(c.cell_id) > 0) cell_bounds[c.cell_id] = &c;
    }

    auto active_format_at = [&](double lat, double lon, DftEncFormat& fmt_out) -> bool {
      int best_scale = std::numeric_limits<int>::max();
      bool found = false;
      for (const auto& st : rep.installed_cells) {
        if (st.status != DftCellStatus::Active) continue;
        const auto* cb = cell_bounds[st.cell_id];
        if (!cb) continue;
        if (lat >= cb->min_lat_deg && lat <= cb->max_lat_deg &&
            lon >= cb->min_lon_deg && lon <= cb->max_lon_deg) {
          if (!found || st.max_display_scale < best_scale ||
              (st.max_display_scale == best_scale && st.format == DftEncFormat::S101)) {
            best_scale = st.max_display_scale;
            fmt_out = st.format;
            found = true;
          }
        }
      }
      return found;
    };

    // Sample waypoints and leg midpoints for seam transitions
    bool has_prev_fmt = false;
    DftEncFormat prev_fmt = DftEncFormat::S101;
    for (size_t i = 0; i < scenario.waypoints.size(); ++i) {
      DftEncFormat cur_fmt{};
      if (active_format_at(scenario.waypoints[i].lat_deg, scenario.waypoints[i].lon_deg, cur_fmt)) {
        if (has_prev_fmt && cur_fmt != prev_fmt) {
          ++rep.seam_transition_count;
        }
        prev_fmt = cur_fmt;
        has_prev_fmt = true;
      }
      if (i + 1 < scenario.waypoints.size()) {
        const double mlat = 0.5 * (scenario.waypoints[i].lat_deg + scenario.waypoints[i + 1].lat_deg);
        const double mlon = 0.5 * (scenario.waypoints[i].lon_deg + scenario.waypoints[i + 1].lon_deg);
        DftEncFormat mid_fmt{};
        if (active_format_at(mlat, mlon, mid_fmt)) {
          if (has_prev_fmt && mid_fmt != prev_fmt) {
            ++rep.seam_transition_count;
          }
          prev_fmt = mid_fmt;
          has_prev_fmt = true;
        }
      }
    }
    if (rep.seam_transition_count > 0) {
      add_issue(rep, DftIssueSeverity::Warning, "CrossFormatSeamTransition", "route",
                "Single route crosses active S-101 / S-57 format seam (" +
                    std::to_string(rep.seam_transition_count) + " transition(s)).");
    }

    // Evaluate route features against all legs
    for (size_t i = 0; i < scenario.features.size(); ++i) {
      if (!feat_valid[i]) continue;
      const auto& f = scenario.features[i];
      const auto& st = rep.installed_cells[cell_idx_by_id[f.cell_id]];

      double best_dist = std::numeric_limits<double>::infinity();
      int best_leg = -1;
      for (size_t l = 0; l + 1 < scenario.waypoints.size(); ++l) {
        const double d = point_to_segment_distance_nm(
            f.lat_deg, f.lon_deg,
            scenario.waypoints[l].lat_deg, scenario.waypoints[l].lon_deg,
            scenario.waypoints[l + 1].lat_deg, scenario.waypoints[l + 1].lon_deg);
        if (d < best_dist) {
          best_dist = d;
          best_leg = static_cast<int>(l);
        }
      }
      if (best_leg < 0 || best_dist > scenario.route_check_distance_nm + 1e-12) continue;

      if (st.status == DftCellStatus::SupersededByS101) {
        ++rep.suppressed_s57_alert_count;
        continue;
      }
      if (st.format == DftEncFormat::S57 && scenario.ignore_s57_in_route_check) {
        add_issue(rep, DftIssueSeverity::Invalid, "CrossFormatAlertDropViolation", f.feature_id,
                  "Active S-57 route alert silently dropped because ignore_s57_in_route_check is true.");
        continue;
      }

      DftRouteAlert al;
      al.feature_id = f.feature_id;
      al.source_cell_id = st.cell_id;
      al.source_format = st.format;
      al.category = f.category;
      al.label = f.label;
      al.leg_index = best_leg;
      al.distance_nm = (best_dist <= 1e-12) ? 0.0 : best_dist;
      rep.alerts.push_back(std::move(al));
      if (st.format == DftEncFormat::S101) {
        ++rep.s101_alert_count;
      } else {
        ++rep.s57_alert_count;
      }
    }
  }

  if (rep.invalid_count > 0) {
    rep.verdict = DftVerdict::Invalid;
  } else if (rep.warning_count > 0) {
    rep.verdict = DftVerdict::Warning;
  } else {
    rep.verdict = DftVerdict::Valid;
  }
  return rep;
}

bool parse_dual_fuel_testing_ini(std::string_view text, DftScenario& out, std::string& error) {
  out = DftScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Cell, Update, Feature, Waypoint };
  Section sec = Section::None;
  DftBaseCell cur_cell;
  DftUpdateRecord cur_upd;
  DftRouteFeature cur_feat;
  DftWaypoint cur_wp;
  bool has_scenario = false;

  auto flush_section = [&]() {
    if (sec == Section::Cell) {
      out.cells.push_back(cur_cell);
      cur_cell = DftBaseCell{};
    } else if (sec == Section::Update) {
      out.updates.push_back(cur_upd);
      cur_upd = DftUpdateRecord{};
    } else if (sec == Section::Feature) {
      out.features.push_back(cur_feat);
      cur_feat = DftRouteFeature{};
    } else if (sec == Section::Waypoint) {
      out.waypoints.push_back(cur_wp);
      cur_wp = DftWaypoint{};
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
        } else if (sec_name == "cell") {
          sec = Section::Cell;
          cur_cell = DftBaseCell{};
        } else if (sec_name == "update") {
          sec = Section::Update;
          cur_upd = DftUpdateRecord{};
        } else if (sec_name == "feature") {
          sec = Section::Feature;
          cur_feat = DftRouteFeature{};
        } else if (sec_name == "waypoint") {
          sec = Section::Waypoint;
          cur_wp = DftWaypoint{};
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
          } else if (key == "prefer_s101") {
            if (!parse_bool_strict(val, out.prefer_s101)) {
              error = "Line " + std::to_string(line_no) + ": invalid prefer_s101";
              return false;
            }
          } else if (key == "route_check_enabled") {
            if (!parse_bool_strict(val, out.route_check_enabled)) {
              error = "Line " + std::to_string(line_no) + ": invalid route_check_enabled";
              return false;
            }
          } else if (key == "ignore_s57_in_route_check") {
            if (!parse_bool_strict(val, out.ignore_s57_in_route_check)) {
              error = "Line " + std::to_string(line_no) + ": invalid ignore_s57_in_route_check";
              return false;
            }
          } else if (key == "route_check_distance_nm") {
            if (!parse_double_strict(val, out.route_check_distance_nm)) {
              error = "Line " + std::to_string(line_no) + ": invalid route_check_distance_nm";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Cell) {
          if (key == "cell_id" || key == "id") {
            cur_cell.cell_id = val;
          } else if (key == "format") {
            if (!parse_format_strict(val, cur_cell.format)) {
              error = "Line " + std::to_string(line_no) + ": invalid format '" + val + "'";
              return false;
            }
          } else if (key == "coverage_slot" || key == "slot") {
            cur_cell.coverage_slot = val;
          } else if (key == "edtn") {
            if (!parse_int_strict(val, cur_cell.edtn)) {
              error = "Line " + std::to_string(line_no) + ": invalid edtn";
              return false;
            }
          } else if (key == "updn") {
            if (!parse_int_strict(val, cur_cell.updn)) {
              error = "Line " + std::to_string(line_no) + ": invalid updn";
              return false;
            }
          } else if (key == "uadt") {
            cur_cell.uadt = val;
          } else if (key == "isdt") {
            cur_cell.isdt = val;
          } else if (key == "min_lat_deg" || key == "min_lat") {
            if (!parse_double_strict(val, cur_cell.min_lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid min_lat";
              return false;
            }
          } else if (key == "max_lat_deg" || key == "max_lat") {
            if (!parse_double_strict(val, cur_cell.max_lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid max_lat";
              return false;
            }
          } else if (key == "min_lon_deg" || key == "min_lon") {
            if (!parse_double_strict(val, cur_cell.min_lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid min_lon";
              return false;
            }
          } else if (key == "max_lon_deg" || key == "max_lon") {
            if (!parse_double_strict(val, cur_cell.max_lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid max_lon";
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
        } else if (sec == Section::Update) {
          if (key == "cell_id" || key == "id") {
            cur_upd.cell_id = val;
          } else if (key == "format") {
            if (!parse_format_strict(val, cur_upd.format)) {
              error = "Line " + std::to_string(line_no) + ": invalid update format";
              return false;
            }
          } else if (key == "edtn") {
            if (!parse_int_strict(val, cur_upd.edtn)) {
              error = "Line " + std::to_string(line_no) + ": invalid update edtn";
              return false;
            }
          } else if (key == "updn") {
            if (!parse_int_strict(val, cur_upd.updn)) {
              error = "Line " + std::to_string(line_no) + ": invalid update updn";
              return false;
            }
          } else if (key == "uadt") {
            cur_upd.uadt = val;
          } else if (key == "isdt") {
            cur_upd.isdt = val;
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [update] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Feature) {
          if (key == "feature_id" || key == "id") {
            cur_feat.feature_id = val;
          } else if (key == "cell_id") {
            cur_feat.cell_id = val;
          } else if (key == "category") {
            if (!parse_category_strict(val, cur_feat.category)) {
              error = "Line " + std::to_string(line_no) + ": invalid feature category";
              return false;
            }
          } else if (key == "label" || key == "name") {
            cur_feat.label = val;
          } else if (key == "lat_deg" || key == "lat") {
            if (!parse_double_strict(val, cur_feat.lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid feature lat";
              return false;
            }
          } else if (key == "lon_deg" || key == "lon") {
            if (!parse_double_strict(val, cur_feat.lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid feature lon";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [feature] key '" + key + "'";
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
  if (!has_scenario && out.cells.empty()) {
    error = "INI missing [scenario] or [cell] sections";
    return false;
  }
  return true;
}

bool load_dual_fuel_testing_file(const std::string& path, DftScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Unable to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_dual_fuel_testing_ini(oss.str(), out, error);
}

std::string format_dual_fuel_testing_summary(const DualFuelTestingReport& report) {
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(2);
  oss << "S-164 Dual-Fuel Testing Report (S-164 §9.3 / §9.6-§9.8)\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << dft_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Cells: " << report.total_cell_count
      << " (S101=" << report.active_s101_count
      << ", S57=" << report.active_s57_count
      << ", SupersededS57=" << report.superseded_s57_count << ")"
      << " | UpdatesApplied: " << report.updates_applied_count << "\n";
  oss << "RouteLegs: " << report.route_leg_count
      << " | Alerts: S101=" << report.s101_alert_count
      << " S57=" << report.s57_alert_count
      << " SuppressedS57=" << report.suppressed_s57_alert_count
      << " | SeamTransitions: " << report.seam_transition_count << "\n";

  if (!report.alerts.empty()) {
    oss << "\nRoute Alerts:\n";
    for (const auto& a : report.alerts) {
      oss << "  - [" << dft_enc_format_name(a.source_format) << "] " << a.feature_id
          << " (" << dft_alert_category_name(a.category) << ")"
          << " cell=" << a.source_cell_id
          << " leg=" << a.leg_index
          << " dist=" << a.distance_nm << " NM\n";
    }
  }
  if (!report.issues.empty()) {
    oss << "\nDiagnostics:\n";
    for (const auto& iss : report.issues) {
      oss << "  - [" << (iss.severity == DftIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
          << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
    }
  }
  return oss.str();
}

}  // namespace s100
