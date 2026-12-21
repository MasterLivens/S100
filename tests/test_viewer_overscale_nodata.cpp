#include "s100/dataset.hpp"
#include "s100/security/verify.hpp"
#include "s100/security/trust_store.hpp"
#include "s100/sysdb.hpp"

#include <QApplication>
#include <QImage>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

#include <openssl/evp.h>
#include <openssl/pem.h>

#include <cmath>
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

struct CellEntry {
  std::string filename;
  fs::path source_file;
  int edition{1};
  std::uint64_t opt_scale{0};
  std::uint64_t min_scale{0};
  std::optional<std::uint64_t> max_scale;
  double west{0}, south{0}, east{0}, north{0};
};

std::string rect_poslist(double w, double s, double e, double n) {
  std::ostringstream os;
  os << w << " " << s << " " << e << " " << s << " " << e << " " << n << " " << w << " " << n
     << " " << w << " " << s;
  return os.str();
}

void build_signed_sysdb(const fs::path& ex_dir, const fs::path& db_dir,
                        const std::vector<CellEntry>& cells) {
  fs::remove_all(ex_dir);
  fs::remove_all(db_dir);
  fs::create_directories(ex_dir / "cells");
  const std::string certs = certificates_block();

  std::ostringstream xml;
  xml << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
      << "<S100XC:S100_ExchangeCatalogue "
      << "xmlns:S100XC=\"http://www.iho.int/s100/xc/5.2\" "
      << "xmlns:S100SE=\"http://www.iho.int/s100/se/5.2\" "
      << "xmlns:gml=\"http://www.opengis.net/gml/3.2\">\n"
      << "  <S100XC:identifier>\n"
      << "    <S100XC:identifier>test:viewer_overscale_nodata</S100XC:identifier>\n"
      << "    <S100XC:dateTime>2026-01-15T00:00:00Z</S100XC:dateTime>\n"
      << "  </S100XC:identifier>\n"
      << "  " << certs << "\n";
  int idx = 0;
  for (const auto& c : cells) {
    ++idx;
    const fs::path dst = ex_dir / "cells" / c.filename;
    const std::string data = read_file(c.source_file);
    write_file(dst, data);
    const std::string sig = sign_bytes(data);
    xml << "  <S100XC:datasetDiscoveryMetadata>\n"
        << "    <S100XC:S100_DatasetDiscoveryMetadata>\n"
        << "      <S100XC:fileName>file:/cells/" << c.filename << "</S100XC:fileName>\n"
        << "      <S100XC:purpose>newEdition</S100XC:purpose>\n"
        << "      <S100XC:editionNumber>" << c.edition << "</S100XC:editionNumber>\n"
        << "      <S100XC:updateNumber>0</S100XC:updateNumber>\n"
        << "      <S100XC:productSpecification>\n"
        << "        <S100XC:productIdentifier>S-101</S100XC:productIdentifier>\n"
        << "        <S100XC:version>2.0.0</S100XC:version>\n"
        << "      </S100XC:productSpecification>\n"
        << "      <S100XC:boundingBox>\n"
        << "        <S100XC:westBoundLongitude>" << c.west << "</S100XC:westBoundLongitude>\n"
        << "        <S100XC:eastBoundLongitude>" << c.east << "</S100XC:eastBoundLongitude>\n"
        << "        <S100XC:southBoundLatitude>" << c.south << "</S100XC:southBoundLatitude>\n"
        << "        <S100XC:northBoundLatitude>" << c.north << "</S100XC:northBoundLatitude>\n"
        << "      </S100XC:boundingBox>\n"
        << "      <S100XC:dataCoverage>\n"
        << "        <S100XC:boundingPolygon><S100XC:polygon><gml:Polygon gml:id=\"p" << idx
        << "\"><gml:exterior><gml:LinearRing><gml:posList>"
        << rect_poslist(c.west, c.south, c.east, c.north)
        << "</gml:posList></gml:LinearRing></gml:exterior></gml:Polygon>"
        << "</S100XC:polygon></S100XC:boundingPolygon>\n"
        << "        <S100XC:optimumDisplayScale>" << c.opt_scale << "</S100XC:optimumDisplayScale>\n"
        << "        <S100XC:minimumDisplayScale>" << c.min_scale << "</S100XC:minimumDisplayScale>\n";
    if (c.max_scale.has_value()) {
      xml << "        <S100XC:maximumDisplayScale>" << *c.max_scale
          << "</S100XC:maximumDisplayScale>\n";
    }
    xml << "      </S100XC:dataCoverage>\n"
        << "      <S100XC:digitalSignatureReference>ECDSA-384-SHA2</S100XC:digitalSignatureReference>\n"
        << "      <S100XC:digitalSignatureValue>\n"
        << "        <S100SE:S100_SE_SignatureOnData dataStatus=\"unencrypted\" id=\"cell" << idx
        << "\" certificateRef=\"urn:mrn:iho:99ZZ:90001\">" << sig
        << "</S100SE:S100_SE_SignatureOnData>\n"
        << "      </S100XC:digitalSignatureValue>\n"
        << "    </S100XC:S100_DatasetDiscoveryMetadata>\n"
        << "  </S100XC:datasetDiscoveryMetadata>\n";
  }
  xml << "</S100XC:S100_ExchangeCatalogue>\n";

  const std::string cat_xml = xml.str();
  write_file(ex_dir / "CATALOG.XML", cat_xml);

  const std::string cat_sig = sign_bytes(cat_xml);
  std::ostringstream sign_xml;
  sign_xml << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
           << "<S100SE:StandaloneDigitalSignature xmlns:S100SE=\"http://www.iho.int/s100/se/5.2\">\n"
           << "  <S100SE:filename>CATALOG.XML</S100SE:filename>\n"
           << "  " << certs << "\n"
           << "  <S100SE:digitalSignature id=\"catalog\" certificateRef=\"urn:mrn:iho:99ZZ:90001\">"
           << cat_sig << "</S100SE:digitalSignature>\n"
           << "</S100SE:StandaloneDigitalSignature>\n";
  write_file(ex_dir / "CATALOG.SIGN", sign_xml.str());

  s100::SystemDatabase db;
  s100::LoadError err;
  CHECK(db.open(db_dir, &err));
  db.set_verify_trust(test_trust());
  db.set_verify_options(test_verify_options());
  s100::SysdbImportResult imp;
  CHECK(db.import_exchange_set(ex_dir, imp, &err));
  CHECK(imp.ok);
  CHECK(db.index().size() == cells.size());

  // Strip DatasetFeature rows for DS0008 so its synthetic CatalogueDataCoverage (Band 6,
  // wider bbox, configurable maximumDisplayScale) is authoritative during selection.
  const fs::path cov_path = db_dir / "coverages";
  std::ifstream in(cov_path);
  std::ostringstream filtered;
  std::string line;
  while (std::getline(in, line)) {
    if (line.rfind("cov\tS-101:101AA00DS0008\t", 0) == 0 &&
        line.find("\tDatasetFeature\t") != std::string::npos) {
      // Skip this cov line and its following ring line(s).
      while (in.peek() == 'r') {
        std::string skip_ring;
        std::getline(in, skip_ring);
      }
      continue;
    }
    if (line.rfind("cov\tS-101:101AA00DS0008\t", 0) == 0) {
      const std::string tag = "\tCatalogueDataCoverage\t0\t";
      const std::size_t pos = line.find(tag);
      if (pos != std::string::npos) {
        line.replace(pos, tag.size(), "\tCatalogueDataCoverage\t1\t");
      }
    }
    filtered << line << '\n';
  }
  in.close();
  write_file(cov_path, filtered.str());
}

