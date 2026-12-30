#include "s100/wla_display_operation.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <unordered_set>

namespace s100 {

namespace {

std::string trim(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string to_lower(std::string_view sv) {
  std::string out(sv);
  for (char& ch : out) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  return out;
}

bool parse_bool(std::string_view sv, bool& out) {
  const std::string s = to_lower(trim(sv));
  if (s == "true" || s == "1" || s == "yes" || s == "on") {
    out = true;
    return true;
  }
  if (s == "false" || s == "0" || s == "no" || s == "off") {
    out = false;
    return true;
  }
  return false;
}

bool parse_int(std::string_view sv, int& out) {
  const std::string s = trim(sv);
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (end == s.c_str() || *end != '\0') return false;
  out = static_cast<int>(v);
  return true;
}

bool parse_double(std::string_view sv, double& out) {
  const std::string s = trim(sv);
  if (s.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end == s.c_str() || *end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool parse_double_list(std::string_view sv, std::vector<double>& out) {
  out.clear();
  std::size_t pos = 0;
  while (pos <= sv.size()) {
    const std::size_t comma = sv.find(',', pos);
    const std::string_view tok =
        (comma == std::string_view::npos) ? sv.substr(pos) : sv.substr(pos, comma - pos);
    const std::string t = trim(tok);
    if (!t.empty()) {
      double v = 0.0;
      if (!parse_double(t, v)) return false;
      out.push_back(v);
    }
    if (comma == std::string_view::npos) break;
    pos = comma + 1;
  }
  return !out.empty();
}

bool parse_pick_source(std::string_view sv, WdoPickSource& out) {
  const std::string s = to_lower(trim(sv));
  if (s == "none") {
    out = WdoPickSource::None;
    return true;
  }
  if (s == "s102only" || s == "s102_only" || s == "s-102 only") {
    out = WdoPickSource::S102Only;
    return true;
  }
  if (s == "s104ands102" || s == "s104_and_s102" || s == "s-104 & s-102") {
    out = WdoPickSource::S104AndS102;
    return true;
  }
  if (s == "s101ands104" || s == "s101_and_s104" || s == "s-101 & s-104") {
    out = WdoPickSource::S101AndS104;
    return true;
  }
  if (s == "verticalclearance" || s == "vertical_clearance") {
    out = WdoPickSource::VerticalClearance;
    return true;
  }
  return false;
}

void add_issue(WlaDisplayOperationReport& r,
               WdoIssueSeverity sev,
               std::string code,
               std::string subject,
               std::string message) {
  if (sev == WdoIssueSeverity::Invalid) {
    ++r.invalid_count;
  } else {
    ++r.warning_count;
  }
  r.issues.push_back(WdoValidationIssue{sev, std::move(code), std::move(subject), std::move(message)});
}

}  // namespace

const char* wdo_verdict_name(WdoVerdict v) {
  switch (v) {
    case WdoVerdict::Valid: return "Valid";
    case WdoVerdict::Warning: return "Warning";
    case WdoVerdict::Invalid: return "Invalid";
  }
  return "Unknown";
}

const char* wdo_pick_source_name(WdoPickSource s) {
  switch (s) {
    case WdoPickSource::None: return "None";
    case WdoPickSource::S102Only: return "S-102 only";
    case WdoPickSource::S104AndS102: return "S-104 & S-102";
    case WdoPickSource::S101AndS104: return "S-101 & S-104";
    case WdoPickSource::VerticalClearance: return "VerticalClearance";
  }
  return "Unknown";
}

double compute_wla_adjusted_value(bool is_vertical_clearance,
                                  double raw_value_m,
                                  double water_level_m) {
  return is_vertical_clearance ? (raw_value_m - water_level_m) : (raw_value_m + water_level_m);
}

WdoScenario builtin_s164_wla_display_operation_scenario() {
  WdoScenario sc;
  sc.scenario_name = "IHO S-164 §3.10 WLA Reference Suite";

  // §3.10.1 WaterLevelAdjustment
  sc.enable_checks.push_back(WdoEnableCheck{
      "WLA_EN_1", true, 2, 11.4, 100.0, true, true, "LAT", "LAT"});

  // §3.10.2–§3.10.3 AdjustmentOfDepthValues & WLAFeatureInformation (4 Pick Report sources)
  sc.adjustments.push_back(WdoAdjustmentItem{"ADJ_S102", false, 11.2, 0.0, WdoPickSource::S102Only, false, 0.0});
  sc.adjustments.push_back(WdoAdjustmentItem{"ADJ_S104_S102", false, 10.6, 1.2, WdoPickSource::S104AndS102, false, 0.0});
  sc.adjustments.push_back(WdoAdjustmentItem{"ADJ_S101_S104", false, 10.8, 0.9, WdoPickSource::S101AndS104, false, 0.0});
  sc.adjustments.push_back(WdoAdjustmentItem{"ADJ_VCLR", true, 25.0, 1.4, WdoPickSource::VerticalClearance, false, 0.0});

  // §3.10.4 WLATimePeriod (2021-11-08 12:30–14:00 UTC, conservative minimum 0.3 m)
  sc.time_periods.push_back(WdoTimePeriodCheck{
      "TP_1230_1400", "2021-11-08T12:30:00Z", "2021-11-08T14:00:00Z",
      {0.8, 0.5, 0.3, 0.6}, 11.0, 11.4, true, false, 0.0});

  // §3.10.5 IncompatibleDatums (3 NW rejected, 1 SE accepted)
  sc.datum_datasets.push_back(WdoDatumDataset{"104AA005X01NW.H5", "LAT", "MSL", false, true});
  sc.datum_datasets.push_back(WdoDatumDataset{"102AA005X01NW.H5", "LAT", "MSL", false, true});
  sc.datum_datasets.push_back(WdoDatumDataset{"111AA005X01NW.H5", "LAT", "MSL", false, true});
  sc.datum_datasets.push_back(WdoDatumDataset{"102AA005X01SE.H5", "LAT", "LAT", false, true});

  // §3.10.6 WLAPlanning1 (101AA00X01NW.000, 11 kn, 11.4 m: low water shoal warning, high water clear)
  sc.route_plans.push_back(WdoRoutePlanCheck{
      "WLAPlanning1_LowWater", "101AA00X01NW.000", "2021-11-08T06:00:00Z",
      11.0, 11.4, 10.9, 0.2, false, false});
  sc.route_plans.push_back(WdoRoutePlanCheck{
      "WLAPlanning1_HighWater", "101AA00X01NW.000", "2021-11-08T12:00:00Z",
      11.0, 11.4, 10.9, 1.3, false, false});

  return sc;
}

WlaDisplayOperationReport evaluate_wla_display_operation(const WdoScenario& scenario) {
  WlaDisplayOperationReport report;
  report.scenario_name = scenario.scenario_name.empty()
                             ? std::string("S-164 WLA Display & Operation")
                             : scenario.scenario_name;
  report.enable_check_count = static_cast<int>(scenario.enable_checks.size());
  report.adjustment_count = static_cast<int>(scenario.adjustments.size());
  report.time_period_count = static_cast<int>(scenario.time_periods.size());
  report.route_plan_count = static_cast<int>(scenario.route_plans.size());

  if (scenario.enable_checks.empty() && scenario.adjustments.empty() &&
      scenario.time_periods.empty() && scenario.datum_datasets.empty() &&
      scenario.route_plans.empty()) {
    add_issue(report, WdoIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "WLA scenario must contain at least one check item.");
    report.verdict = WdoVerdict::Invalid;
    return report;
  }

  std::string first_wla_active_id;
  std::string first_rejected_datum_id;
  std::string first_shoal_plan_id;

  // 1. §3.10.1 Enable checks
  std::unordered_set<std::string> seen_enable;
  for (std::size_t i = 0; i < scenario.enable_checks.size(); ++i) {
    const WdoEnableCheck& e = scenario.enable_checks[i];
    const std::string subj = e.check_id.empty() ? ("enable#" + std::to_string(i)) : e.check_id;
    bool ok = true;
    if (e.check_id.empty() || !seen_enable.insert(e.check_id).second) {
      add_issue(report, WdoIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "enable check_id must be non-empty and unique.");
      ok = false;
    }
    if (!std::isfinite(e.safety_contour_m) || e.safety_contour_m < 0.0 ||
        !std::isfinite(e.wla_boundary_m) || e.wla_boundary_m <= 0.0) {
      add_issue(report, WdoIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "safety_contour_m must be >= 0 and wla_boundary_m must be > 0.");
      ok = false;
    }
    if (!ok) continue;

    if (e.wla_enabled) {
      if (!e.permanent_indication_shown) {
        add_issue(report, WdoIssueSeverity::Invalid, "MissingWlaPermanentIndication", e.check_id,
                  "WLA active mode requires permanent indication (S-164 §3.10.1).");
      } else if (first_wla_active_id.empty()) {
        first_wla_active_id = e.check_id;
      }
      if (!e.wla_boundary_shown) {
        add_issue(report, WdoIssueSeverity::Invalid, "MissingWlaBoundary", e.check_id,
                  "WLA active mode requires WLA boundary display.");
      }
      if (e.s102_legend_datum.empty() || e.s104_legend_datum.empty()) {
        add_issue(report, WdoIssueSeverity::Invalid, "MissingLegendVerticalDatum", e.check_id,
                  "WLA legend must report both S-102 and S-104 vertical datums.");
      }
    }
  }

  // 2. §3.10.2–§3.10.3 Adjustments & Pick Report sources
  std::unordered_set<std::string> seen_adj;
  for (std::size_t i = 0; i < scenario.adjustments.size(); ++i) {
    const WdoAdjustmentItem& a = scenario.adjustments[i];
    const std::string subj = a.item_id.empty() ? ("adj#" + std::to_string(i)) : a.item_id;
    bool ok = true;
    if (a.item_id.empty() || !seen_adj.insert(a.item_id).second) {
      add_issue(report, WdoIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "adjustment item_id must be non-empty and unique.");
      ok = false;
    }
    if (!std::isfinite(a.raw_value_m) || !std::isfinite(a.water_level_m)) {
      add_issue(report, WdoIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "adjustment raw_value_m and water_level_m must be finite.");
      ok = false;
    }
    if (!ok) continue;

    const double expected = compute_wla_adjusted_value(a.is_vertical_clearance, a.raw_value_m, a.water_level_m);
    report.adjustment_results.push_back(WdoAdjustmentResult{a.item_id, a.is_vertical_clearance, expected, a.pick_source});

    if (a.pick_source == WdoPickSource::None) {
      add_issue(report, WdoIssueSeverity::Invalid, "MissingPickReportSource", a.item_id,
                "Pick Report must attribute WLA source (S-164 §3.10.3).");
    }
    if (a.observed_supplied) {
      if (!std::isfinite(a.observed_adjusted_m) || std::fabs(a.observed_adjusted_m - expected) > 1e-3) {
        add_issue(report, WdoIssueSeverity::Invalid, "AdjustedDepthMismatch", a.item_id,
                  "Observed WLA adjusted value differs from expected value by > 1e-3 m.");
      }
    }
  }

  // 3. §3.10.4 Time Period conservative water level
  std::unordered_set<std::string> seen_tp;
  for (std::size_t i = 0; i < scenario.time_periods.size(); ++i) {
    const WdoTimePeriodCheck& tp = scenario.time_periods[i];
    const std::string subj = tp.check_id.empty() ? ("tp#" + std::to_string(i)) : tp.check_id;
    bool ok = true;
    if (tp.check_id.empty() || !seen_tp.insert(tp.check_id).second) {
      add_issue(report, WdoIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "time_period check_id must be non-empty and unique.");
      ok = false;
    }
    if (!std::isfinite(tp.raw_depth_m) || !std::isfinite(tp.safety_contour_m) || tp.safety_contour_m < 0.0) {
      add_issue(report, WdoIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "time_period raw_depth_m and safety_contour_m must be finite with safety_contour_m >= 0.");
      ok = false;
    }
    if (!ok) continue;

    bool tp_valid = true;
    if (tp.start_utc.empty() || tp.end_utc.empty() || tp.end_utc <= tp.start_utc) {
      add_issue(report, WdoIssueSeverity::Invalid, "InvalidTimePeriod", tp.check_id,
                "Time period must have non-empty UTC timestamps with start_utc < end_utc.");
      tp_valid = false;
    }
    if (tp.window_water_levels_m.empty()) {
      add_issue(report, WdoIssueSeverity::Invalid, "InvalidTimePeriod", tp.check_id,
                "Time period window_water_levels_m must not be empty.");
      tp_valid = false;
    } else {
      for (double v : tp.window_water_levels_m) {
        if (!std::isfinite(v)) {
          add_issue(report, WdoIssueSeverity::Invalid, "InvalidScenarioConfig", tp.check_id,
                    "Time period water level sample must be finite.");
          tp_valid = false;
          break;
        }
      }
    }
    if (!tp.permanent_time_period_indication) {
      add_issue(report, WdoIssueSeverity::Invalid, "InvalidTimePeriod", tp.check_id,
                "WLA time period requires permanent indication (S-164 §3.10.4).");
      tp_valid = false;
    }
    if (!tp_valid) continue;

    const double min_wl = *std::min_element(tp.window_water_levels_m.begin(), tp.window_water_levels_m.end());
    const double adj_d = tp.raw_depth_m + min_wl;
    const bool shoal = adj_d < tp.safety_contour_m;
    report.time_period_results.push_back(WdoTimePeriodResult{tp.check_id, min_wl, adj_d, shoal});

    if (tp.observed_supplied) {
      if (!std::isfinite(tp.observed_conservative_wl_m) ||
          std::fabs(tp.observed_conservative_wl_m - min_wl) > 1e-3) {
        add_issue(report, WdoIssueSeverity::Invalid, "AdjustedDepthMismatch", tp.check_id,
                  "Observed conservative water level differs from window minimum.");
      }
    }
  }

  // 4. §3.10.5 Vertical Datum compatibility
  std::unordered_set<std::string> seen_datum;
  for (std::size_t i = 0; i < scenario.datum_datasets.size(); ++i) {
    const WdoDatumDataset& d = scenario.datum_datasets[i];
    const std::string subj = d.dataset_id.empty() ? ("datum#" + std::to_string(i)) : d.dataset_id;
    bool ok = true;
    if (d.dataset_id.empty() || !seen_datum.insert(d.dataset_id).second) {
      add_issue(report, WdoIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "datum dataset_id must be non-empty and unique.");
      ok = false;
    }
    if (d.reference_vertical_datum.empty() || d.dataset_vertical_datum.empty()) {
      add_issue(report, WdoIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "vertical datum identifiers must be non-empty.");
      ok = false;
    }
    if (!ok) continue;

    const bool expected_acc = (d.dataset_vertical_datum == d.reference_vertical_datum);
    report.datum_results.push_back(WdoDatumResult{d.dataset_id, expected_acc});
    if (expected_acc) {
      ++report.accepted_datum_count;
    } else {
      ++report.rejected_datum_count;
      if (first_rejected_datum_id.empty()) first_rejected_datum_id = d.dataset_id;
    }

    if (d.observed_supplied) {
      if (!expected_acc && d.observed_accepted) {
        add_issue(report, WdoIssueSeverity::Invalid, "IncompatibleDatumAccepted", d.dataset_id,
                  "Dataset with incompatible vertical datum must be rejected on install (S-164 §3.10.5).");
      } else if (expected_acc && !d.observed_accepted) {
        add_issue(report, WdoIssueSeverity::Invalid, "CompatibleDatumRejected", d.dataset_id,
                  "Dataset with compatible vertical datum must not be rejected.");
      }
    }
  }

  // 5. §3.10.6 WLA Route Planning check
  std::unordered_set<std::string> seen_plan;
  for (std::size_t i = 0; i < scenario.route_plans.size(); ++i) {
    const WdoRoutePlanCheck& rp = scenario.route_plans[i];
    const std::string subj = rp.plan_id.empty() ? ("plan#" + std::to_string(i)) : rp.plan_id;
    bool ok = true;
    if (rp.plan_id.empty() || !seen_plan.insert(rp.plan_id).second) {
      add_issue(report, WdoIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "route plan_id must be non-empty and unique.");
      ok = false;
    }
    if (rp.cell_id.empty() || !std::isfinite(rp.speed_kn) || rp.speed_kn <= 0.0 ||
        !std::isfinite(rp.safety_contour_m) || rp.safety_contour_m < 0.0 ||
        !std::isfinite(rp.min_leg_raw_depth_m) || !std::isfinite(rp.water_level_at_eta_m)) {
      add_issue(report, WdoIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "route plan requires non-empty cell_id, speed_kn > 0, safety_contour_m >= 0, and finite depths.");
      ok = false;
    }
    if (!ok) continue;

    const double adj_d = rp.min_leg_raw_depth_m + rp.water_level_at_eta_m;
    const bool expected_shoal = adj_d < rp.safety_contour_m;
    report.route_plan_results.push_back(WdoRoutePlanResult{rp.plan_id, adj_d, expected_shoal});
    if (expected_shoal) {
      ++report.route_shoal_warning_count;
      if (first_shoal_plan_id.empty()) first_shoal_plan_id = rp.plan_id;
    }
    if (rp.observed_supplied && rp.observed_shoal_warning != expected_shoal) {
      add_issue(report, WdoIssueSeverity::Invalid, "RouteWlaCheckMismatch", rp.plan_id,
                expected_shoal ? "Route plan failed to raise required shoal warning under WLA."
                               : "Route plan raised spurious shoal warning under WLA.");
    }
  }

  // Frozen 3 Warning rules
  if (!first_wla_active_id.empty()) {
    add_issue(report, WdoIssueSeverity::Warning, "WlaActivePermanentNotice", first_wla_active_id,
              "Water Level Adjustment is active with permanent mariner notice.");
  }
  if (!first_rejected_datum_id.empty()) {
    add_issue(report, WdoIssueSeverity::Warning, "IncompatibleDatasetsRejected", first_rejected_datum_id,
              "One or more datasets rejected due to incompatible vertical datum.");
  }
  if (!first_shoal_plan_id.empty()) {
    add_issue(report, WdoIssueSeverity::Warning, "RouteShoalUnderWla", first_shoal_plan_id,
              "Planned route triggers shoal warning at departure time under WLA.");
  }

  if (report.invalid_count > 0) {
    report.verdict = WdoVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = WdoVerdict::Warning;
  } else {
    report.verdict = WdoVerdict::Valid;
  }
  return report;
}

bool parse_wla_display_operation_ini(std::string_view text, WdoScenario& out, std::string& error) {
  out = WdoScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Sec { None, Scenario, Enable, Adjustment, TimePeriod, Datum, RoutePlan };
  Sec sec = Sec::None;

  std::size_t pos = 0;
  int lineno = 0;
  while (pos <= text.size()) {
    const std::size_t nl = text.find('\n', pos);
    std::string_view line = (nl == std::string_view::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
    ++lineno;
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    const std::string t = trim(line);

    if (!t.empty() && t[0] != '#' && t[0] != ';') {
      if (t.front() == '[' && t.back() == ']') {
        const std::string name = to_lower(trim(std::string_view(t).substr(1, t.size() - 2)));
        if (name == "scenario") {
          sec = Sec::Scenario;
        } else if (name == "enable") {
          sec = Sec::Enable;
          out.enable_checks.emplace_back();
        } else if (name == "adjustment") {
          sec = Sec::Adjustment;
          out.adjustments.emplace_back();
        } else if (name == "time_period") {
          sec = Sec::TimePeriod;
          out.time_periods.emplace_back();
        } else if (name == "datum") {
          sec = Sec::Datum;
          out.datum_datasets.emplace_back();
        } else if (name == "route_plan") {
          sec = Sec::RoutePlan;
          out.route_plans.emplace_back();
        } else {
          error = "Line " + std::to_string(lineno) + ": unknown section [" + name + "]";
          return false;
        }
      } else {
        const std::size_t eq = t.find('=');
        if (eq == std::string::npos) {
          error = "Line " + std::to_string(lineno) + ": expected key = value";
          return false;
        }
        const std::string k = to_lower(trim(std::string_view(t).substr(0, eq)));
        const std::string v = trim(std::string_view(t).substr(eq + 1));

        if (sec == Sec::Scenario) {
          if (k == "scenario_name" || k == "name") {
            out.scenario_name = v;
          } else {
            error = "Line " + std::to_string(lineno) + ": unknown [scenario] key '" + k + "'";
            return false;
          }
        } else if (sec == Sec::Enable) {
          WdoEnableCheck& e = out.enable_checks.back();
          if (k == "check_id") e.check_id = v;
          else if (k == "wla_enabled") { if (!parse_bool(v, e.wla_enabled)) { error = "Line " + std::to_string(lineno) + ": invalid wla_enabled"; return false; } }
          else if (k == "interop_level") { if (!parse_int(v, e.interop_level)) { error = "Line " + std::to_string(lineno) + ": invalid interop_level"; return false; } }
          else if (k == "safety_contour_m") { if (!parse_double(v, e.safety_contour_m)) { error = "Line " + std::to_string(lineno) + ": invalid safety_contour_m"; return false; } }
          else if (k == "wla_boundary_m") { if (!parse_double(v, e.wla_boundary_m)) { error = "Line " + std::to_string(lineno) + ": invalid wla_boundary_m"; return false; } }
          else if (k == "permanent_indication_shown") { if (!parse_bool(v, e.permanent_indication_shown)) { error = "Line " + std::to_string(lineno) + ": invalid permanent_indication_shown"; return false; } }
          else if (k == "wla_boundary_shown") { if (!parse_bool(v, e.wla_boundary_shown)) { error = "Line " + std::to_string(lineno) + ": invalid wla_boundary_shown"; return false; } }
          else if (k == "s102_legend_datum") e.s102_legend_datum = v;
          else if (k == "s104_legend_datum") e.s104_legend_datum = v;
          else { error = "Line " + std::to_string(lineno) + ": unknown [enable] key '" + k + "'"; return false; }
        } else if (sec == Sec::Adjustment) {
          WdoAdjustmentItem& a = out.adjustments.back();
          if (k == "item_id") a.item_id = v;
          else if (k == "is_vertical_clearance") { if (!parse_bool(v, a.is_vertical_clearance)) { error = "Line " + std::to_string(lineno) + ": invalid is_vertical_clearance"; return false; } }
          else if (k == "raw_value_m") { if (!parse_double(v, a.raw_value_m)) { error = "Line " + std::to_string(lineno) + ": invalid raw_value_m"; return false; } }
          else if (k == "water_level_m") { if (!parse_double(v, a.water_level_m)) { error = "Line " + std::to_string(lineno) + ": invalid water_level_m"; return false; } }
          else if (k == "pick_source") { if (!parse_pick_source(v, a.pick_source)) { error = "Line " + std::to_string(lineno) + ": invalid pick_source"; return false; } }
          else if (k == "observed_adjusted_m") {
            if (!parse_double(v, a.observed_adjusted_m)) { error = "Line " + std::to_string(lineno) + ": invalid observed_adjusted_m"; return false; }
            a.observed_supplied = true;
          } else { error = "Line " + std::to_string(lineno) + ": unknown [adjustment] key '" + k + "'"; return false; }
        } else if (sec == Sec::TimePeriod) {
          WdoTimePeriodCheck& tp = out.time_periods.back();
          if (k == "check_id") tp.check_id = v;
          else if (k == "start_utc") tp.start_utc = v;
          else if (k == "end_utc") tp.end_utc = v;
          else if (k == "window_water_levels_m") { if (!parse_double_list(v, tp.window_water_levels_m)) { error = "Line " + std::to_string(lineno) + ": invalid window_water_levels_m"; return false; } }
          else if (k == "raw_depth_m") { if (!parse_double(v, tp.raw_depth_m)) { error = "Line " + std::to_string(lineno) + ": invalid raw_depth_m"; return false; } }
          else if (k == "safety_contour_m") { if (!parse_double(v, tp.safety_contour_m)) { error = "Line " + std::to_string(lineno) + ": invalid safety_contour_m"; return false; } }
          else if (k == "permanent_time_period_indication") { if (!parse_bool(v, tp.permanent_time_period_indication)) { error = "Line " + std::to_string(lineno) + ": invalid permanent_time_period_indication"; return false; } }
          else if (k == "observed_conservative_wl_m") {
            if (!parse_double(v, tp.observed_conservative_wl_m)) { error = "Line " + std::to_string(lineno) + ": invalid observed_conservative_wl_m"; return false; }
            tp.observed_supplied = true;
          } else { error = "Line " + std::to_string(lineno) + ": unknown [time_period] key '" + k + "'"; return false; }
        } else if (sec == Sec::Datum) {
          WdoDatumDataset& d = out.datum_datasets.back();
          if (k == "dataset_id") d.dataset_id = v;
          else if (k == "reference_vertical_datum") d.reference_vertical_datum = v;
          else if (k == "dataset_vertical_datum") d.dataset_vertical_datum = v;
          else if (k == "observed_accepted") {
            if (!parse_bool(v, d.observed_accepted)) { error = "Line " + std::to_string(lineno) + ": invalid observed_accepted"; return false; }
            d.observed_supplied = true;
          } else { error = "Line " + std::to_string(lineno) + ": unknown [datum] key '" + k + "'"; return false; }
        } else if (sec == Sec::RoutePlan) {
          WdoRoutePlanCheck& rp = out.route_plans.back();
          if (k == "plan_id") rp.plan_id = v;
          else if (k == "cell_id") rp.cell_id = v;
          else if (k == "departure_utc") rp.departure_utc = v;
          else if (k == "speed_kn") { if (!parse_double(v, rp.speed_kn)) { error = "Line " + std::to_string(lineno) + ": invalid speed_kn"; return false; } }
          else if (k == "safety_contour_m") { if (!parse_double(v, rp.safety_contour_m)) { error = "Line " + std::to_string(lineno) + ": invalid safety_contour_m"; return false; } }
          else if (k == "min_leg_raw_depth_m") { if (!parse_double(v, rp.min_leg_raw_depth_m)) { error = "Line " + std::to_string(lineno) + ": invalid min_leg_raw_depth_m"; return false; } }
          else if (k == "water_level_at_eta_m") { if (!parse_double(v, rp.water_level_at_eta_m)) { error = "Line " + std::to_string(lineno) + ": invalid water_level_at_eta_m"; return false; } }
          else if (k == "observed_shoal_warning") {
            if (!parse_bool(v, rp.observed_shoal_warning)) { error = "Line " + std::to_string(lineno) + ": invalid observed_shoal_warning"; return false; }
            rp.observed_supplied = true;
          } else { error = "Line " + std::to_string(lineno) + ": unknown [route_plan] key '" + k + "'"; return false; }
        } else {
          error = "Line " + std::to_string(lineno) + ": key outside section";
          return false;
        }
      }
    }

    if (nl == std::string_view::npos) break;
    pos = nl + 1;
  }

  return true;
}

bool load_wla_display_operation_file(const std::string& path, WdoScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    error = "Failed to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_wla_display_operation_ini(oss.str(), out, error);
}

std::string format_wla_display_operation_summary(const WlaDisplayOperationReport& report) {
  std::ostringstream oss;
  oss << "S-164 WLA Display & Operation Report\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << wdo_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "EnableChecks=" << report.enable_check_count
      << " | Adjustments=" << report.adjustment_count
      << " | TimePeriods=" << report.time_period_count
      << " | Datum Acc=" << report.accepted_datum_count
      << " Rej=" << report.rejected_datum_count
      << " | RoutePlans=" << report.route_plan_count
      << " Shoal=" << report.route_shoal_warning_count << "\n";

  for (const auto& a : report.adjustment_results) {
    oss << "  - [ADJ] " << a.item_id << " (" << (a.is_vertical_clearance ? "VClr" : "Depth")
        << "): adj=" << std::fixed << std::setprecision(2) << a.expected_adjusted_m
        << "m src=" << wdo_pick_source_name(a.pick_source) << "\n";
  }
  for (const auto& tp : report.time_period_results) {
    oss << "  - [TP] " << tp.check_id << ": min_wl=" << std::fixed << std::setprecision(2)
        << tp.conservative_wl_m << "m adj_d=" << tp.adjusted_depth_m << "m"
        << (tp.shoal_warning ? " SHOAL" : " OK") << "\n";
  }
  for (const auto& d : report.datum_results) {
    oss << "  - [DATUM] " << d.dataset_id << ": " << (d.expected_accepted ? "ACCEPTED" : "REJECTED") << "\n";
  }
  for (const auto& rp : report.route_plan_results) {
    oss << "  - [ROUTE] " << rp.plan_id << ": adj_d=" << std::fixed << std::setprecision(2)
        << rp.adjusted_depth_m << "m" << (rp.expected_shoal_warning ? " SHOAL_WARN" : " PASS") << "\n";
  }
  if (!report.issues.empty()) {
    oss << "Diagnostics:\n";
    for (const auto& iss : report.issues) {
      oss << "  [" << (iss.severity == WdoIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
          << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
    }
  }
  return oss.str();
}

}  // namespace s100
