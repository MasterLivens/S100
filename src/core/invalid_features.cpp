#include "s100/invalid_features.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace s100 {
namespace {

std::string trim_ws(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) {
    ++b;
  }
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) {
    --e;
  }
  return std::string(sv.substr(b, e - b));
}

std::string to_lower_ascii(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (char c : sv) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

std::vector<std::string> split_csv(std::string_view sv) {
  std::vector<std::string> out;
  std::size_t pos = 0;
  while (pos <= sv.size()) {
    const std::size_t comma = sv.find(',', pos);
    const std::string_view tok =
        (comma == std::string_view::npos) ? sv.substr(pos) : sv.substr(pos, comma - pos);
    const std::string cleaned = trim_ws(tok);
    if (!cleaned.empty()) {
      out.push_back(cleaned);
    }
    if (comma == std::string_view::npos) {
      break;
    }
    pos = comma + 1;
  }
  return out;
}

bool parse_double_strict(const std::string& s, double& out) {
  if (s.empty()) {
    return false;
  }
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end == s.c_str() || *end != '\0' || !std::isfinite(v)) {
    return false;
  }
  out = v;
  return true;
}

bool parse_bool_strict(const std::string& s, bool& out) {
  const std::string lo = to_lower_ascii(s);
  if (lo == "true" || lo == "1" || lo == "yes") {
    out = true;
    return true;
  }
  if (lo == "false" || lo == "0" || lo == "no") {
    out = false;
    return true;
  }
  return false;
}

bool parse_geometry_strict(const std::string& s, IfGeometryType& out) {
  const std::string lo = to_lower_ascii(s);
  if (lo == "point") {
    out = IfGeometryType::Point;
    return true;
  }
  if (lo == "line") {
    out = IfGeometryType::Line;
    return true;
  }
  if (lo == "area") {
    out = IfGeometryType::Area;
    return true;
  }
  return false;
}

std::string format_attr_line(const IfAttributeEntry& attr) {
  if (!attr.has_value || attr.value.empty()) {
    return attr.code + " has no value";
  }
  return attr.code + "=" + attr.value;
}

void push_issue(InvalidFeaturesReport& report, IfIssueSeverity sev,
                const std::string& code, const std::string& subject,
                const std::string& message) {
  IfValidationIssue issue;
  issue.severity = sev;
  issue.code = code;
  issue.subject = subject;
  issue.message = message;
  if (sev == IfIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
  report.issues.push_back(std::move(issue));
}

} // namespace

const char* if_verdict_name(IfVerdict v) {
  switch (v) {
    case IfVerdict::Valid:
      return "Valid";
    case IfVerdict::Warning:
      return "Warning";
    case IfVerdict::Invalid:
      return "Invalid";
  }
  return "Unknown";
}

const char* if_geometry_type_name(IfGeometryType g) {
  switch (g) {
    case IfGeometryType::Point:
      return "Point";
    case IfGeometryType::Line:
      return "Line";
    case IfGeometryType::Area:
      return "Area";
  }
  return "Unknown";
}

const char* if_fallback_mode_name(IfFallbackMode m) {
  switch (m) {
    case IfFallbackMode::Normal:
      return "Normal";
    case IfFallbackMode::BasePlusQuesmrk1:
      return "BasePlusQuesmrk1";
    case IfFallbackMode::Quesmrk1Only:
      return "Quesmrk1Only";
  }
  return "Unknown";
}

