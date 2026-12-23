#include "s100/graphical_index.hpp"

#include <pugixml.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>
#include <tuple>

namespace s100 {
namespace {

std::string trim_copy(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string to_lower_copy(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (char c : sv) out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  return out;
}

std::string to_upper_copy(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (char c : sv) out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
  return out;
}

std::string_view xml_local_name(const char* name) {
  if (!name) return {};
  std::string_view sv(name);
  const auto colon = sv.rfind(':');
  return colon == std::string_view::npos ? sv : sv.substr(colon + 1);
}

std::string canonical_dataset_key(std::string_view raw) {
  std::string s = trim_copy(raw);
  // Strip any file:// or path prefix (both / and \).
  const auto slash = s.find_last_of("/\\");
  if (slash != std::string::npos) s = s.substr(slash + 1);
  // Strip exchange_member_key product prefix such as "S-101:" or "S-102::".
  const auto colon = s.rfind(':');
  if (colon != std::string::npos && colon + 1 < s.size()) s = s.substr(colon + 1);
  // Strip trailing update/base extension like .000, .h5, .gml, .xml for canonical matching.
  const auto dot = s.rfind('.');
  if (dot != std::string::npos && dot > 0) {
    const std::string ext = to_lower_copy(s.substr(dot + 1));
    if (ext == "000" || ext == "h5" || ext == "hdf5" || ext == "gml" || ext == "xml" ||
        (ext.size() == 3 && std::isdigit(static_cast<unsigned char>(ext[0])) &&
         std::isdigit(static_cast<unsigned char>(ext[1])) &&
         std::isdigit(static_cast<unsigned char>(ext[2])))) {
      s = s.substr(0, dot);
    }
  }
  return to_upper_copy(s);
}

bool parse_double_strict(const std::string& tok, double& out) {
  if (tok.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(tok.c_str(), &end);
  if (!end || *end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool parse_uint64_strict(const std::string& raw, std::uint64_t& out) {
  const std::string s = trim_copy(raw);
  if (s.empty()) return false;
  char* end = nullptr;
  const unsigned long long v = std::strtoull(s.c_str(), &end, 10);
  if (!end || *end != '\0') return false;
  out = static_cast<std::uint64_t>(v);
  return true;
}

bool parse_int_strict(const std::string& raw, int& out) {
  const std::string s = trim_copy(raw);
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (!end || *end != '\0') return false;
  out = static_cast<int>(v);
  return true;
}

void set_err(std::string* err, const std::string& msg) {
  if (err) *err = msg;
}

// Find first descendant (or self) matching local name.
pugi::xml_node find_first_local(const pugi::xml_node& root, std::string_view target) {
  if (!root) return {};
  if (xml_local_name(root.name()) == target) return root;
  for (pugi::xml_node ch = root.first_child(); ch; ch = ch.next_sibling()) {
    if (ch.type() != pugi::node_element) continue;
    if (auto found = find_first_local(ch, target)) return found;
  }
  return {};
}

// Collect all direct or descendant elements matching local name (without descending into matches).
void collect_local(const pugi::xml_node& root, std::string_view target,
                   std::vector<pugi::xml_node>& out) {
  if (!root) return;
  for (pugi::xml_node ch = root.first_child(); ch; ch = ch.next_sibling()) {
    if (ch.type() != pugi::node_element) continue;
    if (xml_local_name(ch.name()) == target) {
      out.push_back(ch);
    } else {
      collect_local(ch, target, out);
    }
  }
}

std::string find_child_text_local(const pugi::xml_node& root, std::string_view target) {
  auto n = find_first_local(root, target);
  if (!n) return {};
  return trim_copy(n.text().as_string(""));
}

// Parse one <gml:LinearRing>/<gml:posList> with EPSG:4326 (lat, lon) -> (lon, lat) axis swap.
bool parse_linear_ring_node(const pugi::xml_node& ring_container,
                            Ring& out_ring,
                            std::string& out_srs,
                            std::string* err) {
  pugi::xml_node lr = find_first_local(ring_container, "LinearRing");
  if (!lr) {
    set_err(err, "GML coverage polygon ring missing <LinearRing>");
    return false;
  }
  pugi::xml_node pos_list = find_first_local(lr, "posList");
  if (!pos_list) {
    set_err(err, "GML coverage polygon <LinearRing> missing <posList>");
    return false;
  }
  if (auto attr = pos_list.attribute("srsName")) {
    out_srs = trim_copy(attr.as_string(""));
  } else if (auto attr2 = lr.attribute("srsName")) {
    out_srs = trim_copy(attr2.as_string(""));
  }

  std::istringstream iss(pos_list.text().as_string(""));
  std::vector<double> nums;
  std::string tok;
  while (iss >> tok) {
    double v = 0.0;
    if (!parse_double_strict(tok, v)) {
      set_err(err, "GML posList contains non-finite or invalid number: '" + tok + "'");
      return false;
    }
    nums.push_back(v);
  }

  if (nums.empty()) {
    set_err(err, "GML posList is empty");
    return false;
  }
  if ((nums.size() % 2) != 0) {
    set_err(err, "GML posList has odd number of coordinates (" + std::to_string(nums.size()) + ")");
    return false;
  }
  const std::size_t pair_count = nums.size() / 2;
  if (pair_count < 4) {
    set_err(err, "GML posList has fewer than 4 coordinate pairs (" + std::to_string(pair_count) + ")");
    return false;
  }

  out_ring.points.clear();
  out_ring.points.reserve(pair_count);
  for (std::size_t i = 0; i < pair_count; ++i) {
    const double lat = nums[2 * i];      // EPSG:4326 axis 1 = latitude
    const double lon = nums[2 * i + 1];  // EPSG:4326 axis 2 = longitude
    if (std::abs(lat) > 90.0 || std::abs(lon) > 180.0) {
      set_err(err, "GML posList coordinate out of WGS84 range (lat=" + std::to_string(lat) +
                       ", lon=" + std::to_string(lon) + ")");
      return false;
    }
    out_ring.points.push_back(Point{lon, lat});
  }

  const Point& first = out_ring.points.front();
  const Point& last = out_ring.points.back();
  constexpr double kCloseEps = 1e-9;
  if (std::abs(first.lon - last.lon) > kCloseEps || std::abs(first.lat - last.lat) > kCloseEps) {
    set_err(err, "GML LinearRing is not closed (first != last coordinate pair)");
    return false;
  }
  return true;
}

bool parse_polygon_node(const pugi::xml_node& node, GmlCoveragePolygon& out, std::string* err) {
  pugi::xml_node poly = find_first_local(node, "Polygon");
  if (!poly) {
    set_err(err, "GML coverage polygon missing <Polygon> element");
    return false;
  }

  out = GmlCoveragePolygon{};
  if (auto attr = poly.attribute("srsName")) {
    out.srs_name = trim_copy(attr.as_string(""));
  }

  std::vector<pugi::xml_node> exteriors;
  std::vector<pugi::xml_node> interiors;
  for (pugi::xml_node ch = poly.first_child(); ch; ch = ch.next_sibling()) {
    if (ch.type() != pugi::node_element) continue;
    const auto ln = xml_local_name(ch.name());
    if (ln == "exterior") exteriors.push_back(ch);
    else if (ln == "interior") interiors.push_back(ch);
  }

  if (exteriors.empty()) {
    set_err(err, "GML <Polygon> missing <exterior> ring");
    return false;
  }
  if (exteriors.size() > 1) {
    set_err(err, "GML <Polygon> must have a single <exterior> ring");
    return false;
  }

  std::string ring_srs;
  if (!parse_linear_ring_node(exteriors[0], out.exterior, ring_srs, err)) {
    return false;
  }
  if (out.srs_name.empty() && !ring_srs.empty()) out.srs_name = ring_srs;

  for (const auto& in_node : interiors) {
    Ring hole;
    std::string hole_srs;
    if (!parse_linear_ring_node(in_node, hole, hole_srs, err)) {
      return false;
    }
    out.interiors.push_back(std::move(hole));
  }

  // Compute WGS84 bounds from exterior ring.
  Bounds b;
  for (const Point& pt : out.exterior.points) {
    if (!b.valid) {
      b.west = b.east = pt.lon;
      b.south = b.north = pt.lat;
      b.valid = true;
    } else {
      b.west = std::min(b.west, pt.lon);
      b.east = std::max(b.east, pt.lon);
      b.south = std::min(b.south, pt.lat);
      b.north = std::max(b.north, pt.lat);
    }
  }
  if (!b.valid) {
    set_err(err, "GML <Polygon> exterior ring produced invalid WGS84 bounds");
    return false;
  }
  out.bounds = b;
  return true;
}

ProductId detect_product_from_text(std::string_view raw) {
  const std::string u = to_upper_copy(raw);
  if (u.find("S-101") != std::string::npos || u.find("S101") != std::string::npos) return ProductId::S101;
  if (u.find("S-102") != std::string::npos || u.find("S102") != std::string::npos) return ProductId::S102;
  if (u.find("S-104") != std::string::npos || u.find("S104") != std::string::npos) return ProductId::S104;
  if (u.find("S-111") != std::string::npos || u.find("S111") != std::string::npos) return ProductId::S111;
  if (u.find("S-124") != std::string::npos || u.find("S124") != std::string::npos) return ProductId::S124;
  return ProductId::Unknown;
}

ProductId detect_product_from_filename(std::string_view raw) {
  const std::string stem = canonical_dataset_key(raw);
  if (stem.rfind("101", 0) == 0) return ProductId::S101;
  if (stem.rfind("102", 0) == 0) return ProductId::S102;
  if (stem.rfind("104", 0) == 0) return ProductId::S104;
  if (stem.rfind("111", 0) == 0) return ProductId::S111;
  if (stem.rfind("124", 0) == 0) return ProductId::S124;
  return ProductId::Unknown;
}

bool parse_geographic_bbox_node(const pugi::xml_node& bbox_node, Bounds& out_bounds, std::string* err) {
  auto read_coord = [&](std::string_view tag, double& val) -> bool {
    auto n = find_first_local(bbox_node, tag);
    if (!n) return false;
    std::string txt = trim_copy(n.text().as_string(""));
    if (txt.empty()) {
      auto dec = find_first_local(n, "Decimal");
      if (dec) txt = trim_copy(dec.text().as_string(""));
    }
    return parse_double_strict(txt, val);
  };

  double w = 0.0, e = 0.0, s = 0.0, n = 0.0;
  if (!read_coord("westBoundLongitude", w) || !read_coord("eastBoundLongitude", e) ||
      !read_coord("southBoundLatitude", s) || !read_coord("northBoundLatitude", n)) {
    set_err(err, "EX_GeographicBoundingBox missing or invalid west/east/south/north coordinates");
    return false;
  }
  if (std::abs(s) > 90.0 || std::abs(n) > 90.0 || std::abs(w) > 180.0 || std::abs(e) > 180.0 ||
      w > e || s > n) {
    set_err(err, "EX_GeographicBoundingBox coordinates out of valid WGS84 range");
    return false;
  }
  out_bounds = Bounds{w, s, e, n, true};
  return true;
}

}  // namespace

const char* graphical_index_status_name(GraphicalIndexStatus status) {
  switch (status) {
    case GraphicalIndexStatus::Installed: return "Installed";
    case GraphicalIndexStatus::AvailableNotInstalled: return "AvailableNotInstalled";
  }
  return "Unknown";
}

const char* graphical_index_geometry_source_name(GraphicalIndexGeometrySource source) {
  switch (source) {
    case GraphicalIndexGeometrySource::Polygon: return "Polygon";
    case GraphicalIndexGeometrySource::BoundingBox: return "BoundingBox";
  }
  return "Unknown";
}

bool GraphicalIndexFilter::allows_product(ProductId p) const {
  switch (p) {
    case ProductId::S101: return s101;
    case ProductId::S102: return s102;
    case ProductId::S104: return s104;
    case ProductId::S111: return s111;
    case ProductId::S124: return s124;
    default: return false;
  }
}

bool GraphicalIndexFilter::matches(const GraphicalIndexEntry& entry) const {
  if (!allows_product(entry.product)) return false;
  if (entry.status == GraphicalIndexStatus::Installed && !show_installed) return false;
  if (entry.status == GraphicalIndexStatus::AvailableNotInstalled && !show_available) return false;
  return true;
}

bool parse_graphical_index_products_csv(std::string_view csv,
                                        GraphicalIndexFilter& out_filter,
                                        std::string* err) {
  const std::string trimmed = trim_copy(csv);
  if (trimmed.empty()) {
    set_err(err, "--graphical-index-products requires at least one product (S-101,S-102,S-104,S-111,S-124)");
    return false;
  }

  GraphicalIndexFilter f;
  f.s101 = f.s102 = f.s104 = f.s111 = f.s124 = false;
  f.show_installed = out_filter.show_installed;
  f.show_available = out_filter.show_available;

  std::size_t start = 0;
  std::size_t count = 0;
  while (start <= trimmed.size()) {
    const auto comma = trimmed.find(',', start);
    const std::string tok = to_upper_copy(trim_copy(
        comma == std::string::npos ? std::string_view(trimmed).substr(start)
                                   : std::string_view(trimmed).substr(start, comma - start)));
    if (tok.empty()) {
      set_err(err, "empty product token in --graphical-index-products '" + trimmed + "'");
      return false;
    }
    if (tok == "S-101") f.s101 = true;
    else if (tok == "S-102") f.s102 = true;
    else if (tok == "S-104") f.s104 = true;
    else if (tok == "S-111") f.s111 = true;
    else if (tok == "S-124") f.s124 = true;
    else {
      set_err(err, "invalid product token '" + tok +
                       "' (allowed: S-101, S-102, S-104, S-111, S-124)");
      return false;
    }
    ++count;
    if (comma == std::string::npos) break;
    start = comma + 1;
  }

  if (count == 0) {
    set_err(err, "no products specified in --graphical-index-products");
    return false;
  }
  out_filter = f;
  return true;
}

bool parse_gml_coverage_polygon(std::string_view xml_text,
                                GmlCoveragePolygon& out,
                                std::string* err) {
  pugi::xml_document doc;
  const pugi::xml_parse_result res = doc.load_buffer(xml_text.data(), xml_text.size());
  if (!res) {
    set_err(err, std::string("failed to parse GML coverage polygon XML: ") + res.description());
    return false;
  }
  return parse_polygon_node(doc.document_element(), out, err);
}

bool parse_catalog_graphical_index_xml(std::string_view xml_text,
                                       const std::string& source_label,
                                       std::vector<GraphicalIndexEntry>& out_entries,
                                       std::string* err) {
  pugi::xml_document doc;
  const pugi::xml_parse_result res = doc.load_buffer(xml_text.data(), xml_text.size());
  if (!res) {
    set_err(err, "failed to parse catalog XML '" + source_label + "': " + res.description());
    return false;
  }

  pugi::xml_node root = doc.document_element();
  if (!root) {
    set_err(err, "empty catalog XML '" + source_label + "'");
    return false;
  }

  // Collect dataset discovery metadata nodes from CATALOG.XML or S-128 XML.
  std::vector<pugi::xml_node> items;
  collect_local(root, "S100_DatasetDiscoveryMetadata", items);
  if (items.empty()) collect_local(root, "DatasetDiscoveryMetadata", items);
  if (items.empty()) collect_local(root, "ElectronicProduct", items);
  if (items.empty()) collect_local(root, "S128_ElectronicProduct", items);

  for (const auto& item : items) {
    GraphicalIndexEntry entry;
    entry.status = GraphicalIndexStatus::AvailableNotInstalled;
    entry.catalogue_source = source_label;

    // 1. Dataset identity / display name.
    std::string raw_name = find_child_text_local(item, "fileName");
    if (raw_name.empty()) raw_name = find_child_text_local(item, "datasetName");
    if (raw_name.empty()) raw_name = find_child_text_local(item, "datasetTitle");
    if (raw_name.empty()) raw_name = find_child_text_local(item, "name");
    if (raw_name.empty()) {
      if (auto id_attr = item.attribute("gml:id")) raw_name = trim_copy(id_attr.as_string(""));
      else if (auto id_attr2 = item.attribute("id")) raw_name = trim_copy(id_attr2.as_string(""));
    }
    if (raw_name.empty()) continue;

    // Strip file:// URI prefix for display name if present.
    std::string disp = raw_name;
    const auto slash = disp.find_last_of("/\\");
    if (slash != std::string::npos) disp = disp.substr(slash + 1);
    entry.display_name = disp;
    entry.dataset_key = canonical_dataset_key(disp);

    // 2. Product identification.
    ProductId pid = ProductId::Unknown;
    if (auto ps = find_first_local(item, "productSpecification")) {
      pid = detect_product_from_text(find_child_text_local(ps, "productIdentifier"));
      if (pid == ProductId::Unknown) pid = detect_product_from_text(find_child_text_local(ps, "name"));
      if (pid == ProductId::Unknown) pid = detect_product_from_text(ps.text().as_string(""));
    }
    if (pid == ProductId::Unknown) pid = detect_product_from_text(find_child_text_local(item, "productIdentifier"));
    if (pid == ProductId::Unknown) pid = detect_product_from_text(find_child_text_local(item, "productCode"));
    if (pid == ProductId::Unknown) pid = detect_product_from_text(find_child_text_local(item, "product"));
    if (pid == ProductId::Unknown) pid = detect_product_from_filename(disp);
    if (pid == ProductId::Unknown) continue;  // skip non-supported product specifications
    entry.product = pid;

    // 3. Edition / update / display scales (optional).
    int ed = 0;
    if (parse_int_strict(find_child_text_local(item, "editionNumber"), ed) ||
        parse_int_strict(find_child_text_local(item, "edition"), ed)) {
      entry.edition = ed;
    }
    int upd = 0;
    if (parse_int_strict(find_child_text_local(item, "updateNumber"), upd) ||
        parse_int_strict(find_child_text_local(item, "update"), upd)) {
      entry.applied_update = upd;
    }
    std::uint64_t sc = 0;
    if (parse_uint64_strict(find_child_text_local(item, "optimumDisplayScale"), sc)) {
      entry.optimum_display_scale = sc;
    }
    if (parse_uint64_strict(find_child_text_local(item, "minimumDisplayScale"), sc)) {
      entry.minimum_display_scale = sc;
    }
    if (parse_uint64_strict(find_child_text_local(item, "maximumDisplayScale"), sc)) {
      entry.maximum_display_scale = sc;
    }

    // 4. Coverage geometry: prefer Appendix F boundingPolygon / Polygon; fallback EX_GeographicBoundingBox.
    pugi::xml_node bp = find_first_local(item, "boundingPolygon");
    if (!bp) bp = find_first_local(item, "Polygon");
    if (bp) {
      GmlCoveragePolygon poly;
      std::string perr;
      if (!parse_polygon_node(bp, poly, &perr)) {
        set_err(err, "invalid boundingPolygon for dataset '" + entry.display_name + "': " + perr);
        return false;
      }
      entry.geometry_source = GraphicalIndexGeometrySource::Polygon;
      entry.polygon.clear();
      entry.polygon.push_back(std::move(poly.exterior));
      for (auto& h : poly.interiors) entry.polygon.push_back(std::move(h));
      entry.bounds = poly.bounds;
      out_entries.push_back(std::move(entry));
    } else if (auto bbox = find_first_local(item, "EX_GeographicBoundingBox")) {
      Bounds b;
      std::string berr;
      if (!parse_geographic_bbox_node(bbox, b, &berr)) {
        set_err(err, "invalid EX_GeographicBoundingBox for dataset '" + entry.display_name + "': " + berr);
        return false;
      }
      entry.geometry_source = GraphicalIndexGeometrySource::BoundingBox;
      entry.polygon.clear();
      entry.bounds = b;
      out_entries.push_back(std::move(entry));
    }
  }

  return true;
}

bool load_catalog_graphical_index_file(const std::filesystem::path& path,
                                       std::vector<GraphicalIndexEntry>& out_entries,
                                       std::string* err) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    set_err(err, "cannot open catalog file '" + path.string() + "'");
    return false;
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  return parse_catalog_graphical_index_xml(ss.str(), path.filename().string(), out_entries, err);
}

GraphicalIndex build_graphical_index(const SystemDatabase* sysdb,
                                     const std::vector<GraphicalIndexEntry>& catalog_entries,
                                     const GraphicalIndexFilter& filter) {
  GraphicalIndex result;
  std::set<std::pair<ProductId, std::string>> installed_keys;

  // 1. Collect Installed datasets from read-only SystemDatabase coverages.
  if (sysdb) {
    for (const auto& cov : sysdb->coverages()) {
      if (!cov.bounds.valid) continue;
      const std::string ckey = canonical_dataset_key(cov.key);
      installed_keys.insert({cov.product, ckey});

      GraphicalIndexEntry entry;
      entry.product = cov.product;
      entry.dataset_key = ckey;
      entry.display_name = cov.key;
      entry.status = GraphicalIndexStatus::Installed;
      if (!cov.polygon.empty()) {
        entry.geometry_source = GraphicalIndexGeometrySource::Polygon;
        entry.polygon = cov.polygon;
      } else {
        entry.geometry_source = GraphicalIndexGeometrySource::BoundingBox;
      }
      entry.bounds = cov.bounds;
      entry.edition = cov.edition;
      entry.applied_update = cov.applied_update;
      entry.optimum_display_scale = cov.optimum_display_scale;
      entry.minimum_display_scale = cov.minimum_display_scale;
      entry.maximum_display_scale = cov.maximum_display_scale;

      if (filter.matches(entry)) {
        result.entries.push_back(std::move(entry));
      }
    }
  }

  // 2. Append AvailableNotInstalled entries from external CATALOG.XML / S-128, deduplicated against Installed.
  std::set<std::pair<ProductId, std::string>> added_available_keys;
  for (const auto& raw_entry : catalog_entries) {
    if (!raw_entry.bounds.valid) continue;
    const std::string ckey = canonical_dataset_key(
        raw_entry.dataset_key.empty() ? raw_entry.display_name : raw_entry.dataset_key);
    const auto id_pair = std::make_pair(raw_entry.product, ckey);
    if (installed_keys.count(id_pair) > 0) continue;      // already installed: do not duplicate
    if (added_available_keys.count(id_pair) > 0) continue;  // deduplicate across repeated catalogs
    added_available_keys.insert(id_pair);

    GraphicalIndexEntry entry = raw_entry;
    entry.dataset_key = ckey;
    if (entry.display_name.empty()) entry.display_name = ckey;
    entry.status = GraphicalIndexStatus::AvailableNotInstalled;
    entry.geometry_source = entry.polygon.empty() ? GraphicalIndexGeometrySource::BoundingBox
                                                  : GraphicalIndexGeometrySource::Polygon;
    if (filter.matches(entry)) {
      result.entries.push_back(std::move(entry));
    }
  }

  // 3. Deterministic sort by (product, status, dataset_key, bounds).
  std::sort(result.entries.begin(), result.entries.end(),
            [](const GraphicalIndexEntry& a, const GraphicalIndexEntry& b) {
              return std::make_tuple(static_cast<int>(a.product),
                                     static_cast<int>(a.status),
                                     a.dataset_key,
                                     a.display_name,
                                     a.bounds.west,
                                     a.bounds.south) <
                     std::make_tuple(static_cast<int>(b.product),
                                     static_cast<int>(b.status),
                                     b.dataset_key,
                                     b.display_name,
                                     b.bounds.west,
                                     b.bounds.south);
            });

  // 4. Summaries.
  for (const auto& e : result.entries) {
    if (e.status == GraphicalIndexStatus::Installed) ++result.installed_count;
    else ++result.available_count;
    ++result.per_product_counts[e.product];
  }

  return result;
}

GraphicalIndexStyle graphical_index_style(ProductId product,
                                          GraphicalIndexStatus status,
                                          std::string_view palette_name) {
  const std::string pal = to_lower_copy(palette_name);
  const bool is_night = (pal == "night");
  const bool is_dusk = (pal == "dusk");

  GraphicalIndexRgb base{80, 120, 180, 255};
  switch (product) {
    case ProductId::S101:
      base = is_night ? GraphicalIndexRgb{56, 132, 224, 235}
                      : (is_dusk ? GraphicalIndexRgb{48, 130, 220, 240}
                                 : GraphicalIndexRgb{0, 87, 184, 245});
      break;
    case ProductId::S102:
      base = is_night ? GraphicalIndexRgb{38, 166, 118, 235}
                      : (is_dusk ? GraphicalIndexRgb{42, 172, 124, 240}
                                 : GraphicalIndexRgb{0, 135, 90, 245});
      break;
    case ProductId::S104:
      base = is_night ? GraphicalIndexRgb{154, 92, 222, 235}
                      : (is_dusk ? GraphicalIndexRgb{158, 96, 226, 240}
                                 : GraphicalIndexRgb{123, 44, 191, 245});
      break;
    case ProductId::S111:
      base = is_night ? GraphicalIndexRgb{214, 126, 36, 235}
                      : (is_dusk ? GraphicalIndexRgb{224, 134, 42, 240}
                                 : GraphicalIndexRgb{217, 95, 2, 245});
      break;
    case ProductId::S124:
      base = is_night ? GraphicalIndexRgb{208, 66, 104, 235}
                      : (is_dusk ? GraphicalIndexRgb{218, 72, 112, 240}
                                 : GraphicalIndexRgb{201, 24, 74, 245});
      break;
    default:
      break;
  }

  GraphicalIndexStyle st;
  st.stroke = base;
  if (status == GraphicalIndexStatus::Installed) {
    st.dashed = false;
    st.tag.clear();
    st.fill = GraphicalIndexRgb{base.r, base.g, base.b, static_cast<std::uint8_t>(is_night ? 44 : 38)};
  } else {
    st.dashed = true;
    st.tag = "[Avail]";
    st.fill = GraphicalIndexRgb{base.r, base.g, base.b, static_cast<std::uint8_t>(is_night ? 28 : 24)};
  }
  return st;
}

std::string format_graphical_index_text(const GraphicalIndex& index,
                                        const GraphicalIndexFilter& filter) {
  std::ostringstream out;
  out << "=== Graphical Index (S-98 §12.5 & Appendix F) ===\n";

  // Active filter summary.
  std::vector<std::string> enabled_prods;
  if (filter.s101) enabled_prods.emplace_back("S-101");
  if (filter.s102) enabled_prods.emplace_back("S-102");
  if (filter.s104) enabled_prods.emplace_back("S-104");
  if (filter.s111) enabled_prods.emplace_back("S-111");
  if (filter.s124) enabled_prods.emplace_back("S-124");
  out << "Filter: products=";
  if (enabled_prods.empty()) {
    out << "none";
  } else {
    for (std::size_t i = 0; i < enabled_prods.size(); ++i) {
      if (i) out << ",";
      out << enabled_prods[i];
    }
  }
  out << " | installed=" << (filter.show_installed ? "on" : "off")
      << " | available=" << (filter.show_available ? "on" : "off") << "\n";

  out << "Summary: Total=" << index.entries.size()
      << " Installed=" << index.installed_count
      << " AvailableNotInstalled=" << index.available_count << "\n";

  out << "Per-Product:";
  const ProductId all_products[] = {
      ProductId::S101, ProductId::S102, ProductId::S104, ProductId::S111, ProductId::S124};
  for (ProductId pid : all_products) {
    const auto it = index.per_product_counts.find(pid);
    const std::size_t cnt = (it != index.per_product_counts.end()) ? it->second : 0;
    out << " " << product_name(pid) << "=" << cnt;
  }
  out << "\n";

  if (index.entries.empty()) {
    out << "  (no datasets matching active filter)\n";
    return out.str();
  }

  out << std::fixed << std::setprecision(4);
  for (const auto& e : index.entries) {
    const char* badge = (e.status == GraphicalIndexStatus::Installed) ? "[Installed]" : "[Avail]";
    out << "  - " << badge << " " << product_name(e.product) << " " << e.dataset_key;
    if (e.edition > 0 || e.applied_update > 0) {
      out << " (Ed " << e.edition << " Upd " << e.applied_update << ")";
    }
    out << " | ";
    if (e.geometry_source == GraphicalIndexGeometrySource::Polygon && !e.polygon.empty()) {
      const std::size_t holes = e.polygon.size() > 1 ? (e.polygon.size() - 1) : 0;
      out << "Polygon(1 ext, " << holes << " holes)";
    } else {
      out << "BoundingBox";
    }
    if (e.optimum_display_scale) {
      out << " | optScale=1:" << *e.optimum_display_scale;
    } else if (e.minimum_display_scale || e.maximum_display_scale) {
      out << " | scale=";
      if (e.maximum_display_scale) out << "1:" << *e.maximum_display_scale;
      else out << "*";
      out << "..";
      if (e.minimum_display_scale) out << "1:" << *e.minimum_display_scale;
      else out << "*";
    }
    out << " | bounds=[" << e.bounds.west << "," << e.bounds.south << " .. "
        << e.bounds.east << "," << e.bounds.north << "]";
    if (!e.catalogue_source.empty()) {
      out << " | src=" << e.catalogue_source;
    }
    out << "\n";
  }

  return out.str();
}

}  // namespace s100
