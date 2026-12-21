#include "s100/date_dependent.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <string>
#include <string_view>

namespace s100 {
namespace {

std::string_view trim_sv(std::string_view s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n')) {
    s.remove_prefix(1);
  }
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) {
    s.remove_suffix(1);
  }
  return s;
}

bool is_all_digits(std::string_view s) {
  if (s.empty()) return false;
  for (char c : s) {
    if (c < '0' || c > '9') return false;
  }
  return true;
}

bool is_all_dashes(std::string_view s) {
  if (s.empty()) return false;
  for (char c : s) {
    if (c != '-') return false;
  }
  return true;
}

int parse_uint_sv(std::string_view s) {
  int v = 0;
  for (char c : s) v = v * 10 + (c - '0');
  return v;
}

// Howard Hinnant's exact civil <-> serial days conversion (proleptic Gregorian).
long long days_from_civil(int y, int m, int d) {
  y -= (m <= 2) ? 1 : 0;
  const long long era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153u * static_cast<unsigned>(m + (m > 2 ? -3 : 9)) + 2u) / 5u +
                       static_cast<unsigned>(d) - 1u;
  const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
  return era * 146097LL + static_cast<long long>(doe) - 719468LL;
}

CalendarDate civil_from_days(long long z) {
  z += 719468LL;
  const long long era = (z >= 0 ? z : z - 146096LL) / 146097LL;
  const unsigned doe = static_cast<unsigned>(z - era * 146097LL);
  const unsigned yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
  const long long y = static_cast<long long>(yoe) + era * 400LL;
  const unsigned doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
  const unsigned mp = (5u * doy + 2u) / 153u;
  const unsigned d = doy - (153u * mp + 2u) / 5u + 1u;
  const unsigned m = mp + (mp < 10u ? 3u : -9u);
  CalendarDate out;
  out.year = static_cast<int>(y + (m <= 2u ? 1 : 0));
  out.month = static_cast<int>(m);
  out.day = static_cast<int>(d);
  return out;
}

CalendarDate add_days(CalendarDate d, long long delta) {
  return civil_from_days(days_from_civil(d.year, d.month, d.day) + delta);
}

bool parse_closure(std::string_view sv, IntervalClosure& out) {
  sv = trim_sv(sv);
  if (sv.empty() || sv == "closedInterval") { out = IntervalClosure::Closed; return true; }
  if (sv == "openInterval") { out = IntervalClosure::Open; return true; }
  if (sv == "geLtInterval") { out = IntervalClosure::GeLt; return true; }
  if (sv == "gtLeInterval") { out = IntervalClosure::GtLe; return true; }
  if (sv == "geSemiInterval") { out = IntervalClosure::GeSemi; return true; }
  if (sv == "gtSemiInterval") { out = IntervalClosure::GtSemi; return true; }
  if (sv == "leSemiInterval") { out = IntervalClosure::LeSemi; return true; }
  if (sv == "ltSemiInterval") { out = IntervalClosure::LtSemi; return true; }
  return false;
}

