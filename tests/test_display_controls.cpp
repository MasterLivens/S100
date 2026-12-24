#include "s100/display_controls.hpp"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::cerr << "CHECK failed at " << __FILE__ << ":" << __LINE__ << ": " \
                << #cond << "\n";                                            \
      std::exit(1);                                                          \
    }                                                                        \
  } while (0)

namespace {

s100::DisplayControlsScenario make_base_scenario() {
  s100::DisplayControlsScenario sc;
  sc.display_id = "ECDIS-BRIDGE-01";
  sc.lighting = s100::BridgeLighting::BrightSunlight;
  sc.colour_table = s100::DisplayColourTable::Day;
  sc.control_mode = s100::DisplayControlMode::SingleBrilliance;
  sc.red_steps = 256;
  sc.green_steps = 256;
  sc.blue_steps = 256;

  s100::DisplayControlChannelSpec ch;
  ch.kind = s100::DisplayControlChannelKind::Brilliance;
  ch.current_pct = 100.0;
  ch.calibrated_pct = 100.0;
  ch.calibration_mark_present = true;
  ch.can_return_to_calibrated = true;
  sc.controls.push_back(ch);

  sc.blkadj.control_adjusted = false;
  sc.blkadj.switched_to_night = false;
  sc.blkadj.blkadj_displayed = false;
  sc.blkadj.blkadj_callable_on_demand = true;
  sc.blkadj.inner_square_visible = true;
  sc.blkadj.inner_square_clearly_visible = false;
  return sc;
}

}  // namespace

