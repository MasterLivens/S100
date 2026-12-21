#include "s100/water_level_adjustment.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace s100 {
namespace {

bool is_leap_year(int y) {
  return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int days_in_month(int y, int m) {
  static constexpr int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m < 1 || m > 12) return 0;
  if (m == 2 && is_leap_year(y)) return 29;
  return kDays[m - 1];
}

std::int64_t days_from_civil(int y, int m, int d) {
  y -= (m <= 2) ? 1 : 0;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153u * static_cast<unsigned>(m + (m > 2 ? -3 : 9)) + 2u) / 5u +
                       static_cast<unsigned>(d) - 1u;
  const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
  return static_cast<std::int64_t>(era) * 146097 + static_cast<std::int64_t>(doe) - 719468;
}

bool parse_digits(std::string_view s, std::size_t pos, std::size_t count, int& out) {
  if (pos + count > s.size()) return false;
  int v = 0;
  for (std::size_t i = 0; i < count; ++i) {
    const char c = s[pos + i];
    if (c < '0' || c > '9') return false;
    v = v * 10 + (c - '0');
  }
  out = v;
  return true;
}

bool parse_iso_utc_impl(std::string_view raw, bool allow_compact_or_unzoned, WlaUtcTime& out,
                        std::string* err) {
  while (!raw.empty() && (raw.front() == ' ' || raw.front() == '\t')) raw.remove_prefix(1);
  while (!raw.empty() && (raw.back() == ' ' || raw.back() == '\t')) raw.remove_suffix(1);
  if (raw.empty()) {
    if (err) *err = "empty ISO-8601 UTC timestamp";
    return false;
  }

  int Y = 0, M = 0, D = 0, h = 0, m = 0, s = 0;
  std::size_t pos = 0;

  // Extended ISO-8601: YYYY-MM-DDTHH:MM[:SS[.fff]](Z|+00:00)
  if (raw.size() >= 16 && raw[4] == '-' && raw[7] == '-' && (raw[10] == 'T' || raw[10] == 't')) {
    if (!parse_digits(raw, 0, 4, Y) || !parse_digits(raw, 5, 2, M) ||
        !parse_digits(raw, 8, 2, D) || !parse_digits(raw, 11, 2, h) || raw[13] != ':' ||
        !parse_digits(raw, 14, 2, m)) {
      if (err) *err = "malformed ISO-8601 UTC timestamp: " + std::string(raw);
      return false;
    }
    pos = 16;
    if (pos < raw.size() && raw[pos] == ':') {
      if (!parse_digits(raw, pos + 1, 2, s)) {
        if (err) *err = "malformed seconds in ISO-8601 UTC timestamp: " + std::string(raw);
        return false;
      }
      pos += 3;
      if (pos < raw.size() && raw[pos] == '.') {
        ++pos;
        std::size_t fcount = 0;
        while (pos < raw.size() && raw[pos] >= '0' && raw[pos] <= '9') {
          ++pos;
          ++fcount;
        }
        if (fcount == 0) {
          if (err) *err = "malformed fractional seconds in ISO-8601 UTC timestamp: " + std::string(raw);
          return false;
        }
      }
    }
  } else if (allow_compact_or_unzoned && raw.size() >= 15 &&
             (raw[8] == 'T' || raw[8] == 't')) {
    // Compact S-104 HDF5 form: YYYYMMDDTHHMMSS[Z]
    if (!parse_digits(raw, 0, 4, Y) || !parse_digits(raw, 4, 2, M) ||
        !parse_digits(raw, 6, 2, D) || !parse_digits(raw, 9, 2, h) ||
        !parse_digits(raw, 11, 2, m) || !parse_digits(raw, 13, 2, s)) {
      if (err) *err = "malformed compact ISO-8601 UTC timestamp: " + std::string(raw);
      return false;
    }
    pos = 15;
  } else {
    if (err) *err = "invalid ISO-8601 UTC timestamp: " + std::string(raw);
    return false;
  }

  const std::string_view tail = raw.substr(pos);
  const bool utc_suffix = (tail == "Z" || tail == "z" || tail == "+00:00" || tail == "+0000");
  if (!utc_suffix && !(allow_compact_or_unzoned && tail.empty())) {
    if (err) *err = "ISO-8601 timestamp must be UTC (Z or +00:00): " + std::string(raw);
    return false;
  }

  if (Y < 1900 || Y > 9999 || M < 1 || M > 12 || D < 1 || D > days_in_month(Y, M) ||
      h < 0 || h > 23 || m < 0 || m > 59 || s < 0 || s > 59) {
    if (err) *err = "out-of-range calendar date/time in ISO-8601 UTC timestamp: " + std::string(raw);
    return false;
  }

  out.year = Y;
  out.month = M;
  out.day = D;
  out.hour = h;
  out.minute = m;
  out.second = s;
  out.epoch_seconds = days_from_civil(Y, M, D) * 86400 +
                      static_cast<std::int64_t>(h) * 3600 +
                      static_cast<std::int64_t>(m) * 60 +
                      static_cast<std::int64_t>(s);
  return true;
}

