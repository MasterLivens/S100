#include "s100/s111_dcf_validation.hpp"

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

bool is_fill_minus_one(double x) {
  return std::fabs(x - (-1.0)) <= 1e-6;
}

bool is_valid_global_unc(double x) {
  return std::isfinite(x) && (x >= 0.0 || is_fill_minus_one(x));
}

void push_issue(S111DcfValidationReport& rep,
                S1vIssueSeverity sev,
                const std::string& code,
                const std::string& subject,
                const std::string& msg) {
  rep.issues.push_back(S1vValidationIssue{sev, code, subject, msg});
  if (sev == S1vIssueSeverity::Invalid) {
    ++rep.invalid_count;
  } else {
    ++rep.warning_count;
  }
}

} // namespace

const char* s1v_verdict_name(S1vVerdict v) {
  switch (v) {
    case S1vVerdict::Valid: return "Valid";
    case S1vVerdict::Warning: return "Warning";
    case S1vVerdict::Invalid: return "Invalid";
  }
  return "Unknown";
}

const char* s1v_expected_scarow_symbol(double speed_kn) {
  if (speed_kn < 0.5) return "SCAROW01";
  if (speed_kn < 1.0) return "SCAROW02";
  if (speed_kn < 2.0) return "SCAROW03";
  if (speed_kn < 3.0) return "SCAROW04";
  if (speed_kn < 5.0) return "SCAROW05";
  if (speed_kn < 7.0) return "SCAROW06";
  if (speed_kn < 10.0) return "SCAROW07";
  if (speed_kn < 13.0) return "SCAROW08";
  return "SCAROW09";
}

