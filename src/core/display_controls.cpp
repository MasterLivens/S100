#include "s100/display_controls.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace s100 {

namespace {

constexpr double kPctEps = 1e-6;
constexpr int kMinRgbSteps = 256;

const char* kUncalibratedWarningText =
    "Uncalibrated display settings may adversely affect visibility of chart information";

std::string trim(const std::string& s) {
  std::size_t a = 0;
  while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  std::size_t b = s.size();
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return s.substr(a, b - a);
}

std::string to_lower(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

bool parse_bool(const std::string& v, bool* out) {
  const std::string low = to_lower(trim(v));
  if (low == "true" || low == "1" || low == "yes" || low == "on") {
    *out = true;
    return true;
  }
  if (low == "false" || low == "0" || low == "no" || low == "off") {
    *out = false;
    return true;
  }
  return false;
}

bool parse_int(const std::string& v, int* out) {
  const std::string t = trim(v);
  if (t.empty()) return false;
  try {
    std::size_t idx = 0;
    const int val = std::stoi(t, &idx);
    if (idx != t.size()) return false;
    *out = val;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_double(const std::string& v, double* out) {
  const std::string t = trim(v);
  if (t.empty()) return false;
  try {
    std::size_t idx = 0;
    const double val = std::stod(t, &idx);
    if (idx != t.size() || !std::isfinite(val)) return false;
    *out = val;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_lighting(const std::string& v, BridgeLighting* out) {
  const std::string low = to_lower(trim(v));
  if (low == "bright_sunlight") {
    *out = BridgeLighting::BrightSunlight;
    return true;
  }
  if (low == "general_daylight") {
    *out = BridgeLighting::GeneralDaylight;
    return true;
  }
  if (low == "twilight") {
    *out = BridgeLighting::Twilight;
    return true;
  }
  if (low == "night_darkened_bridge") {
    *out = BridgeLighting::NightDarkenedBridge;
    return true;
  }
  return false;
}

bool parse_colour_table(const std::string& v, DisplayColourTable* out) {
  const std::string low = to_lower(trim(v));
  if (low == "day") {
    *out = DisplayColourTable::Day;
    return true;
  }
  if (low == "dusk") {
    *out = DisplayColourTable::Dusk;
    return true;
  }
  if (low == "night") {
    *out = DisplayColourTable::Night;
    return true;
  }
  return false;
}

bool parse_control_mode(const std::string& v, DisplayControlMode* out) {
  const std::string low = to_lower(trim(v));
  if (low == "single_brilliance") {
    *out = DisplayControlMode::SingleBrilliance;
    return true;
  }
  if (low == "contrast_and_brightness") {
    *out = DisplayControlMode::ContrastAndBrightness;
    return true;
  }
  return false;
}

bool parse_channel_kind(const std::string& v, DisplayControlChannelKind* out) {
  const std::string low = to_lower(trim(v));
  if (low == "brilliance") {
    *out = DisplayControlChannelKind::Brilliance;
    return true;
  }
  if (low == "contrast") {
    *out = DisplayControlChannelKind::Contrast;
    return true;
  }
  if (low == "brightness") {
    *out = DisplayControlChannelKind::Brightness;
    return true;
  }
  return false;
}

const char* lighting_name(BridgeLighting l) {
  switch (l) {
    case BridgeLighting::BrightSunlight: return "bright_sunlight";
    case BridgeLighting::GeneralDaylight: return "general_daylight";
    case BridgeLighting::Twilight: return "twilight";
    case BridgeLighting::NightDarkenedBridge: return "night_darkened_bridge";
  }
  return "unknown";
}

const char* colour_table_name(DisplayColourTable t) {
  switch (t) {
    case DisplayColourTable::Day: return "day";
    case DisplayColourTable::Dusk: return "dusk";
    case DisplayColourTable::Night: return "night";
  }
  return "unknown";
}

const char* control_mode_name(DisplayControlMode m) {
  switch (m) {
    case DisplayControlMode::SingleBrilliance: return "single_brilliance";
    case DisplayControlMode::ContrastAndBrightness: return "contrast_and_brightness";
  }
  return "unknown";
}

const char* channel_kind_name(DisplayControlChannelKind k) {
  switch (k) {
    case DisplayControlChannelKind::Brilliance: return "brilliance";
    case DisplayControlChannelKind::Contrast: return "contrast";
    case DisplayControlChannelKind::Brightness: return "brightness";
  }
  return "unknown";
}

const char* verdict_name(DisplayControlsVerdict v) {
  switch (v) {
    case DisplayControlsVerdict::Pass: return "PASS";
    case DisplayControlsVerdict::PassWithWarning: return "PASS_WITH_WARNING";
    case DisplayControlsVerdict::Fail: return "FAIL";
  }
  return "FAIL";
}

bool lighting_matches_table(BridgeLighting lighting, DisplayColourTable table) {
  switch (lighting) {
    case BridgeLighting::BrightSunlight:
      return table == DisplayColourTable::Day;
    case BridgeLighting::GeneralDaylight:
      return table == DisplayColourTable::Day || table == DisplayColourTable::Dusk;
    case BridgeLighting::Twilight:
      return table == DisplayColourTable::Dusk;
    case BridgeLighting::NightDarkenedBridge:
      return table == DisplayColourTable::Night;
  }
  return false;
}

}  // namespace

void reset_to_calibrated(DisplayControlsScenario* scenario) {
  if (!scenario) return;
  for (auto& ch : scenario->controls) {
    ch.current_pct = ch.calibrated_pct;
  }
}

bool evaluate_display_controls(const DisplayControlsScenario& scenario,
                               DisplayControlsReport* out,
                               std::string* error) {
  if (!out) {
    if (error) *error = "null DisplayControlsReport output pointer";
    return false;
  }
  if (scenario.red_steps <= 0 || scenario.green_steps <= 0 || scenario.blue_steps <= 0) {
    if (error) *error = "RGB steps must be positive integers";
    return false;
  }
  for (const auto& ch : scenario.controls) {
    if (!std::isfinite(ch.current_pct) || ch.current_pct < 0.0 || ch.current_pct > 100.0) {
      if (error) *error = "control current_pct out of [0, 100] range";
      return false;
    }
    if (!std::isfinite(ch.calibrated_pct) || ch.calibrated_pct < 0.0 || ch.calibrated_pct > 100.0) {
      if (error) *error = "control calibrated_pct out of [0, 100] range";
      return false;
    }
  }

  DisplayControlsReport rep;
  rep.display_id = scenario.display_id;
  rep.lighting = scenario.lighting;
  rep.colour_table = scenario.colour_table;
  rep.control_mode = scenario.control_mode;
  rep.red_steps = scenario.red_steps;
  rep.green_steps = scenario.green_steps;
  rep.blue_steps = scenario.blue_steps;

  // §19.3.4 Lighting x Colour Table matching matrix
  rep.lighting_table_ok = lighting_matches_table(scenario.lighting, scenario.colour_table);

  // §19.3.2 & §19.3.3 Controls mode, calibration mark/return capability, and uncalibrated warning
  bool has_brilliance = false;
  bool has_contrast = false;
  bool has_brightness = false;
  bool any_mismatched_channel = false;
  bool all_infra_ok = !scenario.controls.empty();
  bool any_dimmed = false;

  rep.channel_results.reserve(scenario.controls.size());
  for (const auto& ch : scenario.controls) {
    DisplayControlChannelResult cr;
    cr.spec = ch;
    cr.delta_pct = ch.current_pct - ch.calibrated_pct;
    cr.is_uncalibrated = std::fabs(cr.delta_pct) > kPctEps;
    cr.infra_ok = ch.calibration_mark_present && ch.can_return_to_calibrated;

    if (cr.delta_pct < -kPctEps) any_dimmed = true;
    if (cr.is_uncalibrated) rep.uncalibrated_warning = true;
    if (!cr.infra_ok) all_infra_ok = false;

    switch (ch.kind) {
      case DisplayControlChannelKind::Brilliance:
        has_brilliance = true;
        if (scenario.control_mode != DisplayControlMode::SingleBrilliance) {
          any_mismatched_channel = true;
        }
        break;
      case DisplayControlChannelKind::Contrast:
        has_contrast = true;
        if (scenario.control_mode != DisplayControlMode::ContrastAndBrightness) {
          any_mismatched_channel = true;
        }
        break;
      case DisplayControlChannelKind::Brightness:
        has_brightness = true;
        if (scenario.control_mode != DisplayControlMode::ContrastAndBrightness) {
          any_mismatched_channel = true;
        }
        break;
    }
    rep.channel_results.push_back(cr);
  }

  bool mode_channels_ok = false;
  if (scenario.control_mode == DisplayControlMode::SingleBrilliance) {
    mode_channels_ok = has_brilliance && !any_mismatched_channel;
  } else {
    mode_channels_ok = has_contrast && has_brightness && !any_mismatched_channel;
  }
  rep.controls_infra_ok = mode_channels_ok && all_infra_ok;

  if (scenario.lighting == BridgeLighting::NightDarkenedBridge &&
      scenario.colour_table == DisplayColourTable::Day && any_dimmed) {
    rep.improper_day_dimming_at_night = true;
  }

  if (rep.uncalibrated_warning) {
    rep.uncalibrated_warning_text = kUncalibratedWarningText;
  }

  // §19.3.4 & §19.6.4 BLKADJ01 mandatory triggers, black cutoff, and LCD guidance
  rep.blkadj_required = scenario.blkadj.control_adjusted || scenario.blkadj.switched_to_night;
  rep.blkadj_trigger_ok = !rep.blkadj_required || scenario.blkadj.blkadj_displayed;
  rep.blkadj_callable_on_demand = scenario.blkadj.blkadj_callable_on_demand;
  rep.black_cutoff_risk = !scenario.blkadj.inner_square_visible;
  rep.black_level_ok = scenario.blkadj.inner_square_visible;

  if (!scenario.blkadj.inner_square_visible) {
    rep.lcd_adjustment_guidance =
        "Turn up brilliance until inner square just appears (or switch colour table)";
  } else if (scenario.blkadj.inner_square_clearly_visible) {
    rep.lcd_adjustment_guidance =
        "Turn down until inner square disappears, then turn up until just visible";
  } else {
    rep.lcd_adjustment_guidance = "Black level properly set";
  }

  // §19.3.5 RGB 256-step capability
  rep.rgb_capability_ok = (scenario.red_steps >= kMinRgbSteps &&
                           scenario.green_steps >= kMinRgbSteps &&
                           scenario.blue_steps >= kMinRgbSteps);

  // Frozen verdict semantics
  const bool hard_ok = rep.lighting_table_ok && rep.controls_infra_ok &&
                       rep.blkadj_trigger_ok && rep.blkadj_callable_on_demand &&
                       rep.black_level_ok && rep.rgb_capability_ok;
  if (!hard_ok) {
    rep.verdict = DisplayControlsVerdict::Fail;
    rep.overall_pass = false;
  } else if (rep.uncalibrated_warning) {
    rep.verdict = DisplayControlsVerdict::PassWithWarning;
    rep.overall_pass = true;
  } else {
    rep.verdict = DisplayControlsVerdict::Pass;
    rep.overall_pass = true;
  }

  *out = std::move(rep);
  return true;
}

bool parse_display_controls_spec_text(const std::string& text,
                                      DisplayControlsScenario* out,
                                      std::string* error) {
  if (!out) {
    if (error) *error = "null DisplayControlsScenario output pointer";
    return false;
  }

  DisplayControlsScenario sc;
  bool seen_display = false;
  bool seen_blkadj = false;
  enum class Section { None, Display, Control, Blkadj };
  Section section = Section::None;

  DisplayControlChannelSpec cur_control;
  bool cur_control_has_name = false;

  auto flush_control = [&]() -> bool {
    if (section != Section::Control) return true;
    if (!cur_control_has_name) {
      if (error) *error = "[control] section missing required 'name' key";
      return false;
    }
    sc.controls.push_back(cur_control);
    cur_control = DisplayControlChannelSpec{};
    cur_control_has_name = false;
    return true;
  };

  std::string body = text;
  if (body.size() >= 3 &&
      static_cast<unsigned char>(body[0]) == 0xEF &&
      static_cast<unsigned char>(body[1]) == 0xBB &&
      static_cast<unsigned char>(body[2]) == 0xBF) {
    body.erase(0, 3);
  }

  std::istringstream iss(body);
  std::string raw_line;
  int line_no = 0;
  while (std::getline(iss, raw_line)) {
    ++line_no;
    std::string line = trim(raw_line);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      if (!flush_control()) return false;
      const std::string sec = to_lower(trim(line.substr(1, line.size() - 2)));
      if (sec == "display") {
        if (seen_display) {
          if (error) *error = "duplicate [display] section at line " + std::to_string(line_no);
          return false;
        }
        seen_display = true;
        section = Section::Display;
      } else if (sec == "control") {
        section = Section::Control;
        cur_control = DisplayControlChannelSpec{};
        cur_control_has_name = false;
      } else if (sec == "blkadj") {
        if (seen_blkadj) {
          if (error) *error = "duplicate [blkadj] section at line " + std::to_string(line_no);
          return false;
        }
        seen_blkadj = true;
        section = Section::Blkadj;
      } else {
        if (error) *error = "unknown section [" + sec + "] at line " + std::to_string(line_no);
        return false;
      }
      continue;
    }

    if (section == Section::None) {
      if (error) *error = "key-value outside section at line " + std::to_string(line_no);
      return false;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos) {
      if (error) *error = "malformed line (missing '=') at line " + std::to_string(line_no);
      return false;
    }
    const std::string key = to_lower(trim(line.substr(0, eq)));
    const std::string val = trim(line.substr(eq + 1));

    if (section == Section::Display) {
      if (key == "display_id") {
        sc.display_id = val;
      } else if (key == "lighting") {
        if (!parse_lighting(val, &sc.lighting)) {
          if (error) *error = "invalid lighting '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "colour_table") {
        if (!parse_colour_table(val, &sc.colour_table)) {
          if (error) *error = "invalid colour_table '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "control_mode") {
        if (!parse_control_mode(val, &sc.control_mode)) {
          if (error) *error = "invalid control_mode '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "red_steps") {
        if (!parse_int(val, &sc.red_steps) || sc.red_steps <= 0) {
          if (error) *error = "invalid red_steps '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "green_steps") {
        if (!parse_int(val, &sc.green_steps) || sc.green_steps <= 0) {
          if (error) *error = "invalid green_steps '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "blue_steps") {
        if (!parse_int(val, &sc.blue_steps) || sc.blue_steps <= 0) {
          if (error) *error = "invalid blue_steps '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else {
        if (error) *error = "unknown [display] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (section == Section::Control) {
      if (key == "name") {
        if (!parse_channel_kind(val, &cur_control.kind)) {
          if (error) *error = "invalid control name '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
        cur_control_has_name = true;
      } else if (key == "current_pct") {
        if (!parse_double(val, &cur_control.current_pct) ||
            cur_control.current_pct < 0.0 || cur_control.current_pct > 100.0) {
          if (error) *error = "invalid current_pct '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "calibrated_pct") {
        if (!parse_double(val, &cur_control.calibrated_pct) ||
            cur_control.calibrated_pct < 0.0 || cur_control.calibrated_pct > 100.0) {
          if (error) *error = "invalid calibrated_pct '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "calibration_mark_present") {
        if (!parse_bool(val, &cur_control.calibration_mark_present)) {
          if (error) *error = "invalid calibration_mark_present '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "can_return_to_calibrated") {
        if (!parse_bool(val, &cur_control.can_return_to_calibrated)) {
          if (error) *error = "invalid can_return_to_calibrated '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else {
        if (error) *error = "unknown [control] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (section == Section::Blkadj) {
      if (key == "control_adjusted") {
        if (!parse_bool(val, &sc.blkadj.control_adjusted)) {
          if (error) *error = "invalid control_adjusted '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "switched_to_night") {
        if (!parse_bool(val, &sc.blkadj.switched_to_night)) {
          if (error) *error = "invalid switched_to_night '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "blkadj_displayed") {
        if (!parse_bool(val, &sc.blkadj.blkadj_displayed)) {
          if (error) *error = "invalid blkadj_displayed '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "blkadj_callable_on_demand") {
        if (!parse_bool(val, &sc.blkadj.blkadj_callable_on_demand)) {
          if (error) *error = "invalid blkadj_callable_on_demand '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "inner_square_visible") {
        if (!parse_bool(val, &sc.blkadj.inner_square_visible)) {
          if (error) *error = "invalid inner_square_visible '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else if (key == "inner_square_clearly_visible") {
        if (!parse_bool(val, &sc.blkadj.inner_square_clearly_visible)) {
          if (error) *error = "invalid inner_square_clearly_visible '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
      } else {
        if (error) *error = "unknown [blkadj] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    }
  }

  if (!flush_control()) return false;
  if (!seen_display) {
    if (error) *error = "missing required [display] section";
    return false;
  }
  if (sc.controls.empty()) {
    if (error) *error = "missing required [control] section (at least one required)";
    return false;
  }

  *out = std::move(sc);
  return true;
}

bool load_display_controls_spec_file(const std::filesystem::path& path,
                                     DisplayControlsScenario* out,
                                     std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    if (error) *error = "unable to open display controls spec file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_display_controls_spec_text(oss.str(), out, error);
}

std::string format_display_controls_text(const DisplayControlsReport& report) {
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(1);
  oss << "IHO S-98 DISPLAY CONTROLS REPORT\n";
  oss << "display_id=" << report.display_id << "\n";
  oss << "lighting=" << lighting_name(report.lighting)
      << " colour_table=" << colour_table_name(report.colour_table)
      << " lighting_table_ok=" << (report.lighting_table_ok ? "true" : "false")
      << " improper_day_dimming_at_night="
      << (report.improper_day_dimming_at_night ? "true" : "false") << "\n";
  oss << "control_mode=" << control_mode_name(report.control_mode)
      << " controls_infra_ok=" << (report.controls_infra_ok ? "true" : "false")
      << " uncalibrated_warning=" << (report.uncalibrated_warning ? "true" : "false") << "\n";
  if (report.uncalibrated_warning) {
    oss << "uncalibrated_warning_text=" << report.uncalibrated_warning_text << "\n";
  }
  oss << "blkadj_required=" << (report.blkadj_required ? "true" : "false")
      << " blkadj_trigger_ok=" << (report.blkadj_trigger_ok ? "true" : "false")
      << " blkadj_callable_on_demand=" << (report.blkadj_callable_on_demand ? "true" : "false")
      << " black_cutoff_risk=" << (report.black_cutoff_risk ? "true" : "false")
      << " black_level_ok=" << (report.black_level_ok ? "true" : "false") << "\n";
  oss << "lcd_adjustment_guidance=" << report.lcd_adjustment_guidance << "\n";
  oss << "rgb_steps=" << report.red_steps << "/" << report.green_steps << "/" << report.blue_steps
      << " rgb_capability_ok=" << (report.rgb_capability_ok ? "true" : "false") << "\n";
  oss << "overall_pass=" << (report.overall_pass ? "true" : "false")
      << " verdict=" << verdict_name(report.verdict) << "\n";
  for (const auto& cr : report.channel_results) {
    oss << "control=" << channel_kind_name(cr.spec.kind)
        << " current_pct=" << cr.spec.current_pct
        << " calibrated_pct=" << cr.spec.calibrated_pct
        << " delta_pct=" << std::showpos << cr.delta_pct << std::noshowpos
        << " uncalibrated=" << (cr.is_uncalibrated ? "true" : "false")
        << " infra_ok=" << (cr.infra_ok ? "true" : "false") << "\n";
  }
  return oss.str();
}

}  // namespace s100