IfDataset builtin_s164_invalid_features_dataset() {
  IfDataset ds;
  ds.dataset_name = "IHO S-164 Ed 1.0.0 §3.2 Built-in Invalid Features Suite";

  ds.schemas.push_back(IfFeatureSchema{
      "Wreck",
      {"categoryOfWreck", "valueOfSounding", "waterLevelEffect", "qualityOfVerticalMeasurement"},
      {"categoryOfWreck"},
  });
  ds.schemas.push_back(IfFeatureSchema{
      "Obstruction",
      {"categoryOfObstruction", "valueOfSounding", "waterLevelEffect"},
      {"waterLevelEffect"},
  });
  ds.schemas.push_back(IfFeatureSchema{
      "RestrictedArea",
      {"restriction", "categoryOfRestrictedArea", "information"},
      {"restriction"},
  });
  ds.schemas.push_back(IfFeatureSchema{
      "Beacon",
      {"beaconShape", "colour", "categoryOfSpecialPurposeMark"},
      {"beaconShape"},
  });

  // InvalidFeaturesA: unrecognised Point, Line, and Area features -> SY(QUESMRK1)
  {
    IfDatasetFeature f;
    f.feature_id = "InvalidFeaturesA_Pt";
    f.feature_code = "UnrecognisedPointClass";
    f.geometry_type = IfGeometryType::Point;
    f.lat_deg = -32.5100;
    f.lon_deg = 61.1200;
    f.selected = false;
    ds.features.push_back(std::move(f));
  }
  {
    IfDatasetFeature f;
    f.feature_id = "InvalidFeaturesA_Ln";
    f.feature_code = "UnrecognisedLineClass";
    f.geometry_type = IfGeometryType::Line;
    f.lat_deg = -32.5150;
    f.lon_deg = 61.1350;
    f.selected = false;
    ds.features.push_back(std::move(f));
  }
  {
    IfDatasetFeature f;
    f.feature_id = "InvalidFeaturesA_Ar";
    f.feature_code = "UnrecognisedAreaClass";
    f.geometry_type = IfGeometryType::Area;
    f.lat_deg = -32.5250;
    f.lon_deg = 61.1500;
    f.selected = false;
    ds.features.push_back(std::move(f));
  }

  // InvalidFeaturesPickA: unrecognised feature carrying Orientation & Information
  {
    IfDatasetFeature f;
    f.feature_id = "InvalidFeaturesPickA";
    f.feature_code = "UnrecognisedPickFeature";
    f.geometry_type = IfGeometryType::Point;
    f.lat_deg = -32.5300;
    f.lon_deg = 61.1600;
    f.selected = true;
    f.attributes.push_back(IfAttributeEntry{"Orientation", true, "125.0"});
    f.attributes.push_back(IfAttributeEntry{"Information", true, "S-164 §3.2.2 Pick A"});
    ds.features.push_back(std::move(f));
  }

  // InvalidFeaturesPickB: unrecognised feature with zero attributes -> "unknown feature"
  {
    IfDatasetFeature f;
    f.feature_id = "InvalidFeaturesPickB";
    f.feature_code = "UnrecognisedBareFeature";
    f.geometry_type = IfGeometryType::Point;
    f.lat_deg = -32.5350;
    f.lon_deg = 61.1650;
    f.selected = true;
    ds.features.push_back(std::move(f));
  }

  // InvalidFeaturesPickC: known Wreck / Obstruction / RestrictedArea with unknown attributes
  {
    IfDatasetFeature f;
    f.feature_id = "InvalidFeaturesPickC_Wreck";
    f.feature_code = "Wreck";
    f.geometry_type = IfGeometryType::Point;
    f.lat_deg = -32.5400;
    f.lon_deg = 61.1700;
    f.selected = true;
    f.attributes.push_back(IfAttributeEntry{"categoryOfWreck", true, "2"});
    f.attributes.push_back(IfAttributeEntry{"unknownSurveyTag", true, "S164-C-WRK"});
    ds.features.push_back(std::move(f));
  }
  {
    IfDatasetFeature f;
    f.feature_id = "InvalidFeaturesPickC_Obs";
    f.feature_code = "Obstruction";
    f.geometry_type = IfGeometryType::Point;
    f.lat_deg = -32.5450;
    f.lon_deg = 61.1750;
    f.selected = true;
    f.attributes.push_back(IfAttributeEntry{"waterLevelEffect", true, "3"});
    f.attributes.push_back(IfAttributeEntry{"valueOfSounding", true, "8.4"});
    f.attributes.push_back(IfAttributeEntry{"legacyProducerNote", true, "retained"});
    ds.features.push_back(std::move(f));
  }
  {
    IfDatasetFeature f;
    f.feature_id = "InvalidFeaturesPickC_Area";
    f.feature_code = "RestrictedArea";
    f.geometry_type = IfGeometryType::Area;
    f.lat_deg = -32.5500;
    f.lon_deg = 61.1800;
    f.selected = true;
    f.attributes.push_back(IfAttributeEntry{"restriction", true, "1"});
    f.attributes.push_back(IfAttributeEntry{"customNoticeCode", true, "R-164"});
    ds.features.push_back(std::move(f));
  }

  // InvalidFeaturesPickD: known Beacon missing mandatory beaconShape -> BasePlusQuesmrk1 + "has no value"
  {
    IfDatasetFeature f;
    f.feature_id = "InvalidFeaturesPickD";
    f.feature_code = "Beacon";
    f.geometry_type = IfGeometryType::Point;
    f.lat_deg = -32.5550;
    f.lon_deg = 61.1850;
    f.selected = true;
    f.attributes.push_back(IfAttributeEntry{"colour", true, "3"});
    f.attributes.push_back(IfAttributeEntry{"beaconShape", false, ""});
    ds.features.push_back(std::move(f));
  }

  return ds;
}

