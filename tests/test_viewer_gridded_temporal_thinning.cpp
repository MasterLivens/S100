// Offscreen Qt6 Viewer CTest for IHO S-98 Ed 2.0.0 §13.1 / Appendix G (S-111 scale-adaptive
// gridded thinning) and §13.2 (S-104 / S-111 gridded temporal selection & pick consistency).
// Contract: docs/gridded-temporal-thinning-contract.md (IHO-S100-GRIDDED-TEMPORAL-THINNING).

#include "s100/dataset.hpp"
#include "s100/security/trust_store.hpp"
#include "s100/security/verify.hpp"
#include "s100/sysdb.hpp"

#include <hdf5.h>
#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>

#include <QApplication>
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

#define CHECK(cond)                                                               \
  do {                                                                            \
    if (!(cond)) {                                                                \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
      ++g_failures;                                                               \
    }                                                                             \
  } while (0)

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
  CHECK(pkey != nullptr);

  EVP_MD_CTX* ctx = EVP_MD_CTX_new();
  CHECK(EVP_DigestSignInit(ctx, nullptr, EVP_sha384(), nullptr, pkey) == 1);
  CHECK(EVP_DigestSignUpdate(ctx, data.data(), data.size()) == 1);
  std::size_t sig_len = 0;
  CHECK(EVP_DigestSignFinal(ctx, nullptr, &sig_len) == 1);
  std::vector<unsigned char> sig(sig_len);
  CHECK(EVP_DigestSignFinal(ctx, sig.data(), &sig_len) == 1);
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
  CHECK(a != std::string::npos && b != std::string::npos);
  return xml.substr(a, (b - a) + std::strlen("</S100SE:certificates>"));
}

void write_h5_str_attr(hid_t obj, const char* name, const char* value) {
  hid_t t = H5Tcopy(H5T_C_S1);
  H5Tset_size(t, std::strlen(value));
  hid_t s = H5Screate(H5S_SCALAR);
  hid_t a = H5Acreate2(obj, name, t, s, H5P_DEFAULT, H5P_DEFAULT);
  H5Awrite(a, t, value);
  H5Aclose(a);
  H5Sclose(s);
  H5Tclose(t);
}

void write_h5_int_attr(hid_t obj, const char* name, int value) {
  hid_t s = H5Screate(H5S_SCALAR);
  hid_t a = H5Acreate2(obj, name, H5T_NATIVE_INT, s, H5P_DEFAULT, H5P_DEFAULT);
  H5Awrite(a, H5T_NATIVE_INT, &value);
  H5Aclose(a);
  H5Sclose(s);
}

void write_h5_double_attr(hid_t obj, const char* name, double value) {
  hid_t s = H5Screate(H5S_SCALAR);
  hid_t a = H5Acreate2(obj, name, H5T_NATIVE_DOUBLE, s, H5P_DEFAULT, H5P_DEFAULT);
  H5Awrite(a, H5T_NATIVE_DOUBLE, &value);
  H5Aclose(a);
  H5Sclose(s);
}

