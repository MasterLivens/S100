#include "s100/enhanced_safety_contour.hpp"
#include "s100/water_level.hpp"
#include "s100/dataset.hpp"
#include "s100/water_level_adjustment.hpp"
#include <cstring>

#include <hdf5.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

#define CHECK(cond)                                                                          \
  do {                                                                                       \
    if (!(cond)) {                                                                           \
      std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #cond);                    \
      std::exit(1);                                                                          \
    }                                                                                        \
  } while (0)

s100::CoverageDataset make_s102(std::size_t nrows, std::size_t ncols, double w, double s,
                                double dx, double dy, const std::vector<float>& depths,
                                std::optional<int> vdatum = 12) {
  s100::CoverageDataset ds;
  ds.product = s100::ProductId::S102;
  ds.dataset_name = "SYNTH_S102";
  ds.vertical_datum = vdatum;
  s100::CoverageGrid g;
  g.horizontal_crs = 4326;
  g.vertical_datum = vdatum;
  g.nrows = nrows;
  g.ncols = ncols;
  g.origin_x = w;
  g.origin_y = s;
  g.spacing_x = dx;
  g.spacing_y = dy;
  g.west = w;
  g.south = s;
  g.east = w + static_cast<double>(ncols - 1) * dx;
  g.north = s + static_cast<double>(nrows - 1) * dy;
  g.bounds_valid = true;
  g.depth = depths;
  ds.grids.push_back(std::move(g));
  return ds;
}

s100::WaterLevelDataset make_s104(
    std::size_t nrows, std::size_t ncols, double w, double s, double dx, double dy,
    const std::vector<std::pair<std::string, float>>& frame_specs,
    std::optional<int> vdatum = 12) {
  s100::WaterLevelDataset wl;
  wl.product = s100::ProductId::S104;
  wl.dataset_name = "SYNTH_S104";
  wl.vertical_datum = vdatum;
  for (const auto& [iso, val] : frame_specs) {
    s100::WaterLevelFrame fr;
    fr.time_iso = iso;
    fr.grid.horizontal_crs = 4326;
    fr.grid.vertical_datum = vdatum;
    fr.grid.nrows = nrows;
    fr.grid.ncols = ncols;
    fr.grid.origin_x = w;
    fr.grid.origin_y = s;
    fr.grid.spacing_x = dx;
    fr.grid.spacing_y = dy;
    fr.grid.west = w;
    fr.grid.south = s;
    fr.grid.east = w + static_cast<double>(ncols - 1) * dx;
    fr.grid.north = s + static_cast<double>(nrows - 1) * dy;
    fr.grid.bounds_valid = true;
    fr.grid.depth.assign(nrows * ncols, val);
    wl.frames.push_back(std::move(fr));
  }
  return wl;
}

