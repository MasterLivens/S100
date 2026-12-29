#include "s100/register_management.hpp"

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>
#include <unordered_map>

namespace s100 {
namespace {

std::string trim(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string to_lower_ascii(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (char c : sv) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

bool is_ascii_upper(char c) { return c >= 'A' && c <= 'Z'; }
bool is_ascii_lower(char c) { return c >= 'a' && c <= 'z'; }
bool is_ascii_alpha(char c) { return is_ascii_upper(c) || is_ascii_lower(c); }
bool is_ascii_digit(char c) { return c >= '0' && c <= '9'; }

bool is_leap_year(int y) {
  return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int days_in_month(int y, int m) {
  static constexpr int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m < 1 || m > 12) return 0;
  if (m == 2 && is_leap_year(y)) return 29;
  return kDays[m - 1];
}

bool is_valid_iso_date(std::string_view raw) {
  const std::string s = trim(raw);
  if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
  for (std::size_t idx : {std::size_t{0}, std::size_t{1}, std::size_t{2}, std::size_t{3},
                          std::size_t{5}, std::size_t{6}, std::size_t{8}, std::size_t{9}}) {
    if (!is_ascii_digit(s[idx])) return false;
  }
  const int y = std::stoi(s.substr(0, 4));
  const int m = std::stoi(s.substr(5, 2));
  const int d = std::stoi(s.substr(8, 2));
  if (m < 1 || m > 12) return false;
  return d >= 1 && d <= days_in_month(y, m);
}

bool is_valid_uri(std::string_view raw) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  for (unsigned char c : s) {
    if (c <= 0x20 || c >= 0x7F) return false;
  }
  const std::size_t colon = s.find(':');
  if (colon == std::string::npos || colon == 0 || colon + 1 >= s.size()) return false;
  if (!is_ascii_alpha(s[0])) return false;
  for (std::size_t i = 1; i < colon; ++i) {
    const char c = s[i];
    if (!is_ascii_alpha(c) && !is_ascii_digit(c) && c != '+' && c != '-' && c != '.') {
      return false;
    }
  }
  return true;
}

std::vector<std::string> split_list(std::string_view raw) {
  std::vector<std::string> out;
  std::size_t pos = 0;
  while (pos <= raw.size()) {
    const std::size_t next = raw.find_first_of(",;", pos);
    const std::string tok = trim(next == std::string_view::npos
                                     ? raw.substr(pos)
                                     : raw.substr(pos, next - pos));
    if (!tok.empty()) out.push_back(tok);
    if (next == std::string_view::npos) break;
    pos = next + 1;
  }
  return out;
}

bool parse_int(std::string_view raw, int* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (end == s.c_str() || *end != '\0') return false;
  *out = static_cast<int>(v);
  return true;
}

bool parse_bool(std::string_view raw, bool* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "true" || s == "1" || s == "yes") {
    *out = true;
    return true;
  }
  if (s == "false" || s == "0" || s == "no") {
    *out = false;
    return true;
  }
  return false;
}

bool parse_register_kind(std::string_view raw, ReRegisterKind* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "concept") { *out = ReRegisterKind::Concept; return true; }
  if (s == "datadictionary" || s == "data_dictionary") { *out = ReRegisterKind::DataDictionary; return true; }
  if (s == "portrayal") { *out = ReRegisterKind::Portrayal; return true; }
  if (s == "metadata") { *out = ReRegisterKind::Metadata; return true; }
  if (s == "productspecification" || s == "product_specification") { *out = ReRegisterKind::ProductSpecification; return true; }
  if (s == "producercode" || s == "producer_code") { *out = ReRegisterKind::ProducerCode; return true; }
  return false;
}

bool parse_item_status(std::string_view raw, ReItemStatus* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "processing") { *out = ReItemStatus::Processing; return true; }
  if (s == "valid") { *out = ReItemStatus::Valid; return true; }
  if (s == "superseded") { *out = ReItemStatus::Superseded; return true; }
  if (s == "notvalid" || s == "not_valid") { *out = ReItemStatus::NotValid; return true; }
  if (s == "retired") { *out = ReItemStatus::Retired; return true; }
  if (s == "clarified") { *out = ReItemStatus::Clarified; return true; }
  return false;
}

