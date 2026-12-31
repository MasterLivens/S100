#include "s100/catalogue_loading_audit.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <set>
#include <sstream>

namespace s100 {
namespace {

std::string trim_copy(std::string_view sv) {
  std::size_t start = 0;
  while (start < sv.size() && std::isspace(static_cast<unsigned char>(sv[start]))) {
    ++start;
  }
  std::size_t end = sv.size();
  while (end > start && std::isspace(static_cast<unsigned char>(sv[end - 1]))) {
    --end;
  }
  return std::string(sv.substr(start, end - start));
}

std::string to_lower_copy(std::string_view sv) {
  std::string out(sv);
  std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return out;
}

bool parse_bool_value(std::string_view sv, bool& out) {
  const std::string v = to_lower_copy(trim_copy(sv));
  if (v == "true" || v == "1" || v == "yes" || v == "on") {
    out = true;
    return true;
  }
  if (v == "false" || v == "0" || v == "no" || v == "off") {
    out = false;
    return true;
  }
  return false;
}

bool parse_catalogue_kind(std::string_view sv, ClaCatalogueKind& out) {
  const std::string v = to_lower_copy(trim_copy(sv));
  if (v == "fc" || v == "feature" || v == "featurecatalogue" || v == "feature_catalogue") {
    out = ClaCatalogueKind::FeatureCatalogue;
    return true;
  }
  if (v == "pc" || v == "portrayal" || v == "portrayalcatalogue" || v == "portrayal_catalogue") {
    out = ClaCatalogueKind::PortrayalCatalogue;
    return true;
  }
  return false;
}

bool parse_reject_reason(std::string_view sv, ClaRejectReason& out) {
  const std::string v = to_lower_copy(trim_copy(sv));
  if (v == "invalidfc" || v == "invalid_fc") {
    out = ClaRejectReason::InvalidFc;
    return true;
  }
  if (v == "invalidpc" || v == "invalid_pc") {
    out = ClaRejectReason::InvalidPc;
    return true;
  }
  if (v == "outofsequence" || v == "out_of_sequence") {
    out = ClaRejectReason::OutOfSequence;
    return true;
  }
  return false;
}

bool is_valid_iso_date(std::string_view s) {
  if (s.size() != 10) return false;
  if (s[4] != '-' || s[7] != '-') return false;
  for (std::size_t i = 0; i < 10; ++i) {
    if (i == 4 || i == 7) continue;
    if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
  }
  const int year = std::stoi(std::string(s.substr(0, 4)));
  const int month = std::stoi(std::string(s.substr(5, 2)));
  const int day = std::stoi(std::string(s.substr(8, 2)));
  if (year < 1900 || year > 2999) return false;
  if (month < 1 || month > 12) return false;
  static constexpr int kDaysInMonth[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  int max_day = kDaysInMonth[month - 1];
  const bool leap = (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0));
  if (month == 2 && leap) max_day = 29;
  return day >= 1 && day <= max_day;
}

void add_issue(CatalogueLoadingAuditReport& report,
               ClaIssueSeverity severity,
               std::string code,
               std::string subject,
               std::string message) {
  if (severity == ClaIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
  report.issues.push_back(ClaValidationIssue{
      severity, std::move(code), std::move(subject), std::move(message)});
}

} // namespace

const char* cla_verdict_name(ClaVerdict v) {
  switch (v) {
    case ClaVerdict::Valid: return "Valid";
    case ClaVerdict::Warning: return "Warning";
    case ClaVerdict::Invalid: return "Invalid";
  }
  return "Unknown";
}

const char* cla_catalogue_kind_name(ClaCatalogueKind k) {
  switch (k) {
    case ClaCatalogueKind::FeatureCatalogue: return "FeatureCatalogue";
    case ClaCatalogueKind::PortrayalCatalogue: return "PortrayalCatalogue";
  }
  return "Unknown";
}

const char* cla_reject_reason_name(ClaRejectReason r) {
  switch (r) {
    case ClaRejectReason::InvalidFc: return "InvalidFc";
    case ClaRejectReason::InvalidPc: return "InvalidPc";
    case ClaRejectReason::OutOfSequence: return "OutOfSequence";
  }
  return "Unknown";
}

ClaScenario builtin_s164_catalogue_loading_scenario() {
  ClaScenario s;
  s.scenario_name = "IHO S-164 §2.1 Catalogue Loading Reference Suite";

  // §2.1.1 InitialCatalogues: S-101 FC & PC
  {
    ClaInitialCatalogueCheck c;
    c.check_id = "INIT-FC";
    c.product_id = "S-101";
    c.kind = ClaCatalogueKind::FeatureCatalogue;
    c.expected_version = "1.1.0";
    c.observed_version = "1.1.0";
    c.expected_issue_date = "2023-03-01";
    c.observed_issue_date = "2023-03-01";
    c.reported_at_startup = true;
    s.initial_checks.push_back(std::move(c));
  }
  {
    ClaInitialCatalogueCheck c;
    c.check_id = "INIT-PC";
    c.product_id = "S-101";
    c.kind = ClaCatalogueKind::PortrayalCatalogue;
    c.expected_version = "1.1.0";
    c.observed_version = "1.1.0";
    c.expected_issue_date = "2023-03-01";
    c.observed_issue_date = "2023-03-01";
    c.reported_at_startup = true;
    s.initial_checks.push_back(std::move(c));
  }

  // §2.1.2 InvalidCatalogues (FC), §2.1.3 InvalidPC, §2.1.4 OutOfSequenceCatalogues
  {
    ClaRejectedLoadCheck r;
    r.check_id = "REJ-FC";
    r.product_id = "S-101";
    r.kind = ClaCatalogueKind::FeatureCatalogue;
    r.reason = ClaRejectReason::InvalidFc;
    r.install_rejected = true;
    r.user_error_reported = true;
    r.existing_catalogue_preserved = true;
    s.rejected_checks.push_back(std::move(r));
  }
  {
    ClaRejectedLoadCheck r;
    r.check_id = "REJ-PC";
    r.product_id = "S-101";
    r.kind = ClaCatalogueKind::PortrayalCatalogue;
    r.reason = ClaRejectReason::InvalidPc;
    r.install_rejected = true;
    r.user_error_reported = true;
    r.existing_catalogue_preserved = true;
    s.rejected_checks.push_back(std::move(r));
  }
  {
    ClaRejectedLoadCheck r;
    r.check_id = "REJ-SEQ";
    r.product_id = "S-101";
    r.kind = ClaCatalogueKind::FeatureCatalogue;
    r.reason = ClaRejectReason::OutOfSequence;
    r.install_rejected = true;
    r.user_error_reported = true;
    r.existing_catalogue_preserved = true;
    s.rejected_checks.push_back(std::move(r));
  }

  // §2.1.5 UpdateCatalogues: S-101 upgrade to 2.0.0 with companion dataset loaded
  {
    ClaUpdateCoexistenceCheck u;
    u.check_id = "UPD-S101";
    u.product_id = "S-101";
    u.kind = ClaCatalogueKind::FeatureCatalogue;
    u.is_new_product = false;
    u.expected_active_version = "2.0.0";
    u.observed_active_version = "2.0.0";
    u.expected_effective_date = "2024-12-01";
    u.observed_effective_date = "2024-12-01";
    u.companion_dataset_loaded = true;
    u.existing_s101_unaffected = true;
    s.update_coexistence_checks.push_back(std::move(u));
  }

  // §2.1.6 NewCatalogues: S-102, S-104, S-111, S-124 coexisting with S-101
  const char* kNewProducts[4][3] = {
      {"NEW-S102", "S-102", "2.2.0"},
      {"NEW-S104", "S-104", "2.0.0"},
      {"NEW-S111", "S-111", "2.0.0"},
      {"NEW-S124", "S-124", "2.0.0"},
  };
  for (const auto& row : kNewProducts) {
    ClaUpdateCoexistenceCheck u;
    u.check_id = row[0];
    u.product_id = row[1];
    u.kind = ClaCatalogueKind::FeatureCatalogue;
    u.is_new_product = true;
    u.expected_active_version = row[2];
    u.observed_active_version = row[2];
    u.expected_effective_date = "2025-01-15";
    u.observed_effective_date = "2025-01-15";
    u.companion_dataset_loaded = true;
    u.existing_s101_unaffected = true;
    s.update_coexistence_checks.push_back(std::move(u));
  }

  return s;
}

CatalogueLoadingAuditReport evaluate_catalogue_loading_audit(const ClaScenario& scenario) {
  CatalogueLoadingAuditReport report;
  report.scenario_name =
      scenario.scenario_name.empty() ? "Unnamed Catalogue Loading Scenario" : scenario.scenario_name;
  report.initial_check_count = static_cast<int>(scenario.initial_checks.size());
  report.rejected_check_count = static_cast<int>(scenario.rejected_checks.size());
  report.update_coexistence_check_count = static_cast<int>(scenario.update_coexistence_checks.size());

  if (scenario.initial_checks.empty() && scenario.rejected_checks.empty() &&
      scenario.update_coexistence_checks.empty()) {
    add_issue(report, ClaIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario contains no initial_checks, rejected_checks, or update_coexistence_checks");
    report.verdict = ClaVerdict::Invalid;
    return report;
  }

  std::set<std::string> seen_ids;

  // 1. Initial catalogue checks (§2.1.1)
  for (std::size_t i = 0; i < scenario.initial_checks.size(); ++i) {
    const auto& c = scenario.initial_checks[i];
    const std::string id = trim_copy(c.check_id);
    const std::string subj = id.empty() ? ("initial[" + std::to_string(i) + "]") : id;

    if (id.empty()) {
      add_issue(report, ClaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Initial check_id must not be empty");
    } else if (!seen_ids.insert(id).second) {
      add_issue(report, ClaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + id + "'");
    }
    if (trim_copy(c.product_id).empty()) {
      add_issue(report, ClaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Initial product_id must not be empty");
    }

    const std::string exp_date = trim_copy(c.expected_issue_date);
    const std::string obs_date = trim_copy(c.observed_issue_date);
    bool dates_ok = true;
    if (!is_valid_iso_date(exp_date)) {
      add_issue(report, ClaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Invalid expected_issue_date '" + exp_date + "' (expected YYYY-MM-DD)");
      dates_ok = false;
    }
    if (!is_valid_iso_date(obs_date)) {
      add_issue(report, ClaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Invalid observed_issue_date '" + obs_date + "' (expected YYYY-MM-DD)");
      dates_ok = false;
    }

    if (!c.reported_at_startup || trim_copy(c.expected_version).empty() ||
        trim_copy(c.observed_version) != trim_copy(c.expected_version) ||
        (dates_ok && obs_date != exp_date)) {
      add_issue(report, ClaIssueSeverity::Invalid, "InitialCatalogueBaselineViolation", subj,
                "Initial catalogue '" + c.product_id + "' failed startup reporting, version, or issue date check");
    }
  }

  // 2. Rejected load checks (§2.1.2–§2.1.4)
  for (std::size_t i = 0; i < scenario.rejected_checks.size(); ++i) {
    const auto& r = scenario.rejected_checks[i];
    const std::string id = trim_copy(r.check_id);
    const std::string subj = id.empty() ? ("rejected[" + std::to_string(i) + "]") : id;

    if (id.empty()) {
      add_issue(report, ClaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Rejected check_id must not be empty");
    } else if (!seen_ids.insert(id).second) {
      add_issue(report, ClaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + id + "'");
    }
    if (trim_copy(r.product_id).empty()) {
      add_issue(report, ClaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Rejected product_id must not be empty");
    }

    if (!r.install_rejected || !r.user_error_reported || !r.existing_catalogue_preserved) {
      add_issue(report, ClaIssueSeverity::Invalid, "InvalidOrOutOfSeqNotRejected", subj,
                "Invalid/out-of-sequence catalogue '" + r.product_id + "' (" +
                    cla_reject_reason_name(r.reason) + ") must be rejected with error and zero corruption");
    } else {
      ++report.rejected_preserved_count;
      add_issue(report, ClaIssueSeverity::Warning, "InvalidOrOutOfSeqCatalogueRejected", subj,
                "Rejected " + std::string(cla_reject_reason_name(r.reason)) + " for '" +
                    r.product_id + "' with existing catalogue preserved");
    }
  }

  // 3. Update & new-product coexistence checks (§2.1.5–§2.1.6)
  for (std::size_t i = 0; i < scenario.update_coexistence_checks.size(); ++i) {
    const auto& u = scenario.update_coexistence_checks[i];
    const std::string id = trim_copy(u.check_id);
    const std::string subj = id.empty() ? ("update_coexistence[" + std::to_string(i) + "]") : id;

    if (id.empty()) {
      add_issue(report, ClaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Update/coexistence check_id must not be empty");
    } else if (!seen_ids.insert(id).second) {
      add_issue(report, ClaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + id + "'");
    }
    if (trim_copy(u.product_id).empty()) {
      add_issue(report, ClaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Update/coexistence product_id must not be empty");
    }

    const std::string exp_date = trim_copy(u.expected_effective_date);
    const std::string obs_date = trim_copy(u.observed_effective_date);
    bool dates_ok = true;
    if (!is_valid_iso_date(exp_date)) {
      add_issue(report, ClaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Invalid expected_effective_date '" + exp_date + "' (expected YYYY-MM-DD)");
      dates_ok = false;
    }
    if (!is_valid_iso_date(obs_date)) {
      add_issue(report, ClaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Invalid observed_effective_date '" + obs_date + "' (expected YYYY-MM-DD)");
      dates_ok = false;
    }

    const bool version_mismatch =
        trim_copy(u.expected_active_version).empty() ||
        trim_copy(u.observed_active_version) != trim_copy(u.expected_active_version);
    const bool date_mismatch = dates_ok && (obs_date != exp_date);

    if (!u.is_new_product) {
      if (version_mismatch || date_mismatch || !u.companion_dataset_loaded) {
        add_issue(report, ClaIssueSeverity::Invalid, "CatalogueUpgradeViolation", subj,
                  "Catalogue upgrade for '" + u.product_id +
                      "' failed active version, effective date, or companion dataset load check");
      } else if (dates_ok) {
        ++report.upgraded_catalogue_count;
        add_issue(report, ClaIssueSeverity::Warning, "CatalogueUpgradedAndDataLoaded", subj,
                  "Upgraded '" + u.product_id + "' to v" + u.observed_active_version +
                      " and loaded companion dataset");
      }
    } else {
      if (version_mismatch || date_mismatch || !u.existing_s101_unaffected) {
        add_issue(report, ClaIssueSeverity::Invalid, "NewProductCoexistenceViolation", subj,
                  "New product catalogue '" + u.product_id +
                      "' failed version/date match or disrupted existing S-101 catalogue");
      } else if (dates_ok) {
        ++report.new_product_coexisting_count;
        add_issue(report, ClaIssueSeverity::Warning, "NewProductCatalogueCoexisting", subj,
                  "New product '" + u.product_id + "' v" + u.observed_active_version +
                      " coexisting alongside S-101");
      }
    }
  }

  if (report.invalid_count > 0) {
    report.verdict = ClaVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = ClaVerdict::Warning;
  } else {
    report.verdict = ClaVerdict::Valid;
  }

  return report;
}

bool parse_catalogue_loading_audit_ini(std::string_view text, ClaScenario& out, std::string& error) {
  out = ClaScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class SectionKind { None, Scenario, Initial, Rejected, UpdateCoexistence };
  SectionKind current = SectionKind::None;
  ClaInitialCatalogueCheck cur_init;
  ClaRejectedLoadCheck cur_rej;
  ClaUpdateCoexistenceCheck cur_upd;

  auto flush_section = [&]() {
    if (current == SectionKind::Initial) {
      out.initial_checks.push_back(cur_init);
      cur_init = ClaInitialCatalogueCheck{};
    } else if (current == SectionKind::Rejected) {
      out.rejected_checks.push_back(cur_rej);
      cur_rej = ClaRejectedLoadCheck{};
    } else if (current == SectionKind::UpdateCoexistence) {
      out.update_coexistence_checks.push_back(cur_upd);
      cur_upd = ClaUpdateCoexistenceCheck{};
    }
  };

  std::size_t pos = 0;
  int line_no = 0;
  while (pos <= text.size()) {
    std::size_t nl = text.find('\n', pos);
    std::string_view raw_line =
        (nl == std::string_view::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
    if (!raw_line.empty() && raw_line.back() == '\r') {
      raw_line.remove_suffix(1);
    }
    ++line_no;

    const std::string line = trim_copy(raw_line);
    if (!line.empty() && line[0] != '#' && line[0] != ';') {
      if (line.front() == '[' && line.back() == ']') {
        flush_section();
        const std::string sec = to_lower_copy(trim_copy(line.substr(1, line.size() - 2)));
        if (sec == "scenario") {
          current = SectionKind::Scenario;
        } else if (sec == "initial") {
          current = SectionKind::Initial;
          cur_init = ClaInitialCatalogueCheck{};
        } else if (sec == "rejected") {
          current = SectionKind::Rejected;
          cur_rej = ClaRejectedLoadCheck{};
        } else if (sec == "update_coexistence") {
          current = SectionKind::UpdateCoexistence;
          cur_upd = ClaUpdateCoexistenceCheck{};
        } else {
          error = "Line " + std::to_string(line_no) + ": unknown section '[" + sec + "]'";
          return false;
        }
      } else {
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) {
          error = "Line " + std::to_string(line_no) + ": expected key=value";
          return false;
        }
        const std::string key = to_lower_copy(trim_copy(line.substr(0, eq)));
        const std::string val = trim_copy(line.substr(eq + 1));

        if (current == SectionKind::None) {
          error = "Line " + std::to_string(line_no) + ": key '" + key + "' outside any section";
          return false;
        } else if (current == SectionKind::Scenario) {
          if (key == "name" || key == "scenario_name") {
            out.scenario_name = val;
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'";
            return false;
          }
        } else if (current == SectionKind::Initial) {
          if (key == "check_id") {
            cur_init.check_id = val;
          } else if (key == "product_id") {
            cur_init.product_id = val;
          } else if (key == "kind") {
            if (!parse_catalogue_kind(val, cur_init.kind)) {
              error = "Line " + std::to_string(line_no) + ": invalid catalogue kind '" + val + "'";
              return false;
            }
          } else if (key == "expected_version") {
            cur_init.expected_version = val;
          } else if (key == "observed_version") {
            cur_init.observed_version = val;
          } else if (key == "expected_issue_date") {
            if (!is_valid_iso_date(val)) {
              error = "Line " + std::to_string(line_no) + ": invalid ISO date '" + val + "'";
              return false;
            }
            cur_init.expected_issue_date = val;
          } else if (key == "observed_issue_date") {
            if (!is_valid_iso_date(val)) {
              error = "Line " + std::to_string(line_no) + ": invalid ISO date '" + val + "'";
              return false;
            }
            cur_init.observed_issue_date = val;
          } else if (key == "reported_at_startup") {
            if (!parse_bool_value(val, cur_init.reported_at_startup)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [initial] key '" + key + "'";
            return false;
          }
        } else if (current == SectionKind::Rejected) {
          if (key == "check_id") {
            cur_rej.check_id = val;
          } else if (key == "product_id") {
            cur_rej.product_id = val;
          } else if (key == "kind") {
            if (!parse_catalogue_kind(val, cur_rej.kind)) {
              error = "Line " + std::to_string(line_no) + ": invalid catalogue kind '" + val + "'";
              return false;
            }
          } else if (key == "reason") {
            if (!parse_reject_reason(val, cur_rej.reason)) {
              error = "Line " + std::to_string(line_no) + ": invalid reject reason '" + val + "'";
              return false;
            }
          } else if (key == "install_rejected") {
            if (!parse_bool_value(val, cur_rej.install_rejected)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "user_error_reported") {
            if (!parse_bool_value(val, cur_rej.user_error_reported)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "existing_catalogue_preserved") {
            if (!parse_bool_value(val, cur_rej.existing_catalogue_preserved)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [rejected] key '" + key + "'";
            return false;
          }
        } else if (current == SectionKind::UpdateCoexistence) {
          if (key == "check_id") {
            cur_upd.check_id = val;
          } else if (key == "product_id") {
            cur_upd.product_id = val;
          } else if (key == "kind") {
            if (!parse_catalogue_kind(val, cur_upd.kind)) {
              error = "Line " + std::to_string(line_no) + ": invalid catalogue kind '" + val + "'";
              return false;
            }
          } else if (key == "is_new_product") {
            if (!parse_bool_value(val, cur_upd.is_new_product)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "expected_active_version") {
            cur_upd.expected_active_version = val;
          } else if (key == "observed_active_version") {
            cur_upd.observed_active_version = val;
          } else if (key == "expected_effective_date") {
            if (!is_valid_iso_date(val)) {
              error = "Line " + std::to_string(line_no) + ": invalid ISO date '" + val + "'";
              return false;
            }
            cur_upd.expected_effective_date = val;
          } else if (key == "observed_effective_date") {
            if (!is_valid_iso_date(val)) {
              error = "Line " + std::to_string(line_no) + ": invalid ISO date '" + val + "'";
              return false;
            }
            cur_upd.observed_effective_date = val;
          } else if (key == "companion_dataset_loaded") {
            if (!parse_bool_value(val, cur_upd.companion_dataset_loaded)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "existing_s101_unaffected") {
            if (!parse_bool_value(val, cur_upd.existing_s101_unaffected)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [update_coexistence] key '" + key + "'";
            return false;
          }
        }
      }
    }

    if (nl == std::string_view::npos) break;
    pos = nl + 1;
  }

  flush_section();
  return true;
}

bool load_catalogue_loading_audit_file(const std::string& path, ClaScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    error = "Failed to open catalogue loading audit file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_catalogue_loading_audit_ini(oss.str(), out, error);
}

std::string format_catalogue_loading_audit_summary(const CatalogueLoadingAuditReport& report) {
  std::ostringstream oss;
  oss << "Catalogue Loading Audit (IHO S-164 §2.1)\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << cla_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Checks: initial=" << report.initial_check_count
      << ", rejected=" << report.rejected_check_count
      << ", update_coexistence=" << report.update_coexistence_check_count
      << ", rejected_preserved=" << report.rejected_preserved_count
      << ", upgraded=" << report.upgraded_catalogue_count
      << ", new_coexisting=" << report.new_product_coexisting_count << "\n";
  for (const auto& iss : report.issues) {
    oss << "  [" << (iss.severity == ClaIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
        << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
  }
  return oss.str();
}

} // namespace s100
