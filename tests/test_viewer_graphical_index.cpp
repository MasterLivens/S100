// Offscreen Qt6 Viewer CTest for IHO-S100-GRAPHICAL-INDEX (S-98 §12.5 + Appendix F).
// Verifies:
//   - Strict CLI validation (exit code 2 + stderr on invalid --graphical-index-products
//     and missing --graphical-index-catalog)
//   - --dump-graphical-index deterministic stdout summary & exit 0 (with Installed +
//     AvailableNotInstalled deduplication across S-101/S-102/S-104/S-111/S-124)
//   - 4 required 1280x800 scenes exported when S100_VIEWER_GRAPHICAL_INDEX_OUT_DIR is set:
//       1. gi_default_off.png        (default --sysdb, panel hidden, zero overlay)
//       2. gi_all_products.png       (Installed 5 products + Available dashed Appendix F GML polygon w/ hole)
//       3. gi_filtered_products.png  (--graphical-index-products S-101,S-102; clear diff vs scene 2)
//       4. gi_night_index.png        (--palette Night; dark panel mean luma < 60, 1280x800)

#include "s100/dataset.hpp"
#include "s100/security/trust_store.hpp"
#include "s100/security/verify.hpp"
#include "s100/sysdb.hpp"

#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>

#include <QCoreApplication>
#include <QImage>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStringList>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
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

fs::path src_root() {
#ifdef S100_SOURCE_DIR
  return fs::path(S100_SOURCE_DIR);
#else
  return fs::current_path();
#endif
}

std::string read_file(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

void write_file(const fs::path& p, const std::string& content) {
  fs::create_directories(p.parent_path());
  std::ofstream out(p, std::ios::binary);
  out << content;
}

std::string sign_bytes(const std::string& data) {
  const fs::path key_path = src_root() / "testdata/s101/signatures/keys/test_ds_TEST-ONLY.pem";
  std::string key_pem = read_file(key_path);
  BIO* bio = BIO_new_mem_buf(key_pem.data(), static_cast<int>(key_pem.size()));
  EVP_PKEY* pkey = PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr);
  BIO_free(bio);
  check(pkey != nullptr, "load test signing key");

  EVP_MD_CTX* ctx = EVP_MD_CTX_new();
  check(EVP_DigestSignInit(ctx, nullptr, EVP_sha384(), nullptr, pkey) == 1, "DigestSignInit");
  check(EVP_DigestSignUpdate(ctx, data.data(), data.size()) == 1, "DigestSignUpdate");
  std::size_t sig_len = 0;
  check(EVP_DigestSignFinal(ctx, nullptr, &sig_len) == 1, "DigestSignFinal len");
  std::vector<unsigned char> sig(sig_len);
  check(EVP_DigestSignFinal(ctx, sig.data(), &sig_len) == 1, "DigestSignFinal");
  EVP_MD_CTX_free(ctx);
  EVP_PKEY_free(pkey);

  std::string b64(((sig_len + 2) / 3) * 4, '\0');
  const int out_len = EVP_EncodeBlock(reinterpret_cast<unsigned char*>(b64.data()),
                                      sig.data(), static_cast<int>(sig_len));
  b64.resize(static_cast<std::size_t>(out_len));
  return b64;
}

std::string load_certs_xml() {
  const fs::path sign_path = src_root() / "testdata/s101/signatures/positive/CATALOG.SIGN";
  const std::string xml = read_file(sign_path);
  const auto a = xml.find("<S100SE:certificates>");
  const auto b = xml.find("</S100SE:certificates>");
  check(a != std::string::npos && b != std::string::npos, "find certificates xml");
  return xml.substr(a, (b - a) + std::strlen("</S100SE:certificates>"));
}

struct ExSetEntry {
  std::string product_name;
  std::string product_dir;
  std::string filename;
  fs::path src_file;
  int edition{1};
  int update{0};
  double west{0}, east{0}, south{0}, north{0};
  std::uint64_t min_scale{0};
  std::uint64_t max_scale{0};
};

