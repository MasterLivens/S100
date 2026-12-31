#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class DddIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2,
};

enum class DddVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3,
};

enum class DddTemporalKind : std::uint8_t {
  DateStartEnd = 1,
  PeriodicDateRange = 2,
  FixedDateRange = 3,
};

enum class DddViewMode : std::uint8_t {
  CurrentDate = 1,
  SingleDate = 2,
  DateRange = 3,
};

struct DddFeatureCheck {
  std::string check_id;                  // Unique non-empty ID
  std::string feature_name;              // e.g. "BuoyLateral", "TrafficSeparationSchemeLanePart"
  DddTemporalKind kind{DddTemporalKind::DateStartEnd};
  std::string date_start;                // YYYY-MM-DD (or optional open-ended on DateStartEnd) or MM-DD (PeriodicDateRange)
  std::string date_end;                  // YYYY-MM-DD (or optional open-ended on DateStartEnd) or MM-DD (PeriodicDateRange)
  DddViewMode view_mode{DddViewMode::CurrentDate};
  std::string current_date;              // YYYY-MM-DD
  std::string viewing_start;             // YYYY-MM-DD
  std::string viewing_end;               // YYYY-MM-DD (used when view_mode == DateRange)
  bool observed_visible{true};
  bool highlight_date_dependent_on{true};
  bool observed_highlighted{true};
  bool not_real_time_notice_shown{false};
  std::string not_real_time_notice_text; // Must start with "Display Not Real Time" when non-real-time
};

struct DddRouteCheck {
  std::string check_id;                  // Unique non-empty ID
  std::string feature_name;              // Non-empty
  DddTemporalKind kind{DddTemporalKind::DateStartEnd};
  std::string date_start;                // YYYY-MM-DD or MM-DD
  std::string date_end;                  // YYYY-MM-DD or MM-DD
  DddViewMode view_mode{DddViewMode::SingleDate};
  std::string viewing_start;             // YYYY-MM-DD
  std::string viewing_end;               // YYYY-MM-DD
  double xtd_nm{0.10};                   // > 0 (e.g. 0.10 NM buoys, 0.20 NM TSS)
  bool inside_xtd_corridor{true};
  bool route_indication_raised{true};
};

struct DddScenario {
  std::string scenario_name;
  std::vector<DddFeatureCheck> feature_checks;
  std::vector<DddRouteCheck> route_checks;
};

struct DddValidationIssue {
  DddIssueSeverity severity{DddIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct DateDependentDisplayReport {
  DddVerdict verdict{DddVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int feature_check_count{0};
  int route_check_count{0};
  int non_real_time_active_count{0};
  int periodic_wrap_count{0};
  int active_route_indication_count{0};
  std::vector<DddValidationIssue> issues;
};

const char* ddd_verdict_name(DddVerdict v);
const char* ddd_temporal_kind_name(DddTemporalKind k);
const char* ddd_view_mode_name(DddViewMode m);
DddScenario builtin_s164_date_dependent_display_scenario();
DateDependentDisplayReport evaluate_date_dependent_display(const DddScenario& scenario);
bool parse_date_dependent_display_ini(std::string_view text, DddScenario& out, std::string& error);
bool load_date_dependent_display_file(const std::string& path, DddScenario& out, std::string& error);
std::string format_date_dependent_display_summary(const DateDependentDisplayReport& report);

} // namespace s100
