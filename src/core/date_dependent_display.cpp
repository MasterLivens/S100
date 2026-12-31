#include "s100/date_dependent_display.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <sstream>
#include <unordered_set>

namespace s100 {

namespace {

std::string trim(std::string_view sv) {
  std::size_t start = 0;
  while (start < sv.size() && std::isspace(static_cast<unsigned char>(sv[start]))) {
    ++start;
  }
  std::size_t end = sv.size();
  while (end > start && std::isspace(static_cast<unsigned char>(sv[end - 1]))) {
    --end;
  }
  return std::string(sv.substr(start, end - start));
}

std::string to_lower_ascii(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (char c : sv) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

bool parse_bool_strict(std::string_view raw, bool& out) {
  const std::string low = to_lower_ascii(trim(raw));
  if (low == "true" || low == "1" || low == "yes" || low == "on") {
    out = true;
    return true;
  }
  if (low == "false" || low == "0" || low == "no" || low == "off") {
    out = false;
    return true;
  }
  return false;
}

bool parse_double_strict(std::string_view raw, double& out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  try {
    std::size_t pos = 0;
    const double val = std::stod(s, &pos);
    if (pos != s.size() || !std::isfinite(val)) return false;
    out = val;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_kind_strict(std::string_view raw, DddTemporalKind& out) {
  const std::string low = to_lower_ascii(trim(raw));
  if (low == "datestartend" || low == "date_start_end") {
    out = DddTemporalKind::DateStartEnd;
    return true;
  }
  if (low == "periodicdaterange" || low == "periodic_date_range" || low == "periodic") {
    out = DddTemporalKind::PeriodicDateRange;
    return true;
  }
  if (low == "fixeddaterange" || low == "fixed_date_range" || low == "fixed") {
    out = DddTemporalKind::FixedDateRange;
    return true;
  }
  return false;
}

bool parse_view_mode_strict(std::string_view raw, DddViewMode& out) {
  const std::string low = to_lower_ascii(trim(raw));
  if (low == "currentdate" || low == "current_date" || low == "current") {
    out = DddViewMode::CurrentDate;
    return true;
  }
  if (low == "singledate" || low == "single_date" || low == "single") {
    out = DddViewMode::SingleDate;
    return true;
  }
  if (low == "daterange" || low == "date_range" || low == "range") {
    out = DddViewMode::DateRange;
    return true;
  }
  return false;
}

bool is_leap_year(int y) {
  return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int days_in_month(int y, int m) {
  static constexpr int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m < 1 || m > 12) return 0;
  if (m == 2 && is_leap_year(y)) return 29;
  return kDays[m - 1];
}

struct Ymd {
  int year{0};
  int month{0};
  int day{0};
  int key() const { return year * 10000 + month * 100 + day; }
  int md_key() const { return month * 100 + day; }
};

struct Md {
  int month{0};
  int day{0};
  int key() const { return month * 100 + day; }
};

bool parse_ymd(const std::string& s, Ymd& out) {
  if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (i == 4 || i == 7) continue;
    if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
  }
  const int y = std::stoi(s.substr(0, 4));
  const int m = std::stoi(s.substr(5, 2));
  const int d = std::stoi(s.substr(8, 2));
  if (y < 1 || m < 1 || m > 12) return false;
  const int dim = days_in_month(y, m);
  if (d < 1 || d > dim) return false;
  out = Ymd{y, m, d};
  return true;
}

bool parse_md(const std::string& s, Md& out) {
  if (s.size() != 5 || s[2] != '-') return false;
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (i == 2) continue;
    if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
  }
  const int m = std::stoi(s.substr(0, 2));
  const int d = std::stoi(s.substr(3, 2));
  if (m < 1 || m > 12) return false;
  // Allow Feb 29 as a valid periodic MM-DD (leap year 2024)
  const int dim = days_in_month(2024, m);
  if (d < 1 || d > dim) return false;
  out = Md{m, d};
  return true;
}

bool md_in_periodic(int md_key, int start_md, int end_md) {
  if (start_md <= end_md) {
    return md_key >= start_md && md_key <= end_md;
  }
  return md_key >= start_md || md_key <= end_md;
}

// Check if closed viewing window [v_start, v_end] intersects periodic [start_md, end_md]
bool periodic_intersects_window(const Ymd& v_start, const Ymd& v_end, const Md& p_start, const Md& p_end) {
  const int vs = v_start.key();
  const int ve = v_end.key();
  const int sm = p_start.key();
  const int em = p_end.key();

  // If viewing window spans >= 1 full year (>= 366 days), it definitely hits every MM-DD
  if (v_end.year - v_start.year >= 2) {
    return true;
  }

  // Test candidate concrete annual windows overlapping v_start.year - 1 .. v_end.year + 1
  for (int y = v_start.year - 1; y <= v_end.year + 1; ++y) {
    int win_start_y = y;
    int win_end_y = (sm <= em) ? y : (y + 1);
    int ds = std::min(p_start.day, days_in_month(win_start_y, p_start.month));
    int de = std::min(p_end.day, days_in_month(win_end_y, p_end.month));
    const int ws = Ymd{win_start_y, p_start.month, ds}.key();
    const int we = Ymd{win_end_y, p_end.month, de}.key();
    if (ws <= ve && we >= vs) {
      return true;
    }
  }
  // Fallback single-day check
  if (vs == ve) {
    return md_in_periodic(v_start.md_key(), sm, em);
  }
  return false;
}

void add_issue(DateDependentDisplayReport& report,
               DddIssueSeverity sev,
               const std::string& code,
               const std::string& subject,
               const std::string& message) {
  report.issues.push_back(DddValidationIssue{sev, code, subject, message});
  if (sev == DddIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
}

bool evaluate_temporal_window(DddTemporalKind kind,
                              const std::string& date_start,
                              const std::string& date_end,
                              const Ymd& v_start,
                              const Ymd& v_end,
                              bool& out_active,
                              bool& out_periodic_wrap,
                              std::string& out_cfg_err) {
  out_active = false;
  out_periodic_wrap = false;
  out_cfg_err.clear();

  if (kind == DddTemporalKind::PeriodicDateRange) {
    Md ps, pe;
    if (date_start.empty() || date_end.empty() || !parse_md(date_start, ps) || !parse_md(date_end, pe)) {
      out_cfg_err = "PeriodicDateRange requires valid MM-DD date_start and date_end";
      return false;
    }
    out_periodic_wrap = (ps.key() > pe.key());
    out_active = periodic_intersects_window(v_start, v_end, ps, pe);
    return true;
  }

  if (kind == DddTemporalKind::FixedDateRange) {
    Ymd fs, fe;
    if (date_start.empty() || date_end.empty() || !parse_ymd(date_start, fs) || !parse_ymd(date_end, fe)) {
      out_cfg_err = "FixedDateRange requires valid YYYY-MM-DD date_start and date_end";
      return false;
    }
    if (fe.key() < fs.key()) {
      out_cfg_err = "FixedDateRange date_end < date_start";
      return false;
    }
    out_active = (fs.key() <= v_end.key() && fe.key() >= v_start.key());
    return true;
  }

  // DateStartEnd: at least one bound required, open-ended allowed
  if (date_start.empty() && date_end.empty()) {
    out_cfg_err = "DateStartEnd requires at least one of date_start or date_end";
    return false;
  }
  bool has_s = false;
  bool has_e = false;
  Ymd ds, de;
  if (!date_start.empty()) {
    if (!parse_ymd(date_start, ds)) {
      out_cfg_err = "Invalid YYYY-MM-DD date_start '" + date_start + "'";
      return false;
    }
    has_s = true;
  }
  if (!date_end.empty()) {
    if (!parse_ymd(date_end, de)) {
      out_cfg_err = "Invalid YYYY-MM-DD date_end '" + date_end + "'";
      return false;
    }
    has_e = true;
  }
  if (has_s && has_e && de.key() < ds.key()) {
    out_cfg_err = "DateStartEnd date_end < date_start";
    return false;
  }
  const bool starts_before_end = !has_s || (ds.key() <= v_end.key());
  const bool ends_after_start = !has_e || (de.key() >= v_start.key());
  out_active = starts_before_end && ends_after_start;
  return true;
}

} // namespace

const char* ddd_verdict_name(DddVerdict v) {
  switch (v) {
    case DddVerdict::Valid:
      return "Valid";
    case DddVerdict::Warning:
      return "Warning";
    case DddVerdict::Invalid:
      return "Invalid";
  }
  return "Invalid";
}

const char* ddd_temporal_kind_name(DddTemporalKind k) {
  switch (k) {
    case DddTemporalKind::DateStartEnd:
      return "DateStartEnd";
    case DddTemporalKind::PeriodicDateRange:
      return "PeriodicDateRange";
    case DddTemporalKind::FixedDateRange:
      return "FixedDateRange";
  }
  return "DateStartEnd";
}

const char* ddd_view_mode_name(DddViewMode m) {
  switch (m) {
    case DddViewMode::CurrentDate:
      return "CurrentDate";
    case DddViewMode::SingleDate:
      return "SingleDate";
    case DddViewMode::DateRange:
      return "DateRange";
  }
  return "CurrentDate";
}

DddScenario builtin_s164_date_dependent_display_scenario() {
  DddScenario s;
  s.scenario_name = "IHO S-164 §3.3.3 Date Dependent Display & Route Suite";

  // §3.3.3.1: DateStart/DateEnd on buoy - hidden on current date (2026-12-31)
  {
    DddFeatureCheck f;
    f.check_id = "DDD_BUOY_CURR";
    f.feature_name = "BuoyLateral";
    f.kind = DddTemporalKind::DateStartEnd;
    f.date_start = "2022-02-01";
    f.date_end = "2022-03-01";
    f.view_mode = DddViewMode::CurrentDate;
    f.current_date = "2026-12-31";
    f.observed_visible = false;
    f.highlight_date_dependent_on = true;
    f.observed_highlighted = false;
    f.not_real_time_notice_shown = false;
    s.feature_checks.push_back(std::move(f));
  }

  // §3.3.3.1: DateStart/DateEnd on buoy - visible on SingleDate 2022-02-18 with "Display Not Real Time"
  {
    DddFeatureCheck f;
    f.check_id = "DDD_BUOY_SINGLE";
    f.feature_name = "BuoyLateral";
    f.kind = DddTemporalKind::DateStartEnd;
    f.date_start = "2022-02-01";
    f.date_end = "2022-03-01";
    f.view_mode = DddViewMode::SingleDate;
    f.current_date = "2026-12-31";
    f.viewing_start = "2022-02-18";
    f.observed_visible = true;
    f.highlight_date_dependent_on = true;
    f.observed_highlighted = true;
    f.not_real_time_notice_shown = true;
    f.not_real_time_notice_text = "Display Not Real Time (2022-02-18)";
    s.feature_checks.push_back(std::move(f));
  }

  // §3.3.3.2: PeriodicDateRange year-wrap (11-01..03-31) on buoy
  {
    DddFeatureCheck f;
    f.check_id = "DDD_PERIODIC_WRAP";
    f.feature_name = "BuoySpecialPurposeGeneral";
    f.kind = DddTemporalKind::PeriodicDateRange;
    f.date_start = "11-01";
    f.date_end = "03-31";
    f.view_mode = DddViewMode::DateRange;
    f.current_date = "2026-06-15";
    f.viewing_start = "2026-12-20";
    f.viewing_end = "2027-01-10";
    f.observed_visible = true;
    f.highlight_date_dependent_on = true;
    f.observed_highlighted = true;
    f.not_real_time_notice_shown = true;
    f.not_real_time_notice_text = "Display Not Real Time (2026-12-20..2027-01-10)";
    s.feature_checks.push_back(std::move(f));
  }

  // §3.3.3.3: FixedDateRange on TSS (2023-11-01..2023-12-01)
  {
    DddFeatureCheck f;
    f.check_id = "DDD_TSS_FIXED";
    f.feature_name = "TrafficSeparationSchemeLanePart";
    f.kind = DddTemporalKind::FixedDateRange;
    f.date_start = "2023-11-01";
    f.date_end = "2023-12-01";
    f.view_mode = DddViewMode::SingleDate;
    f.current_date = "2026-12-31";
    f.viewing_start = "2023-11-15";
    f.observed_visible = true;
    f.highlight_date_dependent_on = true;
    f.observed_highlighted = true;
    f.not_real_time_notice_shown = true;
    f.not_real_time_notice_text = "Display Not Real Time (2023-11-15)";
    s.feature_checks.push_back(std::move(f));
  }

  // Route checks: Buoy (0.10 NM) active in XTD, TSS (0.20 NM) active in XTD, out-of-range silent
  {
    DddRouteCheck r;
    r.check_id = "DDD_RT_BUOY_IN";
    r.feature_name = "BuoyLateral";
    r.kind = DddTemporalKind::DateStartEnd;
    r.date_start = "2022-02-01";
    r.date_end = "2022-03-01";
    r.view_mode = DddViewMode::SingleDate;
    r.viewing_start = "2022-02-18";
    r.xtd_nm = 0.10;
    r.inside_xtd_corridor = true;
    r.route_indication_raised = true;
    s.route_checks.push_back(std::move(r));
  }
  {
    DddRouteCheck r;
    r.check_id = "DDD_RT_TSS_IN";
    r.feature_name = "TrafficSeparationSchemeLanePart";
    r.kind = DddTemporalKind::FixedDateRange;
    r.date_start = "2023-11-01";
    r.date_end = "2023-12-01";
    r.view_mode = DddViewMode::DateRange;
    r.viewing_start = "2023-11-10";
    r.viewing_end = "2023-11-20";
    r.xtd_nm = 0.20;
    r.inside_xtd_corridor = true;
    r.route_indication_raised = true;
    s.route_checks.push_back(std::move(r));
  }
  {
    DddRouteCheck r;
    r.check_id = "DDD_RT_TSS_OUT";
    r.feature_name = "TrafficSeparationSchemeLanePart";
    r.kind = DddTemporalKind::FixedDateRange;
    r.date_start = "2023-11-01";
    r.date_end = "2023-12-01";
    r.view_mode = DddViewMode::SingleDate;
    r.viewing_start = "2024-01-15";
    r.xtd_nm = 0.20;
    r.inside_xtd_corridor = true;
    r.route_indication_raised = false;
    s.route_checks.push_back(std::move(r));
  }

  return s;
}

DateDependentDisplayReport evaluate_date_dependent_display(const DddScenario& scenario) {
  DateDependentDisplayReport report;
  report.scenario_name = scenario.scenario_name.empty()
                             ? "Unnamed Date Dependent Display Scenario"
                             : scenario.scenario_name;
  report.feature_check_count = static_cast<int>(scenario.feature_checks.size());
  report.route_check_count = static_cast<int>(scenario.route_checks.size());

  if (scenario.feature_checks.empty() && scenario.route_checks.empty()) {
    add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario contains neither feature checks nor route checks");
  }

  std::unordered_set<std::string> seen_ids;
  const std::string kNrtPrefix = "Display Not Real Time";

  for (std::size_t i = 0; i < scenario.feature_checks.size(); ++i) {
    const auto& f = scenario.feature_checks[i];
    const std::string subj = f.check_id.empty() ? ("feature#" + std::to_string(i + 1)) : f.check_id;
    bool ok = true;

    if (f.check_id.empty()) {
      add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Feature check has empty check_id");
      ok = false;
    } else if (!seen_ids.insert(f.check_id).second) {
      add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + f.check_id + "'");
      ok = false;
    }
    if (f.feature_name.empty()) {
      add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Feature check has empty feature_name");
      ok = false;
    }

    Ymd curr, v_start, v_end;
    if (!parse_ymd(f.current_date, curr)) {
      add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Invalid current_date '" + f.current_date + "' (expected YYYY-MM-DD)");
      ok = false;
    } else {
      if (f.view_mode == DddViewMode::CurrentDate) {
        v_start = curr;
        v_end = curr;
      } else if (f.view_mode == DddViewMode::SingleDate) {
        if (!parse_ymd(f.viewing_start, v_start)) {
          add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                    "Invalid viewing_start '" + f.viewing_start + "'");
          ok = false;
        } else {
          v_end = v_start;
        }
      } else {
        if (!parse_ymd(f.viewing_start, v_start) || !parse_ymd(f.viewing_end, v_end)) {
          add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                    "Invalid DateRange viewing_start/viewing_end");
          ok = false;
        } else if (v_end.key() < v_start.key()) {
          add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                    "viewing_end < viewing_start");
          ok = false;
        }
      }
    }

