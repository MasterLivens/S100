#include "s100/safety_depth_shallow_labels.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <unordered_map>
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
  if (s == "true" || s == "1" || s == "yes" || s == "on") {
    out = true;
    return true;
  }
  if (s == "false" || s == "0" || s == "no" || s == "off") {
    out = false;
    return true;
  }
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

bool parse_sounding_state(std::string_view sv, SdlSoundingState& out) {
  const std::string s = to_lower(trim(sv));
  if (s == "unspecified") {
    out = SdlSoundingState::Unspecified;
    return true;
  }
  if (s == "suppressed") {
    out = SdlSoundingState::Suppressed;
    return true;
  }
  if (s == "normal") {
    out = SdlSoundingState::Normal;
    return true;
  }
  if (s == "emphasised" || s == "emphasized") {
    out = SdlSoundingState::Emphasised;
    return true;
  }
  return false;
}

void add_issue(SafetyDepthShallowLabelsReport& r,
               SdlIssueSeverity sev,
               std::string code,
               std::string subject,
               std::string message) {
  if (sev == SdlIssueSeverity::Invalid) {
    ++r.invalid_count;
  } else {
    ++r.warning_count;
  }
  r.issues.push_back(SdlValidationIssue{sev, std::move(code), std::move(subject), std::move(message)});
}

}  // namespace

const char* sdl_verdict_name(SdlVerdict v) {
  switch (v) {
    case SdlVerdict::Valid: return "Valid";
    case SdlVerdict::Warning: return "Warning";
    case SdlVerdict::Invalid: return "Invalid";
  }
  return "Unknown";
}

const char* sdl_sounding_state_name(SdlSoundingState s) {
  switch (s) {
    case SdlSoundingState::Unspecified: return "Unspecified";
    case SdlSoundingState::Suppressed: return "Suppressed";
    case SdlSoundingState::Normal: return "Normal";
    case SdlSoundingState::Emphasised: return "Emphasised";
  }
  return "Unknown";
}

SdlSoundingState resolve_expected_sounding_state(bool spot_soundings_on,
                                                 double depth_m,
                                                 double safety_depth_m) {
  if (!spot_soundings_on) return SdlSoundingState::Suppressed;
  if (depth_m < safety_depth_m) return SdlSoundingState::Emphasised;
  return SdlSoundingState::Normal;
}

bool resolve_expected_shallow_pattern(bool shallow_pattern_on,
                                      double max_depth_m,
                                      double safety_contour_m) {
  return shallow_pattern_on && (max_depth_m <= safety_contour_m);
}

bool resolve_expected_contour_label(bool contour_labels,
                                    bool other_depth_contours,
                                    double contour_depth_m,
                                    double safety_contour_m) {
  if (!contour_labels) return false;
  if (std::fabs(contour_depth_m - safety_contour_m) <= 1e-6) return true;
  return other_depth_contours;
}

