#include "s100/s102_tiling_governance.hpp"

#include <cmath>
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

bool has_issue(const s100::S102TilingGovernanceReport& rep,
               s100::S2tIssueSeverity sev,
               const std::string& code) {
  for (const auto& iss : rep.issues) {
    if (iss.severity == sev && iss.code == code) return true;
  }
  return false;
}

s100::S2tScenario make_clean_valid_scenario() {
  s100::S2tScenario sc;
  sc.scenario_name = "Clean Valid S-102 Ed.3";
  sc.max_resident_tiles = 8;
  sc.memory_budget_mb = 64.0;
  sc.eviction_or_lod_downgrade_active = false;

  s100::S2tCoverageInstanceCheck c1;
  c1.check_id = "COV-1";
  c1.dataset_id = "102GB00_VALID";
  c1.product_specification = "INT.IHO.S-102.3.0";
  c1.instance_index = 1;
  c1.horizontal_crs = "EPSG:4326";
  c1.vertical_datum = 12;
  c1.positive_down_depth = true;
  c1.min_depth_m = 1.0;
  c1.max_depth_m = 25.0;
  c1.has_uncertainty_band = true;
  c1.uncertainty_all_nodata = false;
  c1.min_uncertainty_m = 0.0;
  sc.coverage_checks.push_back(c1);

  s100::S2tCoverageInstanceCheck c2 = c1;
  c2.check_id = "COV-2";
  c2.instance_index = 2;
  c2.vertical_datum = 44;
  c2.min_uncertainty_m = -1.0;  // fill value allowed
  sc.coverage_checks.push_back(c2);

  s100::S2tQobcRatCheck q1;
  q1.check_id = "QOBC-1";
  q1.dataset_id = "102GB00_VALID";
  q1.group_name = "QualityOfBathymetryCoverage";
  q1.rat_ids = {1, 2, 3};
  q1.raster_quality_codes = {0, 1, 2, 3};
  q1.rat_required_columns_present = true;
  q1.pc3_coverage_fill_aligned = true;
  q1.pc3_qobc_null_instruction = true;
  sc.qobc_checks.push_back(q1);

  s100::S2tTilePyramidCheck t0;
  t0.check_id = "TILE-0";
  t0.tile_id = "T_LOD0";
  t0.lod_level = 0;
  t0.resolution_m = 1.0;
  t0.grid_cols = 256;
  t0.grid_rows = 256;
  t0.estimated_mb = 8.0;
  t0.viewport_scale = 10000.0;
  t0.active_in_viewport = true;
  sc.tile_checks.push_back(t0);

  s100::S2tTilePyramidCheck t1 = t0;
  t1.check_id = "TILE-1";
  t1.tile_id = "T_LOD1";
  t1.lod_level = 1;
  t1.resolution_m = 4.0;
  t1.estimated_mb = 4.0;
  t1.viewport_scale = 50000.0;
  sc.tile_checks.push_back(t1);

  return sc;
}

}  // namespace

