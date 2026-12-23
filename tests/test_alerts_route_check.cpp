#include "s100/alerts.hpp"
#include "s100/dataset.hpp"
#include "s100/feature_catalogue.hpp"
#include "s100/portrayal_catalogue.hpp"
#include "s100/portrayal_engine.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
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

s100::Geometry make_point(double lon, double lat) {
  s100::Geometry g;
  g.kind = s100::GeometryKind::Point;
  g.point = {lon, lat};
  return g;
}

s100::Geometry make_line(std::vector<s100::Point> pts) {
  s100::Geometry g;
  g.kind = s100::GeometryKind::LineString;
  g.line = std::move(pts);
  return g;
}

s100::Geometry make_box_poly(double w, double s, double e, double n) {
  s100::Geometry g;
  g.kind = s100::GeometryKind::Polygon;
  s100::Ring r;
  r.points = {{w, s}, {e, s}, {e, n}, {w, n}, {w, s}};
  g.polygon.push_back(std::move(r));
  return g;
}

}  // namespace

int main() {
  const fs::path pc_root = src_root() / "catalogues/S-101/PC_2.0.0";
  const fs::path fc_path = src_root() / "catalogues/S-101/S-101_FC_2.0.0.xml";
  const fs::path ac_xml = pc_root / "AlertCatalog-S101.xml";

  // 1. Alert Catalog XML loading (direct & via portrayal_catalogue.xml)
  s100::AlertCatalog cat;
  s100::LoadError err;
  check(s100::load_alert_catalog(ac_xml, cat, &err), "load_alert_catalog(AlertCatalog-S101.xml)");
  check(cat.version == "1.2", "AlertCatalog version == 1.2");
  check(cat.messages.size() == 8, "AlertCatalog has 8 messages");
  check(cat.highlights.size() == 3, "AlertCatalog has 3 highlights");
  check(cat.alerts.size() == 3, "AlertCatalog has 3 alerts");

  s100::AlertCatalog cat_pc;
  check(s100::load_alert_catalog_for_pc(pc_root, cat_pc, &err),
        "load_alert_catalog_for_pc(PC_2.0.0)");
  check(cat_pc.alerts.size() == 3, "PC-resolved AlertCatalog has 3 alerts");

  const auto* sc = cat.find_alert("SafetyContour");
  const auto* pa = cat.find_alert("ProhAre");
  const auto* nh = cat.find_alert("NavHazard");
  check(sc != nullptr && pa != nullptr && nh != nullptr, "SafetyContour/ProhAre/NavHazard exist");
  if (sc && pa && nh) {
    check(sc->route_monitor.default_priority == s100::AlertPriority::Alarm,
          "SafetyContour monitor default Alarm");
    check(sc->route_plan.default_priority == s100::AlertPriority::Indication,
          "SafetyContour plan default Indication");
    check(pa->route_monitor.default_priority == s100::AlertPriority::Caution,
          "ProhAre monitor default Caution");
    check(pa->route_monitor.allowed_priorities.size() == 3, "ProhAre monitor 3 allowed priorities");
    check(nh->route_monitor.default_priority == s100::AlertPriority::Warning,
          "NavHazard monitor default Warning");
    check(nh->route_monitor.allowed_priorities.size() == 3, "NavHazard monitor 3 allowed priorities");
  }
  const auto* pa_hl = cat.find_highlight("ProhAreHighlight");
  check(pa_hl != nullptr && pa_hl->viewing_groups.size() == 13,
        "ProhAreHighlight has 13 viewingGroups (53012..53024)");

  // 2. parse_alert_reference (1-token, 3-token, invalid)
  {
    const auto r1 = s100::parse_alert_reference("SafetyContour");
    check(r1.valid && r1.alert_id == "SafetyContour" && !r1.plan_viewing_group.has_value() &&
              !r1.monitor_viewing_group.has_value(),
          "parse_alert_reference 1-token");

    const auto r3 = s100::parse_alert_reference("ProhAre,53014,53014");
    check(r3.valid && r3.alert_id == "ProhAre" && r3.plan_viewing_group == 53014 &&
              r3.monitor_viewing_group == 53014,
          "parse_alert_reference 3-token");

    const auto r3_empty_plan = s100::parse_alert_reference("ProhAre,,53017");
    check(r3_empty_plan.valid && !r3_empty_plan.plan_viewing_group.has_value() &&
              r3_empty_plan.monitor_viewing_group == 53017,
          "parse_alert_reference 3-token empty plan vg");

    check(!s100::parse_alert_reference("").valid, "parse_alert_reference empty invalid");
    check(!s100::parse_alert_reference("ProhAre,53014").valid, "parse_alert_reference 2-token invalid");
    check(!s100::parse_alert_reference("ProhAre,abc,53014").valid,
          "parse_alert_reference non-numeric vg invalid");
  }

  // 3. Synthetic dataset for Route Planning, Route Monitoring, ZOC Table 3, Priority Override,
  //    ViewingGroup highlight-off, and S-98 §16 Alert-before-Indication ordering.
  //    Around (lon=10.0, lat=0.0) where 1 deg ~ 111320 m -> 0.001 deg ~ 111.32 m.
  s100::Dataset ds;
  ds.product = s100::ProductId::S101;
  {
    // Feature 101: SafetyContour curve crossing route at lon=10.005
    s100::Feature f;
    f.id = 101;
    f.feature_type = "DepthContour";
    f.geometry = make_line({{10.005, -0.005}, {10.005, 0.005}});
    ds.features.push_back(f);
  }
  {
    // Feature 102: NavHazard wreck at lat=+0.0008 (~89 m north of route centerline y=0)
    // Outside 50 m base corridor, inside 50 + 50 = 100 m ZOC B extended corridor!
    s100::Feature f;
    f.id = 102;
    f.feature_type = "Wreck";
    f.geometry = make_point(10.003, 0.0008);
    ds.features.push_back(f);
  }
  {
    // Feature 103: ProhAre polygon overlapping route
    s100::Feature f;
    f.id = 103;
    f.feature_type = "RestrictedAreaNavigational";
    f.geometry = make_box_poly(10.006, -0.002, 10.009, 0.002);
    ds.features.push_back(f);
  }
  {
    // Feature 104: Shared object that triggers BOTH SafetyContour (Alarm) AND ProhAre (Indication)
    s100::Feature f;
    f.id = 104;
    f.feature_type = "Obstruction";
    f.geometry = make_point(10.002, 0.0);
    ds.features.push_back(f);
  }
  {
    // Feature 201: QualityOfBathymetricData covering the route with CATZOC = 3 (B = 50 m)
    s100::Feature f;
    f.id = 201;
    f.feature_type = "QualityOfBathymetricData";
    f.geometry = make_box_poly(9.99, -0.02, 10.02, 0.02);
    f.attributes.push_back({"categoryOfZoneOfConfidence", "3", 1, 0, 1});
    ds.features.push_back(f);
  }

  std::vector<s100::DrawingInstruction> instrs;
  auto add_inst = [&](std::uint64_t fid, const std::string& alert_ref, const s100::Geometry& g) {
    s100::DrawingInstruction di;
    di.feature_id = fid;
    di.alert_reference = alert_ref;
    di.geometries.push_back(g);
    instrs.push_back(std::move(di));
  };
  add_inst(101, "SafetyContour", ds.features[0].geometry);
  add_inst(102, "NavHazard", ds.features[1].geometry);
  add_inst(103, "ProhAre,53014,53014", ds.features[2].geometry);
  // Shared feature 104: emit ProhAre BEFORE SafetyContour to verify S-98 §16 reorders Alert before Indication
  add_inst(104, "ProhAre,53014,53014", ds.features[3].geometry);
  add_inst(104, "SafetyContour", ds.features[3].geometry);

  // 3a. Route Planning corridor check -> all hits are Indication
  {
    s100::RouteAlertCheckRequest req;
    req.mode = s100::AlertCheckMode::RoutePlan;
    req.route = {{10.0, 0.0}, {10.01, 0.0}};
    req.cross_track_m = 50.0;
    req.zoc_extend = false;

    const auto res = s100::evaluate_route_alerts(cat, ds, instrs, req);
    check(res.mode == s100::AlertCheckMode::RoutePlan, "RoutePlan mode echoed");
    check(res.hits.size() == 4, "RoutePlan hits 101, 103, 104(ProhAre), 104(SafetyContour); misses 102 (~89m > 50m)");
    for (const auto& h : res.hits) {
      check(h.priority == s100::AlertPriority::Indication, "RoutePlan hits have Indication priority");
      check(h.feature_id != 102, "Feature 102 (~89m) misses 50m base corridor");
    }
    const std::string txt = s100::format_alert_check_text(res);
    check(txt.find("Mode: plan") != std::string::npos, "format_alert_check_text contains Mode: plan");
  }

  // 3b. S-98 Table 3 ZOC extension: miss without zoc_extend -> hit with zoc_extend (CATZOC B = +50 m -> 100 m)
  {
    s100::RouteAlertCheckRequest req;
    req.mode = s100::AlertCheckMode::RoutePlan;
    req.route = {{10.0, 0.0}, {10.01, 0.0}};
    req.cross_track_m = 50.0;
    req.zoc_extend = true;

    const auto res = s100::evaluate_route_alerts(cat, ds, instrs, req);
    check(res.zoc.applied && res.zoc.category == "B" && std::abs(res.zoc.extension_m - 50.0) < 1e-6,
          "ZOC B applies +50 m extension");
    check(std::abs(res.effective_half_width_m - 100.0) < 1e-6, "Effective half-width = 100 m");
    bool found_102 = false;
    for (const auto& h : res.hits) {
      if (h.feature_id == 102 && h.alert_id == "NavHazard") found_102 = true;
    }
    check(found_102, "Feature 102 (~89m) hits after ZOC B +50m extension");
  }

  // 3c. Explicit horizontalPositionUncertainty -> uncertaintyFixed overrides CATZOC A1 (5 m)
  {
    s100::Dataset ds_hpu = ds;
    ds_hpu.features[4].attributes.clear();
    ds_hpu.features[4].attributes.push_back({"categoryOfZoneOfConfidence", "1", 1, 0, 1});  // A1 = 5m
    ds_hpu.features[4].attributes.push_back({"horizontalPositionUncertainty", "", 1, 0, 1});  // idx 2
    ds_hpu.features[4].attributes.push_back({"uncertaintyFixed", "60.0", 1, 2, 1});  // parent 2 -> 60m

    s100::RouteAlertCheckRequest req;
    req.mode = s100::AlertCheckMode::RoutePlan;
    req.route = {{10.0, 0.0}, {10.01, 0.0}};
    req.cross_track_m = 50.0;
    req.zoc_extend = true;
    const auto res = s100::evaluate_route_alerts(cat, ds_hpu, instrs, req);
    check(res.zoc.applied && res.zoc.category == "HPU" && std::abs(res.zoc.extension_m - 60.0) < 1e-6,
          "Explicit HPU uncertaintyFixed=60m used over A1=5m");
  }

  // 3d. Route Monitoring look-ahead (varying course/speed/lookahead), priority override & S-98 §16 ordering
  {
    // Course 090 deg (East), 12 kn, 3 min -> 12 * 1852 * (3/60) = 1111.2 m (~0.01 deg)
    s100::RouteAlertCheckRequest req;
    req.mode = s100::AlertCheckMode::RouteMonitor;
    req.own_ship = {10.0, 0.0, 90.0, 12.0, 3.0, true};
    req.cross_track_m = 50.0;
    req.zoc_extend = true;  // +50m -> 100m, hits 101, 102, 103, 104(SafetyContour), 104(ProhAre)
    // Override ProhAre to Indication, NavHazard to Caution
    req.priority_overrides["ProhAre"] = s100::AlertPriority::Indication;
    req.priority_overrides["NavHazard"] = s100::AlertPriority::Caution;

    const auto res = s100::evaluate_route_alerts(cat, ds, instrs, req);
    check(std::abs(res.lookahead_distance_m - 1111.2) < 0.5, "Look-ahead distance = 1111.2 m");
    check(res.hits.size() == 5, "RouteMonitor hits all 5 alert pairs");
    check(res.highlights.size() == 5, "All 5 highlights emitted");

    // Verify priority overrides
    bool saw_102_caution = false;
    bool saw_103_indication = false;
    for (const auto& h : res.hits) {
      if (h.feature_id == 102 && h.alert_id == "NavHazard" &&
          h.priority == s100::AlertPriority::Caution) {
        saw_102_caution = true;
      }
      if (h.feature_id == 103 && h.alert_id == "ProhAre" &&
          h.priority == s100::AlertPriority::Indication) {
        saw_103_indication = true;
      }
    }
    check(saw_102_caution, "NavHazard priority override to Caution applied");
    check(saw_103_indication, "ProhAre priority override to Indication applied");

    // Verify S-98 §16: on shared feature 104, Alarm (Alert) highlight draws strictly BEFORE Indication
    int idx_104_alarm = -1;
    int idx_104_ind = -1;
    bool seen_indication = false;
    bool alert_before_indication_global = true;
    for (std::size_t i = 0; i < res.highlights.size(); ++i) {
      const auto& hl = res.highlights[i];
      if (!hl.is_alert) seen_indication = true;
      if (hl.is_alert && seen_indication) alert_before_indication_global = false;
      if (hl.feature_id == 104 && hl.alert_id == "SafetyContour") idx_104_alarm = static_cast<int>(i);
      if (hl.feature_id == 104 && hl.alert_id == "ProhAre") idx_104_ind = static_cast<int>(i);
    }
    check(alert_before_indication_global, "S-98 §16 global Alert-before-Indication ordering");
    check(idx_104_alarm >= 0 && idx_104_ind >= 0 && idx_104_alarm < idx_104_ind,
          "S-98 §16 shared feature 104: Alert highlight strictly before Indication");

    // Change course to 270 deg (West, away from hazards) -> 0 hits
    req.own_ship.course_deg = 270.0;
    const auto res_west = s100::evaluate_route_alerts(cat, ds, instrs, req);
    check(res_west.hits.empty(), "Course 270 deg away from hazards produces 0 hits");

    // Shorter lookahead (0.2 min -> ~74 m East) -> misses 101/102/103/104
    req.own_ship.course_deg = 90.0;
    req.own_ship.lookahead_min = 0.2;
    const auto res_short = s100::evaluate_route_alerts(cat, ds, instrs, req);
    check(res_short.hits.empty(), "Short 0.2 min lookahead misses distant hazards");
  }

  // 3e. Hidden viewingGroup suppresses highlight & emits *HighlightOffMsg
  {
    s100::RouteAlertCheckRequest req;
    req.mode = s100::AlertCheckMode::RouteMonitor;
    req.own_ship = {10.0, 0.0, 90.0, 12.0, 3.0, true};
    req.cross_track_m = 50.0;
    req.zoc_extend = true;
    req.hidden_viewing_groups = {53010, 53014};

    const auto res = s100::evaluate_route_alerts(cat, ds, instrs, req);
    bool saw_sc_off = false, saw_pa_off = false;
    for (const auto& n : res.highlight_off_notices) {
      if (n.message_id == "SafetyContourHighlightOffMsg" && n.viewing_group == 53010) {
        saw_sc_off = true;
      }
      if (n.message_id == "ProhAreHighlightOffMsg" && n.viewing_group == 53014) {
        saw_pa_off = true;
      }
    }
    check(saw_sc_off, "Hidden vg 53010 emits SafetyContourHighlightOffMsg");
    check(saw_pa_off, "Hidden vg 53014 emits ProhAreHighlightOffMsg");
    for (const auto& hl : res.highlights) {
      check(hl.alert_id != "SafetyContour" && hl.alert_id != "ProhAre",
            "Suppressed SafetyContour & ProhAre highlights omitted from draw list");
    }
    check(res.highlights.size() == 1 && res.highlights[0].alert_id == "NavHazard",
          "Unsuppressed NavHazard highlight still drawn");
  }

  // 4. End-to-end real testdata/s101 portrayal AlertReference check
  {
    s100::Dataset real_ds;
    const fs::path cell = src_root() / "testdata/s101/101AA00DS0008.000";
    check(s100::load_s101(cell, real_ds, &err), "load_s101(101AA00DS0008.000)");
    s100::FeatureCatalogue fc;
    s100::PortrayalCatalogue pc;
    std::string perr;
    check(s100::load_feature_catalogue(fc_path, fc, &perr), "load S-101 FC");
    check(s100::load_portrayal_catalogue(pc_root, pc, &perr), "load S-101 PC");
    const auto ctx = s100::PortrayalContext::defaults(pc);
    s100::DrawingInstructions real_instrs;
    check(s100::portray(real_ds, fc, pc, ctx, real_instrs, &perr), "portray 101AA00DS0008.000");

    std::size_t alert_ref_count = 0;
    for (const auto& di : real_instrs) {
      if (!di.alert_reference.empty()) ++alert_ref_count;
    }
    check(alert_ref_count > 0, "Real S-101 portrayal emits non-empty alert_reference instructions");

    const auto b = real_ds.bounds();
    s100::RouteAlertCheckRequest req;
    req.mode = s100::AlertCheckMode::RoutePlan;
    req.route = {{b.west, b.south}, {b.east, b.north}};
    req.cross_track_m = 500.0;
    req.zoc_extend = true;
    const auto res = s100::evaluate_route_alerts(cat, real_ds, real_instrs, req);
    check(!res.hits.empty(), "Real S-101 diagonal route hits AlertReference features");
    check(!res.highlights.empty(), "Real S-101 route emits alert highlights");
    std::printf("s100_alerts_route_check: real_alert_refs=%zu hits=%zu highlights=%zu\n",
                alert_ref_count, res.hits.size(), res.highlights.size());
  }

  if (g_failures > 0) {
    std::fprintf(stderr, "s100_alerts_route_check: %d failure(s)\n", g_failures);
    return 1;
  }
  std::printf("s100_alerts_route_check: ALL CHECKS PASSED\n");
  return 0;
}
