#include "s100/dataset_masks.hpp"
#include "s100/dataset_selection.hpp"
#include "s100/security/trust_store.hpp"
#include "s100/sysdb.hpp"

#include <openssl/evp.h>
#include <openssl/pem.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

void fail(const char* file, int line, const char* expr) {
  std::fprintf(stderr, "FAIL %s:%d %s\n", file, line, expr);
  std::exit(1);
}
#define CHECK(x) do { if (!(x)) fail(__FILE__, __LINE__, #x); } while (0)

bool near(double a, double b, double eps = 1e-6) { return std::fabs(a - b) <= eps; }

fs::path src_root() { return fs::path(S100_SOURCE_DIR); }
fs::path sig_root() { return src_root() / "testdata/s101/signatures"; }

std::string read_file(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  CHECK(in.good());
  return std::string(std::istreambuf_iterator<char>(in), {});
}

void write_file(const fs::path& p, const std::string& bytes) {
  fs::create_directories(p.parent_path());
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  CHECK(out.good());
  out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  CHECK(out.good());
}

std::string b64_encode(const unsigned char* data, std::size_t len) {
  std::string out(((len + 2) / 3) * 4, '\0');
  const int n = EVP_EncodeBlock(reinterpret_cast<unsigned char*>(out.data()), data,
                                static_cast<int>(len));
  CHECK(n >= 0);
  out.resize(static_cast<std::size_t>(n));
  return out;
}

std::string sign_bytes(const std::string& data) {
  const std::string pem = read_file(sig_root() / "keys" / "test_ds_TEST-ONLY.pem");
  BIO* bio = BIO_new_mem_buf(pem.data(), static_cast<int>(pem.size()));
  CHECK(bio != nullptr);
  EVP_PKEY* key = PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr);
  BIO_free(bio);
  CHECK(key != nullptr);

  EVP_MD_CTX* ctx = EVP_MD_CTX_new();
  CHECK(ctx != nullptr);
  CHECK(EVP_DigestSignInit(ctx, nullptr, EVP_sha384(), nullptr, key) == 1);
  CHECK(EVP_DigestSignUpdate(ctx, data.data(), data.size()) == 1);
  std::size_t sig_len = 0;
  CHECK(EVP_DigestSignFinal(ctx, nullptr, &sig_len) == 1);
  std::vector<unsigned char> sig(sig_len);
  CHECK(EVP_DigestSignFinal(ctx, sig.data(), &sig_len) == 1);
  sig.resize(sig_len);
  EVP_MD_CTX_free(ctx);
  EVP_PKEY_free(key);
  return b64_encode(sig.data(), sig.size());
}

s100::security::TrustStore test_trust() {
  return s100::security::TrustStore::for_tests(sig_root() / "keys" / "test_sa.crt");
}

s100::security::VerifyOptions test_verify_options() {
  s100::security::VerifyOptions opts;
  opts.verify_time = std::chrono::system_clock::from_time_t(static_cast<std::time_t>(1768435200));
  opts.test_mode = true;
  return opts;
}

std::string certificates_block() {
  const std::string sign = read_file(sig_root() / "positive" / "CATALOG.SIGN");
  const std::string open = "<S100SE:certificates>";
  const std::string close = "</S100SE:certificates>";
  const auto a = sign.find(open);
  const auto b = sign.find(close);
  CHECK(a != std::string::npos && b != std::string::npos && b > a);
  return sign.substr(a, b + close.size() - a);
}

