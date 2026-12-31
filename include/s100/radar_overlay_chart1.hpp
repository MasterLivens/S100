#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class RocIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class RocVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class RocRadarPriority : std::uint8_t { OverRadar = 1, UnderRadar = 2 };

struct RocRadarLayerCheck {
  std::string check_id;             // Unique non-empty ID
  std::string feature_name;         // e.g. "OwnShip", "SafetyContour", "DepthArea", "RadarTrackedTarget", "AisTarget"
  std::string palette{"Day"};       // "Day" / "Dusk"
  std::string profile{"Other"};     // "DisplayBase+Lights" / "Other+HighlightInfo+ShallowWaterDangers"
  double range_scale_nm{3.0};       // > 0
  RocRadarPriority expected_priority{RocRadarPriority::OverRadar};
  RocRadarPriority observed_priority{RocRadarPriority::OverRadar};
  bool is_tracked_or_ais_target{false}; // Tracked radar / AIS targets must render OverRadar when enabled
};

struct RocChartOneSetup {
  double safety_contour_m{10.0};    // Normative: 10.0
  double shallow_contour_m{5.0};    // Normative: 5.0
  double deep_contour_m{30.0};      // Normative: 30.0
  double safety_depth_m{8.0};       // Normative: 8.0
  std::string display_category{"Other"}; // Normative: "Other"
  bool all_text_groups{true};
  bool symbolized_boundaries{true};
  bool contour_labels{true};
  bool four_shades{true};
  bool unknown_objects{true};
};

struct RocChartOnePlotCheck {
  std::string check_id;             // Unique non-empty ID
  int plot_number{1};               // >= 1 (#1 -> 1:60,000; >=2 -> 1:14,000)
  int compilation_scale_den{60000}; // > 0
  bool simplified_point_symbols{false}; // true iff plot #11 or #13
  bool accuracy_selected{false};        // true required on plot #6
};

struct RocChartOneInterrogation {
  std::string check_id;             // Unique non-empty ID
  std::string symbol_name;          // Non-empty Chart 1 symbol identifier
  std::string preslib_description;  // Required non-empty Presentation Library description
};

struct RocScenario {
  std::string scenario_name;
  bool radar_image_overlay_enabled{true};  // false -> Warning (RadarOverlayDisabled)
  bool high_radar_echo_noise{false};       // true -> Warning (HighRadarEchoNoiseScenario)
  bool validate_chart_one{true};
  RocChartOneSetup chart_one_setup;
  std::vector<RocRadarLayerCheck> radar_checks;
  std::vector<RocChartOnePlotCheck> plot_checks;
  std::vector<RocChartOneInterrogation> interrogations;
};

struct RocValidationIssue {
  RocIssueSeverity severity{RocIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct RadarOverlayChart1Report {
  RocVerdict verdict{RocVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int radar_check_count{0};
  int plot_check_count{0};
  int interrogation_count{0};
  int plot_override_count{0};
  std::vector<RocValidationIssue> issues;
};

const char* roc_verdict_name(RocVerdict v);
const char* roc_radar_priority_name(RocRadarPriority p);
RocScenario builtin_s164_radar_overlay_chart1_scenario();
RadarOverlayChart1Report evaluate_radar_overlay_chart1(const RocScenario& scenario);
bool parse_radar_overlay_chart1_ini(std::string_view text, RocScenario& out, std::string& error);
bool load_radar_overlay_chart1_file(const std::string& path, RocScenario& out, std::string& error);
std::string format_radar_overlay_chart1_summary(const RadarOverlayChart1Report& report);

}  // namespace s100