int run_viewer(const QString& bin, const QStringList& args) {
  QProcess proc;
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert("QT_QPA_PLATFORM", "offscreen");
  env.insert("QT_OPENGL", "software");
  proc.setProcessEnvironment(env);
  proc.start(bin, args);
  CHECK(proc.waitForStarted(15000));
  CHECK(proc.waitForFinished(60000));
  if (proc.exitStatus() != QProcess::NormalExit) return -1;
  return proc.exitCode();
}

std::size_t diff_pixels_rect(const QImage& a, const QImage& b, int x0, int y0, int x1, int y1) {
  CHECK(a.size() == b.size());
  x0 = std::max(0, x0);
  y0 = std::max(0, y0);
  x1 = std::min(a.width(), x1);
  y1 = std::min(a.height(), y1);
  std::size_t diff = 0;
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      if (a.pixel(x, y) != b.pixel(x, y)) ++diff;
    }
  }
  return diff;
}

std::size_t count_non_uniform(const QImage& img, int x0, int y0, int x1, int y1) {
  x0 = std::max(0, x0);
  y0 = std::max(0, y0);
  x1 = std::min(img.width(), x1);
  y1 = std::min(img.height(), y1);
  const QRgb ref = img.pixel(x0, y0);
  std::size_t n = 0;
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      if (img.pixel(x, y) != ref) ++n;
    }
  }
  return n;
}

}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  CHECK(argc >= 2);
  const QString viewer_bin = QString::fromLocal8Bit(argv[1]);

  fs::path out_dir;
  if (const char* env_out = std::getenv("S100_VIEWER_OVERSCALE_OUT_DIR"); env_out && *env_out) {
    out_dir = fs::path(env_out);
    fs::create_directories(out_dir);
  }

  const fs::path cell3 = src_root() / "testdata/s101/101AA00DS0003.000";
  const fs::path cell8 = src_root() / "testdata/s101/101AA00DS0008.000";
  CHECK(fs::is_regular_file(cell3));
  CHECK(fs::is_regular_file(cell8));

  s100::Dataset ds3, ds8;
  CHECK(s100::open_dataset(cell3, ds3));
  CHECK(s100::open_dataset(cell8, ds8));
  const auto b3 = ds3.bounds();
  CHECK(b3.valid);

  const fs::path tmp_root = fs::temp_directory_path() / "s100_viewer_overscale_nodata_test";
  fs::remove_all(tmp_root);
  fs::create_directories(tmp_root);

  // SysDB 1: DS0008 (Band 6: opt=350000, min=1500000, max=180000) wider than DS0003 (Band 10: opt=22000).
  // |10 - 6| == 4 > 3 -> triggers CHGRD scale boundary.
  // At view-scale 22000 on wider bbox, DS0008 is stage 3.b fallback with max=180000 > 22000 -> OVERSC01.
  const double pad = 0.08;
  const fs::path db_with_ov = tmp_root / "sysdb_with_ov";
  build_signed_sysdb(tmp_root / "ex_with_ov", db_with_ov, {
      {"101AA00DS0008.000", cell8, ds8.edition_number, 350000, 1500000, 180000ULL,
       b3.west - pad, b3.south - pad, b3.east + pad, b3.north + pad},
      {"101AA00DS0003.000", cell3, ds3.edition_number, 22000, 180000, 12000ULL,
       b3.west, b3.south, b3.east, b3.north},
  });

  // SysDB 2: identical except DS0008 has NO maximumDisplayScale -> OVERSC01 must NOT trigger.
  const fs::path db_no_ov = tmp_root / "sysdb_no_ov";
  build_signed_sysdb(tmp_root / "ex_no_ov", db_no_ov, {
      {"101AA00DS0008.000", cell8, ds8.edition_number, 350000, 1500000, std::nullopt,
       b3.west - pad, b3.south - pad, b3.east + pad, b3.north + pad},
      {"101AA00DS0003.000", cell3, ds3.edition_number, 22000, 180000, 12000ULL,
       b3.west, b3.south, b3.east, b3.north},
  });

  auto fmt_bbox = [](double w, double s, double e, double n) {
    return QString("%1,%2,%3,%4")
        .arg(w, 0, 'f', 6)
        .arg(s, 0, 'f', 6)
        .arg(e, 0, 'f', 6)
        .arg(n, 0, 'f', 6);
  };

  // Tight bbox inside DS0003's primary coverage [61.84..61.99, -32.62..-32.50]
  const QString bbox_inside = fmt_bbox(61.86, -32.60, 61.96, -32.51);
  // Uncovered bbox completely outside both datasets
  const QString bbox_empty = fmt_bbox(10.0, 10.0, 10.2, 10.2);
  // Wider bbox showing DS0003 in center + DS0008 fallback margin around it
  const QString bbox_wide =
      fmt_bbox(b3.west - 0.04, b3.south - 0.04, b3.east + 0.04, b3.north + 0.04);

  const fs::path png_nodata = tmp_root / "nodata_uncovered.png";
  const fs::path png_normal = tmp_root / "covered_normal_22000.png";
  const fs::path png_x2 = tmp_root / "covered_overscale_11000_x2.png";
  const fs::path png_x2_night = tmp_root / "covered_overscale_11000_night.png";
  const fs::path png_ov_on = tmp_root / "fallback_oversc01_boundary_on.png";
  const fs::path png_ov_off = tmp_root / "fallback_no_oversc01.png";
  const fs::path png_vg_off = tmp_root / "fallback_boundary_vg21030_off.png";

  // (a) Uncovered viewport -> NODATA03 lattice + "No ENC Available" HUD
  CHECK(run_viewer(viewer_bin, {"--sysdb", QString::fromStdString(db_with_ov.string()),
                                "--bbox", bbox_empty, "--view-scale", "22000",
                                "--snapshot", QString::fromStdString(png_nodata.string())}) == 0);

  // (b) Fully covered inside DS0003: 1:22000 (not overscaled) vs 1:11000 (X2 overscale HUD in SCLBR)
  CHECK(run_viewer(viewer_bin, {"--sysdb", QString::fromStdString(db_with_ov.string()),
                                "--bbox", bbox_inside, "--view-scale", "22000",
                                "--snapshot", QString::fromStdString(png_normal.string())}) == 0);
  CHECK(run_viewer(viewer_bin, {"--sysdb", QString::fromStdString(db_with_ov.string()),
                                "--bbox", bbox_inside, "--view-scale", "11000",
                                "--snapshot", QString::fromStdString(png_x2.string())}) == 0);
  CHECK(run_viewer(viewer_bin, {"--sysdb", QString::fromStdString(db_with_ov.string()),
                                "--bbox", bbox_inside, "--view-scale", "11000",
                                "--palette", "Night",
                                "--snapshot", QString::fromStdString(png_x2_night.string())}) == 0);

  // (c) & (d) Stage 3.b fallback OVERSC01 + CHGRD scale boundary (> 3 bands) + VG 21030 toggle
  CHECK(run_viewer(viewer_bin, {"--sysdb", QString::fromStdString(db_with_ov.string()),
                                "--bbox", bbox_wide, "--view-scale", "22000",
                                "--snapshot", QString::fromStdString(png_ov_on.string())}) == 0);
  CHECK(run_viewer(viewer_bin, {"--sysdb", QString::fromStdString(db_no_ov.string()),
                                "--bbox", bbox_wide, "--view-scale", "22000",
                                "--snapshot", QString::fromStdString(png_ov_off.string())}) == 0);
  CHECK(run_viewer(viewer_bin, {"--sysdb", QString::fromStdString(db_with_ov.string()),
                                "--bbox", bbox_wide, "--view-scale", "22000",
                                "--hide-vg", "21030",
                                "--snapshot", QString::fromStdString(png_vg_off.string())}) == 0);

  QImage img_nodata(QString::fromStdString(png_nodata.string()));
  QImage img_normal(QString::fromStdString(png_normal.string()));
  QImage img_x2(QString::fromStdString(png_x2.string()));
  QImage img_x2_night(QString::fromStdString(png_x2_night.string()));
  QImage img_ov_on(QString::fromStdString(png_ov_on.string()));
  QImage img_ov_off(QString::fromStdString(png_ov_off.string()));
  QImage img_vg_off(QString::fromStdString(png_vg_off.string()));

  CHECK(!img_nodata.isNull() && img_nodata.width() > 200 && img_nodata.height() > 200);
  CHECK(!img_normal.isNull() && img_normal.size() == img_nodata.size());
  CHECK(!img_x2.isNull() && img_x2.size() == img_nodata.size());
  CHECK(!img_x2_night.isNull() && img_x2_night.size() == img_nodata.size());
  CHECK(!img_ov_on.isNull() && img_ov_on.size() == img_nodata.size());
  CHECK(!img_ov_off.isNull() && img_ov_off.size() == img_nodata.size());
  CHECK(!img_vg_off.isNull() && img_vg_off.size() == img_nodata.size());

  const int W = img_nodata.width();
  const int H = img_nodata.height();

  // Check (a): uncovered viewport is NOT flat solid NODTA (NODATA03 lattice + "No ENC Available").
  const std::size_t nodata_pattern_px = count_non_uniform(img_nodata, W / 4, H / 4, 3 * W / 4, 3 * H / 4);
  CHECK(nodata_pattern_px > 200);

  // Check (b): X2 HUD appears in top-right corner of img_x2 vs absent in img_normal.
  const std::size_t hud_tr_diff = diff_pixels_rect(img_normal, img_x2, W - 140, 0, W, 65);
  CHECK(hud_tr_diff > 100);
  // Night palette renders distinctly from Day.
  CHECK(diff_pixels_rect(img_x2, img_x2_night, 0, 0, W, H) > 10000);

  // Check (c): OVERSC01 differs in outer fallback margin (right strip of map canvas) and is
  //            clipped out of DS0003's interior (center box of map canvas).
  const std::size_t ov_margin_diff =
      diff_pixels_rect(img_ov_on, img_ov_off, W * 88 / 100, H * 25 / 100, W * 97 / 100, H * 75 / 100);
  const std::size_t ov_center_diff =
      diff_pixels_rect(img_ov_on, img_ov_off, W * 45 / 100, H * 35 / 100, W * 75 / 100, H * 65 / 100);
  CHECK(ov_margin_diff > 100);
  CHECK(ov_center_diff == 0);

  // Check (d): CHGRD scale boundary (> 3 bands) is drawn when VG 21030 is on, hidden when off.
  const std::size_t vg_diff = diff_pixels_rect(img_ov_on, img_vg_off, 0, 0, W, H);
  CHECK(vg_diff > 100);

  if (!out_dir.empty()) {
    fs::copy_file(png_nodata, out_dir / "nodata_uncovered.png", fs::copy_options::overwrite_existing);
    fs::copy_file(png_normal, out_dir / "covered_normal_22000.png", fs::copy_options::overwrite_existing);
    fs::copy_file(png_x2, out_dir / "covered_overscale_11000_x2.png", fs::copy_options::overwrite_existing);
    fs::copy_file(png_x2_night, out_dir / "covered_overscale_11000_night.png", fs::copy_options::overwrite_existing);
    fs::copy_file(png_ov_on, out_dir / "fallback_oversc01_boundary_on.png", fs::copy_options::overwrite_existing);
    fs::copy_file(png_ov_off, out_dir / "fallback_no_oversc01.png", fs::copy_options::overwrite_existing);
    fs::copy_file(png_vg_off, out_dir / "fallback_boundary_vg21030_off.png", fs::copy_options::overwrite_existing);
  }

  fs::remove_all(tmp_root);
  std::printf("PASS viewer_overscale_nodata (nodata=%zu hud_tr=%zu ov_margin=%zu vg_diff=%zu)\n",
              nodata_pattern_px, hud_tr_diff, ov_margin_diff, vg_diff);
  return 0;
}