// Parse an ISO-8601 DateTime string (compact YYYYMMDDTHHMMSS... or extended YYYY-MM-DDTHH:MM:SS...)
// and convert to UTC calendar date.
bool parse_datetime_utc_date(std::string_view raw, CalendarDate& out) {
  raw = trim_sv(raw);
  const auto tpos = raw.find('T');
  if (tpos == std::string_view::npos) return false;
  const std::string_view date_part = raw.substr(0, tpos);
  std::string_view time_part = raw.substr(tpos + 1);

  CalendarDate d{};
  if (date_part.size() == 10 && date_part[4] == '-' && date_part[7] == '-') {
    if (!parse_iso_date(date_part, d)) return false;
  } else if (date_part.size() == 8 && is_all_digits(date_part)) {
    d.year = parse_uint_sv(date_part.substr(0, 4));
    d.month = parse_uint_sv(date_part.substr(4, 2));
    d.day = parse_uint_sv(date_part.substr(6, 2));
    if (!d.valid()) return false;
  } else {
    return false;
  }

  // Parse timezone suffix if any (Z, +HH:MM, -HH:MM, +HHMM, -HHMM, +HH, -HH).
  int tz_offset_min = 0;  // local - UTC in minutes
  if (!time_part.empty() && (time_part.back() == 'Z' || time_part.back() == 'z')) {
    time_part.remove_suffix(1);
  } else {
    std::size_t tz_pos = std::string_view::npos;
    for (std::size_t i = 0; i < time_part.size(); ++i) {
      if (time_part[i] == '+' || time_part[i] == '-') {
        tz_pos = i;
        break;
      }
    }
    if (tz_pos != std::string_view::npos) {
      const int sign = (time_part[tz_pos] == '+') ? 1 : -1;
      const std::string_view tz = time_part.substr(tz_pos + 1);
      time_part = time_part.substr(0, tz_pos);
      int tz_h = 0, tz_m = 0;
      if (tz.size() == 5 && tz[2] == ':' && is_all_digits(tz.substr(0, 2)) && is_all_digits(tz.substr(3, 2))) {
        tz_h = parse_uint_sv(tz.substr(0, 2));
        tz_m = parse_uint_sv(tz.substr(3, 2));
      } else if (tz.size() == 4 && is_all_digits(tz)) {
        tz_h = parse_uint_sv(tz.substr(0, 2));
        tz_m = parse_uint_sv(tz.substr(2, 2));
      } else if (tz.size() == 2 && is_all_digits(tz)) {
        tz_h = parse_uint_sv(tz);
      } else {
        return false;
      }
      if (tz_h > 23 || tz_m > 59) return false;
      tz_offset_min = sign * (tz_h * 60 + tz_m);
    }
  }

  // Strip fractional seconds if present.
  const auto dot = time_part.find('.');
  if (dot != std::string_view::npos) {
    time_part = time_part.substr(0, dot);
  }

  int hh = 0, mm = 0, ss = 0;
  if (time_part.size() == 8 && time_part[2] == ':' && time_part[5] == ':' &&
      is_all_digits(time_part.substr(0, 2)) && is_all_digits(time_part.substr(3, 2)) &&
      is_all_digits(time_part.substr(6, 2))) {
    hh = parse_uint_sv(time_part.substr(0, 2));
    mm = parse_uint_sv(time_part.substr(3, 2));
    ss = parse_uint_sv(time_part.substr(6, 2));
  } else if (time_part.size() == 6 && is_all_digits(time_part)) {
    hh = parse_uint_sv(time_part.substr(0, 2));
    mm = parse_uint_sv(time_part.substr(2, 2));
    ss = parse_uint_sv(time_part.substr(4, 2));
  } else if (time_part.size() == 5 && time_part[2] == ':' &&
             is_all_digits(time_part.substr(0, 2)) && is_all_digits(time_part.substr(3, 2))) {
    hh = parse_uint_sv(time_part.substr(0, 2));
    mm = parse_uint_sv(time_part.substr(3, 2));
  } else if (time_part.size() == 4 && is_all_digits(time_part)) {
    hh = parse_uint_sv(time_part.substr(0, 2));
    mm = parse_uint_sv(time_part.substr(2, 2));
  } else {
    return false;
  }
  if (hh > 24 || mm > 59 || ss > 60) return false;
  if (hh == 24 && (mm != 0 || ss != 0)) return false;

  // Convert local minutes-of-day minus tz_offset_min to UTC day delta.
  const int total_min = hh * 60 + mm - tz_offset_min;
  long long day_delta = 0;
  if (total_min < 0) {
    day_delta = -(((-total_min) + 1439) / 1440);
  } else if (total_min >= 1440) {
    day_delta = total_min / 1440;
  }
  out = (day_delta == 0) ? d : add_days(d, day_delta);
  return true;
}

