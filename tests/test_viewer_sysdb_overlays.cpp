#include "s100/dataset.hpp"
#include "s100/security/trust_store.hpp"
#include "s100/security/verify.hpp"
#include "s100/sysdb.hpp"

#include <QApplication>
#include <QImage>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

#include <openssl/evp.h>
#include <openssl/pem.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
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

fs::path src_root() {
  if (const char* env = std::getenv("S100_TESTDATA"); env && *env) {
    fs::path p(env);
    if (p.filename() == "s101") p = p.parent_path();
    if (p.filename() == "testdata") p = p.parent_path();
    return p;
  }
  return fs::path(__FILE__).parent_path().parent_path();
}

std::string read_file(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  CHECK(in.good());
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

void write_file(const fs::path& p, const std::string& data) {
  fs::create_directories(p.parent_path());
  std::ofstream out(p, std::ios::binary);
  CHECK(out.good());
  out.write(data.data(), static_cast<std::streamsize>(data.size()));
  CHECK(out.good());
}

std::string base64_encode(const unsigned char* data, std::size_t len) {
  static const char kTbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  out.reserve(((len + 2) / 3) * 4);
  for (std::size_t i = 0; i < len; i += 3) {
    const unsigned b0 = data[i];
    const unsigned b1 = (i + 1 < len) ? data[i + 1] : 0;
    const unsigned b2 = (i + 2 < len) ? data[i + 2] : 0;
    out.push_back(kTbl[(b0 >> 2) & 0x3F]);
    out.push_back(kTbl[((b0 & 0x03) << 4) | ((b1 >> 4) & 0x0F)]);
    out.push_back((i + 1 < len) ? kTbl[((b1 & 0x0F) << 2) | ((b2 >> 6) & 0x03)] : '=');
    out.push_back((i + 2 < len) ? kTbl[b2 & 0x3F] : '=');
  }
  return out;
}

std::string sign_bytes(const std::string& data) {
  const fs::path key_path = src_root() / "testdata/s101/signatures/keys/test_ds_TEST-ONLY.pem";
  const std::string pem = read_file(key_path);
  BIO* bio = BIO_new_mem_buf(pem.data(), static_cast<int>(pem.size()));
  CHECK(bio != nullptr);
  EVP_PKEY* pkey = PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr);
  BIO_free(bio);
  CHECK(pkey != nullptr);
  EVP_MD_CTX* ctx = EVP_MD_CTX_new();
  CHECK(ctx != nullptr);
  CHECK(EVP_DigestSignInit(ctx, nullptr, EVP_sha384(), nullptr, pkey) == 1);
  CHECK(EVP_DigestSignUpdate(ctx, data.data(), data.size()) == 1);
  std::size_t sig_len = 0;
  CHECK(EVP_DigestSignFinal(ctx, nullptr, &sig_len) == 1);
  std::vector<unsigned char> sig(sig_len);
  CHECK(EVP_DigestSignFinal(ctx, sig.data(), &sig_len) == 1);
  EVP_MD_CTX_free(ctx);
  EVP_PKEY_free(pkey);
  return base64_encode(sig.data(), sig_len);
}

std::string certificates_block() {
  const fs::path sign_path = src_root() / "testdata/s101/signatures/positive/CATALOG.SIGN";
  const std::string sign = read_file(sign_path);
  const std::size_t p0 = sign.find("<S100SE:certificates>");
  const std::size_t p1 = sign.find("</S100SE:certificates>");
  CHECK(p0 != std::string::npos && p1 != std::string::npos);
  return sign.substr(p0, (p1 - p0) + std::string("</S100SE:certificates>").size());
}

s100::security::TrustStore test_trust() {
  return s100::security::TrustStore::for_tests(src_root() / "testdata/s101/signatures/keys/test_sa.crt");
}

s100::security::VerifyOptions test_verify_options() {
  s100::security::VerifyOptions opts;
  opts.verify_time = std::chrono::system_clock::from_time_t(static_cast<std::time_t>(1768435200));
  opts.test_mode = true;
  return opts;
}

