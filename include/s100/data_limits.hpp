#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace s100 {

struct LimitsRect {
  double min_x{0.0};
  double min_y{0.0};
  double max_x{0.0};
  double max_y{0.0};
};

enum class BoundaryWinding : std::uint8_t {
  Clockwise = 1,        // S-101 exterior ring: right-hand diagonal hatch faces interior (non-official side)
  CounterClockwise = 2  // Inverted relative to interior; requires reversal for NONHODAT
};

struct DataLimitsViewport {
  LimitsRect bounds;
  bool has_waters{true};
};

struct EncCoverageRegion {
  std::string id;
  LimitsRect bounds;
};

struct NonOfficialChartRegion {
  std::string id;
  LimitsRect bounds;
  BoundaryWinding input_winding{BoundaryWinding::Clockwise};
};

struct NonEncProductLimitSpec {
  std::string product;                     // e.g. "S-102", "S-104", "S-111", "S-124", "S-129"
  bool is_gridded{false};                  // true for gridded coverages (S-102/S-104/S-111)
  bool limit_governance_enabled{true};     // §12.5.3 all-or-none consistency flag
  bool show_no_data{false};
  bool show_non_official_boundary{false};
  bool has_coverage_rect{false};
  LimitsRect coverage_bounds;
  bool has_non_official_data{false};
  std::size_t interior_fill_cell_count{0}; // Fill/nodata cells inside grid extent
};

struct DataLimitsScenario {
  DataLimitsViewport viewport;
  std::vector<EncCoverageRegion> official_enc_regions;
  std::vector<NonOfficialChartRegion> non_official_regions;
  std::vector<NonEncProductLimitSpec> non_enc_products;
};

struct NonOfficialBoundaryDirective {
  std::string region_id;
  std::string line_style;                  // "NONHODAT"
  BoundaryWinding input_winding{BoundaryWinding::Clockwise};
  BoundaryWinding normalized_winding{BoundaryWinding::Clockwise};
  bool orientation_reversed{false};
  bool stroke_on_non_official_side{true};
};

struct NonEncProductLimitAssessment {
  NonEncProductLimitSpec spec;
  std::string visual_style_token;          // Mutually distinct per product
  bool visible_in_viewport{false};
  bool has_exterior_no_data{false};
  bool emit_no_data_limit{false};
  bool emit_non_official_boundary{false};
  bool interior_fill_ignored{false};       // Gridded interior fill-value exemption
};

struct DataLimitsReport {
  double enc_coverage_ratio{0.0};          // Exact [0.0, 1.0] clipped union ratio
  bool has_enc_no_data{false};
  bool nodata_fill_active{false};
  std::string nodata_pattern;              // "NODATA03" when active
  std::string nodata_color_token;          // "NODTA" when active
  bool indication_no_enc_available{false}; // "No ENC Available"
  bool indication_refer_to_official{false};// "Refer to official chart"
  std::string refer_to_official_reason;
  std::vector<NonOfficialBoundaryDirective> nonhodat_boundaries;
  std::size_t reversed_boundary_count{0};
  std::vector<NonEncProductLimitAssessment> non_enc_assessments;
  std::size_t visual_style_collisions{0};
  bool all_or_none_consistent{true};
  std::string consistency_detail;
};

// Deterministic visual differentiation token for a non-ENC S-100 product.
std::string product_limit_visual_token(const std::string& product);

// Evaluates S-98 §12.5.1, §12.5.2, and §12.5.3 limits, indications, and governance.
DataLimitsReport evaluate_data_limits(const DataLimitsScenario& scenario);

// Zero-dependency UTF-8 INI loader for [viewport], [enc_region], [non_official_region], [product_limit].
bool parse_data_limits_spec_text(const std::string& text,
                                 DataLimitsScenario* out,
                                 std::string* error = nullptr);
bool load_data_limits_spec_file(const std::filesystem::path& path,
                                DataLimitsScenario* out,
                                std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-data-limits & CTest.
std::string format_data_limits_text(const DataLimitsReport& report);

} // namespace s100
