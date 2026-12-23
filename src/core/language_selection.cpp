#include "s100/language_selection.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <unordered_set>

namespace s100 {

namespace {

std::string trim_ascii(const std::string& s) {
  std::size_t start = 0;
  while (start < s.size() &&
         (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
    ++start;
  }
  std::size_t end = s.size();
  while (end > start &&
         (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
    --end;
  }
  return s.substr(start, end - start);
}

std::string to_lower_ascii(std::string s) {
  for (char& ch : s) {
    if (ch >= 'A' && ch <= 'Z') {
      ch = static_cast<char>(ch - 'A' + 'a');
    }
  }
  return s;
}

std::string to_upper_ascii(std::string s) {
  for (char& ch : s) {
    if (ch >= 'a' && ch <= 'z') {
      ch = static_cast<char>(ch - 'a' + 'A');
    }
  }
  return s;
}

std::string normalize_product(const std::string& raw) {
  std::string t = to_upper_ascii(trim_ascii(raw));
  if (t == "S57") return "S-57";
  if (t == "S101") return "S-101";
  if (t == "S102") return "S-102";
  if (t == "S104") return "S-104";
  if (t == "S111") return "S-111";
  if (t == "S124") return "S-124";
  return t;
}

bool parse_bool_strict(const std::string& raw, bool* out) {
  const std::string low = to_lower_ascii(trim_ascii(raw));
  if (low == "true" || low == "1" || low == "yes" || low == "on") {
    *out = true;
    return true;
  }
  if (low == "false" || low == "0" || low == "no" || low == "off") {
    *out = false;
    return true;
  }
  return false;
}

const char* name_source_tag(NameMatchSource s) {
  switch (s) {
    case NameMatchSource::PreferredMatch:
      return "PREF_MATCH";
    case NameMatchSource::DefaultUsage1:
      return "USAGE1";
    case NameMatchSource::FallbackFirstDisplayable:
      return "FALLBACK";
    case NameMatchSource::S57National:
      return "S57_NAT";
    case NameMatchSource::S57Default:
      return "S57_DEF";
    case NameMatchSource::SuppressedOrEmpty:
      return "SUPP";
  }
  return "SUPP";
}

const char* info_source_tag(InfoMatchSource s) {
  switch (s) {
    case InfoMatchSource::None:
      return "NONE";
    case InfoMatchSource::PreferredMatch:
      return "PREF_MATCH";
    case InfoMatchSource::FallbackEnglish:
      return "ENG_FALLBACK";
    case InfoMatchSource::FallbackFirstNonEmpty:
      return "FIRST_FALLBACK";
  }
  return "NONE";
}

}  // namespace

std::vector<std::string> normalize_language_list(const std::vector<std::string>& raw) {
  std::vector<std::string> out;
  std::unordered_set<std::string> seen;
  for (const auto& item : raw) {
    std::string code = to_lower_ascii(trim_ascii(item));
    if (code.empty()) continue;
    if (seen.insert(code).second) {
      out.push_back(std::move(code));
    }
  }
  return out;
}

std::vector<std::string> parse_preferred_languages_csv(const std::string& csv) {
  std::vector<std::string> parts;
  std::string cur;
  for (char ch : csv) {
    if (ch == ',' || ch == ';') {
      parts.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(ch);
    }
  }
  parts.push_back(cur);
  return normalize_language_list(parts);
}

ResolvedFeatureName resolve_feature_name(const MultilingualFeature& feature,
                                         const LanguageSettings& settings) {
  ResolvedFeatureName res;
  const std::string prod = normalize_product(feature.product);

  // S-98 §10.2 product domain segregation: S-57 is controlled solely by NationalLanguage
  if (prod == "S-57") {
    if (settings.national_language && !trim_ascii(feature.s57_national_name).empty()) {
      res.source = NameMatchSource::S57National;
      res.display_name = feature.s57_national_name;
      res.matched_language = "nat";
      if (!trim_ascii(feature.s57_default_name).empty()) {
        res.alternate_count = 1;
      }
      return res;
    }
    if (!trim_ascii(feature.s57_default_name).empty()) {
      res.source = NameMatchSource::S57Default;
      res.display_name = feature.s57_default_name;
      res.matched_language = "eng";
      if (!trim_ascii(feature.s57_national_name).empty()) {
        res.alternate_count = 1;
      }
      return res;
    }
    res.source = NameMatchSource::SuppressedOrEmpty;
    return res;
  }

  // S-100 products: controlled solely by PreferredLanguage, ignoring NationalLanguage
  std::vector<FeatureNameEntry> displayable;
  for (const auto& entry : feature.feature_names) {
    if (trim_ascii(entry.name).empty()) continue;
    if (entry.name_usage == 3) {
      res.pick_only_names.push_back(entry.name);
      continue;
    }
    if (entry.name_usage == 1 || entry.name_usage == 2) {
      FeatureNameEntry norm = entry;
      norm.language = to_lower_ascii(trim_ascii(entry.language));
      displayable.push_back(std::move(norm));
    }
  }

  if (displayable.empty()) {
    res.source = NameMatchSource::SuppressedOrEmpty;
    return res;
  }

  const std::vector<std::string> prefs = normalize_language_list(settings.preferred_languages);
  for (std::size_t p = 0; p < prefs.size(); ++p) {
    for (const auto& cand : displayable) {
      if (cand.language == prefs[p]) {
        res.source = NameMatchSource::PreferredMatch;
        res.display_name = cand.name;
        res.matched_language = cand.language;
        res.matched_preference_index = static_cast<int>(p);
        res.alternate_count = displayable.size() > 0 ? (displayable.size() - 1) : 0;
        return res;
      }
    }
  }

  // Fallback 1: first displayable with name_usage == 1
  for (const auto& cand : displayable) {
    if (cand.name_usage == 1) {
      res.source = NameMatchSource::DefaultUsage1;
      res.display_name = cand.name;
      res.matched_language = cand.language;
      res.alternate_count = displayable.size() > 0 ? (displayable.size() - 1) : 0;
      return res;
    }
  }

  // Fallback 2: first displayable candidate
  res.source = NameMatchSource::FallbackFirstDisplayable;
  res.display_name = displayable.front().name;
  res.matched_language = displayable.front().language;
  res.alternate_count = displayable.size() > 0 ? (displayable.size() - 1) : 0;
  return res;
}

ResolvedInformationText resolve_information_text(const std::vector<InformationTextEntry>& entries,
                                                 const std::vector<std::string>& preferred_languages) {
  ResolvedInformationText res;
  std::vector<InformationTextEntry> valid;
  for (const auto& e : entries) {
    if (trim_ascii(e.text).empty()) continue;
    InformationTextEntry norm = e;
    norm.language = to_lower_ascii(trim_ascii(e.language));
    valid.push_back(std::move(norm));
  }
  if (valid.empty()) {
    res.source = InfoMatchSource::None;
    return res;
  }

  const std::vector<std::string> prefs = normalize_language_list(preferred_languages);
  for (std::size_t p = 0; p < prefs.size(); ++p) {
    for (const auto& cand : valid) {
      if (cand.language == prefs[p]) {
        res.source = InfoMatchSource::PreferredMatch;
        res.language = cand.language;
        res.text = cand.text;
        res.headline = cand.headline;
        res.matched_preference_index = static_cast<int>(p);
        return res;
      }
    }
  }

  for (const auto& cand : valid) {
    if (cand.language == "eng") {
      res.source = InfoMatchSource::FallbackEnglish;
      res.language = cand.language;
      res.text = cand.text;
      res.headline = cand.headline;
      return res;
    }
  }

  res.source = InfoMatchSource::FallbackFirstNonEmpty;
  res.language = valid.front().language;
  res.text = valid.front().text;
  res.headline = valid.front().headline;
  return res;
}

LanguageSelectionReport evaluate_language_selection(const LanguageSelectionScenario& scenario) {
  LanguageSelectionReport report;
  report.normalized_settings.preferred_languages =
      normalize_language_list(scenario.settings.preferred_languages);
  report.normalized_settings.national_language = scenario.settings.national_language;

  for (const auto& feat : scenario.features) {
    MultilingualFeatureAssessment a;
    a.feature_id = feat.id;
    a.product = normalize_product(feat.product);
    a.feature_class = feat.feature_class;
    a.is_s57 = (a.product == "S-57");
    a.resolved_name = resolve_feature_name(feat, report.normalized_settings);
    if (a.is_s57) {
      // S-57 ignores PreferredLanguage even for info blocks
      a.resolved_info = resolve_information_text(feat.information, {});
    } else {
      a.resolved_info = resolve_information_text(feat.information,
                                                 report.normalized_settings.preferred_languages);
    }

    switch (a.resolved_name.source) {
      case NameMatchSource::PreferredMatch:
        ++report.preferred_match_count;
        break;
      case NameMatchSource::DefaultUsage1:
        ++report.default_usage1_count;
        break;
      case NameMatchSource::FallbackFirstDisplayable:
        ++report.fallback_count;
        break;
      case NameMatchSource::S57National:
        ++report.s57_national_count;
        break;
      case NameMatchSource::S57Default:
        ++report.s57_default_count;
        break;
      case NameMatchSource::SuppressedOrEmpty:
        ++report.suppressed_count;
        break;
    }
    if (a.resolved_info.source == InfoMatchSource::PreferredMatch) {
      ++report.info_preferred_match_count;
    }
    report.assessments.push_back(std::move(a));
  }

  return report;
}

bool parse_language_spec_text(const std::string& text,
                              LanguageSelectionScenario* out,
                              std::string* error) {
  if (!out) {
    if (error) *error = "output pointer is null";
    return false;
  }
  LanguageSelectionScenario sc;
  std::istringstream iss(text);
  std::string line;
  std::string section;
  MultilingualFeature cur_feat;
  bool in_feature = false;
  int line_no = 0;

  auto flush_feature = [&]() -> bool {
    if (!in_feature) return true;
    if (trim_ascii(cur_feat.id).empty() || trim_ascii(cur_feat.product).empty()) {
      if (error) *error = "feature section missing required 'id' or 'product'";
      return false;
    }
    cur_feat.id = trim_ascii(cur_feat.id);
    cur_feat.product = normalize_product(cur_feat.product);
    cur_feat.feature_class = trim_ascii(cur_feat.feature_class);
    sc.features.push_back(std::move(cur_feat));
    cur_feat = MultilingualFeature{};
    in_feature = false;
    return true;
  };

  while (std::getline(iss, line)) {
    ++line_no;
    // Strip UTF-8 BOM on line 1 if present
    if (line_no == 1 && line.size() >= 3 &&
        static_cast<unsigned char>(line[0]) == 0xEF &&
        static_cast<unsigned char>(line[1]) == 0xBB &&
        static_cast<unsigned char>(line[2]) == 0xBF) {
      line.erase(0, 3);
    }
    const std::string trimmed = trim_ascii(line);
    if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == ';') {
      continue;
    }
    if (trimmed.front() == '[' && trimmed.back() == ']') {
      if (!flush_feature()) return false;
      section = to_lower_ascii(trim_ascii(trimmed.substr(1, trimmed.size() - 2)));
      if (section == "config") {
        continue;
      } else if (section == "feature") {
        in_feature = true;
        cur_feat = MultilingualFeature{};
        continue;
      } else {
        if (error) *error = "unknown section '[" + section + "]' at line " + std::to_string(line_no);
        return false;
      }
    }

    const std::size_t eq = trimmed.find('=');
    if (eq == std::string::npos) {
      if (error) *error = "malformed key=value at line " + std::to_string(line_no);
      return false;
    }
    const std::string key = to_lower_ascii(trim_ascii(trimmed.substr(0, eq)));
    const std::string val = trim_ascii(trimmed.substr(eq + 1));

    if (section == "config") {
      if (key == "preferred_languages") {
        sc.settings.preferred_languages = parse_preferred_languages_csv(val);
      } else if (key == "national_language") {
        bool b = false;
        if (!parse_bool_strict(val, &b)) {
          if (error) *error = "invalid boolean for national_language at line " + std::to_string(line_no);
          return false;
        }
        sc.settings.national_language = b;
      } else {
        if (error) *error = "unknown key '" + key + "' in [config] at line " + std::to_string(line_no);
        return false;
      }
    } else if (section == "feature") {
      if (key == "id") {
        cur_feat.id = val;
      } else if (key == "product") {
        cur_feat.product = val;
      } else if (key == "class") {
        cur_feat.feature_class = val;
      } else if (key == "s57_default_name") {
        cur_feat.s57_default_name = val;
      } else if (key == "s57_national_name") {
        cur_feat.s57_national_name = val;
      } else if (key == "name") {
        const std::size_t p1 = val.find('|');
        const std::size_t p2 = (p1 == std::string::npos) ? std::string::npos : val.find('|', p1 + 1);
        if (p1 == std::string::npos || p2 == std::string::npos) {
          if (error) *error = "invalid name entry (expected lang|usage|utf8_name) at line " + std::to_string(line_no);
          return false;
        }
        const std::string lang = to_lower_ascii(trim_ascii(val.substr(0, p1)));
        const std::string usage_str = trim_ascii(val.substr(p1 + 1, p2 - p1 - 1));
        const std::string utf8_name = trim_ascii(val.substr(p2 + 1));
        int usage = 0;
        if (usage_str == "1") {
          usage = 1;
        } else if (usage_str == "2") {
          usage = 2;
        } else if (usage_str == "3") {
          usage = 3;
        } else {
          if (error) *error = "invalid name_usage '" + usage_str + "' (must be 1, 2, or 3) at line " + std::to_string(line_no);
          return false;
        }
        cur_feat.feature_names.push_back({utf8_name, lang, usage});
      } else if (key == "info") {
        const std::size_t p1 = val.find('|');
        const std::size_t p2 = (p1 == std::string::npos) ? std::string::npos : val.find('|', p1 + 1);
        if (p1 == std::string::npos || p2 == std::string::npos) {
          if (error) *error = "invalid info entry (expected lang|headline|text) at line " + std::to_string(line_no);
          return false;
        }
        const std::string lang = to_lower_ascii(trim_ascii(val.substr(0, p1)));
        const std::string headline = trim_ascii(val.substr(p1 + 1, p2 - p1 - 1));
        const std::string info_text = trim_ascii(val.substr(p2 + 1));
        cur_feat.information.push_back({lang, info_text, headline});
      } else {
        if (error) *error = "unknown key '" + key + "' in [feature] at line " + std::to_string(line_no);
        return false;
      }
    } else {
      if (error) *error = "key '" + key + "' outside section at line " + std::to_string(line_no);
      return false;
    }
  }

  if (!flush_feature()) return false;
  if (sc.features.empty()) {
    if (error) *error = "language spec requires at least one [feature] section";
    return false;
  }

  *out = std::move(sc);
  return true;
}

bool load_language_spec_file(const std::filesystem::path& path,
                             LanguageSelectionScenario* out,
                             std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "cannot open file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_language_spec_text(oss.str(), out, error);
}

std::string format_language_selection_text(const LanguageSelectionReport& report) {
  std::ostringstream oss;
  oss << "=== IHO S-98 §10.2 Language & Text Selection ===\n";
  oss << "PreferredLanguage: ";
  if (report.normalized_settings.preferred_languages.empty()) {
    oss << "(none)";
  } else {
    for (std::size_t i = 0; i < report.normalized_settings.preferred_languages.size(); ++i) {
      if (i > 0) oss << ", ";
      oss << report.normalized_settings.preferred_languages[i];
    }
  }
  oss << "\n";
  oss << "NationalLanguage (S-57 only): "
      << (report.normalized_settings.national_language ? "ON" : "OFF") << "\n";
  oss << "Features: " << report.assessments.size() << "\n";
  oss << "Counts: PREF_MATCH=" << report.preferred_match_count
      << " USAGE1=" << report.default_usage1_count
      << " FALLBACK=" << report.fallback_count
      << " S57_NAT=" << report.s57_national_count
      << " S57_DEF=" << report.s57_default_count
      << " SUPPRESSED=" << report.suppressed_count
      << " INFO_PREF=" << report.info_preferred_match_count << "\n";

  oss << "[Features]\n";
  for (const auto& a : report.assessments) {
    oss << a.feature_id << " | " << a.product << " | "
        << (a.feature_class.empty() ? "-" : a.feature_class) << " | "
        << (a.resolved_name.display_name.empty() ? "(suppressed)" : a.resolved_name.display_name)
        << " | " << name_source_tag(a.resolved_name.source)
        << " | " << (a.resolved_name.matched_language.empty() ? "-" : a.resolved_name.matched_language)
        << " | pick_only=" << a.resolved_name.pick_only_names.size()
        << " | info=" << info_source_tag(a.resolved_info.source);
    if (a.resolved_info.source != InfoMatchSource::None) {
      oss << "(" << (a.resolved_info.language.empty() ? "-" : a.resolved_info.language) << "): "
          << a.resolved_info.text;
    }
    oss << "\n";
  }
  return oss.str();
}

}  // namespace s100
