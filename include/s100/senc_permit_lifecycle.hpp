#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class SplIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class SplVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

struct SplSencDeliveryCheck {
  std::string check_id;
  std::string stage_name;             // e.g. "SENC_BaseLoad", "SENC_Update1", "SENC_Disabled"
  bool senc_delivery_enabled{true};
  bool result_matches_enc_update{true};
  bool update_mechanism_at_least_enc{true};
};

struct SplPermitLifecycleCheck {
  std::string check_id;
  std::string cell_name;              // e.g. "101GB00280100"
  bool permit_string_available{true};
  bool format_valid{true};
  bool crc_valid{true};
  bool cell_key_matches{true};
  bool enc_integrity_valid{true};
  int days_until_expiry{90};          // < 0 expired; 0..30 expiring soon; > 30 valid
  bool is_new_install{true};
  bool load_allowed{true};
  bool error_code_reported{false};
  bool expiry_warning_shown{false};   // Required when 0 <= days_until_expiry <= 30 or expired
};

struct SplSaCertificateCheck {
  std::string check_id;
  std::string cert_label;             // e.g. "IHO_SA_2026", "SA_Malformed", "SA_Expired"
  bool preinstalled_cert_present{true};
  bool format_valid{true};
  bool expired{false};
  bool is_certificate_update{false};
  bool verification_allowed{true};    // Must be false if missing/malformed/expired
  bool clear_error_reported{false};   // Must be true if missing/malformed/expired
  bool updated_cert_active{false};    // Must be true when valid && is_certificate_update
};

struct SplScenario {
  std::string scenario_name;
  std::vector<SplSencDeliveryCheck> senc_checks;
  std::vector<SplPermitLifecycleCheck> permit_checks;
  std::vector<SplSaCertificateCheck> sa_cert_checks;
};

struct SplValidationIssue {
  SplIssueSeverity severity{SplIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct SencPermitLifecycleReport {
  SplVerdict verdict{SplVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int senc_check_count{0};
  int permit_check_count{0};
  int sa_cert_check_count{0};
  int permit_expiring_soon_count{0};
  int rejected_defect_count{0};
  int sa_cert_updated_count{0};
  std::vector<SplValidationIssue> issues;
};

const char* spl_verdict_name(SplVerdict v);
SplScenario builtin_s164_senc_permit_lifecycle_scenario();
SencPermitLifecycleReport evaluate_senc_permit_lifecycle(const SplScenario& scenario);
bool parse_senc_permit_lifecycle_ini(std::string_view text, SplScenario& out, std::string& error);
bool load_senc_permit_lifecycle_file(const std::string& path, SplScenario& out, std::string& error);
std::string format_senc_permit_lifecycle_summary(const SencPermitLifecycleReport& report);

} // namespace s100
