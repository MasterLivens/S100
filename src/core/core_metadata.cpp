#include "s100/core_metadata.hpp"

#include <cctype>
#include <cmath>
#include <fstream>
#include <sstream>

namespace s100 {

namespace {

std::string trim_ws(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string to_lower_ascii(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

std::vector<std::string> split_csv(std::string_view sv) {
  std::vector<std::string> out;
  std::size_t pos = 0;
  while (pos <= sv.size()) {
    const std::size_t comma = sv.find(',', pos);
    const std::string_view tok =
        (comma == std::string_view::npos) ? sv.substr(pos) : sv.substr(pos, comma - pos);
    const std::string item = trim_ws(tok);
    if (!item.empty()) out.push_back(item);
    if (comma == std::string_view::npos) break;
    pos = comma + 1;
  }
  return out;
}

bool is_valid_iso_date(const std::string& s) {
  if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
  for (std::size_t i = 0; i < 10; ++i) {
    if (i == 4 || i == 7) continue;
    if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
  }
  const int y = std::stoi(s.substr(0, 4));
  const int m = std::stoi(s.substr(5, 2));
  const int d = std::stoi(s.substr(8, 2));
  if (y < 1000 || m < 1 || m > 12 || d < 1 || d > 31) return false;
  static const int mdays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  int maxd = mdays[m - 1];
  if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || (y % 400 == 0))) maxd = 29;
  return d <= maxd;
}

bool is_valid_iso639_2t(const std::string& s) {
  if (s.size() != 3) return false;
  for (char c : s) {
    if (!std::isalpha(static_cast<unsigned char>(c))) return false;
  }
  return true;
}

void add_diag(CoreMetadataReport& r,
              const std::string& code,
              CmIssueSeverity sev,
              const std::string& subject,
              const std::string& detail) {
  CmDiagnostic d;
  d.code = code;
  d.severity = sev;
  d.subject = subject;
  d.detail = detail;
  r.diagnostics.push_back(std::move(d));
}

bool parse_bool_strict(const std::string& v, bool* out) {
  const std::string low = to_lower_ascii(trim_ws(v));
  if (low == "true" || low == "1" || low == "yes") {
    *out = true;
    return true;
  }
  if (low == "false" || low == "0" || low == "no") {
    *out = false;
    return true;
  }
  return false;
}

bool parse_int_strict(const std::string& v, int* out) {
  const std::string s = trim_ws(v);
  if (s.empty()) return false;
  std::size_t idx = 0;
  try {
    const int val = std::stoi(s, &idx);
    if (idx != s.size()) return false;
    *out = val;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_int64_strict(const std::string& v, std::int64_t* out) {
  const std::string s = trim_ws(v);
  if (s.empty()) return false;
  std::size_t idx = 0;
  try {
    const long long val = std::stoll(s, &idx);
    if (idx != s.size()) return false;
    *out = static_cast<std::int64_t>(val);
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_double_strict(const std::string& v, double* out) {
  const std::string s = trim_ws(v);
  if (s.empty()) return false;
  std::size_t idx = 0;
  try {
    const double val = std::stod(s, &idx);
    if (idx != s.size() || !std::isfinite(val)) return false;
    *out = val;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_date_type(const std::string& v, CmDateType* out) {
  const std::string low = to_lower_ascii(trim_ws(v));
  if (low == "creation") { *out = CmDateType::Creation; return true; }
  if (low == "publication") { *out = CmDateType::Publication; return true; }
  if (low == "revision") { *out = CmDateType::Revision; return true; }
  if (low == "lastupdate" || low == "last_update") { *out = CmDateType::LastUpdate; return true; }
  return false;
}

bool parse_resource_scope(const std::string& v, CmResourceScope* out) {
  const std::string low = to_lower_ascii(trim_ws(v));
  if (low == "dataset") { *out = CmResourceScope::Dataset; return true; }
  if (low == "series") { *out = CmResourceScope::Series; return true; }
  if (low == "service") { *out = CmResourceScope::Service; return true; }
  if (low == "nongeographicdataset" || low == "non_geographic_dataset") {
    *out = CmResourceScope::NonGeographicDataset; return true;
  }
  if (low == "software") { *out = CmResourceScope::Software; return true; }
  if (low == "collectionhardware" || low == "collection_hardware") {
    *out = CmResourceScope::CollectionHardware; return true;
  }
  if (low == "collectionsession" || low == "collection_session") {
    *out = CmResourceScope::CollectionSession; return true;
  }
  if (low == "attribute") { *out = CmResourceScope::Attribute; return true; }
  if (low == "feature") { *out = CmResourceScope::Feature; return true; }
  if (low == "other") { *out = CmResourceScope::Other; return true; }
  return false;
}

bool parse_coupling_type(const std::string& v, CmCouplingType* out) {
  const std::string low = to_lower_ascii(trim_ws(v));
  if (low == "unspecified") { *out = CmCouplingType::Unspecified; return true; }
  if (low == "loose") { *out = CmCouplingType::Loose; return true; }
  if (low == "mixed") { *out = CmCouplingType::Mixed; return true; }
  if (low == "tight") { *out = CmCouplingType::Tight; return true; }
  return false;
}

const char* scope_name(CmResourceScope s) {
  switch (s) {
    case CmResourceScope::Dataset: return "dataset";
    case CmResourceScope::Series: return "series";
    case CmResourceScope::Service: return "service";
    case CmResourceScope::NonGeographicDataset: return "nonGeographicDataset";
    case CmResourceScope::Software: return "software";
    case CmResourceScope::CollectionHardware: return "collectionHardware";
    case CmResourceScope::CollectionSession: return "collectionSession";
    case CmResourceScope::Attribute: return "attribute";
    case CmResourceScope::Feature: return "feature";
    case CmResourceScope::Other: return "other";
  }
  return "other";
}

} // namespace

int evaluate_s100_compliancy_category(const CmCompliancyCapabilities& caps) {
  const bool cat1 = caps.has_feature_catalogue && caps.compliant_spatial_model;
  if (!cat1) return 0;
  const bool cat2 = caps.adheres_part11 && caps.has_part4_metadata && caps.has_encoding_mapping;
  if (!cat2) return 1;
  const bool cat3 = caps.uses_part10_standard_encoding;
  if (!cat3) return 2;
  const bool cat4 = caps.has_portrayal_catalogue && caps.has_cyber_security_scheme &&
                    caps.has_test_material && caps.uses_epsg_part6_crs;
  if (!cat4) return 3;
  return 4;
}

std::string_view s100_compliancy_category_label(int category) {
  switch (category) {
    case 0: return "Category 0 (Non-Compliant)";
    case 1: return "Category 1 (S-100 Object Model)";
    case 2: return "Category 2 (Non-Standard Encoding)";
    case 3: return "Category 3 (Standard Part 10 Encoding)";
    case 4: return "Category 4 (IMO Harmonized Display)";
    default: return "Unknown Category";
  }
}

CoreMetadataReport evaluate_s100_metadata(const CoreMetadataSpec& spec) {
  CoreMetadataReport report;
  report.metadata_identifier = spec.metadata_identifier;
  report.metadata_date = spec.metadata_date;
  report.resource_scope = spec.resource_scope;
  report.resource_scope_name = spec.resource_scope_name;
  report.title = spec.identification.title;
  report.reference_date = spec.identification.reference_date;

  // 1) S100_Metadata header & hierarchy (§4a-5.4 / §4a-5.6 / §4a-5.7)
  if (trim_ws(spec.metadata_identifier).empty()) {
    add_diag(report, "MissingMetadataIdentifier", CmIssueSeverity::Invalid,
             "metadataIdentifier",
             "S100_Metadata metadataIdentifier is mandatory (§4a-5.7.1 / Table 4a-5)");
  }
  if (trim_ws(spec.metadata_date).empty() || !is_valid_iso_date(spec.metadata_date)) {
    add_diag(report, "MissingOrInvalidMetadataDate", CmIssueSeverity::Invalid,
             "metadataDate",
             "S100_Metadata metadata_date must be a valid calendar YYYY-MM-DD");
  }
  if (spec.resource_scope != CmResourceScope::Dataset &&
      trim_ws(spec.resource_scope_name).empty()) {
    add_diag(report, "MissingResourceScopeName", CmIssueSeverity::Invalid,
             "resourceScopeName",
             "resourceScopeName is required when resourceScope != dataset (Table 4a-4 Note i)");
  }
  if (spec.part_of_series) {
    if (trim_ws(spec.parent_metadata_id).empty()) {
      add_diag(report, "MissingParentMetadata", CmIssueSeverity::Invalid,
               "parentMetadata",
               "parent_metadata_id is required when part_of_series is true (§4a-5.7.2)");
    } else if (spec.parent_record.present &&
               spec.parent_metadata_id != spec.parent_record.metadata_identifier) {
      add_diag(report, "ParentMetadataMismatch", CmIssueSeverity::Invalid,
               "parentMetadata",
               "parent_metadata_id '" + spec.parent_metadata_id +
                   "' does not match parent_record.metadata_identifier '" +
                   spec.parent_record.metadata_identifier + "'");
    }
  } else if (spec.parent_record.present && !trim_ws(spec.parent_metadata_id).empty() &&
             spec.parent_metadata_id != spec.parent_record.metadata_identifier) {
    add_diag(report, "ParentMetadataMismatch", CmIssueSeverity::Invalid,
             "parentMetadata",
             "parent_metadata_id does not match parent_record.metadata_identifier");
  }

  // 2) CI_Responsibility contact constraints (Table 4a-1 Notes 5 & 6)
  const auto& c = spec.contact;
  if (trim_ws(c.role).empty()) {
    add_diag(report, "MissingContactRole", CmIssueSeverity::Invalid,
             "contact.role", "CI_Responsibility role is mandatory");
  }
  const bool has_identity = !trim_ws(c.organisation_name).empty() ||
                            !trim_ws(c.individual_name).empty() ||
                            !trim_ws(c.position_name).empty() ||
                            !trim_ws(c.party_identifier).empty();
  if (!has_identity) {
    add_diag(report, "InvalidContactIdentity", CmIssueSeverity::Invalid,
             "contact",
             "CI_Responsibility requires organisation_name, individual_name, position_name, or party_identifier (logo alone is invalid per Note 5)");
  }
  const bool has_contact_info = !trim_ws(c.phone).empty() ||
                                !trim_ws(c.address).empty() ||
                                !trim_ws(c.online_resource).empty() ||
                                !trim_ws(c.contact_instructions).empty();
  if (!has_contact_info) {
    add_diag(report, "MissingContactInfo", CmIssueSeverity::Invalid,
             "contact",
             "CI_Responsibility requires at least one of phone, address, online_resource, or contact_instructions (Note 6)");
  }

  // 3) MD_DataIdentification & SV_ServiceIdentification
  const auto& id = spec.identification;
  if (trim_ws(id.title).empty()) {
    add_diag(report, "MissingIdentificationField", CmIssueSeverity::Invalid,
             "identification.title", "Identification title is required");
  }
  if (trim_ws(id.abstract_text).empty()) {
    add_diag(report, "MissingIdentificationField", CmIssueSeverity::Invalid,
             "identification.abstract", "Identification abstract_text is required");
  }
  if (trim_ws(id.reference_date).empty() || !is_valid_iso_date(id.reference_date)) {
    add_diag(report, "MissingIdentificationField", CmIssueSeverity::Invalid,
             "identification.reference_date",
             "Identification reference_date must be a valid calendar YYYY-MM-DD");
  }

  if (spec.resource_scope == CmResourceScope::Dataset ||
      spec.resource_scope == CmResourceScope::Series) {
    if (!is_valid_iso639_2t(trim_ws(id.dataset_language))) {
      add_diag(report, "MissingOrInvalidDatasetLanguage", CmIssueSeverity::Invalid,
               "datasetLanguage",
               "dataset_language must be a 3-letter ISO 639-2/T code for dataset/series");
    }
    if (id.topic_categories.empty()) {
      add_diag(report, "MissingOrInvalidTopicCategory", CmIssueSeverity::Invalid,
               "topicCategory",
               "At least one topic_category is required for dataset/series");
    } else {
      for (const auto& tc : id.topic_categories) {
        if (to_lower_ascii(trim_ws(tc)) == "extraterrestrial") {
          add_diag(report, "MissingOrInvalidTopicCategory", CmIssueSeverity::Invalid,
                   "topicCategory",
                   "Topic category 'extraTerrestrial' is prohibited in S-100 Part 4a");
        }
      }
    }

    // Geographic extent (Notes g/h & §4a-5.7.3)
    const auto& bb = id.bounding_box;
    const bool any_bb = bb.has_west || bb.has_east || bb.has_south || bb.has_north;
    const bool all_bb = bb.has_west && bb.has_east && bb.has_south && bb.has_north;
    const bool has_desc = !trim_ws(id.geographic_description).empty();

    bool valid_bb = false;
    if (any_bb) {
      const bool coords_ok =
          all_bb &&
          std::isfinite(bb.west) && std::isfinite(bb.east) &&
          std::isfinite(bb.south) && std::isfinite(bb.north) &&
          bb.west >= -180.0 && bb.west <= 180.0 &&
          bb.east >= -180.0 && bb.east <= 180.0 &&
          bb.south >= -90.0 && bb.south <= 90.0 &&
          bb.north >= -90.0 && bb.north <= 90.0 &&
          bb.south <= bb.north;
      if (coords_ok) {
        valid_bb = true;
      } else {
        add_diag(report, "IncompleteOrInvalidBoundingBox", CmIssueSeverity::Invalid,
                 "bounding_box",
                 "GeographicBoundingBox requires all 4 finite coordinates within bounds and south <= north (Note h)");
      }
    }
    report.has_bounding_box = valid_bb;

    if (!any_bb && !has_desc) {
      add_diag(report, "MissingGeographicExtent", CmIssueSeverity::Invalid,
               "extent",
               "Dataset/Series requires GeographicBoundingBox or GeographicDescription (Note g)");
    } else if (!valid_bb && has_desc && !any_bb) {
      add_diag(report, "PreferBoundingBoxExtent", CmIssueSeverity::Warning,
               "extent",
               "GeographicBoundingBox is preferred over GeographicDescription alone (§4a-5.7.3)");
    }

    // Spatial resolution (Note e)
    const auto& sr = id.spatial_resolution;
    if (sr.has_distance_m && (!std::isfinite(sr.distance_m) || sr.distance_m <= 0.0)) {
      add_diag(report, "InvalidSpatialResolution", CmIssueSeverity::Invalid,
               "spatial_resolution.distance_m",
               "Spatial resolution distance_m must be finite and > 0");
    }
    if (sr.has_equivalent_scale && sr.equivalent_scale <= 0) {
      add_diag(report, "InvalidSpatialResolution", CmIssueSeverity::Invalid,
               "spatial_resolution.equivalent_scale",
               "Spatial resolution equivalent_scale must be > 0");
    }
  }

  if (spec.resource_scope == CmResourceScope::Service) {
    const auto& svc = spec.service;
    if (trim_ws(svc.service_type).empty()) {
      add_diag(report, "MissingServiceType", CmIssueSeverity::Invalid,
               "service.service_type",
               "SV_ServiceIdentification service_type is required when resource_scope == service");
    }
    if ((svc.coupling_type == CmCouplingType::Tight ||
         svc.coupling_type == CmCouplingType::Mixed) &&
        svc.coupled_resources.empty()) {
      add_diag(report, "MissingCoupledResource", CmIssueSeverity::Invalid,
               "service.coupled_resources",
               "coupled_resources is required when coupling_type is tight or mixed (§4a-5.8)");
    }
  }

  // 4) S-100 Compliancy Categories 1-4 (§4a-5.5.1–4a-5.5.4)
  const auto& caps = spec.compliancy;
  report.achieved_category = evaluate_s100_compliancy_category(caps);
  report.declared_category = caps.declared_category;
  report.achieved_category_label =
      std::string(s100_compliancy_category_label(report.achieved_category));

  if (report.achieved_category == 4) {
    if (caps.has_alerts_catalogue) {
      report.category4_notes.push_back("Alerts & Indications Catalogue present");
    }
    if (caps.compliant_interoperability_catalogue) {
      report.category4_notes.push_back("Interoperability Catalogue compliant");
    }
  }

  if (caps.declared_category < 0 || caps.declared_category > 4) {
    add_diag(report, "InvalidDeclaredCategory", CmIssueSeverity::Invalid,
             "compliancy.declared_category",
             "declared_category must be in [0, 4], got " +
                 std::to_string(caps.declared_category));
  } else if (caps.declared_category > 0 && caps.declared_category > report.achieved_category) {
    std::vector<std::string> missing;
    if (caps.declared_category >= 1) {
      if (!caps.has_feature_catalogue) missing.push_back("has_feature_catalogue");
      if (!caps.compliant_spatial_model) missing.push_back("compliant_spatial_model");
    }
    if (caps.declared_category >= 2) {
      if (!caps.adheres_part11) missing.push_back("adheres_part11");
      if (!caps.has_part4_metadata) missing.push_back("has_part4_metadata");
      if (!caps.has_encoding_mapping) missing.push_back("has_encoding_mapping");
    }
    if (caps.declared_category >= 3) {
      if (!caps.uses_part10_standard_encoding) missing.push_back("uses_part10_standard_encoding");
    }
    if (caps.declared_category >= 4) {
      if (!caps.has_portrayal_catalogue) missing.push_back("has_portrayal_catalogue");
      if (!caps.has_cyber_security_scheme) missing.push_back("has_cyber_security_scheme");
      if (!caps.has_test_material) missing.push_back("has_test_material");
      if (!caps.uses_epsg_part6_crs) missing.push_back("uses_epsg_part6_crs");
    }
    std::ostringstream detail;
    detail << "Declared Category " << caps.declared_category
           << " exceeds achieved Category " << report.achieved_category
           << "; missing:";
    for (std::size_t i = 0; i < missing.size(); ++i) {
      detail << (i == 0 ? " " : ", ") << missing[i];
    }
    add_diag(report, "CompliancyCategoryOverclaimed", CmIssueSeverity::Invalid,
             "compliancy", detail.str());
  }

  // 5) Deterministic verdict: Invalid > Warning > Valid
  report.invalid_issue_count = 0;
  report.warning_issue_count = 0;
  for (const auto& d : report.diagnostics) {
    if (d.severity == CmIssueSeverity::Invalid) {
      ++report.invalid_issue_count;
    } else {
      ++report.warning_issue_count;
    }
  }
  if (report.invalid_issue_count > 0) {
    report.verdict = CmVerdict::Invalid;
  } else if (report.warning_issue_count > 0) {
    report.verdict = CmVerdict::Warning;
  } else {
    report.verdict = CmVerdict::Valid;
  }

  return report;
}

bool parse_s100_metadata_ini(std::string_view text,
                             CoreMetadataSpec* out,
                             std::string* error) {
  if (!out) {
    if (error) *error = "output spec pointer is null";
    return false;
  }
  CoreMetadataSpec spec;
  std::string section;

  auto fail = [&](int line_no, const std::string& msg) {
    if (error) *error = "line " + std::to_string(line_no) + ": " + msg;
    return false;
  };

  std::istringstream iss{std::string(text)};
  std::string raw_line;
  int line_no = 0;

  while (std::getline(iss, raw_line)) {
    ++line_no;
    if (line_no == 1 && raw_line.size() >= 3 &&
        static_cast<unsigned char>(raw_line[0]) == 0xEF &&
        static_cast<unsigned char>(raw_line[1]) == 0xBB &&
        static_cast<unsigned char>(raw_line[2]) == 0xBF) {
      raw_line.erase(0, 3);
    }
    const std::string line = trim_ws(raw_line);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      section = trim_ws(std::string_view(line).substr(1, line.size() - 2));
      if (section != "metadata" && section != "parent_record" &&
          section != "contact" && section != "identification" &&
          section != "bounding_box" && section != "spatial_resolution" &&
          section != "service" && section != "compliancy") {
        return fail(line_no, "unknown section '[" + section + "]'");
      }
      if (section == "parent_record") spec.parent_record.present = true;
      continue;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos || section.empty()) {
      return fail(line_no, "expected key=value inside a valid section");
    }
    const std::string key = trim_ws(std::string_view(line).substr(0, eq));
    const std::string val = trim_ws(std::string_view(line).substr(eq + 1));

    if (section == "metadata") {
      if (key == "metadata_identifier") spec.metadata_identifier = val;
      else if (key == "metadata_date") spec.metadata_date = val;
      else if (key == "metadata_date_type") {
        if (!parse_date_type(val, &spec.metadata_date_type))
          return fail(line_no, "invalid metadata_date_type '" + val + "'");
      } else if (key == "metadata_language") spec.metadata_language = val;
      else if (key == "metadata_character_set") spec.metadata_character_set = val;
      else if (key == "resource_scope") {
        if (!parse_resource_scope(val, &spec.resource_scope))
          return fail(line_no, "invalid resource_scope '" + val + "'");
      } else if (key == "resource_scope_name") spec.resource_scope_name = val;
      else if (key == "part_of_series") {
        if (!parse_bool_strict(val, &spec.part_of_series))
          return fail(line_no, "invalid boolean for part_of_series");
      } else if (key == "parent_metadata_id") spec.parent_metadata_id = val;
      else return fail(line_no, "unknown key '" + key + "' in [metadata]");
    } else if (section == "parent_record") {
      if (key == "metadata_identifier") spec.parent_record.metadata_identifier = val;
      else return fail(line_no, "unknown key '" + key + "' in [parent_record]");
    } else if (section == "contact") {
      if (key == "role") spec.contact.role = val;
      else if (key == "organisation_name") spec.contact.organisation_name = val;
      else if (key == "individual_name") spec.contact.individual_name = val;
      else if (key == "position_name") spec.contact.position_name = val;
      else if (key == "party_identifier") spec.contact.party_identifier = val;
      else if (key == "logo") spec.contact.logo = val;
      else if (key == "phone") spec.contact.phone = val;
      else if (key == "address") spec.contact.address = val;
      else if (key == "online_resource") spec.contact.online_resource = val;
      else if (key == "contact_instructions") spec.contact.contact_instructions = val;
      else return fail(line_no, "unknown key '" + key + "' in [contact]");
    } else if (section == "identification") {
      if (key == "title") spec.identification.title = val;
      else if (key == "reference_date") spec.identification.reference_date = val;
      else if (key == "reference_date_type") {
        if (!parse_date_type(val, &spec.identification.reference_date_type))
          return fail(line_no, "invalid reference_date_type '" + val + "'");
      } else if (key == "abstract_text") spec.identification.abstract_text = val;
      else if (key == "dataset_language") spec.identification.dataset_language = val;
      else if (key == "dataset_character_set") spec.identification.dataset_character_set = val;
      else if (key == "topic_categories") spec.identification.topic_categories = split_csv(val);
      else if (key == "geographic_description") spec.identification.geographic_description = val;
      else return fail(line_no, "unknown key '" + key + "' in [identification]");
    } else if (section == "bounding_box") {
      if (key == "west") {
        if (!parse_double_strict(val, &spec.identification.bounding_box.west))
          return fail(line_no, "invalid west");
        spec.identification.bounding_box.has_west = true;
      } else if (key == "east") {
        if (!parse_double_strict(val, &spec.identification.bounding_box.east))
          return fail(line_no, "invalid east");
        spec.identification.bounding_box.has_east = true;
      } else if (key == "south") {
        if (!parse_double_strict(val, &spec.identification.bounding_box.south))
          return fail(line_no, "invalid south");
        spec.identification.bounding_box.has_south = true;
      } else if (key == "north") {
        if (!parse_double_strict(val, &spec.identification.bounding_box.north))
          return fail(line_no, "invalid north");
        spec.identification.bounding_box.has_north = true;
      } else {
        return fail(line_no, "unknown key '" + key + "' in [bounding_box]");
      }
    } else if (section == "spatial_resolution") {
      if (key == "distance_m") {
        if (!parse_double_strict(val, &spec.identification.spatial_resolution.distance_m))
          return fail(line_no, "invalid distance_m");
        spec.identification.spatial_resolution.has_distance_m = true;
      } else if (key == "equivalent_scale") {
        if (!parse_int64_strict(val, &spec.identification.spatial_resolution.equivalent_scale))
          return fail(line_no, "invalid equivalent_scale");
        spec.identification.spatial_resolution.has_equivalent_scale = true;
      } else {
        return fail(line_no, "unknown key '" + key + "' in [spatial_resolution]");
      }
    } else if (section == "service") {
      if (key == "service_type") spec.service.service_type = val;
      else if (key == "service_type_version") spec.service.service_type_version = val;
      else if (key == "coupling_type") {
        if (!parse_coupling_type(val, &spec.service.coupling_type))
          return fail(line_no, "invalid coupling_type '" + val + "'");
      } else if (key == "coupled_resources") spec.service.coupled_resources = split_csv(val);
      else if (key == "access_properties") spec.service.access_properties = val;
      else return fail(line_no, "unknown key '" + key + "' in [service]");
    } else if (section == "compliancy") {
      if (key == "declared_category") {
        if (!parse_int_strict(val, &spec.compliancy.declared_category))
          return fail(line_no, "invalid declared_category");
      } else if (key == "has_feature_catalogue") {
        if (!parse_bool_strict(val, &spec.compliancy.has_feature_catalogue))
          return fail(line_no, "invalid boolean for has_feature_catalogue");
      } else if (key == "compliant_spatial_model") {
        if (!parse_bool_strict(val, &spec.compliancy.compliant_spatial_model))
          return fail(line_no, "invalid boolean for compliant_spatial_model");
      } else if (key == "adheres_part11") {
        if (!parse_bool_strict(val, &spec.compliancy.adheres_part11))
          return fail(line_no, "invalid boolean for adheres_part11");
      } else if (key == "has_part4_metadata") {
        if (!parse_bool_strict(val, &spec.compliancy.has_part4_metadata))
          return fail(line_no, "invalid boolean for has_part4_metadata");
      } else if (key == "has_encoding_mapping") {
        if (!parse_bool_strict(val, &spec.compliancy.has_encoding_mapping))
          return fail(line_no, "invalid boolean for has_encoding_mapping");
      } else if (key == "uses_part10_standard_encoding") {
        if (!parse_bool_strict(val, &spec.compliancy.uses_part10_standard_encoding))
          return fail(line_no, "invalid boolean for uses_part10_standard_encoding");
      } else if (key == "has_portrayal_catalogue") {
        if (!parse_bool_strict(val, &spec.compliancy.has_portrayal_catalogue))
          return fail(line_no, "invalid boolean for has_portrayal_catalogue");
      } else if (key == "has_cyber_security_scheme") {
        if (!parse_bool_strict(val, &spec.compliancy.has_cyber_security_scheme))
          return fail(line_no, "invalid boolean for has_cyber_security_scheme");
      } else if (key == "has_test_material") {
        if (!parse_bool_strict(val, &spec.compliancy.has_test_material))
          return fail(line_no, "invalid boolean for has_test_material");
      } else if (key == "uses_epsg_part6_crs") {
        if (!parse_bool_strict(val, &spec.compliancy.uses_epsg_part6_crs))
          return fail(line_no, "invalid boolean for uses_epsg_part6_crs");
      } else if (key == "has_alerts_catalogue") {
        if (!parse_bool_strict(val, &spec.compliancy.has_alerts_catalogue))
          return fail(line_no, "invalid boolean for has_alerts_catalogue");
      } else if (key == "compliant_interoperability_catalogue") {
        if (!parse_bool_strict(val, &spec.compliancy.compliant_interoperability_catalogue))
          return fail(line_no, "invalid boolean for compliant_interoperability_catalogue");
      } else {
        return fail(line_no, "unknown key '" + key + "' in [compliancy]");
      }
    }
  }

  *out = std::move(spec);
  return true;
}

bool load_s100_metadata_file(const std::filesystem::path& path,
                             CoreMetadataSpec* out,
                             std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "failed to open S-100 core metadata file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  if (!ifs.good() && !ifs.eof()) {
    if (error) *error = "failed to read S-100 core metadata file: " + path.string();
    return false;
  }
  return parse_s100_metadata_ini(oss.str(), out, error);
}

std::string format_s100_metadata_text(const CoreMetadataReport& report) {
  auto verdict_str = [](CmVerdict v) -> const char* {
    switch (v) {
      case CmVerdict::Valid: return "VALID";
      case CmVerdict::Warning: return "WARNING";
      case CmVerdict::Invalid: return "INVALID";
    }
    return "INVALID";
  };

  std::ostringstream oss;
  oss << "S-100 Part 4a Core Metadata Audit\n";
  oss << "Verdict: " << verdict_str(report.verdict) << "\n";
  oss << "MetadataIdentifier: " << (report.metadata_identifier.empty() ? "-" : report.metadata_identifier) << "\n";
  oss << "MetadataDate: " << (report.metadata_date.empty() ? "-" : report.metadata_date) << "\n";
  oss << "ResourceScope: " << scope_name(report.resource_scope);
  if (!report.resource_scope_name.empty()) {
    oss << " (" << report.resource_scope_name << ")";
  }
  oss << "\n";
  oss << "Title: " << (report.title.empty() ? "-" : report.title) << "\n";
  oss << "ReferenceDate: " << (report.reference_date.empty() ? "-" : report.reference_date) << "\n";
  oss << "BoundingBox: " << (report.has_bounding_box ? "VALID" : "NONE") << "\n";
  oss << "Compliancy: achieved=" << report.achieved_category
      << " declared=" << report.declared_category
      << " (" << report.achieved_category_label << ")\n";
  for (const auto& note : report.category4_notes) {
    oss << "Category4Note: " << note << "\n";
  }
  oss << "Issues: invalid=" << report.invalid_issue_count
      << " warning=" << report.warning_issue_count << "\n";
  for (const auto& d : report.diagnostics) {
    oss << "Diag [" << (d.severity == CmIssueSeverity::Invalid ? "INVALID" : "WARNING")
        << "] " << d.code << " (" << d.subject << "): " << d.detail << "\n";
  }
  return oss.str();
}

} // namespace s100