S1vScenario builtin_s111_dcf_validation_scenario() {
  S1vScenario sc;
  sc.scenario_name = "IHO S-111 Ed.2.0.0 Multi-DCF, Uncertainty & Vector Thinning Reference Suite";

  // 2 Metadata checks: depthTypeIndex=1 (heightOrDepth + verticalDatum) & depthTypeIndex=2 (layerAverage)
  {
    S1vMetadataCheck m;
    m.check_id = "MD-DEPTH1";
    m.dataset_id = "111SG00_GRID_D1.h5";
    m.product_specification = "INT.IHO.S-111.2.0";
    m.data_coding_format = 2;
    m.issue_date = "20270101";
    m.issue_time = "000000Z";
    m.horizontal_crs = "EPSG:4326";
    m.depth_type_index = 1;
    m.vertical_datum = 23; // LAT
    m.surface_current_depth_m = 5.0;
    m.data_dynamicity = 1;
    m.min_dataset_speed_kn = 0.0;
    m.max_dataset_speed_kn = 9.5;
    m.time_record_interval_seconds = 3600;
    m.timestamps_monotonic = true;
    m.horiz_pos_uncertainty_m = 10.0;
    m.vert_uncertainty_m = 0.2;
    m.time_uncertainty_s = 60.0;
    sc.metadata_checks.push_back(m);
  }
  {
    S1vMetadataCheck m;
    m.check_id = "MD-LAYER2";
    m.dataset_id = "111US00_STN_D2.h5";
    m.product_specification = "INT.IHO.S-111.2.0";
    m.data_coding_format = 8;
    m.issue_date = "20270101";
    m.issue_time = "060000Z";
    m.horizontal_crs = "EPSG:4326";
    m.depth_type_index = 2;
    m.vertical_datum = 0; // not required when depthTypeIndex == 2
    m.surface_current_depth_m = 10.0;
    m.data_dynamicity = 5;
    m.min_dataset_speed_kn = 0.0;
    m.max_dataset_speed_kn = 6.0;
    m.time_record_interval_seconds = 1800;
    m.timestamps_monotonic = true;
    m.horiz_pos_uncertainty_m = -1.0;
    m.vert_uncertainty_m = -1.0;
    m.time_uncertainty_s = -1.0;
    sc.metadata_checks.push_back(m);
  }

  // 7 DCF checks: DCF=1, DCF=2 (multi-instance .01/.02), DCF=3, DCF=4, DCF=8, plus non-standard DCF=6 fallback
  {
    S1vDcfStructureCheck d;
    d.check_id = "DCF-STN1";
    d.dataset_id = "111SG00_DCF1.h5";
    d.data_coding_format = 1;
    d.instance_index = 1;
    d.node_or_station_count = 18;
    sc.dcf_checks.push_back(d);
  }
  {
    S1vDcfStructureCheck d;
    d.check_id = "DCF-GRID2-01";
    d.dataset_id = "111SG00_GRID_D1.h5";
    d.data_coding_format = 2;
    d.instance_index = 1;
    d.num_points_lon = 100;
    d.num_points_lat = 80;
    d.grid_spacing_lon = 0.01;
    d.grid_spacing_lat = 0.01;
    sc.dcf_checks.push_back(d);
  }
  {
    S1vDcfStructureCheck d;
    d.check_id = "DCF-GRID2-02";
    d.dataset_id = "111SG00_GRID_D1.h5";
    d.data_coding_format = 2;
    d.instance_index = 2;
    d.num_points_lon = 100;
    d.num_points_lat = 80;
    d.grid_spacing_lon = 0.01;
    d.grid_spacing_lat = 0.01;
    sc.dcf_checks.push_back(d);
  }
  {
    S1vDcfStructureCheck d;
    d.check_id = "DCF-UNGEO3";
    d.dataset_id = "111SG00_DCF3.h5";
    d.data_coding_format = 3;
    d.instance_index = 1;
    d.node_or_station_count = 240;
    d.common_point_rule = 3;
    d.interpolation_type = 10;
    d.has_1d_compound_values = true;
    sc.dcf_checks.push_back(d);
  }
  {
    S1vDcfStructureCheck d;
    d.check_id = "DCF-MOV4";
    d.dataset_id = "111SG00_DCF4.h5";
    d.data_coding_format = 4;
    d.instance_index = 1;
    d.node_or_station_count = 64;
    sc.dcf_checks.push_back(d);
  }
  {
    S1vDcfStructureCheck d;
    d.check_id = "DCF-TS8";
    d.dataset_id = "111US00_STN_D2.h5";
    d.data_coding_format = 8;
    d.instance_index = 1;
    d.node_or_station_count = 96;
    sc.dcf_checks.push_back(d);
  }
  {
    S1vDcfStructureCheck d;
    d.check_id = "DCF-NONSTD6";
    d.dataset_id = "111XX00_DCF6.h5";
    d.data_coding_format = 6;
    d.degraded_fallback_reported = true;
    d.instance_index = 1;
    sc.dcf_checks.push_back(d);
  }

  // 4 Vector & Thinning checks: 2 clean SCAROW, 1 uncertainty fill (-1.0), 1 dense overlap without thinning
  {
    S1vVectorGovernanceCheck v;
    v.check_id = "VEC-LOW";
    v.dataset_id = "111SG00_GRID_D1.h5";
    v.speed_kn = 0.35;
    v.min_speed_kn = 0.0;
    v.max_speed_kn = 9.5;
    v.direction_deg = 45.0;
    v.has_speed_uncertainty = true;
    v.speed_uncertainty_kn = 0.05;
    v.has_direction_uncertainty = true;
    v.direction_uncertainty_deg = 4.0;
    v.observed_symbol_code = "SCAROW01";
    v.screen_spacing_mm = 12.0;
    v.min_required_spacing_mm = 8.0;
    v.thinning_applied = true;
    sc.vector_checks.push_back(v);
  }
  {
    S1vVectorGovernanceCheck v;
    v.check_id = "VEC-MID";
    v.dataset_id = "111SG00_GRID_D1.h5";
    v.speed_kn = 2.40;
    v.min_speed_kn = 0.0;
    v.max_speed_kn = 9.5;
    v.direction_deg = 192.5;
    v.has_speed_uncertainty = true;
    v.speed_uncertainty_kn = 0.12;
    v.has_direction_uncertainty = true;
    v.direction_uncertainty_deg = 6.0;
    v.observed_symbol_code = "SCAROW04";
    v.screen_spacing_mm = 10.5;
    v.min_required_spacing_mm = 8.0;
    v.thinning_applied = true;
    sc.vector_checks.push_back(v);
  }
  {
    S1vVectorGovernanceCheck v;
    v.check_id = "VEC-UNC-FILL";
    v.dataset_id = "111US00_STN_D2.h5";
    v.speed_kn = 5.50;
    v.min_speed_kn = 0.0;
    v.max_speed_kn = 6.0;
    v.direction_deg = 270.0;
    v.has_speed_uncertainty = true;
    v.speed_uncertainty_kn = -1.0; // Unknown fill -> UncertaintyMissingOrUnknownFill warning
    v.has_direction_uncertainty = true;
    v.direction_uncertainty_deg = 8.0;
    v.observed_symbol_code = "SCAROW06";
    v.screen_spacing_mm = 11.0;
    v.min_required_spacing_mm = 8.0;
    v.thinning_applied = true;
    sc.vector_checks.push_back(v);
  }
  {
    S1vVectorGovernanceCheck v;
    v.check_id = "VEC-DENSE";
    v.dataset_id = "111SG00_GRID_D1.h5";
    v.speed_kn = 8.20;
    v.min_speed_kn = 0.0;
    v.max_speed_kn = 9.5;
    v.direction_deg = 315.0;
    v.has_speed_uncertainty = true;
    v.speed_uncertainty_kn = 0.25;
    v.has_direction_uncertainty = true;
    v.direction_uncertainty_deg = 5.0;
    v.observed_symbol_code = "SCAROW07";
    v.screen_spacing_mm = 4.5;
    v.min_required_spacing_mm = 8.0;
    v.thinning_applied = false; // Dense overlap without thinning -> Warning
    sc.vector_checks.push_back(v);
  }

  return sc;
}

