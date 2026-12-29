#include "s100/concept_data_dictionary.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

#define CHECK(cond)                                                              \
  do {                                                                           \
    if (!(cond)) {                                                               \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__,    \
                   #cond);                                                       \
      std::exit(1);                                                              \
    }                                                                            \
  } while (0)

namespace {

bool has_diag(const s100::ConceptDataDictionaryReport& r, const std::string& code,
              s100::CdIssueSeverity sev) {
  for (const auto& d : r.diagnostics) {
    if (d.code == code && d.severity == sev) return true;
  }
  return false;
}

s100::ConceptDataDictionarySpec make_valid_spec() {
  s100::ConceptDataDictionarySpec s;
  s.register_name = "IHO Hydrographic Data Dictionary";
  s.version = "5.2.0";

  s.concepts = {
      {1, "Depth Area", "Water area within depth range", "depthArea", "valid", ""},
      {2, "Dredged Area", "Dredged navigable area", "dredgedArea", "valid", ""},
      {3, "Nautical Information", "Supplementary marine info", "nauticalInformation", "valid", ""},
      {4, "Depth Value", "Vertical distance from datum", "depthValue", "valid", ""},
      {5, "Colour", "Visual colour code", "colour", "valid", ""},
      {6, "Red", "Red colour", "red", "valid", ""},
      {7, "External Code", "External dictionary codelist", "externalCode", "valid", ""},
      {8, "Inline Code", "Inline enumerated codelist", "inlineCode", "valid", ""},
      {9, "Inline Val", "Inline codelist literal", "inlineVal", "valid", ""},
      {10, "Depth Range", "Complex min/max depth", "depthRange", "valid", ""},
      {11, "Remark", "Free text remark", "remark", "valid", ""},
  };

  s.features = {
      {101, "Depth Area", "Water area", "DepthArea", s100::CdFeatureUseType::Geographic, {"DredgedArea"}, 1},
      {102, "Dredged Area", "Dredged area", "DredgedArea", s100::CdFeatureUseType::Geographic, {"DepthArea"}, 2},
  };

  s.informations = {
      {201, "Nautical Info", "Marine note", "NauticalInformation", {}, 3},
  };

  s100::CdSimpleAttribute sa_depth;
  sa_depth.item_identifier = 301;
  sa_depth.name = "Depth Value";
  sa_depth.definition = "Depth in metres";
  sa_depth.camel_case = "depthValue";
  sa_depth.concept_reference = 4;
  sa_depth.value_type = s100::CdAttributeValueType::Real;
  sa_depth.quantity_spec = s100::CdQuantitySpecification::Length;
  sa_depth.constraints.has_range = true;
  sa_depth.constraints.has_range_lower = true;
  sa_depth.constraints.range_lower = -10.0;
  sa_depth.constraints.has_range_upper = true;
  sa_depth.constraints.range_upper = 12000.0;
  sa_depth.constraints.has_precision = true;
  sa_depth.constraints.precision = 2;

  s100::CdSimpleAttribute sa_colour;
  sa_colour.item_identifier = 302;
  sa_colour.name = "Colour";
  sa_colour.definition = "Colour enumeration";
  sa_colour.camel_case = "colour";
  sa_colour.concept_reference = 5;
  sa_colour.value_type = s100::CdAttributeValueType::Enumeration;

  s100::CdSimpleAttribute sa_ext_cl;
  sa_ext_cl.item_identifier = 303;
  sa_ext_cl.name = "External Code";
  sa_ext_cl.definition = "External codelist";
  sa_ext_cl.camel_case = "externalCode";
  sa_ext_cl.concept_reference = 7;
  sa_ext_cl.value_type = s100::CdAttributeValueType::S100CodeList;
  sa_ext_cl.dictionary_reference = "https://registry.iho.int/codelists/ext";

  s100::CdSimpleAttribute sa_inline_cl;
  sa_inline_cl.item_identifier = 304;
  sa_inline_cl.name = "Inline Code";
  sa_inline_cl.definition = "Inline codelist";
  sa_inline_cl.camel_case = "inlineCode";
  sa_inline_cl.concept_reference = 8;
  sa_inline_cl.value_type = s100::CdAttributeValueType::S100CodeList;

  s100::CdSimpleAttribute sa_remark;
  sa_remark.item_identifier = 305;
  sa_remark.name = "Remark";
  sa_remark.definition = "Text note";
  sa_remark.camel_case = "remark";
  sa_remark.concept_reference = 11;
  sa_remark.value_type = s100::CdAttributeValueType::Text;
  sa_remark.constraints.has_string_length = true;
  sa_remark.constraints.string_length = 256;
  sa_remark.constraints.text_pattern = "[A-Za-z0-9 ]+";

  s.simple_attributes = {sa_depth, sa_colour, sa_ext_cl, sa_inline_cl, sa_remark};

  s100::CdComplexAttribute ca;
  ca.item_identifier = 401;
  ca.name = "Depth Range";
  ca.definition = "Depth bounds";
  ca.camel_case = "depthRange";
  ca.concept_reference = 10;
  ca.sub_attributes = {
      {"depthValue", 1, false, 1, false},
      {"remark", 0, true, 0, true},
  };
  s.complex_attributes = {ca};

  s.enumerated_values = {
      {501, "Red", "Red colour", 1, "colour", 6},
      {502, "Inline Val", "Inline literal", 1, "inlineCode", 9},
  };
  return s;
}

} // namespace

