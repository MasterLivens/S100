#include "s100/exchange_set.hpp"
#include "s100/security/verify.hpp"
#include "s101_update_internal.hpp"

#include <pugixml.hpp>

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <sstream>
#include <string>

namespace s100 {
namespace {

const char* local(const pugi::xml_node& n) {
  const char* name = n.name();
  const char* c = std::strchr(name, ':');
  return c ? c + 1 : name;
}

pugi::xml_node child(const pugi::xml_node& n, const char* name) {
  for (auto c : n.children())
    if (std::strcmp(local(c), name) == 0) return c;
  return {};
}

std::vector<pugi::xml_node> children(const pugi::xml_node& n, const char* name) {
  std::vector<pugi::xml_node> v;
  for (auto c : n.children())
    if (std::strcmp(local(c), name) == 0) v.push_back(c);
  return v;
}

std::string text_direct(const pugi::xml_node& n) {
  if (!n) return {};
  for (auto c : n.children()) {
    const char* ln = local(c);
    if (std::strcmp(ln, "CharacterString") == 0 || std::strcmp(ln, "Decimal") == 0 ||
        std::strcmp(ln, "Integer") == 0)
      return c.text().as_string();
  }
  return n.text().as_string();
}

std::string text(const pugi::xml_node& n, const char* name) {
  return text_direct(child(n, name));
}

double decimal(const pugi::xml_node& n, const char* name, bool* ok = nullptr) {
  const auto t = text(n, name);
  if (t.empty()) {
    if (ok) *ok = false;
    return 0;
  }
  try {
    std::size_t idx = 0;
    const double v = std::stod(t, &idx);
    if (ok) *ok = idx > 0;
    return v;
  } catch (...) {
    if (ok) *ok = false;
    return 0;
  }
}

std::optional<std::uint64_t> parse_scale_denominator(const std::string& raw) {
  std::size_t a = 0;
  while (a < raw.size() && std::isspace(static_cast<unsigned char>(raw[a]))) ++a;
  std::size_t b = raw.size();
  while (b > a && std::isspace(static_cast<unsigned char>(raw[b - 1]))) --b;
  if (a == b) return std::nullopt;
  std::uint64_t val = 0;
  for (std::size_t i = a; i < b; ++i) {
    const unsigned char ch = static_cast<unsigned char>(raw[i]);
    if (ch < '0' || ch > '9') return std::nullopt;
    const std::uint64_t digit = static_cast<std::uint64_t>(ch - '0');
    if (val > (std::numeric_limits<std::uint64_t>::max() - digit) / 10) return std::nullopt;
    val = val * 10 + digit;
  }
  if (val == 0) return std::nullopt;
  return val;
}

bool parse_doubles_ws(const std::string& s, std::vector<double>& out) {
  out.clear();
  std::istringstream in(s);
  double v = 0;
  while (in >> v) out.push_back(v);
  if (!in.eof()) return false;
  return !out.empty();
}

pugi::xml_node find_descendant(const pugi::xml_node& n, const char* name) {
  for (auto c : n.children()) {
    if (std::strcmp(local(c), name) == 0) return c;
    if (auto found = find_descendant(c, name)) return found;
  }
  return {};
}

bool parse_gml_ring(const pugi::xml_node& ring_wrap, Ring& out) {
  auto ring_node = child(ring_wrap, "LinearRing");
  if (!ring_node) ring_node = ring_wrap;
  std::vector<double> vals;
  if (auto pl = child(ring_node, "posList")) {
    if (!parse_doubles_ws(pl.text().as_string(), vals) || vals.size() < 6 || (vals.size() % 2) != 0)
      return false;
  } else {
    for (auto pos : children(ring_node, "pos")) {
      std::vector<double> one;
      if (!parse_doubles_ws(pos.text().as_string(), one) || one.size() < 2) return false;
      vals.push_back(one[0]);
      vals.push_back(one[1]);
    }
    if (vals.size() < 6) return false;
  }
  out.points.clear();
  out.points.reserve(vals.size() / 2);
  for (std::size_t i = 0; i + 1 < vals.size(); i += 2) {
    out.points.push_back(Point{vals[i], vals[i + 1]});
  }
  return out.points.size() >= 3;
}

Bounds bounds_of_polygon(const std::vector<Ring>& poly) {
  Bounds b;
  bool any = false;
  for (const auto& ring : poly) {
    for (const auto& pt : ring.points) {
      if (!any) {
        b.west = b.east = pt.lon;
        b.south = b.north = pt.lat;
        any = true;
      } else {
        b.west = std::min(b.west, pt.lon);
        b.east = std::max(b.east, pt.lon);
        b.south = std::min(b.south, pt.lat);
        b.north = std::max(b.north, pt.lat);
      }
    }
  }
  b.valid = any;
  return b;
}

bool parse_catalogue_data_coverage(const pugi::xml_node& node, ExchangeDataCoverage& out) {
  auto dc = child(node, "S100_DataCoverage");
  if (!dc) dc = node;
  auto bp = child(dc, "boundingPolygon");
  pugi::xml_node poly = bp ? find_descendant(bp, "Polygon") : find_descendant(dc, "Polygon");
  if (!poly && bp && child(bp, "exterior")) poly = bp;
  if (!poly) return false;
  auto ext = child(poly, "exterior");
  if (!ext) return false;
  Ring ext_ring;
  if (!parse_gml_ring(ext, ext_ring)) return false;
  out = ExchangeDataCoverage{};
  out.polygon.push_back(std::move(ext_ring));
  for (auto intr : children(poly, "interior")) {
    Ring ir;
    if (parse_gml_ring(intr, ir)) out.polygon.push_back(std::move(ir));
  }
  out.bounds = bounds_of_polygon(out.polygon);
  if (!out.bounds.valid) return false;
  out.optimum_display_scale = parse_scale_denominator(text(dc, "optimumDisplayScale"));
  out.minimum_display_scale = parse_scale_denominator(text(dc, "minimumDisplayScale"));
  out.maximum_display_scale = parse_scale_denominator(text(dc, "maximumDisplayScale"));
  return true;
}

ProductId product_from_identifier(const std::string& id) {
  auto upper = id;
  for (char& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  if (upper == "S-101" || upper == "S101") return ProductId::S101;
  if (upper == "S-102" || upper == "S102") return ProductId::S102;
  if (upper == "S-104" || upper == "S104") return ProductId::S104;
  if (upper == "S-111" || upper == "S111") return ProductId::S111;
  if (upper == "S-124" || upper == "S124") return ProductId::S124;
  return ProductId::Unknown;
}

std::filesystem::path resolve_file_name(const std::filesystem::path& root, std::string name) {
  if (name.rfind("file:", 0) == 0) {
    name.erase(0, 5);
    while (!name.empty() && name[0] == '/') {
      if (name.size() >= 2 && name[1] != '/') break;
      name.erase(0, 1);
    }
    if (!name.empty() && name[0] == '/') name.erase(0, 1);
  }
  std::filesystem::path rel(name);
  if (rel.is_absolute()) return rel;
  return root / rel;
}

bool is_iso8211_ext(const std::filesystem::path& p) {
  const auto ext = p.extension().string();
  return ext.size() == 4 && ext[0] == '.' && std::isdigit(static_cast<unsigned char>(ext[1])) &&
         std::isdigit(static_cast<unsigned char>(ext[2])) &&
         std::isdigit(static_cast<unsigned char>(ext[3]));
}

int extension_number(const std::filesystem::path& p) {
  const auto ext = p.extension().string();
  if (!is_iso8211_ext(p)) return -1;
  return (ext[1] - '0') * 100 + (ext[2] - '0') * 10 + (ext[3] - '0');
}

}  // namespace

bool parse_exchange_catalogue(const std::filesystem::path& path, ExchangeCatalogue& out,
                              LoadError* err) {
  namespace fs = std::filesystem;
  fs::path catalog = path;
  fs::path root = path;
  if (fs::is_directory(path)) {
    root = path;
    catalog = path / "CATALOG.XML";
    if (!fs::exists(catalog)) catalog = path / "catalog.xml";
    if (!fs::exists(catalog)) catalog = path / "Catalog.XML";
  } else {
    root = path.parent_path();
  }
  if (!fs::exists(catalog)) {
    if (err) {
      err->kind = LoadErrorKind::Io;
      err->message = "CATALOG.XML not found at " + path.string();
    }
    return false;
  }

  pugi::xml_document doc;
  const auto pref = doc.load_file(catalog.c_str());
  if (!pref) {
    if (err) {
      err->kind = LoadErrorKind::Parse;
      err->message = std::string("CATALOG.XML parse: ") + pref.description();
    }
    return false;
  }

  const auto root_node = doc.document_element();
  if (std::strcmp(local(root_node), "S100_ExchangeCatalogue") != 0) {
    if (err) {
      err->kind = LoadErrorKind::Invalid;
      err->message = "root is not S100_ExchangeCatalogue";
    }
    return false;
  }

  out = ExchangeCatalogue{};
  out.root = root;
  out.catalog_path = catalog;
  if (auto id = child(root_node, "identifier")) {
    out.identifier = text(id, "identifier");
    if (out.identifier.empty()) out.identifier = text_direct(id);
    out.date_time = text(id, "dateTime");
  }

  auto ingest_meta = [&](const pugi::xml_node& meta) {
    ExchangeDatasetEntry e;
    e.file_name = text(meta, "fileName");
    e.file_path = resolve_file_name(root, e.file_name);
    e.description = text(meta, "description");
    e.purpose = text(meta, "purpose");
    if (auto ed = child(meta, "editionNumber")) {
      e.edition_number = ed.text().as_int(0);
      e.has_edition_meta = true;
    }
    if (auto un = child(meta, "updateNumber")) {
      e.update_number = un.text().as_int(0);
      e.has_update_meta = true;
    }
    if (auto ps = child(meta, "productSpecification")) {
      const auto pid = text(ps, "productIdentifier");
      e.product = product_from_identifier(pid.empty() ? text(ps, "name") : pid);
      e.product_version = text(ps, "version");
    }
    if (auto bb = child(meta, "boundingBox")) {
      bool ok_w = false, ok_e = false, ok_s = false, ok_n = false;
      e.coverage.west = decimal(bb, "westBoundLongitude", &ok_w);
      e.coverage.east = decimal(bb, "eastBoundLongitude", &ok_e);
      e.coverage.south = decimal(bb, "southBoundLatitude", &ok_s);
      e.coverage.north = decimal(bb, "northBoundLatitude", &ok_n);
      e.coverage.valid = ok_w && ok_e && ok_s && ok_n;
    }
    e.optimum_display_scale = parse_scale_denominator(text(meta, "optimumDisplayScale"));
    e.minimum_display_scale = parse_scale_denominator(text(meta, "minimumDisplayScale"));
    e.maximum_display_scale = parse_scale_denominator(text(meta, "maximumDisplayScale"));
    for (auto dc : children(meta, "dataCoverage")) {
      ExchangeDataCoverage cov;
      if (parse_catalogue_data_coverage(dc, cov)) e.data_coverages.push_back(std::move(cov));
    }
    if (auto dcs = child(meta, "dataCoverages")) {
      for (auto dc : children(dcs, "dataCoverage")) {
        ExchangeDataCoverage cov;
        if (parse_catalogue_data_coverage(dc, cov)) e.data_coverages.push_back(std::move(cov));
      }
    }
    out.datasets.push_back(std::move(e));
  };

  for (auto c : root_node.children()) {
    const char* ln = local(c);
    if (std::strcmp(ln, "datasetDiscoveryMetadata") == 0) {
      auto metas = children(c, "S100_DatasetDiscoveryMetadata");
      if (metas.empty()) ingest_meta(c);
      else
        for (auto m : metas) ingest_meta(m);
    } else if (std::strcmp(ln, "S100_DatasetDiscoveryMetadata") == 0) {
      ingest_meta(c);
    }
  }

  if (out.datasets.empty()) {
    if (err) {
      err->kind = LoadErrorKind::Invalid;
      err->message = "no datasetDiscoveryMetadata in " + catalog.string();
    }
    return false;
  }
  return true;
}

std::string exchange_member_key(ProductId product, const std::string& dataset_identity) {
  return std::string(product_name(product)) + ":" + dataset_identity;
}

std::vector<ExchangeCellSeries> group_cell_series(const ExchangeCatalogue& cat) {
  struct Acc {
    ExchangeCellSeries s;
    bool have_meta{false};
  };
  std::map<std::string, Acc> by_key;
  std::vector<ExchangeCellSeries> coverage_series;
  for (const auto& e : cat.datasets) {
    const auto ext = e.file_path.extension().string();
    // S-124 GML: one series per file (WARN — soft exchange-set member).
    if (ext == ".gml" || (ext == ".xml" && e.product == ProductId::S124)) {
      ExchangeCellSeries s;
      s.product = ProductId::S124;
      s.cell_name = e.file_path.stem().string();
      s.base = e.file_path;
      s.base_entry = e;
      s.coverage = e.coverage;
      s.description = e.description;
      s.edition_number = e.edition_number;
      s.latest_update_number = e.update_number;
      coverage_series.push_back(std::move(s));
      continue;
    }
    // Coverage HDF5 products: one series per file (no .001 update chain).
    if (ext == ".h5" || ext == ".hdf5") {
      ExchangeCellSeries s;
      s.product = e.product != ProductId::Unknown ? e.product : ProductId::S102;
      s.cell_name = e.file_path.stem().string();
      s.base = e.file_path;
      s.base_entry = e;
      s.coverage = e.coverage;
      s.description = e.description;
      s.edition_number = e.edition_number;
      s.latest_update_number = e.update_number;
      coverage_series.push_back(std::move(s));
      continue;
    }
    if (!is_iso8211_ext(e.file_path)) continue;
    const int n = extension_number(e.file_path);
    if (n < 0) continue;
    const std::string key = e.file_path.stem().string();
    auto& acc = by_key[key];
    if (!acc.have_meta) {
      acc.s.product = e.product != ProductId::Unknown ? e.product : ProductId::S101;
      acc.s.cell_name = key;
      acc.s.edition_number = e.edition_number;
      acc.s.coverage = e.coverage;
      acc.s.description = e.description;
      acc.have_meta = true;
    }
    if (n == 0) {
      // New edition (cancel-reissue Behaviour #5): the highest-ED base for a cell wins.
      if (!acc.s.base.empty() && acc.s.base_entry.has_edition_meta && e.has_edition_meta &&
          e.edition_number < acc.s.base_entry.edition_number)
        continue;
      acc.s.base = e.file_path;
      acc.s.base_entry = e;
      acc.s.edition_number = e.edition_number;
      if (e.coverage.valid) acc.s.coverage = e.coverage;
    } else {
      acc.s.update_entries.push_back(e);
    }
    if (e.has_update_meta)
      acc.s.latest_update_number = std::max(acc.s.latest_update_number, e.update_number);
    acc.s.latest_update_number = std::max(acc.s.latest_update_number, n);
  }

  std::vector<ExchangeCellSeries> out;
  out.reserve(by_key.size() + coverage_series.size());
  for (auto& [_, acc] : by_key) {
    if (acc.s.base.empty()) continue;
    // Updates of a lower edition than the chosen base are superseded, not applied (D3).
    // Edition 0 is a cancellation, never superseded.
    if (acc.s.base_entry.has_edition_meta) {
      std::vector<ExchangeDatasetEntry> keep;
      for (auto& ue : acc.s.update_entries) {
        if (ue.has_edition_meta &&
            classify_update_edition(acc.s.base_entry.edition_number, ue.edition_number) ==
                UpdateEditionRelation::Superseded)
          acc.s.superseded.push_back(ue.file_path);
        else
          keep.push_back(std::move(ue));
      }
      acc.s.update_entries = std::move(keep);
      std::sort(acc.s.superseded.begin(), acc.s.superseded.end());
    }
    // Prefer catalogue ED/UPD order; fall back to extension number. A cancellation (ED 0) is
    // ordered by its update number / extension, not by edition.
    std::stable_sort(acc.s.update_entries.begin(), acc.s.update_entries.end(),
              [](const ExchangeDatasetEntry& a, const ExchangeDatasetEntry& b) {
                if (a.has_edition_meta && b.has_edition_meta && a.edition_number != 0 &&
                    b.edition_number != 0 && a.edition_number != b.edition_number)
                  return a.edition_number < b.edition_number;
                if (a.has_update_meta && b.has_update_meta && a.update_number != b.update_number)
                  return a.update_number < b.update_number;
                return extension_number(a.file_path) < extension_number(b.file_path);
              });
    acc.s.updates.clear();
    for (const auto& ue : acc.s.update_entries) acc.s.updates.push_back(ue.file_path);
    out.push_back(std::move(acc.s));
  }
  for (auto& s : coverage_series) out.push_back(std::move(s));
  std::sort(out.begin(), out.end(),
            [](const ExchangeCellSeries& a, const ExchangeCellSeries& b) {
              if (a.product != b.product) return static_cast<int>(a.product) < static_cast<int>(b.product);
              return a.cell_name < b.cell_name;
            });
  return out;
}

std::vector<std::filesystem::path> discover_update_files(const std::filesystem::path& base_000) {
  std::vector<std::filesystem::path> updates;
  const auto dir = base_000.parent_path();
  const auto stem = base_000.stem().string();
  if (!std::filesystem::exists(dir)) return updates;
  for (int n = 1; n <= 999; ++n) {
    char ext[8];
    std::snprintf(ext, sizeof(ext), ".%03d", n);
    const auto p = dir / (stem + ext);
    if (!std::filesystem::exists(p)) break;
    updates.push_back(p);
  }
  return updates;
}

bool open_cell_series(const ExchangeCellSeries& series, Dataset& out, LoadError* err,
                      UpdateReport* report, security::VerifyPolicy policy) {
  if (report) *report = UpdateReport{};
  if (policy == security::VerifyPolicy::Enforce) {
    // Locate CATALOG.XML near the series base and verify the exchange set.
    namespace fs = std::filesystem;
    fs::path probe = series.base.parent_path();
    fs::path catalog;
    for (int i = 0; i < 6 && !probe.empty(); ++i) {
      if (fs::exists(probe / "CATALOG.XML")) {
        catalog = probe / "CATALOG.XML";
        break;
      }
      if (probe == probe.parent_path()) break;
      probe = probe.parent_path();
    }
    if (catalog.empty()) {
      if (err) {
        err->kind = LoadErrorKind::Invalid;
        err->message = "SSE 134: CATALOG.SIGN / CATALOG.XML not found for Enforce open_cell_series";
      }
      return false;
    }
    security::VerifyOptions opts;
    opts.verify_time = std::chrono::system_clock::now();
    const auto vr = security::verify_exchange_set(catalog, security::TrustStore::builtin_iho_52(), opts);
    if (vr.status == security::AuthStatus::RejectedExchange) {
      if (err) {
        err->kind = LoadErrorKind::Invalid;
        err->message = "SSE " + std::to_string(vr.sse) + ": " + vr.message;
      }
      return false;
    }
    for (const auto& sk : vr.skipped) {
      std::error_code ec1, ec2;
      const auto a = fs::weakly_canonical(sk, ec1);
      const auto b = fs::weakly_canonical(series.base, ec2);
      if ((!ec1 && !ec2 && a == b) || sk.lexically_normal() == series.base.lexically_normal()) {
        if (err) {
          err->kind = LoadErrorKind::Invalid;
          err->message = "resource skipped by Part 15 verification: " + series.base.string();
        }
        return false;
      }
    }
  }
  // Coverage / non-S-101 products: single-file open_dataset (no ISO 8211 update chain).
  if (series.product != ProductId::S101 && series.product != ProductId::Unknown) {
    if (!series.updates.empty()) {
      const std::string msg = "update rejected: " + series.updates.front().string() +
                              " code=NotUpdateFile: updates not supported for " +
                              std::string(product_name(series.product)) + " cell " +
                              series.cell_name;
      if (err) {
        err->kind = LoadErrorKind::Invalid;
        err->message = msg;
      }
      if (report) {
        report->rejected = series.updates.front();
        report->code = UpdateRejectCode::NotUpdateFile;
        report->message = msg;
      }
      return false;
    }
    return open_dataset(series.base, out, err);
  }
  // Base cell: catalogue ED/UPD must match its DSID before anything is loaded. An unreadable
  // base DSID is left to the base load (which names Truncated / BadStructure).
  const auto& be = series.base_entry;
  if (be.has_edition_meta || be.has_update_meta) {
    DatasetIdentification id;
    if (read_s101_dsid(be.file_path, id, nullptr) &&
        ((be.has_edition_meta && id.edition_number != be.edition_number) ||
         (be.has_update_meta && id.update_number != be.update_number))) {
      const std::string msg =
          "base rejected: " + be.file_path.string() + " ED.UPD " +
          std::to_string(id.edition_number) + "." + std::to_string(id.update_number) +
          " code=CatalogueMismatch: catalogue ED/UPD " + std::to_string(be.edition_number) + "." +
          std::to_string(be.update_number) + " does not match DSID";
      if (err) {
        err->kind = LoadErrorKind::Invalid;
        err->message = msg;
      }
      if (report) {
        report->rejected = be.file_path;
        report->code = UpdateRejectCode::CatalogueMismatch;
        report->message = msg;
      }
      return false;
    }
  }
  // Updates: catalogue-vs-DSID and the edition step run inside the per-update check order;
  // old editions without catalogue ED are superseded there (edition-hardening E4: no ad-hoc
  // DSID pre-filter here). Catalogue pre-classified ones come from group_cell_series.
  std::vector<const ExchangeDatasetEntry*> entries(series.updates.size(), nullptr);
  if (series.update_entries.size() == series.updates.size())
    for (std::size_t i = 0; i < entries.size(); ++i) entries[i] = &series.update_entries[i];
  UpdateReport local;
  UpdateReport* rep = report ? report : &local;
  const bool ok =
      detail::open_s101_with_updates(series.base, series.updates, &entries, out, err, rep);
  rep->superseded.insert(rep->superseded.end(), series.superseded.begin(), series.superseded.end());
  detail::finish_superseded(*rep);
  return ok;
}

}  // namespace s100
