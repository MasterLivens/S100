#include "s100/feature_info_pick.hpp"

#include <cstdio>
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

bool has_issue(const s100::FeatureInfoPickReport& r,
               s100::FipIssueSeverity sev,
               const std::string& code) {
  for (const auto& iss : r.issues) {
    if (iss.severity == sev && iss.code == code) return true;
  }
  return false;
}

}  // namespace

int main() {
  // 1. Builtin reference suite: 0 invalid, 2 warnings (MetaFeatureWithoutVisualSymbol + EqualPriorityGeometricTieBreak)
  {
    const auto sc = s100::builtin_s164_feature_info_pick_scenario();
    const auto rep = s100::evaluate_feature_info_pick(sc);
    check(rep.verdict == s100::FipVerdict::Warning, "builtin verdict Warning");
    check(rep.invalid_count == 0, "builtin invalid_count == 0");
    check(rep.warning_count == 2, "builtin warning_count == 2");
    check(rep.item_count == 5, "builtin item_count == 5");
    check(rep.hover_check_count == 2, "builtin hover_check_count == 2");
    check(rep.meta_nonvisual_count == 1, "builtin meta_nonvisual_count == 1");
    check(rep.tie_break_pair_count == 1, "builtin tie_break_pair_count == 1");
    check(rep.expected_sorted_item_ids.size() == 5, "expected_sorted_item_ids size == 5");
    check(rep.expected_sorted_item_ids[0] == "PICK_BUOY_1", "order[0] PICK_BUOY_1");
    check(rep.expected_sorted_item_ids[1] == "PICK_LIGHT_1", "order[1] PICK_LIGHT_1");
    check(rep.expected_sorted_item_ids[2] == "PICK_FAIRWAY_1", "order[2] PICK_FAIRWAY_1");
    check(rep.expected_sorted_item_ids[3] == "PICK_DEPTH_1", "order[3] PICK_DEPTH_1");
    check(rep.expected_sorted_item_ids[4] == "PICK_MSREL_1", "order[4] PICK_MSREL_1");
    check(has_issue(rep, s100::FipIssueSeverity::Warning, "MetaFeatureWithoutVisualSymbol"),
          "builtin MetaFeatureWithoutVisualSymbol");
    check(has_issue(rep, s100::FipIssueSeverity::Warning, "EqualPriorityGeometricTieBreak"),
          "builtin EqualPriorityGeometricTieBreak");
    const std::string txt = s100::format_feature_info_pick_summary(rep);
    check(txt.find("Verdict: Warning") != std::string::npos, "summary has Verdict: Warning");
    check(txt.find("ExpectedOrder:") != std::string::npos, "summary has ExpectedOrder");
  }

  // 2. Pure Valid scenario & HoverOverDisabled warning
  {
    s100::FipScenario sc;
    sc.scenario_name = "Pure Valid";
    s100::FipPickItem it;
    it.item_id = "I1";
    it.feature_name = "Beacon Lateral";
    it.geometry = s100::FipGeometryKind::Point;
    it.drawing_priority = 7;
    it.plain_language_explanation = "Starboard hand lateral beacon";
    it.attributes.push_back({"Colour", "Green", true, false, false, false, false, "", "NavAid"});
    sc.reported_items.push_back(it);
    const auto rep = s100::evaluate_feature_info_pick(sc);
    check(rep.verdict == s100::FipVerdict::Valid, "pure valid verdict");
    check(rep.invalid_count == 0 && rep.warning_count == 0, "pure valid zero issues");

    sc.hover_over_enabled = false;
    const auto rep_h = s100::evaluate_feature_info_pick(sc);
    check(rep_h.verdict == s100::FipVerdict::Warning, "hover disabled verdict Warning");
    check(has_issue(rep_h, s100::FipIssueSeverity::Warning, "HoverOverDisabled"),
          "HoverOverDisabled warning");
  }

  // 3. All 12 Invalid rules covered
  {
    // Empty scenario -> InvalidScenarioConfig
    s100::FipScenario empty_sc;
    const auto rep_e = s100::evaluate_feature_info_pick(empty_sc);
    check(rep_e.verdict == s100::FipVerdict::Invalid, "empty scenario Invalid");
    check(has_issue(rep_e, s100::FipIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty InvalidScenarioConfig");

    // Combined negative scenario triggering all other 11 Invalid codes
    s100::FipScenario sc;
    sc.scenario_name = "All Negatives";
    sc.dismiss_clears_text = false;  // PickTextNotClearedOnDismiss
    sc.hover_over_enabled = true;
    sc.excluded_param_groups = {"HiddenGroup"};

    s100::FipPickItem it1;
    it1.item_id = "LOW_SURF";
    it1.feature_name = "Depth Area";
    it1.geometry = s100::FipGeometryKind::Surface;
    it1.drawing_priority = 4;
    it1.layer_enabled = false;               // DisabledLayerFeatureReturned
    it1.spatial_accuracy_applicable = true;
    it1.has_spatial_accuracy = false;        // MissingSpatialAccuracy
    it1.feature_association_expected = true;
    it1.has_feature_association = false;     // MissingFeatureAssociation
    it1.plain_language_explanation = "";     // MissingPlainLanguageExplanation
    it1.attributes.push_back({"Category", "4", true, true, false, false, false, "", ""});  // RawEnumNumberDisplayed
    it1.attributes.push_back({"Depth", "10.000000", false, false, true, true, true, "", "HiddenGroup"}); // NumericValueZeroPadded + MissingUnitOfMeasure + ExcludedParamGroupDisplayed
    sc.reported_items.push_back(it1);

    // Higher priority item placed AFTER lower priority -> PickSortOrderViolation
    s100::FipPickItem it2;
    it2.item_id = "HIGH_PT";
    it2.feature_name = "Light";
    it2.geometry = s100::FipGeometryKind::Point;
    it2.drawing_priority = 8;
    it2.plain_language_explanation = "Navigation light";
    sc.reported_items.push_back(it2);

    // Ineligible feature showing hover -> HoverOverRuleViolation
    sc.hover_checks.push_back({"H_BAD", "Land Area", false, true});

    const auto rep = s100::evaluate_feature_info_pick(sc);
    check(rep.verdict == s100::FipVerdict::Invalid, "all negatives verdict Invalid");
    check(has_issue(rep, s100::FipIssueSeverity::Invalid, "RawEnumNumberDisplayed"),
          "RawEnumNumberDisplayed");
    check(has_issue(rep, s100::FipIssueSeverity::Invalid, "NumericValueZeroPadded"),
          "NumericValueZeroPadded");
    check(has_issue(rep, s100::FipIssueSeverity::Invalid, "MissingUnitOfMeasure"),
          "MissingUnitOfMeasure");
    check(has_issue(rep, s100::FipIssueSeverity::Invalid, "DisabledLayerFeatureReturned"),
          "DisabledLayerFeatureReturned");
    check(has_issue(rep, s100::FipIssueSeverity::Invalid, "MissingSpatialAccuracy"),
          "MissingSpatialAccuracy");
    check(has_issue(rep, s100::FipIssueSeverity::Invalid, "MissingFeatureAssociation"),
          "MissingFeatureAssociation");
    check(has_issue(rep, s100::FipIssueSeverity::Invalid, "PickTextNotClearedOnDismiss"),
          "PickTextNotClearedOnDismiss");
    check(has_issue(rep, s100::FipIssueSeverity::Invalid, "MissingPlainLanguageExplanation"),
          "MissingPlainLanguageExplanation");
    check(has_issue(rep, s100::FipIssueSeverity::Invalid, "PickSortOrderViolation"),
          "PickSortOrderViolation");
    check(has_issue(rep, s100::FipIssueSeverity::Invalid, "ExcludedParamGroupDisplayed"),
          "ExcludedParamGroupDisplayed");
    check(has_issue(rep, s100::FipIssueSeverity::Invalid, "HoverOverRuleViolation"),
          "HoverOverRuleViolation");
    check(rep.expected_sorted_item_ids.size() == 2 &&
              rep.expected_sorted_item_ids[0] == "HIGH_PT" &&
              rep.expected_sorted_item_ids[1] == "LOW_SURF",
          "expected_sorted_item_ids corrects order");
  }

  // 4. UTF-8 BOM INI roundtrip via std::filesystem::temp_directory_path() + error handling
  {
    const auto tmp_dir = std::filesystem::temp_directory_path();
    const auto ini_path = tmp_dir / "s164_fip_unit_test.ini";
    {
      std::ofstream out(ini_path, std::ios::binary);
      out << "\xEF\xBB\xBF"
          << "# S-164 §4.4 INI test\n"
          << "[scenario]\n"
          << "scenario_name = INI FIP Suite\n"
          << "dismiss_clears_text = true\n"
          << "hover_over_enabled = false\n"
          << "excluded_param_groups = InternalDebug\n\n"
          << "[item]\n"
          << "item_id = PT1\n"
          << "feature_name = Lateral Buoy\n"
          << "geometry = Point\n"
          << "drawing_priority = 6\n"
          << "layer_enabled = true\n"
          << "plain_language_explanation = Lateral buoy mark\n\n"
          << "[attribute]\n"
          << "attr_name = Height\n"
          << "displayed_value = 4 m\n"
          << "is_numeric = true\n"
          << "requires_unit = true\n"
          << "unit_of_measure = m\n\n"
          << "[item]\n"
          << "item_id = CV1\n"
          << "feature_name = Recommended Track\n"
          << "geometry = Curve\n"
          << "drawing_priority = 6\n"
          << "layer_enabled = true\n"
          << "plain_language_explanation = Track line\n\n"
          << "[item]\n"
          << "item_id = META1\n"
          << "feature_name = Quality of Bathymetric Data\n"
          << "geometry = Surface\n"
          << "drawing_priority = 2\n"
          << "layer_enabled = true\n"
          << "is_meta_feature = true\n"
          << "has_visual_symbol = false\n"
          << "spatial_accuracy_applicable = false\n"
          << "plain_language_explanation = Survey reliability\n\n"
          << "[hover]\n"
          << "check_id = H1\n"
          << "feature_name = Lateral Buoy\n"
          << "feature_eligible = true\n"
          << "hover_displayed = false\n";
    }
    s100::FipScenario parsed;
    std::string err;
    const bool loaded = s100::load_feature_info_pick_file(ini_path.string(), parsed, err);
    check(loaded, "load_feature_info_pick_file succeeded");
    check(err.empty(), "load error empty");
    const auto rep = s100::evaluate_feature_info_pick(parsed);
    check(rep.verdict == s100::FipVerdict::Warning, "INI roundtrip verdict Warning");
    check(rep.warning_count == 3, "INI roundtrip all 3 frozen warnings present");
    std::error_code ec;
    std::filesystem::remove(ini_path, ec);

    // Orphan [attribute], unknown section, invalid geometry
    s100::FipScenario bad;
    const bool ok_orphan = s100::parse_feature_info_pick_ini("[attribute]\nattr_name=A\n", bad, err);
    check(!ok_orphan && !err.empty(), "orphan [attribute] rejected");
    const bool ok_sec = s100::parse_feature_info_pick_ini("[bogus]\nk=v\n", bad, err);
    check(!ok_sec && !err.empty(), "unknown section rejected");
    const bool ok_geom = s100::parse_feature_info_pick_ini("[item]\ngeometry=Triangle\n", bad, err);
    check(!ok_geom && !err.empty(), "invalid geometry rejected");
  }

  if (g_failures != 0) {
    std::cerr << "s164_feature_info_pick: " << g_failures << " CHECK(S) FAILED\n";
    return 1;
  }
  std::printf("s164_feature_info_pick: ALL CHECKS PASSED\n");
  return 0;
}
