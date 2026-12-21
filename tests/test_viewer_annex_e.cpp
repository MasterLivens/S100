#include "../src/viewer/annex_e_viewer.hpp"
#include "s100/dataset_masks.hpp"
#include "s100/dataset_render_plan.hpp"
#include "s100/dataset_selection.hpp"
#include "s100/s100.hpp"
#include "s100/security/trust_store.hpp"
#include "s100/sysdb.hpp"

#include <QApplication>
#include <QImage>
#include <QPainter>
#include <QProcess>
#include <QProcessEnvironment>

#include <openssl/evp.h>
#include <openssl/pem.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

void fail(const char* file, int line, const char* expr) {
  std::fprintf(stderr, "FAIL %s:%d %s\n", file, line, expr);
  std::exit(1);
}
#define CHECK(x) do { if (!(x)) fail(__FILE__, __LINE__, #x); } while (0)

fs::path src_root() { return fs::path(S100_SOURCE_DIR); }
fs::path sig_root() { return src_root() / "testdata/s101/signatures"; }

std::string read_file(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  CHECK(in.good());
  return std::string(std::istreambuf_iterator<char>(in), {});
}

void write_file(const fs::path& p, const std::string& bytes) {
  fs::create_directories(p.parent_path());
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  CHECK(out.good());
  out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  CHECK(out.good());
}

std::string b64_encode(const unsigned char* data, std::size_t len) {
  std::string out(((len + 2) / 3) * 4, '\0');
  const int n = EVP_EncodeBlock(reinterpret_cast<unsigned char*>(out.data()), data,
                                static_cast<int>(len));
  CHECK(n >= 0);
  out.resize(static_cast<std::size_t>(n));
  return out;
}

std::string sign_bytes(const std::string& data) {
  const std::string pem = read_file(sig_root() / "keys" / "test_ds_TEST-ONLY.pem");
  BIO* bio = BIO_new_mem_buf(pem.data(), static_cast<int>(pem.size()));
  CHECK(bio != nullptr);
  EVP_PKEY* key = PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr);
  BIO_free(bio);
  CHECK(key != nullptr);

  EVP_MD_CTX* ctx = EVP_MD_CTX_new();
  CHECK(ctx != nullptr);
  CHECK(EVP_DigestSignInit(ctx, nullptr, EVP_sha384(), nullptr, key) == 1);
  CHECK(EVP_DigestSignUpdate(ctx, data.data(), data.size()) == 1);
  std::size_t sig_len = 0;
  CHECK(EVP_DigestSignFinal(ctx, nullptr, &sig_len) == 1);
  std::vector<unsigned char> sig(sig_len);
  CHECK(EVP_DigestSignFinal(ctx, sig.data(), &sig_len) == 1);
  sig.resize(sig_len);
  EVP_MD_CTX_free(ctx);
  EVP_PKEY_free(key);
  return b64_encode(sig.data(), sig.size());
}

s100::security::TrustStore test_trust() {
  return s100::security::TrustStore::for_tests(sig_root() / "keys" / "test_sa.crt");
}

s100::security::VerifyOptions test_verify_options() {
  s100::security::VerifyOptions opts;
  opts.verify_time = std::chrono::system_clock::from_time_t(static_cast<std::time_t>(1768435200));
  opts.test_mode = true;
  return opts;
}

std::string certificates_block() {
  const std::string sign = read_file(sig_root() / "positive" / "CATALOG.SIGN");
  const auto p0 = sign.find("<S100SE:certificates>");
  const auto p1 = sign.find("</S100SE:certificates>");
  CHECK(p0 != std::string::npos && p1 != std::string::npos);
  return sign.substr(p0, p1 - p0 + std::string("</S100SE:certificates>").size());
}

struct CellEntry {
  std::string filename;
  fs::path source_file;
  int edition{1};
  std::uint64_t opt_scale{0};
  std::uint64_t min_scale{0};
  double west{0}, south{0}, east{0}, north{0};
};

