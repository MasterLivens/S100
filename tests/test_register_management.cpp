#include "s100/register_management.hpp"

#include <cstdio>
#include <cstdlib>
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

bool has_diag(const s100::RegisterManagementReport& r, const std::string& code,
              s100::ReIssueSeverity sev) {
  for (const auto& d : r.diagnostics) {
    if (d.code == code && d.severity == sev) return true;
  }
  return false;
}

s100::ReRegisterSpec make_valid_concept_register() {
  s100::ReRegisterSpec reg;
  reg.name = "IHO Hydrographic Concept Register";
  reg.kind = s100::ReRegisterKind::Concept;
  reg.operating_language = {"eng", "MC", "utf8"};
  reg.content_summary = "Hydrographic domain concepts and definitions";
  reg.uri = "https://registry.iho.int/concept";
  reg.date_of_last_change = "2024-06-15";
  reg.has_periodic_report_months = true;
  reg.periodic_report_months = 12;

  reg.submitting_organizations.push_back(
      {"IHO-S100WG", "S-100 Working Group", "Chair S100WG", "s100wg@iho.int", true});

  // Item 1: Valid Addition
  s100::ReRegisterItem it1;
  it1.item_identifier = 101;
  it1.name = "Depth Area";
  it1.definition = "A water area whose depth is within a defined range of values.";
  it1.item_status = s100::ReItemStatus::Valid;
  it1.camel_case = "depthArea";
  it1.is_concept = true;
  it1.reference_source = {true, "S-32-1234", "IHO S-32 Hydrographic Dictionary",
                          s100::ReSimilarityToSource::Identical};
  it1.references.push_back({"ISO-19135", "ISO 19135:2005"});

  s100::ReManagementInfo m1;
  m1.proposal_type = s100::ReProposalType::Addition;
  m1.submitting_organisation = "IHO-S100WG";
  m1.proposed_change = "Add Depth Area concept";
  m1.justification = "Core ENC concept";
  m1.date_proposed = "2024-01-10";
  m1.date_amended = "2024-02-01";
  m1.date_accepted = "2024-02-15";
  m1.proposal_status = s100::ReProposalStatus::Accepted;
  m1.has_coordination_days = true;
  m1.coordination_days = 10;
  it1.management_info.push_back(m1);
  reg.items.push_back(it1);

  // Item 2: Clarified item with valid Clarification fields
  s100::ReRegisterItem it2;
  it2.item_identifier = 102;
  it2.name = "Depth Contour";
  it2.definition = "A line connecting points of equal water depth.";
  it2.item_status = s100::ReItemStatus::Clarified;
  it2.camel_case = "depthContour";
  it2.is_concept = true;

  s100::ReManagementInfo m2;
  m2.proposal_type = s100::ReProposalType::Clarification;
  m2.submitting_organisation = "S-100 Working Group";
  m2.proposed_change = "Clarify definition wording";
  m2.justification = "Editorial alignment";
  m2.date_proposed = "2024-03-01";
  m2.date_amended = "2024-03-05";
  m2.date_accepted = "2024-03-20";
  m2.proposal_status = s100::ReProposalStatus::Accepted;
  m2.modified_fields = {"definition", "remarks", "otherReferences"};
  it2.management_info.push_back(m2);
  reg.items.push_back(it2);

  // Item 3: Superseded item pointing to 101 + AppealAccepted with triad
  s100::ReRegisterItem it3;
  it3.item_identifier = 103;
  it3.name = "Legacy Depth Zone";
  it3.definition = "Deprecated depth zone concept.";
  it3.item_status = s100::ReItemStatus::Superseded;
  it3.camel_case = "legacyDepthZone";
  it3.is_concept = true;
  it3.superseded_by_ids = {101};

  s100::ReManagementInfo m3;
  m3.proposal_type = s100::ReProposalType::Supersession;
  m3.submitting_organisation = "IHO-S100WG";
  m3.proposed_change = "Supersede by Depth Area (101)";
  m3.justification = "Harmonize with S-101";
  m3.date_proposed = "2024-04-01";
  m3.date_amended = "2024-04-10";
  m3.date_accepted = "2024-05-01";
  m3.proposal_status = s100::ReProposalStatus::AppealAccepted;
  m3.appeal_situation = "Initial rejection based on legacy usage";
  m3.appeal_justification = "No active datasets reference legacy concept";
  m3.appeal_impact = "Simplifies S-101 feature catalogue mapping";
  it3.management_info.push_back(m3);
  reg.items.push_back(it3);

  // Item 4: Retired item
  s100::ReRegisterItem it4;
  it4.item_identifier = 104;
  it4.name = "Obsolete Sounding Method";
  it4.definition = "Historical sounding method no longer used.";
  it4.item_status = s100::ReItemStatus::Retired;
  it4.camel_case = "obsoleteSoundingMethod";
  it4.is_concept = true;

  s100::ReManagementInfo m4;
  m4.proposal_type = s100::ReProposalType::Retirement;
  m4.submitting_organisation = "IHO-S100WG";
  m4.proposed_change = "Retire obsolete item";
  m4.justification = "No longer supported";
  m4.date_proposed = "2024-05-01";
  m4.date_amended = "2024-05-02";
  m4.date_accepted = "2024-05-15";
  m4.proposal_status = s100::ReProposalStatus::Accepted;
  it4.management_info.push_back(m4);
  reg.items.push_back(it4);

  return reg;
}

} // namespace

