// Offscreen Qt6 Viewer CTest for IHO-S100-NAVWARN-MGMT (S-98 §12.13).
// Verifies:
//   - Strict CLI validation (exit code 2 + stderr on bad --navwarn-tag / --navwarn-sort / --navwarn-select)
//   - 4 required 1280x800 visual scenes exported when S100_VIEWER_NAVWARN_OUT_DIR is set:
//       1. navwarn_default_onchart.png
//       2. navwarn_filtered_and_list.png
//       3. navwarn_area_affected_highlight.png
//       4. navwarn_night_panel.png
//   - --dump-navwarn-list deterministic badges & sorting
//   - Clear pixel diffs across scenes & Night panel mean luminance < 60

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
    const std::string ver = (e.product_name == "S-124") ? "1.0.0" : "2.0.0";
    ds_xml << "  <S100XC:datasetDiscoveryMetadata>\n"
           << "    <S100XC:S100_DatasetDiscoveryMetadata>\n"
           << "      <S100XC:fileName>file:/" << e.product_dir << "/" << e.filename << "</S100XC:fileName>\n"
           << "      <S100XC:purpose>newEdition</S100XC:purpose>\n"
           << "      <S100XC:editionNumber>" << e.edition << "</S100XC:editionNumber>\n"
           << "      <S100XC:updateNumber>" << e.update << "</S100XC:updateNumber>\n"
           << "      <S100XC:productSpecification>\n"
           << "        <S100XC:productIdentifier>" << e.product_name << "</S100XC:productIdentifier>\n"
           << "        <S100XC:version>" << ver << "</S100XC:version>\n"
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
      << "  <S100XC:identifier><S100XC:identifier>TEST-NAVWARN-EXSET</S100XC:identifier></S100XC:identifier>\n"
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
  if (!proc.waitForFinished(60000)) {
    proc.kill();
    return {-1, "", "timeout"};
  }
  return {proc.exitCode(),
          proc.readAllStandardOutput().toStdString(),
          proc.readAllStandardError().toStdString()};
}

std::size_t diff_pixels_in_rect(const QImage& a, const QImage& b, int x0, int y0, int x1, int y1) {
  if (a.isNull() || b.isNull() || a.size() != b.size() || x1 > a.width() || y1 > a.height()) return 0;
  std::size_t diff = 0;
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      const QRgb ca = a.pixel(x, y);
      const QRgb cb = b.pixel(x, y);
      if (std::abs(qRed(ca) - qRed(cb)) + std::abs(qGreen(ca) - qGreen(cb)) +
              std::abs(qBlue(ca) - qBlue(cb)) > 12) {
        ++diff;
      }
    }
  }
  return diff;
}

