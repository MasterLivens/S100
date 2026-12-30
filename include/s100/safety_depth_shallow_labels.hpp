#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class SdlIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class SdlVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

enum class SdlSoundingState : std::uint8_t {
  Unspecified = 0,
  Suppressed = 1,
  Normal = 2,
  Emphasised = 3
};

struct SdlCase {
  std::string case_id;            // Required non-empty, unique
  std::string case_name;          // e.g. "SafetyDepth_10_30", "ShallowPattern_10", "ContourLabels_10"
  std::string cell_id;            // e.g. "101AA00X0000.000", "101AA00X01NE.000"
  int display_scale{52000};       // > 0
  double safety_depth_m{10.0};    // >= 0
  double safety_contour_m{30.0};  // >= 0
  bool spot_soundings_on{true};
  bool shallow_pattern_on{false};
  bool contour_labels{false};
  bool other_depth_contours{false};
};

struct SdlSounding {
  std::string item_id;            // Required non-empty, unique
  std::string case_id;            // Must reference an SdlCase
  double depth_m{0.0};            // Finite
  // Optional observed state; Unspecified means auto-resolved to expected.
  SdlSoundingState observed_state{SdlSoundingState::Unspecified};
};

struct SdlDepthArea {
  std::string item_id;            // Required non-empty, unique
  std::string case_id;            // Must reference an SdlCase
  double min_depth_m{0.0};        // Finite, <= max_depth_m
  double max_depth_m{0.0};        // Finite
  bool observed_supplied{false};
  bool observed_shallow_pattern{false};
};

struct SdlContour {
  std::string item_id;            // Required non-empty, unique
  std::string case_id;            // Must reference an SdlCase
  double depth_m{0.0};            // Finite, >= 0
  bool observed_supplied{false};
  bool observed_labelled{false};
};

struct SdlScenario {
  std::string scenario_name;
  std::vector<SdlCase> cases;
  std::vector<SdlSounding> soundings;
  std::vector<SdlDepthArea> depth_areas;
  std::vector<SdlContour> contours;
};

struct SdlCaseResult {
  std::string case_id;
  std::string case_name;
  std::string cell_id;
  double safety_depth_m{0.0};
  double safety_contour_m{0.0};
  int emphasised_sounding_count{0};
  int normal_sounding_count{0};
  int suppressed_sounding_count{0};
  int shallow_pattern_area_count{0};
  int labelled_contour_count{0};
  bool safety_depth_exceeds_contour{false};
};

struct SdlValidationIssue {
  SdlIssueSeverity severity{SdlIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct SafetyDepthShallowLabelsReport {
  SdlVerdict verdict{SdlVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int case_count{0};
  int emphasised_sounding_count{0};
  int shallow_pattern_area_count{0};
  int labelled_contour_count{0};
  int safety_depth_exceeds_contour_count{0};
  std::vector<SdlCaseResult> results;
  std::vector<SdlValidationIssue> issues;
};

const char* sdl_verdict_name(SdlVerdict v);
const char* sdl_sounding_state_name(SdlSoundingState s);

SdlSoundingState resolve_expected_sounding_state(bool spot_soundings_on,
                                                 double depth_m,
                                                 double safety_depth_m);
bool resolve_expected_shallow_pattern(bool shallow_pattern_on,
                                      double max_depth_m,
                                      double safety_contour_m);
bool resolve_expected_contour_label(bool contour_labels,
                                    bool other_depth_contours,
                                    double contour_depth_m,
                                    double safety_contour_m);

SdlScenario builtin_s164_safety_depth_shallow_labels_scenario();
SafetyDepthShallowLabelsReport evaluate_safety_depth_shallow_labels(const SdlScenario& scenario);
bool parse_safety_depth_shallow_labels_ini(std::string_view text, SdlScenario& out, std::string& error);
bool load_safety_depth_shallow_labels_file(const std::string& path, SdlScenario& out, std::string& error);
std::string format_safety_depth_shallow_labels_summary(const SafetyDepthShallowLabelsReport& report);

}  // namespace s100
