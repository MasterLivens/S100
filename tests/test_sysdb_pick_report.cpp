#include "s100/sysdb_pick_report.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

#define CHECK(cond)                                                                          \
  do {                                                                                       \
    if (!(cond)) {                                                                           \
      std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #cond);                    \
      std::exit(1);                                                                          \
    }                                                                                        \
  } while (0)

s100::Ring make_rect_ring(double w, double s, double e, double n) {
  s100::Ring r;
  r.points = {{w, s}, {e, s}, {e, n}, {w, n}, {w, s}};
  return r;
}

s100::CoverageDataset make_s102_grid(double w, double s, double e, double n,
                                     std::size_t ncols, std::size_t nrows,
                                     const std::vector<float>& depths,
                                     std::optional<int> vdatum = 3) {
  s100::CoverageDataset ds;
  ds.product = s100::ProductId::S102;
  ds.dataset_name = "102TEST_GRID";
  ds.vertical_datum = vdatum;

  s100::CoverageGrid g;
  g.horizontal_crs = 4326;
  g.vertical_datum = vdatum;
  g.west = w;
  g.south = s;
  g.east = e;
  g.north = n;
  g.bounds_valid = true;
  g.origin_x = w;
  g.origin_y = s;
  g.spacing_x = ncols > 1 ? (e - w) / static_cast<double>(ncols - 1) : 0.0;
  g.spacing_y = nrows > 1 ? (n - s) / static_cast<double>(nrows - 1) : 0.0;
  g.ncols = ncols;
  g.nrows = nrows;
  g.depth = depths;
  ds.grids.push_back(std::move(g));
  return ds;
}

s100::WaterLevelDataset make_s104_two_frames(double w, double s, double e, double n,
                                             float wl1, float wl2,
                                             std::optional<int> vdatum = 3) {
  s100::WaterLevelDataset wl;
  wl.product = s100::ProductId::S104;
  wl.dataset_name = "104TEST_WL";
  wl.vertical_datum = vdatum;

  auto make_frame = [&](const std::string& ts, float v) {
    s100::WaterLevelFrame f;
    f.time_iso = ts;
    f.grid.horizontal_crs = 4326;
    f.grid.vertical_datum = vdatum;
    f.grid.west = w;
    f.grid.south = s;
    f.grid.east = e;
    f.grid.north = n;
    f.grid.bounds_valid = true;
    f.grid.origin_x = w;
    f.grid.origin_y = s;
    f.grid.spacing_x = (e - w) / 2.0;
    f.grid.spacing_y = (n - s) / 2.0;
    f.grid.ncols = 3;
    f.grid.nrows = 3;
    f.grid.depth.assign(9, v);
    return f;
  };
  wl.frames.push_back(make_frame("2021-11-08T12:00:00Z", wl1));
  wl.frames.push_back(make_frame("2021-11-08T14:00:00Z", wl2));
  wl.active_frame = 0;
  return wl;
}

const s100::PickAttributeLine* find_attr(const s100::SysdbPickHit& h, const std::string& code) {
  for (const auto& a : h.attributes) {
    if (a.code == code) return &a;
  }
  return nullptr;
}

void test_formatters_and_vertical_datum() {
  CHECK(s100::format_s98_number(10.0) == "10");
  CHECK(s100::format_s98_number(12.300000) == "12.3");
  CHECK(s100::format_s98_number(-0.0) == "0");
  CHECK(s100::format_s98_number(5.35) == "5.35");

  CHECK(s100::format_s98_date("20261221") == "21-DEC-2026");
  CHECK(s100::format_s98_date("2021-11-08") == "08-NOV-2021");
  CHECK(s100::format_s98_date("2021-11-08T12:34:00Z") == "08-NOV-2021");
  CHECK(s100::format_s98_date("not-a-date") == "not-a-date");

  CHECK(s100::vertical_datum_name(3) == "Mean Sea Level");
  CHECK(s100::vertical_datum_name(12) == "Mean Lower Low Water");
  CHECK(s100::vertical_datum_name(23) == "Lowest Astronomical Tide");
  CHECK(s100::vertical_datum_name(999) == "Vertical Datum 999");
}

