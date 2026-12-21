#pragma once
// IHO S-98 Ed 2.0.0 §13.1 / Appendix G (Regularly Gridded Data Thinning for S-111)
// and §13.2 (Temporal Variation for Gridded Time Series S-104 / S-111).
// Contract: docs/gridded-temporal-thinning-contract.md (IHO-S100-GRIDDED-TEMPORAL-THINNING).

#include "s100/current.hpp"
#include "s100/drawing_instructions.hpp"
#include "s100/water_level.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

inline constexpr std::uint64_t kDefaultGriddedDiscriminationIntervalSec = 300;
inline constexpr double kDefaultS111Rmax = 0.5;

// ---------------------------------------------------------------------------
// S-98 §13.2: Gridded Time-Series Temporal Selection
// ---------------------------------------------------------------------------

enum class GriddedTimeSelectionStatus {
  InRangePreceding,
  SingleRecordValid,
  PostLastWithinDiscrimination,
  BeforeFirst,
  AfterLastExpired,
  InvalidTime,
  Empty,
};

struct GriddedTimeSelection {
  bool visible{false};
  std::size_t frame_index{0};
  GriddedTimeSelectionStatus status{GriddedTimeSelectionStatus::Empty};
};

/** Strict ISO-8601 UTC timestamp parser (supports YYYY-MM-DDTHH:MM:SSZ, YYYYMMDDTHHMMSSZ,
 *  optional fractional seconds, and explicit ±HH:MM / ±HHMM UTC offsets).
 *  Rejects malformed syntax, non-existent calendar dates, or missing timezone designator. */
bool parse_gridded_iso_utc(std::string_view iso_utc, std::int64_t& epoch_seconds_out);

/** Select active frame per S-98 §13.2:
 *  - Single record: visible iff 0 <= (t - t0) < discrimination_interval_sec.
 *  - Multi record:
 *      t < t_first                       -> hidden (BeforeFirst)
 *      t_first <= t <= t_last            -> closest immediately preceding max t_i <= t (InRangePreceding)
 *      t > t_last && (t - t_last) < int  -> last frame (PostLastWithinDiscrimination)
 *      t > t_last && (t - t_last) >= int -> hidden (AfterLastExpired) */
GriddedTimeSelection select_gridded_frame_s98(
    const std::vector<std::string>& timestamps_iso,
    std::string_view display_time_iso,
    std::uint64_t discrimination_interval_sec = kDefaultGriddedDiscriminationIntervalSec);

/** Convenience wrappers using dataset.time_record_interval_sec.value_or(300). */
GriddedTimeSelection select_water_level_frame_s98(
    const WaterLevelDataset& wl,
    std::string_view display_time_iso);

GriddedTimeSelection select_current_frame_s98(
    const CurrentDataset& cur,
    std::string_view display_time_iso);

// ---------------------------------------------------------------------------
// S-98 §13.1 / Appendix G: S-111 Scale-Adaptive Gridded Thinning
// ---------------------------------------------------------------------------

struct GridThinningResult {
  std::size_t stride_n{1};
  std::size_t seed_row{0};
  std::size_t seed_col{0};
  double cell_diagonal_mm{0.0};
  double lsmax_mm{0.0};
  std::vector<std::size_t> rows;
  std::vector<std::size_t> cols;
};

/** Deterministic nominal physical length (mm) for S-111 SCAROW01..09 symbols.
 *  Returns 0.0 for unknown / empty symbol references. */
double scarow_length_mm(std::string_view symbol_ref);

/** Pure S-98 Appendix G stride formula:
 *  If lsmax_mm / cell_diagonal_mm <= r_max -> 1;
 *  else floor(lsmax_mm / (r_max * cell_diagonal_mm)) + 1.
 *  Invalid/non-positive inputs safely return 1. */
std::size_t compute_thinning_stride_s98(double cell_diagonal_mm,
                                        double lsmax_mm,
                                        double r_max = kDefaultS111Rmax);

/** Compute S-98 Appendix G thinning stride, row-major max-symbol seed (seed_col, seed_row),
 *  and selected (rows, cols) for an S-111 frame at display scale 1 : display_scale_denom. */
GridThinningResult compute_s111_thinning_s98(const CurrentFrame& frame,
                                             double display_scale_denom,
                                             double r_max = kDefaultS111Rmax);

/** Portray active S-111 CurrentDataset frame using S-98 Appendix G scale-adaptive thinning.
 *  Emits identical Arrow DrawingInstruction schema as legacy portray_current(),
 *  drawing strictly cells satisfying (col - seed_col) % n == 0 && (row - seed_row) % n == 0
 *  (seed point always included). */
bool portray_current_thinned(const CurrentDataset& cur,
                             double display_scale_denom,
                             DrawingInstructions& out,
                             double r_max = kDefaultS111Rmax,
                             GridThinningResult* stats_out = nullptr,
                             std::string* err = nullptr);

}  // namespace s100
