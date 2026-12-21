#include "s100/gridded_temporal_thinning.hpp"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <limits>

namespace s100 {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kMetersPerDegLat = 111320.0;

bool is_leap_year(int y) {
  return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int days_in_month(int y, int m) {
  static constexpr int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m < 1 || m > 12) return 0;
  if (m == 2 && is_leap_year(y)) return 29;
  return kDays[m - 1];
}

// Howard Hinnant's civil-from-days / days-from-civil (UTC, proleptic Gregorian).
std::int64_t days_from_civil(int y, int m, int d) {
  y -= (m <= 2) ? 1 : 0;
  const std::int64_t era = (y >= 0 ? y : y - 399) / 400;
  const std::int64_t yoe = static_cast<std::int64_t>(y) - era * 400;
  const std::int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const std::int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

bool parse_uint_digits(std::string_view sv, std::size_t& pos, std::size_t count, int& out) {
  if (pos + count > sv.size()) return false;
  int v = 0;
  for (std::size_t i = 0; i < count; ++i) {
    const unsigned char ch = static_cast<unsigned char>(sv[pos + i]);
    if (!std::isdigit(ch)) return false;
    v = v * 10 + static_cast<int>(ch - '0');
  }
  pos += count;
  out = v;
  return true;
}

float normalize_dir_deg(float deg) {
  if (!std::isfinite(deg)) return 0.f;
  float r = std::fmod(deg, 360.f);
  if (r < 0.f) r += 360.f;
  if (r >= 360.f) r = 0.f;
  return r;
}

std::size_t abs_diff(std::size_t a, std::size_t b) {
  return a >= b ? (a - b) : (b - a);
}

}  // namespace

bool parse_gridded_iso_utc(std::string_view iso_utc, std::int64_t& epoch_seconds_out) {
  epoch_seconds_out = 0;
  if (iso_utc.empty()) return false;

  std::size_t pos = 0;
  int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;

  if (!parse_uint_digits(iso_utc, pos, 4, year)) return false;
  const bool extended = (pos < iso_utc.size() && iso_utc[pos] == '-');
  if (extended) ++pos;

  if (!parse_uint_digits(iso_utc, pos, 2, month)) return false;
  if (extended) {
    if (pos >= iso_utc.size() || iso_utc[pos] != '-') return false;
    ++pos;
  }
  if (!parse_uint_digits(iso_utc, pos, 2, day)) return false;

  if (pos >= iso_utc.size() || (iso_utc[pos] != 'T' && iso_utc[pos] != 't')) return false;
  ++pos;

  if (!parse_uint_digits(iso_utc, pos, 2, hour)) return false;
  if (extended) {
    if (pos >= iso_utc.size() || iso_utc[pos] != ':') return false;
    ++pos;
  }
  if (!parse_uint_digits(iso_utc, pos, 2, minute)) return false;
  if (extended) {
    if (pos >= iso_utc.size() || iso_utc[pos] != ':') return false;
    ++pos;
  }
  if (!parse_uint_digits(iso_utc, pos, 2, second)) return false;

  // Optional fractional seconds (.sss...)
  if (pos < iso_utc.size() && (iso_utc[pos] == '.' || iso_utc[pos] == ',')) {
    ++pos;
    std::size_t frac_digits = 0;
    while (pos < iso_utc.size() && std::isdigit(static_cast<unsigned char>(iso_utc[pos]))) {
      ++pos;
      ++frac_digits;
    }
    if (frac_digits == 0) return false;
  }

  // Mandatory timezone designator: 'Z'/'z' or ±HH:MM / ±HHMM
  if (pos >= iso_utc.size()) return false;
  std::int64_t tz_offset_sec = 0;
  if (iso_utc[pos] == 'Z' || iso_utc[pos] == 'z') {
    ++pos;
  } else if (iso_utc[pos] == '+' || iso_utc[pos] == '-') {
    const int sign = (iso_utc[pos] == '+') ? 1 : -1;
    ++pos;
    int tzh = 0, tzm = 0;
    if (!parse_uint_digits(iso_utc, pos, 2, tzh)) return false;
    if (pos < iso_utc.size() && iso_utc[pos] == ':') ++pos;
    if (!parse_uint_digits(iso_utc, pos, 2, tzm)) return false;
    if (tzh > 23 || tzm > 59) return false;
    tz_offset_sec = static_cast<std::int64_t>(sign) * (tzh * 3600LL + tzm * 60LL);
  } else {
    return false;
  }

  // Reject any trailing garbage.
  if (pos != iso_utc.size()) return false;

  // Strict calendar and clock validation.
  if (month < 1 || month > 12) return false;
  if (day < 1 || day > days_in_month(year, month)) return false;
  if (hour < 0 || hour > 23) return false;
  if (minute < 0 || minute > 59) return false;
  if (second < 0 || second > 59) return false;

  const std::int64_t days = days_from_civil(year, month, day);
  const std::int64_t local_sec =
      days * 86400LL + static_cast<std::int64_t>(hour) * 3600LL +
      static_cast<std::int64_t>(minute) * 60LL + static_cast<std::int64_t>(second);
  epoch_seconds_out = local_sec - tz_offset_sec;
  return true;
}

GriddedTimeSelection select_gridded_frame_s98(
    const std::vector<std::string>& timestamps_iso,
    std::string_view display_time_iso,
    std::uint64_t discrimination_interval_sec) {
  GriddedTimeSelection out;
  if (timestamps_iso.empty()) {
    out.status = GriddedTimeSelectionStatus::Empty;
    return out;
  }

  std::int64_t t_disp = 0;
  if (!parse_gridded_iso_utc(display_time_iso, t_disp)) {
    out.status = GriddedTimeSelectionStatus::InvalidTime;
    return out;
  }

  struct ParsedFrame {
    std::size_t index;
    std::int64_t epoch_sec;
  };
  std::vector<ParsedFrame> valid;
  valid.reserve(timestamps_iso.size());
  for (std::size_t i = 0; i < timestamps_iso.size(); ++i) {
    std::int64_t ts = 0;
    if (parse_gridded_iso_utc(timestamps_iso[i], ts)) {
      valid.push_back(ParsedFrame{i, ts});
    }
  }
  if (valid.empty()) {
    out.status = GriddedTimeSelectionStatus::InvalidTime;
    return out;
  }

  // Sort by timestamp ascending; deterministic lowest-index tie-break for duplicate timestamps.
  std::stable_sort(valid.begin(), valid.end(), [](const ParsedFrame& a, const ParsedFrame& b) {
    if (a.epoch_sec != b.epoch_sec) return a.epoch_sec < b.epoch_sec;
    return a.index < b.index;
  });

  if (valid.size() == 1) {
    const auto& only = valid.front();
    if (t_disp < only.epoch_sec) {
      out.visible = false;
      out.status = GriddedTimeSelectionStatus::BeforeFirst;
      return out;
    }
    const std::uint64_t delta = static_cast<std::uint64_t>(t_disp - only.epoch_sec);
    if (delta < discrimination_interval_sec) {
      out.visible = true;
      out.frame_index = only.index;
      out.status = GriddedTimeSelectionStatus::SingleRecordValid;
      return out;
    }
    out.visible = false;
    out.status = GriddedTimeSelectionStatus::AfterLastExpired;
    return out;
  }

  const auto& first = valid.front();
  const auto& last = valid.back();

  if (t_disp < first.epoch_sec) {
    out.visible = false;
    out.status = GriddedTimeSelectionStatus::BeforeFirst;
    return out;
  }

  if (t_disp <= last.epoch_sec) {
    // Closest immediately preceding frame: max t_i <= t_disp.
    // On duplicate timestamps equal to best_epoch, keep lowest frame index (first in sorted order).
    std::size_t best_pos = 0;
    for (std::size_t k = 0; k < valid.size(); ++k) {
      if (valid[k].epoch_sec <= t_disp) {
        if (k == 0 || valid[k].epoch_sec > valid[best_pos].epoch_sec) {
          best_pos = k;
        }
      } else {
        break;
      }
    }
    out.visible = true;
    out.frame_index = valid[best_pos].index;
    out.status = GriddedTimeSelectionStatus::InRangePreceding;
    return out;
  }

  // t_disp > last.epoch_sec
  const std::uint64_t delta = static_cast<std::uint64_t>(t_disp - last.epoch_sec);
  if (delta < discrimination_interval_sec) {
    // Find lowest index among frames tied at last.epoch_sec.
    std::size_t last_idx = last.index;
    for (const auto& pf : valid) {
      if (pf.epoch_sec == last.epoch_sec) {
        last_idx = pf.index;
        break;
      }
    }
    out.visible = true;
    out.frame_index = last_idx;
    out.status = GriddedTimeSelectionStatus::PostLastWithinDiscrimination;
    return out;
  }

  out.visible = false;
  out.status = GriddedTimeSelectionStatus::AfterLastExpired;
  return out;
}

GriddedTimeSelection select_water_level_frame_s98(
    const WaterLevelDataset& wl,
    std::string_view display_time_iso) {
  std::vector<std::string> ts;
  ts.reserve(wl.frames.size());
  for (const auto& fr : wl.frames) ts.push_back(fr.time_iso);
  const std::uint64_t interval =
      wl.time_record_interval_sec.value_or(kDefaultGriddedDiscriminationIntervalSec);
  return select_gridded_frame_s98(ts, display_time_iso, interval);
}

GriddedTimeSelection select_current_frame_s98(
    const CurrentDataset& cur,
    std::string_view display_time_iso) {
  std::vector<std::string> ts;
  ts.reserve(cur.frames.size());
  for (const auto& fr : cur.frames) ts.push_back(fr.time_iso);
  const std::uint64_t interval =
      cur.time_record_interval_sec.value_or(kDefaultGriddedDiscriminationIntervalSec);
  return select_gridded_frame_s98(ts, display_time_iso, interval);
}

double scarow_length_mm(std::string_view symbol_ref) {
  // Deterministic monotonic nominal physical lengths (mm) for SCAROW01..09.
  // SCAROW09 = 30.4 mm matches S-98 Appendix G worked example Lsmax = 30.4 mm.
  if (symbol_ref == "SCAROW01") return 11.0;
  if (symbol_ref == "SCAROW02") return 13.0;
  if (symbol_ref == "SCAROW03") return 15.0;
  if (symbol_ref == "SCAROW04") return 17.5;
  if (symbol_ref == "SCAROW05") return 20.0;
  if (symbol_ref == "SCAROW06") return 23.0;
  if (symbol_ref == "SCAROW07") return 26.0;
  if (symbol_ref == "SCAROW08") return 28.5;
  if (symbol_ref == "SCAROW09") return 30.4;
  return 0.0;
}

std::size_t compute_thinning_stride_s98(double cell_diagonal_mm,
                                        double lsmax_mm,
                                        double r_max) {
  if (!std::isfinite(cell_diagonal_mm) || !std::isfinite(lsmax_mm) || !std::isfinite(r_max)) {
    return 1;
  }
  if (cell_diagonal_mm <= 0.0 || lsmax_mm <= 0.0 || r_max <= 0.0) {
    return 1;
  }
  const double ratio = lsmax_mm / cell_diagonal_mm;
  if (ratio <= r_max) {
    return 1;
  }
  const double raw = lsmax_mm / (r_max * cell_diagonal_mm);
  if (!std::isfinite(raw) || raw < 0.0) return 1;
  const double floored = std::floor(raw);
  if (floored > static_cast<double>(std::numeric_limits<std::size_t>::max() - 1)) {
    return std::numeric_limits<std::size_t>::max();
  }
  return static_cast<std::size_t>(floored) + 1;
}

GridThinningResult compute_s111_thinning_s98(const CurrentFrame& frame,
                                             double display_scale_denom,
                                             double r_max) {
  GridThinningResult res;
  const CoverageGrid& speed = frame.speed;
  if (speed.nrows == 0 || speed.ncols == 0 ||
      speed.depth.size() != speed.nrows * speed.ncols) {
    return res;
  }

  // Compute grid cell diagonal D (mm) at display scale 1 : display_scale_denom.
  double dx_m = 0.0;
  double dy_m = 0.0;
  if (speed.horizontal_crs == 4326) {
    double mid_lat_deg = speed.origin_y;
    if (speed.nrows > 1) {
      mid_lat_deg = speed.origin_y + 0.5 * static_cast<double>(speed.nrows - 1) * speed.spacing_y;
    } else if (speed.bounds_valid) {
      mid_lat_deg = 0.5 * (speed.south + speed.north);
    }
    const double cos_lat = std::max(0.01, std::fabs(std::cos(mid_lat_deg * kPi / 180.0)));
    dx_m = std::fabs(speed.spacing_x) * kMetersPerDegLat * cos_lat;
    dy_m = std::fabs(speed.spacing_y) * kMetersPerDegLat;
  } else {
    dx_m = std::fabs(speed.spacing_x);
    dy_m = std::fabs(speed.spacing_y);
  }

  const double diag_m = std::hypot(dx_m, dy_m);
  if (std::isfinite(display_scale_denom) && display_scale_denom > 0.0 &&
      std::isfinite(diag_m) && diag_m > 0.0) {
    res.cell_diagonal_mm = (diag_m * 1000.0) / display_scale_denom;
  }

  // Row-major scan from (row=0, col=0) for first valid cell with maximum symbol length Lsmax.
  bool found_seed = false;
  double max_len = 0.0;
  std::size_t best_r = 0;
  std::size_t best_c = 0;

  for (std::size_t r = 0; r < speed.nrows; ++r) {
    for (std::size_t c = 0; c < speed.ncols; ++c) {
      const std::size_t idx = r * speed.ncols + c;
      if (speed.is_fill_depth(speed.depth[idx])) continue;
      const std::string sym = scarow_symbol_ref(speed.depth[idx]);
      if (sym.empty()) continue;
      const double len = scarow_length_mm(sym);
      // Strict '>' preserves first row-major occurrence as seed (seed_col, seed_row).
      if (!found_seed || len > max_len) {
        found_seed = true;
        max_len = len;
        best_r = r;
        best_c = c;
      }
    }
  }

  res.lsmax_mm = max_len;
  res.seed_row = best_r;
  res.seed_col = best_c;
  res.stride_n = compute_thinning_stride_s98(res.cell_diagonal_mm, res.lsmax_mm, r_max);
  if (res.stride_n == 0) res.stride_n = 1;

  for (std::size_t r = 0; r < speed.nrows; ++r) {
    if (abs_diff(r, res.seed_row) % res.stride_n == 0) {
      res.rows.push_back(r);
    }
  }
  for (std::size_t c = 0; c < speed.ncols; ++c) {
    if (abs_diff(c, res.seed_col) % res.stride_n == 0) {
      res.cols.push_back(c);
    }
  }
  return res;
}

bool portray_current_thinned(const CurrentDataset& cur,
                             double display_scale_denom,
                             DrawingInstructions& out,
                             double r_max,
                             GridThinningResult* stats_out,
                             std::string* err) {
  out.clear();
  const CurrentFrame* fr = cur.active();
  if (!fr || fr->speed.ncols == 0 || fr->speed.nrows == 0) {
    if (err) *err = "S-111 portray_current_thinned: no active current frame";
    return false;
  }
  const CoverageGrid& speed = fr->speed;
  const CoverageGrid& direction = fr->direction;
  if (direction.nrows != speed.nrows || direction.ncols != speed.ncols ||
      speed.depth.size() != speed.nrows * speed.ncols ||
      direction.depth.size() != direction.nrows * direction.ncols) {
    if (err) *err = "S-111 portray_current_thinned: speed/direction grid shape mismatch";
    return false;
  }

  const GridThinningResult thin = compute_s111_thinning_s98(*fr, display_scale_denom, r_max);
  if (stats_out) *stats_out = thin;

  const std::uint64_t fid = cur.features.empty() ? 1 : cur.features.front().id;

  for (std::size_t r : thin.rows) {
    for (std::size_t c : thin.cols) {
      const std::size_t i = r * speed.ncols + c;
      if (speed.is_fill_depth(speed.depth[i])) continue;
      const float spd = speed.depth[i];
      const std::string scarow = scarow_symbol_ref(spd);
      if (scarow.empty()) continue;
      const float dir = normalize_dir_deg(direction.depth[i]);

      DrawingInstruction di;
      di.feature_id = fid;
      di.kind = DrawingInstruction::Kind::Arrow;
      di.command = "Arrow";
      di.symbol_ref = scarow;
      di.fill_ref = "SCBN" + std::to_string(scarow.back() - '0');
      di.rotation = static_cast<double>(dir);
      di.rotation_crs = "GeographicCRS";
      di.scale_factor = static_cast<double>(spd);
      di.viewing_group = "24050";
      di.drawing_priority = 0;
      di.display_plane = "OverRadar";

      Geometry g;
      g.kind = GeometryKind::Point;
      if (speed.horizontal_crs == 4326) {
        g.point.lon = speed.origin_x + static_cast<double>(c) * speed.spacing_x;
        g.point.lat = speed.origin_y + static_cast<double>(r) * speed.spacing_y;
      } else if (speed.bounds_valid && speed.ncols > 1 && speed.nrows > 1) {
        const double u = static_cast<double>(c) / static_cast<double>(speed.ncols - 1);
        const double v = static_cast<double>(r) / static_cast<double>(speed.nrows - 1);
        g.point.lon = speed.west + u * (speed.east - speed.west);
        g.point.lat = speed.south + v * (speed.north - speed.south);
      } else {
        g.point.lon = speed.origin_x + static_cast<double>(c) * speed.spacing_x;
        g.point.lat = speed.origin_y + static_cast<double>(r) * speed.spacing_y;
      }
      di.geometries.push_back(std::move(g));
      out.push_back(std::move(di));
    }
  }

  if (out.empty()) {
    if (err) *err = "S-111 portray_current_thinned: no Arrow samples on active frame";
    return false;
  }
  return true;
}

}  // namespace s100
