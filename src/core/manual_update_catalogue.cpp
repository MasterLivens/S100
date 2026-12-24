#include "s100/manual_update_catalogue.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace s100 {

namespace {

std::string trim(const std::string& s) {
  std::size_t b = 0;
  while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  std::size_t e = s.size();
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

std::string to_lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::string normalize_key(const std::string& s) {
  std::string out;
  for (char c : s) {
    if (std::isalnum(static_cast<unsigned char>(c))) {
      out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    } else if (c == '_' || c == '-' || c == ' ') {
      if (!out.empty() && out.back() != '_') out.push_back('_');
    }
  }
  while (!out.empty() && out.back() == '_') out.pop_back();
  return out;
}

bool parse_double(const std::string& v, double* out) {
  const std::string tv = trim(v);
  if (tv.empty()) return false;
  char* end = nullptr;
  const double val = std::strtod(tv.c_str(), &end);
  if (end == tv.c_str() || *end != '\0' || !std::isfinite(val)) return false;
  *out = val;
  return true;
}

bool parse_size(const std::string& v, std::size_t* out) {
  const std::string tv = trim(v);
  if (tv.empty()) return false;
  char* end = nullptr;
  const long val = std::strtol(tv.c_str(), &end, 10);
  if (end == tv.c_str() || *end != '\0' || val < 0) return false;
  *out = static_cast<std::size_t>(val);
  return true;
}

bool parse_bool(const std::string& v, bool* out) {
  const std::string lv = to_lower(trim(v));
  if (lv == "1" || lv == "true" || lv == "yes" || lv == "on") {
    *out = true;
    return true;
  }
  if (lv == "0" || lv == "false" || lv == "no" || lv == "off") {
    *out = false;
    return true;
  }
  return false;
}

const char* action_str(ManualUpdateAction a) {
  switch (a) {
    case ManualUpdateAction::Add: return "ADD";
    case ManualUpdateAction::Delete: return "DELETE";
    case ManualUpdateAction::Modify: return "MODIFY";
  }
  return "ADD";
}

const char* geom_str(ManualUpdateGeometry g) {
  switch (g) {
    case ManualUpdateGeometry::Point: return "Point";
    case ManualUpdateGeometry::Curve: return "Curve";
    case ManualUpdateGeometry::Surface: return "Surface";
  }
  return "Point";
}

const char* alert_str(ManualUpdateAlertLevel lvl) {
  switch (lvl) {
    case ManualUpdateAlertLevel::None: return "NONE";
    case ManualUpdateAlertLevel::Indication: return "INDICATION";
    case ManualUpdateAlertLevel::Warning: return "WARNING";
    case ManualUpdateAlertLevel::Alarm: return "ALARM";
  }
  return "NONE";
}

}  // namespace

const std::vector<ManualUpdateSymbolSpec>& manual_update_symbol_registry() {
  static const std::vector<ManualUpdateSymbolSpec> kRegistry = {
      // Table 8 — Point (8)
      {ManualUpdateSymbolId::Depth, "depth", "Depth", ManualUpdateGeometry::Point,
       "Sounding / depthValue (m)", true, false},
      {ManualUpdateSymbolId::Underwater, "underwater", "Underwater", ManualUpdateGeometry::Point,
       "UnderwaterAwashRock / waterLevelEffect + information", false, true},
      {ManualUpdateSymbolId::Wreck, "wreck", "Wreck", ManualUpdateGeometry::Point,
       "Wreck / valueOfSounding + waterLevelEffect", false, false},
      {ManualUpdateSymbolId::Obstruction, "obstruction", "Obstruction", ManualUpdateGeometry::Point,
       "Obstruction / valueOfSounding + waterLevelEffect", false, false},
      {ManualUpdateSymbolId::Beacon, "beacon", "Beacon", ManualUpdateGeometry::Point,
       "Beacon* / beaconShape + colour", false, false},
      {ManualUpdateSymbolId::Buoy, "buoy", "Buoy", ManualUpdateGeometry::Point,
       "Buoy* / buoyShape + colour", false, false},
      {ManualUpdateSymbolId::CautionVicinity, "caution_vicinity", "Caution (Vicinity)",
       ManualUpdateGeometry::Point, "CautionArea / information", false, true},
      {ManualUpdateSymbolId::CautionObjectMissing, "caution_object_missing",
       "Caution (Object Missing)", ManualUpdateGeometry::Point,
       "CautionArea / missing object information", false, true},
      // Table 9 — Curve (3)
      {ManualUpdateSymbolId::DangerCurve, "danger", "Danger", ManualUpdateGeometry::Curve,
       "Danger line / safety hazard curve", false, false},
      {ManualUpdateSymbolId::CableCurve, "cable", "Cable", ManualUpdateGeometry::Curve,
       "CableSubmarine / CableOverhead", false, false},
      {ManualUpdateSymbolId::OtherCurve, "other", "Other", ManualUpdateGeometry::Curve,
       "Other mariner curve annotation", false, false},
      // Table 10 — Surface (3)
      {ManualUpdateSymbolId::RestrictedArea, "restricted_area", "Restricted Area",
       ManualUpdateGeometry::Surface, "RestrictedAreaNavigational / information", false, true},
      {ManualUpdateSymbolId::CautionArea, "caution_area", "Caution Area",
       ManualUpdateGeometry::Surface, "CautionArea / information", false, true},
      {ManualUpdateSymbolId::OtherSurface, "other", "Other", ManualUpdateGeometry::Surface,
       "Other mariner surface annotation", false, false},
  };
  return kRegistry;
}

std::optional<ManualUpdateSymbolSpec> lookup_manual_update_symbol(
    const std::string& key_or_name,
    ManualUpdateGeometry geometry) {
  const std::string norm = normalize_key(key_or_name);
  if (norm.empty()) return std::nullopt;
  for (const auto& spec : manual_update_symbol_registry()) {
    if (spec.geometry != geometry) continue;
    if (normalize_key(spec.canonical_key) == norm ||
        normalize_key(spec.display_name) == norm) {
      return spec;
    }
  }
  return std::nullopt;
}

bool evaluate_manual_updates(const ManualUpdatesScenario& scenario,
                             ManualUpdatesReport* out,
                             std::string* error) {
  if (!out) {
    if (error) *error = "null output report pointer";
    return false;
  }
  if (!std::isfinite(scenario.safety_contour_m) || !(scenario.safety_contour_m > 0.0)) {
    if (error) *error = "safety_contour_m must be > 0";
    return false;
  }

  ManualUpdatesReport rep;
  rep.safety_contour_m = scenario.safety_contour_m;
  rep.voyage_id = scenario.voyage_id.empty() ? "VOYAGE_CURRENT" : scenario.voyage_id;
  rep.catalogue_symbol_count = manual_update_symbol_registry().size();
  rep.official_enc_preserved = true;
  rep.total_count = scenario.updates.size();

  for (const auto& u : scenario.updates) {
    ManualUpdateEntryResult res;
    res.spec = u;
    res.preserves_official_enc = true;

    // 1. Mandatory provenance (§12.12.1).
    if (trim(u.id).empty()) res.validation_errors.push_back("missing id");
    if (trim(u.source).empty()) res.validation_errors.push_back("missing source");
    if (trim(u.entered_by).empty()) res.validation_errors.push_back("missing entered_by");
    if (trim(u.entered_utc).empty()) res.validation_errors.push_back("missing entered_utc");

    // 2. Action target check.
    if ((u.action == ManualUpdateAction::Delete || u.action == ManualUpdateAction::Modify) &&
        trim(u.target_feature_id).empty()) {
      res.validation_errors.push_back("Delete/Modify requires non-empty target_feature_id");
    }

    // 3. Geometry point count check.
    const std::size_t min_pts = (u.geometry == ManualUpdateGeometry::Point)
                                    ? 1
                                    : (u.geometry == ManualUpdateGeometry::Curve ? 2 : 3);
    if (u.point_count < min_pts) {
      res.validation_errors.push_back(std::string("insufficient point_count for ") +
                                      geom_str(u.geometry));
    }

    // 4. Symbol lookup with strict geometry binding.
    const auto sym = lookup_manual_update_symbol(u.symbol_key, u.geometry);
    if (!sym.has_value()) {
      res.validation_errors.push_back("unknown symbol or geometry mismatch: '" + u.symbol_key + "'");
    } else {
      res.resolved_symbol = sym->id;
      res.resolved_symbol_name = sym->display_name;
      if (sym->requires_depth_value) {
        if (!u.depth_value_m.has_value() || !std::isfinite(*u.depth_value_m)) {
          res.validation_errors.push_back("Depth symbol requires finite depth_value_m");
        }
      }
      if (sym->requires_information_text && trim(u.information_text).empty()) {
        res.validation_errors.push_back(std::string(sym->display_name) +
                                        " requires non-empty information_text");
      }
    }

    res.valid = res.validation_errors.empty();
    if (!res.valid) {
      res.displayed = false;
      res.alert_level = ManualUpdateAlertLevel::None;
      res.alert_category = "Invalid";
      ++rep.invalid_count;
      rep.results.push_back(std::move(res));
      continue;
    }

    ++rep.valid_count;
    if (u.archived) {
      res.displayed = false;
      res.alert_level = ManualUpdateAlertLevel::None;
      res.alert_category = "Archived";
      ++rep.archived_count;
      rep.results.push_back(std::move(res));
      continue;
    }

    res.displayed = true;
    ++rep.active_count;

    // 5. Equivalent alert / indication classification (§12.12.1 & §A.1).
    if (u.action == ManualUpdateAction::Delete) {
      res.alert_level = ManualUpdateAlertLevel::Indication;
      res.alert_category = "Manual Delete Overlay";
    } else {
      switch (*res.resolved_symbol) {
        case ManualUpdateSymbolId::Depth:
          if (*u.depth_value_m <= scenario.safety_contour_m + 1e-9) {
            res.alert_level = ManualUpdateAlertLevel::Alarm;
            res.alert_category = "Safety Contour Hazard";
          } else {
            res.alert_level = ManualUpdateAlertLevel::None;
            res.alert_category = "Deep Sounding";
          }
          break;
        case ManualUpdateSymbolId::Wreck:
        case ManualUpdateSymbolId::Obstruction:
          if (!u.depth_value_m.has_value() ||
              *u.depth_value_m <= scenario.safety_contour_m + 1e-9) {
            res.alert_level = ManualUpdateAlertLevel::Alarm;
            res.alert_category = "Navigational Hazard";
          } else {
            res.alert_level = ManualUpdateAlertLevel::None;
            res.alert_category = "Deep Hazard";
          }
          break;
        case ManualUpdateSymbolId::Underwater:
        case ManualUpdateSymbolId::DangerCurve:
          res.alert_level = ManualUpdateAlertLevel::Warning;
          res.alert_category = "Underwater / Danger";
          break;
        case ManualUpdateSymbolId::CautionVicinity:
        case ManualUpdateSymbolId::CautionObjectMissing:
        case ManualUpdateSymbolId::CautionArea:
        case ManualUpdateSymbolId::RestrictedArea:
        case ManualUpdateSymbolId::CableCurve:
          res.alert_level = ManualUpdateAlertLevel::Indication;
          res.alert_category = "Special Condition";
          break;
        case ManualUpdateSymbolId::Beacon:
        case ManualUpdateSymbolId::Buoy:
        case ManualUpdateSymbolId::OtherCurve:
        case ManualUpdateSymbolId::OtherSurface:
          res.alert_level = ManualUpdateAlertLevel::None;
          res.alert_category = "Aid / Note";
          break;
      }
    }

    if (res.alert_level == ManualUpdateAlertLevel::Alarm) ++rep.alarm_count;
    else if (res.alert_level == ManualUpdateAlertLevel::Warning) ++rep.warning_count;
    else if (res.alert_level == ManualUpdateAlertLevel::Indication) ++rep.indication_count;

    rep.results.push_back(std::move(res));
  }

  *out = std::move(rep);
  return true;
}

bool parse_manual_updates_spec_text(const std::string& text,
                                    ManualUpdatesScenario* out,
                                    std::string* error) {
  if (!out) {
    if (error) *error = "null output scenario pointer";
    return false;
  }
  ManualUpdatesScenario sc;
  std::string section;
  std::istringstream iss(text);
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
    const std::string line = trim(raw_line);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      section = to_lower(trim(line.substr(1, line.size() - 2)));
      if (section == "meta") {
        // OK
      } else if (section == "update") {
        sc.updates.emplace_back();
      } else {
        if (error) {
          *error = "line " + std::to_string(line_no) + ": unknown section [" + section + "]";
        }
        return false;
      }
      continue;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos || section.empty()) {
      if (error) *error = "line " + std::to_string(line_no) + ": malformed key=value";
      return false;
    }
    const std::string key = to_lower(trim(line.substr(0, eq)));
    const std::string val = trim(line.substr(eq + 1));

