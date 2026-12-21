#include "s100/overscale_nodata.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

#define CHECK(cond)                                                                          \
  do {                                                                                       \
    if (!(cond)) {                                                                           \
      std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #cond);                    \
      std::exit(1);                                                                          \
    }                                                                                        \
  } while (0)

s100::Ring rect_ring(double w, double s, double e, double n) {
  s100::Ring r;
  r.points = {{w, s}, {e, s}, {e, n}, {w, n}, {w, s}};
  return r;
}

s100::SelectedCoverage make_cov(const std::string& key,
                                double w, double s, double e, double n,
                                std::optional<std::uint64_t> opt,
                                std::optional<std::uint64_t> min_s,
                                std::optional<std::uint64_t> max_s,
                                bool is_fallback = false,
                                std::vector<s100::Ring> extra_holes = {}) {
  s100::SelectedCoverage sc;
  sc.is_fallback = is_fallback;
  sc.record.key = key;
  sc.record.product = s100::ProductId::S101;
  sc.record.optimum_display_scale = opt;
  sc.record.minimum_display_scale = min_s;
  sc.record.maximum_display_scale = max_s;
  sc.record.bounds = s100::Bounds{w, s, e, n, true};
  sc.record.polygon.push_back(rect_ring(w, s, e, n));
  for (auto& h : extra_holes) sc.record.polygon.push_back(std::move(h));
  if (opt.has_value() && *opt > 0) sc.matched_band = s100::get_scale_band(*opt);
  return sc;
}

}  // namespace

