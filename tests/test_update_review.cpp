// Native s100_core CTest for IHO-S100-UPDATE-REVIEW (S-98 §12.12 + Appendix A).
#include "s100/update_review.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void CHECK(bool cond, const char* msg) {
  if (!cond) {
    std::fprintf(stderr, "FAIL: %s\n", msg);
    ++g_failures;
  }
}

s100::Feature make_point_feat(std::uint64_t id, const std::string& type, double lon, double lat,
                              const std::string& attr_code = "", const std::string& attr_val = "") {
  s100::Feature f;
  f.id = id;
  f.feature_type = type;
  f.geometry.kind = s100::GeometryKind::Point;
  f.geometry.point = {lon, lat};
  if (!attr_code.empty()) {
    s100::Attribute a;
    a.code = attr_code;
    a.value = attr_val;
    f.attributes.push_back(a);
  }
  return f;
}

s100::Feature make_curve_feat(std::uint64_t id, const std::string& type,
                              std::vector<s100::Point> pts,
                              const std::string& attr_code = "", const std::string& attr_val = "") {
  s100::Feature f;
  f.id = id;
  f.feature_type = type;
  f.geometry.kind = s100::GeometryKind::LineString;
  f.geometry.line = std::move(pts);
  if (!attr_code.empty()) {
    s100::Attribute a;
    a.code = attr_code;
    a.value = attr_val;
    f.attributes.push_back(a);
  }
  return f;
}

s100::Feature make_surface_feat(std::uint64_t id, const std::string& type,
                                std::vector<s100::Point> ring_pts,
                                const std::string& attr_code = "",
                                const std::string& attr_val = "") {
  s100::Feature f;
  f.id = id;
  f.feature_type = type;
  f.geometry.kind = s100::GeometryKind::Polygon;
  f.geometry.polygon.push_back(s100::Ring{std::move(ring_pts)});
  if (!attr_code.empty()) {
    s100::Attribute a;
    a.code = attr_code;
    a.value = attr_val;
    f.attributes.push_back(a);
  }
  return f;
}

bool has_sym(const std::vector<std::string>& v, const std::string& s) {
  for (const auto& x : v) {
    if (x == s) return true;
  }
  return false;
}

}  // namespace

