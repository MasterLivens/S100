#include "s100/mariner_selections.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

using namespace s100;

namespace {

int g_failures = 0;

void check(bool cond, const char* msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << "\n";
    ++g_failures;
  }
}

bool has_issue(const MarinerSelectionsReport& rep, const std::string& code,
               MsIssueSeverity sev) {
  for (const auto& iss : rep.issues) {
    if (iss.code == code && iss.severity == sev) return true;
  }
  return false;
}

const MsEntryResult* find_entry(const MarinerSelectionsReport& rep, const std::string& id) {
  for (const auto& r : rep.results) {
    if (r.entry_id == id) return &r;
  }
  return nullptr;
}

}  // namespace

int main() {
  // 1. Orthogonality of point symbol vs boundary style selection
  check(resolve_expected_mariner_mode(MsFeatureKind::PointSymbol, false, MsBoundaryStyle::Plain) ==
            MsPortrayalMode::PaperChartPoint,
        "PointSymbol simplified=false ignores Plain boundary style");
  check(resolve_expected_mariner_mode(MsFeatureKind::PointSymbol, true, MsBoundaryStyle::Symbolized) ==
            MsPortrayalMode::SimplifiedPoint,
        "PointSymbol simplified=true ignores Symbolized boundary style");
  check(resolve_expected_mariner_mode(MsFeatureKind::AreaBoundary, true, MsBoundaryStyle::Plain) ==
            MsPortrayalMode::PlainBoundary,
        "AreaBoundary Plain ignores simplified_points=true");
  check(resolve_expected_mariner_mode(MsFeatureKind::AreaBoundary, true, MsBoundaryStyle::Symbolized) ==
            MsPortrayalMode::SymbolizedBoundary,
        "AreaBoundary Symbolized ignores simplified_points=true");

  // 2. Built-in S-164 §3.3.1 & §3.3.2 reference suite
  {
    const MsScenario sc = builtin_s164_mariner_selections_scenario();
    const MarinerSelectionsReport rep = evaluate_mariner_selections(sc);
    check(rep.verdict == MsVerdict::Warning, "builtin suite verdict is Warning");
    check(rep.invalid_count == 0, "builtin suite invalid_count == 0");
    check(rep.entry_count == 8, "builtin suite has 8 inspection entries across 4 cases");
    check(rep.point_entry_count == 2, "2 point symbol entries");
    check(rep.boundary_entry_count == 6, "6 area boundary entries");
    check(rep.simplified_point_count == 1, "1 simplified point entry");
    check(rep.plain_boundary_count == 3, "3 plain boundary entries");
    check(rep.mismatch_count == 0, "0 selection mode mismatches");

    const auto* pt_f = find_entry(rep, "MS_PT_FALSE");
    const auto* pt_t = find_entry(rep, "MS_PT_TRUE");
    const auto* pb_1 = find_entry(rep, "MS_PB_1");
    const auto* sb_1 = find_entry(rep, "MS_SB_1");
    check(pt_f && pt_f->expected_mode == MsPortrayalMode::PaperChartPoint && pt_f->matched &&
              pt_f->display_scale == 10000 && std::fabs(pt_f->lat_deg + 32.621333) < 1e-6,
          "SimplifiedSymbolsFalse resolves PaperChartPoint at 1:10000");
    check(pt_t && pt_t->expected_mode == MsPortrayalMode::SimplifiedPoint && pt_t->matched,
          "SimplifiedSymbolsTrue resolves SimplifiedPoint");
    check(pb_1 && pb_1->expected_mode == MsPortrayalMode::PlainBoundary && pb_1->matched &&
              pb_1->display_scale == 5000 && pb_1->all_text_groups_selected,
          "PlainBoundaries resolves PlainBoundary at 1:5000 with all text groups");
    check(sb_1 && sb_1->expected_mode == MsPortrayalMode::SymbolizedBoundary && sb_1->matched &&
              sb_1->display_scale == 5000,
          "Symbolisedboundaries resolves SymbolizedBoundary at 1:5000");

    check(has_issue(rep, "SimplifiedPointsActive", MsIssueSeverity::Warning),
          "SimplifiedPointsActive warning emitted");
    check(has_issue(rep, "PlainBoundariesActive", MsIssueSeverity::Warning),
          "PlainBoundariesActive warning emitted");
    check(has_issue(rep, "TextGroupsAllSelected", MsIssueSeverity::Warning),
          "TextGroupsAllSelected warning emitted");

    const std::string txt = format_mariner_selections_summary(rep);
    check(txt.find("S-164 Mariner Selections Report") != std::string::npos,
          "summary header present");
  }

  // 3. Pure Valid case (paper chart points + symbolized boundaries, no all-text warning)
  {
    MsScenario sc;
    sc.scenario_name = "Valid Baseline";
    sc.entries.push_back({"V1", "SimplifiedSymbolsFalse", "101AA00X0001.000",
                          MsFeatureKind::PointSymbol, -32.621333, 61.350000, 10000,
                          false, MsBoundaryStyle::Symbolized, false, MsPortrayalMode::PaperChartPoint});
    sc.entries.push_back({"V2", "Symbolisedboundaries", "101AA00X0001.000",
                          MsFeatureKind::AreaBoundary, -32.615000, 61.347333, 5000,
                          false, MsBoundaryStyle::Symbolized, false, MsPortrayalMode::SymbolizedBoundary});
    const auto rep = evaluate_mariner_selections(sc);
    check(rep.verdict == MsVerdict::Valid, "paper+symbolized baseline yields Valid");
    check(rep.invalid_count == 0 && rep.warning_count == 0, "0 invalid and 0 warning");
  }

  // 4. Negative cases: InvalidBoundaryStyle & SelectionModeMismatch
  {
    MsScenario sc = builtin_s164_mariner_selections_scenario();
    sc.entries[0].observed_mode = MsPortrayalMode::SimplifiedPoint; // expects PaperChartPoint
    sc.entries[2].boundary_style = MsBoundaryStyle::Conflicting;
    const auto rep = evaluate_mariner_selections(sc);
    check(rep.verdict == MsVerdict::Invalid, "mismatch + conflicting yields Invalid");
    check(has_issue(rep, "SelectionModeMismatch", MsIssueSeverity::Invalid),
          "SelectionModeMismatch emitted");
    check(has_issue(rep, "InvalidBoundaryStyle", MsIssueSeverity::Invalid),
          "InvalidBoundaryStyle emitted");
    check(rep.mismatch_count == 1, "mismatch_count == 1");
  }

  // 5. Negative cases: InvalidScenarioConfig & InvalidInspectionEntry
  {
    MsScenario sc;
    sc.safety_contour_m = -2.0;
    const auto rep = evaluate_mariner_selections(sc);
    check(rep.verdict == MsVerdict::Invalid, "empty entries yields Invalid");
    check(has_issue(rep, "InvalidScenarioConfig", MsIssueSeverity::Invalid),
          "InvalidScenarioConfig emitted");
  }
  {
    MsScenario sc = builtin_s164_mariner_selections_scenario();
    sc.entries[0].lat_deg = 99.0;
    sc.entries[1].entry_id = sc.entries[0].entry_id;
    const auto rep = evaluate_mariner_selections(sc);
    check(has_issue(rep, "InvalidInspectionEntry", MsIssueSeverity::Invalid),
          "InvalidInspectionEntry emitted for bad lat / duplicate id");
  }

  // 6. UTF-8 INI parse & file load using std::filesystem::temp_directory_path()
  {
    const std::string ini =
        "\xEF\xBB\xBF"
        "# S-164 §3.3.1-§3.3.2 Mariner Selections INI\n"
        "[scenario]\n"
        "scenario_name = INI Mariner Selections\n"
        "display_category = Other\n"
        "safety_contour_m = 10.0\n"
        "safety_depth_m = 10.0\n"
        "\n[entry]\n"
        "entry_id = E1\ncase_name = SimplifiedSymbolsTrue\ncell_id = 101AA00X0001.000\n"
        "feature_kind = PointSymbol\nlat = -32.621333\nlon = 61.350000\ndisplay_scale = 10000\n"
        "simplified_points = true\nboundary_style = Symbolized\nall_text_groups_selected = false\n"
        "\n[entry]\n"
        "entry_id = E2\ncase_name = PlainBoundaries\ncell_id = 101AA00X0001.000\n"
        "feature_kind = AreaBoundary\nlat = -32.615000\nlon = 61.347333\ndisplay_scale = 5000\n"
        "simplified_points = false\nboundary_style = Plain\nall_text_groups_selected = true\n";

    const auto tmp_path =
        std::filesystem::temp_directory_path() / "s164_mariner_selections_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini;
    }
    MsScenario loaded;
    std::string err;
    check(load_mariner_selections_file(tmp_path.string(), loaded, err),
          "load_mariner_selections_file succeeds");
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    const auto rep = evaluate_mariner_selections(loaded);
    check(rep.verdict == MsVerdict::Warning, "loaded INI yields Warning");
    check(rep.entry_count == 2 && rep.mismatch_count == 0, "loaded INI has 2 matched entries");

    MsScenario bad;
    std::string bad_err;
    check(!parse_mariner_selections_ini("[bogus]\na=1\n", bad, bad_err) && !bad_err.empty(),
          "unknown INI section rejected");
  }

  if (g_failures > 0) {
    std::cerr << "s164_mariner_selections: " << g_failures << " FAILED\n";
    return 1;
  }
  std::cout << "s164_mariner_selections: ALL CHECKS PASSED\n";
  return 0;
}
