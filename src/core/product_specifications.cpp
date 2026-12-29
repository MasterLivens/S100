#include "s100/product_specifications.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>
#include <unordered_map>

namespace s100 {
namespace {

std::string trim(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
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

bool is_ascii_alpha(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool is_ascii_digit(char c) {
  return c >= '0' && c <= '9';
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

bool is_valid_iso_date(std::string_view raw) {
  const std::string s = trim(raw);
  if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
  for (std::size_t idx : {std::size_t{0}, std::size_t{1}, std::size_t{2}, std::size_t{3},
                          std::size_t{5}, std::size_t{6}, std::size_t{8}, std::size_t{9}}) {
    if (!is_ascii_digit(s[idx])) return false;
  }
  const int y = std::stoi(s.substr(0, 4));
  const int m = std::stoi(s.substr(5, 2));
  const int d = std::stoi(s.substr(8, 2));
  if (m < 1 || m > 12) return false;
  const int maxd = days_in_month(y, m);
  return d >= 1 && d <= maxd;
}

bool is_valid_url(std::string_view raw) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  for (unsigned char c : s) {
    if (c <= 0x20 || c >= 0x7F) return false;
  }
  const std::string low = to_lower_ascii(s);
  std::size_t host_start = std::string::npos;
  if (low.rfind("https://", 0) == 0) {
    host_start = 8;
  } else if (low.rfind("http://", 0) == 0) {
    host_start = 7;
  } else if (low.rfind("ftp://", 0) == 0) {
    host_start = 6;
  } else {
    return false;
  }
  if (host_start >= s.size()) return false;
  const std::size_t slash = s.find('/', host_start);
  const std::string host = s.substr(host_start, slash == std::string::npos ? std::string::npos : slash - host_start);
  return !host.empty() && host[0] != '.' && host.back() != '.';
}

bool is_valid_id_language(std::string_view raw) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  if (to_lower_ascii(s) == "not applicable") return true;
  if (s.size() != 3) return false;
  return is_ascii_alpha(s[0]) && is_ascii_alpha(s[1]) && is_ascii_alpha(s[2]);
}

bool has_non_empty_entry(const std::vector<std::string>& v) {
  for (const auto& s : v) {
    if (!trim(s).empty()) return true;
  }
  return false;
}

std::vector<std::string> split_list(std::string_view raw) {
  std::vector<std::string> out;
  std::size_t pos = 0;
  while (pos <= raw.size()) {
    const std::size_t next = raw.find_first_of(",;", pos);
    const std::string tok = trim(next == std::string_view::npos
                                     ? raw.substr(pos)
                                     : raw.substr(pos, next - pos));
    if (!tok.empty()) out.push_back(tok);
    if (next == std::string_view::npos) break;
    pos = next + 1;
  }
  return out;
}

bool parse_bool(std::string_view raw, bool* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "true" || s == "1" || s == "yes") {
    *out = true;
    return true;
  }
  if (s == "false" || s == "0" || s == "no") {
    *out = false;
    return true;
  }
  return false;
}

bool parse_double(std::string_view raw, double* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end == s.c_str() || *end != '\0' || !std::isfinite(v)) return false;
  *out = v;
  return true;
}

PsCompliancyCategory parse_compliancy_category(std::string_view raw) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s.empty() || s == "unspecified") return PsCompliancyCategory::Unspecified;
  if (s == "category1" || s == "category 1" || s == "1") return PsCompliancyCategory::Category1;
  if (s == "category2" || s == "category 2" || s == "2") return PsCompliancyCategory::Category2;
  if (s == "category3" || s == "category 3" || s == "3") return PsCompliancyCategory::Category3;
  if (s == "category4" || s == "category 4" || s == "4") return PsCompliancyCategory::Category4;
  return PsCompliancyCategory::Unknown;
}

bool parse_content_kind(std::string_view raw, PsContentKind* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "feature" || s == "featurebased") {
    *out = PsContentKind::Feature;
    return true;
  }
  if (s == "coverage" || s == "coveragebased") {
    *out = PsContentKind::Coverage;
    return true;
  }
  if (s == "imagery" || s == "imagerybased") {
    *out = PsContentKind::Imagery;
    return true;
  }
  return false;
}

bool parse_object_id_strategy(std::string_view raw, PsObjectIdStrategy* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s.empty() || s == "unspecified") {
    *out = PsObjectIdStrategy::Unspecified;
    return true;
  }
  if (s == "mrn") {
    *out = PsObjectIdStrategy::Mrn;
    return true;
  }
  if (s == "namespacelocalid" || s == "namespace+localid" || s == "namespace_local_id") {
    *out = PsObjectIdStrategy::NamespaceLocalId;
    return true;
  }
  return false;
}

