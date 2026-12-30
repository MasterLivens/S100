#include "s100/maintenance_procedures.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

#define CHECK(cond)                                                           \
  do {                                                                        \
    if (!(cond)) {                                                            \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, \
                   #cond);                                                    \
      std::exit(1);                                                           \
    }                                                                         \
  } while (0)

namespace {

bool has_issue(const s100::MaintenanceProceduresReport& r, const std::string& code,
               s100::MpIssueSeverity sev) {
  for (const auto& i : r.issues) {
    if (i.code == code && i.severity == sev) return true;
  }
  return false;
}

s100::MpChangeProposal make_valid_proposal(const std::string& id,
                                           s100::MpChangeType type,
                                           const std::string& base_ver) {
  s100::MpChangeProposal p;
  p.proposal_id = id;
  p.organization = "IHO S-100WG";
  p.date = "2026-12-30";
  p.contact = "Jane Doe";
  p.email = "addt@iho.int";
  p.proposal_type = type;
  p.locations = {{base_ver, "Part 12", "12-2.2", "Clarify revision governance"}};
  p.change_proposal = "Update wording in Section 12-2.2 for clarity.";
  p.justification = "Aligns with IHO Resolution 2/2007.";
  return p;
}

s100::MpMaintenanceRelease make_valid_clarification() {
  s100::MpMaintenanceRelease r;
  r.release_title = "S-100 Ed 5.2.1 Clarification";
  r.previous_version = "5.2.0";
  r.target_version = "5.2.1";
  r.change_type = s100::MpChangeType::Clarification;
  r.technically_assessed = true;
  r.commercially_assessed = true;
  r.subordinate_body_approved = true;
  r.backward_compatible = true;
  r.change_list = {"Typographical fix in Part 12"};
  r.proposals = {make_valid_proposal("CP-001", s100::MpChangeType::Clarification, "5.2.0")};
  return r;
}

s100::MpMaintenanceRelease make_valid_revision() {
  s100::MpMaintenanceRelease r;
  r.release_title = "S-100 Ed 5.3.0 Revision";
  r.previous_version = "5.2.1";
  r.target_version = "5.3.0";
  r.change_type = s100::MpChangeType::Revision;
  r.technically_assessed = true;
  r.commercially_assessed = true;
  r.stakeholder_consulted = true;
  r.member_states_approved = true;
  r.evaluated_and_tested = true;
  r.includes_cumulative_clarifications = true;
  r.backward_compatible = true;
  r.has_semantic_change = true;
  r.change_list = {"Incorporate Ed 5.2.1 clarifications", "Update Part 12 Appendix 12-A"};
  auto p = make_valid_proposal("CP-002", s100::MpChangeType::Revision, "5.2.1");
  p.has_semantic_change = true;
  r.proposals = {p};
  return r;
}

s100::MpMaintenanceRelease make_valid_new_edition() {
  s100::MpMaintenanceRelease r;
  r.release_title = "S-100 Ed 6.0.0 New Edition";
  r.previous_version = "5.3.2";
  r.target_version = "6.0.0";
  r.change_type = s100::MpChangeType::NewEdition;
  r.technically_assessed = true;
  r.commercially_assessed = true;
  r.stakeholder_consulted = true;
  r.member_states_approved = true;
  r.evaluated_and_tested = true;
  r.includes_cumulative_clarifications = true;
  r.includes_cumulative_revisions = true;
  r.backward_compatible = true;
  r.has_semantic_change = true;
  r.introduces_new_constructs = true;
  r.change_list = {"Roll up 5.x clarifications and revisions", "Add new Part 16 construct"};
  auto p = make_valid_proposal("CP-003", s100::MpChangeType::NewEdition, "5.3.2");
  p.has_semantic_change = true;
  p.introduces_new_constructs = true;
  r.proposals = {p};
  return r;
}

} // namespace

