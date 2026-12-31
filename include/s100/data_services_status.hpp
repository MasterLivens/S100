#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class DssIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class DssVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class DssCancelMode : std::uint8_t { CancelOnly = 1, FilelessCancelReplace = 2, UpdateCancelReplace = 3 };
enum class DssProductType : std::uint8_t { EncS101 = 1, Enp = 2 };
enum class DssRevisionStatus : std::uint8_t { UpToDate = 1, OutOfDate = 2, Unknown = 3 };

struct DssCancellationCheck {
  std::string check_id;
  std::string cell_name;
  DssCancelMode mode{DssCancelMode::CancelOnly};
  bool cancellation_reported{true};
  bool displayed_in_ecdis{false};
  bool s63_warning_shown{false};
  std::vector<std::string> expected_replacements;
  std::vector<std::string> reported_replacements;
};

struct DssReissueSupportCheck {
  std::string check_id;
  std::string cell_name;
  bool has_prior_history{false};
  bool reissue_installed{true};
  bool subsequent_update_applied{true};
  bool has_supplementary_update{false};
  bool supplementary_replaced{true};
  bool references_intact{true};
};

struct DssStatusReportCheck {
  std::string check_id;
  std::string cell_name;
  DssProductType product_type{DssProductType::EncS101};
  DssProductType filter_product{DssProductType::EncS101};
  bool route_filter_active{false};
  bool intersects_route{true};
  bool included_in_report{true};
  bool revision_info_present{true};
  bool multiple_revision_sources{false};
  DssRevisionStatus expected_status{DssRevisionStatus::UpToDate};
  DssRevisionStatus observed_status{DssRevisionStatus::UpToDate};
};

struct DssScenario {
  std::string scenario_name;
  std::vector<DssCancellationCheck> cancellation_checks;
  std::vector<DssReissueSupportCheck> reissue_support_checks;
  std::vector<DssStatusReportCheck> status_report_checks;
};

struct DssValidationIssue {
  DssIssueSeverity severity{DssIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct DataServicesStatusReport {
  DssVerdict verdict{DssVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int cancellation_check_count{0};
  int reissue_support_check_count{0};
  int status_report_check_count{0};
  int cancelled_with_warning_count{0};
  int unknown_revision_count{0};
  int multiple_revision_count{0};
  std::vector<DssValidationIssue> issues;
};

const char* dss_verdict_name(DssVerdict v);
const char* dss_cancel_mode_name(DssCancelMode m);
const char* dss_product_name(DssProductType p);
const char* dss_revision_status_name(DssRevisionStatus s);
DssScenario builtin_s164_data_services_status_scenario();
DataServicesStatusReport evaluate_data_services_status(const DssScenario& scenario);
bool parse_data_services_status_ini(std::string_view text, DssScenario& out, std::string& error);
bool load_data_services_status_file(const std::string& path, DssScenario& out, std::string& error);
std::string format_data_services_status_summary(const DataServicesStatusReport& report);

}  // namespace s100
