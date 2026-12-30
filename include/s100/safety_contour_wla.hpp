#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class ScwIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class ScwVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class ScwCoverageRegime : std::uint8_t {
  S101Only = 1,
  S101PlusS102Only = 2,
  S101PlusS102PlusS104 = 3
};

struct ScwCoverageZone {
  std::string zone_id;          // Required non-empty, unique
  ScwCoverageRegime regime{ScwCoverageRegime::S101Only};
  double min_lat_deg{0.0};
  double max_lat_deg{0.0};
  double min_lon_deg{0.0};
  double max_lon_deg{0.0};
  std::vector<double> s101_discrete_contours_m; // Used by S101Only (e.g. {5, 10, 15, 20})
  double s104_water_level_m{0.0};               // Used by S101PlusS102PlusS104 (can be negative)
  std::string s104_valid_from;                  // YYYY-MM-DD (required for S101PlusS102PlusS104)
  std::string s104_valid_to;                    // YYYY-MM-DD (required for S101PlusS102PlusS104)
};

struct ScwDepthSample {
  std::string sample_id;        // Required non-empty, unique
  std::string zone_id;          // Must reference an existing ScwCoverageZone
  double lat_deg{0.0};
  double lon_deg{0.0};
  double charted_depth_m{0.0};  // Charted bathymetric depth in metres
};

struct ScwWaypoint {
  std::string name;
  double lat_deg{0.0};
  double lon_deg{0.0};
};

struct ScwScenario {
  std::string scenario_name;
  double user_safety_contour_m{11.4};         // S-164 §7.2.1 reference: 11.4 m
  double detection_distance_nm{0.1};          // S-164 §7.2.1 reference: 0.1 NM
  bool wla_enabled{true};
  bool wla_area_delimited{true};              // Required true when WLA is active
  bool permanent_wla_indication_shown{true};  // Required true when WLA is active
  bool force_expired_s104{false};             // Audit defect flag -> S104TimestampExpiredViolation
  std::string system_date{"2022-11-14"};      // YYYY-MM-DD
  std::vector<ScwCoverageZone> zones;
  std::vector<ScwDepthSample> samples;
  std::vector<ScwWaypoint> waypoints;         // Required >= 2
};

struct ScwZoneEvaluation {
  std::string zone_id;
  ScwCoverageRegime declared_regime{ScwCoverageRegime::S101Only};
  ScwCoverageRegime effective_regime{ScwCoverageRegime::S101Only};
  bool wla_applied{false};
  bool s104_window_valid{false};
  double effective_threshold_m{0.0}; // Effective safety contour threshold in metres
  double applied_water_level_m{0.0};
};

struct ScwCrossingAlert {
  std::string sample_id;
  std::string zone_id;
  ScwCoverageRegime effective_regime{ScwCoverageRegime::S101Only};
  int leg_index{0};
  double distance_nm{0.0};
  double charted_depth_m{0.0};
  double applied_water_level_m{0.0};
  double effective_depth_m{0.0};
  double effective_threshold_m{0.0};
  bool wla_applied{false};
};

struct ScwValidationIssue {
  ScwIssueSeverity severity{ScwIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct SafetyContourWlaReport {
  ScwVerdict verdict{ScwVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  std::string system_date;
  double user_safety_contour_m{0.0};
  bool wla_enabled{false};
  int zone_count{0};
  int active_wla_zone_count{0};
  int fallback_zone_count{0};
  int evaluated_leg_count{0};
  int alert_count{0};
  int negative_wl_zone_count{0};
  std::vector<ScwZoneEvaluation> zone_evaluations;
  std::vector<ScwCrossingAlert> alerts;
  std::vector<ScwValidationIssue> issues;
};

const char* scw_verdict_name(ScwVerdict v);
const char* scw_coverage_regime_name(ScwCoverageRegime r);

bool is_valid_scw_iso_date(std::string_view date_str); // YYYY-MM-DD
double resolve_s101_discrete_safety_contour(const std::vector<double>& contours_m,
                                            double user_safety_contour_m);
ScwScenario builtin_s164_safety_contour_wla_scenario();
SafetyContourWlaReport evaluate_safety_contour_wla(const ScwScenario& scenario);
bool parse_safety_contour_wla_ini(std::string_view text, ScwScenario& out, std::string& error);
bool load_safety_contour_wla_file(const std::string& path, ScwScenario& out, std::string& error);
std::string format_safety_contour_wla_summary(const SafetyContourWlaReport& report);

}  // namespace s100
