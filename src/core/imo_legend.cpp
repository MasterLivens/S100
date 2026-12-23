#include "s100/imo_legend.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <set>
#include <sstream>

namespace s100 {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kNauticalMileMeters = 1852.0;
constexpr double kMetersPerDegLat = 111320.0;

std::string trim_copy(std::string_view sv) {
  std::size_t a = 0;
  while (a < sv.size() && std::isspace(static_cast<unsigned char>(sv[a]))) ++a;
  std::size_t b = sv.size();
  while (b > a && std::isspace(static_cast<unsigned char>(sv[b - 1]))) --b;
  return std::string(sv.substr(a, b - a));
}

bool parse_double_strict(std::string_view sv, double& out) {
  const std::string s = trim_copy(sv);
  if (s.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (!end || *end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool parse_int_strict(std::string_view sv, int& out) {
  const std::string s = trim_copy(sv);
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (!end || *end != '\0') return false;
  out = static_cast<int>(v);
  return true;
}

std::string format_meters_1dp(double m) {
  char buf[64];
  std::snprintf(buf, sizeof(buf), "%.1f m", m);
  return std::string(buf);
}

bool point_on_segment(Point p, Point a, Point b) {
  constexpr double kEps = 1e-12;
  const double min_x = std::min(a.lon, b.lon) - kEps;
  const double max_x = std::max(a.lon, b.lon) + kEps;
  const double min_y = std::min(a.lat, b.lat) - kEps;
  const double max_y = std::max(a.lat, b.lat) + kEps;
  if (p.lon < min_x || p.lon > max_x || p.lat < min_y || p.lat > max_y) return false;
  const double cross = (b.lon - a.lon) * (p.lat - a.lat) - (b.lat - a.lat) * (p.lon - a.lon);
  return std::abs(cross) <= kEps * (std::abs(b.lon - a.lon) + std::abs(b.lat - a.lat) + 1.0);
}

bool point_in_ring(Point p, const Ring& ring) {
  const auto& pts = ring.points;
  if (pts.size() < 3) return false;
  bool inside = false;
  for (std::size_t i = 0, j = pts.size() - 1; i < pts.size(); j = i++) {
    const Point& a = pts[j];
    const Point& b = pts[i];
    if (point_on_segment(p, a, b)) return true;
    const bool intersect = ((a.lat > p.lat) != (b.lat > p.lat)) &&
                           (p.lon < (b.lon - a.lon) * (p.lat - a.lat) / (b.lat - a.lat) + a.lon);
    if (intersect) inside = !inside;
  }
  return inside;
}

bool point_in_polygon(Point p, const std::vector<Ring>& rings) {
  if (rings.empty()) return false;
  if (!point_in_ring(p, rings[0])) return false;
  for (std::size_t i = 1; i < rings.size(); ++i) {
    if (point_in_ring(p, rings[i])) return false;
  }
  return true;
}

const Attribute* find_attr_any(const Feature& f, std::string_view code) {
  for (const auto& a : f.attributes) {
    if (a.code == code && !a.value.empty()) return &a;
  }
  return nullptr;
}

const Attribute* find_child_attr(const Feature& f, std::uint16_t parent_1based, std::string_view code) {
  for (const auto& a : f.attributes) {
    if (a.parent == parent_1based && a.code == code && !a.value.empty()) return &a;
  }
  return nullptr;
}

// Check if feature has temporal attributes (fixedDateRange / periodicDateRange / dateStart / dateEnd)
// and whether it is valid for `viewing_date`.
bool feature_valid_at_viewing_date(const Feature& f, const ViewingDateSpec& view) {
  if (!view.active()) return true;

  std::vector<TimeValidInterval> intervals;
  // Scan complex attributes `fixedDateRange` / `periodicDateRange`
  for (std::size_t i = 0; i < f.attributes.size(); ++i) {
    const auto& a = f.attributes[i];
    if (a.code == "fixedDateRange" || a.code == "periodicDateRange") {
      const auto parent_idx = static_cast<std::uint16_t>(i + 1);
      const Attribute* ds = find_child_attr(f, parent_idx, "dateStart");
      const Attribute* de = find_child_attr(f, parent_idx, "dateEnd");
      TimeValidInterval iv;
      TruncatedDate td;
      if (ds && parse_truncated_date_or_datetime(ds->value, td)) iv.start = td;
      if (de && parse_truncated_date_or_datetime(de->value, td)) iv.end = td;
      if (iv.start.has_value() || iv.end.has_value()) {
        intervals.push_back(iv);
      }
    }
  }
  // Also support top-level dateStart / dateEnd if no complex wrapper was used
  if (intervals.empty()) {
    const Attribute* ds = find_attr_any(f, "dateStart");
    const Attribute* de = find_attr_any(f, "dateEnd");
    if (ds || de) {
      TimeValidInterval iv;
      TruncatedDate td;
      if (ds && parse_truncated_date_or_datetime(ds->value, td)) iv.start = td;
      if (de && parse_truncated_date_or_datetime(de->value, td)) iv.end = td;
      if (iv.start.has_value() || iv.end.has_value()) {
        intervals.push_back(iv);
      }
    }
  }
  if (intervals.empty()) return true;
  for (const auto& iv : intervals) {
    if (interval_matches_viewing_date(iv, view)) return true;
  }
  return false;
}

// Parse CATZOC code into rank 1..6 (1=A1 best, 2=A2, 3=B, 4=C, 5=D, 6=U worst). 0 = invalid.
int parse_catzoc_rank(std::string_view raw) {
  std::string s = trim_copy(raw);
  std::transform(s.begin(), s.end(), s.begin(),
                 [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  if (s == "1" || s == "A1" || s == "ZOC A1") return 1;
  if (s == "2" || s == "A2" || s == "ZOC A2") return 2;
  if (s == "3" || s == "B"  || s == "ZOC B")  return 3;
  if (s == "4" || s == "C"  || s == "ZOC C")  return 4;
  if (s == "5" || s == "D"  || s == "ZOC D")  return 5;
  if (s == "6" || s == "U"  || s == "ZOC U" || s == "UNASSESSED") return 6;
  return 0;
}

std::string format_catzoc_rank(int rank) {
  switch (rank) {
    case 1: return "ZOC A1";
    case 2: return "ZOC A2";
    case 3: return "ZOC B";
    case 4: return "ZOC C";
    case 5: return "ZOC D";
    case 6: return "ZOC U";
    default: return "N/A";
  }
}

const char* product_short_name(ProductId p) {
  switch (p) {
    case ProductId::S101: return "S-101";
    case ProductId::S102: return "S-102";
    case ProductId::S104: return "S-104";
    case ProductId::S111: return "S-111";
    case ProductId::S124: return "S-124";
    default: return "Unknown";
  }
}

}  // namespace

// ---------------------------------------------------------------------------
// S-98 §12.10 IMO Presentation Elements & Graticule
// ---------------------------------------------------------------------------

ImoElementsLayout compute_imo_elements_layout(
    long display_scale_denom,
    const Bounds& viewport_bounds,
    double viewport_w_px,
    double viewport_h_px,
    double px_per_mm,
    double heading_deg,
    std::string_view display_mode_label) {
  ImoElementsLayout out;
  out.display_scale_denom = display_scale_denom;
  out.display_mode_label = display_mode_label.empty() ? "Standard" : std::string(display_mode_label);

  const double ppm = (px_per_mm > 0.0 && std::isfinite(px_per_mm)) ? px_per_mm : (96.0 / 25.4);
  const double vw = std::max(1.0, viewport_w_px);
  const double vh = std::max(1.0, viewport_h_px);

  // S-98 §12.10.1: scale > 1:80,000 (denom < 80000) -> SCALEB10 (1 NM);
  //                scale <= 1:80,000 (denom >= 80000) -> SCALEB11 (10 NM).
  if (display_scale_denom > 0 && display_scale_denom < 80000) {
    out.scale_bar_kind = ScaleBarKind::ScaleB10;
    out.scale_bar_symbol = "SCALEB10";
    out.scale_bar_distance_nm = 1.0;
    out.scale_bar_distance_m = kNauticalMileMeters;
  } else {
    out.scale_bar_kind = ScaleBarKind::ScaleB11;
    out.scale_bar_symbol = "SCALEB11";
    out.scale_bar_distance_nm = 10.0;
    out.scale_bar_distance_m = 10.0 * kNauticalMileMeters;
  }

  // Left edge, bottom-justified, 3 mm in from left border.
  out.left_margin_px = 3.0 * ppm;
  out.scale_bar_half_width_px = 0.65 * ppm;  // SCALEB10/SCALEB11 SVG width = 1.29 mm
  out.scale_bar_x_px = out.left_margin_px + out.scale_bar_half_width_px;

  double unclamped_h = 0.0;
  if (viewport_bounds.valid && viewport_bounds.north > viewport_bounds.south) {
    const double lat_span_m = (viewport_bounds.north - viewport_bounds.south) * kMetersPerDegLat;
    if (lat_span_m > 0.0) {
      unclamped_h = out.scale_bar_distance_m * (vh / lat_span_m);
    }
  }
  if (!(unclamped_h > 0.0)) {
    const double denom = display_scale_denom > 0 ? static_cast<double>(display_scale_denom) : 50000.0;
    unclamped_h = (out.scale_bar_distance_m / denom) * 1000.0 * ppm;
  }
  out.scale_bar_unclamped_height_px = unclamped_h;

  const double v_margin_px = std::min(4.0 * ppm, vh * 0.15);
  const double max_bar_h = std::max(20.0, vh - 2.0 * v_margin_px);
  out.scale_bar_height_px = std::clamp(unclamped_h, 20.0, max_bar_h);
  out.scale_bar_bottom_y_px = vh - v_margin_px;
  out.scale_bar_top_y_px = out.scale_bar_bottom_y_px - out.scale_bar_height_px;

  // S-98 §12.10.2: NORTHAR1 in top-left corner, strictly on the inner side of (clear of)
  // the scale bar even if the scale bar spans the full viewport height.
  // NORTHAR1 SVG width = 4.19 mm (half ~2.1 mm), height = 15.64 mm (top ~8.57 mm).
  out.north_arrow_symbol = "NORTHAR1";
  const double north_clear_gap_px = 4.5 * ppm;
  out.north_arrow_x_px = std::min(vw - 3.0 * ppm,
                                  out.scale_bar_x_px + out.scale_bar_half_width_px + north_clear_gap_px);
  out.north_arrow_y_px = std::min(vh * 0.5, 11.0 * ppm);
  out.north_arrow_rotation_deg = (heading_deg == 0.0) ? 0.0 : -heading_deg;

  return out;
}

std::string format_graticule_label(double deg, bool is_lat) {
  const char hemi = is_lat ? (deg < 0.0 ? 'S' : 'N') : (deg < 0.0 ? 'W' : 'E');
  const double abs_deg = std::abs(deg);
  int total_min = static_cast<int>(std::llround(abs_deg * 60.0));
  const int d = total_min / 60;
  const int m = total_min % 60;
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%02d\xC2\xB0%02d'%c", d, m, hemi);
  return std::string(buf);
}

GraticuleGrid compute_graticule_grid(const Bounds& viewport_bounds, int target_lines) {
  GraticuleGrid out;
  if (!viewport_bounds.valid || viewport_bounds.east <= viewport_bounds.west ||
      viewport_bounds.north <= viewport_bounds.south) {
    return out;
  }

  static constexpr double kStepsDeg[] = {
      1.0 / 60.0,   // 1'
      2.0 / 60.0,   // 2'
      5.0 / 60.0,   // 5'
      10.0 / 60.0,  // 10'
      15.0 / 60.0,  // 15'
      30.0 / 60.0,  // 30'
      1.0,          // 1°
      2.0,          // 2°
      5.0,          // 5°
      10.0,         // 10°
      15.0,         // 15°
      30.0,         // 30°
  };

  const int goal = std::clamp(target_lines, 2, 12);
  const double span = std::max(viewport_bounds.east - viewport_bounds.west,
                               viewport_bounds.north - viewport_bounds.south);
  double chosen = kStepsDeg[std::size(kStepsDeg) - 1];
  double best_err = std::numeric_limits<double>::infinity();
  for (double step : kStepsDeg) {
    const double n = span / step;
    if (n > static_cast<double>(goal + 4)) continue;
    const double err = std::abs(n - static_cast<double>(goal));
    if (err < best_err) {
      best_err = err;
      chosen = step;
    }
  }
  out.step_deg = chosen;

  const double west = std::clamp(viewport_bounds.west, -180.0, 180.0);
  const double east = std::clamp(viewport_bounds.east, -180.0, 180.0);
  const double south = std::clamp(viewport_bounds.south, -90.0, 90.0);
  const double north = std::clamp(viewport_bounds.north, -90.0, 90.0);

  constexpr double kEps = 1e-9;
  const long lon_i0 = static_cast<long>(std::ceil((west - kEps) / chosen));
  const long lon_i1 = static_cast<long>(std::floor((east + kEps) / chosen));
  for (long i = lon_i0; i <= lon_i1 && out.meridians.size() < 64; ++i) {
    const double lon = static_cast<double>(i) * chosen;
    if (lon < -180.0 - kEps || lon > 180.0 + kEps) continue;
    out.meridians.push_back(GraticuleLine{lon, format_graticule_label(lon, false)});
  }

  const long lat_i0 = static_cast<long>(std::ceil((south - kEps) / chosen));
  const long lat_i1 = static_cast<long>(std::floor((north + kEps) / chosen));
  for (long i = lat_i0; i <= lat_i1 && out.parallels.size() < 64; ++i) {
    const double lat = static_cast<double>(i) * chosen;
    if (lat < -90.0 - kEps || lat > 90.0 + kEps) continue;
    out.parallels.push_back(GraticuleLine{lat, format_graticule_label(lat, true)});
  }

  return out;
}

// ---------------------------------------------------------------------------
// S-98 §12.11 Table 9 ECDIS Legend
// ---------------------------------------------------------------------------

std::string format_vertical_datum_code(int code) {
  const char* name = nullptr;
  switch (code) {
    case 1:  name = "MLWS"; break;
    case 2:  name = "MLLWS"; break;
    case 3:  name = "MSL"; break;
    case 4:  name = "LLW"; break;
    case 5:  name = "MLW"; break;
    case 6:  name = "LLWS"; break;
    case 7:  name = "AMLWS"; break;
    case 8:  name = "ISLW"; break;
    case 9:  name = "LW"; break;
    case 10: name = "ALW"; break;
    case 11: name = "NLLW"; break;
    case 12: name = "MLLW"; break;
    case 13: name = "LW"; break;
    case 14: name = "LWL"; break;
    case 15: name = "LLWL"; break;
    case 16: name = "MHW"; break;
    case 17: name = "MHWS"; break;
    case 18: name = "HW"; break;
    case 19: name = "AMLW"; break;
    case 20: name = "HWS"; break;
    case 21: name = "MHHW"; break;
    case 22: name = "ESLW"; break;
    case 23: name = "LAT"; break;
    case 24: name = "LD"; break;
    case 25: name = "IGLD 1985"; break;
    case 26: name = "MSL (Baltic)"; break;
    case 27: name = "LWD"; break;
    case 28: name = "HWD"; break;
    case 29: name = "MHWN"; break;
    case 30: name = "HAT"; break;
    case 44: name = "BSCD2000"; break;
    default: break;
  }
  if (name) {
    return std::string(name) + " (" + std::to_string(code) + ")";
  }
  return "VD(" + std::to_string(code) + ")";
}

std::string format_magnetic_variation_s98(double valmag_deg,
                                          std::string_view ref_year,
                                          std::optional<double> valacm_min_per_yr) {
  const char hemi = valmag_deg < 0.0 ? 'W' : 'E';
  const double abs_deg = std::abs(valmag_deg);
  const int total_min = static_cast<int>(std::llround(abs_deg * 60.0));
  const int d = total_min / 60;
  const int m = total_min % 60;

  std::ostringstream os;
  os << d << "\xC2\xB0" << std::setw(2) << std::setfill('0') << m << hemi;

  // Clean reference year (accept "1990" or truncated "1990----")
  std::string yr = trim_copy(ref_year);
  if (yr.size() >= 4 && std::isdigit(static_cast<unsigned char>(yr[0])) &&
      std::isdigit(static_cast<unsigned char>(yr[1])) &&
      std::isdigit(static_cast<unsigned char>(yr[2])) &&
      std::isdigit(static_cast<unsigned char>(yr[3]))) {
    yr = yr.substr(0, 4);
  }
  if (!yr.empty()) {
    os << ' ' << yr;
  }

  if (valacm_min_per_yr.has_value() && std::isfinite(*valacm_min_per_yr)) {
    const double acm = *valacm_min_per_yr;
    const char ahemi = acm < 0.0 ? 'W' : 'E';
    const double abs_acm = std::abs(acm);
    const double rounded = std::round(abs_acm);
    os << " (";
    if (std::abs(abs_acm - rounded) < 1e-6) {
      os << static_cast<int>(rounded);
    } else {
      char buf[32];
      std::snprintf(buf, sizeof(buf), "%.1f", abs_acm);
      os << buf;
    }
    os << '\'' << ahemi << ')';
  }
  return os.str();
}

bool parse_legend_pos(std::string_view raw, double& out_lat, double& out_lon, std::string* err) {
  const std::string s = trim_copy(raw);
  const std::size_t comma = s.find(',');
  if (comma == std::string::npos || s.find(',', comma + 1) != std::string::npos) {
    if (err) *err = "expected <lat>,<lon>";
    return false;
  }
  double lat = 0.0;
  double lon = 0.0;
  if (!parse_double_strict(std::string_view(s).substr(0, comma), lat) ||
      !parse_double_strict(std::string_view(s).substr(comma + 1), lon)) {
    if (err) *err = "lat and lon must be finite numbers";
    return false;
  }
  if (lat < -90.0 || lat > 90.0) {
    if (err) *err = "latitude out of range [-90, 90]";
    return false;
  }
  if (lon < -180.0 || lon > 180.0) {
    if (err) *err = "longitude out of range [-180, 180]";
    return false;
  }
  out_lat = lat;
  out_lon = lon;
  return true;
}

EcdisLegend build_ecdis_legend(const LegendInput& in) {
  EcdisLegend out;
  out.query_pos = in.query_pos;
  out.depth_units = "metres";
  out.height_units = "metres";
  out.horizontal_datum = "WGS84";
  out.display_scale_denom = in.display_scale_denom;
  out.overscale = in.overscale;
  out.overscale_factor = in.overscale_factor;
  out.display_mode_label = in.display_mode_label.empty() ? "Standard" : in.display_mode_label;
  out.display_projection =
      in.display_projection.empty() ? "Equirectangular (WGS84)" : in.display_projection;

  // 3. Display scale + overscale indication
  {
    std::ostringstream os;
    if (in.display_scale_denom > 0) {
      os << "1:" << in.display_scale_denom;
    } else {
      os << "N/A";
    }
    if (in.overscale) {
      if (in.overscale_factor > 1.01) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), " (OVERSCALE x%.1f)", in.overscale_factor);
        os << buf;
      } else {
        os << " (OVERSCALE)";
      }
    }
    out.display_scale_text = os.str();
  }

  // 7 & 8. Safety depth & safety contour
  out.safety_depth_m = in.safety_depth_m;
  out.selected_safety_contour_m = in.selected_safety_contour_m;
  out.displayed_safety_contour_m =
      in.displayed_safety_contour_m.value_or(in.selected_safety_contour_m);
  out.safety_contour_differs =
      std::abs(out.displayed_safety_contour_m - out.selected_safety_contour_m) > 1e-6;
  if (out.safety_contour_differs) {
    out.safety_contour_text = "Selected " + format_meters_1dp(out.selected_safety_contour_m) +
                              " / Displayed " + format_meters_1dp(out.displayed_safety_contour_m);
  } else {
    out.safety_contour_text = format_meters_1dp(out.selected_safety_contour_m);
  }

  // 9. WLA method
  switch (in.wla_mode) {
    case WlaMode::Off:
      out.wla_method_text = "Off";
      break;
    case WlaMode::Option1SingleTime:
      out.wla_method_text = "Option 1 (Single Time)";
      if (!in.wla_time_summary.empty()) out.wla_method_text += " " + in.wla_time_summary;
      break;
    case WlaMode::Option2Period:
      out.wla_method_text = "Option 2 (Period)";
      if (!in.wla_time_summary.empty()) out.wla_method_text += " " + in.wla_time_summary;
      break;
  }

  // Collect ENC metadata + extract S-101 meta-features at query_pos
  struct CatzocCandidate {
    int rank{0};
    std::optional<double> min_depth;
    std::optional<double> max_depth;
  };
  std::vector<CatzocCandidate> catzoc_candidates;
  std::optional<double> non_bathy_hpu;
  std::optional<int> covering_sounding_datum;
  std::optional<int> fallback_sounding_datum;
  std::optional<int> covering_vertical_datum;
  std::optional<int> fallback_vertical_datum;

  bool have_magvar = false;
  bool magvar_is_polygon_hit = false;
  double best_magvar_dist2 = std::numeric_limits<double>::infinity();
  std::string best_magvar_text;

  for (const auto& enc : in.enc_datasets) {
    LegendEncSummary sum;
    sum.dataset_name = !enc.dataset_name.empty()
                           ? enc.dataset_name
                           : (enc.dataset ? enc.dataset->dataset_name : "");
    sum.edition_number = enc.edition_number > 0
                             ? enc.edition_number
                             : (enc.dataset ? enc.dataset->edition_number : 0);
    sum.issue_date = enc.issue_date;
    sum.update_number = enc.update_number > 0
                            ? enc.update_number
                            : (enc.dataset ? enc.dataset->update_number : 0);
    sum.update_date = enc.update_date;
    out.enc_datasets.push_back(std::move(sum));

    if (!enc.dataset) continue;
    for (const auto& f : enc.dataset->features) {
      const bool has_poly = (f.geometry.kind == GeometryKind::Polygon && !f.geometry.polygon.empty());
      const bool poly_hit = has_poly && point_in_polygon(in.query_pos, f.geometry.polygon);

      // 4(a). QualityOfBathymetricData (CATZOC)
      if (f.feature_type == "QualityOfBathymetricData") {
        if (has_poly && !poly_hit) continue;
        if (!feature_valid_at_viewing_date(f, in.viewing_date)) continue;
        const Attribute* zoc = find_attr_any(f, "categoryOfZoneOfConfidence");
        if (!zoc) continue;
        const int rank = parse_catzoc_rank(zoc->value);
        if (rank <= 0) continue;
        CatzocCandidate cand;
        cand.rank = rank;
        double d = 0.0;
        if (const Attribute* mn = find_attr_any(f, "depthRangeMinimumValue");
            mn && parse_double_strict(mn->value, d)) {
          cand.min_depth = d;
        }
        if (const Attribute* mx = find_attr_any(f, "depthRangeMaximumValue");
            mx && parse_double_strict(mx->value, d)) {
          cand.max_depth = d;
        }
        catzoc_candidates.push_back(cand);
        continue;
      }

      // 4(b). QualityOfNonBathymetricData
      if (f.feature_type == "QualityOfNonBathymetricData") {
        if (has_poly && !poly_hit) continue;
        const Attribute* hpu = find_attr_any(f, "horizontalPositionUncertainty");
        double v = 0.0;
        if (hpu && parse_double_strict(hpu->value, v)) {
          if (!non_bathy_hpu.has_value() || v > *non_bathy_hpu) non_bathy_hpu = v;
        } else {
          // Complex attribute horizontalPositionUncertainty -> uncertaintyFixed
          for (std::size_t i = 0; i < f.attributes.size(); ++i) {
            if (f.attributes[i].code == "horizontalPositionUncertainty") {
              const Attribute* uf =
                  find_child_attr(f, static_cast<std::uint16_t>(i + 1), "uncertaintyFixed");
              if (uf && parse_double_strict(uf->value, v)) {
                if (!non_bathy_hpu.has_value() || v > *non_bathy_hpu) non_bathy_hpu = v;
              }
            }
          }
        }
        continue;
      }

      // 5. SoundingDatum & VerticalDatumOfData meta-features ONLY (never feature-level verticalDatum)
      if (f.feature_type == "SoundingDatum") {
        const Attribute* vd = find_attr_any(f, "verticalDatum");
        int code = 0;
        if (vd && parse_int_strict(vd->value, code)) {
          if (poly_hit) {
            covering_sounding_datum = code;
          } else if (!has_poly && !fallback_sounding_datum.has_value()) {
            fallback_sounding_datum = code;
          }
        }
        continue;
      }
      if (f.feature_type == "VerticalDatumOfData") {
        const Attribute* vd = find_attr_any(f, "verticalDatum");
        int code = 0;
        if (vd && parse_int_strict(vd->value, code)) {
          if (poly_hit) {
            covering_vertical_datum = code;
          } else if (!has_poly && !fallback_vertical_datum.has_value()) {
            fallback_vertical_datum = code;
          }
        }
        continue;
      }

      // 10. MagneticVariation
      if (f.feature_type == "MagneticVariation") {
        const Attribute* vm = find_attr_any(f, "valueOfMagneticVariation");
        double valmag = 0.0;
        if (!vm || !parse_double_strict(vm->value, valmag)) continue;
        const Attribute* ry = find_attr_any(f, "referenceYearForMagneticVariation");
        const Attribute* ac = find_attr_any(f, "valueOfAnnualChangeInMagneticVariation");
        std::optional<double> valacm;
        double ac_v = 0.0;
        if (ac && parse_double_strict(ac->value, ac_v)) valacm = ac_v;
        const std::string formatted =
            format_magnetic_variation_s98(valmag, ry ? ry->value : "", valacm);

        if (poly_hit) {
          have_magvar = true;
          magvar_is_polygon_hit = true;
          best_magvar_text = formatted;
        } else if (!has_poly && !magvar_is_polygon_hit) {
          double dist2 = 0.0;
          if (f.geometry.kind == GeometryKind::Point) {
            const double dx = f.geometry.point.lon - in.query_pos.lon;
            const double dy = f.geometry.point.lat - in.query_pos.lat;
            dist2 = dx * dx + dy * dy;
          } else if (f.geometry.kind == GeometryKind::LineString && !f.geometry.line.empty()) {
            dist2 = std::numeric_limits<double>::infinity();
            for (const auto& pt : f.geometry.line) {
              const double dx = pt.lon - in.query_pos.lon;
              const double dy = pt.lat - in.query_pos.lat;
              dist2 = std::min(dist2, dx * dx + dy * dy);
            }
          }
          if (!have_magvar || dist2 < best_magvar_dist2) {
            have_magvar = true;
            best_magvar_dist2 = dist2;
            best_magvar_text = formatted;
          }
        }
        continue;
      }
    }
  }

  // Finalize CATZOC: if multiple depth-scoped features exist, select those intersecting
  // `selected_safety_contour_m`; among remaining valid candidates, pick worst-case (max rank).
  if (catzoc_candidates.empty()) {
    out.catzoc = "N/A";
  } else {
    bool any_depth_scoped = false;
    for (const auto& c : catzoc_candidates) {
      if (c.min_depth.has_value() || c.max_depth.has_value()) {
        any_depth_scoped = true;
        break;
      }
    }
    std::vector<int> ranks;
    if (any_depth_scoped) {
      for (const auto& c : catzoc_candidates) {
        if (!c.min_depth.has_value() && !c.max_depth.has_value()) continue;
        const bool ge_min = !c.min_depth.has_value() || in.selected_safety_contour_m >= *c.min_depth;
        const bool le_max = !c.max_depth.has_value() || in.selected_safety_contour_m <= *c.max_depth;
        if (ge_min && le_max) ranks.push_back(c.rank);
      }
    }
    if (ranks.empty()) {
      for (const auto& c : catzoc_candidates) ranks.push_back(c.rank);
    }
    const int worst_rank = *std::max_element(ranks.begin(), ranks.end());
    out.catzoc = format_catzoc_rank(worst_rank);
  }

  // Finalize non-bathy quality
  if (non_bathy_hpu.has_value()) {
    out.non_bathy_quality = "HPU " + format_meters_1dp(*non_bathy_hpu);
  } else {
    out.non_bathy_quality = "N/A";
  }

  // Finalize vertical datums (S-98 §12.11.2 collapse when all present match)
  out.enc_sounding_datum = covering_sounding_datum.has_value()
                               ? covering_sounding_datum
                               : fallback_sounding_datum;
  out.enc_vertical_datum = covering_vertical_datum.has_value()
                               ? covering_vertical_datum
                               : fallback_vertical_datum;
  out.s102_vertical_datum = in.active_s102_vertical_datum;
  out.s104_vertical_datum = in.active_s104_vertical_datum;

  struct DatumEntry {
    const char* label;
    int code;
  };
  std::vector<DatumEntry> datums;
  if (out.enc_sounding_datum.has_value()) datums.push_back({"ENC Sounding", *out.enc_sounding_datum});
  if (out.enc_vertical_datum.has_value()) datums.push_back({"ENC Vertical", *out.enc_vertical_datum});
  if (out.s102_vertical_datum.has_value()) datums.push_back({"S-102", *out.s102_vertical_datum});
  if (out.s104_vertical_datum.has_value()) datums.push_back({"S-104", *out.s104_vertical_datum});

  if (datums.empty()) {
    out.vertical_datum_text = "N/A";
  } else {
    bool all_same = true;
    for (std::size_t i = 1; i < datums.size(); ++i) {
      if (datums[i].code != datums[0].code) {
        all_same = false;
        break;
      }
    }
    if (all_same) {
      out.vertical_datums_collapsed = true;
      out.vertical_datum_text = format_vertical_datum_code(datums[0].code);
    } else {
      out.vertical_datums_collapsed = false;
      std::ostringstream os;
      for (std::size_t i = 0; i < datums.size(); ++i) {
        if (i > 0) os << "; ";
        os << datums[i].label << ": " << format_vertical_datum_code(datums[i].code);
      }
      out.vertical_datum_text = os.str();
    }
  }

  // Finalize MagneticVariation
  out.magnetic_variation_text = have_magvar ? best_magvar_text : "N/A";

  // Copy non-ENC products
  out.non_enc_products = in.non_enc_products;

  return out;
}

std::string format_ecdis_legend_text(const EcdisLegend& legend, bool expand_non_enc) {
  std::ostringstream os;
  os << "ECDIS LEGEND (S-98 §12.11)\n";
  {
    char posbuf[64];
    std::snprintf(posbuf, sizeof(posbuf), "%.5f, %.5f", legend.query_pos.lat, legend.query_pos.lon);
    os << "Position: " << posbuf << "\n";
  }
  os << "Display Mode: " << legend.display_mode_label << "\n";
  os << "Depth Units: " << legend.depth_units << "\n";
  os << "Height Units: " << legend.height_units << "\n";
  os << "Display Scale: " << legend.display_scale_text << "\n";
  os << "Bathymetric Quality (CATZOC): " << legend.catzoc << "\n";
  os << "Non-Bathymetric Quality: " << legend.non_bathy_quality << "\n";
  os << "Vertical Datum: " << legend.vertical_datum_text << "\n";
  os << "Horizontal Datum: " << legend.horizontal_datum << "\n";
  os << "Safety Depth: " << format_meters_1dp(legend.safety_depth_m) << "\n";
  os << "Safety Contour: " << legend.safety_contour_text << "\n";
  os << "WLA Method: " << legend.wla_method_text << "\n";
  os << "Magnetic Variation: " << legend.magnetic_variation_text << "\n";
  os << "Display Projection: " << legend.display_projection << "\n";

  os << "Active ENC Datasets:\n";
  if (legend.enc_datasets.empty()) {
    os << "  (none)\n";
  } else {
    for (const auto& enc : legend.enc_datasets) {
      os << "  - " << (enc.dataset_name.empty() ? "(unnamed)" : enc.dataset_name)
         << " | Ed " << enc.edition_number;
      if (!enc.issue_date.empty()) os << " (" << enc.issue_date << ")";
      os << " | Upd " << enc.update_number;
      if (!enc.update_date.empty()) os << " (" << enc.update_date << ")";
      os << "\n";
    }
  }

  if (expand_non_enc) {
    os << "Non-ENC Products:\n";
    if (legend.non_enc_products.empty()) {
      os << "  (none)\n";
    } else {
      for (const auto& ne : legend.non_enc_products) {
        os << "  - " << product_short_name(ne.product) << " "
           << (ne.dataset_name.empty() ? "(unnamed)" : ne.dataset_name)
           << " | Ed " << ne.edition_number << " Upd " << ne.update_number;
        if (ne.vertical_datum.has_value()) {
          os << " | VD " << format_vertical_datum_code(*ne.vertical_datum);
        }
        if (!ne.time_info.empty()) {
          os << " | " << ne.time_info;
        }
        os << "\n";
      }
    }
  }

  return os.str();
}

}  // namespace s100
