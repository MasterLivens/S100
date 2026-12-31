#include "s100/senc_permit_lifecycle.hpp"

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

void add_issue(SencPermitLifecycleReport& report,
               SplIssueSeverity severity,
               std::string code,
               std::string subject,
               std::string message) {
  if (severity == SplIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
  report.issues.push_back(SplValidationIssue{
      severity, std::move(code), std::move(subject), std::move(message)});
}

} // namespace

const char* spl_verdict_name(SplVerdict v) {
  switch (v) {
    case SplVerdict::Valid: return "Valid";
    case SplVerdict::Warning: return "Warning";
    case SplVerdict::Invalid: return "Invalid";
  }
  return "Unknown";
}

SplScenario builtin_s164_senc_permit_lifecycle_scenario() {
  SplScenario s;
  s.scenario_name = "IHO S-164 §2.5–§2.7 SENC & Permit Lifecycle Reference Suite";

  // 1. SENC delivery checks (§2.5)
  {
    SplSencDeliveryCheck c;
    c.check_id = "SENC-UPD";
    c.stage_name = "SENC_Update1";
    c.senc_delivery_enabled = true;
    c.result_matches_enc_update = true;
    c.update_mechanism_at_least_enc = true;
    s.senc_checks.push_back(std::move(c));
  }
  {
    SplSencDeliveryCheck c;
    c.check_id = "SENC-OFF";
    c.stage_name = "SENC_Disabled";
    c.senc_delivery_enabled = false;
    c.result_matches_enc_update = true;
    c.update_mechanism_at_least_enc = true;
    s.senc_checks.push_back(std::move(c));
  }

  // 2. Permit lifecycle checks (§2.5.2 & §2.5.6)
  {
    SplPermitLifecycleCheck p;
    p.check_id = "PRM-OK";
    p.cell_name = "101GB00280100";
    p.days_until_expiry = 120;
    p.is_new_install = true;
    p.load_allowed = true;
    p.error_code_reported = false;
    p.expiry_warning_shown = false;
    s.permit_checks.push_back(std::move(p));
  }
  {
    SplPermitLifecycleCheck p;
    p.check_id = "PRM-EXP15";
    p.cell_name = "101GB00280200";
    p.days_until_expiry = 15;
    p.is_new_install = false;
    p.load_allowed = true;
    p.error_code_reported = false;
    p.expiry_warning_shown = true;
    s.permit_checks.push_back(std::move(p));
  }
  {
    SplPermitLifecycleCheck p;
    p.check_id = "PRM-EXPD";
    p.cell_name = "101GB00280300";
    p.days_until_expiry = -5;
    p.is_new_install = true;
    p.load_allowed = false;
    p.error_code_reported = true;
    p.expiry_warning_shown = true;
    s.permit_checks.push_back(std::move(p));
  }
  {
    SplPermitLifecycleCheck p;
    p.check_id = "PRM-CRC";
    p.cell_name = "101GB00280400";
    p.crc_valid = false;
    p.cell_key_matches = false;
    p.days_until_expiry = 90;
    p.is_new_install = true;
    p.load_allowed = false;
    p.error_code_reported = true;
    p.expiry_warning_shown = false;
    s.permit_checks.push_back(std::move(p));
  }

  // 3. SA certificate checks (§2.5.4)
  {
    SplSaCertificateCheck sa;
    sa.check_id = "SA-UPD";
    sa.cert_label = "IHO_SA_2026";
    sa.preinstalled_cert_present = true;
    sa.format_valid = true;
    sa.expired = false;
    sa.is_certificate_update = true;
    sa.verification_allowed = true;
    sa.clear_error_reported = false;
    sa.updated_cert_active = true;
    s.sa_cert_checks.push_back(std::move(sa));
  }
  {
    SplSaCertificateCheck sa;
    sa.check_id = "SA-EXP";
    sa.cert_label = "SA_Expired";
    sa.preinstalled_cert_present = true;
    sa.format_valid = true;
    sa.expired = true;
    sa.is_certificate_update = false;
    sa.verification_allowed = false;
    sa.clear_error_reported = true;
    sa.updated_cert_active = false;
    s.sa_cert_checks.push_back(std::move(sa));
  }

  return s;
}

