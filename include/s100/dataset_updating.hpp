#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class UpdateApplicationType : std::uint8_t {
  Automatic = 1,
  Manual = 2
};

enum class DatasetPurpose : std::uint8_t {
  NewDataset = 1,
  NewEdition = 2,
  Update = 3,
  Reissue = 4,
  Cancellation = 5,
  Termination = 6
};

enum class UpdateDisposition : std::uint8_t {
  Applied = 1,
  RejectedAuthIntegrity = 2,
  RejectedSequenceGap = 3,
  RejectedDuplicateOrStale = 4,
  DiscardedNotInSysdb = 5,
  CancelledBlocked = 6,
  CancelledViewWithWarning = 7
};

enum class CancelledDatasetPolicy : std::uint8_t {
  BlockView = 1,        // §20.5 option (1): cancelled dataset cannot be viewed
  ViewWithWarning = 2   // §20.5 option (2): viewable with verbatim mandatory warning
};

enum class SecomSubscriptionStatus : std::uint8_t {
  Unsubscribed = 1,
  Pending = 2,
  Active = 3,
  Suspended = 4,
  Expired = 5
};

enum class DatasetUpdatingVerdict : std::uint8_t {
  Pass = 1,
  PassWithNotices = 2,
  AttentionRequired = 3
};

struct SecomServiceEntry {
  std::string service_id;
  std::string service_name;
  std::string product_spec;       // e.g. "S-101", "S-124", "S-129"
  std::string issuing_authority;
  bool selected{false};
  SecomSubscriptionStatus subscription_status{SecomSubscriptionStatus::Unsubscribed};
  std::string endpoint_uri;       // Pure offline metadata
};

struct SecomReceiptAck {
  std::string service_id;
  std::string dataset_id;
  int edition_number{0};
  int update_number{0};
  std::string acknowledged_at;
  bool acknowledged{false};
};

struct SysdbDatasetState {
  std::string dataset_id;
  std::string product_spec;
  std::string issuing_authority;
  int edition_number{1};
  int update_number{0};
  std::string issue_date;
  bool in_use_displayed{false};
  bool in_use_largest_scale_alert{false};
  bool sequential_updating{true};
  bool cancelled{false};
  bool terminated{false};
};

struct DatasetUpdateEvent {
  std::string applied_at;         // Required ISO-8601 date (time optional)
  std::string dataset_id;
  std::string product_spec;
  std::string issuing_authority;
  DatasetPurpose purpose{DatasetPurpose::Update};
  int edition_number{1};
  int update_number{0};
  std::string issue_date;
  UpdateApplicationType application_type{UpdateApplicationType::Automatic};
  bool auth_integrity_passed{true};
  std::string sse_code;           // Optional e.g. "SSE 06", "SSE 26"
  std::string anomaly_detail;     // Optional detail
  std::string secom_service_id;   // Optional SECOM origin
};

struct UpdateLogEntry {
  std::string applied_at;         // §20.4.2.3.1
  std::string dataset_id;         // §20.4.2.3.2
  std::string product_spec;       // §20.4.2.3.2
  int edition_number{0};          // §20.4.2.3.2
  int update_number{0};           // §20.4.2.3.2
  std::vector<std::string> anomalies; // §20.4.2.3.3 (every anomaly logged verbatim)
  UpdateApplicationType application_type{UpdateApplicationType::Automatic}; // §20.4.2.3.4
  DatasetPurpose purpose{DatasetPurpose::Update};
  UpdateDisposition disposition{UpdateDisposition::Applied};
  bool applied{false};
};

struct AffectedDatasetSummary {
  std::string dataset_id;         // §20.4.3.5.3
  int edition_number{0};          // §20.4.3.5.4
  std::string issue_date;         // §20.4.3.5.4
  std::size_t update_count{0};    // §20.4.3.5.5
  std::vector<int> update_numbers;
};

struct AuthoritySummaryReport {
  std::string issuing_authority;  // §20.4.3.5.1
  std::vector<int> update_numbers;// §20.4.3.5.2
  std::vector<AffectedDatasetSummary> affected_datasets; // §20.4.3.5.3–.5
};

struct CancelledDatasetNotice {
  std::string dataset_id;
  bool viewable{false};
  std::string warning_message;    // Verbatim S-98 §20.5 text when ViewWithWarning
};

struct DatasetUpdatingSpec {
  CancelledDatasetPolicy cancelled_policy{CancelledDatasetPolicy::BlockView};
  bool combine_auth_integrity_notices{true};
  std::vector<SysdbDatasetState> initial_sysdb;
  std::vector<DatasetUpdateEvent> events;
  std::vector<SecomServiceEntry> secom_services;
};

struct DatasetUpdatingReport {
  CancelledDatasetPolicy cancelled_policy{CancelledDatasetPolicy::BlockView};
  DatasetUpdatingVerdict verdict{DatasetUpdatingVerdict::Pass};
  std::size_t applied_count{0};
  std::size_t rejected_count{0};
  std::size_t discarded_count{0};
  std::size_t cancelled_count{0};
  bool not_up_to_date_indication{false};
  std::string not_up_to_date_text; // "Chart information not up to date" when active
  std::vector<std::string> not_up_to_date_datasets;
  std::string combined_auth_integrity_notice;
  std::vector<CancelledDatasetNotice> cancelled_notices;
  std::vector<UpdateLogEntry> log_entries;
  std::vector<AuthoritySummaryReport> authority_summaries;
  std::size_t secom_total_services{0};
  std::size_t secom_selected_services{0};
  std::size_t secom_active_subscriptions{0};
  std::vector<SecomReceiptAck> secom_receipt_acks;
  std::vector<SysdbDatasetState> final_sysdb;
};

// Evaluates S-98 §20.4 & §20.5 dataset updating governance.
DatasetUpdatingReport evaluate_dataset_updating(const DatasetUpdatingSpec& spec);

// Zero-dependency UTF-8 INI loader for [policy], [sysdb.<id>], [event.<id>], [secom.<id>].
bool parse_dataset_updating_ini(std::string_view text,
                                DatasetUpdatingSpec* out,
                                std::string* error = nullptr);
bool load_dataset_updating_spec(const std::filesystem::path& path,
                                DatasetUpdatingSpec* out,
                                std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-dataset-updating & CTest.
std::string format_dataset_updating_text(const DatasetUpdatingReport& report);

}  // namespace s100