InvalidFeaturesReport evaluate_invalid_features(const IfDataset& dataset) {
  InvalidFeaturesReport report;
  report.dataset_name =
      dataset.dataset_name.empty() ? "Unnamed S-164 §3.2 Dataset" : dataset.dataset_name;
  report.total_features = static_cast<int>(dataset.features.size());

  if (dataset.features.empty()) {
    push_issue(report, IfIssueSeverity::Invalid, "InvalidDataset", report.dataset_name,
               "Dataset contains zero features.");
    report.verdict = IfVerdict::Invalid;
    return report;
  }

  std::unordered_map<std::string, const IfFeatureSchema*> schema_map;
  for (const auto& sc : dataset.schemas) {
    if (!sc.feature_code.empty()) {
      schema_map[sc.feature_code] = &sc;
    }
  }

  std::unordered_set<std::string> seen_ids;
  report.evaluations.reserve(dataset.features.size());

  for (std::size_t idx = 0; idx < dataset.features.size(); ++idx) {
    const auto& feat = dataset.features[idx];
    const std::string subj =
        feat.feature_id.empty() ? ("feature#" + std::to_string(idx + 1)) : feat.feature_id;

    if (feat.feature_id.empty()) {
      push_issue(report, IfIssueSeverity::Invalid, "InvalidDataset", subj,
                 "Feature has empty feature_id.");
    } else if (!seen_ids.insert(feat.feature_id).second) {
      push_issue(report, IfIssueSeverity::Invalid, "InvalidDataset", subj,
                 "Duplicate feature_id: " + feat.feature_id);
    }

    if (!std::isfinite(feat.lat_deg) || !std::isfinite(feat.lon_deg) ||
        feat.lat_deg < -90.0 || feat.lat_deg > 90.0 ||
        feat.lon_deg < -180.0 || feat.lon_deg > 180.0) {
      push_issue(report, IfIssueSeverity::Invalid, "InvalidCoordinates", subj,
                 "Feature coordinates out of WGS-84 range or non-finite.");
    }

    IfFeatureEvaluation ev;
    ev.feature_id = feat.feature_id;
    ev.feature_code = feat.feature_code;
    ev.geometry_type = feat.geometry_type;

    const auto it = feat.feature_code.empty() ? schema_map.end() : schema_map.find(feat.feature_code);
    ev.recognised = (it != schema_map.end());

    std::vector<std::string> missing_mandatory_codes;

    if (!ev.recognised) {
      ev.fallback_mode = IfFallbackMode::Quesmrk1Only;
      ev.fallback_symbol = kQuesmrk1Symbol;
      ev.unknown_attr_count = static_cast<int>(feat.attributes.size());
      ++report.unrecognised_count;
      ++report.quesmrk1_fallback_count;
      if (ev.unknown_attr_count > 0) {
        ++report.unknown_attr_feature_count;
      }
      push_issue(report, IfIssueSeverity::Warning, "UnrecognisedFeatureFallback", subj,
                 "Unrecognised feature class '" + feat.feature_code +
                     "' degraded to SY(QUESMRK1) without dropping.");
    } else {
      const IfFeatureSchema& sc = *(it->second);
      std::unordered_set<std::string> known_set(sc.known_attributes.begin(),
                                                sc.known_attributes.end());
      for (const auto& m : sc.mandatory_attributes) {
        known_set.insert(m);
      }

      std::unordered_set<std::string> satisfied_mandatory;
      for (const auto& attr : feat.attributes) {
        if (known_set.count(attr.code) > 0) {
          ++ev.known_attr_count;
          if (attr.has_value && !attr.value.empty()) {
            satisfied_mandatory.insert(attr.code);
          }
        } else {
          ++ev.unknown_attr_count;
        }
      }

      for (const auto& m : sc.mandatory_attributes) {
        if (satisfied_mandatory.count(m) == 0) {
          missing_mandatory_codes.push_back(m);
        }
      }
      ev.missing_mandatory_count = static_cast<int>(missing_mandatory_codes.size());

      if (ev.missing_mandatory_count > 0) {
        ev.fallback_mode = IfFallbackMode::BasePlusQuesmrk1;
        ev.fallback_symbol = kQuesmrk1Symbol;
        ++report.quesmrk1_fallback_count;
        push_issue(report, IfIssueSeverity::Warning, "MissingMandatoryAttributeQuesmrk1", subj,
                   "Known feature '" + feat.feature_code +
                       "' missing mandatory attribute value(s); overlaid SY(QUESMRK1) and marked 'has no value'.");
      } else {
        ev.fallback_mode = IfFallbackMode::Normal;
        ev.fallback_symbol.clear();
      }

      if (ev.unknown_attr_count > 0) {
        ++report.unknown_attr_feature_count;
        push_issue(report, IfIssueSeverity::Warning, "UnknownAttributePreserved", subj,
                   "Known feature '" + feat.feature_code +
                       "' carries unknown attribute(s); preserved in Pick Report.");
      }
    }

    // Hard conformance audits
    if (feat.dropped_by_renderer) {
      push_issue(report, IfIssueSeverity::Invalid, "DroppedInvalidFeature", subj,
                 "Renderer dropped invalid/unrecognised feature (violates S-164 §3.2).");
    }
    if (ev.fallback_mode != IfFallbackMode::Normal && feat.omits_quesmrk1_fallback) {
      push_issue(report, IfIssueSeverity::Invalid, "MissingQuesmrk1Fallback", subj,
                 "Fallback feature omitted mandatory SY(QUESMRK1) portrayal.");
    }
    if ((!feat.selected && feat.pick_shown_while_unselected) || feat.pick_retained_after_deselect) {
      push_issue(report, IfIssueSeverity::Invalid, "PickLifecycleViolation", subj,
                 "Pick Report visibility violated selection/deselection lifecycle (S-164 §3.2.2).");
    }

    // Selection-gated Pick Report (§3.2.2)
    if (feat.selected && !feat.dropped_by_renderer) {
      ev.pick_report.visible = true;
      ev.pick_report.lat_deg = feat.lat_deg;
      ev.pick_report.lon_deg = feat.lon_deg;
      ++report.selected_pick_count;

      if (!ev.recognised) {
        ev.pick_report.display_class =
            feat.attributes.empty()
                ? "unknown feature"
                : (feat.feature_code.empty() ? "unknown feature" : feat.feature_code);
        for (const auto& attr : feat.attributes) {
          ev.pick_report.unknown_attribute_lines.push_back(format_attr_line(attr));
        }
      } else {
        ev.pick_report.display_class = feat.feature_code;
        const IfFeatureSchema& sc = *(it->second);
        std::unordered_set<std::string> known_set(sc.known_attributes.begin(),
                                                  sc.known_attributes.end());
        for (const auto& m : sc.mandatory_attributes) {
          known_set.insert(m);
        }
        for (const auto& attr : feat.attributes) {
          const std::string line = format_attr_line(attr);
          if (known_set.count(attr.code) > 0) {
            ev.pick_report.known_attribute_lines.push_back(line);
          } else {
            ev.pick_report.unknown_attribute_lines.push_back(line);
          }
        }
        for (const auto& m : missing_mandatory_codes) {
          ev.pick_report.missing_mandatory_lines.push_back(m + " has no value");
        }
      }
    } else {
      ev.pick_report = IfPickReportEntry{};
    }

    report.evaluations.push_back(std::move(ev));
  }

  if (report.invalid_count > 0) {
    report.verdict = IfVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = IfVerdict::Warning;
  } else {
    report.verdict = IfVerdict::Valid;
  }
  return report;
}