void build_single_s101_set(const fs::path& root, const fs::path& cell_src) {
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root, ec);
  const std::string certs = certificates_block();
  const std::string rel = "cells/101AA00DS0003.000";
  const std::string bytes = read_file(cell_src);
  write_file(root / rel, bytes);
  const std::string sig = sign_bytes(bytes);

  std::ostringstream cat;
  cat << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
      << "<S100XC:S100_ExchangeCatalogue xmlns:S100XC=\"http://www.iho.int/s100/xc/5.2\"\n"
      << "  xmlns:S100SE=\"http://www.iho.int/s100/se/5.2\">\n"
      << "  <S100XC:identifier>\n"
      << "    <S100XC:identifier>test:annex_e_masks</S100XC:identifier>\n"
      << "    <S100XC:dateTime>2026-01-15T00:00:00Z</S100XC:dateTime>\n"
      << "  </S100XC:identifier>\n"
      << "  " << certs << "\n"
      << "  <S100XC:datasetDiscoveryMetadata>\n"
      << "    <S100XC:S100_DatasetDiscoveryMetadata>\n"
      << "      <S100XC:fileName>file:/" << rel << "</S100XC:fileName>\n"
      << "      <S100XC:purpose>newEdition</S100XC:purpose>\n"
      << "      <S100XC:editionNumber>9</S100XC:editionNumber>\n"
      << "      <S100XC:updateNumber>0</S100XC:updateNumber>\n"
      << "      <S100XC:productSpecification>\n"
      << "        <S100XC:productIdentifier>S-101</S100XC:productIdentifier>\n"
      << "        <S100XC:version>2.0.0</S100XC:version>\n"
      << "      </S100XC:productSpecification>\n"
      << "      <S100XC:digitalSignatureReference>ECDSA-384-SHA2</S100XC:digitalSignatureReference>\n"
      << "      <S100XC:digitalSignatureValue>\n"
      << "        <S100SE:S100_SE_SignatureOnData dataStatus=\"unencrypted\" id=\"101AA00DS0003\""
      << " certificateRef=\"urn:mrn:iho:99ZZ:90001\">" << sig
      << "</S100SE:S100_SE_SignatureOnData>\n"
      << "      </S100XC:digitalSignatureValue>\n"
      << "    </S100XC:S100_DatasetDiscoveryMetadata>\n"
      << "  </S100XC:datasetDiscoveryMetadata>\n"
      << "</S100XC:S100_ExchangeCatalogue>\n";
  const std::string cat_bytes = cat.str();
  write_file(root / "CATALOG.XML", cat_bytes);

  std::ostringstream sign;
  sign << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
       << "<S100SE:StandaloneDigitalSignature xmlns:S100SE=\"http://www.iho.int/s100/se/5.2\">\n"
       << "  <S100SE:filename>CATALOG.XML</S100SE:filename>\n"
       << "  " << certs << "\n"
       << "  <S100SE:digitalSignature id=\"catalog\" certificateRef=\"urn:mrn:iho:99ZZ:90001\">"
       << sign_bytes(cat_bytes) << "</S100SE:digitalSignature>\n"
       << "</S100SE:StandaloneDigitalSignature>\n";
  write_file(root / "CATALOG.SIGN", sign.str());
}

s100::Ring rect_ring(double w, double s, double e, double n) {
  s100::Ring r;
  r.points = {{w, s}, {e, s}, {e, n}, {w, n}, {w, s}};
  return r;
}

s100::SysdbCoverageRecord make_cov(const std::string& key,
                                   std::vector<s100::Ring> poly,
                                   std::optional<std::uint64_t> min_s,
                                   std::optional<std::uint64_t> opt_s) {
  s100::SysdbCoverageRecord r;
  r.key = key;
  r.product = s100::ProductId::S101;
  r.edition = 1;
  r.applied_update = 0;
  r.source = s100::SysdbCoverageSource::DatasetFeature;
  r.primary = true;
  r.polygon = std::move(poly);
  if (!r.polygon.empty() && !r.polygon[0].points.empty()) {
    r.bounds.west = r.bounds.east = r.polygon[0].points[0].lon;
    r.bounds.south = r.bounds.north = r.polygon[0].points[0].lat;
    for (const auto& pt : r.polygon[0].points) {
      if (pt.lon < r.bounds.west) r.bounds.west = pt.lon;
      if (pt.lon > r.bounds.east) r.bounds.east = pt.lon;
      if (pt.lat < r.bounds.south) r.bounds.south = pt.lat;
      if (pt.lat > r.bounds.north) r.bounds.north = pt.lat;
    }
    r.bounds.valid = true;
  }
  r.minimum_display_scale = min_s;
  r.optimum_display_scale = opt_s;
  return r;
}

}  // namespace

