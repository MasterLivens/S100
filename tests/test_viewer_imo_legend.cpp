// Offscreen Qt6 Viewer CTest for IHO-S100-IMO-LEGEND (S-98 §12.10 & §12.11).
// Verifies:
//   - Strict CLI validation (exit code 2 + stderr on bad --legend-pos or missing args)
//   - --dump-legend deterministic 12 mandatory §12.11 fields & compact vs --legend-expand diff
//   - 4 required 1280x800 visual scenes exported when S100_VIEWER_IMO_LEGEND_OUT_DIR is set:
//       1. imo_large_scale_legend.png      (large scale > 1:80,000, SCALEB10 + NORTHAR1 + Legend)
//       2. imo_small_scale_graticule.png   (small scale <= 1:80,000, SCALEB11 + NORTHAR1 + graticule)
//       3. imo_legend_expanded_wla.png     (expanded Legend + active WLA/ESC + S-102/S-104 VD)
//       4. imo_night_palette.png           (Night palette + IMO elements + graticule + Legend; panel luma < 60)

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
           << "      <S100XC:issueDate>2026-01-15</S100XC:issueDate>\n"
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
      << "  <S100XC:identifier><S100XC:identifier>TEST-IMO-LEGEND-EXSET</S100XC:identifier></S100XC:identifier>\n"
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
  const fs::path sa_crt = root / "testdata/s101/signatures/keys/test_sa.crt";
  check(fs::exists(s101_cell), "s101 fixture exists");
  check(fs::exists(s102_file), "s102 fixture exists");
  check(fs::exists(s104_file), "s104 fixture exists");
  check(fs::exists(sa_crt), "sa_crt exists");

  // Discover S-104 frame timestamp dynamically
  std::string wla_time = "2026-01-01T00:00:00Z";
  {
    s100::Dataset ds104;
    s100::LoadError err;
    if (s100::open_dataset(s104_file, ds104, &err) && ds104.water_level &&
        !ds104.water_level->frames.empty()) {
      wla_time = ds104.water_level->frames.front().time_iso;
    }
  }

  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const fs::path tmp = fs::temp_directory_path() / ("s100_viewer_imo_legend_" + std::to_string(stamp));
  fs::remove_all(tmp);
  fs::create_directories(tmp);

  const fs::path exset_dir = tmp / "exset";
  // Register S-101, S-102, S-104 overlapping around 101AA00DS0003.000 (lon 61.86..61.96, lat -32.60..-32.51)
  build_signed_exset(
      exset_dir,
      {
          ExSetEntry{"S-101", "101", "101AA00DS0003.000", s101_cell, 9, 0,
                     61.86, 61.96, -32.60, -32.51, 0, 0},
          ExSetEntry{"S-102", "102", "102IMO0001.h5", s102_file, 1, 0,
                     61.86, 61.96, -32.60, -32.51, 500000, 1000},
          ExSetEntry{"S-104", "104", "104IMO0001.h5", s104_file, 1, 0,
                     61.86, 61.96, -32.60, -32.51, 500000, 1000},
      });

  const fs::path db_dir = tmp / "sysdb";
  s100::LoadError err;
  s100::SystemDatabase db;
  check(db.open(db_dir, &err), "open sysdb");
  db.set_verify_trust(s100::security::TrustStore::for_tests(sa_crt));
  s100::security::VerifyOptions vopts;
  vopts.verify_time = std::chrono::system_clock::from_time_t(static_cast<std::time_t>(1768435200));
  vopts.test_mode = true;
  db.set_verify_options(vopts);
  s100::SysdbImportResult rep;
  check(db.import_exchange_set(exset_dir, rep, &err) && rep.ok, "import signed exset");
  check(db.index().size() == 3, "sysdb has 3 datasets");

  const QStringList base_args = {
      QStringLiteral("--sysdb"), QString::fromStdString(db_dir.string()),
      QStringLiteral("--bbox"), QStringLiteral("61.86,-32.60,61.96,-32.51"),
  };

  // 1. Strict CLI validation -> exit code 2 + stderr
  {
    const auto r1 = run_viewer(viewer_bin, base_args + QStringList{"--legend-pos", "not_a_coord"});
    check(r1.exit_code == 2 && !r1.stderr_str.empty(), "bad --legend-pos exits 2 with stderr");
    const auto r2 = run_viewer(viewer_bin, base_args + QStringList{"--legend-pos", "95.0,61.91"});
    check(r2.exit_code == 2 && !r2.stderr_str.empty(), "out-of-range lat --legend-pos exits 2");
    const auto r3 = run_viewer(viewer_bin, base_args + QStringList{"--legend-pos"});
    check(r3.exit_code == 2 && !r3.stderr_str.empty(), "missing --legend-pos value exits 2");
    const auto r4 = run_viewer(viewer_bin, base_args + QStringList{"--dump-legend"});
    check(r4.exit_code == 2 && !r4.stderr_str.empty(), "missing --dump-legend value exits 2");
  }

  fs::path out_dir = tmp / "shots";
  if (const char* env_dir = std::getenv("S100_VIEWER_IMO_LEGEND_OUT_DIR");
      env_dir && env_dir[0] != '\0') {
    out_dir = fs::path(env_dir);
  }
  fs::create_directories(out_dir);

  const fs::path shot1 = out_dir / "imo_large_scale_legend.png";
  const fs::path shot2 = out_dir / "imo_small_scale_graticule.png";
  const fs::path shot3 = out_dir / "imo_legend_expanded_wla.png";
  const fs::path shot4 = out_dir / "imo_night_palette.png";
  const fs::path dump_compact = tmp / "legend_compact.txt";
  const fs::path dump_expanded = tmp / "legend_expanded.txt";

  // Scene 1: Large scale (> 1:80,000 -> 1:25,000) with --imo-elements --legend + compact dump
  {
    QStringList args = base_args;
    args << "--view-scale" << "25000"
         << "--imo-elements" << "--legend"
         << "--legend-pos" << "-32.555,61.91"
         << "--dump-legend" << QString::fromStdString(dump_compact.string())
         << "--snapshot" << QString::fromStdString(shot1.string());
    const auto r = run_viewer(viewer_bin, args);
    check(r.exit_code == 0, "scene 1 exit 0");
  }

  // Scene 2: Small scale (<= 1:80,000 -> 1:150,000) with --imo-elements --graticule (no legend panel)
  {
    QStringList args = base_args;
    args << "--view-scale" << "150000"
         << "--imo-elements" << "--graticule"
         << "--snapshot" << QString::fromStdString(shot2.string());
    const auto r = run_viewer(viewer_bin, args);
    check(r.exit_code == 0, "scene 2 exit 0");
  }

  // Scene 3: Expanded Legend + active WLA/ESC + S-102/S-104 vertical datum
  {
    QStringList args = base_args;
    args << "--view-scale" << "25000"
         << "--imo-elements" << "--legend" << "--legend-expand"
         << "--legend-pos" << "-32.555,61.91"
         << "--wla-time" << QString::fromStdString(wla_time)
         << "--safety-contour" << "12"
         << "--dump-legend" << QString::fromStdString(dump_expanded.string())
         << "--snapshot" << QString::fromStdString(shot3.string());
    const auto r = run_viewer(viewer_bin, args);
    check(r.exit_code == 0, "scene 3 exit 0");
  }

  // Scene 4: Night palette with --imo-elements --graticule --legend
  {
    QStringList args = base_args;
    args << "--view-scale" << "25000"
         << "--palette" << "Night"
         << "--imo-elements" << "--graticule" << "--legend"
         << "--legend-pos" << "-32.555,61.91"
         << "--snapshot" << QString::fromStdString(shot4.string());
    const auto r = run_viewer(viewer_bin, args);
    check(r.exit_code == 0, "scene 4 exit 0");
  }

  // Verify --dump-legend compact vs expanded
  {
    const std::string lc = read_file(dump_compact);
    const std::string le = read_file(dump_expanded);
    check(lc.find("Depth Units: metres") != std::string::npos, "compact has Depth Units");
    check(lc.find("Height Units: metres") != std::string::npos, "compact has Height Units");
    check(lc.find("Display Scale:") != std::string::npos, "compact has Display Scale");
    check(lc.find("Bathymetric Quality (CATZOC):") != std::string::npos, "compact has CATZOC");
    check(lc.find("Non-Bathymetric Quality:") != std::string::npos, "compact has Non-Bathy Quality");
    check(lc.find("Vertical Datum:") != std::string::npos, "compact has Vertical Datum");
    check(lc.find("Horizontal Datum: WGS84") != std::string::npos, "compact has WGS84");
    check(lc.find("Safety Depth:") != std::string::npos, "compact has Safety Depth");
    check(lc.find("Safety Contour:") != std::string::npos, "compact has Safety Contour");
    check(lc.find("WLA Method:") != std::string::npos, "compact has WLA");
    check(lc.find("Magnetic Variation:") != std::string::npos, "compact has Magnetic Variation");
    check(lc.find("Projection:") != std::string::npos, "compact has Projection");
    check(lc.find("101AA00DS0003.000") != std::string::npos, "compact has ENC dataset name");
    check(lc.find("Non-ENC Products:") == std::string::npos, "compact omits Non-ENC Products");
    check(le.find("Non-ENC Products:") != std::string::npos, "expanded includes Non-ENC Products");
    check(le.find("102IMO0001") != std::string::npos, "expanded includes S-102 dataset");
    check(le.find("104IMO0001") != std::string::npos, "expanded includes S-104 dataset");
    check(le.find("Option 1") != std::string::npos, "expanded includes active WLA Option 1");
  }

  // Verify screenshots dimensions, diffs, and Night panel luminance
  QImage im1(QString::fromStdString(shot1.string()));
  QImage im2(QString::fromStdString(shot2.string()));
  QImage im3(QString::fromStdString(shot3.string()));
  QImage im4(QString::fromStdString(shot4.string()));
  check(!im1.isNull() && im1.width() == 1280 && im1.height() == 800, "scene 1 is 1280x800");
  check(!im2.isNull() && im2.width() == 1280 && im2.height() == 800, "scene 2 is 1280x800");
  check(!im3.isNull() && im3.width() == 1280 && im3.height() == 800, "scene 3 is 1280x800");
  check(!im4.isNull() && im4.width() == 1280 && im4.height() == 800, "scene 4 is 1280x800");

  // Clear pixel diff between Scene 1 (large scale + Legend) and Scene 2 (small scale + graticule)
  const std::size_t diff12 = diff_pixels_in_rect(im1, im2, 0, 80, 1280, 760);
  check(diff12 > 5000, "clear pixel diff between scene 1 and scene 2");

  // Clear pixel diff inside right Legend panel between Scene 1 (compact) and Scene 3 (expanded)
  const std::size_t diff13_panel = diff_pixels_in_rect(im1, im3, 960, 80, 1270, 760);
  check(diff13_panel > 500, "clear pixel diff in Legend panel between compact and expanded");

  // Night Legend panel mean luminance < 60 (right 320px panel)
  const double night_luma = mean_luma_in_rect(im4, 965, 85, 1275, 760);
  std::printf("viewer_imo_legend: diff12=%zu diff13_panel=%zu night_panel_luma=%.2f\n",
              diff12, diff13_panel, night_luma);
  check(night_luma < 60.0, "Night Legend panel mean luminance < 60");

  fs::remove_all(tmp);

  if (g_failures > 0) {
    std::fprintf(stderr, "viewer_imo_legend: %d failure(s)\n", g_failures);
    return 1;
  }
  std::printf("viewer_imo_legend: ALL CHECKS PASSED\n");
  return 0;
}
