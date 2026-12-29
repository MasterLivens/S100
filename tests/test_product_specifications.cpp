#include "s100/product_specifications.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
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

bool has_diag(const s100::ProductSpecificationReport& r, const std::string& code,
              s100::PsIssueSeverity sev) {
  for (const auto& d : r.diagnostics) {
    if (d.code == code && d.severity == sev) return true;
  }
  return false;
}

s100::ProductSpecificationSpec make_valid_s101() {
  s100::ProductSpecificationSpec s;
  s.overview.present = true;
  s.overview.title = "S-101 Electronic Navigational Chart";
  s.overview.abstract_text = "IHO S-101 ENC Product Specification";
  s.overview.content = "Vector hydrographic features for navigation";
  s.overview.spatial_extent = "Global maritime waters";
  s.overview.specific_purpose = "Primary ECDIS navigation";
  s.overview.acronyms = {"ENC", "ECDIS", "IHO"};

  s.metadata.title = "S-101 ENC Product Specification";
  s.metadata.version = "2.0.0";
  s.metadata.date = "2024-12-01";
  s.metadata.languages = {"eng"};
  s.metadata.contact = "IHO Secretariat";
  s.metadata.identifier = "INT.IHO.S-101.2.0.0";
  s.metadata.maintenance = "As required by S-101PT";
  s.metadata.url = "https://registry.iho.int/s101";
  s.metadata.compliancy_category = s100::PsCompliancyCategory::Category4;
  s.metadata.is_navigation_product = true;

  s100::PsScope sc;
  sc.scope_id = "dataset";
  sc.level = "dataset";
  sc.level_name = "ENC Dataset";
  s.scopes.push_back(sc);

  s.identification.present = true;
  s.identification.scope_id = "dataset";
  s.identification.title = "S-101 ENC";
  s.identification.abstract_text = "Electronic Navigational Chart";
  s.identification.geographic_description = "Navigable waters";
  s.identification.spatial_resolution = "1:10000 to 1:10000000";
  s.identification.purpose = "Marine navigation";
  s.identification.languages = {"eng"};

  s100::PsContentStructure c;
  c.scope_id = "dataset";
  c.kind = s100::PsContentKind::Feature;
  c.application_schema = "S-101 Application Schema v2.0.0";
  c.feature_catalogue = "S-101 Feature Catalogue v2.0.0";
  c.has_machine_readable_fc = true;
  c.has_human_readable_fc = true;
  c.spatial_reference_systems = {"EPSG:4326"};
  c.object_id_strategy = s100::PsObjectIdStrategy::Mrn;
  c.uses_interoperability_identifier = true;
  s.contents.push_back(c);

  s100::PsDataQuality q;
  q.scope_id = "dataset";
  q.overview = "IHO S-44 & S-101 validation checks";
  q.completeness = "Commission and omission checked";
  q.logical_consistency = "Topological and domain consistency";
  q.positional_accuracy = "CATZOC / QualityOfBathymetricData";
  q.temporal_accuracy = "not applicable";
  q.thematic_accuracy = "Classification correctness";
  s.qualities.push_back(q);

  s.data_capture.present = true;
  s.data_capture.scope_id = "dataset";
  s.data_capture.data_source = "National Hydrographic Office surveys";
  s.data_capture.production_process = "S-101 DCEG Ed 2.0.0";
  s.data_capture.reference_url = "https://iho.int/s101-dceg";

  s.maintenance.present = true;
  s.maintenance.scope_id = "dataset";
  s.maintenance.update_frequency = "Weekly Notices to Mariners";
  s.maintenance.data_source = "HO production database";
  s.maintenance.production_process = "Incremental S-101 ER updates";

  s.portrayal.present = true;
  s.portrayal.scope_id = "dataset";
  s.portrayal.portrayal_library_citation = "S-101 Portrayal Catalogue 2.0.0 (S-100 Part 9)";

  s100::PsEncoding enc;
  enc.scope_id = "dataset";
  enc.format_names = {"ISO/IEC 8211"};
  enc.character_set = "utf8";
  s.encodings.push_back(enc);

  s.delivery.present = true;
  s.delivery.scope_id = "dataset";
  s.delivery.transfer_size_mb = 10.0;
  s.delivery.medium_name = "S-100 Part 17 Exchange Set";
  s.delivery.other_delivery_info = "Online or removable media";

  s.metadata_signature.present = true;
  s.metadata_signature.scope_id = "dataset";
  s.metadata_signature.conforms_part4_metadata = true;
  s.metadata_signature.uses_part17_exchange = true;
  s.metadata_signature.signature_scheme = "S100p15";

  s.additional_info.present = true;
  s.additional_info.summary = "Aligned with S-100 Ed 5.2.0";
  return s;
}

