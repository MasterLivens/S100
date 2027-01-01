#include "s100/s124_gml_governance.hpp"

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

bool has_issue_code(const s100::S124GmlGovernanceReport& r,
                    s100::S2gIssueSeverity sev,
                    const std::string& code) {
  return std::any_of(r.issues.begin(), r.issues.end(), [&](const s100::S2gValidationIssue& iss) {
    return iss.severity == sev && iss.code == code;
  });
}

} // namespace

int main() {
  // 1. Builtin reference suite: zero Invalid, all 3 frozen Warnings present
  {
    const auto sc = s100::builtin_s124_gml_governance_scenario();
    const auto rep = s100::evaluate_s124_gml_governance(sc);
    check(rep.verdict == s100::S2gVerdict::Warning, "builtin verdict must be Warning");
    check(rep.invalid_count == 0, "builtin invalid_count == 0");
    check(rep.warning_count == 3, "builtin warning_count == 3");
    check(rep.preamble_check_count == 5, "builtin preamble_check_count == 5");
    check(rep.geometry_check_count == 5, "builtin geometry_check_count == 5");
    check(rep.multilingual_ref_check_count == 3, "builtin multilingual_ref_check_count == 3");
    check(rep.missing_english_navarea_count == 1, "builtin missing_english_navarea_count == 1");
    check(rep.dangling_reference_count == 1, "builtin dangling_reference_count == 1");
    check(rep.antimeridian_split_count == 1, "builtin antimeridian_split_count == 1");
    check(has_issue_code(rep, s100::S2gIssueSeverity::Warning, "NavareaMissingEnglishText"),
          "builtin emits NavareaMissingEnglishText");
    check(has_issue_code(rep, s100::S2gIssueSeverity::Warning, "DanglingReferenceTarget"),
          "builtin emits DanglingReferenceTarget");
    check(has_issue_code(rep, s100::S2gIssueSeverity::Warning, "AntimeridianGeometrySplitNotice"),
          "builtin emits AntimeridianGeometrySplitNotice");

    const std::string summary = s100::format_s124_gml_governance_summary(rep);
    check(summary.find("S-124 Ed.2 GML & Reference Governance") != std::string::npos, "summary header present");
    check(summary.find("Verdict: Warning") != std::string::npos, "summary verdict present");
    check(std::string(s100::s2g_verdict_name(s100::S2gVerdict::Valid)) == "Valid", "verdict Valid");
    check(std::string(s100::s2g_dataset_type_name(s100::S2gDatasetType::InForceBulletin)) == "InForceBulletin", "ds type");
    check(std::string(s100::s2g_warning_type_name(s100::S2gWarningType::Navarea)) == "Navarea", "warn type");
    check(std::string(s100::s2g_geometry_kind_name(s100::S2gGeometryKind::MultiSurface)) == "MultiSurface", "geom kind");
    check(std::string(s100::s2g_reference_category_name(s100::S2gReferenceCategory::Cancellation)) == "Cancellation", "ref cat");
  }

  // 2. Pure Valid scenario
  {
    s100::S2gScenario sc;
    sc.scenario_name = "Pure Valid S-124";
    s100::S2gDatasetPreambleCheck p;
    p.check_id = "P1";
    p.dataset_id = "124AA.gml";
    p.agency_responsible = "MPA";
    p.name_of_series = "SG";
    p.warning_identifier = "SG 01/27";
    p.warning_number = 1;
    p.year = 2027;
    p.navwarn_type_general = "MarineOperations";
    p.publication_time = "2027-01-01T00:00:00Z";
    sc.preamble_checks.push_back(p);

    s100::S2gGeometryCheck g;
    g.check_id = "G1";
    g.dataset_id = "124AA.gml";
    g.kind = s100::S2gGeometryKind::CompositeCurve;
    g.vertex_count = 4;
    sc.geometry_checks.push_back(g);

    s100::S2gMultilingualRefCheck m;
    m.check_id = "M1";
    m.dataset_id = "124AA.gml";
    m.source_warning_id = "SG 01/27";
    m.warning_type = s100::S2gWarningType::Coastal;
    m.language_codes = {"eng", "zho"};
    m.all_texts_non_empty = true;
    sc.multilingual_ref_checks.push_back(m);

    const auto rep = s100::evaluate_s124_gml_governance(sc);
    check(rep.verdict == s100::S2gVerdict::Valid, "pure valid must be Valid");
    check(rep.invalid_count == 0 && rep.warning_count == 0, "pure valid zero issues");
  }

  // 3. InvalidScenarioConfig
  {
    s100::S2gScenario empty_sc;
    const auto rep_empty = s100::evaluate_s124_gml_governance(empty_sc);
    check(rep_empty.verdict == s100::S2gVerdict::Invalid, "empty scenario Invalid");
    check(has_issue_code(rep_empty, s100::S2gIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty emits InvalidScenarioConfig");

    s100::S2gScenario dup_sc;
    s100::S2gGeometryCheck g1;
    g1.check_id = "DUP";
    g1.dataset_id = "";
    dup_sc.geometry_checks.push_back(g1);
    s100::S2gGeometryCheck g2;
    g2.check_id = "DUP";
    g2.dataset_id = "ds";
    dup_sc.geometry_checks.push_back(g2);

    const auto rep = s100::evaluate_s124_gml_governance(dup_sc);
    check(rep.verdict == s100::S2gVerdict::Invalid, "dup/empty id Invalid");
    check(has_issue_code(rep, s100::S2gIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "dup/empty emits InvalidScenarioConfig");
  }

  // 4. PreambleCardinalityOrSeriesViolation
  {
    s100::S2gScenario sc;
    s100::S2gDatasetPreambleCheck p1;
    p1.check_id = "P-CARD";
    p1.dataset_id = "ds";
    p1.preamble_count = 2; // must be 1
    p1.agency_responsible = "A"; p1.name_of_series = "S"; p1.warning_identifier = "W";
    p1.navwarn_type_general = "G"; p1.publication_time = "2027-01-01T00:00:00Z";
    sc.preamble_checks.push_back(p1);

    s100::S2gDatasetPreambleCheck p2 = p1;
    p2.check_id = "P-BUL";
    p2.preamble_count = 1;
    p2.dataset_type = s100::S2gDatasetType::InForceBulletin;
    p2.has_text_placement = true; // forbidden
    sc.preamble_checks.push_back(p2);

    s100::S2gDatasetPreambleCheck p3 = p1;
    p3.check_id = "P-CAN";
    p3.preamble_count = 1;
    p3.dataset_type = s100::S2gDatasetType::Cancellation;
    p3.cancellation_date = ""; // required
    sc.preamble_checks.push_back(p3);

    s100::S2gDatasetPreambleCheck p4 = p1;
    p4.check_id = "P-DATE";
    p4.preamble_count = 1;
    p4.fixed_date_start = "20270201";
    p4.fixed_date_end = "20270101"; // inverted
    sc.preamble_checks.push_back(p4);

    const auto rep = s100::evaluate_s124_gml_governance(sc);
    check(rep.verdict == s100::S2gVerdict::Invalid, "preamble violations Invalid");
    check(rep.invalid_count == 4, "all 4 preamble violations caught");
    check(has_issue_code(rep, s100::S2gIssueSeverity::Invalid, "PreambleCardinalityOrSeriesViolation"),
          "emits PreambleCardinalityOrSeriesViolation");
  }

  // 5. GmlGeometryOrAntimeridianViolation
  {
    s100::S2gScenario sc;
    s100::S2gGeometryCheck g1;
    g1.check_id = "G-WGS";
    g1.dataset_id = "ds";
    g1.max_lat = 95.0; // out of range
    sc.geometry_checks.push_back(g1);

    s100::S2gGeometryCheck g2;
    g2.check_id = "G-RING";
    g2.dataset_id = "ds";
    g2.kind = s100::S2gGeometryKind::Surface;
    g2.vertex_count = 5;
    g2.ring_closed = false;
    sc.geometry_checks.push_back(g2);

    s100::S2gGeometryCheck g3;
    g3.check_id = "G-ANTI";
    g3.dataset_id = "ds";
    g3.kind = s100::S2gGeometryKind::AreaAffected;
    g3.vertex_count = 6;
    g3.crosses_antimeridian_unsplit = true;
    sc.geometry_checks.push_back(g3);

    const auto rep = s100::evaluate_s124_gml_governance(sc);
    check(rep.verdict == s100::S2gVerdict::Invalid, "geometry violations Invalid");
    check(rep.invalid_count == 3, "all 3 geometry violations caught");
    check(has_issue_code(rep, s100::S2gIssueSeverity::Invalid, "GmlGeometryOrAntimeridianViolation"),
          "emits GmlGeometryOrAntimeridianViolation");
  }

  // 6. MultilingualTextViolation & SelfReferenceCancellationViolation
  {
    s100::S2gScenario sc;
    s100::S2gMultilingualRefCheck m1;
    m1.check_id = "M-BADLANG";
    m1.dataset_id = "ds";
    m1.source_warning_id = "W1";
    m1.language_codes = {"EN"}; // invalid: not 3 lowercase
    sc.multilingual_ref_checks.push_back(m1);

    s100::S2gMultilingualRefCheck m2;
    m2.check_id = "M-SELF";
    m2.dataset_id = "ds";
    m2.source_warning_id = "W2";
    m2.language_codes = {"eng"};
    m2.has_reference = true;
    m2.reference_category = s100::S2gReferenceCategory::Cancellation;
    m2.target_warning_id = "W2"; // self-cancellation!
    sc.multilingual_ref_checks.push_back(m2);

    const auto rep = s100::evaluate_s124_gml_governance(sc);
    check(rep.verdict == s100::S2gVerdict::Invalid, "multilingual/ref violations Invalid");
    check(has_issue_code(rep, s100::S2gIssueSeverity::Invalid, "MultilingualTextViolation"),
          "emits MultilingualTextViolation");
    check(has_issue_code(rep, s100::S2gIssueSeverity::Invalid, "SelfReferenceCancellationViolation"),
          "emits SelfReferenceCancellationViolation");
  }

  // 7. UTF-8 INI parsing (with BOM) & temp_directory_path()
  {
    const std::string ini_text =
        "\xEF\xBB\xBF"
        "# S-124 Ed.2 INI test\n"
        "[scenario]\n"
        "name = Custom S-124 INI\n"
        "\n"
        "[preamble]\n"
        "check_id = INI-P1\n"
        "dataset_id = 124TEST.gml\n"
        "dataset_type = NewWarning\n"
        "preamble_count = 1\n"
        "agency_responsible = JCG\n"
        "name_of_series = NAVAREA XI\n"
        "warning_identifier = NAVAREA XI 10/27\n"
        "warning_number = 10\n"
        "year = 2027\n"
        "warning_type = Navarea\n"
        "navwarn_type_general = MarineOperations\n"
        "publication_time = 2027-01-01T10:00:00Z\n"
        "\n"
        "[geometry]\n"
        "check_id = INI-G1\n"
        "dataset_id = 124TEST.gml\n"
        "kind = AreaAffected\n"
        "vertex_count = 6\n"
        "min_lat = 10.0\n"
        "max_lat = 12.0\n"
        "min_lon = 179.0\n"
        "max_lon = 180.0\n"
        "ring_closed = true\n"
        "non_degenerate = true\n"
        "antimeridian_split_clean = true\n"
        "\n"
        "[multilingual_ref]\n"
        "check_id = INI-M1\n"
        "dataset_id = 124TEST.gml\n"
        "source_warning_id = NAVAREA XI 10/27\n"
        "warning_type = Navarea\n"
        "language_codes = fra, zho\n"
        "all_texts_non_empty = true\n"
        "has_reference = true\n"
        "reference_category = Cancellation\n"
        "target_warning_id = NAVAREA XI 09/26\n"
        "target_exists_in_collection = false\n";

    const auto tmp_path = std::filesystem::temp_directory_path() / "s124_gml_governance_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini_text;
    }

    s100::S2gScenario loaded;
    std::string err;
    const bool ok = s100::load_s124_gml_governance_file(tmp_path.string(), loaded, err);
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    check(ok, "INI file load should succeed");
    check(loaded.scenario_name == "Custom S-124 INI", "INI scenario name parsed");
    const auto rep = s100::evaluate_s124_gml_governance(loaded);
    check(rep.verdict == s100::S2gVerdict::Warning, "INI report verdict Warning");
    check(rep.missing_english_navarea_count == 1, "INI missing_english_navarea_count == 1");
    check(rep.dangling_reference_count == 1, "INI dangling_reference_count == 1");
    check(rep.antimeridian_split_count == 1, "INI antimeridian_split_count == 1");

    s100::S2gScenario bad;
    check(!s100::parse_s124_gml_governance_ini("[bogus]\na=b\n", bad, err), "unknown section fails");
    check(!s100::parse_s124_gml_governance_ini("[preamble]\ndataset_type=InvalidType\n", bad, err), "invalid enum fails");
    check(!s100::parse_s124_gml_governance_ini("[geometry]\nring_closed=maybe\n", bad, err), "invalid bool fails");
    check(!s100::load_s124_gml_governance_file(
              (std::filesystem::temp_directory_path() / "nonexistent_s2g_99999.ini").string(), bad, err),
          "nonexistent file fails");
  }

  if (g_failures > 0) {
    std::cerr << "s124_gml_governance FAILED (" << g_failures << " failures)\n";
    return 1;
  }
  std::cout << "s124_gml_governance PASSED\n";
  return 0;
}