bool is_valid_value(float v, float fill) {
  if (!std::isfinite(v)) return false;
  if (std::isfinite(fill)) {
    const float tol = std::max(1.0f, 1e-3f * std::max(std::fabs(v), std::fabs(fill)));
    if (std::fabs(v - fill) <= tol) return false;
  }
  return true;
}

bool bounds_intersect(const Bounds& a, const Bounds& b) {
  if (!a.valid || !b.valid) return false;
  return !(a.east <= b.west || b.east <= a.west || a.north <= b.south || b.north <= a.south);
}

Bounds grid_cell_bounds(const CoverageGrid& g) {
  Bounds b;
  if (g.nrows == 0 || g.ncols == 0) return b;
  const double dx = std::fabs(g.spacing_x);
  const double dy = std::fabs(g.spacing_y);
  if (dx <= 0.0 || dy <= 0.0) return b;
  const double x0 = g.origin_x;
  const double x1 = g.origin_x + static_cast<double>(g.ncols - 1) * g.spacing_x;
  const double y0 = g.origin_y;
  const double y1 = g.origin_y + static_cast<double>(g.nrows - 1) * g.spacing_y;
  b.west = std::min(x0, x1) - 0.5 * dx;
  b.east = std::max(x0, x1) + 0.5 * dx;
  b.south = std::min(y0, y1) - 0.5 * dy;
  b.north = std::max(y0, y1) + 0.5 * dy;
  b.valid = true;
  return b;
}

void expand_bounds(Bounds& acc, double w, double s, double e, double n) {
  if (!acc.valid) {
    acc.west = w;
    acc.south = s;
    acc.east = e;
    acc.north = n;
    acc.valid = true;
  } else {
    acc.west = std::min(acc.west, w);
    acc.south = std::min(acc.south, s);
    acc.east = std::max(acc.east, e);
    acc.north = std::max(acc.north, n);
  }
}

/** Find minimum valid water-level value in `wl_grid` over all cells whose rectangle intersects
 *  `[w, e] × [s, n]`. Returns true iff at least one valid intersecting S-104 cell exists. */
