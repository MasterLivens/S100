#include "s100/display_priorities.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <numeric>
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

bool parse_geometry_strict(std::string_view raw, DprGeometryKind& out) {
  const std::string low = to_lower_ascii(trim(raw));
  if (low == "surface" || low == "area") {
    out = DprGeometryKind::Surface;
    return true;
  }
  if (low == "curve" || low == "line") {
    out = DprGeometryKind::Curve;
    return true;
  }
  if (low == "point") {
    out = DprGeometryKind::Point;
    return true;
  }
  return false;
}

bool parse_category_strict(std::string_view raw, DprDisplayCategory& out) {
  const std::string low = to_lower_ascii(trim(raw));
  if (low == "basedisplay" || low == "base") {
    out = DprDisplayCategory::BaseDisplay;
    return true;
  }
  if (low == "standard" || low == "std") {
    out = DprDisplayCategory::Standard;
    return true;
  }
  if (low == "other") {
    out = DprDisplayCategory::Other;
    return true;
  }
  return false;
}

bool parse_alternative_strict(std::string_view raw, DprAlternative& out) {
  const std::string low = to_lower_ascii(trim(raw));
  if (low == "alternative1" || low == "alt1" || low == "1") {
    out = DprAlternative::Alternative1;
    return true;
  }
  if (low == "alternative2" || low == "alt2" || low == "2") {
    out = DprAlternative::Alternative2;
    return true;
  }
  return false;
}

bool is_valid_boundary_kind(const std::string& kind) {
  return kind == "UnofficialData" || kind == "ScaleBoundary" || kind == "OverscalePattern";
}

void add_issue(DisplayPrioritiesReport& report,
               DprIssueSeverity sev,
               const std::string& code,
               const std::string& subject,
               const std::string& message) {
  report.issues.push_back(DprValidationIssue{sev, code, subject, message});
  if (sev == DprIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
}

} // namespace

const char* dpr_verdict_name(DprVerdict v) {
  switch (v) {
    case DprVerdict::Valid:
      return "Valid";
    case DprVerdict::Warning:
      return "Warning";
    case DprVerdict::Invalid:
      return "Invalid";
  }
  return "Invalid";
}

const char* dpr_geometry_name(DprGeometryKind g) {
  switch (g) {
    case DprGeometryKind::Surface:
      return "Surface";
    case DprGeometryKind::Curve:
      return "Curve";
    case DprGeometryKind::Point:
      return "Point";
  }
  return "Surface";
}

const char* dpr_category_name(DprDisplayCategory c) {
  switch (c) {
    case DprDisplayCategory::BaseDisplay:
      return "BaseDisplay";
    case DprDisplayCategory::Standard:
      return "Standard";
    case DprDisplayCategory::Other:
      return "Other";
  }
  return "Standard";
}

const char* dpr_alternative_name(DprAlternative a) {
  switch (a) {
    case DprAlternative::Alternative1:
      return "Alternative1";
    case DprAlternative::Alternative2:
      return "Alternative2";
  }
  return "Alternative1";
}