SencPermitLifecycleReport evaluate_senc_permit_lifecycle(const SplScenario& scenario) {
  SencPermitLifecycleReport report;
  report.scenario_name =
      scenario.scenario_name.empty() ? "Unnamed SENC & Permit Lifecycle Scenario" : scenario.scenario_name;
  report.senc_check_count = static_cast<int>(scenario.senc_checks.size());
  report.permit_check_count = static_cast<int>(scenario.permit_checks.size());
  report.sa_cert_check_count = static_cast<int>(scenario.sa_cert_checks.size());

  if (scenario.senc_checks.empty() && scenario.permit_checks.empty() && scenario.sa_cert_checks.empty()) {
    add_issue(report, SplIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario contains no senc_checks, permit_checks, or sa_cert_checks");
    report.verdict = SplVerdict::Invalid;
    return report;
  }

  std::set<std::string> seen_ids;

  // 1. SENC delivery checks
  for (std::size_t i = 0; i < scenario.senc_checks.size(); ++i) {
    const auto& c = scenario.senc_checks[i];
    const std::string id = trim_copy(c.check_id);
    const std::string subj = id.empty() ? ("senc[" + std::to_string(i) + "]") : id;

    if (id.empty()) {
      add_issue(report, SplIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "SENC check_id must not be empty");
    } else if (!seen_ids.insert(id).second) {
      add_issue(report, SplIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + id + "'");
    }
    if (trim_copy(c.stage_name).empty()) {
      add_issue(report, SplIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "SENC stage_name must not be empty");
    }

    if (!c.senc_delivery_enabled) {
      add_issue(report, SplIssueSeverity::Warning, "SaCertificateUpdatedOrSencSkipped", subj,
                "SENC delivery disabled for '" + c.stage_name + "'; SENC check skipped");
    } else if (!c.result_matches_enc_update || !c.update_mechanism_at_least_enc) {
      add_issue(report, SplIssueSeverity::Invalid, "SencDeliveryEquivalenceViolation", subj,
                "SENC delivery '" + c.stage_name + "' failed ENC equivalence or degraded update mechanism");
    }
  }

  // 2. Permit lifecycle checks
  for (std::size_t i = 0; i < scenario.permit_checks.size(); ++i) {
    const auto& p = scenario.permit_checks[i];
    const std::string id = trim_copy(p.check_id);
    const std::string subj = id.empty() ? ("permit[" + std::to_string(i) + "]") : id;

    if (id.empty()) {
      add_issue(report, SplIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Permit check_id must not be empty");
    } else if (!seen_ids.insert(id).second) {
      add_issue(report, SplIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + id + "'");
    }
    if (trim_copy(p.cell_name).empty()) {
      add_issue(report, SplIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Permit cell_name must not be empty");
    }

    const bool has_defect =
        !p.permit_string_available || !p.format_valid || !p.crc_valid ||
        !p.cell_key_matches || !p.enc_integrity_valid;

    if (has_defect) {
      if (p.load_allowed || !p.error_code_reported) {
        add_issue(report, SplIssueSeverity::Invalid, "PermitDefectNotBlocked", subj,
                  "Defective permit for '" + p.cell_name + "' was not blocked with error code");
      } else {
        ++report.rejected_defect_count;
        add_issue(report, SplIssueSeverity::Warning, "DefectiveOrExpiredArtifactBlocked", subj,
                  "Defective permit for '" + p.cell_name + "' blocked with error code");
      }
      continue;
    }

    // No format/CRC/key/integrity defects
    if (p.days_until_expiry < 0) {
      const bool expired_violation =
          !p.expiry_warning_shown ||
          (p.is_new_install && (p.load_allowed || !p.error_code_reported));
      if (expired_violation) {
        add_issue(report, SplIssueSeverity::Invalid, "PermitExpiryPolicyViolation", subj,
                  "Expired permit for '" + p.cell_name + "' violated expiry warning or new-install block policy");
      } else {
        ++report.rejected_defect_count;
        add_issue(report, SplIssueSeverity::Warning, "DefectiveOrExpiredArtifactBlocked", subj,
                  "Expired permit for '" + p.cell_name + "' blocked/warned per S-164 §2.5.2");
      }
    } else {
      if (!p.load_allowed) {
        add_issue(report, SplIssueSeverity::Invalid, "PermitDefectNotBlocked", subj,
                  "Valid unexpired permit for '" + p.cell_name + "' was unexpectedly blocked");
      }
      if (p.days_until_expiry <= 30) {
        if (!p.expiry_warning_shown) {
          add_issue(report, SplIssueSeverity::Invalid, "PermitExpiryPolicyViolation", subj,
                    "Permit for '" + p.cell_name + "' expires in " +
                        std::to_string(p.days_until_expiry) + "d without 30-day warning");
        } else {
          ++report.permit_expiring_soon_count;
          add_issue(report, SplIssueSeverity::Warning, "PermitExpiringWithin30Days", subj,
                    "Permit for '" + p.cell_name + "' expires in " +
                        std::to_string(p.days_until_expiry) + "d (warning shown)");
        }
      }
    }
  }

  // 3. SA certificate checks
  for (std::size_t i = 0; i < scenario.sa_cert_checks.size(); ++i) {
    const auto& sa = scenario.sa_cert_checks[i];
    const std::string id = trim_copy(sa.check_id);
    const std::string subj = id.empty() ? ("sa_cert[" + std::to_string(i) + "]") : id;

    if (id.empty()) {
      add_issue(report, SplIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "SA cert check_id must not be empty");
    } else if (!seen_ids.insert(id).second) {
      add_issue(report, SplIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + id + "'");
    }
    if (trim_copy(sa.cert_label).empty()) {
      add_issue(report, SplIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "SA cert_label must not be empty");
    }

    const bool bad_cert = !sa.preinstalled_cert_present || !sa.format_valid || sa.expired;
    if (bad_cert) {
      if (sa.verification_allowed || !sa.clear_error_reported) {
        add_issue(report, SplIssueSeverity::Invalid, "SaCertificateComplianceViolation", subj,
                  "Invalid/missing/expired SA certificate '" + sa.cert_label +
                      "' must block verification and report a clear error");
      } else {
        ++report.rejected_defect_count;
        add_issue(report, SplIssueSeverity::Warning, "DefectiveOrExpiredArtifactBlocked", subj,
                  "Invalid/expired SA certificate '" + sa.cert_label + "' blocked with clear error");
      }
    } else {
      if (!sa.verification_allowed || (sa.is_certificate_update && !sa.updated_cert_active)) {
        add_issue(report, SplIssueSeverity::Invalid, "SaCertificateComplianceViolation", subj,
                  "Valid SA certificate '" + sa.cert_label +
                      "' failed verification enablement or update activation");
      } else if (sa.is_certificate_update) {
        ++report.sa_cert_updated_count;
        add_issue(report, SplIssueSeverity::Warning, "SaCertificateUpdatedOrSencSkipped", subj,
                  "Updated SA certificate '" + sa.cert_label + "' verified and activated");
      }
    }
  }

  if (report.invalid_count > 0) {
    report.verdict = SplVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = SplVerdict::Warning;
  } else {
    report.verdict = SplVerdict::Valid;
  }

  return report;
}

bool parse_senc_permit_lifecycle_ini(std::string_view text, SplScenario& out, std::string& error) {
  out = SplScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class SectionKind { None, Scenario, Senc, Permit, SaCert };
  SectionKind current = SectionKind::None;
  SplSencDeliveryCheck cur_senc;
  SplPermitLifecycleCheck cur_permit;
  SplSaCertificateCheck cur_sa;

  auto flush_section = [&]() {
    if (current == SectionKind::Senc) {
      out.senc_checks.push_back(cur_senc);
      cur_senc = SplSencDeliveryCheck{};
    } else if (current == SectionKind::Permit) {
      out.permit_checks.push_back(cur_permit);
      cur_permit = SplPermitLifecycleCheck{};
    } else if (current == SectionKind::SaCert) {
      out.sa_cert_checks.push_back(cur_sa);
      cur_sa = SplSaCertificateCheck{};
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
        } else if (sec == "senc") {
          current = SectionKind::Senc;
          cur_senc = SplSencDeliveryCheck{};
        } else if (sec == "permit") {
          current = SectionKind::Permit;
          cur_permit = SplPermitLifecycleCheck{};
        } else if (sec == "sa_cert") {
          current = SectionKind::SaCert;
          cur_sa = SplSaCertificateCheck{};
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
        } else if (current == SectionKind::Senc) {
          if (key == "check_id") {
            cur_senc.check_id = val;
          } else if (key == "stage_name") {
            cur_senc.stage_name = val;
          } else if (key == "senc_delivery_enabled") {
            if (!parse_bool_value(val, cur_senc.senc_delivery_enabled)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "result_matches_enc_update") {
            if (!parse_bool_value(val, cur_senc.result_matches_enc_update)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "update_mechanism_at_least_enc") {
            if (!parse_bool_value(val, cur_senc.update_mechanism_at_least_enc)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [senc] key '" + key + "'";
            return false;
          }
        } else if (current == SectionKind::Permit) {
          if (key == "check_id") {
            cur_permit.check_id = val;
          } else if (key == "cell_name") {
            cur_permit.cell_name = val;
          } else if (key == "permit_string_available") {
            if (!parse_bool_value(val, cur_permit.permit_string_available)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "format_valid") {
            if (!parse_bool_value(val, cur_permit.format_valid)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "crc_valid") {
            if (!parse_bool_value(val, cur_permit.crc_valid)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "cell_key_matches") {
            if (!parse_bool_value(val, cur_permit.cell_key_matches)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "enc_integrity_valid") {
            if (!parse_bool_value(val, cur_permit.enc_integrity_valid)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "days_until_expiry") {
            if (!parse_int_value(val, cur_permit.days_until_expiry)) {
              error = "Line " + std::to_string(line_no) + ": invalid integer '" + val + "'";
              return false;
            }
          } else if (key == "is_new_install") {
            if (!parse_bool_value(val, cur_permit.is_new_install)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "load_allowed") {
            if (!parse_bool_value(val, cur_permit.load_allowed)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "error_code_reported") {
            if (!parse_bool_value(val, cur_permit.error_code_reported)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "expiry_warning_shown") {
            if (!parse_bool_value(val, cur_permit.expiry_warning_shown)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [permit] key '" + key + "'";
            return false;
          }
        } else if (current == SectionKind::SaCert) {
          if (key == "check_id") {
            cur_sa.check_id = val;
          } else if (key == "cert_label") {
            cur_sa.cert_label = val;
          } else if (key == "preinstalled_cert_present") {
            if (!parse_bool_value(val, cur_sa.preinstalled_cert_present)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "format_valid") {
            if (!parse_bool_value(val, cur_sa.format_valid)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "expired") {
            if (!parse_bool_value(val, cur_sa.expired)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "is_certificate_update") {
            if (!parse_bool_value(val, cur_sa.is_certificate_update)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "verification_allowed") {
            if (!parse_bool_value(val, cur_sa.verification_allowed)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "clear_error_reported") {
            if (!parse_bool_value(val, cur_sa.clear_error_reported)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else if (key == "updated_cert_active") {
            if (!parse_bool_value(val, cur_sa.updated_cert_active)) {
              error = "Line " + std::to_string(line_no) + ": invalid bool '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [sa_cert] key '" + key + "'";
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

bool load_senc_permit_lifecycle_file(const std::string& path, SplScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    error = "Failed to open SENC & permit lifecycle file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_senc_permit_lifecycle_ini(oss.str(), out, error);
}

std::string format_senc_permit_lifecycle_summary(const SencPermitLifecycleReport& report) {
  std::ostringstream oss;
  oss << "SENC & Permit Lifecycle (IHO S-164 §2.5–§2.7)\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << spl_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Checks: senc=" << report.senc_check_count
      << ", permit=" << report.permit_check_count
      << ", sa_cert=" << report.sa_cert_check_count
      << ", expiring_30d=" << report.permit_expiring_soon_count
      << ", blocked=" << report.rejected_defect_count
      << ", sa_updated=" << report.sa_cert_updated_count << "\n";
  for (const auto& iss : report.issues) {
    oss << "  [" << (iss.severity == SplIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
        << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
  }
  return oss.str();
}

} // namespace s100
