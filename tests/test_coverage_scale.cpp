/** IHO-S100-COVERAGE-SCALE / CTest s100_coverage_scale — System Database coverage & display scales.
 *  Signed exchange sets are built in a temp directory using existing testdata fixtures and test keys.
 *  Tracked fixtures are never modified. Signature policy stays Enforce. */
#include "s100/sysdb.hpp"
#include "s100/security/verify.hpp"

#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

#define CHECK(cond)                                                                \
  do {                                                                             \
    if (!(cond)) {                                                                 \
      std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << " " << #cond << "\n"; \
      std::exit(1);                                                                \
    }                                                                              \
  } while (0)

namespace {

fs::path src_root() { return fs::path(S100_SOURCE_DIR); }
fs::path sig_root() { return src_root() / "testdata/s101/signatures"; }

s100::security::VerifyOptions fixed_opts() {
  s100::security::VerifyOptions o;
  o.verify_time = std::chrono::system_clock::from_time_t(static_cast<std::time_t>(1768435200));
  o.test_mode = true;
  return o;
}

s100::security::TrustStore test_trust() {
  return s100::security::TrustStore::for_tests(sig_root() / "keys" / "test_sa.crt");
}

void configure(s100::SystemDatabase& db) {
  db.set_verify_trust(test_trust());
  db.set_verify_options(fixed_opts());
}

std::string read_file(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  CHECK(static_cast<bool>(in));
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

void write_file(const fs::path& p, const std::string& data) {
  fs::create_directories(p.parent_path());
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  CHECK(static_cast<bool>(out));
  out.write(data.data(), static_cast<std::streamsize>(data.size()));
  CHECK(static_cast<bool>(out));
}

std::string sign_bytes(const std::string& data) {
  const fs::path key = sig_root() / "keys" / "test_ds_TEST-ONLY.pem";
  BIO* bio = BIO_new_file(key.string().c_str(), "r");
  CHECK(bio != nullptr);
  EVP_PKEY* pkey = PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr);
  BIO_free(bio);
  CHECK(pkey != nullptr);
  EVP_MD_CTX* ctx = EVP_MD_CTX_new();
  CHECK(ctx != nullptr);
  CHECK(EVP_DigestSignInit(ctx, nullptr, EVP_sha384(), nullptr, pkey) > 0);
  CHECK(EVP_DigestSignUpdate(ctx, data.data(), data.size()) > 0);
  size_t len = 0;
  CHECK(EVP_DigestSignFinal(ctx, nullptr, &len) > 0);
  std::vector<unsigned char> sig(len);
  CHECK(EVP_DigestSignFinal(ctx, sig.data(), &len) > 0);
  sig.resize(len);
  std::string b64(4 * ((len + 2) / 3) + 1, '\0');
  const int n = EVP_EncodeBlock(reinterpret_cast<unsigned char*>(&b64[0]), sig.data(),
                                static_cast<int>(sig.size()));
  CHECK(n > 0);
  b64.resize(static_cast<size_t>(n));
  EVP_MD_CTX_free(ctx);
  EVP_PKEY_free(pkey);
  return b64;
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
  bool alter_title{false};
};

std::string file_id(const std::string& rel) { return fs::path(rel).stem().string(); }

void build_signed_set(const fs::path& root, const std::vector<Member>& members) {
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root, ec);
  const std::string certs = certificates_block();

  std::ostringstream entries;
  for (const auto& m : members) {
    std::string bytes = read_file(m.source);
    if (m.alter_title) {
      const std::string needle = "Test Dataset 003";
      const auto at = bytes.find(needle);
      CHECK(at != std::string::npos);
      bytes[at + needle.size() - 1] = '4';
    }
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
            << file_id(m.rel) << "\" certificateRef=\"urn:mrn:iho:99ZZ:90001\">" << sig
            << "</S100SE:S100_SE_SignatureOnData>\n"
            << "      </S100XC:digitalSignatureValue>\n"
            << "    </S100XC:S100_DatasetDiscoveryMetadata>\n";
  }

