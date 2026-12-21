// Pure C++17 native unit test for IHO S-98 Ed 2.0.0 §13.1 / Appendix G (S-111 scale-adaptive
// gridded thinning) and §13.2 (S-104 / S-111 gridded time-series selection).
// Contract: docs/gridded-temporal-thinning-contract.md (IHO-S100-GRIDDED-TEMPORAL-THINNING).

#include "s100/current.hpp"
#include "s100/gridded_temporal_thinning.hpp"
#include "s100/s100.hpp"
#include <cstring>
#include "s100/water_level.hpp"

#include <hdf5.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static int g_failures = 0;
#define CHECK(cond)                                                              \
  do {                                                                           \
    if (!(cond)) {                                                               \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
      ++g_failures;                                                              \
    }                                                                            \
  } while (0)

static fs::path src_root() {
#ifdef S100_SOURCE_DIR
  return fs::path(S100_SOURCE_DIR);
#else
  return fs::current_path();
#endif
}

static void write_h5_str(hid_t obj, const char* name, const char* val) {
  hid_t t = H5Tcopy(H5T_C_S1);
  H5Tset_size(t, std::strlen(val));
  hid_t s = H5Screate(H5S_SCALAR);
  hid_t a = H5Acreate2(obj, name, t, s, H5P_DEFAULT, H5P_DEFAULT);
  H5Awrite(a, t, val);
  H5Aclose(a);
  H5Sclose(s);
  H5Tclose(t);
}

static void write_h5_int(hid_t obj, const char* name, int val) {
  hid_t s = H5Screate(H5S_SCALAR);
  hid_t a = H5Acreate2(obj, name, H5T_NATIVE_INT, s, H5P_DEFAULT, H5P_DEFAULT);
  H5Awrite(a, H5T_NATIVE_INT, &val);
  H5Aclose(a);
  H5Sclose(s);
}

static void write_h5_double(hid_t obj, const char* name, double val) {
  hid_t s = H5Screate(H5S_SCALAR);
  hid_t a = H5Acreate2(obj, name, H5T_NATIVE_DOUBLE, s, H5P_DEFAULT, H5P_DEFAULT);
  H5Awrite(a, H5T_NATIVE_DOUBLE, &val);
  H5Aclose(a);
  H5Sclose(s);
}

