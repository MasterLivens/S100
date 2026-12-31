#include "s100/display_priorities.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {

int g_failures = 0;

void check(bool cond, const char* msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << "\n";
    ++g_failures;
  }
}

bool has_issue(const s100::DisplayPrioritiesReport& r,
               s100::DprIssueSeverity sev,
               const std::string& code) {
  return std::any_of(r.issues.begin(), r.issues.end(), [&](const s100::DprValidationIssue& it) {
    return it.severity == sev && it.code == code;
  });
}

void test_builtin_suite() {
  const auto s = s100::builtin_s164_display_priorities_scenario();
  const auto r = s100::evaluate_display_priorities(s);

  check(r.verdict == s100::DprVerdict::Warning, "builtin verdict should be Warning");
  check(r.invalid_count == 0, "builtin invalid_count == 0");
  check(r.warning_count == 5, "builtin warning_count == 5 (2 ties + 1 unknown + 2 alt2)");
  check(r.draw_item_count == 5, "builtin draw_item_count == 5");
  check(r.line_check_count == 1, "builtin line_check_count == 1");
  check(r.text_check_count == 2, "builtin text_check_count == 2");
  check(r.boundary_check_count == 3, "builtin boundary_check_count == 3");
  check(r.same_priority_tie_count == 2, "builtin same_priority_tie_count == 2");
  check(r.unknown_fallback_count == 1, "builtin unknown_fallback_count == 1");
  check(r.alt2_active_count == 2, "builtin alt2_active_count == 2");
  check(r.expected_draw_order_ids.size() == 5, "expected_draw_order_ids has 5 items");
  check(r.expected_draw_order_ids[0] == "DRW_DEPTH_P3" &&
            r.expected_draw_order_ids[4] == "DRW_UNK_P8_P",
        "expected_draw_order_ids sorted bottom -> top");

  check(has_issue(r, s100::DprIssueSeverity::Warning, "SamePriorityGeometryTieBreak"),
        "builtin has SamePriorityGeometryTieBreak");
  check(has_issue(r, s100::DprIssueSeverity::Warning, "UnknownSymbolFallbackDisplayed"),
        "builtin has UnknownSymbolFallbackDisplayed");
  check(has_issue(r, s100::DprIssueSeverity::Warning, "Alternative2OptimizationActive"),
        "builtin has Alternative2OptimizationActive");

  const std::string summary = s100::format_display_priorities_summary(r);
  check(summary.find("Verdict: Warning") != std::string::npos, "summary includes Verdict: Warning");
  check(summary.find("SamePriorityGeometryTieBreak") != std::string::npos,
        "summary includes SamePriorityGeometryTieBreak");
}

void test_clean_valid_scenario() {
  s100::DprScenario s;
  s.scenario_name = "Clean Distinct Priority";
  s100::DprDrawItem a;
  a.item_id = "D1";
  a.feature_name = "DepthArea";
  a.drawing_priority = 2;
  a.geometry = s100::DprGeometryKind::Surface;
  s.draw_sequence.push_back(a);

  s100::DprDrawItem b;
  b.item_id = "D2";
  b.feature_name = "BuoyLateral";
  b.drawing_priority = 6;
  b.geometry = s100::DprGeometryKind::Point;
  s.draw_sequence.push_back(b);

  const auto r = s100::evaluate_display_priorities(s);
  check(r.verdict == s100::DprVerdict::Valid, "clean scenario verdict is Valid");
  check(r.invalid_count == 0 && r.warning_count == 0, "clean scenario has 0 invalid, 0 warning");
}