    if (!ok) continue;

    bool expected_visible = false;
    bool periodic_wrap = false;
    std::string cfg_err;
    if (!evaluate_temporal_window(f.kind, f.date_start, f.date_end, v_start, v_end,
                                  expected_visible, periodic_wrap, cfg_err)) {
      add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", subj, cfg_err);
      continue;
    }

    bool invalid_hit = false;
    if (f.observed_visible != expected_visible) {
      add_issue(report, DddIssueSeverity::Invalid, "DateDependentVisibilityViolation", subj,
                "Feature '" + f.feature_name + "' visibility mismatch (expected=" +
                    (expected_visible ? "visible" : "hidden") + ")");
      invalid_hit = true;
    }

    const bool expected_highlight = expected_visible && f.highlight_date_dependent_on;
    if (f.observed_highlighted != expected_highlight) {
      add_issue(report, DddIssueSeverity::Invalid, "DateDependentHighlightViolation", subj,
                "Feature '" + f.feature_name + "' highlight mismatch");
      invalid_hit = true;
    }

    const bool is_non_real_time =
        (f.view_mode == DddViewMode::SingleDate && v_start.key() != curr.key()) ||
        (f.view_mode == DddViewMode::DateRange &&
         (curr.key() < v_start.key() || curr.key() > v_end.key()));