    auto bad_val = [&]() {
      if (error) {
        *error = "line " + std::to_string(line_no) + ": invalid value for '" + key + "'";
      }
      return false;
    };

    if (section == "meta") {
      if (key == "safety_contour_m") {
        if (!parse_double(val, &sc.safety_contour_m) || !(sc.safety_contour_m > 0.0)) {
          return bad_val();
        }
      } else if (key == "voyage_id") {
        sc.voyage_id = val;
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown key '" + key + "'";
        return false;
      }
    } else if (section == "update") {
      auto& u = sc.updates.back();
      if (key == "id") {
        u.id = val;
      } else if (key == "action") {
        const std::string lv = to_lower(val);
        if (lv == "add") u.action = ManualUpdateAction::Add;
        else if (lv == "delete") u.action = ManualUpdateAction::Delete;
        else if (lv == "modify") u.action = ManualUpdateAction::Modify;
        else return bad_val();
      } else if (key == "geometry") {
        const std::string lv = to_lower(val);
        if (lv == "point") u.geometry = ManualUpdateGeometry::Point;
        else if (lv == "curve") u.geometry = ManualUpdateGeometry::Curve;
        else if (lv == "surface") u.geometry = ManualUpdateGeometry::Surface;
        else return bad_val();
      } else if (key == "symbol") {
        u.symbol_key = val;
      } else if (key == "target_feature_id") {
        u.target_feature_id = val;
      } else if (key == "source") {
        u.source = val;
      } else if (key == "entered_by") {
        u.entered_by = val;
      } else if (key == "entered_utc") {
        u.entered_utc = val;
      } else if (key == "depth_value_m") {
        double dv = 0.0;
        if (!parse_double(val, &dv)) return bad_val();
        u.depth_value_m = dv;
      } else if (key == "water_level_effect") {
        u.water_level_effect = val;
      } else if (key == "information_text") {
        u.information_text = val;
      } else if (key == "point_count") {
        if (!parse_size(val, &u.point_count)) return bad_val();
      } else if (key == "archived") {
        if (!parse_bool(val, &u.archived)) return bad_val();
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown key '" + key + "'";
        return false;
      }
    }
  }

  if (!(sc.safety_contour_m > 0.0)) {
    if (error) *error = "safety_contour_m must be > 0";
    return false;
  }

  *out = std::move(sc);
  return true;
}

