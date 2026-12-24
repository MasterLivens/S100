#include "s100/physical_display.hpp"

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

bool parse_double(const std::string& v, double* out) {
  const std::string tv = trim(v);
  if (tv.empty()) return false;
  char* end = nullptr;
  const double val = std::strtod(tv.c_str(), &end);
  if (end == tv.c_str() || *end != '\0' || !std::isfinite(val)) return false;
  *out = val;
  return true;
}

bool parse_int(const std::string& v, int* out) {
  const std::string tv = trim(v);
  if (tv.empty()) return false;
  char* end = nullptr;
  const long val = std::strtol(tv.c_str(), &end, 10);
  if (end == tv.c_str() || *end != '\0') return false;
  *out = static_cast<int>(val);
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

const char* redraw_kind_str(RedrawEventKind k) {
  switch (k) {
    case RedrawEventKind::RouteMonitoring: return "RouteMonitoring";
    case RedrawEventKind::MarinerDemand: return "MarinerDemand";
  }
  return "RouteMonitoring";
}

const char* redraw_verdict_str(RedrawVerdict v) {
  switch (v) {
    case RedrawVerdict::Pass: return "PASS";
    case RedrawVerdict::PassWithNotice: return "PASS_NOTICE";
    case RedrawVerdict::Fail: return "FAIL";
  }
  return "FAIL";
}

}  // namespace

double compute_zoom_effective_size(double nominal_mm,
                                   double zoom_factor,
                                   bool hold_constant_on_zoom_in) {
  if (zoom_factor <= 1.0) {
    return nominal_mm;
  }
  if (hold_constant_on_zoom_in) {
    return nominal_mm;
  }
  return nominal_mm * zoom_factor;
}

