#include "s100/s104_dcf_validation.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {

int g_failures = 0;

void check(bool cond, const char* msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << "\n";
    ++g_failures;
  }
}

bool has_issue_code(const s100::S104DcfValidationReport& r,
                    s100::S4vIssueSeverity sev,
                    const std::string& code) {
  return std::any_of(r.issues.begin(), r.issues.end(), [&](const s100::S4vValidationIssue& iss) {
    return iss.severity == sev && iss.code == code;
  });
}

} // namespace

int main() {
  // 1. Builtin reference suite: zero Invalid, all 3 frozen Warnings present
  {
    const auto sc = s100::builtin_s104_dcf_validation_scenario();
    const auto rep = s100::evaluate_s104_dcf_validation(sc);
    check(rep.verdict == s100::S4vVerdict::Warning, "builtin verdict must be Warning");
    check(rep.invalid_count == 0, "builtin invalid_count == 0");
    check(rep.warning_count == 3, "builtin warning_count == 3");
    check(rep.metadata_check_count == 4, "builtin metadata_check_count == 4");
    check(rep.dcf_check_count == 3, "builtin dcf_check_count == 3");
    check(rep.value_trend_check_count == 5, "builtin value_trend_check_count == 5");
    check(rep.non_standard_dcf_fallback_count == 1, "builtin non_standard_dcf_fallback_count == 1");
    check(rep.uncertainty_unknown_count == 1, "builtin uncertainty_unknown_count == 1");
    check(rep.trend_mismatch_warning_count == 1, "builtin trend_mismatch_warning_count == 1");
    check(has_issue_code(rep, s100::S4vIssueSeverity::Warning, "NonStandardDcfDegradedFallback"),
          "builtin emits NonStandardDcfDegradedFallback");
    check(has_issue_code(rep, s100::S4vIssueSeverity::Warning, "UncertaintyMissingOrUnknownFill"),
          "builtin emits UncertaintyMissingOrUnknownFill");
    check(has_issue_code(rep, s100::S4vIssueSeverity::Warning, "TrendHeightRateMismatch"),
          "builtin emits TrendHeightRateMismatch");

    const std::string summary = s100::format_s104_dcf_validation_summary(rep);
    check(summary.find("S-104 Ed.2 DCF & Trend Validation") != std::string::npos, "summary header present");
    check(summary.find("Verdict: Warning") != std::string::npos, "summary verdict present");
    check(std::string(s100::s4v_verdict_name(s100::S4vVerdict::Valid)) == "Valid", "verdict Valid");
    check(std::string(s100::s4v_dynamicity_name(1)) == "Observation", "dynamicity 1");
    check(std::string(s100::s4v_dynamicity_name(4)) == "HydrodynamicForecast", "dynamicity 4");
    check(std::string(s100::s4v_trend_name(2)) == "Increasing", "trend 2");
  }

  // 2. Pure Valid scenario (DCF=2 + DCF=8 + consistent value/trend + non-negative uncertainty)
  {
    s100::S4vScenario sc;
    sc.scenario_name = "Pure Valid S-104";
    s100::S4vMetadataCheck m;
    m.check_id = "M1";
    m.dataset_id = "104AA.h5";
    m.product_specification = "INT.IHO.S-104.2.0";
    m.data_coding_format = 2;
    m.vertical_datum = 23;
    m.horizontal_crs = "EPSG:4326";
    m.issue_date = "20270101";
    m.issue_time = "120000Z";
    m.water_level_trend_threshold = 0.2;
    m.data_dynamicity = 2;
    m.trend_interval_minutes = 60;
    m.time_record_interval_seconds = 3600;
    m.min_dataset_height = -1.0;
    m.max_dataset_height = 4.0;
    m.timestamps_monotonic = true;
    sc.metadata_checks.push_back(m);

    s100::S4vDcfStructureCheck d;
    d.check_id = "D1";
    d.dataset_id = "104AA.h5";
    d.data_coding_format = 2;
    d.num_points_longitudinal = 10;
    d.num_points_latitudinal = 10;
    d.grid_spacing_lon = 0.05;
    d.grid_spacing_lat = 0.05;
    d.start_sequence = "0,0";
    d.bbox_valid = true;
    sc.dcf_checks.push_back(d);

    s100::S4vValueTrendCheck v;
    v.check_id = "V1";
    v.dataset_id = "104AA.h5";
    v.prev_height_m = 1.0;
    v.curr_height_m = 1.0;
    v.min_dataset_height = -1.0;
    v.max_dataset_height = 4.0;
    v.interval_minutes = 60;
    v.trend_threshold_mph = 0.2;
    v.observed_trend_code = 0; // NoData skips trend mismatch
    v.has_uncertainty_band = true;
    v.uncertainty_m = 0.0;
    sc.value_trend_checks.push_back(v);

    const auto rep = s100::evaluate_s104_dcf_validation(sc);
    check(rep.verdict == s100::S4vVerdict::Valid, "pure valid must be Valid");
    check(rep.invalid_count == 0 && rep.warning_count == 0, "pure valid zero issues");
  }

  // 3. InvalidScenarioConfig
  {
    s100::S4vScenario empty_sc;
    const auto rep_empty = s100::evaluate_s104_dcf_validation(empty_sc);
    check(rep_empty.verdict == s100::S4vVerdict::Invalid, "empty scenario Invalid");
    check(has_issue_code(rep_empty, s100::S4vIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty emits InvalidScenarioConfig");

    s100::S4vScenario dup_sc;
    s100::S4vMetadataCheck m;
    m.check_id = "DUP";
    m.dataset_id = "";
    m.product_specification = "INT.IHO.S-104.2.0";
    m.horizontal_crs = "EPSG:4326";
    m.issue_date = "20270101";
    m.issue_time = "000000Z";
    dup_sc.metadata_checks.push_back(m);

    s100::S4vDcfStructureCheck d;
    d.check_id = "DUP";
    d.dataset_id = "ds";
    d.data_coding_format = 8;
    d.station_identification = "S1";
    d.station_name = "Stn";
    d.station_time_series_count = 10;
    dup_sc.dcf_checks.push_back(d);

    const auto rep = s100::evaluate_s104_dcf_validation(dup_sc);
    check(rep.verdict == s100::S4vVerdict::Invalid, "dup/empty id Invalid");
    check(has_issue_code(rep, s100::S4vIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "dup/empty emits InvalidScenarioConfig");
  }

  // 4. MetadataContractViolation
  {
    s100::S4vScenario sc;
    s100::S4vMetadataCheck m1;
    m1.check_id = "M-SPEC";
    m1.dataset_id = "ds";
    m1.product_specification = "INT.IHO.S-104.1.0"; // wrong version
    m1.horizontal_crs = "EPSG:4326";
    m1.issue_date = "20270101";
    m1.issue_time = "000000Z";
    sc.metadata_checks.push_back(m1);

    s100::S4vMetadataCheck m2 = m1;
    m2.check_id = "M-DATE";
    m2.product_specification = "INT.IHO.S-104.2.0";
    m2.issue_date = "2027-01-01"; // invalid format
    sc.metadata_checks.push_back(m2);

    s100::S4vMetadataCheck m3 = m1;
    m3.check_id = "M-MINMAX";
    m3.product_specification = "INT.IHO.S-104.2.0";
    m3.min_dataset_height = 5.0;
    m3.max_dataset_height = 2.0;
    sc.metadata_checks.push_back(m3);

    s100::S4vMetadataCheck m4 = m1;
    m4.check_id = "M-DYN";
    m4.product_specification = "INT.IHO.S-104.2.0";
    m4.data_dynamicity = 5;
    sc.metadata_checks.push_back(m4);

    const auto rep = s100::evaluate_s104_dcf_validation(sc);
    check(rep.verdict == s100::S4vVerdict::Invalid, "metadata violations Invalid");
    check(rep.invalid_count == 4, "all 4 metadata violations caught");
    check(has_issue_code(rep, s100::S4vIssueSeverity::Invalid, "MetadataContractViolation"),
          "emits MetadataContractViolation");
  }

  // 5. DcfStructureViolation
  {
    s100::S4vScenario sc;
    s100::S4vDcfStructureCheck d1;
    d1.check_id = "D-GRID-BAD";
    d1.dataset_id = "ds";
    d1.data_coding_format = 2;
    d1.num_points_longitudinal = 0; // invalid
    sc.dcf_checks.push_back(d1);

    s100::S4vDcfStructureCheck d2;
    d2.check_id = "D-STN-BAD";
    d2.dataset_id = "ds";
    d2.data_coding_format = 8;
    d2.station_identification = "";
    d2.positioning_present = false;
    sc.dcf_checks.push_back(d2);

    s100::S4vDcfStructureCheck d3;
    d3.check_id = "D-NONSTD-REJ";
    d3.dataset_id = "ds";
    d3.data_coding_format = 4;
    d3.degraded_fallback_reported = false;
    sc.dcf_checks.push_back(d3);

    const auto rep = s100::evaluate_s104_dcf_validation(sc);
    check(rep.verdict == s100::S4vVerdict::Invalid, "DCF violations Invalid");
    check(rep.invalid_count == 3, "all 3 DCF violations caught");
    check(has_issue_code(rep, s100::S4vIssueSeverity::Invalid, "DcfStructureViolation"),
          "emits DcfStructureViolation");
  }

  // 6. HeightOrTrendDomainViolation & UncertaintyDomainViolation
  {
    s100::S4vScenario sc;
    s100::S4vValueTrendCheck v1;
    v1.check_id = "V-RANGE";
    v1.dataset_id = "ds";
    v1.curr_height_m = 5.0;
    v1.min_dataset_height = 0.0;
    v1.max_dataset_height = 3.0;
    sc.value_trend_checks.push_back(v1);

    s100::S4vValueTrendCheck v2;
    v2.check_id = "V-TREND";
    v2.dataset_id = "ds";
    v2.curr_height_m = 1.0;
    v2.min_dataset_height = 0.0;
    v2.max_dataset_height = 3.0;
    v2.observed_trend_code = 7;
    sc.value_trend_checks.push_back(v2);

    s100::S4vValueTrendCheck v3;
    v3.check_id = "V-UNC-BAD";
    v3.dataset_id = "ds";
    v3.curr_height_m = 1.0;
    v3.prev_height_m = 1.0;
    v3.min_dataset_height = 0.0;
    v3.max_dataset_height = 3.0;
    v3.observed_trend_code = 3;
    v3.has_uncertainty_band = true;
    v3.uncertainty_m = -0.5; // invalid negative not -1.0
    sc.value_trend_checks.push_back(v3);

    const auto rep = s100::evaluate_s104_dcf_validation(sc);
    check(rep.verdict == s100::S4vVerdict::Invalid, "domain violations Invalid");
    check(has_issue_code(rep, s100::S4vIssueSeverity::Invalid, "HeightOrTrendDomainViolation"),
          "emits HeightOrTrendDomainViolation");
    check(has_issue_code(rep, s100::S4vIssueSeverity::Invalid, "UncertaintyDomainViolation"),
          "emits UncertaintyDomainViolation");
  }

  // 7. UTF-8 INI parsing (with BOM) & temp_directory_path()
  {
    const std::string ini_text =
        "\xEF\xBB\xBF"
        "# S-104 Ed.2 INI test\n"
        "[scenario]\n"
        "name = Custom S-104 INI\n"
        "\n"
        "[metadata]\n"
        "check_id = INI-M1\n"
        "dataset_id = 104SG.h5\n"
        "product_specification = INT.IHO.S-104.2.0\n"
        "data_coding_format = 8\n"
        "vertical_datum = 23\n"
        "horizontal_crs = EPSG:4326\n"
        "issue_date = 20270101\n"
        "issue_time = 080000Z\n"
        "water_level_trend_threshold = 0.2\n"
        "data_dynamicity = 1\n"
        "trend_interval_minutes = 60\n"
        "time_record_interval_seconds = 600\n"
        "min_dataset_height = -0.5\n"
        "max_dataset_height = 3.5\n"
        "timestamps_monotonic = true\n"
        "\n"
        "[dcf]\n"
        "check_id = INI-D1\n"
        "dataset_id = 104SG.h5\n"
        "data_coding_format = 3\n"
        "degraded_fallback_reported = true\n"
        "\n"
        "[value_trend]\n"
        "check_id = INI-V1\n"
        "dataset_id = 104SG.h5\n"
        "prev_height_m = 1.0\n"
        "curr_height_m = 1.6\n"
        "min_dataset_height = -0.5\n"
        "max_dataset_height = 3.5\n"
        "interval_minutes = 60\n"
        "trend_threshold_mph = 0.2\n"
        "observed_trend_code = 3\n"
        "has_uncertainty_band = false\n";

    const auto tmp_path = std::filesystem::temp_directory_path() / "s104_dcf_validation_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini_text;
    }

    s100::S4vScenario loaded;
    std::string err;
    const bool ok = s100::load_s104_dcf_validation_file(tmp_path.string(), loaded, err);
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    check(ok, "INI file load should succeed");
    check(loaded.scenario_name == "Custom S-104 INI", "INI scenario name parsed");
    const auto rep = s100::evaluate_s104_dcf_validation(loaded);
    check(rep.verdict == s100::S4vVerdict::Warning, "INI report verdict Warning");
    check(rep.non_standard_dcf_fallback_count == 1, "INI non_standard_dcf_fallback_count == 1");
    check(rep.uncertainty_unknown_count == 1, "INI uncertainty_unknown_count == 1");
    check(rep.trend_mismatch_warning_count == 1, "INI trend_mismatch_warning_count == 1");

    s100::S4vScenario bad;
    check(!s100::parse_s104_dcf_validation_ini("[bogus]\na=b\n", bad, err), "unknown section fails");
    check(!s100::parse_s104_dcf_validation_ini("[metadata]\nvertical_datum=abc\n", bad, err), "invalid int fails");
    check(!s100::parse_s104_dcf_validation_ini("[metadata]\ntimestamps_monotonic=maybe\n", bad, err), "invalid bool fails");
    check(!s100::load_s104_dcf_validation_file(
              (std::filesystem::temp_directory_path() / "nonexistent_s4v_99999.ini").string(), bad, err),
          "nonexistent file fails");
  }

  if (g_failures > 0) {
    std::cerr << "s104_dcf_validation FAILED (" << g_failures << " failures)\n";
    return 1;
  }
  std::cout << "s104_dcf_validation PASSED\n";
  return 0;
}