bool load_manual_updates_spec_file(const std::filesystem::path& path,
                                   ManualUpdatesScenario* out,
                                   std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "cannot open manual updates spec file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_manual_updates_spec_text(oss.str(), out, error);
}

std::string format_manual_updates_text(const ManualUpdatesReport& report) {
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(1);
  oss << "S-100 Manual Updates Report (S-98 Appendix A & §12.12.1)\n";
  oss << "Voyage: " << report.voyage_id
      << " | SafetyContour: " << report.safety_contour_m << " m"
      << " | Catalogue: " << report.catalogue_symbol_count << " symbols (8P/3C/3S)\n";
  oss << "OfficialENC: " << (report.official_enc_preserved ? "Preserved" : "Modified")
      << " | Total: " << report.total_count
      << " | Active: " << report.active_count
      << " | Archived: " << report.archived_count
      << " | Valid: " << report.valid_count
      << " | Invalid: " << report.invalid_count << "\n";
  oss << "Alerts: alarm=" << report.alarm_count
      << " warning=" << report.warning_count
      << " indication=" << report.indication_count << "\n";
  oss << "Entries (" << report.results.size() << "):\n";
  for (const auto& r : report.results) {
    const std::string st = !r.valid ? "INVALID" : (r.spec.archived ? "ARCHIVED" : "ACTIVE");
    oss << "  - " << (r.spec.id.empty() ? "<no-id>" : r.spec.id)
        << " | " << action_str(r.spec.action)
        << " | " << geom_str(r.spec.geometry)
        << " | " << (r.resolved_symbol_name.empty() ? r.spec.symbol_key : r.resolved_symbol_name)
        << " | alert=" << alert_str(r.alert_level)
        << " | status=" << st
        << " | enc_preserved=" << (r.preserves_official_enc ? "YES" : "NO") << "\n";
  }
  return oss.str();
}

}  // namespace s100
