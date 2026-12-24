#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class OdxCommMode : std::uint8_t {
  SessionOriented = 1,
  SessionLess = 2,
  MessageStream = 3
};

enum class OdxServiceTechnology : std::uint8_t {
  Soap = 1,
  Rest = 2,
  Corba = 3,
  Custom = 4
};

enum class OdxStatusType : std::uint8_t {
  Provisional = 1,
  Released = 2,
  Deprecated = 3,
  Deleted = 4
};

enum class OdxExchangePattern : std::uint8_t {
  OneWay = 1,
  RequestResponse = 2,
  RequestCallback = 3,
  PublishSubscribe = 4,
  Broadcast = 5
};

enum class OdxDirectionKind : std::uint8_t {
  In = 1,
  Out = 2,
  InOut = 3,
  Return = 4
};

enum class OdxEventType : std::uint8_t {
  StartSession = 1,
  KeepAlive = 2,
  GetMetaData = 3,
  InvokeOperation = 4,
  EndSession = 5
};

enum class OdxSessionState : std::uint8_t {
  Active = 1,
  Closed = 2,
  Expired = 3,
  Failed = 4
};

enum class OdxEventDisposition : std::uint8_t {
  Ok = 1,
  LoginFailed = 2,
  InvalidRequesterUrn = 3,
  InvalidSessionUuid = 4,
  ServiceDeleted = 5,
  UnknownSession = 6,
  SessionExpired = 7,
  SessionClosed = 8,
  UnknownOperation = 9,
  EmptyExchangeSetMetadata = 10
};

enum class OdxVerdict : std::uint8_t {
  Pass = 1,
  Degraded = 2,
  SessionRejected = 3,
  ServiceInvalid = 4
};

struct OdxRequirement {
  std::string id;
  std::string name;      // Single-line required
  std::string text;      // Required
  std::string rationale; // Required
  std::string reference; // Optional
  std::string author;    // Optional
};

struct OdxParameterBinding {
  std::string name;
  OdxDirectionKind direction{OdxDirectionKind::In};
  int min_occurs{1};
  int max_occurs{1};     // -1 denotes unbounded (*)
  std::string encoding;  // Empty inherits interface encoding, then technology default
};

struct OdxOperation {
  std::string name;
  std::vector<OdxParameterBinding> parameters;
};

struct OdxConsumerInterface {
  std::string name;
  std::string description;
  std::vector<std::string> operations;
};

struct OdxServiceInterface {
  std::string interface_id;
  OdxServiceTechnology technology{OdxServiceTechnology::Rest};
  std::string custom_technology;
  std::vector<std::string> interface_descriptions; // >= 1 non-empty URL
  OdxExchangePattern exchange_pattern{OdxExchangePattern::RequestResponse};
  std::string encoding;                            // Interface-level default encoding
  bool has_consumer_interface{false};
  OdxConsumerInterface consumer_interface;
  std::vector<OdxOperation> operations;
};

struct OdxServiceIdentification {
  std::string service_type;
  std::string service_type_version;
  std::string service_standard;
  std::string profile;
  std::vector<std::string> operated_datasets;
  std::vector<std::string> operates_on;
};

struct OdxServiceMetaData {
  std::string service_id;
  std::string name;        // Single-line required
  std::string version;     // (name, version) unique
  std::string description;
  std::vector<std::string> keywords;
  std::string feature_catalogue_url;
  OdxStatusType status{OdxStatusType::Released};
  OdxCommMode comm_mode{OdxCommMode::SessionOriented};
  OdxServiceIdentification identification;
  std::vector<OdxRequirement> requirements;
  std::vector<OdxServiceInterface> interfaces;
};

struct OdxSessionEvent {
  std::int64_t timestamp_sec{0};
  OdxEventType type{OdxEventType::StartSession};
  std::string service_id;
  std::string requester_urn;   // StartSession
  std::string session_id;      // Returned by StartSession, or input for others
  std::string operation_name;  // InvokeOperation
  std::string exchange_set_ref;// GetMetaData
  std::string message;         // Optional login failure / detail
};

struct OdxValidationIssue {
  std::string service_id;
  std::string code;
  bool blocking{true};
  std::string detail;
};

struct OdxResolvedParameter {
  std::string service_id;
  std::string interface_id;
  std::string operation_name;
  std::string parameter_name;
  OdxDirectionKind direction{OdxDirectionKind::In};
  std::string effective_encoding;
  bool overridden{false};
};

struct OdxEventResult {
  std::int64_t timestamp_sec{0};
  OdxEventType type{OdxEventType::StartSession};
  std::string service_id;
  std::string session_id;
  std::string operation_name;
  OdxEventDisposition disposition{OdxEventDisposition::Ok};
  OdxSessionState resulting_state{OdxSessionState::Active};
  std::vector<std::string> effective_encodings;
  std::string detail;
};

struct OdxSessionSummary {
  std::string session_id;
  std::string service_id;
  std::string requester_urn;
  OdxSessionState state{OdxSessionState::Active};
  std::int64_t started_at_sec{0};
  std::int64_t last_activity_sec{0};
  std::int64_t expires_at_sec{0};
  std::size_t keep_alive_count{0};
  std::size_t operation_count{0};
};

struct OnlineDataExchangeSpec {
  std::int64_t session_timeout_sec{300}; // Must be > 0
  std::vector<OdxServiceMetaData> services;
  std::vector<OdxSessionEvent> events;
};

struct OnlineDataExchangeReport {
  OdxVerdict verdict{OdxVerdict::Pass};
  bool service_valid{true};
  std::int64_t session_timeout_sec{300};
  std::size_t total_services{0};
  std::size_t blocking_issue_count{0};
  std::size_t warning_issue_count{0};
  std::size_t total_events{0};
  std::size_t ok_event_count{0};
  std::size_t rejected_event_count{0};
  std::vector<OdxValidationIssue> issues;
  std::vector<OdxResolvedParameter> resolved_parameters;
  std::vector<OdxEventResult> event_results;
  std::vector<OdxSessionSummary> sessions;
};

bool is_valid_x667_uuid(std::string_view value);
bool is_valid_urn(std::string_view value);

OnlineDataExchangeReport evaluate_online_data_exchange(const OnlineDataExchangeSpec& spec);

bool parse_online_data_exchange_ini(std::string_view text,
                                    OnlineDataExchangeSpec* out,
                                    std::string* error = nullptr);
bool load_online_data_exchange_spec(const std::filesystem::path& path,
                                    OnlineDataExchangeSpec* out,
                                    std::string* error = nullptr);

std::string format_online_data_exchange_text(const OnlineDataExchangeReport& report);

}  // namespace s100