SdlScenario builtin_s164_safety_depth_shallow_labels_scenario() {
  SdlScenario sc;
  sc.scenario_name = "IHO S-164 §3.4.2-§3.4.4 Reference Suite";

  // 1. SafetyDepth_10_30 (10 m / 30 m)
  sc.cases.push_back(SdlCase{"SD_10_30", "SafetyDepth_10_30", "101AA00X0000.000", 52000,
                             10.0, 30.0, true, false, false, false});
  sc.soundings.push_back(SdlSounding{"SND_10_30_A", "SD_10_30", 8.5, SdlSoundingState::Unspecified});
  sc.soundings.push_back(SdlSounding{"SND_10_30_B", "SD_10_30", 10.0, SdlSoundingState::Unspecified});
  sc.soundings.push_back(SdlSounding{"SND_10_30_C", "SD_10_30", 18.4, SdlSoundingState::Unspecified});

  // 2. SafetyDepth_4_5 (4 m / 5 m)
  sc.cases.push_back(SdlCase{"SD_4_5", "SafetyDepth_4_5", "101AA00X0000.000", 52000,
                             4.0, 5.0, true, false, false, false});
  sc.soundings.push_back(SdlSounding{"SND_4_5_A", "SD_4_5", 3.2, SdlSoundingState::Unspecified});
  sc.soundings.push_back(SdlSounding{"SND_4_5_B", "SD_4_5", 4.0, SdlSoundingState::Unspecified});
  sc.soundings.push_back(SdlSounding{"SND_4_5_C", "SD_4_5", 6.1, SdlSoundingState::Unspecified});

  // 3. SafetyDepth_7_10 (7 m / 10 m)
  sc.cases.push_back(SdlCase{"SD_7_10", "SafetyDepth_7_10", "101AA00X0000.000", 52000,
                             7.0, 10.0, true, false, false, false});
  sc.soundings.push_back(SdlSounding{"SND_7_10_A", "SD_7_10", 6.4, SdlSoundingState::Unspecified});
  sc.soundings.push_back(SdlSounding{"SND_7_10_B", "SD_7_10", 7.0, SdlSoundingState::Unspecified});
  sc.soundings.push_back(SdlSounding{"SND_7_10_C", "SD_7_10", 11.8, SdlSoundingState::Unspecified});

  // 4. SafetyDepth_12_10 (12 m / 10 m -> triggers SafetyDepthExceedsSafetyContour)
  sc.cases.push_back(SdlCase{"SD_12_10", "SafetyDepth_12_10", "101AA00X0000.000", 52000,
                             12.0, 10.0, true, false, false, false});
  sc.soundings.push_back(SdlSounding{"SND_12_10_A", "SD_12_10", 9.5, SdlSoundingState::Unspecified});
  sc.soundings.push_back(SdlSounding{"SND_12_10_B", "SD_12_10", 11.2, SdlSoundingState::Unspecified});
  sc.soundings.push_back(SdlSounding{"SND_12_10_C", "SD_12_10", 12.0, SdlSoundingState::Unspecified});

  // 5. ShallowPattern_10 (shallow_pattern_on=true, spot_soundings_on=false -> ShallowPatternActive + SpotSoundingsHidden)
  sc.cases.push_back(SdlCase{"SP_10", "ShallowPattern_10", "101AA00X0000.000", 52000,
                             10.0, 10.0, false, true, false, false});
  sc.soundings.push_back(SdlSounding{"SND_SP_10_A", "SP_10", 7.5, SdlSoundingState::Unspecified});
  sc.depth_areas.push_back(SdlDepthArea{"DA_SP_0_5", "SP_10", 0.0, 5.0, false, false});
  sc.depth_areas.push_back(SdlDepthArea{"DA_SP_5_10", "SP_10", 5.0, 10.0, false, false});
  sc.depth_areas.push_back(SdlDepthArea{"DA_SP_10_20", "SP_10", 10.0, 20.0, false, false});

  // 6. ContourLabels_10 (101AA00X01NE.000, 1:25,000, contour_labels=true, other_depth_contours=true)
  sc.cases.push_back(SdlCase{"CL_10", "ContourLabels_10", "101AA00X01NE.000", 25000,
                             10.0, 10.0, true, false, true, true});
  sc.contours.push_back(SdlContour{"CNT_5", "CL_10", 5.0, false, false});
  sc.contours.push_back(SdlContour{"CNT_10", "CL_10", 10.0, false, false});
  sc.contours.push_back(SdlContour{"CNT_20", "CL_10", 20.0, false, false});

  return sc;
}

