#include "s100/dataset_updating.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <sstream>
#include <unordered_map>

namespace s100 {

namespace {

const char* kNotUpToDateText = "Chart information not up to date";

std::string trim(std::string_view sv) {
  std::size_t a = 0;
  while (a < sv.size() && std::isspace(static_cast<unsigned char>(sv[a]))) ++a;
  std::size_t b = sv.size();
  while (b > a && std::isspace(static_cast<unsigned char>(sv[b - 1]))) --b;
  return std::string(sv.substr(a, b - a));
}

std::string to_lower(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

bool parse_bool(const std::string& v, bool* out) {
  const std::string low = to_lower(trim(v));
  if (low == "true" || low == "1" || low == "yes" || low == "on") {
    *out = true;
    return true;
  }
  if (low == "false" || low == "0" || low == "no" || low == "off") {
    *out = false;
    return true;
  }
  return false;
}

bool parse_int(const std::string& v, int* out) {
  const std::string t = trim(v);
  if (t.empty()) return false;
  try {
    std::size_t idx = 0;
    const int val = std::stoi(t, &idx);
    if (idx != t.size()) return false;
    *out = val;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_cancelled_policy(const std::string& v, CancelledDatasetPolicy* out) {
  const std::string low = to_lower(trim(v));
  if (low == "block_view") {
    *out = CancelledDatasetPolicy::BlockView;
    return true;
  }
  if (low == "view_with_warning") {
    *out = CancelledDatasetPolicy::ViewWithWarning;
    return true;
  }
  return false;
}

bool parse_app_type(const std::string& v, UpdateApplicationType* out) {
  const std::string low = to_lower(trim(v));
  if (low == "automatic" || low == "auto") {
    *out = UpdateApplicationType::Automatic;
    return true;
  }
  if (low == "manual") {
    *out = UpdateApplicationType::Manual;
    return true;
  }
  return false;
}

bool parse_purpose(const std::string& v, DatasetPurpose* out) {
  const std::string low = to_lower(trim(v));
  if (low == "new_dataset" || low == "newdataset") {
    *out = DatasetPurpose::NewDataset;
    return true;
  }
  if (low == "new_edition" || low == "newedition") {
    *out = DatasetPurpose::NewEdition;
    return true;
  }
  if (low == "update") {
    *out = DatasetPurpose::Update;
    return true;
  }
  if (low == "reissue") {
    *out = DatasetPurpose::Reissue;
    return true;
  }
  if (low == "cancellation" || low == "cancel") {
    *out = DatasetPurpose::Cancellation;
    return true;
  }
  if (low == "termination" || low == "terminate") {
    *out = DatasetPurpose::Termination;
    return true;
  }
  return false;
}

bool parse_secom_status(const std::string& v, SecomSubscriptionStatus* out) {
  const std::string low = to_lower(trim(v));
  if (low == "unsubscribed") {
    *out = SecomSubscriptionStatus::Unsubscribed;
    return true;
  }
  if (low == "pending") {
    *out = SecomSubscriptionStatus::Pending;
    return true;
  }
  if (low == "active") {
    *out = SecomSubscriptionStatus::Active;
    return true;
  }
  if (low == "suspended") {
    *out = SecomSubscriptionStatus::Suspended;
    return true;
  }
  if (low == "expired") {
    *out = SecomSubscriptionStatus::Expired;
    return true;
  }
  return false;
}

const char* policy_name(CancelledDatasetPolicy p) {
  return p == CancelledDatasetPolicy::BlockView ? "block_view" : "view_with_warning";
}

const char* app_type_name(UpdateApplicationType t) {
  return t == UpdateApplicationType::Automatic ? "Automatic" : "Manual";
}

const char* purpose_name(DatasetPurpose p) {
  switch (p) {
    case DatasetPurpose::NewDataset: return "NewDataset";
    case DatasetPurpose::NewEdition: return "NewEdition";
    case DatasetPurpose::Update: return "Update";
    case DatasetPurpose::Reissue: return "Reissue";
    case DatasetPurpose::Cancellation: return "Cancellation";
    case DatasetPurpose::Termination: return "Termination";
  }
  return "Update";
}

const char* disposition_name(UpdateDisposition d) {
  switch (d) {
    case UpdateDisposition::Applied: return "Applied";
    case UpdateDisposition::RejectedAuthIntegrity: return "RejectedAuthIntegrity";
    case UpdateDisposition::RejectedSequenceGap: return "RejectedSequenceGap";
    case UpdateDisposition::RejectedDuplicateOrStale: return "RejectedDuplicateOrStale";
    case UpdateDisposition::DiscardedNotInSysdb: return "DiscardedNotInSysdb";
    case UpdateDisposition::CancelledBlocked: return "CancelledBlocked";
    case UpdateDisposition::CancelledViewWithWarning: return "CancelledViewWithWarning";
  }
  return "Applied";
}

const char* verdict_name(DatasetUpdatingVerdict v) {
  switch (v) {
    case DatasetUpdatingVerdict::Pass: return "PASS";
    case DatasetUpdatingVerdict::PassWithNotices: return "PASS_WITH_NOTICES";
    case DatasetUpdatingVerdict::AttentionRequired: return "ATTENTION_REQUIRED";
  }
  return "ATTENTION_REQUIRED";
}

std::string make_cancelled_warning(const std::string& dataset_id) {
  return "Dataset " + dataset_id +
         " has been cancelled and may not be up to date. Under no circumstances should it be used for primary navigation";
}

}  // namespace

DatasetUpdatingReport evaluate_dataset_updating(const DatasetUpdatingSpec& spec) {
  DatasetUpdatingReport rep;
  rep.cancelled_policy = spec.cancelled_policy;

  // Build mutable SysDB map (preserving deterministic order via std::map).
  std::map<std::string, SysdbDatasetState> sysdb;
  for (const auto& ds : spec.initial_sysdb) {
    if (!ds.dataset_id.empty()) {
      sysdb[ds.dataset_id] = ds;
    }
  }

  // SECOM service statistics and lookup.
  rep.secom_total_services = spec.secom_services.size();
  std::unordered_map<std::string, const SecomServiceEntry*> secom_by_id;
  for (const auto& svc : spec.secom_services) {
    if (svc.selected) ++rep.secom_selected_services;
    if (svc.subscription_status == SecomSubscriptionStatus::Active) {
      ++rep.secom_active_subscriptions;
    }
    if (!svc.service_id.empty()) {
      secom_by_id[svc.service_id] = &svc;
    }
  }

  auto mark_not_up_to_date = [&](const std::string& dataset_id) {
    auto it = sysdb.find(dataset_id);
    if (it == sysdb.end()) return;
    if (it->second.in_use_displayed || it->second.in_use_largest_scale_alert) {
      rep.not_up_to_date_indication = true;
      rep.not_up_to_date_text = kNotUpToDateText;
      if (std::find(rep.not_up_to_date_datasets.begin(),
                    rep.not_up_to_date_datasets.end(),
                    dataset_id) == rep.not_up_to_date_datasets.end()) {
        rep.not_up_to_date_datasets.push_back(dataset_id);
      }
    }
  };

  struct AuthAgg {
    std::vector<int> update_numbers;
    std::map<std::string, AffectedDatasetSummary> datasets;
  };
  std::map<std::string, AuthAgg> auth_agg;

  auto record_authority_summary = [&](const DatasetUpdateEvent& ev,
                                      const std::string& fallback_authority) {
    const std::string auth =
        !ev.issuing_authority.empty() ? ev.issuing_authority : fallback_authority;
    const std::string key = auth.empty() ? "UNKNOWN" : auth;
    auto& agg = auth_agg[key];
    agg.update_numbers.push_back(ev.update_number);
    auto& ds = agg.datasets[ev.dataset_id];
    ds.dataset_id = ev.dataset_id;
    ds.edition_number = ev.edition_number;
    ds.issue_date = ev.issue_date;
    ++ds.update_count;
    ds.update_numbers.push_back(ev.update_number);
  };

  std::size_t auth_fail_count = 0;

  for (const auto& ev : spec.events) {
    UpdateLogEntry log;
    log.applied_at = ev.applied_at;
    log.dataset_id = ev.dataset_id;
    log.product_spec = ev.product_spec;
    log.edition_number = ev.edition_number;
    log.update_number = ev.update_number;
    log.application_type = ev.application_type;
    log.purpose = ev.purpose;

    // 1) §20.4.3.3 Part 15 authentication/integrity gate MUST run first.
    if (!ev.auth_integrity_passed) {
      log.disposition = UpdateDisposition::RejectedAuthIntegrity;
      log.applied = false;
      if (!ev.sse_code.empty()) log.anomalies.push_back(ev.sse_code);
      if (!ev.anomaly_detail.empty()) log.anomalies.push_back(ev.anomaly_detail);
      if (log.anomalies.empty()) {
        log.anomalies.push_back("Part 15 authentication/integrity verification failed");
      }
      ++rep.rejected_count;
      ++auth_fail_count;
      mark_not_up_to_date(ev.dataset_id);
      rep.log_entries.push_back(std::move(log));
      continue;
    }

    // Helper for SECOM receipt acknowledgement on received & accepted events.
    auto maybe_ack_secom = [&]() {
      if (ev.secom_service_id.empty()) return;
      auto sit = secom_by_id.find(ev.secom_service_id);
      if (sit != secom_by_id.end() && sit->second->selected &&
          sit->second->subscription_status == SecomSubscriptionStatus::Active) {
        SecomReceiptAck ack;
        ack.service_id = ev.secom_service_id;
        ack.dataset_id = ev.dataset_id;
        ack.edition_number = ev.edition_number;
        ack.update_number = ev.update_number;
        ack.acknowledged_at = ev.applied_at;
        ack.acknowledged = true;
        rep.secom_receipt_acks.push_back(std::move(ack));
      }
    };

    auto it = sysdb.find(ev.dataset_id);
    const std::string existing_auth =
        (it != sysdb.end()) ? it->second.issuing_authority : std::string{};

    if (ev.purpose == DatasetPurpose::NewDataset) {
      if (it != sysdb.end() && !it->second.cancelled && !it->second.terminated &&
          (it->second.edition_number > ev.edition_number ||
           (it->second.edition_number == ev.edition_number &&
            it->second.update_number >= ev.update_number))) {
        log.disposition = UpdateDisposition::RejectedDuplicateOrStale;
        log.applied = false;
        log.anomalies.push_back("Dataset already exists in SysDB at same or newer edition/update");
        ++rep.rejected_count;
      } else {
        SysdbDatasetState ns;
        ns.dataset_id = ev.dataset_id;
        ns.product_spec = ev.product_spec;
        ns.issuing_authority = ev.issuing_authority;
        ns.edition_number = ev.edition_number;
        ns.update_number = ev.update_number;
        ns.issue_date = ev.issue_date;
        ns.sequential_updating = true;
        ns.cancelled = false;
        ns.terminated = false;
        sysdb[ev.dataset_id] = ns;
        log.disposition = UpdateDisposition::Applied;
        log.applied = true;
        ++rep.applied_count;
        record_authority_summary(ev, existing_auth);
        maybe_ack_secom();
      }
    } else if (ev.purpose == DatasetPurpose::NewEdition) {
      if (it != sysdb.end() && ev.edition_number <= it->second.edition_number) {
        log.disposition = UpdateDisposition::RejectedDuplicateOrStale;
        log.applied = false;
        log.anomalies.push_back("NewEdition edition_number is not newer than current SysDB edition");
        ++rep.rejected_count;
      } else {
        SysdbDatasetState ns = (it != sysdb.end()) ? it->second : SysdbDatasetState{};
        ns.dataset_id = ev.dataset_id;
        if (!ev.product_spec.empty()) ns.product_spec = ev.product_spec;
        if (!ev.issuing_authority.empty()) ns.issuing_authority = ev.issuing_authority;
        ns.edition_number = ev.edition_number;
        ns.update_number = ev.update_number;
        ns.issue_date = ev.issue_date;
        ns.cancelled = false;
        ns.terminated = false;
        sysdb[ev.dataset_id] = ns;
        log.disposition = UpdateDisposition::Applied;
        log.applied = true;
        ++rep.applied_count;
        record_authority_summary(ev, existing_auth);
        maybe_ack_secom();
      }
    } else if (ev.purpose == DatasetPurpose::Reissue) {
      SysdbDatasetState ns = (it != sysdb.end()) ? it->second : SysdbDatasetState{};
      ns.dataset_id = ev.dataset_id;
      if (!ev.product_spec.empty()) ns.product_spec = ev.product_spec;
      if (!ev.issuing_authority.empty()) ns.issuing_authority = ev.issuing_authority;
      ns.edition_number = ev.edition_number;
      ns.update_number = ev.update_number;
      ns.issue_date = ev.issue_date;
      ns.cancelled = false;
      ns.terminated = false;
      sysdb[ev.dataset_id] = ns;
      log.disposition = UpdateDisposition::Applied;
      log.applied = true;
      ++rep.applied_count;
      record_authority_summary(ev, existing_auth);
      maybe_ack_secom();
    } else if (ev.purpose == DatasetPurpose::Cancellation) {
      SysdbDatasetState ns = (it != sysdb.end()) ? it->second : SysdbDatasetState{};
      ns.dataset_id = ev.dataset_id;
      if (!ev.product_spec.empty()) ns.product_spec = ev.product_spec;
      if (!ev.issuing_authority.empty()) ns.issuing_authority = ev.issuing_authority;
      ns.edition_number = ev.edition_number;
      ns.update_number = ev.update_number;
      if (!ev.issue_date.empty()) ns.issue_date = ev.issue_date;
      ns.cancelled = true;
      sysdb[ev.dataset_id] = ns;

      CancelledDatasetNotice cn;
      cn.dataset_id = ev.dataset_id;
      if (spec.cancelled_policy == CancelledDatasetPolicy::BlockView) {
        log.disposition = UpdateDisposition::CancelledBlocked;
        cn.viewable = false;
      } else {
        log.disposition = UpdateDisposition::CancelledViewWithWarning;
        cn.viewable = true;
        cn.warning_message = make_cancelled_warning(ev.dataset_id);
      }
      rep.cancelled_notices.push_back(std::move(cn));
      log.applied = true;
      ++rep.applied_count;
      ++rep.cancelled_count;
      record_authority_summary(ev, existing_auth);
      maybe_ack_secom();
    } else if (ev.purpose == DatasetPurpose::Termination) {
      SysdbDatasetState ns = (it != sysdb.end()) ? it->second : SysdbDatasetState{};
      ns.dataset_id = ev.dataset_id;
      if (!ev.product_spec.empty()) ns.product_spec = ev.product_spec;
      if (!ev.issuing_authority.empty()) ns.issuing_authority = ev.issuing_authority;
      ns.edition_number = ev.edition_number;
      ns.update_number = ev.update_number;
      if (!ev.issue_date.empty()) ns.issue_date = ev.issue_date;
      ns.terminated = true;
      sysdb[ev.dataset_id] = ns;
      log.disposition = UpdateDisposition::Applied;
      log.applied = true;
      ++rep.applied_count;
      record_authority_summary(ev, existing_auth);
      maybe_ack_secom();
    } else {
      // DatasetPurpose::Update
      if (it == sysdb.end()) {
        // §20.4.3.4 Discard update for dataset not in SysDB (do NOT trigger not_up_to_date).
        log.disposition = UpdateDisposition::DiscardedNotInSysdb;
        log.applied = false;
        log.anomalies.push_back("Dataset not present in SysDB; update discarded");
        ++rep.discarded_count;
      } else if (it->second.terminated) {
        log.disposition = UpdateDisposition::RejectedDuplicateOrStale;
        log.applied = false;
        log.anomalies.push_back("Dataset terminated; subsequent Update rejected");
        ++rep.rejected_count;
        mark_not_up_to_date(ev.dataset_id);
      } else if (ev.edition_number < it->second.edition_number) {
        log.disposition = UpdateDisposition::RejectedDuplicateOrStale;
        log.applied = false;
        log.anomalies.push_back("Stale edition_number older than SysDB");
        ++rep.rejected_count;
      } else if (ev.edition_number > it->second.edition_number) {
        log.disposition = UpdateDisposition::RejectedSequenceGap;
        log.applied = false;
        log.anomalies.push_back("Edition gap: SysDB at edition " +
                                std::to_string(it->second.edition_number) + ", update is edition " +
                                std::to_string(ev.edition_number));
        ++rep.rejected_count;
        mark_not_up_to_date(ev.dataset_id);
      } else {
        // Same edition: order strictly by (edition_number, update_number), NEVER issue_date.
        if (it->second.sequential_updating) {
          if (ev.update_number == it->second.update_number + 1) {
            it->second.update_number = ev.update_number;
            if (!ev.issue_date.empty()) it->second.issue_date = ev.issue_date;
            log.disposition = UpdateDisposition::Applied;
            log.applied = true;
            ++rep.applied_count;
            record_authority_summary(ev, existing_auth);
            maybe_ack_secom();
          } else if (ev.update_number > it->second.update_number + 1) {
            log.disposition = UpdateDisposition::RejectedSequenceGap;
            log.applied = false;
            log.anomalies.push_back("Sequence gap: expected update " +
                                    std::to_string(it->second.update_number + 1) + ", got " +
                                    std::to_string(ev.update_number));
            ++rep.rejected_count;
            mark_not_up_to_date(ev.dataset_id);
          } else {
            log.disposition = UpdateDisposition::RejectedDuplicateOrStale;
            log.applied = false;
            log.anomalies.push_back("Duplicate or stale update_number " +
                                    std::to_string(ev.update_number));
            ++rep.rejected_count;
          }
        } else {
          if (ev.update_number <= it->second.update_number) {
            log.disposition = UpdateDisposition::RejectedDuplicateOrStale;
            log.applied = false;
            log.anomalies.push_back("Duplicate or stale update_number " +
                                    std::to_string(ev.update_number));
            ++rep.rejected_count;
          } else {
            it->second.update_number = ev.update_number;
            if (!ev.issue_date.empty()) it->second.issue_date = ev.issue_date;
            log.disposition = UpdateDisposition::Applied;
            log.applied = true;
            ++rep.applied_count;
            record_authority_summary(ev, existing_auth);
            maybe_ack_secom();
          }
        }
      }
    }

    if (!ev.anomaly_detail.empty() && log.anomalies.empty()) {
      log.anomalies.push_back(ev.anomaly_detail);
    }
    rep.log_entries.push_back(std::move(log));
  }

  if (auth_fail_count > 0 && spec.combine_auth_integrity_notices) {
    rep.combined_auth_integrity_notice =
        "Part 15 authentication/integrity verification failed for " +
        std::to_string(auth_fail_count) +
        " update(s); all anomalies recorded individually in Update Log File";
  }

  for (auto& [auth, agg] : auth_agg) {
    AuthoritySummaryReport asr;
    asr.issuing_authority = auth;
    asr.update_numbers = std::move(agg.update_numbers);
    for (auto& [id, ds] : agg.datasets) {
      asr.affected_datasets.push_back(std::move(ds));
    }
    rep.authority_summaries.push_back(std::move(asr));
  }

  for (auto& [id, ds] : sysdb) {
    rep.final_sysdb.push_back(std::move(ds));
  }

  if (rep.not_up_to_date_indication || rep.rejected_count > 0) {
    rep.verdict = DatasetUpdatingVerdict::AttentionRequired;
  } else if (rep.discarded_count > 0 || rep.cancelled_count > 0) {
    rep.verdict = DatasetUpdatingVerdict::PassWithNotices;
  } else {
    rep.verdict = DatasetUpdatingVerdict::Pass;
  }

  return rep;
}

bool parse_dataset_updating_ini(std::string_view text,
                                DatasetUpdatingSpec* out,
                                std::string* error) {
  if (!out) {
    if (error) *error = "null DatasetUpdatingSpec output pointer";
    return false;
  }

  std::string body(text);
  if (body.size() >= 3 &&
      static_cast<unsigned char>(body[0]) == 0xEF &&
      static_cast<unsigned char>(body[1]) == 0xBB &&
      static_cast<unsigned char>(body[2]) == 0xBF) {
    body.erase(0, 3);
  }

  DatasetUpdatingSpec spec;
  enum class Sec { None, Policy, Sysdb, Event, Secom };
  Sec sec = Sec::None;
  SysdbDatasetState cur_sysdb;
  DatasetUpdateEvent cur_event;
  SecomServiceEntry cur_secom;

  auto flush = [&]() -> bool {
    if (sec == Sec::Sysdb) {
      if (cur_sysdb.dataset_id.empty()) {
        if (error) *error = "[sysdb.*] section missing dataset_id";
        return false;
      }
      spec.initial_sysdb.push_back(cur_sysdb);
      cur_sysdb = SysdbDatasetState{};
    } else if (sec == Sec::Event) {
      if (cur_event.applied_at.empty() || cur_event.dataset_id.empty()) {
        if (error) *error = "[event.*] section missing required applied_at or dataset_id";
        return false;
      }
      spec.events.push_back(cur_event);
      cur_event = DatasetUpdateEvent{};
    } else if (sec == Sec::Secom) {
      if (cur_secom.service_id.empty()) {
        if (error) *error = "[secom.*] section missing service_id";
        return false;
      }
      spec.secom_services.push_back(cur_secom);
      cur_secom = SecomServiceEntry{};
    }
    return true;
  };

  std::istringstream iss(body);
  std::string raw_line;
  int line_no = 0;
  while (std::getline(iss, raw_line)) {
    ++line_no;
    const std::string line = trim(raw_line);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      if (!flush()) return false;
      const std::string raw_sec = trim(std::string_view(line).substr(1, line.size() - 2));
      const std::string low_sec = to_lower(raw_sec);
      if (low_sec == "policy") {
        sec = Sec::Policy;
      } else if (low_sec.rfind("sysdb.", 0) == 0 && raw_sec.size() > 6) {
        sec = Sec::Sysdb;
        cur_sysdb = SysdbDatasetState{};
      } else if (low_sec.rfind("event.", 0) == 0 && raw_sec.size() > 6) {
        sec = Sec::Event;
        cur_event = DatasetUpdateEvent{};
      } else if (low_sec.rfind("secom.", 0) == 0 && raw_sec.size() > 6) {
        sec = Sec::Secom;
        cur_secom = SecomServiceEntry{};
      } else {
        if (error) *error = "unknown section [" + raw_sec + "] at line " + std::to_string(line_no);
        return false;
      }
      continue;
    }

    if (sec == Sec::None) {
      if (error) *error = "key-value outside section at line " + std::to_string(line_no);
      return false;
    }
    const std::size_t eq = line.find('=');
    if (eq == std::string::npos) {
      if (error) *error = "malformed line (missing '=') at line " + std::to_string(line_no);
      return false;
    }
    const std::string key = to_lower(trim(std::string_view(line).substr(0, eq)));
    const std::string val = trim(std::string_view(line).substr(eq + 1));

    if (sec == Sec::Policy) {
      if (key == "cancelled_policy") {
        if (!parse_cancelled_policy(val, &spec.cancelled_policy)) {
          if (error) *error = "invalid cancelled_policy '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "combine_auth_notices" || key == "combine_auth_integrity_notices") {
        if (!parse_bool(val, &spec.combine_auth_integrity_notices)) {
          if (error) *error = "invalid combine_auth_notices '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else {
        if (error) *error = "unknown [policy] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Sec::Sysdb) {
      if (key == "dataset_id") {
        cur_sysdb.dataset_id = val;
      } else if (key == "product_spec") {
        cur_sysdb.product_spec = val;
      } else if (key == "issuing_authority") {
        cur_sysdb.issuing_authority = val;
      } else if (key == "edition_number") {
        if (!parse_int(val, &cur_sysdb.edition_number) || cur_sysdb.edition_number < 0) {
          if (error) *error = "invalid edition_number '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "update_number") {
        if (!parse_int(val, &cur_sysdb.update_number) || cur_sysdb.update_number < 0) {
          if (error) *error = "invalid update_number '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "issue_date") {
        cur_sysdb.issue_date = val;
      } else if (key == "in_use_displayed") {
        if (!parse_bool(val, &cur_sysdb.in_use_displayed)) {
          if (error) *error = "invalid in_use_displayed '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "in_use_largest_scale_alert") {
        if (!parse_bool(val, &cur_sysdb.in_use_largest_scale_alert)) {
          if (error) *error = "invalid in_use_largest_scale_alert '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "sequential_updating") {
        if (!parse_bool(val, &cur_sysdb.sequential_updating)) {
          if (error) *error = "invalid sequential_updating '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "cancelled") {
        if (!parse_bool(val, &cur_sysdb.cancelled)) {
          if (error) *error = "invalid cancelled '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "terminated") {
        if (!parse_bool(val, &cur_sysdb.terminated)) {
          if (error) *error = "invalid terminated '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else {
        if (error) *error = "unknown [sysdb.*] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Sec::Event) {
      if (key == "applied_at") {
        cur_event.applied_at = val;
      } else if (key == "dataset_id") {
        cur_event.dataset_id = val;
      } else if (key == "product_spec") {
        cur_event.product_spec = val;
      } else if (key == "issuing_authority") {
        cur_event.issuing_authority = val;
      } else if (key == "purpose") {
        if (!parse_purpose(val, &cur_event.purpose)) {
          if (error) *error = "invalid purpose '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "edition_number") {
        if (!parse_int(val, &cur_event.edition_number) || cur_event.edition_number < 0) {
          if (error) *error = "invalid edition_number '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "update_number") {
        if (!parse_int(val, &cur_event.update_number) || cur_event.update_number < 0) {
          if (error) *error = "invalid update_number '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "issue_date") {
        cur_event.issue_date = val;
      } else if (key == "application_type") {
        if (!parse_app_type(val, &cur_event.application_type)) {
          if (error) *error = "invalid application_type '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "auth_integrity_passed") {
        if (!parse_bool(val, &cur_event.auth_integrity_passed)) {
          if (error) *error = "invalid auth_integrity_passed '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "sse_code") {
        cur_event.sse_code = val;
      } else if (key == "anomaly_detail") {
        cur_event.anomaly_detail = val;
      } else if (key == "secom_service_id") {
        cur_event.secom_service_id = val;
      } else {
        if (error) *error = "unknown [event.*] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Sec::Secom) {
      if (key == "service_id") {
        cur_secom.service_id = val;
      } else if (key == "service_name") {
        cur_secom.service_name = val;
      } else if (key == "product_spec") {
        cur_secom.product_spec = val;
      } else if (key == "issuing_authority") {
        cur_secom.issuing_authority = val;
      } else if (key == "selected") {
        if (!parse_bool(val, &cur_secom.selected)) {
          if (error) *error = "invalid selected '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "subscription_status") {
        if (!parse_secom_status(val, &cur_secom.subscription_status)) {
          if (error) *error = "invalid subscription_status '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "endpoint_uri") {
        cur_secom.endpoint_uri = val;
      } else {
        if (error) *error = "unknown [secom.*] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    }
  }

  if (!flush()) return false;
  if (spec.events.empty()) {
    if (error) *error = "missing required [event.*] section (at least one required)";
    return false;
  }

  *out = std::move(spec);
  return true;
}

bool load_dataset_updating_spec(const std::filesystem::path& path,
                                DatasetUpdatingSpec* out,
                                std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    if (error) *error = "unable to open dataset updating spec file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_dataset_updating_ini(oss.str(), out, error);
}

std::string format_dataset_updating_text(const DatasetUpdatingReport& report) {
  std::ostringstream oss;
  oss << "IHO S-98 DATASET UPDATING REPORT\n";
  oss << "verdict=" << verdict_name(report.verdict)
      << " cancelled_policy=" << policy_name(report.cancelled_policy) << "\n";
  oss << "applied=" << report.applied_count
      << " rejected=" << report.rejected_count
      << " discarded=" << report.discarded_count
      << " cancelled=" << report.cancelled_count << "\n";
  oss << "not_up_to_date=" << (report.not_up_to_date_indication ? "true" : "false");
  if (report.not_up_to_date_indication) {
    oss << " text=\"" << report.not_up_to_date_text << "\"";
  }
  oss << "\n";
  if (!report.combined_auth_integrity_notice.empty()) {
    oss << "combined_auth_notice=" << report.combined_auth_integrity_notice << "\n";
  }
  oss << "secom_services=" << report.secom_total_services
      << " selected=" << report.secom_selected_services
      << " active=" << report.secom_active_subscriptions
      << " acks=" << report.secom_receipt_acks.size() << "\n";
  for (const auto& cn : report.cancelled_notices) {
    oss << "cancelled_notice dataset=" << cn.dataset_id
        << " viewable=" << (cn.viewable ? "true" : "false");
    if (!cn.warning_message.empty()) {
      oss << " warning=\"" << cn.warning_message << "\"";
    }
    oss << "\n";
  }
  for (const auto& le : report.log_entries) {
    oss << "log applied_at=" << le.applied_at
        << " dataset=" << le.dataset_id
        << " product=" << le.product_spec
        << " ed=" << le.edition_number
        << " upd=" << le.update_number
        << " type=" << app_type_name(le.application_type)
        << " purpose=" << purpose_name(le.purpose)
        << " disposition=" << disposition_name(le.disposition)
        << " anomalies=" << le.anomalies.size() << "\n";
  }
  for (const auto& asr : report.authority_summaries) {
    oss << "authority=" << asr.issuing_authority << " updates=[";
    for (std::size_t i = 0; i < asr.update_numbers.size(); ++i) {
      if (i > 0) oss << ",";
      oss << asr.update_numbers[i];
    }
    oss << "] datasets=" << asr.affected_datasets.size() << "\n";
    for (const auto& ds : asr.affected_datasets) {
      oss << "  dataset=" << ds.dataset_id
          << " ed=" << ds.edition_number
          << " issue_date=" << ds.issue_date
          << " update_count=" << ds.update_count << "\n";
    }
  }
  return oss.str();
}

}  // namespace s100