int main() {
  // 1. Clean Valid scenario
  {
    const auto sc = make_clean_valid_scenario();
    const auto rep = s100::evaluate_s102_tiling_governance(sc);
    check(rep.verdict == s100::S2tVerdict::Valid, "clean scenario verdict Valid");
    check(rep.invalid_count == 0, "clean scenario invalid_count == 0");
    check(rep.warning_count == 0, "clean scenario warning_count == 0");
    check(rep.active_tile_count == 2, "clean scenario active_tile_count == 2");
    check(std::fabs(rep.active_memory_mb - 12.0) < 1e-6, "clean scenario active_memory_mb == 12.0");
  }

  // 2. Builtin reference suite: 0 Invalid, 3 frozen Warnings
  {
    const auto sc = s100::builtin_s102_tiling_governance_scenario();
    const auto rep = s100::evaluate_s102_tiling_governance(sc);
    check(rep.verdict == s100::S2tVerdict::Warning, "builtin verdict Warning");
    check(rep.invalid_count == 0, "builtin invalid_count == 0");
    check(rep.warning_count == 3, "builtin warning_count == 3");
    check(rep.uncertainty_warning_count == 1, "builtin uncertainty warning == 1");
    check(rep.legacy_qos_warning_count == 1, "builtin legacy qos warning == 1");
    check(rep.budget_overrun_warning_count == 1, "builtin budget overrun warning == 1");
    check(has_issue(rep, s100::S2tIssueSeverity::Warning, "UncertaintyMissingOrAllNodata"),
          "builtin has UncertaintyMissingOrAllNodata");
    check(has_issue(rep, s100::S2tIssueSeverity::Warning, "LegacyQualityOfSurveyGroupName"),
          "builtin has LegacyQualityOfSurveyGroupName");
    check(has_issue(rep, s100::S2tIssueSeverity::Warning, "TileMemoryOrCountBudgetExceeded"),
          "builtin has TileMemoryOrCountBudgetExceeded");
    const std::string summary = s100::format_s102_tiling_governance_summary(rep);
    check(summary.find("S-102 Ed.3.0.0 QoBC & Tiling Governance") != std::string::npos,
          "summary header present");
    check(summary.find("Verdict: Warning") != std::string::npos, "summary verdict present");
  }

  // 3. Budget overrun suppressed when eviction_or_lod_downgrade_active == true
  {
    auto sc = s100::builtin_s102_tiling_governance_scenario();
    sc.eviction_or_lod_downgrade_active = true;
    const auto rep = s100::evaluate_s102_tiling_governance(sc);
    check(rep.budget_overrun_warning_count == 0, "budget warning suppressed with eviction active");
    check(!has_issue(rep, s100::S2tIssueSeverity::Warning, "TileMemoryOrCountBudgetExceeded"),
          "no TileMemoryOrCountBudgetExceeded when eviction active");
  }

  // 4. Uncertainty all-nodata Warning
  {
    auto sc = make_clean_valid_scenario();
    sc.coverage_checks[0].uncertainty_all_nodata = true;
    const auto rep = s100::evaluate_s102_tiling_governance(sc);
    check(rep.verdict == s100::S2tVerdict::Warning, "all-nodata uncertainty -> Warning");
    check(rep.uncertainty_warning_count == 1, "all-nodata uncertainty count == 1");
  }

  // 5. Invalid class 1: InvalidScenarioConfig (empty, duplicate check_id, duplicate tile_id, bad budget)
  {
    s100::S2tScenario empty_sc;
    empty_sc.max_resident_tiles = 0;
    empty_sc.memory_budget_mb = -5.0;
    const auto rep = s100::evaluate_s102_tiling_governance(empty_sc);
    check(rep.verdict == s100::S2tVerdict::Invalid, "empty scenario Invalid");
    check(has_issue(rep, s100::S2tIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty scenario has InvalidScenarioConfig");

    auto dup_sc = make_clean_valid_scenario();
    dup_sc.coverage_checks[1].check_id = dup_sc.coverage_checks[0].check_id;
    dup_sc.tile_checks[1].tile_id = dup_sc.tile_checks[0].tile_id;
    const auto dup_rep = s100::evaluate_s102_tiling_governance(dup_sc);
    check(dup_rep.verdict == s100::S2tVerdict::Invalid, "duplicate IDs Invalid");
    check(has_issue(dup_rep, s100::S2tIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "duplicate IDs trigger InvalidScenarioConfig");
  }

  // 6. Invalid class 2: CoverageMetadataOrDepthViolation
  {
    auto sc = make_clean_valid_scenario();
    sc.coverage_checks[0].product_specification = "INT.IHO.S-102.2.2";
    sc.coverage_checks[0].vertical_datum = 31;  // invalid (not 1..30 or 44)
    sc.coverage_checks[0].positive_down_depth = false;
    sc.coverage_checks[0].min_depth_m = 30.0;
    sc.coverage_checks[0].max_depth_m = 10.0;
    sc.coverage_checks[0].min_uncertainty_m = -0.25;  // negative non-fill
    const auto rep = s100::evaluate_s102_tiling_governance(sc);
    check(rep.verdict == s100::S2tVerdict::Invalid, "coverage violation Invalid");
    check(has_issue(rep, s100::S2tIssueSeverity::Invalid, "CoverageMetadataOrDepthViolation"),
          "has CoverageMetadataOrDepthViolation");
  }

  // 7. Invalid class 3: QobcRatOrPc3Violation (orphan quality code, unknown group, PC 3.0.0 misaligned)
  {
    auto sc = make_clean_valid_scenario();
    sc.qobc_checks[0].raster_quality_codes = {0, 1, 99};  // 99 orphan
    const auto rep1 = s100::evaluate_s102_tiling_governance(sc);
    check(rep1.verdict == s100::S2tVerdict::Invalid, "orphan quality code Invalid");
    check(has_issue(rep1, s100::S2tIssueSeverity::Invalid, "QobcRatOrPc3Violation"),
          "orphan quality code triggers QobcRatOrPc3Violation");

    auto sc2 = make_clean_valid_scenario();
    sc2.qobc_checks[0].group_name = "UnknownQualityGroup";
    sc2.qobc_checks[0].rat_required_columns_present = false;
    sc2.qobc_checks[0].pc3_coverage_fill_aligned = false;
    sc2.qobc_checks[0].pc3_qobc_null_instruction = false;
    const auto rep2 = s100::evaluate_s102_tiling_governance(sc2);
    check(rep2.verdict == s100::S2tVerdict::Invalid, "qobc group/pc3 mismatch Invalid");
    check(has_issue(rep2, s100::S2tIssueSeverity::Invalid, "QobcRatOrPc3Violation"),
          "qobc group/pc3 mismatch triggers QobcRatOrPc3Violation");
  }

  // 8. Invalid class 4: TileStructureViolation
  {
    auto sc = make_clean_valid_scenario();
    sc.tile_checks[0].lod_level = -1;
    sc.tile_checks[0].grid_cols = 0;
    const auto rep = s100::evaluate_s102_tiling_governance(sc);
    check(rep.verdict == s100::S2tVerdict::Invalid, "bad tile structure Invalid");
    check(has_issue(rep, s100::S2tIssueSeverity::Invalid, "TileStructureViolation"),
          "bad tile structure triggers TileStructureViolation");
  }

  // 9. Invalid class 5: LodMonotonicityViolation + Verdict priority Invalid > Warning
  {
    auto sc = s100::builtin_s102_tiling_governance_scenario();
    // Make LOD 2 coarser level have resolution <= LOD 1 (4.0)
    sc.tile_checks[3].resolution_m = 4.0;
    const auto rep = s100::evaluate_s102_tiling_governance(sc);
    check(rep.verdict == s100::S2tVerdict::Invalid, "Invalid outranks Warning");
    check(rep.warning_count == 3, "warnings still counted alongside Invalid");
    check(has_issue(rep, s100::S2tIssueSeverity::Invalid, "LodMonotonicityViolation"),
          "non-monotonic LOD triggers LodMonotonicityViolation");
  }

  // 10. UTF-8 INI with BOM, comments, file round-trip, and error handling
  {
    const std::string ini_text =
        "\xEF\xBB\xBF# S-102 Ed.3.0.0 INI test\n"
        "; comment line\n"
        "[scenario]\n"
        "scenario_name = INI Roundtrip Suite\n"
        "max_resident_tiles = 2\n"
        "memory_budget_mb = 16.0\n"
        "eviction_or_lod_downgrade_active = false\n"
        "\n"
        "[coverage]\n"
        "check_id = C1\n"
        "dataset_id = 102US00_TEST\n"
        "product_specification = INT.IHO.S-102.3.0\n"
        "instance_index = 1\n"
        "horizontal_crs = EPSG:4326\n"
        "vertical_datum = 44\n"
        "positive_down_depth = true\n"
        "min_depth_m = 0.5\n"
        "max_depth_m = 18.0\n"
        "has_uncertainty_band = true\n"
        "uncertainty_all_nodata = false\n"
        "min_uncertainty_m = 0.2\n"
        "\n"
        "[qobc]\n"
        "check_id = Q1\n"
        "dataset_id = 102US00_TEST\n"
        "group_name = QualityOfBathymetryCoverage\n"
        "rat_ids = 1, 2, 3\n"
        "raster_quality_codes = 0, 1, 3\n"
        "rat_required_columns_present = true\n"
        "pc3_coverage_fill_aligned = true\n"
        "pc3_qobc_null_instruction = true\n"
        "\n"
        "[tile]\n"
        "check_id = T1\n"
        "tile_id = T_0\n"
        "lod_level = 0\n"
        "resolution_m = 2.0\n"
        "grid_cols = 128\n"
        "grid_rows = 128\n"
        "estimated_mb = 4.0\n"
        "viewport_scale = 12000\n"
        "active_in_viewport = true\n";

    const std::filesystem::path tmp_path =
        std::filesystem::temp_directory_path() / "s100_test_s102_tiling_governance.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini_text;
    }

    s100::S2tScenario loaded;
    std::string err;
    const bool ok = s100::load_s102_tiling_governance_file(tmp_path.string(), loaded, err);
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    check(ok, "load_s102_tiling_governance_file succeeded");
    check(err.empty(), "load_s102_tiling_governance_file error empty");
    const auto rep = s100::evaluate_s102_tiling_governance(loaded);
    check(rep.verdict == s100::S2tVerdict::Valid, "INI roundtrip verdict Valid");
    check(loaded.qobc_checks.size() == 1 && loaded.qobc_checks[0].rat_ids.size() == 3,
          "INI parsed rat_ids list");

    s100::S2tScenario bad_out;
    std::string bad_err;
    check(!s100::parse_s102_tiling_governance_ini("[unknown_sec]\nk=v\n", bad_out, bad_err) && !bad_err.empty(),
          "unknown section rejected");
    check(!s100::parse_s102_tiling_governance_ini("[scenario]\nmax_resident_tiles=abc\n", bad_out, bad_err) && !bad_err.empty(),
          "invalid integer rejected");
    check(!s100::parse_s102_tiling_governance_ini("[qobc]\nrat_ids=1, bad, 3\n", bad_out, bad_err) && !bad_err.empty(),
          "invalid int list rejected");
    check(!s100::load_s102_tiling_governance_file("/nonexistent/path/s2t_missing.ini", bad_out, bad_err) && !bad_err.empty(),
          "missing file rejected");
  }

  if (g_failures == 0) {
    std::cout << "s102_tiling_governance: ALL CHECKS PASSED\n";
    return 0;
  }
  std::cerr << "s102_tiling_governance: " << g_failures << " FAILED\n";
  return 1;
}
