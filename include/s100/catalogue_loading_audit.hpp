#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class ClaIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class ClaVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class ClaCatalogueKind : std::uint8_t { FeatureCatalogue = 1, PortrayalCatalogue = 2 };
enum class ClaRejectReason : std::uint8_t { InvalidFc = 1, InvalidPc = 2, OutOfSequence = 3 };

struct ClaInitialCatalogueCheck {
  std::string check_id;
  std::string product_id;             // e.g. "S-101"
  ClaCatalogueKind kind{ClaCatalogueKind::FeatureCatalogue};
  std::string expected_version;       // e.g. "1.1.0"
  std::string observed_version;
  std::string expected_issue_date;    // YYYY-MM-DD
  std::string observed_issue_date;
  bool reported_at_startup{true};
};

struct ClaRejectedLoadCheck {
  std::string check_id;
  std::string product_id;             // e.g. "S-101"
  ClaCatalogueKind kind{ClaCatalogueKind::FeatureCatalogue};
  ClaRejectReason reason{ClaRejectReason::InvalidFc};
  bool install_rejected{true};        // Must be true
  bool user_error_reported{true};     // Must be true
  bool existing_catalogue_preserved{true}; // Zero corruption / rollback guaranteed
};

struct ClaUpdateCoexistenceCheck {
  std::string check_id;
  std::string product_id;             // e.g. "S-101" (upgrade) or "S-102"/"S-104"/"S-111"/"S-124" (new)
  ClaCatalogueKind kind{ClaCatalogueKind::FeatureCatalogue};
  bool is_new_product{false};
  std::string expected_active_version;
  std::string observed_active_version;
  std::string expected_effective_date;// YYYY-MM-DD
  std::string observed_effective_date;
  bool companion_dataset_loaded{true};// New-version data loads after upgrade
  bool existing_s101_unaffected{true};// Required true when is_new_product == true
};

struct ClaScenario {
  std::string scenario_name;
  std::vector<ClaInitialCatalogueCheck> initial_checks;
  std::vector<ClaRejectedLoadCheck> rejected_checks;
  std::vector<ClaUpdateCoexistenceCheck> update_coexistence_checks;
};

struct ClaValidationIssue {
  ClaIssueSeverity severity{ClaIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct CatalogueLoadingAuditReport {
  ClaVerdict verdict{ClaVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int initial_check_count{0};
  int rejected_check_count{0};
  int update_coexistence_check_count{0};
  int rejected_preserved_count{0};
  int upgraded_catalogue_count{0};
  int new_product_coexisting_count{0};
  std::vector<ClaValidationIssue> issues;
};

const char* cla_verdict_name(ClaVerdict v);
const char* cla_catalogue_kind_name(ClaCatalogueKind k);
const char* cla_reject_reason_name(ClaRejectReason r);
ClaScenario builtin_s164_catalogue_loading_scenario();
CatalogueLoadingAuditReport evaluate_catalogue_loading_audit(const ClaScenario& scenario);
bool parse_catalogue_loading_audit_ini(std::string_view text, ClaScenario& out, std::string& error);
bool load_catalogue_loading_audit_file(const std::string& path, ClaScenario& out, std::string& error);
std::string format_catalogue_loading_audit_summary(const CatalogueLoadingAuditReport& report);

} // namespace s100
