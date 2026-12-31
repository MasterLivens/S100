#include "s100/enc_viewing_groups.hpp"

#include <cctype>
#include <fstream>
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

bool parse_category(std::string_view val, EvgDisplayCategory& out) {
  const std::string low = to_lower_copy(trim_copy(val));
  if (low == "displaybase" || low == "display_base" || low == "base") {
    out = EvgDisplayCategory::DisplayBase;
    return true;
  }
  if (low == "standard" || low == "std") {
    out = EvgDisplayCategory::Standard;
    return true;
  }
  if (low == "other") {
    out = EvgDisplayCategory::Other;
    return true;
  }
  return false;
}

void add_issue(EncViewingGroupsReport& report, EvgIssueSeverity sev,
               const std::string& code, const std::string& subject,
               const std::string& message) {
  report.issues.push_back(EvgValidationIssue{sev, code, subject, message});
  if (sev == EvgIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
}

}  // namespace

const char* evg_verdict_name(EvgVerdict v) {
  switch (v) {
    case EvgVerdict::Valid:
      return "Valid";
    case EvgVerdict::Warning:
      return "Warning";
    case EvgVerdict::Invalid:
      return "Invalid";
  }
  return "Unknown";
}

const char* evg_category_name(EvgDisplayCategory c) {
  switch (c) {
    case EvgDisplayCategory::DisplayBase:
      return "DisplayBase";
    case EvgDisplayCategory::Standard:
      return "Standard";
    case EvgDisplayCategory::Other:
      return "Other";
  }
  return "Unknown";
}

EvgScenario builtin_s164_enc_viewing_groups_scenario() {
  EvgScenario sc;
  sc.scenario_name = "S-164 §3.1 Display of ENC Data Reference";

  // §3.1.1 DisplayBase, §3.1.2 DisplayStandard, §3.1.3 DisplayOther
  sc.category_checks.push_back(EvgCategoryCheck{
      "CAT-BASE", "Coastline", EvgDisplayCategory::DisplayBase, EvgDisplayCategory::DisplayBase, true, true});
  sc.category_checks.push_back(EvgCategoryCheck{
      "CAT-STD-ON", "BuoyCardinal", EvgDisplayCategory::Standard, EvgDisplayCategory::Standard, false, true});
  sc.category_checks.push_back(EvgCategoryCheck{
      "CAT-STD-OFF", "BuoyCardinal", EvgDisplayCategory::Standard, EvgDisplayCategory::DisplayBase, false, false});
  sc.category_checks.push_back(EvgCategoryCheck{
      "CAT-OTH-ON", "SeabedArea", EvgDisplayCategory::Other, EvgDisplayCategory::Other, false, true});
  sc.category_checks.push_back(EvgCategoryCheck{
      "CAT-OTH-OFF", "SeabedArea", EvgDisplayCategory::Other, EvgDisplayCategory::Standard, false, false});

  // §3.1.4 ViewingGroupsStd & UnclassifiedFeatures, §3.1.5 ViewingGroupsOther
  sc.viewing_group_checks.push_back(EvgViewingGroupCheck{
      "VG-STD-ON", "StandardBuoys", EvgDisplayCategory::Standard, EvgDisplayCategory::Standard, true, true, false, true});
  sc.viewing_group_checks.push_back(EvgViewingGroupCheck{
      "VG-STD-OFF", "StandardRouting", EvgDisplayCategory::Standard, EvgDisplayCategory::Standard, true, false, false, false});
  sc.viewing_group_checks.push_back(EvgViewingGroupCheck{
      "VG-OTH-ON", "OtherSeabed", EvgDisplayCategory::Other, EvgDisplayCategory::Other, true, true, false, true});
  sc.viewing_group_checks.push_back(EvgViewingGroupCheck{
      "VG-UNCLASS", "Unclassified", EvgDisplayCategory::Other, EvgDisplayCategory::Other, true, true, true, true});

  // §3.1.6 TextGrouping
  sc.text_group_checks.push_back(EvgTextGroupCheck{
      "TG-BASE", "BaseMandatoryText", EvgDisplayCategory::DisplayBase, EvgDisplayCategory::DisplayBase, true, true});
  sc.text_group_checks.push_back(EvgTextGroupCheck{
      "TG-STD-ON", "ImportantText", EvgDisplayCategory::Standard, EvgDisplayCategory::Standard, true, true});
  sc.text_group_checks.push_back(EvgTextGroupCheck{
      "TG-OTH-OFF", "OtherText", EvgDisplayCategory::Other, EvgDisplayCategory::Other, false, false});

  return sc;
}

