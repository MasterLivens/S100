#pragma once

// Pure C++17 (Qt-free) S-98 Ed 2.0.0 §12.5 + Appendix F:
// Multi-Product Graphical Indexes & GML Coverage Polygons.
// Contract: docs/graphical-index-contract.md (IHO-S100-GRAPHICAL-INDEX).

#include "s100/dataset.hpp"
#include "s100/product.hpp"
#include "s100/sysdb.hpp"
#include "s100/types.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class GraphicalIndexStatus {
  Installed,
  AvailableNotInstalled,
};

enum class GraphicalIndexGeometrySource {
  Polygon,
  BoundingBox,
};

const char* graphical_index_status_name(GraphicalIndexStatus status);
const char* graphical_index_geometry_source_name(GraphicalIndexGeometrySource source);

struct GraphicalIndexRgb {
  std::uint8_t r{0};
  std::uint8_t g{0};
  std::uint8_t b{0};
  std::uint8_t a{255};
};

struct GraphicalIndexStyle {
  GraphicalIndexRgb stroke;
  GraphicalIndexRgb fill;
  bool dashed{false};
  std::string tag;  // empty for Installed, "[Avail]" for AvailableNotInstalled
};

struct GmlCoveragePolygon {
  Ring exterior;
  std::vector<Ring> interiors;
  Bounds bounds;
  std::string srs_name;
};

struct GraphicalIndexEntry {
  ProductId product{ProductId::Unknown};
  std::string dataset_key;
  std::string display_name;
  GraphicalIndexStatus status{GraphicalIndexStatus::Installed};
  GraphicalIndexGeometrySource geometry_source{GraphicalIndexGeometrySource::BoundingBox};
  std::vector<Ring> polygon;  // [0]=exterior, [1..N]=interior holes; empty for BoundingBox
  Bounds bounds;
  int edition{0};
  int applied_update{0};
  std::optional<std::uint64_t> optimum_display_scale;
  std::optional<std::uint64_t> minimum_display_scale;
  std::optional<std::uint64_t> maximum_display_scale;
  std::string catalogue_source;
};

struct GraphicalIndexFilter {
  bool s101{true};
  bool s102{true};
  bool s104{true};
  bool s111{true};
  bool s124{true};
  bool show_installed{true};
  bool show_available{true};

  bool allows_product(ProductId p) const;
  bool matches(const GraphicalIndexEntry& entry) const;
};

struct GraphicalIndex {
  std::vector<GraphicalIndexEntry> entries;
  std::size_t installed_count{0};
  std::size_t available_count{0};
  std::map<ProductId, std::size_t> per_product_counts;
};

/** Parse comma-separated product filter (case-insensitive subset of S-101,S-102,S-104,S-111,S-124). */
bool parse_graphical_index_products_csv(std::string_view csv,
                                        GraphicalIndexFilter& out_filter,
                                        std::string* err = nullptr);

/**
 * Parse an S-98 Appendix F GML Coverage Polygon snippet or element
 * (<S100XC:boundingPolygon> / <gml:Polygon> with single <gml:exterior> and 0..N <gml:interior> rings).
 * Performs EPSG:4326 (lat, lon) -> (lon, lat) axis swap, validates finite even coordinates,
 * >= 4 pairs per ring, closed rings (first == last within 1e-9), and WGS84 range (|lat|<=90, |lon|<=180).
 */
bool parse_gml_coverage_polygon(std::string_view xml_text,
                                GmlCoveragePolygon& out,
                                std::string* err = nullptr);

/**
 * Parse external CATALOG.XML or S-128 XML discovery metadata into AvailableNotInstalled
 * GraphicalIndexEntry items (supporting Appendix F GML boundingPolygon and EX_GeographicBoundingBox fallback).
 */
bool parse_catalog_graphical_index_xml(std::string_view xml_text,
                                       const std::string& source_label,
                                       std::vector<GraphicalIndexEntry>& out_entries,
                                       std::string* err = nullptr);

/** Load and parse an external CATALOG.XML or S-128 XML file from disk. */
bool load_catalog_graphical_index_file(const std::filesystem::path& path,
                                       std::vector<GraphicalIndexEntry>& out_entries,
                                       std::string* err = nullptr);

/**
 * Build a deterministic multi-product Graphical Index from read-only SystemDatabase coverages
 * and optional external CATALOG.XML / S-128 available-not-installed entries (deduplicated by
 * (product, canonical dataset key) against installed datasets), filtered by `filter`.
 */
GraphicalIndex build_graphical_index(const SystemDatabase* sysdb,
                                     const std::vector<GraphicalIndexEntry>& catalog_entries = {},
                                     const GraphicalIndexFilter& filter = {});

/** Deterministic Day/Dusk/Night per-product visual style (solid for Installed, dashed + [Avail] for Available). */
GraphicalIndexStyle graphical_index_style(ProductId product,
                                          GraphicalIndexStatus status,
                                          std::string_view palette_name = "Day");

/** Deterministic human-readable text dump sorted by (product, status, dataset_key). */
std::string format_graphical_index_text(const GraphicalIndex& index,
                                        const GraphicalIndexFilter& filter = {});

}  // namespace s100