void write_h5_str_attr(hid_t loc, const char* name, const char* val) {
  hid_t strtype = H5Tcopy(H5T_C_S1);
  H5Tset_size(strtype, std::strlen(val) + 1);
  hid_t space = H5Screate(H5S_SCALAR);
  hid_t attr = H5Acreate2(loc, name, strtype, space, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(attr >= 0);
  CHECK(H5Awrite(attr, strtype, val) >= 0);
  H5Aclose(attr);
  H5Sclose(space);
  H5Tclose(strtype);
}

void write_h5_double_attr(hid_t loc, const char* name, double val) {
  hid_t space = H5Screate(H5S_SCALAR);
  hid_t attr = H5Acreate2(loc, name, H5T_NATIVE_DOUBLE, space, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(attr >= 0);
  CHECK(H5Awrite(attr, H5T_NATIVE_DOUBLE, &val) >= 0);
  H5Aclose(attr);
  H5Sclose(space);
}

void write_h5_int_attr(hid_t loc, const char* name, int val) {
  hid_t space = H5Screate(H5S_SCALAR);
  hid_t attr = H5Acreate2(loc, name, H5T_NATIVE_INT, space, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(attr >= 0);
  CHECK(H5Awrite(attr, H5T_NATIVE_INT, &val) >= 0);
  H5Aclose(attr);
  H5Sclose(space);
}

void write_synthetic_s104_h5(const fs::path& out_path, std::optional<int> vertical_datum) {
  fs::create_directories(out_path.parent_path());
  hid_t f = H5Fcreate(out_path.string().c_str(), H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(f >= 0);
  write_h5_str_attr(f, "productSpecification", "INT.IHO.S-104.2.0");
  write_h5_int_attr(f, "horizontalCRS", 4326);
  if (vertical_datum.has_value()) write_h5_int_attr(f, "verticalDatum", *vertical_datum);
  write_h5_double_attr(f, "westBoundLongitude", 1.0);
  write_h5_double_attr(f, "eastBoundLongitude", 1.2);
  write_h5_double_attr(f, "southBoundLatitude", 1.0);
  write_h5_double_attr(f, "northBoundLatitude", 1.2);

  hid_t g_root = H5Gcreate2(f, "/WaterLevel", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  hid_t g_inst = H5Gcreate2(g_root, "WaterLevel.01", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  write_h5_double_attr(g_inst, "gridOriginLongitude", 1.0);
  write_h5_double_attr(g_inst, "gridOriginLatitude", 1.0);
  write_h5_double_attr(g_inst, "gridSpacingLongitudinal", 0.1);
  write_h5_double_attr(g_inst, "gridSpacingLatitudinal", 0.1);
  write_h5_int_attr(g_inst, "numPointsLongitudinal", 3);
  write_h5_int_attr(g_inst, "numPointsLatitudinal", 3);

  hid_t g_t = H5Gcreate2(g_inst, "Group_001", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  write_h5_str_attr(g_t, "timePoint", "2026-12-21T06:00:00Z");

  struct WlRec {
    float waterLevelHeight;
    std::uint8_t waterLevelTrend;
  };
  hid_t ctype = H5Tcreate(H5T_COMPOUND, sizeof(WlRec));
  H5Tinsert(ctype, "waterLevelHeight", HOFFSET(WlRec, waterLevelHeight), H5T_NATIVE_FLOAT);
  H5Tinsert(ctype, "waterLevelTrend", HOFFSET(WlRec, waterLevelTrend), H5T_NATIVE_UINT8);
  hsize_t dims[2] = {3, 3};
  hid_t dspace = H5Screate_simple(2, dims, nullptr);
  hid_t dset = H5Dcreate2(g_t, "values", ctype, dspace, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  std::vector<WlRec> buf(9, WlRec{1.5f, 1});
  CHECK(H5Dwrite(dset, ctype, H5S_ALL, H5S_ALL, H5P_DEFAULT, buf.data()) >= 0);

  H5Dclose(dset);
  H5Sclose(dspace);
  H5Tclose(ctype);
  H5Gclose(g_t);
  H5Gclose(g_inst);
  H5Gclose(g_root);
  H5Fclose(f);
}

}  // namespace

void test_water_level_adjustment() {
  // 1. ISO-8601 UTC parsing & S-98 Appendix D-2 HUD formatting
  {
    s100::WlaUtcTime t;
    std::string err;
    CHECK(s100::parse_wla_iso_utc("2026-12-21T08:30:00Z", t, &err));
    CHECK(s100::format_wla_s98_utc(t) == "08:30 21 Dec 2026");

    s100::WlaUtcTime t2;
    CHECK(s100::parse_wla_iso_utc("2026-01-05T14:05Z", t2, &err));
    CHECK(s100::format_wla_s98_utc(t2) == "14:05 05 Jan 2026");

    // Reject malformed / non-UTC timestamps
    CHECK(!s100::parse_wla_iso_utc("2026-12-21", t, &err));
    CHECK(!s100::parse_wla_iso_utc("2026-13-01T00:00:00Z", t, &err));
    CHECK(!s100::parse_wla_iso_utc("2026-12-21T08:30:00+08:00", t, &err));
    CHECK(!s100::parse_wla_iso_utc("not-a-time", t, &err));

    s100::WlaUtcTime tf, tt;
    CHECK(s100::parse_wla_iso_utc("2026-12-21T06:00:00Z", tf, &err));
    CHECK(s100::parse_wla_iso_utc("2026-12-21T12:00:00Z", tt, &err));
    CHECK(s100::format_wla_hud_text(s100::WlaMode::Option1SingleTime, s100::WlaStatus::Active, &t) ==
          "WLA 08:30 21 Dec 2026");
    CHECK(s100::format_wla_hud_text(s100::WlaMode::Option2Period, s100::WlaStatus::Active, &tf, &tt) ==
          "WLA from 06:00 21 Dec 2026 to 12:00 21 Dec 2026");
    CHECK(s100::format_wla_hud_text(s100::WlaMode::Option2Period,
                                    s100::WlaStatus::IncompatibleVerticalDatum, &tf, &tt) ==
          "Incompatible vertical datums");
    CHECK(s100::format_wla_hud_text(s100::WlaMode::Option2Period,
                                    s100::WlaStatus::TimeOutOfRange, &tf, &tt) ==
          "WLA unavailable: time out of range");
  }

  // 2. Synthetic S-102 (6x6, lon 0..0.5, lat 0..0.5) & partial S-104 (3x3, lon 0..0.2, lat 0..0.2)
  // S-102 depth ramp along columns: col 0..5 -> 6, 8, 10, 12, 14, 16 m
  std::vector<float> s102_depths(36, 0.0f);
  for (std::size_t r = 0; r < 6; ++r) {
    for (std::size_t c = 0; c < 6; ++c) {
      s102_depths[r * 6 + c] = 6.0f + 2.0f * static_cast<float>(c);
    }
  }
  const auto s102 = make_s102(6, 6, 0.0, 0.0, 0.1, 0.1, s102_depths, 12);
  // 4 frames: 00:00 (+3.0m), 06:00 (+1.0m), 12:00 (-2.0m), 18:00 (+4.0m)
  const auto s104 = make_s104(
      3, 3, 0.0, 0.0, 0.1, 0.1,
      {{"2026-12-21T00:00:00Z", 3.0f},
       {"2026-12-21T06:00:00Z", 1.0f},
       {"2026-12-21T12:00:00Z", -2.0f},
       {"2026-12-21T18:00:00Z", 4.0f}},
      12);
  const std::vector<s100::WlaS104Input> inputs = {s100::WlaS104Input{&s104, 0, 0}};

  // 3. Default OFF -> inactive, empty HUD
  {
    s100::WaterLevelAdjustmentOptions opts;
    CHECK(opts.mode == s100::WlaMode::Off);
    const auto res = s100::compute_water_level_adjustment(s102, inputs, opts);
    CHECK(!res.active);
    CHECK(res.status == s100::WlaStatus::Off);
    CHECK(res.hud_text.empty());
  }

  // 4. Option 1 exact frame (00:00 -> +3.0m) & midpoint bracketing (03:00 -> min(+3.0, +1.0) = +1.0m)
  {
    s100::WaterLevelAdjustmentOptions o_exact;
    o_exact.mode = s100::WlaMode::Option1SingleTime;
    o_exact.time_iso = "2026-12-21T00:00:00Z";
    const auto r_exact = s100::compute_water_level_adjustment(s102, inputs, o_exact);
    CHECK(r_exact.active);
    CHECK(r_exact.status == s100::WlaStatus::Active);
    CHECK(r_exact.hud_text == "WLA 00:00 21 Dec 2026");
    CHECK(r_exact.adjusted_cell_count == 9);  // 3x3 S-102 ∩ S-104
    CHECK(std::fabs(r_exact.adjusted_s102.grids[0].depth[0] - 9.0f) < 1e-4f);   // inside: 6 + 3 = 9
    CHECK(std::fabs(r_exact.adjusted_s102.grids[0].depth[5] - 16.0f) < 1e-4f);  // outside: untouched
    CHECK(!r_exact.wla_boundary_edges.empty());

    s100::WaterLevelAdjustmentOptions o_mid;
    o_mid.mode = s100::WlaMode::Option1SingleTime;
    o_mid.time_iso = "2026-12-21T03:00:00Z";
    const auto r_mid = s100::compute_water_level_adjustment(s102, inputs, o_mid);
    CHECK(r_mid.active);
    CHECK(r_mid.hud_text == "WLA 03:00 21 Dec 2026");
    CHECK(std::fabs(r_mid.adjusted_s102.grids[0].depth[0] - 7.0f) < 1e-4f);
  }

  // 5. Option 2 period (03:00..15:00 -> frames 00:00, 06:00, 12:00, 18:00 -> min = -2.0m)
  {
    s100::WaterLevelAdjustmentOptions o_per;
    o_per.mode = s100::WlaMode::Option2Period;
    o_per.from_iso = "2026-12-21T03:00:00Z";
    o_per.to_iso = "2026-12-21T15:00:00Z";
    const auto r_per = s100::compute_water_level_adjustment(s102, inputs, o_per);
    CHECK(r_per.active);
    CHECK(r_per.hud_text == "WLA from 03:00 21 Dec 2026 to 15:00 21 Dec 2026");
    CHECK(std::fabs(r_per.adjusted_s102.grids[0].depth[0] - 4.0f) < 1e-4f);     // 6 + (-2) = 4
    CHECK(std::fabs(r_per.adjusted_s102.grids[0].depth[2] - 8.0f) < 1e-4f);     // 10 + (-2) = 8
    CHECK(std::fabs(r_per.adjusted_s102.grids[0].depth[3] - 12.0f) < 1e-4f);    // outside untouched

    // ESC contour on adjusted S-102 must shift compared to unadjusted S-102 at 9.5m safety contour
    s100::EnhancedSafetyContourOptions eopts;
    eopts.enabled = true;
    eopts.safety_contour_m = 9.5;
    eopts.s102_vertical_datum = 12;
    const auto esc_raw = s100::compute_enhanced_safety_contour(s102, eopts);
    const auto esc_adj = s100::compute_enhanced_safety_contour(r_per.adjusted_s102, eopts);
    CHECK(esc_raw.active && esc_adj.active);
    auto mean_lon = [](const std::vector<s100::EscEdge>& edges) {
      double sum = 0.0;
      for (const auto& e : edges) sum += 0.5 * (e.a.lon + e.b.lon);
      return edges.empty() ? 0.0 : sum / static_cast<double>(edges.size());
    };
    CHECK(!esc_raw.contour_edges.empty() && !esc_adj.contour_edges.empty());
    CHECK(mean_lon(esc_adj.contour_edges) > mean_lon(esc_raw.contour_edges) + 1e-4);
  }

  // 6. Out-of-range time -> TimeOutOfRange + exact HUD warning
  {
    s100::WaterLevelAdjustmentOptions o_oor;
    o_oor.mode = s100::WlaMode::Option1SingleTime;
    o_oor.time_iso = "2026-12-22T00:00:00Z";
    const auto r_oor = s100::compute_water_level_adjustment(s102, inputs, o_oor);
    CHECK(!r_oor.active);
    CHECK(r_oor.status == s100::WlaStatus::TimeOutOfRange);
    CHECK(r_oor.hud_text == "WLA unavailable: time out of range");
  }

  // 7. Incompatible vertical datums -> warning HUD
  {
    const auto s104_bad_vd = make_s104(
        3, 3, 0.0, 0.0, 0.1, 0.1, {{"2026-12-21T06:00:00Z", 1.0f}}, 3);
    s100::WaterLevelAdjustmentOptions opts;
    opts.mode = s100::WlaMode::Option1SingleTime;
    opts.time_iso = "2026-12-21T06:00:00Z";
    opts.s102_vertical_datum = 12;
    const auto r_vd = s100::compute_water_level_adjustment(
        s102, {s100::WlaS104Input{&s104_bad_vd, 0, 0}}, opts);
    CHECK(!r_vd.active);
    CHECK(r_vd.status == s100::WlaStatus::IncompatibleVerticalDatum);
    CHECK(r_vd.hud_text == "Incompatible vertical datums");
  }

  // 8. S-98 §12.2 display-scale gate -> S-104 outside MSVS is excluded
  {
    s100::WaterLevelAdjustmentOptions opts;
    opts.mode = s100::WlaMode::Option1SingleTime;
    opts.time_iso = "2026-12-21T06:00:00Z";
    opts.msvs_denom = 100000;  // coarser than minDisplayScale 50000
    const auto r_sc = s100::compute_water_level_adjustment(
        s102, {s100::WlaS104Input{&s104, 50000, 10000}}, opts);
    CHECK(!r_sc.active);
    CHECK(r_sc.status == s100::WlaStatus::ScaleIneligible);
  }

  // 9. Multiple overlapping S-104 datasets -> has_s104_overlap == true, shallowest min wins
  {
    const auto s104_b = make_s104(
        3, 3, 0.0, 0.0, 0.1, 0.1, {{"2026-12-21T06:00:00Z", -3.5f}}, 12);
    s100::WaterLevelAdjustmentOptions opts;
    opts.mode = s100::WlaMode::Option1SingleTime;
    opts.time_iso = "2026-12-21T06:00:00Z";
    const auto r_ov = s100::compute_water_level_adjustment(
        s102, {s100::WlaS104Input{&s104, 0, 0}, s100::WlaS104Input{&s104_b, 0, 0}}, opts);
    CHECK(r_ov.active);
    CHECK(r_ov.has_s104_overlap);
    CHECK(std::fabs(r_ov.adjusted_s102.grids[0].depth[0] - 2.5f) < 1e-4f);
  }

  // 10. HDF5 load_s104 reads optional verticalDatum (both present & absent)
  {
    const fs::path tmp = fs::temp_directory_path() / "s100_test_wla_vdatum";
    fs::remove_all(tmp);
    const fs::path p_with = tmp / "with_vd.h5";
    const fs::path p_without = tmp / "without_vd.h5";
    write_synthetic_s104_h5(p_with, 12);
    write_synthetic_s104_h5(p_without, std::nullopt);

    s100::Dataset ds1, ds2;
    s100::LoadError lerr;
    CHECK(s100::open_dataset(p_with, ds1, &lerr) && ds1.water_level.has_value());
    CHECK(ds1.water_level->vertical_datum.has_value() && *ds1.water_level->vertical_datum == 12);
    CHECK(!ds1.water_level->frames.empty() &&
          ds1.water_level->frames[0].grid.vertical_datum.has_value() &&
          *ds1.water_level->frames[0].grid.vertical_datum == 12);

    CHECK(s100::open_dataset(p_without, ds2, &lerr) && ds2.water_level.has_value());
    CHECK(!ds2.water_level->vertical_datum.has_value());
    fs::remove_all(tmp);
  }

  std::printf("s100_water_level_adjustment PASS\n");
}
