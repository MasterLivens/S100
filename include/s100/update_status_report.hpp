#pragma once

// Pure C++17 (Qt-free) S-98 Appendix C ECDIS Update Status Reports
// (ENC / ENP Update Status Reports + S-128 / S-124 completeness checking).
// Contract: docs/update-status-report-contract.md (IHO-S100-UPDATE-STATUS-REPORT).

#include "s100/date_dependent.hpp"
#include "s100/product.hpp"
#include "s100/sysdb.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace s100 {

enum class UpdateReportType {
  ENC,  // S-101, S-102, S-104
  ENP,  // S-111, S-124 and other non-S-128 products
};

enum class DatasetUpdateStatus {
  UpToDate,
  NotUpToDate,
  Withdrawn,
  Cancelled,
  Unknown,
};

const char* update_report_type_name(UpdateReportType t);
const char* dataset_update_status_name(DatasetUpdateStatus s);

bool is_enc_report_product(ProductId p);
bool is_enp_report_product(ProductId p);
bool product_supports_updates(ProductId p);

/** Normalize a dataset name or file path to its bare canonical stem for matching. */
std::string normalize_dataset_identity(std::string_view raw);

/** Strict YYYY-MM-DD calendar date parser (validates month/day and leap years). */
bool parse_iso_date_strict(std::string_view s, CalendarDate& out, std::string* err = nullptr);

/** Format a valid CalendarDate as YYYY-MM-DD (or "N/A" if invalid). */
std::string format_calendar_date(const CalendarDate& d);

/** Exact signed calendar day difference (to - from). Positive when to > from. */
std::int64_t days_between(const CalendarDate& from, const CalendarDate& to);

/** Parse --completeness-product value: S-101|S-102|S-104|S-111|S-124|all. */
bool parse_completeness_product(std::string_view s,
                                std::optional<ProductId>& out_product,
                                bool& out_all,
                                std::string* err = nullptr);

struct S128DatasetRef {
  ProductId product{ProductId::Unknown};
  std::string product_code;
  std::string dataset_name;
  int edition{0};
  std::optional<int> update;
  CalendarDate issue_date;
  std::string data_server;
  bool withdrawn{false};
  bool cancelled{false};
};

struct S128CatalogueRef {
  std::string source_path;
  std::string producer_code;
  std::string data_server;
  CalendarDate issue_date;
  std::vector<S128DatasetRef> datasets;
};

struct MergedS128Catalogue {
  std::map<ProductId, CalendarDate> product_ref_dates;
  std::map<std::pair<ProductId, std::string>, S128DatasetRef> datasets;
};

/** Parse an S-128 Catalogue XML/GML (or S-124 in-force bulletin XML/GML) file. */
bool load_s128_catalogue_ref(const std::filesystem::path& path,
                             S128CatalogueRef& out,
                             std::string* err = nullptr);

/**
 * Product-independent multi-source S-128 merger:
 * A newer single-product S-128 updates only that product's reference date and
 * dataset baseline without invalidating other products from earlier mixed S-128 files.
 */
MergedS128Catalogue merge_s128_catalogue_refs(const std::vector<S128CatalogueRef>& refs);

struct UpdateStatusRow {
  std::string data_server;
  ProductId product{ProductId::Unknown};
  std::string dataset_name;
  int installed_edition{0};
  int installed_update{0};
  std::optional<int> latest_edition;
  std::optional<int> latest_update;
  bool supports_updates{true};
  CalendarDate reference_date;
  DatasetUpdateStatus status{DatasetUpdateStatus::Unknown};
  std::string status_detail;
};

struct CompletenessMissingItem {
  ProductId product{ProductId::Unknown};
  std::string dataset_name;
  int catalogued_edition{0};
  std::optional<int> catalogued_update;
  std::string data_server;
  CalendarDate issue_date;
};

struct UpdateStatusReportInput {
  UpdateReportType report_type{UpdateReportType::ENC};
  std::string vessel_name{"S-100 ECDIS"};
  std::string vessel_id{"IMO-0000000"};
  CalendarDate report_date;
  std::vector<SysdbSeriesRecord> series;
  std::vector<S128CatalogueRef> catalogue_refs;
  bool check_completeness{false};
  std::optional<ProductId> completeness_product;  // nullopt => all products in report_type
};

struct UpdateStatusReport {
  UpdateReportType report_type{UpdateReportType::ENC};
  std::string report_name;
  std::string vessel_name;
  std::string vessel_id;
  CalendarDate update_reference_date;
  std::map<ProductId, CalendarDate> product_reference_dates;
  CalendarDate report_date;
  std::string content_description{"Full System Database contents"};

  std::size_t total_count{0};
  std::size_t up_to_date_count{0};
  std::size_t not_up_to_date_count{0};
  std::size_t withdrawn_count{0};
  std::size_t cancelled_count{0};
  std::size_t unknown_count{0};

  std::vector<UpdateStatusRow> rows;
  std::vector<CompletenessMissingItem> missing_items;
  bool completeness_checked{false};
  std::optional<ProductId> completeness_product;
};

UpdateStatusReport build_update_status_report(const UpdateStatusReportInput& in);

std::string format_update_status_report_text(const UpdateStatusReport& report);

}  // namespace s100
