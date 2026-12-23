// Native CTest for IHO-S100-NAVWARN-MGMT (S-98 §12.13 S-124 NAVWARN management).

#include "s100/dataset.hpp"
#include "s100/nav_warning.hpp"
#include "s100/navwarn_manager.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

int g_failures = 0;

void check(bool cond, const char* msg) {
  if (!cond) {
    std::fprintf(stderr, "FAIL: %s\n", msg);
    ++g_failures;
  }
}

std::filesystem::path write_temp_gml(const std::string& name, const std::string& content) {
  const auto dir = std::filesystem::temp_directory_path() / "s100_navwarn_mgmt_test";
  std::filesystem::create_directories(dir);
  const auto path = dir / name;
  std::ofstream out(path, std::ios::binary);
  out << content;
  return path;
}

void test_gml_metadata_and_legacy_compat() {
  // 1. Rich S-124 GML with all additive metadata + NAVWARNAreaAffected + TextPlacement.
  const std::string rich_gml = R"xml(<?xml version="1.0" encoding="UTF-8"?>
<S124:Dataset xmlns:S124="http://www.iho.int/S124/2.0"
              xmlns:gml="http://www.opengis.net/gml/3.2"
              productId="S-124">
  <S124:NavigationalWarning gml:id="NW-101">
    <S124:title>Submerged Cable Works</S124:title>
    <S124:message>Cable laying vessel operating.</S124:message>
    <S124:warningType>Coastal Navigational Warning</S124:warningType>
    <S124:producer>UKHO</S124:producer>
    <S124:series>NAVAREA I</S124:series>
    <S124:publicationTime>2026-06-15T08:00:00Z</S124:publicationTime>
    <S124:receivedTime>2026-06-15T08:15:00Z</S124:receivedTime>
    <S124:cancellationDate>2026-06-20T00:00:00Z</S124:cancellationDate>
    <S124:fixedDateRange>
      <S124:dateStart>2026-06-15T00:00:00Z</S124:dateStart>
      <S124:dateEnd>2026-06-19T23:59:59Z</S124:dateEnd>
    </S124:fixedDateRange>
    <S124:geometry>
      <gml:Point srsName="EPSG:4326"><gml:pos>103.85 1.25</gml:pos></gml:Point>
    </S124:geometry>
    <S124:NAVWARNAreaAffected>
      <gml:Polygon srsName="EPSG:4326">
        <gml:exterior><gml:LinearRing>
          <gml:posList>103.80 1.20 103.90 1.20 103.90 1.30 103.80 1.30 103.80 1.20</gml:posList>
        </gml:LinearRing></gml:exterior>
      </gml:Polygon>
    </S124:NAVWARNAreaAffected>
  </S124:NavigationalWarning>
  <S124:NavigationalWarning gml:id="NW-102">
    <S124:title>Cancelled Firing Exercise</S124:title>
    <S124:warningType>NAVAREA Navigational Warning</S124:warningType>
    <S124:producer>NOAA</S124:producer>
    <S124:series>NAVAREA IV</S124:series>
    <S124:publicationTime>2026-06-10T05:00:00Z</S124:publicationTime>
    <S124:cancelled>true</S124:cancelled>
    <S124:geometry>
      <gml:Point srsName="EPSG:4326"><gml:pos>103.95 1.35</gml:pos></gml:Point>
    </S124:geometry>
  </S124:NavigationalWarning>
</S124:Dataset>
)xml";

  const auto rich_path = write_temp_gml("rich_s124.gml", rich_gml);
  s100::NavWarningDataset ds;
  s100::LoadError err;
  check(s100::load_s124(rich_path, ds, &err), "load rich S-124 GML");
  check(ds.warnings.size() == 2, "parsed 2 warnings");
  if (ds.warnings.size() == 2) {
    const auto& w1 = ds.warnings[0];
    check(w1.id == "NW-101", "w1 id");
    check(w1.warning_type == "Coastal Navigational Warning", "w1 warning_type inherited from preamble");
    check(w1.producer == "UKHO", "w1 producer inherited from preamble");
    check(w1.series == "NAVAREA I", "w1 series inherited from preamble");
    check(w1.publication_time_iso == "2026-06-15T08:00:00Z", "w1 publication_time_iso");
    check(w1.received_time_iso == "2026-06-15T08:15:00Z", "w1 received_time_iso");
    check(w1.cancellation_date_iso == "2026-06-20T00:00:00Z", "w1 cancellation_date_iso");
    check(w1.date_start_iso == "2026-06-15T00:00:00Z", "w1 date_start_iso");
    check(w1.date_end_iso == "2026-06-19T23:59:59Z", "w1 date_end_iso");
    check(!w1.cancelled, "w1 not cancelled");
    check(w1.area_affected.size() == 1 && w1.area_affected[0].kind == s100::GeometryKind::Polygon,
          "w1 NAVWARNAreaAffected polygon parsed");

    const auto& w2 = ds.warnings[1];
    check(w2.id == "NW-102", "w2 id");
    check(w2.cancelled, "w2 explicit cancelled=true");
    check(w2.producer == "NOAA", "w2 producer");
    check(w2.series == "NAVAREA IV", "w2 series");
  }

  // 2. Legacy minimal S-124 GML remains 100% compatible with safe defaults.
  const std::string legacy_gml = R"xml(<?xml version="1.0" encoding="UTF-8"?>
