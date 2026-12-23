// Pure C++17 native CTest for IHO-S100-UPDATE-STATUS-REPORT (S-98 Appendix C).
// Bare CHECK failure face, Ubuntu + Windows MUST NOT SKIP.

#include "s100/update_status_report.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void check_impl(bool cond, const char* expr, int line) {
  if (!cond) {
    std::fprintf(stderr, "CHECK failed at line %d: %s\n", line, expr);
    ++g_failures;
  }
}

#define CHECK(x) check_impl((x), #x, __LINE__)

void write_file(const fs::path& p, const std::string& content) {
  fs::create_directories(p.parent_path());
  std::ofstream out(p, std::ios::binary);
  out << content;
}

void test_dates_and_parsers() {
  s100::CalendarDate d1, d2;
  std::string err;
  CHECK(s100::parse_iso_date_strict("2026-03-01", d1, &err));
  CHECK(s100::parse_iso_date_strict("2026-03-29", d2, &err));
  CHECK(s100::days_between(d1, d2) == 28);
  CHECK(s100::format_calendar_date(d1) == "2026-03-01");

  s100::CalendarDate leap;
  CHECK(s100::parse_iso_date_strict("2024-02-29", leap, &err));
  CHECK(!s100::parse_iso_date_strict("2025-02-29", leap, &err));
  CHECK(!s100::parse_iso_date_strict("2026-13-01", leap, &err));
  CHECK(!s100::parse_iso_date_strict("20260301", leap, &err));

  std::optional<s100::ProductId> prod;
  bool is_all = false;
  CHECK(s100::parse_completeness_product("S-124", prod, is_all, &err) && prod == s100::ProductId::S124 && !is_all);
  CHECK(s100::parse_completeness_product("all", prod, is_all, &err) && !prod.has_value() && is_all);
  CHECK(!s100::parse_completeness_product("S-128", prod, is_all, &err));
  CHECK(!s100::parse_completeness_product("S-999", prod, is_all, &err));
}