bool min_intersecting_wl(const CoverageGrid& wg,
                         double w, double s, double e, double n,
                         float& min_wl_out) {
  if (wg.nrows == 0 || wg.ncols == 0 || wg.depth.size() < wg.nrows * wg.ncols) return false;
  const double dx = std::fabs(wg.spacing_x);
  const double dy = std::fabs(wg.spacing_y);
  if (dx <= 0.0 || dy <= 0.0) return false;
  constexpr double kEps = 1e-12;

  auto index_range = [&](double origin, double spacing, std::size_t count, double lo, double hi,
                         std::size_t& i0, std::size_t& i1) -> bool {
    const double step = std::fabs(spacing);
    const double a = (spacing > 0.0) ? ((lo - origin) / spacing - 0.5)
                                     : ((hi - origin) / spacing - 0.5);
    const double b = (spacing > 0.0) ? ((hi - origin) / spacing + 0.5)
                                     : ((lo - origin) / spacing + 0.5);
    const double rlo = std::min(a, b);
    const double rhi = std::max(a, b);
    if (rhi <= -kEps || rlo >= static_cast<double>(count - 1) + kEps) return false;
    const long long cl = std::max<long long>(0, static_cast<long long>(std::floor(rlo)));
    const long long ch = std::min<long long>(static_cast<long long>(count) - 1,
                                             static_cast<long long>(std::ceil(rhi)));
    if (cl > ch) return false;
    (void)step;
    i0 = static_cast<std::size_t>(cl);
    i1 = static_cast<std::size_t>(ch);
    return true;
  };

  std::size_t c0 = 0, c1 = 0, r0 = 0, r1 = 0;
  if (!index_range(wg.origin_x, wg.spacing_x, wg.ncols, w, e, c0, c1)) return false;
  if (!index_range(wg.origin_y, wg.spacing_y, wg.nrows, s, n, r0, r1)) return false;

  bool found = false;
  float best = std::numeric_limits<float>::infinity();
  for (std::size_t r = r0; r <= r1; ++r) {
    const double cy = wg.origin_y + static_cast<double>(r) * wg.spacing_y;
    const double ys = cy - 0.5 * dy;
    const double yn = cy + 0.5 * dy;
    if (yn <= s + kEps || ys >= n - kEps) continue;
    for (std::size_t c = c0; c <= c1; ++c) {
      const double cx = wg.origin_x + static_cast<double>(c) * wg.spacing_x;
      const double xw = cx - 0.5 * dx;
      const double xe = cx + 0.5 * dx;
      if (xe <= w + kEps || xw >= e - kEps) continue;
      const float v = wg.depth[r * wg.ncols + c];
      if (!is_valid_value(v, wg.fill_depth)) continue;
      if (!found || v < best) {
        best = v;
        found = true;
      }
    }
  }
  if (found) min_wl_out = best;
  return found;
}

}  // namespace

bool parse_wla_iso_utc(std::string_view iso, WlaUtcTime& out, std::string* err) {
  return parse_iso_utc_impl(iso, /*allow_compact_or_unzoned=*/false, out, err);
}

std::string format_wla_s98_utc(const WlaUtcTime& t) {
  static constexpr const char* kMonths[12] = {
      "Jan", "Feb", "Mar", "Apr", "May", "Jun",
      "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
  };
  const char* mon = (t.month >= 1 && t.month <= 12) ? kMonths[t.month - 1] : "???";
  char buf[64];
  std::snprintf(buf, sizeof(buf), "%02d:%02d %02d %s %04d",
                t.hour, t.minute, t.day, mon, t.year);
  return std::string(buf);
}

std::string format_wla_hud_text(WlaMode mode, WlaStatus status,
                                const WlaUtcTime* time_or_from,
                                const WlaUtcTime* to) {
  if (mode == WlaMode::Off || status == WlaStatus::Off) return {};
  if (status == WlaStatus::IncompatibleVerticalDatum) {
    return "Incompatible vertical datums";
  }
  if (status == WlaStatus::TimeOutOfRange) {
    return "WLA unavailable: time out of range";
  }
  if (status == WlaStatus::Active) {
    if (mode == WlaMode::Option1SingleTime && time_or_from) {
      return "WLA " + format_wla_s98_utc(*time_or_from);
    }
    if (mode == WlaMode::Option2Period && time_or_from && to) {
      return "WLA from " + format_wla_s98_utc(*time_or_from) + " to " + format_wla_s98_utc(*to);
    }
  }
  return {};
}