// Resolve a TruncatedDate in a concrete calendar year `Y` (and optional month `M` for day-only)
// into a concrete closed [earliest, latest] span for that bound.
// Handles Feb 29 in non-leap years cleanly:
//   - for lower-bound start: Feb 29 in non-leap year maps to Mar 1 (earliest real day >= Feb 29)
//   - for upper-bound end:   Feb 29 in non-leap year maps to Feb 28 (latest real day <= Feb 29)
bool resolve_bound_in_year(const TruncatedDate& td, int y, bool is_upper_bound,
                           CalendarDate& earliest, CalendarDate& latest) {
  const int year = td.year.value_or(y);
  if (!td.month.has_value() && !td.day.has_value()) {
    earliest = CalendarDate{year, 1, 1};
    latest = CalendarDate{year, 12, 31};
    return earliest.valid() && latest.valid();
  }
  if (td.month.has_value() && !td.day.has_value()) {
    const int m = *td.month;
    if (m < 1 || m > 12) return false;
    earliest = CalendarDate{year, m, 1};
    latest = CalendarDate{year, m, days_in_month(year, m)};
    return true;
  }
  if (td.month.has_value() && td.day.has_value()) {
    const int m = *td.month;
    const int d = *td.day;
    if (m < 1 || m > 12 || d < 1 || d > 31) return false;
    const int dim = days_in_month(year, m);
    if (d <= dim) {
      earliest = CalendarDate{year, m, d};
      latest = earliest;
      return true;
    }
    if (m == 2 && d == 29) {
      // Non-leap year Feb 29 clamping:
      // as start bound -> Mar 1; as end bound -> Feb 28.
      // Thus [Feb 29, Feb 29] -> [Mar 1, Feb 28] (empty),
      // [Feb 20, Feb 29] -> [Feb 20, Feb 28], [Feb 29, Mar 10] -> [Mar 1, Mar 10].
      if (is_upper_bound) {
        earliest = CalendarDate{year, 2, 28};
        latest = earliest;
      } else {
        earliest = CalendarDate{year, 3, 1};
        latest = earliest;
      }
      return true;
    }
    return false;
  }
  return false;
}

// Evaluate a concrete [start_earliest..start_latest] / [end_earliest..end_latest] pair
// with `closure` against viewing range [v_start, v_end].
bool eval_concrete_span(const std::optional<CalendarDate>& s_early,
                        const std::optional<CalendarDate>& s_late,
                        const std::optional<CalendarDate>& e_early,
                        const std::optional<CalendarDate>& e_late,
                        IntervalClosure closure,
                        const CalendarDate& v_start,
                        const CalendarDate& v_end) {
  std::optional<CalendarDate> lo;
  std::optional<CalendarDate> hi;

  switch (closure) {
    case IntervalClosure::Closed:
      if (!s_early || !e_late) return false;
      lo = *s_early;
      hi = *e_late;
      break;
    case IntervalClosure::Open:
      if (!s_late || !e_early) return false;
      lo = add_days(*s_late, 1);
      hi = add_days(*e_early, -1);
      break;
    case IntervalClosure::GeLt:
      if (!s_early || !e_early) return false;
      lo = *s_early;
      hi = add_days(*e_early, -1);
      break;
    case IntervalClosure::GtLe:
      if (!s_late || !e_late) return false;
      lo = add_days(*s_late, 1);
      hi = *e_late;
      break;
    case IntervalClosure::GeSemi:
      if (!s_early) return false;
      lo = *s_early;
      break;
    case IntervalClosure::GtSemi:
      if (!s_late) return false;
      lo = add_days(*s_late, 1);
      break;
    case IntervalClosure::LeSemi:
      if (!e_late) return false;
      hi = *e_late;
      break;
    case IntervalClosure::LtSemi:
      if (!e_early) return false;
      hi = add_days(*e_early, -1);
      break;
  }

  if (lo && hi && *lo > *hi) return false;  // empty interval
  if (lo && *lo > v_end) return false;
  if (hi && *hi < v_start) return false;
  return true;
}

bool needs_start_bound(IntervalClosure c) {
  return c != IntervalClosure::LeSemi && c != IntervalClosure::LtSemi;
}

bool needs_end_bound(IntervalClosure c) {
  return c != IntervalClosure::GeSemi && c != IntervalClosure::GtSemi;
}

bool is_day_only_td(const std::optional<TruncatedDate>& td) {
  return td.has_value() && !td->year.has_value() && !td->month.has_value() && td->day.has_value();
}

}  // namespace

bool is_leap_year(int year) {
  return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

int days_in_month(int year, int month) {
  static constexpr std::array<int, 12> kDays = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month < 1 || month > 12) return 0;
  if (month == 2 && is_leap_year(year)) return 29;
  return kDays[static_cast<std::size_t>(month - 1)];
}

bool CalendarDate::valid() const {
  if (year < 1 || year > 9999) return false;
  if (month < 1 || month > 12) return false;
  const int dim = days_in_month(year, month);
  return day >= 1 && day <= dim;
}

