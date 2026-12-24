#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace s100 {

enum class IcSpatialPrimitive : std::uint8_t {
  Any = 0,
  Point = 1,
  Curve = 2,
  Surface = 3
};

enum class IcFeatureDisposition : std::uint8_t {
  PassedThrough = 1,       // Level 0, non-declared product, or fallback pass-through
  Interleaved = 2,         // Level 1+: plane/priority reassigned
  SuppressedByClass = 3,   // Level 2+: feature class suppression
  SuppressedByInstance = 4,// Level 2+: conditional feature instance suppression
  ConsumedByHybrid = 5,    // Level 3+: consumed by hybrid rule (consume_sources == true)
  EmittedHybrid = 6        // Level 3+: newly emitted hybrid feature
};

enum class IcSelectionStatus : std::uint8_t {
  DisabledLevel0 = 1,
  MatchedSinglePdc = 2,
  MatchedByTieBreak = 3,
  TieBreakRequired = 4,
  NoMatchingPdc = 5
};

enum class IcVerdict : std::uint8_t {
  Pass = 1,
  TieBreakNeeded = 2,
  FallbackPassThrough = 3
};

struct IcDisplayPlane {
  std::string plane_id;
  std::string name;
  int order{0};            // < 0 below radar, > 0 above radar (S-98 §9.2.2)
  std::string description;
};

struct IcPlaneRule {
  std::string rule_id;
  std::string product_spec;
  std::string feature_code;
  std::string target_plane_id;
  int revised_priority{0};
};

struct IcClassSuppressionRule {
  std::string rule_id;
  int min_level{2};
  std::string trigger_product;
  std::string trigger_feature_code;
  std::string suppressed_product;
  std::string suppressed_feature_code;
  std::string reason;
};

struct IcInstanceSuppressionRule {
  std::string rule_id;
  int min_level{2};
  std::string trigger_product;
  std::string trigger_feature_code;
  std::string suppressed_product;
  std::string suppressed_feature_code;
  IcSpatialPrimitive spatial_primitive{IcSpatialPrimitive::Any};
  std::string attribute_name;
  std::vector<std::string> attribute_values;
  std::string reason;
};

struct IcHybridRule {
  std::string rule_id;
  int min_level{3};
  std::vector<std::string> source_products;      // >= 2 distinct products
  std::vector<std::string> source_feature_codes; // 1-to-1 with source_products
  std::string hybrid_feature_code;
  std::string hybrid_fc_ref;
  std::string hybrid_pc_ref;
  std::string target_plane_id;
  int revised_priority{0};
  bool consume_sources{true};
  std::vector<std::pair<std::string, std::string>> derived_attributes;
};

struct IcPredefinedCombination {
  std::string pdc_id;
  std::string name;
  std::string description;
  std::string use_conditions;
  int interoperability_level{1}; // 1..4
  std::vector<std::string> products;
  std::vector<std::string> plane_rule_ids;
  std::vector<std::string> class_suppression_ids;
  std::vector<std::string> instance_suppression_ids;
  std::vector<std::string> hybrid_rule_ids;
};

struct IcInputFeature {
  std::string feature_id;
  std::string product_spec;
  std::string feature_code;
  IcSpatialPrimitive spatial_primitive{IcSpatialPrimitive::Any};
  std::string original_plane_id;
  int original_plane_order{0};
  int original_priority{0};
  std::vector<std::pair<std::string, std::string>> attributes;
};

struct IcOutputFeature {
  std::string feature_id;
  std::string product_spec;
  std::string feature_code;
  IcSpatialPrimitive spatial_primitive{IcSpatialPrimitive::Any};
  std::string plane_id;
  int plane_order{0};
  bool above_radar{false}; // true iff plane_order > 0
  int drawing_priority{0};
  IcFeatureDisposition disposition{IcFeatureDisposition::PassedThrough};
  std::string applied_rule_id;
  std::string hybrid_fc_ref;
  std::string hybrid_pc_ref;
  std::vector<std::pair<std::string, std::string>> derived_attributes;
};

struct InteroperabilitySpec {
  std::string catalogue_id;
  std::string catalogue_edition;
  int requested_level{0}; // 0..4
  std::string selected_pdc_id;
  bool radar_overlay_on{false};
  std::vector<std::string> loaded_products;
  std::vector<std::string> declared_products;
  std::vector<IcDisplayPlane> display_planes;
  std::vector<IcPlaneRule> plane_rules;
  std::vector<IcClassSuppressionRule> class_suppression_rules;
  std::vector<IcInstanceSuppressionRule> instance_suppression_rules;
  std::vector<IcHybridRule> hybrid_rules;
  std::vector<IcPredefinedCombination> combinations;
  std::vector<IcInputFeature> input_features;
};

struct InteroperabilityReport {
  std::string catalogue_id;
  std::string catalogue_edition;
  IcVerdict verdict{IcVerdict::Pass};
  IcSelectionStatus selection_status{IcSelectionStatus::DisabledLevel0};
  int requested_level{0};
  int effective_level{0};
  std::string active_pdc_id;
  std::vector<std::string> candidate_pdc_ids;
  bool radar_overlay_on{false};
  std::size_t total_input_features{0};
  std::size_t emitted_count{0};
  std::size_t passed_through_count{0};
  std::size_t interleaved_count{0};
  std::size_t suppressed_class_count{0};
  std::size_t suppressed_instance_count{0};
  std::size_t hybrid_emitted_count{0};
  std::size_t consumed_by_hybrid_count{0};
  std::vector<IcOutputFeature> output_features;     // Sorted by (plane_order, drawing_priority, feature_id)
  std::vector<IcOutputFeature> suppressed_features; // SuppressedByClass / SuppressedByInstance / ConsumedByHybrid
};

InteroperabilityReport evaluate_interoperability(const InteroperabilitySpec& spec);

bool parse_interoperability_ini(std::string_view text,
                                InteroperabilitySpec* out,
                                std::string* error = nullptr);
bool load_interoperability_spec(const std::filesystem::path& path,
                                InteroperabilitySpec* out,
                                std::string* error = nullptr);

std::string format_interoperability_text(const InteroperabilityReport& report);

}  // namespace s100
