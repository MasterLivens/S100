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

struct Member {
  fs::path source;
  std::string rel;
  std::string product{"S-101"};
  std::string version{"2.0.0"};
  std::string purpose{"newEdition"};
  int edition{9};
  int update{0};
  std::string extra_meta_xml;
};

void build_signed_set(const fs::path& root, const std::vector<Member>& members) {
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root, ec);
  const std::string certs = certificates_block();

  std::ostringstream entries;
  for (const auto& m : members) {
    const std::string bytes = read_file(m.source);
    write_file(root / m.rel, bytes);
    const std::string sig = sign_bytes(bytes);
    entries << "    <S100XC:S100_DatasetDiscoveryMetadata>\n"
            << "      <S100XC:fileName>file:/" << m.rel << "</S100XC:fileName>\n"
            << "      <S100XC:purpose>" << m.purpose << "</S100XC:purpose>\n"
            << "      <S100XC:editionNumber>" << m.edition << "</S100XC:editionNumber>\n"
            << "      <S100XC:updateNumber>" << m.update << "</S100XC:updateNumber>\n"
            << "      <S100XC:productSpecification>\n"
            << "        <S100XC:productIdentifier>" << m.product << "</S100XC:productIdentifier>\n"
            << "        <S100XC:version>" << m.version << "</S100XC:version>\n"
            << "      </S100XC:productSpecification>\n"
            << m.extra_meta_xml
            << "      <S100XC:digitalSignatureReference>ECDSA-384-SHA2</S100XC:digitalSignatureReference>\n"
            << "      <S100XC:digitalSignatureValue>\n"
            << "        <S100SE:S100_SE_SignatureOnData dataStatus=\"unencrypted\" id=\""
            << fs::path(m.rel).stem().string() << "\" certificateRef=\"urn:mrn:iho:99ZZ:90001\">"
            << sig << "</S100SE:S100_SE_SignatureOnData>\n"
            << "      </S100XC:digitalSignatureValue>\n"
            << "    </S100XC:S100_DatasetDiscoveryMetadata>\n";
  }

  std::ostringstream cat;
  cat << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
      << "<S100XC:S100_ExchangeCatalogue xmlns:S100XC=\"http://www.iho.int/s100/xc/5.2\"\n"
      << "  xmlns:S100SE=\"http://www.iho.int/s100/se/5.2\"\n"
      << "  xmlns:gml=\"http://www.opengis.net/gml/3.2\">\n"
      << "  <S100XC:identifier>\n"
      << "    <S100XC:identifier>test:annex_e_select</S100XC:identifier>\n"
      << "    <S100XC:dateTime>2026-01-15T00:00:00Z</S100XC:dateTime>\n"
      << "  </S100XC:identifier>\n"
      << "  " << certs << "\n"
      << "  <S100XC:datasetDiscoveryMetadata>\n"
      << entries.str()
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
                                   std::optional<std::uint64_t> opt_s,
                                   s100::SysdbCoverageSource src = s100::SysdbCoverageSource::DatasetFeature) {
  s100::SysdbCoverageRecord r;
  r.key = key;
  r.product = s100::ProductId::S101;
  r.edition = 1;
  r.applied_update = 0;
  r.source = src;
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

void test_annex_e_select() {
  // MUST 1: Table 11 & get_scale_band boundaries across all 15 bands
  {
    const auto& table = s100::annex_e_scale_bands();
    CHECK(table.size() == 15);
    CHECK(table[0].index == 1 && !table[0].min_denom.has_value() && table[0].opt_denom == 10000000ULL);
    CHECK(table[14].index == 15 && table[14].min_denom == 2000ULL && table[14].opt_denom == 1000ULL);

    CHECK(s100::get_scale_band(0) == 0);
    CHECK(s100::get_scale_band(20000000ULL) == 1);
    CHECK(s100::get_scale_band(10000000ULL) == 1);
    CHECK(s100::get_scale_band(9999999ULL) == 2);
    CHECK(s100::get_scale_band(3500000ULL) == 2);
    CHECK(s100::get_scale_band(3499999ULL) == 3);
    CHECK(s100::get_scale_band(1500000ULL) == 3);
    CHECK(s100::get_scale_band(1499999ULL) == 4);
    CHECK(s100::get_scale_band(700000ULL) == 4);
    CHECK(s100::get_scale_band(699999ULL) == 5);
    CHECK(s100::get_scale_band(350000ULL) == 5);
    CHECK(s100::get_scale_band(349999ULL) == 6);
    CHECK(s100::get_scale_band(180000ULL) == 6);
    CHECK(s100::get_scale_band(179999ULL) == 7);
    CHECK(s100::get_scale_band(90000ULL) == 7);
    CHECK(s100::get_scale_band(89999ULL) == 8);
    CHECK(s100::get_scale_band(45000ULL) == 8);
    CHECK(s100::get_scale_band(44999ULL) == 9);
    CHECK(s100::get_scale_band(22000ULL) == 9);
    CHECK(s100::get_scale_band(21999ULL) == 10);
    CHECK(s100::get_scale_band(12000ULL) == 10);
    CHECK(s100::get_scale_band(11999ULL) == 11);
    CHECK(s100::get_scale_band(8000ULL) == 11);
    CHECK(s100::get_scale_band(7999ULL) == 12);
    CHECK(s100::get_scale_band(4000ULL) == 12);
    CHECK(s100::get_scale_band(3999ULL) == 13);
    CHECK(s100::get_scale_band(3000ULL) == 13);
    CHECK(s100::get_scale_band(2999ULL) == 14);
    CHECK(s100::get_scale_band(2000ULL) == 14);
    CHECK(s100::get_scale_band(1999ULL) == 15);
    CHECK(s100::get_scale_band(1000ULL) == 15);
    CHECK(s100::get_scale_band(500ULL) == 15);
    CHECK(s100::get_scale_band(1ULL) == 15);
  }

  // MUST 2: scale_bands rules
  {
    CHECK((s100::scale_bands(180000ULL, 45000ULL) == std::vector<int>{7, 8}));
    CHECK((s100::scale_bands(180000ULL, 22000ULL) == std::vector<int>{7, 8, 9}));
    CHECK((s100::scale_bands(std::nullopt, 45000ULL) == std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8}));
    CHECK(s100::scale_bands(180000ULL, std::nullopt).empty());
    CHECK(s100::scale_bands(180000ULL, 0ULL).empty());
    CHECK(s100::scale_bands(45000ULL, 45000ULL).empty());
    CHECK(s100::scale_bands(22000ULL, 45000ULL).empty());
    CHECK((s100::scale_bands(50000000ULL, 20000000ULL) == std::vector<int>{1}));
  }

  // MUST 3: Single-band full coverage early stop (+ bbox-only & projection callback)
  {
    const s100::Bounds vp{0.0, 0.0, 10.0, 10.0, true};
    auto hi = make_cov("S-101:CELL_HI", {rect_ring(-1.0, -1.0, 11.0, 11.0)}, 45000ULL, 22000ULL);
    auto lo = make_cov("S-101:CELL_LO", {rect_ring(-5.0, -5.0, 15.0, 15.0)}, 180000ULL, 45000ULL);
    const auto res = s100::select_data_coverages({lo, hi}, 22000ULL, vp);
    CHECK(res.initial_band == 9);
    CHECK(res.viewport_fully_covered);
    CHECK(res.coverages.size() == 1);
    CHECK(res.coverages[0].record.key == "S-101:CELL_HI");
    CHECK(res.coverages[0].matched_band == 9);
    CHECK(!res.coverages[0].is_fallback);
    CHECK((res.dataset_keys == std::vector<std::string>{"S-101:CELL_HI"}));

    // Custom planar projection callback (scaled + shifted)
    const s100::ProjectionFn proj = [](s100::Point p) {
      return s100::Point{p.lon * 1000.0 + 50000.0, p.lat * 2000.0 - 10000.0};
    };
    const auto res_proj = s100::select_data_coverages({lo, hi}, 22000ULL, vp, proj);
    CHECK(res_proj.viewport_fully_covered);
    CHECK(res_proj.dataset_keys == res.dataset_keys);

    // Bbox-only candidate (empty polygon, valid bounds)
    s100::SysdbCoverageRecord bbox_only;
    bbox_only.key = "S-101:BBOX_HI";
    bbox_only.product = s100::ProductId::S101;
    bbox_only.source = s100::SysdbCoverageSource::CatalogueBoundingBox;
    bbox_only.primary = true;
    bbox_only.bounds = {-1.0, -1.0, 11.0, 11.0, true};
    bbox_only.minimum_display_scale = 45000ULL;
    bbox_only.optimum_display_scale = 22000ULL;
    const auto res_bbox = s100::select_data_coverages({lo, bbox_only}, 22000ULL, vp);
    CHECK(res_bbox.viewport_fully_covered);
    CHECK((res_bbox.dataset_keys == std::vector<std::string>{"S-101:BBOX_HI"}));
  }

  // MUST 4: Partial coverage Stage 3.b fallback & deterministic ordering / deduplication
  {
    const s100::Bounds vp{0.0, 0.0, 10.0, 10.0, true};
    // Give B before A in input to verify deterministic sorting by key.
    auto b9 = make_cov("S-101:CELL_B", {rect_ring(3.0, 0.0, 6.0, 10.0)}, 45000ULL, 22000ULL);
    auto a9 = make_cov("S-101:CELL_A", {rect_ring(0.0, 0.0, 3.0, 10.0)}, 45000ULL, 22000ULL);
    // Same dataset key as CELL_A also has a band-8 fallback covering the right side [6, 10].
    auto a8 = make_cov("S-101:CELL_A", {rect_ring(5.0, 0.0, 8.0, 10.0)}, 180000ULL, 45000ULL);
    auto c7 = make_cov("S-101:CELL_C", {rect_ring(0.0, 0.0, 10.0, 10.0)}, 350000ULL, 90000ULL);

    const auto res = s100::select_data_coverages({c7, b9, a8, a9}, 22000ULL, vp);
    CHECK(res.initial_band == 9);
    CHECK(res.viewport_fully_covered);
    CHECK(res.coverages.size() == 4);
    // Band 9: CELL_A then CELL_B
    CHECK(res.coverages[0].record.key == "S-101:CELL_A");
    CHECK(res.coverages[0].matched_band == 9 && !res.coverages[0].is_fallback);
    CHECK(res.coverages[1].record.key == "S-101:CELL_B");
    CHECK(res.coverages[1].matched_band == 9 && !res.coverages[1].is_fallback);
    // Band 8 fallback: CELL_A
    CHECK(res.coverages[2].record.key == "S-101:CELL_A");
    CHECK(res.coverages[2].matched_band == 8 && res.coverages[2].is_fallback);
    // Band 7 fallback: CELL_C covers [8, 10]
    CHECK(res.coverages[3].record.key == "S-101:CELL_C");
    CHECK(res.coverages[3].matched_band == 7 && res.coverages[3].is_fallback);
    // Deduplicated in first-selected order: CELL_A, CELL_B, CELL_C
    CHECK((res.dataset_keys == std::vector<std::string>{"S-101:CELL_A", "S-101:CELL_B", "S-101:CELL_C"}));
  }

  // MUST 5: Interior ring (hole) preservation
  {
    const s100::Bounds vp{0.0, 0.0, 10.0, 10.0, true};
    // High-scale polygon covers [-2, 12]x[-2, 12] with a hole [3, 7]x[3, 7] inside viewport.
    auto with_hole = make_cov(
        "S-101:HI_HOLE",
        {rect_ring(-2.0, -2.0, 12.0, 12.0), rect_ring(3.0, 3.0, 7.0, 7.0)},
        45000ULL, 22000ULL);
    auto hole_filler = make_cov(
        "S-101:LO_FILL",
        {rect_ring(2.0, 2.0, 8.0, 8.0)},
        180000ULL, 45000ULL);

    // Without filler: hole remains uncovered!
    const auto res_no_fill = s100::select_data_coverages({with_hole}, 22000ULL, vp);
    CHECK(res_no_fill.coverages.size() == 1);
    CHECK(!res_no_fill.viewport_fully_covered);

    // With filler: lower-band coverage covering the hole MUST be selected as fallback.
    const auto res_fill = s100::select_data_coverages({hole_filler, with_hole}, 22000ULL, vp);
    CHECK(res_fill.initial_band == 9);
    CHECK(res_fill.viewport_fully_covered);
    CHECK(res_fill.coverages.size() == 2);
    CHECK(res_fill.coverages[0].record.key == "S-101:HI_HOLE");
    CHECK(res_fill.coverages[0].matched_band == 9 && !res_fill.coverages[0].is_fallback);
    CHECK(res_fill.coverages[1].record.key == "S-101:LO_FILL");
    CHECK(res_fill.coverages[1].matched_band == 8 && res_fill.coverages[1].is_fallback);
    CHECK((res_fill.dataset_keys == std::vector<std::string>{"S-101:HI_HOLE", "S-101:LO_FILL"}));
  }

  // MUST 6: Disjoint / edge-touching / vertex-touching / degenerate inputs
  {
    const s100::Bounds vp{0.0, 0.0, 10.0, 10.0, true};
    auto disjoint = make_cov("S-101:DISJOINT", {rect_ring(20.0, 20.0, 30.0, 30.0)}, 180000ULL, 22000ULL);
    auto edge_touch = make_cov("S-101:EDGE", {rect_ring(10.0, 0.0, 20.0, 10.0)}, 180000ULL, 22000ULL);
    auto vtx_touch = make_cov("S-101:VTX", {rect_ring(10.0, 10.0, 20.0, 20.0)}, 180000ULL, 22000ULL);
    auto no_opt = make_cov("S-101:NO_OPT", {rect_ring(0.0, 0.0, 10.0, 10.0)}, 180000ULL, std::nullopt);
    auto inv_scale = make_cov("S-101:INV", {rect_ring(0.0, 0.0, 10.0, 10.0)}, 22000ULL, 45000ULL);
    s100::Ring degen;
    degen.points = {{0.0, 0.0}, {5.0, 0.0}, {10.0, 0.0}, {0.0, 0.0}};
    auto zero_area = make_cov("S-101:ZERO", {degen}, 180000ULL, 22000ULL);

    const auto r0 = s100::select_data_coverages(
        {disjoint, edge_touch, vtx_touch, no_opt, inv_scale, zero_area}, 22000ULL, vp);
    CHECK(r0.initial_band == 9);
    CHECK(r0.coverages.empty());
    CHECK(r0.dataset_keys.empty());
    CHECK(!r0.viewport_fully_covered);

    // Invalid MSVS == 0
    auto valid_cov = make_cov("S-101:OK", {rect_ring(0.0, 0.0, 10.0, 10.0)}, 180000ULL, 22000ULL);
    const auto r_msvs0 = s100::select_data_coverages({valid_cov}, 0ULL, vp);
    CHECK(r_msvs0.initial_band == 0);
    CHECK(r_msvs0.coverages.empty());
    CHECK(r_msvs0.dataset_keys.empty());
    CHECK(!r_msvs0.viewport_fully_covered);

    // Invalid / zero-area / inverted viewports
    const s100::Bounds vp_invalid{0.0, 0.0, 10.0, 10.0, false};
    const s100::Bounds vp_zero{5.0, 0.0, 5.0, 10.0, true};
    const s100::Bounds vp_inv{10.0, 0.0, 0.0, 10.0, true};
    for (const auto& bad_vp : {vp_invalid, vp_zero, vp_inv}) {
      const auto rb = s100::select_data_coverages({valid_cov}, 22000ULL, bad_vp);
      CHECK(rb.coverages.empty());
      CHECK(rb.dataset_keys.empty());
      CHECK(!rb.viewport_fully_covered);
    }
    const auto r_degen_vp = s100::select_data_coverages({valid_cov}, 22000ULL, std::vector<s100::Ring>{degen});
    CHECK(r_degen_vp.coverages.empty());
    CHECK(!r_degen_vp.viewport_fully_covered);
  }

  // MUST 7: End-to-end SystemDatabase integration with real S-101 101AA00DS0003.000 + S-102 non-ENC
  {
    const fs::path work = fs::temp_directory_path() / "s100_annex_e_select_test";
    std::error_code ec;
    fs::remove_all(work, ec);
    fs::create_directories(work, ec);

    const fs::path s101_src = sig_root() / "positive" / "cells" / "101AA00DS0003.000";
    const fs::path s102_src = src_root() / "testdata/s102/synthetic_multigrid_4326.h5";

    Member m101;
    m101.source = s101_src;
    m101.rel = "cells/101AA00DS0003.000";
    m101.product = "S-101";
    m101.version = "2.0.0";
    m101.edition = 9;
    m101.update = 0;
    // Include catalogue bbox so non-primary catalogue record exists alongside DatasetFeature.
    m101.extra_meta_xml =
        "      <S100XC:boundingBox>\n"
        "        <S100XC:westBoundLongitude>-2.0</S100XC:westBoundLongitude>\n"
        "        <S100XC:eastBoundLongitude>2.0</S100XC:eastBoundLongitude>\n"
        "        <S100XC:southBoundLatitude>-1.0</S100XC:southBoundLatitude>\n"
        "        <S100XC:northBoundLatitude>1.0</S100XC:northBoundLatitude>\n"
        "      </S100XC:boundingBox>\n"
        "      <S100XC:optimumDisplayScale>22000</S100XC:optimumDisplayScale>\n"
        "      <S100XC:minimumDisplayScale>180000</S100XC:minimumDisplayScale>\n";

    Member m102;
    m102.source = s102_src;
    m102.rel = "s102/synthetic_multigrid_4326.h5";
    m102.product = "S-102";
    m102.version = "2.2.0";
    m102.edition = 1;
    m102.update = 0;
    m102.extra_meta_xml =
        "      <S100XC:optimumDisplayScale>22000</S100XC:optimumDisplayScale>\n"
        "      <S100XC:minimumDisplayScale>180000</S100XC:minimumDisplayScale>\n";

    const fs::path set_dir = work / "exchange_set";
    build_signed_set(set_dir, {m101, m102});

    s100::SystemDatabase db;
    db.set_verify_trust(test_trust());
    db.set_verify_options(test_verify_options());
    CHECK(db.open(work / "store"));
    s100::SysdbImportResult imp;
    CHECK(db.import_exchange_set(set_dir, imp));
    CHECK(imp.ok);

    // Verify store has S-101 primary + non-primary + S-102 non-ENC records.
    bool saw_s101_non_primary = false;
    bool saw_s102 = false;
    s100::Bounds s101_env;
    s100::Bounds opt22_env;
    s100::Bounds opt45_env;
    for (const auto& c : db.coverages()) {
      if (c.product == s100::ProductId::S102) saw_s102 = true;
      if (c.product == s100::ProductId::S101 && !c.primary) saw_s101_non_primary = true;
      if (c.product == s100::ProductId::S101 && c.primary) {
        if (!s101_env.valid) {
          s101_env = c.bounds;
        } else {
          s101_env.west = std::min(s101_env.west, c.bounds.west);
          s101_env.south = std::min(s101_env.south, c.bounds.south);
          s101_env.east = std::max(s101_env.east, c.bounds.east);
          s101_env.north = std::max(s101_env.north, c.bounds.north);
        }
        if (c.optimum_display_scale == std::optional<std::uint64_t>{22000}) opt22_env = c.bounds;
        if (c.optimum_display_scale == std::optional<std::uint64_t>{45000}) opt45_env = c.bounds;
      }
    }
    CHECK(saw_s101_non_primary);
    CHECK(saw_s102);
    CHECK(s101_env.valid && opt22_env.valid && opt45_env.valid);

    // At MSVS 22000 (Band 9) over full S-101 envelope:
    // Band 9 selects opt=22000 coverage; Band 8 fallback selects opt=45000 coverage.
    // Non-ENC S-102 and non-primary catalogue bbox are excluded; dataset_keys deduplicated.
    const auto r22 = s100::select_datasets_for_viewport(db, s101_env, 22000ULL);
    CHECK(r22.initial_band == 9);
    CHECK(r22.coverages.size() == 2);
    CHECK(r22.coverages[0].record.source == s100::SysdbCoverageSource::DatasetFeature);
    CHECK(r22.coverages[0].record.primary);
    CHECK(r22.coverages[0].matched_band == 9 && !r22.coverages[0].is_fallback);
    CHECK(r22.coverages[0].record.optimum_display_scale == std::optional<std::uint64_t>{22000});
    CHECK(r22.coverages[1].record.source == s100::SysdbCoverageSource::DatasetFeature);
    CHECK(r22.coverages[1].record.primary);
    CHECK(r22.coverages[1].matched_band == 8 && r22.coverages[1].is_fallback);
    CHECK(r22.coverages[1].record.optimum_display_scale == std::optional<std::uint64_t>{45000});
    CHECK((r22.dataset_keys == std::vector<std::string>{"S-101:101AA00DS0003"}));

    // At MSVS 45000 (Band 8) over full S-101 envelope: both coverages belong to Band 8 (no fallback).
    const auto r45 = s100::select_datasets_for_viewport(db, s101_env, 45000ULL);
    CHECK(r45.initial_band == 8);
    CHECK(r45.coverages.size() == 2);
    for (const auto& sc : r45.coverages) {
      CHECK(sc.record.product == s100::ProductId::S101);
      CHECK(sc.record.primary);
      CHECK(sc.matched_band == 8);
      CHECK(!sc.is_fallback);
    }
    CHECK((r45.dataset_keys == std::vector<std::string>{"S-101:101AA00DS0003"}));

    // Viewport strictly inside S-102 bounds (far from S-101): nothing selected (S-102 excluded).
    for (const auto& c : db.coverages()) {
      if (c.product == s100::ProductId::S102) {
        const auto r_s102 = s100::select_datasets_for_viewport(db, c.bounds, 22000ULL);
        for (const auto& sc : r_s102.coverages) {
          CHECK(sc.record.product == s100::ProductId::S101);
        }
      }
    }

    fs::remove_all(work, ec);
  }
}