bool parse_iso_date(std::string_view s, CalendarDate& out) {
  s = trim_sv(s);
  if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
  if (!is_all_digits(s.substr(0, 4)) || !is_all_digits(s.substr(5, 2)) ||
      !is_all_digits(s.substr(8, 2))) {
    return false;
  }
  CalendarDate d;
  d.year = parse_uint_sv(s.substr(0, 4));
  d.month = parse_uint_sv(s.substr(5, 2));
  d.day = parse_uint_sv(s.substr(8, 2));
  if (!d.valid()) return false;
  out = d;
  return true;
}

CalendarDate today_utc() {
  const auto now = std::chrono::system_clock::now();
  const std::time_t tt = std::chrono::system_clock::to_time_t(now);
  std::tm utc_tm{};
#if defined(_WIN32)
  gmtime_s(&utc_tm, &tt);
#else
  gmtime_r(&tt, &utc_tm);
#endif
  return CalendarDate{utc_tm.tm_year + 1900, utc_tm.tm_mon + 1, utc_tm.tm_mday};
}

std::string format_date_s98(const CalendarDate& d) {
  static constexpr std::array<const char*, 12> kMonths = {
      "Jan", "Feb", "Mar", "Apr", "May", "Jun",
      "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  if (!d.valid()) return "";
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%02d %s %04d", d.day,
                kMonths[static_cast<std::size_t>(d.month - 1)], d.year);
  return std::string(buf);
}

bool is_date_adjusted(const ViewingDateSpec& view, const CalendarDate& ref_date) {
  if (!view.active() || !ref_date.valid() || !view.start.valid()) return false;
  if (view.mode == ViewingDateSpec::Mode::SingleDate) {
    return view.start != ref_date;
  }
  if (!view.end.valid()) return false;
  return ref_date < view.start || ref_date > view.end;
}

std::string format_not_real_time_hud(const ViewingDateSpec& view, const CalendarDate& ref_date) {
  if (!is_date_adjusted(view, ref_date)) return "";
  // U+2013 EN DASH in UTF-8: \xE2\x80\x93
  if (view.mode == ViewingDateSpec::Mode::SingleDate) {
    return "Display Not Real Time \xE2\x80\x93 Display is based on date " +
           format_date_s98(view.start);
  }
  return "Display Not Real Time \xE2\x80\x93 Display is based on viewing date range from " +
         format_date_s98(view.start) + " to " + format_date_s98(view.end);
}

