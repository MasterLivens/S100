#include "s100/alerts.hpp"

#include <pugixml.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <iomanip>
#include <limits>
#include <sstream>
#include <unordered_map>

namespace s100 {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kMetersPerDegLat = 111320.0;
constexpr double kMetersPerNauticalMile = 1852.0;

std::string_view local_name(const char* name) {
  if (!name) return {};
  std::string_view sv(name);
  const std::size_t pos = sv.rfind(':');
  return pos == std::string_view::npos ? sv : sv.substr(pos + 1);
}

std::string trim_copy(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

bool parse_int_strict(std::string_view sv, int& out) {
  const std::string s = trim_copy(sv);
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (!end || *end != '\0') return false;
  if (v < std::numeric_limits<int>::min() || v > std::numeric_limits<int>::max()) return false;
  out = static_cast<int>(v);
  return true;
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

std::string child_text(const pugi::xml_node& parent, std::string_view child_local) {
  for (pugi::xml_node c : parent.children()) {
    if (local_name(c.name()) == child_local) {
      return trim_copy(c.text().as_string(""));
    }
  }
  return {};
}

pugi::xml_node find_child(const pugi::xml_node& parent, std::string_view child_local) {
  for (pugi::xml_node c : parent.children()) {
    if (local_name(c.name()) == child_local) return c;
  }
  return {};
}

const char* attr_val(const pugi::xml_node& node, std::string_view attr_local) {
  for (pugi::xml_attribute a : node.attributes()) {
    if (local_name(a.name()) == attr_local) return a.value();
  }
  return "";
}

void parse_description(const pugi::xml_node& node, std::string& name_out,
                       std::string& desc_out, std::string* lang_out = nullptr) {
  pugi::xml_node d = find_child(node, "description");
  if (!d) return;
  name_out = child_text(d, "name");
  desc_out = child_text(d, "description");
  if (lang_out) *lang_out = child_text(d, "language");
}

void parse_mode_config(const pugi::xml_node& node, AlertModeConfig& out) {
  out.msg_id = attr_val(node, "msg");
  out.highlight_id = attr_val(node, "highlight");
  out.allowed_priorities.clear();
  out.default_priority = AlertPriority::Indication;

  if (pugi::xml_node pnode = find_child(node, "priority")) {
    AlertPriority p = AlertPriority::Indication;
    if (parse_alert_priority(trim_copy(pnode.text().as_string("")), p)) {
      out.default_priority = p;
      out.allowed_priorities.push_back(p);
    }
  }
  if (pugi::xml_node ps = find_child(node, "priorities")) {
    out.priority_label_id = attr_val(ps, "label");
    bool saw_default = false;
    for (pugi::xml_node pn : ps.children()) {
      if (local_name(pn.name()) != "priority") continue;
      AlertPriority p = AlertPriority::Indication;
      if (!parse_alert_priority(trim_copy(pn.text().as_string("")), p)) continue;
      out.allowed_priorities.push_back(p);
      const std::string def = attr_val(pn, "default");
      if (def == "true" || def == "1") {
        out.default_priority = p;
        saw_default = true;
      }
    }
    if (!saw_default && !out.allowed_priorities.empty()) {
      out.default_priority = out.allowed_priorities.front();
    }
  }
}

struct Vec2 {
  double x{0.0};
  double y{0.0};
};

struct LocalProj {
  double lon0{0.0};
  double lat0{0.0};
  double m_per_deg_lon{kMetersPerDegLat};

  void init(double lon, double lat) {
    lon0 = lon;
    lat0 = lat;
    const double c = std::cos(lat0 * kPi / 180.0);
    m_per_deg_lon = std::max(1.0, kMetersPerDegLat * std::abs(c));
  }

  Vec2 to_m(const Point& p) const {
    return {(p.lon - lon0) * m_per_deg_lon, (p.lat - lat0) * kMetersPerDegLat};
  }

  Point to_ll(const Vec2& v) const {
    return {lon0 + v.x / m_per_deg_lon, lat0 + v.y / kMetersPerDegLat};
  }
};

double dist_pt_seg(const Vec2& p, const Vec2& a, const Vec2& b) {
  const double dx = b.x - a.x;
  const double dy = b.y - a.y;
  const double len2 = dx * dx + dy * dy;
  if (len2 <= 1e-12) {
    return std::hypot(p.x - a.x, p.y - a.y);
  }
  double t = ((p.x - a.x) * dx + (p.y - a.y) * dy) / len2;
  t = std::clamp(t, 0.0, 1.0);
  const double qx = a.x + t * dx;
  const double qy = a.y + t * dy;
  return std::hypot(p.x - qx, p.y - qy);
}

double cross2(const Vec2& a, const Vec2& b, const Vec2& c) {
  return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

bool on_segment(const Vec2& a, const Vec2& b, const Vec2& p) {
  return p.x >= std::min(a.x, b.x) - 1e-9 && p.x <= std::max(a.x, b.x) + 1e-9 &&
         p.y >= std::min(a.y, b.y) - 1e-9 && p.y <= std::max(a.y, b.y) + 1e-9;
}

bool segments_intersect(const Vec2& a, const Vec2& b, const Vec2& c, const Vec2& d) {
  const double d1 = cross2(a, b, c);
  const double d2 = cross2(a, b, d);
  const double d3 = cross2(c, d, a);
  const double d4 = cross2(c, d, b);
  if (((d1 > 0 && d2 < 0) || (d1 < 0 && d2 > 0)) &&
      ((d3 > 0 && d4 < 0) || (d3 < 0 && d4 > 0))) {
    return true;
  }
  if (std::abs(d1) < 1e-9 && on_segment(a, b, c)) return true;
  if (std::abs(d2) < 1e-9 && on_segment(a, b, d)) return true;
  if (std::abs(d3) < 1e-9 && on_segment(c, d, a)) return true;
  if (std::abs(d4) < 1e-9 && on_segment(c, d, b)) return true;
  return false;
}

double dist_seg_seg(const Vec2& a, const Vec2& b, const Vec2& c, const Vec2& d) {
  if (segments_intersect(a, b, c, d)) return 0.0;
  return std::min({dist_pt_seg(a, c, d), dist_pt_seg(b, c, d),
                   dist_pt_seg(c, a, b), dist_pt_seg(d, a, b)});
}

double dist_pt_polyline(const Vec2& p, const std::vector<Vec2>& line) {
  if (line.empty()) return std::numeric_limits<double>::infinity();
  if (line.size() == 1) return std::hypot(p.x - line[0].x, p.y - line[0].y);
  double best = std::numeric_limits<double>::infinity();
  for (std::size_t i = 0; i + 1 < line.size(); ++i) {
    best = std::min(best, dist_pt_seg(p, line[i], line[i + 1]));
  }
  return best;
}

double dist_polyline_polyline(const std::vector<Vec2>& l1, const std::vector<Vec2>& l2) {
  if (l1.empty() || l2.empty()) return std::numeric_limits<double>::infinity();
  if (l1.size() == 1) return dist_pt_polyline(l1[0], l2);
  if (l2.size() == 1) return dist_pt_polyline(l2[0], l1);
  double best = std::numeric_limits<double>::infinity();
  for (std::size_t i = 0; i + 1 < l1.size(); ++i) {
    for (std::size_t j = 0; j + 1 < l2.size(); ++j) {
      best = std::min(best, dist_seg_seg(l1[i], l1[i + 1], l2[j], l2[j + 1]));
      if (best <= 0.0) return 0.0;
    }
  }
  return best;
}

bool point_in_ring(const Vec2& p, const std::vector<Vec2>& ring) {
  if (ring.size() < 3) return false;
  bool inside = false;
  for (std::size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++) {
    const double xi = ring[i].x, yi = ring[i].y;
    const double xj = ring[j].x, yj = ring[j].y;
    const bool intersect = ((yi > p.y) != (yj > p.y)) &&
                           (p.x < (xj - xi) * (p.y - yi) / (yj - yi + 1e-30) + xi);
    if (intersect) inside = !inside;
  }
  return inside;
}

double dist_ring_polyline(const std::vector<Vec2>& ring, const std::vector<Vec2>& line) {
  if (ring.size() < 2 || line.empty()) return std::numeric_limits<double>::infinity();
  double best = std::numeric_limits<double>::infinity();
  for (std::size_t i = 0; i < ring.size(); ++i) {
    const Vec2& r0 = ring[i];
    const Vec2& r1 = ring[(i + 1) % ring.size()];
    if (line.size() == 1) {
      best = std::min(best, dist_pt_seg(line[0], r0, r1));
    } else {
      for (std::size_t j = 0; j + 1 < line.size(); ++j) {
        best = std::min(best, dist_seg_seg(r0, r1, line[j], line[j + 1]));
        if (best <= 0.0) return 0.0;
      }
    }
  }
  return best;
}

double dist_geometry_to_centerline(const Geometry& g, const std::vector<Vec2>& center_m,
                                   const LocalProj& proj) {
  if (center_m.empty()) return std::numeric_limits<double>::infinity();
  switch (g.kind) {
    case GeometryKind::Empty:
      return std::numeric_limits<double>::infinity();
    case GeometryKind::Point:
      return dist_pt_polyline(proj.to_m(g.point), center_m);
    case GeometryKind::MultiPoint: {
      double best = std::numeric_limits<double>::infinity();
      for (const Point3& pt : g.multipoint) {
        best = std::min(best, dist_pt_polyline(proj.to_m({pt.lon, pt.lat}), center_m));
      }
      return best;
    }
    case GeometryKind::LineString: {
      std::vector<Vec2> pts;
      pts.reserve(g.line.size());
      for (const Point& pt : g.line) pts.push_back(proj.to_m(pt));
      return dist_polyline_polyline(pts, center_m);
    }
    case GeometryKind::Polygon: {
      if (g.polygon.empty() || g.polygon[0].points.size() < 3) {
        return std::numeric_limits<double>::infinity();
      }
      std::vector<std::vector<Vec2>> rings;
      rings.reserve(g.polygon.size());
      for (const Ring& r : g.polygon) {
        std::vector<Vec2> rm;
        rm.reserve(r.points.size());
        for (const Point& pt : r.points) rm.push_back(proj.to_m(pt));
        rings.push_back(std::move(rm));
      }
      // If any centerline vertex is inside the polygon (in exterior and not in any hole), dist = 0.
      for (const Vec2& cp : center_m) {
        if (point_in_ring(cp, rings[0])) {
          bool in_hole = false;
          for (std::size_t h = 1; h < rings.size(); ++h) {
            if (point_in_ring(cp, rings[h])) {
              in_hole = true;
              break;
            }
          }
          if (!in_hole) return 0.0;
        }
      }
      double best = dist_ring_polyline(rings[0], center_m);
      for (std::size_t h = 1; h < rings.size(); ++h) {
        best = std::min(best, dist_ring_polyline(rings[h], center_m));
      }
      return best;
    }
  }
  return std::numeric_limits<double>::infinity();
}

/** Build a visual capsule/corridor polygon around `center_m` at distance `half_w` meters. */
std::vector<Point> build_corridor_polygon(const std::vector<Vec2>& center_m,
                                          double half_w,
                                          const LocalProj& proj) {
  std::vector<Point> out;
  if (center_m.empty() || half_w <= 0.0) return out;

  if (center_m.size() == 1 ||
      (center_m.size() == 2 &&
       std::hypot(center_m[1].x - center_m[0].x, center_m[1].y - center_m[0].y) < 1e-6)) {
    constexpr int kSteps = 24;
    out.reserve(kSteps + 1);
    for (int i = 0; i <= kSteps; ++i) {
      const double ang = 2.0 * kPi * static_cast<double>(i) / static_cast<double>(kSteps);
      out.push_back(proj.to_ll({center_m[0].x + half_w * std::cos(ang),
                                center_m[0].y + half_w * std::sin(ang)}));
    }
    return out;
  }

  // Filter consecutive duplicate vertices.
  std::vector<Vec2> pts;
  pts.push_back(center_m[0]);
  for (std::size_t i = 1; i < center_m.size(); ++i) {
    if (std::hypot(center_m[i].x - pts.back().x, center_m[i].y - pts.back().y) > 1e-6) {
      pts.push_back(center_m[i]);
    }
  }
  if (pts.size() < 2) return out;

  auto unit_normal_left = [](const Vec2& a, const Vec2& b) -> Vec2 {
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double len = std::hypot(dx, dy);
    if (len <= 1e-12) return {0.0, 1.0};
    return {-dy / len, dx / len};
  };

  std::vector<Vec2> poly;
  // Left side forward
  for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
    const Vec2 n = unit_normal_left(pts[i], pts[i + 1]);
    poly.push_back({pts[i].x + n.x * half_w, pts[i].y + n.y * half_w});
    poly.push_back({pts[i + 1].x + n.x * half_w, pts[i + 1].y + n.y * half_w});
  }
  // Endcap semicircle around pts.back()
  {
    const Vec2& a = pts[pts.size() - 2];
    const Vec2& b = pts.back();
    const double base_ang = std::atan2(b.y - a.y, b.x - a.x);
    constexpr int kArc = 8;
    for (int k = 1; k < kArc; ++k) {
      const double ang = base_ang + (kPi / 2.0) - kPi * static_cast<double>(k) / kArc;
      poly.push_back({b.x + half_w * std::cos(ang), b.y + half_w * std::sin(ang)});
    }
  }
  // Right side backward
  for (std::size_t i = pts.size() - 1; i > 0; --i) {
    const Vec2 n = unit_normal_left(pts[i - 1], pts[i]);
    poly.push_back({pts[i].x - n.x * half_w, pts[i].y - n.y * half_w});
    poly.push_back({pts[i - 1].x - n.x * half_w, pts[i - 1].y - n.y * half_w});
  }
  // Startcap semicircle around pts.front()
  {
    const Vec2& a = pts[0];
    const Vec2& b = pts[1];
    const double base_ang = std::atan2(b.y - a.y, b.x - a.x);
    constexpr int kArc = 8;
    for (int k = 1; k < kArc; ++k) {
      const double ang = base_ang - (kPi / 2.0) - kPi * static_cast<double>(k) / kArc;
      poly.push_back({a.x + half_w * std::cos(ang), a.y + half_w * std::sin(ang)});
    }
  }
  if (!poly.empty()) poly.push_back(poly.front());

  out.reserve(poly.size());
  for (const Vec2& v : poly) out.push_back(proj.to_ll(v));
  return out;
}

const Attribute* find_attr_any(const Feature& f, std::string_view code) {
  for (const Attribute& a : f.attributes) {
    if (a.code == code) return &a;
  }
  return nullptr;
}

const Attribute* find_child_attr(const Feature& f, std::uint16_t parent_idx, std::string_view code) {
  for (const Attribute& a : f.attributes) {
    if (a.parent == parent_idx && a.code == code) return &a;
  }
  return nullptr;
}

int parse_catzoc_code(std::string_view val) {
  const std::string s = trim_copy(val);
  int code = 0;
  if (parse_int_strict(s, code) && code >= 1 && code <= 6) return code;
  if (s == "A1" || s == "a1") return 1;
  if (s == "A2" || s == "a2") return 2;
  if (s == "B" || s == "b") return 3;
  if (s == "C" || s == "c") return 4;
  if (s == "D" || s == "d") return 5;
  if (s == "U" || s == "u") return 6;
  return 0;
}

std::optional<double> extract_hpu_meters(const Feature& f) {
  double best = -1.0;
  if (const Attribute* hpu = find_attr_any(f, "horizontalPositionUncertainty")) {
    double v = 0.0;
    if (parse_double_strict(hpu->value, v) && v > 0.0) {
      best = std::max(best, v);
    }
  }
  for (std::size_t i = 0; i < f.attributes.size(); ++i) {
    if (f.attributes[i].code == "horizontalPositionUncertainty") {
      const Attribute* uf = find_child_attr(f, static_cast<std::uint16_t>(i + 1), "uncertaintyFixed");
      double v = 0.0;
      if (uf && parse_double_strict(uf->value, v) && v > 0.0) {
        best = std::max(best, v);
      }
    }
  }
  if (best > 0.0) return best;
  return std::nullopt;
}

}  // namespace

const char* alert_priority_name(AlertPriority p) {
  switch (p) {
    case AlertPriority::Alarm: return "Alarm";
    case AlertPriority::Warning: return "Warning";
    case AlertPriority::Caution: return "Caution";
    case AlertPriority::Indication: return "Indication";
  }
  return "Indication";
}

bool parse_alert_priority(std::string_view s, AlertPriority& out) {
  const std::string t = trim_copy(s);
  std::string lower;
  lower.reserve(t.size());
  for (char c : t) lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  if (lower == "alarm") { out = AlertPriority::Alarm; return true; }
  if (lower == "warning") { out = AlertPriority::Warning; return true; }
  if (lower == "caution") { out = AlertPriority::Caution; return true; }
  if (lower == "indication") { out = AlertPriority::Indication; return true; }
  return false;
}

const char* alert_check_mode_name(AlertCheckMode m) {
  switch (m) {
    case AlertCheckMode::Off: return "off";
    case AlertCheckMode::RoutePlan: return "plan";
    case AlertCheckMode::RouteMonitor: return "monitor";
  }
  return "off";
}

bool parse_alert_check_mode(std::string_view s, AlertCheckMode& out) {
  const std::string t = trim_copy(s);
  std::string lower;
  lower.reserve(t.size());
  for (char c : t) lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  if (lower == "off") { out = AlertCheckMode::Off; return true; }
  if (lower == "plan" || lower == "routeplan" || lower == "route_plan") {
    out = AlertCheckMode::RoutePlan;
    return true;
  }
  if (lower == "monitor" || lower == "routemonitor" || lower == "route_monitor") {
    out = AlertCheckMode::RouteMonitor;
    return true;
  }
  return false;
}

const AlertMessage* AlertCatalog::find_message(const std::string& id) const {
  auto it = messages.find(id);
  return it == messages.end() ? nullptr : &it->second;
}

const AlertHighlight* AlertCatalog::find_highlight(const std::string& id) const {
  auto it = highlights.find(id);
  return it == highlights.end() ? nullptr : &it->second;
}

const AlertDefinition* AlertCatalog::find_alert(const std::string& id) const {
  auto it = alerts.find(id);
  return it == alerts.end() ? nullptr : &it->second;
}

bool load_alert_catalog(const std::filesystem::path& xml_path,
                        AlertCatalog& out,
                        LoadError* err) {
  out = AlertCatalog{};
  pugi::xml_document doc;
  const pugi::xml_parse_result res = doc.load_file(xml_path.c_str());
  if (!res) {
    if (err) {
      err->kind = std::filesystem::exists(xml_path) ? LoadErrorKind::Parse : LoadErrorKind::Io;
      err->message = std::string("failed to load alert catalog '") + xml_path.string() +
                     "': " + res.description();
    }
    return false;
  }

  pugi::xml_node root = doc.document_element();
  if (!root || local_name(root.name()) != "alertCatalog") {
    if (err) {
      err->kind = LoadErrorKind::Invalid;
      err->message = "alert catalog root element is not <alertCatalog>";
    }
    return false;
  }
  out.version = attr_val(root, "version");

  // <messages>
  if (pugi::xml_node msgs = find_child(root, "messages")) {
    for (pugi::xml_node m : msgs.children()) {
      if (local_name(m.name()) != "message") continue;
      AlertMessage msg;
      msg.id = attr_val(m, "id");
      if (msg.id.empty()) continue;
      parse_description(m, msg.name, msg.description, &msg.language);
      msg.text = child_text(m, "text");
      out.messages[msg.id] = std::move(msg);
    }
  }

  // <highlights>
  if (pugi::xml_node hls = find_child(root, "highlights")) {
    for (pugi::xml_node h : hls.children()) {
      if (local_name(h.name()) != "highlight") continue;
      AlertHighlight hl;
      hl.id = attr_val(h, "id");
      if (hl.id.empty()) continue;
      hl.style = attr_val(h, "style");
      const std::string opt = attr_val(h, "optional");
      hl.optional = (opt == "true" || opt == "1");
      hl.msg_id = attr_val(h, "msg");
      parse_description(h, hl.name, hl.description);
      for (pugi::xml_node vg : h.children()) {
        if (local_name(vg.name()) != "viewingGroup") continue;
        int ref = 0;
        if (parse_int_strict(attr_val(vg, "ref"), ref)) {
          hl.viewing_groups.push_back(ref);
        }
      }
      out.highlights[hl.id] = std::move(hl);
    }
  }

  // <alerts>
  if (pugi::xml_node alts = find_child(root, "alerts")) {
    for (pugi::xml_node a : alts.children()) {
      if (local_name(a.name()) != "alert") continue;
      AlertDefinition def;
      def.id = attr_val(a, "id");
      if (def.id.empty()) continue;
      parse_description(a, def.name, def.description);
      if (pugi::xml_node rm = find_child(a, "routeMonitor")) {
        parse_mode_config(rm, def.route_monitor);
      }
      if (pugi::xml_node rp = find_child(a, "routePlan")) {
        parse_mode_config(rp, def.route_plan);
      }
      out.alerts[def.id] = std::move(def);
    }
  }

  if (out.alerts.empty()) {
    if (err) {
      err->kind = LoadErrorKind::Invalid;
      err->message = "alert catalog contains no <alert> entries";
    }
    return false;
  }
  return true;
}

bool load_alert_catalog_for_pc(const std::filesystem::path& pc_root,
                               AlertCatalog& out,
                               LoadError* err) {
  const std::filesystem::path pc_xml = pc_root / "portrayal_catalogue.xml";
  pugi::xml_document doc;
  const pugi::xml_parse_result res = doc.load_file(pc_xml.c_str());
  if (!res) {
    if (err) {
      err->kind = std::filesystem::exists(pc_xml) ? LoadErrorKind::Parse : LoadErrorKind::Io;
      err->message = std::string("failed to load portrayal_catalogue.xml '") + pc_xml.string() +
                     "': " + res.description();
    }
    return false;
  }

  pugi::xml_node root = doc.document_element();
  pugi::xml_node ac_node = find_child(root, "alertCatalog");
  if (!ac_node) {
    if (err) {
      err->kind = LoadErrorKind::Invalid;
      err->message = "portrayal_catalogue.xml has no <alertCatalog> element";
    }
    return false;
  }
  const std::string fname = child_text(ac_node, "fileName");
  if (fname.empty()) {
    if (err) {
      err->kind = LoadErrorKind::Invalid;
      err->message = "<alertCatalog> has empty <fileName>";
    }
    return false;
  }

  std::filesystem::path candidate = pc_root / fname;
  if (!std::filesystem::exists(candidate)) {
    const std::filesystem::path alt = pc_root / "AlertCatalog" / fname;
    if (std::filesystem::exists(alt)) candidate = alt;
  }
  return load_alert_catalog(candidate, out, err);
}

ParsedAlertReference parse_alert_reference(std::string_view raw) {
  ParsedAlertReference out;
  const std::string s = trim_copy(raw);
  if (s.empty()) return out;

  std::vector<std::string> tokens;
  std::size_t start = 0;
  while (true) {
    const std::size_t comma = s.find(',', start);
    if (comma == std::string::npos) {
      tokens.push_back(trim_copy(std::string_view(s).substr(start)));
      break;
    }
    tokens.push_back(trim_copy(std::string_view(s).substr(start, comma - start)));
    start = comma + 1;
  }

  if (tokens.empty() || tokens[0].empty()) return out;
  if (tokens.size() != 1 && tokens.size() != 3) return out;

  out.alert_id = tokens[0];
  if (tokens.size() == 3) {
    if (!tokens[1].empty()) {
      int vg = 0;
      if (!parse_int_strict(tokens[1], vg)) return ParsedAlertReference{};
      out.plan_viewing_group = vg;
    }
    if (!tokens[2].empty()) {
      int vg = 0;
      if (!parse_int_strict(tokens[2], vg)) return ParsedAlertReference{};
      out.monitor_viewing_group = vg;
    }
  }
  out.valid = true;
  return out;
}

double zoc_table3_horizontal_accuracy_m(int catzoc_code) {
  switch (catzoc_code) {
    case 1: return 5.0;    // A1
    case 2: return 20.0;   // A2
    case 3: return 50.0;   // B
    case 4: return 500.0;  // C
    case 5: return 500.0;  // D
    case 6: return 500.0;  // U (unassessed)
    default: return 500.0;
  }
}

const char* catzoc_code_name(int catzoc_code) {
  switch (catzoc_code) {
    case 1: return "A1";
    case 2: return "A2";
    case 3: return "B";
    case 4: return "C";
    case 5: return "D";
    case 6: return "U";
    default: return "U";
  }
}

RouteAlertCheckResult evaluate_route_alerts(const AlertCatalog& catalog,
                                            const Dataset& dataset,
                                            const std::vector<DrawingInstruction>& instructions,
                                            const RouteAlertCheckRequest& request) {
  RouteAlertCheckResult result;
  result.mode = request.mode;
  result.base_half_width_m = std::max(0.0, request.cross_track_m);
  result.effective_half_width_m = result.base_half_width_m;

  if (request.mode == AlertCheckMode::Off) {
    return result;
  }

  // 1. Build check centerline (lon/lat)
  if (request.mode == AlertCheckMode::RoutePlan) {
    if (request.route.size() < 2) {
      result.warnings.push_back("RoutePlan requires at least 2 waypoints");
      return result;
    }
    result.check_centerline = request.route;
  } else if (request.mode == AlertCheckMode::RouteMonitor) {
    if (!request.own_ship.valid || request.own_ship.lookahead_min <= 0.0 ||
        request.own_ship.speed_kn < 0.0) {
      result.warnings.push_back("RouteMonitor requires valid own_ship and lookahead_min > 0");
      return result;
    }
    const double dist_m =
        request.own_ship.speed_kn * kMetersPerNauticalMile * (request.own_ship.lookahead_min / 60.0);
    result.lookahead_distance_m = dist_m;
    const Point start{request.own_ship.lon, request.own_ship.lat};
    LocalProj ship_proj;
    ship_proj.init(start.lon, start.lat);
    const double rad = request.own_ship.course_deg * kPi / 180.0;
    // Navigational course: 0 deg = North (+y), 90 deg = East (+x)
    const Vec2 end_m{dist_m * std::sin(rad), dist_m * std::cos(rad)};
    const Point end = ship_proj.to_ll(end_m);
    result.check_centerline = {start, end};
  }

  // 2. Initialize local equirectangular projection at centerline centroid
  double mean_lon = 0.0, mean_lat = 0.0;
  for (const Point& p : result.check_centerline) {
    mean_lon += p.lon;
    mean_lat += p.lat;
  }
  mean_lon /= static_cast<double>(result.check_centerline.size());
  mean_lat /= static_cast<double>(result.check_centerline.size());
  LocalProj proj;
  proj.init(mean_lon, mean_lat);

  std::vector<Vec2> center_m;
  center_m.reserve(result.check_centerline.size());
  for (const Point& p : result.check_centerline) center_m.push_back(proj.to_m(p));

  result.base_polygon = build_corridor_polygon(center_m, result.base_half_width_m, proj);

  // 3. Opt-in S-98 §12.10.5 Table 3 ZOC horizontal accuracy extension
  if (request.zoc_extend) {
    double max_ext_m = 0.0;
    std::string active_cat;
    std::size_t qbd_hits = 0;
    for (const Feature& f : dataset.features) {
      if (f.feature_type != "QualityOfBathymetricData") continue;
      const double d = dist_geometry_to_centerline(f.geometry, center_m, proj);
      if (d > result.base_half_width_m) continue;
      ++qbd_hits;

      double ext_m = 0.0;
      std::string cat;
      if (const auto hpu = extract_hpu_meters(f); hpu.has_value()) {
        ext_m = *hpu;
        cat = "HPU";
      }
      if (const Attribute* zoc_attr = find_attr_any(f, "categoryOfZoneOfConfidence")
                                          ? find_attr_any(f, "categoryOfZoneOfConfidence")
                                          : find_attr_any(f, "categoryOfZoneOfConfidenceInData")) {
        const int code = parse_catzoc_code(zoc_attr->value);
        if (code > 0) {
          const double t3 = zoc_table3_horizontal_accuracy_m(code);
          if (ext_m <= 0.0) {
            ext_m = t3;
            cat = catzoc_code_name(code);
          } else if (t3 > ext_m) {
            ext_m = t3;
            cat = catzoc_code_name(code);
          }
        }
      }
      if (ext_m <= 0.0) {
        ext_m = zoc_table3_horizontal_accuracy_m(6);  // U = 500 m
        cat = "U";
      }
      if (ext_m > max_ext_m) {
        max_ext_m = ext_m;
        active_cat = cat;
      }
    }
    if (qbd_hits == 0) {
      // S-98 Table 3: unassessed area defaults to ZOC U (500 m) when ZOC extension is enabled.
      max_ext_m = zoc_table3_horizontal_accuracy_m(6);
      active_cat = "U";
    }
    result.zoc.applied = true;
    result.zoc.category = active_cat;
    result.zoc.extension_m = max_ext_m;
    result.zoc.intersected_quality_features = qbd_hits;
    result.effective_half_width_m = result.base_half_width_m + max_ext_m;
  }

  result.check_polygon = build_corridor_polygon(center_m, result.effective_half_width_m, proj);

  // 4. Emit HighlightOffNotice for any hidden viewing group matching catalog highlights
  std::set<std::pair<std::string, int>> emitted_off_notices;
  for (const auto& [hl_id, hl] : catalog.highlights) {
    for (int vg : hl.viewing_groups) {
      if (request.hidden_viewing_groups.count(vg) > 0) {
        if (emitted_off_notices.insert({hl_id, vg}).second) {
          HighlightOffNotice notice;
          notice.highlight_id = hl_id;
          notice.message_id = hl.msg_id;
          if (const AlertMessage* m = catalog.find_message(hl.msg_id)) {
            notice.message_text = m->text;
          }
          notice.viewing_group = vg;
          result.highlight_off_notices.push_back(std::move(notice));
        }
      }
    }
  }

  // 5. Index dataset features by id for read-only geometry / type lookup
  std::unordered_map<std::uint64_t, const Feature*> feature_by_id;
  feature_by_id.reserve(dataset.features.size());
  for (const Feature& f : dataset.features) {
    feature_by_id[f.id] = &f;
  }

  // 6. Evaluate DrawingInstructions carrying alert_reference; union geometries per (alert_id, feature_id)
  struct HitKey {
    std::string alert_id;
    std::uint64_t feature_id{0};
    bool operator<(const HitKey& o) const {
      if (alert_id != o.alert_id) return alert_id < o.alert_id;
      return feature_id < o.feature_id;
    }
  };
  std::map<HitKey, AlertHit> hit_map;

  for (const DrawingInstruction& inst : instructions) {
    if (inst.alert_reference.empty()) continue;
    const ParsedAlertReference ref = parse_alert_reference(inst.alert_reference);
    if (!ref.valid) continue;

    const AlertDefinition* def = catalog.find_alert(ref.alert_id);
    if (!def) continue;

    // Collect candidate geometries from DrawingInstruction::geometries or Dataset feature fallback
    std::vector<Geometry> geoms = inst.geometries;
    const Feature* feat = nullptr;
    if (auto it = feature_by_id.find(inst.feature_id); it != feature_by_id.end()) {
      feat = it->second;
      if (geoms.empty() && feat->geometry.kind != GeometryKind::Empty) {
        geoms.push_back(feat->geometry);
      }
    }
    if (geoms.empty()) continue;

    double best_dist = std::numeric_limits<double>::infinity();
    std::vector<Geometry> matched_geoms;
    for (const Geometry& g : geoms) {
      const double d = dist_geometry_to_centerline(g, center_m, proj);
      if (d <= result.effective_half_width_m) {
        best_dist = std::min(best_dist, d);
        matched_geoms.push_back(g);
      }
    }
    if (matched_geoms.empty()) continue;

    const AlertModeConfig& mcfg =
        (request.mode == AlertCheckMode::RoutePlan) ? def->route_plan : def->route_monitor;
    AlertPriority prio = mcfg.default_priority;
    if (request.mode == AlertCheckMode::RouteMonitor) {
      if (auto oit = request.priority_overrides.find(def->id);
          oit != request.priority_overrides.end()) {
        const bool allowed =
            std::find(mcfg.allowed_priorities.begin(), mcfg.allowed_priorities.end(),
                      oit->second) != mcfg.allowed_priorities.end();
        if (allowed) {
          prio = oit->second;
        } else {
          result.warnings.push_back("priority override for '" + def->id + "' not allowed");
        }
      }
    }

    const AlertHighlight* hl = catalog.find_highlight(mcfg.highlight_id);
    std::optional<int> eff_vg = (request.mode == AlertCheckMode::RoutePlan)
                                    ? ref.plan_viewing_group
                                    : ref.monitor_viewing_group;
    if (!eff_vg.has_value() && hl && !hl->viewing_groups.empty()) {
      eff_vg = hl->viewing_groups.front();
    }

    bool suppressed = false;
    if (eff_vg.has_value() && request.hidden_viewing_groups.count(*eff_vg) > 0) {
      suppressed = true;
      if (hl && emitted_off_notices.insert({hl->id, *eff_vg}).second) {
        HighlightOffNotice notice;
        notice.highlight_id = hl->id;
        notice.message_id = hl->msg_id;
        if (const AlertMessage* m = catalog.find_message(hl->msg_id)) {
          notice.message_text = m->text;
        }
        notice.viewing_group = *eff_vg;
        result.highlight_off_notices.push_back(std::move(notice));
      }
    }

    const HitKey key{def->id, inst.feature_id};
    auto it = hit_map.find(key);
    if (it == hit_map.end()) {
      AlertHit hit;
      hit.alert_id = def->id;
      hit.priority = prio;
      hit.feature_id = inst.feature_id;
      hit.feature_type = feat ? feat->feature_type : "";
      hit.message_id = mcfg.msg_id;
      if (const AlertMessage* m = catalog.find_message(mcfg.msg_id)) {
        hit.message_text = m->text;
      }
      hit.highlight_id = mcfg.highlight_id;
      hit.highlight_style = hl ? hl->style : "";
      hit.viewing_group = eff_vg;
      hit.highlight_suppressed = suppressed;
      hit.min_distance_m = best_dist;
      hit.geometries = std::move(matched_geoms);
      hit_map.emplace(key, std::move(hit));
    } else {
      AlertHit& existing = it->second;
      existing.min_distance_m = std::min(existing.min_distance_m, best_dist);
      if (static_cast<int>(prio) > static_cast<int>(existing.priority)) {
        existing.priority = prio;
      }
      existing.highlight_suppressed = existing.highlight_suppressed && suppressed;
      for (Geometry& mg : matched_geoms) {
        existing.geometries.push_back(std::move(mg));
      }
    }
  }

  // 7. Sort hits deterministically: (severity desc, alert_id asc, feature_id asc)
  result.hits.reserve(hit_map.size());
  for (auto& [k, h] : hit_map) result.hits.push_back(std::move(h));
  std::sort(result.hits.begin(), result.hits.end(), [](const AlertHit& a, const AlertHit& b) {
    if (a.priority != b.priority) return static_cast<int>(a.priority) > static_cast<int>(b.priority);
    if (a.alert_id != b.alert_id) return a.alert_id < b.alert_id;
    return a.feature_id < b.feature_id;
  });

  // 8. Build S-98 §16 highlights: union of matched spatial objects, Alert BEFORE Indication
  for (const AlertHit& h : result.hits) {
    if (h.highlight_suppressed) continue;
    AlertHighlightDrawItem item;
    item.feature_id = h.feature_id;
    item.alert_id = h.alert_id;
    item.priority = h.priority;
    item.highlight_id = h.highlight_id;
    item.highlight_style = h.highlight_style;
    item.is_alert = is_alert_priority(h.priority);
    item.geometries = h.geometries;
    result.highlights.push_back(std::move(item));
  }
  std::sort(result.highlights.begin(), result.highlights.end(),
            [](const AlertHighlightDrawItem& a, const AlertHighlightDrawItem& b) {
              if (a.is_alert != b.is_alert) return a.is_alert > b.is_alert;
              if (a.priority != b.priority) {
                return static_cast<int>(a.priority) > static_cast<int>(b.priority);
              }
              if (a.alert_id != b.alert_id) return a.alert_id < b.alert_id;
              return a.feature_id < b.feature_id;
            });

  // 9. Sort highlight_off_notices deterministically
  std::sort(result.highlight_off_notices.begin(), result.highlight_off_notices.end(),
            [](const HighlightOffNotice& a, const HighlightOffNotice& b) {
              if (a.highlight_id != b.highlight_id) return a.highlight_id < b.highlight_id;
              return a.viewing_group < b.viewing_group;
            });

  return result;
}

std::string format_alert_check_text(const RouteAlertCheckResult& result) {
  std::ostringstream os;
  os << std::fixed << std::setprecision(1);
  os << "Alerts & Route Check\n";
  os << "Mode: " << alert_check_mode_name(result.mode) << "\n";
  os << "Corridor half-width: base=" << result.base_half_width_m << " m, effective="
     << result.effective_half_width_m << " m\n";
  if (result.mode == AlertCheckMode::RouteMonitor) {
    os << "Look-ahead distance: " << result.lookahead_distance_m << " m\n";
  }
  if (result.zoc.applied) {
    os << "ZOC extension (S-98 Table 3): +" << result.zoc.extension_m << " m (category="
       << result.zoc.category << ", quality_features=" << result.zoc.intersected_quality_features
       << ")\n";
  } else {
    os << "ZOC extension (S-98 Table 3): off\n";
  }
  os << "Hits: " << result.hits.size() << " (Highlights: " << result.highlights.size() << ")\n";
  for (const AlertHit& h : result.hits) {
    os << "  [" << alert_priority_name(h.priority) << "] " << h.alert_id << " feature="
       << h.feature_id;
    if (!h.feature_type.empty()) os << " (" << h.feature_type << ")";
    os << " dist=" << h.min_distance_m << "m";
    if (h.highlight_suppressed) os << " [highlight-off]";
    if (!h.message_text.empty()) os << " — " << h.message_text;
    os << "\n";
  }
  if (!result.highlight_off_notices.empty()) {
    os << "Highlight-Off Notices: " << result.highlight_off_notices.size() << "\n";
    for (const HighlightOffNotice& n : result.highlight_off_notices) {
      os << "  vg=" << n.viewing_group << " " << n.message_id << ": " << n.message_text << "\n";
    }
  }
  if (!result.warnings.empty()) {
    os << "Warnings: " << result.warnings.size() << "\n";
    for (const std::string& w : result.warnings) {
      os << "  " << w << "\n";
    }
  }
  return os.str();
}

}  // namespace s100
