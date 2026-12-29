#include "s100/gfm.hpp"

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

bool has_diag(const s100::GfmReport& r, const std::string& code) {
  for (const auto& d : r.diagnostics) {
    if (d.code == code) return true;
  }
  return false;
}

} // namespace

int main() {
  // 1) Table 3-18 "other: [something]" exact positive & negative cases
  CHECK(s100::is_valid_gfm_other_encoding("other: loxodromic"));
  CHECK(s100::is_valid_gfm_other_encoding("other: German Shipping Regulations"));
  CHECK(s100::is_valid_gfm_other_encoding("other: 287"));
  CHECK(!s100::is_valid_gfm_other_encoding("loxodromic"));
  CHECK(!s100::is_valid_gfm_other_encoding("other:"));
  CHECK(!s100::is_valid_gfm_other_encoding("other: "));
  CHECK(!s100::is_valid_gfm_other_encoding("other:  two spaces"));
  CHECK(!s100::is_valid_gfm_other_encoding("other: two  spaces"));
  CHECK(!s100::is_valid_gfm_other_encoding("other: trailing "));
  CHECK(!s100::is_valid_gfm_other_encoding("other: Strasse-1"));
  CHECK(!s100::is_valid_gfm_other_encoding("other: a, b"));
  CHECK(!s100::is_valid_gfm_other_encoding("other: Stra\xC3\x9F" "e")); // UTF-8 ß

  // 2) §3-10 MRN URN ABNF positive & negative cases
  CHECK(s100::is_valid_mrn_urn("urn:mrn:iho:s101:feature:00123"));
  CHECK(s100::is_valid_mrn_urn("URN:MRN:IALA:s-201:aton-42"));
  CHECK(s100::is_valid_mrn_urn("urn:mrn:org1:sub-id:a%20b:1.2"));
  CHECK(!s100::is_valid_mrn_urn("urn:uuid:1234"));
  CHECK(!s100::is_valid_mrn_urn("urn:mrn::osnid:osns"));
  CHECK(!s100::is_valid_mrn_urn("urn:mrn:bad-oid:osnid:osns"));
  CHECK(!s100::is_valid_mrn_urn("urn:mrn:oid::osns"));
  CHECK(!s100::is_valid_mrn_urn("urn:mrn:oid:osnid:"));
  CHECK(!s100::is_valid_mrn_urn("urn:mrn:oid:osnid:has space"));

  // 3) Valid full Part 3 INI: single inheritance, InformationType, Feature/Info associations,
  //    3 codelists, MRN co-identification, SpatialAttribute + valid maskReference -> Warning (§3-5.3.5 Note)
  {
    const std::string ini = R"INI(
[schema]
schema_name = S101_GFM_Demo
version = 2.0.0
namespace_prefix = s101
co_identified = true

[codelist.catNav]
type = openEnumeration
values = lateral, cardinal

[codelist.catReg]
type = closedDictionary
uri = https://registry.iho.int/codelists/catReg
values = mandatory, recommended

[codelist.catAuth]
type = openDictionary
uri = urn:iho:codelist:catAuth
values = hydrographicOffice

[attribute.interoperabilityIdentifier]
definition = Co-identification MRN URN
kind = simple
value_type = URN
multiplicity = 0..1

[attribute.featureName]
definition = Name of feature
kind = simple
value_type = text
multiplicity = 0..*

[attribute.noteText]
definition = Nautical note text
kind = simple
value_type = text
multiplicity = 1..1

[attribute.infoBlock]
definition = Complex information block
kind = complex
multiplicity = 0..1
sub_attributes = noteText

[attribute.geomAttr]
definition = Explicit spatial attribute with mask
kind = spatial
multiplicity = 1..1
geometry_ref = C_MAIN
component_refs = C_MAIN, C_EDGE1
scale_minimum = 100000
scale_maximum = 10000
mask_references = C_EDGE1:suppressed; C_MAIN:truncated

[feature_type.NavAidBase]
definition = Abstract base navigation aid
is_abstract = true
attributes = interoperabilityIdentifier, featureName

[feature_type.Beacon]
definition = Fixed navigation beacon
super_type = NavAidBase
attributes = geomAttr

[info_type.NauticalInfo]
definition = Supplementary nautical information
attributes = interoperabilityIdentifier, infoBlock

[association.BeaconLink]
definition = Links two beacons
kind = featureAssociation
source_type = Beacon
source_role = parentBeacon
source_multiplicity = 0..1
target_type = Beacon
target_role = childBeacon
target_multiplicity = 0..*

[association.BeaconInfoAssoc]
definition = Links beacon to nautical information
kind = informationAssociation
source_type = Beacon
source_role = subject
source_multiplicity = 0..*
target_type = NauticalInfo
target_role = additionalInfo
target_multiplicity = 0..*

[constraint.BeaconHasName]
target_type = Beacon
description = Beacon should carry a name when lighted

[instance.B1]
type_name = Beacon
interoperability_identifier = urn:mrn:iho:s101:beacon:001
codelist_values = catNav=other: German Shipping Regulations; catReg=mandatory; catAuth=other: 287
)INI";

    s100::GfmSchemaSpec spec;
    std::string err;
    CHECK(s100::parse_gfm_ini(ini, &spec, &err));
    const auto r = s100::evaluate_gfm_schema(spec);
    CHECK(r.verdict == s100::GfmVerdict::Warning);
    CHECK(r.invalid_issue_count == 0);
    CHECK(r.warning_issue_count == 1);
    CHECK(has_diag(r, "SpatialAttributePartialImplWarning"));
    CHECK(r.feature_type_count == 2);
    CHECK(r.info_type_count == 1);
    CHECK(r.attribute_count == 5);
    CHECK(r.codelist_count == 3);
    CHECK(r.association_count == 2);
    CHECK(r.constraint_count == 1);
    CHECK(r.instance_count == 1);

    const std::string t1 = s100::format_gfm_text(r);
    const std::string t2 = s100::format_gfm_text(r);
    CHECK(t1 == t2);
    CHECK(t1.find("Verdict: WARNING") != std::string::npos);
    CHECK(t1.find("SpatialAttributePartialImplWarning") != std::string::npos);

    // Without Spatial attribute => clean VALID
    spec.attributes.pop_back();
    spec.feature_types[1].attributes.clear();
    const auto r_clean = s100::evaluate_gfm_schema(spec);
    CHECK(r_clean.verdict == s100::GfmVerdict::Valid);
    CHECK(r_clean.diagnostics.empty());
  }

  // 4) Negative checks covering every diagnostic code
  {
    s100::GfmSchemaSpec spec;
    // MissingSchemaIdentity (empty schema_name & version)

    // Duplicate & cyclic complex attribute + bad multiplicity + bad spatial + bad mask
    s100::GfmAttributeDef a1{"A1", "", s100::GfmAttributeKind::Complex, "", "", {3, false, 1}, {"A2"}, {}};
    s100::GfmAttributeDef a2{"A2", "ok", s100::GfmAttributeKind::Complex, "", "", {0, false, 1}, {"A1", "MISSING_ATTR"}, {}};
    s100::GfmAttributeDef a3{"A1", "dup", s100::GfmAttributeKind::Simple, "text", "", {0, false, 1}, {}, {}};
    s100::GfmAttributeDef sp{"SP", "bad spatial", s100::GfmAttributeKind::Spatial, "", "", {0, false, 1}, {},
                             {"G0", {"G1"}, true, 5000, true, 10000, {{"OUTSIDE", s100::GfmMaskIndicator::InvalidValue, "bogus"}}}};
    spec.attributes = {a1, a2, a3, sp};

    // Codelists: closedDictionary missing URI, openEnumeration with bad value
    spec.codelists = {
        {"CL_BAD", s100::GfmCodelistType::ClosedDictionary, "ftp://bad", {"v1"}},
        {"CL_OPEN", s100::GfmCodelistType::OpenEnumeration, "", {"v1"}}};

    // FeatureTypes & InfoTypes: cycle, cross-metaclass inheritance, duplicate across FT/IT, InformationType with spatial / 0 thematic
    spec.feature_types = {
        {"FT_A", "a", true, "FT_B", {"SP"}, true},
        {"FT_B", "b", false, "FT_A", {}, false}};
    spec.info_types = {
        {"IT_BAD", "bad info", false, "FT_B", {"SP"}, false},
        {"FT_B", "dup with ft", false, "", {}, false}};

    // Bad associations & constraint
    spec.associations = {
        {"AS_INFO_BAD", "bad info assoc", s100::GfmAssociationKind::InformationAssociation,
         "FT_A", "", {0, false, 1}, "FT_B", "tgt", {0, false, 1}, {}}};
    spec.constraints = {{"C_BAD", "NO_SUCH_TYPE", ""}};

    // Instance: abstract type, bad closed/open codelist values, bad MRN URN, missing interoperabilityIdentifier
    spec.instances = {
        {"I1", "FT_A", true, "urn:bad:mrn", {{"CL_BAD", "other: loxodromic"}, {"CL_OPEN", "other: bad  space"}}}};

    const auto r = s100::evaluate_gfm_schema(spec);
    CHECK(r.verdict == s100::GfmVerdict::Invalid);
    CHECK(has_diag(r, "MissingSchemaIdentity"));
    CHECK(has_diag(r, "DuplicateNamedType"));
    CHECK(has_diag(r, "MissingDefinition"));
    CHECK(has_diag(r, "InvalidMultiplicity"));
    CHECK(has_diag(r, "InvalidComplexAttribute"));
    CHECK(has_diag(r, "InvalidAttributeReference"));
    CHECK(has_diag(r, "InvalidSpatialAttribute"));
    CHECK(has_diag(r, "InvalidMaskReference"));
    CHECK(has_diag(r, "SpatialAttributePartialImplWarning"));
    CHECK(has_diag(r, "InvalidInheritance"));
    CHECK(has_diag(r, "InvalidInformationType"));
    CHECK(has_diag(r, "InvalidAssociation"));
    CHECK(has_diag(r, "InvalidCodelistDefinition"));
    CHECK(has_diag(r, "InvalidCodelistValue"));
    CHECK(has_diag(r, "InvalidConstraint"));
    CHECK(has_diag(r, "AbstractTypeInstantiated"));
    CHECK(has_diag(r, "InvalidMrnUrn"));
    CHECK(has_diag(r, "MissingInteroperabilityIdentifier"));
  }

  // 5) Invalid INI & missing file
  {
    s100::GfmSchemaSpec spec;
    std::string err;
    CHECK(!s100::parse_gfm_ini("[unknown]\nx=1\n", &spec, &err));
    CHECK(!err.empty());
    err.clear();
    CHECK(!s100::parse_gfm_ini("[attribute.A]\nkind=bogus\n", &spec, &err));
    CHECK(!err.empty());
    err.clear();
    CHECK(!s100::load_gfm_file("/nonexistent/part3_gfm.ini", &spec, &err));
    CHECK(!err.empty());
  }

  std::printf("s100_gfm: ALL CHECKS PASSED\n");
  return 0;
}