<S124:Dataset xmlns:S124="http://www.iho.int/S124/2.0"
              xmlns:gml="http://www.opengis.net/gml/3.2"
              productId="S-124">
  <S124:NavigationalWarning gml:id="LEG-1">
    <S124:title>Legacy Warning</S124:title>
    <S124:geometry>
      <gml:Point srsName="EPSG:4326"><gml:pos>20.0 10.0</gml:pos></gml:Point>
    </S124:geometry>
  </S124:NavigationalWarning>
</S124:Dataset>
)xml";
  const auto leg_path = write_temp_gml("legacy_s124.gml", legacy_gml);
  s100::NavWarningDataset leg_ds;
  check(s100::load_s124(leg_path, leg_ds, &err), "load legacy minimal S-124 GML");
  check(leg_ds.warnings.size() == 1, "legacy parsed 1 warning");
  if (leg_ds.warnings.size() == 1) {
    const auto& lw = leg_ds.warnings[0];
    check(!lw.cancelled, "legacy default cancelled=false");
    check(lw.warning_type.empty() && lw.producer.empty() && lw.area_affected.empty(),
          "legacy additive fields default empty");
  }
}

void test_cli_parsers() {
  s100::NavWarnRelevance rel = s100::NavWarnRelevance::OnChart;
  check(s100::parse_navwarn_relevance("on-chart", rel) && rel == s100::NavWarnRelevance::OnChart,
        "parse on-chart");
  check(s100::parse_navwarn_relevance("OFF-CHART", rel) && rel == s100::NavWarnRelevance::OffChart,
        "parse OFF-CHART");
  check(s100::parse_navwarn_relevance("information", rel) && rel == s100::NavWarnRelevance::Information,
        "parse information");
  check(!s100::parse_navwarn_relevance("invalid", rel), "reject invalid relevance");

  s100::NavWarnSortKey key = s100::NavWarnSortKey::IssueTime;
  check(s100::parse_navwarn_sort_key("received", key) && key == s100::NavWarnSortKey::ReceivedTime,
        "parse received");
  check(s100::parse_navwarn_sort_key("issue", key) && key == s100::NavWarnSortKey::IssueTime,
        "parse issue");
  check(s100::parse_navwarn_sort_key("type", key) && key == s100::NavWarnSortKey::WarningType,
        "parse type");
  check(s100::parse_navwarn_sort_key("producer", key) && key == s100::NavWarnSortKey::Producer,
        "parse producer");
  check(s100::parse_navwarn_sort_key("series", key) && key == s100::NavWarnSortKey::Series,
        "parse series");
  check(s100::parse_navwarn_sort_key("classification", key) &&
            key == s100::NavWarnSortKey::Classification,
        "parse classification");
  check(!s100::parse_navwarn_sort_key("bogus", key), "reject bogus sort key");

  std::string id;
  check(s100::parse_navwarn_tag_arg("NW-101=off-chart", id, rel) && id == "NW-101" &&
            rel == s100::NavWarnRelevance::OffChart,
        "parse valid tag arg");
  check(!s100::parse_navwarn_tag_arg("NW-101", id, rel), "reject tag without '='");
  check(!s100::parse_navwarn_tag_arg("=on-chart", id, rel), "reject empty id");
  check(!s100::parse_navwarn_tag_arg("NW-101=unknown", id, rel), "reject unknown tag value");
}

