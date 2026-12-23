// Pure C++17 native CTest for IHO-S100-IMO-LEGEND (S-98 §12.10 & §12.11).
// Bare CHECK failure face, Ubuntu + Windows MUST NOT SKIP.

#include "s100/imo_legend.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check_impl(bool cond, const char* expr, int line) {
  if (!cond) {
    std::fprintf(stderr, "CHECK failed at line %d: %s\n", line, expr);
    ++g_failures;
  }
}

#define CHECK(x) check_impl((x), #x, __LINE__)

s100::Geometry make_box_poly(double w, double s, double e, double n) {
  s100::Geometry g;
  g.kind = s100::GeometryKind::Polygon;
  s100::Ring r;
  r.points = {{w, s}, {e, s}, {e, n}, {w, n}, {w, s}};
  g.polygon.push_back(std::move(r));
  return g;
}

void test_scale_bar_and_north_arrow() {
  const s100::Bounds vp{17.0, 60.6, 17.5, 60.9, true};
  const double ppm = 96.0 / 25.4;

  // 1:79,999 -> SCALEB10 (1 NM = 1852 m)
  const auto l10 = s100::compute_imo_elements_layout(79999, vp, 1280.0, 800.0, ppm, 0.0, "Standard");
  CHECK(l10.scale_bar_kind == s100::ScaleBarKind::ScaleB10);
  CHECK(l10.scale_bar_symbol == "SCALEB10");
  CHECK(std::abs(l10.scale_bar_distance_nm - 1.0) < 1e-9);
  CHECK(std::abs(l10.scale_bar_distance_m - 1852.0) < 1e-9);
  CHECK(std::abs(l10.left_margin_px - 3.0 * ppm) < 1e-6);
  CHECK(l10.north_arrow_symbol == "NORTHAR1");
  CHECK(l10.north_arrow_x_px > l10.scale_bar_x_px + l10.scale_bar_half_width_px);
  CHECK(std::abs(l10.north_arrow_rotation_deg) < 1e-9);

  // 1:80,000 -> SCALEB11 (10 NM = 18520 m)
  const auto l11 = s100::compute_imo_elements_layout(80000, vp, 1280.0, 800.0, ppm, 35.0, "Display Base");
  CHECK(l11.scale_bar_kind == s100::ScaleBarKind::ScaleB11);
  CHECK(l11.scale_bar_symbol == "SCALEB11");
  CHECK(std::abs(l11.scale_bar_distance_nm - 10.0) < 1e-9);
  CHECK(std::abs(l11.scale_bar_distance_m - 18520.0) < 1e-9);
  CHECK(std::abs(l11.north_arrow_rotation_deg - (-35.0)) < 1e-9);
  CHECK(l11.display_mode_label == "Display Base");

  // Full-height scale bar on small viewport: NORTHAR1 must STILL sit strictly clear of scale bar
  const s100::Bounds tiny_vp{17.0, 60.6, 17.02, 60.61, true};
  const auto full = s100::compute_imo_elements_layout(5000, tiny_vp, 800.0, 400.0, ppm, 12.0);
  CHECK(full.scale_bar_kind == s100::ScaleBarKind::ScaleB10);
  CHECK(full.scale_bar_unclamped_height_px > 400.0);
  CHECK(full.scale_bar_height_px <= 400.0);
  CHECK(full.north_arrow_x_px > full.scale_bar_x_px + full.scale_bar_half_width_px);
}

void test_graticule_adaptive() {
  // Small harbour extent (~0.1 deg): step should be in arcminutes
  const auto g_small = s100::compute_graticule_grid({10.0, 54.0, 10.12, 54.10, true}, 6);
  CHECK(g_small.step_deg < 0.25);
  CHECK(!g_small.meridians.empty());
  CHECK(!g_small.parallels.empty());
  CHECK(g_small.parallels.front().label.find("54\xC2\xB0") != std::string::npos);
  CHECK(g_small.parallels.front().label.back() == 'N');
  CHECK(g_small.meridians.front().label.back() == 'E');

  // Coastal extent (~6 deg): step should be ~1 deg
  const auto g_mid = s100::compute_graticule_grid({-5.0, -35.0, 1.0, -29.0, true}, 6);
  CHECK(g_mid.step_deg >= 0.5 && g_mid.step_deg <= 2.0);
  CHECK(g_mid.meridians.size() >= 3 && g_mid.meridians.size() <= 14);
  CHECK(g_mid.parallels.front().label.back() == 'S');
  CHECK(g_mid.meridians.front().label.back() == 'W');

  // Ocean extent (~50 deg): step should be >= 5 deg
  const auto g_large = s100::compute_graticule_grid({0.0, 0.0, 50.0, 40.0, true}, 6);
  CHECK(g_large.step_deg >= 5.0);
  CHECK(g_large.meridians.size() <= 12);
}

