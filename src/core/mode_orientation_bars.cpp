#include "s100/mode_orientation_bars.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <unordered_set>

namespace s100 {

namespace {

std::string trim(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string to_lower(std::string_view sv) {
  std::string out(sv);
  for (char& ch : out) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  return out;
}

bool parse_bool(std::string_view sv, bool& out) {
  const std::string s = to_lower(trim(sv));
  if (s == "true" || s == "1" || s == "yes" || s == "on") { out = true; return true; }
  if (s == "false" || s == "0" || s == "no" || s == "off") { out = false; return true; }
  return false;
}

bool parse_int(std::string_view sv, int& out) {
  const std::string s = trim(sv);
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (end == s.c_str() || *end != '\0') return false;
  out = static_cast<int>(v);
  return true;
}

bool parse_double(std::string_view sv, double& out) {
  const std::string s = trim(sv);
  if (s.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end == s.c_str() || *end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool parse_orientation(std::string_view sv, MobOrientation& out) {
  const std::string s = to_lower(trim(sv));
  if (s == "northup" || s == "north_up" || s == "north-up") { out = MobOrientation::NorthUp; return true; }
  if (s == "courseup" || s == "course_up" || s == "course-up") { out = MobOrientation::CourseUp; return true; }
  if (s == "headup" || s == "head_up" || s == "head-up") { out = MobOrientation::HeadUp; return true; }
  return false;
}

bool parse_motion_mode(std::string_view sv, MobMotionMode& out) {
  const std::string s = to_lower(trim(sv));
  if (s == "relativemotion" || s == "relative_motion" || s == "relative") { out = MobMotionMode::RelativeMotion; return true; }
  if (s == "truemotion" || s == "true_motion" || s == "true") { out = MobMotionMode::TrueMotion; return true; }
  return false;
}

bool parse_bar_kind(std::string_view sv, MobBarKind& out) {
  const std::string s = to_lower(trim(sv));
  if (s == "none") { out = MobBarKind::None; return true; }
  if (s == "scalebar" || s == "scale_bar") { out = MobBarKind::ScaleBar; return true; }
  if (s == "latitudebar" || s == "latitude_bar") { out = MobBarKind::LatitudeBar; return true; }
  return false;
}

void add_issue(ModeOrientationBarsReport& r,
               MobIssueSeverity sev,
               std::string code,
               std::string subject,
               std::string message) {
  if (sev == MobIssueSeverity::Invalid) ++r.invalid_count;
  else ++r.warning_count;
  r.issues.push_back(MobValidationIssue{sev, std::move(code), std::move(subject), std::move(message)});
}

}  // namespace

const char* mob_verdict_name(MobVerdict v) {
  switch (v) {
    case MobVerdict::Valid: return "Valid";
    case MobVerdict::Warning: return "Warning";
    case MobVerdict::Invalid: return "Invalid";
  }
  return "Unknown";
}

const char* mob_orientation_name(MobOrientation o) {
  switch (o) {
    case MobOrientation::NorthUp: return "NorthUp";
    case MobOrientation::CourseUp: return "CourseUp";
    case MobOrientation::HeadUp: return "HeadUp";
  }
  return "Unknown";
}

const char* mob_motion_mode_name(MobMotionMode m) {
  switch (m) {
    case MobMotionMode::RelativeMotion: return "RelativeMotion";
    case MobMotionMode::TrueMotion: return "TrueMotion";
  }
  return "Unknown";
}

const char* mob_bar_kind_name(MobBarKind b) {
  switch (b) {
    case MobBarKind::None: return "None";
    case MobBarKind::ScaleBar: return "ScaleBar";
    case MobBarKind::LatitudeBar: return "LatitudeBar";
  }
  return "Unknown";
}

MobBarKind resolve_expected_mob_bar(int display_scale_den) {
  if (display_scale_den <= 80000) return MobBarKind::ScaleBar;
  return MobBarKind::LatitudeBar;
}

MobScenario builtin_s164_mode_orientation_bars_scenario() {
  MobScenario sc;
  sc.scenario_name = "IHO S-164 §4.1-§4.3 Reference Suite";

  // 1. ModeOrientation1: NorthUp / CourseUp north arrow top-left non-overlapping
  {
    MobCase c;
    c.case_id = "MO_1";
    c.case_name = "ModeOrientation1";
    c.orientation = MobOrientation::CourseUp;
    c.motion_mode = MobMotionMode::RelativeMotion;
    c.display_scale_den = 25000;
    c.own_lat_deg = 50.0;
    c.own_lon_deg = -4.0;
    c.bar_left_margin_mm = 3.0;
    sc.cases.push_back(std::move(c));
  }
  // 2. ModeOrientation2: TrueMotion auto-reset
  {
    MobCase c;
    c.case_id = "MO_2";
    c.case_name = "ModeOrientation2";
    c.orientation = MobOrientation::NorthUp;
    c.motion_mode = MobMotionMode::TrueMotion;
    c.display_scale_den = 45000;
    c.true_motion_auto_reset_supported = true;
    c.true_motion_reset_margin_pct = 25.0;
    c.bar_left_margin_mm = 3.0;
    sc.cases.push_back(std::move(c));
  }
  // 3. ModeOrientation3: Manual chart area & ship position adjust
  {
    MobCase c;
    c.case_id = "MO_3";
    c.case_name = "ModeOrientation3";
    c.orientation = MobOrientation::NorthUp;
    c.motion_mode = MobMotionMode::TrueMotion;
    c.display_scale_den = 52000;
    c.manual_area_adjust_supported = true;
    c.bar_left_margin_mm = 2.5;
    sc.cases.push_back(std::move(c));
  }
  // 4. NoDataAvailable (32°27.88'S 061°20.66'E -> -32.4647, 61.3443)
  {
    MobCase c;
    c.case_id = "NDA_1";
    c.case_name = "NoDataAvailable";
    c.orientation = MobOrientation::NorthUp;
    c.motion_mode = MobMotionMode::TrueMotion;
    c.display_scale_den = 90000;
    c.own_lat_deg = -32.4647;
    c.own_lon_deg = 61.3443;
    c.enc_available = false;
    c.no_enc_indication_shown = true;
    c.bar_left_margin_mm = 3.0;
    sc.cases.push_back(std::move(c));
  }
  // 5. NonNorthUp (HeadUp @ 10 deg/s, 1.5 Hz <= 2.0 Hz)
  {
    MobCase c;
    c.case_id = "NNU_1";
    c.case_name = "NonNorthUp";
    c.orientation = MobOrientation::HeadUp;
    c.motion_mode = MobMotionMode::RelativeMotion;
    c.display_scale_den = 25000;
    c.turn_rate_deg_s = 10.0;
    c.reorient_hz = 1.5;
    c.text_legible = true;
    c.bar_left_margin_mm = 3.0;
    sc.cases.push_back(std::move(c));
  }
  // 6. ScaleBar (1:25,000, 3.0 mm)
  {
    MobCase c;
    c.case_id = "SB_25K";
    c.case_name = "ScaleBar";
    c.orientation = MobOrientation::NorthUp;
    c.motion_mode = MobMotionMode::TrueMotion;
    c.display_scale_den = 25000;
    c.observed_bar = MobBarKind::ScaleBar;
    c.bar_left_margin_mm = 3.0;
    sc.cases.push_back(std::move(c));
  }
  // 7. LatitudeBar (1:300,000, 3.0 mm)
  {
    MobCase c;
    c.case_id = "LB_300K";
    c.case_name = "LatitudeBar";
    c.orientation = MobOrientation::NorthUp;
    c.motion_mode = MobMotionMode::TrueMotion;
    c.display_scale_den = 300000;
    c.observed_bar = MobBarKind::LatitudeBar;
    c.bar_left_margin_mm = 3.0;
    sc.cases.push_back(std::move(c));
  }
  // 8. 1:80,000 boundary case (triggers ScaleThresholdBoundary80k)
  {
    MobCase c;
    c.case_id = "BND_80K";
    c.case_name = "ScaleBoundary80k";
    c.orientation = MobOrientation::NorthUp;
    c.motion_mode = MobMotionMode::TrueMotion;
    c.display_scale_den = 80000;
    c.observed_bar = MobBarKind::ScaleBar;
    c.bar_left_margin_mm = 3.0;
    sc.cases.push_back(std::move(c));
  }

  return sc;
}

ModeOrientationBarsReport evaluate_mode_orientation_bars(const MobScenario& scenario) {
  ModeOrientationBarsReport report;
  report.scenario_name = scenario.scenario_name.empty()
                             ? std::string("S-164 Mode, Orientation & Bars")
                             : scenario.scenario_name;
  report.case_count = static_cast<int>(scenario.cases.size());

  if (scenario.cases.empty()) {
    add_issue(report, MobIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario must contain at least one MobCase.");
    report.verdict = MobVerdict::Invalid;
    return report;
  }

  std::unordered_set<std::string> seen_ids;
  std::string first_no_enc_id;
  std::string first_non_north_id;
  std::string first_80k_id;
  report.results.reserve(scenario.cases.size());

  for (std::size_t i = 0; i < scenario.cases.size(); ++i) {
    const MobCase& c = scenario.cases[i];
    const std::string subj = c.case_id.empty() ? ("case#" + std::to_string(i)) : c.case_id;
    bool ok = true;
    if (c.case_id.empty() || !seen_ids.insert(c.case_id).second) {
      add_issue(report, MobIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "case_id must be non-empty and unique.");
      ok = false;
    }
    if (c.display_scale_den <= 0) {
      add_issue(report, MobIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "display_scale_den must be > 0.");
      ok = false;
    }
    if (!std::isfinite(c.own_lat_deg) || c.own_lat_deg < -90.0 || c.own_lat_deg > 90.0 ||
        !std::isfinite(c.own_lon_deg) || c.own_lon_deg < -180.0 || c.own_lon_deg > 180.0) {
      add_issue(report, MobIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "own_lat_deg must be in [-90,90] and own_lon_deg in [-180,180].");
      ok = false;
    }
    if (!std::isfinite(c.turn_rate_deg_s) || c.turn_rate_deg_s < 0.0 ||
        !std::isfinite(c.reorient_hz) || c.reorient_hz < 0.0 ||
        !std::isfinite(c.bar_left_margin_mm) || !std::isfinite(c.true_motion_reset_margin_pct)) {
      add_issue(report, MobIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "turn_rate_deg_s, reorient_hz, margins must be finite and non-negative.");
      ok = false;
    }

    MobCaseResult res;
    res.case_id = c.case_id;
    res.case_name = c.case_name.empty() ? c.case_id : c.case_name;
    res.orientation = c.orientation;
    res.motion_mode = c.motion_mode;
    res.display_scale_den = c.display_scale_den;
    res.bar_left_margin_mm = c.bar_left_margin_mm;

    if (ok) {
      const bool at_80k = (c.display_scale_den == 80000);
      res.at_80k_boundary = at_80k;
      res.expected_bar = resolve_expected_mob_bar(c.display_scale_den);
      res.effective_bar = (c.observed_bar == MobBarKind::None) ? res.expected_bar : c.observed_bar;
      res.no_enc_warning = (!c.enc_available && c.no_enc_indication_shown);
      res.non_north_up = (c.orientation != MobOrientation::NorthUp);

      if (res.effective_bar == MobBarKind::ScaleBar) ++report.scale_bar_count;
      else if (res.effective_bar == MobBarKind::LatitudeBar) ++report.latitude_bar_count;
      if (!c.enc_available) ++report.no_enc_case_count;
      if (res.non_north_up) ++report.non_north_up_count;

      // North arrow (§4.1 ModeOrientation1)
      if (!c.north_arrow_top_left || c.north_arrow_overlaps_bar) {
        add_issue(report, MobIssueSeverity::Invalid, "NorthArrowMissingOrOverlap", c.case_id,
                  "North arrow must be top-left of chart area without overlapping scale/latitude bar.");
      }
      if (res.non_north_up) {
        if (!c.north_arrow_realigned_true_north) {
          add_issue(report, MobIssueSeverity::Invalid, "NorthArrowNotRealigned", c.case_id,
                    "Non-North-Up orientation requires north arrow realigned to True North.");
        } else if (first_non_north_id.empty()) {
          first_non_north_id = c.case_id;
        }
      }

      // True motion & manual adjust (§4.1 ModeOrientation2-3)
      if (c.motion_mode == MobMotionMode::TrueMotion &&
          (!c.true_motion_auto_reset_supported || c.true_motion_reset_margin_pct <= 0.0)) {
        add_issue(report, MobIssueSeverity::Invalid, "TrueMotionResetUnsupported", c.case_id,
                  "True Motion must support automatic reset at selected distance margin (> 0).");
      }
      if (!c.manual_area_adjust_supported) {
        add_issue(report, MobIssueSeverity::Invalid, "ManualAreaAdjustUnsupported", c.case_id,
                  "ECDIS must support manual chart area and own-ship position adjustment.");
      }

      // No ENC available (§4.1 NoDataAvailable)
      if (!c.enc_available) {
        if (!c.no_enc_indication_shown) {
          add_issue(report, MobIssueSeverity::Invalid, "MissingNoEncIndication", c.case_id,
                    "Area without ENC coverage must display 'No ENC available' indication.");
        } else if (first_no_enc_id.empty()) {
          first_no_enc_id = c.case_id;
        }
      }

      // Non-North-Up reorientation frequency & legibility (§4.1 NonNorthUp)
      if (res.non_north_up) {
        if (c.reorient_hz > 2.0 + 1e-9) {
          add_issue(report, MobIssueSeverity::Invalid, "NonNorthUpRateExceeded", c.case_id,
                    "Non-North-Up symbol/text reorientation rate must be <= 2.0 Hz (or fixed).");
        }
        if (!c.text_legible) {
          add_issue(report, MobIssueSeverity::Invalid, "NonNorthUpTextIllegible", c.case_id,
                    "Non-North-Up symbols and text must remain legible during turn.");
        }
      }

      // ScaleBar vs LatitudeBar (§4.2 / §4.3)
      if (c.observed_bar != MobBarKind::None) {
        if (at_80k) {
          // Both ScaleBar and LatitudeBar permitted at 1:80,000
        } else if (c.observed_bar != res.expected_bar) {
          add_issue(report, MobIssueSeverity::Invalid, "WrongBarForScale", c.case_id,
                    c.display_scale_den < 80000
                        ? "Scale larger than 1:80,000 must display ScaleBar (§4.2)."
                        : "Scale smaller than 1:80,000 must display LatitudeBar (§4.3).");
        }
      }
      if (c.bar_left_margin_mm < 2.0 - 1e-9 || c.bar_left_margin_mm > 4.0 + 1e-9) {
        add_issue(report, MobIssueSeverity::Invalid, "BarMarginOutOfRange", c.case_id,
                  "Scale/Latitude bar left margin must be within [2.0, 4.0] mm.");
      }
      if (at_80k && first_80k_id.empty()) {
        first_80k_id = c.case_id;
      }
    }

    report.results.push_back(std::move(res));
  }

  // Frozen 3 Warning rules
  if (!first_no_enc_id.empty()) {
    add_issue(report, MobIssueSeverity::Warning, "NoEncCoverageWarning", first_no_enc_id,
              "Own ship in area without ENC coverage ('No ENC available' active).");
  }
  if (!first_non_north_id.empty()) {
    add_issue(report, MobIssueSeverity::Warning, "NonNorthUpPresentationActive", first_non_north_id,
              "Non-North-Up presentation active with north arrow realigned to True North.");
  }
  if (!first_80k_id.empty()) {
    add_issue(report, MobIssueSeverity::Warning, "ScaleThresholdBoundary80k", first_80k_id,
              "Display scale is exactly at the 1:80,000 ScaleBar/LatitudeBar transition boundary.");
  }

  if (report.invalid_count > 0) report.verdict = MobVerdict::Invalid;
  else if (report.warning_count > 0) report.verdict = MobVerdict::Warning;
  else report.verdict = MobVerdict::Valid;
  return report;
}

bool parse_mode_orientation_bars_ini(std::string_view text, MobScenario& out, std::string& error) {
  out = MobScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Sec { None, Scenario, Case };
  Sec sec = Sec::None;

  std::size_t pos = 0;
  int lineno = 0;
  while (pos <= text.size()) {
    const std::size_t nl = text.find('\n', pos);
    std::string_view line = (nl == std::string_view::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
    ++lineno;
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    const std::string t = trim(line);

    if (!t.empty() && t[0] != '#' && t[0] != ';') {
      if (t.front() == '[' && t.back() == ']') {
        const std::string name = to_lower(trim(std::string_view(t).substr(1, t.size() - 2)));
        if (name == "scenario") {
          sec = Sec::Scenario;
        } else if (name == "case") {
          sec = Sec::Case;
          out.cases.emplace_back();
        } else {
          error = "Line " + std::to_string(lineno) + ": unknown section [" + name + "]";
          return false;
        }
      } else {
        const std::size_t eq = t.find('=');
        if (eq == std::string::npos) {
          error = "Line " + std::to_string(lineno) + ": expected key = value";
          return false;
        }
        const std::string k = to_lower(trim(std::string_view(t).substr(0, eq)));
        const std::string v = trim(std::string_view(t).substr(eq + 1));

        if (sec == Sec::Scenario) {
          if (k == "scenario_name" || k == "name") out.scenario_name = v;
          else { error = "Line " + std::to_string(lineno) + ": unknown [scenario] key '" + k + "'"; return false; }
        } else if (sec == Sec::Case) {
          MobCase& c = out.cases.back();
          if (k == "case_id") c.case_id = v;
          else if (k == "case_name") c.case_name = v;
          else if (k == "orientation") { if (!parse_orientation(v, c.orientation)) { error = "Line " + std::to_string(lineno) + ": invalid orientation"; return false; } }
          else if (k == "motion_mode") { if (!parse_motion_mode(v, c.motion_mode)) { error = "Line " + std::to_string(lineno) + ": invalid motion_mode"; return false; } }
          else if (k == "display_scale_den") { if (!parse_int(v, c.display_scale_den)) { error = "Line " + std::to_string(lineno) + ": invalid display_scale_den"; return false; } }
          else if (k == "own_lat_deg") { if (!parse_double(v, c.own_lat_deg)) { error = "Line " + std::to_string(lineno) + ": invalid own_lat_deg"; return false; } }
          else if (k == "own_lon_deg") { if (!parse_double(v, c.own_lon_deg)) { error = "Line " + std::to_string(lineno) + ": invalid own_lon_deg"; return false; } }
          else if (k == "enc_available") { if (!parse_bool(v, c.enc_available)) { error = "Line " + std::to_string(lineno) + ": invalid enc_available"; return false; } }
          else if (k == "no_enc_indication_shown") { if (!parse_bool(v, c.no_enc_indication_shown)) { error = "Line " + std::to_string(lineno) + ": invalid no_enc_indication_shown"; return false; } }
          else if (k == "north_arrow_top_left") { if (!parse_bool(v, c.north_arrow_top_left)) { error = "Line " + std::to_string(lineno) + ": invalid north_arrow_top_left"; return false; } }
          else if (k == "north_arrow_overlaps_bar") { if (!parse_bool(v, c.north_arrow_overlaps_bar)) { error = "Line " + std::to_string(lineno) + ": invalid north_arrow_overlaps_bar"; return false; } }
          else if (k == "north_arrow_realigned_true_north") { if (!parse_bool(v, c.north_arrow_realigned_true_north)) { error = "Line " + std::to_string(lineno) + ": invalid north_arrow_realigned_true_north"; return false; } }
          else if (k == "true_motion_auto_reset_supported") { if (!parse_bool(v, c.true_motion_auto_reset_supported)) { error = "Line " + std::to_string(lineno) + ": invalid true_motion_auto_reset_supported"; return false; } }
          else if (k == "true_motion_reset_margin_pct") { if (!parse_double(v, c.true_motion_reset_margin_pct)) { error = "Line " + std::to_string(lineno) + ": invalid true_motion_reset_margin_pct"; return false; } }
          else if (k == "manual_area_adjust_supported") { if (!parse_bool(v, c.manual_area_adjust_supported)) { error = "Line " + std::to_string(lineno) + ": invalid manual_area_adjust_supported"; return false; } }
          else if (k == "turn_rate_deg_s") { if (!parse_double(v, c.turn_rate_deg_s)) { error = "Line " + std::to_string(lineno) + ": invalid turn_rate_deg_s"; return false; } }
          else if (k == "reorient_hz") { if (!parse_double(v, c.reorient_hz)) { error = "Line " + std::to_string(lineno) + ": invalid reorient_hz"; return false; } }
          else if (k == "text_legible") { if (!parse_bool(v, c.text_legible)) { error = "Line " + std::to_string(lineno) + ": invalid text_legible"; return false; } }
          else if (k == "observed_bar") { if (!parse_bar_kind(v, c.observed_bar)) { error = "Line " + std::to_string(lineno) + ": invalid observed_bar"; return false; } }
          else if (k == "bar_left_margin_mm") { if (!parse_double(v, c.bar_left_margin_mm)) { error = "Line " + std::to_string(lineno) + ": invalid bar_left_margin_mm"; return false; } }
          else { error = "Line " + std::to_string(lineno) + ": unknown [case] key '" + k + "'"; return false; }
        } else {
          error = "Line " + std::to_string(lineno) + ": key outside section";
          return false;
        }
      }
    }

    if (nl == std::string_view::npos) break;
    pos = nl + 1;
  }

  return true;
}

bool load_mode_orientation_bars_file(const std::string& path, MobScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    error = "Failed to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_mode_orientation_bars_ini(oss.str(), out, error);
}

std::string format_mode_orientation_bars_summary(const ModeOrientationBarsReport& report) {
  std::ostringstream oss;
  oss << "S-164 Mode, Orientation & Bars Report\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << mob_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Cases: " << report.case_count
      << " | ScaleBar=" << report.scale_bar_count
      << " | LatitudeBar=" << report.latitude_bar_count
      << " | NoENC=" << report.no_enc_case_count
      << " | NonNorthUp=" << report.non_north_up_count << "\n";

  for (const auto& r : report.results) {
    oss << "  - " << r.case_name << " [" << r.case_id << "]: "
        << mob_orientation_name(r.orientation) << "/" << mob_motion_mode_name(r.motion_mode)
        << " 1:" << r.display_scale_den
        << " bar=" << mob_bar_kind_name(r.effective_bar)
        << " margin=" << std::fixed << std::setprecision(1) << r.bar_left_margin_mm << "mm\n";
  }
  if (!report.issues.empty()) {
    oss << "Diagnostics:\n";
    for (const auto& iss : report.issues) {
      oss << "  [" << (iss.severity == MobIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
          << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
    }
  }
  return oss.str();
}

}  // namespace s100