bool evaluate_physical_display(const PhysicalDisplayScenario& scenario,
                               PhysicalDisplayReport* out,
                               std::string* error) {
  if (!out) {
    if (error) *error = "null output report pointer";
    return false;
  }
  const auto& d = scenario.display;
  if (!std::isfinite(d.width_mm) || !std::isfinite(d.height_mm) ||
      !(d.width_mm > 0.0) || !(d.height_mm > 0.0) || d.width_px <= 0 || d.height_px <= 0) {
    if (error) *error = "display width_mm, height_mm, width_px, height_px must all be > 0";
    return false;
  }

  PhysicalDisplayReport rep;
  rep.display = d;
  if (rep.display.display_id.empty()) rep.display.display_id = "ECDIS_CHART_DISPLAY";

  rep.short_side_mm = std::min(d.width_mm, d.height_mm);
  rep.min_lines_per_mm = 864.0 / rep.short_side_mm;
  rep.max_pixel_pitch_mm = rep.short_side_mm / 864.0;
  rep.res_x_lines_per_mm = static_cast<double>(d.width_px) / d.width_mm;
  rep.res_y_lines_per_mm = static_cast<double>(d.height_px) / d.height_mm;
  rep.pitch_x_mm = d.width_mm / static_cast<double>(d.width_px);
  rep.pitch_y_mm = d.height_mm / static_cast<double>(d.height_px);

  rep.size_ok = (d.width_mm + 1e-9 >= 270.0) && (d.height_mm + 1e-9 >= 270.0);
  rep.resolution_ok = (rep.res_x_lines_per_mm + 1e-9 >= rep.min_lines_per_mm) &&
                      (rep.res_y_lines_per_mm + 1e-9 >= rep.min_lines_per_mm);

  // CHKSYM01 ±1 physical pixel tolerance.
  if (scenario.chksym.present) {
    if (!std::isfinite(scenario.chksym.target_mm) || !(scenario.chksym.target_mm > 0.0) ||
        !std::isfinite(scenario.chksym.measured_x_mm) || scenario.chksym.measured_x_mm < 0.0 ||
        !std::isfinite(scenario.chksym.measured_y_mm) || scenario.chksym.measured_y_mm < 0.0) {
      if (error) *error = "invalid [chksym] target_mm or measured_x/y_mm";
      return false;
    }
    rep.chksym_checked = true;
    rep.chksym_err_x_px =
        std::abs(scenario.chksym.measured_x_mm - scenario.chksym.target_mm) / rep.pitch_x_mm;
    rep.chksym_err_y_px =
        std::abs(scenario.chksym.measured_y_mm - scenario.chksym.target_mm) / rep.pitch_y_mm;
    rep.chksym_ok = (rep.chksym_err_x_px <= 1.0 + 1e-9) && (rep.chksym_err_y_px <= 1.0 + 1e-9);
  } else {
    rep.chksym_checked = false;
    rep.chksym_ok = true;
  }

  // Symbol minimum pixel floor: nominal_mm * (864.0 / 270.0) = nominal_mm * 3.20.
  constexpr double kMinPxPerMm = 864.0 / 270.0;
  for (const auto& s : scenario.symbols) {
    if (!std::isfinite(s.nominal_mm) || !(s.nominal_mm > 0.0) ||
        !std::isfinite(s.drawn_px) || s.drawn_px < 0.0) {
      if (error) *error = "invalid [symbol] nominal_mm or drawn_px for '" + s.name + "'";
      return false;
    }
    SymbolPixelCheckResult r;
    r.spec = s;
    r.min_required_px = s.nominal_mm * kMinPxPerMm;
    r.pass = (s.drawn_px + 1e-9 >= r.min_required_px);
    if (r.pass) ++rep.symbol_pass_count;
    else ++rep.symbol_fail_count;
    rep.symbol_results.push_back(std::move(r));
  }

  // Zoom size preservation (§10.1.3).
  for (const auto& z : scenario.zooms) {
    if (!std::isfinite(z.zoom_factor) || !(z.zoom_factor > 0.0) ||
        !std::isfinite(z.nominal_symbol_mm) || z.nominal_symbol_mm < 0.0 ||
        !std::isfinite(z.observed_symbol_mm) || z.observed_symbol_mm < 0.0 ||
        !std::isfinite(z.nominal_text_mm) || z.nominal_text_mm < 0.0 ||
        !std::isfinite(z.observed_text_mm) || z.observed_text_mm < 0.0) {
      if (error) *error = "invalid [zoom] parameters for '" + z.label + "'";
      return false;
    }
    ZoomCheckResult r;
    r.spec = z;
    r.expected_symbol_mm =
        compute_zoom_effective_size(z.nominal_symbol_mm, z.zoom_factor, z.hold_constant_on_zoom_in);
    r.expected_text_mm =
        compute_zoom_effective_size(z.nominal_text_mm, z.zoom_factor, z.hold_constant_on_zoom_in);

    if (z.zoom_factor < 1.0) {
      // Zoom-out: MUST NOT shrink below nominal.
      r.symbol_pass = (z.observed_symbol_mm + 1e-9 >= z.nominal_symbol_mm);
      r.text_pass = (z.observed_text_mm + 1e-9 >= z.nominal_text_mm);
      r.detail = (r.symbol_pass && r.text_pass) ? "zoom-out preserved >= nominal"
                                                : "zoom-out shrank symbol/text below nominal";
    } else if (z.zoom_factor > 1.0 && z.hold_constant_on_zoom_in) {
      r.symbol_pass = (std::abs(z.observed_symbol_mm - z.nominal_symbol_mm) <= 1e-6);
      r.text_pass = (std::abs(z.observed_text_mm - z.nominal_text_mm) <= 1e-6);
      r.detail = (r.symbol_pass && r.text_pass) ? "zoom-in held constant"
                                                : "zoom-in deviated from constant nominal";
    } else {
      r.symbol_pass = (z.observed_symbol_mm + 1e-9 >= z.nominal_symbol_mm);
      r.text_pass = (z.observed_text_mm + 1e-9 >= z.nominal_text_mm);
      r.detail = (r.symbol_pass && r.text_pass) ? "zoom size >= nominal"
                                                : "observed size below nominal";
    }
    r.pass = r.symbol_pass && r.text_pass;
    if (r.pass) ++rep.zoom_pass_count;
    else ++rep.zoom_fail_count;
    rep.zoom_results.push_back(std::move(r));
  }

  // Redraw time gate (§19.1).
  for (const auto& rd : scenario.redraws) {
    if (!std::isfinite(rd.elapsed_ms) || rd.elapsed_ms < 0.0) {
      if (error) *error = "invalid [redraw] elapsed_ms for '" + rd.label + "'";
      return false;
    }
    RedrawCheckResult r;
    r.spec = rd;
    if (rd.kind == RedrawEventKind::RouteMonitoring) {
      if (rd.elapsed_ms < 5000.0) {
        r.verdict = RedrawVerdict::Pass;
        r.pass = true;
        r.detail = "< 5000 ms route monitoring";
        ++rep.redraw_pass_count;
      } else {
        r.verdict = RedrawVerdict::Fail;
        r.pass = false;
        r.detail = ">= 5000 ms route monitoring violation";
        ++rep.redraw_fail_count;
      }
    } else {
      if (rd.elapsed_ms < 5000.0) {
        r.verdict = RedrawVerdict::Pass;
        r.pass = true;
        r.detail = "< 5000 ms mariner demand";
        ++rep.redraw_pass_count;
      } else if (rd.mariner_informed && rd.route_monitoring_continued) {
        r.verdict = RedrawVerdict::PassWithNotice;
        r.pass = true;
        r.detail = ">= 5000 ms mariner informed & monitoring continued";
        ++rep.redraw_notice_count;
      } else {
        r.verdict = RedrawVerdict::Fail;
        r.pass = false;
        r.detail = ">= 5000 ms missing mariner notice or monitoring continuity";
        ++rep.redraw_fail_count;
      }
    }
    rep.redraw_results.push_back(std::move(r));
  }

  rep.overall_pass = rep.size_ok && rep.resolution_ok && rep.chksym_ok &&
                     rep.symbol_fail_count == 0 && rep.zoom_fail_count == 0 &&
                     rep.redraw_fail_count == 0;
  *out = std::move(rep);
  return true;
}

