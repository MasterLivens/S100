#include "s100/s111_dcf_validation.hpp"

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

bool has_issue_code(const s100::S111DcfValidationReport& r,
                    s100::S1vIssueSeverity sev,
                    const std::string& code) {
  return std::any_of(r.issues.begin(), r.issues.end(), [&](const s100::S1vValidationIssue& iss) {
    return iss.severity == sev && iss.code == code;
  });
}

} // namespace

int main() {
  // 0. SCAROW01..09 boundary checks
  {
    check(std::string(s100::s1v_expected_scarow_symbol(0.0)) == "SCAROW01", "0.0 -> SCAROW01");
    check(std::string(s100::s1v_expected_scarow_symbol(0.49)) == "SCAROW01", "0.49 -> SCAROW01");
    check(std::string(s100::s1v_expected_scarow_symbol(0.5)) == "SCAROW02", "0.5 -> SCAROW02");
    check(std::string(s100::s1v_expected_scarow_symbol(1.0)) == "SCAROW03", "1.0 -> SCAROW03");
    check(std::string(s100::s1v_expected_scarow_symbol(2.0)) == "SCAROW04", "2.0 -> SCAROW04");
    check(std::string(s100::s1v_expected_scarow_symbol(3.0)) == "SCAROW05", "3.0 -> SCAROW05");
    check(std::string(s100::s1v_expected_scarow_symbol(5.0)) == "SCAROW06", "5.0 -> SCAROW06");
    check(std::string(s100::s1v_expected_scarow_symbol(7.0)) == "SCAROW07", "7.0 -> SCAROW07");
    check(std::string(s100::s1v_expected_scarow_symbol(10.0)) == "SCAROW08", "10.0 -> SCAROW08");
    check(std::string(s100::s1v_expected_scarow_symbol(13.0)) == "SCAROW09", "13.0 -> SCAROW09");
  }

  // 1. Builtin reference suite: zero Invalid, all 3 frozen Warnings present
  {
    const auto sc = s100::builtin_s111_dcf_validation_scenario();
    const auto rep = s100::evaluate_s111_dcf_validation(sc);
    check(rep.verdict == s100::S1vVerdict::Warning, "builtin verdict must be Warning");
    check(rep.invalid_count == 0, "builtin invalid_count == 0");
    check(rep.warning_count == 3, "builtin warning_count == 3");
    check(rep.metadata_check_count == 2, "builtin metadata_check_count == 2");
    check(rep.dcf_check_count == 7, "builtin dcf_check_count == 7");
    check(rep.vector_check_count == 4, "builtin vector_check_count == 4");
    check(rep.non_standard_dcf_fallback_count == 1, "builtin non_standard_dcf_fallback_count == 1");
    check(rep.uncertainty_unknown_count == 1, "builtin uncertainty_unknown_count == 1");
    check(rep.dense_overlap_warning_count == 1, "builtin dense_overlap_warning_count == 1");
    check(has_issue_code(rep, s100::S1vIssueSeverity::Warning, "NonStandardDcfDegradedFallback"),
          "builtin emits NonStandardDcfDegradedFallback");
    check(has_issue_code(rep, s100::S1vIssueSeverity::Warning, "UncertaintyMissingOrUnknownFill"),
          "builtin emits UncertaintyMissingOrUnknownFill");
    check(has_issue_code(rep, s100::S1vIssueSeverity::Warning, "DenseVectorOverlapWithoutThinning"),
          "builtin emits DenseVectorOverlapWithoutThinning");

    const std::string summary = s100::format_s111_dcf_validation_summary(rep);
    check(summary.find("S-111 Ed.2 DCF & Thinning Validation") != std::string::npos, "summary header present");
    check(summary.find("Verdict: Warning") != std::string::npos, "summary verdict present");
    check(std::string(s100::s1v_verdict_name(s100::S1vVerdict::Valid)) == "Valid", "verdict Valid");
  }

  // 2. Pure Valid scenario
  {
    s100::S1vScenario sc;
    sc.scenario_name = "Pure Valid S-111";
    s100::S1vMetadataCheck m;
    m.check_id = "M1";
    m.dataset_id = "111AA.h5";
    m.product_specification = "INT.IHO.S-111.2.0";
    m.issue_date = "20270101";
    m.issue_time = "120000Z";
    m.horizontal_crs = "EPSG:4326";
    m.depth_type_index = 1;
    m.vertical_datum = 12;
    sc.metadata_checks.push_back(m);

    s100::S1vDcfStructureCheck d;
    d.check_id = "D1";
    d.dataset_id = "111AA.h5";
    d.data_coding_format = 3;
    d.instance_index = 1;
    d.node_or_station_count = 32;
    d.common_point_rule = 3;
    d.interpolation_type = 10;
    d.has_1d_compound_values = true;
    sc.dcf_checks.push_back(d);

    s100::S1vVectorGovernanceCheck v;
    v.check_id = "V1";
    v.dataset_id = "111AA.h5";
    v.speed_kn = 1.5;
    v.min_speed_kn = 0.0;
    v.max_speed_kn = 5.0;
    v.direction_deg = 90.0;
    v.observed_symbol_code = "SCAROW03";
    sc.vector_checks.push_back(v);

    const auto rep = s100::evaluate_s111_dcf_validation(sc);
    check(rep.verdict == s100::S1vVerdict::Valid, "pure valid must be Valid");
    check(rep.invalid_count == 0 && rep.warning_count == 0, "pure valid zero issues");
  }

  // 3. InvalidScenarioConfig
  {
    s100::S1vScenario empty_sc;
    const auto rep_empty = s100::evaluate_s111_dcf_validation(empty_sc);
    check(rep_empty.verdict == s100::S1vVerdict::Invalid, "empty scenario Invalid");
    check(has_issue_code(rep_empty, s100::S1vIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty emits InvalidScenarioConfig");

    s100::S1vScenario dup_sc;
    s100::S1vMetadataCheck m;
    m.check_id = "DUP";
    m.dataset_id = "";
    m.product_specification = "INT.IHO.S-111.2.0";
    m.issue_date = "20270101";
    m.issue_time = "000000Z";
    m.horizontal_crs = "EPSG:4326";
    dup_sc.metadata_checks.push_back(m);

    s100::S1vDcfStructureCheck d;
    d.check_id = "DUP";
    d.dataset_id = "ds";
    d.data_coding_format = 1;
    d.node_or_station_count = 5;
    dup_sc.dcf_checks.push_back(d);

    const auto rep = s100::evaluate_s111_dcf_validation(dup_sc);
    check(rep.verdict == s100::S1vVerdict::Invalid, "dup/empty id Invalid");
    check(has_issue_code(rep, s100::S1vIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "dup/empty emits InvalidScenarioConfig");
  }

  // 4. MetadataContractViolation
  {
    s100::S1vScenario sc;
    s100::S1vMetadataCheck m1;
    m1.check_id = "M-SPEC";
    m1.dataset_id = "ds";
    m1.product_specification = "INT.IHO.S-111.1.0";
    m1.issue_date = "20270101";
    m1.issue_time = "000000Z";
    m1.horizontal_crs = "EPSG:4326";
    sc.metadata_checks.push_back(m1);

    s100::S1vMetadataCheck m2 = m1;
    m2.check_id = "M-VDATUM";
    m2.product_specification = "INT.IHO.S-111.2.0";
    m2.depth_type_index = 1;
    m2.vertical_datum = 0; // required > 0 for depthTypeIndex=1
    sc.metadata_checks.push_back(m2);

    s100::S1vMetadataCheck m3 = m1;
    m3.check_id = "M-DYN";
    m3.product_specification = "INT.IHO.S-111.2.0";
    m3.data_dynamicity = 11; // > 10
    sc.metadata_checks.push_back(m3);

    s100::S1vMetadataCheck m4 = m1;
    m4.check_id = "M-UNC";
    m4.product_specification = "INT.IHO.S-111.2.0";
    m4.horiz_pos_uncertainty_m = -0.5; // invalid negative not -1.0
    sc.metadata_checks.push_back(m4);

    const auto rep = s100::evaluate_s111_dcf_validation(sc);
    check(rep.verdict == s100::S1vVerdict::Invalid, "metadata violations Invalid");
    check(rep.invalid_count == 4, "all 4 metadata violations caught");
    check(has_issue_code(rep, s100::S1vIssueSeverity::Invalid, "MetadataContractViolation"),
          "emits MetadataContractViolation");
  }

  // 5. DcfStructureViolation
  {
    s100::S1vScenario sc;
    s100::S1vDcfStructureCheck d1;
    d1.check_id = "D-INST";
    d1.dataset_id = "ds";
    d1.instance_index = 0; // invalid < 1
    sc.dcf_checks.push_back(d1);

    s100::S1vDcfStructureCheck d2;
    d2.check_id = "D-DCF3";
    d2.dataset_id = "ds";
    d2.data_coding_format = 3;
    d2.node_or_station_count = 10;
    d2.common_point_rule = 1; // must be 3
    d2.interpolation_type = 10;
    sc.dcf_checks.push_back(d2);

    s100::S1vDcfStructureCheck d3;
    d3.check_id = "D-NONSTD";
    d3.dataset_id = "ds";
    d3.data_coding_format = 7;
    d3.degraded_fallback_reported = false;
    sc.dcf_checks.push_back(d3);

    const auto rep = s100::evaluate_s111_dcf_validation(sc);
    check(rep.verdict == s100::S1vVerdict::Invalid, "DCF violations Invalid");
    check(rep.invalid_count == 3, "all 3 DCF violations caught");
    check(has_issue_code(rep, s100::S1vIssueSeverity::Invalid, "DcfStructureViolation"),
          "emits DcfStructureViolation");
  }

  // 6. SpeedDirectionOrSymbolViolation & UncertaintyDomainViolation
  {
    s100::S1vScenario sc;
    s100::S1vVectorGovernanceCheck v1;
    v1.check_id = "V-DIR";
    v1.dataset_id = "ds";
    v1.speed_kn = 1.2;
    v1.direction_deg = 360.0; // must be < 360.0
    v1.observed_symbol_code = "SCAROW03";
    sc.vector_checks.push_back(v1);

    s100::S1vVectorGovernanceCheck v2;
    v2.check_id = "V-SYM";
    v2.dataset_id = "ds";
    v2.speed_kn = 4.0;
    v2.direction_deg = 100.0;
    v2.observed_symbol_code = "SCAROW01"; // wrong, should be SCAROW05
    sc.vector_checks.push_back(v2);

    s100::S1vVectorGovernanceCheck v3;
    v3.check_id = "V-UNC";
    v3.dataset_id = "ds";
    v3.speed_kn = 1.5;
    v3.direction_deg = 90.0;
    v3.observed_symbol_code = "SCAROW03";
    v3.has_direction_uncertainty = true;
    v3.direction_uncertainty_deg = 190.0; // > 180.0
    sc.vector_checks.push_back(v3);

    const auto rep = s100::evaluate_s111_dcf_validation(sc);
    check(rep.verdict == s100::S1vVerdict::Invalid, "vector domain violations Invalid");
    check(has_issue_code(rep, s100::S1vIssueSeverity::Invalid, "SpeedDirectionOrSymbolViolation"),
          "emits SpeedDirectionOrSymbolViolation");
    check(has_issue_code(rep, s100::S1vIssueSeverity::Invalid, "UncertaintyDomainViolation"),
          "emits UncertaintyDomainViolation");
  }

  // 7. UTF-8 INI parsing (with BOM) & temp_directory_path()
  {
    const std::string ini_text =
        "\xEF\xBB\xBF"
        "# S-111 Ed.2 INI test\n"
        "[scenario]\n"
        "name = Custom S-111 INI\n"
        "\n"
        "[metadata]\n"
        "check_id = INI-M1\n"
        "dataset_id = 111SG.h5\n"
        "product_specification = INT.IHO.S-111.2.0\n"
        "data_coding_format = 2\n"
        "issue_date = 20270101\n"
        "issue_time = 090000Z\n"
        "horizontal_crs = EPSG:4326\n"
        "depth_type_index = 2\n"
        "data_dynamicity = 3\n"
        "min_dataset_speed_kn = 0.0\n"
        "max_dataset_speed_kn = 10.0\n"
        "time_record_interval_seconds = 600\n"
        "timestamps_monotonic = true\n"
        "\n"
        "[dcf]\n"
        "check_id = INI-D1\n"
        "dataset_id = 111SG.h5\n"
        "data_coding_format = 6\n"
        "degraded_fallback_reported = true\n"
        "instance_index = 1\n"
        "\n"
        "[vector]\n"
        "check_id = INI-V1\n"
        "dataset_id = 111SG.h5\n"
        "speed_kn = 3.5\n"
        "min_speed_kn = 0.0\n"
        "max_speed_kn = 10.0\n"
        "direction_deg = 120.0\n"
        "has_speed_uncertainty = false\n"
        "observed_symbol_code = SCAROW05\n"
        "screen_spacing_mm = 3.0\n"
        "min_required_spacing_mm = 8.0\n"
        "thinning_applied = false\n";

    const auto tmp_path = std::filesystem::temp_directory_path() / "s111_dcf_validation_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini_text;
    }

    s100::S1vScenario loaded;
    std::string err;
    const bool ok = s100::load_s111_dcf_validation_file(tmp_path.string(), loaded, err);
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    check(ok, "INI file load should succeed");
    check(loaded.scenario_name == "Custom S-111 INI", "INI scenario name parsed");
    const auto rep = s100::evaluate_s111_dcf_validation(loaded);
    check(rep.verdict == s100::S1vVerdict::Warning, "INI report verdict Warning");
    check(rep.non_standard_dcf_fallback_count == 1, "INI non_standard_dcf_fallback_count == 1");
    check(rep.uncertainty_unknown_count == 1, "INI uncertainty_unknown_count == 1");
    check(rep.dense_overlap_warning_count == 1, "INI dense_overlap_warning_count == 1");

    s100::S1vScenario bad;
    check(!s100::parse_s111_dcf_validation_ini("[bogus]\na=b\n", bad, err), "unknown section fails");
    check(!s100::parse_s111_dcf_validation_ini("[metadata]\ndepth_type_index=abc\n", bad, err), "invalid int fails");
    check(!s100::parse_s111_dcf_validation_ini("[vector]\nthinning_applied=maybe\n", bad, err), "invalid bool fails");
    check(!s100::load_s111_dcf_validation_file(
              (std::filesystem::temp_directory_path() / "nonexistent_s1v_99999.ini").string(), bad, err),
          "nonexistent file fails");
  }

  if (g_failures > 0) {
    std::cerr << "s111_dcf_validation FAILED (" << g_failures << " failures)\n";
    return 1;
  }
  std::cout << "s111_dcf_validation PASSED\n";
  return 0;
}