void test_parse_legend_pos() {
  double lat = 0.0, lon = 0.0;
  std::string err;
  CHECK(s100::parse_legend_pos("60.75,17.20", lat, lon, &err));
  CHECK(std::abs(lat - 60.75) < 1e-9 && std::abs(lon - 17.20) < 1e-9);
  CHECK(s100::parse_legend_pos(" -32.55 , 61.90 ", lat, lon, &err));
  CHECK(std::abs(lat - (-32.55)) < 1e-9 && std::abs(lon - 61.90) < 1e-9);

  CHECK(!s100::parse_legend_pos("60.75", lat, lon, &err));
  CHECK(!s100::parse_legend_pos("60.75,17.20,1.0", lat, lon, &err));
  CHECK(!s100::parse_legend_pos("abc,17.20", lat, lon, &err));
  CHECK(!s100::parse_legend_pos("91.0,17.20", lat, lon, &err));
  CHECK(!s100::parse_legend_pos("-90.1,17.20", lat, lon, &err));
  CHECK(!s100::parse_legend_pos("60.0,181.0", lat, lon, &err));
  CHECK(!s100::parse_legend_pos("60.0,-180.5", lat, lon, &err));
  CHECK(!s100::parse_legend_pos("60.0,17.2deg", lat, lon, &err));
}

