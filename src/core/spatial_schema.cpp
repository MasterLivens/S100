#include "s100/spatial_schema.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace s100 {

namespace {

std::string trim_ws(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string to_lower_ascii(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

std::vector<std::string> split_char(std::string_view sv, char sep) {
  std::vector<std::string> out;
  std::size_t pos = 0;
  while (pos <= sv.size()) {
    const std::size_t p = sv.find(sep, pos);
    const std::string_view tok =
        (p == std::string_view::npos) ? sv.substr(pos) : sv.substr(pos, p - pos);
    const std::string item = trim_ws(tok);
    if (!item.empty()) out.push_back(item);
    if (p == std::string_view::npos) break;
    pos = p + 1;
  }
  return out;
}

void add_diag(SpatialSchemaReport& r,
              const std::string& code,
              SpIssueSeverity sev,
              const std::string& clause,
              const std::string& subject,
              const std::string& detail) {
  SpDiagnostic d;
  d.code = code;
  d.severity = sev;
  d.clause = clause;
  d.subject = subject;
  d.detail = detail;
  r.diagnostics.push_back(std::move(d));
}

bool pos_finite(const SpDirectPosition& p) {
  return std::isfinite(p.x) && std::isfinite(p.y) &&
         (!p.has_z || std::isfinite(p.z)) &&
         (!p.has_weight || std::isfinite(p.weight));
}

bool pts_close(const SpDirectPosition& a, const SpDirectPosition& b, double tol) {
  return std::hypot(a.x - b.x, a.y - b.y) <= tol;
}

double orient2d(const SpDirectPosition& a, const SpDirectPosition& b, const SpDirectPosition& c) {
  return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

bool on_segment(const SpDirectPosition& p,
                const SpDirectPosition& a,
                const SpDirectPosition& b,
                double tol) {
  const double len = std::hypot(b.x - a.x, b.y - a.y);
  if (len <= tol) return pts_close(p, a, tol);
  if (std::abs(orient2d(a, b, p)) > tol * std::max(1.0, len)) return false;
  return p.x >= std::min(a.x, b.x) - tol && p.x <= std::max(a.x, b.x) + tol &&
         p.y >= std::min(a.y, b.y) - tol && p.y <= std::max(a.y, b.y) + tol;
}

enum class SegIsectKind { None, Point, Overlap };

struct SegIsectResult {
  SegIsectKind kind{SegIsectKind::None};
  bool proper{false};
  SpDirectPosition point;
};

SegIsectResult intersect_segments(const SpDirectPosition& a,
                                  const SpDirectPosition& b,
                                  const SpDirectPosition& c,
                                  const SpDirectPosition& d,
                                  double tol) {
  SegIsectResult res;
  // BBox quick reject
  if (std::max(a.x, b.x) + tol < std::min(c.x, d.x) ||
      std::max(c.x, d.x) + tol < std::min(a.x, b.x) ||
      std::max(a.y, b.y) + tol < std::min(c.y, d.y) ||
      std::max(c.y, d.y) + tol < std::min(a.y, b.y)) {
    return res;
  }

  const double d1 = orient2d(c, d, a);
  const double d2 = orient2d(c, d, b);
  const double d3 = orient2d(a, b, c);
  const double d4 = orient2d(a, b, d);

  const double lab = std::max(1.0, std::hypot(b.x - a.x, b.y - a.y));
  const double lcd = std::max(1.0, std::hypot(d.x - c.x, d.y - c.y));
  const double eps_cd = tol * lcd;
  const double eps_ab = tol * lab;

  // Proper crossing
  if (((d1 > eps_cd && d2 < -eps_cd) || (d1 < -eps_cd && d2 > eps_cd)) &&
      ((d3 > eps_ab && d4 < -eps_ab) || (d3 < -eps_ab && d4 > eps_ab))) {
    const double t = d1 / (d1 - d2);
    res.kind = SegIsectKind::Point;
    res.proper = true;
    res.point.x = a.x + t * (b.x - a.x);
    res.point.y = a.y + t * (b.y - a.y);
    return res;
  }

  // Collinear case
  if (std::abs(d1) <= eps_cd && std::abs(d2) <= eps_cd &&
      std::abs(d3) <= eps_ab && std::abs(d4) <= eps_ab) {
    // Project onto dominant axis
    const bool use_x = std::abs(b.x - a.x) >= std::abs(b.y - a.y);
    auto proj = [use_x](const SpDirectPosition& p) { return use_x ? p.x : p.y; };
    double a0 = proj(a), a1 = proj(b);
    SpDirectPosition pa = a, pb = b;
    if (a0 > a1) { std::swap(a0, a1); std::swap(pa, pb); }
    double c0 = proj(c), c1 = proj(d);
    SpDirectPosition pc = c, pd = d;
    if (c0 > c1) { std::swap(c0, c1); std::swap(pc, pd); }
    const double lo = std::max(a0, c0);
    const double hi = std::min(a1, c1);
    if (hi < lo - tol) return res;
    if (hi - lo > tol) {
      res.kind = SegIsectKind::Overlap;
      res.proper = true;
      return res;
    }
    res.kind = SegIsectKind::Point;
    res.proper = false;
    res.point = (std::abs(lo - a0) <= tol) ? pa : pb;
    return res;
  }

  // Endpoint touching
  if (on_segment(a, c, d, tol)) { res.kind = SegIsectKind::Point; res.point = a; return res; }
  if (on_segment(b, c, d, tol)) { res.kind = SegIsectKind::Point; res.point = b; return res; }
  if (on_segment(c, a, b, tol)) { res.kind = SegIsectKind::Point; res.point = c; return res; }
  if (on_segment(d, a, b, tol)) { res.kind = SegIsectKind::Point; res.point = d; return res; }
  return res;
}

bool polyline_self_intersects(const std::vector<SpDirectPosition>& pts, bool is_ring, double tol) {
  if (pts.size() < 2) return false;
  const std::size_t nseg = pts.size() - 1;
  for (std::size_t i = 0; i < nseg; ++i) {
    if (pts_close(pts[i], pts[i + 1], tol)) return true; // degenerate zero-length segment
    for (std::size_t j = i + 1; j < nseg; ++j) {
      const bool adj = (j == i + 1) || (is_ring && i == 0 && j == nseg - 1);
      if (adj) {
        // Check collinear fold-back
        const SpDirectPosition& p_prev = (j == i + 1) ? pts[i] : pts[nseg - 1];
        const SpDirectPosition& p_mid = (j == i + 1) ? pts[i + 1] : pts[0];
        const SpDirectPosition& p_next = (j == i + 1) ? pts[j + 1] : pts[1];
        if (on_segment(p_prev, p_mid, p_next, tol) || on_segment(p_next, p_mid, p_prev, tol)) {
          return true;
        }
        continue;
      }
      // For open curve that closes back on its own start/end, allow start==end at (0, nseg-1)
      if (!is_ring && i == 0 && j == nseg - 1 && pts_close(pts.front(), pts.back(), tol)) {
        const auto isect = intersect_segments(pts[i], pts[i + 1], pts[j], pts[j + 1], tol);
        if (isect.kind == SegIsectKind::Overlap) return true;
        if (isect.kind == SegIsectKind::Point && !pts_close(isect.point, pts.front(), tol)) {
          return true;
        }
        continue;
      }
      const auto isect = intersect_segments(pts[i], pts[i + 1], pts[j], pts[j + 1], tol);
      if (isect.kind != SegIsectKind::None) return true;
    }
  }
  return false;
}

double ring_signed_area(const std::vector<SpDirectPosition>& v) {
  if (v.size() < 4) return 0.0;
  double sum = 0.0;
  for (std::size_t i = 0; i + 1 < v.size(); ++i) {
    sum += v[i].x * v[i + 1].y - v[i + 1].x * v[i].y;
  }
  return 0.5 * sum;
}

// Returns: 0 = outside, 1 = on boundary, 2 = strictly inside
int point_in_ring(const SpDirectPosition& p, const std::vector<SpDirectPosition>& v, double tol) {
  if (v.size() < 4) return 0;
  for (std::size_t i = 0; i + 1 < v.size(); ++i) {
    if (on_segment(p, v[i], v[i + 1], tol)) return 1;
  }
  bool inside = false;
  for (std::size_t i = 0; i + 1 < v.size(); ++i) {
    const double x1 = v[i].x, y1 = v[i].y;
    const double x2 = v[i + 1].x, y2 = v[i + 1].y;
    if (((y1 > p.y) != (y2 > p.y)) &&
        (p.x < (x2 - x1) * (p.y - y1) / (y2 - y1) + x1)) {
      inside = !inside;
    }
  }
  return inside ? 2 : 0;
}

// Returns: 0 = outside, 1 = on boundary, 2 = strictly inside polygon (inside exterior, outside all holes)
int point_in_polygon(const SpDirectPosition& p, const SpPolygon& poly, double tol) {
  const int ext = point_in_ring(p, poly.exterior.vertices, tol);
  if (ext == 0) return 0;
  for (const auto& h : poly.interiors) {
    const int hin = point_in_ring(p, h.vertices, tol);
    if (hin == 2) return 0;
    if (hin == 1) return 1;
  }
  return ext;
}

bool ring_pair_valid_containment(const std::vector<SpDirectPosition>& inner,
                                 const std::vector<SpDirectPosition>& outer,
                                 double tol) {
  // All vertices and edge midpoints of inner must be inside or on outer
  for (std::size_t i = 0; i + 1 < inner.size(); ++i) {
    if (point_in_ring(inner[i], outer, tol) == 0) return false;
    SpDirectPosition mid{(inner[i].x + inner[i + 1].x) * 0.5,
                         (inner[i].y + inner[i + 1].y) * 0.5};
    if (point_in_ring(mid, outer, tol) == 0) return false;
  }
  // Check edge intersections: no proper crossing, no collinear overlap, <= 1 distinct contact point
  std::vector<SpDirectPosition> contacts;
  auto add_contact = [&](const SpDirectPosition& pt) {
    for (const auto& c : contacts) {
      if (pts_close(c, pt, tol)) return;
    }
    contacts.push_back(pt);
  };
  for (std::size_t i = 0; i + 1 < inner.size(); ++i) {
    for (std::size_t j = 0; j + 1 < outer.size(); ++j) {
      const auto isect = intersect_segments(inner[i], inner[i + 1], outer[j], outer[j + 1], tol);
      if (isect.kind == SegIsectKind::Overlap || isect.proper) return false;
      if (isect.kind == SegIsectKind::Point) add_contact(isect.point);
    }
  }
  return contacts.size() <= 1;
}

bool hole_pair_valid_disjoint(const std::vector<SpDirectPosition>& h1,
                              const std::vector<SpDirectPosition>& h2,
                              double tol) {
  // Neither hole may contain the other's interior
  for (std::size_t i = 0; i + 1 < h1.size(); ++i) {
    SpDirectPosition mid{(h1[i].x + h1[i + 1].x) * 0.5,
                         (h1[i].y + h1[i + 1].y) * 0.5};
    if (point_in_ring(mid, h2, tol) == 2) return false;
  }
  for (std::size_t i = 0; i + 1 < h2.size(); ++i) {
    SpDirectPosition mid{(h2[i].x + h2[i + 1].x) * 0.5,
                         (h2[i].y + h2[i + 1].y) * 0.5};
    if (point_in_ring(mid, h1, tol) == 2) return false;
  }
  std::vector<SpDirectPosition> contacts;
  auto add_contact = [&](const SpDirectPosition& pt) {
    for (const auto& c : contacts) {
      if (pts_close(c, pt, tol)) return;
    }
    contacts.push_back(pt);
  };
  for (std::size_t i = 0; i + 1 < h1.size(); ++i) {
    for (std::size_t j = 0; j + 1 < h2.size(); ++j) {
      const auto isect = intersect_segments(h1[i], h1[i + 1], h2[j], h2[j + 1], tol);
      if (isect.kind == SegIsectKind::Overlap || isect.proper) return false;
      if (isect.kind == SegIsectKind::Point) add_contact(isect.point);
    }
  }
  return contacts.size() <= 1;
}

bool polygons_overlap(const SpPolygon& a, const SpPolygon& b, double tol) {
  const auto& va = a.exterior.vertices;
  const auto& vb = b.exterior.vertices;
  if (va.size() < 4 || vb.size() < 4) return false;

  // 1) Proper edge crossing between exteriors
  for (std::size_t i = 0; i + 1 < va.size(); ++i) {
    for (std::size_t j = 0; j + 1 < vb.size(); ++j) {
      const auto isect = intersect_segments(va[i], va[i + 1], vb[j], vb[j + 1], tol);
      if (isect.kind == SegIsectKind::Point && isect.proper) return true;
    }
  }
  // 2) Vertex or edge midpoint of A strictly inside B, or vice versa
  auto sample_in_other = [tol](const SpPolygon& src, const SpPolygon& dst) {
    const auto& vs = src.exterior.vertices;
    for (std::size_t i = 0; i + 1 < vs.size(); ++i) {
      if (point_in_polygon(vs[i], dst, tol) == 2) return true;
      SpDirectPosition mid{(vs[i].x + vs[i + 1].x) * 0.5,
                           (vs[i].y + vs[i + 1].y) * 0.5};
      if (point_in_polygon(mid, dst, tol) == 2) return true;
      // Step slightly inward from edge midpoint (exterior is CW => inward normal is (dy, -dx))
      const double dx = vs[i + 1].x - vs[i].x;
      const double dy = vs[i + 1].y - vs[i].y;
      const double len = std::hypot(dx, dy);
      if (len > tol) {
        const double step = std::min(1e-4, len * 0.05);
        SpDirectPosition probe{mid.x + (dy / len) * step, mid.y - (dx / len) * step};
        if (point_in_polygon(probe, src, tol) == 2 &&
            point_in_polygon(probe, dst, tol) == 2) {
          return true;
        }
      }
    }
    return false;
  };
  return sample_in_other(a, b) || sample_in_other(b, a);
}

bool curves_same_geometry(const SpCurve& a, const SpCurve& b, double tol) {
  if (a.control_points.size() != b.control_points.size() || a.control_points.empty()) return false;
  const std::size_t n = a.control_points.size();
  bool fwd = true;
  bool rev = true;
  for (std::size_t i = 0; i < n; ++i) {
    if (!pts_close(a.control_points[i], b.control_points[i], tol)) fwd = false;
    if (!pts_close(a.control_points[i], b.control_points[n - 1 - i], tol)) rev = false;
  }
  return fwd || rev;
}

bool parse_bool_strict(const std::string& v, bool* out) {
  const std::string low = to_lower_ascii(trim_ws(v));
  if (low == "true" || low == "1" || low == "yes") { *out = true; return true; }
  if (low == "false" || low == "0" || low == "no") { *out = false; return true; }
  return false;
}

bool parse_int_strict(const std::string& v, int* out) {
  const std::string s = trim_ws(v);
  if (s.empty()) return false;
  std::size_t idx = 0;
  try {
    const int val = std::stoi(s, &idx);
    if (idx != s.size()) return false;
    *out = val;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_double_strict(const std::string& v, double* out) {
  const std::string s = trim_ws(v);
  if (s.empty()) return false;
  std::size_t idx = 0;
  try {
    const double val = std::stod(s, &idx);
    if (idx != s.size()) return false;
    *out = val;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_profile_level(const std::string& v, SpProfileLevel* out) {
  const std::string low = to_lower_ascii(trim_ws(v));
  if (low == "level1" || low == "1") { *out = SpProfileLevel::Level1; return true; }
  if (low == "level2a" || low == "2a") { *out = SpProfileLevel::Level2a; return true; }
  if (low == "level2b" || low == "2b") { *out = SpProfileLevel::Level2b; return true; }
  if (low == "level3a" || low == "3a") { *out = SpProfileLevel::Level3a; return true; }
  if (low == "level3b" || low == "3b") { *out = SpProfileLevel::Level3b; return true; }
  return false;
}

bool parse_curve_kind(const std::string& v, SpCurveKind* out) {
  const std::string low = to_lower_ascii(trim_ws(v));
  if (low == "curvesegment" || low == "curve_segment") { *out = SpCurveKind::CurveSegment; return true; }
  if (low == "arcbycenterpoint" || low == "arc_by_center_point") { *out = SpCurveKind::ArcByCenterPoint; return true; }
  if (low == "circlebycenterpoint" || low == "circle_by_center_point") { *out = SpCurveKind::CircleByCenterPoint; return true; }
  if (low == "splinecurve" || low == "spline_curve") { *out = SpCurveKind::SplineCurve; return true; }
  if (low == "polynomialspline" || low == "polynomial_spline") { *out = SpCurveKind::PolynomialSpline; return true; }
  return false;
}

bool parse_interp(const std::string& v, SpCurveInterpolation* out) {
  const std::string low = to_lower_ascii(trim_ws(v));
  if (low == "none") { *out = SpCurveInterpolation::None; return true; }
  if (low == "linear") { *out = SpCurveInterpolation::Linear; return true; }
  if (low == "geodesic") { *out = SpCurveInterpolation::Geodesic; return true; }
  if (low == "circulararc3points") { *out = SpCurveInterpolation::CircularArc3Points; return true; }
  if (low == "loxodromic") { *out = SpCurveInterpolation::Loxodromic; return true; }
  if (low == "elliptical") { *out = SpCurveInterpolation::Elliptical; return true; }
  if (low == "conic") { *out = SpCurveInterpolation::Conic; return true; }
  if (low == "circulararccenterpointwithradius") { *out = SpCurveInterpolation::CircularArcCenterPointWithRadius; return true; }
  if (low == "polynomialspline") { *out = SpCurveInterpolation::PolynomialSpline; return true; }
  if (low == "bezierspline") { *out = SpCurveInterpolation::BezierSpline; return true; }
  if (low == "bspline") { *out = SpCurveInterpolation::BSpline; return true; }
  if (low == "blendedparabolic") { *out = SpCurveInterpolation::BlendedParabolic; return true; }
  return false;
}

// Parse "x,y" or "x,y,z" or "x,y@w"
bool parse_pos_token(const std::string& tok, SpDirectPosition* out) {
  std::string coords_part = tok;
  SpDirectPosition p;
  const std::size_t at = tok.find('@');
  if (at != std::string::npos) {
    coords_part = trim_ws(tok.substr(0, at));
    const std::string w_str = trim_ws(tok.substr(at + 1));
    if (!parse_double_strict(w_str, &p.weight)) return false;
    p.has_weight = true;
  }
  const auto parts = split_char(coords_part, ',');
  if (parts.size() != 2 && parts.size() != 3) return false;
  if (!parse_double_strict(parts[0], &p.x)) return false;
  if (!parse_double_strict(parts[1], &p.y)) return false;
  if (parts.size() == 3) {
    if (!parse_double_strict(parts[2], &p.z)) return false;
    p.has_z = true;
  }
  *out = p;
  return true;
}

// Parse semicolon-separated positions: "0,0; 1,0; 1,1"
bool parse_pos_list(const std::string& val, std::vector<SpDirectPosition>* out) {
  out->clear();
  const auto toks = split_char(val, ';');
  if (toks.empty()) return false;
  for (const auto& t : toks) {
    SpDirectPosition p;
    if (!parse_pos_token(t, &p)) return false;
    out->push_back(p);
  }
  return true;
}

// Parse knots: "0:4; 1:4" or "0; 0.5; 1"
bool parse_knots(const std::string& val, std::vector<SpKnot>* out) {
  out->clear();
  const auto toks = split_char(val, ';');
  if (toks.empty()) return false;
  for (const auto& t : toks) {
    SpKnot k;
    const std::size_t col = t.find(':');
    if (col == std::string::npos) {
      if (!parse_double_strict(t, &k.value)) return false;
      k.multiplicity = 1;
    } else {
      if (!parse_double_strict(t.substr(0, col), &k.value)) return false;
      if (!parse_int_strict(t.substr(col + 1), &k.multiplicity)) return false;
    }
    out->push_back(k);
  }
  return true;
}

} // namespace

std::string_view spatial_profile_level_name(SpProfileLevel level) {
  switch (level) {
    case SpProfileLevel::None: return "None";
    case SpProfileLevel::Level1: return "Level 1";
    case SpProfileLevel::Level2a: return "Level 2a";
    case SpProfileLevel::Level2b: return "Level 2b";
    case SpProfileLevel::Level3a: return "Level 3a";
    case SpProfileLevel::Level3b: return "Level 3b";
  }
  return "None";
}

std::string_view curve_interpolation_name(SpCurveInterpolation interp) {
  switch (interp) {
    case SpCurveInterpolation::None: return "none";
    case SpCurveInterpolation::Linear: return "linear";
    case SpCurveInterpolation::Geodesic: return "geodesic";
    case SpCurveInterpolation::CircularArc3Points: return "circularArc3Points";
    case SpCurveInterpolation::Loxodromic: return "loxodromic";
    case SpCurveInterpolation::Elliptical: return "elliptical";
    case SpCurveInterpolation::Conic: return "conic";
    case SpCurveInterpolation::CircularArcCenterPointWithRadius: return "circularArcCenterPointWithRadius";
    case SpCurveInterpolation::PolynomialSpline: return "polynomialSpline";
    case SpCurveInterpolation::BezierSpline: return "bezierSpline";
    case SpCurveInterpolation::BSpline: return "bSpline";
    case SpCurveInterpolation::BlendedParabolic: return "blendedParabolic";
  }
  return "none";
}

SpatialSchemaReport evaluate_spatial_schema(const SpatialSchemaSpec& spec) {
  SpatialSchemaReport report;
  report.dataset_id = spec.dataset_id;
  report.crs_id = spec.crs_id;
  report.declared_level = spec.declared_level;
  report.point_count = spec.points.size();
  report.multipoint_count = spec.multipoints.size();
  report.curve_count = spec.curves.size();
  report.composite_curve_count = spec.composite_curves.size();
  report.polygon_count = spec.polygons.size();

  const double tol = (std::isfinite(spec.tolerance) && spec.tolerance > 0.0) ? spec.tolerance : 1e-9;
  bool base_ok = true;

  // 1) Points (§7-4.1 / §7-4.2.6)
  std::unordered_map<std::string, const SpPoint*> point_map;
  for (const auto& pt : spec.points) {
    if (!pt.id.empty() && !point_map.emplace(pt.id, &pt).second) {
      add_diag(report, "DuplicatePrimitiveId", SpIssueSeverity::Invalid, "7-4.2",
               "point:" + pt.id, "Duplicate GM_Point identifier");
      base_ok = false;
    }
    if (!pos_finite(pt.position)) {
      add_diag(report, "InvalidDirectPosition", SpIssueSeverity::Invalid, "7-4.1.1",
               "point:" + pt.id, "DirectPosition contains non-finite coordinate");
      base_ok = false;
    }
    if (!pt.per_primitive_crs.empty() || !pt.position.per_point_crs.empty()) {
      add_diag(report, "PerPrimitiveCrsForbidden", SpIssueSeverity::Invalid, "7-4.1.2",
               "point:" + pt.id, "Per-point/per-primitive CRS is forbidden; bind CRS at dataset level");
      base_ok = false;
    }
  }

  // 2) MultiPoints (§7-4.2.15)
  std::unordered_set<std::string> mp_ids;
  for (const auto& mp : spec.multipoints) {
    if (!mp.id.empty() && !mp_ids.insert(mp.id).second) {
      add_diag(report, "DuplicatePrimitiveId", SpIssueSeverity::Invalid, "7-4.2",
               "multipoint:" + mp.id, "Duplicate GM_MultiPoint identifier");
      base_ok = false;
    }
    if (!mp.per_primitive_crs.empty()) {
      add_diag(report, "PerPrimitiveCrsForbidden", SpIssueSeverity::Invalid, "7-4.1.2",
               "multipoint:" + mp.id, "Per-primitive CRS is forbidden");
      base_ok = false;
    }
    if (mp.positions.empty()) {
      add_diag(report, "InvalidDirectPosition", SpIssueSeverity::Invalid, "7-4.2.15",
               "multipoint:" + mp.id, "GM_MultiPoint must contain at least 1 position");
      base_ok = false;
    }
    for (const auto& p : mp.positions) {
      if (!pos_finite(p)) {
        add_diag(report, "InvalidDirectPosition", SpIssueSeverity::Invalid, "7-4.1.1",
                 "multipoint:" + mp.id, "Non-finite position in GM_MultiPoint");
        base_ok = false;
      }
      if (!p.per_point_crs.empty()) {
        add_diag(report, "PerPrimitiveCrsForbidden", SpIssueSeverity::Invalid, "7-4.1.2",
                 "multipoint:" + mp.id, "Per-point CRS is forbidden");
        base_ok = false;
      }
    }
  }

  // 3) Curves, 12 Interpolations, Arc/Circle, Splines (§7-4.2.1, §7-4.2.20-23)
  std::unordered_map<std::string, const SpCurve*> curve_map;
  for (const auto& c : spec.curves) {
    const std::string subj = "curve:" + c.id;
    if (!c.id.empty() && !curve_map.emplace(c.id, &c).second) {
      add_diag(report, "DuplicatePrimitiveId", SpIssueSeverity::Invalid, "7-4.2",
               subj, "Duplicate GM_Curve identifier");
      base_ok = false;
    }
    if (c.uses_point_ref) {
      add_diag(report, "PointRefForbidden", SpIssueSeverity::Invalid, "7-4.1.3",
               subj, "GM_PointRef is forbidden in S-100 Part 7");
      base_ok = false;
    }
    if (!c.per_primitive_crs.empty()) {
      add_diag(report, "PerPrimitiveCrsForbidden", SpIssueSeverity::Invalid, "7-4.1.2",
               subj, "Per-primitive CRS is forbidden");
      base_ok = false;
    }
    for (const auto& p : c.control_points) {
      if (!pos_finite(p)) {
        add_diag(report, "InvalidDirectPosition", SpIssueSeverity::Invalid, "7-4.1.1",
                 subj, "Non-finite control point coordinate");
        base_ok = false;
      }
      if (!p.per_point_crs.empty()) {
        add_diag(report, "PerPrimitiveCrsForbidden", SpIssueSeverity::Invalid, "7-4.1.2",
                 subj, "Per-point CRS is forbidden");
        base_ok = false;
      }
    }

    const std::size_t npts = c.control_points.size();
    const bool is_arc_or_circle = (c.kind == SpCurveKind::ArcByCenterPoint ||
                                   c.kind == SpCurveKind::CircleByCenterPoint);
    const bool is_arc_interp =
        (c.interpolation == SpCurveInterpolation::CircularArcCenterPointWithRadius);

    if (is_arc_or_circle != is_arc_interp) {
      add_diag(report, "InvalidArcCircleInterpolation", SpIssueSeverity::Invalid, "7-4.2.20",
               subj, "circularArcCenterPointWithRadius is mutually bound to S100_ArcByCenterPoint/S100_CircleByCenterPoint");
      base_ok = false;
    } else if (is_arc_or_circle) {
      bool params_ok = true;
      if (npts != 1) params_ok = false;
      if (!c.has_radius || !std::isfinite(c.radius_m) ||
          c.radius_m <= 0.0 || c.radius_m >= kMaxGeodesicRadiusMeters) {
        params_ok = false;
      }
      const double sa = c.has_start_angle ? c.start_angle_deg : 0.0;
      const double ad = c.has_angular_distance ? c.angular_distance_deg : 360.0;
      if (!std::isfinite(sa) || sa < 0.0 || sa > 360.0) params_ok = false;
      if (!std::isfinite(ad) || ad < -360.0 || ad > 360.0 || ad == 0.0) params_ok = false;
      if (c.kind == SpCurveKind::CircleByCenterPoint && c.has_angular_distance &&
          std::abs(std::abs(ad) - 360.0) > 1e-9) {
        params_ok = false;
      }
      if (!params_ok) {
        add_diag(report, "InvalidArcCircleParameters", SpIssueSeverity::Invalid, "7-4.2.20",
                 subj, "Invalid center point, radius (0 < r < 20003931.46 m), start_angle, or angular_distance");
        base_ok = false;
      }
    } else if (c.kind == SpCurveKind::SplineCurve || c.kind == SpCurveKind::PolynomialSpline) {
      bool sp_ok = true;
      if (c.kind == SpCurveKind::PolynomialSpline) {
        if (c.interpolation != SpCurveInterpolation::PolynomialSpline) sp_ok = false;
      } else {
        if (c.interpolation != SpCurveInterpolation::PolynomialSpline &&
            c.interpolation != SpCurveInterpolation::BezierSpline &&
            c.interpolation != SpCurveInterpolation::BSpline) {
          sp_ok = false;
        }
      }
      if (c.degree < 1 || npts < 2) sp_ok = false;
      for (std::size_t i = 0; i < c.knots.size(); ++i) {
        if (!std::isfinite(c.knots[i].value) || c.knots[i].multiplicity < 1) sp_ok = false;
        if (i > 0 && c.knots[i].value <= c.knots[i - 1].value) sp_ok = false;
      }
      bool all_weighted = !c.control_points.empty();
      bool any_weighted = false;
      for (const auto& p : c.control_points) {
        if (p.has_weight) {
          any_weighted = true;
          if (!std::isfinite(p.weight) || p.weight <= 0.0) sp_ok = false;
        } else {
          all_weighted = false;
        }
      }
      if (c.is_rational && !all_weighted) sp_ok = false;
      if (!c.is_rational && any_weighted) sp_ok = false;

      if (c.kind == SpCurveKind::PolynomialSpline) {
        const int nd = c.has_num_derivatives_interior ? c.num_derivatives_interior : (c.degree - 1);
        if (nd < 0 || nd > c.degree - 1) sp_ok = false;
        if (c.degree == 3 && (npts < 4 || ((npts - 1) % 3) != 0)) sp_ok = false;
      }
      if (!sp_ok) {
        add_diag(report, "InvalidSplineParameters", SpIssueSeverity::Invalid, "7-4.2.22",
                 subj, "Invalid spline interpolation, degree, knots, rational weights, or cubic 3N+1 control points");
        base_ok = false;
      }
    } else {
      // Standard CurveSegment control point count rules
      bool cp_ok = true;
      switch (c.interpolation) {
        case SpCurveInterpolation::None:
        case SpCurveInterpolation::Linear:
        case SpCurveInterpolation::Geodesic:
        case SpCurveInterpolation::Loxodromic:
          cp_ok = (npts >= 2);
          break;
        case SpCurveInterpolation::CircularArc3Points:
          cp_ok = (npts >= 3 && (npts % 2) == 1);
          break;
        case SpCurveInterpolation::Elliptical:
          cp_ok = (npts >= 4);
          break;
        case SpCurveInterpolation::Conic:
          cp_ok = (npts >= 5);
          break;
        case SpCurveInterpolation::BlendedParabolic:
          cp_ok = (npts >= 3);
          break;
        case SpCurveInterpolation::PolynomialSpline:
        case SpCurveInterpolation::BezierSpline:
        case SpCurveInterpolation::BSpline:
          cp_ok = (npts >= 2);
          break;
        case SpCurveInterpolation::CircularArcCenterPointWithRadius:
          cp_ok = false;
          break;
      }
      if (!cp_ok) {
        add_diag(report, "InvalidCurveControlPoints", SpIssueSeverity::Invalid, "7-4.2.1",
                 subj, "Control point count violates interpolation rule for " +
                           std::string(curve_interpolation_name(c.interpolation)));
        base_ok = false;
      }
    }

    // §7-4.2.22.1 Accuracy advisory Warning
    if (c.accuracy_critical &&
        (c.interpolation == SpCurveInterpolation::PolynomialSpline ||
         c.interpolation == SpCurveInterpolation::BezierSpline ||
         c.interpolation == SpCurveInterpolation::BSpline ||
         c.interpolation == SpCurveInterpolation::BlendedParabolic)) {
      add_diag(report, "SplineAccuracyWarning", SpIssueSeverity::Warning, "7-4.2.22.1",
               subj, "Spline/parabolic curve used on accuracy-critical boundary");
    }
  }

  // 4) CompositeCurves (§7-4.2.17)
  std::unordered_set<std::string> cc_ids;
  for (const auto& cc : spec.composite_curves) {
    const std::string subj = "composite_curve:" + cc.id;
    if (!cc.id.empty() && !cc_ids.insert(cc.id).second) {
      add_diag(report, "DuplicatePrimitiveId", SpIssueSeverity::Invalid, "7-4.2",
               subj, "Duplicate GM_CompositeCurve identifier");
      base_ok = false;
    }
    if (cc.components.empty()) {
      add_diag(report, "DiscontinuousCompositeCurve", SpIssueSeverity::Invalid, "7-4.2.17",
               subj, "GM_CompositeCurve must have at least 1 component");
      base_ok = false;
      continue;
    }
    bool have_prev = false;
    SpDirectPosition prev_end;
    for (const auto& comp : cc.components) {
      auto it = curve_map.find(comp.curve_id);
      if (it == curve_map.end() || it->second->control_points.empty() ||
          (comp.orientation != 1 && comp.orientation != -1)) {
        add_diag(report, "DiscontinuousCompositeCurve", SpIssueSeverity::Invalid, "7-4.2.17",
                 subj, "Component curve '" + comp.curve_id + "' missing or invalid orientation");
        base_ok = false;
        break;
      }
      const auto& pts = it->second->control_points;
      const SpDirectPosition seg_start = (comp.orientation == 1) ? pts.front() : pts.back();
      const SpDirectPosition seg_end = (comp.orientation == 1) ? pts.back() : pts.front();
      if (have_prev && !pts_close(prev_end, seg_start, tol)) {
        add_diag(report, "DiscontinuousCompositeCurve", SpIssueSeverity::Invalid, "7-4.2.17",
                 subj, "CompositeCurve gap before component '" + comp.curve_id + "'");
        base_ok = false;
        break;
      }
      prev_end = seg_end;
      have_prev = true;
    }
  }

  // 5) Polygon base checks (abstract GM_Surface, duplicate ID, finite coords, per-primitive CRS)
  std::unordered_set<std::string> poly_ids;
  for (const auto& poly : spec.polygons) {
    const std::string subj = "surface:" + poly.id;
    if (!poly.id.empty() && !poly_ids.insert(poly.id).second) {
      add_diag(report, "DuplicatePrimitiveId", SpIssueSeverity::Invalid, "7-4.2",
               subj, "Duplicate GM_Polygon identifier");
      base_ok = false;
    }
    if (poly.is_abstract_surface) {
      add_diag(report, "AbstractSurfaceForbidden", SpIssueSeverity::Invalid, "7-4.2.19",
               subj, "Direct instantiation of abstract GM_Surface is forbidden; use GM_Polygon");
      base_ok = false;
    }
    if (!poly.per_primitive_crs.empty()) {
      add_diag(report, "PerPrimitiveCrsForbidden", SpIssueSeverity::Invalid, "7-4.1.2",
               subj, "Per-primitive CRS is forbidden");
      base_ok = false;
    }
    for (const auto& p : poly.exterior.vertices) {
      if (!pos_finite(p)) {
        add_diag(report, "InvalidDirectPosition", SpIssueSeverity::Invalid, "7-4.1.1",
                 subj, "Non-finite vertex in exterior ring");
        base_ok = false;
      }
      if (!p.per_point_crs.empty()) {
        add_diag(report, "PerPrimitiveCrsForbidden", SpIssueSeverity::Invalid, "7-4.1.2",
                 subj, "Per-point CRS is forbidden");
        base_ok = false;
      }
    }
    for (const auto& h : poly.interiors) {
      for (const auto& p : h.vertices) {
        if (!pos_finite(p)) {
          add_diag(report, "InvalidDirectPosition", SpIssueSeverity::Invalid, "7-4.1.1",
                   subj, "Non-finite vertex in interior ring");
          base_ok = false;
        }
        if (!p.per_point_crs.empty()) {
          add_diag(report, "PerPrimitiveCrsForbidden", SpIssueSeverity::Invalid, "7-4.1.2",
                   subj, "Per-point CRS is forbidden");
          base_ok = false;
        }
      }
    }
  }

  // 6) Profile Level 1..3b checks (§7-4.3.1 - §7-4.3.5)
  const bool has_surfaces = !spec.polygons.empty();
  const bool declared_0d1d = (spec.declared_level == SpProfileLevel::Level1 ||
                              spec.declared_level == SpProfileLevel::Level2a ||
                              spec.declared_level == SpProfileLevel::Level2b);
  if (declared_0d1d && has_surfaces) {
    add_diag(report, "SurfaceNotAllowedAtLevel", SpIssueSeverity::Invalid, "7-4.3.1",
             "dataset", "2D GM_Polygon surfaces are not allowed at " +
                            std::string(spatial_profile_level_name(spec.declared_level)));
  }

  // Level 2a / 3a topology checks (endpoints, self-intersection, rings/holes/orientation)
  const bool emit_2a = (spec.declared_level >= SpProfileLevel::Level2a);
  bool ok_2a_curves_and_rings = true;

  for (const auto& c : spec.curves) {
    const std::string subj = "curve:" + c.id;
    const bool is_circle = (c.kind == SpCurveKind::CircleByCenterPoint);
    if (!is_circle && c.kind != SpCurveKind::ArcByCenterPoint) {
      auto it_s = point_map.find(c.start_point_id);
      auto it_e = point_map.find(c.end_point_id);
      bool ep_ok = (it_s != point_map.end() && it_e != point_map.end() &&
                    !c.control_points.empty() &&
                    pts_close(it_s->second->position, c.control_points.front(), tol) &&
                    pts_close(it_e->second->position, c.control_points.back(), tol));
      if (!ep_ok) {
        ok_2a_curves_and_rings = false;
        if (emit_2a) {
          add_diag(report, "MissingCurveEndpointRef", SpIssueSeverity::Invalid, "7-4.3.2",
                   subj, "Curve start/end must reference valid SpPoint matching first/last control point");
        }
      }
      if (c.control_points.size() >= 3 &&
          polyline_self_intersects(c.control_points, false, tol)) {
        ok_2a_curves_and_rings = false;
        if (emit_2a) {
          add_diag(report, "CurveSelfIntersection", SpIssueSeverity::Invalid, "7-4.3.2",
                   subj, "Curve self-intersects");
        }
      }
    }
  }

  for (const auto& poly : spec.polygons) {
    const std::string subj = "surface:" + poly.id;
    const auto& ext = poly.exterior.vertices;
    const bool ext_closed_simple =
        (ext.size() >= 4 && pts_close(ext.front(), ext.back(), tol) &&
         !polyline_self_intersects(ext, true, tol));
    if (!ext_closed_simple) {
      ok_2a_curves_and_rings = false;
      if (emit_2a) {
        add_diag(report, "RingNotClosedOrSimple", SpIssueSeverity::Invalid, "7-4.3.4",
                 subj, "Exterior ring must be closed (>=4 vertices) and simple");
      }
      continue;
    }
    const double ext_area = ring_signed_area(ext);
    // Exterior must be clockwise (signed area < 0) and orientation == +1
    if (ext_area >= -tol || poly.exterior.orientation != +1) {
      ok_2a_curves_and_rings = false;
      if (emit_2a) {
        add_diag(report, "InvalidRingOrientation", SpIssueSeverity::Invalid, "7-4.3.4",
                 subj, "Exterior ring must be clockwise with orientation=+1");
      }
    }
    for (std::size_t hi = 0; hi < poly.interiors.size(); ++hi) {
      const auto& hole = poly.interiors[hi];
      const auto& hv = hole.vertices;
      const bool h_closed_simple =
          (hv.size() >= 4 && pts_close(hv.front(), hv.back(), tol) &&
           !polyline_self_intersects(hv, true, tol));
      if (!h_closed_simple) {
        ok_2a_curves_and_rings = false;
        if (emit_2a) {
          add_diag(report, "RingNotClosedOrSimple", SpIssueSeverity::Invalid, "7-4.3.4",
                   subj + ".hole" + std::to_string(hi),
                   "Interior ring must be closed (>=4 vertices) and simple");
        }
        continue;
      }
      const double h_area = ring_signed_area(hv);
      // Interior must be counter-clockwise (signed area > 0) and orientation == -1
      if (h_area <= tol || hole.orientation != -1) {
        ok_2a_curves_and_rings = false;
        if (emit_2a) {
          add_diag(report, "InvalidRingOrientation", SpIssueSeverity::Invalid, "7-4.3.4",
                   subj + ".hole" + std::to_string(hi),
                   "Interior ring must be counter-clockwise with orientation=-1");
        }
      }
      if (!ring_pair_valid_containment(hv, ext, tol)) {
        ok_2a_curves_and_rings = false;
        if (emit_2a) {
          add_diag(report, "InvalidInteriorRingTopology", SpIssueSeverity::Invalid, "7-4.3.4",
                   subj + ".hole" + std::to_string(hi),
                   "Interior ring must lie within exterior with at most single-point tangency");
        }
      }
    }
    for (std::size_t i = 0; i < poly.interiors.size(); ++i) {
      for (std::size_t j = i + 1; j < poly.interiors.size(); ++j) {
        if (!hole_pair_valid_disjoint(poly.interiors[i].vertices,
                                      poly.interiors[j].vertices, tol)) {
          ok_2a_curves_and_rings = false;
          if (emit_2a) {
            add_diag(report, "InvalidInteriorRingTopology", SpIssueSeverity::Invalid, "7-4.3.4",
                     subj, "Interior rings must not overlap, nest, cross, or touch at >1 point");
          }
        }
      }
    }
  }

  // Level 2b / 3b checks: curve-curve shared-point intersections & duplicate geometry
  const bool emit_2b = (spec.declared_level == SpProfileLevel::Level2b ||
                        spec.declared_level == SpProfileLevel::Level3b);
  bool ok_2b_complex = true;

  for (std::size_t i = 0; i < spec.points.size(); ++i) {
    for (std::size_t j = i + 1; j < spec.points.size(); ++j) {
      if (pts_close(spec.points[i].position, spec.points[j].position, tol)) {
        ok_2b_complex = false;
        if (emit_2b) {
          add_diag(report, "DuplicateGeometry", SpIssueSeverity::Invalid, "7-4.3.3",
                   "point:" + spec.points[i].id + "," + spec.points[j].id,
                   "Duplicate GM_Point coordinates forbidden at Level 2b/3b");
        }
      }
    }
  }
  for (std::size_t i = 0; i < spec.curves.size(); ++i) {
    for (std::size_t j = i + 1; j < spec.curves.size(); ++j) {
      const auto& c1 = spec.curves[i];
      const auto& c2 = spec.curves[j];
      if (curves_same_geometry(c1, c2, tol)) {
        ok_2b_complex = false;
        if (emit_2b) {
          add_diag(report, "DuplicateGeometry", SpIssueSeverity::Invalid, "7-4.3.3",
                   "curve:" + c1.id + "," + c2.id,
                   "Duplicate curve geometry forbidden at Level 2b/3b");
        }
        continue;
      }
      if (c1.control_points.size() < 2 || c2.control_points.size() < 2) continue;
      bool bad_isect = false;
      for (std::size_t s1 = 0; s1 + 1 < c1.control_points.size() && !bad_isect; ++s1) {
        for (std::size_t s2 = 0; s2 + 1 < c2.control_points.size() && !bad_isect; ++s2) {
          const auto isect = intersect_segments(
              c1.control_points[s1], c1.control_points[s1 + 1],
              c2.control_points[s2], c2.control_points[s2 + 1], tol);
          if (isect.kind == SegIsectKind::None) continue;
          if (isect.kind == SegIsectKind::Overlap) {
            bad_isect = true;
            break;
          }
          // Must be a shared endpoint referencing the same SpPoint ID
          std::string id1;
          if (pts_close(isect.point, c1.control_points.front(), tol)) id1 = c1.start_point_id;
          else if (pts_close(isect.point, c1.control_points.back(), tol)) id1 = c1.end_point_id;
          std::string id2;
          if (pts_close(isect.point, c2.control_points.front(), tol)) id2 = c2.start_point_id;
          else if (pts_close(isect.point, c2.control_points.back(), tol)) id2 = c2.end_point_id;
          if (id1.empty() || id1 != id2 || point_map.count(id1) == 0) {
            bad_isect = true;
          }
        }
      }
      if (bad_isect) {
        ok_2b_complex = false;
        if (emit_2b) {
          add_diag(report, "CurveIntersectionWithoutSharedPoint", SpIssueSeverity::Invalid, "7-4.3.3",
                   "curve:" + c1.id + "," + c2.id,
                   "Curves intersect without sharing a referenced SpPoint");
        }
      }
    }
  }

  // Level 3b checks: mutually exclusive & exhaustive surface cover
  const bool emit_3b = (spec.declared_level == SpProfileLevel::Level3b);
  bool ok_3b_surfaces = true;
  bool any_overlap = false;
  for (std::size_t i = 0; i < spec.polygons.size(); ++i) {
    for (std::size_t j = i + 1; j < spec.polygons.size(); ++j) {
      if (polygons_overlap(spec.polygons[i], spec.polygons[j], tol)) {
        any_overlap = true;
        ok_3b_surfaces = false;
        if (emit_3b) {
          add_diag(report, "OverlappingSurfaces", SpIssueSeverity::Invalid, "7-4.3.5",
                   "surface:" + spec.polygons[i].id + "," + spec.polygons[j].id,
                   "Surfaces overlap; Level 3b requires mutually exclusive polygons");
        }
      }
    }
  }

  bool exhaustive_ok = false;
  if (spec.extent.present &&
      std::isfinite(spec.extent.min_x) && std::isfinite(spec.extent.max_x) &&
      std::isfinite(spec.extent.min_y) && std::isfinite(spec.extent.max_y) &&
      spec.extent.max_x > spec.extent.min_x && spec.extent.max_y > spec.extent.min_y &&
      !spec.polygons.empty() && !any_overlap) {
    const double ext_w = spec.extent.max_x - spec.extent.min_x;
    const double ext_h = spec.extent.max_y - spec.extent.min_y;
    const double ext_area = ext_w * ext_h;
    double net_area = 0.0;
    bool all_in_ext = true;
    for (const auto& poly : spec.polygons) {
      net_area += std::abs(ring_signed_area(poly.exterior.vertices));
      for (const auto& h : poly.interiors) {
        net_area -= std::abs(ring_signed_area(h.vertices));
      }
      for (const auto& v : poly.exterior.vertices) {
        if (v.x < spec.extent.min_x - tol || v.x > spec.extent.max_x + tol ||
            v.y < spec.extent.min_y - tol || v.y > spec.extent.max_y + tol) {
          all_in_ext = false;
        }
      }
    }
    bool grid_covered = true;
    constexpr int kN = 16;
    for (int gy = 0; gy < kN && grid_covered; ++gy) {
      for (int gx = 0; gx < kN && grid_covered; ++gx) {
        SpDirectPosition sp{spec.extent.min_x + (gx + 0.5) * ext_w / kN,
                            spec.extent.min_y + (gy + 0.5) * ext_h / kN};
        bool hit = false;
        for (const auto& poly : spec.polygons) {
          if (point_in_polygon(sp, poly, tol) != 0) {
            hit = true;
            break;
          }
        }
        if (!hit) grid_covered = false;
      }
    }
    if (all_in_ext && grid_covered &&
        std::abs(net_area - ext_area) <= std::max(1e-5, ext_area * 1e-4)) {
      exhaustive_ok = true;
    }
  }
  if (!exhaustive_ok) {
    ok_3b_surfaces = false;
    if (emit_3b) {
      add_diag(report, "NonExhaustiveSurfaceCover", SpIssueSeverity::Invalid, "7-4.3.5",
               "extent", "Polygons do not exhaustively cover the declared [extent] without gaps");
    }
  }

  // Compute meets_level* & achieved_level
  report.meets_level1 = base_ok && !has_surfaces;
  report.meets_level2a = report.meets_level1 && ok_2a_curves_and_rings;
  report.meets_level2b = report.meets_level2a && ok_2b_complex;
  report.meets_level3a = base_ok && ok_2a_curves_and_rings;
  report.meets_level3b = report.meets_level3a && ok_2b_complex && ok_3b_surfaces;

  if (report.meets_level3b) report.achieved_level = SpProfileLevel::Level3b;
  else if (report.meets_level3a && has_surfaces) report.achieved_level = SpProfileLevel::Level3a;
  else if (report.meets_level2b) report.achieved_level = SpProfileLevel::Level2b;
  else if (report.meets_level2a) report.achieved_level = SpProfileLevel::Level2a;
  else if (report.meets_level1) report.achieved_level = SpProfileLevel::Level1;
  else report.achieved_level = SpProfileLevel::None;

  auto meets_declared = [&](SpProfileLevel lv) {
    switch (lv) {
      case SpProfileLevel::Level1: return report.meets_level1;
      case SpProfileLevel::Level2a: return report.meets_level2a;
      case SpProfileLevel::Level2b: return report.meets_level2b;
      case SpProfileLevel::Level3a: return report.meets_level3a;
      case SpProfileLevel::Level3b: return report.meets_level3b;
      case SpProfileLevel::None: return true;
    }
    return false;
  };

  if (!meets_declared(spec.declared_level)) {
    add_diag(report, "ProfileLevelNotMet", SpIssueSeverity::Invalid, "7-4.3",
             "declared_level",
             "Declared " + std::string(spatial_profile_level_name(spec.declared_level)) +
                 " not met (achieved " +
                 std::string(spatial_profile_level_name(report.achieved_level)) + ")");
  }

  // Deterministic verdict: Invalid > Warning > Valid
  report.invalid_issue_count = 0;
  report.warning_issue_count = 0;
  for (const auto& d : report.diagnostics) {
    if (d.severity == SpIssueSeverity::Invalid) ++report.invalid_issue_count;
    else ++report.warning_issue_count;
  }
  if (report.invalid_issue_count > 0) report.verdict = SpVerdict::Invalid;
  else if (report.warning_issue_count > 0) report.verdict = SpVerdict::Warning;
  else report.verdict = SpVerdict::Valid;

  return report;
}

bool parse_spatial_schema_ini(std::string_view text,
                              SpatialSchemaSpec* out,
                              std::string* error) {
  if (!out) {
    if (error) *error = "output spec pointer is null";
    return false;
  }
  SpatialSchemaSpec spec;
  std::string section_type;

  auto fail = [&](int line_no, const std::string& msg) {
    if (error) *error = "line " + std::to_string(line_no) + ": " + msg;
    return false;
  };

  std::istringstream iss{std::string(text)};
  std::string raw_line;
  int line_no = 0;

  while (std::getline(iss, raw_line)) {
    ++line_no;
    if (line_no == 1 && raw_line.size() >= 3 &&
        static_cast<unsigned char>(raw_line[0]) == 0xEF &&
        static_cast<unsigned char>(raw_line[1]) == 0xBB &&
        static_cast<unsigned char>(raw_line[2]) == 0xBF) {
      raw_line.erase(0, 3);
    }
    const std::string line = trim_ws(raw_line);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      const std::string sec = trim_ws(std::string_view(line).substr(1, line.size() - 2));
      section_type.clear();
      if (sec == "schema") {
        section_type = "schema";
      } else if (sec == "extent") {
        section_type = "extent";
        spec.extent.present = true;
      } else {
        const std::size_t dot = sec.find('.');
        if (dot == std::string::npos || dot == 0 || dot + 1 >= sec.size()) {
          return fail(line_no, "unknown section '[" + sec + "]'");
        }
        section_type = sec.substr(0, dot);
        const std::string id = sec.substr(dot + 1);
        if (section_type == "point") {
          SpPoint pt;
          pt.id = id;
          spec.points.push_back(std::move(pt));
        } else if (section_type == "multipoint") {
          SpMultiPoint mp;
          mp.id = id;
          spec.multipoints.push_back(std::move(mp));
        } else if (section_type == "curve") {
          SpCurve c;
          c.id = id;
          spec.curves.push_back(std::move(c));
        } else if (section_type == "composite_curve") {
          SpCompositeCurve cc;
          cc.id = id;
          spec.composite_curves.push_back(std::move(cc));
        } else if (section_type == "surface") {
          SpPolygon poly;
          poly.id = id;
          spec.polygons.push_back(std::move(poly));
        } else {
          return fail(line_no, "unknown section '[" + sec + "]'");
        }
      }
      continue;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos || section_type.empty()) {
      return fail(line_no, "expected key=value inside a valid section");
    }
    const std::string key = trim_ws(std::string_view(line).substr(0, eq));
    const std::string val = trim_ws(std::string_view(line).substr(eq + 1));

    if (section_type == "schema") {
      if (key == "dataset_id") spec.dataset_id = val;
      else if (key == "crs_id") spec.crs_id = val;
      else if (key == "declared_level") {
        if (!parse_profile_level(val, &spec.declared_level))
          return fail(line_no, "invalid declared_level '" + val + "'");
      } else if (key == "tolerance") {
        if (!parse_double_strict(val, &spec.tolerance) || !std::isfinite(spec.tolerance) || spec.tolerance <= 0.0)
          return fail(line_no, "invalid tolerance");
      } else {
        return fail(line_no, "unknown key '" + key + "' in [schema]");
      }
    } else if (section_type == "extent") {
      if (key == "min_x") {
        if (!parse_double_strict(val, &spec.extent.min_x)) return fail(line_no, "invalid min_x");
      } else if (key == "min_y") {
        if (!parse_double_strict(val, &spec.extent.min_y)) return fail(line_no, "invalid min_y");
      } else if (key == "max_x") {
        if (!parse_double_strict(val, &spec.extent.max_x)) return fail(line_no, "invalid max_x");
      } else if (key == "max_y") {
        if (!parse_double_strict(val, &spec.extent.max_y)) return fail(line_no, "invalid max_y");
      } else {
        return fail(line_no, "unknown key '" + key + "' in [extent]");
      }
    } else if (section_type == "point") {
      auto& pt = spec.points.back();
      if (key == "pos") {
        if (!parse_pos_token(val, &pt.position)) return fail(line_no, "invalid pos");
      } else if (key == "per_primitive_crs") {
        pt.per_primitive_crs = val;
      } else if (key == "per_point_crs") {
        pt.position.per_point_crs = val;
      } else {
        return fail(line_no, "unknown key '" + key + "' in [point.*]");
      }
    } else if (section_type == "multipoint") {
      auto& mp = spec.multipoints.back();
      if (key == "positions") {
        if (!parse_pos_list(val, &mp.positions)) return fail(line_no, "invalid positions");
      } else if (key == "per_primitive_crs") {
        mp.per_primitive_crs = val;
      } else {
        return fail(line_no, "unknown key '" + key + "' in [multipoint.*]");
      }
    } else if (section_type == "curve") {
      auto& c = spec.curves.back();
      if (key == "kind") {
        if (!parse_curve_kind(val, &c.kind)) return fail(line_no, "invalid curve kind '" + val + "'");
      } else if (key == "interpolation") {
        if (!parse_interp(val, &c.interpolation)) return fail(line_no, "invalid interpolation '" + val + "'");
      } else if (key == "start_point_id") c.start_point_id = val;
      else if (key == "end_point_id") c.end_point_id = val;
      else if (key == "uses_point_ref") {
        if (!parse_bool_strict(val, &c.uses_point_ref)) return fail(line_no, "invalid uses_point_ref");
      } else if (key == "per_primitive_crs") c.per_primitive_crs = val;
      else if (key == "control_points") {
        if (!parse_pos_list(val, &c.control_points)) return fail(line_no, "invalid control_points");
      } else if (key == "radius_m") {
        if (!parse_double_strict(val, &c.radius_m)) return fail(line_no, "invalid radius_m");
        c.has_radius = true;
      } else if (key == "start_angle_deg") {
        if (!parse_double_strict(val, &c.start_angle_deg)) return fail(line_no, "invalid start_angle_deg");
        c.has_start_angle = true;
      } else if (key == "angular_distance_deg") {
        if (!parse_double_strict(val, &c.angular_distance_deg)) return fail(line_no, "invalid angular_distance_deg");
        c.has_angular_distance = true;
      } else if (key == "degree") {
        if (!parse_int_strict(val, &c.degree)) return fail(line_no, "invalid degree");
      } else if (key == "is_rational") {
        if (!parse_bool_strict(val, &c.is_rational)) return fail(line_no, "invalid is_rational");
      } else if (key == "num_derivatives_interior") {
        if (!parse_int_strict(val, &c.num_derivatives_interior)) return fail(line_no, "invalid num_derivatives_interior");
        c.has_num_derivatives_interior = true;
      } else if (key == "knots") {
        if (!parse_knots(val, &c.knots)) return fail(line_no, "invalid knots");
      } else if (key == "accuracy_critical") {
        if (!parse_bool_strict(val, &c.accuracy_critical)) return fail(line_no, "invalid accuracy_critical");
      } else {
        return fail(line_no, "unknown key '" + key + "' in [curve.*]");
      }
    } else if (section_type == "composite_curve") {
      auto& cc = spec.composite_curves.back();
      if (key == "components") {
        const auto toks = split_char(val, ',');
        if (toks.empty()) return fail(line_no, "empty components");
        for (const auto& t : toks) {
          SpOrientedCurveRef ref;
          if (!t.empty() && t[0] == '-') {
            ref.orientation = -1;
            ref.curve_id = trim_ws(t.substr(1));
          } else if (!t.empty() && t[0] == '+') {
            ref.orientation = +1;
            ref.curve_id = trim_ws(t.substr(1));
          } else {
            ref.orientation = +1;
            ref.curve_id = t;
          }
          if (ref.curve_id.empty()) return fail(line_no, "empty component curve id");
          cc.components.push_back(std::move(ref));
        }
      } else {
        return fail(line_no, "unknown key '" + key + "' in [composite_curve.*]");
      }
    } else if (section_type == "surface") {
      auto& poly = spec.polygons.back();
      if (key == "is_abstract_surface") {
        if (!parse_bool_strict(val, &poly.is_abstract_surface)) return fail(line_no, "invalid is_abstract_surface");
      } else if (key == "per_primitive_crs") {
        poly.per_primitive_crs = val;
      } else if (key == "exterior") {
        if (!parse_pos_list(val, &poly.exterior.vertices)) return fail(line_no, "invalid exterior");
      } else if (key == "exterior_orientation") {
        if (!parse_int_strict(val, &poly.exterior.orientation)) return fail(line_no, "invalid exterior_orientation");
      } else if (key == "interior" || key.rfind("interior_", 0) == 0) {
        SpRing h;
        h.orientation = -1;
        if (!parse_pos_list(val, &h.vertices)) return fail(line_no, "invalid interior");
        poly.interiors.push_back(std::move(h));
      } else {
        return fail(line_no, "unknown key '" + key + "' in [surface.*]");
      }
    }
  }

  *out = std::move(spec);
  return true;
}

bool load_spatial_schema_file(const std::filesystem::path& path,
                              SpatialSchemaSpec* out,
                              std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "failed to open spatial schema file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  if (!ifs.good() && !ifs.eof()) {
    if (error) *error = "failed to read spatial schema file: " + path.string();
    return false;
  }
  return parse_spatial_schema_ini(oss.str(), out, error);
}

std::string format_spatial_schema_text(const SpatialSchemaReport& report) {
  auto verdict_str = [](SpVerdict v) -> const char* {
    switch (v) {
      case SpVerdict::Valid: return "VALID";
      case SpVerdict::Warning: return "WARNING";
      case SpVerdict::Invalid: return "INVALID";
    }
    return "INVALID";
  };

  std::ostringstream oss;
  oss << "S-100 Part 7 Spatial Schema Audit\n";
  oss << "Verdict: " << verdict_str(report.verdict) << "\n";
  oss << "Dataset: " << (report.dataset_id.empty() ? "-" : report.dataset_id) << "\n";
  oss << "CRS: " << (report.crs_id.empty() ? "-" : report.crs_id) << "\n";
  oss << "DeclaredLevel: " << spatial_profile_level_name(report.declared_level) << "\n";
  oss << "AchievedLevel: " << spatial_profile_level_name(report.achieved_level) << "\n";
  oss << "Levels: L1=" << (report.meets_level1 ? "PASS" : "FAIL")
      << " L2a=" << (report.meets_level2a ? "PASS" : "FAIL")
      << " L2b=" << (report.meets_level2b ? "PASS" : "FAIL")
      << " L3a=" << (report.meets_level3a ? "PASS" : "FAIL")
      << " L3b=" << (report.meets_level3b ? "PASS" : "FAIL") << "\n";
  oss << "Primitives: points=" << report.point_count
      << " multipoints=" << report.multipoint_count
      << " curves=" << report.curve_count
      << " composites=" << report.composite_curve_count
      << " polygons=" << report.polygon_count << "\n";
  oss << "Issues: invalid=" << report.invalid_issue_count
      << " warning=" << report.warning_issue_count << "\n";
  for (const auto& d : report.diagnostics) {
    oss << "Diag [" << (d.severity == SpIssueSeverity::Invalid ? "INVALID" : "WARNING")
        << "] " << d.code << " (§" << d.clause << ") (" << d.subject << "): " << d.detail << "\n";
  }
  return oss.str();
}

} // namespace s100