bool parse_gml_geometry_encoding(std::string_view raw, PsGmlGeometryEncoding* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s.empty() || s == "unspecified") {
    *out = PsGmlGeometryEncoding::Unspecified;
    return true;
  }
  if (s == "inline") {
    *out = PsGmlGeometryEncoding::Inline;
    return true;
  }
  if (s == "reference") {
    *out = PsGmlGeometryEncoding::Reference;
    return true;
  }
  if (s == "either") {
    *out = PsGmlGeometryEncoding::Either;
    return true;
  }
  return false;
}

const char* compliancy_category_str(PsCompliancyCategory c) {
  switch (c) {
    case PsCompliancyCategory::Unspecified: return "Unspecified";
    case PsCompliancyCategory::Category1: return "category1";
    case PsCompliancyCategory::Category2: return "category2";
    case PsCompliancyCategory::Category3: return "category3";
    case PsCompliancyCategory::Category4: return "category4";
    case PsCompliancyCategory::Unknown: return "Unknown";
  }
  return "Unknown";
}

const char* verdict_str(PsVerdict v) {
  switch (v) {
    case PsVerdict::Valid: return "Valid";
    case PsVerdict::Warning: return "Warning";
    case PsVerdict::Invalid: return "Invalid";
  }
  return "Invalid";
}

const char* severity_str(PsIssueSeverity s) {
  switch (s) {
    case PsIssueSeverity::Invalid: return "Invalid";
    case PsIssueSeverity::Warning: return "Warning";
  }
  return "Invalid";
}

} // namespace

