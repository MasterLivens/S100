#include "s100/s101_ps_governance.hpp"

#include <cstdlib>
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

bool has_issue(const s100::S101PsGovernanceReport& rep,
               s100::S1pIssueSeverity sev,
               const std::string& code) {
  for (const auto& iss : rep.issues) {
    if (iss.severity == sev && iss.code == code) return true;
  }
  return false;
}

s100::S1pScenario make_clean_valid_scenario() {
  s100::S1pScenario sc;
  sc.scenario_name = "Clean Valid S-101 Ed.2";
  sc.msvs_scale = 22000;

  s100::S1pDatasetMetaCheck d1;
  d1.check_id = "DS-1";
  d1.dataset_id = "101GB00_A";
  d1.purpose = 1;
  d1.size_bytes = 2000000ULL;
  d1.has_temporal_extent = true;
  d1.time_instant_begin = "2026-01-01T00:00:00Z";
  d1.time_instant_end = "2027-01-01T00:00:00Z";
  sc.dataset_checks.push_back(d1);

  s100::S1pDatasetMetaCheck d2;
  d2.check_id = "DS-2";
  d2.dataset_id = "101GB00_UPD";
  d2.purpose = 3;
  d2.size_bytes = 20480ULL;  // <= 50 KB, no warning
  sc.dataset_checks.push_back(d2);

  s100::S1pDataCoverageCheck c1;
  c1.check_id = "COV-1";
  c1.dataset_id = "101GB00_A";
  c1.coverage_id = "DC-1";
  c1.region_id = "REG-1";
  c1.maximum_display_scale = 12000;
  c1.optimum_display_scale = 22000;
  c1.minimum_display_scale = 45000;
  c1.drawing_index = 4;
  c1.dataset_optimum_display_scale = 22000;
  c1.larger_scale_available = false;
  sc.coverage_checks.push_back(c1);

  // Contiguous endpoint touching [22000, 45000] and [45000, 90000] is valid
  s100::S1pDataCoverageCheck c2;
  c2.check_id = "COV-2";
  c2.dataset_id = "101GB00_B";
  c2.coverage_id = "DC-2";
  c2.region_id = "REG-1";
  c2.maximum_display_scale = 22000;
  c2.optimum_display_scale = 45000;
  c2.minimum_display_scale = 90000;
  c2.drawing_index = 2;
  c2.dataset_optimum_display_scale = 45000;
  c2.larger_scale_available = false;
  sc.coverage_checks.push_back(c2);

  // Wait: at msvs_scale = 22000, c2 has opt = 45000 (> 22000) which triggers overscale!
  // Use msvs_scale = 45000 so neither c1 nor c2 is overscale.
  sc.msvs_scale = 45000;

  s100::S1pGeometrySkinCheck g1;
  g1.check_id = "GEO-1";
  g1.dataset_id = "101GB00_A";
  g1.feature_class = "DepthArea";
  g1.is_group1_skin = true;
  sc.geometry_checks.push_back(g1);

  return sc;
}

}  // namespace