bool parse_physical_display_spec_text(const std::string& text,
                                      PhysicalDisplayScenario* out,
                                      std::string* error) {
  if (!out) {
    if (error) *error = "null output scenario pointer";
    return false;
  }
  PhysicalDisplayScenario sc;
  bool has_display = false;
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
      if (section == "display") {
        has_display = true;
      } else if (section == "chksym") {
        sc.chksym.present = true;
      } else if (section == "symbol") {
        sc.symbols.emplace_back();
      } else if (section == "zoom") {
        sc.zooms.emplace_back();
      } else if (section == "redraw") {
        sc.redraws.emplace_back();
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

    if (section == "display") {
      if (key == "display_id") sc.display.display_id = val;
      else if (key == "width_mm") { if (!parse_double(val, &sc.display.width_mm)) return bad_val(); }
      else if (key == "height_mm") { if (!parse_double(val, &sc.display.height_mm)) return bad_val(); }
      else if (key == "width_px") { if (!parse_int(val, &sc.display.width_px)) return bad_val(); }
      else if (key == "height_px") { if (!parse_int(val, &sc.display.height_px)) return bad_val(); }
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown key '" + key + "'";
        return false;
      }
    } else if (section == "chksym") {
      if (key == "target_mm") { if (!parse_double(val, &sc.chksym.target_mm)) return bad_val(); }
      else if (key == "measured_x_mm") { if (!parse_double(val, &sc.chksym.measured_x_mm)) return bad_val(); }
      else if (key == "measured_y_mm") { if (!parse_double(val, &sc.chksym.measured_y_mm)) return bad_val(); }
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown key '" + key + "'";
        return false;
      }
    } else if (section == "symbol") {
      auto& s = sc.symbols.back();
      if (key == "name") s.name = val;
      else if (key == "nominal_mm") { if (!parse_double(val, &s.nominal_mm)) return bad_val(); }
      else if (key == "drawn_px") { if (!parse_double(val, &s.drawn_px)) return bad_val(); }
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown key '" + key + "'";
        return false;
      }
    } else if (section == "zoom") {
      auto& z = sc.zooms.back();
      if (key == "label") z.label = val;
      else if (key == "zoom_factor") { if (!parse_double(val, &z.zoom_factor)) return bad_val(); }
      else if (key == "hold_constant") { if (!parse_bool(val, &z.hold_constant_on_zoom_in)) return bad_val(); }
      else if (key == "nominal_symbol_mm") { if (!parse_double(val, &z.nominal_symbol_mm)) return bad_val(); }
      else if (key == "observed_symbol_mm") { if (!parse_double(val, &z.observed_symbol_mm)) return bad_val(); }
      else if (key == "nominal_text_mm") { if (!parse_double(val, &z.nominal_text_mm)) return bad_val(); }
      else if (key == "observed_text_mm") { if (!parse_double(val, &z.observed_text_mm)) return bad_val(); }
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown key '" + key + "'";
        return false;
      }
    } else if (section == "redraw") {
      auto& r = sc.redraws.back();
      if (key == "label") r.label = val;
      else if (key == "kind") {
        const std::string lv = to_lower(val);
        if (lv == "route_monitoring" || lv == "routemonitoring") {
          r.kind = RedrawEventKind::RouteMonitoring;
        } else if (lv == "mariner_demand" || lv == "marinerdemand") {
          r.kind = RedrawEventKind::MarinerDemand;
        } else {
          return bad_val();
        }
      } else if (key == "elapsed_ms") {
        if (!parse_double(val, &r.elapsed_ms)) return bad_val();
      } else if (key == "mariner_informed") {
        if (!parse_bool(val, &r.mariner_informed)) return bad_val();
      } else if (key == "route_monitoring_continued") {
        if (!parse_bool(val, &r.route_monitoring_continued)) return bad_val();
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown key '" + key + "'";
        return false;
      }
    }
  }

  if (!has_display) {
    if (error) *error = "missing required [display] section";
    return false;
  }

  *out = std::move(sc);
  return true;
}

