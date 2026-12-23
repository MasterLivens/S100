// Offscreen Qt6 Viewer CTest for IHO-S100-UPDATE-STATUS-REPORT (S-98 Appendix C).
// Verifies:
//   - Strict CLI validation (exit code 2 + stderr on invalid --update-status-report,
//     invalid --report-date, invalid --completeness-product, missing/unreadable --s128-ref)
//   - --dump-update-status-report deterministic ENC & ENP headers, summary counts,
//     Data Server tables, and single-product S-124 completeness output
//   - 4 required 1280x800 scenes exported when S100_VIEWER_UPDATE_STATUS_OUT_DIR is set:
//       1. usr_default_hidden.png    (default --sysdb, panel hidden)
//       2. usr_enc_report.png        (--update-status-report enc, Up to Date / Not Up to Date / Withdrawn / Unknown)
//       3. usr_enp_completeness.png  (--update-status-report enp --completeness-product S-124)
//       4. usr_night_panel.png       (--palette Night --update-status-report enc; Night panel luma < 60)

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
    const std::string ver = "2.0.0";
    ds_xml << "  <S100XC:datasetDiscoveryMetadata>\n"
           << "    <S100XC:S100_DatasetDiscoveryMetadata>\n"
           << "      <S100XC:fileName>file:/" << e.product_dir << "/" << e.filename << "</S100XC:fileName>\n"
           << "      <S100XC:purpose>newEdition</S100XC:purpose>\n"
           << "      <S100XC:editionNumber>" << e.edition << "</S100XC:editionNumber>\n"
           << "      <S100XC:updateNumber>" << e.update << "</S100XC:updateNumber>\n"
           << "      <S100XC:issueDate>2026-03-01</S100XC:issueDate>\n"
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
      << "  <S100XC:identifier><S100XC:identifier>TEST-USR-EXSET</S100XC:identifier></S100XC:identifier>\n"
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
  const fs::path s101_cell2 = root / "testdata/s101/101AA00DS0004.000";
  const fs::path s102_file = root / "testdata/s102/synthetic_qbc_multigrid_vd_4326.h5";
  const fs::path s104_file = root / "testdata/s104/synthetic_waterlevel_4326.h5";
  const fs::path s111_file = root / "testdata/s111/synthetic_current_4326.h5";
  const fs::path sa_crt = root / "testdata/s101/signatures/keys/test_sa.crt";
  check(fs::exists(s101_cell), "s101 cell 3 exists");
  check(fs::exists(s101_cell2), "s101 cell 4 exists");
  check(fs::exists(s102_file), "s102 fixture exists");
  check(fs::exists(s104_file), "s104 fixture exists");
  check(fs::exists(s111_file), "s111 fixture exists");
  check(fs::exists(sa_crt), "sa_crt exists");

  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const fs::path tmp = fs::temp_directory_path() / ("s100_viewer_usr_" + std::to_string(stamp));
  fs::remove_all(tmp);
  fs::create_directories(tmp);

  // Synthetic S-124 GML warning inside 101AA00DS0003 bbox
  const fs::path s124_gml = tmp / "124NW0001.gml";
  write_file(s124_gml, R"(<?xml version="1.0" encoding="UTF-8"?>
<S124:Dataset xmlns:S124="http://www.iho.int/S124/2.0"
              xmlns:gml="http://www.opengis.net/gml/3.2"
              productId="S-124">
  <S124:NavigationalWarning gml:id="NW-INFORCE-01">
    <S124:title>Shoal Reported</S124:title>
    <S124:message>Shoal reported near channel entrance.</S124:message>
    <S124:warningType>Coastal Navigational Warning</S124:warningType>
    <S124:producer>UKHO</S124:producer>
    <S124:series>NAVAREA IV</S124:series>
    <S124:publicationTime>2026-03-01T00:00:00Z</S124:publicationTime>
    <S124:receivedTime>2026-03-01T00:10:00Z</S124:receivedTime>
    <S124:geometry>
      <gml:Polygon srsName="EPSG:4326">
        <gml:exterior><gml:LinearRing>
          <gml:posList>61.885 -32.575 61.905 -32.575 61.905 -32.555 61.885 -32.555 61.885 -32.575</gml:posList>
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
                     61.86, 61.96, -32.60, -32.51, 0, 0},
          ExSetEntry{"S-101", "101", "101AA00DS0004.000", s101_cell2, 9, 0,
                     61.86, 61.96, -32.60, -32.51, 0, 0},
          ExSetEntry{"S-102", "102", "102USR0001.h5", s102_file, 1, 0,
                     61.86, 61.96, -32.60, -32.51, 500000, 1000},
          ExSetEntry{"S-104", "104", "104USR0001.h5", s104_file, 1, 0,
                     61.86, 61.96, -32.60, -32.51, 500000, 1000},
          ExSetEntry{"S-111", "111", "111USR0001.h5", s111_file, 1, 0,
                     61.86, 61.96, -32.60, -32.51, 500000, 1000},
          ExSetEntry{"S-124", "124", "124NW0001.gml", s124_gml, 1, 0,
                     61.86, 61.96, -32.60, -32.51, 0, 0},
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
  check(db.index().size() == 6, "sysdb has 6 datasets");

  // S-128 mixed reference:
  //   101AA00DS0003 -> Ed 9 Upd 0 (Up to Date)
  //   101AA00DS0004 -> Ed 2 Upd 0 (Not Up to Date: version lag)
  //   102USR0001    -> Withdrawn
  //   104USR0001    -> NOT listed (Unknown)
  //   111USR0001    -> Ed 1 (Up to Date)
  //   124NW0001     -> Ed 1 (Up to Date)
  //   124NW0002     -> Catalogued but NOT installed (Missing in S-124 completeness!)
  const fs::path s128_ref = tmp / "s128_ref.xml";
  write_file(s128_ref, R"(<?xml version="1.0" encoding="UTF-8"?>
<S128:CatalogueOfNauticalProducts xmlns:S128="http://www.iho.int/S128/2.0">
  <S128:dataServer>PRIMAR</S128:dataServer>
  <S128:issueDate>2026-03-15</S128:issueDate>
  <S128:ElectronicProduct>
    <S128:productIdentifier>S-101</S128:productIdentifier>
    <S128:datasetName>101AA00DS0003.000</S128:datasetName>
    <S128:editionNumber>9</S128:editionNumber>
    <S128:updateNumber>0</S128:updateNumber>
  </S128:ElectronicProduct>
  <S128:ElectronicProduct>
    <S128:productIdentifier>S-101</S128:productIdentifier>
    <S128:datasetName>101AA00DS0004.000</S128:datasetName>
    <S128:editionNumber>10</S128:editionNumber>
    <S128:updateNumber>0</S128:updateNumber>
  </S128:ElectronicProduct>
  <S128:ElectronicProduct>
    <S128:productIdentifier>S-102</S128:productIdentifier>
    <S128:datasetName>102USR0001.h5</S128:datasetName>
    <S128:editionNumber>1</S128:editionNumber>
    <S128:dataServer>IC-ENC</S128:dataServer>
    <S128:status>withdrawn</S128:status>
  </S128:ElectronicProduct>
  <S128:ElectronicProduct>
    <S128:productIdentifier>S-111</S128:productIdentifier>
    <S128:datasetName>111USR0001.h5</S128:datasetName>
    <S128:editionNumber>0</S128:editionNumber>
  </S128:ElectronicProduct>
  <S128:ElectronicProduct>
    <S128:productIdentifier>S-124</S128:productIdentifier>
    <S128:datasetName>124NW0001.gml</S128:datasetName>
    <S128:editionNumber>0</S128:editionNumber>
  </S128:ElectronicProduct>
  <S128:ElectronicProduct>
    <S128:productIdentifier>S-124</S128:productIdentifier>
    <S128:datasetName>124NW0002.gml</S128:datasetName>
    <S128:editionNumber>1</S128:editionNumber>
  </S128:ElectronicProduct>
</S128:CatalogueOfNauticalProducts>
)");

  const QStringList base_args = {
      QStringLiteral("--sysdb"), QString::fromStdString(db_dir.string()),
      QStringLiteral("--bbox"), QStringLiteral("61.86,-32.60,61.96,-32.51"),
      QStringLiteral("--view-scale"), QStringLiteral("35000"),
  };

  // 1. Strict CLI validation -> exit code 2 + non-empty stderr
  {
    const auto r1 = run_viewer(viewer_bin, base_args + QStringList{"--update-status-report", "invalid"});
    check(r1.exit_code == 2 && !r1.stderr_str.empty(), "bad --update-status-report exits 2");
    const auto r2 = run_viewer(viewer_bin, base_args + QStringList{"--report-date", "2026-02-30"});
    check(r2.exit_code == 2 && !r2.stderr_str.empty(), "bad --report-date exits 2");
    const auto r3 = run_viewer(viewer_bin, base_args + QStringList{"--completeness-product", "S-128"});
    check(r3.exit_code == 2 && !r3.stderr_str.empty(), "bad --completeness-product S-128 exits 2");
    const auto r4 = run_viewer(viewer_bin, base_args + QStringList{"--s128-ref", "/nonexistent_s128_xyz.xml"});
    check(r4.exit_code == 2 && !r4.stderr_str.empty(), "missing --s128-ref file exits 2");
  }

  fs::path out_dir = tmp / "shots";
  if (const char* env_dir = std::getenv("S100_VIEWER_UPDATE_STATUS_OUT_DIR");
      env_dir && env_dir[0] != '\0') {
    out_dir = fs::path(env_dir);
  }
  fs::create_directories(out_dir);

  const fs::path shot1 = out_dir / "usr_default_hidden.png";
  const fs::path shot2 = out_dir / "usr_enc_report.png";
  const fs::path shot3 = out_dir / "usr_enp_completeness.png";
  const fs::path shot4 = out_dir / "usr_night_panel.png";
  const fs::path dump_enc = tmp / "usr_enc.txt";
  const fs::path dump_enp = tmp / "usr_enp.txt";

  // Scene 1: Default hidden baseline (zero regression)
  {
    QStringList args = base_args;
    args << "--palette" << "Day"
         << "--snapshot" << QString::fromStdString(shot1.string());
    const auto r = run_viewer(viewer_bin, args);
    check(r.exit_code == 0, "scene 1 exit 0");
  }

  // Scene 2: ENC Update Status Report panel + dump
  {
    QStringList args = base_args;
    args << "--palette" << "Day"
         << "--update-status-report" << "enc"
         << "--s128-ref" << QString::fromStdString(s128_ref.string())
         << "--report-date" << "2026-03-25"
         << "--vessel-name" << "MV AURORA"
         << "--vessel-id" << "IMO-9123456"
         << "--dump-update-status-report" << QString::fromStdString(dump_enc.string())
         << "--snapshot" << QString::fromStdString(shot2.string());
    const auto r = run_viewer(viewer_bin, args);
    check(r.exit_code == 0, "scene 2 exit 0");
  }

  // Scene 3: ENP Update Status Report + S-124 completeness panel + dump
  {
    QStringList args = base_args;
    args << "--palette" << "Day"
         << "--update-status-report" << "enp"
         << "--s128-ref" << QString::fromStdString(s128_ref.string())
         << "--completeness-product" << "S-124"
         << "--report-date" << "2026-03-25"
         << "--vessel-name" << "MV AURORA"
         << "--vessel-id" << "IMO-9123456"
         << "--dump-update-status-report" << QString::fromStdString(dump_enp.string())
         << "--snapshot" << QString::fromStdString(shot3.string());
    const auto r = run_viewer(viewer_bin, args);
    check(r.exit_code == 0, "scene 3 exit 0");
  }

  // Scene 4: Night palette with ENC Update Status Report panel
  {
    QStringList args = base_args;
    args << "--palette" << "Night"
         << "--update-status-report" << "enc"
         << "--s128-ref" << QString::fromStdString(s128_ref.string())
         << "--report-date" << "2026-03-25"
         << "--vessel-name" << "MV AURORA"
         << "--vessel-id" << "IMO-9123456"
         << "--snapshot" << QString::fromStdString(shot4.string());
    const auto r = run_viewer(viewer_bin, args);
    check(r.exit_code == 0, "scene 4 exit 0");
  }

  // Verify dumped ENC & ENP reports
  {
    const std::string enc_txt = read_file(dump_enc);
    const std::string enp_txt = read_file(dump_enp);
    check(enc_txt.find("ENC Update Status Report") != std::string::npos, "ENC report header");
    check(enc_txt.find("MV AURORA") != std::string::npos, "ENC vessel name");
    check(enc_txt.find("IMO-9123456") != std::string::npos, "ENC vessel id");
    check(enc_txt.find("Up to Date:     1/4") != std::string::npos, "ENC 1/4 Up to Date");
    check(enc_txt.find("Not Up to Date: 1/4") != std::string::npos, "ENC 1/4 Not Up to Date");
    check(enc_txt.find("Withdrawn:      1/4") != std::string::npos, "ENC 1/4 Withdrawn");
    check(enc_txt.find("Unknown:        1/4") != std::string::npos, "ENC 1/4 Unknown");
    check(enc_txt.find("Data Server: PRIMAR") != std::string::npos, "ENC PRIMAR table");
    check(enc_txt.find("Data Server: IC-ENC") != std::string::npos, "ENC IC-ENC table");
    check(enc_txt.find("111USR0001") == std::string::npos, "ENC excludes S-111");

    check(enp_txt.find("ENP Update Status Report") != std::string::npos, "ENP report header");
    check(enp_txt.find("Up to Date:     2/2") != std::string::npos, "ENP 2/2 Up to Date");
    check(enp_txt.find("Missing (Completeness, S-124): 1") != std::string::npos, "ENP S-124 missing count");
    check(enp_txt.find("124NW0002.gml") != std::string::npos, "ENP S-124 missing item listed");
    check(enp_txt.find("101AA00DS0003") == std::string::npos, "ENP excludes S-101");
  }

  // Verify 4 screenshots dimensions, pixel diffs, and Night panel luminance
  QImage im1(QString::fromStdString(shot1.string()));
  QImage im2(QString::fromStdString(shot2.string()));
  QImage im3(QString::fromStdString(shot3.string()));
  QImage im4(QString::fromStdString(shot4.string()));
  check(!im1.isNull() && im1.width() == 1280 && im1.height() == 800, "scene 1 is 1280x800");
  check(!im2.isNull() && im2.width() == 1280 && im2.height() == 800, "scene 2 is 1280x800");
  check(!im3.isNull() && im3.width() == 1280 && im3.height() == 800, "scene 3 is 1280x800");
  check(!im4.isNull() && im4.width() == 1280 && im4.height() == 800, "scene 4 is 1280x800");

  const std::size_t diff12 = diff_pixels_in_rect(im1, im2, 950, 80, 1275, 760);
  const std::size_t diff23 = diff_pixels_in_rect(im2, im3, 950, 80, 1275, 760);
  const double night_luma = mean_luma_in_rect(im4, 965, 85, 1275, 760);
  std::printf("viewer_update_status_report: diff12=%zu diff23=%zu night_panel_luma=%.2f\n",
              diff12, diff23, night_luma);
  check(diff12 > 5000, "clear pixel diff between scene 1 (hidden) and scene 2 (ENC panel)");
  check(diff23 > 500, "clear pixel diff between scene 2 (ENC) and scene 3 (ENP completeness)");
  check(night_luma < 60.0, "Night Update Status Report panel mean luminance < 60");

  fs::remove_all(tmp);

  if (g_failures > 0) {
    std::fprintf(stderr, "viewer_update_status_report: %d failure(s)\n", g_failures);
    return 1;
  }
  std::printf("viewer_update_status_report: ALL CHECKS PASSED\n");
  return 0;
}