bool parse_similarity(std::string_view raw, ReSimilarityToSource* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "identical") { *out = ReSimilarityToSource::Identical; return true; }
  if (s == "restyled") { *out = ReSimilarityToSource::Restyled; return true; }
  if (s == "contextadded" || s == "context_added") { *out = ReSimilarityToSource::ContextAdded; return true; }
  if (s == "generalization") { *out = ReSimilarityToSource::Generalization; return true; }
  if (s == "specialization") { *out = ReSimilarityToSource::Specialization; return true; }
  if (s == "unspecified") { *out = ReSimilarityToSource::Unspecified; return true; }
  return false;
}

bool parse_proposal_type(std::string_view raw, ReProposalType* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "addition") { *out = ReProposalType::Addition; return true; }
  if (s == "clarification") { *out = ReProposalType::Clarification; return true; }
  if (s == "supersession") { *out = ReProposalType::Supersession; return true; }
  if (s == "retirement") { *out = ReProposalType::Retirement; return true; }
  return false;
}

bool parse_proposal_status(std::string_view raw, ReProposalStatus* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "notyetdetermined" || s == "not_yet_determined") { *out = ReProposalStatus::NotYetDetermined; return true; }
  if (s == "transferred") { *out = ReProposalStatus::Transferred; return true; }
  if (s == "retransferred") { *out = ReProposalStatus::Retransferred; return true; }
  if (s == "accepted") { *out = ReProposalStatus::Accepted; return true; }
  if (s == "rejected") { *out = ReProposalStatus::Rejected; return true; }
  if (s == "withdrawn") { *out = ReProposalStatus::Withdrawn; return true; }
  if (s == "negotiation") { *out = ReProposalStatus::Negotiation; return true; }
  if (s == "appeal") { *out = ReProposalStatus::Appeal; return true; }
  if (s == "appealtransferred" || s == "appeal_transferred") { *out = ReProposalStatus::AppealTransferred; return true; }
  if (s == "appealaccepted" || s == "appeal_accepted") { *out = ReProposalStatus::AppealAccepted; return true; }
  if (s == "appealrejected" || s == "appeal_rejected") { *out = ReProposalStatus::AppealRejected; return true; }
  return false;
}

bool is_appeal_status(ReProposalStatus st) {
  return st == ReProposalStatus::Appeal ||
         st == ReProposalStatus::AppealTransferred ||
         st == ReProposalStatus::AppealAccepted ||
         st == ReProposalStatus::AppealRejected;
}

const char* register_kind_str(ReRegisterKind k) {
  switch (k) {
    case ReRegisterKind::Concept: return "Concept";
    case ReRegisterKind::DataDictionary: return "DataDictionary";
    case ReRegisterKind::Portrayal: return "Portrayal";
    case ReRegisterKind::Metadata: return "Metadata";
    case ReRegisterKind::ProductSpecification: return "ProductSpecification";
    case ReRegisterKind::ProducerCode: return "ProducerCode";
  }
  return "Unknown";
}

const char* verdict_str(ReVerdict v) {
  switch (v) {
    case ReVerdict::Valid: return "Valid";
    case ReVerdict::Warning: return "Warning";
    case ReVerdict::Invalid: return "Invalid";
  }
  return "Invalid";
}

const char* severity_str(ReIssueSeverity s) {
  switch (s) {
    case ReIssueSeverity::Invalid: return "Invalid";
    case ReIssueSeverity::Warning: return "Warning";
  }
  return "Invalid";
}

} // namespace

bool is_valid_register_camel_case(std::string_view value, bool is_concept) {
  if (value.empty()) return false;
  if (is_concept) {
    if (!is_ascii_lower(value[0])) return false;
  } else {
    if (!is_ascii_alpha(value[0])) return false;
  }
  for (char c : value) {
    if (!is_ascii_alpha(c) && !is_ascii_digit(c)) return false;
  }
  return true;
}

