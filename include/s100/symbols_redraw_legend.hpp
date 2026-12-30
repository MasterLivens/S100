#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class SrlIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class SrlVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

struct SrlSymbolCheck {
  std::string check_id;
  std::string symbol_name;       // e.g. "CHKSYM01", "BOYLAT14"
  bool is_chksym01{false};
  double min_preslib_mm{3.0};    // > 0
  double rendered_mm{5.2};       // > 0
  int height_px{18};             // > 0 (>= 16 for CHKSYM01)
};

struct SrlTextCheck {
  std::string check_id;
  std::string surface;           // "Chart", "PickReport", "MarinersNote"
  double viewing_distance_m{1.0};// > 0
  double uppercase_mm{3.6};      // >= 3.5 * viewing_distance_m
};

struct SrlRedrawCheck {
  std::string check_id;
  bool is_heavy_area{false};     // false = continuous motion (< 5.0 s), true = dense area
  double redraw_s{1.2};          // >= 0
  bool user_informed{false};
  bool previous_display_retained{false};
};

struct SrlLegendCheck {
  std::string check_id;
  std::string depth_unit{"m"};
  std::string height_unit{"m"};
  int compilation_scale_den{25000}; // > 0
  std::string catzoc_indicator;     // Required non-empty
  std::string non_bathy_quality;    // Optional -> Warning if empty
  std::string sounding_datum;       // Dataset-level, required non-empty
  std::string vertical_datum;       // Dataset-level, required non-empty
  bool uses_feature_level_verdat{false}; // true -> Invalid
  std::string horizontal_datum{"WGS 84"};
  double safety_depth_m{10.0};
  double selected_safety_contour_m{15.0};
  double displayed_safety_contour_m{20.0};
  bool both_safety_contours_quoted{true};
  std::string magvar_text;          // Required non-empty (VALMAG RYRMGV (VALACM))
  std::string latest_update_text;   // Required non-empty (ISDT/UPDN)
  std::string position_unit{"deg-min"};
  std::string distance_unit{"NM"};
  std::string speed_unit{"kn"};
};

struct SrlScenario {
  std::string scenario_name;
  std::vector<SrlSymbolCheck> symbol_checks;
  std::vector<SrlTextCheck> text_checks;
  std::vector<SrlRedrawCheck> redraw_checks;
  std::vector<SrlLegendCheck> legend_checks;
};

struct SrlValidationIssue {
  SrlIssueSeverity severity{SrlIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct SymbolsRedrawLegendReport {
  SrlVerdict verdict{SrlVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int symbol_check_count{0};
  int text_check_count{0};
  int redraw_check_count{0};
  int legend_check_count{0};
  int slow_redraw_informed_count{0};
  int dual_contour_legend_count{0};
  std::vector<SrlValidationIssue> issues;
};

const char* srl_verdict_name(SrlVerdict v);
SrlScenario builtin_s164_symbols_redraw_legend_scenario();
SymbolsRedrawLegendReport evaluate_symbols_redraw_legend(const SrlScenario& scenario);
bool parse_symbols_redraw_legend_ini(std::string_view text, SrlScenario& out, std::string& error);
bool load_symbols_redraw_legend_file(const std::string& path, SrlScenario& out, std::string& error);
std::string format_symbols_redraw_legend_summary(const SymbolsRedrawLegendReport& report);

}  // namespace s100