bool parse_truncated_date_or_datetime(std::string_view raw, TruncatedDate& out) {
  raw = trim_sv(raw);
  out = TruncatedDate{};
  if (raw.empty()) return false;

  // 1. DateTime (contains 'T')
  if (raw.find('T') != std::string_view::npos) {
    CalendarDate dt{};
    if (!parse_datetime_utc_date(raw, dt)) return false;
    out.year = dt.year;
    out.month = dt.month;
    out.day = dt.day;
    return true;
  }

  // 2. 8-character compact S-100 TruncatedDate: YYYYMMDD, ----MMDD, ----MM--, YYYYMM--, YYYY----, ------DD, YYYY--DD
  if (raw.size() == 8) {
    const std::string_view ys = raw.substr(0, 4);
    const std::string_view ms = raw.substr(4, 2);
    const std::string_view ds = raw.substr(6, 2);
    const bool y_dig = is_all_digits(ys), y_dash = is_all_dashes(ys);
    const bool m_dig = is_all_digits(ms), m_dash = is_all_dashes(ms);
    const bool d_dig = is_all_digits(ds), d_dash = is_all_dashes(ds);
    if ((y_dig || y_dash) && (m_dig || m_dash) && (d_dig || d_dash)) {
      if (y_dig) out.year = parse_uint_sv(ys);
      if (m_dig) out.month = parse_uint_sv(ms);
      if (d_dig) out.day = parse_uint_sv(ds);
      if (out.empty()) return false;
      if (out.month && (*out.month < 1 || *out.month > 12)) return false;
      if (out.day && (*out.day < 1 || *out.day > 31)) return false;
      if (out.year && out.month && out.day) {
        if (!CalendarDate{*out.year, *out.month, *out.day}.valid()) return false;
      } else if (out.month && out.day) {
        // Validate against leap year 2024 so ----0229 is accepted as a valid periodic date.
        if (*out.day > days_in_month(2024, *out.month)) return false;
      }
      return true;
    }
  }

  // 3. Hyphenated ISO-8601 forms:
  //    YYYY-MM-DD (10), YYYY-MM (7), YYYY (4), --MM-DD (7), ----MM-DD (9),
  //    --MM (4), --MM-- (6), ---DD (5), YYYY-MM-- (9)
  if (raw.size() == 10 && raw[4] == '-' && raw[7] == '-') {
    CalendarDate d{};
    if (parse_iso_date(raw, d)) {
      out.year = d.year;
      out.month = d.month;
      out.day = d.day;
      return true;
    }
    // Also handle ----MM-DD? (9 chars handled below) or -----MM-DD? no.
  }
  if (raw.size() == 7 && raw[0] == '-' && raw[1] == '-' && raw[4] == '-' &&
      is_all_digits(raw.substr(2, 2)) && is_all_digits(raw.substr(5, 2))) {
    // --MM-DD
    const int m = parse_uint_sv(raw.substr(2, 2));
    const int d = parse_uint_sv(raw.substr(5, 2));
    if (m < 1 || m > 12 || d < 1 || d > days_in_month(2024, m)) return false;
    out.month = m;
    out.day = d;
    return true;
  }
  if (raw.size() == 9 && is_all_dashes(raw.substr(0, 4)) && raw[6] == '-' &&
      is_all_digits(raw.substr(4, 2)) && is_all_digits(raw.substr(7, 2))) {
    // ----MM-DD
    const int m = parse_uint_sv(raw.substr(4, 2));
    const int d = parse_uint_sv(raw.substr(7, 2));
    if (m < 1 || m > 12 || d < 1 || d > days_in_month(2024, m)) return false;
    out.month = m;
    out.day = d;
    return true;
  }
  if (raw.size() == 7 && raw[4] == '-' && is_all_digits(raw.substr(0, 4)) &&
      is_all_digits(raw.substr(5, 2))) {
    // YYYY-MM
    const int y = parse_uint_sv(raw.substr(0, 4));
    const int m = parse_uint_sv(raw.substr(5, 2));
    if (y < 1 || m < 1 || m > 12) return false;
    out.year = y;
    out.month = m;
    return true;
  }
  if (raw.size() == 9 && raw[4] == '-' && raw[7] == '-' && raw[8] == '-' &&
      is_all_digits(raw.substr(0, 4)) && is_all_digits(raw.substr(5, 2))) {
    // YYYY-MM--
    const int y = parse_uint_sv(raw.substr(0, 4));
    const int m = parse_uint_sv(raw.substr(5, 2));
    if (y < 1 || m < 1 || m > 12) return false;
    out.year = y;
    out.month = m;
    return true;
  }
  if (raw.size() == 4 && is_all_digits(raw)) {
    // YYYY
    const int y = parse_uint_sv(raw);
    if (y < 1) return false;
    out.year = y;
    return true;
  }
  if (raw.size() == 4 && raw[0] == '-' && raw[1] == '-' && is_all_digits(raw.substr(2, 2))) {
    // --MM
    const int m = parse_uint_sv(raw.substr(2, 2));
    if (m < 1 || m > 12) return false;
    out.month = m;
    return true;
  }
  if (raw.size() == 6 && raw[0] == '-' && raw[1] == '-' && raw[4] == '-' && raw[5] == '-' &&
      is_all_digits(raw.substr(2, 2))) {
    // --MM--
    const int m = parse_uint_sv(raw.substr(2, 2));
    if (m < 1 || m > 12) return false;
    out.month = m;
    return true;
  }
  if (raw.size() == 5 && raw.substr(0, 3) == "---" && is_all_digits(raw.substr(3, 2))) {
    // ---DD
    const int d = parse_uint_sv(raw.substr(3, 2));
    if (d < 1 || d > 31) return false;
    out.day = d;
    return true;
  }

  return false;
}

