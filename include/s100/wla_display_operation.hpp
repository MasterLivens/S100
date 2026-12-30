#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class WdoIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class WdoVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

enum class WdoPickSource : std::uint8_t {
  None = 0,
  S102Only = 1,
  S104AndS102 = 2,
  S101AndS104 = 3,
  VerticalClearance = 4
};

struct WdoEnableCheck {
  std::string check_id;
  bool wla_enabled{true};
  int interop_level{2};
  double safety_contour_m{11.4};
  double wla_boundary_m{100.0};
  bool permanent_indication_shown{true};
  bool wla_boundary_shown{true};
  std::string s102_legend_datum;  // Required non-empty when wla_enabled
  std::string s104_legend_datum;  // Required non-empty when wla_enabled
};

struct WdoAdjustmentItem {
  std::string item_id;
  bool is_vertical_clearance{false};  // false -> depth (raw + wl), true -> clearance (raw - wl)
  double raw_value_m{0.0};
  double water_level_m{0.0};
  WdoPickSource pick_source{WdoPickSource::S104AndS102};
  bool observed_supplied{false};
  double observed_adjusted_m{0.0};
};

struct WdoTimePeriodCheck {
  std::string check_id;
  std::string start_utc;  // ISO-8601 UTC (must be < end_utc)
  std::string end_utc;
  std::vector<double> window_water_levels_m;  // Conservative minimum used
  double raw_depth_m{11.0};
  double safety_contour_m{11.4};
  bool permanent_time_period_indication{true};
  bool observed_supplied{false};
  double observed_conservative_wl_m{0.0};
};

struct WdoDatumDataset {
  std::string dataset_id;  // e.g. "104AA005X01NW.H5", "102AA005X01SE.H5"
  std::string reference_vertical_datum;
  std::string dataset_vertical_datum;
  bool observed_supplied{false};
  bool observed_accepted{true};
};

struct WdoRoutePlanCheck {
  std::string plan_id;  // e.g. "WLAPlanning1_LowWater", "WLAPlanning1_HighWater"
  std::string cell_id;  // e.g. "101AA00X01NW.000"
  std::string departure_utc;
  double speed_kn{11.0};
  double safety_contour_m{11.4};
  double min_leg_raw_depth_m{11.0};
  double water_level_at_eta_m{0.0};
  bool observed_supplied{false};
  bool observed_shoal_warning{false};
};

struct WdoScenario {
  std::string scenario_name;
  std::vector<WdoEnableCheck> enable_checks;
  std::vector<WdoAdjustmentItem> adjustments;
  std::vector<WdoTimePeriodCheck> time_periods;
  std::vector<WdoDatumDataset> datum_datasets;
  std::vector<WdoRoutePlanCheck> route_plans;
};

struct WdoAdjustmentResult {
  std::string item_id;
  bool is_vertical_clearance{false};
  double expected_adjusted_m{0.0};
  WdoPickSource pick_source{WdoPickSource::None};
};

struct WdoTimePeriodResult {
  std::string check_id;
  double conservative_wl_m{0.0};
  double adjusted_depth_m{0.0};
  bool shoal_warning{false};
};

struct WdoDatumResult {
  std::string dataset_id;
  bool expected_accepted{false};
};

struct WdoRoutePlanResult {
  std::string plan_id;
  double adjusted_depth_m{0.0};
  bool expected_shoal_warning{false};
};

struct WdoValidationIssue {
  WdoIssueSeverity severity{WdoIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct WlaDisplayOperationReport {
  WdoVerdict verdict{WdoVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int enable_check_count{0};
  int adjustment_count{0};
  int time_period_count{0};
  int accepted_datum_count{0};
  int rejected_datum_count{0};
  int route_plan_count{0};
  int route_shoal_warning_count{0};
  std::vector<WdoAdjustmentResult> adjustment_results;
  std::vector<WdoTimePeriodResult> time_period_results;
  std::vector<WdoDatumResult> datum_results;
  std::vector<WdoRoutePlanResult> route_plan_results;
  std::vector<WdoValidationIssue> issues;
};

const char* wdo_verdict_name(WdoVerdict v);
const char* wdo_pick_source_name(WdoPickSource s);

double compute_wla_adjusted_value(bool is_vertical_clearance,
                                  double raw_value_m,
                                  double water_level_m);
WdoScenario builtin_s164_wla_display_operation_scenario();
WlaDisplayOperationReport evaluate_wla_display_operation(const WdoScenario& scenario);
bool parse_wla_display_operation_ini(std::string_view text, WdoScenario& out, std::string& error);
bool load_wla_display_operation_file(const std::string& path, WdoScenario& out, std::string& error);
std::string format_wla_display_operation_summary(const WlaDisplayOperationReport& report);

}  // namespace s100
