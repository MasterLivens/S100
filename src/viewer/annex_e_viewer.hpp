#pragma once

#include "s100/dataset.hpp"
#include "s100/dataset_masks.hpp"
#include "s100/dataset_render_plan.hpp"
#include "s100/exchange_set.hpp"
#include "s100/sysdb.hpp"

#include <QPainterPath>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QStringList>

#include <cmath>
#include <filesystem>
#include <functional>
#include <string>

namespace s100::viewer {

/** Parse "--bbox west,south,east,north" into a validated WGS84 Bounds. */
inline bool parse_bbox_arg(const QString& text, s100::Bounds& out, QString* err = nullptr) {
  const QStringList parts = text.split(QLatin1Char(','));
  if (parts.size() != 4) {
    if (err) *err = QStringLiteral("expected 4 comma-separated numbers: west,south,east,north");
    return false;
  }
  double v[4]{0, 0, 0, 0};
  for (int i = 0; i < 4; ++i) {
    bool ok = false;
    v[i] = parts[i].trimmed().toDouble(&ok);
    if (!ok || !std::isfinite(v[i])) {
      if (err) *err = QStringLiteral("non-numeric or non-finite bbox coordinate");
      return false;
    }
  }
  if (!(v[0] < v[2]) || !(v[1] < v[3])) {
    if (err) *err = QStringLiteral("expected west < east and south < north");
    return false;
  }
  if (v[0] < -180.0 || v[2] > 180.0 || v[1] < -90.0 || v[3] > 90.0) {
    if (err) *err = QStringLiteral("bbox coordinates out of WGS84 range");
    return false;
  }
  out.valid = true;
  out.west = v[0];
  out.south = v[1];
  out.east = v[2];
  out.north = v[3];
  return true;
}

/** Build the complement clip path for an Annex E CoverageMask (docs/viewer-annex-e-contract.md §3).
 *
 *  Starts from viewport_rect with Qt::WindingFill. For each MaskPolygon:
 *  - exterior ring (rings[0]) minus each interior hole (rings[1..]) yields the solid obscured area;
 *  - sequentially subtract each solid obscured area from clip.
 *  This guarantees interior holes stay visible and overlapping MaskPolygons remain obscured
 *  (no OddEvenFill XOR flip). */
inline QPainterPath build_mask_clip_path(
    const s100::CoverageMask& mask, const QRectF& viewport_rect,
    const std::function<QPointF(double lon, double lat)>& to_screen) {
  QPainterPath clip;
  clip.setFillRule(Qt::WindingFill);
  clip.addRect(viewport_rect);
  if (mask.empty()) return clip;

  auto ring_to_path = [&](const s100::Ring& ring) -> QPainterPath {
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    if (ring.points.size() < 3) return path;
    path.moveTo(to_screen(ring.points[0].lon, ring.points[0].lat));
    for (std::size_t i = 1; i < ring.points.size(); ++i) {
      path.lineTo(to_screen(ring.points[i].lon, ring.points[i].lat));
    }
    path.closeSubpath();
    return path;
  };

  for (const auto& mp : mask.polygons) {
    if (mp.rings.empty() || mp.rings[0].points.size() < 3) continue;
    QPainterPath poly_path = ring_to_path(mp.rings[0]);
    for (std::size_t h = 1; h < mp.rings.size(); ++h) {
      if (mp.rings[h].points.size() < 3) continue;
      QPainterPath hole_path = ring_to_path(mp.rings[h]);
      poly_path = poly_path.subtracted(hole_path);
    }
    clip = clip.subtracted(poly_path);
  }
  return clip;
}

/** Compute the union WGS84 bounds of all S-101 primary coverages in a SystemDatabase. */
inline bool compute_sysdb_union_bounds(const s100::SystemDatabase& sysdb, s100::Bounds& out) {
  out = s100::Bounds{};
  auto expand_bounds = [&](const s100::Bounds& b) {
    if (!b.valid) return;
    if (!out.valid) {
      out = b;
    } else {
      if (b.west < out.west) out.west = b.west;
      if (b.south < out.south) out.south = b.south;
      if (b.east > out.east) out.east = b.east;
      if (b.north > out.north) out.north = b.north;
    }
  };
  for (const auto& c : sysdb.coverages()) {
    if (c.product == s100::ProductId::S101 && c.primary) expand_bounds(c.bounds);
  }
  if (!out.valid) {
    for (const auto& c : sysdb.coverages()) expand_bounds(c.bounds);
  }
  return out.valid;
}

/** Load one dataset from an already-imported SystemDatabase without changing s100_core APIs. */
inline bool load_sysdb_dataset(const s100::SystemDatabase& sysdb, const std::string& dataset_key,
                               s100::Dataset& out, std::string* err = nullptr) {
  const auto* rec = sysdb.current_series(dataset_key);
  if (!rec) {
    if (err) *err = "dataset_key not found in SystemDatabase: " + dataset_key;
    return false;
  }
  const std::filesystem::path import_dir = sysdb.root() / "imports" / rec->import_id;
  s100::ExchangeCatalogue cat;
  s100::LoadError perr;
  if (!s100::parse_exchange_catalogue(import_dir, cat, &perr)) {
    if (err) *err = "parse_exchange_catalogue failed for " + dataset_key + ": " + perr.message;
    return false;
  }
  const auto series_list = s100::group_cell_series(cat);
  for (const auto& ss : series_list) {
    if (s100::exchange_member_key(ss.product, ss.cell_name) == dataset_key) {
      s100::LoadError lerr;
      s100::UpdateReport urep;
      if (!s100::open_cell_series(ss, out, &lerr, &urep, s100::security::VerifyPolicy::Off)) {
        if (err) *err = "open_cell_series failed for " + dataset_key + ": " + lerr.message;
        return false;
      }
      return true;
    }
  }
  if (err) *err = "dataset_key not present in import_id " + rec->import_id + ": " + dataset_key;
  return false;
}

}  // namespace s100::viewer
