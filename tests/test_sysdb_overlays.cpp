#include "s100/sysdb_overlays.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

void fail(const char* file, int line, const char* expr) {
  std::fprintf(stderr, "FAIL %s:%d %s\n", file, line, expr);
  std::exit(1);
}

#define CHECK(cond)                                    \
  do {                                                 \
    if (!(cond)) fail(__FILE__, __LINE__, #cond);      \
  } while (0)

s100::SysdbCoverageRecord make_cov(const std::string& key, s100::ProductId prod,
                                   double w, double s, double e, double n,
                                   std::optional<std::uint64_t> min_s = std::nullopt,
                                   std::optional<std::uint64_t> max_s = std::nullopt) {
  s100::SysdbCoverageRecord r;
  r.key = key;
  r.product = prod;
  r.edition = 1;
  r.applied_update = 0;
  r.source = s100::SysdbCoverageSource::CatalogueBoundingBox;
  r.primary = true;
  r.bounds = s100::Bounds{w, s, e, n, true};
  r.minimum_display_scale = min_s;
  r.maximum_display_scale = max_s;
  return r;
}

}  // namespace

void test_sysdb_overlays() {
  const s100::Bounds vp{0.0, 0.0, 1.0, 1.0, true};

  // MUST 1: Product filter (excludes S-101 & Unknown), OverlayVisibility, viewport intersection,
  //         and S-98 §12.2 scale interval (min/max bounds, absent defaults visible, msvs==0 skips).
  {
    std::vector<s100::SysdbCoverageRecord> recs = {
        make_cov("S-101:CELL1", s100::ProductId::S101, 0.0, 0.0, 1.0, 1.0),
        make_cov("UNK:CELL0", s100::ProductId::Unknown, 0.0, 0.0, 1.0, 1.0),
        make_cov("S-102:BATHY_A", s100::ProductId::S102, 0.1, 0.1, 0.9, 0.9, 100000ULL, 10000ULL),
        make_cov("S-104:WL_OUTSIDE", s100::ProductId::S104, 5.0, 5.0, 6.0, 6.0),
        make_cov("S-104:WL_A", s100::ProductId::S104, 0.2, 0.2, 0.8, 0.8),  // no scale bounds
        make_cov("S-111:CUR_A", s100::ProductId::S111, 0.0, 0.0, 0.5, 0.5, 50000ULL, std::nullopt),
        make_cov("S-124:NW_A", s100::ProductId::S124, 0.5, 0.5, 1.5, 1.5, std::nullopt, 20000ULL),
    };

    // At MSVS 25000: all 4 intersecting non-ENC datasets match; S-101, Unknown, WL_OUTSIDE excluded.
    auto res = s100::select_sysdb_overlays(recs, vp, 25000);
    CHECK(res.overlays.size() == 4);
    CHECK(res.overlays[0].dataset_key == "S-102:BATHY_A");
    CHECK(res.overlays[1].dataset_key == "S-104:WL_A");
    CHECK(res.overlays[2].dataset_key == "S-111:CUR_A");
    CHECK(res.overlays[3].dataset_key == "S-124:NW_A");

    // Boundary exact inclusion: MSVS == min_denom (50000) keeps S-111, MSVS == max_denom (10000) keeps S-102.
    res = s100::select_sysdb_overlays(recs, vp, 50000);
    CHECK(res.overlays.size() == 4);
    res = s100::select_sysdb_overlays(recs, vp, 50001);  // S-111 (min=50000) excluded
    CHECK(res.overlays.size() == 3);
    CHECK(res.overlays[0].dataset_key == "S-102:BATHY_A");
    CHECK(res.overlays[1].dataset_key == "S-104:WL_A");
    CHECK(res.overlays[2].dataset_key == "S-124:NW_A");

    res = s100::select_sysdb_overlays(recs, vp, 15000);  // S-124 (max=20000) excluded; S-102 (max=10000) kept
    CHECK(res.overlays.size() == 3);
    CHECK(res.overlays[0].dataset_key == "S-102:BATHY_A");
    CHECK(res.overlays[1].dataset_key == "S-104:WL_A");
    CHECK(res.overlays[2].dataset_key == "S-111:CUR_A");

    res = s100::select_sysdb_overlays(recs, vp, 9999);  // S-102 (max=10000) & S-124 (max=20000) excluded
    CHECK(res.overlays.size() == 2);
    CHECK(res.overlays[0].dataset_key == "S-104:WL_A");
    CHECK(res.overlays[1].dataset_key == "S-111:CUR_A");

    // MSVS == 0 skips scale filtering -> all 4 intersecting non-ENC datasets selected.
    res = s100::select_sysdb_overlays(recs, vp, 0);
    CHECK(res.overlays.size() == 4);

    // Per-product visibility toggles.
    s100::OverlayVisibility vis;
    vis.s102 = false;
    vis.s111 = false;
    res = s100::select_sysdb_overlays(recs, vp, 25000, vis);
    CHECK(res.overlays.size() == 2);
    CHECK(res.overlays[0].dataset_key == "S-104:WL_A");
    CHECK(res.overlays[1].dataset_key == "S-124:NW_A");

    // All disabled -> empty.
    vis.s104 = false;
    vis.s124 = false;
    res = s100::select_sysdb_overlays(recs, vp, 25000, vis);
    CHECK(res.overlays.empty());

    // Invalid viewport -> empty.
    s100::Bounds invalid_vp;
    CHECK(s100::select_sysdb_overlays(recs, invalid_vp, 25000).overlays.empty());
  }

  // MUST 2: Deduplication by dataset_key + all distinct datasets survive + deterministic ordering
  //         (S102 < S104 < S111 < S124, dataset_key ascending).
  {
    std::vector<s100::SysdbCoverageRecord> recs = {
        make_cov("S-124:Z_WARN", s100::ProductId::S124, 0.0, 0.0, 1.0, 1.0),
        make_cov("S-124:A_WARN", s100::ProductId::S124, 0.0, 0.0, 1.0, 1.0),
        make_cov("S-111:B_CUR", s100::ProductId::S111, 0.0, 0.0, 1.0, 1.0),
        make_cov("S-102:B_BATHY", s100::ProductId::S102, 0.0, 0.0, 0.5, 0.5),
        make_cov("S-102:B_BATHY", s100::ProductId::S102, 0.5, 0.5, 1.0, 1.0),  // duplicate key
        make_cov("S-102:A_BATHY", s100::ProductId::S102, 0.0, 0.0, 1.0, 1.0),
        make_cov("S-104:A_WL", s100::ProductId::S104, 0.0, 0.0, 1.0, 1.0),
        make_cov("S-104:A_WL", s100::ProductId::S104, 0.2, 0.2, 0.8, 0.8),    // duplicate key
        make_cov("S-111:A_CUR", s100::ProductId::S111, 0.0, 0.0, 1.0, 1.0),
    };

    const auto res = s100::select_sysdb_overlays(recs, vp, 22000);
    CHECK(res.overlays.size() == 7);
    CHECK(res.overlays[0].dataset_key == "S-102:A_BATHY");
    CHECK(res.overlays[1].dataset_key == "S-102:B_BATHY");
    CHECK(res.overlays[2].dataset_key == "S-104:A_WL");
    CHECK(res.overlays[3].dataset_key == "S-111:A_CUR");
    CHECK(res.overlays[4].dataset_key == "S-111:B_CUR");
    CHECK(res.overlays[5].dataset_key == "S-124:A_WARN");
    CHECK(res.overlays[6].dataset_key == "S-124:Z_WARN");
  }

  // CLI toggle list parser: case-insensitive, ordered application, rejects s101 / unknown / empty.
  {
    s100::OverlayVisibility vis;
    std::string err;
    CHECK(s100::parse_overlay_toggle_list("ALL", false, vis, &err));
    CHECK(!vis.s102 && !vis.s104 && !vis.s111 && !vis.s124);

    CHECK(s100::parse_overlay_toggle_list("s102, S124", true, vis, &err));
    CHECK(vis.s102 && !vis.s104 && !vis.s111 && vis.s124);

    CHECK(s100::parse_overlay_toggle_list("s104,s111", true, vis, &err));
    CHECK(vis.s102 && vis.s104 && vis.s111 && vis.s124);

    CHECK(!s100::parse_overlay_toggle_list("s101", false, vis, &err));
    CHECK(!err.empty());
    CHECK(!s100::parse_overlay_toggle_list("s102,s101", false, vis, &err));
    // Failed parse must not partially mutate vis:
    CHECK(vis.s102 && vis.s104 && vis.s111 && vis.s124);

    CHECK(!s100::parse_overlay_toggle_list("s411", false, vis, &err));
    CHECK(!s100::parse_overlay_toggle_list("", false, vis, &err));
    CHECK(!s100::parse_overlay_toggle_list("s102,", false, vis, &err));
  }

  std::printf("PASS s100_sysdb_overlays\n");
}