int main() {
  // 1. Exact S-98 §12.12.3.1 automatic update highlight mapping
  {
    const auto ap = s100::auto_update_highlight_symbols(s100::AutoUpdateChangeKind::Added,
                                                        s100::UpdateGeometryKind::Point);
    CHECK(ap.point_symbols == std::vector<std::string>{"CHRVID01"} && ap.line_styles.empty(),
          "Added Point -> CHRVID01");

    const auto ac = s100::auto_update_highlight_symbols(s100::AutoUpdateChangeKind::Added,
                                                        s100::UpdateGeometryKind::Curve);
    CHECK(ac.point_symbols.empty() && ac.line_styles == std::vector<std::string>{"CHRVID02"},
          "Added Curve -> CHRVID02");

    const auto as = s100::auto_update_highlight_symbols(s100::AutoUpdateChangeKind::Added,
                                                        s100::UpdateGeometryKind::Surface);
    CHECK(has_sym(as.point_symbols, "CHRVID01") && has_sym(as.line_styles, "CHRVID02"),
          "Added Surface -> CHRVID01 + CHRVID02");

    const auto dp = s100::auto_update_highlight_symbols(s100::AutoUpdateChangeKind::Deleted,
                                                        s100::UpdateGeometryKind::Point);
    CHECK(dp.point_symbols == std::vector<std::string>{"CHRVDEL1"} && dp.line_styles.empty(),
          "Deleted Point -> CHRVDEL1");

    const auto dc = s100::auto_update_highlight_symbols(s100::AutoUpdateChangeKind::Deleted,
                                                        s100::UpdateGeometryKind::Curve);
    CHECK(dc.point_symbols.empty() && dc.line_styles == std::vector<std::string>{"CHRVDEL2"},
          "Deleted Curve -> CHRVDEL2");

    const auto ds = s100::auto_update_highlight_symbols(s100::AutoUpdateChangeKind::Deleted,
                                                        s100::UpdateGeometryKind::Surface);
    CHECK(has_sym(ds.point_symbols, "CHRVDEL1") && has_sym(ds.line_styles, "CHRVDEL2"),
          "Deleted Surface -> CHRVDEL1 + CHRVDEL2");

    const auto mp = s100::auto_update_highlight_symbols(s100::AutoUpdateChangeKind::Modified,
                                                        s100::UpdateGeometryKind::Point);
    CHECK(has_sym(mp.point_symbols, "CHRVID01") && has_sym(mp.point_symbols, "CHRVDEL1"),
          "Modified Point -> CHRVID01 + CHRVDEL1");

    const auto mc = s100::auto_update_highlight_symbols(s100::AutoUpdateChangeKind::Modified,
                                                        s100::UpdateGeometryKind::Curve);
    CHECK(has_sym(mc.line_styles, "CHRVID02") && has_sym(mc.line_styles, "CHRVDEL2"),
          "Modified Curve -> CHRVID02 + CHRVDEL2");

    const auto ms = s100::auto_update_highlight_symbols(s100::AutoUpdateChangeKind::Modified,
                                                        s100::UpdateGeometryKind::Surface);
    CHECK(has_sym(ms.point_symbols, "CHRVID01") && has_sym(ms.point_symbols, "CHRVDEL1") &&
              has_sym(ms.line_styles, "CHRVID02") && has_sym(ms.line_styles, "CHRVDEL2"),
          "Modified Surface -> all 4 CHRV symbols");
  }

  // 2. diff_enc_datasets: Added, Deleted (preserved geometry), Modified (geom + attr), UpdateInformation, immutability
  s100::Dataset base;
  base.dataset_name = "101AA00DS0003.000";
  base.edition_number = 9;
  base.update_number = 0;
  base.features.push_back(make_point_feat(101, "BuoyLateral", 61.90, -32.55, "colour", "red"));
  base.features.push_back(
      make_curve_feat(102, "DepthContour", {{61.88, -32.56}, {61.92, -32.56}}, "valueOfDepthContour", "10"));
  base.features.push_back(make_surface_feat(
      103, "DepthArea",
      {{61.87, -32.58}, {61.93, -32.58}, {61.93, -32.54}, {61.87, -32.54}, {61.87, -32.58}},
      "depthRangeMinimumValue", "5"));
  base.features.push_back(make_point_feat(104, "Wreck", 61.91, -32.53, "valueOfSounding", "8.5"));

  s100::Dataset updated;
  updated.dataset_name = "101AA00DS0003.000";
  updated.edition_number = 9;
  updated.update_number = 1;
  // 101 unchanged
  updated.features.push_back(make_point_feat(101, "BuoyLateral", 61.90, -32.55, "colour", "red"));
  // 102 modified (geometry shifted)
  updated.features.push_back(
      make_curve_feat(102, "DepthContour", {{61.88, -32.565}, {61.92, -32.565}}, "valueOfDepthContour", "10"));
  // 103 modified (attribute changed)
  updated.features.push_back(make_surface_feat(
      103, "DepthArea",
      {{61.87, -32.58}, {61.93, -32.58}, {61.93, -32.54}, {61.87, -32.54}, {61.87, -32.58}},
      "depthRangeMinimumValue", "4.5"));
  // 104 deleted (absent in updated)
  // 105 added
  updated.features.push_back(make_point_feat(105, "Obstruction", 61.94, -32.52, "valueOfSounding", "6.0"));
  // 200 UpdateInformation feature
  {
    s100::Feature ui = make_point_feat(200, "UpdateInformation", 61.91, -32.55);
    ui.attributes.push_back({"updateDescription", "Shoaling reported and wreck removed", 1, 0, 1});
    ui.attributes.push_back({"updateReference", "NtM 2026-14/312", 1, 0, 1});
    ui.attributes.push_back({"sourceDate", "2026-03-20", 1, 0, 1});
    updated.features.push_back(ui);
  }

  const std::size_t base_before = base.features.size();
  const std::size_t upd_before = updated.features.size();
  const auto diff = s100::diff_enc_datasets(base, updated);
  CHECK(base.features.size() == base_before && updated.features.size() == upd_before,
        "official datasets remain strictly immutable after diff");
  // 105 + 200 are Added, 104 Deleted, 102 + 103 Modified
  CHECK(diff.added_count == 2, "2 Added features (Obstruction + UpdateInformation)");
  CHECK(diff.deleted_count == 1, "1 Deleted feature (Wreck 104)");
  CHECK(diff.modified_count == 2, "2 Modified features (DepthContour 102 + DepthArea 103)");
  CHECK(diff.update_information.size() == 1, "1 UpdateInformation extracted");
  if (!diff.update_information.empty()) {
    CHECK(diff.update_information[0].update_reference == "NtM 2026-14/312",
          "UpdateInformation reference extracted");
    CHECK(diff.update_information[0].update_description.find("Shoaling") != std::string::npos,
          "UpdateInformation description extracted");
  }
  bool saw_deleted_geom = false;
  bool saw_mod_curve = false;
  bool saw_mod_surface = false;
  for (const auto& it : diff.items) {
    if (it.feature_id == 104 && it.change == s100::AutoUpdateChangeKind::Deleted) {
      saw_deleted_geom = (it.geometry.kind == s100::GeometryKind::Point &&
                          std::abs(it.geometry.point.lon - 61.91) < 1e-6 &&
                          std::abs(it.geometry.point.lat - (-32.53)) < 1e-6 &&
                          has_sym(it.highlights.point_symbols, "CHRVDEL1"));
    }
    if (it.feature_id == 102 && it.change == s100::AutoUpdateChangeKind::Modified) {
      saw_mod_curve = (it.geometry_changed && !it.attributes_changed &&
                       has_sym(it.highlights.line_styles, "CHRVID02") &&
                       has_sym(it.highlights.line_styles, "CHRVDEL2"));
    }
    if (it.feature_id == 103 && it.change == s100::AutoUpdateChangeKind::Modified) {
      saw_mod_surface = (!it.geometry_changed && it.attributes_changed &&
                         has_sym(it.highlights.point_symbols, "CHRVID01") &&
                         has_sym(it.highlights.point_symbols, "CHRVDEL1") &&
                         has_sym(it.highlights.line_styles, "CHRVID02") &&
                         has_sym(it.highlights.line_styles, "CHRVDEL2"));
    }
  }
  CHECK(saw_deleted_geom, "Deleted feature retains geometry from base with CHRVDEL1");
  CHECK(saw_mod_curve, "Modified Curve reports geometry delta with CHRVID02+CHRVDEL2");
  CHECK(saw_mod_surface, "Modified Surface reports attribute delta with all 4 CHRV symbols");

  // 3. ManualUpdateStore: Add/Delete/Modify, CHCRID01/CHCRDEL1, archiving, additive pick, non-official removal, notes
  s100::ManualUpdateStore store;
  {
    s100::ManualUpdateRecord r1;
    r1.id = "MU-ADD-01";
    r1.action = s100::ManualUpdateAction::Add;
    r1.geometry_type = s100::UpdateGeometryKind::Point;
    r1.coordinates = {{61.910, -32.550}};
    r1.feature_code = "Wreck";
    r1.source = "NtM 2026-14/312";
    r1.entered_by = "2nd Officer";
    r1.entered_utc = "2026-03-20T08:30:00Z";
    r1.description = "New wreck reported";
    CHECK(has_sym(r1.highlights().point_symbols, "CHCRID01"), "Manual Add -> CHCRID01");
    store.add_update(r1);

    s100::ManualUpdateRecord r2;
    r2.id = "MU-DEL-02";
    r2.action = s100::ManualUpdateAction::Delete;
    r2.geometry_type = s100::UpdateGeometryKind::Point;
    r2.coordinates = {{61.920, -32.550}};
    r2.feature_code = "BuoyLateral";
    r2.target_feature_id = "101";
    r2.source = "NtM 2026-14/313";
    r2.entered_by = "Master";
    r2.entered_utc = "2026-03-20T08:35:00Z";
    CHECK(has_sym(r2.highlights().point_symbols, "CHCRDEL1"), "Manual Delete -> CHCRDEL1");
    store.add_update(r2);

    s100::ManualUpdateRecord r3;
    r3.id = "MU-MOD-03";
    r3.action = s100::ManualUpdateAction::Modify;
    r3.geometry_type = s100::UpdateGeometryKind::Curve;
    r3.coordinates = {{61.900, -32.560}, {61.930, -32.560}};
    r3.feature_code = "Fairway";
    r3.source = "NtM 2026-14/314";
    r3.entered_by = "Chief Mate";
    r3.entered_utc = "2026-03-20T08:40:00Z";
    CHECK(has_sym(r3.highlights().point_symbols, "CHCRID01") &&
              has_sym(r3.highlights().point_symbols, "CHCRDEL1"),
          "Manual Modify -> CHCRID01 + CHCRDEL1");
    store.add_update(r3);

    s100::ManualUpdateRecord r4;
    r4.id = "NO-04";
    r4.action = s100::ManualUpdateAction::Delete;
    r4.geometry_type = s100::UpdateGeometryKind::Point;
    r4.coordinates = {{61.912, -32.551}};
    r4.feature_code = "FishingZone";
    r4.source = "Port Circular";
    r4.entered_by = "2nd Officer";
    r4.entered_utc = "2026-03-20T09:00:00Z";
    r4.is_non_official = true;
    CHECK(r4.highlights().point_symbols == std::vector<std::string>{"CHCRID01"},
          "Non-official info -> CHCRID01");
    store.add_update(r4);
  }

  // Archive MU-DEL-02: hidden from active & default pick, retained in archive & include_archived pick
  CHECK(store.archive_update("MU-DEL-02", true), "archive MU-DEL-02");
  CHECK(store.active_updates().size() == 3, "3 active updates after archiving 1");
  CHECK(store.archived_updates().size() == 1, "1 archived update retained");

  const auto pick_default = s100::pick_manual_updates(store, 61.920, -32.550, 0.005, false);
  CHECK(pick_default.empty(), "archived update excluded from default cursor pick");

  const auto pick_arch = s100::pick_manual_updates(store, 61.920, -32.550, 0.005, true);
  CHECK(pick_arch.size() == 1 && pick_arch[0].id == "MU-DEL-02" && pick_arch[0].archived,
        "archived update returned when include_archived=true");

  const auto pick_near = s100::pick_manual_updates(store, 61.910, -32.550, 0.005, false);
  CHECK(pick_near.size() == 2 && pick_near[0].id == "MU-ADD-01" && !pick_near[0].is_non_official &&
            pick_near[0].source == "NtM 2026-14/312" && pick_near[0].entered_by == "2nd Officer" &&
            pick_near[0].entered_utc == "2026-03-20T08:30:00Z" &&
            pick_near[1].id == "NO-04" && pick_near[1].is_non_official,
        "pick_manual_updates returns distance-sorted provenance & manual vs non-official distinction");

  // Bulk non-official removal (§12.12.4)
  CHECK(store.remove_all_non_official() == 1, "remove_all_non_official removes 1 non-official entry");
  CHECK(store.active_updates().size() == 2, "2 active official manual updates remain");

  // §12.12.2 Mariner (orange) vs Manufacturer (yellow) notes colour rule across Day/Dusk/Night
  {
    const auto m_day = s100::mariner_note_colour(s100::MarinerNoteOrigin::Mariner, "Day");
    const auto mf_day = s100::mariner_note_colour(s100::MarinerNoteOrigin::Manufacturer, "Day");
    const auto m_night = s100::mariner_note_colour(s100::MarinerNoteOrigin::Mariner, "Night");
    CHECK(m_day.r > m_day.g && m_day.g > m_day.b, "Mariner Day note is orange (R > G > B)");
    CHECK(mf_day.r > 200 && mf_day.g > 180 && mf_day.b < 40, "Manufacturer Day note is yellow");
    CHECK(m_night.r < m_day.r, "Night note colour is dimmed vs Day");
  }

  // 4. Zero-dependency file loader & deterministic formatter
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const fs::path tmp = fs::temp_directory_path() / ("s100_ur_core_" + std::to_string(stamp));
  fs::create_directories(tmp);
  const fs::path valid_file = tmp / "manual.txt";
  {
    std::ofstream out(valid_file);
    out << "# Sample manual updates\n"
        << "[MANUAL_UPDATE]\n"
        << "id=MU-1\n"
        << "action=Add\n"
        << "geometry=Point\n"
        << "coords=61.91,-32.55\n"
        << "feature_code=Wreck\n"
        << "source=NtM 14/2026\n"
        << "entered_by=2O\n"
        << "entered_utc=2026-03-20T08:00:00Z\n"
        << "description=Reported wreck\n"
        << "archived=false\n"
        << "is_non_official=false\n\n"
        << "[MANUAL_UPDATE]\n"
        << "id=MU-ARCH\n"
        << "action=Delete\n"
        << "geometry=Point\n"
        << "coords=61.92,-32.56\n"
        << "feature_code=Buoy\n"
        << "archived=true\n\n"
        << "[MARINER_NOTE]\n"
        << "id=MN-1\n"
        << "kind=CautionNote\n"
        << "origin=Mariner\n"
        << "lon=61.90\n"
        << "lat=-32.54\n"
        << "text=Heavy fishing\n"
        << "entered_utc=2026-03-20T09:00:00Z\n\n"
        << "[MARINER_NOTE]\n"
        << "id=MF-1\n"
        << "kind=InformationNote\n"
        << "origin=Manufacturer\n"
        << "lon=61.93\n"
        << "lat=-32.57\n"
        << "text=Chart datum note\n";
  }
  s100::ManualUpdateStore loaded;
  std::string lerr;
  CHECK(s100::load_manual_updates_file(valid_file, loaded, &lerr), "load valid manual updates file");
  CHECK(loaded.updates.size() == 2 && loaded.notes.size() == 2, "loaded 2 updates and 2 notes");

  const std::string txt_no_arch = s100::format_update_review_text(&diff, &loaded, false);
  const std::string txt_arch = s100::format_update_review_text(&diff, &loaded, true);
  CHECK(txt_no_arch.find("Added=2 Deleted=1 Modified=2") != std::string::npos,
        "format text includes auto diff summary");
  CHECK(txt_no_arch.find("MU-1") != std::string::npos &&
            txt_no_arch.find("MU-ARCH") == std::string::npos,
        "archived item hidden when show_archived=false");
  CHECK(txt_arch.find("[Archived]") != std::string::npos &&
            txt_arch.find("MU-ARCH") != std::string::npos,
        "archived item shown when show_archived=true");
  CHECK(txt_no_arch.find("Mariner [Orange]") != std::string::npos &&
            txt_no_arch.find("Manufacturer [Yellow]") != std::string::npos,
        "notes formatted with Orange/Yellow origin labels");

  // Negative file loader tests
  s100::ManualUpdateStore bad_store;
  CHECK(!s100::load_manual_updates_file(tmp / "missing.txt", bad_store, &lerr),
        "missing file rejected");
  const fs::path bad_file = tmp / "bad.txt";
  {
    std::ofstream out(bad_file);
    out << "[MANUAL_UPDATE]\nid=X\naction=Explode\ncoords=61.9,-32.5\n";
  }
  CHECK(!s100::load_manual_updates_file(bad_file, bad_store, &lerr),
        "invalid action rejected");

  std::error_code ec;
  fs::remove_all(tmp, ec);

  if (g_failures > 0) {
    std::fprintf(stderr, "s100_update_review: %d failure(s)\n", g_failures);
    return 1;
  }
  std::fprintf(stdout, "s100_update_review: ALL CHECKS PASSED\n");
  return 0;
}