SafetyDepthShallowLabelsReport evaluate_safety_depth_shallow_labels(const SdlScenario& scenario) {
  SafetyDepthShallowLabelsReport report;
  report.scenario_name = scenario.scenario_name.empty()
                             ? std::string("S-164 Safety Depth, Shallow Pattern & Contour Labels")
                             : scenario.scenario_name;
  report.case_count = static_cast<int>(scenario.cases.size());

  if (scenario.cases.empty()) {
    add_issue(report, SdlIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario must contain at least one SdlCase.");
    report.verdict = SdlVerdict::Invalid;
    return report;
  }

  std::unordered_map<std::string, std::size_t> case_index;
  std::unordered_set<std::string> invalid_cases;
  report.results.reserve(scenario.cases.size());

  for (std::size_t i = 0; i < scenario.cases.size(); ++i) {
    const SdlCase& c = scenario.cases[i];
    const std::string subj = c.case_id.empty() ? ("case#" + std::to_string(i)) : c.case_id;
    bool ok = true;
    if (c.case_id.empty()) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidCaseConfig", subj,
                "case_id must not be empty.");
      ok = false;
    } else if (case_index.count(c.case_id) > 0) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidCaseConfig", c.case_id,
                "Duplicate case_id.");
      ok = false;
    }
    if (c.cell_id.empty()) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidCaseConfig", subj,
                "cell_id must not be empty.");
      ok = false;
    }
    if (c.display_scale <= 0) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidCaseConfig", subj,
                "display_scale must be > 0.");
      ok = false;
    }
    if (!std::isfinite(c.safety_depth_m) || c.safety_depth_m < 0.0) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidCaseConfig", subj,
                "safety_depth_m must be finite and >= 0.");
      ok = false;
    }
    if (!std::isfinite(c.safety_contour_m) || c.safety_contour_m < 0.0) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidCaseConfig", subj,
                "safety_contour_m must be finite and >= 0.");
      ok = false;
    }

    SdlCaseResult res;
    res.case_id = c.case_id;
    res.case_name = c.case_name.empty() ? c.case_id : c.case_name;
    res.cell_id = c.cell_id;
    res.safety_depth_m = c.safety_depth_m;
    res.safety_contour_m = c.safety_contour_m;
    res.safety_depth_exceeds_contour =
        ok && (c.safety_depth_m > c.safety_contour_m);

    const std::size_t idx = report.results.size();
    report.results.push_back(std::move(res));

    if (!c.case_id.empty() && case_index.count(c.case_id) == 0) {
      case_index[c.case_id] = idx;
    }
    if (!ok) {
      if (!c.case_id.empty()) invalid_cases.insert(c.case_id);
    } else if (c.safety_depth_m > c.safety_contour_m) {
      ++report.safety_depth_exceeds_contour_count;
      add_issue(report, SdlIssueSeverity::Warning, "SafetyDepthExceedsSafetyContour", c.case_id,
                "Safety depth exceeds safety contour (valid per S-164 §3.4.2; operational reminder).");
    }
  }

  // Evaluate soundings (§3.4.2)
  std::unordered_set<std::string> seen_soundings;
  for (std::size_t i = 0; i < scenario.soundings.size(); ++i) {
    const SdlSounding& s = scenario.soundings[i];
    const std::string subj = s.item_id.empty() ? ("sounding#" + std::to_string(i)) : s.item_id;
    bool ok = true;
    if (s.item_id.empty()) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidItemDefinition", subj,
                "Sounding item_id must not be empty.");
      ok = false;
    } else if (!seen_soundings.insert(s.item_id).second) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidItemDefinition", s.item_id,
                "Duplicate sounding item_id.");
      ok = false;
    }
    auto it = case_index.find(s.case_id);
    if (it == case_index.end()) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidItemDefinition", subj,
                "Sounding references unknown case_id: " + s.case_id);
      ok = false;
    }
    if (!std::isfinite(s.depth_m)) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidItemDefinition", subj,
                "Sounding depth_m must be finite.");
      ok = false;
    }
    if (!ok || invalid_cases.count(s.case_id) > 0) continue;

    const std::size_t cidx = it->second;
    const SdlCase& c = scenario.cases[cidx];
    SdlCaseResult& res = report.results[cidx];

    const SdlSoundingState expected =
        resolve_expected_sounding_state(c.spot_soundings_on, s.depth_m, c.safety_depth_m);
    if (s.observed_state != SdlSoundingState::Unspecified && s.observed_state != expected) {
      add_issue(report, SdlIssueSeverity::Invalid, "SafetyDepthEmphasisMismatch", s.item_id,
                std::string("Observed sounding state ") + sdl_sounding_state_name(s.observed_state) +
                    " differs from expected " + sdl_sounding_state_name(expected) + ".");
    }
    if (expected == SdlSoundingState::Emphasised) {
      ++res.emphasised_sounding_count;
      ++report.emphasised_sounding_count;
    } else if (expected == SdlSoundingState::Normal) {
      ++res.normal_sounding_count;
    } else if (expected == SdlSoundingState::Suppressed) {
      ++res.suppressed_sounding_count;
    }
  }

  // Evaluate depth areas (§3.4.3)
  std::unordered_set<std::string> seen_areas;
  for (std::size_t i = 0; i < scenario.depth_areas.size(); ++i) {
    const SdlDepthArea& a = scenario.depth_areas[i];
    const std::string subj = a.item_id.empty() ? ("depth_area#" + std::to_string(i)) : a.item_id;
    bool ok = true;
    if (a.item_id.empty()) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidItemDefinition", subj,
                "DepthArea item_id must not be empty.");
      ok = false;
    } else if (!seen_areas.insert(a.item_id).second) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidItemDefinition", a.item_id,
                "Duplicate depth_area item_id.");
      ok = false;
    }
    auto it = case_index.find(a.case_id);
    if (it == case_index.end()) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidItemDefinition", subj,
                "DepthArea references unknown case_id: " + a.case_id);
      ok = false;
    }
    if (!std::isfinite(a.min_depth_m) || !std::isfinite(a.max_depth_m) ||
        a.min_depth_m > a.max_depth_m) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidItemDefinition", subj,
                "DepthArea depths must be finite with min_depth_m <= max_depth_m.");
      ok = false;
    }
    if (!ok || invalid_cases.count(a.case_id) > 0) continue;

    const std::size_t cidx = it->second;
    const SdlCase& c = scenario.cases[cidx];
    SdlCaseResult& res = report.results[cidx];

    const bool expected =
        resolve_expected_shallow_pattern(c.shallow_pattern_on, a.max_depth_m, c.safety_contour_m);
    if (a.observed_supplied && a.observed_shallow_pattern != expected) {
      add_issue(report, SdlIssueSeverity::Invalid, "ShallowPatternRuleViolation", a.item_id,
                expected ? "Unsafe depth area missing required shallow pattern."
                         : "Safe depth area or disabled mode must not display shallow pattern.");
    }
    if (expected) {
      ++res.shallow_pattern_area_count;
      ++report.shallow_pattern_area_count;
    }
  }

  // Evaluate contours (§3.4.4)
  std::unordered_set<std::string> seen_contours;
  for (std::size_t i = 0; i < scenario.contours.size(); ++i) {
    const SdlContour& cnt = scenario.contours[i];
    const std::string subj = cnt.item_id.empty() ? ("contour#" + std::to_string(i)) : cnt.item_id;
    bool ok = true;
    if (cnt.item_id.empty()) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidItemDefinition", subj,
                "Contour item_id must not be empty.");
      ok = false;
    } else if (!seen_contours.insert(cnt.item_id).second) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidItemDefinition", cnt.item_id,
                "Duplicate contour item_id.");
      ok = false;
    }
    auto it = case_index.find(cnt.case_id);
    if (it == case_index.end()) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidItemDefinition", subj,
                "Contour references unknown case_id: " + cnt.case_id);
      ok = false;
    }
    if (!std::isfinite(cnt.depth_m) || cnt.depth_m < 0.0) {
      add_issue(report, SdlIssueSeverity::Invalid, "InvalidItemDefinition", subj,
                "Contour depth_m must be finite and >= 0.");
      ok = false;
    }
    if (!ok || invalid_cases.count(cnt.case_id) > 0) continue;

    const std::size_t cidx = it->second;
    const SdlCase& c = scenario.cases[cidx];
    SdlCaseResult& res = report.results[cidx];

    const bool expected = resolve_expected_contour_label(
        c.contour_labels, c.other_depth_contours, cnt.depth_m, c.safety_contour_m);
    if (cnt.observed_supplied && cnt.observed_labelled != expected) {
      add_issue(report, SdlIssueSeverity::Invalid, "ContourLabelRuleViolation", cnt.item_id,
                expected ? "Contour missing required depth label."
                         : "Contour must not be labelled under current ContourLabels switches.");
    }
    if (expected) {
      ++res.labelled_contour_count;
      ++report.labelled_contour_count;
    }
  }

  // Case-level operational warnings
  for (std::size_t i = 0; i < scenario.cases.size(); ++i) {
    const SdlCase& c = scenario.cases[i];
    if (c.case_id.empty() || invalid_cases.count(c.case_id) > 0) continue;
    const SdlCaseResult& res = report.results[i];
    if (res.shallow_pattern_area_count > 0) {
      add_issue(report, SdlIssueSeverity::Warning, "ShallowPatternActive", c.case_id,
                "Diamond shallow water pattern active on unsafe depth areas.");
    }
    if (!c.spot_soundings_on && res.suppressed_sounding_count > 0) {
      add_issue(report, SdlIssueSeverity::Warning, "SpotSoundingsHidden", c.case_id,
                "Spot soundings are hidden; safety depth emphasis is suppressed.");
    }
  }

  if (report.invalid_count > 0) {
    report.verdict = SdlVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = SdlVerdict::Warning;
  } else {
    report.verdict = SdlVerdict::Valid;
  }
  return report;
}

