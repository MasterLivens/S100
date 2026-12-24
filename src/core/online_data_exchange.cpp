#include "s100/online_data_exchange.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <utility>

namespace s100 {
namespace {

std::string trim_copy(std::string_view s) {
  std::size_t start = 0;
  while (start < s.size() &&
         std::isspace(static_cast<unsigned char>(s[start]))) {
    ++start;
  }
  std::size_t end = s.size();
  while (end > start &&
         std::isspace(static_cast<unsigned char>(s[end - 1]))) {
    --end;
  }
  return std::string(s.substr(start, end - start));
}

std::string to_lower_ascii(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

bool contains_newline(std::string_view s) {
  return s.find('\n') != std::string_view::npos ||
         s.find('\r') != std::string_view::npos;
}

std::vector<std::string> split_csv(std::string_view s) {
  std::vector<std::string> out;
  std::size_t pos = 0;
  while (pos <= s.size()) {
    const std::size_t comma = s.find(',', pos);
    const std::string_view part =
        (comma == std::string_view::npos) ? s.substr(pos) : s.substr(pos, comma - pos);
    const std::string t = trim_copy(part);
    if (!t.empty()) out.push_back(t);
    if (comma == std::string_view::npos) break;
    pos = comma + 1;
  }
  return out;
}

std::string technology_default_encoding(OdxServiceTechnology tech) {
  switch (tech) {
    case OdxServiceTechnology::Soap: return "XML";
    case OdxServiceTechnology::Rest: return "JSON";
    case OdxServiceTechnology::Corba: return "CDR";
    case OdxServiceTechnology::Custom: return "XML";
  }
  return "XML";
}

const char* verdict_to_str(OdxVerdict v) {
  switch (v) {
    case OdxVerdict::Pass: return "PASS";
    case OdxVerdict::Degraded: return "DEGRADED";
    case OdxVerdict::SessionRejected: return "SESSION_REJECTED";
    case OdxVerdict::ServiceInvalid: return "SERVICE_INVALID";
  }
  return "PASS";
}

const char* event_type_to_str(OdxEventType t) {
  switch (t) {
    case OdxEventType::StartSession: return "StartSession";
    case OdxEventType::KeepAlive: return "KeepAlive";
    case OdxEventType::GetMetaData: return "GetMetaData";
    case OdxEventType::InvokeOperation: return "InvokeOperation";
    case OdxEventType::EndSession: return "EndSession";
  }
  return "StartSession";
}

const char* disposition_to_str(OdxEventDisposition d) {
  switch (d) {
    case OdxEventDisposition::Ok: return "Ok";
    case OdxEventDisposition::LoginFailed: return "LoginFailed";
    case OdxEventDisposition::InvalidRequesterUrn: return "InvalidRequesterUrn";
    case OdxEventDisposition::InvalidSessionUuid: return "InvalidSessionUuid";
    case OdxEventDisposition::ServiceDeleted: return "ServiceDeleted";
    case OdxEventDisposition::UnknownSession: return "UnknownSession";
    case OdxEventDisposition::SessionExpired: return "SessionExpired";
    case OdxEventDisposition::SessionClosed: return "SessionClosed";
    case OdxEventDisposition::UnknownOperation: return "UnknownOperation";
    case OdxEventDisposition::EmptyExchangeSetMetadata: return "EmptyExchangeSetMetadata";
  }
  return "Ok";
}

const char* session_state_to_str(OdxSessionState s) {
  switch (s) {
    case OdxSessionState::Active: return "Active";
    case OdxSessionState::Closed: return "Closed";
    case OdxSessionState::Expired: return "Expired";
    case OdxSessionState::Failed: return "Failed";
  }
  return "Active";
}

bool parse_int64_strict(std::string_view sv, std::int64_t* out) {
  const std::string t = trim_copy(sv);
  if (t.empty()) return false;
  std::size_t idx = 0;
  try {
    const long long v = std::stoll(t, &idx, 10);
    if (idx != t.size()) return false;
    *out = static_cast<std::int64_t>(v);
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_int_strict(std::string_view sv, int* out) {
  std::int64_t v = 0;
  if (!parse_int64_strict(sv, &v)) return false;
  *out = static_cast<int>(v);
  return true;
}

bool parse_status(std::string_view sv, OdxStatusType* out) {
  const std::string l = to_lower_ascii(trim_copy(sv));
  if (l == "provisional") { *out = OdxStatusType::Provisional; return true; }
  if (l == "released") { *out = OdxStatusType::Released; return true; }
  if (l == "deprecated") { *out = OdxStatusType::Deprecated; return true; }
  if (l == "deleted") { *out = OdxStatusType::Deleted; return true; }
  return false;
}

bool parse_comm_mode(std::string_view sv, OdxCommMode* out) {
  const std::string l = to_lower_ascii(trim_copy(sv));
  if (l == "sessionoriented" || l == "session_oriented" || l == "session-oriented") {
    *out = OdxCommMode::SessionOriented;
    return true;
  }
  if (l == "sessionless" || l == "session_less" || l == "session-less") {
    *out = OdxCommMode::SessionLess;
    return true;
  }
  if (l == "messagestream" || l == "message_stream" || l == "message-stream") {
    *out = OdxCommMode::MessageStream;
    return true;
  }
  return false;
}

bool parse_technology(std::string_view sv, OdxServiceTechnology* out) {
  const std::string l = to_lower_ascii(trim_copy(sv));
  if (l == "soap") { *out = OdxServiceTechnology::Soap; return true; }
  if (l == "rest") { *out = OdxServiceTechnology::Rest; return true; }
  if (l == "corba") { *out = OdxServiceTechnology::Corba; return true; }
  if (l == "custom") { *out = OdxServiceTechnology::Custom; return true; }
  return false;
}

bool parse_exchange_pattern(std::string_view sv, OdxExchangePattern* out) {
  const std::string l = to_lower_ascii(trim_copy(sv));
  if (l == "oneway" || l == "one_way" || l == "one-way") {
    *out = OdxExchangePattern::OneWay; return true;
  }
  if (l == "requestresponse" || l == "request_response" || l == "request-response") {
    *out = OdxExchangePattern::RequestResponse; return true;
  }
  if (l == "requestcallback" || l == "request_callback" || l == "request-callback") {
    *out = OdxExchangePattern::RequestCallback; return true;
  }
  if (l == "publishsubscribe" || l == "publish_subscribe" || l == "publish-subscribe") {
    *out = OdxExchangePattern::PublishSubscribe; return true;
  }
  if (l == "broadcast") {
    *out = OdxExchangePattern::Broadcast; return true;
  }
  return false;
}

bool parse_direction(std::string_view sv, OdxDirectionKind* out) {
  const std::string l = to_lower_ascii(trim_copy(sv));
  if (l == "in") { *out = OdxDirectionKind::In; return true; }
  if (l == "out") { *out = OdxDirectionKind::Out; return true; }
  if (l == "inout" || l == "in_out" || l == "in-out") {
    *out = OdxDirectionKind::InOut; return true;
  }
  if (l == "return") { *out = OdxDirectionKind::Return; return true; }
  return false;
}

bool parse_event_type(std::string_view sv, OdxEventType* out) {
  const std::string l = to_lower_ascii(trim_copy(sv));
  if (l == "startsession" || l == "start_session") {
    *out = OdxEventType::StartSession; return true;
  }
  if (l == "keepalive" || l == "keep_alive") {
    *out = OdxEventType::KeepAlive; return true;
  }
  if (l == "getmetadata" || l == "get_metadata") {
    *out = OdxEventType::GetMetaData; return true;
  }
  if (l == "invokeoperation" || l == "invoke_operation") {
    *out = OdxEventType::InvokeOperation; return true;
  }
  if (l == "endsession" || l == "end_session") {
    *out = OdxEventType::EndSession; return true;
  }
  return false;
}

}  // namespace

bool is_valid_urn(std::string_view value) {
  if (value.size() < 7) return false;
  if (to_lower_ascii(value.substr(0, 4)) != "urn:") return false;
  const std::size_t sep = value.find(':', 4);
  if (sep == std::string_view::npos) return false;
  const std::string_view nid = value.substr(4, sep - 4);
  const std::string_view nss = value.substr(sep + 1);
  if (nid.empty() || nss.empty()) return false;
  for (char c : nid) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (!std::isalnum(uc) && c != '-') return false;
  }
  for (char c : nss) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (std::isspace(uc)) return false;
  }
  return true;
}

bool is_valid_x667_uuid(std::string_view value) {
  std::string_view body = value;
  if (body.size() >= 9 && to_lower_ascii(body.substr(0, 9)) == "urn:uuid:") {
    body = body.substr(9);
  }
  if (body.size() != 36) return false;
  for (std::size_t i = 0; i < 36; ++i) {
    const char c = body[i];
    if (i == 8 || i == 13 || i == 18 || i == 23) {
      if (c != '-') return false;
    } else {
      if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
    }
  }
  return true;
}

OnlineDataExchangeReport evaluate_online_data_exchange(const OnlineDataExchangeSpec& spec) {
  OnlineDataExchangeReport report;
  report.session_timeout_sec = spec.session_timeout_sec > 0 ? spec.session_timeout_sec : 300;
  report.total_services = spec.services.size();
  report.total_events = spec.events.size();

  auto add_issue = [&report](const std::string& sid, const std::string& code,
                             bool blocking, const std::string& detail) {
    report.issues.push_back(OdxValidationIssue{sid, code, blocking, detail});
    if (blocking) {
      ++report.blocking_issue_count;
    } else {
      ++report.warning_issue_count;
    }
  };

  if (spec.session_timeout_sec <= 0) {
    add_issue("", "InvalidSessionTimeout", true, "session_timeout_sec must be > 0");
  }

  std::map<std::string, const OdxServiceMetaData*> service_by_id;
  std::set<std::pair<std::string, std::string>> seen_name_version;
  // service_id -> operation_name -> list of effective encodings
  std::map<std::string, std::map<std::string, std::vector<std::string>>> op_encodings;

  for (const auto& svc : spec.services) {
    service_by_id[svc.service_id] = &svc;

    if (svc.name.empty() || contains_newline(svc.name)) {
      add_issue(svc.service_id, "InvalidServiceName", true,
                "Service name must be non-empty and single-line");
    }
    const auto nv = std::make_pair(svc.name, svc.version);
    if (!seen_name_version.insert(nv).second) {
      add_issue(svc.service_id, "DuplicateServiceVersion", true,
                "Duplicate (name, version): " + svc.name + " " + svc.version);
    }

    // Requirements check
    bool has_valid_req = false;
    for (const auto& req : svc.requirements) {
      if (!req.id.empty() && !req.name.empty() && !contains_newline(req.name) &&
          !req.text.empty() && !req.rationale.empty()) {
        has_valid_req = true;
      }
    }
    if (!has_valid_req) {
      add_issue(svc.service_id, "MissingRequirement", true,
                "Service must define at least one complete S100_OC_Requirement");
    }

    // OperatedDataset vs OperatesOn mutual exclusion (§14-8.3.1)
    std::set<std::string> ds_set(svc.identification.operated_datasets.begin(),
                                 svc.identification.operated_datasets.end());
    for (const auto& op_on : svc.identification.operates_on) {
      if (ds_set.count(op_on) > 0) {
        add_issue(svc.service_id, "OperatedResourceConflict", true,
                  "Resource appears in both operatedDataset and operatesOn: " + op_on);
      }
    }

    // Service status checks (§14-8.2.3)
    if (svc.status == OdxStatusType::Deprecated) {
      add_issue(svc.service_id, "ServiceDeprecated", false,
                "Service status is Deprecated");
    } else if (svc.status == OdxStatusType::Provisional) {
      add_issue(svc.service_id, "ServiceProvisional", false,
                "Service status is Provisional");
    } else if (svc.status == OdxStatusType::Deleted) {
      add_issue(svc.service_id, "ServiceDeleted", false,
                "Service status is Deleted; new sessions prohibited");
    }

    // Interfaces & operations
    if (svc.interfaces.empty()) {
      add_issue(svc.service_id, "MissingInterface", true,
                "Service must define at least one S100_OC_ServiceInterface");
    }
    std::set<std::string> exposed_ops;
    std::size_t total_ops = 0;

    for (const auto& iface : svc.interfaces) {
      bool has_non_empty_desc = false;
      for (const auto& d : iface.interface_descriptions) {
        if (!trim_copy(d).empty()) has_non_empty_desc = true;
      }
      if (!has_non_empty_desc) {
        add_issue(svc.service_id, "MissingInterfaceDescription", true,
                  "Interface '" + iface.interface_id + "' missing interfaceDescription URL");
      }

      if (iface.exchange_pattern == OdxExchangePattern::RequestCallback ||
          iface.exchange_pattern == OdxExchangePattern::PublishSubscribe) {
        const bool valid_ci =
            iface.has_consumer_interface &&
            !iface.consumer_interface.name.empty() &&
            !iface.consumer_interface.description.empty() &&
            !iface.consumer_interface.operations.empty();
        if (!valid_ci) {
          add_issue(svc.service_id, "MissingConsumerInterface", false,
                    "Interface '" + iface.interface_id + "' uses callback/pubsub without consumerInterface");
        }
      }

      const std::string iface_default_enc =
          !iface.encoding.empty() ? iface.encoding : technology_default_encoding(iface.technology);

      for (const auto& op : iface.operations) {
        ++total_ops;
        exposed_ops.insert(op.name);
        auto& enc_list = op_encodings[svc.service_id][op.name];
        for (const auto& param : op.parameters) {
          if (param.min_occurs < 0 ||
              (param.max_occurs != -1 && param.max_occurs < param.min_occurs)) {
            add_issue(svc.service_id, "InvalidMultiplicity", true,
                      "Parameter '" + param.name + "' on operation '" + op.name +
                          "' has invalid multiplicity");
          }
          const bool overridden = !param.encoding.empty();
          const std::string eff = overridden ? param.encoding : iface_default_enc;
          report.resolved_parameters.push_back(OdxResolvedParameter{
              svc.service_id, iface.interface_id, op.name, param.name,
              param.direction, eff, overridden});
          enc_list.push_back(eff);
        }
      }
    }

    if (total_ops == 0) {
      add_issue(svc.service_id, "MissingOperation", true,
                "Service must expose at least one operation");
    }

    if (svc.comm_mode == OdxCommMode::SessionOriented) {
      static const char* kRequiredSessionOps[] = {
          "StartSession", "EndSession", "GetMetaData", "KeepAlive"};
      for (const char* req_op : kRequiredSessionOps) {
        if (exposed_ops.count(req_op) == 0) {
          add_issue(svc.service_id, "MissingSessionOperation", true,
                    std::string("SessionOriented service missing required operation: ") + req_op);
        }
      }
    }
  }

  // Stable sort events by (timestamp_sec, original_index)
  std::vector<std::size_t> order(spec.events.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(), [&spec](std::size_t a, std::size_t b) {
    return spec.events[a].timestamp_sec < spec.events[b].timestamp_sec;
  });

  // Session table preserving insertion order for deterministic report
  std::vector<OdxSessionSummary> sessions;
  std::map<std::string, std::size_t> session_index;

  auto find_session = [&](const std::string& sid) -> OdxSessionSummary* {
    auto it = session_index.find(sid);
    if (it == session_index.end()) return nullptr;
    return &sessions[it->second];
  };

  for (std::size_t idx : order) {
    const auto& ev = spec.events[idx];
    OdxEventResult res;
    res.timestamp_sec = ev.timestamp_sec;
    res.type = ev.type;
    res.service_id = ev.service_id;
    res.session_id = ev.session_id;
    res.operation_name = ev.operation_name;

    const OdxServiceMetaData* svc = nullptr;
    auto svc_it = service_by_id.find(ev.service_id);
    if (svc_it != service_by_id.end()) svc = svc_it->second;

    if (ev.type == OdxEventType::StartSession) {
      if (svc && svc->status == OdxStatusType::Deleted) {
        res.disposition = OdxEventDisposition::ServiceDeleted;
        res.resulting_state = OdxSessionState::Failed;
        res.detail = "Service is Deleted";
      } else if (!is_valid_urn(ev.requester_urn)) {
        res.disposition = OdxEventDisposition::InvalidRequesterUrn;
        res.resulting_state = OdxSessionState::Failed;
        res.detail = "Invalid requester URN";
      } else if (ev.session_id.empty()) {
        res.disposition = OdxEventDisposition::LoginFailed;
        res.resulting_state = OdxSessionState::Failed;
        res.detail = ev.message.empty() ? "Login failed (empty session id)" : ev.message;
      } else if (!is_valid_x667_uuid(ev.session_id)) {
        res.disposition = OdxEventDisposition::InvalidSessionUuid;
        res.resulting_state = OdxSessionState::Failed;
        res.detail = "Session id is not a valid ITU-T X.667 UUID";
      } else {
        OdxSessionSummary sum;
        sum.session_id = ev.session_id;
        sum.service_id = ev.service_id;
        sum.requester_urn = ev.requester_urn;
        sum.state = OdxSessionState::Active;
        sum.started_at_sec = ev.timestamp_sec;
        sum.last_activity_sec = ev.timestamp_sec;
        sum.expires_at_sec = ev.timestamp_sec + report.session_timeout_sec;
        session_index[sum.session_id] = sessions.size();
        sessions.push_back(sum);
        res.disposition = OdxEventDisposition::Ok;
        res.resulting_state = OdxSessionState::Active;
        res.detail = "Session started";
      }
    } else if (ev.type == OdxEventType::KeepAlive) {
      if (!is_valid_x667_uuid(ev.session_id)) {
        res.disposition = OdxEventDisposition::InvalidSessionUuid;
        res.resulting_state = OdxSessionState::Failed;
        res.detail = "Invalid session UUID";
      } else if (auto* s = find_session(ev.session_id); !s) {
        res.disposition = OdxEventDisposition::UnknownSession;
        res.resulting_state = OdxSessionState::Failed;
        res.detail = "Unknown session";
      } else if (s->state == OdxSessionState::Closed) {
        res.disposition = OdxEventDisposition::SessionClosed;
        res.resulting_state = OdxSessionState::Closed;
        res.detail = "Session already closed";
      } else if (s->state == OdxSessionState::Expired || ev.timestamp_sec > s->expires_at_sec) {
        s->state = OdxSessionState::Expired;
        res.disposition = OdxEventDisposition::SessionExpired;
        res.resulting_state = OdxSessionState::Expired;
        res.detail = "Session timed out";
      } else {
        s->last_activity_sec = ev.timestamp_sec;
        s->expires_at_sec = ev.timestamp_sec + report.session_timeout_sec;
        ++s->keep_alive_count;
        res.disposition = OdxEventDisposition::Ok;
        res.resulting_state = OdxSessionState::Active;
        res.detail = "KeepAlive renewed";
      }
    } else if (ev.type == OdxEventType::GetMetaData) {
      if (!is_valid_x667_uuid(ev.session_id)) {
        res.disposition = OdxEventDisposition::InvalidSessionUuid;
        res.resulting_state = OdxSessionState::Failed;
        res.detail = "Invalid session UUID";
      } else if (auto* s = find_session(ev.session_id); !s) {
        res.disposition = OdxEventDisposition::UnknownSession;
        res.resulting_state = OdxSessionState::Failed;
        res.detail = "Unknown session";
      } else if (s->state == OdxSessionState::Closed) {
        res.disposition = OdxEventDisposition::SessionClosed;
        res.resulting_state = OdxSessionState::Closed;
        res.detail = "Session already closed";
      } else if (s->state == OdxSessionState::Expired || ev.timestamp_sec > s->expires_at_sec) {
        s->state = OdxSessionState::Expired;
        res.disposition = OdxEventDisposition::SessionExpired;
        res.resulting_state = OdxSessionState::Expired;
        res.detail = "Session timed out";
      } else if (trim_copy(ev.exchange_set_ref).empty()) {
        res.disposition = OdxEventDisposition::EmptyExchangeSetMetadata;
        res.resulting_state = OdxSessionState::Active;
        res.detail = "Empty exchange set metadata reference";
      } else {
        s->last_activity_sec = ev.timestamp_sec;
        s->expires_at_sec = ev.timestamp_sec + report.session_timeout_sec;
        ++s->operation_count;
        res.disposition = OdxEventDisposition::Ok;
        res.resulting_state = OdxSessionState::Active;
        res.detail = "Metadata: " + ev.exchange_set_ref;
      }
    } else if (ev.type == OdxEventType::InvokeOperation) {
      auto svc_ops_it = op_encodings.find(ev.service_id);
      const bool op_exists = (svc_ops_it != op_encodings.end() &&
                              svc_ops_it->second.count(ev.operation_name) > 0);
      const bool needs_session = (!svc || svc->comm_mode == OdxCommMode::SessionOriented);
      if (!op_exists) {
        res.disposition = OdxEventDisposition::UnknownOperation;
        res.resulting_state = OdxSessionState::Failed;
        res.detail = "Unknown operation: " + ev.operation_name;
      } else if (needs_session) {
        if (!is_valid_x667_uuid(ev.session_id)) {
          res.disposition = OdxEventDisposition::InvalidSessionUuid;
          res.resulting_state = OdxSessionState::Failed;
          res.detail = "Invalid session UUID";
        } else if (auto* s = find_session(ev.session_id); !s) {
          res.disposition = OdxEventDisposition::UnknownSession;
          res.resulting_state = OdxSessionState::Failed;
          res.detail = "Unknown session";
        } else if (s->state == OdxSessionState::Closed) {
          res.disposition = OdxEventDisposition::SessionClosed;
          res.resulting_state = OdxSessionState::Closed;
          res.detail = "Session already closed";
        } else if (s->state == OdxSessionState::Expired || ev.timestamp_sec > s->expires_at_sec) {
          s->state = OdxSessionState::Expired;
          res.disposition = OdxEventDisposition::SessionExpired;
          res.resulting_state = OdxSessionState::Expired;
          res.detail = "Session timed out";
        } else {
          s->last_activity_sec = ev.timestamp_sec;
          s->expires_at_sec = ev.timestamp_sec + report.session_timeout_sec;
          ++s->operation_count;
          res.effective_encodings = svc_ops_it->second[ev.operation_name];
          res.disposition = OdxEventDisposition::Ok;
          res.resulting_state = OdxSessionState::Active;
          res.detail = "Operation invoked";
        }
      } else {
        res.effective_encodings = svc_ops_it->second[ev.operation_name];
        res.disposition = OdxEventDisposition::Ok;
        res.resulting_state = OdxSessionState::Active;
        res.detail = "SessionLess operation invoked";
      }
    } else if (ev.type == OdxEventType::EndSession) {
      if (!is_valid_x667_uuid(ev.session_id)) {
        res.disposition = OdxEventDisposition::InvalidSessionUuid;
        res.resulting_state = OdxSessionState::Failed;
        res.detail = "Invalid session UUID";
      } else if (auto* s = find_session(ev.session_id); !s) {
        res.disposition = OdxEventDisposition::UnknownSession;
        res.resulting_state = OdxSessionState::Failed;
        res.detail = "Unknown session";
      } else if (s->state == OdxSessionState::Closed) {
        res.disposition = OdxEventDisposition::SessionClosed;
        res.resulting_state = OdxSessionState::Closed;
        res.detail = "Session already closed";
      } else if (s->state == OdxSessionState::Expired || ev.timestamp_sec > s->expires_at_sec) {
        s->state = OdxSessionState::Expired;
        res.disposition = OdxEventDisposition::SessionExpired;
        res.resulting_state = OdxSessionState::Expired;
        res.detail = "Session timed out";
      } else {
        s->state = OdxSessionState::Closed;
        s->last_activity_sec = ev.timestamp_sec;
        res.disposition = OdxEventDisposition::Ok;
        res.resulting_state = OdxSessionState::Closed;
        res.detail = "Session closed";
      }
    }

    if (res.disposition == OdxEventDisposition::Ok) {
      ++report.ok_event_count;
    } else {
      ++report.rejected_event_count;
    }
    report.event_results.push_back(std::move(res));
  }

  report.sessions = std::move(sessions);
  report.service_valid = (report.blocking_issue_count == 0);

  if (report.blocking_issue_count > 0) {
    report.verdict = OdxVerdict::ServiceInvalid;
  } else if (report.rejected_event_count > 0) {
    report.verdict = OdxVerdict::SessionRejected;
  } else if (report.warning_issue_count > 0) {
    report.verdict = OdxVerdict::Degraded;
  } else {
    report.verdict = OdxVerdict::Pass;
  }

  return report;
}

bool parse_online_data_exchange_ini(std::string_view text,
                                    OnlineDataExchangeSpec* out,
                                    std::string* error) {
  if (!out) {
    if (error) *error = "null output pointer";
    return false;
  }
  auto fail = [error](const std::string& msg) {
    if (error) *error = msg;
    return false;
  };

  OnlineDataExchangeSpec spec;
  struct RawSection {
    std::string kind;
    std::string id;
    std::map<std::string, std::string> kv;
  };
  std::vector<RawSection> sections;
  RawSection* cur = nullptr;

  std::size_t pos = 0;
  int line_no = 0;
  while (pos <= text.size()) {
    const std::size_t nl = text.find('\n', pos);
    std::string_view raw_line =
        (nl == std::string_view::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
    ++line_no;
    if (!raw_line.empty() && raw_line.back() == '\r') {
      raw_line.remove_suffix(1);
    }
    const std::string line = trim_copy(raw_line);
    if (!line.empty() && line[0] != '#' && line[0] != ';') {
      if (line.front() == '[' && line.back() == ']') {
        const std::string header = trim_copy(std::string_view(line).substr(1, line.size() - 2));
        if (header == "odx") {
          sections.push_back(RawSection{"odx", "", {}});
          cur = &sections.back();
        } else {
          const std::size_t dot = header.find('.');
          if (dot == std::string::npos || dot == 0 || dot + 1 >= header.size()) {
            return fail("line " + std::to_string(line_no) + ": invalid section [" + header + "]");
          }
          const std::string kind = header.substr(0, dot);
          const std::string id = header.substr(dot + 1);
          if (kind != "service" && kind != "requirement" && kind != "interface" &&
              kind != "operation" && kind != "param" && kind != "event") {
            return fail("line " + std::to_string(line_no) + ": unknown section [" + header + "]");
          }
          sections.push_back(RawSection{kind, id, {}});
          cur = &sections.back();
        }
      } else {
        if (!cur) {
          return fail("line " + std::to_string(line_no) + ": key outside section");
        }
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) {
          return fail("line " + std::to_string(line_no) + ": missing '='");
        }
        const std::string key = trim_copy(std::string_view(line).substr(0, eq));
        const std::string val = trim_copy(std::string_view(line).substr(eq + 1));
        if (key.empty()) {
          return fail("line " + std::to_string(line_no) + ": empty key");
        }
        cur->kv[key] = val;
      }
    }
    if (nl == std::string_view::npos) break;
    pos = nl + 1;
  }

  std::map<std::string, std::size_t> svc_idx;
  std::map<std::string, std::pair<std::size_t, std::size_t>> iface_idx;
  std::map<std::string, std::tuple<std::size_t, std::size_t, std::size_t>> op_idx;

  // Pass 1: [odx] and [service.*]
  for (const auto& sec : sections) {
    if (sec.kind == "odx") {
      auto it = sec.kv.find("session_timeout_sec");
      if (it != sec.kv.end()) {
        std::int64_t t = 0;
        if (!parse_int64_strict(it->second, &t) || t <= 0) {
          return fail("invalid session_timeout_sec: " + it->second);
        }
        spec.session_timeout_sec = t;
      }
    } else if (sec.kind == "service") {
      if (svc_idx.count(sec.id) > 0) {
        return fail("duplicate service section id: " + sec.id);
      }
      OdxServiceMetaData svc;
      svc.service_id = sec.id;
      for (const auto& [k, v] : sec.kv) {
        if (k == "name") svc.name = v;
        else if (k == "version") svc.version = v;
        else if (k == "description") svc.description = v;
        else if (k == "keywords") svc.keywords = split_csv(v);
        else if (k == "feature_catalogue_url") svc.feature_catalogue_url = v;
        else if (k == "status") {
          if (!parse_status(v, &svc.status)) return fail("invalid status: " + v);
        } else if (k == "comm_mode") {
          if (!parse_comm_mode(v, &svc.comm_mode)) return fail("invalid comm_mode: " + v);
        } else if (k == "service_type") svc.identification.service_type = v;
        else if (k == "service_type_version") svc.identification.service_type_version = v;
        else if (k == "service_standard") svc.identification.service_standard = v;
        else if (k == "profile") svc.identification.profile = v;
        else if (k == "operated_datasets") svc.identification.operated_datasets = split_csv(v);
        else if (k == "operates_on") svc.identification.operates_on = split_csv(v);
        else return fail("unknown key in [service." + sec.id + "]: " + k);
      }
      svc_idx[sec.id] = spec.services.size();
      spec.services.push_back(std::move(svc));
    }
  }

  if (spec.services.empty()) {
    return fail("at least one [service.<id>] section is required");
  }

  // Pass 2: [requirement.*] and [interface.*]
  for (const auto& sec : sections) {
    if (sec.kind == "requirement") {
      auto sit = sec.kv.find("service");
      if (sit == sec.kv.end() || svc_idx.count(sit->second) == 0) {
        return fail("requirement." + sec.id + " references unknown service");
      }
      OdxRequirement req;
      req.id = sec.id;
      for (const auto& [k, v] : sec.kv) {
        if (k == "service") continue;
        else if (k == "id") req.id = v;
        else if (k == "name") req.name = v;
        else if (k == "text") req.text = v;
        else if (k == "rationale") req.rationale = v;
        else if (k == "reference") req.reference = v;
        else if (k == "author") req.author = v;
        else return fail("unknown key in [requirement." + sec.id + "]: " + k);
      }
      spec.services[svc_idx[sit->second]].requirements.push_back(std::move(req));
    } else if (sec.kind == "interface") {
      auto sit = sec.kv.find("service");
      if (sit == sec.kv.end() || svc_idx.count(sit->second) == 0) {
        return fail("interface." + sec.id + " references unknown service");
      }
      if (iface_idx.count(sec.id) > 0) {
        return fail("duplicate interface section id: " + sec.id);
      }
      OdxServiceInterface iface;
      iface.interface_id = sec.id;
      for (const auto& [k, v] : sec.kv) {
        if (k == "service") continue;
        else if (k == "technology") {
          if (!parse_technology(v, &iface.technology)) return fail("invalid technology: " + v);
        } else if (k == "custom_technology") iface.custom_technology = v;
        else if (k == "interface_descriptions") iface.interface_descriptions = split_csv(v);
        else if (k == "exchange_pattern") {
          if (!parse_exchange_pattern(v, &iface.exchange_pattern)) {
            return fail("invalid exchange_pattern: " + v);
          }
        } else if (k == "encoding") iface.encoding = v;
        else if (k == "consumer_name") {
          iface.has_consumer_interface = true;
          iface.consumer_interface.name = v;
        } else if (k == "consumer_description") {
          iface.has_consumer_interface = true;
          iface.consumer_interface.description = v;
        } else if (k == "consumer_operations") {
          iface.has_consumer_interface = true;
          iface.consumer_interface.operations = split_csv(v);
        } else return fail("unknown key in [interface." + sec.id + "]: " + k);
      }
      const std::size_t si = svc_idx[sit->second];
      const std::size_t ii = spec.services[si].interfaces.size();
      iface_idx[sec.id] = {si, ii};
      spec.services[si].interfaces.push_back(std::move(iface));
    }
  }

  // Pass 3: [operation.*]
  for (const auto& sec : sections) {
    if (sec.kind != "operation") continue;
    auto iit = sec.kv.find("interface");
    if (iit == sec.kv.end() || iface_idx.count(iit->second) == 0) {
      return fail("operation." + sec.id + " references unknown interface");
    }
    if (op_idx.count(sec.id) > 0) {
      return fail("duplicate operation section id: " + sec.id);
    }
    OdxOperation op;
    op.name = sec.id;
    for (const auto& [k, v] : sec.kv) {
      if (k == "interface") continue;
      else if (k == "name") op.name = v;
      else return fail("unknown key in [operation." + sec.id + "]: " + k);
    }
    const auto [si, ii] = iface_idx[iit->second];
    const std::size_t oi = spec.services[si].interfaces[ii].operations.size();
    op_idx[sec.id] = {si, ii, oi};
    spec.services[si].interfaces[ii].operations.push_back(std::move(op));
  }

  // Pass 4: [param.*] and [event.*]
  for (const auto& sec : sections) {
    if (sec.kind == "param") {
      auto oit = sec.kv.find("operation");
      if (oit == sec.kv.end() || op_idx.count(oit->second) == 0) {
        return fail("param." + sec.id + " references unknown operation");
      }
      OdxParameterBinding p;
      p.name = sec.id;
      for (const auto& [k, v] : sec.kv) {
        if (k == "operation") continue;
        else if (k == "name") p.name = v;
        else if (k == "direction") {
          if (!parse_direction(v, &p.direction)) return fail("invalid direction: " + v);
        } else if (k == "min_occurs") {
          if (!parse_int_strict(v, &p.min_occurs)) return fail("invalid min_occurs: " + v);
        } else if (k == "max_occurs") {
          if (v == "*") {
            p.max_occurs = -1;
          } else if (!parse_int_strict(v, &p.max_occurs)) {
            return fail("invalid max_occurs: " + v);
          }
        } else if (k == "encoding") p.encoding = v;
        else return fail("unknown key in [param." + sec.id + "]: " + k);
      }
      const auto [si, ii, oi] = op_idx[oit->second];
      spec.services[si].interfaces[ii].operations[oi].parameters.push_back(std::move(p));
    } else if (sec.kind == "event") {
      auto sit = sec.kv.find("service");
      if (sit == sec.kv.end() || svc_idx.count(sit->second) == 0) {
        return fail("event." + sec.id + " references unknown service");
      }
      OdxSessionEvent ev;
      ev.service_id = sit->second;
      bool has_type = false;
      for (const auto& [k, v] : sec.kv) {
        if (k == "service") continue;
        else if (k == "timestamp_sec") {
          if (!parse_int64_strict(v, &ev.timestamp_sec)) {
            return fail("invalid timestamp_sec: " + v);
          }
        } else if (k == "type") {
          if (!parse_event_type(v, &ev.type)) return fail("invalid event type: " + v);
          has_type = true;
        } else if (k == "requester_urn") ev.requester_urn = v;
        else if (k == "session_id") ev.session_id = v;
        else if (k == "operation_name") ev.operation_name = v;
        else if (k == "exchange_set_ref") ev.exchange_set_ref = v;
        else if (k == "message") ev.message = v;
        else return fail("unknown key in [event." + sec.id + "]: " + k);
      }
      if (!has_type) return fail("event." + sec.id + " missing type");
      spec.events.push_back(std::move(ev));
    }
  }

  *out = std::move(spec);
  return true;
}

bool load_online_data_exchange_spec(const std::filesystem::path& path,
                                    OnlineDataExchangeSpec* out,
                                    std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    if (error) *error = "cannot open file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_online_data_exchange_ini(oss.str(), out, error);
}

std::string format_online_data_exchange_text(const OnlineDataExchangeReport& report) {
  std::ostringstream oss;
  oss << "S-100 Online Data Exchange Report\n";
  oss << "verdict=" << verdict_to_str(report.verdict)
      << " service_valid=" << (report.service_valid ? "true" : "false")
      << " timeout_sec=" << report.session_timeout_sec << "\n";
  oss << "services=" << report.total_services
      << " blocking_issues=" << report.blocking_issue_count
      << " warnings=" << report.warning_issue_count
      << " events=" << report.total_events
      << " ok=" << report.ok_event_count
      << " rejected=" << report.rejected_event_count << "\n";

  for (const auto& iss : report.issues) {
    oss << "issue[" << (iss.blocking ? "BLOCK" : "WARN") << "] "
        << iss.service_id << " " << iss.code << ": " << iss.detail << "\n";
  }
  for (const auto& rp : report.resolved_parameters) {
    oss << "param " << rp.service_id << "." << rp.interface_id << "."
        << rp.operation_name << "." << rp.parameter_name
        << " encoding=" << rp.effective_encoding
        << " overridden=" << (rp.overridden ? "true" : "false") << "\n";
  }
  for (const auto& er : report.event_results) {
    oss << "event t=" << er.timestamp_sec
        << " " << event_type_to_str(er.type)
        << " svc=" << er.service_id
        << " sid=" << er.session_id;
    if (!er.operation_name.empty()) oss << " op=" << er.operation_name;
    oss << " disp=" << disposition_to_str(er.disposition)
        << " state=" << session_state_to_str(er.resulting_state);
    if (!er.effective_encodings.empty()) {
      oss << " enc=";
      for (std::size_t i = 0; i < er.effective_encodings.size(); ++i) {
        if (i > 0) oss << ",";
        oss << er.effective_encodings[i];
      }
    }
    oss << "\n";
  }
  for (const auto& s : report.sessions) {
    oss << "session sid=" << s.session_id
        << " svc=" << s.service_id
        << " state=" << session_state_to_str(s.state)
        << " keep_alives=" << s.keep_alive_count
        << " ops=" << s.operation_count << "\n";
  }
  return oss.str();
}

}  // namespace s100
