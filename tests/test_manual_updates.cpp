#include "s100/manual_update_catalogue.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

#define CHECK(cond)                                                              \
  do {                                                                           \
    if (!(cond)) {                                                               \
      std::cerr << "CHECK failed at " << __FILE__ << ":" << __LINE__ << ": "     \
                << #cond << "\n";                                                \
      std::exit(1);                                                              \
    }                                                                            \
  } while (0)

namespace {

void test_registry_14_symbols_and_geometry_binding() {
  const auto& reg = s100::manual_update_symbol_registry();
  CHECK(reg.size() == 14);
  int pts = 0, crv = 0, srf = 0;
  for (const auto& s : reg) {
    if (s.geometry == s100::ManualUpdateGeometry::Point) ++pts;
    else if (s.geometry == s100::ManualUpdateGeometry::Curve) ++crv;
    else if (s.geometry == s100::ManualUpdateGeometry::Surface) ++srf;
    CHECK(s100::lookup_manual_update_symbol(s.canonical_key, s.geometry).has_value());
    CHECK(s100::lookup_manual_update_symbol(s.display_name, s.geometry).has_value());
  }
  CHECK(pts == 8 && crv == 3 && srf == 3);

  // Strict geometry binding rejects mismatches.
  CHECK(!s100::lookup_manual_update_symbol("Restricted Area", s100::ManualUpdateGeometry::Point).has_value());
  CHECK(!s100::lookup_manual_update_symbol("Wreck", s100::ManualUpdateGeometry::Surface).has_value());
  CHECK(!s100::lookup_manual_update_symbol("Cable", s100::ManualUpdateGeometry::Point).has_value());
  CHECK(!s100::lookup_manual_update_symbol("NoSuchSymbol", s100::ManualUpdateGeometry::Point).has_value());
}

void test_validation_and_actions() {
  s100::ManualUpdatesScenario sc;
  sc.safety_contour_m = 10.0;

  // Missing provenance -> invalid.
  s100::ManualUpdateEntrySpec no_prov;
  no_prov.id = "MU_NOPROV";
  no_prov.geometry = s100::ManualUpdateGeometry::Point;
  no_prov.symbol_key = "buoy";
  no_prov.point_count = 1;
  sc.updates.push_back(no_prov);

  // Delete without target_feature_id -> invalid.
  s100::ManualUpdateEntrySpec del_no_tgt;
  del_no_tgt.id = "MU_DEL_NOTGT";
  del_no_tgt.action = s100::ManualUpdateAction::Delete;
  del_no_tgt.geometry = s100::ManualUpdateGeometry::Point;
  del_no_tgt.symbol_key = "buoy";
  del_no_tgt.source = "NtM 12/26";
  del_no_tgt.entered_by = "2/O";
  del_no_tgt.entered_utc = "2026-12-24T01:00:00Z";
  del_no_tgt.point_count = 1;
  sc.updates.push_back(del_no_tgt);

  // Depth missing depth_value_m -> invalid.
  s100::ManualUpdateEntrySpec depth_no_val = del_no_tgt;
  depth_no_val.id = "MU_DEPTH_NOVAL";
  depth_no_val.action = s100::ManualUpdateAction::Add;
  depth_no_val.symbol_key = "depth";
  sc.updates.push_back(depth_no_val);

  // Caution Area missing information_text & insufficient points (< 3) -> invalid.
  s100::ManualUpdateEntrySpec caut_bad = del_no_tgt;
  caut_bad.id = "MU_CAUT_BAD";
  caut_bad.action = s100::ManualUpdateAction::Add;
  caut_bad.geometry = s100::ManualUpdateGeometry::Surface;
  caut_bad.symbol_key = "caution_area";
  caut_bad.point_count = 2;
  sc.updates.push_back(caut_bad);

  // Valid Delete with target_feature_id -> Indication & preserves_official_enc.
  s100::ManualUpdateEntrySpec del_ok = del_no_tgt;
  del_ok.id = "MU_DEL_OK";
  del_ok.target_feature_id = "ENC_BUOY_42";
  sc.updates.push_back(del_ok);

  s100::ManualUpdatesReport rep;
  std::string err;
  CHECK(s100::evaluate_manual_updates(sc, &rep, &err));
  CHECK(rep.official_enc_preserved);
  CHECK(rep.invalid_count == 4);
  CHECK(rep.valid_count == 1);
  CHECK(rep.active_count == 1);
  CHECK(rep.indication_count == 1);
  for (const auto& r : rep.results) {
    CHECK(r.preserves_official_enc);
  }
  CHECK(rep.results[4].valid && rep.results[4].displayed &&
        rep.results[4].alert_level == s100::ManualUpdateAlertLevel::Indication);
}

void test_alert_matrix_and_archival() {
  auto make_valid = [](const std::string& id, s100::ManualUpdateGeometry g,
                       const std::string& sym, std::size_t pts) {
    s100::ManualUpdateEntrySpec u;
    u.id = id;
    u.action = s100::ManualUpdateAction::Add;
    u.geometry = g;
    u.symbol_key = sym;
    u.source = "NtM 44/2026";
    u.entered_by = "C/O";
    u.entered_utc = "2026-12-24T02:00:00Z";
    u.point_count = pts;
    return u;
  };

  s100::ManualUpdatesScenario sc;
  sc.safety_contour_m = 10.0;

  // Depth <= 10 -> Alarm
  auto u1 = make_valid("D_SHALLOW", s100::ManualUpdateGeometry::Point, "depth", 1);
  u1.depth_value_m = 8.5;
  sc.updates.push_back(u1);

  // Depth > 10 -> None
  auto u2 = make_valid("D_DEEP", s100::ManualUpdateGeometry::Point, "depth", 1);
  u2.depth_value_m = 14.0;
  sc.updates.push_back(u2);

  // Wreck without depth -> Alarm
  auto u3 = make_valid("W_NODEPTH", s100::ManualUpdateGeometry::Point, "wreck", 1);
  sc.updates.push_back(u3);

  // Obstruction > 10 -> None
  auto u4 = make_valid("O_DEEP", s100::ManualUpdateGeometry::Point, "obstruction", 1);
  u4.depth_value_m = 18.0;
  sc.updates.push_back(u4);

  // Underwater -> Warning
  auto u5 = make_valid("UW_ROCK", s100::ManualUpdateGeometry::Point, "underwater", 1);
  u5.information_text = "Uncharted rock awash";
  sc.updates.push_back(u5);

  // Danger Curve -> Warning
  auto u6 = make_valid("CRV_DANGER", s100::ManualUpdateGeometry::Curve, "danger", 2);
  sc.updates.push_back(u6);

  // Restricted Area -> Indication
  auto u7 = make_valid("SRF_RESTR", s100::ManualUpdateGeometry::Surface, "restricted_area", 4);
  u7.information_text = "Dredging exclusion zone";
  sc.updates.push_back(u7);

  // Cable -> Indication
  auto u8 = make_valid("CRV_CABLE", s100::ManualUpdateGeometry::Curve, "cable", 3);
  sc.updates.push_back(u8);

  // Beacon -> None
  auto u9 = make_valid("PT_BEACON", s100::ManualUpdateGeometry::Point, "beacon", 1);
  sc.updates.push_back(u9);

  // Archived shallow wreck -> displayed == false, alert == None, archived_count == 1
  auto u10 = make_valid("W_ARCHIVED", s100::ManualUpdateGeometry::Point, "wreck", 1);
  u10.depth_value_m = 5.0;
  u10.archived = true;
  sc.updates.push_back(u10);

  s100::ManualUpdatesReport rep;
  std::string err;
  CHECK(s100::evaluate_manual_updates(sc, &rep, &err));
  CHECK(rep.valid_count == 10);
  CHECK(rep.active_count == 9);
  CHECK(rep.archived_count == 1);
  CHECK(rep.alarm_count == 2);
  CHECK(rep.warning_count == 2);
  CHECK(rep.indication_count == 2);
  CHECK(!rep.results[9].displayed);
  CHECK(rep.results[9].alert_level == s100::ManualUpdateAlertLevel::None);
}

void test_ini_parse_and_determinism() {
  const std::string ini = R"(
[meta]
safety_contour_m = 10.0
voyage_id = VOY_SG_2026_12

[update]
id = MU-001
action = add
geometry = point
symbol = Wreck
source = NAVTEX A123
entered_by = 2/O
entered_utc = 2026-12-24T04:00:00Z
depth_value_m = 7.2
point_count = 1
)";

