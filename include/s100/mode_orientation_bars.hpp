#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class MobIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class MobVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

enum class MobOrientation : std::uint8_t {
  NorthUp = 1,
  CourseUp = 2,
  HeadUp = 3
};

enum class MobMotionMode : std::uint8_t {
  RelativeMotion = 1,
  TrueMotion = 2
};

enum class MobBarKind : std::uint8_t {
  None = 0,
  ScaleBar = 1,    // display_scale_den < 80000
  LatitudeBar = 2  // display_scale_den > 80000
};

struct MobCase {
  std::string case_id;          // Required non-empty, unique
  std::string case_name;        // ModeOrientation1..3, NoDataAvailable, NonNorthUp, ScaleBar, LatitudeBar
  MobOrientation orientation{MobOrientation::NorthUp};
  MobMotionMode motion_mode{MobMotionMode::TrueMotion};
  int display_scale_den{25000}; // > 0
  double own_lat_deg{0.0};
  double own_lon_deg{0.0};
  bool enc_available{true};
  bool no_enc_indication_shown{false};
  bool north_arrow_top_left{true};
  bool north_arrow_overlaps_bar{false};
  bool north_arrow_realigned_true_north{true};
  bool true_motion_auto_reset_supported{true};
  double true_motion_reset_margin_pct{20.0}; // > 0 when TrueMotion
  bool manual_area_adjust_supported{true};
  double turn_rate_deg_s{0.0};  // [0, 20] for NonNorthUp
  double reorient_hz{0.0};      // <= 2.0 Hz (0 = fixed)
  bool text_legible{true};
  MobBarKind observed_bar{MobBarKind::None}; // None => auto-resolved by scale
  double bar_left_margin_mm{3.0};            // Must be in [2.0, 4.0]
};

struct MobScenario {
  std::string scenario_name;
  std::vector<MobCase> cases;
};

struct MobCaseResult {
  std::string case_id;
  std::string case_name;
  MobOrientation orientation{MobOrientation::NorthUp};
  MobMotionMode motion_mode{MobMotionMode::TrueMotion};
  int display_scale_den{0};
  MobBarKind expected_bar{MobBarKind::ScaleBar};
  MobBarKind effective_bar{MobBarKind::ScaleBar};
  double bar_left_margin_mm{0.0};
  bool no_enc_warning{false};
  bool non_north_up{false};
  bool at_80k_boundary{false};
};

struct MobValidationIssue {
  MobIssueSeverity severity{MobIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct ModeOrientationBarsReport {
  MobVerdict verdict{MobVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int case_count{0};
  int scale_bar_count{0};
  int latitude_bar_count{0};
  int no_enc_case_count{0};
  int non_north_up_count{0};
  std::vector<MobCaseResult> results;
  std::vector<MobValidationIssue> issues;
};

const char* mob_verdict_name(MobVerdict v);
const char* mob_orientation_name(MobOrientation o);
const char* mob_motion_mode_name(MobMotionMode m);
const char* mob_bar_kind_name(MobBarKind b);

MobBarKind resolve_expected_mob_bar(int display_scale_den);
MobScenario builtin_s164_mode_orientation_bars_scenario();
ModeOrientationBarsReport evaluate_mode_orientation_bars(const MobScenario& scenario);
bool parse_mode_orientation_bars_ini(std::string_view text, MobScenario& out, std::string& error);
bool load_mode_orientation_bars_file(const std::string& path, MobScenario& out, std::string& error);
std::string format_mode_orientation_bars_summary(const ModeOrientationBarsReport& report);

}  // namespace s100