void test_overscale_nodata() {
  // MUST 1: format_overscale_label & X1.x sampling
  CHECK(s100::format_overscale_label(20000, 20000).empty());
  CHECK(s100::format_overscale_label(20000, 45000).empty());
  CHECK(s100::format_overscale_label(20000, 0).empty());
  CHECK(s100::format_overscale_label(20000, 15000) == "X1.3");
  CHECK(s100::format_overscale_label(20000, 10000) == "X2");
  CHECK(s100::format_overscale_label(20001, 20000) == "X1.1");  // clamp >= X1.1
  CHECK(s100::format_overscale_label(10400, 10000) == "X1.1");  // 1.04 rounds to 1.0 -> X1.1
  CHECK(s100::format_overscale_label(19900, 10000) == "X2");    // 1.99 rounds to 2.0 -> X2

  const s100::Bounds vp{0.0, 0.0, 10.0, 10.0, true};

  // Equal & underscale -> is_overscale == false
  {
    s100::DatasetSelectionResult sel;
    sel.viewport_fully_covered = true;
    sel.coverages.push_back(make_cov("S-101:CELL_A", 0, 0, 10, 10, 20000, 90000, 10000));
    const auto r_eq = s100::evaluate_overscale_nodata(sel, vp, 20000);
    CHECK(!r_eq.has_no_data);
    CHECK(!r_eq.overscale.is_overscale);
    CHECK(r_eq.overscale.label.empty());
    CHECK(r_eq.overscale.dataset_key == "S-101:CELL_A");

    const auto r_under = s100::evaluate_overscale_nodata(sel, vp, 45000);
    CHECK(!r_under.overscale.is_overscale);
    CHECK(r_under.overscale.label.empty());

    const auto r_13 = s100::evaluate_overscale_nodata(sel, vp, 15000);
    CHECK(r_13.overscale.is_overscale);
    CHECK(r_13.overscale.label == "X1.3");
    CHECK(!r_13.overscale.used_ownship);

    const auto r_2 = s100::evaluate_overscale_nodata(sel, vp, 10000);
    CHECK(r_2.overscale.is_overscale);
    CHECK(r_2.overscale.label == "X2");

    const auto r_tiny = s100::evaluate_overscale_nodata(sel, vp, 19999);
    CHECK(r_tiny.overscale.is_overscale);
    CHECK(r_tiny.overscale.label == "X1.1");
  }

  // Interior hole fall-through & ownship inside vs outside viewport
  {
    s100::DatasetSelectionResult sel;
    sel.viewport_fully_covered = true;
    // Top coverage has a central hole [4..6, 4..6] covering viewport center (5, 5).
    sel.coverages.push_back(make_cov("S-101:TOP_HOLE", 0, 0, 10, 10, 12000, 45000, 6000, false,
                                     {rect_ring(4, 4, 6, 6)}));
    // Underlying coverage covers the hole with opt=45000.
    sel.coverages.push_back(make_cov("S-101:UNDER", 0, 0, 10, 10, 45000, 180000, 22000, true));

    // At viewport center (5,5) inside TOP_HOLE's hole -> falls through to UNDER (45000/15000 = X3)
    const auto r_hole = s100::evaluate_overscale_nodata(sel, vp, 15000);
    CHECK(r_hole.overscale.dataset_key == "S-101:UNDER");
    CHECK(r_hole.overscale.is_overscale);
    CHECK(r_hole.overscale.label == "X3");
    CHECK(!r_hole.overscale.used_ownship);

    // Ownship inside viewport at (2,2) -> hits TOP_HOLE (opt=12000 <= 15000 -> not overscaled)
    const auto r_own_in = s100::evaluate_overscale_nodata(sel, vp, 15000, s100::Point{2.0, 2.0});
    CHECK(r_own_in.overscale.used_ownship);
    CHECK(r_own_in.overscale.dataset_key == "S-101:TOP_HOLE");
    CHECK(!r_own_in.overscale.is_overscale);

    // Ownship outside viewport at (20,20) -> falls back to viewport center (5,5) -> UNDER (X3)
    const auto r_own_out = s100::evaluate_overscale_nodata(sel, vp, 15000, s100::Point{20.0, 20.0});
    CHECK(!r_own_out.overscale.used_ownship);
    CHECK(r_own_out.overscale.dataset_key == "S-101:UNDER");
    CHECK(r_own_out.overscale.is_overscale);
    CHECK(r_own_out.overscale.label == "X3");
  }

  // MUST 2: OVERSC01 & has_no_data
  {
    s100::DatasetSelectionResult sel;
    sel.viewport_fully_covered = false;
    // Non-fallback with max > msvs -> must NOT qualify
    sel.coverages.push_back(make_cov("S-101:PRIMARY", 0, 0, 5, 5, 22000, 90000, 12000, false));
    // Fallback with missing max -> must NOT qualify (no fallback to opt)
    sel.coverages.push_back(make_cov("S-101:FB_NOMAX", 0, 0, 10, 10, 90000, 350000, std::nullopt, true));
    // Fallback with zero max -> must NOT qualify
    sel.coverages.push_back(make_cov("S-101:FB_ZERO", 0, 0, 10, 10, 90000, 350000, 0ULL, true));
    // Fallback with max == msvs (10000) -> must NOT qualify (strict <)
    sel.coverages.push_back(make_cov("S-101:FB_EQ", 0, 0, 10, 10, 90000, 350000, 10000ULL, true));
    // Fallback with max (22000) > msvs (10000) -> MUST qualify
    sel.coverages.push_back(make_cov("S-101:FB_QUAL", 0, 0, 10, 10, 90000, 350000, 22000ULL, true));

    const auto res = s100::evaluate_overscale_nodata(sel, vp, 10000);
    CHECK(res.has_no_data);
    CHECK(res.overscale_patterns.size() == 1);
    CHECK(res.overscale_patterns[0].dataset_key == "S-101:FB_QUAL");
    CHECK(res.overscale_patterns[0].coverage_index == 4);
    CHECK(res.overscale_patterns[0].max_scale_denom == 22000ULL);
    CHECK(!res.overscale_patterns[0].rings.empty());
  }

  // MUST 3: Scale boundary |opt_band_a - opt_band_b| > 3
  {
    // Band check:
    // Band 6: 350,000; Band 9: 45,000 (diff == 3 -> NO trigger)
    // Band 10: 22,000 (|10 - 6| == 4 -> TRIGGER)
    const int b6 = s100::get_scale_band(350000);
    const int b9 = s100::get_scale_band(45000);
    const int b10 = s100::get_scale_band(22000);
    CHECK(b9 - b6 == 3);
    CHECK(b10 - b6 == 4);

    // diff == 3 overlapping -> 0 boundaries
    {
      s100::DatasetSelectionResult sel;
      sel.viewport_fully_covered = true;
      sel.coverages.push_back(make_cov("S-101:B6", 0, 0, 10, 10, 350000, 1500000, 180000, true));
      sel.coverages.push_back(make_cov("S-101:B9", 2, 2, 8, 8, 45000, 180000, 22000, false));
      const auto res = s100::evaluate_overscale_nodata(sel, vp, 22000);
      CHECK(res.scale_boundaries.empty());
    }

    // diff == 4 overlapping -> emits both participating coverages tagged with dataset_key
    {
      s100::DatasetSelectionResult sel;
      sel.viewport_fully_covered = true;
      sel.coverages.push_back(make_cov("S-101:B6", 0, 0, 10, 10, 350000, 1500000, 180000, true));
      sel.coverages.push_back(make_cov("S-101:B10", 2, 2, 8, 8, 22000, 90000, 12000, false));
      const auto res = s100::evaluate_overscale_nodata(sel, vp, 22000);
      CHECK(res.scale_boundaries.size() == 2);
      CHECK(res.scale_boundaries[0].dataset_key == "S-101:B6");
      CHECK(res.scale_boundaries[0].opt_band == b6);
      CHECK(res.scale_boundaries[1].dataset_key == "S-101:B10");
      CHECK(res.scale_boundaries[1].opt_band == b10);
    }

    // diff == 4 touching edge -> triggers
    {
      s100::DatasetSelectionResult sel;
      sel.viewport_fully_covered = true;
      sel.coverages.push_back(make_cov("S-101:LEFT", 0, 0, 5, 10, 350000, 1500000, 180000, true));
      sel.coverages.push_back(make_cov("S-101:RIGHT", 5, 0, 10, 10, 22000, 90000, 12000, false));
      const auto res = s100::evaluate_overscale_nodata(sel, vp, 22000);
      CHECK(res.scale_boundaries.size() == 2);
    }

    // diff == 4 disjoint non-touching -> 0 boundaries
    {
      s100::DatasetSelectionResult sel;
      sel.viewport_fully_covered = false;
      sel.coverages.push_back(make_cov("S-101:LEFT", 0, 0, 4, 10, 350000, 1500000, 180000, true));
      sel.coverages.push_back(make_cov("S-101:RIGHT", 6, 0, 10, 10, 22000, 90000, 12000, false));
      const auto res = s100::evaluate_overscale_nodata(sel, vp, 22000);
      CHECK(res.scale_boundaries.empty());
    }
  }

  std::printf("PASS s100_overscale_nodata\n");
}