bool load_physical_display_spec_file(const std::filesystem::path& path,
                                     PhysicalDisplayScenario* out,
                                     std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "cannot open physical display spec file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_physical_display_spec_text(oss.str(), out, error);
}

std::string format_physical_display_text(const PhysicalDisplayReport& report) {
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(2);
  oss << "S-100 Physical Display Compliance Report (S-98 §19.1 & §10.1.2-§10.1.3)\n";
  oss << "Display: " << report.display.display_id
      << " | Overall: " << (report.overall_pass ? "PASS" : "FAIL") << "\n";
  oss << "ChartArea: " << report.display.width_mm << "x" << report.display.height_mm
      << " mm (>=270x270: " << (report.size_ok ? "PASS" : "FAIL") << ")\n";
  oss << "Resolution: " << report.res_x_lines_per_mm << " / " << report.res_y_lines_per_mm
      << " lines/mm vs L_min=" << report.min_lines_per_mm
      << " (s=" << report.short_side_mm << " mm, "
      << (report.resolution_ok ? "PASS" : "FAIL") << ")\n";
  if (report.chksym_checked) {
    oss << "CHKSYM01: err_x=" << report.chksym_err_x_px
        << " px, err_y=" << report.chksym_err_y_px
        << " px (<=1.0 px: " << (report.chksym_ok ? "PASS" : "FAIL") << ")\n";
  } else {
    oss << "CHKSYM01: NOT_CHECKED\n";
  }
  oss << "Symbols: pass=" << report.symbol_pass_count << " fail=" << report.symbol_fail_count << "\n";
  for (const auto& s : report.symbol_results) {
    oss << "  - [SYM] " << s.spec.name << " | drawn=" << s.spec.drawn_px
        << " px >= min=" << s.min_required_px << " px | "
        << (s.pass ? "PASS" : "FAIL") << "\n";
  }
  oss << "Zoom: pass=" << report.zoom_pass_count << " fail=" << report.zoom_fail_count << "\n";
  for (const auto& z : report.zoom_results) {
    oss << "  - [ZOOM] " << z.spec.label << " (x" << z.spec.zoom_factor
        << ") | sym=" << z.spec.observed_symbol_mm << "/" << z.expected_symbol_mm
        << " mm txt=" << z.spec.observed_text_mm << "/" << z.expected_text_mm
        << " mm | " << (z.pass ? "PASS" : "FAIL") << "\n";
  }
  oss << "Redraw: pass=" << report.redraw_pass_count
      << " notice=" << report.redraw_notice_count
      << " fail=" << report.redraw_fail_count << "\n";
  for (const auto& r : report.redraw_results) {
    oss << "  - [REDRAW] " << r.spec.label << " (" << redraw_kind_str(r.spec.kind)
        << ") | " << r.spec.elapsed_ms << " ms | "
        << redraw_verdict_str(r.verdict) << "\n";
  }
  return oss.str();
}

}  // namespace s100
