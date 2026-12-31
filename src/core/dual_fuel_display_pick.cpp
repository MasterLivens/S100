#include "s100/dual_fuel_display_pick.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <sstream>
#include <unordered_set>

namespace s100 {

namespace {

std::string trim(std::string_view sv) {
  std::size_t start = 0;
  while (start < sv.size() && std::isspace(static_cast<unsigned char>(sv[start]))) {
    ++start;
  }
  std::size_t end = sv.size();
  while (end > start && std::isspace(static_cast<unsigned char>(sv[end - 1]))) {
    --end;
  }
  return std::string(sv.substr(start, end - start));
}

std::string to_lower_ascii(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (char c : sv) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

bool parse_bool_strict(std::string_view raw, bool& out) {
  const std::string low = to_lower_ascii(trim(raw));
  if (low == "true" || low == "1" || low == "yes" || low == "on") {
    out = true;
    return true;
  }
  if (low == "false" || low == "0" || low == "no" || low == "off") {
    out = false;
    return true;
  }
  return false;
}

bool parse_int_strict(std::string_view raw, int& out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  std::size_t idx = 0;
  if (s[0] == '+' || s[0] == '-') {
    idx = 1;
    if (idx == s.size()) return false;
  }
  for (; idx < s.size(); ++idx) {
    if (!std::isdigit(static_cast<unsigned char>(s[idx]))) return false;
  }
  try {
    std::size_t pos = 0;
    const int val = std::stoi(s, &pos);
    if (pos != s.size()) return false;
    out = val;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_double_strict(std::string_view raw, double& out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  try {
    std::size_t pos = 0;
    const double val = std::stod(s, &pos);
    if (pos != s.size() || !std::isfinite(val)) return false;
    out = val;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_format_strict(std::string_view raw, DfdDataFormat& out) {
  const std::string low = to_lower_ascii(trim(raw));
  if (low == "s101" || low == "s-101") {
    out = DfdDataFormat::S101;
    return true;
  }
  if (low == "s57" || low == "s-57") {
    out = DfdDataFormat::S57;
    return true;
  }
  return false;
}

bool is_valid_lat(double lat) {
  return std::isfinite(lat) && lat >= -90.0 && lat <= 90.0;
}

bool is_valid_lon(double lon) {
  return std::isfinite(lon) && lon >= -180.0 && lon <= 180.0;
}

void add_issue(DualFuelDisplayPickReport& report,
               DfdIssueSeverity sev,
               const std::string& code,
               const std::string& subject,
               const std::string& message) {
  report.issues.push_back(DfdValidationIssue{sev, code, subject, message});
  if (sev == DfdIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
}

} // namespace

const char* dfd_verdict_name(DfdVerdict v) {
  switch (v) {
    case DfdVerdict::Valid:
      return "Valid";
    case DfdVerdict::Warning:
      return "Warning";
    case DfdVerdict::Invalid:
      return "Invalid";
  }
  return "Invalid";
}

const char* dfd_format_name(DfdDataFormat f) {
  switch (f) {
    case DfdDataFormat::S101:
      return "S-101";
    case DfdDataFormat::S57:
      return "S-57";
  }
  return "S-101";
}

DfdScenario builtin_s164_dual_fuel_display_pick_scenario() {
  DfdScenario s;
  s.scenario_name = "IHO S-164 §9.4.1 & §9.5.1 Dual Fuel Display & Pick Suite";

  // §9.4.1: 1:45,000 pure S-101 (101AA00X0000.000), no older format notice or boundary required.
  {
    DfdDisplayCheck d;
    d.check_id = "DFD_45K_S101";
    d.display_scale_den = 45000;
    d.center_lat_deg = 60.9963;
    d.center_lon_deg = -32.4806;
    d.s101_portrayed = true;
    d.s57_portrayed = false;
    d.older_format_notice_shown = false;
    d.format_boundary_shown = false;
    d.s100_overlays_on_s101 = true;
    d.s100_overlays_on_s57 = false;
    d.active_overlays = "S-102,S-104,S-124";
    s.display_checks.push_back(std::move(d));
  }

  // §9.4.1: 1:22,000 S-101 / S-57 side-by-side display with permanent older-format notice,
  // format boundary line, and S-102/S-104/S-124 overlays applied strictly on the S-101 side.
  {
    DfdDisplayCheck d;
    d.check_id = "DFD_22K_SIDE";
    d.display_scale_den = 22000;
    d.center_lat_deg = 60.9963;
    d.center_lon_deg = -32.4806;
    d.s101_portrayed = true;
    d.s57_portrayed = true;
    d.older_format_notice_shown = true;
    d.format_boundary_shown = true;
    d.s100_overlays_on_s101 = true;
    d.s100_overlays_on_s57 = false;
    d.active_overlays = "S-102,S-104,S-124";
    s.display_checks.push_back(std::move(d));
  }

  // §9.5.1: 1:45,000 unified Dual Fuel Pick Report (60.9277, -32.4966) returning both S-57 & S-101.
  {
    DfdPickCheck p;
    p.check_id = "DFD_PICK_45K";
    p.display_scale_den = 45000;
    p.pick_lat_deg = 60.9277;
    p.pick_lon_deg = -32.4966;
    p.unified_display = true;
    p.expect_both_formats = true;
    p.entries.push_back(DfdPickEntry{
        DfdDataFormat::S57, "DRGARE", "GB5X01NW.000", true});
    p.entries.push_back(DfdPickEntry{
        DfdDataFormat::S101, "DredgedArea", "101AA00X01NW.000", true});
    s.pick_checks.push_back(std::move(p));
  }

  return s;
}

DualFuelDisplayPickReport evaluate_dual_fuel_display_pick(const DfdScenario& scenario) {
  DualFuelDisplayPickReport report;
  report.scenario_name = scenario.scenario_name.empty()
                             ? "Unnamed Dual Fuel Display & Pick Scenario"
                             : scenario.scenario_name;
  report.display_check_count = static_cast<int>(scenario.display_checks.size());
  report.pick_check_count = static_cast<int>(scenario.pick_checks.size());

  if (scenario.display_checks.empty() && scenario.pick_checks.empty()) {
    add_issue(report, DfdIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario contains neither display checks nor pick checks");
  }

  std::unordered_set<std::string> seen_ids;

  for (std::size_t i = 0; i < scenario.display_checks.size(); ++i) {
    const auto& d = scenario.display_checks[i];
    const std::string subj = d.check_id.empty() ? ("display#" + std::to_string(i + 1)) : d.check_id;
    bool config_ok = true;

    if (d.check_id.empty()) {
      add_issue(report, DfdIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Display check has empty check_id");
      config_ok = false;
    } else if (!seen_ids.insert(d.check_id).second) {
      add_issue(report, DfdIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + d.check_id + "'");
      config_ok = false;
    }
    if (d.display_scale_den <= 0) {
      add_issue(report, DfdIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "display_scale_den must be > 0");
      config_ok = false;
    }
    if (!is_valid_lat(d.center_lat_deg) || !is_valid_lon(d.center_lon_deg)) {
      add_issue(report, DfdIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Center coordinates out of range or non-finite");
      config_ok = false;
    }
    if (!config_ok) continue;

    bool invalid_hit = false;
    if (d.s57_portrayed && !d.older_format_notice_shown) {
      add_issue(report, DfdIssueSeverity::Invalid, "MissingOlderFormatNotice", subj,
                "S-57 older-format data portrayed without permanent user indication");
      invalid_hit = true;
    }
    if (d.s101_portrayed && d.s57_portrayed && !d.format_boundary_shown) {
      add_issue(report, DfdIssueSeverity::Invalid, "MissingDualFuelBoundary", subj,
                "Side-by-side S-101/S-57 display missing format boundary line");
      invalid_hit = true;
    }
    if (d.s100_overlays_on_s57) {
      add_issue(report, DfdIssueSeverity::Invalid, "S100OverlayOnS57Violation", subj,
                "S-102/S-104/S-124 overlay erroneously applied over pure S-57 area");
      invalid_hit = true;
    }

    if (d.s101_portrayed && d.s57_portrayed) {
      ++report.side_by_side_count;
      if (!invalid_hit && d.older_format_notice_shown) {
        add_issue(report, DfdIssueSeverity::Warning, "OlderFormatDataDisplayed", subj,
                  "Permanent older-format (S-57) indication active during side-by-side display at 1:" +
                      std::to_string(d.display_scale_den));
      }
      if (!invalid_hit && d.s100_overlays_on_s101 && !d.s100_overlays_on_s57) {
        add_issue(report, DfdIssueSeverity::Warning, "SideBySideOverlaysOnS101Only", subj,
                  "S-100 overlays (" + (d.active_overlays.empty() ? "S-102/S-104/S-124" : d.active_overlays) +
                      ") restricted to S-101 side; S-57 side remains unharmonised");
      }
    }
  }

  for (std::size_t i = 0; i < scenario.pick_checks.size(); ++i) {
    const auto& p = scenario.pick_checks[i];
    const std::string subj = p.check_id.empty() ? ("pick#" + std::to_string(i + 1)) : p.check_id;
    bool config_ok = true;

    if (p.check_id.empty()) {
      add_issue(report, DfdIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Pick check has empty check_id");
      config_ok = false;
    } else if (!seen_ids.insert(p.check_id).second) {
      add_issue(report, DfdIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate check_id '" + p.check_id + "'");
      config_ok = false;
    }
    if (p.display_scale_den <= 0) {
      add_issue(report, DfdIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "display_scale_den must be > 0");
      config_ok = false;
    }
    if (!is_valid_lat(p.pick_lat_deg) || !is_valid_lon(p.pick_lon_deg)) {
      add_issue(report, DfdIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Pick coordinates out of range or non-finite");
      config_ok = false;
    }

    bool invalid_hit = false;
    bool has_s57 = false;
    bool has_s101 = false;
    for (std::size_t j = 0; j < p.entries.size(); ++j) {
      const auto& e = p.entries[j];
      if (e.feature_class.empty()) {
        add_issue(report, DfdIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                  "Pick entry #" + std::to_string(j + 1) + " has empty feature_class");
        config_ok = false;
      }
      if (e.source_cell.empty()) {
        add_issue(report, DfdIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                  "Pick entry #" + std::to_string(j + 1) + " has empty source_cell");
        add_issue(report, DfdIssueSeverity::Invalid, "MissingSourceProvenance", subj,
                  "Pick entry #" + std::to_string(j + 1) + " missing source_cell attribution");
        invalid_hit = true;
      } else if (!e.provenance_shown) {
        add_issue(report, DfdIssueSeverity::Invalid, "MissingSourceProvenance", subj,
                  "Pick entry '" + e.feature_class + "' (" + e.source_cell +
                      ") lacks explicit format/cell provenance");
        invalid_hit = true;
      }
      if (e.format == DfdDataFormat::S57) has_s57 = true;
      if (e.format == DfdDataFormat::S101) has_s101 = true;
    }

    if (!config_ok) continue;

    if (!p.unified_display) {
      add_issue(report, DfdIssueSeverity::Invalid, "DualFuelPickNotUnified", subj,
                "S-57 and S-101 pick results were not presented in a unified Pick Report");
      invalid_hit = true;
    }
    if (p.expect_both_formats && (!has_s57 || !has_s101)) {
      add_issue(report, DfdIssueSeverity::Invalid, "MissingDualFuelSourceFormat", subj,
                std::string("Unified Pick Report missing expected source format (has_s57=") +
                    (has_s57 ? "true" : "false") + ", has_s101=" + (has_s101 ? "true" : "false") + ")");
      invalid_hit = true;
    }

    if (!invalid_hit && p.unified_display && has_s57 && has_s101) {
      ++report.unified_mixed_pick_count;
      add_issue(report, DfdIssueSeverity::Warning, "MixedFormatPickUnified", subj,
                "Unified Pick Report merges S-57 and S-101 features with full provenance");
    }
  }

  if (report.invalid_count > 0) {
    report.verdict = DfdVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = DfdVerdict::Warning;
  } else {
    report.verdict = DfdVerdict::Valid;
  }
  return report;
}

bool parse_dual_fuel_display_pick_ini(std::string_view text, DfdScenario& out, std::string& error) {
  out = DfdScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Display, Pick, PickEntry };
  Section sec = Section::None;

  std::istringstream iss{std::string(text)};
  std::string line;
  int line_no = 0;

  while (std::getline(iss, line)) {
    ++line_no;
    const std::string t = trim(line);
    if (t.empty() || t[0] == '#' || t[0] == ';') continue;

    if (t.front() == '[' && t.back() == ']') {
      const std::string name = to_lower_ascii(trim(std::string_view(t).substr(1, t.size() - 2)));
      if (name == "scenario") {
        sec = Section::Scenario;
      } else if (name == "display") {
        sec = Section::Display;
        out.display_checks.emplace_back();
      } else if (name == "pick") {
        sec = Section::Pick;
        out.pick_checks.emplace_back();
      } else if (name == "pick_entry") {
        if (out.pick_checks.empty()) {
          error = "Line " + std::to_string(line_no) + ": orphan [pick_entry] before any [pick]";
          return false;
        }
        sec = Section::PickEntry;
        out.pick_checks.back().entries.emplace_back();
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown section '[" + name + "]'";
        return false;
      }
      continue;
    }

    const std::size_t eq = t.find('=');
    if (eq == std::string::npos) {
      error = "Line " + std::to_string(line_no) + ": expected key=value";
      return false;
    }
    const std::string key = to_lower_ascii(trim(std::string_view(t).substr(0, eq)));
    const std::string val = trim(std::string_view(t).substr(eq + 1));

    if (sec == Section::Scenario) {
      if (key == "name" || key == "scenario_name") {
        out.scenario_name = val;
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Display) {
      auto& d = out.display_checks.back();
      if (key == "check_id") {
        d.check_id = val;
      } else if (key == "display_scale_den") {
        if (!parse_int_strict(val, d.display_scale_den)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for display_scale_den";
          return false;
        }
      } else if (key == "center_lat_deg") {
        if (!parse_double_strict(val, d.center_lat_deg)) {
          error = "Line " + std::to_string(line_no) + ": invalid float for center_lat_deg";
          return false;
        }
      } else if (key == "center_lon_deg") {
        if (!parse_double_strict(val, d.center_lon_deg)) {
          error = "Line " + std::to_string(line_no) + ": invalid float for center_lon_deg";
          return false;
        }
      } else if (key == "s101_portrayed") {
        if (!parse_bool_strict(val, d.s101_portrayed)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for s101_portrayed";
          return false;
        }
      } else if (key == "s57_portrayed") {
        if (!parse_bool_strict(val, d.s57_portrayed)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for s57_portrayed";
          return false;
        }
      } else if (key == "older_format_notice_shown") {
        if (!parse_bool_strict(val, d.older_format_notice_shown)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for older_format_notice_shown";
          return false;
        }
      } else if (key == "format_boundary_shown") {
        if (!parse_bool_strict(val, d.format_boundary_shown)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for format_boundary_shown";
          return false;
        }
      } else if (key == "s100_overlays_on_s101") {
        if (!parse_bool_strict(val, d.s100_overlays_on_s101)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for s100_overlays_on_s101";
          return false;
        }
      } else if (key == "s100_overlays_on_s57") {
        if (!parse_bool_strict(val, d.s100_overlays_on_s57)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for s100_overlays_on_s57";
          return false;
        }
      } else if (key == "active_overlays") {
        d.active_overlays = val;
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [display] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Pick) {
      auto& p = out.pick_checks.back();
      if (key == "check_id") {
        p.check_id = val;
      } else if (key == "display_scale_den") {
        if (!parse_int_strict(val, p.display_scale_den)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for display_scale_den";
          return false;
        }
      } else if (key == "pick_lat_deg") {
        if (!parse_double_strict(val, p.pick_lat_deg)) {
          error = "Line " + std::to_string(line_no) + ": invalid float for pick_lat_deg";
          return false;
        }
      } else if (key == "pick_lon_deg") {
        if (!parse_double_strict(val, p.pick_lon_deg)) {
          error = "Line " + std::to_string(line_no) + ": invalid float for pick_lon_deg";
          return false;
        }
      } else if (key == "unified_display") {
        if (!parse_bool_strict(val, p.unified_display)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for unified_display";
          return false;
        }
      } else if (key == "expect_both_formats") {
        if (!parse_bool_strict(val, p.expect_both_formats)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for expect_both_formats";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [pick] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::PickEntry) {
      auto& e = out.pick_checks.back().entries.back();
      if (key == "format") {
        if (!parse_format_strict(val, e.format)) {
          error = "Line " + std::to_string(line_no) + ": invalid format '" + val + "'";
          return false;
        }
      } else if (key == "feature_class") {
        e.feature_class = val;
      } else if (key == "source_cell") {
        e.source_cell = val;
      } else if (key == "provenance_shown") {
        if (!parse_bool_strict(val, e.provenance_shown)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for provenance_shown";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [pick_entry] key '" + key + "'";
        return false;
      }
    } else {
      error = "Line " + std::to_string(line_no) + ": key '" + key + "' outside any section";
      return false;
    }
  }

  return true;
}

bool load_dual_fuel_display_pick_file(const std::string& path, DfdScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    error = "Failed to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_dual_fuel_display_pick_ini(oss.str(), out, error);
}

std::string format_dual_fuel_display_pick_summary(const DualFuelDisplayPickReport& report) {
  std::ostringstream oss;
  oss << "S-164 Dual Fuel Display & Pick Report\n";
  oss << "Scenario: " << report.scenario_name << "\n";
  oss << "Verdict: " << dfd_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Checks: display=" << report.display_check_count
      << ", pick=" << report.pick_check_count
      << " | SideBySide=" << report.side_by_side_count
      << " | UnifiedMixedPick=" << report.unified_mixed_pick_count << "\n";
  if (!report.issues.empty()) {
    oss << "Issues:\n";
    for (const auto& issue : report.issues) {
      oss << "  [" << (issue.severity == DfdIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
          << issue.code << " (" << issue.subject << "): " << issue.message << "\n";
    }
  }
  return oss.str();
}

} // namespace s100