std::vector<TimeValidInterval> parse_time_state(const std::vector<std::string>& time_state) {
  std::vector<TimeValidInterval> out;
  std::optional<TruncatedDate> pending_start;
  std::optional<TruncatedDate> pending_end;

  for (const auto& elem : time_state) {
    const std::string_view sv = trim_sv(elem);
    if (sv.empty()) continue;

    const auto colon = sv.find(':');
    const std::string_view cmd = (colon == std::string_view::npos) ? sv : trim_sv(sv.substr(0, colon));
    const std::string_view params = (colon == std::string_view::npos) ? std::string_view{}
                                                                       : trim_sv(sv.substr(colon + 1));

    if (cmd == "ClearTime") {
      out.clear();
      pending_start.reset();
      pending_end.reset();
      continue;
    }

    if (cmd == "Date" || cmd == "DateTime") {
      pending_start.reset();
      pending_end.reset();
      const auto comma = params.find(',');
      if (comma == std::string_view::npos) {
        TruncatedDate s{};
        if (parse_truncated_date_or_datetime(params, s)) {
          pending_start = s;
        }
      } else {
        const std::string_view s_raw = trim_sv(params.substr(0, comma));
        const std::string_view e_raw = trim_sv(params.substr(comma + 1));
        if (!s_raw.empty()) {
          TruncatedDate s{};
          if (parse_truncated_date_or_datetime(s_raw, s)) pending_start = s;
        }
        if (!e_raw.empty()) {
          TruncatedDate e{};
          if (parse_truncated_date_or_datetime(e_raw, e)) pending_end = e;
        }
      }
      continue;
    }

    if (cmd == "Time") {
      // Time-of-day only; calendar date bounds unchanged.
      continue;
    }

    if (cmd == "TimeValid") {
      IntervalClosure closure = IntervalClosure::Closed;
      if (!parse_closure(params, closure)) {
        closure = IntervalClosure::Closed;
      }
      // If single-bound closure received only pending_start for LeSemi/LtSemi (defensive)
      std::optional<TruncatedDate> s = pending_start;
      std::optional<TruncatedDate> e = pending_end;
      if ((closure == IntervalClosure::LeSemi || closure == IntervalClosure::LtSemi) &&
          !e.has_value() && s.has_value()) {
        e = s;
        s.reset();
      }
      if (s.has_value() || e.has_value()) {
        out.push_back(TimeValidInterval{s, e, closure});
      }
      pending_start.reset();
      pending_end.reset();
    }
  }
  return out;
}