int main() {
  // 1. camelCase 4 hard rules
  CHECK(s100::is_valid_register_camel_case("depthArea", true));
  CHECK(s100::is_valid_register_camel_case("depthArea2", true));
  CHECK(!s100::is_valid_register_camel_case("DepthArea", true));   // Concept must start lowercase
  CHECK(s100::is_valid_register_camel_case("DepthArea", false));   // Non-concept may start uppercase
  CHECK(!s100::is_valid_register_camel_case("depth_area", true));  // No underscore
  CHECK(!s100::is_valid_register_camel_case("depth area", true));  // No space
  CHECK(!s100::is_valid_register_camel_case("depth-area", true));  // No punctuation
  CHECK(!s100::is_valid_register_camel_case("1depthArea", false)); // No leading digit
  CHECK(!s100::is_valid_register_camel_case("", true));

  // 2. Full valid Concept Register with Addition/Clarification/Supersession/Retirement + AppealAccepted triad
  {
    const auto reg = make_valid_concept_register();
    const auto rep = s100::evaluate_register_management(reg);
    CHECK(rep.verdict == s100::ReVerdict::Valid);
    CHECK(rep.item_count == 4);
    CHECK(rep.valid_item_count == 1);
    CHECK(rep.clarified_item_count == 1);
    CHECK(rep.superseded_item_count == 1);
    CHECK(rep.retired_item_count == 1);
    CHECK(rep.management_record_count == 4);
    CHECK(rep.invalid_issue_count == 0);
    CHECK(rep.warning_issue_count == 0);
  }

  // 3. Register field errors, invalid URI/date, invalid submitting org
  {
    auto reg = make_valid_concept_register();
    reg.name.clear();
    reg.uri = "not a uri";
    reg.date_of_last_change = "2025-02-29";
    reg.submitting_organizations[0].representative_contact.clear();
    const auto rep = s100::evaluate_register_management(reg);
    CHECK(rep.verdict == s100::ReVerdict::Invalid);
    CHECK(has_diag(rep, "MissingRegisterField", s100::ReIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidUri", s100::ReIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidDate", s100::ReIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidSubmittingOrg", s100::ReIssueSeverity::Invalid));
  }

  // 4. Duplicate itemIdentifier, missing mandatory definition, invalid & duplicate camelCase, missing ref doc, missing mgmt
  {
    auto reg = make_valid_concept_register();
    reg.items[0].definition.clear();
    reg.items[0].reference_source.source_document.clear();
    reg.items[1].item_identifier = 101; // duplicate
    reg.items[1].camel_case = "Bad_Camel";
    reg.items[2].camel_case = "depthArea"; // duplicate with item 0
    reg.items[3].management_info.clear();
    const auto rep = s100::evaluate_register_management(reg);
    CHECK(rep.verdict == s100::ReVerdict::Invalid);
    CHECK(has_diag(rep, "MissingMandatoryDefinition", s100::ReIssueSeverity::Invalid));
    CHECK(has_diag(rep, "MissingReferenceSourceDocument", s100::ReIssueSeverity::Invalid));
    CHECK(has_diag(rep, "DuplicateItemIdentifier", s100::ReIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidCamelCase", s100::ReIssueSeverity::Invalid));
    CHECK(has_diag(rep, "DuplicateCamelCase", s100::ReIssueSeverity::Invalid));
    CHECK(has_diag(rep, "MissingManagementInfo", s100::ReIssueSeverity::Invalid));
  }

  // 5. Unqualified submitting org, date order, missing date_accepted, illegitimate proposal,
  //    invalid clarification scope, invalid supersession ref, status consistency, incomplete appeal
  {
    auto reg = make_valid_concept_register();
    reg.items[0].management_info[0].submitting_organisation = "UNKNOWN-ORG";
    reg.items[0].management_info[0].date_amended = "2023-12-31"; // < date_proposed
    reg.items[0].management_info[0].date_accepted.clear();
    reg.items[0].management_info[0].within_register_scope = false;
    reg.items[0].item_status = s100::ReItemStatus::Processing; // Accepted Addition cannot be Processing

    reg.items[1].management_info[0].modified_fields = {"camelCase"}; // substantive field in Clarification
    reg.items[2].superseded_by_ids = {103}; // self-supersession invalid
    reg.items[2].management_info[0].appeal_impact.clear(); // incomplete appeal triad

    const auto rep = s100::evaluate_register_management(reg);
    CHECK(rep.verdict == s100::ReVerdict::Invalid);
    CHECK(has_diag(rep, "UnqualifiedSubmittingOrg", s100::ReIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidDateOrder", s100::ReIssueSeverity::Invalid));
    CHECK(has_diag(rep, "MissingDateAccepted", s100::ReIssueSeverity::Invalid));
    CHECK(has_diag(rep, "IllegitimateProposal", s100::ReIssueSeverity::Invalid));
    CHECK(has_diag(rep, "StatusConsistencyViolation", s100::ReIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidClarificationScope", s100::ReIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidSupersessionReference", s100::ReIssueSeverity::Invalid));
    CHECK(has_diag(rep, "IncompleteAppeal", s100::ReIssueSeverity::Invalid));
  }

  // 6. Frozen Warnings: periodic_report_months > 12 & coordination_days > 14 -> Warning verdict
  {
    auto reg = make_valid_concept_register();
    reg.periodic_report_months = 18;
    reg.items[0].management_info[0].coordination_days = 21;
    const auto rep = s100::evaluate_register_management(reg);
    CHECK(rep.verdict == s100::ReVerdict::Warning);
    CHECK(rep.invalid_issue_count == 0);
    CHECK(rep.warning_issue_count == 2);
    CHECK(has_diag(rep, "PeriodicReportIntervalExceeded", s100::ReIssueSeverity::Warning));
    CHECK(has_diag(rep, "CoordinationDeadlineExceeded", s100::ReIssueSeverity::Warning));
  }

  // 7. INI round-trip (valid + deterministic format + invalid paths)
  {
    const std::string ini =
        "[register]\n"
        "name=IHO Data Dictionary Register\n"
        "kind=DataDictionary\n"
        "language=eng\n"
        "content_summary=S-100 Feature Data Dictionary\n"
        "uri=https://registry.iho.int/fdd\n"
        "date_of_last_change=2024-06-30\n"
        "periodic_report_months=12\n"
        "[submitting_org.IHO]\n"
        "name=IHO S-100WG\n"
        "representative_name=Chair\n"
        "representative_contact=chair@iho.int\n"
        "qualified=true\n"
        "[item.1]\n"
        "name=Depth Area\n"
        "definition=Water area within a depth range\n"
        "item_status=valid\n"
        "camel_case=DepthArea\n"
        "is_concept=false\n"
        "reference_source_id=S32-1\n"
        "reference_source_document=IHO S-32\n"
        "reference_source_similarity=identical\n"
        "[management.1.1]\n"
        "proposal_type=addition\n"
        "submitting_organisation=IHO\n"
        "proposed_change=Add DepthArea\n"
        "justification=S-101 core\n"
        "date_proposed=2024-01-01\n"
        "date_amended=2024-01-05\n"
        "date_accepted=2024-01-10\n"
        "proposal_status=accepted\n"
        "coordination_days=7\n"
        "[reference.1.1]\n"
        "reference_identifier=ISO19135\n"
        "source_document=ISO 19135:2005\n";

    s100::ReRegisterSpec parsed;
    std::string err;
    CHECK(s100::parse_register_management_ini(ini, &parsed, &err));
    const auto rep = s100::evaluate_register_management(parsed);
    CHECK(rep.verdict == s100::ReVerdict::Valid);
    const std::string t1 = s100::format_register_management_text(rep);
    const std::string t2 = s100::format_register_management_text(rep);
    CHECK(t1 == t2);
    CHECK(t1.find("verdict=Valid") != std::string::npos);
    CHECK(t1.find("register_kind=DataDictionary") != std::string::npos);

    // Invalid INI
    s100::ReRegisterSpec bad;
    CHECK(!s100::parse_register_management_ini("[unknown]\nk=v\n", &bad, &err));
    CHECK(!err.empty());
    CHECK(!s100::parse_register_management_ini("[item.abc]\nname=x\n", &bad, &err));
    CHECK(!s100::load_register_management_file("/nonexistent/register.ini", &bad, &err));
  }

  std::printf("s100_register_management: ALL CHECKS PASSED\n");
  return 0;
}
