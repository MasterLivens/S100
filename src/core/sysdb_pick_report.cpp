#include "s100/sysdb_pick_report.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <sstream>
#include <unordered_map>

namespace s100 {

namespace {

bool parse_double_strict(const std::string& s, double& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end == s.c_str()) return false;
  while (*end && std::isspace(static_cast<unsigned char>(*end))) ++end;
  if (*end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool parse_int_strict(const std::string& s, int& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (end == s.c_str()) return false;
  while (*end && std::isspace(static_cast<unsigned char>(*end))) ++end;
  if (*end != '\0') return false;
  out = static_cast<int>(v);
  return true;
}

bool point_in_ring(const Ring& ring, Point p) {
  const auto& pts = ring.points;
  const std::size_t n = pts.size();
  if (n < 3) return false;
  bool inside = false;
  for (std::size_t i = 0, j = n - 1; i < n; j = i++) {
    const double xi = pts[i].lon, yi = pts[i].lat;
    const double xj = pts[j].lon, yj = pts[j].lat;
    const bool intersect = ((yi > p.lat) != (yj > p.lat)) &&
                           (p.lon < (xj - xi) * (p.lat - yi) / ((yj - yi) + 1e-30) + xi);
    if (intersect) inside = !inside;
  }
  return inside;
}

bool point_in_polygon(const std::vector<Ring>& poly, Point p) {
  if (poly.empty()) return false;
  if (!point_in_ring(poly[0], p)) return false;
  for (std::size_t h = 1; h < poly.size(); ++h) {
    if (point_in_ring(poly[h], p)) return false;
  }
  return true;
}

double dist_sq_point_segment(Point p, Point a, Point b) {
  const double dx = b.lon - a.lon;
  const double dy = b.lat - a.lat;
  const double len2 = dx * dx + dy * dy;
  if (len2 <= 1e-24) {
    const double px = p.lon - a.lon;
    const double py = p.lat - a.lat;
    return px * px + py * py;
  }
  double t = ((p.lon - a.lon) * dx + (p.lat - a.lat) * dy) / len2;
  t = std::max(0.0, std::min(1.0, t));
  const double qx = a.lon + t * dx;
  const double qy = a.lat + t * dy;
  const double px = p.lon - qx;
  const double py = p.lat - qy;
  return px * px + py * py;
}

double dist_point_polyline(Point p, const std::vector<Point>& line) {
  if (line.empty()) return std::numeric_limits<double>::infinity();
  if (line.size() == 1) {
    const double dx = p.lon - line[0].lon;
    const double dy = p.lat - line[0].lat;
    return std::sqrt(dx * dx + dy * dy);
  }
  double best = std::numeric_limits<double>::infinity();
  for (std::size_t i = 0; i + 1 < line.size(); ++i) {
    best = std::min(best, dist_sq_point_segment(p, line[i], line[i + 1]));
  }
  return std::sqrt(best);
}

bool hit_test_geometry(const Geometry& g, Point p, double tol_deg,
                       const CoverageMask* obscuring_mask,
                       std::optional<Point3>* hit_mp_out = nullptr) {
  const bool click_obscured = obscuring_mask && !obscuring_mask->empty() &&
                              mask_contains_point(*obscuring_mask, p);
  switch (g.kind) {
    case GeometryKind::Point: {
      if (obscuring_mask && !obscuring_mask->empty() &&
          mask_contains_point(*obscuring_mask, g.point)) {
        return false;
      }
      const double dx = p.lon - g.point.lon;
      const double dy = p.lat - g.point.lat;
      return std::sqrt(dx * dx + dy * dy) <= tol_deg;
    }
    case GeometryKind::MultiPoint: {
      double best_d = tol_deg + 1.0;
      const Point3* best_pt = nullptr;
      for (const auto& pt : g.multipoint) {
        if (obscuring_mask && !obscuring_mask->empty() &&
            mask_contains_point(*obscuring_mask, Point{pt.lon, pt.lat})) {
          continue;
        }
        const double dx = p.lon - pt.lon;
        const double dy = p.lat - pt.lat;
        const double d = std::sqrt(dx * dx + dy * dy);
        if (d <= tol_deg && d < best_d) {
          best_d = d;
          best_pt = &pt;
        }
      }
      if (best_pt) {
        if (hit_mp_out) *hit_mp_out = *best_pt;
        return true;
      }
      return false;
    }
    case GeometryKind::LineString: {
      if (click_obscured) return false;
      return dist_point_polyline(p, g.line) <= tol_deg;
    }
    case GeometryKind::Polygon: {
      if (click_obscured) return false;
      return point_in_polygon(g.polygon, p);
    }
    case GeometryKind::Empty:
      return false;
  }
  return false;
}

Bounds geometry_bounds(const Geometry& g) {
  Bounds b;
  auto extend = [&](double lon, double lat) {
    if (!b.valid) {
      b.west = b.east = lon;
      b.south = b.north = lat;
      b.valid = true;
    } else {
      b.west = std::min(b.west, lon);
      b.east = std::max(b.east, lon);
      b.south = std::min(b.south, lat);
      b.north = std::max(b.north, lat);
    }
  };
  switch (g.kind) {
    case GeometryKind::Point:
      extend(g.point.lon, g.point.lat);
      break;
    case GeometryKind::MultiPoint:
      for (const auto& pt : g.multipoint) extend(pt.lon, pt.lat);
      break;
    case GeometryKind::LineString:
      for (const auto& pt : g.line) extend(pt.lon, pt.lat);
      break;
    case GeometryKind::Polygon:
      for (const auto& ring : g.polygon)
        for (const auto& pt : ring.points) extend(pt.lon, pt.lat);
      break;
    case GeometryKind::Empty:
      break;
  }
  return b;
}

std::string normalize_uom(const std::string& raw_uom) {
  if (raw_uom.empty()) return "";
  std::string lower;
  lower.reserve(raw_uom.size());
  for (unsigned char c : raw_uom) lower.push_back(static_cast<char>(std::tolower(c)));
  if (lower == "metre" || lower == "metres" || lower == "meter" || lower == "meters" || lower == "m") {
    return "m";
  }
  return raw_uom;
}

bool is_scale_eligible(std::uint64_t msvs, std::uint64_t min_scale, std::uint64_t max_scale) {
  if (msvs == 0) return true;
  if (min_scale > 0 && msvs > min_scale) return false;
  if (max_scale > 0 && msvs < max_scale) return false;
  return true;
}

std::string make_wla_tag(WlaMode mode, const WlaUtcTime& t1, const WlaUtcTime* t2) {
  if (mode == WlaMode::Option1SingleTime) {
    return "[WLA " + format_wla_s98_utc(t1) + "]";
  }
  if (mode == WlaMode::Option2Period && t2) {
    return "[WLA from " + format_wla_s98_utc(t1) + " to " + format_wla_s98_utc(*t2) + "]";
  }
  return "";
}

struct PreparedS104 {
  const WaterLevelDataset* wl{nullptr};
  std::vector<std::size_t> frame_indices;
  std::optional<int> vertical_datum;
};

// Sample min/max S-104 water level across selected frames at one WGS84 point.
bool sample_s104_point_minmax(const PreparedS104& s104, Point p, double& min_wl, double& max_wl) {
  bool any = false;
  double lo = std::numeric_limits<double>::infinity();
  double hi = -std::numeric_limits<double>::infinity();
  for (std::size_t fi : s104.frame_indices) {
    if (fi >= s104.wl->frames.size()) continue;
    CoverageSample smp;
    if (s104.wl->frames[fi].grid.sample_wgs84(p.lon, p.lat, smp) && smp.has_depth) {
      const double v = static_cast<double>(smp.depth);
      lo = std::min(lo, v);
      hi = std::max(hi, v);
      any = true;
    }
  }
  if (!any) return false;
  min_wl = lo;
  max_wl = hi;
  return true;
}

struct DepthSubEval {
  bool has_s102{false};
  double s102_shallowest{std::numeric_limits<double>::infinity()};
  bool s102_fully_covered{true};

  bool has_wla{false};
  double wla_shallowest{std::numeric_limits<double>::infinity()};
  bool wla_fully_covered{true};
};

// Evaluate S-102 shallowest depth (and optional WLA S-102 ∩ S-104 shallowest adjusted depth)
// over a feature geometry (or specific MultiPoint vertex).
DepthSubEval evaluate_depth_substitution(
    const Geometry& g, const std::optional<Point3>& hit_mp,
    const std::vector<SysdbPickS102Input>& s102s,
    const std::vector<PreparedS104>& active_s104s) {
  DepthSubEval ev;

  auto eval_at_point = [&](Point pt) {
    bool pt_has_s102 = false;
    bool pt_has_wla = false;
    for (const auto& s102_in : s102s) {
      if (!s102_in.visible || !s102_in.coverage) continue;
      CoverageSample smp;
      if (!s102_in.coverage->sample_wgs84(pt.lon, pt.lat, smp) || !smp.has_depth) continue;
      const double d = static_cast<double>(smp.depth);
      ev.has_s102 = true;
      pt_has_s102 = true;
      ev.s102_shallowest = std::min(ev.s102_shallowest, d);

      // Check WLA S-102 ∩ S-104 at this point
      for (const auto& s104 : active_s104s) {
        if (s102_in.coverage->vertical_datum.has_value() && s104.vertical_datum.has_value() &&
            *s102_in.coverage->vertical_datum != *s104.vertical_datum) {
          continue;
        }
        double min_wl = 0, max_wl = 0;
        if (sample_s104_point_minmax(s104, pt, min_wl, max_wl)) {
          ev.has_wla = true;
          pt_has_wla = true;
          ev.wla_shallowest = std::min(ev.wla_shallowest, d + min_wl);
        }
      }
    }
    if (!pt_has_s102) ev.s102_fully_covered = false;
    if (!pt_has_wla) ev.wla_fully_covered = false;
  };

  if (g.kind == GeometryKind::Point) {
    eval_at_point(g.point);
    return ev;
  }
  if (g.kind == GeometryKind::MultiPoint && hit_mp.has_value()) {
    eval_at_point(Point{hit_mp->lon, hit_mp->lat});
    return ev;
  }

  // LineString or Polygon: check vertices for coverage completeness + scan all intersecting S-102 cells.
  if (g.kind == GeometryKind::LineString) {
    for (const auto& pt : g.line) eval_at_point(pt);
  } else if (g.kind == GeometryKind::Polygon && !g.polygon.empty()) {
    for (const auto& pt : g.polygon[0].points) eval_at_point(pt);
  }

  const Bounds gb = geometry_bounds(g);
  if (!gb.valid) return ev;

  for (const auto& s102_in : s102s) {
    if (!s102_in.visible || !s102_in.coverage) continue;
    for (const auto& grid : s102_in.coverage->grids) {
      if (grid.ncols == 0 || grid.nrows == 0 || !grid.bounds_valid) continue;
      if (grid.east < gb.west || grid.west > gb.east ||
          grid.north < gb.south || grid.south > gb.north) {
        continue;
      }
      // For EPSG:4326 regular grids, scan cell centers inside the bbox intersection.
      const double dx = (grid.ncols > 1) ? (grid.east - grid.west) / static_cast<double>(grid.ncols - 1) : 0.0;
      const double dy = (grid.nrows > 1) ? (grid.north - grid.south) / static_cast<double>(grid.nrows - 1) : 0.0;
      const double cell_tol = 0.75 * std::sqrt(dx * dx + dy * dy) + 1e-9;

      const std::size_t c0 = (dx > 0) ? static_cast<std::size_t>(std::max(0.0, std::floor((gb.west - grid.west) / dx))) : 0;
      const std::size_t c1 = (dx > 0) ? std::min(grid.ncols - 1, static_cast<std::size_t>(std::max(0.0, std::ceil((gb.east - grid.west) / dx)))) : 0;
      const std::size_t r0 = (dy > 0) ? static_cast<std::size_t>(std::max(0.0, std::floor((gb.south - grid.south) / dy))) : 0;
      const std::size_t r1 = (dy > 0) ? std::min(grid.nrows - 1, static_cast<std::size_t>(std::max(0.0, std::ceil((gb.north - grid.south) / dy)))) : 0;

      for (std::size_t r = r0; r <= r1; ++r) {
        const double cy = grid.south + static_cast<double>(r) * dy;
        for (std::size_t c = c0; c <= c1; ++c) {
          const double cx = grid.west + static_cast<double>(c) * dx;
          const Point cp{cx, cy};
          bool inside = false;
          if (g.kind == GeometryKind::Polygon) {
            inside = point_in_polygon(g.polygon, cp);
          } else if (g.kind == GeometryKind::LineString) {
            inside = dist_point_polyline(cp, g.line) <= cell_tol;
          }
          if (!inside) continue;

          CoverageSample smp;
          if (!grid.sample_cell(r, c, smp) || !smp.has_depth) {
            ev.s102_fully_covered = false;
            ev.wla_fully_covered = false;
            continue;
          }
          const double d = static_cast<double>(smp.depth);
          ev.has_s102 = true;
          ev.s102_shallowest = std::min(ev.s102_shallowest, d);

          bool cell_wla = false;
          for (const auto& s104 : active_s104s) {
            if (s102_in.coverage->vertical_datum.has_value() && s104.vertical_datum.has_value() &&
                *s102_in.coverage->vertical_datum != *s104.vertical_datum) {
              continue;
            }
            double min_wl = 0, max_wl = 0;
            if (sample_s104_point_minmax(s104, cp, min_wl, max_wl)) {
              ev.has_wla = true;
              cell_wla = true;
              ev.wla_shallowest = std::min(ev.wla_shallowest, d + min_wl);
            }
          }
          if (!cell_wla) ev.wla_fully_covered = false;
        }
      }
    }
  }
  return ev;
}

struct ClearanceEval {
  bool has_s104_overlap{false};
  bool datum_compatible{true};
  bool fully_covered{true};
  double max_wl{-std::numeric_limits<double>::infinity()};
};

ClearanceEval evaluate_clearance_wla(
    const Geometry& g, const std::optional<Point3>& hit_mp,
    std::optional<int> feature_vd,
    const std::vector<PreparedS104>& active_s104s) {
  ClearanceEval ce;
  if (active_s104s.empty()) return ce;

  auto eval_pt = [&](Point pt) {
    bool pt_hit_compat = false;
    for (const auto& s104 : active_s104s) {
      double lo = 0, hi = 0;
      if (!sample_s104_point_minmax(s104, pt, lo, hi)) continue;
      ce.has_s104_overlap = true;
      if (feature_vd.has_value() && s104.vertical_datum.has_value() &&
          *feature_vd != *s104.vertical_datum) {
        ce.datum_compatible = false;
        continue;
      }
      pt_hit_compat = true;
      ce.max_wl = std::max(ce.max_wl, hi);
    }
    if (!pt_hit_compat) ce.fully_covered = false;
  };

  if (g.kind == GeometryKind::Point) {
    eval_pt(g.point);
    return ce;
  }
  if (g.kind == GeometryKind::MultiPoint && hit_mp.has_value()) {
    eval_pt(Point{hit_mp->lon, hit_mp->lat});
    return ce;
  }
  if (g.kind == GeometryKind::LineString) {
    for (const auto& pt : g.line) eval_pt(pt);
  } else if (g.kind == GeometryKind::Polygon && !g.polygon.empty()) {
    for (const auto& pt : g.polygon[0].points) eval_pt(pt);
  }

  // Also scan S-104 grid cells intersecting the geometry bbox for maximum water level.
  const Bounds gb = geometry_bounds(g);
  if (!gb.valid) return ce;

  for (const auto& s104 : active_s104s) {
    if (s104.frame_indices.empty()) continue;
    const auto& g0 = s104.wl->frames[s104.frame_indices[0]].grid;
    if (g0.ncols == 0 || g0.nrows == 0 || !g0.bounds_valid) continue;
    if (g0.east < gb.west || g0.west > gb.east ||
        g0.north < gb.south || g0.south > gb.north) {
      continue;
    }
    const double dx = (g0.ncols > 1) ? (g0.east - g0.west) / static_cast<double>(g0.ncols - 1) : 0.0;
    const double dy = (g0.nrows > 1) ? (g0.north - g0.south) / static_cast<double>(g0.nrows - 1) : 0.0;
    const double cell_tol = 0.75 * std::sqrt(dx * dx + dy * dy) + 1e-9;

    const std::size_t c0 = (dx > 0) ? static_cast<std::size_t>(std::max(0.0, std::floor((gb.west - g0.west) / dx))) : 0;
    const std::size_t c1 = (dx > 0) ? std::min(g0.ncols - 1, static_cast<std::size_t>(std::max(0.0, std::ceil((gb.east - g0.west) / dx)))) : 0;
    const std::size_t r0 = (dy > 0) ? static_cast<std::size_t>(std::max(0.0, std::floor((gb.south - g0.south) / dy))) : 0;
    const std::size_t r1 = (dy > 0) ? std::min(g0.nrows - 1, static_cast<std::size_t>(std::max(0.0, std::ceil((gb.north - g0.south) / dy)))) : 0;

    for (std::size_t r = r0; r <= r1; ++r) {
      const double cy = g0.south + static_cast<double>(r) * dy;
      for (std::size_t c = c0; c <= c1; ++c) {
        const double cx = g0.west + static_cast<double>(c) * dx;
        const Point cp{cx, cy};
        bool inside = false;
        if (g.kind == GeometryKind::Polygon) {
          inside = point_in_polygon(g.polygon, cp);
        } else if (g.kind == GeometryKind::LineString) {
          inside = dist_point_polyline(cp, g.line) <= cell_tol;
        }
        if (!inside) continue;

        double lo = 0, hi = 0;
        if (!sample_s104_point_minmax(s104, cp, lo, hi)) {
          ce.fully_covered = false;
          continue;
        }
        ce.has_s104_overlap = true;
        if (feature_vd.has_value() && s104.vertical_datum.has_value() &&
            *feature_vd != *s104.vertical_datum) {
          ce.datum_compatible = false;
          continue;
        }
        ce.max_wl = std::max(ce.max_wl, hi);
      }
    }
  }
  return ce;
}

std::string resolve_attr_label(const FeatureCatalogue* fc, const std::string& code) {
  if (fc) {
    if (auto it = fc->simple_attributes.find(code); it != fc->simple_attributes.end() && !it->second.name.empty()) {
      return it->second.name;
    }
    if (auto it = fc->complex_attributes.find(code); it != fc->complex_attributes.end() && !it->second.name.empty()) {
      return it->second.name;
    }
  }
  return code;
}

}  // namespace

std::string vertical_datum_name(int code) {
  switch (code) {
    case 1: return "Mean Low Water Springs";
    case 2: return "Mean Lower Low Water Springs";
    case 3: return "Mean Sea Level";
    case 4: return "Lowest Low Water";
    case 5: return "Mean Low Water";
    case 6: return "Lowest Low Water Springs";
    case 7: return "Approximate Mean Low Water Springs";
    case 8: return "Indian Spring Low Water";
    case 9: return "Low Water Springs";
    case 10: return "Approximate Lowest Astronomical Tide";
    case 11: return "Nearly Lowest Low Water";
    case 12: return "Mean Lower Low Water";
    case 13: return "Low Water";
    case 14: return "Approximate Mean Low Water";
    case 15: return "Approximate Mean Lower Low Water";
    case 16: return "Mean High Water";
    case 17: return "Mean High Water Springs";
    case 18: return "High Water";
    case 19: return "Approximate Mean Sea Level";
    case 20: return "High Water Springs";
    case 21: return "Mean Higher High Water";
    case 22: return "Equinoctial Spring Low Water";
    case 23: return "Lowest Astronomical Tide";
    case 24: return "Local Datum";
    case 25: return "International Great Lakes Datum 1985";
    case 26: return "Mean Water Level";
    case 27: return "Lower Low Water Large Tide";
    case 28: return "Higher High Water Large Tide";
    case 29: return "Nearly Highest High Water";
    case 30: return "Highest Astronomical Tide";
    default: return "Vertical Datum " + std::to_string(code);
  }
}

std::string format_s98_number(double value) {
  if (!std::isfinite(value)) return "NaN";
  if (std::fabs(value) < 1e-9) value = 0.0;
  char buf[64];
  std::snprintf(buf, sizeof(buf), "%.6f", value);
  std::string s(buf);
  if (s.find('.') != std::string::npos) {
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
  }
  if (s == "-0") s = "0";
  return s;
}

std::string format_s98_date(std::string_view raw) {
  static constexpr const char* kMonths[12] = {
      "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
      "JUL", "AUG", "SEP", "OCT", "NOV", "DEC",
  };
  int y = 0, m = 0, d = 0;
  bool ok = false;
  if (raw.size() == 8 && std::all_of(raw.begin(), raw.end(), [](unsigned char c) { return std::isdigit(c); })) {
    y = std::stoi(std::string(raw.substr(0, 4)));
    m = std::stoi(std::string(raw.substr(4, 2)));
    d = std::stoi(std::string(raw.substr(6, 2)));
    ok = true;
  } else if (raw.size() >= 10 && raw[4] == '-' && raw[7] == '-') {
    bool digits = true;
    for (std::size_t idx : {0u, 1u, 2u, 3u, 5u, 6u, 8u, 9u}) {
      if (!std::isdigit(static_cast<unsigned char>(raw[idx]))) digits = false;
    }
    if (digits && (raw.size() == 10 || raw[10] == 'T' || raw[10] == ' ')) {
      y = std::stoi(std::string(raw.substr(0, 4)));
      m = std::stoi(std::string(raw.substr(5, 2)));
      d = std::stoi(std::string(raw.substr(8, 2)));
      ok = true;
    }
  }
  if (!ok || m < 1 || m > 12 || d < 1 || d > 31 || y < 1000 || y > 9999) {
    return std::string(raw);
  }
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%02d-%s-%04d", d, kMonths[m - 1], y);
  return std::string(buf);
}

std::string SysdbPickReport::format_plain_text() const {
  std::ostringstream oss;
  oss << "Cursor Pick Report (" << std::fixed << std::setprecision(5) << lon << ", " << lat << ")\n";
  if (hits.empty()) {
    oss << "No features at cursor.\n";
    return oss.str();
  }
  for (std::size_t i = 0; i < hits.size(); ++i) {
    const auto& h = hits[i];
    oss << "\n[" << (i + 1) << "] " << h.feature_name;
    if (!h.dataset_key.empty()) oss << " (" << h.dataset_key << ")";
    if (h.kind == SysdbPickHit::Kind::S101Feature) {
      oss << " [prio " << h.drawing_priority << "]";
    }
    oss << "\n";
    for (const auto& attr : h.attributes) {
      oss << "  " << attr.label << ": " << attr.formatted_value << "\n";
    }
    for (const auto& assoc : h.associations) {
      oss << "  Association " << assoc.association_name;
      if (!assoc.role_name.empty()) oss << " (" << assoc.role_name << ")";
      oss << " -> " << assoc.target_summary << "\n";
    }
  }
  return oss.str();
}

SysdbPickReport compute_sysdb_pick_report(const SysdbPickRequest& req) {
  SysdbPickReport report;
  report.lon = req.lon;
  report.lat = req.lat;

  const Point pick_pt{req.lon, req.lat};
  const double tol = std::max(1e-7, req.tol_deg);

  // Prepare WLA time & eligible S-104 datasets once.
  WlaUtcTime wla_t1{}, wla_t2{};
  bool wla_time_valid = false;
  std::string wla_tag;
  std::vector<PreparedS104> active_s104s;

  if (req.wla_mode == WlaMode::Option1SingleTime) {
    if (parse_wla_iso_utc(req.wla_time_iso, wla_t1)) {
      wla_time_valid = true;
      wla_tag = make_wla_tag(req.wla_mode, wla_t1, nullptr);
    }
  } else if (req.wla_mode == WlaMode::Option2Period) {
    if (parse_wla_iso_utc(req.wla_from_iso, wla_t1) &&
        parse_wla_iso_utc(req.wla_to_iso, wla_t2) &&
        wla_t1.epoch_seconds <= wla_t2.epoch_seconds) {
      wla_time_valid = true;
      wla_tag = make_wla_tag(req.wla_mode, wla_t1, &wla_t2);
    }
  }

  if (wla_time_valid) {
    for (const auto& s104_in : req.s104s) {
      if (!s104_in.visible || !s104_in.water_level) continue;
      if (!is_scale_eligible(req.msvs_denom, s104_in.minimum_display_scale, s104_in.maximum_display_scale)) {
        continue;
      }
      std::vector<std::size_t> idxs;
      const WlaUtcTime* t2_ptr = (req.wla_mode == WlaMode::Option2Period) ? &wla_t2 : nullptr;
      if (select_wla_frames(*s104_in.water_level, req.wla_mode, wla_t1, t2_ptr, idxs) && !idxs.empty()) {
        PreparedS104 p;
        p.wl = s104_in.water_level;
        p.frame_indices = std::move(idxs);
        p.vertical_datum = s104_in.water_level->vertical_datum;
        active_s104s.push_back(std::move(p));
      }
    }
  }

  std::size_t order_counter = 0;

  // 1. S-101 ENC datasets (with Annex E mask & active instruction filtering)
  for (const auto& enc : req.encs) {
    if (!enc.dataset || enc.dataset->cancelled) continue;

    std::unordered_map<std::uint64_t, int> active_prio;
    if (enc.instructions) {
      const auto culled_date_features =
          collect_culled_date_features(*enc.instructions, req.viewing_date);
      for (const auto& di : *enc.instructions) {
        if (!instruction_visible_at_viewing_date(di, req.viewing_date, culled_date_features)) {
          continue;
        }
        auto it = active_prio.find(di.feature_id);
        if (it == active_prio.end()) {
          active_prio.emplace(di.feature_id, di.drawing_priority);
        } else {
          it->second = std::max(it->second, di.drawing_priority);
        }
      }
    }

    // Index information & feature records by record_id for association resolution.
    std::unordered_map<std::uint32_t, const InformationRecord*> info_by_rcid;
    for (const auto& ir : enc.dataset->information) info_by_rcid[ir.record_id] = &ir;
    std::unordered_map<std::uint32_t, const Feature*> feat_by_rcid;
    for (const auto& f : enc.dataset->features) feat_by_rcid[f.record_id] = &f;

    for (const auto& f : enc.dataset->features) {
      int prio = 0;
      if (enc.instructions) {
        auto it = active_prio.find(f.id);
        if (it == active_prio.end()) continue;  // Not in visible/active instruction set
        prio = it->second;
      }

      std::optional<Point3> hit_mp;
      if (!hit_test_geometry(f.geometry, pick_pt, tol, enc.obscuring_mask, &hit_mp)) {
        continue;
      }

      SysdbPickHit hit;
      hit.kind = SysdbPickHit::Kind::S101Feature;
      hit.product = ProductId::S101;
      hit.dataset_key = enc.dataset_key.empty() ? enc.dataset->dataset_name : enc.dataset_key;
      hit.feature_id = f.id;
      hit.feature_code = f.feature_type;
      hit.feature_name = f.feature_type;
      if (req.fc) {
        if (const auto* ft = req.fc->find(f.feature_type); ft && !ft->name.empty()) {
          hit.feature_name = ft->name;
        }
      }
      hit.drawing_priority = prio;
      hit.render_order = order_counter++;

      // Determine feature-level vertical datum (explicit attribute overrides dataset datum).
      std::optional<int> feat_vd = enc.vertical_datum;
      if (const auto* vd_str = f.attribute("verticalDatum")) {
        int vd_code = 0;
        if (parse_int_strict(*vd_str, vd_code)) feat_vd = vd_code;
      }

      // Lazy evaluation of S-102 / WLA depth substitution and S-104 clearance adjustment.
      std::optional<DepthSubEval> depth_eval;
      auto get_depth_eval = [&]() -> const DepthSubEval& {
        if (!depth_eval.has_value()) {
          depth_eval = evaluate_depth_substitution(f.geometry, hit_mp, req.s102s, active_s104s);
        }
        return *depth_eval;
      };
      std::optional<ClearanceEval> clearance_eval;
      auto get_clearance_eval = [&]() -> const ClearanceEval& {
        if (!clearance_eval.has_value()) {
          clearance_eval = evaluate_clearance_wla(f.geometry, hit_mp, feat_vd, active_s104s);
        }
        return *clearance_eval;
      };

      bool has_value_of_sounding_attr = false;

      // Format attributes
      for (const auto& attr : f.attributes) {
        if (attr.value.empty()) continue;  // skip complex container shells
        PickAttributeLine line;
        line.code = attr.code;
        line.label = resolve_attr_label(req.fc, attr.code);

        const FcSimpleAttribute* fc_sa = nullptr;
        if (req.fc) {
          auto it = req.fc->simple_attributes.find(attr.code);
          if (it != req.fc->simple_attributes.end()) fc_sa = &it->second;
        }

        const bool is_depth_attr =
            (attr.code == "valueOfSounding" || attr.code == "depthRangeMinimumValue");
        const bool is_clearance_attr =
            (attr.code == "height" || attr.code == "verticalClearanceValue");
        if (attr.code == "valueOfSounding") has_value_of_sounding_attr = true;

        double num_val = 0.0;
        const bool has_num = parse_double_strict(attr.value, num_val);

        if (is_depth_attr && has_num) {
          const auto& ev = get_depth_eval();
          std::string uom = fc_sa ? normalize_uom(fc_sa->uom) : "m";
          if (uom.empty()) uom = "m";

          if (wla_time_valid && ev.has_wla) {
            const double val = ev.wla_fully_covered ? ev.wla_shallowest : std::min(num_val, ev.wla_shallowest);
            line.substituted = true;
            line.wla_adjusted = true;
            line.source_tag = wla_tag;
            line.formatted_value = format_s98_number(val) + " " + uom + " " + wla_tag;
          } else if (ev.has_s102) {
            const double val = ev.s102_fully_covered ? ev.s102_shallowest : std::min(num_val, ev.s102_shallowest);
            line.substituted = true;
            line.source_tag = "[S-102]";
            line.formatted_value = format_s98_number(val) + " " + uom + " [S-102]";
          } else {
            line.formatted_value = format_s98_number(num_val) + " " + uom;
          }
        } else if (is_clearance_attr && has_num) {
          std::string uom = fc_sa ? normalize_uom(fc_sa->uom) : "m";
          if (uom.empty()) uom = "m";
          const std::string vd_label = feat_vd.has_value() ? (" " + vertical_datum_name(*feat_vd)) : "";

          if (wla_time_valid && !active_s104s.empty()) {
            const auto& ce = get_clearance_eval();
            if (ce.has_s104_overlap && !ce.datum_compatible) {
              line.datum_incompatible = true;
              line.source_tag = "[WLA not applied: vertical datum mismatch]";
              line.formatted_value = format_s98_number(num_val) + " " + uom + vd_label +
                                     " [WLA not applied: vertical datum mismatch]";
            } else if (ce.has_s104_overlap && std::isfinite(ce.max_wl)) {
              const double adj = num_val - ce.max_wl;
              const double val = ce.fully_covered ? adj : std::min(num_val, adj);
              line.wla_adjusted = true;
              line.source_tag = wla_tag;
              line.formatted_value = format_s98_number(val) + " " + uom + vd_label + " " + wla_tag;
            } else {
              line.formatted_value = format_s98_number(num_val) + " " + uom + vd_label;
            }
          } else {
            line.formatted_value = format_s98_number(num_val) + " " + uom + vd_label;
          }
        } else if (fc_sa && fc_sa->value_type == "enumeration") {
          int ecode = 0;
          std::string display = attr.value;
          if (parse_int_strict(attr.value, ecode)) {
            for (const auto& lv : fc_sa->listed_values) {
              if (lv.code == ecode && !lv.label.empty()) {
                display = lv.label;
                break;
              }
            }
          }
          line.formatted_value = display;
        } else if ((fc_sa && fc_sa->value_type == "date") ||
                   attr.code == "dateStart" || attr.code == "dateEnd" ||
                   attr.code == "reportedDate" || attr.code == "surveyDateStart" ||
                   attr.code == "surveyDateEnd") {
          line.formatted_value = format_s98_date(attr.value);
        } else if (fc_sa && (fc_sa->value_type == "real" || fc_sa->value_type == "integer") && has_num) {
          const std::string uom = normalize_uom(fc_sa->uom);
          line.formatted_value = format_s98_number(num_val) + (uom.empty() ? "" : (" " + uom));
        } else if (attr.code == "verticalDatum") {
          int vd_code = 0;
          if (parse_int_strict(attr.value, vd_code)) {
            line.formatted_value = vertical_datum_name(vd_code);
          } else {
            line.formatted_value = attr.value;
          }
        } else {
          line.formatted_value = attr.value;
        }

        hit.attributes.push_back(std::move(line));
      }

      // Synthesize Sounding MultiPoint Z depth if not explicitly present as valueOfSounding.
      if (hit_mp.has_value() && !has_value_of_sounding_attr) {
        PickAttributeLine line;
        line.code = "valueOfSounding";
        line.label = resolve_attr_label(req.fc, "valueOfSounding");
        if (line.label == "valueOfSounding") line.label = "Value Of Sounding";
        const double orig_z = hit_mp->z;
        const auto& ev = get_depth_eval();
        if (wla_time_valid && ev.has_wla) {
          line.substituted = true;
          line.wla_adjusted = true;
          line.source_tag = wla_tag;
          line.formatted_value = format_s98_number(ev.wla_shallowest) + " m " + wla_tag;
        } else if (ev.has_s102) {
          line.substituted = true;
          line.source_tag = "[S-102]";
          line.formatted_value = format_s98_number(ev.s102_shallowest) + " m [S-102]";
        } else {
          line.formatted_value = format_s98_number(orig_z) + " m";
        }
        hit.attributes.insert(hit.attributes.begin(), std::move(line));
      }

      // Associations (INAS + FASC)
      for (const auto& inas : f.information_associations) {
        PickAssociationLine al;
        al.association_name = inas.association;
        al.role_name = inas.role;
        if (req.fc) {
          if (auto it = req.fc->information_associations.find(inas.association);
              it != req.fc->information_associations.end() && !it->second.name.empty()) {
            al.association_name = it->second.name;
          }
          if (auto it = req.fc->roles.find(inas.role);
              it != req.fc->roles.end() && !it->second.name.empty()) {
            al.role_name = it->second.name;
          }
        }
        if (auto it = info_by_rcid.find(inas.rcid); it != info_by_rcid.end()) {
          const auto* ir = it->second;
          std::string tname = ir->information_type;
          if (req.fc) {
            if (auto fit = req.fc->information_types.find(ir->information_type);
                fit != req.fc->information_types.end() && !fit->second.name.empty()) {
              tname = fit->second.name;
            }
          }
          al.target_summary = tname + " (#" + std::to_string(ir->record_id) + ")";
        } else {
          al.target_summary = "Info #" + std::to_string(inas.rcid);
        }
        hit.associations.push_back(std::move(al));
      }

      for (const auto& fasc : f.feature_associations) {
        PickAssociationLine al;
        al.association_name = fasc.association;
        al.role_name = fasc.role;
        if (req.fc) {
          if (auto it = req.fc->feature_associations.find(fasc.association);
              it != req.fc->feature_associations.end() && !it->second.name.empty()) {
            al.association_name = it->second.name;
          }
          if (auto it = req.fc->roles.find(fasc.role);
              it != req.fc->roles.end() && !it->second.name.empty()) {
            al.role_name = it->second.name;
          }
        }
        if (auto it = feat_by_rcid.find(fasc.rcid); it != feat_by_rcid.end()) {
          const auto* tf = it->second;
          std::string tname = tf->feature_type;
          if (req.fc) {
            if (const auto* ft = req.fc->find(tf->feature_type); ft && !ft->name.empty()) {
              tname = ft->name;
            }
          }
          al.target_summary = tname + " (#" + std::to_string(tf->record_id) + ")";
        } else {
          al.target_summary = "Feature #" + std::to_string(fasc.rcid);
        }
        hit.associations.push_back(std::move(al));
      }

      hit.summary = hit.feature_name;
      if (!hit.attributes.empty()) {
        hit.summary += ": " + hit.attributes[0].formatted_value;
      }
      report.hits.push_back(std::move(hit));
    }
  }

  // 2. S-102 direct bathymetry samples (visible only)
  for (const auto& s102_in : req.s102s) {
    if (!s102_in.visible || !s102_in.coverage) continue;
    CoverageSample smp;
    if (!s102_in.coverage->sample_wgs84(req.lon, req.lat, smp) || !smp.has_depth) continue;

    SysdbPickHit hit;
    hit.kind = SysdbPickHit::Kind::S102Sample;
    hit.product = ProductId::S102;
    hit.dataset_key = s102_in.dataset_key.empty() ? s102_in.coverage->dataset_name : s102_in.dataset_key;
    hit.feature_code = "BathymetryCoverage";
    hit.feature_name = "S-102 Bathymetry";
    hit.drawing_priority = 4;
    hit.render_order = order_counter++;

    PickAttributeLine raw_line;
    raw_line.code = "depth";
    raw_line.label = "Depth";
    raw_line.formatted_value = format_s98_number(smp.depth) + " m";
    if (s102_in.coverage->vertical_datum.has_value()) {
      raw_line.formatted_value += " " + vertical_datum_name(*s102_in.coverage->vertical_datum);
    }
    hit.attributes.push_back(raw_line);

    if (smp.has_uncertainty) {
      PickAttributeLine unc;
      unc.code = "uncertainty";
      unc.label = "Uncertainty";
      unc.formatted_value = format_s98_number(smp.uncertainty) + " m";
      hit.attributes.push_back(std::move(unc));
    }

    if (s102_in.wla_result && s102_in.wla_result->active && wla_time_valid) {
      CoverageSample adj_smp;
      if (s102_in.wla_result->adjusted_s102.sample_wgs84(req.lon, req.lat, adj_smp) && adj_smp.has_depth) {
        PickAttributeLine adj;
        adj.code = "waterLevelAdjustedDepth";
        adj.label = "Water Level Adjusted Depth";
        adj.wla_adjusted = true;
        adj.source_tag = wla_tag;
        adj.formatted_value = format_s98_number(adj_smp.depth) + " m " + wla_tag;
        hit.attributes.push_back(std::move(adj));
      }
    }

    hit.summary = "S-102 Bathymetry: " + raw_line.formatted_value;
    report.hits.push_back(std::move(hit));
  }

  // 3. S-104 direct water level samples (visible only)
  for (const auto& s104_in : req.s104s) {
    if (!s104_in.visible || !s104_in.water_level) continue;
    CoverageSample smp;
    if (!s104_in.water_level->sample_wgs84(req.lon, req.lat, smp) || !smp.has_depth) continue;

    SysdbPickHit hit;
    hit.kind = SysdbPickHit::Kind::S104Sample;
    hit.product = ProductId::S104;
    hit.dataset_key = s104_in.dataset_key.empty() ? s104_in.water_level->dataset_name : s104_in.dataset_key;
    hit.feature_code = "WaterLevel";
    hit.feature_name = "S-104 Water Level";
    hit.drawing_priority = 5;
    hit.render_order = order_counter++;

    PickAttributeLine wl_line;
    wl_line.code = "waterLevelHeight";
    wl_line.label = "Water Level";
    wl_line.formatted_value = format_s98_number(smp.depth) + " m";
    if (s104_in.water_level->vertical_datum.has_value()) {
      wl_line.formatted_value += " " + vertical_datum_name(*s104_in.water_level->vertical_datum);
    }
    hit.attributes.push_back(wl_line);

    if (const auto* f = s104_in.water_level->active(); f && !f->time_iso.empty()) {
      PickAttributeLine tf;
      tf.code = "timePoint";
      tf.label = "Time";
      tf.formatted_value = f->time_iso;
      hit.attributes.push_back(std::move(tf));
    }

    hit.summary = "S-104 Water Level: " + wl_line.formatted_value;
    report.hits.push_back(std::move(hit));
  }

  // 4. S-111 direct surface current samples (visible only)
  for (const auto& s111_in : req.s111s) {
    if (!s111_in.visible || !s111_in.current) continue;
    CurrentSample smp;
    if (!s111_in.current->sample_wgs84(req.lon, req.lat, smp) || !smp.valid) continue;

    SysdbPickHit hit;
    hit.kind = SysdbPickHit::Kind::S111Sample;
    hit.product = ProductId::S111;
    hit.dataset_key = s111_in.dataset_key.empty() ? s111_in.current->dataset_name : s111_in.dataset_key;
    hit.feature_code = "SurfaceCurrent";
    hit.feature_name = "S-111 Surface Current";
    hit.drawing_priority = 6;
    hit.render_order = order_counter++;

    PickAttributeLine spd;
    spd.code = "surfaceCurrentSpeed";
    spd.label = "Speed";
    spd.formatted_value = format_s98_number(smp.speed_ms) + " m/s";
    hit.attributes.push_back(spd);

    PickAttributeLine dir;
    dir.code = "surfaceCurrentDirection";
    dir.label = "Direction";
    dir.formatted_value = format_s98_number(smp.direction_deg) + " deg";
    hit.attributes.push_back(dir);

    hit.summary = "S-111 Current: " + spd.formatted_value + " @ " + dir.formatted_value;
    report.hits.push_back(std::move(hit));
  }

  // 5. S-124 navigational warnings (visible only)
  for (const auto& s124_in : req.s124s) {
    if (!s124_in.visible || !s124_in.nav_warnings) continue;
    for (const auto& nw : s124_in.nav_warnings->warnings) {
      bool matched = false;
      for (const auto& g : nw.geometries) {
        if (hit_test_geometry(g, pick_pt, tol, nullptr)) {
          matched = true;
          break;
        }
      }
      if (!matched) continue;

      SysdbPickHit hit;
      hit.kind = SysdbPickHit::Kind::S124Warning;
      hit.product = ProductId::S124;
      hit.dataset_key = s124_in.dataset_key;
      hit.feature_code = "NavigationalWarning";
      hit.feature_name = nw.title.empty() ? "S-124 Navigational Warning" : nw.title;
      hit.drawing_priority = 9;
      hit.render_order = order_counter++;

      if (!nw.id.empty()) {
        hit.attributes.push_back({"warningId", "Warning ID", nw.id, "", false, false, false});
      }
      if (!nw.message.empty()) {
        hit.attributes.push_back({"message", "Message", nw.message, "", false, false, false});
      }
      if (!nw.time_iso.empty()) {
        hit.attributes.push_back({"time", "Date", format_s98_date(nw.time_iso), "", false, false, false});
      }
      hit.summary = hit.feature_name;
      report.hits.push_back(std::move(hit));
    }
  }

  // Sort hits top-down by highest drawing_priority (S-98 §15.1 / §15.3.1), deterministic tie-break.
  std::stable_sort(report.hits.begin(), report.hits.end(), [](const SysdbPickHit& a, const SysdbPickHit& b) {
    if (a.drawing_priority != b.drawing_priority) {
      return a.drawing_priority > b.drawing_priority;
    }
    if (a.render_order != b.render_order) {
      return a.render_order < b.render_order;
    }
    return a.feature_id < b.feature_id;
  });

  return report;
}

}  // namespace s100