bool interval_matches_viewing_date(const TimeValidInterval& iv, const ViewingDateSpec& view) {
  if (!view.active()) return true;
  if (!view.start.valid()) return true;
  const CalendarDate v_start = view.start;
  const CalendarDate v_end =
      (view.mode == ViewingDateSpec::Mode::DateRange && view.end.valid()) ? view.end : view.start;
  if (v_end < v_start) return false;

  const bool need_s = needs_start_bound(iv.closure);
  const bool need_e = needs_end_bound(iv.closure);
  if (need_s && !iv.start.has_value()) return false;
  if (need_e && !iv.end.has_value()) return false;

  // Case 1: Day-of-month periodic (------DD without year or month).
  if ((need_s && is_day_only_td(iv.start)) || (need_e && is_day_only_td(iv.end))) {
    // Iterate every month overlapping [v_start - 1 month, v_end + 1 month].
    int y = v_start.year;
    int m = v_start.month - 1;
    if (m < 1) { m = 12; --y; }
    int end_y = v_end.year;
    int end_m = v_end.month + 1;
    if (end_m > 12) { end_m = 1; ++end_y; }

    while (y < end_y || (y == end_y && m <= end_m)) {
      std::optional<CalendarDate> se, sl, ee, el;
      int ey = y, em = m;
      if (need_s && need_e && is_day_only_td(iv.start) && is_day_only_td(iv.end) &&
          *iv.end->day < *iv.start->day) {
        ++em;
        if (em > 12) { em = 1; ++ey; }
      }
      if (need_s) {
        const int dim = days_in_month(y, m);
        const int d = *iv.start->day;
        if (d <= dim) {
          se = CalendarDate{y, m, d};
          sl = se;
        } else {
          // Day doesn't exist in this shorter month: advance start to 1st of next month.
          int ny = y, nm = m + 1;
          if (nm > 12) { nm = 1; ++ny; }
          se = CalendarDate{ny, nm, 1};
          sl = se;
        }
      }
      if (need_e) {
        const int dim = days_in_month(ey, em);
        const int d = std::min(*iv.end->day, dim);
        ee = CalendarDate{ey, em, d};
        el = ee;
      }
      if (eval_concrete_span(se, sl, ee, el, iv.closure, v_start, v_end)) return true;
      ++m;
      if (m > 12) { m = 1; ++y; }
    }
    return false;
  }

  // Case 2: Fully fixed (every required bound specifies an explicit year).
  const bool s_fixed = !need_s || iv.start->year.has_value();
  const bool e_fixed = !need_e || iv.end->year.has_value();
  if (s_fixed && e_fixed) {
    std::optional<CalendarDate> se, sl, ee, el;
    if (need_s) {
      CalendarDate a{}, b{};
      if (!resolve_bound_in_year(*iv.start, *iv.start->year, false, a, b)) return false;
      se = a;
      sl = b;
    }
    if (need_e) {
      CalendarDate a{}, b{};
      if (!resolve_bound_in_year(*iv.end, *iv.end->year, true, a, b)) return false;
      ee = a;
      el = b;
    }
    return eval_concrete_span(se, sl, ee, el, iv.closure, v_start, v_end);
  }

  // Case 3: Periodic (annual, e.g. ----MMDD, ----MM--, including year-wrapping ----1101..----0301).
  bool wraps_year = false;
  if (need_s && need_e && !iv.start->year.has_value() && !iv.end->year.has_value() &&
      iv.start->month.has_value() && iv.end->month.has_value()) {
    const int sm = *iv.start->month;
    const int em = *iv.end->month;
    const int sd = iv.start->day.value_or(1);
    const int ed = iv.end->day.value_or(31);
    if (em < sm || (em == sm && ed < sd)) {
      wraps_year = true;
    }
  }

  const int y_lo = v_start.year - 1;
  const int y_hi = v_end.year + 1;
  for (int y = y_lo; y <= y_hi; ++y) {
    std::optional<CalendarDate> se, sl, ee, el;
    if (need_s) {
      CalendarDate a{}, b{};
      const int sy = iv.start->year.value_or(y);
      if (!resolve_bound_in_year(*iv.start, sy, false, a, b)) continue;
      se = a;
      sl = b;
    }
    if (need_e) {
      CalendarDate a{}, b{};
      const int ey = iv.end->year.value_or(wraps_year ? (y + 1) : y);
      if (!resolve_bound_in_year(*iv.end, ey, true, a, b)) continue;
      ee = a;
      el = b;
    }
    if (eval_concrete_span(se, sl, ee, el, iv.closure, v_start, v_end)) {
      return true;
    }
  }
  return false;
}

bool is_date_dependent_instruction(const DrawingInstruction& di) {
  return !parse_time_state(di.time_state).empty();
}

bool is_date_dependent_highlight_instruction(const DrawingInstruction& di) {
  if (di.symbol_ref == "CHDATD01") return true;
  for (const auto& vg : di.viewing_groups) {
    if (vg == "90022") return true;
  }
  return false;
}

bool visible_at_viewing_date(const DrawingInstruction& di, const ViewingDateSpec& view) {
  if (!view.active()) return true;
  const auto intervals = parse_time_state(di.time_state);
  if (intervals.empty()) return true;
  for (const auto& iv : intervals) {
    if (interval_matches_viewing_date(iv, view)) return true;
  }
  return false;
}

std::unordered_set<std::uint64_t> collect_culled_date_features(
    const DrawingInstructions& instructions,
    const ViewingDateSpec& view) {
  std::unordered_set<std::uint64_t> culled;
  if (!view.active()) return culled;

  std::unordered_set<std::uint64_t> surviving;
  for (const auto& di : instructions) {
    if (!is_date_dependent_instruction(di)) continue;
    if (visible_at_viewing_date(di, view)) {
      surviving.insert(di.feature_id);
    } else {
      culled.insert(di.feature_id);
    }
  }
  for (const auto fid : surviving) {
    culled.erase(fid);
  }
  return culled;
}

bool instruction_visible_at_viewing_date(
    const DrawingInstruction& di,
    const ViewingDateSpec& view,
    const std::unordered_set<std::uint64_t>& culled_date_features) {
  if (!view.active()) return true;
  if (!visible_at_viewing_date(di, view)) return false;
  if (is_date_dependent_highlight_instruction(di) &&
      culled_date_features.count(di.feature_id) > 0) {
    return false;
  }
  return true;
}

}  // namespace s100