void test_annex_e_masks() {
  // MUST 1: Disjoint, edge-touching, and vertex-touching coverages produce empty masks
  {
    auto base = make_cov("S-101:BASE", {rect_ring(0.0, 0.0, 10.0, 10.0)}, 180000ULL, 45000ULL);
    auto disjoint = make_cov("S-101:DISJ", {rect_ring(20.0, 20.0, 30.0, 30.0)}, 45000ULL, 22000ULL);
    auto edge = make_cov("S-101:EDGE", {rect_ring(10.0, 0.0, 20.0, 10.0)}, 45000ULL, 22000ULL);
    auto vertex = make_cov("S-101:VTX", {rect_ring(10.0, 10.0, 20.0, 20.0)}, 45000ULL, 22000ULL);

    const auto res = s100::assign_masks({base, disjoint, edge, vertex});
    CHECK(res.coverage_masks.size() == 4);
    CHECK(res.dataset_masks.size() == 4);
    for (const auto& cm : res.coverage_masks) {
      CHECK(cm.mask.empty());
      CHECK(near(s100::mask_union_area(cm.mask), 0.0));
      CHECK(!s100::mask_contains_point(cm.mask, {5.0, 5.0}));
    }
    for (const auto& dm : res.dataset_masks) {
      CHECK(dm.mask.empty());
      CHECK(near(s100::mask_union_area(dm.mask), 0.0));
    }
  }

  // MUST 2: Scale ordering (smallest-to-largest) & one-way obscuration
  {
    auto hi = make_cov("S-101:HI", {rect_ring(2.0, 2.0, 8.0, 8.0)}, 45000ULL, 22000ULL);
    auto lo = make_cov("S-101:LO", {rect_ring(0.0, 0.0, 10.0, 10.0)}, 180000ULL, 45000ULL);
    // Pass hi before lo to verify sorting smallest-to-largest (eff_min descending).
    const auto res = s100::assign_masks({hi, lo});
    CHECK(res.coverage_masks.size() == 2);
    CHECK(res.coverage_masks[0].record.key == "S-101:LO");
    CHECK(res.coverage_masks[1].record.key == "S-101:HI");

    // Only LO receives HI's footprint; HI's mask is empty.
    CHECK(res.coverage_masks[0].mask.polygons.size() == 1);
    CHECK(near(s100::mask_union_area(res.coverage_masks[0].mask), 36.0));
    CHECK(s100::mask_contains_point(res.coverage_masks[0].mask, {5.0, 5.0}));
    CHECK(!s100::mask_contains_point(res.coverage_masks[0].mask, {1.0, 1.0}));
    CHECK(res.coverage_masks[1].mask.empty());

    // dataset_masks preserves first-appearance order (HI, then LO) and find_dataset_mask works.
    CHECK(res.dataset_masks.size() == 2);
    CHECK(res.dataset_masks[0].dataset_key == "S-101:HI");
    CHECK(res.dataset_masks[1].dataset_key == "S-101:LO");
    CHECK(res.find_dataset_mask("S-101:HI")->mask.empty());
    CHECK(near(s100::mask_union_area(res.find_dataset_mask("S-101:LO")->mask), 36.0));
    CHECK(res.find_dataset_mask("S-101:NONE") == nullptr);
  }

  // MUST 3: Equal & missing minimumDisplayScale
  {
    // Equal finite min (different opt) -> do not obscure each other.
    auto eq1 = make_cov("S-101:EQ1", {rect_ring(0.0, 0.0, 10.0, 10.0)}, 180000ULL, 45000ULL);
    auto eq2 = make_cov("S-101:EQ2", {rect_ring(2.0, 2.0, 8.0, 8.0)}, 180000ULL, 22000ULL);
    const auto r_eq = s100::assign_masks({eq1, eq2});
    CHECK(r_eq.coverage_masks[0].mask.empty());
    CHECK(r_eq.coverage_masks[1].mask.empty());

    // Missing/zero min (= 1:infinity) sorts first; obscured by finite min; two missing do not obscure each other.
    auto miss1 = make_cov("S-101:MISS1", {rect_ring(0.0, 0.0, 10.0, 10.0)}, std::nullopt, 45000ULL);
    auto miss2 = make_cov("S-101:MISS2", {rect_ring(1.0, 1.0, 9.0, 9.0)}, 0ULL, 22000ULL);
    auto fin = make_cov("S-101:FIN", {rect_ring(4.0, 4.0, 6.0, 6.0)}, 350000ULL, 90000ULL);
    const auto r_miss = s100::assign_masks({fin, miss2, miss1});
    CHECK(r_miss.coverage_masks.size() == 3);
    CHECK(r_miss.coverage_masks[0].record.key == "S-101:MISS1");
    CHECK(r_miss.coverage_masks[1].record.key == "S-101:MISS2");
    CHECK(r_miss.coverage_masks[2].record.key == "S-101:FIN");
    // Both MISS1 and MISS2 are obscured ONLY by FIN (area 4.0), never by each other.
    CHECK(r_miss.coverage_masks[0].mask.polygons.size() == 1);
    CHECK(near(s100::mask_union_area(r_miss.coverage_masks[0].mask), 4.0));
    CHECK(r_miss.coverage_masks[1].mask.polygons.size() == 1);
    CHECK(near(s100::mask_union_area(r_miss.coverage_masks[1].mask), 4.0));
    CHECK(r_miss.coverage_masks[2].mask.empty());
  }

  // MUST 4: Multi-coverage dataset union & overlap accounting (no double-counting, deduplicated instances)
  {
    auto low_a = make_cov("S-101:DS_LOW", {rect_ring(0.0, 0.0, 6.0, 6.0)}, 180000ULL, 45000ULL);
    auto low_b = make_cov("S-101:DS_LOW", {rect_ring(4.0, 0.0, 10.0, 6.0)}, 180000ULL, 45000ULL);
    // obs1 overlaps BOTH low_a and low_b; obs2 overlaps low_b AND overlaps obs1 on [4,6]x[0,6] (area 12).
    auto obs1 = make_cov("S-101:OBS1", {rect_ring(0.0, 0.0, 6.0, 6.0)}, 45000ULL, 22000ULL);
    auto obs2 = make_cov("S-101:OBS2", {rect_ring(4.0, 0.0, 10.0, 6.0)}, 45000ULL, 22000ULL);

    const auto res = s100::assign_masks({low_a, low_b, obs1, obs2});
    const auto* dm = res.find_dataset_mask("S-101:DS_LOW");
    CHECK(dm != nullptr);
    // obs1 must be deduplicated across low_a & low_b -> exactly 2 polygons (obs1, obs2).
    CHECK(dm->mask.polygons.size() == 2);
    // Exact geometric union area: 36 + 36 - 12 = 60.0 (no double-counting).
    CHECK(near(s100::mask_union_area(dm->mask), 60.0));
    CHECK(s100::mask_contains_point(dm->mask, {2.0, 3.0}));
    CHECK(s100::mask_contains_point(dm->mask, {5.0, 3.0}));
    CHECK(s100::mask_contains_point(dm->mask, {8.0, 3.0}));
  }

  // MUST 5: Interior ring (hole) preservation on both obscuring and obscured coverages
  {
    auto base = make_cov("S-101:BASE", {rect_ring(-2.0, -2.0, 12.0, 12.0)}, 350000ULL, 90000ULL);
    auto in_hole = make_cov("S-101:IN_HOLE", {rect_ring(3.5, 3.5, 6.5, 6.5)}, 350000ULL, 90000ULL);
    // Obscuring coverage [0,10]x[0,10] with hole [3,7]x[3,7] -> solid area = 100 - 16 = 84.
    auto obs_hole = make_cov(
        "S-101:OBS_HOLE",
        {rect_ring(0.0, 0.0, 10.0, 10.0), rect_ring(3.0, 3.0, 7.0, 7.0)},
        45000ULL, 22000ULL);

    const auto r1 = s100::assign_masks({base, in_hole, obs_hole});
    const auto* dm_base = r1.find_dataset_mask("S-101:BASE");
    CHECK(dm_base != nullptr);
    CHECK(dm_base->mask.polygons.size() == 1);
    CHECK(dm_base->mask.polygons[0].rings.size() == 2);
    CHECK(!s100::mask_contains_point(dm_base->mask, {5.0, 5.0}));
    CHECK(s100::mask_contains_point(dm_base->mask, {1.0, 1.0}));
    CHECK(near(s100::mask_union_area(dm_base->mask), 84.0));

    // (b) Smaller-scale coverage strictly inside obs_hole's hole receives an empty mask.
    const auto* dm_in_hole = r1.find_dataset_mask("S-101:IN_HOLE");
    CHECK(dm_in_hole != nullptr);
    CHECK(dm_in_hole->mask.empty());
    CHECK(near(s100::mask_union_area(dm_in_hole->mask), 0.0));

    // (c) Second strictly larger-scale coverage covering the hole fills the union mask.
    auto obs_fill = make_cov("S-101:OBS_FILL", {rect_ring(3.0, 3.0, 7.0, 7.0)}, 22000ULL, 12000ULL);
    const auto r2 = s100::assign_masks({base, in_hole, obs_hole, obs_fill});
    const auto* dm_base2 = r2.find_dataset_mask("S-101:BASE");
    CHECK(dm_base2 != nullptr);
    CHECK(s100::mask_contains_point(dm_base2->mask, {5.0, 5.0}));
    CHECK(near(s100::mask_union_area(dm_base2->mask), 100.0));
    const auto* dm_in_hole2 = r2.find_dataset_mask("S-101:IN_HOLE");
    CHECK(dm_in_hole2 != nullptr);
    CHECK(dm_in_hole2->mask.polygons.size() == 1);
    CHECK(s100::mask_contains_point(dm_in_hole2->mask, {5.0, 5.0}));

    // Hole in obscured dataCoverage: obs_inside strictly inside base_hole's hole -> empty mask.
    auto base_hole = make_cov(
        "S-101:BASE_HOLE",
        {rect_ring(0.0, 0.0, 10.0, 10.0), rect_ring(2.0, 2.0, 8.0, 8.0)},
        180000ULL, 45000ULL);
    auto obs_inside = make_cov("S-101:OBS_IN", {rect_ring(3.0, 3.0, 7.0, 7.0)}, 45000ULL, 22000ULL);
    const auto r3 = s100::assign_masks({base_hole, obs_inside});
    CHECK(r3.find_dataset_mask("S-101:BASE_HOLE")->mask.empty());
  }

  // MUST 6: Projection callback & degenerate / bbox-only / empty inputs
  {
    const auto r_empty = s100::assign_masks(std::vector<s100::SysdbCoverageRecord>{});
    CHECK(r_empty.coverage_masks.empty());
    CHECK(r_empty.dataset_masks.empty());

    // Bbox-only record (empty polygon, valid bounds) + affine projection.
    s100::SysdbCoverageRecord lo_bbox;
    lo_bbox.key = "S-101:LO_BBOX";
    lo_bbox.product = s100::ProductId::S101;
    lo_bbox.source = s100::SysdbCoverageSource::CatalogueBoundingBox;
    lo_bbox.primary = true;
    lo_bbox.bounds = {0.0, 0.0, 10.0, 10.0, true};
    lo_bbox.minimum_display_scale = 180000ULL;
    lo_bbox.optimum_display_scale = 45000ULL;

    auto hi_poly = make_cov("S-101:HI_POLY", {rect_ring(2.0, 2.0, 6.0, 6.0)}, 45000ULL, 22000ULL);
    s100::Ring degen;
    degen.points = {{0.0, 0.0}, {5.0, 0.0}, {10.0, 0.0}, {0.0, 0.0}};
    auto zero_cov = make_cov("S-101:ZERO", {degen}, 22000ULL, 12000ULL);

    const s100::ProjectionFn affine = [](s100::Point p) {
      return s100::Point{p.lon * 100.0 + 1000.0, p.lat * 50.0 - 500.0};
    };
    const auto r_proj = s100::assign_masks({lo_bbox, hi_poly, zero_cov}, affine);
    const auto* dm_lo = r_proj.find_dataset_mask("S-101:LO_BBOX");
    CHECK(dm_lo != nullptr);
    // zero_cov must NOT obscure lo_bbox; only hi_poly does.
    CHECK(dm_lo->mask.polygons.size() == 1);
    // Projected hi_poly is [1200, 1600] x [-400, -200], area = 400 * 200 = 80000.
    CHECK(near(s100::mask_union_area(dm_lo->mask), 80000.0, 1e-3));
    CHECK(s100::mask_contains_point(dm_lo->mask, {1400.0, -300.0}));
    CHECK(!s100::mask_contains_point(dm_lo->mask, {4.0, 4.0}));  // unprojected coords not in projected mask
    CHECK(r_proj.find_dataset_mask("S-101:ZERO")->mask.empty());
  }

  // MUST 7: End-to-end select_datasets_for_viewport -> assign_masks integration with real S-101 101AA00DS0003.000
  {
    const fs::path work = fs::temp_directory_path() / "s100_annex_e_masks_test";
    std::error_code ec;
    fs::remove_all(work, ec);
    fs::create_directories(work, ec);

    const fs::path s101_src = sig_root() / "positive" / "cells" / "101AA00DS0003.000";
    const fs::path set_dir = work / "exchange_set";
    build_single_s101_set(set_dir, s101_src);

    s100::SystemDatabase db;
    db.set_verify_trust(test_trust());
    db.set_verify_options(test_verify_options());
    CHECK(db.open(work / "store"));
    s100::SysdbImportResult imp;
    CHECK(db.import_exchange_set(set_dir, imp));
    CHECK(imp.ok);

    // Compute S-101 envelope from stored primary coverages.
    s100::Bounds s101_env;
    for (const auto& c : db.coverages()) {
      if (c.product == s100::ProductId::S101 && c.primary) {
        if (!s101_env.valid) {
          s101_env = c.bounds;
        } else {
          s101_env.west = std::min(s101_env.west, c.bounds.west);
          s101_env.south = std::min(s101_env.south, c.bounds.south);
          s101_env.east = std::max(s101_env.east, c.bounds.east);
          s101_env.north = std::max(s101_env.north, c.bounds.north);
        }
      }
    }
    CHECK(s101_env.valid);

    // 1. Real 101AA00DS0003.000 alone: 2 coverages both have min=180000 -> must NOT obscure each other.
    const auto sel_only = s100::select_datasets_for_viewport(db, s101_env, 22000ULL);
    CHECK(sel_only.coverages.size() == 2);
    const auto m_only = s100::assign_masks(sel_only);
    CHECK(m_only.coverage_masks.size() == 2);
    CHECK(m_only.coverage_masks[0].mask.empty());
    CHECK(m_only.coverage_masks[1].mask.empty());
    const auto* dm_101_only = m_only.find_dataset_mask("S-101:101AA00DS0003");
    CHECK(dm_101_only != nullptr && dm_101_only->mask.empty());

    // 2. Add an overlapping larger-scale coverage (min=45000, opt=22000) covering a sub-box of s101_env.
    std::vector<s100::SysdbCoverageRecord> combined;
    for (const auto& c : db.coverages()) {
      if (c.product == s100::ProductId::S101 && c.primary) combined.push_back(c);
    }
    const double mid_lon = 0.5 * (s101_env.west + s101_env.east);
    const double mid_lat = 0.5 * (s101_env.south + s101_env.north);
    const double dx = 0.25 * (s101_env.east - s101_env.west);
    const double dy = 0.25 * (s101_env.north - s101_env.south);
    // Band 10 (22000..12000) selects HI_CELL first; fallback to Band 9 selects 101AA00DS0003.
    auto hi_overlay = make_cov(
        "S-101:HI_CELL",
        {rect_ring(mid_lon - dx, mid_lat - dy, mid_lon + dx, mid_lat + dy)},
        45000ULL, 12000ULL);
    combined.push_back(hi_overlay);

    const auto sel_both = s100::select_data_coverages(combined, 12000ULL, s101_env);
    CHECK(sel_both.coverages.size() >= 2);
    const auto m_both = s100::assign_masks(sel_both);

    const auto* dm_hi = m_both.find_dataset_mask("S-101:HI_CELL");
    CHECK(dm_hi != nullptr && dm_hi->mask.empty());

    const auto* dm_101 = m_both.find_dataset_mask("S-101:101AA00DS0003");
    CHECK(dm_101 != nullptr);
    CHECK(dm_101->mask.polygons.size() == 1);
    const double expected_hi_area = (2.0 * dx) * (2.0 * dy);
    CHECK(near(s100::mask_union_area(dm_101->mask), expected_hi_area, 1e-6));
    CHECK(s100::mask_contains_point(dm_101->mask, {mid_lon, mid_lat}));

    fs::remove_all(work, ec);
  }
}