std::string rect_poslist(double w, double s, double e, double n) {
  std::ostringstream os;
  os << w << " " << s << " " << e << " " << s << " " << e << " " << n << " " << w << " " << n
     << " " << w << " " << s;
  return os.str();
}

void build_signed_exchange_set(const fs::path& ex_dir, const std::vector<CellEntry>& cells) {
  fs::remove_all(ex_dir);
  fs::create_directories(ex_dir / "cells");
  const std::string certs = certificates_block();

  std::ostringstream xml;
  xml << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
      << "<S100XC:S100_ExchangeCatalogue "
      << "xmlns:S100XC=\"http://www.iho.int/s100/xc/5.2\" "
      << "xmlns:S100SE=\"http://www.iho.int/s100/se/5.2\" "
      << "xmlns:gex=\"http://standards.iso.org/iso/19115/-3/gex/1.0\" "
      << "xmlns:gml=\"http://www.opengis.net/gml/3.2\">\n"
      << "  <S100XC:identifier>\n"
      << "    <S100XC:identifier>test:viewer_annex_e</S100XC:identifier>\n"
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
        << "        <S100XC:boundingPolygon><S100XC:polygon><gml:Polygon gml:id=\"poly\"><gml:exterior><gml:LinearRing>"
        << "<gml:posList>" << rect_poslist(c.west, c.south, c.east, c.north) << "</gml:posList>"
        << "</gml:LinearRing></gml:exterior></gml:Polygon></S100XC:polygon></S100XC:boundingPolygon>\n"
        << "        <S100XC:optimumDisplayScale>" << c.opt_scale << "</S100XC:optimumDisplayScale>\n"
        << "        <S100XC:minimumDisplayScale>" << c.min_scale << "</S100XC:minimumDisplayScale>\n"
        << "      </S100XC:dataCoverage>\n"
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
}

int run_viewer(const QString& viewer_bin, const QStringList& args, QString* stderr_out = nullptr) {
  QProcess proc;
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert("QT_QPA_PLATFORM", "offscreen");
  env.insert("QT_OPENGL", "software");
  proc.setProcessEnvironment(env);
  proc.start(viewer_bin, args);
  CHECK(proc.waitForStarted(15000));
  CHECK(proc.waitForFinished(60000));
  CHECK(proc.exitStatus() == QProcess::NormalExit);
  if (stderr_out) *stderr_out = QString::fromUtf8(proc.readAllStandardError());
  return proc.exitCode();
}

std::size_t count_diff_pixels(const QImage& a, const QImage& b) {
  CHECK(a.size() == b.size());
  const QImage ia = a.convertToFormat(QImage::Format_RGBA8888);
  const QImage ib = b.convertToFormat(QImage::Format_RGBA8888);
  std::size_t diff = 0;
  for (int y = 0; y < ia.height(); ++y) {
    const auto* pa = reinterpret_cast<const std::uint32_t*>(ia.constScanLine(y));
    const auto* pb = reinterpret_cast<const std::uint32_t*>(ib.constScanLine(y));
    for (int x = 0; x < ia.width(); ++x) {
      if (pa[x] != pb[x]) ++diff;
    }
  }
  return diff;
}

bool color_near(const QColor& a, const QColor& b, int tol = 12) {
  return std::abs(a.red() - b.red()) <= tol && std::abs(a.green() - b.green()) <= tol &&
         std::abs(a.blue() - b.blue()) <= tol;
}

s100::Ring rect_ring(double w, double s, double e, double n) {
  s100::Ring r;
  r.points = {{w, s}, {e, s}, {e, n}, {w, n}, {w, s}};
  return r;
}

/** MUST 2 & MUST 3: Non-point mask clipping, interior-hole visibility, overlapping-mask non-XOR,
 *  point culling, interior-hole point survival, and MultiPoint partial visible_points rendering. */
