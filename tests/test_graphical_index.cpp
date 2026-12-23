// Pure C++17 (Qt-free) native CTest for IHO-S100-GRAPHICAL-INDEX
// (S-98 Ed 2.0.0 §12.5 + Appendix F: Multi-Product Graphical Indexes & GML Coverage Polygons).

#include "s100/graphical_index.hpp"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void check(bool cond, const char* msg) {
  if (!cond) {
    std::fprintf(stderr, "FAIL: %s\n", msg);
    ++g_failures;
  }
}

bool near(double a, double b, double eps = 1e-9) {
  return std::abs(a - b) <= eps;
}

void test_appendix_f_gml_polygon_valid() {
  // S-98 Appendix F: EPSG:4326 (lat lon) exterior + 2 interior holes.
  const std::string xml = R"(
<S100XC:boundingPolygon xmlns:S100XC="http://www.iho.int/s100/xc/5.2"
                        xmlns:gex="http://standards.iso.org/iso/19115/-3/gex/1.0"
                        xmlns:gml="http://www.opengis.net/gml/3.2">
  <gex:polygon>
    <gml:Polygon gml:id="cov1" srsName="http://www.opengis.net/def/crs/EPSG/0/4326">
      <gml:exterior>
        <gml:LinearRing>
          <gml:posList>61.80 -32.70 61.80 -32.40 62.00 -32.40 62.00 -32.70 61.80 -32.70</gml:posList>
        </gml:LinearRing>
      </gml:exterior>
      <gml:interior>
        <gml:LinearRing>
          <gml:posList>61.85 -32.60 61.85 -32.55 61.90 -32.55 61.90 -32.60 61.85 -32.60</gml:posList>
        </gml:LinearRing>
      </gml:interior>
      <gml:interior>
        <gml:LinearRing>
          <gml:posList>61.92 -32.50 61.92 -32.46 61.96 -32.46 61.96 -32.50 61.92 -32.50</gml:posList>
        </gml:LinearRing>
      </gml:interior>
    </gml:Polygon>
  </gex:polygon>
</S100XC:boundingPolygon>
)";

  s100::GmlCoveragePolygon poly;
  std::string err;
  check(s100::parse_gml_coverage_polygon(xml, poly, &err), "valid Appendix F polygon parses");
  check(err.empty(), "valid polygon has empty error");
  check(poly.exterior.points.size() == 5, "exterior has 5 points (closed)");
  check(poly.interiors.size() == 2, "polygon has 2 interior holes");
  check(poly.interiors[0].points.size() == 5, "hole 0 has 5 points");
  check(poly.interiors[1].points.size() == 5, "hole 1 has 5 points");

  // Axis swap verification: EPSG:4326 (lat=61.80, lon=-32.70) -> Point{lon=-32.70, lat=61.80}.
  check(near(poly.exterior.points[0].lon, -32.70), "axis swap point[0].lon == -32.70");
  check(near(poly.exterior.points[0].lat, 61.80), "axis swap point[0].lat == 61.80");
  check(near(poly.exterior.points[2].lon, -32.40), "axis swap point[2].lon == -32.40");
  check(near(poly.exterior.points[2].lat, 62.00), "axis swap point[2].lat == 62.00");

  // WGS84 Bounds from exterior ring.
  check(poly.bounds.valid, "polygon bounds valid");
  check(near(poly.bounds.west, -32.70), "bounds.min_lon == -32.70");
  check(near(poly.bounds.east, -32.40), "bounds.max_lon == -32.40");
  check(near(poly.bounds.south, 61.80), "bounds.min_lat == 61.80");
  check(near(poly.bounds.north, 62.00), "bounds.max_lat == 62.00");
}

void test_appendix_f_gml_polygon_rejections() {
  s100::GmlCoveragePolygon poly;
  std::string err;

  // 1. Unclosed ring
  const std::string unclosed = R"(
<gml:Polygon xmlns:gml="http://www.opengis.net/gml/3.2">
  <gml:exterior><gml:LinearRing>
    <gml:posList>61.80 -32.70 61.80 -32.40 62.00 -32.40 62.00 -32.70</gml:posList>
  </gml:LinearRing></gml:exterior>
</gml:Polygon>)";
  err.clear();
  check(!s100::parse_gml_coverage_polygon(unclosed, poly, &err), "reject unclosed ring");
  check(!err.empty(), "unclosed ring has diagnostic");

  // 2. Fewer than 4 coordinate pairs
  const std::string too_few = R"(
<gml:Polygon xmlns:gml="http://www.opengis.net/gml/3.2">
  <gml:exterior><gml:LinearRing>
    <gml:posList>61.80 -32.70 61.80 -32.40 61.80 -32.70</gml:posList>
  </gml:LinearRing></gml:exterior>
