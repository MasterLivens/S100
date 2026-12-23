#include "s100/update_review.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <tuple>

namespace s100 {

namespace {

constexpr double kGeomEps = 1e-9;

std::string trim(std::string_view sv) {
  std::size_t a = 0;
  while (a < sv.size() && std::isspace(static_cast<unsigned char>(sv[a]))) ++a;
  std::size_t b = sv.size();
  while (b > a && std::isspace(static_cast<unsigned char>(sv[b - 1]))) --b;
  return std::string(sv.substr(a, b - a));
}

std::string to_lower_ascii(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (unsigned char c : sv) out.push_back(static_cast<char>(std::tolower(c)));
  return out;
}

UpdateGeometryKind classify_geometry_kind(const Geometry& g) {
  switch (g.kind) {
    case GeometryKind::LineString:
      return UpdateGeometryKind::Curve;
    case GeometryKind::Polygon:
      return UpdateGeometryKind::Surface;
    case GeometryKind::Point:
    case GeometryKind::MultiPoint:
    case GeometryKind::Empty:
    default:
      return UpdateGeometryKind::Point;
  }
}

Point compute_points_centroid(const std::vector<Point>& pts) {
  if (pts.empty()) return {};
  double sx = 0.0, sy = 0.0;
  for (const auto& p : pts) {
    sx += p.lon;
    sy += p.lat;
  }
  return {sx / static_cast<double>(pts.size()), sy / static_cast<double>(pts.size())};
}

Point compute_geometry_anchor(const Geometry& g) {
  switch (g.kind) {
    case GeometryKind::Point:
      return g.point;
    case GeometryKind::MultiPoint: {
      if (g.multipoint.empty()) return {};
      double sx = 0.0, sy = 0.0;
      for (const auto& p : g.multipoint) {
        sx += p.lon;
        sy += p.lat;
      }
      return {sx / static_cast<double>(g.multipoint.size()),
              sy / static_cast<double>(g.multipoint.size())};
    }
    case GeometryKind::LineString: {
      if (g.line.empty()) return {};
      return g.line[g.line.size() / 2];
    }
    case GeometryKind::Polygon: {
      if (g.polygon.empty() || g.polygon.front().points.empty()) return {};
      const auto& ring = g.polygon.front().points;
      std::size_t n = ring.size();
      if (n > 1 && std::abs(ring.front().lon - ring.back().lon) < kGeomEps &&
          std::abs(ring.front().lat - ring.back().lat) < kGeomEps) {
        --n;
      }
      double sx = 0.0, sy = 0.0;
      for (std::size_t i = 0; i < n; ++i) {
        sx += ring[i].lon;
        sy += ring[i].lat;
      }
      return n ? Point{sx / static_cast<double>(n), sy / static_cast<double>(n)} : Point{};
    }
    case GeometryKind::Empty:
    default:
      return {};
  }
}

bool points_equal(const Point& a, const Point& b) {
  return std::abs(a.lon - b.lon) <= kGeomEps && std::abs(a.lat - b.lat) <= kGeomEps;
}

bool geometries_equal(const Geometry& a, const Geometry& b) {
  if (a.kind != b.kind) return false;
  switch (a.kind) {
    case GeometryKind::Empty:
      return true;
    case GeometryKind::Point:
      return points_equal(a.point, b.point);
    case GeometryKind::MultiPoint:
      if (a.multipoint.size() != b.multipoint.size()) return false;
      for (std::size_t i = 0; i < a.multipoint.size(); ++i) {
        if (std::abs(a.multipoint[i].lon - b.multipoint[i].lon) > kGeomEps ||
            std::abs(a.multipoint[i].lat - b.multipoint[i].lat) > kGeomEps ||
            std::abs(a.multipoint[i].z - b.multipoint[i].z) > kGeomEps) {
          return false;
        }
      }
      return true;
    case GeometryKind::LineString:
      if (a.line.size() != b.line.size()) return false;
      for (std::size_t i = 0; i < a.line.size(); ++i) {
        if (!points_equal(a.line[i], b.line[i])) return false;
      }
      return true;
    case GeometryKind::Polygon:
      if (a.polygon.size() != b.polygon.size()) return false;
      for (std::size_t r = 0; r < a.polygon.size(); ++r) {
        const auto& ra = a.polygon[r].points;
        const auto& rb = b.polygon[r].points;
        if (ra.size() != rb.size()) return false;
        for (std::size_t i = 0; i < ra.size(); ++i) {
          if (!points_equal(ra[i], rb[i])) return false;
        }
      }
      return true;
  }
  return true;
}

struct NormAttr {
  std::string code;
  std::string value;
  std::uint16_t index{0};
  std::uint16_t parent{0};
  bool operator<(const NormAttr& o) const {
    return std::tie(code, index, parent, value) < std::tie(o.code, o.index, o.parent, o.value);
  }
  bool operator==(const NormAttr& o) const {
    return std::tie(code, index, parent, value) == std::tie(o.code, o.index, o.parent, o.value);
  }
};

std::vector<NormAttr> normalize_attributes(const std::vector<Attribute>& attrs) {
  std::vector<NormAttr> out;
  out.reserve(attrs.size());
  for (const auto& a : attrs) {
    out.push_back({a.code, a.value, a.index, a.parent});
  }
  std::sort(out.begin(), out.end());
  return out;
}

std::string build_feature_key(const Feature& f, std::size_t occurrence_idx) {
  if (f.id != 0) {
    std::ostringstream oss;
    oss << "id:" << f.id;
    if (occurrence_idx > 0) oss << "#" << occurrence_idx;
    return oss.str();
  }
  if (f.record_id != 0) {
    std::ostringstream oss;
    oss << f.feature_type << "#rcid:" << f.record_id;
    if (occurrence_idx > 0) oss << "#" << occurrence_idx;
    return oss.str();
  }
  const Point a = compute_geometry_anchor(f.geometry);
  std::ostringstream oss;
  oss << f.feature_type << "#geom:" << std::fixed << std::setprecision(6) << a.lon << "," << a.lat
      << "#" << occurrence_idx;
  return oss.str();
}

std::string summarize_attribute_delta(const std::vector<Attribute>& base_attrs,
                                      const std::vector<Attribute>& upd_attrs) {
  std::map<std::string, std::string> bm, um;
  for (const auto& a : base_attrs) {
    if (!a.code.empty()) bm[a.code] += (bm[a.code].empty() ? "" : ";") + a.value;
  }
  for (const auto& a : upd_attrs) {
    if (!a.code.empty()) um[a.code] += (um[a.code].empty() ? "" : ";") + a.value;
  }
  std::set<std::string> changed;
  for (const auto& [k, v] : bm) {
    auto it = um.find(k);
    if (it == um.end() || it->second != v) changed.insert(k);
  }
  for (const auto& [k, v] : um) {
    if (bm.find(k) == bm.end()) changed.insert(k);
  }
  std::ostringstream oss;
  bool first = true;
  for (const auto& k : changed) {
    if (!first) oss << ",";
    oss << k;
    first = false;
  }
  return oss.str();
}

double point_to_segment_dist(double px, double py, const Point& a, const Point& b) {
  const double dx = b.lon - a.lon;
  const double dy = b.lat - a.lat;
  const double len2 = dx * dx + dy * dy;
  if (len2 <= 1e-18) {
    return std::hypot(px - a.lon, py - a.lat);
  }
  double t = ((px - a.lon) * dx + (py - a.lat) * dy) / len2;
  t = std::clamp(t, 0.0, 1.0);
  const double cx = a.lon + t * dx;
  const double cy = a.lat + t * dy;
  return std::hypot(px - cx, py - cy);
}

double distance_to_manual_record(const ManualUpdateRecord& rec, double lon, double lat) {
  if (rec.coordinates.empty()) return std::numeric_limits<double>::infinity();
  if (rec.coordinates.size() == 1) {
    return std::hypot(lon - rec.coordinates[0].lon, lat - rec.coordinates[0].lat);
  }
  double best = std::numeric_limits<double>::infinity();
  for (std::size_t i = 0; i + 1 < rec.coordinates.size(); ++i) {
    best = std::min(best, point_to_segment_dist(lon, lat, rec.coordinates[i], rec.coordinates[i + 1]));
  }
  if (rec.geometry_type == UpdateGeometryKind::Surface && rec.coordinates.size() >= 3) {
    best = std::min(best, point_to_segment_dist(lon, lat, rec.coordinates.back(), rec.coordinates.front()));
  }
  const Point anc = rec.anchor();
  best = std::min(best, std::hypot(lon - anc.lon, lat - anc.lat));
  return best;
}

std::string join_symbols(const HighlightSymbolSet& hs) {
  std::ostringstream oss;
  bool first = true;
  for (const auto& s : hs.point_symbols) {
    if (!first) oss << "+";
    oss << s;
    first = false;
  }
  for (const auto& l : hs.line_styles) {
    if (std::find(hs.point_symbols.begin(), hs.point_symbols.end(), l) != hs.point_symbols.end()) {
      continue;
    }
    if (!first) oss << "+";
    oss << l;
    first = false;
  }
  return oss.str();
}

bool parse_bool_strict(std::string_view sv, bool& out) {
  const std::string low = to_lower_ascii(trim(sv));
  if (low == "true" || low == "1" || low == "yes") {
    out = true;
    return true;
  }
  if (low == "false" || low == "0" || low == "no") {
    out = false;
    return true;
  }
  return false;
}

bool parse_double_strict(std::string_view sv, double& out) {
  const std::string t = trim(sv);
  if (t.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(t.c_str(), &end);
  if (end == t.c_str() || *end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool parse_coords_list(std::string_view sv, std::vector<Point>& out) {
  out.clear();
  std::size_t start = 0;
  while (start < sv.size()) {
    std::size_t semi = sv.find(';', start);
    if (semi == std::string_view::npos) semi = sv.size();
    const std::string token = trim(sv.substr(start, semi - start));
    if (!token.empty()) {
      const auto comma = token.find(',');
      if (comma == std::string::npos) return false;
      double lon = 0.0, lat = 0.0;
      if (!parse_double_strict(token.substr(0, comma), lon) ||
          !parse_double_strict(token.substr(comma + 1), lat)) {
        return false;
      }
      out.push_back({lon, lat});
    }
    start = semi + 1;
  }
  return !out.empty();
}

}  // namespace

HighlightSymbolSet auto_update_highlight_symbols(AutoUpdateChangeKind kind,
                                                 UpdateGeometryKind geom) {
  HighlightSymbolSet out;
  switch (kind) {
    case AutoUpdateChangeKind::Added:
      if (geom == UpdateGeometryKind::Point) {
        out.point_symbols = {"CHRVID01"};
      } else if (geom == UpdateGeometryKind::Curve) {
        out.line_styles = {"CHRVID02"};
      } else {
        out.point_symbols = {"CHRVID01"};
        out.line_styles = {"CHRVID02"};
      }
      break;
    case AutoUpdateChangeKind::Deleted:
      if (geom == UpdateGeometryKind::Point) {
        out.point_symbols = {"CHRVDEL1"};
      } else if (geom == UpdateGeometryKind::Curve) {
        out.line_styles = {"CHRVDEL2"};
      } else {
        out.point_symbols = {"CHRVDEL1"};
        out.line_styles = {"CHRVDEL2"};
      }
      break;
    case AutoUpdateChangeKind::Modified:
      if (geom == UpdateGeometryKind::Point) {
        out.point_symbols = {"CHRVID01", "CHRVDEL1"};
      } else if (geom == UpdateGeometryKind::Curve) {
        out.line_styles = {"CHRVID02", "CHRVDEL2"};
      } else {
        out.point_symbols = {"CHRVID01", "CHRVDEL1"};
        out.line_styles = {"CHRVID02", "CHRVDEL2"};
      }
      break;
  }
  return out;
}

HighlightSymbolSet manual_update_highlight_symbols(ManualUpdateAction action,
                                                   bool is_non_official) {
  HighlightSymbolSet out;
  if (is_non_official) {
    out.point_symbols = {"CHCRID01"};
    out.line_styles = {"CHCRID01"};
    return out;
  }
  switch (action) {
    case ManualUpdateAction::Add:
      out.point_symbols = {"CHCRID01"};
      out.line_styles = {"CHCRID01"};
      break;
    case ManualUpdateAction::Delete:
      out.point_symbols = {"CHCRDEL1"};
      out.line_styles = {"CHCRDEL1"};
      break;
    case ManualUpdateAction::Modify:
      out.point_symbols = {"CHCRID01", "CHCRDEL1"};
      out.line_styles = {"CHCRID01", "CHCRDEL1"};
      break;
  }
  return out;
}

AutoUpdateDiffResult diff_enc_datasets(const Dataset& base, const Dataset& updated) {
  AutoUpdateDiffResult res;
  res.base_dataset_name = base.dataset_name;
  res.base_edition = base.edition_number;
  res.base_update = base.update_number;
  res.updated_dataset_name = updated.dataset_name;
  res.updated_edition = updated.edition_number;
  res.updated_update = updated.update_number;

  // Map base features by stable key (ignoring UpdateInformation metadata features for diff?
  // No: diff all features, and also extract UpdateInformation features from updated per §12.12.3.2).
  std::map<std::string, const Feature*> base_map;
  {
    std::map<std::string, std::size_t> seen;
    for (const auto& f : base.features) {
      std::string probe = build_feature_key(f, 0);
      const std::size_t occ = seen[probe]++;
      const std::string key = build_feature_key(f, occ);
      base_map[key] = &f;
    }
  }

  std::map<std::string, const Feature*> upd_map;
  {
    std::map<std::string, std::size_t> seen;
    for (const auto& f : updated.features) {
      std::string probe = build_feature_key(f, 0);
      const std::size_t occ = seen[probe]++;
      const std::string key = build_feature_key(f, occ);
      upd_map[key] = &f;

      if (f.feature_type == "UpdateInformation") {
        UpdateInformationItem ui;
        ui.feature_id = f.id;
        ui.geometry = f.geometry;
        ui.anchor = compute_geometry_anchor(f.geometry);
        if (const auto* desc = f.attribute("updateDescription")) {
          ui.update_description = *desc;
        } else if (const auto* txt = f.attribute("text")) {
          ui.update_description = *txt;
        } else if (const auto* info = f.attribute("information")) {
          ui.update_description = *info;
        }
        if (const auto* ref = f.attribute("updateReference")) {
          ui.update_reference = *ref;
        } else if (const auto* src = f.attribute("source")) {
          ui.update_reference = *src;
        }
        if (const auto* sd = f.attribute("sourceDate")) {
          ui.source_date = *sd;
        }
        res.update_information.push_back(std::move(ui));
      }
    }
  }

  // Added & Modified
  for (const auto& [key, uf] : upd_map) {
    auto bit = base_map.find(key);
    if (bit == base_map.end()) {
      AutoUpdateDiffItem item;
      item.feature_key = key;
      item.feature_id = uf->id;
      item.feature_type = uf->feature_type;
      item.change = AutoUpdateChangeKind::Added;
      item.geometry_kind = classify_geometry_kind(uf->geometry);
      item.geometry = uf->geometry;
      item.anchor = compute_geometry_anchor(uf->geometry);
      item.geometry_changed = true;
      item.attributes_changed = !uf->attributes.empty();
      item.summary = "Inserted feature";
      item.highlights = auto_update_highlight_symbols(item.change, item.geometry_kind);
      res.items.push_back(std::move(item));
      ++res.added_count;
    } else {
      const Feature* bf = bit->second;
      const bool type_changed = bf->feature_type != uf->feature_type;
      const bool geom_changed = !geometries_equal(bf->geometry, uf->geometry);
      const bool attr_changed =
          normalize_attributes(bf->attributes) != normalize_attributes(uf->attributes);
      if (type_changed || geom_changed || attr_changed) {
        AutoUpdateDiffItem item;
        item.feature_key = key;
        item.feature_id = uf->id;
        item.feature_type = uf->feature_type;
        item.change = AutoUpdateChangeKind::Modified;
        item.geometry_kind = classify_geometry_kind(uf->geometry);
        item.geometry = uf->geometry;
        item.anchor = compute_geometry_anchor(uf->geometry);
        item.geometry_changed = geom_changed;
        item.attributes_changed = attr_changed || type_changed;
        std::ostringstream sum;
        if (geom_changed) sum << "geometry";
        if (attr_changed || type_changed) {
          if (geom_changed) sum << "+";
          const std::string delta = summarize_attribute_delta(bf->attributes, uf->attributes);
          sum << "attrs(" << (delta.empty() ? "changed" : delta) << ")";
        }
        item.summary = sum.str();
        item.highlights = auto_update_highlight_symbols(item.change, item.geometry_kind);
        res.items.push_back(std::move(item));
        ++res.modified_count;
      }
    }
  }

  // Deleted (preserve geometry & anchor from base for on-demand review!)
  for (const auto& [key, bf] : base_map) {
    if (upd_map.find(key) == upd_map.end()) {
      AutoUpdateDiffItem item;
      item.feature_key = key;
      item.feature_id = bf->id;
      item.feature_type = bf->feature_type;
      item.change = AutoUpdateChangeKind::Deleted;
      item.geometry_kind = classify_geometry_kind(bf->geometry);
      item.geometry = bf->geometry;
      item.anchor = compute_geometry_anchor(bf->geometry);
      item.geometry_changed = true;
      item.attributes_changed = false;
      item.summary = "Deleted feature (geometry retained from base)";
      item.highlights = auto_update_highlight_symbols(item.change, item.geometry_kind);
      res.items.push_back(std::move(item));
      ++res.deleted_count;
    }
  }

  std::sort(res.items.begin(), res.items.end(),
            [](const AutoUpdateDiffItem& a, const AutoUpdateDiffItem& b) {
              return std::tie(a.change, a.feature_type, a.feature_key) <
                     std::tie(b.change, b.feature_type, b.feature_key);
            });

  std::sort(res.update_information.begin(), res.update_information.end(),
            [](const UpdateInformationItem& a, const UpdateInformationItem& b) {
              return std::tie(a.feature_id, a.update_reference, a.update_description) <
                     std::tie(b.feature_id, b.update_reference, b.update_description);
            });

  return res;
}

Point ManualUpdateRecord::anchor() const {
  if (coordinates.empty()) return {};
  if (geometry_type == UpdateGeometryKind::Curve && coordinates.size() > 1) {
    return coordinates[coordinates.size() / 2];
  }
  return compute_points_centroid(coordinates);
}

HighlightSymbolSet ManualUpdateRecord::highlights() const {
  return manual_update_highlight_symbols(action, is_non_official);
}

NoteRgb mariner_note_colour(MarinerNoteOrigin origin, std::string_view palette) {
  const std::string p = to_lower_ascii(palette);
  if (origin == MarinerNoteOrigin::Mariner) {
    // Orange (S-98 §12.12.2)
    if (p == "night") return {165, 85, 10};
    if (p == "dusk") return {210, 115, 20};
    return {255, 140, 0};
  }
  // Manufacturer -> Yellow (S-98 §12.12.2)
  if (p == "night") return {155, 135, 15};
  if (p == "dusk") return {195, 170, 25};
  return {235, 205, 0};
}

void ManualUpdateStore::add_update(ManualUpdateRecord rec) {
  updates.push_back(std::move(rec));
}

void ManualUpdateStore::add_note(MarinerNoteRecord rec) {
  notes.push_back(std::move(rec));
}

bool ManualUpdateStore::archive_update(std::string_view id, bool archived) {
  for (auto& u : updates) {
    if (u.id == id) {
      u.archived = archived;
      return true;
    }
  }
  return false;
}

bool ManualUpdateStore::archive_note(std::string_view id, bool archived) {
  for (auto& n : notes) {
    if (n.id == id) {
      n.archived = archived;
      return true;
    }
  }
  return false;
}

std::size_t ManualUpdateStore::remove_all_non_official() {
  const std::size_t before = updates.size();
  updates.erase(std::remove_if(updates.begin(), updates.end(),
                               [](const ManualUpdateRecord& r) { return r.is_non_official; }),
                updates.end());
  return before - updates.size();
}

std::vector<const ManualUpdateRecord*> ManualUpdateStore::active_updates() const {
  std::vector<const ManualUpdateRecord*> out;
  for (const auto& u : updates) {
    if (!u.archived) out.push_back(&u);
  }
  return out;
}

std::vector<const ManualUpdateRecord*> ManualUpdateStore::archived_updates() const {
  std::vector<const ManualUpdateRecord*> out;
  for (const auto& u : updates) {
    if (u.archived) out.push_back(&u);
  }
  return out;
}

std::vector<const MarinerNoteRecord*> ManualUpdateStore::active_notes() const {
  std::vector<const MarinerNoteRecord*> out;
  for (const auto& n : notes) {
    if (!n.archived) out.push_back(&n);
  }
  return out;
}

std::vector<const MarinerNoteRecord*> ManualUpdateStore::archived_notes() const {
  std::vector<const MarinerNoteRecord*> out;
  for (const auto& n : notes) {
    if (n.archived) out.push_back(&n);
  }
  return out;
}

std::vector<ManualUpdatePickHit> pick_manual_updates(const ManualUpdateStore& store,
                                                     double lon,
                                                     double lat,
                                                     double radius_deg,
                                                     bool include_archived) {
  std::vector<ManualUpdatePickHit> hits;
  if (radius_deg < 0.0) return hits;
  for (const auto& u : store.updates) {
    if (u.archived && !include_archived) continue;
    const double d = distance_to_manual_record(u, lon, lat);
    if (d <= radius_deg) {
      ManualUpdatePickHit h;
      h.id = u.id;
      h.action = u.action;
      h.feature_code = u.feature_code;
      h.target_feature_id = u.target_feature_id;
      h.source = u.source;
      h.entered_by = u.entered_by;
      h.entered_utc = u.entered_utc;
      h.description = u.description;
      h.archived = u.archived;
      h.is_non_official = u.is_non_official;
      h.distance_deg = d;
      hits.push_back(std::move(h));
    }
  }
  std::sort(hits.begin(), hits.end(),
            [](const ManualUpdatePickHit& a, const ManualUpdatePickHit& b) {
              if (std::abs(a.distance_deg - b.distance_deg) > 1e-12) {
                return a.distance_deg < b.distance_deg;
              }
              return a.id < b.id;
            });
  return hits;
}

bool load_manual_updates_file(const std::filesystem::path& path,
                              ManualUpdateStore& out,
                              std::string* err) {
  std::ifstream in(path);
  if (!in.is_open()) {
    if (err) *err = "cannot open manual updates file: " + path.string();
    return false;
  }

  ManualUpdateStore parsed;
  enum class Section { None, Update, Note };
  Section sec = Section::None;
  ManualUpdateRecord cur_u;
  MarinerNoteRecord cur_n;
  bool has_coords = false;
  bool has_lon = false;
  bool has_lat = false;
  std::size_t line_no = 0;

  auto flush_section = [&]() -> bool {
    if (sec == Section::Update) {
      if (cur_u.id.empty() || !has_coords || cur_u.coordinates.empty()) {
        if (err) *err = "incomplete [MANUAL_UPDATE] block (requires id and coords)";
        return false;
      }
      parsed.add_update(std::move(cur_u));
      cur_u = ManualUpdateRecord{};
      has_coords = false;
    } else if (sec == Section::Note) {
      if (cur_n.id.empty() || !has_lon || !has_lat) {
        if (err) *err = "incomplete [MARINER_NOTE] block (requires id, lon, lat)";
        return false;
      }
      parsed.add_note(std::move(cur_n));
      cur_n = MarinerNoteRecord{};
      has_lon = false;
      has_lat = false;
    }
    return true;
  };

  std::string raw;
  while (std::getline(in, raw)) {
    ++line_no;
    const std::string line = trim(raw);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;
    if (line.front() == '[' && line.back() == ']') {
      if (!flush_section()) return false;
      const std::string tag = to_lower_ascii(trim(line.substr(1, line.size() - 2)));
      if (tag == "manual_update") {
        sec = Section::Update;
      } else if (tag == "mariner_note") {
        sec = Section::Note;
      } else {
        if (err) *err = "unknown section [" + tag + "] at line " + std::to_string(line_no);
        return false;
      }
      continue;
    }
    const auto eq = line.find('=');
    if (eq == std::string::npos || sec == Section::None) {
      if (err) *err = "malformed line " + std::to_string(line_no) + ": " + line;
      return false;
    }
    const std::string key = to_lower_ascii(trim(line.substr(0, eq)));
    const std::string val = trim(line.substr(eq + 1));

    if (sec == Section::Update) {
      if (key == "id") {
        cur_u.id = val;
      } else if (key == "action") {
        const std::string lv = to_lower_ascii(val);
        if (lv == "add") cur_u.action = ManualUpdateAction::Add;
        else if (lv == "delete") cur_u.action = ManualUpdateAction::Delete;
        else if (lv == "modify") cur_u.action = ManualUpdateAction::Modify;
        else {
          if (err) *err = "invalid action '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "geometry") {
        const std::string lv = to_lower_ascii(val);
        if (lv == "point") cur_u.geometry_type = UpdateGeometryKind::Point;
        else if (lv == "curve" || lv == "linestring") cur_u.geometry_type = UpdateGeometryKind::Curve;
        else if (lv == "surface" || lv == "polygon") cur_u.geometry_type = UpdateGeometryKind::Surface;
        else {
          if (err) *err = "invalid geometry '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "coords") {
        if (!parse_coords_list(val, cur_u.coordinates)) {
          if (err) *err = "invalid coords at line " + std::to_string(line_no);
          return false;
        }
        has_coords = true;
      } else if (key == "feature_code") {
        cur_u.feature_code = val;
      } else if (key == "target_feature_id") {
        cur_u.target_feature_id = val;
      } else if (key == "source") {
        cur_u.source = val;
      } else if (key == "entered_by") {
        cur_u.entered_by = val;
      } else if (key == "entered_utc") {
        cur_u.entered_utc = val;
      } else if (key == "description") {
        cur_u.description = val;
      } else if (key == "archived") {
        if (!parse_bool_strict(val, cur_u.archived)) {
          if (err) *err = "invalid boolean for archived at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "is_non_official") {
        if (!parse_bool_strict(val, cur_u.is_non_official)) {
          if (err) *err = "invalid boolean for is_non_official at line " + std::to_string(line_no);
          return false;
        }
      } else {
        if (err) *err = "unknown MANUAL_UPDATE key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Section::Note) {
      if (key == "id") {
        cur_n.id = val;
      } else if (key == "kind") {
        const std::string lv = to_lower_ascii(val);
        if (lv == "cautionnote" || lv == "caution") cur_n.kind = MarinerNoteKind::CautionNote;
        else if (lv == "informationnote" || lv == "information" || lv == "info") {
          cur_n.kind = MarinerNoteKind::InformationNote;
        } else {
          if (err) *err = "invalid note kind '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "origin") {
        const std::string lv = to_lower_ascii(val);
        if (lv == "mariner") cur_n.origin = MarinerNoteOrigin::Mariner;
        else if (lv == "manufacturer") cur_n.origin = MarinerNoteOrigin::Manufacturer;
        else {
          if (err) *err = "invalid note origin '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "lon") {
        if (!parse_double_strict(val, cur_n.lon)) {
          if (err) *err = "invalid lon at line " + std::to_string(line_no);
          return false;
        }
        has_lon = true;
      } else if (key == "lat") {
        if (!parse_double_strict(val, cur_n.lat)) {
          if (err) *err = "invalid lat at line " + std::to_string(line_no);
          return false;
        }
        has_lat = true;
      } else if (key == "text") {
        cur_n.text = val;
      } else if (key == "entered_utc") {
        cur_n.entered_utc = val;
      } else if (key == "archived") {
        if (!parse_bool_strict(val, cur_n.archived)) {
          if (err) *err = "invalid boolean for archived at line " + std::to_string(line_no);
          return false;
        }
      } else {
        if (err) *err = "unknown MARINER_NOTE key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    }
  }

  if (!flush_section()) return false;
  out = std::move(parsed);
  return true;
}

std::string_view auto_change_kind_name(AutoUpdateChangeKind kind) {
  switch (kind) {
    case AutoUpdateChangeKind::Added: return "Added";
    case AutoUpdateChangeKind::Deleted: return "Deleted";
    case AutoUpdateChangeKind::Modified: return "Modified";
  }
  return "Unknown";
}

std::string_view update_geometry_kind_name(UpdateGeometryKind kind) {
  switch (kind) {
    case UpdateGeometryKind::Point: return "Point";
    case UpdateGeometryKind::Curve: return "Curve";
    case UpdateGeometryKind::Surface: return "Surface";
  }
  return "Point";
}

std::string_view manual_update_action_name(ManualUpdateAction action) {
  switch (action) {
    case ManualUpdateAction::Add: return "Add";
    case ManualUpdateAction::Delete: return "Delete";
    case ManualUpdateAction::Modify: return "Modify";
  }
  return "Add";
}

std::string_view mariner_note_kind_name(MarinerNoteKind kind) {
  switch (kind) {
    case MarinerNoteKind::CautionNote: return "CautionNote";
    case MarinerNoteKind::InformationNote: return "InformationNote";
  }
  return "InformationNote";
}

std::string_view mariner_note_origin_name(MarinerNoteOrigin origin) {
  switch (origin) {
    case MarinerNoteOrigin::Mariner: return "Mariner";
    case MarinerNoteOrigin::Manufacturer: return "Manufacturer";
  }
  return "Mariner";
}

std::string format_update_review_text(const AutoUpdateDiffResult* auto_diff,
                                      const ManualUpdateStore* manual_store,
                                      bool show_archived) {
  std::ostringstream oss;
  oss << "=== Update Review (S-98 §12.12 & Appendix A) ===\n";

  if (auto_diff != nullptr) {
    oss << "\nAutomatic Update Review:\n";
    oss << "  Base: " << (auto_diff->base_dataset_name.empty() ? "N/A" : auto_diff->base_dataset_name)
        << " (Ed " << auto_diff->base_edition << " Upd " << auto_diff->base_update << ")\n";
    oss << "  Updated: "
        << (auto_diff->updated_dataset_name.empty() ? "N/A" : auto_diff->updated_dataset_name)
        << " (Ed " << auto_diff->updated_edition << " Upd " << auto_diff->updated_update << ")\n";
    oss << "  Summary: Added=" << auto_diff->added_count
        << " Deleted=" << auto_diff->deleted_count
        << " Modified=" << auto_diff->modified_count
        << " UpdateInfo=" << auto_diff->update_information.size() << "\n";
    for (const auto& it : auto_diff->items) {
      oss << "  - [" << auto_change_kind_name(it.change) << "] " << it.feature_type << " ("
          << it.feature_key << ", " << update_geometry_kind_name(it.geometry_kind) << ") | "
          << join_symbols(it.highlights);
      if (!it.summary.empty()) oss << " | " << it.summary;
      oss << "\n";
    }
    if (!auto_diff->update_information.empty()) {
      oss << "  UpdateInformation:\n";
      for (const auto& ui : auto_diff->update_information) {
        oss << "  - #" << ui.feature_id;
        if (!ui.update_reference.empty()) oss << " [" << ui.update_reference << "]";
        if (!ui.source_date.empty()) oss << " (" << ui.source_date << ")";
        if (!ui.update_description.empty()) oss << ": " << ui.update_description;
        oss << "\n";
      }
    }
  }

  if (manual_store != nullptr) {
    auto active_u = manual_store->active_updates();
    auto arch_u = manual_store->archived_updates();
    std::sort(active_u.begin(), active_u.end(),
              [](const ManualUpdateRecord* a, const ManualUpdateRecord* b) { return a->id < b->id; });
    std::sort(arch_u.begin(), arch_u.end(),
              [](const ManualUpdateRecord* a, const ManualUpdateRecord* b) { return a->id < b->id; });

    std::size_t non_official_active = 0;
    for (const auto* u : active_u) {
      if (u->is_non_official) ++non_official_active;
    }

    oss << "\nManual Updates & Non-Official Info:\n";
    oss << "  Active: " << active_u.size() << " (Non-Official: " << non_official_active
        << ") | Archived: " << arch_u.size() << "\n";
    auto emit_update = [&](const ManualUpdateRecord* u, bool archived_tag) {
      oss << "  - ";
      if (archived_tag) oss << "[Archived] ";
      oss << (u->is_non_official ? "[Non-Official] " : "[Manual] ")
          << u->id << " | " << manual_update_action_name(u->action) << " | "
          << (u->feature_code.empty() ? "Feature" : u->feature_code) << " | "
          << join_symbols(u->highlights());
      if (!u->source.empty()) oss << " | src=" << u->source;
      if (!u->entered_by.empty()) oss << " | by=" << u->entered_by;
      if (!u->entered_utc.empty()) oss << " | utc=" << u->entered_utc;
      if (!u->description.empty()) oss << " | " << u->description;
      oss << "\n";
    };
    for (const auto* u : active_u) emit_update(u, false);
    if (show_archived) {
      for (const auto* u : arch_u) emit_update(u, true);
    }

    auto active_n = manual_store->active_notes();
    auto arch_n = manual_store->archived_notes();
    std::sort(active_n.begin(), active_n.end(),
              [](const MarinerNoteRecord* a, const MarinerNoteRecord* b) { return a->id < b->id; });
    std::sort(arch_n.begin(), arch_n.end(),
              [](const MarinerNoteRecord* a, const MarinerNoteRecord* b) { return a->id < b->id; });

    oss << "\nMariner & Manufacturer Notes (§12.12.2):\n";
    oss << "  Active: " << active_n.size() << " | Archived: " << arch_n.size() << "\n";
    auto emit_note = [&](const MarinerNoteRecord* n, bool archived_tag) {
      oss << "  - ";
      if (archived_tag) oss << "[Archived] ";
      oss << n->id << " | " << mariner_note_kind_name(n->kind) << " | "
          << mariner_note_origin_name(n->origin)
          << (n->origin == MarinerNoteOrigin::Mariner ? " [Orange]" : " [Yellow]")
          << " | (" << std::fixed << std::setprecision(4) << n->lon << "," << n->lat << ")";
      if (!n->text.empty()) oss << " | " << n->text;
      oss << "\n";
    };
    for (const auto* n : active_n) emit_note(n, false);
    if (show_archived) {
      for (const auto* n : arch_n) emit_note(n, true);
    }
  }

  return oss.str();
}

}  // namespace s100
