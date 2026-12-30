#include "s100/scale_nav_purpose.hpp"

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

bool parse_case_kind(std::string_view sv, SnpCaseKind& out) {
  const std::string s = to_lower(trim(sv));
  if (s == "overscaleindication" || s == "overscale_indication") {
    out = SnpCaseKind::OverscaleIndication;
    return true;
  }
  if (s == "largerscaledata" || s == "larger_scale_data") {
    out = SnpCaseKind::LargerScaleData;
    return true;
  }
  if (s == "scaleboundary" || s == "scale_boundary") {
    out = SnpCaseKind::ScaleBoundary;
    return true;
  }
  if (s == "differentscalefill" || s == "different_scale_fill" || s == "differentscale1") {
    out = SnpCaseKind::DifferentScaleFill;
    return true;
  }
  if (s == "overlappingdata" || s == "overlapping_data") {
    out = SnpCaseKind::OverlappingData;
    return true;
  }
  if (s == "scaleminimum" || s == "scale_minimum" || s == "scamin") {
    out = SnpCaseKind::ScaleMinimum;
    return true;
  }
  return false;
}

bool parse_boundary_style(std::string_view sv, SnpBoundaryStyle& out) {
  const std::string s = to_lower(trim(sv));
  if (s == "none") {
    out = SnpBoundaryStyle::None;
    return true;
  }
  if (s == "solidchgrd" || s == "solid_chgrd" || s == "ls(sold,1,chgrd)") {
    out = SnpBoundaryStyle::SolidChgrd;
    return true;
  }
  if (s == "sclbdy51" || s == "lc(sclbdy51)") {
    out = SnpBoundaryStyle::Sclbdy51;
    return true;
  }
  if (s == "invalidstyle" || s == "invalid_style" || s == "invalid") {
    out = SnpBoundaryStyle::InvalidStyle;
    return true;
  }
  return false;
}

void add_issue(ScaleNavPurposeReport& r,
               SnpIssueSeverity sev,
               std::string code,
               std::string subject,
               std::string message) {
  if (sev == SnpIssueSeverity::Invalid) {
    ++r.invalid_count;
  } else {
    ++r.warning_count;
  }
  r.issues.push_back(SnpValidationIssue{sev, std::move(code), std::move(subject), std::move(message)});
}

}  // namespace

const char* snp_verdict_name(SnpVerdict v) {
  switch (v) {
    case SnpVerdict::Valid: return "Valid";
    case SnpVerdict::Warning: return "Warning";
    case SnpVerdict::Invalid: return "Invalid";
  }
  return "Unknown";
}

const char* snp_case_kind_name(SnpCaseKind k) {
  switch (k) {
    case SnpCaseKind::OverscaleIndication: return "OverscaleIndication";
    case SnpCaseKind::LargerScaleData: return "LargerScaleData";
    case SnpCaseKind::ScaleBoundary: return "ScaleBoundary";
    case SnpCaseKind::DifferentScaleFill: return "DifferentScaleFill";
    case SnpCaseKind::OverlappingData: return "OverlappingData";
    case SnpCaseKind::ScaleMinimum: return "ScaleMinimum";
  }
  return "Unknown";
}

const char* snp_boundary_style_name(SnpBoundaryStyle s) {
  switch (s) {
    case SnpBoundaryStyle::None: return "None";
    case SnpBoundaryStyle::SolidChgrd: return "LS(SOLD,1,CHGRD)";
    case SnpBoundaryStyle::Sclbdy51: return "LC(SCLBDY51)";
    case SnpBoundaryStyle::InvalidStyle: return "InvalidStyle";
  }
  return "Unknown";
}

double compute_overscale_factor_1dp(int max_display_scale_den, int display_scale_den) {
  if (max_display_scale_den <= 0 || display_scale_den <= 0) return 1.0;
  if (display_scale_den >= max_display_scale_den) return 1.0;
  const double ratio = static_cast<double>(max_display_scale_den) / static_cast<double>(display_scale_den);
  return std::round(10.0 * ratio) / 10.0;
}

bool resolve_scamin_feature_visible(bool scale_minimum_enabled,
                                    int display_scale_den,
                                    int scale_minimum) {
  if (!scale_minimum_enabled) return true;
  if (scale_minimum <= 0) return true;
  return display_scale_den <= scale_minimum;
}