struct EntrySpec {
  std::string product_id;  // "S-101", "S-102", "S-104", "S-111", "S-124"
  std::string subdir;      // "101", "102", "104", "111", "124"
  std::string filename;
  fs::path src_file;
  int edition{1};
  std::uint64_t opt_scale{0};
  std::uint64_t min_scale{0};
  std::uint64_t max_scale{0};
  s100::Bounds bounds{};
};

void build_signed_exset(const fs::path& exset_dir, const std::vector<EntrySpec>& entries) {
  std::error_code ec;
  fs::remove_all(exset_dir, ec);
  fs::create_directories(exset_dir);
  const std::string certs = certificates_block();

  std::ostringstream xml;
  xml << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
      << "<S100XC:S100_ExchangeCatalogue "
      << "xmlns:S100XC=\"http://www.iho.int/s100/xc/5.2\" "
      << "xmlns:S100SE=\"http://www.iho.int/s100/se/5.2\" "
      << "xmlns:gml=\"http://www.opengis.net/gml/3.2\">\n"
      << "  <S100XC:identifier>\n"
      << "    <S100XC:identifier>test:viewer_sysdb_overlays</S100XC:identifier>\n"
      << "    <S100XC:dateTime>2026-01-15T00:00:00Z</S100XC:dateTime>\n"
      << "  </S100XC:identifier>\n"
      << "  " << certs << "\n";

  for (std::size_t i = 0; i < entries.size(); ++i) {
    const auto& e = entries[i];
    const fs::path rel = fs::path(e.subdir) / e.filename;
    const fs::path dst = exset_dir / rel;
    fs::create_directories(dst.parent_path());
    fs::copy_file(e.src_file, dst, fs::copy_options::overwrite_existing);
    const std::string data = read_file(dst);
    const std::string sig_b64 = sign_bytes(data);

    xml << "  <S100XC:datasetDiscoveryMetadata>\n"
        << "    <S100XC:S100_DatasetDiscoveryMetadata>\n"
        << "      <S100XC:fileName>file:/" << rel.generic_string() << "</S100XC:fileName>\n"
        << "      <S100XC:purpose>newEdition</S100XC:purpose>\n"
        << "      <S100XC:editionNumber>" << e.edition << "</S100XC:editionNumber>\n"
        << "      <S100XC:updateNumber>0</S100XC:updateNumber>\n"
        << "      <S100XC:productSpecification>\n"
        << "        <S100XC:productIdentifier>" << e.product_id << "</S100XC:productIdentifier>\n"
        << "        <S100XC:version>2.0.0</S100XC:version>\n"
        << "      </S100XC:productSpecification>\n"
        << "      <S100XC:boundingBox>\n"
        << "        <S100XC:westBoundLongitude>" << e.bounds.west << "</S100XC:westBoundLongitude>\n"
        << "        <S100XC:eastBoundLongitude>" << e.bounds.east << "</S100XC:eastBoundLongitude>\n"
        << "        <S100XC:southBoundLatitude>" << e.bounds.south << "</S100XC:southBoundLatitude>\n"
        << "        <S100XC:northBoundLatitude>" << e.bounds.north << "</S100XC:northBoundLatitude>\n"
        << "      </S100XC:boundingBox>\n"
        << "      <S100XC:dataCoverage>\n"
        << "        <S100XC:boundingPolygon><S100XC:polygon><gml:Polygon gml:id=\"p" << i
        << "\"><gml:exterior><gml:LinearRing><gml:posList>"
        << e.bounds.west << " " << e.bounds.south << " "
        << e.bounds.east << " " << e.bounds.south << " "
        << e.bounds.east << " " << e.bounds.north << " "
        << e.bounds.west << " " << e.bounds.north << " "
        << e.bounds.west << " " << e.bounds.south
        << "</gml:posList></gml:LinearRing></gml:exterior></gml:Polygon>"
        << "</S100XC:polygon></S100XC:boundingPolygon>\n";
    if (e.opt_scale > 0) {
      xml << "        <S100XC:optimumDisplayScale>" << e.opt_scale << "</S100XC:optimumDisplayScale>\n";
    }
    if (e.min_scale > 0) {
      xml << "        <S100XC:minimumDisplayScale>" << e.min_scale << "</S100XC:minimumDisplayScale>\n";
    }
    if (e.max_scale > 0) {
      xml << "        <S100XC:maximumDisplayScale>" << e.max_scale << "</S100XC:maximumDisplayScale>\n";
    }
    xml << "      </S100XC:dataCoverage>\n"
        << "      <S100XC:digitalSignatureReference>ECDSA-384-SHA2</S100XC:digitalSignatureReference>\n"
        << "      <S100XC:digitalSignatureValue>\n"
        << "        <S100SE:S100_SE_SignatureOnData dataStatus=\"unencrypted\" id=\"sig" << i
        << "\" certificateRef=\"urn:mrn:iho:99ZZ:90001\">" << sig_b64 << "</S100SE:S100_SE_SignatureOnData>\n"
        << "      </S100XC:digitalSignatureValue>\n"
        << "    </S100XC:S100_DatasetDiscoveryMetadata>\n"
        << "  </S100XC:datasetDiscoveryMetadata>\n";
  }

  xml << "</S100XC:S100_ExchangeCatalogue>\n";

  const std::string cat_xml = xml.str();
  write_file(exset_dir / "CATALOG.XML", cat_xml);

  const std::string cat_sig_b64 = sign_bytes(cat_xml);
  std::ostringstream sign;
  sign << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
       << "<S100SE:StandaloneDigitalSignature xmlns:S100SE=\"http://www.iho.int/s100/se/5.2\">\n"
       << "  <S100SE:filename>CATALOG.XML</S100SE:filename>\n"
       << "  " << certs << "\n"
       << "  <S100SE:digitalSignature id=\"catalog\" certificateRef=\"urn:mrn:iho:99ZZ:90001\">"
       << cat_sig_b64 << "</S100SE:digitalSignature>\n"
       << "</S100SE:StandaloneDigitalSignature>\n";
  write_file(exset_dir / "CATALOG.SIGN", sign.str());
}

