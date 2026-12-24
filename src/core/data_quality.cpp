#include "s100/data_quality.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>
#include <utility>

namespace s100 {
namespace {

std::string trim_copy(std::string_view s) {
  std::size_t start = 0;
  while (start < s.size() &&
         std::isspace(static_cast<unsigned char>(s[start]))) {
    ++start;
  }
  std::size_t end = s.size();
  while (end > start &&
         std::isspace(static_cast<unsigned char>(s[end - 1]))) {
    --end;
  }
  return std::string(s.substr(start, end - start));
}

std::string to_lower_ascii(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

std::string normalize_key(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    if (c == '_' || c == '-' || std::isspace(static_cast<unsigned char>(c))) continue;
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

bool parse_int_strict(std::string_view sv, int* out) {
  const std::string t = trim_copy(sv);
  if (t.empty()) return false;
  std::size_t idx = 0;
  try {
    const long long v = std::stoll(t, &idx, 10);
    if (idx != t.size()) return false;
    *out = static_cast<int>(v);
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_double_strict(std::string_view sv, double* out) {
  const std::string t = trim_copy(sv);
  if (t.empty()) return false;
  std::size_t idx = 0;
  try {
    const double v = std::stod(t, &idx);
    if (idx != t.size()) return false;
    *out = v;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_bool_strict(std::string_view sv, bool* out) {
  const std::string l = to_lower_ascii(trim_copy(sv));
  if (l == "true" || l == "1" || l == "yes") { *out = true; return true; }
  if (l == "false" || l == "0" || l == "no") { *out = false; return true; }
  return false;
}

bool parse_scope_level(std::string_view sv, DqScopeLevel* out) {
  const std::string k = normalize_key(sv);
  if (k == "dataset") { *out = DqScopeLevel::Dataset; return true; }
  if (k == "series") { *out = DqScopeLevel::Series; return true; }
  if (k == "feature") { *out = DqScopeLevel::Feature; return true; }
  if (k == "featuretype") { *out = DqScopeLevel::FeatureType; return true; }
  if (k == "attribute") { *out = DqScopeLevel::Attribute; return true; }
  if (k == "attributetype") { *out = DqScopeLevel::AttributeType; return true; }
  if (k == "tile") { *out = DqScopeLevel::Tile; return true; }
  if (k == "model") { *out = DqScopeLevel::Model; return true; }
  return false;
}

bool parse_eval_method(std::string_view sv, DqEvaluationMethodType* out) {
  const std::string k = normalize_key(sv);
  if (k.empty() || k == "unspecified") { *out = DqEvaluationMethodType::Unspecified; return true; }
  if (k == "directinternal") { *out = DqEvaluationMethodType::DirectInternal; return true; }
  if (k == "directexternal") { *out = DqEvaluationMethodType::DirectExternal; return true; }
  if (k == "indirect") { *out = DqEvaluationMethodType::Indirect; return true; }
  return false;
}

bool parse_result_kind(std::string_view sv, DqResultKind* out) {
  const std::string k = normalize_key(sv);
  if (k == "conformance" || k == "dqconformanceresult") {
    *out = DqResultKind::Conformance; return true;
  }
  if (k == "quantitative" || k == "dqquantitativeresult") {
    *out = DqResultKind::Quantitative; return true;
  }
  return false;
}

bool parse_threshold_op(std::string_view sv, DqThresholdOp* out) {
  const std::string t = trim_copy(sv);
  const std::string k = normalize_key(t);
  if (k.empty() || k == "none") { *out = DqThresholdOp::None; return true; }
  if (t == "<=" || k == "lessequal" || k == "le") { *out = DqThresholdOp::LessEqual; return true; }
  if (t == "<" || k == "less" || k == "lt") { *out = DqThresholdOp::Less; return true; }
  if (t == ">=" || k == "greaterequal" || k == "ge") { *out = DqThresholdOp::GreaterEqual; return true; }
  if (t == ">" || k == "greater" || k == "gt") { *out = DqThresholdOp::Greater; return true; }
  return false;
}

bool check_threshold(double v, DqThresholdOp op, double th) {
  switch (op) {
    case DqThresholdOp::None: return true;
    case DqThresholdOp::LessEqual: return v <= th;
    case DqThresholdOp::Less: return v < th;
    case DqThresholdOp::GreaterEqual: return v >= th;
    case DqThresholdOp::Greater: return v > th;
  }
  return true;
}

const char* verdict_to_str(DqVerdict v) {
  switch (v) {
    case DqVerdict::Conformant: return "CONFORMANT";
    case DqVerdict::Warning: return "WARNING";
    case DqVerdict::NonConformant: return "NON_CONFORMANT";
    case DqVerdict::Invalid: return "INVALID";
  }
  return "CONFORMANT";
}

const char* severity_to_str(DqIssueSeverity s) {
  switch (s) {
    case DqIssueSeverity::Invalid: return "INVALID";
    case DqIssueSeverity::NonConformant: return "NON_CONFORMANT";
    case DqIssueSeverity::Warning: return "WARNING";
  }
  return "INVALID";
}

const char* category_to_str(DqCategory c) {
  switch (c) {
    case DqCategory::Completeness: return "Completeness";
    case DqCategory::LogicalConsistency: return "LogicalConsistency";
    case DqCategory::PositionalAccuracy: return "PositionalAccuracy";
    case DqCategory::TemporalAccuracy: return "TemporalAccuracy";
    case DqCategory::ThematicAccuracy: return "ThematicAccuracy";
  }
  return "Completeness";
}

const char* element_type_to_str(DqElementType t) {
  switch (t) {
    case DqElementType::CompletenessCommission: return "DQ_CompletenessCommission";
    case DqElementType::CompletenessOmission: return "DQ_CompletenessOmission";
    case DqElementType::ConceptualConsistency: return "DQ_ConceptualConsistency";
    case DqElementType::DomainConsistency: return "DQ_DomainConsistency";
    case DqElementType::FormatConsistency: return "DQ_FormatConsistency";
    case DqElementType::TopologicalConsistency: return "DQ_TopologicalConsistency";
    case DqElementType::AbsoluteExternalPositionalAccuracy: return "DQ_AbsoluteExternalPositionalAccuracy";
    case DqElementType::RelativeInternalPositionalAccuracy: return "DQ_RelativeInternalPositionalAccuracy";
    case DqElementType::GriddedDataPositionalAccuracy: return "DQ_GriddedDataPositionalAccuracy";
    case DqElementType::AccuracyOfATimeMeasurement: return "DQ_AccuracyOfATimeMeasurement";
    case DqElementType::TemporalConsistency: return "DQ_TemporalConsistency";
    case DqElementType::TemporalValidity: return "DQ_TemporalValidity";
    case DqElementType::ThematicClassificationCorrectness: return "DQ_ThematicClassificationCorrectness";
    case DqElementType::NonQuantitativeAttributeAccuracy: return "DQ_NonQuantitativeAttributeAccuracy";
    case DqElementType::QuantitativeAttributeAccuracy: return "DQ_QuantitativeAttributeAccuracy";
  }
  return "DQ_CompletenessCommission";
}

bool is_digits(std::string_view s) {
  if (s.empty()) return false;
  for (char c : s) {
    if (!std::isdigit(static_cast<unsigned char>(c))) return false;
  }
  return true;
}

}  // namespace

DqCategory dq_category_of(DqElementType type) {
  switch (type) {
    case DqElementType::CompletenessCommission:
    case DqElementType::CompletenessOmission:
      return DqCategory::Completeness;
    case DqElementType::ConceptualConsistency:
    case DqElementType::DomainConsistency:
    case DqElementType::FormatConsistency:
    case DqElementType::TopologicalConsistency:
      return DqCategory::LogicalConsistency;
    case DqElementType::AbsoluteExternalPositionalAccuracy:
    case DqElementType::RelativeInternalPositionalAccuracy:
    case DqElementType::GriddedDataPositionalAccuracy:
      return DqCategory::PositionalAccuracy;
    case DqElementType::AccuracyOfATimeMeasurement:
    case DqElementType::TemporalConsistency:
    case DqElementType::TemporalValidity:
      return DqCategory::TemporalAccuracy;
    case DqElementType::ThematicClassificationCorrectness:
    case DqElementType::NonQuantitativeAttributeAccuracy:
    case DqElementType::QuantitativeAttributeAccuracy:
      return DqCategory::ThematicAccuracy;
  }
  return DqCategory::Completeness;
}

bool parse_dq_element_type(std::string_view name, DqElementType* out) {
  if (!out) return false;
  std::string k = normalize_key(name);
  if (k.size() >= 2 && k.substr(0, 2) == "dq") {
    k = k.substr(2);
  }
  if (k == "completenesscommission") { *out = DqElementType::CompletenessCommission; return true; }
  if (k == "completenessomission") { *out = DqElementType::CompletenessOmission; return true; }
  if (k == "conceptualconsistency" || k == "conceptualconsistancy") {
    *out = DqElementType::ConceptualConsistency; return true;
  }
  if (k == "domainconsistency" || k == "domainconsistancy") {
    *out = DqElementType::DomainConsistency; return true;
  }
  if (k == "formatconsistency" || k == "formatconsistancy") {
    *out = DqElementType::FormatConsistency; return true;
  }
  if (k == "topologicalconsistency" || k == "topologicalconsistancy") {
    *out = DqElementType::TopologicalConsistency; return true;
  }
  if (k == "absoluteexternalpositionalaccuracy") {
    *out = DqElementType::AbsoluteExternalPositionalAccuracy; return true;
  }
  if (k == "relativeinternalpositionalaccuracy") {
    *out = DqElementType::RelativeInternalPositionalAccuracy; return true;
  }
  if (k == "griddeddatapositionalaccuracy") {
    *out = DqElementType::GriddedDataPositionalAccuracy; return true;
  }
  if (k == "accuracyofatimemeasurement") {
    *out = DqElementType::AccuracyOfATimeMeasurement; return true;
  }
  if (k == "temporalconsistency" || k == "temporalconsistancy") {
    *out = DqElementType::TemporalConsistency; return true;
  }
  if (k == "temporalvalidity") { *out = DqElementType::TemporalValidity; return true; }
  if (k == "thematicclassificationcorrectness") {
    *out = DqElementType::ThematicClassificationCorrectness; return true;
  }
  if (k == "nonquantitativeattributeaccuracy") {
    *out = DqElementType::NonQuantitativeAttributeAccuracy; return true;
  }
  if (k == "quantitativeattributeaccuracy") {
    *out = DqElementType::QuantitativeAttributeAccuracy; return true;
  }
  return false;
}

bool is_valid_iso8601_datetime(std::string_view text) {
  // Accept YYYY-MM-DD or YYYY-MM-DDTHH:MM:SS[Z|±HH:MM]
  if (text.size() < 10) return false;
  if (!is_digits(text.substr(0, 4)) || text[4] != '-' ||
      !is_digits(text.substr(5, 2)) || text[7] != '-' ||
      !is_digits(text.substr(8, 2))) {
    return false;
  }
  const int month = std::stoi(std::string(text.substr(5, 2)));
  const int day = std::stoi(std::string(text.substr(8, 2)));
  if (month < 1 || month > 12 || day < 1 || day > 31) return false;
  if (text.size() == 10) return true;
  if (text[10] != 'T' && text[10] != 't') return false;
  if (text.size() < 19) return false;
  if (!is_digits(text.substr(11, 2)) || text[13] != ':' ||
      !is_digits(text.substr(14, 2)) || text[16] != ':' ||
      !is_digits(text.substr(17, 2))) {
    return false;
  }
  const int hour = std::stoi(std::string(text.substr(11, 2)));
  const int minute = std::stoi(std::string(text.substr(14, 2)));
  const int second = std::stoi(std::string(text.substr(17, 2)));
  if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 60) {
    return false;
  }
  if (text.size() == 19) return true;
  const std::string_view tz = text.substr(19);
  if (tz == "Z" || tz == "z") return true;
  if (tz.size() == 6 && (tz[0] == '+' || tz[0] == '-') &&
      is_digits(tz.substr(1, 2)) && tz[3] == ':' && is_digits(tz.substr(4, 2))) {
    const int tzh = std::stoi(std::string(tz.substr(1, 2)));
    const int tzm = std::stoi(std::string(tz.substr(4, 2)));
    return tzh >= 0 && tzh <= 23 && tzm >= 0 && tzm <= 59;
  }
  return false;
}

DataQualityReport evaluate_data_quality(const DataQualitySpec& spec) {
  DataQualityReport report;
  report.total_records = spec.records.size();

  auto add_issue = [&report](const std::string& rid, const std::string& eid,
                             const std::string& code, DqIssueSeverity sev,
                             const std::string& detail) {
    report.issues.push_back(DqAuditIssue{rid, eid, code, sev, detail});
    if (sev == DqIssueSeverity::Invalid) {
      ++report.invalid_issue_count;
    } else if (sev == DqIssueSeverity::NonConformant) {
      ++report.non_conformant_issue_count;
    } else {
      ++report.warning_issue_count;
    }
  };

  // Build parent map for §4c-3.2 hierarchy validation
  std::map<std::string, std::string> parent_map;
  for (const auto& rec : spec.records) {
    parent_map[rec.record_id] = rec.parent_id;
  }

  for (const auto& rec : spec.records) {
    // §4c-3.2 Hierarchy link & cycle check
    if (!rec.parent_id.empty()) {
      if (rec.parent_id == rec.record_id || parent_map.count(rec.parent_id) == 0) {
        add_issue(rec.record_id, "", "InvalidHierarchyLink", DqIssueSeverity::Invalid,
                  "parent_id '" + rec.parent_id + "' is missing or self-referential");
      } else {
        std::set<std::string> visited{rec.record_id};
        std::string cur = rec.parent_id;
        while (!cur.empty()) {
          if (!visited.insert(cur).second) {
            add_issue(rec.record_id, "", "InvalidHierarchyLink", DqIssueSeverity::Invalid,
                      "Hierarchy cycle detected via parent_id '" + cur + "'");
            break;
          }
          auto it = parent_map.find(cur);
          if (it == parent_map.end()) break;
          cur = it->second;
        }
      }
    }

    // ISO Lines 78-81: report or lineage required
    if (!rec.has_lineage && rec.elements.empty()) {
      add_issue(rec.record_id, "", "MissingReportAndLineage", DqIssueSeverity::Invalid,
                "DQ_DataQuality requires at least report (elements) or lineage");
    }

    // DQ_Scope level_description conditional warning
    if (rec.scope.level != DqScopeLevel::Dataset &&
        rec.scope.level != DqScopeLevel::Series &&
        trim_copy(rec.scope.level_description).empty()) {
      add_issue(rec.record_id, "", "MissingLevelDescription", DqIssueSeverity::Warning,
                "Scope level != Dataset/Series without level_description");
    }

    // LI_Lineage / LI_ProcessStep / LI_Source (ISO Lines 82-98)
    if (rec.has_lineage) {
      ++report.lineage_count;
      const bool stmt_empty = trim_copy(rec.lineage.statement).empty();
      if (stmt_empty && rec.lineage.process_steps.empty() && rec.lineage.sources.empty()) {
        add_issue(rec.record_id, "", "EmptyLineage", DqIssueSeverity::Invalid,
                  "LI_Lineage has empty statement, processSteps, and sources");
      } else if ((rec.scope.level == DqScopeLevel::Dataset ||
                  rec.scope.level == DqScopeLevel::Series) &&
                 stmt_empty) {
        add_issue(rec.record_id, "", "MissingLineageStatement", DqIssueSeverity::Invalid,
                  "Dataset/Series scope requires non-empty LI_Lineage.statement");
      }

      for (const auto& step : rec.lineage.process_steps) {
        if (trim_copy(step.description).empty()) {
          add_issue(rec.record_id, step.step_id, "MissingProcessStepDescription",
                    DqIssueSeverity::Invalid, "LI_ProcessStep.description is mandatory");
        }
        if (!step.date_time.empty() && !is_valid_iso8601_datetime(step.date_time)) {
          add_issue(rec.record_id, step.step_id, "InvalidDateTime",
                    DqIssueSeverity::Invalid, "Invalid ISO-8601 dateTime: " + step.date_time);
        }
      }

      for (const auto& src : rec.lineage.sources) {
        if (trim_copy(src.description).empty() && trim_copy(src.source_extent).empty()) {
          add_issue(rec.record_id, src.source_id, "IncompleteSource",
                    DqIssueSeverity::Invalid,
                    "LI_Source requires description or sourceExtent");
        }
        if (src.has_scale_denominator && src.scale_denominator <= 0) {
          add_issue(rec.record_id, src.source_id, "InvalidScaleDenominator",
                    DqIssueSeverity::Invalid,
                    "LI_Source.scaleDenominator must be > 0");
        }
      }
    }

    // Track per-record measure_identification conformance states for §4c-3.1 cross-element conflict
    std::map<std::string, std::pair<bool, bool>> measure_states; // id -> (has_pass, has_fail)

    for (const auto& el : rec.elements) {
      ++report.total_elements;
      bool el_invalid = false;
      bool el_non_conf = false;

      if (!el.date_time.empty() && !is_valid_iso8601_datetime(el.date_time)) {
        el_invalid = true;
        add_issue(rec.record_id, el.element_id, "InvalidDateTime",
                  DqIssueSeverity::Invalid, "Invalid element dateTime: " + el.date_time);
      }

      if (el.results.empty()) {
        el_invalid = true;
        add_issue(rec.record_id, el.element_id, "MissingResult",
                  DqIssueSeverity::Invalid, "DQ_Element requires 1..2 results");
      } else if (el.results.size() > 2) {
        el_invalid = true;
        add_issue(rec.record_id, el.element_id, "ResultCountExceeded",
                  DqIssueSeverity::Invalid, "DQ_Element allows at most 2 results");
      }

      bool has_conf = false;
      bool conf_pass = true;
      bool has_quant_thresh = false;
      bool quant_all_pass = true;
      std::string res_summary;

      for (const auto& res : el.results) {
        if (res.kind == DqResultKind::Conformance) {
          if (trim_copy(res.specification).empty() || trim_copy(res.explanation).empty()) {
            el_invalid = true;
            add_issue(rec.record_id, el.element_id, "IncompleteConformanceResult",
                      DqIssueSeverity::Invalid,
                      "DQ_ConformanceResult requires specification and explanation");
          } else {
            has_conf = true;
            conf_pass = res.pass;
            if (!res.pass) {
              el_non_conf = true;
              add_issue(rec.record_id, el.element_id, "NonConformant",
                        DqIssueSeverity::NonConformant,
                        "DQ_ConformanceResult pass=false: " + res.explanation);
            }
            if (!res_summary.empty()) res_summary += "; ";
            res_summary += (res.pass ? "PASS" : "FAIL");
          }
        } else {
          bool bad_vals = res.values.empty();
          for (double v : res.values) {
            if (!std::isfinite(v)) bad_vals = true;
          }
          if (trim_copy(res.value_type).empty() || trim_copy(res.value_unit).empty() || bad_vals) {
            el_invalid = true;
            add_issue(rec.record_id, el.element_id, "InvalidQuantitativeResult",
                      DqIssueSeverity::Invalid,
                      "DQ_QuantitativeResult requires valueType, valueUnit, and finite values");
          } else {
            bool this_pass = true;
            if (res.threshold_op != DqThresholdOp::None) {
              has_quant_thresh = true;
              for (double v : res.values) {
                if (!check_threshold(v, res.threshold_op, res.threshold)) {
                  this_pass = false;
                  quant_all_pass = false;
                }
              }
              if (!this_pass) {
                el_non_conf = true;
                add_issue(rec.record_id, el.element_id, "QuantitativeThresholdBreach",
                          DqIssueSeverity::NonConformant,
                          "Quantitative value breached threshold");
              }
            }
            if (!res_summary.empty()) res_summary += "; ";
            std::ostringstream vs;
            vs << std::fixed << std::setprecision(2) << res.values.front() << res.value_unit;
            res_summary += vs.str();
          }
        }
      }

      // §4c-3.1 within-element conformance vs quantitative threshold conflict
      if (has_conf && has_quant_thresh && (conf_pass != quant_all_pass)) {
        el_non_conf = true;
        add_issue(rec.record_id, el.element_id, "InconsistentQualityMeasure",
                  DqIssueSeverity::NonConformant,
                  "Conformance pass conflicts with quantitative threshold outcome");
      }

      DqVerdict el_status = DqVerdict::Conformant;
      if (el_invalid) {
        el_status = DqVerdict::Invalid;
      } else if (el_non_conf) {
        el_status = DqVerdict::NonConformant;
      }

      if (el_status == DqVerdict::Conformant) {
        ++report.conformant_element_count;
      } else {
        ++report.non_conformant_element_count;
      }

      if (!el.measure_identification.empty() && !el_invalid) {
        auto& st = measure_states[el.measure_identification];
        if (el_status == DqVerdict::Conformant) st.first = true;
        else st.second = true;
      }

      const std::string label =
          !el.name_of_measure.empty()
              ? el.name_of_measure
              : (!el.measure_identification.empty() ? el.measure_identification
                                                    : element_type_to_str(el.type));
      report.element_summaries.push_back(DqElementSummary{
          rec.record_id, el.element_id, dq_category_of(el.type), el.type,
          label, el_status, res_summary.empty() ? "-" : res_summary});
    }

    // §4c-3.1 cross-element conflict on same non-empty measure_identification within same record
    for (const auto& [mid, st] : measure_states) {
      if (st.first && st.second) {
        add_issue(rec.record_id, "", "InconsistentQualityMeasure",
                  DqIssueSeverity::NonConformant,
                  "Conflicting outcomes for measure_identification '" + mid + "'");
      }
    }
  }

  if (report.invalid_issue_count > 0) {
    report.verdict = DqVerdict::Invalid;
  } else if (report.non_conformant_issue_count > 0) {
    report.verdict = DqVerdict::NonConformant;
  } else if (report.warning_issue_count > 0) {
    report.verdict = DqVerdict::Warning;
  } else {
    report.verdict = DqVerdict::Conformant;
  }

  return report;
}

bool parse_data_quality_ini(std::string_view text,
                            DataQualitySpec* out,
                            std::string* error) {
  if (!out) {
    if (error) *error = "null output pointer";
    return false;
  }
  auto fail = [error](const std::string& msg) {
    if (error) *error = msg;
    return false;
  };

  struct RawSection {
    std::string kind;
    std::string id;
    std::map<std::string, std::string> kv;
  };
  std::vector<RawSection> sections;
  RawSection* cur = nullptr;

  std::size_t pos = 0;
  int line_no = 0;
  while (pos <= text.size()) {
    const std::size_t nl = text.find('\n', pos);
    std::string_view raw_line =
        (nl == std::string_view::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
    ++line_no;
    if (!raw_line.empty() && raw_line.back() == '\r') raw_line.remove_suffix(1);
    const std::string line = trim_copy(raw_line);
    if (!line.empty() && line[0] != '#' && line[0] != ';') {
      if (line.front() == '[' && line.back() == ']') {
        const std::string hdr = trim_copy(std::string_view(line).substr(1, line.size() - 2));
        const std::size_t dot = hdr.find('.');
        if (dot == std::string::npos || dot == 0 || dot + 1 >= hdr.size()) {
          return fail("line " + std::to_string(line_no) + ": invalid section [" + hdr + "]");
        }
        const std::string kind = hdr.substr(0, dot);
        const std::string id = hdr.substr(dot + 1);
        if (kind != "record" && kind != "step" && kind != "source" &&
            kind != "element" && kind != "result") {
          return fail("line " + std::to_string(line_no) + ": unknown section [" + hdr + "]");
        }
        sections.push_back(RawSection{kind, id, {}});
        cur = &sections.back();
      } else {
        if (!cur) return fail("line " + std::to_string(line_no) + ": key outside section");
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) return fail("line " + std::to_string(line_no) + ": missing '='");
        const std::string key = trim_copy(std::string_view(line).substr(0, eq));
        const std::string val = trim_copy(std::string_view(line).substr(eq + 1));
        if (key.empty()) return fail("line " + std::to_string(line_no) + ": empty key");
        cur->kv[key] = val;
      }
    }
    if (nl == std::string_view::npos) break;
    pos = nl + 1;
  }

  DataQualitySpec spec;
  std::map<std::string, std::size_t> rec_idx;
  std::map<std::string, std::pair<std::size_t, std::size_t>> el_idx;

  // Pass 1: [record.*]
  for (const auto& sec : sections) {
    if (sec.kind != "record") continue;
    if (rec_idx.count(sec.id) > 0) return fail("duplicate record id: " + sec.id);
    DqRecord rec;
    rec.record_id = sec.id;
    for (const auto& [k, v] : sec.kv) {
      if (k == "parent_id") rec.parent_id = v;
      else if (k == "scope_level") {
        if (!parse_scope_level(v, &rec.scope.level)) return fail("invalid scope_level: " + v);
      } else if (k == "level_description") rec.scope.level_description = v;
      else if (k == "extent") rec.scope.extent = v;
      else if (k == "has_lineage") {
        if (!parse_bool_strict(v, &rec.has_lineage)) return fail("invalid has_lineage: " + v);
      } else if (k == "lineage_statement") {
        rec.lineage.statement = v;
        if (!v.empty()) rec.has_lineage = true;
      } else return fail("unknown key in [record." + sec.id + "]: " + k);
    }
    rec_idx[sec.id] = spec.records.size();
    spec.records.push_back(std::move(rec));
  }

  if (spec.records.empty()) {
    return fail("at least one [record.<id>] section is required");
  }

  // Pass 2: [step.*], [source.*], [element.*]
  for (const auto& sec : sections) {
    if (sec.kind == "step") {
      auto rit = sec.kv.find("record");
      if (rit == sec.kv.end() || rec_idx.count(rit->second) == 0) {
        return fail("step." + sec.id + " references unknown record");
      }
      DqProcessStep st;
      st.step_id = sec.id;
      for (const auto& [k, v] : sec.kv) {
        if (k == "record") continue;
        else if (k == "description") st.description = v;
        else if (k == "rationale") st.rationale = v;
        else if (k == "date_time") st.date_time = v;
        else if (k == "processor") st.processor = v;
        else if (k == "source_ref") st.source_ref = v;
        else return fail("unknown key in [step." + sec.id + "]: " + k);
      }
      auto& r = spec.records[rec_idx[rit->second]];
      r.has_lineage = true;
      r.lineage.process_steps.push_back(std::move(st));
    } else if (sec.kind == "source") {
      auto rit = sec.kv.find("record");
      if (rit == sec.kv.end() || rec_idx.count(rit->second) == 0) {
        return fail("source." + sec.id + " references unknown record");
      }
      DqSource src;
      src.source_id = sec.id;
      for (const auto& [k, v] : sec.kv) {
        if (k == "record") continue;
        else if (k == "description") src.description = v;
        else if (k == "source_extent") src.source_extent = v;
        else if (k == "scale_denominator") {
          if (!parse_int_strict(v, &src.scale_denominator)) {
            return fail("invalid scale_denominator: " + v);
          }
          src.has_scale_denominator = true;
        } else if (k == "reference_system") src.reference_system = v;
        else if (k == "citation") src.citation = v;
        else if (k == "source_step_ref") src.source_step_ref = v;
        else return fail("unknown key in [source." + sec.id + "]: " + k);
      }
      auto& r = spec.records[rec_idx[rit->second]];
      r.has_lineage = true;
      r.lineage.sources.push_back(std::move(src));
    } else if (sec.kind == "element") {
      auto rit = sec.kv.find("record");
      if (rit == sec.kv.end() || rec_idx.count(rit->second) == 0) {
        return fail("element." + sec.id + " references unknown record");
      }
      if (el_idx.count(sec.id) > 0) return fail("duplicate element id: " + sec.id);
      DqElement el;
      el.element_id = sec.id;
      bool has_type = false;
      for (const auto& [k, v] : sec.kv) {
        if (k == "record") continue;
        else if (k == "type") {
          if (!parse_dq_element_type(v, &el.type)) return fail("invalid element type: " + v);
          has_type = true;
        } else if (k == "name_of_measure") el.name_of_measure = v;
        else if (k == "measure_identification") el.measure_identification = v;
        else if (k == "measure_description") el.measure_description = v;
        else if (k == "evaluation_method_type") {
          if (!parse_eval_method(v, &el.evaluation_method_type)) {
            return fail("invalid evaluation_method_type: " + v);
          }
        } else if (k == "evaluation_method_description") el.evaluation_method_description = v;
        else if (k == "evaluation_procedure") el.evaluation_procedure = v;
        else if (k == "date_time") el.date_time = v;
        else return fail("unknown key in [element." + sec.id + "]: " + k);
      }
      if (!has_type) return fail("element." + sec.id + " missing type");
      const std::size_t ri = rec_idx[rit->second];
      const std::size_t ei = spec.records[ri].elements.size();
      el_idx[sec.id] = {ri, ei};
      spec.records[ri].elements.push_back(std::move(el));
    }
  }

  // Pass 3: [result.*]
  for (const auto& sec : sections) {
    if (sec.kind != "result") continue;
    auto eit = sec.kv.find("element");
    if (eit == sec.kv.end() || el_idx.count(eit->second) == 0) {
      return fail("result." + sec.id + " references unknown element");
    }
    DqResult res;
    bool has_kind = false;
    for (const auto& [k, v] : sec.kv) {
      if (k == "element") continue;
      else if (k == "kind") {
        if (!parse_result_kind(v, &res.kind)) return fail("invalid result kind: " + v);
        has_kind = true;
      } else if (k == "specification") res.specification = v;
      else if (k == "explanation") res.explanation = v;
      else if (k == "pass") {
        if (!parse_bool_strict(v, &res.pass)) return fail("invalid pass: " + v);
      } else if (k == "value_type") res.value_type = v;
      else if (k == "value_unit") res.value_unit = v;
      else if (k == "values") {
        std::size_t p = 0;
        while (p <= v.size()) {
          const std::size_t c = v.find(',', p);
          const std::string_view part =
              (c == std::string::npos) ? std::string_view(v).substr(p)
                                       : std::string_view(v).substr(p, c - p);
          const std::string ts = trim_copy(part);
          if (!ts.empty()) {
            double dv = 0.0;
            if (!parse_double_strict(ts, &dv)) return fail("invalid value in values: " + ts);
            res.values.push_back(dv);
          }
          if (c == std::string::npos) break;
          p = c + 1;
        }
      } else if (k == "error_statistic") res.error_statistic = v;
      else if (k == "threshold_op") {
        if (!parse_threshold_op(v, &res.threshold_op)) {
          return fail("invalid threshold_op: " + v);
        }
      } else if (k == "threshold") {
        if (!parse_double_strict(v, &res.threshold)) return fail("invalid threshold: " + v);
      } else return fail("unknown key in [result." + sec.id + "]: " + k);
    }
    if (!has_kind) return fail("result." + sec.id + " missing kind");
    const auto [ri, ei] = el_idx[eit->second];
    spec.records[ri].elements[ei].results.push_back(std::move(res));
  }

  *out = std::move(spec);
  return true;
}

bool load_data_quality_spec(const std::filesystem::path& path,
                            DataQualitySpec* out,
                            std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    if (error) *error = "cannot open file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_data_quality_ini(oss.str(), out, error);
}

std::string format_data_quality_text(const DataQualityReport& report) {
  std::ostringstream oss;
  oss << "S-100 Part 4c Data Quality Report\n";
  oss << "verdict=" << verdict_to_str(report.verdict)
      << " records=" << report.total_records
      << " elements=" << report.total_elements
      << " lineage=" << report.lineage_count << "\n";
  oss << "conformant=" << report.conformant_element_count
      << " non_conformant=" << report.non_conformant_element_count
      << " invalid_issues=" << report.invalid_issue_count
      << " non_conformant_issues=" << report.non_conformant_issue_count
      << " warnings=" << report.warning_issue_count << "\n";
  for (const auto& es : report.element_summaries) {
    oss << "element " << es.record_id << "." << es.element_id
        << " cat=" << category_to_str(es.category)
        << " type=" << element_type_to_str(es.type)
        << " measure=" << es.measure_label
        << " result=" << es.result_summary
        << " status=" << verdict_to_str(es.status) << "\n";
  }
  for (const auto& iss : report.issues) {
    oss << "issue[" << severity_to_str(iss.severity) << "] "
        << iss.record_id;
    if (!iss.element_id.empty()) oss << "." << iss.element_id;
    oss << " " << iss.code << ": " << iss.detail << "\n";
  }
  return oss.str();
}

}  // namespace s100