S111DcfValidationReport evaluate_s111_dcf_validation(const S1vScenario& scenario) {
  S111DcfValidationReport rep;
  rep.scenario_name = scenario.scenario_name;
  rep.metadata_check_count = static_cast<int>(scenario.metadata_checks.size());
  rep.dcf_check_count = static_cast<int>(scenario.dcf_checks.size());
  rep.vector_check_count = static_cast<int>(scenario.vector_checks.size());

  if (scenario.metadata_checks.empty() &&
      scenario.dcf_checks.empty() &&
      scenario.vector_checks.empty()) {
    push_issue(rep, S1vIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
               "Scenario contains no metadata, DCF, or vector governance checks");
    rep.verdict = S1vVerdict::Invalid;
    return rep;
  }

  std::set<std::string> seen_ids;
  auto validate_ids = [&](const std::string& cid, const std::string& did, const char* kind) {
    const std::string subj = cid.empty() ? std::string(kind) : cid;
    if (cid.empty()) {
      push_issue(rep, S1vIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                 std::string(kind) + " check_id must not be empty");
    } else if (!seen_ids.insert(cid).second) {
      push_issue(rep, S1vIssueSeverity::Invalid, "InvalidScenarioConfig", cid,
                 "Duplicate check_id: " + cid);
    }
    if (did.empty()) {
      push_issue(rep, S1vIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                 std::string(kind) + " dataset_id must not be empty");
    }
  };

  for (const auto& m : scenario.metadata_checks) {
    validate_ids(m.check_id, m.dataset_id, "metadata");
    const std::string subj = m.check_id.empty() ? m.dataset_id : m.check_id;
    bool ok = true;
    std::string reason;
    if (m.product_specification != "INT.IHO.S-111.2.0") {
      ok = false;
      reason = "productSpecification must be INT.IHO.S-111.2.0";
    } else if (!is_valid_issue_date(m.issue_date) || !is_valid_issue_time(m.issue_time) ||
               m.horizontal_crs.empty()) {
      ok = false;
      reason = "issueDate (YYYYMMDD), issueTime (HHMMSSZ), and horizontalCRS are required";
    } else if ((m.depth_type_index != 1 && m.depth_type_index != 2) ||
               (m.depth_type_index == 1 && m.vertical_datum <= 0)) {
      ok = false;
      reason = "depthTypeIndex must be 1 or 2, and verticalDatum > 0 is required when depthTypeIndex == 1";
    } else if (m.data_dynamicity < 1 || m.data_dynamicity > 10 ||
               !std::isfinite(m.min_dataset_speed_kn) || !std::isfinite(m.max_dataset_speed_kn) ||
               m.min_dataset_speed_kn < 0.0 || m.min_dataset_speed_kn > m.max_dataset_speed_kn ||
               m.time_record_interval_seconds <= 0 || !m.timestamps_monotonic) {
      ok = false;
      reason = "Invalid dataDynamicity (1..10), speed envelope, timeRecordInterval, or timestamp monotonicity";
    } else if (!is_valid_global_unc(m.horiz_pos_uncertainty_m) ||
               !is_valid_global_unc(m.vert_uncertainty_m) ||
               !is_valid_global_unc(m.time_uncertainty_s)) {
      ok = false;
      reason = "Global uncertainties must be >= 0.0 or exact fill -1.0";
    }
    if (!ok) {
      push_issue(rep, S1vIssueSeverity::Invalid, "MetadataContractViolation", subj, reason);
    }
  }

  for (const auto& d : scenario.dcf_checks) {
    validate_ids(d.check_id, d.dataset_id, "dcf");
    const std::string subj = d.check_id.empty() ? d.dataset_id : d.check_id;
    if (d.instance_index < 1) {
      push_issue(rep, S1vIssueSeverity::Invalid, "DcfStructureViolation", subj,
                 "SurfaceCurrent instance_index must be >= 1");
      continue;
    }
    if (d.data_coding_format == 2) {
      if (d.num_points_lon <= 0 || d.num_points_lat <= 0 ||
          !std::isfinite(d.grid_spacing_lon) || d.grid_spacing_lon <= 0.0 ||
          !std::isfinite(d.grid_spacing_lat) || d.grid_spacing_lat <= 0.0) {
        push_issue(rep, S1vIssueSeverity::Invalid, "DcfStructureViolation", subj,
                   "DCF=2 Regular Grid requires positive lon/lat counts and spacings");
      }
    } else if (d.data_coding_format == 3) {
      if (d.node_or_station_count <= 0 || d.common_point_rule != 3 ||
          d.interpolation_type != 10 || !d.has_1d_compound_values) {
        push_issue(rep, S1vIssueSeverity::Invalid, "DcfStructureViolation", subj,
                   "DCF=3 requires node count > 0, commonPointRule=3, interpolationType=10, and 1D compound values");
      }
    } else if (d.data_coding_format == 1 || d.data_coding_format == 4 || d.data_coding_format == 8) {
      if (d.node_or_station_count <= 0) {
        push_issue(rep, S1vIssueSeverity::Invalid, "DcfStructureViolation", subj,
                   "DCF=" + std::to_string(d.data_coding_format) + " requires node_or_station_count > 0");
      }
    } else {
      if (!d.degraded_fallback_reported) {
        push_issue(rep, S1vIssueSeverity::Invalid, "DcfStructureViolation", subj,
                   "Non-standard S-111 DCF=" + std::to_string(d.data_coding_format) + " rejected without degraded fallback");
      } else {
        ++rep.non_standard_dcf_fallback_count;
        push_issue(rep, S1vIssueSeverity::Warning, "NonStandardDcfDegradedFallback", subj,
                   "Non-standard S-111 DCF=" + std::to_string(d.data_coding_format) + " rejected with degraded fallback warning");
      }
    }
  }

  for (const auto& v : scenario.vector_checks) {
    validate_ids(v.check_id, v.dataset_id, "vector");
    const std::string subj = v.check_id.empty() ? v.dataset_id : v.check_id;

    if (!std::isfinite(v.speed_kn) || !std::isfinite(v.min_speed_kn) || !std::isfinite(v.max_speed_kn) ||
        v.speed_kn < 0.0 || v.speed_kn < v.min_speed_kn - 1e-6 || v.speed_kn > v.max_speed_kn + 1e-6) {
      push_issue(rep, S1vIssueSeverity::Invalid, "SpeedDirectionOrSymbolViolation", subj,
                 "surfaceCurrentSpeed must be >= 0 and within [min_speed_kn, max_speed_kn]");
    } else if (!std::isfinite(v.direction_deg) || v.direction_deg < 0.0 || v.direction_deg >= 360.0) {
      push_issue(rep, S1vIssueSeverity::Invalid, "SpeedDirectionOrSymbolViolation", subj,
                 "surfaceCurrentDirection must be in [0.0, 360.0)");
    } else if (v.observed_symbol_code != s1v_expected_scarow_symbol(v.speed_kn)) {
      push_issue(rep, S1vIssueSeverity::Invalid, "SpeedDirectionOrSymbolViolation", subj,
                 "Expected symbol " + std::string(s1v_expected_scarow_symbol(v.speed_kn)) +
                     " but observed " + v.observed_symbol_code);
    } else if (!std::isfinite(v.screen_spacing_mm) || v.screen_spacing_mm <= 0.0 ||
               !std::isfinite(v.min_required_spacing_mm) || v.min_required_spacing_mm <= 0.0) {
      push_issue(rep, S1vIssueSeverity::Invalid, "SpeedDirectionOrSymbolViolation", subj,
                 "screen_spacing_mm and min_required_spacing_mm must be > 0");
    }

    bool unc_invalid = false;
    bool unc_unknown = false;
    if (v.has_speed_uncertainty) {
      if (!std::isfinite(v.speed_uncertainty_kn) ||
          (v.speed_uncertainty_kn < 0.0 && !is_fill_minus_one(v.speed_uncertainty_kn))) {
        unc_invalid = true;
      } else if (is_fill_minus_one(v.speed_uncertainty_kn)) {
        unc_unknown = true;
      }
    } else {
      unc_unknown = true;
    }
    if (v.has_direction_uncertainty) {
      if (!std::isfinite(v.direction_uncertainty_deg) ||
          (v.direction_uncertainty_deg < 0.0 && !is_fill_minus_one(v.direction_uncertainty_deg)) ||
          v.direction_uncertainty_deg > 180.0) {
        unc_invalid = true;
      } else if (is_fill_minus_one(v.direction_uncertainty_deg)) {
        unc_unknown = true;
      }
    } else {
      unc_unknown = true;
    }

    if (unc_invalid) {
      push_issue(rep, S1vIssueSeverity::Invalid, "UncertaintyDomainViolation", subj,
                 "Band 3/4 speed or direction uncertainty out of valid domain");
    } else if (unc_unknown) {
      ++rep.uncertainty_unknown_count;
      push_issue(rep, S1vIssueSeverity::Warning, "UncertaintyMissingOrUnknownFill", subj,
                 "Optional Band 3/4 uncertainty missing or uses unknown fill -1.0");
    }

    if (std::isfinite(v.screen_spacing_mm) && v.screen_spacing_mm > 0.0 &&
        std::isfinite(v.min_required_spacing_mm) && v.min_required_spacing_mm > 0.0 &&
        v.screen_spacing_mm < v.min_required_spacing_mm && !v.thinning_applied) {
      ++rep.dense_overlap_warning_count;
      push_issue(rep, S1vIssueSeverity::Warning, "DenseVectorOverlapWithoutThinning", subj,
                 "Dense current vectors below min_required_spacing_mm without thinning");
    }
  }

  if (rep.invalid_count > 0) {
    rep.verdict = S1vVerdict::Invalid;
  } else if (rep.warning_count > 0) {
    rep.verdict = S1vVerdict::Warning;
  } else {
    rep.verdict = S1vVerdict::Valid;
  }
  return rep;
}

