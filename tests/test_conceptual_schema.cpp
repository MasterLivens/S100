#include "s100/conceptual_schema.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

#define CHECK(cond)                                                               \
  do {                                                                            \
    if (!(cond)) {                                                                \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__,     \
                   #cond);                                                        \
      std::exit(1);                                                               \
    }                                                                             \
  } while (0)

namespace {

bool has_diag(const s100::ConceptualSchemaReport& r, const std::string& code) {
  for (const auto& d : r.diagnostics) {
    if (d.code == code) return true;
  }
  return false;
}

} // namespace

int main() {
  // 1) Table 1-2 primitives (incl. leap year Date, Time tz, DateTime no-mix, S100_TruncatedDate)
  CHECK(s100::validate_csl_primitive(s100::CslPrimitiveType::Integer, "-42"));
  CHECK(!s100::validate_csl_primitive(s100::CslPrimitiveType::Integer, "3.14"));
  CHECK(s100::validate_csl_primitive(s100::CslPrimitiveType::PositiveInteger, "1"));
  CHECK(!s100::validate_csl_primitive(s100::CslPrimitiveType::PositiveInteger, "0"));
  CHECK(s100::validate_csl_primitive(s100::CslPrimitiveType::NonNegativeInteger, "0"));
  CHECK(!s100::validate_csl_primitive(s100::CslPrimitiveType::NonNegativeInteger, "-1"));
  CHECK(s100::validate_csl_primitive(s100::CslPrimitiveType::Real, "-1.25e-3"));
  CHECK(!s100::validate_csl_primitive(s100::CslPrimitiveType::Real, "NaN"));
  CHECK(s100::validate_csl_primitive(s100::CslPrimitiveType::Boolean, "true"));
  CHECK(!s100::validate_csl_primitive(s100::CslPrimitiveType::Boolean, "1"));
  CHECK(s100::validate_csl_primitive(s100::CslPrimitiveType::Date, "20240229"));
  CHECK(s100::validate_csl_primitive(s100::CslPrimitiveType::Date, "2024-02-29"));
  CHECK(!s100::validate_csl_primitive(s100::CslPrimitiveType::Date, "20250229"));
  CHECK(!s100::validate_csl_primitive(s100::CslPrimitiveType::Date, "20241301"));
  CHECK(s100::validate_csl_primitive(s100::CslPrimitiveType::Time, "123045Z"));
  CHECK(s100::validate_csl_primitive(s100::CslPrimitiveType::Time, "12:30:45+08:00"));
  CHECK(!s100::validate_csl_primitive(s100::CslPrimitiveType::Time, "25:00:00Z"));
  CHECK(s100::validate_csl_primitive(s100::CslPrimitiveType::DateTime, "2024-02-29T12:30:45Z"));
  CHECK(!s100::validate_csl_primitive(s100::CslPrimitiveType::DateTime, "20240229T12:30:45Z")); // mixed
  CHECK(s100::validate_csl_primitive(s100::CslPrimitiveType::TruncatedDate, "----1217"));
  CHECK(s100::validate_csl_primitive(s100::CslPrimitiveType::TruncatedDate, "1950----"));
  CHECK(s100::validate_csl_primitive(s100::CslPrimitiveType::TruncatedDate, "----0229"));
  CHECK(s100::validate_csl_primitive(s100::CslPrimitiveType::TruncatedDate, "--12-17"));
  CHECK(!s100::validate_csl_primitive(s100::CslPrimitiveType::TruncatedDate, "--------"));
  CHECK(!s100::validate_csl_primitive(s100::CslPrimitiveType::TruncatedDate, "----0230"));

  // 2) Table 1-4 derived types & RFC 8089 support file mapping
  CHECK(s100::validate_csl_derived(s100::CslDerivedType::Uri, "https://registry.iho.int/s100"));
  CHECK(s100::validate_csl_derived(s100::CslDerivedType::Url, "https://iho.int/doc.pdf"));
  CHECK(!s100::validate_csl_derived(s100::CslDerivedType::Url, "mailto:test@example.com"));
  CHECK(s100::validate_csl_derived(s100::CslDerivedType::Urn, "urn:iho:s100:part1:v5.2"));
  CHECK(!s100::validate_csl_derived(s100::CslDerivedType::Urn, "urn:-bad:nss"));
  std::string rel;
  CHECK(s100::resolve_support_file_uri("file:/CABLES01.TXT", &rel));
  CHECK(rel == "SUPPORT_FILES/CABLES01.TXT");
  CHECK(!s100::resolve_support_file_uri("file:/../secret.txt", &rel));

  // 3) All 8 S100_IntervalType closures & endpoint membership
  {
    s100::CslNumericRange r{"R", s100::CslIntervalType::OpenInterval, true, 0.0, true, 10.0};
    CHECK(!s100::interval_contains(r, 0.0) && s100::interval_contains(r, 5.0) && !s100::interval_contains(r, 10.0));
    r.closure = s100::CslIntervalType::GeLtInterval;
    CHECK(s100::interval_contains(r, 0.0) && !s100::interval_contains(r, 10.0));
    r.closure = s100::CslIntervalType::GtLeInterval;
    CHECK(!s100::interval_contains(r, 0.0) && s100::interval_contains(r, 10.0));
    r.closure = s100::CslIntervalType::ClosedInterval;
    CHECK(s100::interval_contains(r, 0.0) && s100::interval_contains(r, 10.0));
    r.closure = s100::CslIntervalType::GtSemiInterval;
    r.has_upper = false;
    CHECK(!s100::interval_contains(r, 0.0) && s100::interval_contains(r, 999.0));
    r.closure = s100::CslIntervalType::GeSemiInterval;
    CHECK(s100::interval_contains(r, 0.0) && !s100::interval_contains(r, -0.1));
    r.closure = s100::CslIntervalType::LtSemiInterval;
    r.has_lower = false;
    r.has_upper = true;
    r.upper = 10.0;
    CHECK(s100::interval_contains(r, -999.0) && !s100::interval_contains(r, 10.0));
    r.closure = s100::CslIntervalType::LeSemiInterval;
    CHECK(s100::interval_contains(r, 10.0) && !s100::interval_contains(r, 10.1));
  }

  // 4) Valid full Part 1 INI -> Valid, plus Warning-only UML cases -> Warning
  {
    const std::string ini = R"INI(
[schema]
package_name = S100_Part1_Profile
version = 5.2.0

[sample.D1]
type = Date
literal = 2024-02-29

[sample.SF1]
type = SupportFileUri
literal = file:/CABLES01.TXT

[range.DEPTH_BAND]
closure = closedInterval
lower = 0.0
upper = 20.0

[measure.LEN1]
kind = Length
value = 12.5
uom_name = metre
uom_symbol = m

[indeterminate_date.ID1]
position = after
value = ----1217

[instant.TI1]
date = 20240229
time = 120000Z

[period.TP1]
closure = closedInterval
begin_date = 20240101
end_date = 20241231

[class.NavBase]
stereotype = Type

[attribute.NavBase.idCode]
type = CharacterString
visibility = public
multiplicity = 1..1

[class.NavEnum]
stereotype = Enumeration
literals = day, dusk, night

[class.NavDict]
stereotype = Codelist
codelist_type = closedDictionary
codelist_uri = https://registry.iho.int/codelists/nav

[association.NavLink]
kind = composition
has_direction = true
ends = NavBase:owner:0..1:container; NavBase:part:0..*
)INI";

    s100::ConceptualSchemaSpec spec;
    std::string err;
    CHECK(s100::parse_conceptual_schema_ini(ini, &spec, &err));
    const auto r = s100::evaluate_conceptual_schema(spec);
    CHECK(r.verdict == s100::CslVerdict::Valid);
    CHECK(r.invalid_issue_count == 0);
    CHECK(r.warning_issue_count == 0);

    const std::string t1 = s100::format_conceptual_schema_text(r);
    const std::string t2 = s100::format_conceptual_schema_text(r);
    CHECK(t1 == t2);
    CHECK(t1.find("Verdict: VALID") != std::string::npos);

    // Add Warning-only UML profile traits: operations, multiple inheritance, non-public attr, N-ary assoc
    spec.classes[0].has_operations = true;
    spec.classes[0].super_classes = {"A", "B"};
    spec.classes[0].attributes[0].visibility = s100::CslVisibility::Private;
    spec.associations[0].ends.push_back({"NavBase", "extra", {0, false, 1}, false});
    const auto rw = s100::evaluate_conceptual_schema(spec);
    CHECK(rw.verdict == s100::CslVerdict::Warning);
    CHECK(has_diag(rw, "ClassHasOperations"));
    CHECK(has_diag(rw, "MultipleInheritanceWarning"));
    CHECK(has_diag(rw, "NonPublicAttributeWarning"));
    CHECK(has_diag(rw, "NaryAssociationWarning"));
  }

  // 5) Negative checks covering all Invalid diagnostics
  {
    s100::ConceptualSchemaSpec bad;
    // MissingPackageIdentity
    bad.value_samples = {
        {"S_P", false, s100::CslPrimitiveType::Date, s100::CslDerivedType::Uri, "20250229"},
        {"S_D", true, s100::CslPrimitiveType::Date, s100::CslDerivedType::SupportFileUri, "file:/../evil.txt"}};
    bad.ranges = {{"R_SINGLE_OPEN", s100::CslIntervalType::OpenInterval, true, 5.0, true, 5.0}};
    bad.measures = {{"M_BAD", "Length", 1.0, {"", "", ""}}};
    bad.indeterminate_dates = {{"ID_BAD", s100::CslIndeterminatePosition::Unspecified, "--------"}};
    bad.instants = {{"TI_BAD", "", "", ""}};
    bad.periods = {{"TP_BAD", s100::CslIntervalType::OpenInterval, true, {"", "20240101", "", ""}, true, {"", "20240101", "", ""}}};

    s100::CslClassDef base;
    base.name = "Base";
    base.attributes = {{"dupName", "Integer", s100::CslVisibility::Public, false, false, false, "", {0, false, 1}}};
    s100::CslClassDef child;
    child.name = "Child";
    child.super_classes = {"Base"};
    child.attributes = {
        {"noType", "", s100::CslVisibility::Public, false, true, true, "", {0, false, 1}},
        {"dupName", "Integer", s100::CslVisibility::Public, false, false, false, "", {3, false, 1}}};
    s100::CslClassDef bad_enum;
    bad_enum.name = "BadEnum";
    bad_enum.stereotype = s100::CslStereotype::Enumeration;
    bad_enum.literals = {"a", "a"};
    s100::CslClassDef bad_cl;
    bad_cl.name = "BadCL";
    bad_cl.stereotype = s100::CslStereotype::Codelist;
    bad_cl.codelist_type = s100::CslCodelistType::ClosedDictionary;
    bad_cl.codelist_uri = "";
    bad.classes = {base, child, bad_enum, bad_cl};

    s100::CslAssociationDef bad_as;
    bad_as.name = "BadComp";
    bad_as.kind = s100::CslAssociationKind::Composition;
    bad_as.ends = {{"Base", "owner", {0, false, 2}, true}, {"Child", "part", {0, true, 0}, false}};
    bad.associations = {bad_as};

    const auto rb = s100::evaluate_conceptual_schema(bad);
    CHECK(rb.verdict == s100::CslVerdict::Invalid);
    CHECK(has_diag(rb, "MissingPackageIdentity"));
    CHECK(has_diag(rb, "InvalidPrimitiveLiteral"));
    CHECK(has_diag(rb, "InvalidDerivedLiteral"));
    CHECK(has_diag(rb, "InvalidNumericRange"));
    CHECK(has_diag(rb, "InvalidMeasure"));
    CHECK(has_diag(rb, "InvalidIndeterminateDate"));
    CHECK(has_diag(rb, "InvalidTmInstant"));
    CHECK(has_diag(rb, "InvalidTmPeriod"));
    CHECK(has_diag(rb, "MissingAttributeType"));
    CHECK(has_diag(rb, "ReadOnlyMissingInitialValue"));
    CHECK(has_diag(rb, "OrderedMultiplicityInvalid"));
    CHECK(has_diag(rb, "DuplicateAttributeName"));
    CHECK(has_diag(rb, "InvalidMultiplicity"));
    CHECK(has_diag(rb, "InvalidEnumerationLiterals"));
    CHECK(has_diag(rb, "InvalidCodelistProfile"));
    CHECK(has_diag(rb, "InvalidAssociationProfile"));
  }

  // 6) Invalid INI & missing file
  {
    s100::ConceptualSchemaSpec spec;
    std::string err;
    CHECK(!s100::parse_conceptual_schema_ini("[unknown]\nx=1\n", &spec, &err));
    CHECK(!err.empty());
    err.clear();
    CHECK(!s100::load_conceptual_schema_file("/nonexistent/part1.ini", &spec, &err));
    CHECK(!err.empty());
  }

  std::printf("s100_conceptual_schema: ALL CHECKS PASSED\n");
  return 0;
}
