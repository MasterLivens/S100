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

void write_h5_str_attr(hid_t loc, const char* name, const char* val) {
  hid_t strtype = H5Tcopy(H5T_C_S1);
  H5Tset_size(strtype, std::strlen(val) + 1);
  hid_t space = H5Screate(H5S_SCALAR);
  hid_t attr = H5Acreate2(loc, name, strtype, space, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(attr >= 0);
  CHECK(H5Awrite(attr, strtype, val) >= 0);
  H5Aclose(attr);
  H5Sclose(space);
  H5Tclose(strtype);
}

void write_h5_double_attr(hid_t loc, const char* name, double val) {
  hid_t space = H5Screate(H5S_SCALAR);
  hid_t attr = H5Acreate2(loc, name, H5T_NATIVE_DOUBLE, space, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(attr >= 0);
  CHECK(H5Awrite(attr, H5T_NATIVE_DOUBLE, &val) >= 0);
  H5Aclose(attr);
  H5Sclose(space);
}

void write_h5_int_attr(hid_t loc, const char* name, int val) {
  hid_t space = H5Screate(H5S_SCALAR);
  hid_t attr = H5Acreate2(loc, name, H5T_NATIVE_INT, space, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(attr >= 0);
  CHECK(H5Awrite(attr, H5T_NATIVE_INT, &val) >= 0);
  H5Aclose(attr);
  H5Sclose(space);
}

// Synthetic 12x12 S-102 over [17.00, 17.36] x [60.70, 60.88] with depth ramp 5m -> 38m (W->E)
void write_synthetic_s102(const fs::path& out_path) {
  fs::create_directories(out_path.parent_path());
  hid_t f = H5Fcreate(out_path.string().c_str(), H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(f >= 0);

  constexpr int kRows = 12;
  constexpr int kCols = 12;
  constexpr double kWest = 17.00;
  constexpr double kSouth = 60.70;
  constexpr double kDx = (17.36 - 17.00) / (kCols - 1);
  constexpr double kDy = (60.88 - 60.70) / (kRows - 1);

  write_h5_str_attr(f, "productSpecification", "INT.IHO.S-102.2.2");
  write_h5_int_attr(f, "horizontalCRS", 4326);
  write_h5_int_attr(f, "verticalDatum", 12);
  write_h5_double_attr(f, "westBoundLongitude", kWest);
  write_h5_double_attr(f, "eastBoundLongitude", 17.36);
  write_h5_double_attr(f, "southBoundLatitude", kSouth);
  write_h5_double_attr(f, "northBoundLatitude", 60.88);

  hid_t g_bc = H5Gcreate2(f, "/BathymetryCoverage", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  hid_t g_inst = H5Gcreate2(g_bc, "BathymetryCoverage.01", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  write_h5_double_attr(g_inst, "gridOriginLongitude", kWest);
  write_h5_double_attr(g_inst, "gridOriginLatitude", kSouth);
  write_h5_double_attr(g_inst, "gridSpacingLongitudinal", kDx);
  write_h5_double_attr(g_inst, "gridSpacingLatitudinal", kDy);
  write_h5_int_attr(g_inst, "numPointsLongitudinal", kCols);
  write_h5_int_attr(g_inst, "numPointsLatitudinal", kRows);

  hid_t g_grp = H5Gcreate2(g_inst, "Group_001", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  struct BathyRec {
    float depth;
    float uncertainty;
  };
  hid_t ctype = H5Tcreate(H5T_COMPOUND, sizeof(BathyRec));
  H5Tinsert(ctype, "depth", HOFFSET(BathyRec, depth), H5T_NATIVE_FLOAT);
  H5Tinsert(ctype, "uncertainty", HOFFSET(BathyRec, uncertainty), H5T_NATIVE_FLOAT);
  hsize_t dims[2] = {kRows, kCols};
  hid_t dspace = H5Screate_simple(2, dims, nullptr);
  hid_t dset = H5Dcreate2(g_grp, "values", ctype, dspace, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  std::vector<BathyRec> buf(kRows * kCols);
  for (int r = 0; r < kRows; ++r) {
    for (int c = 0; c < kCols; ++c) {
      const float d = 5.0f + 3.0f * static_cast<float>(c);
      buf[static_cast<std::size_t>(r * kCols + c)] = BathyRec{d, 0.2f};
    }
  }
  CHECK(H5Dwrite(dset, ctype, H5S_ALL, H5S_ALL, H5P_DEFAULT, buf.data()) >= 0);

  H5Dclose(dset);
  H5Sclose(dspace);
  H5Tclose(ctype);
  H5Gclose(g_grp);
  H5Gclose(g_inst);
  H5Gclose(g_bc);
  H5Fclose(f);
}

// Synthetic 8x8 S-104 over partial sub-region [17.00, 17.24] x [60.72, 60.86] with 3 UTC frames:
// 00:00 (+6.0m), 06:00 (+3.0m), 12:00 (-7.0m)
void write_synthetic_s104(const fs::path& out_path) {
  fs::create_directories(out_path.parent_path());
  hid_t f = H5Fcreate(out_path.string().c_str(), H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(f >= 0);

  constexpr int kRows = 8;
  constexpr int kCols = 8;
  constexpr double kWest = 17.00;
  constexpr double kSouth = 60.72;
  constexpr double kDx = (17.24 - 17.00) / (kCols - 1);
  constexpr double kDy = (60.86 - 60.72) / (kRows - 1);

  write_h5_str_attr(f, "productSpecification", "INT.IHO.S-104.2.0");
  write_h5_int_attr(f, "horizontalCRS", 4326);
  write_h5_int_attr(f, "verticalDatum", 12);
  write_h5_double_attr(f, "westBoundLongitude", kWest);
  write_h5_double_attr(f, "eastBoundLongitude", 17.24);
  write_h5_double_attr(f, "southBoundLatitude", kSouth);
  write_h5_double_attr(f, "northBoundLatitude", 60.86);

  hid_t g_wl = H5Gcreate2(f, "/WaterLevel", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  hid_t g_inst = H5Gcreate2(g_wl, "WaterLevel.01", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  write_h5_double_attr(g_inst, "gridOriginLongitude", kWest);
  write_h5_double_attr(g_inst, "gridOriginLatitude", kSouth);
  write_h5_double_attr(g_inst, "gridSpacingLongitudinal", kDx);
  write_h5_double_attr(g_inst, "gridSpacingLatitudinal", kDy);
  write_h5_int_attr(g_inst, "numPointsLongitudinal", kCols);
  write_h5_int_attr(g_inst, "numPointsLatitudinal", kRows);

  struct FrameSpec {
    const char* gname;
    const char* iso;
    float wl_m;
  };
  const FrameSpec specs[] = {
      {"Group_001", "2026-12-21T00:00:00Z", 6.0f},
      {"Group_002", "2026-12-21T06:00:00Z", 3.0f},
      {"Group_003", "2026-12-21T12:00:00Z", -7.0f},
  };
  struct WlRec {
    float waterLevelHeight;
    std::uint8_t waterLevelTrend;
  };
  hid_t ctype = H5Tcreate(H5T_COMPOUND, sizeof(WlRec));
  H5Tinsert(ctype, "waterLevelHeight", HOFFSET(WlRec, waterLevelHeight), H5T_NATIVE_FLOAT);
  H5Tinsert(ctype, "waterLevelTrend", HOFFSET(WlRec, waterLevelTrend), H5T_NATIVE_UINT8);
  hsize_t dims[2] = {kRows, kCols};

  for (const auto& sp : specs) {
    hid_t g_t = H5Gcreate2(g_inst, sp.gname, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
    write_h5_str_attr(g_t, "timePoint", sp.iso);
    hid_t dspace = H5Screate_simple(2, dims, nullptr);
    hid_t dset = H5Dcreate2(g_t, "values", ctype, dspace, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
    std::vector<WlRec> buf(kRows * kCols, WlRec{sp.wl_m, 1});
    CHECK(H5Dwrite(dset, ctype, H5S_ALL, H5S_ALL, H5P_DEFAULT, buf.data()) >= 0);
    H5Dclose(dset);
    H5Sclose(dspace);
    H5Gclose(g_t);
  }

  H5Tclose(ctype);
  H5Gclose(g_inst);
  H5Gclose(g_wl);
  H5Fclose(f);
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
      << "  <S100XC:identifier><S100XC:identifier>TEST-WLA-EXSET</S100XC:identifier></S100XC:identifier>\n"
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
  std::string stderr_text;
};

RunResult run_viewer(const QString& viewer_exe, const QStringList& args) {
  QProcess proc;
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
  proc.setProcessEnvironment(env);
  proc.start(viewer_exe, args);
  CHECK(proc.waitForStarted(15000));
  CHECK(proc.waitForFinished(60000));
  RunResult r;
  r.exit_code = proc.exitCode();
  r.stderr_text = proc.readAllStandardError().toStdString();
  return r;
}

std::size_t diff_pixels(const QImage& a, const QImage& b, QRect region = {}) {
  CHECK(!a.isNull() && !b.isNull());
  if (a.size() != b.size()) {
    std::fprintf(stderr, "size mismatch: a=%dx%d b=%dx%d\n",
                 a.width(), a.height(), b.width(), b.height());
  }
  CHECK(a.size() == b.size());
  if (!region.isValid()) region = a.rect();
  region = region.intersected(a.rect());
  std::size_t n = 0;
  for (int y = region.top(); y <= region.bottom(); ++y) {
    for (int x = region.left(); x <= region.right(); ++x) {
      if (a.pixel(x, y) != b.pixel(x, y)) ++n;
    }
  }
  return n;
}

}  // namespace

double mean_luma(const QImage& img, const QRect& roi) {
  const QRect r = roi.intersected(img.rect());
  CHECK(!r.isEmpty());
  double sum = 0.0;
  std::size_t n = 0;
  for (int y = r.top(); y <= r.bottom(); ++y) {
    for (int x = r.left(); x <= r.right(); ++x) {
      const QRgb px = img.pixel(x, y);
      sum += 0.299 * qRed(px) + 0.587 * qGreen(px) + 0.114 * qBlue(px);
      ++n;
    }
  }
  return n > 0 ? sum / static_cast<double>(n) : 255.0;
}

int main(int argc, char** argv) {
  QApplication app(argc, argv);

  CHECK(argc >= 2);
  const QString viewer_exe = QString::fromUtf8(argv[1]);
  CHECK(fs::exists(viewer_exe.toStdString()));

  const fs::path root = src_root();
  const fs::path s101_cell = root / "testdata/s101/101AA00DS0003.000";
  const fs::path sa_crt = root / "testdata/s101/signatures/keys/test_sa.crt";
  CHECK(fs::exists(s101_cell));
  CHECK(fs::exists(sa_crt));

  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const fs::path tmp = fs::temp_directory_path() / ("s100_viewer_pick_" + std::to_string(stamp));
  fs::remove_all(tmp);
  fs::create_directories(tmp);

  const fs::path synth_s102 = tmp / "synth/102PICK0001.h5";
  const fs::path synth_s104 = tmp / "synth/104PICK0001.h5";
  write_synthetic_s102(synth_s102);
  write_synthetic_s104(synth_s104);

  const fs::path exset_dir = tmp / "exset";
  build_signed_exset(
      exset_dir,
      {
          ExSetEntry{"S-101", "101", "101AA00DS0003.000", s101_cell, 9, 0,
                     16.92, 17.50, 60.62, 60.96, 0, 0},
          ExSetEntry{"S-102", "102", "102PICK0001.h5", synth_s102, 1, 0,
                     17.00, 17.36, 60.70, 60.88, 500000, 1000},
          ExSetEntry{"S-104", "104", "104PICK0001.h5", synth_s104, 1, 0,
                     17.00, 17.24, 60.72, 60.86, 500000, 1000},
      });

  const fs::path db_dir = tmp / "sysdb";
  s100::LoadError err;
  s100::SystemDatabase db;
  CHECK(db.open(db_dir, &err));
  db.set_verify_trust(s100::security::TrustStore::for_tests(sa_crt));
  s100::security::VerifyOptions vopts;
  vopts.verify_time = std::chrono::system_clock::from_time_t(static_cast<std::time_t>(1768435200));
  vopts.test_mode = true;
  db.set_verify_options(vopts);
  s100::SysdbImportResult rep;
  CHECK(db.import_exchange_set(exset_dir, rep, &err) && rep.ok);
  CHECK(db.index().size() == 3);

  const QStringList base_args = {
      QStringLiteral("--sysdb"), QString::fromStdString(db_dir.string()),
      QStringLiteral("--bbox"), QStringLiteral("16.96,60.68,17.40,60.90"),
      QStringLiteral("--view-scale"), QStringLiteral("50000"),
      QStringLiteral("--safety-contour"), QStringLiteral("10"),
  };
  // Point inside S-101 ∩ S-102 ∩ S-104 overlap [17.00, 17.24] x [60.72, 60.86]
  const QString pick_str = QStringLiteral("17.12,60.79");

  // 1. pick_none.png — default --sysdb without --pick (Pick Report panel hidden)
  const fs::path p_none = tmp / "pick_none.png";
  {
    QStringList args = base_args;
    args << QStringLiteral("--snapshot") << QString::fromStdString(p_none.string());
    const auto r = run_viewer(viewer_exe, args);
    CHECK(r.exit_code == 0);
    CHECK(fs::exists(p_none));
  }

  // 2. pick_s102_sub.png — --pick with WLA OFF -> Pick Report panel opens with S-102 substitution
  const fs::path p_s102 = tmp / "pick_s102_sub.png";
  const fs::path rep_s102_txt = tmp / "pick_s102.txt";
  {
    QStringList args = base_args;
    args << QStringLiteral("--pick") << pick_str
         << QStringLiteral("--dump-pick-report") << QString::fromStdString(rep_s102_txt.string())
         << QStringLiteral("--snapshot") << QString::fromStdString(p_s102.string());
    const auto r = run_viewer(viewer_exe, args);
    CHECK(r.exit_code == 0);
    CHECK(fs::exists(p_s102));
    CHECK(fs::exists(rep_s102_txt));
    const std::string txt = read_file(rep_s102_txt);
    CHECK(txt.find("Cursor Pick Report") != std::string::npos);
    CHECK(txt.find("S-102 Bathymetry") != std::string::npos);
    CHECK(txt.find("[S-102]") != std::string::npos || txt.find("Depth:") != std::string::npos);
  }

  // 3. pick_wla_adj.png — --pick with WLA Option 2 Period -> [WLA from ... to ...]
  const fs::path p_wla = tmp / "pick_wla_adj.png";
  const fs::path rep_wla_txt = tmp / "pick_wla.txt";
  {
    QStringList args = base_args;
    args << QStringLiteral("--pick") << pick_str
         << QStringLiteral("--wla-from") << QStringLiteral("2026-12-21T03:00:00Z")
         << QStringLiteral("--wla-to") << QStringLiteral("2026-12-21T12:00:00Z")
         << QStringLiteral("--dump-pick-report") << QString::fromStdString(rep_wla_txt.string())
         << QStringLiteral("--snapshot") << QString::fromStdString(p_wla.string());
    const auto r = run_viewer(viewer_exe, args);
    CHECK(r.exit_code == 0);
    CHECK(fs::exists(p_wla));
    CHECK(fs::exists(rep_wla_txt));
    const std::string txt = read_file(rep_wla_txt);
    CHECK(txt.find("[WLA from 03:00 21 Dec 2026 to 12:00 21 Dec 2026]") != std::string::npos);
  }

  // 4. pick_night_palette.png — Night palette + --pick + WLA Option 1 -> dark panel (luma < 60)
  const fs::path p_night = tmp / "pick_night_palette.png";
  {
    QStringList args = base_args;
    args << QStringLiteral("--palette") << QStringLiteral("Night")
         << QStringLiteral("--pick") << pick_str
         << QStringLiteral("--wla-time") << QStringLiteral("2026-12-21T00:00:00Z")
         << QStringLiteral("--snapshot") << QString::fromStdString(p_night.string());
    const auto r = run_viewer(viewer_exe, args);
    CHECK(r.exit_code == 0);
    CHECK(fs::exists(p_night));
  }

  const QImage img_none(QString::fromStdString(p_none.string()));
  const QImage img_s102(QString::fromStdString(p_s102.string()));
  const QImage img_wla(QString::fromStdString(p_wla.string()));
  const QImage img_night(QString::fromStdString(p_night.string()));

  // Consistent 1280x800 geometry across all 4 modes (zero width inflation!)
  CHECK(img_none.width() == 1280 && img_none.height() == 800);
  CHECK(img_s102.width() == 1280 && img_s102.height() == 800);
  CHECK(img_wla.width() == 1280 && img_wla.height() == 800);
  CHECK(img_night.width() == 1280 && img_night.height() == 800);

  // Right-hand Pick Report panel ROI (320px wide on right edge)
  const QRect panel_roi(970, 80, 295, 660);
  CHECK(diff_pixels(img_none, img_s102, panel_roi) > 5000);
  CHECK(diff_pixels(img_s102, img_wla) > 1000);
  CHECK(diff_pixels(img_wla, img_night) > 50000);

  // Night palette Pick Report panel must be dark / night-vision friendly (mean luma < 60)
  const double night_luma = mean_luma(img_night, panel_roi);
  CHECK(night_luma < 60.0);

  // 5. CLI --pick error validation -> exit code 2 + stderr
  {
    const auto r1 = run_viewer(viewer_exe, {QStringLiteral("--pick")});
    CHECK(r1.exit_code == 2 && !r1.stderr_text.empty());

    const auto r2 = run_viewer(viewer_exe, {QStringLiteral("--pick"), QStringLiteral("badformat")});
    CHECK(r2.exit_code == 2 && !r2.stderr_text.empty());

    const auto r3 = run_viewer(viewer_exe, {QStringLiteral("--pick"), QStringLiteral("200,10")});
    CHECK(r3.exit_code == 2 && !r3.stderr_text.empty());

    const auto r4 = run_viewer(viewer_exe, {QStringLiteral("--pick"), QStringLiteral("10,95")});
    CHECK(r4.exit_code == 2 && !r4.stderr_text.empty());
  }

  // Export 4 contract screenshots when S100_VIEWER_PICK_OUT_DIR is set
  if (const char* out_env = std::getenv("S100_VIEWER_PICK_OUT_DIR"); out_env && *out_env) {
    const fs::path out_dir(out_env);
    fs::create_directories(out_dir);
    fs::copy_file(p_none, out_dir / "pick_none.png", fs::copy_options::overwrite_existing);
    fs::copy_file(p_s102, out_dir / "pick_s102_sub.png", fs::copy_options::overwrite_existing);
    fs::copy_file(p_wla, out_dir / "pick_wla_adj.png", fs::copy_options::overwrite_existing);
    fs::copy_file(p_night, out_dir / "pick_night_palette.png", fs::copy_options::overwrite_existing);
  }

  fs::remove_all(tmp);
  std::printf("viewer_sysdb_pick_report PASS (night_luma=%.1f)\n", night_luma);
  return 0;
}
