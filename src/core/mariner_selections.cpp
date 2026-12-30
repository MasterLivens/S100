#include "s100/mariner_selections.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <set>
#include <sstream>

namespace s100 {
namespace {

bool valid_lat(double lat) {
  return std::isfinite(lat) && lat >= -90.0 && lat <= 90.0;
}

bool valid_lon(double lon) {
  return std::isfinite(lon) && lon >= -180.0 && lon <= 180.0;
}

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

std::string normalize_token(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (char ch : sv) {
    if (std::isalnum(static_cast<unsigned char>(ch))) {
      out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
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

bool parse_boundary_style_strict(const std::string& s, MsBoundaryStyle& out) {
  const std::string n = normalize_token(s);
  if (n == "plain" || n == "plainboundary" || n == "plainboundaries") {
    out = MsBoundaryStyle::Plain;
    return true;
  }
  if (n == "symbolized" || n == "symbolised" || n == "symbolizedboundary" ||
      n == "symbolisedboundaries" || n == "symbolizedboundaries") {
    out = MsBoundaryStyle::Symbolized;
    return true;
  }
  if (n == "conflicting" || n == "both") {
    out = MsBoundaryStyle::Conflicting;
    return true;
  }
  if (n == "unknown") {
    out = MsBoundaryStyle::Unknown;
    return true;
  }
  return false;
}

bool parse_feature_kind_strict(const std::string& s, MsFeatureKind& out) {
  const std::string n = normalize_token(s);
  if (n == "pointsymbol" || n == "point") {
    out = MsFeatureKind::PointSymbol;
    return true;
  }
  if (n == "areaboundary" || n == "boundary" || n == "area") {
    out = MsFeatureKind::AreaBoundary;
    return true;
  }
  return false;
}

bool parse_portrayal_mode_strict(const std::string& s, MsPortrayalMode& out) {
  const std::string n = normalize_token(s);
  if (n == "unspecified" || n == "auto") {
    out = MsPortrayalMode::Unspecified;
    return true;
  }
  if (n == "paperchartpoint" || n == "paperchart") {
    out = MsPortrayalMode::PaperChartPoint;
    return true;
  }
  if (n == "simplifiedpoint" || n == "simplified") {
    out = MsPortrayalMode::SimplifiedPoint;
    return true;
  }
  if (n == "plainboundary" || n == "plain") {
    out = MsPortrayalMode::PlainBoundary;
    return true;
  }
  if (n == "symbolizedboundary" || n == "symbolisedboundary" ||
      n == "symbolized" || n == "symbolised") {
    out = MsPortrayalMode::SymbolizedBoundary;
    return true;
  }
  return false;
}

void add_issue(MarinerSelectionsReport& rep, MsIssueSeverity sev,
               const std::string& code, const std::string& subject,
               const std::string& msg) {
  rep.issues.push_back({sev, code, subject, msg});
  if (sev == MsIssueSeverity::Invalid) {
    ++rep.invalid_count;
  } else {
    ++rep.warning_count;
  }
}

}  // namespace

const char* ms_verdict_name(MsVerdict v) {
  switch (v) {
    case MsVerdict::Valid:
      return "Valid";
    case MsVerdict::Warning:
      return "Warning";
    case MsVerdict::Invalid:
      return "Invalid";
  }
  return "Invalid";
}

const char* ms_boundary_style_name(MsBoundaryStyle s) {
  switch (s) {
    case MsBoundaryStyle::Unknown:
      return "Unknown";
    case MsBoundaryStyle::Plain:
      return "Plain";
    case MsBoundaryStyle::Symbolized:
      return "Symbolized";
    case MsBoundaryStyle::Conflicting:
      return "Conflicting";
  }
  return "Unknown";
}

const char* ms_feature_kind_name(MsFeatureKind k) {
  switch (k) {
    case MsFeatureKind::PointSymbol:
      return "PointSymbol";
    case MsFeatureKind::AreaBoundary:
      return "AreaBoundary";
  }
  return "PointSymbol";
}

const char* ms_portrayal_mode_name(MsPortrayalMode m) {
  switch (m) {
    case MsPortrayalMode::Unspecified:
      return "Unspecified";
    case MsPortrayalMode::PaperChartPoint:
      return "PaperChartPoint";
    case MsPortrayalMode::SimplifiedPoint:
      return "SimplifiedPoint";
    case MsPortrayalMode::PlainBoundary:
      return "PlainBoundary";
    case MsPortrayalMode::SymbolizedBoundary:
      return "SymbolizedBoundary";
  }
  return "Unspecified";
}

MsPortrayalMode resolve_expected_mariner_mode(MsFeatureKind kind,
                                              bool simplified_points,
                                              MsBoundaryStyle boundary_style) {
  if (kind == MsFeatureKind::PointSymbol) {
    return simplified_points ? MsPortrayalMode::SimplifiedPoint
                             : MsPortrayalMode::PaperChartPoint;
  }
  if (boundary_style == MsBoundaryStyle::Plain) {
    return MsPortrayalMode::PlainBoundary;
  }
  if (boundary_style == MsBoundaryStyle::Symbolized) {
    return MsPortrayalMode::SymbolizedBoundary;
  }
  return MsPortrayalMode::Unspecified;
}

MsScenario builtin_s164_mariner_selections_scenario() {
  MsScenario sc;
  sc.scenario_name = "S-164 §3.3.1 & §3.3.2 Independent Mariner Selections Suite";
  sc.display_category = "Other";
  sc.safety_contour_m = 10.0;
  sc.safety_depth_m = 10.0;

  // §3.3.1 SimplifiedSymbolsFalse / SimplifiedSymbolsTrue (1:10,000, 32°37.280'S 61°21.000'E)
  sc.entries.push_back({"MS_PT_FALSE", "SimplifiedSymbolsFalse", "101AA00X0001.000",
                        MsFeatureKind::PointSymbol, -32.621333, 61.350000, 10000,
                        false, MsBoundaryStyle::Symbolized, false, MsPortrayalMode::Unspecified});
  sc.entries.push_back({"MS_PT_TRUE", "SimplifiedSymbolsTrue", "101AA00X0001.000",
                        MsFeatureKind::PointSymbol, -32.621333, 61.350000, 10000,
                        true, MsBoundaryStyle::Symbolized, false, MsPortrayalMode::Unspecified});

  // §3.3.2 PlainBoundaries (1:5,000, 32°36.900'S with 61°20.840'E / 61°21.400'E / 61°21.950'E)
  sc.entries.push_back({"MS_PB_1", "PlainBoundaries", "101AA00X0001.000",
                        MsFeatureKind::AreaBoundary, -32.615000, 61.347333, 5000,
                        false, MsBoundaryStyle::Plain, true, MsPortrayalMode::Unspecified});
  sc.entries.push_back({"MS_PB_2", "PlainBoundaries", "101AA00X0001.000",
                        MsFeatureKind::AreaBoundary, -32.615000, 61.356667, 5000,
                        false, MsBoundaryStyle::Plain, true, MsPortrayalMode::Unspecified});
  sc.entries.push_back({"MS_PB_3", "PlainBoundaries", "101AA00X0001.000",
                        MsFeatureKind::AreaBoundary, -32.615000, 61.365833, 5000,
                        false, MsBoundaryStyle::Plain, true, MsPortrayalMode::Unspecified});

  // §3.3.2 Symbolisedboundaries (1:5,000, same three positions)
  sc.entries.push_back({"MS_SB_1", "Symbolisedboundaries", "101AA00X0001.000",
                        MsFeatureKind::AreaBoundary, -32.615000, 61.347333, 5000,
                        false, MsBoundaryStyle::Symbolized, false, MsPortrayalMode::Unspecified});
  sc.entries.push_back({"MS_SB_2", "Symbolisedboundaries", "101AA00X0001.000",
                        MsFeatureKind::AreaBoundary, -32.615000, 61.356667, 5000,
                        false, MsBoundaryStyle::Symbolized, false, MsPortrayalMode::Unspecified});
  sc.entries.push_back({"MS_SB_3", "Symbolisedboundaries", "101AA00X0001.000",
                        MsFeatureKind::AreaBoundary, -32.615000, 61.365833, 5000,
                        false, MsBoundaryStyle::Symbolized, false, MsPortrayalMode::Unspecified});

  return sc;
}

MarinerSelectionsReport evaluate_mariner_selections(const MsScenario& scenario) {
  MarinerSelectionsReport rep;
  rep.scenario_name = scenario.scenario_name;
  rep.display_category = scenario.display_category;
  rep.safety_contour_m = scenario.safety_contour_m;
  rep.safety_depth_m = scenario.safety_depth_m;
  rep.entry_count = static_cast<int>(scenario.entries.size());

  if (scenario.entries.empty() || scenario.display_category.empty() ||
      !std::isfinite(scenario.safety_contour_m) || scenario.safety_contour_m < 0.0 ||
      !std::isfinite(scenario.safety_depth_m) || scenario.safety_depth_m < 0.0) {
    add_issue(rep, MsIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "entries empty, display_category empty, or safety contour/depth invalid");
  }

  std::set<std::string> seen_ids;
  bool any_simplified = false;
  bool any_plain = false;
  bool any_all_text = false;

  for (const auto& e : scenario.entries) {
    const std::string subj = e.entry_id.empty() ? "entry" : e.entry_id;
    bool bad_entry = false;
    if (e.entry_id.empty() || !seen_ids.insert(e.entry_id).second) bad_entry = true;
    if (e.cell_id.empty()) bad_entry = true;
    if (!valid_lat(e.lat_deg) || !valid_lon(e.lon_deg)) bad_entry = true;
    if (e.display_scale <= 0) bad_entry = true;
    if (bad_entry) {
      add_issue(rep, MsIssueSeverity::Invalid, "InvalidInspectionEntry", subj,
                "entry_id empty/duplicate, cell_id empty, coordinate out of range, or display_scale <= 0");
    }

    if (e.boundary_style == MsBoundaryStyle::Unknown ||
        e.boundary_style == MsBoundaryStyle::Conflicting) {
      add_issue(rep, MsIssueSeverity::Invalid, "InvalidBoundaryStyle", subj,
                "boundary_style is Unknown or Conflicting (both Plain and Symbolized)");
    }

    if (e.feature_kind == MsFeatureKind::PointSymbol) {
      ++rep.point_entry_count;
    } else {
      ++rep.boundary_entry_count;
    }
    if (e.simplified_points) {
      ++rep.simplified_point_count;
      any_simplified = true;
    }
    if (e.boundary_style == MsBoundaryStyle::Plain) {
      ++rep.plain_boundary_count;
      any_plain = true;
    }
    if (e.all_text_groups_selected) {
      any_all_text = true;
    }

    const MsPortrayalMode expected =
        resolve_expected_mariner_mode(e.feature_kind, e.simplified_points, e.boundary_style);
    const MsPortrayalMode effective =
        (e.observed_mode == MsPortrayalMode::Unspecified) ? expected : e.observed_mode;
    const bool matched =
        (expected != MsPortrayalMode::Unspecified && effective == expected);

    if (e.observed_mode != MsPortrayalMode::Unspecified && e.observed_mode != expected) {
      ++rep.mismatch_count;
      add_issue(rep, MsIssueSeverity::Invalid, "SelectionModeMismatch", subj,
                std::string("observed mode ") + ms_portrayal_mode_name(e.observed_mode) +
                    " does not match expected " + ms_portrayal_mode_name(expected));
    }

    MsEntryResult r;
    r.entry_id = e.entry_id;
    r.case_name = e.case_name;
    r.cell_id = e.cell_id;
    r.feature_kind = e.feature_kind;
    r.lat_deg = e.lat_deg;
    r.lon_deg = e.lon_deg;
    r.display_scale = e.display_scale;
    r.simplified_points = e.simplified_points;
    r.boundary_style = e.boundary_style;
    r.all_text_groups_selected = e.all_text_groups_selected;
    r.expected_mode = expected;
    r.effective_mode = effective;
    r.matched = matched;
    rep.results.push_back(r);
  }

  if (any_simplified) {
    add_issue(rep, MsIssueSeverity::Warning, "SimplifiedPointsActive", "points",
              "at least one inspection entry uses simplified point symbols");
  }
  if (any_plain) {
    add_issue(rep, MsIssueSeverity::Warning, "PlainBoundariesActive", "boundaries",
              "at least one inspection entry uses plain area boundaries");
  }
  if (any_all_text) {
    add_issue(rep, MsIssueSeverity::Warning, "TextGroupsAllSelected", "text",
              "all text groups are selected on at least one inspection entry");
  }

  if (rep.invalid_count > 0) {
    rep.verdict = MsVerdict::Invalid;
  } else if (rep.warning_count > 0) {
    rep.verdict = MsVerdict::Warning;
  } else {
    rep.verdict = MsVerdict::Valid;
  }
  return rep;
}

bool parse_mariner_selections_ini(std::string_view text, MsScenario& out, std::string& error) {
  out = MsScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Entry };
  Section sec = Section::None;
  MsInspectionEntry cur_entry;
  bool has_scenario = false;

  auto flush_section = [&]() {
    if (sec == Section::Entry) {
      out.entries.push_back(cur_entry);
      cur_entry = MsInspectionEntry{};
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
        } else if (sec_name == "entry") {
          sec = Section::Entry;
          cur_entry = MsInspectionEntry{};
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
          } else if (key == "display_category") {
            out.display_category = val;
          } else if (key == "safety_contour_m") {
            if (!parse_double_strict(val, out.safety_contour_m)) {
              error = "Line " + std::to_string(line_no) + ": invalid safety_contour_m";
              return false;
            }
          } else if (key == "safety_depth_m") {
            if (!parse_double_strict(val, out.safety_depth_m)) {
              error = "Line " + std::to_string(line_no) + ": invalid safety_depth_m";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Entry) {
          if (key == "entry_id" || key == "id") {
            cur_entry.entry_id = val;
          } else if (key == "case_name" || key == "case") {
            cur_entry.case_name = val;
          } else if (key == "cell_id" || key == "cell") {
            cur_entry.cell_id = val;
          } else if (key == "feature_kind" || key == "kind") {
            if (!parse_feature_kind_strict(val, cur_entry.feature_kind)) {
              error = "Line " + std::to_string(line_no) + ": invalid feature_kind '" + val + "'";
              return false;
            }
          } else if (key == "lat_deg" || key == "lat") {
            if (!parse_double_strict(val, cur_entry.lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid lat";
              return false;
            }
          } else if (key == "lon_deg" || key == "lon") {
            if (!parse_double_strict(val, cur_entry.lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid lon";
              return false;
            }
          } else if (key == "display_scale" || key == "scale") {
            if (!parse_int_strict(val, cur_entry.display_scale)) {
              error = "Line " + std::to_string(line_no) + ": invalid display_scale";
              return false;
            }
          } else if (key == "simplified_points") {
            if (!parse_bool_strict(val, cur_entry.simplified_points)) {
              error = "Line " + std::to_string(line_no) + ": invalid simplified_points";
              return false;
            }
          } else if (key == "boundary_style") {
            if (!parse_boundary_style_strict(val, cur_entry.boundary_style)) {
              error = "Line " + std::to_string(line_no) + ": invalid boundary_style '" + val + "'";
              return false;
            }
          } else if (key == "all_text_groups_selected") {
            if (!parse_bool_strict(val, cur_entry.all_text_groups_selected)) {
              error = "Line " + std::to_string(line_no) + ": invalid all_text_groups_selected";
              return false;
            }
          } else if (key == "observed_mode") {
            if (!parse_portrayal_mode_strict(val, cur_entry.observed_mode)) {
              error = "Line " + std::to_string(line_no) + ": invalid observed_mode '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [entry] key '" + key + "'";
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
  if (!has_scenario && out.entries.empty()) {
    error = "INI missing [scenario] or [entry] sections";
    return false;
  }
  return true;
}

bool load_mariner_selections_file(const std::string& path, MsScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Unable to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_mariner_selections_ini(oss.str(), out, error);
}

std::string format_mariner_selections_summary(const MarinerSelectionsReport& report) {
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(2);
  oss << "S-164 Mariner Selections Report (S-164 §3.3.1-§3.3.2)\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << ms_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "DisplayCategory: " << report.display_category
      << " | SafetyContour: " << report.safety_contour_m << " m"
      << " | SafetyDepth: " << report.safety_depth_m << " m\n";
  oss << "Entries: " << report.entry_count
      << " (Point=" << report.point_entry_count
      << ", Boundary=" << report.boundary_entry_count
      << ", Simplified=" << report.simplified_point_count
      << ", Plain=" << report.plain_boundary_count
      << ", Mismatch=" << report.mismatch_count << ")\n";

  if (!report.results.empty()) {
    oss << "\nInspection Results:\n";
    for (const auto& r : report.results) {
      oss << "  - " << r.entry_id << " [" << r.case_name << "] "
          << ms_feature_kind_name(r.feature_kind)
          << " cell=" << r.cell_id
          << " scale=1:" << r.display_scale
          << " expected=" << ms_portrayal_mode_name(r.expected_mode)
          << " effective=" << ms_portrayal_mode_name(r.effective_mode)
          << " matched=" << (r.matched ? "yes" : "no") << "\n";
    }
  }
  if (!report.issues.empty()) {
    oss << "\nDiagnostics:\n";
    for (const auto& iss : report.issues) {
      oss << "  - [" << (iss.severity == MsIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
          << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
    }
  }
  return oss.str();
}

}  // namespace s100
