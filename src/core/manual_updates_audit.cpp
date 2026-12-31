#include "s100/manual_updates_audit.hpp"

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

bool parse_operation_value(std::string_view sv, MuaOperation& out) {
  const std::string v = to_lower_copy(trim_copy(sv));
  if (v == "insert") {
    out = MuaOperation::Insert;
    return true;
  }
  if (v == "modify") {
    out = MuaOperation::Modify;
    return true;
  }
  if (v == "move") {
    out = MuaOperation::Move;
    return true;
  }
  if (v == "delete") {
    out = MuaOperation::Delete;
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

void add_issue(ManualUpdatesAuditReport& report,
               MuaIssueSeverity severity,
               std::string code,
               std::string subject,
               std::string message) {
  if (severity == MuaIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
  report.issues.push_back(MuaValidationIssue{
      severity, std::move(code), std::move(subject), std::move(message)});
}

} // namespace

const char* mua_verdict_name(MuaVerdict v) {
  switch (v) {
    case MuaVerdict::Valid: return "Valid";
    case MuaVerdict::Warning: return "Warning";
    case MuaVerdict::Invalid: return "Invalid";
  }
  return "Unknown";
}

const char* mua_operation_name(MuaOperation op) {
  switch (op) {
    case MuaOperation::Insert: return "Insert";
    case MuaOperation::Modify: return "Modify";
    case MuaOperation::Move: return "Move";
    case MuaOperation::Delete: return "Delete";
  }
  return "Unknown";
}

MuaScenario builtin_s164_manual_updates_scenario() {
  MuaScenario s;
  s.scenario_name = "IHO S-164 §2.4 Manual Updates Reference Suite";

  // a: Insert dangerous wreck
  {
    MuaEntryCheck e;
    e.check_id = "MUA-A";
    e.action_code = "a";
    e.feature_label = "Wreck";
    e.operation = MuaOperation::Insert;
    e.distinguishable_from_official = true;
    e.reviewable_on_demand = true;
    e.textual_description = "Dangerous wreck inserted from Notice to Mariners";
    e.has_effective_window = false;
    e.observed_visible = true;
    s.entry_checks.push_back(std::move(e));
  }

  // b: Insert cardinal buoy with topmark
  {
    MuaEntryCheck e;
    e.check_id = "MUA-B";
    e.action_code = "b";
    e.feature_label = "CardinalBuoy";
    e.operation = MuaOperation::Insert;
    e.distinguishable_from_official = true;
    e.reviewable_on_demand = true;
    e.textual_description = "North cardinal buoy with topmark inserted manually";
    e.has_effective_window = false;
    e.observed_visible = true;
    s.entry_checks.push_back(std::move(e));
  }

  // c: Insert restricted area effective from 2022-02-20, checked on 2022-02-19 (hidden before start)
  {
    MuaEntryCheck e;
    e.check_id = "MUA-C-PRE";
    e.action_code = "c";
    e.feature_label = "RestrictedArea";
    e.operation = MuaOperation::Insert;
    e.distinguishable_from_official = true;
    e.reviewable_on_demand = true;
    e.textual_description = "Restricted area effective 2022-02-20 onwards";
    e.has_effective_window = true;
    e.effective_start_iso = "2022-02-20";
    e.viewing_date_iso = "2022-02-19";
    e.observed_visible = false;
    s.entry_checks.push_back(std::move(e));
  }

  // d: Insert caution area effective until 2022-02-20, checked on 2022-02-21 (hidden after end)
  {
    MuaEntryCheck e;
    e.check_id = "MUA-D-POST";
    e.action_code = "d";
    e.feature_label = "CautionArea";
    e.operation = MuaOperation::Insert;
    e.distinguishable_from_official = true;
    e.reviewable_on_demand = true;
    e.textual_description = "Temporary caution area valid until 2022-02-20";
    e.has_effective_window = true;
    e.effective_end_iso = "2022-02-20";
    e.viewing_date_iso = "2022-02-21";
    e.observed_visible = false;
    s.entry_checks.push_back(std::move(e));
  }

  // e: Insert 15m sounding
  {
    MuaEntryCheck e;
    e.check_id = "MUA-E";
    e.action_code = "e";
    e.feature_label = "Sounding15m";
    e.operation = MuaOperation::Insert;
    e.distinguishable_from_official = true;
    e.reviewable_on_demand = true;
    e.textual_description = "15m shoal sounding added from local hydrographic warning";
    e.has_effective_window = false;
    e.observed_visible = true;
    s.entry_checks.push_back(std::move(e));
  }

  // f/g: Modify restricted area extended west (active on 2022-02-21)
  {
    MuaEntryCheck e;
    e.check_id = "MUA-G-MOD";
    e.action_code = "g";
    e.feature_label = "RestrictedArea";
    e.operation = MuaOperation::Modify;
    e.distinguishable_from_official = true;
    e.reviewable_on_demand = true;
    e.textual_description = "Restricted area boundary extended westward per NM";
    e.has_effective_window = true;
    e.effective_start_iso = "2022-02-20";
    e.viewing_date_iso = "2022-02-21";
    e.observed_visible = true;
    s.entry_checks.push_back(std::move(e));
  }

  // h: Move cardinal buoy
  {
    MuaEntryCheck e;
    e.check_id = "MUA-H-MOV";
    e.action_code = "h";
    e.feature_label = "CardinalBuoy";
    e.operation = MuaOperation::Move;
    e.distinguishable_from_official = true;
    e.reviewable_on_demand = true;
    e.textual_description = "Cardinal buoy relocated to revised charted position";
    e.has_effective_window = false;
    e.observed_visible = true;
    s.entry_checks.push_back(std::move(e));
  }

  // i/j: Delete fog signal
  {
    MuaEntryCheck e;
    e.check_id = "MUA-J-DEL";
    e.action_code = "j";
    e.feature_label = "FogSignal";
    e.operation = MuaOperation::Delete;
    e.distinguishable_from_official = true;
    e.reviewable_on_demand = true;
    e.textual_description = "Fog signal permanently discontinued and deleted manually";
    e.has_effective_window = false;
    e.observed_visible = false;
    s.entry_checks.push_back(std::move(e));
  }

  // Retention check 1: removed 45 days ago (<= 90 days), retained & reviewable
  {
    MuaRetentionCheck r;
    r.check_id = "RET-45D";
    r.feature_label = "CautionArea";
    r.removed_from_display = true;
    r.days_since_removal = 45;
    r.retained_for_review = true;
    r.reviewable_on_demand = true;
    s.retention_checks.push_back(std::move(r));
  }

  // Retention check 2: removed 120 days ago (> 90 days), archived
  {
    MuaRetentionCheck r;
    r.check_id = "RET-120D";
    r.feature_label = "FogSignal";
    r.removed_from_display = true;
    r.days_since_removal = 120;
    r.retained_for_review = false;
    r.reviewable_on_demand = false;
    s.retention_checks.push_back(std::move(r));
  }

  return s;
}

ManualUpdatesAuditReport evaluate_manual_updates_audit(const MuaScenario& scenario) {
  ManualUpdatesAuditReport report;
  report.scenario_name = scenario.scenario_name.empty() ? "Unnamed Manual Updates Scenario" : scenario.scenario_name;
  report.entry_check_count = static_cast<int>(scenario.entry_checks.size());
  report.retention_check_count = static_cast<int>(scenario.retention_checks.size());

  if (scenario.entry_checks.empty() && scenario.retention_checks.empty()) {
    add_issue(report, MuaIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario contains neither entry_checks nor retention_checks");
    report.verdict = MuaVerdict::Invalid;
    return report;
  }

  std::set<std::string> seen_ids;

  for (std::size_t i = 0; i < scenario.entry_checks.size(); ++i) {
    const auto& e = scenario.entry_checks[i];
    const std::string id = trim_copy(e.check_id);
    const std::string subj = id.empty() ? ("entry[" + std::to_string(i) + "]") : id;

    if (id.empty()) {
      add_issue(report, MuaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Entry check_id must not be empty");
    } else if (!seen_ids.insert(id).second) {
      add_issue(report, MuaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + id + "'");
    }

    if (trim_copy(e.feature_label).empty()) {
      add_issue(report, MuaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Entry feature_label must not be empty");
    }

    if (!e.distinguishable_from_official) {
      add_issue(report, MuaIssueSeverity::Invalid, "OfficialDistinguishabilityViolation", subj,
                "Manual update '" + e.feature_label + "' is not distinguishable from official ENC data");
    }

    if (trim_copy(e.textual_description).empty() || !e.reviewable_on_demand) {
      add_issue(report, MuaIssueSeverity::Invalid, "TextDescriptionOrReviewViolation", subj,
                "Manual update '" + e.feature_label + "' must have non-empty textual description and be reviewable on demand");
    }

    bool dates_valid = true;
    const std::string start_iso = trim_copy(e.effective_start_iso);
    const std::string end_iso = trim_copy(e.effective_end_iso);
    const std::string view_iso = trim_copy(e.viewing_date_iso);

    if (!start_iso.empty() && !is_valid_iso_date(start_iso)) {
      add_issue(report, MuaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Invalid effective_start_iso '" + start_iso + "' (expected YYYY-MM-DD)");
      dates_valid = false;
    }
    if (!end_iso.empty() && !is_valid_iso_date(end_iso)) {
      add_issue(report, MuaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Invalid effective_end_iso '" + end_iso + "' (expected YYYY-MM-DD)");
      dates_valid = false;
    }
    if (!view_iso.empty() && !is_valid_iso_date(view_iso)) {
      add_issue(report, MuaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Invalid viewing_date_iso '" + view_iso + "' (expected YYYY-MM-DD)");
      dates_valid = false;
    }
    if (dates_valid && !start_iso.empty() && !end_iso.empty() && start_iso > end_iso) {
      add_issue(report, MuaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "effective_start_iso '" + start_iso + "' exceeds effective_end_iso '" + end_iso + "'");
      dates_valid = false;
    }

    if (e.has_effective_window) {
      if (view_iso.empty()) {
        add_issue(report, MuaIssueSeverity::Invalid, "EffectiveDateVisibilityViolation", subj,
                  "viewing_date_iso is required when has_effective_window is true");
      } else if (dates_valid) {
        const bool in_window =
            (start_iso.empty() || view_iso >= start_iso) &&
            (end_iso.empty() || view_iso <= end_iso);
        const bool expected_visible = (e.operation == MuaOperation::Delete) ? false : in_window;
        if (e.observed_visible != expected_visible) {
          add_issue(report, MuaIssueSeverity::Invalid, "EffectiveDateVisibilityViolation", subj,
                    "Observed visibility for '" + e.feature_label + "' on " + view_iso +
                        " does not match expected effective-window visibility");
        } else if (!in_window && !e.observed_visible && e.operation != MuaOperation::Delete) {
          ++report.date_gated_hidden_count;
          add_issue(report, MuaIssueSeverity::Warning, "DateWindowManualUpdateHidden", subj,
                    "Manual update '" + e.feature_label + "' hidden outside effective window on " + view_iso);
        }
      }
    } else if (e.operation == MuaOperation::Delete && e.observed_visible) {
      add_issue(report, MuaIssueSeverity::Invalid, "EffectiveDateVisibilityViolation", subj,
                "Deleted manual update '" + e.feature_label + "' must not remain visible");
    }
  }

  for (std::size_t i = 0; i < scenario.retention_checks.size(); ++i) {
    const auto& r = scenario.retention_checks[i];
    const std::string id = trim_copy(r.check_id);
    const std::string subj = id.empty() ? ("retention[" + std::to_string(i) + "]") : id;

    if (id.empty()) {
      add_issue(report, MuaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Retention check_id must not be empty");
    } else if (!seen_ids.insert(id).second) {
      add_issue(report, MuaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + id + "'");
    }

    if (trim_copy(r.feature_label).empty()) {
      add_issue(report, MuaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Retention feature_label must not be empty");
    }

    if (r.days_since_removal < 0) {
      add_issue(report, MuaIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "days_since_removal must be >= 0");
      continue;
    }

    if (r.removed_from_display) {
      if (r.days_since_removal <= 90) {
        if (!r.retained_for_review || !r.reviewable_on_demand) {
          add_issue(report, MuaIssueSeverity::Invalid, "RetentionPolicyViolation", subj,
                    "Removed manual update '" + r.feature_label + "' (" +
                        std::to_string(r.days_since_removal) +
                        " days) must remain retained and reviewable for at least 90 days");
        } else {
          ++report.retained_removed_count;
          add_issue(report, MuaIssueSeverity::Warning, "RemovedUpdateRetainedWithin90Days", subj,
                    "Removed manual update '" + r.feature_label + "' (" +
                        std::to_string(r.days_since_removal) + "d) retained for on-demand review");
        }
      } else if (!r.retained_for_review) {
        ++report.archived_post_retention_count;
        add_issue(report, MuaIssueSeverity::Warning, "RemovedUpdateArchivedAfter90Days", subj,
                  "Removed manual update '" + r.feature_label + "' (" +
                      std::to_string(r.days_since_removal) + "d) archived after 90-day retention");
      }
    }
  }

  if (report.invalid_count > 0) {
    report.verdict = MuaVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = MuaVerdict::Warning;
  } else {
    report.verdict = MuaVerdict::Valid;
  }

  return report;
}

bool parse_manual_updates_audit_ini(std::string_view text, MuaScenario& out, std::string& error) {
  out = MuaScenario{};
  error.clear();

  // Strip UTF-8 BOM if present
  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class SectionKind { None, Scenario, Entry, Retention };
  SectionKind current = SectionKind::None;
  MuaEntryCheck cur_entry;
  MuaRetentionCheck cur_ret;

  auto flush_section = [&]() {
    if (current == SectionKind::Entry) {
      out.entry_checks.push_back(cur_entry);
      cur_entry = MuaEntryCheck{};
    } else if (current == SectionKind::Retention) {
      out.retention_checks.push_back(cur_ret);
      cur_ret = MuaRetentionCheck{};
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
        } else if (sec == "entry") {
          current = SectionKind::Entry;
          cur_entry = MuaEntryCheck{};
        } else if (sec == "retention") {
          current = SectionKind::Retention;
          cur_ret = MuaRetentionCheck{};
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
        } else if (current == SectionKind::Entry) {
          if (key == "check_id") {
            cur_entry.check_id = val;
          } else if (key == "action_code") {
            cur_entry.action_code = val;
          } else if (key == "feature_label") {
            cur_entry.feature_label = val;
          } else if (key == "operation") {
            if (!parse_operation_value(val, cur_entry.operation)) {
              error = "Line " + std::to_string(line_no) + ": invalid operation '" + val + "'";
              return false;
            }
          } else if (key == "distinguishable_from_official") {
            if (!parse_bool_value(val, cur_entry.distinguishable_from_official)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "reviewable_on_demand") {
            if (!parse_bool_value(val, cur_entry.reviewable_on_demand)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "textual_description") {
            cur_entry.textual_description = val;
          } else if (key == "has_effective_window") {
            if (!parse_bool_value(val, cur_entry.has_effective_window)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "effective_start_iso") {
            cur_entry.effective_start_iso = val;
          } else if (key == "effective_end_iso") {
            cur_entry.effective_end_iso = val;
          } else if (key == "viewing_date_iso") {
            cur_entry.viewing_date_iso = val;
          } else if (key == "observed_visible") {
            if (!parse_bool_value(val, cur_entry.observed_visible)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [entry] key '" + key + "'";
            return false;
          }
        } else if (current == SectionKind::Retention) {
          if (key == "check_id") {
            cur_ret.check_id = val;
          } else if (key == "feature_label") {
            cur_ret.feature_label = val;
          } else if (key == "removed_from_display") {
            if (!parse_bool_value(val, cur_ret.removed_from_display)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "days_since_removal") {
            if (!parse_int_value(val, cur_ret.days_since_removal)) {
              error = "Line " + std::to_string(line_no) + ": invalid integer '" + val + "'";
              return false;
            }
          } else if (key == "retained_for_review") {
            if (!parse_bool_value(val, cur_ret.retained_for_review)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "reviewable_on_demand") {
            if (!parse_bool_value(val, cur_ret.reviewable_on_demand)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [retention] key '" + key + "'";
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

bool load_manual_updates_audit_file(const std::string& path, MuaScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    error = "Failed to open manual updates audit file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_manual_updates_audit_ini(oss.str(), out, error);
}

std::string format_manual_updates_audit_summary(const ManualUpdatesAuditReport& report) {
  std::ostringstream oss;
  oss << "Manual Updates Audit (IHO S-164 §2.4)\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << mua_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Checks: entry=" << report.entry_check_count
      << ", retention=" << report.retention_check_count
      << ", date_hidden=" << report.date_gated_hidden_count
      << ", retained_90d=" << report.retained_removed_count
      << ", archived_post90d=" << report.archived_post_retention_count << "\n";
  for (const auto& iss : report.issues) {
    oss << "  [" << (iss.severity == MuaIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
        << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
  }
  return oss.str();
}

} // namespace s100
