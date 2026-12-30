#include "annex_e_viewer.hpp"
#include "s100/dataset_masks.hpp"
#include "s100/dataset_render_plan.hpp"
#include "s100/overscale_nodata.hpp"
#include "s100/sysdb_overlays.hpp"
#include "s100/enhanced_safety_contour.hpp"
#include "s100/water_level_adjustment.hpp"
#include "s100/date_dependent.hpp"
#include "s100/gridded_temporal_thinning.hpp"
#include "s100/navwarn_manager.hpp"
#include "s100/imo_legend.hpp"
#include "s100/update_status_report.hpp"
#include "s100/update_review.hpp"
#include "s100/graphical_index.hpp"
#include "s100/alerts.hpp"
#include "s100/display_calibration.hpp"
#include "s100/support_files.hpp"
#include "s100/tidal_stream_panel.hpp"
#include "s100/catalogue_registry.hpp"
#include "s100/context_parameters.hpp"
#include "s100/dataset_overlaps.hpp"
#include "s100/projected_data.hpp"
#include "s100/dual_fuel.hpp"
#include "s100/language_selection.hpp"
#include "s100/official_priority.hpp"
#include "s100/data_limits.hpp"
#include "s100/pick_governance.hpp"
#include "s100/wla_route.hpp"
#include "s100/check_area_extension.hpp"
#include "s100/import_sse.hpp"
#include "s100/colour_tolerance.hpp"
#include "s100/physical_display.hpp"
#include "s100/manual_update_catalogue.hpp"
#include "s100/display_controls.hpp"
#include "s100/dataset_updating.hpp"
#include "s100/interoperability_catalogue.hpp"
#include "s100/language_packs.hpp"
#include "s100/online_data_exchange.hpp"
#include "s100/data_quality.hpp"
#include "s100/crs.hpp"
#include "s100/data_protection_permits.hpp"
#include "s100/gml_data_format.hpp"
#include "s100/imagery_gridded_metadata.hpp"
#include "s100/core_metadata.hpp"
#include "s100/spatial_schema.hpp"
#include "s100/gfm.hpp"
#include "s100/imagery_gridded_data.hpp"
#include "s100/conceptual_schema.hpp"
#include "s100/product_specifications.hpp"
#include "s100/register_management.hpp"
#include "s100/concept_data_dictionary.hpp"
#include "s100/portrayal_register.hpp"
#include "s100/maintenance_procedures.hpp"
#include "s100/harmonised_portrayal.hpp"
#include "s100/geodetic_accuracy.hpp"
#include "s100/invalid_features.hpp"
#include "s100/largest_scale_hazards.hpp"
#include "s100/polar_regions.hpp"
#include "s100/special_conditions.hpp"
#include "s100/safety_contour_detection.hpp"
#include "s100/dual_fuel_testing.hpp"
#include "s100/safety_contour_wla.hpp"
#include "s100/mariner_selections.hpp"
#include "s100/safety_contour_display.hpp"
#include "s100/safety_depth_shallow_labels.hpp"
#include "s100/scale_nav_purpose.hpp"
#include "s100/wla_display_operation.hpp"
#include "s100/mode_orientation_bars.hpp"
#include "s100/symbols_redraw_legend.hpp"
#include <QFrame>
#include <QHeaderView>
#include <QScrollArea>
#include <QTableWidget>
#include <QShortcut>
#include "s100/sysdb_pick_report.hpp"
#include "s100/dataset_selection.hpp"
#include "s100/s100.hpp"
#include "s100/sysdb.hpp"
#include "s100/text_size.hpp"

#include <QApplication>
#include <set>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QFile>
#include <QFileDialog>
#include <QPushButton>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QHash>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QAction>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QMainWindow>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QSlider>
#include <QPainterPath>
#include <QPen>
#include <QSvgRenderer>
#include <QPlainTextEdit>
#include <QSplitter>
#include <QStatusBar>
#include <QStyle>
#include <QStyleFactory>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <QXmlStreamReader>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifndef S100_DEFAULT_FC
#define S100_DEFAULT_FC ""
#endif
#ifndef S100_DEFAULT_PC
#define S100_DEFAULT_PC ""
#endif
#ifndef S100_DEFAULT_S102_FC
#define S100_DEFAULT_S102_FC ""
#endif
#ifndef S100_DEFAULT_S102_PC
#define S100_DEFAULT_S102_PC ""
#endif
#ifndef S100_DEFAULT_S111_FC
#define S100_DEFAULT_S111_FC ""
#endif
#ifndef S100_DEFAULT_S111_PC
#define S100_DEFAULT_S111_PC ""
#endif
#ifndef S100_DEFAULT_S124_FC
#define S100_DEFAULT_S124_FC ""
#endif

#ifndef S100_DEFAULT_S124_PC
#define S100_DEFAULT_S124_PC ""
#endif

namespace {

static QString catalogue_qstring(const char* rel) {
  if (!rel || !*rel) return {};
  return QString::fromStdString(s100::catalogue_path(rel).string());
}
static std::string catalogue_stdstring(const char* rel) {
  if (!rel || !*rel) return {};
  return s100::catalogue_path(rel).string();
}


namespace fs = std::filesystem;

QPointF project(const QRectF& rect, double west, double south, double east, double north,
                double lon, double lat) {
  const qreal u = static_cast<qreal>((lon - west) / (east - west));
  const qreal v = static_cast<qreal>((north - lat) / (north - south));
  return QPointF(rect.left() + u * rect.width(), rect.top() + v * rect.height());
}

/** Named palette (Day / Dusk / Night) from PC ColorProfiles/colorProfile.xml — sRGB only.
 *  Token→RGB only; DrawingInstructions keep token names. */
struct ColorPalette {
  QHash<QString, QColor> by_token;

  QColor get(const std::string& token, const QColor& fallback = QColor(128, 128, 128)) const {
    const auto it = by_token.constFind(QString::fromStdString(token));
    return it == by_token.cend() ? fallback : *it;
  }

  QColor get_alpha(const std::string& token, double transparency,
                   const QColor& fallback = QColor(128, 128, 128)) const {
    QColor c = get(token, fallback);
    // Part 9a transparency: 0 = opaque, 1 = fully transparent.
    const double t = std::clamp(transparency, 0.0, 1.0);
    c.setAlphaF(1.0 - t);
    return c;
  }
};

bool load_palette(const fs::path& color_profile_xml, const QString& palette_name, ColorPalette& out,
                  QString* err = nullptr) {
  QFile f(QString::fromStdString(color_profile_xml.string()));
  if (!f.open(QIODevice::ReadOnly)) {
    if (err) *err = QString("cannot open %1").arg(f.fileName());
    return false;
  }
  QXmlStreamReader xml(&f);
  bool in_wanted = false;
  QString cur_token;
  int r = -1, g = -1, b = -1;
  while (!xml.atEnd()) {
    xml.readNext();
    if (xml.isStartElement()) {
      const auto n = xml.name();
      if (n == QLatin1String("palette")) {
        in_wanted = xml.attributes().value("name") == palette_name;
      } else if (in_wanted && n == QLatin1String("item")) {
        cur_token = xml.attributes().value("token").toString();
        r = g = b = -1;
      } else if (in_wanted && !cur_token.isEmpty()) {
        if (n == QLatin1String("red")) r = xml.readElementText().toInt();
        else if (n == QLatin1String("green")) g = xml.readElementText().toInt();
        else if (n == QLatin1String("blue")) b = xml.readElementText().toInt();
      }
    } else if (xml.isEndElement()) {
      if (xml.name() == QLatin1String("item") && in_wanted && !cur_token.isEmpty() &&
          r >= 0 && g >= 0 && b >= 0) {
        out.by_token.insert(cur_token, QColor(r, g, b));
        cur_token.clear();
      } else if (xml.name() == QLatin1String("palette")) {
        in_wanted = false;
      }
    }
  }
  if (xml.hasError()) {
    if (err) *err = xml.errorString();
    return false;
  }
  if (out.by_token.isEmpty()) {
    if (err) *err = QString("palette '%1' empty or missing").arg(palette_name);
    return false;
  }
  return true;
}

/** Named line style (ACHARE51 etc.): colour + width from LineStyles/*.xml. */
struct NamedLineStyle {
  double width_mm{0.32};
  std::string colour{"CHGRD"};
  bool has_dash{false};
};

NamedLineStyle load_named_line_style(const fs::path& line_styles_dir, const std::string& ref) {
  NamedLineStyle out;
  if (ref.empty() || ref == "_simple_") return out;
  const fs::path path = line_styles_dir / (ref + ".xml");
  QFile f(QString::fromStdString(path.string()));
  if (!f.open(QIODevice::ReadOnly)) return out;
  QXmlStreamReader xml(&f);
  bool in_pen = false;
  while (!xml.atEnd()) {
    xml.readNext();
    if (xml.isStartElement()) {
      const auto n = xml.name();
      if (n == QLatin1String("pen")) {
        in_pen = true;
        const auto w = xml.attributes().value("width");
        if (!w.isEmpty()) out.width_mm = w.toDouble();
      } else if (in_pen && n == QLatin1String("color")) {
        out.colour = xml.readElementText().toStdString();
      } else if (n == QLatin1String("dash")) {
        out.has_dash = true;
      }
    } else if (xml.isEndElement() && xml.name() == QLatin1String("pen")) {
      in_pen = false;
    }
  }
  return out;
}

/** CoverageFill bands from CoverageColor + LookupEntry state (S-102 PC). */
struct CoverageBand {
  std::string token;
  double transparency{0};
  bool has_lo{false};
  bool has_hi{false};
  double lo{0};
  double hi{0};
  enum class Interval { LtSemi, GeLt, GeSemi, Unknown } interval{Interval::Unknown};

  bool matches(float depth) const {
    switch (interval) {
      case Interval::LtSemi:
        return has_hi && depth < hi;
      case Interval::GeLt:
        return (!has_lo || depth >= lo) && (!has_hi || depth < hi);
      case Interval::GeSemi:
        return has_lo && depth >= lo;
      default:
        return false;
    }
  }
};

std::vector<CoverageBand> parse_coverage_bands(const s100::DrawingInstruction& di) {
  std::vector<CoverageBand> bands;
  std::string cur_token;
  double cur_tr = 0;
  auto split_csv = [](const std::string& s) {
    std::vector<std::string> parts;
    std::string cur;
    for (char c : s) {
      if (c == ',') {
        parts.push_back(cur);
        cur.clear();
      } else {
        cur.push_back(c);
      }
    }
    parts.push_back(cur);
    return parts;
  };
  for (const auto& el : di.coverage_state) {
    const auto colon = el.find(':');
    if (colon == std::string::npos) continue;
    const std::string cmd = el.substr(0, colon);
    const std::string rest = el.substr(colon + 1);
    const auto parts = split_csv(rest);
    if (cmd == "CoverageColor" && !parts.empty()) {
      cur_token = parts[0];
      cur_tr = parts.size() > 1 && !parts[1].empty() ? std::stod(parts[1]) : 0.0;
    } else if (cmd == "LookupEntry" && parts.size() >= 4 && !cur_token.empty()) {
      CoverageBand b;
      b.token = cur_token;
      b.transparency = cur_tr;
      if (!parts[1].empty()) {
        b.has_lo = true;
        b.lo = std::stod(parts[1]);
      }
      if (!parts[2].empty()) {
        b.has_hi = true;
        b.hi = std::stod(parts[2]);
      }
      const std::string& kind = parts[3];
      if (kind == "ltSemiInterval") b.interval = CoverageBand::Interval::LtSemi;
      else if (kind == "geLtInterval") b.interval = CoverageBand::Interval::GeLt;
      else if (kind == "geSemiInterval") b.interval = CoverageBand::Interval::GeSemi;
      bands.push_back(std::move(b));
    }
  }
  return bands;
}

/** PC AreaFills/<ref>.xml — S-100 symbolFill (v1/v2 lattice in mm).
 *  S-101 PC 2.0.0 ships only symbolFill; pixmapFill / hatchFill are not present. */
struct AreaFillDef {
  enum class Kind { None, SymbolFill };
  Kind kind{Kind::None};
  std::string symbol_ref;
  std::string area_crs{"GlobalGeometry"};  // GlobalGeometry | LocalGeometry
  double v1x{0}, v1y{0}, v2x{0}, v2y{0};
  bool clip_symbols{true};
};

AreaFillDef load_area_fill(const fs::path& area_fills_dir, const std::string& ref) {
  AreaFillDef out;
  if (ref.empty()) return out;
  const fs::path path = area_fills_dir / (ref + ".xml");
  QFile f(QString::fromStdString(path.string()));
  if (!f.open(QIODevice::ReadOnly)) return out;
  QXmlStreamReader xml(&f);
  int v_slot = 0;  // 1 = inside v1, 2 = inside v2
  while (!xml.atEnd()) {
    xml.readNext();
    if (xml.isStartElement()) {
      const auto n = xml.name();
      if (n == QLatin1String("symbolFill")) {
        out.kind = AreaFillDef::Kind::SymbolFill;
      } else if (n == QLatin1String("areaCRS")) {
        out.area_crs = xml.readElementText().trimmed().toStdString();
      } else if (n == QLatin1String("symbol")) {
        out.symbol_ref = xml.attributes().value("reference").toString().toStdString();
      } else if (n == QLatin1String("clipSymbols")) {
        const auto t = xml.readElementText().trimmed();
        out.clip_symbols = (t != QLatin1String("false") && t != QLatin1String("0"));
      } else if (n == QLatin1String("v1")) {
        v_slot = 1;
      } else if (n == QLatin1String("v2")) {
        v_slot = 2;
      } else if (n == QLatin1String("x") && v_slot) {
        const double v = xml.readElementText().toDouble();
        if (v_slot == 1) out.v1x = v;
        else out.v2x = v;
      } else if (n == QLatin1String("y") && v_slot) {
        const double v = xml.readElementText().toDouble();
        if (v_slot == 1) out.v1y = v;
        else out.v2y = v;
      }
    } else if (xml.isEndElement()) {
      if (xml.name() == QLatin1String("v1") || xml.name() == QLatin1String("v2")) v_slot = 0;
    }
  }
  if (out.symbol_ref.empty()) out.kind = AreaFillDef::Kind::None;
  return out;
}

qreal mm_to_px(const QPaintDevice* dev, double mm) {
  const qreal dpi = dev ? static_cast<qreal>(dev->logicalDpiX()) : 96.0;
  return static_cast<qreal>(s100::mm_to_px(mm, static_cast<double>(dpi)));
}


/** View scale denominator 1:N from current geographic extent and widget width.
 *  SOURCE (IHO-style): assume 0.28 mm pixel; metres-per-pixel at mid-latitude
 *  mpp = (east-west deg) * 111320 * cos(mid_lat_rad) / width_px;
 *  view_scale_denom = round(mpp / 0.00028). Override with --view-scale. */
long compute_view_scale_denom(double west, double south, double east, double north, int width_px) {
  if (width_px <= 0) return 0;
  const double mid_lat = (south + north) * 0.5;
  const double deg_lon = east - west;
  if (!(deg_lon > 0.0)) return 0;
  constexpr double kMetresPerDegLonEq = 111320.0;
  constexpr double kPixelMetres = 0.00028;  // 0.28 mm
  const double mpp = deg_lon * kMetresPerDegLonEq * std::cos(mid_lat * 3.14159265358979323846 / 180.0) /
                     static_cast<double>(width_px);
  if (!(mpp > 0.0) || !(kPixelMetres > 0.0)) return 0;
  const long n = static_cast<long>(std::llround(mpp / kPixelMetres));
  return n > 0 ? n : 0;
}

/** Rewrite S-100 PC SVG so QtSvg sees Day (or active) palette colours.
 *  Official Symbols/*.svg use external daySvgStyle.css class tokens (fCHBLK / sCHBLK);
 *  catalogues must stay untouched — we inject an embedded <style> at load time AND promote
 *  colour class tokens to presentation attributes. Qt Svg Tiny reliably honours fill=/stroke=
 *  attributes; stroke via CSS class alone is not applied (DIAMOND1P etc. would be invisible). */
QByteArray remap_symbol_svg(const QByteArray& raw, const ColorPalette& palette) {
  QByteArray out = raw;
  // Drop xml-stylesheet PI pointing at day/dusk/night CSS (not loaded by QSvgRenderer).
  const int pi = out.indexOf("<?xml-stylesheet");
  if (pi >= 0) {
    const int pe = out.indexOf("?>", pi);
    if (pe > pi) out.remove(pi, pe - pi + 2);
  }

  // Promote fTOKEN / sTOKEN class names to fill="/stroke=" presentation attributes.
  QByteArray promoted;
  promoted.reserve(out.size() + 256);
  int i = 0;
  while (i < out.size()) {
    if (out[i] != '<') {
      promoted.append(out[i]);
      ++i;
      continue;
    }
    if (i + 1 < out.size() && (out[i + 1] == '/' || out[i + 1] == '!' || out[i + 1] == '?')) {
      const int tend = out.indexOf('>', i);
      if (tend < 0) {
        promoted.append(out.mid(i));
        break;
      }
      promoted.append(out.mid(i, tend - i + 1));
      i = tend + 1;
      continue;
    }
    const int tend = out.indexOf('>', i);
    if (tend < 0) {
      promoted.append(out.mid(i));
      break;
    }
    QByteArray tag = out.mid(i, tend - i + 1);
    const int class_key = tag.indexOf("class=\"");
    if (class_key >= 0) {
      const int c0 = class_key + 7;
      const int c1 = tag.indexOf('"', c0);
      if (c1 > c0) {
        const QByteArray classes = tag.mid(c0, c1 - c0);
        const QList<QByteArray> parts = classes.split(' ');
        QByteArray fill_hex;
        QByteArray stroke_hex;
        bool fill_none = false;
        for (const QByteArray& part : parts) {
          if (part == "f0") {
            fill_none = true;
          } else if (part.startsWith('f') && part.size() > 1) {
            const auto it = palette.by_token.constFind(QString::fromUtf8(part.mid(1)));
            if (it != palette.by_token.cend()) fill_hex = it.value().name(QColor::HexRgb).toLatin1();
          } else if (part.startsWith('s') && part.size() > 1 && part != "sl") {
            const auto it = palette.by_token.constFind(QString::fromUtf8(part.mid(1)));
            if (it != palette.by_token.cend()) stroke_hex = it.value().name(QColor::HexRgb).toLatin1();
          }
        }
        QByteArray inject;
        if (fill_none && !tag.contains("fill=")) inject += " fill=\"none\"";
        if (!fill_hex.isEmpty() && !tag.contains("fill=")) {
          inject += " fill=\"";
          inject += fill_hex;
          inject += "\"";
        }
        if (!stroke_hex.isEmpty() && !tag.contains("stroke=")) {
          inject += " stroke=\"";
          inject += stroke_hex;
          inject += "\"";
        }
        if (!inject.isEmpty()) {
          if (tag.endsWith("/>"))
            tag.insert(tag.size() - 2, inject);
          else
            tag.insert(tag.size() - 1, inject);
        }
      }
    }
    promoted.append(tag);
    i = tend + 1;
  }
  out = std::move(promoted);

  QByteArray style;
  style += "<style type=\"text/css\">";
  style += ".layout{display:none}";  // symbolBox / svgBox / pivotPoint
  style += ".f0{fill:none}";
  style += ".sl{stroke-linecap:round;stroke-linejoin:round}";
  for (auto it = palette.by_token.constBegin(); it != palette.by_token.constEnd(); ++it) {
    const QByteArray tok = it.key().toUtf8();
    const QByteArray hex = it.value().name(QColor::HexRgb).toLatin1();  // #rrggbb
    style += ".f";
    style += tok;
    style += "{fill:";
    style += hex;
    style += "}";
    style += ".s";
    style += tok;
    style += "{stroke:";
    style += hex;
    style += "}";
  }
  style += "</style>";
  const int svg = out.indexOf("<svg");
  if (svg < 0) return out;
  const int gt = out.indexOf('>', svg);
  if (gt < 0) return out;
  out.insert(gt + 1, style);
  return out;
}

/** Cached QSvgRenderer per symbol_ref (palette baked into remapped SVG). */
struct SymbolCache {
  const ColorPalette* palette{nullptr};
  fs::path symbols_dir;
  std::unordered_map<std::string, std::unique_ptr<QSvgRenderer>> by_ref;
  // Rasterized pattern tiles for AreaFill symbolFill (keyed by symbol_ref + px size).
  std::unordered_map<std::string, QImage> tile_by_key;
  // Negative cache: missing / invalid files — do not retry every paint.
  std::unordered_map<std::string, bool> missing;
  std::size_t errors{0};  // missing / invalid symbol files reported (once per ref)

  void reset(const ColorPalette* pal, fs::path dir) {
    palette = pal;
    symbols_dir = std::move(dir);
    by_ref.clear();
    tile_by_key.clear();
    missing.clear();
  }

  QSvgRenderer* get(const std::string& ref) {
    if (ref.empty() || !palette || symbols_dir.empty()) return nullptr;
    if (auto it = by_ref.find(ref); it != by_ref.end()) return it->second.get();
    if (missing.count(ref)) return nullptr;
    const fs::path path = symbols_dir / (ref + ".svg");
    QFile f(QString::fromStdString(path.string()));
    if (!f.open(QIODevice::ReadOnly)) {
      // Missing symbol is an error, not a silent drop (docs/bridge-render-contract.md hook 4).
      qWarning("error: symbol '%s' missing: %s", ref.c_str(), path.string().c_str());
      ++errors;
      missing[ref] = true;
      return nullptr;
    }
    const QByteArray remapped = remap_symbol_svg(f.readAll(), *palette);
    auto renderer = std::make_unique<QSvgRenderer>();
    if (!renderer->load(remapped) || !renderer->isValid()) {
      qWarning("error: symbol '%s' invalid SVG: %s", ref.c_str(), path.string().c_str());
      ++errors;
      missing[ref] = true;
      return nullptr;
    }
    QSvgRenderer* raw = renderer.get();
    by_ref.emplace(ref, std::move(renderer));
    return raw;
  }

  /** Rasterize Symbols/<ref>.svg at current mm→px scale for area-fill stamping. */
  const QImage* pattern_tile(const std::string& ref, qreal mm_px, QRectF* view_box_out) {
    QSvgRenderer* svg = get(ref);
    if (!svg) return nullptr;
    const QRectF vb = svg->viewBoxF();
    if (view_box_out) *view_box_out = vb;
    const int pw = std::max(1, static_cast<int>(std::ceil(std::abs(vb.width()) * mm_px)));
    const int ph = std::max(1, static_cast<int>(std::ceil(std::abs(vb.height()) * mm_px)));
    const std::string key = ref + "@" + std::to_string(pw) + "x" + std::to_string(ph);
    if (auto it = tile_by_key.find(key); it != tile_by_key.end()) return &it->second;
    QImage tile(pw, ph, QImage::Format_ARGB32_Premultiplied);
    tile.fill(Qt::transparent);
    {
      QPainter tp(&tile);
      tp.setRenderHint(QPainter::Antialiasing, true);
      svg->render(&tp, QRectF(0, 0, pw, ph));
    }
    auto [it, ok] = tile_by_key.emplace(key, std::move(tile));
    (void)ok;
    return &it->second;
  }
};


QPointF geometry_anchor(const s100::Geometry& g, const QRectF& r, double west, double south,
                        double east, double north) {
  switch (g.kind) {
    case s100::GeometryKind::Point:
      return project(r, west, south, east, north, g.point.lon, g.point.lat);
    case s100::GeometryKind::MultiPoint:
      if (!g.multipoint.empty()) {
        const auto& p = g.multipoint.front();
        return project(r, west, south, east, north, p.lon, p.lat);
      }
      break;
    case s100::GeometryKind::LineString:
      if (!g.line.empty()) {
        const auto& p = g.line[g.line.size() / 2];
        return project(r, west, south, east, north, p.lon, p.lat);
      }
      break;
    case s100::GeometryKind::Polygon:
      if (!g.polygon.empty() && !g.polygon.front().points.empty()) {
        double lon = 0, lat = 0;
        const auto& pts = g.polygon.front().points;
        for (const auto& p : pts) {
          lon += p.lon;
          lat += p.lat;
        }
        lon /= static_cast<double>(pts.size());
        lat /= static_cast<double>(pts.size());
        return project(r, west, south, east, north, lon, lat);
      }
      break;
    default:
      break;
  }
  return QPointF();
}

/** Paint geometries for one instruction: engine-resolved SpatialReference geometries when
 *  present; otherwise the feature's geometry. Viewer never walks Dataset::spatial. */
std::vector<const s100::Geometry*> paint_geometries(const s100::DrawingInstruction& di,
                                                    const s100::Feature& f) {
  std::vector<const s100::Geometry*> out;
  if (!di.geometries.empty()) {
    out.reserve(di.geometries.size());
    for (const auto& g : di.geometries) out.push_back(&g);
    return out;
  }
  // SpatialReference present but unresolved → draw nothing (do not fall back to whole feature).
  if (!di.spatial_refs.empty()) return out;
  out.push_back(&f.geometry);
  return out;
}

class MapWidget : public QWidget {
 public:
  explicit MapWidget(QWidget* parent = nullptr) : QWidget(parent) {
    setMinimumSize(640, 480);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
  }

  struct CachedDataset {
    s100::Dataset ds;
    std::optional<s100::NavWarningDataset> filtered_nav_warnings;
    s100::DrawingInstructions instructions;
    std::unordered_map<std::uint64_t, const s100::Feature*> by_id;
    std::optional<int> sounding_datum;
  };
  struct EscCacheEntry {
    double safety_contour_m{s100::kDefaultEnhancedSafetyContourMeters};
    std::uint64_t msvs_denom{0};
    std::string wla_sig;
    s100::EnhancedSafetyContourResult result;
  };
  struct WlaCacheEntry {
    std::string sig;
    s100::WaterLevelAdjustmentResult result;
  };

  void setPortrayal(std::optional<s100::Dataset> ds, s100::DrawingInstructions instructions,
                    s100::PortrayalStats stats, ColorPalette palette, fs::path pc_root,
                    const s100::PortrayalCatalogue* pc) {
    sysdb_.reset();
    sysdb_pick_marker_.reset();
    last_sysdb_pick_report_ = {};
    sysdb_cache_.clear();
    sysdb_failed_keys_.clear();
    esc_cache_.clear();
    wla_cache_.clear();
    sysdb_overlay_cache_.clear();
    sysdb_overlay_failed_keys_.clear();
    dataset_ = std::move(ds);
    instructions_ = std::move(instructions);
    stats_ = std::move(stats);
    palette_ = std::move(palette);
    pc_root_ = std::move(pc_root);
    pc_ = pc;
    by_id_.clear();
    named_line_cache_.clear();
    area_fill_cache_.clear();
    symbol_cache_.reset(&palette_, pc_root_ / "Symbols");
    if (dataset_) {
      by_id_.reserve(dataset_->features.size());
      for (const auto& f : dataset_->features) by_id_[f.id] = &f;
      const auto b = dataset_->bounds();
      if (b.valid) {
        const double pad_lon = (b.east - b.west) * 0.05 + 1e-6;
        const double pad_lat = (b.north - b.south) * 0.05 + 1e-6;
        west_ = b.west - pad_lon;
        east_ = b.east + pad_lon;
        south_ = b.south - pad_lat;
        north_ = b.north + pad_lat;
      }
    }
    update();
  }

  /** Swap Day/Dusk/Night token→RGB only. Does not re-run Lua/portray; DrawingInstructions
   *  keep colour token names and paint remaps through the active palette. */
  void setPalette(ColorPalette palette) {
    palette_ = std::move(palette);
    symbol_cache_.reset(&palette_, pc_root_ / "Symbols");
    update();
  }

  const ColorPalette& palette() const { return palette_; }

  bool setSystemDatabase(s100::SystemDatabase db, const s100::FeatureCatalogue* fc,
                         const s100::PortrayalCatalogue* pc, ColorPalette palette,
                         fs::path pc_root, std::optional<s100::Bounds> initial_bbox,
                         QString* status_out = nullptr) {
    dataset_.reset();
    instructions_.clear();
    by_id_.clear();
    sysdb_cache_.clear();
    sysdb_failed_keys_.clear();
    sysdb_overlay_cache_.clear();
    sysdb_overlay_failed_keys_.clear();
    esc_cache_.clear();
    wla_cache_.clear();
    sysdb_pick_marker_.reset();
    last_sysdb_pick_report_ = {};
    named_line_cache_.clear();
    area_fill_cache_.clear();
    sysdb_ = std::move(db);
    fc_ = fc;
    pc_ = pc;
    palette_ = std::move(palette);
    pc_root_ = std::move(pc_root);
    symbol_cache_.reset(&palette_, pc_root_ / "Symbols");
    if (initial_bbox && initial_bbox->valid) {
      west_ = initial_bbox->west;
      south_ = initial_bbox->south;
      east_ = initial_bbox->east;
      north_ = initial_bbox->north;
    } else {
      s100::Bounds ub;
      if (s100::viewer::compute_sysdb_union_bounds(*sysdb_, ub)) {
        const double pad_lon = (ub.east - ub.west) * 0.05 + 1e-6;
        const double pad_lat = (ub.north - ub.south) * 0.05 + 1e-6;
        west_ = ub.west - pad_lon;
        east_ = ub.east + pad_lon;
        south_ = ub.south - pad_lat;
        north_ = ub.north + pad_lat;
      }
    }
    const long vs = view_scale_override_ > 0
                        ? view_scale_override_
                        : compute_view_scale_denom(west_, south_, east_, north_, std::max(width(), 1280));
    s100::Bounds vp_bounds{west_, south_, east_, north_, true};
    const auto sel = s100::select_datasets_for_viewport(
        *sysdb_, vp_bounds, vs > 0 ? static_cast<std::uint64_t>(vs) : 0ULL);
    for (const auto& dk : sel.dataset_keys) ensure_sysdb_dataset_loaded(dk);
    const auto ov_sel = s100::select_sysdb_overlays(
        *sysdb_, vp_bounds, vs > 0 ? static_cast<std::uint64_t>(vs) : 0ULL, overlay_visibility_);
    for (const auto& ov : ov_sel.overlays) ensure_sysdb_overlay_loaded(ov);
    if (status_out) {
      *status_out = QString("loaded SysDB %1 — %2 series in DB, %3 selected at 1:%4")
                        .arg(QString::fromStdString(sysdb_->root().string()))
                        .arg(static_cast<qulonglong>(sysdb_->index().size()))
                        .arg(static_cast<qulonglong>(sel.dataset_keys.size()))
                        .arg(static_cast<qlonglong>(vs));
    }
    update();
    return true;
  }

  bool hasSystemDatabase() const { return sysdb_.has_value(); }

  void setOverlayVisibility(const s100::OverlayVisibility& vis) {
    overlay_visibility_ = vis;
    update();
  }
  const s100::OverlayVisibility& overlayVisibility() const { return overlay_visibility_; }
  void setOverlayProductVisible(s100::ProductId product, bool on) {
    switch (product) {
      case s100::ProductId::S102: overlay_visibility_.s102 = on; break;
      case s100::ProductId::S104: overlay_visibility_.s104 = on; break;
      case s100::ProductId::S111: overlay_visibility_.s111 = on; break;
      case s100::ProductId::S124: overlay_visibility_.s124 = on; break;
      default: return;
    }
    update();
  }

  void setEscEnabled(bool on) {
    esc_enabled_ = on;
    update();
  }
  bool escEnabled() const { return esc_enabled_; }
  void setEscSafetyContourMeters(double meters) {
    if (!std::isfinite(meters) || meters < 0.0) return;
    esc_safety_contour_m_ = meters;
    esc_cache_.clear();
    update();
  }
  double escSafetyContourMeters() const { return esc_safety_contour_m_; }

  void setWlaOff() {
    if (wla_mode_ == s100::WlaMode::Off) return;
    wla_mode_ = s100::WlaMode::Off;
    wla_time_iso_.clear();
    wla_from_iso_.clear();
    wla_to_iso_.clear();
    wla_cache_.clear();
    esc_cache_.clear();
    update();
  }

  void setWlaSingleTime(std::string iso_utc) {
    wla_mode_ = s100::WlaMode::Option1SingleTime;
    wla_time_iso_ = std::move(iso_utc);
    wla_from_iso_.clear();
    wla_to_iso_.clear();
    wla_cache_.clear();
    esc_cache_.clear();
    update();
  }

  void setWlaPeriod(std::string from_iso, std::string to_iso) {
    wla_mode_ = s100::WlaMode::Option2Period;
    wla_time_iso_.clear();
    wla_from_iso_ = std::move(from_iso);
    wla_to_iso_ = std::move(to_iso);
    wla_cache_.clear();
    esc_cache_.clear();
    update();
  }

  void setSysdbS104TimeOptions(int frame, std::string time_iso) {
    sysdb_s104_frame_ = frame;
    sysdb_s104_time_ = std::move(time_iso);
    repor_sysdb_time_product(s100::ProductId::S104);
  }
  void setSysdbS111TimeOptions(int frame, std::string time_iso) {
    sysdb_s111_frame_ = frame;
    sysdb_s111_time_ = std::move(time_iso);
    repor_sysdb_time_product(s100::ProductId::S111);
  }
  void scrubSysdbWaterLevelFrame(std::size_t frame) {
    sysdb_s104_frame_ = static_cast<int>(frame);
    sysdb_s104_time_.clear();
    repor_sysdb_time_product(s100::ProductId::S104);
    update();
  }
  void scrubSysdbCurrentFrame(std::size_t frame) {
    sysdb_s111_frame_ = static_cast<int>(frame);
    sysdb_s111_time_.clear();
    repor_sysdb_time_product(s100::ProductId::S111);
    update();
  }
  const s100::WaterLevelDataset* firstSysdbWaterLevel() const {
    for (const auto& [k, cd] : sysdb_overlay_cache_) {
      if (cd.ds.product == s100::ProductId::S104 && cd.ds.water_level &&
          !cd.ds.water_level->frames.empty()) {
        return &*cd.ds.water_level;
      }
    }
    return nullptr;
  }
  const s100::CurrentDataset* firstSysdbCurrent() const {
    for (const auto& [k, cd] : sysdb_overlay_cache_) {
      if (cd.ds.product == s100::ProductId::S111 && cd.ds.current &&
          !cd.ds.current->frames.empty()) {
        return &*cd.ds.current;
      }
    }
    return nullptr;
  }
  std::map<std::string, s100::LayerInfo> activeLayers() const {
    std::map<std::string, s100::LayerInfo> out;
    if (dataset_) {
      for (const auto& [code, li] : dataset_->layers.all()) out[code] = li;
      return out;
    }
    for (const auto& [k, cd] : sysdb_cache_) {
      for (const auto& [code, li] : cd.ds.layers.all()) {
        auto it = out.find(code);
        if (it == out.end()) out[code] = li;
        else it->second.feature_count += li.feature_count;
      }
    }
    return out;
  }
  const std::optional<s100::Dataset>& dataset() const { return dataset_; }
  const s100::PortrayalStats& stats() const { return stats_; }
  s100::LayerVisibility& visibility() { return visibility_; }
  /** Viewing groups switched off (core filter_instructions_by_viewing_group semantics). */
  void set_hidden_viewing_groups(std::set<std::string> groups) {
    hidden_viewing_groups_ = std::move(groups);
    update();
  }
  void setStatusCallback(std::function<void(const QString&)> cb) { status_cb_ = std::move(cb); }
  void setTextCollisionEnabled(bool on) { text_collision_ = on; update(); }
  void setDumpTextBoxesPath(std::string path) { dump_text_boxes_path_ = std::move(path); }
  void setViewScaleOverride(long n) { view_scale_override_ = n; }  // >0 pins 1:N; 0 = compute
  void setIgnoreScaleMinimum(bool on) { ignore_scale_minimum_ = on; update(); }
  void setViewingDate(s100::ViewingDateSpec spec) {
    viewing_date_ = spec;
    update();
  }
  void setReferenceDate(s100::CalendarDate d) {
    ref_date_ = d;
    update();
  }
  void setHighlightDateDependent(bool on) {
    if (on) hidden_viewing_groups_.erase("90022");
    else hidden_viewing_groups_.insert("90022");
    update();
  }
  void setDisplayTimeIso(std::string iso_utc) {
    display_time_iso_ = std::move(iso_utc);
    rebuild_sysdb_s124_overlays();
    update();
  }
  void setS111Rmax(double rmax) {
    s111_rmax_ = rmax;
    update();
  }
  void setNavWarnRelevance(const std::string& id, s100::NavWarnRelevance rel) {
    navwarn_mgr_.set_relevance(id, rel);
    rebuild_sysdb_s124_overlays();
    update();
  }
  void setNavWarnSortKey(s100::NavWarnSortKey key) {
    navwarn_sort_key_ = key;
    if (navwarn_list_cb_) navwarn_list_cb_(formatNavWarnListText());
  }
  void setSelectedNavWarnId(const std::string& id) {
    selected_navwarn_id_ = id;
    update();
  }
  void setNavWarnListCallback(std::function<void(const std::string&)> cb) {
    navwarn_list_cb_ = std::move(cb);
  }
  void preloadSysdbS124Overlays() {
    rebuild_sysdb_s124_overlays();
  }
  std::string formatNavWarnListText() const {
    const auto entries = navwarn_mgr_.list_warnings(navwarn_sort_key_, true, display_time_iso_);
    return s100::format_navwarn_list_text(entries, navwarn_sort_key_, display_time_iso_);
  }

  void setImoElementsEnabled(bool on) {
    if (imo_elements_enabled_ == on) return;
    imo_elements_enabled_ = on;
    update();
  }
  const s100::SystemDatabase* sysdb() const { return sysdb_ ? &(*sysdb_) : nullptr; }
  bool imoElementsEnabled() const { return imo_elements_enabled_; }

  void setGraticuleEnabled(bool on) {
    if (graticule_enabled_ == on) return;
    graticule_enabled_ = on;
    update();
  }
  bool graticuleEnabled() const { return graticule_enabled_; }

  void setLegendPositionOverride(std::optional<s100::Point> pos) {
    legend_pos_override_ = pos;
  }

  void setLegendExpanded(bool expand) {
    legend_expanded_ = expand;
  }
  bool legendExpanded() const { return legend_expanded_; }

  void setUpdateReviewEnabled(bool on) {
    if (update_review_enabled_ == on) return;
    update_review_enabled_ = on;
    update();
  }
  bool updateReviewEnabled() const { return update_review_enabled_; }
  void setAutoUpdateDiff(std::optional<s100::AutoUpdateDiffResult> diff) {
    auto_update_diff_ = std::move(diff);
    update();
  }
  const std::optional<s100::AutoUpdateDiffResult>& autoUpdateDiff() const {
    return auto_update_diff_;
  }
  void setManualUpdateStore(std::optional<s100::ManualUpdateStore> store) {
    manual_update_store_ = std::move(store);
    update();
  }
  const std::optional<s100::ManualUpdateStore>& manualUpdateStore() const {
    return manual_update_store_;
  }
  void setShowArchivedUpdates(bool on) { show_archived_updates_ = on; }
  bool showArchivedUpdates() const { return show_archived_updates_; }
  void setUpdateReviewPaletteName(std::string pal) {
    ur_palette_name_ = std::move(pal);
    update();
  }
  std::string formatUpdateReviewText() const {
    return s100::format_update_review_text(
        auto_update_diff_ ? &(*auto_update_diff_) : nullptr,
        manual_update_store_ ? &(*manual_update_store_) : nullptr,
        show_archived_updates_);
  }

  void setGraphicalIndexEnabled(bool on) {
    if (graphical_index_enabled_ == on) return;
    graphical_index_enabled_ = on;
    update();
  }
  bool graphicalIndexEnabled() const { return graphical_index_enabled_; }
  void setGraphicalIndexFilter(const s100::GraphicalIndexFilter& f) {
    graphical_index_filter_ = f;
    rebuildGraphicalIndex();
    update();
  }
  const s100::GraphicalIndexFilter& graphicalIndexFilter() const { return graphical_index_filter_; }
  void setGraphicalIndexCatalogEntries(std::vector<s100::GraphicalIndexEntry> entries) {
    graphical_index_catalog_entries_ = std::move(entries);
    rebuildGraphicalIndex();
    update();
  }
  void setGraphicalIndexPaletteName(std::string pal) {
    gi_palette_name_ = std::move(pal);
    update();
  }
  void rebuildGraphicalIndex() {
    graphical_index_ = s100::build_graphical_index(
        sysdb_ ? &(*sysdb_) : nullptr,
        graphical_index_catalog_entries_,
        graphical_index_filter_);
    if (!sysdb_ && dataset().has_value()) {
      const auto& cur_ds = *dataset();
      const auto b = cur_ds.bounds();
      if (b.valid) {
      s100::GraphicalIndexEntry single;
      single.product = s100::ProductId::S101;
      single.dataset_key = cur_ds.dataset_name.empty() ? "SINGLE_CELL" : cur_ds.dataset_name;
      single.display_name = single.dataset_key;
      single.status = s100::GraphicalIndexStatus::Installed;
      single.geometry_source = s100::GraphicalIndexGeometrySource::BoundingBox;
      single.bounds = b;
      single.edition = cur_ds.edition_number;
      single.applied_update = cur_ds.update_number;
      if (graphical_index_filter_.matches(single)) {
        graphical_index_.entries.insert(graphical_index_.entries.begin(), std::move(single));
        ++graphical_index_.installed_count;
        ++graphical_index_.per_product_counts[s100::ProductId::S101];
      }
      }
    }
  }
  const s100::GraphicalIndex& graphicalIndex() const { return graphical_index_; }
  std::string formatGraphicalIndexText() const {
    return s100::format_graphical_index_text(graphical_index_, graphical_index_filter_);
  }

  void setAlertCatalog(const s100::AlertCatalog& cat) {
    alert_catalog_ = cat;
    alert_catalog_loaded_ = true;
    rebuildRouteAlerts();
  }
  void setAlertCheckRequest(const s100::RouteAlertCheckRequest& req) {
    alert_request_ = req;
    rebuildRouteAlerts();
    update();
  }
  const s100::RouteAlertCheckRequest& alertCheckRequest() const { return alert_request_; }
  const s100::RouteAlertCheckResult& alertCheckResult() const { return alert_result_; }
  void setAlertZocExtend(bool on) {
    alert_request_.zoc_extend = on;
    rebuildRouteAlerts();
    update();
  }
  void rebuildRouteAlerts() {
    if (!alert_catalog_loaded_ || alert_request_.mode == s100::AlertCheckMode::Off || !dataset_) {
      alert_result_ = s100::RouteAlertCheckResult{};
      alert_result_.mode = alert_request_.mode;
      return;
    }
    alert_result_ = s100::evaluate_route_alerts(alert_catalog_, *dataset_, instructions_, alert_request_);
  }
  std::string formatAlertCheckText() const {
    return s100::format_alert_check_text(alert_result_);
  }

  enum class CalibrationMode { Off, ColorTest, BlkAdj, Full };
  void setCalibrationPcRoot(const std::filesystem::path& pc_root) {
    cal_pc_root_ = pc_root;
    rebuildCalibrationReport();
  }
  void setCalibrationPaletteName(const std::string& pal) {
    cal_palette_name_ = pal;
    rebuildCalibrationReport();
    update();
  }
  void setCalibrationMode(CalibrationMode m) {
    cal_mode_ = m;
    rebuildCalibrationReport();
    update();
  }
  CalibrationMode calibrationMode() const { return cal_mode_; }
  void rebuildCalibrationReport() {
    if (cal_pc_root_.empty()) return;
    s100::LoadError err;
    cal_report_ok_ = s100::build_display_calibration_report(
        cal_pc_root_, cal_palette_name_.empty() ? "Day" : cal_palette_name_,
        96.0, cal_report_, &err);
  }
  std::string formatDisplayCalibrationText() const {
    if (!cal_report_ok_) return "Display Calibration: report unavailable\n";
    return s100::format_display_calibration_text(cal_report_);
  }

  s100::EcdisLegend buildEcdisLegend() {
    s100::LegendInput in;
    in.query_pos = legend_pos_override_.value_or(
        s100::Point{(west_ + east_) * 0.5, (south_ + north_) * 0.5});
    const int eff_w = std::max(width(), 1280);
    in.display_scale_denom =
        view_scale_override_ > 0
            ? view_scale_override_
            : compute_view_scale_denom(west_, south_, east_, north_, eff_w);
    in.display_mode_label = "Standard";
    in.display_projection = "Equirectangular (WGS84)";
    in.safety_depth_m = esc_safety_contour_m_;
    in.selected_safety_contour_m = esc_safety_contour_m_;
    in.viewing_date = viewing_date_;
    in.wla_mode = wla_mode_;
    if (wla_mode_ == s100::WlaMode::Option1SingleTime) {
      in.wla_time_summary = wla_time_iso_;
    } else if (wla_mode_ == s100::WlaMode::Option2Period) {
      in.wla_time_summary = wla_from_iso_ + " .. " + wla_to_iso_;
    }

    auto collect_contour_displayed = [&](const s100::Dataset& ds, std::optional<double>& best_next) {
      for (const auto& f : ds.features) {
        if (f.feature_type != "DepthContour") continue;
        const std::string* v = f.attribute("valueOfDepthContour");
        if (!v || v->empty()) continue;
        char* end = nullptr;
        const double d = std::strtod(v->c_str(), &end);
        if (!end || *end != '\0' || !std::isfinite(d)) continue;
        if (d + 1e-6 >= in.selected_safety_contour_m) {
          if (!best_next.has_value() || d < *best_next) best_next = d;
        }
      }
    };

    bool esc_or_wla_active = false;
    std::optional<double> enc_next_contour;

    if (sysdb_) {
      s100::Bounds vp{west_, south_, east_, north_, true};
      const auto msvs = in.display_scale_denom > 0
                            ? static_cast<std::uint64_t>(in.display_scale_denom)
                            : 50000ULL;
      const auto sel = s100::select_datasets_for_viewport(*sysdb_, vp, msvs);
      const auto os_nd = s100::evaluate_overscale_nodata(sel, vp, msvs, in.query_pos);
      if (os_nd.overscale.is_overscale) {
        in.overscale = true;
        in.overscale_factor = os_nd.overscale.raw_factor;
      }
      for (const auto& dk : sel.dataset_keys) {
        CachedDataset* cd = ensure_sysdb_dataset_loaded(dk);
        if (!cd) continue;
        s100::LegendEncDatasetInfo ei;
        ei.dataset = &cd->ds;
        ei.dataset_name = cd->ds.dataset_name.empty() ? dk : cd->ds.dataset_name;
        ei.edition_number = cd->ds.edition_number;
        ei.update_number = cd->ds.update_number;
        if (const auto* rec = sysdb_->current_series(dk)) {
          if (ei.edition_number <= 0) ei.edition_number = rec->edition;
          if (ei.update_number <= 0) ei.update_number = rec->applied_update;
        }
        collect_contour_displayed(cd->ds, enc_next_contour);
        in.enc_datasets.push_back(std::move(ei));
      }

      const auto ov_sel = s100::select_sysdb_overlays(*sysdb_, vp, msvs, overlay_visibility_);
      for (const auto& ov : ov_sel.overlays) {
        CachedDataset* cd = ensure_sysdb_overlay_loaded(ov);
        if (!cd) continue;
        s100::LegendNonEncProductInfo ne;
        ne.product = ov.product;
        ne.dataset_name = cd->ds.dataset_name.empty() ? ov.dataset_key : cd->ds.dataset_name;
        ne.edition_number = cd->ds.edition_number;
        ne.update_number = cd->ds.update_number;
        if (const auto* rec = sysdb_->current_series(ov.dataset_key)) {
          if (ne.edition_number <= 0) ne.edition_number = rec->edition;
          if (ne.update_number <= 0) ne.update_number = rec->applied_update;
        }
        if (ov.product == s100::ProductId::S102 && cd->ds.coverage) {
          ne.vertical_datum = cd->ds.coverage->vertical_datum;
          if (!in.active_s102_vertical_datum.has_value() && cd->ds.coverage->vertical_datum.has_value()) {
            in.active_s102_vertical_datum = cd->ds.coverage->vertical_datum;
          }
          if (esc_enabled_) esc_or_wla_active = true;
        } else if (ov.product == s100::ProductId::S104 && cd->ds.water_level) {
          ne.vertical_datum = cd->ds.water_level->vertical_datum;
          if (!in.active_s104_vertical_datum.has_value() && cd->ds.water_level->vertical_datum.has_value()) {
            in.active_s104_vertical_datum = cd->ds.water_level->vertical_datum;
          }
          if (const auto* fr = cd->ds.water_level->active()) ne.time_info = fr->time_iso;
          if (wla_mode_ != s100::WlaMode::Off) esc_or_wla_active = true;
        } else if (ov.product == s100::ProductId::S111 && cd->ds.current) {
          if (const auto* fr = cd->ds.current->active()) ne.time_info = fr->time_iso;
        }
        in.non_enc_products.push_back(std::move(ne));
      }
    } else if (dataset_) {
      if (dataset_->product == s100::ProductId::S101) {
        s100::LegendEncDatasetInfo ei;
        ei.dataset = &*dataset_;
        ei.dataset_name = dataset_->dataset_name;
        ei.edition_number = dataset_->edition_number;
        ei.update_number = dataset_->update_number;
        collect_contour_displayed(*dataset_, enc_next_contour);
        in.enc_datasets.push_back(std::move(ei));
      }
      if (dataset_->coverage) {
        s100::LegendNonEncProductInfo ne;
        ne.product = s100::ProductId::S102;
        ne.dataset_name = dataset_->dataset_name;
        ne.vertical_datum = dataset_->coverage->vertical_datum;
        in.active_s102_vertical_datum = dataset_->coverage->vertical_datum;
        in.non_enc_products.push_back(std::move(ne));
      }
      if (dataset_->water_level) {
        s100::LegendNonEncProductInfo ne;
        ne.product = s100::ProductId::S104;
        ne.dataset_name = dataset_->dataset_name;
        ne.vertical_datum = dataset_->water_level->vertical_datum;
        in.active_s104_vertical_datum = dataset_->water_level->vertical_datum;
        if (const auto* fr = dataset_->water_level->active()) ne.time_info = fr->time_iso;
        in.non_enc_products.push_back(std::move(ne));
      }
      if (dataset_->current) {
        s100::LegendNonEncProductInfo ne;
        ne.product = s100::ProductId::S111;
        ne.dataset_name = dataset_->dataset_name;
        if (const auto* fr = dataset_->current->active()) ne.time_info = fr->time_iso;
        in.non_enc_products.push_back(std::move(ne));
      }
      if (dataset_->nav_warnings) {
        s100::LegendNonEncProductInfo ne;
        ne.product = s100::ProductId::S124;
        ne.dataset_name = dataset_->dataset_name;
        in.non_enc_products.push_back(std::move(ne));
      }
    }

    if (esc_or_wla_active) {
      in.displayed_safety_contour_m = in.selected_safety_contour_m;
    } else if (enc_next_contour.has_value()) {
      in.displayed_safety_contour_m = *enc_next_contour;
    } else {
      in.displayed_safety_contour_m = in.selected_safety_contour_m;
    }

    return s100::build_ecdis_legend(in);
  }

  std::string formatEcdisLegendText() {
    return s100::format_ecdis_legend_text(buildEcdisLegend(), legend_expanded_);
  }
  const s100::ViewingDateSpec& viewingDate() const { return viewing_date_; }
  const s100::CalendarDate& referenceDate() const { return ref_date_; }
  bool highlightDateDependent() const { return hidden_viewing_groups_.count("90022") == 0; }

  s100::Dataset* mutableDataset() { return dataset_ ? &*dataset_ : nullptr; }

  /** Replace DrawingInstructions and repaint (timeline scrubber re-portray). */
  void replaceInstructions(s100::DrawingInstructions instructions) {
    instructions_ = std::move(instructions);
    update();
  }

  /** set_active_frame + re-portray S-104 CoverageFill only; keep other DIs. */
  bool scrubWaterLevelFrame(std::size_t index) {
    if (!dataset_ || !dataset_->water_level) return false;
    if (!dataset_->water_level->set_active_frame(index)) return false;
    s100::DrawingInstructions wl_di;
    std::string err;
    if (!s100::portray_water_level(*dataset_->water_level, wl_di, &err)) return false;
    // Drop prior S-104 CoverageFill: all Coverage when no S-102 grid, else by wl feature id.
    instructions_.erase(
        std::remove_if(instructions_.begin(), instructions_.end(),
                       [this](const s100::DrawingInstruction& di) {
                         if (di.kind != s100::DrawingInstruction::Kind::Coverage) return false;
                         if (!dataset_->coverage) return true;
                         for (const auto& f : dataset_->water_level->features)
                           if (f.id == di.feature_id) return true;
                         return false;
                       }),
        instructions_.end());
    instructions_.insert(instructions_.end(), wl_di.begin(), wl_di.end());
    update();
    return true;
  }

  /** set_active_frame + re-portray S-111 Arrow DIs only; keep other DIs. */
  bool scrubCurrentFrame(std::size_t index) {
    if (!dataset_ || !dataset_->current) return false;
    if (!dataset_->current->set_active_frame(index)) return false;
    s100::DrawingInstructions cur_di;
    std::string err;
    if (!s100::portray_current(*dataset_->current, cur_di, &err)) return false;
    instructions_.erase(
        std::remove_if(instructions_.begin(), instructions_.end(),
                       [](const s100::DrawingInstruction& di) {
                         return di.kind == s100::DrawingInstruction::Kind::Arrow;
                       }),
        instructions_.end());
    instructions_.insert(instructions_.end(), cur_di.begin(), cur_di.end());
    update();
    return true;
  }

  using TimelineStepFn = std::function<bool(int delta)>;
  void setTimelineStepHandler(TimelineStepFn fn) { timeline_step_ = std::move(fn); }

  // PointLabel pairing: nearest same-feature Text within this many screen px of a Point
  // anchor (reference viewport 1280x800). docs/point-symbol-text-collision-contract.md
  static constexpr qreal kPointLabelPairPx = 48.0;

  struct TextJob {
    std::string dataset_key;
    const s100::DrawingInstruction* di{nullptr};
    const s100::Feature* f{nullptr};
    QPointF anchor;
    QString text;
    QFont font;
    QColor color;
    int align{Qt::AlignCenter};
    QRectF box;
    bool draw{true};
    bool point_label{false};  // Kind::Text companion of Kind::Point (same dataset_key + feature_id)
    int plane_order{0};
    int drawing_priority{0};
    bool has_clip{false};
    QPainterPath clip_path;
  };

  struct PointAnchor {
    std::string dataset_key;
    std::uint64_t feature_id{0};
    QPointF screen;
  };

  bool prepare_text_job(const QRectF& r, const s100::Feature& f, const s100::DrawingInstruction& di,
                        TextJob& job, const s100::Point3* anchor_override = nullptr) const {
    if (di.text.empty()) return false;
    job.di = &di;
    job.f = &f;
    job.text = QString::fromStdString(di.text);
    job.color = palette_.get_alpha(di.text_style.font_colour, di.text_style.font_colour_transparency,
                                   palette_.get("CHBLK", Qt::black));
    job.font = font();
    const qreal dpi = static_cast<qreal>(logicalDpiX());
    job.font.setPixelSize(s100::applied_text_pixel_size_points(di.text_style.font_size, static_cast<double>(dpi)));
    if (di.text_style.font_weight == "Bold") job.font.setBold(true);
    if (di.text_style.font_slant == "Italics" || di.text_style.font_slant == "Italic")
      job.font.setItalic(true);
    job.align = Qt::AlignCenter;
    if (di.text_style.halign == "Start" || di.text_style.halign == "Left")
      job.align = (job.align & ~Qt::AlignHorizontal_Mask) | Qt::AlignLeft;
    else if (di.text_style.halign == "End" || di.text_style.halign == "Right")
      job.align = (job.align & ~Qt::AlignHorizontal_Mask) | Qt::AlignRight;
    QPointF s;
    if (anchor_override) {
      s = project(r, west_, south_, east_, north_, anchor_override->lon, anchor_override->lat);
    } else {
      const auto geoms = paint_geometries(di, f);
      if (geoms.empty()) return false;
      s = geometry_anchor(*geoms.front(), r, west_, south_, east_, north_);
    }
    const qreal ox = mm_to_px(this, di.offset_x);
    const qreal oy = -mm_to_px(this, di.offset_y);
    job.anchor = QPointF(s.x() + ox, s.y() + oy);
    const QFontMetrics fm(job.font);
    const QRect br = fm.boundingRect(QRect(0, 0, 2000, 400), job.align, job.text);
    // Anchor at centre of a box sized to the text (same spirit as the old ±40×±12 box).
    const qreal w = std::max(8.0, static_cast<qreal>(br.width()) + 4.0);
    const qreal h = std::max(8.0, static_cast<qreal>(br.height()) + 2.0);
    job.box = QRectF(job.anchor.x() - w * 0.5, job.anchor.y() - h * 0.5, w, h);
    job.draw = true;
    return true;
  }

  /** Pair each Point with the nearest same-feature_id Text whose anchor is within
   *  kPointLabelPairPx; that Text becomes PointLabel. Unpaired Text stays class Text. */
  void classify_point_labels(std::vector<TextJob>& texts,
                             const std::vector<PointAnchor>& points) const {
    std::vector<char> taken(texts.size(), 0);
    for (const PointAnchor& pt : points) {
      int best = -1;
      qreal best_d2 = kPointLabelPairPx * kPointLabelPairPx;
      for (std::size_t i = 0; i < texts.size(); ++i) {
        if (taken[i] || !texts[i].di || texts[i].dataset_key != pt.dataset_key ||
            texts[i].di->feature_id != pt.feature_id)
          continue;
        const qreal dx = texts[i].anchor.x() - pt.screen.x();
        const qreal dy = texts[i].anchor.y() - pt.screen.y();
        const qreal d2 = dx * dx + dy * dy;
        if (d2 <= best_d2) {
          best_d2 = d2;
          best = static_cast<int>(i);
        }
      }
      if (best >= 0) {
        texts[static_cast<std::size_t>(best)].point_label = true;
        taken[static_cast<std::size_t>(best)] = 1;
      }
    }
  }

  /** drawing priority → at equal priority unpaired Text before PointLabel → stable order. */
  void order_text_jobs_for_layout(std::vector<TextJob>& texts) const {
    std::stable_sort(texts.begin(), texts.end(), [](const TextJob& a, const TextJob& b) {
      if (a.plane_order != b.plane_order) return a.plane_order < b.plane_order;
      if (a.drawing_priority != b.drawing_priority)
        return a.drawing_priority < b.drawing_priority;
      if (a.point_label != b.point_label) return !a.point_label && b.point_label;
      return false;
    });
  }

  static bool boxes_overlap(const QRectF& a, const QRectF& b) {
    return a.intersects(b);
  }

  void layout_text_jobs(std::vector<TextJob>& texts) const {
    if (!text_collision_) return;
    // Greedy by already-sorted paint order (priority). Try small N/E/S/W/diagonal offsets; else drop.
    const qreal step = 12.0;
    const QPointF offsets[] = {
        {0, 0}, {0, -step}, {step, 0}, {0, step}, {-step, 0},
        {step, -step}, {-step, -step}, {step, step}, {-step, step},
        {0, -2 * step}, {2 * step, 0}, {0, 2 * step}, {-2 * step, 0},
    };
    std::vector<QRectF> placed;
    placed.reserve(texts.size());
    for (auto& job : texts) {
      const QRectF base = job.box;
      bool ok = false;
      for (const QPointF& off : offsets) {
        const QRectF cand = base.translated(off);
        bool hit = false;
        for (const QRectF& p : placed) {
          if (boxes_overlap(cand, p)) {
            hit = true;
            break;
          }
        }
        if (!hit) {
          job.box = cand;
          job.draw = true;
          placed.push_back(cand);
          ok = true;
          break;
        }
      }
      if (!ok) job.draw = false;  // drop label (MVP: no font shrink)
    }
  }

  void dump_text_boxes(const std::vector<TextJob>& texts) const {
    QFile f(QString::fromStdString(dump_text_boxes_path_));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) return;
    QTextStream out(&f);
    out << "x,y,w,h,drawn,class,feature_id,text\n";
    for (const auto& job : texts) {
      const std::uint64_t fid = job.di ? job.di->feature_id : 0;
      out << job.box.x() << ',' << job.box.y() << ',' << job.box.width() << ',' << job.box.height()
          << ',' << (job.draw ? 1 : 0) << ','
          << (job.point_label ? "PointLabel" : "Text") << ',' << fid << ','
          << '"' << QString(job.text).replace(QLatin1Char('"'), QStringLiteral("\"\"")) << '"' << '\n';
    }
    std::fprintf(stderr, "point_glyphs_drawn=%zu\n", point_glyphs_drawn_);
  }


 protected:
  // Keyboard: Left/Right arrow keys step ±1 frame on the focused timeline product
  // (last scrubbed S-104 or S-111; see setTimelineStepHandler). Also accept [ / ].
  void keyPressEvent(QKeyEvent* e) override {
    if (timeline_step_) {
      if (e->key() == Qt::Key_Left || e->key() == Qt::Key_BracketLeft) {
        if (timeline_step_(-1)) return;
      } else if (e->key() == Qt::Key_Right || e->key() == Qt::Key_BracketRight) {
        if (timeline_step_(+1)) return;
      }
    }
    QWidget::keyPressEvent(e);
  }

protected:
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QColor bg = palette_.by_token.isEmpty() ? QColor(235, 240, 245) : palette_.get("NODTA", QColor(235, 240, 245));
    p.fillRect(rect(), bg);
    if (sysdb_) {
      paint_sysdb_plan(p, rect());
      return;
    }
    if (!dataset_) {
      p.setPen(Qt::gray);
      p.drawText(rect(), Qt::AlignCenter, "No dataset — pass a .000 path or --sysdb <dir>");
      return;
    }
    if (instructions_.empty()) {
      p.setPen(Qt::gray);
      p.drawText(rect(), Qt::AlignCenter, "No DrawingInstructions — check FC/PC / portray");
      return;
    }

    const QRectF r = rect();
    // Paint order: display-plane order, then drawing priority (contract / PC).
    // SCAMIN/SCAMAX: filter by view scale before paint (docs/scamin-contract.md).
    const long view_scale =
        view_scale_override_ > 0
            ? view_scale_override_
            : compute_view_scale_denom(west_, south_, east_, north_, width());
    const auto culled_date_features =
        s100::collect_culled_date_features(instructions_, viewing_date_);
    std::vector<const s100::DrawingInstruction*> order;
    order.reserve(instructions_.size());
    for (const auto& di : instructions_) {
      if (di.kind == s100::DrawingInstruction::Kind::Null) continue;
      // Viewing-group switch first (docs/bridge-render-contract.md hook 6): VG -> SCAMIN -> Date -> sort.
      if (!s100::visible_by_viewing_group(di, hidden_viewing_groups_)) continue;
      if (view_scale > 0 &&
          !s100::visible_at_scale(di, view_scale, ignore_scale_minimum_))
        continue;
      if (!s100::instruction_visible_at_viewing_date(di, viewing_date_, culled_date_features))
        continue;
      order.push_back(&di);
    }
    // Core draw order (docs/display-priority-contract.md): SCAMIN already filtered above.
    const std::map<std::string, int>* pc_planes =
        pc_ ? &pc_->display_planes : nullptr;
    std::stable_sort(order.begin(), order.end(),
                     [pc_planes](const s100::DrawingInstruction* a,
                                 const s100::DrawingInstruction* b) {
                       return s100::draw_order_less(*a, *b, pc_planes);
                     });

    std::vector<TextJob> texts;
    std::vector<PointAnchor> point_anchors;
    point_glyphs_drawn_ = 0;

    for (const s100::DrawingInstruction* dip : order) {
      const auto& di = *dip;
      // CoverageFill is coverage-grid backed (S-102); no Dataset::features / layer toggle.
      if (di.kind == s100::DrawingInstruction::Kind::Coverage) {
        draw_coverage(p, r, di);
        continue;
      }
      if (di.kind == s100::DrawingInstruction::Kind::Arrow) {
        draw_arrow(p, r, di);
        continue;
      }
      const auto fit = by_id_.find(di.feature_id);
      // S-124 (and similar): DI carries geometries with no Feature mirroring.
      static const s100::Feature kEmptyFeature{};
      const s100::Feature* fp = nullptr;
      if (fit != by_id_.end()) {
        const s100::Feature& f = *fit->second;
        const s100::LayerInfo* layer = dataset_->layers.find(f.feature_type);
        if (!layer) continue;  // unknown to FC: never drawn
        if (!visibility_.is_visible(*layer)) continue;
        fp = &f;
      } else if (!di.geometries.empty()) {
        fp = &kEmptyFeature;
      } else {
        continue;
      }
      const s100::Feature& f = *fp;

      switch (di.kind) {
        case s100::DrawingInstruction::Kind::Area:
          draw_area(p, r, f, di);
          break;
        case s100::DrawingInstruction::Kind::Line:
          draw_line(p, r, f, di);
          break;
        case s100::DrawingInstruction::Kind::Point: {
          // Always submit Point to painter (labels may drop; glyphs must not).
          if (di.symbol_ref.empty() && !di.fill_ref.empty() && fit == by_id_.end()) {
            // S-124 marker: filled circle in fill_ref colour (no PC symbol).
            const QColor col = palette_.get(di.fill_ref, QColor(255, 255, 0));
            p.setPen(Qt::NoPen);
            p.setBrush(col);
            for (const auto& g : di.geometries) {
              if (g.kind != s100::GeometryKind::Point) continue;
              const QPointF s = project(r, west_, south_, east_, north_, g.point.lon, g.point.lat);
              p.drawEllipse(s, 4.0, 4.0);
              point_anchors.push_back(PointAnchor{std::string{}, di.feature_id, s});
            }
            ++point_glyphs_drawn_;
          } else {
            draw_point(p, r, f, di);
            ++point_glyphs_drawn_;
            const qreal ox = mm_to_px(this, di.offset_x);
            const qreal oy = -mm_to_px(this, di.offset_y);
            for (const s100::Geometry* gp : paint_geometries(di, f)) {
              QPointF s;
              if (gp->kind == s100::GeometryKind::Point) {
                s = project(r, west_, south_, east_, north_, gp->point.lon, gp->point.lat);
              } else if (gp->kind == s100::GeometryKind::MultiPoint && !gp->multipoint.empty()) {
                const auto& pt = gp->multipoint.front();
                s = project(r, west_, south_, east_, north_, pt.lon, pt.lat);
              } else {
                s = geometry_anchor(*gp, r, west_, south_, east_, north_);
              }
              point_anchors.push_back(PointAnchor{std::string{}, di.feature_id, QPointF(s.x() + ox, s.y() + oy)});
            }
          }
          break;
        }
        case s100::DrawingInstruction::Kind::Text: {
          TextJob job;
          if (!prepare_text_job(r, f, di, job)) break;
          job.plane_order = s100::display_plane_rank(di.display_plane, pc_planes);
          job.drawing_priority = di.drawing_priority;
          texts.push_back(std::move(job));
          break;
        }
        default:
          break;
      }
    }

    classify_point_labels(texts, point_anchors);
    order_text_jobs_for_layout(texts);
    layout_text_jobs(texts);
    for (const auto& job : texts) {
      if (!job.draw) continue;
      p.setFont(job.font);
      p.setPen(job.color);
      p.drawText(job.box, job.align, job.text);
    }
    paintGraticule(p, r);
    paintUpdateReviewOverlays(p, r);
    paintGraphicalIndexOverlays(p, r);
    paintAlertRouteOverlays(p, r);
    paintDisplayCalibrationOverlays(p, r);
    paintImoElements(p, r, view_scale);
    paintNotRealTimeHud(p, r);
    if (!dump_text_boxes_path_.empty()) dump_text_boxes(texts);
  }

  void paintNotRealTimeHud(QPainter& p, const QRectF& r) const {
    const std::string hud_text = s100::format_not_real_time_hud(viewing_date_, ref_date_);
    if (hud_text.empty()) return;
    p.save();
    p.setClipping(false);
    QFont hf = p.font();
    hf.setPointSizeF(9.0);
    hf.setBold(true);
    p.setFont(hf);
    const QFontMetrics fm(hf);
    const QString msg = QString::fromStdString(hud_text);
    const QRect tb = fm.boundingRect(msg);
    const qreal bw = std::min<qreal>(r.width() - 20.0, tb.width() + 20.0);
    const qreal bh = tb.height() + 10.0;
    const qreal bx = r.left() + std::max<qreal>(10.0, (r.width() - bw) * 0.5);
    const QRectF box(bx, r.top() + 8.0, bw, bh);
    QColor bg = palette_.by_token.contains(QStringLiteral("UIBCK"))
                    ? palette_.get("UIBCK")
                    : palette_.get("NODTA", QColor(235, 240, 245));
    bg.setAlpha(230);
    const QColor border = palette_.get("SCLBR", QColor(210, 90, 20));
    const QColor fg = palette_.get("CHBLK", QColor(20, 20, 20));
    p.setBrush(bg);
    p.setPen(QPen(border, 1.5));
    p.drawRoundedRect(box, 4.0, 4.0);
    p.setPen(fg);
    p.drawText(box, Qt::AlignCenter, msg);
    p.restore();
  }

  void paintGraticule(QPainter& p, const QRectF& r) const {
    if (!graticule_enabled_) return;
    const s100::Bounds vp{west_, south_, east_, north_, true};
    const s100::GraticuleGrid grid = s100::compute_graticule_grid(vp, 6);
    if (grid.meridians.empty() && grid.parallels.empty()) return;

    p.save();
    p.setClipping(false);
    QColor chblk = palette_.get("CHBLK", QColor(20, 20, 20));
    QColor line_col = chblk;
    line_col.setAlpha(150);
    QPen gpen(line_col, 1.0, Qt::DashLine);
    p.setPen(gpen);
    p.setBrush(Qt::NoBrush);

    QFont gf = p.font();
    gf.setPointSizeF(8.0);
    p.setFont(gf);
    const QFontMetrics fm(gf);

    for (const auto& m : grid.meridians) {
      const QPointF top = project(r, west_, south_, east_, north_, m.coord_deg, north_);
      const QPointF bot = project(r, west_, south_, east_, north_, m.coord_deg, south_);
      p.setPen(gpen);
      p.drawLine(QPointF(top.x(), r.top()), QPointF(bot.x(), r.bottom()));
      const QString lbl = QString::fromStdString(m.label);
      const QRect tb = fm.boundingRect(lbl);
      const qreal lx = std::clamp(top.x() + 3.0, r.left() + 4.0, r.right() - tb.width() - 4.0);
      p.setPen(chblk);
      p.drawText(QPointF(lx, r.bottom() - 6.0), lbl);
    }

    for (const auto& par : grid.parallels) {
      const QPointF left = project(r, west_, south_, east_, north_, west_, par.coord_deg);
      const QPointF right = project(r, west_, south_, east_, north_, east_, par.coord_deg);
      p.setPen(gpen);
      p.drawLine(QPointF(r.left(), left.y()), QPointF(r.right(), right.y()));
      const QString lbl = QString::fromStdString(par.label);
      const QRect tb = fm.boundingRect(lbl);
      const qreal ly = std::clamp(left.y() - 3.0, r.top() + tb.height() + 4.0, r.bottom() - 18.0);
      p.setPen(chblk);
      p.drawText(QPointF(r.right() - tb.width() - 6.0, ly), lbl);
    }
    p.restore();
  }

  void paintDisplayCalibrationOverlays(QPainter& p, const QRectF& r) {
    if (cal_mode_ == CalibrationMode::Off || !cal_report_ok_) return;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);

    const bool is_night = (cal_report_.palette_name == "Night");
    const bool is_dusk = (cal_report_.palette_name == "Dusk");
    const QColor frame_bg = is_night ? QColor(8, 10, 12, 235)
                                     : (is_dusk ? QColor(28, 34, 40, 235)
                                                : QColor(232, 238, 244, 238));
    const QColor frame_border = is_night ? QColor(60, 72, 82)
                                         : (is_dusk ? QColor(110, 125, 138)
                                                    : QColor(70, 82, 94));
    const QColor text_col = is_night ? QColor(120, 145, 160)
                                     : (is_dusk ? QColor(195, 210, 220)
                                                : QColor(15, 20, 26));

    const bool show_color_test =
        (cal_mode_ == CalibrationMode::ColorTest || cal_mode_ == CalibrationMode::Full);
    const bool show_blkadj =
        (cal_mode_ == CalibrationMode::BlkAdj || cal_mode_ == CalibrationMode::Full);

    const double margin = 16.0;
    const QRectF card(r.left() + margin, r.top() + margin,
                      std::max(320.0, r.width() - 2.0 * margin),
                      std::max(260.0, r.height() - 2.0 * margin));
    p.fillRect(card, frame_bg);
    p.setPen(QPen(frame_border, 1.5));
    p.drawRect(card);

    QFont title_font = p.font();
    title_font.setPointSize(10);
    title_font.setBold(true);
    p.setFont(title_font);
    p.setPen(text_col);
    const QString hdr = QStringLiteral("S-98 §19 Display Calibration — %1 %2 (%3, 96 DPI)")
                            .arg(QString::fromStdString(cal_report_.product_id),
                                 QString::fromStdString(cal_report_.pc_version),
                                 QString::fromStdString(cal_report_.palette_name));
    p.drawText(QRectF(card.left() + 12.0, card.top() + 8.0, card.width() - 24.0, 22.0),
               Qt::AlignLeft | Qt::AlignVCenter, hdr);

    double cursor_y = card.top() + 36.0;

    if (show_color_test) {
      const double grid_h = show_blkadj ? std::min(360.0, card.height() * 0.56)
                                        : std::max(220.0, card.height() - 56.0);
      const double grid_w = card.width() - 24.0;
      const double gap = 8.0;
      const double sq_w = (grid_w - gap * 4.0) / 5.0;
      const double sq_h = (grid_h - gap * 3.0) / 4.0;
      const double diag_w = std::max(2.0, cal_report_.chksym.diagonal_px);

      QFont sq_font = p.font();
      sq_font.setPointSize(8);
      sq_font.setBold(true);
      p.setFont(sq_font);

      for (const auto& sq : cal_report_.squares) {
        const double x = card.left() + 12.0 + sq.spec.col * (sq_w + gap);
        const double y = cursor_y + sq.spec.row * (sq_h + gap);
        const QRectF sqr(x, y, sq_w, sq_h);
        const QColor bg(sq.bg_rgb.r, sq.bg_rgb.g, sq.bg_rgb.b);
        const QColor fg(sq.fg_rgb.r, sq.fg_rgb.g, sq.fg_rgb.b);
        p.fillRect(sqr, bg);
        p.setPen(QPen(fg, diag_w, Qt::SolidLine, Qt::FlatCap));
        p.drawLine(QPointF(sqr.left() + 3.0, sqr.bottom() - 3.0),
                   QPointF(sqr.right() - 3.0, sqr.top() + 3.0));
        p.setPen(QPen(frame_border, 1.0));
        p.drawRect(sqr);

        const double bg_luma = 0.2126 * bg.red() + 0.7152 * bg.green() + 0.0722 * bg.blue();
        p.setPen(bg_luma > 120.0 ? QColor(15, 18, 22) : QColor(170, 190, 205));
        const QString lbl = QStringLiteral("#%1 %2/%3")
                                .arg(sq.spec.number)
                                .arg(QString::fromStdString(sq.spec.bg_token),
                                     QString::fromStdString(sq.spec.fg_token));
        p.drawText(QRectF(sqr.left() + 4.0, sqr.top() + 3.0, sqr.width() - 8.0, 16.0),
                   Qt::AlignLeft | Qt::AlignTop, lbl);
      }
      cursor_y += grid_h + 14.0;
    }

    if (show_blkadj) {
      const double box_h = std::max(120.0, card.bottom() - cursor_y - 12.0);
      const QRectF blk_card(card.left() + 12.0, cursor_y, card.width() - 24.0, box_h);
      p.setPen(QPen(frame_border, 1.0));
      p.drawRect(blk_card);

      QFont sub_font = p.font();
      sub_font.setPointSize(9);
      sub_font.setBold(true);
      p.setFont(sub_font);

      const double outer_px = std::max(40.0, cal_report_.blkadj.outer_px);
      const double inner_px = std::max(24.0, cal_report_.blkadj.inner_px);
      const double bx = blk_card.left() + 18.0;
      const double by = blk_card.top() + std::max(26.0, (blk_card.height() - outer_px) * 0.5 + 8.0);
      const QRectF outer_rect(bx, by, outer_px, outer_px);
      const QRectF inner_rect(bx + (outer_px - inner_px) * 0.5,
                              by + (outer_px - inner_px) * 0.5,
                              inner_px, inner_px);
      const QColor c_bkaj1(cal_report_.blkadj.bkaj1_rgb.r,
                           cal_report_.blkadj.bkaj1_rgb.g,
                           cal_report_.blkadj.bkaj1_rgb.b);
      const QColor c_bkaj2(cal_report_.blkadj.bkaj2_rgb.r,
                           cal_report_.blkadj.bkaj2_rgb.g,
                           cal_report_.blkadj.bkaj2_rgb.b);
      p.fillRect(outer_rect, c_bkaj1);
      p.fillRect(inner_rect, c_bkaj2);
      p.setPen(QPen(frame_border, 1.0));
      p.drawRect(outer_rect);

      p.setPen(text_col);
      p.drawText(QRectF(bx, blk_card.top() + 5.0, 270.0, 18.0),
                 Qt::AlignLeft | Qt::AlignVCenter,
                 QStringLiteral("BLKADJ01 (20mm BKAJ1 / 12mm BKAJ2)"));

      const double sx_base = blk_card.left() + std::max(280.0, blk_card.width() * 0.50);
      const double sym_px = std::max(10.0, cal_report_.chksym.size_px);
      const double sy = blk_card.top() + std::max(36.0, (blk_card.height() - sym_px) * 0.5);
      const QRectF sym_rect(sx_base, sy, sym_px, sym_px);
      const QColor c_chblk(cal_report_.chksym.chblk_rgb.r,
                           cal_report_.chksym.chblk_rgb.g,
                           cal_report_.chksym.chblk_rgb.b);
      const QColor c_outlw(cal_report_.chksym.outlw_rgb.r,
                           cal_report_.chksym.outlw_rgb.g,
                           cal_report_.chksym.outlw_rgb.b);
      p.fillRect(sym_rect, c_chblk);
      p.setPen(QPen(c_outlw, 1.5));
      p.drawRect(sym_rect);
      p.setPen(QPen(text_col, 1.0));
      p.drawLine(QPointF(sym_rect.left(), sym_rect.bottom() + 8.0),
                 QPointF(sym_rect.right(), sym_rect.bottom() + 8.0));
      p.drawLine(QPointF(sym_rect.left(), sym_rect.bottom() + 4.0),
                 QPointF(sym_rect.left(), sym_rect.bottom() + 12.0));
      p.drawLine(QPointF(sym_rect.right(), sym_rect.bottom() + 4.0),
                 QPointF(sym_rect.right(), sym_rect.bottom() + 12.0));

      p.drawText(QRectF(sx_base, blk_card.top() + 5.0, blk_card.right() - sx_base - 8.0, 18.0),
                 Qt::AlignLeft | Qt::AlignVCenter,
                 QStringLiteral("CHKSYM01 (5.0 x 5.0 mm, %1 px @ 96 DPI)")
                     .arg(cal_report_.chksym.size_px, 0, 'f', 1));
      p.drawText(QRectF(sym_rect.right() + 14.0, sy - 6.0,
                        blk_card.right() - sym_rect.right() - 20.0, 42.0),
                 Qt::AlignLeft | Qt::AlignVCenter,
                 QStringLiteral("20/20 squares: %1\nBLKADJ01: %2")
                     .arg(cal_report_.distinguishable_count == 20 ? "PASS" : "FAIL",
                          cal_report_.blkadj.contrast_ok ? "OK" : "FAIL"));
    }

    p.restore();
  }

  void paintAlertRouteOverlays(QPainter& p, const QRectF& r) {
    if (alert_result_.mode == s100::AlertCheckMode::Off) return;

    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);

    const bool is_night = (gi_palette_name_ == "Night");
    const bool is_dusk = (gi_palette_name_ == "Dusk");

    auto draw_poly = [&](const std::vector<s100::Point>& pts, const QPen& pen, const QBrush& brush) {
      if (pts.size() < 3) return;
      QPolygonF qpoly;
      qpoly.reserve(static_cast<int>(pts.size()));
      for (const auto& pt : pts) {
        qpoly.append(project(r, west_, south_, east_, north_, pt.lon, pt.lat));
      }
      p.setPen(pen);
      p.setBrush(brush);
      p.drawPolygon(qpoly);
    };

    // 1. ZOC extended outer envelope (if applied)
    if (alert_result_.zoc.applied && alert_result_.check_polygon.size() >= 3) {
      const QColor z_stroke = is_night ? QColor(180, 130, 30, 210)
                                       : (is_dusk ? QColor(220, 165, 45, 220) : QColor(210, 120, 0, 230));
      const QColor z_fill = is_night ? QColor(180, 130, 30, 35)
                                     : (is_dusk ? QColor(220, 165, 45, 40) : QColor(255, 190, 40, 45));
      QPen zpen(z_stroke, 2.0, Qt::DashLine);
      zpen.setDashPattern({6.0, 4.0});
      draw_poly(alert_result_.check_polygon, zpen, QBrush(z_fill));
    }

    // 2. Base corridor / look-ahead buffer
    if (alert_result_.base_polygon.size() >= 3) {
      const QColor b_stroke = is_night ? QColor(70, 145, 200, 220)
                                       : (is_dusk ? QColor(90, 175, 230, 225) : QColor(25, 118, 210, 235));
      const QColor b_fill = is_night ? QColor(50, 115, 170, 40)
                                     : (is_dusk ? QColor(70, 150, 210, 45) : QColor(33, 150, 243, 50));
      draw_poly(alert_result_.base_polygon, QPen(b_stroke, 2.0), QBrush(b_fill));
    }

    // 3. Centerline (route legs or own-ship heading vector)
    if (alert_result_.check_centerline.size() >= 2) {
      const QColor c_line = is_night ? QColor(120, 195, 235, 230)
                                     : (is_dusk ? QColor(145, 215, 250, 235) : QColor(13, 71, 161, 240));
      QPolygonF qline;
      for (const auto& pt : alert_result_.check_centerline) {
        qline.append(project(r, west_, south_, east_, north_, pt.lon, pt.lat));
      }
      p.setPen(QPen(c_line, 2.4));
      p.setBrush(Qt::NoBrush);
      p.drawPolyline(qline);
      p.setBrush(c_line);
      for (int i = 0; i < qline.size(); ++i) {
        p.drawEllipse(qline[i], i == 0 ? 5.0 : 3.5, i == 0 ? 5.0 : 3.5);
      }
    }

    // 4. S-98 §16 highlights (already ordered Alert before Indication)
    for (const auto& hl : alert_result_.highlights) {
      QColor stroke;
      QColor fill;
      Qt::PenStyle pstyle = Qt::SolidLine;
      double width = 3.0;
      switch (hl.priority) {
        case s100::AlertPriority::Alarm:
          stroke = is_night ? QColor(200, 40, 40, 240) : QColor(229, 57, 53, 245);
          fill = is_night ? QColor(200, 40, 40, 75) : QColor(229, 57, 53, 85);
          width = 3.4;
          break;
        case s100::AlertPriority::Warning:
          stroke = is_night ? QColor(195, 105, 20, 235) : QColor(245, 124, 0, 245);
          fill = is_night ? QColor(195, 105, 20, 70) : QColor(245, 124, 0, 80);
          width = 3.0;
          break;
        case s100::AlertPriority::Caution:
          stroke = is_night ? QColor(185, 160, 25, 230) : QColor(235, 195, 15, 240);
          fill = is_night ? QColor(185, 160, 25, 65) : QColor(253, 216, 53, 75);
          width = 2.8;
          break;
        case s100::AlertPriority::Indication:
          stroke = is_night ? QColor(140, 65, 185, 225) : QColor(156, 39, 176, 235);
          fill = is_night ? QColor(140, 65, 185, 55) : QColor(171, 71, 188, 65);
          pstyle = Qt::DashLine;
          width = 2.4;
          break;
      }
      QPen hpen(stroke, width, pstyle);
      for (const auto& g : hl.geometries) {
        switch (g.kind) {
          case s100::GeometryKind::Empty:
            break;
          case s100::GeometryKind::Point: {
            const QPointF pt = project(r, west_, south_, east_, north_, g.point.lon, g.point.lat);
            p.setPen(hpen);
            p.setBrush(fill);
            p.drawEllipse(pt, 9.0, 9.0);
            break;
          }
          case s100::GeometryKind::MultiPoint: {
            p.setPen(hpen);
            p.setBrush(fill);
            for (const auto& mp : g.multipoint) {
              const QPointF pt = project(r, west_, south_, east_, north_, mp.lon, mp.lat);
              p.drawEllipse(pt, 7.0, 7.0);
            }
            break;
          }
          case s100::GeometryKind::LineString: {
            if (g.line.size() < 2) break;
            QPolygonF ql;
            ql.reserve(static_cast<int>(g.line.size()));
            for (const auto& pt : g.line) {
              ql.append(project(r, west_, south_, east_, north_, pt.lon, pt.lat));
            }
            p.setPen(hpen);
            p.setBrush(Qt::NoBrush);
            p.drawPolyline(ql);
            break;
          }
          case s100::GeometryKind::Polygon: {
            if (g.polygon.empty()) break;
            QPainterPath path;
            path.setFillRule(Qt::OddEvenFill);
            for (const auto& ring : g.polygon) {
              if (ring.points.size() < 3) continue;
              QPolygonF qp;
              qp.reserve(static_cast<int>(ring.points.size()));
              for (const auto& pt : ring.points) {
                qp.append(project(r, west_, south_, east_, north_, pt.lon, pt.lat));
              }
              path.addPolygon(qp);
              path.closeSubpath();
            }
            p.setPen(hpen);
            p.setBrush(fill);
            p.drawPath(path);
            break;
          }
        }
      }
    }

    p.restore();
  }

  void paintGraphicalIndexOverlays(QPainter& p, const QRectF& r) {
    if (!graphical_index_enabled_) return;
    if (graphical_index_.entries.empty()) return;

    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);

    const bool is_night = (gi_palette_name_ == "Night");
    const bool is_dusk = (gi_palette_name_ == "Dusk");
    const QColor c_text_bg = is_night ? QColor(10, 12, 16, 215)
                                      : (is_dusk ? QColor(36, 40, 48, 210) : QColor(255, 255, 255, 220));
    const QColor c_text_fg = is_night ? QColor(200, 206, 214)
                                      : (is_dusk ? QColor(232, 236, 240) : QColor(22, 24, 28));

    QFont badge_font = p.font();
    badge_font.setPointSizeF(8.0);
    badge_font.setBold(true);
    p.setFont(badge_font);
    const QFontMetricsF fm(badge_font);

    int label_idx = 0;
    for (const auto& entry : graphical_index_.entries) {
      const auto st = s100::graphical_index_style(entry.product, entry.status, gi_palette_name_);
      const QColor stroke_col(st.stroke.r, st.stroke.g, st.stroke.b, st.stroke.a);
      const QColor fill_col(st.fill.r, st.fill.g, st.fill.b, st.fill.a);

      QPainterPath path;
      path.setFillRule(Qt::OddEvenFill);
      if (entry.geometry_source == s100::GraphicalIndexGeometrySource::Polygon && !entry.polygon.empty()) {
        for (const auto& ring : entry.polygon) {
          if (ring.points.size() < 3) continue;
          QPolygonF qpoly;
          qpoly.reserve(static_cast<int>(ring.points.size()));
          for (const auto& pt : ring.points) {
            qpoly.append(project(r, west_, south_, east_, north_, pt.lon, pt.lat));
          }
          path.addPolygon(qpoly);
          path.closeSubpath();
        }
      } else if (entry.bounds.valid) {
        const QPointF tl = project(r, west_, south_, east_, north_, entry.bounds.west, entry.bounds.north);
        const QPointF br = project(r, west_, south_, east_, north_, entry.bounds.east, entry.bounds.south);
        path.addRect(QRectF(tl, br).normalized());
      } else {
        continue;
      }

      QPen pen(stroke_col, st.dashed ? 2.0 : 2.2);
      if (st.dashed) {
        pen.setStyle(Qt::DashLine);
        pen.setDashPattern({6.0, 4.0});
      }
      p.setPen(pen);
      p.setBrush(fill_col);
      p.drawPath(path);

      // Draw compact dataset badge inside/near footprint bounds.
      if (entry.bounds.valid) {
        const QPointF tl = project(r, west_, south_, east_, north_, entry.bounds.west, entry.bounds.north);
        const QPointF br = project(r, west_, south_, east_, north_, entry.bounds.east, entry.bounds.south);
        const QRectF box = QRectF(tl, br).normalized();
        QString txt = QString::fromUtf8(s100::product_name(entry.product).data(),
                                        static_cast<int>(s100::product_name(entry.product).size()));
        if (!st.tag.empty()) txt = QString::fromStdString(st.tag) + " " + txt;
        txt += " " + QString::fromStdString(entry.dataset_key);
        const qreal tw = fm.horizontalAdvance(txt) + 10.0;
        const qreal th = fm.height() + 4.0;
        const qreal lx = std::clamp(box.left() + 6.0, r.left() + 6.0, std::max(r.left() + 6.0, r.right() - tw - 6.0));
        const qreal ly = std::clamp(box.top() + 6.0 + (label_idx % 4) * (th + 2.0),
                                    r.top() + 6.0, std::max(r.top() + 6.0, r.bottom() - th - 6.0));
        const QRectF badge_rect(lx, ly, tw, th);
        p.setPen(QPen(stroke_col, 1.2));
        p.setBrush(c_text_bg);
        p.drawRoundedRect(badge_rect, 3.0, 3.0);
        p.setPen(c_text_fg);
        p.drawText(badge_rect, Qt::AlignCenter, txt);
        ++label_idx;
      }
    }
    p.restore();
  }

  void paintUpdateReviewOverlays(QPainter& p, const QRectF& r) {
    const bool draw_auto = update_review_enabled_ && auto_update_diff_.has_value();
    const bool draw_manual = manual_update_store_.has_value();
    if (!draw_auto && !draw_manual) return;

    const bool is_night = (ur_palette_name_ == "Night");
    const bool is_dusk = (ur_palette_name_ == "Dusk");
    const QColor c_add = is_night ? QColor(185, 110, 20)
                                  : (is_dusk ? QColor(225, 130, 20) : QColor(245, 130, 0));
    const QColor c_del = is_night ? QColor(185, 45, 120)
                                  : (is_dusk ? QColor(215, 50, 140) : QColor(220, 25, 125));
    const QColor c_man_add = is_night ? QColor(195, 95, 25)
                                      : (is_dusk ? QColor(230, 110, 20) : QColor(235, 90, 0));
    const QColor c_man_del = is_night ? QColor(190, 40, 60)
                                      : (is_dusk ? QColor(215, 45, 65) : QColor(210, 25, 45));
    const QColor c_text_bg = is_night ? QColor(12, 12, 14, 210)
                                      : (is_dusk ? QColor(40, 44, 52, 205) : QColor(255, 255, 255, 215));
    const QColor c_text_fg = is_night ? QColor(195, 195, 200)
                                      : (is_dusk ? QColor(230, 232, 236) : QColor(25, 25, 28));

    auto draw_poly_or_line = [&](const std::vector<s100::Point>& pts, bool closed, const QPen& pen) {
      if (pts.size() < 2) return;
      QPainterPath path;
      const QPointF p0 = project(r, west_, south_, east_, north_, pts[0].lon, pts[0].lat);
      path.moveTo(p0);
      for (std::size_t i = 1; i < pts.size(); ++i) {
        path.lineTo(project(r, west_, south_, east_, north_, pts[i].lon, pts[i].lat));
      }
      if (closed) path.closeSubpath();
      p.setPen(pen);
      p.setBrush(Qt::NoBrush);
      p.drawPath(path);
    };

    auto draw_geom = [&](const s100::Geometry& g, const QPen& pen) {
      if (g.kind == s100::GeometryKind::LineString) {
        draw_poly_or_line(g.line, false, pen);
      } else if (g.kind == s100::GeometryKind::Polygon) {
        for (const auto& ring : g.polygon) {
          draw_poly_or_line(ring.points, true, pen);
        }
      }
    };

    auto draw_badge = [&](const QPointF& pt, const QString& label, const QColor& border) {
      QFont bf = p.font();
      bf.setPointSizeF(7.5);
      bf.setBold(true);
      p.setFont(bf);
      const QFontMetrics fm(bf);
      const QRect tr = fm.boundingRect(label);
      const QRectF box(pt.x() + 9.0, pt.y() - tr.height() * 0.5 - 2.0,
                       tr.width() + 8.0, tr.height() + 4.0);
      p.setPen(QPen(border, 1.2));
      p.setBrush(c_text_bg);
      p.drawRoundedRect(box, 2.5, 2.5);
      p.setPen(c_text_fg);
      p.drawText(box, Qt::AlignCenter, label);
    };

    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setClipRect(r);

    // 1. Automatic Update Review highlights (§12.12.3.1: CHRVID01/02, CHRVDEL1/2)
    if (draw_auto) {
      for (const auto& it : auto_update_diff_->items) {
        const QPointF anc = project(r, west_, south_, east_, north_, it.anchor.lon, it.anchor.lat);
        const bool is_add = (it.change == s100::AutoUpdateChangeKind::Added);
        const bool is_del = (it.change == s100::AutoUpdateChangeKind::Deleted);
        const bool is_mod = (it.change == s100::AutoUpdateChangeKind::Modified);

        if (is_add || is_mod) {
          QPen pen(c_add, 2.4, Qt::SolidLine);
          draw_geom(it.geometry, pen);
          p.setPen(QPen(c_add, 2.2));
          p.setBrush(Qt::NoBrush);
          p.drawEllipse(anc, 8.0, 8.0);
          p.setBrush(c_add);
          p.drawEllipse(anc, 2.2, 2.2);
        }
        if (is_del || is_mod) {
          QPen pen(c_del, 2.2, Qt::DashLine);
          draw_geom(it.geometry, pen);
          const qreal rad = is_mod ? 10.5 : 8.0;
          p.setPen(QPen(c_del, 2.2));
          p.setBrush(Qt::NoBrush);
          p.drawEllipse(anc, rad, rad);
          p.drawLine(QPointF(anc.x() - rad * 0.72, anc.y() - rad * 0.72),
                     QPointF(anc.x() + rad * 0.72, anc.y() + rad * 0.72));
        }
        const QString tag = is_add ? QStringLiteral("+ADD")
                                   : (is_del ? QStringLiteral("-DEL") : QStringLiteral("~MOD"));
        draw_badge(anc, tag, is_del ? c_del : c_add);
      }
    }

    // 2. Manual Updates & Mariner/Manufacturer Notes (§12.12.1, §12.12.2, §12.12.4)
    // Archived records are strictly excluded from active chart display.
    if (draw_manual) {
      for (const auto* u : manual_update_store_->active_updates()) {
        const s100::Point ap = u->anchor();
        const QPointF anc = project(r, west_, south_, east_, north_, ap.lon, ap.lat);
        const bool is_add = (u->action == s100::ManualUpdateAction::Add || u->is_non_official);
        const bool is_del = (!u->is_non_official && u->action == s100::ManualUpdateAction::Delete);
        const bool is_mod = (!u->is_non_official && u->action == s100::ManualUpdateAction::Modify);
        const bool closed = (u->geometry_type == s100::UpdateGeometryKind::Surface);

        if (is_add || is_mod) {
          QPen pen(c_man_add, 2.2, Qt::DashDotLine);
          draw_poly_or_line(u->coordinates, closed, pen);
          p.setPen(QPen(c_man_add, 2.2));
          p.setBrush(Qt::NoBrush);
          p.drawRect(QRectF(anc.x() - 7.0, anc.y() - 7.0, 14.0, 14.0));
        }
        if (is_del || is_mod) {
          QPen pen(c_man_del, 2.2, Qt::DashLine);
          draw_poly_or_line(u->coordinates, closed, pen);
          p.setPen(QPen(c_man_del, 2.2));
          p.drawLine(QPointF(anc.x() - 8.0, anc.y() - 8.0), QPointF(anc.x() + 8.0, anc.y() + 8.0));
          p.drawLine(QPointF(anc.x() + 8.0, anc.y() - 8.0), QPointF(anc.x() - 8.0, anc.y() + 8.0));
        }
        const QString tag = u->is_non_official
                                ? QStringLiteral("[NO] %1").arg(QString::fromStdString(u->id))
                                : QStringLiteral("[%1] %2")
                                      .arg(is_del ? QStringLiteral("M-")
                                                  : (is_mod ? QStringLiteral("M~") : QStringLiteral("M+")),
                                           QString::fromStdString(u->id));
        draw_badge(anc, tag, is_del ? c_man_del : c_man_add);
      }

      for (const auto* n : manual_update_store_->active_notes()) {
        const QPointF pt = project(r, west_, south_, east_, north_, n->lon, n->lat);
        const s100::NoteRgb rgb = s100::mariner_note_colour(n->origin, ur_palette_name_);
        const QColor nc(rgb.r, rgb.g, rgb.b);
        p.setPen(QPen(nc, 2.2));
        p.setBrush(QColor(rgb.r, rgb.g, rgb.b, is_night ? 90 : 140));
        if (n->kind == s100::MarinerNoteKind::CautionNote) {
          QPolygonF tri;
          tri << QPointF(pt.x(), pt.y() - 9.0)
              << QPointF(pt.x() + 8.5, pt.y() + 7.0)
              << QPointF(pt.x() - 8.5, pt.y() + 7.0);
          p.drawPolygon(tri);
        } else {
          p.drawRoundedRect(QRectF(pt.x() - 7.5, pt.y() - 7.5, 15.0, 15.0), 3.0, 3.0);
        }
        const QString glyph = (n->kind == s100::MarinerNoteKind::CautionNote)
                                  ? QStringLiteral("!")
                                  : QStringLiteral("i");
        QFont gf = p.font();
        gf.setPointSizeF(8.0);
        gf.setBold(true);
        p.setFont(gf);
        p.setPen(is_night ? QColor(235, 235, 240) : QColor(20, 20, 20));
        p.drawText(QRectF(pt.x() - 7.0, pt.y() - 7.0, 14.0, 14.0), Qt::AlignCenter, glyph);
        draw_badge(pt, QString::fromStdString(n->id), nc);
      }
    }

    p.restore();
  }

  void paintImoElements(QPainter& p, const QRectF& r, long view_scale) {
    if (!imo_elements_enabled_) return;
    const s100::Bounds vp{west_, south_, east_, north_, true};
    const double ppm = mm_to_px(this, 1.0);
    const s100::ImoElementsLayout lay = s100::compute_imo_elements_layout(
        view_scale, vp, r.width(), r.height(), ppm, 0.0, "Standard");

    p.save();
    p.setClipping(false);

    // 1. Scale bar (SCALEB10: 10 alternating CHGRD/SCLBR; SCALEB11: 5 alternating SNDG2/SNDG1)
    const int segs = (lay.scale_bar_kind == s100::ScaleBarKind::ScaleB10) ? 10 : 5;
    const QColor c_even = (lay.scale_bar_kind == s100::ScaleBarKind::ScaleB10)
                              ? palette_.get("SCLBR", QColor(210, 90, 20))
                              : palette_.get("SNDG2", QColor(40, 40, 40));
    const QColor c_odd = (lay.scale_bar_kind == s100::ScaleBarKind::ScaleB10)
                             ? palette_.get("CHGRD", QColor(120, 130, 140))
                             : palette_.get("SNDG1", QColor(150, 155, 160));
    const qreal bar_w = std::max<qreal>(4.0, lay.scale_bar_half_width_px * 2.0);
    const qreal bar_x = r.left() + lay.scale_bar_x_px - bar_w * 0.5;
    const qreal seg_h = lay.scale_bar_height_px / static_cast<qreal>(segs);
    p.setPen(Qt::NoPen);
    for (int i = 0; i < segs; ++i) {
      const qreal y1 = r.top() + lay.scale_bar_bottom_y_px - (i + 1) * seg_h;
      p.setBrush((i % 2 == 0) ? c_even : c_odd);
      p.drawRect(QRectF(bar_x, y1, bar_w, seg_h));
    }
    const QColor chblk = palette_.get("CHBLK", QColor(20, 20, 20));
    p.setPen(QPen(chblk, 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawRect(QRectF(bar_x, r.top() + lay.scale_bar_top_y_px, bar_w, lay.scale_bar_height_px));

    QFont sf = p.font();
    sf.setPointSizeF(8.0);
    sf.setBold(true);
    p.setFont(sf);
    const QString bar_lbl = (lay.scale_bar_kind == s100::ScaleBarKind::ScaleB10)
                                ? QStringLiteral("1 NM (SCALEB10)")
                                : QStringLiteral("10 NM (SCALEB11)");
    p.setPen(chblk);
    p.drawText(QPointF(bar_x + bar_w + 4.0, r.top() + lay.scale_bar_bottom_y_px - 2.0), bar_lbl);

    // 2. North arrow (NORTHAR1) top-left, strictly clear of scale bar
    const QPointF na_center(r.left() + lay.north_arrow_x_px, r.top() + lay.north_arrow_y_px);
    if (QSvgRenderer* na_svg = symbol_cache_.get("NORTHAR1")) {
      p.save();
      p.translate(na_center);
      if (lay.north_arrow_rotation_deg != 0.0) p.rotate(lay.north_arrow_rotation_deg);
      const qreal sc = mm_to_px(this, 1.0);
      const QRectF vb = na_svg->viewBoxF();
      na_svg->render(&p, QRectF(vb.x() * sc, vb.y() * sc, vb.width() * sc, vb.height() * sc));
      p.restore();
    } else {
      const QColor sclbr = palette_.get("SCLBR", QColor(210, 90, 20));
      p.save();
      p.translate(na_center);
      if (lay.north_arrow_rotation_deg != 0.0) p.rotate(lay.north_arrow_rotation_deg);
      p.setPen(QPen(sclbr, 2.0));
      p.drawLine(QPointF(0, 14), QPointF(0, -14));
      QPolygonF tip;
      tip << QPointF(-5, -6) << QPointF(5, -6) << QPointF(0, -16);
      p.setBrush(sclbr);
      p.drawPolygon(tip);
      p.restore();
    }

    // 3. Display Mode indication (S-98 §12.10.4) top-left next to north arrow
    const QString mode_msg = QString("Mode: %1 | 1:%2")
                                 .arg(QString::fromStdString(lay.display_mode_label))
                                 .arg(view_scale > 0 ? view_scale : 0);
    const QFontMetrics fm(sf);
    const QRect tb = fm.boundingRect(mode_msg);
    const QRectF mbox(na_center.x() + 18.0, r.top() + 8.0, tb.width() + 14.0, tb.height() + 8.0);
    QColor mbg = palette_.by_token.contains(QStringLiteral("UIBCK"))
                     ? palette_.get("UIBCK")
                     : palette_.get("NODTA", QColor(235, 240, 245));
    mbg.setAlpha(220);
    const QColor mbd = palette_.by_token.contains(QStringLiteral("UIBDR"))
                           ? palette_.get("UIBDR")
                           : palette_.get("CHGRD", QColor(120, 130, 140));
    p.setBrush(mbg);
    p.setPen(QPen(mbd, 1.0));
    p.drawRoundedRect(mbox, 3.0, 3.0);
    p.setPen(chblk);
    p.drawText(mbox, Qt::AlignCenter, mode_msg);

    p.restore();
  }


public:
  bool isSysdbMode() const { return sysdb_.has_value(); }

  void setPickReportCallback(std::function<void(const s100::SysdbPickReport&)> cb) {
    pick_report_cb_ = std::move(cb);
  }

  void clearSysdbPickMarker() {
    sysdb_pick_marker_.reset();
    update();
  }

  const s100::SysdbPickReport& lastSysdbPickReport() const { return last_sysdb_pick_report_; }

  s100::SysdbPickReport pickSysdbAt(double lon, double lat) {
    s100::SysdbPickReport empty;
    empty.lon = lon;
    empty.lat = lat;
    if (!sysdb_.has_value()) return empty;

    const int eff_w = std::max(width(), 640);
    const long vs = view_scale_override_ > 0
                        ? view_scale_override_
                        : compute_view_scale_denom(west_, south_, east_, north_, eff_w);
    const std::uint64_t msvs = vs > 0 ? static_cast<std::uint64_t>(vs) : 0ULL;
    const s100::Bounds vp_bounds{west_, south_, east_, north_, true};

    const auto sel = s100::select_datasets_for_viewport(*sysdb_, vp_bounds, msvs);
    const auto masks = s100::assign_masks(sel);
    const auto ov_sel = s100::select_sysdb_overlays(*sysdb_, vp_bounds, msvs, overlay_visibility_);

    s100::SysdbPickRequest req;
    req.lon = lon;
    req.lat = lat;
    req.tol_deg = std::max(0.001, (east_ - west_) * (8.0 / static_cast<double>(eff_w)));
    req.msvs_denom = msvs;
    req.fc = fc_;
    req.wla_mode = wla_mode_;
    req.wla_time_iso = wla_time_iso_;
    req.wla_from_iso = wla_from_iso_;
    req.wla_to_iso = wla_to_iso_;
    req.viewing_date = viewing_date_;

    // Keep filtered instruction copies alive for the duration of compute_sysdb_pick_report.
    std::vector<s100::DrawingInstructions> filtered_dis;
    filtered_dis.reserve(sel.dataset_keys.size());

    for (const auto& dk : sel.dataset_keys) {
      auto* entry = ensure_sysdb_dataset_loaded(dk);
      if (!entry) continue;
      s100::DrawingInstructions fdi;
      fdi.reserve(entry->instructions.size());
      for (const auto& di : entry->instructions) {
        if (!s100::visible_by_viewing_group(di, hidden_viewing_groups_)) continue;
        if (vs > 0 && !s100::visible_at_scale(di, vs, ignore_scale_minimum_)) continue;
        fdi.push_back(di);
      }
      filtered_dis.push_back(std::move(fdi));

      s100::SysdbPickEncInput ein;
      ein.dataset_key = dk;
      ein.dataset = &entry->ds;
      ein.instructions = &filtered_dis.back();
      if (const auto* dm = masks.find_dataset_mask(dk)) {
        ein.obscuring_mask = &dm->mask;
      }
      req.encs.push_back(std::move(ein));
    }

    // Collect S-104 inputs first for WLA evaluation on S-102.
    std::vector<s100::WlaS104Input> wla_s104_inputs;
    for (const auto& item : ov_sel.overlays) {
      auto* entry = ensure_sysdb_overlay_loaded(item);
      if (!entry) continue;
      if (item.product == s100::ProductId::S104 && entry->ds.water_level) {
        bool s104_time_visible = true;
        if (!display_time_iso_.empty()) {
          const auto tsel =
              s100::select_water_level_frame_s98(*entry->ds.water_level, display_time_iso_);
          s104_time_visible = tsel.visible;
          if (tsel.visible) {
            entry->ds.water_level->set_active_frame(tsel.frame_index);
          }
        } else if (sysdb_s104_frame_ >= 0) {
          entry->ds.water_level->set_active_frame(static_cast<std::size_t>(sysdb_s104_frame_));
        } else if (!sysdb_s104_time_.empty()) {
          entry->ds.water_level->set_active_time(sysdb_s104_time_);
        }
        s100::SysdbPickS104Input s104_in;
        s104_in.dataset_key = item.dataset_key;
        s104_in.water_level = &(*entry->ds.water_level);
        s104_in.minimum_display_scale = item.minimum_display_scale.value_or(0);
        s104_in.maximum_display_scale = item.maximum_display_scale.value_or(0);
        s104_in.visible = overlay_visibility_.s104 && s104_time_visible;
        req.s104s.push_back(s104_in);

        s100::WlaS104Input wi;
        wi.dataset = &(*entry->ds.water_level);
        wi.minimum_display_scale = item.minimum_display_scale.value_or(0);
        wi.maximum_display_scale = item.maximum_display_scale.value_or(0);
        wla_s104_inputs.push_back(wi);
      }
    }

    // Compute WLA results for S-102 overlays if WLA is active (reusing wla_cache_).
    std::string wla_sig;
    if (wla_mode_ != s100::WlaMode::Off) {
      wla_sig = std::to_string(static_cast<int>(wla_mode_)) + "|" + wla_time_iso_ + "|" +
                wla_from_iso_ + "|" + wla_to_iso_ + "|" + std::to_string(msvs) + "|" +
                std::to_string(wla_s104_inputs.size());
    }

    for (const auto& item : ov_sel.overlays) {
      auto* entry = ensure_sysdb_overlay_loaded(item);
      if (!entry) continue;
      if (item.product == s100::ProductId::S102 && entry->ds.coverage) {
        const s100::WaterLevelAdjustmentResult* wla_ptr = nullptr;
        if (wla_mode_ != s100::WlaMode::Off && overlay_visibility_.s102) {
          auto& wce = wla_cache_[item.dataset_key];
          if (wce.sig != wla_sig) {
            s100::WaterLevelAdjustmentOptions wopts;
            wopts.mode = wla_mode_;
            wopts.time_iso = wla_time_iso_;
            wopts.from_iso = wla_from_iso_;
            wopts.to_iso = wla_to_iso_;
            wopts.msvs_denom = msvs;
            wce.result = s100::compute_water_level_adjustment(
                *entry->ds.coverage, wla_s104_inputs, wopts);
            wce.sig = wla_sig;
          }
          wla_ptr = &wce.result;
        }
        s100::SysdbPickS102Input s102_in;
        s102_in.dataset_key = item.dataset_key;
        s102_in.coverage = &(*entry->ds.coverage);
        s102_in.wla_result = wla_ptr;
        s102_in.visible = overlay_visibility_.s102;
        req.s102s.push_back(s102_in);
      } else if (item.product == s100::ProductId::S111 && entry->ds.current) {
        bool s111_time_visible = true;
        if (!display_time_iso_.empty()) {
          const auto tsel =
              s100::select_current_frame_s98(*entry->ds.current, display_time_iso_);
          s111_time_visible = tsel.visible;
          if (tsel.visible) {
            entry->ds.current->set_active_frame(tsel.frame_index);
          }
        } else if (sysdb_s111_frame_ >= 0) {
          entry->ds.current->set_active_frame(static_cast<std::size_t>(sysdb_s111_frame_));
        } else if (!sysdb_s111_time_.empty()) {
          entry->ds.current->set_active_time(sysdb_s111_time_);
        }
        s100::SysdbPickS111Input s111_in;
        s111_in.dataset_key = item.dataset_key;
        s111_in.current = &(*entry->ds.current);
        s111_in.visible = overlay_visibility_.s111 && s111_time_visible;
        req.s111s.push_back(s111_in);
      } else if (item.product == s100::ProductId::S124 && entry->ds.nav_warnings) {
        s100::SysdbPickS124Input s124_in;
        s124_in.dataset_key = item.dataset_key;
        s124_in.nav_warnings = entry->filtered_nav_warnings
                                   ? &(*entry->filtered_nav_warnings)
                                   : &(*entry->ds.nav_warnings);
        s124_in.visible = overlay_visibility_.s124;
        req.s124s.push_back(s124_in);
      }
    }

    last_sysdb_pick_report_ = s100::compute_sysdb_pick_report(req);
    sysdb_pick_marker_ = s100::Point{lon, lat};
    update();
    if (pick_report_cb_) pick_report_cb_(last_sysdb_pick_report_);
    return last_sysdb_pick_report_;
  }

  void mousePressEvent(QMouseEvent* e) override {
    const auto pick = s100::pick_wgs84(static_cast<float>(e->position().x()),
                                       static_cast<float>(e->position().y()),
                                       static_cast<float>(width()), static_cast<float>(height()),
                                       west_, south_, east_, north_);
    if (status_cb_) {
      status_cb_(QString("pick WGS84 lon=%1 lat=%2")
                     .arg(pick.lon, 0, 'f', 8)
                     .arg(pick.lat, 0, 'f', 8));
    }
    if (sysdb_.has_value()) {
      (void)pickSysdbAt(pick.lon, pick.lat);
    }
  }

 private:
  void draw_arrow(QPainter& p, const QRectF& r, const s100::DrawingInstruction& di) {
    // S-111: prefer PC SCAROW*.svg via SymbolCache; else private triangle glyph.
    if (!di.symbol_ref.empty() && di.symbol_ref != "Arrow") {
      QSvgRenderer* svg = symbol_cache_.get(di.symbol_ref);
      if (svg) {
        for (const auto& g : di.geometries) {
          if (g.kind != s100::GeometryKind::Point) continue;
          const QPointF s = project(r, west_, south_, east_, north_, g.point.lon, g.point.lat);
          p.save();
          p.translate(s);
          p.rotate(di.rotation);
          const qreal scale = (di.scale_factor > 0.0 ? std::max(0.4, di.scale_factor) : 0.4) *
                              mm_to_px(this, 1.0);
          const QRectF vb = svg->viewBoxF();
          svg->render(&p, QRectF(vb.x() * scale, vb.y() * scale, vb.width() * scale, vb.height() * scale));
          p.restore();
        }
        return;
      }
    }
    // Fallback triangle (pre-PC "Arrow" glyph).
    const std::string token = di.fill_ref.empty() ? "CHGRD" : di.fill_ref;
    const QColor col = palette_.get(token, QColor(80, 80, 80));
    // Length proportional to scale_factor (speed_ms); clamp for visibility.
    const qreal speed = di.scale_factor > 0.0 ? di.scale_factor : 0.5;
    const qreal len = qBound(8.0 + speed * 14.0, 6.0, 48.0);
    const qreal head = qBound(len * 0.35, 4.0, 14.0);
    QPen pen(col, 1.5);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(col);
    for (const auto& g : di.geometries) {
      if (g.kind != s100::GeometryKind::Point) continue;
      const QPointF s = project(r, west_, south_, east_, north_, g.point.lon, g.point.lat);
      p.save();
      p.translate(s);
      // direction_deg: clockwise from true N; Qt rotate is clockwise when Y grows down.
      p.rotate(di.rotation);
      // Shaft toward "from" direction (north = -Y before rotate).
      const QPointF tip(0, -len);
      const QPointF base(0, 0);
      p.drawLine(base, tip);
      QPolygonF tri;
      tri << tip << QPointF(-head * 0.45, -len + head) << QPointF(head * 0.45, -len + head);
      p.drawPolygon(tri);
      p.restore();
    }
  }

  void draw_coverage(QPainter& p, const QRectF& r, const s100::DrawingInstruction& di,
                     const s100::Dataset* ds_override = nullptr) {
    if (di.command != "CoverageFill") return;
    const s100::Dataset* ds_ptr = ds_override ? ds_override : (dataset_ ? &*dataset_ : nullptr);
    if (!ds_ptr) return;
    const s100::CoverageGrid* grid_ptr = nullptr;
    if (ds_ptr->coverage && !ds_ptr->coverage->grids.empty()) {
      const auto& cov = *ds_ptr->coverage;
      std::size_t grid_index = 0;
      bool found = false;
      for (std::size_t i = 0; i < cov.features.size(); ++i) {
        if (cov.features[i].id == di.feature_id) {
          grid_index = i < cov.grids.size() ? i : 0;
          found = true;
          break;
        }
      }
      if (!found && di.feature_id >= 1 &&
          static_cast<std::size_t>(di.feature_id) <= cov.grids.size())
        grid_index = static_cast<std::size_t>(di.feature_id - 1);
      grid_ptr = &cov.grids[grid_index];
    } else if (ds_ptr->water_level) {
      if (const auto* fr = ds_ptr->water_level->active()) grid_ptr = &fr->grid;
    }
    if (!grid_ptr) return;
    const s100::CoverageGrid& grid = *grid_ptr;
    if (grid.ncols == 0 || grid.nrows == 0 || !grid.bounds_valid) return;
    const auto bands = parse_coverage_bands(di);
    if (bands.empty()) return;

    // Rasterize at grid resolution (cap edges for huge cells), then draw into geographic envelope.
    constexpr int kMaxEdge = 2048;
    const int out_w = static_cast<int>(std::min<std::size_t>(grid.ncols, kMaxEdge));
    const int out_h = static_cast<int>(std::min<std::size_t>(grid.nrows, kMaxEdge));
    if (out_w <= 0 || out_h <= 0) return;
    QImage img(out_w, out_h, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);

    for (int y = 0; y < out_h; ++y) {
      const std::size_t row =
          static_cast<std::size_t>((static_cast<double>(y) + 0.5) * grid.nrows / out_h);
      for (int x = 0; x < out_w; ++x) {
        const std::size_t col =
            static_cast<std::size_t>((static_cast<double>(x) + 0.5) * grid.ncols / out_w);
        s100::CoverageSample sm;
        if (!grid.sample_cell(row, col, sm)) continue;
        const bool unc_layer = (di.coverage_attribute == "uncertainty");
        float value = 0;
        if (unc_layer) {
          if (!sm.has_uncertainty) continue;
          value = sm.uncertainty;
        } else {
          if (!sm.has_depth) continue;
          value = sm.depth;
        }
        const std::string* token = nullptr;
        double tr = 0;
        for (const auto& b : bands) {
          if (b.matches(value)) {
            token = &b.token;
            tr = b.transparency;
            break;
          }
        }
        if (!token) continue;
        const QColor c = palette_.get_alpha(*token, tr);
        img.setPixel(x, out_h - 1 - y, c.rgba());  // image row0 = north
      }
    }

    const QPointF tl = project(r, west_, south_, east_, north_, grid.west, grid.north);
    const QPointF br = project(r, west_, south_, east_, north_, grid.east, grid.south);
    const QRectF dest(tl, br);
    p.drawImage(dest.normalized(), img);
  }

  void draw_area(QPainter& p, const QRectF& r, const s100::Feature& f,
                 const s100::DrawingInstruction& di) {
    const auto geoms = paint_geometries(di, f);
    QPainterPath path;
    path.setFillRule(Qt::OddEvenFill);
    const s100::Geometry* first_poly = nullptr;
    for (const s100::Geometry* gp : geoms) {
      if (gp->kind != s100::GeometryKind::Polygon) continue;
      if (!first_poly) first_poly = gp;
      for (const auto& ring : gp->polygon) {
        QPolygonF poly;
        for (const auto& pt : ring.points)
          poly << project(r, west_, south_, east_, north_, pt.lon, pt.lat);
        path.addPolygon(poly);
        path.closeSubpath();
      }
    }
    if (path.isEmpty()) return;

    // ColorFill: solid token from active Day/Dusk/Night palette.
    if (di.command == "ColorFill") {
      const QColor fill = palette_.get_alpha(di.fill_ref, di.fill_transparency);
      p.setBrush(fill);
      p.setPen(Qt::NoPen);
      p.drawPath(path);
      return;
    }

    // AreaFillReference / SymbolFill: tile PC AreaFills/<ref>.xml symbolFill lattice.
    if (di.command != "AreaFillReference" && di.command != "SymbolFill") return;
    const AreaFillDef& af = area_fill(di.fill_ref);
    if (af.kind != AreaFillDef::Kind::SymbolFill) return;
    const qreal mm = mm_to_px(this, 1.0);
    QRectF vb;
    const QImage* tile = symbol_cache_.pattern_tile(af.symbol_ref, mm, &vb);
    if (!tile || tile->isNull()) return;

    // Portrayal CRS y-up → screen y-down.
    const QPointF v1(af.v1x * mm, -af.v1y * mm);
    const QPointF v2(af.v2x * mm, -af.v2y * mm);
    const qreal det = v1.x() * v2.y() - v1.y() * v2.x();
    if (std::abs(det) < 1e-9) return;

    QPointF origin;
    if (af.area_crs == "LocalGeometry") {
      // Local: lattice origin at first vertex of the outer ring.
      if (first_poly && !first_poly->polygon.empty() &&
          !first_poly->polygon.front().points.empty()) {
        const auto& pt = first_poly->polygon.front().points.front();
        origin = project(r, west_, south_, east_, north_, pt.lon, pt.lat);
      } else {
        origin = path.boundingRect().topLeft();
      }
    } else {
      // GlobalGeometry: common geographic anchor so adjacent features' patterns align.
      origin = project(r, west_, south_, east_, north_, 0.0, 0.0);
    }

    // Offset from lattice pivot to tile top-left (viewBox origin).
    const QPointF tile_origin(vb.x() * mm, vb.y() * mm);
    const int pw = tile->width();
    const int ph = tile->height();

    const qreal pad =
        std::max(static_cast<qreal>(pw), static_cast<qreal>(ph)) +
        std::max(v1.manhattanLength(), v2.manhattanLength());
    const QRectF cover = path.boundingRect().adjusted(-pad, -pad, pad, pad);

    auto to_ij = [&](const QPointF& pt) {
      const qreal dx = pt.x() - origin.x();
      const qreal dy = pt.y() - origin.y();
      const qreal i = (dx * v2.y() - dy * v2.x()) / det;
      const qreal j = (v1.x() * dy - v1.y() * dx) / det;
      return QPointF(i, j);
    };

    qreal imin = 1e300, imax = -1e300, jmin = 1e300, jmax = -1e300;
    const QPointF corners[4] = {cover.topLeft(), cover.topRight(), cover.bottomLeft(),
                                cover.bottomRight()};
    for (const QPointF& c : corners) {
      const QPointF ij = to_ij(c);
      imin = std::min(imin, ij.x());
      imax = std::max(imax, ij.x());
      jmin = std::min(jmin, ij.y());
      jmax = std::max(jmax, ij.y());
    }
    const int i0 = static_cast<int>(std::floor(imin)) - 1;
    const int i1 = static_cast<int>(std::ceil(imax)) + 1;
    const int j0 = static_cast<int>(std::floor(jmin)) - 1;
    const int j1 = static_cast<int>(std::ceil(jmax)) + 1;

    p.save();
    if (af.clip_symbols) p.setClipPath(path);
    for (int j = j0; j <= j1; ++j) {
      for (int i = i0; i <= i1; ++i) {
        const QPointF pt(origin.x() + i * v1.x() + j * v2.x(),
                         origin.y() + i * v1.y() + j * v2.y());
        if (!cover.contains(pt)) continue;
        p.drawImage(pt + tile_origin, *tile);
      }
    }
    p.restore();
  }

  void draw_line(QPainter& p, const QRectF& r, const s100::Feature& f,
                 const s100::DrawingInstruction& di) {
    double width_mm = 0.32;
    std::string colour = "CHGRD";
    bool dashed = false;
    double dash_len = 2.0, gap_len = 2.0;

    if (!di.line_styles.empty()) {
      const auto& ls = di.line_styles.front();
      if (ls.width > 0) width_mm = ls.width;
      if (!ls.colour.empty()) colour = ls.colour;
      if (ls.has_dash) {
        dashed = true;
        dash_len = ls.dash_length > 0 ? ls.dash_length : 2.0;
        const double interval = ls.interval_length > 0 ? ls.interval_length : (dash_len * 2);
        gap_len = std::max(0.1, interval - dash_len);
      }
    } else if (!di.line_style_ref.empty() && di.line_style_ref != "_simple_") {
      const NamedLineStyle& ns = named_line(di.line_style_ref);
      width_mm = ns.width_mm;
      colour = ns.colour;
      dashed = ns.has_dash;
    }

    QPen pen(palette_.get(colour), mm_to_px(this, width_mm));
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    if (dashed) {
      const qreal d = mm_to_px(this, dash_len);
      const qreal g = mm_to_px(this, gap_len);
      pen.setStyle(Qt::CustomDashLine);
      pen.setDashPattern({d / pen.widthF(), g / pen.widthF()});
    }
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    for (const s100::Geometry* gp : paint_geometries(di, f)) {
      if (gp->kind == s100::GeometryKind::LineString) {
        QPolygonF line;
        for (const auto& pt : gp->line)
          line << project(r, west_, south_, east_, north_, pt.lon, pt.lat);
        p.drawPolyline(line);
      } else if (gp->kind == s100::GeometryKind::Polygon) {
        // Area boundary (LineInstruction on a surface without SpatialReference clip).
        for (const auto& ring : gp->polygon) {
          QPolygonF poly;
          for (const auto& pt : ring.points)
            poly << project(r, west_, south_, east_, north_, pt.lon, pt.lat);
          if (!poly.isEmpty()) poly << poly.front();
          p.drawPolyline(poly);
        }
      }
    }
  }

  void draw_point(QPainter& p, const QRectF& r, const s100::Feature& f,
                  const s100::DrawingInstruction& di,
                  const std::vector<s100::Point3>* visible_points_override = nullptr) {
    // PointInstruction: PC Symbols/<symbol_ref>.svg via QSvgRenderer. CSS class tokens
    // (fCHBLK / sSNDG1 / …) are remapped through the active Day/Dusk/Night colour profile at load.
    QSvgRenderer* svg = symbol_cache_.get(di.symbol_ref);
    auto paint_one = [&](QPointF s) {
      const qreal ox = mm_to_px(this, di.offset_x);
      const qreal oy = -mm_to_px(this, di.offset_y);  // LocalOffset y up in portrayal CRS
      if (svg) {
        p.save();
        p.translate(s.x() + ox, s.y() + oy);
        if (di.rotation != 0.0) p.rotate(di.rotation);
        const qreal scale = (di.scale_factor > 0.0 ? di.scale_factor : 1.0) * mm_to_px(this, 1.0);
        // SVG user units match mm (width/height "…mm" ≈ viewBox size). Pivot is (0,0).
        const QRectF vb = svg->viewBoxF();
        svg->render(&p, QRectF(vb.x() * scale, vb.y() * scale, vb.width() * scale, vb.height() * scale));
        p.restore();
        return;
      }
      // Missing SVG file: tiny CHBLK dot (not magenta) so absent assets stay visible.
      p.setPen(Qt::NoPen);
      p.setBrush(palette_.get("CHBLK", Qt::black));
      p.drawEllipse(QPointF(s.x() + ox, s.y() + oy), 2.0, 2.0);
    };

    if (visible_points_override && !visible_points_override->empty()) {
      for (const auto& pt : *visible_points_override)
        paint_one(project(r, west_, south_, east_, north_, pt.lon, pt.lat));
      return;
    }
    for (const s100::Geometry* gp : paint_geometries(di, f)) {
      if (gp->kind == s100::GeometryKind::Point) {
        paint_one(project(r, west_, south_, east_, north_, gp->point.lon, gp->point.lat));
      } else if (gp->kind == s100::GeometryKind::MultiPoint) {
        for (const auto& pt : gp->multipoint)
          paint_one(project(r, west_, south_, east_, north_, pt.lon, pt.lat));
      } else {
        // Curve SpatialReference + LinePlacement: anchor at mid-point of the referenced curve.
        paint_one(geometry_anchor(*gp, r, west_, south_, east_, north_));
      }
    }
  }

  const NamedLineStyle& named_line(const std::string& ref) {
    auto it = named_line_cache_.find(ref);
    if (it != named_line_cache_.end()) return it->second;
    NamedLineStyle ns = load_named_line_style(pc_root_ / "LineStyles", ref);
    return named_line_cache_.emplace(ref, std::move(ns)).first->second;
  }

  const AreaFillDef& area_fill(const std::string& ref) {
    auto it = area_fill_cache_.find(ref);
    if (it != area_fill_cache_.end()) return it->second;
    AreaFillDef af = load_area_fill(pc_root_ / "AreaFills", ref);
    return area_fill_cache_.emplace(ref, std::move(af)).first->second;
  }

  CachedDataset* ensure_sysdb_dataset_loaded(const std::string& dataset_key) {
    if (auto it = sysdb_cache_.find(dataset_key); it != sysdb_cache_.end()) return &it->second;
    if (sysdb_failed_keys_.count(dataset_key) > 0) return nullptr;
    if (!sysdb_ || !fc_ || !pc_) return nullptr;
    CachedDataset cd;
    std::string err;
    if (!s100::viewer::load_sysdb_dataset(*sysdb_, dataset_key, cd.ds, &err)) {
      std::fprintf(stderr, "sysdb load failed (%s): %s\n", dataset_key.c_str(), err.c_str());
      sysdb_failed_keys_.insert(dataset_key);
      return nullptr;
    }
    s100::ClassifyResult cr;
    s100::classify_layers(cd.ds, *fc_, &cr);
    s100::PortrayalSession session(*fc_, *pc_);
    s100::PortrayalStats ps;
    std::string perr;
    const auto* di = session.portray(cd.ds, &ps, &perr);
    if (!di) {
      std::fprintf(stderr, "sysdb portray failed (%s): %s\n", dataset_key.c_str(), perr.c_str());
      sysdb_failed_keys_.insert(dataset_key);
      return nullptr;
    }
    cd.instructions = *di;
    cd.by_id.reserve(cd.ds.features.size());
    for (const auto& f : cd.ds.features) cd.by_id[f.id] = &f;
    cd.sounding_datum = s100::extract_s101_sounding_datum(cd.ds);
    auto [it, ok] = sysdb_cache_.emplace(dataset_key, std::move(cd));
    (void)ok;
    return &it->second;
  }

  void repor_sysdb_time_product(s100::ProductId prod) {
    for (auto& [k, cd] : sysdb_overlay_cache_) {
      if (cd.ds.product != prod) continue;
      if (prod == s100::ProductId::S104 && cd.ds.water_level) {
        auto& wl = *cd.ds.water_level;
        if (sysdb_s104_frame_ >= 0) wl.set_active_frame(static_cast<std::size_t>(sysdb_s104_frame_));
        if (!sysdb_s104_time_.empty()) wl.set_active_time(sysdb_s104_time_);
        s100::DrawingInstructions wl_di;
        std::string e104;
        if (s100::portray_water_level(wl, wl_di, &e104)) {
          cd.instructions = std::move(wl_di);
        }
      } else if (prod == s100::ProductId::S111 && cd.ds.current) {
        auto& cur = *cd.ds.current;
        if (sysdb_s111_frame_ >= 0) cur.set_active_frame(static_cast<std::size_t>(sysdb_s111_frame_));
        if (!sysdb_s111_time_.empty()) cur.set_active_time(sysdb_s111_time_);
        s100::DrawingInstructions cur_di;
        std::string e111;
        if (s100::portray_current(cur, cur_di, &e111)) {
          cd.instructions = std::move(cur_di);
        }
      }
    }
  }

  bool ensure_s102_catalogues() {
    if (have_s102_cat_) return s102_cat_ok_;
    have_s102_cat_ = true;
    std::string err;
    const std::string fc_p = catalogue_stdstring(S100_DEFAULT_S102_FC);
    const std::string pc_p = catalogue_stdstring(S100_DEFAULT_S102_PC);
    if (!fc_p.empty() && !pc_p.empty() &&
        s100::load_feature_catalogue(fc_p, fc102_, &err) &&
        s100::load_portrayal_catalogue(pc_p, pc102_, &err)) {
      s102_cat_ok_ = true;
    }
    return s102_cat_ok_;
  }

  void rebuild_sysdb_s124_overlays() {
    for (auto& [key, cd] : sysdb_overlay_cache_) {
      if (cd.ds.product != s100::ProductId::S124 || !cd.ds.nav_warnings) continue;
      navwarn_mgr_.register_dataset(key, *cd.ds.nav_warnings);
      cd.filtered_nav_warnings =
          navwarn_mgr_.build_filtered_s124_dataset(*cd.ds.nav_warnings, display_time_iso_);
      cd.instructions.clear();
      if (!cd.filtered_nav_warnings->warnings.empty()) {
        std::string perr;
        bool ok = false;
        if (ensure_s124_catalogues()) {
          ok = s100::portray_nav_warnings_pc(*cd.filtered_nav_warnings, fc124_, pc124_,
                                             cd.instructions, nullptr, &perr);
        }
        if (!ok) {
          cd.instructions.clear();
          s100::portray_nav_warnings(*cd.filtered_nav_warnings, cd.instructions, &perr);
        }
      }
    }
    if (navwarn_list_cb_) navwarn_list_cb_(formatNavWarnListText());
  }

  bool ensure_s124_catalogues() {
    if (have_s124_cat_) return s124_cat_ok_;
    have_s124_cat_ = true;
    std::string err;
    const std::string fc_p = catalogue_stdstring(S100_DEFAULT_S124_FC);
    const std::string pc_p = catalogue_stdstring(S100_DEFAULT_S124_PC);
    if (!fc_p.empty() && !pc_p.empty() &&
        s100::load_feature_catalogue(fc_p, fc124_, &err) &&
        s100::load_portrayal_catalogue(pc_p, pc124_, &err)) {
      s124_cat_ok_ = true;
    }
    return s124_cat_ok_;
  }

  CachedDataset* ensure_sysdb_overlay_loaded(const s100::SelectedOverlay& ov) {
    if (auto it = sysdb_overlay_cache_.find(ov.dataset_key); it != sysdb_overlay_cache_.end()) {
      return &it->second;
    }
    if (sysdb_overlay_failed_keys_.count(ov.dataset_key) > 0) return nullptr;
    if (!sysdb_) return nullptr;

    CachedDataset cd;
    std::string err;
    if (!s100::viewer::load_sysdb_dataset(*sysdb_, ov.dataset_key, cd.ds, &err)) {
      std::fprintf(stderr, "sysdb overlay load failed (%s): %s\n", ov.dataset_key.c_str(), err.c_str());
      sysdb_overlay_failed_keys_.insert(ov.dataset_key);
      return nullptr;
    }

    bool portrayed_ok = false;
    std::string perr;
    if (ov.product == s100::ProductId::S102 && cd.ds.coverage) {
      if (ensure_s102_catalogues()) {
        s100::PortrayalStats cps;
        auto ctx = s100::PortrayalContext::defaults(pc102_);
        portrayed_ok = s100::portray(*cd.ds.coverage, fc102_, pc102_, ctx, cd.instructions, &perr, &cps);
      } else {
        perr = "S-102 FC/PC unavailable";
      }
    } else if (ov.product == s100::ProductId::S104 && cd.ds.water_level) {
      auto& wl = *cd.ds.water_level;
      if (sysdb_s104_frame_ >= 0) wl.set_active_frame(static_cast<std::size_t>(sysdb_s104_frame_));
      if (!sysdb_s104_time_.empty()) wl.set_active_time(sysdb_s104_time_);
      portrayed_ok = s100::portray_water_level(wl, cd.instructions, &perr);
    } else if (ov.product == s100::ProductId::S111 && cd.ds.current) {
      auto& cur = *cd.ds.current;
      if (sysdb_s111_frame_ >= 0) cur.set_active_frame(static_cast<std::size_t>(sysdb_s111_frame_));
      if (!sysdb_s111_time_.empty()) cur.set_active_time(sysdb_s111_time_);
      portrayed_ok = s100::portray_current(cur, cd.instructions, &perr);
    } else if (ov.product == s100::ProductId::S124 && cd.ds.nav_warnings) {
      navwarn_mgr_.register_dataset(ov.dataset_key, *cd.ds.nav_warnings);
      cd.filtered_nav_warnings =
          navwarn_mgr_.build_filtered_s124_dataset(*cd.ds.nav_warnings, display_time_iso_);
      if (cd.filtered_nav_warnings->warnings.empty()) {
        cd.instructions.clear();
        portrayed_ok = true;
      } else {
        if (ensure_s124_catalogues()) {
          portrayed_ok = s100::portray_nav_warnings_pc(*cd.filtered_nav_warnings, fc124_, pc124_,
                                                       cd.instructions, nullptr, &perr);
        }
        if (!portrayed_ok) {
          perr.clear();
          cd.instructions.clear();
          portrayed_ok =
              s100::portray_nav_warnings(*cd.filtered_nav_warnings, cd.instructions, &perr);
        }
      }
      if (navwarn_list_cb_) navwarn_list_cb_(formatNavWarnListText());
    } else {
      perr = "overlay payload missing for product";
    }

    if (!portrayed_ok) {
      std::fprintf(stderr, "sysdb overlay portray failed (%s): %s\n", ov.dataset_key.c_str(), perr.c_str());
      sysdb_overlay_failed_keys_.insert(ov.dataset_key);
      return nullptr;
    }

    auto [it, ok] = sysdb_overlay_cache_.emplace(ov.dataset_key, std::move(cd));
    (void)ok;
    return &it->second;
  }

  QPainterPath rings_to_screen_path(const std::vector<s100::Ring>& rings, const QRectF& r) const {
    auto ring_to_path = [&](const s100::Ring& ring) {
      QPainterPath rp;
      rp.setFillRule(Qt::WindingFill);
      if (ring.points.size() < 3) return rp;
      QPolygonF poly;
      poly.reserve(static_cast<int>(ring.points.size()));
      for (const auto& pt : ring.points) {
        poly.append(project(r, west_, south_, east_, north_, pt.lon, pt.lat));
      }
      rp.addPolygon(poly);
      rp.closeSubpath();
      return rp;
    };
    if (rings.empty()) return {};
    QPainterPath out = ring_to_path(rings.front());
    for (std::size_t i = 1; i < rings.size(); ++i) {
      QPainterPath hole = ring_to_path(rings[i]);
      if (!hole.isEmpty()) out = out.subtracted(hole);
    }
    return out;
  }

  void paint_symbol_fill_lattice(QPainter& p, const QRectF& r, const QPainterPath& clip_path,
                                 const std::string& fill_ref) {
    if (clip_path.isEmpty()) return;
    const AreaFillDef& af = area_fill(fill_ref);
    if (af.kind != AreaFillDef::Kind::SymbolFill) return;
    const qreal mm = mm_to_px(this, 1.0);
    QRectF vb;
    const QImage* tile = symbol_cache_.pattern_tile(af.symbol_ref, mm, &vb);
    if (!tile || tile->isNull()) return;

    const QPointF v1(af.v1x * mm, -af.v1y * mm);
    const QPointF v2(af.v2x * mm, -af.v2y * mm);
    const qreal det = v1.x() * v2.y() - v1.y() * v2.x();
    if (std::abs(det) < 1e-9) return;

    const QPointF origin = project(r, west_, south_, east_, north_, 0.0, 0.0);
    const QPointF tile_origin(vb.x() * mm, vb.y() * mm);
    const qreal pad =
        std::max(static_cast<qreal>(tile->width()), static_cast<qreal>(tile->height())) +
        std::max(v1.manhattanLength(), v2.manhattanLength());
    const QRectF visible_bbox = clip_path.boundingRect().intersected(r);
    if (visible_bbox.isEmpty()) return;
    const QRectF cover = visible_bbox.adjusted(-pad, -pad, pad, pad);

    auto to_ij = [&](const QPointF& pt) {
      const qreal dx = pt.x() - origin.x();
      const qreal dy = pt.y() - origin.y();
      return QPointF((dx * v2.y() - dy * v2.x()) / det,
                     (v1.x() * dy - v1.y() * dx) / det);
    };
    qreal imin = 1e300, imax = -1e300, jmin = 1e300, jmax = -1e300;
    const QPointF corners[4] = {cover.topLeft(), cover.topRight(), cover.bottomLeft(),
                                cover.bottomRight()};
    for (const QPointF& c : corners) {
      const QPointF ij = to_ij(c);
      imin = std::min(imin, ij.x());
      imax = std::max(imax, ij.x());
      jmin = std::min(jmin, ij.y());
      jmax = std::max(jmax, ij.y());
    }
    const int i0 = static_cast<int>(std::floor(imin)) - 1;
    const int i1 = static_cast<int>(std::ceil(imax)) + 1;
    const int j0 = static_cast<int>(std::floor(jmin)) - 1;
    const int j1 = static_cast<int>(std::ceil(jmax)) + 1;

    p.save();
    p.setClipPath(clip_path, Qt::IntersectClip);
    for (int j = j0; j <= j1; ++j) {
      for (int i = i0; i <= i1; ++i) {
        const QPointF pt(origin.x() + i * v1.x() + j * v2.x(),
                         origin.y() + i * v1.y() + j * v2.y());
        if (!cover.contains(pt)) continue;
        p.drawImage(pt + tile_origin, *tile);
      }
    }
    p.restore();
  }

  void paint_sysdb_plan(QPainter& p, const QRectF& r) {
    const long view_scale =
        view_scale_override_ > 0
            ? view_scale_override_
            : compute_view_scale_denom(west_, south_, east_, north_, width());
    s100::Bounds vp_bounds{west_, south_, east_, north_, true};
    const std::uint64_t msvs_u64 =
        view_scale > 0 ? static_cast<std::uint64_t>(view_scale) : 0ULL;
    const auto sel = s100::select_datasets_for_viewport(*sysdb_, vp_bounds, msvs_u64);
    const auto masks = s100::assign_masks(sel);
    const auto os_nd = s100::evaluate_overscale_nodata(sel, vp_bounds, msvs_u64);

    // S-98 §12.5.1: ENC no-data background pattern (NODTA solid fill already painted in paintEvent).
    {
      QPainterPath vp_path;
      vp_path.addRect(r);
      paint_symbol_fill_lattice(p, r, vp_path, "NODATA03");
    }
    std::vector<s100::RenderDatasetInput> inputs;
    inputs.reserve(sel.dataset_keys.size());
    for (const auto& dk : sel.dataset_keys) {
      if (auto* cd = ensure_sysdb_dataset_loaded(dk)) {
        s100::RenderDatasetInput inp;
        inp.dataset_key = dk;
        inp.instructions = cd->instructions;
        inp.dataset = &cd->ds;
        inputs.push_back(std::move(inp));
      }
    }
    const std::map<std::string, int>* pc_planes = pc_ ? &pc_->display_planes : nullptr;
    s100::RenderPlanOptions plan_opts;
    plan_opts.hidden_viewing_groups = hidden_viewing_groups_;
    plan_opts.view_scale_denom = view_scale;
    plan_opts.ignore_scale_minimum = ignore_scale_minimum_;
    plan_opts.pc_planes = pc_planes;
    plan_opts.viewing_date = viewing_date_;
    const auto plan = s100::build_chart_render_plan(inputs, masks, plan_opts);

    std::vector<std::optional<QPainterPath>> mask_clips(plan.dataset_masks.size());
    auto to_screen = [&](double lon, double lat) -> QPointF {
      return project(r, west_, south_, east_, north_, lon, lat);
    };
    auto clip_for_mask = [&](std::size_t idx) -> const QPainterPath& {
      if (!mask_clips[idx]) {
        mask_clips[idx] =
            s100::viewer::build_mask_clip_path(plan.dataset_masks[idx].mask, r, to_screen);
      }
      return *mask_clips[idx];
    };

    // S-98 §8.1.1 / §12.2 / Appendix D-1: Select non-ENC overlays early so active S-102 ESC
    // coverage rectangles can suppress S-101 depth features inside S-102 bounds at paint time.
    const auto ov_sel =
        s100::select_sysdb_overlays(*sysdb_, vp_bounds, msvs_u64, overlay_visibility_);
    // S-98 Appendix D-2: Evaluate Water Level Adjustment (S-102 ∩ S-104) when WLA is ON.
    std::vector<s100::WlaS104Input> wla_s104_inputs;
    std::string wla_sig;
    if (wla_mode_ != s100::WlaMode::Off) {
      wla_sig = std::to_string(static_cast<int>(wla_mode_)) + "|" + wla_time_iso_ + "|" +
                wla_from_iso_ + "|" + wla_to_iso_ + "|" + std::to_string(msvs_u64);
      s100::OverlayVisibility wla_s104_vis{};
      wla_s104_vis.s102 = false;
      wla_s104_vis.s104 = true;
      wla_s104_vis.s111 = false;
      wla_s104_vis.s124 = false;
      const auto wla_ov_sel =
          s100::select_sysdb_overlays(*sysdb_, vp_bounds, msvs_u64, wla_s104_vis);
      for (const auto& ov : wla_ov_sel.overlays) {
        if (ov.product != s100::ProductId::S104) continue;
        CachedDataset* wcd = ensure_sysdb_overlay_loaded(ov);
        if (!wcd || !wcd->ds.water_level) continue;
        wla_s104_inputs.push_back(s100::WlaS104Input{
            &(*wcd->ds.water_level), ov.minimum_display_scale.value_or(0), ov.maximum_display_scale.value_or(0)});
        wla_sig += "|" + ov.dataset_key;
      }
    }
    std::unordered_map<std::string, const s100::WaterLevelAdjustmentResult*> wla_by_key;
    std::string wla_hud_text;
    bool wla_hud_is_warning = false;
    if (wla_mode_ != s100::WlaMode::Off && overlay_visibility_.s102) {
      for (const auto& ov : ov_sel.overlays) {
        if (ov.product != s100::ProductId::S102) continue;
        CachedDataset* ocd = ensure_sysdb_overlay_loaded(ov);
        if (!ocd || !ocd->ds.coverage) continue;
        auto& wentry = wla_cache_[ov.dataset_key];
        if (wentry.sig != wla_sig) {
          s100::WaterLevelAdjustmentOptions wopts;
          wopts.mode = wla_mode_;
          wopts.time_iso = wla_time_iso_;
          wopts.from_iso = wla_from_iso_;
          wopts.to_iso = wla_to_iso_;
          wopts.msvs_denom = msvs_u64;
          wopts.s102_vertical_datum = ocd->ds.coverage->vertical_datum;
          wentry.sig = wla_sig;
          wentry.result = s100::compute_water_level_adjustment(*ocd->ds.coverage, wla_s104_inputs, wopts);
        }
        wla_by_key.emplace(ov.dataset_key, &wentry.result);
        const auto st = wentry.result.status;
        if (st == s100::WlaStatus::IncompatibleVerticalDatum ||
            st == s100::WlaStatus::TimeOutOfRange) {
          if (!wentry.result.hud_text.empty()) {
            wla_hud_text = wentry.result.hud_text;
            wla_hud_is_warning = true;
          }
        } else if (wentry.result.active && !wla_hud_is_warning && !wentry.result.hud_text.empty()) {
          wla_hud_text = wentry.result.hud_text;
        }
      }
    }

    struct ActiveEscEntry {
      std::string dataset_key;
      std::optional<int> s102_vertical_datum;
      const s100::EnhancedSafetyContourResult* result{nullptr};
    };
    std::vector<ActiveEscEntry> active_esc_entries;
    std::unordered_map<std::string, const ActiveEscEntry*> active_esc_by_key;
    if (esc_enabled_ && overlay_visibility_.s102) {
      for (const auto& ov : ov_sel.overlays) {
        if (ov.product != s100::ProductId::S102) continue;
        CachedDataset* ocd = ensure_sysdb_overlay_loaded(ov);
        if (!ocd || !ocd->ds.coverage) continue;
        const s100::CoverageDataset* cov_for_esc = &(*ocd->ds.coverage);
        auto wit = wla_by_key.find(ov.dataset_key);
        if (wit != wla_by_key.end() && wit->second && wit->second->active) {
          cov_for_esc = &wit->second->adjusted_s102;
        }
        auto& entry = esc_cache_[ov.dataset_key];
        if (!entry.result.active ||
            entry.safety_contour_m != esc_safety_contour_m_ ||
            entry.msvs_denom != msvs_u64 ||
            entry.wla_sig != wla_sig) {
          s100::EnhancedSafetyContourOptions eopts;
          eopts.enabled = true;
          eopts.safety_contour_m = esc_safety_contour_m_;
          eopts.s102_vertical_datum = ocd->ds.coverage->vertical_datum;
          eopts.msvs_denom = msvs_u64;
          eopts.minimum_display_scale = ov.minimum_display_scale;
          eopts.maximum_display_scale = ov.maximum_display_scale;
          eopts.include_cell_geometry = false;
          entry.safety_contour_m = esc_safety_contour_m_;
          entry.msvs_denom = msvs_u64;
          entry.wla_sig = wla_sig;
          entry.result = s100::compute_enhanced_safety_contour(*cov_for_esc, eopts);
        }
        if (entry.result.active && entry.result.coverage_bounds.valid) {
          active_esc_entries.push_back(
              ActiveEscEntry{ov.dataset_key, ocd->ds.coverage->vertical_datum, &entry.result});
        }
      }
      for (const auto& ae : active_esc_entries) {
        active_esc_by_key.emplace(ae.dataset_key, &ae);
      }
    }

    // Build per-S-101-dataset suppression clip path (viewport minus datum-compatible S-102 rects).
    std::unordered_map<std::string, QPainterPath> esc_suppress_clips;
    if (!active_esc_entries.empty()) {
      for (const auto& dk : sel.dataset_keys) {
        auto cit = sysdb_cache_.find(dk);
        if (cit == sysdb_cache_.end()) continue;
        const std::optional<int> s101_vd = cit->second.sounding_datum;
        QPainterPath clip_path;
        clip_path.setFillRule(Qt::OddEvenFill);
        clip_path.addRect(r);
        bool any_hole = false;
        for (const auto& ae : active_esc_entries) {
          if (!s100::esc_vertical_datum_compatible(s101_vd, ae.s102_vertical_datum)) continue;
          const s100::Bounds& b = ae.result->coverage_bounds;
          const QPointF tl = project(r, west_, south_, east_, north_, b.west, b.north);
          const QPointF br = project(r, west_, south_, east_, north_, b.east, b.south);
          const QRectF srect = QRectF(tl, br).normalized();
          if (srect.isEmpty()) continue;
          QPainterPath hole;
          hole.addRect(srect);
          clip_path = clip_path.subtracted(hole);
          any_hole = true;
        }
        if (any_hole) {
          esc_suppress_clips.emplace(dk, std::move(clip_path));
        }
      }
    }

    std::vector<TextJob> texts;
    std::vector<PointAnchor> point_anchors;
    point_glyphs_drawn_ = 0;

    for (const auto& item : plan.instructions) {
      const auto& di = item.instruction;
      auto cit = sysdb_cache_.find(item.dataset_key);
      if (cit == sysdb_cache_.end()) continue;
      const CachedDataset& cd = cit->second;
      const auto fit = cd.by_id.find(di.feature_id);
      static const s100::Feature kEmptyFeature{};
      const s100::Feature* fp = nullptr;
      if (fit != cd.by_id.end()) {
        const s100::Feature& f = *fit->second;
        const s100::LayerInfo* layer = cd.ds.layers.find(f.feature_type);
        if (!layer) continue;
        if (!visibility_.is_visible(*layer)) continue;
        fp = &f;
      } else if (!di.geometries.empty()) {
        fp = &kEmptyFeature;
      } else {
        continue;
      }
      const s100::Feature& f = *fp;
      const bool need_clip = item.apply_mask && item.mask_index.has_value() &&
                             plan.mask_for(item) != nullptr;
      const QPainterPath* esc_clip_ptr = nullptr;
      if (!esc_suppress_clips.empty() && s100::is_esc_suppressed_s101_feature(f.feature_type)) {
        auto ecit = esc_suppress_clips.find(item.dataset_key);
        if (ecit != esc_suppress_clips.end()) esc_clip_ptr = &ecit->second;
      }
      switch (di.kind) {
        case s100::DrawingInstruction::Kind::Area:
          if (need_clip || esc_clip_ptr) {
            p.save();
            if (need_clip) p.setClipPath(clip_for_mask(*item.mask_index), Qt::IntersectClip);
            if (esc_clip_ptr) p.setClipPath(*esc_clip_ptr, Qt::IntersectClip);
            draw_area(p, r, f, di);
            p.restore();
          } else {
            draw_area(p, r, f, di);
          }
          break;
        case s100::DrawingInstruction::Kind::Line:
          if (need_clip || esc_clip_ptr) {
            p.save();
            if (need_clip) p.setClipPath(clip_for_mask(*item.mask_index), Qt::IntersectClip);
            if (esc_clip_ptr) p.setClipPath(*esc_clip_ptr, Qt::IntersectClip);
            draw_line(p, r, f, di);
            p.restore();
          } else {
            draw_line(p, r, f, di);
          }
          break;
        case s100::DrawingInstruction::Kind::Point: {
          const std::vector<s100::Point3>* vp_ptr =
              !item.visible_points.empty() ? &item.visible_points : nullptr;
          if (esc_clip_ptr) {
            p.save();
            if (need_clip) p.setClipPath(clip_for_mask(*item.mask_index), Qt::IntersectClip);
            p.setClipPath(*esc_clip_ptr, Qt::IntersectClip);
            draw_point(p, r, f, di, vp_ptr);
            p.restore();
          } else {
            draw_point(p, r, f, di, vp_ptr);
          }
          ++point_glyphs_drawn_;
          const qreal ox = mm_to_px(this, di.offset_x);
          const qreal oy = -mm_to_px(this, di.offset_y);
          if (vp_ptr) {
            for (const auto& pt : *vp_ptr) {
              const QPointF s = project(r, west_, south_, east_, north_, pt.lon, pt.lat);
              point_anchors.push_back(
                  PointAnchor{item.dataset_key, di.feature_id, QPointF(s.x() + ox, s.y() + oy)});
            }
          } else {
            for (const s100::Geometry* gp : paint_geometries(di, f)) {
              QPointF s;
              if (gp->kind == s100::GeometryKind::Point) {
                s = project(r, west_, south_, east_, north_, gp->point.lon, gp->point.lat);
              } else if (gp->kind == s100::GeometryKind::MultiPoint && !gp->multipoint.empty()) {
                const auto& pt = gp->multipoint.front();
                s = project(r, west_, south_, east_, north_, pt.lon, pt.lat);
              } else {
                s = geometry_anchor(*gp, r, west_, south_, east_, north_);
              }
              point_anchors.push_back(
                  PointAnchor{item.dataset_key, di.feature_id, QPointF(s.x() + ox, s.y() + oy)});
            }
          }
          break;
        }
        case s100::DrawingInstruction::Kind::Text: {
          TextJob job;
          const s100::Point3* anchor_ov =
              !item.visible_points.empty() ? &item.visible_points.front() : nullptr;
          if (!prepare_text_job(r, f, di, job, anchor_ov)) break;
          job.dataset_key = item.dataset_key;
          job.plane_order = s100::display_plane_rank(di.display_plane, pc_planes);
          job.drawing_priority = di.drawing_priority;
          if (need_clip) {
            job.has_clip = true;
            job.clip_path = clip_for_mask(*item.mask_index);
          }
          if (esc_clip_ptr) {
            job.clip_path = job.has_clip ? job.clip_path.intersected(*esc_clip_ptr) : *esc_clip_ptr;
            job.has_clip = true;
          }
          texts.push_back(std::move(job));
          break;
        }
        default:
          break;
      }
    }

    // Lookup per-dataset mask index in plan.dataset_masks for OVERSC01 & scale boundary clipping.
    std::unordered_map<std::string, std::size_t> mask_idx_by_key;
    mask_idx_by_key.reserve(plan.dataset_masks.size());
    for (std::size_t mi = 0; mi < plan.dataset_masks.size(); ++mi) {
      if (!plan.dataset_masks[mi].mask.empty()) {
        mask_idx_by_key.emplace(plan.dataset_masks[mi].dataset_key, mi);
      }
    }

    // S-98 §12.4: OVERSC01 pattern over qualifying stage 3.b fallback coverages,
    // clipped by their dataset's CoverageMask, above base/surface geometry and below over-radar text.
    for (const auto& ov : os_nd.overscale_patterns) {
      const QPainterPath poly_path = rings_to_screen_path(ov.rings, r);
      if (poly_path.isEmpty()) continue;
      const auto mit = mask_idx_by_key.find(ov.dataset_key);
      if (mit != mask_idx_by_key.end()) {
        p.save();
        p.setClipPath(clip_for_mask(mit->second), Qt::IntersectClip);
        paint_symbol_fill_lattice(p, r, poly_path, "OVERSC01");
        p.restore();
      } else {
        paint_symbol_fill_lattice(p, r, poly_path, "OVERSC01");
      }
    }

    // S-98 §12.4: Chart scale boundary (|opt_band_a - opt_band_b| > 3), CHGRD 0.32 mm solid,
    // display priority 9, over-radar, VG 21030, clipped by each dataset's CoverageMask.
    if (hidden_viewing_groups_.count("21030") == 0 && !os_nd.scale_boundaries.empty()) {
      const QColor chgrd = palette_.get("CHGRD", QColor(120, 130, 140));
      const qreal w_px = std::max<qreal>(1.0, mm_to_px(this, 0.32));
      QPen bpen(chgrd, w_px, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin);
      for (const auto& sb : os_nd.scale_boundaries) {
        p.save();
        const auto mit = mask_idx_by_key.find(sb.dataset_key);
        if (mit != mask_idx_by_key.end()) {
          p.setClipPath(clip_for_mask(mit->second), Qt::IntersectClip);
        }
        p.setPen(bpen);
        p.setBrush(Qt::NoBrush);
        for (const auto& ring : sb.rings) {
          if (ring.points.size() < 2) continue;
          QPolygonF poly;
          poly.reserve(static_cast<int>(ring.points.size()));
          for (const auto& pt : ring.points) {
            poly.append(project(r, west_, south_, east_, north_, pt.lon, pt.lat));
          }
          p.drawPolyline(poly);
        }
        p.restore();
      }
    }

    classify_point_labels(texts, point_anchors);
    order_text_jobs_for_layout(texts);
    layout_text_jobs(texts);
    for (const auto& job : texts) {
      if (!job.draw) continue;
      if (job.has_clip) {
        p.save();
        p.setClipPath(job.clip_path, Qt::IntersectClip);
      }
      p.setFont(job.font);
      p.setPen(job.color);
      p.drawText(job.box, job.align, job.text);
      if (job.has_clip) p.restore();
    }

    // S-98 §8.1.1 / §12.2 / §12.12: Non-ENC overlays (S-102 -> S-104 -> S-111 -> S-124),
    // unmasked by S-101 Appendix E masks, above S-101 base + overscale/boundary and below HUD.
    {
      static const s100::Feature kEmptyOverlayFeature{};
      const std::map<std::string, int>* pc_planes = pc_ ? &pc_->display_planes : nullptr;
      for (const auto& ov : ov_sel.overlays) {
        CachedDataset* cd = ensure_sysdb_overlay_loaded(ov);
        if (!cd) continue;

        const s100::DrawingInstructions* active_ov_di = &cd->instructions;
        s100::DrawingInstructions dynamic_ov_di;
        if (ov.product == s100::ProductId::S104 && cd->ds.water_level) {
          if (!display_time_iso_.empty()) {
            const auto tsel =
                s100::select_water_level_frame_s98(*cd->ds.water_level, display_time_iso_);
            if (!tsel.visible) continue;
            if (cd->ds.water_level->active_frame != tsel.frame_index) {
              cd->ds.water_level->set_active_frame(tsel.frame_index);
              std::string perr;
              if (s100::portray_water_level(*cd->ds.water_level, cd->instructions, &perr)) {
                active_ov_di = &cd->instructions;
              }
            }
          }
        } else if (ov.product == s100::ProductId::S111 && cd->ds.current) {
          if (!display_time_iso_.empty()) {
            const auto tsel =
                s100::select_current_frame_s98(*cd->ds.current, display_time_iso_);
            if (!tsel.visible) continue;
            cd->ds.current->set_active_frame(tsel.frame_index);
          }
          const double scale_d = view_scale > 0 ? static_cast<double>(view_scale) : 50000.0;
          std::string perr;
          if (s100::portray_current_thinned(*cd->ds.current, scale_d, dynamic_ov_di,
                                            s111_rmax_, nullptr, &perr)) {
            active_ov_di = &dynamic_ov_di;
          }
        }
        if (!active_ov_di || active_ov_di->empty()) continue;

        const auto ov_culled_dd =
            s100::collect_culled_date_features(*active_ov_di, viewing_date_);
        std::vector<const s100::DrawingInstruction*> ov_order;
        ov_order.reserve(active_ov_di->size());
        for (const auto& di : *active_ov_di) {
          if (di.kind == s100::DrawingInstruction::Kind::Null) continue;
          if (!s100::visible_by_viewing_group(di, hidden_viewing_groups_)) continue;
          if (view_scale > 0 && !s100::visible_at_scale(di, view_scale, ignore_scale_minimum_))
            continue;
          if (!s100::instruction_visible_at_viewing_date(di, viewing_date_, ov_culled_dd))
            continue;
          ov_order.push_back(&di);
        }
        std::stable_sort(ov_order.begin(), ov_order.end(),
                         [pc_planes](const s100::DrawingInstruction* a,
                                     const s100::DrawingInstruction* b) {
                           return s100::draw_order_less(*a, *b, pc_planes);
                         });

        std::vector<TextJob> ov_texts;
        std::vector<PointAnchor> ov_anchors;
        for (const s100::DrawingInstruction* dip : ov_order) {
          const auto& di = *dip;
          if (di.kind == s100::DrawingInstruction::Kind::Coverage) {
            draw_coverage(p, r, di, &cd->ds);
            continue;
          }
          if (di.kind == s100::DrawingInstruction::Kind::Arrow) {
            draw_arrow(p, r, di);
            continue;
          }
          if (di.geometries.empty()) continue;
          switch (di.kind) {
            case s100::DrawingInstruction::Kind::Area:
              draw_area(p, r, kEmptyOverlayFeature, di);
              break;
            case s100::DrawingInstruction::Kind::Line:
              draw_line(p, r, kEmptyOverlayFeature, di);
              break;
            case s100::DrawingInstruction::Kind::Point:
              if (di.symbol_ref.empty() && !di.fill_ref.empty()) {
                const QColor col = palette_.get(di.fill_ref, QColor(255, 255, 0));
                p.setPen(Qt::NoPen);
                p.setBrush(col);
                for (const auto& g : di.geometries) {
                  if (g.kind != s100::GeometryKind::Point) continue;
                  const QPointF s = project(r, west_, south_, east_, north_, g.point.lon, g.point.lat);
                  p.drawEllipse(s, 4.0, 4.0);
                  ov_anchors.push_back(PointAnchor{std::string{}, di.feature_id, s});
                }
              } else {
                draw_point(p, r, kEmptyOverlayFeature, di);
              }
              break;
            case s100::DrawingInstruction::Kind::Text: {
              TextJob job;
              if (prepare_text_job(r, kEmptyOverlayFeature, di, job)) {
                job.plane_order = s100::display_plane_rank(di.display_plane, pc_planes);
                job.drawing_priority = di.drawing_priority;
                ov_texts.push_back(std::move(job));
              }
              break;
            }
            default:
              break;
          }
        }
        if (!ov_texts.empty()) {
          classify_point_labels(ov_texts, ov_anchors);
          order_text_jobs_for_layout(ov_texts);
          layout_text_jobs(ov_texts);
          for (const auto& job : ov_texts) {
            if (!job.draw) continue;
            p.setFont(job.font);
            p.setPen(job.color);
            p.drawText(job.box, job.align, job.text);
          }
        }
        // S-98 Appendix D-1: Enhanced Safety Contour (DEPSC 0.64 mm solid) + S-102 coverage
        // boundary (DEPWL -> fallback DEPSC 0.32 mm solid) over S-102 coverage fill.
        if (ov.product == s100::ProductId::S102) {
          auto aeit = active_esc_by_key.find(ov.dataset_key);
          if (aeit != active_esc_by_key.end() && aeit->second && aeit->second->result) {
            const auto& ae = *aeit->second;
            const auto& esc = *ae.result;
            bool allow_draw = true;
            if (!sel.dataset_keys.empty() && ae.s102_vertical_datum.has_value()) {
              bool saw_s101_vd = false;
              bool any_compatible = false;
              for (const auto& dk : sel.dataset_keys) {
                auto cit = sysdb_cache_.find(dk);
                if (cit == sysdb_cache_.end()) continue;
                if (cit->second.sounding_datum.has_value()) {
                  saw_s101_vd = true;
                  if (s100::esc_vertical_datum_compatible(cit->second.sounding_datum,
                                                          ae.s102_vertical_datum)) {
                    any_compatible = true;
                    break;
                  }
                } else {
                  any_compatible = true;
                }
              }
              if (saw_s101_vd && !any_compatible) allow_draw = false;
            }
            if (allow_draw) {
              p.save();
              p.setBrush(Qt::NoBrush);
              if (!esc.coverage_boundary_edges.empty()) {
                const QColor bcol = palette_.by_token.contains(QStringLiteral("DEPWL"))
                                        ? palette_.get("DEPWL")
                                        : palette_.get("DEPSC", QColor(0, 0, 0));
                const qreal bw = std::max<qreal>(1.0, mm_to_px(this, 0.32));
                p.setPen(QPen(bcol, bw, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
                QVector<QLineF> blines;
                blines.reserve(static_cast<int>(esc.coverage_boundary_edges.size()));
                for (const auto& e : esc.coverage_boundary_edges) {
                  blines.append(QLineF(project(r, west_, south_, east_, north_, e.a.lon, e.a.lat),
                                       project(r, west_, south_, east_, north_, e.b.lon, e.b.lat)));
                }
                p.drawLines(blines);
              }
              if (!esc.contour_edges.empty()) {
                const QColor ecol = palette_.get("DEPSC", QColor(0, 0, 0));
                const qreal ew = std::max<qreal>(1.0, mm_to_px(this, 0.64));
                p.setPen(QPen(ecol, ew, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
                QVector<QLineF> elines;
                elines.reserve(static_cast<int>(esc.contour_edges.size()));
                for (const auto& e : esc.contour_edges) {
                  elines.append(QLineF(project(r, west_, south_, east_, north_, e.a.lon, e.a.lat),
                                       project(r, west_, south_, east_, north_, e.b.lon, e.b.lat)));
                }
                p.drawLines(elines);
              }
              p.restore();
            }
          }
          // S-98 Appendix D-2: Dashed WLA coverage boundary (DEPWL fallback DEPSC, 0.32 mm).
          // Drawn whenever WLA is active over S-102 ∩ S-104, even if ESC is OFF (--no-esc).
          auto wit = wla_by_key.find(ov.dataset_key);
          if (wit != wla_by_key.end() && wit->second && wit->second->active &&
              !wit->second->wla_boundary_edges.empty()) {
            p.save();
            p.setBrush(Qt::NoBrush);
            const QColor wcol = palette_.by_token.contains(QStringLiteral("DEPWL"))
                                    ? palette_.get("DEPWL")
                                    : palette_.get("DEPSC", QColor(0, 0, 0));
            const qreal ww = std::max<qreal>(1.0, mm_to_px(this, 0.32));
            p.setPen(QPen(wcol, ww, Qt::DashLine, Qt::FlatCap, Qt::MiterJoin));
            QVector<QLineF> wlines;
            wlines.reserve(static_cast<int>(wit->second->wla_boundary_edges.size()));
            for (const auto& e : wit->second->wla_boundary_edges) {
              wlines.append(QLineF(project(r, west_, south_, east_, north_, e.a.lon, e.a.lat),
                                   project(r, west_, south_, east_, north_, e.b.lon, e.b.lat)));
            }
            p.drawLines(wlines);
            p.restore();
          }
        }
      }
    }

    // S-98 §12.13.4: Highlight NAVWARNAreaAffected (or warning footprint) only when selected.
    if (!selected_navwarn_id_.empty()) {
      const auto hgeoms = navwarn_mgr_.highlight_geometries(selected_navwarn_id_);
      if (!hgeoms.empty()) {
        p.save();
        p.setRenderHint(QPainter::Antialiasing, true);
        QColor stroke = palette_.by_token.contains(QStringLiteral("CHMGD"))
                            ? palette_.get("CHMGD")
                            : QColor(230, 60, 180);
        if (stroke.red() + stroke.green() + stroke.blue() < 120) {
          stroke = QColor(240, 110, 210);
        }
        QColor fill = stroke;
        fill.setAlpha(72);
        const qreal pen_w = std::max<qreal>(3.0, mm_to_px(this, 0.85));
        QPen hpen(stroke, pen_w, Qt::DashLine, Qt::RoundCap, Qt::RoundJoin);
        for (const auto& g : hgeoms) {
          if (g.kind == s100::GeometryKind::Polygon && !g.polygon.empty()) {
            QPainterPath hp = rings_to_screen_path(g.polygon, r);
            p.setBrush(fill);
            p.setPen(hpen);
            p.drawPath(hp);
          } else if (g.kind == s100::GeometryKind::LineString && g.line.size() >= 2) {
            QPainterPath hp;
            for (std::size_t i = 0; i < g.line.size(); ++i) {
              const QPointF pt = project(r, west_, south_, east_, north_, g.line[i].lon, g.line[i].lat);
              if (i == 0) hp.moveTo(pt);
              else hp.lineTo(pt);
            }
            p.setBrush(Qt::NoBrush);
            p.setPen(hpen);
            p.drawPath(hp);
          } else if (g.kind == s100::GeometryKind::Point) {
            const QPointF pt = project(r, west_, south_, east_, north_, g.point.lon, g.point.lat);
            p.setBrush(fill);
            p.setPen(hpen);
            p.drawEllipse(pt, 14.0, 14.0);
          }
        }
        p.restore();
      }
    }

    // S-98 §12.4–§12.5 & Appendix D-2: On-canvas HUD (unclipped, last, visible in --snapshot, Day/Dusk/Night).
    if (os_nd.has_no_data || os_nd.overscale.is_overscale || !wla_hud_text.empty()) {
      p.save();
      p.setClipping(false);
      QFont hud_font = p.font();
      hud_font.setBold(true);
      hud_font.setPixelSize(14);
      p.setFont(hud_font);
      const QFontMetrics fm(hud_font);
      QColor pill_bg = palette_.get("NODTA", QColor(235, 240, 245));
      pill_bg.setAlpha(215);
      const QColor border_col = palette_.get("CHGRD", QColor(120, 130, 140));

      if (os_nd.has_no_data) {
        const QString msg = QStringLiteral("No ENC Available");
        const QRect tb = fm.boundingRect(msg);
        const QRectF box(r.left() + 10.0, r.top() + 10.0, tb.width() + 16.0, tb.height() + 10.0);
        p.setPen(QPen(border_col, 1.0));
        p.setBrush(pill_bg);
        p.drawRoundedRect(box, 4.0, 4.0);
        p.setPen(palette_.get("CHBLK", QColor(20, 20, 20)));
        p.drawText(box, Qt::AlignCenter, msg);
      }

      if (os_nd.overscale.is_overscale && !os_nd.overscale.label.empty()) {
        const QString msg = QString::fromStdString(os_nd.overscale.label);
        const QRect tb = fm.boundingRect(msg);
        const qreal bw = tb.width() + 18.0;
        const qreal bh = tb.height() + 10.0;
        const QRectF box(r.right() - bw - 10.0, r.top() + 10.0, bw, bh);
        const QColor sclbr = palette_.get("SCLBR", QColor(210, 90, 20));
        p.setPen(QPen(sclbr, 1.5));
        p.setBrush(pill_bg);
        p.drawRoundedRect(box, 4.0, 4.0);
        p.setPen(sclbr);
        p.drawText(box, Qt::AlignCenter, msg);
      }

      if (!wla_hud_text.empty()) {
        const QString msg = QString::fromStdString(wla_hud_text);
        const QRect tb = fm.boundingRect(msg);
        const qreal bw = tb.width() + 18.0;
        const qreal bh = tb.height() + 10.0;
        const QRectF box(r.left() + 10.0, r.bottom() - bh - 10.0, bw, bh);
        QColor wla_bg = palette_.by_token.contains(QStringLiteral("UIBCK"))
                            ? palette_.get("UIBCK")
                            : pill_bg;
        wla_bg.setAlpha(215);
        p.setBrush(wla_bg);
        if (wla_hud_is_warning) {
          const QColor sclbr = palette_.get("SCLBR", QColor(210, 90, 20));
          p.setPen(QPen(sclbr, 1.5));
          p.drawRoundedRect(box, 4.0, 4.0);
          p.setPen(sclbr);
        } else {
          p.setPen(QPen(border_col, 1.0));
          p.drawRoundedRect(box, 4.0, 4.0);
          p.setPen(palette_.get("CHBLK", QColor(20, 20, 20)));
        }
        p.drawText(box, Qt::AlignCenter, msg);
      }
      if (sysdb_pick_marker_.has_value()) {
        const QPointF sp = project(r, west_, south_, east_, north_,
                                   sysdb_pick_marker_->lon, sysdb_pick_marker_->lat);
        const QColor mcol = palette_.get("CHMGD", QColor(220, 40, 200));
        p.setPen(QPen(mcol, 1.8));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(sp, 7.0, 7.0);
        p.drawLine(QPointF(sp.x() - 11.0, sp.y()), QPointF(sp.x() + 11.0, sp.y()));
        p.drawLine(QPointF(sp.x(), sp.y() - 11.0), QPointF(sp.x(), sp.y() + 11.0));
      }
      paintNotRealTimeHud(p, r);
      p.restore();
    }
    paintGraticule(p, r);
    paintUpdateReviewOverlays(p, r);
    paintGraphicalIndexOverlays(p, r);
    paintAlertRouteOverlays(p, r);
    paintDisplayCalibrationOverlays(p, r);
    paintImoElements(p, r, view_scale);
    if (!dump_text_boxes_path_.empty()) dump_text_boxes(texts);
  }

  std::optional<s100::SystemDatabase> sysdb_;
  const s100::FeatureCatalogue* fc_{nullptr};
  std::unordered_map<std::string, CachedDataset> sysdb_cache_;
  std::unordered_set<std::string> sysdb_failed_keys_;
  std::unordered_map<std::string, CachedDataset> sysdb_overlay_cache_;
  std::unordered_set<std::string> sysdb_overlay_failed_keys_;
  s100::OverlayVisibility overlay_visibility_{};
  bool esc_enabled_{true};
  double esc_safety_contour_m_{s100::kDefaultEnhancedSafetyContourMeters};
  std::unordered_map<std::string, EscCacheEntry> esc_cache_;
  s100::WlaMode wla_mode_{s100::WlaMode::Off};
  std::string wla_time_iso_;
  std::string wla_from_iso_;
  std::string wla_to_iso_;
  std::unordered_map<std::string, WlaCacheEntry> wla_cache_;
  std::optional<s100::Point> sysdb_pick_marker_;
  s100::SysdbPickReport last_sysdb_pick_report_;
  std::function<void(const s100::SysdbPickReport&)> pick_report_cb_;
  int sysdb_s104_frame_{-1};
  std::string sysdb_s104_time_;
  int sysdb_s111_frame_{-1};
  std::string sysdb_s111_time_;
  bool have_s102_cat_{false}, s102_cat_ok_{false};
  s100::FeatureCatalogue fc102_;
  s100::PortrayalCatalogue pc102_;
  bool have_s124_cat_{false}, s124_cat_ok_{false};
  s100::FeatureCatalogue fc124_;
  s100::PortrayalCatalogue pc124_;
  std::optional<s100::Dataset> dataset_;
  s100::DrawingInstructions instructions_;
  s100::PortrayalStats stats_;
  ColorPalette palette_;
  fs::path pc_root_;
  const s100::PortrayalCatalogue* pc_{nullptr};
  std::unordered_map<std::uint64_t, const s100::Feature*> by_id_;
  std::unordered_map<std::string, NamedLineStyle> named_line_cache_;
  std::unordered_map<std::string, AreaFillDef> area_fill_cache_;
  SymbolCache symbol_cache_;
  s100::LayerVisibility visibility_;  // session state, not in Dataset
  // S-102 uncertainty vendor VG 13031 may be hidden by default (docs/s102-uncertainty-contract.md U3).
  // S-102 uncertainty VG 13031 & S-98 §12.9 Highlight date dependent VG 90022 OFF by default.
  std::set<std::string> hidden_viewing_groups_{"13031", "90022"};
  s100::ViewingDateSpec viewing_date_{};
  std::string display_time_iso_;
  double s111_rmax_{s100::kDefaultS111Rmax};
  s100::NavWarnManager navwarn_mgr_;
  s100::NavWarnSortKey navwarn_sort_key_{s100::NavWarnSortKey::IssueTime};
  std::string selected_navwarn_id_;
  std::function<void(const std::string&)> navwarn_list_cb_;
  bool imo_elements_enabled_{false};
  bool graticule_enabled_{false};
  std::optional<s100::Point> legend_pos_override_;
  bool legend_expanded_{false};
  bool update_review_enabled_{false};
  bool graphical_index_enabled_{false};
  s100::GraphicalIndexFilter graphical_index_filter_{};
  std::vector<s100::GraphicalIndexEntry> graphical_index_catalog_entries_{};
  s100::GraphicalIndex graphical_index_{};
  s100::AlertCatalog alert_catalog_{};
  bool alert_catalog_loaded_{false};
  s100::RouteAlertCheckRequest alert_request_{};
  s100::RouteAlertCheckResult alert_result_{};
  std::filesystem::path cal_pc_root_;
  std::string cal_palette_name_ = "Day";
  CalibrationMode cal_mode_ = CalibrationMode::Off;
  s100::DisplayCalibrationReport cal_report_;
  bool cal_report_ok_ = false;
  std::string gi_palette_name_{"Day"};
  std::optional<s100::AutoUpdateDiffResult> auto_update_diff_;
  std::optional<s100::ManualUpdateStore> manual_update_store_;
  bool show_archived_updates_{false};
  std::string ur_palette_name_{"Day"};
  s100::CalendarDate ref_date_{s100::today_utc()};
  double west_{-0.05}, south_{-0.05}, east_{0.05}, north_{0.05};
  std::function<void(const QString&)> status_cb_;
  TimelineStepFn timeline_step_;
  bool text_collision_{true};
  std::string dump_text_boxes_path_;
  std::size_t point_glyphs_drawn_{0};  // Kind::Point submitted to symbol painter this paint
  long view_scale_override_{0};        // --view-scale; 0 = compute from extent
  bool ignore_scale_minimum_{false};   // --ignore-scamin / IgnoreScaleMinimum
};

}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);

  // IHO-S164-POWERUP: viewer process-entry self-check (MUST). PU-6 is WARN stub this slice.
  const s100::PowerUpReport powerup = s100::run_powerup_self_check(
      s100::default_powerup_options(s100::PowerUpSurface::Viewer));
  s100::print_powerup_report(powerup);
  const bool powerup_blocks_ops = powerup.overall == s100::PowerUpSeverity::Block;

  QString cell, sysdb_dir, bbox_arg, snapshot, s102_path, s104_path, s104_time, s111_path,
      s111_time, s124_path, dump_text_boxes, dump_layers;
  QString layers_on, layers_off, hide_vg;
  s100::OverlayVisibility cli_overlay_vis;
  bool cli_esc_enabled = true;
  double cli_safety_contour_m = s100::kDefaultEnhancedSafetyContourMeters;
  s100::WlaMode cli_wla_mode = s100::WlaMode::Off;
  QString cli_pick_arg;
  bool have_cli_pick = false;
  double cli_pick_lon = 0.0;
  double cli_pick_lat = 0.0;
  QString dump_pick_report;
  QString cli_view_date_arg;
  QString cli_view_date_end_arg;
  QString cli_ref_date_arg;
  bool cli_highlight_dd_on = false;
  bool cli_highlight_dd_off = false;
  QString cli_display_time_arg;
  bool seen_display_time = false;
  QString cli_s111_rmax_arg;
  std::vector<std::pair<std::string, s100::NavWarnRelevance>> cli_navwarn_tags;
  s100::NavWarnSortKey cli_navwarn_sort = s100::NavWarnSortKey::IssueTime;
  bool cli_navwarn_list = false;
  QString cli_navwarn_select;
  QString cli_dump_navwarn_list;
  bool cli_imo_elements = false;
  bool cli_graticule = false;
  bool cli_legend = false;
  bool cli_legend_expand = false;
  std::optional<s100::Point> cli_legend_pos;
  QString cli_dump_legend;
  bool cli_gi_enabled = false;
  QString cli_gi_products_arg;
  std::vector<QString> cli_gi_catalog_paths;
  bool cli_dump_gi = false;
  s100::AlertCheckMode cli_alert_mode = s100::AlertCheckMode::Off;
  bool cli_alert_mode_set = false;
  QString cli_route_arg;
  QString cli_own_ship_arg;
  double cli_lookahead_min = 10.0;
  double cli_cross_track_m = 200.0;
  bool cli_alert_zoc_extend = false;
  QString cli_alert_hide_vg_arg;
  bool cli_dump_alerts = false;
  MapWidget::CalibrationMode cli_cal_mode = MapWidget::CalibrationMode::Off;
  bool cli_dump_calibration = false;
  QStringList cli_support_catalogs;
  QString cli_support_file;
  bool cli_dump_support_files = false;
  QStringList cli_tidal_streams;
  QString cli_tidal_station;
  bool cli_dump_tidal_stream = false;
  QStringList cli_catalogue_roots;
  QStringList cli_check_dataset_specs;
  bool cli_dump_catalogues = false;
  QStringList cli_context_pc_roots;
  QStringList cli_set_context_params;
  bool cli_dump_context_params = false;
  QString cli_overlap_spec;
  bool cli_dump_overlaps = false;
  QString cli_projected_spec;
  bool cli_dump_projected = false;
  QString cli_dual_fuel_spec;
  bool cli_dump_dual_fuel = false;
  QString cli_language_spec;
  bool cli_has_preferred_languages = false;
  QString cli_preferred_languages;
  bool cli_dump_language = false;
  QString cli_official_priority_spec;
  bool cli_remove_non_official = false;
  bool cli_radar_overlay = false;
  bool cli_dump_official_priority = false;
  QString cli_data_limits_spec;
  bool cli_dump_data_limits = false;
  QString cli_pick_governance_spec;
  bool cli_dump_pick_governance = false;
  QString cli_wla_route_spec;
  bool cli_dump_wla_route = false;
  QString cli_check_area_ext_spec;
  bool cli_dump_check_area_ext = false;
  QString cli_import_sse_spec;
  bool cli_dump_import_sse = false;
  QString cli_colour_tol_spec;
  bool cli_dump_colour_tol = false;
  QString cli_phys_disp_spec;
  bool cli_dump_phys_disp = false;
  QString cli_manual_upd_spec;
  bool cli_dump_manual_upd = false;
  QString cli_disp_ctrl_spec;
  bool cli_dump_disp_ctrl = false;
  QString cli_ds_upd_spec;
  bool cli_dump_ds_upd = false;
  QString cli_interop_spec;
  bool cli_dump_interop = false;
  QString cli_langpack_spec;
  bool cli_dump_langpack = false;
  QString cli_odx_spec;
  bool cli_dump_odx = false;
  QString cli_dq_spec;
  bool cli_dump_dq = false;
  QString cli_crs_spec;
  bool cli_dump_crs = false;
  QString cli_permit_spec;
  bool cli_dump_permits = false;
  QString cli_gml_dataset;
  bool cli_dump_gml = false;
  QString cli_imagery_meta;
  bool cli_dump_imagery_meta = false;
  QString cli_s100_meta;
  bool cli_dump_s100_meta = false;
  QString cli_spatial_schema;
  bool cli_dump_spatial_schema = false;
  QString cli_gfm_schema;
  bool cli_dump_gfm = false;
  QString cli_imagery_gridded;
  bool cli_dump_imagery_gridded = false;
  QString cli_conceptual_schema;
  bool cli_dump_conceptual_schema = false;
  QString cli_product_spec;
  bool cli_dump_product_spec = false;
  QString cli_register_spec;
  bool cli_dump_register = false;
  QString cli_concept_dd;
  bool cli_dump_concept_dd = false;
  QString cli_portrayal_reg;
  bool cli_dump_portrayal_reg = false;
  QString cli_maintenance_spec;
  bool cli_dump_maintenance = false;
  QString cli_harmonised_portrayal;
  bool cli_dump_harmonised_portrayal = false;
  QString cli_geodetic_accuracy;
  bool cli_dump_geodetic_accuracy = false;
  QString cli_invalid_features;
  bool cli_dump_invalid_features = false;
  QString cli_largest_scale_hazards;
  bool cli_dump_largest_scale_hazards = false;
  QString cli_polar_regions;
  bool cli_dump_polar_regions = false;
  QString cli_special_conditions;
  bool cli_dump_special_conditions = false;
  QString cli_safety_contour_detect;
  bool cli_dump_safety_contour_detect = false;
  QString cli_dual_fuel_testing;
  bool cli_dump_dual_fuel_testing = false;
  QString cli_safety_contour_wla;
  bool cli_dump_safety_contour_wla = false;
  QString cli_mariner_selections;
  bool cli_dump_mariner_selections = false;
  QString cli_safety_contour_display;
  bool cli_dump_safety_contour_display = false;
  QString cli_safety_depth_labels;
  bool cli_dump_safety_depth_labels = false;
  QString cli_scale_nav_purpose;
  bool cli_dump_scale_nav_purpose = false;
  QString cli_wla_display_operation;
  bool cli_dump_wla_display_operation = false;
  QString cli_mode_orientation_bars;
  bool cli_dump_mode_orientation_bars = false;
  QString cli_symbols_redraw_legend;
  bool cli_dump_symbols_redraw_legend = false;
  s100::GraphicalIndexFilter cli_gi_filter;
  std::vector<s100::GraphicalIndexEntry> loaded_gi_catalog_entries;
  bool cli_ur_enabled = false;
  QString cli_ur_base_path;
  QString cli_ur_manual_path;
  bool cli_ur_show_archived = false;
  bool cli_dump_ur = false;
  bool cli_usr_enabled = false;
  s100::UpdateReportType cli_usr_type = s100::UpdateReportType::ENC;
  std::vector<std::filesystem::path> cli_s128_refs;
  std::optional<s100::Dataset> loaded_ur_base_ds;
  std::optional<s100::ManualUpdateStore> loaded_ur_manual_store;
  std::vector<s100::S128CatalogueRef> loaded_s128_refs;
  s100::CalendarDate cli_usr_report_date;
  bool cli_usr_check_completeness = false;
  std::optional<s100::ProductId> cli_usr_completeness_product;
  std::string cli_usr_vessel_name = "S-100 ECDIS";
  std::string cli_usr_vessel_id = "IMO-0000000";
  QString cli_dump_usr;
  bool seen_s111_rmax = false;
  double cli_s111_rmax = s100::kDefaultS111Rmax;
  QString cli_wla_time;
  QString cli_wla_from;
  QString cli_wla_to;
  bool seen_wla_time = false;
  bool seen_wla_from = false;
  bool seen_wla_to = false;
  QString fc_path = catalogue_qstring(S100_DEFAULT_FC);
  QString pc_path = catalogue_qstring(S100_DEFAULT_PC);
  QString palette_name = QStringLiteral("Day");  // Day | Dusk | Night
  int s104_frame = -1;
  int s111_frame = -1;
  bool fc_set = false, pc_set = false;
  bool text_collision = true;  // default ON (docs/text-collision-contract.md)
  bool have_view_scale = false;
  long view_scale_denom = 0;
  bool ignore_scamin = false;
  for (int i = 1; i < argc; ++i) {
    const QString a = argv[i];
    if (a == "--snapshot" && i + 1 < argc) { snapshot = argv[++i]; continue; }
    if (a == "--sysdb" && i + 1 < argc) { sysdb_dir = argv[++i]; continue; }
    if (a == "--bbox" && i + 1 < argc) { bbox_arg = argv[++i]; continue; }
    if (a == "--sysdb" || a == "--bbox") {
      std::fprintf(stderr, "error: %s requires an argument\n", a.toUtf8().constData());
      return 2;
      continue;
    }
    if (a == "--fc" && i + 1 < argc) { fc_path = argv[++i]; fc_set = true;  continue; }
    if (a == "--pc" && i + 1 < argc) { pc_path = argv[++i]; pc_set = true;  continue; }
    if (a == "--palette" && i + 1 < argc) { palette_name = argv[++i]; continue; }
    if (a == "--s102" && i + 1 < argc) { s102_path = argv[++i]; continue; }
    if (a == "--s104" && i + 1 < argc) { s104_path = argv[++i]; continue; }
    if (a == "--s104-frame" && i + 1 < argc) { s104_frame = QString(argv[++i]).toInt(); continue; }
    if (a == "--s104-time" && i + 1 < argc) { s104_time = argv[++i]; continue; }
    if (a == "--s111" && i + 1 < argc) { s111_path = argv[++i]; continue; }
    if (a == "--s111-frame" && i + 1 < argc) { s111_frame = QString(argv[++i]).toInt(); continue; }
    if (a == "--s111-time" && i + 1 < argc) { s111_time = argv[++i]; continue; }
    if (a == "--s124" && i + 1 < argc) { s124_path = argv[++i]; continue; }
    if (a == "--no-text-collision") { text_collision = false; continue; }
    if (a == "--dump-text-boxes" && i + 1 < argc) { dump_text_boxes = argv[++i]; continue; }
    if (a == "--dump-layers" && i + 1 < argc) { dump_layers = argv[++i]; continue; }
    if (a == "--layers-on" && i + 1 < argc) { layers_on = argv[++i]; continue; }
    if (a == "--layers-off" && i + 1 < argc) { layers_off = argv[++i]; continue; }
    if (a == "--hide-vg" && i + 1 < argc) { hide_vg = argv[++i]; continue; }
    if (a == "--overlays-off" || a == "--overlays-on") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: %s requires an argument\n", a.toUtf8().constData());
        return 2;
      }
      const bool enable = (a == "--overlays-on");
      const QString val = argv[++i];
      std::string oerr;
      if (!s100::parse_overlay_toggle_list(val.toStdString(), enable, cli_overlay_vis, &oerr)) {
        std::fprintf(stderr, "error: invalid %s '%s': %s\n",
                     a.toUtf8().constData(), val.toUtf8().constData(), oerr.c_str());
        return 2;
      }
      continue;
    }
    if (a == "--esc") {
      cli_esc_enabled = true;
      continue;
    }
    if (a == "--no-esc") {
      cli_esc_enabled = false;
      continue;
    }
    if (a == "--safety-contour") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --safety-contour requires an argument\n");
        return 2;
      }
      const QString val = argv[++i];
      std::string serr;
      if (!s100::parse_safety_contour_meters(val.toStdString(), cli_safety_contour_m, &serr)) {
        std::fprintf(stderr, "error: invalid --safety-contour '%s': %s\n",
                     val.toUtf8().constData(), serr.c_str());
        return 2;
      }
      continue;
    }
    if (a == "--no-wla") {
      cli_wla_mode = s100::WlaMode::Off;
      cli_wla_time.clear();
      cli_wla_from.clear();
      cli_wla_to.clear();
      seen_wla_time = seen_wla_from = seen_wla_to = false;
      continue;
    }
    if (a == "--wla-time") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --wla-time requires an ISO-8601 UTC timestamp\n");
        return 2;
      }
      cli_wla_time = argv[++i];
      seen_wla_time = true;
      continue;
    }
    if (a == "--wla-from") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --wla-from requires an ISO-8601 UTC timestamp\n");
        return 2;
      }
      cli_wla_from = argv[++i];
      seen_wla_from = true;
      continue;
    }
    if (a == "--wla-to") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --wla-to requires an ISO-8601 UTC timestamp\n");
        return 2;
      }
      cli_wla_to = argv[++i];
      seen_wla_to = true;
      continue;
    }
    if (a == "--view-scale" && i + 1 < argc) {
      have_view_scale = true;
      view_scale_denom = QString(argv[++i]).toLong();
      continue;
    }
    if (a == "--pick") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --pick requires <lon>,<lat>\n");
        return 2;
      }
      cli_pick_arg = argv[++i];
      const QStringList parts = cli_pick_arg.split(QLatin1Char(','));
      bool ok_lon = false, ok_lat = false;
      if (parts.size() != 2) {
        std::fprintf(stderr, "error: invalid --pick '%s': expected <lon>,<lat>\n",
                     cli_pick_arg.toUtf8().constData());
        return 2;
      }
      cli_pick_lon = parts[0].trimmed().toDouble(&ok_lon);
      cli_pick_lat = parts[1].trimmed().toDouble(&ok_lat);
      if (!ok_lon || !ok_lat || !std::isfinite(cli_pick_lon) || !std::isfinite(cli_pick_lat) ||
          cli_pick_lon < -180.0 || cli_pick_lon > 180.0 ||
          cli_pick_lat < -90.0 || cli_pick_lat > 90.0) {
        std::fprintf(stderr, "error: invalid --pick '%s': lon must be in [-180,180], lat in [-90,90]\n",
                     cli_pick_arg.toUtf8().constData());
        return 2;
      }
      have_cli_pick = true;
      continue;
    }
    if (a == "--dump-pick-report") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --dump-pick-report requires a file path\n");
        return 2;
      }
      dump_pick_report = argv[++i];
      continue;
    }
    if (a == "--view-date") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --view-date requires <YYYY-MM-DD>\n");
        return 2;
      }
      cli_view_date_arg = argv[++i];
      continue;
    }
    if (a == "--view-date-end") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --view-date-end requires <YYYY-MM-DD>\n");
        return 2;
      }
      cli_view_date_end_arg = argv[++i];
      continue;
    }
    if (a == "--ref-date") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --ref-date requires <YYYY-MM-DD>\n");
        return 2;
      }
      cli_ref_date_arg = argv[++i];
      continue;
    }
    if (a == "--highlight-date-dependent") {
      cli_highlight_dd_on = true;
      continue;
    }
    if (a == "--no-highlight-date-dependent") {
      cli_highlight_dd_off = true;
      continue;
    }
    if (a == "--display-time") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --display-time requires an ISO-8601 UTC argument\n");
        return 2;
      }
      seen_display_time = true;
      cli_display_time_arg = argv[++i];
      continue;
    }
    if (a == "--s111-rmax") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --s111-rmax requires a numeric argument in (0.0, 1.0]\n");
        return 2;
      }
      seen_s111_rmax = true;
      cli_s111_rmax_arg = argv[++i];
      continue;
    }
    if (a == "--navwarn-tag") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --navwarn-tag requires <id>=<on-chart|off-chart|information>\n");
        return 2;
      }
      const std::string raw = QString::fromLocal8Bit(argv[++i]).toStdString();
      std::string wid;
      s100::NavWarnRelevance rel = s100::NavWarnRelevance::OnChart;
      if (!s100::parse_navwarn_tag_arg(raw, wid, rel)) {
        std::fprintf(stderr,
                     "error: invalid --navwarn-tag '%s' (expected <id>=<on-chart|off-chart|information>)\n",
                     raw.c_str());
        return 2;
      }
      cli_navwarn_tags.emplace_back(std::move(wid), rel);
      continue;
    }
    if (a == "--navwarn-sort") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --navwarn-sort requires <received|issue|type|producer|series|classification>\n");
        return 2;
      }
      const std::string raw = QString::fromLocal8Bit(argv[++i]).toStdString();
      if (!s100::parse_navwarn_sort_key(raw, cli_navwarn_sort)) {
        std::fprintf(stderr,
                     "error: invalid --navwarn-sort '%s' (expected received|issue|type|producer|series|classification)\n",
                     raw.c_str());
        return 2;
      }
      continue;
    }
    if (a == "--navwarn-list") {
      cli_navwarn_list = true;
      continue;
    }
    if (a == "--navwarn-select") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --navwarn-select requires a warning id\n");
        return 2;
      }
      cli_navwarn_select = QString::fromLocal8Bit(argv[++i]).trimmed();
      if (cli_navwarn_select.isEmpty()) {
        std::fprintf(stderr, "error: --navwarn-select requires a non-empty warning id\n");
        return 2;
      }
      continue;
    }
    if (a == "--dump-navwarn-list") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --dump-navwarn-list requires a file path\n");
        return 2;
      }
      cli_dump_navwarn_list = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--imo-elements") {
      cli_imo_elements = true;
      continue;
    }
    if (a == "--graticule") {
      cli_graticule = true;
      continue;
    }
    if (a == "--legend") {
      cli_legend = true;
      continue;
    }
    if (a == "--legend-expand") {
      cli_legend_expand = true;
      continue;
    }
    if (a == "--legend-pos") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --legend-pos requires <lat>,<lon>\n");
        return 2;
      }
      const std::string raw = QString::fromLocal8Bit(argv[++i]).toStdString();
      double lat = 0.0, lon = 0.0;
      std::string lerr;
      if (!s100::parse_legend_pos(raw, lat, lon, &lerr)) {
        std::fprintf(stderr, "error: invalid --legend-pos '%s': %s\n", raw.c_str(), lerr.c_str());
        return 2;
      }
      cli_legend_pos = s100::Point{lon, lat};
      continue;
    }
    if (a == "--dump-legend") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --dump-legend requires a file path\n");
        return 2;
      }
      cli_dump_legend = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--graphical-index") {
      cli_gi_enabled = true;
      continue;
    }
    if (a == "--graphical-index-products") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --graphical-index-products requires <csv>\n");
        return 2;
      }
      cli_gi_products_arg = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--graphical-index-catalog") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --graphical-index-catalog requires <path>\n");
        return 2;
      }
      cli_gi_catalog_paths.push_back(QString::fromLocal8Bit(argv[++i]));
      continue;
    }
    if (a == "--dump-graphical-index") {
      cli_dump_gi = true;
      continue;
    }
    if (a == "--alert-mode") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --alert-mode requires <off|plan|monitor>\n");
        return 2;
      }
      const std::string val = argv[++i];
      if (!s100::parse_alert_check_mode(val, cli_alert_mode)) {
        std::fprintf(stderr, "error: invalid --alert-mode '%s' (expected off|plan|monitor)\n",
                     val.c_str());
        return 2;
      }
      cli_alert_mode_set = true;
      continue;
    }
    if (a == "--route") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --route requires <lon,lat;lon,lat;...>\n");
        return 2;
      }
      cli_route_arg = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--own-ship") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --own-ship requires <lon,lat,course_deg,speed_kn>\n");
        return 2;
      }
      cli_own_ship_arg = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--lookahead-min") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --lookahead-min requires <minutes>\n");
        return 2;
      }
      bool ok = false;
      const double v = QString::fromLocal8Bit(argv[++i]).toDouble(&ok);
      if (!ok || !std::isfinite(v) || v <= 0.0) {
        std::fprintf(stderr, "error: --lookahead-min must be a finite number > 0\n");
        return 2;
      }
      cli_lookahead_min = v;
      continue;
    }
    if (a == "--cross-track-m") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --cross-track-m requires <meters>\n");
        return 2;
      }
      bool ok = false;
      const double v = QString::fromLocal8Bit(argv[++i]).toDouble(&ok);
      if (!ok || !std::isfinite(v) || v < 0.0) {
        std::fprintf(stderr, "error: --cross-track-m must be a finite number >= 0\n");
        return 2;
      }
      cli_cross_track_m = v;
      continue;
    }
    if (a == "--alert-zoc-extend") {
      cli_alert_zoc_extend = true;
      continue;
    }
    if (a == "--alert-hide-vg") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --alert-hide-vg requires <csv>\n");
        return 2;
      }
      cli_alert_hide_vg_arg = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-alerts") {
      cli_dump_alerts = true;
      continue;
    }
    if (a == "--calibration-mode") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --calibration-mode requires <off|color-test|blkadj|full>\n");
        return 2;
      }
      const QString v = QString::fromLocal8Bit(argv[++i]).trimmed().toLower();
      if (v == "off") {
        cli_cal_mode = MapWidget::CalibrationMode::Off;
      } else if (v == "color-test") {
        cli_cal_mode = MapWidget::CalibrationMode::ColorTest;
      } else if (v == "blkadj") {
        cli_cal_mode = MapWidget::CalibrationMode::BlkAdj;
      } else if (v == "full") {
        cli_cal_mode = MapWidget::CalibrationMode::Full;
      } else {
        std::fprintf(stderr,
                     "error: invalid --calibration-mode '%s' (expected off|color-test|blkadj|full)\n",
                     v.toUtf8().constData());
        return 2;
      }
      continue;
    }
    if (a == "--dump-calibration") {
      cli_dump_calibration = true;
      continue;
    }
    if (a == "--support-catalog") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --support-catalog requires <path>\n");
        return 2;
      }
      cli_support_catalogs.push_back(QString::fromLocal8Bit(argv[++i]));
      continue;
    }
    if (a == "--support-file") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --support-file requires <filename>\n");
        return 2;
      }
      cli_support_file = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-support-files") {
      cli_dump_support_files = true;
      continue;
    }
    if (a == "--tidal-stream") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --tidal-stream requires <path>\n");
        return 2;
      }
      cli_tidal_streams.push_back(QString::fromLocal8Bit(argv[++i]));
      continue;
    }
    if (a == "--tidal-station") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --tidal-station requires <id_or_name>\n");
        return 2;
      }
      cli_tidal_station = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-tidal-stream") {
      cli_dump_tidal_stream = true;
      continue;
    }
    if (a == "--catalogue-root") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --catalogue-root requires <dir>\n");
        return 2;
      }
      cli_catalogue_roots.push_back(QString::fromLocal8Bit(argv[++i]));
      continue;
    }
    if (a == "--check-dataset-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --check-dataset-spec requires <spec>\n");
        return 2;
      }
      cli_check_dataset_specs.push_back(QString::fromLocal8Bit(argv[++i]));
      continue;
    }
    if (a == "--dump-catalogues") {
      cli_dump_catalogues = true;
      continue;
    }
    if (a == "--context-pc-root") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --context-pc-root requires <dir>\n");
        return 2;
      }
      cli_context_pc_roots.push_back(QString::fromLocal8Bit(argv[++i]));
      continue;
    }
    if (a == "--set-context-param") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --set-context-param requires <product>:<id>=<value>\n");
        return 2;
      }
      cli_set_context_params.push_back(QString::fromLocal8Bit(argv[++i]));
      continue;
    }
    if (a == "--dump-context-params") {
      cli_dump_context_params = true;
      continue;
    }
    if (a == "--overlap-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --overlap-spec requires <file>\n");
        return 2;
      }
      cli_overlap_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-overlaps") {
      cli_dump_overlaps = true;
      continue;
    }
    if (a == "--projected-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --projected-spec requires <file>\n");
        return 2;
      }
      cli_projected_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-projected") {
      cli_dump_projected = true;
      continue;
    }
    if (a == "--dual-fuel-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --dual-fuel-spec requires <file>\n");
        return 2;
      }
      cli_dual_fuel_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-dual-fuel") {
      cli_dump_dual_fuel = true;
      continue;
    }
    if (a == "--language-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --language-spec requires <file>\n");
        return 2;
      }
      cli_language_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--preferred-languages") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --preferred-languages requires <csv>\n");
        return 2;
      }
      cli_has_preferred_languages = true;
      cli_preferred_languages = QString::fromUtf8(argv[++i]);
      continue;
    }
    if (a == "--dump-language") {
      cli_dump_language = true;
      continue;
    }
    if (a == "--official-priority-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --official-priority-spec requires <file>\n");
        return 2;
      }
      cli_official_priority_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--remove-non-official") {
      cli_remove_non_official = true;
      continue;
    }
    if (a == "--radar-overlay") {
      cli_radar_overlay = true;
      continue;
    }
    if (a == "--dump-official-priority") {
      cli_dump_official_priority = true;
      continue;
    }
    if (a == "--data-limits-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --data-limits-spec requires <file>\n");
        return 2;
      }
      cli_data_limits_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-data-limits") {
      cli_dump_data_limits = true;
      continue;
    }
    if (a == "--pick-governance-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --pick-governance-spec requires <file>\n");
        return 2;
      }
      cli_pick_governance_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-pick-governance") {
      cli_dump_pick_governance = true;
      continue;
    }
    if (a == "--wla-route-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --wla-route-spec requires <file>\n");
        return 2;
      }
      cli_wla_route_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-wla-route") {
      cli_dump_wla_route = true;
      continue;
    }
    if (a == "--check-area-ext-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --check-area-ext-spec requires <file>\n");
        return 2;
      }
      cli_check_area_ext_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-check-area-ext") {
      cli_dump_check_area_ext = true;
      continue;
    }
    if (a == "--import-sse-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --import-sse-spec requires <file>\n");
        return 2;
      }
      cli_import_sse_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-import-sse") {
      cli_dump_import_sse = true;
      continue;
    }
    if (a == "--colour-tolerance-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --colour-tolerance-spec requires <file>\n");
        return 2;
      }
      cli_colour_tol_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-colour-tolerance") {
      cli_dump_colour_tol = true;
      continue;
    }
    if (a == "--physical-display-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --physical-display-spec requires <file>\n");
        return 2;
      }
      cli_phys_disp_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-physical-display") {
      cli_dump_phys_disp = true;
      continue;
    }
    if (a == "--manual-updates-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --manual-updates-spec requires <file>\n");
        return 2;
      }
      cli_manual_upd_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-manual-updates") {
      cli_dump_manual_upd = true;
      continue;
    }
    if (a == "--display-controls-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --display-controls-spec requires <file>\n");
        return 2;
      }
      cli_disp_ctrl_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-display-controls") {
      cli_dump_disp_ctrl = true;
      continue;
    }
    if (a == "--dataset-updating-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --dataset-updating-spec requires <file>\n");
        return 2;
      }
      cli_ds_upd_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-dataset-updating") {
      cli_dump_ds_upd = true;
      continue;
    }
    if (a == "--interop-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --interop-spec requires <file>\n");
        return 2;
      }
      cli_interop_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-interop") {
      cli_dump_interop = true;
      continue;
    }
    if (a == "--langpack-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --langpack-spec requires <file>\n");
        return 2;
      }
      cli_langpack_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-langpack") {
      cli_dump_langpack = true;
      continue;
    }
    if (a == "--odx-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --odx-spec requires <file>\n");
        return 2;
      }
      cli_odx_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-odx") {
      cli_dump_odx = true;
      continue;
    }
    if (a == "--dq-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --dq-spec requires <file>\n");
        return 2;
      }
      cli_dq_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-dq") {
      cli_dump_dq = true;
      continue;
    }
    if (a == "--crs-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --crs-spec requires <file>\n");
        return 2;
      }
      cli_crs_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-crs") {
      cli_dump_crs = true;
      continue;
    }
    if (a == "--permit-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --permit-spec requires <file>\n");
        return 2;
      }
      cli_permit_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-permits") {
      cli_dump_permits = true;
      continue;
    }
    if (a == "--gml-dataset") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --gml-dataset requires <file>\n");
        return 2;
      }
      cli_gml_dataset = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-gml") {
      cli_dump_gml = true;
      continue;
    }
    if (a == "--imagery-meta") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --imagery-meta requires <file>\n");
        return 2;
      }
      cli_imagery_meta = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-imagery-meta") {
      cli_dump_imagery_meta = true;
      continue;
    }
    if (a == "--s100-meta") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --s100-meta requires <file>\n");
        return 2;
      }
      cli_s100_meta = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-s100-meta") {
      cli_dump_s100_meta = true;
      continue;
    }
    if (a == "--spatial-schema") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --spatial-schema requires <file>\n");
        return 2;
      }
      cli_spatial_schema = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-spatial-schema") {
      cli_dump_spatial_schema = true;
      continue;
    }
    if (a == "--gfm-schema") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --gfm-schema requires <file>\n");
        return 2;
      }
      cli_gfm_schema = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-gfm") {
      cli_dump_gfm = true;
      continue;
    }
    if (a == "--imagery-gridded") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --imagery-gridded requires <file>\n");
        return 2;
      }
      cli_imagery_gridded = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-imagery-gridded") {
      cli_dump_imagery_gridded = true;
      continue;
    }
    if (a == "--conceptual-schema") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --conceptual-schema requires <file>\n");
        return 2;
      }
      cli_conceptual_schema = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-conceptual-schema") {
      cli_dump_conceptual_schema = true;
      continue;
    }
    if (a == "--product-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --product-spec requires <file>\n");
        return 2;
      }
      cli_product_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-product-spec") {
      cli_dump_product_spec = true;
      continue;
    }
    if (a == "--register-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --register-spec requires <file>\n");
        return 2;
      }
      cli_register_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-register") {
      cli_dump_register = true;
      continue;
    }
    if (a == "--concept-dd") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --concept-dd requires <file>\n");
        return 2;
      }
      cli_concept_dd = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-concept-dd") {
      cli_dump_concept_dd = true;
      continue;
    }
    if (a == "--portrayal-reg") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --portrayal-reg requires <file>\n");
        return 2;
      }
      cli_portrayal_reg = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-portrayal-reg") {
      cli_dump_portrayal_reg = true;
      continue;
    }
    if (a == "--maintenance-spec") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --maintenance-spec requires <file>\n");
        return 2;
      }
      cli_maintenance_spec = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-maintenance") {
      cli_dump_maintenance = true;
      continue;
    }
    if (a == "--harmonised-portrayal") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --harmonised-portrayal requires <file>\n");
        return 2;
      }
      cli_harmonised_portrayal = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-harmonised-portrayal") {
      cli_dump_harmonised_portrayal = true;
      continue;
    }
    if (a == "--geodetic-accuracy") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --geodetic-accuracy requires <file>\n");
        return 2;
      }
      cli_geodetic_accuracy = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-geodetic-accuracy") {
      cli_dump_geodetic_accuracy = true;
      continue;
    }
    if (a == "--invalid-features") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --invalid-features requires <file>\n");
        return 2;
      }
      cli_invalid_features = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-invalid-features") {
      cli_dump_invalid_features = true;
      continue;
    }
    if (a == "--largest-scale-hazards") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --largest-scale-hazards requires <file>\n");
        return 2;
      }
      cli_largest_scale_hazards = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-largest-scale-hazards") {
      cli_dump_largest_scale_hazards = true;
      continue;
    }
    if (a == "--polar-regions") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --polar-regions requires <file>\n");
        return 2;
      }
      cli_polar_regions = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-polar-regions") {
      cli_dump_polar_regions = true;
      continue;
    }
    if (a == "--special-conditions") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --special-conditions requires <file>\n");
        return 2;
      }
      cli_special_conditions = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-special-conditions") {
      cli_dump_special_conditions = true;
      continue;
    }
    if (a == "--safety-contour-detect") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --safety-contour-detect requires <file>\n");
        return 2;
      }
      cli_safety_contour_detect = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-safety-contour-detect") {
      cli_dump_safety_contour_detect = true;
      continue;
    }
    if (a == "--dual-fuel-testing") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --dual-fuel-testing requires <file>\n");
        return 2;
      }
      cli_dual_fuel_testing = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-dual-fuel-testing") {
      cli_dump_dual_fuel_testing = true;
      continue;
    }
    if (a == "--safety-contour-wla") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --safety-contour-wla requires <file>\n");
        return 2;
      }
      cli_safety_contour_wla = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-safety-contour-wla") {
      cli_dump_safety_contour_wla = true;
      continue;
    }
    if (a == "--mariner-selections") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --mariner-selections requires <file>\n");
        return 2;
      }
      cli_mariner_selections = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-mariner-selections") {
      cli_dump_mariner_selections = true;
      continue;
    }
    if (a == "--safety-contour-display") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --safety-contour-display requires <file>\n");
        return 2;
      }
      cli_safety_contour_display = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-safety-contour-display") {
      cli_dump_safety_contour_display = true;
      continue;
    }
    if (a == "--safety-depth-labels") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --safety-depth-labels requires <file>\n");
        return 2;
      }
      cli_safety_depth_labels = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-safety-depth-labels") {
      cli_dump_safety_depth_labels = true;
      continue;
    }
    if (a == "--scale-nav-purpose") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --scale-nav-purpose requires <file>\n");
        return 2;
      }
      cli_scale_nav_purpose = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-scale-nav-purpose") {
      cli_dump_scale_nav_purpose = true;
      continue;
    }
    if (a == "--wla-display-operation") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --wla-display-operation requires <file>\n");
        return 2;
      }
      cli_wla_display_operation = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-wla-display-operation") {
      cli_dump_wla_display_operation = true;
      continue;
    }
    if (a == "--mode-orientation-bars") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --mode-orientation-bars requires <file>\n");
        return 2;
      }
      cli_mode_orientation_bars = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-mode-orientation-bars") {
      cli_dump_mode_orientation_bars = true;
      continue;
    }
    if (a == "--symbols-redraw-legend") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --symbols-redraw-legend requires <file>\n");
        return 2;
      }
      cli_symbols_redraw_legend = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--dump-symbols-redraw-legend") {
      cli_dump_symbols_redraw_legend = true;
      continue;
    }
    if (a == "--update-review") {
      cli_ur_enabled = true;
      continue;
    }
    if (a == "--update-base") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --update-base requires <path>\n");
        return 2;
      }
      cli_ur_base_path = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--manual-updates") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --manual-updates requires <path>\n");
        return 2;
      }
      cli_ur_manual_path = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--show-archived-updates") {
      cli_ur_show_archived = true;
      continue;
    }
    if (a == "--dump-update-review") {
      cli_dump_ur = true;
      continue;
    }
    if (a == "--update-status-report") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --update-status-report requires <enc|enp>\n");
        return 2;
      }
      const QString val = QString::fromLocal8Bit(argv[++i]).toLower();
      if (val == "enc") {
        cli_usr_type = s100::UpdateReportType::ENC;
        cli_usr_enabled = true;
      } else if (val == "enp") {
        cli_usr_type = s100::UpdateReportType::ENP;
        cli_usr_enabled = true;
      } else {
        std::fprintf(stderr, "error: invalid --update-status-report value '%s' (expected enc|enp)\n",
                     val.toUtf8().constData());
        return 2;
      }
      continue;
    }
    if (a == "--s128-ref") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --s128-ref requires a file path\n");
        return 2;
      }
      cli_s128_refs.emplace_back(argv[++i]);
      continue;
    }
    if (a == "--report-date") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --report-date requires <YYYY-MM-DD>\n");
        return 2;
      }
      std::string derr;
      if (!s100::parse_iso_date_strict(argv[++i], cli_usr_report_date, &derr)) {
        std::fprintf(stderr, "error: invalid --report-date: %s\n", derr.c_str());
        return 2;
      }
      continue;
    }
    if (a == "--completeness-product") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --completeness-product requires <S-101|S-102|S-104|S-111|S-124|all>\n");
        return 2;
      }
      bool is_all = false;
      std::string perr;
      if (!s100::parse_completeness_product(argv[++i], cli_usr_completeness_product, is_all, &perr)) {
        std::fprintf(stderr, "error: %s\n", perr.c_str());
        return 2;
      }
      cli_usr_check_completeness = true;
      continue;
    }
    if (a == "--vessel-name") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --vessel-name requires a value\n");
        return 2;
      }
      cli_usr_vessel_name = argv[++i];
      continue;
    }
    if (a == "--vessel-id") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --vessel-id requires a value\n");
        return 2;
      }
      cli_usr_vessel_id = argv[++i];
      continue;
    }
    if (a == "--dump-update-status-report") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "error: --dump-update-status-report requires a file path\n");
        return 2;
      }
      cli_dump_usr = QString::fromLocal8Bit(argv[++i]);
      continue;
    }
    if (a == "--ignore-scamin") {
      ignore_scamin = true;
      continue;
    }
    if (cell.isEmpty()) cell = a;
  }
  // Validate Alerts & Route Check CLI arguments (S-98 §12.10.2-12.10.5 & §16).
  s100::RouteAlertCheckRequest cli_alert_req;
  cli_alert_req.mode = cli_alert_mode;
  cli_alert_req.cross_track_m = cli_cross_track_m;
  cli_alert_req.zoc_extend = cli_alert_zoc_extend;
  if (!cli_route_arg.isEmpty()) {
    const QStringList segs = cli_route_arg.split(';', Qt::SkipEmptyParts);
    if (segs.size() < 2) {
      std::fprintf(stderr, "error: --route requires at least 2 lon,lat waypoints separated by ';'\n");
      return 2;
    }
    for (const QString& seg : segs) {
      const QStringList xy = seg.trimmed().split(',');
      if (xy.size() != 2) {
        std::fprintf(stderr, "error: invalid --route waypoint '%s' (expected lon,lat)\n",
                     seg.toUtf8().constData());
        return 2;
      }
      bool ok1 = false, ok2 = false;
      const double lon = xy[0].trimmed().toDouble(&ok1);
      const double lat = xy[1].trimmed().toDouble(&ok2);
      if (!ok1 || !ok2 || !std::isfinite(lon) || !std::isfinite(lat) ||
          lon < -180.0 || lon > 180.0 || lat < -90.0 || lat > 90.0) {
        std::fprintf(stderr, "error: invalid --route coordinates '%s'\n", seg.toUtf8().constData());
        return 2;
      }
      cli_alert_req.route.push_back({lon, lat});
    }
  }
  if (!cli_own_ship_arg.isEmpty()) {
    const QStringList parts = cli_own_ship_arg.split(',');
    if (parts.size() != 4) {
      std::fprintf(stderr, "error: --own-ship requires <lon,lat,course_deg,speed_kn>\n");
      return 2;
    }
    bool ok1 = false, ok2 = false, ok3 = false, ok4 = false;
    const double lon = parts[0].trimmed().toDouble(&ok1);
    const double lat = parts[1].trimmed().toDouble(&ok2);
    const double cog = parts[2].trimmed().toDouble(&ok3);
    const double sog = parts[3].trimmed().toDouble(&ok4);
    if (!ok1 || !ok2 || !ok3 || !ok4 ||
        !std::isfinite(lon) || !std::isfinite(lat) || !std::isfinite(cog) || !std::isfinite(sog) ||
        lon < -180.0 || lon > 180.0 || lat < -90.0 || lat > 90.0 || sog < 0.0) {
      std::fprintf(stderr, "error: invalid --own-ship '%s'\n", cli_own_ship_arg.toUtf8().constData());
      return 2;
    }
    cli_alert_req.own_ship = {lon, lat, cog, sog, cli_lookahead_min, true};
  }
  if (!cli_alert_hide_vg_arg.isEmpty()) {
    const QStringList items = cli_alert_hide_vg_arg.split(',', Qt::SkipEmptyParts);
    if (items.isEmpty()) {
      std::fprintf(stderr, "error: --alert-hide-vg requires comma-separated integer viewingGroups\n");
      return 2;
    }
    for (const QString& it : items) {
      bool ok = false;
      const int vg = it.trimmed().toInt(&ok);
      if (!ok || vg <= 0) {
        std::fprintf(stderr, "error: invalid --alert-hide-vg token '%s'\n", it.toUtf8().constData());
        return 2;
      }
      cli_alert_req.hidden_viewing_groups.insert(vg);
    }
  }
  s100::SupportFileStore sf_store;
  for (const QString& cat_path : cli_support_catalogs) {
    s100::LoadError sf_err;
    if (!sf_store.apply_catalog(std::filesystem::path(cat_path.toStdString()), &sf_err)) {
      std::fprintf(stderr, "error: --support-catalog '%s': %s\n",
                   cat_path.toUtf8().constData(), sf_err.message.c_str());
      return 2;
    }
  }
  if (!cli_support_file.isEmpty() && !cli_support_catalogs.isEmpty() &&
      sf_store.find(cli_support_file.toStdString()) == nullptr) {
    std::fprintf(stderr, "error: --support-file '%s' not found in loaded catalog(s)\n",
                 cli_support_file.toUtf8().constData());
    return 2;
  }
  s100::TidalStreamCollection ts_collection;
  for (const QString& ts_path : cli_tidal_streams) {
    auto loaded = s100::load_tidal_stream_panel_file(
        std::filesystem::path(ts_path.toStdString()));
    if (!loaded.ok) {
      const std::string msg = loaded.diagnostics.empty()
                                  ? "failed to load tidal stream panel file"
                                  : loaded.diagnostics.front().message;
      std::fprintf(stderr, "error: --tidal-stream '%s': %s\n",
                   ts_path.toUtf8().constData(), msg.c_str());
      return 2;
    }
    for (auto& tbl : loaded.tables) ts_collection.tables.push_back(std::move(tbl));
    for (auto& diag : loaded.diagnostics) ts_collection.diagnostics.push_back(std::move(diag));
  }
  s100::CatalogueRegistry cat_registry;
  std::vector<s100::DatasetCompatibilityResult> cat_checks;
  for (const QString& root_arg : cli_catalogue_roots) {
    std::vector<s100::CatalogueScanDiagnostic> diags;
    if (!cat_registry.scan_directory(std::filesystem::path(root_arg.toStdString()), &diags)) {
      const std::string msg = diags.empty()
                                  ? "catalogue root does not exist or is not a directory"
                                  : diags.front().message;
      std::fprintf(stderr, "error: --catalogue-root '%s': %s\n",
                   root_arg.toUtf8().constData(), msg.c_str());
      return 2;
    }
  }
  for (const QString& spec_arg : cli_check_dataset_specs) {
    std::string spec_err;
    const auto parsed = s100::parse_dataset_product_spec(spec_arg.toStdString(), &spec_err);
    if (!parsed.has_value()) {
      std::fprintf(stderr, "error: --check-dataset-spec '%s': %s\n",
                   spec_arg.toUtf8().constData(), spec_err.c_str());
      return 2;
    }
    cat_checks.push_back(cat_registry.evaluate_compatibility(*parsed));
  }
  s100::ContextParameterStore ctx_store;
  for (const QString& root_arg : cli_context_pc_roots) {
    std::string ctx_err;
    if (!ctx_store.scan_directory(std::filesystem::path(root_arg.toStdString()), &ctx_err)) {
      std::fprintf(stderr, "error: --context-pc-root '%s': %s\n",
                   root_arg.toUtf8().constData(), ctx_err.c_str());
      return 2;
    }
  }
  for (const QString& kv_arg : cli_set_context_params) {
    const int colon = kv_arg.indexOf(QLatin1Char(':'));
    const int eq = kv_arg.indexOf(QLatin1Char('='), colon + 1);
    if (colon <= 0 || eq <= colon + 1) {
      std::fprintf(stderr, "error: --set-context-param '%s': expected <product>:<id>=<value>\n",
                   kv_arg.toUtf8().constData());
      return 2;
    }
    const std::string prod = kv_arg.left(colon).toStdString();
    const std::string pid = kv_arg.mid(colon + 1, eq - colon - 1).toStdString();
    const std::string val = kv_arg.mid(eq + 1).toStdString();
    s100::ContextParamValidationError verr;
    if (!ctx_store.set_value(prod, pid, val, &verr)) {
      std::fprintf(stderr, "error: --set-context-param '%s': [%s] %s\n",
                   kv_arg.toUtf8().constData(), verr.code.c_str(), verr.message.c_str());
      return 2;
    }
  }
  s100::OverlapAnalysisReport ovl_report;
  if (!cli_overlap_spec.isEmpty()) {
    std::vector<s100::OverlapDatasetEntry> ovl_entries;
    std::string ovl_err;
    if (!s100::load_overlap_spec_file(std::filesystem::path(cli_overlap_spec.toStdString()),
                                      &ovl_entries, &ovl_err)) {
      std::fprintf(stderr, "error: --overlap-spec '%s': %s\n",
                   cli_overlap_spec.toUtf8().constData(), ovl_err.c_str());
      return 2;
    }
    ovl_report = s100::analyze_dataset_overlaps(ovl_entries);
  }
  s100::ProjectedDataReport prj_report;
  if (!cli_projected_spec.isEmpty()) {
    std::vector<s100::ProjectedScenarioItem> prj_items;
    std::string prj_err;
    if (!s100::load_projected_spec_file(std::filesystem::path(cli_projected_spec.toStdString()),
                                        &prj_items, &prj_err)) {
      std::fprintf(stderr, "error: --projected-spec '%s': %s\n",
                   cli_projected_spec.toUtf8().constData(), prj_err.c_str());
      return 2;
    }
    prj_report = s100::evaluate_projected_data(prj_items);
  }
  s100::DualFuelReport df_report;
  if (!cli_dual_fuel_spec.isEmpty()) {
    s100::DualFuelScenario df_scenario;
    std::string df_err;
    if (!s100::load_dual_fuel_spec_file(std::filesystem::path(cli_dual_fuel_spec.toStdString()),
                                        &df_scenario, &df_err)) {
      std::fprintf(stderr, "error: --dual-fuel-spec '%s': %s\n",
                   cli_dual_fuel_spec.toUtf8().constData(), df_err.c_str());
      return 2;
    }
    df_report = s100::evaluate_dual_fuel(df_scenario);
  }
  s100::LanguageSelectionReport lang_report;
  if (!cli_language_spec.isEmpty()) {
    s100::LanguageSelectionScenario lang_scenario;
    std::string lang_err;
    if (!s100::load_language_spec_file(std::filesystem::path(cli_language_spec.toStdString()),
                                       &lang_scenario, &lang_err)) {
      std::fprintf(stderr, "error: --language-spec '%s': %s\n",
                   cli_language_spec.toUtf8().constData(), lang_err.c_str());
      return 2;
    }
    if (cli_has_preferred_languages) {
      lang_scenario.settings.preferred_languages =
          s100::parse_preferred_languages_csv(cli_preferred_languages.toStdString());
    }
    lang_report = s100::evaluate_language_selection(lang_scenario);
  } else if (cli_has_preferred_languages) {
    lang_report.normalized_settings.preferred_languages =
        s100::parse_preferred_languages_csv(cli_preferred_languages.toStdString());
  }
  s100::OfficialPriorityReport op_report;
  bool op_loaded = false;
  if (!cli_official_priority_spec.isEmpty()) {
    s100::OfficialPriorityScenario op_scenario;
    std::string op_err;
    if (!s100::load_official_priority_spec_file(
            std::filesystem::path(cli_official_priority_spec.toStdString()),
            &op_scenario, &op_err)) {
      std::fprintf(stderr, "error: --official-priority-spec '%s': %s\n",
                   cli_official_priority_spec.toUtf8().constData(), op_err.c_str());
      return 2;
    }
    if (cli_remove_non_official) op_scenario.config.remove_non_official = true;
    if (cli_radar_overlay) op_scenario.config.radar_overlay = true;
    op_report = s100::evaluate_official_priority(op_scenario);
    op_loaded = true;
  } else if (cli_dump_official_priority) {
    std::fprintf(stderr, "error: --dump-official-priority requires --official-priority-spec <file>\n");
    return 2;
  }
  s100::DataLimitsReport dl_report;
  bool dl_loaded = false;
  if (!cli_data_limits_spec.isEmpty()) {
    s100::DataLimitsScenario dl_scenario;
    std::string dl_err;
    if (!s100::load_data_limits_spec_file(
            std::filesystem::path(cli_data_limits_spec.toStdString()),
            &dl_scenario, &dl_err)) {
      std::fprintf(stderr, "error: --data-limits-spec '%s': %s\n",
                   cli_data_limits_spec.toUtf8().constData(), dl_err.c_str());
      return 2;
    }
    dl_report = s100::evaluate_data_limits(dl_scenario);
    dl_loaded = true;
  } else if (cli_dump_data_limits) {
    std::fprintf(stderr, "error: --dump-data-limits requires --data-limits-spec <file>\n");
    return 2;
  }
  s100::PickGovernanceReport pg_report;
  bool pg_loaded = false;
  if (!cli_pick_governance_spec.isEmpty()) {
    s100::PickGovernanceScenario pg_scenario;
    std::string pg_err;
    if (!s100::load_pick_governance_spec_file(
            std::filesystem::path(cli_pick_governance_spec.toStdString()),
            &pg_scenario, &pg_err)) {
      std::fprintf(stderr, "error: --pick-governance-spec '%s': %s\n",
                   cli_pick_governance_spec.toUtf8().constData(), pg_err.c_str());
      return 2;
    }
    pg_report = s100::evaluate_pick_governance(pg_scenario);
    pg_loaded = true;
  } else if (cli_dump_pick_governance) {
    std::fprintf(stderr, "error: --dump-pick-governance requires --pick-governance-spec <file>\n");
    return 2;
  }
  s100::WlaRouteReport wlar_report;
  bool wlar_loaded = false;
  if (!cli_wla_route_spec.isEmpty()) {
    s100::WlaRouteScenario wlar_scenario;
    std::string wlar_err;
    if (!s100::load_wla_route_spec_file(
            std::filesystem::path(cli_wla_route_spec.toStdString()),
            &wlar_scenario, &wlar_err)) {
      std::fprintf(stderr, "error: --wla-route-spec '%s': %s\n",
                   cli_wla_route_spec.toUtf8().constData(), wlar_err.c_str());
      return 2;
    }
    wlar_report = s100::evaluate_wla_route(wlar_scenario);
    wlar_loaded = true;
  } else if (cli_dump_wla_route) {
    std::fprintf(stderr, "error: --dump-wla-route requires --wla-route-spec <file>\n");
    return 2;
  }
  s100::CheckAreaExtensionReport cae_report;
  bool cae_loaded = false;
  if (!cli_check_area_ext_spec.isEmpty()) {
    s100::CheckAreaExtensionScenario cae_scenario;
    std::string cae_err;
    if (!s100::load_check_area_extension_spec_file(
            std::filesystem::path(cli_check_area_ext_spec.toStdString()),
            &cae_scenario, &cae_err)) {
      std::fprintf(stderr, "error: --check-area-ext-spec '%s': %s\n",
                   cli_check_area_ext_spec.toUtf8().constData(), cae_err.c_str());
      return 2;
    }
    cae_report = s100::evaluate_check_area_extension(cae_scenario);
    cae_loaded = true;
  } else if (cli_dump_check_area_ext) {
    std::fprintf(stderr, "error: --dump-check-area-ext requires --check-area-ext-spec <file>\n");
    return 2;
  }
  s100::ImportSseReport isse_report;
  bool isse_loaded = false;
  if (!cli_import_sse_spec.isEmpty()) {
    s100::ImportSseScenario isse_scenario;
    std::string isse_err;
    if (!s100::load_import_sse_spec_file(
            std::filesystem::path(cli_import_sse_spec.toStdString()),
            &isse_scenario, &isse_err)) {
      std::fprintf(stderr, "error: --import-sse-spec '%s': %s\n",
                   cli_import_sse_spec.toUtf8().constData(), isse_err.c_str());
      return 2;
    }
    isse_report = s100::evaluate_import_sse(isse_scenario);
    isse_loaded = true;
  } else if (cli_dump_import_sse) {
    std::fprintf(stderr, "error: --dump-import-sse requires --import-sse-spec <file>\n");
    return 2;
  }
  s100::ColourToleranceReport ct_report;
  bool ct_loaded = false;
  if (!cli_colour_tol_spec.isEmpty()) {
    s100::ColourToleranceScenario ct_scenario;
    std::string ct_err;
    if (!s100::load_colour_tolerance_spec_file(
            std::filesystem::path(cli_colour_tol_spec.toStdString()),
            &ct_scenario, &ct_err) ||
        !s100::evaluate_colour_tolerance(ct_scenario, &ct_report, &ct_err)) {
      std::fprintf(stderr, "error: --colour-tolerance-spec '%s': %s\n",
                   cli_colour_tol_spec.toUtf8().constData(), ct_err.c_str());
      return 2;
    }
    ct_loaded = true;
  } else if (cli_dump_colour_tol) {
    std::fprintf(stderr, "error: --dump-colour-tolerance requires --colour-tolerance-spec <file>\n");
    return 2;
  }
  s100::PhysicalDisplayReport pd_report;
  bool pd_loaded = false;
  if (!cli_phys_disp_spec.isEmpty()) {
    s100::PhysicalDisplayScenario pd_scenario;
    std::string pd_err;
    if (!s100::load_physical_display_spec_file(
            std::filesystem::path(cli_phys_disp_spec.toStdString()),
            &pd_scenario, &pd_err) ||
        !s100::evaluate_physical_display(pd_scenario, &pd_report, &pd_err)) {
      std::fprintf(stderr, "error: --physical-display-spec '%s': %s\n",
                   cli_phys_disp_spec.toUtf8().constData(), pd_err.c_str());
      return 2;
    }
    pd_loaded = true;
  } else if (cli_dump_phys_disp) {
    std::fprintf(stderr, "error: --dump-physical-display requires --physical-display-spec <file>\n");
    return 2;
  }
  s100::ManualUpdatesReport mu_report;
  bool mu_loaded = false;
  if (!cli_manual_upd_spec.isEmpty()) {
    s100::ManualUpdatesScenario mu_scenario;
    std::string mu_err;
    if (!s100::load_manual_updates_spec_file(
            std::filesystem::path(cli_manual_upd_spec.toStdString()),
            &mu_scenario, &mu_err) ||
        !s100::evaluate_manual_updates(mu_scenario, &mu_report, &mu_err)) {
      std::fprintf(stderr, "error: --manual-updates-spec '%s': %s\n",
                   cli_manual_upd_spec.toUtf8().constData(), mu_err.c_str());
      return 2;
    }
    mu_loaded = true;
  } else if (cli_dump_manual_upd) {
    std::fprintf(stderr, "error: --dump-manual-updates requires --manual-updates-spec <file>\n");
    return 2;
  }
  s100::DisplayControlsReport dc_report;
  bool dc_loaded = false;
  if (!cli_disp_ctrl_spec.isEmpty()) {
    s100::DisplayControlsScenario dc_scenario;
    std::string dc_err;
    if (!s100::load_display_controls_spec_file(
            std::filesystem::path(cli_disp_ctrl_spec.toStdString()),
            &dc_scenario, &dc_err) ||
        !s100::evaluate_display_controls(dc_scenario, &dc_report, &dc_err)) {
      std::fprintf(stderr, "error: --display-controls-spec '%s': %s\n",
                   cli_disp_ctrl_spec.toUtf8().constData(), dc_err.c_str());
      return 2;
    }
    dc_loaded = true;
  } else if (cli_dump_disp_ctrl) {
    std::fprintf(stderr, "error: --dump-display-controls requires --display-controls-spec <file>\n");
    return 2;
  }
  s100::DatasetUpdatingReport du_report;
  bool du_loaded = false;
  if (!cli_ds_upd_spec.isEmpty()) {
    s100::DatasetUpdatingSpec du_spec;
    std::string du_err;
    if (!s100::load_dataset_updating_spec(
            std::filesystem::path(cli_ds_upd_spec.toStdString()),
            &du_spec, &du_err)) {
      std::fprintf(stderr, "error: --dataset-updating-spec '%s': %s\n",
                   cli_ds_upd_spec.toUtf8().constData(), du_err.c_str());
      return 2;
    }
    du_report = s100::evaluate_dataset_updating(du_spec);
    du_loaded = true;
  } else if (cli_dump_ds_upd) {
    std::fprintf(stderr, "error: --dump-dataset-updating requires --dataset-updating-spec <file>\n");
    return 2;
  }
  s100::InteroperabilityReport ic_report;
  bool ic_loaded = false;
  if (!cli_interop_spec.isEmpty()) {
    s100::InteroperabilitySpec ic_spec;
    std::string ic_err;
    if (!s100::load_interoperability_spec(
            std::filesystem::path(cli_interop_spec.toStdString()),
            &ic_spec, &ic_err)) {
      std::fprintf(stderr, "error: --interop-spec '%s': %s\n",
                   cli_interop_spec.toUtf8().constData(), ic_err.c_str());
      return 2;
    }
    ic_report = s100::evaluate_interoperability(ic_spec);
    ic_loaded = true;
  } else if (cli_dump_interop) {
    std::fprintf(stderr, "error: --dump-interop requires --interop-spec <file>\n");
    return 2;
  }
  s100::LanguagePacksReport lp_report;
  bool lp_loaded = false;
  if (!cli_langpack_spec.isEmpty()) {
    s100::LanguagePacksSpec lp_spec;
    std::string lp_err;
    if (!s100::load_language_packs_spec(
            std::filesystem::path(cli_langpack_spec.toStdString()),
            &lp_spec, &lp_err)) {
      std::fprintf(stderr, "error: --langpack-spec '%s': %s\n",
                   cli_langpack_spec.toUtf8().constData(), lp_err.c_str());
      return 2;
    }
    lp_report = s100::evaluate_language_packs(lp_spec);
    lp_loaded = true;
  } else if (cli_dump_langpack) {
    std::fprintf(stderr, "error: --dump-langpack requires --langpack-spec <file>\n");
    return 2;
  }
  s100::OnlineDataExchangeSpec odx_spec;
  s100::OnlineDataExchangeReport odx_report;
  bool odx_loaded = false;
  if (!cli_odx_spec.isEmpty()) {
    std::string odx_err;
    if (!s100::load_online_data_exchange_spec(
            std::filesystem::path(cli_odx_spec.toStdString()),
            &odx_spec, &odx_err)) {
      std::fprintf(stderr, "error: --odx-spec '%s': %s\n",
                   cli_odx_spec.toUtf8().constData(), odx_err.c_str());
      return 2;
    }
    odx_report = s100::evaluate_online_data_exchange(odx_spec);
    odx_loaded = true;
  } else if (cli_dump_odx) {
    std::fprintf(stderr, "error: --dump-odx requires --odx-spec <file>\n");
    return 2;
  }
  s100::DataQualitySpec dq_spec;
  s100::DataQualityReport dq_report;
  bool dq_loaded = false;
  if (!cli_dq_spec.isEmpty()) {
    std::string dq_err;
    if (!s100::load_data_quality_spec(
            std::filesystem::path(cli_dq_spec.toStdString()),
            &dq_spec, &dq_err)) {
      std::fprintf(stderr, "error: --dq-spec '%s': %s\n",
                   cli_dq_spec.toUtf8().constData(), dq_err.c_str());
      return 2;
    }
    dq_report = s100::evaluate_data_quality(dq_spec);
    dq_loaded = true;
  } else if (cli_dump_dq) {
    std::fprintf(stderr, "error: --dump-dq requires --dq-spec <file>\n");
    return 2;
  }
  s100::CrsAuditReport crs_report;
  bool crs_loaded = false;
  if (!cli_crs_spec.isEmpty()) {
    s100::CrsAuditSpec crs_spec;
    std::string crs_err;
    if (!s100::load_crs_spec(
            std::filesystem::path(cli_crs_spec.toStdString()),
            &crs_spec, &crs_err)) {
      std::fprintf(stderr, "error: --crs-spec '%s': %s\n",
                   cli_crs_spec.toUtf8().constData(), crs_err.c_str());
      return 2;
    }
    crs_report = s100::evaluate_crs_audit(crs_spec);
    crs_loaded = true;
  } else if (cli_dump_crs) {
    std::fprintf(stderr, "error: --dump-crs requires --crs-spec <file>\n");
    return 2;
  }
  s100::DataProtectionPermitsReport permit_report;
  bool permit_loaded = false;
  if (!cli_permit_spec.isEmpty()) {
    s100::DataProtectionPermitsSpec permit_spec;
    std::string permit_err;
    if (!s100::load_data_protection_permits_spec(
            std::filesystem::path(cli_permit_spec.toStdString()),
            &permit_spec, &permit_err)) {
      std::fprintf(stderr, "error: --permit-spec '%s': %s\n",
                   cli_permit_spec.toUtf8().constData(), permit_err.c_str());
      return 2;
    }
    permit_report = s100::evaluate_data_protection_permits(permit_spec);
    permit_loaded = true;
  } else if (cli_dump_permits) {
    std::fprintf(stderr, "error: --dump-permits requires --permit-spec <file>\n");
    return 2;
  }
  s100::GmlDatasetReport gml_report;
  bool gml_loaded = false;
  if (!cli_gml_dataset.isEmpty()) {
    std::string gml_err;
    if (!s100::load_and_validate_gml_dataset(
            std::filesystem::path(cli_gml_dataset.toStdString()),
            &gml_report, &gml_err)) {
      std::fprintf(stderr, "error: --gml-dataset '%s': %s\n",
                   cli_gml_dataset.toUtf8().constData(), gml_err.c_str());
      return 2;
    }
    gml_loaded = true;
  } else if (cli_dump_gml) {
    std::fprintf(stderr, "error: --dump-gml requires --gml-dataset <file>\n");
    return 2;
  }
  s100::ImageryGriddedMetadataSpec im_spec;
  s100::ImageryGriddedMetadataReport im_report;
  bool im_loaded = false;
  if (!cli_imagery_meta.isEmpty()) {
    std::string im_err;
    if (!s100::load_imagery_gridded_metadata_file(
            std::filesystem::path(cli_imagery_meta.toStdString()),
            &im_spec, &im_err)) {
      std::fprintf(stderr, "error: --imagery-meta '%s': %s\n",
                   cli_imagery_meta.toUtf8().constData(), im_err.c_str());
      return 2;
    }
    im_report = s100::evaluate_imagery_gridded_metadata(im_spec);
    im_loaded = true;
  } else if (cli_dump_imagery_meta) {
    std::fprintf(stderr, "error: --dump-imagery-meta requires --imagery-meta <file>\n");
    return 2;
  }
  s100::CoreMetadataSpec cm_spec;
  s100::CoreMetadataReport cm_report;
  bool cm_loaded = false;
  if (!cli_s100_meta.isEmpty()) {
    std::string cm_err;
    if (!s100::load_s100_metadata_file(
            std::filesystem::path(cli_s100_meta.toStdString()),
            &cm_spec, &cm_err)) {
      std::fprintf(stderr, "error: --s100-meta '%s': %s\n",
                   cli_s100_meta.toUtf8().constData(), cm_err.c_str());
      return 2;
    }
    cm_report = s100::evaluate_s100_metadata(cm_spec);
    cm_loaded = true;
  } else if (cli_dump_s100_meta) {
    std::fprintf(stderr, "error: --dump-s100-meta requires --s100-meta <file>\n");
    return 2;
  }
  s100::SpatialSchemaSpec sp_spec;
  s100::SpatialSchemaReport sp_report;
  bool sp_loaded = false;
  if (!cli_spatial_schema.isEmpty()) {
    std::string sp_err;
    if (!s100::load_spatial_schema_file(
            std::filesystem::path(cli_spatial_schema.toStdString()),
            &sp_spec, &sp_err)) {
      std::fprintf(stderr, "error: --spatial-schema '%s': %s\n",
                   cli_spatial_schema.toUtf8().constData(), sp_err.c_str());
      return 2;
    }
    sp_report = s100::evaluate_spatial_schema(sp_spec);
    sp_loaded = true;
  } else if (cli_dump_spatial_schema) {
    std::fprintf(stderr, "error: --dump-spatial-schema requires --spatial-schema <file>\n");
    return 2;
  }
  s100::GfmSchemaSpec gfm_spec;
  s100::GfmReport gfm_report;
  bool gfm_loaded = false;
  if (!cli_gfm_schema.isEmpty()) {
    std::string gfm_err;
    if (!s100::load_gfm_file(
            std::filesystem::path(cli_gfm_schema.toStdString()),
            &gfm_spec, &gfm_err)) {
      std::fprintf(stderr, "error: --gfm-schema '%s': %s\n",
                   cli_gfm_schema.toUtf8().constData(), gfm_err.c_str());
      return 2;
    }
    gfm_report = s100::evaluate_gfm_schema(gfm_spec);
    gfm_loaded = true;
  } else if (cli_dump_gfm) {
    std::fprintf(stderr, "error: --dump-gfm requires --gfm-schema <file>\n");
    return 2;
  }
  s100::ImageryGriddedDataSpec igd_spec;
  s100::ImageryGriddedDataReport igd_report;
  bool igd_loaded = false;
  if (!cli_imagery_gridded.isEmpty()) {
    std::string igd_err;
    if (!s100::load_imagery_gridded_data_file(
            std::filesystem::path(cli_imagery_gridded.toStdString()),
            &igd_spec, &igd_err)) {
      std::fprintf(stderr, "error: --imagery-gridded '%s': %s\n",
                   cli_imagery_gridded.toUtf8().constData(), igd_err.c_str());
      return 2;
    }
    igd_report = s100::evaluate_imagery_gridded_data(igd_spec);
    igd_loaded = true;
  } else if (cli_dump_imagery_gridded) {
    std::fprintf(stderr, "error: --dump-imagery-gridded requires --imagery-gridded <file>\n");
    return 2;
  }
  s100::ConceptualSchemaSpec csl_spec;
  s100::ConceptualSchemaReport csl_report;
  bool csl_loaded = false;
  if (!cli_conceptual_schema.isEmpty()) {
    std::string csl_err;
    if (!s100::load_conceptual_schema_file(
            std::filesystem::path(cli_conceptual_schema.toStdString()),
            &csl_spec, &csl_err)) {
      std::fprintf(stderr, "error: --conceptual-schema '%s': %s\n",
                   cli_conceptual_schema.toUtf8().constData(), csl_err.c_str());
      return 2;
    }
    csl_report = s100::evaluate_conceptual_schema(csl_spec);
    csl_loaded = true;
  } else if (cli_dump_conceptual_schema) {
    std::fprintf(stderr, "error: --dump-conceptual-schema requires --conceptual-schema <file>\n");
    return 2;
  }
  s100::ProductSpecificationSpec ps_spec;
  s100::ProductSpecificationReport ps_report;
  bool ps_loaded = false;
  if (!cli_product_spec.isEmpty()) {
    std::string ps_err;
    if (!s100::load_product_specification_file(
            std::filesystem::path(cli_product_spec.toStdString()),
            &ps_spec, &ps_err)) {
      std::fprintf(stderr, "error: --product-spec '%s': %s\n",
                   cli_product_spec.toUtf8().constData(), ps_err.c_str());
      return 2;
    }
    ps_report = s100::evaluate_product_specification(ps_spec);
    ps_loaded = true;
  } else if (cli_dump_product_spec) {
    std::fprintf(stderr, "error: --dump-product-spec requires --product-spec <file>\n");
    return 2;
  }
  s100::ReRegisterSpec re_spec;
  s100::RegisterManagementReport re_report;
  bool re_loaded = false;
  if (!cli_register_spec.isEmpty()) {
    std::string re_err;
    if (!s100::load_register_management_file(
            std::filesystem::path(cli_register_spec.toStdString()),
            &re_spec, &re_err)) {
      std::fprintf(stderr, "error: --register-spec '%s': %s\n",
                   cli_register_spec.toUtf8().constData(), re_err.c_str());
      return 2;
    }
    re_report = s100::evaluate_register_management(re_spec);
    re_loaded = true;
  } else if (cli_dump_register) {
    std::fprintf(stderr, "error: --dump-register requires --register-spec <file>\n");
    return 2;
  }
  s100::ConceptDataDictionarySpec cd_spec;
  s100::ConceptDataDictionaryReport cd_report;
  bool cd_loaded = false;
  if (!cli_concept_dd.isEmpty()) {
    std::string cd_err;
    if (!s100::load_concept_data_dictionary_file(
            std::filesystem::path(cli_concept_dd.toStdString()),
            &cd_spec, &cd_err)) {
      std::fprintf(stderr, "error: --concept-dd '%s': %s\n",
                   cli_concept_dd.toUtf8().constData(), cd_err.c_str());
      return 2;
    }
    cd_report = s100::evaluate_concept_data_dictionary(cd_spec);
    cd_loaded = true;
  } else if (cli_dump_concept_dd) {
    std::fprintf(stderr, "error: --dump-concept-dd requires --concept-dd <file>\n");
    return 2;
  }
  s100::PortrayalRegister pr_reg;
  s100::PortrayalRegisterReport pr_report;
  bool pr_loaded = false;
  if (!cli_portrayal_reg.isEmpty()) {
    std::string pr_err;
    if (!s100::load_portrayal_register_file(cli_portrayal_reg.toStdString(), pr_reg, pr_err)) {
      std::fprintf(stderr, "error: --portrayal-reg '%s': %s\n",
                   cli_portrayal_reg.toUtf8().constData(), pr_err.c_str());
      return 2;
    }
    pr_report = s100::validate_portrayal_register(pr_reg);
    pr_loaded = true;
  } else if (cli_dump_portrayal_reg) {
    std::fprintf(stderr, "error: --dump-portrayal-reg requires --portrayal-reg <file>\n");
    return 2;
  }
  s100::MpMaintenanceRelease mp_rel;
  s100::MaintenanceProceduresReport mp_report;
  bool mp_loaded = false;
  if (!cli_maintenance_spec.isEmpty()) {
    std::string mp_err;
    if (!s100::load_maintenance_release_file(cli_maintenance_spec.toStdString(), mp_rel, mp_err)) {
      std::fprintf(stderr, "error: --maintenance-spec '%s': %s\n",
                   cli_maintenance_spec.toUtf8().constData(), mp_err.c_str());
      return 2;
    }
    mp_report = s100::validate_maintenance_release(mp_rel);
    mp_loaded = true;
  } else if (cli_dump_maintenance) {
    std::fprintf(stderr, "error: --dump-maintenance requires --maintenance-spec <file>\n");
    return 2;
  }
  s100::HpHarmonisedProfile hp_profile;
  s100::HarmonisedPortrayalReport hp_report;
  bool hp_loaded = false;
  if (!cli_harmonised_portrayal.isEmpty()) {
    std::string hp_err;
    if (!s100::load_harmonised_portrayal_file(cli_harmonised_portrayal.toStdString(), hp_profile, hp_err)) {
      std::fprintf(stderr, "error: --harmonised-portrayal '%s': %s\n",
                   cli_harmonised_portrayal.toUtf8().constData(), hp_err.c_str());
      return 2;
    }
    hp_report = s100::validate_harmonised_portrayal(hp_profile);
    hp_loaded = true;
  } else if (cli_dump_harmonised_portrayal) {
    std::fprintf(stderr, "error: --dump-harmonised-portrayal requires --harmonised-portrayal <file>\n");
    return 2;
  }
  s100::GaAccuracySuite ga_suite;
  s100::GeodeticAccuracyReport ga_report;
  bool ga_loaded = false;
  if (!cli_geodetic_accuracy.isEmpty()) {
    std::string ga_err;
    if (!s100::load_geodetic_accuracy_file(cli_geodetic_accuracy.toStdString(), ga_suite, ga_err)) {
      std::fprintf(stderr, "error: --geodetic-accuracy '%s': %s\n",
                   cli_geodetic_accuracy.toUtf8().constData(), ga_err.c_str());
      return 2;
    }
    ga_report = s100::validate_geodetic_accuracy(ga_suite);
    ga_loaded = true;
  } else if (cli_dump_geodetic_accuracy) {
    ga_suite = s100::builtin_s164_accuracy_suite();
    ga_report = s100::validate_geodetic_accuracy(ga_suite);
  }
  s100::IfDataset if_dataset;
  s100::InvalidFeaturesReport if_report;
  bool if_loaded = false;
  if (!cli_invalid_features.isEmpty()) {
    std::string if_err;
    if (!s100::load_invalid_features_file(cli_invalid_features.toStdString(), if_dataset, if_err)) {
      std::fprintf(stderr, "error: --invalid-features '%s': %s\n",
                   cli_invalid_features.toUtf8().constData(), if_err.c_str());
      return 2;
    }
    if_report = s100::evaluate_invalid_features(if_dataset);
    if_loaded = true;
  } else if (cli_dump_invalid_features) {
    if_dataset = s100::builtin_s164_invalid_features_dataset();
    if_report = s100::evaluate_invalid_features(if_dataset);
  }
  s100::LsScenario ls_scenario;
  s100::LargestScaleHazardsReport ls_report;
  bool ls_loaded = false;
  if (!cli_largest_scale_hazards.isEmpty()) {
    std::string ls_err;
    if (!s100::load_largest_scale_hazards_file(cli_largest_scale_hazards.toStdString(), ls_scenario, ls_err)) {
      std::fprintf(stderr, "error: --largest-scale-hazards '%s': %s\n",
                   cli_largest_scale_hazards.toUtf8().constData(), ls_err.c_str());
      return 2;
    }
    ls_report = s100::evaluate_largest_scale_hazards(ls_scenario);
    ls_loaded = true;
  } else if (cli_dump_largest_scale_hazards) {
    ls_scenario = s100::builtin_s164_largest_scale_scenario(s100::LsEvalMode::RoutePlanning);
    ls_report = s100::evaluate_largest_scale_hazards(ls_scenario);
  }
  s100::PlSuite pl_suite;
  s100::PolarRegionsReport pl_report;
  bool pl_loaded = false;
  if (!cli_polar_regions.isEmpty()) {
    std::string pl_err;
    if (!s100::load_polar_regions_file(cli_polar_regions.toStdString(), pl_suite, pl_err)) {
      std::fprintf(stderr, "error: --polar-regions '%s': %s\n",
                   cli_polar_regions.toUtf8().constData(), pl_err.c_str());
      return 2;
    }
    pl_report = s100::evaluate_polar_regions(pl_suite);
    pl_loaded = true;
  } else if (cli_dump_polar_regions) {
    pl_suite = s100::builtin_s164_polar_regions_suite();
    pl_report = s100::evaluate_polar_regions(pl_suite);
  }
  s100::ScScenario sc_scenario;
  s100::SpecialConditionsReport sc_report;
  bool sc_loaded = false;
  if (!cli_special_conditions.isEmpty()) {
    std::string sc_err;
    if (!s100::load_special_conditions_file(cli_special_conditions.toStdString(), sc_scenario, sc_err)) {
      std::fprintf(stderr, "error: --special-conditions '%s': %s\n",
                   cli_special_conditions.toUtf8().constData(), sc_err.c_str());
      return 2;
    }
    sc_report = s100::evaluate_special_conditions(sc_scenario);
    sc_loaded = true;
  } else if (cli_dump_special_conditions) {
    sc_scenario = s100::builtin_s164_special_conditions_scenario(s100::ScEvalMode::RoutePlanning);
    sc_report = s100::evaluate_special_conditions(sc_scenario);
  }
  s100::ScdScenario scd_scenario;
  s100::SafetyContourDetectionReport scd_report;
  bool scd_loaded = false;
  if (!cli_safety_contour_detect.isEmpty()) {
    std::string scd_err;
    if (!s100::load_safety_contour_detection_file(cli_safety_contour_detect.toStdString(), scd_scenario, scd_err)) {
      std::fprintf(stderr, "error: --safety-contour-detect '%s': %s\n",
                   cli_safety_contour_detect.toUtf8().constData(), scd_err.c_str());
      return 2;
    }
    scd_report = s100::evaluate_safety_contour_detection(scd_scenario);
    scd_loaded = true;
  } else if (cli_dump_safety_contour_detect) {
    scd_scenario = s100::builtin_s164_safety_contour_scenario(s100::ScdEvalMode::RoutePlanning);
    scd_report = s100::evaluate_safety_contour_detection(scd_scenario);
  }
  s100::DftScenario dft_scenario;
  s100::DualFuelTestingReport dft_report;
  bool dft_loaded = false;
  if (!cli_dual_fuel_testing.isEmpty()) {
    std::string dft_err;
    if (!s100::load_dual_fuel_testing_file(cli_dual_fuel_testing.toStdString(), dft_scenario, dft_err)) {
      std::fprintf(stderr, "error: --dual-fuel-testing '%s': %s\n",
                   cli_dual_fuel_testing.toUtf8().constData(), dft_err.c_str());
      return 2;
    }
    dft_report = s100::evaluate_dual_fuel_testing(dft_scenario);
    dft_loaded = true;
  } else if (cli_dump_dual_fuel_testing) {
    dft_scenario = s100::builtin_s164_dual_fuel_scenario();
    dft_report = s100::evaluate_dual_fuel_testing(dft_scenario);
  }
  s100::ScwScenario scw_scenario;
  s100::SafetyContourWlaReport scw_report;
  bool scw_loaded = false;
  if (!cli_safety_contour_wla.isEmpty()) {
    std::string scw_err;
    if (!s100::load_safety_contour_wla_file(cli_safety_contour_wla.toStdString(), scw_scenario, scw_err)) {
      std::fprintf(stderr, "error: --safety-contour-wla '%s': %s\n",
                   cli_safety_contour_wla.toUtf8().constData(), scw_err.c_str());
      return 2;
    }
    scw_report = s100::evaluate_safety_contour_wla(scw_scenario);
    scw_loaded = true;
  } else if (cli_dump_safety_contour_wla) {
    scw_scenario = s100::builtin_s164_safety_contour_wla_scenario();
    scw_report = s100::evaluate_safety_contour_wla(scw_scenario);
  }
  s100::MsScenario ms_scenario;
  s100::MarinerSelectionsReport ms_report;
  bool ms_loaded = false;
  if (!cli_mariner_selections.isEmpty()) {
    std::string ms_err;
    if (!s100::load_mariner_selections_file(cli_mariner_selections.toStdString(), ms_scenario, ms_err)) {
      std::fprintf(stderr, "error: --mariner-selections '%s': %s\n",
                   cli_mariner_selections.toUtf8().constData(), ms_err.c_str());
      return 2;
    }
    ms_report = s100::evaluate_mariner_selections(ms_scenario);
    ms_loaded = true;
  } else if (cli_dump_mariner_selections) {
    ms_scenario = s100::builtin_s164_mariner_selections_scenario();
    ms_report = s100::evaluate_mariner_selections(ms_scenario);
  }
  s100::ScdpScenario sd_scenario;
  s100::SafetyContourDisplayReport sd_report;
  bool sd_loaded = false;
  if (!cli_safety_contour_display.isEmpty()) {
    std::string sd_err;
    if (!s100::load_safety_contour_display_file(cli_safety_contour_display.toStdString(), sd_scenario, sd_err)) {
      std::fprintf(stderr, "error: --safety-contour-display '%s': %s\n",
                   cli_safety_contour_display.toUtf8().constData(), sd_err.c_str());
      return 2;
    }
    sd_report = s100::evaluate_safety_contour_display(sd_scenario);
    sd_loaded = true;
  } else if (cli_dump_safety_contour_display) {
    sd_scenario = s100::builtin_s164_safety_contour_display_scenario();
    sd_report = s100::evaluate_safety_contour_display(sd_scenario);
  }
  s100::SdlScenario sdl_scenario;
  s100::SafetyDepthShallowLabelsReport sdl_report;
  bool sdl_loaded = false;
  if (!cli_safety_depth_labels.isEmpty()) {
    std::string sdl_err;
    if (!s100::load_safety_depth_shallow_labels_file(cli_safety_depth_labels.toStdString(), sdl_scenario, sdl_err)) {
      std::fprintf(stderr, "error: --safety-depth-labels '%s': %s\n",
                   cli_safety_depth_labels.toUtf8().constData(), sdl_err.c_str());
      return 2;
    }
    sdl_report = s100::evaluate_safety_depth_shallow_labels(sdl_scenario);
    sdl_loaded = true;
  } else if (cli_dump_safety_depth_labels) {
    sdl_scenario = s100::builtin_s164_safety_depth_shallow_labels_scenario();
    sdl_report = s100::evaluate_safety_depth_shallow_labels(sdl_scenario);
  }
  s100::SnpScenario snp_scenario;
  s100::ScaleNavPurposeReport snp_report;
  bool snp_loaded = false;
  if (!cli_scale_nav_purpose.isEmpty()) {
    std::string snp_err;
    if (!s100::load_scale_nav_purpose_file(cli_scale_nav_purpose.toStdString(), snp_scenario, snp_err)) {
      std::fprintf(stderr, "error: --scale-nav-purpose '%s': %s\n",
                   cli_scale_nav_purpose.toUtf8().constData(), snp_err.c_str());
      return 2;
    }
    snp_report = s100::evaluate_scale_nav_purpose(snp_scenario);
    snp_loaded = true;
  } else if (cli_dump_scale_nav_purpose) {
    snp_scenario = s100::builtin_s164_scale_nav_purpose_scenario();
    snp_report = s100::evaluate_scale_nav_purpose(snp_scenario);
  }
  s100::WdoScenario wdo_scenario;
  s100::WlaDisplayOperationReport wdo_report;
  bool wdo_loaded = false;
  if (!cli_wla_display_operation.isEmpty()) {
    std::string wdo_err;
    if (!s100::load_wla_display_operation_file(cli_wla_display_operation.toStdString(), wdo_scenario, wdo_err)) {
      std::fprintf(stderr, "error: --wla-display-operation '%s': %s\n",
                   cli_wla_display_operation.toUtf8().constData(), wdo_err.c_str());
      return 2;
    }
    wdo_report = s100::evaluate_wla_display_operation(wdo_scenario);
    wdo_loaded = true;
  } else if (cli_dump_wla_display_operation) {
    wdo_scenario = s100::builtin_s164_wla_display_operation_scenario();
    wdo_report = s100::evaluate_wla_display_operation(wdo_scenario);
  }
  s100::MobScenario mob_scenario;
  s100::ModeOrientationBarsReport mob_report;
  bool mob_loaded = false;
  if (!cli_mode_orientation_bars.isEmpty()) {
    std::string mob_err;
    if (!s100::load_mode_orientation_bars_file(cli_mode_orientation_bars.toStdString(), mob_scenario, mob_err)) {
      std::fprintf(stderr, "error: --mode-orientation-bars '%s': %s\n",
                   cli_mode_orientation_bars.toUtf8().constData(), mob_err.c_str());
      return 2;
    }
    mob_report = s100::evaluate_mode_orientation_bars(mob_scenario);
    mob_loaded = true;
  } else if (cli_dump_mode_orientation_bars) {
    mob_scenario = s100::builtin_s164_mode_orientation_bars_scenario();
    mob_report = s100::evaluate_mode_orientation_bars(mob_scenario);
  }
  s100::SrlScenario srl_scenario;
  s100::SymbolsRedrawLegendReport srl_report;
  bool srl_loaded = false;
  if (!cli_symbols_redraw_legend.isEmpty()) {
    std::string srl_err;
    if (!s100::load_symbols_redraw_legend_file(cli_symbols_redraw_legend.toStdString(), srl_scenario, srl_err)) {
      std::fprintf(stderr, "error: --symbols-redraw-legend '%s': %s\n",
                   cli_symbols_redraw_legend.toUtf8().constData(), srl_err.c_str());
      return 2;
    }
    srl_report = s100::evaluate_symbols_redraw_legend(srl_scenario);
    srl_loaded = true;
  } else if (cli_dump_symbols_redraw_legend) {
    srl_scenario = s100::builtin_s164_symbols_redraw_legend_scenario();
    srl_report = s100::evaluate_symbols_redraw_legend(srl_scenario);
  }
  if (cli_alert_mode == s100::AlertCheckMode::RoutePlan && cli_alert_req.route.size() < 2) {
    std::fprintf(stderr, "error: --alert-mode plan requires --route with >= 2 waypoints\n");
    return 2;
  }
  if (cli_alert_mode == s100::AlertCheckMode::RouteMonitor && !cli_alert_req.own_ship.valid) {
    std::fprintf(stderr, "error: --alert-mode monitor requires --own-ship <lon,lat,course_deg,speed_kn>\n");
    return 2;
  }
  (void)cli_alert_mode_set;

  // Validate --graphical-index-products and load --graphical-index-catalog files (S-98 §12.5).
  if (!cli_gi_products_arg.isEmpty()) {
    std::string perr;
    if (!s100::parse_graphical_index_products_csv(cli_gi_products_arg.toStdString(), cli_gi_filter, &perr)) {
      std::fprintf(stderr, "error: %s\n", perr.c_str());
      return 2;
    }
  }
  for (const auto& cp : cli_gi_catalog_paths) {
    std::string cerr;
    if (!s100::load_catalog_graphical_index_file(fs::path(cp.toStdString()), loaded_gi_catalog_entries, &cerr)) {
      std::fprintf(stderr, "error: failed to load --graphical-index-catalog '%s': %s\n",
                   cp.toUtf8().constData(), cerr.c_str());
      return 2;
    }
  }
  // Load and validate --update-base and --manual-updates files (S-98 §12.12).
  if (!cli_ur_base_path.isEmpty()) {
    s100::Dataset base_ds;
    s100::LoadError berr;
    if (!s100::open_dataset(fs::path(cli_ur_base_path.toStdString()), base_ds, &berr)) {
      std::fprintf(stderr, "error: failed to load --update-base '%s': %s\n",
                   cli_ur_base_path.toUtf8().constData(), berr.message.c_str());
      return 2;
    }
    loaded_ur_base_ds = std::move(base_ds);
  }
  if (!cli_ur_manual_path.isEmpty()) {
    s100::ManualUpdateStore store;
    std::string merr;
    if (!s100::load_manual_updates_file(fs::path(cli_ur_manual_path.toStdString()), store, &merr)) {
      std::fprintf(stderr, "error: failed to load --manual-updates '%s': %s\n",
                   cli_ur_manual_path.toUtf8().constData(), merr.c_str());
      return 2;
    }
    loaded_ur_manual_store = std::move(store);
  }
  // Load and validate --s128-ref files (S-98 Appendix C).
  for (const auto& rp : cli_s128_refs) {
    s100::S128CatalogueRef ref;
    std::string rerr;
    if (!s100::load_s128_catalogue_ref(rp, ref, &rerr)) {
      std::fprintf(stderr, "error: %s\n", rerr.c_str());
      return 2;
    }
    loaded_s128_refs.push_back(std::move(ref));
  }

  // Validate WLA CLI options (S-98 Appendix D-2).
  if (seen_wla_time && (seen_wla_from || seen_wla_to)) {
    std::fprintf(stderr, "error: cannot combine --wla-time with --wla-from/--wla-to\n");
    return 2;
  }
  if (seen_wla_from != seen_wla_to) {
    std::fprintf(stderr, "error: --wla-from and --wla-to must both be provided\n");
    return 2;
  }
  if (seen_wla_time) {
    s100::WlaUtcTime parsed_t;
    std::string perr;
    if (!s100::parse_wla_iso_utc(cli_wla_time.toStdString(), parsed_t, &perr)) {
      std::fprintf(stderr, "error: invalid --wla-time '%s': %s\n",
                   cli_wla_time.toUtf8().constData(), perr.c_str());
      return 2;
    }
    cli_wla_mode = s100::WlaMode::Option1SingleTime;
  } else if (seen_wla_from && seen_wla_to) {
    s100::WlaUtcTime parsed_from, parsed_to;
    std::string perr;
    if (!s100::parse_wla_iso_utc(cli_wla_from.toStdString(), parsed_from, &perr)) {
      std::fprintf(stderr, "error: invalid --wla-from '%s': %s\n",
                   cli_wla_from.toUtf8().constData(), perr.c_str());
      return 2;
    }
    if (!s100::parse_wla_iso_utc(cli_wla_to.toStdString(), parsed_to, &perr)) {
      std::fprintf(stderr, "error: invalid --wla-to '%s': %s\n",
                   cli_wla_to.toUtf8().constData(), perr.c_str());
      return 2;
    }
    if (parsed_from.epoch_seconds > parsed_to.epoch_seconds) {
      std::fprintf(stderr, "error: --wla-from must be <= --wla-to\n");
      return 2;
    }
    cli_wla_mode = s100::WlaMode::Option2Period;
  }

  if (have_view_scale && view_scale_denom <= 0) {
    std::fprintf(stderr, "error: --view-scale must be > 0 (got %ld)\n", view_scale_denom);
    return 2;
  }
  if (!sysdb_dir.isEmpty() && !cell.isEmpty()) {
    std::fprintf(stderr, "error: --sysdb and positional cell path are mutually exclusive\n");
    return 2;
  }
  if (cli_highlight_dd_on && cli_highlight_dd_off) {
    std::fprintf(stderr, "error: --highlight-date-dependent and --no-highlight-date-dependent conflict\n");
    return 2;
  }
  if (seen_display_time) {
    std::int64_t parsed_epoch = 0;
    if (!s100::parse_gridded_iso_utc(cli_display_time_arg.toStdString(), parsed_epoch)) {
      std::fprintf(stderr, "error: invalid --display-time '%s' (expected valid ISO-8601 UTC)\n",
                   cli_display_time_arg.toUtf8().constData());
      return 2;
    }
  }
  if (seen_s111_rmax) {
    const std::string raw = cli_s111_rmax_arg.toStdString();
    char* endp = nullptr;
    const double val = std::strtod(raw.c_str(), &endp);
    if (raw.empty() || endp == raw.c_str() || *endp != '\0' || !std::isfinite(val) ||
        val <= 0.0 || val > 1.0) {
      std::fprintf(stderr, "error: invalid --s111-rmax '%s' (expected float in (0.0, 1.0])\n",
                   raw.c_str());
      return 2;
    }
    cli_s111_rmax = val;
  }
  s100::ViewingDateSpec cli_viewing_date = s100::ViewingDateSpec::disabled();
  if (!cli_view_date_end_arg.isEmpty() && cli_view_date_arg.isEmpty()) {
    std::fprintf(stderr, "error: --view-date-end requires --view-date\n");
    return 2;
  }
  if (!cli_view_date_arg.isEmpty()) {
    s100::CalendarDate vd_start{};
    if (!s100::parse_iso_date(cli_view_date_arg.toStdString(), vd_start)) {
      std::fprintf(stderr, "error: invalid --view-date '%s' (expected valid YYYY-MM-DD)\n",
                   cli_view_date_arg.toUtf8().constData());
      return 2;
    }
    if (!cli_view_date_end_arg.isEmpty()) {
      s100::CalendarDate vd_end{};
      if (!s100::parse_iso_date(cli_view_date_end_arg.toStdString(), vd_end)) {
        std::fprintf(stderr, "error: invalid --view-date-end '%s' (expected valid YYYY-MM-DD)\n",
                     cli_view_date_end_arg.toUtf8().constData());
        return 2;
      }
      if (vd_end < vd_start) {
        std::fprintf(stderr, "error: --view-date-end '%s' is before --view-date '%s'\n",
                     cli_view_date_end_arg.toUtf8().constData(),
                     cli_view_date_arg.toUtf8().constData());
        return 2;
      }
      cli_viewing_date = s100::ViewingDateSpec::range(vd_start, vd_end);
    } else {
      cli_viewing_date = s100::ViewingDateSpec::single(vd_start);
    }
  }
  s100::CalendarDate cli_ref_date = s100::today_utc();
  if (!cli_ref_date_arg.isEmpty()) {
    if (!s100::parse_iso_date(cli_ref_date_arg.toStdString(), cli_ref_date)) {
      std::fprintf(stderr, "error: invalid --ref-date '%s' (expected valid YYYY-MM-DD)\n",
                   cli_ref_date_arg.toUtf8().constData());
      return 2;
    }
  }
  std::optional<s100::Bounds> initial_bbox;
  if (!bbox_arg.isEmpty()) {
    s100::Bounds b;
    QString berr;
    if (!s100::viewer::parse_bbox_arg(bbox_arg, b, &berr)) {
      std::fprintf(stderr, "error: invalid --bbox '%s': %s\n",
                   bbox_arg.toUtf8().constData(), berr.toUtf8().constData());
      return 2;
    }
    initial_bbox = b;
  }
  std::optional<s100::SystemDatabase> cli_sysdb;
  if (!sysdb_dir.isEmpty()) {
    const fs::path db_path = sysdb_dir.toStdString();
    if (!fs::is_directory(db_path) || !fs::is_regular_file(db_path / "index")) {
      std::fprintf(stderr, "error: invalid --sysdb directory '%s' (missing index)\n",
                   sysdb_dir.toUtf8().constData());
      return 2;
    }
    s100::SystemDatabase opened;
    s100::LoadError db_err;
    if (!opened.open(db_path, &db_err)) {
      std::fprintf(stderr, "error: failed to open --sysdb '%s': %s\n",
                   sysdb_dir.toUtf8().constData(), db_err.message.c_str());
      return 2;
    }
    cli_sysdb = std::move(opened);
  }
  const bool cell_is_hdf5 =
      cell.endsWith(QLatin1String(".h5"), Qt::CaseInsensitive) ||
      cell.endsWith(QLatin1String(".hdf5"), Qt::CaseInsensitive);
  // Opening an S-102 cell alone: default to S-102 FC/PC unless the user overrode paths.
  if (cell_is_hdf5) {
    if (!fc_set && QString(S100_DEFAULT_S102_FC).size() > 0) fc_path = catalogue_qstring(S100_DEFAULT_S102_FC);
    if (!pc_set && QString(S100_DEFAULT_S102_PC).size() > 0) pc_path = catalogue_qstring(S100_DEFAULT_S102_PC);
  }
  if (palette_name != QLatin1String("Day") && palette_name != QLatin1String("Dusk") &&
      palette_name != QLatin1String("Night")) {
    std::fprintf(stderr, "unknown --palette '%s' (use Day, Dusk, or Night)\n",
                 palette_name.toUtf8().constData());
    return 2;
  }

  QMainWindow win;
  win.setWindowTitle("s100-viewer");
  auto* central = new QWidget;
  auto* layout = new QVBoxLayout(central);
  auto* bar_wrap = new QWidget;
  bar_wrap->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
  auto* bar = new QHBoxLayout(bar_wrap);
  bar->setContentsMargins(0, 0, 0, 0);
  bar->setSpacing(4);
  auto* geo = new QCheckBox("geographic");
  auto* meta = new QCheckBox("meta");
  auto* carto = new QCheckBox("cartographic");
  geo->setChecked(true);
  meta->setChecked(false);  // meta layers off by default
  carto->setChecked(true);
  bar->addWidget(geo);
  bar->addWidget(meta);
  bar->addWidget(carto);
  bar->addWidget(new QLabel("palette:"));
  auto* palette_combo = new QComboBox;
  palette_combo->addItems({QStringLiteral("Day"), QStringLiteral("Dusk"), QStringLiteral("Night")});
  palette_combo->setCurrentText(palette_name);
  bar->addWidget(palette_combo);
  auto* open_sysdb_btn = new QPushButton("Open SysDB...");
  bar->addWidget(open_sysdb_btn);
  auto* ov_s102_cb = new QCheckBox("S-102");
  auto* ov_s104_cb = new QCheckBox("S-104");
  auto* ov_s111_cb = new QCheckBox("S-111");
  auto* ov_s124_cb = new QCheckBox("S-124");
  ov_s102_cb->setChecked(cli_overlay_vis.s102);
  ov_s104_cb->setChecked(cli_overlay_vis.s104);
  ov_s111_cb->setChecked(cli_overlay_vis.s111);
  ov_s124_cb->setChecked(cli_overlay_vis.s124);
  const bool show_ov_cbs = cli_sysdb.has_value();
  for (QCheckBox* cb : {ov_s102_cb, ov_s104_cb, ov_s111_cb, ov_s124_cb}) {
    cb->setVisible(show_ov_cbs);
    bar->addWidget(cb);
  }
  auto* esc_cb = new QCheckBox("ESC");
  esc_cb->setChecked(cli_esc_enabled);
  auto* esc_label = new QLabel("Safety Contour (m):");
  auto* esc_spin = new QDoubleSpinBox;
  esc_spin->setRange(0.0, 500.0);
  esc_spin->setSingleStep(0.5);
  esc_spin->setDecimals(1);
  esc_spin->setValue(cli_safety_contour_m);
  for (QWidget* w : {static_cast<QWidget*>(esc_cb), static_cast<QWidget*>(esc_label),
                     static_cast<QWidget*>(esc_spin)}) {
    w->setVisible(show_ov_cbs);
    bar->addWidget(w);
  }
  auto* wla_label = new QLabel("WLA:");
  auto* wla_mode_box = new QComboBox;
  wla_mode_box->addItems({"Off", "Time", "Period"});
  wla_mode_box->setCurrentIndex(cli_wla_mode == s100::WlaMode::Option1SingleTime ? 1
                                : cli_wla_mode == s100::WlaMode::Option2Period ? 2
                                                                               : 0);
  auto* wla_t1_edit = new QLineEdit(cli_wla_mode == s100::WlaMode::Option1SingleTime
                                        ? cli_wla_time
                                        : cli_wla_from);
  wla_t1_edit->setPlaceholderText("YYYY-MM-DDTHH:MMZ");
  wla_t1_edit->setMinimumWidth(0);
  wla_t1_edit->setMaximumWidth(125);
  auto* wla_t2_edit = new QLineEdit(cli_wla_to);
  wla_t2_edit->setPlaceholderText("YYYY-MM-DDTHH:MMZ");
  wla_t2_edit->setMinimumWidth(0);
  wla_t2_edit->setMaximumWidth(125);
  wla_label->setVisible(show_ov_cbs);
  wla_mode_box->setVisible(show_ov_cbs);
  wla_t1_edit->setVisible(show_ov_cbs && cli_wla_mode != s100::WlaMode::Off);
  wla_t2_edit->setVisible(show_ov_cbs && cli_wla_mode == s100::WlaMode::Option2Period);
  bar->addWidget(wla_label);
  bar->addWidget(wla_mode_box);
  bar->addWidget(wla_t1_edit);
  bar->addWidget(wla_t2_edit);
  bar->addStretch();

  auto* split = new QSplitter;
  auto* layer_list = new QListWidget;
  layer_list->setMinimumWidth(220);
  auto* map = new MapWidget;
  auto* pick_panel = new QWidget;
  pick_panel->setFixedWidth(320);
  auto* pick_layout = new QVBoxLayout(pick_panel);
  pick_layout->setContentsMargins(6, 6, 6, 6);
  pick_layout->setSpacing(4);
  auto* pick_hdr = new QHBoxLayout;
  auto* pick_title = new QLabel(QStringLiteral("Pick Report"));
  auto* pick_close = new QPushButton(QStringLiteral("×"));
  pick_close->setFixedSize(22, 22);
  pick_hdr->addWidget(pick_title);
  pick_hdr->addStretch();
  pick_hdr->addWidget(pick_close);
  auto* pick_text = new QPlainTextEdit;
  pick_text->setReadOnly(true);
  pick_text->setLineWrapMode(QPlainTextEdit::WidgetWidth);
  pick_layout->addLayout(pick_hdr);
  pick_layout->addWidget(pick_text, 1);
  pick_panel->setVisible(false);

  auto* navwarn_panel = new QWidget;
  navwarn_panel->setFixedWidth(320);
  auto* navwarn_layout = new QVBoxLayout(navwarn_panel);
  navwarn_layout->setContentsMargins(6, 6, 6, 6);
  navwarn_layout->setSpacing(4);
  auto* navwarn_hdr = new QHBoxLayout;
  auto* navwarn_title = new QLabel(QStringLiteral("S-124 NAVWARN List"));
  auto* navwarn_close = new QPushButton(QStringLiteral("×"));
  navwarn_close->setFixedSize(22, 22);
  navwarn_hdr->addWidget(navwarn_title);
  navwarn_hdr->addStretch();
  navwarn_hdr->addWidget(navwarn_close);
  auto* navwarn_text = new QPlainTextEdit;
  navwarn_text->setReadOnly(true);
  navwarn_text->setLineWrapMode(QPlainTextEdit::WidgetWidth);
  navwarn_layout->addLayout(navwarn_hdr);
  navwarn_layout->addWidget(navwarn_text, 1);
  navwarn_panel->setVisible(false);

  auto* legend_panel = new QWidget;
  legend_panel->setFixedWidth(320);
  auto* legend_layout = new QVBoxLayout(legend_panel);
  legend_layout->setContentsMargins(6, 6, 6, 6);
  legend_layout->setSpacing(4);
  auto* legend_hdr = new QHBoxLayout;
  auto* legend_title = new QLabel(QStringLiteral("ECDIS Legend"));
  auto* legend_expand_btn = new QPushButton(cli_legend_expand ? QStringLiteral("Compact") : QStringLiteral("Expand"));
  legend_expand_btn->setFixedHeight(22);
  auto* legend_close = new QPushButton(QStringLiteral("×"));
  legend_close->setFixedSize(22, 22);
  legend_hdr->addWidget(legend_title);
  legend_hdr->addStretch();
  legend_hdr->addWidget(legend_expand_btn);
  legend_hdr->addWidget(legend_close);
  auto* legend_text = new QPlainTextEdit;
  legend_text->setReadOnly(true);
  legend_text->setLineWrapMode(QPlainTextEdit::WidgetWidth);
  legend_layout->addLayout(legend_hdr);
  legend_layout->addWidget(legend_text, 1);
  legend_panel->setVisible(false);

  split->addWidget(layer_list);
  split->addWidget(map);
  auto* usr_panel = new QWidget;
  usr_panel->setFixedWidth(320);
  auto* usr_layout = new QVBoxLayout(usr_panel);
  usr_layout->setContentsMargins(6, 6, 6, 6);
  usr_layout->setSpacing(4);
  auto* usr_hdr = new QHBoxLayout;
  auto* usr_title = new QLabel(QStringLiteral("Update Status Report"));
  usr_title->setStyleSheet(QStringLiteral("font-weight: bold;"));
  auto* usr_mode_btn = new QPushButton(
      cli_usr_type == s100::UpdateReportType::ENC ? QStringLiteral("ENP") : QStringLiteral("ENC"));
  auto* usr_close = new QPushButton(QStringLiteral("×"));
  usr_close->setFixedWidth(24);
  usr_hdr->addWidget(usr_title, 1);
  usr_hdr->addWidget(usr_mode_btn);
  usr_hdr->addWidget(usr_close);
  auto* usr_text = new QPlainTextEdit;
  usr_text->setReadOnly(true);
  usr_text->setLineWrapMode(QPlainTextEdit::WidgetWidth);
  usr_layout->addLayout(usr_hdr);
  usr_layout->addWidget(usr_text, 1);
  usr_panel->setVisible(false);

  auto* ur_panel = new QWidget;
  ur_panel->setFixedWidth(320);
  auto* ur_layout = new QVBoxLayout(ur_panel);
  ur_layout->setContentsMargins(6, 6, 6, 6);
  ur_layout->setSpacing(4);
  auto* ur_hdr = new QHBoxLayout;
  auto* ur_title = new QLabel(QStringLiteral("Update Review"));
  ur_title->setStyleSheet(QStringLiteral("font-weight: bold;"));
  auto* ur_arch_btn = new QPushButton(
      cli_ur_show_archived ? QStringLiteral("Hide Arch") : QStringLiteral("Show Arch"));
  auto* ur_close = new QPushButton(QStringLiteral("×"));
  ur_close->setFixedWidth(24);
  ur_hdr->addWidget(ur_title, 1);
  ur_hdr->addWidget(ur_arch_btn);
  ur_hdr->addWidget(ur_close);
  auto* ur_text = new QPlainTextEdit;
  ur_text->setReadOnly(true);
  ur_text->setLineWrapMode(QPlainTextEdit::WidgetWidth);
  ur_layout->addLayout(ur_hdr);
  ur_layout->addWidget(ur_text, 1);
  ur_panel->setVisible(false);

  split->addWidget(ur_panel);

  auto* gi_panel = new QWidget;
  gi_panel->setObjectName(QStringLiteral("gi_panel"));
  gi_panel->setFixedWidth(320);
  gi_panel->setAutoFillBackground(true);
  gi_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* gi_layout = new QVBoxLayout(gi_panel);
  gi_layout->setContentsMargins(6, 6, 6, 6);
  gi_layout->setSpacing(4);
  auto* gi_hdr = new QHBoxLayout;
  auto* gi_title = new QLabel(QStringLiteral("Graphical Index"));
  auto* gi_close = new QPushButton(QStringLiteral("×"));
  gi_close->setFixedSize(22, 22);
  gi_hdr->addWidget(gi_title, 1);
  gi_hdr->addWidget(gi_close);
  gi_layout->addLayout(gi_hdr);

  auto* gi_row1 = new QHBoxLayout;
  auto* gi_cb_101 = new QCheckBox(QStringLiteral("S-101"));
  auto* gi_cb_102 = new QCheckBox(QStringLiteral("S-102"));
  auto* gi_cb_104 = new QCheckBox(QStringLiteral("S-104"));
  gi_cb_101->setChecked(cli_gi_filter.s101);
  gi_cb_102->setChecked(cli_gi_filter.s102);
  gi_cb_104->setChecked(cli_gi_filter.s104);
  gi_row1->addWidget(gi_cb_101);
  gi_row1->addWidget(gi_cb_102);
  gi_row1->addWidget(gi_cb_104);
  gi_layout->addLayout(gi_row1);

  auto* gi_row2 = new QHBoxLayout;
  auto* gi_cb_111 = new QCheckBox(QStringLiteral("S-111"));
  auto* gi_cb_124 = new QCheckBox(QStringLiteral("S-124"));
  gi_cb_111->setChecked(cli_gi_filter.s111);
  gi_cb_124->setChecked(cli_gi_filter.s124);
  gi_row2->addWidget(gi_cb_111);
  gi_row2->addWidget(gi_cb_124);
  gi_row2->addStretch(1);
  gi_layout->addLayout(gi_row2);

  auto* gi_row3 = new QHBoxLayout;
  auto* gi_cb_inst = new QCheckBox(QStringLiteral("Installed (solid)"));
  auto* gi_cb_avail = new QCheckBox(QStringLiteral("Available (dashed)"));
  gi_cb_inst->setChecked(cli_gi_filter.show_installed);
  gi_cb_avail->setChecked(cli_gi_filter.show_available);
  gi_row3->addWidget(gi_cb_inst);
  gi_row3->addWidget(gi_cb_avail);
  gi_layout->addLayout(gi_row3);

  auto* gi_text = new QPlainTextEdit;
  gi_text->setReadOnly(true);
  gi_text->setLineWrapMode(QPlainTextEdit::WidgetWidth);
  gi_layout->addWidget(gi_text, 1);
  if (QStyle* gi_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    gi_fusion->setParent(&app);
    gi_panel->setStyle(gi_fusion);
    for (QWidget* w : gi_panel->findChildren<QWidget*>()) {
      w->setStyle(gi_fusion);
    }
  }
  gi_panel->setVisible(false);
  split->addWidget(gi_panel);

  auto* alert_panel = new QWidget;
  alert_panel->setObjectName(QStringLiteral("alert_panel"));
  alert_panel->setFixedWidth(320);
  alert_panel->setAutoFillBackground(true);
  alert_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* alert_layout = new QVBoxLayout(alert_panel);
  alert_layout->setContentsMargins(6, 6, 6, 6);
  alert_layout->setSpacing(4);
  auto* alert_hdr = new QHBoxLayout;
  auto* alert_title = new QLabel(QStringLiteral("Alerts & Route Check"));
  auto* alert_close = new QPushButton(QStringLiteral("×"));
  alert_close->setFixedSize(22, 22);
  alert_hdr->addWidget(alert_title, 1);
  alert_hdr->addWidget(alert_close);
  alert_layout->addLayout(alert_hdr);

  auto* alert_cb_zoc = new QCheckBox(QStringLiteral("ZOC Table 3 Extend"));
  alert_cb_zoc->setChecked(cli_alert_zoc_extend);
  alert_layout->addWidget(alert_cb_zoc);

  auto* alert_text = new QPlainTextEdit;
  alert_text->setReadOnly(true);
  alert_text->setLineWrapMode(QPlainTextEdit::WidgetWidth);
  alert_layout->addWidget(alert_text, 1);
  if (QStyle* alert_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    alert_fusion->setParent(&app);
    alert_panel->setStyle(alert_fusion);
    for (QWidget* w : alert_panel->findChildren<QWidget*>()) {
      w->setStyle(alert_fusion);
    }
  }
  alert_panel->setVisible(false);
  split->addWidget(alert_panel);

  auto* cal_panel = new QWidget;
  cal_panel->setObjectName(QStringLiteral("cal_panel"));
  cal_panel->setFixedWidth(320);
  cal_panel->setAutoFillBackground(true);
  cal_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* cal_layout = new QVBoxLayout(cal_panel);
  cal_layout->setContentsMargins(6, 6, 6, 6);
  cal_layout->setSpacing(4);
  auto* cal_hdr = new QHBoxLayout;
  auto* cal_title = new QLabel(QStringLiteral("Display Calibration"));
  cal_title->setStyleSheet(QStringLiteral("font-weight: bold;"));
  auto* cal_close = new QPushButton(QStringLiteral("×"));
  cal_close->setFixedSize(22, 22);
  cal_hdr->addWidget(cal_title);
  cal_hdr->addStretch();
  cal_hdr->addWidget(cal_close);
  cal_layout->addLayout(cal_hdr);
  auto* cal_text = new QPlainTextEdit;
  cal_text->setReadOnly(true);
  cal_text->setLineWrapMode(QPlainTextEdit::WidgetWidth);
  cal_layout->addWidget(cal_text, 1);
  if (QStyle* cal_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    cal_panel->setStyle(cal_fusion);
    for (QWidget* w : cal_panel->findChildren<QWidget*>()) {
      w->setStyle(cal_fusion);
    }
  }
  cal_panel->setVisible(false);
  split->addWidget(cal_panel);

  auto* sf_panel = new QWidget;
  sf_panel->setObjectName(QStringLiteral("sf_panel"));
  sf_panel->setFixedWidth(320);
  sf_panel->setAutoFillBackground(true);
  sf_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* sf_layout = new QVBoxLayout(sf_panel);
  sf_layout->setContentsMargins(6, 6, 6, 6);
  sf_layout->setSpacing(4);
  auto* sf_hdr = new QHBoxLayout;
  auto* sf_title = new QLabel(QStringLiteral("Support Files"));
  sf_title->setStyleSheet(QStringLiteral("font-weight: bold;"));
  auto* sf_close = new QPushButton(QStringLiteral("×"));
  sf_close->setFixedSize(22, 22);
  sf_hdr->addWidget(sf_title);
  sf_hdr->addStretch();
  sf_hdr->addWidget(sf_close);
  sf_layout->addLayout(sf_hdr);
  auto* sf_preview = new QLabel;
  sf_preview->setObjectName(QStringLiteral("sf_preview"));
  sf_preview->setAlignment(Qt::AlignCenter);
  sf_preview->setFixedHeight(200);
  sf_preview->setVisible(false);
  sf_layout->addWidget(sf_preview);
  auto* sf_text = new QPlainTextEdit;
  sf_text->setReadOnly(true);
  sf_text->setLineWrapMode(QPlainTextEdit::WidgetWidth);
  sf_layout->addWidget(sf_text, 1);
  if (QStyle* sf_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    sf_panel->setStyle(sf_fusion);
    for (QWidget* w : sf_panel->findChildren<QWidget*>()) {
      w->setStyle(sf_fusion);
    }
  }
  sf_panel->setVisible(false);
  split->addWidget(sf_panel);

  auto* ts_panel = new QWidget;
  ts_panel->setObjectName(QStringLiteral("ts_panel"));
  ts_panel->setFixedWidth(320);
  ts_panel->setAutoFillBackground(true);
  ts_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* ts_layout = new QVBoxLayout(ts_panel);
  ts_layout->setContentsMargins(6, 6, 6, 6);
  ts_layout->setSpacing(4);
  auto* ts_hdr = new QHBoxLayout;
  auto* ts_title = new QLabel(QStringLiteral("Tidal Stream"));
  ts_title->setStyleSheet(QStringLiteral("font-weight: bold;"));
  auto* ts_close = new QPushButton(QStringLiteral("×"));
  ts_close->setFixedSize(22, 22);
  ts_hdr->addWidget(ts_title);
  ts_hdr->addStretch();
  ts_hdr->addWidget(ts_close);
  ts_layout->addLayout(ts_hdr);
  auto* ts_summary = new QLabel(QStringLiteral("Tables: 0 | Stations: 0"));
  ts_layout->addWidget(ts_summary);
  auto* ts_selector = new QComboBox;
  ts_layout->addWidget(ts_selector);
  auto* ts_scroll = new QScrollArea;
  ts_scroll->setWidgetResizable(true);
  ts_scroll->setFrameShape(QFrame::NoFrame);
  auto* ts_container = new QWidget;
  auto* ts_cards_layout = new QVBoxLayout(ts_container);
  ts_cards_layout->setContentsMargins(2, 2, 2, 2);
  ts_cards_layout->setSpacing(8);
  ts_cards_layout->addStretch();
  ts_scroll->setWidget(ts_container);
  ts_layout->addWidget(ts_scroll, 1);
  if (QStyle* ts_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    ts_panel->setStyle(ts_fusion);
    for (QWidget* w : ts_panel->findChildren<QWidget*>()) {
      w->setStyle(ts_fusion);
    }
  }
  ts_panel->setVisible(false);
  split->addWidget(ts_panel);

  auto* cat_panel = new QWidget;
  cat_panel->setObjectName(QStringLiteral("cat_panel"));
  cat_panel->setFixedWidth(320);
  cat_panel->setAutoFillBackground(true);
  cat_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* cat_layout = new QVBoxLayout(cat_panel);
  cat_layout->setContentsMargins(6, 6, 6, 6);
  cat_layout->setSpacing(4);
  auto* cat_hdr = new QHBoxLayout;
  auto* cat_title = new QLabel(QStringLiteral("Catalogues"));
  cat_title->setStyleSheet(QStringLiteral("font-weight: bold;"));
  auto* cat_close = new QPushButton(QStringLiteral("×"));
  cat_close->setFixedSize(22, 22);
  cat_hdr->addWidget(cat_title);
  cat_hdr->addStretch();
  cat_hdr->addWidget(cat_close);
  cat_layout->addLayout(cat_hdr);
  auto* cat_summary = new QLabel(QStringLiteral("Installed: 0 (FC: 0, PC: 0) | Checks: 0"));
  cat_summary->setWordWrap(true);
  cat_layout->addWidget(cat_summary);
  auto* cat_scroll = new QScrollArea;
  cat_scroll->setWidgetResizable(true);
  cat_scroll->setFrameShape(QFrame::NoFrame);
  auto* cat_container = new QWidget;
  auto* cat_cards_layout = new QVBoxLayout(cat_container);
  cat_cards_layout->setContentsMargins(2, 2, 2, 2);
  cat_cards_layout->setSpacing(8);
  cat_cards_layout->addStretch();
  cat_scroll->setWidget(cat_container);
  cat_layout->addWidget(cat_scroll, 1);
  if (QStyle* cat_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    cat_panel->setStyle(cat_fusion);
    for (QWidget* w : cat_panel->findChildren<QWidget*>()) {
      w->setStyle(cat_fusion);
    }
  }
  cat_panel->setVisible(false);
  split->addWidget(cat_panel);

  auto* ctx_panel = new QWidget;
  ctx_panel->setObjectName(QStringLiteral("ctx_panel"));
  ctx_panel->setFixedWidth(320);
  ctx_panel->setAutoFillBackground(true);
  ctx_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* ctx_layout = new QVBoxLayout(ctx_panel);
  ctx_layout->setContentsMargins(6, 6, 6, 6);
  ctx_layout->setSpacing(4);
  auto* ctx_hdr = new QHBoxLayout;
  auto* ctx_title = new QLabel(QStringLiteral("Context Parameters"));
  ctx_title->setStyleSheet(QStringLiteral("font-weight: bold;"));
  auto* ctx_close = new QPushButton(QStringLiteral("×"));
  ctx_close->setFixedSize(22, 22);
  ctx_hdr->addWidget(ctx_title);
  ctx_hdr->addStretch();
  ctx_hdr->addWidget(ctx_close);
  ctx_layout->addLayout(ctx_hdr);
  auto* ctx_summary = new QLabel(QStringLiteral("Products: 0 | Params: 0 | Overrides: 0"));
  ctx_summary->setWordWrap(true);
  ctx_layout->addWidget(ctx_summary);
  auto* ctx_scroll = new QScrollArea;
  ctx_scroll->setWidgetResizable(true);
  ctx_scroll->setFrameShape(QFrame::NoFrame);
  auto* ctx_container = new QWidget;
  auto* ctx_cards_layout = new QVBoxLayout(ctx_container);
  ctx_cards_layout->setContentsMargins(2, 2, 2, 2);
  ctx_cards_layout->setSpacing(8);
  ctx_cards_layout->addStretch();
  ctx_scroll->setWidget(ctx_container);
  ctx_layout->addWidget(ctx_scroll, 1);
  if (QStyle* ctx_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    ctx_panel->setStyle(ctx_fusion);
    for (QWidget* w : ctx_panel->findChildren<QWidget*>()) {
      w->setStyle(ctx_fusion);
    }
  }
  ctx_panel->setVisible(false);
  split->addWidget(ctx_panel);

  // Right-side collapsible Dataset Overlaps panel (S-98 §20.3, default collapsed, Ctrl+Shift+O)
  auto* ovl_panel = new QWidget;
  ovl_panel->setObjectName(QStringLiteral("ovl_panel"));
  ovl_panel->setFixedWidth(320);
  ovl_panel->setAutoFillBackground(true);
  ovl_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* ovl_layout = new QVBoxLayout(ovl_panel);
  ovl_layout->setContentsMargins(6, 6, 6, 6);
  ovl_layout->setSpacing(6);
  auto* ovl_header = new QHBoxLayout;
  auto* ovl_title = new QLabel(QStringLiteral("<b>Dataset Overlaps</b>"));
  auto* ovl_close = new QPushButton(QStringLiteral("×"));
  ovl_close->setFixedSize(22, 22);
  ovl_header->addWidget(ovl_title);
  ovl_header->addStretch();
  ovl_header->addWidget(ovl_close);
  ovl_layout->addLayout(ovl_header);
  auto* ovl_summary = new QLabel(QStringLiteral("Datasets: 0 | Overlaps: 0"));
  ovl_summary->setWordWrap(true);
  ovl_layout->addWidget(ovl_summary);
  auto* ovl_scroll = new QScrollArea;
  ovl_scroll->setWidgetResizable(true);
  ovl_scroll->setFrameShape(QFrame::NoFrame);
  auto* ovl_container = new QWidget;
  auto* ovl_cards_layout = new QVBoxLayout(ovl_container);
  ovl_cards_layout->setContentsMargins(2, 2, 2, 2);
  ovl_cards_layout->setSpacing(8);
  ovl_cards_layout->addStretch();
  ovl_scroll->setWidget(ovl_container);
  ovl_layout->addWidget(ovl_scroll, 1);
  if (QStyle* ovl_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    ovl_panel->setStyle(ovl_fusion);
    for (QWidget* w : ovl_panel->findChildren<QWidget*>()) {
      w->setStyle(ovl_fusion);
    }
  }
  ovl_panel->setVisible(false);
  split->addWidget(ovl_panel);

  // S-98 §6.1.2 & Appendix H Projected Data panel (opt-in, collapsed by default, Ctrl+Shift+H)
  auto* prj_panel = new QWidget;
  prj_panel->setObjectName(QStringLiteral("prj_panel"));
  prj_panel->setFixedWidth(320);
  prj_panel->setAutoFillBackground(true);
  prj_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* prj_layout = new QVBoxLayout(prj_panel);
  prj_layout->setContentsMargins(6, 6, 6, 6);
  prj_layout->setSpacing(6);
  auto* prj_header = new QHBoxLayout;
  auto* prj_title = new QLabel(QStringLiteral("<b>Projected Data</b>"));
  auto* prj_close = new QPushButton(QStringLiteral("×"));
  prj_close->setFixedSize(22, 22);
  prj_header->addWidget(prj_title);
  prj_header->addStretch();
  prj_header->addWidget(prj_close);
  prj_layout->addLayout(prj_header);
  auto* prj_summary = new QLabel(QStringLiteral("Items: 0 | Allowed: 0 | Rej: 0 | Unsupp: 0"));
  prj_summary->setWordWrap(true);
  prj_layout->addWidget(prj_summary);
  auto* prj_scroll = new QScrollArea;
  prj_scroll->setWidgetResizable(true);
  prj_scroll->setFrameShape(QFrame::NoFrame);
  auto* prj_container = new QWidget;
  auto* prj_cards_layout = new QVBoxLayout(prj_container);
  prj_cards_layout->setContentsMargins(2, 2, 2, 2);
  prj_cards_layout->setSpacing(8);
  prj_cards_layout->addStretch();
  prj_scroll->setWidget(prj_container);
  prj_layout->addWidget(prj_scroll, 1);
  if (QStyle* prj_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    prj_panel->setStyle(prj_fusion);
    for (QWidget* w : prj_panel->findChildren<QWidget*>()) {
      w->setStyle(prj_fusion);
    }
  }
  prj_panel->setVisible(false);
  split->addWidget(prj_panel);

  // S-98 §18 & §10.2 Dual-Fuel Systems panel (opt-in, collapsed by default, Ctrl+Shift+F)
  auto* df_panel = new QWidget;
  df_panel->setObjectName(QStringLiteral("df_panel"));
  df_panel->setFixedWidth(320);
  df_panel->setAutoFillBackground(true);
  df_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* df_layout = new QVBoxLayout(df_panel);
  df_layout->setContentsMargins(6, 6, 6, 6);
  df_layout->setSpacing(6);
  auto* df_header = new QHBoxLayout;
  auto* df_title = new QLabel(QStringLiteral("<b>Dual-Fuel</b>"));
  auto* df_close = new QPushButton(QStringLiteral("×"));
  df_close->setFixedSize(22, 22);
  df_header->addWidget(df_title);
  df_header->addStretch();
  df_header->addWidget(df_close);
  df_layout->addLayout(df_header);
  auto* df_summary = new QLabel(QStringLiteral("Mode: EMPTY | S-101: 0 | S-57: 0"));
  df_summary->setWordWrap(true);
  df_layout->addWidget(df_summary);
  auto* df_scroll = new QScrollArea;
  df_scroll->setWidgetResizable(true);
  df_scroll->setFrameShape(QFrame::NoFrame);
  auto* df_container = new QWidget;
  auto* df_cards_layout = new QVBoxLayout(df_container);
  df_cards_layout->setContentsMargins(2, 2, 2, 2);
  df_cards_layout->setSpacing(8);
  df_cards_layout->addStretch();
  df_scroll->setWidget(df_container);
  df_layout->addWidget(df_scroll, 1);
  if (QStyle* df_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    df_panel->setStyle(df_fusion);
    for (QWidget* w : df_panel->findChildren<QWidget*>()) {
      w->setStyle(df_fusion);
    }
  }
  df_panel->setVisible(false);
  split->addWidget(df_panel);

  // S-98 §10.2 Language & Text panel (opt-in, collapsed by default, Ctrl+Shift+N)
  auto* lang_panel = new QWidget;
  lang_panel->setObjectName(QStringLiteral("lang_panel"));
  lang_panel->setFixedWidth(320);
  lang_panel->setAutoFillBackground(true);
  lang_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* lang_layout = new QVBoxLayout(lang_panel);
  lang_layout->setContentsMargins(6, 6, 6, 6);
  lang_layout->setSpacing(6);
  auto* lang_header = new QHBoxLayout;
  auto* lang_title = new QLabel(QStringLiteral("<b>Language &amp; Text</b>"));
  auto* lang_close = new QPushButton(QStringLiteral("×"));
  lang_close->setFixedSize(22, 22);
  lang_header->addWidget(lang_title);
  lang_header->addStretch();
  lang_header->addWidget(lang_close);
  lang_layout->addLayout(lang_header);
  auto* lang_summary = new QLabel(QStringLiteral("PreferredLanguage: (none) | S-57 Nat: OFF"));
  lang_summary->setWordWrap(true);
  lang_layout->addWidget(lang_summary);
  auto* lang_scroll = new QScrollArea;
  lang_scroll->setWidgetResizable(true);
  lang_scroll->setFrameShape(QFrame::NoFrame);
  auto* lang_container = new QWidget;
  auto* lang_cards_layout = new QVBoxLayout(lang_container);
  lang_cards_layout->setContentsMargins(2, 2, 2, 2);
  lang_cards_layout->setSpacing(8);
  lang_cards_layout->addStretch();
  lang_scroll->setWidget(lang_container);
  lang_layout->addWidget(lang_scroll, 1);
  if (QStyle* lang_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    lang_panel->setStyle(lang_fusion);
    for (QWidget* w : lang_panel->findChildren<QWidget*>()) {
      w->setStyle(lang_fusion);
    }
  }
  lang_panel->setVisible(false);
  split->addWidget(lang_panel);

  // S-98 §9.1.1 / §9.2 / §12.11 Official & Priority panel (opt-in, collapsed by default, Ctrl+Shift+I)
  auto* op_panel = new QWidget;
  op_panel->setObjectName(QStringLiteral("op_panel"));
  op_panel->setFixedWidth(320);
  op_panel->setAutoFillBackground(true);
  op_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* op_layout = new QVBoxLayout(op_panel);
  op_layout->setContentsMargins(6, 6, 6, 6);
  op_layout->setSpacing(6);
  auto* op_header = new QHBoxLayout;
  auto* op_title = new QLabel(QStringLiteral("<b>Official &amp; Priority</b>"));
  auto* op_close = new QPushButton(QStringLiteral("×"));
  op_close->setFixedSize(22, 22);
  op_header->addWidget(op_title);
  op_header->addStretch();
  op_header->addWidget(op_close);
  op_layout->addLayout(op_header);
  auto* op_summary = new QLabel(QStringLiteral("Official: 0 | Non-Off: 0 | Rej: 0"));
  op_summary->setWordWrap(true);
  op_layout->addWidget(op_summary);
  auto* op_scroll = new QScrollArea;
  op_scroll->setWidgetResizable(true);
  op_scroll->setFrameShape(QFrame::NoFrame);
  auto* op_container = new QWidget;
  auto* op_cards_layout = new QVBoxLayout(op_container);
  op_cards_layout->setContentsMargins(2, 2, 2, 2);
  op_cards_layout->setSpacing(8);
  op_cards_layout->addStretch();
  op_scroll->setWidget(op_container);
  op_layout->addWidget(op_scroll, 1);
  if (QStyle* op_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    op_panel->setStyle(op_fusion);
    for (QWidget* w : op_panel->findChildren<QWidget*>()) {
      w->setStyle(op_fusion);
    }
  }
  op_panel->setVisible(false);
  split->addWidget(op_panel);

  // S-98 §12.5 Data Limits panel (opt-in, collapsed by default, Ctrl+Shift+B)
  auto* dl_panel = new QWidget;
  dl_panel->setObjectName(QStringLiteral("dl_panel"));
  dl_panel->setFixedWidth(320);
  dl_panel->setAutoFillBackground(true);
  dl_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* dl_layout = new QVBoxLayout(dl_panel);
  dl_layout->setContentsMargins(6, 6, 6, 6);
  dl_layout->setSpacing(6);
  auto* dl_header = new QHBoxLayout;
  auto* dl_title = new QLabel(QStringLiteral("<b>Data Limits</b>"));
  auto* dl_close = new QPushButton(QStringLiteral("×"));
  dl_close->setFixedSize(22, 22);
  dl_header->addWidget(dl_title);
  dl_header->addStretch();
  dl_header->addWidget(dl_close);
  dl_layout->addLayout(dl_header);
  auto* dl_summary = new QLabel(QStringLiteral("ENC: 0% | NONHODAT: 0 | Non-ENC: 0"));
  dl_summary->setWordWrap(true);
  dl_layout->addWidget(dl_summary);
  auto* dl_scroll = new QScrollArea;
  dl_scroll->setWidgetResizable(true);
  dl_scroll->setFrameShape(QFrame::NoFrame);
  auto* dl_container = new QWidget;
  auto* dl_cards_layout = new QVBoxLayout(dl_container);
  dl_cards_layout->setContentsMargins(2, 2, 2, 2);
  dl_cards_layout->setSpacing(8);
  dl_cards_layout->addStretch();
  dl_scroll->setWidget(dl_container);
  dl_layout->addWidget(dl_scroll, 1);
  if (QStyle* dl_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    dl_panel->setStyle(dl_fusion);
    for (QWidget* w : dl_panel->findChildren<QWidget*>()) {
      w->setStyle(dl_fusion);
    }
  }
  dl_panel->setVisible(false);
  split->addWidget(dl_panel);

  // S-98 §15.1 & §15.3 Pick Governance panel (opt-in, collapsed by default, Ctrl+Shift+Q)
  auto* pg_panel = new QWidget;
  pg_panel->setObjectName(QStringLiteral("pg_panel"));
  pg_panel->setFixedWidth(320);
  pg_panel->setAutoFillBackground(true);
  pg_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* pg_layout = new QVBoxLayout(pg_panel);
  pg_layout->setContentsMargins(6, 6, 6, 6);
  pg_layout->setSpacing(6);
  auto* pg_header = new QHBoxLayout;
  auto* pg_title = new QLabel(QStringLiteral("<b>Pick Governance</b>"));
  auto* pg_close = new QPushButton(QStringLiteral("×"));
  pg_close->setFixedSize(22, 22);
  pg_header->addWidget(pg_title);
  pg_header->addStretch();
  pg_header->addWidget(pg_close);
  pg_layout->addLayout(pg_header);
  auto* pg_summary = new QLabel(QStringLiteral("Visible: 0 | Excl: 0 | Merged: 0"));
  pg_summary->setWordWrap(true);
  pg_layout->addWidget(pg_summary);
  auto* pg_scroll = new QScrollArea;
  pg_scroll->setWidgetResizable(true);
  pg_scroll->setFrameShape(QFrame::NoFrame);
  auto* pg_container = new QWidget;
  auto* pg_cards_layout = new QVBoxLayout(pg_container);
  pg_cards_layout->setContentsMargins(2, 2, 2, 2);
  pg_cards_layout->setSpacing(8);
  pg_cards_layout->addStretch();
  pg_scroll->setWidget(pg_container);
  pg_layout->addWidget(pg_scroll, 1);
  if (QStyle* pg_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    pg_panel->setStyle(pg_fusion);
    for (QWidget* w : pg_panel->findChildren<QWidget*>()) {
      w->setStyle(pg_fusion);
    }
  }
  pg_panel->setVisible(false);
  split->addWidget(pg_panel);

  // S-98 Appendix D-2/D-3 WLA Route & S-101 panel (opt-in, collapsed by default, Ctrl+Shift+W)
  auto* wlar_panel = new QWidget;
  wlar_panel->setObjectName(QStringLiteral("wlar_panel"));
  wlar_panel->setFixedWidth(320);
  wlar_panel->setAutoFillBackground(true);
  wlar_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* wlar_layout = new QVBoxLayout(wlar_panel);
  wlar_layout->setContentsMargins(6, 6, 6, 6);
  wlar_layout->setSpacing(6);
  auto* wlar_header = new QHBoxLayout;
  auto* wlar_title = new QLabel(QStringLiteral("<b>WLA Route &amp; S-101</b>"));
  auto* wlar_close = new QPushButton(QStringLiteral("×"));
  wlar_close->setFixedSize(22, 22);
  wlar_header->addWidget(wlar_title);
  wlar_header->addStretch();
  wlar_header->addWidget(wlar_close);
  wlar_layout->addLayout(wlar_header);
  auto* wlar_summary = new QLabel(QStringLiteral("DEPWL: 0 | Overlap: 0 | S-101: 0"));
  wlar_summary->setWordWrap(true);
  wlar_layout->addWidget(wlar_summary);
  auto* wlar_scroll = new QScrollArea;
  wlar_scroll->setWidgetResizable(true);
  wlar_scroll->setFrameShape(QFrame::NoFrame);
  auto* wlar_container = new QWidget;
  auto* wlar_cards_layout = new QVBoxLayout(wlar_container);
  wlar_cards_layout->setContentsMargins(2, 2, 2, 2);
  wlar_cards_layout->setSpacing(8);
  wlar_cards_layout->addStretch();
  wlar_scroll->setWidget(wlar_container);
  wlar_layout->addWidget(wlar_scroll, 1);
  if (QStyle* wlar_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    wlar_panel->setStyle(wlar_fusion);
    for (QWidget* w : wlar_panel->findChildren<QWidget*>()) {
      w->setStyle(wlar_fusion);
    }
  }
  wlar_panel->setVisible(false);
  split->addWidget(wlar_panel);

  // S-98 §12.10.6-§12.10.9 Check Area Accuracy panel (opt-in, collapsed by default, Ctrl+Shift+E)
  auto* cae_panel = new QWidget;
  cae_panel->setObjectName(QStringLiteral("cae_panel"));
  cae_panel->setFixedWidth(320);
  cae_panel->setAutoFillBackground(true);
  cae_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* cae_layout = new QVBoxLayout(cae_panel);
  cae_layout->setContentsMargins(6, 6, 6, 6);
  cae_layout->setSpacing(6);
  auto* cae_header = new QHBoxLayout;
  auto* cae_title = new QLabel(QStringLiteral("<b>Check Area Accuracy</b>"));
  auto* cae_close = new QPushButton(QStringLiteral("×"));
  cae_close->setFixedSize(22, 22);
  cae_header->addWidget(cae_title);
  cae_header->addStretch();
  cae_header->addWidget(cae_close);
  cae_layout->addLayout(cae_header);
  auto* cae_summary = new QLabel(QStringLiteral("Segs: 0 | Trans: 0 | ExtOnly: 0"));
  cae_summary->setWordWrap(true);
  cae_layout->addWidget(cae_summary);
  auto* cae_scroll = new QScrollArea;
  cae_scroll->setWidgetResizable(true);
  cae_scroll->setFrameShape(QFrame::NoFrame);
  auto* cae_container = new QWidget;
  auto* cae_cards_layout = new QVBoxLayout(cae_container);
  cae_cards_layout->setContentsMargins(2, 2, 2, 2);
  cae_cards_layout->setSpacing(8);
  cae_cards_layout->addStretch();
  cae_scroll->setWidget(cae_container);
  cae_layout->addWidget(cae_scroll, 1);
  if (QStyle* cae_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    cae_panel->setStyle(cae_fusion);
    for (QWidget* w : cae_panel->findChildren<QWidget*>()) {
      w->setStyle(cae_fusion);
    }
  }
  cae_panel->setVisible(false);
  split->addWidget(cae_panel);
  auto* isse_panel = new QWidget;
  isse_panel->setObjectName(QStringLiteral("isse_panel"));
  isse_panel->setFixedWidth(320);
  isse_panel->setAutoFillBackground(true);
  isse_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* isse_layout = new QVBoxLayout(isse_panel);
  isse_layout->setContentsMargins(6, 6, 6, 6);
  isse_layout->setSpacing(6);
  auto* isse_hdr_row = new QHBoxLayout;
  auto* isse_title = new QLabel(QStringLiteral("<b>Import SSE Gate</b>"));
  auto* isse_close = new QPushButton(QStringLiteral("x"));
  isse_close->setFixedSize(22, 22);
  isse_hdr_row->addWidget(isse_title, 1);
  isse_hdr_row->addWidget(isse_close, 0);
  isse_layout->addLayout(isse_hdr_row);
  auto* isse_summary = new QLabel(QStringLiteral("No scenario loaded"));
  isse_summary->setWordWrap(true);
  isse_layout->addWidget(isse_summary);
  auto* isse_scroll = new QScrollArea;
  isse_scroll->setWidgetResizable(true);
  isse_scroll->setFrameShape(QFrame::NoFrame);
  isse_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* isse_container = new QWidget;
  auto* isse_cards_layout = new QVBoxLayout(isse_container);
  isse_cards_layout->setContentsMargins(2, 2, 2, 2);
  isse_cards_layout->setSpacing(8);
  isse_cards_layout->addStretch();
  isse_scroll->setWidget(isse_container);
  isse_layout->addWidget(isse_scroll, 1);
  if (QStyle* isse_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    isse_panel->setStyle(isse_fusion);
    for (QWidget* w : isse_panel->findChildren<QWidget*>()) {
      w->setStyle(isse_fusion);
    }
  }
  isse_panel->setVisible(false);
  split->addWidget(isse_panel);
  auto* ct_panel = new QWidget;
  ct_panel->setObjectName(QStringLiteral("ct_panel"));
  ct_panel->setFixedWidth(320);
  ct_panel->setAutoFillBackground(true);
  ct_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* ct_layout = new QVBoxLayout(ct_panel);
  ct_layout->setContentsMargins(6, 6, 6, 6);
  ct_layout->setSpacing(6);
  auto* ct_hdr_row = new QHBoxLayout;
  auto* ct_title = new QLabel(QStringLiteral("<b>Colour Tolerance</b>"));
  auto* ct_close = new QPushButton(QStringLiteral("x"));
  ct_close->setFixedSize(22, 22);
  ct_hdr_row->addWidget(ct_title, 1);
  ct_hdr_row->addWidget(ct_close, 0);
  ct_layout->addLayout(ct_hdr_row);
  auto* ct_summary = new QLabel(QStringLiteral("No scenario loaded"));
  ct_summary->setWordWrap(true);
  ct_layout->addWidget(ct_summary);
  auto* ct_scroll = new QScrollArea;
  ct_scroll->setWidgetResizable(true);
  ct_scroll->setFrameShape(QFrame::NoFrame);
  ct_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* ct_container = new QWidget;
  auto* ct_cards_layout = new QVBoxLayout(ct_container);
  ct_cards_layout->setContentsMargins(2, 2, 2, 2);
  ct_cards_layout->setSpacing(8);
  ct_cards_layout->addStretch();
  ct_scroll->setWidget(ct_container);
  ct_layout->addWidget(ct_scroll, 1);
  if (QStyle* ct_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    ct_panel->setStyle(ct_fusion);
    for (QWidget* w : ct_panel->findChildren<QWidget*>()) {
      w->setStyle(ct_fusion);
    }
  }
  ct_panel->setVisible(false);
  split->addWidget(ct_panel);
  auto* pd_panel = new QWidget;
  pd_panel->setObjectName(QStringLiteral("pd_panel"));
  pd_panel->setFixedWidth(320);
  pd_panel->setAutoFillBackground(true);
  pd_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* pd_layout = new QVBoxLayout(pd_panel);
  pd_layout->setContentsMargins(6, 6, 6, 6);
  pd_layout->setSpacing(6);
  auto* pd_hdr_row = new QHBoxLayout;
  auto* pd_title = new QLabel(QStringLiteral("<b>Physical Display</b>"));
  auto* pd_close = new QPushButton(QStringLiteral("x"));
  pd_close->setFixedSize(22, 22);
  pd_hdr_row->addWidget(pd_title, 1);
  pd_hdr_row->addWidget(pd_close, 0);
  pd_layout->addLayout(pd_hdr_row);
  auto* pd_summary = new QLabel(QStringLiteral("No scenario loaded"));
  pd_summary->setWordWrap(true);
  pd_layout->addWidget(pd_summary);
  auto* pd_scroll = new QScrollArea;
  pd_scroll->setWidgetResizable(true);
  pd_scroll->setFrameShape(QFrame::NoFrame);
  pd_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* pd_container = new QWidget;
  auto* pd_cards_layout = new QVBoxLayout(pd_container);
  pd_cards_layout->setContentsMargins(2, 2, 2, 2);
  pd_cards_layout->setSpacing(8);
  pd_cards_layout->addStretch();
  pd_scroll->setWidget(pd_container);
  pd_layout->addWidget(pd_scroll, 1);
  if (QStyle* pd_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    pd_panel->setStyle(pd_fusion);
    for (QWidget* w : pd_panel->findChildren<QWidget*>()) {
      w->setStyle(pd_fusion);
    }
  }
  pd_panel->setVisible(false);
  split->addWidget(pd_panel);
  auto* mu_panel = new QWidget;
  mu_panel->setObjectName(QStringLiteral("mu_panel"));
  mu_panel->setFixedWidth(320);
  mu_panel->setAutoFillBackground(true);
  mu_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* mu_layout = new QVBoxLayout(mu_panel);
  mu_layout->setContentsMargins(6, 6, 6, 6);
  mu_layout->setSpacing(6);
  auto* mu_hdr_row = new QHBoxLayout;
  auto* mu_title = new QLabel(QStringLiteral("<b>Manual Updates</b>"));
  auto* mu_close = new QPushButton(QStringLiteral("x"));
  mu_close->setFixedSize(22, 22);
  mu_hdr_row->addWidget(mu_title, 1);
  mu_hdr_row->addWidget(mu_close, 0);
  mu_layout->addLayout(mu_hdr_row);
  auto* mu_summary = new QLabel(QStringLiteral("No scenario loaded"));
  mu_summary->setWordWrap(true);
  mu_layout->addWidget(mu_summary);
  auto* mu_scroll = new QScrollArea;
  mu_scroll->setWidgetResizable(true);
  mu_scroll->setFrameShape(QFrame::NoFrame);
  mu_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* mu_container = new QWidget;
  auto* mu_cards_layout = new QVBoxLayout(mu_container);
  mu_cards_layout->setContentsMargins(2, 2, 2, 2);
  mu_cards_layout->setSpacing(8);
  mu_cards_layout->addStretch();
  mu_scroll->setWidget(mu_container);
  mu_layout->addWidget(mu_scroll, 1);
  if (QStyle* mu_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    mu_panel->setStyle(mu_fusion);
    for (QWidget* w : mu_panel->findChildren<QWidget*>()) {
      w->setStyle(mu_fusion);
    }
  }
  mu_panel->setVisible(false);
  split->addWidget(mu_panel);
  auto* dc_panel = new QWidget;
  dc_panel->setObjectName(QStringLiteral("dc_panel"));
  dc_panel->setFixedWidth(320);
  dc_panel->setAutoFillBackground(true);
  dc_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* dc_layout = new QVBoxLayout(dc_panel);
  dc_layout->setContentsMargins(6, 6, 6, 6);
  dc_layout->setSpacing(6);
  auto* dc_hdr_row = new QHBoxLayout;
  auto* dc_title = new QLabel(QStringLiteral("<b>Display Controls</b>"));
  auto* dc_close = new QPushButton(QStringLiteral("x"));
  dc_close->setFixedSize(22, 22);
  dc_hdr_row->addWidget(dc_title, 1);
  dc_hdr_row->addWidget(dc_close, 0);
  dc_layout->addLayout(dc_hdr_row);
  auto* dc_summary = new QLabel(QStringLiteral("No scenario loaded"));
  dc_summary->setWordWrap(true);
  dc_layout->addWidget(dc_summary);
  auto* dc_scroll = new QScrollArea;
  dc_scroll->setWidgetResizable(true);
  dc_scroll->setFrameShape(QFrame::NoFrame);
  dc_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* dc_container = new QWidget;
  auto* dc_cards_layout = new QVBoxLayout(dc_container);
  dc_cards_layout->setContentsMargins(2, 2, 2, 2);
  dc_cards_layout->setSpacing(8);
  dc_cards_layout->addStretch();
  dc_scroll->setWidget(dc_container);
  dc_layout->addWidget(dc_scroll, 1);
  if (QStyle* dc_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    dc_panel->setStyle(dc_fusion);
    for (QWidget* w : dc_panel->findChildren<QWidget*>()) {
      w->setStyle(dc_fusion);
    }
  }
  dc_panel->setVisible(false);
  split->addWidget(dc_panel);
  auto* du_panel = new QWidget;
  du_panel->setObjectName(QStringLiteral("du_panel"));
  du_panel->setFixedWidth(320);
  du_panel->setAutoFillBackground(true);
  du_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* du_layout = new QVBoxLayout(du_panel);
  du_layout->setContentsMargins(6, 6, 6, 6);
  du_layout->setSpacing(6);
  auto* du_hdr_row = new QHBoxLayout;
  auto* du_title = new QLabel(QStringLiteral("<b>Dataset Updating</b>"));
  auto* du_close = new QPushButton(QStringLiteral("x"));
  du_close->setFixedSize(22, 22);
  du_hdr_row->addWidget(du_title, 1);
  du_hdr_row->addWidget(du_close, 0);
  du_layout->addLayout(du_hdr_row);
  auto* du_summary = new QLabel(QStringLiteral("No scenario loaded"));
  du_summary->setWordWrap(true);
  du_layout->addWidget(du_summary);
  auto* du_scroll = new QScrollArea;
  du_scroll->setWidgetResizable(true);
  du_scroll->setFrameShape(QFrame::NoFrame);
  du_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* du_container = new QWidget;
  auto* du_cards_layout = new QVBoxLayout(du_container);
  du_cards_layout->setContentsMargins(2, 2, 2, 2);
  du_cards_layout->setSpacing(8);
  du_cards_layout->addStretch();
  du_scroll->setWidget(du_container);
  du_layout->addWidget(du_scroll, 1);
  if (QStyle* du_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    du_panel->setStyle(du_fusion);
    for (QWidget* w : du_panel->findChildren<QWidget*>()) {
      w->setStyle(du_fusion);
    }
  }
  du_panel->setVisible(false);
  split->addWidget(du_panel);
  auto* ic_panel = new QWidget;
  ic_panel->setObjectName(QStringLiteral("ic_panel"));
  ic_panel->setFixedWidth(320);
  ic_panel->setAutoFillBackground(true);
  ic_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* ic_layout = new QVBoxLayout(ic_panel);
  ic_layout->setContentsMargins(6, 6, 6, 6);
  ic_layout->setSpacing(6);
  auto* ic_hdr_row = new QHBoxLayout;
  auto* ic_title = new QLabel(QStringLiteral("<b>Interoperability</b>"));
  auto* ic_close = new QPushButton(QStringLiteral("x"));
  ic_close->setFixedSize(22, 22);
  ic_hdr_row->addWidget(ic_title, 1);
  ic_hdr_row->addWidget(ic_close, 0);
  ic_layout->addLayout(ic_hdr_row);
  auto* ic_summary = new QLabel(QStringLiteral("No scenario loaded"));
  ic_summary->setWordWrap(true);
  ic_layout->addWidget(ic_summary);
  auto* ic_scroll = new QScrollArea;
  ic_scroll->setWidgetResizable(true);
  ic_scroll->setFrameShape(QFrame::NoFrame);
  ic_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* ic_container = new QWidget;
  auto* ic_cards_layout = new QVBoxLayout(ic_container);
  ic_cards_layout->setContentsMargins(2, 2, 2, 2);
  ic_cards_layout->setSpacing(8);
  ic_cards_layout->addStretch();
  ic_scroll->setWidget(ic_container);
  ic_layout->addWidget(ic_scroll, 1);
  if (QStyle* ic_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    ic_panel->setStyle(ic_fusion);
    for (QWidget* w : ic_panel->findChildren<QWidget*>()) {
      w->setStyle(ic_fusion);
    }
  }
  ic_panel->setVisible(false);
  split->addWidget(ic_panel);
  auto* lp_panel = new QWidget;
  lp_panel->setObjectName(QStringLiteral("lp_panel"));
  lp_panel->setFixedWidth(320);
  lp_panel->setAutoFillBackground(true);
  lp_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* lp_layout = new QVBoxLayout(lp_panel);
  lp_layout->setContentsMargins(6, 6, 6, 6);
  lp_layout->setSpacing(6);
  auto* lp_hdr_row = new QHBoxLayout;
  auto* lp_title = new QLabel(QStringLiteral("<b>Language Packs</b>"));
  auto* lp_close = new QPushButton(QStringLiteral("x"));
  lp_close->setFixedSize(22, 22);
  lp_hdr_row->addWidget(lp_title, 1);
  lp_hdr_row->addWidget(lp_close, 0);
  lp_layout->addLayout(lp_hdr_row);
  auto* lp_summary = new QLabel(QStringLiteral("No scenario loaded"));
  lp_summary->setWordWrap(true);
  lp_layout->addWidget(lp_summary);
  auto* lp_scroll = new QScrollArea;
  lp_scroll->setWidgetResizable(true);
  lp_scroll->setFrameShape(QFrame::NoFrame);
  lp_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* lp_container = new QWidget;
  auto* lp_cards_layout = new QVBoxLayout(lp_container);
  lp_cards_layout->setContentsMargins(2, 2, 2, 2);
  lp_cards_layout->setSpacing(8);
  lp_cards_layout->addStretch();
  lp_scroll->setWidget(lp_container);
  lp_layout->addWidget(lp_scroll, 1);
  if (QStyle* lp_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    lp_panel->setStyle(lp_fusion);
    for (QWidget* w : lp_panel->findChildren<QWidget*>()) {
      w->setStyle(lp_fusion);
    }
  }
  lp_panel->setVisible(false);
  split->addWidget(lp_panel);
  auto* odx_panel = new QWidget;
  odx_panel->setObjectName(QStringLiteral("odx_panel"));
  odx_panel->setFixedWidth(320);
  odx_panel->setAutoFillBackground(true);
  odx_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* odx_layout = new QVBoxLayout(odx_panel);
  odx_layout->setContentsMargins(6, 6, 6, 6);
  odx_layout->setSpacing(6);
  auto* odx_hdr_row = new QHBoxLayout;
  auto* odx_title = new QLabel(QStringLiteral("<b>Online Data Exchange</b>"));
  auto* odx_close = new QPushButton(QStringLiteral("x"));
  odx_close->setFixedSize(22, 22);
  odx_hdr_row->addWidget(odx_title, 1);
  odx_hdr_row->addWidget(odx_close, 0);
  odx_layout->addLayout(odx_hdr_row);
  auto* odx_summary = new QLabel(QStringLiteral("No scenario loaded"));
  odx_summary->setWordWrap(true);
  odx_layout->addWidget(odx_summary);
  auto* odx_scroll = new QScrollArea;
  odx_scroll->setWidgetResizable(true);
  odx_scroll->setFrameShape(QFrame::NoFrame);
  odx_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* odx_container = new QWidget;
  auto* odx_cards_layout = new QVBoxLayout(odx_container);
  odx_cards_layout->setContentsMargins(2, 2, 2, 2);
  odx_cards_layout->setSpacing(8);
  odx_cards_layout->addStretch();
  odx_scroll->setWidget(odx_container);
  odx_layout->addWidget(odx_scroll, 1);
  if (QStyle* odx_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    odx_panel->setStyle(odx_fusion);
    for (QWidget* w : odx_panel->findChildren<QWidget*>()) {
      w->setStyle(odx_fusion);
    }
  }
  odx_panel->setVisible(false);
  split->addWidget(odx_panel);
  auto* dq_panel = new QWidget;
  dq_panel->setObjectName(QStringLiteral("dq_panel"));
  dq_panel->setFixedWidth(320);
  dq_panel->setAutoFillBackground(true);
  dq_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* dq_layout = new QVBoxLayout(dq_panel);
  dq_layout->setContentsMargins(6, 6, 6, 6);
  dq_layout->setSpacing(6);
  auto* dq_hdr_row = new QHBoxLayout;
  auto* dq_title = new QLabel(QStringLiteral("<b>Data Quality Metadata</b>"));
  auto* dq_close = new QPushButton(QStringLiteral("x"));
  dq_close->setFixedSize(22, 22);
  dq_hdr_row->addWidget(dq_title, 1);
  dq_hdr_row->addWidget(dq_close, 0);
  dq_layout->addLayout(dq_hdr_row);
  auto* dq_summary = new QLabel(QStringLiteral("No scenario loaded"));
  dq_summary->setWordWrap(true);
  dq_layout->addWidget(dq_summary);
  auto* dq_scroll = new QScrollArea;
  dq_scroll->setWidgetResizable(true);
  dq_scroll->setFrameShape(QFrame::NoFrame);
  dq_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* dq_container = new QWidget;
  auto* dq_cards_layout = new QVBoxLayout(dq_container);
  dq_cards_layout->setContentsMargins(2, 2, 2, 2);
  dq_cards_layout->setSpacing(8);
  dq_cards_layout->addStretch();
  dq_scroll->setWidget(dq_container);
  dq_layout->addWidget(dq_scroll, 1);
  if (QStyle* dq_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    dq_panel->setStyle(dq_fusion);
    for (QWidget* w : dq_panel->findChildren<QWidget*>()) {
      w->setStyle(dq_fusion);
    }
  }
  dq_panel->setVisible(false);
  split->addWidget(dq_panel);
  auto* crs_panel = new QWidget;
  crs_panel->setObjectName(QStringLiteral("crs_panel"));
  crs_panel->setFixedWidth(320);
  crs_panel->setAutoFillBackground(true);
  crs_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* crs_layout = new QVBoxLayout(crs_panel);
  crs_layout->setContentsMargins(6, 6, 6, 6);
  crs_layout->setSpacing(6);
  auto* crs_hdr_row = new QHBoxLayout;
  auto* crs_title = new QLabel(QStringLiteral("<b>Coordinate Reference Systems</b>"));
  auto* crs_close = new QPushButton(QStringLiteral("x"));
  crs_close->setFixedSize(22, 22);
  crs_hdr_row->addWidget(crs_title, 1);
  crs_hdr_row->addWidget(crs_close, 0);
  crs_layout->addLayout(crs_hdr_row);
  auto* crs_summary = new QLabel(QStringLiteral("No scenario loaded"));
  crs_summary->setWordWrap(true);
  crs_layout->addWidget(crs_summary);
  auto* crs_scroll = new QScrollArea;
  crs_scroll->setWidgetResizable(true);
  crs_scroll->setFrameShape(QFrame::NoFrame);
  crs_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* crs_container = new QWidget;
  auto* crs_cards_layout = new QVBoxLayout(crs_container);
  crs_cards_layout->setContentsMargins(2, 2, 2, 2);
  crs_cards_layout->setSpacing(8);
  crs_cards_layout->addStretch();
  crs_scroll->setWidget(crs_container);
  crs_layout->addWidget(crs_scroll, 1);
  if (QStyle* crs_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    crs_panel->setStyle(crs_fusion);
    for (QWidget* w : crs_panel->findChildren<QWidget*>()) {
      w->setStyle(crs_fusion);
    }
  }
  crs_panel->setVisible(false);
  split->addWidget(crs_panel);
  auto* permit_panel = new QWidget;
  permit_panel->setObjectName(QStringLiteral("permit_panel"));
  permit_panel->setFixedWidth(320);
  permit_panel->setAutoFillBackground(true);
  permit_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* permit_layout = new QVBoxLayout(permit_panel);
  permit_layout->setContentsMargins(6, 6, 6, 6);
  permit_layout->setSpacing(6);
  auto* permit_hdr_row = new QHBoxLayout;
  auto* permit_title = new QLabel(QStringLiteral("<b>Data Protection &amp; Permits</b>"));
  auto* permit_close = new QPushButton(QStringLiteral("x"));
  permit_close->setFixedSize(22, 22);
  permit_hdr_row->addWidget(permit_title, 1);
  permit_hdr_row->addWidget(permit_close, 0);
  permit_layout->addLayout(permit_hdr_row);
  auto* permit_summary = new QLabel(QStringLiteral("No scenario loaded"));
  permit_summary->setWordWrap(true);
  permit_layout->addWidget(permit_summary);
  auto* permit_scroll = new QScrollArea;
  permit_scroll->setWidgetResizable(true);
  permit_scroll->setFrameShape(QFrame::NoFrame);
  permit_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* permit_container = new QWidget;
  auto* permit_cards_layout = new QVBoxLayout(permit_container);
  permit_cards_layout->setContentsMargins(2, 2, 2, 2);
  permit_cards_layout->setSpacing(8);
  permit_cards_layout->addStretch();
  permit_scroll->setWidget(permit_container);
  permit_layout->addWidget(permit_scroll, 1);
  if (QStyle* permit_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    permit_panel->setStyle(permit_fusion);
    for (QWidget* w : permit_panel->findChildren<QWidget*>()) {
      w->setStyle(permit_fusion);
    }
  }
  permit_panel->setVisible(false);
  split->addWidget(permit_panel);
  auto* gml_panel = new QWidget;
  gml_panel->setObjectName(QStringLiteral("gml_panel"));
  gml_panel->setFixedWidth(320);
  gml_panel->setAutoFillBackground(true);
  gml_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* gml_layout = new QVBoxLayout(gml_panel);
  gml_layout->setContentsMargins(6, 6, 6, 6);
  gml_layout->setSpacing(6);
  auto* gml_hdr_row = new QHBoxLayout;
  auto* gml_title = new QLabel(QStringLiteral("<b>GML Dataset (Part 10b)</b>"));
  auto* gml_close = new QPushButton(QStringLiteral("x"));
  gml_close->setFixedSize(22, 22);
  gml_hdr_row->addWidget(gml_title, 1);
  gml_hdr_row->addWidget(gml_close, 0);
  gml_layout->addLayout(gml_hdr_row);
  auto* gml_summary = new QLabel(QStringLiteral("No GML dataset loaded"));
  gml_summary->setWordWrap(true);
  gml_layout->addWidget(gml_summary);
  auto* gml_scroll = new QScrollArea;
  gml_scroll->setWidgetResizable(true);
  gml_scroll->setFrameShape(QFrame::NoFrame);
  gml_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* gml_container = new QWidget;
  auto* gml_cards_layout = new QVBoxLayout(gml_container);
  gml_cards_layout->setContentsMargins(2, 2, 2, 2);
  gml_cards_layout->setSpacing(8);
  gml_cards_layout->addStretch();
  gml_scroll->setWidget(gml_container);
  gml_layout->addWidget(gml_scroll, 1);
  if (QStyle* gml_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    gml_panel->setStyle(gml_fusion);
    for (QWidget* w : gml_panel->findChildren<QWidget*>()) {
      w->setStyle(gml_fusion);
    }
  }
  gml_panel->setVisible(false);
  split->addWidget(gml_panel);
  auto* im_panel = new QWidget;
  im_panel->setObjectName(QStringLiteral("im_panel"));
  im_panel->setFixedWidth(320);
  im_panel->setAutoFillBackground(true);
  im_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* im_layout = new QVBoxLayout(im_panel);
  im_layout->setContentsMargins(6, 6, 6, 6);
  im_layout->setSpacing(6);
  auto* im_hdr_row = new QHBoxLayout;
  auto* im_title = new QLabel(QStringLiteral("<b>Imagery &amp; Gridded Metadata (Part 4b)</b>"));
  auto* im_close = new QPushButton(QStringLiteral("x"));
  im_close->setFixedSize(22, 22);
  im_hdr_row->addWidget(im_title, 1);
  im_hdr_row->addWidget(im_close, 0);
  im_layout->addLayout(im_hdr_row);
  auto* im_summary = new QLabel(QStringLiteral("No Part 4b metadata loaded"));
  im_summary->setWordWrap(true);
  im_layout->addWidget(im_summary);
  auto* im_scroll = new QScrollArea;
  im_scroll->setWidgetResizable(true);
  im_scroll->setFrameShape(QFrame::NoFrame);
  im_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* im_container = new QWidget;
  auto* im_cards_layout = new QVBoxLayout(im_container);
  im_cards_layout->setContentsMargins(2, 2, 2, 2);
  im_cards_layout->setSpacing(8);
  im_cards_layout->addStretch();
  im_scroll->setWidget(im_container);
  im_layout->addWidget(im_scroll, 1);
  if (QStyle* im_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    im_panel->setStyle(im_fusion);
    for (QWidget* w : im_panel->findChildren<QWidget*>()) {
      w->setStyle(im_fusion);
    }
  }
  im_panel->setVisible(false);
  split->addWidget(im_panel);
  auto* cm_panel = new QWidget;
  cm_panel->setObjectName(QStringLiteral("cm_panel"));
  cm_panel->setFixedWidth(320);
  cm_panel->setAutoFillBackground(true);
  cm_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* cm_layout = new QVBoxLayout(cm_panel);
  cm_layout->setContentsMargins(6, 6, 6, 6);
  cm_layout->setSpacing(6);
  auto* cm_hdr_row = new QHBoxLayout;
  auto* cm_title = new QLabel(QStringLiteral("<b>S-100 Core Metadata (Part 4a)</b>"));
  auto* cm_close = new QPushButton(QStringLiteral("x"));
  cm_close->setFixedSize(22, 22);
  cm_hdr_row->addWidget(cm_title, 1);
  cm_hdr_row->addWidget(cm_close, 0);
  cm_layout->addLayout(cm_hdr_row);
  auto* cm_summary = new QLabel(QStringLiteral("No Part 4a metadata loaded"));
  cm_summary->setWordWrap(true);
  cm_layout->addWidget(cm_summary);
  auto* cm_scroll = new QScrollArea;
  cm_scroll->setWidgetResizable(true);
  cm_scroll->setFrameShape(QFrame::NoFrame);
  cm_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* cm_container = new QWidget;
  auto* cm_cards_layout = new QVBoxLayout(cm_container);
  cm_cards_layout->setContentsMargins(2, 2, 2, 2);
  cm_cards_layout->setSpacing(8);
  cm_cards_layout->addStretch();
  cm_scroll->setWidget(cm_container);
  cm_layout->addWidget(cm_scroll, 1);
  if (QStyle* cm_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    cm_panel->setStyle(cm_fusion);
    for (QWidget* w : cm_panel->findChildren<QWidget*>()) {
      w->setStyle(cm_fusion);
    }
  }
  cm_panel->setVisible(false);
  split->addWidget(cm_panel);
  auto* sp_panel = new QWidget;
  sp_panel->setObjectName(QStringLiteral("sp_panel"));
  sp_panel->setFixedWidth(320);
  sp_panel->setAutoFillBackground(true);
  sp_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* sp_layout = new QVBoxLayout(sp_panel);
  sp_layout->setContentsMargins(6, 6, 6, 6);
  sp_layout->setSpacing(6);
  auto* sp_hdr_row = new QHBoxLayout;
  auto* sp_title = new QLabel(QStringLiteral("<b>Spatial Schema (Part 7)</b>"));
  auto* sp_close = new QPushButton(QStringLiteral("x"));
  sp_close->setFixedSize(22, 22);
  sp_hdr_row->addWidget(sp_title, 1);
  sp_hdr_row->addWidget(sp_close, 0);
  sp_layout->addLayout(sp_hdr_row);
  auto* sp_summary = new QLabel(QStringLiteral("No Part 7 spatial schema loaded"));
  sp_summary->setWordWrap(true);
  sp_layout->addWidget(sp_summary);
  auto* sp_scroll = new QScrollArea;
  sp_scroll->setWidgetResizable(true);
  sp_scroll->setFrameShape(QFrame::NoFrame);
  sp_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* sp_container = new QWidget;
  auto* sp_cards_layout = new QVBoxLayout(sp_container);
  sp_cards_layout->setContentsMargins(2, 2, 2, 2);
  sp_cards_layout->setSpacing(8);
  sp_cards_layout->addStretch();
  sp_scroll->setWidget(sp_container);
  sp_layout->addWidget(sp_scroll, 1);
  if (QStyle* sp_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    sp_panel->setStyle(sp_fusion);
    for (QWidget* w : sp_panel->findChildren<QWidget*>()) {
      w->setStyle(sp_fusion);
    }
  }
  sp_panel->setVisible(false);
  split->addWidget(sp_panel);
  auto* gfm_panel = new QWidget;
  gfm_panel->setObjectName(QStringLiteral("gfm_panel"));
  gfm_panel->setFixedWidth(320);
  gfm_panel->setAutoFillBackground(true);
  gfm_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* gfm_layout = new QVBoxLayout(gfm_panel);
  gfm_layout->setContentsMargins(6, 6, 6, 6);
  gfm_layout->setSpacing(6);
  auto* gfm_hdr_row = new QHBoxLayout;
  auto* gfm_title = new QLabel(QStringLiteral("<b>General Feature Model (Part 3)</b>"));
  auto* gfm_close = new QPushButton(QStringLiteral("x"));
  gfm_close->setFixedSize(22, 22);
  gfm_hdr_row->addWidget(gfm_title, 1);
  gfm_hdr_row->addWidget(gfm_close, 0);
  gfm_layout->addLayout(gfm_hdr_row);
  auto* gfm_summary = new QLabel(QStringLiteral("No Part 3 GFM schema loaded"));
  gfm_summary->setWordWrap(true);
  gfm_layout->addWidget(gfm_summary);
  auto* gfm_scroll = new QScrollArea;
  gfm_scroll->setWidgetResizable(true);
  gfm_scroll->setFrameShape(QFrame::NoFrame);
  gfm_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* gfm_container = new QWidget;
  auto* gfm_cards_layout = new QVBoxLayout(gfm_container);
  gfm_cards_layout->setContentsMargins(2, 2, 2, 2);
  gfm_cards_layout->setSpacing(8);
  gfm_cards_layout->addStretch();
  gfm_scroll->setWidget(gfm_container);
  gfm_layout->addWidget(gfm_scroll, 1);
  if (QStyle* gfm_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    gfm_panel->setStyle(gfm_fusion);
    for (QWidget* w : gfm_panel->findChildren<QWidget*>()) {
      w->setStyle(gfm_fusion);
    }
  }
  gfm_panel->setVisible(false);
  split->addWidget(gfm_panel);
  auto* igd_panel = new QWidget;
  igd_panel->setObjectName(QStringLiteral("igd_panel"));
  igd_panel->setFixedWidth(320);
  igd_panel->setAutoFillBackground(true);
  igd_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* igd_layout = new QVBoxLayout(igd_panel);
  igd_layout->setContentsMargins(6, 6, 6, 6);
  igd_layout->setSpacing(6);
  auto* igd_hdr_row = new QHBoxLayout;
  auto* igd_title = new QLabel(QStringLiteral("<b>Imagery &amp; Gridded Data (Part 8)</b>"));
  auto* igd_close = new QPushButton(QStringLiteral("x"));
  igd_close->setFixedSize(22, 22);
  igd_hdr_row->addWidget(igd_title, 1);
  igd_hdr_row->addWidget(igd_close, 0);
  igd_layout->addLayout(igd_hdr_row);
  auto* igd_summary = new QLabel(QStringLiteral("No Part 8 imagery/gridded data loaded"));
  igd_summary->setWordWrap(true);
  igd_layout->addWidget(igd_summary);
  auto* igd_scroll = new QScrollArea;
  igd_scroll->setWidgetResizable(true);
  igd_scroll->setFrameShape(QFrame::NoFrame);
  igd_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* igd_container = new QWidget;
  auto* igd_cards_layout = new QVBoxLayout(igd_container);
  igd_cards_layout->setContentsMargins(2, 2, 2, 2);
  igd_cards_layout->setSpacing(8);
  igd_cards_layout->addStretch();
  igd_scroll->setWidget(igd_container);
  igd_layout->addWidget(igd_scroll, 1);
  if (QStyle* igd_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    igd_panel->setStyle(igd_fusion);
    for (QWidget* w : igd_panel->findChildren<QWidget*>()) {
      w->setStyle(igd_fusion);
    }
  }
  igd_panel->setVisible(false);
  split->addWidget(igd_panel);
  auto* csl_panel = new QWidget;
  csl_panel->setObjectName(QStringLiteral("csl_panel"));
  csl_panel->setFixedWidth(320);
  csl_panel->setAutoFillBackground(true);
  csl_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* csl_layout = new QVBoxLayout(csl_panel);
  csl_layout->setContentsMargins(6, 6, 6, 6);
  csl_layout->setSpacing(6);
  auto* csl_hdr_row = new QHBoxLayout;
  auto* csl_title = new QLabel(QStringLiteral("<b>Conceptual Schema (Part 1)</b>"));
  auto* csl_close = new QPushButton(QStringLiteral("x"));
  csl_close->setFixedSize(22, 22);
  csl_hdr_row->addWidget(csl_title, 1);
  csl_hdr_row->addWidget(csl_close, 0);
  csl_layout->addLayout(csl_hdr_row);
  auto* csl_summary = new QLabel(QStringLiteral("No Part 1 conceptual schema loaded"));
  csl_summary->setWordWrap(true);
  csl_layout->addWidget(csl_summary);
  auto* csl_scroll = new QScrollArea;
  csl_scroll->setWidgetResizable(true);
  csl_scroll->setFrameShape(QFrame::NoFrame);
  csl_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* csl_container = new QWidget;
  auto* csl_cards_layout = new QVBoxLayout(csl_container);
  csl_cards_layout->setContentsMargins(2, 2, 2, 2);
  csl_cards_layout->setSpacing(8);
  csl_cards_layout->addStretch();
  csl_scroll->setWidget(csl_container);
  csl_layout->addWidget(csl_scroll, 1);
  if (QStyle* csl_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    csl_panel->setStyle(csl_fusion);
    for (QWidget* w : csl_panel->findChildren<QWidget*>()) {
      w->setStyle(csl_fusion);
    }
  }
  csl_panel->setVisible(false);
  split->addWidget(csl_panel);
  auto* ps_panel = new QWidget;
  ps_panel->setObjectName(QStringLiteral("ps_panel"));
  ps_panel->setFixedWidth(320);
  ps_panel->setAutoFillBackground(true);
  ps_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* ps_layout = new QVBoxLayout(ps_panel);
  ps_layout->setContentsMargins(6, 6, 6, 6);
  ps_layout->setSpacing(6);
  auto* ps_hdr_row = new QHBoxLayout;
  auto* ps_title = new QLabel(QStringLiteral("<b>Product Specifications (Part 11)</b>"));
  auto* ps_close = new QPushButton(QStringLiteral("x"));
  ps_close->setFixedSize(22, 22);
  ps_hdr_row->addWidget(ps_title, 1);
  ps_hdr_row->addWidget(ps_close, 0);
  ps_layout->addLayout(ps_hdr_row);
  auto* ps_summary = new QLabel(QStringLiteral("No Part 11 product specification loaded"));
  ps_summary->setWordWrap(true);
  ps_layout->addWidget(ps_summary);
  auto* ps_scroll = new QScrollArea;
  ps_scroll->setWidgetResizable(true);
  ps_scroll->setFrameShape(QFrame::NoFrame);
  ps_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* ps_container = new QWidget;
  auto* ps_cards_layout = new QVBoxLayout(ps_container);
  ps_cards_layout->setContentsMargins(2, 2, 2, 2);
  ps_cards_layout->setSpacing(8);
  ps_cards_layout->addStretch();
  ps_scroll->setWidget(ps_container);
  ps_layout->addWidget(ps_scroll, 1);
  if (QStyle* ps_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    ps_panel->setStyle(ps_fusion);
    for (QWidget* w : ps_panel->findChildren<QWidget*>()) {
      w->setStyle(ps_fusion);
    }
  }
  ps_panel->setVisible(false);
  split->addWidget(ps_panel);
  auto* re_panel = new QWidget;
  re_panel->setObjectName(QStringLiteral("re_panel"));
  re_panel->setFixedWidth(320);
  re_panel->setAutoFillBackground(true);
  re_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* re_layout = new QVBoxLayout(re_panel);
  re_layout->setContentsMargins(6, 6, 6, 6);
  re_layout->setSpacing(6);
  auto* re_hdr_row = new QHBoxLayout;
  auto* re_title = new QLabel(QStringLiteral("<b>Register Management (Part 2)</b>"));
  auto* re_close = new QPushButton(QStringLiteral("x"));
  re_close->setFixedSize(22, 22);
  re_hdr_row->addWidget(re_title, 1);
  re_hdr_row->addWidget(re_close, 0);
  re_layout->addLayout(re_hdr_row);
  auto* re_summary = new QLabel(QStringLiteral("No Part 2 register loaded"));
  re_summary->setWordWrap(true);
  re_layout->addWidget(re_summary);
  auto* re_scroll = new QScrollArea;
  re_scroll->setWidgetResizable(true);
  re_scroll->setFrameShape(QFrame::NoFrame);
  re_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* re_container = new QWidget;
  auto* re_cards_layout = new QVBoxLayout(re_container);
  re_cards_layout->setContentsMargins(2, 2, 2, 2);
  re_cards_layout->setSpacing(8);
  re_cards_layout->addStretch();
  re_scroll->setWidget(re_container);
  re_layout->addWidget(re_scroll, 1);
  if (QStyle* re_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    re_panel->setStyle(re_fusion);
    for (QWidget* w : re_panel->findChildren<QWidget*>()) {
      w->setStyle(re_fusion);
    }
  }
  re_panel->setVisible(false);
  split->addWidget(re_panel);
  auto* cd_panel = new QWidget;
  cd_panel->setObjectName(QStringLiteral("cd_panel"));
  cd_panel->setFixedWidth(320);
  cd_panel->setAutoFillBackground(true);
  cd_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* cd_layout = new QVBoxLayout(cd_panel);
  cd_layout->setContentsMargins(6, 6, 6, 6);
  cd_layout->setSpacing(6);
  auto* cd_hdr_row = new QHBoxLayout;
  auto* cd_title = new QLabel(QStringLiteral("<b>Concept &amp; Data Dictionary (Part 2a)</b>"));
  auto* cd_close = new QPushButton(QStringLiteral("x"));
  cd_close->setFixedSize(22, 22);
  cd_hdr_row->addWidget(cd_title, 1);
  cd_hdr_row->addWidget(cd_close, 0);
  cd_layout->addLayout(cd_hdr_row);
  auto* cd_summary = new QLabel(QStringLiteral("No Part 2a dictionary loaded"));
  cd_summary->setWordWrap(true);
  cd_layout->addWidget(cd_summary);
  auto* cd_scroll = new QScrollArea;
  cd_scroll->setWidgetResizable(true);
  cd_scroll->setFrameShape(QFrame::NoFrame);
  cd_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* cd_container = new QWidget;
  auto* cd_cards_layout = new QVBoxLayout(cd_container);
  cd_cards_layout->setContentsMargins(2, 2, 2, 2);
  cd_cards_layout->setSpacing(8);
  cd_cards_layout->addStretch();
  cd_scroll->setWidget(cd_container);
  cd_layout->addWidget(cd_scroll, 1);
  if (QStyle* cd_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    cd_panel->setStyle(cd_fusion);
    for (QWidget* w : cd_panel->findChildren<QWidget*>()) {
      w->setStyle(cd_fusion);
    }
  }
  cd_panel->setVisible(false);
  split->addWidget(cd_panel);
  auto* pr_panel = new QWidget;
  pr_panel->setObjectName(QStringLiteral("pr_panel"));
  pr_panel->setFixedWidth(320);
  pr_panel->setAutoFillBackground(true);
  pr_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* pr_layout = new QVBoxLayout(pr_panel);
  pr_layout->setContentsMargins(6, 6, 6, 6);
  pr_layout->setSpacing(6);
  auto* pr_hdr_row = new QHBoxLayout;
  auto* pr_title = new QLabel(QStringLiteral("<b>Portrayal Register (Part 2b)</b>"));
  auto* pr_close = new QPushButton(QStringLiteral("x"));
  pr_close->setFixedSize(22, 22);
  pr_hdr_row->addWidget(pr_title, 1);
  pr_hdr_row->addWidget(pr_close, 0);
  pr_layout->addLayout(pr_hdr_row);
  auto* pr_summary = new QLabel(QStringLiteral("No Part 2b portrayal register loaded"));
  pr_summary->setWordWrap(true);
  pr_layout->addWidget(pr_summary);
  auto* pr_scroll = new QScrollArea;
  pr_scroll->setWidgetResizable(true);
  pr_scroll->setFrameShape(QFrame::NoFrame);
  pr_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* pr_container = new QWidget;
  auto* pr_cards_layout = new QVBoxLayout(pr_container);
  pr_cards_layout->setContentsMargins(2, 2, 2, 2);
  pr_cards_layout->setSpacing(8);
  pr_cards_layout->addStretch();
  pr_scroll->setWidget(pr_container);
  pr_layout->addWidget(pr_scroll, 1);
  if (QStyle* pr_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    pr_panel->setStyle(pr_fusion);
    for (QWidget* w : pr_panel->findChildren<QWidget*>()) {
      w->setStyle(pr_fusion);
    }
  }
  pr_panel->setVisible(false);
  split->addWidget(pr_panel);
  auto* mp_panel = new QWidget;
  mp_panel->setObjectName(QStringLiteral("mp_panel"));
  mp_panel->setFixedWidth(320);
  mp_panel->setAutoFillBackground(true);
  mp_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* mp_layout = new QVBoxLayout(mp_panel);
  mp_layout->setContentsMargins(6, 6, 6, 6);
  mp_layout->setSpacing(6);
  auto* mp_hdr_row = new QHBoxLayout;
  auto* mp_title = new QLabel(QStringLiteral("<b>Maintenance Procedures (Part 12)</b>"));
  auto* mp_close = new QPushButton(QStringLiteral("x"));
  mp_close->setFixedSize(22, 22);
  mp_hdr_row->addWidget(mp_title, 1);
  mp_hdr_row->addWidget(mp_close, 0);
  mp_layout->addLayout(mp_hdr_row);
  auto* mp_summary = new QLabel(QStringLiteral("No Part 12 maintenance release loaded"));
  mp_summary->setWordWrap(true);
  mp_layout->addWidget(mp_summary);
  auto* mp_scroll = new QScrollArea;
  mp_scroll->setWidgetResizable(true);
  mp_scroll->setFrameShape(QFrame::NoFrame);
  mp_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* mp_container = new QWidget;
  auto* mp_cards_layout = new QVBoxLayout(mp_container);
  mp_cards_layout->setContentsMargins(2, 2, 2, 2);
  mp_cards_layout->setSpacing(8);
  mp_cards_layout->addStretch();
  mp_scroll->setWidget(mp_container);
  mp_layout->addWidget(mp_scroll, 1);
  if (QStyle* mp_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    mp_panel->setStyle(mp_fusion);
    for (QWidget* w : mp_panel->findChildren<QWidget*>()) {
      w->setStyle(mp_fusion);
    }
  }
  mp_panel->setVisible(false);
  split->addWidget(mp_panel);
  auto* hp_panel = new QWidget;
  hp_panel->setObjectName(QStringLiteral("hp_panel"));
  hp_panel->setFixedWidth(320);
  hp_panel->setAutoFillBackground(true);
  hp_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* hp_layout = new QVBoxLayout(hp_panel);
  hp_layout->setContentsMargins(6, 6, 6, 6);
  hp_layout->setSpacing(6);
  auto* hp_hdr_row = new QHBoxLayout;
  auto* hp_title = new QLabel(QStringLiteral("<b>Harmonised Portrayal (Part 16a)</b>"));
  auto* hp_close = new QPushButton(QStringLiteral("x"));
  hp_close->setFixedSize(22, 22);
  hp_hdr_row->addWidget(hp_title, 1);
  hp_hdr_row->addWidget(hp_close, 0);
  hp_layout->addLayout(hp_hdr_row);
  auto* hp_summary = new QLabel(QStringLiteral("No Part 16a profile loaded"));
  hp_summary->setWordWrap(true);
  hp_layout->addWidget(hp_summary);
  auto* hp_scroll = new QScrollArea;
  hp_scroll->setWidgetResizable(true);
  hp_scroll->setFrameShape(QFrame::NoFrame);
  hp_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* hp_container = new QWidget;
  auto* hp_cards_layout = new QVBoxLayout(hp_container);
  hp_cards_layout->setContentsMargins(2, 2, 2, 2);
  hp_cards_layout->setSpacing(8);
  hp_cards_layout->addStretch();
  hp_scroll->setWidget(hp_container);
  hp_layout->addWidget(hp_scroll, 1);
  if (QStyle* hp_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    hp_panel->setStyle(hp_fusion);
    for (QWidget* w : hp_panel->findChildren<QWidget*>()) {
      w->setStyle(hp_fusion);
    }
  }
  hp_panel->setVisible(false);
  split->addWidget(hp_panel);
  auto* ga_panel = new QWidget;
  ga_panel->setObjectName(QStringLiteral("ga_panel"));
  ga_panel->setFixedWidth(320);
  ga_panel->setAutoFillBackground(true);
  ga_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* ga_layout = new QVBoxLayout(ga_panel);
  ga_layout->setContentsMargins(6, 6, 6, 6);
  ga_layout->setSpacing(6);
  auto* ga_hdr_row = new QHBoxLayout;
  auto* ga_title = new QLabel(QStringLiteral("<b>Geodetic Accuracy (S-164 §4.6)</b>"));
  auto* ga_close = new QPushButton(QStringLiteral("x"));
  ga_close->setFixedSize(22, 22);
  ga_hdr_row->addWidget(ga_title, 1);
  ga_hdr_row->addWidget(ga_close, 0);
  ga_layout->addLayout(ga_hdr_row);
  auto* ga_summary = new QLabel(QStringLiteral("No S-164 accuracy suite loaded"));
  ga_summary->setWordWrap(true);
  ga_layout->addWidget(ga_summary);
  auto* ga_scroll = new QScrollArea;
  ga_scroll->setWidgetResizable(true);
  ga_scroll->setFrameShape(QFrame::NoFrame);
  ga_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* ga_container = new QWidget;
  auto* ga_cards_layout = new QVBoxLayout(ga_container);
  ga_cards_layout->setContentsMargins(2, 2, 2, 2);
  ga_cards_layout->setSpacing(8);
  ga_cards_layout->addStretch();
  ga_scroll->setWidget(ga_container);
  ga_layout->addWidget(ga_scroll, 1);
  if (QStyle* ga_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    ga_panel->setStyle(ga_fusion);
    for (QWidget* w : ga_panel->findChildren<QWidget*>()) {
      w->setStyle(ga_fusion);
    }
  }
  ga_panel->setVisible(false);
  split->addWidget(ga_panel);

  auto* if_panel = new QWidget;
  if_panel->setObjectName(QStringLiteral("if_panel"));
  if_panel->setFixedWidth(320);
  if_panel->setAutoFillBackground(true);
  if_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* if_layout = new QVBoxLayout(if_panel);
  if_layout->setContentsMargins(6, 6, 6, 6);
  if_layout->setSpacing(4);
  auto* if_hdr = new QHBoxLayout;
  auto* if_title = new QLabel(QStringLiteral("Invalid Features (S-164 §3.2)"));
  if_title->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 11px;"));
  auto* if_close = new QPushButton(QStringLiteral("x"));
  if_close->setFixedSize(20, 20);
  if_hdr->addWidget(if_title);
  if_hdr->addStretch(1);
  if_hdr->addWidget(if_close);
  if_layout->addLayout(if_hdr);
  auto* if_summary = new QLabel(QStringLiteral("Verdict: -"));
  if_summary->setWordWrap(true);
  if_summary->setStyleSheet(QStringLiteral("font-size: 10px;"));
  if_layout->addWidget(if_summary);
  auto* if_scroll = new QScrollArea;
  if_scroll->setWidgetResizable(true);
  if_scroll->setFrameShape(QFrame::NoFrame);
  auto* if_container = new QWidget;
  auto* if_cards_layout = new QVBoxLayout(if_container);
  if_cards_layout->setContentsMargins(0, 0, 0, 0);
  if_cards_layout->setSpacing(6);
  if_scroll->setWidget(if_container);
  if_layout->addWidget(if_scroll, 1);
  if (QStyle* if_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    if_panel->setStyle(if_fusion);
    for (QWidget* w : if_panel->findChildren<QWidget*>()) {
      w->setStyle(if_fusion);
    }
  }
  if_panel->setVisible(false);
  split->addWidget(if_panel);

  auto* ls_panel = new QWidget;
  ls_panel->setObjectName(QStringLiteral("ls_panel"));
  ls_panel->setFixedWidth(320);
  ls_panel->setAutoFillBackground(true);
  ls_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* ls_layout = new QVBoxLayout(ls_panel);
  ls_layout->setContentsMargins(6, 6, 6, 6);
  ls_layout->setSpacing(4);
  auto* ls_hdr = new QHBoxLayout;
  auto* ls_title = new QLabel(QStringLiteral("Largest-Scale Hazards (S-164 §5.2/§5.4)"));
  ls_title->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 11px;"));
  auto* ls_close = new QPushButton(QStringLiteral("x"));
  ls_close->setFixedSize(20, 20);
  ls_hdr->addWidget(ls_title);
  ls_hdr->addStretch(1);
  ls_hdr->addWidget(ls_close);
  ls_layout->addLayout(ls_hdr);
  auto* ls_summary = new QLabel(QStringLiteral("Verdict: -"));
  ls_summary->setWordWrap(true);
  ls_summary->setStyleSheet(QStringLiteral("font-size: 10px;"));
  ls_layout->addWidget(ls_summary);
  auto* ls_scroll = new QScrollArea;
  ls_scroll->setWidgetResizable(true);
  ls_scroll->setFrameShape(QFrame::NoFrame);
  auto* ls_container = new QWidget;
  auto* ls_cards_layout = new QVBoxLayout(ls_container);
  ls_cards_layout->setContentsMargins(0, 0, 0, 0);
  ls_cards_layout->setSpacing(6);
  ls_scroll->setWidget(ls_container);
  ls_layout->addWidget(ls_scroll, 1);
  if (QStyle* ls_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    ls_panel->setStyle(ls_fusion);
    for (QWidget* w : ls_panel->findChildren<QWidget*>()) {
      w->setStyle(ls_fusion);
    }
  }
  ls_panel->setVisible(false);
  split->addWidget(ls_panel);

  auto* pl_panel = new QWidget;
  pl_panel->setObjectName(QStringLiteral("pl_panel"));
  pl_panel->setFixedWidth(320);
  pl_panel->setAutoFillBackground(true);
  pl_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* pl_layout = new QVBoxLayout(pl_panel);
  pl_layout->setContentsMargins(6, 6, 6, 6);
  pl_layout->setSpacing(4);
  auto* pl_hdr = new QHBoxLayout;
  auto* pl_title = new QLabel(QStringLiteral("Polar Regions (S-164 §3.11)"));
  pl_title->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 11px;"));
  auto* pl_close = new QPushButton(QStringLiteral("x"));
  pl_close->setFixedSize(20, 20);
  pl_hdr->addWidget(pl_title);
  pl_hdr->addStretch(1);
  pl_hdr->addWidget(pl_close);
  pl_layout->addLayout(pl_hdr);
  auto* pl_summary = new QLabel(QStringLiteral("Verdict: -"));
  pl_summary->setWordWrap(true);
  pl_summary->setStyleSheet(QStringLiteral("font-size: 10px;"));
  pl_layout->addWidget(pl_summary);
  auto* pl_scroll = new QScrollArea;
  pl_scroll->setWidgetResizable(true);
  pl_scroll->setFrameShape(QFrame::NoFrame);
  auto* pl_container = new QWidget;
  auto* pl_cards_layout = new QVBoxLayout(pl_container);
  pl_cards_layout->setContentsMargins(0, 0, 0, 0);
  pl_cards_layout->setSpacing(6);
  pl_scroll->setWidget(pl_container);
  pl_layout->addWidget(pl_scroll, 1);
  if (QStyle* pl_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    pl_panel->setStyle(pl_fusion);
    for (QWidget* w : pl_panel->findChildren<QWidget*>()) {
      w->setStyle(pl_fusion);
    }
  }
  pl_panel->setVisible(false);
  split->addWidget(pl_panel);

  auto* sc_panel = new QWidget;
  sc_panel->setObjectName(QStringLiteral("sc_panel"));
  sc_panel->setFixedWidth(320);
  sc_panel->setAutoFillBackground(true);
  sc_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* sc_layout = new QVBoxLayout(sc_panel);
  sc_layout->setContentsMargins(6, 6, 6, 6);
  sc_layout->setSpacing(4);
  auto* sc_hdr = new QHBoxLayout;
  auto* sc_title = new QLabel(QStringLiteral("Special Conditions (S-164 §6.1–§6.4)"));
  sc_title->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 11px;"));
  auto* sc_close = new QPushButton(QStringLiteral("x"));
  sc_close->setFixedSize(20, 20);
  sc_hdr->addWidget(sc_title);
  sc_hdr->addStretch(1);
  sc_hdr->addWidget(sc_close);
  sc_layout->addLayout(sc_hdr);
  auto* sc_summary = new QLabel(QStringLiteral("Verdict: -"));
  sc_summary->setWordWrap(true);
  sc_summary->setStyleSheet(QStringLiteral("font-size: 10px;"));
  sc_layout->addWidget(sc_summary);
  auto* sc_scroll = new QScrollArea;
  sc_scroll->setWidgetResizable(true);
  sc_scroll->setFrameShape(QFrame::NoFrame);
  auto* sc_container = new QWidget;
  auto* sc_cards_layout = new QVBoxLayout(sc_container);
  sc_cards_layout->setContentsMargins(0, 0, 0, 0);
  sc_cards_layout->setSpacing(6);
  sc_scroll->setWidget(sc_container);
  sc_layout->addWidget(sc_scroll, 1);
  if (QStyle* sc_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    sc_panel->setStyle(sc_fusion);
    for (QWidget* w : sc_panel->findChildren<QWidget*>()) {
      w->setStyle(sc_fusion);
    }
  }
  sc_panel->setVisible(false);
  split->addWidget(sc_panel);

  auto* scd_panel = new QWidget;
  scd_panel->setObjectName(QStringLiteral("scd_panel"));
  scd_panel->setFixedWidth(320);
  scd_panel->setAutoFillBackground(true);
  scd_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* scd_layout = new QVBoxLayout(scd_panel);
  scd_layout->setContentsMargins(6, 6, 6, 6);
  scd_layout->setSpacing(4);
  auto* scd_hdr = new QHBoxLayout;
  auto* scd_title = new QLabel(QStringLiteral("Safety Contour Detection (S-164 §7.1–§7.3)"));
  scd_title->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
  auto* scd_close = new QPushButton(QStringLiteral("x"));
  scd_close->setFixedSize(20, 20);
  scd_hdr->addWidget(scd_title);
  scd_hdr->addStretch(1);
  scd_hdr->addWidget(scd_close);
  scd_layout->addLayout(scd_hdr);
  auto* scd_summary = new QLabel(QStringLiteral("Verdict: -"));
  scd_summary->setWordWrap(true);
  scd_summary->setStyleSheet(QStringLiteral("font-size: 10px;"));
  scd_layout->addWidget(scd_summary);
  auto* scd_scroll = new QScrollArea;
  scd_scroll->setWidgetResizable(true);
  scd_scroll->setFrameShape(QFrame::NoFrame);
  auto* scd_container = new QWidget;
  auto* scd_cards_layout = new QVBoxLayout(scd_container);
  scd_cards_layout->setContentsMargins(0, 0, 0, 0);
  scd_cards_layout->setSpacing(6);
  scd_scroll->setWidget(scd_container);
  scd_layout->addWidget(scd_scroll, 1);
  if (QStyle* scd_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    scd_panel->setStyle(scd_fusion);
    for (QWidget* w : scd_panel->findChildren<QWidget*>()) {
      w->setStyle(scd_fusion);
    }
  }
  scd_panel->setVisible(false);
  split->addWidget(scd_panel);

  auto* dft_panel = new QWidget;
  dft_panel->setObjectName(QStringLiteral("dft_panel"));
  dft_panel->setFixedWidth(320);
  dft_panel->setAutoFillBackground(true);
  dft_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* dft_layout = new QVBoxLayout(dft_panel);
  dft_layout->setContentsMargins(6, 6, 6, 6);
  dft_layout->setSpacing(4);
  auto* dft_hdr = new QHBoxLayout;
  auto* dft_title = new QLabel(QStringLiteral("Dual-Fuel Testing (S-164 §9.3 / §9.6–§9.8)"));
  dft_title->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
  auto* dft_close = new QPushButton(QStringLiteral("x"));
  dft_close->setFixedSize(20, 20);
  dft_hdr->addWidget(dft_title);
  dft_hdr->addStretch(1);
  dft_hdr->addWidget(dft_close);
  dft_layout->addLayout(dft_hdr);
  auto* dft_summary = new QLabel(QStringLiteral("Verdict: -"));
  dft_summary->setWordWrap(true);
  dft_summary->setStyleSheet(QStringLiteral("font-size: 10px;"));
  dft_layout->addWidget(dft_summary);
  auto* dft_scroll = new QScrollArea;
  dft_scroll->setWidgetResizable(true);
  dft_scroll->setFrameShape(QFrame::NoFrame);
  auto* dft_container = new QWidget;
  auto* dft_cards_layout = new QVBoxLayout(dft_container);
  dft_cards_layout->setContentsMargins(0, 0, 0, 0);
  dft_cards_layout->setSpacing(6);
  dft_scroll->setWidget(dft_container);
  dft_layout->addWidget(dft_scroll, 1);
  if (QStyle* dft_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    dft_panel->setStyle(dft_fusion);
    for (QWidget* w : dft_panel->findChildren<QWidget*>()) {
      w->setStyle(dft_fusion);
    }
  }
  dft_panel->setVisible(false);
  split->addWidget(dft_panel);

  auto* scw_panel = new QWidget;
  scw_panel->setObjectName(QStringLiteral("scw_panel"));
  scw_panel->setFixedWidth(320);
  scw_panel->setAutoFillBackground(true);
  scw_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* scw_layout = new QVBoxLayout(scw_panel);
  scw_layout->setContentsMargins(6, 6, 6, 6);
  scw_layout->setSpacing(4);
  auto* scw_hdr = new QHBoxLayout;
  auto* scw_title = new QLabel(QStringLiteral("Safety Contour WLA (S-164 §7.2.1)"));
  scw_title->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
  auto* scw_close = new QPushButton(QStringLiteral("x"));
  scw_close->setFixedSize(20, 20);
  scw_hdr->addWidget(scw_title);
  scw_hdr->addStretch(1);
  scw_hdr->addWidget(scw_close);
  scw_layout->addLayout(scw_hdr);
  auto* scw_summary = new QLabel(QStringLiteral("Verdict: -"));
  scw_summary->setWordWrap(true);
  scw_summary->setStyleSheet(QStringLiteral("font-size: 10px;"));
  scw_layout->addWidget(scw_summary);
  auto* scw_scroll = new QScrollArea;
  scw_scroll->setWidgetResizable(true);
  scw_scroll->setFrameShape(QFrame::NoFrame);
  scw_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  scw_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* scw_container = new QWidget;
  auto* scw_cards_layout = new QVBoxLayout(scw_container);
  scw_cards_layout->setContentsMargins(0, 0, 0, 0);
  scw_cards_layout->setSpacing(6);
  scw_scroll->setWidget(scw_container);
  scw_layout->addWidget(scw_scroll, 1);
  if (QStyle* scw_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    scw_panel->setStyle(scw_fusion);
    for (QWidget* w : scw_panel->findChildren<QWidget*>()) {
      w->setStyle(scw_fusion);
    }
  }
  scw_panel->setVisible(false);
  split->addWidget(scw_panel);

  auto* ms_panel = new QWidget;
  ms_panel->setObjectName(QStringLiteral("ms_panel"));
  ms_panel->setFixedWidth(320);
  ms_panel->setAutoFillBackground(true);
  ms_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* ms_layout = new QVBoxLayout(ms_panel);
  ms_layout->setContentsMargins(6, 6, 6, 6);
  ms_layout->setSpacing(4);
  auto* ms_hdr = new QHBoxLayout;
  auto* ms_title = new QLabel(QStringLiteral("Mariner Selections (S-164 §3.3.1–§3.3.2)"));
  ms_title->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
  auto* ms_close = new QPushButton(QStringLiteral("x"));
  ms_close->setFixedSize(20, 20);
  ms_hdr->addWidget(ms_title);
  ms_hdr->addStretch(1);
  ms_hdr->addWidget(ms_close);
  ms_layout->addLayout(ms_hdr);
  auto* ms_summary = new QLabel(QStringLiteral("Verdict: -"));
  ms_summary->setWordWrap(true);
  ms_summary->setStyleSheet(QStringLiteral("font-size: 10px;"));
  ms_layout->addWidget(ms_summary);
  auto* ms_scroll = new QScrollArea;
  ms_scroll->setWidgetResizable(true);
  ms_scroll->setFrameShape(QFrame::NoFrame);
  ms_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  ms_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* ms_container = new QWidget;
  auto* ms_cards_layout = new QVBoxLayout(ms_container);
  ms_cards_layout->setContentsMargins(0, 0, 0, 0);
  ms_cards_layout->setSpacing(6);
  ms_scroll->setWidget(ms_container);
  ms_layout->addWidget(ms_scroll, 1);
  if (QStyle* ms_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    ms_panel->setStyle(ms_fusion);
    for (QWidget* w : ms_panel->findChildren<QWidget*>()) {
      w->setStyle(ms_fusion);
    }
  }
  ms_panel->setVisible(false);
  split->addWidget(ms_panel);

  auto* sd_panel = new QWidget;
  sd_panel->setObjectName(QStringLiteral("sd_panel"));
  sd_panel->setFixedWidth(320);
  sd_panel->setAutoFillBackground(true);
  sd_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* sd_layout = new QVBoxLayout(sd_panel);
  sd_layout->setContentsMargins(6, 6, 6, 6);
  sd_layout->setSpacing(4);
  auto* sd_hdr = new QHBoxLayout;
  auto* sd_title = new QLabel(QStringLiteral("Safety Contour Display (S-164 §3.3.4)"));
  sd_title->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
  auto* sd_close = new QPushButton(QStringLiteral("x"));
  sd_close->setFixedSize(20, 20);
  sd_hdr->addWidget(sd_title);
  sd_hdr->addStretch(1);
  sd_hdr->addWidget(sd_close);
  sd_layout->addLayout(sd_hdr);
  auto* sd_summary = new QLabel(QStringLiteral("Verdict: -"));
  sd_summary->setWordWrap(true);
  sd_summary->setStyleSheet(QStringLiteral("font-size: 10px;"));
  sd_layout->addWidget(sd_summary);
  auto* sd_scroll = new QScrollArea;
  sd_scroll->setWidgetResizable(true);
  sd_scroll->setFrameShape(QFrame::NoFrame);
  sd_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  sd_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* sd_container = new QWidget;
  auto* sd_cards_layout = new QVBoxLayout(sd_container);
  sd_cards_layout->setContentsMargins(0, 0, 0, 0);
  sd_cards_layout->setSpacing(6);
  sd_scroll->setWidget(sd_container);
  sd_layout->addWidget(sd_scroll, 1);
  if (QStyle* sd_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    sd_panel->setStyle(sd_fusion);
    for (QWidget* w : sd_panel->findChildren<QWidget*>()) {
      w->setStyle(sd_fusion);
    }
  }
  sd_panel->setVisible(false);
  split->addWidget(sd_panel);

  auto* sdl_panel = new QWidget;
  sdl_panel->setObjectName(QStringLiteral("sdl_panel"));
  sdl_panel->setFixedWidth(320);
  sdl_panel->setAutoFillBackground(true);
  sdl_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* sdl_layout = new QVBoxLayout(sdl_panel);
  sdl_layout->setContentsMargins(6, 6, 6, 6);
  sdl_layout->setSpacing(4);
  auto* sdl_hdr = new QHBoxLayout;
  auto* sdl_title = new QLabel(QStringLiteral("Safety Depth & Labels (S-164 §3.4.2–§3.4.4)"));
  sdl_title->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
  auto* sdl_close = new QPushButton(QStringLiteral("x"));
  sdl_close->setFixedSize(20, 20);
  sdl_hdr->addWidget(sdl_title);
  sdl_hdr->addStretch(1);
  sdl_hdr->addWidget(sdl_close);
  sdl_layout->addLayout(sdl_hdr);
  auto* sdl_summary = new QLabel(QStringLiteral("Verdict: -"));
  sdl_summary->setWordWrap(true);
  sdl_summary->setStyleSheet(QStringLiteral("font-size: 10px;"));
  sdl_layout->addWidget(sdl_summary);
  auto* sdl_scroll = new QScrollArea;
  sdl_scroll->setWidgetResizable(true);
  sdl_scroll->setFrameShape(QFrame::NoFrame);
  sdl_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  sdl_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* sdl_container = new QWidget;
  auto* sdl_cards_layout = new QVBoxLayout(sdl_container);
  sdl_cards_layout->setContentsMargins(0, 0, 0, 0);
  sdl_cards_layout->setSpacing(6);
  sdl_scroll->setWidget(sdl_container);
  sdl_layout->addWidget(sdl_scroll, 1);
  if (QStyle* sdl_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    sdl_panel->setStyle(sdl_fusion);
    for (QWidget* w : sdl_panel->findChildren<QWidget*>()) {
      w->setStyle(sdl_fusion);
    }
  }
  sdl_panel->setVisible(false);
  split->addWidget(sdl_panel);

  auto* snp_panel = new QWidget;
  snp_panel->setObjectName(QStringLiteral("snp_panel"));
  snp_panel->setFixedWidth(320);
  snp_panel->setAutoFillBackground(true);
  snp_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* snp_layout = new QVBoxLayout(snp_panel);
  snp_layout->setContentsMargins(6, 6, 6, 6);
  snp_layout->setSpacing(4);
  auto* snp_hdr = new QHBoxLayout;
  auto* snp_title = new QLabel(QStringLiteral("Scale & Nav Purpose (S-164 §3.9)"));
  snp_title->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
  auto* snp_close = new QPushButton(QStringLiteral("x"));
  snp_close->setFixedSize(20, 20);
  snp_hdr->addWidget(snp_title);
  snp_hdr->addStretch(1);
  snp_hdr->addWidget(snp_close);
  snp_layout->addLayout(snp_hdr);
  auto* snp_summary = new QLabel(QStringLiteral("Verdict: -"));
  snp_summary->setWordWrap(true);
  snp_summary->setStyleSheet(QStringLiteral("font-size: 10px;"));
  snp_layout->addWidget(snp_summary);
  auto* snp_scroll = new QScrollArea;
  snp_scroll->setWidgetResizable(true);
  snp_scroll->setFrameShape(QFrame::NoFrame);
  snp_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  snp_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* snp_container = new QWidget;
  auto* snp_cards_layout = new QVBoxLayout(snp_container);
  snp_cards_layout->setContentsMargins(0, 0, 0, 0);
  snp_cards_layout->setSpacing(6);
  snp_scroll->setWidget(snp_container);
  snp_layout->addWidget(snp_scroll, 1);
  if (QStyle* snp_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    snp_panel->setStyle(snp_fusion);
    for (QWidget* w : snp_panel->findChildren<QWidget*>()) {
      w->setStyle(snp_fusion);
    }
  }
  snp_panel->setVisible(false);
  split->addWidget(snp_panel);

  auto* wdo_panel = new QWidget;
  wdo_panel->setObjectName(QStringLiteral("wdo_panel"));
  wdo_panel->setFixedWidth(320);
  wdo_panel->setAutoFillBackground(true);
  wdo_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* wdo_layout = new QVBoxLayout(wdo_panel);
  wdo_layout->setContentsMargins(6, 6, 6, 6);
  wdo_layout->setSpacing(4);
  auto* wdo_hdr = new QHBoxLayout;
  auto* wdo_title = new QLabel(QStringLiteral("WLA Display & Operation (S-164 §3.10)"));
  wdo_title->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
  auto* wdo_close = new QPushButton(QStringLiteral("x"));
  wdo_close->setFixedSize(20, 20);
  wdo_hdr->addWidget(wdo_title);
  wdo_hdr->addStretch(1);
  wdo_hdr->addWidget(wdo_close);
  wdo_layout->addLayout(wdo_hdr);
  auto* wdo_summary = new QLabel(QStringLiteral("Verdict: -"));
  wdo_summary->setWordWrap(true);
  wdo_summary->setStyleSheet(QStringLiteral("font-size: 10px;"));
  wdo_layout->addWidget(wdo_summary);
  auto* wdo_scroll = new QScrollArea;
  wdo_scroll->setWidgetResizable(true);
  wdo_scroll->setFrameShape(QFrame::NoFrame);
  wdo_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  wdo_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* wdo_container = new QWidget;
  auto* wdo_cards_layout = new QVBoxLayout(wdo_container);
  wdo_cards_layout->setContentsMargins(0, 0, 0, 0);
  wdo_cards_layout->setSpacing(6);
  wdo_scroll->setWidget(wdo_container);
  wdo_layout->addWidget(wdo_scroll, 1);
  if (QStyle* wdo_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    wdo_panel->setStyle(wdo_fusion);
    for (QWidget* w : wdo_panel->findChildren<QWidget*>()) {
      w->setStyle(wdo_fusion);
    }
  }
  wdo_panel->setVisible(false);
  split->addWidget(wdo_panel);

  auto* mob_panel = new QWidget;
  mob_panel->setObjectName(QStringLiteral("mob_panel"));
  mob_panel->setFixedWidth(320);
  mob_panel->setAutoFillBackground(true);
  mob_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* mob_layout = new QVBoxLayout(mob_panel);
  mob_layout->setContentsMargins(6, 6, 6, 6);
  mob_layout->setSpacing(4);
  auto* mob_hdr = new QHBoxLayout;
  auto* mob_title = new QLabel(QStringLiteral("Mode, Orientation & Bars (S-164 §4.1–§4.3)"));
  mob_title->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
  auto* mob_close = new QPushButton(QStringLiteral("x"));
  mob_close->setFixedSize(20, 20);
  mob_hdr->addWidget(mob_title);
  mob_hdr->addStretch(1);
  mob_hdr->addWidget(mob_close);
  mob_layout->addLayout(mob_hdr);
  auto* mob_summary = new QLabel(QStringLiteral("Verdict: -"));
  mob_summary->setWordWrap(true);
  mob_summary->setStyleSheet(QStringLiteral("font-size: 10px;"));
  mob_layout->addWidget(mob_summary);
  auto* mob_scroll = new QScrollArea;
  mob_scroll->setWidgetResizable(true);
  mob_scroll->setFrameShape(QFrame::NoFrame);
  mob_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  mob_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* mob_container = new QWidget;
  auto* mob_cards_layout = new QVBoxLayout(mob_container);
  mob_cards_layout->setContentsMargins(0, 0, 0, 0);
  mob_cards_layout->setSpacing(6);
  mob_scroll->setWidget(mob_container);
  mob_layout->addWidget(mob_scroll, 1);
  if (QStyle* mob_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    mob_panel->setStyle(mob_fusion);
    for (QWidget* w : mob_panel->findChildren<QWidget*>()) {
      w->setStyle(mob_fusion);
    }
  }
  mob_panel->setVisible(false);
  split->addWidget(mob_panel);

  auto* srl_panel = new QWidget;
  srl_panel->setObjectName(QStringLiteral("srl_panel"));
  srl_panel->setFixedWidth(320);
  srl_panel->setAutoFillBackground(true);
  srl_panel->setAttribute(Qt::WA_StyledBackground, true);
  auto* srl_layout = new QVBoxLayout(srl_panel);
  srl_layout->setContentsMargins(6, 6, 6, 6);
  srl_layout->setSpacing(4);
  auto* srl_hdr = new QHBoxLayout;
  auto* srl_title = new QLabel(QStringLiteral("Symbols, Redraw & Legend (S-164 §4.7–§4.8)"));
  srl_title->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
  auto* srl_close = new QPushButton(QStringLiteral("x"));
  srl_close->setFixedSize(20, 20);
  srl_hdr->addWidget(srl_title);
  srl_hdr->addStretch(1);
  srl_hdr->addWidget(srl_close);
  srl_layout->addLayout(srl_hdr);
  auto* srl_summary = new QLabel(QStringLiteral("Verdict: -"));
  srl_summary->setWordWrap(true);
  srl_summary->setStyleSheet(QStringLiteral("font-size: 10px;"));
  srl_layout->addWidget(srl_summary);
  auto* srl_scroll = new QScrollArea;
  srl_scroll->setWidgetResizable(true);
  srl_scroll->setFrameShape(QFrame::NoFrame);
  srl_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  srl_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* srl_container = new QWidget;
  auto* srl_cards_layout = new QVBoxLayout(srl_container);
  srl_cards_layout->setContentsMargins(0, 0, 0, 0);
  srl_cards_layout->setSpacing(6);
  srl_scroll->setWidget(srl_container);
  srl_layout->addWidget(srl_scroll, 1);
  if (QStyle* srl_fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
    srl_panel->setStyle(srl_fusion);
    for (QWidget* w : srl_panel->findChildren<QWidget*>()) {
      w->setStyle(srl_fusion);
    }
  }
  srl_panel->setVisible(false);
  split->addWidget(srl_panel);
  split->addWidget(usr_panel);
  split->addWidget(legend_panel);
  split->addWidget(navwarn_panel);
  split->addWidget(pick_panel);
  split->setStretchFactor(1, 1);

  auto refresh_legend_panel = [map, legend_text]() {
    legend_text->setPlainText(QString::fromStdString(map->formatEcdisLegendText()));
  };
  QObject::connect(legend_close, &QPushButton::clicked, legend_panel,
                   [legend_panel]() { legend_panel->setVisible(false); });
  QObject::connect(legend_expand_btn, &QPushButton::clicked, legend_panel,
                   [map, legend_expand_btn, refresh_legend_panel]() {
                     const bool next = !map->legendExpanded();
                     map->setLegendExpanded(next);
                     legend_expand_btn->setText(next ? QStringLiteral("Compact") : QStringLiteral("Expand"));
                     refresh_legend_panel();
                   });
  auto* legend_shortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_L), &win);
  QObject::connect(legend_shortcut, &QShortcut::activated, legend_panel,
                   [legend_panel, refresh_legend_panel]() {
                     const bool show = !legend_panel->isVisible();
                     if (show) refresh_legend_panel();
                     legend_panel->setVisible(show);
                   });

  auto current_usr_type = std::make_shared<s100::UpdateReportType>(cli_usr_type);
  auto build_usr_text = [map, current_usr_type, loaded_s128_refs, cli_usr_report_date,
                         cli_usr_check_completeness, cli_usr_completeness_product,
                         cli_usr_vessel_name, cli_usr_vessel_id]() -> std::string {
    s100::UpdateStatusReportInput in;
    in.report_type = *current_usr_type;
    in.vessel_name = cli_usr_vessel_name;
    in.vessel_id = cli_usr_vessel_id;
    in.report_date = cli_usr_report_date.valid() ? cli_usr_report_date : map->referenceDate();
    if (const auto* db = map->sysdb()) {
      in.series = db->index();
    }
    in.catalogue_refs = loaded_s128_refs;
    in.check_completeness = cli_usr_check_completeness;
    in.completeness_product = cli_usr_completeness_product;
    const auto rep = s100::build_update_status_report(in);
    return s100::format_update_status_report_text(rep);
  };
  auto refresh_usr_panel = [usr_text, build_usr_text]() {
    usr_text->setPlainText(QString::fromStdString(build_usr_text()));
  };
  QObject::connect(usr_close, &QPushButton::clicked, usr_panel,
                   [usr_panel]() { usr_panel->setVisible(false); });
  QObject::connect(usr_mode_btn, &QPushButton::clicked, usr_panel,
                   [current_usr_type, usr_mode_btn, refresh_usr_panel]() {
                     *current_usr_type = (*current_usr_type == s100::UpdateReportType::ENC)
                                             ? s100::UpdateReportType::ENP
                                             : s100::UpdateReportType::ENC;
                     usr_mode_btn->setText(*current_usr_type == s100::UpdateReportType::ENC
                                               ? QStringLiteral("ENP")
                                               : QStringLiteral("ENC"));
                     refresh_usr_panel();
                   });
  auto* usr_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+U")), &win);
  QObject::connect(usr_shortcut, &QShortcut::activated, usr_panel,
                   [usr_panel, refresh_usr_panel]() {
                     const bool show = !usr_panel->isVisible();
                     if (show) refresh_usr_panel();
                     usr_panel->setVisible(show);
                   });

  auto refresh_ur_panel = [map, ur_text]() {
    ur_text->setPlainText(QString::fromStdString(map->formatUpdateReviewText()));
  };
  QObject::connect(ur_close, &QPushButton::clicked, ur_panel,
                   [ur_panel]() { ur_panel->setVisible(false); });
  QObject::connect(ur_arch_btn, &QPushButton::clicked, ur_panel,
                   [map, ur_arch_btn, refresh_ur_panel]() {
                     const bool next = !map->showArchivedUpdates();
                     map->setShowArchivedUpdates(next);
                     ur_arch_btn->setText(next ? QStringLiteral("Hide Arch")
                                               : QStringLiteral("Show Arch"));
                     refresh_ur_panel();
                   });
  auto* ur_shortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_R), &win);
  QObject::connect(ur_shortcut, &QShortcut::activated, ur_panel,
                   [ur_panel, refresh_ur_panel]() {
                     const bool show = !ur_panel->isVisible();
                     if (show) refresh_ur_panel();
                     ur_panel->setVisible(show);
                   });

  auto refresh_gi_panel = [map, gi_text, gi_cb_101, gi_cb_102, gi_cb_104, gi_cb_111, gi_cb_124]() {
    const auto& idx = map->graphicalIndex();
    auto cnt = [&](s100::ProductId pid) -> std::size_t {
      auto it = idx.per_product_counts.find(pid);
      return it != idx.per_product_counts.end() ? it->second : 0;
    };
    gi_cb_101->setText(QStringLiteral("S-101 (%1)").arg(static_cast<qulonglong>(cnt(s100::ProductId::S101))));
    gi_cb_102->setText(QStringLiteral("S-102 (%1)").arg(static_cast<qulonglong>(cnt(s100::ProductId::S102))));
    gi_cb_104->setText(QStringLiteral("S-104 (%1)").arg(static_cast<qulonglong>(cnt(s100::ProductId::S104))));
    gi_cb_111->setText(QStringLiteral("S-111 (%1)").arg(static_cast<qulonglong>(cnt(s100::ProductId::S111))));
    gi_cb_124->setText(QStringLiteral("S-124 (%1)").arg(static_cast<qulonglong>(cnt(s100::ProductId::S124))));
    gi_text->setPlainText(QString::fromStdString(map->formatGraphicalIndexText()));
  };
  auto apply_gi_filter_from_ui = [map, gi_cb_101, gi_cb_102, gi_cb_104, gi_cb_111, gi_cb_124,
                                  gi_cb_inst, gi_cb_avail, refresh_gi_panel]() {
    s100::GraphicalIndexFilter f;
    f.s101 = gi_cb_101->isChecked();
    f.s102 = gi_cb_102->isChecked();
    f.s104 = gi_cb_104->isChecked();
    f.s111 = gi_cb_111->isChecked();
    f.s124 = gi_cb_124->isChecked();
    f.show_installed = gi_cb_inst->isChecked();
    f.show_available = gi_cb_avail->isChecked();
    map->setGraphicalIndexFilter(f);
    refresh_gi_panel();
  };
  for (auto* cb : {gi_cb_101, gi_cb_102, gi_cb_104, gi_cb_111, gi_cb_124, gi_cb_inst, gi_cb_avail}) {
    QObject::connect(cb, &QCheckBox::toggled, gi_panel, [apply_gi_filter_from_ui](bool) {
      apply_gi_filter_from_ui();
    });
  }
  QObject::connect(gi_close, &QPushButton::clicked, gi_panel,
                   [gi_panel, map]() {
                     gi_panel->setVisible(false);
                     map->setGraphicalIndexEnabled(false);
                   });
  auto refresh_alert_panel = [map, alert_text, alert_cb_zoc]() {
    alert_cb_zoc->blockSignals(true);
    alert_cb_zoc->setChecked(map->alertCheckRequest().zoc_extend);
    alert_cb_zoc->blockSignals(false);
    alert_text->setPlainText(QString::fromStdString(map->formatAlertCheckText()));
  };
  auto relayout_alert_split = [split, layer_list, alert_panel]() {
    if (!alert_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1262;
    const int lw = std::max(220, layer_list->width() > 0 ? layer_list->width() : 256);
    const int rw = alert_panel->maximumWidth() < 10000 ? alert_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (sizes.size() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
    }
    const int a_idx = split->indexOf(alert_panel);
    if (a_idx >= 0 && a_idx < sizes.size()) {
      sizes[a_idx] = rw;
    }
    split->setSizes(sizes);
  };
  QObject::connect(alert_cb_zoc, &QCheckBox::toggled, alert_panel,
                   [map, refresh_alert_panel](bool checked) {
                     map->setAlertZocExtend(checked);
                     refresh_alert_panel();
                   });
  QObject::connect(alert_close, &QPushButton::clicked, alert_panel,
                   [alert_panel]() { alert_panel->setVisible(false); });
  auto* alert_shortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_A), &win);
  QObject::connect(alert_shortcut, &QShortcut::activated, alert_panel,
                   [alert_panel, refresh_alert_panel, relayout_alert_split, split]() {
                     const bool show = !alert_panel->isVisible();
                     if (show) refresh_alert_panel();
                     alert_panel->setVisible(show);
                     if (show) {
                       relayout_alert_split();
                       QTimer::singleShot(0, split, relayout_alert_split);
                     }
                   });
  auto refresh_cal_panel = [map, cal_text]() {
    map->rebuildCalibrationReport();
    cal_text->setPlainText(QString::fromStdString(map->formatDisplayCalibrationText()));
  };
  auto relayout_cal_split = [split, layer_list, cal_panel]() {
    if (!cal_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1262;
    const int lw = std::max(220, layer_list->width() > 0 ? layer_list->width() : 256);
    const int rw = cal_panel->maximumWidth() < 10000 ? cal_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (sizes.size() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
    }
    const int c_idx = split->indexOf(cal_panel);
    if (c_idx >= 0 && c_idx < sizes.size()) {
      sizes[c_idx] = rw;
    }
    split->setSizes(sizes);
  };
  QObject::connect(cal_close, &QPushButton::clicked, cal_panel,
                   [cal_panel]() { cal_panel->setVisible(false); });
  auto* cal_shortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_K), &win);
  QObject::connect(cal_shortcut, &QShortcut::activated, cal_panel,
                   [cal_panel, refresh_cal_panel, relayout_cal_split, split]() {
                     const bool show = !cal_panel->isVisible();
                     if (show) refresh_cal_panel();
                     cal_panel->setVisible(show);
                     if (show) {
                       relayout_cal_split();
                       QTimer::singleShot(0, split, relayout_cal_split);
                     }
                   });
  auto attenuate_support_image = [](const QImage& src, const QString& pal_name) -> QImage {
    QImage img = src.convertToFormat(QImage::Format_ARGB32);
    const QString low = pal_name.trimmed().toLower();
    if (low == "day") return img;
    const double factor = (low == "night") ? 0.10 : 0.48;
    const int cap = (low == "night") ? 35 : 140;
    for (int y = 0; y < img.height(); ++y) {
      QRgb* row = reinterpret_cast<QRgb*>(img.scanLine(y));
      for (int x = 0; x < img.width(); ++x) {
        const QRgb px = row[x];
        const int r = std::min(cap, static_cast<int>(std::round(qRed(px) * factor)));
        const int g = std::min(cap, static_cast<int>(std::round(qGreen(px) * factor)));
        const int b = std::min(cap, static_cast<int>(std::round(qBlue(px) * factor)));
        row[x] = qRgba(r, g, b, qAlpha(px));
      }
    }
    return img;
  };
  auto refresh_sf_panel = [&sf_store, &palette_name, cli_support_file, sf_preview, sf_text,
                           attenuate_support_image]() {
    std::string body = s100::format_support_files_text(sf_store);
    const s100::SupportFileRecord* sel = nullptr;
    if (!cli_support_file.isEmpty()) {
      sel = sf_store.find(cli_support_file.toStdString());
    }
    if (!sel) {
      const auto act = sf_store.active_records();
      if (!act.empty()) sel = act.front();
    }
    bool showed_img = false;
    if (sel) {
      const auto insp = s100::inspect_support_file_content(*sel);
      body += "\n--- Selected: " + sel->file_name + " ---\n";
      body += "Palette luminance mode (S-98 §15.2): " + palette_name.toStdString() + "\n";
      body += insp.summary + "\n";
      if (!insp.sanitized_text.empty()) {
        body += "\n" + insp.sanitized_text + "\n";
      }
      if (insp.exists &&
          (insp.sniffed_format == "PNG" || insp.sniffed_format == "TIFF" ||
           insp.sniffed_format == "JPEG")) {
        QImage raw_img(QString::fromStdString(sel->resolved_path.string()));
        if (!raw_img.isNull()) {
          QImage adapted = attenuate_support_image(raw_img, palette_name);
          QPixmap pm = QPixmap::fromImage(adapted).scaled(
              304, 196, Qt::KeepAspectRatio, Qt::SmoothTransformation);
          sf_preview->setPixmap(pm);
          sf_preview->setVisible(true);
          showed_img = true;
        }
      }
    }
    if (!showed_img) {
      sf_preview->clear();
      sf_preview->setVisible(false);
    }
    sf_text->setPlainText(QString::fromStdString(body));
  };
  auto relayout_sf_split = [split, layer_list, sf_panel]() {
    if (!sf_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1262;
    const int lw = std::max(220, layer_list->width() > 0 ? layer_list->width() : 256);
    const int rw = sf_panel->maximumWidth() < 10000 ? sf_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (sizes.size() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
    }
    const int s_idx = split->indexOf(sf_panel);
    if (s_idx >= 0 && s_idx < sizes.size()) {
      sizes[s_idx] = rw;
    }
    split->setSizes(sizes);
  };
  QObject::connect(sf_close, &QPushButton::clicked, sf_panel,
                   [sf_panel]() { sf_panel->setVisible(false); });
  auto* sf_shortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S), &win);
  QObject::connect(sf_shortcut, &QShortcut::activated, sf_panel,
                   [sf_panel, refresh_sf_panel, relayout_sf_split, split]() {
                     const bool show = !sf_panel->isVisible();
                     if (show) refresh_sf_panel();
                     sf_panel->setVisible(show);
                     if (show) {
                       relayout_sf_split();
                       QTimer::singleShot(0, split, relayout_sf_split);
                     }
                   });
  auto style_ts_panel = [&palette_name, ts_panel, ts_scroll, ts_container]() {
    const QString low = palette_name.trimmed().toLower();
    QColor pbg, cbg, tbg, hbg, fg, grid;
    if (low == "night") {
      pbg = QColor("#0A0E12");
      cbg = QColor("#0E1318");
      tbg = QColor("#121820");
      hbg = QColor("#080B0F");
      fg = QColor("#7A8A99");
      grid = QColor("#1F2A36");
    } else if (low == "dusk") {
      pbg = QColor("#2B3642");
      cbg = QColor("#323F4D");
      tbg = QColor("#384656");
      hbg = QColor("#242E38");
      fg = QColor("#DCE6F0");
      grid = QColor("#4D5E70");
    } else {
      pbg = QColor("#DCEEFB");
      cbg = QColor("#EDF6FD");
      tbg = QColor("#F7FBFF");
      hbg = QColor("#C6E2F7");
      fg = QColor("#111827");
      grid = QColor("#A8C8E0");
    }
    const QString qss = QStringLiteral(
        "#ts_panel { background-color: %1; color: %5; }"
        "#ts_panel QLabel { color: %5; background: transparent; }"
        "#ts_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#ts_panel QComboBox { background-color: %2; color: %5; border: 1px solid %6; padding: 2px 4px; }"
        "#ts_panel QComboBox QAbstractItemView { background-color: %3; color: %5; }"
        "#ts_panel QScrollArea, #ts_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#ts_panel QFrame#ts_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#ts_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 10px; }"
        "#ts_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
                            .arg(pbg.name(), cbg.name(), tbg.name(), hbg.name(), fg.name(), grid.name());
    ts_panel->setStyleSheet(qss);
    QPalette tpal = ts_panel->palette();
    tpal.setColor(QPalette::Window, pbg);
    tpal.setColor(QPalette::Base, tbg);
    tpal.setColor(QPalette::AlternateBase, cbg);
    tpal.setColor(QPalette::Button, cbg);
    tpal.setColor(QPalette::WindowText, fg);
    tpal.setColor(QPalette::Text, fg);
    tpal.setColor(QPalette::ButtonText, fg);
    ts_panel->setPalette(tpal);
    ts_scroll->setPalette(tpal);
    ts_scroll->viewport()->setPalette(tpal);
    ts_scroll->viewport()->setAutoFillBackground(true);
    ts_container->setPalette(tpal);
    ts_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) ts_panel->setStyle(fusion);
    for (QWidget* w : ts_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(tpal);
    }
  };
  auto refresh_ts_panel = [&ts_collection, cli_tidal_station, ts_summary, ts_selector,
                           ts_cards_layout, style_ts_panel]() {
    // Filter tables if --tidal-station was given
    const QString flt = cli_tidal_station.trimmed().toLower();
    std::vector<const s100::TidalStreamTable*> tables;
    for (const auto& t : ts_collection.tables) {
      if (flt.isEmpty() ||
          QString::fromStdString(t.station_number).toLower().contains(flt) ||
          QString::fromStdString(t.station_name).toLower().contains(flt)) {
        tables.push_back(&t);
      }
    }
    std::stable_sort(
        tables.begin(), tables.end(),
        [](const s100::TidalStreamTable* a, const s100::TidalStreamTable* b) {
          if (a->station_number != b->station_number) return a->station_number < b->station_number;
          if (a->station_name != b->station_name) return a->station_name < b->station_name;
          if (a->reference_tide != b->reference_tide)
            return static_cast<int>(a->reference_tide) < static_cast<int>(b->reference_tide);
          if (a->reference_tide_type != b->reference_tide_type)
            return static_cast<int>(a->reference_tide_type) < static_cast<int>(b->reference_tide_type);
          return a->source_feature_id < b->source_feature_id;
        });
    std::set<std::string> uniq_stations;
    for (const auto* t : tables) uniq_stations.insert(t->station_number + "|" + t->station_name);
    ts_summary->setText(QStringLiteral("Tables: %1 | Stations: %2")
                            .arg(tables.size())
                            .arg(uniq_stations.size()));
    const int prev_idx = ts_selector->currentIndex();
    ts_selector->blockSignals(true);
    ts_selector->clear();
    ts_selector->addItem(QStringLiteral("All Tables (%1)").arg(tables.size()));
    for (std::size_t i = 0; i < tables.size(); ++i) {
      const auto* t = tables[i];
      ts_selector->addItem(
          QStringLiteral("%1 (%2) — %3")
              .arg(QString::fromStdString(t->station_name),
                   QString::fromStdString(t->station_number.empty() ? "-" : t->station_number),
                   QString::fromStdString(s100::format_reference_tide_type_label(t->reference_tide_type))));
    }
    if (prev_idx >= 0 && prev_idx < ts_selector->count()) {
      ts_selector->setCurrentIndex(prev_idx);
    } else {
      ts_selector->setCurrentIndex(0);
    }
    ts_selector->blockSignals(false);

    // Rebuild independent table cards
    while (ts_cards_layout->count() > 0) {
      QLayoutItem* item = ts_cards_layout->takeAt(0);
      if (QWidget* w = item->widget()) delete w;
      delete item;
    }
    const int sel_idx = ts_selector->currentIndex();
    for (std::size_t i = 0; i < tables.size(); ++i) {
      if (sel_idx > 0 && static_cast<int>(i) + 1 != sel_idx) continue;
      const auto* t = tables[i];
      auto* card = new QFrame;
      card->setObjectName(QStringLiteral("ts_card"));
      card->setFrameShape(QFrame::StyledPanel);
      auto* cl = new QVBoxLayout(card);
      cl->setContentsMargins(5, 5, 5, 5);
      cl->setSpacing(3);
      auto* h1 = new QLabel(
          QStringLiteral("<b>Tidal Station:</b> %1<br>"
                         "<b>Identifier:</b> %2 | <b>From:</b> %3")
              .arg(QString::fromStdString(t->station_name),
                   QString::fromStdString(t->station_number.empty() ? "-" : t->station_number),
                   QString::fromStdString(t->data_from.empty() ? "S-101" : t->data_from)));
      h1->setWordWrap(true);
      cl->addWidget(h1);

      auto* tw = new QTableWidget(static_cast<int>(t->entries.size()), 5);
      tw->setHorizontalHeaderLabels({
          QStringLiteral("Phase"),
          QStringLiteral("Hrs"),
          QStringLiteral("Dir°"),
          QStringLiteral("kn (%1)").arg(QString::fromStdString(
              s100::format_reference_tide_type_label(t->reference_tide_type))),
          QStringLiteral("Dep"),
      });
      tw->verticalHeader()->setVisible(false);
      tw->setEditTriggers(QAbstractItemView::NoEditTriggers);
      tw->setSelectionMode(QAbstractItemView::NoSelection);
      tw->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
      tw->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
      tw->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
      const QString dep_str =
          t->stream_depth_metres.has_value()
              ? QString::number(*t->stream_depth_metres, 'f', 1)
              : QStringLiteral("-");
      for (int r = 0; r < static_cast<int>(t->entries.size()); ++r) {
        const auto& e = t->entries[static_cast<std::size_t>(r)];
        const auto phase = s100::classify_tidal_phase(e.time_relative_to_tide);
        const QString ph_str = QString::fromStdString(
            s100::format_tidal_phase_label(phase, t->reference_tide));
        const double hrs = e.time_relative_to_tide;
        const QString hr_str = (std::fabs(hrs - std::round(hrs)) < 1e-9)
                                   ? QString::number(static_cast<long long>(std::round(hrs)))
                                   : QString::number(hrs, 'g', 3);
        const double dir = e.direction_degrees;
        const QString dir_str = (std::fabs(dir - std::round(dir)) < 1e-9)
                                    ? QString::number(static_cast<long long>(std::round(dir)))
                                    : QString::number(dir, 'f', 1);
        const QString spd_str = QString::number(e.speed_knots, 'f', 1);
        tw->setItem(r, 0, new QTableWidgetItem(ph_str));
        tw->setItem(r, 1, new QTableWidgetItem(hr_str));
        tw->setItem(r, 2, new QTableWidgetItem(dir_str));
        tw->setItem(r, 3, new QTableWidgetItem(spd_str));
        tw->setItem(r, 4, new QTableWidgetItem(dep_str));
        tw->setRowHeight(r, 20);
      }
      const int total_h = tw->horizontalHeader()->height() +
                          static_cast<int>(t->entries.size()) * 20 + 6;
      tw->setFixedHeight(std::max(56, total_h));
      cl->addWidget(tw);
      ts_cards_layout->addWidget(card);
    }
    ts_cards_layout->addStretch();
    style_ts_panel();
  };
  QObject::connect(ts_selector, QOverload<int>::of(&QComboBox::currentIndexChanged),
                   ts_panel, [refresh_ts_panel](int) { refresh_ts_panel(); });
  auto relayout_ts_split = [split, layer_list, ts_panel]() {
    if (!ts_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1262;
    const int lw = std::max(220, layer_list->width() > 0 ? layer_list->width() : 256);
    const int rw = ts_panel->maximumWidth() < 10000 ? ts_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (sizes.size() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
    }
    const int t_idx = split->indexOf(ts_panel);
    if (t_idx >= 0 && t_idx < sizes.size()) {
      sizes[t_idx] = rw;
    }
    split->setSizes(sizes);
  };
  QObject::connect(ts_close, &QPushButton::clicked, ts_panel,
                   [ts_panel]() { ts_panel->setVisible(false); });
  auto* ts_shortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_T), &win);
  QObject::connect(ts_shortcut, &QShortcut::activated, ts_panel,
                   [ts_panel, refresh_ts_panel, relayout_ts_split, split]() {
                     const bool show = !ts_panel->isVisible();
                     if (show) refresh_ts_panel();
                     ts_panel->setVisible(show);
                     if (show) {
                       relayout_ts_split();
                       QTimer::singleShot(0, split, relayout_ts_split);
                     }
                   });

  auto style_cat_panel = [&palette_name, cat_panel, cat_scroll, cat_container]() {
    const QString pn = palette_name.toLower();
    QString bg = QStringLiteral("#DCEEFB");
    QString card_bg = QStringLiteral("#EDF6FD");
    QString tbl_bg = QStringLiteral("#F7FBFF");
    QString hdr_bg = QStringLiteral("#C5E1F6");
    QString fg = QStringLiteral("#102030");
    QString border = QStringLiteral("#8FB6D4");
    if (pn == QStringLiteral("dusk")) {
      bg = QStringLiteral("#2B3642");
      card_bg = QStringLiteral("#323F4D");
      tbl_bg = QStringLiteral("#384656");
      hdr_bg = QStringLiteral("#232C36");
      fg = QStringLiteral("#D4DEE8");
      border = QStringLiteral("#4C5F73");
    } else if (pn == QStringLiteral("night")) {
      bg = QStringLiteral("#0A0E12");
      card_bg = QStringLiteral("#0F151C");
      tbl_bg = QStringLiteral("#121820");
      hdr_bg = QStringLiteral("#080B0F");
      fg = QStringLiteral("#9FB4C8");
      border = QStringLiteral("#253140");
    }
    const QString qss = QStringLiteral(
        "#cat_panel { background-color: %1; color: %5; }"
        "#cat_panel QLabel { color: %5; background: transparent; }"
        "#cat_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#cat_panel QScrollArea, #cat_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#cat_panel QFrame#cat_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#cat_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 10px; }"
        "#cat_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    cat_panel->setStyleSheet(qss);
    QPalette cpal = cat_panel->palette();
    cpal.setColor(QPalette::Window, QColor(bg));
    cpal.setColor(QPalette::Base, QColor(tbl_bg));
    cpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    cpal.setColor(QPalette::Button, QColor(card_bg));
    cpal.setColor(QPalette::WindowText, QColor(fg));
    cpal.setColor(QPalette::Text, QColor(fg));
    cpal.setColor(QPalette::ButtonText, QColor(fg));
    cat_panel->setPalette(cpal);
    cat_scroll->setPalette(cpal);
    cat_scroll->setAutoFillBackground(true);
    if (cat_scroll->viewport()) {
      cat_scroll->viewport()->setPalette(cpal);
      cat_scroll->viewport()->setAutoFillBackground(true);
    }
    cat_container->setPalette(cpal);
    cat_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) cat_panel->setStyle(fusion);
    for (QWidget* w : cat_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(cpal);
    }
  };
  auto refresh_cat_panel = [&cat_registry, &cat_checks, cat_summary,
                            cat_cards_layout, style_cat_panel]() {
    while (cat_cards_layout->count() > 0) {
      QLayoutItem* item = cat_cards_layout->takeAt(0);
      if (item->widget()) item->widget()->deleteLater();
      delete item;
    }
    const auto& entries = cat_registry.entries();
    const auto pairings = cat_registry.pairing_summary();
    int fc_cnt = 0, pc_cnt = 0;
    for (const auto& e : entries) {
      if (e.kind == s100::CatalogueKind::Feature) ++fc_cnt;
      else ++pc_cnt;
    }
    int sse_cnt = 0;
    for (const auto& c : cat_checks) {
      if (c.code != s100::CatalogueCompatibilityCode::Compatible) ++sse_cnt;
    }
    cat_summary->setText(
        QStringLiteral("Installed: %1 (FC: %2, PC: %3) | Checks: %4 (SSE: %5)")
            .arg(static_cast<int>(entries.size()))
            .arg(fc_cnt)
            .arg(pc_cnt)
            .arg(static_cast<int>(cat_checks.size()))
            .arg(sse_cnt));

    // Section 1: Installed Catalogues
    auto* inst_card = new QFrame;
    inst_card->setObjectName(QStringLiteral("cat_card"));
    inst_card->setFrameShape(QFrame::StyledPanel);
    inst_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* inst_lay = new QVBoxLayout(inst_card);
    inst_lay->setContentsMargins(6, 6, 6, 6);
    inst_lay->setSpacing(4);
    auto* inst_hdr = new QLabel(QStringLiteral("<b>Installed Catalogues</b>"));
    inst_lay->addWidget(inst_hdr);
    if (entries.empty()) {
      auto* empty_lbl = new QLabel(QStringLiteral("No catalogues loaded. Use --catalogue-root <dir>."));
      empty_lbl->setWordWrap(true);
      inst_lay->addWidget(empty_lbl);
    } else {
      auto* tbl = new QTableWidget(static_cast<int>(entries.size()), 4);
      tbl->setHorizontalHeaderLabels(
          {QStringLiteral("Product"), QStringLiteral("Kind"),
           QStringLiteral("Version"), QStringLiteral("Pairing")});
      tbl->verticalHeader()->setVisible(false);
      tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
      tbl->setSelectionMode(QAbstractItemView::NoSelection);
      tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
      tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
      tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
      for (int r = 0; r < static_cast<int>(entries.size()); ++r) {
        const auto& e = entries[static_cast<std::size_t>(r)];
        QString pair_str = QStringLiteral("UNPAIRED");
        for (const auto& p : pairings) {
          if (p.product_id == e.product_id &&
              p.edition_revision.edition == e.version.edition &&
              p.edition_revision.revision == e.version.revision) {
            pair_str = p.paired ? QStringLiteral("PAIRED") : QStringLiteral("UNPAIRED");
            break;
          }
        }
        auto* i0 = new QTableWidgetItem(QString::fromStdString(e.product_id));
        auto* i1 = new QTableWidgetItem(e.kind == s100::CatalogueKind::Feature
                                            ? QStringLiteral("FC")
                                            : QStringLiteral("PC"));
        auto* i2 = new QTableWidgetItem(QString::fromStdString(e.version.to_string()));
        auto* i3 = new QTableWidgetItem(pair_str);
        i0->setTextAlignment(Qt::AlignCenter);
        i1->setTextAlignment(Qt::AlignCenter);
        i2->setTextAlignment(Qt::AlignCenter);
        i3->setTextAlignment(Qt::AlignCenter);
        tbl->setItem(r, 0, i0);
        tbl->setItem(r, 1, i1);
        tbl->setItem(r, 2, i2);
        tbl->setItem(r, 3, i3);
        tbl->setRowHeight(r, 20);
      }
      const int tbl_h = std::max(24, tbl->horizontalHeader()->sizeHint().height()) +
                        20 * static_cast<int>(entries.size()) + 16;
      tbl->setFixedHeight(std::max(60, tbl_h));
      inst_lay->addWidget(tbl);
    }
    cat_cards_layout->addWidget(inst_card);

    // Section 2: Compatibility / SSE Checks
    auto* chk_card = new QFrame;
    chk_card->setObjectName(QStringLiteral("cat_card"));
    chk_card->setFrameShape(QFrame::StyledPanel);
    chk_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* chk_lay = new QVBoxLayout(chk_card);
    chk_lay->setContentsMargins(6, 6, 6, 6);
    chk_lay->setSpacing(4);
    auto* chk_hdr = new QLabel(QStringLiteral("<b>Compatibility / SSE Checks</b>"));
    chk_lay->addWidget(chk_hdr);
    if (cat_checks.empty()) {
      auto* empty_lbl = new QLabel(QStringLiteral("No dataset specs checked. Use --check-dataset-spec <spec>."));
      empty_lbl->setWordWrap(true);
      chk_lay->addWidget(empty_lbl);
    } else {
      auto* ctbl = new QTableWidget(static_cast<int>(cat_checks.size()), 3);
      ctbl->setHorizontalHeaderLabels(
          {QStringLiteral("Dataset Spec"), QStringLiteral("Status"), QStringLiteral("Detail")});
      ctbl->verticalHeader()->setVisible(false);
      ctbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
      ctbl->setSelectionMode(QAbstractItemView::NoSelection);
      ctbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
      ctbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
      ctbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
      ctbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
      ctbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
      for (int r = 0; r < static_cast<int>(cat_checks.size()); ++r) {
        const auto& c = cat_checks[static_cast<std::size_t>(r)];
        QString st = QStringLiteral("OK");
        QString det;
        if (c.code == s100::CatalogueCompatibilityCode::Sse131MissingCatalogue) {
          st = QStringLiteral("SSE 131");
          det = c.missing_fc && c.missing_pc ? QStringLiteral("Missing FC+PC")
                : (c.missing_fc ? QStringLiteral("Missing FC") : QStringLiteral("Missing PC"));
        } else if (c.code == s100::CatalogueCompatibilityCode::Sse133IncompatibleVersion) {
          st = QStringLiteral("SSE 133");
          det = QStringLiteral("A.B mismatch");
        } else {
          det = QStringLiteral("FC %1 / PC %2")
                    .arg(QString::fromStdString(c.matched_fc->version.to_string()),
                         QString::fromStdString(c.matched_pc->version.to_string()));
        }
        auto* i0 = new QTableWidgetItem(QString::fromStdString(c.spec.product_id + " " + c.spec.version.to_string()));
        auto* i1 = new QTableWidgetItem(st);
        auto* i2 = new QTableWidgetItem(det);
        i0->setToolTip(QString::fromStdString(c.spec.raw_spec));
        i2->setToolTip(QString::fromStdString(c.reason));
        i1->setTextAlignment(Qt::AlignCenter);
        ctbl->setItem(r, 0, i0);
        ctbl->setItem(r, 1, i1);
        ctbl->setItem(r, 2, i2);
        ctbl->setRowHeight(r, 22);
      }
      const int ctbl_h = std::max(24, ctbl->horizontalHeader()->sizeHint().height()) +
                         22 * static_cast<int>(cat_checks.size()) + 12;
      ctbl->setFixedHeight(std::max(60, ctbl_h));
      chk_lay->addWidget(ctbl);
    }
    cat_cards_layout->addWidget(chk_card);
    cat_cards_layout->addStretch();
    style_cat_panel();
  };
  auto relayout_cat_split = [split, layer_list, cat_panel]() {
    if (!cat_panel->isVisible()) return;
    const int total_w = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 220 : 0;
    const int rw = cat_panel->maximumWidth() < 10000 ? cat_panel->maximumWidth() : 320;
    QList<int> sizes;
    sizes.reserve(split->count());
    for (int i = 0; i < split->count(); ++i) sizes.push_back(0);
    if (sizes.size() >= 2) {
      sizes[0] = lw;
      sizes[1] = std::max(320, total_w - lw - rw);
      const int c_idx = split->indexOf(cat_panel);
      if (c_idx >= 0 && c_idx < sizes.size()) sizes[c_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(cat_close, &QPushButton::clicked, cat_panel,
                   [cat_panel]() { cat_panel->setVisible(false); });
  auto* cat_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+C")), &win);
  QObject::connect(cat_shortcut, &QShortcut::activated, cat_panel,
                   [cat_panel, refresh_cat_panel, relayout_cat_split, split]() {
                     const bool show = !cat_panel->isVisible();
                     if (show) refresh_cat_panel();
                     cat_panel->setVisible(show);
                     if (show) {
                       relayout_cat_split();
                       QTimer::singleShot(0, split, relayout_cat_split);
                     }
                   });

  auto style_ctx_panel = [&palette_name, ctx_panel, ctx_scroll, ctx_container]() {
    const QString pn = palette_name.toLower();
    QString bg = QStringLiteral("#DCEEFB");
    QString card_bg = QStringLiteral("#EDF6FD");
    QString tbl_bg = QStringLiteral("#F7FBFF");
    QString hdr_bg = QStringLiteral("#C5E1F6");
    QString fg = QStringLiteral("#102030");
    QString border = QStringLiteral("#8FB6D4");
    if (pn == QStringLiteral("dusk")) {
      bg = QStringLiteral("#2B3642");
      card_bg = QStringLiteral("#323F4D");
      tbl_bg = QStringLiteral("#384656");
      hdr_bg = QStringLiteral("#232C36");
      fg = QStringLiteral("#D4DEE8");
      border = QStringLiteral("#4C5F73");
    } else if (pn == QStringLiteral("night")) {
      bg = QStringLiteral("#0A0E12");
      card_bg = QStringLiteral("#0F151C");
      tbl_bg = QStringLiteral("#121820");
      hdr_bg = QStringLiteral("#080B0F");
      fg = QStringLiteral("#9FB4C8");
      border = QStringLiteral("#253140");
    }
    const QString qss = QStringLiteral(
        "#ctx_panel { background-color: %1; color: %5; }"
        "#ctx_panel QLabel { color: %5; background: transparent; }"
        "#ctx_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#ctx_panel QScrollArea, #ctx_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#ctx_panel QFrame#ctx_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#ctx_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#ctx_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    ctx_panel->setStyleSheet(qss);
    QPalette cpal = ctx_panel->palette();
    cpal.setColor(QPalette::Window, QColor(bg));
    cpal.setColor(QPalette::Base, QColor(tbl_bg));
    cpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    cpal.setColor(QPalette::Button, QColor(card_bg));
    cpal.setColor(QPalette::WindowText, QColor(fg));
    cpal.setColor(QPalette::Text, QColor(fg));
    cpal.setColor(QPalette::ButtonText, QColor(fg));
    ctx_panel->setPalette(cpal);
    ctx_scroll->setPalette(cpal);
    ctx_scroll->setAutoFillBackground(true);
    if (ctx_scroll->viewport()) {
      ctx_scroll->viewport()->setPalette(cpal);
      ctx_scroll->viewport()->setAutoFillBackground(true);
    }
    ctx_container->setPalette(cpal);
    ctx_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) ctx_panel->setStyle(fusion);
    for (QWidget* w : ctx_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(cpal);
    }
  };
  auto refresh_ctx_panel = [&ctx_store, ctx_summary, ctx_cards_layout, style_ctx_panel]() {
    while (ctx_cards_layout->count() > 0) {
      QLayoutItem* item = ctx_cards_layout->takeAt(0);
      if (item->widget()) item->widget()->deleteLater();
      delete item;
    }
    const auto& prods = ctx_store.products();
    const auto effs = ctx_store.effective_parameters();
    const auto errs = ctx_store.validate_all();
    int mariner_cnt = 0;
    int ovr_cnt = 0;
    QStringList mariner_names;
    for (const auto& ep : effs) {
      if (ep.definition.exposure == s100::ContextParamExposure::MarinerExposed) {
        ++mariner_cnt;
        mariner_names.push_back(QString::fromStdString(
            ep.product_id + ":" + ep.definition.id + "=" + ep.effective_value));
      }
      if (ep.is_overridden) ++ovr_cnt;
    }
    ctx_summary->setText(
        QStringLiteral("PCs: %1 | Params: %2 | Mariner: %3 | Ovr: %4")
            .arg(static_cast<int>(prods.size()))
            .arg(static_cast<int>(effs.size()))
            .arg(mariner_cnt)
            .arg(ovr_cnt));

    // Section 1: Context Parameters table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("ctx_card"));
    tbl_card->setFrameShape(QFrame::StyledPanel);
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Context Parameters</b>")));
    if (effs.empty()) {
      auto* empty_lbl = new QLabel(QStringLiteral("No context parameters loaded. Use --context-pc-root <dir>."));
      empty_lbl->setWordWrap(true);
      tbl_lay->addWidget(empty_lbl);
    } else {
      auto* tbl = new QTableWidget(static_cast<int>(effs.size()), 5);
      tbl->setHorizontalHeaderLabels(
          {QStringLiteral("Prod"), QStringLiteral("Parameter"),
           QStringLiteral("Val"), QStringLiteral("State"), QStringLiteral("Exp")});
      tbl->verticalHeader()->setVisible(false);
      tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
      tbl->setSelectionMode(QAbstractItemView::NoSelection);
      tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
      tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
      tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
      tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
      tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
      tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
      tbl->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
      for (int r = 0; r < static_cast<int>(effs.size()); ++r) {
        const auto& ep = effs[static_cast<std::size_t>(r)];
        QString val_s = QString::fromStdString(ep.effective_value);
        if (ep.is_overridden) val_s += QStringLiteral("*");
        auto* i0 = new QTableWidgetItem(QString::fromStdString(ep.product_id));
        auto* i1 = new QTableWidgetItem(QString::fromStdString(ep.definition.id));
        auto* i2 = new QTableWidgetItem(val_s);
        auto* i3 = new QTableWidgetItem(ep.enabled ? QStringLiteral("ON") : QStringLiteral("OFF"));
        auto* i4 = new QTableWidgetItem(
            ep.definition.exposure == s100::ContextParamExposure::EcdisBound
                ? QStringLiteral("ECDIS")
                : QStringLiteral("MARINER"));
        i0->setTextAlignment(Qt::AlignCenter);
        i2->setTextAlignment(Qt::AlignCenter);
        i3->setTextAlignment(Qt::AlignCenter);
        i4->setTextAlignment(Qt::AlignCenter);
        tbl->setItem(r, 0, i0);
        tbl->setItem(r, 1, i1);
        tbl->setItem(r, 2, i2);
        tbl->setItem(r, 3, i3);
        tbl->setItem(r, 4, i4);
        tbl->setRowHeight(r, 20);
      }
      const int tbl_h = std::max(30, tbl->horizontalHeader()->sizeHint().height()) +
                        21 * static_cast<int>(effs.size()) + 16;
      tbl->setFixedHeight(std::max(60, tbl_h));
      tbl_lay->addWidget(tbl);
    }
    ctx_cards_layout->addWidget(tbl_card);

    // Section 2: Summary & Validation
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("ctx_card"));
    sum_card->setFrameShape(QFrame::StyledPanel);
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(4);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>Summary &amp; Validation</b>")));
    QStringList pc_lines;
    for (const auto& p : prods) {
      pc_lines.push_back(QStringLiteral("%1 (%2)").arg(
          QString::fromStdString(p.product_id),
          QString::number(static_cast<int>(p.parameters.size()))));
    }
    const QString status_str = errs.empty()
                                   ? QStringLiteral("OK (0 errors)")
                                   : QStringLiteral("FAILED (%1)").arg(static_cast<int>(errs.size()));
    auto* sum_lbl = new QLabel(
        QStringLiteral("PCs: %1<br>Mariner-Exposed: %2<br>Overrides: %3<br>Validation: <b>%4</b>")
            .arg(pc_lines.isEmpty() ? QStringLiteral("none") : pc_lines.join(QStringLiteral(", ")),
                 mariner_names.isEmpty() ? QStringLiteral("none") : mariner_names.join(QStringLiteral(", ")),
                 QString::number(ovr_cnt),
                 status_str));
    sum_lbl->setWordWrap(true);
    sum_lay->addWidget(sum_lbl);
    ctx_cards_layout->addWidget(sum_card);
    ctx_cards_layout->addStretch();
    style_ctx_panel();
  };
  auto relayout_ctx_split = [split, layer_list, ctx_panel]() {
    if (!ctx_panel->isVisible()) return;
    const int total_w = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 220 : 0;
    const int rw = ctx_panel->maximumWidth() < 10000 ? ctx_panel->maximumWidth() : 320;
    QList<int> sizes;
    sizes.reserve(split->count());
    for (int i = 0; i < split->count(); ++i) sizes.push_back(0);
    if (sizes.size() >= 2) {
      sizes[0] = lw;
      sizes[1] = std::max(320, total_w - lw - rw);
      const int c_idx = split->indexOf(ctx_panel);
      if (c_idx >= 0 && c_idx < sizes.size()) sizes[c_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(ctx_close, &QPushButton::clicked, ctx_panel,
                   [ctx_panel]() { ctx_panel->setVisible(false); });
  auto* ctx_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+P")), &win);
  QObject::connect(ctx_shortcut, &QShortcut::activated, ctx_panel,
                   [ctx_panel, refresh_ctx_panel, relayout_ctx_split, split]() {
                     const bool show = !ctx_panel->isVisible();
                     if (show) refresh_ctx_panel();
                     ctx_panel->setVisible(show);
                     if (show) {
                       relayout_ctx_split();
                       QTimer::singleShot(0, split, relayout_ctx_split);
                     }
                   });

  auto style_ovl_panel = [&palette_name, ovl_panel, ovl_scroll, ovl_container]() {
    QColor bg, card_bg, table_bg, hdr_bg, fg, border;
    if (palette_name == QStringLiteral("Night")) {
      bg = QColor(14, 18, 24);
      card_bg = QColor(20, 26, 34);
      table_bg = QColor(16, 20, 28);
      hdr_bg = QColor(26, 34, 44);
      fg = QColor(205, 218, 232);
      border = QColor(48, 60, 76);
    } else if (palette_name == QStringLiteral("Dusk")) {
      bg = QColor(46, 56, 70);
      card_bg = QColor(56, 68, 84);
      table_bg = QColor(50, 62, 76);
      hdr_bg = QColor(64, 78, 96);
      fg = QColor(228, 236, 246);
      border = QColor(88, 104, 124);
    } else {
      bg = QColor(232, 240, 248);
      card_bg = QColor(246, 250, 254);
      table_bg = QColor(255, 255, 255);
      hdr_bg = QColor(214, 228, 244);
      fg = QColor(20, 30, 42);
      border = QColor(168, 186, 206);
    }
    const QString qss = QStringLiteral(
        "#ovl_panel { background-color: %1; color: %5; }"
        "#ovl_panel QLabel { color: %5; background: transparent; }"
        "#ovl_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#ovl_panel QScrollArea, #ovl_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#ovl_panel QFrame#ovl_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#ovl_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#ovl_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
                            .arg(bg.name(), card_bg.name(), table_bg.name(), hdr_bg.name(), fg.name(), border.name());
    ovl_panel->setStyleSheet(qss);
    QPalette opal = ovl_panel->palette();
    opal.setColor(QPalette::Window, bg);
    opal.setColor(QPalette::Base, table_bg);
    opal.setColor(QPalette::AlternateBase, card_bg);
    opal.setColor(QPalette::Button, card_bg);
    opal.setColor(QPalette::WindowText, fg);
    opal.setColor(QPalette::Text, fg);
    opal.setColor(QPalette::ButtonText, fg);
    ovl_panel->setPalette(opal);
    ovl_scroll->setPalette(opal);
    if (ovl_scroll->viewport()) {
      ovl_scroll->viewport()->setAutoFillBackground(true);
      ovl_scroll->viewport()->setPalette(opal);
    }
    ovl_container->setAutoFillBackground(true);
    ovl_container->setPalette(opal);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) ovl_panel->setStyle(fusion);
    for (QWidget* w : ovl_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(opal);
    }
  };
  auto refresh_ovl_panel = [&ovl_report, ovl_summary, ovl_cards_layout, style_ovl_panel]() {
    while (ovl_cards_layout->count() > 0) {
      QLayoutItem* item = ovl_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    ovl_summary->setText(
        QStringLiteral("Datasets: %1 | Overlaps: %2 | Perm: %3 | On-Dem: %4")
            .arg(ovl_report.datasets.size())
            .arg(ovl_report.overlaps.size())
            .arg(ovl_report.permanent_indications.size())
            .arg(ovl_report.on_demand_indications.size()));

    // Section 1: Indications (Permanent / On-Demand)
    auto* ind_card = new QFrame;
    ind_card->setObjectName(QStringLiteral("ovl_card"));
    ind_card->setFrameShape(QFrame::StyledPanel);
    ind_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* ind_lay = new QVBoxLayout(ind_card);
    ind_lay->setContentsMargins(6, 6, 6, 6);
    ind_lay->setSpacing(4);
    ind_lay->addWidget(new QLabel(QStringLiteral("<b>Indications (S-98 §20.3)</b>")));
    QStringList ind_lines;
    if (ovl_report.permanent_indications.empty()) {
      ind_lines << QStringLiteral("Permanent: (none)");
    } else {
      QStringList pitems;
      for (const auto& s_ind : ovl_report.permanent_indications) {
        pitems << QString::fromStdString(s_ind);
      }
      ind_lines << QStringLiteral("<b>Permanent:</b> %1").arg(pitems.join(QStringLiteral(", ")));
      for (const auto& p : ovl_report.overlaps) {
        if (p.status == s100::OverlapStatus::PermanentOverlap) {
          ind_lines << QStringLiteral("• %1%2: win %3 (drop %4)")
                           .arg(QString::fromStdString(p.product))
                           .arg(p.wla_exception ? QStringLiteral(" [WLA]") : QString())
                           .arg(QString::fromStdString(p.selected_dataset_id))
                           .arg(QString::fromStdString(p.suppressed_dataset_id));
        }
      }
    }
    if (ovl_report.on_demand_indications.empty()) {
      ind_lines << QStringLiteral("On-Demand: (none)");
    } else {
      QStringList oitems;
      for (const auto& s_ind : ovl_report.on_demand_indications) {
        oitems << QString::fromStdString(s_ind);
      }
      ind_lines << QStringLiteral("<b>On-Demand:</b> %1").arg(oitems.join(QStringLiteral("; ")));
    }
    auto* ind_lbl = new QLabel(ind_lines.join(QStringLiteral("<br/>")));
    ind_lbl->setWordWrap(true);
    ind_lay->addWidget(ind_lbl);
    ovl_cards_layout->addWidget(ind_card);

    // Section 2: Overlap Analysis (table + non-indication suppressions)
    auto* ana_card = new QFrame;
    ana_card->setObjectName(QStringLiteral("ovl_card"));
    ana_card->setFrameShape(QFrame::StyledPanel);
    ana_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* ana_lay = new QVBoxLayout(ana_card);
    ana_lay->setContentsMargins(6, 6, 6, 6);
    ana_lay->setSpacing(4);
    ana_lay->addWidget(new QLabel(QStringLiteral("<b>Overlap Analysis</b>")));
    if (ovl_report.overlaps.empty()) {
      auto* empty_lbl = new QLabel(QStringLiteral("No same-product same-scale overlaps evaluated."));
      empty_lbl->setWordWrap(true);
      ana_lay->addWidget(empty_lbl);
    } else {
      auto* tbl = new QTableWidget(static_cast<int>(ovl_report.overlaps.size()), 5);
      tbl->setHorizontalHeaderLabels(
          {QStringLiteral("Prod"), QStringLiteral("Pair"),
           QStringLiteral("Depth"), QStringLiteral("Status"), QStringLiteral("Winner")});
      tbl->verticalHeader()->setVisible(false);
      tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
      tbl->setSelectionMode(QAbstractItemView::NoSelection);
      tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
      tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
      tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
      tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
      tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
      tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
      tbl->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
      for (int r = 0; r < static_cast<int>(ovl_report.overlaps.size()); ++r) {
        const auto& p = ovl_report.overlaps[static_cast<std::size_t>(r)];
        QString st;
        switch (p.status) {
          case s100::OverlapStatus::BufferAllowed:
            st = QStringLiteral("BUF_OK");
            break;
          case s100::OverlapStatus::PermanentOverlap:
            st = p.wla_exception ? QStringLiteral("PERM_WLA") : QStringLiteral("PERM");
            break;
          case s100::OverlapStatus::OnDemandOverlap:
            st = QStringLiteral("ON_DEM");
            break;
        }
        auto* i0 = new QTableWidgetItem(QString::fromStdString(p.product));
        auto* i1 = new QTableWidgetItem(
            QStringLiteral("%1 / %2")
                .arg(QString::fromStdString(p.dataset_a), QString::fromStdString(p.dataset_b)));
        auto* i2 = new QTableWidgetItem(QStringLiteral("%1m").arg(p.penetration_depth_m, 0, 'f', 1));
        auto* i3 = new QTableWidgetItem(st);
        auto* i4 = new QTableWidgetItem(
            p.selected_dataset_id.empty() ? QStringLiteral("-")
                                          : QString::fromStdString(p.selected_dataset_id));
        i0->setTextAlignment(Qt::AlignCenter);
        i2->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        i3->setTextAlignment(Qt::AlignCenter);
        i4->setTextAlignment(Qt::AlignCenter);
        tbl->setItem(r, 0, i0);
        tbl->setItem(r, 1, i1);
        tbl->setItem(r, 2, i2);
        tbl->setItem(r, 3, i3);
        tbl->setItem(r, 4, i4);
        tbl->setRowHeight(r, 22);
      }
      const int tbl_h = std::max(30, tbl->horizontalHeader()->sizeHint().height()) +
                        23 * static_cast<int>(ovl_report.overlaps.size()) + 14;
      tbl->setFixedHeight(std::max(60, tbl_h));
      ana_lay->addWidget(tbl);
    }
    auto* sup_lbl = new QLabel(
        QStringLiteral("<b>Suppressed (Zero Indication):</b><br/>"
                       "Non-ENC Gaps: %1 | Cross-Product: %2 | Cross-Scale: %3")
            .arg(ovl_report.suppressed_non_enc_gaps)
            .arg(ovl_report.suppressed_cross_product_overlaps)
            .arg(ovl_report.suppressed_cross_scale_overlaps));
    sup_lbl->setWordWrap(true);
    ana_lay->addWidget(sup_lbl);
    ovl_cards_layout->addWidget(ana_card);
    ovl_cards_layout->addStretch();
    style_ovl_panel();
  };
  auto relayout_ovl_split = [split, layer_list, ovl_panel]() {
    if (!ovl_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = ovl_panel->maximumWidth() < 10000 ? ovl_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes;
    for (int k = 0; k < split->count(); ++k) sizes.append(0);
    if (sizes.size() >= 3) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int o_idx = split->indexOf(ovl_panel);
      if (o_idx >= 0 && o_idx < sizes.size()) sizes[o_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(ovl_close, &QPushButton::clicked, ovl_panel,
                   [ovl_panel]() { ovl_panel->setVisible(false); });
  auto* ovl_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+O")), &win);
  QObject::connect(ovl_shortcut, &QShortcut::activated, ovl_panel,
                   [ovl_panel, refresh_ovl_panel, relayout_ovl_split, split]() {
                     const bool show = !ovl_panel->isVisible();
                     if (show) refresh_ovl_panel();
                     ovl_panel->setVisible(show);
                     if (show) {
                       relayout_ovl_split();
                       QTimer::singleShot(0, split, relayout_ovl_split);
                     }
                   });
  auto style_prj_panel = [&palette_name, prj_panel, prj_scroll, prj_container]() {
    QColor bg, card_bg, table_bg, hdr_bg, fg, border;
    if (palette_name == QStringLiteral("Night")) {
      bg = QColor(14, 18, 24);
      card_bg = QColor(20, 26, 34);
      table_bg = QColor(16, 20, 28);
      hdr_bg = QColor(26, 34, 44);
      fg = QColor(205, 218, 232);
      border = QColor(48, 60, 76);
    } else if (palette_name == QStringLiteral("Dusk")) {
      bg = QColor(46, 56, 70);
      card_bg = QColor(56, 68, 84);
      table_bg = QColor(50, 62, 76);
      hdr_bg = QColor(64, 78, 96);
      fg = QColor(228, 236, 246);
      border = QColor(88, 104, 124);
    } else {
      bg = QColor(232, 240, 248);
      card_bg = QColor(246, 250, 254);
      table_bg = QColor(255, 255, 255);
      hdr_bg = QColor(214, 228, 244);
      fg = QColor(20, 30, 42);
      border = QColor(168, 186, 206);
    }
    const QString qss = QStringLiteral(
        "#prj_panel { background-color: %1; color: %5; }"
        "#prj_panel QLabel { color: %5; background: transparent; }"
        "#prj_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#prj_panel QScrollArea, #prj_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#prj_panel QFrame#prj_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#prj_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#prj_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
                            .arg(bg.name(), card_bg.name(), table_bg.name(), hdr_bg.name(), fg.name(), border.name());
    prj_panel->setStyleSheet(qss);
    QPalette ppal = prj_panel->palette();
    ppal.setColor(QPalette::Window, bg);
    ppal.setColor(QPalette::Base, table_bg);
    ppal.setColor(QPalette::AlternateBase, card_bg);
    ppal.setColor(QPalette::Button, card_bg);
    ppal.setColor(QPalette::WindowText, fg);
    ppal.setColor(QPalette::Text, fg);
    ppal.setColor(QPalette::ButtonText, fg);
    prj_panel->setPalette(ppal);
    prj_scroll->setPalette(ppal);
    if (prj_scroll->viewport()) {
      prj_scroll->viewport()->setAutoFillBackground(true);
      prj_scroll->viewport()->setPalette(ppal);
    }
    prj_container->setAutoFillBackground(true);
    prj_container->setPalette(ppal);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) prj_panel->setStyle(fusion);
    for (QWidget* w : prj_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(ppal);
    }
  };
  auto refresh_prj_panel = [&prj_report, prj_summary, prj_cards_layout, style_prj_panel]() {
    while (prj_cards_layout->count() > 0) {
      QLayoutItem* item = prj_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    prj_summary->setText(
        QStringLiteral("Items: %1 | Allowed: %2 | Rej: %3 | Unsupp: %4")
            .arg(prj_report.items.size())
            .arg(prj_report.allowed_count)
            .arg(prj_report.policy_rejected_count)
            .arg(prj_report.unsupported_crs_count));

    // Section 1: CRS & Product Eligibility Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("prj_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(4);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>CRS &amp; Product Eligibility Summary</b>")));
    auto* breakdown_lbl = new QLabel(
        QStringLiteral("Total Items: %1<br>"
                       "Allowed: %2 | Policy Rejected (§6.1.2): %3 | Unsupported CRS: %4<br>"
                       "CRS Breakdown: WGS84=%5 | UTM=%6 | UPS=%7<br>"
                       "Policy: EPSG:4326 all products; UTM/UPS S-102 &amp; S-104 only.")
            .arg(prj_report.items.size())
            .arg(prj_report.allowed_count)
            .arg(prj_report.policy_rejected_count)
            .arg(prj_report.unsupported_crs_count)
            .arg(prj_report.geographic_count)
            .arg(prj_report.utm_count)
            .arg(prj_report.ups_count));
    breakdown_lbl->setWordWrap(true);
    sum_lay->addWidget(breakdown_lbl);
    prj_cards_layout->addWidget(sum_card);

    // Section 2: Dataset / Point Conversion Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("prj_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Dataset / Point Conversion Table</b>")));
    if (prj_report.items.empty()) {
      auto* none_lbl = new QLabel(QStringLiteral("No projected data items loaded (--projected-spec)."));
      none_lbl->setWordWrap(true);
      tbl_lay->addWidget(none_lbl);
    } else {
      auto* tbl = new QTableWidget(static_cast<int>(prj_report.items.size()), 5);
      tbl->setHorizontalHeaderLabels({QStringLiteral("ID"), QStringLiteral("Prod"),
                                      QStringLiteral("CRS"), QStringLiteral("WGS84"),
                                      QStringLiteral("Status")});
      tbl->verticalHeader()->setVisible(false);
      tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
      tbl->setSelectionMode(QAbstractItemView::NoSelection);
      tbl->setWordWrap(false);
      tbl->horizontalHeader()->setStretchLastSection(true);
      tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
      tbl->setColumnWidth(0, 50);
      tbl->setColumnWidth(1, 34);
      tbl->setColumnWidth(2, 48);
      tbl->setColumnWidth(3, 76);
      for (int r = 0; r < static_cast<int>(prj_report.items.size()); ++r) {
        const auto& a = prj_report.items[static_cast<std::size_t>(r)];
        const QString st = (a.eligibility == s100::ProjectedEligibility::Allowed)
                               ? QStringLiteral("ALLOWED")
                               : (a.eligibility == s100::ProjectedEligibility::PolicyRejected
                                      ? QStringLiteral("REJECTED")
                                      : QStringLiteral("UNSUPP"));
        QString wgs = QStringLiteral("N/A");
        if (a.conversion_ok) {
          if (a.item.kind == s100::ProjectedItemKind::Point) {
            wgs = QStringLiteral("%1,%2")
                      .arg(a.lat_deg, 0, 'f', 3)
                      .arg(a.lon_deg, 0, 'f', 3);
          } else {
            wgs = QStringLiteral("[%1,%2..%3,%4]")
                      .arg(a.wgs84_bounds.west, 0, 'f', 1)
                      .arg(a.wgs84_bounds.south, 0, 'f', 1)
                      .arg(a.wgs84_bounds.east, 0, 'f', 1)
                      .arg(a.wgs84_bounds.north, 0, 'f', 1);
          }
        }
        tbl->setItem(r, 0, new QTableWidgetItem(QString::fromStdString(a.item.id)));
        tbl->setItem(r, 1, new QTableWidgetItem(QString::fromStdString(a.item.product)));
        tbl->setItem(r, 2, new QTableWidgetItem(QString::fromStdString(a.crs.label)));
        tbl->setItem(r, 3, new QTableWidgetItem(wgs));
        tbl->setItem(r, 4, new QTableWidgetItem(st));
        tbl->setRowHeight(r, 22);
      }
      const int tbl_h = tbl->horizontalHeader()->sizeHint().height() +
                        23 * static_cast<int>(prj_report.items.size()) + 20;
      tbl->setFixedHeight(std::min(360, std::max(72, tbl_h)));
      tbl_lay->addWidget(tbl);
    }
    prj_cards_layout->addWidget(tbl_card);
    prj_cards_layout->addStretch();
    style_prj_panel();
  };
  auto relayout_prj_split = [split, layer_list, prj_panel]() {
    if (!prj_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = prj_panel->maximumWidth() < 10000 ? prj_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes;
    for (int k = 0; k < split->count(); ++k) sizes.append(0);
    if (sizes.size() >= 3) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int p_idx = split->indexOf(prj_panel);
      if (p_idx >= 0 && p_idx < sizes.size()) sizes[p_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(prj_close, &QPushButton::clicked, prj_panel,
                   [prj_panel]() { prj_panel->setVisible(false); });
  auto* prj_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+H")), &win);
  QObject::connect(prj_shortcut, &QShortcut::activated, prj_panel,
                   [prj_panel, refresh_prj_panel, relayout_prj_split, split]() {
                     const bool show = !prj_panel->isVisible();
                     if (show) refresh_prj_panel();
                     prj_panel->setVisible(show);
                     if (show) {
                       relayout_prj_split();
                       QTimer::singleShot(0, split, relayout_prj_split);
                     }
                   });
  auto style_df_panel = [&palette_name, df_panel, df_scroll, df_container]() {
    QColor bg, card_bg, table_bg, hdr_bg, fg, border;
    if (palette_name == QStringLiteral("Night")) {
      bg = QColor(14, 18, 24);
      card_bg = QColor(20, 26, 34);
      table_bg = QColor(16, 20, 28);
      hdr_bg = QColor(26, 34, 44);
      fg = QColor(205, 218, 232);
      border = QColor(48, 60, 76);
    } else if (palette_name == QStringLiteral("Dusk")) {
      bg = QColor(46, 56, 70);
      card_bg = QColor(56, 68, 84);
      table_bg = QColor(50, 62, 76);
      hdr_bg = QColor(64, 78, 96);
      fg = QColor(228, 236, 246);
      border = QColor(88, 104, 124);
    } else {
      bg = QColor(232, 240, 248);
      card_bg = QColor(246, 250, 254);
      table_bg = QColor(255, 255, 255);
      hdr_bg = QColor(214, 228, 244);
      fg = QColor(20, 30, 42);
      border = QColor(168, 186, 206);
    }
    const QString qss = QStringLiteral(
        "#df_panel { background-color: %1; color: %5; }"
        "#df_panel QLabel { color: %5; background: transparent; }"
        "#df_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#df_panel QScrollArea, #df_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#df_panel QFrame#df_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#df_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#df_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
                            .arg(bg.name(), card_bg.name(), table_bg.name(), hdr_bg.name(), fg.name(), border.name());
    df_panel->setStyleSheet(qss);
    QPalette dpal = df_panel->palette();
    dpal.setColor(QPalette::Window, bg);
    dpal.setColor(QPalette::Base, table_bg);
    dpal.setColor(QPalette::AlternateBase, card_bg);
    dpal.setColor(QPalette::Button, card_bg);
    dpal.setColor(QPalette::WindowText, fg);
    dpal.setColor(QPalette::Text, fg);
    dpal.setColor(QPalette::ButtonText, fg);
    df_panel->setPalette(dpal);
    df_scroll->setPalette(dpal);
    if (df_scroll->viewport()) {
      df_scroll->viewport()->setAutoFillBackground(true);
      df_scroll->viewport()->setPalette(dpal);
    }
    df_container->setAutoFillBackground(true);
    df_container->setPalette(dpal);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) df_panel->setStyle(fusion);
    for (QWidget* w : df_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(dpal);
    }
  };
  auto refresh_df_panel = [&df_report, df_summary, df_cards_layout, style_df_panel]() {
    while (df_cards_layout->count() > 0) {
      QLayoutItem* item = df_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    auto mode_str = [](s100::DualFuelWindowMode m) -> QString {
      switch (m) {
        case s100::DualFuelWindowMode::PureS101: return QStringLiteral("PURE_S101");
        case s100::DualFuelWindowMode::PureS57: return QStringLiteral("PURE_S57");
        case s100::DualFuelWindowMode::MixedDualFuel: return QStringLiteral("MIXED_DUAL_FUEL");
        case s100::DualFuelWindowMode::Empty: break;
      }
      return QStringLiteral("EMPTY");
    };
    const QString ms = mode_str(df_report.mode);
    df_summary->setText(
        QStringLiteral("Mode: %1 | S-101: %2 | S-57: %3")
            .arg(ms)
            .arg(df_report.s101_partition_count)
            .arg(df_report.s57_partition_count));

    // Section 1: Dual-Fuel Mode & Gating Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("df_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(4);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>Dual-Fuel Mode &amp; Gating Summary</b>")));
    auto* sum_lbl = new QLabel(
        QStringLiteral("Window Mode: %1<br>"
                       "Partitions: S-101=%2 | S-57=%3<br>"
                       "S-57 Deactivated Functions: %4<br>"
                       "Blocked Overlays (ESC/WLA): %5 | Non-Interacting: %6<br>"
                       "Shared Viewing Groups Synced: %7 (%8)")
            .arg(ms)
            .arg(df_report.s101_partition_count)
            .arg(df_report.s57_partition_count)
            .arg(df_report.s57_deactivated_function_count)
            .arg(df_report.blocked_overlay_count)
            .arg(df_report.non_interacting_overlay_count)
            .arg(df_report.all_shared_viewing_groups_synced ? QStringLiteral("YES") : QStringLiteral("NO"))
            .arg(df_report.shared_viewing_group_count));
    sum_lbl->setWordWrap(true);
    sum_lay->addWidget(sum_lbl);
    df_cards_layout->addWidget(sum_card);

    // Section 2: Governance Detail Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("df_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Governance Detail Table</b>")));

    struct Row { QString type; QString item; QString status; };
    std::vector<Row> rows;
    for (const auto& f : df_report.function_assessments) {
      QString st = QStringLiteral("ACTIVE");
      if (f.s57_status == s100::FunctionGateStatus::Deactivated) {
        st = QStringLiteral("DEACTIVATED");
      } else if (f.s101_status == s100::FunctionGateStatus::NotApplicable &&
                 f.s57_status == s100::FunctionGateStatus::Active) {
        st = QStringLiteral("S57-ONLY");
      } else if (!f.requested_enabled) {
        st = QStringLiteral("INACTIVE");
      }
      rows.push_back({QStringLiteral("FN"), QString::fromStdString(f.function_name), st});
    }
    for (const auto& o : df_report.overlay_assessments) {
      QString st = QStringLiteral("INTEROP");
      if (o.verdict == s100::OverlayVerdict::BlockedOverS57) {
        st = QStringLiteral("BLOCKED");
      } else if (o.verdict == s100::OverlayVerdict::NonInteractingOverlay) {
        st = QStringLiteral("NON-INTERACT");
      }
      rows.push_back({QStringLiteral("OV"),
                      QString::fromStdString(o.overlay.id + " (" + o.overlay.product + ")"), st});
    }
    for (const auto& v : df_report.viewing_group_assessments) {
      const QString st = (v.group.scope == s100::ViewingGroupScope::SharedS57AndS100)
                             ? QStringLiteral("SHARED")
                             : QStringLiteral("S100-ONLY");
      rows.push_back({QStringLiteral("VG"), QString::fromStdString(v.group.group_id), st});
    }

    if (rows.empty()) {
      auto* none_lbl = new QLabel(QStringLiteral("No dual-fuel scenario loaded (--dual-fuel-spec)."));
      none_lbl->setWordWrap(true);
      tbl_lay->addWidget(none_lbl);
    } else {
      auto* tbl = new QTableWidget(static_cast<int>(rows.size()), 3);
      tbl->setHorizontalHeaderLabels({QStringLiteral("Type"), QStringLiteral("Item"),
                                      QStringLiteral("Verdict")});
      tbl->verticalHeader()->setVisible(false);
      tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
      tbl->setSelectionMode(QAbstractItemView::NoSelection);
      tbl->setWordWrap(false);
      tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
      tbl->horizontalHeader()->setStretchLastSection(true);
      tbl->setColumnWidth(0, 34);
      tbl->setColumnWidth(1, 134);
      for (int r = 0; r < static_cast<int>(rows.size()); ++r) {
        tbl->setItem(r, 0, new QTableWidgetItem(rows[static_cast<std::size_t>(r)].type));
        tbl->setItem(r, 1, new QTableWidgetItem(rows[static_cast<std::size_t>(r)].item));
        tbl->setItem(r, 2, new QTableWidgetItem(rows[static_cast<std::size_t>(r)].status));
        tbl->setRowHeight(r, 22);
      }
      const int tbl_h = tbl->horizontalHeader()->sizeHint().height() +
                        23 * static_cast<int>(rows.size()) + 16;
      tbl->setFixedHeight(std::min(380, std::max(72, tbl_h)));
      tbl_lay->addWidget(tbl);
    }
    df_cards_layout->addWidget(tbl_card);
    df_cards_layout->addStretch();
    style_df_panel();
  };
  auto relayout_df_split = [split, layer_list, df_panel]() {
    if (!df_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = df_panel->maximumWidth() < 10000 ? df_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes;
    for (int k = 0; k < split->count(); ++k) sizes.append(0);
    if (sizes.size() >= 3) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int d_idx = split->indexOf(df_panel);
      if (d_idx >= 0 && d_idx < sizes.size()) sizes[d_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(df_close, &QPushButton::clicked, df_panel,
                   [df_panel]() { df_panel->setVisible(false); });
  auto* df_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+F")), &win);
  QObject::connect(df_shortcut, &QShortcut::activated, df_panel,
                   [df_panel, refresh_df_panel, relayout_df_split, split]() {
                     const bool show = !df_panel->isVisible();
                     if (show) refresh_df_panel();
                     df_panel->setVisible(show);
                     if (show) {
                       relayout_df_split();
                       QTimer::singleShot(0, split, relayout_df_split);
                     }
                   });
  auto style_lang_panel = [&palette_name, lang_panel, lang_scroll, lang_container]() {
    QColor bg, card_bg, table_bg, hdr_bg, fg, border;
    if (palette_name == QStringLiteral("Night")) {
      bg = QColor(14, 18, 24);
      card_bg = QColor(20, 26, 34);
      table_bg = QColor(16, 20, 28);
      hdr_bg = QColor(26, 34, 44);
      fg = QColor(205, 218, 232);
      border = QColor(48, 60, 76);
    } else if (palette_name == QStringLiteral("Dusk")) {
      bg = QColor(46, 56, 70);
      card_bg = QColor(56, 68, 84);
      table_bg = QColor(50, 62, 76);
      hdr_bg = QColor(64, 78, 96);
      fg = QColor(228, 236, 246);
      border = QColor(88, 104, 124);
    } else {
      bg = QColor(232, 240, 248);
      card_bg = QColor(246, 250, 254);
      table_bg = QColor(255, 255, 255);
      hdr_bg = QColor(214, 228, 244);
      fg = QColor(20, 30, 42);
      border = QColor(168, 186, 206);
    }
    const QString qss = QStringLiteral(
        "#lang_panel { background-color: %1; color: %5; }"
        "#lang_panel QLabel { color: %5; background: transparent; }"
        "#lang_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#lang_panel QScrollArea, #lang_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#lang_panel QFrame#lang_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#lang_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#lang_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
                            .arg(bg.name(), card_bg.name(), table_bg.name(), hdr_bg.name(), fg.name(), border.name());
    lang_panel->setStyleSheet(qss);
    QPalette lpal = lang_panel->palette();
    lpal.setColor(QPalette::Window, bg);
    lpal.setColor(QPalette::Base, table_bg);
    lpal.setColor(QPalette::AlternateBase, card_bg);
    lpal.setColor(QPalette::Button, card_bg);
    lpal.setColor(QPalette::WindowText, fg);
    lpal.setColor(QPalette::Text, fg);
    lpal.setColor(QPalette::ButtonText, fg);
    lang_panel->setPalette(lpal);
    lang_scroll->setPalette(lpal);
    if (lang_scroll->viewport()) {
      lang_scroll->viewport()->setAutoFillBackground(true);
      lang_scroll->viewport()->setPalette(lpal);
    }
    lang_container->setAutoFillBackground(true);
    lang_container->setPalette(lpal);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) lang_panel->setStyle(fusion);
    for (QWidget* w : lang_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(lpal);
    }
  };
  auto refresh_lang_panel = [&lang_report, lang_summary, lang_cards_layout, style_lang_panel]() {
    while (lang_cards_layout->count() > 0) {
      QLayoutItem* item = lang_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    QStringList pref_q;
    for (const auto& c : lang_report.normalized_settings.preferred_languages) {
      pref_q.append(QString::fromUtf8(c.c_str()));
    }
    const QString pref_str = pref_q.isEmpty() ? QStringLiteral("(none)") : pref_q.join(QStringLiteral(", "));
    const QString nat_str = lang_report.normalized_settings.national_language ? QStringLiteral("ON") : QStringLiteral("OFF");
    lang_summary->setText(
        QStringLiteral("PreferredLanguage: %1 | S-57 Nat: %2").arg(pref_str, nat_str));

    // Section 1: Language Settings & Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("lang_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(4);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>Language Settings &amp; Summary</b>")));
    auto* sum_lbl = new QLabel(
        QStringLiteral("PreferredLanguage (S-100): %1<br>"
                       "NationalLanguage (S-57 only): %2<br>"
                       "Features: %3 | Info Pref Matches: %4<br>"
                       "PREF_MATCH: %5 | USAGE1: %6 | FALLBACK: %7<br>"
                       "S57_NAT: %8 | S57_DEF: %9 | SUPP: %10")
            .arg(pref_str, nat_str)
            .arg(lang_report.assessments.size())
            .arg(lang_report.info_preferred_match_count)
            .arg(lang_report.preferred_match_count)
            .arg(lang_report.default_usage1_count)
            .arg(lang_report.fallback_count)
            .arg(lang_report.s57_national_count)
            .arg(lang_report.s57_default_count)
            .arg(lang_report.suppressed_count));
    sum_lbl->setWordWrap(true);
    sum_lay->addWidget(sum_lbl);
    lang_cards_layout->addWidget(sum_card);

    // Section 2: Resolved Feature Names & Info Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("lang_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Resolved Feature Names &amp; Info Table</b>")));

    if (lang_report.assessments.empty()) {
      auto* none_lbl = new QLabel(QStringLiteral("No language scenario loaded (--language-spec)."));
      none_lbl->setWordWrap(true);
      tbl_lay->addWidget(none_lbl);
    } else {
      auto src_tag = [](s100::NameMatchSource s) -> QString {
        switch (s) {
          case s100::NameMatchSource::PreferredMatch: return QStringLiteral("PREF_MATCH");
          case s100::NameMatchSource::DefaultUsage1: return QStringLiteral("USAGE1");
          case s100::NameMatchSource::FallbackFirstDisplayable: return QStringLiteral("FALLBACK");
          case s100::NameMatchSource::S57National: return QStringLiteral("S57_NAT");
          case s100::NameMatchSource::S57Default: return QStringLiteral("S57_DEF");
          case s100::NameMatchSource::SuppressedOrEmpty: return QStringLiteral("SUPP");
        }
        return QStringLiteral("SUPP");
      };
      const int n = static_cast<int>(lang_report.assessments.size());
      auto* tbl = new QTableWidget(n, 5);
      tbl->setHorizontalHeaderLabels({QStringLiteral("ID"), QStringLiteral("Prod"),
                                      QStringLiteral("Name"), QStringLiteral("Src"),
                                      QStringLiteral("Lang")});
      tbl->verticalHeader()->setVisible(false);
      tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
      tbl->setSelectionMode(QAbstractItemView::NoSelection);
      tbl->setWordWrap(false);
      tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
      tbl->horizontalHeader()->setStretchLastSection(true);
      tbl->setColumnWidth(0, 50);
      tbl->setColumnWidth(1, 36);
      tbl->setColumnWidth(2, 80);
      tbl->setColumnWidth(3, 66);
      tbl->setColumnWidth(4, 32);
      for (int r = 0; r < n; ++r) {
        const auto& a = lang_report.assessments[static_cast<std::size_t>(r)];
        const QString dname = a.resolved_name.display_name.empty()
                                  ? QStringLiteral("(suppressed)")
                                  : QString::fromUtf8(a.resolved_name.display_name.c_str());
        const QString lang_code = a.resolved_name.matched_language.empty()
                                      ? QStringLiteral("-")
                                      : QString::fromUtf8(a.resolved_name.matched_language.c_str());
        tbl->setItem(r, 0, new QTableWidgetItem(QString::fromUtf8(a.feature_id.c_str())));
        tbl->setItem(r, 1, new QTableWidgetItem(QString::fromUtf8(a.product.c_str())));
        tbl->setItem(r, 2, new QTableWidgetItem(dname));
        tbl->setItem(r, 3, new QTableWidgetItem(src_tag(a.resolved_name.source)));
        tbl->setItem(r, 4, new QTableWidgetItem(lang_code));
        tbl->setRowHeight(r, 22);
      }
      const int tbl_h = tbl->horizontalHeader()->sizeHint().height() + 23 * n + 16;
      tbl->setFixedHeight(std::min(380, std::max(72, tbl_h)));
      tbl_lay->addWidget(tbl);
    }
    lang_cards_layout->addWidget(tbl_card);
    lang_cards_layout->addStretch();
    style_lang_panel();
  };
  auto relayout_lang_split = [split, layer_list, lang_panel]() {
    if (!lang_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = lang_panel->maximumWidth() < 10000 ? lang_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes;
    for (int k = 0; k < split->count(); ++k) sizes.append(0);
    if (sizes.size() >= 3) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int l_idx = split->indexOf(lang_panel);
      if (l_idx >= 0 && l_idx < sizes.size()) sizes[l_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(lang_close, &QPushButton::clicked, lang_panel,
                   [lang_panel]() { lang_panel->setVisible(false); });
  auto* lang_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+N")), &win);
  QObject::connect(lang_shortcut, &QShortcut::activated, lang_panel,
                   [lang_panel, refresh_lang_panel, relayout_lang_split, split]() {
                     const bool show = !lang_panel->isVisible();
                     if (show) refresh_lang_panel();
                     lang_panel->setVisible(show);
                     if (show) {
                       relayout_lang_split();
                       QTimer::singleShot(0, split, relayout_lang_split);
                     }
                   });
  auto style_op_panel = [&palette_name, op_panel, op_scroll, op_container]() {
    QColor bg, card_bg, table_bg, hdr_bg, fg, border;
    if (palette_name == QStringLiteral("Night")) {
      bg = QColor(14, 18, 24);
      card_bg = QColor(20, 26, 34);
      table_bg = QColor(16, 20, 28);
      hdr_bg = QColor(26, 34, 44);
      fg = QColor(205, 218, 232);
      border = QColor(48, 60, 76);
    } else if (palette_name == QStringLiteral("Dusk")) {
      bg = QColor(46, 56, 70);
      card_bg = QColor(56, 68, 84);
      table_bg = QColor(50, 62, 76);
      hdr_bg = QColor(64, 78, 96);
      fg = QColor(228, 236, 246);
      border = QColor(88, 104, 124);
    } else {
      bg = QColor(232, 240, 248);
      card_bg = QColor(246, 250, 254);
      table_bg = QColor(255, 255, 255);
      hdr_bg = QColor(214, 228, 244);
      fg = QColor(20, 30, 42);
      border = QColor(168, 186, 206);
    }
    const QString qss = QStringLiteral(
        "#op_panel { background-color: %1; color: %5; }"
        "#op_panel QLabel { color: %5; background: transparent; }"
        "#op_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#op_panel QScrollArea, #op_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#op_panel QFrame#op_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#op_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#op_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
                            .arg(bg.name(), card_bg.name(), table_bg.name(), hdr_bg.name(), fg.name(), border.name());
    op_panel->setStyleSheet(qss);
    QPalette opal = op_panel->palette();
    opal.setColor(QPalette::Window, bg);
    opal.setColor(QPalette::Base, table_bg);
    opal.setColor(QPalette::AlternateBase, card_bg);
    opal.setColor(QPalette::Button, card_bg);
    opal.setColor(QPalette::WindowText, fg);
    opal.setColor(QPalette::Text, fg);
    opal.setColor(QPalette::ButtonText, fg);
    op_panel->setPalette(opal);
    op_scroll->setPalette(opal);
    if (op_scroll->viewport()) {
      op_scroll->viewport()->setAutoFillBackground(true);
      op_scroll->viewport()->setPalette(opal);
    }
    op_container->setAutoFillBackground(true);
    op_container->setPalette(opal);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) op_panel->setStyle(fusion);
    for (QWidget* w : op_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(opal);
    }
  };
  auto refresh_op_panel = [&op_report, op_summary, op_cards_layout, style_op_panel]() {
    while (op_cards_layout->count() > 0) {
      QLayoutItem* item = op_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    op_summary->setText(
        QStringLiteral("Official: %1 | Non-Off: %2 | Rej: %3")
            .arg(op_report.official_count)
            .arg(op_report.non_official_count)
            .arg(op_report.rejected_count));

    // Section 1: Trust & Radar Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("op_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(4);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>Trust &amp; Radar Summary</b>")));
    auto* sum_lbl = new QLabel(
        QStringLiteral("Official: %1 | Non-Official: %2 | Rejected: %3<br>"
                       "Remove Non-Official: %4<br>"
                       "RadarOverlay: %5 | Pos-Adjust Override: %6<br>"
                       "Priority Inversions: %7<br>"
                       "Notes: Mariner=Orange | Manufacturer=Yellow")
            .arg(op_report.official_count)
            .arg(op_report.non_official_count)
            .arg(op_report.rejected_count)
            .arg(op_report.config.remove_non_official ? QStringLiteral("ON") : QStringLiteral("OFF"))
            .arg(op_report.config.radar_overlay ? QStringLiteral("ON") : QStringLiteral("OFF"))
            .arg(op_report.config.radar_priority_override ? QStringLiteral("ON") : QStringLiteral("OFF"))
            .arg(op_report.inversions.size()));
    sum_lbl->setWordWrap(true);
    sum_lay->addWidget(sum_lbl);
    op_cards_layout->addWidget(sum_card);

    // Section 2: Resources & Priority Stack Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("op_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Resources &amp; Priority Stack Table</b>")));

    struct Row { QString id; QString cls; QString role_p; QString radar; };
    std::vector<Row> rows;
    for (const auto& r : op_report.resource_assessments) {
      QString cls = QStringLiteral("REJECTED");
      if (r.verdict == s100::OfficialTrustVerdict::Official) {
        cls = QStringLiteral("OFFICIAL");
      } else if (r.verdict == s100::OfficialTrustVerdict::NonOfficial) {
        cls = QStringLiteral("NON-OFF [CHCRID01]");
      }
      const QString st = r.spec.cert_st.empty() ? QStringLiteral("-") : QString::fromUtf8(r.spec.cert_st.c_str());
      const QString prov = r.removed_by_filter ? QStringLiteral("REMOVED")
                                               : QString::fromUtf8(r.provenance_tag.c_str());
      rows.push_back({QString::fromUtf8(r.spec.id.c_str()), cls, st, prov});
    }
    for (const auto& pl : op_report.canonical_draw_stack) {
      QString rpos = QStringLiteral("Off");
      switch (pl.radar_placement) {
        case s100::RadarPlacement::RadarOff: rpos = QStringLiteral("Off"); break;
        case s100::RadarPlacement::BelowRadar: rpos = QStringLiteral("Below Radar"); break;
        case s100::RadarPlacement::RadarPlane: rpos = QStringLiteral("RADAR"); break;
        case s100::RadarPlacement::AboveRadar: rpos = QStringLiteral("Above Radar"); break;
        case s100::RadarPlacement::BelowRadarElevated: rpos = QStringLiteral("Below (Elev)"); break;
      }
      rows.push_back({QString::fromUtf8(pl.spec.id.c_str()),
                      QString::fromUtf8(pl.spec.label.c_str()),
                      QStringLiteral("P%1").arg(static_cast<int>(pl.spec.priority_layer)),
                      rpos});
    }

    if (rows.empty()) {
      auto* none_lbl = new QLabel(QStringLiteral("No scenario loaded (--official-priority-spec)."));
      none_lbl->setWordWrap(true);
      tbl_lay->addWidget(none_lbl);
    } else {
      const int n = static_cast<int>(rows.size());
      auto* tbl = new QTableWidget(n, 4);
      tbl->setHorizontalHeaderLabels({QStringLiteral("ID"), QStringLiteral("Class"),
                                      QStringLiteral("Role/P"), QStringLiteral("Radar/Status")});
      tbl->verticalHeader()->setVisible(false);
      tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
      tbl->setSelectionMode(QAbstractItemView::NoSelection);
      tbl->setWordWrap(false);
      tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
      tbl->horizontalHeader()->setStretchLastSection(true);
      tbl->setColumnWidth(0, 56);
      tbl->setColumnWidth(1, 86);
      tbl->setColumnWidth(2, 48);
      tbl->setColumnWidth(3, 76);
      for (int r = 0; r < n; ++r) {
        const auto& row = rows[static_cast<std::size_t>(r)];
        tbl->setItem(r, 0, new QTableWidgetItem(row.id));
        tbl->setItem(r, 1, new QTableWidgetItem(row.cls));
        tbl->setItem(r, 2, new QTableWidgetItem(row.role_p));
        tbl->setItem(r, 3, new QTableWidgetItem(row.radar));
        tbl->setRowHeight(r, 22);
      }
      const int tbl_h = tbl->horizontalHeader()->sizeHint().height() + 23 * n + 16;
      tbl->setFixedHeight(std::min(380, std::max(72, tbl_h)));
      tbl_lay->addWidget(tbl);
    }
    op_cards_layout->addWidget(tbl_card);
    op_cards_layout->addStretch();
    style_op_panel();
  };
  auto relayout_op_split = [split, layer_list, op_panel]() {
    if (!op_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = op_panel->maximumWidth() < 10000 ? op_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes;
    for (int k = 0; k < split->count(); ++k) sizes.append(0);
    if (sizes.size() >= 3) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int o_idx = split->indexOf(op_panel);
      if (o_idx >= 0 && o_idx < sizes.size()) sizes[o_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(op_close, &QPushButton::clicked, op_panel,
                   [op_panel]() { op_panel->setVisible(false); });
  auto* op_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+I")), &win);
  QObject::connect(op_shortcut, &QShortcut::activated, op_panel,
                   [op_panel, refresh_op_panel, relayout_op_split, split]() {
                     const bool show = !op_panel->isVisible();
                     if (show) refresh_op_panel();
                     op_panel->setVisible(show);
                     if (show) {
                       relayout_op_split();
                       QTimer::singleShot(0, split, relayout_op_split);
                     }
                   });
  auto style_dl_panel = [&palette_name, dl_panel, dl_scroll, dl_container]() {
    QColor bg, card_bg, table_bg, hdr_bg, fg, border;
    if (palette_name == QStringLiteral("Night")) {
      bg = QColor(14, 18, 24);
      card_bg = QColor(20, 26, 34);
      table_bg = QColor(16, 20, 28);
      hdr_bg = QColor(26, 34, 44);
      fg = QColor(205, 218, 232);
      border = QColor(48, 60, 76);
    } else if (palette_name == QStringLiteral("Dusk")) {
      bg = QColor(46, 56, 70);
      card_bg = QColor(56, 68, 84);
      table_bg = QColor(50, 62, 76);
      hdr_bg = QColor(64, 78, 96);
      fg = QColor(228, 236, 246);
      border = QColor(88, 104, 124);
    } else {
      bg = QColor(232, 240, 248);
      card_bg = QColor(246, 250, 254);
      table_bg = QColor(255, 255, 255);
      hdr_bg = QColor(214, 228, 244);
      fg = QColor(20, 30, 42);
      border = QColor(168, 186, 206);
    }
    const QString qss = QStringLiteral(
        "#dl_panel { background-color: %1; color: %5; }"
        "#dl_panel QLabel { color: %5; background: transparent; }"
        "#dl_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#dl_panel QScrollArea, #dl_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#dl_panel QFrame#dl_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#dl_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#dl_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
                            .arg(bg.name(), card_bg.name(), table_bg.name(), hdr_bg.name(), fg.name(), border.name());
    dl_panel->setStyleSheet(qss);
    QPalette dpal = dl_panel->palette();
    dpal.setColor(QPalette::Window, bg);
    dpal.setColor(QPalette::Base, table_bg);
    dpal.setColor(QPalette::AlternateBase, card_bg);
    dpal.setColor(QPalette::Button, card_bg);
    dpal.setColor(QPalette::WindowText, fg);
    dpal.setColor(QPalette::Text, fg);
    dpal.setColor(QPalette::ButtonText, fg);
    dl_panel->setPalette(dpal);
    dl_scroll->setPalette(dpal);
    if (dl_scroll->viewport()) {
      dl_scroll->viewport()->setAutoFillBackground(true);
      dl_scroll->viewport()->setPalette(dpal);
    }
    dl_container->setAutoFillBackground(true);
    dl_container->setPalette(dpal);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) dl_panel->setStyle(fusion);
    for (QWidget* w : dl_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(dpal);
    }
  };
  auto refresh_dl_panel = [&dl_report, dl_summary, dl_cards_layout, style_dl_panel]() {
    while (dl_cards_layout->count() > 0) {
      QLayoutItem* item = dl_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    const QString pct = QString::number(dl_report.enc_coverage_ratio * 100.0, 'f', 1);
    dl_summary->setText(
        QStringLiteral("ENC: %1% | NONHODAT: %2 | Non-ENC: %3")
            .arg(pct)
            .arg(dl_report.nonhodat_boundaries.size())
            .arg(dl_report.non_enc_assessments.size()));

    // Section 1: ENC Coverage & Indications Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("dl_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(4);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>ENC Coverage &amp; Indications Summary</b>")));
    auto* sum_lbl = new QLabel(
        QStringLiteral("ENC Coverage: %1% | NODATA03/NODTA: %2<br>"
                       "No ENC Available: %3<br>"
                       "Refer to official chart: %4<br>"
                       "NONHODAT: %5 (Reversed: %6)<br>"
                       "§12.5.3 All-or-None: %7 (Collisions: %8)")
            .arg(pct)
            .arg(dl_report.nodata_fill_active ? QStringLiteral("ACTIVE") : QStringLiteral("OFF"))
            .arg(dl_report.indication_no_enc_available ? QStringLiteral("ACTIVE") : QStringLiteral("OFF"))
            .arg(dl_report.indication_refer_to_official ? QStringLiteral("ACTIVE") : QStringLiteral("OFF"))
            .arg(dl_report.nonhodat_boundaries.size())
            .arg(dl_report.reversed_boundary_count)
            .arg(dl_report.all_or_none_consistent ? QStringLiteral("CONSISTENT") : QStringLiteral("CONFLICT"))
            .arg(dl_report.visual_style_collisions));
    sum_lbl->setWordWrap(true);
    sum_lay->addWidget(sum_lbl);
    dl_cards_layout->addWidget(sum_card);

    // Section 2: Product Limits & Toggles Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("dl_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Product Limits &amp; Toggles Table</b>")));

    struct Row { QString prod; QString style; QString nd; QString no; QString fill; };
    std::vector<Row> rows;
    rows.push_back({QStringLiteral("S-101"),
                    dl_report.nodata_fill_active ? QStringLiteral("NODATA03") : QStringLiteral("FULL"),
                    dl_report.nodata_fill_active ? QStringLiteral("ON") : QStringLiteral("OFF"),
                    dl_report.nonhodat_boundaries.empty() ? QStringLiteral("OFF") : QStringLiteral("NONHO"),
                    QStringLiteral("-")});
    for (const auto& a : dl_report.non_enc_assessments) {
      QString short_tok = QString::fromUtf8(a.visual_style_token.c_str());
      if (short_tok.startsWith(QStringLiteral("LIM_"))) short_tok = short_tok.mid(4);
      rows.push_back({QString::fromUtf8(a.spec.product.c_str()),
                      short_tok,
                      a.emit_no_data_limit ? QStringLiteral("ON") : QStringLiteral("OFF"),
                      a.emit_non_official_boundary ? QStringLiteral("ON") : QStringLiteral("OFF"),
                      a.interior_fill_ignored ? QStringLiteral("EXEMPT") : QStringLiteral("-")});
    }

    const int n = static_cast<int>(rows.size());
    auto* tbl = new QTableWidget(n, 5);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Prod"), QStringLiteral("Style"),
                                    QStringLiteral("NoData"), QStringLiteral("NonOff"),
                                    QStringLiteral("FillEx")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(false);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    tbl->horizontalHeader()->setStretchLastSection(true);
    tbl->setColumnWidth(0, 44);
    tbl->setColumnWidth(1, 96);
    tbl->setColumnWidth(2, 42);
    tbl->setColumnWidth(3, 42);
    tbl->setColumnWidth(4, 42);
    for (int r = 0; r < n; ++r) {
      const auto& row = rows[static_cast<std::size_t>(r)];
      tbl->setItem(r, 0, new QTableWidgetItem(row.prod));
      tbl->setItem(r, 1, new QTableWidgetItem(row.style));
      tbl->setItem(r, 2, new QTableWidgetItem(row.nd));
      tbl->setItem(r, 3, new QTableWidgetItem(row.no));
      tbl->setItem(r, 4, new QTableWidgetItem(row.fill));
      tbl->setRowHeight(r, 22);
    }
    const int tbl_h = tbl->horizontalHeader()->sizeHint().height() + 23 * n + 16;
    tbl->setFixedHeight(std::min(360, std::max(72, tbl_h)));
    tbl_lay->addWidget(tbl);
    dl_cards_layout->addWidget(tbl_card);
    dl_cards_layout->addStretch();
    style_dl_panel();
  };
  auto relayout_dl_split = [split, layer_list, dl_panel]() {
    if (!dl_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = dl_panel->maximumWidth() < 10000 ? dl_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes;
    for (int k = 0; k < split->count(); ++k) sizes.append(0);
    if (sizes.size() >= 3) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int d_idx = split->indexOf(dl_panel);
      if (d_idx >= 0 && d_idx < sizes.size()) sizes[d_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(dl_close, &QPushButton::clicked, dl_panel,
                   [dl_panel]() { dl_panel->setVisible(false); });
  auto* dl_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+B")), &win);
  QObject::connect(dl_shortcut, &QShortcut::activated, dl_panel,
                   [dl_panel, refresh_dl_panel, relayout_dl_split, split]() {
                     const bool show = !dl_panel->isVisible();
                     if (show) refresh_dl_panel();
                     dl_panel->setVisible(show);
                     if (show) {
                       relayout_dl_split();
                       QTimer::singleShot(0, split, relayout_dl_split);
                     }
                   });
  auto style_pg_panel = [&palette_name, pg_panel, pg_scroll, pg_container]() {
    QColor bg, card_bg, table_bg, hdr_bg, fg, border;
    if (palette_name == QStringLiteral("Night")) {
      bg = QColor(14, 18, 24);
      card_bg = QColor(20, 26, 34);
      table_bg = QColor(16, 20, 28);
      hdr_bg = QColor(26, 34, 44);
      fg = QColor(205, 218, 232);
      border = QColor(48, 60, 76);
    } else if (palette_name == QStringLiteral("Dusk")) {
      bg = QColor(46, 56, 70);
      card_bg = QColor(56, 68, 84);
      table_bg = QColor(50, 62, 76);
      hdr_bg = QColor(64, 78, 96);
      fg = QColor(228, 236, 246);
      border = QColor(88, 104, 124);
    } else {
      bg = QColor(232, 240, 248);
      card_bg = QColor(246, 250, 254);
      table_bg = QColor(255, 255, 255);
      hdr_bg = QColor(214, 228, 244);
      fg = QColor(20, 30, 42);
      border = QColor(168, 186, 206);
    }
    const QString qss = QStringLiteral(
        "#pg_panel { background-color: %1; color: %5; }"
        "#pg_panel QLabel { color: %5; background: transparent; }"
        "#pg_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#pg_panel QScrollArea, #pg_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#pg_panel QFrame#pg_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#pg_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#pg_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
                            .arg(bg.name(), card_bg.name(), table_bg.name(), hdr_bg.name(), fg.name(), border.name());
    pg_panel->setStyleSheet(qss);
    QPalette ppal = pg_panel->palette();
    ppal.setColor(QPalette::Window, bg);
    ppal.setColor(QPalette::Base, table_bg);
    ppal.setColor(QPalette::AlternateBase, card_bg);
    ppal.setColor(QPalette::Button, card_bg);
    ppal.setColor(QPalette::WindowText, fg);
    ppal.setColor(QPalette::Text, fg);
    ppal.setColor(QPalette::ButtonText, fg);
    pg_panel->setPalette(ppal);
    pg_scroll->setPalette(ppal);
    if (pg_scroll->viewport()) {
      pg_scroll->viewport()->setAutoFillBackground(true);
      pg_scroll->viewport()->setPalette(ppal);
    }
    pg_container->setAutoFillBackground(true);
    pg_container->setPalette(ppal);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) pg_panel->setStyle(fusion);
    for (QWidget* w : pg_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(ppal);
    }
  };
  auto refresh_pg_panel = [&pg_report, pg_summary, pg_cards_layout, style_pg_panel]() {
    while (pg_cards_layout->count() > 0) {
      QLayoutItem* item = pg_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    pg_summary->setText(
        QStringLiteral("Visible: %1 | Excl: %2 | Merged: %3")
            .arg(pg_report.visible_feature_count)
            .arg(pg_report.excluded_feature_count)
            .arg(pg_report.merged_group_count));

    // Section 1: Pick Rules & Hover Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("pg_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(4);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>Pick Rules &amp; Hover Summary</b>")));
    const QString hover_txt = pg_report.hover_over_summary.empty()
                                  ? QStringLiteral("(off)")
                                  : QString::fromUtf8(pg_report.hover_over_summary.c_str());
    auto* sum_lbl = new QLabel(
        QStringLiteral("Visible: %1 | Excluded: %2 | Merged: %3<br>"
                       "Private Stripped: %4 | FC Desc: %5<br>"
                       "Hover-Over: %6<br>"
                       "Hover: %7")
            .arg(pg_report.visible_feature_count)
            .arg(pg_report.excluded_feature_count)
            .arg(pg_report.merged_group_count)
            .arg(pg_report.stripped_private_attribute_count)
            .arg(pg_report.config.show_fc_descriptions ? QStringLiteral("ON") : QStringLiteral("OFF"))
            .arg(pg_report.hover_over_active ? QStringLiteral("ON") : QStringLiteral("OFF"))
            .arg(hover_txt.toHtmlEscaped()));
    sum_lbl->setWordWrap(true);
    sum_lay->addWidget(sum_lbl);
    pg_cards_layout->addWidget(sum_card);

    // Section 2: Sorted Pick Report Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("pg_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Sorted Pick Report Table</b>")));

    const int n = static_cast<int>(pg_report.entries.size());
    if (n == 0) {
      auto* none_lbl = new QLabel(QStringLiteral("No scenario loaded (--pick-governance-spec)."));
      none_lbl->setWordWrap(true);
      tbl_lay->addWidget(none_lbl);
    } else {
      auto* tbl = new QTableWidget(n, 4);
      tbl->setHorizontalHeaderLabels({QStringLiteral("Prio"), QStringLiteral("Feature"),
                                      QStringLiteral("Value"), QStringLiteral("Flags")});
      tbl->verticalHeader()->setVisible(false);
      tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
      tbl->setSelectionMode(QAbstractItemView::NoSelection);
      tbl->setWordWrap(false);
      tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
      tbl->horizontalHeader()->setStretchLastSection(true);
      tbl->setColumnWidth(0, 44);
      tbl->setColumnWidth(1, 86);
      tbl->setColumnWidth(2, 74);
      tbl->setColumnWidth(3, 62);
      for (int r = 0; r < n; ++r) {
        const auto& e = pg_report.entries[static_cast<std::size_t>(r)];
        const QString prio = QStringLiteral("P%1/%2")
                                 .arg(e.effective_display_plane_order)
                                 .arg(e.effective_drawing_priority);
        const QString fname = e.member_display_names.empty()
                                  ? QString::fromUtf8(e.primary_id.c_str())
                                  : QString::fromUtf8(e.member_display_names.front().c_str());
        const QString val = e.attributes.empty()
                                ? QStringLiteral("-")
                                : QString::fromUtf8(e.attributes.front().formatted_value.c_str());
        QStringList fl;
        if (e.is_merged) fl << QStringLiteral("MRG");
        if (e.has_no_symbol) fl << QStringLiteral("NS");
        if (!e.associations.empty()) fl << QStringLiteral("A:%1").arg(e.associations.size());
        if (!e.spatial_attributes.empty()) fl << QStringLiteral("S:%1").arg(e.spatial_attributes.size());
        const QString flags = fl.isEmpty() ? QStringLiteral("-") : fl.join(QStringLiteral(" "));
        tbl->setItem(r, 0, new QTableWidgetItem(prio));
        tbl->setItem(r, 1, new QTableWidgetItem(fname));
        tbl->setItem(r, 2, new QTableWidgetItem(val));
        tbl->setItem(r, 3, new QTableWidgetItem(flags));
        tbl->setRowHeight(r, 22);
      }
      const int tbl_h = tbl->horizontalHeader()->sizeHint().height() + 23 * n + 16;
      tbl->setFixedHeight(std::min(360, std::max(72, tbl_h)));
      tbl_lay->addWidget(tbl);
    }
    pg_cards_layout->addWidget(tbl_card);
    pg_cards_layout->addStretch();
    style_pg_panel();
  };
  auto relayout_pg_split = [split, layer_list, pg_panel]() {
    if (!pg_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = pg_panel->maximumWidth() < 10000 ? pg_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes;
    for (int k = 0; k < split->count(); ++k) sizes.append(0);
    if (sizes.size() >= 3) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int p_idx = split->indexOf(pg_panel);
      if (p_idx >= 0 && p_idx < sizes.size()) sizes[p_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(pg_close, &QPushButton::clicked, pg_panel,
                   [pg_panel]() { pg_panel->setVisible(false); });
  auto* pg_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+Q")), &win);
  QObject::connect(pg_shortcut, &QShortcut::activated, pg_panel,
                   [pg_panel, refresh_pg_panel, relayout_pg_split, split]() {
                     const bool show = !pg_panel->isVisible();
                     if (show) refresh_pg_panel();
                     pg_panel->setVisible(show);
                     if (show) {
                       relayout_pg_split();
                       QTimer::singleShot(0, split, relayout_pg_split);
                     }
                   });
  auto style_wlar_panel = [&palette_name, wlar_panel, wlar_scroll, wlar_container]() {
    QColor bg, card_bg, table_bg, hdr_bg, fg, border;
    if (palette_name == QStringLiteral("Night")) {
      bg = QColor(14, 18, 24);
      card_bg = QColor(20, 26, 34);
      table_bg = QColor(16, 20, 28);
      hdr_bg = QColor(26, 34, 44);
      fg = QColor(205, 218, 232);
      border = QColor(48, 60, 76);
    } else if (palette_name == QStringLiteral("Dusk")) {
      bg = QColor(46, 56, 70);
      card_bg = QColor(56, 68, 84);
      table_bg = QColor(50, 62, 76);
      hdr_bg = QColor(64, 78, 96);
      fg = QColor(228, 236, 246);
      border = QColor(88, 104, 124);
    } else {
      bg = QColor(232, 240, 248);
      card_bg = QColor(246, 250, 254);
      table_bg = QColor(255, 255, 255);
      hdr_bg = QColor(214, 228, 244);
      fg = QColor(20, 30, 42);
      border = QColor(168, 186, 206);
    }
    const QString qss = QStringLiteral(
        "#wlar_panel { background-color: %1; color: %5; }"
        "#wlar_panel QLabel { color: %5; background: transparent; }"
        "#wlar_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#wlar_panel QScrollArea, #wlar_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#wlar_panel QFrame#wlar_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#wlar_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#wlar_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
                            .arg(bg.name(), card_bg.name(), table_bg.name(), hdr_bg.name(), fg.name(), border.name());
    wlar_panel->setStyleSheet(qss);
    QPalette wpal = wlar_panel->palette();
    wpal.setColor(QPalette::Window, bg);
    wpal.setColor(QPalette::Base, table_bg);
    wpal.setColor(QPalette::AlternateBase, card_bg);
    wpal.setColor(QPalette::Button, card_bg);
    wpal.setColor(QPalette::WindowText, fg);
    wpal.setColor(QPalette::Text, fg);
    wpal.setColor(QPalette::ButtonText, fg);
    wlar_panel->setPalette(wpal);
    wlar_scroll->setPalette(wpal);
    if (wlar_scroll->viewport()) {
      wlar_scroll->viewport()->setAutoFillBackground(true);
      wlar_scroll->viewport()->setPalette(wpal);
    }
    wlar_container->setAutoFillBackground(true);
    wlar_container->setPalette(wpal);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) wlar_panel->setStyle(fusion);
    for (QWidget* w : wlar_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(wpal);
    }
  };
  auto refresh_wlar_panel = [&wlar_report, wlar_summary, wlar_cards_layout, style_wlar_panel]() {
    while (wlar_cards_layout->count() > 0) {
      QLayoutItem* item = wlar_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    wlar_summary->setText(
        QStringLiteral("DEPWL: %1 | Overlap: %2 | S-101: %3")
            .arg(wlar_report.depwl_cells.size())
            .arg(wlar_report.overlap_resolved_count)
            .arg(wlar_report.s101_adjustments.size()));

    // Section 1: Route WLA Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("wlar_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(4);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>Route WLA Summary</b>")));
    const QString mode_s =
        (wlar_report.config.route_mode == s100::WlaRouteMode::Planned)
            ? QStringLiteral("Planned")
            : QStringLiteral("Monitored");
    const QString ind_s = QString::fromUtf8(wlar_report.permanent_wla_indication.c_str());
    const QString caut_s = wlar_report.off_schedule_caution ? QStringLiteral("ACTIVE") : QStringLiteral("OFF");
    const QString dat_s = wlar_report.incompatible_vertical_datums_notified
                              ? QStringLiteral("Incompatible vertical datums")
                              : QStringLiteral("OK");
    const QString leg_s = QString::fromUtf8(wlar_report.legend_vertical_datum_summary.c_str());
    auto* sum_lbl = new QLabel(
        QStringLiteral("Mode: %1 | DEPWL: %2 (Overlap: %3)<br>"
                       "%4<br>"
                       "Off-Schedule Caution: %5<br>"
                       "Vertical Datums: %6<br>"
                       "Legend: %7")
            .arg(mode_s)
            .arg(wlar_report.depwl_cells.size())
            .arg(wlar_report.overlap_resolved_count)
            .arg(ind_s.toHtmlEscaped())
            .arg(caut_s)
            .arg(dat_s)
            .arg(leg_s.toHtmlEscaped()));
    sum_lbl->setWordWrap(true);
    sum_lay->addWidget(sum_lbl);
    wlar_cards_layout->addWidget(sum_card);

    // Section 2: S-101 Adjusted Features Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("wlar_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>S-101 Adjusted Features Table</b>")));

    const int n = static_cast<int>(wlar_report.s101_adjustments.size());
    if (n == 0) {
      auto* none_lbl = new QLabel(QStringLiteral("No scenario loaded (--wla-route-spec)."));
      none_lbl->setWordWrap(true);
      tbl_lay->addWidget(none_lbl);
    } else {
      auto* tbl = new QTableWidget(n, 4);
      tbl->setHorizontalHeaderLabels({QStringLiteral("Feature"), QStringLiteral("Attr"),
                                      QStringLiteral("Orig->Adj"), QStringLiteral("Src")});
      tbl->verticalHeader()->setVisible(false);
      tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
      tbl->setSelectionMode(QAbstractItemView::NoSelection);
      tbl->setWordWrap(false);
      tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
      tbl->horizontalHeader()->setStretchLastSection(true);
      tbl->setColumnWidth(0, 74);
      tbl->setColumnWidth(1, 54);
      tbl->setColumnWidth(2, 68);
      tbl->setColumnWidth(3, 70);
      for (int r = 0; r < n; ++r) {
        const auto& a = wlar_report.s101_adjustments[static_cast<std::size_t>(r)];
        QString ak = QStringLiteral("Sounding");
        switch (a.attr_kind) {
          case s100::S101AdjustedAttrKind::ValueOfSounding: ak = QStringLiteral("Sounding"); break;
          case s100::S101AdjustedAttrKind::DepthRangeMinimumValue: ak = QStringLiteral("DepthMin"); break;
          case s100::S101AdjustedAttrKind::Height: ak = QStringLiteral("Height"); break;
          case s100::S101AdjustedAttrKind::VerticalClearanceValue: ak = QStringLiteral("Clearance"); break;
        }
        const QString vals = QStringLiteral("%1->%2m")
                                 .arg(QString::number(a.original_value_m, 'f', 1))
                                 .arg(QString::number(a.adjusted_value_m, 'f', 1));
        QString src_tag = QStringLiteral("S-101");
        if (a.datum_incompatible) src_tag = QStringLiteral("INCOMPAT");
        else if (a.used_wla) src_tag = QStringLiteral("WLA %1").arg(QString::fromUtf8(a.vertical_datum.c_str()));
        else if (a.used_s102_only) src_tag = QStringLiteral("S-102");
        tbl->setItem(r, 0, new QTableWidgetItem(QString::fromUtf8(a.feature_name.c_str())));
        tbl->setItem(r, 1, new QTableWidgetItem(ak));
        tbl->setItem(r, 2, new QTableWidgetItem(vals));
        tbl->setItem(r, 3, new QTableWidgetItem(src_tag));
        tbl->setRowHeight(r, 22);
      }
      const int tbl_h = tbl->horizontalHeader()->sizeHint().height() + 23 * n + 16;
      tbl->setFixedHeight(std::min(360, std::max(72, tbl_h)));
      tbl_lay->addWidget(tbl);
    }
    wlar_cards_layout->addWidget(tbl_card);
    wlar_cards_layout->addStretch();
    style_wlar_panel();
  };
  auto relayout_wlar_split = [split, layer_list, wlar_panel]() {
    if (!wlar_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = wlar_panel->maximumWidth() < 10000 ? wlar_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes;
    for (int k = 0; k < split->count(); ++k) sizes.append(0);
    if (sizes.size() >= 3) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int w_idx = split->indexOf(wlar_panel);
      if (w_idx >= 0 && w_idx < sizes.size()) sizes[w_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(wlar_close, &QPushButton::clicked, wlar_panel,
                   [wlar_panel]() { wlar_panel->setVisible(false); });
  auto* wlar_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+W")), &win);
  QObject::connect(wlar_shortcut, &QShortcut::activated, wlar_panel,
                   [wlar_panel, refresh_wlar_panel, relayout_wlar_split, split]() {
                     const bool show = !wlar_panel->isVisible();
                     if (show) refresh_wlar_panel();
                     wlar_panel->setVisible(show);
                     if (show) {
                       relayout_wlar_split();
                       QTimer::singleShot(0, split, relayout_wlar_split);
                     }
                   });
  auto style_cae_panel = [&palette_name, cae_panel, cae_scroll, cae_container]() {
    QColor bg, card_bg, table_bg, hdr_bg, fg, border;
    if (palette_name == QStringLiteral("Night")) {
      bg = QColor(14, 18, 24);
      card_bg = QColor(20, 26, 34);
      table_bg = QColor(16, 20, 28);
      hdr_bg = QColor(26, 34, 44);
      fg = QColor(205, 218, 232);
      border = QColor(48, 60, 76);
    } else if (palette_name == QStringLiteral("Dusk")) {
      bg = QColor(46, 56, 70);
      card_bg = QColor(56, 68, 84);
      table_bg = QColor(50, 62, 76);
      hdr_bg = QColor(64, 78, 96);
      fg = QColor(228, 236, 246);
      border = QColor(88, 104, 124);
    } else {
      bg = QColor(232, 240, 248);
      card_bg = QColor(246, 250, 254);
      table_bg = QColor(255, 255, 255);
      hdr_bg = QColor(214, 228, 244);
      fg = QColor(20, 30, 42);
      border = QColor(168, 186, 206);
    }
    const QString qss = QStringLiteral(
        "#cae_panel { background-color: %1; color: %5; }"
        "#cae_panel QLabel { color: %5; background: transparent; }"
        "#cae_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#cae_panel QScrollArea, #cae_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#cae_panel QFrame#cae_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#cae_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#cae_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
                            .arg(bg.name(), card_bg.name(), table_bg.name(), hdr_bg.name(), fg.name(), border.name());
    cae_panel->setStyleSheet(qss);
    QPalette cpal = cae_panel->palette();
    cpal.setColor(QPalette::Window, bg);
    cpal.setColor(QPalette::Base, table_bg);
    cpal.setColor(QPalette::AlternateBase, card_bg);
    cpal.setColor(QPalette::Button, card_bg);
    cpal.setColor(QPalette::WindowText, fg);
    cpal.setColor(QPalette::Text, fg);
    cpal.setColor(QPalette::ButtonText, fg);
    cae_panel->setPalette(cpal);
    cae_scroll->setPalette(cpal);
    if (cae_scroll->viewport()) {
      cae_scroll->viewport()->setAutoFillBackground(true);
      cae_scroll->viewport()->setPalette(cpal);
    }
    cae_container->setAutoFillBackground(true);
    cae_container->setPalette(cpal);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) cae_panel->setStyle(fusion);
    for (QWidget* w : cae_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(cpal);
    }
  };
  auto refresh_cae_panel = [&cae_report, cae_summary, cae_cards_layout, style_cae_panel]() {
    while (cae_cards_layout->count() > 0) {
      QLayoutItem* item = cae_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    cae_summary->setText(
        QStringLiteral("Segs: %1 | Trans: %2 | ExtOnly: %3")
            .arg(cae_report.segments.size())
            .arg(cae_report.boundary_transition_count)
            .arg(cae_report.extended_only_hit_count));

    // Section 1: Check Area Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("cae_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(4);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>Check Area Summary</b>")));
    const QString mode_s =
        (cae_report.config.mode == s100::CheckAreaMode::RoutePlan)
            ? QStringLiteral("RoutePlan")
            : QStringLiteral("RouteMonitor");
    QString depth_s = QStringLiteral("S-101 Only");
    if (cae_report.config.depth_data_mode == s100::DepthDataMode::S102Substituted) {
      depth_s = QStringLiteral("S-102 Sub");
    } else if (cae_report.config.depth_data_mode == s100::DepthDataMode::S102AndS104Adjusted) {
      depth_s = QStringLiteral("S-102+S-104");
    }
    auto* sum_lbl = new QLabel(
        QStringLiteral("Mode: %1 | Depth: %2<br>"
                       "Accuracy: %3 | d_base: %4 m<br>"
                       "Effective: %5..%6 m | Trans: %7<br>"
                       "Hazards: Base=%8 | Ext-Only=%9")
            .arg(mode_s, depth_s)
            .arg(cae_report.config.take_accuracy_into_account ? QStringLiteral("ON") : QStringLiteral("OFF"))
            .arg(QString::number(cae_report.config.base_distance_m, 'f', 0))
            .arg(QString::number(cae_report.min_effective_distance_m, 'f', 0))
            .arg(QString::number(cae_report.max_effective_distance_m, 'f', 0))
            .arg(cae_report.boundary_transition_count)
            .arg(cae_report.base_hit_count)
            .arg(cae_report.extended_only_hit_count));
    sum_lbl->setWordWrap(true);
    sum_lay->addWidget(sum_lbl);
    cae_cards_layout->addWidget(sum_card);

    // Section 2: Zone Segments & Hazards Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("cae_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Zone Segments &amp; Hazards Table</b>")));

    struct Row { QString item; QString src; QString ext; QString st; };
    std::vector<Row> rows;
    for (std::size_t i = 0; i < cae_report.segments.size(); ++i) {
      const auto& s = cae_report.segments[i];
      QString src_s = QStringLiteral("OFF");
      switch (s.source) {
        case s100::ExtensionSource::Disabled: src_s = QStringLiteral("OFF"); break;
        case s100::ExtensionSource::S101Table3: src_s = QStringLiteral("S101_T3"); break;
        case s100::ExtensionSource::S101ExplicitHpu: src_s = QStringLiteral("S101_HPU"); break;
        case s100::ExtensionSource::S102Qbc: src_s = QStringLiteral("S102_QBC"); break;
        case s100::ExtensionSource::S101FallbackFromS102: src_s = QStringLiteral("S101_FB"); break;
        case s100::ExtensionSource::S102QbcPlusS104: src_s = QStringLiteral("QBC+S104"); break;
        case s100::ExtensionSource::S101FallbackPlusS104: src_s = QStringLiteral("FB+S104"); break;
      }
      rows.push_back({QStringLiteral("%1..%2m")
                          .arg(QString::number(s.s_start_m, 'f', 0))
                          .arg(QString::number(s.s_end_m, 'f', 0)),
                      src_s,
                      QStringLiteral("%1+%2=%3")
                          .arg(QString::number(cae_report.config.base_distance_m, 'f', 0))
                          .arg(QString::number(s.total_extension_m, 'f', 0))
                          .arg(QString::number(s.effective_distance_m, 'f', 0)),
                      QStringLiteral("SEG #%1").arg(i + 1)});
    }
    for (const auto& h : cae_report.hazards) {
      QString st_s = QStringLiteral("CLEAR");
      if (h.status == s100::HazardCheckStatus::BaseHit) st_s = QStringLiteral("BASE_HIT");
      else if (h.status == s100::HazardCheckStatus::ExtendedOnly) st_s = QStringLiteral("EXT_ONLY");
      rows.push_back({QString::fromUtf8(h.hazard_name.c_str()),
                      QStringLiteral("Hazard"),
                      QStringLiteral("d=%1/%2m")
                          .arg(QString::number(h.min_distance_m, 'f', 0))
                          .arg(QString::number(h.segment_effective_distance_m, 'f', 0)),
                      st_s});
    }

    const int n = static_cast<int>(rows.size());
    if (n == 0) {
      auto* none_lbl = new QLabel(QStringLiteral("No scenario loaded (--check-area-ext-spec)."));
      none_lbl->setWordWrap(true);
      tbl_lay->addWidget(none_lbl);
    } else {
      auto* tbl = new QTableWidget(n, 4);
      tbl->setHorizontalHeaderLabels({QStringLiteral("Item"), QStringLiteral("Source"),
                                      QStringLiteral("Ext/Dist"), QStringLiteral("Status")});
      tbl->verticalHeader()->setVisible(false);
      tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
      tbl->setSelectionMode(QAbstractItemView::NoSelection);
      tbl->setWordWrap(false);
      tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
      tbl->horizontalHeader()->setStretchLastSection(true);
      tbl->setColumnWidth(0, 68);
      tbl->setColumnWidth(1, 68);
      tbl->setColumnWidth(2, 72);
      tbl->setColumnWidth(3, 58);
      for (int r = 0; r < n; ++r) {
        const auto& row = rows[static_cast<std::size_t>(r)];
        tbl->setItem(r, 0, new QTableWidgetItem(row.item));
        tbl->setItem(r, 1, new QTableWidgetItem(row.src));
        tbl->setItem(r, 2, new QTableWidgetItem(row.ext));
        tbl->setItem(r, 3, new QTableWidgetItem(row.st));
        tbl->setRowHeight(r, 22);
      }
      const int tbl_h = tbl->horizontalHeader()->sizeHint().height() + 23 * n + 16;
      tbl->setFixedHeight(std::min(360, std::max(72, tbl_h)));
      tbl_lay->addWidget(tbl);
    }
    cae_cards_layout->addWidget(tbl_card);
    cae_cards_layout->addStretch();
    style_cae_panel();
  };
  auto relayout_cae_split = [split, layer_list, cae_panel]() {
    if (!cae_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = cae_panel->maximumWidth() < 10000 ? cae_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes;
    for (int k = 0; k < split->count(); ++k) sizes.append(0);
    if (sizes.size() >= 3) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int c_idx = split->indexOf(cae_panel);
      if (c_idx >= 0 && c_idx < sizes.size()) sizes[c_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(cae_close, &QPushButton::clicked, cae_panel,
                   [cae_panel]() { cae_panel->setVisible(false); });
  auto* cae_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+E")), &win);
  QObject::connect(cae_shortcut, &QShortcut::activated, cae_panel,
                   [cae_panel, refresh_cae_panel, relayout_cae_split, split]() {
                     const bool show = !cae_panel->isVisible();
                     if (show) refresh_cae_panel();
                     cae_panel->setVisible(show);
                     if (show) {
                       relayout_cae_split();
                       QTimer::singleShot(0, split, relayout_cae_split);
                     }
                   });
  auto style_isse_panel = [&palette_name, isse_panel, isse_scroll, isse_container]() {
    QString bg = QStringLiteral("#eef2f6");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#dde6f0");
    QString fg = QStringLiteral("#182028");
    QString bd = QStringLiteral("#8fa0b2");
    if (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#2c3846");
      card_bg = QStringLiteral("#364556");
      tbl_bg = QStringLiteral("#2f3d4c");
      hdr_bg = QStringLiteral("#3f5064");
      fg = QStringLiteral("#e2eaf2");
      bd = QStringLiteral("#5c7086");
    } else if (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#10161d");
      card_bg = QStringLiteral("#161f29");
      tbl_bg = QStringLiteral("#121a22");
      hdr_bg = QStringLiteral("#1d2834");
      fg = QStringLiteral("#c4d2e0");
      bd = QStringLiteral("#344557");
    }
    const QString qss = QStringLiteral(
        "#isse_panel { background-color: %1; color: %5; }"
        "#isse_panel QLabel { color: %5; background: transparent; }"
        "#isse_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#isse_panel QScrollArea, #isse_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#isse_panel QFrame#isse_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#isse_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#isse_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, bd);
    isse_panel->setStyleSheet(qss);
    QPalette ipal = isse_panel->palette();
    ipal.setColor(QPalette::Window, QColor(bg));
    ipal.setColor(QPalette::Base, QColor(tbl_bg));
    ipal.setColor(QPalette::AlternateBase, QColor(card_bg));
    ipal.setColor(QPalette::Button, QColor(card_bg));
    ipal.setColor(QPalette::WindowText, QColor(fg));
    ipal.setColor(QPalette::Text, QColor(fg));
    ipal.setColor(QPalette::ButtonText, QColor(fg));
    isse_panel->setPalette(ipal);
    isse_panel->setAutoFillBackground(true);
    if (isse_scroll && isse_scroll->viewport()) {
      isse_scroll->setPalette(ipal);
      isse_scroll->viewport()->setPalette(ipal);
      isse_scroll->viewport()->setAutoFillBackground(true);
    }
    if (isse_container) {
      isse_container->setPalette(ipal);
      isse_container->setAutoFillBackground(true);
    }
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) isse_panel->setStyle(fusion);
    for (QWidget* w : isse_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(ipal);
    }
  };
  auto refresh_isse_panel = [&isse_report, isse_summary, isse_cards_layout, style_isse_panel]() {
    while (isse_cards_layout->count() > 0) {
      QLayoutItem* item = isse_cards_layout->takeAt(0);
      if (item->widget()) item->widget()->deleteLater();
      delete item;
    }
    auto make_card = [&]() {
      auto* card = new QFrame;
      card->setObjectName(QStringLiteral("isse_card"));
      card->setFrameShape(QFrame::StyledPanel);
      card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
      auto* cl = new QVBoxLayout(card);
      cl->setContentsMargins(6, 5, 6, 5);
      cl->setSpacing(3);
      return std::make_pair(card, cl);
    };
    auto verdict_label = [](s100::ExchangeSetVerdict v) -> QString {
      switch (v) {
        case s100::ExchangeSetVerdict::Accepted: return QStringLiteral("ACCEPTED");
        case s100::ExchangeSetVerdict::ViewWithPermanentWarning: return QStringLiteral("VIEW_WITH_WARNING");
        case s100::ExchangeSetVerdict::Rejected: return QStringLiteral("REJECTED");
      }
      return QStringLiteral("REJECTED");
    };
    auto stage_label = [](s100::ImportStage st) -> QString {
      switch (st) {
        case s100::ImportStage::None: return QStringLiteral("NONE");
        case s100::ImportStage::Stage1_CatalogAndSaTrust: return QStringLiteral("S1");
        case s100::ImportStage::Stage2_PermitAndClock: return QStringLiteral("S2");
        case s100::ImportStage::Stage3_ResourceMultiSig: return QStringLiteral("S3");
        case s100::ImportStage::Stage4_SchemaAndCatalogue: return QStringLiteral("S4");
        case s100::ImportStage::Stage5_UpdateAndCurrency: return QStringLiteral("S5");
      }
      return QStringLiteral("NONE");
    };
    auto disp_label = [](s100::SseDisposition d) -> QString {
      switch (d) {
        case s100::SseDisposition::RejectImport: return QStringLiteral("REJECT");
        case s100::SseDisposition::RejectResource: return QStringLiteral("REJECT");
        case s100::SseDisposition::PermanentNavWarning: return QStringLiteral("PERM_WARN");
        case s100::SseDisposition::Warning: return QStringLiteral("WARN");
      }
      return QStringLiteral("REJECT");
    };

    const QString ex_id = isse_report.exchange_set_id.empty()
                              ? QStringLiteral("NONE")
                              : QString::fromStdString(isse_report.exchange_set_id);
    isse_summary->setText(
        QStringLiteral("%1 | Diag: %2 | PermWarn: %3")
            .arg(verdict_label(isse_report.verdict))
            .arg(isse_report.diagnostics.size())
            .arg(isse_report.permanent_warning_count));

    // Card 1: Import Gate Summary
    {
      auto [card, cl] = make_card();
      cl->addWidget(new QLabel(QStringLiteral("<b>Import Gate Summary</b>")));
      auto* set_lbl = new QLabel(
          QStringLiteral("Set: %1\nVerdict: %2")
              .arg(ex_id, verdict_label(isse_report.verdict)));
      set_lbl->setWordWrap(true);
      cl->addWidget(set_lbl);
      cl->addWidget(new QLabel(
          QStringLiteral("Halted: %1 | Installed: %2 | ViewWarn: %3")
              .arg(stage_label(isse_report.halted_at_stage))
              .arg(isse_report.accepted_count)
              .arg(isse_report.viewable_with_warning_count)));
      cl->addWidget(new QLabel(
          QStringLiteral("Rejected: %1 | Perm-Warn: %2 | Warn: %3")
              .arg(isse_report.rejected_count)
              .arg(isse_report.permanent_warning_count)
              .arg(isse_report.warning_count)));
      if (!isse_report.permanent_warning_banners.empty()) {
        auto* banner = new QLabel(
            QStringLiteral("<b>NAV BANNER:</b> %1")
                .arg(QString::fromStdString(isse_report.permanent_warning_banners.front())));
        banner->setWordWrap(true);
        cl->addWidget(banner);
      }
      isse_cards_layout->addWidget(card);
    }

    // Card 2: SSE Diagnostics Table
    {
      auto [card, cl] = make_card();
      cl->addWidget(new QLabel(QStringLiteral("<b>SSE Diagnostics Table</b>")));
      if (isse_report.diagnostics.empty()) {
        cl->addWidget(new QLabel(QStringLiteral("No SSE diagnostics (clean import).")));
      } else {
        auto* tbl = new QTableWidget(static_cast<int>(isse_report.diagnostics.size()), 4);
        tbl->setHorizontalHeaderLabels({QStringLiteral("Code"), QStringLiteral("Stg"),
                                        QStringLiteral("Disp"), QStringLiteral("Target")});
        tbl->verticalHeader()->setVisible(false);
        tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
        tbl->setSelectionMode(QAbstractItemView::NoSelection);
        tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        tbl->setColumnWidth(0, 54);
        tbl->setColumnWidth(1, 30);
        tbl->setColumnWidth(2, 72);
        tbl->setColumnWidth(3, 114);
        int row = 0;
        for (const auto& d : isse_report.diagnostics) {
          tbl->setRowHeight(row, 22);
          tbl->setItem(row, 0, new QTableWidgetItem(
              QString::fromUtf8(s100::get_sse_spec(d.code).canonical_code)));
          tbl->setItem(row, 1, new QTableWidgetItem(stage_label(d.stage)));
          tbl->setItem(row, 2, new QTableWidgetItem(disp_label(d.disposition)));
          tbl->setItem(row, 3, new QTableWidgetItem(QString::fromStdString(d.target)));
          ++row;
        }
        const int total_h = 26 + static_cast<int>(isse_report.diagnostics.size()) * 22 + 4;
        tbl->setFixedHeight(std::min(total_h, 240));
        cl->addWidget(tbl);
      }
      isse_cards_layout->addWidget(card);
    }

    isse_cards_layout->addStretch();
    style_isse_panel();
  };
  auto relayout_isse_split = [split, layer_list, isse_panel]() {
    if (!isse_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 220 : 0;
    const int rw = isse_panel->maximumWidth() < 10000 ? isse_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes;
    for (int k = 0; k < split->count(); ++k) sizes.append(0);
    if (sizes.size() >= 3) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int i_idx = split->indexOf(isse_panel);
      if (i_idx >= 0 && i_idx < sizes.size()) sizes[i_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(isse_close, &QPushButton::clicked, isse_panel,
                   [isse_panel]() { isse_panel->setVisible(false); });
  auto* isse_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+X")), &win);
  QObject::connect(isse_shortcut, &QShortcut::activated, isse_panel,
                   [isse_panel, refresh_isse_panel, relayout_isse_split, split]() {
                     const bool show = !isse_panel->isVisible();
                     if (show) refresh_isse_panel();
                     isse_panel->setVisible(show);
                     if (show) {
                       relayout_isse_split();
                       QTimer::singleShot(0, split, relayout_isse_split);
                     }
                   });
  auto style_ct_panel = [&palette_name, ct_panel, ct_scroll, ct_container]() {
    QString bg = QStringLiteral("#eef2f6");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#dde6f0");
    QString fg = QStringLiteral("#182028");
    QString bd = QStringLiteral("#8fa0b2");
    if (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#2c3846");
      card_bg = QStringLiteral("#364556");
      tbl_bg = QStringLiteral("#2f3d4c");
      hdr_bg = QStringLiteral("#3f5064");
      fg = QStringLiteral("#e2eaf2");
      bd = QStringLiteral("#5c7086");
    } else if (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#10161d");
      card_bg = QStringLiteral("#161f29");
      tbl_bg = QStringLiteral("#121a22");
      hdr_bg = QStringLiteral("#1d2834");
      fg = QStringLiteral("#c4d2e0");
      bd = QStringLiteral("#344557");
    }
    const QString qss = QStringLiteral(
        "#ct_panel { background-color: %1; color: %5; }"
        "#ct_panel QLabel { color: %5; background: transparent; }"
        "#ct_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#ct_panel QScrollArea, #ct_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#ct_panel QFrame#ct_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#ct_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#ct_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, bd);
    ct_panel->setStyleSheet(qss);
    QPalette cpal = ct_panel->palette();
    cpal.setColor(QPalette::Window, QColor(bg));
    cpal.setColor(QPalette::Base, QColor(tbl_bg));
    cpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    cpal.setColor(QPalette::Button, QColor(card_bg));
    cpal.setColor(QPalette::WindowText, QColor(fg));
    cpal.setColor(QPalette::Text, QColor(fg));
    cpal.setColor(QPalette::ButtonText, QColor(fg));
    ct_panel->setPalette(cpal);
    ct_panel->setAutoFillBackground(true);
    if (ct_scroll && ct_scroll->viewport()) {
      ct_scroll->setPalette(cpal);
      ct_scroll->viewport()->setPalette(cpal);
      ct_scroll->viewport()->setAutoFillBackground(true);
    }
    if (ct_container) {
      ct_container->setPalette(cpal);
      ct_container->setAutoFillBackground(true);
    }
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) ct_panel->setStyle(fusion);
    for (QWidget* w : ct_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(cpal);
    }
  };
  auto refresh_ct_panel = [&ct_report, ct_summary, ct_cards_layout, style_ct_panel]() {
    while (ct_cards_layout->count() > 0) {
      QLayoutItem* item = ct_cards_layout->takeAt(0);
      if (item->widget()) item->widget()->deleteLater();
      delete item;
    }
    auto make_card = [&]() {
      auto* card = new QFrame;
      card->setObjectName(QStringLiteral("ct_card"));
      card->setFrameShape(QFrame::StyledPanel);
      card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
      auto* cl = new QVBoxLayout(card);
      cl->setContentsMargins(6, 5, 6, 5);
      cl->setSpacing(3);
      return std::make_pair(card, cl);
    };
    auto pal_label = [](s100::ColourTolerancePalette p) -> QString {
      switch (p) {
        case s100::ColourTolerancePalette::Day: return QStringLiteral("Day");
        case s100::ColourTolerancePalette::Dusk: return QStringLiteral("Dusk");
        case s100::ColourTolerancePalette::Night: return QStringLiteral("Night");
      }
      return QStringLiteral("Day");
    };
    auto meth_label = [](s100::CalibrationTestMethod m) -> QString {
      return (m == s100::CalibrationTestMethod::IntegratedSystem)
                 ? QStringLiteral("Integrated <=16")
                 : QStringLiteral("Independent <=8");
    };
    auto verd_label = [](s100::ColourToleranceVerdict v) -> QString {
      switch (v) {
        case s100::ColourToleranceVerdict::Pass: return QStringLiteral("PASS");
        case s100::ColourToleranceVerdict::Fail: return QStringLiteral("FAIL");
        case s100::ColourToleranceVerdict::NotApplicableNight: return QStringLiteral("N/A (Night)");
      }
      return QStringLiteral("FAIL");
    };

    ct_summary->setText(
        QStringLiteral("%1 | Tok %2/%3 | Pair %4/%5")
            .arg(verd_label(ct_report.verdict))
            .arg(ct_report.token_pass_count)
            .arg(ct_report.token_results.size())
            .arg(ct_report.pairwise_pass_count)
            .arg(ct_report.pairwise_pass_count + ct_report.pairwise_fail_count));

    // Card 1: Calibration Summary
    {
      auto [card, cl] = make_card();
      cl->addWidget(new QLabel(QStringLiteral("<b>Calibration Summary</b>")));
      auto* l1 = new QLabel(
          QStringLiteral("Palette: %1 | %2")
              .arg(pal_label(ct_report.palette), meth_label(ct_report.method)));
      l1->setWordWrap(true);
      cl->addWidget(l1);
      auto* l2 = new QLabel(
          QStringLiteral("WhiteRef: %1 (Y0=%2 cd/m2)")
              .arg(QString::fromStdString(ct_report.white_ref_token))
              .arg(ct_report.white_ref_defined.L, 0, 'f', 1));
      l2->setWordWrap(true);
      cl->addWidget(l2);
      auto* l3 = new QLabel(
          QStringLiteral("Verdict: %1 | Tok: %2P/%3F")
              .arg(verd_label(ct_report.verdict))
              .arg(ct_report.token_pass_count)
              .arg(ct_report.token_fail_count));
      l3->setWordWrap(true);
      cl->addWidget(l3);
      auto* l4 = new QLabel(
          QStringLiteral("Pairs: %1P/%2F/%3Ex | Worst dUV=%4")
              .arg(ct_report.pairwise_pass_count)
              .arg(ct_report.pairwise_fail_count)
              .arg(ct_report.pairwise_exempt_count)
              .arg(ct_report.worst_delta_uv, 0, 'f', 1));
      l4->setWordWrap(true);
      cl->addWidget(l4);
      auto* l5 = new QLabel(
          QStringLiteral("Worst dL=%1% | Min dE*=%2")
              .arg(ct_report.worst_luminance_error_pct, 0, 'f', 1)
              .arg(ct_report.has_tested_pairwise ? ct_report.min_tested_pairwise_delta_e : 0.0, 0, 'f', 1));
      l5->setWordWrap(true);
      cl->addWidget(l5);
      ct_cards_layout->addWidget(card);
    }

    // Card 2: Token & Pairwise Diagnostics Table
    {
      auto [card, cl] = make_card();
      cl->addWidget(new QLabel(QStringLiteral("<b>Token &amp; Pairwise Diagnostics Table</b>")));
      struct RowData { QString item; QString metric1; QString metric2; QString status; };
      std::vector<RowData> rows;
      for (const auto& t : ct_report.token_results) {
        if (rows.size() >= 5) break;
        rows.push_back({
            QString::fromStdString(t.token),
            QStringLiteral("dUV=%1").arg(t.delta_uv, 0, 'f', 1),
            t.is_black ? QStringLiteral("BLK") : QStringLiteral("dL=%1%").arg(t.luminance_error_pct, 0, 'f', 1),
            t.overall_pass ? QStringLiteral("PASS") : QStringLiteral("FAIL")});
      }
      for (const auto& p : ct_report.pairwise_results) {
        if (rows.size() >= 8) break;
        if (!p.pass || p.exemption == s100::PairwiseExemptionReason::Table7) {
          rows.push_back({
              QStringLiteral("%1-%2").arg(QString::fromStdString(p.token_a), QString::fromStdString(p.token_b)),
              QStringLiteral("tE=%1").arg(p.tabular_delta_e, 0, 'f', 1),
              QStringLiteral("mE=%1").arg(p.measured_delta_e, 0, 'f', 1),
              p.exemption == s100::PairwiseExemptionReason::Table7
                  ? QStringLiteral("EX_T7")
                  : (p.pass ? QStringLiteral("PASS") : QStringLiteral("FAIL"))});
        }
      }
      if (rows.empty()) {
        cl->addWidget(new QLabel(QStringLiteral("No diagnostic entries.")));
      } else {
        auto* tbl = new QTableWidget(static_cast<int>(rows.size()), 4);
        tbl->setHorizontalHeaderLabels({QStringLiteral("Item"), QStringLiteral("Chroma/tE"),
                                        QStringLiteral("Lum/mE"), QStringLiteral("Status")});
        tbl->verticalHeader()->setVisible(false);
        tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
        tbl->setSelectionMode(QAbstractItemView::NoSelection);
        tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        tbl->setColumnWidth(0, 80);
        tbl->setColumnWidth(1, 66);
        tbl->setColumnWidth(2, 66);
        tbl->setColumnWidth(3, 58);
        for (int r = 0; r < static_cast<int>(rows.size()); ++r) {
          tbl->setRowHeight(r, 22);
          tbl->setItem(r, 0, new QTableWidgetItem(rows[r].item));
          tbl->setItem(r, 1, new QTableWidgetItem(rows[r].metric1));
          tbl->setItem(r, 2, new QTableWidgetItem(rows[r].metric2));
          tbl->setItem(r, 3, new QTableWidgetItem(rows[r].status));
        }
        const int total_h = 26 + static_cast<int>(rows.size()) * 22 + 4;
        tbl->setFixedHeight(std::min(total_h, 240));
        cl->addWidget(tbl);
      }
      ct_cards_layout->addWidget(card);
    }

    ct_cards_layout->addStretch();
    style_ct_panel();
  };
  auto relayout_ct_split = [split, layer_list, ct_panel]() {
    if (!ct_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 220 : 0;
    const int rw = ct_panel->maximumWidth() < 10000 ? ct_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes;
    for (int k = 0; k < split->count(); ++k) sizes.append(0);
    if (sizes.size() >= 3) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int c_idx = split->indexOf(ct_panel);
      if (c_idx >= 0 && c_idx < sizes.size()) sizes[c_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(ct_close, &QPushButton::clicked, ct_panel,
                   [ct_panel]() { ct_panel->setVisible(false); });
  auto* ct_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+V")), &win);
  QObject::connect(ct_shortcut, &QShortcut::activated, ct_panel,
                   [ct_panel, refresh_ct_panel, relayout_ct_split, split]() {
                     const bool show = !ct_panel->isVisible();
                     if (show) refresh_ct_panel();
                     ct_panel->setVisible(show);
                     if (show) {
                       relayout_ct_split();
                       QTimer::singleShot(0, split, relayout_ct_split);
                     }
                   });
  auto style_pd_panel = [&palette_name, pd_panel, pd_scroll, pd_container]() {
    QString bg = QStringLiteral("#eef2f6");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#dde6f0");
    QString fg = QStringLiteral("#182028");
    QString bd = QStringLiteral("#8fa0b2");
    if (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#2c3846");
      card_bg = QStringLiteral("#364556");
      tbl_bg = QStringLiteral("#2f3d4c");
      hdr_bg = QStringLiteral("#3f5064");
      fg = QStringLiteral("#e2eaf2");
      bd = QStringLiteral("#5c7086");
    } else if (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#10161d");
      card_bg = QStringLiteral("#161f29");
      tbl_bg = QStringLiteral("#121a22");
      hdr_bg = QStringLiteral("#1d2834");
      fg = QStringLiteral("#c4d2e0");
      bd = QStringLiteral("#344557");
    }
    const QString qss = QStringLiteral(
        "#pd_panel { background-color: %1; color: %5; }"
        "#pd_panel QLabel { color: %5; background: transparent; }"
        "#pd_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#pd_panel QScrollArea, #pd_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#pd_panel QFrame#pd_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#pd_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#pd_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, bd);
    pd_panel->setStyleSheet(qss);
    QPalette ppal = pd_panel->palette();
    ppal.setColor(QPalette::Window, QColor(bg));
    ppal.setColor(QPalette::Base, QColor(tbl_bg));
    ppal.setColor(QPalette::AlternateBase, QColor(card_bg));
    ppal.setColor(QPalette::Button, QColor(card_bg));
    ppal.setColor(QPalette::WindowText, QColor(fg));
    ppal.setColor(QPalette::Text, QColor(fg));
    ppal.setColor(QPalette::ButtonText, QColor(fg));
    pd_panel->setPalette(ppal);
    pd_panel->setAutoFillBackground(true);
    if (pd_scroll && pd_scroll->viewport()) {
      pd_scroll->setPalette(ppal);
      pd_scroll->viewport()->setPalette(ppal);
      pd_scroll->viewport()->setAutoFillBackground(true);
    }
    if (pd_container) {
      pd_container->setPalette(ppal);
      pd_container->setAutoFillBackground(true);
    }
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) pd_panel->setStyle(fusion);
    for (QWidget* w : pd_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(ppal);
    }
  };
  auto refresh_pd_panel = [&pd_report, pd_summary, pd_cards_layout, style_pd_panel]() {
    while (pd_cards_layout->count() > 0) {
      QLayoutItem* item = pd_cards_layout->takeAt(0);
      if (item->widget()) item->widget()->deleteLater();
      delete item;
    }
    auto make_card = [&]() {
      auto* card = new QFrame;
      card->setObjectName(QStringLiteral("pd_card"));
      card->setFrameShape(QFrame::StyledPanel);
      card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
      auto* cl = new QVBoxLayout(card);
      cl->setContentsMargins(6, 5, 6, 5);
      cl->setSpacing(3);
      return std::make_pair(card, cl);
    };

    pd_summary->setText(
        QStringLiteral("%1 | %2x%3 mm | L>=%4")
            .arg(pd_report.overall_pass ? QStringLiteral("PASS") : QStringLiteral("FAIL"))
            .arg(pd_report.display.width_mm, 0, 'f', 0)
            .arg(pd_report.display.height_mm, 0, 'f', 0)
            .arg(pd_report.min_lines_per_mm, 0, 'f', 2));

    // Card 1: Display Compliance Summary
    {
      auto [card, cl] = make_card();
      cl->addWidget(new QLabel(QStringLiteral("<b>Display Compliance Summary</b>")));
      auto* l1 = new QLabel(
          QStringLiteral("Chart Area: %1x%2 mm (%3)")
              .arg(pd_report.display.width_mm, 0, 'f', 1)
              .arg(pd_report.display.height_mm, 0, 'f', 1)
              .arg(pd_report.size_ok ? QStringLiteral(">=270 PASS") : QStringLiteral("<270 FAIL")));
      l1->setWordWrap(true);
      cl->addWidget(l1);
      auto* l2 = new QLabel(
          QStringLiteral("Res: %1/%2 vs L_min=%3 (%4)")
              .arg(pd_report.res_x_lines_per_mm, 0, 'f', 2)
              .arg(pd_report.res_y_lines_per_mm, 0, 'f', 2)
              .arg(pd_report.min_lines_per_mm, 0, 'f', 2)
              .arg(pd_report.resolution_ok ? QStringLiteral("PASS") : QStringLiteral("FAIL")));
      l2->setWordWrap(true);
      cl->addWidget(l2);
      auto* l3 = new QLabel(
          pd_report.chksym_checked
              ? QStringLiteral("CHKSYM01: err %1/%2 px (%3)")
                    .arg(pd_report.chksym_err_x_px, 0, 'f', 2)
                    .arg(pd_report.chksym_err_y_px, 0, 'f', 2)
                    .arg(pd_report.chksym_ok ? QStringLiteral("<=1px PASS") : QStringLiteral("FAIL"))
              : QStringLiteral("CHKSYM01: Not Checked"));
      l3->setWordWrap(true);
      cl->addWidget(l3);
      auto* l4 = new QLabel(
          QStringLiteral("Verdict: %1 | Sym %2P/%3F")
              .arg(pd_report.overall_pass ? QStringLiteral("PASS") : QStringLiteral("FAIL"))
              .arg(pd_report.symbol_pass_count)
              .arg(pd_report.symbol_fail_count));
      l4->setWordWrap(true);
      cl->addWidget(l4);
      auto* l5 = new QLabel(
          QStringLiteral("Zoom %1P/%2F | Redraw %3P/%4N/%5F")
              .arg(pd_report.zoom_pass_count)
              .arg(pd_report.zoom_fail_count)
              .arg(pd_report.redraw_pass_count)
              .arg(pd_report.redraw_notice_count)
              .arg(pd_report.redraw_fail_count));
      l5->setWordWrap(true);
      cl->addWidget(l5);
      pd_cards_layout->addWidget(card);
    }

    // Card 2: Checks Diagnostics Table
    {
      auto [card, cl] = make_card();
      cl->addWidget(new QLabel(QStringLiteral("<b>Checks Diagnostics Table</b>")));
      struct RowData { QString type; QString item; QString detail; QString status; };
      std::vector<RowData> rows;
      for (const auto& s : pd_report.symbol_results) {
        rows.push_back({
            QStringLiteral("SYM"),
            QString::fromStdString(s.spec.name),
            QStringLiteral("%1/%2px").arg(s.spec.drawn_px, 0, 'f', 1).arg(s.min_required_px, 0, 'f', 1),
            s.pass ? QStringLiteral("PASS") : QStringLiteral("FAIL")});
      }
      for (const auto& z : pd_report.zoom_results) {
        rows.push_back({
            QStringLiteral("ZOOM"),
            QString::fromStdString(z.spec.label),
            QStringLiteral("x%1 %2mm").arg(z.spec.zoom_factor, 0, 'f', 1).arg(z.spec.observed_symbol_mm, 0, 'f', 1),
            z.pass ? QStringLiteral("PASS") : QStringLiteral("FAIL")});
      }
      for (const auto& r : pd_report.redraw_results) {
        QString st = QStringLiteral("PASS");
        if (r.verdict == s100::RedrawVerdict::PassWithNotice) st = QStringLiteral("NOTICE");
        else if (r.verdict == s100::RedrawVerdict::Fail) st = QStringLiteral("FAIL");
        rows.push_back({
            QStringLiteral("RDRW"),
            QString::fromStdString(r.spec.label),
            QStringLiteral("%1 ms").arg(r.spec.elapsed_ms, 0, 'f', 0),
            st});
      }
      if (rows.empty()) {
        cl->addWidget(new QLabel(QStringLiteral("No diagnostic rows.")));
      } else {
        auto* tbl = new QTableWidget(static_cast<int>(rows.size()), 4);
        tbl->setHorizontalHeaderLabels({QStringLiteral("Type"), QStringLiteral("Item"),
                                        QStringLiteral("Measured"), QStringLiteral("Status")});
        tbl->verticalHeader()->setVisible(false);
        tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
        tbl->setSelectionMode(QAbstractItemView::NoSelection);
        tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        tbl->setColumnWidth(0, 40);
        tbl->setColumnWidth(1, 90);
        tbl->setColumnWidth(2, 84);
        tbl->setColumnWidth(3, 56);
        for (int r = 0; r < static_cast<int>(rows.size()); ++r) {
          tbl->setRowHeight(r, 22);
          tbl->setItem(r, 0, new QTableWidgetItem(rows[r].type));
          tbl->setItem(r, 1, new QTableWidgetItem(rows[r].item));
          tbl->setItem(r, 2, new QTableWidgetItem(rows[r].detail));
          tbl->setItem(r, 3, new QTableWidgetItem(rows[r].status));
        }
        const int total_h = 26 + static_cast<int>(rows.size()) * 22 + 4;
        tbl->setFixedHeight(std::min(total_h, 240));
        cl->addWidget(tbl);
      }
      pd_cards_layout->addWidget(card);
    }

    pd_cards_layout->addStretch();
    style_pd_panel();
  };
  auto relayout_pd_split = [split, layer_list, pd_panel]() {
    if (!pd_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 220 : 0;
    const int rw = pd_panel->maximumWidth() < 10000 ? pd_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes;
    for (int k = 0; k < split->count(); ++k) sizes.append(0);
    if (sizes.size() >= 3) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int p_idx = split->indexOf(pd_panel);
      if (p_idx >= 0 && p_idx < sizes.size()) sizes[p_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(pd_close, &QPushButton::clicked, pd_panel,
                   [pd_panel]() { pd_panel->setVisible(false); });
  auto* pd_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+D")), &win);
  QObject::connect(pd_shortcut, &QShortcut::activated, pd_panel,
                   [pd_panel, refresh_pd_panel, relayout_pd_split, split]() {
                     const bool show = !pd_panel->isVisible();
                     if (show) refresh_pd_panel();
                     pd_panel->setVisible(show);
                     if (show) {
                       relayout_pd_split();
                       QTimer::singleShot(0, split, relayout_pd_split);
                     }
                   });
  auto style_mu_panel = [&palette_name, mu_panel, mu_scroll, mu_container]() {
    QString bg = QStringLiteral("#eef2f6");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#dde6f0");
    QString fg = QStringLiteral("#182028");
    QString bd = QStringLiteral("#8fa0b2");
    if (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#2c3846");
      card_bg = QStringLiteral("#364556");
      tbl_bg = QStringLiteral("#2f3d4c");
      hdr_bg = QStringLiteral("#3f5064");
      fg = QStringLiteral("#e2eaf2");
      bd = QStringLiteral("#5c7086");
    } else if (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#10161d");
      card_bg = QStringLiteral("#161f29");
      tbl_bg = QStringLiteral("#121a22");
      hdr_bg = QStringLiteral("#1d2834");
      fg = QStringLiteral("#c4d2e0");
      bd = QStringLiteral("#344557");
    }
    const QString qss = QStringLiteral(
        "#mu_panel { background-color: %1; color: %5; }"
        "#mu_panel QLabel { color: %5; background: transparent; }"
        "#mu_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#mu_panel QScrollArea, #mu_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#mu_panel QFrame#mu_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#mu_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#mu_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, bd);
    mu_panel->setStyleSheet(qss);
    QPalette mpal = mu_panel->palette();
    mpal.setColor(QPalette::Window, QColor(bg));
    mpal.setColor(QPalette::Base, QColor(tbl_bg));
    mpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    mpal.setColor(QPalette::Button, QColor(card_bg));
    mpal.setColor(QPalette::WindowText, QColor(fg));
    mpal.setColor(QPalette::Text, QColor(fg));
    mpal.setColor(QPalette::ButtonText, QColor(fg));
    mu_panel->setPalette(mpal);
    mu_panel->setAutoFillBackground(true);
    if (mu_scroll && mu_scroll->viewport()) {
      mu_scroll->setPalette(mpal);
      mu_scroll->viewport()->setPalette(mpal);
      mu_scroll->viewport()->setAutoFillBackground(true);
    }
    if (mu_container) {
      mu_container->setPalette(mpal);
      mu_container->setAutoFillBackground(true);
    }
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) mu_panel->setStyle(fusion);
    for (QWidget* w : mu_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(mpal);
    }
  };
  auto refresh_mu_panel = [&mu_report, mu_summary, mu_cards_layout, style_mu_panel]() {
    while (mu_cards_layout->count() > 0) {
      QLayoutItem* item = mu_cards_layout->takeAt(0);
      if (item->widget()) item->widget()->deleteLater();
      delete item;
    }
    auto make_card = [&]() {
      auto* card = new QFrame;
      card->setObjectName(QStringLiteral("mu_card"));
      card->setFrameShape(QFrame::StyledPanel);
      card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
      auto* cl = new QVBoxLayout(card);
      cl->setContentsMargins(6, 5, 6, 5);
      cl->setSpacing(3);
      return std::make_pair(card, cl);
    };
    auto act_short = [](s100::ManualUpdateAction a) -> QString {
      switch (a) {
        case s100::ManualUpdateAction::Add: return QStringLiteral("ADD");
        case s100::ManualUpdateAction::Delete: return QStringLiteral("DEL");
        case s100::ManualUpdateAction::Modify: return QStringLiteral("MOD");
      }
      return QStringLiteral("ADD");
    };
    auto alert_short = [](s100::ManualUpdateAlertLevel lvl) -> QString {
      switch (lvl) {
        case s100::ManualUpdateAlertLevel::None: return QStringLiteral("NONE");
        case s100::ManualUpdateAlertLevel::Indication: return QStringLiteral("IND");
        case s100::ManualUpdateAlertLevel::Warning: return QStringLiteral("WARN");
        case s100::ManualUpdateAlertLevel::Alarm: return QStringLiteral("ALARM");
      }
      return QStringLiteral("NONE");
    };

    mu_summary->setText(
        QStringLiteral("Active: %1 | Arch: %2 | Alarm: %3")
            .arg(mu_report.active_count)
            .arg(mu_report.archived_count)
            .arg(mu_report.alarm_count));

    // Card 1: Manual Updates Summary
    {
      auto [card, cl] = make_card();
      cl->addWidget(new QLabel(QStringLiteral("<b>Manual Updates Summary</b>")));
      auto* l1 = new QLabel(
          QStringLiteral("Catalogue: %1 Symbols (8P/3C/3S)")
              .arg(mu_report.catalogue_symbol_count));
      l1->setWordWrap(true);
      cl->addWidget(l1);
      auto* l2 = new QLabel(
          QStringLiteral("Safety Contour: %1 m | ENC: Preserved")
              .arg(mu_report.safety_contour_m, 0, 'f', 1));
      l2->setWordWrap(true);
      cl->addWidget(l2);
      auto* l3 = new QLabel(
          QStringLiteral("Active: %1 | Archived: %2 | Valid: %3/%4")
              .arg(mu_report.active_count)
              .arg(mu_report.archived_count)
              .arg(mu_report.valid_count)
              .arg(mu_report.total_count));
      l3->setWordWrap(true);
      cl->addWidget(l3);
      auto* l4 = new QLabel(
          QStringLiteral("Alerts: Alarm=%1 | Warn=%2 | Ind=%3")
              .arg(mu_report.alarm_count)
              .arg(mu_report.warning_count)
              .arg(mu_report.indication_count));
      l4->setWordWrap(true);
      cl->addWidget(l4);
      mu_cards_layout->addWidget(card);
    }

    // Card 2: Updates & Alerts Table
    {
      auto [card, cl] = make_card();
      cl->addWidget(new QLabel(QStringLiteral("<b>Updates &amp; Alerts Table</b>")));
      if (mu_report.results.empty()) {
        cl->addWidget(new QLabel(QStringLiteral("No manual updates loaded.")));
      } else {
        auto* tbl = new QTableWidget(static_cast<int>(mu_report.results.size()), 5);
        tbl->setHorizontalHeaderLabels({QStringLiteral("ID"), QStringLiteral("Act"),
                                        QStringLiteral("Symbol"), QStringLiteral("Alert"),
                                        QStringLiteral("Status")});
        tbl->verticalHeader()->setVisible(false);
        tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
        tbl->setSelectionMode(QAbstractItemView::NoSelection);
        tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        tbl->setColumnWidth(0, 44);
        tbl->setColumnWidth(1, 32);
        tbl->setColumnWidth(2, 92);
        tbl->setColumnWidth(3, 46);
        tbl->setColumnWidth(4, 56);
        for (int r = 0; r < static_cast<int>(mu_report.results.size()); ++r) {
          const auto& entry = mu_report.results[r];
          tbl->setRowHeight(r, 22);
          const QString sym_txt = entry.resolved_symbol_name.empty()
                                      ? QString::fromStdString(entry.spec.symbol_key)
                                      : QString::fromStdString(entry.resolved_symbol_name);
          const QString st_txt = !entry.valid
                                     ? QStringLiteral("INVALID")
                                     : (entry.spec.archived ? QStringLiteral("ARCH")
                                                            : QStringLiteral("ACTIVE"));
          tbl->setItem(r, 0, new QTableWidgetItem(QString::fromStdString(entry.spec.id)));
          tbl->setItem(r, 1, new QTableWidgetItem(act_short(entry.spec.action)));
          tbl->setItem(r, 2, new QTableWidgetItem(sym_txt));
          tbl->setItem(r, 3, new QTableWidgetItem(alert_short(entry.alert_level)));
          tbl->setItem(r, 4, new QTableWidgetItem(st_txt));
        }
        const int total_h = 26 + static_cast<int>(mu_report.results.size()) * 22 + 4;
        tbl->setFixedHeight(std::min(total_h, 240));
        cl->addWidget(tbl);
      }
      mu_cards_layout->addWidget(card);
    }

    mu_cards_layout->addStretch();
    style_mu_panel();
  };
  auto relayout_mu_split = [split, layer_list, mu_panel]() {
    if (!mu_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 220 : 0;
    const int rw = mu_panel->maximumWidth() < 10000 ? mu_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes;
    for (int k = 0; k < split->count(); ++k) sizes.append(0);
    if (sizes.size() >= 3) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int m_idx = split->indexOf(mu_panel);
      if (m_idx >= 0 && m_idx < sizes.size()) sizes[m_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(mu_close, &QPushButton::clicked, mu_panel,
                   [mu_panel]() { mu_panel->setVisible(false); });
  auto* mu_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+M")), &win);
  QObject::connect(mu_shortcut, &QShortcut::activated, mu_panel,
                   [mu_panel, refresh_mu_panel, relayout_mu_split, split]() {
                     const bool show = !mu_panel->isVisible();
                     if (show) refresh_mu_panel();
                     mu_panel->setVisible(show);
                     if (show) {
                       relayout_mu_split();
                       QTimer::singleShot(0, split, relayout_mu_split);
                     }
                   });
  auto style_dc_panel = [&palette_name, dc_panel, dc_scroll, dc_container]() {
    QString bg = QStringLiteral("#f5f7fa");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6ecf2");
    QString fg = QStringLiteral("#1a1f26");
    QString border = QStringLiteral("#c5cfd9");
    if (palette_name == QLatin1String("Dusk")) {
      bg = QStringLiteral("#2c3846");
      card_bg = QStringLiteral("#354354");
      tbl_bg = QStringLiteral("#2f3c4b");
      hdr_bg = QStringLiteral("#3d4d60");
      fg = QStringLiteral("#dce4ec");
      border = QStringLiteral("#56697e");
    } else if (palette_name == QLatin1String("Night")) {
      bg = QStringLiteral("#141a22");
      card_bg = QStringLiteral("#1b232e");
      tbl_bg = QStringLiteral("#18202a");
      hdr_bg = QStringLiteral("#222d3b");
      fg = QStringLiteral("#c2cedb");
      border = QStringLiteral("#344456");
    }
    const QString qss = QStringLiteral(
        "#dc_panel { background-color: %1; color: %5; }"
        "#dc_panel QLabel { color: %5; background: transparent; }"
        "#dc_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#dc_panel QScrollArea, #dc_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#dc_panel QFrame#dc_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#dc_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#dc_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    dc_panel->setStyleSheet(qss);
    QPalette dpal = dc_panel->palette();
    dpal.setColor(QPalette::Window, QColor(bg));
    dpal.setColor(QPalette::Base, QColor(tbl_bg));
    dpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    dpal.setColor(QPalette::Button, QColor(card_bg));
    dpal.setColor(QPalette::WindowText, QColor(fg));
    dpal.setColor(QPalette::Text, QColor(fg));
    dpal.setColor(QPalette::ButtonText, QColor(fg));
    dc_panel->setPalette(dpal);
    dc_panel->setAutoFillBackground(true);
    dc_scroll->setPalette(dpal);
    dc_scroll->setAutoFillBackground(true);
    if (dc_scroll->viewport()) {
      dc_scroll->viewport()->setPalette(dpal);
      dc_scroll->viewport()->setAutoFillBackground(true);
    }
    dc_container->setPalette(dpal);
    dc_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) dc_panel->setStyle(fusion);
    for (QWidget* w : dc_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(dpal);
    }
  };
  auto refresh_dc_panel = [&dc_report, dc_summary, dc_cards_layout, style_dc_panel]() {
    while (dc_cards_layout->count() > 0) {
      QLayoutItem* item = dc_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    const QString verdict_str =
        dc_report.verdict == s100::DisplayControlsVerdict::Pass
            ? QStringLiteral("PASS")
            : (dc_report.verdict == s100::DisplayControlsVerdict::PassWithWarning
                   ? QStringLiteral("PASS_WITH_WARNING")
                   : QStringLiteral("FAIL"));
    dc_summary->setText(QStringLiteral("Verdict: %1 | RGB: %2/%3/%4")
                            .arg(verdict_str)
                            .arg(dc_report.red_steps)
                            .arg(dc_report.green_steps)
                            .arg(dc_report.blue_steps));
    auto lighting_lbl = [](s100::BridgeLighting l) -> QString {
      switch (l) {
        case s100::BridgeLighting::BrightSunlight: return QStringLiteral("Bright Sun");
        case s100::BridgeLighting::GeneralDaylight: return QStringLiteral("Daylight");
        case s100::BridgeLighting::Twilight: return QStringLiteral("Twilight");
        case s100::BridgeLighting::NightDarkenedBridge: return QStringLiteral("Night");
      }
      return QStringLiteral("Unknown");
    };
    auto table_lbl = [](s100::DisplayColourTable t) -> QString {
      switch (t) {
        case s100::DisplayColourTable::Day: return QStringLiteral("Day");
        case s100::DisplayColourTable::Dusk: return QStringLiteral("Dusk");
        case s100::DisplayColourTable::Night: return QStringLiteral("Night");
      }
      return QStringLiteral("Unknown");
    };
    auto mode_lbl = [](s100::DisplayControlMode m) -> QString {
      return m == s100::DisplayControlMode::SingleBrilliance
                 ? QStringLiteral("Single Brilliance")
                 : QStringLiteral("Contrast & Brightness");
    };
    auto ch_lbl = [](s100::DisplayControlChannelKind k) -> QString {
      switch (k) {
        case s100::DisplayControlChannelKind::Brilliance: return QStringLiteral("Brilliance");
        case s100::DisplayControlChannelKind::Contrast: return QStringLiteral("Contrast");
        case s100::DisplayControlChannelKind::Brightness: return QStringLiteral("Brightness");
      }
      return QStringLiteral("Channel");
    };
    // Card 1: Controls Compliance Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("dc_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(3);
    auto* sum_hdr = new QLabel(QStringLiteral("<b>Controls Compliance Summary</b>"));
    sum_lay->addWidget(sum_hdr);
    auto add_line = [sum_lay](const QString& txt) {
      auto* lb = new QLabel(txt);
      lb->setWordWrap(true);
      sum_lay->addWidget(lb);
    };
    add_line(QStringLiteral("Lighting / Table: %1 / %2 (%3)")
                 .arg(lighting_lbl(dc_report.lighting))
                 .arg(table_lbl(dc_report.colour_table))
                 .arg(dc_report.lighting_table_ok ? QStringLiteral("OK") : QStringLiteral("FAIL")));
    add_line(QStringLiteral("Control Mode: %1").arg(mode_lbl(dc_report.control_mode)));
    add_line(QStringLiteral("Calibration: %1")
                 .arg(dc_report.uncalibrated_warning ? QStringLiteral("Uncalibrated Warning")
                                                     : QStringLiteral("Calibrated")));
    add_line(QStringLiteral("BLKADJ01: %1 | Black Level: %2")
                 .arg((dc_report.blkadj_trigger_ok && dc_report.blkadj_callable_on_demand)
                          ? QStringLiteral("OK")
                          : QStringLiteral("FAIL"))
                 .arg(dc_report.black_level_ok ? QStringLiteral("OK") : QStringLiteral("CUTOFF")));
    add_line(QStringLiteral("RGB Steps: %1/%2/%3 (%4)")
                 .arg(dc_report.red_steps)
                 .arg(dc_report.green_steps)
                 .arg(dc_report.blue_steps)
                 .arg(dc_report.rgb_capability_ok ? QStringLiteral("OK") : QStringLiteral("FAIL")));
    add_line(QStringLiteral("Overall Verdict: %1").arg(verdict_str));
    dc_cards_layout->addWidget(sum_card);
    // Card 2: Controls & Checks Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("dc_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    auto* tbl_hdr = new QLabel(QStringLiteral("<b>Controls &amp; Checks Table</b>"));
    tbl_lay->addWidget(tbl_hdr);
    const int total_rows = static_cast<int>(dc_report.channel_results.size()) + 4;
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Item"), QStringLiteral("Cur"),
                                    QStringLiteral("Cal/Req"), QStringLiteral("Status")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setColumnWidth(0, 74);
    tbl->setColumnWidth(1, 76);
    tbl->setColumnWidth(2, 60);
    tbl->setColumnWidth(3, 60);
    tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    tbl->horizontalHeader()->setFixedHeight(22);
    int row = 0;
    auto set_row = [tbl](int r, const QString& c0, const QString& c1,
                         const QString& c2, const QString& c3) {
      tbl->setItem(r, 0, new QTableWidgetItem(c0));
      tbl->setItem(r, 1, new QTableWidgetItem(c1));
      tbl->setItem(r, 2, new QTableWidgetItem(c2));
      tbl->setItem(r, 3, new QTableWidgetItem(c3));
      tbl->setRowHeight(r, 20);
    };
    for (const auto& cr : dc_report.channel_results) {
      const QString st = !cr.infra_ok
                             ? QStringLiteral("FAIL")
                             : (cr.is_uncalibrated ? QStringLiteral("WARN") : QStringLiteral("CAL"));
      set_row(row++, ch_lbl(cr.spec.kind),
              QStringLiteral("%1%").arg(cr.spec.current_pct, 0, 'f', 1),
              QStringLiteral("%1%").arg(cr.spec.calibrated_pct, 0, 'f', 1), st);
    }
    set_row(row++, QStringLiteral("Light/Table"), table_lbl(dc_report.colour_table),
            lighting_lbl(dc_report.lighting),
            dc_report.lighting_table_ok ? QStringLiteral("PASS") : QStringLiteral("FAIL"));
    set_row(row++, QStringLiteral("BLKADJ01"),
            dc_report.blkadj_required ? QStringLiteral("Req") : QStringLiteral("Opt"),
            QStringLiteral("On-Dem"),
            (dc_report.blkadj_trigger_ok && dc_report.blkadj_callable_on_demand)
                ? QStringLiteral("PASS") : QStringLiteral("FAIL"));
    set_row(row++, QStringLiteral("Black Lvl"),
            dc_report.black_level_ok ? QStringLiteral("Visible") : QStringLiteral("Cutoff"),
            QStringLiteral("Visible"),
            dc_report.black_level_ok ? QStringLiteral("PASS") : QStringLiteral("FAIL"));
    set_row(row++, QStringLiteral("RGB Steps"),
            QStringLiteral("%1/%2/%3").arg(dc_report.red_steps).arg(dc_report.green_steps).arg(dc_report.blue_steps),
            QStringLiteral(">=256"),
            dc_report.rgb_capability_ok ? QStringLiteral("PASS") : QStringLiteral("FAIL"));
    tbl->setFixedHeight(22 + total_rows * 20 + 4);
    tbl_lay->addWidget(tbl);
    dc_cards_layout->addWidget(tbl_card);
    dc_cards_layout->addStretch();
    style_dc_panel();
  };
  auto relayout_dc_split = [split, layer_list, dc_panel]() {
    if (!dc_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = dc_panel->maximumWidth() < 10000 ? dc_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int d_idx = split->indexOf(dc_panel);
      if (d_idx >= 0 && d_idx < sizes.size()) sizes[d_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(dc_close, &QPushButton::clicked, dc_panel,
                   [dc_panel]() { dc_panel->setVisible(false); });
  auto* dc_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+L")), &win);
  QObject::connect(dc_shortcut, &QShortcut::activated, dc_panel,
                   [dc_panel, refresh_dc_panel, relayout_dc_split, split]() {
                     const bool show = !dc_panel->isVisible();
                     if (show) refresh_dc_panel();
                     dc_panel->setVisible(show);
                     if (show) {
                       relayout_dc_split();
                       QTimer::singleShot(0, split, relayout_dc_split);
                     }
                   });
  auto style_du_panel = [&palette_name, du_panel, du_scroll, du_container]() {
    QString bg = QStringLiteral("#f5f7fa");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6ecf2");
    QString fg = QStringLiteral("#1a1f26");
    QString border = QStringLiteral("#c5cfd9");
    if (palette_name == QLatin1String("Dusk")) {
      bg = QStringLiteral("#2c3846");
      card_bg = QStringLiteral("#354354");
      tbl_bg = QStringLiteral("#2f3c4b");
      hdr_bg = QStringLiteral("#3d4d60");
      fg = QStringLiteral("#dce4ec");
      border = QStringLiteral("#56697e");
    } else if (palette_name == QLatin1String("Night")) {
      bg = QStringLiteral("#141a22");
      card_bg = QStringLiteral("#1b232e");
      tbl_bg = QStringLiteral("#18202a");
      hdr_bg = QStringLiteral("#222d3b");
      fg = QStringLiteral("#c2cedb");
      border = QStringLiteral("#344456");
    }
    const QString qss = QStringLiteral(
        "#du_panel { background-color: %1; color: %5; }"
        "#du_panel QLabel { color: %5; background: transparent; }"
        "#du_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#du_panel QScrollArea, #du_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#du_panel QFrame#du_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#du_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#du_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    du_panel->setStyleSheet(qss);
    QPalette upal = du_panel->palette();
    upal.setColor(QPalette::Window, QColor(bg));
    upal.setColor(QPalette::Base, QColor(tbl_bg));
    upal.setColor(QPalette::AlternateBase, QColor(card_bg));
    upal.setColor(QPalette::Button, QColor(card_bg));
    upal.setColor(QPalette::WindowText, QColor(fg));
    upal.setColor(QPalette::Text, QColor(fg));
    upal.setColor(QPalette::ButtonText, QColor(fg));
    du_panel->setPalette(upal);
    du_panel->setAutoFillBackground(true);
    du_scroll->setPalette(upal);
    du_scroll->setAutoFillBackground(true);
    if (du_scroll->viewport()) {
      du_scroll->viewport()->setPalette(upal);
      du_scroll->viewport()->setAutoFillBackground(true);
    }
    du_container->setPalette(upal);
    du_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) du_panel->setStyle(fusion);
    for (QWidget* w : du_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(upal);
    }
  };
  auto refresh_du_panel = [&du_report, du_summary, du_cards_layout, style_du_panel]() {
    while (du_cards_layout->count() > 0) {
      QLayoutItem* item = du_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    const QString verdict_str =
        du_report.verdict == s100::DatasetUpdatingVerdict::Pass
            ? QStringLiteral("PASS")
            : (du_report.verdict == s100::DatasetUpdatingVerdict::PassWithNotices
                   ? QStringLiteral("PASS_WITH_NOTICES")
                   : QStringLiteral("ATTENTION_REQUIRED"));
    du_summary->setText(QStringLiteral("Applied: %1 | Rej: %2 | Disc: %3")
                            .arg(du_report.applied_count)
                            .arg(du_report.rejected_count)
                            .arg(du_report.discarded_count));
    // Card 1: Updating Governance Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("du_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(3);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>Updating Governance Summary</b>")));
    auto add_line = [sum_lay](const QString& txt) {
      auto* lb = new QLabel(txt);
      lb->setWordWrap(true);
      sum_lay->addWidget(lb);
    };
    add_line(QStringLiteral("Verdict: %1").arg(verdict_str));
    add_line(QStringLiteral("Counts: App=%1 | Rej=%2 | Disc=%3 | Canc=%4")
                 .arg(du_report.applied_count)
                 .arg(du_report.rejected_count)
                 .arg(du_report.discarded_count)
                 .arg(du_report.cancelled_count));
    add_line(QStringLiteral("Status: %1")
                 .arg(du_report.not_up_to_date_indication
                          ? QString::fromStdString(du_report.not_up_to_date_text)
                          : QStringLiteral("Chart information up to date")));
    add_line(QStringLiteral("Cancel Policy: %1 (%2 notice)")
                 .arg(du_report.cancelled_policy == s100::CancelledDatasetPolicy::BlockView
                          ? QStringLiteral("BlockView")
                          : QStringLiteral("ViewWithWarning"))
                 .arg(du_report.cancelled_notices.size()));
    add_line(QStringLiteral("SECOM: %1/%2 Sel | %3 Act | %4 Ack")
                 .arg(du_report.secom_selected_services)
                 .arg(du_report.secom_total_services)
                 .arg(du_report.secom_active_subscriptions)
                 .arg(du_report.secom_receipt_acks.size()));
    du_cards_layout->addWidget(sum_card);
    // Card 2: Update Log & Authority Summary Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("du_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Update Log &amp; Authority Summary</b>")));
    const int nrows = static_cast<int>(du_report.log_entries.size());
    auto* tbl = new QTableWidget(nrows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Dataset"), QStringLiteral("Ed/U"),
                                    QStringLiteral("Type"), QStringLiteral("Result")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setColumnWidth(0, 96);
    tbl->setColumnWidth(1, 38);
    tbl->setColumnWidth(2, 42);
    tbl->setColumnWidth(3, 94);
    tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    tbl->horizontalHeader()->setFixedHeight(22);
    auto disp_short = [](s100::UpdateDisposition d) -> QString {
      switch (d) {
        case s100::UpdateDisposition::Applied: return QStringLiteral("APPLIED");
        case s100::UpdateDisposition::RejectedAuthIntegrity: return QStringLiteral("AUTH FAIL");
        case s100::UpdateDisposition::RejectedSequenceGap: return QStringLiteral("SEQ GAP");
        case s100::UpdateDisposition::RejectedDuplicateOrStale: return QStringLiteral("DUP/STALE");
        case s100::UpdateDisposition::DiscardedNotInSysdb: return QStringLiteral("DISCARD");
        case s100::UpdateDisposition::CancelledBlocked: return QStringLiteral("CANC-BLK");
        case s100::UpdateDisposition::CancelledViewWithWarning: return QStringLiteral("CANC-WARN");
      }
      return QStringLiteral("OTHER");
    };
    for (int r = 0; r < nrows; ++r) {
      const auto& le = du_report.log_entries[static_cast<std::size_t>(r)];
      tbl->setItem(r, 0, new QTableWidgetItem(QString::fromStdString(le.dataset_id)));
      tbl->setItem(r, 1, new QTableWidgetItem(QStringLiteral("%1/%2").arg(le.edition_number).arg(le.update_number)));
      tbl->setItem(r, 2, new QTableWidgetItem(le.application_type == s100::UpdateApplicationType::Automatic ? QStringLiteral("Auto") : QStringLiteral("Man")));
      tbl->setItem(r, 3, new QTableWidgetItem(disp_short(le.disposition)));
      tbl->setRowHeight(r, 20);
    }
    tbl->setFixedHeight(22 + nrows * 20 + 4);
    tbl_lay->addWidget(tbl);
    if (!du_report.authority_summaries.empty()) {
      QStringList parts;
      for (const auto& asr : du_report.authority_summaries) {
        parts << QStringLiteral("%1 (%2 ds, %3 upd)")
                     .arg(QString::fromStdString(asr.issuing_authority))
                     .arg(asr.affected_datasets.size())
                     .arg(asr.update_numbers.size());
      }
      auto* auth_lbl = new QLabel(QStringLiteral("Authorities: ") + parts.join(QStringLiteral("; ")));
      auth_lbl->setWordWrap(true);
      tbl_lay->addWidget(auth_lbl);
    }
    du_cards_layout->addWidget(tbl_card);
    du_cards_layout->addStretch();
    style_du_panel();
  };
  auto relayout_du_split = [split, layer_list, du_panel]() {
    if (!du_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = du_panel->maximumWidth() < 10000 ? du_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int u_idx = split->indexOf(du_panel);
      if (u_idx >= 0 && u_idx < sizes.size()) sizes[u_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(du_close, &QPushButton::clicked, du_panel,
                   [du_panel]() { du_panel->setVisible(false); });
  auto* du_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+U")), &win);
  QObject::connect(du_shortcut, &QShortcut::activated, du_panel,
                   [du_panel, refresh_du_panel, relayout_du_split, split]() {
                     const bool show = !du_panel->isVisible();
                     if (show) refresh_du_panel();
                     du_panel->setVisible(show);
                     if (show) {
                       relayout_du_split();
                       QTimer::singleShot(0, split, relayout_du_split);
                     }
                   });
  auto style_ic_panel = [&palette_name, ic_panel, ic_scroll, ic_container]() {
    QString bg = QStringLiteral("#f5f7fa");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6ecf2");
    QString fg = QStringLiteral("#1a1f26");
    QString border = QStringLiteral("#c5cfd9");
    if (palette_name == QLatin1String("Dusk")) {
      bg = QStringLiteral("#2c3846");
      card_bg = QStringLiteral("#354354");
      tbl_bg = QStringLiteral("#2f3c4b");
      hdr_bg = QStringLiteral("#3d4d60");
      fg = QStringLiteral("#dce4ec");
      border = QStringLiteral("#56697e");
    } else if (palette_name == QLatin1String("Night")) {
      bg = QStringLiteral("#141a22");
      card_bg = QStringLiteral("#1b232e");
      tbl_bg = QStringLiteral("#18202a");
      hdr_bg = QStringLiteral("#222d3b");
      fg = QStringLiteral("#c2cedb");
      border = QStringLiteral("#344456");
    }
    const QString qss = QStringLiteral(
        "#ic_panel { background-color: %1; color: %5; }"
        "#ic_panel QLabel { color: %5; background: transparent; }"
        "#ic_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#ic_panel QScrollArea, #ic_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#ic_panel QFrame#ic_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#ic_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#ic_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    ic_panel->setStyleSheet(qss);
    QPalette ipal = ic_panel->palette();
    ipal.setColor(QPalette::Window, QColor(bg));
    ipal.setColor(QPalette::Base, QColor(tbl_bg));
    ipal.setColor(QPalette::AlternateBase, QColor(card_bg));
    ipal.setColor(QPalette::Button, QColor(card_bg));
    ipal.setColor(QPalette::WindowText, QColor(fg));
    ipal.setColor(QPalette::Text, QColor(fg));
    ipal.setColor(QPalette::ButtonText, QColor(fg));
    ic_panel->setPalette(ipal);
    ic_panel->setAutoFillBackground(true);
    ic_scroll->setPalette(ipal);
    ic_scroll->setAutoFillBackground(true);
    if (ic_scroll->viewport()) {
      ic_scroll->viewport()->setPalette(ipal);
      ic_scroll->viewport()->setAutoFillBackground(true);
    }
    ic_container->setPalette(ipal);
    ic_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) ic_panel->setStyle(fusion);
    for (QWidget* w : ic_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(ipal);
    }
  };
  auto refresh_ic_panel = [&ic_report, ic_summary, ic_cards_layout, style_ic_panel]() {
    while (ic_cards_layout->count() > 0) {
      QLayoutItem* item = ic_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    const QString verdict_str =
        ic_report.verdict == s100::IcVerdict::Pass
            ? QStringLiteral("PASS")
            : (ic_report.verdict == s100::IcVerdict::TieBreakNeeded
                   ? QStringLiteral("TIE_BREAK_NEEDED")
                   : QStringLiteral("FALLBACK_PASS_THROUGH"));
    const QString sel_str =
        ic_report.selection_status == s100::IcSelectionStatus::MatchedSinglePdc
            ? QStringLiteral("MatchedSinglePdc")
            : (ic_report.selection_status == s100::IcSelectionStatus::MatchedByTieBreak
                   ? QStringLiteral("MatchedByTieBreak")
                   : (ic_report.selection_status == s100::IcSelectionStatus::TieBreakRequired
                          ? QStringLiteral("TieBreakRequired")
                          : (ic_report.selection_status == s100::IcSelectionStatus::NoMatchingPdc
                                 ? QStringLiteral("NoMatchingPdc")
                                 : QStringLiteral("DisabledLevel0"))));
    ic_summary->setText(QStringLiteral("PDC: %1 | Level: %2/%3")
                            .arg(ic_report.active_pdc_id.empty() ? QStringLiteral("NONE")
                                                                 : QString::fromStdString(ic_report.active_pdc_id))
                            .arg(ic_report.effective_level)
                            .arg(ic_report.requested_level));
    // Card 1: Interoperability Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("ic_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(3);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>Interoperability Summary</b>")));
    auto add_line = [sum_lay](const QString& txt) {
      auto* lb = new QLabel(txt);
      lb->setWordWrap(true);
      sum_lay->addWidget(lb);
    };
    add_line(QStringLiteral("Catalogue: %1 (Ed %2)")
                 .arg(QString::fromStdString(ic_report.catalogue_id))
                 .arg(QString::fromStdString(ic_report.catalogue_edition)));
    add_line(QStringLiteral("Status: %1 | Radar: %2")
                 .arg(sel_str)
                 .arg(ic_report.radar_overlay_on ? QStringLiteral("ON") : QStringLiteral("OFF")));
    add_line(QStringLiteral("Emitted: %1 | Interlv: %2 | Pass: %3")
                 .arg(ic_report.emitted_count)
                 .arg(ic_report.interleaved_count)
                 .arg(ic_report.passed_through_count));
    add_line(QStringLiteral("Supp: Cls=%1 Inst=%2 | Hyb=%3 (Cons=%4)")
                 .arg(ic_report.suppressed_class_count)
                 .arg(ic_report.suppressed_instance_count)
                 .arg(ic_report.hybrid_emitted_count)
                 .arg(ic_report.consumed_by_hybrid_count));
    add_line(QStringLiteral("Overall Verdict: %1").arg(verdict_str));
    ic_cards_layout->addWidget(sum_card);
    // Card 2: Output Stream & Suppressions Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("ic_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Output Stream &amp; Suppressions</b>")));
    const int total_rows = static_cast<int>(ic_report.output_features.size() + ic_report.suppressed_features.size());
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Feature"), QStringLiteral("Plane"),
                                    QStringLiteral("Prio"), QStringLiteral("Disp")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setColumnWidth(0, 92);
    tbl->setColumnWidth(1, 66);
    tbl->setColumnWidth(2, 34);
    tbl->setColumnWidth(3, 78);
    tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    tbl->horizontalHeader()->setFixedHeight(22);
    auto disp_short = [](s100::IcFeatureDisposition d) -> QString {
      switch (d) {
        case s100::IcFeatureDisposition::PassedThrough: return QStringLiteral("PASS");
        case s100::IcFeatureDisposition::Interleaved: return QStringLiteral("INTERLV");
        case s100::IcFeatureDisposition::SuppressedByClass: return QStringLiteral("SUPP-CLS");
        case s100::IcFeatureDisposition::SuppressedByInstance: return QStringLiteral("SUPP-INS");
        case s100::IcFeatureDisposition::ConsumedByHybrid: return QStringLiteral("HYB-CONS");
        case s100::IcFeatureDisposition::EmittedHybrid: return QStringLiteral("HYBRID");
      }
      return QStringLiteral("PASS");
    };
    int row = 0;
    auto put_feat = [&](const s100::IcOutputFeature& f) {
      tbl->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(f.feature_id)));
      tbl->setItem(row, 1, new QTableWidgetItem(QStringLiteral("%1(%2%3)")
                                                    .arg(QString::fromStdString(f.plane_id))
                                                    .arg(f.plane_order >= 0 ? QStringLiteral("+") : QStringLiteral(""))
                                                    .arg(f.plane_order)));
      tbl->setItem(row, 2, new QTableWidgetItem(QString::number(f.drawing_priority)));
      tbl->setItem(row, 3, new QTableWidgetItem(disp_short(f.disposition)));
      tbl->setRowHeight(row, 20);
      ++row;
    };
    for (const auto& f : ic_report.output_features) put_feat(f);
    for (const auto& f : ic_report.suppressed_features) put_feat(f);
    tbl->setFixedHeight(22 + total_rows * 20 + 4);
    tbl_lay->addWidget(tbl);
    ic_cards_layout->addWidget(tbl_card);
    ic_cards_layout->addStretch();
    style_ic_panel();
  };
  auto relayout_ic_split = [split, layer_list, ic_panel]() {
    if (!ic_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = ic_panel->maximumWidth() < 10000 ? ic_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int r_idx = split->indexOf(ic_panel);
      if (r_idx >= 0 && r_idx < sizes.size()) sizes[r_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(ic_close, &QPushButton::clicked, ic_panel,
                   [ic_panel]() { ic_panel->setVisible(false); });
  auto* ic_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+R")), &win);
  QObject::connect(ic_shortcut, &QShortcut::activated, ic_panel,
                   [ic_panel, refresh_ic_panel, relayout_ic_split, split]() {
                     const bool show = !ic_panel->isVisible();
                     if (show) refresh_ic_panel();
                     ic_panel->setVisible(show);
                     if (show) {
                       relayout_ic_split();
                       QTimer::singleShot(0, split, relayout_ic_split);
                     }
                   });
  auto style_lp_panel = [&palette_name, lp_panel, lp_scroll, lp_container]() {
    QString bg = QStringLiteral("#f5f7fa");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6ecf2");
    QString fg = QStringLiteral("#1a1f26");
    QString border = QStringLiteral("#c5cfd9");
    if (palette_name == QLatin1String("Dusk")) {
      bg = QStringLiteral("#2c3846");
      card_bg = QStringLiteral("#354354");
      tbl_bg = QStringLiteral("#2f3c4b");
      hdr_bg = QStringLiteral("#3d4d60");
      fg = QStringLiteral("#dce4ec");
      border = QStringLiteral("#56697e");
    } else if (palette_name == QLatin1String("Night")) {
      bg = QStringLiteral("#141a22");
      card_bg = QStringLiteral("#1b232e");
      tbl_bg = QStringLiteral("#18202a");
      hdr_bg = QStringLiteral("#222d3b");
      fg = QStringLiteral("#c2cedb");
      border = QStringLiteral("#344456");
    }
    const QString qss = QStringLiteral(
        "#lp_panel { background-color: %1; color: %5; }"
        "#lp_panel QLabel { color: %5; background: transparent; }"
        "#lp_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#lp_panel QScrollArea, #lp_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#lp_panel QFrame#lp_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#lp_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#lp_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    lp_panel->setStyleSheet(qss);
    QPalette lpal = lp_panel->palette();
    lpal.setColor(QPalette::Window, QColor(bg));
    lpal.setColor(QPalette::Base, QColor(tbl_bg));
    lpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    lpal.setColor(QPalette::Button, QColor(card_bg));
    lpal.setColor(QPalette::WindowText, QColor(fg));
    lpal.setColor(QPalette::Text, QColor(fg));
    lpal.setColor(QPalette::ButtonText, QColor(fg));
    lp_panel->setPalette(lpal);
    lp_panel->setAutoFillBackground(true);
    lp_scroll->setPalette(lpal);
    lp_scroll->setAutoFillBackground(true);
    if (lp_scroll->viewport()) {
      lp_scroll->viewport()->setPalette(lpal);
      lp_scroll->viewport()->setAutoFillBackground(true);
    }
    lp_container->setPalette(lpal);
    lp_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) lp_panel->setStyle(fusion);
    for (QWidget* w : lp_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(lpal);
    }
  };
  auto refresh_lp_panel = [&lp_report, lp_summary, lp_cards_layout, style_lp_panel]() {
    while (lp_cards_layout->count() > 0) {
      QLayoutItem* item = lp_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    const QString verdict_str =
        lp_report.verdict == s100::LpVerdict::Pass
            ? QStringLiteral("PASS")
            : (lp_report.verdict == s100::LpVerdict::PartialFallback
                   ? QStringLiteral("PARTIAL_FALLBACK")
                   : (lp_report.verdict == s100::LpVerdict::FallbackToSource
                          ? QStringLiteral("FALLBACK_TO_SOURCE")
                          : QStringLiteral("CONFLICT_DETECTED")));
    lp_summary->setText(QStringLiteral("Lang: %1 (fb: %2) | Cov: %3%")
                            .arg(QString::fromStdString(lp_report.requested_language))
                            .arg(QString::fromStdString(lp_report.fallback_language))
                            .arg(lp_report.coverage_pct, 0, 'f', 1));
    // Card 1: Language Pack Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("lp_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(3);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>Language Pack Summary</b>")));
    auto add_line = [sum_lay](const QString& txt) {
      auto* lb = new QLabel(txt);
      lb->setWordWrap(true);
      sum_lay->addWidget(lb);
    };
    add_line(QStringLiteral("Target / Fallback: %1 / %2")
                 .arg(QString::fromStdString(lp_report.requested_language))
                 .arg(QString::fromStdString(lp_report.fallback_language)));
    add_line(QStringLiteral("Verdict: %1 | Coverage: %2%")
                 .arg(verdict_str)
                 .arg(lp_report.coverage_pct, 0, 'f', 1));
    add_line(QStringLiteral("Applied: %1/%2 | Fallback: %3")
                 .arg(lp_report.applied_count)
                 .arg(lp_report.total_source_nodes)
                 .arg(lp_report.fallback_count));
    add_line(QStringLiteral("Drift: %1 | Skip: %2 | Unres: %3")
                 .arg(lp_report.drift_count)
                 .arg(lp_report.skipped_status_count)
                 .arg(lp_report.unresolved_path_count));
    add_line(QStringLiteral("Conflicts: Dup=%1 | Mismatch=%2")
                 .arg(lp_report.duplicate_pack_conflicts)
                 .arg(lp_report.resource_mismatch_count));
    lp_cards_layout->addWidget(sum_card);
    // Card 2: Translations & Audit Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("lp_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Translations &amp; Audit Table</b>")));
    const int total_rows = static_cast<int>(lp_report.resolved_nodes.size() + lp_report.audit_entries.size());
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Res"), QStringLiteral("Path"),
                                    QStringLiteral("Text"), QStringLiteral("Status")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setColumnWidth(0, 58);
    tbl->setColumnWidth(1, 78);
    tbl->setColumnWidth(2, 74);
    tbl->setColumnWidth(3, 60);
    tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    tbl->horizontalHeader()->setFixedHeight(22);
    auto disp_short = [](s100::LpItemDisposition d) -> QString {
      switch (d) {
        case s100::LpItemDisposition::Applied: return QStringLiteral("APPLIED");
        case s100::LpItemDisposition::SourceFallback: return QStringLiteral("FALLBACK");
        case s100::LpItemDisposition::SkippedNew: return QStringLiteral("SKIP-NEW");
        case s100::LpItemDisposition::SkippedModified: return QStringLiteral("SKIP-MOD");
        case s100::LpItemDisposition::SkippedDeleted: return QStringLiteral("SKIP-DEL");
        case s100::LpItemDisposition::OriginalTextDrift: return QStringLiteral("DRIFT");
        case s100::LpItemDisposition::EmptyTranslation: return QStringLiteral("EMPTY");
        case s100::LpItemDisposition::PathNotFound: return QStringLiteral("NO-PATH");
        case s100::LpItemDisposition::AmbiguousPath: return QStringLiteral("AMBIG");
        case s100::LpItemDisposition::ResourceMismatch: return QStringLiteral("MISMATCH");
        case s100::LpItemDisposition::DuplicatePackRejected: return QStringLiteral("DUP-PACK");
      }
      return QStringLiteral("FALLBACK");
    };
    int row = 0;
    for (const auto& rn : lp_report.resolved_nodes) {
      tbl->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(rn.resource_id)));
      tbl->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(rn.path)));
      tbl->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(rn.final_text)));
      tbl->setItem(row, 3, new QTableWidgetItem(disp_short(rn.disposition)));
      tbl->setRowHeight(row, 20);
      ++row;
    }
    for (const auto& ae : lp_report.audit_entries) {
      tbl->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(ae.resource_id)));
      tbl->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(ae.path)));
      tbl->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(ae.package_id)));
      tbl->setItem(row, 3, new QTableWidgetItem(disp_short(ae.disposition)));
      tbl->setRowHeight(row, 20);
      ++row;
    }
    tbl->setFixedHeight(22 + total_rows * 20 + 4);
    tbl_lay->addWidget(tbl);
    lp_cards_layout->addWidget(tbl_card);
    lp_cards_layout->addStretch();
    style_lp_panel();
  };
  auto relayout_lp_split = [split, layer_list, lp_panel]() {
    if (!lp_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = lp_panel->maximumWidth() < 10000 ? lp_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(lp_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(lp_close, &QPushButton::clicked, lp_panel,
                   [lp_panel]() { lp_panel->setVisible(false); });
  auto* lp_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+G")), &win);
  QObject::connect(lp_shortcut, &QShortcut::activated, lp_panel,
                   [lp_panel, refresh_lp_panel, relayout_lp_split, split]() {
                     const bool show = !lp_panel->isVisible();
                     if (show) refresh_lp_panel();
                     lp_panel->setVisible(show);
                     if (show) {
                       relayout_lp_split();
                       QTimer::singleShot(0, split, relayout_lp_split);
                     }
                   });
  auto style_odx_panel = [&palette_name, odx_panel, odx_scroll, odx_container]() {
    QString bg = QStringLiteral("#f5f7fa");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6ecf2");
    QString fg = QStringLiteral("#1a1f26");
    QString border = QStringLiteral("#c5cfd9");
    if (palette_name == QLatin1String("Dusk")) {
      bg = QStringLiteral("#2c3846");
      card_bg = QStringLiteral("#354354");
      tbl_bg = QStringLiteral("#2f3c4b");
      hdr_bg = QStringLiteral("#3d4d60");
      fg = QStringLiteral("#dce4ec");
      border = QStringLiteral("#56697e");
    } else if (palette_name == QLatin1String("Night")) {
      bg = QStringLiteral("#141a22");
      card_bg = QStringLiteral("#1b232e");
      tbl_bg = QStringLiteral("#18202a");
      hdr_bg = QStringLiteral("#222d3b");
      fg = QStringLiteral("#c2cedb");
      border = QStringLiteral("#344456");
    }
    const QString qss = QStringLiteral(
        "#odx_panel { background-color: %1; color: %5; }"
        "#odx_panel QLabel { color: %5; background: transparent; }"
        "#odx_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#odx_panel QScrollArea, #odx_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#odx_panel QFrame#odx_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#odx_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#odx_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    odx_panel->setStyleSheet(qss);
    QPalette opal = odx_panel->palette();
    opal.setColor(QPalette::Window, QColor(bg));
    opal.setColor(QPalette::Base, QColor(tbl_bg));
    opal.setColor(QPalette::AlternateBase, QColor(card_bg));
    opal.setColor(QPalette::Button, QColor(card_bg));
    opal.setColor(QPalette::WindowText, QColor(fg));
    opal.setColor(QPalette::Text, QColor(fg));
    opal.setColor(QPalette::ButtonText, QColor(fg));
    odx_panel->setPalette(opal);
    odx_panel->setAutoFillBackground(true);
    odx_scroll->setPalette(opal);
    odx_scroll->setAutoFillBackground(true);
    if (odx_scroll->viewport()) {
      odx_scroll->viewport()->setPalette(opal);
      odx_scroll->viewport()->setAutoFillBackground(true);
    }
    odx_container->setPalette(opal);
    odx_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) odx_panel->setStyle(fusion);
    for (QWidget* w : odx_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(opal);
    }
  };
  auto refresh_odx_panel = [&odx_spec, &odx_report, odx_summary, odx_cards_layout, style_odx_panel]() {
    while (odx_cards_layout->count() > 0) {
      QLayoutItem* item = odx_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    const QString verdict_str =
        odx_report.verdict == s100::OdxVerdict::Pass
            ? QStringLiteral("PASS")
            : (odx_report.verdict == s100::OdxVerdict::Degraded
                   ? QStringLiteral("DEGRADED")
                   : (odx_report.verdict == s100::OdxVerdict::SessionRejected
                          ? QStringLiteral("SESSION_REJECTED")
                          : QStringLiteral("SERVICE_INVALID")));
    odx_summary->setText(QStringLiteral("Verdict: %1 | Events: %2/%3 OK")
                             .arg(verdict_str)
                             .arg(odx_report.ok_event_count)
                             .arg(odx_report.total_events));
    // Card 1: Service & Metadata Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("odx_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(3);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>Service &amp; Metadata Summary</b>")));
    auto add_line = [sum_lay](const QString& txt) {
      auto* lb = new QLabel(txt);
      lb->setWordWrap(true);
      sum_lay->addWidget(lb);
    };
    if (!odx_spec.services.empty()) {
      const auto& s0 = odx_spec.services.front();
      const QString st_str = s0.status == s100::OdxStatusType::Released
          ? QStringLiteral("Released")
          : (s0.status == s100::OdxStatusType::Deprecated
                 ? QStringLiteral("Deprecated")
                 : (s0.status == s100::OdxStatusType::Provisional
                        ? QStringLiteral("Provisional")
                        : QStringLiteral("Deleted")));
      const QString cm_str = s0.comm_mode == s100::OdxCommMode::SessionOriented
          ? QStringLiteral("SessionOriented")
          : (s0.comm_mode == s100::OdxCommMode::SessionLess
                 ? QStringLiteral("SessionLess")
                 : QStringLiteral("MessageStream"));
      QString tech_pat = QStringLiteral("N/A");
      if (!s0.interfaces.empty()) {
        const auto& i0 = s0.interfaces.front();
        const QString t_str = i0.technology == s100::OdxServiceTechnology::Rest
            ? QStringLiteral("REST")
            : (i0.technology == s100::OdxServiceTechnology::Soap
                   ? QStringLiteral("SOAP")
                   : (i0.technology == s100::OdxServiceTechnology::Corba
                          ? QStringLiteral("CORBA")
                          : QStringLiteral("Custom")));
        const QString p_str = i0.exchange_pattern == s100::OdxExchangePattern::RequestResponse
            ? QStringLiteral("ReqResp")
            : (i0.exchange_pattern == s100::OdxExchangePattern::RequestCallback
                   ? QStringLiteral("Callback")
                   : (i0.exchange_pattern == s100::OdxExchangePattern::PublishSubscribe
                          ? QStringLiteral("PubSub")
                          : (i0.exchange_pattern == s100::OdxExchangePattern::OneWay
                                 ? QStringLiteral("OneWay")
                                 : QStringLiteral("Broadcast"))));
        tech_pat = t_str + QStringLiteral(" / ") + p_str;
      }
      add_line(QStringLiteral("Service: %1 v%2")
                   .arg(QString::fromStdString(s0.name))
                   .arg(QString::fromStdString(s0.version)));
      add_line(QStringLiteral("Status: %1 | Mode: %2").arg(st_str, cm_str));
      add_line(QStringLiteral("Tech / Pattern: %1").arg(tech_pat));
    }
    add_line(QStringLiteral("Verdict: %1 | Timeout: %2s")
                 .arg(verdict_str)
                 .arg(odx_report.session_timeout_sec));
    add_line(QStringLiteral("Issues: Block=%1 | Warn=%2 | Rej=%3")
                 .arg(odx_report.blocking_issue_count)
                 .arg(odx_report.warning_issue_count)
                 .arg(odx_report.rejected_event_count));
    odx_cards_layout->addWidget(sum_card);
    // Card 2: Sessions & Operations Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("odx_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Sessions &amp; Operations Table</b>")));
    const int total_rows = static_cast<int>(odx_report.event_results.size());
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Event"), QStringLiteral("UUID"),
                                    QStringLiteral("Enc"), QStringLiteral("Result")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setColumnWidth(0, 72);
    tbl->setColumnWidth(1, 66);
    tbl->setColumnWidth(2, 68);
    tbl->setColumnWidth(3, 64);
    tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    tbl->horizontalHeader()->setFixedHeight(22);
    auto ev_short = [](const s100::OdxEventResult& er) -> QString {
      switch (er.type) {
        case s100::OdxEventType::StartSession: return QStringLiteral("Start");
        case s100::OdxEventType::KeepAlive: return QStringLiteral("KeepAlive");
        case s100::OdxEventType::GetMetaData: return QStringLiteral("MetaData");
        case s100::OdxEventType::InvokeOperation:
          return er.operation_name.empty() ? QStringLiteral("Invoke")
                                           : QString::fromStdString(er.operation_name);
        case s100::OdxEventType::EndSession: return QStringLiteral("End");
      }
      return QStringLiteral("Event");
    };
    auto disp_short = [](s100::OdxEventDisposition d) -> QString {
      switch (d) {
        case s100::OdxEventDisposition::Ok: return QStringLiteral("OK");
        case s100::OdxEventDisposition::LoginFailed: return QStringLiteral("LOGIN");
        case s100::OdxEventDisposition::InvalidRequesterUrn: return QStringLiteral("BAD-URN");
        case s100::OdxEventDisposition::InvalidSessionUuid: return QStringLiteral("BAD-UUID");
        case s100::OdxEventDisposition::ServiceDeleted: return QStringLiteral("DELETED");
        case s100::OdxEventDisposition::UnknownSession: return QStringLiteral("NO-SESS");
        case s100::OdxEventDisposition::SessionExpired: return QStringLiteral("EXPIRED");
        case s100::OdxEventDisposition::SessionClosed: return QStringLiteral("CLOSED");
        case s100::OdxEventDisposition::UnknownOperation: return QStringLiteral("NO-OP");
        case s100::OdxEventDisposition::EmptyExchangeSetMetadata: return QStringLiteral("NO-META");
      }
      return QStringLiteral("ERR");
    };
    for (int r = 0; r < total_rows; ++r) {
      const auto& er = odx_report.event_results[static_cast<std::size_t>(r)];
      QString sid_short = QString::fromStdString(er.session_id);
      if (sid_short.startsWith(QStringLiteral("urn:uuid:"), Qt::CaseInsensitive)) {
        sid_short = sid_short.mid(9);
      }
      if (sid_short.size() > 8) sid_short = sid_short.left(8);
      QString enc_str = QStringLiteral("-");
      if (!er.effective_encodings.empty()) {
        QStringList el;
        for (const auto& e : er.effective_encodings) el.push_back(QString::fromStdString(e));
        enc_str = el.join(QStringLiteral("/"));
      }
      tbl->setItem(r, 0, new QTableWidgetItem(ev_short(er)));
      tbl->setItem(r, 1, new QTableWidgetItem(sid_short));
      tbl->setItem(r, 2, new QTableWidgetItem(enc_str));
      tbl->setItem(r, 3, new QTableWidgetItem(disp_short(er.disposition)));
      tbl->setRowHeight(r, 20);
    }
    tbl->setFixedHeight(22 + total_rows * 20 + 4);
    tbl_lay->addWidget(tbl);
    odx_cards_layout->addWidget(tbl_card);
    odx_cards_layout->addStretch();
    style_odx_panel();
  };
  auto relayout_odx_split = [split, layer_list, odx_panel]() {
    if (!odx_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = odx_panel->maximumWidth() < 10000 ? odx_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(odx_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(odx_close, &QPushButton::clicked, odx_panel,
                   [odx_panel]() { odx_panel->setVisible(false); });
  auto* odx_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+Y")), &win);
  QObject::connect(odx_shortcut, &QShortcut::activated, odx_panel,
                   [odx_panel, refresh_odx_panel, relayout_odx_split, split]() {
                     const bool show = !odx_panel->isVisible();
                     if (show) refresh_odx_panel();
                     odx_panel->setVisible(show);
                     if (show) {
                       relayout_odx_split();
                       QTimer::singleShot(0, split, relayout_odx_split);
                     }
                   });
  auto style_dq_panel = [&palette_name, dq_panel, dq_scroll, dq_container]() {
    QString bg = QStringLiteral("#f5f7fa");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6ecf2");
    QString fg = QStringLiteral("#1a1f26");
    QString border = QStringLiteral("#c5cfd9");
    if (palette_name == QLatin1String("Dusk")) {
      bg = QStringLiteral("#2c3846");
      card_bg = QStringLiteral("#354354");
      tbl_bg = QStringLiteral("#2f3c4b");
      hdr_bg = QStringLiteral("#3d4d60");
      fg = QStringLiteral("#dce4ec");
      border = QStringLiteral("#56697e");
    } else if (palette_name == QLatin1String("Night")) {
      bg = QStringLiteral("#141a22");
      card_bg = QStringLiteral("#1b232e");
      tbl_bg = QStringLiteral("#18202a");
      hdr_bg = QStringLiteral("#222d3b");
      fg = QStringLiteral("#c2cedb");
      border = QStringLiteral("#344456");
    }
    const QString qss = QStringLiteral(
        "#dq_panel { background-color: %1; color: %5; }"
        "#dq_panel QLabel { color: %5; background: transparent; }"
        "#dq_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#dq_panel QScrollArea, #dq_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#dq_panel QFrame#dq_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#dq_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#dq_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    dq_panel->setStyleSheet(qss);
    QPalette dpal = dq_panel->palette();
    dpal.setColor(QPalette::Window, QColor(bg));
    dpal.setColor(QPalette::Base, QColor(tbl_bg));
    dpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    dpal.setColor(QPalette::Button, QColor(card_bg));
    dpal.setColor(QPalette::WindowText, QColor(fg));
    dpal.setColor(QPalette::Text, QColor(fg));
    dpal.setColor(QPalette::ButtonText, QColor(fg));
    dq_panel->setPalette(dpal);
    dq_panel->setAutoFillBackground(true);
    dq_scroll->setPalette(dpal);
    dq_scroll->setAutoFillBackground(true);
    if (dq_scroll->viewport()) {
      dq_scroll->viewport()->setPalette(dpal);
      dq_scroll->viewport()->setAutoFillBackground(true);
    }
    dq_container->setPalette(dpal);
    dq_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) dq_panel->setStyle(fusion);
    for (QWidget* w : dq_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(dpal);
    }
  };
  auto refresh_dq_panel = [&dq_spec, &dq_report, dq_summary, dq_cards_layout, style_dq_panel]() {
    while (dq_cards_layout->count() > 0) {
      QLayoutItem* item = dq_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    const QString verdict_str =
        dq_report.verdict == s100::DqVerdict::Conformant
            ? QStringLiteral("CONFORMANT")
            : (dq_report.verdict == s100::DqVerdict::Warning
                   ? QStringLiteral("WARNING")
                   : (dq_report.verdict == s100::DqVerdict::NonConformant
                          ? QStringLiteral("NON_CONFORMANT")
                          : QStringLiteral("INVALID")));
    dq_summary->setText(QStringLiteral("Verdict: %1 | Elements: %2/%3 OK")
                            .arg(verdict_str)
                            .arg(dq_report.conformant_element_count)
                            .arg(dq_report.total_elements));
    // Card 1: Quality & Lineage Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("dq_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(3);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>Quality &amp; Lineage Summary</b>")));
    auto add_line = [sum_lay](const QString& txt) {
      auto* lb = new QLabel(txt);
      lb->setWordWrap(true);
      sum_lay->addWidget(lb);
    };
    QString scope_str = QStringLiteral("Dataset");
    if (!dq_spec.records.empty()) {
      switch (dq_spec.records.front().scope.level) {
        case s100::DqScopeLevel::Dataset: scope_str = QStringLiteral("Dataset"); break;
        case s100::DqScopeLevel::Series: scope_str = QStringLiteral("Series"); break;
        case s100::DqScopeLevel::Feature: scope_str = QStringLiteral("Feature"); break;
        case s100::DqScopeLevel::FeatureType: scope_str = QStringLiteral("FeatureType"); break;
        case s100::DqScopeLevel::Attribute: scope_str = QStringLiteral("Attribute"); break;
        case s100::DqScopeLevel::AttributeType: scope_str = QStringLiteral("AttributeType"); break;
        case s100::DqScopeLevel::Tile: scope_str = QStringLiteral("Tile"); break;
        case s100::DqScopeLevel::Model: scope_str = QStringLiteral("Model"); break;
      }
    }
    add_line(QStringLiteral("Verdict: %1").arg(verdict_str));
    add_line(QStringLiteral("Records: %1 | Scope: %2 | Lineage: %3")
                 .arg(dq_report.total_records)
                 .arg(scope_str)
                 .arg(dq_report.lineage_count));
    add_line(QStringLiteral("Elements: Conf=%1 | NonConf=%2")
                 .arg(dq_report.conformant_element_count)
                 .arg(dq_report.non_conformant_element_count));
    add_line(QStringLiteral("Issues: Inv=%1 | NonConf=%2 | Warn=%3")
                 .arg(dq_report.invalid_issue_count)
                 .arg(dq_report.non_conformant_issue_count)
                 .arg(dq_report.warning_issue_count));
    dq_cards_layout->addWidget(sum_card);
    // Card 2: Quality Elements & Results Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("dq_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Quality Elements &amp; Results Table</b>")));
    const int total_rows = static_cast<int>(dq_report.element_summaries.size());
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Cat"), QStringLiteral("Measure"),
                                    QStringLiteral("Result"), QStringLiteral("Status")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setColumnWidth(0, 62);
    tbl->setColumnWidth(1, 74);
    tbl->setColumnWidth(2, 78);
    tbl->setColumnWidth(3, 56);
    tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    tbl->horizontalHeader()->setFixedHeight(22);
    auto cat_short = [](s100::DqCategory c) -> QString {
      switch (c) {
        case s100::DqCategory::Completeness: return QStringLiteral("Complete");
        case s100::DqCategory::LogicalConsistency: return QStringLiteral("Logical");
        case s100::DqCategory::PositionalAccuracy: return QStringLiteral("Position");
        case s100::DqCategory::TemporalAccuracy: return QStringLiteral("Temporal");
        case s100::DqCategory::ThematicAccuracy: return QStringLiteral("Thematic");
      }
      return QStringLiteral("Quality");
    };
    auto st_short = [](s100::DqVerdict v) -> QString {
      switch (v) {
        case s100::DqVerdict::Conformant: return QStringLiteral("PASS");
        case s100::DqVerdict::Warning: return QStringLiteral("WARN");
        case s100::DqVerdict::NonConformant: return QStringLiteral("NONCONF");
        case s100::DqVerdict::Invalid: return QStringLiteral("INVALID");
      }
      return QStringLiteral("PASS");
    };
    for (int r = 0; r < total_rows; ++r) {
      const auto& es = dq_report.element_summaries[static_cast<std::size_t>(r)];
      tbl->setItem(r, 0, new QTableWidgetItem(cat_short(es.category)));
      tbl->setItem(r, 1, new QTableWidgetItem(QString::fromStdString(es.measure_label)));
      tbl->setItem(r, 2, new QTableWidgetItem(QString::fromStdString(es.result_summary)));
      tbl->setItem(r, 3, new QTableWidgetItem(st_short(es.status)));
      tbl->setRowHeight(r, 20);
    }
    tbl->setFixedHeight(22 + total_rows * 20 + 4);
    tbl_lay->addWidget(tbl);
    dq_cards_layout->addWidget(tbl_card);
    dq_cards_layout->addStretch();
    style_dq_panel();
  };
  auto relayout_dq_split = [split, layer_list, dq_panel]() {
    if (!dq_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = dq_panel->maximumWidth() < 10000 ? dq_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(dq_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(dq_close, &QPushButton::clicked, dq_panel,
                   [dq_panel]() { dq_panel->setVisible(false); });
  auto* dq_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+J")), &win);
  QObject::connect(dq_shortcut, &QShortcut::activated, dq_panel,
                   [dq_panel, refresh_dq_panel, relayout_dq_split, split]() {
                     const bool show = !dq_panel->isVisible();
                     if (show) refresh_dq_panel();
                     dq_panel->setVisible(show);
                     if (show) {
                       relayout_dq_split();
                       QTimer::singleShot(0, split, relayout_dq_split);
                     }
                   });
  auto style_crs_panel = [&palette_name, crs_panel, crs_scroll, crs_container]() {
    QString bg = QStringLiteral("#f5f7fa");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6ecf2");
    QString fg = QStringLiteral("#1a1f26");
    QString border = QStringLiteral("#c5cfd9");
    if (palette_name == QLatin1String("Dusk")) {
      bg = QStringLiteral("#2c3846");
      card_bg = QStringLiteral("#354354");
      tbl_bg = QStringLiteral("#2f3c4b");
      hdr_bg = QStringLiteral("#3d4d60");
      fg = QStringLiteral("#dce4ec");
      border = QStringLiteral("#56697e");
    } else if (palette_name == QLatin1String("Night")) {
      bg = QStringLiteral("#141a22");
      card_bg = QStringLiteral("#1b232e");
      tbl_bg = QStringLiteral("#18202a");
      hdr_bg = QStringLiteral("#222d3b");
      fg = QStringLiteral("#c2cedb");
      border = QStringLiteral("#344456");
    }
    const QString qss = QStringLiteral(
        "#crs_panel { background-color: %1; color: %5; }"
        "#crs_panel QLabel { color: %5; background: transparent; }"
        "#crs_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#crs_panel QScrollArea, #crs_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#crs_panel QFrame#crs_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#crs_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#crs_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    crs_panel->setStyleSheet(qss);
    QPalette cpal = crs_panel->palette();
    cpal.setColor(QPalette::Window, QColor(bg));
    cpal.setColor(QPalette::Base, QColor(tbl_bg));
    cpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    cpal.setColor(QPalette::Button, QColor(card_bg));
    cpal.setColor(QPalette::WindowText, QColor(fg));
    cpal.setColor(QPalette::Text, QColor(fg));
    cpal.setColor(QPalette::ButtonText, QColor(fg));
    crs_panel->setPalette(cpal);
    crs_panel->setAutoFillBackground(true);
    crs_scroll->setPalette(cpal);
    crs_scroll->setAutoFillBackground(true);
    if (crs_scroll->viewport()) {
      crs_scroll->viewport()->setPalette(cpal);
      crs_scroll->viewport()->setAutoFillBackground(true);
    }
    crs_container->setPalette(cpal);
    crs_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) crs_panel->setStyle(fusion);
    for (QWidget* w : crs_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(cpal);
    }
  };
  auto refresh_crs_panel = [&crs_report, crs_summary, crs_cards_layout, style_crs_panel]() {
    while (crs_cards_layout->count() > 0) {
      QLayoutItem* item = crs_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    const QString verdict_str =
        crs_report.verdict == s100::CrsVerdict::Valid
            ? QStringLiteral("VALID")
            : (crs_report.verdict == s100::CrsVerdict::Warning
                   ? QStringLiteral("WARNING")
                   : QStringLiteral("INVALID"));
    crs_summary->setText(QStringLiteral("Verdict: %1 | Valid: %2/%3")
                             .arg(verdict_str)
                             .arg(crs_report.valid_object_count)
                             .arg(crs_report.summaries.size()));
    // Card 1: CRS & Datum Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("crs_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(3);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>CRS &amp; Datum Summary</b>")));
    auto add_line = [sum_lay](const QString& txt) {
      auto* lb = new QLabel(txt);
      lb->setWordWrap(true);
      sum_lay->addWidget(lb);
    };
    add_line(QStringLiteral("Verdict: %1").arg(verdict_str));
    add_line(QStringLiteral("CRSs: %1 | Datums: %2 | Ops: %3")
                 .arg(crs_report.crs_count)
                 .arg(crs_report.datum_count)
                 .arg(crs_report.operation_count));
    add_line(QStringLiteral("Valid: %1 | Warn: %2 | Invalid: %3")
                 .arg(crs_report.valid_object_count)
                 .arg(crs_report.warning_issue_count)
                 .arg(crs_report.invalid_issue_count));
    crs_cards_layout->addWidget(sum_card);
    // Card 2: CRS & Operations Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("crs_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>CRS &amp; Operations Table</b>")));
    const int total_rows = static_cast<int>(crs_report.summaries.size());
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("ID"), QStringLiteral("Kind"),
                                    QStringLiteral("Ref"), QStringLiteral("Status")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setColumnWidth(0, 58);
    tbl->setColumnWidth(1, 78);
    tbl->setColumnWidth(2, 78);
    tbl->setColumnWidth(3, 56);
    tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    tbl->horizontalHeader()->setFixedHeight(22);
    auto st_short = [](s100::CrsVerdict v) -> QString {
      switch (v) {
        case s100::CrsVerdict::Valid: return QStringLiteral("VALID");
        case s100::CrsVerdict::Warning: return QStringLiteral("WARN");
        case s100::CrsVerdict::Invalid: return QStringLiteral("INVALID");
      }
      return QStringLiteral("VALID");
    };
    for (int r = 0; r < total_rows; ++r) {
      const auto& s = crs_report.summaries[static_cast<std::size_t>(r)];
      tbl->setItem(r, 0, new QTableWidgetItem(QString::fromStdString(s.id)));
      tbl->setItem(r, 1, new QTableWidgetItem(QString::fromStdString(s.kind_label)));
      tbl->setItem(r, 2, new QTableWidgetItem(QString::fromStdString(s.detail)));
      tbl->setItem(r, 3, new QTableWidgetItem(st_short(s.status)));
      tbl->setRowHeight(r, 20);
    }
    tbl->setFixedHeight(22 + total_rows * 20 + 4);
    tbl_lay->addWidget(tbl);
    crs_cards_layout->addWidget(tbl_card);
    crs_cards_layout->addStretch();
    style_crs_panel();
  };
  auto relayout_crs_split = [split, layer_list, crs_panel]() {
    if (!crs_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = crs_panel->maximumWidth() < 10000 ? crs_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(crs_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(crs_close, &QPushButton::clicked, crs_panel,
                   [crs_panel]() { crs_panel->setVisible(false); });
  auto* crs_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+Z")), &win);
  QObject::connect(crs_shortcut, &QShortcut::activated, crs_panel,
                   [crs_panel, refresh_crs_panel, relayout_crs_split, split]() {
                     const bool show = !crs_panel->isVisible();
                     if (show) refresh_crs_panel();
                     crs_panel->setVisible(show);
                     if (show) {
                       relayout_crs_split();
                       QTimer::singleShot(0, split, relayout_crs_split);
                     }
                   });
  auto style_permit_panel = [&palette_name, permit_panel, permit_scroll, permit_container]() {
    QString bg = QStringLiteral("#f5f7fa");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6ecf2");
    QString fg = QStringLiteral("#1a1f26");
    QString border = QStringLiteral("#c5cfd9");
    if (palette_name == QLatin1String("Dusk")) {
      bg = QStringLiteral("#2c3846");
      card_bg = QStringLiteral("#354354");
      tbl_bg = QStringLiteral("#2f3c4b");
      hdr_bg = QStringLiteral("#3d4d60");
      fg = QStringLiteral("#dce4ec");
      border = QStringLiteral("#56697e");
    } else if (palette_name == QLatin1String("Night")) {
      bg = QStringLiteral("#141a22");
      card_bg = QStringLiteral("#1b232e");
      tbl_bg = QStringLiteral("#18202a");
      hdr_bg = QStringLiteral("#222d3b");
      fg = QStringLiteral("#c2cedb");
      border = QStringLiteral("#344456");
    }
    const QString qss = QStringLiteral(
        "#permit_panel { background-color: %1; color: %5; }"
        "#permit_panel QLabel { color: %5; background: transparent; }"
        "#permit_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#permit_panel QScrollArea, #permit_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#permit_panel QFrame#permit_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#permit_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#permit_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    permit_panel->setStyleSheet(qss);
    QPalette ppal = permit_panel->palette();
    ppal.setColor(QPalette::Window, QColor(bg));
    ppal.setColor(QPalette::Base, QColor(tbl_bg));
    ppal.setColor(QPalette::AlternateBase, QColor(card_bg));
    ppal.setColor(QPalette::Button, QColor(card_bg));
    ppal.setColor(QPalette::WindowText, QColor(fg));
    ppal.setColor(QPalette::Text, QColor(fg));
    ppal.setColor(QPalette::ButtonText, QColor(fg));
    permit_panel->setPalette(ppal);
    permit_panel->setAutoFillBackground(true);
    permit_scroll->setPalette(ppal);
    permit_scroll->setAutoFillBackground(true);
    if (permit_scroll->viewport()) {
      permit_scroll->viewport()->setPalette(ppal);
      permit_scroll->viewport()->setAutoFillBackground(true);
    }
    permit_container->setPalette(ppal);
    permit_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) permit_panel->setStyle(fusion);
    for (QWidget* w : permit_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(ppal);
    }
  };
  auto refresh_permit_panel = [&permit_report, permit_summary, permit_cards_layout, style_permit_panel]() {
    while (permit_cards_layout->count() > 0) {
      QLayoutItem* item = permit_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    const QString verdict_str =
        permit_report.verdict == s100::PermitVerdict::Valid
            ? QStringLiteral("VALID")
            : (permit_report.verdict == s100::PermitVerdict::Warning
                   ? QStringLiteral("WARNING")
                   : (permit_report.verdict == s100::PermitVerdict::Blocked
                          ? QStringLiteral("BLOCKED")
                          : QStringLiteral("INVALID")));
    permit_summary->setText(QStringLiteral("Verdict: %1 | M_ID: %2")
                                .arg(verdict_str)
                                .arg(QString::fromStdString(permit_report.m_id)));
    // Card 1: User Permit & Cipher Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("permit_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(3);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>User Permit &amp; Cipher Summary</b>")));
    auto add_line = [sum_lay](const QString& txt) {
      auto* lb = new QLabel(txt);
      lb->setWordWrap(true);
      sum_lay->addWidget(lb);
    };
    add_line(QStringLiteral("Verdict: %1 | M_ID: %2")
                 .arg(verdict_str)
                 .arg(QString::fromStdString(permit_report.m_id)));
    add_line(QStringLiteral("UserPermit CRC: %1 | AES-CBC: %2")
                 .arg(permit_report.user_permit_valid ? QStringLiteral("OK") : QStringLiteral("FAIL"))
                 .arg(permit_report.cipher_checks_passed ? QStringLiteral("PASS") : QStringLiteral("FAIL")));
    add_line(QStringLiteral("Valid: %1 | Soon: %2 | Exp: %3")
                 .arg(permit_report.valid_count)
                 .arg(permit_report.expiring_soon_count)
                 .arg(permit_report.expired_count));
    add_line(QStringLiteral("Blocked: %1 | Invalid: %2")
                 .arg(permit_report.blocked_count)
                 .arg(permit_report.invalid_count));
    permit_cards_layout->addWidget(sum_card);
    // Card 2: Dataset Permits Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("permit_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Dataset Permits Table</b>")));
    const int total_rows = static_cast<int>(permit_report.entries.size());
    auto* tbl = new QTableWidget(total_rows, 5);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Prod"), QStringLiteral("File"),
                                    QStringLiteral("Ed"), QStringLiteral("Expiry"), QStringLiteral("Status")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setColumnWidth(0, 42);
    tbl->setColumnWidth(1, 82);
    tbl->setColumnWidth(2, 24);
    tbl->setColumnWidth(3, 66);
    tbl->setColumnWidth(4, 56);
    tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    tbl->horizontalHeader()->setFixedHeight(22);
    auto st_short = [](s100::PermitEntryStatus s) -> QString {
      switch (s) {
        case s100::PermitEntryStatus::Valid: return QStringLiteral("VALID");
        case s100::PermitEntryStatus::ExpiringSoon: return QStringLiteral("SOON");
        case s100::PermitEntryStatus::Expired: return QStringLiteral("EXPIRED");
        case s100::PermitEntryStatus::Blocked: return QStringLiteral("BLOCKED");
        case s100::PermitEntryStatus::Invalid: return QStringLiteral("INVALID");
      }
      return QStringLiteral("VALID");
    };
    for (int r = 0; r < total_rows; ++r) {
      const auto& e = permit_report.entries[static_cast<std::size_t>(r)];
      tbl->setItem(r, 0, new QTableWidgetItem(QString::fromStdString(e.product_id)));
      tbl->setItem(r, 1, new QTableWidgetItem(QString::fromStdString(e.filename)));
      tbl->setItem(r, 2, new QTableWidgetItem(e.has_edition_number ? QString::number(e.edition_number) : QStringLiteral("-")));
      tbl->setItem(r, 3, new QTableWidgetItem(QString::fromStdString(e.expiry_date)));
      tbl->setItem(r, 4, new QTableWidgetItem(st_short(e.status)));
      tbl->setRowHeight(r, 20);
    }
    tbl->setFixedHeight(22 + total_rows * 20 + 4);
    tbl_lay->addWidget(tbl);
    permit_cards_layout->addWidget(tbl_card);
    permit_cards_layout->addStretch();
    style_permit_panel();
  };
  auto relayout_permit_split = [split, layer_list, permit_panel]() {
    if (!permit_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = permit_panel->maximumWidth() < 10000 ? permit_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(permit_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(permit_close, &QPushButton::clicked, permit_panel,
                   [permit_panel]() { permit_panel->setVisible(false); });
  auto* permit_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+P")), &win);
  QObject::connect(permit_shortcut, &QShortcut::activated, permit_panel,
                   [permit_panel, refresh_permit_panel, relayout_permit_split, split]() {
                     const bool show = !permit_panel->isVisible();
                     if (show) refresh_permit_panel();
                     permit_panel->setVisible(show);
                     if (show) {
                       relayout_permit_split();
                       QTimer::singleShot(0, split, relayout_permit_split);
                     }
                   });
  auto style_gml_panel = [&palette_name, gml_panel, gml_scroll, gml_container]() {
    QString bg = QStringLiteral("#f5f7fa");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6ecf2");
    QString fg = QStringLiteral("#1a1f26");
    QString border = QStringLiteral("#c5cfd9");
    if (palette_name == QLatin1String("Dusk")) {
      bg = QStringLiteral("#2c3846");
      card_bg = QStringLiteral("#354354");
      tbl_bg = QStringLiteral("#2f3c4b");
      hdr_bg = QStringLiteral("#3d4d60");
      fg = QStringLiteral("#dce4ec");
      border = QStringLiteral("#56697e");
    } else if (palette_name == QLatin1String("Night")) {
      bg = QStringLiteral("#141a22");
      card_bg = QStringLiteral("#1b232e");
      tbl_bg = QStringLiteral("#18202a");
      hdr_bg = QStringLiteral("#222d3b");
      fg = QStringLiteral("#c2cedb");
      border = QStringLiteral("#344456");
    }
    const QString qss = QStringLiteral(
        "#gml_panel { background-color: %1; color: %5; }"
        "#gml_panel QLabel { color: %5; background: transparent; }"
        "#gml_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#gml_panel QScrollArea, #gml_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#gml_panel QFrame#gml_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#gml_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#gml_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    gml_panel->setStyleSheet(qss);
    QPalette gpal = gml_panel->palette();
    gpal.setColor(QPalette::Window, QColor(bg));
    gpal.setColor(QPalette::Base, QColor(tbl_bg));
    gpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    gpal.setColor(QPalette::Button, QColor(card_bg));
    gpal.setColor(QPalette::WindowText, QColor(fg));
    gpal.setColor(QPalette::Text, QColor(fg));
    gpal.setColor(QPalette::ButtonText, QColor(fg));
    gml_panel->setPalette(gpal);
    gml_panel->setAutoFillBackground(true);
    gml_scroll->setPalette(gpal);
    gml_scroll->setAutoFillBackground(true);
    if (gml_scroll->viewport()) {
      gml_scroll->viewport()->setPalette(gpal);
      gml_scroll->viewport()->setAutoFillBackground(true);
    }
    gml_container->setPalette(gpal);
    gml_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) gml_panel->setStyle(fusion);
    for (QWidget* w : gml_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(gpal);
    }
  };
  auto refresh_gml_panel = [&gml_report, gml_summary, gml_cards_layout, style_gml_panel]() {
    while (gml_cards_layout->count() > 0) {
      QLayoutItem* item = gml_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    const QString verdict_str =
        gml_report.verdict == s100::GmlVerdict::Valid
            ? QStringLiteral("VALID")
            : (gml_report.verdict == s100::GmlVerdict::Warning
                   ? QStringLiteral("WARNING")
                   : QStringLiteral("INVALID"));
    const QString prod_str = gml_report.identification.present
        ? QStringLiteral("%1 Ed %2")
              .arg(QString::fromStdString(gml_report.identification.product_identifier))
              .arg(QString::fromStdString(gml_report.identification.product_edition))
        : QStringLiteral("Unknown");
    gml_summary->setText(QStringLiteral("Verdict: %1 | Level %2 | %3")
                             .arg(verdict_str)
                             .arg(gml_report.compliance_level)
                             .arg(prod_str));
    // Card 1: Dataset Identification & Verdict Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("gml_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(3);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>Dataset Identification &amp; Verdict Summary</b>")));
    auto add_line = [sum_lay](const QString& txt) {
      auto* lb = new QLabel(txt);
      lb->setWordWrap(true);
      sum_lay->addWidget(lb);
    };
    add_line(QStringLiteral("Product: %1 | Purpose: %2 #%3")
                 .arg(prod_str)
                 .arg(QString::fromStdString(gml_report.identification.dataset_purpose))
                 .arg(gml_report.identification.update_number));
    add_line(QStringLiteral("Verdict: %1 | Compliance: Level %2")
                 .arg(verdict_str)
                 .arg(gml_report.compliance_level));
    add_line(QStringLiteral("Feat: %1 | Info: %2 | Spatial: %3 | Assoc: %4")
                 .arg(gml_report.feature_count)
                 .arg(gml_report.information_count)
                 .arg(gml_report.spatial_count)
                 .arg(gml_report.association_count));
    const QString srs_short = gml_report.envelope.srs_name.empty()
        ? QStringLiteral("NONE")
        : QString::fromStdString(gml_report.envelope.srs_name);
    add_line(QStringLiteral("Envelope SRS: %1").arg(srs_short));
    gml_cards_layout->addWidget(sum_card);
    // Card 2: Members & Diagnostics Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("gml_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Members &amp; Diagnostics Table</b>")));
    const int m_rows = static_cast<int>(gml_report.members.size());
    const int d_rows = static_cast<int>(gml_report.diagnostics.size());
    const int total_rows = m_rows + d_rows;
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Kind"), QStringLiteral("Type / Code"),
                                    QStringLiteral("ID"), QStringLiteral("Summary")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setColumnWidth(0, 44);
    tbl->setColumnWidth(1, 96);
    tbl->setColumnWidth(2, 62);
    tbl->setColumnWidth(3, 68);
    tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    tbl->horizontalHeader()->setFixedHeight(22);
    auto k_short = [](s100::GmlMemberKind k) -> QString {
      switch (k) {
        case s100::GmlMemberKind::Feature: return QStringLiteral("FEAT");
        case s100::GmlMemberKind::Information: return QStringLiteral("INFO");
        case s100::GmlMemberKind::Spatial: return QStringLiteral("SPAT");
      }
      return QStringLiteral("FEAT");
    };
    int row = 0;
    for (const auto& m : gml_report.members) {
      tbl->setItem(row, 0, new QTableWidgetItem(k_short(m.kind)));
      tbl->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(m.local_name)));
      tbl->setItem(row, 2, new QTableWidgetItem(m.gml_id.empty() ? QStringLiteral("-") : QString::fromStdString(m.gml_id)));
      tbl->setItem(row, 3, new QTableWidgetItem(QStringLiteral("G:%1+%2 A:%3")
                                                    .arg(m.inline_geometry_count)
                                                    .arg(m.ref_geometry_count)
                                                    .arg(m.associations.size())));
      tbl->setRowHeight(row, 20);
      ++row;
    }
    for (const auto& d : gml_report.diagnostics) {
      tbl->setItem(row, 0, new QTableWidgetItem(d.severity == s100::GmlIssueSeverity::Invalid ? QStringLiteral("ERR") : QStringLiteral("WARN")));
      tbl->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(d.code)));
      tbl->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(d.subject)));
      tbl->setItem(row, 3, new QTableWidgetItem(QString::fromStdString(d.detail)));
      tbl->setRowHeight(row, 20);
      ++row;
    }
    tbl->setFixedHeight(22 + total_rows * 20 + 4);
    tbl_lay->addWidget(tbl);
    gml_cards_layout->addWidget(tbl_card);
    gml_cards_layout->addStretch();
    style_gml_panel();
  };
  auto relayout_gml_split = [split, layer_list, gml_panel]() {
    if (!gml_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = gml_panel->maximumWidth() < 10000 ? gml_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(gml_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(gml_close, &QPushButton::clicked, gml_panel,
                   [gml_panel]() { gml_panel->setVisible(false); });
  auto* gml_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+G")), &win);
  QObject::connect(gml_shortcut, &QShortcut::activated, gml_panel,
                   [gml_panel, refresh_gml_panel, relayout_gml_split, split]() {
                     const bool show = !gml_panel->isVisible();
                     if (show) refresh_gml_panel();
                     gml_panel->setVisible(show);
                     if (show) {
                       relayout_gml_split();
                       QTimer::singleShot(0, split, relayout_gml_split);
                     }
                   });
  auto style_im_panel = [&palette_name, im_panel, im_scroll, im_container]() {
    QString bg = QStringLiteral("#f5f7fa");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6ecf2");
    QString fg = QStringLiteral("#1a1f26");
    QString border = QStringLiteral("#c5cfd9");
    if (palette_name == QLatin1String("Dusk")) {
      bg = QStringLiteral("#2c3846");
      card_bg = QStringLiteral("#354354");
      tbl_bg = QStringLiteral("#2f3c4b");
      hdr_bg = QStringLiteral("#3d4d60");
      fg = QStringLiteral("#dce4ec");
      border = QStringLiteral("#56697e");
    } else if (palette_name == QLatin1String("Night")) {
      bg = QStringLiteral("#141a22");
      card_bg = QStringLiteral("#1b232e");
      tbl_bg = QStringLiteral("#18202a");
      hdr_bg = QStringLiteral("#222d3b");
      fg = QStringLiteral("#c2cedb");
      border = QStringLiteral("#344456");
    }
    const QString qss = QStringLiteral(
        "#im_panel { background-color: %1; color: %5; }"
        "#im_panel QLabel { color: %5; background: transparent; }"
        "#im_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#im_panel QScrollArea, #im_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#im_panel QFrame#im_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#im_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#im_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    im_panel->setStyleSheet(qss);
    QPalette ipal = im_panel->palette();
    ipal.setColor(QPalette::Window, QColor(bg));
    ipal.setColor(QPalette::Base, QColor(tbl_bg));
    ipal.setColor(QPalette::AlternateBase, QColor(card_bg));
    ipal.setColor(QPalette::Button, QColor(card_bg));
    ipal.setColor(QPalette::WindowText, QColor(fg));
    ipal.setColor(QPalette::Text, QColor(fg));
    ipal.setColor(QPalette::ButtonText, QColor(fg));
    im_panel->setPalette(ipal);
    im_panel->setAutoFillBackground(true);
    im_scroll->setPalette(ipal);
    im_scroll->setAutoFillBackground(true);
    if (im_scroll->viewport()) {
      im_scroll->viewport()->setPalette(ipal);
      im_scroll->viewport()->setAutoFillBackground(true);
    }
    im_container->setPalette(ipal);
    im_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) im_panel->setStyle(fusion);
    for (QWidget* w : im_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(ipal);
    }
  };
  auto refresh_im_panel = [&im_spec, &im_report, im_summary, im_cards_layout, style_im_panel]() {
    while (im_cards_layout->count() > 0) {
      QLayoutItem* item = im_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    const QString verdict_str =
        im_report.verdict == s100::ImVerdict::Valid
            ? QStringLiteral("VALID")
            : (im_report.verdict == s100::ImVerdict::Warning
                   ? QStringLiteral("WARNING")
                   : QStringLiteral("INVALID"));
    im_summary->setText(QStringLiteral("Verdict: %1 | %2 | %3")
                            .arg(verdict_str)
                            .arg(QString::fromStdString(im_report.product_specification))
                            .arg(QString::fromStdString(im_report.date_stamp)));
    // Card 1: MI_Metadata & Verdict Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("im_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(3);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>MI_Metadata &amp; Verdict Summary</b>")));
    auto add_line = [sum_lay](const QString& txt) {
      auto* lb = new QLabel(txt);
      lb->setWordWrap(true);
      sum_lay->addWidget(lb);
    };
    add_line(QStringLiteral("Product: %1 | Date: %2")
                 .arg(QString::fromStdString(im_report.product_specification))
                 .arg(QString::fromStdString(im_report.date_stamp)));
    add_line(QStringLiteral("Title: %1")
                 .arg(QString::fromStdString(im_report.dataset_title)));
    add_line(QStringLiteral("Verdict: %1 | GCP: %2 | Band: %3 | Step: %4")
                 .arg(verdict_str)
                 .arg(im_report.gcp_count)
                 .arg(im_report.band_count)
                 .arg(im_report.process_step_count));
    add_line(QStringLiteral("Plat: %1 | Inst: %2 | Ev: %3 | Pass: %4")
                 .arg(im_report.platform_count)
                 .arg(im_report.instrument_count)
                 .arg(im_report.event_count)
                 .arg(im_report.pass_count));
    QStringList pkg_names;
    for (const auto& p : im_report.resolved_packages) {
      pkg_names.push_back(QString::fromStdString(p.prefix));
    }
    add_line(QStringLiteral("Packages: %1")
                 .arg(pkg_names.isEmpty() ? QStringLiteral("NONE") : pkg_names.join(QStringLiteral(", "))));
    im_cards_layout->addWidget(sum_card);
    // Card 2: Packages, Content, Acquisition & Diagnostics Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("im_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Packages, Content, Acquisition &amp; Diagnostics</b>")));
    struct RowData { QString cat; QString id; QString info; QString st; };
    QList<RowData> rows;
    for (const auto& b : im_spec.content.bands) {
      rows.push_back({QStringLiteral("BAND"), QString::fromStdString(b.band_id),
                      QStringLiteral("%1b %2").arg(b.bits_per_value).arg(QString::fromStdString(b.units)),
                      QStringLiteral("OK")});
    }
    for (const auto& inst : im_spec.acquisition.instruments) {
      rows.push_back({QStringLiteral("INST"), QString::fromStdString(inst.instrument_id),
                      QString::fromStdString(inst.mounted_on_platform_id),
                      QStringLiteral("OK")});
    }
    for (const auto& d : im_report.diagnostics) {
      rows.push_back({d.severity == s100::ImIssueSeverity::Invalid ? QStringLiteral("ERR") : QStringLiteral("WARN"),
                      QString::fromStdString(d.code),
                      QString::fromStdString(d.subject),
                      d.severity == s100::ImIssueSeverity::Invalid ? QStringLiteral("INV") : QStringLiteral("WRN")});
    }
    const int total_rows = rows.size();
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Cat"), QStringLiteral("ID / Code"),
                                    QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setColumnWidth(0, 40);
    tbl->setColumnWidth(1, 108);
    tbl->setColumnWidth(2, 86);
    tbl->setColumnWidth(3, 36);
    tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    tbl->horizontalHeader()->setFixedHeight(22);
    for (int r = 0; r < total_rows; ++r) {
      tbl->setItem(r, 0, new QTableWidgetItem(rows[r].cat));
      tbl->setItem(r, 1, new QTableWidgetItem(rows[r].id));
      tbl->setItem(r, 2, new QTableWidgetItem(rows[r].info));
      tbl->setItem(r, 3, new QTableWidgetItem(rows[r].st));
      tbl->setRowHeight(r, 20);
    }
    tbl->setFixedHeight(22 + total_rows * 20 + 4);
    tbl_lay->addWidget(tbl);
    im_cards_layout->addWidget(tbl_card);
    im_cards_layout->addStretch();
    style_im_panel();
  };
  auto relayout_im_split = [split, layer_list, im_panel]() {
    if (!im_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = im_panel->maximumWidth() < 10000 ? im_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(im_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(im_close, &QPushButton::clicked, im_panel,
                   [im_panel]() { im_panel->setVisible(false); });
  auto* im_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+M")), &win);
  QObject::connect(im_shortcut, &QShortcut::activated, im_panel,
                   [im_panel, refresh_im_panel, relayout_im_split, split]() {
                     const bool show = !im_panel->isVisible();
                     if (show) refresh_im_panel();
                     im_panel->setVisible(show);
                     if (show) {
                       relayout_im_split();
                       QTimer::singleShot(0, split, relayout_im_split);
                     }
                   });
  auto style_cm_panel = [&palette_name, cm_panel, cm_scroll, cm_container]() {
    QString bg = QStringLiteral("#f5f7fa");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6ecf2");
    QString fg = QStringLiteral("#1a1f26");
    QString border = QStringLiteral("#c5cfd9");
    if (palette_name == QLatin1String("Dusk")) {
      bg = QStringLiteral("#2c3846");
      card_bg = QStringLiteral("#354354");
      tbl_bg = QStringLiteral("#2f3c4b");
      hdr_bg = QStringLiteral("#3d4d60");
      fg = QStringLiteral("#dce4ec");
      border = QStringLiteral("#56697e");
    } else if (palette_name == QLatin1String("Night")) {
      bg = QStringLiteral("#141a22");
      card_bg = QStringLiteral("#1b232e");
      tbl_bg = QStringLiteral("#18202a");
      hdr_bg = QStringLiteral("#222d3b");
      fg = QStringLiteral("#c2cedb");
      border = QStringLiteral("#344456");
    }
    const QString qss = QStringLiteral(
        "#cm_panel { background-color: %1; color: %5; }"
        "#cm_panel QLabel { color: %5; background: transparent; }"
        "#cm_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#cm_panel QScrollArea, #cm_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#cm_panel QFrame#cm_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#cm_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#cm_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    cm_panel->setStyleSheet(qss);
    QPalette cpal = cm_panel->palette();
    cpal.setColor(QPalette::Window, QColor(bg));
    cpal.setColor(QPalette::Base, QColor(tbl_bg));
    cpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    cpal.setColor(QPalette::Button, QColor(card_bg));
    cpal.setColor(QPalette::WindowText, QColor(fg));
    cpal.setColor(QPalette::Text, QColor(fg));
    cpal.setColor(QPalette::ButtonText, QColor(fg));
    cm_panel->setPalette(cpal);
    cm_panel->setAutoFillBackground(true);
    cm_scroll->setPalette(cpal);
    cm_scroll->setAutoFillBackground(true);
    if (cm_scroll->viewport()) {
      cm_scroll->viewport()->setPalette(cpal);
      cm_scroll->viewport()->setAutoFillBackground(true);
    }
    cm_container->setPalette(cpal);
    cm_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) cm_panel->setStyle(fusion);
    for (QWidget* w : cm_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(cpal);
    }
  };
  auto refresh_cm_panel = [&cm_spec, &cm_report, cm_summary, cm_cards_layout, style_cm_panel]() {
    while (cm_cards_layout->count() > 0) {
      QLayoutItem* item = cm_cards_layout->takeAt(0);
      if (item->widget()) delete item->widget();
      delete item;
    }
    const QString verdict_str =
        cm_report.verdict == s100::CmVerdict::Valid
            ? QStringLiteral("VALID")
            : (cm_report.verdict == s100::CmVerdict::Warning
                   ? QStringLiteral("WARNING")
                   : QStringLiteral("INVALID"));
    cm_summary->setText(QStringLiteral("Verdict: %1 | Cat %2 / Decl %3")
                            .arg(verdict_str)
                            .arg(cm_report.achieved_category)
                            .arg(cm_report.declared_category));
    // Card 1: S100_Metadata & Compliancy Summary
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("cm_card"));
    sum_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 6, 6, 6);
    sum_lay->setSpacing(3);
    sum_lay->addWidget(new QLabel(QStringLiteral("<b>S100_Metadata &amp; Compliancy Summary</b>")));
    auto add_line = [sum_lay](const QString& txt) {
      auto* lb = new QLabel(txt);
      lb->setWordWrap(true);
      sum_lay->addWidget(lb);
    };
    add_line(QStringLiteral("ID: %1").arg(QString::fromStdString(cm_report.metadata_identifier)));
    add_line(QStringLiteral("Title: %1").arg(QString::fromStdString(cm_report.title)));
    add_line(QStringLiteral("MetaDate: %1 | RefDate: %2")
                 .arg(QString::fromStdString(cm_report.metadata_date))
                 .arg(QString::fromStdString(cm_report.reference_date)));
    add_line(QStringLiteral("Verdict: %1 | Cat: %2 (Decl %3)")
                 .arg(verdict_str)
                 .arg(cm_report.achieved_category)
                 .arg(cm_report.declared_category));
    cm_cards_layout->addWidget(sum_card);
    // Card 2: Extent, Service, Compliancy & Diagnostics Table
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("cm_card"));
    tbl_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 6, 6, 6);
    tbl_lay->setSpacing(4);
    tbl_lay->addWidget(new QLabel(QStringLiteral("<b>Extent, Service, Compliancy &amp; Diagnostics</b>")));
    struct RowData { QString cat; QString item; QString detail; QString st; };
    QList<RowData> rows;
    rows.push_back({QStringLiteral("EXT"), QStringLiteral("BoundingBox"),
                    cm_report.has_bounding_box ? QStringLiteral("4 coords OK") : QStringLiteral("Desc only"),
                    cm_report.has_bounding_box ? QStringLiteral("OK") : QStringLiteral("WRN")});
    rows.push_back({QStringLiteral("COMP"), QStringLiteral("Category"),
                    QStringLiteral("Achieved %1 / Decl %2").arg(cm_report.achieved_category).arg(cm_report.declared_category),
                    QStringLiteral("OK")});
    if (!cm_spec.service.service_type.empty()) {
      rows.push_back({QStringLiteral("SVC"), QString::fromStdString(cm_spec.service.service_type),
                      QString::fromStdString(cm_spec.service.service_type_version),
                      QStringLiteral("OK")});
    }
    for (const auto& d : cm_report.diagnostics) {
      rows.push_back({d.severity == s100::CmIssueSeverity::Invalid ? QStringLiteral("ERR") : QStringLiteral("WARN"),
                      QString::fromStdString(d.code),
                      QString::fromStdString(d.subject),
                      d.severity == s100::CmIssueSeverity::Invalid ? QStringLiteral("INV") : QStringLiteral("WRN")});
    }
    const int total_rows = rows.size();
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Cat"), QStringLiteral("Item / Code"),
                                    QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setColumnWidth(0, 42);
    tbl->setColumnWidth(1, 106);
    tbl->setColumnWidth(2, 86);
    tbl->setColumnWidth(3, 36);
    tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    tbl->horizontalHeader()->setFixedHeight(22);
    for (int r = 0; r < total_rows; ++r) {
      tbl->setItem(r, 0, new QTableWidgetItem(rows[r].cat));
      tbl->setItem(r, 1, new QTableWidgetItem(rows[r].item));
      tbl->setItem(r, 2, new QTableWidgetItem(rows[r].detail));
      tbl->setItem(r, 3, new QTableWidgetItem(rows[r].st));
      tbl->setRowHeight(r, 20);
    }
    tbl->setFixedHeight(22 + total_rows * 20 + 4);
    tbl_lay->addWidget(tbl);
    cm_cards_layout->addWidget(tbl_card);
    cm_cards_layout->addStretch();
    style_cm_panel();
  };
  auto relayout_cm_split = [split, layer_list, cm_panel]() {
    if (!cm_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = cm_panel->maximumWidth() < 10000 ? cm_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(cm_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(cm_close, &QPushButton::clicked, cm_panel,
                   [cm_panel]() { cm_panel->setVisible(false); });
  auto* cm_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+A")), &win);
  QObject::connect(cm_shortcut, &QShortcut::activated, cm_panel,
                   [cm_panel, refresh_cm_panel, relayout_cm_split, split]() {
                     const bool show = !cm_panel->isVisible();
                     if (show) refresh_cm_panel();
                     cm_panel->setVisible(show);
                     if (show) {
                       relayout_cm_split();
                       QTimer::singleShot(0, split, relayout_cm_split);
                     }
                   });
  auto style_sp_panel = [&palette_name, sp_panel, sp_scroll, sp_container]() {
    const bool is_night = (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0);
    const bool is_dusk = (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0);
    const QString bg = is_night ? QStringLiteral("#12161c")
                                : (is_dusk ? QStringLiteral("#2c333d")
                                           : QStringLiteral("#f4f6f9"));
    const QString card_bg = is_night ? QStringLiteral("#1a2029")
                                     : (is_dusk ? QStringLiteral("#363f4b")
                                                : QStringLiteral("#ffffff"));
    const QString tbl_bg = is_night ? QStringLiteral("#161b22")
                                    : (is_dusk ? QStringLiteral("#313944")
                                               : QStringLiteral("#fbfcfe"));
    const QString hdr_bg = is_night ? QStringLiteral("#222a36")
                                    : (is_dusk ? QStringLiteral("#3e4856")
                                               : QStringLiteral("#e4e9f0"));
    const QString fg = is_night ? QStringLiteral("#d8e0ea")
                                : (is_dusk ? QStringLiteral("#e8edf3")
                                           : QStringLiteral("#1b2430"));
    const QString brd = is_night ? QStringLiteral("#2c3645")
                                 : (is_dusk ? QStringLiteral("#4b5666")
                                            : QStringLiteral("#c7d0dc"));
    const QString qss = QStringLiteral(
        "#sp_panel { background-color: %1; color: %5; }"
        "#sp_panel QLabel { color: %5; background: transparent; }"
        "#sp_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#sp_panel QScrollArea, #sp_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#sp_panel QFrame#sp_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#sp_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#sp_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, brd);
    sp_panel->setStyleSheet(qss);
    QPalette spal = sp_panel->palette();
    spal.setColor(QPalette::Window, QColor(bg));
    spal.setColor(QPalette::Base, QColor(tbl_bg));
    spal.setColor(QPalette::AlternateBase, QColor(card_bg));
    spal.setColor(QPalette::Button, QColor(hdr_bg));
    spal.setColor(QPalette::WindowText, QColor(fg));
    spal.setColor(QPalette::Text, QColor(fg));
    spal.setColor(QPalette::ButtonText, QColor(fg));
    sp_panel->setPalette(spal);
    sp_panel->setAutoFillBackground(true);
    sp_scroll->setPalette(spal);
    sp_scroll->setAutoFillBackground(true);
    if (sp_scroll->viewport()) {
      sp_scroll->viewport()->setPalette(spal);
      sp_scroll->viewport()->setAutoFillBackground(true);
    }
    sp_container->setPalette(spal);
    sp_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) sp_panel->setStyle(fusion);
    for (QWidget* w : sp_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(spal);
    }
  };
  auto refresh_sp_panel = [&sp_report, sp_summary, sp_cards_layout, style_sp_panel]() {
    while (QLayoutItem* it = sp_cards_layout->takeAt(0)) {
      if (QWidget* w = it->widget()) delete w;
      delete it;
    }
    const QString vstr = (sp_report.verdict == s100::SpVerdict::Valid)
                             ? QStringLiteral("VALID")
                             : (sp_report.verdict == s100::SpVerdict::Warning
                                    ? QStringLiteral("WARNING")
                                    : QStringLiteral("INVALID"));
    const QString lvl = QString::fromUtf8(s100::spatial_profile_level_name(sp_report.achieved_level).data(),
                                          static_cast<qsizetype>(s100::spatial_profile_level_name(sp_report.achieved_level).size()));
    const QString decl = QString::fromUtf8(s100::spatial_profile_level_name(sp_report.declared_level).data(),
                                           static_cast<qsizetype>(s100::spatial_profile_level_name(sp_report.declared_level).size()));
    sp_summary->setText(QStringLiteral("Verdict: %1 | %2 (Decl: %3)").arg(vstr, lvl, decl));
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("sp_card"));
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 5, 6, 5);
    sum_lay->setSpacing(3);
    auto add_line = [sum_lay](const QString& txt) {
      auto* l = new QLabel(txt);
      l->setWordWrap(true);
      QFont f = l->font();
      f.setPointSize(8);
      l->setFont(f);
      sum_lay->addWidget(l);
    };
    add_line(QStringLiteral("<b>Spatial Schema &amp; Profile Level Summary</b>"));
    add_line(QStringLiteral("Dataset: %1 | CRS: %2")
                 .arg(QString::fromStdString(sp_report.dataset_id),
                      QString::fromStdString(sp_report.crs_id)));
    add_line(QStringLiteral("Pts:%1 MP:%2 Crv:%3 CC:%4 Poly:%5")
                 .arg(sp_report.point_count)
                 .arg(sp_report.multipoint_count)
                 .arg(sp_report.curve_count)
                 .arg(sp_report.composite_curve_count)
                 .arg(sp_report.polygon_count));
    add_line(QStringLiteral("L1:%1 L2a:%2 L2b:%3 L3a:%4 L3b:%5")
                 .arg(sp_report.meets_level1 ? "OK" : "--",
                      sp_report.meets_level2a ? "OK" : "--",
                      sp_report.meets_level2b ? "OK" : "--",
                      sp_report.meets_level3a ? "OK" : "--",
                      sp_report.meets_level3b ? "OK" : "--"));
    sp_cards_layout->addWidget(sum_card);
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("sp_card"));
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 5, 6, 5);
    tbl_lay->setSpacing(4);
    auto* tbl_hdr = new QLabel(QStringLiteral("<b>Primitives, Conformance &amp; Diagnostics</b>"));
    tbl_lay->addWidget(tbl_hdr);
    struct SpRow { QString kind; QString id; QString detail; QString st; };
    std::vector<SpRow> rows;
    rows.push_back({QStringLiteral("LVL"), QStringLiteral("Level 1"), QStringLiteral("Pts/Crv"), sp_report.meets_level1 ? QStringLiteral("OK") : QStringLiteral("--")});
    rows.push_back({QStringLiteral("LVL"), QStringLiteral("Level 2a"), QStringLiteral("Simple Crv"), sp_report.meets_level2a ? QStringLiteral("OK") : QStringLiteral("--")});
    rows.push_back({QStringLiteral("LVL"), QStringLiteral("Level 2b"), QStringLiteral("Shared Pts"), sp_report.meets_level2b ? QStringLiteral("OK") : QStringLiteral("--")});
    rows.push_back({QStringLiteral("LVL"), QStringLiteral("Level 3a"), QStringLiteral("Polygons"), sp_report.meets_level3a ? QStringLiteral("OK") : QStringLiteral("--")});
    rows.push_back({QStringLiteral("LVL"), QStringLiteral("Level 3b"), QStringLiteral("Full Cover"), sp_report.meets_level3b ? QStringLiteral("OK") : QStringLiteral("--")});
    for (const auto& d : sp_report.diagnostics) {
      rows.push_back({QStringLiteral("DIAG"), QString::fromStdString(d.subject.empty() ? d.code : d.subject),
                      QString::fromStdString(d.code),
                      d.severity == s100::SpIssueSeverity::Invalid ? QStringLiteral("ERR") : QStringLiteral("WRN")});
    }
    const int total_rows = static_cast<int>(rows.size());
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Kind"), QStringLiteral("Item"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->horizontalHeader()->setFixedHeight(22);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setColumnWidth(0, 38);
    tbl->setColumnWidth(1, 80);
    tbl->setColumnWidth(2, 114);
    tbl->setColumnWidth(3, 32);
    for (int r = 0; r < total_rows; ++r) {
      tbl->setRowHeight(r, 20);
      tbl->setItem(r, 0, new QTableWidgetItem(rows[r].kind));
      tbl->setItem(r, 1, new QTableWidgetItem(rows[r].id));
      tbl->setItem(r, 2, new QTableWidgetItem(rows[r].detail));
      tbl->setItem(r, 3, new QTableWidgetItem(rows[r].st));
    }
    tbl->setFixedHeight(22 + total_rows * 20 + 4);
    tbl_lay->addWidget(tbl);
    sp_cards_layout->addWidget(tbl_card);
    sp_cards_layout->addStretch();
    style_sp_panel();
  };
  auto relayout_sp_split = [split, layer_list, sp_panel]() {
    if (!sp_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = sp_panel->maximumWidth() < 10000 ? sp_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(sp_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(sp_close, &QPushButton::clicked, sp_panel,
                   [sp_panel]() { sp_panel->setVisible(false); });
  auto* sp_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+S")), &win);
  QObject::connect(sp_shortcut, &QShortcut::activated, sp_panel,
                   [sp_panel, refresh_sp_panel, relayout_sp_split, split]() {
                     const bool show = !sp_panel->isVisible();
                     if (show) refresh_sp_panel();
                     sp_panel->setVisible(show);
                     if (show) {
                       relayout_sp_split();
                       QTimer::singleShot(0, split, relayout_sp_split);
                     }
                   });
  auto style_gfm_panel = [&palette_name, gfm_panel, gfm_scroll, gfm_container]() {
    const bool is_night = (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0);
    const bool is_dusk = (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0);
    const QString bg = is_night ? QStringLiteral("#12161c")
                                : (is_dusk ? QStringLiteral("#2c333d")
                                           : QStringLiteral("#f4f6f9"));
    const QString card_bg = is_night ? QStringLiteral("#1a2029")
                                     : (is_dusk ? QStringLiteral("#363f4b")
                                                : QStringLiteral("#ffffff"));
    const QString tbl_bg = is_night ? QStringLiteral("#161b22")
                                    : (is_dusk ? QStringLiteral("#313944")
                                               : QStringLiteral("#fbfcfe"));
    const QString hdr_bg = is_night ? QStringLiteral("#222a36")
                                    : (is_dusk ? QStringLiteral("#3e4856")
                                               : QStringLiteral("#e4e9f0"));
    const QString fg = is_night ? QStringLiteral("#d8e0ea")
                                : (is_dusk ? QStringLiteral("#e8edf3")
                                           : QStringLiteral("#1b2430"));
    const QString brd = is_night ? QStringLiteral("#2c3645")
                                 : (is_dusk ? QStringLiteral("#4b5666")
                                            : QStringLiteral("#c7d0dc"));
    const QString qss = QStringLiteral(
        "#gfm_panel { background-color: %1; color: %5; }"
        "#gfm_panel QLabel { color: %5; background: transparent; }"
        "#gfm_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#gfm_panel QScrollArea, #gfm_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#gfm_panel QFrame#gfm_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#gfm_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#gfm_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, brd);
    gfm_panel->setStyleSheet(qss);
    QPalette gpal = gfm_panel->palette();
    gpal.setColor(QPalette::Window, QColor(bg));
    gpal.setColor(QPalette::Base, QColor(tbl_bg));
    gpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    gpal.setColor(QPalette::Button, QColor(hdr_bg));
    gpal.setColor(QPalette::WindowText, QColor(fg));
    gpal.setColor(QPalette::Text, QColor(fg));
    gpal.setColor(QPalette::ButtonText, QColor(fg));
    gfm_panel->setPalette(gpal);
    gfm_panel->setAutoFillBackground(true);
    gfm_scroll->setPalette(gpal);
    gfm_scroll->setAutoFillBackground(true);
    if (gfm_scroll->viewport()) {
      gfm_scroll->viewport()->setPalette(gpal);
      gfm_scroll->viewport()->setAutoFillBackground(true);
    }
    gfm_container->setPalette(gpal);
    gfm_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) gfm_panel->setStyle(fusion);
    for (QWidget* w : gfm_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(gpal);
    }
  };
  auto refresh_gfm_panel = [&gfm_spec, &gfm_report, gfm_summary, gfm_cards_layout, style_gfm_panel]() {
    while (QLayoutItem* it = gfm_cards_layout->takeAt(0)) {
      if (QWidget* w = it->widget()) delete w;
      delete it;
    }
    const QString vstr = (gfm_report.verdict == s100::GfmVerdict::Valid)
                             ? QStringLiteral("VALID")
                             : (gfm_report.verdict == s100::GfmVerdict::Warning
                                    ? QStringLiteral("WARNING")
                                    : QStringLiteral("INVALID"));
    gfm_summary->setText(QStringLiteral("Verdict: %1 | %2 v%3")
                             .arg(vstr,
                                  QString::fromStdString(gfm_report.schema_name),
                                  QString::fromStdString(gfm_report.version)));
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("gfm_card"));
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 5, 6, 5);
    sum_lay->setSpacing(3);
    auto add_line = [sum_lay](const QString& txt) {
      auto* l = new QLabel(txt);
      l->setWordWrap(true);
      QFont f = l->font();
      f.setPointSize(8);
      l->setFont(f);
      sum_lay->addWidget(l);
    };
    add_line(QStringLiteral("<b>GFM Schema &amp; Verdict Summary</b>"));
    add_line(QStringLiteral("FT:%1 IT:%2 Attr:%3 CL:%4")
                 .arg(gfm_report.feature_type_count)
                 .arg(gfm_report.info_type_count)
                 .arg(gfm_report.attribute_count)
                 .arg(gfm_report.codelist_count));
    add_line(QStringLiteral("Assoc:%1 Cstr:%2 Inst:%3 | Err:%4 Wrn:%5")
                 .arg(gfm_report.association_count)
                 .arg(gfm_report.constraint_count)
                 .arg(gfm_report.instance_count)
                 .arg(gfm_report.invalid_issue_count)
                 .arg(gfm_report.warning_issue_count));
    gfm_cards_layout->addWidget(sum_card);
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("gfm_card"));
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 5, 6, 5);
    tbl_lay->setSpacing(4);
    auto* tbl_hdr = new QLabel(QStringLiteral("<b>Types, Rules &amp; Diagnostics</b>"));
    tbl_lay->addWidget(tbl_hdr);
    struct GfmRow { QString kind; QString item; QString detail; QString st; };
    std::vector<GfmRow> rows;
    for (const auto& ft : gfm_spec.feature_types) {
      rows.push_back({QStringLiteral("FT"), QString::fromStdString(ft.name),
                      ft.is_abstract ? QStringLiteral("abstract") : QStringLiteral("concrete"),
                      QStringLiteral("OK")});
    }
    for (const auto& it : gfm_spec.info_types) {
      rows.push_back({QStringLiteral("IT"), QString::fromStdString(it.name),
                      QStringLiteral("thematic"), QStringLiteral("OK")});
    }
    for (const auto& as : gfm_spec.associations) {
      rows.push_back({QStringLiteral("ASC"), QString::fromStdString(as.name),
                      as.kind == s100::GfmAssociationKind::FeatureAssociation
                          ? QStringLiteral("FeatureAssoc")
                          : QStringLiteral("InfoAssoc"),
                      QStringLiteral("OK")});
    }
    for (const auto& d : gfm_report.diagnostics) {
      rows.push_back({QStringLiteral("DIAG"), QString::fromStdString(d.clause),
                      QString::fromStdString(d.code),
                      d.severity == s100::GfmIssueSeverity::Invalid ? QStringLiteral("ERR") : QStringLiteral("WRN")});
    }
    const int total_rows = static_cast<int>(rows.size());
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Kind"), QStringLiteral("Item"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->horizontalHeader()->setFixedHeight(22);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setColumnWidth(0, 38);
    tbl->setColumnWidth(1, 78);
    tbl->setColumnWidth(2, 116);
    tbl->setColumnWidth(3, 32);
    for (int r = 0; r < total_rows; ++r) {
      tbl->setRowHeight(r, 20);
      tbl->setItem(r, 0, new QTableWidgetItem(rows[r].kind));
      tbl->setItem(r, 1, new QTableWidgetItem(rows[r].item));
      tbl->setItem(r, 2, new QTableWidgetItem(rows[r].detail));
      tbl->setItem(r, 3, new QTableWidgetItem(rows[r].st));
    }
    tbl->setFixedHeight(22 + total_rows * 20 + 4);
    tbl_lay->addWidget(tbl);
    gfm_cards_layout->addWidget(tbl_card);
    gfm_cards_layout->addStretch();
    style_gfm_panel();
  };
  auto relayout_gfm_split = [split, layer_list, gfm_panel]() {
    if (!gfm_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = gfm_panel->maximumWidth() < 10000 ? gfm_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(gfm_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(gfm_close, &QPushButton::clicked, gfm_panel,
                   [gfm_panel]() { gfm_panel->setVisible(false); });
  auto* gfm_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+F")), &win);
  QObject::connect(gfm_shortcut, &QShortcut::activated, gfm_panel,
                   [gfm_panel, refresh_gfm_panel, relayout_gfm_split, split]() {
                     const bool show = !gfm_panel->isVisible();
                     if (show) refresh_gfm_panel();
                     gfm_panel->setVisible(show);
                     if (show) {
                       relayout_gfm_split();
                       QTimer::singleShot(0, split, relayout_gfm_split);
                     }
                   });
  auto style_igd_panel = [&palette_name, igd_panel, igd_scroll, igd_container]() {
    const bool is_night = (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0);
    const bool is_dusk = (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0);
    const QString bg = is_night ? QStringLiteral("#12161c")
                                : (is_dusk ? QStringLiteral("#2c333d")
                                           : QStringLiteral("#f4f6f9"));
    const QString card_bg = is_night ? QStringLiteral("#1a2029")
                                     : (is_dusk ? QStringLiteral("#363f4b")
                                                : QStringLiteral("#ffffff"));
    const QString tbl_bg = is_night ? QStringLiteral("#161b22")
                                    : (is_dusk ? QStringLiteral("#313944")
                                               : QStringLiteral("#fbfcfe"));
    const QString hdr_bg = is_night ? QStringLiteral("#222a36")
                                    : (is_dusk ? QStringLiteral("#3e4856")
                                               : QStringLiteral("#e4e9f0"));
    const QString fg = is_night ? QStringLiteral("#d8e0ea")
                                : (is_dusk ? QStringLiteral("#e8edf3")
                                           : QStringLiteral("#1b2430"));
    const QString brd = is_night ? QStringLiteral("#2c3645")
                                 : (is_dusk ? QStringLiteral("#4b5666")
                                            : QStringLiteral("#c7d0dc"));
    const QString qss = QStringLiteral(
        "#igd_panel { background-color: %1; color: %5; }"
        "#igd_panel QLabel { color: %5; background: transparent; }"
        "#igd_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#igd_panel QScrollArea, #igd_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#igd_panel QFrame#igd_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#igd_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#igd_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, brd);
    igd_panel->setStyleSheet(qss);
    QPalette ipal = igd_panel->palette();
    ipal.setColor(QPalette::Window, QColor(bg));
    ipal.setColor(QPalette::Base, QColor(tbl_bg));
    ipal.setColor(QPalette::AlternateBase, QColor(card_bg));
    ipal.setColor(QPalette::Button, QColor(hdr_bg));
    ipal.setColor(QPalette::WindowText, QColor(fg));
    ipal.setColor(QPalette::Text, QColor(fg));
    ipal.setColor(QPalette::ButtonText, QColor(fg));
    igd_panel->setPalette(ipal);
    igd_panel->setAutoFillBackground(true);
    igd_scroll->setPalette(ipal);
    igd_scroll->setAutoFillBackground(true);
    if (igd_scroll->viewport()) {
      igd_scroll->viewport()->setPalette(ipal);
      igd_scroll->viewport()->setAutoFillBackground(true);
    }
    igd_container->setPalette(ipal);
    igd_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) igd_panel->setStyle(fusion);
    for (QWidget* w : igd_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(ipal);
    }
  };
  auto refresh_igd_panel = [&igd_spec, &igd_report, igd_summary, igd_cards_layout, style_igd_panel]() {
    while (QLayoutItem* it = igd_cards_layout->takeAt(0)) {
      if (QWidget* w = it->widget()) delete w;
      delete it;
    }
    const QString vstr = (igd_report.verdict == s100::IgdVerdict::Valid)
                             ? QStringLiteral("VALID")
                             : (igd_report.verdict == s100::IgdVerdict::Warning
                                    ? QStringLiteral("WARNING")
                                    : QStringLiteral("INVALID"));
    int pass_8a = 0, fail_8a = 0;
    for (const auto& c : igd_report.appendix_8a_summary) {
      if (c.status == "Pass") ++pass_8a;
      else if (c.status == "Fail") ++fail_8a;
    }
    igd_summary->setText(QStringLiteral("Verdict: %1 | %2 (%3)")
                             .arg(vstr,
                                  QString::fromStdString(igd_report.collection_id),
                                  QString::fromStdString(igd_report.crs_id)));
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("igd_card"));
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 5, 6, 5);
    sum_lay->setSpacing(3);
    auto add_line = [sum_lay](const QString& txt) {
      auto* l = new QLabel(txt);
      l->setWordWrap(true);
      QFont f = l->font();
      f.setPointSize(8);
      l->setFont(f);
      sum_lay->addWidget(l);
    };
    add_line(QStringLiteral("<b>Collection, Verdict &amp; Appendix 8-A Summary</b>"));
    add_line(QStringLiteral("PS:%1 PC:%2 TIN:%3 Grid:%4 TS:%5 Tiles:%6")
                 .arg(igd_report.point_set_count)
                 .arg(igd_report.point_coverage_count)
                 .arg(igd_report.tin_coverage_count)
                 .arg(igd_report.grid_coverage_count)
                 .arg(igd_report.tiling_scheme_count)
                 .arg(igd_report.tile_count));
    add_line(QStringLiteral("8-A Pass:%1 Fail:%2 | Err:%3 Wrn:%4")
                 .arg(pass_8a)
                 .arg(fail_8a)
                 .arg(igd_report.invalid_issue_count)
                 .arg(igd_report.warning_issue_count));
    igd_cards_layout->addWidget(sum_card);
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("igd_card"));
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 5, 6, 5);
    tbl_lay->setSpacing(4);
    auto* tbl_hdr = new QLabel(QStringLiteral("<b>Coverages, Appendix 8-A &amp; Diagnostics</b>"));
    tbl_lay->addWidget(tbl_hdr);
    struct IgdRow { QString kind; QString item; QString detail; QString st; };
    std::vector<IgdRow> rows;
    for (const auto& tc : igd_spec.tin_coverages) {
      rows.push_back({QStringLiteral("TIN"), QString::fromStdString(tc.id),
                      QStringLiteral("Barycentric"), QStringLiteral("OK")});
    }
    for (const auto& gc : igd_spec.grid_coverages) {
      rows.push_back({gc.grid_kind == s100::IgdGridKind::VariableCellQuadTree
                          ? QStringLiteral("QT") : QStringLiteral("GRD"),
                      QString::fromStdString(gc.id),
                      gc.sequencing_rule == s100::IgdSequenceType::Morton
                          ? QStringLiteral("Morton/NN") : QStringLiteral("Linear/GeoRect"),
                      QStringLiteral("OK")});
    }
    for (const auto& c : igd_report.appendix_8a_summary) {
      if (c.status == "NotApplicable") continue;
      rows.push_back({QStringLiteral("8-A"), QString::fromStdString(c.id),
                      QString::fromStdString(c.title),
                      c.status == "Pass" ? QStringLiteral("OK") : QStringLiteral("ERR")});
    }
    for (const auto& d : igd_report.diagnostics) {
      rows.push_back({QStringLiteral("DIAG"), QString::fromStdString(d.clause),
                      QString::fromStdString(d.code),
                      d.severity == s100::IgdIssueSeverity::Invalid ? QStringLiteral("ERR") : QStringLiteral("WRN")});
    }
    const int total_rows = static_cast<int>(rows.size());
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Kind"), QStringLiteral("Item"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->horizontalHeader()->setFixedHeight(22);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setColumnWidth(0, 38);
    tbl->setColumnWidth(1, 68);
    tbl->setColumnWidth(2, 126);
    tbl->setColumnWidth(3, 32);
    for (int r = 0; r < total_rows; ++r) {
      tbl->setRowHeight(r, 20);
      tbl->setItem(r, 0, new QTableWidgetItem(rows[r].kind));
      tbl->setItem(r, 1, new QTableWidgetItem(rows[r].item));
      tbl->setItem(r, 2, new QTableWidgetItem(rows[r].detail));
      tbl->setItem(r, 3, new QTableWidgetItem(rows[r].st));
    }
    tbl->setFixedHeight(22 + total_rows * 20 + 4);
    tbl_lay->addWidget(tbl);
    igd_cards_layout->addWidget(tbl_card);
    igd_cards_layout->addStretch();
    style_igd_panel();
  };
  auto relayout_igd_split = [split, layer_list, igd_panel]() {
    if (!igd_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = igd_panel->maximumWidth() < 10000 ? igd_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(igd_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(igd_close, &QPushButton::clicked, igd_panel,
                   [igd_panel]() { igd_panel->setVisible(false); });
  auto* igd_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+I")), &win);
  QObject::connect(igd_shortcut, &QShortcut::activated, igd_panel,
                   [igd_panel, refresh_igd_panel, relayout_igd_split, split]() {
                     const bool show = !igd_panel->isVisible();
                     if (show) refresh_igd_panel();
                     igd_panel->setVisible(show);
                     if (show) {
                       relayout_igd_split();
                       QTimer::singleShot(0, split, relayout_igd_split);
                     }
                   });
  auto style_csl_panel = [&palette_name, csl_panel, csl_scroll, csl_container]() {
    const bool is_night = (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0);
    const bool is_dusk = (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0);
    const QString bg = is_night ? QStringLiteral("#12161c")
                                : (is_dusk ? QStringLiteral("#2c333d")
                                           : QStringLiteral("#f4f6f9"));
    const QString card_bg = is_night ? QStringLiteral("#1a2029")
                                     : (is_dusk ? QStringLiteral("#363f4b")
                                                : QStringLiteral("#ffffff"));
    const QString tbl_bg = is_night ? QStringLiteral("#161b22")
                                    : (is_dusk ? QStringLiteral("#313944")
                                               : QStringLiteral("#fbfcfe"));
    const QString hdr_bg = is_night ? QStringLiteral("#222a36")
                                    : (is_dusk ? QStringLiteral("#3e4856")
                                               : QStringLiteral("#e4e9f0"));
    const QString fg = is_night ? QStringLiteral("#d8e0ea")
                                : (is_dusk ? QStringLiteral("#e8edf3")
                                           : QStringLiteral("#1b2430"));
    const QString brd = is_night ? QStringLiteral("#2c3645")
                                 : (is_dusk ? QStringLiteral("#4b5666")
                                            : QStringLiteral("#c7d0dc"));
    const QString qss = QStringLiteral(
        "#csl_panel { background-color: %1; color: %5; }"
        "#csl_panel QLabel { color: %5; background: transparent; }"
        "#csl_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#csl_panel QScrollArea, #csl_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#csl_panel QFrame#csl_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#csl_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#csl_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, brd);
    csl_panel->setStyleSheet(qss);
    QPalette cpal = csl_panel->palette();
    cpal.setColor(QPalette::Window, QColor(bg));
    cpal.setColor(QPalette::Base, QColor(tbl_bg));
    cpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    cpal.setColor(QPalette::Button, QColor(hdr_bg));
    cpal.setColor(QPalette::WindowText, QColor(fg));
    cpal.setColor(QPalette::Text, QColor(fg));
    cpal.setColor(QPalette::ButtonText, QColor(fg));
    csl_panel->setPalette(cpal);
    csl_panel->setAutoFillBackground(true);
    csl_scroll->setPalette(cpal);
    csl_scroll->setAutoFillBackground(true);
    if (csl_scroll->viewport()) {
      csl_scroll->viewport()->setPalette(cpal);
      csl_scroll->viewport()->setAutoFillBackground(true);
    }
    csl_container->setPalette(cpal);
    csl_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) csl_panel->setStyle(fusion);
    for (QWidget* w : csl_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(cpal);
    }
  };
  auto refresh_csl_panel = [&csl_spec, &csl_report, csl_summary, csl_cards_layout, style_csl_panel]() {
    while (QLayoutItem* it = csl_cards_layout->takeAt(0)) {
      if (QWidget* w = it->widget()) delete w;
      delete it;
    }
    const QString vstr = (csl_report.verdict == s100::CslVerdict::Valid)
                             ? QStringLiteral("VALID")
                             : (csl_report.verdict == s100::CslVerdict::Warning
                                    ? QStringLiteral("WARNING")
                                    : QStringLiteral("INVALID"));
    csl_summary->setText(QStringLiteral("Verdict: %1 | %2 v%3")
                             .arg(vstr,
                                  QString::fromStdString(csl_report.package_name),
                                  QString::fromStdString(csl_report.version)));
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("csl_card"));
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 5, 6, 5);
    sum_lay->setSpacing(3);
    auto add_line = [sum_lay](const QString& txt) {
      auto* l = new QLabel(txt);
      l->setWordWrap(true);
      QFont f = l->font();
      f.setPointSize(8);
      l->setFont(f);
      sum_lay->addWidget(l);
    };
    add_line(QStringLiteral("<b>Package, Types &amp; Verdict Summary</b>"));
    add_line(QStringLiteral("Smp:%1 Rng:%2 Msr:%3 Tmp:%4")
                 .arg(csl_report.sample_count)
                 .arg(csl_report.range_count)
                 .arg(csl_report.measure_count)
                 .arg(csl_report.temporal_count));
    add_line(QStringLiteral("Cls:%1 Assoc:%2 | Err:%3 Wrn:%4")
                 .arg(csl_report.class_count)
                 .arg(csl_report.association_count)
                 .arg(csl_report.invalid_issue_count)
                 .arg(csl_report.warning_issue_count));
    csl_cards_layout->addWidget(sum_card);
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("csl_card"));
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 5, 6, 5);
    tbl_lay->setSpacing(4);
    auto* tbl_hdr = new QLabel(QStringLiteral("<b>Types, UML Profile &amp; Diagnostics</b>"));
    tbl_lay->addWidget(tbl_hdr);
    struct CslRow { QString kind; QString item; QString detail; QString st; };
    std::vector<CslRow> rows;
    for (const auto& s : csl_spec.value_samples) {
      rows.push_back({QStringLiteral("VAL"), QString::fromStdString(s.id),
                      QString::fromStdString(s.literal), QStringLiteral("OK")});
    }
    for (const auto& r : csl_spec.ranges) {
      rows.push_back({QStringLiteral("RNG"), QString::fromStdString(r.id),
                      QStringLiteral("[%1,%2]").arg(r.lower).arg(r.upper), QStringLiteral("OK")});
    }
    for (const auto& c : csl_spec.classes) {
      rows.push_back({QStringLiteral("CLS"), QString::fromStdString(c.name),
                      c.stereotype == s100::CslStereotype::Enumeration ? QStringLiteral("<<Enum>>")
                          : (c.stereotype == s100::CslStereotype::Codelist ? QStringLiteral("<<CL>>") : QStringLiteral("<<Type>>")),
                      QStringLiteral("OK")});
    }
    for (const auto& d : csl_report.diagnostics) {
      rows.push_back({QStringLiteral("DIAG"), QString::fromStdString(d.clause),
                      QString::fromStdString(d.code),
                      d.severity == s100::CslIssueSeverity::Invalid ? QStringLiteral("ERR") : QStringLiteral("WRN")});
    }
    const int total_rows = static_cast<int>(rows.size());
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Kind"), QStringLiteral("Item"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->horizontalHeader()->setFixedHeight(22);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setColumnWidth(0, 38);
    tbl->setColumnWidth(1, 74);
    tbl->setColumnWidth(2, 120);
    tbl->setColumnWidth(3, 32);
    for (int r = 0; r < total_rows; ++r) {
      tbl->setRowHeight(r, 20);
      tbl->setItem(r, 0, new QTableWidgetItem(rows[r].kind));
      tbl->setItem(r, 1, new QTableWidgetItem(rows[r].item));
      tbl->setItem(r, 2, new QTableWidgetItem(rows[r].detail));
      tbl->setItem(r, 3, new QTableWidgetItem(rows[r].st));
    }
    tbl->setFixedHeight(22 + total_rows * 20 + 4);
    tbl_lay->addWidget(tbl);
    csl_cards_layout->addWidget(tbl_card);
    csl_cards_layout->addStretch();
    style_csl_panel();
  };
  auto relayout_csl_split = [split, layer_list, csl_panel]() {
    if (!csl_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = csl_panel->maximumWidth() < 10000 ? csl_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(csl_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(csl_close, &QPushButton::clicked, csl_panel,
                   [csl_panel]() { csl_panel->setVisible(false); });
  auto* csl_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+C")), &win);
  QObject::connect(csl_shortcut, &QShortcut::activated, csl_panel,
                   [csl_panel, refresh_csl_panel, relayout_csl_split, split]() {
                     const bool show = !csl_panel->isVisible();
                     if (show) refresh_csl_panel();
                     csl_panel->setVisible(show);
                     if (show) {
                       relayout_csl_split();
                       QTimer::singleShot(0, split, relayout_csl_split);
                     }
                   });
  auto style_ps_panel = [&palette_name, ps_panel, ps_scroll, ps_container]() {
    const bool is_night = (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0);
    const bool is_dusk = (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0);
    const QString bg = is_night ? QStringLiteral("#12161c")
                                : (is_dusk ? QStringLiteral("#2c333d")
                                           : QStringLiteral("#f4f6f9"));
    const QString card_bg = is_night ? QStringLiteral("#1a2029")
                                     : (is_dusk ? QStringLiteral("#363f4b")
                                                : QStringLiteral("#ffffff"));
    const QString tbl_bg = is_night ? QStringLiteral("#161b22")
                                    : (is_dusk ? QStringLiteral("#313944")
                                               : QStringLiteral("#fbfcfe"));
    const QString hdr_bg = is_night ? QStringLiteral("#222a36")
                                    : (is_dusk ? QStringLiteral("#3e4856")
                                               : QStringLiteral("#e4e9f0"));
    const QString fg = is_night ? QStringLiteral("#d8e0ea")
                                : (is_dusk ? QStringLiteral("#e8edf3")
                                           : QStringLiteral("#1b2430"));
    const QString brd = is_night ? QStringLiteral("#2c3645")
                                 : (is_dusk ? QStringLiteral("#4b5666")
                                            : QStringLiteral("#c7d0dc"));
    const QString qss = QStringLiteral(
        "#ps_panel { background-color: %1; color: %5; }"
        "#ps_panel QLabel { color: %5; background: transparent; }"
        "#ps_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#ps_panel QScrollArea, #ps_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#ps_panel QFrame#ps_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#ps_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#ps_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, brd);
    ps_panel->setStyleSheet(qss);
    QPalette ppal = ps_panel->palette();
    ppal.setColor(QPalette::Window, QColor(bg));
    ppal.setColor(QPalette::Base, QColor(tbl_bg));
    ppal.setColor(QPalette::AlternateBase, QColor(card_bg));
    ppal.setColor(QPalette::Button, QColor(hdr_bg));
    ppal.setColor(QPalette::WindowText, QColor(fg));
    ppal.setColor(QPalette::Text, QColor(fg));
    ppal.setColor(QPalette::ButtonText, QColor(fg));
    ps_panel->setPalette(ppal);
    ps_panel->setAutoFillBackground(true);
    ps_scroll->setPalette(ppal);
    ps_scroll->setAutoFillBackground(true);
    if (ps_scroll->viewport()) {
      ps_scroll->viewport()->setPalette(ppal);
      ps_scroll->viewport()->setAutoFillBackground(true);
    }
    ps_container->setPalette(ppal);
    ps_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) ps_panel->setStyle(fusion);
    for (QWidget* w : ps_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(ppal);
    }
  };
  auto refresh_ps_panel = [&ps_spec, &ps_report, ps_summary, ps_cards_layout, style_ps_panel]() {
    while (QLayoutItem* it = ps_cards_layout->takeAt(0)) {
      if (QWidget* w = it->widget()) delete w;
      delete it;
    }
    const QString vstr = (ps_report.verdict == s100::PsVerdict::Valid)
                             ? QStringLiteral("VALID")
                             : (ps_report.verdict == s100::PsVerdict::Warning
                                    ? QStringLiteral("WARNING")
                                    : QStringLiteral("INVALID"));
    QString cat_str = QStringLiteral("Unspecified");
    switch (ps_report.compliancy_category) {
      case s100::PsCompliancyCategory::Category1: cat_str = QStringLiteral("category1"); break;
      case s100::PsCompliancyCategory::Category2: cat_str = QStringLiteral("category2"); break;
      case s100::PsCompliancyCategory::Category3: cat_str = QStringLiteral("category3"); break;
      case s100::PsCompliancyCategory::Category4: cat_str = QStringLiteral("category4"); break;
      case s100::PsCompliancyCategory::Unknown: cat_str = QStringLiteral("Unknown"); break;
      default: break;
    }
    ps_summary->setText(QStringLiteral("Verdict: %1 | %2 v%3")
                            .arg(vstr,
                                 QString::fromStdString(ps_report.identifier),
                                 QString::fromStdString(ps_report.version)));
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("ps_card"));
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 5, 6, 5);
    sum_lay->setSpacing(3);
    auto add_line = [sum_lay](const QString& txt) {
      auto* l = new QLabel(txt);
      l->setWordWrap(true);
      QFont f = l->font();
      f.setPointSize(8);
      l->setFont(f);
      sum_lay->addWidget(l);
    };
    add_line(QStringLiteral("<b>Product Spec, Category &amp; Section Summary</b>"));
    add_line(QStringLiteral("Title: %1 | Cat: %2")
                 .arg(QString::fromStdString(ps_report.title), cat_str));
    add_line(QStringLiteral("Mand: %1/%2 Opt: %3/3 | Scopes: %4 | Err:%5 Wrn:%6")
                 .arg(ps_report.mandatory_sections_present)
                 .arg(ps_report.mandatory_sections_total)
                 .arg(ps_report.optional_sections_present)
                 .arg(ps_report.scope_count)
                 .arg(ps_report.invalid_issue_count)
                 .arg(ps_report.warning_issue_count));
    ps_cards_layout->addWidget(sum_card);
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("ps_card"));
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 5, 6, 5);
    tbl_lay->setSpacing(4);
    auto* tbl_hdr = new QLabel(QStringLiteral("<b>Sections, Scopes &amp; Diagnostics</b>"));
    tbl_lay->addWidget(tbl_hdr);
    struct PsRow { QString kind; QString item; QString detail; QString st; };
    std::vector<PsRow> rows;
    for (const auto& s : ps_report.sections) {
      rows.push_back({QStringLiteral("SEC"),
                      QStringLiteral("%1 (%2)").arg(QString::fromStdString(s.code), QString::fromStdString(s.clause)),
                      QString::fromStdString(s.title),
                      s.present ? QStringLiteral("OK") : (s.mandatory ? QStringLiteral("ERR") : QStringLiteral("--"))});
    }
    for (const auto& sc : ps_spec.scopes) {
      rows.push_back({QStringLiteral("SCP"), QString::fromStdString(sc.scope_id),
                      QString::fromStdString(sc.level_name.empty() ? sc.level : sc.level_name),
                      QStringLiteral("OK")});
    }
    for (const auto& d : ps_report.diagnostics) {
      rows.push_back({QStringLiteral("DIAG"), QString::fromStdString(d.clause),
                      QString::fromStdString(d.code),
                      d.severity == s100::PsIssueSeverity::Invalid ? QStringLiteral("ERR") : QStringLiteral("WRN")});
    }
    const int total_rows = static_cast<int>(rows.size());
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Kind"), QStringLiteral("Item"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->horizontalHeader()->setFixedHeight(22);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setColumnWidth(0, 36);
    tbl->setColumnWidth(1, 66);
    tbl->setColumnWidth(2, 132);
    tbl->setColumnWidth(3, 30);
    for (int r = 0; r < total_rows; ++r) {
      tbl->setRowHeight(r, 20);
      tbl->setItem(r, 0, new QTableWidgetItem(rows[r].kind));
      tbl->setItem(r, 1, new QTableWidgetItem(rows[r].item));
      tbl->setItem(r, 2, new QTableWidgetItem(rows[r].detail));
      tbl->setItem(r, 3, new QTableWidgetItem(rows[r].st));
    }
    tbl->setFixedHeight(24 + total_rows * 20 + 10);
    tbl_lay->addWidget(tbl);
    ps_cards_layout->addWidget(tbl_card);
    ps_cards_layout->addStretch();
    style_ps_panel();
  };
  auto relayout_ps_split = [split, layer_list, ps_panel]() {
    if (!ps_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = ps_panel->maximumWidth() < 10000 ? ps_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(ps_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(ps_close, &QPushButton::clicked, ps_panel,
                   [ps_panel]() { ps_panel->setVisible(false); });
  auto* ps_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+D")), &win);
  QObject::connect(ps_shortcut, &QShortcut::activated, ps_panel,
                   [ps_panel, refresh_ps_panel, relayout_ps_split, split]() {
                     const bool show = !ps_panel->isVisible();
                     if (show) refresh_ps_panel();
                     ps_panel->setVisible(show);
                     if (show) {
                       relayout_ps_split();
                       QTimer::singleShot(0, split, relayout_ps_split);
                     }
                   });
  auto style_re_panel = [&palette_name, re_panel, re_scroll, re_container]() {
    const bool is_night = (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0);
    const bool is_dusk = (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0);
    const QString bg = is_night ? QStringLiteral("#12161c")
                                : (is_dusk ? QStringLiteral("#2c333d")
                                           : QStringLiteral("#f4f6f9"));
    const QString card_bg = is_night ? QStringLiteral("#1a2029")
                                     : (is_dusk ? QStringLiteral("#363f4b")
                                                : QStringLiteral("#ffffff"));
    const QString tbl_bg = is_night ? QStringLiteral("#161b22")
                                    : (is_dusk ? QStringLiteral("#313944")
                                               : QStringLiteral("#fbfcfe"));
    const QString hdr_bg = is_night ? QStringLiteral("#222a36")
                                    : (is_dusk ? QStringLiteral("#3e4856")
                                               : QStringLiteral("#e4e9f0"));
    const QString fg = is_night ? QStringLiteral("#d8e0ea")
                                : (is_dusk ? QStringLiteral("#e8edf3")
                                           : QStringLiteral("#1b2430"));
    const QString brd = is_night ? QStringLiteral("#2c3645")
                                 : (is_dusk ? QStringLiteral("#4b5666")
                                            : QStringLiteral("#c7d0dc"));
    const QString qss = QStringLiteral(
        "#re_panel { background-color: %1; color: %5; }"
        "#re_panel QLabel { color: %5; background: transparent; }"
        "#re_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#re_panel QScrollArea, #re_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#re_panel QFrame#re_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#re_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#re_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, brd);
    re_panel->setStyleSheet(qss);
    QPalette rpal = re_panel->palette();
    rpal.setColor(QPalette::Window, QColor(bg));
    rpal.setColor(QPalette::Base, QColor(tbl_bg));
    rpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    rpal.setColor(QPalette::Button, QColor(hdr_bg));
    rpal.setColor(QPalette::WindowText, QColor(fg));
    rpal.setColor(QPalette::Text, QColor(fg));
    rpal.setColor(QPalette::ButtonText, QColor(fg));
    re_panel->setPalette(rpal);
    re_panel->setAutoFillBackground(true);
    re_scroll->setPalette(rpal);
    re_scroll->setAutoFillBackground(true);
    if (re_scroll->viewport()) {
      re_scroll->viewport()->setPalette(rpal);
      re_scroll->viewport()->setAutoFillBackground(true);
    }
    re_container->setPalette(rpal);
    re_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) re_panel->setStyle(fusion);
    for (QWidget* w : re_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(rpal);
    }
  };
  auto refresh_re_panel = [&re_spec, &re_report, re_summary, re_cards_layout, style_re_panel]() {
    while (QLayoutItem* it = re_cards_layout->takeAt(0)) {
      if (QWidget* w = it->widget()) delete w;
      delete it;
    }
    const QString vstr = (re_report.verdict == s100::ReVerdict::Valid)
                             ? QStringLiteral("VALID")
                             : (re_report.verdict == s100::ReVerdict::Warning
                                    ? QStringLiteral("WARNING")
                                    : QStringLiteral("INVALID"));
    QString kstr = QStringLiteral("Concept");
    switch (re_report.register_kind) {
      case s100::ReRegisterKind::DataDictionary: kstr = QStringLiteral("DataDictionary"); break;
      case s100::ReRegisterKind::Portrayal: kstr = QStringLiteral("Portrayal"); break;
      case s100::ReRegisterKind::Metadata: kstr = QStringLiteral("Metadata"); break;
      case s100::ReRegisterKind::ProductSpecification: kstr = QStringLiteral("ProductSpec"); break;
      case s100::ReRegisterKind::ProducerCode: kstr = QStringLiteral("ProducerCode"); break;
      default: break;
    }
    re_summary->setText(QStringLiteral("Verdict: %1 | %2 (%3)")
                            .arg(vstr, QString::fromStdString(re_report.register_name), kstr));
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("re_card"));
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 5, 6, 5);
    sum_lay->setSpacing(3);
    auto add_line = [sum_lay](const QString& txt) {
      auto* l = new QLabel(txt);
      l->setWordWrap(true);
      QFont f = l->font();
      f.setPointSize(8);
      l->setFont(f);
      sum_lay->addWidget(l);
    };
    add_line(QStringLiteral("<b>Register, Status Breakdown &amp; Verdict</b>"));
    add_line(QStringLiteral("LastChange: %1 | Orgs: %2 | Items: %3")
                 .arg(QString::fromStdString(re_report.date_of_last_change))
                 .arg(re_report.submitting_org_count)
                 .arg(re_report.item_count));
    add_line(QStringLiteral("Val:%1 Prc:%2 Sup:%3 Ret:%4 Clr:%5 NV:%6")
                 .arg(re_report.valid_item_count)
                 .arg(re_report.processing_item_count)
                 .arg(re_report.superseded_item_count)
                 .arg(re_report.retired_item_count)
                 .arg(re_report.clarified_item_count)
                 .arg(re_report.not_valid_item_count));
    add_line(QStringLiteral("Mgmt:%1 | Err:%2 Wrn:%3")
                 .arg(re_report.management_record_count)
                 .arg(re_report.invalid_issue_count)
                 .arg(re_report.warning_issue_count));
    re_cards_layout->addWidget(sum_card);
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("re_card"));
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 5, 6, 5);
    tbl_lay->setSpacing(4);
    auto* tbl_hdr = new QLabel(QStringLiteral("<b>Items, Proposals &amp; Diagnostics</b>"));
    tbl_lay->addWidget(tbl_hdr);
    struct ReRow { QString kind; QString item; QString detail; QString st; };
    std::vector<ReRow> rows;
    for (const auto& it : re_spec.items) {
      QString ist = QStringLiteral("VAL");
      switch (it.item_status) {
        case s100::ReItemStatus::Processing: ist = QStringLiteral("PRC"); break;
        case s100::ReItemStatus::Superseded: ist = QStringLiteral("SUP"); break;
        case s100::ReItemStatus::NotValid: ist = QStringLiteral("NV"); break;
        case s100::ReItemStatus::Retired: ist = QStringLiteral("RET"); break;
        case s100::ReItemStatus::Clarified: ist = QStringLiteral("CLR"); break;
        default: break;
      }
      rows.push_back({QStringLiteral("ITM"),
                      QStringLiteral("#%1").arg(it.item_identifier),
                      QString::fromStdString(it.camel_case.empty() ? it.name : it.camel_case),
                      ist});
    }
    for (const auto& d : re_report.diagnostics) {
      rows.push_back({QStringLiteral("DIAG"), QString::fromStdString(d.clause),
                      QString::fromStdString(d.code),
                      d.severity == s100::ReIssueSeverity::Invalid ? QStringLiteral("ERR") : QStringLiteral("WRN")});
    }
    const int total_rows = static_cast<int>(rows.size());
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Kind"), QStringLiteral("Item"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->horizontalHeader()->setFixedHeight(22);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setColumnWidth(0, 36);
    tbl->setColumnWidth(1, 56);
    tbl->setColumnWidth(2, 142);
    tbl->setColumnWidth(3, 30);
    for (int r = 0; r < total_rows; ++r) {
      tbl->setRowHeight(r, 20);
      tbl->setItem(r, 0, new QTableWidgetItem(rows[r].kind));
      tbl->setItem(r, 1, new QTableWidgetItem(rows[r].item));
      tbl->setItem(r, 2, new QTableWidgetItem(rows[r].detail));
      tbl->setItem(r, 3, new QTableWidgetItem(rows[r].st));
    }
    tbl->setFixedHeight(24 + total_rows * 20 + 10);
    tbl_lay->addWidget(tbl);
    re_cards_layout->addWidget(tbl_card);
    re_cards_layout->addStretch();
    style_re_panel();
  };
  auto relayout_re_split = [split, layer_list, re_panel]() {
    if (!re_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = re_panel->maximumWidth() < 10000 ? re_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(re_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(re_close, &QPushButton::clicked, re_panel,
                   [re_panel]() { re_panel->setVisible(false); });
  auto* re_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+R")), &win);
  QObject::connect(re_shortcut, &QShortcut::activated, re_panel,
                   [re_panel, refresh_re_panel, relayout_re_split, split]() {
                     const bool show = !re_panel->isVisible();
                     if (show) refresh_re_panel();
                     re_panel->setVisible(show);
                     if (show) {
                       relayout_re_split();
                       QTimer::singleShot(0, split, relayout_re_split);
                     }
                   });
  auto style_cd_panel = [&palette_name, cd_panel, cd_scroll, cd_container]() {
    const bool is_night = (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0);
    const bool is_dusk = (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0);
    const QString bg = is_night ? QStringLiteral("#12161c")
                                : (is_dusk ? QStringLiteral("#2c333d")
                                           : QStringLiteral("#f4f6f9"));
    const QString card_bg = is_night ? QStringLiteral("#1a2029")
                                     : (is_dusk ? QStringLiteral("#363f4b")
                                                : QStringLiteral("#ffffff"));
    const QString tbl_bg = is_night ? QStringLiteral("#161b22")
                                    : (is_dusk ? QStringLiteral("#313944")
                                               : QStringLiteral("#fbfcfe"));
    const QString hdr_bg = is_night ? QStringLiteral("#222a36")
                                    : (is_dusk ? QStringLiteral("#3e4856")
                                               : QStringLiteral("#e4e9f0"));
    const QString fg = is_night ? QStringLiteral("#d8e0ea")
                                : (is_dusk ? QStringLiteral("#e8edf3")
                                           : QStringLiteral("#1b2430"));
    const QString brd = is_night ? QStringLiteral("#2c3645")
                                 : (is_dusk ? QStringLiteral("#4b5666")
                                            : QStringLiteral("#c7d0dc"));
    const QString qss = QStringLiteral(
        "#cd_panel { background-color: %1; color: %5; }"
        "#cd_panel QLabel { color: %5; background: transparent; }"
        "#cd_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#cd_panel QScrollArea, #cd_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#cd_panel QFrame#cd_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#cd_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#cd_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, brd);
    cd_panel->setStyleSheet(qss);
    QPalette dpal = cd_panel->palette();
    dpal.setColor(QPalette::Window, QColor(bg));
    dpal.setColor(QPalette::Base, QColor(tbl_bg));
    dpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    dpal.setColor(QPalette::Button, QColor(hdr_bg));
    dpal.setColor(QPalette::WindowText, QColor(fg));
    dpal.setColor(QPalette::Text, QColor(fg));
    dpal.setColor(QPalette::ButtonText, QColor(fg));
    cd_panel->setPalette(dpal);
    cd_panel->setAutoFillBackground(true);
    cd_scroll->setPalette(dpal);
    cd_scroll->setAutoFillBackground(true);
    if (cd_scroll->viewport()) {
      cd_scroll->viewport()->setPalette(dpal);
      cd_scroll->viewport()->setAutoFillBackground(true);
    }
    cd_container->setPalette(dpal);
    cd_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) cd_panel->setStyle(fusion);
    for (QWidget* w : cd_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(dpal);
    }
  };
  auto refresh_cd_panel = [&cd_spec, &cd_report, cd_summary, cd_cards_layout, style_cd_panel]() {
    while (QLayoutItem* it = cd_cards_layout->takeAt(0)) {
      if (QWidget* w = it->widget()) delete w;
      delete it;
    }
    const QString vstr = (cd_report.verdict == s100::CdVerdict::Valid)
                             ? QStringLiteral("VALID")
                             : (cd_report.verdict == s100::CdVerdict::Warning
                                    ? QStringLiteral("WARNING")
                                    : QStringLiteral("INVALID"));
    cd_summary->setText(QStringLiteral("Verdict: %1 | %2 v%3")
                            .arg(vstr,
                                 QString::fromStdString(cd_report.register_name),
                                 QString::fromStdString(cd_report.version)));
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("cd_card"));
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 5, 6, 5);
    sum_lay->setSpacing(3);
    auto add_line = [sum_lay](const QString& txt) {
      auto* l = new QLabel(txt);
      l->setWordWrap(true);
      QFont f = l->font();
      f.setPointSize(8);
      l->setFont(f);
      sum_lay->addWidget(l);
    };
    add_line(QStringLiteral("<b>Concept &amp; Data Dictionary Summary</b>"));
    add_line(QStringLiteral("Concepts:%1 Feat:%2 Info:%3")
                 .arg(cd_report.concept_count)
                 .arg(cd_report.feature_count)
                 .arg(cd_report.information_count));
    add_line(QStringLiteral("Simp:%1 Cplx:%2 Enum:%3 | Err:%4 Wrn:%5")
                 .arg(cd_report.simple_attribute_count)
                 .arg(cd_report.complex_attribute_count)
                 .arg(cd_report.enumerated_value_count)
                 .arg(cd_report.invalid_issue_count)
                 .arg(cd_report.warning_issue_count));
    cd_cards_layout->addWidget(sum_card);
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("cd_card"));
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 5, 6, 5);
    tbl_lay->setSpacing(4);
    auto* tbl_hdr = new QLabel(QStringLiteral("<b>Dictionary Entries &amp; Diagnostics</b>"));
    tbl_lay->addWidget(tbl_hdr);
    struct CdRow { QString kind; QString item; QString detail; QString st; };
    std::vector<CdRow> rows;
    for (const auto& f : cd_spec.features) {
      rows.push_back({QStringLiteral("FEAT"), QString::fromStdString(f.camel_case),
                      QStringLiteral("Concept #%1").arg(f.concept_reference), QStringLiteral("OK")});
    }
    for (const auto& sa : cd_spec.simple_attributes) {
      rows.push_back({QStringLiteral("ATTR"), QString::fromStdString(sa.camel_case),
                      sa.value_type == s100::CdAttributeValueType::Enumeration ? QStringLiteral("enumeration")
                          : (sa.value_type == s100::CdAttributeValueType::S100CodeList ? QStringLiteral("S100_CodeList")
                                                                                      : QStringLiteral("simple")),
                      QStringLiteral("OK")});
    }
    for (const auto& ca : cd_spec.complex_attributes) {
      rows.push_back({QStringLiteral("CPLX"), QString::fromStdString(ca.camel_case),
                      QStringLiteral("%1 sub-attr(s)").arg(ca.sub_attributes.size()), QStringLiteral("OK")});
    }
    for (const auto& d : cd_report.diagnostics) {
      rows.push_back({QStringLiteral("DIAG"), QString::fromStdString(d.clause),
                      QString::fromStdString(d.code),
                      d.severity == s100::CdIssueSeverity::Invalid ? QStringLiteral("ERR") : QStringLiteral("WRN")});
    }
    const int total_rows = static_cast<int>(rows.size());
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Kind"), QStringLiteral("Item"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->horizontalHeader()->setFixedHeight(22);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setColumnWidth(0, 38);
    tbl->setColumnWidth(1, 74);
    tbl->setColumnWidth(2, 122);
    tbl->setColumnWidth(3, 30);
    for (int r = 0; r < total_rows; ++r) {
      tbl->setRowHeight(r, 20);
      tbl->setItem(r, 0, new QTableWidgetItem(rows[r].kind));
      tbl->setItem(r, 1, new QTableWidgetItem(rows[r].item));
      tbl->setItem(r, 2, new QTableWidgetItem(rows[r].detail));
      tbl->setItem(r, 3, new QTableWidgetItem(rows[r].st));
    }
    tbl->setFixedHeight(24 + total_rows * 20 + 10);
    tbl_lay->addWidget(tbl);
    cd_cards_layout->addWidget(tbl_card);
    cd_cards_layout->addStretch();
    style_cd_panel();
  };
  auto relayout_cd_split = [split, layer_list, cd_panel]() {
    if (!cd_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = cd_panel->maximumWidth() < 10000 ? cd_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(cd_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(cd_close, &QPushButton::clicked, cd_panel,
                   [cd_panel]() { cd_panel->setVisible(false); });
  auto* cd_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+K")), &win);
  QObject::connect(cd_shortcut, &QShortcut::activated, cd_panel,
                   [cd_panel, refresh_cd_panel, relayout_cd_split, split]() {
                     const bool show = !cd_panel->isVisible();
                     if (show) refresh_cd_panel();
                     cd_panel->setVisible(show);
                     if (show) {
                       relayout_cd_split();
                       QTimer::singleShot(0, split, relayout_cd_split);
                     }
                   });
  auto style_pr_panel = [&palette_name, pr_panel, pr_scroll, pr_container]() {
    const bool is_night = (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0);
    const bool is_dusk = (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0);
    const QString bg = is_night ? QStringLiteral("#12161c")
                                : (is_dusk ? QStringLiteral("#2c333d")
                                           : QStringLiteral("#f4f6f9"));
    const QString card_bg = is_night ? QStringLiteral("#1a2029")
                                     : (is_dusk ? QStringLiteral("#363f4b")
                                                : QStringLiteral("#ffffff"));
    const QString tbl_bg = is_night ? QStringLiteral("#161b22")
                                    : (is_dusk ? QStringLiteral("#313944")
                                               : QStringLiteral("#fbfcfe"));
    const QString hdr_bg = is_night ? QStringLiteral("#222a36")
                                    : (is_dusk ? QStringLiteral("#3e4856")
                                               : QStringLiteral("#e4e9f0"));
    const QString fg = is_night ? QStringLiteral("#d8e0ea")
                                : (is_dusk ? QStringLiteral("#e8edf3")
                                           : QStringLiteral("#1b2430"));
    const QString brd = is_night ? QStringLiteral("#2c3645")
                                 : (is_dusk ? QStringLiteral("#4b5666")
                                            : QStringLiteral("#c7d0dc"));
    const QString qss = QStringLiteral(
        "#pr_panel { background-color: %1; color: %5; }"
        "#pr_panel QLabel { color: %5; background: transparent; }"
        "#pr_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#pr_panel QScrollArea, #pr_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#pr_panel QFrame#pr_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#pr_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#pr_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, brd);
    pr_panel->setStyleSheet(qss);
    QPalette dpal = pr_panel->palette();
    dpal.setColor(QPalette::Window, QColor(bg));
    dpal.setColor(QPalette::Base, QColor(tbl_bg));
    dpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    dpal.setColor(QPalette::Button, QColor(hdr_bg));
    dpal.setColor(QPalette::WindowText, QColor(fg));
    dpal.setColor(QPalette::Text, QColor(fg));
    dpal.setColor(QPalette::ButtonText, QColor(fg));
    pr_panel->setPalette(dpal);
    pr_panel->setAutoFillBackground(true);
    pr_scroll->setPalette(dpal);
    pr_scroll->setAutoFillBackground(true);
    if (pr_scroll->viewport()) {
      pr_scroll->viewport()->setPalette(dpal);
      pr_scroll->viewport()->setAutoFillBackground(true);
    }
    pr_container->setPalette(dpal);
    pr_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) pr_panel->setStyle(fusion);
    for (QWidget* w : pr_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(dpal);
    }
  };
  auto ensure_pr_demo = [&pr_reg, &pr_report, &pr_loaded]() {
    if (pr_loaded) return;
    const std::string demo =
        "[register]\n"
        "name=IHO Portrayal Register\n"
        "owner_short_name=IHO\n"
        "owner_full_name=International Hydrographic Organization\n"
        "domain_name=portrayal\n"
        "domain_description=S-100 Part 2b demo\n"
        "ecdis_intended=true\n"
        "[schema]\n"
        "xml_id=symSchema\n"
        "schema_type=SymbolSchema\n"
        "xml_schema_ref=symbol.xsd\n"
        "[visual_item]\n"
        "xml_id=symBoy\n"
        "kind=Symbol\n"
        "item_schema=symSchema\n"
        "[colour_value]\n"
        "xml_id=cvBlack\n"
        "srgb=0,0,0\n"
        "[colour_palette]\n"
        "xml_id=palDay\n"
        "[colour_palette]\n"
        "xml_id=palDusk\n"
        "[colour_palette]\n"
        "xml_id=palNight\n"
        "[colour_token]\n"
        "xml_id=tokCHBLK\n"
        "token=CHBLK\n"
        "value=cvBlack|palDay|0.0\n"
        "value=cvBlack|palDusk|0.0\n"
        "value=cvBlack|palNight|0.0\n"
        "[font]\n"
        "xml_id=fontSans\n"
        "font_file_ref=sans.ttf\n"
        "font_type=ttf\n"
        "[display_mode]\n"
        "xml_id=dmStd\n"
        "[viewing_group_layer]\n"
        "xml_id=vglBase\n"
        "display_modes=dmStd\n"
        "[viewing_group]\n"
        "xml_id=vgBase\n"
        "viewing_group_layers=vglBase\n"
        "[display_plane]\n"
        "xml_id=dpUnder\n"
        "order=1\n"
        "[drawing_priority]\n"
        "xml_id=prio1\n"
        "priority=3\n"
        "[context_parameter]\n"
        "xml_id=cpFlag\n"
        "parameter_type=boolean\n"
        "default_value=true\n"
        "[alert_message]\n"
        "xml_id=msgDepth\n"
        "text=eng|Depth alert\n"
        "[alert_highlight]\n"
        "xml_id=hlDepth\n"
        "viewing_groups=vgBase\n"
        "msg=msgDepth\n"
        "[alert]\n"
        "xml_id=alertDepth\n"
        "route_monitor=alarm|msgDepth|hlDepth\n";
    std::string err;
    if (s100::parse_portrayal_register_ini(demo, pr_reg, err)) {
      pr_report = s100::validate_portrayal_register(pr_reg);
      pr_loaded = true;
    }
  };
  auto refresh_pr_panel = [&pr_reg, &pr_report, &pr_loaded, ensure_pr_demo, pr_summary, pr_cards_layout, style_pr_panel]() {
    ensure_pr_demo();
    while (QLayoutItem* it = pr_cards_layout->takeAt(0)) {
      if (QWidget* w = it->widget()) delete w;
      delete it;
    }
    if (!pr_loaded) {
      pr_summary->setText(QStringLiteral("No Part 2b portrayal register loaded"));
      style_pr_panel();
      return;
    }
    const QString vstr = (pr_report.verdict == s100::PrVerdict::Valid)
                             ? QStringLiteral("VALID")
                             : (pr_report.verdict == s100::PrVerdict::Warning
                                    ? QStringLiteral("WARNING")
                                    : QStringLiteral("INVALID"));
    pr_summary->setText(QStringLiteral("Verdict: %1 | %2")
                            .arg(vstr, QString::fromStdString(pr_reg.meta.name)));
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("pr_card"));
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 5, 6, 5);
    sum_lay->setSpacing(3);
    auto add_line = [sum_lay](const QString& txt) {
      auto* l = new QLabel(txt);
      l->setWordWrap(true);
      QFont f = l->font();
      f.setPointSize(8);
      l->setFont(f);
      sum_lay->addWidget(l);
    };
    add_line(QStringLiteral("<b>Portrayal Register Summary</b>"));
    add_line(QStringLiteral("Schemas:%1 Visual:%2 Tokens:%3")
                 .arg(pr_report.schema_count)
                 .arg(pr_report.visual_item_count)
                 .arg(pr_report.colour_token_count));
    add_line(QStringLiteral("Fonts:%1 Display:%2 Alerts:%3 | Err:%4 Wrn:%5")
                 .arg(pr_report.font_count)
                 .arg(pr_report.display_control_count)
                 .arg(pr_report.alert_component_count)
                 .arg(pr_report.invalid_count)
                 .arg(pr_report.warning_count));
    pr_cards_layout->addWidget(sum_card);
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("pr_card"));
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 5, 6, 5);
    tbl_lay->setSpacing(4);
    auto* tbl_hdr = new QLabel(QStringLiteral("<b>Register Items &amp; Diagnostics</b>"));
    tbl_lay->addWidget(tbl_hdr);
    struct PrRow { QString kind; QString item; QString detail; QString st; };
    std::vector<PrRow> rows;
    for (const auto& sc : pr_reg.schemas) {
      rows.push_back({QStringLiteral("SCH"), QString::fromStdString(sc.xml_id),
                      QString::fromUtf8(s100::pr_item_type_name(sc.schema_type)), QStringLiteral("OK")});
    }
    for (const auto& v : pr_reg.visual_items) {
      rows.push_back({QStringLiteral("VIS"), QString::fromStdString(v.xml_id),
                      QString::fromUtf8(s100::pr_item_type_name(v.kind)), QStringLiteral("OK")});
    }
    for (const auto& t : pr_reg.colour_tokens) {
      rows.push_back({QStringLiteral("TOK"), QString::fromStdString(t.xml_id),
                      QString::fromStdString(t.token), QStringLiteral("OK")});
    }
    for (const auto& f : pr_reg.fonts) {
      rows.push_back({QStringLiteral("FNT"), QString::fromStdString(f.xml_id),
                      QString::fromStdString(f.font_type_raw), QStringLiteral("OK")});
    }
    for (const auto& a : pr_reg.alerts) {
      rows.push_back({QStringLiteral("ALT"), QString::fromStdString(a.xml_id),
                      QStringLiteral("alert"), QStringLiteral("OK")});
    }
    for (const auto& d : pr_report.issues) {
      rows.push_back({QStringLiteral("DIAG"), QString::fromStdString(d.subject),
                      QString::fromStdString(d.code),
                      d.severity == s100::PrIssueSeverity::Invalid ? QStringLiteral("ERR") : QStringLiteral("WRN")});
    }
    const int total_rows = static_cast<int>(rows.size());
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Kind"), QStringLiteral("Item"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->horizontalHeader()->setFixedHeight(22);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->setColumnWidth(0, 36);
    tbl->setColumnWidth(1, 62);
    tbl->setColumnWidth(2, 148);
    tbl->setColumnWidth(3, 28);
    int rows_h = 0;
    for (int r = 0; r < total_rows; ++r) {
      const bool diag = rows[r].kind == QStringLiteral("DIAG");
      const int rh = diag ? 36 : 20;
      rows_h += rh;
      tbl->setRowHeight(r, rh);
      auto* k = new QTableWidgetItem(rows[r].kind);
      auto* item = new QTableWidgetItem(rows[r].item);
      auto* detail = new QTableWidgetItem(rows[r].detail);
      auto* st = new QTableWidgetItem(rows[r].st);
      if (diag) {
        item->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        detail->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
      }
      tbl->setItem(r, 0, k);
      tbl->setItem(r, 1, item);
      tbl->setItem(r, 2, detail);
      tbl->setItem(r, 3, st);
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    tbl_lay->addWidget(tbl);
    pr_cards_layout->addWidget(tbl_card);
    pr_cards_layout->addStretch();
    style_pr_panel();
  };
  auto relayout_pr_split = [split, layer_list, pr_panel]() {
    if (!pr_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = pr_panel->maximumWidth() < 10000 ? pr_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(pr_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(pr_close, &QPushButton::clicked, pr_panel,
                   [pr_panel]() { pr_panel->setVisible(false); });
  auto* pr_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+B")), &win);
  QObject::connect(pr_shortcut, &QShortcut::activated, pr_panel,
                   [pr_panel, refresh_pr_panel, relayout_pr_split, split]() {
                     const bool show = !pr_panel->isVisible();
                     if (show) refresh_pr_panel();
                     pr_panel->setVisible(show);
                     if (show) {
                       relayout_pr_split();
                       QTimer::singleShot(0, split, relayout_pr_split);
                     }
                   });
  auto style_mp_panel = [&palette_name, mp_panel, mp_scroll, mp_container]() {
    const bool is_night = (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0);
    const bool is_dusk = (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0);
    const QString bg = is_night ? QStringLiteral("#12161c")
                                : (is_dusk ? QStringLiteral("#2c333d")
                                           : QStringLiteral("#f4f6f9"));
    const QString card_bg = is_night ? QStringLiteral("#1a2029")
                                     : (is_dusk ? QStringLiteral("#363f4b")
                                                : QStringLiteral("#ffffff"));
    const QString tbl_bg = is_night ? QStringLiteral("#161b22")
                                    : (is_dusk ? QStringLiteral("#313944")
                                               : QStringLiteral("#fbfcfe"));
    const QString hdr_bg = is_night ? QStringLiteral("#222a36")
                                    : (is_dusk ? QStringLiteral("#3e4856")
                                               : QStringLiteral("#e4e9f0"));
    const QString fg = is_night ? QStringLiteral("#d8e0ea")
                                : (is_dusk ? QStringLiteral("#e8edf3")
                                           : QStringLiteral("#1b2430"));
    const QString brd = is_night ? QStringLiteral("#2c3645")
                                 : (is_dusk ? QStringLiteral("#4b5666")
                                            : QStringLiteral("#c7d0dc"));
    const QString qss = QStringLiteral(
        "#mp_panel { background-color: %1; color: %5; }"
        "#mp_panel QLabel { color: %5; background: transparent; }"
        "#mp_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#mp_panel QScrollArea, #mp_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#mp_panel QFrame#mp_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#mp_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#mp_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, brd);
    mp_panel->setStyleSheet(qss);
    QPalette dpal = mp_panel->palette();
    dpal.setColor(QPalette::Window, QColor(bg));
    dpal.setColor(QPalette::Base, QColor(tbl_bg));
    dpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    dpal.setColor(QPalette::Button, QColor(hdr_bg));
    dpal.setColor(QPalette::WindowText, QColor(fg));
    dpal.setColor(QPalette::Text, QColor(fg));
    dpal.setColor(QPalette::ButtonText, QColor(fg));
    mp_panel->setPalette(dpal);
    mp_panel->setAutoFillBackground(true);
    mp_scroll->setPalette(dpal);
    mp_scroll->setAutoFillBackground(true);
    if (mp_scroll->viewport()) {
      mp_scroll->viewport()->setPalette(dpal);
      mp_scroll->viewport()->setAutoFillBackground(true);
    }
    mp_container->setPalette(dpal);
    mp_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) mp_panel->setStyle(fusion);
    for (QWidget* w : mp_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(dpal);
    }
  };
  auto refresh_mp_panel = [&mp_rel, &mp_report, &mp_loaded, mp_summary, mp_cards_layout, style_mp_panel]() {
    while (QLayoutItem* it = mp_cards_layout->takeAt(0)) {
      if (QWidget* w = it->widget()) delete w;
      delete it;
    }
    if (!mp_loaded) {
      mp_summary->setText(QStringLiteral("No Part 12 maintenance release loaded"));
      style_mp_panel();
      return;
    }
    const QString vstr = (mp_report.verdict == s100::MpVerdict::Valid)
                             ? QStringLiteral("VALID")
                             : (mp_report.verdict == s100::MpVerdict::Warning
                                    ? QStringLiteral("WARNING")
                                    : QStringLiteral("INVALID"));
    mp_summary->setText(QStringLiteral("Verdict: %1 | %2 (%3 -> %4)")
                            .arg(vstr,
                                 QString::fromUtf8(s100::mp_change_type_name(mp_report.change_type)),
                                 QString::fromStdString(mp_report.previous_version),
                                 QString::fromStdString(mp_report.target_version)));
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("mp_card"));
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 5, 6, 5);
    sum_lay->setSpacing(3);
    auto add_line = [sum_lay](const QString& txt) {
      auto* l = new QLabel(txt);
      l->setWordWrap(true);
      QFont f = l->font();
      f.setPointSize(8);
      l->setFont(f);
      sum_lay->addWidget(l);
    };
    add_line(QStringLiteral("<b>Maintenance Release Summary</b>"));
    add_line(QStringLiteral("Title: %1").arg(QString::fromStdString(mp_rel.release_title)));
    add_line(QStringLiteral("Expected: %1 | Changes:%2 Proposals:%3")
                 .arg(QString::fromStdString(mp_report.expected_target_version))
                 .arg(mp_report.change_list_count)
                 .arg(mp_report.proposal_count));
    add_line(QStringLiteral("Locations:%1 | Err:%2 Wrn:%3")
                 .arg(mp_report.location_count)
                 .arg(mp_report.invalid_count)
                 .arg(mp_report.warning_count));
    mp_cards_layout->addWidget(sum_card);
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("mp_card"));
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 5, 6, 5);
    tbl_lay->setSpacing(4);
    auto* tbl_hdr = new QLabel(QStringLiteral("<b>Proposals &amp; Diagnostics</b>"));
    tbl_lay->addWidget(tbl_hdr);
    struct MpRow { QString kind; QString item; QString detail; QString st; };
    std::vector<MpRow> rows;
    for (std::size_t i = 0; i < mp_rel.change_list.size(); ++i) {
      rows.push_back({QStringLiteral("CHG"), QStringLiteral("#%1").arg(i + 1),
                      QString::fromStdString(mp_rel.change_list[i]), QStringLiteral("OK")});
    }
    for (const auto& p : mp_rel.proposals) {
      rows.push_back({QStringLiteral("PRP"),
                      QString::fromStdString(p.proposal_id.empty() ? p.organization : p.proposal_id),
                      QString::fromUtf8(s100::mp_change_type_name(p.proposal_type)),
                      QStringLiteral("OK")});
    }
    for (const auto& d : mp_report.issues) {
      rows.push_back({QStringLiteral("DIAG"), QString::fromStdString(d.subject),
                      QString::fromStdString(d.code),
                      d.severity == s100::MpIssueSeverity::Invalid ? QStringLiteral("ERR") : QStringLiteral("WRN")});
    }
    const int total_rows = static_cast<int>(rows.size());
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Kind"), QStringLiteral("Item"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->horizontalHeader()->setFixedHeight(22);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->setColumnWidth(0, 36);
    tbl->setColumnWidth(1, 64);
    tbl->setColumnWidth(2, 146);
    tbl->setColumnWidth(3, 28);
    int rows_h = 0;
    for (int r = 0; r < total_rows; ++r) {
      const bool diag = rows[r].kind == QStringLiteral("DIAG");
      const int rh = diag ? 36 : 20;
      rows_h += rh;
      tbl->setRowHeight(r, rh);
      tbl->setItem(r, 0, new QTableWidgetItem(rows[r].kind));
      tbl->setItem(r, 1, new QTableWidgetItem(rows[r].item));
      tbl->setItem(r, 2, new QTableWidgetItem(rows[r].detail));
      tbl->setItem(r, 3, new QTableWidgetItem(rows[r].st));
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    tbl_lay->addWidget(tbl);
    mp_cards_layout->addWidget(tbl_card);
    mp_cards_layout->addStretch();
    style_mp_panel();
  };
  auto relayout_mp_split = [split, layer_list, mp_panel]() {
    if (!mp_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = mp_panel->maximumWidth() < 10000 ? mp_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(mp_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(mp_close, &QPushButton::clicked, mp_panel,
                   [mp_panel]() { mp_panel->setVisible(false); });
  auto* mp_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+V")), &win);
  QObject::connect(mp_shortcut, &QShortcut::activated, mp_panel,
                   [mp_panel, refresh_mp_panel, relayout_mp_split, split]() {
                     const bool show = !mp_panel->isVisible();
                     if (show) refresh_mp_panel();
                     mp_panel->setVisible(show);
                     if (show) {
                       relayout_mp_split();
                       QTimer::singleShot(0, split, relayout_mp_split);
                     }
                   });
  auto style_hp_panel = [&palette_name, hp_panel, hp_scroll, hp_container]() {
    const bool is_night = (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0);
    const bool is_dusk = (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0);
    const QString bg = is_night ? QStringLiteral("#12161c")
                                : (is_dusk ? QStringLiteral("#2c333d")
                                           : QStringLiteral("#f4f6f9"));
    const QString card_bg = is_night ? QStringLiteral("#1a2029")
                                     : (is_dusk ? QStringLiteral("#363f4b")
                                                : QStringLiteral("#ffffff"));
    const QString tbl_bg = is_night ? QStringLiteral("#161b22")
                                    : (is_dusk ? QStringLiteral("#313944")
                                               : QStringLiteral("#fbfcfe"));
    const QString hdr_bg = is_night ? QStringLiteral("#222a36")
                                    : (is_dusk ? QStringLiteral("#3e4856")
                                               : QStringLiteral("#e4e9f0"));
    const QString fg = is_night ? QStringLiteral("#d8e0ea")
                                : (is_dusk ? QStringLiteral("#e8edf3")
                                           : QStringLiteral("#1b2430"));
    const QString brd = is_night ? QStringLiteral("#2c3645")
                                 : (is_dusk ? QStringLiteral("#4b5666")
                                            : QStringLiteral("#c7d0dc"));
    const QString qss = QStringLiteral(
        "#hp_panel { background-color: %1; color: %5; }"
        "#hp_panel QLabel { color: %5; background: transparent; }"
        "#hp_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#hp_panel QScrollArea, #hp_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#hp_panel QFrame#hp_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#hp_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#hp_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, brd);
    hp_panel->setStyleSheet(qss);
    QPalette dpal = hp_panel->palette();
    dpal.setColor(QPalette::Window, QColor(bg));
    dpal.setColor(QPalette::Base, QColor(tbl_bg));
    dpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    dpal.setColor(QPalette::Button, QColor(hdr_bg));
    dpal.setColor(QPalette::WindowText, QColor(fg));
    dpal.setColor(QPalette::Text, QColor(fg));
    dpal.setColor(QPalette::ButtonText, QColor(fg));
    hp_panel->setPalette(dpal);
    hp_panel->setAutoFillBackground(true);
    hp_scroll->setPalette(dpal);
    hp_scroll->setAutoFillBackground(true);
    if (hp_scroll->viewport()) {
      hp_scroll->viewport()->setPalette(dpal);
      hp_scroll->viewport()->setAutoFillBackground(true);
    }
    hp_container->setPalette(dpal);
    hp_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) hp_panel->setStyle(fusion);
    for (QWidget* w : hp_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(dpal);
    }
  };
  auto refresh_hp_panel = [&hp_profile, &hp_report, &hp_loaded, hp_summary, hp_cards_layout, style_hp_panel]() {
    while (QLayoutItem* it = hp_cards_layout->takeAt(0)) {
      if (QWidget* w = it->widget()) delete w;
      delete it;
    }
    if (!hp_loaded) {
      hp_summary->setText(QStringLiteral("No Part 16a profile loaded"));
      style_hp_panel();
      return;
    }
    const QString vstr = (hp_report.verdict == s100::HpVerdict::Valid)
                             ? QStringLiteral("VALID")
                             : (hp_report.verdict == s100::HpVerdict::Warning
                                    ? QStringLiteral("WARNING")
                                    : QStringLiteral("INVALID"));
    hp_summary->setText(QStringLiteral("Verdict: %1 | %2 (%3)")
                            .arg(vstr,
                                 QString::fromUtf8(s100::hp_system_class_name(hp_report.system_class)),
                                 QString::fromUtf8(s100::hp_operation_mode_name(hp_report.operation_mode))));
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("hp_card"));
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 5, 6, 5);
    sum_lay->setSpacing(3);
    auto add_line = [sum_lay](const QString& txt) {
      auto* l = new QLabel(txt);
      l->setWordWrap(true);
      QFont f = l->font();
      f.setPointSize(8);
      l->setFont(f);
      sum_lay->addWidget(l);
    };
    add_line(QStringLiteral("<b>Harmonised Portrayal Summary</b>"));
    add_line(QStringLiteral("Profile: %1").arg(QString::fromStdString(hp_profile.profile_name)));
    add_line(QStringLiteral("Products:%1 Vis:%2 Tokens:%3 Sig:%4")
                 .arg(hp_report.product_count)
                 .arg(hp_report.visible_product_count)
                 .arg(hp_report.shared_token_count)
                 .arg(hp_report.significant_feature_count));
    add_line(QStringLiteral("Display: %1x%2 mm | Err:%3 Wrn:%4")
                 .arg(hp_profile.display.width_mm, 0, 'f', 0)
                 .arg(hp_profile.display.height_mm, 0, 'f', 0)
                 .arg(hp_report.invalid_count)
                 .arg(hp_report.warning_count));
    hp_cards_layout->addWidget(sum_card);
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("hp_card"));
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 5, 6, 5);
    tbl_lay->setSpacing(4);
    auto* tbl_hdr = new QLabel(QStringLiteral("<b>Products &amp; Diagnostics</b>"));
    tbl_lay->addWidget(tbl_hdr);
    struct HpRow { QString kind; QString item; QString detail; QString st; };
    std::vector<HpRow> rows;
    for (const auto& prd : hp_profile.products) {
      rows.push_back({QStringLiteral("PRD"), QString::fromStdString(prd.product_id),
                      QStringLiteral("prio=%1 %2").arg(prd.screen_layer_priority)
                          .arg(QString::fromUtf8(s100::hp_symbol_source_name(prd.symbol_source))),
                      prd.visible ? QStringLiteral("VIS") : QStringLiteral("HID")});
    }
    for (const auto& sf : hp_profile.significant_features) {
      rows.push_back({QStringLiteral("SIG"), QString::fromStdString(sf.product_id),
                      QString::fromStdString(sf.feature_name),
                      (sf.enabled && !sf.obscured) ? QStringLiteral("OK") : QStringLiteral("ERR")});
    }
    for (const auto& d : hp_report.issues) {
      rows.push_back({QStringLiteral("DIAG"), QString::fromStdString(d.subject),
                      QString::fromStdString(d.code),
                      d.severity == s100::HpIssueSeverity::Invalid ? QStringLiteral("ERR") : QStringLiteral("WRN")});
    }
    const int total_rows = static_cast<int>(rows.size());
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Kind"), QStringLiteral("Item"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->horizontalHeader()->setFixedHeight(22);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->setColumnWidth(0, 36);
    tbl->setColumnWidth(1, 64);
    tbl->setColumnWidth(2, 146);
    tbl->setColumnWidth(3, 28);
    int rows_h = 0;
    for (int r = 0; r < total_rows; ++r) {
      const bool diag = rows[r].kind == QStringLiteral("DIAG");
      const int rh = diag ? 36 : 20;
      rows_h += rh;
      tbl->setRowHeight(r, rh);
      tbl->setItem(r, 0, new QTableWidgetItem(rows[r].kind));
      tbl->setItem(r, 1, new QTableWidgetItem(rows[r].item));
      tbl->setItem(r, 2, new QTableWidgetItem(rows[r].detail));
      tbl->setItem(r, 3, new QTableWidgetItem(rows[r].st));
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    tbl_lay->addWidget(tbl);
    hp_cards_layout->addWidget(tbl_card);
    hp_cards_layout->addStretch();
    style_hp_panel();
  };
  auto relayout_hp_split = [split, layer_list, hp_panel]() {
    if (!hp_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = hp_panel->maximumWidth() < 10000 ? hp_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(hp_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(hp_close, &QPushButton::clicked, hp_panel,
                   [hp_panel]() { hp_panel->setVisible(false); });
  auto* hp_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+H")), &win);
  QObject::connect(hp_shortcut, &QShortcut::activated, hp_panel,
                   [hp_panel, refresh_hp_panel, relayout_hp_split, split]() {
                     const bool show = !hp_panel->isVisible();
                     if (show) refresh_hp_panel();
                     hp_panel->setVisible(show);
                     if (show) {
                       relayout_hp_split();
                       QTimer::singleShot(0, split, relayout_hp_split);
                     }
                   });
  auto style_ga_panel = [&palette_name, ga_panel, ga_scroll, ga_container]() {
    const bool is_night = (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0);
    const bool is_dusk = (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0);
    const QString bg = is_night ? QStringLiteral("#12161c")
                                : (is_dusk ? QStringLiteral("#2c333d")
                                           : QStringLiteral("#f4f6f9"));
    const QString card_bg = is_night ? QStringLiteral("#1a2029")
                                     : (is_dusk ? QStringLiteral("#363f4b")
                                                : QStringLiteral("#ffffff"));
    const QString tbl_bg = is_night ? QStringLiteral("#161b22")
                                    : (is_dusk ? QStringLiteral("#313944")
                                               : QStringLiteral("#fbfcfe"));
    const QString hdr_bg = is_night ? QStringLiteral("#222a36")
                                    : (is_dusk ? QStringLiteral("#3e4856")
                                               : QStringLiteral("#e4e9f0"));
    const QString fg = is_night ? QStringLiteral("#d8e0ea")
                                : (is_dusk ? QStringLiteral("#e8edf3")
                                           : QStringLiteral("#1b2430"));
    const QString brd = is_night ? QStringLiteral("#2c3645")
                                 : (is_dusk ? QStringLiteral("#4b5666")
                                            : QStringLiteral("#c7d0dc"));
    const QString qss = QStringLiteral(
        "#ga_panel { background-color: %1; color: %5; }"
        "#ga_panel QLabel { color: %5; background: transparent; }"
        "#ga_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#ga_panel QScrollArea, #ga_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#ga_panel QFrame#ga_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#ga_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#ga_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, brd);
    ga_panel->setStyleSheet(qss);
    QPalette dpal = ga_panel->palette();
    dpal.setColor(QPalette::Window, QColor(bg));
    dpal.setColor(QPalette::Base, QColor(tbl_bg));
    dpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    dpal.setColor(QPalette::Button, QColor(hdr_bg));
    dpal.setColor(QPalette::WindowText, QColor(fg));
    dpal.setColor(QPalette::Text, QColor(fg));
    dpal.setColor(QPalette::ButtonText, QColor(fg));
    ga_panel->setPalette(dpal);
    ga_panel->setAutoFillBackground(true);
    ga_scroll->setPalette(dpal);
    ga_scroll->setAutoFillBackground(true);
    if (ga_scroll->viewport()) {
      ga_scroll->viewport()->setPalette(dpal);
      ga_scroll->viewport()->setAutoFillBackground(true);
    }
    ga_container->setPalette(dpal);
    ga_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) ga_panel->setStyle(fusion);
    for (QWidget* w : ga_panel->findChildren<QWidget*>()) {
      if (fusion) w->setStyle(fusion);
      w->setPalette(dpal);
    }
  };
  auto refresh_ga_panel = [&ga_suite, &ga_report, &ga_loaded, ga_summary, ga_cards_layout, style_ga_panel]() {
    if (!ga_loaded) {
      ga_suite = s100::builtin_s164_accuracy_suite();
      ga_report = s100::validate_geodetic_accuracy(ga_suite);
      ga_loaded = true;
    }
    while (QLayoutItem* it = ga_cards_layout->takeAt(0)) {
      if (QWidget* w = it->widget()) delete w;
      delete it;
    }
    const QString vstr = (ga_report.verdict == s100::GaVerdict::Valid)
                             ? QStringLiteral("VALID")
                             : (ga_report.verdict == s100::GaVerdict::Warning
                                    ? QStringLiteral("WARNING")
                                    : QStringLiteral("INVALID"));
    ga_summary->setText(QStringLiteral("Verdict: %1 | %2/%3 Passed")
                            .arg(vstr)
                            .arg(ga_report.passed_cases)
                            .arg(ga_report.total_cases));
    auto* sum_card = new QFrame;
    sum_card->setObjectName(QStringLiteral("ga_card"));
    auto* sum_lay = new QVBoxLayout(sum_card);
    sum_lay->setContentsMargins(6, 5, 6, 5);
    sum_lay->setSpacing(3);
    auto add_line = [sum_lay](const QString& txt) {
      auto* l = new QLabel(txt);
      l->setWordWrap(true);
      QFont f = l->font();
      f.setPointSize(8);
      l->setFont(f);
      sum_lay->addWidget(l);
    };
    add_line(QStringLiteral("<b>WGS-84 Geodetic &amp; Rhumb Summary</b>"));
    add_line(QStringLiteral("Suite: %1").arg(QString::fromStdString(ga_report.suite_name)));
    add_line(QStringLiteral("Cases:%1 Pass:%2 | Err:%3 Wrn:%4")
                 .arg(ga_report.total_cases)
                 .arg(ga_report.passed_cases)
                 .arg(ga_report.invalid_count)
                 .arg(ga_report.warning_count));
    ga_cards_layout->addWidget(sum_card);
    auto* tbl_card = new QFrame;
    tbl_card->setObjectName(QStringLiteral("ga_card"));
    auto* tbl_lay = new QVBoxLayout(tbl_card);
    tbl_lay->setContentsMargins(6, 5, 6, 5);
    tbl_lay->setSpacing(4);
    auto* tbl_hdr = new QLabel(QStringLiteral("<b>Evaluations &amp; Diagnostics</b>"));
    tbl_lay->addWidget(tbl_hdr);
    struct GaRow { QString kind; QString item; QString detail; QString st; };
    std::vector<GaRow> rows;
    for (const auto& ev : ga_report.evaluations) {
      const QString kshort = (ev.kind == s100::GaCaseKind::GeodesicInverse) ? QStringLiteral("GI")
                             : (ev.kind == s100::GaCaseKind::GeodesicDirect) ? QStringLiteral("GD")
                             : (ev.kind == s100::GaCaseKind::RhumbInverse) ? QStringLiteral("RI")
                                                                           : QStringLiteral("RD");
      const QString st = (ev.verdict == s100::GaVerdict::Valid) ? QStringLiteral("OK")
                         : (ev.verdict == s100::GaVerdict::Warning ? QStringLiteral("WRN") : QStringLiteral("ERR"));
      rows.push_back({kshort, QString::fromStdString(ev.case_id),
                      QStringLiteral("%1m err=%2m").arg(ev.computed_distance_m, 0, 'f', 1).arg(ev.distance_error_m, 0, 'f', 2),
                      st});
    }
    for (const auto& d : ga_report.issues) {
      rows.push_back({QStringLiteral("DIAG"), QString::fromStdString(d.subject),
                      QString::fromStdString(d.code),
                      d.severity == s100::GaIssueSeverity::Invalid ? QStringLiteral("ERR") : QStringLiteral("WRN")});
    }
    const int total_rows = static_cast<int>(rows.size());
    auto* tbl = new QTableWidget(total_rows, 4);
    tbl->setHorizontalHeaderLabels({QStringLiteral("Kind"), QStringLiteral("Case"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->horizontalHeader()->setFixedHeight(22);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->setColumnWidth(0, 34);
    tbl->setColumnWidth(1, 66);
    tbl->setColumnWidth(2, 146);
    tbl->setColumnWidth(3, 28);
    int rows_h = 0;
    for (int r = 0; r < total_rows; ++r) {
      const bool diag = rows[r].kind == QStringLiteral("DIAG");
      const int rh = diag ? 36 : 20;
      rows_h += rh;
      tbl->setRowHeight(r, rh);
      tbl->setItem(r, 0, new QTableWidgetItem(rows[r].kind));
      tbl->setItem(r, 1, new QTableWidgetItem(rows[r].item));
      tbl->setItem(r, 2, new QTableWidgetItem(rows[r].detail));
      tbl->setItem(r, 3, new QTableWidgetItem(rows[r].st));
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    tbl_lay->addWidget(tbl);
    ga_cards_layout->addWidget(tbl_card);
    ga_cards_layout->addStretch();
    style_ga_panel();
  };
  auto relayout_ga_split = [split, layer_list, ga_panel]() {
    if (!ga_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->width() > 0 ? layer_list->width() : 260;
    const int rw = ga_panel->maximumWidth() < 10000 ? ga_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
      const int g_idx = split->indexOf(ga_panel);
      if (g_idx >= 0 && g_idx < sizes.size()) sizes[g_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(ga_close, &QPushButton::clicked, ga_panel,
                   [ga_panel]() { ga_panel->setVisible(false); });
  auto* ga_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+E")), &win);
  QObject::connect(ga_shortcut, &QShortcut::activated, ga_panel,
                   [ga_panel, refresh_ga_panel, relayout_ga_split, split]() {
                     const bool show = !ga_panel->isVisible();
                     if (show) refresh_ga_panel();
                     ga_panel->setVisible(show);
                     if (show) {
                       relayout_ga_split();
                       QTimer::singleShot(0, split, relayout_ga_split);
                     }
                   });

  auto style_if_panel = [&palette_name, if_panel, if_scroll, if_container]() {
    QString bg = QStringLiteral("#f5f5f5");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6e6e6");
    QString fg = QStringLiteral("#111111");
    QString border = QStringLiteral("#cccccc");
    if (palette_name == QStringLiteral("Dusk")) {
      bg = QStringLiteral("#2d353e");
      card_bg = QStringLiteral("#37404a");
      tbl_bg = QStringLiteral("#313a44");
      hdr_bg = QStringLiteral("#424d59");
      fg = QStringLiteral("#d8dee6");
      border = QStringLiteral("#52606e");
    } else if (palette_name == QStringLiteral("Night")) {
      bg = QStringLiteral("#14191f");
      card_bg = QStringLiteral("#1b222a");
      tbl_bg = QStringLiteral("#181e25");
      hdr_bg = QStringLiteral("#232c36");
      fg = QStringLiteral("#c2cad4");
      border = QStringLiteral("#34414f");
    }
    const QString qss = QStringLiteral(
        "#if_panel { background-color: %1; color: %5; }"
        "#if_panel QLabel { color: %5; background: transparent; }"
        "#if_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#if_panel QScrollArea, #if_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#if_panel QFrame#if_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#if_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#if_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    if_panel->setStyleSheet(qss);
    QPalette dpal = if_panel->palette();
    dpal.setColor(QPalette::Window, QColor(bg));
    dpal.setColor(QPalette::Base, QColor(tbl_bg));
    dpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    dpal.setColor(QPalette::Button, QColor(card_bg));
    dpal.setColor(QPalette::WindowText, QColor(fg));
    dpal.setColor(QPalette::Text, QColor(fg));
    dpal.setColor(QPalette::ButtonText, QColor(fg));
    if_panel->setPalette(dpal);
    if_panel->setAutoFillBackground(true);
    if_scroll->setPalette(dpal);
    if_scroll->setAutoFillBackground(true);
    if (if_scroll->viewport()) {
      if_scroll->viewport()->setPalette(dpal);
      if_scroll->viewport()->setAutoFillBackground(true);
    }
    if_container->setPalette(dpal);
    if_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) if_panel->setStyle(fusion);
    for (QWidget* w : if_panel->findChildren<QWidget*>()) {
      w->setPalette(dpal);
      if (fusion) w->setStyle(fusion);
    }
  };
  auto refresh_if_panel = [&if_dataset, &if_report, &if_loaded, if_summary, if_cards_layout, style_if_panel]() {
    if (!if_loaded) {
      if_dataset = s100::builtin_s164_invalid_features_dataset();
      if_report = s100::evaluate_invalid_features(if_dataset);
      if_loaded = true;
    }
    while (QLayoutItem* item = if_cards_layout->takeAt(0)) {
      if (QWidget* w = item->widget()) w->deleteLater();
      delete item;
    }
    const QString vstr = QString::fromLatin1(s100::if_verdict_name(if_report.verdict)).toUpper();
    if_summary->setText(QStringLiteral("Verdict: %1 | Features:%2 | QUESMRK1:%3")
                            .arg(vstr)
                            .arg(if_report.total_features)
                            .arg(if_report.quesmrk1_fallback_count));

    auto* meta_card = new QFrame;
    meta_card->setObjectName(QStringLiteral("if_card"));
    auto* mc_l = new QVBoxLayout(meta_card);
    mc_l->setContentsMargins(6, 5, 6, 5);
    mc_l->setSpacing(2);
    auto* mc_h = new QLabel(QStringLiteral("S-164 §3.2 Fallback & Pick Summary"));
    mc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    mc_l->addWidget(mc_h);
    auto* mc_b = new QLabel(QStringLiteral("Dataset: %1\nUnrec:%2 Pick:%3 | Err:%4 Wrn:%5")
                                .arg(QString::fromStdString(if_report.dataset_name))
                                .arg(if_report.unrecognised_count)
                                .arg(if_report.selected_pick_count)
                                .arg(if_report.invalid_count)
                                .arg(if_report.warning_count));
    mc_b->setWordWrap(true);
    mc_b->setStyleSheet(QStringLiteral("font-size: 9px;"));
    mc_l->addWidget(mc_b);
    if_cards_layout->addWidget(meta_card);

    auto* det_card = new QFrame;
    det_card->setObjectName(QStringLiteral("if_card"));
    auto* dc_l = new QVBoxLayout(det_card);
    dc_l->setContentsMargins(6, 5, 6, 5);
    dc_l->setSpacing(3);
    auto* dc_h = new QLabel(QStringLiteral("Features & Diagnostics"));
    dc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    dc_l->addWidget(dc_h);

    const int max_feat_rows = std::min(static_cast<int>(if_report.evaluations.size()), 6);
    const int max_iss_rows = std::min(static_cast<int>(if_report.issues.size()), 4);
    auto* tbl = new QTableWidget(max_feat_rows + max_iss_rows, 4);
    tbl->setHorizontalHeaderLabels(
        {QStringLiteral("Kind"), QStringLiteral("Id"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    int row = 0;
    int rows_h = 0;
    for (int idx = 0; idx < max_feat_rows; ++idx) {
      const auto& ev = if_report.evaluations[idx];
      const QString fb = (ev.fallback_mode == s100::IfFallbackMode::Quesmrk1Only)
                             ? QStringLiteral("QUESMRK1")
                             : (ev.fallback_mode == s100::IfFallbackMode::BasePlusQuesmrk1
                                    ? QStringLiteral("Base+QMK1")
                                    : QStringLiteral("Normal"));
      const QString detail = QStringLiteral("%1 | U:%2 M:%3")
                                 .arg(fb)
                                 .arg(ev.unknown_attr_count)
                                 .arg(ev.missing_mandatory_count);
      const QString st = (ev.fallback_mode != s100::IfFallbackMode::Normal || ev.unknown_attr_count > 0)
                             ? QStringLiteral("WRN")
                             : QStringLiteral("OK");
      tbl->setItem(row, 0, new QTableWidgetItem(QString::fromLatin1(s100::if_geometry_type_name(ev.geometry_type)).left(2)));
      tbl->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(ev.feature_id)));
      tbl->setItem(row, 2, new QTableWidgetItem(detail));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 22);
      rows_h += 22;
      ++row;
    }
    for (int idx = 0; idx < max_iss_rows; ++idx) {
      const auto& iss = if_report.issues[idx];
      const QString st = (iss.severity == s100::IfIssueSeverity::Invalid)
                             ? QStringLiteral("ERR")
                             : QStringLiteral("WRN");
      tbl->setItem(row, 0, new QTableWidgetItem(QStringLiteral("DG")));
      tbl->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(iss.subject)));
      tbl->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(iss.code)));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 36);
      rows_h += 36;
      ++row;
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    dc_l->addWidget(tbl);
    if_cards_layout->addWidget(det_card);
    if_cards_layout->addStretch(1);
    style_if_panel();
  };
  auto relayout_if_split = [split, layer_list, if_panel]() {
    if (!if_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 260 : 0;
    const int rw = if_panel->maximumWidth() < 10000 ? if_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int f_idx = split->indexOf(if_panel);
      if (f_idx >= 0 && f_idx < sizes.size()) sizes[f_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(if_close, &QPushButton::clicked, if_panel,
                   [if_panel]() { if_panel->setVisible(false); });
  auto* if_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+Q")), &win);
  QObject::connect(if_shortcut, &QShortcut::activated, if_panel,
                   [if_panel, refresh_if_panel, relayout_if_split, split]() {
                     const bool show = !if_panel->isVisible();
                     if (show) refresh_if_panel();
                     if_panel->setVisible(show);
                     if (show) {
                       relayout_if_split();
                       QTimer::singleShot(0, split, relayout_if_split);
                     }
                   });

  auto style_ls_panel = [&palette_name, ls_panel, ls_scroll, ls_container]() {
    QString bg = QStringLiteral("#f5f5f5");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6e6e6");
    QString fg = QStringLiteral("#111111");
    QString border = QStringLiteral("#cccccc");
    if (palette_name == QStringLiteral("Dusk")) {
      bg = QStringLiteral("#2d353e");
      card_bg = QStringLiteral("#37404a");
      tbl_bg = QStringLiteral("#313a44");
      hdr_bg = QStringLiteral("#424d59");
      fg = QStringLiteral("#d8dee6");
      border = QStringLiteral("#52606e");
    } else if (palette_name == QStringLiteral("Night")) {
      bg = QStringLiteral("#14191f");
      card_bg = QStringLiteral("#1b222a");
      tbl_bg = QStringLiteral("#181e25");
      hdr_bg = QStringLiteral("#232c36");
      fg = QStringLiteral("#c2cad4");
      border = QStringLiteral("#34414f");
    }
    const QString qss = QStringLiteral(
        "#ls_panel { background-color: %1; color: %5; }"
        "#ls_panel QLabel { color: %5; background: transparent; }"
        "#ls_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#ls_panel QScrollArea, #ls_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#ls_panel QFrame#ls_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#ls_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#ls_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    ls_panel->setStyleSheet(qss);
    QPalette dpal = ls_panel->palette();
    dpal.setColor(QPalette::Window, QColor(bg));
    dpal.setColor(QPalette::Base, QColor(tbl_bg));
    dpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    dpal.setColor(QPalette::Button, QColor(card_bg));
    dpal.setColor(QPalette::WindowText, QColor(fg));
    dpal.setColor(QPalette::Text, QColor(fg));
    dpal.setColor(QPalette::ButtonText, QColor(fg));
    ls_panel->setPalette(dpal);
    ls_panel->setAutoFillBackground(true);
    ls_scroll->setPalette(dpal);
    ls_scroll->setAutoFillBackground(true);
    if (ls_scroll->viewport()) {
      ls_scroll->viewport()->setPalette(dpal);
      ls_scroll->viewport()->setAutoFillBackground(true);
    }
    ls_container->setPalette(dpal);
    ls_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) ls_panel->setStyle(fusion);
    for (QWidget* w : ls_panel->findChildren<QWidget*>()) {
      w->setPalette(dpal);
      if (fusion) w->setStyle(fusion);
    }
  };
  auto refresh_ls_panel = [&ls_scenario, &ls_report, &ls_loaded, ls_summary, ls_cards_layout, style_ls_panel]() {
    if (!ls_loaded) {
      ls_scenario = s100::builtin_s164_largest_scale_scenario(s100::LsEvalMode::RoutePlanning);
      ls_report = s100::evaluate_largest_scale_hazards(ls_scenario);
      ls_loaded = true;
    }
    while (QLayoutItem* item = ls_cards_layout->takeAt(0)) {
      if (QWidget* w = item->widget()) w->deleteLater();
      delete item;
    }
    const QString vstr = QString::fromLatin1(s100::ls_verdict_name(ls_report.verdict)).toUpper();
    ls_summary->setText(QStringLiteral("Verdict: %1 | Alerts:%2 | Override:%3")
                            .arg(vstr)
                            .arg(ls_report.alert_count)
                            .arg(ls_report.largest_scale_override_count));

    auto* meta_card = new QFrame;
    meta_card->setObjectName(QStringLiteral("ls_card"));
    auto* mc_l = new QVBoxLayout(meta_card);
    mc_l->setContentsMargins(6, 5, 6, 5);
    mc_l->setSpacing(2);
    auto* mc_h = new QLabel(QStringLiteral("Largest-Scale ENC Hazard Summary"));
    mc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    mc_l->addWidget(mc_h);
    auto* mc_b = new QLabel(QStringLiteral("Scenario: %1\nMode:%2 Cells:%3 Superseded:%4 | Err:%5 Wrn:%6")
                                .arg(QString::fromStdString(ls_report.scenario_name))
                                .arg(QString::fromLatin1(s100::ls_eval_mode_name(ls_report.mode)))
                                .arg(ls_report.cell_count)
                                .arg(ls_report.superseded_overview_hazard_count)
                                .arg(ls_report.invalid_count)
                                .arg(ls_report.warning_count));
    mc_b->setWordWrap(true);
    mc_b->setStyleSheet(QStringLiteral("font-size: 9px;"));
    mc_l->addWidget(mc_b);
    ls_cards_layout->addWidget(meta_card);

    auto* det_card = new QFrame;
    det_card->setObjectName(QStringLiteral("ls_card"));
    auto* dc_l = new QVBoxLayout(det_card);
    dc_l->setContentsMargins(6, 5, 6, 5);
    dc_l->setSpacing(3);
    auto* dc_h = new QLabel(QStringLiteral("Alerts & Diagnostics"));
    dc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    dc_l->addWidget(dc_h);

    const int max_al_rows = std::min(static_cast<int>(ls_report.alerts.size()), 6);
    const int max_iss_rows = std::min(static_cast<int>(ls_report.issues.size()), 4);
    auto* tbl = new QTableWidget(max_al_rows + max_iss_rows, 4);
    tbl->setHorizontalHeaderLabels(
        {QStringLiteral("Kind"), QStringLiteral("Id"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    tbl->setColumnWidth(1, 66);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    int row = 0;
    int rows_h = 0;
    for (int idx = 0; idx < max_al_rows; ++idx) {
      const auto& al = ls_report.alerts[idx];
      const QString dstr = al.has_depth ? QStringLiteral("%1m").arg(al.depth_m, 0, 'f', 1)
                                        : QStringLiteral("unk");
      const QString detail = QStringLiteral("1:%1 %2 %3")
                                 .arg(al.source_cell_scale)
                                 .arg(QString::fromStdString(al.feature_class))
                                 .arg(dstr);
      tbl->setItem(row, 0, new QTableWidgetItem(QStringLiteral("HZ")));
      tbl->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(al.hazard_id)));
      tbl->setItem(row, 2, new QTableWidgetItem(detail));
      tbl->setItem(row, 3, new QTableWidgetItem(al.overrides_display_cell ? QStringLiteral("OVR") : QStringLiteral("ALR")));
      tbl->setRowHeight(row, 32);
      rows_h += 32;
      ++row;
    }
    for (int idx = 0; idx < max_iss_rows; ++idx) {
      const auto& iss = ls_report.issues[idx];
      const QString st = (iss.severity == s100::LsIssueSeverity::Invalid)
                             ? QStringLiteral("ERR")
                             : QStringLiteral("WRN");
      tbl->setItem(row, 0, new QTableWidgetItem(QStringLiteral("DG")));
      tbl->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(iss.subject)));
      tbl->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(iss.code)));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 40);
      rows_h += 40;
      ++row;
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    dc_l->addWidget(tbl);
    ls_cards_layout->addWidget(det_card);
    ls_cards_layout->addStretch(1);
    style_ls_panel();
  };
  auto relayout_ls_split = [split, layer_list, ls_panel]() {
    if (!ls_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 260 : 0;
    const int rw = ls_panel->maximumWidth() < 10000 ? ls_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int l_idx = split->indexOf(ls_panel);
      if (l_idx >= 0 && l_idx < sizes.size()) sizes[l_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(ls_close, &QPushButton::clicked, ls_panel,
                   [ls_panel]() { ls_panel->setVisible(false); });
  auto* ls_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+L")), &win);
  QObject::connect(ls_shortcut, &QShortcut::activated, ls_panel,
                   [ls_panel, refresh_ls_panel, relayout_ls_split, split]() {
                     const bool show = !ls_panel->isVisible();
                     if (show) refresh_ls_panel();
                     ls_panel->setVisible(show);
                     if (show) {
                       relayout_ls_split();
                       QTimer::singleShot(0, split, relayout_ls_split);
                     }
                   });

  auto style_pl_panel = [&palette_name, pl_panel, pl_scroll, pl_container]() {
    QString bg = QStringLiteral("#f5f5f5");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6e6e6");
    QString fg = QStringLiteral("#111111");
    QString border = QStringLiteral("#cccccc");
    if (palette_name == QStringLiteral("Dusk")) {
      bg = QStringLiteral("#2d353e");
      card_bg = QStringLiteral("#37404a");
      tbl_bg = QStringLiteral("#313a44");
      hdr_bg = QStringLiteral("#424d59");
      fg = QStringLiteral("#d8dee6");
      border = QStringLiteral("#52606e");
    } else if (palette_name == QStringLiteral("Night")) {
      bg = QStringLiteral("#14191f");
      card_bg = QStringLiteral("#1b222a");
      tbl_bg = QStringLiteral("#181e25");
      hdr_bg = QStringLiteral("#232c36");
      fg = QStringLiteral("#c2cad4");
      border = QStringLiteral("#34414f");
    }
    const QString qss = QStringLiteral(
        "#pl_panel { background-color: %1; color: %5; }"
        "#pl_panel QLabel { color: %5; background: transparent; }"
        "#pl_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#pl_panel QScrollArea, #pl_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#pl_panel QFrame#pl_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#pl_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#pl_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    pl_panel->setStyleSheet(qss);
    QPalette dpal = pl_panel->palette();
    dpal.setColor(QPalette::Window, QColor(bg));
    dpal.setColor(QPalette::Base, QColor(tbl_bg));
    dpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    dpal.setColor(QPalette::Button, QColor(card_bg));
    dpal.setColor(QPalette::WindowText, QColor(fg));
    dpal.setColor(QPalette::Text, QColor(fg));
    dpal.setColor(QPalette::ButtonText, QColor(fg));
    pl_panel->setPalette(dpal);
    pl_panel->setAutoFillBackground(true);
    pl_scroll->setPalette(dpal);
    pl_scroll->setAutoFillBackground(true);
    if (pl_scroll->viewport()) {
      pl_scroll->viewport()->setPalette(dpal);
      pl_scroll->viewport()->setAutoFillBackground(true);
    }
    pl_container->setPalette(dpal);
    pl_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) pl_panel->setStyle(fusion);
    for (QWidget* w : pl_panel->findChildren<QWidget*>()) {
      w->setPalette(dpal);
      if (fusion) w->setStyle(fusion);
    }
  };
  auto refresh_pl_panel = [&pl_suite, &pl_report, &pl_loaded, pl_summary, pl_cards_layout, style_pl_panel]() {
    if (!pl_loaded) {
      pl_suite = s100::builtin_s164_polar_regions_suite();
      pl_report = s100::evaluate_polar_regions(pl_suite);
      pl_loaded = true;
    }
    while (QLayoutItem* item = pl_cards_layout->takeAt(0)) {
      if (QWidget* w = item->widget()) w->deleteLater();
      delete item;
    }
    const QString vstr = QString::fromLatin1(s100::pl_verdict_name(pl_report.verdict)).toUpper();
    pl_summary->setText(QStringLiteral("Verdict: %1 | Cases:%2 | Polar:%3")
                            .arg(vstr)
                            .arg(pl_report.total_cases)
                            .arg(pl_report.polar_capable_cases));

    auto* meta_card = new QFrame;
    meta_card->setObjectName(QStringLiteral("pl_card"));
    auto* mc_l = new QVBoxLayout(meta_card);
    mc_l->setContentsMargins(6, 5, 6, 5);
    mc_l->setSpacing(2);
    auto* mc_h = new QLabel(QStringLiteral("Polar Projection & 85° Gate Summary"));
    mc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    mc_l->addWidget(mc_h);
    auto* mc_b = new QLabel(QStringLiteral("Suite: %1\nSuppressed:%2 Overscale:%3 | Err:%4 Wrn:%5")
                                .arg(QString::fromStdString(pl_report.suite_name))
                                .arg(pl_report.suppressed_cases)
                                .arg(pl_report.overscale_cases)
                                .arg(pl_report.invalid_count)
                                .arg(pl_report.warning_count));
    mc_b->setWordWrap(true);
    mc_b->setStyleSheet(QStringLiteral("font-size: 9px;"));
    mc_l->addWidget(mc_b);
    pl_cards_layout->addWidget(meta_card);

    auto* det_card = new QFrame;
    det_card->setObjectName(QStringLiteral("pl_card"));
    auto* dc_l = new QVBoxLayout(det_card);
    dc_l->setContentsMargins(6, 5, 6, 5);
    dc_l->setSpacing(3);
    auto* dc_h = new QLabel(QStringLiteral("Viewports & Diagnostics"));
    dc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    dc_l->addWidget(dc_h);

    const int max_case_rows = std::min(static_cast<int>(pl_report.evaluations.size()), 6);
    const int max_iss_rows = std::min(static_cast<int>(pl_report.issues.size()), 4);
    auto* tbl = new QTableWidget(max_case_rows + max_iss_rows, 4);
    tbl->setHorizontalHeaderLabels(
        {QStringLiteral("Kind"), QStringLiteral("Id"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    tbl->setColumnWidth(1, 66);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    int row = 0;
    int rows_h = 0;
    for (int idx = 0; idx < max_case_rows; ++idx) {
      const auto& ev = pl_report.evaluations[idx];
      const QString pshort = (ev.projection == s100::PlProjection::Mercator)
                                 ? QStringLiteral("Merc")
                                 : (ev.projection == s100::PlProjection::PolarStereographicNorth
                                        ? QStringLiteral("PS-N")
                                        : QStringLiteral("PS-S"));
      const QString detail = QStringLiteral("%1 %2x conv=%3°")
                                 .arg(pshort)
                                 .arg(ev.overscale_factor, 0, 'f', 1)
                                 .arg(ev.meridian_convergence_deg, 0, 'f', 1);
      const QString st = (ev.verdict == s100::PlVerdict::Invalid)
                             ? QStringLiteral("ERR")
                             : (ev.verdict == s100::PlVerdict::Warning
                                    ? QStringLiteral("WRN")
                                    : QStringLiteral("OK"));
      tbl->setItem(row, 0, new QTableWidgetItem(QStringLiteral("PL")));
      tbl->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(ev.case_id)));
      tbl->setItem(row, 2, new QTableWidgetItem(detail));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 26);
      rows_h += 26;
      ++row;
    }
    for (int idx = 0; idx < max_iss_rows; ++idx) {
      const auto& iss = pl_report.issues[idx];
      const QString st = (iss.severity == s100::PlIssueSeverity::Invalid)
                             ? QStringLiteral("ERR")
                             : QStringLiteral("WRN");
      QString code_disp;
      for (size_t ci = 0; ci < iss.code.size(); ++ci) {
        const char ch = iss.code[ci];
        if (ci > 0 && ch >= 'A' && ch <= 'Z' &&
            iss.code[ci - 1] >= 'a' && iss.code[ci - 1] <= 'z') {
          code_disp.append(QLatin1Char(' '));
        }
        code_disp.append(QLatin1Char(ch));
      }
      tbl->setItem(row, 0, new QTableWidgetItem(QStringLiteral("DG")));
      tbl->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(iss.subject)));
      tbl->setItem(row, 2, new QTableWidgetItem(code_disp));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 36);
      rows_h += 36;
      ++row;
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    dc_l->addWidget(tbl);
    pl_cards_layout->addWidget(det_card);
    pl_cards_layout->addStretch(1);
    style_pl_panel();
  };
  auto relayout_pl_split = [split, layer_list, pl_panel]() {
    if (!pl_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 260 : 0;
    const int rw = pl_panel->maximumWidth() < 10000 ? pl_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int p_idx = split->indexOf(pl_panel);
      if (p_idx >= 0 && p_idx < sizes.size()) sizes[p_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(pl_close, &QPushButton::clicked, pl_panel,
                   [pl_panel]() { pl_panel->setVisible(false); });
  auto* pl_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+N")), &win);
  QObject::connect(pl_shortcut, &QShortcut::activated, pl_panel,
                   [pl_panel, refresh_pl_panel, relayout_pl_split, split]() {
                     const bool show = !pl_panel->isVisible();
                     if (show) refresh_pl_panel();
                     pl_panel->setVisible(show);
                     if (show) {
                       relayout_pl_split();
                       QTimer::singleShot(0, split, relayout_pl_split);
                     }
                   });

  auto style_sc_panel = [&palette_name, sc_panel, sc_scroll, sc_container]() {
    QString bg = QStringLiteral("#f5f5f5");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6e6e6");
    QString fg = QStringLiteral("#111111");
    QString border = QStringLiteral("#cccccc");
    if (palette_name == QStringLiteral("Dusk")) {
      bg = QStringLiteral("#2d353e");
      card_bg = QStringLiteral("#37404a");
      tbl_bg = QStringLiteral("#313a44");
      hdr_bg = QStringLiteral("#424d59");
      fg = QStringLiteral("#d8dee6");
      border = QStringLiteral("#52606e");
    } else if (palette_name == QStringLiteral("Night")) {
      bg = QStringLiteral("#14191f");
      card_bg = QStringLiteral("#1b222a");
      tbl_bg = QStringLiteral("#181e25");
      hdr_bg = QStringLiteral("#232c36");
      fg = QStringLiteral("#c2cad4");
      border = QStringLiteral("#34414f");
    }
    const QString qss = QStringLiteral(
        "#sc_panel { background-color: %1; color: %5; }"
        "#sc_panel QLabel { color: %5; background: transparent; }"
        "#sc_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#sc_panel QScrollArea, #sc_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#sc_panel QFrame#sc_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#sc_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#sc_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    sc_panel->setStyleSheet(qss);
    QPalette dpal = sc_panel->palette();
    dpal.setColor(QPalette::Window, QColor(bg));
    dpal.setColor(QPalette::Base, QColor(tbl_bg));
    dpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    dpal.setColor(QPalette::Button, QColor(card_bg));
    dpal.setColor(QPalette::WindowText, QColor(fg));
    dpal.setColor(QPalette::Text, QColor(fg));
    dpal.setColor(QPalette::ButtonText, QColor(fg));
    sc_panel->setPalette(dpal);
    sc_panel->setAutoFillBackground(true);
    sc_scroll->setPalette(dpal);
    sc_scroll->setAutoFillBackground(true);
    if (sc_scroll->viewport()) {
      sc_scroll->viewport()->setPalette(dpal);
      sc_scroll->viewport()->setAutoFillBackground(true);
    }
    sc_container->setPalette(dpal);
    sc_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) sc_panel->setStyle(fusion);
    for (QWidget* w : sc_panel->findChildren<QWidget*>()) {
      w->setPalette(dpal);
      if (fusion) w->setStyle(fusion);
    }
  };
  auto refresh_sc_panel = [&sc_scenario, &sc_report, &sc_loaded, sc_summary, sc_cards_layout, style_sc_panel]() {
    if (!sc_loaded) {
      sc_scenario = s100::builtin_s164_special_conditions_scenario(s100::ScEvalMode::RoutePlanning);
      sc_report = s100::evaluate_special_conditions(sc_scenario);
      sc_loaded = true;
    }
    while (QLayoutItem* item = sc_cards_layout->takeAt(0)) {
      if (QWidget* w = item->widget()) w->deleteLater();
      delete item;
    }
    const QString vstr = QString::fromLatin1(s100::sc_verdict_name(sc_report.verdict)).toUpper();
    sc_summary->setText(QStringLiteral("Verdict: %1 | Ind:%2 | Ovr:%3")
                            .arg(vstr)
                            .arg(sc_report.indication_count)
                            .arg(sc_report.largest_scale_override_count));

    auto* meta_card = new QFrame;
    meta_card->setObjectName(QStringLiteral("sc_card"));
    auto* mc_l = new QVBoxLayout(meta_card);
    mc_l->setContentsMargins(6, 5, 6, 5);
    mc_l->setSpacing(2);
    auto* mc_h = new QLabel(QStringLiteral("Special Conditions & Scale Summary"));
    mc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    mc_l->addWidget(mc_h);
    auto* mc_b = new QLabel(QStringLiteral("Mode: %1 | Cells:%2 Areas:%3\nSuppr:%4 Superseded:%5 | Err:%6 Wrn:%7")
                                .arg(QString::fromLatin1(s100::sc_eval_mode_name(sc_report.mode)))
                                .arg(sc_report.cell_count)
                                .arg(sc_report.area_count)
                                .arg(sc_report.suppressed_by_filter_count)
                                .arg(sc_report.superseded_overview_area_count)
                                .arg(sc_report.invalid_count)
                                .arg(sc_report.warning_count));
    mc_b->setWordWrap(true);
    mc_b->setStyleSheet(QStringLiteral("font-size: 9px;"));
    mc_l->addWidget(mc_b);
    sc_cards_layout->addWidget(meta_card);

    auto* det_card = new QFrame;
    det_card->setObjectName(QStringLiteral("sc_card"));
    auto* dc_l = new QVBoxLayout(det_card);
    dc_l->setContentsMargins(6, 5, 6, 5);
    dc_l->setSpacing(3);
    auto* dc_h = new QLabel(QStringLiteral("Indications & Diagnostics"));
    dc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    dc_l->addWidget(dc_h);

    auto split_camel = [](const std::string& raw) -> QString {
      QString out;
      for (size_t ci = 0; ci < raw.size(); ++ci) {
        const char ch = raw[ci];
        if (ci > 0 && ch >= 'A' && ch <= 'Z' &&
            raw[ci - 1] >= 'a' && raw[ci - 1] <= 'z') {
          out.append(QLatin1Char(' '));
        }
        out.append(QLatin1Char(ch));
      }
      return out;
    };

    const int max_ind_rows = std::min(static_cast<int>(sc_report.indications.size()), 5);
    const int max_iss_rows = std::min(static_cast<int>(sc_report.issues.size()), 4);
    auto* tbl = new QTableWidget(max_ind_rows + max_iss_rows, 4);
    tbl->setHorizontalHeaderLabels(
        {QStringLiteral("Kind"), QStringLiteral("Id"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->setTextElideMode(Qt::ElideNone);
    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    tbl->setColumnWidth(1, 88);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    int row = 0;
    int rows_h = 0;
    for (int idx = 0; idx < max_ind_rows; ++idx) {
      const auto& ind = sc_report.indications[idx];
      const QString detail = QStringLiteral("%1 (%2 NM)")
                                 .arg(split_camel(s100::sc_area_category_name(ind.category)))
                                 .arg(ind.distance_nm, 0, 'f', 2);
      const QString st = ind.overrides_display_cell ? QStringLiteral("OVR") : QStringLiteral("OK");
      tbl->setItem(row, 0, new QTableWidgetItem(QStringLiteral("SC")));
      tbl->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(ind.area_id)));
      tbl->setItem(row, 2, new QTableWidgetItem(detail));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 34);
      rows_h += 34;
      ++row;
    }
    for (int idx = 0; idx < max_iss_rows; ++idx) {
      const auto& iss = sc_report.issues[idx];
      const QString st = (iss.severity == s100::ScIssueSeverity::Invalid)
                             ? QStringLiteral("ERR")
                             : QStringLiteral("WRN");
      tbl->setItem(row, 0, new QTableWidgetItem(QStringLiteral("DG")));
      tbl->setItem(row, 1, new QTableWidgetItem(split_camel(iss.subject)));
      tbl->setItem(row, 2, new QTableWidgetItem(split_camel(iss.code)));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 42);
      rows_h += 42;
      ++row;
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    dc_l->addWidget(tbl);
    sc_cards_layout->addWidget(det_card);
    sc_cards_layout->addStretch(1);
    style_sc_panel();
  };
  auto relayout_sc_split = [split, layer_list, sc_panel]() {
    if (!sc_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 260 : 0;
    const int rw = sc_panel->maximumWidth() < 10000 ? sc_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int p_idx = split->indexOf(sc_panel);
      if (p_idx >= 0 && p_idx < sizes.size()) sizes[p_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(sc_close, &QPushButton::clicked, sc_panel,
                   [sc_panel]() { sc_panel->setVisible(false); });
  auto* sc_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+Z")), &win);
  QObject::connect(sc_shortcut, &QShortcut::activated, sc_panel,
                   [sc_panel, refresh_sc_panel, relayout_sc_split, split]() {
                     const bool show = !sc_panel->isVisible();
                     if (show) refresh_sc_panel();
                     sc_panel->setVisible(show);
                     if (show) {
                       relayout_sc_split();
                       QTimer::singleShot(0, split, relayout_sc_split);
                     }
                   });

  auto style_scd_panel = [&palette_name, scd_panel, scd_scroll, scd_container]() {
    QString bg = QStringLiteral("#f5f5f5");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6e6e6");
    QString fg = QStringLiteral("#111111");
    QString border = QStringLiteral("#cccccc");
    if (palette_name == QStringLiteral("Dusk")) {
      bg = QStringLiteral("#2d353e");
      card_bg = QStringLiteral("#37404a");
      tbl_bg = QStringLiteral("#313a44");
      hdr_bg = QStringLiteral("#424d59");
      fg = QStringLiteral("#d8dee6");
      border = QStringLiteral("#52606e");
    } else if (palette_name == QStringLiteral("Night")) {
      bg = QStringLiteral("#14191f");
      card_bg = QStringLiteral("#1b222a");
      tbl_bg = QStringLiteral("#181e25");
      hdr_bg = QStringLiteral("#232c36");
      fg = QStringLiteral("#c2cad4");
      border = QStringLiteral("#34414f");
    }
    const QString qss = QStringLiteral(
        "#scd_panel { background-color: %1; color: %5; }"
        "#scd_panel QLabel { color: %5; background: transparent; }"
        "#scd_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#scd_panel QScrollArea, #scd_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#scd_panel QFrame#scd_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#scd_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#scd_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    scd_panel->setStyleSheet(qss);
    QPalette dpal = scd_panel->palette();
    dpal.setColor(QPalette::Window, QColor(bg));
    dpal.setColor(QPalette::Base, QColor(tbl_bg));
    dpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    dpal.setColor(QPalette::Button, QColor(card_bg));
    dpal.setColor(QPalette::WindowText, QColor(fg));
    dpal.setColor(QPalette::Text, QColor(fg));
    dpal.setColor(QPalette::ButtonText, QColor(fg));
    scd_panel->setPalette(dpal);
    scd_panel->setAutoFillBackground(true);
    scd_scroll->setPalette(dpal);
    scd_scroll->setAutoFillBackground(true);
    if (scd_scroll->viewport()) {
      scd_scroll->viewport()->setPalette(dpal);
      scd_scroll->viewport()->setAutoFillBackground(true);
    }
    scd_container->setPalette(dpal);
    scd_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) scd_panel->setStyle(fusion);
    for (QWidget* w : scd_panel->findChildren<QWidget*>()) {
      w->setPalette(dpal);
      if (fusion) w->setStyle(fusion);
    }
  };
  auto refresh_scd_panel = [&scd_scenario, &scd_report, &scd_loaded, scd_summary, scd_cards_layout, style_scd_panel]() {
    if (!scd_loaded) {
      scd_scenario = s100::builtin_s164_safety_contour_scenario(s100::ScdEvalMode::RoutePlanning);
      scd_report = s100::evaluate_safety_contour_detection(scd_scenario);
      scd_loaded = true;
    }
    while (QLayoutItem* item = scd_cards_layout->takeAt(0)) {
      if (QWidget* w = item->widget()) w->deleteLater();
      delete item;
    }
    const QString vstr = QString::fromLatin1(s100::scd_verdict_name(scd_report.verdict)).toUpper();
    scd_summary->setText(QStringLiteral("Verdict: %1 | Notif:%2 | Cross:%3")
                             .arg(vstr)
                             .arg(scd_report.notification_count)
                             .arg(scd_report.crossing_count));

    auto* meta_card = new QFrame;
    meta_card->setObjectName(QStringLiteral("scd_card"));
    auto* mc_l = new QVBoxLayout(meta_card);
    mc_l->setContentsMargins(6, 5, 6, 5);
    mc_l->setSpacing(2);
    auto* mc_h = new QLabel(QStringLiteral("Safety Contour & Scale Summary"));
    mc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    mc_l->addWidget(mc_h);
    auto* mc_b = new QLabel(QStringLiteral("Mode: %1 | Selected: %2 m\nOvr:%3 Superseded:%4 | Err:%5 Wrn:%6")
                                .arg(QString::fromLatin1(s100::scd_eval_mode_name(scd_report.mode)))
                                .arg(scd_report.selected_safety_contour_m, 0, 'f', 1)
                                .arg(scd_report.largest_scale_override_count)
                                .arg(scd_report.superseded_overview_contour_count)
                                .arg(scd_report.invalid_count)
                                .arg(scd_report.warning_count));
    mc_b->setWordWrap(true);
    mc_b->setStyleSheet(QStringLiteral("font-size: 9px;"));
    mc_l->addWidget(mc_b);
    scd_cards_layout->addWidget(meta_card);

    auto* det_card = new QFrame;
    det_card->setObjectName(QStringLiteral("scd_card"));
    auto* dc_l = new QVBoxLayout(det_card);
    dc_l->setContentsMargins(6, 5, 6, 5);
    dc_l->setSpacing(3);
    auto* dc_h = new QLabel(QStringLiteral("Notifications & Diagnostics"));
    dc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    dc_l->addWidget(dc_h);

    auto split_camel = [](const std::string& raw) -> QString {
      QString out;
      for (size_t ci = 0; ci < raw.size(); ++ci) {
        const char ch = raw[ci];
        if (ci > 0 && ch >= 'A' && ch <= 'Z' &&
            raw[ci - 1] >= 'a' && raw[ci - 1] <= 'z') {
          out.append(QLatin1Char(' '));
        }
        out.append(QLatin1Char(ch));
      }
      return out;
    };

    const int max_n_rows = std::min(static_cast<int>(scd_report.notifications.size()), 5);
    const int max_iss_rows = std::min(static_cast<int>(scd_report.issues.size()), 4);
    auto* tbl = new QTableWidget(max_n_rows + max_iss_rows, 4);
    tbl->setHorizontalHeaderLabels(
        {QStringLiteral("Kind"), QStringLiteral("Id"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->setTextElideMode(Qt::ElideNone);
    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    tbl->setColumnWidth(1, 88);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    int row = 0;
    int rows_h = 0;
    for (int idx = 0; idx < max_n_rows; ++idx) {
      const auto& n = scd_report.notifications[idx];
      const QString kshort = (n.kind == s100::ScdNotificationKind::Alarm)
                                 ? QStringLiteral("ALM")
                                 : QStringLiteral("IND");
      const QString detail = QStringLiteral("eff %1m %2 (%3 NM)")
                                 .arg(n.effective_contour_m, 0, 'f', 1)
                                 .arg(n.crossed ? QStringLiteral("cross") : QStringLiteral("near"))
                                 .arg(n.distance_nm, 0, 'f', 2);
      const QString st = n.overrides_display_cell ? QStringLiteral("OVR") : QStringLiteral("OK");
      tbl->setItem(row, 0, new QTableWidgetItem(kshort));
      tbl->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(n.contour_id)));
      tbl->setItem(row, 2, new QTableWidgetItem(detail));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 32);
      rows_h += 32;
      ++row;
    }
    for (int idx = 0; idx < max_iss_rows; ++idx) {
      const auto& iss = scd_report.issues[idx];
      const QString st = (iss.severity == s100::ScdIssueSeverity::Invalid)
                             ? QStringLiteral("ERR")
                             : QStringLiteral("WRN");
      tbl->setItem(row, 0, new QTableWidgetItem(QStringLiteral("DG")));
      tbl->setItem(row, 1, new QTableWidgetItem(split_camel(iss.subject)));
      tbl->setItem(row, 2, new QTableWidgetItem(split_camel(iss.code)));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 42);
      rows_h += 42;
      ++row;
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    dc_l->addWidget(tbl);
    scd_cards_layout->addWidget(det_card);
    scd_cards_layout->addStretch(1);
    style_scd_panel();
  };
  auto relayout_scd_split = [split, layer_list, scd_panel]() {
    if (!scd_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 260 : 0;
    const int rw = scd_panel->maximumWidth() < 10000 ? scd_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int p_idx = split->indexOf(scd_panel);
      if (p_idx >= 0 && p_idx < sizes.size()) sizes[p_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(scd_close, &QPushButton::clicked, scd_panel,
                   [scd_panel]() { scd_panel->setVisible(false); });
  auto* scd_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+T")), &win);
  QObject::connect(scd_shortcut, &QShortcut::activated, scd_panel,
                   [scd_panel, refresh_scd_panel, relayout_scd_split, split]() {
                     const bool show = !scd_panel->isVisible();
                     if (show) refresh_scd_panel();
                     scd_panel->setVisible(show);
                     if (show) {
                       relayout_scd_split();
                       QTimer::singleShot(0, split, relayout_scd_split);
                     }
                   });

  auto style_dft_panel = [&palette_name, dft_panel, dft_scroll, dft_container]() {
    QString bg = QStringLiteral("#f5f5f5");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6e6e6");
    QString fg = QStringLiteral("#111111");
    QString border = QStringLiteral("#cccccc");
    if (palette_name == QStringLiteral("Dusk")) {
      bg = QStringLiteral("#2d353e");
      card_bg = QStringLiteral("#37404a");
      tbl_bg = QStringLiteral("#313a44");
      hdr_bg = QStringLiteral("#424d59");
      fg = QStringLiteral("#d8dee6");
      border = QStringLiteral("#52606e");
    } else if (palette_name == QStringLiteral("Night")) {
      bg = QStringLiteral("#14191f");
      card_bg = QStringLiteral("#1b222a");
      tbl_bg = QStringLiteral("#181e25");
      hdr_bg = QStringLiteral("#232c36");
      fg = QStringLiteral("#c2cad4");
      border = QStringLiteral("#34414f");
    }
    const QString qss = QStringLiteral(
        "#dft_panel { background-color: %1; color: %5; }"
        "#dft_panel QLabel { color: %5; background: transparent; }"
        "#dft_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#dft_panel QScrollArea, #dft_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#dft_panel QFrame#dft_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#dft_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#dft_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    dft_panel->setStyleSheet(qss);
    QPalette dpal = dft_panel->palette();
    dpal.setColor(QPalette::Window, QColor(bg));
    dpal.setColor(QPalette::Base, QColor(tbl_bg));
    dpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    dpal.setColor(QPalette::Button, QColor(card_bg));
    dpal.setColor(QPalette::WindowText, QColor(fg));
    dpal.setColor(QPalette::Text, QColor(fg));
    dpal.setColor(QPalette::ButtonText, QColor(fg));
    dft_panel->setPalette(dpal);
    dft_panel->setAutoFillBackground(true);
    dft_scroll->setPalette(dpal);
    dft_scroll->setAutoFillBackground(true);
    if (dft_scroll->viewport()) {
      dft_scroll->viewport()->setPalette(dpal);
      dft_scroll->viewport()->setAutoFillBackground(true);
    }
    dft_container->setPalette(dpal);
    dft_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) dft_panel->setStyle(fusion);
    for (QWidget* w : dft_panel->findChildren<QWidget*>()) {
      w->setPalette(dpal);
      if (fusion) w->setStyle(fusion);
    }
  };
  auto refresh_dft_panel = [&dft_scenario, &dft_report, &dft_loaded, dft_summary, dft_cards_layout, style_dft_panel]() {
    if (!dft_loaded) {
      dft_scenario = s100::builtin_s164_dual_fuel_scenario();
      dft_report = s100::evaluate_dual_fuel_testing(dft_scenario);
      dft_loaded = true;
    }
    while (QLayoutItem* item = dft_cards_layout->takeAt(0)) {
      if (QWidget* w = item->widget()) w->deleteLater();
      delete item;
    }
    const QString vstr = QString::fromLatin1(s100::dft_verdict_name(dft_report.verdict)).toUpper();
    dft_summary->setText(QStringLiteral("Verdict: %1 | S101:%2 S57:%3 | Upd:%4")
                             .arg(vstr)
                             .arg(dft_report.active_s101_count)
                             .arg(dft_report.active_s57_count)
                             .arg(dft_report.updates_applied_count));

    auto* meta_card = new QFrame;
    meta_card->setObjectName(QStringLiteral("dft_card"));
    auto* mc_l = new QVBoxLayout(meta_card);
    mc_l->setContentsMargins(6, 5, 6, 5);
    mc_l->setSpacing(2);
    auto* mc_h = new QLabel(QStringLiteral("Dual-Fuel Ingestion & Seam Summary"));
    mc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    mc_l->addWidget(mc_h);
    auto* mc_b = new QLabel(QStringLiteral("Superseded S57:%1 | Alerts S101:%2 S57:%3\nSuppr:%4 Seam:%5 | Err:%6 Wrn:%7")
                                .arg(dft_report.superseded_s57_count)
                                .arg(dft_report.s101_alert_count)
                                .arg(dft_report.s57_alert_count)
                                .arg(dft_report.suppressed_s57_alert_count)
                                .arg(dft_report.seam_transition_count)
                                .arg(dft_report.invalid_count)
                                .arg(dft_report.warning_count));
    mc_b->setWordWrap(true);
    mc_b->setStyleSheet(QStringLiteral("font-size: 9px;"));
    mc_l->addWidget(mc_b);
    dft_cards_layout->addWidget(meta_card);

    auto* det_card = new QFrame;
    det_card->setObjectName(QStringLiteral("dft_card"));
    auto* dc_l = new QVBoxLayout(det_card);
    dc_l->setContentsMargins(6, 5, 6, 5);
    dc_l->setSpacing(3);
    auto* dc_h = new QLabel(QStringLiteral("Alerts & Diagnostics"));
    dc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    dc_l->addWidget(dc_h);

    auto split_camel = [](const std::string& raw) -> QString {
      QString out;
      for (size_t ci = 0; ci < raw.size(); ++ci) {
        const char ch = raw[ci];
        if (ci > 0 && ch >= 'A' && ch <= 'Z' &&
            raw[ci - 1] >= 'a' && raw[ci - 1] <= 'z') {
          out.append(QLatin1Char(' '));
        }
        out.append(QLatin1Char(ch));
      }
      return out;
    };

    const int max_a_rows = std::min(static_cast<int>(dft_report.alerts.size()), 4);
    const int max_iss_rows = std::min(static_cast<int>(dft_report.issues.size()), 4);
    auto* tbl = new QTableWidget(max_a_rows + max_iss_rows, 4);
    tbl->setHorizontalHeaderLabels(
        {QStringLiteral("Fmt"), QStringLiteral("Id"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->setTextElideMode(Qt::ElideNone);
    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    tbl->setColumnWidth(1, 88);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    int row = 0;
    int rows_h = 0;
    for (int idx = 0; idx < max_a_rows; ++idx) {
      const auto& a = dft_report.alerts[idx];
      const QString fshort = (a.source_format == s100::DftEncFormat::S101)
                                 ? QStringLiteral("S101")
                                 : QStringLiteral("S57");
      const QString detail = QStringLiteral("%1 (%2 NM)")
                                 .arg(split_camel(s100::dft_alert_category_name(a.category)))
                                 .arg(a.distance_nm, 0, 'f', 2);
      tbl->setItem(row, 0, new QTableWidgetItem(fshort));
      tbl->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(a.feature_id)));
      tbl->setItem(row, 2, new QTableWidgetItem(detail));
      tbl->setItem(row, 3, new QTableWidgetItem(QStringLiteral("ALT")));
      tbl->setRowHeight(row, 34);
      rows_h += 34;
      ++row;
    }
    for (int idx = 0; idx < max_iss_rows; ++idx) {
      const auto& iss = dft_report.issues[idx];
      const QString st = (iss.severity == s100::DftIssueSeverity::Invalid)
                             ? QStringLiteral("ERR")
                             : QStringLiteral("WRN");
      tbl->setItem(row, 0, new QTableWidgetItem(QStringLiteral("DG")));
      tbl->setItem(row, 1, new QTableWidgetItem(split_camel(iss.subject)));
      tbl->setItem(row, 2, new QTableWidgetItem(split_camel(iss.code)));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 42);
      rows_h += 42;
      ++row;
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    dc_l->addWidget(tbl);
    dft_cards_layout->addWidget(det_card);
    dft_cards_layout->addStretch(1);
    style_dft_panel();
  };
  auto relayout_dft_split = [split, layer_list, dft_panel]() {
    if (!dft_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 260 : 0;
    const int rw = dft_panel->maximumWidth() < 10000 ? dft_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int p_idx = split->indexOf(dft_panel);
      if (p_idx >= 0 && p_idx < sizes.size()) sizes[p_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(dft_close, &QPushButton::clicked, dft_panel,
                   [dft_panel]() { dft_panel->setVisible(false); });
  auto* dft_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+U")), &win);
  QObject::connect(dft_shortcut, &QShortcut::activated, dft_panel,
                   [dft_panel, refresh_dft_panel, relayout_dft_split, split]() {
                     const bool show = !dft_panel->isVisible();
                     if (show) refresh_dft_panel();
                     dft_panel->setVisible(show);
                     if (show) {
                       relayout_dft_split();
                       QTimer::singleShot(0, split, relayout_dft_split);
                     }
                   });

  auto style_scw_panel = [&palette_name, scw_panel, scw_scroll, scw_container]() {
    QString bg = QStringLiteral("#f5f5f5");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6e6e6");
    QString fg = QStringLiteral("#111111");
    QString border = QStringLiteral("#cccccc");
    if (palette_name == QStringLiteral("Dusk")) {
      bg = QStringLiteral("#2d353e");
      card_bg = QStringLiteral("#37404a");
      tbl_bg = QStringLiteral("#313a44");
      hdr_bg = QStringLiteral("#424d59");
      fg = QStringLiteral("#d8dee6");
      border = QStringLiteral("#52606e");
    } else if (palette_name == QStringLiteral("Night")) {
      bg = QStringLiteral("#14191f");
      card_bg = QStringLiteral("#1b222a");
      tbl_bg = QStringLiteral("#181e25");
      hdr_bg = QStringLiteral("#232c36");
      fg = QStringLiteral("#c2cad4");
      border = QStringLiteral("#34414f");
    }
    const QString qss = QStringLiteral(
        "#scw_panel { background-color: %1; color: %5; }"
        "#scw_panel QLabel { color: %5; background: transparent; }"
        "#scw_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#scw_panel QScrollArea, #scw_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#scw_panel QFrame#scw_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#scw_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#scw_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    scw_panel->setStyleSheet(qss);
    QPalette spal = scw_panel->palette();
    spal.setColor(QPalette::Window, QColor(bg));
    spal.setColor(QPalette::Base, QColor(tbl_bg));
    spal.setColor(QPalette::AlternateBase, QColor(card_bg));
    spal.setColor(QPalette::Button, QColor(card_bg));
    spal.setColor(QPalette::WindowText, QColor(fg));
    spal.setColor(QPalette::Text, QColor(fg));
    spal.setColor(QPalette::ButtonText, QColor(fg));
    scw_panel->setPalette(spal);
    scw_panel->setAutoFillBackground(true);
    scw_scroll->setPalette(spal);
    scw_scroll->setAutoFillBackground(true);
    if (scw_scroll->viewport()) {
      scw_scroll->viewport()->setPalette(spal);
      scw_scroll->viewport()->setAutoFillBackground(true);
    }
    scw_container->setPalette(spal);
    scw_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) scw_panel->setStyle(fusion);
    for (QWidget* w : scw_panel->findChildren<QWidget*>()) {
      w->setPalette(spal);
      if (fusion) w->setStyle(fusion);
    }
  };
  auto refresh_scw_panel = [&scw_scenario, &scw_report, &scw_loaded, scw_summary, scw_cards_layout, style_scw_panel]() {
    if (!scw_loaded) {
      scw_scenario = s100::builtin_s164_safety_contour_wla_scenario();
      scw_report = s100::evaluate_safety_contour_wla(scw_scenario);
      scw_loaded = true;
    }
    while (QLayoutItem* item = scw_cards_layout->takeAt(0)) {
      if (QWidget* w = item->widget()) w->deleteLater();
      delete item;
    }
    const QString vstr = QString::fromLatin1(s100::scw_verdict_name(scw_report.verdict)).toUpper();
    scw_summary->setText(QStringLiteral("Verdict: %1 | SC:%2 m | WLA:%3")
                             .arg(vstr)
                             .arg(scw_report.user_safety_contour_m, 0, 'f', 1)
                             .arg(scw_report.wla_enabled ? QStringLiteral("on") : QStringLiteral("off")));

    auto* meta_card = new QFrame;
    meta_card->setObjectName(QStringLiteral("scw_card"));
    auto* mc_l = new QVBoxLayout(meta_card);
    mc_l->setContentsMargins(6, 5, 6, 5);
    mc_l->setSpacing(2);
    auto* mc_h = new QLabel(QStringLiteral("WLA Coverage & Crossing Summary"));
    mc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    mc_l->addWidget(mc_h);
    auto* mc_b = new QLabel(QStringLiteral("Date:%1 | Zones:%2 Active:%3\nFallback:%4 NegWL:%5 | Alerts:%6\nErr:%7 Wrn:%8")
                                .arg(QString::fromStdString(scw_report.system_date))
                                .arg(scw_report.zone_count)
                                .arg(scw_report.active_wla_zone_count)
                                .arg(scw_report.fallback_zone_count)
                                .arg(scw_report.negative_wl_zone_count)
                                .arg(scw_report.alert_count)
                                .arg(scw_report.invalid_count)
                                .arg(scw_report.warning_count));
    mc_b->setWordWrap(true);
    mc_b->setStyleSheet(QStringLiteral("font-size: 9px;"));
    mc_l->addWidget(mc_b);
    scw_cards_layout->addWidget(meta_card);

    auto* det_card = new QFrame;
    det_card->setObjectName(QStringLiteral("scw_card"));
    auto* dc_l = new QVBoxLayout(det_card);
    dc_l->setContentsMargins(6, 5, 6, 5);
    dc_l->setSpacing(3);
    auto* dc_h = new QLabel(QStringLiteral("Zones, Alerts & Diagnostics"));
    dc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    dc_l->addWidget(dc_h);

    auto split_camel = [](const std::string& raw) -> QString {
      QString out;
      for (size_t ci = 0; ci < raw.size(); ++ci) {
        const char ch = raw[ci];
        if (ci > 0 && ch >= 'A' && ch <= 'Z' &&
            raw[ci - 1] >= 'a' && raw[ci - 1] <= 'z') {
          out.append(QLatin1Char(' '));
        }
        out.append(QLatin1Char(ch));
      }
      out.replace(QLatin1Char('_'), QLatin1Char(' '));
      return out;
    };
    auto regime_short = [](s100::ScwCoverageRegime r) -> QString {
      switch (r) {
        case s100::ScwCoverageRegime::S101Only:
          return QStringLiteral("S101");
        case s100::ScwCoverageRegime::S101PlusS102Only:
          return QStringLiteral("S102");
        case s100::ScwCoverageRegime::S101PlusS102PlusS104:
          return QStringLiteral("S104");
      }
      return QStringLiteral("S101");
    };

    const int max_z_rows = std::min(static_cast<int>(scw_report.zone_evaluations.size()), 3);
    const int max_a_rows = std::min(static_cast<int>(scw_report.alerts.size()), 3);
    const int max_iss_rows = std::min(static_cast<int>(scw_report.issues.size()), 3);
    auto* tbl = new QTableWidget(max_z_rows + max_a_rows + max_iss_rows, 4);
    tbl->setHorizontalHeaderLabels(
        {QStringLiteral("Reg"), QStringLiteral("Id"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->setTextElideMode(Qt::ElideNone);
    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    tbl->setColumnWidth(1, 88);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    int row = 0;
    int rows_h = 0;
    for (int idx = 0; idx < max_z_rows; ++idx) {
      const auto& z = scw_report.zone_evaluations[idx];
      const QString detail = QStringLiteral("%1 m%2")
                                 .arg(z.effective_threshold_m, 0, 'f', 1)
                                 .arg(z.wla_applied ? QStringLiteral(" WLA") : QStringLiteral(" no WLA"));
      tbl->setItem(row, 0, new QTableWidgetItem(regime_short(z.effective_regime)));
      tbl->setItem(row, 1, new QTableWidgetItem(split_camel(z.zone_id)));
      tbl->setItem(row, 2, new QTableWidgetItem(detail));
      tbl->setItem(row, 3, new QTableWidgetItem(z.wla_applied ? QStringLiteral("WLA") : QStringLiteral("FB")));
      tbl->setRowHeight(row, 36);
      rows_h += 36;
      ++row;
    }
    for (int idx = 0; idx < max_a_rows; ++idx) {
      const auto& a = scw_report.alerts[idx];
      const QString detail = QStringLiteral("%1 / %2 m")
                                 .arg(a.effective_depth_m, 0, 'f', 1)
                                 .arg(a.effective_threshold_m, 0, 'f', 1);
      tbl->setItem(row, 0, new QTableWidgetItem(regime_short(a.effective_regime)));
      tbl->setItem(row, 1, new QTableWidgetItem(split_camel(a.sample_id)));
      tbl->setItem(row, 2, new QTableWidgetItem(detail));
      tbl->setItem(row, 3, new QTableWidgetItem(QStringLiteral("ALT")));
      tbl->setRowHeight(row, 36);
      rows_h += 36;
      ++row;
    }
    for (int idx = 0; idx < max_iss_rows; ++idx) {
      const auto& iss = scw_report.issues[idx];
      const QString st = (iss.severity == s100::ScwIssueSeverity::Invalid)
                             ? QStringLiteral("ERR")
                             : QStringLiteral("WRN");
      tbl->setItem(row, 0, new QTableWidgetItem(QStringLiteral("DG")));
      tbl->setItem(row, 1, new QTableWidgetItem(split_camel(iss.subject)));
      tbl->setItem(row, 2, new QTableWidgetItem(split_camel(iss.code)));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 42);
      rows_h += 42;
      ++row;
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    dc_l->addWidget(tbl);
    scw_cards_layout->addWidget(det_card);
    scw_cards_layout->addStretch(1);
    style_scw_panel();
  };
  auto relayout_scw_split = [split, layer_list, scw_panel]() {
    if (!scw_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 260 : 0;
    const int rw = scw_panel->maximumWidth() < 10000 ? scw_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int p_idx = split->indexOf(scw_panel);
      if (p_idx >= 0 && p_idx < sizes.size()) sizes[p_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(scw_close, &QPushButton::clicked, scw_panel,
                   [scw_panel]() { scw_panel->setVisible(false); });
  auto* scw_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+W")), &win);
  QObject::connect(scw_shortcut, &QShortcut::activated, scw_panel,
                   [scw_panel, refresh_scw_panel, relayout_scw_split, split]() {
                     const bool show = !scw_panel->isVisible();
                     if (show) refresh_scw_panel();
                     scw_panel->setVisible(show);
                     if (show) {
                       relayout_scw_split();
                       QTimer::singleShot(0, split, relayout_scw_split);
                     }
                   });

  auto style_ms_panel = [&palette_name, ms_panel, ms_scroll, ms_container]() {
    QString bg = QStringLiteral("#f5f5f5");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6e6e6");
    QString fg = QStringLiteral("#111111");
    QString border = QStringLiteral("#cccccc");
    if (palette_name == QStringLiteral("Dusk")) {
      bg = QStringLiteral("#2d353e");
      card_bg = QStringLiteral("#37404a");
      tbl_bg = QStringLiteral("#313a44");
      hdr_bg = QStringLiteral("#424d59");
      fg = QStringLiteral("#d8dee6");
      border = QStringLiteral("#52606e");
    } else if (palette_name == QStringLiteral("Night")) {
      bg = QStringLiteral("#14191f");
      card_bg = QStringLiteral("#1b222a");
      tbl_bg = QStringLiteral("#181e25");
      hdr_bg = QStringLiteral("#232c36");
      fg = QStringLiteral("#c2cad4");
      border = QStringLiteral("#34414f");
    }
    const QString qss = QStringLiteral(
        "#ms_panel { background-color: %1; color: %5; }"
        "#ms_panel QLabel { color: %5; background: transparent; }"
        "#ms_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#ms_panel QScrollArea, #ms_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#ms_panel QFrame#ms_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#ms_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#ms_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    ms_panel->setStyleSheet(qss);
    QPalette mpal = ms_panel->palette();
    mpal.setColor(QPalette::Window, QColor(bg));
    mpal.setColor(QPalette::Base, QColor(tbl_bg));
    mpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    mpal.setColor(QPalette::Button, QColor(card_bg));
    mpal.setColor(QPalette::WindowText, QColor(fg));
    mpal.setColor(QPalette::Text, QColor(fg));
    mpal.setColor(QPalette::ButtonText, QColor(fg));
    ms_panel->setPalette(mpal);
    ms_panel->setAutoFillBackground(true);
    ms_scroll->setPalette(mpal);
    ms_scroll->setAutoFillBackground(true);
    if (ms_scroll->viewport()) {
      ms_scroll->viewport()->setPalette(mpal);
      ms_scroll->viewport()->setAutoFillBackground(true);
    }
    ms_container->setPalette(mpal);
    ms_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) ms_panel->setStyle(fusion);
    for (QWidget* w : ms_panel->findChildren<QWidget*>()) {
      w->setPalette(mpal);
      if (fusion) w->setStyle(fusion);
    }
  };
  auto refresh_ms_panel = [&ms_scenario, &ms_report, &ms_loaded, ms_summary, ms_cards_layout, style_ms_panel]() {
    if (!ms_loaded) {
      ms_scenario = s100::builtin_s164_mariner_selections_scenario();
      ms_report = s100::evaluate_mariner_selections(ms_scenario);
      ms_loaded = true;
    }
    while (QLayoutItem* item = ms_cards_layout->takeAt(0)) {
      if (QWidget* w = item->widget()) w->deleteLater();
      delete item;
    }
    const QString vstr = QString::fromLatin1(s100::ms_verdict_name(ms_report.verdict)).toUpper();
    ms_summary->setText(QStringLiteral("Verdict: %1 | Cat:%2 | SC:%3 m")
                            .arg(vstr)
                            .arg(QString::fromStdString(ms_report.display_category))
                            .arg(ms_report.safety_contour_m, 0, 'f', 0));

    auto* meta_card = new QFrame;
    meta_card->setObjectName(QStringLiteral("ms_card"));
    auto* mc_l = new QVBoxLayout(meta_card);
    mc_l->setContentsMargins(6, 5, 6, 5);
    mc_l->setSpacing(2);
    auto* mc_h = new QLabel(QStringLiteral("Independent Selections Summary"));
    mc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    mc_l->addWidget(mc_h);
    auto* mc_b = new QLabel(QStringLiteral("Entries:%1 (Pt:%2 Bnd:%3) | Simp:%4 Plain:%5\nMismatch:%6 | Err:%7 Wrn:%8")
                                .arg(ms_report.entry_count)
                                .arg(ms_report.point_entry_count)
                                .arg(ms_report.boundary_entry_count)
                                .arg(ms_report.simplified_point_count)
                                .arg(ms_report.plain_boundary_count)
                                .arg(ms_report.mismatch_count)
                                .arg(ms_report.invalid_count)
                                .arg(ms_report.warning_count));
    mc_b->setWordWrap(true);
    mc_b->setStyleSheet(QStringLiteral("font-size: 9px;"));
    mc_l->addWidget(mc_b);
    ms_cards_layout->addWidget(meta_card);

    auto* det_card = new QFrame;
    det_card->setObjectName(QStringLiteral("ms_card"));
    auto* dc_l = new QVBoxLayout(det_card);
    dc_l->setContentsMargins(6, 5, 6, 5);
    dc_l->setSpacing(3);
    auto* dc_h = new QLabel(QStringLiteral("Selections & Diagnostics"));
    dc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    dc_l->addWidget(dc_h);

    auto split_camel = [](const std::string& raw) -> QString {
      QString out;
      for (size_t ci = 0; ci < raw.size(); ++ci) {
        const char ch = raw[ci];
        if (ci > 0 && ch >= 'A' && ch <= 'Z' &&
            raw[ci - 1] >= 'a' && raw[ci - 1] <= 'z') {
          out.append(QLatin1Char(' '));
        }
        out.append(QLatin1Char(ch));
      }
      out.replace(QLatin1Char('_'), QLatin1Char(' '));
      return out;
    };

    const int max_r_rows = std::min(static_cast<int>(ms_report.results.size()), 4);
    const int max_iss_rows = std::min(static_cast<int>(ms_report.issues.size()), 4);
    auto* tbl = new QTableWidget(max_r_rows + max_iss_rows, 4);
    tbl->setHorizontalHeaderLabels(
        {QStringLiteral("Kind"), QStringLiteral("Id"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->setTextElideMode(Qt::ElideNone);
    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    tbl->setColumnWidth(1, 88);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    int row = 0;
    int rows_h = 0;
    for (int idx = 0; idx < max_r_rows; ++idx) {
      const auto& r = ms_report.results[idx];
      const QString kshort = (r.feature_kind == s100::MsFeatureKind::PointSymbol)
                                 ? QStringLiteral("PT")
                                 : QStringLiteral("BND");
      const QString detail = QStringLiteral("%1 (1:%2)")
                                 .arg(split_camel(s100::ms_portrayal_mode_name(r.effective_mode)))
                                 .arg(r.display_scale);
      tbl->setItem(row, 0, new QTableWidgetItem(kshort));
      tbl->setItem(row, 1, new QTableWidgetItem(split_camel(r.entry_id)));
      tbl->setItem(row, 2, new QTableWidgetItem(detail));
      tbl->setItem(row, 3, new QTableWidgetItem(r.matched ? QStringLiteral("OK") : QStringLiteral("ERR")));
      tbl->setRowHeight(row, 36);
      rows_h += 36;
      ++row;
    }
    for (int idx = 0; idx < max_iss_rows; ++idx) {
      const auto& iss = ms_report.issues[idx];
      const QString st = (iss.severity == s100::MsIssueSeverity::Invalid)
                             ? QStringLiteral("ERR")
                             : QStringLiteral("WRN");
      tbl->setItem(row, 0, new QTableWidgetItem(QStringLiteral("DG")));
      tbl->setItem(row, 1, new QTableWidgetItem(split_camel(iss.subject)));
      tbl->setItem(row, 2, new QTableWidgetItem(split_camel(iss.code)));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 42);
      rows_h += 42;
      ++row;
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    dc_l->addWidget(tbl);
    ms_cards_layout->addWidget(det_card);
    ms_cards_layout->addStretch(1);
    style_ms_panel();
  };
  auto relayout_ms_split = [split, layer_list, ms_panel]() {
    if (!ms_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 260 : 0;
    const int rw = ms_panel->maximumWidth() < 10000 ? ms_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int p_idx = split->indexOf(ms_panel);
      if (p_idx >= 0 && p_idx < sizes.size()) sizes[p_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(ms_close, &QPushButton::clicked, ms_panel,
                   [ms_panel]() { ms_panel->setVisible(false); });
  auto* ms_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+J")), &win);
  QObject::connect(ms_shortcut, &QShortcut::activated, ms_panel,
                   [ms_panel, refresh_ms_panel, relayout_ms_split, split]() {
                     const bool show = !ms_panel->isVisible();
                     if (show) refresh_ms_panel();
                     ms_panel->setVisible(show);
                     if (show) {
                       relayout_ms_split();
                       QTimer::singleShot(0, split, relayout_ms_split);
                     }
                   });

  auto style_sd_panel = [&palette_name, sd_panel, sd_scroll, sd_container]() {
    QString bg = QStringLiteral("#f5f5f5");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#e6e6e6");
    QString fg = QStringLiteral("#111111");
    QString border = QStringLiteral("#cccccc");
    if (palette_name == QStringLiteral("Dusk")) {
      bg = QStringLiteral("#2d353e");
      card_bg = QStringLiteral("#37404a");
      tbl_bg = QStringLiteral("#313a44");
      hdr_bg = QStringLiteral("#424d59");
      fg = QStringLiteral("#d8dee6");
      border = QStringLiteral("#52606e");
    } else if (palette_name == QStringLiteral("Night")) {
      bg = QStringLiteral("#14191f");
      card_bg = QStringLiteral("#1b222a");
      tbl_bg = QStringLiteral("#181e25");
      hdr_bg = QStringLiteral("#232c36");
      fg = QStringLiteral("#c2cad4");
      border = QStringLiteral("#34414f");
    }
    const QString qss = QStringLiteral(
        "#sd_panel { background-color: %1; color: %5; }"
        "#sd_panel QLabel { color: %5; background: transparent; }"
        "#sd_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#sd_panel QScrollArea, #sd_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#sd_panel QFrame#sd_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#sd_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#sd_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    sd_panel->setStyleSheet(qss);
    QPalette mpal = sd_panel->palette();
    mpal.setColor(QPalette::Window, QColor(bg));
    mpal.setColor(QPalette::Base, QColor(tbl_bg));
    mpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    mpal.setColor(QPalette::Button, QColor(card_bg));
    mpal.setColor(QPalette::WindowText, QColor(fg));
    mpal.setColor(QPalette::Text, QColor(fg));
    mpal.setColor(QPalette::ButtonText, QColor(fg));
    sd_panel->setPalette(mpal);
    sd_panel->setAutoFillBackground(true);
    sd_scroll->setPalette(mpal);
    sd_scroll->setAutoFillBackground(true);
    if (sd_scroll->viewport()) {
      sd_scroll->viewport()->setPalette(mpal);
      sd_scroll->viewport()->setAutoFillBackground(true);
    }
    sd_container->setPalette(mpal);
    sd_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) sd_panel->setStyle(fusion);
    for (QWidget* w : sd_panel->findChildren<QWidget*>()) {
      w->setPalette(mpal);
      if (fusion) w->setStyle(fusion);
    }
  };
  auto refresh_sd_panel = [&sd_scenario, &sd_report, &sd_loaded, sd_summary, sd_cards_layout, style_sd_panel]() {
    if (!sd_loaded) {
      sd_scenario = s100::builtin_s164_safety_contour_display_scenario();
      sd_report = s100::evaluate_safety_contour_display(sd_scenario);
      sd_loaded = true;
    }
    while (QLayoutItem* item = sd_cards_layout->takeAt(0)) {
      if (QWidget* w = item->widget()) w->deleteLater();
      delete item;
    }
    const QString vstr = QString::fromLatin1(s100::scdp_verdict_name(sd_report.verdict)).toUpper();
    sd_summary->setText(QStringLiteral("Verdict: %1 | Cases:%2 | Default30:%3")
                            .arg(vstr)
                            .arg(sd_report.case_count)
                            .arg(sd_report.default_30m_count));

    auto* meta_card = new QFrame;
    meta_card->setObjectName(QStringLiteral("sd_card"));
    auto* mc_l = new QVBoxLayout(meta_card);
    mc_l->setContentsMargins(6, 5, 6, 5);
    mc_l->setSpacing(2);
    auto* mc_h = new QLabel(QStringLiteral("Safety Contour Display Summary"));
    mc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    mc_l->addWidget(mc_h);
    auto* mc_b = new QLabel(QStringLiteral("NextDeeper:%1 | Isolated:%2 | FourShades:%3\nErr:%4 Wrn:%5")
                                .arg(sd_report.next_deeper_count)
                                .arg(sd_report.isolated_danger_display_count)
                                .arg(sd_report.four_shades_count)
                                .arg(sd_report.invalid_count)
                                .arg(sd_report.warning_count));
    mc_b->setWordWrap(true);
    mc_b->setStyleSheet(QStringLiteral("font-size: 9px;"));
    mc_l->addWidget(mc_b);
    sd_cards_layout->addWidget(meta_card);

    auto* det_card = new QFrame;
    det_card->setObjectName(QStringLiteral("sd_card"));
    auto* dc_l = new QVBoxLayout(det_card);
    dc_l->setContentsMargins(6, 5, 6, 5);
    dc_l->setSpacing(3);
    auto* dc_h = new QLabel(QStringLiteral("Cases & Diagnostics"));
    dc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    dc_l->addWidget(dc_h);

    auto split_camel = [](const std::string& raw) -> QString {
      QString out;
      for (size_t ci = 0; ci < raw.size(); ++ci) {
        const char ch = raw[ci];
        if (ci > 0 && ch >= 'A' && ch <= 'Z' &&
            raw[ci - 1] >= 'a' && raw[ci - 1] <= 'z') {
          out.append(QLatin1Char(' '));
        }
        out.append(QLatin1Char(ch));
      }
      out.replace(QLatin1Char('_'), QLatin1Char(' '));
      return out;
    };

    const int max_r_rows = std::min(static_cast<int>(sd_report.results.size()), 4);
    const int max_iss_rows = std::min(static_cast<int>(sd_report.issues.size()), 4);
    auto* tbl = new QTableWidget(max_r_rows + max_iss_rows, 4);
    tbl->setHorizontalHeaderLabels(
        {QStringLiteral("Case"), QStringLiteral("Cell"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->setTextElideMode(Qt::ElideNone);
    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    tbl->setColumnWidth(1, 88);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    int row = 0;
    int rows_h = 0;
    for (int idx = 0; idx < max_r_rows; ++idx) {
      const auto& r = sd_report.results[idx];
      QString cshort = QString::fromStdString(r.case_name);
      cshort.replace(QStringLiteral("SafetyContourDisplay"), QStringLiteral("D"));
      QString detail = QStringLiteral("%1 m").arg(r.displayed_safety_contour_m, 0, 'f', 0);
      if (r.four_shades_applied) {
        detail = QStringLiteral("%1 m (%2/%3)")
                     .arg(r.displayed_safety_contour_m, 0, 'f', 0)
                     .arg(r.shallow_contour_m, 0, 'f', 0)
                     .arg(r.deep_contour_m, 0, 'f', 0);
      } else if (r.next_deeper) {
        detail = QStringLiteral("%1 m next").arg(r.displayed_safety_contour_m, 0, 'f', 0);
      }
      QString cell = QString::fromStdString(r.cell_id);
      if (cell.endsWith(QStringLiteral(".000"))) cell.chop(4);
      tbl->setItem(row, 0, new QTableWidgetItem(cshort));
      tbl->setItem(row, 1, new QTableWidgetItem(cell));
      tbl->setItem(row, 2, new QTableWidgetItem(detail));
      tbl->setItem(row, 3, new QTableWidgetItem(r.used_default_30m ? QStringLiteral("DEF") : QStringLiteral("OK")));
      tbl->setRowHeight(row, 36);
      rows_h += 36;
      ++row;
    }
    for (int idx = 0; idx < max_iss_rows; ++idx) {
      const auto& iss = sd_report.issues[idx];
      const QString st = (iss.severity == s100::ScdpIssueSeverity::Invalid)
                             ? QStringLiteral("ERR")
                             : QStringLiteral("WRN");
      tbl->setItem(row, 0, new QTableWidgetItem(QStringLiteral("DG")));
      tbl->setItem(row, 1, new QTableWidgetItem(split_camel(iss.subject)));
      tbl->setItem(row, 2, new QTableWidgetItem(split_camel(iss.code)));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 42);
      rows_h += 42;
      ++row;
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    dc_l->addWidget(tbl);
    sd_cards_layout->addWidget(det_card);
    sd_cards_layout->addStretch(1);
    style_sd_panel();
  };
  auto relayout_sd_split = [split, layer_list, sd_panel]() {
    if (!sd_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 260 : 0;
    const int rw = sd_panel->maximumWidth() < 10000 ? sd_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int p_idx = split->indexOf(sd_panel);
      if (p_idx >= 0 && p_idx < sizes.size()) sizes[p_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(sd_close, &QPushButton::clicked, sd_panel,
                   [sd_panel]() { sd_panel->setVisible(false); });
  auto* sd_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+O")), &win);
  QObject::connect(sd_shortcut, &QShortcut::activated, sd_panel,
                   [sd_panel, refresh_sd_panel, relayout_sd_split, split]() {
                     const bool show = !sd_panel->isVisible();
                     if (show) refresh_sd_panel();
                     sd_panel->setVisible(show);
                     if (show) {
                       relayout_sd_split();
                       QTimer::singleShot(0, split, relayout_sd_split);
                     }
                   });
  auto style_sdl_panel = [&palette_name, sdl_panel, sdl_scroll, sdl_container]() {
    QString bg = QStringLiteral("#f6f8fa");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#eef2f6");
    QString fg = QStringLiteral("#1c2430");
    QString border = QStringLiteral("#cfd8e3");
    if (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#101419");
      card_bg = QStringLiteral("#161c23");
      tbl_bg = QStringLiteral("#141920");
      hdr_bg = QStringLiteral("#1e2630");
      fg = QStringLiteral("#c4cdd8");
      border = QStringLiteral("#2c3745");
    } else if (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#242c35");
      card_bg = QStringLiteral("#2c3642");
      tbl_bg = QStringLiteral("#28313c");
      hdr_bg = QStringLiteral("#333f4d");
      fg = QStringLiteral("#d5dde7");
      border = QStringLiteral("#455365");
    }
    const QString qss = QStringLiteral(
        "#sdl_panel { background-color: %1; color: %5; }"
        "#sdl_panel QLabel { color: %5; background: transparent; }"
        "#sdl_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#sdl_panel QScrollArea, #sdl_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#sdl_panel QFrame#sdl_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#sdl_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#sdl_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    sdl_panel->setStyleSheet(qss);
    QPalette mpal = sdl_panel->palette();
    mpal.setColor(QPalette::Window, QColor(bg));
    mpal.setColor(QPalette::Base, QColor(tbl_bg));
    mpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    mpal.setColor(QPalette::Button, QColor(card_bg));
    mpal.setColor(QPalette::WindowText, QColor(fg));
    mpal.setColor(QPalette::Text, QColor(fg));
    mpal.setColor(QPalette::ButtonText, QColor(fg));
    sdl_panel->setPalette(mpal);
    sdl_panel->setAutoFillBackground(true);
    sdl_scroll->setPalette(mpal);
    sdl_scroll->setAutoFillBackground(true);
    if (sdl_scroll->viewport()) {
      sdl_scroll->viewport()->setPalette(mpal);
      sdl_scroll->viewport()->setAutoFillBackground(true);
    }
    sdl_container->setPalette(mpal);
    sdl_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) sdl_panel->setStyle(fusion);
    for (QWidget* w : sdl_panel->findChildren<QWidget*>()) {
      w->setPalette(mpal);
      if (fusion) w->setStyle(fusion);
    }
  };
  auto refresh_sdl_panel = [&sdl_scenario, &sdl_report, &sdl_loaded, sdl_summary, sdl_cards_layout, style_sdl_panel]() {
    if (!sdl_loaded) {
      sdl_scenario = s100::builtin_s164_safety_depth_shallow_labels_scenario();
      sdl_report = s100::evaluate_safety_depth_shallow_labels(sdl_scenario);
      sdl_loaded = true;
    }
    while (QLayoutItem* item = sdl_cards_layout->takeAt(0)) {
      if (QWidget* w = item->widget()) w->deleteLater();
      delete item;
    }
    const QString vstr = QString::fromLatin1(s100::sdl_verdict_name(sdl_report.verdict)).toUpper();
    sdl_summary->setText(QStringLiteral("Verdict: %1 | Cases:%2 | Emph:%3")
                             .arg(vstr)
                             .arg(sdl_report.case_count)
                             .arg(sdl_report.emphasised_sounding_count));
    auto* meta_card = new QFrame;
    meta_card->setObjectName(QStringLiteral("sdl_card"));
    auto* mc_l = new QVBoxLayout(meta_card);
    mc_l->setContentsMargins(6, 5, 6, 5);
    mc_l->setSpacing(2);
    auto* mc_h = new QLabel(QStringLiteral("Safety Depth & Labels Summary"));
    mc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    mc_l->addWidget(mc_h);
    auto* mc_b = new QLabel(QStringLiteral("Pattern:%1 | Labels:%2 | SD>SC:%3\nErr:%4 Wrn:%5")
                                .arg(sdl_report.shallow_pattern_area_count)
                                .arg(sdl_report.labelled_contour_count)
                                .arg(sdl_report.safety_depth_exceeds_contour_count)
                                .arg(sdl_report.invalid_count)
                                .arg(sdl_report.warning_count));
    mc_b->setWordWrap(true);
    mc_b->setStyleSheet(QStringLiteral("font-size: 9px;"));
    mc_l->addWidget(mc_b);
    sdl_cards_layout->addWidget(meta_card);
    auto* det_card = new QFrame;
    det_card->setObjectName(QStringLiteral("sdl_card"));
    auto* dc_l = new QVBoxLayout(det_card);
    dc_l->setContentsMargins(6, 5, 6, 5);
    dc_l->setSpacing(3);
    auto* dc_h = new QLabel(QStringLiteral("Cases & Diagnostics"));
    dc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    dc_l->addWidget(dc_h);
    auto split_camel = [](const std::string& raw) -> QString {
      QString out;
      for (size_t ci = 0; ci < raw.size(); ++ci) {
        const char ch = raw[ci];
        if (ci > 0 && ch >= 'A' && ch <= 'Z' &&
            raw[ci - 1] >= 'a' && raw[ci - 1] <= 'z') {
          out.append(QLatin1Char(' '));
        }
        out.append(QLatin1Char(ch));
      }
      out.replace(QLatin1Char('_'), QLatin1Char(' '));
      return out;
    };
    const int max_r_rows = std::min(static_cast<int>(sdl_report.results.size()), 4);
    const int max_iss_rows = std::min(static_cast<int>(sdl_report.issues.size()), 4);
    auto* tbl = new QTableWidget(max_r_rows + max_iss_rows, 4);
    tbl->setHorizontalHeaderLabels(
        {QStringLiteral("Case"), QStringLiteral("Cell"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->setTextElideMode(Qt::ElideNone);
    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    tbl->setColumnWidth(1, 88);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    int row = 0;
    int rows_h = 0;
    for (int idx = 0; idx < max_r_rows; ++idx) {
      const auto& r = sdl_report.results[idx];
      QString cshort = QString::fromStdString(r.case_id);
      cshort.replace(QLatin1Char('_'), QLatin1Char(' '));
      QString cell = QString::fromStdString(r.cell_id);
      if (cell.endsWith(QStringLiteral(".000"))) cell.chop(4);
      QString detail = QStringLiteral("SD %1/SC %2 E:%3 P:%4 L:%5")
                           .arg(r.safety_depth_m, 0, 'f', 0)
                           .arg(r.safety_contour_m, 0, 'f', 0)
                           .arg(r.emphasised_sounding_count)
                           .arg(r.shallow_pattern_area_count)
                           .arg(r.labelled_contour_count);
      tbl->setItem(row, 0, new QTableWidgetItem(cshort));
      tbl->setItem(row, 1, new QTableWidgetItem(cell));
      tbl->setItem(row, 2, new QTableWidgetItem(detail));
      tbl->setItem(row, 3, new QTableWidgetItem(r.safety_depth_exceeds_contour ? QStringLiteral("GT") : QStringLiteral("OK")));
      tbl->setRowHeight(row, 38);
      rows_h += 38;
      ++row;
    }
    for (int idx = 0; idx < max_iss_rows; ++idx) {
      const auto& iss = sdl_report.issues[idx];
      const QString st = (iss.severity == s100::SdlIssueSeverity::Invalid)
                             ? QStringLiteral("ERR")
                             : QStringLiteral("WRN");
      tbl->setItem(row, 0, new QTableWidgetItem(QStringLiteral("DG")));
      tbl->setItem(row, 1, new QTableWidgetItem(split_camel(iss.subject)));
      tbl->setItem(row, 2, new QTableWidgetItem(split_camel(iss.code)));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 44);
      rows_h += 44;
      ++row;
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    dc_l->addWidget(tbl);
    sdl_cards_layout->addWidget(det_card);
    sdl_cards_layout->addStretch(1);
    style_sdl_panel();
  };
  auto relayout_sdl_split = [split, layer_list, sdl_panel]() {
    if (!sdl_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 260 : 0;
    const int rw = sdl_panel->maximumWidth() < 10000 ? sdl_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int p_idx = split->indexOf(sdl_panel);
      if (p_idx >= 0 && p_idx < sizes.size()) sizes[p_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(sdl_close, &QPushButton::clicked, sdl_panel,
                   [sdl_panel]() { sdl_panel->setVisible(false); });
  auto* sdl_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+X")), &win);
  QObject::connect(sdl_shortcut, &QShortcut::activated, sdl_panel,
                   [sdl_panel, refresh_sdl_panel, relayout_sdl_split, split]() {
                     const bool show = !sdl_panel->isVisible();
                     if (show) refresh_sdl_panel();
                     sdl_panel->setVisible(show);
                     if (show) {
                       relayout_sdl_split();
                       QTimer::singleShot(0, split, relayout_sdl_split);
                     }
                   });
  auto style_snp_panel = [&palette_name, snp_panel, snp_scroll, snp_container]() {
    QString bg = QStringLiteral("#f6f8fa");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#eef2f6");
    QString fg = QStringLiteral("#1c2430");
    QString border = QStringLiteral("#cfd8e3");
    if (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#101419");
      card_bg = QStringLiteral("#161c23");
      tbl_bg = QStringLiteral("#141920");
      hdr_bg = QStringLiteral("#1e2630");
      fg = QStringLiteral("#c4cdd8");
      border = QStringLiteral("#2c3745");
    } else if (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#242c35");
      card_bg = QStringLiteral("#2c3642");
      tbl_bg = QStringLiteral("#28313c");
      hdr_bg = QStringLiteral("#333f4d");
      fg = QStringLiteral("#d5dde7");
      border = QStringLiteral("#455365");
    }
    const QString qss = QStringLiteral(
        "#snp_panel { background-color: %1; color: %5; }"
        "#snp_panel QLabel { color: %5; background: transparent; }"
        "#snp_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#snp_panel QScrollArea, #snp_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#snp_panel QFrame#snp_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#snp_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#snp_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    snp_panel->setStyleSheet(qss);
    QPalette mpal = snp_panel->palette();
    mpal.setColor(QPalette::Window, QColor(bg));
    mpal.setColor(QPalette::Base, QColor(tbl_bg));
    mpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    mpal.setColor(QPalette::Button, QColor(card_bg));
    mpal.setColor(QPalette::WindowText, QColor(fg));
    mpal.setColor(QPalette::Text, QColor(fg));
    mpal.setColor(QPalette::ButtonText, QColor(fg));
    snp_panel->setPalette(mpal);
    snp_panel->setAutoFillBackground(true);
    snp_scroll->setPalette(mpal);
    snp_scroll->setAutoFillBackground(true);
    if (snp_scroll->viewport()) {
      snp_scroll->viewport()->setPalette(mpal);
      snp_scroll->viewport()->setAutoFillBackground(true);
    }
    snp_container->setPalette(mpal);
    snp_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) snp_panel->setStyle(fusion);
    for (QWidget* w : snp_panel->findChildren<QWidget*>()) {
      w->setPalette(mpal);
      if (fusion) w->setStyle(fusion);
    }
  };
  auto refresh_snp_panel = [&snp_scenario, &snp_report, &snp_loaded, snp_summary, snp_cards_layout, style_snp_panel]() {
    if (!snp_loaded) {
      snp_scenario = s100::builtin_s164_scale_nav_purpose_scenario();
      snp_report = s100::evaluate_scale_nav_purpose(snp_scenario);
      snp_loaded = true;
    }
    while (QLayoutItem* item = snp_cards_layout->takeAt(0)) {
      if (QWidget* w = item->widget()) w->deleteLater();
      delete item;
    }
    const QString vstr = QString::fromLatin1(s100::snp_verdict_name(snp_report.verdict)).toUpper();
    snp_summary->setText(QStringLiteral("Verdict: %1 | Cases:%2 | Overscale:%3")
                             .arg(vstr)
                             .arg(snp_report.case_count)
                             .arg(snp_report.overscale_case_count));
    auto* meta_card = new QFrame;
    meta_card->setObjectName(QStringLiteral("snp_card"));
    auto* mc_l = new QVBoxLayout(meta_card);
    mc_l->setContentsMargins(6, 5, 6, 5);
    mc_l->setSpacing(2);
    auto* mc_h = new QLabel(QStringLiteral("Scale & Nav Purpose Summary"));
    mc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    mc_l->addWidget(mc_h);
    auto* mc_b = new QLabel(QStringLiteral("Larger:%1 | Overlap:%2 | SCAMIN V:%3 S:%4\nErr:%5 Wrn:%6")
                                .arg(snp_report.larger_scale_case_count)
                                .arg(snp_report.overlap_case_count)
                                .arg(snp_report.visible_scamin_feature_count)
                                .arg(snp_report.suppressed_scamin_feature_count)
                                .arg(snp_report.invalid_count)
                                .arg(snp_report.warning_count));
    mc_b->setWordWrap(true);
    mc_b->setStyleSheet(QStringLiteral("font-size: 9px;"));
    mc_l->addWidget(mc_b);
    snp_cards_layout->addWidget(meta_card);
    auto* det_card = new QFrame;
    det_card->setObjectName(QStringLiteral("snp_card"));
    auto* dc_l = new QVBoxLayout(det_card);
    dc_l->setContentsMargins(6, 5, 6, 5);
    dc_l->setSpacing(3);
    auto* dc_h = new QLabel(QStringLiteral("Cases & Diagnostics"));
    dc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    dc_l->addWidget(dc_h);
    auto split_camel = [](const std::string& raw) -> QString {
      QString out;
      for (size_t ci = 0; ci < raw.size(); ++ci) {
        const char ch = raw[ci];
        if (ci > 0 && ch >= 'A' && ch <= 'Z' &&
            raw[ci - 1] >= 'a' && raw[ci - 1] <= 'z') {
          out.append(QLatin1Char(' '));
        }
        out.append(QLatin1Char(ch));
      }
      out.replace(QLatin1Char('_'), QLatin1Char(' '));
      return out;
    };
    const int max_r_rows = std::min(static_cast<int>(snp_report.results.size()), 4);
    const int max_iss_rows = std::min(static_cast<int>(snp_report.issues.size()), 4);
    auto* tbl = new QTableWidget(max_r_rows + max_iss_rows, 4);
    tbl->setHorizontalHeaderLabels(
        {QStringLiteral("Case"), QStringLiteral("Cell"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->setTextElideMode(Qt::ElideNone);
    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    tbl->setColumnWidth(1, 88);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    int row = 0;
    int rows_h = 0;
    for (int idx = 0; idx < max_r_rows; ++idx) {
      const auto& r = snp_report.results[idx];
      QString cshort = QString::fromStdString(r.case_id);
      cshort.replace(QLatin1Char('_'), QLatin1Char(' '));
      QString cell = QString::fromStdString(r.cell_id);
      if (cell.endsWith(QStringLiteral(".000"))) cell.chop(4);
      QString detail;
      if (r.overscaled) {
        detail = QStringLiteral("1:%1k/%2k %3x")
                     .arg(r.display_scale_den / 1000)
                     .arg(r.max_display_scale_den / 1000)
                     .arg(r.overscale_factor, 0, 'f', 1);
      } else if (r.overlap_indication_required) {
        detail = QStringLiteral("1:%1k overlap")
                     .arg(r.display_scale_den / 1000);
      } else {
        detail = QStringLiteral("1:%1k V:%2 S:%3")
                     .arg(r.display_scale_den / 1000)
                     .arg(r.visible_feature_count)
                     .arg(r.suppressed_feature_count);
      }
      QString st = r.overscaled ? QStringLiteral("OV")
                   : (r.overlap_indication_required ? QStringLiteral("OL") : QStringLiteral("OK"));
      tbl->setItem(row, 0, new QTableWidgetItem(cshort));
      tbl->setItem(row, 1, new QTableWidgetItem(cell));
      tbl->setItem(row, 2, new QTableWidgetItem(detail));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 38);
      rows_h += 38;
      ++row;
    }
    for (int idx = 0; idx < max_iss_rows; ++idx) {
      const auto& iss = snp_report.issues[idx];
      const QString st = (iss.severity == s100::SnpIssueSeverity::Invalid)
                             ? QStringLiteral("ERR")
                             : QStringLiteral("WRN");
      tbl->setItem(row, 0, new QTableWidgetItem(QStringLiteral("DG")));
      tbl->setItem(row, 1, new QTableWidgetItem(split_camel(iss.subject)));
      tbl->setItem(row, 2, new QTableWidgetItem(split_camel(iss.code)));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 44);
      rows_h += 44;
      ++row;
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    dc_l->addWidget(tbl);
    snp_cards_layout->addWidget(det_card);
    snp_cards_layout->addStretch(1);
    style_snp_panel();
  };
  auto relayout_snp_split = [split, layer_list, snp_panel]() {
    if (!snp_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 260 : 0;
    const int rw = snp_panel->maximumWidth() < 10000 ? snp_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int p_idx = split->indexOf(snp_panel);
      if (p_idx >= 0 && p_idx < sizes.size()) sizes[p_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(snp_close, &QPushButton::clicked, snp_panel,
                   [snp_panel]() { snp_panel->setVisible(false); });
  auto* snp_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+Y")), &win);
  QObject::connect(snp_shortcut, &QShortcut::activated, snp_panel,
                   [snp_panel, refresh_snp_panel, relayout_snp_split, split]() {
                     const bool show = !snp_panel->isVisible();
                     if (show) refresh_snp_panel();
                     snp_panel->setVisible(show);
                     if (show) {
                       relayout_snp_split();
                       QTimer::singleShot(0, split, relayout_snp_split);
                     }
                   });
  auto style_wdo_panel = [&palette_name, wdo_panel, wdo_scroll, wdo_container]() {
    QString bg = QStringLiteral("#f6f8fa");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#eef2f6");
    QString fg = QStringLiteral("#1c2430");
    QString border = QStringLiteral("#cfd8e3");
    if (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#101419");
      card_bg = QStringLiteral("#161c23");
      tbl_bg = QStringLiteral("#141920");
      hdr_bg = QStringLiteral("#1e2630");
      fg = QStringLiteral("#c4cdd8");
      border = QStringLiteral("#2c3745");
    } else if (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#242c35");
      card_bg = QStringLiteral("#2c3642");
      tbl_bg = QStringLiteral("#28313c");
      hdr_bg = QStringLiteral("#333f4d");
      fg = QStringLiteral("#d5dde7");
      border = QStringLiteral("#455365");
    }
    const QString qss = QStringLiteral(
        "#wdo_panel { background-color: %1; color: %5; }"
        "#wdo_panel QLabel { color: %5; background: transparent; }"
        "#wdo_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#wdo_panel QScrollArea, #wdo_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#wdo_panel QFrame#wdo_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#wdo_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#wdo_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    wdo_panel->setStyleSheet(qss);
    QPalette mpal = wdo_panel->palette();
    mpal.setColor(QPalette::Window, QColor(bg));
    mpal.setColor(QPalette::Base, QColor(tbl_bg));
    mpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    mpal.setColor(QPalette::Button, QColor(card_bg));
    mpal.setColor(QPalette::WindowText, QColor(fg));
    mpal.setColor(QPalette::Text, QColor(fg));
    mpal.setColor(QPalette::ButtonText, QColor(fg));
    wdo_panel->setPalette(mpal);
    wdo_panel->setAutoFillBackground(true);
    wdo_scroll->setPalette(mpal);
    wdo_scroll->setAutoFillBackground(true);
    if (wdo_scroll->viewport()) {
      wdo_scroll->viewport()->setPalette(mpal);
      wdo_scroll->viewport()->setAutoFillBackground(true);
    }
    wdo_container->setPalette(mpal);
    wdo_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) wdo_panel->setStyle(fusion);
    for (QWidget* w : wdo_panel->findChildren<QWidget*>()) {
      w->setPalette(mpal);
      if (fusion) w->setStyle(fusion);
    }
  };
  auto refresh_wdo_panel = [&wdo_scenario, &wdo_report, &wdo_loaded, wdo_summary, wdo_cards_layout, style_wdo_panel]() {
    if (!wdo_loaded) {
      wdo_scenario = s100::builtin_s164_wla_display_operation_scenario();
      wdo_report = s100::evaluate_wla_display_operation(wdo_scenario);
      wdo_loaded = true;
    }
    while (QLayoutItem* item = wdo_cards_layout->takeAt(0)) {
      if (QWidget* w = item->widget()) w->deleteLater();
      delete item;
    }
    const QString vstr = QString::fromLatin1(s100::wdo_verdict_name(wdo_report.verdict)).toUpper();
    wdo_summary->setText(QStringLiteral("Verdict: %1 | Adj:%2 | TP:%3 | Rte:%4")
                             .arg(vstr)
                             .arg(wdo_report.adjustment_count)
                             .arg(wdo_report.time_period_count)
                             .arg(wdo_report.route_plan_count));
    auto* meta_card = new QFrame;
    meta_card->setObjectName(QStringLiteral("wdo_card"));
    auto* mc_l = new QVBoxLayout(meta_card);
    mc_l->setContentsMargins(6, 5, 6, 5);
    mc_l->setSpacing(2);
    auto* mc_h = new QLabel(QStringLiteral("WLA Operation Summary"));
    mc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    mc_l->addWidget(mc_h);
    auto* mc_b = new QLabel(QStringLiteral("Datum Acc:%1 Rej:%2 | Shoal:%3\nErr:%4 Wrn:%5")
                                .arg(wdo_report.accepted_datum_count)
                                .arg(wdo_report.rejected_datum_count)
                                .arg(wdo_report.route_shoal_warning_count)
                                .arg(wdo_report.invalid_count)
                                .arg(wdo_report.warning_count));
    mc_b->setWordWrap(true);
    mc_b->setStyleSheet(QStringLiteral("font-size: 9px;"));
    mc_l->addWidget(mc_b);
    wdo_cards_layout->addWidget(meta_card);
    auto* det_card = new QFrame;
    det_card->setObjectName(QStringLiteral("wdo_card"));
    auto* dc_l = new QVBoxLayout(det_card);
    dc_l->setContentsMargins(6, 5, 6, 5);
    dc_l->setSpacing(3);
    auto* dc_h = new QLabel(QStringLiteral("Checks & Diagnostics"));
    dc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    dc_l->addWidget(dc_h);
    auto split_camel = [](const std::string& raw) -> QString {
      QString out;
      for (size_t ci = 0; ci < raw.size(); ++ci) {
        const char ch = raw[ci];
        if (ci > 0 && ch >= 'A' && ch <= 'Z' &&
            raw[ci - 1] >= 'a' && raw[ci - 1] <= 'z') {
          out.append(QLatin1Char(' '));
        }
        out.append(QLatin1Char(ch));
      }
      out.replace(QLatin1Char('_'), QLatin1Char(' '));
      return out;
    };
    struct WdoRow { QString kind; QString item; QString detail; QString st; int h; };
    std::vector<WdoRow> rows;
    if (!wdo_report.adjustment_results.empty()) {
      const auto& a = wdo_report.adjustment_results[0];
      rows.push_back({QStringLiteral("ADJ"), split_camel(a.item_id),
                      QStringLiteral("%1 m (%2)").arg(a.expected_adjusted_m, 0, 'f', 1).arg(QString::fromLatin1(s100::wdo_pick_source_name(a.pick_source))),
                      QStringLiteral("OK"), 38});
    }
    if (!wdo_report.time_period_results.empty()) {
      const auto& tp = wdo_report.time_period_results[0];
      rows.push_back({QStringLiteral("TP"), split_camel(tp.check_id),
                      QStringLiteral("min %1 m -> %2 m").arg(tp.conservative_wl_m, 0, 'f', 1).arg(tp.adjusted_depth_m, 0, 'f', 1),
                      tp.shoal_warning ? QStringLiteral("SHL") : QStringLiteral("OK"), 38});
    }
    if (!wdo_report.datum_results.empty()) {
      const auto& d = wdo_report.datum_results[0];
      QString did = QString::fromStdString(d.dataset_id);
      if (did.endsWith(QStringLiteral(".H5"))) did.chop(3);
      rows.push_back({QStringLiteral("DT"), did,
                      d.expected_accepted ? QStringLiteral("Datum compatible") : QStringLiteral("Datum mismatch"),
                      d.expected_accepted ? QStringLiteral("ACC") : QStringLiteral("REJ"), 38});
    }
    if (!wdo_report.route_plan_results.empty()) {
      const auto& rp = wdo_report.route_plan_results[0];
      rows.push_back({QStringLiteral("RT"), split_camel(rp.plan_id),
                      QStringLiteral("adj %1 m").arg(rp.adjusted_depth_m, 0, 'f', 1),
                      rp.expected_shoal_warning ? QStringLiteral("SHL") : QStringLiteral("OK"), 38});
    }
    const int max_iss_rows = std::min(static_cast<int>(wdo_report.issues.size()), 4);
    for (int idx = 0; idx < max_iss_rows; ++idx) {
      const auto& iss = wdo_report.issues[idx];
      QString subj = split_camel(iss.subject);
      if (subj.endsWith(QStringLiteral(".H5"))) subj.chop(3);
      rows.push_back({QStringLiteral("DG"), subj, split_camel(iss.code),
                      (iss.severity == s100::WdoIssueSeverity::Invalid) ? QStringLiteral("ERR") : QStringLiteral("WRN"), 44});
    }
    auto* tbl = new QTableWidget(static_cast<int>(rows.size()), 4);
    tbl->setHorizontalHeaderLabels(
        {QStringLiteral("Type"), QStringLiteral("Item"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->setTextElideMode(Qt::ElideNone);
    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    tbl->setColumnWidth(1, 88);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    int rows_h = 0;
    for (int r = 0; r < static_cast<int>(rows.size()); ++r) {
      tbl->setItem(r, 0, new QTableWidgetItem(rows[r].kind));
      tbl->setItem(r, 1, new QTableWidgetItem(rows[r].item));
      tbl->setItem(r, 2, new QTableWidgetItem(rows[r].detail));
      tbl->setItem(r, 3, new QTableWidgetItem(rows[r].st));
      tbl->setRowHeight(r, rows[r].h);
      rows_h += rows[r].h;
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    dc_l->addWidget(tbl);
    wdo_cards_layout->addWidget(det_card);
    wdo_cards_layout->addStretch(1);
    style_wdo_panel();
  };
  auto relayout_wdo_split = [split, layer_list, wdo_panel]() {
    if (!wdo_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 260 : 0;
    const int rw = wdo_panel->maximumWidth() < 10000 ? wdo_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int p_idx = split->indexOf(wdo_panel);
      if (p_idx >= 0 && p_idx < sizes.size()) sizes[p_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(wdo_close, &QPushButton::clicked, wdo_panel,
                   [wdo_panel]() { wdo_panel->setVisible(false); });
  auto* wdo_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+1")), &win);
  QObject::connect(wdo_shortcut, &QShortcut::activated, wdo_panel,
                   [wdo_panel, refresh_wdo_panel, relayout_wdo_split, split]() {
                     const bool show = !wdo_panel->isVisible();
                     if (show) refresh_wdo_panel();
                     wdo_panel->setVisible(show);
                     if (show) {
                       relayout_wdo_split();
                       QTimer::singleShot(0, split, relayout_wdo_split);
                     }
                   });
  auto style_mob_panel = [&palette_name, mob_panel, mob_scroll, mob_container]() {
    QString bg = QStringLiteral("#f6f8fa");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#eef2f6");
    QString fg = QStringLiteral("#1c2430");
    QString border = QStringLiteral("#cfd8e3");
    if (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#101419");
      card_bg = QStringLiteral("#161c23");
      tbl_bg = QStringLiteral("#141920");
      hdr_bg = QStringLiteral("#1e2630");
      fg = QStringLiteral("#c4cdd8");
      border = QStringLiteral("#2c3745");
    } else if (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#242c35");
      card_bg = QStringLiteral("#2c3642");
      tbl_bg = QStringLiteral("#28313c");
      hdr_bg = QStringLiteral("#333f4d");
      fg = QStringLiteral("#d5dde7");
      border = QStringLiteral("#455365");
    }
    const QString qss = QStringLiteral(
        "#mob_panel { background-color: %1; color: %5; }"
        "#mob_panel QLabel { color: %5; background: transparent; }"
        "#mob_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#mob_panel QScrollArea, #mob_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#mob_panel QFrame#mob_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#mob_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#mob_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    mob_panel->setStyleSheet(qss);
    QPalette mpal = mob_panel->palette();
    mpal.setColor(QPalette::Window, QColor(bg));
    mpal.setColor(QPalette::Base, QColor(tbl_bg));
    mpal.setColor(QPalette::AlternateBase, QColor(card_bg));
    mpal.setColor(QPalette::Button, QColor(card_bg));
    mpal.setColor(QPalette::WindowText, QColor(fg));
    mpal.setColor(QPalette::Text, QColor(fg));
    mpal.setColor(QPalette::ButtonText, QColor(fg));
    mob_panel->setPalette(mpal);
    mob_panel->setAutoFillBackground(true);
    mob_scroll->setPalette(mpal);
    mob_scroll->setAutoFillBackground(true);
    if (mob_scroll->viewport()) {
      mob_scroll->viewport()->setPalette(mpal);
      mob_scroll->viewport()->setAutoFillBackground(true);
    }
    mob_container->setPalette(mpal);
    mob_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) mob_panel->setStyle(fusion);
    for (QWidget* w : mob_panel->findChildren<QWidget*>()) {
      w->setPalette(mpal);
      if (fusion) w->setStyle(fusion);
    }
  };
  auto refresh_mob_panel = [&mob_scenario, &mob_report, &mob_loaded, mob_summary, mob_cards_layout, style_mob_panel]() {
    if (!mob_loaded) {
      mob_scenario = s100::builtin_s164_mode_orientation_bars_scenario();
      mob_report = s100::evaluate_mode_orientation_bars(mob_scenario);
      mob_loaded = true;
    }
    while (QLayoutItem* item = mob_cards_layout->takeAt(0)) {
      if (QWidget* w = item->widget()) w->deleteLater();
      delete item;
    }
    const QString vstr = QString::fromLatin1(s100::mob_verdict_name(mob_report.verdict)).toUpper();
    mob_summary->setText(QStringLiteral("Verdict: %1 | Cases:%2 | Scale:%3 | Lat:%4")
                             .arg(vstr)
                             .arg(mob_report.case_count)
                             .arg(mob_report.scale_bar_count)
                             .arg(mob_report.latitude_bar_count));
    auto* meta_card = new QFrame;
    meta_card->setObjectName(QStringLiteral("mob_card"));
    auto* mc_l = new QVBoxLayout(meta_card);
    mc_l->setContentsMargins(6, 5, 6, 5);
    mc_l->setSpacing(2);
    auto* mc_h = new QLabel(QStringLiteral("Mode & Orientation Summary"));
    mc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    mc_l->addWidget(mc_h);
    auto* mc_b = new QLabel(QStringLiteral("NoENC:%1 | NonNorth:%2\nErr:%3 Wrn:%4")
                                .arg(mob_report.no_enc_case_count)
                                .arg(mob_report.non_north_up_count)
                                .arg(mob_report.invalid_count)
                                .arg(mob_report.warning_count));
    mc_b->setWordWrap(true);
    mc_b->setStyleSheet(QStringLiteral("font-size: 9px;"));
    mc_l->addWidget(mc_b);
    mob_cards_layout->addWidget(meta_card);
    auto* det_card = new QFrame;
    det_card->setObjectName(QStringLiteral("mob_card"));
    auto* dc_l = new QVBoxLayout(det_card);
    dc_l->setContentsMargins(6, 5, 6, 5);
    dc_l->setSpacing(3);
    auto* dc_h = new QLabel(QStringLiteral("Cases & Diagnostics"));
    dc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    dc_l->addWidget(dc_h);
    auto split_camel = [](const std::string& raw) -> QString {
      QString out;
      for (size_t ci = 0; ci < raw.size(); ++ci) {
        const char ch = raw[ci];
        if (ci > 0 && ch >= 'A' && ch <= 'Z' &&
            raw[ci - 1] >= 'a' && raw[ci - 1] <= 'z') {
          out.append(QLatin1Char(' '));
        }
        out.append(QLatin1Char(ch));
      }
      out.replace(QLatin1Char('_'), QLatin1Char(' '));
      return out;
    };
    const int max_r_rows = std::min(static_cast<int>(mob_report.results.size()), 4);
    const int max_iss_rows = std::min(static_cast<int>(mob_report.issues.size()), 4);
    auto* tbl = new QTableWidget(max_r_rows + max_iss_rows, 4);
    tbl->setHorizontalHeaderLabels(
        {QStringLiteral("Case"), QStringLiteral("Mode"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->setTextElideMode(Qt::ElideNone);
    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    tbl->setColumnWidth(1, 88);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    int row = 0;
    int rows_h = 0;
    for (int idx = 0; idx < max_r_rows; ++idx) {
      const auto& r = mob_report.results[idx];
      QString cshort = split_camel(r.case_id);
      QString mode = QStringLiteral("%1 / %2")
                         .arg(QString::fromLatin1(s100::mob_orientation_name(r.orientation)))
                         .arg(r.motion_mode == s100::MobMotionMode::TrueMotion ? QStringLiteral("TM") : QStringLiteral("RM"));
      QString detail = QStringLiteral("1:%1k %2 %3mm")
                           .arg(r.display_scale_den / 1000)
                           .arg(r.effective_bar == s100::MobBarKind::ScaleBar ? QStringLiteral("Scale") : QStringLiteral("Lat"))
                           .arg(r.bar_left_margin_mm, 0, 'f', 1);
      QString st = r.no_enc_warning ? QStringLiteral("NE")
                   : (r.at_80k_boundary ? QStringLiteral("80K") : QStringLiteral("OK"));
      tbl->setItem(row, 0, new QTableWidgetItem(cshort));
      tbl->setItem(row, 1, new QTableWidgetItem(mode));
      tbl->setItem(row, 2, new QTableWidgetItem(detail));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 38);
      rows_h += 38;
      ++row;
    }
    for (int idx = 0; idx < max_iss_rows; ++idx) {
      const auto& iss = mob_report.issues[idx];
      const QString st = (iss.severity == s100::MobIssueSeverity::Invalid)
                             ? QStringLiteral("ERR")
                             : QStringLiteral("WRN");
      tbl->setItem(row, 0, new QTableWidgetItem(QStringLiteral("DG")));
      tbl->setItem(row, 1, new QTableWidgetItem(split_camel(iss.subject)));
      tbl->setItem(row, 2, new QTableWidgetItem(split_camel(iss.code)));
      tbl->setItem(row, 3, new QTableWidgetItem(st));
      tbl->setRowHeight(row, 44);
      rows_h += 44;
      ++row;
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    dc_l->addWidget(tbl);
    mob_cards_layout->addWidget(det_card);
    mob_cards_layout->addStretch(1);
    style_mob_panel();
  };
  auto relayout_mob_split = [split, layer_list, mob_panel]() {
    if (!mob_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 260 : 0;
    const int rw = mob_panel->maximumWidth() < 10000 ? mob_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int p_idx = split->indexOf(mob_panel);
      if (p_idx >= 0 && p_idx < sizes.size()) sizes[p_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(mob_close, &QPushButton::clicked, mob_panel,
                   [mob_panel]() { mob_panel->setVisible(false); });
  auto* mob_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+2")), &win);
  QObject::connect(mob_shortcut, &QShortcut::activated, mob_panel,
                   [mob_panel, refresh_mob_panel, relayout_mob_split, split]() {
                     const bool show = !mob_panel->isVisible();
                     if (show) refresh_mob_panel();
                     mob_panel->setVisible(show);
                     if (show) {
                       relayout_mob_split();
                       QTimer::singleShot(0, split, relayout_mob_split);
                     }
                   });
  auto style_srl_panel = [&palette_name, srl_panel, srl_scroll, srl_container]() {
    QString bg = QStringLiteral("#f6f8fa");
    QString card_bg = QStringLiteral("#ffffff");
    QString tbl_bg = QStringLiteral("#ffffff");
    QString hdr_bg = QStringLiteral("#eef2f6");
    QString fg = QStringLiteral("#1c2430");
    QString border = QStringLiteral("#cfd8e3");
    if (palette_name.compare(QStringLiteral("Night"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#101419");
      card_bg = QStringLiteral("#161c23");
      tbl_bg = QStringLiteral("#141920");
      hdr_bg = QStringLiteral("#1e2630");
      fg = QStringLiteral("#c4cdd8");
      border = QStringLiteral("#2c3745");
    } else if (palette_name.compare(QStringLiteral("Dusk"), Qt::CaseInsensitive) == 0) {
      bg = QStringLiteral("#242c35");
      card_bg = QStringLiteral("#2c3642");
      tbl_bg = QStringLiteral("#28313c");
      hdr_bg = QStringLiteral("#333f4d");
      fg = QStringLiteral("#d5dde7");
      border = QStringLiteral("#455365");
    }
    const QString qss = QStringLiteral(
        "#srl_panel { background-color: %1; color: %5; }"
        "#srl_panel QLabel { color: %5; background: transparent; }"
        "#srl_panel QPushButton { background-color: %2; color: %5; border: 1px solid %6; }"
        "#srl_panel QScrollArea, #srl_panel QScrollArea > QWidget > QWidget { background-color: %1; }"
        "#srl_panel QFrame#srl_card { background-color: %2; border: 1px solid %6; border-radius: 3px; }"
        "#srl_panel QTableWidget { background-color: %3; color: %5; gridline-color: %6; border: 1px solid %6; font-size: 9px; }"
        "#srl_panel QHeaderView::section { background-color: %4; color: %5; border: 1px solid %6; padding: 2px; font-size: 9px; }")
        .arg(bg, card_bg, tbl_bg, hdr_bg, fg, border);
    srl_panel->setStyleSheet(qss);
    QPalette spal = srl_panel->palette();
    spal.setColor(QPalette::Window, QColor(bg));
    spal.setColor(QPalette::Base, QColor(tbl_bg));
    spal.setColor(QPalette::AlternateBase, QColor(card_bg));
    spal.setColor(QPalette::Button, QColor(card_bg));
    spal.setColor(QPalette::WindowText, QColor(fg));
    spal.setColor(QPalette::Text, QColor(fg));
    spal.setColor(QPalette::ButtonText, QColor(fg));
    srl_panel->setPalette(spal);
    srl_panel->setAutoFillBackground(true);
    srl_scroll->setPalette(spal);
    srl_scroll->setAutoFillBackground(true);
    if (srl_scroll->viewport()) {
      srl_scroll->viewport()->setPalette(spal);
      srl_scroll->viewport()->setAutoFillBackground(true);
    }
    srl_container->setPalette(spal);
    srl_container->setAutoFillBackground(true);
    QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"));
    if (fusion) srl_panel->setStyle(fusion);
    for (QWidget* w : srl_panel->findChildren<QWidget*>()) {
      w->setPalette(spal);
      if (fusion) w->setStyle(fusion);
    }
  };
  auto refresh_srl_panel = [&srl_scenario, &srl_report, &srl_loaded, srl_summary, srl_cards_layout, style_srl_panel]() {
    if (!srl_loaded) {
      srl_scenario = s100::builtin_s164_symbols_redraw_legend_scenario();
      srl_report = s100::evaluate_symbols_redraw_legend(srl_scenario);
      srl_loaded = true;
    }
    while (QLayoutItem* item = srl_cards_layout->takeAt(0)) {
      if (QWidget* w = item->widget()) w->deleteLater();
      delete item;
    }
    const QString vstr = QString::fromLatin1(s100::srl_verdict_name(srl_report.verdict)).toUpper();
    srl_summary->setText(QStringLiteral("Verdict: %1 | Sym:%2 Txt:%3 Rdr:%4 Leg:%5")
                             .arg(vstr)
                             .arg(srl_report.symbol_check_count)
                             .arg(srl_report.text_check_count)
                             .arg(srl_report.redraw_check_count)
                             .arg(srl_report.legend_check_count));
    auto* meta_card = new QFrame;
    meta_card->setObjectName(QStringLiteral("srl_card"));
    auto* mc_l = new QVBoxLayout(meta_card);
    mc_l->setContentsMargins(6, 5, 6, 5);
    mc_l->setSpacing(2);
    auto* mc_h = new QLabel(QStringLiteral("Audit Summary"));
    mc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    mc_l->addWidget(mc_h);
    auto* mc_b = new QLabel(QStringLiteral("SlowRdr:%1 | DualContour:%2\nErr:%3 Wrn:%4")
                                .arg(srl_report.slow_redraw_informed_count)
                                .arg(srl_report.dual_contour_legend_count)
                                .arg(srl_report.invalid_count)
                                .arg(srl_report.warning_count));
    mc_b->setWordWrap(true);
    mc_b->setStyleSheet(QStringLiteral("font-size: 9px;"));
    mc_l->addWidget(mc_b);
    srl_cards_layout->addWidget(meta_card);
    auto* det_card = new QFrame;
    det_card->setObjectName(QStringLiteral("srl_card"));
    auto* dc_l = new QVBoxLayout(det_card);
    dc_l->setContentsMargins(6, 5, 6, 5);
    dc_l->setSpacing(3);
    auto* dc_h = new QLabel(QStringLiteral("Checks & Diagnostics"));
    dc_h->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 10px;"));
    dc_l->addWidget(dc_h);
    auto split_camel = [](const std::string& raw) -> QString {
      QString out;
      for (size_t ci = 0; ci < raw.size(); ++ci) {
        const char ch = raw[ci];
        if (ci > 0 && ch >= 'A' && ch <= 'Z' &&
            raw[ci - 1] >= 'a' && raw[ci - 1] <= 'z') {
          out.append(QLatin1Char(' '));
        }
        out.append(QLatin1Char(ch));
      }
      out.replace(QLatin1Char('_'), QLatin1Char(' '));
      return out;
    };
    struct RowItem { QString col0; QString col1; QString col2; QString col3; int h; };
    std::vector<RowItem> rows;
    if (!srl_scenario.symbol_checks.empty()) {
      const auto& sc = srl_scenario.symbol_checks.front();
      rows.push_back({QStringLiteral("SYM"), split_camel(sc.symbol_name),
                      QStringLiteral("%1mm %2px").arg(sc.rendered_mm, 0, 'f', 1).arg(sc.height_px),
                      QStringLiteral("OK"), 36});
    }
    if (!srl_scenario.text_checks.empty()) {
      const auto& tc = srl_scenario.text_checks.front();
      rows.push_back({QStringLiteral("TXT"), split_camel(tc.surface),
                      QStringLiteral("%1mm @ %2m").arg(tc.uppercase_mm, 0, 'f', 1).arg(tc.viewing_distance_m, 0, 'f', 1),
                      QStringLiteral("OK"), 36});
    }
    if (!srl_scenario.redraw_checks.empty()) {
      const auto& rc = srl_scenario.redraw_checks.front();
      rows.push_back({QStringLiteral("RDR"), split_camel(rc.check_id),
                      QStringLiteral("%1s %2").arg(rc.redraw_s, 0, 'f', 1).arg(rc.is_heavy_area ? QStringLiteral("Dense") : QStringLiteral("Norm")),
                      rc.redraw_s > 5.0 ? QStringLiteral("WRN") : QStringLiteral("OK"), 36});
    }
    if (!srl_scenario.legend_checks.empty()) {
      const auto& lc = srl_scenario.legend_checks.front();
      rows.push_back({QStringLiteral("LEG"), QString::fromStdString(lc.horizontal_datum),
                      QStringLiteral("%1m/%2m %3").arg(lc.selected_safety_contour_m, 0, 'f', 0).arg(lc.displayed_safety_contour_m, 0, 'f', 0).arg(QString::fromStdString(lc.catzoc_indicator)),
                      QStringLiteral("OK"), 36});
    }
    const int max_iss_rows = std::min(static_cast<int>(srl_report.issues.size()), 4);
    for (int idx = 0; idx < max_iss_rows; ++idx) {
      const auto& iss = srl_report.issues[idx];
      const QString st = (iss.severity == s100::SrlIssueSeverity::Invalid)
                             ? QStringLiteral("ERR")
                             : QStringLiteral("WRN");
      rows.push_back({QStringLiteral("DG"), split_camel(iss.subject), split_camel(iss.code), st, 44});
    }
    auto* tbl = new QTableWidget(static_cast<int>(rows.size()), 4);
    tbl->setHorizontalHeaderLabels(
        {QStringLiteral("Kind"), QStringLiteral("Subject"), QStringLiteral("Detail"), QStringLiteral("St")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionMode(QAbstractItemView::NoSelection);
    tbl->setWordWrap(true);
    tbl->setTextElideMode(Qt::ElideNone);
    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    tbl->setColumnWidth(1, 88);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tbl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    int rows_h = 0;
    for (int r = 0; r < static_cast<int>(rows.size()); ++r) {
      tbl->setItem(r, 0, new QTableWidgetItem(rows[r].col0));
      tbl->setItem(r, 1, new QTableWidgetItem(rows[r].col1));
      tbl->setItem(r, 2, new QTableWidgetItem(rows[r].col2));
      tbl->setItem(r, 3, new QTableWidgetItem(rows[r].col3));
      tbl->setRowHeight(r, rows[r].h);
      rows_h += rows[r].h;
    }
    tbl->setFixedHeight(24 + rows_h + 10);
    dc_l->addWidget(tbl);
    srl_cards_layout->addWidget(det_card);
    srl_cards_layout->addStretch(1);
    style_srl_panel();
  };
  auto relayout_srl_split = [split, layer_list, srl_panel]() {
    if (!srl_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1280;
    const int lw = layer_list->isVisible() ? 260 : 0;
    const int rw = srl_panel->maximumWidth() < 10000 ? srl_panel->maximumWidth() : 320;
    const int cw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (split->count() >= 2) {
      sizes[0] = lw;
      sizes[1] = cw;
      const int p_idx = split->indexOf(srl_panel);
      if (p_idx >= 0 && p_idx < sizes.size()) sizes[p_idx] = rw;
      split->setSizes(sizes);
    }
  };
  QObject::connect(srl_close, &QPushButton::clicked, srl_panel,
                   [srl_panel]() { srl_panel->setVisible(false); });
  auto* srl_shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+3")), &win);
  QObject::connect(srl_shortcut, &QShortcut::activated, srl_panel,
                   [srl_panel, refresh_srl_panel, relayout_srl_split, split]() {
                     const bool show = !srl_panel->isVisible();
                     if (show) refresh_srl_panel();
                     srl_panel->setVisible(show);
                     if (show) {
                       relayout_srl_split();
                       QTimer::singleShot(0, split, relayout_srl_split);
                     }
                   });
  auto* gi_shortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_G), &win);
  QObject::connect(gi_shortcut, &QShortcut::activated, gi_panel,
                   [gi_panel, map, refresh_gi_panel]() {
                     const bool show = !gi_panel->isVisible();
                     map->setGraphicalIndexEnabled(show);
                     if (show) {
                       map->rebuildGraphicalIndex();
                       refresh_gi_panel();
                     }
                     gi_panel->setVisible(show);
                   });

  QObject::connect(navwarn_close, &QPushButton::clicked, navwarn_panel,
                   [navwarn_panel]() { navwarn_panel->setVisible(false); });
  auto* navwarn_shortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_W), &win);
  QObject::connect(navwarn_shortcut, &QShortcut::activated, navwarn_panel,
                   [navwarn_panel]() { navwarn_panel->setVisible(!navwarn_panel->isVisible()); });
  map->setNavWarnListCallback([navwarn_text](const std::string& txt) {
    navwarn_text->setPlainText(QString::fromStdString(txt));
  });

  QObject::connect(pick_close, &QPushButton::clicked, map, [map, pick_panel]() {
    pick_panel->setVisible(false);
    map->clearSysdbPickMarker();
  });
  map->setPickReportCallback([pick_panel, pick_text](const s100::SysdbPickReport& rep) {
    pick_text->setPlainText(QString::fromStdString(rep.format_plain_text()));
    pick_panel->setVisible(true);
  });
  layout->addWidget(bar_wrap);
  layout->addWidget(split, 1);
  win.setCentralWidget(central);
  map->setStatusCallback([&](const QString& s) { win.statusBar()->showMessage(s); });
  map->setTextCollisionEnabled(text_collision);
  if (!dump_text_boxes.isEmpty()) map->setDumpTextBoxesPath(dump_text_boxes.toStdString());
  if (have_view_scale) map->setViewScaleOverride(view_scale_denom);
  map->setIgnoreScaleMinimum(ignore_scamin);
  map->setOverlayVisibility(cli_overlay_vis);
  map->setEscEnabled(cli_esc_enabled);
  map->setEscSafetyContourMeters(cli_safety_contour_m);
  map->setImoElementsEnabled(cli_imo_elements);
  map->setGraticuleEnabled(cli_graticule);
  map->setLegendPositionOverride(cli_legend_pos);
  map->setLegendExpanded(cli_legend_expand);
  if (cli_wla_mode == s100::WlaMode::Option1SingleTime) {
    map->setWlaSingleTime(cli_wla_time.toStdString());
  } else if (cli_wla_mode == s100::WlaMode::Option2Period) {
    map->setWlaPeriod(cli_wla_from.toStdString(), cli_wla_to.toStdString());
  } else {
    map->setWlaOff();
  }
  if (s104_frame >= 0 || !s104_time.isEmpty()) map->setSysdbS104TimeOptions(s104_frame, s104_time.toStdString());
  if (s111_frame >= 0 || !s111_time.isEmpty()) map->setSysdbS111TimeOptions(s111_frame, s111_time.toStdString());
  QObject::connect(ov_s102_cb, &QCheckBox::toggled, map, [map](bool on) { map->setOverlayProductVisible(s100::ProductId::S102, on); });
  QObject::connect(ov_s104_cb, &QCheckBox::toggled, map, [map](bool on) { map->setOverlayProductVisible(s100::ProductId::S104, on); });
  QObject::connect(ov_s111_cb, &QCheckBox::toggled, map, [map](bool on) { map->setOverlayProductVisible(s100::ProductId::S111, on); });
  QObject::connect(ov_s124_cb, &QCheckBox::toggled, map, [map](bool on) { map->setOverlayProductVisible(s100::ProductId::S124, on); });
  QObject::connect(esc_cb, &QCheckBox::toggled, map, [map](bool on) { map->setEscEnabled(on); });
  QObject::connect(esc_spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), map,
                   [map](double v) { map->setEscSafetyContourMeters(v); });
  auto apply_wla_ui = [map, wla_mode_box, wla_t1_edit, wla_t2_edit]() {
    const int idx = wla_mode_box->currentIndex();
    wla_t1_edit->setVisible(wla_mode_box->isVisible() && idx != 0);
    wla_t2_edit->setVisible(wla_mode_box->isVisible() && idx == 2);
    if (idx == 0) {
      map->setWlaOff();
    } else if (idx == 1) {
      map->setWlaSingleTime(wla_t1_edit->text().trimmed().toStdString());
    } else if (idx == 2) {
      map->setWlaPeriod(wla_t1_edit->text().trimmed().toStdString(),
                        wla_t2_edit->text().trimmed().toStdString());
    }
  };
  QObject::connect(wla_mode_box, QOverload<int>::of(&QComboBox::currentIndexChanged), map,
                   [apply_wla_ui](int) { apply_wla_ui(); });
  QObject::connect(wla_t1_edit, &QLineEdit::editingFinished, map, apply_wla_ui);
  QObject::connect(wla_t2_edit, &QLineEdit::editingFinished, map, apply_wla_ui);
  if (!hide_vg.isEmpty()) {
    std::set<std::string> hvg{"13031", "90022"};
    for (const QString& part : hide_vg.split(',', Qt::SkipEmptyParts)) {
      const QString trimmed = part.trimmed();
      if (!trimmed.isEmpty()) hvg.insert(trimmed.toStdString());
    }
    map->set_hidden_viewing_groups(std::move(hvg));
  }
  map->setViewingDate(cli_viewing_date);
  map->setReferenceDate(cli_ref_date);
  if (seen_display_time) map->setDisplayTimeIso(cli_display_time_arg.toStdString());
  map->setS111Rmax(cli_s111_rmax);
  map->setNavWarnSortKey(cli_navwarn_sort);
  for (const auto& [wid, rel] : cli_navwarn_tags) {
    map->setNavWarnRelevance(wid, rel);
  }
  if (!cli_navwarn_select.isEmpty()) {
    map->setSelectedNavWarnId(cli_navwarn_select.toStdString());
  }
  if (cli_highlight_dd_on) map->setHighlightDateDependent(true);
  else if (cli_highlight_dd_off) map->setHighlightDateDependent(false);

  // Anti-widening interactive Viewing Date / Highlight Date Dependent modal dialog (Ctrl+D).
  auto* view_date_act = new QAction(QStringLiteral("Viewing Date..."), &win);
  view_date_act->setShortcut(QKeySequence(QStringLiteral("Ctrl+D")));
  win.addAction(view_date_act);
  QObject::connect(view_date_act, &QAction::triggered, &win, [&win, map]() {
    QDialog dlg(&win);
    dlg.setWindowTitle(QStringLiteral("Viewing Date (S-98 §12.9)"));
    auto* form = new QFormLayout(&dlg);
    auto* mode_cb = new QComboBox(&dlg);
    mode_cb->addItems({QStringLiteral("Disabled (All)"), QStringLiteral("Single Date"), QStringLiteral("Date Range")});
    const auto cur = map->viewingDate();
    if (cur.mode == s100::ViewingDateSpec::Mode::SingleDate) mode_cb->setCurrentIndex(1);
    else if (cur.mode == s100::ViewingDateSpec::Mode::DateRange) mode_cb->setCurrentIndex(2);
    auto fmt_iso = [](const s100::CalendarDate& d) {
      return d.valid() ? QString::asprintf("%04d-%02d-%02d", d.year, d.month, d.day) : QString();
    };
    auto* start_edit = new QLineEdit(fmt_iso(cur.start.valid() ? cur.start : map->referenceDate()), &dlg);
    auto* end_edit = new QLineEdit(fmt_iso(cur.end.valid() ? cur.end : map->referenceDate()), &dlg);
    auto* hl_cb = new QCheckBox(QStringLiteral("Highlight date dependent (CHDATD01 / VG 90022)"), &dlg);
    hl_cb->setChecked(map->highlightDateDependent());
    form->addRow(QStringLiteral("Mode:"), mode_cb);
    form->addRow(QStringLiteral("Start (YYYY-MM-DD):"), start_edit);
    form->addRow(QStringLiteral("End (YYYY-MM-DD):"), end_edit);
    form->addRow(hl_cb);
    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(btns);
    QObject::connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() == QDialog::Accepted) {
      const int idx = mode_cb->currentIndex();
      if (idx == 0) {
        map->setViewingDate(s100::ViewingDateSpec::disabled());
      } else {
        s100::CalendarDate s_dt{}, e_dt{};
        if (s100::parse_iso_date(start_edit->text().trimmed().toStdString(), s_dt)) {
          if (idx == 1) {
            map->setViewingDate(s100::ViewingDateSpec::single(s_dt));
          } else if (s100::parse_iso_date(end_edit->text().trimmed().toStdString(), e_dt) && !(e_dt < s_dt)) {
            map->setViewingDate(s100::ViewingDateSpec::range(s_dt, e_dt));
          }
        }
      }
      map->setHighlightDateDependent(hl_cb->isChecked());
    }
  });

  if (powerup.overall == s100::PowerUpSeverity::Block) {
    win.statusBar()->showMessage(QStringLiteral("POWERUP BLOCK"));
  } else if (powerup.overall == s100::PowerUpSeverity::Warn) {
    win.statusBar()->showMessage(QStringLiteral("POWERUP WARN: display_check_stub"));
  }

  // FC / PC are product-level: load once per session. Context lives outside Dataset.
  s100::FeatureCatalogue fc;
  s100::PortrayalCatalogue pc;
  std::string fc_err, pc_err;
  bool have_fc = !fc_path.isEmpty() &&
                       s100::load_feature_catalogue(fc_path.toStdString(), fc, &fc_err);
  bool have_pc = !pc_path.isEmpty() &&
                       s100::load_portrayal_catalogue(pc_path.toStdString(), pc, &pc_err);

  // Colour profile path (official XML; catalogues untouched). Palette name selects which
  // Day/Dusk/Night sRGB table is used for token→RGB at paint time — portray runs once.
  fs::path color_profile_xml;
  ColorPalette palette;
  QString pal_err;
  if (have_pc) {
    color_profile_xml = pc.root / "ColorProfiles" / "colorProfile.xml";
    if (!pc.color_profiles.empty() && !pc.color_profiles.front().file_name.empty())
      color_profile_xml = pc.root / "ColorProfiles" / pc.color_profiles.front().file_name;
    if (!load_palette(color_profile_xml, palette_name, palette, &pal_err))
      std::fprintf(stderr, "colour profile: %s\n", pal_err.toUtf8().constData());
  }

  auto apply_palette = [&](const QString& name) {
    if (!have_pc || color_profile_xml.empty()) return;
    ColorPalette next;
    QString err;
    if (!load_palette(color_profile_xml, name, next, &err)) {
      std::fprintf(stderr, "colour profile: %s\n", err.toUtf8().constData());
      return;
    }
    palette = std::move(next);
    palette_name = name;
    map->setPalette(palette);  // remaps SVG/cache; does not re-portray
    map->setUpdateReviewPaletteName(palette_name.toStdString());
    map->setCalibrationPaletteName(palette_name.toStdString());
    map->setGraphicalIndexPaletteName(palette_name.toStdString());
    auto style_pick = [&](const ColorPalette& pal) {
      const QColor bg = pal.by_token.contains(QStringLiteral("UIBCK"))
                            ? pal.get("UIBCK")
                            : pal.get("NODTA", QColor(240, 242, 245));
      const QColor fg = pal.by_token.contains(QStringLiteral("CHBLK"))
                            ? pal.get("CHBLK")
                            : pal.get("UINFD", QColor(25, 25, 25));
      const QColor bd = pal.by_token.contains(QStringLiteral("UIBDR"))
                            ? pal.get("UIBDR")
                            : pal.get("CHGRD", QColor(120, 130, 140));
      const QString ss = QString(
          "QWidget { background-color: %1; color: %2; }"
          "QPlainTextEdit { background-color: %1; color: %2; border: 1px solid %3; font-family: monospace; font-size: 9pt; }"
          "QPushButton { background-color: %1; color: %2; border: 1px solid %3; padding: 0px; }"
          "QLabel { background-color: transparent; color: %2; font-weight: bold; }"
          "QCheckBox { background-color: %1; color: %2; spacing: 4px; }"
          "QCheckBox::indicator { width: 12px; height: 12px; background-color: %1; border: 1px solid %3; }"
          "QCheckBox::indicator:checked { background-color: %3; border: 1px solid %2; }"
          "QScrollBar:vertical { background-color: %1; width: 10px; margin: 0px; border: 1px solid %3; }"
          "QScrollBar::handle:vertical { background-color: %3; min-height: 20px; }"
          "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; background: none; border: none; }"
          "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background-color: %1; }"
          "QScrollBar:horizontal { background-color: %1; height: 10px; margin: 0px; border: 1px solid %3; }"
          "QScrollBar::handle:horizontal { background-color: %3; min-width: 20px; }"
          "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0px; background: none; border: none; }"
          "QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background-color: %1; }")
          .arg(bg.name(), fg.name(), bd.name());
      pick_panel->setStyleSheet(ss);
      navwarn_panel->setStyleSheet(ss);
      ur_panel->setStyleSheet(ss);
      gi_panel->setStyleSheet(QStringLiteral("#gi_panel { background-color: %1; }").arg(bg.name()) + ss);
      {
        QPalette gpal = gi_panel->palette();
        gpal.setColor(QPalette::Window, bg);
        gpal.setColor(QPalette::Base, bg);
        gpal.setColor(QPalette::AlternateBase, bg);
        gpal.setColor(QPalette::Button, bg);
        gpal.setColor(QPalette::WindowText, fg);
        gpal.setColor(QPalette::Text, fg);
        gpal.setColor(QPalette::ButtonText, fg);
        gi_panel->setPalette(gpal);
        gi_text->setPalette(gpal);
        gi_text->viewport()->setPalette(gpal);
        gi_text->viewport()->setAutoFillBackground(true);
        for (QWidget* w : gi_panel->findChildren<QWidget*>()) {
          w->setPalette(gpal);
        }
      }
      alert_panel->setStyleSheet(QStringLiteral("#alert_panel { background-color: %1; }").arg(bg.name()) + ss);
      {
        QPalette apal = alert_panel->palette();
        apal.setColor(QPalette::Window, bg);
        apal.setColor(QPalette::Base, bg);
        apal.setColor(QPalette::AlternateBase, bg);
        apal.setColor(QPalette::Button, bg);
        apal.setColor(QPalette::WindowText, fg);
        apal.setColor(QPalette::Text, fg);
        apal.setColor(QPalette::ButtonText, fg);
        alert_panel->setPalette(apal);
        alert_text->setPalette(apal);
        alert_text->viewport()->setPalette(apal);
        alert_text->viewport()->setAutoFillBackground(true);
        for (QWidget* w : alert_panel->findChildren<QWidget*>()) {
          w->setPalette(apal);
        }
      }
      cal_panel->setStyleSheet(QStringLiteral("#cal_panel { background-color: %1; }").arg(bg.name()) + ss);
      {
        QPalette cpal = cal_panel->palette();
        cpal.setColor(QPalette::Window, bg);
        cpal.setColor(QPalette::Base, bg);
        cpal.setColor(QPalette::AlternateBase, bg);
        cpal.setColor(QPalette::Button, bg);
        cpal.setColor(QPalette::WindowText, fg);
        cpal.setColor(QPalette::Text, fg);
        cpal.setColor(QPalette::ButtonText, fg);
        cal_panel->setPalette(cpal);
        cal_text->setPalette(cpal);
        cal_text->viewport()->setPalette(cpal);
        cal_text->viewport()->setAutoFillBackground(true);
        for (QWidget* w : cal_panel->findChildren<QWidget*>()) {
          w->setPalette(cpal);
        }
      }
      map->setCalibrationPaletteName(name.toStdString());
      if (cal_panel->isVisible()) {
        refresh_cal_panel();
      }
      sf_panel->setStyleSheet(QStringLiteral("#sf_panel { background-color: %1; }").arg(bg.name()) + ss);
      {
        QPalette spal = sf_panel->palette();
        spal.setColor(QPalette::Window, bg);
        spal.setColor(QPalette::Base, bg);
        spal.setColor(QPalette::AlternateBase, bg);
        spal.setColor(QPalette::Button, bg);
        spal.setColor(QPalette::WindowText, fg);
        spal.setColor(QPalette::Text, fg);
        spal.setColor(QPalette::ButtonText, fg);
        sf_panel->setPalette(spal);
        sf_text->setPalette(spal);
        sf_text->viewport()->setPalette(spal);
        sf_text->viewport()->setAutoFillBackground(true);
        for (QWidget* w : sf_panel->findChildren<QWidget*>()) {
          w->setPalette(spal);
        }
      }
      if (sf_panel->isVisible()) {
        refresh_sf_panel();
      }
      style_ts_panel();
      if (ts_panel->isVisible()) {
        refresh_ts_panel();
      }
      style_cat_panel();
      if (cat_panel->isVisible()) {
        refresh_cat_panel();
      }
      style_ctx_panel();
      if (ctx_panel->isVisible()) {
        refresh_ctx_panel();
      }
      style_ovl_panel();
      if (ovl_panel->isVisible()) {
        refresh_ovl_panel();
      }
      style_prj_panel();
      if (prj_panel->isVisible()) {
        refresh_prj_panel();
      }
      style_df_panel();
      if (df_panel->isVisible()) {
        refresh_df_panel();
      }
      style_lang_panel();
      if (lang_panel->isVisible()) {
        refresh_lang_panel();
      }
      style_op_panel();
      if (op_panel->isVisible()) {
        refresh_op_panel();
      }
      style_dl_panel();
      if (dl_panel->isVisible()) {
        refresh_dl_panel();
      }
      style_pg_panel();
      if (pg_panel->isVisible()) {
        refresh_pg_panel();
      }
      style_wlar_panel();
      if (wlar_panel->isVisible()) {
        refresh_wlar_panel();
      }
      style_cae_panel();
      if (cae_panel->isVisible()) {
        refresh_cae_panel();
      }
      style_isse_panel();
      if (isse_panel->isVisible()) {
        refresh_isse_panel();
      }
      style_ct_panel();
      if (ct_panel->isVisible()) {
        refresh_ct_panel();
      }
      style_pd_panel();
      if (pd_panel->isVisible()) {
        refresh_pd_panel();
      }
      style_mu_panel();
      if (mu_panel->isVisible()) {
        refresh_mu_panel();
      }
      style_dc_panel();
      if (dc_panel->isVisible()) {
        refresh_dc_panel();
      }
      style_du_panel();
      if (du_panel->isVisible()) {
        refresh_du_panel();
      }
      style_ic_panel();
      if (ic_panel->isVisible()) {
        refresh_ic_panel();
      }
      style_lp_panel();
      if (lp_panel->isVisible()) {
        refresh_lp_panel();
      }
      style_odx_panel();
      if (odx_panel->isVisible()) {
        refresh_odx_panel();
      }
      style_dq_panel();
      if (dq_panel->isVisible()) {
        refresh_dq_panel();
      }
      style_crs_panel();
      if (crs_panel->isVisible()) {
        refresh_crs_panel();
      }
      style_permit_panel();
      if (permit_panel->isVisible()) {
        refresh_permit_panel();
      }
      style_gml_panel();
      if (gml_panel->isVisible()) {
        refresh_gml_panel();
      }
      style_im_panel();
      if (im_panel->isVisible()) {
        refresh_im_panel();
      }
      style_cm_panel();
      if (cm_panel->isVisible()) {
        refresh_cm_panel();
      }
      style_sp_panel();
      if (sp_panel->isVisible()) {
        refresh_sp_panel();
      }
      style_gfm_panel();
      if (gfm_panel->isVisible()) {
        refresh_gfm_panel();
      }
      style_igd_panel();
      if (igd_panel->isVisible()) {
        refresh_igd_panel();
      }
      style_csl_panel();
      if (csl_panel->isVisible()) {
        refresh_csl_panel();
      }
      style_ps_panel();
      if (ps_panel->isVisible()) {
        refresh_ps_panel();
      }
      style_re_panel();
      if (re_panel->isVisible()) {
        refresh_re_panel();
      }
      style_cd_panel();
      if (cd_panel->isVisible()) {
        refresh_cd_panel();
      }
      style_pr_panel();
      if (pr_panel->isVisible()) {
        refresh_pr_panel();
      }
      style_mp_panel();
      if (mp_panel->isVisible()) {
        refresh_mp_panel();
      }
      style_hp_panel();
      if (hp_panel->isVisible()) {
        refresh_hp_panel();
      }
      style_ga_panel();
      if (ga_panel->isVisible()) {
        refresh_ga_panel();
      }
      style_if_panel();
      if (if_panel->isVisible()) {
        refresh_if_panel();
      }
      style_ls_panel();
      if (ls_panel->isVisible()) {
        refresh_ls_panel();
      }
      style_pl_panel();
      if (pl_panel->isVisible()) {
        refresh_pl_panel();
      }
      style_sc_panel();
      if (sc_panel->isVisible()) {
        refresh_sc_panel();
      }
      style_scd_panel();
      if (scd_panel->isVisible()) {
        refresh_scd_panel();
      }
      style_dft_panel();
      if (dft_panel->isVisible()) {
        refresh_dft_panel();
      }
      map->setGraphicalIndexPaletteName(name.toStdString());
      usr_panel->setStyleSheet(ss);
      legend_panel->setStyleSheet(ss);
    };
    style_pick(palette);
  };
  // Apply initial palette styling to Pick Report panel (Day/Dusk/Night).
  {
    const QColor bg = palette.by_token.contains(QStringLiteral("UIBCK"))
                          ? palette.get("UIBCK")
                          : palette.get("NODTA", QColor(240, 242, 245));
    const QColor fg = palette.by_token.contains(QStringLiteral("CHBLK"))
                          ? palette.get("CHBLK")
                          : palette.get("UINFD", QColor(25, 25, 25));
    const QColor bd = palette.by_token.contains(QStringLiteral("UIBDR"))
                          ? palette.get("UIBDR")
                          : palette.get("CHGRD", QColor(120, 130, 140));
    const QString panel_ss = QString(
        "QWidget { background-color: %1; color: %2; }"
        "QPlainTextEdit { background-color: %1; color: %2; border: 1px solid %3; font-family: monospace; font-size: 9pt; }"
        "QPushButton { background-color: %1; color: %2; border: 1px solid %3; padding: 0px; }"
        "QLabel { background-color: transparent; color: %2; font-weight: bold; }"
        "QCheckBox { background-color: %1; color: %2; spacing: 4px; }"
        "QCheckBox::indicator { width: 12px; height: 12px; background-color: %1; border: 1px solid %3; }"
        "QCheckBox::indicator:checked { background-color: %3; border: 1px solid %2; }"
        "QScrollBar:vertical { background-color: %1; width: 10px; margin: 0px; border: 1px solid %3; }"
        "QScrollBar::handle:vertical { background-color: %3; min-height: 20px; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; background: none; border: none; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background-color: %1; }"
        "QScrollBar:horizontal { background-color: %1; height: 10px; margin: 0px; border: 1px solid %3; }"
        "QScrollBar::handle:horizontal { background-color: %3; min-width: 20px; }"
        "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0px; background: none; border: none; }"
        "QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background-color: %1; }")
        .arg(bg.name(), fg.name(), bd.name());
    pick_panel->setStyleSheet(panel_ss);
    navwarn_panel->setStyleSheet(panel_ss);
    ur_panel->setStyleSheet(panel_ss);
    gi_panel->setStyleSheet(QStringLiteral("#gi_panel { background-color: %1; }").arg(bg.name()) + panel_ss);
    {
      QPalette gpal = gi_panel->palette();
      gpal.setColor(QPalette::Window, bg);
      gpal.setColor(QPalette::Base, bg);
      gpal.setColor(QPalette::AlternateBase, bg);
      gpal.setColor(QPalette::Button, bg);
      gpal.setColor(QPalette::WindowText, fg);
      gpal.setColor(QPalette::Text, fg);
      gpal.setColor(QPalette::ButtonText, fg);
      gi_panel->setPalette(gpal);
      gi_text->setPalette(gpal);
      gi_text->viewport()->setPalette(gpal);
      gi_text->viewport()->setAutoFillBackground(true);
      for (QWidget* w : gi_panel->findChildren<QWidget*>()) {
        w->setPalette(gpal);
      }
    }
    alert_panel->setStyleSheet(QStringLiteral("#alert_panel { background-color: %1; }").arg(bg.name()) + panel_ss);
    {
      QPalette apal = alert_panel->palette();
      apal.setColor(QPalette::Window, bg);
      apal.setColor(QPalette::Base, bg);
      apal.setColor(QPalette::AlternateBase, bg);
      apal.setColor(QPalette::Button, bg);
      apal.setColor(QPalette::WindowText, fg);
      apal.setColor(QPalette::Text, fg);
      apal.setColor(QPalette::ButtonText, fg);
      alert_panel->setPalette(apal);
      alert_text->setPalette(apal);
      alert_text->viewport()->setPalette(apal);
      alert_text->viewport()->setAutoFillBackground(true);
      for (QWidget* w : alert_panel->findChildren<QWidget*>()) {
        w->setPalette(apal);
      }
    }
    cal_panel->setStyleSheet(QStringLiteral("#cal_panel { background-color: %1; }").arg(bg.name()) + panel_ss);
    {
      QPalette cpal = cal_panel->palette();
      cpal.setColor(QPalette::Window, bg);
      cpal.setColor(QPalette::Base, bg);
      cpal.setColor(QPalette::AlternateBase, bg);
      cpal.setColor(QPalette::Button, bg);
      cpal.setColor(QPalette::WindowText, fg);
      cpal.setColor(QPalette::Text, fg);
      cpal.setColor(QPalette::ButtonText, fg);
      cal_panel->setPalette(cpal);
      cal_text->setPalette(cpal);
      cal_text->viewport()->setPalette(cpal);
      cal_text->viewport()->setAutoFillBackground(true);
      for (QWidget* w : cal_panel->findChildren<QWidget*>()) {
        w->setPalette(cpal);
      }
    }
    sf_panel->setStyleSheet(QStringLiteral("#sf_panel { background-color: %1; }").arg(bg.name()) + panel_ss);
    {
      QPalette spal = sf_panel->palette();
      spal.setColor(QPalette::Window, bg);
      spal.setColor(QPalette::Base, bg);
      spal.setColor(QPalette::AlternateBase, bg);
      spal.setColor(QPalette::Button, bg);
      spal.setColor(QPalette::WindowText, fg);
      spal.setColor(QPalette::Text, fg);
      spal.setColor(QPalette::ButtonText, fg);
      sf_panel->setPalette(spal);
      sf_text->setPalette(spal);
      sf_text->viewport()->setPalette(spal);
      sf_text->viewport()->setAutoFillBackground(true);
      for (QWidget* w : sf_panel->findChildren<QWidget*>()) {
        w->setPalette(spal);
      }
    }
    style_ts_panel();
    style_cat_panel();
    style_ctx_panel();
    style_ovl_panel();
    style_prj_panel();
    style_df_panel();
    style_lang_panel();
    style_op_panel();
    style_dl_panel();
    style_pg_panel();
    style_wlar_panel();
    style_cae_panel();
    style_isse_panel();
    style_ct_panel();
    style_pd_panel();
    style_mu_panel();
    style_dc_panel();
    style_du_panel();
    style_ic_panel();
    style_lp_panel();
    style_odx_panel();
    style_dq_panel();
    style_crs_panel();
    style_permit_panel();
    style_gml_panel();
    style_im_panel();
    style_cm_panel();
    style_sp_panel();
    style_gfm_panel();
    style_igd_panel();
    style_csl_panel();
    style_ps_panel();
    style_re_panel();
    style_cd_panel();
    style_pr_panel();
    style_mp_panel();
    style_hp_panel();
    style_ga_panel();
    style_if_panel();
    style_ls_panel();
    style_pl_panel();
    style_sc_panel();
    style_scd_panel();
    style_dft_panel();
    usr_panel->setStyleSheet(panel_ss);
    map->setUpdateReviewPaletteName(palette_name.toStdString());
    map->setGraphicalIndexPaletteName(palette_name.toStdString());
    legend_panel->setStyleSheet(panel_ss);
  }
  QObject::connect(palette_combo, &QComboBox::currentTextChanged, map, [&](const QString& name) {
    apply_palette(name);
  });

  auto refresh_list = [&]() {
    layer_list->blockSignals(true);
    layer_list->clear();
    const auto layers = map->activeLayers();
    if (!layers.empty()) {
      for (const auto& [code, li] : layers) {
        auto* item = new QListWidgetItem(QString("%1 (%2) — %3")
                                             .arg(QString::fromStdString(li.code))
                                             .arg(static_cast<qulonglong>(li.feature_count))
                                             .arg(QString::fromStdString(li.use_type)));
        item->setData(Qt::UserRole, QString::fromStdString(li.code));
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(map->visibility().is_visible(li) ? Qt::Checked : Qt::Unchecked);
        layer_list->addItem(item);
      }
    }
    layer_list->blockSignals(false);
  };

  auto use_toggle = [&](QCheckBox* box, const char* use) {
    QObject::connect(box, &QCheckBox::toggled, map, [&, use](bool on) {
      map->visibility().set_use_type(use, on);
      for (const auto& [code, li] : map->activeLayers())
        if (li.use_type == use) map->visibility().clear_layer_rule(code);
      refresh_list();
      map->update();
    });
  };
  use_toggle(geo, "geographic");
  use_toggle(meta, "meta");
  use_toggle(carto, "cartographic");
  QObject::connect(layer_list, &QListWidget::itemChanged, map, [map](QListWidgetItem* item) {
    map->visibility().set_layer(item->data(Qt::UserRole).toString().toStdString(),
                                item->checkState() == Qt::Checked);
    map->update();
  });

  auto apply_layer_csv_global = [&](const QString& csv, bool on) {
    for (const QString& part : csv.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
      const QString code = part.trimmed();
      if (!code.isEmpty()) map->visibility().set_layer(code.toStdString(), on);
    }
  };
  QObject::connect(open_sysdb_btn, &QPushButton::clicked, &win, [&]() {
    if (!have_fc || !have_pc) {
      win.statusBar()->showMessage(QStringLiteral("FC/PC not loaded — cannot open SysDB"));
      return;
    }
    const QString dir = QFileDialog::getExistingDirectory(&win, QStringLiteral("Open SystemDatabase"));
    if (dir.isEmpty()) return;
    const fs::path db_path = dir.toStdString();
    if (!fs::is_directory(db_path) || !fs::is_regular_file(db_path / "index")) {
      win.statusBar()->showMessage(QString("Invalid SysDB directory: %1").arg(dir));
      return;
    }
    s100::SystemDatabase opened;
    s100::LoadError db_err;
    if (!opened.open(db_path, &db_err)) {
      win.statusBar()->showMessage(QString("Failed to open SysDB: %1").arg(QString::fromStdString(db_err.message)));
      return;
    }
    QString msg;
    map->setIgnoreScaleMinimum(ignore_scamin);
    map->setSystemDatabase(std::move(opened), &fc, &pc, palette, pc.root, std::nullopt, &msg);
    for (QCheckBox* cb : {ov_s102_cb, ov_s104_cb, ov_s111_cb, ov_s124_cb}) cb->setVisible(true);
    esc_cb->setVisible(true);
    esc_label->setVisible(true);
    esc_spin->setVisible(true);
    wla_label->setVisible(true);
    wla_mode_box->setVisible(true);
    wla_t1_edit->setVisible(wla_mode_box->currentIndex() != 0);
    wla_t2_edit->setVisible(wla_mode_box->currentIndex() == 2);
    refresh_list();
    win.statusBar()->showMessage(msg);
  });

  if (!have_fc) {
    win.statusBar()->showMessage(
        QString("Feature Catalogue not loaded (%1) — pass --fc <S-101 FC xml>")
            .arg(QString::fromStdString(fc_err.empty() ? "no path" : fc_err)));
  } else if (!have_pc) {
    win.statusBar()->showMessage(
        QString("Portrayal Catalogue not loaded (%1) — pass --pc <PC dir>")
            .arg(QString::fromStdString(pc_err.empty() ? "no path" : pc_err)));
  } else if ((!cell.isEmpty() || cli_sysdb.has_value()) && powerup_blocks_ops) {
    win.statusBar()->showMessage(QStringLiteral("POWERUP BLOCK: operational chart open refused"));
    std::fprintf(stderr, "POWERUP BLOCK: operational chart open refused\n");
  } else if (cli_sysdb.has_value()) {
    QString msg;
    map->setIgnoreScaleMinimum(ignore_scamin);
    map->setSystemDatabase(std::move(*cli_sysdb), &fc, &pc, palette, pc.root, initial_bbox, &msg);
    apply_layer_csv_global(layers_on, true);
    apply_layer_csv_global(layers_off, false);
    refresh_list();
    map->preloadSysdbS124Overlays();
    const std::string nw_txt = map->formatNavWarnListText();
    navwarn_text->setPlainText(QString::fromStdString(nw_txt));
    if (cli_navwarn_list) navwarn_panel->setVisible(true);
    if (!cli_dump_navwarn_list.isEmpty()) {
      std::ofstream out(cli_dump_navwarn_list.toStdString(), std::ios::binary);
      out << nw_txt;
    }
    win.statusBar()->showMessage(msg);
  } else if (!cell.isEmpty()) {
    s100::Dataset ds;
    s100::LoadError err;
    // docs/update-robustness-contract.md (viewer, thin): a base .000 with sibling updates goes
    // through the core update path; on a rejected update the core leaves base + applied prefix
    // in ds, which is drawn with a status-bar warning. The viewer never decides sequencing.
    QString update_warning;
    auto open_cell = [&]() -> bool {
      const std::filesystem::path p = cell.toStdString();
      if (p.extension() == ".000") {
        const auto updates = s100::discover_update_files(p);
        if (!updates.empty()) {
          s100::UpdateReport rep;
          const bool ok = s100::open_dataset_with_updates(p, updates, ds, &err, &rep);
          // edition-hardening E1: old-edition leftovers are skipped by the core; just say so.
          if (!rep.superseded.empty())
            update_warning = QString("NOTICE: %1 superseded update(s) can be removed — ")
                                 .arg(static_cast<qulonglong>(rep.superseded.size()));
          if (ok) return true;
          if (rep.code == s100::UpdateRejectCode::None || rep.rejected == p) return false;
          update_warning += QString("WARNING: update rejected (%1, code=%2) — showing last good "
                                   "state %3.%4 (applied=%5) — ")
                               .arg(QString::fromStdString(rep.rejected.filename().string()))
                               .arg(QString::fromLatin1(s100::update_reject_code_name(rep.code)))
                               .arg(ds.edition_number)
                               .arg(ds.update_number)
                               .arg(rep.applied);
          return true;
        }
      }
      return s100::open_dataset(p, ds, &err);
    };
    // docs/cancel-reissue-contract.md: a cancelled dataset is not drawn; status bar says so.
    auto open_drawable = [&]() -> bool {
      if (!open_cell()) return false;
      if (!ds.cancelled) return true;
      err.message = "CANCELLED: " + std::filesystem::path(cell.toStdString()).stem().string();
      return false;
    };
    if (open_drawable()) {
      s100::DrawingInstructions instructions;
      s100::PortrayalStats ps;
      QString msg;
      bool portrayed = false;

      if (ds.product == s100::ProductId::S102 && ds.coverage) {
        // S-102 alone: CoverageFill instructions from coverage host.
        std::string perr;
        auto ctx = s100::PortrayalContext::defaults(pc);
        if (s100::portray(*ds.coverage, fc, pc, ctx, instructions, &perr, &ps)) {
          portrayed = true;
          msg = QString("loaded S-102 %1 — coverage %2x%3 instructions=%4 lua_errors=%5 (FC %6 %7, PC %8 %9)")
                    .arg(cell)
                    .arg(static_cast<qulonglong>(ds.coverage->grids[0].ncols))
                    .arg(static_cast<qulonglong>(ds.coverage->grids[0].nrows))
                    .arg(static_cast<qulonglong>(ps.instructions))
                    .arg(static_cast<qulonglong>(ps.lua_errors))
                    .arg(QString::fromStdString(fc.product))
                    .arg(QString::fromStdString(fc.version))
                    .arg(QString::fromStdString(pc.product))
                    .arg(QString::fromStdString(pc.version));
        } else {
          msg = QString("S-102 portray failed: %1").arg(QString::fromStdString(perr));
        }
      } else if (ds.product == s100::ProductId::S104 && ds.water_level) {
        // S-104 alone: tokenized CoverageFill for active frame (PC deferred).
        if (s104_frame >= 0) ds.water_level->set_active_frame(static_cast<std::size_t>(s104_frame));
        if (!s104_time.isEmpty()) ds.water_level->set_active_time(s104_time.toStdString());
        std::string perr;
        if (s100::portray_water_level(*ds.water_level, instructions, &perr)) {
          portrayed = true;
          ps.instructions = instructions.size();
          const auto* fr = ds.water_level->active();
          msg = QString("loaded S-104 %1 — frames=%2 active=%3 time=%4 instructions=%5")
                    .arg(cell)
                    .arg(static_cast<qulonglong>(ds.water_level->frames.size()))
                    .arg(static_cast<qulonglong>(ds.water_level->active_frame))
                    .arg(fr ? QString::fromStdString(fr->time_iso) : QStringLiteral("?"))
                    .arg(static_cast<qulonglong>(instructions.size()));
        } else {
          msg = QString("S-104 portray failed: %1").arg(QString::fromStdString(perr));
        }
      } else if (ds.product == s100::ProductId::S111 && ds.current) {
        // S-111 alone: Arrow DI with SCAROW* from PC bands; load pinned FC+PC + ColorProfiles.
        if (!fc_set && QString(S100_DEFAULT_S111_FC).size() > 0) {
          std::string e111;
          if (s100::load_feature_catalogue(catalogue_stdstring(S100_DEFAULT_S111_FC), fc, &e111)) {
            fc_path = catalogue_qstring(S100_DEFAULT_S111_FC);
            have_fc = true;
          }
        }
        if (!pc_set && QString(S100_DEFAULT_S111_PC).size() > 0) {
          std::string e111;
          if (s100::load_portrayal_catalogue(catalogue_stdstring(S100_DEFAULT_S111_PC), pc, &e111)) {
            pc_path = catalogue_qstring(S100_DEFAULT_S111_PC);
            have_pc = true;
            color_profile_xml = pc.root / "ColorProfiles" / "colorProfile.xml";
            if (!pc.color_profiles.empty() && !pc.color_profiles.front().file_name.empty())
              color_profile_xml = pc.root / "ColorProfiles" / pc.color_profiles.front().file_name;
            QString perr_pal;
            load_palette(color_profile_xml, palette_name, palette, &perr_pal);
          }
        }
        if (s111_frame >= 0) ds.current->set_active_frame(static_cast<std::size_t>(s111_frame));
        if (!s111_time.isEmpty()) ds.current->set_active_time(s111_time.toStdString());
        std::string perr;
        if (s100::portray_current(*ds.current, instructions, &perr)) {
          portrayed = true;
          ps.instructions = instructions.size();
          const auto* fr = ds.current->active();
          msg = QString("loaded S-111 %1 — frames=%2 active=%3 time=%4 arrows=%5 (PC SCAROW)")
                    .arg(cell)
                    .arg(static_cast<qulonglong>(ds.current->frames.size()))
                    .arg(static_cast<qulonglong>(ds.current->active_frame))
                    .arg(fr ? QString::fromStdString(fr->time_iso) : QStringLiteral("?"))
                    .arg(static_cast<qulonglong>(instructions.size()));
        } else {
          msg = QString("S-111 portray failed: %1").arg(QString::fromStdString(perr));
        }
      } else if (ds.product == s100::ProductId::S124 && ds.nav_warnings) {
        // S-124 alone: prefer official PC via portray_nav_warnings_pc; heuristic only on fail.
        if (!fc_set && QString(S100_DEFAULT_S124_FC).size() > 0) {
          std::string e124;
          if (s100::load_feature_catalogue(catalogue_stdstring(S100_DEFAULT_S124_FC), fc, &e124)) {
            fc_path = catalogue_qstring(S100_DEFAULT_S124_FC);
            have_fc = true;
          }
        }
        if (!pc_set && QString(S100_DEFAULT_S124_PC).size() > 0) {
          std::string e124;
          if (s100::load_portrayal_catalogue(catalogue_stdstring(S100_DEFAULT_S124_PC), pc, &e124)) {
            pc_path = catalogue_qstring(S100_DEFAULT_S124_PC);
            have_pc = true;
            color_profile_xml = pc.root / "ColorProfiles" / "colorProfile.xml";
            if (!pc.color_profiles.empty() && !pc.color_profiles.front().file_name.empty())
              color_profile_xml = pc.root / "ColorProfiles" / pc.color_profiles.front().file_name;
            QString perr_pal;
            load_palette(color_profile_xml, palette_name, palette, &perr_pal);
          }
        }
        std::string perr;
        bool ok = false;
        if (have_fc && have_pc) {
          ok = s100::portray_nav_warnings_pc(*ds.nav_warnings, fc, pc, instructions, &ps, &perr);
        }
        if (!ok) {
          // Explicit fail fallback to heuristic CHYLW path (documented).
          perr.clear();
          instructions.clear();
          ok = s100::portray_nav_warnings(*ds.nav_warnings, instructions, &perr);
          if (ok) perr = "heuristic fallback after PC fail";
        }
        if (ok) {
          portrayed = true;
          ps.instructions = instructions.size();
          msg = QString("loaded S-124 %1 — warnings=%2 instructions=%3")
                    .arg(cell)
                    .arg(static_cast<qulonglong>(ds.nav_warnings->warnings.size()))
                    .arg(static_cast<qulonglong>(instructions.size()));
        } else {
          msg = QString("S-124 portray failed: %1").arg(QString::fromStdString(perr));
        }
      } else {
        s100::ClassifyResult cr;
        const bool ok = s100::classify_layers(ds, fc, &cr);
        s100::PortrayalSession session(fc, pc);
        std::string perr;
        const auto* di = session.portray(ds, &ps, &perr);
        if (di) {
          instructions = *di;
          portrayed = true;
          // Honour PC context IgnoreScaleMinimum when portray session has it.
          auto it = session.context().values.find("IgnoreScaleMinimum");
          if (it != session.context().values.end() &&
              (it->second == "true" || it->second == "True" || it->second == "1"))
            ignore_scamin = true;
          msg = QString("loaded %1 — features=%2 instructions=%3 lua_errors=%4 (FC %5 %6, PC %7 %8)")
                    .arg(cell)
                    .arg(static_cast<qulonglong>(ps.features))
                    .arg(static_cast<qulonglong>(ps.instructions))
                    .arg(static_cast<qulonglong>(ps.lua_errors))
                    .arg(QString::fromStdString(fc.product))
                    .arg(QString::fromStdString(fc.version))
                    .arg(QString::fromStdString(pc.product))
                    .arg(QString::fromStdString(pc.version));
          if (!ok)
            msg += QString(" — WARNING: %1 codes not in FC, not drawn")
                       .arg(static_cast<qulonglong>(cr.unknown_codes.size()));
        } else {
          msg = QString("portray failed: %1").arg(QString::fromStdString(perr));
        }

        // S-102 overlay via one ChartSession (contract): S-101 + S-102 keys, union bounds.
        if (portrayed && !s102_path.isEmpty()) {
          s100::ChartSession chart;
          s100::LoadError cerr;
          std::string k101, k102;
          // Keep the already-portrayed S-101 Dataset; register both under session keys.
          k101 = chart.insert(ds);
          if (!chart.open_and_insert(s102_path.toStdString(), &cerr, &k102) ||
              !chart.find(k102) || !chart.find(k102)->coverage) {
            msg += QString(" — S-102 overlay failed: %1")
                       .arg(QString::fromStdString(cerr.message.empty() ? "no coverage" : cerr.message));
          } else {
            s100::FeatureCatalogue fc102;
            s100::PortrayalCatalogue pc102;
            std::string e102;
            const QString fc102_path =
                QString(S100_DEFAULT_S102_FC).isEmpty() ? fc_path : catalogue_qstring(S100_DEFAULT_S102_FC);
            const QString pc102_path =
                QString(S100_DEFAULT_S102_PC).isEmpty() ? pc_path : catalogue_qstring(S100_DEFAULT_S102_PC);
            if (s100::load_feature_catalogue(fc102_path.toStdString(), fc102, &e102) &&
                s100::load_portrayal_catalogue(pc102_path.toStdString(), pc102, &e102)) {
              s100::DrawingInstructions cov_di;
              s100::PortrayalStats cps;
              auto ctx = s100::PortrayalContext::defaults(pc102);
              const auto& cov = *chart.find(k102)->coverage;
              if (s100::portray(cov, fc102, pc102, ctx, cov_di, &e102, &cps)) {
                ds.coverage = cov;  // paint + Dataset::bounds unions feature+coverage envelopes
                instructions.insert(instructions.end(), cov_di.begin(), cov_di.end());
                const auto ub = ds.bounds();
                msg += QString(" — overlay %1 + %2 (CoverageFill +%3, bounds union [%4,%5]–[%6,%7])")
                           .arg(QString::fromStdString(k101))
                           .arg(QString::fromStdString(k102))
                           .arg(static_cast<qulonglong>(cov_di.size()))
                           .arg(ub.west, 0, 'f', 5)
                           .arg(ub.south, 0, 'f', 5)
                           .arg(ub.east, 0, 'f', 5)
                           .arg(ub.north, 0, 'f', 5);
              } else {
                msg += QString(" — S-102 portray failed: %1").arg(QString::fromStdString(e102));
              }
            } else {
              msg += QString(" — S-102 FC/PC: %1").arg(QString::fromStdString(e102));
            }
          }
        }

        // S-104 overlay via ChartSession (contract): S-101 + S-104 keys, union bounds.
        if (portrayed && !s104_path.isEmpty()) {
          s100::ChartSession chart;
          s100::LoadError cerr;
          std::string k101, k104;
          k101 = chart.insert(ds);
          if (!chart.open_and_insert(s104_path.toStdString(), &cerr, &k104) ||
              !chart.find(k104) || !chart.find(k104)->water_level) {
            msg += QString(" — S-104 overlay failed: %1")
                       .arg(QString::fromStdString(cerr.message.empty() ? "no water_level"
                                                                        : cerr.message));
          } else {
            auto& wl = *chart.find(k104)->water_level;
            if (s104_frame >= 0) wl.set_active_frame(static_cast<std::size_t>(s104_frame));
            if (!s104_time.isEmpty()) wl.set_active_time(s104_time.toStdString());
            s100::DrawingInstructions wl_di;
            std::string e104;
            if (s100::portray_water_level(wl, wl_di, &e104)) {
              ds.water_level = wl;  // paint + Dataset::bounds unions water_level envelope
              instructions.insert(instructions.end(), wl_di.begin(), wl_di.end());
              const auto ub = ds.bounds();
              msg += QString(" — overlay %1 + %2 (S-104 CoverageFill +%3 frame=%4, bounds union "
                             "[%5,%6]–[%7,%8])")
                         .arg(QString::fromStdString(k101))
                         .arg(QString::fromStdString(k104))
                         .arg(static_cast<qulonglong>(wl_di.size()))
                         .arg(static_cast<qulonglong>(wl.active_frame))
                         .arg(ub.west, 0, 'f', 5)
                         .arg(ub.south, 0, 'f', 5)
                         .arg(ub.east, 0, 'f', 5)
                         .arg(ub.north, 0, 'f', 5);
            } else {
              msg += QString(" — S-104 portray failed: %1").arg(QString::fromStdString(e104));
            }
          }
        }

        // S-111 overlay via ChartSession (contract): S-101 + S-111 keys, union bounds.
        if (portrayed && !s111_path.isEmpty()) {
          s100::ChartSession chart;
          s100::LoadError cerr;
          std::string k101, k111;
          k101 = chart.insert(ds);
          if (!chart.open_and_insert(s111_path.toStdString(), &cerr, &k111) ||
              !chart.find(k111) || !chart.find(k111)->current) {
            msg += QString(" — S-111 overlay failed: %1")
                       .arg(QString::fromStdString(cerr.message.empty() ? "no current"
                                                                        : cerr.message));
          } else {
            auto& cur = *chart.find(k111)->current;
            if (s111_frame >= 0) cur.set_active_frame(static_cast<std::size_t>(s111_frame));
            if (!s111_time.isEmpty()) cur.set_active_time(s111_time.toStdString());
            s100::DrawingInstructions cur_di;
            std::string e111;
            if (s100::portray_current(cur, cur_di, &e111)) {
              ds.current = cur;  // paint + Dataset::bounds unions current envelope
              instructions.insert(instructions.end(), cur_di.begin(), cur_di.end());
              const auto ub = ds.bounds();
              msg += QString(" — overlay %1 + %2 (S-111 Arrow +%3 frame=%4, bounds union "
                             "[%5,%6]–[%7,%8])")
                         .arg(QString::fromStdString(k101))
                         .arg(QString::fromStdString(k111))
                         .arg(static_cast<qulonglong>(cur_di.size()))
                         .arg(static_cast<qulonglong>(cur.active_frame))
                         .arg(ub.west, 0, 'f', 5)
                         .arg(ub.south, 0, 'f', 5)
                         .arg(ub.east, 0, 'f', 5)
                         .arg(ub.north, 0, 'f', 5);
            } else {
              msg += QString(" — S-111 portray failed: %1").arg(QString::fromStdString(e111));
            }
          }
        }

        // S-124 overlay via ChartSession (contract): S-101 + S-124 keys, union bounds.
        if (portrayed && !s124_path.isEmpty()) {
          s100::ChartSession chart;
          s100::LoadError cerr;
          std::string k101, k124;
          k101 = chart.insert(ds);
          if (!chart.open_and_insert(s124_path.toStdString(), &cerr, &k124) ||
              !chart.find(k124) || !chart.find(k124)->nav_warnings) {
            msg += QString(" — S-124 overlay failed: %1")
                       .arg(QString::fromStdString(cerr.message.empty() ? "no nav_warnings"
                                                                        : cerr.message));
          } else {
            const auto& nw = *chart.find(k124)->nav_warnings;
            s100::DrawingInstructions nw_di;
            std::string e124;
            bool nw_ok = false;
            {
              s100::FeatureCatalogue fc124;
              s100::PortrayalCatalogue pc124;
              std::string e_cat;
              const std::string fc124p = catalogue_stdstring(S100_DEFAULT_S124_FC);
              const std::string pc124p = catalogue_stdstring(S100_DEFAULT_S124_PC);
              if (!fc124p.empty() && !pc124p.empty() &&
                  s100::load_feature_catalogue(fc124p, fc124, &e_cat) &&
                  s100::load_portrayal_catalogue(pc124p, pc124, &e_cat)) {
                nw_ok = s100::portray_nav_warnings_pc(nw, fc124, pc124, nw_di, nullptr, &e124);
              }
            }
            if (!nw_ok) {
              e124.clear();
              nw_di.clear();
              nw_ok = s100::portray_nav_warnings(nw, nw_di, &e124);
            }
            if (nw_ok) {
              ds.nav_warnings = nw;  // paint + Dataset::bounds unions nav_warnings envelope
              instructions.insert(instructions.end(), nw_di.begin(), nw_di.end());
              const auto ub = ds.bounds();
              msg += QString(" — overlay %1 + %2 (S-124 warnings=%3 DI +%4, bounds union "
                             "[%5,%6]–[%7,%8])")
                         .arg(QString::fromStdString(k101))
                         .arg(QString::fromStdString(k124))
                         .arg(static_cast<qulonglong>(nw.warnings.size()))
                         .arg(static_cast<qulonglong>(nw_di.size()))
                         .arg(ub.west, 0, 'f', 5)
                         .arg(ub.south, 0, 'f', 5)
                         .arg(ub.east, 0, 'f', 5)
                         .arg(ub.north, 0, 'f', 5);
            } else {
              msg += QString(" — S-124 portray failed: %1").arg(QString::fromStdString(e124));
            }
          }
        }
      }

      map->setIgnoreScaleMinimum(ignore_scamin);
      map->setPortrayal(std::move(ds), portrayed ? std::move(instructions) : s100::DrawingInstructions{},
                        ps, palette, pc.root, &pc);
      auto apply_layer_csv = [&](const QString& csv, bool on) {
        for (const QString& part : csv.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
          const QString code = part.trimmed();
          if (!code.isEmpty()) map->visibility().set_layer(code.toStdString(), on);
        }
      };
      apply_layer_csv(layers_on, true);
      apply_layer_csv(layers_off, false);
      refresh_list();
      win.statusBar()->showMessage(update_warning + msg);
    } else {
      win.statusBar()->showMessage(QString::fromStdString(err.message));
    }
  }

  // Timeline scrubbers for S-104 / S-111 (docs/timeline-ui-contract.md). Independent strips.
  QSlider* s104_slider = nullptr;
  QLabel* s104_time_label = nullptr;
  QSlider* s111_slider = nullptr;
  QLabel* s111_time_label = nullptr;
  // Which product Left/Right keys step: 104 or 111 (last scrubbed wins).
  int timeline_focus_product = 0;

  auto update_s104_time_label = [&]() {
    if (!s104_time_label) return;
    auto* ds = map->mutableDataset();
    if (!ds || !ds->water_level || ds->water_level->frames.empty()) return;
    const auto& wl = *ds->water_level;
    const std::size_t i = wl.active_frame;
    const std::size_t n = wl.frames.size();
    QString t;
    if (i < n && !wl.frames[i].time_iso.empty())
      t = QString::fromStdString(wl.frames[i].time_iso);
    else
      t = QString("frame %1/%2").arg(static_cast<qulonglong>(i)).arg(static_cast<qulonglong>(n));
    s104_time_label->setText(QString("S-104 %1").arg(t));
  };
  auto update_s111_time_label = [&]() {
    if (!s111_time_label) return;
    auto* ds = map->mutableDataset();
    if (!ds || !ds->current || ds->current->frames.empty()) return;
    const auto& cur = *ds->current;
    const std::size_t i = cur.active_frame;
    const std::size_t n = cur.frames.size();
    QString t;
    if (i < n && !cur.frames[i].time_iso.empty())
      t = QString::fromStdString(cur.frames[i].time_iso);
    else
      t = QString("frame %1/%2").arg(static_cast<qulonglong>(i)).arg(static_cast<qulonglong>(n));
    s111_time_label->setText(QString("S-111 %1").arg(t));
  };

  if (const auto* sysdb_wl = map->hasSystemDatabase() ? map->firstSysdbWaterLevel() : nullptr) {
    auto* row = new QHBoxLayout;
    row->addWidget(new QLabel("S-104:"));
    s104_slider = new QSlider(Qt::Horizontal);
    const int n = static_cast<int>(sysdb_wl->frames.size());
    s104_slider->setRange(0, n - 1);
    s104_slider->setValue(static_cast<int>(sysdb_wl->active_frame));
    s104_slider->setTickPosition(QSlider::TicksBelow);
    s104_slider->setTickInterval(1);
    s104_time_label = new QLabel(QString("S-104 %1").arg(QString::fromStdString(
        sysdb_wl->active() ? sysdb_wl->active()->time_iso : "")));
    row->addWidget(s104_slider, 1);
    row->addWidget(s104_time_label);
    layout->addLayout(row);
    QObject::connect(s104_slider, &QSlider::valueChanged, map, [&, map](int v) {
      timeline_focus_product = 104;
      map->scrubSysdbWaterLevelFrame(static_cast<std::size_t>(v));
      if (const auto* wl = map->firstSysdbWaterLevel(); wl && wl->active() && s104_time_label) {
        s104_time_label->setText(QString("S-104 %1").arg(QString::fromStdString(wl->active()->time_iso)));
      }
      map->setFocus();
    });
  } else   if (map->dataset() && map->dataset()->water_level &&
      !map->dataset()->water_level->frames.empty()) {
    auto* row = new QHBoxLayout;
    row->addWidget(new QLabel("S-104:"));
    s104_slider = new QSlider(Qt::Horizontal);
    const int n = static_cast<int>(map->dataset()->water_level->frames.size());
    s104_slider->setRange(0, n - 1);
    s104_slider->setValue(static_cast<int>(map->dataset()->water_level->active_frame));
    s104_slider->setTickPosition(QSlider::TicksBelow);
    s104_slider->setTickInterval(1);
    s104_time_label = new QLabel;
    row->addWidget(s104_slider, 1);
    row->addWidget(s104_time_label);
    layout->addLayout(row);
    update_s104_time_label();
    QObject::connect(s104_slider, &QSlider::valueChanged, map, [&, map](int v) {
      timeline_focus_product = 104;
      map->scrubWaterLevelFrame(static_cast<std::size_t>(v));
      update_s104_time_label();
      map->setFocus();
    });
  }
  if (const auto* sysdb_cur = map->hasSystemDatabase() ? map->firstSysdbCurrent() : nullptr) {
    auto* row = new QHBoxLayout;
    row->addWidget(new QLabel("S-111:"));
    s111_slider = new QSlider(Qt::Horizontal);
    const int n = static_cast<int>(sysdb_cur->frames.size());
    s111_slider->setRange(0, n - 1);
    s111_slider->setValue(static_cast<int>(sysdb_cur->active_frame));
    s111_slider->setTickPosition(QSlider::TicksBelow);
    s111_slider->setTickInterval(1);
    s111_time_label = new QLabel(QString("S-111 %1").arg(QString::fromStdString(
        sysdb_cur->active() ? sysdb_cur->active()->time_iso : "")));
    row->addWidget(s111_slider, 1);
    row->addWidget(s111_time_label);
    layout->addLayout(row);
    QObject::connect(s111_slider, &QSlider::valueChanged, map, [&, map](int v) {
      timeline_focus_product = 111;
      map->scrubSysdbCurrentFrame(static_cast<std::size_t>(v));
      if (const auto* cur = map->firstSysdbCurrent(); cur && cur->active() && s111_time_label) {
        s111_time_label->setText(QString("S-111 %1").arg(QString::fromStdString(cur->active()->time_iso)));
      }
      map->setFocus();
    });
  } else   if (map->dataset() && map->dataset()->current && !map->dataset()->current->frames.empty()) {
    auto* row = new QHBoxLayout;
    row->addWidget(new QLabel("S-111:"));
    s111_slider = new QSlider(Qt::Horizontal);
    const int n = static_cast<int>(map->dataset()->current->frames.size());
    s111_slider->setRange(0, n - 1);
    s111_slider->setValue(static_cast<int>(map->dataset()->current->active_frame));
    s111_slider->setTickPosition(QSlider::TicksBelow);
    s111_slider->setTickInterval(1);
    s111_time_label = new QLabel;
    row->addWidget(s111_slider, 1);
    row->addWidget(s111_time_label);
    layout->addLayout(row);
    update_s111_time_label();
    QObject::connect(s111_slider, &QSlider::valueChanged, map, [&, map](int v) {
      timeline_focus_product = 111;
      map->scrubCurrentFrame(static_cast<std::size_t>(v));
      update_s111_time_label();
      map->setFocus();
    });
  }
  if (s104_slider && !s111_slider) timeline_focus_product = 104;
  if (s111_slider && !s104_slider) timeline_focus_product = 111;
  if (s104_slider && s111_slider) timeline_focus_product = 104;  // default focus S-104

  // Keyboard Left/Right (and [ / ]) → timeline_step_frame on focused product.
  map->setTimelineStepHandler([&, map](int delta) -> bool {
    auto* ds = map->mutableDataset();
    if (!ds) return false;
    int focus = timeline_focus_product;
    if (focus == 0) {
      if (ds->water_level) focus = 104;
      else if (ds->current) focus = 111;
    }
    if (focus == 104 && ds->water_level) {
      if (!s100::timeline_step_frame(*ds->water_level, delta)) return false;
      if (s104_slider) {
        s104_slider->blockSignals(true);
        s104_slider->setValue(static_cast<int>(ds->water_level->active_frame));
        s104_slider->blockSignals(false);
      }
      map->scrubWaterLevelFrame(ds->water_level->active_frame);
      // scrubWaterLevelFrame set_active_frame again (no-op same index) + re-portray
      update_s104_time_label();
      return true;
    }
    if (focus == 111 && ds->current) {
      if (!s100::timeline_step_frame(*ds->current, delta)) return false;
      if (s111_slider) {
        s111_slider->blockSignals(true);
        s111_slider->setValue(static_cast<int>(ds->current->active_frame));
        s111_slider->blockSignals(false);
      }
      map->scrubCurrentFrame(ds->current->active_frame);
      update_s111_time_label();
      return true;
    }
    return false;
  });

  win.resize(1280, 800);
  win.show();
  if (have_cli_pick) {
    if (map->isSysdbMode()) {
      (void)map->pickSysdbAt(cli_pick_lon, cli_pick_lat);
    } else {
      win.statusBar()->showMessage(QStringLiteral("--pick is only active in --sysdb mode"));
    }
  }

  if (cli_legend) {
    refresh_legend_panel();
    legend_panel->setVisible(true);
  }
  if (cli_usr_enabled) {
    refresh_usr_panel();
    usr_panel->setVisible(true);
  }
  map->setShowArchivedUpdates(cli_ur_show_archived);
  if (loaded_ur_base_ds && map->dataset()) {
    map->setAutoUpdateDiff(s100::diff_enc_datasets(*loaded_ur_base_ds, *map->dataset()));
  } else if (cli_ur_enabled && map->dataset()) {
    // Diff against self if no --update-base given (shows UpdateInformation features if any).
    map->setAutoUpdateDiff(s100::diff_enc_datasets(*map->dataset(), *map->dataset()));
  }
  if (loaded_ur_manual_store) {
    map->setManualUpdateStore(*loaded_ur_manual_store);
  }
  if (cli_ur_enabled) {
    map->setUpdateReviewEnabled(true);
  }
  if (cli_ur_enabled || loaded_ur_manual_store.has_value()) {
    refresh_ur_panel();
    ur_panel->setVisible(true);
  }
  if (cli_dump_ur) {
    const std::string dump = map->formatUpdateReviewText();
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  map->setGraphicalIndexFilter(cli_gi_filter);
  if (!loaded_gi_catalog_entries.empty()) {
    map->setGraphicalIndexCatalogEntries(loaded_gi_catalog_entries);
  } else {
    map->rebuildGraphicalIndex();
  }
  auto relayout_gi_split = [split, layer_list, gi_panel]() {
    if (!gi_panel->isVisible()) return;
    const int total = split->width() > 0 ? split->width() : 1262;
    const int lw = std::max(220, layer_list->width() > 0 ? layer_list->width() : 256);
    const int rw = gi_panel->maximumWidth() < 10000 ? gi_panel->maximumWidth() : 320;
    const int mw = std::max(200, total - lw - rw);
    QList<int> sizes(split->count(), 0);
    if (sizes.size() >= 2) {
      sizes[0] = lw;
      sizes[1] = mw;
    }
    const int gi_idx = split->indexOf(gi_panel);
    if (gi_idx >= 0 && gi_idx < sizes.size()) {
      sizes[gi_idx] = rw;
    }
    split->setSizes(sizes);
  };
  if (cli_gi_enabled) {
    map->setGraphicalIndexEnabled(true);
    refresh_gi_panel();
    gi_panel->setVisible(true);
    relayout_gi_split();
    QTimer::singleShot(0, split, relayout_gi_split);
  }
  if (cli_dump_gi) {
    const std::string dump = map->formatGraphicalIndexText();
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  {
    s100::AlertCatalog ac;
    s100::LoadError ac_err;
    std::filesystem::path ac_pc_root = pc_path.isEmpty()
                                           ? std::filesystem::path(catalogue_stdstring(S100_DEFAULT_PC))
                                           : std::filesystem::path(pc_path.toStdString());
    if (s100::load_alert_catalog_for_pc(ac_pc_root, ac, &ac_err)) {
      map->setAlertCatalog(ac);
    }
  }
  if (cli_alert_mode != s100::AlertCheckMode::Off) {
    map->setAlertCheckRequest(cli_alert_req);
    refresh_alert_panel();
    alert_panel->setVisible(true);
    relayout_alert_split();
    QTimer::singleShot(0, split, relayout_alert_split);
  }
  if (cli_dump_alerts) {
    const std::string dump = map->formatAlertCheckText();
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  {
    std::filesystem::path cal_pc_root = pc_path.isEmpty()
                                            ? std::filesystem::path(catalogue_stdstring(S100_DEFAULT_PC))
                                            : std::filesystem::path(pc_path.toStdString());
    map->setCalibrationPcRoot(cal_pc_root);
    map->setCalibrationPaletteName(palette_name.toStdString());
  }
  if (cli_cal_mode != MapWidget::CalibrationMode::Off) {
    map->setCalibrationMode(cli_cal_mode);
    refresh_cal_panel();
    cal_panel->setVisible(true);
    relayout_cal_split();
    QTimer::singleShot(0, split, relayout_cal_split);
  }
  if (cli_dump_calibration) {
    const std::string dump = map->formatDisplayCalibrationText();
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (!cli_support_catalogs.isEmpty()) {
    refresh_sf_panel();
    sf_panel->setVisible(true);
    relayout_sf_split();
    QTimer::singleShot(0, split, relayout_sf_split);
  }
  if (cli_dump_support_files) {
    const std::string dump = s100::format_support_files_text(sf_store);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (map->dataset().has_value()) {
    const auto ds_ts = s100::extract_tidal_stream_panels(*map->dataset());
    for (const auto& t : ds_ts.tables) ts_collection.tables.push_back(t);
  }
  if (!cli_tidal_streams.isEmpty()) {
    refresh_ts_panel();
    ts_panel->setVisible(true);
    relayout_ts_split();
    QTimer::singleShot(0, split, relayout_ts_split);
  }
  if (cli_dump_tidal_stream) {
    const std::string dump = s100::format_tidal_stream_collection_text(
        ts_collection, cli_tidal_station.toStdString());
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (!cli_catalogue_roots.isEmpty() || !cli_check_dataset_specs.isEmpty()) {
    refresh_cat_panel();
    cat_panel->setVisible(true);
    relayout_cat_split();
    QTimer::singleShot(0, split, relayout_cat_split);
  }
  if (cli_dump_catalogues) {
    const std::string dump = s100::format_catalogue_registry_text(cat_registry, cat_checks);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (!cli_context_pc_roots.isEmpty() || !cli_set_context_params.isEmpty()) {
    refresh_ctx_panel();
    ctx_panel->setVisible(true);
    relayout_ctx_split();
    QTimer::singleShot(0, split, relayout_ctx_split);
  }
  if (cli_dump_context_params) {
    const std::string dump = s100::format_context_parameters_text(ctx_store);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (!cli_overlap_spec.isEmpty()) {
    refresh_ovl_panel();
    ovl_panel->setVisible(true);
    relayout_ovl_split();
    QTimer::singleShot(0, split, relayout_ovl_split);
  }
  if (cli_dump_overlaps) {
    const std::string dump = s100::format_dataset_overlaps_text(ovl_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (!cli_projected_spec.isEmpty()) {
    refresh_prj_panel();
    prj_panel->setVisible(true);
    relayout_prj_split();
    QTimer::singleShot(0, split, relayout_prj_split);
  }
  if (cli_dump_projected) {
    const std::string dump = s100::format_projected_data_text(prj_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (!cli_dual_fuel_spec.isEmpty()) {
    refresh_df_panel();
    df_panel->setVisible(true);
    relayout_df_split();
    QTimer::singleShot(0, split, relayout_df_split);
  }
  if (cli_dump_dual_fuel) {
    const std::string dump = s100::format_dual_fuel_text(df_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (!cli_language_spec.isEmpty()) {
    refresh_lang_panel();
    lang_panel->setVisible(true);
    relayout_lang_split();
    QTimer::singleShot(0, split, relayout_lang_split);
  }
  if (cli_dump_language) {
    const std::string dump = s100::format_language_selection_text(lang_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (op_loaded) {
    refresh_op_panel();
    op_panel->setVisible(true);
    relayout_op_split();
    QTimer::singleShot(0, split, relayout_op_split);
  }
  if (cli_dump_official_priority) {
    const std::string dump = s100::format_official_priority_text(op_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (dl_loaded) {
    refresh_dl_panel();
    dl_panel->setVisible(true);
    relayout_dl_split();
    QTimer::singleShot(0, split, relayout_dl_split);
  }
  if (cli_dump_data_limits) {
    const std::string dump = s100::format_data_limits_text(dl_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (pg_loaded) {
    refresh_pg_panel();
    pg_panel->setVisible(true);
    relayout_pg_split();
    QTimer::singleShot(0, split, relayout_pg_split);
  }
  if (cli_dump_pick_governance) {
    const std::string dump = s100::format_pick_governance_text(pg_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (wlar_loaded) {
    refresh_wlar_panel();
    wlar_panel->setVisible(true);
    relayout_wlar_split();
    QTimer::singleShot(0, split, relayout_wlar_split);
  }
  if (cli_dump_wla_route) {
    const std::string dump = s100::format_wla_route_text(wlar_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (cae_loaded) {
    refresh_cae_panel();
    cae_panel->setVisible(true);
    relayout_cae_split();
    QTimer::singleShot(0, split, relayout_cae_split);
  }
  if (cli_dump_check_area_ext) {
    const std::string dump = s100::format_check_area_extension_text(cae_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (isse_loaded) {
    refresh_isse_panel();
    isse_panel->setVisible(true);
    relayout_isse_split();
    QTimer::singleShot(0, split, relayout_isse_split);
  }
  if (cli_dump_import_sse) {
    const std::string dump = s100::format_import_sse_text(isse_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (ct_loaded) {
    refresh_ct_panel();
    ct_panel->setVisible(true);
    relayout_ct_split();
    QTimer::singleShot(0, split, relayout_ct_split);
  }
  if (cli_dump_colour_tol) {
    const std::string dump = s100::format_colour_tolerance_text(ct_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (pd_loaded) {
    refresh_pd_panel();
    pd_panel->setVisible(true);
    relayout_pd_split();
    QTimer::singleShot(0, split, relayout_pd_split);
  }
  if (cli_dump_phys_disp) {
    const std::string dump = s100::format_physical_display_text(pd_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (mu_loaded) {
    refresh_mu_panel();
    mu_panel->setVisible(true);
    relayout_mu_split();
    QTimer::singleShot(0, split, relayout_mu_split);
  }
  if (cli_dump_manual_upd) {
    const std::string dump = s100::format_manual_updates_text(mu_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (dc_loaded) {
    refresh_dc_panel();
    dc_panel->setVisible(true);
    relayout_dc_split();
    QTimer::singleShot(0, split, relayout_dc_split);
  }
  if (cli_dump_disp_ctrl) {
    const std::string dump = s100::format_display_controls_text(dc_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (du_loaded) {
    refresh_du_panel();
    du_panel->setVisible(true);
    relayout_du_split();
    QTimer::singleShot(0, split, relayout_du_split);
  }
  if (cli_dump_ds_upd) {
    const std::string dump = s100::format_dataset_updating_text(du_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (ic_loaded) {
    refresh_ic_panel();
    ic_panel->setVisible(true);
    relayout_ic_split();
    QTimer::singleShot(0, split, relayout_ic_split);
  }
  if (cli_dump_interop) {
    const std::string dump = s100::format_interoperability_text(ic_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (lp_loaded) {
    refresh_lp_panel();
    lp_panel->setVisible(true);
    relayout_lp_split();
    QTimer::singleShot(0, split, relayout_lp_split);
  }
  if (cli_dump_langpack) {
    const std::string dump = s100::format_language_packs_text(lp_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (odx_loaded) {
    refresh_odx_panel();
    odx_panel->setVisible(true);
    relayout_odx_split();
    QTimer::singleShot(0, split, relayout_odx_split);
  }
  if (cli_dump_odx) {
    const std::string dump = s100::format_online_data_exchange_text(odx_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (dq_loaded) {
    refresh_dq_panel();
    dq_panel->setVisible(true);
    relayout_dq_split();
    QTimer::singleShot(0, split, relayout_dq_split);
  }
  if (cli_dump_dq) {
    const std::string dump = s100::format_data_quality_text(dq_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (crs_loaded) {
    refresh_crs_panel();
    crs_panel->setVisible(true);
    relayout_crs_split();
    QTimer::singleShot(0, split, relayout_crs_split);
  }
  if (cli_dump_crs) {
    const std::string dump = s100::format_crs_audit_text(crs_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (permit_loaded) {
    refresh_permit_panel();
    permit_panel->setVisible(true);
    relayout_permit_split();
    QTimer::singleShot(0, split, relayout_permit_split);
  }
  if (cli_dump_permits) {
    const std::string dump = s100::format_data_protection_permits_text(permit_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (gml_loaded) {
    refresh_gml_panel();
    gml_panel->setVisible(true);
    relayout_gml_split();
    QTimer::singleShot(0, split, relayout_gml_split);
  }
  if (cli_dump_gml) {
    const std::string dump = s100::format_gml_dataset_text(gml_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (im_loaded) {
    refresh_im_panel();
    im_panel->setVisible(true);
    relayout_im_split();
    QTimer::singleShot(0, split, relayout_im_split);
  }
  if (cli_dump_imagery_meta) {
    const std::string dump = s100::format_imagery_gridded_metadata_text(im_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (cm_loaded) {
    refresh_cm_panel();
    cm_panel->setVisible(true);
    relayout_cm_split();
    QTimer::singleShot(0, split, relayout_cm_split);
  }
  if (cli_dump_s100_meta) {
    const std::string dump = s100::format_s100_metadata_text(cm_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (sp_loaded) {
    refresh_sp_panel();
    sp_panel->setVisible(true);
    relayout_sp_split();
    QTimer::singleShot(0, split, relayout_sp_split);
  }
  if (cli_dump_spatial_schema) {
    const std::string dump = s100::format_spatial_schema_text(sp_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (gfm_loaded) {
    refresh_gfm_panel();
    gfm_panel->setVisible(true);
    relayout_gfm_split();
    QTimer::singleShot(0, split, relayout_gfm_split);
  }
  if (cli_dump_gfm) {
    const std::string dump = s100::format_gfm_text(gfm_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (igd_loaded) {
    refresh_igd_panel();
    igd_panel->setVisible(true);
    relayout_igd_split();
    QTimer::singleShot(0, split, relayout_igd_split);
  }
  if (cli_dump_imagery_gridded) {
    const std::string dump = s100::format_imagery_gridded_data_text(igd_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (csl_loaded) {
    refresh_csl_panel();
    csl_panel->setVisible(true);
    relayout_csl_split();
    QTimer::singleShot(0, split, relayout_csl_split);
  }
  if (cli_dump_conceptual_schema) {
    const std::string dump = s100::format_conceptual_schema_text(csl_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (ps_loaded) {
    refresh_ps_panel();
    ps_panel->setVisible(true);
    relayout_ps_split();
    QTimer::singleShot(0, split, relayout_ps_split);
  }
  if (cli_dump_product_spec) {
    const std::string dump = s100::format_product_specification_text(ps_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (re_loaded) {
    refresh_re_panel();
    re_panel->setVisible(true);
    relayout_re_split();
    QTimer::singleShot(0, split, relayout_re_split);
  }
  if (cli_dump_register) {
    const std::string dump = s100::format_register_management_text(re_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (cd_loaded) {
    refresh_cd_panel();
    cd_panel->setVisible(true);
    relayout_cd_split();
    QTimer::singleShot(0, split, relayout_cd_split);
  }
  if (cli_dump_concept_dd) {
    const std::string dump = s100::format_concept_data_dictionary_text(cd_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (pr_loaded) {
    refresh_pr_panel();
    pr_panel->setVisible(true);
    relayout_pr_split();
    QTimer::singleShot(0, split, relayout_pr_split);
  }
  if (cli_dump_portrayal_reg) {
    const std::string dump = s100::format_portrayal_register_summary(pr_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (mp_loaded) {
    refresh_mp_panel();
    mp_panel->setVisible(true);
    relayout_mp_split();
    QTimer::singleShot(0, split, relayout_mp_split);
  }
  if (cli_dump_maintenance) {
    const std::string dump = s100::format_maintenance_procedures_summary(mp_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (hp_loaded) {
    refresh_hp_panel();
    hp_panel->setVisible(true);
    relayout_hp_split();
    QTimer::singleShot(0, split, relayout_hp_split);
  }
  if (cli_dump_harmonised_portrayal) {
    const std::string dump = s100::format_harmonised_portrayal_summary(hp_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (ga_loaded) {
    refresh_ga_panel();
    ga_panel->setVisible(true);
    relayout_ga_split();
    QTimer::singleShot(0, split, relayout_ga_split);
  }
  if (cli_dump_geodetic_accuracy) {
    const std::string dump = s100::format_geodetic_accuracy_summary(ga_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (if_loaded && !cli_dump_invalid_features) {
    refresh_if_panel();
    if_panel->setVisible(true);
    relayout_if_split();
    QTimer::singleShot(0, split, relayout_if_split);
  }
  if (cli_dump_invalid_features) {
    const std::string dump = s100::format_invalid_features_summary(if_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (ls_loaded && !cli_dump_largest_scale_hazards) {
    refresh_ls_panel();
    ls_panel->setVisible(true);
    relayout_ls_split();
    QTimer::singleShot(0, split, relayout_ls_split);
  }
  if (cli_dump_largest_scale_hazards) {
    const std::string dump = s100::format_largest_scale_hazards_summary(ls_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (pl_loaded && !cli_dump_polar_regions) {
    refresh_pl_panel();
    pl_panel->setVisible(true);
    relayout_pl_split();
    QTimer::singleShot(0, split, relayout_pl_split);
  }
  if (cli_dump_polar_regions) {
    const std::string dump = s100::format_polar_regions_summary(pl_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (sc_loaded && !cli_dump_special_conditions) {
    refresh_sc_panel();
    sc_panel->setVisible(true);
    relayout_sc_split();
    QTimer::singleShot(0, split, relayout_sc_split);
  }
  if (cli_dump_special_conditions) {
    const std::string dump = s100::format_special_conditions_summary(sc_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (scd_loaded && !cli_dump_safety_contour_detect) {
    refresh_scd_panel();
    scd_panel->setVisible(true);
    relayout_scd_split();
    QTimer::singleShot(0, split, relayout_scd_split);
  }
  if (cli_dump_safety_contour_detect) {
    const std::string dump = s100::format_safety_contour_detection_summary(scd_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (dft_loaded && !cli_dump_dual_fuel_testing) {
    refresh_dft_panel();
    dft_panel->setVisible(true);
    relayout_dft_split();
    QTimer::singleShot(0, split, relayout_dft_split);
  }
  if (cli_dump_dual_fuel_testing) {
    const std::string dump = s100::format_dual_fuel_testing_summary(dft_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (scw_loaded && !cli_dump_safety_contour_wla) {
    refresh_scw_panel();
    scw_panel->setVisible(true);
    relayout_scw_split();
    QTimer::singleShot(0, split, relayout_scw_split);
  }
  if (cli_dump_safety_contour_wla) {
    const std::string dump = s100::format_safety_contour_wla_summary(scw_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (ms_loaded && !cli_dump_mariner_selections) {
    refresh_ms_panel();
    ms_panel->setVisible(true);
    relayout_ms_split();
    QTimer::singleShot(0, split, relayout_ms_split);
  }
  if (cli_dump_mariner_selections) {
    const std::string dump = s100::format_mariner_selections_summary(ms_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (sd_loaded && !cli_dump_safety_contour_display) {
    refresh_sd_panel();
    sd_panel->setVisible(true);
    relayout_sd_split();
    QTimer::singleShot(0, split, relayout_sd_split);
  }
  if (cli_dump_safety_contour_display) {
    const std::string dump = s100::format_safety_contour_display_summary(sd_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (sdl_loaded && !cli_dump_safety_depth_labels) {
    refresh_sdl_panel();
    sdl_panel->setVisible(true);
    relayout_sdl_split();
    QTimer::singleShot(0, split, relayout_sdl_split);
  }
  if (cli_dump_safety_depth_labels) {
    const std::string dump = s100::format_safety_depth_shallow_labels_summary(sdl_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (snp_loaded && !cli_dump_scale_nav_purpose) {
    refresh_snp_panel();
    snp_panel->setVisible(true);
    relayout_snp_split();
    QTimer::singleShot(0, split, relayout_snp_split);
  }
  if (cli_dump_scale_nav_purpose) {
    const std::string dump = s100::format_scale_nav_purpose_summary(snp_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (wdo_loaded && !cli_dump_wla_display_operation) {
    refresh_wdo_panel();
    wdo_panel->setVisible(true);
    relayout_wdo_split();
    QTimer::singleShot(0, split, relayout_wdo_split);
  }
  if (cli_dump_wla_display_operation) {
    const std::string dump = s100::format_wla_display_operation_summary(wdo_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (mob_loaded && !cli_dump_mode_orientation_bars) {
    refresh_mob_panel();
    mob_panel->setVisible(true);
    relayout_mob_split();
    QTimer::singleShot(0, split, relayout_mob_split);
  }
  if (cli_dump_mode_orientation_bars) {
    const std::string dump = s100::format_mode_orientation_bars_summary(mob_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (srl_loaded && !cli_dump_symbols_redraw_legend) {
    refresh_srl_panel();
    srl_panel->setVisible(true);
    relayout_srl_split();
    QTimer::singleShot(0, split, relayout_srl_split);
  }
  if (cli_dump_symbols_redraw_legend) {
    const std::string dump = s100::format_symbols_redraw_legend_summary(srl_report);
    std::fwrite(dump.data(), 1, dump.size(), stdout);
    std::fflush(stdout);
    if (snapshot.isEmpty() && dump_text_boxes.isEmpty() && dump_layers.isEmpty() &&
        dump_pick_report.isEmpty() && cli_dump_legend.isEmpty() && cli_dump_usr.isEmpty()) {
      return 0;
    }
  }
  if (!cli_dump_usr.isEmpty()) {
    std::ofstream out(cli_dump_usr.toStdString(), std::ios::binary);
    out << build_usr_text();
  }
  if (!cli_dump_legend.isEmpty()) {
    std::ofstream out(cli_dump_legend.toStdString(), std::ios::binary);
    out << map->formatEcdisLegendText();
  }

  // Headless: --snapshot / --dump-text-boxes / --dump-layers / --dump-pick-report / --dump-legend (QT_QPA_PLATFORM=offscreen)
  if (!snapshot.isEmpty() || !dump_text_boxes.isEmpty() || !dump_layers.isEmpty() || !dump_pick_report.isEmpty() || !cli_dump_legend.isEmpty() || !cli_dump_usr.isEmpty()) {
    QTimer::singleShot(200, [&win, map, snapshot, dump_layers, dump_pick_report, cli_dump_legend, cli_dump_usr, build_usr_text]() {
      bool ok = true;
      if (!snapshot.isEmpty()) {
        ok = win.grab().save(snapshot);
        std::fprintf(ok ? stdout : stderr, "snapshot %s %s\n", ok ? "saved" : "FAILED",
                     snapshot.toUtf8().constData());
      } else {
        (void)win.grab();  // force paint → dump-text-boxes
      }
      if (ok && !dump_layers.isEmpty()) {
        QFile f(dump_layers);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
          std::fprintf(stderr, "dump-layers FAILED %s\n", dump_layers.toUtf8().constData());
          ok = false;
        } else {
          QTextStream out(&f);
          {
            for (const auto& [code, li] : map->activeLayers()) {
              out << QString::fromStdString(li.code) << '\t'
                  << (map->visibility().is_visible(li) ? "on" : "off") << '\n';
            }
          }
          f.close();
          std::fprintf(stdout, "dump-layers saved %s\n", dump_layers.toUtf8().constData());
        }
      }
      if (ok && !dump_pick_report.isEmpty()) {
        QFile pf(dump_pick_report);
        if (!pf.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
          std::fprintf(stderr, "dump-pick-report FAILED %s\n", dump_pick_report.toUtf8().constData());
          ok = false;
        } else {
          QTextStream pout(&pf);
          pout << QString::fromStdString(map->lastSysdbPickReport().format_plain_text());
          pf.close();
          std::fprintf(stdout, "dump-pick-report saved %s\n", dump_pick_report.toUtf8().constData());
        }
      }
      if (ok && !cli_dump_legend.isEmpty()) {
        QFile lf(cli_dump_legend);
        if (!lf.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
          std::fprintf(stderr, "dump-legend FAILED %s\n", cli_dump_legend.toUtf8().constData());
          ok = false;
        } else {
          QTextStream lout(&lf);
          lout << QString::fromStdString(map->formatEcdisLegendText());
          lf.close();
          std::fprintf(stdout, "dump-legend saved %s\n", cli_dump_legend.toUtf8().constData());
        }
      }
      if (ok && !cli_dump_usr.isEmpty()) {
        QFile uf(cli_dump_usr);
        if (!uf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
          std::fprintf(stderr, "dump-update-status-report FAILED %s\n", cli_dump_usr.toUtf8().constData());
          ok = false;
        } else {
          const std::string txt = build_usr_text();
          uf.write(txt.data(), static_cast<qint64>(txt.size()));
          uf.close();
          std::fprintf(stdout, "dump-update-status-report saved %s\n", cli_dump_usr.toUtf8().constData());
        }
      }
      QApplication::exit(ok ? 0 : 1);
    });
  }
  return app.exec();
}