ProductSpecificationReport evaluate_product_specification(const ProductSpecificationSpec& spec) {
  ProductSpecificationReport rep;
  rep.identifier = spec.metadata.identifier;
  rep.title = !trim(spec.metadata.title).empty() ? spec.metadata.title : spec.overview.title;
  rep.version = spec.metadata.version;
  rep.compliancy_category = spec.metadata.compliancy_category;
  rep.scope_count = spec.scopes.size();

  auto add_diag = [&rep](std::string code, PsIssueSeverity sev, std::string clause,
                         std::string subject, std::string detail) {
    if (sev == PsIssueSeverity::Invalid) {
      ++rep.invalid_issue_count;
    } else {
      ++rep.warning_issue_count;
    }
    rep.diagnostics.push_back(PsDiagnostic{std::move(code), sev, std::move(clause),
                                           std::move(subject), std::move(detail)});
  };

  // Determine Reference Systems section presence (e): at least one content has a non-empty SRS
  bool has_any_srs = false;
  for (const auto& c : spec.contents) {
    if (has_non_empty_entry(c.spatial_reference_systems)) {
      has_any_srs = true;
      break;
    }
  }

  // §11-3: Fixed 13 sections (a..j mandatory, k..m optional)
  rep.sections = {
      {"a", "11-4", "Overview", true, spec.overview.present},
      {"b", "11-5", "Specification scopes", true, !spec.scopes.empty()},
      {"c", "11-6", "Data product identification", true, spec.identification.present},
      {"d", "11-7", "Data content and structure", true, !spec.contents.empty()},
      {"e", "11-7.3", "Reference systems", true, has_any_srs},
      {"f", "11-8", "Data quality", true, !spec.qualities.empty()},
      {"g", "11-9", "Data capture / DCEG", true, spec.data_capture.present},
      {"h", "11-12", "Data product format", true, !spec.encodings.empty()},
      {"i", "11-13", "Data product delivery", true, spec.delivery.present},
      {"j", "11-14", "Metadata", true, spec.metadata_signature.present},
      {"k", "11-10", "Data Maintenance", false, spec.maintenance.present},
      {"l", "11-11", "Portrayal", false, spec.portrayal.present},
      {"m", "11-15", "Additional Information", false, spec.additional_info.present},
  };
  rep.mandatory_sections_total = 10;
  rep.mandatory_sections_present = 0;
  rep.optional_sections_present = 0;
  for (const auto& sec : rep.sections) {
    if (sec.mandatory) {
      if (sec.present) {
        ++rep.mandatory_sections_present;
      } else {
        add_diag("MissingMandatorySection", PsIssueSeverity::Invalid, "11-3",
                 "section." + sec.code, "Mandatory section (" + sec.code + ") " + sec.title + " is missing");
      }
    } else if (sec.present) {
      ++rep.optional_sections_present;
    }
  }

  // §11-4 Table 11-1: Overview
  if (spec.overview.present) {
    if (trim(spec.overview.title).empty()) {
      add_diag("MissingOverviewField", PsIssueSeverity::Invalid, "11-4", "overview.title",
               "Overview title is required");
    }
    if (trim(spec.overview.abstract_text).empty()) {
      add_diag("MissingOverviewField", PsIssueSeverity::Invalid, "11-4", "overview.abstract",
               "Overview abstract is required");
    }
    if (trim(spec.overview.content).empty()) {
      add_diag("MissingOverviewField", PsIssueSeverity::Invalid, "11-4", "overview.content",
               "Overview content is required");
    }
    if (trim(spec.overview.spatial_extent).empty()) {
      add_diag("MissingOverviewField", PsIssueSeverity::Invalid, "11-4", "overview.spatial_extent",
               "Overview spatial_extent is required");
    }
    if (trim(spec.overview.specific_purpose).empty()) {
      add_diag("MissingOverviewField", PsIssueSeverity::Invalid, "11-4", "overview.specific_purpose",
               "Overview specific_purpose is required");
    }
  }

  // §11-4 Table 11-2: Metadata
  if (trim(spec.metadata.title).empty()) {
    add_diag("MissingMetadataField", PsIssueSeverity::Invalid, "11-4", "metadata.title",
             "Product specification metadata title is required");
  }
  if (trim(spec.metadata.version).empty()) {
    add_diag("MissingMetadataField", PsIssueSeverity::Invalid, "11-4", "metadata.version",
             "Product specification metadata version is required");
  }
  if (trim(spec.metadata.date).empty()) {
    add_diag("MissingMetadataField", PsIssueSeverity::Invalid, "11-4", "metadata.date",
             "Product specification metadata date is required");
  } else if (!is_valid_iso_date(spec.metadata.date)) {
    add_diag("InvalidMetadataDate", PsIssueSeverity::Invalid, "11-4", "metadata.date",
             "Metadata date must be a valid ISO 8601 YYYY-MM-DD date");
  }
  if (!has_non_empty_entry(spec.metadata.languages)) {
    add_diag("MissingMetadataField", PsIssueSeverity::Invalid, "11-4", "metadata.languages",
             "Product specification metadata requires at least one language");
  }
  if (trim(spec.metadata.contact).empty()) {
    add_diag("MissingMetadataField", PsIssueSeverity::Invalid, "11-4", "metadata.contact",
             "Product specification metadata contact is required");
  }
  if (trim(spec.metadata.identifier).empty()) {
    add_diag("MissingMetadataField", PsIssueSeverity::Invalid, "11-4", "metadata.identifier",
             "Product specification persistent unique identifier is required");
  }
  if (trim(spec.metadata.maintenance).empty()) {
    add_diag("MissingMetadataField", PsIssueSeverity::Invalid, "11-4", "metadata.maintenance",
             "Product specification metadata maintenance is required");
  }
  if (!trim(spec.metadata.url).empty() && !is_valid_url(spec.metadata.url)) {
    add_diag("InvalidUrl", PsIssueSeverity::Invalid, "11-4", "metadata.url",
             "Metadata URL must be a valid http/https/ftp URL");
  }
  if (spec.metadata.compliancy_category == PsCompliancyCategory::Unknown) {
    add_diag("InvalidCompliancyCategory", PsIssueSeverity::Invalid, "11-4",
             "metadata.compliancy_category", "Unknown S100_CompliancyCategory value");
  }

  // §11-5: Specification Scopes
  std::set<std::string> defined_scopes;
  if (spec.scopes.empty()) {
    add_diag("MissingScope", PsIssueSeverity::Invalid, "11-5", "scopes",
             "At least one specification scope is required");
  } else {
    for (std::size_t i = 0; i < spec.scopes.size(); ++i) {
      const std::string sid = trim(spec.scopes[i].scope_id);
      if (sid.empty()) {
        add_diag("MissingScope", PsIssueSeverity::Invalid, "11-5",
                 "scope[" + std::to_string(i) + "]", "scopeIdentification must not be empty");
      } else if (!defined_scopes.insert(sid).second) {
        add_diag("DuplicateScopeId", PsIssueSeverity::Invalid, "11-5", sid,
                 "Duplicate scopeIdentification '" + sid + "'");
      }
    }
  }

  auto check_scope_ref = [&](const std::string& scope_id, const std::string& subject,
                             bool required_non_empty) {
    const std::string sid = trim(scope_id);
    if (sid.empty()) {
      if (required_non_empty) {
        add_diag("UnresolvedScopeRef", PsIssueSeverity::Invalid, "11-5", subject,
                 "Section requires a defined scope_id");
      }
      return;
    }
    if (defined_scopes.find(sid) == defined_scopes.end()) {
      add_diag("UnresolvedScopeRef", PsIssueSeverity::Invalid, "11-5", subject,
               "Referenced scope_id '" + sid + "' is not defined in specification scopes");
    }
  };

  // §11-6: Data Product Identification
  if (spec.identification.present) {
    check_scope_ref(spec.identification.scope_id, "identification", false);
    if (trim(spec.identification.title).empty()) {
      add_diag("MissingIdentificationField", PsIssueSeverity::Invalid, "11-6",
               "identification.title", "Identification title is required");
    }
    if (trim(spec.identification.abstract_text).empty()) {
      add_diag("MissingIdentificationField", PsIssueSeverity::Invalid, "11-6",
               "identification.abstract", "Identification abstract is required");
    }
    if (trim(spec.identification.geographic_description).empty()) {
      add_diag("MissingIdentificationField", PsIssueSeverity::Invalid, "11-6",
               "identification.geographic_description", "Geographic description is required");
    }
    if (trim(spec.identification.spatial_resolution).empty()) {
      add_diag("MissingIdentificationField", PsIssueSeverity::Invalid, "11-6",
               "identification.spatial_resolution", "Spatial resolution is required");
    }
    if (trim(spec.identification.purpose).empty()) {
      add_diag("MissingIdentificationField", PsIssueSeverity::Invalid, "11-6",
               "identification.purpose", "Identification purpose is required");
    }
    if (!has_non_empty_entry(spec.identification.languages)) {
      add_diag("MissingIdentificationField", PsIssueSeverity::Invalid, "11-6",
               "identification.languages", "At least one identification language is required");
    } else {
      for (const auto& lang : spec.identification.languages) {
        if (!is_valid_id_language(lang)) {
          add_diag("InvalidIdentificationLanguage", PsIssueSeverity::Invalid, "11-6",
                   "identification.languages",
                   "Language '" + lang + "' must be a 3-letter ISO 639-2 code or 'not applicable'");
        }
      }
    }
  }

  // §11-7: Data Content and Structure, CRS, Object Identifiers
  for (std::size_t i = 0; i < spec.contents.size(); ++i) {
    const auto& c = spec.contents[i];
    const std::string subj = !trim(c.scope_id).empty()
                                 ? ("content." + trim(c.scope_id))
                                 : ("content[" + std::to_string(i) + "]");
    check_scope_ref(c.scope_id, subj, true);
    if (c.kind == PsContentKind::Feature) {
      if (trim(c.application_schema).empty()) {
        add_diag("InvalidContentStructure", PsIssueSeverity::Invalid, "11-7.1", subj,
                 "Feature-based product requires application_schema");
      }
      if (trim(c.feature_catalogue).empty()) {
        add_diag("InvalidContentStructure", PsIssueSeverity::Invalid, "11-7.1", subj,
                 "Feature-based product requires feature_catalogue");
      }
      if (!c.has_machine_readable_fc || !c.has_human_readable_fc) {
        add_diag("FeatureCatalogueFormWarning", PsIssueSeverity::Warning, "11-7.1", subj,
                 "Feature catalogue should be provided in both machine-readable and human-readable forms");
      }
    } else {
      if (c.coverages.empty()) {
        add_diag("InvalidContentStructure", PsIssueSeverity::Invalid, "11-7.2", subj,
                 "Coverage/Imagery product requires at least one coverage entry");
      } else {
        std::set<std::string> cov_ids;
        for (std::size_t j = 0; j < c.coverages.size(); ++j) {
          const auto& cv = c.coverages[j];
          const std::string cid = trim(cv.coverage_id);
          const std::string csubj = subj + "." + (cid.empty() ? std::to_string(j) : cid);
          if (cid.empty()) {
            add_diag("InvalidContentStructure", PsIssueSeverity::Invalid, "11-7.2", csubj,
                     "coverage_id is required");
          } else if (!cov_ids.insert(cid).second) {
            add_diag("DuplicateCoverageId", PsIssueSeverity::Invalid, "11-7.2", csubj,
                     "Duplicate coverageID '" + cid + "' within scope");
          }
          if (trim(cv.description).empty() || trim(cv.coverage_type).empty() ||
              trim(cv.specification).empty()) {
            add_diag("InvalidContentStructure", PsIssueSeverity::Invalid, "11-7.2", csubj,
                     "Coverage entry requires description, coverage_type, and specification");
          }
        }
      }
    }
    if (!has_non_empty_entry(c.spatial_reference_systems)) {
      add_diag("MissingSpatialReferenceSystem", PsIssueSeverity::Invalid, "11-7.3", subj,
               "At least one spatial reference system is required per content scope");
    }
    if (c.object_id_strategy == PsObjectIdStrategy::NamespaceLocalId &&
        trim(c.object_id_construction_rule).empty()) {
      add_diag("MissingObjectIdConstructionRule", PsIssueSeverity::Invalid, "11-7.4", subj,
               "NamespaceLocalId strategy requires an explicit object_id_construction_rule");
    }
  }

  // §11-8: Data Quality
  for (std::size_t i = 0; i < spec.qualities.size(); ++i) {
    const auto& q = spec.qualities[i];
    const std::string subj = !trim(q.scope_id).empty()
                                 ? ("quality." + trim(q.scope_id))
                                 : ("quality[" + std::to_string(i) + "]");
    check_scope_ref(q.scope_id, subj, true);
    if (trim(q.completeness).empty() || trim(q.logical_consistency).empty() ||
        trim(q.positional_accuracy).empty() || trim(q.temporal_accuracy).empty() ||
        trim(q.thematic_accuracy).empty()) {
      add_diag("IncompleteDataQuality", PsIssueSeverity::Invalid, "11-8", subj,
               "All five data quality elements must be specified (or 'not applicable')");
    }
  }

  // §11-9: Data Capture / DCEG
  if (spec.data_capture.present) {
    check_scope_ref(spec.data_capture.scope_id, "data_capture", false);
    if (trim(spec.data_capture.data_source).empty()) {
      add_diag("MissingDataCaptureField", PsIssueSeverity::Invalid, "11-9",
               "data_capture.data_source", "Data capture data_source is required");
    }
    if (trim(spec.data_capture.production_process).empty()) {
      add_diag("MissingDataCaptureField", PsIssueSeverity::Invalid, "11-9",
               "data_capture.production_process", "Data capture production_process is required");
    }
    if (!trim(spec.data_capture.reference_url).empty() &&
        !is_valid_url(spec.data_capture.reference_url)) {
      add_diag("InvalidUrl", PsIssueSeverity::Invalid, "11-9", "data_capture.reference_url",
               "Data capture reference_url must be a valid http/https/ftp URL");
    }
  }

  // §11-10: Data Maintenance (optional)
  if (spec.maintenance.present) {
    check_scope_ref(spec.maintenance.scope_id, "maintenance", false);
    if (trim(spec.maintenance.update_frequency).empty() ||
        trim(spec.maintenance.data_source).empty() ||
        trim(spec.maintenance.production_process).empty()) {
      add_diag("MissingMaintenanceField", PsIssueSeverity::Invalid, "11-10", "maintenance",
               "Maintenance section requires update_frequency, data_source, and production_process");
    }
  }

  // §11-11: Portrayal (optional, Warning if navigation/category4 lacks citation)
  if (spec.portrayal.present) {
    check_scope_ref(spec.portrayal.scope_id, "portrayal", false);
  }
  const bool needs_portrayal = spec.metadata.is_navigation_product ||
                               spec.metadata.compliancy_category == PsCompliancyCategory::Category4;
  if (needs_portrayal && (!spec.portrayal.present || trim(spec.portrayal.portrayal_library_citation).empty())) {
    add_diag("MissingNavigationPortrayalWarning", PsIssueSeverity::Warning, "11-11", "portrayal",
             "Navigation / category4 product specification should cite a Part 9 portrayal library");
  }

  // §11-12: Data Product Format (Encoding)
  for (std::size_t i = 0; i < spec.encodings.size(); ++i) {
    const auto& e = spec.encodings[i];
    const std::string subj = !trim(e.scope_id).empty()
                                 ? ("encoding." + trim(e.scope_id))
                                 : ("encoding[" + std::to_string(i) + "]");
    check_scope_ref(e.scope_id, subj, true);
    if (!has_non_empty_entry(e.format_names) || trim(e.character_set).empty()) {
      add_diag("InvalidEncoding", PsIssueSeverity::Invalid, "11-12", subj,
               "Encoding requires at least one format_name and a non-empty character_set");
    }
    bool has_gml = false;
    for (const auto& fn : e.format_names) {
      if (to_lower_ascii(trim(fn)).find("gml") != std::string::npos) {
        has_gml = true;
        break;
      }
    }
    if (has_gml && (e.gml_geometry_encoding == PsGmlGeometryEncoding::Unspecified ||
                    trim(e.gml_schema_namespace).empty())) {
      add_diag("GmlEncodingConstraintWarning", PsIssueSeverity::Warning, "11-12.1", subj,
               "GML encoding should specify gml_geometry_encoding and gml_schema_namespace");
    }
  }

  // §11-13: Data Product Delivery
  if (spec.delivery.present) {
    check_scope_ref(spec.delivery.scope_id, "delivery", false);
    if (!std::isfinite(spec.delivery.transfer_size_mb) || spec.delivery.transfer_size_mb <= 0.0 ||
        trim(spec.delivery.medium_name).empty() ||
        trim(spec.delivery.other_delivery_info).empty()) {
      add_diag("InvalidDeliveryMedium", PsIssueSeverity::Invalid, "11-13", "delivery",
               "Delivery requires transfer_size_mb > 0, medium_name, and other_delivery_info");
    }
  }

  // §11-14 & §11-16: Metadata & Digital Signature
  if (spec.metadata_signature.present) {
    check_scope_ref(spec.metadata_signature.scope_id, "metadata_signature", false);
    const std::string scheme = to_lower_ascii(trim(spec.metadata_signature.signature_scheme));
    if (!scheme.empty() && scheme != "s100p15" && scheme != "part15") {
      add_diag("NonPart15SignatureWarning", PsIssueSeverity::Warning, "11-16",
               "metadata_signature.signature_scheme",
               "Non-Part 15 signature scheme '" + spec.metadata_signature.signature_scheme + "'");
    }
  }

  // Deterministic verdict: Invalid > Warning > Valid
  if (rep.invalid_issue_count > 0) {
    rep.verdict = PsVerdict::Invalid;
  } else if (rep.warning_issue_count > 0) {
    rep.verdict = PsVerdict::Warning;
  } else {
    rep.verdict = PsVerdict::Valid;
  }

  return rep;
}

