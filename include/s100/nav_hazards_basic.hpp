#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class NhbIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class NhbVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class NhbMode : std::uint8_t { RoutePlan = 1, Monitoring = 2 };
enum class NhbHazardClass : std::uint8_t { DepthDependent = 1, AlwaysHazardous = 2 };
enum class NhbPresentationAlt : std::uint8_t { Alternative1 = 1, Alternative2 = 2 };

struct NhbHazardCheck {
  std::string check_id;              // Unique non-empty ID
  std::string feature_name;          // e.g. "UnderwaterRock", "Wreck", "OffshorePlatform", "Obstruction"
  NhbMode mode{NhbMode::RoutePlan};  // RoutePlan (§5.1) or Monitoring (§5.3)
  NhbHazardClass hazard_class{NhbHazardClass::DepthDependent};
  double safety_contour_m{10.0};     // >= 0
  double hazard_depth_m{8.0};        // Ignored when depth_unknown == true or AlwaysHazardous
  bool depth_unknown{false};         // DepthDependent + unknown -> conservatively hazardous + Warning
  double distance_nm{0.05};          // >= 0
  double user_threshold_nm{0.1};     // > 0 (e.g. 0.1 NM)
  bool in_lookahead_corridor{true};  // Effective when mode == Monitoring
  bool observed_indicated{true};     // Must match computed expected_indicated
  bool wholly_in_unsafe_water{false};
  bool alt2_isolated_danger_highlight{false}; // Valid only under Alternative2 && wholly_in_unsafe_water
};

struct NhbSweepStep {
  std::string step_id;               // Unique non-empty ID
  NhbMode mode{NhbMode::RoutePlan};
  double safety_contour_m{0.0};      // >= 0 (15 normative steps: 0,2,4,5,6,8,9,10,11,16,21,31,42,50,51)
  int depth_hazard_count{0};         // >= 0; must be monotonically non-decreasing with safety_contour_m
};

struct NhbScenario {
  std::string scenario_name;
  std::string dataset_id{"101AA00NAVHZ.000"};
  NhbPresentationAlt presentation_alt{NhbPresentationAlt::Alternative1};
  std::vector<NhbHazardCheck> hazard_checks;
  std::vector<NhbSweepStep> sweep_steps;
};

struct NhbValidationIssue {
  NhbIssueSeverity severity{NhbIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct NavHazardsBasicReport {
  NhbVerdict verdict{NhbVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  std::string dataset_id;
  NhbPresentationAlt presentation_alt{NhbPresentationAlt::Alternative1};
  int hazard_check_count{0};
  int route_plan_count{0};
  int monitoring_count{0};
  int sweep_step_count{0};
  int expected_indicated_count{0};
  std::vector<NhbValidationIssue> issues;
};

const char* nhb_verdict_name(NhbVerdict v);
const char* nhb_mode_name(NhbMode m);
const char* nhb_hazard_class_name(NhbHazardClass c);
const char* nhb_presentation_alt_name(NhbPresentationAlt a);
NhbScenario builtin_s164_nav_hazards_basic_scenario();
NavHazardsBasicReport evaluate_nav_hazards_basic(const NhbScenario& scenario);
bool parse_nav_hazards_basic_ini(std::string_view text, NhbScenario& out, std::string& error);
bool load_nav_hazards_basic_file(const std::string& path, NhbScenario& out, std::string& error);
std::string format_nav_hazards_basic_summary(const NavHazardsBasicReport& report);

}  // namespace s100