  std::ostringstream cat;
  cat << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
      << "<S100XC:S100_ExchangeCatalogue xmlns:S100XC=\"http://www.iho.int/s100/xc/5.2\"\n"
      << "  xmlns:S100SE=\"http://www.iho.int/s100/se/5.2\"\n"
      << "  xmlns:gml=\"http://www.opengis.net/gml/3.2\">\n"
      << "  <S100XC:identifier>\n"
      << "    <S100XC:identifier>test:coverage_scale</S100XC:identifier>\n"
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

std::map<std::string, std::string> tree_bytes(const fs::path& root) {
  std::map<std::string, std::string> out;
  for (auto it = fs::recursive_directory_iterator(root); it != fs::recursive_directory_iterator();
       ++it) {
    if (!it->is_regular_file()) continue;
    const std::string rel = fs::relative(it->path(), root).generic_string();
    out[rel] = read_file(it->path());
  }
  return out;
}

bool near(double a, double b, double eps = 1e-12) { return std::fabs(a - b) <= eps; }

void check_same_record(const s100::SysdbCoverageRecord& a, const s100::SysdbCoverageRecord& b) {
  CHECK(a.key == b.key);
  CHECK(a.product == b.product);
  CHECK(a.edition == b.edition);
  CHECK(a.applied_update == b.applied_update);
  CHECK(a.source == b.source);
  CHECK(a.primary == b.primary);
  CHECK(a.bounds.valid == b.bounds.valid);
  CHECK(near(a.bounds.west, b.bounds.west));
  CHECK(near(a.bounds.south, b.bounds.south));
  CHECK(near(a.bounds.east, b.bounds.east));
  CHECK(near(a.bounds.north, b.bounds.north));
  CHECK(a.optimum_display_scale == b.optimum_display_scale);
  CHECK(a.minimum_display_scale == b.minimum_display_scale);
  CHECK(a.maximum_display_scale == b.maximum_display_scale);
  CHECK(a.polygon.size() == b.polygon.size());
  for (std::size_t r = 0; r < a.polygon.size(); ++r) {
    CHECK(a.polygon[r].points.size() == b.polygon[r].points.size());
    for (std::size_t i = 0; i < a.polygon[r].points.size(); ++i) {
      CHECK(near(a.polygon[r].points[i].lon, b.polygon[r].points[i].lon));
      CHECK(near(a.polygon[r].points[i].lat, b.polygon[r].points[i].lat));
    }
  }
}

const s100::SysdbSeriesResult* find_series(const s100::SysdbImportResult& r,
                                           const std::string& key) {
  for (const auto& s : r.series)
    if (s.key == key) return &s;
  return nullptr;
}

}  // namespace