void test_mask_culling_priority_and_fc_formatting() {
  s100::FeatureCatalogue fc;
  {
    s100::FcFeatureType ft;
    ft.code = "DepthArea";
    ft.name = "Depth Area";
    fc.feature_types[ft.code] = ft;

    s100::FcFeatureType ft2;
    ft2.code = "UnderwaterAwashRock";
    ft2.name = "Underwater / Awash Rock";
    fc.feature_types[ft2.code] = ft2;

    s100::FcSimpleAttribute sa1;
    sa1.code = "depthRangeMinimumValue";
    sa1.name = "Depth Range Minimum Value";
    sa1.value_type = "real";
    sa1.uom = "metre";
    fc.simple_attributes[sa1.code] = sa1;

    s100::FcSimpleAttribute sa2;
    sa2.code = "waterLevelEffect";
    sa2.name = "Water Level Effect";
    sa2.value_type = "enumeration";
    sa2.listed_values = {{"Always Underwater / Submerged", "", 3}};
    fc.simple_attributes[sa2.code] = sa2;

    s100::FcSimpleAttribute sa3;
    sa3.code = "reportedDate";
    sa3.name = "Reported Date";
    sa3.value_type = "date";
    fc.simple_attributes[sa3.code] = sa3;

    s100::FcNamedItem ia;
    ia.code = "AdditionalInformation";
    ia.name = "Additional Information";
    fc.information_associations[ia.code] = ia;

    s100::FcNamedItem rl;
    rl.code = "providesInformation";
    rl.name = "Provides Information";
    fc.roles[rl.code] = rl;

    s100::FcInformationType it;
    it.code = "NauticalInformation";
    it.name = "Nautical Information";
    fc.information_types[it.code] = it;
  }

  s100::Dataset ds;
  ds.product = s100::ProductId::S101;
  ds.dataset_name = "101ENC_BASE";

  s100::InformationRecord ir;
  ir.record_id = 500;
  ir.information_type = "NauticalInformation";
  ds.information.push_back(ir);

  // Feature 1: DepthArea polygon (lower priority = 3)
  s100::Feature da;
  da.id = 1;
  da.record_id = 101;
  da.feature_type = "DepthArea";
  da.geometry.kind = s100::GeometryKind::Polygon;
  da.geometry.polygon = {make_rect_ring(10.0, 50.0, 11.0, 51.0)};
  da.attributes.push_back({"depthRangeMinimumValue", "10.000000", 1, 0, 1});
  ds.features.push_back(da);

  // Feature 2: Rock point (higher priority = 8), with enum + date + INAS
  s100::Feature rock;
  rock.id = 2;
  rock.record_id = 102;
  rock.feature_type = "UnderwaterAwashRock";
  rock.geometry.kind = s100::GeometryKind::Point;
  rock.geometry.point = {10.5, 50.5};
  rock.attributes.push_back({"waterLevelEffect", "3", 1, 0, 1});
  rock.attributes.push_back({"reportedDate", "20261221", 1, 0, 1});
  s100::AssociationRef inas;
  inas.rcnm = 150;
  inas.rcid = 500;
  inas.association = "AdditionalInformation";
  inas.role = "providesInformation";
  rock.information_associations.push_back(inas);
  ds.features.push_back(rock);

  // Feature 3: Rock point NOT in active instructions (must be filtered out)
  s100::Feature hidden_rock;
  hidden_rock.id = 3;
  hidden_rock.record_id = 103;
  hidden_rock.feature_type = "UnderwaterAwashRock";
  hidden_rock.geometry.kind = s100::GeometryKind::Point;
  hidden_rock.geometry.point = {10.5, 50.5};
  ds.features.push_back(hidden_rock);

  s100::DrawingInstructions dis;
  s100::DrawingInstruction d1;
  d1.feature_id = 1;
  d1.kind = s100::DrawingInstruction::Kind::Area;
  d1.drawing_priority = 3;
  dis.push_back(d1);

  s100::DrawingInstruction d2;
  d2.feature_id = 2;
  d2.kind = s100::DrawingInstruction::Kind::Point;
  d2.drawing_priority = 8;
  dis.push_back(d2);

  // Obscuring mask covering [10.8, 11.0] x [50.8, 51.0]
  s100::CoverageMask mask;
  s100::MaskPolygon mp;
  mp.rings = {make_rect_ring(10.8, 50.8, 11.0, 51.0)};
  mask.polygons.push_back(mp);

  // Unobscured click at (10.5, 50.5)
  s100::SysdbPickRequest req;
  req.lon = 10.5;
  req.lat = 50.5;
  req.tol_deg = 0.01;
  req.fc = &fc;
  req.encs.push_back({"101ENC_BASE", &ds, &dis, &mask, 3});

  const auto rep = s100::compute_sysdb_pick_report(req);
  CHECK(rep.hits.size() == 2);
  // Top-down priority sort: Rock (prio 8) before DepthArea (prio 3)
  CHECK(rep.hits[0].feature_id == 2);
  CHECK(rep.hits[0].feature_name == "Underwater / Awash Rock");
  CHECK(rep.hits[1].feature_id == 1);
  CHECK(rep.hits[1].feature_name == "Depth Area");

  const auto* wle = find_attr(rep.hits[0], "waterLevelEffect");
  CHECK(wle != nullptr);
  CHECK(wle->label == "Water Level Effect");
  CHECK(wle->formatted_value == "Always Underwater / Submerged");

  const auto* rdt = find_attr(rep.hits[0], "reportedDate");
  CHECK(rdt != nullptr);
  CHECK(rdt->formatted_value == "21-DEC-2026");

  CHECK(rep.hits[0].associations.size() == 1);
  CHECK(rep.hits[0].associations[0].association_name == "Additional Information");
  CHECK(rep.hits[0].associations[0].role_name == "Provides Information");
  CHECK(rep.hits[0].associations[0].target_summary.find("Nautical Information") != std::string::npos);

  const auto* drmin = find_attr(rep.hits[1], "depthRangeMinimumValue");
  CHECK(drmin != nullptr);
  CHECK(drmin->formatted_value == "10 m");

  // Obscured click at (10.9, 50.9) inside mask -> must return 0 hits!
  req.lon = 10.9;
  req.lat = 50.9;
  const auto rep_masked = s100::compute_sysdb_pick_report(req);
  CHECK(rep_masked.hits.empty());
}