bool parse_invalid_features_ini(std::string_view text, IfDataset& out, std::string& error) {
  out = IfDataset{};
  error.clear();

  // Strip UTF-8 BOM if present
  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Dataset, Schema, Feature };
  Section sec = Section::None;
  IfFeatureSchema cur_schema;
  IfDatasetFeature cur_feat;
  bool has_schema = false;
  bool has_feat = false;

  auto flush_section = [&]() {
    if (sec == Section::Schema && has_schema) {
      out.schemas.push_back(std::move(cur_schema));
      cur_schema = IfFeatureSchema{};
      has_schema = false;
    } else if (sec == Section::Feature && has_feat) {
      out.features.push_back(std::move(cur_feat));
      cur_feat = IfDatasetFeature{};
      has_feat = false;
    }
  };

  std::size_t line_no = 0;
  std::size_t pos = 0;
  while (pos <= text.size()) {
    ++line_no;
    const std::size_t nl = text.find('\n', pos);
    std::string_view raw =
        (nl == std::string_view::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
    if (!raw.empty() && raw.back() == '\r') {
      raw.remove_suffix(1);
    }
    const std::string line = trim_ws(raw);

    if (!line.empty() && line[0] != '#' && line[0] != ';') {
      if (line.front() == '[' && line.back() == ']') {
        flush_section();
        const std::string name = to_lower_ascii(trim_ws(line.substr(1, line.size() - 2)));
        if (name == "dataset") {
          sec = Section::Dataset;
        } else if (name == "schema") {
          sec = Section::Schema;
          cur_schema = IfFeatureSchema{};
          has_schema = true;
        } else if (name == "feature") {
          sec = Section::Feature;
          cur_feat = IfDatasetFeature{};
          has_feat = true;
        } else {
          error = "Line " + std::to_string(line_no) + ": unknown section '[" + name + "]'";
          return false;
        }
      } else {
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) {
          error = "Line " + std::to_string(line_no) + ": expected key = value";
          return false;
        }
        const std::string key = to_lower_ascii(trim_ws(line.substr(0, eq)));
        const std::string val = trim_ws(line.substr(eq + 1));

        if (sec == Section::Dataset) {
          if (key == "name") {
            out.dataset_name = val;
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [dataset] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Schema) {
          if (key == "feature_code") {
            cur_schema.feature_code = val;
          } else if (key == "known_attributes") {
            cur_schema.known_attributes = split_csv(val);
          } else if (key == "mandatory_attributes") {
            cur_schema.mandatory_attributes = split_csv(val);
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [schema] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Feature) {
          if (key == "id") {
            cur_feat.feature_id = val;
          } else if (key == "feature_code") {
            cur_feat.feature_code = val;
          } else if (key == "geometry") {
            if (!parse_geometry_strict(val, cur_feat.geometry_type)) {
              error = "Line " + std::to_string(line_no) + ": invalid geometry '" + val + "'";
              return false;
            }
          } else if (key == "lat") {
            if (!parse_double_strict(val, cur_feat.lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid lat '" + val + "'";
              return false;
            }
          } else if (key == "lon") {
            if (!parse_double_strict(val, cur_feat.lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid lon '" + val + "'";
              return false;
            }
          } else if (key == "selected") {
            if (!parse_bool_strict(val, cur_feat.selected)) {
              error = "Line " + std::to_string(line_no) + ": invalid selected '" + val + "'";
              return false;
            }
          } else if (key == "attr") {
            const std::size_t bar = val.find('|');
            if (bar == std::string::npos) {
              error = "Line " + std::to_string(line_no) +
                      ": attr must be '<code>|<value>' or '<code>|<NO_VALUE>'";
              return false;
            }
            const std::string attr_code = trim_ws(val.substr(0, bar));
            const std::string attr_val = trim_ws(val.substr(bar + 1));
            if (attr_code.empty()) {
              error = "Line " + std::to_string(line_no) + ": empty attr code";
              return false;
            }
            IfAttributeEntry entry;
            entry.code = attr_code;
            if (attr_val == "<NO_VALUE>" || attr_val.empty()) {
              entry.has_value = false;
              entry.value.clear();
            } else {
              entry.has_value = true;
              entry.value = attr_val;
            }
            cur_feat.attributes.push_back(std::move(entry));
          } else if (key == "dropped_by_renderer") {
            if (!parse_bool_strict(val, cur_feat.dropped_by_renderer)) {
              error = "Line " + std::to_string(line_no) + ": invalid dropped_by_renderer '" + val + "'";
              return false;
            }
          } else if (key == "omits_quesmrk1_fallback") {
            if (!parse_bool_strict(val, cur_feat.omits_quesmrk1_fallback)) {
              error = "Line " + std::to_string(line_no) + ": invalid omits_quesmrk1_fallback '" + val + "'";
              return false;
            }
          } else if (key == "pick_shown_while_unselected") {
            if (!parse_bool_strict(val, cur_feat.pick_shown_while_unselected)) {
              error = "Line " + std::to_string(line_no) + ": invalid pick_shown_while_unselected '" + val + "'";
              return false;
            }
          } else if (key == "pick_retained_after_deselect") {
            if (!parse_bool_strict(val, cur_feat.pick_retained_after_deselect)) {
              error = "Line " + std::to_string(line_no) + ": invalid pick_retained_after_deselect '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [feature] key '" + key + "'";
            return false;
          }
        } else {
          error = "Line " + std::to_string(line_no) + ": key-value pair outside section";
          return false;
        }
      }
    }

    if (nl == std::string_view::npos) {
      break;
    }
    pos = nl + 1;
  }

  flush_section();
  return true;
}

bool load_invalid_features_file(const std::string& path, IfDataset& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Failed to open invalid-features INI file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_invalid_features_ini(oss.str(), out, error);
}

std::string format_invalid_features_summary(const InvalidFeaturesReport& report) {
  std::ostringstream oss;
  oss << "IHO S-164 §3.2 Invalid Features Report\n";
  oss << "dataset=" << report.dataset_name << "\n";
  oss << "verdict=" << if_verdict_name(report.verdict) << "\n";
  oss << "total_features=" << report.total_features << "\n";
  oss << "unrecognised_count=" << report.unrecognised_count << "\n";
  oss << "quesmrk1_fallback_count=" << report.quesmrk1_fallback_count << "\n";
  oss << "unknown_attr_feature_count=" << report.unknown_attr_feature_count << "\n";
  oss << "selected_pick_count=" << report.selected_pick_count << "\n";
  oss << "invalid_issues=" << report.invalid_count << "\n";
  oss << "warning_issues=" << report.warning_count << "\n";

  for (const auto& ev : report.evaluations) {
    oss << "feature=" << ev.feature_id
        << "|class=" << ev.feature_code
        << "|geom=" << if_geometry_type_name(ev.geometry_type)
        << "|recognised=" << (ev.recognised ? "true" : "false")
        << "|fallback=" << if_fallback_mode_name(ev.fallback_mode)
        << "|symbol=" << (ev.fallback_symbol.empty() ? "none" : ev.fallback_symbol)
        << "|known_attrs=" << ev.known_attr_count
        << "|unknown_attrs=" << ev.unknown_attr_count
        << "|missing_mandatory=" << ev.missing_mandatory_count
        << "|pick_visible=" << (ev.pick_report.visible ? "true" : "false");
    if (ev.pick_report.visible) {
      oss << "|pick_class=" << ev.pick_report.display_class;
    }
    oss << "\n";
  }

  for (const auto& iss : report.issues) {
    oss << "issue=" << (iss.severity == IfIssueSeverity::Invalid ? "Invalid" : "Warning")
        << "|" << iss.code
        << "|" << iss.subject
        << "|" << iss.message << "\n";
  }
  return oss.str();
}

} // namespace s100
