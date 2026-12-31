#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class DseIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class DseVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class DsePalette : std::uint8_t { Day = 1, Dusk = 2, Night = 3 };

struct DsePaletteCheck {
  std::string check_id;
  DsePalette requested_palette{DsePalette::Day};
  DsePalette active_palette{DsePalette::Day};
  double measured_luma{220.0};
};

struct DseAdditionalInfoCheck {
  std::string check_id;
  std::string feature_name;
  bool has_info{false};
  bool has_document{false};
  bool highlight_info_on{false};
  bool highlight_document_on{false};
  bool observed_info_symbol{false};
  bool observed_document_symbol{false};
};

struct DseScaleMinCheck {
  std::string check_id;
  std::string feature_name;
  int display_scale_den{100000};
  int scale_minimum_den{50000};
  bool scale_min_enabled{true};
  bool observed_visible{false};
};

struct DseFullLightLinesCheck {
  std::string check_id;
  std::string feature_name;
  bool full_light_lines_on{false};
  bool observed_full_length{false};
};

struct DseLanguageCheck {
  std::string check_id;
  std::string subject_name;
  std::string requested_lang{"fra"};
  bool language_pack_installed{true};
  bool translation_available{true};
  std::string observed_lang{"fra"};
  std::string observed_text;
};

struct DseScenario {
  std::string scenario_name;
  std::vector<DsePaletteCheck> palette_checks;
  std::vector<DseAdditionalInfoCheck> info_checks;
  std::vector<DseScaleMinCheck> scale_min_checks;
  std::vector<DseFullLightLinesCheck> light_line_checks;
  std::vector<DseLanguageCheck> language_checks;
};

struct DseValidationIssue {
  DseIssueSeverity severity{DseIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct DisplaySettingsExtrasReport {
  DseVerdict verdict{DseVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int palette_check_count{0};
  int info_check_count{0};
  int scale_min_check_count{0};
  int light_line_check_count{0};
  int language_check_count{0};
  int scale_min_disabled_count{0};
  int language_fallback_count{0};
  std::vector<DseValidationIssue> issues;
};

const char* dse_verdict_name(DseVerdict v);
const char* dse_palette_name(DsePalette p);
DseScenario builtin_s164_display_settings_extras_scenario();
DisplaySettingsExtrasReport evaluate_display_settings_extras(const DseScenario& scenario);
bool parse_display_settings_extras_ini(std::string_view text, DseScenario& out, std::string& error);
bool load_display_settings_extras_file(const std::string& path, DseScenario& out, std::string& error);
std::string format_display_settings_extras_summary(const DisplaySettingsExtrasReport& report);

}  // namespace s100
