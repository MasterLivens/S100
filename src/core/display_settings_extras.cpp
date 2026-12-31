#include "s100/display_settings_extras.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <unordered_set>

namespace s100 {
namespace {

std::string trim_copy(std::string_view sv) {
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

std::string to_lower_copy(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (char c : sv) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

bool is_valid_iso639_2t(std::string_view code) {
  if (code.size() != 3) {
    return false;
  }
  for (char c : code) {
    if (c < 'a' || c > 'z') {
      return false;
    }
  }
  return true;
}

bool parse_bool(std::string_view val, bool& out) {
  const std::string low = to_lower_copy(trim_copy(val));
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

bool parse_int(std::string_view val, int& out) {
  const std::string s = trim_copy(val);
  if (s.empty()) {
    return false;
  }
  try {
    std::size_t pos = 0;
    const int parsed = std::stoi(s, &pos, 10);
    if (pos != s.size()) {
      return false;
    }
    out = parsed;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_double(std::string_view val, double& out) {
  const std::string s = trim_copy(val);
  if (s.empty()) {
    return false;
  }
  try {
    std::size_t pos = 0;
    const double parsed = std::stod(s, &pos);
    if (pos != s.size() || !std::isfinite(parsed)) {
      return false;
    }
    out = parsed;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_palette(std::string_view val, DsePalette& out) {
  const std::string low = to_lower_copy(trim_copy(val));
  if (low == "day") {
    out = DsePalette::Day;
    return true;
  }
  if (low == "dusk") {
    out = DsePalette::Dusk;
    return true;
  }
  if (low == "night") {
    out = DsePalette::Night;
    return true;
  }
  return false;
}

void add_issue(DisplaySettingsExtrasReport& report, DseIssueSeverity sev,
               const std::string& code, const std::string& subject,
               const std::string& message) {
  report.issues.push_back(DseValidationIssue{sev, code, subject, message});
  if (sev == DseIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
}

}  // namespace

const char* dse_verdict_name(DseVerdict v) {
  switch (v) {
    case DseVerdict::Valid:
      return "Valid";
    case DseVerdict::Warning:
      return "Warning";
    case DseVerdict::Invalid:
      return "Invalid";
  }
  return "Unknown";
}

const char* dse_palette_name(DsePalette p) {
  switch (p) {
    case DsePalette::Day:
      return "Day";
    case DsePalette::Dusk:
      return "Dusk";
    case DsePalette::Night:
      return "Night";
  }
  return "Unknown";
}

DseScenario builtin_s164_display_settings_extras_scenario() {
  DseScenario sc;
  sc.scenario_name = "S-164 §3.4.5-§3.4.10 Display Settings Reference";

  // §3.4.5 ColourPalettes1-3
  sc.palette_checks.push_back(DsePaletteCheck{"PAL-DAY", DsePalette::Day, DsePalette::Day, 230.0});
  sc.palette_checks.push_back(DsePaletteCheck{"PAL-DUSK", DsePalette::Dusk, DsePalette::Dusk, 52.0});
  sc.palette_checks.push_back(DsePaletteCheck{"PAL-NIGHT", DsePalette::Night, DsePalette::Night, 26.0});

  // §3.4.6 AdditionalInformation1-3
  sc.info_checks.push_back(DseAdditionalInfoCheck{
      "INFO-DEF", "LightAllAround", true, true, false, false, false, false});
  sc.info_checks.push_back(DseAdditionalInfoCheck{
      "INFO-HL", "AnchorBerth", true, false, true, false, true, false});
  sc.info_checks.push_back(DseAdditionalInfoCheck{
      "DOC-HL", "HarbourAreaAdministrative", false, true, false, true, false, true});

  // §3.4.7 ScaleMinimum
  sc.scale_min_checks.push_back(DseScaleMinCheck{
      "SCAMIN-ON", "BuoyLateral", 100000, 50000, true, false});
  sc.scale_min_checks.push_back(DseScaleMinCheck{
      "SCAMIN-OFF", "BuoyLateral", 100000, 50000, false, true});

  // §3.4.8 FullLightLines
  sc.light_line_checks.push_back(DseFullLightLinesCheck{
      "FLL-ON", "LightSectored", true, true});
  sc.light_line_checks.push_back(DseFullLightLinesCheck{
      "FLL-OFF", "LightSectored", false, false});

  // §3.4.9 OtherLanguages & §3.4.10 LanguagePacks
  sc.language_checks.push_back(DseLanguageCheck{
      "LANG-FRA", "LighthouseNorth", "fra", true, true, "fra", "Phare du Nord"});
  sc.language_checks.push_back(DseLanguageCheck{
      "LANG-FB", "ChannelEntryNote", "deu", true, false, "eng", "Channel Entry Caution"});

  return sc;
}

DisplaySettingsExtrasReport evaluate_display_settings_extras(const DseScenario& scenario) {
  DisplaySettingsExtrasReport report;
  report.scenario_name = scenario.scenario_name;
  report.palette_check_count = static_cast<int>(scenario.palette_checks.size());
  report.info_check_count = static_cast<int>(scenario.info_checks.size());
  report.scale_min_check_count = static_cast<int>(scenario.scale_min_checks.size());
  report.light_line_check_count = static_cast<int>(scenario.light_line_checks.size());
  report.language_check_count = static_cast<int>(scenario.language_checks.size());

  const bool all_empty = scenario.palette_checks.empty() && scenario.info_checks.empty() &&
                         scenario.scale_min_checks.empty() && scenario.light_line_checks.empty() &&
                         scenario.language_checks.empty();
  if (all_empty) {
    add_issue(report, DseIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario must contain at least one display settings check.");
  }

  std::unordered_set<std::string> seen_ids;
  auto register_id = [&](const std::string& id, const char* kind) -> bool {
    if (id.empty()) {
      add_issue(report, DseIssueSeverity::Invalid, "InvalidScenarioConfig", kind,
                std::string("Empty check_id in ") + kind + " check.");
      return false;
    }
    if (!seen_ids.insert(id).second) {
      add_issue(report, DseIssueSeverity::Invalid, "InvalidScenarioConfig", id,
                "Duplicate check_id '" + id + "'.");
      return false;
    }
    return true;
  };

  // §3.4.5 Palette checks
  bool has_day = false;
  bool has_dusk = false;
  bool has_night = false;
  double day_luma = 0.0;
  double dusk_luma = 0.0;
  double night_luma = 0.0;
  std::string dusk_id;
  std::string night_id;

  for (const auto& pc : scenario.palette_checks) {
    const std::string subj = pc.check_id.empty() ? "palette" : pc.check_id;
    register_id(pc.check_id, "palette");

    const bool valid_luma = std::isfinite(pc.measured_luma) &&
                            pc.measured_luma >= 0.0 && pc.measured_luma <= 255.0;
    if (!valid_luma) {
      add_issue(report, DseIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "measured_luma must be finite and within [0, 255].");
      continue;
    }

    if (pc.active_palette != pc.requested_palette) {
      add_issue(report, DseIssueSeverity::Invalid, "PaletteComplianceViolation", subj,
                std::string("Active palette ") + dse_palette_name(pc.active_palette) +
                    " does not match requested " + dse_palette_name(pc.requested_palette) + ".");
    }

    if (pc.requested_palette == DsePalette::Night && pc.measured_luma >= 60.0) {
      add_issue(report, DseIssueSeverity::Invalid, "PaletteComplianceViolation", subj,
                "Night palette measured_luma must be < 60.0.");
    }

    if (pc.active_palette == pc.requested_palette) {
      if (pc.requested_palette == DsePalette::Day) {
        if (!has_day || pc.measured_luma < day_luma) {
          day_luma = pc.measured_luma;
        }
        has_day = true;
      } else if (pc.requested_palette == DsePalette::Dusk) {
        if (!has_dusk || pc.measured_luma > dusk_luma) {
          dusk_luma = pc.measured_luma;
          dusk_id = subj;
        }
        has_dusk = true;
      } else if (pc.requested_palette == DsePalette::Night) {
        if (!has_night || pc.measured_luma > night_luma) {
          night_luma = pc.measured_luma;
          night_id = subj;
        }
        has_night = true;
      }
    }
  }

  if (has_day && has_dusk && dusk_luma >= day_luma - 20.0) {
    add_issue(report, DseIssueSeverity::Invalid, "PaletteComplianceViolation", dusk_id,
              "Dusk palette luma must be at least 20.0 lower than Day palette luma.");
  }
  if (has_dusk && has_night && night_luma >= dusk_luma) {
    add_issue(report, DseIssueSeverity::Invalid, "PaletteComplianceViolation", night_id,
              "Night palette luma must be strictly lower than Dusk palette luma.");
  }
  if (has_day && !has_dusk && has_night && night_luma >= day_luma - 20.0) {
    add_issue(report, DseIssueSeverity::Invalid, "PaletteComplianceViolation", night_id,
              "Night palette luma must be at least 20.0 lower than Day palette luma.");
  }

  // §3.4.6 Additional Information checks
  for (const auto& ic : scenario.info_checks) {
    const std::string subj = ic.check_id.empty() ? "info" : ic.check_id;
    register_id(ic.check_id, "info");
    if (ic.feature_name.empty()) {
      add_issue(report, DseIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "feature_name must be non-empty.");
      continue;
    }
    const bool expected_info = ic.has_info && ic.highlight_info_on;
    const bool expected_doc = ic.has_document && ic.highlight_document_on;
    if (ic.observed_info_symbol != expected_info ||
        ic.observed_document_symbol != expected_doc) {
      add_issue(report, DseIssueSeverity::Invalid, "AdditionalInfoHighlightViolation", subj,
                "Observed additional info/document highlight symbols do not match toggle state for " +
                    ic.feature_name + ".");
    }
  }

  // §3.4.7 ScaleMinimum checks
  for (const auto& sm : scenario.scale_min_checks) {
    const std::string subj = sm.check_id.empty() ? "scale_min" : sm.check_id;
    register_id(sm.check_id, "scale_min");
    if (sm.feature_name.empty()) {
      add_issue(report, DseIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "feature_name must be non-empty.");
      continue;
    }
    if (sm.display_scale_den <= 0 || sm.scale_minimum_den <= 0) {
      add_issue(report, DseIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "display_scale_den and scale_minimum_den must be > 0.");
      continue;
    }
    const bool expected_visible = !sm.scale_min_enabled ||
                                  (sm.display_scale_den <= sm.scale_minimum_den);
    if (sm.observed_visible != expected_visible) {
      add_issue(report, DseIssueSeverity::Invalid, "ScaleMinimumVisibilityViolation", subj,
                "Observed SCAMIN visibility mismatch for " + sm.feature_name + ".");
    }
    if (!sm.scale_min_enabled) {
      ++report.scale_min_disabled_count;
      add_issue(report, DseIssueSeverity::Warning, "ScaleMinimumDisabled", subj,
                "Scale min context parameter disabled; SCAMIN-suppressed feature " +
                    sm.feature_name + " restored.");
    }
  }

  // §3.4.8 FullLightLines checks
  for (const auto& ll : scenario.light_line_checks) {
    const std::string subj = ll.check_id.empty() ? "light_line" : ll.check_id;
    register_id(ll.check_id, "light_line");
    if (ll.feature_name.empty()) {
      add_issue(report, DseIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "feature_name must be non-empty.");
      continue;
    }
    if (ll.observed_full_length != ll.full_light_lines_on) {
      add_issue(report, DseIssueSeverity::Invalid, "FullLightLinesMismatch", subj,
                "Observed full light sector line length does not match Full light lines setting for " +
                    ll.feature_name + ".");
    }
    if (ll.full_light_lines_on) {
      add_issue(report, DseIssueSeverity::Warning, "FullLightLinesActive", subj,
                "Full light lines enabled for " + ll.feature_name + ".");
    }
  }

  // §3.4.9 / §3.4.10 Language & LanguagePacks checks
  for (const auto& lc : scenario.language_checks) {
    const std::string subj = lc.check_id.empty() ? "language" : lc.check_id;
    register_id(lc.check_id, "language");
    if (lc.subject_name.empty()) {
      add_issue(report, DseIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "subject_name must be non-empty.");
      continue;
    }
    if (!is_valid_iso639_2t(lc.requested_lang) || !is_valid_iso639_2t(lc.observed_lang)) {
      add_issue(report, DseIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "requested_lang and observed_lang must be valid 3-letter lowercase ISO 639-2/T codes.");
      continue;
    }
    if (lc.observed_text.empty()) {
      add_issue(report, DseIssueSeverity::Invalid, "LanguageRenderingViolation", subj,
                "observed_text must be non-empty for " + lc.subject_name + ".");
      continue;
    }
    if (lc.language_pack_installed && lc.translation_available) {
      if (lc.observed_lang != lc.requested_lang) {
        add_issue(report, DseIssueSeverity::Invalid, "LanguageRenderingViolation", subj,
                  "Expected observed_lang '" + lc.requested_lang + "' but got '" +
                      lc.observed_lang + "' for " + lc.subject_name + ".");
      }
    } else {
      if (lc.observed_lang != "eng") {
        add_issue(report, DseIssueSeverity::Invalid, "LanguageRenderingViolation", subj,
                  "Missing language pack or translation must fall back to 'eng', got '" +
                      lc.observed_lang + "' for " + lc.subject_name + ".");
      } else {
        ++report.language_fallback_count;
        add_issue(report, DseIssueSeverity::Warning, "LanguageFallbackToEnglish", subj,
                  "Requested language '" + lc.requested_lang + "' unavailable for " +
                      lc.subject_name + "; fell back safely to 'eng'.");
      }
    }
  }

  if (report.invalid_count > 0) {
    report.verdict = DseVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = DseVerdict::Warning;
  } else {
    report.verdict = DseVerdict::Valid;
  }
  return report;
}

bool parse_display_settings_extras_ini(std::string_view text, DseScenario& out, std::string& error) {
  out = DseScenario{};
  error.clear();

  // Strip UTF-8 BOM if present.
  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Palette, Info, ScaleMin, LightLine, Language };
  Section current = Section::None;

  std::istringstream iss{std::string(text)};
  std::string raw_line;
  int line_no = 0;

  while (std::getline(iss, raw_line)) {
    ++line_no;
    std::string line = trim_copy(raw_line);
    if (line.empty() || line[0] == '#' || line[0] == ';') {
      continue;
    }
    if (line.front() == '[' && line.back() == ']') {
      const std::string sec = to_lower_copy(trim_copy(std::string_view(line).substr(1, line.size() - 2)));
      if (sec == "scenario") {
        current = Section::Scenario;
      } else if (sec == "palette") {
        current = Section::Palette;
        out.palette_checks.emplace_back();
      } else if (sec == "info") {
        current = Section::Info;
        out.info_checks.emplace_back();
      } else if (sec == "scale_min") {
        current = Section::ScaleMin;
        out.scale_min_checks.emplace_back();
      } else if (sec == "light_line") {
        current = Section::LightLine;
        out.light_line_checks.emplace_back();
      } else if (sec == "language") {
        current = Section::Language;
        out.language_checks.emplace_back();
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown section [" + sec + "]";
        return false;
      }
      continue;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos) {
      error = "Line " + std::to_string(line_no) + ": expected key=value";
      return false;
    }
    const std::string key = to_lower_copy(trim_copy(std::string_view(line).substr(0, eq)));
    const std::string val = trim_copy(std::string_view(line).substr(eq + 1));

    if (current == Section::None) {
      error = "Line " + std::to_string(line_no) + ": key outside section";
      return false;
    }

    if (current == Section::Scenario) {
      if (key == "name" || key == "scenario_name") {
        out.scenario_name = val;
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown scenario key '" + key + "'";
        return false;
      }
    } else if (current == Section::Palette) {
      auto& pc = out.palette_checks.back();
      if (key == "check_id" || key == "id") {
        pc.check_id = val;
      } else if (key == "requested_palette") {
        if (!parse_palette(val, pc.requested_palette)) {
          error = "Line " + std::to_string(line_no) + ": invalid requested_palette '" + val + "'";
          return false;
        }
      } else if (key == "active_palette") {
        if (!parse_palette(val, pc.active_palette)) {
          error = "Line " + std::to_string(line_no) + ": invalid active_palette '" + val + "'";
          return false;
        }
      } else if (key == "measured_luma") {
        if (!parse_double(val, pc.measured_luma)) {
          error = "Line " + std::to_string(line_no) + ": invalid measured_luma '" + val + "'";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown palette key '" + key + "'";
        return false;
      }
    } else if (current == Section::Info) {
      auto& ic = out.info_checks.back();
      if (key == "check_id" || key == "id") {
        ic.check_id = val;
      } else if (key == "feature_name") {
        ic.feature_name = val;
      } else if (key == "has_info") {
        if (!parse_bool(val, ic.has_info)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for has_info";
          return false;
        }
      } else if (key == "has_document") {
        if (!parse_bool(val, ic.has_document)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for has_document";
          return false;
        }
      } else if (key == "highlight_info_on") {
        if (!parse_bool(val, ic.highlight_info_on)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for highlight_info_on";
          return false;
        }
      } else if (key == "highlight_document_on") {
        if (!parse_bool(val, ic.highlight_document_on)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for highlight_document_on";
          return false;
        }
      } else if (key == "observed_info_symbol") {
        if (!parse_bool(val, ic.observed_info_symbol)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for observed_info_symbol";
          return false;
        }
      } else if (key == "observed_document_symbol") {
        if (!parse_bool(val, ic.observed_document_symbol)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for observed_document_symbol";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown info key '" + key + "'";
        return false;
      }
    } else if (current == Section::ScaleMin) {
      auto& sm = out.scale_min_checks.back();
      if (key == "check_id" || key == "id") {
        sm.check_id = val;
      } else if (key == "feature_name") {
        sm.feature_name = val;
      } else if (key == "display_scale_den") {
        if (!parse_int(val, sm.display_scale_den)) {
          error = "Line " + std::to_string(line_no) + ": invalid int for display_scale_den";
          return false;
        }
      } else if (key == "scale_minimum_den") {
        if (!parse_int(val, sm.scale_minimum_den)) {
          error = "Line " + std::to_string(line_no) + ": invalid int for scale_minimum_den";
          return false;
        }
      } else if (key == "scale_min_enabled") {
        if (!parse_bool(val, sm.scale_min_enabled)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for scale_min_enabled";
          return false;
        }
      } else if (key == "observed_visible") {
        if (!parse_bool(val, sm.observed_visible)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for observed_visible";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown scale_min key '" + key + "'";
        return false;
      }
    } else if (current == Section::LightLine) {
      auto& ll = out.light_line_checks.back();
      if (key == "check_id" || key == "id") {
        ll.check_id = val;
      } else if (key == "feature_name") {
        ll.feature_name = val;
      } else if (key == "full_light_lines_on") {
        if (!parse_bool(val, ll.full_light_lines_on)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for full_light_lines_on";
          return false;
        }
      } else if (key == "observed_full_length") {
        if (!parse_bool(val, ll.observed_full_length)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for observed_full_length";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown light_line key '" + key + "'";
        return false;
      }
    } else if (current == Section::Language) {
      auto& lc = out.language_checks.back();
      if (key == "check_id" || key == "id") {
        lc.check_id = val;
      } else if (key == "subject_name") {
        lc.subject_name = val;
      } else if (key == "requested_lang") {
        lc.requested_lang = val;
      } else if (key == "language_pack_installed") {
        if (!parse_bool(val, lc.language_pack_installed)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for language_pack_installed";
          return false;
        }
      } else if (key == "translation_available") {
        if (!parse_bool(val, lc.translation_available)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for translation_available";
          return false;
        }
      } else if (key == "observed_lang") {
        lc.observed_lang = val;
      } else if (key == "observed_text") {
        lc.observed_text = val;
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown language key '" + key + "'";
        return false;
      }
    }
  }

  return true;
}

bool load_display_settings_extras_file(const std::string& path, DseScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Failed to open display settings extras file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_display_settings_extras_ini(oss.str(), out, error);
}

std::string format_display_settings_extras_summary(const DisplaySettingsExtrasReport& report) {
  std::ostringstream oss;
  oss << "Display Settings Extras (IHO S-164 §3.4.5-§3.4.10)\n";
  oss << "Scenario: " << (report.scenario_name.empty() ? "(unnamed)" : report.scenario_name) << "\n";
  oss << "Verdict: " << dse_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Checks: palette=" << report.palette_check_count
      << " info=" << report.info_check_count
      << " scale_min=" << report.scale_min_check_count
      << " light_line=" << report.light_line_check_count
      << " language=" << report.language_check_count << "\n";
  oss << "Counters: scale_min_disabled=" << report.scale_min_disabled_count
      << " language_fallback=" << report.language_fallback_count << "\n";
  for (const auto& iss : report.issues) {
    oss << "  [" << (iss.severity == DseIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
        << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
  }
  return oss.str();
}

}  // namespace s100
