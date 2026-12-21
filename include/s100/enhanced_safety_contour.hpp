#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "s100/coverage.hpp"
#include "s100/dataset.hpp"
#include "s100/types.hpp"

namespace s100 {

/** Default safety contour value (m), matching S-101 PC 2.0.0 SafetyContour default. */
inline constexpr double kDefaultEnhancedSafetyContourMeters = 30.0;

enum class EscEdgeKind {
  InteriorStraddle,
  DatasetBoundary,
  UndefinedNeighbor,
};

/** One directed or undirected line segment of the Enhanced Safety Contour or coverage boundary. */
struct EscEdge {
  Point a{};
  Point b{};
  EscEdgeKind kind{EscEdgeKind::InteriorStraddle};
};

enum class EscCellClass {
  Undefined,
  Unsafe,  // depth <= safety_contour_m
  Safe,    // depth > safety_contour_m
};

/** Classified nearest-neighbor cell rectangle (retained for future MSC.530(106) 11.4.3 alarms). */
struct EscCellRect {
  std::size_t row{0};
  std::size_t col{0};
  Bounds bounds{};
  double depth{0.0};
  EscCellClass classification{EscCellClass::Undefined};
};

struct EnhancedSafetyContourOptions {
  /** S-98 Appendix D-1 item 10: ESC is enabled by default. */
  bool enabled{true};
  double safety_contour_m{kDefaultEnhancedSafetyContourMeters};
  /** Optional S-101 sounding vertical datum enum code (when both S-101 and S-102 datums are
   *  present and unequal, ESC & suppression are skipped). */
  std::optional<int> s101_sounding_datum;
  /** Optional S-102 vertical datum enum code (overrides grid/dataset vertical_datum if set). */
  std::optional<int> s102_vertical_datum;
  /** S-98 §12.2 display scale gating (0 skips scale filtering). */
  std::uint64_t msvs_denom{0};
  std::optional<std::uint64_t> minimum_display_scale;
  std::optional<std::uint64_t> maximum_display_scale;
  /** Populate safe_cells / unsafe_cells geometry (default true for core/alarm reuse). */
  bool include_cell_geometry{true};
};

struct EnhancedSafetyContourResult {
  bool active{false};
  bool datum_compatible{true};
  bool scale_eligible{true};
  bool has_overlap{false};
  double safety_contour_m{kDefaultEnhancedSafetyContourMeters};
  Bounds coverage_bounds{};
  std::vector<EscEdge> contour_edges;
  std::vector<EscEdge> coverage_boundary_edges;
  std::vector<EscCellRect> unsafe_cells;
  std::vector<EscCellRect> safe_cells;
  std::size_t valid_cell_count{0};
  std::size_t undefined_cell_count{0};
};

/** S-98 Appendix D-1 item 11: true iff `feature_code` is one of the 4 S-101 depth features
 *  suppressed inside active S-102 ESC coverage:
 *  `DepthArea`, `DredgedArea`, `DepthContour`, `QualityOfBathymetricData`. */
bool is_esc_suppressed_s101_feature(std::string_view feature_code) noexcept;

/** S-98 Appendix D-1 item 9: vertical datum compatibility check.
 *  Returns false iff both datums are present and unequal. */
bool esc_vertical_datum_compatible(std::optional<int> s101_sounding_datum,
                                   std::optional<int> s102_vertical_datum) noexcept;

/** S-98 §12.2 display scale interval gate for ESC participation. */
bool esc_scale_matches(std::optional<std::uint64_t> minimum_display_scale,
                       std::optional<std::uint64_t> maximum_display_scale,
                       std::uint64_t msvs_denom) noexcept;

/** Deterministic positive-area overlap check across S-102 coverage envelopes. */
bool has_s102_overlap(const std::vector<Bounds>& coverage_bounds) noexcept;
bool has_s102_overlap(const CoverageDataset& dataset) noexcept;

/** Extract optional S-101 sounding vertical datum enum code from a loaded S-101 Dataset
 *  (checks `SoundingDatum` feature `verticalDatum` attribute). */
std::optional<int> extract_s101_sounding_datum(const Dataset& ds) noexcept;

/** Parse `--safety-contour <meters>`: requires a finite non-negative number (`>= 0.0`). */
bool parse_safety_contour_meters(std::string_view text,
                                 double& out_meters,
                                 std::string* err = nullptr);

/** Compute Enhanced Safety Contour (S-98 Appendix D-1) over a single regular S-102 grid. */
EnhancedSafetyContourResult compute_enhanced_safety_contour(
    const CoverageGrid& grid,
    double safety_contour_m = kDefaultEnhancedSafetyContourMeters,
    const EnhancedSafetyContourOptions& opts = {});

/** Compute Enhanced Safety Contour over a single regular S-102 grid using `opts.safety_contour_m`. */
EnhancedSafetyContourResult compute_enhanced_safety_contour(
    const CoverageGrid& grid,
    const EnhancedSafetyContourOptions& opts);

/** Compute Enhanced Safety Contour over a (possibly multi-grid) S-102 CoverageDataset.
 *  When multiple grids overlap the same cell within a dataset, takes the shallowest depth
 *  `min(depth)` (S-98 Appendix D-1 item 7). */
EnhancedSafetyContourResult compute_enhanced_safety_contour(
    const CoverageDataset& dataset,
    const EnhancedSafetyContourOptions& opts = {});

}  // namespace s100