bool select_wla_frames(const WaterLevelDataset& wl, WlaMode mode,
                       const WlaUtcTime& time_or_from, const WlaUtcTime* to,
                       std::vector<std::size_t>& out_indices) {
  out_indices.clear();
  if (mode == WlaMode::Off || wl.frames.empty()) return false;

  struct FrameTime {
    std::size_t idx;
    std::int64_t epoch;
  };
  std::vector<FrameTime> timed;
  timed.reserve(wl.frames.size());
  for (std::size_t i = 0; i < wl.frames.size(); ++i) {
    WlaUtcTime ft;
    if (parse_iso_utc_impl(wl.frames[i].time_iso, /*allow_compact_or_unzoned=*/true, ft, nullptr)) {
      timed.push_back(FrameTime{i, ft.epoch_seconds});
    }
  }
  if (timed.empty()) return false;
  std::sort(timed.begin(), timed.end(), [](const FrameTime& a, const FrameTime& b) {
    return (a.epoch != b.epoch) ? (a.epoch < b.epoch) : (a.idx < b.idx);
  });

  const std::int64_t min_t = timed.front().epoch;
  const std::int64_t max_t = timed.back().epoch;

  auto push_unique = [&](std::size_t idx) {
    if (std::find(out_indices.begin(), out_indices.end(), idx) == out_indices.end()) {
      out_indices.push_back(idx);
    }
  };

  if (mode == WlaMode::Option1SingleTime) {
    const std::int64_t t = time_or_from.epoch_seconds;
    if (t < min_t || t > max_t) return false;

    bool exact = false;
    for (const auto& ft : timed) {
      if (ft.epoch == t) {
        push_unique(ft.idx);
        exact = true;
      }
    }
    if (exact) return true;

    // Bracket between immediately preceding and immediately following frames.
    std::optional<std::int64_t> prev_t;
    std::optional<std::int64_t> next_t;
    for (const auto& ft : timed) {
      if (ft.epoch < t) prev_t = ft.epoch;
      if (ft.epoch > t && !next_t.has_value()) next_t = ft.epoch;
    }
    for (const auto& ft : timed) {
      if (prev_t.has_value() && ft.epoch == *prev_t) push_unique(ft.idx);
      if (next_t.has_value() && ft.epoch == *next_t) push_unique(ft.idx);
    }
    return !out_indices.empty();
  }

  if (mode == WlaMode::Option2Period) {
    if (!to) return false;
    const std::int64_t t0 = time_or_from.epoch_seconds;
    const std::int64_t t1 = to->epoch_seconds;
    if (t0 > t1) return false;
    if (t0 < min_t || t1 > max_t) return false;

    bool exact_start = false;
    bool exact_end = false;
    std::optional<std::int64_t> prev_t;
    std::optional<std::int64_t> next_t;
    for (const auto& ft : timed) {
      if (ft.epoch >= t0 && ft.epoch <= t1) {
        push_unique(ft.idx);
        if (ft.epoch == t0) exact_start = true;
        if (ft.epoch == t1) exact_end = true;
      } else if (ft.epoch < t0) {
        prev_t = ft.epoch;
      } else if (ft.epoch > t1 && !next_t.has_value()) {
        next_t = ft.epoch;
      }
    }
    if (!exact_start && prev_t.has_value()) {
      for (const auto& ft : timed) {
        if (ft.epoch == *prev_t) push_unique(ft.idx);
      }
    }
    if (!exact_end && next_t.has_value()) {
      for (const auto& ft : timed) {
        if (ft.epoch == *next_t) push_unique(ft.idx);
      }
    }
    return !out_indices.empty();
  }

  return false;
}

