#include "s100/interop_portrayal.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <unordered_set>

namespace s100 {

namespace {

std::string trim(std::string_view sv) {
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

std::string to_lower_ascii(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (char c : sv) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

bool parse_bool_strict(std::string_view raw, bool& out) {
  const std::string low = to_lower_ascii(trim(raw));
  if (low == "true" || low == "1" || low == "yes" || low == "on") {
    out = true;
    return true;
  }
  if (low == "false" || low == "0" || low == "no" || low == "off") {
    out = false;
    return true;
  }
  return false;
}

bool parse_int_strict(std::string_view raw, int& out) {
  const std::string s = trim(raw);
  if (s.empty()) {
    return false;
  }
  std::size_t idx = 0;
  if (s[0] == '+' || s[0] == '-') {
    idx = 1;
    if (idx == s.size()) {
      return false;
    }
  }
  for (; idx < s.size(); ++idx) {
    if (!std::isdigit(static_cast<unsigned char>(s[idx]))) {
      return false;
    }
  }
  try {
    std::size_t pos = 0;
    const int val = std::stoi(s, &pos);
    if (pos != s.size()) {
      return false;
    }
    out = val;
    return true;
  } catch (...) {
    return false;
  }
}

bool is_valid_version(const std::string& v) {
  if (v.empty()) {
    return false;
  }
  return v.find('.') != std::string::npos;
}

bool is_valid_yyyymmdd(const std::string& d) {
  if (d.size() != 8) {
    return false;
  }
  for (char c : d) {
    if (!std::isdigit(static_cast<unsigned char>(c))) {
      return false;
    }
  }
  return true;
}

bool is_valid_level(int level) {
  return level == 0 || level == 1 || level == 2;
}

void add_issue(InteropPortrayalReport& report,
               IopIssueSeverity sev,
               const std::string& code,
               const std::string& subject,
               const std::string& message) {
  report.issues.push_back(IopValidationIssue{sev, code, subject, message});
  if (sev == IopIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
}

} // namespace

const char* iop_verdict_name(IopVerdict v) {
  switch (v) {
    case IopVerdict::Valid:
      return "Valid";
    case IopVerdict::Warning:
      return "Warning";
    case IopVerdict::Invalid:
      return "Invalid";
  }
  return "Invalid";
}

IopScenario builtin_s164_interop_portrayal_scenario() {
  IopScenario s;
  s.scenario_name = "IHO S-164 §3.7 Interoperability Portrayal Suite";

  // §3.7.1: Corrupt interoperability catalogue safely rejected, user error shown, prior 1.0.0 preserved.
  {
    IopCatalogueInstallCheck c;
    c.check_id = "IC_CORRUPT_371";
    c.catalogue_id = "IHO_S98_IC_CORRUPT";
    c.version = "1.9.0";
    c.issue_date = "20260515";
    c.is_corrupt = true;
    c.observed_installed = false;
    c.user_error_shown = true;
    c.prior_active_version = "1.0.0";
    c.post_active_version = "1.0.0";
    c.post_active_date = "20250101";
    c.prior_level = 1;
    c.new_level = 1;
    c.suppressed_set_changed = false;
    c.interleaving_changed = false;
    s.install_checks.push_back(std::move(c));
  }

  // §3.7.2: Updated interoperability catalogue 2.0.0 (20260601) applied, Level 1 -> Level 2 transition & suppression change.
  {
    IopCatalogueInstallCheck c;
    c.check_id = "IC_UPDATE_372";
    c.catalogue_id = "IHO_S98_IC_MAIN";
    c.version = "2.0.0";
    c.issue_date = "20260601";
    c.is_corrupt = false;
    c.observed_installed = true;
    c.user_error_shown = false;
    c.prior_active_version = "1.0.0";
    c.post_active_version = "2.0.0";
    c.post_active_date = "20260601";
    c.prior_level = 1;
    c.new_level = 2;
    c.suppressed_set_changed = true;
    c.interleaving_changed = true;
    s.install_checks.push_back(std::move(c));
  }

  // §3.7.3: Level 1 (interleaving only, no substitution) on S-101/S-102/S-104.
  {
    IopPortrayalCheck p;
    p.check_id = "IOP_L1_S101_S102_S104";
    p.combination_id = "S-101/S-102/S-104";
    p.active_level = 1;
    p.level2_notice_shown = false;
    p.expected_interleaving_applied = true;
    p.observed_interleaving_applied = true;
    p.expected_substitution_applied = false;
    p.observed_substitution_applied = false;
    p.expected_suppression_applied = false;
    p.observed_suppression_applied = false;
    s.portrayal_checks.push_back(std::move(p));
  }

  // §3.7.3: Level 2 (feature substitution + user notice) on S-101/S-102/S-104.
  {
    IopPortrayalCheck p;
    p.check_id = "IOP_L2_S101_S102_S104";
    p.combination_id = "S-101/S-102/S-104";
    p.active_level = 2;
    p.level2_notice_shown = true;
    p.expected_interleaving_applied = true;
    p.observed_interleaving_applied = true;
    p.expected_substitution_applied = true;
    p.observed_substitution_applied = true;
    p.expected_suppression_applied = true;
    p.observed_suppression_applied = true;
    s.portrayal_checks.push_back(std::move(p));
  }

  // §3.7.3: Level 1 on S-124/S-101 (Navigational Warnings over ENC).
  {
    IopPortrayalCheck p;
    p.check_id = "IOP_L1_S124_S101";
    p.combination_id = "S-124/S-101";
    p.active_level = 1;
    p.level2_notice_shown = false;
    p.expected_interleaving_applied = true;
    p.observed_interleaving_applied = true;
    p.expected_substitution_applied = false;
    p.observed_substitution_applied = false;
    p.expected_suppression_applied = false;
    p.observed_suppression_applied = false;
    s.portrayal_checks.push_back(std::move(p));
  }

  // §3.7.3: Level 2 on S-129/S-101 (UKCM over ENC with user notice).
  {
    IopPortrayalCheck p;
    p.check_id = "IOP_L2_S129_S101";
    p.combination_id = "S-129/S-101";
    p.active_level = 2;
    p.level2_notice_shown = true;
    p.expected_interleaving_applied = true;
    p.observed_interleaving_applied = true;
    p.expected_substitution_applied = true;
    p.observed_substitution_applied = true;
    p.expected_suppression_applied = false;
    p.observed_suppression_applied = false;
    s.portrayal_checks.push_back(std::move(p));
  }

  return s;
}

InteropPortrayalReport evaluate_interop_portrayal(const IopScenario& scenario) {
  InteropPortrayalReport report;
  report.scenario_name = scenario.scenario_name.empty()
                             ? "Unnamed Interoperability Portrayal Scenario"
                             : scenario.scenario_name;
  report.install_check_count = static_cast<int>(scenario.install_checks.size());
  report.portrayal_check_count = static_cast<int>(scenario.portrayal_checks.size());

  if (scenario.install_checks.empty() && scenario.portrayal_checks.empty()) {
    add_issue(report, IopIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario contains neither install checks nor portrayal checks");
  }

  std::unordered_set<std::string> seen_ids;

  for (std::size_t i = 0; i < scenario.install_checks.size(); ++i) {
    const auto& c = scenario.install_checks[i];
    const std::string subj = c.check_id.empty() ? ("install#" + std::to_string(i + 1)) : c.check_id;
    bool config_ok = true;

    if (c.check_id.empty()) {
      add_issue(report, IopIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Install check has empty check_id");
      config_ok = false;
    } else if (!seen_ids.insert(c.check_id).second) {
      add_issue(report, IopIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + c.check_id + "'");
      config_ok = false;
    }

    if (c.catalogue_id.empty()) {
      add_issue(report, IopIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Install check has empty catalogue_id");
      config_ok = false;
    }
    if (!is_valid_version(c.version)) {
      add_issue(report, IopIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Invalid catalogue version '" + c.version + "' (must be non-empty and contain '.')");
      config_ok = false;
    }
    if (!is_valid_yyyymmdd(c.issue_date)) {
      add_issue(report, IopIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Invalid issue_date '" + c.issue_date + "' (must be exact 8-digit YYYYMMDD)");
      config_ok = false;
    }
    if (!is_valid_level(c.prior_level) || !is_valid_level(c.new_level)) {
      add_issue(report, IopIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Interoperability level out of range {0,1,2}");
      config_ok = false;
    }

    if (!config_ok) {
      continue;
    }

    if (c.is_corrupt) {
      bool corrupt_invalid = false;
      if (c.observed_installed) {
        add_issue(report, IopIssueSeverity::Invalid, "CorruptCatalogueAccepted", subj,
                  "Corrupt interoperability catalogue '" + c.catalogue_id + "' was installed instead of rejected");
        corrupt_invalid = true;
      } else if (!c.prior_active_version.empty() && c.post_active_version != c.prior_active_version) {
        add_issue(report, IopIssueSeverity::Invalid, "CorruptCatalogueAccepted", subj,
                  "Corrupt catalogue rejection altered active version from '" + c.prior_active_version +
                      "' to '" + c.post_active_version + "'");
        corrupt_invalid = true;
      }
      if (!c.observed_installed && !c.user_error_shown) {
        add_issue(report, IopIssueSeverity::Invalid, "MissingCorruptCatalogueError", subj,
                  "Corrupt interoperability catalogue rejected without showing user error message");
        corrupt_invalid = true;
      }
      if (!corrupt_invalid) {
        ++report.corrupt_rejected_count;
        add_issue(report, IopIssueSeverity::Warning, "CorruptCatalogueRejectedSafely", subj,
                  "Corrupt catalogue '" + c.catalogue_id + "' safely rejected with user error; prior version '" +
                      c.post_active_version + "' preserved");
      }
    } else {
      if (!c.observed_installed || c.post_active_version != c.version || c.post_active_date != c.issue_date) {
        add_issue(report, IopIssueSeverity::Invalid, "UpdatedCatalogueNotApplied", subj,
                  "Updated catalogue '" + c.catalogue_id + "' v" + c.version + " (" + c.issue_date +
                      ") not active after install (observed active: '" + c.post_active_version + "', date '" +
                      c.post_active_date + "')");
      } else if (c.prior_level != c.new_level || c.suppressed_set_changed) {
        ++report.transition_count;
        add_issue(report, IopIssueSeverity::Warning, "CatalogueLevelTransition", subj,
                  "Updated catalogue '" + c.catalogue_id + "' v" + c.version + " applied (L" +
                      std::to_string(c.prior_level) + "->L" + std::to_string(c.new_level) +
                      (c.suppressed_set_changed ? ", suppressed feature set changed)" : ")"));
      }
    }
  }

  for (std::size_t i = 0; i < scenario.portrayal_checks.size(); ++i) {
    const auto& p = scenario.portrayal_checks[i];
    const std::string subj = p.check_id.empty() ? ("portrayal#" + std::to_string(i + 1)) : p.check_id;
    bool config_ok = true;

    if (p.check_id.empty()) {
      add_issue(report, IopIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Portrayal check has empty check_id");
      config_ok = false;
    } else if (!seen_ids.insert(p.check_id).second) {
      add_issue(report, IopIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + p.check_id + "'");
      config_ok = false;
    }

    if (p.combination_id.empty()) {
      add_issue(report, IopIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Portrayal check has empty combination_id");
      config_ok = false;
    }
    if (!is_valid_level(p.active_level)) {
      add_issue(report, IopIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "active_level out of range {0,1,2}");
      config_ok = false;
    }

    if (!config_ok) {
      continue;
    }

    bool portrayal_invalid = false;
    if (p.active_level == 2 && !p.level2_notice_shown) {
      add_issue(report, IopIssueSeverity::Invalid, "MissingLevel2UserNotice", subj,
                "Level 2 interoperability active on " + p.combination_id + " without user notification");
      portrayal_invalid = true;
    }

    if (p.observed_interleaving_applied != p.expected_interleaving_applied) {
      add_issue(report, IopIssueSeverity::Invalid, "InteroperabilityPortrayalMismatch", subj,
                "Interleaving mismatch on " + p.combination_id);
      portrayal_invalid = true;
    }
    if (p.observed_substitution_applied != p.expected_substitution_applied) {
      add_issue(report, IopIssueSeverity::Invalid, "InteroperabilityPortrayalMismatch", subj,
                "Feature substitution mismatch on " + p.combination_id);
      portrayal_invalid = true;
    }
    if (p.observed_suppression_applied != p.expected_suppression_applied) {
      add_issue(report, IopIssueSeverity::Invalid, "InteroperabilityPortrayalMismatch", subj,
                "Feature suppression mismatch on " + p.combination_id);
      portrayal_invalid = true;
    }
    if (p.active_level == 1 && p.observed_substitution_applied) {
      add_issue(report, IopIssueSeverity::Invalid, "InteroperabilityPortrayalMismatch", subj,
                "Feature substitution applied at Level 1 on " + p.combination_id + " (forbidden at Level 1)");
      portrayal_invalid = true;
    }

    if (!portrayal_invalid && p.active_level == 2 && p.observed_substitution_applied && p.level2_notice_shown) {
      ++report.level2_active_count;
      add_issue(report, IopIssueSeverity::Warning, "Level2SubstitutionActive", subj,
                "Level 2 feature substitution active on " + p.combination_id + " with user notice shown");
    }
  }

  if (report.invalid_count > 0) {
    report.verdict = IopVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = IopVerdict::Warning;
  } else {
    report.verdict = IopVerdict::Valid;
  }
  return report;
}

bool parse_interop_portrayal_ini(std::string_view text, IopScenario& out, std::string& error) {
  out = IopScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Install, Portrayal };
  Section sec = Section::None;

  std::istringstream iss{std::string(text)};
  std::string line;
  int line_no = 0;

  while (std::getline(iss, line)) {
    ++line_no;
    const std::string t = trim(line);
    if (t.empty() || t[0] == '#' || t[0] == ';') {
      continue;
    }
    if (t.front() == '[' && t.back() == ']') {
      const std::string name = to_lower_ascii(trim(std::string_view(t).substr(1, t.size() - 2)));
      if (name == "scenario") {
        sec = Section::Scenario;
      } else if (name == "install") {
        sec = Section::Install;
        out.install_checks.emplace_back();
      } else if (name == "portrayal") {
        sec = Section::Portrayal;
        out.portrayal_checks.emplace_back();
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown section '[" + name + "]'";
        return false;
      }
      continue;
    }

    const std::size_t eq = t.find('=');
    if (eq == std::string::npos) {
      error = "Line " + std::to_string(line_no) + ": expected key=value";
      return false;
    }
    const std::string key = to_lower_ascii(trim(std::string_view(t).substr(0, eq)));
    const std::string val = trim(std::string_view(t).substr(eq + 1));

    if (sec == Section::Scenario) {
      if (key == "name" || key == "scenario_name") {
        out.scenario_name = val;
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Install) {
      auto& c = out.install_checks.back();
      if (key == "check_id") {
        c.check_id = val;
      } else if (key == "catalogue_id") {
        c.catalogue_id = val;
      } else if (key == "version") {
        c.version = val;
      } else if (key == "issue_date") {
        c.issue_date = val;
      } else if (key == "is_corrupt") {
        if (!parse_bool_strict(val, c.is_corrupt)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for is_corrupt";
          return false;
        }
      } else if (key == "observed_installed") {
        if (!parse_bool_strict(val, c.observed_installed)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for observed_installed";
          return false;
        }
      } else if (key == "user_error_shown") {
        if (!parse_bool_strict(val, c.user_error_shown)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for user_error_shown";
          return false;
        }
      } else if (key == "prior_active_version") {
        c.prior_active_version = val;
      } else if (key == "post_active_version") {
        c.post_active_version = val;
      } else if (key == "post_active_date") {
        c.post_active_date = val;
      } else if (key == "prior_level") {
        if (!parse_int_strict(val, c.prior_level)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for prior_level";
          return false;
        }
      } else if (key == "new_level") {
        if (!parse_int_strict(val, c.new_level)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for new_level";
          return false;
        }
      } else if (key == "suppressed_set_changed") {
        if (!parse_bool_strict(val, c.suppressed_set_changed)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for suppressed_set_changed";
          return false;
        }
      } else if (key == "interleaving_changed") {
        if (!parse_bool_strict(val, c.interleaving_changed)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for interleaving_changed";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [install] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Portrayal) {
      auto& p = out.portrayal_checks.back();
      if (key == "check_id") {
        p.check_id = val;
      } else if (key == "combination_id") {
        p.combination_id = val;
      } else if (key == "active_level") {
        if (!parse_int_strict(val, p.active_level)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for active_level";
          return false;
        }
      } else if (key == "level2_notice_shown") {
        if (!parse_bool_strict(val, p.level2_notice_shown)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for level2_notice_shown";
          return false;
        }
      } else if (key == "expected_interleaving_applied") {
        if (!parse_bool_strict(val, p.expected_interleaving_applied)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for expected_interleaving_applied";
          return false;
        }
      } else if (key == "observed_interleaving_applied") {
        if (!parse_bool_strict(val, p.observed_interleaving_applied)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for observed_interleaving_applied";
          return false;
        }
      } else if (key == "expected_substitution_applied") {
        if (!parse_bool_strict(val, p.expected_substitution_applied)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for expected_substitution_applied";
          return false;
        }
      } else if (key == "observed_substitution_applied") {
        if (!parse_bool_strict(val, p.observed_substitution_applied)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for observed_substitution_applied";
          return false;
        }
      } else if (key == "expected_suppression_applied") {
        if (!parse_bool_strict(val, p.expected_suppression_applied)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for expected_suppression_applied";
          return false;
        }
      } else if (key == "observed_suppression_applied") {
        if (!parse_bool_strict(val, p.observed_suppression_applied)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for observed_suppression_applied";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [portrayal] key '" + key + "'";
        return false;
      }
    } else {
      error = "Line " + std::to_string(line_no) + ": key '" + key + "' outside any section";
      return false;
    }
  }

  return true;
}

bool load_interop_portrayal_file(const std::string& path, IopScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    error = "Failed to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_interop_portrayal_ini(oss.str(), out, error);
}

std::string format_interop_portrayal_summary(const InteropPortrayalReport& report) {
  std::ostringstream oss;
  oss << "S-164 Interoperability Portrayal Report\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << iop_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Checks: install=" << report.install_check_count
      << ", portrayal=" << report.portrayal_check_count
      << " | CorruptRejected=" << report.corrupt_rejected_count
      << " | Level2Active=" << report.level2_active_count
      << " | Transitions=" << report.transition_count << "\n";
  if (!report.issues.empty()) {
    oss << "Issues:\n";
    for (const auto& issue : report.issues) {
      oss << "  [" << (issue.severity == IopIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
          << issue.code << " (" << issue.subject << "): " << issue.message << "\n";
    }
  }
  return oss.str();
}

} // namespace s100
