#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class DprIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2,
};

enum class DprVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3,
};

enum class DprGeometryKind : std::uint8_t {
  Surface = 1,
  Curve = 2,
  Point = 3,
}; // Painter's order: Surface < Curve < Point

enum class DprDisplayCategory : std::uint8_t {
  BaseDisplay = 1,
  Standard = 2,
  Other = 3,
};

enum class DprAlternative : std::uint8_t {
  Alternative1 = 1,
  Alternative2 = 2,
};

struct DprDrawItem {
  std::string item_id;               // Unique non-empty ID
  std::string feature_name;          // Non-empty
  int drawing_priority{5};           // [0, 9]; higher drawn later (on top)
  DprGeometryKind geometry{DprGeometryKind::Surface};
  bool is_unknown_symbol{false};
  bool unknown_symbol_shown{false};  // Required true (QUESMRK1) when is_unknown_symbol == true
  bool is_area_border{false};
  bool symbolized_boundaries_on{true};
  bool symbolized_border_drawn{true};
};

struct DprLineSuppressionCheck {
  std::string check_id;              // Unique non-empty ID
  std::string edge_id;               // Non-empty
  bool expected_suppressed{true};
  bool observed_suppressed{true};
};

struct DprTextDisplayCheck {
  std::string check_id;              // Unique non-empty ID
  std::string label;                 // Non-empty
  DprDisplayCategory active_category{DprDisplayCategory::Standard};
  DprDisplayCategory item_min_category{DprDisplayCategory::BaseDisplay};
  bool text_display_on{true};
  bool observed_visible{true};
  bool is_masked_feature{false};
  DprAlternative masked_text_alt{DprAlternative::Alternative1};
  bool drawn_on_masked_region{false}; // true -> Invalid
};

struct DprBoundaryCheck {
  std::string check_id;              // Unique non-empty ID
  std::string boundary_kind;         // "UnofficialData", "ScaleBoundary", "OverscalePattern"
  bool chart_scale_boundaries_on{true};
  DprAlternative presentation_alt{DprAlternative::Alternative1};
  bool observed_displayed{true};     // Required true when applicable
};

struct DprScenario {
  std::string scenario_name;
  std::string dataset_id{"101AA002J5X0001.000"};
  std::vector<DprDrawItem> draw_sequence; // Observed painter's order (bottom -> top)
  std::vector<DprLineSuppressionCheck> line_checks;
  std::vector<DprTextDisplayCheck> text_checks;
  std::vector<DprBoundaryCheck> boundary_checks;
};

struct DprValidationIssue {
  DprIssueSeverity severity{DprIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct DisplayPrioritiesReport {
  DprVerdict verdict{DprVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  std::string dataset_id;
  int draw_item_count{0};
  int line_check_count{0};
  int text_check_count{0};
  int boundary_check_count{0};
  int same_priority_tie_count{0};
  int unknown_fallback_count{0};
  int alt2_active_count{0};
  std::vector<std::string> expected_draw_order_ids; // priority ASC, Surface < Curve < Point
  std::vector<DprValidationIssue> issues;
};

const char* dpr_verdict_name(DprVerdict v);
const char* dpr_geometry_name(DprGeometryKind g);
const char* dpr_category_name(DprDisplayCategory c);
const char* dpr_alternative_name(DprAlternative a);
DprScenario builtin_s164_display_priorities_scenario();
DisplayPrioritiesReport evaluate_display_priorities(const DprScenario& scenario);
bool parse_display_priorities_ini(std::string_view text, DprScenario& out, std::string& error);
bool load_display_priorities_file(const std::string& path, DprScenario& out, std::string& error);
std::string format_display_priorities_summary(const DisplayPrioritiesReport& report);

} // namespace s100
