#include "s100/dataset_updating.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::cerr << "CHECK failed at " << __FILE__ << ":" << __LINE__ << ": " \
                << #cond << "\n";                                            \
      std::exit(1);                                                          \
    }                                                                        \
  } while (0)

int main() {
  // 1) Update Log File 4 mandatory fields & same-day multi-update ordering by (edition, update).
  {
    s100::DatasetUpdatingSpec spec;
    s100::SysdbDatasetState ds;
    ds.dataset_id = "101AA00DS0001";
    ds.product_spec = "S-101";
    ds.issuing_authority = "SG-MPA";
    ds.edition_number = 2;
    ds.update_number = 1;
    ds.issue_date = "2026-12-24";
    ds.in_use_displayed = true;
    spec.initial_sysdb.push_back(ds);

    // Two sequential updates on the EXACT SAME issue_date (never order by issue_date).
    s100::DatasetUpdateEvent e1;
    e1.applied_at = "2026-12-24T08:00:00Z";
    e1.dataset_id = "101AA00DS0001";
    e1.product_spec = "S-101";
    e1.issuing_authority = "SG-MPA";
    e1.purpose = s100::DatasetPurpose::Update;
    e1.edition_number = 2;
    e1.update_number = 2;
    e1.issue_date = "2026-12-24";
    e1.application_type = s100::UpdateApplicationType::Automatic;
    spec.events.push_back(e1);

    s100::DatasetUpdateEvent e2 = e1;
    e2.applied_at = "2026-12-24T08:05:00Z";
    e2.update_number = 3;
    e2.application_type = s100::UpdateApplicationType::Manual;
    spec.events.push_back(e2);

    const auto rep = s100::evaluate_dataset_updating(spec);
    CHECK(rep.verdict == s100::DatasetUpdatingVerdict::Pass);
    CHECK(rep.applied_count == 2);
    CHECK(rep.rejected_count == 0);
    CHECK(!rep.not_up_to_date_indication);
    CHECK(rep.log_entries.size() == 2);
    CHECK(rep.log_entries[0].applied_at == "2026-12-24T08:00:00Z");
    CHECK(rep.log_entries[0].dataset_id == "101AA00DS0001");
    CHECK(rep.log_entries[0].edition_number == 2 && rep.log_entries[0].update_number == 2);
    CHECK(rep.log_entries[0].application_type == s100::UpdateApplicationType::Automatic);
    CHECK(rep.log_entries[1].application_type == s100::UpdateApplicationType::Manual);
    CHECK(rep.final_sysdb.size() == 1);
    CHECK(rep.final_sysdb[0].update_number == 3);
  }

  // 2) Part 15 auth/integrity failure gate: never modifies SysDB, combines user notice, logs each anomaly individually.
  {
    s100::DatasetUpdatingSpec spec;
    spec.combine_auth_integrity_notices = true;
    s100::SysdbDatasetState ds;
    ds.dataset_id = "101AA00DS0002";
    ds.product_spec = "S-101";
    ds.issuing_authority = "UKHO";
    ds.edition_number = 1;
    ds.update_number = 0;
    ds.in_use_displayed = true;
    spec.initial_sysdb.push_back(ds);

    s100::DatasetUpdateEvent f1;
    f1.applied_at = "2026-12-24T09:00:00Z";
    f1.dataset_id = "101AA00DS0002";
    f1.product_spec = "S-101";
    f1.issuing_authority = "UKHO";
    f1.purpose = s100::DatasetPurpose::Update;
    f1.edition_number = 1;
    f1.update_number = 1;
    f1.auth_integrity_passed = false;
    f1.sse_code = "SSE 06";
    f1.anomaly_detail = "Signature verification failed";
    spec.events.push_back(f1);

    s100::DatasetUpdateEvent f2 = f1;
    f2.applied_at = "2026-12-24T09:01:00Z";
    f2.update_number = 2;
    f2.sse_code = "SSE 26";
    f2.anomaly_detail = "CRC mismatch";
    spec.events.push_back(f2);

    const auto rep = s100::evaluate_dataset_updating(spec);
    CHECK(rep.verdict == s100::DatasetUpdatingVerdict::AttentionRequired);
    CHECK(rep.applied_count == 0);
    CHECK(rep.rejected_count == 2);
    CHECK(!rep.combined_auth_integrity_notice.empty());
    CHECK(rep.log_entries.size() == 2);
    CHECK(rep.log_entries[0].disposition == s100::UpdateDisposition::RejectedAuthIntegrity);
    CHECK(rep.log_entries[0].anomalies.size() == 2);
    CHECK(rep.log_entries[0].anomalies[0] == "SSE 06");
    CHECK(rep.log_entries[1].anomalies[0] == "SSE 26");
    CHECK(rep.final_sysdb[0].update_number == 0);  // SysDB untouched!
    CHECK(rep.not_up_to_date_indication);
    CHECK(rep.not_up_to_date_text == "Chart information not up to date");
    CHECK(rep.not_up_to_date_datasets.size() == 1);
    CHECK(rep.not_up_to_date_datasets[0] == "101AA00DS0002");
  }

  // 3) Sequence gap, duplicate/stale, and DiscardedNotInSysdb (no not_up_to_date).
  {
    s100::DatasetUpdatingSpec spec;
    s100::SysdbDatasetState ds;
    ds.dataset_id = "101AA00DS0003";
    ds.product_spec = "S-101";
    ds.issuing_authority = "NOAA";
    ds.edition_number = 3;
    ds.update_number = 2;
    ds.in_use_largest_scale_alert = true;
    spec.initial_sysdb.push_back(ds);

    // Not in SysDB -> DiscardedNotInSysdb
    s100::DatasetUpdateEvent d1;
    d1.applied_at = "2026-12-24T10:00:00Z";
    d1.dataset_id = "101XX00DS9999";
    d1.product_spec = "S-101";
    d1.issuing_authority = "NOAA";
    d1.purpose = s100::DatasetPurpose::Update;
    d1.edition_number = 1;
    d1.update_number = 1;
    spec.events.push_back(d1);

    const auto rep_discard = s100::evaluate_dataset_updating(spec);
    CHECK(rep_discard.discarded_count == 1);
    CHECK(!rep_discard.not_up_to_date_indication);
    CHECK(rep_discard.verdict == s100::DatasetUpdatingVerdict::PassWithNotices);
    CHECK(rep_discard.log_entries[0].disposition == s100::UpdateDisposition::DiscardedNotInSysdb);

    // Duplicate/stale (upd 2 when SysDB is at upd 2)
    s100::DatasetUpdateEvent dup;
    dup.applied_at = "2026-12-24T10:01:00Z";
    dup.dataset_id = "101AA00DS0003";
    dup.product_spec = "S-101";
    dup.issuing_authority = "NOAA";
    dup.purpose = s100::DatasetPurpose::Update;
    dup.edition_number = 3;
    dup.update_number = 2;
    spec.events.push_back(dup);

    // Sequence gap (upd 5 when expecting upd 3) -> triggers not_up_to_date on in_use_largest_scale_alert
    s100::DatasetUpdateEvent gap = dup;
    gap.applied_at = "2026-12-24T10:02:00Z";
    gap.update_number = 5;
    spec.events.push_back(gap);

    const auto rep = s100::evaluate_dataset_updating(spec);
    CHECK(rep.discarded_count == 1);
    CHECK(rep.rejected_count == 2);
    CHECK(rep.log_entries[1].disposition == s100::UpdateDisposition::RejectedDuplicateOrStale);
    CHECK(rep.log_entries[2].disposition == s100::UpdateDisposition::RejectedSequenceGap);
    CHECK(rep.not_up_to_date_indication);
    CHECK(rep.not_up_to_date_text == "Chart information not up to date");
  }

  // 4) Issuing Authority 5-field summary report (lexicographic) & SECOM offline model + acks.
  {
    s100::DatasetUpdatingSpec spec;
    spec.secom_services.push_back(
        {"SECOM-S101", "S-101 ENC Feed", "S-101", "UKHO", true, s100::SecomSubscriptionStatus::Active, "https://offline.ukho.example/s101"});
    spec.secom_services.push_back(
        {"SECOM-S124", "S-124 NavWarn", "S-124", "SG-MPA", true, s100::SecomSubscriptionStatus::Pending, "https://offline.mpa.example/s124"});
    spec.secom_services.push_back(
        {"SECOM-S129", "S-129 UKC", "S-129", "AMSA", false, s100::SecomSubscriptionStatus::Unsubscribed, "https://offline.amsa.example/s129"});

    s100::DatasetUpdateEvent e_uk;
    e_uk.applied_at = "2026-12-24T11:00:00Z";
    e_uk.dataset_id = "101GB00DS0010";
    e_uk.product_spec = "S-101";
    e_uk.issuing_authority = "UKHO";
    e_uk.purpose = s100::DatasetPurpose::NewDataset;
    e_uk.edition_number = 1;
    e_uk.update_number = 0;
    e_uk.issue_date = "2026-12-20";
    e_uk.secom_service_id = "SECOM-S101";
    spec.events.push_back(e_uk);

    s100::DatasetUpdateEvent e_uk2 = e_uk;
    e_uk2.applied_at = "2026-12-24T11:05:00Z";
    e_uk2.purpose = s100::DatasetPurpose::Update;
    e_uk2.update_number = 1;
    e_uk2.issue_date = "2026-12-24";
    spec.events.push_back(e_uk2);

    s100::DatasetUpdateEvent e_au;
    e_au.applied_at = "2026-12-24T11:10:00Z";
    e_au.dataset_id = "129AU00DS0001";
    e_au.product_spec = "S-129";
    e_au.issuing_authority = "AMSA";
    e_au.purpose = s100::DatasetPurpose::NewDataset;
    e_au.edition_number = 1;
    e_au.update_number = 0;
    e_au.issue_date = "2026-12-24";
    e_au.secom_service_id = "SECOM-S129";  // Not selected/active -> no ack
    spec.events.push_back(e_au);

    const auto rep = s100::evaluate_dataset_updating(spec);
    CHECK(rep.secom_total_services == 3);
    CHECK(rep.secom_selected_services == 2);
    CHECK(rep.secom_active_subscriptions == 1);
    CHECK(rep.secom_receipt_acks.size() == 2);
    CHECK(rep.secom_receipt_acks[0].service_id == "SECOM-S101");
    CHECK(rep.secom_receipt_acks[0].acknowledged);

    // Authority summaries sorted lexicographically: AMSA before UKHO
    CHECK(rep.authority_summaries.size() == 2);
    CHECK(rep.authority_summaries[0].issuing_authority == "AMSA");
    CHECK(rep.authority_summaries[1].issuing_authority == "UKHO");
    CHECK(rep.authority_summaries[1].update_numbers.size() == 2);
    CHECK(rep.authority_summaries[1].affected_datasets.size() == 1);
    CHECK(rep.authority_summaries[1].affected_datasets[0].dataset_id == "101GB00DS0010");
    CHECK(rep.authority_summaries[1].affected_datasets[0].edition_number == 1);
    CHECK(rep.authority_summaries[1].affected_datasets[0].issue_date == "2026-12-24");
    CHECK(rep.authority_summaries[1].affected_datasets[0].update_count == 2);
  }

  // 5) Full 6-purpose lifecycle + CancelledDatasetPolicy BlockView & ViewWithWarning verbatim text.
  {
    auto run_cancel_test = [](s100::CancelledDatasetPolicy pol) {
      s100::DatasetUpdatingSpec spec;
      spec.cancelled_policy = pol;

      s100::DatasetUpdateEvent nd;
      nd.applied_at = "2026-12-20T00:00:00Z";
      nd.dataset_id = "101SG00DS0100";
      nd.product_spec = "S-101";
      nd.issuing_authority = "SG-MPA";
      nd.purpose = s100::DatasetPurpose::NewDataset;
      nd.edition_number = 1;
      nd.update_number = 0;
      nd.issue_date = "2026-12-20";
      spec.events.push_back(nd);

      s100::DatasetUpdateEvent ne = nd;
      ne.applied_at = "2026-12-21T00:00:00Z";
      ne.purpose = s100::DatasetPurpose::NewEdition;
      ne.edition_number = 2;
      ne.update_number = 0;
      ne.issue_date = "2026-12-21";
      spec.events.push_back(ne);

      s100::DatasetUpdateEvent ri = ne;
      ri.applied_at = "2026-12-22T00:00:00Z";
      ri.purpose = s100::DatasetPurpose::Reissue;
      ri.edition_number = 2;
      ri.update_number = 3;
      ri.issue_date = "2026-12-22";
      spec.events.push_back(ri);

      s100::DatasetUpdateEvent u4 = ri;
      u4.applied_at = "2026-12-23T00:00:00Z";
      u4.purpose = s100::DatasetPurpose::Update;
      u4.update_number = 4;
      u4.issue_date = "2026-12-23";
      spec.events.push_back(u4);

      s100::DatasetUpdateEvent cn = u4;
      cn.applied_at = "2026-12-24T00:00:00Z";
      cn.purpose = s100::DatasetPurpose::Cancellation;
      cn.update_number = 5;
      cn.issue_date = "2026-12-24";
      spec.events.push_back(cn);

      s100::DatasetUpdateEvent tm = cn;
      tm.applied_at = "2026-12-24T01:00:00Z";
      tm.dataset_id = "101SG00DS0200";
      tm.purpose = s100::DatasetPurpose::Termination;
      tm.edition_number = 1;
      tm.update_number = 0;
      spec.events.push_back(tm);

      // Update after Termination must be rejected.
      s100::DatasetUpdateEvent after_tm = tm;
      after_tm.applied_at = "2026-12-24T02:00:00Z";
      after_tm.purpose = s100::DatasetPurpose::Update;
      after_tm.update_number = 1;
      spec.events.push_back(after_tm);

      return s100::evaluate_dataset_updating(spec);
    };

    const auto rep_block = run_cancel_test(s100::CancelledDatasetPolicy::BlockView);
    CHECK(rep_block.cancelled_count == 1);
    CHECK(rep_block.cancelled_notices.size() == 1);
    CHECK(!rep_block.cancelled_notices[0].viewable);
    CHECK(rep_block.log_entries[4].disposition == s100::UpdateDisposition::CancelledBlocked);
    CHECK(rep_block.log_entries[6].disposition == s100::UpdateDisposition::RejectedDuplicateOrStale);

    const auto rep_warn = run_cancel_test(s100::CancelledDatasetPolicy::ViewWithWarning);
    CHECK(rep_warn.cancelled_count == 1);
    CHECK(rep_warn.cancelled_notices.size() == 1);
    CHECK(rep_warn.cancelled_notices[0].viewable);
    CHECK(rep_warn.cancelled_notices[0].warning_message ==
          "Dataset 101SG00DS0100 has been cancelled and may not be up to date. Under no circumstances should it be used for primary navigation");
    CHECK(rep_warn.log_entries[4].disposition == s100::UpdateDisposition::CancelledViewWithWarning);
  }

  // 6) INI loader (valid + invalid) and deterministic report formatting.
  {
    const std::string ini =
        "\xEF\xBB\xBF"
        "[policy]\n"
        "cancelled_policy = view_with_warning\n"
        "combine_auth_notices = true\n"
        "\n"
        "[secom.s101]\n"
        "service_id = SECOM-S101\n"
        "service_name = S-101 Feed\n"
        "product_spec = S-101\n"
        "issuing_authority = SG-MPA\n"
        "selected = true\n"
        "subscription_status = active\n"
        "endpoint_uri = https://offline.mpa.example/s101\n"
        "\n"
        "[sysdb.ds1]\n"
        "dataset_id = 101SG00DS0001\n"
        "product_spec = S-101\n"
        "issuing_authority = SG-MPA\n"
        "edition_number = 1\n"
        "update_number = 0\n"
        "issue_date = 2026-12-20\n"
        "in_use_displayed = true\n"
        "\n"
        "[event.e1]\n"
        "applied_at = 2026-12-24T12:00:00Z\n"
        "dataset_id = 101SG00DS0001\n"
        "product_spec = S-101\n"
        "issuing_authority = SG-MPA\n"
        "purpose = update\n"
        "edition_number = 1\n"
        "update_number = 1\n"
        "issue_date = 2026-12-24\n"
        "application_type = automatic\n"
        "auth_integrity_passed = true\n"
        "secom_service_id = SECOM-S101\n";

    s100::DatasetUpdatingSpec sc;
    std::string err;
    CHECK(s100::parse_dataset_updating_ini(ini, &sc, &err));
    const auto rep = s100::evaluate_dataset_updating(sc);
    CHECK(rep.verdict == s100::DatasetUpdatingVerdict::Pass);
    CHECK(rep.applied_count == 1);
    CHECK(rep.secom_receipt_acks.size() == 1);

    const std::string t1 = s100::format_dataset_updating_text(rep);
    const std::string t2 = s100::format_dataset_updating_text(rep);
    CHECK(t1 == t2);
    CHECK(t1.find("IHO S-98 DATASET UPDATING REPORT") != std::string::npos);
    CHECK(t1.find("authority=SG-MPA") != std::string::npos);

    const auto tmp_path = std::filesystem::temp_directory_path() / "s100_du_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini;
    }
    s100::DatasetUpdatingSpec sc_file;
    CHECK(s100::load_dataset_updating_spec(tmp_path, &sc_file, &err));
    std::filesystem::remove(tmp_path);

    s100::DatasetUpdatingSpec bad;
    CHECK(!s100::parse_dataset_updating_ini("[unknown]\na=1\n", &bad, &err));
    CHECK(!s100::parse_dataset_updating_ini("[policy]\ncancelled_policy=nope\n", &bad, &err));
    CHECK(!s100::parse_dataset_updating_ini("[event.e1]\ndataset_id=X\n", &bad, &err));
    CHECK(!s100::parse_dataset_updating_ini("[policy]\ncombine_auth_notices=true\n", &bad, &err));
    CHECK(!s100::load_dataset_updating_spec(
        std::filesystem::temp_directory_path() / "s100_du_missing_999.ini", &bad, &err));
  }

  std::cout << "s100_dataset_updating: ALL CHECKS PASSED\n";
  return 0;
}