void test_ecdis_legend_full() {
  s100::Dataset enc;
  enc.product = s100::ProductId::S101;
  enc.dataset_name = "101AA00TEST01.000";
  enc.edition_number = 4;
  enc.update_number = 2;

  // Feature-level verticalDatum on a DepthArea — MUST BE IGNORED per S-98 §12.11 Table 9
  {
    s100::Feature da;
    da.id = 1;
    da.feature_type = "DepthArea";
    da.geometry = make_box_poly(17.0, 60.6, 17.5, 60.9);
    da.attributes.push_back({"verticalDatum", "99", 1, 0, 1});
    enc.features.push_back(std::move(da));
  }

  // SoundingDatum meta-feature: LAT (23)
  {
    s100::Feature sd;
    sd.id = 2;
    sd.feature_type = "SoundingDatum";
    sd.geometry = make_box_poly(17.0, 60.6, 17.5, 60.9);
    sd.attributes.push_back({"verticalDatum", "23", 1, 0, 1});
    enc.features.push_back(std::move(sd));
  }

  // QualityOfBathymetricData #1: ZOC A1, valid 2026-01-01..2026-06-30, depth 0..20 m
  {
    s100::Feature q1;
    q1.id = 3;
    q1.feature_type = "QualityOfBathymetricData";
    q1.geometry = make_box_poly(17.0, 60.6, 17.5, 60.9);
    q1.attributes.push_back({"categoryOfZoneOfConfidence", "1", 1, 0, 1});  // A1
    q1.attributes.push_back({"depthRangeMinimumValue", "0", 1, 0, 1});
    q1.attributes.push_back({"depthRangeMaximumValue", "20", 1, 0, 1});
    q1.attributes.push_back({"fixedDateRange", "", 1, 0, 1});  // 1-based index 4
    q1.attributes.push_back({"dateStart", "20260101", 1, 4, 1});
    q1.attributes.push_back({"dateEnd", "20260630", 1, 4, 1});
    enc.features.push_back(std::move(q1));
  }

  // QualityOfBathymetricData #2: ZOC C, valid 2026-01-01..2026-12-31, depth 10..40 m
  {
    s100::Feature q2;
    q2.id = 4;
    q2.feature_type = "QualityOfBathymetricData";
    q2.geometry = make_box_poly(17.0, 60.6, 17.5, 60.9);
    q2.attributes.push_back({"categoryOfZoneOfConfidence", "4", 1, 0, 1});  // C
    q2.attributes.push_back({"depthRangeMinimumValue", "10", 1, 0, 1});
    q2.attributes.push_back({"depthRangeMaximumValue", "40", 1, 0, 1});
    q2.attributes.push_back({"fixedDateRange", "", 1, 0, 1});  // index 4
    q2.attributes.push_back({"dateStart", "20260101", 1, 4, 1});
    q2.attributes.push_back({"dateEnd", "20261231", 1, 4, 1});
    enc.features.push_back(std::move(q2));
  }

  // QualityOfBathymetricData #3: ZOC D, valid ONLY 2025-01-01..2025-12-31 (expired in 2026)
  {
    s100::Feature q3;
    q3.id = 5;
    q3.feature_type = "QualityOfBathymetricData";
    q3.geometry = make_box_poly(17.0, 60.6, 17.5, 60.9);
    q3.attributes.push_back({"categoryOfZoneOfConfidence", "5", 1, 0, 1});  // D
    q3.attributes.push_back({"depthRangeMinimumValue", "0", 1, 0, 1});
    q3.attributes.push_back({"depthRangeMaximumValue", "50", 1, 0, 1});
    q3.attributes.push_back({"fixedDateRange", "", 1, 0, 1});  // index 4
    q3.attributes.push_back({"dateStart", "20250101", 1, 4, 1});
    q3.attributes.push_back({"dateEnd", "20251231", 1, 4, 1});
    enc.features.push_back(std::move(q3));
  }

  // QualityOfNonBathymetricData: HPU = 5.0 m
  {
    s100::Feature qnb;
    qnb.id = 6;
    qnb.feature_type = "QualityOfNonBathymetricData";
    qnb.geometry = make_box_poly(17.0, 60.6, 17.5, 60.9);
    qnb.attributes.push_back({"horizontalPositionUncertainty", "", 1, 0, 1});  // index 1
    qnb.attributes.push_back({"uncertaintyFixed", "5.0", 1, 1, 1});
    enc.features.push_back(std::move(qnb));
  }

  // MagneticVariation: -4.25 deg, 1990, +8'/yr -> "4°15W 1990 (8'E)"
  {
    s100::Feature mv;
    mv.id = 7;
    mv.feature_type = "MagneticVariation";
    mv.geometry = make_box_poly(17.0, 60.6, 17.5, 60.9);
    mv.attributes.push_back({"valueOfMagneticVariation", "-4.25", 1, 0, 1});
    mv.attributes.push_back({"referenceYearForMagneticVariation", "1990", 1, 0, 1});
    mv.attributes.push_back({"valueOfAnnualChangeInMagneticVariation", "8", 1, 0, 1});
    enc.features.push_back(std::move(mv));
  }

  s100::LegendInput in;
  in.query_pos = {17.2, 60.75};
  in.display_scale_denom = 20000;
  in.overscale = true;
  in.overscale_factor = 2.0;
  in.safety_depth_m = 12.0;
  in.selected_safety_contour_m = 12.0;
  in.displayed_safety_contour_m = 15.0;  // differs from selected -> must quote both
  in.viewing_date = s100::ViewingDateSpec::single({2026, 3, 15});
  in.wla_mode = s100::WlaMode::Option1SingleTime;
  in.wla_time_summary = "2026-03-15T12:00:00Z";
  in.active_s102_vertical_datum = 23;  // matches LAT (23)
  in.active_s104_vertical_datum = 23;  // matches LAT (23)

  s100::LegendEncDatasetInfo ei;
  ei.dataset = &enc;
  ei.dataset_name = enc.dataset_name;
  ei.edition_number = 4;
  ei.issue_date = "2026-01-10";
  ei.update_number = 2;
  ei.update_date = "2026-02-20";
  in.enc_datasets.push_back(ei);

  in.non_enc_products.push_back({s100::ProductId::S102, "102BATHY01.h5", 1, 0, 23, ""});
  in.non_enc_products.push_back({s100::ProductId::S104, "104WL01.h5", 1, 0, 23, "2026-03-15T12:00:00Z"});

  const s100::EcdisLegend leg = s100::build_ecdis_legend(in);
  CHECK(leg.depth_units == "metres");
  CHECK(leg.height_units == "metres");
  CHECK(leg.horizontal_datum == "WGS84");
  CHECK(leg.display_scale_text.find("1:20000") != std::string::npos);
  CHECK(leg.display_scale_text.find("OVERSCALE") != std::string::npos);
  // At 12 m safety contour on 2026-03-15, q1 (A1, 0..20m) and q2 (C, 10..40m) both intersect;
  // q3 (D) is expired in 2025 -> worst valid is ZOC C!
  CHECK(leg.catzoc == "ZOC C");
  CHECK(leg.non_bathy_quality == "HPU 5.0 m");
  // Vertical datums: DepthArea VD=99 ignored; ENC SoundingDatum=23, S-102=23, S-104=23 -> collapsed!
  CHECK(leg.enc_sounding_datum.has_value() && *leg.enc_sounding_datum == 23);
  CHECK(leg.vertical_datums_collapsed);
  CHECK(leg.vertical_datum_text == "LAT (23)");
  CHECK(leg.safety_contour_differs);
  CHECK(leg.safety_contour_text.find("12.0 m") != std::string::npos);
  CHECK(leg.safety_contour_text.find("15.0 m") != std::string::npos);
  CHECK(leg.magnetic_variation_text == "4\xC2\xB0" "15W 1990 (8'E)");

  // Compact vs expanded non-ENC formatting
  const std::string compact = s100::format_ecdis_legend_text(leg, false);
  const std::string expanded = s100::format_ecdis_legend_text(leg, true);
  CHECK(compact.find("Depth Units: metres") != std::string::npos);
  CHECK(compact.find("Height Units: metres") != std::string::npos);
  CHECK(compact.find("Horizontal Datum: WGS84") != std::string::npos);
  CHECK(compact.find("101AA00TEST01.000") != std::string::npos);
  CHECK(compact.find("2026-01-10") != std::string::npos);
  CHECK(compact.find("2026-02-20") != std::string::npos);
  CHECK(compact.find("102BATHY01.h5") == std::string::npos);
  CHECK(expanded.find("Non-ENC Products:") != std::string::npos);
  CHECK(expanded.find("102BATHY01.h5") != std::string::npos);
  CHECK(expanded.find("104WL01.h5") != std::string::npos);

  // At 5 m safety contour, ONLY q1 (0..20 m, ZOC A1) intersects (q2 starts at 10 m) -> ZOC A1!
  in.selected_safety_contour_m = 5.0;
  in.displayed_safety_contour_m = 5.0;
  const s100::EcdisLegend leg_shallow = s100::build_ecdis_legend(in);
  CHECK(leg_shallow.catzoc == "ZOC A1");
  CHECK(!leg_shallow.safety_contour_differs);
  CHECK(leg_shallow.safety_contour_text == "5.0 m");

  // Different S-102/S-104 vertical datum (MLLW 12 vs LAT 23) -> NOT collapsed, listed separately!
  in.active_s102_vertical_datum = 12;
  in.active_s104_vertical_datum = 12;
  const s100::EcdisLegend leg_diff_vd = s100::build_ecdis_legend(in);
  CHECK(!leg_diff_vd.vertical_datums_collapsed);
  CHECK(leg_diff_vd.vertical_datum_text.find("ENC Sounding: LAT (23)") != std::string::npos);
  CHECK(leg_diff_vd.vertical_datum_text.find("S-102: MLLW (12)") != std::string::npos);
  CHECK(leg_diff_vd.vertical_datum_text.find("S-104: MLLW (12)") != std::string::npos);
}

}  // namespace

int main() {
  test_scale_bar_and_north_arrow();
  test_graticule_adaptive();
  test_parse_legend_pos();
  test_ecdis_legend_full();
  if (g_failures > 0) {
    std::fprintf(stderr, "s100_imo_legend: %d failure(s)\n", g_failures);
    return 1;
  }
  std::printf("s100_imo_legend: ALL CHECKS PASSED\n");
  return 0;
}