int main() {
  // 1. Helpers
  {
    check(s100::s1p_is_valid_minimum_display_scale(2000), "2000 valid discrete scale");
    check(s100::s1p_is_valid_minimum_display_scale(10000000), "10000000 valid discrete scale");
    check(!s100::s1p_is_valid_minimum_display_scale(25000), "25000 invalid discrete scale");
    check(s100::s1p_is_group1_skin_feature_class("DepthArea"), "DepthArea is Group 1");
    check(s100::s1p_is_group1_skin_feature_class("LockBasin"), "LockBasin is Group 1");
    check(!s100::s1p_is_group1_skin_feature_class("BuoyLateral"), "BuoyLateral not Group 1");
  }

  // 2. Clean Valid scenario (including contiguous endpoint-touching scale intervals)
  {
    const auto sc = make_clean_valid_scenario();
    const auto rep = s100::evaluate_s101_ps_governance(sc);
    check(rep.verdict == s100::S1pVerdict::Valid, "clean scenario verdict Valid");
    check(rep.invalid_count == 0, "clean scenario invalid_count == 0");
    check(rep.warning_count == 0, "clean scenario warning_count == 0");
  }

  // 3. Builtin reference suite: 0 Invalid, all 3 frozen Warnings present
  {
    const auto sc = s100::builtin_s101_ps_governance_scenario();
    const auto rep = s100::evaluate_s101_ps_governance(sc);
    check(rep.verdict == s100::S1pVerdict::Warning, "builtin verdict Warning");
    check(rep.invalid_count == 0, "builtin invalid_count == 0");
    check(rep.update_size_warning_count == 1, "builtin update_size_warning_count == 1");
    check(rep.scale_gap_warning_count == 1, "builtin scale_gap_warning_count == 1");
    check(rep.overscale_warning_count >= 1, "builtin overscale_warning_count >= 1");
    check(rep.overscale_count >= 1, "builtin overscale_count >= 1");
    check(rep.severe_overscale_count >= 1, "builtin severe_overscale_count >= 1");
    check(rep.larger_scale_available_count >= 1, "builtin larger_scale_available_count >= 1");
    check(has_issue(rep, s100::S1pIssueSeverity::Warning, "UpdateDatasetSizeAdvisory"),
          "builtin has UpdateDatasetSizeAdvisory");
    check(has_issue(rep, s100::S1pIssueSeverity::Warning, "NonContiguousScaleRangeGap"),
          "builtin has NonContiguousScaleRangeGap");
    check(has_issue(rep, s100::S1pIssueSeverity::Warning, "MsvsOverscaleOrLargerScaleAdvisory"),
          "builtin has MsvsOverscaleOrLargerScaleAdvisory");
    const std::string summary = s100::format_s101_ps_governance_summary(rep);
    check(summary.find("S-101 Ed.2.0.0 PS Governance") != std::string::npos, "summary header present");
    check(summary.find("Verdict: Warning") != std::string::npos, "summary verdict present");
  }

  // 4. Invalid class 1: InvalidScenarioConfig
  {
    s100::S1pScenario empty_sc;
    empty_sc.msvs_scale = 0;
    const auto rep = s100::evaluate_s101_ps_governance(empty_sc);
    check(rep.verdict == s100::S1pVerdict::Invalid, "empty scenario Invalid");
    check(has_issue(rep, s100::S1pIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty scenario has InvalidScenarioConfig");

    auto dup_sc = make_clean_valid_scenario();
    dup_sc.dataset_checks[1].check_id = dup_sc.dataset_checks[0].check_id;
    const auto dup_rep = s100::evaluate_s101_ps_governance(dup_sc);
    check(dup_rep.verdict == s100::S1pVerdict::Invalid, "duplicate check_id Invalid");
    check(has_issue(dup_rep, s100::S1pIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "duplicate check_id triggers InvalidScenarioConfig");
  }

  // 5. Invalid class 2: DatasetSizePurposeOrTemporalViolation
  {
    auto sc = make_clean_valid_scenario();
    sc.dataset_checks[0].size_bytes = 10485761ULL;  // > 10 MB
    sc.dataset_checks[0].time_instant_begin = "2028-01-01T00:00:00Z";
    sc.dataset_checks[0].time_instant_end = "2027-01-01T00:00:00Z";
    sc.dataset_checks[1].size_bytes = 204801ULL;  // > 200 KB update
    const auto rep = s100::evaluate_s101_ps_governance(sc);
    check(rep.verdict == s100::S1pVerdict::Invalid, "dataset violations Invalid");
    check(has_issue(rep, s100::S1pIssueSeverity::Invalid, "DatasetSizePurposeOrTemporalViolation"),
          "has DatasetSizePurposeOrTemporalViolation");
  }

  // 6. Invalid class 3: DataCoverageScaleOrConsistencyViolation
  {
    auto sc = make_clean_valid_scenario();
    sc.coverage_checks[0].minimum_display_scale = 25000;  // not in 14 discrete scales
    sc.coverage_checks[0].maximum_display_scale = 30000;  // > optimum 22000
    const auto rep = s100::evaluate_s101_ps_governance(sc);
    check(rep.verdict == s100::S1pVerdict::Invalid, "bad coverage scale Invalid");
    check(has_issue(rep, s100::S1pIssueSeverity::Invalid, "DataCoverageScaleOrConsistencyViolation"),
          "has DataCoverageScaleOrConsistencyViolation");

    auto sc2 = make_clean_valid_scenario();
    auto dup_cov = sc2.coverage_checks[0];
    dup_cov.check_id = "COV-1B";
    dup_cov.coverage_id = "DC-1B";
    dup_cov.minimum_display_scale = 90000;  // disagrees with COV-1 (45000)
    dup_cov.drawing_index = 9;              // disagrees with COV-1 (4)
    sc2.coverage_checks.push_back(dup_cov);
    const auto rep2 = s100::evaluate_s101_ps_governance(sc2);
    check(rep2.verdict == s100::S1pVerdict::Invalid, "multi-DataCoverage mismatch Invalid");
    check(has_issue(rep2, s100::S1pIssueSeverity::Invalid, "DataCoverageScaleOrConsistencyViolation"),
          "multi-DataCoverage mismatch triggers DataCoverageScaleOrConsistencyViolation");
  }

  // 7. Invalid class 4: RegionScaleRangeOverlapViolation + priority Invalid > Warning
  {
    auto sc = s100::builtin_s101_ps_governance_scenario();
    // Make COASTAL_02 overlap HARBOUR_01 [8000, 45000] on [22000, 45000]
    sc.coverage_checks[2].maximum_display_scale = 12000;
    sc.coverage_checks[2].optimum_display_scale = 22000;
    sc.coverage_checks[2].dataset_optimum_display_scale = 22000;
    sc.coverage_checks[2].minimum_display_scale = 90000;
    const auto rep = s100::evaluate_s101_ps_governance(sc);
    check(rep.verdict == s100::S1pVerdict::Invalid, "region overlap Invalid outranks Warning");
    check(rep.warning_count > 0, "warnings still counted alongside Invalid");
    check(has_issue(rep, s100::S1pIssueSeverity::Invalid, "RegionScaleRangeOverlapViolation"),
          "region overlap triggers RegionScaleRangeOverlapViolation");
  }

  // 8. Invalid class 5: Level3aGeometryOrSkinViolation
  {
    auto sc = make_clean_valid_scenario();
    sc.geometry_checks[0].curve_self_intersecting = true;
    sc.geometry_checks[0].skin_has_uncovered_gap = true;
    sc.geometry_checks[0].feature_class = "BeaconLateral";
    const auto rep = s100::evaluate_s101_ps_governance(sc);
    check(rep.verdict == s100::S1pVerdict::Invalid, "Level 3a / skin violation Invalid");
    check(has_issue(rep, s100::S1pIssueSeverity::Invalid, "Level3aGeometryOrSkinViolation"),
          "triggers Level3aGeometryOrSkinViolation");
  }

  // 9. UTF-8 INI with BOM, comments, file round-trip, and error handling
  {
    const std::string ini_text =
        "\xEF\xBB\xBF# S-101 Ed.2.0.0 INI test\n"
        "; comment line\n"
        "[scenario]\n"
        "scenario_name = INI S-101 Roundtrip\n"
        "msvs_scale = 45000\n"
        "\n"
        "[dataset]\n"
        "check_id = D1\n"
        "dataset_id = 101US00_TEST\n"
        "purpose = 1\n"
        "size_bytes = 500000\n"
        "has_temporal_extent = true\n"
        "time_instant_begin = 2026-01-01T00:00:00Z\n"
        "time_instant_end = 2026-12-31T00:00:00Z\n"
        "\n"
        "[coverage]\n"
        "check_id = C1\n"
        "dataset_id = 101US00_TEST\n"
        "coverage_id = DC1\n"
        "region_id = REG-US\n"
        "maximum_display_scale = 12000\n"
        "optimum_display_scale = 22000\n"
        "minimum_display_scale = 45000\n"
        "drawing_index = 1\n"
        "dataset_optimum_display_scale = 22000\n"
        "larger_scale_available = false\n"
        "\n"
        "[geometry]\n"
        "check_id = G1\n"
        "dataset_id = 101US00_TEST\n"
        "feature_class = DredgedArea\n"
        "is_group1_skin = true\n"
        "curve_endpoints_valid = true\n"
        "curve_self_intersecting = false\n"
        "exterior_ring_closed = true\n"
        "interior_holes_contained = true\n"
        "interior_holes_disjoint = true\n"
        "skin_has_uncovered_gap = false\n"
        "skin_has_group1_overlap = false\n";

    const std::filesystem::path tmp_path =
        std::filesystem::temp_directory_path() / "s100_test_s101_ps_governance.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini_text;
    }

    s100::S1pScenario loaded;
    std::string err;
    const bool ok = s100::load_s101_ps_governance_file(tmp_path.string(), loaded, err);
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    check(ok, "load_s101_ps_governance_file succeeded");
    check(err.empty(), "load_s101_ps_governance_file error empty");
    const auto rep = s100::evaluate_s101_ps_governance(loaded);
    check(rep.verdict == s100::S1pVerdict::Valid, "INI roundtrip verdict Valid");

    s100::S1pScenario bad_out;
    std::string bad_err;
    check(!s100::parse_s101_ps_governance_ini("[badsec]\na=1\n", bad_out, bad_err) && !bad_err.empty(),
          "unknown section rejected");
    check(!s100::parse_s101_ps_governance_ini("[scenario]\nmsvs_scale=xyz\n", bad_out, bad_err) && !bad_err.empty(),
          "invalid int rejected");
    check(!s100::parse_s101_ps_governance_ini("[dataset]\nhas_temporal_extent=maybe\n", bad_out, bad_err) && !bad_err.empty(),
          "invalid bool rejected");
    check(!s100::load_s101_ps_governance_file("/nonexistent/path/s1p_missing.ini", bad_out, bad_err) && !bad_err.empty(),
          "missing file rejected");
  }

  if (g_failures == 0) {
    std::cout << "s101_ps_governance: ALL CHECKS PASSED\n";
    return 0;
  }
  std::cerr << "s101_ps_governance: " << g_failures << " FAILED\n";
  return 1;
}
