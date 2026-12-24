#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace s100 {

enum class BridgeLighting : std::uint8_t {
  BrightSunlight = 1,
  GeneralDaylight = 2,
  Twilight = 3,
  NightDarkenedBridge = 4
};

enum class DisplayColourTable : std::uint8_t {
  Day = 1,
  Dusk = 2,
  Night = 3
};

enum class DisplayControlMode : std::uint8_t {
  SingleBrilliance = 1,       // LCD single mariner brilliance control
  ContrastAndBrightness = 2   // Separate contrast & brightness controls
};

enum class DisplayControlChannelKind : std::uint8_t {
  Brilliance = 1,
  Contrast = 2,
  Brightness = 3
};

enum class DisplayControlsVerdict : std::uint8_t {
  Pass = 1,
  PassWithWarning = 2,        // All hard gates pass, but uncalibrated_warning == true
  Fail = 3
};

struct DisplayControlChannelSpec {
  DisplayControlChannelKind kind{DisplayControlChannelKind::Brilliance};
  double current_pct{100.0};        // [0.0, 100.0]
  double calibrated_pct{100.0};     // [0.0, 100.0]
  bool calibration_mark_present{true};
  bool can_return_to_calibrated{true};
};

struct BlkadjEventSpec {
  bool control_adjusted{false};
  bool switched_to_night{false};
  bool blkadj_displayed{false};
  bool blkadj_callable_on_demand{true};
  bool inner_square_visible{true};
  bool inner_square_clearly_visible{false};
};

struct DisplayControlsScenario {
  std::string display_id;
  BridgeLighting lighting{BridgeLighting::BrightSunlight};
  DisplayColourTable colour_table{DisplayColourTable::Day};
  DisplayControlMode control_mode{DisplayControlMode::SingleBrilliance};
  int red_steps{256};
  int green_steps{256};
  int blue_steps{256};
  std::vector<DisplayControlChannelSpec> controls;
  BlkadjEventSpec blkadj;
};

struct DisplayControlChannelResult {
  DisplayControlChannelSpec spec;
  double delta_pct{0.0};            // current_pct - calibrated_pct
  bool is_uncalibrated{false};      // |delta_pct| > 1e-6
  bool infra_ok{true};              // calibration_mark_present && can_return_to_calibrated
};

struct DisplayControlsReport {
  std::string display_id;
  BridgeLighting lighting{BridgeLighting::BrightSunlight};
  DisplayColourTable colour_table{DisplayColourTable::Day};
  DisplayControlMode control_mode{DisplayControlMode::SingleBrilliance};
  int red_steps{0};
  int green_steps{0};
  int blue_steps{0};
  bool lighting_table_ok{false};
  bool improper_day_dimming_at_night{false};
  bool controls_infra_ok{false};
  bool uncalibrated_warning{false};
  std::string uncalibrated_warning_text;
  bool blkadj_required{false};
  bool blkadj_trigger_ok{false};
  bool blkadj_callable_on_demand{false};
  bool black_cutoff_risk{false};
  bool black_level_ok{false};
  std::string lcd_adjustment_guidance;
  bool rgb_capability_ok{false};
  bool overall_pass{false};         // True for Pass or PassWithWarning
  DisplayControlsVerdict verdict{DisplayControlsVerdict::Fail};
  std::vector<DisplayControlChannelResult> channel_results;
};

// Resets every control channel in scenario to its calibrated_pct (S-98 §19.3.2).
void reset_to_calibrated(DisplayControlsScenario* scenario);

// Evaluates S-98 §19.3.1–§19.3.5 & §19.6.4 display controls compliance.
bool evaluate_display_controls(const DisplayControlsScenario& scenario,
                               DisplayControlsReport* out,
                               std::string* error = nullptr);

// Zero-dependency UTF-8 INI loader for [display], [control], [blkadj].
bool parse_display_controls_spec_text(const std::string& text,
                                      DisplayControlsScenario* out,
                                      std::string* error = nullptr);
bool load_display_controls_spec_file(const std::filesystem::path& path,
                                     DisplayControlsScenario* out,
                                     std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-display-controls & CTest.
std::string format_display_controls_text(const DisplayControlsReport& report);

}  // namespace s100
