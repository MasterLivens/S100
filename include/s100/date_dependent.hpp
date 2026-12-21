#pragma once

#include "s100/drawing_instructions.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace s100 {

/** Strict Gregorian calendar date (year, month 1..12, day 1..31). */
struct CalendarDate {
  int year{0};
  int month{0};
  int day{0};

  bool valid() const;
  bool operator==(const CalendarDate& o) const {
    return year == o.year && month == o.month && day == o.day;
  }
  bool operator!=(const CalendarDate& o) const { return !(*this == o); }
  bool operator<(const CalendarDate& o) const {
    if (year != o.year) return year < o.year;
    if (month != o.month) return month < o.month;
    return day < o.day;
  }
  bool operator<=(const CalendarDate& o) const { return !(o < *this); }
  bool operator>(const CalendarDate& o) const { return o < *this; }
  bool operator>=(const CalendarDate& o) const { return !(*this < o); }
};

bool is_leap_year(int year);
int days_in_month(int year, int month);

/** Parse strict ISO-8601 date `YYYY-MM-DD` with full Gregorian calendar validation. */
bool parse_iso_date(std::string_view s, CalendarDate& out);

/** Current UTC calendar date from system clock. */
CalendarDate today_utc();

/** Format as S-98 §12.9 `DD Mon YYYY` (English Title-case 3-letter month Jan..Dec). */
std::string format_date_s98(const CalendarDate& d);

/** Mariner-selected viewing date or viewing date range (S-98 §12.9). */
struct ViewingDateSpec {
  enum class Mode { Disabled, SingleDate, DateRange };

  Mode mode{Mode::Disabled};
  CalendarDate start{};
  CalendarDate end{};

  static ViewingDateSpec disabled() { return {}; }
  static ViewingDateSpec single(CalendarDate d) {
    ViewingDateSpec v;
    v.mode = Mode::SingleDate;
    v.start = d;
    v.end = d;
    return v;
  }
  static ViewingDateSpec range(CalendarDate s, CalendarDate e) {
    ViewingDateSpec v;
    v.mode = Mode::DateRange;
    v.start = s;
    v.end = e;
    return v;
  }

  bool active() const { return mode != Mode::Disabled; }
};

/** True iff viewing date/range is active and does NOT include `ref_date`. */
bool is_date_adjusted(const ViewingDateSpec& view, const CalendarDate& ref_date);

/** Exact S-98 §12.9 permanent HUD string when adjusted, or empty string when real-time/disabled.
 *  - Single date: `Display Not Real Time – Display is based on date DD Mon YYYY`
 *  - Date range:  `Display Not Real Time – Display is based on viewing date range from DD Mon YYYY to DD Mon YYYY` */
std::string format_not_real_time_hud(const ViewingDateSpec& view, const CalendarDate& ref_date);

/** All 8 S-100 Part 1 Table 1-2 `S100_IntervalType` closures. */
enum class IntervalClosure {
  Closed,   // closedInterval  [a, b]
  Open,     // openInterval    (a, b)
  GeLt,     // geLtInterval    [a, b)
  GtLe,     // gtLeInterval    (a, b]
  GeSemi,   // geSemiInterval  [a, +inf)
  GtSemi,   // gtSemiInterval  (a, +inf)
  LeSemi,   // leSemiInterval  (-inf, b]
  LtSemi,   // ltSemiInterval  (-inf, b)
};

/** S-100 Part 1 Table 1-3 `S100_TruncatedDate` (any subset of year/month/day present). */
struct TruncatedDate {
  std::optional<int> year;
  std::optional<int> month;
  std::optional<int> day;

  bool empty() const { return !year.has_value() && !month.has_value() && !day.has_value(); }
};

/** One committed `TimeValid` interval parsed from `DrawingInstruction::time_state`. */
struct TimeValidInterval {
  std::optional<TruncatedDate> start;
  std::optional<TruncatedDate> end;
  IntervalClosure closure{IntervalClosure::Closed};
};

/** Parse an `S100_TruncatedDate` (8-char compact or hyphenated) or ISO `DateTime` (UTC date). */
bool parse_truncated_date_or_datetime(std::string_view raw, TruncatedDate& out);

/** Parse `DrawingInstruction::time_state` into committed `TimeValidInterval` entries
 *  (accumulated with OR semantics; reset on `ClearTime`). */
std::vector<TimeValidInterval> parse_time_state(const std::vector<std::string>& time_state);

/** True iff `interval` overlaps the viewing date or viewing date range in `view`. */
bool interval_matches_viewing_date(const TimeValidInterval& interval, const ViewingDateSpec& view);

/** True iff `di` carries at least one committed `TimeValid` interval. */
bool is_date_dependent_instruction(const DrawingInstruction& di);

/** True iff `di` is a date-dependent highlight symbol (`CHDATD01` or VG `90022`). */
bool is_date_dependent_highlight_instruction(const DrawingInstruction& di);

/** True iff `di` is visible under `view` (always true when `!view.active()` or no `TimeValid` intervals). */
bool visible_at_viewing_date(const DrawingInstruction& di, const ViewingDateSpec& view);

/** Collect feature IDs whose date-dependent instructions are completely culled under `view`
 *  so that their `CHDATD01` (VG `90022`) highlight instructions are suppressed even after `ClearTime`. */
std::unordered_set<std::uint64_t> collect_culled_date_features(
    const DrawingInstructions& instructions,
    const ViewingDateSpec& view);

/** Combined per-instruction check: visible by `time_state` AND not a suppressed `CHDATD01` of a culled feature. */
bool instruction_visible_at_viewing_date(
    const DrawingInstruction& di,
    const ViewingDateSpec& view,
    const std::unordered_set<std::uint64_t>& culled_date_features);

}  // namespace s100