double mean_luma_in_rect(const QImage& img, int x0, int y0, int x1, int y1) {
  if (img.isNull() || x1 > img.width() || y1 > img.height()) return 255.0;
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

} // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  if (argc < 2) {
    std::fprintf(stderr, "usage: %s <s100_viewer_path>\n", argv[0]);
    return 2;
  }
  const QString viewer_bin = QString::fromLocal8Bit(argv[1]);
  const fs::path root = src_root();
  const fs::path s101_cell = root / "testdata/s101/101AA00DS0003.000";
  const fs::path sa_crt = root / "testdata/s101/signatures/keys/test_sa.crt";
  check(fs::exists(s101_cell), "S-101 base cell exists");
  check(fs::exists(sa_crt), "test SA cert exists");

  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const fs::path tmp_root =
      fs::temp_directory_path() / ("s100_viewer_navwarn_" + std::to_string(stamp));
  std::error_code ec;
  fs::remove_all(tmp_root, ec);
  fs::create_directories(tmp_root);

  // Build synthetic S-124 GML inside 101AA00DS0003.000 bbox (lon 61.86..61.96, lat -32.60..-32.51).
  // Remember GML EPSG:4326 posList is (lat lon) pairs!
  const fs::path s124_path = tmp_root / "synth/124AA00_NAVWARN_MGMT.gml";
  write_file(s124_path, R"xml(<?xml version="1.0" encoding="UTF-8"?>
<S124:Dataset xmlns:S124="http://www.iho.int/S124/2.0"
              xmlns:gml="http://www.opengis.net/gml/3.2"
              productId="S-124">
  <S124:NavigationalWarning gml:id="NW-ACTIVE-01">
    <S124:title>Submerged Cable Operations</S124:title>
    <S124:message>Cable vessel active in southern sector.</S124:message>
    <S124:warningType>Coastal Navigational Warning</S124:warningType>
    <S124:producer>UKHO</S124:producer>
    <S124:series>NAVAREA VIII</S124:series>
    <S124:publicationTime>2026-06-15T08:00:00Z</S124:publicationTime>
    <S124:receivedTime>2026-06-15T08:10:00Z</S124:receivedTime>
    <S124:cancellationDate>2026-06-20T00:00:00Z</S124:cancellationDate>
    <S124:geometry>
      <gml:Polygon srsName="EPSG:4326">
        <gml:exterior><gml:LinearRing>
          <gml:posList>61.885 -32.575 61.905 -32.575 61.905 -32.555 61.885 -32.555 61.885 -32.575</gml:posList>
        </gml:LinearRing></gml:exterior>
      </gml:Polygon>
    </S124:geometry>
    <S124:NAVWARNAreaAffected>
      <gml:Polygon srsName="EPSG:4326">
        <gml:exterior><gml:LinearRing>
          <gml:posList>61.872 -32.588 61.928 -32.588 61.928 -32.532 61.872 -32.532 61.872 -32.588</gml:posList>
        </gml:LinearRing></gml:exterior>
      </gml:Polygon>
    </S124:NAVWARNAreaAffected>
  </S124:NavigationalWarning>
  <S124:NavigationalWarning gml:id="NW-OFFCHART-02">
    <S124:title>Dredging Barge Moored</S124:title>
    <S124:message>Dredging operations ongoing.</S124:message>
    <S124:warningType>Local Navigational Warning</S124:warningType>
    <S124:producer>PORTAUTH</S124:producer>
    <S124:series>LOCAL-01</S124:series>
    <S124:publicationTime>2026-06-10T06:00:00Z</S124:publicationTime>
    <S124:receivedTime>2026-06-10T06:15:00Z</S124:receivedTime>
    <S124:geometry>
      <gml:Polygon srsName="EPSG:4326">
        <gml:exterior><gml:LinearRing>
          <gml:posList>61.915 -32.550 61.945 -32.550 61.945 -32.522 61.915 -32.522 61.915 -32.550</gml:posList>
        </gml:LinearRing></gml:exterior>
      </gml:Polygon>
    </S124:geometry>
  </S124:NavigationalWarning>
  <S124:NavigationalWarning gml:id="NW-CANCELLED-03">
    <S124:title>Expired Gunnery Exercise</S124:title>
    <S124:message>Exercise concluded.</S124:message>
    <S124:warningType>NAVAREA Navigational Warning</S124:warningType>
    <S124:producer>SHOM</S124:producer>
    <S124:series>NAVAREA VIII</S124:series>
    <S124:publicationTime>2026-06-08T00:00:00Z</S124:publicationTime>
    <S124:receivedTime>2026-06-08T00:30:00Z</S124:receivedTime>
    <S124:cancellationDate>2026-06-14T00:00:00Z</S124:cancellationDate>
    <S124:geometry>
      <gml:Polygon srsName="EPSG:4326">
        <gml:exterior><gml:LinearRing>
          <gml:posList>61.920 -32.592 61.948 -32.592 61.948 -32.565 61.920 -32.565 61.920 -32.592</gml:posList>
        </gml:LinearRing></gml:exterior>
      </gml:Polygon>
    </S124:geometry>
  </S124:NavigationalWarning>
</S124:Dataset>
)xml");

  const fs::path exset_dir = tmp_root / "exset";
  build_signed_exset(
      exset_dir,
      {
          ExSetEntry{"S-101", "101", "101AA00DS0003.000", s101_cell, 9, 0,
                     61.85, 61.97, -32.61, -32.50, 180000, 22000},
          ExSetEntry{"S-124", "124", "124AA00_NAVWARN_MGMT.gml", s124_path, 1, 0,
                     61.86, 61.96, -32.60, -32.51, 500000, 1000},
      });

  const fs::path sysdb_dir = tmp_root / "sysdb";
  s100::SystemDatabase db;
  s100::LoadError dberr;
  check(db.open(sysdb_dir, &dberr), "open temp sysdb");
  db.set_verify_trust(s100::security::TrustStore::for_tests(sa_crt));
  s100::security::VerifyOptions vopts;
  vopts.verify_time = std::chrono::system_clock::from_time_t(static_cast<std::time_t>(1768435200));
  vopts.test_mode = true;
  db.set_verify_options(vopts);
  s100::SysdbImportResult rep;
  check(db.import_exchange_set(exset_dir, rep, &dberr), "import signed exchange set");
  check(rep.ok && db.index().size() == 2, "imported S-101 + S-124 into sysdb");

  // 1. Strict CLI negative validation (exit code 2 + stderr).
  {
    const auto r1 = run_viewer(viewer_bin, {"--navwarn-tag", "bad_no_equals"});
    check(r1.exit_code == 2 && !r1.stderr_str.empty(), "bad --navwarn-tag exits 2");
    const auto r2 = run_viewer(viewer_bin, {"--navwarn-tag", "NW-1=bogus"});
    check(r2.exit_code == 2 && !r2.stderr_str.empty(), "unknown --navwarn-tag value exits 2");
    const auto r3 = run_viewer(viewer_bin, {"--navwarn-sort", "bogus"});
    check(r3.exit_code == 2 && !r3.stderr_str.empty(), "unknown --navwarn-sort exits 2");
    const auto r4 = run_viewer(viewer_bin, {"--navwarn-select", ""});
    check(r4.exit_code == 2 && !r4.stderr_str.empty(), "empty --navwarn-select exits 2");
  }

  fs::path out_dir = tmp_root / "shots";
  if (const char* env_out = std::getenv("S100_VIEWER_NAVWARN_OUT_DIR"); env_out && *env_out) {
    out_dir = fs::path(env_out);
  }
  fs::create_directories(out_dir);

  const auto shot1 = out_dir / "navwarn_default_onchart.png";
  const auto shot2 = out_dir / "navwarn_filtered_and_list.png";
  const auto shot3 = out_dir / "navwarn_area_affected_highlight.png";
  const auto shot4 = out_dir / "navwarn_night_panel.png";
  const auto dump_path = tmp_root / "navwarn_list_dump.txt";

  const QStringList base_args = {
      "--sysdb", QString::fromStdString(sysdb_dir.string()),
      "--bbox", "61.86,-32.60,61.96,-32.51",
      "--view-scale", "45000",
      "--display-time", "2026-06-15T12:00:00Z",
  };

  // Scene 1: Default OnChart (panel hidden by default, auto-cancelled NW-CANCELLED-03 suppressed).
  {
    QStringList args = base_args;
    args << "--palette" << "Day"
         << "--snapshot" << QString::fromStdString(shot1.string());
    const auto r = run_viewer(viewer_bin, args);
    if (r.exit_code != 0) std::fprintf(stderr, "scene 1 rc=%d stderr=%s\n", r.exit_code, r.stderr_str.c_str());
    check(r.exit_code == 0, "scene 1 exit 0");
  }

  // Scene 2: NW-OFFCHART-02 classified off-chart + --navwarn-list panel + --dump-navwarn-list.
  {
    QStringList args = base_args;
    args << "--palette" << "Day"
         << "--navwarn-tag" << "NW-OFFCHART-02=off-chart"
         << "--navwarn-sort" << "type"
         << "--navwarn-list"
         << "--dump-navwarn-list" << QString::fromStdString(dump_path.string())
         << "--snapshot" << QString::fromStdString(shot2.string());
    const auto r = run_viewer(viewer_bin, args);
    check(r.exit_code == 0, "scene 2 exit 0");
  }

  // Scene 3: --navwarn-select NW-ACTIVE-01 highlights NAVWARNAreaAffected on canvas.
  {
    QStringList args = base_args;
    args << "--palette" << "Day"
         << "--navwarn-tag" << "NW-OFFCHART-02=off-chart"
         << "--navwarn-sort" << "type"
         << "--navwarn-list"
         << "--navwarn-select" << "NW-ACTIVE-01"
         << "--snapshot" << QString::fromStdString(shot3.string());
    const auto r = run_viewer(viewer_bin, args);
    check(r.exit_code == 0, "scene 3 exit 0");
  }

  // Scene 4: Night palette + --navwarn-list + --navwarn-select NW-ACTIVE-01.
  {
    QStringList args = base_args;
    args << "--palette" << "Night"
         << "--navwarn-tag" << "NW-OFFCHART-02=off-chart"
         << "--navwarn-sort" << "type"
         << "--navwarn-list"
         << "--navwarn-select" << "NW-ACTIVE-01"
         << "--snapshot" << QString::fromStdString(shot4.string());
    const auto r = run_viewer(viewer_bin, args);
    check(r.exit_code == 0, "scene 4 exit 0");
  }

  // Verify dumped NAVWARN list text.
  const std::string dump_txt = read_file(dump_path);
  check(dump_txt.find("NW-ACTIVE-01") != std::string::npos, "dump contains NW-ACTIVE-01");
  check(dump_txt.find("NW-OFFCHART-02") != std::string::npos, "dump contains NW-OFFCHART-02");
  check(dump_txt.find("NW-CANCELLED-03") != std::string::npos, "dump contains NW-CANCELLED-03");
  check(dump_txt.find("[ON CHART]") != std::string::npos, "dump contains [ON CHART]");
  check(dump_txt.find("[OFF CHART]") != std::string::npos, "dump contains [OFF CHART]");
  check(dump_txt.find("[CANCELLED]") != std::string::npos, "dump contains [CANCELLED]");
  check(dump_txt.find("[NEW]") != std::string::npos, "dump contains [NEW]");
  const auto pos_coastal = dump_txt.find("NW-ACTIVE-01");
  const auto pos_local = dump_txt.find("NW-OFFCHART-02");
  const auto pos_navarea = dump_txt.find("NW-CANCELLED-03");
  check(pos_coastal < pos_local && pos_local < pos_navarea,
        "dump respects --navwarn-sort type (Coastal < Local < NAVAREA)");

  // Verify images: dimensions 1280x800, pixel diffs, and Night panel luma < 60.
  QImage img1(QString::fromStdString(shot1.string()));
  QImage img2(QString::fromStdString(shot2.string()));
  QImage img3(QString::fromStdString(shot3.string()));
  QImage img4(QString::fromStdString(shot4.string()));
  check(!img1.isNull() && img1.width() == 1280 && img1.height() == 800, "scene 1 is 1280x800");
  check(!img2.isNull() && img2.width() == 1280 && img2.height() == 800, "scene 2 is 1280x800");
  check(!img3.isNull() && img3.width() == 1280 && img3.height() == 800, "scene 3 is 1280x800");
  check(!img4.isNull() && img4.width() == 1280 && img4.height() == 800, "scene 4 is 1280x800");

  const std::size_t diff_1_2 = diff_pixels_in_rect(img1, img2, 0, 80, 1280, 760);
  check(diff_1_2 > 5000, "scene 2 differs clearly from scene 1 (off-chart suppression + panel)");

  const std::size_t diff_2_3_map = diff_pixels_in_rect(img2, img3, 0, 80, 920, 760);
  check(diff_2_3_map > 500, "scene 3 differs clearly from scene 2 on map canvas (NAVWARNAreaAffected highlight)");

  // Night panel region (right-hand 320px strip, excluding toolbar & status bar).
  const double night_panel_luma = mean_luma_in_rect(img4, 970, 100, 1270, 740);
  std::printf("viewer_navwarn_mgmt: diff_1_2=%zu diff_2_3_map=%zu night_panel_luma=%.2f\n",
              diff_1_2, diff_2_3_map, night_panel_luma);
  check(night_panel_luma < 60.0, "Night NAVWARN panel mean luma < 60");

  if (g_failures > 0) {
    std::fprintf(stderr, "viewer_navwarn_mgmt: %d failure(s)\n", g_failures);
    return 1;
  }
  std::printf("viewer_navwarn_mgmt: ALL PASSED\n");
  return 0;
}