DprScenario builtin_s164_display_priorities_scenario() {
  DprScenario s;
  s.scenario_name = "IHO S-164 §3.6 & §3.8 Display Priorities & Boundary Suite";
  s.dataset_id = "101AA002J5X0001.000";

  // §3.6.1 / §3.8.1 / §3.8.6 / §3.8.7: priority 3 -> 5 (Surface, Curve, Point tie-break) -> 8 (unknown QUESMRK1)
  {
    DprDrawItem d;
    d.item_id = "DRW_DEPTH_P3";
    d.feature_name = "DepthArea";
    d.drawing_priority = 3;
    d.geometry = DprGeometryKind::Surface;
    d.is_area_border = false;
    s.draw_sequence.push_back(std::move(d));
  }
  {
    DprDrawItem d;
    d.item_id = "DRW_RESTR_P5_S";
    d.feature_name = "RestrictedAreaNavigational";
    d.drawing_priority = 5;
    d.geometry = DprGeometryKind::Surface;
    d.is_area_border = true;
    d.symbolized_boundaries_on = true;
    d.symbolized_border_drawn = true;
    s.draw_sequence.push_back(std::move(d));
  }
  {
    DprDrawItem d;
    d.item_id = "DRW_CABLE_P5_C";
    d.feature_name = "CableSubmarine";
    d.drawing_priority = 5;
    d.geometry = DprGeometryKind::Curve;
    s.draw_sequence.push_back(std::move(d));
  }
  {
    DprDrawItem d;
    d.item_id = "DRW_BUOY_P5_P";
    d.feature_name = "BuoyCardinal";
    d.drawing_priority = 5;
    d.geometry = DprGeometryKind::Point;
    s.draw_sequence.push_back(std::move(d));
  }
  {
    DprDrawItem d;
    d.item_id = "DRW_UNK_P8_P";
    d.feature_name = "UnknownChartObject";
    d.drawing_priority = 8;
    d.geometry = DprGeometryKind::Point;
    d.is_unknown_symbol = true;
    d.unknown_symbol_shown = true;
    s.draw_sequence.push_back(std::move(d));
  }

  // §3.8.3: Shared edge line suppression
  {
    DprLineSuppressionCheck lc;
    lc.check_id = "LINE_SUPP_383";
    lc.edge_id = "SHARED_EDGE_01";
    lc.expected_suppressed = true;
    lc.observed_suppressed = true;
    s.line_checks.push_back(std::move(lc));
  }

  // §3.8.5: BaseDisplay / Standard / Other text filtering & Alternative2 masked text
  {
    DprTextDisplayCheck tc;
    tc.check_id = "TXT_BASE_ONLY";
    tc.label = "BaseBridgeClearance";
    tc.active_category = DprDisplayCategory::BaseDisplay;
    tc.item_min_category = DprDisplayCategory::Standard;
    tc.text_display_on = true;
    tc.observed_visible = false;
    s.text_checks.push_back(std::move(tc));
  }
  {
    DprTextDisplayCheck tc;
    tc.check_id = "TXT_MASKED_ALT2";
    tc.label = "MaskedCableName";
    tc.active_category = DprDisplayCategory::Other;
    tc.item_min_category = DprDisplayCategory::Other;
    tc.text_display_on = true;
    tc.observed_visible = true;
    tc.is_masked_feature = true;
    tc.masked_text_alt = DprAlternative::Alternative2;
    tc.drawn_on_masked_region = false;
    s.text_checks.push_back(std::move(tc));
  }

  // §3.8.8: UnofficialData (Alt2), ScaleBoundary (Alt1), OverscalePattern
  {
    DprBoundaryCheck bc;
    bc.check_id = "BND_UNOFF_ALT2";
    bc.boundary_kind = "UnofficialData";
    bc.chart_scale_boundaries_on = true;
    bc.presentation_alt = DprAlternative::Alternative2;
    bc.observed_displayed = true;
    s.boundary_checks.push_back(std::move(bc));
  }
  {
    DprBoundaryCheck bc;
    bc.check_id = "BND_SCALE_ALT1";
    bc.boundary_kind = "ScaleBoundary";
    bc.chart_scale_boundaries_on = true;
    bc.presentation_alt = DprAlternative::Alternative1;
    bc.observed_displayed = true;
    s.boundary_checks.push_back(std::move(bc));
  }
  {
    DprBoundaryCheck bc;
    bc.check_id = "BND_OVERSCALE";
    bc.boundary_kind = "OverscalePattern";
    bc.chart_scale_boundaries_on = true;
    bc.presentation_alt = DprAlternative::Alternative1;
    bc.observed_displayed = true;
    s.boundary_checks.push_back(std::move(bc));
  }

  return s;
}

