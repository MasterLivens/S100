#include "s100/online_data_exchange.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#define CHECK(cond)                                                               \
  do {                                                                            \
    if (!(cond)) {                                                                \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__,     \
                   #cond);                                                        \
      return 1;                                                                   \
    }                                                                             \
  } while (0)

namespace {

s100::OdxServiceMetaData make_valid_service(const std::string& id = "svc1",
                                            const std::string& name = "S101_Online",
                                            const std::string& ver = "1.0.0") {
  s100::OdxServiceMetaData svc;
  svc.service_id = id;
  svc.name = name;
  svc.version = ver;
  svc.description = "S-101 Online Exchange Service";
  svc.status = s100::OdxStatusType::Released;
  svc.comm_mode = s100::OdxCommMode::SessionOriented;
  svc.identification.service_type = "S100_OnlineExchange";
  svc.identification.operated_datasets = {"101AA00DS0008"};
  svc.identification.operates_on = {"101AA00DS0009"};

  s100::OdxRequirement req;
  req.id = "REQ-1";
  req.name = "SessionLifecycle";
  req.text = "Service must manage sessions per S-100 Part 14.";
  req.rationale = "Ensure authorized exchange.";
  svc.requirements.push_back(req);

  s100::OdxServiceInterface iface;
  iface.interface_id = "if1";
  iface.technology = s100::OdxServiceTechnology::Rest;
  iface.interface_descriptions = {"https://example.org/s100/openapi.yaml"};
  iface.exchange_pattern = s100::OdxExchangePattern::RequestResponse;
  iface.encoding = "JSON";

  for (const char* op_name : {"StartSession", "KeepAlive", "GetMetaData", "EndSession"}) {
    s100::OdxOperation op;
    op.name = op_name;
    iface.operations.push_back(op);
  }
  s100::OdxOperation get_ds;
  get_ds.name = "GetDataset";
  get_ds.parameters.push_back(
      s100::OdxParameterBinding{"datasetId", s100::OdxDirectionKind::In, 1, 1, ""});
  get_ds.parameters.push_back(
      s100::OdxParameterBinding{"payload", s100::OdxDirectionKind::Return, 1, 1, "ISO8211"});
  iface.operations.push_back(get_ds);

  svc.interfaces.push_back(iface);
  return svc;
}

}  // namespace