// Synthetic 8x8 S-104 over [61.87, 61.95] x [-32.59, -32.52] with timeRecordInterval=300s
// and 3 UTC frames: 00:00Z (+1.2m), 03:00Z (+2.6m), 06:00Z (+0.4m).
void write_synthetic_s104(const fs::path& out_path) {
  fs::create_directories(out_path.parent_path());
  hid_t f = H5Fcreate(out_path.string().c_str(), H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(f >= 0);

  const int nrows = 8;
  const int ncols = 8;
  const double origin_lon = 61.87;
  const double origin_lat = -32.59;
  const double dx = (61.95 - 61.87) / static_cast<double>(ncols - 1);
  const double dy = (-32.52 - -32.59) / static_cast<double>(nrows - 1);

  write_h5_str_attr(f, "productSpecification", "INT.IHO.S-104.2.0");
  write_h5_int_attr(f, "horizontalCRS", 4326);
  write_h5_int_attr(f, "verticalDatum", 12);
  write_h5_double_attr(f, "westBoundLongitude", 61.87);
  write_h5_double_attr(f, "eastBoundLongitude", 61.95);
  write_h5_double_attr(f, "southBoundLatitude", -32.59);
  write_h5_double_attr(f, "northBoundLatitude", -32.52);

  hid_t wl = H5Gcreate2(f, "/WaterLevel", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  hid_t inst = H5Gcreate2(wl, "WaterLevel.01", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  write_h5_int_attr(inst, "verticalDatum", 12);
  write_h5_int_attr(inst, "timeRecordInterval", 300);
  write_h5_double_attr(inst, "gridOriginLongitude", origin_lon);
  write_h5_double_attr(inst, "gridOriginLatitude", origin_lat);
  write_h5_double_attr(inst, "gridSpacingLongitudinal", dx);
  write_h5_double_attr(inst, "gridSpacingLatitudinal", dy);
  write_h5_int_attr(inst, "numPointsLongitudinal", ncols);
  write_h5_int_attr(inst, "numPointsLatitudinal", nrows);
  write_h5_double_attr(inst, "westBoundLongitude", 61.87);
  write_h5_double_attr(inst, "eastBoundLongitude", 61.95);
  write_h5_double_attr(inst, "southBoundLatitude", -32.59);
  write_h5_double_attr(inst, "northBoundLatitude", -32.52);

  struct WlVal {
    float waterLevelHeight;
    int waterLevelTrend;
  };
  hid_t ct = H5Tcreate(H5T_COMPOUND, sizeof(WlVal));
  H5Tinsert(ct, "waterLevelHeight", HOFFSET(WlVal, waterLevelHeight), H5T_NATIVE_FLOAT);
  H5Tinsert(ct, "waterLevelTrend", HOFFSET(WlVal, waterLevelTrend), H5T_NATIVE_INT);

  const char* names[3] = {"Group_001", "Group_002", "Group_003"};
  const char* times[3] = {"2026-07-01T00:00:00Z", "2026-07-01T03:00:00Z", "2026-07-01T06:00:00Z"};
  const float heights[3] = {1.2f, 2.6f, 0.4f};

  hsize_t dims[2] = {static_cast<hsize_t>(nrows), static_cast<hsize_t>(ncols)};
  for (int k = 0; k < 3; ++k) {
    hid_t grp = H5Gcreate2(inst, names[k], H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
    write_h5_str_attr(grp, "timePoint", times[k]);
    hid_t sp = H5Screate_simple(2, dims, nullptr);
    hid_t ds = H5Dcreate2(grp, "values", ct, sp, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
    std::vector<WlVal> vals(static_cast<std::size_t>(nrows * ncols), WlVal{heights[k], 1});
    H5Dwrite(ds, ct, H5S_ALL, H5S_ALL, H5P_DEFAULT, vals.data());
    H5Dclose(ds);
    H5Sclose(sp);
    H5Gclose(grp);
  }
  H5Tclose(ct);
  H5Gclose(inst);
  H5Gclose(wl);
  H5Fclose(f);
}

// Synthetic 8x8 S-111 over [61.87, 61.95] x [-32.59, -32.52] with timeRecordInterval=300s
// and 3 UTC frames. Strong varied speeds including SCAROW09 seed so thinning is clear.
void write_synthetic_s111(const fs::path& out_path) {
  fs::create_directories(out_path.parent_path());
  hid_t f = H5Fcreate(out_path.string().c_str(), H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT);
  CHECK(f >= 0);

  const int nrows = 8;
  const int ncols = 8;
  const double origin_lon = 61.87;
  const double origin_lat = -32.59;
  const double dx = (61.95 - 61.87) / static_cast<double>(ncols - 1);
  const double dy = (-32.52 - -32.59) / static_cast<double>(nrows - 1);

  write_h5_str_attr(f, "productSpecification", "INT.IHO.S-111.2.0");
  write_h5_int_attr(f, "horizontalCRS", 4326);
  write_h5_double_attr(f, "westBoundLongitude", 61.87);
  write_h5_double_attr(f, "eastBoundLongitude", 61.95);
  write_h5_double_attr(f, "southBoundLatitude", -32.59);
  write_h5_double_attr(f, "northBoundLatitude", -32.52);

  hid_t sc = H5Gcreate2(f, "/SurfaceCurrent", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  hid_t inst = H5Gcreate2(sc, "SurfaceCurrent.01", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
  write_h5_int_attr(inst, "timeRecordInterval", 300);
  write_h5_double_attr(inst, "gridOriginLongitude", origin_lon);
  write_h5_double_attr(inst, "gridOriginLatitude", origin_lat);
  write_h5_double_attr(inst, "gridSpacingLongitudinal", dx);
  write_h5_double_attr(inst, "gridSpacingLatitudinal", dy);
  write_h5_int_attr(inst, "numPointsLongitudinal", ncols);
  write_h5_int_attr(inst, "numPointsLatitudinal", nrows);
  write_h5_double_attr(inst, "westBoundLongitude", 61.87);
  write_h5_double_attr(inst, "eastBoundLongitude", 61.95);
  write_h5_double_attr(inst, "southBoundLatitude", -32.59);
  write_h5_double_attr(inst, "northBoundLatitude", -32.52);

  struct ScVal {
    float surfaceCurrentSpeed;
    float surfaceCurrentDirection;
  };
  hid_t ct = H5Tcreate(H5T_COMPOUND, sizeof(ScVal));
  H5Tinsert(ct, "surfaceCurrentSpeed", HOFFSET(ScVal, surfaceCurrentSpeed), H5T_NATIVE_FLOAT);
  H5Tinsert(ct, "surfaceCurrentDirection", HOFFSET(ScVal, surfaceCurrentDirection), H5T_NATIVE_FLOAT);

  const char* names[3] = {"Group_001", "Group_002", "Group_003"};
  const char* times[3] = {"2026-07-01T00:00:00Z", "2026-07-01T03:00:00Z", "2026-07-01T06:00:00Z"};
  const float base_dirs[3] = {45.0f, 180.0f, 315.0f};

  hsize_t dims[2] = {static_cast<hsize_t>(nrows), static_cast<hsize_t>(ncols)};
  for (int k = 0; k < 3; ++k) {
    hid_t grp = H5Gcreate2(inst, names[k], H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
    write_h5_str_attr(grp, "timePoint", times[k]);
    hid_t sp = H5Screate_simple(2, dims, nullptr);
    hid_t ds = H5Dcreate2(grp, "values", ct, sp, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
    std::vector<ScVal> vals(static_cast<std::size_t>(nrows * ncols));
    for (int r = 0; r < nrows; ++r) {
      for (int c = 0; c < ncols; ++c) {
        const float spd = (r == 2 && c == 2) ? 14.0f : (2.5f + 0.4f * static_cast<float>((r + c) % 4));
        vals[static_cast<std::size_t>(r * ncols + c)] = ScVal{spd, base_dirs[k]};
      }
    }
    H5Dwrite(ds, ct, H5S_ALL, H5S_ALL, H5P_DEFAULT, vals.data());
    H5Dclose(ds);
    H5Sclose(sp);
    H5Gclose(grp);
  }
  H5Tclose(ct);
  H5Gclose(inst);
  H5Gclose(sc);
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
  RunResult rr;
  rr.exit_code = proc.exitCode();
  rr.stderr_text = proc.readAllStandardError().toStdString();
  return rr;
}

std::size_t diff_pixels(const QImage& a, const QImage& b) {
  if (a.size() != b.size()) return static_cast<std::size_t>(-1);
  const QImage ia = a.convertToFormat(QImage::Format_ARGB32);
  const QImage ib = b.convertToFormat(QImage::Format_ARGB32);
  std::size_t diff = 0;
  for (int y = 0; y < ia.height(); ++y) {
    const QRgb* pa = reinterpret_cast<const QRgb*>(ia.constScanLine(y));
    const QRgb* pb = reinterpret_cast<const QRgb*>(ib.constScanLine(y));
    for (int x = 0; x < ia.width(); ++x) {
      if (pa[x] != pb[x]) ++diff;
    }
  }
  return diff;
}

void maybe_export(const fs::path& src_png, const char* out_name) {
  const char* out_dir = std::getenv("S100_VIEWER_GRIDDED_OUT_DIR");
  if (!out_dir || !*out_dir) return;
  fs::create_directories(out_dir);
  fs::copy_file(src_png, fs::path(out_dir) / out_name, fs::copy_options::overwrite_existing);
}

}  // namespace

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
  const fs::path tmp =
      fs::temp_directory_path() / ("s100_viewer_gtt_" + std::to_string(stamp));
  fs::remove_all(tmp);
  fs::create_directories(tmp);

  const fs::path synth_s104 = tmp / "synth/104GTT0001.h5";
  const fs::path synth_s111 = tmp / "synth/111GTT0001.h5";
  write_synthetic_s104(synth_s104);
  write_synthetic_s111(synth_s111);

  const fs::path exset_dir = tmp / "exset";
  build_signed_exset(
      exset_dir,
      {
          ExSetEntry{"S-101", "101", "101AA00DS0003.000", s101_cell, 9, 0,
                     61.85, 61.97, -32.61, -32.50, 180000, 22000},
          ExSetEntry{"S-104", "104", "104GTT0001.h5", synth_s104, 1, 0,
                     61.87, 61.95, -32.59, -32.52, 500000, 1000},
          ExSetEntry{"S-111", "111", "111GTT0001.h5", synth_s111, 1, 0,
                     61.87, 61.95, -32.59, -32.52, 500000, 1000},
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
  CHECK(db.import_exchange_set(exset_dir, rep, &err));
  CHECK(rep.ok);
  CHECK(db.index().size() == 3);

  const QString db_arg = QString::fromStdString(db_dir.string());
  const QString bbox = QStringLiteral("61.86,-32.60,61.96,-32.51");

  // -------------------------------------------------------------------------
  // 1. CLI validation: invalid --display-time / --s111-rmax must exit 2
  // -------------------------------------------------------------------------
  {
    const auto r1 = run_viewer(viewer_exe, {"--sysdb", db_arg, "--display-time", "not-a-date"});
    CHECK(r1.exit_code == 2);
    CHECK(!r1.stderr_text.empty());

    const auto r2 = run_viewer(viewer_exe, {"--sysdb", db_arg, "--display-time", "2026-02-30T00:00:00Z"});
    CHECK(r2.exit_code == 2);
    CHECK(!r2.stderr_text.empty());

    const auto r3 = run_viewer(viewer_exe, {"--sysdb", db_arg, "--s111-rmax", "0"});
    CHECK(r3.exit_code == 2);
    CHECK(!r3.stderr_text.empty());

    const auto r4 = run_viewer(viewer_exe, {"--sysdb", db_arg, "--s111-rmax", "1.5"});
    CHECK(r4.exit_code == 2);
    CHECK(!r4.stderr_text.empty());

    const auto r5 = run_viewer(viewer_exe, {"--sysdb", db_arg, "--s111-rmax", "abc"});
    CHECK(r5.exit_code == 2);
    CHECK(!r5.stderr_text.empty());
  }

  // -------------------------------------------------------------------------
  // 2. Scene 1 & Scene 2: S-111 dense vs S-98 Appendix G thinned
  // -------------------------------------------------------------------------
  const fs::path png_dense = tmp / "gridded_s111_dense.png";
  const fs::path png_thinned = tmp / "gridded_s111_thinned.png";

  {
    // Loose Rmax=1.0 at 1:50000 -> low/no thinning, dense S-111 arrows over S-101
    const auto r = run_viewer(
        viewer_exe,
        {"--sysdb", db_arg, "--bbox", bbox, "--view-scale", "45000",
         "--overlays-off", "all", "--overlays-on", "s111",
         "--display-time", "2026-07-01T00:00:00Z", "--s111-rmax", "1.0",
         "--snapshot", QString::fromStdString(png_dense.string())});
    CHECK(r.exit_code == 0);
  }
  {
    // Tighter Rmax=0.20 at 1:50000 -> Appendix G thinned S-111 arrows
    const auto r = run_viewer(
        viewer_exe,
        {"--sysdb", db_arg, "--bbox", bbox, "--view-scale", "45000",
         "--overlays-off", "all", "--overlays-on", "s111",
         "--display-time", "2026-07-01T00:00:00Z", "--s111-rmax", "0.20",
         "--snapshot", QString::fromStdString(png_thinned.string())});
    CHECK(r.exit_code == 0);
  }

  const QImage img_dense(QString::fromStdString(png_dense.string()));
  const QImage img_thinned(QString::fromStdString(png_thinned.string()));
  CHECK(!img_dense.isNull());
  CHECK(!img_thinned.isNull());
  CHECK(img_dense.width() == 1280 && img_dense.height() == 800);
  CHECK(img_thinned.width() == 1280 && img_thinned.height() == 800);
  const std::size_t diff_thin = diff_pixels(img_dense, img_thinned);
  std::printf("diff_dense_vs_thinned=%zu\n", diff_thin);
  CHECK(diff_thin > 500);

  // -------------------------------------------------------------------------
  // 3. Scene 3 & Scene 4: S-98 §13.2 valid window vs expired suppression + Pick consistency
  // -------------------------------------------------------------------------
  const fs::path png_valid = tmp / "gridded_time_valid.png";
  const fs::path png_suppressed = tmp / "gridded_time_suppressed.png";
  const fs::path pick_valid = tmp / "pick_valid.txt";
  const fs::path pick_suppressed = tmp / "pick_suppressed.txt";

  {
    // 02:55:00Z is between 00:00Z and 03:00Z -> must select immediately preceding frame 0 (00:00Z)!
    const auto r = run_viewer(
        viewer_exe,
        {"--sysdb", db_arg, "--bbox", bbox, "--view-scale", "45000",
         "--overlays-off", "all", "--overlays-on", "s104,s111",
         "--display-time", "2026-07-01T02:55:00Z", "--s111-rmax", "0.5",
         "--pick", "61.91,-32.555",
         "--dump-pick-report", QString::fromStdString(pick_valid.string()),
         "--snapshot", QString::fromStdString(png_valid.string())});
    CHECK(r.exit_code == 0);
  }
  {
    // 06:05:00Z == t_last (06:00Z) + 300s -> strict '<' expired -> S-104 & S-111 suppressed!
    const auto r = run_viewer(
        viewer_exe,
        {"--sysdb", db_arg, "--bbox", bbox, "--view-scale", "45000",
         "--overlays-off", "all", "--overlays-on", "s104,s111",
         "--display-time", "2026-07-01T06:05:00Z", "--s111-rmax", "0.5",
         "--pick", "61.91,-32.555",
         "--dump-pick-report", QString::fromStdString(pick_suppressed.string()),
         "--snapshot", QString::fromStdString(png_suppressed.string())});
    CHECK(r.exit_code == 0);
  }

  const QImage img_valid(QString::fromStdString(png_valid.string()));
  const QImage img_suppressed(QString::fromStdString(png_suppressed.string()));
  CHECK(!img_valid.isNull());
  CHECK(!img_suppressed.isNull());
  CHECK(img_valid.width() == 1280 && img_valid.height() == 800);
  CHECK(img_suppressed.width() == 1280 && img_suppressed.height() == 800);
  const std::size_t diff_time = diff_pixels(img_valid, img_suppressed);
  std::printf("diff_valid_vs_suppressed=%zu\n", diff_time);
  CHECK(diff_time > 5000);

  // Pick Report consistency check: valid has S-104 (at 00:00Z, NOT 03:00Z!) & S-111;
  // suppressed has neither S-104 nor S-111 while S-101 remains intact.
  const std::string pv_txt = read_file(pick_valid);
  const std::string ps_txt = read_file(pick_suppressed);
  CHECK(pv_txt.find("S-104") != std::string::npos);
  CHECK(pv_txt.find("S-111") != std::string::npos);
  CHECK(pv_txt.find("2026-07-01T00:00:00Z") != std::string::npos);
  CHECK(pv_txt.find("2026-07-01T03:00:00Z") == std::string::npos);
  CHECK(ps_txt.find("S-104") == std::string::npos);
  CHECK(ps_txt.find("S-111") == std::string::npos);
  CHECK(ps_txt.find("Cursor Pick Report") != std::string::npos);
  CHECK(ps_txt.find("[prio ") != std::string::npos);
  CHECK(ps_txt.find("No features at cursor.") == std::string::npos);

  maybe_export(png_dense, "gridded_s111_dense.png");
  maybe_export(png_thinned, "gridded_s111_thinned.png");
  maybe_export(png_valid, "gridded_time_valid.png");
  maybe_export(png_suppressed, "gridded_time_suppressed.png");

  std::error_code ec;
  fs::remove_all(tmp, ec);

  if (g_failures > 0) {
    std::fprintf(stderr, "viewer_gridded_temporal_thinning: %d failure(s)\n", g_failures);
    return 1;
  }
  std::printf("viewer_gridded_temporal_thinning: PASS\n");
  return 0;
}