SnpScenario builtin_s164_scale_nav_purpose_scenario() {
  SnpScenario sc;
  sc.scenario_name = "IHO S-164 §3.9 Reference Suite";

  // 1. OverscaleIndication1 (1:25,000 at 1:20,000 -> 1.3)
  {
    SnpCase c;
    c.case_id = "OS1_25K";
    c.case_name = "OverscaleIndication1_25k";
    c.kind = SnpCaseKind::OverscaleIndication;
    c.cell_id = "101AA00X01NE.000";
    c.display_scale_den = 20000;
    c.max_display_scale_den = 25000;
    sc.cases.push_back(std::move(c));
  }
  // 2. OverscaleIndication1 (1:52,000 at 1:20,000 -> 2.6)
  {
    SnpCase c;
    c.case_id = "OS1_52K";
    c.case_name = "OverscaleIndication1_52k";
    c.kind = SnpCaseKind::OverscaleIndication;
    c.cell_id = "101AA00X0000.000";
    c.display_scale_den = 20000;
    c.max_display_scale_den = 52000;
    sc.cases.push_back(std::move(c));
  }
  // 3. OverscaleIndication2 (< 1:10,000 -> AP(OVERSC01))
  {
    SnpCase c;
    c.case_id = "OS2_10K";
    c.case_name = "OverscaleIndication2";
    c.kind = SnpCaseKind::OverscaleIndication;
    c.cell_id = "101AA00X01NE.000";
    c.display_scale_den = 8000;
    c.max_display_scale_den = 25000;
    c.largest_available_scale_den = 10000;
    sc.cases.push_back(std::move(c));
  }
  // 4. LargerScaleData (GB4X0000.000 with larger-scale cell available)
  {
    SnpCase c;
    c.case_id = "LSD_1";
    c.case_name = "LargerScaleData";
    c.kind = SnpCaseKind::LargerScaleData;
    c.cell_id = "GB4X0000.000";
    c.display_scale_den = 90000;
    c.max_display_scale_den = 90000;
    c.largest_available_scale_den = 25000;
    sc.cases.push_back(std::move(c));
  }
  // 5. ScaleBoundary (1:45,000 across 1:25,000 / 1:52,000 with LC(SCLBDY51) + overscale sub-area)
  {
    SnpCase c;
    c.case_id = "SB_45K";
    c.case_name = "ScaleBoundary";
    c.kind = SnpCaseKind::ScaleBoundary;
    c.cell_id = "101AA00X0000.000";
    c.display_scale_den = 45000;
    c.max_display_scale_den = 52000;
    c.chart_scale_boundaries = true;
    c.has_adjacent_different_scale = true;
    c.boundary_style = SnpBoundaryStyle::Sclbdy51;
    sc.cases.push_back(std::move(c));
  }
  // 6. DifferentScale1 (smaller scale fills outside larger-scale boundary)
  {
    SnpCase c;
    c.case_id = "DS_1";
    c.case_name = "DifferentScale1";
    c.kind = SnpCaseKind::DifferentScaleFill;
    c.cell_id = "101AA00X01NE.000";
    c.display_scale_den = 45000;
    c.max_display_scale_den = 25000;
    c.smaller_scale_fill_complete = true;
    sc.cases.push_back(std::move(c));
  }
  // 7. OverlappingData (101AA00OVRLP + 101AA00SCAMN at 1:90,000, single cell + "overlap")
  {
    SnpCase c;
    c.case_id = "OV_90K";
    c.case_name = "OverlappingData";
    c.kind = SnpCaseKind::OverlappingData;
    c.cell_id = "101AA00OVRLP.000";
    c.display_scale_den = 90000;
    c.max_display_scale_den = 90000;
    c.is_same_scale_overlap = true;
    c.displayed_overlap_cell_count = 1;
    sc.cases.push_back(std::move(c));
  }
  // 8-11. ScaleMinimum 4 sub-steps (101AA00SCAMN, SCAMIN 119,000 & 179,999)
  auto add_scamin_case = [&](const char* id, const char* name, int disp, bool enabled) {
    SnpCase c;
    c.case_id = id;
    c.case_name = name;
    c.kind = SnpCaseKind::ScaleMinimum;
    c.cell_id = "101AA00SCAMN.000";
    c.display_scale_den = disp;
    c.max_display_scale_den = 90000;
    c.scale_minimum_enabled = enabled;
    sc.cases.push_back(std::move(c));
    sc.features.push_back(SnpScaminFeature{std::string(id) + "_F119K", id, 119000, false, true});
    sc.features.push_back(SnpScaminFeature{std::string(id) + "_F180K", id, 179999, false, true});
  };
  add_scamin_case("SM_90K", "ScaleMinimum_90k", 90000, true);
  add_scamin_case("SM_100K", "ScaleMinimum_100k", 100000, true);
  add_scamin_case("SM_200K", "ScaleMinimum_200k", 200000, true);
  add_scamin_case("SM_200K_OFF", "ScaleMinimum_200k_Off", 200000, false);

  return sc;
}

