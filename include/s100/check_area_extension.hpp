#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace s100 {

enum class CheckAreaMode : std::uint8_t {
  RoutePlan = 1,     // IMO §11.3.8
  RouteMonitor = 2   // IMO §11.4.9
};

enum class DepthDataMode : std::uint8_t {
  S101Only = 1,
  S102Substituted = 2,
  S102AndS104Adjusted = 3
};

enum class CatzocCategory : std::uint8_t {
  A1 = 1,  // 5 m
  A2 = 2,  // 20 m
  B = 3,   // 50 m
  C = 4,   // 500 m
  D = 5,   // 500 m
  U = 6    // 500 m
};

enum class ExtensionSource : std::uint8_t {
  Disabled = 0,
  S101Table3 = 1,
  S101ExplicitHpu = 2,
  S102Qbc = 3,
  S101FallbackFromS102 = 4,
  S102QbcPlusS104 = 5,
  S101FallbackPlusS104 = 6
};

enum class HazardCheckStatus : std::uint8_t {
  Clear = 0,
  BaseHit = 1,
  ExtendedOnly = 2   // Caught only because of accuracy extension (S-98 Fig 9)
};

struct CheckAreaRect {
  double min_x_m{0.0};
  double min_y_m{0.0};
  double max_x_m{0.0};
  double max_y_m{0.0};
};

struct CheckAreaWaypoint {
  std::string id;
  double x_m{0.0};
  double y_m{0.0};
};

struct CheckAreaOwnShip {
  double x_m{0.0};
  double y_m{0.0};
  double course_deg{0.0};         // 0 = +Y (North), 90 = +X (East)
  double lookahead_distance_m{0.0}; // If <= 0, uses speed_mps * lookahead_time_s
  double speed_mps{0.0};
  double lookahead_time_s{0.0};
};

struct S101ZocZoneSpec {
  std::string id;
  CheckAreaRect bounds;
  CatzocCategory catzoc{CatzocCategory::U};
  std::optional<double> horizontal_position_uncertainty_m; // Explicit uncertaintyFixed >= 0
};

struct S102QbcZoneSpec {
  std::string id;
  CheckAreaRect bounds;
  std::optional<double> uncertainty_fixed_m; // Absent => fall back to S-101 (§12.10.8)
};

struct S104UncertaintyZoneSpec {
  std::string id;
  CheckAreaRect bounds;
  std::optional<double> uncertainty_fixed_m; // Additive when S102AndS104Adjusted (§12.10.9)
};

struct CheckAreaHazardSpec {
  std::string id;
  std::string name;
  double x_m{0.0};
  double y_m{0.0};
};

struct CheckAreaExtensionConfig {
  CheckAreaMode mode{CheckAreaMode::RoutePlan};
  DepthDataMode depth_data_mode{DepthDataMode::S101Only};
  bool take_accuracy_into_account{true};
  double base_distance_m{100.0};  // User-specified d_base > 0
};

struct CheckAreaExtensionScenario {
  CheckAreaExtensionConfig config;
  std::vector<CheckAreaWaypoint> waypoints; // Required (>=2) when RoutePlan
  CheckAreaOwnShip own_ship;                // Required when RouteMonitor
  std::vector<S101ZocZoneSpec> s101_zones;
  std::vector<S102QbcZoneSpec> s102_zones;
  std::vector<S104UncertaintyZoneSpec> s104_zones;
  std::vector<CheckAreaHazardSpec> hazards;
};

struct CheckAreaSegmentResult {
  std::size_t leg_index{0};
  double s_start_m{0.0};
  double s_end_m{0.0};
  double start_x_m{0.0};
  double start_y_m{0.0};
  double end_x_m{0.0};
  double end_y_m{0.0};
  ExtensionSource source{ExtensionSource::Disabled};
  std::string s101_zone_id;
  std::string s102_zone_id;
  std::string s104_zone_id;
  double s101_ext_m{0.0};
  double s102_ext_m{0.0};
  double s104_add_m{0.0};
  double total_extension_m{0.0};
  double effective_distance_m{0.0}; // base_distance_m + total_extension_m
};

struct CheckAreaHazardResult {
  std::string hazard_id;
  std::string hazard_name;
  double min_distance_m{0.0};
  std::size_t controlling_segment_index{0};
  double segment_effective_distance_m{0.0};
  bool in_base_check_area{false};
  bool in_extended_check_area{false};
  bool extended_only{false};
  HazardCheckStatus status{HazardCheckStatus::Clear};
};

struct CheckAreaExtensionReport {
  CheckAreaExtensionConfig config;
  std::vector<CheckAreaSegmentResult> segments;
  std::vector<CheckAreaHazardResult> hazards;
  std::size_t boundary_transition_count{0};
  double min_effective_distance_m{0.0};
  double max_effective_distance_m{0.0};
  std::size_t base_hit_count{0};
  std::size_t extended_only_hit_count{0};
  std::size_t s101_fallback_segment_count{0};
  std::size_t s104_additive_segment_count{0};
};

// S-98 Table 3 defaults: A1=5, A2=20, B=50, C=500, D=500, U=500.
double catzoc_table3_extension_m(CatzocCategory catzoc);

// Evaluates S-98 §12.10.6–§12.10.9 multi-product check-area extension, Fig 10 segmentation & Fig 9 hazards.
CheckAreaExtensionReport evaluate_check_area_extension(const CheckAreaExtensionScenario& scenario);

// Zero-dependency UTF-8 INI loader for [check_area], [waypoint], [own_ship], [s101_zoc], [s102_qbc], [s104_unc], [hazard].
bool parse_check_area_extension_spec_text(const std::string& text,
                                          CheckAreaExtensionScenario* out,
                                          std::string* error = nullptr);
bool load_check_area_extension_spec_file(const std::filesystem::path& path,
                                         CheckAreaExtensionScenario* out,
                                         std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-check-area-ext & CTest.
std::string format_check_area_extension_text(const CheckAreaExtensionReport& report);

} // namespace s100
