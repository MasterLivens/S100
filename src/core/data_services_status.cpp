#include "s100/data_services_status.hpp"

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

bool parse_cancel_mode(std::string_view val, DssCancelMode& out) {
  const std::string low = to_lower_copy(trim_copy(val));
  if (low == "cancelonly" || low == "cancel_only" || low == "cancel") {
    out = DssCancelMode::CancelOnly;
    return true;
  }
  if (low == "filelesscancelreplace" || low == "fileless_cancel_replace" || low == "fileless") {
    out = DssCancelMode::FilelessCancelReplace;
    return true;
  }
  if (low == "updatecancelreplace" || low == "update_cancel_replace" || low == "update") {
    out = DssCancelMode::UpdateCancelReplace;
    return true;
  }
  return false;
}

bool parse_product_type(std::string_view val, DssProductType& out) {
  const std::string low = to_lower_copy(trim_copy(val));
  if (low == "encs101" || low == "enc_s101" || low == "enc" || low == "s101") {
    out = DssProductType::EncS101;
    return true;
  }
  if (low == "enp") {
    out = DssProductType::Enp;
    return true;
  }
  return false;
}

bool parse_revision_status(std::string_view val, DssRevisionStatus& out) {
  const std::string low = to_lower_copy(trim_copy(val));
  if (low == "uptodate" || low == "up_to_date" || low == "up-to-date") {
    out = DssRevisionStatus::UpToDate;
    return true;
  }
  if (low == "outofdate" || low == "out_of_date" || low == "out-of-date") {
    out = DssRevisionStatus::OutOfDate;
    return true;
  }
  if (low == "unknown") {
    out = DssRevisionStatus::Unknown;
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

void add_issue(DataServicesStatusReport& report, DssIssueSeverity sev,
               const std::string& code, const std::string& subject,
               const std::string& message) {
  report.issues.push_back(DssValidationIssue{sev, code, subject, message});
  if (sev == DssIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
}

}  // namespace

const char* dss_verdict_name(DssVerdict v) {
  switch (v) {
    case DssVerdict::Valid:
      return "Valid";
    case DssVerdict::Warning:
      return "Warning";
    case DssVerdict::Invalid:
      return "Invalid";
  }
  return "Unknown";
}

const char* dss_cancel_mode_name(DssCancelMode m) {
  switch (m) {
    case DssCancelMode::CancelOnly:
      return "CancelOnly";
    case DssCancelMode::FilelessCancelReplace:
      return "FilelessCancelReplace";
    case DssCancelMode::UpdateCancelReplace:
      return "UpdateCancelReplace";
  }
  return "Unknown";
}

const char* dss_product_name(DssProductType p) {
  switch (p) {
    case DssProductType::EncS101:
      return "EncS101";
    case DssProductType::Enp:
      return "Enp";
  }
  return "Unknown";
}

const char* dss_revision_status_name(DssRevisionStatus s) {
  switch (s) {
    case DssRevisionStatus::UpToDate:
      return "UpToDate";
    case DssRevisionStatus::OutOfDate:
      return "OutOfDate";
    case DssRevisionStatus::Unknown:
      return "Unknown";
  }
  return "Unknown";
}

DssScenario builtin_s164_data_services_status_scenario() {
  DssScenario sc;
  sc.scenario_name = "S-164 §2.9-§2.10 Data Services & Status Reference";

  // §2.9.1 CancelledDatasets & §2.9.2 CancelReplace
  sc.cancellation_checks.push_back(DssCancellationCheck{
      "CAN-WARN", "101GB00280200", DssCancelMode::CancelOnly, true, true, true, {}, {}});
  sc.cancellation_checks.push_back(DssCancellationCheck{
      "CAN-FLS", "101GB00380620", DssCancelMode::FilelessCancelReplace, true, false, false,
      {"101GB00383710", "101GB00383720"}, {"101GB00383720", "101GB00383710"}});
  sc.cancellation_checks.push_back(DssCancellationCheck{
      "CAN-UPD", "101GB00380720", DssCancelMode::UpdateCancelReplace, true, false, false,
      {"101GB00389320"}, {"101GB00389320"}});

  // §2.9.3 Reissues, §2.9.4 ECDISManagement, §2.9.5 SupplementaryFiles
  sc.reissue_support_checks.push_back(DssReissueSupportCheck{
      "REIS-NEW", "101GB0050162D", false, true, true, false, true, true});
  sc.reissue_support_checks.push_back(DssReissueSupportCheck{
      "REIS-SUP", "101GB00303040", true, true, true, true, true, true});

  // §2.10.1-§2.10.4 UpdateStatusReport ENC/ENP, Missing & Multiple Revision Info
  sc.status_report_checks.push_back(DssStatusReportCheck{
      "USR-ENC", "101GB00303040", DssProductType::EncS101, DssProductType::EncS101,
      true, true, true, true, false, DssRevisionStatus::UpToDate, DssRevisionStatus::UpToDate});
  sc.status_report_checks.push_back(DssStatusReportCheck{
      "USR-ENP", "ENP-PORT-01", DssProductType::Enp, DssProductType::Enp,
      false, false, true, true, true, DssRevisionStatus::OutOfDate, DssRevisionStatus::OutOfDate});
  sc.status_report_checks.push_back(DssStatusReportCheck{
      "USR-UNK", "101GB00401100", DssProductType::EncS101, DssProductType::EncS101,
      false, true, true, false, false, DssRevisionStatus::Unknown, DssRevisionStatus::Unknown});

  return sc;
}

DataServicesStatusReport evaluate_data_services_status(const DssScenario& scenario) {
  DataServicesStatusReport report;
  report.scenario_name = scenario.scenario_name;
  report.cancellation_check_count = static_cast<int>(scenario.cancellation_checks.size());
  report.reissue_support_check_count = static_cast<int>(scenario.reissue_support_checks.size());
  report.status_report_check_count = static_cast<int>(scenario.status_report_checks.size());

  const bool all_empty = scenario.cancellation_checks.empty() &&
                         scenario.reissue_support_checks.empty() &&
                         scenario.status_report_checks.empty();
  if (all_empty) {
    add_issue(report, DssIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario must contain at least one data services or status report check.");
  }

  std::unordered_set<std::string> seen_ids;
  auto register_id = [&](const std::string& id, const char* kind) {
    if (id.empty()) {
      add_issue(report, DssIssueSeverity::Invalid, "InvalidScenarioConfig", kind,
                std::string("Empty check_id in ") + kind + " check.");
      return;
    }
    if (!seen_ids.insert(id).second) {
      add_issue(report, DssIssueSeverity::Invalid, "InvalidScenarioConfig", id,
                "Duplicate check_id '" + id + "'.");
    }
  };

  // §2.9.1 & §2.9.2 Cancellation & CancelReplace
  for (const auto& cc : scenario.cancellation_checks) {
    const std::string subj = cc.check_id.empty() ? "cancellation" : cc.check_id;
    register_id(cc.check_id, "cancellation");
    if (cc.cell_name.empty()) {
      add_issue(report, DssIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "cell_name must be non-empty.");
      continue;
    }

    if (!cc.cancellation_reported) {
      add_issue(report, DssIssueSeverity::Invalid, "CancelledCellComplianceViolation", subj,
                "Cancellation of cell '" + cc.cell_name + "' was not reported.");
    }
    if (cc.mode == DssCancelMode::CancelOnly && cc.displayed_in_ecdis) {
      if (!cc.s63_warning_shown) {
        add_issue(report, DssIssueSeverity::Invalid, "CancelledCellComplianceViolation", subj,
                  "Cancelled cell '" + cc.cell_name + "' displayed without mandatory S-63 warning.");
      } else if (cc.cancellation_reported) {
        ++report.cancelled_with_warning_count;
        add_issue(report, DssIssueSeverity::Warning, "CancelledCellDisplayedWithWarning", subj,
                  "Cancelled cell '" + cc.cell_name + "' retained on display with S-63 warning.");
      }
    }
    if (cc.mode != DssCancelMode::CancelOnly) {
      const auto exp = normalize_set(cc.expected_replacements);
      const auto rep = normalize_set(cc.reported_replacements);
      if (exp.empty() || exp != rep) {
        add_issue(report, DssIssueSeverity::Invalid, "CancelReplaceReportIncomplete", subj,
                  "CancelReplace replacement set mismatch or empty for cell '" + cc.cell_name + "'.");
      }
    }
  }

  // §2.9.3 - §2.9.5 Reissues & Supplementary Files
  for (const auto& rs : scenario.reissue_support_checks) {
    const std::string subj = rs.check_id.empty() ? "reissue_support" : rs.check_id;
    register_id(rs.check_id, "reissue_support");
    if (rs.cell_name.empty()) {
      add_issue(report, DssIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "cell_name must be non-empty.");
      continue;
    }
    if (!rs.reissue_installed || !rs.subsequent_update_applied ||
        (rs.has_supplementary_update && (!rs.supplementary_replaced || !rs.references_intact))) {
      add_issue(report, DssIssueSeverity::Invalid, "ReissueOrSupplementaryFailure", subj,
                "Reissue, subsequent update continuity, or supplementary file replacement failed for '" +
                    rs.cell_name + "'.");
    }
  }

  // §2.10.1 - §2.10.4 Update Status Report
  for (const auto& sr : scenario.status_report_checks) {
    const std::string subj = sr.check_id.empty() ? "status_report" : sr.check_id;
    register_id(sr.check_id, "status_report");
    if (sr.cell_name.empty()) {
      add_issue(report, DssIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "cell_name must be non-empty.");
      continue;
    }

    const bool expected_included =
        (sr.product_type == sr.filter_product) && (!sr.route_filter_active || sr.intersects_route);
    if (sr.included_in_report != expected_included) {
      add_issue(report, DssIssueSeverity::Invalid, "StatusReportFilterOrRevisionViolation", subj,
                "Product/route filter inclusion mismatch for '" + sr.cell_name + "'.");
    }

    if (!sr.revision_info_present) {
      if (sr.observed_status != DssRevisionStatus::Unknown) {
        add_issue(report, DssIssueSeverity::Invalid, "StatusReportFilterOrRevisionViolation", subj,
                  "Missing revision info for '" + sr.cell_name + "' must be reported as Unknown.");
      } else {
        ++report.unknown_revision_count;
        add_issue(report, DssIssueSeverity::Warning, "MissingRevisionMarkedUnknown", subj,
                  "Cell '" + sr.cell_name + "' lacks revision baseline and is marked Unknown.");
      }
    } else if (sr.included_in_report) {
      if (sr.observed_status != sr.expected_status) {
        add_issue(report, DssIssueSeverity::Invalid, "StatusReportFilterOrRevisionViolation", subj,
                  "Observed revision status mismatch for '" + sr.cell_name + "'.");
      } else if (sr.multiple_revision_sources) {
        ++report.multiple_revision_count;
        add_issue(report, DssIssueSeverity::Warning, "MultipleRevisionIndependentBaseline", subj,
                  "Multiple revision sources evaluated independently for '" + sr.cell_name + "'.");
      }
    }
  }

  if (report.invalid_count > 0) {
    report.verdict = DssVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = DssVerdict::Warning;
  } else {
    report.verdict = DssVerdict::Valid;
  }
  return report;
}

bool parse_data_services_status_ini(std::string_view text, DssScenario& out, std::string& error) {
  out = DssScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Cancellation, ReissueSupport, StatusReport };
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
      } else if (sec == "cancellation") {
        current = Section::Cancellation;
        out.cancellation_checks.emplace_back();
      } else if (sec == "reissue_support") {
        current = Section::ReissueSupport;
        out.reissue_support_checks.emplace_back();
      } else if (sec == "status_report") {
        current = Section::StatusReport;
        out.status_report_checks.emplace_back();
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
    } else if (current == Section::Cancellation) {
      auto& cc = out.cancellation_checks.back();
      if (key == "check_id" || key == "id") {
        cc.check_id = val;
      } else if (key == "cell_name") {
        cc.cell_name = val;
      } else if (key == "mode") {
        if (!parse_cancel_mode(val, cc.mode)) {
          error = "Line " + std::to_string(line_no) + ": invalid mode '" + val + "'";
          return false;
        }
      } else if (key == "cancellation_reported") {
        if (!parse_bool(val, cc.cancellation_reported)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for cancellation_reported";
          return false;
        }
      } else if (key == "displayed_in_ecdis") {
        if (!parse_bool(val, cc.displayed_in_ecdis)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for displayed_in_ecdis";
          return false;
        }
      } else if (key == "s63_warning_shown") {
        if (!parse_bool(val, cc.s63_warning_shown)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for s63_warning_shown";
          return false;
        }
      } else if (key == "expected_replacements") {
        cc.expected_replacements = split_csv(val);
      } else if (key == "reported_replacements") {
        cc.reported_replacements = split_csv(val);
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown cancellation key '" + key + "'";
        return false;
      }
    } else if (current == Section::ReissueSupport) {
      auto& rs = out.reissue_support_checks.back();
      if (key == "check_id" || key == "id") {
        rs.check_id = val;
      } else if (key == "cell_name") {
        rs.cell_name = val;
      } else if (key == "has_prior_history") {
        if (!parse_bool(val, rs.has_prior_history)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for has_prior_history";
          return false;
        }
      } else if (key == "reissue_installed") {
        if (!parse_bool(val, rs.reissue_installed)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for reissue_installed";
          return false;
        }
      } else if (key == "subsequent_update_applied") {
        if (!parse_bool(val, rs.subsequent_update_applied)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for subsequent_update_applied";
          return false;
        }
      } else if (key == "has_supplementary_update") {
        if (!parse_bool(val, rs.has_supplementary_update)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for has_supplementary_update";
          return false;
        }
      } else if (key == "supplementary_replaced") {
        if (!parse_bool(val, rs.supplementary_replaced)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for supplementary_replaced";
          return false;
        }
      } else if (key == "references_intact") {
        if (!parse_bool(val, rs.references_intact)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for references_intact";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown reissue_support key '" + key + "'";
        return false;
      }
    } else if (current == Section::StatusReport) {
      auto& sr = out.status_report_checks.back();
      if (key == "check_id" || key == "id") {
        sr.check_id = val;
      } else if (key == "cell_name") {
        sr.cell_name = val;
      } else if (key == "product_type") {
        if (!parse_product_type(val, sr.product_type)) {
          error = "Line " + std::to_string(line_no) + ": invalid product_type '" + val + "'";
          return false;
        }
      } else if (key == "filter_product") {
        if (!parse_product_type(val, sr.filter_product)) {
          error = "Line " + std::to_string(line_no) + ": invalid filter_product '" + val + "'";
          return false;
        }
      } else if (key == "route_filter_active") {
        if (!parse_bool(val, sr.route_filter_active)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for route_filter_active";
          return false;
        }
      } else if (key == "intersects_route") {
        if (!parse_bool(val, sr.intersects_route)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for intersects_route";
          return false;
        }
      } else if (key == "included_in_report") {
        if (!parse_bool(val, sr.included_in_report)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for included_in_report";
          return false;
        }
      } else if (key == "revision_info_present") {
        if (!parse_bool(val, sr.revision_info_present)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for revision_info_present";
          return false;
        }
      } else if (key == "multiple_revision_sources") {
        if (!parse_bool(val, sr.multiple_revision_sources)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for multiple_revision_sources";
          return false;
        }
      } else if (key == "expected_status") {
        if (!parse_revision_status(val, sr.expected_status)) {
          error = "Line " + std::to_string(line_no) + ": invalid expected_status '" + val + "'";
          return false;
        }
      } else if (key == "observed_status") {
        if (!parse_revision_status(val, sr.observed_status)) {
          error = "Line " + std::to_string(line_no) + ": invalid observed_status '" + val + "'";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown status_report key '" + key + "'";
        return false;
      }
    }
  }

  return true;
}

bool load_data_services_status_file(const std::string& path, DssScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Failed to open data services status file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_data_services_status_ini(oss.str(), out, error);
}

std::string format_data_services_status_summary(const DataServicesStatusReport& report) {
  std::ostringstream oss;
  oss << "Data Services & Status (IHO S-164 §2.9-§2.10)\n";
  oss << "Scenario: " << (report.scenario_name.empty() ? "(unnamed)" : report.scenario_name) << "\n";
  oss << "Verdict: " << dss_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Checks: cancellation=" << report.cancellation_check_count
      << " reissue_support=" << report.reissue_support_check_count
      << " status_report=" << report.status_report_check_count << "\n";
  oss << "Counters: cancelled_warn=" << report.cancelled_with_warning_count
      << " unknown_rev=" << report.unknown_revision_count
      << " multi_rev=" << report.multiple_revision_count << "\n";
  for (const auto& iss : report.issues) {
    oss << "  [" << (iss.severity == DssIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
        << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
  }
  return oss.str();
}

}  // namespace s100