int main() {
  // Version helpers
  s100::MpVersion v{};
  CHECK(s100::parse_mp_version("5.2.0", v) && v == (s100::MpVersion{5, 2, 0}));
  CHECK(s100::format_mp_version(v) == "5.2.0");
  CHECK(s100::expected_next_version(v, s100::MpChangeType::Clarification) == (s100::MpVersion{5, 2, 1}));
  CHECK(s100::expected_next_version(v, s100::MpChangeType::Revision) == (s100::MpVersion{5, 3, 0}));
  CHECK(s100::expected_next_version(v, s100::MpChangeType::NewEdition) == (s100::MpVersion{6, 0, 0}));
  CHECK(!s100::parse_mp_version("", v));
  CHECK(!s100::parse_mp_version("5.2", v));
  CHECK(!s100::parse_mp_version("5.2.0.1", v));
  CHECK(!s100::parse_mp_version("-1.0.0", v));
  CHECK(!s100::parse_mp_version("+1.0.0", v));
  CHECK(!s100::parse_mp_version("5.a.0", v));

  // Date & email helpers
  CHECK(s100::is_valid_mp_iso_date("2024-02-29"));
  CHECK(!s100::is_valid_mp_iso_date("2025-02-29"));
  CHECK(!s100::is_valid_mp_iso_date("2026-13-01"));
  CHECK(!s100::is_valid_mp_iso_date("2026-00-10"));
  CHECK(!s100::is_valid_mp_iso_date("2026-04-31"));
  CHECK(s100::is_valid_mp_email("addt@iho.int"));
  CHECK(!s100::is_valid_mp_email("addt@localhost"));
  CHECK(!s100::is_valid_mp_email("@iho.int"));
  CHECK(!s100::is_valid_mp_email("a b@iho.int"));
  CHECK(!s100::is_valid_mp_email("a@b..c"));

  // Name helpers
  CHECK(std::string(s100::mp_verdict_name(s100::MpVerdict::Valid)) == "Valid");
  CHECK(std::string(s100::mp_verdict_name(s100::MpVerdict::Warning)) == "Warning");
  CHECK(std::string(s100::mp_verdict_name(s100::MpVerdict::Invalid)) == "Invalid");
  CHECK(std::string(s100::mp_change_type_name(s100::MpChangeType::Clarification)) == "Clarification");
  CHECK(std::string(s100::mp_change_type_name(s100::MpChangeType::Revision)) == "Revision");
  CHECK(std::string(s100::mp_change_type_name(s100::MpChangeType::NewEdition)) == "NewEdition");

  // Valid Clarification, Revision, NewEdition
  {
    const auto r1 = s100::validate_maintenance_release(make_valid_clarification());
    CHECK(r1.verdict == s100::MpVerdict::Valid && r1.invalid_count == 0 && r1.warning_count == 0);
    CHECK(r1.expected_target_version == "5.2.1");

    const auto r2 = s100::validate_maintenance_release(make_valid_revision());
    CHECK(r2.verdict == s100::MpVerdict::Valid && r2.invalid_count == 0 && r2.warning_count == 0);
    CHECK(r2.expected_target_version == "5.3.0");

    const auto r3 = s100::validate_maintenance_release(make_valid_new_edition());
    CHECK(r3.verdict == s100::MpVerdict::Valid && r3.invalid_count == 0 && r3.warning_count == 0);
    CHECK(r3.expected_target_version == "6.0.0");
  }

  // Invalid version format & transition, change list, assessment, backward compatibility, approvals
  {
    auto r = make_valid_clarification();
    r.previous_version = "5.2";
    r.target_version = "bad";
    r.change_list.clear();
    r.technically_assessed = false;
    r.backward_compatible = false;
    r.subordinate_body_approved = false;
    const auto rep = s100::validate_maintenance_release(r);
    CHECK(rep.verdict == s100::MpVerdict::Invalid);
    CHECK(has_issue(rep, "InvalidVersionFormat", s100::MpIssueSeverity::Invalid));
    CHECK(has_issue(rep, "MissingChangeList", s100::MpIssueSeverity::Invalid));
    CHECK(has_issue(rep, "MissingAssessment", s100::MpIssueSeverity::Invalid));
    CHECK(has_issue(rep, "BackwardCompatibilityBroken", s100::MpIssueSeverity::Invalid));
    CHECK(has_issue(rep, "ClarificationApprovalMissing", s100::MpIssueSeverity::Invalid));
  }

  // Wrong version transition, missing governance, missing cumulative rollup
  {
    auto r = make_valid_new_edition();
    r.target_version = "6.1.0";
    r.member_states_approved = false;
    r.includes_cumulative_revisions = false;
    const auto rep = s100::validate_maintenance_release(r);
    CHECK(rep.verdict == s100::MpVerdict::Invalid);
    CHECK(has_issue(rep, "InvalidVersionTransition", s100::MpIssueSeverity::Invalid));
    CHECK(has_issue(rep, "SignificantChangeGovernanceMissing", s100::MpIssueSeverity::Invalid));
    CHECK(has_issue(rep, "CumulativeRollupMissing", s100::MpIssueSeverity::Invalid));
  }

  // Anti-bypass: Clarification with semantic change; Revision with new constructs; proposal > release
  {
    auto r1 = make_valid_clarification();
    r1.has_semantic_change = true;
    const auto rep1 = s100::validate_maintenance_release(r1);
    CHECK(has_issue(rep1, "AntiBypassViolation", s100::MpIssueSeverity::Invalid));

    auto r2 = make_valid_revision();
    r2.introduces_new_constructs = true;
    const auto rep2 = s100::validate_maintenance_release(r2);
    CHECK(has_issue(rep2, "AntiBypassViolation", s100::MpIssueSeverity::Invalid));

    auto r3 = make_valid_clarification();
    r3.proposals[0].proposal_type = s100::MpChangeType::Revision;
    const auto rep3 = s100::validate_maintenance_release(r3);
    CHECK(has_issue(rep3, "AntiBypassViolation", s100::MpIssueSeverity::Invalid));
  }

  // Appendix 12-A invalid proposal form & duplicate proposal_id
  {
    auto r = make_valid_clarification();
    auto bad = make_valid_proposal("CP-001", s100::MpChangeType::Clarification, "5.2.0");
    bad.organization.clear();
    bad.date = "2026-02-30";
    bad.contact.clear();
    bad.email = "not-an-email";
    bad.locations.clear();
    bad.change_proposal.clear();
    bad.justification.clear();
    r.proposals.push_back(bad);
    const auto rep = s100::validate_maintenance_release(r);
    CHECK(rep.verdict == s100::MpVerdict::Invalid);
    CHECK(has_issue(rep, "InvalidProposalForm", s100::MpIssueSeverity::Invalid));
  }

  // Frozen Warnings: SignificantChangeNotEvaluated + ProposalVersionMismatch (verdict == Warning)
  {
    auto r = make_valid_revision();
    r.evaluated_and_tested = false;
    r.proposals[0].locations[0].s100_version = "5.2.0"; // differs from previous_version 5.2.1
    const auto rep = s100::validate_maintenance_release(r);
    CHECK(rep.verdict == s100::MpVerdict::Warning);
    CHECK(rep.invalid_count == 0);
    CHECK(rep.warning_count == 2);
    CHECK(has_issue(rep, "SignificantChangeNotEvaluated", s100::MpIssueSeverity::Warning));
    CHECK(has_issue(rep, "ProposalVersionMismatch", s100::MpIssueSeverity::Warning));
  }

  // INI parser (BOM, comments, [release], [proposal], shorthand location, [location] section) + summary + negative
  {
    const std::string ini =
        "\xEF\xBB\xBF# S-100 Part 12 sample\n"
        "[release]\n"
        "release_title=S-100 Ed 5.3.0 Revision\n"
        "previous_version=5.2.0\n"
        "target_version=5.3.0\n"
        "change_type=Revision\n"
        "technically_assessed=true\n"
        "commercially_assessed=true\n"
        "stakeholder_consulted=true\n"
        "member_states_approved=true\n"
        "evaluated_and_tested=true\n"
        "includes_cumulative_clarifications=true\n"
        "backward_compatible=true\n"
        "has_semantic_change=true\n"
        "change=Add Part 12 validation\n"
        "[proposal]\n"
        "proposal_id=CP-100\n"
        "organization=IHO\n"
        "date=2026-12-30\n"
        "contact=Chair\n"
        "email=addt@iho.int\n"
        "proposal_type=Revision\n"
        "has_semantic_change=true\n"
        "location=5.2.0|Part 12|12-2.2|Update governance\n"
        "change_proposal=Revise Part 12\n"
        "justification=Resolution 2/2007\n"
        "[location]\n"
        "s100_version=5.2.0\n"
        "part_no=Appendix 12-A\n"
        "section_no=Table 1\n"
        "proposal_summary=Require email syntax\n";
    s100::MpMaintenanceRelease parsed;
    std::string err;
    CHECK(s100::parse_maintenance_release_ini(ini, parsed, err));
    const auto rep = s100::validate_maintenance_release(parsed);
    CHECK(rep.verdict == s100::MpVerdict::Valid);
    CHECK(rep.location_count == 2);
    const std::string t1 = s100::format_maintenance_procedures_summary(rep);
    const std::string t2 = s100::format_maintenance_procedures_summary(rep);
    CHECK(t1 == t2);
    CHECK(t1.find("verdict=Valid") != std::string::npos);

    s100::MpMaintenanceRelease bad;
    CHECK(!s100::parse_maintenance_release_ini("[location]\ns100_version=5.2.0\n", bad, err));
    CHECK(!err.empty());
    CHECK(!s100::parse_maintenance_release_ini("[unknown]\na=b\n", bad, err));
    CHECK(!s100::parse_maintenance_release_ini("[release]\nchange_type=revision\n", bad, err));
    CHECK(!s100::load_maintenance_release_file("/nonexistent/mp.ini", bad, err));
  }

  std::printf("s100_maintenance_procedures: ALL CHECKS PASSED\n");
  return 0;
}