    if (is_non_real_time) {
      const bool prefix_ok =
          f.not_real_time_notice_text.size() >= kNrtPrefix.size() &&
          f.not_real_time_notice_text.compare(0, kNrtPrefix.size(), kNrtPrefix) == 0;
      if (!f.not_real_time_notice_shown || !prefix_ok) {
        add_issue(report, DddIssueSeverity::Invalid, "MissingNotRealTimeIndication", subj,
                  "Non-real-time viewing date active without permanent 'Display Not Real Time' indication");
        invalid_hit = true;
      } else if (!invalid_hit) {
        ++report.non_real_time_active_count;
        add_issue(report, DddIssueSeverity::Warning, "DisplayNotRealTimeActive", subj,
                  "Permanent 'Display Not Real Time' notice active for non-real-time view");
      }
    }

    if (!invalid_hit && periodic_wrap) {
      ++report.periodic_wrap_count;
      add_issue(report, DddIssueSeverity::Warning, "PeriodicYearWrapActive", subj,
                "Periodic date range '" + f.date_start + ".." + f.date_end +
                    "' evaluated with year wrap-around");
    }
  }

  for (std::size_t i = 0; i < scenario.route_checks.size(); ++i) {
    const auto& r = scenario.route_checks[i];
    const std::string subj = r.check_id.empty() ? ("route#" + std::to_string(i + 1)) : r.check_id;
    bool ok = true;

    if (r.check_id.empty()) {
      add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Route check has empty check_id");
      ok = false;
    } else if (!seen_ids.insert(r.check_id).second) {
      add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + r.check_id + "'");
      ok = false;
    }
    if (r.feature_name.empty()) {
      add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Route check has empty feature_name");
      ok = false;
    }
    if (!std::isfinite(r.xtd_nm) || r.xtd_nm <= 0.0) {
      add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "xtd_nm must be finite and > 0");
      ok = false;
    }

    Ymd v_start, v_end;
    if (r.view_mode == DddViewMode::DateRange) {
      if (!parse_ymd(r.viewing_start, v_start) || !parse_ymd(r.viewing_end, v_end)) {
        add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                  "Invalid route DateRange viewing_start/viewing_end");
        ok = false;
      } else if (v_end.key() < v_start.key()) {
        add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                  "Route viewing_end < viewing_start");
        ok = false;
      }
    } else {
      if (!parse_ymd(r.viewing_start, v_start)) {
        add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                  "Invalid route viewing_start '" + r.viewing_start + "'");
        ok = false;
      } else {
        v_end = v_start;
      }
    }

    if (!ok) continue;

    bool feature_active = false;
    bool periodic_wrap = false;
    std::string cfg_err;
    if (!evaluate_temporal_window(r.kind, r.date_start, r.date_end, v_start, v_end,
                                  feature_active, periodic_wrap, cfg_err)) {
      add_issue(report, DddIssueSeverity::Invalid, "InvalidScenarioConfig", subj, cfg_err);
      continue;
    }

    const bool expected_indication = feature_active && r.inside_xtd_corridor;
    if (r.route_indication_raised != expected_indication) {
      add_issue(report, DddIssueSeverity::Invalid, "DateDependentRouteCheckViolation", subj,
                "Route check indication mismatch for '" + r.feature_name + "'");
    } else if (expected_indication) {
      ++report.active_route_indication_count;
      add_issue(report, DddIssueSeverity::Warning, "RouteCheckDateDependentAlert", subj,
                "Active date-dependent '" + r.feature_name + "' inside XTD corridor raised route indication");
    }
  }

  if (report.invalid_count > 0) {
    report.verdict = DddVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = DddVerdict::Warning;
  } else {
    report.verdict = DddVerdict::Valid;
  }
  return report;
}