int main() {
  // 1. URN and X.667 UUID validation
  CHECK(s100::is_valid_urn("urn:mrn:iho:vessel:12345"));
  CHECK(s100::is_valid_urn("URN:IHO:S100:client-01"));
  CHECK(!s100::is_valid_urn("http://example.org"));
  CHECK(!s100::is_valid_urn("urn::missing-nid"));
  CHECK(!s100::is_valid_urn("urn:iho:"));
  CHECK(!s100::is_valid_urn("urn:iho:has space"));

  CHECK(s100::is_valid_x667_uuid("550e8400-e29b-41d4-a716-446655440000"));
  CHECK(s100::is_valid_x667_uuid("urn:uuid:550e8400-e29b-41d4-a716-446655440000"));
  CHECK(s100::is_valid_x667_uuid("URN:UUID:ABCDEF01-2345-6789-abcd-ef0123456789"));
  CHECK(!s100::is_valid_x667_uuid("550e8400-e29b-41d4-a716-44665544000"));
  CHECK(!s100::is_valid_x667_uuid("550e8400-e29b-41d4-a716-44665544000g"));
  CHECK(!s100::is_valid_x667_uuid(""));

  // 2. Clean PASS scenario + parameter encoding override + full session lifecycle
  {
    s100::OnlineDataExchangeSpec spec;
    spec.session_timeout_sec = 300;
    spec.services.push_back(make_valid_service());

    const std::string sid = "550e8400-e29b-41d4-a716-446655440000";
    spec.events = {
        {100, s100::OdxEventType::StartSession, "svc1", "urn:mrn:iho:ship:01", sid, "", "", ""},
        {250, s100::OdxEventType::KeepAlive, "svc1", "", sid, "", "", ""},
        {400, s100::OdxEventType::GetMetaData, "svc1", "", sid, "", "EXSET-2026-01", ""},
        {500, s100::OdxEventType::InvokeOperation, "svc1", "", sid, "GetDataset", "", ""},
        {600, s100::OdxEventType::EndSession, "svc1", "", sid, "", "", ""},
    };

    const auto r = s100::evaluate_online_data_exchange(spec);
    CHECK(r.verdict == s100::OdxVerdict::Pass);
    CHECK(r.service_valid);
    CHECK(r.blocking_issue_count == 0);
    CHECK(r.warning_issue_count == 0);
    CHECK(r.ok_event_count == 5);
    CHECK(r.rejected_event_count == 0);
    CHECK(r.resolved_parameters.size() == 2);
    CHECK(r.resolved_parameters[0].effective_encoding == "JSON");
    CHECK(!r.resolved_parameters[0].overridden);
    CHECK(r.resolved_parameters[1].effective_encoding == "ISO8211");
    CHECK(r.resolved_parameters[1].overridden);
    CHECK(r.event_results[3].effective_encodings.size() == 2);
    CHECK(r.event_results[3].effective_encodings[1] == "ISO8211");
    CHECK(r.sessions.size() == 1);
    CHECK(r.sessions[0].state == s100::OdxSessionState::Closed);
    CHECK(r.sessions[0].keep_alive_count == 1);
    CHECK(r.sessions[0].operation_count == 2);

    const std::string txt = s100::format_online_data_exchange_text(r);
    CHECK(txt.find("verdict=PASS") != std::string::npos);
    CHECK(txt.find("ISO8211") != std::string::npos);
  }

  // 3. Service validation issues: duplicate (name, version), missing requirement,
  //    operatedDataset vs operatesOn conflict, missing interfaceDescription,
  //    invalid multiplicity, missing SessionOriented ops
  {
    s100::OnlineDataExchangeSpec spec;
    spec.session_timeout_sec = 300;
    auto s1 = make_valid_service("s1", "DupSvc", "1.0");
    auto s2 = make_valid_service("s2", "DupSvc", "1.0");
    s2.requirements.clear();
    s2.identification.operates_on.push_back("101AA00DS0008");  // conflict!
    s2.interfaces[0].interface_descriptions.clear();
    s2.interfaces[0].operations.pop_back();  // remove GetDataset
    s2.interfaces[0].operations.pop_back();  // remove EndSession -> MissingSessionOperation
    s2.interfaces[0].operations[0].parameters.push_back(
        s100::OdxParameterBinding{"bad", s100::OdxDirectionKind::In, 3, 1, ""});
    spec.services = {s1, s2};

    const auto r = s100::evaluate_online_data_exchange(spec);
    CHECK(r.verdict == s100::OdxVerdict::ServiceInvalid);
    CHECK(!r.service_valid);
    CHECK(r.blocking_issue_count >= 5);
    auto has_code = [&r](const char* c) {
      for (const auto& i : r.issues) {
        if (i.code == c) return true;
      }
      return false;
    };
    CHECK(has_code("DuplicateServiceVersion"));
    CHECK(has_code("MissingRequirement"));
    CHECK(has_code("OperatedResourceConflict"));
    CHECK(has_code("MissingInterfaceDescription"));
    CHECK(has_code("InvalidMultiplicity"));
    CHECK(has_code("MissingSessionOperation"));
  }

  // 4. Degraded warnings: Deprecated / Provisional / MissingConsumerInterface + tech default encoding
  {
    s100::OnlineDataExchangeSpec spec;
    auto s1 = make_valid_service("s1", "WarnSvc", "2.0");
    s1.status = s100::OdxStatusType::Deprecated;
    s1.interfaces[0].technology = s100::OdxServiceTechnology::Soap;
    s1.interfaces[0].encoding.clear();
    s1.interfaces[0].exchange_pattern = s100::OdxExchangePattern::RequestCallback;
    s1.interfaces[0].has_consumer_interface = false;
    spec.services.push_back(s1);

    const auto r = s100::evaluate_online_data_exchange(spec);
    CHECK(r.verdict == s100::OdxVerdict::Degraded);
    CHECK(r.service_valid);
    CHECK(r.warning_issue_count == 2);
    CHECK(r.resolved_parameters[0].effective_encoding == "XML");
  }

  // 5. Session rejection paths: Deleted service, bad URN, empty login, bad UUID,
  //    timeout expiry, empty metadata ref, unknown op, call after EndSession
  {
    s100::OnlineDataExchangeSpec spec;
    spec.session_timeout_sec = 60;
    auto s_del = make_valid_service("del", "OldSvc", "1.0");
    s_del.status = s100::OdxStatusType::Deleted;
    auto s_ok = make_valid_service("ok", "LiveSvc", "1.0");
    spec.services = {s_del, s_ok};

    const std::string sid1 = "550e8400-e29b-41d4-a716-446655440001";
    const std::string sid2 = "550e8400-e29b-41d4-a716-446655440002";
    spec.events = {
        {10, s100::OdxEventType::StartSession, "del", "urn:iho:client:1", sid1, "", "", ""},
        {20, s100::OdxEventType::StartSession, "ok", "bad-urn", sid1, "", "", ""},
        {30, s100::OdxEventType::StartSession, "ok", "urn:iho:client:1", "", "", "", "bad creds"},
        {40, s100::OdxEventType::StartSession, "ok", "urn:iho:client:1", "not-a-uuid", "", "", ""},
        {50, s100::OdxEventType::StartSession, "ok", "urn:iho:client:1", sid1, "", "", ""},
        {60, s100::OdxEventType::GetMetaData, "ok", "", sid1, "", "", ""},
        {70, s100::OdxEventType::InvokeOperation, "ok", "", sid1, "NoSuchOp", "", ""},
        {200, s100::OdxEventType::KeepAlive, "ok", "", sid1, "", "", ""},
        {210, s100::OdxEventType::StartSession, "ok", "urn:iho:client:2", sid2, "", "", ""},
        {220, s100::OdxEventType::EndSession, "ok", "", sid2, "", "", ""},
        {230, s100::OdxEventType::InvokeOperation, "ok", "", sid2, "GetDataset", "", ""},
    };

    const auto r = s100::evaluate_online_data_exchange(spec);
    CHECK(r.verdict == s100::OdxVerdict::SessionRejected);
    CHECK(r.event_results[0].disposition == s100::OdxEventDisposition::ServiceDeleted);
    CHECK(r.event_results[1].disposition == s100::OdxEventDisposition::InvalidRequesterUrn);
    CHECK(r.event_results[2].disposition == s100::OdxEventDisposition::LoginFailed);
    CHECK(r.event_results[3].disposition == s100::OdxEventDisposition::InvalidSessionUuid);
    CHECK(r.event_results[4].disposition == s100::OdxEventDisposition::Ok);
    CHECK(r.event_results[5].disposition == s100::OdxEventDisposition::EmptyExchangeSetMetadata);
    CHECK(r.event_results[6].disposition == s100::OdxEventDisposition::UnknownOperation);
    CHECK(r.event_results[7].disposition == s100::OdxEventDisposition::SessionExpired);
    CHECK(r.event_results[8].disposition == s100::OdxEventDisposition::Ok);
    CHECK(r.event_results[9].disposition == s100::OdxEventDisposition::Ok);
    CHECK(r.event_results[10].disposition == s100::OdxEventDisposition::SessionClosed);
  }

  // 6. INI parsing valid & invalid paths
  {
    const std::string valid_ini = R"(
[odx]
session_timeout_sec = 120

[service.s101_odx]
name = S101_Online_Service
version = 1.2.0
status = Released
comm_mode = SessionOriented
service_type = S100_OnlineExchange
operated_datasets = 101AA00DS0008
operates_on = 101AA00DS0009

[requirement.r1]
service = s101_odx
name = AuthSession
text = Manage sessions via UUID
rationale = S-100 Part 14 compliance

[interface.rest_v1]
service = s101_odx
technology = Rest
interface_descriptions = https://example.org/s101/v1.yaml
exchange_pattern = RequestResponse
encoding = JSON

[operation.StartSession]
interface = rest_v1
[operation.KeepAlive]
interface = rest_v1
[operation.GetMetaData]
interface = rest_v1
[operation.EndSession]
interface = rest_v1
[operation.GetDataset]
interface = rest_v1

[param.p_ds]
operation = GetDataset
name = datasetId
direction = In
min_occurs = 1
max_occurs = 1

[param.p_bin]
operation = GetDataset
name = payload
direction = Return
min_occurs = 1
max_occurs = *
encoding = ISO8211

[event.e1]
service = s101_odx
timestamp_sec = 10
type = StartSession
requester_urn = urn:mrn:iho:ship:99
session_id = 550e8400-e29b-41d4-a716-446655440099

[event.e2]
service = s101_odx
timestamp_sec = 40
type = InvokeOperation
session_id = 550e8400-e29b-41d4-a716-446655440099
operation_name = GetDataset

[event.e3]
service = s101_odx
timestamp_sec = 80
type = EndSession
session_id = 550e8400-e29b-41d4-a716-446655440099
)";
    s100::OnlineDataExchangeSpec spec;
    std::string err;
    CHECK(s100::parse_online_data_exchange_ini(valid_ini, &spec, &err));
    const auto r = s100::evaluate_online_data_exchange(spec);
    CHECK(r.verdict == s100::OdxVerdict::Pass);
    CHECK(r.ok_event_count == 3);

    // Invalid timeout
    CHECK(!s100::parse_online_data_exchange_ini("[odx]\nsession_timeout_sec=0\n[service.a]\nname=A\n", &spec, &err));
    // Unknown section
    CHECK(!s100::parse_online_data_exchange_ini("[bogus.x]\na=1\n", &spec, &err));
    // Dangling service ref
    CHECK(!s100::parse_online_data_exchange_ini("[service.a]\nname=A\n[interface.i1]\nservice=missing\n", &spec, &err));
    // Missing file
    CHECK(!s100::load_online_data_exchange_spec("/nonexistent/odx_spec.ini", &spec, &err));
  }

  std::printf("s100_online_data_exchange: ALL CHECKS PASSED\n");
  return 0;
}