</gml:Polygon>)";
  err.clear();
  check(!s100::parse_gml_coverage_polygon(too_few, poly, &err), "reject <4 pairs");
  check(!err.empty(), "<4 pairs has diagnostic");

  // 3. Odd coordinate count
  const std::string odd_count = R"(
<gml:Polygon xmlns:gml="http://www.opengis.net/gml/3.2">
  <gml:exterior><gml:LinearRing>
    <gml:posList>61.80 -32.70 61.80 -32.40 62.00 -32.40 61.80 -32.70 99.0</gml:posList>
  </gml:LinearRing></gml:exterior>
</gml:Polygon>)";
  err.clear();
  check(!s100::parse_gml_coverage_polygon(odd_count, poly, &err), "reject odd coordinate count");
  check(!err.empty(), "odd count has diagnostic");

  // 4. Out-of-range latitude (|lat| > 90)
  const std::string bad_lat = R"(
<gml:Polygon xmlns:gml="http://www.opengis.net/gml/3.2">
  <gml:exterior><gml:LinearRing>
    <gml:posList>95.0 -32.70 61.80 -32.40 62.00 -32.40 95.0 -32.70</gml:posList>
  </gml:LinearRing></gml:exterior>
</gml:Polygon>)";
  err.clear();
  check(!s100::parse_gml_coverage_polygon(bad_lat, poly, &err), "reject lat > 90");
  check(!err.empty(), "lat > 90 has diagnostic");

  // 5. Out-of-range longitude (|lon| > 180)
  const std::string bad_lon = R"(
<gml:Polygon xmlns:gml="http://www.opengis.net/gml/3.2">
  <gml:exterior><gml:LinearRing>
    <gml:posList>61.80 -190.0 61.80 -32.40 62.00 -32.40 61.80 -190.0</gml:posList>
  </gml:LinearRing></gml:exterior>
</gml:Polygon>)";
  err.clear();
  check(!s100::parse_gml_coverage_polygon(bad_lon, poly, &err), "reject lon < -180");
  check(!err.empty(), "lon < -180 has diagnostic");

  // 6. Missing exterior
  const std::string no_ext = R"(
<gml:Polygon xmlns:gml="http://www.opengis.net/gml/3.2">
  <gml:interior><gml:LinearRing>
    <gml:posList>61.80 -32.70 61.80 -32.40 62.00 -32.40 61.80 -32.70</gml:posList>
  </gml:LinearRing></gml:interior>
</gml:Polygon>)";
  err.clear();
  check(!s100::parse_gml_coverage_polygon(no_ext, poly, &err), "reject missing exterior");
  check(!err.empty(), "missing exterior has diagnostic");
}