// Create a minimal valid S-104 HDF5 file with explicit timeRecordInterval attribute.
static void write_temp_s104_with_interval(const fs::path& path, int interval_sec) {
  hid_t f = H5Fcreate(path.string().c_str(), H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT);
  write_h5_str(f, "productSpecification", "INT.IHO.S-104.2.0");
  write_h5_int(f, "horizontalCRS", 4326);
  write_h5_double(f, "westBoundLongitude", 10.0);
  write_h5_double(f, "eastBoundLongitude", 10.2);
  write_h5_double(f, "southBoundLatitude", 50.0);
  write_h5_double(f, "northBoundLatitude", 50.2);

  hid_t wl = H5Gcreate2(f, "/WaterLevel", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  hid_t inst = H5Gcreate2(wl, "WaterLevel.01", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  write_h5_double(inst, "gridOriginLongitude", 10.0);
  write_h5_double(inst, "gridOriginLatitude", 50.0);
  write_h5_double(inst, "gridSpacingLongitudinal", 0.1);
  write_h5_double(inst, "gridSpacingLatitudinal", 0.1);
  write_h5_int(inst, "numPointsLongitudinal", 3);
  write_h5_int(inst, "numPointsLatitudinal", 3);
  write_h5_int(inst, "timeRecordInterval", interval_sec);

  hid_t g1 = H5Gcreate2(inst, "Group_001", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  write_h5_str(g1, "timePoint", "2026-07-01T10:00:00Z");

  struct WlVal {
    float waterLevelHeight;
    int waterLevelTrend;
  };
  hid_t ct = H5Tcreate(H5T_COMPOUND, sizeof(WlVal));
  H5Tinsert(ct, "waterLevelHeight", HOFFSET(WlVal, waterLevelHeight), H5T_NATIVE_FLOAT);
  H5Tinsert(ct, "waterLevelTrend", HOFFSET(WlVal, waterLevelTrend), H5T_NATIVE_INT);
  hsize_t dims[2] = {3, 3};
  hid_t sp = H5Screate_simple(2, dims, nullptr);
  hid_t ds = H5Dcreate2(g1, "values", ct, sp, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  WlVal vals[9];
  for (int i = 0; i < 9; ++i) {
    vals[i].waterLevelHeight = 1.2f;
    vals[i].waterLevelTrend = 1;
  }
  H5Dwrite(ds, ct, H5S_ALL, H5S_ALL, H5P_DEFAULT, vals);

  H5Dclose(ds);
  H5Sclose(sp);
  H5Tclose(ct);
  H5Gclose(g1);
  H5Gclose(inst);
  H5Gclose(wl);
  H5Fclose(f);
}

static s100::CurrentDataset make_synthetic_current_grid(std::size_t nrows,
                                                        std::size_t ncols,
                                                        double spacing_deg,
                                                        std::size_t seed_r,
                                                        std::size_t seed_c) {
  s100::CurrentDataset cur;
  cur.dataset_name = "SYNTH_S111";
  s100::CurrentFrame fr;
  fr.time_iso = "2026-07-01T12:00:00Z";
  fr.speed.horizontal_crs = 4326;
  fr.speed.origin_x = 17.0;
  fr.speed.origin_y = 60.0;
  fr.speed.spacing_x = spacing_deg;
  fr.speed.spacing_y = spacing_deg;
  fr.speed.nrows = nrows;
  fr.speed.ncols = ncols;
  fr.speed.depth.assign(nrows * ncols, 0.8f);  // SCAROW02 (13.0 mm)
  fr.speed.west = fr.speed.origin_x;
  fr.speed.south = fr.speed.origin_y;
  fr.speed.east = fr.speed.origin_x + static_cast<double>(ncols - 1) * spacing_deg;
  fr.speed.north = fr.speed.origin_y + static_cast<double>(nrows - 1) * spacing_deg;
  fr.speed.bounds_valid = true;

  // Place max symbol SCAROW09 (30.4 mm) at (seed_r, seed_c) and a duplicate later in row-major order.
  fr.speed.depth[seed_r * ncols + seed_c] = 15.0f;
  if (seed_r + 2 < nrows && seed_c + 2 < ncols) {
    fr.speed.depth[(seed_r + 2) * ncols + (seed_c + 2)] = 15.0f;
  }

  fr.direction = fr.speed;
  fr.direction.depth.assign(nrows * ncols, 90.0f);

  cur.frames.push_back(std::move(fr));
  return cur;
}

int main() {
  // -------------------------------------------------------------------------
  // MUST #1: S-98 Appendix G numerical stride formula & worked examples
  // -------------------------------------------------------------------------
  CHECK(s100::compute_thinning_stride_s98(36.0, 30.4, 0.5) == 2);
  CHECK(s100::compute_thinning_stride_s98(36.0, 30.4, 0.33) == 3);
  CHECK(s100::compute_thinning_stride_s98(80.0, 30.4, 0.5) == 1);  // 30.4/80 = 0.38 <= 0.5
  CHECK(s100::compute_thinning_stride_s98(60.8, 30.4, 0.5) == 1);  // exact boundary == Rmax -> n=1
  // Safe fallback for invalid/non-positive inputs
  CHECK(s100::compute_thinning_stride_s98(0.0, 30.4, 0.5) == 1);
  CHECK(s100::compute_thinning_stride_s98(-10.0, 30.4, 0.5) == 1);
  CHECK(s100::compute_thinning_stride_s98(36.0, 0.0, 0.5) == 1);
  CHECK(s100::compute_thinning_stride_s98(36.0, 30.4, 0.0) == 1);

  // -------------------------------------------------------------------------
  // MUST #2: Row-major seed (x0, y0) & portray_current_thinned modulo rule
  // -------------------------------------------------------------------------
  const s100::CurrentDataset cur = make_synthetic_current_grid(7, 7, 0.01, 1, 2);
  s100::GridThinningResult thin_zoom_in;
  s100::DrawingInstructions di_zoom_in;
  CHECK(s100::portray_current_thinned(cur, 5000.0, di_zoom_in, 0.5, &thin_zoom_in));
  CHECK(thin_zoom_in.seed_row == 1);
  CHECK(thin_zoom_in.seed_col == 2);
  CHECK(thin_zoom_in.lsmax_mm == s100::scarow_length_mm("SCAROW09"));
  CHECK(thin_zoom_in.stride_n == 1);  // zoomed in: D_mm >> Lsmax -> no thinning
  CHECK(di_zoom_in.size() == 49);

  s100::GridThinningResult thin_mid;
  s100::DrawingInstructions di_mid;
  CHECK(s100::portray_current_thinned(cur, 35000.0, di_mid, 0.5, &thin_mid));
  CHECK(thin_mid.seed_row == 1);
  CHECK(thin_mid.seed_col == 2);
  CHECK(thin_mid.stride_n >= 2);
  CHECK(di_mid.size() < di_zoom_in.size());

  // Verify every emitted arrow is on (col - seed_col) % n == 0 && (row - seed_row) % n == 0,
  // and seed point (1, 2) is guaranteed drawn.
  bool saw_seed = false;
  const double seed_lon = cur.frames[0].speed.origin_x + 2.0 * 0.01;
  const double seed_lat = cur.frames[0].speed.origin_y + 1.0 * 0.01;
  for (const auto& di : di_mid) {
    CHECK(di.kind == s100::DrawingInstruction::Kind::Arrow);
    CHECK(di.geometries.size() == 1);
    const double lon = di.geometries[0].point.lon;
    const double lat = di.geometries[0].point.lat;
    const long col = std::lround((lon - cur.frames[0].speed.origin_x) / 0.01);
    const long row = std::lround((lat - cur.frames[0].speed.origin_y) / 0.01);
    CHECK(std::labs(col - static_cast<long>(thin_mid.seed_col)) % static_cast<long>(thin_mid.stride_n) == 0);
    CHECK(std::labs(row - static_cast<long>(thin_mid.seed_row)) % static_cast<long>(thin_mid.stride_n) == 0);
    if (std::fabs(lon - seed_lon) < 1e-6 && std::fabs(lat - seed_lat) < 1e-6) {
      saw_seed = true;
      CHECK(di.symbol_ref == "SCAROW09");
    }
  }
  CHECK(saw_seed);

  // Tighter Rmax (0.25) produces >= stride_n and <= arrow count than Rmax (0.5)
  s100::GridThinningResult thin_tight;
  s100::DrawingInstructions di_tight;
  CHECK(s100::portray_current_thinned(cur, 35000.0, di_tight, 0.25, &thin_tight));
  CHECK(thin_tight.stride_n > thin_mid.stride_n);
  CHECK(di_tight.size() < di_mid.size());

  // Legacy portray_current untouched (fixed stride = 2)
  s100::DrawingInstructions di_legacy;
  CHECK(s100::portray_current(cur, di_legacy));
  CHECK(di_legacy.size() == 16);  // 4x4 for 7x7 with stride 2

  // -------------------------------------------------------------------------
  // MUST #3: S-98 §13.2 Gridded Temporal Selection
  // -------------------------------------------------------------------------
  // 3a. Single record
  const std::vector<std::string> single_ts = {"2026-07-01T10:00:00Z"};
  {
    const auto before = s100::select_gridded_frame_s98(single_ts, "2026-07-01T09:59:59Z", 300);
    CHECK(!before.visible);
    CHECK(before.status == s100::GriddedTimeSelectionStatus::BeforeFirst);

    const auto exact = s100::select_gridded_frame_s98(single_ts, "2026-07-01T10:00:00Z", 300);
    CHECK(exact.visible);
    CHECK(exact.frame_index == 0);
    CHECK(exact.status == s100::GriddedTimeSelectionStatus::SingleRecordValid);

    const auto within = s100::select_gridded_frame_s98(single_ts, "2026-07-01T10:04:59Z", 300);
    CHECK(within.visible);
    CHECK(within.frame_index == 0);
    CHECK(within.status == s100::GriddedTimeSelectionStatus::SingleRecordValid);

    // Strict '<' at discrimination boundary (t - t0 == 300s -> expired)
    const auto at_edge = s100::select_gridded_frame_s98(single_ts, "2026-07-01T10:05:00Z", 300);
    CHECK(!at_edge.visible);
    CHECK(at_edge.status == s100::GriddedTimeSelectionStatus::AfterLastExpired);
  }

  // 3b. Multi-record
  const std::vector<std::string> multi_ts = {
      "2026-07-01T00:00:00Z",
      "2026-07-01T03:00:00Z",
      "2026-07-01T06:00:00Z",
  };
  {
    const auto before = s100::select_gridded_frame_s98(multi_ts, "2026-06-30T23:59:59Z", 300);
    CHECK(!before.visible);
    CHECK(before.status == s100::GriddedTimeSelectionStatus::BeforeFirst);

    // 1 second before frame 1: much closer to frame 1 than frame 0, MUST still pick frame 0!
    const auto prec = s100::select_gridded_frame_s98(multi_ts, "2026-07-01T02:59:59Z", 300);
    CHECK(prec.visible);
    CHECK(prec.frame_index == 0);
    CHECK(prec.status == s100::GriddedTimeSelectionStatus::InRangePreceding);

    const auto exact1 = s100::select_gridded_frame_s98(multi_ts, "2026-07-01T03:00:00Z", 300);
    CHECK(exact1.visible);
    CHECK(exact1.frame_index == 1);
    CHECK(exact1.status == s100::GriddedTimeSelectionStatus::InRangePreceding);

    const auto exact_last = s100::select_gridded_frame_s98(multi_ts, "2026-07-01T06:00:00Z", 300);
    CHECK(exact_last.visible);
    CHECK(exact_last.frame_index == 2);
    CHECK(exact_last.status == s100::GriddedTimeSelectionStatus::InRangePreceding);

    const auto post_ok = s100::select_gridded_frame_s98(multi_ts, "2026-07-01T06:04:59Z", 300);
    CHECK(post_ok.visible);
    CHECK(post_ok.frame_index == 2);
    CHECK(post_ok.status == s100::GriddedTimeSelectionStatus::PostLastWithinDiscrimination);

    const auto post_exp = s100::select_gridded_frame_s98(multi_ts, "2026-07-01T06:05:00Z", 300);
    CHECK(!post_exp.visible);
    CHECK(post_exp.status == s100::GriddedTimeSelectionStatus::AfterLastExpired);
  }

  // 3c. Duplicate timestamps -> deterministic lowest index
  {
    const std::vector<std::string> dup_ts = {
        "2026-07-01T00:00:00Z",
        "2026-07-01T03:00:00Z",
        "2026-07-01T03:00:00Z",
    };
    const auto sel = s100::select_gridded_frame_s98(dup_ts, "2026-07-01T03:00:00Z", 300);
    CHECK(sel.visible);
    CHECK(sel.frame_index == 1);
  }

  // 3d. Invalid timestamps & empty list
  {
    CHECK(!s100::select_gridded_frame_s98({}, "2026-07-01T00:00:00Z").visible);
    CHECK(s100::select_gridded_frame_s98({}, "2026-07-01T00:00:00Z").status ==
          s100::GriddedTimeSelectionStatus::Empty);

    const auto bad1 = s100::select_gridded_frame_s98(multi_ts, "2026-02-30T12:00:00Z");
    CHECK(!bad1.visible);
    CHECK(bad1.status == s100::GriddedTimeSelectionStatus::InvalidTime);

    const auto bad2 = s100::select_gridded_frame_s98(multi_ts, "2026-07-01T12:00:00");  // missing Z
    CHECK(!bad2.visible);
    CHECK(bad2.status == s100::GriddedTimeSelectionStatus::InvalidTime);

    const auto bad3 = s100::select_gridded_frame_s98(multi_ts, "not-a-timestamp");
    CHECK(!bad3.visible);
    CHECK(bad3.status == s100::GriddedTimeSelectionStatus::InvalidTime);
  }

  // -------------------------------------------------------------------------
  // MUST #4: Real HDF5 timeRecordInterval optional attribute loading
  // -------------------------------------------------------------------------
  {
    s100::Dataset ds104;
    s100::LoadError err;
    CHECK(s100::open_dataset(src_root() / "testdata/s104/synthetic_waterlevel_4326.h5", ds104, &err));
    CHECK(ds104.water_level.has_value());
    // Absent attribute -> std::nullopt -> fallback 300s
    const auto wl_sel = s100::select_water_level_frame_s98(*ds104.water_level, "2024-01-01T05:59:00Z");
    CHECK(wl_sel.visible);
    CHECK(wl_sel.frame_index == 0);  // immediately preceding (00:00Z, NOT 06:00Z!)
    // Legacy set_active_time remains nearest (06:00Z -> frame 1)
    CHECK(ds104.water_level->set_active_time("2024-01-01T05:59:00Z"));
    CHECK(ds104.water_level->active_frame == 1);
  }
  {
    const fs::path tmp_h5 = fs::temp_directory_path() / "s100_test_tri_600.h5";
    write_temp_s104_with_interval(tmp_h5, 600);
    s100::Dataset ds_tri;
    s100::LoadError err;
    CHECK(s100::open_dataset(tmp_h5, ds_tri, &err));
    CHECK(ds_tri.water_level.has_value());
    CHECK(ds_tri.water_level->time_record_interval_sec.has_value());
    CHECK(*ds_tri.water_level->time_record_interval_sec == 600);
    // 599s after t0 -> visible; 600s after t0 -> expired
    CHECK(s100::select_water_level_frame_s98(*ds_tri.water_level, "2026-07-01T10:09:59Z").visible);
    CHECK(!s100::select_water_level_frame_s98(*ds_tri.water_level, "2026-07-01T10:10:00Z").visible);
    std::error_code ec;
    fs::remove(tmp_h5, ec);
  }

  if (g_failures > 0) {
    std::fprintf(stderr, "s100_gridded_temporal_thinning: %d failure(s)\n", g_failures);
    return 1;
  }
  std::printf("s100_gridded_temporal_thinning: PASS\n");
  return 0;
}
