#include "s100/data_quality.hpp"

#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

#define CHECK(cond)                                                               \
  do {                                                                            \
    if (!(cond)) {                                                                \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__,     \
                   #cond);                                                        \
      return 1;                                                                   \
    }                                                                             \
  } while (0)

namespace {

bool has_issue_code(const s100::DataQualityReport& r, const char* code) {
  for (const auto& i : r.issues) {
    if (i.code == code) return true;
  }
  return false;
}

}  // namespace

int main() {
  // 1. All 15 Appendix 4c-C subclasses + Consistancy spelling aliases + category mapping
  {
    const std::pair<const char*, s100::DqCategory> cases[] = {
        {"DQ_CompletenessCommission", s100::DqCategory::Completeness},
        {"DQ_CompletenessOmission", s100::DqCategory::Completeness},
        {"DQ_ConceptualConsistency", s100::DqCategory::LogicalConsistency},
        {"DQ_ConceptualConsistancy", s100::DqCategory::LogicalConsistency},
        {"DQ_DomainConsistency", s100::DqCategory::LogicalConsistency},
        {"DQ_DomainConsistancy", s100::DqCategory::LogicalConsistency},
        {"DQ_FormatConsistency", s100::DqCategory::LogicalConsistency},
        {"DQ_FormatConsistancy", s100::DqCategory::LogicalConsistency},
        {"DQ_TopologicalConsistency", s100::DqCategory::LogicalConsistency},
        {"DQ_AbsoluteExternalPositionalAccuracy", s100::DqCategory::PositionalAccuracy},
        {"DQ_RelativeInternalPositionalAccuracy", s100::DqCategory::PositionalAccuracy},
        {"DQ_GriddedDataPositionalAccuracy", s100::DqCategory::PositionalAccuracy},
        {"DQ_AccuracyOfATimeMeasurement", s100::DqCategory::TemporalAccuracy},
        {"DQ_TemporalConsistency", s100::DqCategory::TemporalAccuracy},
        {"DQ_TemporalConsistancy", s100::DqCategory::TemporalAccuracy},
        {"DQ_TemporalValidity", s100::DqCategory::TemporalAccuracy},
        {"DQ_ThematicClassificationCorrectness", s100::DqCategory::ThematicAccuracy},
        {"DQ_NonQuantitativeAttributeAccuracy", s100::DqCategory::ThematicAccuracy},
        {"DQ_QuantitativeAttributeAccuracy", s100::DqCategory::ThematicAccuracy},
    };
    for (const auto& [name, cat] : cases) {
      s100::DqElementType et;
      CHECK(s100::parse_dq_element_type(name, &et));
      CHECK(s100::dq_category_of(et) == cat);
    }
    s100::DqElementType bad;
    CHECK(!s100::parse_dq_element_type("DQ_NotARealClass", &bad));
  }

  // 2. ISO-8601 datetime checks
  CHECK(s100::is_valid_iso8601_datetime("2026-12-24"));
  CHECK(s100::is_valid_iso8601_datetime("2026-12-24T17:20:00Z"));
  CHECK(s100::is_valid_iso8601_datetime("2026-12-24T17:20:00+08:00"));
  CHECK(!s100::is_valid_iso8601_datetime("24-12-2026"));
  CHECK(!s100::is_valid_iso8601_datetime("2026-13-01T00:00:00Z"));

  // 3. Conformant baseline + lineage + parent hierarchy
  {
    s100::DataQualitySpec spec;
    s100::DqRecord parent;
    parent.record_id = "series_root";
    parent.scope.level = s100::DqScopeLevel::Series;
    parent.has_lineage = true;
    parent.lineage.statement = "Compiled from official HO multibeam surveys.";
    parent.lineage.process_steps.push_back(
        {"ps1", "Multibeam gridding", "S-44 Order 1a", "2026-10-01T08:00:00Z", "HO", "src1"});
    parent.lineage.sources.push_back(
        {"src1", "MBES Survey 2026", "101AA00DS0008", 25000, true, "WGS84", "HO-2026", ""});

    s100::DqRecord child;
    child.record_id = "ds_101";
    child.parent_id = "series_root";
    child.scope.level = s100::DqScopeLevel::Dataset;
    s100::DqElement el;
    el.element_id = "e1";
    el.type = s100::DqElementType::AbsoluteExternalPositionalAccuracy;
    el.name_of_measure = "CE95 Horizontal";
    el.measure_identification = "IHO-POS-01";
    s100::DqResult rc;
    rc.kind = s100::DqResultKind::Conformance;
    rc.specification = "IHO S-44 Ed 6.1";
    rc.explanation = "Meets Order 1a horizontal accuracy.";
    rc.pass = true;
    s100::DqResult rq;
    rq.kind = s100::DqResultKind::Quantitative;
    rq.value_type = "Real";
    rq.value_unit = "m";
    rq.values = {1.25};
    rq.error_statistic = "CE95";
    rq.threshold_op = s100::DqThresholdOp::LessEqual;
    rq.threshold = 2.0;
    el.results = {rc, rq};
    child.elements.push_back(el);

    spec.records = {parent, child};
    const auto r = s100::evaluate_data_quality(spec);
    CHECK(r.verdict == s100::DqVerdict::Conformant);
    CHECK(r.total_records == 2);
    CHECK(r.total_elements == 1);
    CHECK(r.lineage_count == 1);
    CHECK(r.conformant_element_count == 1);
    CHECK(r.invalid_issue_count == 0);
    CHECK(r.non_conformant_issue_count == 0);
    CHECK(r.warning_issue_count == 0);
    const std::string txt = s100::format_data_quality_text(r);
    CHECK(txt.find("verdict=CONFORMANT") != std::string::npos);
    CHECK(txt.find("CE95 Horizontal") != std::string::npos);
  }

  // 4. Warning verdict: non-Dataset/Series without level_description
  {
    s100::DataQualitySpec spec;
    s100::DqRecord rec;
    rec.record_id = "feat_rec";
    rec.scope.level = s100::DqScopeLevel::Feature;
    s100::DqElement el;
    el.element_id = "e1";
    el.type = s100::DqElementType::DomainConsistency;
    el.results.push_back({s100::DqResultKind::Conformance, "S-101 FC", "All enums valid", true});
    rec.elements.push_back(el);
    spec.records.push_back(rec);

    const auto r = s100::evaluate_data_quality(spec);
    CHECK(r.verdict == s100::DqVerdict::Warning);
    CHECK(r.warning_issue_count == 1);
    CHECK(has_issue_code(r, "MissingLevelDescription"));
  }

  // 5. §4c-3.1 InconsistentQualityMeasure (within-element & cross-element) + threshold breach
  {
    s100::DataQualitySpec spec;
    s100::DqRecord rec;
    rec.record_id = "r_conflict";
    rec.scope.level = s100::DqScopeLevel::Dataset;

    // Within-element conflict: pass=true vs quantitative breach 3.5 > 2.0
    s100::DqElement e1;
    e1.element_id = "e1";
    e1.type = s100::DqElementType::AbsoluteExternalPositionalAccuracy;
    e1.measure_identification = "M-100";
    e1.results.push_back({s100::DqResultKind::Conformance, "S-44", "Claimed pass", true});
    s100::DqResult q1;
    q1.kind = s100::DqResultKind::Quantitative;
    q1.value_type = "Real";
    q1.value_unit = "m";
    q1.values = {3.5};
    q1.threshold_op = s100::DqThresholdOp::LessEqual;
    q1.threshold = 2.0;
    e1.results.push_back(q1);

    // Cross-element conflict on same measure_identification M-200
    s100::DqElement e2;
    e2.element_id = "e2";
    e2.type = s100::DqElementType::TopologicalConsistency;
    e2.measure_identification = "M-200";
    e2.results.push_back({s100::DqResultKind::Conformance, "S-101", "OK", true});

    s100::DqElement e3;
    e3.element_id = "e3";
    e3.type = s100::DqElementType::TopologicalConsistency;
    e3.measure_identification = "M-200";
    e3.results.push_back({s100::DqResultKind::Conformance, "S-101", "Failed", false});

    rec.elements = {e1, e2, e3};
    spec.records.push_back(rec);

    const auto r = s100::evaluate_data_quality(spec);
    CHECK(r.verdict == s100::DqVerdict::NonConformant);
    CHECK(r.invalid_issue_count == 0);
    CHECK(has_issue_code(r, "QuantitativeThresholdBreach"));
    CHECK(has_issue_code(r, "InconsistentQualityMeasure"));
    CHECK(has_issue_code(r, "NonConformant"));
  }

  // 6. Invalid structural rules: MissingReportAndLineage, cycle, EmptyLineage,
  //    MissingLineageStatement, MissingProcessStepDescription, InvalidDateTime,
  //    IncompleteSource, InvalidScaleDenominator, MissingResult, ResultCountExceeded,
  //    IncompleteConformanceResult, InvalidQuantitativeResult
  {
    s100::DataQualitySpec spec;
    s100::DqRecord r1;
    r1.record_id = "r1";
    r1.parent_id = "r2";  // cycle r1 <-> r2
    s100::DqRecord r2;
    r2.record_id = "r2";
    r2.parent_id = "r1";
    r2.scope.level = s100::DqScopeLevel::Dataset;
    r2.has_lineage = true;
    r2.lineage.process_steps.push_back({"st1", "", "", "bad-date", "", ""});
    r2.lineage.sources.push_back({"src1", "", "", -500, true, "", "", ""});

    s100::DqElement e_empty;
    e_empty.element_id = "e_empty";
    s100::DqElement e_many;
    e_many.element_id = "e_many";
    e_many.results.resize(3);
    s100::DqElement e_bad_q;
    e_bad_q.element_id = "e_bad_q";
    s100::DqResult rq;
    rq.kind = s100::DqResultKind::Quantitative;
    rq.value_type = "Real";
    rq.value_unit = "m";
    rq.values = {std::numeric_limits<double>::quiet_NaN()};
    e_bad_q.results.push_back(rq);
    r2.elements = {e_empty, e_many, e_bad_q};

    s100::DqRecord r3;
    r3.record_id = "r3";
    r3.has_lineage = true;  // EmptyLineage

    spec.records = {r1, r2, r3};
    const auto r = s100::evaluate_data_quality(spec);
    CHECK(r.verdict == s100::DqVerdict::Invalid);
    CHECK(has_issue_code(r, "MissingReportAndLineage"));
    CHECK(has_issue_code(r, "InvalidHierarchyLink"));
    CHECK(has_issue_code(r, "EmptyLineage"));
    CHECK(has_issue_code(r, "MissingLineageStatement"));
    CHECK(has_issue_code(r, "MissingProcessStepDescription"));
    CHECK(has_issue_code(r, "InvalidDateTime"));
    CHECK(has_issue_code(r, "IncompleteSource"));
    CHECK(has_issue_code(r, "InvalidScaleDenominator"));
    CHECK(has_issue_code(r, "MissingResult"));
    CHECK(has_issue_code(r, "ResultCountExceeded"));
    CHECK(has_issue_code(r, "IncompleteConformanceResult"));
    CHECK(has_issue_code(r, "InvalidQuantitativeResult"));
  }

  // 7. INI parsing valid & invalid paths
  {
    const std::string ini = R"(
[record.ds1]
scope_level = Dataset
lineage_statement = Official S-101 hydrographic compilation.

[step.ps1]
record = ds1
description = Sounding validation
date_time = 2026-12-01T12:00:00Z

[source.s1]
record = ds1
description = Survey 2026
scale_denominator = 20000

[element.e1]
record = ds1
type = DQ_ConceptualConsistancy
name_of_measure = SchemaCheck
measure_identification = IHO-LC-01
evaluation_method_type = DirectInternal

[result.r1]
element = e1
kind = Conformance
specification = S-101 2.0.0
explanation = All features conform to FC
pass = true
)";
    s100::DataQualitySpec spec;
    std::string err;
    CHECK(s100::parse_data_quality_ini(ini, &spec, &err));
    const auto r = s100::evaluate_data_quality(spec);
    CHECK(r.verdict == s100::DqVerdict::Conformant);

    CHECK(!s100::parse_data_quality_ini("[bogus.x]\na=1\n", &spec, &err));
    CHECK(!s100::parse_data_quality_ini("[record.r1]\nscope_level=NotALevel\n", &spec, &err));
    CHECK(!s100::parse_data_quality_ini("[record.r1]\n[element.e1]\nrecord=missing\ntype=DQ_DomainConsistency\n", &spec, &err));
    CHECK(!s100::load_data_quality_spec("/nonexistent/dq_spec.ini", &spec, &err));
  }

  std::printf("s100_data_quality: ALL CHECKS PASSED\n");
  return 0;
}
