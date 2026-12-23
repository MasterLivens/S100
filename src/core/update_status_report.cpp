#include "s100/update_status_report.hpp"

#include <pugixml.hpp>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include <tuple>

namespace s100 {

namespace {

std::string trim_copy(std::string_view sv) {
  std::size_t a = 0;
  std::size_t b = sv.size();
  while (a < b && std::isspace(static_cast<unsigned char>(sv[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(sv[b - 1]))) --b;
  return std::string(sv.substr(a, b - a));
}

std::string lower_copy(std::string_view sv) {
  std::string out(sv);
  for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

std::string upper_copy(std::string_view sv) {
  std::string out(sv);
  for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return out;
}

std::string_view local_name(const char* name) {
  if (!name) return {};
  std::string_view sv(name);
  const auto colon = sv.rfind(':');
  return (colon == std::string_view::npos) ? sv : sv.substr(colon + 1);
}


// Howard Hinnant's civil-from-days / days-from-civil algorithm (exact Gregorian calendar).
std::int64_t days_from_civil(int y, int m, int d) {
  y -= (m <= 2) ? 1 : 0;
  const std::int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153u * static_cast<unsigned>(m + (m > 2 ? -3 : 9)) + 2u) / 5u +
                       static_cast<unsigned>(d) - 1u;
  const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
  return era * 146097 + static_cast<std::int64_t>(doe) - 719468;
}

bool parse_int_strict(std::string_view s, int& out) {
  const std::string t = trim_copy(s);
  if (t.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(t.c_str(), &end, 10);
  if (!end || *end != '\0') return false;
  out = static_cast<int>(v);
  return true;
}

bool parse_bool_text(std::string_view s) {
  const std::string lo = lower_copy(trim_copy(s));
  return lo == "true" || lo == "1" || lo == "yes";
}

// Parse product identifier strings such as "S-101", "101", "S101", "S-128".
// Sets is_s128=true if the product is S-128 (which is excluded from ENC & ENP reports).
ProductId parse_product_id(std::string_view raw, bool* is_s128 = nullptr) {
  if (is_s128) *is_s128 = false;
  const std::string u = upper_copy(trim_copy(raw));
  if (u == "S-101" || u == "S101" || u == "101") return ProductId::S101;
  if (u == "S-102" || u == "S102" || u == "102") return ProductId::S102;
  if (u == "S-104" || u == "S104" || u == "104") return ProductId::S104;
  if (u == "S-111" || u == "S111" || u == "111") return ProductId::S111;
  if (u == "S-124" || u == "S124" || u == "124") return ProductId::S124;
  if (u == "S-128" || u == "S128" || u == "128") {
    if (is_s128) *is_s128 = true;
    return ProductId::Unknown;
  }
  return ProductId::Unknown;
}

bool parse_flexible_date(std::string_view raw, CalendarDate& out) {
  const std::string t = trim_copy(raw);
  if (t.size() >= 10 && t[4] == '-' && t[7] == '-') {
    return parse_iso_date_strict(t.substr(0, 10), out, nullptr);
  }
  if (t.size() == 8 && std::all_of(t.begin(), t.end(), [](unsigned char c) { return std::isdigit(c); })) {
    const std::string iso = t.substr(0, 4) + "-" + t.substr(4, 2) + "-" + t.substr(6, 2);
    return parse_iso_date_strict(iso, out, nullptr);
  }
  return false;
}

// Find first child (or nested child up to depth 3) whose local name matches any candidate.
std::string find_child_text(const pugi::xml_node& node,
                            std::initializer_list<const char*> names,
                            int max_depth = 2) {
  for (const pugi::xml_node& c : node.children()) {
    if (c.type() != pugi::node_element) continue;
    const std::string_view ln = local_name(c.name());
    for (const char* target : names) {
      if (ln == target) {
        const std::string txt = trim_copy(c.child_value());
        if (!txt.empty()) return txt;
        // Check one nested value wrapper (e.g. <productSpecification><name>S-101</name>)
        for (const pugi::xml_node& gc : c.children()) {
          if (gc.type() == pugi::node_element) {
            const std::string gtxt = trim_copy(gc.child_value());
            if (!gtxt.empty()) return gtxt;
          }
        }
      }
    }
    if (max_depth > 1) {
      const std::string sub = find_child_text(c, names, max_depth - 1);
      if (!sub.empty()) return sub;
    }
  }
  return {};
}

std::string find_attr_or_child(const pugi::xml_node& node,
                               std::initializer_list<const char*> names,
                               int max_depth = 2) {
  for (const pugi::xml_attribute& a : node.attributes()) {
    const std::string_view ln = local_name(a.name());
    for (const char* target : names) {
      if (ln == target) {
        const std::string v = trim_copy(a.value());
        if (!v.empty()) return v;
      }
    }
  }
  return find_child_text(node, names, max_depth);
}

bool date_newer(const CalendarDate& a, const CalendarDate& b) {
  if (!a.valid()) return false;
  if (!b.valid()) return true;
  return days_between(b, a) > 0;
}

bool record_newer(const S128DatasetRef& cand,
                  const CalendarDate& cand_src_date,
                  const S128DatasetRef& cur,
                  const CalendarDate& cur_src_date) {
  const CalendarDate ca = cand.issue_date.valid() ? cand.issue_date : cand_src_date;
  const CalendarDate cb = cur.issue_date.valid() ? cur.issue_date : cur_src_date;
  if (ca.valid() && cb.valid()) {
    const std::int64_t diff = days_between(cb, ca);
    if (diff != 0) return diff > 0;
  } else if (ca.valid() && !cb.valid()) {
    return true;
  } else if (!ca.valid() && cb.valid()) {
    return false;
  }
  if (cand.edition != cur.edition) return cand.edition > cur.edition;
  const int cu = cand.update.value_or(-1);
  const int eu = cur.update.value_or(-1);
  if (cu != eu) return cu > eu;
  // Cancelled/Withdrawn supersedes Active on exact tie
  if (cand.cancelled != cur.cancelled) return cand.cancelled;
  if (cand.withdrawn != cur.withdrawn) return cand.withdrawn;
  return false;
}

void collect_dataset_nodes(const pugi::xml_node& node,
                           const std::string& default_server,
                           const CalendarDate& default_issue_date,
                           std::vector<S128DatasetRef>& out) {
  for (const pugi::xml_node& c : node.children()) {
    if (c.type() != pugi::node_element) continue;
    const std::string_view ln = local_name(c.name());
    if (ln == "ElectronicProduct" || ln == "Dataset" || ln == "dataset" ||
        ln == "Product" || ln == "product" || ln == "NavigationalWarningBulletin" ||
        ln == "S128_Dataset" || ln == "DatasetReference") {
      S128DatasetRef rec;
      const std::string prod_str = find_attr_or_child(
          c, {"product", "productIdentifier", "productSpecification", "productCode", "name"});
      bool is_s128 = false;
      rec.product = parse_product_id(prod_str, &is_s128);
      if (is_s128) continue;  // Exclude S-128 itself per Appendix C
      rec.product_code = (rec.product != ProductId::Unknown)
                             ? std::string(product_name(rec.product))
                             : prod_str;

      rec.dataset_name = find_attr_or_child(
          c, {"datasetName", "dataset_name", "fileName", "identifier", "id", "warningIdentifier"});
      // If product wasn't explicitly set, infer S-124 for NavigationalWarningBulletin
      if (rec.product == ProductId::Unknown && ln == "NavigationalWarningBulletin") {
        rec.product = ProductId::S124;
        rec.product_code = "S-124";
      }
      if (rec.product == ProductId::Unknown || rec.dataset_name.empty()) {
        // Recurse in case this wrapper contains child dataset elements
        collect_dataset_nodes(c, default_server, default_issue_date, out);
        continue;
      }

      const std::string ed_str = find_attr_or_child(c, {"editionNumber", "edition"});
      int ed = 0;
      if (parse_int_strict(ed_str, ed)) rec.edition = ed;

      const std::string upd_str = find_attr_or_child(c, {"updateNumber", "update"});
      int upd = 0;
      if (parse_int_strict(upd_str, upd)) rec.update = upd;

      const std::string dt_str = find_attr_or_child(c, {"issueDate", "issue_date", "date"});
      CalendarDate dt;
      if (parse_flexible_date(dt_str, dt)) {
        rec.issue_date = dt;
      } else {
        rec.issue_date = default_issue_date;
      }

      const std::string ds_str = find_attr_or_child(
          c, {"dataServer", "data_server", "producerCode", "agencyResponsibleForProduction", "distributor"});
      rec.data_server = ds_str.empty() ? default_server : ds_str;

      const std::string status_str = lower_copy(find_attr_or_child(
          c, {"status", "distributionStatus", "datasetStatus", "catalogueStatus"}));
      const std::string wd_str = find_attr_or_child(c, {"withdrawn", "notForNavigation"});
      const std::string can_str = find_attr_or_child(c, {"cancelled", "canceled"});
      rec.withdrawn = parse_bool_text(wd_str) ||
                      status_str == "withdrawn" || status_str == "superseded";
      rec.cancelled = parse_bool_text(can_str) ||
                      status_str == "cancelled" || status_str == "canceled";

      out.push_back(std::move(rec));
    } else {
      collect_dataset_nodes(c, default_server, default_issue_date, out);
    }
  }
}

}  // namespace

const char* update_report_type_name(UpdateReportType t) {
  switch (t) {
    case UpdateReportType::ENC: return "ENC Update Status Report";
    case UpdateReportType::ENP: return "ENP Update Status Report";
  }
  return "Update Status Report";
}

const char* dataset_update_status_name(DatasetUpdateStatus s) {
  switch (s) {
    case DatasetUpdateStatus::UpToDate: return "Up to Date";
    case DatasetUpdateStatus::NotUpToDate: return "Not Up to Date";
    case DatasetUpdateStatus::Withdrawn: return "Withdrawn";
    case DatasetUpdateStatus::Cancelled: return "Cancelled";
    case DatasetUpdateStatus::Unknown: return "Unknown";
  }
  return "Unknown";
}

bool is_enc_report_product(ProductId p) {
  return p == ProductId::S101 || p == ProductId::S102 || p == ProductId::S104;
}

bool is_enp_report_product(ProductId p) {
  return p == ProductId::S111 || p == ProductId::S124;
}

bool product_supports_updates(ProductId p) {
  return p == ProductId::S101;
}

std::string normalize_dataset_identity(std::string_view raw) {
  std::string s = trim_copy(raw);
  // Strip any leading path separators or file: URI prefix
  if (s.rfind("file:", 0) == 0) s = s.substr(5);
  const auto slash = s.find_last_of("/\\");
  if (slash != std::string::npos) s = s.substr(slash + 1);
  // Strip known dataset file extensions (.000, .h5, .gml, .xml) case-insensitively
  const auto dot = s.rfind('.');
  if (dot != std::string::npos && dot > 0) {
    const std::string ext = lower_copy(s.substr(dot));
    if (ext == ".000" || ext == ".h5" || ext == ".gml" || ext == ".xml") {
      s = s.substr(0, dot);
    }
  }
  return s;
}

bool parse_iso_date_strict(std::string_view s, CalendarDate& out, std::string* err) {
  const std::string t = trim_copy(s);
  if (t.size() != 10 || t[4] != '-' || t[7] != '-') {
    if (err) *err = "expected YYYY-MM-DD date, got: " + t;
    return false;
  }
  for (std::size_t i = 0; i < 10; ++i) {
    if (i == 4 || i == 7) continue;
    if (!std::isdigit(static_cast<unsigned char>(t[i]))) {
      if (err) *err = "invalid date digits in: " + t;
      return false;
    }
  }
  const int y = std::atoi(t.substr(0, 4).c_str());
  const int m = std::atoi(t.substr(5, 2).c_str());
  const int d = std::atoi(t.substr(8, 2).c_str());
  if (y < 1900 || y > 2999 || m < 1 || m > 12 || d < 1 || d > days_in_month(y, m)) {
    if (err) *err = "out-of-range calendar date: " + t;
    return false;
  }
  out = CalendarDate{y, m, d};
  return true;
}

std::string format_calendar_date(const CalendarDate& d) {
  if (!d.valid()) return "N/A";
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", d.year, d.month, d.day);
  return std::string(buf);
}

std::int64_t days_between(const CalendarDate& from, const CalendarDate& to) {
  if (!from.valid() || !to.valid()) return 0;
  return days_from_civil(to.year, to.month, to.day) -
         days_from_civil(from.year, from.month, from.day);
}

bool parse_completeness_product(std::string_view s,
                                std::optional<ProductId>& out_product,
                                bool& out_all,
                                std::string* err) {
  out_product.reset();
  out_all = false;
  const std::string t = trim_copy(s);
  const std::string lo = lower_copy(t);
  if (lo == "all") {
    out_all = true;
    return true;
  }
  bool is_s128 = false;
  const ProductId p = parse_product_id(t, &is_s128);
  if (p == ProductId::Unknown || is_s128) {
    if (err) *err = "invalid completeness product (expected S-101|S-102|S-104|S-111|S-124|all): " + t;
    return false;
  }
  out_product = p;
  return true;
}

bool load_s128_catalogue_ref(const std::filesystem::path& path,
                             S128CatalogueRef& out,
                             std::string* err) {
  out = S128CatalogueRef{};
  out.source_path = path.string();

  pugi::xml_document doc;
  const pugi::xml_parse_result res = doc.load_file(path.c_str());
  if (!res) {
    if (err) *err = std::string("failed to parse S-128 XML '") + path.string() + "': " + res.description();
    return false;
  }

  const pugi::xml_node root = doc.document_element();
  if (!root) {
    if (err) *err = "empty XML document: " + path.string();
    return false;
  }

  out.producer_code = find_attr_or_child(
      root, {"producerCode", "producer", "agencyCode"}, 2);
  out.data_server = find_attr_or_child(
      root, {"dataServer", "data_server", "distributor", "catalogueDistributor", "producerName"}, 2);
  if (out.data_server.empty()) {
    out.data_server = out.producer_code.empty() ? "Unknown Data Server" : out.producer_code;
  }

  const std::string dt_str = find_attr_or_child(
      root, {"issueDate", "issue_date", "catalogueIssueDate", "referenceDate", "date"}, 2);
  if (!dt_str.empty()) {
    CalendarDate d;
    if (parse_flexible_date(dt_str, d)) {
      out.issue_date = d;
    } else {
      if (err) *err = "invalid S-128 issueDate '" + dt_str + "' in " + path.string();
      return false;
    }
  }

  collect_dataset_nodes(root, out.data_server, out.issue_date, out.datasets);
  return true;
}

MergedS128Catalogue merge_s128_catalogue_refs(const std::vector<S128CatalogueRef>& refs) {
  MergedS128Catalogue merged;
  std::map<std::pair<ProductId, std::string>, CalendarDate> record_src_dates;

  for (const auto& ref : refs) {
    // Track which products are present in this catalogue source
    std::set<ProductId> products_in_ref;
    for (const auto& ds : ref.datasets) {
      if (ds.product == ProductId::Unknown) continue;
      products_in_ref.insert(ds.product);

      const CalendarDate ds_date = ds.issue_date.valid() ? ds.issue_date : ref.issue_date;
      if (ds_date.valid()) {
        auto it_pd = merged.product_ref_dates.find(ds.product);
        if (it_pd == merged.product_ref_dates.end() || date_newer(ds_date, it_pd->second)) {
          merged.product_ref_dates[ds.product] = ds_date;
        }
      }

      const std::string norm_id = normalize_dataset_identity(ds.dataset_name);
      if (norm_id.empty()) continue;
      const auto key = std::make_pair(ds.product, norm_id);
      auto it = merged.datasets.find(key);
      if (it == merged.datasets.end()) {
        S128DatasetRef copy = ds;
        if (copy.data_server.empty()) copy.data_server = ref.data_server;
        if (!copy.issue_date.valid()) copy.issue_date = ref.issue_date;
        merged.datasets[key] = std::move(copy);
        record_src_dates[key] = ref.issue_date;
      } else {
        if (record_newer(ds, ref.issue_date, it->second, record_src_dates[key])) {
          S128DatasetRef copy = ds;
          if (copy.data_server.empty()) copy.data_server = ref.data_server;
          if (!copy.issue_date.valid()) copy.issue_date = ref.issue_date;
          it->second = std::move(copy);
          record_src_dates[key] = ref.issue_date;
        }
      }
    }

    // Update product_ref_dates using ref.issue_date ONLY for products present in this source
    if (ref.issue_date.valid()) {
      for (ProductId p : products_in_ref) {
        auto it_pd = merged.product_ref_dates.find(p);
        if (it_pd == merged.product_ref_dates.end() || date_newer(ref.issue_date, it_pd->second)) {
          merged.product_ref_dates[p] = ref.issue_date;
        }
      }
    }
  }

  return merged;
}

UpdateStatusReport build_update_status_report(const UpdateStatusReportInput& in) {
  UpdateStatusReport rep;
  rep.report_type = in.report_type;
  rep.report_name = update_report_type_name(in.report_type);
  rep.vessel_name = in.vessel_name.empty() ? "S-100 ECDIS" : in.vessel_name;
  rep.vessel_id = in.vessel_id.empty() ? "IMO-0000000" : in.vessel_id;
  rep.report_date = in.report_date;
  rep.completeness_checked = in.check_completeness;
  rep.completeness_product = in.completeness_product;

  const MergedS128Catalogue merged = merge_s128_catalogue_refs(in.catalogue_refs);

  auto in_report_scope = [&](ProductId p) {
    return (in.report_type == UpdateReportType::ENC) ? is_enc_report_product(p)
                                                     : is_enp_report_product(p);
  };

  for (const auto& [prod, dt] : merged.product_ref_dates) {
    if (!in_report_scope(prod)) continue;
    rep.product_reference_dates[prod] = dt;
    if (!rep.update_reference_date.valid() || date_newer(dt, rep.update_reference_date)) {
      rep.update_reference_date = dt;
    }
  }

  // Track installed active (non-cancelled) identities for completeness checking
  std::set<std::pair<ProductId, std::string>> installed_active;

  // Deduplicate series by (product, normalized_identity), keeping current/latest record
  std::map<std::pair<ProductId, std::string>, SysdbSeriesRecord> active_series;
  for (const auto& s : in.series) {
    if (!in_report_scope(s.product)) continue;
    const std::string norm = normalize_dataset_identity(s.identity);
    if (norm.empty()) continue;
    const auto key = std::make_pair(s.product, norm);
    auto it = active_series.find(key);
    if (it == active_series.end()) {
      active_series[key] = s;
    } else {
      // Prefer current=true, then higher edition/update
      const auto& cur = it->second;
      if ((s.current && !cur.current) ||
          (s.current == cur.current &&
           std::tie(s.edition, s.applied_update) > std::tie(cur.edition, cur.applied_update))) {
        it->second = s;
      }
    }
  }

  for (const auto& [key, s] : active_series) {
    if (!s.cancelled) installed_active.insert(key);

    UpdateStatusRow row;
    row.product = s.product;
    row.dataset_name = s.identity;
    row.installed_edition = s.edition;
    row.installed_update = s.applied_update;
    row.supports_updates = product_supports_updates(s.product);

    const auto it_ref = merged.datasets.find(key);
    const auto it_pdate = merged.product_ref_dates.find(s.product);
    if (it_pdate != merged.product_ref_dates.end()) {
      row.reference_date = it_pdate->second;
    }

    if (it_ref != merged.datasets.end()) {
      const auto& ref = it_ref->second;
      row.data_server = ref.data_server.empty() ? "Unknown Data Server" : ref.data_server;
      row.latest_edition = ref.edition;
      row.latest_update = ref.update;
      if (!row.reference_date.valid()) row.reference_date = ref.issue_date;

      // Table 18 strict 5-state precedence:
      // 1. Cancelled -> 2. Withdrawn -> 3. Unknown (no ref) -> 4. UpToDate vs NotUpToDate
      if (s.cancelled || ref.cancelled) {
        row.status = DatasetUpdateStatus::Cancelled;
      } else if (ref.withdrawn) {
        row.status = DatasetUpdateStatus::Withdrawn;
      } else {
        const bool ed_ok = (s.edition > ref.edition) ||
                           (s.edition == ref.edition &&
                            (!row.supports_updates || !ref.update.has_value() ||
                             s.applied_update >= *ref.update));
        if (!ed_ok) {
          row.status = DatasetUpdateStatus::NotUpToDate;
          row.status_detail = "Version lag";
        } else {
          // 28-day / 4-week staleness rule: day 28 = Up to Date, day 29 = Not Up to Date
          if (row.reference_date.valid() && rep.report_date.valid()) {
            const std::int64_t age_days = days_between(row.reference_date, rep.report_date);
            if (age_days <= 28) {
              row.status = DatasetUpdateStatus::UpToDate;
            } else {
              row.status = DatasetUpdateStatus::NotUpToDate;
              row.status_detail = "Reference > 28 days old (" + std::to_string(age_days) + "d)";
            }
          } else {
            row.status = DatasetUpdateStatus::UpToDate;
          }
        }
      }
    } else {
      row.data_server = "Unknown Data Server";
      if (s.cancelled) {
        row.status = DatasetUpdateStatus::Cancelled;
      } else {
        row.status = DatasetUpdateStatus::Unknown;
      }
    }

    ++rep.total_count;
    switch (row.status) {
      case DatasetUpdateStatus::UpToDate: ++rep.up_to_date_count; break;
      case DatasetUpdateStatus::NotUpToDate: ++rep.not_up_to_date_count; break;
      case DatasetUpdateStatus::Withdrawn: ++rep.withdrawn_count; break;
      case DatasetUpdateStatus::Cancelled: ++rep.cancelled_count; break;
      case DatasetUpdateStatus::Unknown: ++rep.unknown_count; break;
    }

    rep.rows.push_back(std::move(row));
  }

  // Deterministic ordering: (Data Server, Product, Dataset Name)
  std::sort(rep.rows.begin(), rep.rows.end(), [](const UpdateStatusRow& a, const UpdateStatusRow& b) {
    return std::tie(a.data_server, a.product, a.dataset_name) <
           std::tie(b.data_server, b.product, b.dataset_name);
  });

  // Optional Completeness check: catalogued non-cancelled, non-withdrawn datasets missing from SystemDatabase
  if (in.check_completeness) {
    for (const auto& [key, ref] : merged.datasets) {
      if (ref.cancelled || ref.withdrawn) continue;
      if (!in_report_scope(ref.product)) continue;
      if (in.completeness_product.has_value() && ref.product != *in.completeness_product) continue;
      if (installed_active.count(key) == 0) {
        CompletenessMissingItem mi;
        mi.product = ref.product;
        mi.dataset_name = ref.dataset_name;
        mi.catalogued_edition = ref.edition;
        mi.catalogued_update = ref.update;
        mi.data_server = ref.data_server.empty() ? "Unknown Data Server" : ref.data_server;
        mi.issue_date = ref.issue_date;
        rep.missing_items.push_back(std::move(mi));
      }
    }
    std::sort(rep.missing_items.begin(), rep.missing_items.end(),
              [](const CompletenessMissingItem& a, const CompletenessMissingItem& b) {
                return std::tie(a.product, a.dataset_name) < std::tie(b.product, b.dataset_name);
              });
  }

  return rep;
}

std::string format_update_status_report_text(const UpdateStatusReport& report) {
  std::ostringstream os;
  os << "=== " << report.report_name << " (S-98 Appendix C) ===\n";
  os << "Vessel Name: " << report.vessel_name << "\n";
  os << "Identifier: " << report.vessel_id << "\n";
  os << "Update Reference Date: " << format_calendar_date(report.update_reference_date) << "\n";
  if (!report.product_reference_dates.empty()) {
    os << "Product Reference Dates:";
    for (const auto& [p, dt] : report.product_reference_dates) {
      os << " " << product_name(p) << "=" << format_calendar_date(dt);
    }
    os << "\n";
  }
  os << "Date of Report: " << format_calendar_date(report.report_date) << "\n";
  os << "Content: " << report.content_description << "\n\n";

  os << "Chart Status Summary:\n";
  os << "  Total Datasets: " << report.total_count << "\n";
  os << "  Up to Date:     " << report.up_to_date_count << "/" << report.total_count << "\n";
  os << "  Not Up to Date: " << report.not_up_to_date_count << "/" << report.total_count << "\n";
  os << "  Withdrawn:      " << report.withdrawn_count << "/" << report.total_count << "\n";
  os << "  Cancelled:      " << report.cancelled_count << "/" << report.total_count << "\n";
  os << "  Unknown:        " << report.unknown_count << "/" << report.total_count << "\n";
  if (report.completeness_checked) {
    os << "  Missing (Completeness";
    if (report.completeness_product.has_value()) {
      os << ", " << product_name(*report.completeness_product);
    } else {
      os << ", all";
    }
    os << "): " << report.missing_items.size() << "\n";
  }

  // Group rows by Data Server (rows are already sorted by data_server, product, dataset_name)
  std::string cur_server;
  for (const auto& row : report.rows) {
    if (row.data_server != cur_server) {
      cur_server = row.data_server;
      os << "\nData Server: " << cur_server << "\n";
      os << "  Product | Dataset | Ed | Upd | Ref Date | Status\n";
    }
    const std::string upd_col = row.supports_updates ? std::to_string(row.installed_update) : "-";
    os << "  " << product_name(row.product)
       << " | " << row.dataset_name
       << " | " << row.installed_edition
       << " | " << upd_col
       << " | " << format_calendar_date(row.reference_date)
       << " | " << dataset_update_status_name(row.status);
    if (!row.status_detail.empty()) {
      os << " (" << row.status_detail << ")";
    }
    os << "\n";
  }

  if (report.completeness_checked) {
    os << "\nCompleteness Check (Missing Catalogued Datasets):\n";
    if (report.missing_items.empty()) {
      os << "  None (complete)\n";
    } else {
      for (const auto& mi : report.missing_items) {
        const std::string upd_col = (product_supports_updates(mi.product) && mi.catalogued_update.has_value())
                                        ? std::to_string(*mi.catalogued_update)
                                        : "-";
        os << "  " << product_name(mi.product)
           << " | " << mi.dataset_name
           << " | Ed " << mi.catalogued_edition
           << " | Upd " << upd_col
           << " | " << mi.data_server
           << " | " << format_calendar_date(mi.issue_date) << "\n";
      }
    }
  }

  return os.str();
}

}  // namespace s100