void install_sysdb(const fs::path& exset_dir, const fs::path& db_dir,
                   const std::vector<EntrySpec>& entries) {
  build_signed_exset(exset_dir, entries);
  std::error_code ec;
  fs::remove_all(db_dir, ec);
  s100::SystemDatabase db;
  s100::LoadError err;
  CHECK(db.open(db_dir, &err));
  db.set_verify_trust(test_trust());
  db.set_verify_options(test_verify_options());
  s100::SysdbImportResult imp;
  if (!db.import_exchange_set(exset_dir, imp, &err) || !imp.ok) {
    std::fprintf(stderr, "import failed: %s\n", err.message.c_str());
    std::exit(1);
  }
  CHECK(db.index().size() == entries.size());
}

int run_viewer_raw(const QString& viewer_bin, const QStringList& args, QString* stderr_out = nullptr) {
  QProcess proc;
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert("QT_QPA_PLATFORM", "offscreen");
  proc.setProcessEnvironment(env);
  proc.start(viewer_bin, args);
  CHECK(proc.waitForStarted(15000));
  CHECK(proc.waitForFinished(60000));
  CHECK(proc.exitStatus() == QProcess::NormalExit);
  if (stderr_out) *stderr_out = QString::fromUtf8(proc.readAllStandardError());
  return proc.exitCode();
}

QImage run_snapshot(const QString& viewer_bin, const QStringList& args, const fs::path& out_png) {
  QStringList full = args;
  full << "--snapshot" << QString::fromStdString(out_png.string());
  QString err;
  const int code = run_viewer_raw(viewer_bin, full, &err);
  if (code != 0) {
    std::fprintf(stderr, "viewer failed (exit %d): %s\n", code, err.toUtf8().constData());
  }
  CHECK(code == 0);
  QImage img(QString::fromStdString(out_png.string()));
  CHECK(!img.isNull());
  return img.convertToFormat(QImage::Format_ARGB32);
}

