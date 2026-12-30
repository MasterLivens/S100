#include "s100/safety_contour_display.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <set>
#include <sstream>

namespace s100 {
namespace {

constexpr double kEps = 1e-6;

std::string trim(std::string_view sv) {
  size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string to_lower_ascii(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (char ch : sv) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
  }
  return out;
}

bool parse_double_strict(const std::string& s, double& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end == s.c_str() || *end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool parse_int_strict(const std::string& s, int& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (end == s.c_str() || *end != '\0') return false;
  if (v < std::numeric_limits<int>::min() || v > std::numeric_limits<int>::max()) return false;
  out = static_cast<int>(v);
  return true;
}

bool parse_bool_strict(const std::string& s, bool& out) {
  const std::string l = to_lower_ascii(trim(s));
  if (l == "true" || l == "1" || l == "yes" || l == "on") {
    out = true;
    return true;
  }
  if (l == "false" || l == "0" || l == "no" || l == "off") {
    out = false;
    return true;
  }
  return false;
}

bool parse_contour_list(const std::string& s, std::vector<double>& out) {
  out.clear();
  std::string cur;
  auto flush = [&]() -> bool {
    const std::string t = trim(cur);
    cur.clear();
    if (t.empty()) return true;
    double v = 0.0;
    if (!parse_double_strict(t, v)) return false;
    out.push_back(v);
    return true;
  };
  for (char ch : s) {
    if (ch == ',' || ch == ';' || std::isspace(static_cast<unsigned char>(ch))) {
      if (!flush()) return false;
    } else {
      cur.push_back(ch);
    }
  }
  return flush();
}

void add_issue(SafetyContourDisplayReport& rep, ScdpIssueSeverity sev,
               const std::string& code, const std::string& subject,
               const std::string& msg) {
  rep.issues.push_back({sev, code, subject, msg});
  if (sev == ScdpIssueSeverity::Invalid) {
    ++rep.invalid_count;
  } else {
    ++rep.warning_count;
  }
}

bool adjacent_contours(const std::vector<double>& contours, double displayed,
                       double& shallow, double& deep) {
  bool have_shallow = false;
  bool have_deep = false;
  shallow = 0.0;
  deep = 0.0;
  for (double c : contours) {
    if (!std::isfinite(c)) continue;
    if (c < displayed - kEps) {
      if (!have_shallow || c > shallow) {
        shallow = c;
        have_shallow = true;
      }
    } else if (c > displayed + kEps) {
      if (!have_deep || c < deep) {
        deep = c;
        have_deep = true;
      }
    }
  }
  return have_shallow && have_deep;
}

}  // namespace

const char* scdp_verdict_name(ScdpVerdict v) {
  switch (v) {
    case ScdpVerdict::Valid:
      return "Valid";
    case ScdpVerdict::Warning:
      return "Warning";
    case ScdpVerdict::Invalid:
      return "Invalid";
  }
  return "Invalid";
}

bool resolve_displayed_safety_contour(const std::vector<double>& contours_m,
                                      double selected_m,
                                      double& displayed_m,
                                      bool& exact_match) {
  exact_match = false;
  displayed_m = 0.0;
  bool found_deeper = false;
  double next_deeper = 0.0;
  for (double c : contours_m) {
    if (!std::isfinite(c)) continue;
    if (std::fabs(c - selected_m) <= kEps) {
      displayed_m = c;
      exact_match = true;
      return true;
    }
    if (c > selected_m + kEps) {
      if (!found_deeper || c < next_deeper) {
        next_deeper = c;
        found_deeper = true;
      }
    }
  }
  if (found_deeper) {
    displayed_m = next_deeper;
    exact_match = false;
    return true;
  }
  return false;
}

ScdpScenario builtin_s164_safety_contour_display_scenario() {
  ScdpScenario sc;
  sc.scenario_name = "S-164 §3.3.4 Safety Contour Display Suite";

  sc.cells.push_back({"101AA00X0000.000",
                      {0.0, 2.0, 5.0, 10.0, 20.0, 30.0, 50.0, 100.0, 200.0, 300.0, 400.0}});
  sc.cells.push_back({"101AA00X01SE.000", {0.0, 2.0, 5.0, 10.0, 15.0, 20.0}});
  sc.cells.push_back({"101AA00X01NE.000", {0.0, 2.0, 5.0, 10.0, 20.0}});

  sc.dangers.push_back({"DNG_5", "101AA00X01NE.000", 3.2, true});
  sc.dangers.push_back({"DNG_10", "101AA00X01NE.000", 7.4, true});

  auto make_case = [](const std::string& name, const std::string& cell, bool set,
                      double selected, bool dangers, bool four, int scale,
                      const std::string& cat) {
    ScdpCase c;
    c.case_name = name;
    c.cell_id = cell;
    c.safety_contour_set = set;
    c.selected_safety_contour_m = selected;
    c.shallow_water_dangers = dangers;
    c.four_shades = four;
    c.four_shades_supported = true;
    c.display_scale = scale;
    c.display_category = cat;
    return c;
  };

  sc.cases.push_back(make_case("SafetyContourDisplay1", "101AA00X0000.000", false, 30.0,
                               false, false, 52000, "Display Base"));

  sc.cases.push_back(make_case("SafetyContourDisplay2", "101AA00X01SE.000", true, 15.0,
                               false, false, 22000, "Display Base"));
  sc.cases.push_back(make_case("SafetyContourDisplay2", "101AA00X01NE.000", true, 15.0,
                               false, false, 22000, "Display Base"));
  sc.cases.push_back(make_case("SafetyContourDisplay2", "101AA00X0000.000", true, 15.0,
                               false, false, 52000, "Display Base"));

  sc.cases.push_back(make_case("SafetyContourDisplay3", "101AA00X01NE.000", true, 5.0,
                               true, false, 22000, "Other"));
  sc.cases.push_back(make_case("SafetyContourDisplay3", "101AA00X01NE.000", true, 10.0,
                               true, false, 22000, "Other"));

  sc.cases.push_back(make_case("SafetyContourDisplay4", "101AA00X01NE.000", true, 5.0,
                               true, true, 22000, "Other"));
  sc.cases.push_back(make_case("SafetyContourDisplay4", "101AA00X01NE.000", true, 10.0,
                               true, true, 22000, "Other"));
  return sc;
}

SafetyContourDisplayReport evaluate_safety_contour_display(const ScdpScenario& scenario) {
  SafetyContourDisplayReport rep;
  rep.scenario_name = scenario.scenario_name;
  rep.case_count = static_cast<int>(scenario.cases.size());

  if (scenario.cells.empty() || scenario.cases.empty()) {
    add_issue(rep, ScdpIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "cells or cases empty");
  }

  std::set<std::string> cell_ids;
  std::map<std::string, const ScdpCell*> cells;
  for (const auto& cell : scenario.cells) {
    bool bad = false;
    if (cell.cell_id.empty() || !cell_ids.insert(cell.cell_id).second) bad = true;
    if (cell.contours_m.empty()) bad = true;
    for (double c : cell.contours_m) {
      if (!std::isfinite(c) || c < 0.0) bad = true;
    }
    if (bad) {
      add_issue(rep, ScdpIssueSeverity::Invalid, "InvalidCellDefinition",
                cell.cell_id.empty() ? "cell" : cell.cell_id,
                "cell_id empty/duplicate, contour list empty, or contour negative/non-finite");
    }
    if (!cell.cell_id.empty()) cells[cell.cell_id] = &cell;
  }

  std::set<std::string> danger_ids;
  for (const auto& d : scenario.dangers) {
    bool bad = false;
    if (d.danger_id.empty() || !danger_ids.insert(d.danger_id).second) bad = true;
    if (cells.find(d.cell_id) == cells.end()) bad = true;
    if (!std::isfinite(d.depth_m)) bad = true;
    if (bad) {
      add_issue(rep, ScdpIssueSeverity::Invalid, "InvalidIsolatedDanger",
                d.danger_id.empty() ? "danger" : d.danger_id,
                "danger_id empty/duplicate, unknown cell, or depth non-finite");
    }
  }

  bool any_default = false;
  bool any_next = false;
  bool any_isolated = false;

  for (const auto& cs : scenario.cases) {
    const std::string subj = cs.case_name.empty() ? "case" : cs.case_name;
    bool bad_case = false;
    if (cs.case_name.empty()) bad_case = true;
    if (cells.find(cs.cell_id) == cells.end()) bad_case = true;
    if (cs.display_scale <= 0) bad_case = true;
    if (!std::isfinite(cs.selected_safety_contour_m) || cs.selected_safety_contour_m < 0.0) {
      bad_case = true;
    }
    if (bad_case) {
      add_issue(rep, ScdpIssueSeverity::Invalid, "InvalidCaseDefinition", subj,
                "case_name empty, unknown cell, display_scale <= 0, or selected contour invalid");
    }

    ScdpCaseResult r;
    r.case_name = cs.case_name;
    r.cell_id = cs.cell_id;
    r.used_default_30m = !cs.safety_contour_set;
    const double selected = cs.safety_contour_set ? cs.selected_safety_contour_m : 30.0;
    r.selected_safety_contour_m = selected;
    if (r.used_default_30m) {
      any_default = true;
      ++rep.default_30m_count;
    }

    const auto cit = cells.find(cs.cell_id);
    bool resolved = false;
    if (cit != cells.end() && std::isfinite(selected) && selected >= 0.0) {
      resolved = resolve_displayed_safety_contour(cit->second->contours_m, selected,
                                                  r.displayed_safety_contour_m, r.exact_match);
      if (!resolved) {
        add_issue(rep, ScdpIssueSeverity::Invalid, "NoNextDeeperContour", subj,
                  "selected safety contour is absent and no deeper contour exists in the cell");
      } else {
        r.next_deeper = !r.exact_match;
        if (r.next_deeper) {
          any_next = true;
          ++rep.next_deeper_count;
        }
        if (r.displayed_safety_contour_m + kEps < selected) {
          add_issue(rep, ScdpIssueSeverity::Invalid, "ShallowerContourViolation", subj,
                    "displayed safety contour is shallower than the selected value");
        }
      }
    }

    if (cs.observed_displayed_contour_m >= 0.0) {
      if (cs.observed_displayed_contour_m + kEps < selected) {
        add_issue(rep, ScdpIssueSeverity::Invalid, "ShallowerContourViolation", subj,
                  "observed displayed contour is shallower than the selected value");
      }
      if (resolved && std::fabs(cs.observed_displayed_contour_m - r.displayed_safety_contour_m) > kEps) {
        add_issue(rep, ScdpIssueSeverity::Invalid, "DisplayedContourMismatch", subj,
                  "observed displayed contour does not match the resolved displayed contour");
      }
    }

    if (cs.shallow_water_dangers) {
      for (const auto& d : scenario.dangers) {
        if (d.cell_id == cs.cell_id && d.in_unsafe_water) {
          ++r.isolated_danger_count;
        }
      }
      r.isolated_dangers_displayed = r.isolated_danger_count > 0;
      if (r.isolated_dangers_displayed) {
        any_isolated = true;
        ++rep.isolated_danger_display_count;
      }
      if (cs.observed_isolated_dangers_supplied &&
          cs.observed_isolated_dangers_shown != r.isolated_dangers_displayed) {
        add_issue(rep, ScdpIssueSeverity::Invalid, "DisplayedContourMismatch", subj,
                  "observed isolated-danger display does not match the resolved display");
      }
    }

    if (cs.four_shades && cs.four_shades_supported && resolved && cit != cells.end()) {
      double shallow = 0.0;
      double deep = 0.0;
      if (!adjacent_contours(cit->second->contours_m, r.displayed_safety_contour_m, shallow, deep)) {
        add_issue(rep, ScdpIssueSeverity::Invalid, "FourShadeContourMissing", subj,
                  "four shades applied but the displayed safety contour lacks a shallower or deeper neighbour");
      } else {
        r.four_shades_applied = true;
        r.shallow_contour_m = shallow;
        r.deep_contour_m = deep;
        ++rep.four_shades_count;
      }
    }

    rep.results.push_back(r);
  }

  if (any_default) {
    add_issue(rep, ScdpIssueSeverity::Warning, "DefaultSafetyContour30m", "scenario",
              "at least one case uses the factory default safety contour of 30 m");
  }
  if (any_next) {
    add_issue(rep, ScdpIssueSeverity::Warning, "NextDeeperContourSelected", "scenario",
              "at least one case selected the next deeper contour because the selected value is absent");
  }
  if (any_isolated) {
    add_issue(rep, ScdpIssueSeverity::Warning, "IsolatedDangerInUnsafeWater", "scenario",
              "isolated dangers in unsafe water are displayed because shallow water dangers are on");
  }

  if (rep.invalid_count > 0) {
    rep.verdict = ScdpVerdict::Invalid;
  } else if (rep.warning_count > 0) {
    rep.verdict = ScdpVerdict::Warning;
  } else {
    rep.verdict = ScdpVerdict::Valid;
  }
  return rep;
}

bool parse_safety_contour_display_ini(std::string_view text, ScdpScenario& out, std::string& error) {
  out = ScdpScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Cell, Danger, Case };
  Section sec = Section::None;
  ScdpCell cur_cell;
  ScdpIsolatedDanger cur_danger;
  ScdpCase cur_case;
  bool has_scenario = false;