void build_signed_exset(const fs::path& exset_root, const std::vector<ExSetEntry>& entries) {
  const std::string certs = load_certs_xml();
  std::ostringstream ds_xml;
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const auto& e = entries[i];
    const fs::path dst = exset_root / e.product_dir / e.filename;
    const std::string data = read_file(e.src_file);
    write_file(dst, data);
    const std::string sig = sign_bytes(data);
    ds_xml << "  <S100XC:datasetDiscoveryMetadata>\n"
           << "    <S100XC:S100_DatasetDiscoveryMetadata>\n"
           << "      <S100XC:fileName>file:/" << e.product_dir << "/" << e.filename << "</S100XC:fileName>\n"
           << "      <S100XC:purpose>newEdition</S100XC:purpose>\n"
           << "      <S100XC:editionNumber>" << e.edition << "</S100XC:editionNumber>\n"
           << "      <S100XC:updateNumber>" << e.update << "</S100XC:updateNumber>\n"
           << "      <S100XC:issueDate>2026-03-01</S100XC:issueDate>\n"
           << "      <S100XC:productSpecification>\n"
           << "        <S100XC:productIdentifier>" << e.product_name << "</S100XC:productIdentifier>\n"
           << "        <S100XC:version>2.0.0</S100XC:version>\n"
           << "      </S100XC:productSpecification>\n"
           << "      <S100XC:boundingBox>\n"
           << "        <S100XC:westBoundLongitude>" << e.west << "</S100XC:westBoundLongitude>\n"
           << "        <S100XC:eastBoundLongitude>" << e.east << "</S100XC:eastBoundLongitude>\n"
           << "        <S100XC:southBoundLatitude>" << e.south << "</S100XC:southBoundLatitude>\n"
           << "        <S100XC:northBoundLatitude>" << e.north << "</S100XC:northBoundLatitude>\n"
           << "      </S100XC:boundingBox>\n"
           << "      <S100XC:digitalSignatureReference>ECDSA-384-SHA2</S100XC:digitalSignatureReference>\n"
           << "      <S100XC:digitalSignatureValue>\n"
           << "        <S100SE:S100_SE_SignatureOnData dataStatus=\"unencrypted\" id=\"ds" << i
           << "\" certificateRef=\"urn:mrn:iho:99ZZ:90001\">" << sig
           << "</S100SE:S100_SE_SignatureOnData>\n"
           << "      </S100XC:digitalSignatureValue>\n"
           << "      <S100XC:dataCoverage>\n"
           << "        <S100XC:boundingPolygon><S100XC:polygon><gml:Polygon gml:id=\"p" << i
           << "\"><gml:exterior><gml:LinearRing><gml:posList>"
           << e.west << " " << e.south << " "
           << e.east << " " << e.south << " "
           << e.east << " " << e.north << " "
           << e.west << " " << e.north << " "
           << e.west << " " << e.south
           << "</gml:posList></gml:LinearRing></gml:exterior></gml:Polygon>"
           << "</S100XC:polygon></S100XC:boundingPolygon>\n";
    if (e.min_scale > 0) {
      ds_xml << "        <S100XC:minimumDisplayScale>" << e.min_scale << "</S100XC:minimumDisplayScale>\n";
    }
    if (e.product_name == "S-101" && e.max_scale > 0) {
      ds_xml << "        <S100XC:optimumDisplayScale>" << e.max_scale << "</S100XC:optimumDisplayScale>\n";
    } else if (e.max_scale > 0) {
      ds_xml << "        <S100XC:maximumDisplayScale>" << e.max_scale << "</S100XC:maximumDisplayScale>\n";
    }
    ds_xml << "      </S100XC:dataCoverage>\n"
           << "    </S100XC:S100_DatasetDiscoveryMetadata>\n"
           << "  </S100XC:datasetDiscoveryMetadata>\n";
  }

  std::ostringstream cat;
  cat << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
      << "<S100XC:S100_ExchangeCatalogue xmlns:S100XC=\"http://www.iho.int/s100/xc/5.2\" "
         "xmlns:S100SE=\"http://www.iho.int/s100/se/5.2\" "
         "xmlns:gex=\"http://standards.iso.org/iso/19115/-3/gex/1.0\" "
         "xmlns:gco=\"http://standards.iso.org/iso/19115/-3/gco/1.0\" xmlns:gml=\"http://www.opengis.net/gml/3.2\">\n"
      << "  <S100XC:identifier><S100XC:identifier>TEST-GI-EXSET</S100XC:identifier></S100XC:identifier>\n"
      << "  " << certs << "\n"
      << ds_xml.str()
      << "</S100XC:S100_ExchangeCatalogue>\n";
  const std::string cat_str = cat.str();
  write_file(exset_root / "CATALOG.XML", cat_str);

  const std::string cat_sig = sign_bytes(cat_str);
  std::ostringstream sign_xml;
  sign_xml << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
           << "<S100SE:StandaloneDigitalSignature xmlns:S100SE=\"http://www.iho.int/s100/se/5.2\">\n"
           << "  <S100SE:filename>CATALOG.XML</S100SE:filename>\n"
           << "  " << certs << "\n"
           << "  <S100SE:digitalSignature id=\"catalog\" certificateRef=\"urn:mrn:iho:99ZZ:90001\">" << cat_sig
           << "</S100SE:digitalSignature>\n"
           << "</S100SE:StandaloneDigitalSignature>\n";
  write_file(exset_root / "CATALOG.SIGN", sign_xml.str());
}