  s100::ManualUpdatesScenario sc;
  std::string err;
  CHECK(s100::parse_manual_updates_spec_text(ini, &sc, &err));
  s100::ManualUpdatesReport r1, r2;
  CHECK(s100::evaluate_manual_updates(sc, &r1, &err));
  CHECK(s100::evaluate_manual_updates(sc, &r2, &err));
  const std::string t1 = s100::format_manual_updates_text(r1);
  const std::string t2 = s100::format_manual_updates_text(r2);
  CHECK(t1 == t2);
  CHECK(t1.find("VOY_SG_2026_12") != std::string::npos);
  CHECK(t1.find("ALARM") != std::string::npos);

  // Malformed INI rejected.
  s100::ManualUpdatesScenario bad;
  CHECK(!s100::parse_manual_updates_spec_text("[unknown]\na=1\n", &bad, &err));
  CHECK(!s100::parse_manual_updates_spec_text("[meta]\nsafety_contour_m=-5\n", &bad, &err));
  CHECK(!s100::parse_manual_updates_spec_text("[update]\naction=explode\n", &bad, &err));
  CHECK(!s100::parse_manual_updates_spec_text("[update]\ngeometry=voxel\n", &bad, &err));
}

}  // namespace

int main() {
  test_registry_14_symbols_and_geometry_binding();
  test_validation_and_actions();
  test_alert_matrix_and_archival();
  test_ini_parse_and_determinism();
  std::cout << "s100_manual_updates: ALL CHECKS PASSED\n";
  return 0;
}