RegisterManagementReport evaluate_register_management(const ReRegisterSpec& spec) {
  RegisterManagementReport rep;
  rep.register_name = spec.name;
  rep.register_kind = spec.kind;
  rep.date_of_last_change = spec.date_of_last_change;
  rep.submitting_org_count = spec.submitting_organizations.size();
  rep.item_count = spec.items.size();

  auto add_diag = [&rep](std::string code, ReIssueSeverity sev, std::string clause,
                         std::string subject, std::string detail) {
    if (sev == ReIssueSeverity::Invalid) {
      ++rep.invalid_issue_count;
    } else {
      ++rep.warning_issue_count;
    }
    rep.diagnostics.push_back(ReDiagnostic{std::move(code), sev, std::move(clause),
                                           std::move(subject), std::move(detail)});
  };

  // §2-8.2 Register fields
  if (trim(spec.name).empty()) {
    add_diag("MissingRegisterField", ReIssueSeverity::Invalid, "2-8.2", "register.name",
             "Register name is required");
  }
  if (trim(spec.operating_language.language).empty()) {
    add_diag("MissingRegisterField", ReIssueSeverity::Invalid, "2-8.2",
             "register.operating_language", "Operating language is required");
  }
  if (trim(spec.content_summary).empty()) {
    add_diag("MissingRegisterField", ReIssueSeverity::Invalid, "2-8.2",
             "register.content_summary", "Content summary is required");
  }
  if (trim(spec.uri).empty()) {
    add_diag("MissingRegisterField", ReIssueSeverity::Invalid, "2-8.2", "register.uri",
             "Register URI is required");
  } else if (!is_valid_uri(spec.uri)) {
    add_diag("InvalidUri", ReIssueSeverity::Invalid, "2-8.2", "register.uri",
             "Register URI must be a valid RFC 3986 URI");
  }
  if (trim(spec.date_of_last_change).empty()) {
    add_diag("MissingRegisterField", ReIssueSeverity::Invalid, "2-8.2",
             "register.date_of_last_change", "dateOfLastChange is required");
  } else if (!is_valid_iso_date(spec.date_of_last_change)) {
    add_diag("InvalidDate", ReIssueSeverity::Invalid, "2-8.2",
             "register.date_of_last_change", "dateOfLastChange must be valid YYYY-MM-DD");
  }
  if (spec.has_periodic_report_months && spec.periodic_report_months > 12) {
    add_diag("PeriodicReportIntervalExceeded", ReIssueSeverity::Warning, "2-5.2",
             "register.periodic_report_months",
             "Periodic report interval exceeds 12 months (" +
                 std::to_string(spec.periodic_report_months) + ")");
  }

  // §2-5.6.1 Submitting organizations
  std::set<std::string> qualified_orgs;
  for (std::size_t i = 0; i < spec.submitting_organizations.size(); ++i) {
    const auto& org = spec.submitting_organizations[i];
    const std::string subj = !trim(org.org_id).empty()
                                 ? ("submitting_org." + trim(org.org_id))
                                 : ("submitting_org[" + std::to_string(i) + "]");
    if (trim(org.org_id).empty() || trim(org.name).empty() ||
        trim(org.representative_name).empty() || trim(org.representative_contact).empty()) {
      add_diag("InvalidSubmittingOrg", ReIssueSeverity::Invalid, "2-5.6.1", subj,
               "SubmittingOrganization requires org_id, name, representative_name, and representative_contact");
    }
    if (org.qualified) {
      if (!trim(org.org_id).empty()) qualified_orgs.insert(trim(org.org_id));
      if (!trim(org.name).empty()) qualified_orgs.insert(trim(org.name));
    }
  }

  // First pass: collect valid item identifiers for supersession lookups
  std::set<int> all_item_ids;
  for (const auto& item : spec.items) {
    if (item.item_identifier > 0) all_item_ids.insert(item.item_identifier);
  }

  const bool requires_definition =
      spec.kind == ReRegisterKind::Concept ||
      spec.kind == ReRegisterKind::DataDictionary ||
      spec.kind == ReRegisterKind::Portrayal ||
      spec.kind == ReRegisterKind::Metadata;

  std::set<int> seen_item_ids;
  std::set<std::string> seen_camel_cases;

  for (std::size_t i = 0; i < spec.items.size(); ++i) {
    const auto& item = spec.items[i];
    const std::string subj = item.item_identifier > 0
                                 ? ("item." + std::to_string(item.item_identifier))
                                 : ("item[" + std::to_string(i) + "]");

    switch (item.item_status) {
      case ReItemStatus::Valid: ++rep.valid_item_count; break;
      case ReItemStatus::Processing: ++rep.processing_item_count; break;
      case ReItemStatus::Superseded: ++rep.superseded_item_count; break;
      case ReItemStatus::Retired: ++rep.retired_item_count; break;
      case ReItemStatus::Clarified: ++rep.clarified_item_count; break;
      case ReItemStatus::NotValid: ++rep.not_valid_item_count; break;
    }

    if (item.item_identifier <= 0) {
      add_diag("MissingItemField", ReIssueSeverity::Invalid, "2-8.3", subj,
               "itemIdentifier must be a positive integer");
    } else if (!seen_item_ids.insert(item.item_identifier).second) {
      add_diag("DuplicateItemIdentifier", ReIssueSeverity::Invalid, "2-8.3", subj,
               "Duplicate itemIdentifier " + std::to_string(item.item_identifier));
    }

    if (trim(item.name).empty()) {
      add_diag("MissingItemField", ReIssueSeverity::Invalid, "2-8.3", subj,
               "RegisterItem name is required");
    }

    if (requires_definition && trim(item.definition).empty()) {
      add_diag("MissingMandatoryDefinition", ReIssueSeverity::Invalid, "2-8.3", subj,
               "Definition is mandatory for Concept/DataDictionary/Portrayal/Metadata registers");
    }

    if (!item.camel_case.empty()) {
      if (!is_valid_register_camel_case(item.camel_case, item.is_concept)) {
        add_diag("InvalidCamelCase", ReIssueSeverity::Invalid, "2-8.3", subj,
                 "Invalid camelCase '" + item.camel_case + "'");
      } else if (!seen_camel_cases.insert(item.camel_case).second) {
        add_diag("DuplicateCamelCase", ReIssueSeverity::Invalid, "2-8.3", subj,
                 "Duplicate camelCase '" + item.camel_case + "' within Register");
      }
    }

    if (item.reference_source.present && trim(item.reference_source.source_document).empty()) {
      add_diag("MissingReferenceSourceDocument", ReIssueSeverity::Invalid, "2-8.5", subj,
               "ReferenceSource requires a non-empty source_document");
    }
    for (std::size_t r = 0; r < item.references.size(); ++r) {
      if (trim(item.references[r].source_document).empty()) {
        add_diag("MissingReferenceSourceDocument", ReIssueSeverity::Invalid, "2-8.7",
                 subj + ".ref[" + std::to_string(r) + "]",
                 "Reference requires a non-empty source_document");
      }
    }

    if (item.item_status == ReItemStatus::Superseded) {
      if (item.superseded_by_ids.empty()) {
        add_diag("InvalidSupersessionReference", ReIssueSeverity::Invalid, "2-5.7.3", subj,
                 "Superseded item requires at least one superseded_by_ids target");
      } else {
        for (int tid : item.superseded_by_ids) {
          if (tid == item.item_identifier || all_item_ids.find(tid) == all_item_ids.end()) {
            add_diag("InvalidSupersessionReference", ReIssueSeverity::Invalid, "2-5.7.3", subj,
                     "Superseded item references invalid or self target " + std::to_string(tid));
          }
        }
      }
    }

    if (item.management_info.empty()) {
      add_diag("MissingManagementInfo", ReIssueSeverity::Invalid, "2-8.3", subj,
               "RegisterItem requires at least one S100_RE_ManagementInfo record");
      continue;
    }

    for (std::size_t m = 0; m < item.management_info.size(); ++m) {
      ++rep.management_record_count;
      const auto& mi = item.management_info[m];
      const std::string msubj = subj + ".mgmt[" + std::to_string(m) + "]";

      if (trim(mi.submitting_organisation).empty() ||
          trim(mi.proposed_change).empty() ||
          trim(mi.justification).empty() ||
          trim(mi.date_proposed).empty() ||
          trim(mi.date_amended).empty()) {
        add_diag("InvalidManagementField", ReIssueSeverity::Invalid, "2-8.8", msubj,
                 "ManagementInfo requires submitting_organisation, proposed_change, justification, date_proposed, and date_amended");
      }

      if (!spec.submitting_organizations.empty() && !trim(mi.submitting_organisation).empty()) {
        if (qualified_orgs.find(trim(mi.submitting_organisation)) == qualified_orgs.end()) {
          add_diag("UnqualifiedSubmittingOrg", ReIssueSeverity::Invalid, "2-5.6.1", msubj,
                   "Submitting organisation '" + mi.submitting_organisation +
                       "' is not a qualified submitting organization");
        }
      }

      const bool dp_ok = !trim(mi.date_proposed).empty() && is_valid_iso_date(mi.date_proposed);
      const bool da_ok = !trim(mi.date_amended).empty() && is_valid_iso_date(mi.date_amended);
      if (!trim(mi.date_proposed).empty() && !dp_ok) {
        add_diag("InvalidDate", ReIssueSeverity::Invalid, "2-8.8", msubj,
                 "Invalid date_proposed '" + mi.date_proposed + "'");
      }
      if (!trim(mi.date_amended).empty() && !da_ok) {
        add_diag("InvalidDate", ReIssueSeverity::Invalid, "2-8.8", msubj,
                 "Invalid date_amended '" + mi.date_amended + "'");
      }
      if (dp_ok && da_ok && trim(mi.date_amended) < trim(mi.date_proposed)) {
        add_diag("InvalidDateOrder", ReIssueSeverity::Invalid, "2-8.8", msubj,
                 "date_amended precedes date_proposed");
      }

      if (!mi.within_item_class || !mi.within_register_scope || mi.duplicate_proposal) {
        add_diag("IllegitimateProposal", ReIssueSeverity::Invalid, "2-6.1", msubj,
                 "Proposal failed §2-6.1 legitimacy checks");
      }

      if (mi.proposal_type == ReProposalType::Clarification && !mi.modified_fields.empty()) {
        for (const auto& f : mi.modified_fields) {
          const std::string fl = to_lower_ascii(trim(f));
          if (fl != "definition" && fl != "otherreferences" &&
              fl != "other_references" && fl != "remarks") {
            add_diag("InvalidClarificationScope", ReIssueSeverity::Invalid, "2-5.7.2", msubj,
                     "Clarification may not modify substantive field '" + f + "'");
          }
        }
      }

      if (mi.proposal_status == ReProposalStatus::Accepted ||
          mi.proposal_status == ReProposalStatus::AppealAccepted) {
        if (trim(mi.date_accepted).empty()) {
          add_diag("MissingDateAccepted", ReIssueSeverity::Invalid, "2-7.1", msubj,
                   "Accepted proposal requires date_accepted");
        } else if (!is_valid_iso_date(mi.date_accepted)) {
          add_diag("InvalidDate", ReIssueSeverity::Invalid, "2-7.1", msubj,
                   "Invalid date_accepted '" + mi.date_accepted + "'");
        } else if (dp_ok && trim(mi.date_accepted) < trim(mi.date_proposed)) {
          add_diag("InvalidDateOrder", ReIssueSeverity::Invalid, "2-7.1", msubj,
                   "date_accepted precedes date_proposed");
        }
      }

      if (is_appeal_status(mi.proposal_status)) {
        if (trim(mi.appeal_situation).empty() ||
            trim(mi.appeal_justification).empty() ||
            trim(mi.appeal_impact).empty()) {
          add_diag("IncompleteAppeal", ReIssueSeverity::Invalid, "2-7.1.2", msubj,
                   "Appeal requires appeal_situation, appeal_justification, and appeal_impact");
        }
      }

      if (mi.has_coordination_days && mi.coordination_days > 14) {
        add_diag("CoordinationDeadlineExceeded", ReIssueSeverity::Warning, "2-6", msubj,
                 "Cross-Register Manager coordination exceeded 14 days (" +
                     std::to_string(mi.coordination_days) + ")");
      }
    }

    // §2-7.1 Status consistency against latest management record
    const auto& last_mi = item.management_info.back();
    if (last_mi.proposal_type == ReProposalType::Addition) {
      if (last_mi.proposal_status == ReProposalStatus::Accepted &&
          (item.item_status == ReItemStatus::NotValid ||
           item.item_status == ReItemStatus::Processing)) {
        add_diag("StatusConsistencyViolation", ReIssueSeverity::Invalid, "2-7.1", subj,
                 "Accepted Addition item cannot remain Processing or NotValid");
      }
      if (last_mi.proposal_status == ReProposalStatus::Rejected &&
          item.item_status == ReItemStatus::Valid) {
        add_diag("StatusConsistencyViolation", ReIssueSeverity::Invalid, "2-7.1", subj,
                 "Rejected Addition item cannot have item_status Valid");
      }
    }
  }

  // Deterministic verdict: Invalid > Warning > Valid
  if (rep.invalid_issue_count > 0) {
    rep.verdict = ReVerdict::Invalid;
  } else if (rep.warning_issue_count > 0) {
    rep.verdict = ReVerdict::Warning;
  } else {
    rep.verdict = ReVerdict::Valid;
  }
  return rep;
}

