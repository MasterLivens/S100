#pragma once

#include "s100/dataset_selection.hpp"
#include "s100/sysdb.hpp"
#include "s100/types.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

namespace s100::detail {

constexpr double kGeomEps = 1e-12;

inline int source_rank(SysdbCoverageSource s) {
  switch (s) {
    case SysdbCoverageSource::DatasetFeature:
      return 0;
    case SysdbCoverageSource::CatalogueDataCoverage:
      return 1;
    case SysdbCoverageSource::CatalogueBoundingBox:
      return 2;
    case SysdbCoverageSource::DatasetBounds:
      return 3;
  }
  return 3;
}

struct Vec2 {
  double x{0.0};
  double y{0.0};
};

struct Box2 {
  double min_x{0.0};
  double min_y{0.0};
  double max_x{0.0};
  double max_y{0.0};
  bool valid{false};
};

struct Triangle {
  Vec2 a;
  Vec2 b;
  Vec2 c;
  Box2 box;
};

struct ConvexPoly {
  std::vector<Vec2> pts;  // CCW
  Box2 box;
};

inline bool is_finite_vec(const Vec2& v) { return std::isfinite(v.x) && std::isfinite(v.y); }

inline double cross(const Vec2& a, const Vec2& b, const Vec2& c) {
  return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

inline double dist2(const Vec2& a, const Vec2& b) {
  const double dx = a.x - b.x;
  const double dy = a.y - b.y;
  return dx * dx + dy * dy;
}

inline bool same_pt(const Vec2& a, const Vec2& b, double eps = kGeomEps) {
  return std::fabs(a.x - b.x) <= eps && std::fabs(a.y - b.y) <= eps;
}

inline double signed_area(const std::vector<Vec2>& ring) {
  if (ring.size() < 3) return 0.0;
  double sum = 0.0;
  const std::size_t n = ring.size();
  for (std::size_t i = 0; i < n; ++i) {
    const Vec2& p = ring[i];
    const Vec2& q = ring[(i + 1) % n];
    sum += p.x * q.y - q.x * p.y;
  }
  return 0.5 * sum;
}

inline Box2 compute_box(const std::vector<Vec2>& pts) {
  Box2 b;
  if (pts.empty()) return b;
  b.min_x = b.max_x = pts[0].x;
  b.min_y = b.max_y = pts[0].y;
  for (std::size_t i = 1; i < pts.size(); ++i) {
    b.min_x = std::min(b.min_x, pts[i].x);
    b.max_x = std::max(b.max_x, pts[i].x);
    b.min_y = std::min(b.min_y, pts[i].y);
    b.max_y = std::max(b.max_y, pts[i].y);
  }
  b.valid = true;
  return b;
}

inline Box2 compute_tri_box(const Vec2& a, const Vec2& b, const Vec2& c) {
  Box2 box;
  box.min_x = std::min({a.x, b.x, c.x});
  box.max_x = std::max({a.x, b.x, c.x});
  box.min_y = std::min({a.y, b.y, c.y});
  box.max_y = std::max({a.y, b.y, c.y});
  box.valid = true;
  return box;
}

inline Box2 compute_tris_box(const std::vector<Triangle>& tris) {
  Box2 box;
  for (const auto& t : tris) {
    if (!box.valid) {
      box = t.box;
    } else {
      box.min_x = std::min(box.min_x, t.box.min_x);
      box.min_y = std::min(box.min_y, t.box.min_y);
      box.max_x = std::max(box.max_x, t.box.max_x);
      box.max_y = std::max(box.max_y, t.box.max_y);
    }
  }
  return box;
}

inline bool boxes_overlap(const Box2& a, const Box2& b, double eps = 0.0) {
  if (!a.valid || !b.valid) return false;
  return a.max_x >= b.min_x - eps && b.max_x >= a.min_x - eps &&
         a.max_y >= b.min_y - eps && b.max_y >= a.min_y - eps;
}

inline std::vector<Vec2> project_and_clean_ring(const Ring& ring, const ProjectionFn& proj) {
  std::vector<Vec2> out;
  out.reserve(ring.points.size());
  for (const auto& raw : ring.points) {
    const Point p = proj ? proj(raw) : raw;
    const Vec2 v{p.lon, p.lat};
    if (!is_finite_vec(v)) return {};
    if (!out.empty() && same_pt(out.back(), v)) continue;
    out.push_back(v);
  }
  while (out.size() > 1 && same_pt(out.front(), out.back())) {
    out.pop_back();
  }
  if (out.size() < 3) return {};
  return out;
}

inline std::vector<Ring> bounds_to_polygon(const Bounds& b) {
  if (!b.valid) return {};
  if (!std::isfinite(b.west) || !std::isfinite(b.south) || !std::isfinite(b.east) ||
      !std::isfinite(b.north)) {
    return {};
  }
  if (b.east <= b.west || b.north <= b.south) return {};
  Ring r;
  r.points = {
      {b.west, b.south},
      {b.east, b.south},
      {b.east, b.north},
      {b.west, b.north},
      {b.west, b.south},
  };
  return {std::move(r)};
}

inline bool point_in_triangle_inclusive(const Vec2& p, const Vec2& a, const Vec2& b, const Vec2& c,
                                        double eps = kGeomEps) {
  const double c1 = cross(a, b, p);
  const double c2 = cross(b, c, p);
  const double c3 = cross(c, a, p);
  const bool has_neg = (c1 < -eps) || (c2 < -eps) || (c3 < -eps);
  const bool has_pos = (c1 > eps) || (c2 > eps) || (c3 > eps);
  return !(has_neg && has_pos);
}

inline bool point_on_segment(const Vec2& p, const Vec2& a, const Vec2& b, double eps = kGeomEps) {
  if (p.x < std::min(a.x, b.x) - eps || p.x > std::max(a.x, b.x) + eps ||
      p.y < std::min(a.y, b.y) - eps || p.y > std::max(a.y, b.y) + eps) {
    return false;
  }
  const double seg_len = std::sqrt(dist2(a, b));
  if (seg_len <= eps) return same_pt(p, a, eps);
  return std::fabs(cross(a, b, p)) <= eps * seg_len;
}

// Even-odd ray-casting test for a simple ring.
// Returns: 0 = outside, 1 = on boundary, 2 = strictly inside.
inline int point_in_ring_classify(const Vec2& p, const std::vector<Vec2>& ring,
                                  double eps = kGeomEps) {
  const std::size_t n = ring.size();
  if (n < 3) return 0;
  bool inside = false;
  for (std::size_t i = 0; i < n; ++i) {
    const Vec2& a = ring[i];
    const Vec2& b = ring[(i + 1) % n];
    if (point_on_segment(p, a, b, eps)) return 1;
    const bool cond = (a.y > p.y) != (b.y > p.y);
    if (cond) {
      const double x_int = a.x + (p.y - a.y) * (b.x - a.x) / (b.y - a.y);
      if (p.x < x_int) inside = !inside;
    }
  }
  return inside ? 2 : 0;
}

inline bool in_cone(const Vec2& prev, const Vec2& origin, const Vec2& next, const Vec2& target) {
  const double turn = cross(prev, origin, next);
  if (turn >= 0.0) {
    return cross(prev, origin, target) >= -kGeomEps && cross(origin, next, target) >= -kGeomEps;
  }
  return !(cross(prev, origin, target) < -kGeomEps && cross(origin, next, target) < -kGeomEps);
}

inline bool splice_hole(std::vector<Vec2>& outer, const std::vector<Vec2>& hole) {
  if (outer.size() < 3 || hole.size() < 3) return false;

  std::size_t m_idx = 0;
  for (std::size_t i = 1; i < hole.size(); ++i) {
    if (hole[i].x > hole[m_idx].x ||
        (hole[i].x == hole[m_idx].x && hole[i].y > hole[m_idx].y)) {
      m_idx = i;
    }
  }
  const Vec2 M = hole[m_idx];

  const std::size_t n = outer.size();
  double best_ix = std::numeric_limits<double>::infinity();
  bool found_hit = false;
  bool hit_is_vertex = false;
  std::size_t best_p_idx = 0;
  Vec2 best_I{0.0, M.y};

  for (std::size_t i = 0; i < n; ++i) {
    const std::size_t j = (i + 1) % n;
    const Vec2& A = outer[i];
    const Vec2& B = outer[j];
    if (A.x < M.x - kGeomEps && B.x < M.x - kGeomEps) continue;

    if (A.y <= M.y + kGeomEps && B.y >= M.y - kGeomEps && B.y > A.y + kGeomEps) {
      const double t = (M.y - A.y) / (B.y - A.y);
      if (t < -kGeomEps || t > 1.0 + kGeomEps) continue;
      const double ix = A.x + std::clamp(t, 0.0, 1.0) * (B.x - A.x);
      if (ix < M.x - kGeomEps) continue;
      if (ix < best_ix - kGeomEps) {
        best_ix = ix;
        best_I = {ix, M.y};
        found_hit = true;
        if (std::fabs(t) <= kGeomEps) {
          hit_is_vertex = true;
          best_p_idx = i;
        } else if (std::fabs(t - 1.0) <= kGeomEps) {
          hit_is_vertex = true;
          best_p_idx = j;
        } else {
          hit_is_vertex = false;
          best_p_idx = (A.x > B.x) ? i : j;
        }
      }
    } else if (std::fabs(A.y - M.y) <= kGeomEps && A.x >= M.x - kGeomEps) {
      if (A.x < best_ix - kGeomEps) {
        const Vec2& prev = outer[(i + n - 1) % n];
        const Vec2& next = outer[j];
        if (in_cone(prev, A, next, M)) {
          best_ix = A.x;
          best_I = A;
          found_hit = true;
          hit_is_vertex = true;
          best_p_idx = i;
        }
      }
    }
  }

  if (!found_hit) return false;

  std::size_t bridge_idx = best_p_idx;
  if (!hit_is_vertex) {
    const Vec2 P = outer[best_p_idx];
    bool found_reflex = false;
    double best_angle = std::numeric_limits<double>::infinity();
    double best_d2 = std::numeric_limits<double>::infinity();
    std::size_t best_r_idx = bridge_idx;

    for (std::size_t i = 0; i < n; ++i) {
      const Vec2& R = outer[i];
      if (same_pt(R, M) || same_pt(R, P)) continue;
      const Vec2& prev = outer[(i + n - 1) % n];
      const Vec2& next = outer[(i + 1) % n];
      if (cross(prev, R, next) > kGeomEps) continue;
      if (!point_in_triangle_inclusive(R, M, best_I, P)) continue;
      if (!in_cone(prev, R, next, M)) continue;
      const double ang = std::fabs(std::atan2(R.y - M.y, R.x - M.x));
      const double d2 = dist2(M, R);
      if (!found_reflex || ang < best_angle - kGeomEps ||
          (std::fabs(ang - best_angle) <= kGeomEps && d2 < best_d2)) {
        found_reflex = true;
        best_angle = ang;
        best_d2 = d2;
        best_r_idx = i;
      }
    }
    if (found_reflex) {
      bridge_idx = best_r_idx;
    }
  }

  const Vec2 target_v = outer[bridge_idx];
  if (!in_cone(outer[(bridge_idx + n - 1) % n], target_v, outer[(bridge_idx + 1) % n], M)) {
    for (std::size_t i = 0; i < n; ++i) {
      if (!same_pt(outer[i], target_v)) continue;
      if (in_cone(outer[(i + n - 1) % n], outer[i], outer[(i + 1) % n], M)) {
        bridge_idx = i;
        break;
      }
    }
  }

  std::vector<Vec2> merged;
  merged.reserve(n + hole.size() + 2);
  for (std::size_t i = 0; i <= bridge_idx; ++i) {
    merged.push_back(outer[i]);
  }
  const std::size_t hn = hole.size();
  for (std::size_t k = 0; k < hn; ++k) {
    merged.push_back(hole[(m_idx + k) % hn]);
  }
  merged.push_back(hole[m_idx]);
  for (std::size_t i = bridge_idx; i < n; ++i) {
    merged.push_back(outer[i]);
  }
  outer = std::move(merged);
  return true;
}

inline std::vector<Triangle> ear_clip_ccw(std::vector<Vec2> poly, double area_eps) {
  std::vector<Triangle> tris;
  if (poly.size() < 3) return tris;

  const std::size_t n0 = poly.size();
  std::vector<std::size_t> prev(n0), next(n0);
  std::vector<bool> alive(n0, true);
  for (std::size_t i = 0; i < n0; ++i) {
    prev[i] = (i + n0 - 1) % n0;
    next[i] = (i + 1) % n0;
  }

  std::size_t remaining = n0;
  std::size_t curr = 0;

  auto remove_vertex = [&](std::size_t idx) {
    alive[idx] = false;
    next[prev[idx]] = next[idx];
    prev[next[idx]] = prev[idx];
    --remaining;
  };

  {
    std::size_t steps = 0;
    while (remaining > 3 && steps < remaining) {
      const std::size_t nx = next[curr];
      if (same_pt(poly[curr], poly[nx])) {
        remove_vertex(curr);
        curr = nx;
        steps = 0;
      } else {
        curr = nx;
        ++steps;
      }
    }
  }

  auto is_ear = [&](std::size_t idx, bool strict) -> bool {
    const std::size_t pi = prev[idx];
    const std::size_t ni = next[idx];
    const Vec2& a = poly[pi];
    const Vec2& b = poly[idx];
    const Vec2& c = poly[ni];
    const double cr = cross(a, b, c);
    if (strict) {
      if (cr <= area_eps) return false;
    } else {
      if (cr < -area_eps) return false;
    }
    const Box2 tbox = compute_tri_box(a, b, c);
    for (std::size_t v = next[ni]; v != pi; v = next[v]) {
      const Vec2& p = poly[v];
      if (p.x < tbox.min_x - kGeomEps || p.x > tbox.max_x + kGeomEps ||
          p.y < tbox.min_y - kGeomEps || p.y > tbox.max_y + kGeomEps) {
        continue;
      }
      if (same_pt(p, a) || same_pt(p, b) || same_pt(p, c)) continue;
      if (point_in_triangle_inclusive(p, a, b, c)) return false;
    }
    return true;
  };

  std::size_t guard = remaining * remaining + 16;
  while (remaining > 3 && guard-- > 0) {
    bool clipped = false;
    std::size_t it = curr;
    for (std::size_t k = 0; k < remaining; ++k) {
      if (is_ear(it, true)) {
        const Vec2& a = poly[prev[it]];
        const Vec2& b = poly[it];
        const Vec2& c = poly[next[it]];
        if (0.5 * cross(a, b, c) > area_eps) {
          tris.push_back({a, b, c, compute_tri_box(a, b, c)});
        }
        curr = next[it];
        remove_vertex(it);
        clipped = true;
        break;
      }
      it = next[it];
    }
    if (clipped) continue;

    it = curr;
    for (std::size_t k = 0; k < remaining; ++k) {
      const double cr = cross(poly[prev[it]], poly[it], poly[next[it]]);
      if (std::fabs(cr) <= area_eps && is_ear(it, false)) {
        curr = next[it];
        remove_vertex(it);
        clipped = true;
        break;
      }
      it = next[it];
    }
    if (!clipped) break;
  }

  if (remaining == 3) {
    const Vec2& a = poly[prev[curr]];
    const Vec2& b = poly[curr];
    const Vec2& c = poly[next[curr]];
    if (0.5 * cross(a, b, c) > area_eps) {
      tris.push_back({a, b, c, compute_tri_box(a, b, c)});
    }
  }
  return tris;
}

inline std::vector<Triangle> triangulate_polygon_with_holes(const std::vector<Ring>& rings,
                                                            const ProjectionFn& proj,
                                                            double area_eps) {
  if (rings.empty()) return {};
  std::vector<Vec2> outer = project_and_clean_ring(rings[0], proj);
  if (outer.size() < 3) return {};
  double outer_area = signed_area(outer);
  if (std::fabs(outer_area) <= area_eps) return {};
  if (outer_area < 0.0) {
    std::reverse(outer.begin(), outer.end());
  }

  struct HoleEntry {
    std::vector<Vec2> pts;
    double max_x{0.0};
    double max_y{0.0};
  };
  std::vector<HoleEntry> holes;
  for (std::size_t i = 1; i < rings.size(); ++i) {
    std::vector<Vec2> h = project_and_clean_ring(rings[i], proj);
    if (h.size() < 3) continue;
    double ha = signed_area(h);
    if (std::fabs(ha) <= area_eps) continue;
    if (ha > 0.0) {
      std::reverse(h.begin(), h.end());
    }
    double mx = h[0].x;
    double my = h[0].y;
    for (std::size_t k = 1; k < h.size(); ++k) {
      if (h[k].x > mx || (h[k].x == mx && h[k].y > my)) {
        mx = h[k].x;
        my = h[k].y;
      }
    }
    holes.push_back({std::move(h), mx, my});
  }

  std::sort(holes.begin(), holes.end(), [](const HoleEntry& a, const HoleEntry& b) {
    if (a.max_x != b.max_x) return a.max_x > b.max_x;
    return a.max_y > b.max_y;
  });

  for (const auto& h : holes) {
    splice_hole(outer, h.pts);
  }

  return ear_clip_ccw(std::move(outer), area_eps);
}

inline std::vector<Vec2> clip_convex_halfplane(const std::vector<Vec2>& poly, const Vec2& e0,
                                               const Vec2& e1, bool keep_left) {
  std::vector<Vec2> out;
  if (poly.size() < 3) return out;
  const double sign = keep_left ? 1.0 : -1.0;

  auto side = [&](const Vec2& p) { return sign * cross(e0, e1, p); };
  auto push_unique = [&](const Vec2& p) {
    if (out.empty() || !same_pt(out.back(), p)) out.push_back(p);
  };

  const std::size_t n = poly.size();
  for (std::size_t i = 0; i < n; ++i) {
    const Vec2& A = poly[i];
    const Vec2& B = poly[(i + 1) % n];
    const double dA = side(A);
    const double dB = side(B);
    const bool inA = dA >= -kGeomEps;
    const bool inB = dB >= -kGeomEps;

    if (inA && inB) {
      push_unique(B);
    } else if (inA && !inB) {
      const double denom = dA - dB;
      if (std::fabs(denom) > 1e-18) {
        const double t = std::clamp(dA / denom, 0.0, 1.0);
        push_unique({A.x + t * (B.x - A.x), A.y + t * (B.y - A.y)});
      }
    } else if (!inA && inB) {
      const double denom = dA - dB;
      if (std::fabs(denom) > 1e-18) {
        const double t = std::clamp(dA / denom, 0.0, 1.0);
        push_unique({A.x + t * (B.x - A.x), A.y + t * (B.y - A.y)});
      }
      push_unique(B);
    }
  }

  while (out.size() > 1 && same_pt(out.front(), out.back())) {
    out.pop_back();
  }
  if (out.size() < 3) out.clear();
  return out;
}

inline double subtract_triangle_from_convex(const ConvexPoly& poly, const Triangle& tri,
                                            double piece_eps,
                                            std::vector<ConvexPoly>& out_remaining) {
  if (!boxes_overlap(poly.box, tri.box)) {
    out_remaining.push_back(poly);
    return 0.0;
  }

  const Vec2 edges[3][2] = {
      {tri.a, tri.b},
      {tri.b, tri.c},
      {tri.c, tri.a},
  };

  std::vector<Vec2> inside = poly.pts;
  std::vector<ConvexPoly> outside_pieces;
  outside_pieces.reserve(3);

  for (int e = 0; e < 3; ++e) {
    if (inside.size() < 3) break;
    std::vector<Vec2> out_part = clip_convex_halfplane(inside, edges[e][0], edges[e][1], false);
    if (out_part.size() >= 3 && signed_area(out_part) > piece_eps) {
      Box2 b = compute_box(out_part);
      outside_pieces.push_back({std::move(out_part), b});
    }
    inside = clip_convex_halfplane(inside, edges[e][0], edges[e][1], true);
  }

  const double inter_area = (inside.size() >= 3) ? signed_area(inside) : 0.0;
  if (inter_area <= piece_eps) {
    out_remaining.push_back(poly);
    return 0.0;
  }

  for (auto& piece : outside_pieces) {
    out_remaining.push_back(std::move(piece));
  }
  return inter_area;
}

inline double subtract_triangles(std::vector<ConvexPoly>& remaining,
                                 const std::vector<Triangle>& tris, double piece_eps) {
  double total_inter = 0.0;
  for (const auto& tri : tris) {
    if (remaining.empty()) break;
    std::vector<ConvexPoly> next;
    next.reserve(remaining.size() + 4);
    for (const auto& poly : remaining) {
      total_inter += subtract_triangle_from_convex(poly, tri, piece_eps, next);
    }
    remaining = std::move(next);
  }
  return total_inter;
}

inline double total_area(const std::vector<ConvexPoly>& polys) {
  double sum = 0.0;
  for (const auto& p : polys) {
    sum += signed_area(p.pts);
  }
  return sum;
}

inline double total_tris_area(const std::vector<Triangle>& tris) {
  double sum = 0.0;
  for (const auto& t : tris) {
    sum += 0.5 * cross(t.a, t.b, t.c);
  }
  return sum;
}

inline double triangles_intersection_area(const std::vector<Triangle>& a,
                                          const std::vector<Triangle>& b, double piece_eps) {
  if (a.empty() || b.empty()) return 0.0;
  double total = 0.0;
  for (const auto& ta : a) {
    std::vector<ConvexPoly> rem;
    rem.push_back({{ta.a, ta.b, ta.c}, ta.box});
    for (const auto& tb : b) {
      if (rem.empty()) break;
      if (!boxes_overlap(ta.box, tb.box)) continue;
      std::vector<ConvexPoly> next;
      next.reserve(rem.size() + 3);
      for (const auto& poly : rem) {
        total += subtract_triangle_from_convex(poly, tb, piece_eps, next);
      }
      rem = std::move(next);
    }
  }
  return total;
}

inline double triangles_union_area(const std::vector<std::vector<Triangle>>& polys,
                                   const std::vector<Box2>& boxes, double piece_eps) {
  double area = 0.0;
  for (std::size_t i = 0; i < polys.size(); ++i) {
    if (polys[i].empty()) continue;
    std::vector<ConvexPoly> rem;
    rem.reserve(polys[i].size());
    for (const auto& t : polys[i]) {
      rem.push_back({{t.a, t.b, t.c}, t.box});
    }
    for (std::size_t j = 0; j < i && !rem.empty(); ++j) {
      if (polys[j].empty() || !boxes_overlap(boxes[i], boxes[j])) continue;
      subtract_triangles(rem, polys[j], piece_eps);
    }
    area += total_area(rem);
  }
  return area;
}

}  // namespace s100::detail
