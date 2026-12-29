#include "s100/core_metadata.hpp"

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

bool has_diag(const s100::CoreMetadataReport& r, const std::string& code) {
  for (const auto& d : r.diagnostics) {
    if (d.code == code) return true;
  }
  return false;
}

} // namespace

int main() {
  // 1) Valid Category 4 geographic dataset via INI + deterministic text
  {
    const std::string ini = R"INI(
[metadata]
metadata_identifier = urn:iho:s101:101AA00DS0008
metadata_date = 2026-12-29
metadata_date_type = creation
metadata_language = eng
metadata_character_set = utf8
resource_scope = dataset

[contact]
role = custodian
organisation_name = Maritime and Port Authority of Singapore
online_resource = https://www.mpa.gov.sg

[identification]
title = Singapore Strait ENC Cell 0008
reference_date = 2026-12-01
reference_date_type = publication
abstract_text = S-101 Electronic Navigational Chart for Singapore Strait
dataset_language = eng
dataset_character_set = utf8
topic_categories = oceans, transportation

[bounding_box]
west = 103.60
east = 104.10
south = 1.10
north = 1.40

[spatial_resolution]
equivalent_scale = 22000

[compliancy]
declared_category = 4
has_feature_catalogue = true
compliant_spatial_model = true
adheres_part11 = true
has_part4_metadata = true
has_encoding_mapping = true
uses_part10_standard_encoding = true
has_portrayal_catalogue = true
has_cyber_security_scheme = true
has_test_material = true
uses_epsg_part6_crs = true
has_alerts_catalogue = true
compliant_interoperability_catalogue = true
)INI";

    s100::CoreMetadataSpec spec;
    std::string err;
    CHECK(s100::parse_s100_metadata_ini(ini, &spec, &err));
    const auto r = s100::evaluate_s100_metadata(spec);
    CHECK(r.verdict == s100::CmVerdict::Valid);
    CHECK(r.achieved_category == 4);
    CHECK(r.declared_category == 4);
    CHECK(r.has_bounding_box);
    CHECK(r.category4_notes.size() == 2);
    CHECK(r.invalid_issue_count == 0);
    CHECK(r.warning_issue_count == 0);

    const std::string t1 = s100::format_s100_metadata_text(r);
    const std::string t2 = s100::format_s100_metadata_text(r);
    CHECK(t1 == t2);
    CHECK(t1.find("Verdict: VALID") != std::string::npos);
    CHECK(t1.find("achieved=4 declared=4") != std::string::npos);
  }

  // 2) Valid Service (SV_ServiceIdentification + tight coupling) & missing coupled_resources
  {
    const std::string ini = R"INI(
[metadata]
metadata_identifier = urn:iho:s100:svc:vts-sgp
metadata_date = 2026-12-29
resource_scope = service
resource_scope_name = Maritime Safety Information Service

[contact]
role = pointOfContact
organisation_name = MPA Hydrographic Division
phone = +65-6375-1600

[identification]
title = Singapore MSI Web Service
reference_date = 2026-12-15
abstract_text = Real-time S-124 navigational warnings service

[service]
service_type = OGC:WFS
service_type_version = 2.0.0
coupling_type = tight
coupled_resources = urn:iho:s124:sgp-001
access_properties = https://msi.mpa.gov.sg/wfs
)INI";

    s100::CoreMetadataSpec spec;
    std::string err;
    CHECK(s100::parse_s100_metadata_ini(ini, &spec, &err));
    const auto r = s100::evaluate_s100_metadata(spec);
    CHECK(r.verdict == s100::CmVerdict::Valid);

    spec.service.coupled_resources.clear();
    spec.service.service_type.clear();
    const auto r_bad = s100::evaluate_s100_metadata(spec);
    CHECK(r_bad.verdict == s100::CmVerdict::Invalid);
    CHECK(has_diag(r_bad, "MissingServiceType"));
    CHECK(has_diag(r_bad, "MissingCoupledResource"));
  }

  // 3) Series + parentMetadata match & mismatch + Note i + §4a-5.7.3 PreferBoundingBoxExtent (Warning)
  {
    s100::CoreMetadataSpec spec;
    spec.metadata_identifier = "urn:iho:s101:series-child-1";
    spec.metadata_date = "2026-12-29";
    spec.resource_scope = s100::CmResourceScope::Series;
    spec.resource_scope_name = "Malacca & Singapore Strait Series";
    spec.part_of_series = true;
    spec.parent_metadata_id = "urn:iho:s101:series-root";
    spec.parent_record.present = true;
    spec.parent_record.metadata_identifier = "urn:iho:s101:series-root";
    spec.contact.role = "owner";
    spec.contact.organisation_name = "MPA";
    spec.contact.address = "460 Alexandra Road, Singapore";
    spec.identification.title = "Series Child 1";
    spec.identification.reference_date = "2026-12-20";
    spec.identification.abstract_text = "Part of series";
    spec.identification.dataset_language = "eng";
    spec.identification.topic_categories = {"oceans"};
    spec.identification.geographic_description = "Singapore Strait";

    const auto r_warn = s100::evaluate_s100_metadata(spec);
    CHECK(r_warn.verdict == s100::CmVerdict::Warning);
    CHECK(r_warn.invalid_issue_count == 0);
    CHECK(r_warn.warning_issue_count == 1);
    CHECK(has_diag(r_warn, "PreferBoundingBoxExtent"));

    // Mismatch parentMetadata & missing resourceScopeName
    spec.parent_record.metadata_identifier = "urn:iho:s101:wrong-parent";
    spec.resource_scope_name.clear();
    const auto r_bad = s100::evaluate_s100_metadata(spec);
    CHECK(r_bad.verdict == s100::CmVerdict::Invalid);
    CHECK(has_diag(r_bad, "ParentMetadataMismatch"));
    CHECK(has_diag(r_bad, "MissingResourceScopeName"));
  }

  // 4) Compliancy Category 0/1/2/3/4 incremental evaluation & overclaim detection
  {
    s100::CmCompliancyCapabilities caps;
    CHECK(s100::evaluate_s100_compliancy_category(caps) == 0);
    caps.has_feature_catalogue = true;
    caps.compliant_spatial_model = true;
    CHECK(s100::evaluate_s100_compliancy_category(caps) == 1);
    caps.adheres_part11 = true;
    caps.has_part4_metadata = true;
    caps.has_encoding_mapping = true;
    CHECK(s100::evaluate_s100_compliancy_category(caps) == 2);
    caps.uses_part10_standard_encoding = true;
    CHECK(s100::evaluate_s100_compliancy_category(caps) == 3);
    caps.has_portrayal_catalogue = true;
    caps.has_cyber_security_scheme = true;
    caps.has_test_material = true;
    caps.uses_epsg_part6_crs = true;
    CHECK(s100::evaluate_s100_compliancy_category(caps) == 4);

    // Overclaim Cat 4 while only Cat 2 achieved
    s100::CoreMetadataSpec s;
    s.metadata_identifier = "ID1";
    s.metadata_date = "2026-12-29";
    s.contact.role = "owner";
    s.contact.organisation_name = "IHO";
    s.contact.phone = "123";
    s.identification.title = "T";
    s.identification.reference_date = "2026-12-29";
    s.identification.abstract_text = "A";
    s.identification.dataset_language = "eng";
    s.identification.topic_categories = {"oceans"};
    s.identification.bounding_box = {true, 100.0, true, 101.0, true, 1.0, true, 2.0};
    s.compliancy.declared_category = 4;
    s.compliancy.has_feature_catalogue = true;
    s.compliancy.compliant_spatial_model = true;
    s.compliancy.adheres_part11 = true;
    s.compliancy.has_part4_metadata = true;
    s.compliancy.has_encoding_mapping = true;
    const auto r_over = s100::evaluate_s100_metadata(s);
    CHECK(r_over.verdict == s100::CmVerdict::Invalid);
    CHECK(r_over.achieved_category == 2);
    CHECK(has_diag(r_over, "CompliancyCategoryOverclaimed"));
  }

  // 5) Note 5 (logo alone), Note 6 (missing contactInfo), Note h (incomplete BBox),
  //    extraTerrestrial, bad date, bad spatial resolution, missing metadataIdentifier
  {
    s100::CoreMetadataSpec bad;
    bad.metadata_identifier = "";
    bad.metadata_date = "2026-02-30";
    bad.part_of_series = true;
    bad.parent_metadata_id = "";
    bad.contact.role = "";
    bad.contact.logo = "logo.png"; // Logo alone invalid per Note 5
    bad.identification.title = "";
    bad.identification.reference_date = "bad-date";
    bad.identification.abstract_text = "";
    bad.identification.dataset_language = "en";
    bad.identification.topic_categories = {"extraTerrestrial"};
    bad.identification.bounding_box.has_west = true;
    bad.identification.bounding_box.west = 103.0; // Incomplete BBox per Note h
    bad.identification.spatial_resolution.has_distance_m = true;
    bad.identification.spatial_resolution.distance_m = -5.0;
    bad.identification.spatial_resolution.has_equivalent_scale = true;
    bad.identification.spatial_resolution.equivalent_scale = 0;
    bad.compliancy.declared_category = 7;

    const auto r = s100::evaluate_s100_metadata(bad);
    CHECK(r.verdict == s100::CmVerdict::Invalid);
    CHECK(has_diag(r, "MissingMetadataIdentifier"));
    CHECK(has_diag(r, "MissingOrInvalidMetadataDate"));
    CHECK(has_diag(r, "MissingParentMetadata"));
    CHECK(has_diag(r, "MissingContactRole"));
    CHECK(has_diag(r, "InvalidContactIdentity"));
    CHECK(has_diag(r, "MissingContactInfo"));
    CHECK(has_diag(r, "MissingIdentificationField"));
    CHECK(has_diag(r, "MissingOrInvalidDatasetLanguage"));
    CHECK(has_diag(r, "MissingOrInvalidTopicCategory"));
    CHECK(has_diag(r, "IncompleteOrInvalidBoundingBox"));
    CHECK(has_diag(r, "InvalidSpatialResolution"));
    CHECK(has_diag(r, "InvalidDeclaredCategory"));
  }

  // 6) Invalid INI & missing file
  {
    s100::CoreMetadataSpec spec;
    std::string err;
    CHECK(!s100::parse_s100_metadata_ini("[bad_sec]\na=1\n", &spec, &err));
    CHECK(!err.empty());
    err.clear();
    CHECK(!s100::parse_s100_metadata_ini("[metadata]\nresource_scope=unknown\n", &spec, &err));
    CHECK(!err.empty());
    err.clear();
    CHECK(!s100::load_s100_metadata_file("/nonexistent/part4a.ini", &spec, &err));
    CHECK(!err.empty());
  }

  std::printf("s100_core_metadata: ALL CHECKS PASSED\n");
  return 0;
}