EncViewingGroupsReport evaluate_enc_viewing_groups(const EvgScenario& scenario) {
  EncViewingGroupsReport report;
  report.scenario_name = scenario.scenario_name;
  report.category_check_count = static_cast<int>(scenario.category_checks.size());
  report.viewing_group_check_count = static_cast<int>(scenario.viewing_group_checks.size());
  report.text_group_check_count = static_cast<int>(scenario.text_group_checks.size());

  const bool all_empty = scenario.category_checks.empty() &&
                         scenario.viewing_group_checks.empty() &&
                         scenario.text_group_checks.empty();
  if (all_empty) {
    add_issue(report, EvgIssueSeverity::Invalid, "InvalidScenarioConfig", "scenario",
              "Scenario must contain at least one ENC viewing group or category check.");
  }

  std::unordered_set<std::string> seen_ids;
  auto register_id = [&](const std::string& id, const char* kind) {
    if (id.empty()) {
      add_issue(report, EvgIssueSeverity::Invalid, "InvalidScenarioConfig", kind,
                std::string("Empty check_id in ") + kind + " check.");
      return;
    }
    if (!seen_ids.insert(id).second) {
      add_issue(report, EvgIssueSeverity::Invalid, "InvalidScenarioConfig", id,
                "Duplicate check_id '" + id + "'.");
    }
  };

  // §3.1.1-§3.1.3 Display category checks
  for (const auto& cc : scenario.category_checks) {
    const std::string subj = cc.check_id.empty() ? "category" : cc.check_id;
    register_id(cc.check_id, "category");
    if (cc.feature_name.empty()) {
      add_issue(report, EvgIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "feature_name must be non-empty.");
      continue;
    }
    if (cc.feature_category == EvgDisplayCategory::DisplayBase) {
      if (!cc.observed_visible) {
        add_issue(report, EvgIssueSeverity::Invalid, "DisplayBaseCannotBeHidden", subj,
                  "DisplayBase feature '" + cc.feature_name + "' must always remain visible.");
      } else if (cc.user_attempted_disable) {
        ++report.base_disable_blocked_count;
        add_issue(report, EvgIssueSeverity::Warning, "DisplayBaseDisableBlocked", subj,
                  "User attempt to disable DisplayBase feature '" + cc.feature_name + "' was blocked.");
      }
    } else {
      const bool expected_visible =
          static_cast<int>(cc.feature_category) <= static_cast<int>(cc.active_category);
      if (cc.observed_visible != expected_visible) {
        add_issue(report, EvgIssueSeverity::Invalid, "DisplayCategoryVisibilityViolation", subj,
                  "Feature '" + cc.feature_name + "' visibility mismatch under active category " +
                      evg_category_name(cc.active_category) + ".");
      }
    }
  }

  // §3.1.4-§3.1.5 Viewing group & unclassified checks
  for (const auto& vg : scenario.viewing_group_checks) {
    const std::string subj = vg.check_id.empty() ? "viewing_group" : vg.check_id;
    register_id(vg.check_id, "viewing_group");
    if (vg.group_name.empty()) {
      add_issue(report, EvgIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "group_name must be non-empty.");
      continue;
    }
    if (vg.is_unclassified) {
      const bool expected_visible =
          (vg.active_category == EvgDisplayCategory::Other) && vg.group_toggle_on;
      if (vg.observed_visible != expected_visible) {
        add_issue(report, EvgIssueSeverity::Invalid, "ViewingGroupControlViolation", subj,
                  "Unclassified feature group '" + vg.group_name +
                      "' must appear only in Other display when enabled.");
      } else if (vg.observed_visible) {
        ++report.unclassified_fallback_count;
        add_issue(report, EvgIssueSeverity::Warning, "UnclassifiedFeatureInOther", subj,
                  "Unclassified feature group '" + vg.group_name + "' routed to Other display.");
      } else if (vg.active_category == EvgDisplayCategory::Other && !vg.group_toggle_on) {
        ++report.group_suppressed_count;
        add_issue(report, EvgIssueSeverity::Warning, "ViewingOrTextGroupSuppressed", subj,
                  "Viewing group '" + vg.group_name + "' suppressed by mariner toggle.");
      }
      continue;
    }

    if (vg.group_category == EvgDisplayCategory::DisplayBase) {
      if (!vg.observed_visible) {
        add_issue(report, EvgIssueSeverity::Invalid, "DisplayBaseCannotBeHidden", subj,
                  "DisplayBase viewing group '" + vg.group_name + "' cannot be hidden.");
      } else if (!vg.group_toggle_on) {
        ++report.base_disable_blocked_count;
        add_issue(report, EvgIssueSeverity::Warning, "DisplayBaseDisableBlocked", subj,
                  "Attempt to toggle off DisplayBase viewing group '" + vg.group_name + "' was blocked.");
      }
      continue;
    }

    if (!vg.hmi_control_present) {
      add_issue(report, EvgIssueSeverity::Invalid, "ViewingGroupControlViolation", subj,
                "Standard/Other viewing group '" + vg.group_name + "' is missing HMI control.");
    }
    const bool category_active =
        static_cast<int>(vg.group_category) <= static_cast<int>(vg.active_category);
    const bool expected_visible = category_active && vg.group_toggle_on;
    if (vg.observed_visible != expected_visible) {
      add_issue(report, EvgIssueSeverity::Invalid, "ViewingGroupControlViolation", subj,
                "Viewing group '" + vg.group_name + "' visibility mismatch.");
    } else if (category_active && !vg.group_toggle_on) {
      ++report.group_suppressed_count;
      add_issue(report, EvgIssueSeverity::Warning, "ViewingOrTextGroupSuppressed", subj,
                "Viewing group '" + vg.group_name + "' suppressed by mariner toggle.");
    }
  }

  // §3.1.6 TextGrouping checks
  for (const auto& tg : scenario.text_group_checks) {
    const std::string subj = tg.check_id.empty() ? "text_group" : tg.check_id;
    register_id(tg.check_id, "text_group");
    if (tg.text_group_name.empty()) {
      add_issue(report, EvgIssueSeverity::Invalid, "InvalidScenarioConfig", subj,
                "text_group_name must be non-empty.");
      continue;
    }
    if (tg.group_category == EvgDisplayCategory::DisplayBase) {
      if (!tg.observed_visible) {
        add_issue(report, EvgIssueSeverity::Invalid, "DisplayBaseCannotBeHidden", subj,
                  "DisplayBase mandatory text group '" + tg.text_group_name + "' cannot be hidden.");
      } else if (!tg.text_group_on) {
        ++report.base_disable_blocked_count;
        add_issue(report, EvgIssueSeverity::Warning, "DisplayBaseDisableBlocked", subj,
                  "Attempt to disable DisplayBase text group '" + tg.text_group_name + "' was blocked.");
      }
      continue;
    }
    const bool category_active =
        static_cast<int>(tg.group_category) <= static_cast<int>(tg.active_category);
    const bool expected_visible = category_active && tg.text_group_on;
    if (tg.observed_visible != expected_visible) {
      add_issue(report, EvgIssueSeverity::Invalid, "TextGroupingVisibilityViolation", subj,
                "Text group '" + tg.text_group_name + "' visibility mismatch.");
    } else if (category_active && !tg.text_group_on) {
      ++report.group_suppressed_count;
      add_issue(report, EvgIssueSeverity::Warning, "ViewingOrTextGroupSuppressed", subj,
                "Text group '" + tg.text_group_name + "' suppressed by mariner toggle.");
    }
  }

  if (report.invalid_count > 0) {
    report.verdict = EvgVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = EvgVerdict::Warning;
  } else {
    report.verdict = EvgVerdict::Valid;
  }
  return report;
}

