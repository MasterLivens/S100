#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class IopIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2,
};

enum class IopVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3,
};

struct IopCatalogueInstallCheck {
  std::string check_id;              // Unique non-empty ID
  std::string catalogue_id;          // Non-empty IC identifier
  std::string version;               // Non-empty semver-like e.g. "2.0.0"
  std::string issue_date;            // Exact 8-digit YYYYMMDD
  bool is_corrupt{false};            // §3.7.1: corrupt/inconsistent IC
  bool observed_installed{true};
  bool user_error_shown{false};      // Required true when is_corrupt == true
  std::string prior_active_version;  // Optional prior valid IC version
  std::string post_active_version;   // Must equal prior_active_version on reject, or version on accept
  std::string post_active_date;      // Must equal issue_date when accepted
  int prior_level{1};                // 0, 1, or 2
  int new_level{1};                  // 0, 1, or 2
  bool suppressed_set_changed{false};
  bool interleaving_changed{false};
};

struct IopPortrayalCheck {
  std::string check_id;              // Unique non-empty ID
  std::string combination_id;        // e.g. "S-101/S-102/S-104", "S-124/S-101", "S-129/S-101"
  int active_level{1};               // 0, 1, or 2
  bool level2_notice_shown{false};   // Required true when active_level == 2
  bool expected_interleaving_applied{true};
  bool observed_interleaving_applied{true};
  bool expected_substitution_applied{false}; // Must be false at Level 1, true when Level 2 rule substitutes
  bool observed_substitution_applied{false};
  bool expected_suppression_applied{false};
  bool observed_suppression_applied{false};
};

struct IopScenario {
  std::string scenario_name;
  std::vector<IopCatalogueInstallCheck> install_checks;
  std::vector<IopPortrayalCheck> portrayal_checks;
};

struct IopValidationIssue {
  IopIssueSeverity severity{IopIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct InteropPortrayalReport {
  IopVerdict verdict{IopVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int install_check_count{0};
  int portrayal_check_count{0};
  int corrupt_rejected_count{0};
  int level2_active_count{0};
  int transition_count{0};
  std::vector<IopValidationIssue> issues;
};

const char* iop_verdict_name(IopVerdict v);
IopScenario builtin_s164_interop_portrayal_scenario();
InteropPortrayalReport evaluate_interop_portrayal(const IopScenario& scenario);
bool parse_interop_portrayal_ini(std::string_view text, IopScenario& out, std::string& error);
bool load_interop_portrayal_file(const std::string& path, IopScenario& out, std::string& error);
std::string format_interop_portrayal_summary(const InteropPortrayalReport& report);

} // namespace s100
