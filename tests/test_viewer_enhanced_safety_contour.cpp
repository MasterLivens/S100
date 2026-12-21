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

#include <hdf5.h>
#include <openssl/evp.h>
#include <openssl/pem.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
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

std::string load_certs_xml() {
  const fs::path sign_path = src_root() / "testdata/s101/signatures/positive/CATALOG.SIGN";
  const std::string sign = read_file(sign_path);
  const std::size_t p0 = sign.find("<S100SE:certificates>");
  const std::size_t p1 = sign.find("</S100SE:certificates>");
  CHECK(p0 != std::string::npos && p1 != std::string::npos);
  return sign.substr(p0, (p1 - p0) + std::string("</S100SE:certificates>").size());
}

struct ExSetEntry {
  std::string product_name;  // "S-101" or "S-102"
  std::string product_dir;   // "101" or "102"
  std::string filename;
  fs::path src_file;
  int edition{1};
  int update{0};
  std::uint64_t min_scale{0};
  std::uint64_t max_scale{0};
  s100::Bounds bounds;
};

void install_sysdb(const fs::path& ex_root, const fs::path& db_root,
                   const std::vector<ExSetEntry>& entries) {
  fs::remove_all(ex_root);
  fs::remove_all(db_root);
  fs::create_directories(ex_root);

  const fs::path sa_crt = src_root() / "testdata/s101/signatures/keys/test_sa.crt";
  const std::string certs = load_certs_xml();

  std::ostringstream ds_xml;
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const auto& e = entries[i];
    const fs::path dst = ex_root / e.product_dir / e.filename;
    fs::create_directories(dst.parent_path());
    fs::copy_file(e.src_file, dst, fs::copy_options::overwrite_existing);
    const std::string payload = read_file(dst);
    const std::string sig = sign_bytes(payload);
    const std::string ver = (e.product_name == "S-102") ? "3.0.0" : "2.0.0";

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
           << "        <S100XC:westBoundLongitude>" << e.bounds.west << "</S100XC:westBoundLongitude>\n"
           << "        <S100XC:eastBoundLongitude>" << e.bounds.east << "</S100XC:eastBoundLongitude>\n"
           << "        <S100XC:southBoundLatitude>" << e.bounds.south << "</S100XC:southBoundLatitude>\n"
           << "        <S100XC:northBoundLatitude>" << e.bounds.north << "</S100XC:northBoundLatitude>\n"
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
           << e.bounds.west << " " << e.bounds.south << " "
           << e.bounds.east << " " << e.bounds.south << " "
           << e.bounds.east << " " << e.bounds.north << " "
           << e.bounds.west << " " << e.bounds.north << " "
           << e.bounds.west << " " << e.bounds.south
           << "</gml:posList></gml:LinearRing></gml:exterior></gml:Polygon>"
           << "</S100XC:polygon></S100XC:boundingPolygon>\n";
    if (e.min_scale > 0) {
      ds_xml << "        <S100XC:minimumDisplayScale>" << e.min_scale << "</S100XC:minimumDisplayScale>\n";
    }
    if (e.max_scale > 0) {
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
      << "  <S100XC:identifier><S100XC:identifier>TEST-ESC-EXSET</S100XC:identifier></S100XC:identifier>\n"
      << "  " << certs << "\n"
      << ds_xml.str()
      << "</S100XC:S100_ExchangeCatalogue>\n";
  const std::string cat_str = cat.str();
  write_file(ex_root / "CATALOG.XML", cat_str);

  const std::string cat_sig = sign_bytes(cat_str);
  std::ostringstream sign_xml;
  sign_xml << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
           << "<S100SE:StandaloneDigitalSignature xmlns:S100SE=\"http://www.iho.int/s100/se/5.2\">\n"
           << "  <S100SE:filename>CATALOG.XML</S100SE:filename>\n"
           << "  " << certs << "\n"
           << "  <S100SE:digitalSignature id=\"catalog\" certificateRef=\"urn:mrn:iho:99ZZ:90001\">" << cat_sig
           << "</S100SE:digitalSignature>\n"
           << "</S100SE:StandaloneDigitalSignature>\n";
  write_file(ex_root / "CATALOG.SIGN", sign_xml.str());

  s100::SystemDatabase db;
  s100::LoadError lerr;
  CHECK(db.open(db_root, &lerr));
  db.set_verify_trust(s100::security::TrustStore::for_tests(sa_crt));
  s100::security::VerifyOptions vopts;
  vopts.verify_time = std::chrono::system_clock::from_time_t(static_cast<std::time_t>(1768435200));
  vopts.test_mode = true;
  db.set_verify_options(vopts);
  s100::SysdbImportResult res;
  if (!db.import_exchange_set(ex_root, res, &lerr) || !res.ok) {
    std::fprintf(stderr, "import failed: %s\n", lerr.message.c_str());
    std::exit(1);
  }
  if (db.index().size() != entries.size()) {
    std::fprintf(stderr, "index=%zu expected=%zu msg=%s\n", db.index().size(), entries.size(), res.message.c_str());
    for (const auto& sr : res.series) std::fprintf(stderr, "  series %s: decision=%d msg=%s\n", sr.key.c_str(), (int)sr.decision, sr.message.c_str());
  }
  CHECK(db.index().size() == entries.size());
}

void write_attr_double(hid_t loc, const char* name, double val) {
  hid_t sp = H5Screate(H5S_SCALAR);
  hid_t at = H5Acreate2(loc, name, H5T_NATIVE_DOUBLE, sp, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(at >= 0);
  CHECK(H5Awrite(at, H5T_NATIVE_DOUBLE, &val) >= 0);
  H5Aclose(at);
  H5Sclose(sp);
}

void write_attr_int(hid_t loc, const char* name, int val) {
  hid_t sp = H5Screate(H5S_SCALAR);
  hid_t at = H5Acreate2(loc, name, H5T_NATIVE_INT, sp, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(at >= 0);
  CHECK(H5Awrite(at, H5T_NATIVE_INT, &val) >= 0);
  H5Aclose(at);
  H5Sclose(sp);
}

void write_attr_str(hid_t loc, const char* name, const char* val) {
  hid_t sp = H5Screate(H5S_SCALAR);
  hid_t ty = H5Tcopy(H5T_C_S1);
  H5Tset_size(ty, std::strlen(val) + 1);
  hid_t at = H5Acreate2(loc, name, ty, sp, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(at >= 0);
  CHECK(H5Awrite(at, ty, val) >= 0);
  H5Aclose(at);
  H5Tclose(ty);
  H5Sclose(sp);
}

struct S102Cell {
  float depth;
  float uncertainty;
};

/** Generate a synthetic 12x12 regular-grid EPSG:4326 S-102 HDF5 dataset covering `b`,
 *  with depths ramping smoothly from 5m (west/south) to 50m (east/north) plus a 2x2
 *  undefined-fill block so interior straddle, dataset boundary, and undefined-neighbor
 *  ESC edges all appear clearly. */
void write_synthetic_s102(const fs::path& h5_path, const s100::Bounds& b) {
  fs::create_directories(h5_path.parent_path());
  constexpr std::size_t kRows = 12;
  constexpr std::size_t kCols = 12;
  const double dx = (b.east - b.west) / static_cast<double>(kCols);
  const double dy = (b.north - b.south) / static_cast<double>(kRows);
  const double ox = b.west + 0.5 * dx;
  const double oy = b.south + 0.5 * dy;

  hid_t file = H5Fcreate(h5_path.string().c_str(), H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(file >= 0);
  write_attr_str(file, "productSpecification", "INT.IHO.S-102.3.0.0");
  write_attr_int(file, "horizontalCRS", 4326);
  write_attr_double(file, "westBoundLongitude", b.west);
  write_attr_double(file, "eastBoundLongitude", b.east);
  write_attr_double(file, "southBoundLatitude", b.south);
  write_attr_double(file, "northBoundLatitude", b.north);

  hid_t bc = H5Gcreate2(file, "/BathymetryCoverage", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(bc >= 0);
  hid_t inst = H5Gcreate2(bc, "BathymetryCoverage.01", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(inst >= 0);
  write_attr_double(inst, "gridOriginLongitude", ox);
  write_attr_double(inst, "gridOriginLatitude", oy);
  write_attr_double(inst, "gridSpacingLongitudinal", dx);
  write_attr_double(inst, "gridSpacingLatitudinal", dy);
  write_attr_int(inst, "numPointsLongitudinal", static_cast<int>(kCols));
  write_attr_int(inst, "numPointsLatitudinal", static_cast<int>(kRows));
  write_attr_double(inst, "westBoundLongitude", b.west);
  write_attr_double(inst, "eastBoundLongitude", b.east);
  write_attr_double(inst, "southBoundLatitude", b.south);
  write_attr_double(inst, "northBoundLatitude", b.north);

  hid_t grp = H5Gcreate2(inst, "Group_001", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(grp >= 0);

  hid_t ctype = H5Tcreate(H5T_COMPOUND, sizeof(S102Cell));
  CHECK(H5Tinsert(ctype, "depth", HOFFSET(S102Cell, depth), H5T_NATIVE_FLOAT) >= 0);
  CHECK(H5Tinsert(ctype, "uncertainty", HOFFSET(S102Cell, uncertainty), H5T_NATIVE_FLOAT) >= 0);

  hsize_t dims[2] = {kRows, kCols};
  hid_t dspace = H5Screate_simple(2, dims, nullptr);
  hid_t dset = H5Dcreate2(grp, "values", ctype, dspace, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(dset >= 0);

  std::vector<S102Cell> cells(kRows * kCols);
  for (std::size_t r = 0; r < kRows; ++r) {
    for (std::size_t c = 0; c < kCols; ++c) {
      const float t = static_cast<float>(c + r) / static_cast<float>((kCols - 1) + (kRows - 1));
      float d = 5.0f + 45.0f * t;  // 5 m (SW) to 50 m (NE)
      if ((r == 4 || r == 5) && (c == 3 || c == 4)) {
        d = 1.0e6f;  // undefined fill block inside shallow region
      }
      cells[r * kCols + c] = S102Cell{d, 0.5f};
    }
  }
  CHECK(H5Dwrite(dset, ctype, H5S_ALL, H5S_ALL, H5P_DEFAULT, cells.data()) >= 0);

  H5Dclose(dset);
  H5Sclose(dspace);
  H5Tclose(ctype);
  H5Gclose(grp);
  H5Gclose(inst);
  H5Gclose(bc);
  H5Fclose(file);
}

int run_viewer_raw(const QString& viewer_bin, const QStringList& args, QString* stderr_out = nullptr) {
  QProcess proc;
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert("QT_QPA_PLATFORM", "offscreen");
  env.insert("QT_OPENGL", "software");
  proc.setProcessEnvironment(env);
  proc.start(viewer_bin, args);
  CHECK(proc.waitForStarted(10000));
  CHECK(proc.waitForFinished(90000));
  CHECK(proc.exitStatus() == QProcess::NormalExit);
  if (stderr_out) *stderr_out = QString::fromUtf8(proc.readAllStandardError());
  return proc.exitCode();
}

QImage run_snapshot(const QString& viewer_bin, const QStringList& extra_args, const fs::path& png_path) {
  fs::create_directories(png_path.parent_path());
  QStringList args = extra_args;
  args << "--snapshot" << QString::fromStdString(png_path.string());
  QString err;
  const int rc = run_viewer_raw(viewer_bin, args, &err);
  if (rc != 0) {
    std::fprintf(stderr, "viewer failed (rc=%d): %s\n", rc, err.toUtf8().constData());
  }
  CHECK(rc == 0);
  QImage img(QString::fromStdString(png_path.string()));
  CHECK(!img.isNull());
  CHECK(img.width() > 200 && img.height() > 200);
  return img;
}

std::size_t diff_pixels_region(const QImage& a, const QImage& b,
                               int x0, int y0, int x1, int y1) {
  CHECK(a.size() == b.size());
  const int cx0 = std::clamp(x0, 0, a.width());
  const int cy0 = std::clamp(y0, 0, a.height());
  const int cx1 = std::clamp(x1, 0, a.width());
  const int cy1 = std::clamp(y1, 0, a.height());
  std::size_t diff = 0;
  for (int y = cy0; y < cy1; ++y) {
    for (int x = cx0; x < cx1; ++x) {
      if (a.pixel(x, y) != b.pixel(x, y)) ++diff;
    }
  }
  return diff;
}

std::size_t diff_pixels(const QImage& a, const QImage& b) {
  return diff_pixels_region(a, b, 0, 0, a.width(), a.height());
}

void maybe_export(const fs::path& src_png, const char* name) {
  if (const char* dir = std::getenv("S100_VIEWER_ESC_OUT_DIR"); dir && *dir) {
    fs::path out_dir(dir);
    fs::create_directories(out_dir);
    fs::copy_file(src_png, out_dir / name, fs::copy_options::overwrite_existing);
  }
}

}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  CHECK(argc >= 2);
  const QString viewer_bin = QString::fromLocal8Bit(argv[1]);

  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const fs::path tmp_root =
      fs::temp_directory_path() / ("s100_viewer_esc_" + std::to_string(stamp));
  fs::create_directories(tmp_root);

  // Load real S-101 base cell to obtain its exact WGS84 bounds.
  const fs::path s101_path = src_root() / "testdata/s101/101AA00DS0003.000";
  s100::Dataset ds3;
  s100::LoadError lerr;
  CHECK(s100::open_dataset(s101_path, ds3, &lerr));
  const s100::Bounds b_enc = ds3.bounds();
  CHECK(b_enc.valid);

  // Place synthetic S-102 over central 44% x 44% of S-101 cell, leaving generous S-101 depth
  // areas & contours outside on all 4 sides.
  const double dw = b_enc.east - b_enc.west;
  const double dh = b_enc.north - b_enc.south;
  const s100::Bounds b_s102{
      b_enc.west + 0.28 * dw,
      b_enc.south + 0.28 * dh,
      b_enc.west + 0.72 * dw,
      b_enc.south + 0.72 * dh,
      true,
  };
  const fs::path synth_s102 = tmp_root / "102AA00ESC001.h5";
  write_synthetic_s102(synth_s102, b_s102);

  const fs::path db_dir = tmp_root / "sysdb_esc";
  install_sysdb(tmp_root / "exset_esc", db_dir, {
      {"S-101", "101", "101AA00DS0003.000", s101_path, 9, 0, 500000, 0, b_enc},
      {"S-102", "102", "102AA00ESC001.h5", synth_s102, 1, 0, 100000, 0, b_s102},
  });

  const QString db_str = QString::fromStdString(db_dir.string());
  const QString bbox_enc = QString("%1,%2,%3,%4")
                               .arg(b_enc.west, 0, 'f', 6)
                               .arg(b_enc.south, 0, 'f', 6)
                               .arg(b_enc.east, 0, 'f', 6)
                               .arg(b_enc.north, 0, 'f', 6);

  // 4 required scenes + Night OFF comparison
  const fs::path png_on = tmp_root / "esc_on_default.png";
  const fs::path png_off = tmp_root / "esc_off.png";
  const fs::path png_changed = tmp_root / "esc_contour_changed.png";
  const fs::path png_night = tmp_root / "esc_night_palette.png";
  const fs::path png_night_off = tmp_root / "esc_night_off.png";

  const QImage img_on = run_snapshot(
      viewer_bin, {"--sysdb", db_str, "--bbox", bbox_enc, "--view-scale", "22000"}, png_on);
  const QImage img_off = run_snapshot(
      viewer_bin, {"--sysdb", db_str, "--bbox", bbox_enc, "--view-scale", "22000", "--no-esc"},
      png_off);
  const QImage img_changed = run_snapshot(
      viewer_bin,
      {"--sysdb", db_str, "--bbox", bbox_enc, "--view-scale", "22000", "--safety-contour", "15.0"},
      png_changed);
  const QImage img_night = run_snapshot(
      viewer_bin,
      {"--sysdb", db_str, "--bbox", bbox_enc, "--view-scale", "22000", "--palette", "Night"},
      png_night);
  const QImage img_night_off = run_snapshot(
      viewer_bin,
      {"--sysdb", db_str, "--bbox", bbox_enc, "--view-scale", "22000", "--palette", "Night",
       "--no-esc"},
      png_night_off);

  // (a) ESC ON (default) vs --no-esc: differs visibly inside S-102, 0 diff in outer border strip!
  const std::size_t diff_on_off = diff_pixels(img_on, img_off);
  std::printf("diff_esc_on_vs_off=%zu\n", diff_on_off);
  CHECK(diff_on_off > 300);

  // Outer left strip (x in [0, 15% of width]) is strictly outside S-102 (which starts at 28%) ->
  // S-101 depth features outside S-102 coverage must remain 100% intact!
  const int outer_x = static_cast<int>(img_on.width() * 0.15);
  const std::size_t diff_outer = diff_pixels_region(img_on, img_off, 0, 0, outer_x, img_on.height());
  std::printf("diff_outer_strip=%zu\n", diff_outer);
  CHECK(diff_outer == 0);

  // (b) Changing --safety-contour (30.0 m -> 15.0 m) visibly shifts rendered contour inside S-102
  // and leaves outer strip untouched.
  const std::size_t diff_contour = diff_pixels(img_on, img_changed);
  std::printf("diff_30m_vs_15m=%zu\n", diff_contour);
  CHECK(diff_contour > 200);
  CHECK(diff_pixels_region(img_on, img_changed, 0, 0, outer_x, img_on.height()) == 0);

  // (c) Night palette renders cleanly (differs from Day, and Night ESC ON differs from Night OFF).
  CHECK(diff_pixels(img_night, img_on) > 10000);
  CHECK(diff_pixels(img_night, img_night_off) > 300);

  maybe_export(png_on, "esc_on_default.png");
  maybe_export(png_off, "esc_off.png");
  maybe_export(png_changed, "esc_contour_changed.png");
  maybe_export(png_night, "esc_night_palette.png");

  // (d) Invalid --safety-contour CLI arguments must exit 2 with error on stderr.
  for (const QString& bad : {QString("-5"), QString("NaN"), QString("inf"), QString("abc")}) {
    QString err;
    const int rc = run_viewer_raw(viewer_bin, {"--sysdb", db_str, "--safety-contour", bad}, &err);
    CHECK(rc == 2);
    CHECK(!err.isEmpty());
  }
  {
    QString err;
    const int rc = run_viewer_raw(viewer_bin, {"--sysdb", db_str, "--safety-contour"}, &err);
    CHECK(rc == 2);
    CHECK(!err.isEmpty());
  }

  std::printf("viewer_enhanced_safety_contour: ALL CHECKS PASSED\n");
  return 0;
}