int main() {
  // 1. Full valid Concept + Data Dictionary Register
  {
    const auto spec = make_valid_spec();
    const auto rep = s100::evaluate_concept_data_dictionary(spec);
    CHECK(rep.verdict == s100::CdVerdict::Valid);
    CHECK(rep.concept_count == 11);
    CHECK(rep.feature_count == 2);
    CHECK(rep.information_count == 1);
    CHECK(rep.simple_attribute_count == 5);
    CHECK(rep.complex_attribute_count == 1);
    CHECK(rep.enumerated_value_count == 2);
    CHECK(rep.invalid_issue_count == 0);
    CHECK(rep.warning_issue_count == 0);
  }

  // 2. Missing register identity, duplicate concept ID, invalid/duplicate camelCase, unresolved concept ref, duplicate single-type registration (§2a-3.4), self/dangling distinction
  {
    auto spec = make_valid_spec();
    spec.register_name.clear();
    spec.concepts[1].item_identifier = 1; // duplicate concept id
    spec.concepts[2].camel_case = "Bad_Concept";
    spec.features[0].distinctions = {"DepthArea", "GhostFeature"}; // self + dangling
    spec.features[1].concept_reference = 1; // duplicate Feature registration for concept 1
    spec.informations[0].concept_reference = 999; // unresolved
    const auto rep = s100::evaluate_concept_data_dictionary(spec);
    CHECK(rep.verdict == s100::CdVerdict::Invalid);
    CHECK(has_diag(rep, "MissingRegisterIdentity", s100::CdIssueSeverity::Invalid));
    CHECK(has_diag(rep, "DuplicateConceptId", s100::CdIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidCamelCase", s100::CdIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidDistinctionReference", s100::CdIssueSeverity::Invalid));
    CHECK(has_diag(rep, "DuplicateConceptRegistration", s100::CdIssueSeverity::Invalid));
    CHECK(has_diag(rep, "UnresolvedConceptReference", s100::CdIssueSeverity::Invalid));
  }

  // 3. S100_CodeList XOR violations (both filled & both empty) + constraint/valueType mismatch + invalid constraint
  {
    auto spec = make_valid_spec();
    spec.simple_attributes[2].dictionary_reference.clear(); // externalCode now has neither
    spec.simple_attributes[3].dictionary_reference = "https://example.org/cl"; // inlineCode now has both
    spec.simple_attributes[0].constraints.has_string_length = true; // Real + stringLength -> mismatch
    spec.simple_attributes[0].constraints.string_length = 10;
    spec.simple_attributes[0].constraints.range_lower = 500.0;
    spec.simple_attributes[0].constraints.range_upper = 100.0; // lower > upper -> invalid constraint
    spec.simple_attributes[4].constraints.has_precision = true; // Text + precision -> mismatch
    const auto rep = s100::evaluate_concept_data_dictionary(spec);
    CHECK(rep.verdict == s100::CdVerdict::Invalid);
    CHECK(has_diag(rep, "CodeListXorViolation", s100::CdIssueSeverity::Invalid));
    CHECK(has_diag(rep, "ConstraintValueTypeMismatch", s100::CdIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidAttributeConstraint", s100::CdIssueSeverity::Invalid));
  }

  // 4. Cyclic ComplexAttribute + duplicate sub-attribute + invalid multiplicity + EnumeratedValue errors
  {
    auto spec = make_valid_spec();
    spec.concepts.push_back({12, "Cycle B", "Cycle B", "cycleB", "valid", ""});
    s100::CdComplexAttribute ca2;
    ca2.item_identifier = 402;
    ca2.name = "Cycle B";
    ca2.definition = "Cycle B";
    ca2.camel_case = "cycleB";
    ca2.concept_reference = 12;
    ca2.sub_attributes = {{"depthRange", 2, false, 1, false}}; // upper < lower + cycle
    spec.complex_attributes[0].sub_attributes.push_back({"cycleB", 0, false, 1, false});
    spec.complex_attributes[0].sub_attributes.push_back({"depthValue", 1, false, 1, false}); // duplicate sub
    spec.complex_attributes.push_back(ca2);

    spec.enumerated_values.push_back({503, "DupRed", "Dup code", 1, "colour", 6}); // duplicate numeric_code
    spec.enumerated_values.push_back({504, "BadTarget", "On text", 2, "remark", 11}); // text target
    const auto rep = s100::evaluate_concept_data_dictionary(spec);
    CHECK(rep.verdict == s100::CdVerdict::Invalid);
    CHECK(has_diag(rep, "CyclicComplexAttribute", s100::CdIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidComplexAttribute", s100::CdIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidMultiplicity", s100::CdIssueSeverity::Invalid));
    CHECK(has_diag(rep, "DuplicateEnumeratedNumericCode", s100::CdIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidEnumeratedValue", s100::CdIssueSeverity::Invalid));
  }

  // 5. Frozen Warnings: EmptyEnumerationDomain & SequentialNotApplicable -> Warning verdict
  {
    auto spec = make_valid_spec();
    spec.enumerated_values.erase(spec.enumerated_values.begin()); // remove Red so colour enum is empty
    spec.complex_attributes[0].sub_attributes[0].sequential = true; // upper == 1 with sequential
    const auto rep = s100::evaluate_concept_data_dictionary(spec);
    CHECK(rep.verdict == s100::CdVerdict::Warning);
    CHECK(rep.invalid_issue_count == 0);
    CHECK(rep.warning_issue_count == 2);
    CHECK(has_diag(rep, "EmptyEnumerationDomain", s100::CdIssueSeverity::Warning));
    CHECK(has_diag(rep, "SequentialNotApplicable", s100::CdIssueSeverity::Warning));
  }

  // 6. INI round-trip + deterministic format + invalid paths
  {
    const std::string ini =
        "[register]\n"
        "name=IHO GI Part 2a\n"
        "version=5.2.0\n"
        "[concept.1]\n"
        "name=Depth Area\n"
        "definition=Water area\n"
        "camel_case=depthArea\n"
        "[concept.2]\n"
        "name=Depth Value\n"
        "definition=Vertical depth\n"
        "camel_case=depthValue\n"
        "[concept.3]\n"
        "name=Depth Info\n"
        "definition=Complex depth\n"
        "camel_case=depthInfo\n"
        "[feature.DepthArea]\n"
        "name=Depth Area\n"
        "definition=Water area\n"
        "feature_use_type=geographic\n"
        "concept_reference=1\n"
        "[simple_attribute.depthValue]\n"
        "name=Depth Value\n"
        "definition=Depth in m\n"
        "concept_reference=2\n"
        "value_type=real\n"
        "quantity_spec=length\n"
        "range_lower=0.0\n"
        "range_upper=12000.0\n"
        "precision=2\n"
        "[complex_attribute.depthInfo]\n"
        "name=Depth Info\n"
        "definition=Complex depth\n"
        "concept_reference=3\n"
        "sub_attributes=depthValue:1..*:sequential\n";

    s100::ConceptDataDictionarySpec parsed;
    std::string err;
    CHECK(s100::parse_concept_data_dictionary_ini(ini, &parsed, &err));
    const auto rep = s100::evaluate_concept_data_dictionary(parsed);
    CHECK(rep.verdict == s100::CdVerdict::Valid);
    const std::string t1 = s100::format_concept_data_dictionary_text(rep);
    const std::string t2 = s100::format_concept_data_dictionary_text(rep);
    CHECK(t1 == t2);
    CHECK(t1.find("verdict=Valid") != std::string::npos);
    CHECK(t1.find("concepts=3") != std::string::npos);

    s100::ConceptDataDictionarySpec bad;
    CHECK(!s100::parse_concept_data_dictionary_ini("[bogus]\na=b\n", &bad, &err));
    CHECK(!err.empty());
    CHECK(!s100::parse_concept_data_dictionary_ini("[concept.xyz]\nname=x\n", &bad, &err));
    CHECK(!s100::load_concept_data_dictionary_file("/nonexistent/cd.ini", &bad, &err));
  }

  std::printf("s100_concept_data_dictionary: ALL CHECKS PASSED\n");
  return 0;
}