bool parse_product_specification_ini(std::string_view text,
                                     ProductSpecificationSpec* out,
                                     std::string* error) {
  if (!out) {
    if (error) *error = "null output pointer";
    return false;
  }
  ProductSpecificationSpec spec;

  std::unordered_map<std::string, std::size_t> scope_idx;
  std::unordered_map<std::string, std::size_t> content_idx;
  std::unordered_map<std::string, std::size_t> quality_idx;
  std::unordered_map<std::string, std::size_t> encoding_idx;

  auto get_or_add_content = [&](const std::string& sid) -> PsContentStructure& {
    auto it = content_idx.find(sid);
    if (it != content_idx.end()) return spec.contents[it->second];
    content_idx[sid] = spec.contents.size();
    spec.contents.push_back(PsContentStructure{});
    spec.contents.back().scope_id = sid;
    return spec.contents.back();
  };

  std::string section;
  std::string sec_kind;
  std::string sec_arg1;
  std::string sec_arg2;
  std::size_t active_idx = 0;
  std::size_t active_cov_idx = 0;
  bool seen_any_section = false;

  std::size_t pos = 0;
  std::size_t line_no = 0;
  while (pos <= text.size()) {
    const std::size_t nl = text.find('\n', pos);
    std::string line = trim(nl == std::string_view::npos
                                ? text.substr(pos)
                                : text.substr(pos, nl - pos));
    ++line_no;
    if (nl == std::string_view::npos) {
      pos = text.size() + 1;
    } else {
      pos = nl + 1;
    }
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      section = trim(line.substr(1, line.size() - 2));
      seen_any_section = true;
      sec_kind.clear();
      sec_arg1.clear();
      sec_arg2.clear();

      if (section == "overview") {
        sec_kind = "overview";
        spec.overview.present = true;
      } else if (section == "metadata") {
        sec_kind = "metadata";
      } else if (section.rfind("scope.", 0) == 0 && section.size() > 6) {
        sec_kind = "scope";
        sec_arg1 = section.substr(6);
        active_idx = spec.scopes.size();
        spec.scopes.push_back(PsScope{});
        spec.scopes.back().scope_id = sec_arg1;
        scope_idx[sec_arg1] = active_idx;
      } else if (section == "identification") {
        sec_kind = "identification";
        spec.identification.present = true;
      } else if (section.rfind("content.", 0) == 0 && section.size() > 8) {
        sec_kind = "content";
        sec_arg1 = section.substr(8);
        auto& c = get_or_add_content(sec_arg1);
        active_idx = content_idx[sec_arg1];
        (void)c;
      } else if (section.rfind("coverage.", 0) == 0 && section.size() > 9) {
        const std::string rest = section.substr(9);
        const std::size_t dot = rest.find('.');
        if (dot == std::string::npos || dot == 0 || dot + 1 >= rest.size()) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid coverage section '[" + section + "]'";
          return false;
        }
        sec_kind = "coverage";
        sec_arg1 = rest.substr(0, dot);
        sec_arg2 = rest.substr(dot + 1);
        auto& c = get_or_add_content(sec_arg1);
        active_idx = content_idx[sec_arg1];
        active_cov_idx = c.coverages.size();
        c.coverages.push_back(PsCoverageEntry{});
        c.coverages.back().coverage_id = sec_arg2;
      } else if (section.rfind("quality.", 0) == 0 && section.size() > 8) {
        sec_kind = "quality";
        sec_arg1 = section.substr(8);
        auto it = quality_idx.find(sec_arg1);
        if (it != quality_idx.end()) {
          active_idx = it->second;
        } else {
          active_idx = spec.qualities.size();
          quality_idx[sec_arg1] = active_idx;
          spec.qualities.push_back(PsDataQuality{});
          spec.qualities.back().scope_id = sec_arg1;
        }
      } else if (section == "data_capture") {
        sec_kind = "data_capture";
        spec.data_capture.present = true;
      } else if (section == "maintenance") {
        sec_kind = "maintenance";
        spec.maintenance.present = true;
      } else if (section == "portrayal") {
        sec_kind = "portrayal";
        spec.portrayal.present = true;
      } else if (section.rfind("encoding.", 0) == 0 && section.size() > 9) {
        sec_kind = "encoding";
        sec_arg1 = section.substr(9);
        auto it = encoding_idx.find(sec_arg1);
        if (it != encoding_idx.end()) {
          active_idx = it->second;
        } else {
          active_idx = spec.encodings.size();
          encoding_idx[sec_arg1] = active_idx;
          spec.encodings.push_back(PsEncoding{});
          spec.encodings.back().scope_id = sec_arg1;
        }
      } else if (section == "delivery") {
        sec_kind = "delivery";
        spec.delivery.present = true;
      } else if (section == "metadata_signature") {
        sec_kind = "metadata_signature";
        spec.metadata_signature.present = true;
      } else if (section == "additional_info") {
        sec_kind = "additional_info";
        spec.additional_info.present = true;
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown section '[" + section + "]'";
        return false;
      }
      continue;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos || sec_kind.empty()) {
      if (error) *error = "line " + std::to_string(line_no) + ": expected key=value inside a valid section";
      return false;
    }
    const std::string key = to_lower_ascii(trim(line.substr(0, eq)));
    const std::string val = trim(line.substr(eq + 1));

    if (sec_kind == "overview") {
      if (key == "title") spec.overview.title = val;
      else if (key == "abstract" || key == "abstract_text") spec.overview.abstract_text = val;
      else if (key == "content") spec.overview.content = val;
      else if (key == "spatial_extent") spec.overview.spatial_extent = val;
      else if (key == "specific_purpose") spec.overview.specific_purpose = val;
      else if (key == "acronyms") spec.overview.acronyms = split_list(val);
      else if (key == "temporal_extent") spec.overview.temporal_extent = val;
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown overview key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "metadata") {
      if (key == "title") spec.metadata.title = val;
      else if (key == "version") spec.metadata.version = val;
      else if (key == "date") spec.metadata.date = val;
      else if (key == "languages" || key == "language") spec.metadata.languages = split_list(val);
      else if (key == "contact") spec.metadata.contact = val;
      else if (key == "identifier") spec.metadata.identifier = val;
      else if (key == "maintenance") spec.metadata.maintenance = val;
      else if (key == "classification") spec.metadata.classification = val;
      else if (key == "url") spec.metadata.url = val;
      else if (key == "compliancy_category") {
        spec.metadata.compliancy_category = parse_compliancy_category(val);
      } else if (key == "is_navigation_product") {
        if (!parse_bool(val, &spec.metadata.is_navigation_product)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid bool for is_navigation_product";
          return false;
        }
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown metadata key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "scope") {
      auto& s = spec.scopes[active_idx];
      if (key == "scope_id" || key == "scope_identification") s.scope_id = val;
      else if (key == "level") s.level = val;
      else if (key == "level_name") s.level_name = val;
      else if (key == "level_description") s.level_description = val;
      else if (key == "coverage") s.coverage = val;
      else if (key == "extent") s.extent = val;
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown scope key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "identification") {
      auto& id = spec.identification;
      if (key == "scope_id") id.scope_id = val;
      else if (key == "title") id.title = val;
      else if (key == "abstract" || key == "abstract_text") id.abstract_text = val;
      else if (key == "geographic_description") id.geographic_description = val;
      else if (key == "spatial_resolution") id.spatial_resolution = val;
      else if (key == "purpose") id.purpose = val;
      else if (key == "languages" || key == "language") id.languages = split_list(val);
      else if (key == "alternate_title") id.alternate_title = val;
      else if (key == "topic_categories") id.topic_categories = split_list(val);
      else if (key == "classification") id.classification = val;
      else if (key == "spatial_representation_type") id.spatial_representation_type = val;
      else if (key == "points_of_contact") id.points_of_contact = split_list(val);
      else if (key == "use_limitation") id.use_limitation = val;
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown identification key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "content") {
      auto& c = spec.contents[active_idx];
      if (key == "scope_id") c.scope_id = val;
      else if (key == "kind") {
        if (!parse_content_kind(val, &c.kind)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid content kind '" + val + "'";
          return false;
        }
      } else if (key == "application_schema") c.application_schema = val;
      else if (key == "feature_catalogue") c.feature_catalogue = val;
      else if (key == "has_machine_readable_fc") {
        if (!parse_bool(val, &c.has_machine_readable_fc)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid bool for has_machine_readable_fc";
          return false;
        }
      } else if (key == "has_human_readable_fc") {
        if (!parse_bool(val, &c.has_human_readable_fc)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid bool for has_human_readable_fc";
          return false;
        }
      } else if (key == "spatial_reference_systems" || key == "srs") {
        c.spatial_reference_systems = split_list(val);
      } else if (key == "object_id_strategy") {
        if (!parse_object_id_strategy(val, &c.object_id_strategy)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid object_id_strategy '" + val + "'";
          return false;
        }
      } else if (key == "object_id_construction_rule") c.object_id_construction_rule = val;
      else if (key == "uses_interoperability_identifier") {
        if (!parse_bool(val, &c.uses_interoperability_identifier)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid bool for uses_interoperability_identifier";
          return false;
        }
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown content key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "coverage") {
      auto& cv = spec.contents[active_idx].coverages[active_cov_idx];
      if (key == "coverage_id") cv.coverage_id = val;
      else if (key == "description") cv.description = val;
      else if (key == "coverage_type") cv.coverage_type = val;
      else if (key == "specification") cv.specification = val;
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown coverage key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "quality") {
      auto& q = spec.qualities[active_idx];
      if (key == "scope_id") q.scope_id = val;
      else if (key == "overview") q.overview = val;
      else if (key == "completeness") q.completeness = val;
      else if (key == "logical_consistency") q.logical_consistency = val;
      else if (key == "positional_accuracy") q.positional_accuracy = val;
      else if (key == "temporal_accuracy") q.temporal_accuracy = val;
      else if (key == "thematic_accuracy") q.thematic_accuracy = val;
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown quality key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "data_capture") {
      if (key == "scope_id") spec.data_capture.scope_id = val;
      else if (key == "data_source") spec.data_capture.data_source = val;
      else if (key == "production_process") spec.data_capture.production_process = val;
      else if (key == "reference_url") spec.data_capture.reference_url = val;
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown data_capture key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "maintenance") {
      if (key == "scope_id") spec.maintenance.scope_id = val;
      else if (key == "update_frequency") spec.maintenance.update_frequency = val;
      else if (key == "data_source") spec.maintenance.data_source = val;
      else if (key == "production_process") spec.maintenance.production_process = val;
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown maintenance key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "portrayal") {
      if (key == "scope_id") spec.portrayal.scope_id = val;
      else if (key == "portrayal_library_citation") spec.portrayal.portrayal_library_citation = val;
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown portrayal key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "encoding") {
      auto& e = spec.encodings[active_idx];
      if (key == "scope_id") e.scope_id = val;
      else if (key == "format_names" || key == "format_name") e.format_names = split_list(val);
      else if (key == "character_set") e.character_set = val;
      else if (key == "gml_geometry_encoding") {
        if (!parse_gml_geometry_encoding(val, &e.gml_geometry_encoding)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid gml_geometry_encoding '" + val + "'";
          return false;
        }
      } else if (key == "gml_schema_namespace") e.gml_schema_namespace = val;
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown encoding key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "delivery") {
      if (key == "scope_id") spec.delivery.scope_id = val;
      else if (key == "transfer_size_mb") {
        if (!parse_double(val, &spec.delivery.transfer_size_mb)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid transfer_size_mb '" + val + "'";
          return false;
        }
      } else if (key == "medium_name") spec.delivery.medium_name = val;
      else if (key == "other_delivery_info") spec.delivery.other_delivery_info = val;
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown delivery key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "metadata_signature") {
      if (key == "scope_id") spec.metadata_signature.scope_id = val;
      else if (key == "conforms_part4_metadata") {
        if (!parse_bool(val, &spec.metadata_signature.conforms_part4_metadata)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid bool for conforms_part4_metadata";
          return false;
        }
      } else if (key == "uses_part17_exchange") {
        if (!parse_bool(val, &spec.metadata_signature.uses_part17_exchange)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid bool for uses_part17_exchange";
          return false;
        }
      } else if (key == "signature_scheme") spec.metadata_signature.signature_scheme = val;
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown metadata_signature key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "additional_info") {
      if (key == "summary") spec.additional_info.summary = val;
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown additional_info key '" + key + "'";
        return false;
      }
    }
  }

  if (!seen_any_section) {
    if (error) *error = "empty product specification INI";
    return false;
  }

  *out = std::move(spec);
  return true;
}