bool parse_s111_dcf_validation_ini(std::string_view text, S1vScenario& out, std::string& error) {
  out = S1vScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Sec { None, Scenario, Metadata, Dcf, Vector };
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
      } else if (name == "vector") {
        sec = Sec::Vector;
        out.vector_checks.emplace_back();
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
      } else if (key == "issue_date") m.issue_date = val;
      else if (key == "issue_time") m.issue_time = val;
      else if (key == "horizontal_crs") m.horizontal_crs = val;
      else if (key == "depth_type_index") {
        if (!parse_int_strict(val, m.depth_type_index)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "vertical_datum") {
        if (!parse_int_strict(val, m.vertical_datum)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "surface_current_depth_m") {
        if (!parse_double_strict(val, m.surface_current_depth_m)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "data_dynamicity") {
        if (!parse_int_strict(val, m.data_dynamicity)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "min_dataset_speed_kn") {
        if (!parse_double_strict(val, m.min_dataset_speed_kn)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "max_dataset_speed_kn") {
        if (!parse_double_strict(val, m.max_dataset_speed_kn)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "time_record_interval_seconds") {
        if (!parse_int_strict(val, m.time_record_interval_seconds)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "timestamps_monotonic") {
        if (!parse_bool_strict(val, m.timestamps_monotonic)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else if (key == "horiz_pos_uncertainty_m") {
        if (!parse_double_strict(val, m.horiz_pos_uncertainty_m)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "vert_uncertainty_m") {
        if (!parse_double_strict(val, m.vert_uncertainty_m)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "time_uncertainty_s") {
        if (!parse_double_strict(val, m.time_uncertainty_s)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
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
      } else if (key == "instance_index") {
        if (!parse_int_strict(val, d.instance_index)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "node_or_station_count") {
        if (!parse_int_strict(val, d.node_or_station_count)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "num_points_lon") {
        if (!parse_int_strict(val, d.num_points_lon)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "num_points_lat") {
        if (!parse_int_strict(val, d.num_points_lat)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "grid_spacing_lon") {
        if (!parse_double_strict(val, d.grid_spacing_lon)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "grid_spacing_lat") {
        if (!parse_double_strict(val, d.grid_spacing_lat)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "common_point_rule") {
        if (!parse_int_strict(val, d.common_point_rule)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "interpolation_type") {
        if (!parse_int_strict(val, d.interpolation_type)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "has_1d_compound_values") {
        if (!parse_bool_strict(val, d.has_1d_compound_values)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [dcf] key '" + key + "'";
        return false;
      }
    } else if (sec == Sec::Vector) {
      auto& v = out.vector_checks.back();
      if (key == "check_id") v.check_id = val;
      else if (key == "dataset_id") v.dataset_id = val;
      else if (key == "speed_kn") {
        if (!parse_double_strict(val, v.speed_kn)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "min_speed_kn") {
        if (!parse_double_strict(val, v.min_speed_kn)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "max_speed_kn") {
        if (!parse_double_strict(val, v.max_speed_kn)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "direction_deg") {
        if (!parse_double_strict(val, v.direction_deg)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "has_speed_uncertainty") {
        if (!parse_bool_strict(val, v.has_speed_uncertainty)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else if (key == "speed_uncertainty_kn") {
        if (!parse_double_strict(val, v.speed_uncertainty_kn)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "has_direction_uncertainty") {
        if (!parse_bool_strict(val, v.has_direction_uncertainty)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else if (key == "direction_uncertainty_deg") {
        if (!parse_double_strict(val, v.direction_uncertainty_deg)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "observed_symbol_code") v.observed_symbol_code = val;
      else if (key == "screen_spacing_mm") {
        if (!parse_double_strict(val, v.screen_spacing_mm)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "min_required_spacing_mm") {
        if (!parse_double_strict(val, v.min_required_spacing_mm)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "thinning_applied") {
        if (!parse_bool_strict(val, v.thinning_applied)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [vector] key '" + key + "'";
        return false;
      }
    } else {
      error = "Line " + std::to_string(line_no) + ": key outside section";
      return false;
    }
  }
  return true;
}

bool load_s111_dcf_validation_file(const std::string& path, S1vScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Failed to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_s111_dcf_validation_ini(oss.str(), out, error);
}

std::string format_s111_dcf_validation_summary(const S111DcfValidationReport& report) {
  std::ostringstream oss;
  oss << "S-111 Ed.2 DCF & Thinning Validation (S-158:111)\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << s1v_verdict_name(report.verdict)
      << " (Invalid: " << report.invalid_count
      << ", Warning: " << report.warning_count << ")\n";
  oss << "Checks: metadata=" << report.metadata_check_count
      << " dcf=" << report.dcf_check_count
      << " vector=" << report.vector_check_count << "\n";
  oss << "Warnings Breakdown: non_std_dcf=" << report.non_standard_dcf_fallback_count
      << " unc_unknown=" << report.uncertainty_unknown_count
      << " dense_overlap=" << report.dense_overlap_warning_count << "\n";
  for (const auto& iss : report.issues) {
    oss << "  [" << (iss.severity == S1vIssueSeverity::Invalid ? "INVALID" : "WARNING")
        << "] " << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
  }
  return oss.str();
}

} // namespace s100
