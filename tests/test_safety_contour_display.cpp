#include "s100/safety_contour_display.hpp"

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

bool has_issue(const SafetyContourDisplayReport& rep, const std::string& code,
               ScdpIssueSeverity sev) {
  for (const auto& iss : rep.issues) {
    if (iss.code == code && iss.severity == sev) return true;
  }
  return false;
}

}  // namespace

int main() {
  {
    double displayed = 0.0;
    bool exact = false;
    check(resolve_displayed_safety_contour({0, 2, 5, 10, 20}, 15.0, displayed, exact) &&
              !exact && std::fabs(displayed - 20.0) < 1e-9,
          "15 m resolves to next deeper 20 m");
    check(resolve_displayed_safety_contour({0, 2, 5, 10, 15, 20}, 15.0, displayed, exact) &&
              exact && std::fabs(displayed - 15.0) < 1e-9,
          "15 m exact match");
    check(!resolve_displayed_safety_contour({0, 2, 5, 10}, 15.0, displayed, exact),
          "no deeper contour returns false");
  }

  {
    const ScdpScenario sc = builtin_s164_safety_contour_display_scenario();
    const SafetyContourDisplayReport rep = evaluate_safety_contour_display(sc);
    check(rep.verdict == ScdpVerdict::Warning, "builtin suite verdict is Warning");
    check(rep.invalid_count == 0, "builtin suite invalid_count == 0");
    check(rep.case_count == 8, "builtin suite has 8 cases");
    check(rep.default_30m_count == 1, "one factory default 30 m case");
    check(rep.next_deeper_count == 2, "two next-deeper cases");
    check(rep.isolated_danger_display_count >= 2, "isolated dangers displayed");
    check(rep.four_shades_count == 2, "two four-shade cases");

    const auto& d1 = rep.results[0];
    check(d1.case_name == "SafetyContourDisplay1" && d1.used_default_30m &&
              std::fabs(d1.displayed_safety_contour_m - 30.0) < 1e-9,
          "Display1 uses factory default 30 m");

    const auto& se = rep.results[1];
    check(se.cell_id == "101AA00X01SE.000" && se.exact_match &&
              std::fabs(se.displayed_safety_contour_m - 15.0) < 1e-9,
          "Display2 SE cell displays exact 15 m");
    const auto& ne = rep.results[2];
    check(ne.cell_id == "101AA00X01NE.000" && ne.next_deeper &&
              std::fabs(ne.displayed_safety_contour_m - 20.0) < 1e-9,
          "Display2 other large-scale cell displays next deeper 20 m");
    const auto& ov = rep.results[3];
    check(ov.cell_id == "101AA00X0000.000" && ov.next_deeper &&
              std::fabs(ov.displayed_safety_contour_m - 20.0) < 1e-9,
          "Display2 overview cell displays next deeper 20 m");

    const auto& i5 = rep.results[4];
    const auto& i10 = rep.results[5];
    check(i5.isolated_dangers_displayed && std::fabs(i5.displayed_safety_contour_m - 5.0) < 1e-9,
          "Display3 at 5 m shows isolated dangers");
    check(i10.isolated_dangers_displayed && std::fabs(i10.displayed_safety_contour_m - 10.0) < 1e-9,
          "Display3 at 10 m shows isolated dangers");

    const auto& f5 = rep.results[6];
    const auto& f10 = rep.results[7];
    check(f5.four_shades_applied && std::fabs(f5.shallow_contour_m - 2.0) < 1e-9 &&
              std::fabs(f5.deep_contour_m - 10.0) < 1e-9,
          "Display4 5 m four shades: shallow 2 m, deep 10 m");
    check(f10.four_shades_applied && std::fabs(f10.shallow_contour_m - 5.0) < 1e-9 &&
              std::fabs(f10.deep_contour_m - 20.0) < 1e-9,
          "Display4 10 m four shades: shallow 5 m, deep 20 m");

    check(has_issue(rep, "DefaultSafetyContour30m", ScdpIssueSeverity::Warning),
          "DefaultSafetyContour30m warning emitted");
    check(has_issue(rep, "NextDeeperContourSelected", ScdpIssueSeverity::Warning),
          "NextDeeperContourSelected warning emitted");
    check(has_issue(rep, "IsolatedDangerInUnsafeWater", ScdpIssueSeverity::Warning),
          "IsolatedDangerInUnsafeWater warning emitted");

    const std::string txt = format_safety_contour_display_summary(rep);
    check(txt.find("S-164 Safety Contour Display Report") != std::string::npos,
          "summary header present");
  }

  {
    ScdpScenario sc = builtin_s164_safety_contour_display_scenario();
    sc.cells[2].contours_m = {0.0, 2.0, 5.0, 10.0};
    sc.cases[2].selected_safety_contour_m = 15.0;
    const auto rep = evaluate_safety_contour_display(sc);
    check(rep.verdict == ScdpVerdict::Invalid, "missing next deeper yields Invalid");
    check(has_issue(rep, "NoNextDeeperContour", ScdpIssueSeverity::Invalid),
          "NoNextDeeperContour emitted");
  }

  {
    ScdpScenario sc = builtin_s164_safety_contour_display_scenario();
    sc.cases[1].observed_displayed_contour_m = 10.0;  // selected 15
    const auto rep = evaluate_safety_contour_display(sc);
    check(rep.verdict == ScdpVerdict::Invalid, "shallower observed contour yields Invalid");
    check(has_issue(rep, "ShallowerContourViolation", ScdpIssueSeverity::Invalid),
          "ShallowerContourViolation emitted");
  }

  {
    ScdpScenario sc;
    const auto rep = evaluate_safety_contour_display(sc);
    check(rep.verdict == ScdpVerdict::Invalid, "empty scenario yields Invalid");
    check(has_issue(rep, "InvalidScenarioConfig", ScdpIssueSeverity::Invalid),
          "InvalidScenarioConfig emitted");
  }

  {
    const std::string ini =
        "\xEF\xBB\xBF"
        "# S-164 §3.3.4\n"
        "[scenario]\n"
        "scenario_name = INI Safety Contour Display\n"
        "\n[cell]\n"
        "cell_id = 101AA00X0000.000\n"
        "contours = 0,2,5,10,20,30,50\n"
        "\n[cell]\n"
        "cell_id = 101AA00X01SE.000\n"
        "contours = 0,2,5,10,15,20\n"
        "\n[case]\n"
        "case_name = SafetyContourDisplay1\n"
        "cell_id = 101AA00X0000.000\n"
        "safety_contour_set = false\n"
        "display_scale = 52000\n"
        "display_category = Display Base\n"
        "\n[case]\n"
        "case_name = SafetyContourDisplay2\n"
        "cell_id = 101AA00X01SE.000\n"
        "safety_contour_set = true\n"
        "selected_safety_contour_m = 15\n"
        "display_scale = 22000\n";

    const auto tmp_path =
        std::filesystem::temp_directory_path() / "s164_safety_contour_display_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini;
    }
    ScdpScenario loaded;
    std::string err;
    check(load_safety_contour_display_file(tmp_path.string(), loaded, err),
          "load_safety_contour_display_file succeeds");
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    const auto rep = evaluate_safety_contour_display(loaded);
    check(rep.case_count == 2, "loaded INI has 2 cases");
    check(rep.results.size() == 2 && rep.results[0].used_default_30m &&
              std::fabs(rep.results[0].displayed_safety_contour_m - 30.0) < 1e-9,
          "loaded INI default 30 m");
    check(rep.results.size() == 2 && rep.results[1].exact_match &&
              std::fabs(rep.results[1].displayed_safety_contour_m - 15.0) < 1e-9,
          "loaded INI exact 15 m");

    ScdpScenario bad;
    std::string bad_err;
    check(!parse_safety_contour_display_ini("[bogus]\na=1\n", bad, bad_err) && !bad_err.empty(),
          "unknown INI section rejected");
  }

  if (g_failures > 0) {
    std::cerr << "s164_safety_contour_display: " << g_failures << " FAILED\n";
    return 1;
  }
  std::cout << "s164_safety_contour_display: ALL CHECKS PASSED\n";
  return 0;
}