std::size_t diff_pixels(const QImage& a, const QImage& b, int y_start = 48) {
  CHECK(a.size() == b.size());
  std::size_t diff = 0;
  for (int y = y_start; y < a.height(); ++y) {
    const auto* pa = reinterpret_cast<const QRgb*>(a.constScanLine(y));
    const auto* pb = reinterpret_cast<const QRgb*>(b.constScanLine(y));
    for (int x = 0; x < a.width(); ++x) {
      if (pa[x] != pb[x]) ++diff;
    }
  }
  return diff;
}

void maybe_export(const fs::path& src_png, const std::string& filename) {
  const char* dir = std::getenv("S100_VIEWER_SYSDB_OVERLAYS_OUT_DIR");
  if (!dir || !*dir) return;
  const fs::path out_dir(dir);
  fs::create_directories(out_dir);
  fs::copy_file(src_png, out_dir / filename, fs::copy_options::overwrite_existing);
}

}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  CHECK(argc >= 2);
  const QString viewer_bin = QString::fromLocal8Bit(argv[1]);

  const fs::path tmp_root = fs::temp_directory_path() / "s100_viewer_sysdb_overlays_test";
  std::error_code ec;
  fs::remove_all(tmp_root, ec);
  fs::create_directories(tmp_root);

  // --- SysDB A: S-101 DS0003 + synthetic S-124 overlapping DS0003 (min=100000, max=15000) ---
  const fs::path cell3 = src_root() / "testdata/s101/101AA00DS0003.000";
  s100::Dataset ds3;
  s100::LoadError lerr;
  CHECK(s100::open_dataset(cell3, ds3, &lerr));
  const s100::Bounds b3 = ds3.bounds();

  const fs::path s124_ds3 = tmp_root / "124AA00DS0003.gml";
  write_file(s124_ds3, R"(<?xml version="1.0" encoding="UTF-8"?>
<S124:Dataset xmlns:S124="http://www.iho.int/S124/2.0"
              xmlns:gml="http://www.opengis.net/gml/3.2"
              productId="S-124">
  <S124:NavigationalWarning gml:id="NW.DS3.1">
    <S124:title>Hazard Point DS0003</S124:title>
    <S124:message>Submerged obstruction</S124:message>
    <S124:timeISO>2026-01-15T00:00:00Z</S124:timeISO>
    <S124:geometry>
      <gml:Point gml:id="NW.DS3.1.pt" srsName="EPSG:4326">
        <gml:pos>61.91 -32.555</gml:pos>
      </gml:Point>
    </S124:geometry>
  </S124:NavigationalWarning>
  <S124:NavigationalWarning gml:id="NW.DS3.2">
    <S124:title>Exclusion Zone DS0003</S124:title>
    <S124:message>Restricted area</S124:message>
    <S124:timeISO>2026-01-15T00:00:00Z</S124:timeISO>
    <S124:geometry>
      <gml:Polygon gml:id="NW.DS3.2.poly" srsName="EPSG:4326">
        <gml:exterior>
          <gml:LinearRing>
            <gml:posList>61.88 -32.58 61.94 -32.58 61.94 -32.53 61.88 -32.53 61.88 -32.58</gml:posList>
          </gml:LinearRing>
        </gml:exterior>
      </gml:Polygon>
    </S124:geometry>
  </S124:NavigationalWarning>
</S124:Dataset>
)");

  const fs::path db_a = tmp_root / "sysdb_a";
  install_sysdb(tmp_root / "exset_a", db_a, {
      {"S-101", "101", "101AA00DS0003.000", cell3, ds3.edition_number, 22000, 180000, 12000, b3},
      {"S-124", "124", "124AA00DS0003.gml", s124_ds3, 1, 50000, 100000, 15000,
       s100::Bounds{61.88, -32.58, 61.94, -32.53}},
  });

  const QString db_a_str = QString::fromStdString(db_a.string());
  const QString bbox_ds3 = "61.86,-32.60,61.96,-32.51";

  // 4 required scenes
  const fs::path png_all_on = tmp_root / "overlays_all_on.png";
  const fs::path png_all_off = tmp_root / "overlays_all_off.png";
  const fs::path png_scale_filtered = tmp_root / "overlays_scale_filtered.png";
  const fs::path png_scale_filtered_off = tmp_root / "overlays_scale_filtered_off.png";
  const fs::path png_night = tmp_root / "overlays_night_palette.png";
  const fs::path png_night_off = tmp_root / "overlays_night_off.png";

  const QImage img_all_on = run_snapshot(
      viewer_bin, {"--sysdb", db_a_str, "--bbox", bbox_ds3, "--view-scale", "22000"}, png_all_on);
  const QImage img_all_off = run_snapshot(
      viewer_bin,
      {"--sysdb", db_a_str, "--bbox", bbox_ds3, "--view-scale", "22000", "--overlays-off", "all"},
      png_all_off);
  const QImage img_scale_filt = run_snapshot(
      viewer_bin, {"--sysdb", db_a_str, "--bbox", bbox_ds3, "--view-scale", "150000"},
      png_scale_filtered);
  const QImage img_scale_filt_off = run_snapshot(
      viewer_bin,
      {"--sysdb", db_a_str, "--bbox", bbox_ds3, "--view-scale", "150000", "--overlays-off", "all"},
      png_scale_filtered_off);
  const QImage img_night = run_snapshot(
      viewer_bin,
      {"--sysdb", db_a_str, "--bbox", bbox_ds3, "--view-scale", "22000", "--palette", "Night"},
      png_night);
  const QImage img_night_off = run_snapshot(
      viewer_bin,
      {"--sysdb", db_a_str, "--bbox", bbox_ds3, "--view-scale", "22000", "--palette", "Night",
       "--overlays-off", "all"},
      png_night_off);

  // Overlays ON vs OFF must differ visibly (S-124 polygon + point rendered over S-101)
  const std::size_t diff_on_off = diff_pixels(img_all_on, img_all_off);
  std::printf("diff_all_on_vs_all_off=%zu\n", diff_on_off);
  CHECK(diff_on_off > 500);

  // At 1:150000 (> S-124 min_scale 100000), S-124 is filtered out -> identical to --overlays-off all
  const std::size_t diff_scale = diff_pixels(img_scale_filt, img_scale_filt_off);
  std::printf("diff_scale_filtered_vs_off=%zu\n", diff_scale);
  CHECK(diff_scale == 0);

  // Night palette differs from Day, and Night ON differs from Night OFF
  CHECK(diff_pixels(img_night, img_all_on) > 10000);
  CHECK(diff_pixels(img_night, img_night_off) > 500);

  maybe_export(png_all_on, "overlays_all_on.png");
  maybe_export(png_all_off, "overlays_all_off.png");
  maybe_export(png_scale_filtered, "overlays_scale_filtered.png");
  maybe_export(png_night, "overlays_night_palette.png");

  // --- SysDB B: All 4 non-ENC products (S-102, S-104, S-111, S-124) on [0,0,0.4,0.4] ---
  const fs::path db_b = tmp_root / "sysdb_b";
  const s100::Bounds b04{0.0, 0.0, 0.4, 0.4};
  install_sysdb(tmp_root / "exset_b", db_b, {
      {"S-102", "102", "102AA00SYN001.h5",
       src_root() / "testdata/s102/synthetic_uncertainty_4326.h5", 1, 0, 0, 0,
       s100::Bounds{20.0, 20.0, 20.4, 20.4}},
      {"S-104", "104", "104AA00SYN001.h5",
       src_root() / "testdata/s104/synthetic_waterlevel_4326.h5", 1, 0, 0, 0, b04},
      {"S-111", "111", "111AA00SYN001.h5",
       src_root() / "testdata/s111/synthetic_current_4326.h5", 1, 0, 0, 0, b04},
      {"S-124", "124", "124AA00SYN001.gml",
       src_root() / "testdata/s124/synthetic_navwarning.gml", 1, 0, 0, 0, b04},
  });

  const QString db_b_str = QString::fromStdString(db_b.string());
  const QString bbox_04 = "-0.05,-0.05,0.45,0.45";

  const QImage b_off = run_snapshot(
      viewer_bin, {"--sysdb", db_b_str, "--bbox", bbox_04, "--overlays-off", "all"},
      tmp_root / "b_off.png");
  const QString bbox_20 = "19.95,19.95,20.45,20.45";
  const QImage b_s102_off = run_snapshot(
      viewer_bin, {"--sysdb", db_b_str, "--bbox", bbox_20, "--overlays-off", "all"},
      tmp_root / "b_s102_off.png");
  const QImage b_s102 = run_snapshot(
      viewer_bin,
      {"--sysdb", db_b_str, "--bbox", bbox_20, "--overlays-off", "all", "--overlays-on", "s102"},
      tmp_root / "b_s102.png");
  const QImage b_s104_f0 = run_snapshot(
      viewer_bin,
      {"--sysdb", db_b_str, "--bbox", bbox_04, "--overlays-off", "all", "--overlays-on", "s104",
       "--s104-frame", "0"},
      tmp_root / "b_s104_f0.png");
  const QImage b_s104_f1 = run_snapshot(
      viewer_bin,
      {"--sysdb", db_b_str, "--bbox", bbox_04, "--overlays-off", "all", "--overlays-on", "s104",
       "--s104-frame", "1"},
      tmp_root / "b_s104_f1.png");
  const QImage b_s111_f0 = run_snapshot(
      viewer_bin,
      {"--sysdb", db_b_str, "--bbox", bbox_04, "--overlays-off", "all", "--overlays-on", "s111",
       "--s111-frame", "0"},
      tmp_root / "b_s111_f0.png");
  const QImage b_s111_f1 = run_snapshot(
      viewer_bin,
      {"--sysdb", db_b_str, "--bbox", bbox_04, "--overlays-off", "all", "--overlays-on", "s111",
       "--s111-frame", "1"},
      tmp_root / "b_s111_f1.png");
  const QImage b_s124 = run_snapshot(
      viewer_bin,
      {"--sysdb", db_b_str, "--bbox", bbox_04, "--overlays-off", "all", "--overlays-on", "s124"},
      tmp_root / "b_s124.png");

  CHECK(diff_pixels(b_s102, b_s102_off) > 100);
  CHECK(diff_pixels(b_s104_f0, b_off) > 100);
  CHECK(diff_pixels(b_s104_f0, b_s104_f1) > 100);
  CHECK(diff_pixels(b_s111_f0, b_off) > 100);
  CHECK(diff_pixels(b_s111_f0, b_s111_f1) > 100);
  CHECK(diff_pixels(b_s124, b_off) > 100);

  // CLI error handling: s101 and unknown tokens must exit 2
  {
    QString err_msg;
    const int rc1 = run_viewer_raw(viewer_bin, {"--sysdb", db_a_str, "--overlays-off", "s101"}, &err_msg);
    CHECK(rc1 == 2);
    CHECK(!err_msg.isEmpty());
  }
  {
    QString err_msg;
    const int rc2 = run_viewer_raw(viewer_bin, {"--sysdb", db_a_str, "--overlays-on", "s999"}, &err_msg);
    CHECK(rc2 == 2);
    CHECK(!err_msg.isEmpty());
  }
  {
    QString err_msg;
    const int rc3 = run_viewer_raw(viewer_bin, {"--sysdb", db_a_str, "--overlays-off"}, &err_msg);
    CHECK(rc3 == 2);
    CHECK(!err_msg.isEmpty());
  }

  std::printf("viewer_sysdb_overlays: ALL CHECKS PASSED\n");
  return 0;
}