int main() {
  // 1) All 4 BridgeLighting x 3 DisplayColourTable matrix + night Day-dimming check.
  {
    const s100::BridgeLighting lights[] = {
        s100::BridgeLighting::BrightSunlight,
        s100::BridgeLighting::GeneralDaylight,
        s100::BridgeLighting::Twilight,
        s100::BridgeLighting::NightDarkenedBridge,
    };
    const s100::DisplayColourTable tables[] = {
        s100::DisplayColourTable::Day,
        s100::DisplayColourTable::Dusk,
        s100::DisplayColourTable::Night,
    };
    const bool expected[4][3] = {
        {true,  false, false},  // BrightSunlight: Day only
        {true,  true,  false},  // GeneralDaylight: Day or Dusk
        {false, true,  false},  // Twilight: Dusk only
        {false, false, true},   // NightDarkenedBridge: Night only
    };
    for (int li = 0; li < 4; ++li) {
      for (int ti = 0; ti < 3; ++ti) {
        auto sc = make_base_scenario();
        sc.lighting = lights[li];
        sc.colour_table = tables[ti];
        s100::DisplayControlsReport rep;
        std::string err;
        CHECK(s100::evaluate_display_controls(sc, &rep, &err));
        CHECK(rep.lighting_table_ok == expected[li][ti]);
        CHECK(!rep.improper_day_dimming_at_night);
        if (expected[li][ti]) {
          CHECK(rep.verdict == s100::DisplayControlsVerdict::Pass);
          CHECK(rep.overall_pass);
        } else {
          CHECK(rep.verdict == s100::DisplayControlsVerdict::Fail);
          CHECK(!rep.overall_pass);
        }
      }
    }

    // NightDarkenedBridge + Day + dimmed channel => improper_day_dimming_at_night = true.
    auto sc = make_base_scenario();
    sc.lighting = s100::BridgeLighting::NightDarkenedBridge;
    sc.colour_table = s100::DisplayColourTable::Day;
    sc.controls[0].current_pct = 35.0;
    sc.controls[0].calibrated_pct = 100.0;
    s100::DisplayControlsReport rep;
    CHECK(s100::evaluate_display_controls(sc, &rep));
    CHECK(!rep.lighting_table_ok);
    CHECK(rep.improper_day_dimming_at_night);
    CHECK(rep.uncalibrated_warning);
    CHECK(rep.verdict == s100::DisplayControlsVerdict::Fail);
    CHECK(!rep.overall_pass);
  }

  // 2) Calibration mark/return infra, PassWithWarning on deviation, reset_to_calibrated -> Pass.
  {
    // Missing calibration mark fails hard gate.
    auto sc_no_mark = make_base_scenario();
    sc_no_mark.controls[0].calibration_mark_present = false;
    s100::DisplayControlsReport rep;
    CHECK(s100::evaluate_display_controls(sc_no_mark, &rep));
    CHECK(!rep.controls_infra_ok);
    CHECK(!rep.channel_results[0].infra_ok);
    CHECK(rep.verdict == s100::DisplayControlsVerdict::Fail);

    // Cannot return to calibrated fails hard gate.
    auto sc_no_ret = make_base_scenario();
    sc_no_ret.controls[0].can_return_to_calibrated = false;
    CHECK(s100::evaluate_display_controls(sc_no_ret, &rep));
    CHECK(!rep.controls_infra_ok);
    CHECK(rep.verdict == s100::DisplayControlsVerdict::Fail);

    // ContrastAndBrightness mode: valid dual channels, one deviated -> PassWithWarning, then reset -> Pass.
    auto sc_dual = make_base_scenario();
    sc_dual.control_mode = s100::DisplayControlMode::ContrastAndBrightness;
    sc_dual.controls.clear();
    sc_dual.controls.push_back(
        {s100::DisplayControlChannelKind::Contrast, 80.0, 80.0, true, true});
    sc_dual.controls.push_back(
        {s100::DisplayControlChannelKind::Brightness, 65.0, 75.0, true, true});
    CHECK(s100::evaluate_display_controls(sc_dual, &rep));
    CHECK(rep.controls_infra_ok);
    CHECK(rep.uncalibrated_warning);
    CHECK(rep.uncalibrated_warning_text ==
          "Uncalibrated display settings may adversely affect visibility of chart information");
    CHECK(rep.overall_pass);
    CHECK(rep.verdict == s100::DisplayControlsVerdict::PassWithWarning);
    CHECK(std::fabs(rep.channel_results[1].delta_pct - (-10.0)) < 1e-6);
    CHECK(rep.channel_results[1].is_uncalibrated);

    // Reset to calibrated clears warning and restores Pass.
    s100::reset_to_calibrated(&sc_dual);
    CHECK(std::fabs(sc_dual.controls[1].current_pct - 75.0) < 1e-6);
    CHECK(s100::evaluate_display_controls(sc_dual, &rep));
    CHECK(!rep.uncalibrated_warning);
    CHECK(rep.uncalibrated_warning_text.empty());
    CHECK(rep.overall_pass);
    CHECK(rep.verdict == s100::DisplayControlsVerdict::Pass);

    // Mode mismatch (ContrastAndBrightness missing Brightness) fails infra.
    sc_dual.controls.pop_back();
    CHECK(s100::evaluate_display_controls(sc_dual, &rep));
    CHECK(!rep.controls_infra_ok);
    CHECK(rep.verdict == s100::DisplayControlsVerdict::Fail);
  }

  // 3) BLKADJ01 triggers, on-demand capability, black cutoff risk, and 3 LCD guidance branches.
  {
    s100::DisplayControlsReport rep;

    // control_adjusted without blkadj_displayed -> fail
    auto sc1 = make_base_scenario();
    sc1.blkadj.control_adjusted = true;
    sc1.blkadj.blkadj_displayed = false;
    CHECK(s100::evaluate_display_controls(sc1, &rep));
    CHECK(rep.blkadj_required);
    CHECK(!rep.blkadj_trigger_ok);
    CHECK(rep.verdict == s100::DisplayControlsVerdict::Fail);

    // switched_to_night without blkadj_displayed -> fail
    auto sc2 = make_base_scenario();
    sc2.lighting = s100::BridgeLighting::NightDarkenedBridge;
    sc2.colour_table = s100::DisplayColourTable::Night;
    sc2.blkadj.switched_to_night = true;
    sc2.blkadj.blkadj_displayed = false;
    CHECK(s100::evaluate_display_controls(sc2, &rep));
    CHECK(rep.blkadj_required);
    CHECK(!rep.blkadj_trigger_ok);
    CHECK(rep.verdict == s100::DisplayControlsVerdict::Fail);

    // switched_to_night with blkadj_displayed -> pass + proper black level guidance
    sc2.blkadj.blkadj_displayed = true;
    CHECK(s100::evaluate_display_controls(sc2, &rep));
    CHECK(rep.blkadj_required);
    CHECK(rep.blkadj_trigger_ok);
    CHECK(rep.black_level_ok);
    CHECK(!rep.black_cutoff_risk);
    CHECK(rep.lcd_adjustment_guidance == "Black level properly set");
    CHECK(rep.verdict == s100::DisplayControlsVerdict::Pass);

    // Not callable on demand -> fail
    auto sc3 = make_base_scenario();
    sc3.blkadj.blkadj_callable_on_demand = false;
    CHECK(s100::evaluate_display_controls(sc3, &rep));
    CHECK(!rep.blkadj_callable_on_demand);
    CHECK(rep.verdict == s100::DisplayControlsVerdict::Fail);

    // inner_square_visible == false -> black_cutoff_risk & fail & branch 1 guidance
    auto sc4 = make_base_scenario();
    sc4.blkadj.inner_square_visible = false;
    sc4.blkadj.inner_square_clearly_visible = false;
    CHECK(s100::evaluate_display_controls(sc4, &rep));
    CHECK(rep.black_cutoff_risk);
    CHECK(!rep.black_level_ok);
    CHECK(rep.lcd_adjustment_guidance ==
          "Turn up brilliance until inner square just appears (or switch colour table)");
    CHECK(rep.verdict == s100::DisplayControlsVerdict::Fail);

    // inner_square_clearly_visible == true -> pass & branch 2 guidance
    auto sc5 = make_base_scenario();
    sc5.blkadj.inner_square_visible = true;
    sc5.blkadj.inner_square_clearly_visible = true;
    CHECK(s100::evaluate_display_controls(sc5, &rep));
    CHECK(!rep.black_cutoff_risk);
    CHECK(rep.black_level_ok);
    CHECK(rep.lcd_adjustment_guidance ==
          "Turn down until inner square disappears, then turn up until just visible");
    CHECK(rep.verdict == s100::DisplayControlsVerdict::Pass);
  }

  // 4) RGB 256-step capability gate.
  {
    s100::DisplayControlsReport rep;
    auto sc = make_base_scenario();
    sc.red_steps = 256;
    sc.green_steps = 256;
    sc.blue_steps = 256;
    CHECK(s100::evaluate_display_controls(sc, &rep));
    CHECK(rep.rgb_capability_ok);
    CHECK(rep.verdict == s100::DisplayControlsVerdict::Pass);

    for (int ch = 0; ch < 3; ++ch) {
      auto sc_fail = make_base_scenario();
      if (ch == 0) sc_fail.red_steps = 255;
      if (ch == 1) sc_fail.green_steps = 255;
      if (ch == 2) sc_fail.blue_steps = 255;
      CHECK(s100::evaluate_display_controls(sc_fail, &rep));
      CHECK(!rep.rgb_capability_ok);
      CHECK(rep.verdict == s100::DisplayControlsVerdict::Fail);
    }
  }

  // 5) INI parsing (valid UTF-8 BOM + malformed rejections) and deterministic text report.
  {
    const std::string ini =
        "\xEF\xBB\xBF"
        "# S-98 display controls demo\n"
        "[display]\n"
        "display_id = BRIDGE-LCD-01\n"
        "lighting = twilight\n"
        "colour_table = dusk\n"
        "control_mode = single_brilliance\n"
        "red_steps = 256\n"
        "green_steps = 256\n"
        "blue_steps = 256\n"
        "\n"
        "[control]\n"
        "name = brilliance\n"
        "current_pct = 72.5\n"
        "calibrated_pct = 80.0\n"
        "calibration_mark_present = true\n"
        "can_return_to_calibrated = true\n"
        "\n"
        "[blkadj]\n"
        "control_adjusted = true\n"
        "switched_to_night = false\n"
        "blkadj_displayed = true\n"
        "blkadj_callable_on_demand = true\n"
        "inner_square_visible = true\n"
        "inner_square_clearly_visible = false\n";

    s100::DisplayControlsScenario sc;
    std::string err;
    CHECK(s100::parse_display_controls_spec_text(ini, &sc, &err));
    s100::DisplayControlsReport rep;
    CHECK(s100::evaluate_display_controls(sc, &rep, &err));
    CHECK(rep.verdict == s100::DisplayControlsVerdict::PassWithWarning);
    CHECK(rep.overall_pass);

    const std::string t1 = s100::format_display_controls_text(rep);
    const std::string t2 = s100::format_display_controls_text(rep);
    CHECK(t1 == t2);
    CHECK(t1.find("display_id=BRIDGE-LCD-01") != std::string::npos);
    CHECK(t1.find("verdict=PASS_WITH_WARNING") != std::string::npos);
    CHECK(t1.find("rgb_steps=256/256/256") != std::string::npos);
    CHECK(t1.find("Uncalibrated display settings may adversely affect visibility of chart information") !=
          std::string::npos);

    // File load check
    const auto tmp_path = std::filesystem::temp_directory_path() / "s100_dc_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini;
    }
    s100::DisplayControlsScenario sc_file;
    CHECK(s100::load_display_controls_spec_file(tmp_path, &sc_file, &err));
    std::filesystem::remove(tmp_path);

    // Malformed INI cases must fail cleanly
    s100::DisplayControlsScenario bad;
    CHECK(!s100::parse_display_controls_spec_text("[unknown]\na=1\n", &bad, &err));
    CHECK(!s100::parse_display_controls_spec_text(
        "[display]\nlighting=bad_light\n[control]\nname=brilliance\n", &bad, &err));
    CHECK(!s100::parse_display_controls_spec_text(
        "[display]\nred_steps=0\n[control]\nname=brilliance\n", &bad, &err));
    CHECK(!s100::parse_display_controls_spec_text(
        "[display]\ndisplay_id=X\n[control]\nname=brilliance\ncurrent_pct=105\n", &bad, &err));
    CHECK(!s100::parse_display_controls_spec_text(
        "[display]\ndisplay_id=X\n", &bad, &err));
    CHECK(!s100::load_display_controls_spec_file(
        std::filesystem::temp_directory_path() / "s100_dc_missing_999.ini", &bad, &err));
  }

  std::cout << "s100_display_controls: ALL CHECKS PASSED\n";
  return 0;
}
