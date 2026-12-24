#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace s100 {

enum class PickAttributeKind : std::uint8_t {
  Text = 1,
  Numeric = 2,
  ListedValue = 3,
  Date = 4
};

enum class PickAttributeVisibility : std::uint8_t {
  Unspecified = 0,  // Defaults to Public per S-98 §15.1
  Public = 1,
  Private = 2       // Excluded from Pick Report
};

enum class PickAssociationKind : std::uint8_t {
  Information = 1,
  Feature = 2,
  Aggregation = 3,
  Composition = 4
};

struct PickDrawingInstructionSpec {
  std::string id;
  bool active{true};
  bool viewing_group_on{true};
  bool intersects_pick_area{false};
  bool is_no_symbol{false};
  int display_plane_order{0};
  int drawing_priority{0};
};

struct PickAttributeSpec {
  std::string full_name;
  std::string translated_name;         // Language-pack override when non-empty
  PickAttributeKind kind{PickAttributeKind::Text};
  std::string raw_value;               // Numeric string, listed code, YYYY-MM-DD / YYYYMMDD, or text
  std::string listed_value_label;      // Human-readable enum name when kind == ListedValue
  std::string unit;                    // Optional unit of measure (e.g. "m", "kn")
  PickAttributeVisibility visibility{PickAttributeVisibility::Unspecified};
  std::string fc_description;          // Shown only when show_fc_descriptions == true
};

struct PickAssociationSpec {
  PickAssociationKind kind{PickAssociationKind::Information};
  std::string role;
  std::string target_id;
  std::string target_name;
};

struct PickFeatureSpec {
  std::string id;
  std::string product;                 // e.g. "S-101", "S-102", "S-124"
  std::string full_name;
  std::string translated_name;         // Language-pack override when non-empty
  std::string interoperability_id;     // Non-empty identical IDs MUST merge
  std::vector<PickDrawingInstructionSpec> instructions;
  std::vector<PickAttributeSpec> attributes;
  std::vector<PickAttributeSpec> spatial_attributes; // Limited to pick area
  std::vector<PickAssociationSpec> associations;
};

struct PickGovernanceConfig {
  bool show_fc_descriptions{false};
  bool hover_over_enabled{false};
};

struct PickGovernanceScenario {
  PickGovernanceConfig config;
  std::vector<PickFeatureSpec> features;
};

struct FormattedPickAttribute {
  std::string display_name;
  std::string formatted_value;
  std::string fc_description;          // Empty unless show_fc_descriptions == true
};

struct PickReportEntry {
  std::string primary_id;
  std::string interoperability_id;
  bool is_merged{false};
  bool has_no_symbol{false};
  int effective_display_plane_order{0};
  int effective_drawing_priority{0};
  std::vector<std::string> member_feature_ids;
  std::vector<std::string> member_display_names;
  std::vector<FormattedPickAttribute> attributes;
  std::vector<FormattedPickAttribute> spatial_attributes;
  std::vector<PickAssociationSpec> associations;
};

struct PickGovernanceReport {
  PickGovernanceConfig config;
  std::vector<PickReportEntry> entries; // Sorted screen top -> bottom
  std::size_t visible_feature_count{0};
  std::size_t excluded_feature_count{0};
  std::size_t merged_group_count{0};
  std::size_t stripped_private_attribute_count{0};
  bool hover_over_active{false};
  std::string hover_over_summary;       // Empty when hover_over_enabled == false
};

// Strips trailing fractional zeros/padding ("10.000000" -> "10", "12.5000" -> "12.5", "-0.0" -> "0")
// and appends optional unit ("10 m").
std::string format_pick_number(const std::string& raw_number, const std::string& unit = {});

// Formats "YYYY-MM-DD" or "YYYYMMDD" strictly as "DD-MMM-YYYY" (uppercase JAN..DEC).
// Returns std::nullopt on invalid calendar dates.
std::optional<std::string> format_pick_date(const std::string& raw_date);

// Evaluates S-98 §15.1 & §15.3 cursor pick filtering, formatting, merging, sorting & hover-over.
PickGovernanceReport evaluate_pick_governance(const PickGovernanceScenario& scenario);

// Zero-dependency UTF-8 INI loader for [config] and [feature] (with instruction/attr/spatial_attr/assoc).
bool parse_pick_governance_spec_text(const std::string& text,
                                     PickGovernanceScenario* out,
                                     std::string* error = nullptr);
bool load_pick_governance_spec_file(const std::filesystem::path& path,
                                    PickGovernanceScenario* out,
                                    std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-pick-governance & CTest.
std::string format_pick_governance_text(const PickGovernanceReport& report);

} // namespace s100