bool parse_safety_depth_shallow_labels_ini(std::string_view text, SdlScenario& out, std::string& error) {
  out = SdlScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Sec { None, Scenario, Case, Sounding, DepthArea, Contour };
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
        } else if (name == "sounding") {
          sec = Sec::Sounding;
          out.soundings.emplace_back();
        } else if (name == "depth_area") {
          sec = Sec::DepthArea;
          out.depth_areas.emplace_back();
        } else if (name == "contour") {
          sec = Sec::Contour;
          out.contours.emplace_back();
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
          if (k == "scenario_name" || k == "name") {
            out.scenario_name = v;
          } else {
            error = "Line " + std::to_string(lineno) + ": unknown [scenario] key '" + k + "'";
            return false;
          }
        } else if (sec == Sec::Case) {
          SdlCase& c = out.cases.back();
          if (k == "case_id") {
            c.case_id = v;
          } else if (k == "case_name") {
            c.case_name = v;
          } else if (k == "cell_id") {
            c.cell_id = v;
          } else if (k == "display_scale") {
            if (!parse_int(v, c.display_scale)) {
              error = "Line " + std::to_string(lineno) + ": invalid display_scale";
              return false;
            }
          } else if (k == "safety_depth_m") {
            if (!parse_double(v, c.safety_depth_m)) {
              error = "Line " + std::to_string(lineno) + ": invalid safety_depth_m";
              return false;
            }
          } else if (k == "safety_contour_m") {
            if (!parse_double(v, c.safety_contour_m)) {
              error = "Line " + std::to_string(lineno) + ": invalid safety_contour_m";
              return false;
            }
          } else if (k == "spot_soundings_on") {
            if (!parse_bool(v, c.spot_soundings_on)) {
              error = "Line " + std::to_string(lineno) + ": invalid spot_soundings_on";
              return false;
            }
          } else if (k == "shallow_pattern_on") {
            if (!parse_bool(v, c.shallow_pattern_on)) {
              error = "Line " + std::to_string(lineno) + ": invalid shallow_pattern_on";
              return false;
            }
          } else if (k == "contour_labels") {
            if (!parse_bool(v, c.contour_labels)) {
              error = "Line " + std::to_string(lineno) + ": invalid contour_labels";
              return false;
            }
          } else if (k == "other_depth_contours") {
            if (!parse_bool(v, c.other_depth_contours)) {
              error = "Line " + std::to_string(lineno) + ": invalid other_depth_contours";
              return false;
            }
          } else {
            error = "Line " + std::to_string(lineno) + ": unknown [case] key '" + k + "'";
            return false;
          }
        } else if (sec == Sec::Sounding) {
          SdlSounding& s = out.soundings.back();
          if (k == "item_id") {
            s.item_id = v;
          } else if (k == "case_id") {
            s.case_id = v;
          } else if (k == "depth_m") {
            if (!parse_double(v, s.depth_m)) {
              error = "Line " + std::to_string(lineno) + ": invalid depth_m";
              return false;
            }
          } else if (k == "observed_state") {
            if (!parse_sounding_state(v, s.observed_state)) {
              error = "Line " + std::to_string(lineno) + ": invalid observed_state";
              return false;
            }
          } else {
            error = "Line " + std::to_string(lineno) + ": unknown [sounding] key '" + k + "'";
            return false;
          }
        } else if (sec == Sec::DepthArea) {
          SdlDepthArea& a = out.depth_areas.back();
          if (k == "item_id") {
            a.item_id = v;
          } else if (k == "case_id") {
            a.case_id = v;
          } else if (k == "min_depth_m") {
            if (!parse_double(v, a.min_depth_m)) {
              error = "Line " + std::to_string(lineno) + ": invalid min_depth_m";
              return false;
            }
          } else if (k == "max_depth_m") {
            if (!parse_double(v, a.max_depth_m)) {
              error = "Line " + std::to_string(lineno) + ": invalid max_depth_m";
              return false;
            }
          } else if (k == "observed_shallow_pattern") {
            if (!parse_bool(v, a.observed_shallow_pattern)) {
              error = "Line " + std::to_string(lineno) + ": invalid observed_shallow_pattern";
              return false;
            }
            a.observed_supplied = true;
          } else {
            error = "Line " + std::to_string(lineno) + ": unknown [depth_area] key '" + k + "'";
            return false;
          }
        } else if (sec == Sec::Contour) {
          SdlContour& cnt = out.contours.back();
          if (k == "item_id") {
            cnt.item_id = v;
          } else if (k == "case_id") {
            cnt.case_id = v;
          } else if (k == "depth_m") {
            if (!parse_double(v, cnt.depth_m)) {
              error = "Line " + std::to_string(lineno) + ": invalid depth_m";
              return false;
            }
          } else if (k == "observed_labelled" || k == "observed_labeled") {
            if (!parse_bool(v, cnt.observed_labelled)) {
              error = "Line " + std::to_string(lineno) + ": invalid observed_labelled";
              return false;
            }
            cnt.observed_supplied = true;
          } else {
            error = "Line " + std::to_string(lineno) + ": unknown [contour] key '" + k + "'";
            return false;
          }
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

bool load_safety_depth_shallow_labels_file(const std::string& path, SdlScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    error = "Failed to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_safety_depth_shallow_labels_ini(oss.str(), out, error);
}

std::string format_safety_depth_shallow_labels_summary(const SafetyDepthShallowLabelsReport& report) {
  std::ostringstream oss;
  oss << "S-164 Safety Depth, Shallow Pattern & Contour Labels Report\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << sdl_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Cases: " << report.case_count
      << " | EmphasisedSoundings=" << report.emphasised_sounding_count
      << " | ShallowPatternAreas=" << report.shallow_pattern_area_count
      << " | LabelledContours=" << report.labelled_contour_count
      << " | SafetyDepthGtContour=" << report.safety_depth_exceeds_contour_count << "\n";

  for (const auto& r : report.results) {
    oss << "  - " << r.case_name << " [" << r.case_id << "] (" << r.cell_id << "): "
        << "SD=" << std::fixed << std::setprecision(1) << r.safety_depth_m << "m"
        << " SC=" << r.safety_contour_m << "m"
        << " emph=" << r.emphasised_sounding_count
        << " norm=" << r.normal_sounding_count
        << " supp=" << r.suppressed_sounding_count
        << " pat=" << r.shallow_pattern_area_count
        << " lbl=" << r.labelled_contour_count << "\n";
  }
  if (!report.issues.empty()) {
    oss << "Diagnostics:\n";
    for (const auto& iss : report.issues) {
      oss << "  [" << (iss.severity == SdlIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
          << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
    }
  }
  return oss.str();
}

}  // namespace s100