struct RunResult {
  int exit_code{-1};
  std::string stdout_str;
  std::string stderr_str;
};

RunResult run_viewer(const QString& viewer_bin, const QStringList& args) {
  QProcess proc;
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert("QT_QPA_PLATFORM", "offscreen");
  env.insert("QT_OPENGL", "software");
  proc.setProcessEnvironment(env);
  proc.start(viewer_bin, args);
  RunResult res;
  if (!proc.waitForFinished(60000)) {
    proc.kill();
    proc.waitForFinished(5000);
    return res;
  }
  res.exit_code = proc.exitCode();
  res.stdout_str = proc.readAllStandardOutput().toStdString();
  res.stderr_str = proc.readAllStandardError().toStdString();
  return res;
}

std::size_t diff_pixels_rect(const QImage& a, const QImage& b, int x0, int y0, int x1, int y1) {
  if (a.size() != b.size()) return 0;
  std::size_t diff = 0;
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      if (a.pixel(x, y) != b.pixel(x, y)) ++diff;
    }
  }
  return diff;
}

double mean_luma_rect(const QImage& img, int x0, int y0, int x1, int y1) {
  double sum = 0.0;
  std::size_t cnt = 0;
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      const QRgb c = img.pixel(x, y);
      sum += 0.2126 * qRed(c) + 0.7152 * qGreen(c) + 0.0722 * qBlue(c);
      ++cnt;
    }
  }
  return cnt ? (sum / static_cast<double>(cnt)) : 255.0;
}

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  if (argc < 2) {
    std::fprintf(stderr, "usage: %s <s100_viewer_path>\n", argv[0]);
    return 2;
  }
  const QString viewer_bin = QString::fromLocal8Bit(argv[1]);
  const fs::path root = src_root();
  const fs::path s101_cell = root / "testdata/s101/101AA00DS0003.000";
  const fs::path s102_file = root / "testdata/s102/synthetic_qbc_multigrid_vd_4326.h5";
  const fs::path s104_file = root / "testdata/s104/synthetic_waterlevel_4326.h5";
  const fs::path s111_file = root / "testdata/s111/synthetic_current_4326.h5";
  const fs::path sa_crt = root / "testdata/s101/signatures/keys/test_sa.crt";
  check(fs::exists(s101_cell), "s101 cell 3 exists");
  check(fs::exists(s102_file), "s102 fixture exists");
  check(fs::exists(s104_file), "s104 fixture exists");
  check(fs::exists(s111_file), "s111 fixture exists");
  check(fs::exists(sa_crt), "sa_crt exists");

  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const fs::path tmp = fs::temp_directory_path() / ("s100_viewer_gi_" + std::to_string(stamp));
  fs::remove_all(tmp);
  fs::create_directories(tmp);

  // Synthetic S-124 GML warning inside 101AA00DS0003 bbox (lon: [61.86..61.96], lat: [-32.60..-32.51]).
  const fs::path s124_gml = tmp / "124GI0001.gml";
  write_file(s124_gml, R"(<?xml version="1.0" encoding="UTF-8"?>
<S124:Dataset xmlns:S124="http://www.iho.int/S124/2.0"
              xmlns:gml="http://www.opengis.net/gml/3.2"
              productId="S-124">
  <S124:NavigationalWarning gml:id="NW-GI-01">
    <S124:title>Survey Area</S124:title>
    <S124:message>Hydrographic survey vessel operating.</S124:message>
    <S124:warningType>Coastal Navigational Warning</S124:warningType>
    <S124:producer>UKHO</S124:producer>
    <S124:series>NAVAREA IV</S124:series>
    <S124:publicationTime>2026-03-01T00:00:00Z</S124:publicationTime>
    <S124:receivedTime>2026-03-01T00:10:00Z</S124:receivedTime>
    <S124:geometry>
      <gml:Polygon srsName="EPSG:4326">
        <gml:exterior><gml:LinearRing>
          <gml:posList>-32.58 61.91 -32.58 61.95 -32.55 61.95 -32.55 61.91 -32.58 61.91</gml:posList>
        </gml:LinearRing></gml:exterior>
      </gml:Polygon>
    </S124:geometry>
  </S124:NavigationalWarning>
</S124:Dataset>
)");

  const fs::path exset_dir = tmp / "exset";
  build_signed_exset(
      exset_dir,
      {
          ExSetEntry{"S-101", "101", "101AA00DS0003.000", s101_cell, 9, 0,
                     61.86, 61.96, -32.60, -32.51, 90000, 22000},
          ExSetEntry{"S-102", "102", "102GI0001.h5", s102_file, 1, 0,
                     61.87, 61.92, -32.59, -32.55, 50000, 5000},
          ExSetEntry{"S-104", "104", "104GI0001.h5", s104_file, 1, 0,
                     61.88, 61.93, -32.56, -32.52, 50000, 5000},
          ExSetEntry{"S-111", "111", "111GI0001.h5", s111_file, 1, 0,
                     61.91, 61.95, -32.55, -32.515, 50000, 5000},
          ExSetEntry{"S-124", "124", "124GI0001.gml", s124_gml, 1, 0,
                     61.91, 61.95, -32.59, -32.555, 0, 0},
      });

  const fs::path db_dir = tmp / "sysdb";
  s100::LoadError err;
  s100::SystemDatabase db;
  check(db.open(db_dir, &err), "open sysdb");
  db.set_verify_trust(s100::security::TrustStore::for_tests(sa_crt));
  s100::security::VerifyOptions vopts;
  vopts.verify_time = std::chrono::system_clock::from_time_t(static_cast<std::time_t>(1768435200));
  db.set_verify_options(vopts);
  s100::SysdbImportResult imp;
  check(db.import_exchange_set(exset_dir, imp, &err) && imp.ok, "import 5-product exset");
  db.close();

  // External CATALOG.XML with:
  //   1. Duplicate of installed 101AA00DS0003.000 (must be deduplicated!)
  //   2. AvailableNotInstalled S-101 Appendix F GML boundingPolygon with interior hole
  //      (EPSG:4326 lat lon order: lat in [-32.595..-32.525], lon in [61.905..61.955])
  //   3. AvailableNotInstalled S-102 bbox fallback
  const fs::path ext_cat = tmp / "EXTERNAL_CATALOG.XML";
  write_file(ext_cat, R"(<?xml version="1.0" encoding="UTF-8"?>
<S100XC:S100_ExchangeCatalogue xmlns:S100XC="http://www.iho.int/s100/xc/5.2"
                               xmlns:gex="http://standards.iso.org/iso/19115/-3/gex/1.0"
                               xmlns:gco="http://standards.iso.org/iso/19115/-3/gco/1.0"
                               xmlns:gml="http://www.opengis.net/gml/3.2">
  <S100XC:datasetDiscoveryMetadata>
    <S100XC:S100_DatasetDiscoveryMetadata>
      <S100XC:fileName>file:/101/101AA00DS0003.000</S100XC:fileName>
      <S100XC:editionNumber>9</S100XC:editionNumber>
      <S100XC:productSpecification><S100XC:productIdentifier>S-101</S100XC:productIdentifier></S100XC:productSpecification>
      <gex:EX_GeographicBoundingBox>
        <gex:westBoundLongitude><gco:Decimal>61.86</gco:Decimal></gex:westBoundLongitude>
        <gex:eastBoundLongitude><gco:Decimal>61.96</gco:Decimal></gex:eastBoundLongitude>
        <gex:southBoundLatitude><gco:Decimal>-32.60</gco:Decimal></gex:southBoundLatitude>
        <gex:northBoundLatitude><gco:Decimal>-32.51</gco:Decimal></gex:northBoundLatitude>
      </gex:EX_GeographicBoundingBox>
    </S100XC:S100_DatasetDiscoveryMetadata>
  </S100XC:datasetDiscoveryMetadata>
  <S100XC:datasetDiscoveryMetadata>
    <S100XC:S100_DatasetDiscoveryMetadata>
      <S100XC:fileName>file:/101/101AVAIL_HOLE.000</S100XC:fileName>
      <S100XC:editionNumber>2</S100XC:editionNumber>
      <S100XC:updateNumber>1</S100XC:updateNumber>
      <S100XC:productSpecification><S100XC:productIdentifier>S-101</S100XC:productIdentifier></S100XC:productSpecification>
      <S100XC:dataCoverage>
        <S100XC:boundingPolygon>
          <gex:polygon>
            <gml:Polygon gml:id="availHole" srsName="http://www.opengis.net/def/crs/EPSG/0/4326">
              <gml:exterior><gml:LinearRing>
                <gml:posList>-32.595 61.905 -32.595 61.955 -32.525 61.955 -32.525 61.905 -32.595 61.905</gml:posList>
              </gml:LinearRing></gml:exterior>
              <gml:interior><gml:LinearRing>
                <gml:posList>-32.575 61.920 -32.575 61.940 -32.545 61.940 -32.545 61.920 -32.575 61.920</gml:posList>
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
      <S100XC:fileName>file:/102/102AVAIL_BOX.h5</S100XC:fileName>
      <S100XC:editionNumber>1</S100XC:editionNumber>
      <S100XC:productSpecification><S100XC:productIdentifier>S-102</S100XC:productIdentifier></S100XC:productSpecification>
      <gex:EX_GeographicBoundingBox>
        <gex:westBoundLongitude><gco:Decimal>61.875</gco:Decimal></gex:westBoundLongitude>
        <gex:eastBoundLongitude><gco:Decimal>61.905</gco:Decimal></gex:eastBoundLongitude>
        <gex:southBoundLatitude><gco:Decimal>-32.545</gco:Decimal></gex:southBoundLatitude>
        <gex:northBoundLatitude><gco:Decimal>-32.515</gco:Decimal></gex:northBoundLatitude>
      </gex:EX_GeographicBoundingBox>
    </S100XC:S100_DatasetDiscoveryMetadata>
  </S100XC:datasetDiscoveryMetadata>
</S100XC:S100_ExchangeCatalogue>
)");

  const QString db_arg = QString::fromStdString(db_dir.string());
  const QString cat_arg = QString::fromStdString(ext_cat.string());

  // 1. Strict CLI error checks (exit 2 + stderr).
  {
    const auto r = run_viewer(viewer_bin,
                              {"--sysdb", db_arg, "--graphical-index", "--graphical-index-products", "S-999"});
    check(r.exit_code == 2 && !r.stderr_str.empty(), "invalid --graphical-index-products exits 2 with stderr");
  }
  {
    const auto r = run_viewer(viewer_bin,
                              {"--sysdb", db_arg, "--graphical-index", "--graphical-index-catalog",
                               "/nonexistent/CATALOG.XML"});
    check(r.exit_code == 2 && !r.stderr_str.empty(), "missing --graphical-index-catalog exits 2 with stderr");
  }

  // 2. --dump-graphical-index deterministic stdout & exit 0.
  {
    const auto r1 = run_viewer(viewer_bin,
                               {"--sysdb", db_arg, "--graphical-index-catalog", cat_arg, "--dump-graphical-index"});
    const auto r2 = run_viewer(viewer_bin,
                               {"--sysdb", db_arg, "--graphical-index-catalog", cat_arg, "--dump-graphical-index"});
    check(r1.exit_code == 0, "--dump-graphical-index exits 0");
    check(r1.stdout_str == r2.stdout_str, "--dump-graphical-index is deterministic");
    check(r1.stdout_str.find("Graphical Index") != std::string::npos, "dump has header");
    check(r1.stdout_str.find("101AVAIL_HOLE") != std::string::npos, "dump includes AvailableNotInstalled polygon");
    check(r1.stdout_str.find("Polygon(1 ext, 1 holes)") != std::string::npos, "dump shows exterior + 1 hole");
    check(r1.stdout_str.find("102AVAIL_BOX") != std::string::npos, "dump includes AvailableNotInstalled bbox");
    check(r1.stdout_str.find("[Avail] S-101 101AA00DS0003") == std::string::npos,
          "installed 101AA00DS0003 is NOT duplicated as [Avail]");
  }

  // 3. Render 4 required 1280x800 scenes.
  fs::path out_dir = tmp / "shots";
  if (const char* env_out = std::getenv("S100_VIEWER_GRAPHICAL_INDEX_OUT_DIR"); env_out && *env_out) {
    out_dir = fs::path(env_out);
  }
  fs::create_directories(out_dir);

  const fs::path p1 = out_dir / "gi_default_off.png";
  const fs::path p2 = out_dir / "gi_all_products.png";
  const fs::path p3 = out_dir / "gi_filtered_products.png";
  const fs::path p4 = out_dir / "gi_night_index.png";

  {
    const auto r = run_viewer(viewer_bin,
                              {"--sysdb", db_arg, "--snapshot", QString::fromStdString(p1.string())});
    check(r.exit_code == 0 && fs::exists(p1), "scene 1 gi_default_off.png rendered");
  }
  {
    const auto r = run_viewer(viewer_bin,
                              {"--sysdb", db_arg, "--graphical-index",
                               "--graphical-index-catalog", cat_arg,
                               "--snapshot", QString::fromStdString(p2.string())});
    check(r.exit_code == 0 && fs::exists(p2), "scene 2 gi_all_products.png rendered");
  }
  {
    const auto r = run_viewer(viewer_bin,
                              {"--sysdb", db_arg, "--graphical-index",
                               "--graphical-index-products", "S-101,S-102",
                               "--graphical-index-catalog", cat_arg,
                               "--snapshot", QString::fromStdString(p3.string())});
    check(r.exit_code == 0 && fs::exists(p3), "scene 3 gi_filtered_products.png rendered");
  }
  {
    const auto r = run_viewer(viewer_bin,
                              {"--sysdb", db_arg, "--palette", "Night",
                               "--graphical-index", "--graphical-index-catalog", cat_arg,
                               "--snapshot", QString::fromStdString(p4.string())});
    check(r.exit_code == 0 && fs::exists(p4), "scene 4 gi_night_index.png rendered");
  }

  const QImage img1(QString::fromStdString(p1.string()));
  const QImage img2(QString::fromStdString(p2.string()));
  const QImage img3(QString::fromStdString(p3.string()));
  const QImage img4(QString::fromStdString(p4.string()));
  check(!img1.isNull() && img1.width() == 1280 && img1.height() == 800, "scene 1 is 1280x800");
  check(!img2.isNull() && img2.width() == 1280 && img2.height() == 800, "scene 2 is 1280x800");
  check(!img3.isNull() && img3.width() == 1280 && img3.height() == 800, "scene 3 is 1280x800");
  check(!img4.isNull() && img4.width() == 1280 && img4.height() == 800, "scene 4 is 1280x800");

  const std::size_t diff12_panel = diff_pixels_rect(img1, img2, 960, 40, 1278, 760);
  const std::size_t diff12_chart = diff_pixels_rect(img1, img2, 260, 40, 950, 760);
  const std::size_t diff23_panel = diff_pixels_rect(img2, img3, 960, 40, 1278, 760);
  const std::size_t diff23_chart = diff_pixels_rect(img2, img3, 260, 40, 950, 760);
  const double night_panel_luma = mean_luma_rect(img4, 965, 65, 1270, 660);

  std::printf("viewer_graphical_index: diff12_panel=%zu diff12_chart=%zu diff23_panel=%zu diff23_chart=%zu night_panel_luma=%.2f\n",
              diff12_panel, diff12_chart, diff23_panel, diff23_chart, night_panel_luma);
  if (night_panel_luma >= 60.0) {
    std::fprintf(stderr,
                 "DIAG night_panel_luma bands: y[50..150]=%.2f y[150..350]=%.2f y[350..660]=%.2f y[660..700]=%.2f "
                 "x[965..1065]=%.2f x[1065..1165]=%.2f x[1165..1270]=%.2f\n",
                 mean_luma_rect(img4, 965, 50, 1270, 150),
                 mean_luma_rect(img4, 965, 150, 1270, 350),
                 mean_luma_rect(img4, 965, 350, 1270, 660),
                 mean_luma_rect(img4, 965, 660, 1270, 700),
                 mean_luma_rect(img4, 965, 65, 1065, 660),
                 mean_luma_rect(img4, 1065, 65, 1165, 660),
                 mean_luma_rect(img4, 1165, 65, 1270, 660));
  }
  check(diff12_panel > 5000, "scene 2 panel differs from scene 1");
  check(diff12_chart > 500, "scene 2 chart overlay differs from scene 1");
  check(diff23_panel > 200, "scene 3 filtered panel differs from scene 2");
  check(diff23_chart > 200, "scene 3 filtered chart differs from scene 2");
  check(night_panel_luma < 60.0, "scene 4 Night panel mean luma < 60");

  std::error_code ec;
  fs::remove_all(tmp, ec);

  if (g_failures > 0) {
    std::fprintf(stderr, "viewer_graphical_index: %d FAILED\n", g_failures);
    return 1;
  }
  std::printf("viewer_graphical_index: ALL CHECKS PASSED\n");
  return 0;
}