ScaleNavPurposeReport evaluate_scale_nav_purpose(const SnpScenario& scenario) {
  ScaleNavPurposeReport report;
  report.scenario_name = scenario.scenario_name.empty()
                             ? std::string("S-164 Scale & Navigation Purpose")
                             : scenario.scenario_name;
  report.case_count = static_cast<int>(scenario.cases.size());

  if (scenario.cases.empty()) {
    add_issue(report, SnpIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario must contain at least one SnpCase.");
    report.verdict = SnpVerdict::Invalid;
    return report;
  }

  std::unordered_map<std::string, std::size_t> case_index;
  std::unordered_set<std::string> invalid_cases;
  report.results.reserve(scenario.cases.size());

  std::string first_overscale_case;
  std::string first_overlap_case;
  std::string first_scamin_disabled_case;

  for (std::size_t i = 0; i < scenario.cases.size(); ++i) {
    const SnpCase& c = scenario.cases[i];
    const std::string subj = c.case_id.empty() ? ("case#" + std::to_string(i)) : c.case_id;
    bool ok = true;
    if (c.case_id.empty()) {
      add_issue(report, SnpIssueSeverity::Invalid, "InvalidCaseConfig", subj,
                "case_id must not be empty.");
      ok = false;
    } else if (case_index.count(c.case_id) > 0) {
      add_issue(report, SnpIssueSeverity::Invalid, "InvalidCaseConfig", c.case_id,
                "Duplicate case_id.");
      ok = false;
    }
    if (c.cell_id.empty()) {
      add_issue(report, SnpIssueSeverity::Invalid, "InvalidCaseConfig", subj,
                "cell_id must not be empty.");
      ok = false;
    }
    if (c.display_scale_den <= 0) {
      add_issue(report, SnpIssueSeverity::Invalid, "InvalidCaseConfig", subj,
                "display_scale_den must be > 0.");
      ok = false;
    }
    if (c.max_display_scale_den <= 0) {
      add_issue(report, SnpIssueSeverity::Invalid, "InvalidCaseConfig", subj,
                "max_display_scale_den must be > 0.");
      ok = false;
    }
    if (c.largest_available_scale_den < 0) {
      add_issue(report, SnpIssueSeverity::Invalid, "InvalidCaseConfig", subj,
                "largest_available_scale_den must be >= 0.");
      ok = false;
    }

    SnpCaseResult res;
    res.case_id = c.case_id;
    res.case_name = c.case_name.empty() ? c.case_id : c.case_name;
    res.kind = c.kind;
    res.cell_id = c.cell_id;
    res.display_scale_den = c.display_scale_den;
    res.max_display_scale_den = c.max_display_scale_den;

    if (ok) {
      res.overscaled = (c.display_scale_den < c.max_display_scale_den);
      res.overscale_factor =
          res.overscaled ? compute_overscale_factor_1dp(c.max_display_scale_den, c.display_scale_den) : 1.0;
      res.overscale_pattern_required =
          res.overscaled && (c.largest_available_scale_den > 0) &&
          (c.display_scale_den < c.largest_available_scale_den);
      res.larger_scale_available =
          (c.largest_available_scale_den > 0) &&
          (c.largest_available_scale_den < c.max_display_scale_den);
      res.scale_boundary_required = c.chart_scale_boundaries && c.has_adjacent_different_scale;
      res.overlap_indication_required = c.is_same_scale_overlap;

      if (res.overscaled) {
        ++report.overscale_case_count;
        if (first_overscale_case.empty()) first_overscale_case = c.case_id;
        if (!c.observed_overscale_indication) {
          add_issue(report, SnpIssueSeverity::Invalid, "MissingOverscaleIndication", c.case_id,
                    "Overscaled display must show overscale indication (S-164 §3.9.1).");
        }
        if (c.observed_overscale_factor >= 0.0 &&
            std::fabs(c.observed_overscale_factor - res.overscale_factor) > 1e-6) {
          add_issue(report, SnpIssueSeverity::Invalid, "OverscaleFactorMismatch", c.case_id,
                    "Observed overscale factor disagrees with 1-decimal S-98 C-12.1.2 value.");
        }
        if (res.overscale_pattern_required && !c.observed_overscale_pattern) {
          add_issue(report, SnpIssueSeverity::Invalid, "MissingOverscalePattern", c.case_id,
                    "Overscale beyond largest available cell requires AP(OVERSC01) pattern.");
        }
      }

      if (res.larger_scale_available) {
        ++report.larger_scale_case_count;
        if (!c.observed_larger_scale_indication) {
          add_issue(report, SnpIssueSeverity::Invalid, "MissingLargerScaleIndication", c.case_id,
                    "Larger-scale ENC cell available at ship position requires indication (S-164 §3.9.2).");
        }
      }

      if (res.scale_boundary_required) {
        if (c.boundary_style != SnpBoundaryStyle::SolidChgrd &&
            c.boundary_style != SnpBoundaryStyle::Sclbdy51) {
          add_issue(report, SnpIssueSeverity::Invalid, "InvalidScaleBoundaryStyle", c.case_id,
                    "Chart scale boundary must use LS(SOLD,1,CHGRD) or LC(SCLBDY51) (S-164 §3.9.3).");
        }
      }

      if (c.kind == SnpCaseKind::DifferentScaleFill && !c.smaller_scale_fill_complete) {
        add_issue(report, SnpIssueSeverity::Invalid, "InvalidScaleBoundaryStyle", c.case_id,
                  "DifferentScaleFill must seamlessly fill outside larger-scale boundary with smaller-scale data.");
      }

      if (c.is_same_scale_overlap) {
        ++report.overlap_case_count;
        if (first_overlap_case.empty()) first_overlap_case = c.case_id;
        if (c.displayed_overlap_cell_count != 1) {
          add_issue(report, SnpIssueSeverity::Invalid, "SimultaneousOverlapDisplay", c.case_id,
                    "Same-scale overlapping cells must display exactly 1 cell at a time (S-164 §3.9.4).");
        }
        if (!c.observed_overlap_indication) {
          add_issue(report, SnpIssueSeverity::Invalid, "MissingOverlapIndication", c.case_id,
                    "Same-scale overlapping cells must display permanent 'overlap' indication.");
        }
      }

      if (c.kind == SnpCaseKind::ScaleMinimum && !c.scale_minimum_enabled) {
        if (first_scamin_disabled_case.empty()) first_scamin_disabled_case = c.case_id;
      }
    }

    const std::size_t idx = report.results.size();
    report.results.push_back(std::move(res));
    if (!c.case_id.empty() && case_index.count(c.case_id) == 0) {
      case_index[c.case_id] = idx;
    }
    if (!ok && !c.case_id.empty()) {
      invalid_cases.insert(c.case_id);
    }
  }

  // Evaluate SCAMIN features (§3.9.7)
  std::unordered_set<std::string> seen_features;
  for (std::size_t i = 0; i < scenario.features.size(); ++i) {
    const SnpScaminFeature& f = scenario.features[i];
    const std::string subj = f.feature_id.empty() ? ("feature#" + std::to_string(i)) : f.feature_id;
    bool ok = true;
    if (f.feature_id.empty()) {
      add_issue(report, SnpIssueSeverity::Invalid, "InvalidCaseConfig", subj,
                "SCAMIN feature_id must not be empty.");
      ok = false;
    } else if (!seen_features.insert(f.feature_id).second) {
      add_issue(report, SnpIssueSeverity::Invalid, "InvalidCaseConfig", f.feature_id,
                "Duplicate SCAMIN feature_id.");
      ok = false;
    }
    auto it = case_index.find(f.case_id);
    if (it == case_index.end()) {
      add_issue(report, SnpIssueSeverity::Invalid, "InvalidCaseConfig", subj,
                "SCAMIN feature references unknown case_id: " + f.case_id);
      ok = false;
    }
    if (f.scale_minimum < 0) {
      add_issue(report, SnpIssueSeverity::Invalid, "InvalidCaseConfig", subj,
                "SCAMIN scale_minimum must be >= 0.");
      ok = false;
    }
    if (!ok || invalid_cases.count(f.case_id) > 0) continue;

    const std::size_t cidx = it->second;
    const SnpCase& c = scenario.cases[cidx];
    SnpCaseResult& res = report.results[cidx];

    const bool expected_vis =
        resolve_scamin_feature_visible(c.scale_minimum_enabled, c.display_scale_den, f.scale_minimum);
    if (f.observed_supplied && f.observed_visible != expected_vis) {
      add_issue(report, SnpIssueSeverity::Invalid, "ScaleMinimumRuleViolation", f.feature_id,
                expected_vis ? "Feature suppressed despite display scale <= SCAMIN or SCAMIN disabled."
                             : "Feature visible despite display scale > SCAMIN with SCAMIN enabled.");
    }
    if (expected_vis) {
      ++res.visible_feature_count;
      ++report.visible_scamin_feature_count;
    } else {
      ++res.suppressed_feature_count;
      ++report.suppressed_scamin_feature_count;
    }
  }

  // Frozen 3 Warning rules
  if (!first_overscale_case.empty()) {
    add_issue(report, SnpIssueSeverity::Warning, "OverscaleActive", first_overscale_case,
              "One or more cells are displayed overscaled.");
  }
  if (!first_overlap_case.empty()) {
    add_issue(report, SnpIssueSeverity::Warning, "SameScaleOverlapPresent", first_overlap_case,
              "Same-scale overlapping ENC cells present with permanent 'overlap' indication.");
  }
  if (!first_scamin_disabled_case.empty()) {
    add_issue(report, SnpIssueSeverity::Warning, "ScaleMinimumDisabled", first_scamin_disabled_case,
              "ScaleMinimum filtering is disabled; all features displayed regardless of SCAMIN.");
  }

  if (report.invalid_count > 0) {
    report.verdict = SnpVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = SnpVerdict::Warning;
  } else {
    report.verdict = SnpVerdict::Valid;
  }
  return report;
}

bool parse_scale_nav_purpose_ini(std::string_view text, SnpScenario& out, std::string& error) {
  out = SnpScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Sec { None, Scenario, Case, Feature };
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
        } else if (name == "feature") {
          sec = Sec::Feature;
          out.features.emplace_back();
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
          SnpCase& c = out.cases.back();
          if (k == "case_id") {
            c.case_id = v;
          } else if (k == "case_name") {
            c.case_name = v;
          } else if (k == "kind") {
            if (!parse_case_kind(v, c.kind)) {
              error = "Line " + std::to_string(lineno) + ": invalid kind '" + v + "'";
              return false;
            }
          } else if (k == "cell_id") {
            c.cell_id = v;
          } else if (k == "display_scale_den") {
            if (!parse_int(v, c.display_scale_den)) {
              error = "Line " + std::to_string(lineno) + ": invalid display_scale_den";
              return false;
            }
          } else if (k == "max_display_scale_den") {
            if (!parse_int(v, c.max_display_scale_den)) {
              error = "Line " + std::to_string(lineno) + ": invalid max_display_scale_den";
              return false;
            }
          } else if (k == "largest_available_scale_den") {
            if (!parse_int(v, c.largest_available_scale_den)) {
              error = "Line " + std::to_string(lineno) + ": invalid largest_available_scale_den";
              return false;
            }
          } else if (k == "chart_scale_boundaries") {
            if (!parse_bool(v, c.chart_scale_boundaries)) {
              error = "Line " + std::to_string(lineno) + ": invalid chart_scale_boundaries";
              return false;
            }
          } else if (k == "has_adjacent_different_scale") {
            if (!parse_bool(v, c.has_adjacent_different_scale)) {
              error = "Line " + std::to_string(lineno) + ": invalid has_adjacent_different_scale";
              return false;
            }
          } else if (k == "boundary_style") {
            if (!parse_boundary_style(v, c.boundary_style)) {
              error = "Line " + std::to_string(lineno) + ": invalid boundary_style '" + v + "'";
              return false;
            }
          } else if (k == "smaller_scale_fill_complete") {
            if (!parse_bool(v, c.smaller_scale_fill_complete)) {
              error = "Line " + std::to_string(lineno) + ": invalid smaller_scale_fill_complete";
              return false;
            }
          } else if (k == "is_same_scale_overlap") {
            if (!parse_bool(v, c.is_same_scale_overlap)) {
              error = "Line " + std::to_string(lineno) + ": invalid is_same_scale_overlap";
              return false;
            }
          } else if (k == "displayed_overlap_cell_count") {
            if (!parse_int(v, c.displayed_overlap_cell_count)) {
              error = "Line " + std::to_string(lineno) + ": invalid displayed_overlap_cell_count";
              return false;
            }
          } else if (k == "scale_minimum_enabled") {
            if (!parse_bool(v, c.scale_minimum_enabled)) {
              error = "Line " + std::to_string(lineno) + ": invalid scale_minimum_enabled";
              return false;
            }
          } else if (k == "observed_overscale_indication") {
            if (!parse_bool(v, c.observed_overscale_indication)) {
              error = "Line " + std::to_string(lineno) + ": invalid observed_overscale_indication";
              return false;
            }
          } else if (k == "observed_overscale_pattern") {
            if (!parse_bool(v, c.observed_overscale_pattern)) {
              error = "Line " + std::to_string(lineno) + ": invalid observed_overscale_pattern";
              return false;
            }
          } else if (k == "observed_overscale_factor") {
            if (!parse_double(v, c.observed_overscale_factor)) {
              error = "Line " + std::to_string(lineno) + ": invalid observed_overscale_factor";
              return false;
            }
          } else if (k == "observed_larger_scale_indication") {
            if (!parse_bool(v, c.observed_larger_scale_indication)) {
              error = "Line " + std::to_string(lineno) + ": invalid observed_larger_scale_indication";
              return false;
            }
          } else if (k == "observed_overlap_indication") {
            if (!parse_bool(v, c.observed_overlap_indication)) {
              error = "Line " + std::to_string(lineno) + ": invalid observed_overlap_indication";
              return false;
            }
          } else {
            error = "Line " + std::to_string(lineno) + ": unknown [case] key '" + k + "'";
            return false;
          }
        } else if (sec == Sec::Feature) {
          SnpScaminFeature& f = out.features.back();
          if (k == "feature_id") {
            f.feature_id = v;
          } else if (k == "case_id") {
            f.case_id = v;
          } else if (k == "scale_minimum") {
            if (!parse_int(v, f.scale_minimum)) {
              error = "Line " + std::to_string(lineno) + ": invalid scale_minimum";
              return false;
            }
          } else if (k == "observed_visible") {
            if (!parse_bool(v, f.observed_visible)) {
              error = "Line " + std::to_string(lineno) + ": invalid observed_visible";
              return false;
            }
            f.observed_supplied = true;
          } else {
            error = "Line " + std::to_string(lineno) + ": unknown [feature] key '" + k + "'";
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

bool load_scale_nav_purpose_file(const std::string& path, SnpScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    error = "Failed to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_scale_nav_purpose_ini(oss.str(), out, error);
}

std::string format_scale_nav_purpose_summary(const ScaleNavPurposeReport& report) {
  std::ostringstream oss;
  oss << "S-164 Scale & Navigation Purpose Report\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << snp_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Cases: " << report.case_count
      << " | Overscale=" << report.overscale_case_count
      << " | LargerScale=" << report.larger_scale_case_count
      << " | Overlap=" << report.overlap_case_count
      << " | SCAMIN Vis=" << report.visible_scamin_feature_count
      << " Supp=" << report.suppressed_scamin_feature_count << "\n";

  for (const auto& r : report.results) {
    oss << "  - " << r.case_name << " [" << r.case_id << "] (" << r.cell_id << ", "
        << snp_case_kind_name(r.kind) << "): "
        << "1:" << r.display_scale_den << "/1:" << r.max_display_scale_den;
    if (r.overscaled) {
      oss << " ov=" << std::fixed << std::setprecision(1) << r.overscale_factor << "x";
      if (r.overscale_pattern_required) oss << " AP(OVERSC01)";
    }
    if (r.larger_scale_available) oss << " larger";
    if (r.scale_boundary_required) oss << " bdy";
    if (r.overlap_indication_required) oss << " overlap";
    if (r.visible_feature_count > 0 || r.suppressed_feature_count > 0) {
      oss << " vis=" << r.visible_feature_count << " supp=" << r.suppressed_feature_count;
    }
    oss << "\n";
  }
  if (!report.issues.empty()) {
    oss << "Diagnostics:\n";
    for (const auto& iss : report.issues) {
      oss << "  [" << (iss.severity == SnpIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
          << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
    }
  }
  return oss.str();
}

}  // namespace s100