  auto flush_section = [&]() {
    if (sec == Section::Cell) {
      out.cells.push_back(cur_cell);
      cur_cell = ScdpCell{};
    } else if (sec == Section::Danger) {
      out.dangers.push_back(cur_danger);
      cur_danger = ScdpIsolatedDanger{};
    } else if (sec == Section::Case) {
      out.cases.push_back(cur_case);
      cur_case = ScdpCase{};
    }
  };

  size_t pos = 0;
  int line_no = 0;
  while (pos <= text.size()) {
    const size_t nl = text.find('\n', pos);
    std::string_view raw_line =
        (nl == std::string_view::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
    if (!raw_line.empty() && raw_line.back() == '\r') raw_line.remove_suffix(1);
    ++line_no;

    const std::string line = trim(raw_line);
    if (!line.empty() && line[0] != '#' && line[0] != ';') {
      if (line.front() == '[' && line.back() == ']') {
        flush_section();
        const std::string sec_name = to_lower_ascii(trim(line.substr(1, line.size() - 2)));
        if (sec_name == "scenario") {
          sec = Section::Scenario;
          has_scenario = true;
        } else if (sec_name == "cell") {
          sec = Section::Cell;
          cur_cell = ScdpCell{};
        } else if (sec_name == "danger") {
          sec = Section::Danger;
          cur_danger = ScdpIsolatedDanger{};
        } else if (sec_name == "case") {
          sec = Section::Case;
          cur_case = ScdpCase{};
        } else {
          error = "Line " + std::to_string(line_no) + ": unknown section [" + sec_name + "]";
          return false;
        }
      } else {
        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
          error = "Line " + std::to_string(line_no) + ": expected key = value";
          return false;
        }
        const std::string key = to_lower_ascii(trim(line.substr(0, eq)));
        const std::string val = trim(line.substr(eq + 1));

        if (sec == Section::Scenario) {
          if (key == "scenario_name" || key == "name") {
            out.scenario_name = val;
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Cell) {
          if (key == "cell_id" || key == "id") {
            cur_cell.cell_id = val;
          } else if (key == "contours" || key == "contours_m") {
            if (!parse_contour_list(val, cur_cell.contours_m)) {
              error = "Line " + std::to_string(line_no) + ": invalid contours";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [cell] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Danger) {
          if (key == "danger_id" || key == "id") {
            cur_danger.danger_id = val;
          } else if (key == "cell_id") {
            cur_danger.cell_id = val;
          } else if (key == "depth_m" || key == "depth") {
            if (!parse_double_strict(val, cur_danger.depth_m)) {
              error = "Line " + std::to_string(line_no) + ": invalid depth_m";
              return false;
            }
          } else if (key == "in_unsafe_water") {
            if (!parse_bool_strict(val, cur_danger.in_unsafe_water)) {
              error = "Line " + std::to_string(line_no) + ": invalid in_unsafe_water";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [danger] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Case) {
          if (key == "case_name" || key == "name") {
            cur_case.case_name = val;
          } else if (key == "cell_id") {
            cur_case.cell_id = val;
          } else if (key == "safety_contour_set") {
            if (!parse_bool_strict(val, cur_case.safety_contour_set)) {
              error = "Line " + std::to_string(line_no) + ": invalid safety_contour_set";
              return false;
            }
          } else if (key == "selected_safety_contour_m") {
            if (!parse_double_strict(val, cur_case.selected_safety_contour_m)) {
              error = "Line " + std::to_string(line_no) + ": invalid selected_safety_contour_m";
              return false;
            }
          } else if (key == "shallow_water_dangers") {
            if (!parse_bool_strict(val, cur_case.shallow_water_dangers)) {
              error = "Line " + std::to_string(line_no) + ": invalid shallow_water_dangers";
              return false;
            }
          } else if (key == "four_shades") {
            if (!parse_bool_strict(val, cur_case.four_shades)) {
              error = "Line " + std::to_string(line_no) + ": invalid four_shades";
              return false;
            }
          } else if (key == "four_shades_supported") {
            if (!parse_bool_strict(val, cur_case.four_shades_supported)) {
              error = "Line " + std::to_string(line_no) + ": invalid four_shades_supported";
              return false;
            }
          } else if (key == "display_scale" || key == "scale") {
            if (!parse_int_strict(val, cur_case.display_scale)) {
              error = "Line " + std::to_string(line_no) + ": invalid display_scale";
              return false;
            }
          } else if (key == "display_category") {
            cur_case.display_category = val;
          } else if (key == "observed_displayed_contour_m") {
            if (!parse_double_strict(val, cur_case.observed_displayed_contour_m)) {
              error = "Line " + std::to_string(line_no) + ": invalid observed_displayed_contour_m";
              return false;
            }
          } else if (key == "observed_isolated_dangers_shown") {
            if (!parse_bool_strict(val, cur_case.observed_isolated_dangers_shown)) {
              error = "Line " + std::to_string(line_no) + ": invalid observed_isolated_dangers_shown";
              return false;
            }
            cur_case.observed_isolated_dangers_supplied = true;
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [case] key '" + key + "'";
            return false;
          }
        } else {
          error = "Line " + std::to_string(line_no) + ": key outside section";
          return false;
        }
      }
    }

    if (nl == std::string_view::npos) break;
    pos = nl + 1;
  }

  flush_section();
  if (!has_scenario && out.cells.empty() && out.cases.empty()) {
    error = "INI missing [scenario], [cell] or [case] sections";
    return false;
  }
  return true;
}

bool load_safety_contour_display_file(const std::string& path, ScdpScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Unable to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_safety_contour_display_ini(oss.str(), out, error);
}

std::string format_safety_contour_display_summary(const SafetyContourDisplayReport& report) {
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(2);
  oss << "S-164 Safety Contour Display Report (S-164 §3.3.4)\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << scdp_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Cases: " << report.case_count
      << " (default30=" << report.default_30m_count
      << ", nextDeeper=" << report.next_deeper_count
      << ", isolated=" << report.isolated_danger_display_count
      << ", fourShades=" << report.four_shades_count << ")\n";

  if (!report.results.empty()) {
    oss << "\nCase Results:\n";
    for (const auto& r : report.results) {
      oss << "  - " << r.case_name << " cell=" << r.cell_id
          << " selected=" << r.selected_safety_contour_m << " m"
          << " displayed=" << r.displayed_safety_contour_m << " m"
          << (r.used_default_30m ? " default30" : "")
          << (r.next_deeper ? " nextDeeper" : "")
          << (r.exact_match ? " exact" : "");
      if (r.four_shades_applied) {
        oss << " shallow=" << r.shallow_contour_m << " m deep=" << r.deep_contour_m << " m";
      }
      if (r.isolated_dangers_displayed) {
        oss << " isolated=" << r.isolated_danger_count;
      }
      oss << "\n";
    }
  }
  if (!report.issues.empty()) {
    oss << "\nDiagnostics:\n";
    for (const auto& iss : report.issues) {
      oss << "  - [" << (iss.severity == ScdpIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
          << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
    }
  }
  return oss.str();
}

}  // namespace s100