void test_appendix_d3_s102_wla_and_clearance() {
  s100::Dataset ds;
  ds.product = s100::ProductId::S101;
  ds.dataset_name = "101ENC_D3";

  // 1. DepthArea polygon (depthRangeMinimumValue = 12)
  s100::Feature da;
  da.id = 10;
  da.feature_type = "DepthArea";
  da.geometry.kind = s100::GeometryKind::Polygon;
  da.geometry.polygon = {make_rect_ring(10.0, 50.0, 11.0, 51.0)};
  da.attributes.push_back({"depthRangeMinimumValue", "12", 1, 0, 1});
  ds.features.push_back(da);

  // 2. Sounding MultiPoint (Z = 18 at (10.5, 50.5))
  s100::Feature snd;
  snd.id = 11;
  snd.feature_type = "Sounding";
  snd.geometry.kind = s100::GeometryKind::MultiPoint;
  snd.geometry.multipoint = {{10.5, 50.5, 18.0}};
  ds.features.push_back(snd);

  // 3. Bridge point with verticalClearanceValue = 10 m, verticalDatum = 3 (MSL)
  s100::Feature br_ok;
  br_ok.id = 12;
  br_ok.feature_type = "Bridge";
  br_ok.geometry.kind = s100::GeometryKind::Point;
  br_ok.geometry.point = {10.5, 50.5};
  br_ok.attributes.push_back({"verticalClearanceValue", "10", 1, 0, 1});
  br_ok.attributes.push_back({"verticalDatum", "3", 1, 0, 1});
  ds.features.push_back(br_ok);

  // 4. Overhead cable with height = 10 m, verticalDatum = 12 (MLLW -> mismatch vs S-104 MSL=3)
  s100::Feature cab_bad;
  cab_bad.id = 13;
  cab_bad.feature_type = "CableOverhead";
  cab_bad.geometry.kind = s100::GeometryKind::Point;
  cab_bad.geometry.point = {10.5, 50.5};
  cab_bad.attributes.push_back({"height", "10", 1, 0, 1});
  cab_bad.attributes.push_back({"verticalDatum", "12", 1, 0, 1});
  ds.features.push_back(cab_bad);

  // S-102 3x3 grid over [10, 11] x [50, 51]: center cell (1,1) = 8.5, corner cell (0,0) = 6.2
  std::vector<float> s102_depths = {
      6.2f, 9.0f, 9.0f,
      9.0f, 8.5f, 9.0f,
      9.0f, 9.0f, 9.0f,
  };
  auto s102 = make_s102_grid(10.0, 50.0, 11.0, 51.0, 3, 3, s102_depths, 3);
  // S-104 two frames: +1.0 m at 12:00, +2.5 m at 14:00 (verticalDatum = 3)
  auto s104 = make_s104_two_frames(10.0, 50.0, 11.0, 51.0, 1.0f, 2.5f, 3);

  // Case A: WLA Off -> S-102 substitution only ([S-102])
  s100::SysdbPickRequest req;
  req.lon = 10.5;
  req.lat = 50.5;
  req.tol_deg = 0.01;
  req.wla_mode = s100::WlaMode::Off;
  req.encs.push_back({"101ENC_D3", &ds, nullptr, nullptr, 3});
  req.s102s.push_back({"102TEST_GRID", &s102, nullptr, true});
  req.s104s.push_back({"104TEST_WL", &s104, 0, 0, true});

  const auto rep_s102 = s100::compute_sysdb_pick_report(req);
  const s100::SysdbPickHit* h_da = nullptr;
  const s100::SysdbPickHit* h_snd = nullptr;
  for (const auto& h : rep_s102.hits) {
    if (h.feature_id == 10) h_da = &h;
    if (h.feature_id == 11) h_snd = &h;
  }
  CHECK(h_da != nullptr && h_snd != nullptr);
  // DepthArea takes shallowest S-102 cell = 6.2 m [S-102]
  const auto* da_attr = find_attr(*h_da, "depthRangeMinimumValue");
  CHECK(da_attr && da_attr->substituted && !da_attr->wla_adjusted);
  CHECK(da_attr->formatted_value == "6.2 m [S-102]");
  // Sounding takes center point S-102 cell = 8.5 m [S-102]
  const auto* snd_attr = find_attr(*h_snd, "valueOfSounding");
  CHECK(snd_attr && snd_attr->substituted);
  CHECK(snd_attr->formatted_value == "8.5 m [S-102]");

  // Case B: WLA Option 2 Period [12:00, 14:00]
  // Depth uses min(s104_wl) = +1.0 -> DepthArea 6.2 + 1.0 = 7.2, Sounding 8.5 + 1.0 = 9.5
  // Clearance uses max(s104_wl) = +2.5 -> Bridge 10.0 - 2.5 = 7.5 m Mean Sea Level [WLA from ...]
  // Mismatched datum CableOverhead stays 10 m with datum_incompatible = true!
  req.wla_mode = s100::WlaMode::Option2Period;
  req.wla_from_iso = "2021-11-08T12:00:00Z";
  req.wla_to_iso = "2021-11-08T14:00:00Z";

  const auto rep_wla = s100::compute_sysdb_pick_report(req);
  const s100::SysdbPickHit* w_da = nullptr;
  const s100::SysdbPickHit* w_snd = nullptr;
  const s100::SysdbPickHit* w_br = nullptr;
  const s100::SysdbPickHit* w_cab = nullptr;
  for (const auto& h : rep_wla.hits) {
    if (h.feature_id == 10) w_da = &h;
    if (h.feature_id == 11) w_snd = &h;
    if (h.feature_id == 12) w_br = &h;
    if (h.feature_id == 13) w_cab = &h;
  }
  CHECK(w_da && w_snd && w_br && w_cab);

  const std::string expected_tag = "[WLA from 12:00 08 Nov 2021 to 14:00 08 Nov 2021]";
  const auto* w_da_a = find_attr(*w_da, "depthRangeMinimumValue");
  CHECK(w_da_a && w_da_a->wla_adjusted);
  CHECK(w_da_a->formatted_value == "7.2 m " + expected_tag);

  const auto* w_snd_a = find_attr(*w_snd, "valueOfSounding");
  CHECK(w_snd_a && w_snd_a->wla_adjusted);
  CHECK(w_snd_a->formatted_value == "9.5 m " + expected_tag);

  const auto* w_br_a = find_attr(*w_br, "verticalClearanceValue");
  CHECK(w_br_a && w_br_a->wla_adjusted && !w_br_a->datum_incompatible);
  CHECK(w_br_a->formatted_value == "7.5 m Mean Sea Level " + expected_tag);

  const auto* w_cab_a = find_attr(*w_cab, "height");
  CHECK(w_cab_a && !w_cab_a->wla_adjusted && w_cab_a->datum_incompatible);
  CHECK(w_cab_a->formatted_value.find("10 m Mean Lower Low Water") == 0);
  CHECK(w_cab_a->formatted_value.find("vertical datum mismatch") != std::string::npos);

  // Case C: Multi-product direct overlay samples (S-102, S-104, S-111, S-124) & visibility filter
  s100::CurrentDataset cur;
  cur.dataset_name = "111CUR";
  {
    s100::CurrentFrame cf;
    cf.time_iso = "2021-11-08T12:00:00Z";
    cf.speed.horizontal_crs = cf.direction.horizontal_crs = 4326;
    cf.speed.west = cf.direction.west = 10.0;
    cf.speed.south = cf.direction.south = 50.0;
    cf.speed.east = cf.direction.east = 11.0;
    cf.speed.north = cf.direction.north = 51.0;
    cf.speed.bounds_valid = cf.direction.bounds_valid = true;
    cf.speed.origin_x = cf.direction.origin_x = 10.0;
    cf.speed.origin_y = cf.direction.origin_y = 50.0;
    cf.speed.spacing_x = cf.direction.spacing_x = 0.5;
    cf.speed.spacing_y = cf.direction.spacing_y = 0.5;
    cf.speed.ncols = cf.direction.ncols = 3;
    cf.speed.nrows = cf.direction.nrows = 3;
    cf.speed.depth.assign(9, 1.5f);
    cf.direction.depth.assign(9, 135.0f);
    cur.frames.push_back(std::move(cf));
  }
  s100::NavWarningDataset nwd;
  {
    s100::NavWarning nw;
    nw.id = "NW-001";
    nw.title = "Dredging Operations";
    nw.message = "Keep clear 500m";
    nw.time_iso = "2021-11-08T12:00:00Z";
    s100::Geometry g;
    g.kind = s100::GeometryKind::Polygon;
    g.polygon = {make_rect_ring(10.0, 50.0, 11.0, 51.0)};
    nw.geometries.push_back(std::move(g));
    nwd.warnings.push_back(std::move(nw));
  }
  req.s111s.push_back({"111CUR", &cur, true});
  req.s124s.push_back({"124NW", &nwd, true});
  const auto rep_mp = s100::compute_sysdb_pick_report(req);
  bool saw_102 = false, saw_104 = false, saw_111 = false, saw_124 = false;
  for (const auto& h : rep_mp.hits) {
    if (h.kind == s100::SysdbPickHit::Kind::S102Sample) saw_102 = true;
    if (h.kind == s100::SysdbPickHit::Kind::S104Sample) saw_104 = true;
    if (h.kind == s100::SysdbPickHit::Kind::S111Sample) saw_111 = true;
    if (h.kind == s100::SysdbPickHit::Kind::S124Warning) saw_124 = true;
  }
  CHECK(saw_102 && saw_104 && saw_111 && saw_124);

  // Hidden S-111 & S-124 must not appear
  req.s111s[0].visible = false;
  req.s124s[0].visible = false;
  const auto rep_hidden = s100::compute_sysdb_pick_report(req);
  for (const auto& h : rep_hidden.hits) {
    CHECK(h.kind != s100::SysdbPickHit::Kind::S111Sample);
    CHECK(h.kind != s100::SysdbPickHit::Kind::S124Warning);
  }
}

}  // namespace

void test_sysdb_pick_report() {
  test_formatters_and_vertical_datum();
  test_mask_culling_priority_and_fc_formatting();
  test_appendix_d3_s102_wla_and_clearance();
  std::printf("s100_sysdb_pick_report PASS\n");
}