bool parse_register_management_ini(std::string_view text,
                                   ReRegisterSpec* out,
                                   std::string* error) {
  if (!out) {
    if (error) *error = "null output pointer";
    return false;
  }
  ReRegisterSpec spec;
  std::unordered_map<int, std::size_t> item_idx_by_id;

  auto get_or_add_item = [&](int id) -> std::size_t {
    auto it = item_idx_by_id.find(id);
    if (it != item_idx_by_id.end()) return it->second;
    const std::size_t idx = spec.items.size();
    item_idx_by_id[id] = idx;
    spec.items.push_back(ReRegisterItem{});
    spec.items.back().item_identifier = id;
    return idx;
  };

  std::string sec_kind;
  std::size_t active_idx = 0;
  std::size_t active_sub_idx = 0;
  bool seen_any_section = false;

  std::size_t pos = 0;
  std::size_t line_no = 0;
  while (pos <= text.size()) {
    const std::size_t nl = text.find('\n', pos);
    std::string line = trim(nl == std::string_view::npos
                                ? text.substr(pos)
                                : text.substr(pos, nl - pos));
    ++line_no;
    pos = (nl == std::string_view::npos) ? (text.size() + 1) : (nl + 1);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      const std::string section = trim(line.substr(1, line.size() - 2));
      seen_any_section = true;
      sec_kind.clear();

      if (section == "register") {
        sec_kind = "register";
      } else if (section.rfind("submitting_org.", 0) == 0 && section.size() > 15) {
        sec_kind = "submitting_org";
        active_idx = spec.submitting_organizations.size();
        spec.submitting_organizations.push_back(ReSubmittingOrganization{});
        spec.submitting_organizations.back().org_id = section.substr(15);
      } else if (section.rfind("item.", 0) == 0 && section.size() > 5) {
        int id = 0;
        if (!parse_int(section.substr(5), &id)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid item id in '[" + section + "]'";
          return false;
        }
        sec_kind = "item";
        active_idx = spec.items.size();
        spec.items.push_back(ReRegisterItem{});
        spec.items.back().item_identifier = id;
        item_idx_by_id[id] = active_idx;
      } else if (section.rfind("management.", 0) == 0 && section.size() > 11) {
        const std::string rest = section.substr(11);
        const std::size_t dot = rest.find('.');
        int id = 0;
        if (dot == std::string::npos || dot == 0 || dot + 1 >= rest.size() ||
            !parse_int(rest.substr(0, dot), &id)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid management section '[" + section + "]'";
          return false;
        }
        sec_kind = "management";
        active_idx = get_or_add_item(id);
        active_sub_idx = spec.items[active_idx].management_info.size();
        spec.items[active_idx].management_info.push_back(ReManagementInfo{});
      } else if (section.rfind("reference.", 0) == 0 && section.size() > 10) {
        const std::string rest = section.substr(10);
        const std::size_t dot = rest.find('.');
        int id = 0;
        if (dot == std::string::npos || dot == 0 || dot + 1 >= rest.size() ||
            !parse_int(rest.substr(0, dot), &id)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid reference section '[" + section + "]'";
          return false;
        }
        sec_kind = "reference";
        active_idx = get_or_add_item(id);
        active_sub_idx = spec.items[active_idx].references.size();
        spec.items[active_idx].references.push_back(ReReference{});
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown section '[" + section + "]'";
        return false;
      }
      continue;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos || sec_kind.empty()) {
      if (error) *error = "line " + std::to_string(line_no) + ": expected key=value inside a valid section";
      return false;
    }
    const std::string key = to_lower_ascii(trim(line.substr(0, eq)));
    const std::string val = trim(line.substr(eq + 1));

    if (sec_kind == "register") {
      if (key == "name") spec.name = val;
      else if (key == "kind") {
        if (!parse_register_kind(val, &spec.kind)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid register kind '" + val + "'";
          return false;
        }
      } else if (key == "language" || key == "operating_language") spec.operating_language.language = val;
      else if (key == "country") spec.operating_language.country = val;
      else if (key == "character_encoding") spec.operating_language.character_encoding = val;
      else if (key == "content_summary") spec.content_summary = val;
      else if (key == "uri") spec.uri = val;
      else if (key == "date_of_last_change") spec.date_of_last_change = val;
      else if (key == "periodic_report_months") {
        if (!parse_int(val, &spec.periodic_report_months)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid periodic_report_months";
          return false;
        }
        spec.has_periodic_report_months = true;
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown register key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "submitting_org") {
      auto& org = spec.submitting_organizations[active_idx];
      if (key == "org_id") org.org_id = val;
      else if (key == "name") org.name = val;
      else if (key == "representative_name") org.representative_name = val;
      else if (key == "representative_contact") org.representative_contact = val;
      else if (key == "qualified") {
        if (!parse_bool(val, &org.qualified)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid bool for qualified";
          return false;
        }
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown submitting_org key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "item") {
      auto& it = spec.items[active_idx];
      if (key == "item_identifier") {
        if (!parse_int(val, &it.item_identifier)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid item_identifier";
          return false;
        }
      } else if (key == "name") it.name = val;
      else if (key == "definition") it.definition = val;
      else if (key == "remarks") it.remarks = val;
      else if (key == "item_status") {
        if (!parse_item_status(val, &it.item_status)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid item_status '" + val + "'";
          return false;
        }
      } else if (key == "aliases") it.aliases = split_list(val);
      else if (key == "camel_case") it.camel_case = val;
      else if (key == "is_concept") {
        if (!parse_bool(val, &it.is_concept)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid bool for is_concept";
          return false;
        }
      } else if (key == "definition_source") it.definition_source = val;
      else if (key == "reference_text") it.reference_text = val;
      else if (key == "reference_source_id") {
        it.reference_source.present = true;
        it.reference_source.reference_identifier = val;
      } else if (key == "reference_source_document") {
        it.reference_source.present = true;
        it.reference_source.source_document = val;
      } else if (key == "reference_source_similarity") {
        it.reference_source.present = true;
        if (!parse_similarity(val, &it.reference_source.similarity)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid similarity '" + val + "'";
          return false;
        }
      } else if (key == "superseded_by_ids") {
        it.superseded_by_ids.clear();
        for (const auto& tok : split_list(val)) {
          int sid = 0;
          if (!parse_int(tok, &sid)) {
            if (error) *error = "line " + std::to_string(line_no) + ": invalid superseded_by_ids entry '" + tok + "'";
            return false;
          }
          it.superseded_by_ids.push_back(sid);
        }
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown item key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "management") {
      auto& mi = spec.items[active_idx].management_info[active_sub_idx];
      if (key == "proposal_type") {
        if (!parse_proposal_type(val, &mi.proposal_type)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid proposal_type '" + val + "'";
          return false;
        }
      } else if (key == "submitting_organisation" || key == "submitting_organization") {
        mi.submitting_organisation = val;
      } else if (key == "proposed_change") mi.proposed_change = val;
      else if (key == "justification") mi.justification = val;
      else if (key == "date_proposed") mi.date_proposed = val;
      else if (key == "date_amended") mi.date_amended = val;
      else if (key == "date_accepted") mi.date_accepted = val;
      else if (key == "proposal_status") {
        if (!parse_proposal_status(val, &mi.proposal_status)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid proposal_status '" + val + "'";
          return false;
        }
      } else if (key == "control_body_notes") mi.control_body_notes = split_list(val);
      else if (key == "modified_fields") mi.modified_fields = split_list(val);
      else if (key == "within_item_class") {
        if (!parse_bool(val, &mi.within_item_class)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid bool for within_item_class";
          return false;
        }
      } else if (key == "within_register_scope") {
        if (!parse_bool(val, &mi.within_register_scope)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid bool for within_register_scope";
          return false;
        }
      } else if (key == "duplicate_proposal") {
        if (!parse_bool(val, &mi.duplicate_proposal)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid bool for duplicate_proposal";
          return false;
        }
      } else if (key == "coordination_days") {
        if (!parse_int(val, &mi.coordination_days)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid coordination_days";
          return false;
        }
        mi.has_coordination_days = true;
      } else if (key == "appeal_situation") mi.appeal_situation = val;
      else if (key == "appeal_justification") mi.appeal_justification = val;
      else if (key == "appeal_impact") mi.appeal_impact = val;
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown management key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "reference") {
      auto& ref = spec.items[active_idx].references[active_sub_idx];
      if (key == "reference_identifier") ref.reference_identifier = val;
      else if (key == "source_document") ref.source_document = val;
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown reference key '" + key + "'";
        return false;
      }
    }
  }

  if (!seen_any_section) {
    if (error) *error = "empty register management INI";
    return false;
  }

  *out = std::move(spec);
  return true;
}

bool load_register_management_file(const std::filesystem::path& path,
                                   ReRegisterSpec* out,
                                   std::string* error) {
  std::ifstream in(path, std::ios::in | std::ios::binary);
  if (!in.is_open()) {
    if (error) *error = "cannot open file: " + path.string();
    return false;
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  return parse_register_management_ini(ss.str(), out, error);
}

std::string format_register_management_text(const RegisterManagementReport& report) {
  std::ostringstream out;
  out << "S-100 Part 2 Register Management Report\n";
  out << "verdict=" << verdict_str(report.verdict) << "\n";
  out << "register_name=" << report.register_name << "\n";
  out << "register_kind=" << register_kind_str(report.register_kind) << "\n";
  out << "date_of_last_change=" << report.date_of_last_change << "\n";
  out << "submitting_orgs=" << report.submitting_org_count << "\n";
  out << "items=" << report.item_count << "\n";
  out << "status_breakdown=valid:" << report.valid_item_count
      << ",processing:" << report.processing_item_count
      << ",superseded:" << report.superseded_item_count
      << ",retired:" << report.retired_item_count
      << ",clarified:" << report.clarified_item_count
      << ",not_valid:" << report.not_valid_item_count << "\n";
  out << "management_records=" << report.management_record_count << "\n";
  out << "invalid_issues=" << report.invalid_issue_count << "\n";
  out << "warning_issues=" << report.warning_issue_count << "\n";
  for (const auto& d : report.diagnostics) {
    out << "diagnostic=" << severity_str(d.severity)
        << "|" << d.clause << "|" << d.code
        << "|" << d.subject << "|" << d.detail << "\n";
  }
  return out.str();
}

} // namespace s100
