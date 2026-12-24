#include "s100/pick_governance.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <tuple>
#include <utility>

namespace s100 {

namespace {

std::string trim(const std::string& s) {
  std::size_t b = 0;
  while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  std::size_t e = s.size();
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

std::string to_lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::vector<std::string> split_pipe(const std::string& s) {
  std::vector<std::string> parts;
  std::size_t start = 0;
  while (true) {
    const std::size_t pos = s.find('|', start);
    if (pos == std::string::npos) {
      parts.push_back(trim(s.substr(start)));
      break;
    }
    parts.push_back(trim(s.substr(start, pos - start)));
    start = pos + 1;
  }
  return parts;
}

bool parse_bool(const std::string& raw, bool* out) {
  const std::string v = to_lower(trim(raw));
  if (v == "1" || v == "true" || v == "yes" || v == "on") { *out = true; return true; }
  if (v == "0" || v == "false" || v == "no" || v == "off") { *out = false; return true; }
  return false;
}

bool parse_int(const std::string& raw, int* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  char* endp = nullptr;
  const long v = std::strtol(s.c_str(), &endp, 10);
  if (endp != s.c_str() + s.size()) return false;
  *out = static_cast<int>(v);
  return true;
}

bool is_leap_year(int y) {
  return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int days_in_month(int y, int m) {
  static constexpr int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m < 1 || m > 12) return 0;
  if (m == 2 && is_leap_year(y)) return 29;
  return kDays[m - 1];
}

const char* assoc_kind_name(PickAssociationKind k) {
  switch (k) {
    case PickAssociationKind::Information: return "Information";
    case PickAssociationKind::Feature: return "Feature";
    case PickAssociationKind::Aggregation: return "Aggregation";
    case PickAssociationKind::Composition: return "Composition";
  }
  return "Information";
}

bool parse_attr_kind(const std::string& raw, PickAttributeKind* out) {
  const std::string v = to_lower(trim(raw));
  if (v == "text") { *out = PickAttributeKind::Text; return true; }
  if (v == "numeric" || v == "number") { *out = PickAttributeKind::Numeric; return true; }
  if (v == "listed" || v == "listedvalue" || v == "enum") { *out = PickAttributeKind::ListedValue; return true; }
  if (v == "date") { *out = PickAttributeKind::Date; return true; }
  return false;
}

bool parse_visibility(const std::string& raw, PickAttributeVisibility* out) {
  const std::string v = to_lower(trim(raw));
  if (v.empty() || v == "default" || v == "unspecified") { *out = PickAttributeVisibility::Unspecified; return true; }
  if (v == "public") { *out = PickAttributeVisibility::Public; return true; }
  if (v == "private") { *out = PickAttributeVisibility::Private; return true; }
  return false;
}

bool parse_assoc_kind(const std::string& raw, PickAssociationKind* out) {
  const std::string v = to_lower(trim(raw));
  if (v == "information" || v == "info") { *out = PickAssociationKind::Information; return true; }
  if (v == "feature") { *out = PickAssociationKind::Feature; return true; }
  if (v == "aggregation") { *out = PickAssociationKind::Aggregation; return true; }
  if (v == "composition") { *out = PickAssociationKind::Composition; return true; }
  return false;
}

bool parse_attr_line(const std::string& val, PickAttributeSpec* out, std::string* err) {
  const auto p = split_pipe(val);
  if (p.size() != 8) {
    if (err) *err = "attr requires 8 pipe-delimited fields";
    return false;
  }
  if (p[0].empty()) {
    if (err) *err = "attr full_name cannot be empty";
    return false;
  }
  PickAttributeSpec a;
  a.full_name = p[0];
  a.translated_name = p[1];
  if (!parse_attr_kind(p[2], &a.kind)) {
    if (err) *err = "invalid attr kind '" + p[2] + "'";
    return false;
  }
  a.raw_value = p[3];
  a.listed_value_label = p[4];
  a.unit = p[5];
  if (!parse_visibility(p[6], &a.visibility)) {
    if (err) *err = "invalid attr visibility '" + p[6] + "'";
    return false;
  }
  a.fc_description = p[7];
  if (a.kind == PickAttributeKind::Date && !format_pick_date(a.raw_value).has_value()) {
    if (err) *err = "invalid calendar date '" + a.raw_value + "'";
    return false;
  }
  *out = std::move(a);
  return true;
}

FormattedPickAttribute format_attribute(const PickAttributeSpec& a, bool show_fc_desc) {
  FormattedPickAttribute fa;
  fa.display_name = !a.translated_name.empty() ? a.translated_name : a.full_name;
  switch (a.kind) {
    case PickAttributeKind::Text:
      fa.formatted_value = a.raw_value;
      break;
    case PickAttributeKind::Numeric:
      fa.formatted_value = format_pick_number(a.raw_value, a.unit);
      break;
    case PickAttributeKind::ListedValue:
      fa.formatted_value = !a.listed_value_label.empty() ? a.listed_value_label : a.raw_value;
      break;
    case PickAttributeKind::Date: {
      const auto d = format_pick_date(a.raw_value);
      fa.formatted_value = d.has_value() ? *d : a.raw_value;
      break;
    }
  }
  if (show_fc_desc) {
    fa.fc_description = a.fc_description;
  }
  return fa;
}

} // namespace

std::string format_pick_number(const std::string& raw_number, const std::string& unit) {
  std::string s = trim(raw_number);
  const std::string u = trim(unit);
  if (s.empty()) return u.empty() ? std::string{} : u;

  bool neg = false;
  std::size_t idx = 0;
  if (s[idx] == '+') {
    ++idx;
  } else if (s[idx] == '-') {
    neg = true;
    ++idx;
  }

  // Validate simple decimal digits with at most one '.'
  bool valid = (idx < s.size());
  std::size_t dot = std::string::npos;
  bool any_digit = false;
  for (std::size_t i = idx; i < s.size(); ++i) {
    if (s[i] == '.') {
      if (dot != std::string::npos) { valid = false; break; }
      dot = i;
    } else if (std::isdigit(static_cast<unsigned char>(s[i]))) {
      any_digit = true;
    } else {
      valid = false;
      break;
    }
  }
  if (!valid || !any_digit) {
    return u.empty() ? s : (s + " " + u);
  }

  std::string int_part = (dot == std::string::npos) ? s.substr(idx) : s.substr(idx, dot - idx);
  std::string frac_part = (dot == std::string::npos) ? std::string{} : s.substr(dot + 1);

  // Strip leading zeros from integer part
  std::size_t nz = 0;
  while (nz < int_part.size() && int_part[nz] == '0') ++nz;
  int_part = (nz == int_part.size()) ? "0" : int_part.substr(nz);

  // Strip trailing zeros from fractional part
  while (!frac_part.empty() && frac_part.back() == '0') frac_part.pop_back();

  std::string num;
  if (int_part == "0" && frac_part.empty()) {
    num = "0";
  } else {
    if (neg) num.push_back('-');
    num += int_part;
    if (!frac_part.empty()) {
      num.push_back('.');
      num += frac_part;
    }
  }
  return u.empty() ? num : (num + " " + u);
}

std::optional<std::string> format_pick_date(const std::string& raw_date) {
  static constexpr const char* kMonths[12] = {
      "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
      "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
  const std::string s = trim(raw_date);
  std::string ys, ms, ds;
  if (s.size() == 10 && s[4] == '-' && s[7] == '-') {
    ys = s.substr(0, 4);
    ms = s.substr(5, 2);
    ds = s.substr(8, 2);
  } else if (s.size() == 8) {
    ys = s.substr(0, 4);
    ms = s.substr(4, 2);
    ds = s.substr(6, 2);
  } else {
    return std::nullopt;
  }

  auto all_digits = [](const std::string& t) {
    return !t.empty() &&
           std::all_of(t.begin(), t.end(),
                       [](unsigned char c) { return std::isdigit(c) != 0; });
  };
  if (!all_digits(ys) || !all_digits(ms) || !all_digits(ds)) return std::nullopt;

  const int y = std::stoi(ys);
  const int m = std::stoi(ms);
  const int d = std::stoi(ds);
  if (y < 1 || y > 9999 || m < 1 || m > 12) return std::nullopt;
  if (d < 1 || d > days_in_month(y, m)) return std::nullopt;

  std::string out;
  out.reserve(11);
  if (d < 10) out.push_back('0');
  out += std::to_string(d);
  out.push_back('-');
  out += kMonths[m - 1];
  out.push_back('-');
  out += ys;
  return out;
}

PickGovernanceReport evaluate_pick_governance(const PickGovernanceScenario& scenario) {
  PickGovernanceReport rep;
  rep.config = scenario.config;

  std::map<std::string, std::size_t> interop_index;

  for (const auto& feat : scenario.features) {
    bool has_valid = false;
    bool feat_no_symbol = false;
    int best_plane = 0;
    int best_prio = 0;

    for (const auto& ins : feat.instructions) {
      if (!(ins.active && ins.viewing_group_on && ins.intersects_pick_area)) continue;
      if (!has_valid ||
          std::tie(ins.display_plane_order, ins.drawing_priority) >
              std::tie(best_plane, best_prio)) {
        best_plane = ins.display_plane_order;
        best_prio = ins.drawing_priority;
      }
      has_valid = true;
      if (ins.is_no_symbol) feat_no_symbol = true;
    }

    if (!has_valid) {
      ++rep.excluded_feature_count;
      continue;
    }
    ++rep.visible_feature_count;

    const std::string feat_name =
        !feat.translated_name.empty() ? feat.translated_name : feat.full_name;

    std::vector<FormattedPickAttribute> fmt_attrs;
    for (const auto& a : feat.attributes) {
      if (a.visibility == PickAttributeVisibility::Private) {
        ++rep.stripped_private_attribute_count;
        continue;
      }
      fmt_attrs.push_back(format_attribute(a, scenario.config.show_fc_descriptions));
    }

    std::vector<FormattedPickAttribute> fmt_spatial;
    for (const auto& sa : feat.spatial_attributes) {
      if (sa.visibility == PickAttributeVisibility::Private) {
        ++rep.stripped_private_attribute_count;
        continue;
      }
      fmt_spatial.push_back(format_attribute(sa, scenario.config.show_fc_descriptions));
    }

    if (!feat.interoperability_id.empty()) {
      auto it = interop_index.find(feat.interoperability_id);
      if (it != interop_index.end()) {
        auto& entry = rep.entries[it->second];
        entry.is_merged = true;
        entry.has_no_symbol = entry.has_no_symbol || feat_no_symbol;
        if (std::tie(best_plane, best_prio) >
            std::tie(entry.effective_display_plane_order, entry.effective_drawing_priority)) {
          entry.effective_display_plane_order = best_plane;
          entry.effective_drawing_priority = best_prio;
        }
        entry.member_feature_ids.push_back(feat.id);
        entry.member_display_names.push_back(feat_name);
        entry.attributes.insert(entry.attributes.end(), fmt_attrs.begin(), fmt_attrs.end());
        entry.spatial_attributes.insert(entry.spatial_attributes.end(),
                                        fmt_spatial.begin(), fmt_spatial.end());
        entry.associations.insert(entry.associations.end(),
                                  feat.associations.begin(), feat.associations.end());
        continue;
      }
      interop_index[feat.interoperability_id] = rep.entries.size();
    }

    PickReportEntry entry;
    entry.primary_id = feat.id;
    entry.interoperability_id = feat.interoperability_id;
    entry.is_merged = false;
    entry.has_no_symbol = feat_no_symbol;
    entry.effective_display_plane_order = best_plane;
    entry.effective_drawing_priority = best_prio;
    entry.member_feature_ids.push_back(feat.id);
    entry.member_display_names.push_back(feat_name);
    entry.attributes = std::move(fmt_attrs);
    entry.spatial_attributes = std::move(fmt_spatial);
    entry.associations = feat.associations;
    rep.entries.push_back(std::move(entry));
  }

  for (const auto& e : rep.entries) {
    if (e.is_merged) ++rep.merged_group_count;
  }

  std::sort(rep.entries.begin(), rep.entries.end(),
            [](const PickReportEntry& a, const PickReportEntry& b) {
              if (a.effective_display_plane_order != b.effective_display_plane_order) {
                return a.effective_display_plane_order > b.effective_display_plane_order;
              }
              if (a.effective_drawing_priority != b.effective_drawing_priority) {
                return a.effective_drawing_priority > b.effective_drawing_priority;
              }
              return a.primary_id < b.primary_id;
            });

  if (scenario.config.hover_over_enabled && !rep.entries.empty()) {
    rep.hover_over_active = true;
    const auto& top = rep.entries.front();
    std::ostringstream hs;
    hs << (top.member_display_names.empty() ? top.primary_id : top.member_display_names.front())
       << " [P" << top.effective_display_plane_order << "/" << top.effective_drawing_priority << "]";
    if (!top.attributes.empty()) {
      hs << ": " << top.attributes.front().display_name << "="
         << top.attributes.front().formatted_value;
    }
    rep.hover_over_summary = hs.str();
  }

  return rep;
}

bool parse_pick_governance_spec_text(const std::string& text,
                                     PickGovernanceScenario* out,
                                     std::string* error) {
  auto fail = [&](const std::string& msg) -> bool {
    if (error) *error = msg;
    return false;
  };
  if (!out) return fail("null output pointer");

  PickGovernanceScenario sc;
  enum class Sec { None, Config, Feature };
  Sec sec = Sec::None;
  PickFeatureSpec cur;
  bool has_cur = false;

  auto flush = [&]() -> bool {
    if (sec == Sec::Feature && has_cur) {
      if (cur.id.empty()) return fail("[feature] missing id");
      if (cur.product.empty()) return fail("[feature] missing product for " + cur.id);
      if (cur.full_name.empty()) return fail("[feature] missing name for " + cur.id);
      sc.features.push_back(std::move(cur));
      cur = PickFeatureSpec{};
      has_cur = false;
    }
    return true;
  };

  std::istringstream iss(text);
  std::string line;
  int line_no = 0;
  while (std::getline(iss, line)) {
    ++line_no;
    if (line_no == 1 && line.size() >= 3 &&
        static_cast<unsigned char>(line[0]) == 0xEF &&
        static_cast<unsigned char>(line[1]) == 0xBB &&
        static_cast<unsigned char>(line[2]) == 0xBF) {
      line.erase(0, 3);
    }
    const std::string t = trim(line);
    if (t.empty() || t[0] == '#' || t[0] == ';') continue;

    if (t.front() == '[' && t.back() == ']') {
      if (!flush()) return false;
      const std::string name = to_lower(trim(t.substr(1, t.size() - 2)));
      if (name == "config") {
        sec = Sec::Config;
      } else if (name == "feature") {
        sec = Sec::Feature;
        cur = PickFeatureSpec{};
        has_cur = true;
      } else {
        return fail("line " + std::to_string(line_no) + ": unknown section [" + name + "]");
      }
      continue;
    }

    if (sec == Sec::None) {
      return fail("line " + std::to_string(line_no) + ": key outside section");
    }
    const std::size_t eq = t.find('=');
    if (eq == std::string::npos) {
      return fail("line " + std::to_string(line_no) + ": expected key = value");
    }
    const std::string k = to_lower(trim(t.substr(0, eq)));
    const std::string v = trim(t.substr(eq + 1));

    if (sec == Sec::Config) {
      if (k == "show_fc_descriptions") {
        if (!parse_bool(v, &sc.config.show_fc_descriptions)) return fail("invalid show_fc_descriptions");
      } else if (k == "hover_over_enabled") {
        if (!parse_bool(v, &sc.config.hover_over_enabled)) return fail("invalid hover_over_enabled");
      } else {
        return fail("line " + std::to_string(line_no) + ": unknown [config] key '" + k + "'");
      }
    } else if (sec == Sec::Feature) {
      if (k == "id") cur.id = v;
      else if (k == "product") cur.product = v;
      else if (k == "name") cur.full_name = v;
      else if (k == "translated_name") cur.translated_name = v;
      else if (k == "interoperability_id") cur.interoperability_id = v;
      else if (k == "instruction") {
        const auto p = split_pipe(v);
        if (p.size() != 7) return fail("line " + std::to_string(line_no) + ": instruction requires 7 fields");
        PickDrawingInstructionSpec ins;
        ins.id = p[0];
        if (!parse_bool(p[1], &ins.active) || !parse_bool(p[2], &ins.viewing_group_on) ||
            !parse_bool(p[3], &ins.intersects_pick_area) || !parse_bool(p[4], &ins.is_no_symbol) ||
            !parse_int(p[5], &ins.display_plane_order) || !parse_int(p[6], &ins.drawing_priority)) {
          return fail("line " + std::to_string(line_no) + ": invalid instruction field");
        }
        cur.instructions.push_back(std::move(ins));
      } else if (k == "attr") {
        PickAttributeSpec a;
        std::string aerr;
        if (!parse_attr_line(v, &a, &aerr)) return fail("line " + std::to_string(line_no) + ": " + aerr);
        cur.attributes.push_back(std::move(a));
      } else if (k == "spatial_attr") {
        PickAttributeSpec sa;
        std::string aerr;
        if (!parse_attr_line(v, &sa, &aerr)) return fail("line " + std::to_string(line_no) + ": " + aerr);
        cur.spatial_attributes.push_back(std::move(sa));
      } else if (k == "assoc") {
        const auto p = split_pipe(v);
        if (p.size() != 4) return fail("line " + std::to_string(line_no) + ": assoc requires 4 fields");
        PickAssociationSpec as;
        if (!parse_assoc_kind(p[0], &as.kind)) {
          return fail("line " + std::to_string(line_no) + ": invalid assoc kind '" + p[0] + "'");
        }
        as.role = p[1];
        as.target_id = p[2];
        as.target_name = p[3];
        cur.associations.push_back(std::move(as));
      } else {
        return fail("line " + std::to_string(line_no) + ": unknown [feature] key '" + k + "'");
      }
    }
  }

  if (!flush()) return false;
  if (sc.features.empty()) return fail("at least one [feature] section is required");

  *out = std::move(sc);
  return true;
}

bool load_pick_governance_spec_file(const std::filesystem::path& path,
                                    PickGovernanceScenario* out,
                                    std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "cannot open file: " + path.string();
    return false;
  }
  std::ostringstream ss;
  ss << ifs.rdbuf();
  return parse_pick_governance_spec_text(ss.str(), out, error);
}

std::string format_pick_governance_text(const PickGovernanceReport& report) {
  std::ostringstream oss;
  oss << "=== IHO S-98 §15.1 & §15.3 Pick Governance Report ===\n";
  oss << "Visible Features: " << report.visible_feature_count << "\n";
  oss << "Excluded Features: " << report.excluded_feature_count << "\n";
  oss << "Merged Interop Groups: " << report.merged_group_count << "\n";
  oss << "Stripped Private Attributes: " << report.stripped_private_attribute_count << "\n";
  oss << "FC Descriptions: " << (report.config.show_fc_descriptions ? "ON" : "OFF") << "\n";
  oss << "Hover-Over: " << (report.hover_over_active ? "ACTIVE" : (report.config.hover_over_enabled ? "ON (empty)" : "OFF")) << "\n";
  oss << "Hover Summary: " << (report.hover_over_summary.empty() ? "(none)" : report.hover_over_summary) << "\n";

  oss << "\n--- Sorted Pick Report (Top -> Bottom) ---\n";
  if (report.entries.empty()) {
    oss << "(none)\n";
  } else {
    for (std::size_t i = 0; i < report.entries.size(); ++i) {
      const auto& e = report.entries[i];
      oss << "#" << (i + 1) << " [P" << e.effective_display_plane_order << "/"
          << e.effective_drawing_priority << "] " << e.primary_id;
      if (!e.member_display_names.empty()) {
        oss << " (" << e.member_display_names.front();
        for (std::size_t m = 1; m < e.member_display_names.size(); ++m) {
          oss << " + " << e.member_display_names[m];
        }
        oss << ")";
      }
      if (e.is_merged) oss << " [MERGED:" << e.interoperability_id << "]";
      if (e.has_no_symbol) oss << " [NO_SYMBOL]";
      oss << "\n";
      for (const auto& a : e.attributes) {
        oss << "  attr: " << a.display_name << " = " << a.formatted_value;
        if (!a.fc_description.empty()) oss << "  // " << a.fc_description;
        oss << "\n";
      }
      for (const auto& sa : e.spatial_attributes) {
        oss << "  spatial: " << sa.display_name << " = " << sa.formatted_value;
        if (!sa.fc_description.empty()) oss << "  // " << sa.fc_description;
        oss << "\n";
      }
      for (const auto& as : e.associations) {
        oss << "  assoc[" << assoc_kind_name(as.kind) << "]: " << as.role << " -> "
            << as.target_id << " (" << as.target_name << ")\n";
      }
    }
  }
  return oss.str();
}

} // namespace s100