WaterLevelAdjustmentResult compute_water_level_adjustment(
    const CoverageDataset& s102,
    const std::vector<WlaS104Input>& s104_inputs,
    const WaterLevelAdjustmentOptions& opts) {
  WaterLevelAdjustmentResult res;
  res.adjusted_s102 = s102;

  if (opts.mode == WlaMode::Off) {
    res.status = WlaStatus::Off;
    return res;
  }

  // Parse requested time(s).
  WlaUtcTime t_from;
  WlaUtcTime t_to;
  if (opts.mode == WlaMode::Option1SingleTime) {
    if (!parse_wla_iso_utc(opts.time_iso, t_from, nullptr)) {
      res.status = WlaStatus::TimeOutOfRange;
      res.time_in_range = false;
      res.hud_text = format_wla_hud_text(opts.mode, res.status);
      return res;
    }
  } else if (opts.mode == WlaMode::Option2Period) {
    if (!parse_wla_iso_utc(opts.from_iso, t_from, nullptr) ||
        !parse_wla_iso_utc(opts.to_iso, t_to, nullptr) ||
        t_from.epoch_seconds > t_to.epoch_seconds) {
      res.status = WlaStatus::TimeOutOfRange;
      res.time_in_range = false;
      res.hud_text = format_wla_hud_text(opts.mode, res.status);
      return res;
    }
  }

  Bounds s102_b;
  for (const auto& g : s102.grids) {
    if (!g.bounds_valid) continue;
    if (!s102_b.valid) {
      s102_b = Bounds{g.west, g.south, g.east, g.north, true};
    } else {
      s102_b.west = std::min(s102_b.west, g.west);
      s102_b.south = std::min(s102_b.south, g.south);
      s102_b.east = std::max(s102_b.east, g.east);
      s102_b.north = std::max(s102_b.north, g.north);
    }
  }
  if (!s102_b.valid || s102.grids.empty()) {
    res.status = WlaStatus::NoData;
    return res;
  }

  // 1. S-98 §12.2 scale gate on S-104 inputs.
  std::vector<const WaterLevelDataset*> scale_ok;
  for (const auto& in : s104_inputs) {
    if (!in.dataset || in.dataset->frames.empty()) continue;
    if (!esc_scale_matches(in.minimum_display_scale, in.maximum_display_scale, opts.msvs_denom)) {
      continue;
    }
    scale_ok.push_back(in.dataset);
  }
  if (scale_ok.empty()) {
    res.status = s104_inputs.empty() ? WlaStatus::NoData : WlaStatus::ScaleIneligible;
    return res;
  }

  // 2. Overlap detection across eligible S-104 datasets + spatial filter against S-102.
  std::vector<Bounds> s104_bounds;
  s104_bounds.reserve(scale_ok.size());
  for (const auto* wl : scale_ok) s104_bounds.push_back(wl->bounds());
  for (std::size_t i = 0; i < s104_bounds.size() && !res.has_s104_overlap; ++i) {
    for (std::size_t j = i + 1; j < s104_bounds.size(); ++j) {
      if (bounds_intersect(s104_bounds[i], s104_bounds[j])) {
        res.has_s104_overlap = true;
        break;
      }
    }
  }

  std::vector<const WaterLevelDataset*> overlapping_s104;
  for (std::size_t i = 0; i < scale_ok.size(); ++i) {
    if (bounds_intersect(s102_b, s104_bounds[i])) {
      overlapping_s104.push_back(scale_ok[i]);
    }
  }
  if (overlapping_s104.empty()) {
    res.status = WlaStatus::NoOverlap;
    return res;
  }

  // 3. Vertical datum gate (S-102 vs S-104).
  const std::optional<int> s102_vd =
      opts.s102_vertical_datum.has_value() ? opts.s102_vertical_datum : s102.vertical_datum;
  for (const auto* wl : overlapping_s104) {
    if (!esc_vertical_datum_compatible(s102_vd, wl->vertical_datum)) {
      res.status = WlaStatus::IncompatibleVerticalDatum;
      res.datum_compatible = false;
      res.hud_text = format_wla_hud_text(opts.mode, res.status);
      return res;
    }
  }

  // 4. Temporal frame selection (Option 1 or Option 2).
  std::vector<const CoverageGrid*> active_wl_grids;
  bool any_out_of_range = false;
  for (const auto* wl : overlapping_s104) {
    std::vector<std::size_t> idxs;
    const WlaUtcTime* to_ptr = (opts.mode == WlaMode::Option2Period) ? &t_to : nullptr;
    if (!select_wla_frames(*wl, opts.mode, t_from, to_ptr, idxs)) {
      any_out_of_range = true;
      continue;
    }
    for (std::size_t idx : idxs) {
      if (idx < wl->frames.size()) {
        active_wl_grids.push_back(&wl->frames[idx].grid);
      }
    }
  }
  if (active_wl_grids.empty()) {
    res.status = any_out_of_range ? WlaStatus::TimeOutOfRange : WlaStatus::NoData;
    res.time_in_range = !any_out_of_range;
    res.hud_text = format_wla_hud_text(opts.mode, res.status);
    return res;
  }

  // 5. Spatial shallowest-safety adjustment: for each valid S-102 cell intersecting >=1 valid
  //    S-104 cell across active frames, adjusted_depth = s102_depth + min(s104_wl).
  for (auto& g : res.adjusted_s102.grids) {
    if (g.nrows == 0 || g.ncols == 0 || g.depth.size() < g.nrows * g.ncols) continue;
    const Bounds gb = grid_cell_bounds(g);
    if (!gb.valid) continue;
    const double dx = std::fabs(g.spacing_x);
    const double dy = std::fabs(g.spacing_y);
    std::vector<std::uint8_t> adjusted(g.nrows * g.ncols, 0);

    for (std::size_t r = 0; r < g.nrows; ++r) {
      const double cy = g.origin_y + static_cast<double>(r) * g.spacing_y;
      const double ys = cy - 0.5 * dy;
      const double yn = cy + 0.5 * dy;
      for (std::size_t c = 0; c < g.ncols; ++c) {
        const std::size_t idx = r * g.ncols + c;
        const float d = g.depth[idx];
        if (!is_valid_value(d, g.fill_depth)) continue;
        const double cx = g.origin_x + static_cast<double>(c) * g.spacing_x;
        const double xw = cx - 0.5 * dx;
        const double xe = cx + 0.5 * dx;

        bool found = false;
        float min_wl = std::numeric_limits<float>::infinity();
        for (const auto* wg : active_wl_grids) {
          float cell_min = 0.0f;
          if (min_intersecting_wl(*wg, xw, ys, xe, yn, cell_min)) {
            if (!found || cell_min < min_wl) {
              min_wl = cell_min;
              found = true;
            }
          }
        }
        if (found) {
          g.depth[idx] = d + min_wl;
          adjusted[idx] = 1;
          ++res.adjusted_cell_count;
          expand_bounds(res.wla_bounds, xw, ys, xe, yn);
        }
      }
    }

    // Emit exterior boundary edges of the adjusted S-102 ∩ S-104 region.
    auto is_adj = [&](long long r, long long c) -> bool {
      if (r < 0 || c < 0 || static_cast<std::size_t>(r) >= g.nrows ||
          static_cast<std::size_t>(c) >= g.ncols) {
        return false;
      }
      return adjusted[static_cast<std::size_t>(r) * g.ncols + static_cast<std::size_t>(c)] != 0;
    };
    const long long dx_step = (g.spacing_x >= 0.0) ? 1 : -1;
    const long long dy_step = (g.spacing_y >= 0.0) ? 1 : -1;
    for (std::size_t r = 0; r < g.nrows; ++r) {
      const double cy = g.origin_y + static_cast<double>(r) * g.spacing_y;
      const double ys = cy - 0.5 * dy;
      const double yn = cy + 0.5 * dy;
      for (std::size_t c = 0; c < g.ncols; ++c) {
        if (!adjusted[r * g.ncols + c]) continue;
        const double cx = g.origin_x + static_cast<double>(c) * g.spacing_x;
        const double xw = cx - 0.5 * dx;
        const double xe = cx + 0.5 * dx;
        const long long ri = static_cast<long long>(r);
        const long long ci = static_cast<long long>(c);
        if (!is_adj(ri, ci - dx_step)) {
          res.wla_boundary_edges.push_back(EscEdge{xw, ys, xw, yn, EscEdgeKind::DatasetBoundary});
        }
        if (!is_adj(ri, ci + dx_step)) {
          res.wla_boundary_edges.push_back(EscEdge{xe, ys, xe, yn, EscEdgeKind::DatasetBoundary});
        }
        if (!is_adj(ri - dy_step, ci)) {
          res.wla_boundary_edges.push_back(EscEdge{xw, ys, xe, ys, EscEdgeKind::DatasetBoundary});
        }
        if (!is_adj(ri + dy_step, ci)) {
          res.wla_boundary_edges.push_back(EscEdge{xw, yn, xe, yn, EscEdgeKind::DatasetBoundary});
        }
      }
    }
  }

  if (res.adjusted_cell_count == 0) {
    res.status = WlaStatus::NoOverlap;
    return res;
  }

  res.status = WlaStatus::Active;
  res.active = true;
  res.hud_text = format_wla_hud_text(
      opts.mode, res.status, &t_from,
      (opts.mode == WlaMode::Option2Period) ? &t_to : nullptr);
  return res;
}

}  // namespace s100
