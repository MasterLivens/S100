#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class ScdpIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class ScdpVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

struct ScdpCell {
  std::string cell_id;                 // Required non-empty, unique
  std::vector<double> contours_m;      // Available depth contours, each >= 0 and finite
};

struct ScdpIsolatedDanger {
  std::string danger_id;               // Required non-empty, unique
  std::string cell_id;                 // Must reference a loaded cell
  double depth_m{0.0};                 // Finite
  bool in_unsafe_water{false};         // True when enclosed by the displayed safety contour on the unsafe side
};

struct ScdpCase {
  std::string case_name;               // SafetyContourDisplay1..4
  std::string cell_id;
  bool safety_contour_set{true};       // false => factory default 30 m
  double selected_safety_contour_m{30.0};
  bool shallow_water_dangers{false};
  bool four_shades{false};
  bool four_shades_supported{true};
  int display_scale{52000};            // > 0
  std::string display_category{"Display Base"};
  // Optional observed values. Unset sentinel: observed_displayed_contour_m < 0 means "not supplied".
  double observed_displayed_contour_m{-1.0};
  bool observed_isolated_dangers_shown{false};
  bool observed_isolated_dangers_supplied{false};
};

struct ScdpScenario {
  std::string scenario_name;
  std::vector<ScdpCell> cells;
  std::vector<ScdpIsolatedDanger> dangers;
  std::vector<ScdpCase> cases;
};

struct ScdpCaseResult {
  std::string case_name;
  std::string cell_id;
  bool used_default_30m{false};
  double selected_safety_contour_m{0.0};
  double displayed_safety_contour_m{0.0};
  bool exact_match{false};
  bool next_deeper{false};
  bool four_shades_applied{false};
  double shallow_contour_m{0.0};
  double deep_contour_m{0.0};
  int isolated_danger_count{0};
  bool isolated_dangers_displayed{false};
};

struct ScdpValidationIssue {
  ScdpIssueSeverity severity{ScdpIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct SafetyContourDisplayReport {
  ScdpVerdict verdict{ScdpVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int case_count{0};
  int default_30m_count{0};
  int next_deeper_count{0};
  int isolated_danger_display_count{0};
  int four_shades_count{0};
  std::vector<ScdpCaseResult> results;
  std::vector<ScdpValidationIssue> issues;
};

const char* scdp_verdict_name(ScdpVerdict v);
bool resolve_displayed_safety_contour(const std::vector<double>& contours_m,
                                      double selected_m,
                                      double& displayed_m,
                                      bool& exact_match);
ScdpScenario builtin_s164_safety_contour_display_scenario();
SafetyContourDisplayReport evaluate_safety_contour_display(const ScdpScenario& scenario);
bool parse_safety_contour_display_ini(std::string_view text, ScdpScenario& out, std::string& error);
bool load_safety_contour_display_file(const std::string& path, ScdpScenario& out, std::string& error);
std::string format_safety_contour_display_summary(const SafetyContourDisplayReport& report);

}  // namespace s100