void test_s128_merge_and_reports() {
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const fs::path tmp = fs::temp_directory_path() / ("s100_usr_core_" + std::to_string(stamp));
  fs::remove_all(tmp);
  fs::create_directories(tmp);

  // Mixed S-128 issued 2026-03-01 covering S-101, S-102, S-104, S-111, S-124, plus S-128 itself (must be excluded)
  const fs::path s128_mixed = tmp / "s128_mixed.xml";
  write_file(s128_mixed, R"(<?xml version="1.0" encoding="UTF-8"?>
<S128:CatalogueOfNauticalProducts xmlns:S128="http://www.iho.int/S128/2.0">
  <S128:producerCode>AA</S128:producerCode>
  <S128:dataServer>PRIMAR</S128:dataServer>
  <S128:issueDate>2026-03-01</S128:issueDate>
  <S128:ElectronicProduct>
    <S128:productIdentifier>S-101</S128:productIdentifier>
    <S128:datasetName>101AA00DS0001.000</S128:datasetName>
    <S128:editionNumber>5</S128:editionNumber>
    <S128:updateNumber>2</S128:updateNumber>
  </S128:ElectronicProduct>
  <S128:ElectronicProduct>
    <S128:productIdentifier>S-101</S128:productIdentifier>
    <S128:datasetName>101AA00DS0002.000</S128:datasetName>
    <S128:editionNumber>3</S128:editionNumber>
    <S128:updateNumber>4</S128:updateNumber>
  </S128:ElectronicProduct>
  <S128:ElectronicProduct>
    <S128:productIdentifier>S-102</S128:productIdentifier>
    <S128:datasetName>102AA00BATHY01.h5</S128:datasetName>
    <S128:editionNumber>1</S128:editionNumber>
    <S128:dataServer>IC-ENC</S128:dataServer>
    <S128:status>withdrawn</S128:status>
  </S128:ElectronicProduct>
  <S128:ElectronicProduct>
    <S128:productIdentifier>S-104</S128:productIdentifier>
    <S128:datasetName>104AA00WL01.h5</S128:datasetName>
    <S128:editionNumber>1</S128:editionNumber>
  </S128:ElectronicProduct>
  <S128:ElectronicProduct>
    <S128:productIdentifier>S-111</S128:productIdentifier>
    <S128:datasetName>111AA00CUR01.h5</S128:datasetName>
    <S128:editionNumber>2</S128:editionNumber>
  </S128:ElectronicProduct>
  <S128:ElectronicProduct>
    <S128:productIdentifier>S-124</S128:productIdentifier>
    <S128:datasetName>124NW0001.gml</S128:datasetName>
    <S128:editionNumber>1</S128:editionNumber>
  </S128:ElectronicProduct>
  <S128:ElectronicProduct>
    <S128:productIdentifier>S-124</S128:productIdentifier>
    <S128:datasetName>124NW0002.gml</S128:datasetName>
    <S128:editionNumber>1</S128:editionNumber>
  </S128:ElectronicProduct>
  <S128:ElectronicProduct>
    <S128:productIdentifier>S-128</S128:productIdentifier>
    <S128:datasetName>128CAT0001.gml</S128:datasetName>
    <S128:editionNumber>1</S128:editionNumber>
  </S128:ElectronicProduct>
</S128:CatalogueOfNauticalProducts>
)");

  // Newer single-product S-104 S-128 issued 2026-03-20:
  // MUST advance S-104 reference date to 2026-03-20 WITHOUT invalidating S-101's 2026-03-01 baseline!
  const fs::path s128_s104 = tmp / "s128_s104_only.xml";
  write_file(s128_s104, R"(<?xml version="1.0" encoding="UTF-8"?>
<S128:CatalogueOfNauticalProducts xmlns:S128="http://www.iho.int/S128/2.0">
  <S128:dataServer>PRIMAR</S128:dataServer>
  <S128:issueDate>2026-03-20</S128:issueDate>
  <S128:ElectronicProduct>
    <S128:productIdentifier>S-104</S128:productIdentifier>
    <S128:datasetName>104AA00WL01.h5</S128:datasetName>
    <S128:editionNumber>1</S128:editionNumber>
  </S128:ElectronicProduct>
</S128:CatalogueOfNauticalProducts>
)");

  s100::S128CatalogueRef ref_mixed, ref_s104;
  std::string err;
  CHECK(s100::load_s128_catalogue_ref(s128_mixed, ref_mixed, &err));
  CHECK(s100::load_s128_catalogue_ref(s128_s104, ref_s104, &err));
  // S-128 self-entry excluded during load -> 7 datasets in mixed ref
  CHECK(ref_mixed.datasets.size() == 7);
  CHECK(ref_s104.datasets.size() == 1);

  std::vector<s100::SysdbSeriesRecord> series = {
      {"S-101:101AA00DS0001", s100::ProductId::S101, "101AA00DS0001", 5, 2, "imp1", true, false},   // UpToDate (on day 28)
      {"S-101:101AA00DS0002", s100::ProductId::S101, "101AA00DS0002", 3, 1, "imp1", true, false},   // NotUpToDate (version lag)
      {"S-101:101AA00DS0003", s100::ProductId::S101, "101AA00DS0003", 1, 0, "imp1", true, true},    // Cancelled
      {"S-101:101AA00DS9999", s100::ProductId::S101, "101AA00DS9999", 1, 0, "imp1", true, false},   // Unknown (no ref)
      {"S-102:102AA00BATHY01", s100::ProductId::S102, "102AA00BATHY01", 1, 0, "imp1", true, false}, // Withdrawn
      {"S-104:104AA00WL01", s100::ProductId::S104, "104AA00WL01", 1, 0, "imp1", true, false},       // UpToDate (2026-03-20 ref)
      {"S-111:111AA00CUR01", s100::ProductId::S111, "111AA00CUR01", 2, 0, "imp1", true, false},     // ENP UpToDate
      {"S-124:124NW0001", s100::ProductId::S124, "124NW0001", 1, 0, "imp1", true, false},           // ENP UpToDate (124NW0002 missing!)
  };

  // Day 28 boundary (2026-03-01 -> 2026-03-29 = 28 days): S-101 101AA00DS0001 MUST be UpToDate!
  s100::UpdateStatusReportInput enc_in;
  enc_in.report_type = s100::UpdateReportType::ENC;
  enc_in.vessel_name = "MV S100 TEST";
  enc_in.vessel_id = "IMO-9876543";
  enc_in.report_date = {2026, 3, 29};
  enc_in.series = series;
  enc_in.catalogue_refs = {ref_mixed, ref_s104};

  const auto enc_d28 = s100::build_update_status_report(enc_in);
  CHECK(enc_d28.total_count == 6);  // Only S-101, S-102, S-104 (S-111 & S-124 excluded from ENC)
  CHECK(enc_d28.up_to_date_count == 2);     // 101AA00DS0001 (day 28) + 104AA00WL01 (day 9)
  CHECK(enc_d28.not_up_to_date_count == 1); // 101AA00DS0002 (version lag)
  CHECK(enc_d28.withdrawn_count == 1);      // 102AA00BATHY01
  CHECK(enc_d28.cancelled_count == 1);      // 101AA00DS0003
  CHECK(enc_d28.unknown_count == 1);        // 101AA00DS9999
  CHECK(enc_d28.product_reference_dates.at(s100::ProductId::S101) == (s100::CalendarDate{2026, 3, 1}));
  CHECK(enc_d28.product_reference_dates.at(s100::ProductId::S104) == (s100::CalendarDate{2026, 3, 20}));

  const std::string enc_txt = s100::format_update_status_report_text(enc_d28);
  CHECK(enc_txt.find("ENC Update Status Report") != std::string::npos);
  CHECK(enc_txt.find("MV S100 TEST") != std::string::npos);
  CHECK(enc_txt.find("IMO-9876543") != std::string::npos);
  CHECK(enc_txt.find("Up to Date:     2/6") != std::string::npos);
  CHECK(enc_txt.find("Data Server: IC-ENC") != std::string::npos);
  CHECK(enc_txt.find("Data Server: PRIMAR") != std::string::npos);
  CHECK(enc_txt.find("S-104 | 104AA00WL01 | 1 | - |") != std::string::npos);  // '-' for non-updating S-104
  CHECK(enc_txt.find("111AA00CUR01") == std::string::npos);

  // Day 29 boundary (2026-03-01 -> 2026-03-30 = 29 days):
  // S-101 (ref 2026-03-01 -> 29d) flips to NotUpToDate, while S-104 (ref 2026-03-20 -> 10d) STAYS UpToDate!
  enc_in.report_date = {2026, 3, 30};
  const auto enc_d29 = s100::build_update_status_report(enc_in);
  CHECK(enc_d29.up_to_date_count == 1);      // ONLY S-104 remains UpToDate!
  CHECK(enc_d29.not_up_to_date_count == 2);  // 101AA00DS0001 (stale 29d) + 101AA00DS0002 (version lag)

  // ENP Report + single-product S-124 completeness
  s100::UpdateStatusReportInput enp_in;
  enp_in.report_type = s100::UpdateReportType::ENP;
  enp_in.report_date = {2026, 3, 25};
  enp_in.series = series;
  enp_in.catalogue_refs = {ref_mixed, ref_s104};
  enp_in.check_completeness = true;
  enp_in.completeness_product = s100::ProductId::S124;

  const auto enp = s100::build_update_status_report(enp_in);
  CHECK(enp.total_count == 2);  // S-111 + S-124 only
  CHECK(enp.up_to_date_count == 2);
  CHECK(enp.missing_items.size() == 1);
  CHECK(enp.missing_items.front().dataset_name == "124NW0002.gml");
  const std::string enp_txt = s100::format_update_status_report_text(enp);
  CHECK(enp_txt.find("ENP Update Status Report") != std::string::npos);
  CHECK(enp_txt.find("S-111 | 111AA00CUR01 | 2 | - |") != std::string::npos);
  CHECK(enp_txt.find("124NW0002.gml") != std::string::npos);
  CHECK(enp_txt.find("101AA00DS0001") == std::string::npos);

  fs::remove_all(tmp);
}

}  // namespace

int main() {
  test_dates_and_parsers();
  test_s128_merge_and_reports();
  if (g_failures > 0) {
    std::fprintf(stderr, "s100_update_status_report: %d failure(s)\n", g_failures);
    return 1;
  }
  std::printf("s100_update_status_report: ALL CHECKS PASSED\n");
  return 0;
}