s100::ProductSpecificationSpec make_valid_s102() {
  auto s = make_valid_s101();
  s.metadata.title = "S-102 Bathymetric Surface";
  s.metadata.identifier = "INT.IHO.S-102.3.0.0";
  s.metadata.compliancy_category = s100::PsCompliancyCategory::Category3;
  s.metadata.is_navigation_product = false;
  s.portrayal.present = false;
  s.portrayal.portrayal_library_citation.clear();

  s.contents.clear();
  s100::PsContentStructure c;
  c.scope_id = "dataset";
  c.kind = s100::PsContentKind::Coverage;
  c.coverages.push_back({"BathymetryCoverage", "Regular gridded depth surface",
                         "S100_GridCoverage", "S-100 Part 8 & Part 10c"});
  c.spatial_reference_systems = {"EPSG:4326", "EPSG:5866"};
  c.object_id_strategy = s100::PsObjectIdStrategy::NamespaceLocalId;
  c.object_id_construction_rule = "urn:mrn:iho:s102:<agency>:<cell>";
  s.contents.push_back(c);

  s.encodings[0].format_names = {"HDF5"};
  s.identification.languages = {"not applicable"};
  return s;
}

} // namespace

int main() {
  // 1. Valid S-101 (feature-based, category4, ISO 8211 + Part 9 portrayal)
  {
    const auto spec = make_valid_s101();
    const auto rep = s100::evaluate_product_specification(spec);
    CHECK(rep.verdict == s100::PsVerdict::Valid);
    CHECK(rep.sections.size() == 13);
    CHECK(rep.mandatory_sections_present == 10);
    CHECK(rep.mandatory_sections_total == 10);
    CHECK(rep.optional_sections_present == 3);
    CHECK(rep.invalid_issue_count == 0);
    CHECK(rep.warning_issue_count == 0);
    CHECK(rep.identifier == "INT.IHO.S-101.2.0.0");
  }

  // 2. Valid S-102 (coverage-based, HDF5)
  {
    const auto spec = make_valid_s102();
    const auto rep = s100::evaluate_product_specification(spec);
    CHECK(rep.verdict == s100::PsVerdict::Valid);
    CHECK(rep.mandatory_sections_present == 10);
    CHECK(rep.invalid_issue_count == 0);
    CHECK(rep.warning_issue_count == 0);
  }

  // 3. Valid hybrid multi-scope (Feature + Coverage)
  {
    auto spec = make_valid_s101();
    s100::PsScope sc2;
    sc2.scope_id = "bathy_grid";
    sc2.level = "dataset";
    spec.scopes.push_back(sc2);

    s100::PsContentStructure c2;
    c2.scope_id = "bathy_grid";
    c2.kind = s100::PsContentKind::Coverage;
    c2.coverages.push_back({"BathyGrid", "Depth grid", "S100_GridCoverage", "Part 10c"});
    c2.spatial_reference_systems = {"EPSG:4326"};
    spec.contents.push_back(c2);

    auto q2 = spec.qualities[0];
    q2.scope_id = "bathy_grid";
    spec.qualities.push_back(q2);

    s100::PsEncoding e2;
    e2.scope_id = "bathy_grid";
    e2.format_names = {"HDF5"};
    e2.character_set = "utf8";
    spec.encodings.push_back(e2);

    const auto rep = s100::evaluate_product_specification(spec);
    CHECK(rep.verdict == s100::PsVerdict::Valid);
    CHECK(rep.scope_count == 2);
  }

  // 4. Missing mandatory sections (a..j)
  {
    s100::ProductSpecificationSpec empty_spec;
    const auto rep = s100::evaluate_product_specification(empty_spec);
    CHECK(rep.verdict == s100::PsVerdict::Invalid);
    CHECK(rep.mandatory_sections_present == 0);
    CHECK(has_diag(rep, "MissingMandatorySection", s100::PsIssueSeverity::Invalid));
    CHECK(has_diag(rep, "MissingScope", s100::PsIssueSeverity::Invalid));
  }

  // 5. Missing Table 11-1 / 11-2 / 11-4 fields, invalid date, URL, compliancyCategory, language
  {
    auto spec = make_valid_s101();
    spec.overview.specific_purpose.clear();
    spec.metadata.date = "2025-02-29"; // non-leap year
    spec.metadata.url = "ftp:/bad url";
    spec.metadata.compliancy_category = s100::PsCompliancyCategory::Unknown;
    spec.metadata.contact.clear();
    spec.identification.purpose.clear();
    spec.identification.languages = {"en"};
    const auto rep = s100::evaluate_product_specification(spec);
    CHECK(rep.verdict == s100::PsVerdict::Invalid);
    CHECK(has_diag(rep, "MissingOverviewField", s100::PsIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidMetadataDate", s100::PsIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidUrl", s100::PsIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidCompliancyCategory", s100::PsIssueSeverity::Invalid));
    CHECK(has_diag(rep, "MissingMetadataField", s100::PsIssueSeverity::Invalid));
    CHECK(has_diag(rep, "MissingIdentificationField", s100::PsIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidIdentificationLanguage", s100::PsIssueSeverity::Invalid));
  }

  // 6. Duplicate scope ID & unresolved scope ref
  {
    auto spec = make_valid_s101();
    spec.scopes.push_back(spec.scopes[0]);
    spec.qualities[0].scope_id = "ghost_scope";
    const auto rep = s100::evaluate_product_specification(spec);
    CHECK(rep.verdict == s100::PsVerdict::Invalid);
    CHECK(has_diag(rep, "DuplicateScopeId", s100::PsIssueSeverity::Invalid));
    CHECK(has_diag(rep, "UnresolvedScopeRef", s100::PsIssueSeverity::Invalid));
  }

  // 7. Content / Coverage / CRS / ObjectId / Quality / DataCapture / Maintenance / Encoding / Delivery
  {
    auto spec = make_valid_s101();
    spec.contents[0].application_schema.clear();
    spec.contents[0].feature_catalogue.clear();
    spec.contents[0].spatial_reference_systems.clear();
    spec.contents[0].object_id_strategy = s100::PsObjectIdStrategy::NamespaceLocalId;
    spec.contents[0].object_id_construction_rule.clear();
    spec.qualities[0].thematic_accuracy.clear();
    spec.data_capture.data_source.clear();
    spec.data_capture.reference_url = "notaurl";
    spec.maintenance.update_frequency.clear();
    spec.encodings[0].format_names.clear();
    spec.encodings[0].character_set.clear();
    spec.delivery.transfer_size_mb = 0.0;
    const auto rep = s100::evaluate_product_specification(spec);
    CHECK(rep.verdict == s100::PsVerdict::Invalid);
    CHECK(has_diag(rep, "InvalidContentStructure", s100::PsIssueSeverity::Invalid));
    CHECK(has_diag(rep, "MissingSpatialReferenceSystem", s100::PsIssueSeverity::Invalid));
    CHECK(has_diag(rep, "MissingObjectIdConstructionRule", s100::PsIssueSeverity::Invalid));
    CHECK(has_diag(rep, "IncompleteDataQuality", s100::PsIssueSeverity::Invalid));
    CHECK(has_diag(rep, "MissingDataCaptureField", s100::PsIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidUrl", s100::PsIssueSeverity::Invalid));
    CHECK(has_diag(rep, "MissingMaintenanceField", s100::PsIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidEncoding", s100::PsIssueSeverity::Invalid));
    CHECK(has_diag(rep, "InvalidDeliveryMedium", s100::PsIssueSeverity::Invalid));
  }

  // 8. Duplicate coverageID in Coverage product
  {
    auto spec = make_valid_s102();
    spec.contents[0].coverages.push_back(spec.contents[0].coverages[0]);
    const auto rep = s100::evaluate_product_specification(spec);
    CHECK(rep.verdict == s100::PsVerdict::Invalid);
    CHECK(has_diag(rep, "DuplicateCoverageId", s100::PsIssueSeverity::Invalid));
  }

  // 9. Frozen Warning rules (4 warning codes) + verdict == Warning when 0 Invalid
  {
    auto spec = make_valid_s101();
    spec.contents[0].has_human_readable_fc = false;
    spec.portrayal.present = false;
    spec.portrayal.portrayal_library_citation.clear();
    spec.encodings[0].format_names = {"GML"};
    spec.encodings[0].gml_geometry_encoding = s100::PsGmlGeometryEncoding::Unspecified;
    spec.encodings[0].gml_schema_namespace.clear();
    spec.metadata_signature.signature_scheme = "PGP";

    const auto rep = s100::evaluate_product_specification(spec);
    CHECK(rep.verdict == s100::PsVerdict::Warning);
    CHECK(rep.invalid_issue_count == 0);
    CHECK(rep.warning_issue_count == 4);
    CHECK(has_diag(rep, "FeatureCatalogueFormWarning", s100::PsIssueSeverity::Warning));
    CHECK(has_diag(rep, "MissingNavigationPortrayalWarning", s100::PsIssueSeverity::Warning));
    CHECK(has_diag(rep, "GmlEncodingConstraintWarning", s100::PsIssueSeverity::Warning));
    CHECK(has_diag(rep, "NonPart15SignatureWarning", s100::PsIssueSeverity::Warning));
  }

  // 10. INI round-trip (valid + file load + deterministic text format + invalid paths)
  {
    const std::string ini =
        "[overview]\n"
        "title=S-101 ENC\n"
        "abstract=Navigational chart\n"
        "content=Vector features\n"
        "spatial_extent=Global\n"
        "specific_purpose=ECDIS\n"
        "[metadata]\n"
        "title=S-101 Product Spec\n"
        "version=2.0.0\n"
        "date=2024-06-30\n"
        "languages=eng\n"
        "contact=IHO\n"
        "identifier=INT.IHO.S-101.2.0.0\n"
        "maintenance=Continuous\n"
        "url=https://iho.int/s101\n"
        "compliancy_category=category4\n"
        "is_navigation_product=true\n"
        "[scope.main]\n"
        "level=dataset\n"
        "level_name=ENC\n"
        "[identification]\n"
        "scope_id=main\n"
        "title=S-101 ENC\n"
        "abstract=ENC\n"
        "geographic_description=Global seas\n"
        "spatial_resolution=1:10000\n"
        "purpose=Navigation\n"
        "languages=eng\n"
        "[content.main]\n"
        "kind=feature\n"
        "application_schema=S101_AS\n"
        "feature_catalogue=S101_FC\n"
        "spatial_reference_systems=EPSG:4326\n"
        "object_id_strategy=mrn\n"
        "uses_interoperability_identifier=true\n"
        "[quality.main]\n"
        "completeness=checked\n"
        "logical_consistency=checked\n"
        "positional_accuracy=S-44\n"
        "temporal_accuracy=not applicable\n"
        "thematic_accuracy=checked\n"
        "[data_capture]\n"
        "scope_id=main\n"
        "data_source=HO surveys\n"
        "production_process=DCEG\n"
        "[portrayal]\n"
        "scope_id=main\n"
        "portrayal_library_citation=S-101 PC 2.0.0\n"
        "[encoding.main]\n"
        "format_names=ISO/IEC 8211\n"
        "character_set=utf8\n"
        "[delivery]\n"
        "scope_id=main\n"
        "transfer_size_mb=12.5\n"
        "medium_name=Part 17 Exchange Set\n"
        "other_delivery_info=Online\n"
        "[metadata_signature]\n"
        "scope_id=main\n"
        "signature_scheme=S100p15\n";

    s100::ProductSpecificationSpec parsed;
    std::string err;
    CHECK(s100::parse_product_specification_ini(ini, &parsed, &err));
    const auto rep = s100::evaluate_product_specification(parsed);
    CHECK(rep.verdict == s100::PsVerdict::Valid);
    const std::string txt1 = s100::format_product_specification_text(rep);
    const std::string txt2 = s100::format_product_specification_text(rep);
    CHECK(txt1 == txt2);
    CHECK(txt1.find("verdict=Valid") != std::string::npos);
    CHECK(txt1.find("mandatory_sections=10/10") != std::string::npos);

    // Invalid INI cases
    s100::ProductSpecificationSpec bad;
    CHECK(!s100::parse_product_specification_ini("[bogus]\nk=v\n", &bad, &err));
    CHECK(!err.empty());
    CHECK(!s100::parse_product_specification_ini("[delivery]\ntransfer_size_mb=abc\n", &bad, &err));
    CHECK(!s100::load_product_specification_file("/nonexistent/path/ps.ini", &bad, &err));
  }

  std::printf("s100_product_specifications: ALL CHECKS PASSED\n");
  return 0;
}