void test_all_seven_invalid_rules() {
  // 1. InvalidScenarioConfig: empty, duplicate ID, empty name, priority out of range, unknown boundary_kind
  {
    s100::DprScenario empty_s;
    const auto r0 = s100::evaluate_display_priorities(empty_s);
    check(r0.verdict == s100::DprVerdict::Invalid, "empty scenario is Invalid");
    check(has_issue(r0, s100::DprIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty scenario emits InvalidScenarioConfig");

    s100::DprScenario bad;
    s100::DprDrawItem d;
    d.item_id = "DUP";
    d.feature_name = "";
    d.drawing_priority = 11;
    bad.draw_sequence.push_back(d);
    s100::DprBoundaryCheck b;
    b.check_id = "DUP";
    b.boundary_kind = "BogusBoundary";
    bad.boundary_checks.push_back(b);
    const auto r1 = s100::evaluate_display_priorities(bad);
    check(r1.verdict == s100::DprVerdict::Invalid, "bad config is Invalid");
    check(r1.invalid_count >= 4, "multiple InvalidScenarioConfig issues emitted");
  }

  // 2. DisplayPriorityOrderViolation (§3.6.1 / §3.8.1): priority reversed AND same-priority geometry reversed
  {
    auto s = s100::builtin_s164_display_priorities_scenario();
    std::swap(s.draw_sequence[1], s.draw_sequence[3]); // Point before Surface at P5
    const auto r = s100::evaluate_display_priorities(s);
    check(r.verdict == s100::DprVerdict::Invalid, "geometry order violation -> Invalid");
    check(has_issue(r, s100::DprIssueSeverity::Invalid, "DisplayPriorityOrderViolation"),
          "emits DisplayPriorityOrderViolation");
    check(r.expected_draw_order_ids[1] == "DRW_RESTR_P5_S" &&
              r.expected_draw_order_ids[3] == "DRW_BUOY_P5_P",
          "expected_draw_order_ids still reports canonical Surface -> Curve -> Point order");
  }

  // 3. LineSuppressionMismatch (§3.8.3)
  {
    auto s = s100::builtin_s164_display_priorities_scenario();
    s.line_checks[0].observed_suppressed = false;
    const auto r = s100::evaluate_display_priorities(s);
    check(r.verdict == s100::DprVerdict::Invalid, "line suppression mismatch -> Invalid");
    check(has_issue(r, s100::DprIssueSeverity::Invalid, "LineSuppressionMismatch"),
          "emits LineSuppressionMismatch");
  }

  // 4. TextCategoryVisibilityViolation (§3.8.5): wrong category visibility OR drawn on masked region
  {
    auto s = s100::builtin_s164_display_priorities_scenario();
    s.text_checks[0].observed_visible = true; // Standard text visible in BaseDisplay
    const auto r = s100::evaluate_display_priorities(s);
    check(r.verdict == s100::DprVerdict::Invalid, "text category violation -> Invalid");
    check(has_issue(r, s100::DprIssueSeverity::Invalid, "TextCategoryVisibilityViolation"),
          "emits TextCategoryVisibilityViolation");

    auto s2 = s100::builtin_s164_display_priorities_scenario();
    s2.text_checks[1].drawn_on_masked_region = true;
    const auto r2 = s100::evaluate_display_priorities(s2);
    check(has_issue(r2, s100::DprIssueSeverity::Invalid, "TextCategoryVisibilityViolation"),
          "drawn on masked region emits TextCategoryVisibilityViolation");
  }

  // 5. AreaBorderStyleViolation (§3.8.6)
  {
    auto s = s100::builtin_s164_display_priorities_scenario();
    s.draw_sequence[1].symbolized_border_drawn = false;
    const auto r = s100::evaluate_display_priorities(s);
    check(r.verdict == s100::DprVerdict::Invalid, "area border violation -> Invalid");
    check(has_issue(r, s100::DprIssueSeverity::Invalid, "AreaBorderStyleViolation"),
          "emits AreaBorderStyleViolation");
  }

  // 6. MissingUnknownSymbolFallback (§3.8.7)
  {
    auto s = s100::builtin_s164_display_priorities_scenario();
    s.draw_sequence[4].unknown_symbol_shown = false;
    const auto r = s100::evaluate_display_priorities(s);
    check(r.verdict == s100::DprVerdict::Invalid, "missing unknown symbol fallback -> Invalid");
    check(has_issue(r, s100::DprIssueSeverity::Invalid, "MissingUnknownSymbolFallback"),
          "emits MissingUnknownSymbolFallback");
  }

  // 7. BoundaryDisplayViolation (§3.8.8)
  {
    auto s = s100::builtin_s164_display_priorities_scenario();
    s.boundary_checks[0].observed_displayed = false;
    const auto r = s100::evaluate_display_priorities(s);
    check(r.verdict == s100::DprVerdict::Invalid, "boundary display violation -> Invalid");
    check(has_issue(r, s100::DprIssueSeverity::Invalid, "BoundaryDisplayViolation"),
          "emits BoundaryDisplayViolation");
  }
}

void test_utf8_ini_roundtrip_and_errors() {
  const std::string ini =
      "\xEF\xBB\xBF"
      "# S-164 §3.6 & §3.8 Display Priorities INI\n"
      "[scenario]\n"
      "name = INI Display Priorities Test\n"
      "dataset_id = 101AA002J5X0001.000\n\n"
      "[draw]\n"
      "item_id = D_SURF\n"
      "feature_name = RestrictedArea\n"
      "drawing_priority = 5\n"
      "geometry = Surface\n"
      "is_area_border = true\n"
      "symbolized_boundaries_on = true\n"
      "symbolized_border_drawn = true\n\n"
      "[draw]\n"
      "item_id = D_PT\n"
      "feature_name = UnknownObj\n"
      "drawing_priority = 5\n"
      "geometry = Point\n"
      "is_unknown_symbol = true\n"
      "unknown_symbol_shown = true\n\n"
      "[line]\n"
      "check_id = L1\n"
      "edge_id = E1\n"
      "expected_suppressed = true\n"
      "observed_suppressed = true\n\n"
      "[text]\n"
      "check_id = T1\n"
      "label = MaskedLabel\n"
      "active_category = Standard\n"
      "item_min_category = BaseDisplay\n"
      "text_display_on = true\n"
      "observed_visible = true\n"
      "is_masked_feature = true\n"
      "masked_text_alt = Alternative2\n"
      "drawn_on_masked_region = false\n\n"
      "[boundary]\n"
      "check_id = B1\n"
      "boundary_kind = UnofficialData\n"
      "presentation_alt = Alternative2\n"
      "observed_displayed = true\n";

  const auto tmp_path =
      std::filesystem::temp_directory_path() / "s100_test_display_priorities.ini";
  {
    std::ofstream ofs(tmp_path, std::ios::binary);
    ofs << ini;
  }

  s100::DprScenario loaded;
  std::string err;
  const bool ok = s100::load_display_priorities_file(tmp_path.string(), loaded, err);
  std::filesystem::remove(tmp_path);

  check(ok && err.empty(), "UTF-8 BOM INI load succeeds");
  const auto r = s100::evaluate_display_priorities(loaded);
  check(r.verdict == s100::DprVerdict::Warning, "loaded INI verdict is Warning");
  check(r.invalid_count == 0 && r.warning_count == 4, "loaded INI has 0 invalid, 4 warnings");

  s100::DprScenario bad_out;
  check(!s100::parse_display_priorities_ini("[badsec]\na=b\n", bad_out, err) && !err.empty(),
        "unknown section fails with error");
  check(!s100::parse_display_priorities_ini("[draw]\ngeometry=Polygon\n", bad_out, err) && !err.empty(),
        "invalid geometry enum fails with error");
  check(!s100::parse_display_priorities_ini("[text]\nactive_category=Ultra\n", bad_out, err) && !err.empty(),
        "invalid category enum fails with error");
  check(!s100::parse_display_priorities_ini("[boundary]\npresentation_alt=Alt9\n", bad_out, err) && !err.empty(),
        "invalid alternative enum fails with error");
  check(!s100::load_display_priorities_file(
            (std::filesystem::temp_directory_path() / "s100_nonexistent_dpr_99999.ini").string(),
            bad_out, err),
        "missing file fails cleanly");
}

} // namespace

int main() {
  test_builtin_suite();
  test_clean_valid_scenario();
  test_all_seven_invalid_rules();
  test_utf8_ini_roundtrip_and_errors();

  if (g_failures > 0) {
    std::cerr << "s164_display_priorities FAILED (" << g_failures << " checks)\n";
    return 1;
  }
  std::cout << "s164_display_priorities PASSED\n";
  return 0;
}
