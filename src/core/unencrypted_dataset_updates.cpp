#include "s100/unencrypted_dataset_updates.hpp"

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

bool parse_int_value(std::string_view sv, int& out) {
  const std::string s = trim_copy(sv);
  if (s.empty()) return false;
  std::size_t idx = 0;
  if (s[0] == '-' || s[0] == '+') {
    if (s.size() == 1) return false;
    idx = 1;
  }
  for (; idx < s.size(); ++idx) {
    if (!std::isdigit(static_cast<unsigned char>(s[idx]))) return false;
  }
  try {
    long long v = std::stoll(s);
    if (v < -1000000000LL || v > 1000000000LL) return false;
    out = static_cast<int>(v);
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_load_action(std::string_view sv, UduLoadAction& out) {
  const std::string v = to_lower_copy(trim_copy(sv));
  if (v == "initialpowerup" || v == "initial_powerup" || v == "initial_power_up") {
    out = UduLoadAction::InitialPowerUp;
    return true;
  }
  if (v == "sysdbmetadata" || v == "sysdb_metadata" || v == "powerup") {
    out = UduLoadAction::SysDbMetadata;
    return true;
  }
  if (v == "additionalcell" || v == "additional_cell") {
    out = UduLoadAction::AdditionalCell;
    return true;
  }
  if (v == "removecell" || v == "remove_cell") {
    out = UduLoadAction::RemoveCell;
    return true;
  }
  if (v == "corruptdata" || v == "corrupt_data") {
    out = UduLoadAction::CorruptData;
    return true;
  }
  return false;
}

bool parse_update_kind(std::string_view sv, UduUpdateKind& out) {
  const std::string v = to_lower_copy(trim_copy(sv));
  if (v == "corruptupdate" || v == "corrupt_update") {
    out = UduUpdateKind::CorruptUpdate;
    return true;
  }
  if (v == "sequential" || v == "sequentialupdate" || v == "sequential_update") {
    out = UduUpdateKind::Sequential;
    return true;
  }
  if (v == "invalidsequence" || v == "invalid_sequence") {
    out = UduUpdateKind::InvalidSequence;
    return true;
  }
  if (v == "neweredition" || v == "newer_edition") {
    out = UduUpdateKind::NewerEdition;
    return true;
  }
  if (v == "olderedition" || v == "older_edition") {
    out = UduUpdateKind::OlderEdition;
    return true;
  }
  if (v == "reissue" || v == "re_issue") {
    out = UduUpdateKind::ReIssue;
    return true;
  }
  return false;
}

void add_issue(UnencryptedDatasetUpdatesReport& report,
               UduIssueSeverity severity,
               std::string code,
               std::string subject,
               std::string message) {
  if (severity == UduIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
  report.issues.push_back(UduValidationIssue{
      severity, std::move(code), std::move(subject), std::move(message)});
}

} // namespace

const char* udu_verdict_name(UduVerdict v) {
  switch (v) {
    case UduVerdict::Valid: return "Valid";
    case UduVerdict::Warning: return "Warning";
    case UduVerdict::Invalid: return "Invalid";
  }
  return "Unknown";
}

const char* udu_load_action_name(UduLoadAction a) {
  switch (a) {
    case UduLoadAction::InitialPowerUp: return "InitialPowerUp";
    case UduLoadAction::SysDbMetadata: return "SysDbMetadata";
    case UduLoadAction::AdditionalCell: return "AdditionalCell";
    case UduLoadAction::RemoveCell: return "RemoveCell";
    case UduLoadAction::CorruptData: return "CorruptData";
  }
  return "Unknown";
}

const char* udu_update_kind_name(UduUpdateKind k) {
  switch (k) {
    case UduUpdateKind::CorruptUpdate: return "CorruptUpdate";
    case UduUpdateKind::Sequential: return "Sequential";
    case UduUpdateKind::InvalidSequence: return "InvalidSequence";
    case UduUpdateKind::NewerEdition: return "NewerEdition";
    case UduUpdateKind::OlderEdition: return "OlderEdition";
    case UduUpdateKind::ReIssue: return "ReIssue";
  }
  return "Unknown";
}

UduScenario builtin_s164_unencrypted_dataset_updates_scenario() {
  UduScenario s;
  s.scenario_name = "IHO S-164 §2.2–§2.3 Unencrypted Dataset & Updates Suite";

  // §2.2.1 InitialPowerUp
  {
    UduDatasetLoadCheck c;
    c.check_id = "LD-PWR";
    c.dataset_id = "101AA00X0001.000";
    c.product_id = "S-101";
    c.action = UduLoadAction::InitialPowerUp;
    c.powerup_config_ready = true;
    s.load_checks.push_back(std::move(c));
  }

  // §2.2.2 PowerUp multi-product SysDB metadata (S-101, S-102, S-104, S-111, S-124, S-129)
  struct ProdRow { const char* id; const char* ds; const char* prod; };
  const ProdRow kProds[] = {
      {"LD-S101", "101AA00X0001.000", "S-101"},
      {"LD-S102", "102AA00X0001.h5", "S-102"},
      {"LD-S104", "104AA00X0001.h5", "S-104"},
      {"LD-S111", "111AA00X0001.h5", "S-111"},
      {"LD-S124", "124AA00X01NE.gml", "S-124"},
      {"LD-S129", "129AA00X0001.gml", "S-129"},
  };
  for (const auto& pr : kProds) {
    UduDatasetLoadCheck c;
    c.check_id = pr.id;
    c.dataset_id = pr.ds;
    c.product_id = pr.prod;
    c.action = UduLoadAction::SysDbMetadata;
    c.expected_edtn = 1;
    c.observed_edtn = 1;
    c.expected_updn = 0;
    c.observed_updn = 0;
    c.expected_uadt = "2023-03-01";
    c.observed_uadt = "2023-03-01";
    c.expected_isdt = "2023-03-01";
    c.observed_isdt = "2023-03-01";
    s.load_checks.push_back(std::move(c));
  }

  // §2.2.3 AdditionalCell
  {
    UduDatasetLoadCheck c;
    c.check_id = "LD-ADD";
    c.dataset_id = "101AA00X0002.000";
    c.product_id = "S-101";
    c.action = UduLoadAction::AdditionalCell;
    c.coverage_synced = true;
    s.load_checks.push_back(std::move(c));
  }

  // §2.2.4 RemoveCell
  {
    UduDatasetLoadCheck c;
    c.check_id = "LD-REM";
    c.dataset_id = "101AA00X0001.000";
    c.product_id = "S-101";
    c.action = UduLoadAction::RemoveCell;
    c.coverage_synced = true;
    s.load_checks.push_back(std::move(c));
  }

  // §2.2.5 CorruptData
  {
    UduDatasetLoadCheck c;
    c.check_id = "LD-CORR";
    c.dataset_id = "101AA00X0099.000";
    c.product_id = "S-101";
    c.action = UduLoadAction::CorruptData;
    c.warning_shown = true;
    c.install_rejected = true;
    s.load_checks.push_back(std::move(c));
  }

  // §2.3.1 CorruptUpdate
  {
    UduAutoUpdateCheck u;
    u.check_id = "UP-CORR";
    u.dataset_id = "101AA00X01SW.001";
    u.kind = UduUpdateKind::CorruptUpdate;
    u.applied_count = 0;
    u.expected_applied_count = 0;
    u.rejected_count = 1;
    u.expected_rejected_count = 1;
    u.base_chart_preserved = true;
    u.warning_or_error_reported = true;
    s.update_checks.push_back(std::move(u));
  }

  // §2.3.2 SequentialUpdate (.001-.005)
  {
    UduAutoUpdateCheck u;
    u.check_id = "UP-SEQ";
    u.dataset_id = "101AA00X01NE.005";
    u.kind = UduUpdateKind::Sequential;
    u.applied_count = 5;
    u.expected_applied_count = 5;
    u.rejected_count = 0;
    u.expected_rejected_count = 0;
    u.summary_5_fields_complete = true;
    u.date_range_reviewable = true;
    s.update_checks.push_back(std::move(u));
  }

  // §2.3.3 InvalidSequence (apply 1-3, reject 4-5, permanent indicator active)
  {
    UduAutoUpdateCheck u;
    u.check_id = "UP-OOS";
    u.dataset_id = "101AA00X01SE.005";
    u.kind = UduUpdateKind::InvalidSequence;
    u.applied_count = 3;
    u.expected_applied_count = 3;
    u.rejected_count = 2;
    u.expected_rejected_count = 2;
    u.base_chart_preserved = true;
    u.permanent_not_up_to_date_shown = true;
    u.recovered_and_cleared = false;
    u.warning_or_error_reported = true;
    s.update_checks.push_back(std::move(u));
  }

  // §2.3.4 NewerEdition (rejected with permanent indicator, then recovered after Ed.2 loaded)
  {
    UduAutoUpdateCheck u;
    u.check_id = "UP-NEW-REC";
    u.dataset_id = "101AA00X01NW.001";
    u.kind = UduUpdateKind::NewerEdition;
    u.applied_count = 1;
    u.expected_applied_count = 1;
    u.rejected_count = 0;
    u.expected_rejected_count = 0;
    u.base_chart_preserved = true;
    u.permanent_not_up_to_date_shown = false;
    u.recovered_and_cleared = true;
    u.warning_or_error_reported = true;
    s.update_checks.push_back(std::move(u));
  }

  // §2.3.5 OlderEdition
  {
    UduAutoUpdateCheck u;
    u.check_id = "UP-OLD";
    u.dataset_id = "101AA00X01NW.001";
    u.kind = UduUpdateKind::OlderEdition;
    u.applied_count = 0;
    u.expected_applied_count = 0;
    u.rejected_count = 1;
    u.expected_rejected_count = 1;
    u.base_chart_preserved = true;
    u.edition_mismatch_reported = true;
    u.warning_or_error_reported = true;
    s.update_checks.push_back(std::move(u));
  }

  // §2.3.6 ReIssue (Upd.1 -> Re-issue Upd.3 -> Upd.4)
  {
    UduAutoUpdateCheck u;
    u.check_id = "UP-REIS";
    u.dataset_id = "101AA00X01NE.004";
    u.kind = UduUpdateKind::ReIssue;
    u.applied_count = 3;
    u.expected_applied_count = 3;
    u.rejected_count = 0;
    u.expected_rejected_count = 0;
    u.permanent_not_up_to_date_shown = false;
    s.update_checks.push_back(std::move(u));
  }

  // §2.3.7 UpdateRejection (crew manual rejection retains feature with manual delete annotation)
  {
    UduManualRejectionCheck m;
    m.check_id = "MR-SW1";
    m.dataset_id = "101AA00X01SW.001";
    m.feature_label = "BuoySpecialPurpose";
    m.auto_update_loaded = true;
    m.hard_deleted_silently = false;
    m.feature_retained_visible = true;
    m.manual_delete_annotated = true;
    s.rejection_checks.push_back(std::move(m));
  }

  return s;
}

UnencryptedDatasetUpdatesReport evaluate_unencrypted_dataset_updates(const UduScenario& scenario) {
  UnencryptedDatasetUpdatesReport report;
  report.scenario_name =
      scenario.scenario_name.empty() ? "Unnamed Unencrypted Updates Scenario" : scenario.scenario_name;
  report.load_check_count = static_cast<int>(scenario.load_checks.size());
  report.update_check_count = static_cast<int>(scenario.update_checks.size());
  report.rejection_check_count = static_cast<int>(scenario.rejection_checks.size());

  if (scenario.load_checks.empty() && scenario.update_checks.empty() && scenario.rejection_checks.empty()) {
    add_issue(report, UduIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario contains no load_checks, update_checks, or rejection_checks");
    report.verdict = UduVerdict::Invalid;
    return report;
  }

  std::set<std::string> seen_ids;

  // 1. Dataset load checks (§2.2.1–§2.2.5)
  for (std::size_t i = 0; i < scenario.load_checks.size(); ++i) {
    const auto& c = scenario.load_checks[i];
    const std::string id = trim_copy(c.check_id);
    const std::string subj = id.empty() ? ("load[" + std::to_string(i) + "]") : id;

    if (id.empty()) {
      add_issue(report, UduIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Load check_id must not be empty");
    } else if (!seen_ids.insert(id).second) {
      add_issue(report, UduIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + id + "'");
    }
    if (trim_copy(c.dataset_id).empty()) {
      add_issue(report, UduIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Load dataset_id must not be empty");
    }
    if (trim_copy(c.product_id).empty()) {
      add_issue(report, UduIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Load product_id must not be empty");
    }
    if (c.expected_edtn < 0 || c.observed_edtn < 0 || c.expected_updn < 0 || c.observed_updn < 0) {
      add_issue(report, UduIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "EDTN and UPDN values must be >= 0");
      continue;
    }

    switch (c.action) {
      case UduLoadAction::InitialPowerUp:
        if (!c.powerup_config_ready) {
          add_issue(report, UduIssueSeverity::Invalid, "DatasetLoadOrSysDbViolation", subj,
                    "Initial PowerUp configuration is not ready");
        }
        break;
      case UduLoadAction::SysDbMetadata:
        if (c.observed_edtn != c.expected_edtn || c.observed_updn != c.expected_updn ||
            trim_copy(c.observed_uadt) != trim_copy(c.expected_uadt) ||
            trim_copy(c.observed_isdt) != trim_copy(c.expected_isdt)) {
          add_issue(report, UduIssueSeverity::Invalid, "DatasetLoadOrSysDbViolation", subj,
                    "SysDB metadata mismatch (EDTN/UPDN/UADT/ISDT) for '" + c.dataset_id + "'");
        }
        break;
      case UduLoadAction::AdditionalCell:
      case UduLoadAction::RemoveCell:
        if (!c.coverage_synced) {
          add_issue(report, UduIssueSeverity::Invalid, "DatasetLoadOrSysDbViolation", subj,
                    "Coverage not synchronized after " + std::string(udu_load_action_name(c.action)) +
                        " on '" + c.dataset_id + "'");
        }
        break;
      case UduLoadAction::CorruptData:
        if (!c.warning_shown || !c.install_rejected) {
          add_issue(report, UduIssueSeverity::Invalid, "DatasetLoadOrSysDbViolation", subj,
                    "Corrupt dataset '" + c.dataset_id + "' must warn user and reject installation");
        } else {
          ++report.corrupt_or_rejected_count;
          add_issue(report, UduIssueSeverity::Warning, "CorruptOrEditionMismatchRejected", subj,
                    "Corrupt dataset '" + c.dataset_id + "' rejected with user warning");
        }
        break;
    }
  }

  // 2. Auto update checks (§2.3.1–§2.3.6)
  for (std::size_t i = 0; i < scenario.update_checks.size(); ++i) {
    const auto& u = scenario.update_checks[i];
    const std::string id = trim_copy(u.check_id);
    const std::string subj = id.empty() ? ("update[" + std::to_string(i) + "]") : id;

    if (id.empty()) {
      add_issue(report, UduIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Update check_id must not be empty");
    } else if (!seen_ids.insert(id).second) {
      add_issue(report, UduIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + id + "'");
    }
    if (trim_copy(u.dataset_id).empty()) {
      add_issue(report, UduIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Update dataset_id must not be empty");
    }
    if (u.applied_count < 0 || u.expected_applied_count < 0 ||
        u.rejected_count < 0 || u.expected_rejected_count < 0) {
      add_issue(report, UduIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Update applied/rejected counts must be >= 0");
      continue;
    }

    switch (u.kind) {
      case UduUpdateKind::Sequential:
        if (u.applied_count != u.expected_applied_count || u.rejected_count != 0 ||
            !u.summary_5_fields_complete || !u.date_range_reviewable) {
          add_issue(report, UduIssueSeverity::Invalid, "SequentialOrReissueUpdateViolation", subj,
                    "Sequential update check failed count, 5-field summary, or date-range review for '" +
                        u.dataset_id + "'");
        }
        break;
      case UduUpdateKind::ReIssue:
        if (u.applied_count != u.expected_applied_count || u.rejected_count != 0 ||
            u.permanent_not_up_to_date_shown) {
          add_issue(report, UduIssueSeverity::Invalid, "SequentialOrReissueUpdateViolation", subj,
                    "Re-issue transition failed count or left permanent outdated indicator active for '" +
                        u.dataset_id + "'");
        }
        break;
      case UduUpdateKind::CorruptUpdate:
        if (!u.base_chart_preserved || !u.warning_or_error_reported ||
            u.rejected_count != u.expected_rejected_count) {
          add_issue(report, UduIssueSeverity::Invalid, "FaultyOrOutOfOrderUpdateViolation", subj,
                    "Corrupt update on '" + u.dataset_id + "' must preserve base chart and report error");
        } else {
          ++report.corrupt_or_rejected_count;
          add_issue(report, UduIssueSeverity::Warning, "CorruptOrEditionMismatchRejected", subj,
                    "Corrupt update on '" + u.dataset_id + "' aborted with base chart preserved");
        }
        break;
      case UduUpdateKind::InvalidSequence:
        if (u.applied_count != u.expected_applied_count || u.rejected_count != u.expected_rejected_count ||
            !u.base_chart_preserved || (!u.recovered_and_cleared && !u.permanent_not_up_to_date_shown)) {
          add_issue(report, UduIssueSeverity::Invalid, "FaultyOrOutOfOrderUpdateViolation", subj,
                    "Invalid sequence update on '" + u.dataset_id +
                        "' violated partial-apply/reject counts, base preservation, or outdated indicator");
        } else if (u.permanent_not_up_to_date_shown && !u.recovered_and_cleared) {
          ++report.permanent_outdated_active_count;
          add_issue(report, UduIssueSeverity::Warning, "ChartNotUpToDateIndicatorActive", subj,
                    "Out-of-sequence update left permanent 'Chart information not up-to-date' indicator active");
        }
        break;
      case UduUpdateKind::NewerEdition: {
        const bool indicator_ok =
            u.recovered_and_cleared ? !u.permanent_not_up_to_date_shown : u.permanent_not_up_to_date_shown;
        if (!u.base_chart_preserved || !u.warning_or_error_reported || !indicator_ok) {
          add_issue(report, UduIssueSeverity::Invalid, "FaultyOrOutOfOrderUpdateViolation", subj,
                    "NewerEdition update on '" + u.dataset_id +
                        "' violated base preservation, warning, or permanent indicator lifecycle");
        } else if (u.permanent_not_up_to_date_shown && !u.recovered_and_cleared) {
          ++report.permanent_outdated_active_count;
          add_issue(report, UduIssueSeverity::Warning, "ChartNotUpToDateIndicatorActive", subj,
                    "Newer-edition update rejection keeps permanent 'Chart information not up-to-date' indicator active");
        }
        break;
      }
      case UduUpdateKind::OlderEdition:
        if (!u.base_chart_preserved || u.rejected_count != u.expected_rejected_count ||
            !u.edition_mismatch_reported) {
          add_issue(report, UduIssueSeverity::Invalid, "FaultyOrOutOfOrderUpdateViolation", subj,
                    "OlderEdition update on '" + u.dataset_id +
                        "' must reject, preserve base chart, and report edition mismatch");
        } else {
          ++report.corrupt_or_rejected_count;
          add_issue(report, UduIssueSeverity::Warning, "CorruptOrEditionMismatchRejected", subj,
                    "Older-edition update on '" + u.dataset_id + "' rejected with edition mismatch notice");
        }
        break;
    }
  }

  // 3. Manual rejection checks (§2.3.7)
  for (std::size_t i = 0; i < scenario.rejection_checks.size(); ++i) {
    const auto& m = scenario.rejection_checks[i];
    const std::string id = trim_copy(m.check_id);
    const std::string subj = id.empty() ? ("manual_rejection[" + std::to_string(i) + "]") : id;

    if (id.empty()) {
      add_issue(report, UduIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Manual rejection check_id must not be empty");
    } else if (!seen_ids.insert(id).second) {
      add_issue(report, UduIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + id + "'");
    }
    if (trim_copy(m.dataset_id).empty()) {
      add_issue(report, UduIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Manual rejection dataset_id must not be empty");
    }
    if (trim_copy(m.feature_label).empty()) {
      add_issue(report, UduIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Manual rejection feature_label must not be empty");
    }

    if (!m.auto_update_loaded || m.hard_deleted_silently ||
        !m.feature_retained_visible || !m.manual_delete_annotated) {
      add_issue(report, UduIssueSeverity::Invalid, "ManualUpdateRejectionViolation", subj,
                "Crew rejection of auto-update feature '" + m.feature_label +
                    "' must retain visibility with manual-delete annotation instead of silent hard delete");
    } else {
      ++report.manual_rejection_annotated_count;
      add_issue(report, UduIssueSeverity::Warning, "AutoUpdateRejectedWithManualAnnotation", subj,
                "Auto-update feature '" + m.feature_label + "' retained visible with manual delete annotation");
    }
  }

  if (report.invalid_count > 0) {
    report.verdict = UduVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = UduVerdict::Warning;
  } else {
    report.verdict = UduVerdict::Valid;
  }

  return report;
}

bool parse_unencrypted_dataset_updates_ini(std::string_view text, UduScenario& out, std::string& error) {
  out = UduScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class SectionKind { None, Scenario, Load, Update, ManualRejection };
  SectionKind current = SectionKind::None;
  UduDatasetLoadCheck cur_load;
  UduAutoUpdateCheck cur_upd;
  UduManualRejectionCheck cur_rej;

  auto flush_section = [&]() {
    if (current == SectionKind::Load) {
      out.load_checks.push_back(cur_load);
      cur_load = UduDatasetLoadCheck{};
    } else if (current == SectionKind::Update) {
      out.update_checks.push_back(cur_upd);
      cur_upd = UduAutoUpdateCheck{};
    } else if (current == SectionKind::ManualRejection) {
      out.rejection_checks.push_back(cur_rej);
      cur_rej = UduManualRejectionCheck{};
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
        } else if (sec == "load") {
          current = SectionKind::Load;
          cur_load = UduDatasetLoadCheck{};
        } else if (sec == "update") {
          current = SectionKind::Update;
          cur_upd = UduAutoUpdateCheck{};
        } else if (sec == "manual_rejection") {
          current = SectionKind::ManualRejection;
          cur_rej = UduManualRejectionCheck{};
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
        } else if (current == SectionKind::Load) {
          if (key == "check_id") {
            cur_load.check_id = val;
          } else if (key == "dataset_id") {
            cur_load.dataset_id = val;
          } else if (key == "product_id") {
            cur_load.product_id = val;
          } else if (key == "action") {
            if (!parse_load_action(val, cur_load.action)) {
              error = "Line " + std::to_string(line_no) + ": invalid load action '" + val + "'";
              return false;
            }
          } else if (key == "powerup_config_ready") {
            if (!parse_bool_value(val, cur_load.powerup_config_ready)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "expected_edtn") {
            if (!parse_int_value(val, cur_load.expected_edtn)) {
              error = "Line " + std::to_string(line_no) + ": invalid int '" + val + "'";
              return false;
            }
          } else if (key == "observed_edtn") {
            if (!parse_int_value(val, cur_load.observed_edtn)) {
              error = "Line " + std::to_string(line_no) + ": invalid int '" + val + "'";
              return false;
            }
          } else if (key == "expected_updn") {
            if (!parse_int_value(val, cur_load.expected_updn)) {
              error = "Line " + std::to_string(line_no) + ": invalid int '" + val + "'";
              return false;
            }
          } else if (key == "observed_updn") {
            if (!parse_int_value(val, cur_load.observed_updn)) {
              error = "Line " + std::to_string(line_no) + ": invalid int '" + val + "'";
              return false;
            }
          } else if (key == "expected_uadt") {
            cur_load.expected_uadt = val;
          } else if (key == "observed_uadt") {
            cur_load.observed_uadt = val;
          } else if (key == "expected_isdt") {
            cur_load.expected_isdt = val;
          } else if (key == "observed_isdt") {
            cur_load.observed_isdt = val;
          } else if (key == "coverage_synced") {
            if (!parse_bool_value(val, cur_load.coverage_synced)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "warning_shown") {
            if (!parse_bool_value(val, cur_load.warning_shown)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "install_rejected") {
            if (!parse_bool_value(val, cur_load.install_rejected)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [load] key '" + key + "'";
            return false;
          }
        } else if (current == SectionKind::Update) {
          if (key == "check_id") {
            cur_upd.check_id = val;
          } else if (key == "dataset_id") {
            cur_upd.dataset_id = val;
          } else if (key == "kind") {
            if (!parse_update_kind(val, cur_upd.kind)) {
              error = "Line " + std::to_string(line_no) + ": invalid update kind '" + val + "'";
              return false;
            }
          } else if (key == "applied_count") {
            if (!parse_int_value(val, cur_upd.applied_count)) {
              error = "Line " + std::to_string(line_no) + ": invalid int '" + val + "'";
              return false;
            }
          } else if (key == "expected_applied_count") {
            if (!parse_int_value(val, cur_upd.expected_applied_count)) {
              error = "Line " + std::to_string(line_no) + ": invalid int '" + val + "'";
              return false;
            }
          } else if (key == "rejected_count") {
            if (!parse_int_value(val, cur_upd.rejected_count)) {
              error = "Line " + std::to_string(line_no) + ": invalid int '" + val + "'";
              return false;
            }
          } else if (key == "expected_rejected_count") {
            if (!parse_int_value(val, cur_upd.expected_rejected_count)) {
              error = "Line " + std::to_string(line_no) + ": invalid int '" + val + "'";
              return false;
            }
          } else if (key == "base_chart_preserved") {
            if (!parse_bool_value(val, cur_upd.base_chart_preserved)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "summary_5_fields_complete") {
            if (!parse_bool_value(val, cur_upd.summary_5_fields_complete)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "date_range_reviewable") {
            if (!parse_bool_value(val, cur_upd.date_range_reviewable)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "permanent_not_up_to_date_shown") {
            if (!parse_bool_value(val, cur_upd.permanent_not_up_to_date_shown)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "recovered_and_cleared") {
            if (!parse_bool_value(val, cur_upd.recovered_and_cleared)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "edition_mismatch_reported") {
            if (!parse_bool_value(val, cur_upd.edition_mismatch_reported)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "warning_or_error_reported") {
            if (!parse_bool_value(val, cur_upd.warning_or_error_reported)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [update] key '" + key + "'";
            return false;
          }
        } else if (current == SectionKind::ManualRejection) {
          if (key == "check_id") {
            cur_rej.check_id = val;
          } else if (key == "dataset_id") {
            cur_rej.dataset_id = val;
          } else if (key == "feature_label") {
            cur_rej.feature_label = val;
          } else if (key == "auto_update_loaded") {
            if (!parse_bool_value(val, cur_rej.auto_update_loaded)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "hard_deleted_silently") {
            if (!parse_bool_value(val, cur_rej.hard_deleted_silently)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "feature_retained_visible") {
            if (!parse_bool_value(val, cur_rej.feature_retained_visible)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "manual_delete_annotated") {
            if (!parse_bool_value(val, cur_rej.manual_delete_annotated)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [manual_rejection] key '" + key + "'";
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

bool load_unencrypted_dataset_updates_file(const std::string& path, UduScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    error = "Failed to open unencrypted dataset updates file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_unencrypted_dataset_updates_ini(oss.str(), out, error);
}

std::string format_unencrypted_dataset_updates_summary(const UnencryptedDatasetUpdatesReport& report) {
  std::ostringstream oss;
  oss << "Unencrypted Dataset & Updates (IHO S-164 §2.2–§2.3)\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << udu_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Checks: load=" << report.load_check_count
      << ", update=" << report.update_check_count
      << ", rejection=" << report.rejection_check_count
      << ", corrupt_rejected=" << report.corrupt_or_rejected_count
      << ", outdated_active=" << report.permanent_outdated_active_count
      << ", manual_annotated=" << report.manual_rejection_annotated_count << "\n";
  for (const auto& iss : report.issues) {
    oss << "  [" << (iss.severity == UduIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
        << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
  }
  return oss.str();
}

} // namespace s100
