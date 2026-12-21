#pragma once
// S-98 Ed 2.0.0 Appendix D-2 Water Level Adjustment (Option 1 & Option 2, S-102 ∩ S-104)
// (docs/water-level-adjustment-contract.md). Pure C++17, Qt-free.

#include "s100/coverage.hpp"
#include "s100/enhanced_safety_contour.hpp"
#include "s100/types.hpp"
#include "s100/water_level.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class WlaMode {
  Off,
  Option1SingleTime,
  Option2Period,
};

enum class WlaStatus {
  Off,
  Active,
  IncompatibleVerticalDatum,
  TimeOutOfRange,
  NoOverlap,
  ScaleIneligible,
  NoData,
};

struct WlaUtcTime {
  int year{0};
  int month{0};   // 1..12
  int day{0};     // 1..31
  int hour{0};    // 0..23
  int minute{0};  // 0..59
  int second{0};  // 0..59
  std::int64_t epoch_seconds{0};
};

struct WlaS104Input {
  const WaterLevelDataset* dataset{nullptr};
  std::uint64_t minimum_display_scale{0};  // 0 = unbounded
  std::uint64_t maximum_display_scale{0};  // 0 = unbounded
};

struct WaterLevelAdjustmentOptions {
  WlaMode mode{WlaMode::Off};  // S-98 Appendix D-2: WLA MUST default to OFF
  std::string time_iso;        // Option 1 UTC ISO-8601
  std::string from_iso;        // Option 2 start UTC ISO-8601
  std::string to_iso;          // Option 2 end UTC ISO-8601
  std::uint64_t msvs_denom{0}; // 0 = no scale gating
  std::optional<int> s102_vertical_datum;  // falls back to s102.vertical_datum when unset
};

struct WaterLevelAdjustmentResult {
  WlaStatus status{WlaStatus::Off};
  bool active{false};
  bool datum_compatible{true};
  bool time_in_range{true};
  bool has_s104_overlap{false};
  std::size_t adjusted_cell_count{0};
  CoverageDataset adjusted_s102;
  Bounds wla_bounds;
  std::vector<EscEdge> wla_boundary_edges;
  std::string hud_text;
};

/** Strict ISO-8601 UTC timestamp parser for CLI / user input:
 *  accepts YYYY-MM-DDTHH:MM:SSZ, YYYY-MM-DDTHH:MMZ, YYYY-MM-DDTHH:MM:SS.fffZ,
 *  or +00:00 suffix. Rejects non-UTC offsets, missing time, or invalid calendar dates. */
bool parse_wla_iso_utc(std::string_view iso, WlaUtcTime& out, std::string* err = nullptr);

/** Format a UTC timestamp in S-98 Appendix D-2 format: "HH:MM DD Mon YYYY" (English 3-letter month). */
std::string format_wla_s98_utc(const WlaUtcTime& t);

/** Format exact S-98 permanent HUD string for the given mode/status/timestamps. */
std::string format_wla_hud_text(WlaMode mode, WlaStatus status,
                                const WlaUtcTime* time_or_from = nullptr,
                                const WlaUtcTime* to = nullptr);

/** Select contributing S-104 frame indices for Option 1 (single time) or Option 2 (period [from, to]).
 *  Returns false if frames are empty or the S-104 time range does not cover the requested time/period. */
bool select_wla_frames(const WaterLevelDataset& wl, WlaMode mode,
                       const WlaUtcTime& time_or_from, const WlaUtcTime* to,
                       std::vector<std::size_t>& out_indices);

/** Compute S-98 Appendix D-2 Water Level Adjustment over S-102 ∩ S-104.
 *  When mode == Off, returns status=Off, active=false, and an unadjusted copy of s102. */
WaterLevelAdjustmentResult compute_water_level_adjustment(
    const CoverageDataset& s102,
    const std::vector<WlaS104Input>& s104_inputs,
    const WaterLevelAdjustmentOptions& opts);

}  // namespace s100