bool parse_enc_viewing_groups_ini(std::string_view text, EvgScenario& out, std::string& error) {
  out = EvgScenario{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Category, ViewingGroup, TextGroup };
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
      } else if (sec == "category") {
        current = Section::Category;
        out.category_checks.emplace_back();
      } else if (sec == "viewing_group") {
        current = Section::ViewingGroup;
        out.viewing_group_checks.emplace_back();
      } else if (sec == "text_group") {
        current = Section::TextGroup;
        out.text_group_checks.emplace_back();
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
    } else if (current == Section::Category) {
      auto& cc = out.category_checks.back();
      if (key == "check_id" || key == "id") {
        cc.check_id = val;
      } else if (key == "feature_name") {
        cc.feature_name = val;
      } else if (key == "feature_category") {
        if (!parse_category(val, cc.feature_category)) {
          error = "Line " + std::to_string(line_no) + ": invalid feature_category '" + val + "'";
          return false;
        }
      } else if (key == "active_category") {
        if (!parse_category(val, cc.active_category)) {
          error = "Line " + std::to_string(line_no) + ": invalid active_category '" + val + "'";
          return false;
        }
      } else if (key == "user_attempted_disable") {
        if (!parse_bool(val, cc.user_attempted_disable)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for user_attempted_disable";
          return false;
        }
      } else if (key == "observed_visible") {
        if (!parse_bool(val, cc.observed_visible)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for observed_visible";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown category key '" + key + "'";
        return false;
      }
    } else if (current == Section::ViewingGroup) {
      auto& vg = out.viewing_group_checks.back();
      if (key == "check_id" || key == "id") {
        vg.check_id = val;
      } else if (key == "group_name") {
        vg.group_name = val;
      } else if (key == "group_category") {
        if (!parse_category(val, vg.group_category)) {
          error = "Line " + std::to_string(line_no) + ": invalid group_category '" + val + "'";
          return false;
        }
      } else if (key == "active_category") {
        if (!parse_category(val, vg.active_category)) {
          error = "Line " + std::to_string(line_no) + ": invalid active_category '" + val + "'";
          return false;
        }
      } else if (key == "hmi_control_present") {
        if (!parse_bool(val, vg.hmi_control_present)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for hmi_control_present";
          return false;
        }
      } else if (key == "group_toggle_on") {
        if (!parse_bool(val, vg.group_toggle_on)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for group_toggle_on";
          return false;
        }
      } else if (key == "is_unclassified") {
        if (!parse_bool(val, vg.is_unclassified)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for is_unclassified";
          return false;
        }
      } else if (key == "observed_visible") {
        if (!parse_bool(val, vg.observed_visible)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for observed_visible";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown viewing_group key '" + key + "'";
        return false;
      }
    } else if (current == Section::TextGroup) {
      auto& tg = out.text_group_checks.back();
      if (key == "check_id" || key == "id") {
        tg.check_id = val;
      } else if (key == "text_group_name") {
        tg.text_group_name = val;
      } else if (key == "group_category") {
        if (!parse_category(val, tg.group_category)) {
          error = "Line " + std::to_string(line_no) + ": invalid group_category '" + val + "'";
          return false;
        }
      } else if (key == "active_category") {
        if (!parse_category(val, tg.active_category)) {
          error = "Line " + std::to_string(line_no) + ": invalid active_category '" + val + "'";
          return false;
        }
      } else if (key == "text_group_on") {
        if (!parse_bool(val, tg.text_group_on)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for text_group_on";
          return false;
        }
      } else if (key == "observed_visible") {
        if (!parse_bool(val, tg.observed_visible)) {
          error = "Line " + std::to_string(line_no) + ": invalid bool for observed_visible";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown text_group key '" + key + "'";
        return false;
      }
    }
  }

  return true;
}

bool load_enc_viewing_groups_file(const std::string& path, EvgScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Failed to open ENC viewing groups file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_enc_viewing_groups_ini(oss.str(), out, error);
}

std::string format_enc_viewing_groups_summary(const EncViewingGroupsReport& report) {
  std::ostringstream oss;
  oss << "ENC Viewing Groups (IHO S-164 §3.1)\n";
  oss << "Scenario: " << (report.scenario_name.empty() ? "(unnamed)" : report.scenario_name) << "\n";
  oss << "Verdict: " << evg_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n";
  oss << "Checks: category=" << report.category_check_count
      << " viewing_group=" << report.viewing_group_check_count
      << " text_group=" << report.text_group_check_count << "\n";
  oss << "Counters: base_blocked=" << report.base_disable_blocked_count
      << " unclassified_fallback=" << report.unclassified_fallback_count
      << " group_suppressed=" << report.group_suppressed_count << "\n";
  for (const auto& iss : report.issues) {
    oss << "  [" << (iss.severity == EvgIssueSeverity::Invalid ? "INVALID" : "WARNING") << "] "
        << iss.code << " (" << iss.subject << "): " << iss.message << "\n";
  }
  return oss.str();
}

}  // namespace s100