bool load_product_specification_file(const std::filesystem::path& path,
                                     ProductSpecificationSpec* out,
                                     std::string* error) {
  std::ifstream in(path, std::ios::in | std::ios::binary);
  if (!in.is_open()) {
    if (error) *error = "cannot open file: " + path.string();
    return false;
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  return parse_product_specification_ini(ss.str(), out, error);
}

std::string format_product_specification_text(const ProductSpecificationReport& report) {
  std::ostringstream out;
  out << "S-100 Part 11 Product Specification Report\n";
  out << "verdict=" << verdict_str(report.verdict) << "\n";
  out << "identifier=" << report.identifier << "\n";
  out << "title=" << report.title << "\n";
  out << "version=" << report.version << "\n";
  out << "compliancy_category=" << compliancy_category_str(report.compliancy_category) << "\n";
  out << "scopes=" << report.scope_count << "\n";
  out << "mandatory_sections=" << report.mandatory_sections_present
      << "/" << report.mandatory_sections_total << "\n";
  out << "optional_sections=" << report.optional_sections_present << "/3\n";
  out << "invalid_issues=" << report.invalid_issue_count << "\n";
  out << "warning_issues=" << report.warning_issue_count << "\n";
  for (const auto& s : report.sections) {
    out << "section." << s.code << "=" << (s.present ? "PRESENT" : "MISSING")
        << " (" << (s.mandatory ? "mandatory" : "optional")
        << ", " << s.clause << ", " << s.title << ")\n";
  }
  for (const auto& d : report.diagnostics) {
    out << "diagnostic=" << severity_str(d.severity)
        << "|" << d.clause << "|" << d.code
        << "|" << d.subject << "|" << d.detail << "\n";
  }
  return out.str();
}

} // namespace s100
