#include "s100/dataset_masks.hpp"
#include "s100/dataset_render_plan.hpp"
#include "s100/dataset_selection.hpp"
#include "s100/security/trust_store.hpp"
#include "s100/sysdb.hpp"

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

bool near(double a, double b, double eps = 1e-6) { return std::fabs(a - b) <= eps; }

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
  return sign.substr(p0, (p1 - p0) + std::string("</S100SE:certificates>").size());
}

void build_single_s101_set(const fs::path& root, const fs::path& cell_src) {
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root, ec);
  const std::string certs = certificates_block();
  const std::string rel = "cells/101AA00DS0003.000";
  const std::string bytes = read_file(cell_src);
  write_file(root / rel, bytes);
  const std::string sig = sign_bytes(bytes);

  std::ostringstream cat;
  cat << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
      << "<S100XC:S100_ExchangeCatalogue xmlns:S100XC=\"http://www.iho.int/s100/xc/5.2\"\n"
      << "  xmlns:S100SE=\"http://www.iho.int/s100/se/5.2\">\n"
      << "  <S100XC:identifier>\n"
      << "    <S100XC:identifier>test:annex_e_render</S100XC:identifier>\n"
      << "    <S100XC:dateTime>2026-01-15T00:00:00Z</S100XC:dateTime>\n"
      << "  </S100XC:identifier>\n"
      << "  " << certs << "\n"
      << "  <S100XC:datasetDiscoveryMetadata>\n"
      << "    <S100XC:S100_DatasetDiscoveryMetadata>\n"
      << "      <S100XC:fileName>file:/" << rel << "</S100XC:fileName>\n"
      << "      <S100XC:purpose>newEdition</S100XC:purpose>\n"
      << "      <S100XC:editionNumber>9</S100XC:editionNumber>\n"
      << "      <S100XC:updateNumber>0</S100XC:updateNumber>\n"
      << "      <S100XC:productSpecification>\n"
      << "        <S100XC:productIdentifier>S-101</S100XC:productIdentifier>\n"
      << "        <S100XC:version>2.0.0</S100XC:version>\n"
      << "      </S100XC:productSpecification>\n"
      << "      <S100XC:digitalSignatureReference>ECDSA-384-SHA2</S100XC:digitalSignatureReference>\n"
      << "      <S100XC:digitalSignatureValue>\n"
      << "        <S100SE:S100_SE_SignatureOnData dataStatus=\"unencrypted\" id=\"101AA00DS0003\""
      << " certificateRef=\"urn:mrn:iho:99ZZ:90001\">" << sig
      << "</S100SE:S100_SE_SignatureOnData>\n"
      << "      </S100XC:digitalSignatureValue>\n"
      << "    </S100XC:S100_DatasetDiscoveryMetadata>\n"
      << "  </S100XC:datasetDiscoveryMetadata>\n"
      << "</S100XC:S100_ExchangeCatalogue>\n";
  const std::string cat_bytes = cat.str();
  write_file(root / "CATALOG.XML", cat_bytes);

  std::ostringstream sign;
  sign << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
       << "<S100SE:StandaloneDigitalSignature xmlns:S100SE=\"http://www.iho.int/s100/se/5.2\">\n"
       << "  <S100SE:filename>CATALOG.XML</S100SE:filename>\n"
       << "  " << certs << "\n"
       << "  <S100SE:digitalSignature id=\"catalog\" certificateRef=\"urn:mrn:iho:99ZZ:90001\">"
       << sign_bytes(cat_bytes) << "</S100SE:digitalSignature>\n"
       << "</S100SE:StandaloneDigitalSignature>\n";
  write_file(root / "CATALOG.SIGN", sign.str());
}

s100::Ring rect_ring(double x0, double y0, double x1, double y1) {
  s100::Ring r;
  r.points = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, {x0, y0}};
  return r;
}

s100::Ring cw_rect_ring(double x0, double y0, double x1, double y1) {
  s100::Ring r;
  r.points = {{x0, y0}, {x0, y1}, {x1, y1}, {x1, y0}, {x0, y0}};
  return r;
}