void test_catalog_parsing_dedup_filter_and_styles() {
  const std::string catalog_xml = R"(<?xml version="1.0" encoding="UTF-8"?>
<S100XC:S100_ExchangeCatalogue xmlns:S100XC="http://www.iho.int/s100/xc/5.2"
                               xmlns:gex="http://standards.iso.org/iso/19115/-3/gex/1.0"
                               xmlns:gco="http://standards.iso.org/iso/19115/-3/gco/1.0"
                               xmlns:gml="http://www.opengis.net/gml/3.2">
  <S100XC:datasetDiscoveryMetadata>
    <S100XC:S100_DatasetDiscoveryMetadata>
      <S100XC:fileName>file:/101/101AVAIL001.000</S100XC:fileName>
      <S100XC:editionNumber>3</S100XC:editionNumber>
      <S100XC:updateNumber>1</S100XC:updateNumber>
      <S100XC:productSpecification>
        <S100XC:productIdentifier>S-101</S100XC:productIdentifier>
      </S100XC:productSpecification>
      <S100XC:dataCoverage>
        <S100XC:boundingPolygon>
          <gex:polygon>
            <gml:Polygon gml:id="av1" srsName="http://www.opengis.net/def/crs/EPSG/0/4326">
              <gml:exterior><gml:LinearRing>
                <gml:posList>61.87 -32.59 61.87 -32.52 61.95 -32.52 61.95 -32.59 61.87 -32.59</gml:posList>
              </gml:LinearRing></gml:exterior>
              <gml:interior><gml:LinearRing>
                <gml:posList>61.90 -32.57 61.90 -32.54 61.92 -32.54 61.92 -32.57 61.90 -32.57</gml:posList>
              </gml:LinearRing></gml:interior>
            </gml:Polygon>
          </gex:polygon>
        </S100XC:boundingPolygon>
        <S100XC:optimumDisplayScale>22000</S100XC:optimumDisplayScale>
      </S100XC:dataCoverage>
    </S100XC:S100_DatasetDiscoveryMetadata>
  </S100XC:datasetDiscoveryMetadata>
  <S100XC:datasetDiscoveryMetadata>
    <S100XC:S100_DatasetDiscoveryMetadata>
      <S100XC:fileName>file:/102/102AVAIL002.h5</S100XC:fileName>
      <S100XC:editionNumber>2</S100XC:editionNumber>
      <S100XC:productSpecification>
        <S100XC:productIdentifier>S-102</S100XC:productIdentifier>
      </S100XC:productSpecification>
      <gex:EX_GeographicBoundingBox>
        <gex:westBoundLongitude><gco:Decimal>-32.60</gco:Decimal></gex:westBoundLongitude>
        <gex:eastBoundLongitude><gco:Decimal>-32.50</gco:Decimal></gex:eastBoundLongitude>
        <gex:southBoundLatitude><gco:Decimal>61.85</gco:Decimal></gex:southBoundLatitude>
        <gex:northBoundLatitude><gco:Decimal>61.96</gco:Decimal></gex:northBoundLatitude>
      </gex:EX_GeographicBoundingBox>
    </S100XC:S100_DatasetDiscoveryMetadata>
  </S100XC:datasetDiscoveryMetadata>
  <S100XC:datasetDiscoveryMetadata>
    <S100XC:S100_DatasetDiscoveryMetadata>
      <S100XC:fileName>file:/104/104AVAIL003.h5</S100XC:fileName>
      <S100XC:productSpecification><S100XC:productIdentifier>S-104</S100XC:productIdentifier></S100XC:productSpecification>
      <gex:EX_GeographicBoundingBox>
        <gex:westBoundLongitude>-32.60</gex:westBoundLongitude>
        <gex:eastBoundLongitude>-32.50</gex:eastBoundLongitude>
        <gex:southBoundLatitude>61.85</gex:southBoundLatitude>
        <gex:northBoundLatitude>61.96</gex:northBoundLatitude>
      </gex:EX_GeographicBoundingBox>
    </S100XC:S100_DatasetDiscoveryMetadata>
  </S100XC:datasetDiscoveryMetadata>
  <S100XC:datasetDiscoveryMetadata>
    <S100XC:S100_DatasetDiscoveryMetadata>
      <S100XC:fileName>file:/111/111AVAIL004.h5</S100XC:fileName>
      <S100XC:productSpecification><S100XC:productIdentifier>S-111</S100XC:productIdentifier></S100XC:productSpecification>
      <gex:EX_GeographicBoundingBox>
        <gex:westBoundLongitude>-32.60</gex:westBoundLongitude>
        <gex:eastBoundLongitude>-32.50</gex:eastBoundLongitude>
        <gex:southBoundLatitude>61.85</gex:southBoundLatitude>
        <gex:northBoundLatitude>61.96</gex:northBoundLatitude>
      </gex:EX_GeographicBoundingBox>
    </S100XC:S100_DatasetDiscoveryMetadata>
  </S100XC:datasetDiscoveryMetadata>
  <S100XC:datasetDiscoveryMetadata>
    <S100XC:S100_DatasetDiscoveryMetadata>
      <S100XC:fileName>file:/124/124AVAIL005.gml</S100XC:fileName>
      <S100XC:productSpecification><S100XC:productIdentifier>S-124</S100XC:productIdentifier></S100XC:productSpecification>
      <gex:EX_GeographicBoundingBox>
        <gex:westBoundLongitude>-32.60</gex:westBoundLongitude>
        <gex:eastBoundLongitude>-32.50</gex:eastBoundLongitude>
        <gex:southBoundLatitude>61.85</gex:southBoundLatitude>
        <gex:northBoundLatitude>61.96</gex:northBoundLatitude>
      </gex:EX_GeographicBoundingBox>
    </S100XC:S100_DatasetDiscoveryMetadata>
  </S100XC:datasetDiscoveryMetadata>
</S100XC:S100_ExchangeCatalogue>
)";

  std::vector<s100::GraphicalIndexEntry> entries;
  std::string err;
  check(s100::parse_catalog_graphical_index_xml(catalog_xml, "CATALOG.XML", entries, &err),
        "parse multi-product CATALOG.XML");
  check(entries.size() == 5, "parsed 5 product entries");
  check(entries[0].product == s100::ProductId::S101, "entry 0 is S-101");
  check(entries[0].geometry_source == s100::GraphicalIndexGeometrySource::Polygon, "entry 0 is Polygon");
  check(entries[0].polygon.size() == 2, "entry 0 has exterior + 1 interior hole");
  check(entries[0].optimum_display_scale.has_value() && *entries[0].optimum_display_scale == 22000,
        "entry 0 optimumDisplayScale == 22000");
  check(entries[1].product == s100::ProductId::S102, "entry 1 is S-102");
  check(entries[1].geometry_source == s100::GraphicalIndexGeometrySource::BoundingBox,
        "entry 1 bbox fallback");

  // Duplicate available entry should deduplicate.
  std::vector<s100::GraphicalIndexEntry> with_dup = entries;
  with_dup.push_back(entries[0]);
  const auto full_idx = s100::build_graphical_index(nullptr, with_dup);
  check(full_idx.entries.size() == 5, "duplicate available entry deduplicated to 5");
  check(full_idx.available_count == 5, "available_count == 5");
  check(full_idx.installed_count == 0, "installed_count == 0");

  // Product CSV filter: case-insensitive subset S-101,s-102.
  s100::GraphicalIndexFilter sub_filter;
  check(s100::parse_graphical_index_products_csv("s-101, S-102", sub_filter, &err),
        "parse valid products CSV");
  check(sub_filter.s101 && sub_filter.s102 && !sub_filter.s104 && !sub_filter.s111 && !sub_filter.s124,
        "subset filter flags match");
  const auto sub_idx = s100::build_graphical_index(nullptr, entries, sub_filter);
  check(sub_idx.entries.size() == 2, "filtered index has 2 entries");

  // Invalid product token rejected.
  s100::GraphicalIndexFilter bad_filter;
  err.clear();
  check(!s100::parse_graphical_index_products_csv("S-101,S-999", bad_filter, &err),
        "invalid product token rejected");
  check(!err.empty(), "invalid product token diagnostic non-empty");

  // Deterministic text dump.
  const std::string txt1 = s100::format_graphical_index_text(full_idx);
  const std::string txt2 = s100::format_graphical_index_text(full_idx);
  check(txt1 == txt2, "format_graphical_index_text is deterministic");
  check(txt1.find("Graphical Index") != std::string::npos, "text has header");
  check(txt1.find("101AVAIL001") != std::string::npos, "text lists 101AVAIL001");
  check(txt1.find("Polygon(1 ext, 1 holes)") != std::string::npos, "text lists ring+hole count");
  check(txt1.find("BoundingBox") != std::string::npos, "text lists BoundingBox");

  // Styles: distinct per-product hues across Day/Dusk/Night, solid vs dashed + [Avail].
  for (const char* pal : {"Day", "Dusk", "Night"}) {
    const auto st101_i = s100::graphical_index_style(s100::ProductId::S101, s100::GraphicalIndexStatus::Installed, pal);
    const auto st101_a = s100::graphical_index_style(s100::ProductId::S101, s100::GraphicalIndexStatus::AvailableNotInstalled, pal);
    const auto st102_i = s100::graphical_index_style(s100::ProductId::S102, s100::GraphicalIndexStatus::Installed, pal);
    const auto st104_i = s100::graphical_index_style(s100::ProductId::S104, s100::GraphicalIndexStatus::Installed, pal);
    const auto st111_i = s100::graphical_index_style(s100::ProductId::S111, s100::GraphicalIndexStatus::Installed, pal);
    const auto st124_i = s100::graphical_index_style(s100::ProductId::S124, s100::GraphicalIndexStatus::Installed, pal);
    check(!st101_i.dashed && st101_i.tag.empty(), "Installed style is solid with empty tag");
    check(st101_a.dashed && st101_a.tag == "[Avail]", "Available style is dashed with [Avail] tag");
    auto diff_rgb = [](const s100::GraphicalIndexRgb& a, const s100::GraphicalIndexRgb& b) {
      return a.r != b.r || a.g != b.g || a.b != b.b;
    };
    check(diff_rgb(st101_i.stroke, st102_i.stroke), "S-101 != S-102 stroke");
    check(diff_rgb(st102_i.stroke, st104_i.stroke), "S-102 != S-104 stroke");
    check(diff_rgb(st104_i.stroke, st111_i.stroke), "S-104 != S-111 stroke");
    check(diff_rgb(st111_i.stroke, st124_i.stroke), "S-111 != S-124 stroke");
  }
}

}  // namespace

int main() {
  test_appendix_f_gml_polygon_valid();
  test_appendix_f_gml_polygon_rejections();
  test_catalog_parsing_dedup_filter_and_styles();

  if (g_failures > 0) {
    std::fprintf(stderr, "s100_graphical_index: %d FAILED\n", g_failures);
    return 1;
  }
  std::printf("s100_graphical_index: ALL CHECKS PASSED\n");
  return 0;
}
