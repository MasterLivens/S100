#include "s100/s124_gml_governance.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>

namespace s100 {

namespace {

std::string trim_ws(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string to_lower_ascii(std::string_view sv) {
  std::string out(sv);
  for (char& ch : out) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  return out;
}

bool parse_bool_strict(std::string_view val, bool& out) {
  const std::string lo = to_lower_ascii(trim_ws(val));
  if (lo == "true" || lo == "1" || lo == "yes") { out = true; return true; }
  if (lo == "false" || lo == "0" || lo == "no") { out = false; return true; }
  return false;
}

bool parse_int_strict(std::string_view val, int& out) {
  const std::string s = trim_ws(val);
  if (s.empty()) return false;
  char* endp = nullptr;
  const long v = std::strtol(s.c_str(), &endp, 10);
  if (endp == s.c_str() || *endp != '\0') return false;
  out = static_cast<int>(v);
  return true;
}

bool parse_double_strict(std::string_view val, double& out) {
  const std::string s = trim_ws(val);
  if (s.empty()) return false;
  char* endp = nullptr;
  const double v = std::strtod(s.c_str(), &endp);
  if (endp == s.c_str() || *endp != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool parse_dataset_type(std::string_view val, S2gDatasetType& out) {
  const std::string lo = to_lower_ascii(trim_ws(val));
  if (lo == "newwarning" || lo == "new_warning") { out = S2gDatasetType::NewWarning; return true; }
  if (lo == "cancellation") { out = S2gDatasetType::Cancellation; return true; }
  if (lo == "reissue" || lo == "re_issue") { out = S2gDatasetType::ReIssue; return true; }
  if (lo == "inforcebulletin" || lo == "in_force_bulletin") { out = S2gDatasetType::InForceBulletin; return true; }
  if (lo == "textonlynoposition" || lo == "text_only_no_position") { out = S2gDatasetType::TextOnlyNoPosition; return true; }
  return false;
}

bool parse_warning_type(std::string_view val, S2gWarningType& out) {
  const std::string lo = to_lower_ascii(trim_ws(val));
  if (lo == "navarea") { out = S2gWarningType::Navarea; return true; }
  if (lo == "subarea" || lo == "sub_area") { out = S2gWarningType::SubArea; return true; }
  if (lo == "coastal") { out = S2gWarningType::Coastal; return true; }
  if (lo == "local") { out = S2gWarningType::Local; return true; }
  if (lo == "inforcebulletin" || lo == "in_force_bulletin") { out = S2gWarningType::InForceBulletin; return true; }
  return false;
}

bool parse_geometry_kind(std::string_view val, S2gGeometryKind& out) {
  const std::string lo = to_lower_ascii(trim_ws(val));
  if (lo == "point") { out = S2gGeometryKind::Point; return true; }
  if (lo == "multipoint" || lo == "multi_point") { out = S2gGeometryKind::MultiPoint; return true; }
  if (lo == "curve") { out = S2gGeometryKind::Curve; return true; }
  if (lo == "compositecurve" || lo == "composite_curve") { out = S2gGeometryKind::CompositeCurve; return true; }
  if (lo == "surface") { out = S2gGeometryKind::Surface; return true; }
  if (lo == "multisurface" || lo == "multi_surface") { out = S2gGeometryKind::MultiSurface; return true; }
  if (lo == "areaaffected" || lo == "area_affected") { out = S2gGeometryKind::AreaAffected; return true; }
  return false;
}

bool parse_reference_category(std::string_view val, S2gReferenceCategory& out) {
  const std::string lo = to_lower_ascii(trim_ws(val));
  if (lo == "cancellation") { out = S2gReferenceCategory::Cancellation; return true; }
  if (lo == "inforce" || lo == "in_force") { out = S2gReferenceCategory::InForce; return true; }
  if (lo == "supplementary") { out = S2gReferenceCategory::Supplementary; return true; }
  return false;
}

bool is_iso639_3_lower(const std::string& code) {
  if (code.size() != 3) return false;
  for (char c : code) {
    if (!(c >= 'a' && c <= 'z')) return false;
  }
  return true;
}

bool is_surface_kind(S2gGeometryKind k) {
  return k == S2gGeometryKind::Surface ||
         k == S2gGeometryKind::MultiSurface ||
         k == S2gGeometryKind::AreaAffected;
}

int min_vertices_for_kind(S2gGeometryKind k) {
  switch (k) {
    case S2gGeometryKind::Point:
    case S2gGeometryKind::MultiPoint:
      return 1;
    case S2gGeometryKind::Curve:
    case S2gGeometryKind::CompositeCurve:
      return 2;
    case S2gGeometryKind::Surface:
    case S2gGeometryKind::MultiSurface:
    case S2gGeometryKind::AreaAffected:
      return 4;
  }
  return 1;
}

void push_issue(S124GmlGovernanceReport& rep,
                S2gIssueSeverity sev,
                const std::string& code,
                const std::string& subject,
                const std::string& msg) {
  rep.issues.push_back(S2gValidationIssue{sev, code, subject, msg});
  if (sev == S2gIssueSeverity::Invalid) {
    ++rep.invalid_count;
  } else {
    ++rep.warning_count;
  }
}

} // namespace

const char* s2g_verdict_name(S2gVerdict v) {
  switch (v) {
    case S2gVerdict::Valid: return "Valid";
    case S2gVerdict::Warning: return "Warning";
    case S2gVerdict::Invalid: return "Invalid";
  }
  return "Unknown";
}

const char* s2g_dataset_type_name(S2gDatasetType t) {
  switch (t) {
    case S2gDatasetType::NewWarning: return "NewWarning";
    case S2gDatasetType::Cancellation: return "Cancellation";
    case S2gDatasetType::ReIssue: return "ReIssue";
    case S2gDatasetType::InForceBulletin: return "InForceBulletin";
    case S2gDatasetType::TextOnlyNoPosition: return "TextOnlyNoPosition";
  }
  return "Unknown";
}

const char* s2g_warning_type_name(S2gWarningType w) {
  switch (w) {
    case S2gWarningType::Navarea: return "Navarea";
    case S2gWarningType::SubArea: return "SubArea";
    case S2gWarningType::Coastal: return "Coastal";
    case S2gWarningType::Local: return "Local";
    case S2gWarningType::InForceBulletin: return "InForceBulletin";
  }
  return "Unknown";
}

const char* s2g_geometry_kind_name(S2gGeometryKind g) {
  switch (g) {
    case S2gGeometryKind::Point: return "Point";
    case S2gGeometryKind::MultiPoint: return "MultiPoint";
    case S2gGeometryKind::Curve: return "Curve";
    case S2gGeometryKind::CompositeCurve: return "CompositeCurve";
    case S2gGeometryKind::Surface: return "Surface";
    case S2gGeometryKind::MultiSurface: return "MultiSurface";
    case S2gGeometryKind::AreaAffected: return "AreaAffected";
  }
  return "Unknown";
}

const char* s2g_reference_category_name(S2gReferenceCategory c) {
  switch (c) {
    case S2gReferenceCategory::Cancellation: return "Cancellation";
    case S2gReferenceCategory::InForce: return "InForce";
    case S2gReferenceCategory::Supplementary: return "Supplementary";
  }
  return "Unknown";
}

S2gScenario builtin_s124_gml_governance_scenario() {
  S2gScenario sc;
  sc.scenario_name = "IHO S-124 Ed.2.0.0 GML Geometry, Dataset Types & Multilingual Reference Suite";

  // 5 Dataset Preamble checks covering all 5 dataset types
  {
    S2gDatasetPreambleCheck p;
    p.check_id = "PR-NEW";
    p.dataset_id = "124NAVXI_2027_001.gml";
    p.dataset_type = S2gDatasetType::NewWarning;
    p.preamble_count = 1;
    p.agency_responsible = "JCG";
    p.name_of_series = "NAVAREA XI";
    p.warning_identifier = "NAVAREA XI 001/27";
    p.warning_number = 1;
    p.year = 2027;
    p.warning_type = S2gWarningType::Navarea;
    p.navwarn_type_general = "AidsToNavigationChanges";
    p.navwarn_type_details = "LightUnlit";
    p.publication_time = "2027-01-01T00:00:00Z";
    p.fixed_date_start = "20270101";
    p.fixed_date_end = "20270115";
    sc.preamble_checks.push_back(p);
  }
  {
    S2gDatasetPreambleCheck p;
    p.check_id = "PR-CAN";
    p.dataset_id = "124NAVXI_2027_002_CAN.gml";
    p.dataset_type = S2gDatasetType::Cancellation;
    p.preamble_count = 1;
    p.agency_responsible = "JCG";
    p.name_of_series = "NAVAREA XI";
    p.warning_identifier = "NAVAREA XI 002/27";
    p.warning_number = 2;
    p.year = 2027;
    p.warning_type = S2gWarningType::Navarea;
    p.publication_time = "2027-01-01T02:00:00Z";
    p.cancellation_date = "20270101";
    sc.preamble_checks.push_back(p);
  }
  {
    S2gDatasetPreambleCheck p;
    p.check_id = "PR-REIS";
    p.dataset_id = "124SG_2027_003_REIS.gml";
    p.dataset_type = S2gDatasetType::ReIssue;
    p.preamble_count = 1;
    p.agency_responsible = "MPA-SG";
    p.name_of_series = "Singapore Coastal";
    p.warning_identifier = "SG-CW 003/27";
    p.warning_number = 3;
    p.year = 2027;
    p.warning_type = S2gWarningType::Coastal;
    p.navwarn_type_general = "MarineOperations";
    p.navwarn_type_details = "CableLayingOperations";
    p.publication_time = "2027-01-01T03:00:00Z";
    sc.preamble_checks.push_back(p);
  }
  {
    S2gDatasetPreambleCheck p;
    p.check_id = "PR-BUL";
    p.dataset_id = "124NAVXI_2027_BUL01.gml";
    p.dataset_type = S2gDatasetType::InForceBulletin;
    p.preamble_count = 1;
    p.agency_responsible = "JCG";
    p.name_of_series = "NAVAREA XI Bulletin";
    p.warning_identifier = "NAVAREA XI BUL 01/27";
    p.warning_number = 4;
    p.year = 2027;
    p.warning_type = S2gWarningType::InForceBulletin;
    p.publication_time = "2027-01-01T04:00:00Z";
    p.has_text_placement = false;
    p.cancels_previous_bulletin = true;
    sc.preamble_checks.push_back(p);
  }
  {
    S2gDatasetPreambleCheck p;
    p.check_id = "PR-TXT";
    p.dataset_id = "124SG_2027_005_TXT.gml";
    p.dataset_type = S2gDatasetType::TextOnlyNoPosition;
    p.preamble_count = 1;
    p.agency_responsible = "MPA-SG";
    p.name_of_series = "Singapore Local";
    p.warning_identifier = "SG-LOC 005/27";
    p.warning_number = 5;
    p.year = 2027;
    p.warning_type = S2gWarningType::Local;
    p.navwarn_type_general = "CommunicationServices";
    p.publication_time = "2027-01-01T05:00:00Z";
    p.text_body_non_empty = true;
    sc.preamble_checks.push_back(p);
  }

  // 5 Geometry checks: Point, Curve, Surface (with hole), MultiSurface, AreaAffected (antimeridian split)
  {
    S2gGeometryCheck g;
    g.check_id = "GM-PT";
    g.dataset_id = "124NAVXI_2027_001.gml";
    g.kind = S2gGeometryKind::Point;
    g.vertex_count = 1;
    g.min_lat = 1.25; g.max_lat = 1.25;
    g.min_lon = 103.85; g.max_lon = 103.85;
    sc.geometry_checks.push_back(g);
  }
  {
    S2gGeometryCheck g;
    g.check_id = "GM-CRV";
    g.dataset_id = "124SG_2027_003_REIS.gml";
    g.kind = S2gGeometryKind::Curve;
    g.vertex_count = 5;
    g.min_lat = 1.10; g.max_lat = 1.30;
    g.min_lon = 103.70; g.max_lon = 104.10;
    sc.geometry_checks.push_back(g);
  }
  {
    S2gGeometryCheck g;
    g.check_id = "GM-SRF";
    g.dataset_id = "124SG_2027_003_REIS.gml";
    g.kind = S2gGeometryKind::Surface;
    g.vertex_count = 8;
    g.min_lat = 1.05; g.max_lat = 1.35;
    g.min_lon = 103.65; g.max_lon = 104.20;
    g.ring_closed = true;
    g.non_degenerate = true;
    g.has_interior_hole = true;
    sc.geometry_checks.push_back(g);
  }
  {
    S2gGeometryCheck g;
    g.check_id = "GM-MSRF";
    g.dataset_id = "124NAVXI_2027_001.gml";
    g.kind = S2gGeometryKind::MultiSurface;
    g.vertex_count = 10;
    g.min_lat = 20.0; g.max_lat = 24.0;
    g.min_lon = 120.0; g.max_lon = 125.0;
    g.ring_closed = true;
    g.non_degenerate = true;
    sc.geometry_checks.push_back(g);
  }
  {
    S2gGeometryCheck g;
    g.check_id = "GM-ANTI";
    g.dataset_id = "124NAVXII_2027_009.gml";
    g.kind = S2gGeometryKind::AreaAffected;
    g.vertex_count = 8;
    g.min_lat = 15.0; g.max_lat = 18.0;
    g.min_lon = 178.0; g.max_lon = 180.0;
    g.ring_closed = true;
    g.non_degenerate = true;
    g.crosses_antimeridian_unsplit = false;
    g.antimeridian_split_clean = true; // AntimeridianGeometrySplitNotice warning
    sc.geometry_checks.push_back(g);
  }

  // 3 Multilingual & Reference checks: 1 clean, 1 Navarea missing eng, 1 dangling cancellation target
  {
    S2gMultilingualRefCheck m;
    m.check_id = "ML-ENG-FRA";
    m.dataset_id = "124NAVXI_2027_001.gml";
    m.source_warning_id = "NAVAREA XI 001/27";
    m.warning_type = S2gWarningType::Navarea;
    m.language_codes = {"eng", "fra"};
    m.all_texts_non_empty = true;
    m.has_reference = true;
    m.reference_category = S2gReferenceCategory::Supplementary;
    m.target_warning_id = "NAVAREA XI 000/27";
    m.target_exists_in_collection = true;
    sc.multilingual_ref_checks.push_back(m);
  }
  {
    S2gMultilingualRefCheck m;
    m.check_id = "ML-NO-ENG";
    m.dataset_id = "124NAVXI_2027_006.gml";
    m.source_warning_id = "NAVAREA XI 006/27";
    m.warning_type = S2gWarningType::Navarea;
    m.language_codes = {"zho"}; // NavareaMissingEnglishText warning
    m.all_texts_non_empty = true;
    m.has_reference = false;
    sc.multilingual_ref_checks.push_back(m);
  }
  {
    S2gMultilingualRefCheck m;
    m.check_id = "ML-DANGLING";
    m.dataset_id = "124NAVXI_2027_002_CAN.gml";
    m.source_warning_id = "NAVAREA XI 002/27";
    m.warning_type = S2gWarningType::Navarea;
    m.language_codes = {"eng"};
    m.all_texts_non_empty = true;
    m.has_reference = true;
    m.reference_category = S2gReferenceCategory::Cancellation;
    m.target_warning_id = "NAVAREA XI 999/26";
    m.target_exists_in_collection = false; // DanglingReferenceTarget warning
    sc.multilingual_ref_checks.push_back(m);
  }

  return sc;
}

S124GmlGovernanceReport evaluate_s124_gml_governance(const S2gScenario& scenario) {
  S124GmlGovernanceReport rep;
  rep.scenario_name = scenario.scenario_name;
  rep.preamble_check_count = static_cast<int>(scenario.preamble_checks.size());
  rep.geometry_check_count = static_cast<int>(scenario.geometry_checks.size());
  rep.multilingual_ref_check_count = static_cast<int>(scenario.multilingual_ref_checks.size());

  if (scenario.preamble_checks.empty() &&
      scenario.geometry_checks.empty() &&
      scenario.multilingual_ref_checks.empty()) {
    push_issue(rep, S2gIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
               "Scenario contains no preamble, geometry, or multilingual/reference checks");
    rep.verdict = S2gVerdict::Invalid;
    return rep;
  }

  std::set<std::string> seen_ids;
  auto validate_ids = [&](const std::string& cid, const std::string& did, const char* kind) {
    const std::string subj = cid.empty() ? std::string(kind) : cid;
    if (cid.empty()) {
      push_issue(rep, S2gIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                 std::string(kind) + " check_id must not be empty");
    } else if (!seen_ids.insert(cid).second) {
      push_issue(rep, S2gIssueSeverity::Invalid, "InvalidScenarioConfig", cid,
                 "Duplicate check_id: " + cid);
    }
    if (did.empty()) {
      push_issue(rep, S2gIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                 std::string(kind) + " dataset_id must not be empty");
    }
  };

  for (const auto& p : scenario.preamble_checks) {
    validate_ids(p.check_id, p.dataset_id, "preamble");
    const std::string subj = p.check_id.empty() ? p.dataset_id : p.check_id;
    bool ok = true;
    std::string reason;
    if (p.preamble_count != 1) {
      ok = false;
      reason = "S-124 §9.1.2 requires exactly 1 NAVWARNPreamble per dataset";
    } else if (p.agency_responsible.empty() || p.name_of_series.empty() ||
               p.warning_identifier.empty() || p.warning_number <= 0 ||
               p.year < 1900 || p.year > 2100 || p.publication_time.empty()) {
      ok = false;
      reason = "Missing or invalid messageSeriesIdentifier or publicationTime";
    } else if (!p.fixed_date_start.empty() && !p.fixed_date_end.empty() &&
               p.fixed_date_start > p.fixed_date_end) {
      ok = false;
      reason = "fixed_date_start exceeds fixed_date_end";
    } else if (p.dataset_type == S2gDatasetType::InForceBulletin &&
               (p.has_text_placement || !p.cancels_previous_bulletin)) {
      ok = false;
      reason = "InForceBulletin forbids TextPlacement and must cancel previous bulletin";
    } else if (p.dataset_type == S2gDatasetType::Cancellation && p.cancellation_date.empty()) {
      ok = false;
      reason = "Cancellation dataset requires cancellation_date";
    } else if (p.dataset_type == S2gDatasetType::TextOnlyNoPosition && !p.text_body_non_empty) {
      ok = false;
      reason = "TextOnlyNoPosition dataset requires non-empty text body";
    } else if (p.dataset_type != S2gDatasetType::InForceBulletin &&
               p.dataset_type != S2gDatasetType::Cancellation &&
               p.navwarn_type_general.empty()) {
      ok = false;
      reason = "Warning dataset requires navwarnTypeGeneral";
    }
    if (!ok) {
      push_issue(rep, S2gIssueSeverity::Invalid, "PreambleCardinalityOrSeriesViolation", subj, reason);
    }
  }

  for (const auto& g : scenario.geometry_checks) {
    validate_ids(g.check_id, g.dataset_id, "geometry");
    const std::string subj = g.check_id.empty() ? g.dataset_id : g.check_id;
    bool ok = true;
    std::string reason;
    if (!std::isfinite(g.min_lat) || !std::isfinite(g.max_lat) ||
        !std::isfinite(g.min_lon) || !std::isfinite(g.max_lon) ||
        g.min_lat < -90.0 || g.max_lat > 90.0 || g.min_lat > g.max_lat ||
        g.min_lon < -180.0 || g.max_lon > 180.0 || g.min_lon > g.max_lon) {
      ok = false;
      reason = "WGS-84 bounding coordinates out of range or inverted";
    } else if (g.vertex_count < min_vertices_for_kind(g.kind)) {
      ok = false;
      reason = "Insufficient vertex count for " + std::string(s2g_geometry_kind_name(g.kind));
    } else if ((is_surface_kind(g.kind) && !g.ring_closed) || !g.non_degenerate) {
      ok = false;
      reason = "Geometry is unclosed or degenerate";
    } else if (g.crosses_antimeridian_unsplit) {
      ok = false;
      reason = "Geometry crosses 180-degree antimeridian without East/West split";
    }
    if (!ok) {
      push_issue(rep, S2gIssueSeverity::Invalid, "GmlGeometryOrAntimeridianViolation", subj, reason);
    } else if (g.antimeridian_split_clean) {
      ++rep.antimeridian_split_count;
      push_issue(rep, S2gIssueSeverity::Warning, "AntimeridianGeometrySplitNotice", subj,
                 "Antimeridian-crossing geometry cleanly split into East/West parts");
    }
  }

  for (const auto& m : scenario.multilingual_ref_checks) {
    validate_ids(m.check_id, m.dataset_id, "multilingual_ref");
    const std::string subj = m.check_id.empty() ? m.dataset_id : m.check_id;

    bool lang_ok = !m.language_codes.empty() && m.all_texts_non_empty;
    bool has_eng = false;
    for (const auto& lc : m.language_codes) {
      if (!is_iso639_3_lower(lc)) lang_ok = false;
      if (lc == "eng") has_eng = true;
    }
    if (!lang_ok) {
      push_issue(rep, S2gIssueSeverity::Invalid, "MultilingualTextViolation", subj,
                 "Language codes must be non-empty 3-letter lowercase ISO 639-2/3 with non-empty text");
    } else if (m.warning_type == S2gWarningType::Navarea && !has_eng) {
      ++rep.missing_english_navarea_count;
      push_issue(rep, S2gIssueSeverity::Warning, "NavareaMissingEnglishText", subj,
                 "NAVAREA warning lacks mandatory English ('eng') text");
    }

    if (m.has_reference) {
      if (m.target_warning_id.empty() ||
          (m.reference_category == S2gReferenceCategory::Cancellation &&
           m.target_warning_id == m.source_warning_id)) {
        push_issue(rep, S2gIssueSeverity::Invalid, "SelfReferenceCancellationViolation", subj,
                   "Reference target is empty or self-cancels source warning");
      } else if (!m.target_exists_in_collection) {
        ++rep.dangling_reference_count;
        push_issue(rep, S2gIssueSeverity::Warning, "DanglingReferenceTarget", subj,
                   "Referenced warning '" + m.target_warning_id + "' not found in active collection");
      }
    }
  }

  if (rep.invalid_count > 0) {
    rep.verdict = S2gVerdict::Invalid;
  } else if (rep.warning_count > 0) {
    rep.verdict = S2gVerdict::Warning;
  } else {
    rep.verdict = S2gVerdict::Valid;
  }
  return rep;
}

bool parse_s124_gml_governance_ini(std::string_view text, S2gScenario& out, std::string& error) {
  out = S2gScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Sec { None, Scenario, Preamble, Geometry, MultilingualRef };
  Sec sec = Sec::None;
  std::istringstream iss{std::string(text)};
  std::string line;
  int line_no = 0;

  while (std::getline(iss, line)) {
    ++line_no;
    const std::string t = trim_ws(line);
    if (t.empty() || t[0] == '#' || t[0] == ';') continue;

    if (t.front() == '[' && t.back() == ']') {
      const std::string name = to_lower_ascii(trim_ws(std::string_view(t).substr(1, t.size() - 2)));
      if (name == "scenario") {
        sec = Sec::Scenario;
      } else if (name == "preamble") {
        sec = Sec::Preamble;
        out.preamble_checks.emplace_back();
      } else if (name == "geometry") {
        sec = Sec::Geometry;
        out.geometry_checks.emplace_back();
      } else if (name == "multilingual_ref") {
        sec = Sec::MultilingualRef;
        out.multilingual_ref_checks.emplace_back();
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown section [" + name + "]";
        return false;
      }
      continue;
    }

    const auto eq = t.find('=');
    if (eq == std::string::npos) {
      error = "Line " + std::to_string(line_no) + ": expected key = value";
      return false;
    }
    const std::string key = to_lower_ascii(trim_ws(std::string_view(t).substr(0, eq)));
    const std::string val = trim_ws(std::string_view(t).substr(eq + 1));

    if (sec == Sec::Scenario) {
      if (key == "name" || key == "scenario_name") out.scenario_name = val;
      else { error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'"; return false; }
    } else if (sec == Sec::Preamble) {
      auto& p = out.preamble_checks.back();
      if (key == "check_id") p.check_id = val;
      else if (key == "dataset_id") p.dataset_id = val;
      else if (key == "dataset_type") {
        if (!parse_dataset_type(val, p.dataset_type)) { error = "Line " + std::to_string(line_no) + ": invalid dataset_type"; return false; }
      } else if (key == "preamble_count") {
        if (!parse_int_strict(val, p.preamble_count)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "agency_responsible") p.agency_responsible = val;
      else if (key == "name_of_series") p.name_of_series = val;
      else if (key == "warning_identifier") p.warning_identifier = val;
      else if (key == "warning_number") {
        if (!parse_int_strict(val, p.warning_number)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "year") {
        if (!parse_int_strict(val, p.year)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "warning_type") {
        if (!parse_warning_type(val, p.warning_type)) { error = "Line " + std::to_string(line_no) + ": invalid warning_type"; return false; }
      } else if (key == "navwarn_type_general") p.navwarn_type_general = val;
      else if (key == "navwarn_type_details") p.navwarn_type_details = val;
      else if (key == "publication_time") p.publication_time = val;
      else if (key == "fixed_date_start") p.fixed_date_start = val;
      else if (key == "fixed_date_end") p.fixed_date_end = val;
      else if (key == "cancellation_date") p.cancellation_date = val;
      else if (key == "has_text_placement") {
        if (!parse_bool_strict(val, p.has_text_placement)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else if (key == "cancels_previous_bulletin") {
        if (!parse_bool_strict(val, p.cancels_previous_bulletin)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else if (key == "text_body_non_empty") {
        if (!parse_bool_strict(val, p.text_body_non_empty)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [preamble] key '" + key + "'";
        return false;
      }
    } else if (sec == Sec::Geometry) {
      auto& g = out.geometry_checks.back();
      if (key == "check_id") g.check_id = val;
      else if (key == "dataset_id") g.dataset_id = val;
      else if (key == "kind") {
        if (!parse_geometry_kind(val, g.kind)) { error = "Line " + std::to_string(line_no) + ": invalid kind"; return false; }
      } else if (key == "vertex_count") {
        if (!parse_int_strict(val, g.vertex_count)) { error = "Line " + std::to_string(line_no) + ": invalid int"; return false; }
      } else if (key == "min_lat") {
        if (!parse_double_strict(val, g.min_lat)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "max_lat") {
        if (!parse_double_strict(val, g.max_lat)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "min_lon") {
        if (!parse_double_strict(val, g.min_lon)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "max_lon") {
        if (!parse_double_strict(val, g.max_lon)) { error = "Line " + std::to_string(line_no) + ": invalid float"; return false; }
      } else if (key == "ring_closed") {
        if (!parse_bool_strict(val, g.ring_closed)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else if (key == "non_degenerate") {
        if (!parse_bool_strict(val, g.non_degenerate)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else if (key == "has_interior_hole") {
        if (!parse_bool_strict(val, g.has_interior_hole)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else if (key == "crosses_antimeridian_unsplit") {
        if (!parse_bool_strict(val, g.crosses_antimeridian_unsplit)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else if (key == "antimeridian_split_clean") {
        if (!parse_bool_strict(val, g.antimeridian_split_clean)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [geometry] key '" + key + "'";
        return false;
      }
    } else if (sec == Sec::MultilingualRef) {
      auto& m = out.multilingual_ref_checks.back();
      if (key == "check_id") m.check_id = val;
      else if (key == "dataset_id") m.dataset_id = val;
      else if (key == "source_warning_id") m.source_warning_id = val;
      else if (key == "warning_type") {
        if (!parse_warning_type(val, m.warning_type)) { error = "Line " + std::to_string(line_no) + ": invalid warning_type"; return false; }
      } else if (key == "language_codes") {
        m.language_codes.clear();
        std::istringstream lss(val);
        std::string tok;
        while (std::getline(lss, tok, ',')) {
          const std::string item = trim_ws(tok);
          if (!item.empty()) m.language_codes.push_back(item);
        }
      } else if (key == "all_texts_non_empty") {
        if (!parse_bool_strict(val, m.all_texts_non_empty)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else if (key == "has_reference") {
        if (!parse_bool_strict(val, m.has_reference)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else if (key == "reference_category") {
        if (!parse_reference_category(val, m.reference_category)) { error = "Line " + std::to_string(line_no) + ": invalid reference_category"; return false; }
      } else if (key == "target_warning_id") m.target_warning_id = val;
      else if (key == "target_exists_in_collection") {
        if (!parse_bool_strict(val, m.target_exists_in_collection)) { error = "Line " + std::to_string(line_no) + ": invalid bool"; return false; }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [multilingual_ref] key '" + key + "'";
        return false;
      }
    } else {
      error = "Line " + std::to_string(line_no) + ": key outside section";
      return false;
    }
  }
  return true;
}

bool load_s124_gml_governance_file(const std::string& path, S2gScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Failed to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_s124_gml_governance_ini(oss.str(), out, error);
}

std::string format_s124_gml_governance_summary(const S124GmlGovernanceReport& report) {
  std::ostringstream oss;
  oss << "S-124 Ed.2 GML & Reference Governance (DCEG)\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << s2g_verdict_name(report.verdict)
      << " (Invalid: " << report.invalid_count
      << ", Warning: " << report.warning_count << ")\n";
  oss << "Checks: preamble=" << report.preamble_check_count
      << " geometry=" << report.geometry_check_count
      << " multilingual_ref=" << report.multilingual_ref_check_count << "\n";
  oss << "Warnings Breakdown: missing_eng=" << report.missing_english_navarea_count
      << " dangling_ref=" << report.dangling_reference_count
      << " antimeridian_split=" << report.antimeridian_split_count << "\n";
  for (const auto& iss : report.issues) {
    oss << "  [" << (iss.severity == S2gIssueSeverity::Invalid ? "INVALID" : "WARNING")
        << "] " << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
  }
  return oss.str();
}

} // namespace s100
