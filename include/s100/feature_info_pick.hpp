#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class FipIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class FipVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class FipGeometryKind : std::uint8_t { Point = 1, Curve = 2, Surface = 3 };

struct FipAttributeEntry {
  std::string attr_name;         // Full S-100 attribute name (non-empty)
  std::string displayed_value;   // Displayed value string (non-empty)
  bool is_enum{false};
  bool raw_enum_code_shown{false};   // true -> Invalid (RawEnumNumberDisplayed)
  bool is_numeric{false};
  bool trailing_zero_padded{false};  // e.g. "10.000000 m" -> Invalid (NumericValueZeroPadded)
  bool requires_unit{false};
  std::string unit_of_measure;       // Required non-empty when requires_unit == true
  std::string param_group;           // Optional attribute group for FeatureInformation3 filtering
};

struct FipPickItem {
  std::string item_id;               // Unique non-empty ID
  std::string feature_name;          // Full S-100 feature name (non-empty)
  FipGeometryKind geometry{FipGeometryKind::Point};
  int drawing_priority{5};           // Higher sorts first; tie -> Point < Curve < Surface
  bool layer_enabled{true};          // false -> Invalid (DisabledLayerFeatureReturned)
  bool is_meta_feature{false};       // e.g. M_SREL
  bool has_visual_symbol{true};      // Enabled non-visual meta feature -> Warning
  bool spatial_accuracy_applicable{true};
  bool has_spatial_accuracy{true};   // Quality of Position / Positional Accuracy
  bool feature_association_expected{false};
  bool has_feature_association{false};
  std::string plain_language_explanation; // Required non-empty
  std::vector<FipAttributeEntry> attributes;
};

struct FipHoverCheck {
  std::string check_id;              // Unique non-empty ID
  std::string feature_name;          // Non-empty
  bool feature_eligible{false};      // Lights, buoys/beacons, additional-info, date-dependent
  bool hover_displayed{false};
};

struct FipScenario {
  std::string scenario_name;
  bool dismiss_clears_text{true};    // false -> Invalid (PickTextNotClearedOnDismiss)
  bool hover_over_enabled{true};     // false -> Warning (HoverOverDisabled)
  std::vector<std::string> excluded_param_groups; // FeatureInformation3 user pick filters
  std::vector<FipPickItem> reported_items;        // Presentation order to validate
  std::vector<FipHoverCheck> hover_checks;
};

struct FipValidationIssue {
  FipIssueSeverity severity{FipIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct FeatureInfoPickReport {
  FipVerdict verdict{FipVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int item_count{0};
  int hover_check_count{0};
  int meta_nonvisual_count{0};
  int tie_break_pair_count{0};
  std::vector<std::string> expected_sorted_item_ids; // drawing_priority DESC, Point < Curve < Surface
  std::vector<FipValidationIssue> issues;
};

const char* fip_verdict_name(FipVerdict v);
const char* fip_geometry_name(FipGeometryKind g);
FipScenario builtin_s164_feature_info_pick_scenario();
FeatureInfoPickReport evaluate_feature_info_pick(const FipScenario& scenario);
bool parse_feature_info_pick_ini(std::string_view text, FipScenario& out, std::string& error);
bool load_feature_info_pick_file(const std::string& path, FipScenario& out, std::string& error);
std::string format_feature_info_pick_summary(const FeatureInfoPickReport& report);

}  // namespace s100