DisplayPrioritiesReport evaluate_display_priorities(const DprScenario& scenario) {
  DisplayPrioritiesReport report;
  report.scenario_name = scenario.scenario_name.empty()
                             ? "Unnamed Display Priorities Scenario"
                             : scenario.scenario_name;
  report.dataset_id = scenario.dataset_id.empty() ? "101AA002J5X0001.000" : scenario.dataset_id;
  report.draw_item_count = static_cast<int>(scenario.draw_sequence.size());
  report.line_check_count = static_cast<int>(scenario.line_checks.size());
  report.text_check_count = static_cast<int>(scenario.text_checks.size());
  report.boundary_check_count = static_cast<int>(scenario.boundary_checks.size());

  if (scenario.draw_sequence.empty() && scenario.line_checks.empty() &&
      scenario.text_checks.empty() && scenario.boundary_checks.empty()) {
    add_issue(report, DprIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario contains no draw, line, text, or boundary checks");
  }

  std::unordered_set<std::string> seen_ids;
  std::vector<const DprDrawItem*> valid_draw_items;
  valid_draw_items.reserve(scenario.draw_sequence.size());

  for (std::size_t i = 0; i < scenario.draw_sequence.size(); ++i) {
    const auto& item = scenario.draw_sequence[i];
    const std::string subj = item.item_id.empty() ? ("draw#" + std::to_string(i + 1)) : item.item_id;
    bool ok = true;

    if (item.item_id.empty()) {
      add_issue(report, DprIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Draw item has empty item_id");
      ok = false;
    } else if (!seen_ids.insert(item.item_id).second) {
      add_issue(report, DprIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate ID '" + item.item_id + "'");
      ok = false;
    }
    if (item.feature_name.empty()) {
      add_issue(report, DprIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Draw item has empty feature_name");
      ok = false;
    }
    if (item.drawing_priority < 0 || item.drawing_priority > 9) {
      add_issue(report, DprIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "drawing_priority " + std::to_string(item.drawing_priority) + " out of [0, 9]");
      ok = false;
    }
    if (!ok) continue;

    valid_draw_items.push_back(&item);

    if (item.is_area_border && item.symbolized_boundaries_on && !item.symbolized_border_drawn) {
      add_issue(report, DprIssueSeverity::Invalid, "AreaBorderStyleViolation", subj,
                "Symbolized area border enabled for '" + item.feature_name + "' but not drawn");
    }
    if (item.is_unknown_symbol) {
      if (!item.unknown_symbol_shown) {
        add_issue(report, DprIssueSeverity::Invalid, "MissingUnknownSymbolFallback", subj,
                  "Unknown feature '" + item.feature_name + "' missing QUESMRK1 fallback symbol");
      } else {
        ++report.unknown_fallback_count;
        add_issue(report, DprIssueSeverity::Warning, "UnknownSymbolFallbackDisplayed", subj,
                  "Unknown feature '" + item.feature_name + "' portrayed with QUESMRK1 fallback");
      }
    }
  }

  // Deterministic canonical draw order (priority ASC, Surface < Curve < Point, stable by input index)
  std::vector<std::size_t> order(valid_draw_items.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
    const auto* ia = valid_draw_items[a];
    const auto* ib = valid_draw_items[b];
    if (ia->drawing_priority != ib->drawing_priority) {
      return ia->drawing_priority < ib->drawing_priority;
    }
    return static_cast<int>(ia->geometry) < static_cast<int>(ib->geometry);
  });
  for (std::size_t idx : order) {
    report.expected_draw_order_ids.push_back(valid_draw_items[idx]->item_id);
  }

  // Adjacent painter's order verification
  for (std::size_t i = 1; i < valid_draw_items.size(); ++i) {
    const auto& a = *valid_draw_items[i - 1];
    const auto& b = *valid_draw_items[i];
    const bool valid_order =
        (a.drawing_priority < b.drawing_priority) ||
        (a.drawing_priority == b.drawing_priority &&
         static_cast<int>(a.geometry) <= static_cast<int>(b.geometry));
    if (!valid_order) {
      add_issue(report, DprIssueSeverity::Invalid, "DisplayPriorityOrderViolation", b.item_id,
                "Painter's order violated between '" + a.item_id + "' (P" +
                    std::to_string(a.drawing_priority) + "/" + dpr_geometry_name(a.geometry) +
                    ") and '" + b.item_id + "' (P" + std::to_string(b.drawing_priority) + "/" +
                    dpr_geometry_name(b.geometry) + ")");
    } else if (a.drawing_priority == b.drawing_priority) {
      ++report.same_priority_tie_count;
      add_issue(report, DprIssueSeverity::Warning, "SamePriorityGeometryTieBreak", b.item_id,
                "Same drawing_priority P" + std::to_string(b.drawing_priority) +
                    " resolved via geometry order (" + dpr_geometry_name(a.geometry) + " -> " +
                    dpr_geometry_name(b.geometry) + ")");
    }
  }

  // §3.8.3 Line suppression
  for (std::size_t i = 0; i < scenario.line_checks.size(); ++i) {
    const auto& lc = scenario.line_checks[i];
    const std::string subj = lc.check_id.empty() ? ("line#" + std::to_string(i + 1)) : lc.check_id;
    bool ok = true;
    if (lc.check_id.empty()) {
      add_issue(report, DprIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Line check has empty check_id");
      ok = false;
    } else if (!seen_ids.insert(lc.check_id).second) {
      add_issue(report, DprIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate ID '" + lc.check_id + "'");
      ok = false;
    }
    if (lc.edge_id.empty()) {
      add_issue(report, DprIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Line check has empty edge_id");
      ok = false;
    }
    if (!ok) continue;

    if (lc.observed_suppressed != lc.expected_suppressed) {
      add_issue(report, DprIssueSeverity::Invalid, "LineSuppressionMismatch", subj,
                "Shared edge '" + lc.edge_id + "' suppression mismatch");
    }
  }

  // §3.8.5 Text display
  for (std::size_t i = 0; i < scenario.text_checks.size(); ++i) {
    const auto& tc = scenario.text_checks[i];
    const std::string subj = tc.check_id.empty() ? ("text#" + std::to_string(i + 1)) : tc.check_id;
    bool ok = true;
    if (tc.check_id.empty()) {
      add_issue(report, DprIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Text check has empty check_id");
      ok = false;
    } else if (!seen_ids.insert(tc.check_id).second) {
      add_issue(report, DprIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate ID '" + tc.check_id + "'");
      ok = false;
    }
    if (tc.label.empty()) {
      add_issue(report, DprIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Text check has empty label");
      ok = false;
    }
    if (!ok) continue;

    const bool expected_visible =
        tc.text_display_on &&
        (static_cast<int>(tc.item_min_category) <= static_cast<int>(tc.active_category));
    bool invalid_hit = false;
    if (tc.observed_visible != expected_visible) {
      add_issue(report, DprIssueSeverity::Invalid, "TextCategoryVisibilityViolation", subj,
                "Text '" + tc.label + "' visibility mismatch for category " +
                    dpr_category_name(tc.active_category));
      invalid_hit = true;
    }
    if (tc.is_masked_feature && tc.drawn_on_masked_region) {
      add_issue(report, DprIssueSeverity::Invalid, "TextCategoryVisibilityViolation", subj,
                "Masked feature text '" + tc.label + "' drawn over masked region");
      invalid_hit = true;
    }
    if (!invalid_hit && tc.is_masked_feature && tc.masked_text_alt == DprAlternative::Alternative2) {
      ++report.alt2_active_count;
      add_issue(report, DprIssueSeverity::Warning, "Alternative2OptimizationActive", subj,
                "Masked feature text '" + tc.label + "' using Alternative2 unmasked segment placement");
    }
  }

  // §3.8.8 Boundary display
  for (std::size_t i = 0; i < scenario.boundary_checks.size(); ++i) {
    const auto& bc = scenario.boundary_checks[i];
    const std::string subj = bc.check_id.empty() ? ("boundary#" + std::to_string(i + 1)) : bc.check_id;
    bool ok = true;
    if (bc.check_id.empty()) {
      add_issue(report, DprIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Boundary check has empty check_id");
      ok = false;
    } else if (!seen_ids.insert(bc.check_id).second) {
      add_issue(report, DprIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Duplicate ID '" + bc.check_id + "'");
      ok = false;
    }
    if (!is_valid_boundary_kind(bc.boundary_kind)) {
      add_issue(report, DprIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "Unknown boundary_kind '" + bc.boundary_kind + "'");
      ok = false;
    }
    if (!ok) continue;

    bool invalid_hit = false;
    if (bc.boundary_kind == "UnofficialData" || bc.boundary_kind == "OverscalePattern") {
      if (!bc.observed_displayed) {
        add_issue(report, DprIssueSeverity::Invalid, "BoundaryDisplayViolation", subj,
                  bc.boundary_kind + " boundary indicator was not displayed");
        invalid_hit = true;
      }
    } else if (bc.boundary_kind == "ScaleBoundary") {
      if (bc.chart_scale_boundaries_on && !bc.observed_displayed) {
        add_issue(report, DprIssueSeverity::Invalid, "BoundaryDisplayViolation", subj,
                  "ScaleBoundary enabled but not displayed");
        invalid_hit = true;
      }
    }
    if (!invalid_hit && bc.presentation_alt == DprAlternative::Alternative2) {
      ++report.alt2_active_count;
      add_issue(report, DprIssueSeverity::Warning, "Alternative2OptimizationActive", subj,
                bc.boundary_kind + " boundary using Alternative2 presentation");
    }
  }

  if (report.invalid_count > 0) {
    report.verdict = DprVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = DprVerdict::Warning;
  } else {
    report.verdict = DprVerdict::Valid;
  }
  return report;
}

bool parse_display_priorities_ini(std::string_view text, DprScenario& out, std::string& error) {
  out = DprScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Draw, Line, Text, Boundary };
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
      } else if (name == "draw") {
        sec = Section::Draw;
        out.draw_sequence.emplace_back();
      } else if (name == "line") {
        sec = Section::Line;
        out.line_checks.emplace_back();
      } else if (name == "text") {
        sec = Section::Text;
        out.text_checks.emplace_back();
      } else if (name == "boundary") {
        sec = Section::Boundary;
        out.boundary_checks.emplace_back();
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
      } else if (key == "dataset_id") {
        out.dataset_id = val;
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [scenario] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Draw) {
      auto& d = out.draw_sequence.back();
      if (key == "item_id") {
        d.item_id = val;
      } else if (key == "feature_name") {
        d.feature_name = val;
      } else if (key == "drawing_priority") {
        if (!parse_int_strict(val, d.drawing_priority)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for drawing_priority";
          return false;
        }
      } else if (key == "geometry") {
        if (!parse_geometry_strict(val, d.geometry)) {
          error = "Line " + std::to_string(line_no) + ": invalid geometry '" + val + "'";
          return false;
        }
      } else if (key == "is_unknown_symbol") {
        if (!parse_bool_strict(val, d.is_unknown_symbol)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for is_unknown_symbol";
          return false;
        }
      } else if (key == "unknown_symbol_shown") {
        if (!parse_bool_strict(val, d.unknown_symbol_shown)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for unknown_symbol_shown";
          return false;
        }
      } else if (key == "is_area_border") {
        if (!parse_bool_strict(val, d.is_area_border)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for is_area_border";
          return false;
        }
      } else if (key == "symbolized_boundaries_on") {
        if (!parse_bool_strict(val, d.symbolized_boundaries_on)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for symbolized_boundaries_on";
          return false;
        }
      } else if (key == "symbolized_border_drawn") {
        if (!parse_bool_strict(val, d.symbolized_border_drawn)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for symbolized_border_drawn";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [draw] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Line) {
      auto& lc = out.line_checks.back();
      if (key == "check_id") {
        lc.check_id = val;
      } else if (key == "edge_id") {
        lc.edge_id = val;
      } else if (key == "expected_suppressed") {
        if (!parse_bool_strict(val, lc.expected_suppressed)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for expected_suppressed";
          return false;
        }
      } else if (key == "observed_suppressed") {
        if (!parse_bool_strict(val, lc.observed_suppressed)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for observed_suppressed";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [line] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Text) {
      auto& tc = out.text_checks.back();
      if (key == "check_id") {
        tc.check_id = val;
      } else if (key == "label") {
        tc.label = val;
      } else if (key == "active_category") {
        if (!parse_category_strict(val, tc.active_category)) {
          error = "Line " + std::to_string(line_no) + ": invalid active_category '" + val + "'";
          return false;
        }
      } else if (key == "item_min_category") {
        if (!parse_category_strict(val, tc.item_min_category)) {
          error = "Line " + std::to_string(line_no) + ": invalid item_min_category '" + val + "'";
          return false;
        }
      } else if (key == "text_display_on") {
        if (!parse_bool_strict(val, tc.text_display_on)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for text_display_on";
          return false;
        }
      } else if (key == "observed_visible") {
        if (!parse_bool_strict(val, tc.observed_visible)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for observed_visible";
          return false;
        }
      } else if (key == "is_masked_feature") {
        if (!parse_bool_strict(val, tc.is_masked_feature)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for is_masked_feature";
          return false;
        }
      } else if (key == "masked_text_alt") {
        if (!parse_alternative_strict(val, tc.masked_text_alt)) {
          error = "Line " + std::to_string(line_no) + ": invalid masked_text_alt '" + val + "'";
          return false;
        }
      } else if (key == "drawn_on_masked_region") {
        if (!parse_bool_strict(val, tc.drawn_on_masked_region)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for drawn_on_masked_region";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [text] key '" + key + "'";
        return false;
      }
    } else if (sec == Section::Boundary) {
      auto& bc = out.boundary_checks.back();
      if (key == "check_id") {
        bc.check_id = val;
      } else if (key == "boundary_kind") {
        bc.boundary_kind = val;
      } else if (key == "chart_scale_boundaries_on") {
        if (!parse_bool_strict(val, bc.chart_scale_boundaries_on)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for chart_scale_boundaries_on";
          return false;
        }
      } else if (key == "presentation_alt") {
        if (!parse_alternative_strict(val, bc.presentation_alt)) {
          error = "Line " + std::to_string(line_no) + ": invalid presentation_alt '" + val + "'";
          return false;
        }
      } else if (key == "observed_displayed") {
        if (!parse_bool_strict(val, bc.observed_displayed)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for observed_displayed";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown [boundary] key '" + key + "'";
        return false;
      }
    } else {
      error = "Line " + std::to_string(line_no) + ": key '" + key + "' outside any section";
      return false;
    }
  }

  return true;
}

bool load_display_priorities_file(const std::string& path, DprScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    error = "Failed to open file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_display_priorities_ini(oss.str(), out, error);
}

std::string format_display_priorities_summary(const DisplayPrioritiesReport& report) {
  std::ostringstream oss;
  oss << "S-164 Display Priorities & Boundary Report\n";
  oss << "Scenario: " << report.scenario_name << " (" << report.dataset_id << ")\n";
  oss << "Verdict: " << dpr_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Checks: draw=" << report.draw_item_count
      << ", line=" << report.line_check_count
      << ", text=" << report.text_check_count
      << ", boundary=" << report.boundary_check_count
      << " | SamePrioTies=" << report.same_priority_tie_count
      << " | UnknownFallback=" << report.unknown_fallback_count
      << " | Alt2=" << report.alt2_active_count << "\n";
  if (!report.issues.empty()) {
    oss << "Issues:\n";
    for (const auto& issue : report.issues) {
      oss << "  [" << (issue.severity == DprIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
          << issue.code << " (" << issue.subject << "): " << issue.message << "\n";
    }
  }
  return oss.str();
}

} // namespace s100