void test_mask_clip_hole_overlap_and_points(const fs::path& out_dir) {
  const s100::Bounds vp_bounds{0.0, 0.0, 10.0, 10.0, true};
  const QRectF r(0, 0, 640, 640);
  auto to_screen = [&](double lon, double lat) -> QPointF {
    const double x = (lon - vp_bounds.west) / (vp_bounds.east - vp_bounds.west) * r.width();
    const double y = (vp_bounds.north - lat) / (vp_bounds.north - vp_bounds.south) * r.height();
    return QPointF(x, y);
  };

  // Mask for S-101:SMALL:
  //   poly A = [2,2..8,8] with interior hole [4,4..6,6]
  //   poly B = [6.5,2..9,8] (overlaps poly A on [6.5,2..8,8]!)
  s100::MaskAssignmentResult masks;
  {
    s100::DatasetMask m_small;
    m_small.dataset_key = "S-101:SMALL";
    s100::MaskPolygon mp_a;
    mp_a.rings.push_back(rect_ring(2.0, 2.0, 8.0, 8.0));
    mp_a.rings.push_back(rect_ring(4.0, 4.0, 6.0, 6.0));
    m_small.mask.polygons.push_back(mp_a);

    s100::MaskPolygon mp_b;
    mp_b.rings.push_back(rect_ring(6.5, 2.0, 9.0, 8.0));
    m_small.mask.polygons.push_back(mp_b);
    masks.dataset_masks.push_back(m_small);

    s100::DatasetMask m_a;
    m_a.dataset_key = "S-101:LARGE_A";
    masks.dataset_masks.push_back(m_a);

    s100::DatasetMask m_b;
    m_b.dataset_key = "S-101:LARGE_B";
    masks.dataset_masks.push_back(m_b);
  }

  s100::Dataset ds_small, ds_a, ds_b;
  s100::DrawingInstructions di_small, di_a, di_b;

  // SMALL: area [0,0..10,10] (id=1), line y=5 x=[0..10] (id=2),
  // masked point (3,3) (id=3), unmasked point (1,3) (id=4), hole point (5,5) (id=5),
  // MultiPoint [(1,7,12.3) outside, (3,7,8.4) inside solid mask, (5,4.5,15.6) inside hole] (id=6).
  {
    s100::Feature fa;
    fa.id = 1;
    fa.feature_type = "DEPARE";
    fa.geometry.kind = s100::GeometryKind::Polygon;
    fa.geometry.polygon.push_back(rect_ring(0.0, 0.0, 10.0, 10.0));
    ds_small.features.push_back(fa);
    s100::DrawingInstruction ia;
    ia.kind = s100::DrawingInstruction::Kind::Area;
    ia.feature_id = 1;
    ia.fill_ref = "SMALL_BLUE";
    ia.drawing_priority = 1;
    di_small.push_back(ia);

    s100::Feature fl;
    fl.id = 2;
    fl.feature_type = "DEPCNT";
    fl.geometry.kind = s100::GeometryKind::LineString;
    fl.geometry.line = {{0.0, 5.0}, {10.0, 5.0}};
    ds_small.features.push_back(fl);
    s100::DrawingInstruction il;
    il.kind = s100::DrawingInstruction::Kind::Line;
    il.feature_id = 2;
    il.line_style_ref = "SMALL_YELLOW";
    il.drawing_priority = 2;
    di_small.push_back(il);

    auto add_pt = [&](std::uint64_t fid, double lon, double lat) {
      s100::Feature fp;
      fp.id = fid;
      fp.feature_type = "BOYCAR";
      fp.geometry.kind = s100::GeometryKind::Point;
      fp.geometry.point = {lon, lat};
      ds_small.features.push_back(fp);
      s100::DrawingInstruction ip;
      ip.kind = s100::DrawingInstruction::Kind::Point;
      ip.feature_id = fid;
      ip.symbol_ref = "PT_RED";
      ip.drawing_priority = 5;
      di_small.push_back(ip);
    };
    add_pt(3, 3.0, 3.0);  // inside solid mask -> MUST BE CULLED
    add_pt(4, 1.0, 3.0);  // outside mask -> MUST SURVIVE
    add_pt(5, 5.0, 5.0);  // inside interior hole -> MUST SURVIVE

    s100::Feature fmp;
    fmp.id = 6;
    fmp.feature_type = "SOUNDG";
    fmp.geometry.kind = s100::GeometryKind::MultiPoint;
    fmp.geometry.multipoint = {{1.0, 7.0, 12.3}, {3.0, 7.0, 8.4}, {5.0, 4.5, 15.6}};
    ds_small.features.push_back(fmp);
    s100::DrawingInstruction imp;
    imp.kind = s100::DrawingInstruction::Kind::Point;
    imp.feature_id = 6;
    imp.symbol_ref = "MP_MAGENTA";
    imp.drawing_priority = 6;
    di_small.push_back(imp);
  }

  // LARGE_A area: exterior [2,2..8,8], interior hole [4,4..6,6]
  {
    s100::Feature fa;
    fa.id = 10;
    fa.feature_type = "DEPARE";
    fa.geometry.kind = s100::GeometryKind::Polygon;
    fa.geometry.polygon.push_back(rect_ring(2.0, 2.0, 8.0, 8.0));
    fa.geometry.polygon.push_back(rect_ring(4.0, 4.0, 6.0, 6.0));
    ds_a.features.push_back(fa);
    s100::DrawingInstruction ia;
    ia.kind = s100::DrawingInstruction::Kind::Area;
    ia.feature_id = 10;
    ia.fill_ref = "LARGE_GREEN";
    ia.drawing_priority = 1;
    di_a.push_back(ia);
  }

  // LARGE_B area: [6.5,2..9,8] (overlaps LARGE_A on [6.5,2..8,8])
  {
    s100::Feature fb;
    fb.id = 20;
    fb.feature_type = "DEPARE";
    fb.geometry.kind = s100::GeometryKind::Polygon;
    fb.geometry.polygon.push_back(rect_ring(6.5, 2.0, 9.0, 8.0));
    ds_b.features.push_back(fb);
    s100::DrawingInstruction ib;
    ib.kind = s100::DrawingInstruction::Kind::Area;
    ib.feature_id = 20;
    ib.fill_ref = "LARGE_TEAL";
    ib.drawing_priority = 1;
    di_b.push_back(ib);
  }

  std::vector<s100::RenderDatasetInput> inputs;
  inputs.push_back({"S-101:SMALL", di_small, &ds_small, {}});
  inputs.push_back({"S-101:LARGE_A", di_a, &ds_a, {}});
  inputs.push_back({"S-101:LARGE_B", di_b, &ds_b, {}});

  const auto plan = s100::build_chart_render_plan(inputs, masks);

  // Verify plan culling & MultiPoint Z preservation invariants directly:
  bool saw_pt3 = false, saw_pt4 = false, saw_pt5 = false, saw_mp6 = false;
  for (const auto& item : plan.instructions) {
    if (item.dataset_key == "S-101:SMALL") {
      if (item.instruction.feature_id == 3) saw_pt3 = true;
      if (item.instruction.feature_id == 4) saw_pt4 = true;
      if (item.instruction.feature_id == 5) saw_pt5 = true;
      if (item.instruction.feature_id == 6) {
        saw_mp6 = true;
        CHECK(item.visible_points.size() == 2);
        CHECK(std::fabs(item.visible_points[0].z - 12.3) < 1e-6);
        CHECK(std::fabs(item.visible_points[1].z - 15.6) < 1e-6);
      }
    }
  }
  CHECK(!saw_pt3);
  CHECK(saw_pt4);
  CHECK(saw_pt5);
  CHECK(saw_mp6);

  // Render onto QImage using the exact viewer clip-path helper s100::viewer::build_mask_clip_path.
  const QColor kBg(235, 240, 245);
  const QColor kSmallBlue(30, 120, 220);
  const QColor kSmallYellow(240, 210, 40);
  const QColor kLargeGreen(40, 180, 90);
  const QColor kLargeTeal(30, 150, 150);
  const QColor kPtRed(220, 30, 30);
  const QColor kMpMagenta(210, 30, 210);

  std::map<std::string, const s100::Dataset*> ds_map{
      {"S-101:SMALL", &ds_small},
      {"S-101:LARGE_A", &ds_a},
      {"S-101:LARGE_B", &ds_b},
  };

  QImage img(640, 640, QImage::Format_ARGB32_Premultiplied);
  img.fill(kBg);
  {
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, false);

    std::vector<std::optional<QPainterPath>> clips(plan.dataset_masks.size());
    auto clip_for = [&](std::size_t idx) -> const QPainterPath& {
      if (!clips[idx]) {
        clips[idx] = s100::viewer::build_mask_clip_path(plan.dataset_masks[idx].mask, r, to_screen);
      }
      return *clips[idx];
    };

    auto find_feat = [&](const std::string& dk, std::uint64_t fid) -> const s100::Feature* {
      const auto* ds = ds_map.at(dk);
      for (const auto& f : ds->features)
        if (f.id == fid) return &f;
      return nullptr;
    };

    for (const auto& item : plan.instructions) {
      const auto& di = item.instruction;
      const auto* f = find_feat(item.dataset_key, di.feature_id);
      CHECK(f != nullptr);
      const bool need_clip = item.apply_mask && item.mask_index.has_value() &&
                             plan.mask_for(item) != nullptr;
      if (need_clip) {
        p.save();
        p.setClipPath(clip_for(*item.mask_index), Qt::IntersectClip);
      }
      if (di.kind == s100::DrawingInstruction::Kind::Area) {
        QPainterPath path;
        path.setFillRule(Qt::OddEvenFill);
        for (const auto& ring : f->geometry.polygon) {
          if (ring.points.empty()) continue;
          path.moveTo(to_screen(ring.points[0].lon, ring.points[0].lat));
          for (std::size_t i = 1; i < ring.points.size(); ++i)
            path.lineTo(to_screen(ring.points[i].lon, ring.points[i].lat));
          path.closeSubpath();
        }
        const QColor col = di.fill_ref == "SMALL_BLUE"
                               ? kSmallBlue
                               : (di.fill_ref == "LARGE_GREEN" ? kLargeGreen : kLargeTeal);
        p.fillPath(path, col);
      } else if (di.kind == s100::DrawingInstruction::Kind::Line) {
        p.setPen(QPen(kSmallYellow, 6.0));
        const auto& ln = f->geometry.line;
        p.drawLine(to_screen(ln[0].lon, ln[0].lat), to_screen(ln[1].lon, ln[1].lat));
      } else if (di.kind == s100::DrawingInstruction::Kind::Point) {
        p.setPen(Qt::NoPen);
        p.setBrush(di.symbol_ref == "MP_MAGENTA" ? kMpMagenta : kPtRed);
        if (!item.visible_points.empty()) {
          for (const auto& pt : item.visible_points)
            p.drawEllipse(to_screen(pt.lon, pt.lat), 7.0, 7.0);
        } else {
          p.drawEllipse(to_screen(f->geometry.point.lon, f->geometry.point.lat), 7.0, 7.0);
        }
      }
      if (need_clip) p.restore();
    }
  }

  auto px_at = [&](double lon, double lat) -> QColor {
    const QPointF pt = to_screen(lon, lat);
    return img.pixelColor(static_cast<int>(std::round(pt.x())),
                          static_cast<int>(std::round(pt.y())));
  };

  // MUST 2 assertions:
  CHECK(color_near(px_at(1.0, 1.0), kSmallBlue));
  CHECK(color_near(px_at(1.0, 5.0), kSmallYellow));
  CHECK(color_near(px_at(3.0, 5.0), kLargeGreen));
  CHECK(color_near(px_at(5.0, 5.5), kSmallBlue));
  CHECK(color_near(px_at(5.5, 5.0), kSmallYellow));
  CHECK(!color_near(px_at(7.25, 5.0), kSmallYellow));
  CHECK(!color_near(px_at(7.25, 5.0), kSmallBlue));

  // MUST 3 assertions:
  CHECK(color_near(px_at(3.0, 3.0), kLargeGreen));   // culled point inside solid mask
  CHECK(color_near(px_at(1.0, 3.0), kPtRed));        // surviving outside point
  CHECK(color_near(px_at(5.0, 5.0), kPtRed));        // surviving interior-hole point
  CHECK(color_near(px_at(1.0, 7.0), kMpMagenta));    // MultiPoint outside -> painted
  CHECK(color_near(px_at(3.0, 7.0), kLargeGreen));   // MultiPoint inside solid mask -> NOT painted
  CHECK(color_near(px_at(5.0, 4.5), kMpMagenta));    // MultiPoint inside hole -> painted

  if (!out_dir.empty()) {
    fs::create_directories(out_dir);
    CHECK(img.save(QString::fromStdString((out_dir / "mask_hole_overlap_multipoint.png").string())));
  }
}

}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  CHECK(argc >= 2);
  const QString viewer_bin = QString::fromLocal8Bit(argv[1]);

  fs::path out_dir;
  if (const char* env_out = std::getenv("S100_VIEWER_ANNEX_E_OUT_DIR"); env_out && *env_out) {
    out_dir = fs::path(env_out);
    fs::create_directories(out_dir);
  }

  // Unit check parse_bbox_arg
  {
    s100::Bounds b;
    CHECK(s100::viewer::parse_bbox_arg("1.5,2.5,3.5,4.5", b));
    CHECK(b.valid && std::fabs(b.west - 1.5) < 1e-9 && std::fabs(b.north - 4.5) < 1e-9);
    CHECK(!s100::viewer::parse_bbox_arg("bad", b));
    CHECK(!s100::viewer::parse_bbox_arg("10,0,5,10", b));
    CHECK(!s100::viewer::parse_bbox_arg("0,10,5,5", b));
    CHECK(!s100::viewer::parse_bbox_arg("0,0,200,10", b));
  }

  // MUST 2 & MUST 3: QPainter mask clipping, interior hole, overlap non-XOR, points & MultiPoint.
  test_mask_clip_hole_overlap_and_points(out_dir);

  // Build temporary multi-scale SystemDatabase from two real S-101 cells:
  const fs::path cell3 = src_root() / "testdata/s101/101AA00DS0003.000";
  const fs::path cell8 = src_root() / "testdata/s101/101AA00DS0008.000";
  CHECK(fs::is_regular_file(cell3));
  CHECK(fs::is_regular_file(cell8));

  s100::Dataset ds3, ds8;
  CHECK(s100::open_dataset(cell3, ds3));
  CHECK(s100::open_dataset(cell8, ds8));
  const auto b3 = ds3.bounds();
  const auto b8 = ds8.bounds();
  CHECK(b3.valid && b8.valid);

  const double uw = std::min(b3.west, b8.west);
  const double us = std::min(b3.south, b8.south);
  const double ue = std::max(b3.east, b8.east);
  const double un = std::max(b3.north, b8.north);

  const fs::path tmp_root = fs::temp_directory_path() / "s100_viewer_annex_e_test";
  fs::remove_all(tmp_root);
  fs::create_directories(tmp_root);

  const fs::path ex_dir = tmp_root / "exchange_set";
  build_signed_exchange_set(ex_dir, {
      {"101AA00DS0008.000", cell8, ds8.edition_number, 90000, 500000, uw, us, ue, un},
      {"101AA00DS0003.000", cell3, ds3.edition_number, 22000, 180000, b3.west, b3.south, b3.east, b3.north},
  });

  const fs::path db_dir = tmp_root / "sysdb";
  s100::SystemDatabase db;
  s100::LoadError db_err;
  CHECK(db.open(db_dir, &db_err));
  db.set_verify_trust(test_trust());
  db.set_verify_options(test_verify_options());
  s100::SysdbImportResult imp;
  CHECK(db.import_exchange_set(ex_dir, imp, &db_err));
  CHECK(imp.ok);
  if (db.index().size() != 2) { std::fprintf(stderr, "index.size=%zu\n", db.index().size()); }
  CHECK(db.index().size() == 2);

  // MUST 1: Multi-scale selection switch via s100_viewer --sysdb --bbox --view-scale --snapshot
  const QString bbox_str = QString("%1,%2,%3,%4")
                               .arg(b3.west, 0, 'f', 6)
                               .arg(b3.south, 0, 'f', 6)
                               .arg(b3.east, 0, 'f', 6)
                               .arg(b3.north, 0, 'f', 6);
  const fs::path png_small = tmp_root / "multiscale_250000.png";
  const fs::path png_large = tmp_root / "multiscale_22000.png";
  const fs::path png_auto = tmp_root / "sysdb_auto_bbox.png";

  CHECK(run_viewer(viewer_bin, {"--sysdb", QString::fromStdString(db_dir.string()), "--bbox",
                                bbox_str, "--view-scale", "250000", "--snapshot",
                                QString::fromStdString(png_small.string())}) == 0);
  CHECK(run_viewer(viewer_bin, {"--sysdb", QString::fromStdString(db_dir.string()), "--bbox",
                                bbox_str, "--view-scale", "22000", "--snapshot",
                                QString::fromStdString(png_large.string())}) == 0);
  CHECK(run_viewer(viewer_bin, {"--sysdb", QString::fromStdString(db_dir.string()), "--view-scale",
                                "22000", "--snapshot",
                                QString::fromStdString(png_auto.string())}) == 0);

  QImage img_small(QString::fromStdString(png_small.string()));
  QImage img_large(QString::fromStdString(png_large.string()));
  QImage img_auto(QString::fromStdString(png_auto.string()));
  CHECK(!img_small.isNull() && img_small.width() >= 640 && img_small.height() >= 480);
  CHECK(!img_large.isNull() && img_large.width() >= 640 && img_large.height() >= 480);
  CHECK(!img_auto.isNull() && img_auto.width() >= 640 && img_auto.height() >= 480);
  const std::size_t diff_px = count_diff_pixels(img_small, img_large);
  CHECK(diff_px > 500);

  if (!out_dir.empty()) {
    fs::copy_file(png_small, out_dir / "multiscale_250000.png", fs::copy_options::overwrite_existing);
    fs::copy_file(png_large, out_dir / "multiscale_22000.png", fs::copy_options::overwrite_existing);
  }

  // MUST 4: CLI validation & error handling (all must exit 2 without crashing).
  CHECK(run_viewer(viewer_bin, {"--bbox", "not_a_bbox"}) == 2);
  CHECK(run_viewer(viewer_bin, {"--bbox", "10,0,5,10"}) == 2);
  CHECK(run_viewer(viewer_bin, {"--bbox", "0,10,5,5"}) == 2);
  CHECK(run_viewer(viewer_bin, {"--sysdb", QString::fromStdString((tmp_root / "no_such_db").string())}) == 2);
  CHECK(run_viewer(viewer_bin, {"--sysdb", QString::fromStdString(db_dir.string()),
                                QString::fromStdString(cell3.string())}) == 2);

  fs::remove_all(tmp_root);
  std::printf("PASS viewer_annex_e (diff_px=%zu)\n", diff_px);
  return 0;
}
