#include "s100/s104_dcf_validation.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>

namespace s100 {

namespace {

std::string trim_ws(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string to_lower_ascii(std::string_view sv) {
  std::string out(sv);
  for (char& ch : out) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  return out;
}

bool parse_bool_strict(std::string_view val, bool& out) {
  const std::string lo = to_lower_ascii(trim_ws(val));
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

bool parse_int_strict(std::string_view val, int& out) {
  const std::string s = trim_ws(val);
  if (s.empty()) return false;
  char* endp = nullptr;
  const long v = std::strtol(s.c_str(), &endp, 10);
  if (endp == s.c_str() || *endp != '\0') return false;
  out = static_cast<int>(v);
  return true;
}

bool parse_double_strict(std::string_view val, double& out) {
  const std::string s = trim_ws(val);
  if (s.empty()) return false;
  char* endp = nullptr;
  const double v = std::strtod(s.c_str(), &endp);
  if (endp == s.c_str() || *endp != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool is_valid_issue_date(const std::string& d) {
  if (d.size() != 8) return false;
  for (char c : d) {
    if (!std::isdigit(static_cast<unsigned char>(c))) return false;
  }
  const int month = std::stoi(d.substr(4, 2));
  const int day = std::stoi(d.substr(6, 2));
  return month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

bool is_valid_issue_time(const std::string& t) {
  if (t.size() != 7 || t[6] != 'Z') return false;
  for (int i = 0; i < 6; ++i) {
    if (!std::isdigit(static_cast<unsigned char>(t[static_cast<std::size_t>(i)]))) return false;
  }
  const int hh = std::stoi(t.substr(0, 2));
  const int mm = std::stoi(t.substr(2, 2));
  const int ss = std::stoi(t.substr(4, 2));
  return hh >= 0 && hh <= 23 && mm >= 0 && mm <= 59 && ss >= 0 && ss <= 59;
}

void push_issue(S104DcfValidationReport& rep,
                S4vIssueSeverity sev,
                const std::string& code,
                const std::string& subject,
                const std::string& msg) {
  rep.issues.push_back(S4vValidationIssue{sev, code, subject, msg});
  if (sev == S4vIssueSeverity::Invalid) {
    ++rep.invalid_count;
  } else {
    ++rep.warning_count;
  }
}

} // namespace

const char* s4v_verdict_name(S4vVerdict v) {
  switch (v) {
    case S4vVerdict::Valid: return "Valid";
    case S4vVerdict::Warning: return "Warning";
    case S4vVerdict::Invalid: return "Invalid";
  }
  return "Unknown";
}

const char* s4v_dynamicity_name(int d) {
  switch (d) {
    case 1: return "Observation";
    case 2: return "AstronomicalPrediction";
    case 3: return "AnalysisOrHybrid";
    case 4: return "HydrodynamicForecast";
    default: return "Unknown";
  }
}

const char* s4v_trend_name(int t) {
  switch (t) {
    case 0: return "NoData";
    case 1: return "Decreasing";
    case 2: return "Increasing";
    case 3: return "Steady";
    default: return "Unknown";
  }
}

S4vScenario builtin_s104_dcf_validation_scenario() {
  S4vScenario sc;
  sc.scenario_name = "IHO S-104 Ed.2.0.0 Multi-DCF, Trend & S-158:104 Reference Suite";

  // 4 Metadata checks covering DCF=2 and DCF=8 and dataDynamicity 1..4
  {
    S4vMetadataCheck m;
    m.check_id = "MD-DCF2-OBS";
    m.dataset_id = "104US00_GRID_OBS.h5";
    m.product_specification = "INT.IHO.S-104.2.0";
    m.data_coding_format = 2;
    m.vertical_datum = 12; // MLLW
    m.horizontal_crs = "EPSG:4326";
    m.issue_date = "20270101";
    m.issue_time = "000000Z";
    m.water_level_trend_threshold = 0.2;
    m.data_dynamicity = 1;
    m.trend_interval_minutes = 60;
    m.time_record_interval_seconds = 3600;
    m.min_dataset_height = -0.85;
    m.max_dataset_height = 3.40;
    m.timestamps_monotonic = true;
    sc.metadata_checks.push_back(m);
  }
  {
    S4vMetadataCheck m;
    m.check_id = "MD-DCF2-PRED";
    m.dataset_id = "104US00_GRID_PRED.h5";
    m.product_specification = "INT.IHO.S-104.2.0";
    m.data_coding_format = 2;
    m.vertical_datum = 23; // LAT
    m.horizontal_crs = "EPSG:4326";
    m.issue_date = "20270101";
    m.issue_time = "010000Z";
    m.water_level_trend_threshold = 0.2;
    m.data_dynamicity = 2;
    m.trend_interval_minutes = 60;
    m.time_record_interval_seconds = 3600;
    m.min_dataset_height = -0.50;
    m.max_dataset_height = 4.10;
    m.timestamps_monotonic = true;
    sc.metadata_checks.push_back(m);
  }
  {
    S4vMetadataCheck m;
    m.check_id = "MD-DCF8-HYB";
    m.dataset_id = "104SG00_STN_HYB.h5";
    m.product_specification = "INT.IHO.S-104.2.0";
    m.data_coding_format = 8;
    m.vertical_datum = 23;
    m.horizontal_crs = "EPSG:4326";
    m.issue_date = "20270101";
    m.issue_time = "020000Z";
    m.water_level_trend_threshold = 0.15;
    m.data_dynamicity = 3;
    m.trend_interval_minutes = 60;
    m.time_record_interval_seconds = 600;
    m.min_dataset_height = 0.10;
    m.max_dataset_height = 3.25;
    m.timestamps_monotonic = true;
    sc.metadata_checks.push_back(m);
  }
  {
    S4vMetadataCheck m;
    m.check_id = "MD-DCF8-FCST";
    m.dataset_id = "104SG00_STN_FCST.h5";
    m.product_specification = "INT.IHO.S-104.2.0";
    m.data_coding_format = 8;
    m.vertical_datum = 12;
    m.horizontal_crs = "EPSG:4326";
    m.issue_date = "20270101";
    m.issue_time = "030000Z";
    m.water_level_trend_threshold = 0.2;
    m.data_dynamicity = 4;
    m.trend_interval_minutes = 60;
    m.time_record_interval_seconds = 1800;
    m.min_dataset_height = -0.30;
    m.max_dataset_height = 2.90;
    m.timestamps_monotonic = true;
    sc.metadata_checks.push_back(m);
  }

  // 3 DCF Structure checks: DCF=2 valid, DCF=8 valid, DCF=3 degraded fallback warning
  {
    S4vDcfStructureCheck d;
    d.check_id = "DCF-GRID2";
    d.dataset_id = "104US00_GRID_OBS.h5";
    d.data_coding_format = 2;
    d.num_points_longitudinal = 120;
    d.num_points_latitudinal = 80;
    d.grid_spacing_lon = 0.01;
    d.grid_spacing_lat = 0.01;
    d.start_sequence = "0,0";
    d.bbox_valid = true;
    sc.dcf_checks.push_back(d);
  }
  {
    S4vDcfStructureCheck d;
    d.check_id = "DCF-STN8";
    d.dataset_id = "104SG00_STN_HYB.h5";
    d.data_coding_format = 8;
    d.station_identification = "SGP-TANJONG-PAGAR-01";
    d.station_name = "Tanjong Pagar Tide Gauge";
    d.positioning_present = true;
    d.station_time_series_count = 144;
    sc.dcf_checks.push_back(d);
  }
  {
    S4vDcfStructureCheck d;
    d.check_id = "DCF-NONSTD3";
    d.dataset_id = "104XX00_UNSTRUCT_DCF3.h5";
    d.data_coding_format = 3;
    d.degraded_fallback_reported = true;
    sc.dcf_checks.push_back(d);
  }

  // 5 Value & Trend checks: 3 clean (Inc/Dec/Steady), 1 uncertainty unknown fill (-1.0), 1 trend mismatch
  {
    S4vValueTrendCheck v;
    v.check_id = "VT-INC";
    v.dataset_id = "104US00_GRID_OBS.h5";
    v.prev_height_m = 1.10;
    v.curr_height_m = 1.65;
    v.min_dataset_height = -0.85;
    v.max_dataset_height = 3.40;
    v.interval_minutes = 60;
    v.trend_threshold_mph = 0.2;
    v.observed_trend_code = 2; // Increasing (+0.55 m/h > 0.2)
    v.has_uncertainty_band = true;
    v.uncertainty_m = 0.05;
    sc.value_trend_checks.push_back(v);
  }
  {
    S4vValueTrendCheck v;
    v.check_id = "VT-DEC";
    v.dataset_id = "104US00_GRID_PRED.h5";
    v.prev_height_m = 2.40;
    v.curr_height_m = 1.85;
    v.min_dataset_height = -0.50;
    v.max_dataset_height = 4.10;
    v.interval_minutes = 60;
    v.trend_threshold_mph = 0.2;
    v.observed_trend_code = 1; // Decreasing (-0.55 m/h < -0.2)
    v.has_uncertainty_band = true;
    v.uncertainty_m = 0.08;
    sc.value_trend_checks.push_back(v);
  }
  {
    S4vValueTrendCheck v;
    v.check_id = "VT-STD";
    v.dataset_id = "104SG00_STN_HYB.h5";
    v.prev_height_m = 1.50;
    v.curr_height_m = 1.55;
    v.min_dataset_height = 0.10;
    v.max_dataset_height = 3.25;
    v.interval_minutes = 60;
    v.trend_threshold_mph = 0.15;
    v.observed_trend_code = 3; // Steady (+0.05 m/h within +-0.15)
    v.has_uncertainty_band = true;
    v.uncertainty_m = 0.04;
    sc.value_trend_checks.push_back(v);
  }
  {
    S4vValueTrendCheck v;
    v.check_id = "VT-UNC-FILL";
    v.dataset_id = "104SG00_STN_FCST.h5";
    v.prev_height_m = 1.20;
    v.curr_height_m = 1.25;
    v.min_dataset_height = -0.30;
    v.max_dataset_height = 2.90;
    v.interval_minutes = 60;
    v.trend_threshold_mph = 0.2;
    v.observed_trend_code = 3; // Steady
    v.has_uncertainty_band = true;
    v.uncertainty_m = -1.0; // Unknown fill -> UncertaintyMissingOrUnknownFill warning
    sc.value_trend_checks.push_back(v);
  }
  {
    S4vValueTrendCheck v;
    v.check_id = "VT-TREND-MIS";
    v.dataset_id = "104US00_GRID_OBS.h5";
    v.prev_height_m = 1.00;
    v.curr_height_m = 1.50;
    v.min_dataset_height = -0.85;
    v.max_dataset_height = 3.40;
    v.interval_minutes = 60;
    v.trend_threshold_mph = 0.2;
    v.observed_trend_code = 3; // Observed Steady but dh/dt = +0.50 > +0.20 -> TrendHeightRateMismatch warning
    v.has_uncertainty_band = true;
    v.uncertainty_m = 0.06;
    sc.value_trend_checks.push_back(v);
  }

  return sc;
}

S104DcfValidationReport evaluate_s104_dcf_validation(const S4vScenario& scenario) {
  S104DcfValidationReport rep;
  rep.scenario_name = scenario.scenario_name;
  rep.metadata_check_count = static_cast<int>(scenario.metadata_checks.size());
  rep.dcf_check_count = static_cast<int>(scenario.dcf_checks.size());
  rep.value_trend_check_count = static_cast<int>(scenario.value_trend_checks.size());

  if (scenario.metadata_checks.empty() &&
      scenario.dcf_checks.empty() &&
      scenario.value_trend_checks.empty()) {
    push_issue(rep, S4vIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
               "Scenario contains no metadata, DCF, or value/trend checks");
    rep.verdict = S4vVerdict::Invalid;
    return rep;
  }

  std::set<std::string> seen_ids;
  auto validate_ids = [&](const std::string& cid, const std::string& did, const char* kind) {
    const std::string subj = cid.empty() ? std::string(kind) : cid;
    if (cid.empty()) {
      push_issue(rep, S4vIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                 std::string(kind) + " check_id must not be empty");
    } else if (!seen_ids.insert(cid).second) {
      push_issue(rep, S4vIssueSeverity::Invalid, "InvalidScenarioConfig", cid,
                 "Duplicate check_id: " + cid);
    }
    if (did.empty()) {
      push_issue(rep, S4vIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                 std::string(kind) + " dataset_id must not be empty");
    }
  };

  for (const auto& m : scenario.metadata_checks) {
    validate_ids(m.check_id, m.dataset_id, "metadata");
    const std::string subj = m.check_id.empty() ? m.dataset_id : m.check_id;
    bool ok = true;
    std::string reason;
    if (m.product_specification != "INT.IHO.S-104.2.0") {
      ok = false;
      reason = "productSpecification must be INT.IHO.S-104.2.0";
    } else if (m.vertical_datum <= 0 || m.horizontal_crs.empty()) {
      ok = false;
      reason = "verticalDatum must be > 0 and horizontalCRS must be non-empty";
    } else if (!is_valid_issue_date(m.issue_date) || !is_valid_issue_time(m.issue_time)) {
      ok = false;
      reason = "issueDate must be YYYYMMDD and issueTime must be HHMMSSZ";
    } else if (!std::isfinite(m.water_level_trend_threshold) || m.water_level_trend_threshold <= 0.0 ||
               m.data_dynamicity < 1 || m.data_dynamicity > 4 ||
               m.trend_interval_minutes <= 0 || m.time_record_interval_seconds <= 0) {
      ok = false;
      reason = "Invalid waterLevelTrendThreshold, dataDynamicity (1..4), trendInterval, or timeRecordInterval";
    } else if (!std::isfinite(m.min_dataset_height) || !std::isfinite(m.max_dataset_height) ||
               m.min_dataset_height > m.max_dataset_height || !m.timestamps_monotonic) {
      ok = false;
      reason = "minDatasetHeight > maxDatasetHeight or timestamps not monotonic";
    }
    if (!ok) {
      push_issue(rep, S4vIssueSeverity::Invalid, "MetadataContractViolation", subj, reason);
    }
  }

  for (const auto& d : scenario.dcf_checks) {
    validate_ids(d.check_id, d.dataset_id, "dcf");
    const std::string subj = d.check_id.empty() ? d.dataset_id : d.check_id;
    if (d.data_coding_format == 2) {
      if (d.num_points_longitudinal <= 0 || d.num_points_latitudinal <= 0 ||
          !std::isfinite(d.grid_spacing_lon) || d.grid_spacing_lon <= 0.0 ||
          !std::isfinite(d.grid_spacing_lat) || d.grid_spacing_lat <= 0.0 ||
          d.start_sequence.empty() || !d.bbox_valid) {
        push_issue(rep, S4vIssueSeverity::Invalid, "DcfStructureViolation", subj,
                   "DCF=2 Regular Grid requires positive counts/spacings, non-empty startSequence, and valid bbox");
      }
    } else if (d.data_coding_format == 8) {
      if (d.station_identification.empty() || d.station_name.empty() ||
          !d.positioning_present || d.station_time_series_count <= 0) {
        push_issue(rep, S4vIssueSeverity::Invalid, "DcfStructureViolation", subj,
                   "DCF=8 Fixed Stations requires stationIdentification, stationName, positioning, and time series > 0");
      }
    } else {
      if (!d.degraded_fallback_reported) {
        push_issue(rep, S4vIssueSeverity::Invalid, "DcfStructureViolation", subj,
                   "Non-standard S-104 DCF=" + std::to_string(d.data_coding_format) + " rejected without degraded fallback");
      } else {
        ++rep.non_standard_dcf_fallback_count;
        push_issue(rep, S4vIssueSeverity::Warning, "NonStandardDcfDegradedFallback", subj,
                   "Non-standard S-104 DCF=" + std::to_string(d.data_coding_format) + " rejected with degraded fallback warning");
      }
    }
  }

  for (const auto& v : scenario.value_trend_checks) {
    validate_ids(v.check_id, v.dataset_id, "value_trend");
    const std::string subj = v.check_id.empty() ? v.dataset_id : v.check_id;

    bool domain_ok = true;
    if (v.interval_minutes <= 0 || !std::isfinite(v.trend_threshold_mph) || v.trend_threshold_mph <= 0.0) {
      domain_ok = false;
      push_issue(rep, S4vIssueSeverity::Invalid, "HeightOrTrendDomainViolation", subj,
                 "interval_minutes and trend_threshold_mph must be positive");
    } else if (!std::isfinite(v.curr_height_m) || !std::isfinite(v.prev_height_m) ||
               !std::isfinite(v.min_dataset_height) || !std::isfinite(v.max_dataset_height) ||
               v.curr_height_m < v.min_dataset_height - 1e-6 ||
               v.curr_height_m > v.max_dataset_height + 1e-6 ||
               v.curr_height_m < -100.0 || v.curr_height_m > 100.0) {
      domain_ok = false;
      push_issue(rep, S4vIssueSeverity::Invalid, "HeightOrTrendDomainViolation", subj,
                 "waterLevelHeight outside dataset [min, max] or physical [-100, +100] m range");
    } else if (v.observed_trend_code < 0 || v.observed_trend_code > 3) {
      domain_ok = false;
      push_issue(rep, S4vIssueSeverity::Invalid, "HeightOrTrendDomainViolation", subj,
                 "waterLevelTrend code must be in 0..3");
    }

    if (v.has_uncertainty_band) {
      if (!std::isfinite(v.uncertainty_m) ||
          (v.uncertainty_m < 0.0 && std::fabs(v.uncertainty_m - (-1.0)) > 1e-6)) {
        push_issue(rep, S4vIssueSeverity::Invalid, "UncertaintyDomainViolation", subj,
                   "Band 3 uncertainty must be >= 0.0 or exact fill -1.0");
      } else if (std::fabs(v.uncertainty_m - (-1.0)) <= 1e-6) {
        ++rep.uncertainty_unknown_count;
        push_issue(rep, S4vIssueSeverity::Warning, "UncertaintyMissingOrUnknownFill", subj,
                   "Band 3 uncertainty uses unknown fill value -1.0");
      }
    } else {
      ++rep.uncertainty_unknown_count;
      push_issue(rep, S4vIssueSeverity::Warning, "UncertaintyMissingOrUnknownFill", subj,
                 "Optional Band 3 uncertainty is absent");
    }

    if (domain_ok && v.observed_trend_code != 0) {
      const double hours = static_cast<double>(v.interval_minutes) / 60.0;
      const double dh_dt = (v.curr_height_m - v.prev_height_m) / hours;
      int expected_trend = 3; // Steady
      if (dh_dt > v.trend_threshold_mph) {
        expected_trend = 2; // Increasing
      } else if (dh_dt < -v.trend_threshold_mph) {
        expected_trend = 1; // Decreasing
      }
      if (v.observed_trend_code != expected_trend) {
        ++rep.trend_mismatch_warning_count;
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2)
            << "dh/dt=" << dh_dt << " m/h implies " << s4v_trend_name(expected_trend)
            << " but observed=" << s4v_trend_name(v.observed_trend_code);
        push_issue(rep, S4vIssueSeverity::Warning, "TrendHeightRateMismatch", subj, oss.str());
      }
    }
  }

  if (rep.invalid_count > 0) {
    rep.verdict = S4vVerdict::Invalid;
  } else if (rep.warning_count > 0) {
    rep.verdict = S4vVerdict::Warning;
  } else {
    rep.verdict = S4vVerdict::Valid;
  }
  return rep;
}

bool parse_s104_dcf_validation_ini(std::string_view text, S4vScenario& out, std::string& error) {
  out = S4vScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Sec { None, Scenario, Metadata, Dcf, ValueTrend };
  Sec sec = Sec::None;
  std::istringstream iss{std::string(text)};
  std::string line;
  int line_no = 0;

  while (std::getline(iss, line)) {
    ++line_no;
    const std::string t = trim_ws(line);
    if (t.empty() || t[0] == '#' || t[0] == ';') continue;

    if (t.front() == '[' && t.back() == ']') {
      const std::string name = to_lower_ascii(trim_ws(std::string_view(t).substr(1, t.size() - 2)));
      if (name == "scenario") {
        sec = Sec::Scenario;
      } else if (name == "metadata") {
        sec = Sec::Metadata;
        out.metadata_checks.emplace_back();
      } else if (name == "dcf") {
        sec = Sec::Dcf;
        out.dcf_checks.emplace_back();
      } else if (name == "value_trend") {
        sec = Sec::ValueTrend;
        out.value_trend_checks.emplace_back();
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown section [" + name + "]";
        return false;
      }
      continue;
    }

    const auto eq = t.find('=');
    if (eq == std::string::npos) {
      error = "Line " + std::to_string(line_no) + ": expected key = value";
      return false;
    }
    const std::string key = to_lower_ascii(trim_ws(std::string_view(t).substr(0, eq)));
    const std::string val = trim_ws(std::string_view(t).substr(eq + 1));

    if (sec == Sec::Scenario) {
      if (key == "name" || key == "scenario_name") {
        out.scenario_name = val;
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'";
        return false;
      }
    } else if (sec == Sec::Metadata) {
      auto& m = out.metadata_checks.back();
      if (key == "check_id") m.check_id = val;
      else if (key == "dataset_id") m.dataset_id = val;
      else if (key == "product_specification") m.product_specification = val;
      else if (key == "data_coding_format") {
        if (!parse_int_strict(val, m.data_coding_format)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "vertical_datum") {
        if (!parse_int_strict(val, m.vertical_datum)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "horizontal_crs") m.horizontal_crs = val;
      else if (key == "issue_date") m.issue_date = val;
      else if (key == "issue_time") m.issue_time = val;
      else if (key == "water_level_trend_threshold") {
        if (!parse_double_strict(val, m.water_level_trend_threshold)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "data_dynamicity") {
        if (!parse_int_strict(val, m.data_dynamicity)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "trend_interval_minutes") {
        if (!parse_int_strict(val, m.trend_interval_minutes)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "time_record_interval_seconds") {
        if (!parse_int_strict(val, m.time_record_interval_seconds)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "min_dataset_height") {
        if (!parse_double_strict(val, m.min_dataset_height)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "max_dataset_height") {
        if (!parse_double_strict(val, m.max_dataset_height)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "timestamps_monotonic") {
        if (!parse_bool_strict(val, m.timestamps_monotonic)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [metadata] key '" + key + "'";
        return false;
      }
    } else if (sec == Sec::Dcf) {
      auto& d = out.dcf_checks.back();
      if (key == "check_id") d.check_id = val;
      else if (key == "dataset_id") d.dataset_id = val;
      else if (key == "data_coding_format") {
        if (!parse_int_strict(val, d.data_coding_format)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "degraded_fallback_reported") {
        if (!parse_bool_strict(val, d.degraded_fallback_reported)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else if (key == "num_points_longitudinal") {
        if (!parse_int_strict(val, d.num_points_longitudinal)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "num_points_latitudinal") {
        if (!parse_int_strict(val, d.num_points_latitudinal)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "grid_spacing_lon") {
        if (!parse_double_strict(val, d.grid_spacing_lon)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "grid_spacing_lat") {
        if (!parse_double_strict(val, d.grid_spacing_lat)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "start_sequence") d.start_sequence = val;
      else if (key == "bbox_valid") {
        if (!parse_bool_strict(val, d.bbox_valid)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else if (key == "station_identification") d.station_identification = val;
      else if (key == "station_name") d.station_name = val;
      else if (key == "positioning_present") {
        if (!parse_bool_strict(val, d.positioning_present)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else if (key == "station_time_series_count") {
        if (!parse_int_strict(val, d.station_time_series_count)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [dcf] key '" + key + "'";
        return false;
      }
    } else if (sec == Sec::ValueTrend) {
      auto& v = out.value_trend_checks.back();
      if (key == "check_id") v.check_id = val;
      else if (key == "dataset_id") v.dataset_id = val;
      else if (key == "prev_height_m") {
        if (!parse_double_strict(val, v.prev_height_m)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "curr_height_m") {
        if (!parse_double_strict(val, v.curr_height_m)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "min_dataset_height") {
        if (!parse_double_strict(val, v.min_dataset_height)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "max_dataset_height") {
        if (!parse_double_strict(val, v.max_dataset_height)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "interval_minutes") {
        if (!parse_int_strict(val, v.interval_minutes)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "trend_threshold_mph") {
        if (!parse_double_strict(val, v.trend_threshold_mph)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "observed_trend_code") {
        if (!parse_int_strict(val, v.observed_trend_code)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "has_uncertainty_band") {
        if (!parse_bool_strict(val, v.has_uncertainty_band)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else if (key == "uncertainty_m") {
        if (!parse_double_strict(val, v.uncertainty_m)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [value_trend] key '" + key + "'";
        return false;
      }
    } else {
      error = "Line " + std::to_string(line_no) + ": key outside section";
      return false;
    }
  }
  return true;
}

bool load_s104_dcf_validation_file(const std::string& path, S4vScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Failed to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_s104_dcf_validation_ini(oss.str(), out, error);
}

std::string format_s104_dcf_validation_summary(const S104DcfValidationReport& report) {
  std::ostringstream oss;
  oss << "S-104 Ed.2 DCF & Trend Validation (S-158:104)\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << s4v_verdict_name(report.verdict)
      << " (Invalid: " << report.invalid_count
      << ", Warning: " << report.warning_count << ")\n";
  oss << "Checks: metadata=" << report.metadata_check_count
      << " dcf=" << report.dcf_check_count
      << " value_trend=" << report.value_trend_check_count << "\n";
  oss << "Warnings Breakdown: non_std_dcf=" << report.non_standard_dcf_fallback_count
      << " unc_unknown=" << report.uncertainty_unknown_count
      << " trend_mismatch=" << report.trend_mismatch_warning_count << "\n";
  for (const auto& iss : report.issues) {
    oss << "  [" << (iss.severity == S4vIssueSeverity::Invalid ? "INVALID" : "WARNING")
        << "] " << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
  }
  return oss.str();
}

} // namespace s100