s100::MaskPolygon rect_mask_poly(double x0, double y0, double x1, double y1) {
  s100::MaskPolygon p;
  p.rings.push_back(rect_ring(x0, y0, x1, y1));
  return p;
}

s100::Geometry point_geom(double lon, double lat) {
  s100::Geometry g;
  g.kind = s100::GeometryKind::Point;
  g.point = {lon, lat};
  return g;
}

s100::Geometry multipoint_geom(std::vector<s100::Point3> pts) {
  s100::Geometry g;
  g.kind = s100::GeometryKind::MultiPoint;
  g.multipoint = std::move(pts);
  return g;
}

s100::Geometry line_geom(double x0, double y0, double x1, double y1) {
  s100::Geometry g;
  g.kind = s100::GeometryKind::LineString;
  g.line = {{x0, y0}, {x1, y1}};
  return g;
}

s100::Geometry poly_geom(double x0, double y0, double x1, double y1) {
  s100::Geometry g;
  g.kind = s100::GeometryKind::Polygon;
  g.polygon = {rect_ring(x0, y0, x1, y1)};
  return g;
}

s100::DrawingInstruction make_di(std::uint64_t fid, s100::DrawingInstruction::Kind kind,
                                 std::string plane = "UnderRadar", int priority = 10) {
  s100::DrawingInstruction di;
  di.feature_id = fid;
  di.kind = kind;
  di.display_plane = std::move(plane);
  di.drawing_priority = priority;
  return di;
}

s100::SysdbCoverageRecord make_cov(const std::string& key, const std::vector<s100::Ring>& rings,
                                   std::uint64_t min_scale, std::uint64_t opt_scale) {
  s100::SysdbCoverageRecord rec;
  rec.key = key;
  rec.product = s100::ProductId::S101;
  rec.source = s100::SysdbCoverageSource::DatasetFeature;
  rec.primary = true;
  rec.polygon = rings;
  rec.minimum_display_scale = min_scale;
  rec.optimum_display_scale = opt_scale;
  double west = 1e9, south = 1e9, east = -1e9, north = -1e9;
  for (const auto& ring : rings) {
    for (const auto& pt : ring.points) {
      west = std::min(west, pt.lon);
      east = std::max(east, pt.lon);
      south = std::min(south, pt.lat);
      north = std::max(north, pt.lat);
    }
  }
  rec.bounds = {west, south, east, north, true};
  return rec;
}

}  // namespace

