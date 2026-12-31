#include "s100/multi_provider_permits.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <unordered_set>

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
  std::string out;
  out.reserve(sv.size());
  for (char c : sv) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

bool parse_bool(std::string_view val, bool& out) {
  const std::string low = to_lower_copy(trim_copy(val));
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

std::vector<std::string> split_csv(std::string_view val) {
  std::vector<std::string> result;
  std::size_t start = 0;
  while (start <= val.size()) {
    const std::size_t comma = val.find(',', start);
    const std::string_view part = (comma == std::string_view::npos)
                                      ? val.substr(start)
                                      : val.substr(start, comma - start);
    const std::string trimmed = trim_copy(part);
    if (!trimmed.empty()) {
      result.push_back(trimmed);
    }
    if (comma == std::string_view::npos) {
      break;
    }
    start = comma + 1;
  }
  return result;
}

std::vector<std::string> normalize_set(const std::vector<std::string>& items) {
  std::vector<std::string> out;
  out.reserve(items.size());
  for (const auto& s : items) {
    const std::string t = trim_copy(s);
    if (!t.empty()) {
      out.push_back(t);
    }
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

std::vector<std::string> normalize_union(const std::vector<std::string>& a,
                                         const std::vector<std::string>& b) {
  std::vector<std::string> combined;
  combined.reserve(a.size() + b.size());
  combined.insert(combined.end(), a.begin(), a.end());
  combined.insert(combined.end(), b.begin(), b.end());
  return normalize_set(combined);
}

void add_issue(MultiProviderPermitsReport& report, MppIssueSeverity sev,
               const std::string& code, const std::string& subject,
               const std::string& message) {
  report.issues.push_back(MppValidationIssue{sev, code, subject, message});
  if (sev == MppIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
}

}  // namespace

const char* mpp_verdict_name(MppVerdict v) {
  switch (v) {
    case MppVerdict::Valid:
      return "Valid";
    case MppVerdict::Warning:
      return "Warning";
    case MppVerdict::Invalid:
      return "Invalid";
  }
  return "Unknown";
}

MppScenario builtin_s164_multi_provider_permits_scenario() {
  MppScenario sc;
  sc.scenario_name = "S-164 §2.8 Multi-Provider Permits Reference";

  // §2.8.1 DataManagement (DS1 & DS2 isolated permit stores + shared cell 101GB00283000)
  sc.isolation_checks.push_back(MppProviderIsolationCheck{
      "ISO-DS1", "DS1", "101GB00283000", "CERT-DS1-SA", "CERT-DS1-SA", true, true, true, true});
  sc.isolation_checks.push_back(MppProviderIsolationCheck{
      "ISO-DS2", "DS2", "101GB00283000", "CERT-DS2-SA", "CERT-DS2-SA", true, true, true, true});
  sc.isolation_checks.push_back(MppProviderIsolationCheck{
      "ISO-DS2-EX", "DS2", "101GB00289900", "CERT-DS2-SA", "CERT-DS2-SA", true, false, true, true});

  // §2.8.2 AdditionalPermits (merge 101GB00255000 & 101GB00270000 into DS1 - GB)
  sc.additional_permit_checks.push_back(MppAdditionalPermitsCheck{
      "ADD-DS1", "DS1 - GB", "DS1 - GB",
      {"101GB00283000"},
      {"101GB00255000", "101GB00270000"},
      {"101GB00255000", "101GB00270000", "101GB00283000"}});

  // §2.8.3 ProviderChange (valid switch + unlicensed target rejection)
  sc.provider_change_checks.push_back(MppProviderChangeCheck{
      "SW-OK", "DS1", "DS2", false, true, true, false, ""});
  sc.provider_change_checks.push_back(MppProviderChangeCheck{
      "SW-NOPERM", "DS1", "DS2", false, false, false, true,
      "no valid permits available for this data provider"});

  return sc;
}

MultiProviderPermitsReport evaluate_multi_provider_permits(const MppScenario& scenario) {
  MultiProviderPermitsReport report;
  report.scenario_name = scenario.scenario_name;
  report.isolation_check_count = static_cast<int>(scenario.isolation_checks.size());
  report.additional_permit_check_count = static_cast<int>(scenario.additional_permit_checks.size());
  report.provider_change_check_count = static_cast<int>(scenario.provider_change_checks.size());

  const bool all_empty = scenario.isolation_checks.empty() &&
                         scenario.additional_permit_checks.empty() &&
                         scenario.provider_change_checks.empty();
  if (all_empty) {
    add_issue(report, MppIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario must contain at least one multi-provider permit check.");
  }

  std::unordered_set<std::string> seen_ids;
  auto register_id = [&](const std::string& id, const char* kind) {
    if (id.empty()) {
      add_issue(report, MppIssueSeverity::Invalid, "InvalidScenarioConfig", kind,
                std::string("Empty check_id in ") + kind + " check.");
      return;
    }
    if (!seen_ids.insert(id).second) {
      add_issue(report, MppIssueSeverity::Invalid, "InvalidScenarioConfig", id,
                "Duplicate check_id '" + id + "'.");
    }
  };

  // §2.8.1 Provider isolation checks
  for (const auto& ic : scenario.isolation_checks) {
    const std::string subj = ic.check_id.empty() ? "isolation" : ic.check_id;
    register_id(ic.check_id, "isolation");
    if (ic.provider_id.empty() || ic.cell_name.empty()) {
      add_issue(report, MppIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "provider_id and cell_name must be non-empty.");
      continue;
    }
    const bool iso_ok = ic.permit_store_isolated &&
                        !ic.expected_cert_id.empty() &&
                        ic.used_cert_id == ic.expected_cert_id &&
                        ic.metadata_preserved &&
                        ic.decryption_succeeded;
    if (!iso_ok) {
      add_issue(report, MppIssueSeverity::Invalid, "ProviderIsolationViolation", subj,
                "Provider isolation, certificate match, metadata integrity, or decryption failed for '" +
                    ic.cell_name + "' under " + ic.provider_id + ".");
    } else if (ic.shared_across_providers) {
      ++report.shared_cell_isolated_count;
      add_issue(report, MppIssueSeverity::Warning, "SharedCellIsolatedAcrossProviders", subj,
                "Shared cell '" + ic.cell_name + "' isolated and decrypted under " + ic.provider_id + ".");
    }
  }

  // §2.8.2 Additional permits checks
  for (const auto& ap : scenario.additional_permit_checks) {
    const std::string subj = ap.check_id.empty() ? "additional_permits" : ap.check_id;
    register_id(ap.check_id, "additional_permits");
    if (ap.target_provider_id.empty()) {
      add_issue(report, MppIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "target_provider_id must be non-empty.");
      continue;
    }
    const auto added = normalize_set(ap.added_cells);
    const auto expected_union = normalize_union(ap.existing_cells, ap.added_cells);
    const auto actual_result = normalize_set(ap.resulting_cells);
    if (ap.applied_provider_id != ap.target_provider_id || added.empty() ||
        actual_result != expected_union) {
      add_issue(report, MppIssueSeverity::Invalid, "AdditionalPermitsMergeViolation", subj,
                "Additional permits merge mismatch or provider mismatch for '" +
                    ap.target_provider_id + "'.");
    } else {
      ++report.permit_merge_expanded_count;
      add_issue(report, MppIssueSeverity::Warning, "AdditionalPermitsMergedToProvider", subj,
                "Additional permits losslessly merged into '" + ap.target_provider_id + "'.");
    }
  }

  // §2.8.3 Provider change checks
  for (const auto& pc : scenario.provider_change_checks) {
    const std::string subj = pc.check_id.empty() ? "provider_change" : pc.check_id;
    register_id(pc.check_id, "provider_change");
    if (pc.from_provider_id.empty() || pc.to_provider_id.empty()) {
      add_issue(report, MppIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "from_provider_id and to_provider_id must be non-empty.");
      continue;
    }
    if (pc.shared_cells_corrupted) {
      add_issue(report, MppIssueSeverity::Invalid, "ProviderSwitchCorruption", subj,
                "Shared cells were corrupted during switch from " + pc.from_provider_id +
                    " to " + pc.to_provider_id + ".");
    }
    if (!pc.target_has_valid_permits) {
      const std::string low_prompt = to_lower_copy(pc.prompt_text);
      const bool has_phrase = low_prompt.find("no valid permits") != std::string::npos;
      if (pc.load_allowed || !pc.no_permit_prompt_shown || !has_phrase) {
        add_issue(report, MppIssueSeverity::Invalid, "UnlicensedProviderLoadViolation", subj,
                  "Unlicensed provider '" + pc.to_provider_id +
                      "' must reject load and show 'no valid permits' prompt.");
      } else {
        ++report.unlicensed_load_blocked_count;
        add_issue(report, MppIssueSeverity::Warning, "UnlicensedProviderLoadRejected", subj,
                  "Unlicensed provider '" + pc.to_provider_id + "' load rejected with prompt.");
      }
    } else if (!pc.load_allowed) {
      add_issue(report, MppIssueSeverity::Invalid, "UnlicensedProviderLoadViolation", subj,
                "Licensed provider '" + pc.to_provider_id + "' load was unexpectedly rejected.");
    }
  }

  if (report.invalid_count > 0) {
    report.verdict = MppVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = MppVerdict::Warning;
  } else {
    report.verdict = MppVerdict::Valid;
  }
  return report;
}

bool parse_multi_provider_permits_ini(std::string_view text, MppScenario& out, std::string& error) {
  out = MppScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Isolation, AdditionalPermits, ProviderChange };
  Section current = Section::None;

  std::istringstream iss{std::string(text)};
  std::string raw_line;
  int line_no = 0;

  while (std::getline(iss, raw_line)) {
    ++line_no;
    std::string line = trim_copy(raw_line);
    if (line.empty() || line[0] == '#' || line[0] == ';') {
      continue;
    }
    if (line.front() == '[' && line.back() == ']') {
      const std::string sec = to_lower_copy(trim_copy(std::string_view(line).substr(1, line.size() - 2)));
      if (sec == "scenario") {
        current = Section::Scenario;
      } else if (sec == "isolation") {
        current = Section::Isolation;
        out.isolation_checks.emplace_back();
      } else if (sec == "additional_permits") {
        current = Section::AdditionalPermits;
        out.additional_permit_checks.emplace_back();
      } else if (sec == "provider_change") {
        current = Section::ProviderChange;
        out.provider_change_checks.emplace_back();
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown section [" + sec + "]";
        return false;
      }
      continue;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos) {
      error = "Line " + std::to_string(line_no) + ": expected key=value";
      return false;
    }
    const std::string key = to_lower_copy(trim_copy(std::string_view(line).substr(0, eq)));
    const std::string val = trim_copy(std::string_view(line).substr(eq + 1));

    if (current == Section::None) {
      error = "Line " + std::to_string(line_no) + ": key outside section";
      return false;
    }

    if (current == Section::Scenario) {
      if (key == "name" || key == "scenario_name") {
        out.scenario_name = val;
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown scenario key '" + key + "'";
        return false;
      }
    } else if (current == Section::Isolation) {
      auto& ic = out.isolation_checks.back();
      if (key == "check_id" || key == "id") {
        ic.check_id = val;
      } else if (key == "provider_id") {
        ic.provider_id = val;
      } else if (key == "cell_name") {
        ic.cell_name = val;
      } else if (key == "expected_cert_id") {
        ic.expected_cert_id = val;
      } else if (key == "used_cert_id") {
        ic.used_cert_id = val;
      } else if (key == "permit_store_isolated") {
        if (!parse_bool(val, ic.permit_store_isolated)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for permit_store_isolated";
          return false;
        }
      } else if (key == "shared_across_providers") {
        if (!parse_bool(val, ic.shared_across_providers)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for shared_across_providers";
          return false;
        }
      } else if (key == "metadata_preserved") {
        if (!parse_bool(val, ic.metadata_preserved)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for metadata_preserved";
          return false;
        }
      } else if (key == "decryption_succeeded") {
        if (!parse_bool(val, ic.decryption_succeeded)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for decryption_succeeded";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown isolation key '" + key + "'";
        return false;
      }
    } else if (current == Section::AdditionalPermits) {
      auto& ap = out.additional_permit_checks.back();
      if (key == "check_id" || key == "id") {
        ap.check_id = val;
      } else if (key == "target_provider_id") {
        ap.target_provider_id = val;
      } else if (key == "applied_provider_id") {
        ap.applied_provider_id = val;
      } else if (key == "existing_cells") {
        ap.existing_cells = split_csv(val);
      } else if (key == "added_cells") {
        ap.added_cells = split_csv(val);
      } else if (key == "resulting_cells") {
        ap.resulting_cells = split_csv(val);
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown additional_permits key '" + key + "'";
        return false;
      }
    } else if (current == Section::ProviderChange) {
      auto& pc = out.provider_change_checks.back();
      if (key == "check_id" || key == "id") {
        pc.check_id = val;
      } else if (key == "from_provider_id") {
        pc.from_provider_id = val;
      } else if (key == "to_provider_id") {
        pc.to_provider_id = val;
      } else if (key == "shared_cells_corrupted") {
        if (!parse_bool(val, pc.shared_cells_corrupted)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for shared_cells_corrupted";
          return false;
        }
      } else if (key == "target_has_valid_permits") {
        if (!parse_bool(val, pc.target_has_valid_permits)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for target_has_valid_permits";
          return false;
        }
      } else if (key == "load_allowed") {
        if (!parse_bool(val, pc.load_allowed)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for load_allowed";
          return false;
        }
      } else if (key == "no_permit_prompt_shown") {
        if (!parse_bool(val, pc.no_permit_prompt_shown)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for no_permit_prompt_shown";
          return false;
        }
      } else if (key == "prompt_text") {
        pc.prompt_text = val;
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown provider_change key '" + key + "'";
        return false;
      }
    }
  }

  return true;
}

bool load_multi_provider_permits_file(const std::string& path, MppScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Failed to open multi-provider permits file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_multi_provider_permits_ini(oss.str(), out, error);
}

std::string format_multi_provider_permits_summary(const MultiProviderPermitsReport& report) {
  std::ostringstream oss;
  oss << "Multi-Provider Permits (IHO S-164 §2.8)\n";
  oss << "Scenario: " << (report.scenario_name.empty() ? "(unnamed)" : report.scenario_name) << "\n";
  oss << "Verdict: " << mpp_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Checks: isolation=" << report.isolation_check_count
      << " additional_permits=" << report.additional_permit_check_count
      << " provider_change=" << report.provider_change_check_count << "\n";
  oss << "Counters: shared_isolated=" << report.shared_cell_isolated_count
      << " permit_merged=" << report.permit_merge_expanded_count
      << " unlicensed_blocked=" << report.unlicensed_load_blocked_count << "\n";
  for (const auto& iss : report.issues) {
    oss << "  [" << (iss.severity == MppIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
        << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
  }
  return oss.str();
}

}  // namespace s100
