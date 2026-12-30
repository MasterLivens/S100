#include "s100/invalid_features.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>

#define CHECK(cond)                                                              \
  do {                                                                           \
    if (!(cond)) {                                                               \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__,    \
                   #cond);                                                       \
      std::exit(1);                                                              \
    }                                                                            \
  } while (0)

namespace {

const s100::IfFeatureEvaluation* find_eval(const s100::InvalidFeaturesReport& r,
                                           const std::string& id) {
  for (const auto& ev : r.evaluations) {
    if (ev.feature_id == id) return &ev;
  }
  return nullptr;
}

bool has_issue(const s100::InvalidFeaturesReport& r, s100::IfIssueSeverity sev,
               const std::string& code) {
  for (const auto& iss : r.issues) {
    if (iss.severity == sev && iss.code == code) return true;
  }
  return false;
}

bool contains_substr(const std::vector<std::string>& lines, const std::string& sub) {
  for (const auto& l : lines) {
    if (l.find(sub) != std::string::npos) return true;
  }
  return false;
}

void test_builtin_s164_suite() {
  const auto ds = s100::builtin_s164_invalid_features_dataset();
  const auto r = s100::evaluate_invalid_features(ds);

  CHECK(r.verdict == s100::IfVerdict::Warning);
  CHECK(r.invalid_count == 0);
  CHECK(r.warning_count > 0);
  CHECK(r.total_features == 9);
  CHECK(r.unrecognised_count == 5);
  CHECK(r.quesmrk1_fallback_count == 6);
  CHECK(r.selected_pick_count == 6);

  CHECK(has_issue(r, s100::IfIssueSeverity::Warning, "UnrecognisedFeatureFallback"));
  CHECK(has_issue(r, s100::IfIssueSeverity::Warning, "UnknownAttributePreserved"));
  CHECK(has_issue(r, s100::IfIssueSeverity::Warning, "MissingMandatoryAttributeQuesmrk1"));

  // InvalidFeaturesA: Point, Line, Area unrecognised -> Quesmrk1Only, unselected
  for (const char* id : {"InvalidFeaturesA_Pt", "InvalidFeaturesA_Ln", "InvalidFeaturesA_Ar"}) {
    const auto* ev = find_eval(r, id);
    CHECK(ev != nullptr);
    CHECK(!ev->recognised);
    CHECK(ev->fallback_mode == s100::IfFallbackMode::Quesmrk1Only);
    CHECK(ev->fallback_symbol == s100::kQuesmrk1Symbol);
    CHECK(!ev->pick_report.visible);
    CHECK(ev->pick_report.unknown_attribute_lines.empty());
  }

  // InvalidFeaturesPickA: unrecognised feature carrying Orientation & Information
  {
    const auto* ev = find_eval(r, "InvalidFeaturesPickA");
    CHECK(ev != nullptr);
    CHECK(!ev->recognised);
    CHECK(ev->fallback_mode == s100::IfFallbackMode::Quesmrk1Only);
    CHECK(ev->pick_report.visible);
    CHECK(ev->unknown_attr_count == 2);
    CHECK(contains_substr(ev->pick_report.unknown_attribute_lines, "Orientation=125.0"));
    CHECK(contains_substr(ev->pick_report.unknown_attribute_lines, "Information=S-164"));
  }

  // InvalidFeaturesPickB: unrecognised feature with 0 attributes -> "unknown feature"
  {
    const auto* ev = find_eval(r, "InvalidFeaturesPickB");
    CHECK(ev != nullptr);
    CHECK(!ev->recognised);
    CHECK(ev->pick_report.visible);
    CHECK(ev->pick_report.display_class == "unknown feature");
    CHECK(ev->pick_report.unknown_attribute_lines.empty());
  }

  // InvalidFeaturesPickC: Wreck / Obstruction / RestrictedArea with unknown attrs
  for (const char* id :
       {"InvalidFeaturesPickC_Wreck", "InvalidFeaturesPickC_Obs", "InvalidFeaturesPickC_Area"}) {
    const auto* ev = find_eval(r, id);
    CHECK(ev != nullptr);
    CHECK(ev->recognised);
    CHECK(ev->fallback_mode == s100::IfFallbackMode::Normal);
    CHECK(ev->fallback_symbol.empty());
    CHECK(ev->unknown_attr_count == 1);
    CHECK(ev->pick_report.visible);
    CHECK(ev->pick_report.unknown_attribute_lines.size() == 1);
    CHECK(!ev->pick_report.known_attribute_lines.empty());
  }

  // InvalidFeaturesPickD: Beacon missing mandatory beaconShape -> BasePlusQuesmrk1 + "has no value"
  {
    const auto* ev = find_eval(r, "InvalidFeaturesPickD");
    CHECK(ev != nullptr);
    CHECK(ev->recognised);
    CHECK(ev->fallback_mode == s100::IfFallbackMode::BasePlusQuesmrk1);
    CHECK(ev->fallback_symbol == s100::kQuesmrk1Symbol);
    CHECK(ev->missing_mandatory_count == 1);
    CHECK(ev->pick_report.visible);
    CHECK(contains_substr(ev->pick_report.missing_mandatory_lines, "beaconShape has no value"));
  }

  const std::string summary = s100::format_invalid_features_summary(r);
  CHECK(summary.find("verdict=Warning") != std::string::npos);
  CHECK(summary.find("InvalidFeaturesPickD") != std::string::npos);
  CHECK(summary.find("SY(QUESMRK1)") != std::string::npos);
}

void test_clean_valid_and_deselect_lifecycle() {
  s100::IfDataset ds;
  ds.dataset_name = "CleanValid";
  ds.schemas.push_back(s100::IfFeatureSchema{"Beacon", {"beaconShape", "colour"}, {"beaconShape"}});

  s100::IfDatasetFeature f;
  f.feature_id = "BCN-1";
  f.feature_code = "Beacon";
  f.geometry_type = s100::IfGeometryType::Point;
  f.lat_deg = 1.28;
  f.lon_deg = 103.85;
  f.selected = true;
  f.attributes.push_back({"beaconShape", true, "3"});
  f.attributes.push_back({"colour", true, "1"});
  ds.features.push_back(f);

  const auto r1 = s100::evaluate_invalid_features(ds);
  CHECK(r1.verdict == s100::IfVerdict::Valid);
  CHECK(r1.invalid_count == 0);
  CHECK(r1.warning_count == 0);
  CHECK(r1.selected_pick_count == 1);
  CHECK(r1.evaluations[0].fallback_mode == s100::IfFallbackMode::Normal);
  CHECK(r1.evaluations[0].pick_report.visible);

  // Deselect clears Pick Report
  ds.features[0].selected = false;
  const auto r2 = s100::evaluate_invalid_features(ds);
  CHECK(r2.verdict == s100::IfVerdict::Valid);
  CHECK(r2.selected_pick_count == 0);
  CHECK(!r2.evaluations[0].pick_report.visible);
  CHECK(r2.evaluations[0].pick_report.known_attribute_lines.empty());
}

void test_invalid_hard_rules() {
  // 1. Empty dataset
  {
    s100::IfDataset empty;
    const auto r = s100::evaluate_invalid_features(empty);
    CHECK(r.verdict == s100::IfVerdict::Invalid);
    CHECK(has_issue(r, s100::IfIssueSeverity::Invalid, "InvalidDataset"));
  }

  // 2. Duplicate ID, out-of-range coords, dropped, missing QUESMRK1, pick lifecycle violation
  {
    s100::IfDataset ds;
    ds.dataset_name = "FaultySuite";
    ds.schemas.push_back(s100::IfFeatureSchema{"Beacon", {"beaconShape"}, {"beaconShape"}});

    s100::IfDatasetFeature f1;
    f1.feature_id = "DUP-1";
    f1.feature_code = "UnknownThing";
    f1.lat_deg = 95.0; // invalid
    f1.lon_deg = 10.0;
    f1.dropped_by_renderer = true;
    f1.omits_quesmrk1_fallback = true;
    f1.selected = false;
    f1.pick_shown_while_unselected = true;
    ds.features.push_back(f1);

    s100::IfDatasetFeature f2;
    f2.feature_id = "DUP-1"; // duplicate
    f2.feature_code = "Beacon";
    f2.lat_deg = std::numeric_limits<double>::quiet_NaN();
    f2.lon_deg = 0.0;
    f2.selected = true;
    f2.pick_retained_after_deselect = true;
    ds.features.push_back(f2);

    const auto r = s100::evaluate_invalid_features(ds);
    CHECK(r.verdict == s100::IfVerdict::Invalid); // Invalid > Warning > Valid
    CHECK(r.warning_count > 0);
    CHECK(r.invalid_count >= 5);
    CHECK(has_issue(r, s100::IfIssueSeverity::Invalid, "InvalidDataset"));
    CHECK(has_issue(r, s100::IfIssueSeverity::Invalid, "InvalidCoordinates"));
    CHECK(has_issue(r, s100::IfIssueSeverity::Invalid, "DroppedInvalidFeature"));
    CHECK(has_issue(r, s100::IfIssueSeverity::Invalid, "MissingQuesmrk1Fallback"));
    CHECK(has_issue(r, s100::IfIssueSeverity::Invalid, "PickLifecycleViolation"));
  }
}

void test_ini_parse_and_errors() {
  const std::string ini =
      "\xEF\xBB\xBF"
      "# S-164 §3.2 INI test\n"
      "; comment line\n"
      "[dataset]\n"
      "name = Custom INI Suite\n"
      "[schema]\n"
      "feature_code = Beacon\n"
      "known_attributes = beaconShape, colour\n"
      "mandatory_attributes = beaconShape\n"
      "[feature]\n"
      "id = F1\n"
      "feature_code = Beacon\n"
      "geometry = Point\n"
      "lat = -32.5\n"
      "lon = 61.1\n"
      "selected = true\n"
      "attr = colour|3\n"
      "attr = beaconShape|<NO_VALUE>\n"
      "attr = customTag|retained\n"
      "[feature]\n"
      "id = F2\n"
      "feature_code = MysteryArea\n"
      "geometry = Area\n"
      "lat = -32.6\n"
      "lon = 61.2\n"
      "selected = false\n";

  s100::IfDataset ds;
  std::string err;
  CHECK(s100::parse_invalid_features_ini(ini, ds, err));
  CHECK(ds.dataset_name == "Custom INI Suite");
  CHECK(ds.schemas.size() == 1);
  CHECK(ds.features.size() == 2);
  CHECK(ds.features[0].attributes.size() == 3);
  CHECK(!ds.features[0].attributes[1].has_value);
  CHECK(ds.features[1].geometry_type == s100::IfGeometryType::Area);

  const auto r = s100::evaluate_invalid_features(ds);
  CHECK(r.verdict == s100::IfVerdict::Warning);
  CHECK(r.invalid_count == 0);
  CHECK(r.warning_count == 3);

  // Write to portable temp file and test load_invalid_features_file
  const auto tmp_file =
      std::filesystem::temp_directory_path() / "test_s164_invalid_features_unit.ini";
  const std::string tmp_path = tmp_file.string();
  {
    std::ofstream ofs(tmp_file, std::ios::binary | std::ios::trunc);
    CHECK(ofs.is_open());
    ofs << ini;
  }
  s100::IfDataset ds_file;
  CHECK(s100::load_invalid_features_file(tmp_path, ds_file, err));
  CHECK(ds_file.features.size() == 2);
  std::error_code rm_ec;
  std::filesystem::remove(tmp_file, rm_ec);

  // Error cases
  s100::IfDataset bad;
  CHECK(!s100::parse_invalid_features_ini("[bogus]\nk=v\n", bad, err));
  CHECK(!err.empty());
  CHECK(!s100::parse_invalid_features_ini("[feature]\ngeometry=Polygon\n", bad, err));
  CHECK(!s100::parse_invalid_features_ini("[feature]\nlat=not_a_num\n", bad, err));
  CHECK(!s100::parse_invalid_features_ini("[feature]\nselected=maybe\n", bad, err));
  CHECK(!s100::parse_invalid_features_ini("[feature]\nattr=no_pipe_here\n", bad, err));
  CHECK(!s100::load_invalid_features_file("/nonexistent/path/s164_if.ini", bad, err));
}

} // namespace

int main() {
  test_builtin_s164_suite();
  test_clean_valid_and_deselect_lifecycle();
  test_invalid_hard_rules();
  test_ini_parse_and_errors();
  std::printf("s164_invalid_features: ALL CHECKS PASSED\n");
  return 0;
}
