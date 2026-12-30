#include "s100/maintenance_procedures.hpp"

#include <cctype>
#include <fstream>
#include <limits>
#include <set>
#include <sstream>

namespace s100 {

namespace {

std::string trim(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

bool parse_nonneg_int(std::string_view sv, int& out) {
  if (sv.empty()) return false;
  long long acc = 0;
  for (char c : sv) {
    if (c < '0' || c > '9') return false;
    acc = acc * 10 + (c - '0');
    if (acc > std::numeric_limits<int>::max()) return false;
  }
  out = static_cast<int>(acc);
  return true;
}

bool parse_bool_strict(std::string_view sv, bool& out) {
  if (sv == "true") {
    out = true;
    return true;
  }
  if (sv == "false") {
    out = false;
    return true;
  }
  return false;
}

bool parse_change_type_strict(std::string_view sv, MpChangeType& out) {
  if (sv == "Clarification") {
    out = MpChangeType::Clarification;
    return true;
  }
  if (sv == "Revision") {
    out = MpChangeType::Revision;
    return true;
  }
  if (sv == "NewEdition") {
    out = MpChangeType::NewEdition;
    return true;
  }
  return false;
}

bool is_leap_year(int year) {
  return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

int days_in_month(int year, int month) {
  static constexpr int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month < 1 || month > 12) return 0;
  if (month == 2 && is_leap_year(year)) return 29;
  return kDays[month - 1];
}

int change_type_rank(MpChangeType t) {
  switch (t) {
    case MpChangeType::Clarification: return 1;
    case MpChangeType::Revision: return 2;
    case MpChangeType::NewEdition: return 3;
  }
  return 0;
}

} // namespace

bool parse_mp_version(std::string_view text, MpVersion& out) {
  if (text.empty()) return false;
  const std::size_t p1 = text.find('.');
  if (p1 == std::string_view::npos) return false;
  const std::size_t p2 = text.find('.', p1 + 1);
  if (p2 == std::string_view::npos) return false;
  if (text.find('.', p2 + 1) != std::string_view::npos) return false;

  MpVersion v;
  if (!parse_nonneg_int(text.substr(0, p1), v.major)) return false;
  if (!parse_nonneg_int(text.substr(p1 + 1, p2 - p1 - 1), v.minor)) return false;
  if (!parse_nonneg_int(text.substr(p2 + 1), v.patch)) return false;
  out = v;
  return true;
}

std::string format_mp_version(const MpVersion& v) {
  return std::to_string(v.major) + "." + std::to_string(v.minor) + "." + std::to_string(v.patch);
}

MpVersion expected_next_version(const MpVersion& prev, MpChangeType type) {
  switch (type) {
    case MpChangeType::Clarification:
      return MpVersion{prev.major, prev.minor, prev.patch + 1};
    case MpChangeType::Revision:
      return MpVersion{prev.major, prev.minor + 1, 0};
    case MpChangeType::NewEdition:
      return MpVersion{prev.major + 1, 0, 0};
  }
  return prev;
}

bool is_valid_mp_iso_date(std::string_view date) {
  if (date.size() != 10) return false;
  if (date[4] != '-' || date[7] != '-') return false;
  int year = 0, month = 0, day = 0;
  if (!parse_nonneg_int(date.substr(0, 4), year)) return false;
  if (!parse_nonneg_int(date.substr(5, 2), month)) return false;
  if (!parse_nonneg_int(date.substr(8, 2), day)) return false;
  if (month < 1 || month > 12) return false;
  const int dim = days_in_month(year, month);
  return day >= 1 && day <= dim;
}

bool is_valid_mp_email(std::string_view email) {
  if (email.empty()) return false;
  for (char c : email) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (std::isspace(uc) || uc < 0x21 || uc == 0x7F) return false;
  }
  const std::size_t at = email.find('@');
  if (at == std::string_view::npos || at == 0 || at + 1 >= email.size()) return false;
  if (email.find('@', at + 1) != std::string_view::npos) return false;
  const std::string_view domain = email.substr(at + 1);
  const std::size_t dot = domain.find('.');
  if (dot == std::string_view::npos || dot == 0 || domain.back() == '.') return false;
  if (domain.find("..") != std::string_view::npos) return false;
  return true;
}

const char* mp_verdict_name(MpVerdict v) {
  switch (v) {
    case MpVerdict::Valid: return "Valid";
    case MpVerdict::Warning: return "Warning";
    case MpVerdict::Invalid: return "Invalid";
  }
  return "Invalid";
}

const char* mp_change_type_name(MpChangeType t) {
  switch (t) {
    case MpChangeType::Clarification: return "Clarification";
    case MpChangeType::Revision: return "Revision";
    case MpChangeType::NewEdition: return "NewEdition";
  }
  return "Clarification";
}

MaintenanceProceduresReport validate_maintenance_release(const MpMaintenanceRelease& rel) {
  MaintenanceProceduresReport rep;
  rep.change_type = rel.change_type;
  rep.previous_version = rel.previous_version;
  rep.target_version = rel.target_version;
  rep.change_list_count = static_cast<int>(rel.change_list.size());
  rep.proposal_count = static_cast<int>(rel.proposals.size());
  for (const auto& p : rel.proposals) {
    rep.location_count += static_cast<int>(p.locations.size());
  }

  auto add = [&](MpIssueSeverity sev, std::string code, std::string subject, std::string msg) {
    rep.issues.push_back(MpValidationIssue{sev, std::move(code), std::move(subject), std::move(msg)});
    if (sev == MpIssueSeverity::Invalid) {
      ++rep.invalid_count;
    } else {
      ++rep.warning_count;
    }
  };

  // 1. Version format and strict transition (§12-3.1 - §12-3.3)
  MpVersion prev_v{};
  MpVersion target_v{};
  const bool prev_ok = parse_mp_version(rel.previous_version, prev_v);
  const bool target_ok = parse_mp_version(rel.target_version, target_v);
  if (!prev_ok) {
    add(MpIssueSeverity::Invalid, "InvalidVersionFormat", "release.previous_version",
        "previous_version must be a valid non-negative M.m.p version");
  }
  if (!target_ok) {
    add(MpIssueSeverity::Invalid, "InvalidVersionFormat", "release.target_version",
        "target_version must be a valid non-negative M.m.p version");
  }
  if (prev_ok) {
    const MpVersion exp_v = expected_next_version(prev_v, rel.change_type);
    rep.expected_target_version = format_mp_version(exp_v);
    if (target_ok && target_v != exp_v) {
      add(MpIssueSeverity::Invalid, "InvalidVersionTransition", "release.target_version",
          "target_version " + rel.target_version + " does not match expected " +
              rep.expected_target_version + " for " + mp_change_type_name(rel.change_type));
    }
  }

  // 2. Change list required (§12-3)
  if (rel.change_list.empty()) {
    add(MpIssueSeverity::Invalid, "MissingChangeList", "release.change_list",
        "release must include at least one change list entry");
  } else {
    for (std::size_t i = 0; i < rel.change_list.size(); ++i) {
      if (trim(rel.change_list[i]).empty()) {
        add(MpIssueSeverity::Invalid, "MissingChangeList",
            "release.change_list[" + std::to_string(i) + "]",
            "change list entry must not be empty");
      }
    }
  }

  // 3. Technical & commercial assessment (§12-2)
  if (!rel.technically_assessed || !rel.commercially_assessed) {
    add(MpIssueSeverity::Invalid, "MissingAssessment", "release.assessment",
        "both technical and commercial assessments are required");
  }

  // 4. Backward compatibility (§12-1)
  if (!rel.backward_compatible) {
    add(MpIssueSeverity::Invalid, "BackwardCompatibilityBroken", "release.backward_compatible",
        "S-100 maintenance release must maintain backward compatibility");
  }

  // 5. Tiered governance approvals (§12-2.1 - §12-2.3)
  if (rel.change_type == MpChangeType::Clarification) {
    if (!rel.subordinate_body_approved) {
      add(MpIssueSeverity::Invalid, "ClarificationApprovalMissing",
          "release.subordinate_body_approved",
          "Clarification requires subordinate body approval");
    }
  } else {
    if (!rel.stakeholder_consulted || !rel.member_states_approved) {
      add(MpIssueSeverity::Invalid, "SignificantChangeGovernanceMissing", "release.governance",
          "Revision and NewEdition require stakeholder consultation and Member States approval");
    }
  }

  // 6. Cumulative rollup (§12-2.2 - §12-2.3)
  if (rel.change_type == MpChangeType::Revision) {
    if (!rel.includes_cumulative_clarifications) {
      add(MpIssueSeverity::Invalid, "CumulativeRollupMissing", "release.cumulative_rollup",
          "Revision must incorporate cumulative Clarifications");
    }
  } else if (rel.change_type == MpChangeType::NewEdition) {
    if (!rel.includes_cumulative_clarifications || !rel.includes_cumulative_revisions) {
      add(MpIssueSeverity::Invalid, "CumulativeRollupMissing", "release.cumulative_rollup",
          "NewEdition must incorporate cumulative Clarifications and Revisions");
    }
  }

  // 7. Anti-bypass at release level (§12-2.1 - §12-2.3)
  if (rel.change_type == MpChangeType::Clarification &&
      (rel.has_semantic_change || rel.introduces_new_constructs)) {
    add(MpIssueSeverity::Invalid, "AntiBypassViolation", "release.change_type",
        "Clarification must not contain semantic changes or new constructs");
  }
  if (rel.change_type == MpChangeType::Revision && rel.introduces_new_constructs) {
    add(MpIssueSeverity::Invalid, "AntiBypassViolation", "release.change_type",
        "Revision introducing new constructs must be classified as NewEdition");
  }

  // Warning 1: SignificantChangeNotEvaluated
  if ((rel.change_type == MpChangeType::Revision ||
       rel.change_type == MpChangeType::NewEdition) &&
      !rel.evaluated_and_tested) {
    add(MpIssueSeverity::Warning, "SignificantChangeNotEvaluated",
        "release.evaluated_and_tested",
        "significant change should be evaluated and tested wherever practicable");
  }

  // 8. Normative Appendix 12-A Change Proposal Forms + proposal anti-bypass + Warning 2
  std::set<std::string> seen_proposal_ids;
  for (std::size_t idx = 0; idx < rel.proposals.size(); ++idx) {
    const auto& p = rel.proposals[idx];
    const std::string subj = !trim(p.proposal_id).empty()
                                 ? ("proposal:" + trim(p.proposal_id))
                                 : ("proposal[" + std::to_string(idx) + "]");

    const std::string pid = trim(p.proposal_id);
    if (!pid.empty()) {
      if (!seen_proposal_ids.insert(pid).second) {
        add(MpIssueSeverity::Invalid, "InvalidProposalForm", subj,
            "duplicate proposal_id: " + pid);
      }
    }
    if (trim(p.organization).empty()) {
      add(MpIssueSeverity::Invalid, "InvalidProposalForm", subj,
          "proposal organization is required");
    }
    if (!is_valid_mp_iso_date(trim(p.date))) {
      add(MpIssueSeverity::Invalid, "InvalidProposalForm", subj,
          "proposal date must be a valid ISO 8601 YYYY-MM-DD");
    }
    if (trim(p.contact).empty()) {
      add(MpIssueSeverity::Invalid, "InvalidProposalForm", subj,
          "proposal contact is required");
    }
    if (!is_valid_mp_email(trim(p.email))) {
      add(MpIssueSeverity::Invalid, "InvalidProposalForm", subj,
          "proposal email must be a valid email address");
    }
    if (trim(p.change_proposal).empty()) {
      add(MpIssueSeverity::Invalid, "InvalidProposalForm", subj,
          "proposal change_proposal text is required");
    }
    if (trim(p.justification).empty()) {
      add(MpIssueSeverity::Invalid, "InvalidProposalForm", subj,
          "proposal justification is required");
    }

    // Proposal-level anti-bypass and hierarchy consistency
    if (p.proposal_type == MpChangeType::Clarification &&
        (p.has_semantic_change || p.introduces_new_constructs)) {
      add(MpIssueSeverity::Invalid, "AntiBypassViolation", subj,
          "Clarification proposal must not declare semantic changes or new constructs");
    }
    if (p.proposal_type == MpChangeType::Revision && p.introduces_new_constructs) {
      add(MpIssueSeverity::Invalid, "AntiBypassViolation", subj,
          "Revision proposal introducing new constructs must be classified as NewEdition");
    }
    if (change_type_rank(p.proposal_type) > change_type_rank(rel.change_type)) {
      add(MpIssueSeverity::Invalid, "AntiBypassViolation", subj,
          std::string("proposal_type ") + mp_change_type_name(p.proposal_type) +
              " exceeds release change_type " + mp_change_type_name(rel.change_type));
    }

    if (p.locations.empty()) {
      add(MpIssueSeverity::Invalid, "InvalidProposalForm", subj,
          "proposal must include at least one location of change");
    } else {
      for (std::size_t li = 0; li < p.locations.size(); ++li) {
        const auto& loc = p.locations[li];
        const std::string lsubj = subj + ".location[" + std::to_string(li) + "]";
        MpVersion loc_v{};
        const bool loc_ver_ok = parse_mp_version(trim(loc.s100_version), loc_v);
        if (!loc_ver_ok) {
          add(MpIssueSeverity::Invalid, "InvalidProposalForm", lsubj,
              "location s100_version must be a valid M.m.p version");
        }
        if (trim(loc.part_no).empty() || trim(loc.section_no).empty() ||
            trim(loc.proposal_summary).empty()) {
          add(MpIssueSeverity::Invalid, "InvalidProposalForm", lsubj,
              "location part_no, section_no, and proposal_summary are required");
        }
        // Warning 2: ProposalVersionMismatch
        if (prev_ok && loc_ver_ok && loc_v != prev_v) {
          add(MpIssueSeverity::Warning, "ProposalVersionMismatch", lsubj,
              "location s100_version " + trim(loc.s100_version) +
                  " differs from release previous_version " + rel.previous_version);
        }
      }
    }
  }

  if (rep.invalid_count > 0) {
    rep.verdict = MpVerdict::Invalid;
  } else if (rep.warning_count > 0) {
    rep.verdict = MpVerdict::Warning;
  } else {
    rep.verdict = MpVerdict::Valid;
  }
  return rep;
}

bool parse_maintenance_release_ini(std::string_view text, MpMaintenanceRelease& out, std::string& error) {
  error.clear();
  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  MpMaintenanceRelease rel;
  enum class Section { None, Release, Proposal, Location };
  Section sec = Section::None;
  bool seen_release = false;
  bool seen_any = false;

  std::istringstream iss{std::string(text)};
  std::string raw;
  int line_no = 0;
  while (std::getline(iss, raw)) {
    ++line_no;
    if (!raw.empty() && raw.back() == '\r') raw.pop_back();
    const std::string line = trim(raw);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      const std::string name = trim(std::string_view(line).substr(1, line.size() - 2));
      if (name == "release") {
        if (seen_release) {
          error = "line " + std::to_string(line_no) + ": duplicate [release] section";
          return false;
        }
        seen_release = true;
        seen_any = true;
        sec = Section::Release;
      } else if (name == "proposal") {
        seen_any = true;
        rel.proposals.emplace_back();
        sec = Section::Proposal;
      } else if (name == "location") {
        if (rel.proposals.empty()) {
          error = "line " + std::to_string(line_no) + ": orphan [location] without preceding [proposal]";
          return false;
        }
        seen_any = true;
        rel.proposals.back().locations.emplace_back();
        sec = Section::Location;
      } else {
        error = "line " + std::to_string(line_no) + ": unknown section [" + name + "]";
        return false;
      }
      continue;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos || sec == Section::None) {
      error = "line " + std::to_string(line_no) + ": expected key=value inside a section";
      return false;
    }
    const std::string key = trim(std::string_view(line).substr(0, eq));
    const std::string val = trim(std::string_view(line).substr(eq + 1));

    if (sec == Section::Release) {
      if (key == "release_title") rel.release_title = val;
      else if (key == "coordinating_body") rel.coordinating_body = val;
      else if (key == "submission_email") rel.submission_email = val;
      else if (key == "previous_version") rel.previous_version = val;
      else if (key == "target_version") rel.target_version = val;
      else if (key == "change_type") {
        if (!parse_change_type_strict(val, rel.change_type)) {
          error = "line " + std::to_string(line_no) + ": invalid change_type '" + val + "'";
          return false;
        }
      } else if (key == "technically_assessed") {
        if (!parse_bool_strict(val, rel.technically_assessed)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "commercially_assessed") {
        if (!parse_bool_strict(val, rel.commercially_assessed)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "subordinate_body_approved") {
        if (!parse_bool_strict(val, rel.subordinate_body_approved)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "stakeholder_consulted") {
        if (!parse_bool_strict(val, rel.stakeholder_consulted)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "member_states_approved") {
        if (!parse_bool_strict(val, rel.member_states_approved)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "evaluated_and_tested") {
        if (!parse_bool_strict(val, rel.evaluated_and_tested)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "includes_cumulative_clarifications") {
        if (!parse_bool_strict(val, rel.includes_cumulative_clarifications)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "includes_cumulative_revisions") {
        if (!parse_bool_strict(val, rel.includes_cumulative_revisions)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "backward_compatible") {
        if (!parse_bool_strict(val, rel.backward_compatible)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "has_semantic_change") {
        if (!parse_bool_strict(val, rel.has_semantic_change)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "introduces_new_constructs") {
        if (!parse_bool_strict(val, rel.introduces_new_constructs)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "change") {
        rel.change_list.push_back(val);
      } else {
        error = "line " + std::to_string(line_no) + ": unknown key '" + key + "' in [release]";
        return false;
      }
    } else if (sec == Section::Proposal) {
      auto& p = rel.proposals.back();
      if (key == "proposal_id") p.proposal_id = val;
      else if (key == "organization") p.organization = val;
      else if (key == "date") p.date = val;
      else if (key == "contact") p.contact = val;
      else if (key == "email") p.email = val;
      else if (key == "proposal_type") {
        if (!parse_change_type_strict(val, p.proposal_type)) {
          error = "line " + std::to_string(line_no) + ": invalid proposal_type '" + val + "'";
          return false;
        }
      } else if (key == "has_semantic_change") {
        if (!parse_bool_strict(val, p.has_semantic_change)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "introduces_new_constructs") {
        if (!parse_bool_strict(val, p.introduces_new_constructs)) {
          error = "line " + std::to_string(line_no) + ": invalid boolean '" + val + "'";
          return false;
        }
      } else if (key == "change_proposal") p.change_proposal = val;
      else if (key == "justification") p.justification = val;
      else if (key == "location") {
        // <s100_version>|<part_no>|<section_no>|<proposal_summary>
        const std::size_t p1 = val.find('|');
        const std::size_t p2 = (p1 == std::string::npos) ? std::string::npos : val.find('|', p1 + 1);
        const std::size_t p3 = (p2 == std::string::npos) ? std::string::npos : val.find('|', p2 + 1);
        if (p1 == std::string::npos || p2 == std::string::npos || p3 == std::string::npos) {
          error = "line " + std::to_string(line_no) + ": invalid location shorthand (expected 4 '|' fields)";
          return false;
        }
        MpProposalLocation loc;
        loc.s100_version = trim(std::string_view(val).substr(0, p1));
        loc.part_no = trim(std::string_view(val).substr(p1 + 1, p2 - p1 - 1));
        loc.section_no = trim(std::string_view(val).substr(p2 + 1, p3 - p2 - 1));
        loc.proposal_summary = trim(std::string_view(val).substr(p3 + 1));
        p.locations.push_back(std::move(loc));
      } else {
        error = "line " + std::to_string(line_no) + ": unknown key '" + key + "' in [proposal]";
        return false;
      }
    } else if (sec == Section::Location) {
      auto& loc = rel.proposals.back().locations.back();
      if (key == "s100_version") loc.s100_version = val;
      else if (key == "part_no") loc.part_no = val;
      else if (key == "section_no") loc.section_no = val;
      else if (key == "proposal_summary") loc.proposal_summary = val;
      else {
        error = "line " + std::to_string(line_no) + ": unknown key '" + key + "' in [location]";
        return false;
      }
    }
  }

  if (!seen_any || !seen_release) {
    error = "missing [release] section in maintenance procedures INI";
    return false;
  }
  out = std::move(rel);
  return true;
}

bool load_maintenance_release_file(const std::string& path, MpMaintenanceRelease& out, std::string& error) {
  std::ifstream in(path, std::ios::in | std::ios::binary);
  if (!in.is_open()) {
    error = "cannot open file: " + path;
    return false;
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  return parse_maintenance_release_ini(ss.str(), out, error);
}

std::string format_maintenance_procedures_summary(const MaintenanceProceduresReport& report) {
  std::ostringstream out;
  out << "S-100 Part 12 Maintenance Procedures Report\n";
  out << "verdict=" << mp_verdict_name(report.verdict) << "\n";
  out << "change_type=" << mp_change_type_name(report.change_type) << "\n";
  out << "previous_version=" << report.previous_version << "\n";
  out << "target_version=" << report.target_version << "\n";
  out << "expected_target_version=" << report.expected_target_version << "\n";
  out << "change_list_count=" << report.change_list_count << "\n";
  out << "proposal_count=" << report.proposal_count << "\n";
  out << "location_count=" << report.location_count << "\n";
  out << "invalid_issues=" << report.invalid_count << "\n";
  out << "warning_issues=" << report.warning_count << "\n";
  for (const auto& i : report.issues) {
    out << "issue=" << (i.severity == MpIssueSeverity::Invalid ? "Invalid" : "Warning")
        << "|" << i.code << "|" << i.subject << "|" << i.message << "\n";
  }
  return out.str();
}

} // namespace s100