void test_coverage_scale() {
  const fs::path work = fs::temp_directory_path() / "s100_coverage_scale_test";
  std::error_code ec;
  fs::remove_all(work, ec);
  fs::create_directories(work, ec);

  const fs::path base9 = sig_root() / "positive" / "cells" / "101AA00DS0003.000";
  const fs::path upd1 = src_root() / "testdata/s101/updates/seq/101AA00DS0003.001";
  const fs::path newed10 = src_root() / "testdata/s101/updates/newed/101AA00DS0003.000";
  const fs::path cancel1 = src_root() / "testdata/s101/updates/cancel/101AA00DS0003.001";
  const fs::path cancel2 = src_root() / "testdata/s101/updates/cancel/101AA00DS0003.002";
  const fs::path s102_src = src_root() / "testdata/s102/synthetic_multigrid_4326.h5";
  const fs::path s104_src = src_root() / "testdata/s104/synthetic_waterlevel_4326.h5";
  const std::string key3 = "S-101:101AA00DS0003";

  // MUST 1 + MUST 2 + MUST 3: S-101 multi-DataCoverage + interior ring + scales + catalogue
  // provenance + persistence across reopen + lossless restore + legacy backfill.
  {
    const std::string cat_meta =
        "      <S100XC:boundingBox>\n"
        "        <S100XC:westBoundLongitude>-1.5</S100XC:westBoundLongitude>\n"
        "        <S100XC:eastBoundLongitude>1.5</S100XC:eastBoundLongitude>\n"
        "        <S100XC:southBoundLatitude>-0.5</S100XC:southBoundLatitude>\n"
        "        <S100XC:northBoundLatitude>0.5</S100XC:northBoundLatitude>\n"
        "      </S100XC:boundingBox>\n"
        "      <S100XC:dataCoverage>\n"
        "        <S100XC:boundingPolygon>\n"
        "          <S100XC:polygon>\n"
        "            <gml:Polygon gml:id=\"cat_poly_1\">\n"
        "              <gml:exterior>\n"
        "                <gml:LinearRing>\n"
        "                  <gml:posList>-1.0 -0.4 1.0 -0.4 1.0 0.4 -1.0 0.4 -1.0 -0.4</gml:posList>\n"
        "                </gml:LinearRing>\n"
        "              </gml:exterior>\n"
        "              <gml:interior>\n"
        "                <gml:LinearRing>\n"
        "                  <gml:posList>-0.2 -0.1 0.2 -0.1 0.2 0.1 -0.2 0.1 -0.2 -0.1</gml:posList>\n"
        "                </gml:LinearRing>\n"
        "              </gml:interior>\n"
        "            </gml:Polygon>\n"
        "          </S100XC:polygon>\n"
        "        </S100XC:boundingPolygon>\n"
        "        <S100XC:optimumDisplayScale>22000</S100XC:optimumDisplayScale>\n"
        "        <S100XC:minimumDisplayScale>90000</S100XC:minimumDisplayScale>\n"
        "        <S100XC:maximumDisplayScale>12000</S100XC:maximumDisplayScale>\n"
        "      </S100XC:dataCoverage>\n";

    const fs::path set_full = work / "set_s101_full";
    Member m;
    m.source = base9;
    m.rel = "cells/101AA00DS0003.000";
    m.edition = 9;
    m.update = 0;
    m.extra_meta_xml = cat_meta;
    build_signed_set(set_full, {m});

    const fs::path store = work / "store_s101";
    s100::SystemDatabase db;
    configure(db);
    CHECK(db.open(store));
    s100::SysdbImportResult imp;
    CHECK(db.import_exchange_set(set_full, imp));
    CHECK(imp.ok);
    CHECK(!imp.stored_import_id.empty());
    CHECK(fs::exists(store / "coverages"));

    const auto covs = db.coverages_for_series(key3);
    // 2 DatasetFeature + 1 CatalogueDataCoverage + 1 CatalogueBoundingBox
    CHECK(covs.size() == 4);
    CHECK(db.coverages().size() == 4);

    int df_count = 0, cdc_count = 0, cbb_count = 0;
    bool saw_45000 = false, saw_22000 = false, saw_hole = false;
    for (const auto& c : covs) {
      CHECK(c.key == key3);
      CHECK(c.product == s100::ProductId::S101);
      CHECK(c.edition == 9);
      CHECK(c.applied_update == 0);
      CHECK(c.bounds.valid);
      if (c.source == s100::SysdbCoverageSource::DatasetFeature) {
        ++df_count;
        CHECK(c.primary);
        CHECK(!c.polygon.empty());
        if (c.polygon.size() >= 2) saw_hole = true;
        if (c.optimum_display_scale == std::optional<std::uint64_t>{45000} &&
            c.maximum_display_scale == std::optional<std::uint64_t>{22000} &&
            c.minimum_display_scale == std::optional<std::uint64_t>{180000}) {
          saw_45000 = true;
        }
        if (c.optimum_display_scale == std::optional<std::uint64_t>{22000} &&
            c.maximum_display_scale == std::optional<std::uint64_t>{12000} &&
            c.minimum_display_scale == std::optional<std::uint64_t>{180000}) {
          saw_22000 = true;
        }
      } else if (c.source == s100::SysdbCoverageSource::CatalogueDataCoverage) {
        ++cdc_count;
        CHECK(!c.primary);  // DatasetFeature wins priority
        CHECK(c.polygon.size() == 2);  // exterior + interior ring
        CHECK(near(c.bounds.west, -1.0) && near(c.bounds.east, 1.0));
        CHECK(near(c.bounds.south, -0.4) && near(c.bounds.north, 0.4));
        CHECK(c.optimum_display_scale == std::optional<std::uint64_t>{22000});
        CHECK(c.minimum_display_scale == std::optional<std::uint64_t>{90000});
        CHECK(c.maximum_display_scale == std::optional<std::uint64_t>{12000});
      } else if (c.source == s100::SysdbCoverageSource::CatalogueBoundingBox) {
        ++cbb_count;
        CHECK(!c.primary);
        CHECK(c.polygon.empty());  // bbox-only source must have empty polygon
        CHECK(near(c.bounds.west, -1.5) && near(c.bounds.east, 1.5));
        CHECK(near(c.bounds.south, -0.5) && near(c.bounds.north, 0.5));
      }
    }
    CHECK(df_count == 2);
    CHECK(cdc_count == 1);
    CHECK(cbb_count == 1);
    CHECK(saw_45000);
    CHECK(saw_22000);
    CHECK(saw_hole);

    // MUST 3a: close & reopen returns identical records.
    db.close();
    CHECK(db.coverages().empty());
    s100::SystemDatabase reopened;
    configure(reopened);
    CHECK(reopened.open(store));
    const auto covs2 = reopened.coverages_for_series(key3);
    CHECK(covs2.size() == covs.size());
    for (std::size_t i = 0; i < covs.size(); ++i) check_same_record(covs[i], covs2[i]);

    // MUST 3b: restore_import is byte-identical to source (internal coverages file not exported).
    const fs::path restored = work / "restored_s101";
    CHECK(reopened.restore_import(imp.stored_import_id, restored));
    CHECK(tree_bytes(restored) == tree_bytes(set_full));
    CHECK(!fs::exists(restored / "coverages"));

    // Legacy Format A backfill: remove <root>/coverages and reopen -> derived and cached.
    reopened.close();
    fs::remove(store / "coverages", ec);
    CHECK(!fs::exists(store / "coverages"));
    s100::SystemDatabase backfilled;
    configure(backfilled);
    CHECK(backfilled.open(store));
    CHECK(fs::exists(store / "coverages"));
    const auto covs3 = backfilled.coverages_for_series(key3);
    CHECK(covs3.size() == covs.size());
    for (std::size_t i = 0; i < covs.size(); ++i) check_same_record(covs[i], covs3[i]);
  }

  // MUST 4: Update, replacement, cancellation sync, and rejected imports leave records unchanged.
  {
    const fs::path set_base = work / "set_base9";
    build_signed_set(set_base, {{base9, "cells/101AA00DS0003.000", "S-101", "2.0.0", "newEdition", 9, 0, "", false}});

    const fs::path set_diff = work / "set_diff_same_ed";
    build_signed_set(set_diff, {{base9, "cells/101AA00DS0003.000", "S-101", "2.0.0", "newEdition", 9, 0, "", true}});

    const fs::path set_cont = work / "set_cont1";
    build_signed_set(set_cont,
                     {{base9, "cells/101AA00DS0003.000", "S-101", "2.0.0", "newDataset", 9, 0, "", false},
                      {upd1, "cells/101AA00DS0003.001", "S-101", "2.0.0", "update", 9, 1, "", false}});

    const fs::path set_newed = work / "set_newed10";
    build_signed_set(set_newed,
                     {{newed10, "cells/101AA00DS0003.000", "S-101", "2.0.0", "newEdition", 10, 0, "", false}});

    const fs::path set_cancel = work / "set_cancel";
    build_signed_set(set_cancel,
                     {{base9, "cells/101AA00DS0003.000", "S-101", "2.0.0", "newDataset", 9, 0, "", false},
                      {cancel1, "cells/101AA00DS0003.001", "S-101", "2.0.0", "update", 9, 1, "", false},
                      {cancel2, "cells/101AA00DS0003.002", "S-101", "2.0.0", "cancellation", 0, 2, "", false}});

    const fs::path store = work / "store_lifecycle";
    s100::SystemDatabase db;
    configure(db);
    CHECK(db.open(store));

    // Install ED 9.0
    s100::SysdbImportResult r1;
    CHECK(db.import_exchange_set(set_base, r1));
    CHECK(db.coverages_for_series(key3).size() == 2);
    for (const auto& c : db.coverages_for_series(key3)) {
      CHECK(c.edition == 9 && c.applied_update == 0);
    }

    // RejectedDuplicate leaves coverage unchanged
    const auto before_dup = db.coverages_for_series(key3);
    s100::SysdbImportResult r_dup;
    CHECK(db.import_exchange_set(set_diff, r_dup));
    CHECK(find_series(r_dup, key3)->decision == s100::SysdbSeriesDecision::RejectedDuplicate);
    const auto after_dup = db.coverages_for_series(key3);
    CHECK(after_dup.size() == before_dup.size());
    for (std::size_t i = 0; i < before_dup.size(); ++i) check_same_record(before_dup[i], after_dup[i]);

    // UpdateApplied -> ED 9.1, no ED 9.0 records left
    s100::SysdbImportResult r2;
    CHECK(db.import_exchange_set(set_cont, r2));
    CHECK(find_series(r2, key3)->decision == s100::SysdbSeriesDecision::UpdateApplied);
    const auto cov_upd = db.coverages_for_series(key3);
    CHECK(cov_upd.size() == 2);
    for (const auto& c : cov_upd) {
      CHECK(c.edition == 9 && c.applied_update == 1);
    }

    // Replaced -> ED 10.0, no ED 9.x records left
    s100::SysdbImportResult r3;
    CHECK(db.import_exchange_set(set_newed, r3));
    CHECK(find_series(r3, key3)->decision == s100::SysdbSeriesDecision::Replaced);
    const auto cov_newed = db.coverages_for_series(key3);
    CHECK(cov_newed.size() == 2);
    for (const auto& c : cov_newed) {
      CHECK(c.edition == 10 && c.applied_update == 0);
    }

    // RejectedOlderEdition leaves ED 10.0 coverage unchanged
    s100::SysdbImportResult r_old;
    CHECK(db.import_exchange_set(set_base, r_old));
    CHECK(find_series(r_old, key3)->decision == s100::SysdbSeriesDecision::RejectedOlderEdition);
    const auto cov_still = db.coverages_for_series(key3);
    CHECK(cov_still.size() == 2);
    for (const auto& c : cov_still) {
      CHECK(c.edition == 10 && c.applied_update == 0);
    }

    // Cancellation in a separate store (base ED 9.0 -> cancel ED 0.2) clears coverages
    const fs::path store_c = work / "store_cancel";
    s100::SystemDatabase dbc;
    configure(dbc);
    CHECK(dbc.open(store_c));
    s100::SysdbImportResult rc1;
    CHECK(dbc.import_exchange_set(set_base, rc1));
    CHECK(dbc.coverages_for_series(key3).size() == 2);
    s100::SysdbImportResult rc2;
    CHECK(dbc.import_exchange_set(set_cancel, rc2));
    CHECK(find_series(rc2, key3)->decision == s100::SysdbSeriesDecision::UpdateApplied);
    CHECK(dbc.coverages_for_series(key3).empty());
    CHECK(dbc.coverages().empty());
    // Reopen confirms cancellation persists with 0 coverage records.
    dbc.close();
    s100::SystemDatabase dbc2;
    configure(dbc2);
    CHECK(dbc2.open(store_c));
    CHECK(dbc2.coverages_for_series(key3).empty());
  }

  // MUST 5: Non-ENC products (S-102 + S-104) coverage & absent scales = std::nullopt.
  {
    const fs::path set_non_enc = work / "set_non_enc";
    Member m102;
    m102.source = s102_src;
    m102.rel = "bathymetry/synthetic_multigrid_4326.h5";
    m102.product = "S-102";
    m102.version = "2.2.0";
    m102.edition = 1;
    m102.update = 0;

    Member m104;
    m104.source = s104_src;
    m104.rel = "waterlevel/synthetic_waterlevel_4326.h5";
    m104.product = "S-104";
    m104.version = "2.0.0";
    m104.edition = 1;
    m104.update = 0;
    m104.extra_meta_xml =
        "      <S100XC:boundingBox>\n"
        "        <S100XC:westBoundLongitude>10.0</S100XC:westBoundLongitude>\n"
        "        <S100XC:eastBoundLongitude>11.0</S100XC:eastBoundLongitude>\n"
        "        <S100XC:southBoundLatitude>50.0</S100XC:southBoundLatitude>\n"
        "        <S100XC:northBoundLatitude>51.0</S100XC:northBoundLatitude>\n"
        "      </S100XC:boundingBox>\n"
        "      <S100XC:minimumDisplayScale>250000</S100XC:minimumDisplayScale>\n"
        "      <S100XC:maximumDisplayScale>10000</S100XC:maximumDisplayScale>\n";

    build_signed_set(set_non_enc, {m102, m104});

    const fs::path store = work / "store_non_enc";
    s100::SystemDatabase db;
    configure(db);
    CHECK(db.open(store));
    s100::SysdbImportResult imp;
    CHECK(db.import_exchange_set(set_non_enc, imp));
    CHECK(imp.ok);

    // S-102: no catalogue coverage -> DatasetBounds is primary, scales all nullopt
    const auto cov102 = db.coverages_for_series("S-102:synthetic_multigrid_4326");
    CHECK(cov102.size() == 1);
    CHECK(cov102[0].source == s100::SysdbCoverageSource::DatasetBounds);
    CHECK(cov102[0].primary);
    CHECK(cov102[0].polygon.empty());
    CHECK(cov102[0].bounds.valid);
    CHECK(!cov102[0].optimum_display_scale.has_value());
    CHECK(!cov102[0].minimum_display_scale.has_value());
    CHECK(!cov102[0].maximum_display_scale.has_value());

    // S-104: CatalogueBoundingBox (primary) + DatasetBounds (non-primary)
    const auto cov104 = db.coverages_for_series("S-104:synthetic_waterlevel_4326");
    CHECK(cov104.size() == 2);
    bool saw_cbb = false, saw_db = false;
    for (const auto& c : cov104) {
      CHECK(c.bounds.valid);
      CHECK(c.polygon.empty());
      CHECK(!c.optimum_display_scale.has_value());
      CHECK(c.minimum_display_scale == std::optional<std::uint64_t>{250000});
      CHECK(c.maximum_display_scale == std::optional<std::uint64_t>{10000});
      if (c.source == s100::SysdbCoverageSource::CatalogueBoundingBox) {
        saw_cbb = true;
        CHECK(c.primary);
      } else if (c.source == s100::SysdbCoverageSource::DatasetBounds) {
        saw_db = true;
        CHECK(!c.primary);
      }
    }
    CHECK(saw_cbb && saw_db);
  }

  // MUST 6: Malformed / zero / negative / empty / missing scales -> kept as std::nullopt, not rejected.
  {
    const fs::path set_bad_scale = work / "set_malformed_scales";
    Member m;
    m.source = s102_src;
    m.rel = "bathymetry/synthetic_multigrid_4326.h5";
    m.product = "S-102";
    m.version = "2.2.0";
    m.edition = 1;
    m.update = 0;
    m.extra_meta_xml =
        "      <S100XC:dataCoverage>\n"
        "        <S100XC:boundingPolygon>\n"
        "          <gml:Polygon gml:id=\"bad_scale_1\">\n"
        "            <gml:exterior><gml:LinearRing>\n"
        "              <gml:posList>0 0 1 0 1 1 0 1 0 0</gml:posList>\n"
        "            </gml:LinearRing></gml:exterior>\n"
        "          </gml:Polygon>\n"
        "        </S100XC:boundingPolygon>\n"
        "        <S100XC:optimumDisplayScale>abc</S100XC:optimumDisplayScale>\n"
        "        <S100XC:minimumDisplayScale>0</S100XC:minimumDisplayScale>\n"
        "        <S100XC:maximumDisplayScale>-22000</S100XC:maximumDisplayScale>\n"
        "      </S100XC:dataCoverage>\n"
        "      <S100XC:dataCoverage>\n"
        "        <S100XC:boundingPolygon>\n"
        "          <gml:Polygon gml:id=\"bad_scale_2\">\n"
        "            <gml:exterior><gml:LinearRing>\n"
        "              <gml:posList>0 0 2 0 2 2 0 2 0 0</gml:posList>\n"
        "            </gml:LinearRing></gml:exterior>\n"
        "          </gml:Polygon>\n"
        "        </S100XC:boundingPolygon>\n"
        "        <S100XC:optimumDisplayScale>   </S100XC:optimumDisplayScale>\n"
        "        <S100XC:minimumDisplayScale>45000.5</S100XC:minimumDisplayScale>\n"
        "      </S100XC:dataCoverage>\n";

    build_signed_set(set_bad_scale, {m});

    const fs::path store = work / "store_bad_scales";
    s100::SystemDatabase db;
    configure(db);
    CHECK(db.open(store));
    s100::SysdbImportResult imp;
    CHECK(db.import_exchange_set(set_bad_scale, imp));
    CHECK(imp.ok);
    const auto covs = db.coverages_for_series("S-102:synthetic_multigrid_4326");
    // 2 CatalogueDataCoverage (primary) + 1 DatasetBounds (non-primary)
    CHECK(covs.size() == 3);
    int cdc = 0;
    for (const auto& c : covs) {
      if (c.source == s100::SysdbCoverageSource::CatalogueDataCoverage) {
        ++cdc;
        CHECK(c.primary);
        CHECK(!c.optimum_display_scale.has_value());
        CHECK(!c.minimum_display_scale.has_value());
        CHECK(!c.maximum_display_scale.has_value());
      }
    }
    CHECK(cdc == 2);
  }

  std::cout << "s100_coverage_scale ok\n";
}