void test_annex_e_render() {
  // MUST 1: Cross-dataset global sorting & Annex E instruction kind tie-breaker
  {
    CHECK(s100::annex_e_instruction_kind_rank(s100::DrawingInstruction::Kind::Null) == 0);
    CHECK(s100::annex_e_instruction_kind_rank(s100::DrawingInstruction::Kind::Area) == 1);
    CHECK(s100::annex_e_instruction_kind_rank(s100::DrawingInstruction::Kind::Coverage) == 2);
    CHECK(s100::annex_e_instruction_kind_rank(s100::DrawingInstruction::Kind::Line) == 3);
    CHECK(s100::annex_e_instruction_kind_rank(s100::DrawingInstruction::Kind::Point) == 4);
    CHECK(s100::annex_e_instruction_kind_rank(s100::DrawingInstruction::Kind::Arrow) == 5);
    CHECK(s100::annex_e_instruction_kind_rank(s100::DrawingInstruction::Kind::Text) == 6);

    s100::RenderDatasetInput ds0;
    ds0.dataset_key = "S-101:DS0";
    // Mix planes, priorities, and all 7 kinds out of order.
    ds0.instructions.push_back(make_di(101, s100::DrawingInstruction::Kind::Text, "OverRadar", 5));
    ds0.instructions.push_back(make_di(102, s100::DrawingInstruction::Kind::Text, "UnderRadar", 10));
    ds0.instructions.push_back(make_di(103, s100::DrawingInstruction::Kind::Arrow, "UnderRadar", 10));
    ds0.instructions.push_back(make_di(104, s100::DrawingInstruction::Kind::Point, "UnderRadar", 10));
    ds0.instructions.push_back(make_di(105, s100::DrawingInstruction::Kind::Line, "UnderRadar", 10));
    ds0.instructions.push_back(make_di(106, s100::DrawingInstruction::Kind::Coverage, "UnderRadar", 10));
    ds0.instructions.push_back(make_di(107, s100::DrawingInstruction::Kind::Area, "UnderRadar", 10));
    ds0.instructions.push_back(make_di(108, s100::DrawingInstruction::Kind::Null, "UnderRadar", 10));

    s100::RenderDatasetInput ds1;
    ds1.dataset_key = "S-101:DS1";
    // Same plane/priority/kind as DS0 Area -> must come after DS0 due to dataset_order_index.
    ds1.instructions.push_back(make_di(201, s100::DrawingInstruction::Kind::Area, "UnderRadar", 10));
    // Lower priority in UnderRadar -> must precede priority 10 across datasets.
    ds1.instructions.push_back(make_di(202, s100::DrawingInstruction::Kind::Text, "UnderRadar", 2));
    // Second instruction in DS1 with same plane/priority/kind as 201 -> instruction_order_index tie-breaker.
    ds1.instructions.push_back(make_di(203, s100::DrawingInstruction::Kind::Area, "UnderRadar", 10));

    const s100::MaskAssignmentResult empty_masks;
    const auto plan = s100::build_chart_render_plan({ds0, ds1}, empty_masks);

    CHECK(plan.input_instruction_count == 11);
    CHECK(plan.filtered_inactive_count == 0);
    CHECK(plan.culled_point_count == 0);
    CHECK(plan.instructions.size() == 11);

    const std::vector<std::uint64_t> expected_order = {
        202,  // UnderRadar, prio 2, Text
        108,  // UnderRadar, prio 10, Null (ds0)
        107,  // UnderRadar, prio 10, Area (ds0)
        201,  // UnderRadar, prio 10, Area (ds1, idx 0)
        203,  // UnderRadar, prio 10, Area (ds1, idx 2)
        106,  // UnderRadar, prio 10, Coverage
        105,  // UnderRadar, prio 10, Line
        104,  // UnderRadar, prio 10, Point
        103,  // UnderRadar, prio 10, Arrow
        102,  // UnderRadar, prio 10, Text
        101,  // OverRadar, prio 5, Text
    };
    for (std::size_t i = 0; i < expected_order.size(); ++i) {
      CHECK(plan.instructions[i].instruction.feature_id == expected_order[i]);
    }

    // Custom pc_planes overrides default plane ordering.
    std::map<std::string, int> custom_planes = {{"OverRadar", 1}, {"UnderRadar", 2}};
    s100::RenderPlanOptions opts;
    opts.pc_planes = &custom_planes;
    const auto plan_custom = s100::build_chart_render_plan({ds0, ds1}, empty_masks, opts);
    CHECK(plan_custom.instructions.front().instruction.feature_id == 101);
  }

  // MUST 2: Active instruction filtering (ViewingGroup + SCAMIN/SCAMAX) & counters
  {
    s100::RenderDatasetInput ds;
    ds.dataset_key = "S-101:FILTER";

    auto di_hidden_vg = make_di(1, s100::DrawingInstruction::Kind::Point);
    di_hidden_vg.viewing_groups = {"27010"};
    di_hidden_vg.geometries = {point_geom(5.0, 5.0)};

    auto di_scamin = make_di(2, s100::DrawingInstruction::Kind::Point);
    di_scamin.scale_minimum = 25000;
    di_scamin.geometries = {point_geom(5.0, 5.0)};

    auto di_visible = make_di(3, s100::DrawingInstruction::Kind::Area);
    di_visible.viewing_groups = {"11010"};
    di_visible.scale_minimum = 90000;
    di_visible.geometries = {poly_geom(0.0, 0.0, 10.0, 10.0)};

    ds.instructions = {di_hidden_vg, di_scamin, di_visible};

    // Put a mask covering (5,5) to verify inactive points are filtered BEFORE point culling.
    s100::MaskAssignmentResult masks;
    s100::DatasetMask dm;
    dm.dataset_key = "S-101:FILTER";
    dm.mask.polygons.push_back(rect_mask_poly(0.0, 0.0, 10.0, 10.0));
    masks.dataset_masks.push_back(dm);

    s100::RenderPlanOptions opts;
    opts.hidden_viewing_groups = {"27010"};
    opts.view_scale_denom = 50000;  // 50000 > 25000 -> di_scamin hidden; 50000 <= 90000 -> di_visible shown
    opts.ignore_scale_minimum = false;

    const auto plan = s100::build_chart_render_plan({ds}, masks, opts);
    CHECK(plan.input_instruction_count == 3);
    CHECK(plan.filtered_inactive_count == 2);
    CHECK(plan.culled_point_count == 0);
    CHECK(plan.instructions.size() == 1);
    CHECK(plan.instructions[0].instruction.feature_id == 3);

    // With ignore_scale_minimum = true, di_scamin becomes active and is then culled by the mask.
    opts.ignore_scale_minimum = true;
    const auto plan_ignore = s100::build_chart_render_plan({ds}, masks, opts);
    CHECK(plan_ignore.input_instruction_count == 3);
    CHECK(plan_ignore.filtered_inactive_count == 1);
    CHECK(plan_ignore.culled_point_count == 1);
    CHECK(plan_ignore.instructions.size() == 1);
    CHECK(plan_ignore.instructions[0].instruction.feature_id == 3);
  }

  // MUST 3: Point feature mask culling (Point & Text on point feature) + interior-ring hole preservation
  {
    // Mask polygon: outer [0,10]x[0,10] with interior hole [3,7]x[3,7].
    s100::MaskPolygon donut;
    donut.rings.push_back(rect_ring(0.0, 0.0, 10.0, 10.0));
    donut.rings.push_back(cw_rect_ring(3.0, 3.0, 7.0, 7.0));

    s100::MaskAssignmentResult masks;
    s100::DatasetMask dm;
    dm.dataset_key = "S-101:DONUT";
    dm.mask.polygons.push_back(donut);
    masks.dataset_masks.push_back(dm);

    // Dataset* provides features 10 (solid), 11 (hole), 12 (outside).
    s100::Dataset dataset;
    s100::Feature f10;
    f10.id = 10;
    f10.geometry = point_geom(1.0, 1.0);  // inside solid mask
    s100::Feature f11;
    f11.id = 11;
    f11.geometry = point_geom(5.0, 5.0);  // inside interior-ring hole -> unmasked!
    s100::Feature f12;
    f12.id = 12;
    f12.geometry = point_geom(15.0, 15.0);  // outside mask
    dataset.features = {f10, f11, f12};

    s100::RenderDatasetInput ds;
    ds.dataset_key = "S-101:DONUT";
    ds.dataset = &dataset;
    ds.instructions = {
        make_di(10, s100::DrawingInstruction::Kind::Point),  // culled
        make_di(10, s100::DrawingInstruction::Kind::Text),   // Text on point feature -> also culled
        make_di(11, s100::DrawingInstruction::Kind::Point),  // hole -> kept, apply_mask=false
        make_di(11, s100::DrawingInstruction::Kind::Text),   // hole Text -> kept, apply_mask=false
        make_di(12, s100::DrawingInstruction::Kind::Point),  // outside -> kept, apply_mask=false
    };

    const auto plan = s100::build_chart_render_plan({ds}, masks);
    CHECK(plan.input_instruction_count == 5);
    CHECK(plan.culled_point_count == 2);
    CHECK(plan.instructions.size() == 3);
    for (const auto& item : plan.instructions) {
      CHECK(item.is_point);
      CHECK(!item.apply_mask);
      CHECK(plan.mask_for(item) == nullptr);
      CHECK(item.visible_points.size() == 1);
      CHECK(item.instruction.feature_id == 11 || item.instruction.feature_id == 12);
    }

    // Also verify geometry_lookup takes precedence over Dataset*.
    s100::RenderDatasetInput ds_cb;
    ds_cb.dataset_key = "S-101:DONUT";
    ds_cb.dataset = &dataset;  // f10 is at (1,1) in dataset, but callback moves it to (5,5) hole
    ds_cb.geometry_lookup = [](std::uint64_t fid) -> std::optional<s100::Geometry> {
      if (fid == 10) return point_geom(5.0, 5.0);
      return std::nullopt;
    };
    ds_cb.instructions = {make_di(10, s100::DrawingInstruction::Kind::Point)};
    const auto plan_cb = s100::build_chart_render_plan({ds_cb}, masks);
    CHECK(plan_cb.culled_point_count == 0);
    CHECK(plan_cb.instructions.size() == 1);
    CHECK(plan_cb.instructions[0].is_point);
    CHECK(!plan_cb.instructions[0].apply_mask);
    CHECK(near(plan_cb.instructions[0].visible_points[0].lon, 5.0));
  }

  // MUST 4: AugmentedPoint & MultiPoint (all / partial preserving Z / none)
  {
    s100::MaskAssignmentResult masks;
    s100::DatasetMask dm;
    dm.dataset_key = "S-101:AUG_MP";
    dm.mask.polygons.push_back(rect_mask_poly(0.0, 0.0, 10.0, 10.0));
    masks.dataset_masks.push_back(dm);

    s100::RenderDatasetInput ds;
    ds.dataset_key = "S-101:AUG_MP";

    // 1. AugmentedPoint:GeographicCRS inside mask -> culled
    auto di_aug_in = make_di(1, s100::DrawingInstruction::Kind::Text);
    di_aug_in.augmented = {"AugmentedPoint:GeographicCRS, 5.0, 5.0"};

    // 2. AugmentedPoint:GeographicCRS,Point:... outside mask -> kept unmasked
    auto di_aug_out = make_di(2, s100::DrawingInstruction::Kind::Text);
    di_aug_out.augmented = {"AugmentedPoint:GeographicCRS,Point:12.5,14.5"};

    // 3. Standalone Point:<lon>,<lat> inside mask -> culled
    auto di_pt_str_in = make_di(3, s100::DrawingInstruction::Kind::Point);
    di_pt_str_in.augmented = {"Point:2.0,3.0"};

    // 4. Non-geographic CRS AugmentedPoint -> conservative fallback is_point=false, apply_mask=true
    auto di_aug_nongeo = make_di(4, s100::DrawingInstruction::Kind::Text);
    di_aug_nongeo.augmented = {"AugmentedPoint:PortrayalCRS,5.0,5.0"};

    // 5. Invalid AugmentedPoint syntax -> conservative fallback is_point=false, apply_mask=true
    auto di_aug_bad = make_di(5, s100::DrawingInstruction::Kind::Text);
    di_aug_bad.augmented = {"AugmentedPoint:GeographicCRS,notanumber,5.0"};

    // 6. MultiPoint all masked -> culled
    auto di_mp_all = make_di(6, s100::DrawingInstruction::Kind::Point);
    di_mp_all.geometries = {multipoint_geom({{1.0, 1.0, 12.3}, {8.0, 8.0, 15.6}})};

    // 7. MultiPoint partial -> kept with unmasked points preserving Z, partially_culled_multipoint_count++
    auto di_mp_part = make_di(7, s100::DrawingInstruction::Kind::Point);
    di_mp_part.geometries = {
        multipoint_geom({{2.0, 2.0, 5.5}, {12.0, 2.0, 18.75}, {5.0, 5.0, 9.0}, {-3.0, 4.0, 22.25}})};

    // 8. MultiPoint none masked -> all points kept, partially_culled_multipoint_count unchanged
    auto di_mp_none = make_di(8, s100::DrawingInstruction::Kind::Point);
    di_mp_none.geometries = {multipoint_geom({{11.0, 11.0, 3.5}, {12.0, 12.0, 4.5}})};

    ds.instructions = {di_aug_in, di_aug_out, di_pt_str_in, di_aug_nongeo,
                       di_aug_bad, di_mp_all, di_mp_part, di_mp_none};

    const auto plan = s100::build_chart_render_plan({ds}, masks);
    CHECK(plan.input_instruction_count == 8);
    CHECK(plan.culled_point_count == 3);  // fid 1, 3, 6
    CHECK(plan.partially_culled_multipoint_count == 1);  // fid 7
    CHECK(plan.instructions.size() == 5);

    const auto find_fid = [&](std::uint64_t fid) -> const s100::PlannedRenderInstruction* {
      for (const auto& item : plan.instructions) {
        if (item.instruction.feature_id == fid) return &item;
      }
      return nullptr;
    };

    CHECK(find_fid(1) == nullptr);
    CHECK(find_fid(3) == nullptr);
    CHECK(find_fid(6) == nullptr);

    const auto* p2 = find_fid(2);
    CHECK(p2 != nullptr && p2->is_point && !p2->apply_mask && plan.mask_for(*p2) == nullptr);
    CHECK(p2->visible_points.size() == 1 && near(p2->visible_points[0].lon, 12.5) && near(p2->visible_points[0].lat, 14.5));

    const auto* p4 = find_fid(4);
    CHECK(p4 != nullptr && !p4->is_point && p4->apply_mask && plan.mask_for(*p4) != nullptr);

    const auto* p5 = find_fid(5);
    CHECK(p5 != nullptr && !p5->is_point && p5->apply_mask && plan.mask_for(*p5) != nullptr);

    const auto* p7 = find_fid(7);
    CHECK(p7 != nullptr && p7->is_point && !p7->apply_mask && plan.mask_for(*p7) == nullptr);
    CHECK(p7->visible_points.size() == 2);
    CHECK(near(p7->visible_points[0].lon, 12.0) && near(p7->visible_points[0].lat, 2.0) && near(p7->visible_points[0].z, 18.75));
    CHECK(near(p7->visible_points[1].lon, -3.0) && near(p7->visible_points[1].lat, 4.0) && near(p7->visible_points[1].z, 22.25));

    const auto* p8 = find_fid(8);
    CHECK(p8 != nullptr && p8->is_point && !p8->apply_mask && plan.mask_for(*p8) == nullptr);
    CHECK(p8->visible_points.size() == 2);
    CHECK(near(p8->visible_points[0].z, 3.5) && near(p8->visible_points[1].z, 4.5));
  }

  // MUST 5: Non-point mask binding across obscured lower-scale vs unobscured higher-scale datasets
  {
    auto cov_lo = make_cov("S-101:LO", {rect_ring(0.0, 0.0, 10.0, 10.0)}, 180000ULL, 45000ULL);
    auto cov_hi = make_cov("S-101:HI", {rect_ring(2.0, 2.0, 8.0, 8.0)}, 45000ULL, 22000ULL);
    const auto masks = s100::assign_masks({cov_lo, cov_hi});

    s100::RenderDatasetInput ds_lo;
    ds_lo.dataset_key = "S-101:LO";
    auto lo_area = make_di(1, s100::DrawingInstruction::Kind::Area);
    lo_area.geometries = {poly_geom(0.0, 0.0, 10.0, 10.0)};
    auto lo_line = make_di(2, s100::DrawingInstruction::Kind::Line);
    lo_line.geometries = {line_geom(0.0, 5.0, 10.0, 5.0)};
    auto lo_text_on_line = make_di(3, s100::DrawingInstruction::Kind::Text);
    lo_text_on_line.geometries = {line_geom(1.0, 1.0, 9.0, 9.0)};
    ds_lo.instructions = {lo_area, lo_line, lo_text_on_line};

    s100::RenderDatasetInput ds_hi;
    ds_hi.dataset_key = "S-101:HI";
    auto hi_area = make_di(10, s100::DrawingInstruction::Kind::Area);
    hi_area.geometries = {poly_geom(2.0, 2.0, 8.0, 8.0)};
    ds_hi.instructions = {hi_area};

    const auto plan = s100::build_chart_render_plan({ds_lo, ds_hi}, masks);
    CHECK(plan.instructions.size() == 4);
    for (const auto& item : plan.instructions) {
      CHECK(!item.is_point);
      if (item.dataset_key == "S-101:LO") {
        CHECK(item.apply_mask);
        const s100::CoverageMask* m = plan.mask_for(item);
        CHECK(m != nullptr && !m->empty());
        CHECK(s100::mask_contains_point(*m, {5.0, 5.0}));
        // Original geometry is preserved untouched.
        CHECK(item.instruction.geometries.size() == 1);
      } else {
        CHECK(item.dataset_key == "S-101:HI");
        CHECK(!item.apply_mask);
        CHECK(plan.mask_for(item) == nullptr);
      }
    }
  }

  // MUST 6: Custom 2D ProjectionFn consistency + empty / missing-mask / unresolved-feature safety
  {
    const auto empty_plan = s100::build_chart_render_plan({}, s100::MaskAssignmentResult{});
    CHECK(empty_plan.instructions.empty());
    CHECK(empty_plan.input_instruction_count == 0);

    auto cov_lo = make_cov("S-101:PROJ_LO", {rect_ring(0.0, 0.0, 10.0, 10.0)}, 180000ULL, 45000ULL);
    auto cov_hi = make_cov("S-101:PROJ_HI", {rect_ring(2.0, 2.0, 6.0, 6.0)}, 45000ULL, 22000ULL);
    const s100::ProjectionFn affine = [](s100::Point p) {
      return s100::Point{p.lon * 100.0 + 1000.0, p.lat * 50.0 - 500.0};
    };
    const auto masks = s100::assign_masks({cov_lo, cov_hi}, affine);

    s100::RenderDatasetInput ds_lo;
    ds_lo.dataset_key = "S-101:PROJ_LO";
    auto pt_in = make_di(1, s100::DrawingInstruction::Kind::Point);
    pt_in.geometries = {point_geom(4.0, 4.0)};  // projected (1400,-300) -> inside projected mask
    auto pt_out = make_di(2, s100::DrawingInstruction::Kind::Point);
    pt_out.geometries = {point_geom(8.0, 8.0)};  // projected (1800,-100) -> outside projected mask
    auto unresolved = make_di(999, s100::DrawingInstruction::Kind::Point);  // no geometries, no dataset, no lookup
    ds_lo.instructions = {pt_in, pt_out, unresolved};

    s100::RenderDatasetInput ds_missing;
    ds_missing.dataset_key = "S-101:NOT_IN_MASKS";
    auto pt_missing = make_di(3, s100::DrawingInstruction::Kind::Point);
    pt_missing.geometries = {point_geom(4.0, 4.0)};
    auto area_missing = make_di(4, s100::DrawingInstruction::Kind::Area);
    area_missing.geometries = {poly_geom(0.0, 0.0, 10.0, 10.0)};
    ds_missing.instructions = {pt_missing, area_missing};

    s100::RenderPlanOptions opts;
    opts.projection = affine;
    const auto plan = s100::build_chart_render_plan({ds_lo, ds_missing}, masks, opts);

    CHECK(plan.input_instruction_count == 5);
    CHECK(plan.culled_point_count == 1);  // only pt_in (fid 1)
    CHECK(plan.instructions.size() == 4);
    for (const auto& item : plan.instructions) {
      if (item.instruction.feature_id == 999) {
        CHECK(!item.is_point);
        CHECK(item.apply_mask);
        CHECK(plan.mask_for(item) != nullptr);
      } else if (item.instruction.feature_id == 2 || item.instruction.feature_id == 3) {
        CHECK(item.is_point);
        CHECK(!item.apply_mask);
        CHECK(plan.mask_for(item) == nullptr);
      } else if (item.instruction.feature_id == 4) {
        CHECK(!item.is_point);
        CHECK(!item.apply_mask);
        CHECK(plan.mask_for(item) == nullptr);
      }
    }
  }

  // MUST 7: End-to-end select_datasets_for_viewport -> assign_masks -> build_chart_render_plan
  // with real S-101 101AA00DS0003.000 imported into SystemDatabase + overlapping HI_CELL
  {
    const fs::path work = fs::temp_directory_path() / "s100_annex_e_render_test";
    std::error_code ec;
    fs::remove_all(work, ec);
    fs::create_directories(work, ec);

    const fs::path s101_src = sig_root() / "positive" / "cells" / "101AA00DS0003.000";
    const fs::path set_dir = work / "exchange_set";
    build_single_s101_set(set_dir, s101_src);

    s100::SystemDatabase db;
    db.set_verify_trust(test_trust());
    db.set_verify_options(test_verify_options());
    CHECK(db.open(work / "store"));
    s100::SysdbImportResult imp;
    CHECK(db.import_exchange_set(set_dir, imp));
    CHECK(imp.ok);

    s100::Bounds s101_env;
    std::vector<s100::SysdbCoverageRecord> combined;
    for (const auto& c : db.coverages()) {
      if (c.product == s100::ProductId::S101 && c.primary) {
        combined.push_back(c);
        if (!s101_env.valid) {
          s101_env = c.bounds;
        } else {
          s101_env.west = std::min(s101_env.west, c.bounds.west);
          s101_env.south = std::min(s101_env.south, c.bounds.south);
          s101_env.east = std::max(s101_env.east, c.bounds.east);
          s101_env.north = std::max(s101_env.north, c.bounds.north);
        }
      }
    }
    CHECK(s101_env.valid);

    const double mid_lon = 0.5 * (s101_env.west + s101_env.east);
    const double mid_lat = 0.5 * (s101_env.south + s101_env.north);
    const double dx = 0.25 * (s101_env.east - s101_env.west);
    const double dy = 0.25 * (s101_env.north - s101_env.south);
    auto hi_overlay = make_cov(
        "S-101:HI_CELL",
        {rect_ring(mid_lon - dx, mid_lat - dy, mid_lon + dx, mid_lat + dy)},
        45000ULL, 12000ULL);
    combined.push_back(hi_overlay);

    const auto sel = s100::select_data_coverages(combined, 12000ULL, s101_env);
    CHECK(sel.coverages.size() >= 2);
    const auto masks = s100::assign_masks(sel);

    s100::RenderDatasetInput ds_101;
    ds_101.dataset_key = "S-101:101AA00DS0003";
    auto p_inside_hi = make_di(1, s100::DrawingInstruction::Kind::Point, "UnderRadar", 10);
    p_inside_hi.geometries = {point_geom(mid_lon, mid_lat)};  // inside HI_CELL -> culled
    auto p_outside_hi = make_di(2, s100::DrawingInstruction::Kind::Point, "UnderRadar", 10);
    p_outside_hi.geometries = {point_geom(s101_env.west + 0.05 * dx, s101_env.south + 0.05 * dy)};  // outside HI_CELL -> kept
    auto area_101 = make_di(3, s100::DrawingInstruction::Kind::Area, "UnderRadar", 5);
    area_101.geometries = {poly_geom(s101_env.west, s101_env.south, s101_env.east, s101_env.north)};
    ds_101.instructions = {p_inside_hi, p_outside_hi, area_101};

    s100::RenderDatasetInput ds_hi;
    ds_hi.dataset_key = "S-101:HI_CELL";
    auto p_hi = make_di(101, s100::DrawingInstruction::Kind::Point, "UnderRadar", 10);
    p_hi.geometries = {point_geom(mid_lon, mid_lat)};  // HI_CELL has empty mask -> kept
    auto area_hi = make_di(102, s100::DrawingInstruction::Kind::Area, "UnderRadar", 5);
    area_hi.geometries = {poly_geom(mid_lon - dx, mid_lat - dy, mid_lon + dx, mid_lat + dy)};
    ds_hi.instructions = {p_hi, area_hi};

    const auto plan = s100::build_chart_render_plan({ds_101, ds_hi}, masks);
    CHECK(plan.input_instruction_count == 5);
    CHECK(plan.culled_point_count == 1);
    CHECK(plan.instructions.size() == 4);
    // Global sort: prio 5 Area (ds_101 fid 3), prio 5 Area (ds_hi fid 102), prio 10 Point (ds_101 fid 2), prio 10 Point (ds_hi fid 101)
    CHECK(plan.instructions[0].instruction.feature_id == 3);
    CHECK(plan.instructions[0].apply_mask && plan.mask_for(plan.instructions[0]) != nullptr);
    CHECK(plan.instructions[1].instruction.feature_id == 102);
    CHECK(!plan.instructions[1].apply_mask && plan.mask_for(plan.instructions[1]) == nullptr);
    CHECK(plan.instructions[2].instruction.feature_id == 2);
    CHECK(plan.instructions[2].is_point && !plan.instructions[2].apply_mask && plan.mask_for(plan.instructions[2]) == nullptr);
    CHECK(plan.instructions[3].instruction.feature_id == 101);
    CHECK(plan.instructions[3].is_point && !plan.instructions[3].apply_mask && plan.mask_for(plan.instructions[3]) == nullptr);

    fs::remove_all(work, ec);
  }
}