bool parse_date_dependent_display_ini(std::string_view text, DddScenario& out, std::string& error) {
  out = DddScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Feature, Route };
  Section sec = Section::None;

  std::istringstream iss{std::string(text)};
  std::string line;
  int line_no = 0;

  while (std::getline(iss, line)) {
    ++line_no;
    const std::string t = trim(line);
    if (t.empty() || t[0] == '#' || t[0] == ';') continue;

    if (t.front() == '[' && t.back() == ']') {
      const std::string name = to_lower_ascii(trim(std::string_view(t).substr(1, t.size() - 2)));
      if (name == "scenario") {
        sec = Section::Scenario;
      } else if (name == "feature") {
        sec = Section::Feature;
        out.feature_checks.emplace_back();
      } else if (name == "route") {
        sec = Section::Route;
        out.route_checks.emplace_back();
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown section '[" + name + "]'";
        return false;
      }
      continue;
    }

    const std::size_t eq = t.find('=');
    if (eq == std::string::npos) {
      error = "Line " + std::to_string(line_no) + ": expected key=value";
      return false;
    }
    const std::string key = to_lower_ascii(trim(std::string_view(t).substr(0, eq)));
    const std::string val = trim(std::string_view(t).substr(eq + 1));

    if (sec == Section::Scenario) {
      if (key == "name" || key == "scenario_name") {
        out.scenario_name = val;
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Feature) {
      auto& f = out.feature_checks.back();
      if (key == "check_id") {
        f.check_id = val;
      } else if (key == "feature_name") {
        f.feature_name = val;
      } else if (key == "kind") {
        if (!parse_kind_strict(val, f.kind)) {
          error = "Line " + std::to_string(line_no) + ": invalid kind '" + val + "'";
          return false;
        }
      } else if (key == "date_start") {
        f.date_start = val;
      } else if (key == "date_end") {
        f.date_end = val;
      } else if (key == "view_mode") {
        if (!parse_view_mode_strict(val, f.view_mode)) {
          error = "Line " + std::to_string(line_no) + ": invalid view_mode '" + val + "'";
          return false;
        }
      } else if (key == "current_date") {
        f.current_date = val;
      } else if (key == "viewing_start") {
        f.viewing_start = val;
      } else if (key == "viewing_end") {
        f.viewing_end = val;
      } else if (key == "observed_visible") {
        if (!parse_bool_strict(val, f.observed_visible)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for observed_visible";
          return false;
        }
      } else if (key == "highlight_date_dependent_on") {
        if (!parse_bool_strict(val, f.highlight_date_dependent_on)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for highlight_date_dependent_on";
          return false;
        }
      } else if (key == "observed_highlighted") {
        if (!parse_bool_strict(val, f.observed_highlighted)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for observed_highlighted";
          return false;
        }
      } else if (key == "not_real_time_notice_shown") {
        if (!parse_bool_strict(val, f.not_real_time_notice_shown)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for not_real_time_notice_shown";
          return false;
        }
      } else if (key == "not_real_time_notice_text") {
        f.not_real_time_notice_text = val;
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [feature] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Route) {
      auto& r = out.route_checks.back();
      if (key == "check_id") {
        r.check_id = val;
      } else if (key == "feature_name") {
        r.feature_name = val;
      } else if (key == "kind") {
        if (!parse_kind_strict(val, r.kind)) {
          error = "Line " + std::to_string(line_no) + ": invalid kind '" + val + "'";
          return false;
        }
      } else if (key == "date_start") {
        r.date_start = val;
      } else if (key == "date_end") {
        r.date_end = val;
      } else if (key == "view_mode") {
        if (!parse_view_mode_strict(val, r.view_mode)) {
          error = "Line " + std::to_string(line_no) + ": invalid view_mode '" + val + "'";
          return false;
        }
      } else if (key == "viewing_start") {
        r.viewing_start = val;
      } else if (key == "viewing_end") {
        r.viewing_end = val;
      } else if (key == "xtd_nm") {
        if (!parse_double_strict(val, r.xtd_nm)) {
          error = "Line " + std::to_string(line_no) + ": invalid float for xtd_nm";
          return false;
        }
      } else if (key == "inside_xtd_corridor") {
        if (!parse_bool_strict(val, r.inside_xtd_corridor)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for inside_xtd_corridor";
          return false;
        }
      } else if (key == "route_indication_raised") {
        if (!parse_bool_strict(val, r.route_indication_raised)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for route_indication_raised";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [route] key '" + key + "'";
        return false;
      }
    } else {
      error = "Line " + std::to_string(line_no) + ": key '" + key + "' outside any section";
      return false;
    }
  }

  return true;
}

bool load_date_dependent_display_file(const std::string& path, DddScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    error = "Failed to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_date_dependent_display_ini(oss.str(), out, error);
}

std::string format_date_dependent_display_summary(const DateDependentDisplayReport& report) {
  std::ostringstream oss;
  oss << "S-164 Date Dependent Display Report\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << ddd_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Checks: feature=" << report.feature_check_count
      << ", route=" << report.route_check_count
      << " | NonRealTime=" << report.non_real_time_active_count
      << " | PeriodicWrap=" << report.periodic_wrap_count
      << " | RouteAlerts=" << report.active_route_indication_count << "\n";
  if (!report.issues.empty()) {
    oss << "Issues:\n";
    for (const auto& issue : report.issues) {
      oss << "  [" << (issue.severity == DddIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
          << issue.code << " (" << issue.subject << "): " << issue.message << "\n";
    }
  }
  return oss.str();
}

} // namespace s100