void test_manager_filtering_sorting_cancellation_and_highlight() {
  s100::NavWarningDataset ds;

  s100::NavWarning w1;
  w1.id = "NW-A";
  w1.title = "Active Cable Works";
  w1.warning_type = "Coastal";
  w1.producer = "UKHO";
  w1.series = "NAVAREA I";
  w1.publication_time_iso = "2026-06-15T10:00:00Z";
  w1.received_time_iso = "2026-06-15T10:05:00Z";
  w1.cancellation_date_iso = "2026-06-20T00:00:00Z";
  w1.date_start_iso = "2026-06-15T00:00:00Z";
  w1.date_end_iso = "2026-06-19T00:00:00Z";
  s100::Geometry g1;
  g1.kind = s100::GeometryKind::Point;
  g1.point = {103.85, 1.25};
  w1.geometries.push_back(g1);
  s100::Geometry aa1;
  aa1.kind = s100::GeometryKind::Polygon;
  s100::Ring r1;
  r1.points = {{103.8, 1.2}, {103.9, 1.2}, {103.9, 1.3}, {103.8, 1.3}, {103.8, 1.2}};
  aa1.polygon.push_back(std::move(r1));
  w1.area_affected.push_back(aa1);

  s100::NavWarning w2;
  w2.id = "NW-B";
  w2.title = "Off-Chart Dredging";
  w2.warning_type = "Local";
  w2.producer = "MPA";
  w2.series = "SG-LOCAL";
  w2.publication_time_iso = "2026-06-12T08:00:00Z";
  w2.received_time_iso = "2026-06-12T08:10:00Z";
  s100::Geometry g2;
  g2.kind = s100::GeometryKind::Point;
  g2.point = {103.90, 1.28};
  w2.geometries.push_back(g2);

  s100::NavWarning w3;
  w3.id = "NW-C";
  w3.title = "Expired Firing Notice";
  w3.warning_type = "NAVAREA";
  w3.producer = "NOAA";
  w3.series = "NAVAREA IV";
  w3.publication_time_iso = "2026-06-10T00:00:00Z";
  w3.received_time_iso = "2026-06-10T01:00:00Z";
  w3.cancellation_date_iso = "2026-06-14T12:00:00Z";
  w3.geometries.push_back(g2);

  s100::NavWarning w4;
  w4.id = "NW-D";
  w4.title = "Info Bulletin";
  w4.warning_type = "Coastal";
  w4.producer = "UKHO";
  w4.series = "NAVAREA I";
  w4.publication_time_iso = "2026-06-15T10:00:00Z"; // ties with w1 on issue/type/producer/series
  w4.received_time_iso = "2026-06-15T10:05:00Z";
  w4.geometries.push_back(g1);

  ds.warnings = {w1, w2, w3, w4};

  s100::NavWarnManager mgr;
  mgr.register_dataset("s124-1", ds);

  // Default relevance is OnChart.
  check(mgr.relevance_of("NW-A") == s100::NavWarnRelevance::OnChart, "default relevance OnChart");
  check(mgr.relevance_of("NW-B") == s100::NavWarnRelevance::OnChart, "default relevance OnChart B");

  // Reclassify NW-B -> OffChart, NW-D -> Information.
  mgr.set_relevance("NW-B", s100::NavWarnRelevance::OffChart);
  mgr.set_relevance("NW-D", s100::NavWarnRelevance::Information);

  const std::string ref_time = "2026-06-15T12:00:00Z";

  // Filtering: only NW-A should survive (NW-B OffChart, NW-C auto-cancelled, NW-D Information).
  const auto filtered = mgr.build_filtered_s124_dataset(ds, ref_time);
  check(filtered.warnings.size() == 1 && filtered.warnings[0].id == "NW-A",
        "only OnChart non-cancelled warning survives chart filter");
  s100::DrawingInstructions fdi;
  check(s100::portray_nav_warnings(filtered, fdi), "portray filtered dataset");
  bool saw_active_text = false, saw_suppressed_text = false;
  for (const auto& t : fdi) { if (t.text.empty()) continue;
    if (t.text.find("Active Cable Works") != std::string::npos) saw_active_text = true;
    if (t.text.find("Off-Chart Dredging") != std::string::npos || t.text.find("Expired Firing Notice") != std::string::npos) saw_suppressed_text = true;
  }
  check(saw_active_text && !saw_suppressed_text, "associated text DIs kept for active OnChart and suppressed for OffChart/Cancelled");

  // Date-range exclusion: before date_start_iso, NW-A is also suppressed.
  const auto before_range = mgr.build_filtered_s124_dataset(ds, "2026-06-14T23:00:00Z");
  check(before_range.warnings.empty(), "warning outside fixedDateRange suppressed");

  // Auto-cancellation boundary: at exact cancellation_date_iso, NW-A is cancelled.
  check(s100::is_effectively_cancelled(w1, "2026-06-20T00:00:00Z"),
        "ref_time == cancellation_date is effectively cancelled");
  check(!s100::is_effectively_cancelled(w1, "2026-06-19T23:59:59Z"),
        "ref_time < cancellation_date is active");

  // Full list retains all 4 warnings including OffChart, Information, and Cancelled.
  const auto by_issue = mgr.list_warnings(s100::NavWarnSortKey::IssueTime, false, ref_time);
  check(by_issue.size() == 4, "list_warnings retains all 4 warnings");
  check(by_issue[0].warning.id == "NW-A" && by_issue[1].warning.id == "NW-D",
        "IssueTime newest first + deterministic id tie-break (NW-A before NW-D)");
  check(by_issue[2].warning.id == "NW-B" && by_issue[3].warning.id == "NW-C", "older warnings follow");

  // 24h new/unacknowledged indication.
  check(by_issue[0].is_new_unacked, "NW-A (< 24h) is marked NEW");
  check(!by_issue[2].is_new_unacked, "NW-B (> 24h) is not NEW");
  check(!by_issue[3].is_new_unacked, "cancelled NW-C is not NEW");
  mgr.acknowledge("NW-A");
  const auto after_ack = mgr.list_warnings(s100::NavWarnSortKey::IssueTime, false, ref_time);
  check(!after_ack[0].is_new_unacked, "NW-A clears NEW after acknowledge");

  // All 6 sort keys work deterministically.
  const auto by_type = mgr.list_warnings(s100::NavWarnSortKey::WarningType, true, ref_time);
  check(by_type[0].warning.id == "NW-A" && by_type[1].warning.id == "NW-D" && by_type[2].warning.id == "NW-B" &&
            by_type[3].warning.id == "NW-C",
        "sort by WarningType (Coastal, Coastal, Local, NAVAREA)");

  const auto by_prod = mgr.list_warnings(s100::NavWarnSortKey::Producer, true, ref_time);
  check(by_prod[0].warning.id == "NW-B" && by_prod[1].warning.id == "NW-C", "sort by Producer (MPA, NOAA, UKHO)");

  const auto by_series = mgr.list_warnings(s100::NavWarnSortKey::Series, true, ref_time);
  check(by_series[0].warning.id == "NW-A" && by_series[3].warning.id == "NW-B",
        "sort by Series (NAVAREA I, NAVAREA IV, SG-LOCAL)");

  const auto by_cls = mgr.list_warnings(s100::NavWarnSortKey::Classification, true, ref_time);
  check(by_cls[0].warning.id == "NW-A" && by_cls[1].warning.id == "NW-C" && by_cls[2].warning.id == "NW-B" &&
            by_cls[3].warning.id == "NW-D",
        "sort by Classification (OnChart, OffChart, Information)");

  // Highlight geometries: NW-A returns area_affected Polygon; NW-B falls back to Point geometry.
  const auto ha = mgr.highlight_geometries("NW-A");
  check(ha.size() == 1 && ha[0].kind == s100::GeometryKind::Polygon,
        "highlight_geometries prefers NAVWARNAreaAffected");
  const auto hb = mgr.highlight_geometries("NW-B");
  check(hb.size() == 1 && hb[0].kind == s100::GeometryKind::Point,
        "highlight_geometries falls back to warning geometries");
  check(mgr.highlight_geometries("NO-SUCH-ID").empty(), "unknown id returns empty highlight");

  // Summary text formatting carries required badges.
  const std::string text = s100::format_navwarn_list_text(by_issue, s100::NavWarnSortKey::IssueTime, ref_time);
  check(text.find("[ON CHART]") != std::string::npos, "text has [ON CHART]");
  check(text.find("[OFF CHART]") != std::string::npos, "text has [OFF CHART]");
  check(text.find("[INFO]") != std::string::npos, "text has [INFO]");
  check(text.find("[CANCELLED]") != std::string::npos, "text has [CANCELLED]");
  check(text.find("[NEW]") != std::string::npos, "text has [NEW]");
}

} // namespace

int main() {
  test_gml_metadata_and_legacy_compat();
  test_cli_parsers();
  test_manager_filtering_sorting_cancellation_and_highlight();

  if (g_failures > 0) {
    std::fprintf(stderr, "s100_navwarn_mgmt: %d failure(s)\n", g_failures);
    return 1;
  }
  std::printf("s100_navwarn_mgmt: ALL PASSED\n");
  return 0;
}
