#include "s100/gml_data_format.hpp"

#include <pugixml.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace s100 {

namespace {

std::string trim_ws(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string local_name_of(const char* qname) {
  if (!qname) return {};
  std::string_view sv(qname);
  const std::size_t pos = sv.rfind(':');
  if (pos == std::string_view::npos) return std::string(sv);
  return std::string(sv.substr(pos + 1));
}

std::string prefix_of(const char* qname) {
  if (!qname) return {};
  std::string_view sv(qname);
  const std::size_t pos = sv.rfind(':');
  if (pos == std::string_view::npos) return {};
  return std::string(sv.substr(0, pos));
}

std::string to_lower_ascii(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

std::string find_attr_by_local(const pugi::xml_node& node, std::string_view local) {
  for (const pugi::xml_attribute& a : node.attributes()) {
    if (local_name_of(a.name()) == local) {
      return trim_ws(a.value());
    }
  }
  return {};
}

bool has_attr_by_local(const pugi::xml_node& node, std::string_view local) {
  for (const pugi::xml_attribute& a : node.attributes()) {
    if (local_name_of(a.name()) == local) return true;
  }
  return false;
}

pugi::xml_node find_child_by_local(const pugi::xml_node& parent, std::string_view local) {
  for (pugi::xml_node c : parent.children()) {
    if (c.type() == pugi::node_element && local_name_of(c.name()) == local) {
      return c;
    }
  }
  return pugi::xml_node();
}

std::string child_text_by_local(const pugi::xml_node& parent, std::string_view local) {
  pugi::xml_node c = find_child_by_local(parent, local);
  if (!c) return {};
  return trim_ws(c.text().as_string());
}

bool has_element_children(const pugi::xml_node& node) {
  for (pugi::xml_node c : node.children()) {
    if (c.type() == pugi::node_element) return true;
  }
  return false;
}

void add_diag(GmlDatasetReport& r,
              const std::string& code,
              GmlIssueSeverity sev,
              const std::string& subject,
              const std::string& detail) {
  GmlDiagnostic d;
  d.code = code;
  d.severity = sev;
  d.subject = subject;
  d.detail = detail;
  r.diagnostics.push_back(std::move(d));
}

void finalize_report(GmlDatasetReport& r) {
  r.invalid_issue_count = 0;
  r.warning_issue_count = 0;
  for (const auto& d : r.diagnostics) {
    if (d.severity == GmlIssueSeverity::Invalid) {
      ++r.invalid_issue_count;
    } else {
      ++r.warning_issue_count;
    }
  }
  if (r.invalid_issue_count > 0) {
    r.verdict = GmlVerdict::Invalid;
  } else if (r.warning_issue_count > 0) {
    r.verdict = GmlVerdict::Warning;
  } else {
    r.verdict = GmlVerdict::Valid;
  }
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

bool is_ogc_crs_uri(const std::string& s) {
  return s.rfind("http://www.opengis.net/def/crs/", 0) == 0 ||
         s.rfind("https://www.opengis.net/def/crs/", 0) == 0;
}

bool is_geometry_local_name(const std::string& ln) {
  static const std::unordered_set<std::string> kGeom = {
      "Point", "MultiPoint", "Curve", "CompositeCurve", "OrientableCurve",
      "LineString", "Surface", "Polygon", "PolyhedralSurface", "Tin",
      "Solid", "MultiGeometry", "MultiCurve", "MultiSurface",
      "ArcByCenterPoint", "CircleByCenterPoint", "PointProperty",
      "CurveProperty", "SurfaceProperty", "MultiPointProperty"};
  return kGeom.count(ln) > 0;
}

bool is_level2_interpolation(const std::string& interp) {
  static const std::unordered_set<std::string> kL2 = {
      "circularArcCenterPointWithRadius",
      "circularArc3Points",
      "elliptical",
      "conic",
      "polynomialSpline"};
  return kL2.count(interp) > 0;
}

bool is_unsupported_local_name(const std::string& ln) {
  static const std::unordered_set<std::string> kBad = {
      "TimeInstant", "TimePeriod", "TimePosition",
      "TopoComplex", "TopoPoint", "TopoCurve", "TopoSurface",
      "RectifiedGridCoverage", "GridCoverage", "MultiPointCoverage"};
  return kBad.count(ln) > 0;
}

std::string resolve_ns_uri(const pugi::xml_node& node, const std::string& prefix) {
  const std::string attr_name = prefix.empty() ? "xmlns" : ("xmlns:" + prefix);
  for (pugi::xml_node cur = node; cur; cur = cur.parent()) {
    if (cur.type() != pugi::node_element) continue;
    pugi::xml_attribute a = cur.attribute(attr_name.c_str());
    if (a) return trim_ws(a.value());
  }
  return {};
}

bool is_native_gml_arc_or_circle(const pugi::xml_node& node, const std::string& ln) {
  if (ln != "ArcByCenterPoint" && ln != "CircleByCenterPoint") return false;
  const std::string pref = to_lower_ascii(prefix_of(node.name()));
  if (pref == "gml") return true;
  const std::string uri = to_lower_ascii(resolve_ns_uri(node, prefix_of(node.name())));
  if (!uri.empty() && uri.find("opengis.net/gml") != std::string::npos) return true;
  return false;
}

void push_unique(std::vector<std::string>& vec, const std::string& val) {
  if (val.empty()) return;
  if (std::find(vec.begin(), vec.end(), val) == vec.end()) {
    vec.push_back(val);
  }
}

void scan_doc_ids_and_constructs(
    const pugi::xml_node& node,
    GmlDatasetReport& report,
    std::unordered_set<std::string>& gml_ids,
    std::unordered_map<std::string, pugi::xml_node>& id_map) {
  if (node.type() == pugi::node_element) {
    const std::string ln = local_name_of(node.name());
    const std::string gid = find_attr_by_local(node, "id");
    if (!gid.empty()) {
      if (!gml_ids.insert(gid).second) {
        add_diag(report, "DuplicateGmlId", GmlIssueSeverity::Invalid, gid,
                 "Duplicate gml:id '" + gid + "' on element <" + ln + ">");
      } else {
        id_map.emplace(gid, node);
      }
    }
    if (is_unsupported_local_name(ln)) {
      add_diag(report, "UnsupportedGmlConstruct", GmlIssueSeverity::Invalid, ln,
               "Unsupported GML construct per S-100 Part 10b §10b-10.2: <" +
                   std::string(node.name()) + ">");
    } else if (is_native_gml_arc_or_circle(node, ln)) {
      add_diag(report, "UnsupportedGmlConstruct", GmlIssueSeverity::Invalid, ln,
               "Native GML <" + std::string(node.name()) +
                   "> is prohibited per §10b-10.2; use S-100 extension instead");
    } else if (ln == "ArcByCenterPoint" || ln == "CircleByCenterPoint") {
      report.compliance_level = 2;
    }
    const std::string interp = find_attr_by_local(node, "interpolation");
    if (!interp.empty() && is_level2_interpolation(interp)) {
      report.compliance_level = 2;
    }
  }
  for (pugi::xml_node c : node.children()) {
    scan_doc_ids_and_constructs(c, report, gml_ids, id_map);
  }
}

void collect_geom_details(const pugi::xml_node& node,
                          GmlMemberSummary& ms,
                          GmlDatasetReport& report,
                          std::string& first_srs) {
  if (node.type() != pugi::node_element) return;
  const std::string ln = local_name_of(node.name());
  if (is_geometry_local_name(ln)) {
    push_unique(ms.geometry_types, ln);
    if (ln == "ArcByCenterPoint" || ln == "CircleByCenterPoint") {
      if (!is_native_gml_arc_or_circle(node, ln)) {
        report.compliance_level = 2;
      }
    }
  }
  const std::string srs = find_attr_by_local(node, "srsName");
  if (!srs.empty() && first_srs.empty()) {
    first_srs = srs;
  }
  const std::string interp = find_attr_by_local(node, "interpolation");
  if (!interp.empty()) {
    push_unique(ms.interpolations, interp);
    if (is_level2_interpolation(interp)) {
      report.compliance_level = 2;
    }
  }
  for (pugi::xml_node c : node.children()) {
    collect_geom_details(c, ms, report, first_srs);
  }
}

bool parse_int_strict(const std::string& s, int* out) {
  if (s.empty()) return false;
  std::size_t idx = 0;
  try {
    const int v = std::stoi(s, &idx);
    if (idx != s.size()) return false;
    if (out) *out = v;
    return true;
  } catch (...) {
    return false;
  }
}

bool is_information_name_hint(const std::string& ln) {
  const std::string low = to_lower_ascii(ln);
  return low.find("info") != std::string::npos ||
         low.find("authority") != std::string::npos ||
         low.find("contact") != std::string::npos ||
         low.find("schedule") != std::string::npos ||
         low.find("regulation") != std::string::npos ||
         low.find("recommendation") != std::string::npos ||
         low.find("servicehours") != std::string::npos ||
         low.find("nautical") != std::string::npos;
}

bool node_has_geometry_property(const pugi::xml_node& member) {
  for (pugi::xml_node p : member.children()) {
    if (p.type() != pugi::node_element) continue;
    const std::string pln = local_name_of(p.name());
    if (pln == "geometry") return true;
    for (pugi::xml_node gc : p.children()) {
      if (gc.type() == pugi::node_element &&
          is_geometry_local_name(local_name_of(gc.name()))) {
        return true;
      }
    }
  }
  return false;
}

} // namespace

GmlDatasetReport parse_and_validate_gml_dataset(std::string_view xml_text) {
  GmlDatasetReport report;
  pugi::xml_document doc;
  const pugi::xml_parse_result pr =
      doc.load_buffer(xml_text.data(), xml_text.size(), pugi::parse_default);
  if (!pr) {
    add_diag(report, "XmlParseError", GmlIssueSeverity::Invalid, "document",
             std::string("XML parse failed: ") + pr.description());
    finalize_report(report);
    return report;
  }

  pugi::xml_node root;
  for (pugi::xml_node c : doc.children()) {
    if (c.type() == pugi::node_element) {
      root = c;
      break;
    }
  }
  if (!root) {
    add_diag(report, "InvalidRootElement", GmlIssueSeverity::Invalid, "document",
             "Document has no root element");
    finalize_report(report);
    return report;
  }

  report.root_local_name = local_name_of(root.name());
  if (report.root_local_name != "Dataset") {
    add_diag(report, "InvalidRootElement", GmlIssueSeverity::Invalid,
             report.root_local_name,
             "Expected root local name 'Dataset', got '" + report.root_local_name + "'");
    finalize_report(report);
    return report;
  }

  // 1) Global scan for gml:id uniqueness & §10b-10.2 unsupported constructs
  std::unordered_set<std::string> gml_ids;
  std::unordered_map<std::string, pugi::xml_node> id_map;
  scan_doc_ids_and_constructs(root, report, gml_ids, id_map);

  // 2) DatasetIdentificationInformation (13 fields, §10b-11.5 / Table 10b-4)
  pugi::xml_node id_node = find_child_by_local(root, "DatasetIdentificationInformation");
  if (!id_node) {
    add_diag(report, "MissingDatasetIdentification", GmlIssueSeverity::Invalid,
             "Dataset", "Missing DatasetIdentificationInformation block");
  } else {
    auto& id = report.identification;
    id.present = true;
    id.encoding_specification = child_text_by_local(id_node, "encodingSpecification");
    id.encoding_specification_edition =
        child_text_by_local(id_node, "encodingSpecificationEdition");
    id.product_identifier = child_text_by_local(id_node, "productIdentifier");
    id.product_edition = child_text_by_local(id_node, "productEdition");
    id.application_profile = child_text_by_local(id_node, "applicationProfile");
    id.dataset_file_identifier = child_text_by_local(id_node, "datasetFileIdentifier");
    id.dataset_title = child_text_by_local(id_node, "datasetTitle");
    id.dataset_reference_date = child_text_by_local(id_node, "datasetReferenceDate");
    id.dataset_language = child_text_by_local(id_node, "datasetLanguage");
    id.dataset_abstract = child_text_by_local(id_node, "datasetAbstract");
    id.dataset_purpose = child_text_by_local(id_node, "datasetPurpose");

    for (pugi::xml_node c : id_node.children()) {
      if (c.type() == pugi::node_element &&
          local_name_of(c.name()) == "datasetTopicCategory") {
        const std::string tc = trim_ws(c.text().as_string());
        if (!tc.empty()) id.topic_categories.push_back(tc);
      }
    }

    const std::string upd_str = child_text_by_local(id_node, "updateNumber");
    if (!upd_str.empty()) {
      int uval = 0;
      if (parse_int_strict(upd_str, &uval) && uval >= 0) {
        id.has_update_number = true;
        id.update_number = uval;
      } else {
        add_diag(report, "UpdateMetadataMismatch", GmlIssueSeverity::Invalid,
                 "updateNumber", "Invalid updateNumber value: '" + upd_str + "'");
      }
    }

    auto require_field = [&](const std::string& val, const char* fname) {
      if (val.empty()) {
        add_diag(report, "MissingHeaderField", GmlIssueSeverity::Invalid, fname,
                 std::string("Required header field missing or empty: ") + fname);
      }
    };

    require_field(id.encoding_specification, "encodingSpecification");
    if (!id.encoding_specification.empty() &&
        id.encoding_specification != "S-100 Part 10b") {
      add_diag(report, "MissingHeaderField", GmlIssueSeverity::Invalid,
               "encodingSpecification",
               "encodingSpecification expected 'S-100 Part 10b', got '" +
                   id.encoding_specification + "'");
    }
    require_field(id.encoding_specification_edition, "encodingSpecificationEdition");
    require_field(id.product_identifier, "productIdentifier");
    require_field(id.product_edition, "productEdition");
    require_field(id.application_profile, "applicationProfile");
    require_field(id.dataset_file_identifier, "datasetFileIdentifier");
    if (!id.dataset_file_identifier.empty() &&
        (id.dataset_file_identifier.find('/') != std::string::npos ||
         id.dataset_file_identifier.find('\\') != std::string::npos)) {
      add_diag(report, "InvalidFileIdentifier", GmlIssueSeverity::Invalid,
               "datasetFileIdentifier",
               "datasetFileIdentifier must not contain path separators: '" +
                   id.dataset_file_identifier + "'");
    }
    require_field(id.dataset_title, "datasetTitle");
    require_field(id.dataset_reference_date, "datasetReferenceDate");
    if (!id.dataset_reference_date.empty() &&
        !is_valid_iso_date(id.dataset_reference_date)) {
      add_diag(report, "InvalidReferenceDate", GmlIssueSeverity::Invalid,
               "datasetReferenceDate",
               "datasetReferenceDate must be YYYY-MM-DD, got '" +
                   id.dataset_reference_date + "'");
    }
    require_field(id.dataset_language, "datasetLanguage");
    if (!id.dataset_language.empty() && !is_valid_iso639_2t(id.dataset_language)) {
      add_diag(report, "InvalidLanguageCode", GmlIssueSeverity::Invalid,
               "datasetLanguage",
               "datasetLanguage must be 3-letter ISO 639-2/T code, got '" +
                   id.dataset_language + "'");
    }
    if (id.topic_categories.empty()) {
      add_diag(report, "MissingHeaderField", GmlIssueSeverity::Invalid,
               "datasetTopicCategory",
               "At least one datasetTopicCategory is required");
    } else {
      for (const auto& tc : id.topic_categories) {
        if (tc == "extraTerrestrial") {
          add_diag(report, "ProhibitedTopicCategory", GmlIssueSeverity::Invalid,
                   "datasetTopicCategory",
                   "Topic category 'extraTerrestrial' is prohibited by S-100 Part 10b");
        }
      }
    }
    require_field(id.dataset_purpose, "datasetPurpose");
    if (upd_str.empty()) {
      add_diag(report, "MissingHeaderField", GmlIssueSeverity::Invalid,
               "updateNumber", "Required header field missing or empty: updateNumber");
    }

    // Base / Update consistency (§10b-11.6.1 Table 10b-4)
    if (!id.dataset_purpose.empty()) {
      if (id.dataset_purpose == "Base") {
        if (id.application_profile != "1" || !id.has_update_number ||
            id.update_number != 0) {
          add_diag(report, "UpdateMetadataMismatch", GmlIssueSeverity::Invalid,
                   "datasetPurpose",
                   "Base dataset requires applicationProfile='1' and updateNumber=0");
        }
      } else if (id.dataset_purpose == "Update") {
        if (id.application_profile != "2" || !id.has_update_number ||
            id.update_number < 1) {
          add_diag(report, "UpdateMetadataMismatch", GmlIssueSeverity::Invalid,
                   "datasetPurpose",
                   "Update dataset requires applicationProfile='2' and updateNumber>=1");
        }
      } else {
        add_diag(report, "UpdateMetadataMismatch", GmlIssueSeverity::Invalid,
                 "datasetPurpose",
                 "Unknown datasetPurpose '" + id.dataset_purpose +
                     "' (expected 'Base' or 'Update')");
      }
    }
  }

  // 3) Envelope (§10b-11.7)
  pugi::xml_node env_node;
  if (pugi::xml_node bb = find_child_by_local(root, "boundedBy")) {
    env_node = find_child_by_local(bb, "Envelope");
  }
  if (!env_node) {
    env_node = find_child_by_local(root, "Envelope");
  }
  if (env_node) {
    report.envelope.present = true;
    report.envelope.srs_name = find_attr_by_local(env_node, "srsName");
    const std::string dim_str = find_attr_by_local(env_node, "srsDimension");
    int dim_val = 0;
    if (parse_int_strict(dim_str, &dim_val)) {
      report.envelope.srs_dimension = dim_val;
    }
    report.envelope.lower_corner = child_text_by_local(env_node, "lowerCorner");
    report.envelope.upper_corner = child_text_by_local(env_node, "upperCorner");
    if (!report.envelope.srs_name.empty() &&
        !is_ogc_crs_uri(report.envelope.srs_name)) {
      add_diag(report, "NonStandardSrsUri", GmlIssueSeverity::Warning, "Envelope",
               "Envelope srsName is not an OGC CRS URI: '" +
                   report.envelope.srs_name + "'");
    }
  }

  // 4) Collect dataset member nodes
  struct RawMember {
    pugi::xml_node node;
    std::string wrapper_local;
  };
  std::vector<RawMember> raw_members;
  for (pugi::xml_node c : root.children()) {
    if (c.type() != pugi::node_element) continue;
    const std::string ln = local_name_of(c.name());
    if (ln == "DatasetIdentificationInformation" ||
        ln == "DatasetStructureInformation" ||
        ln == "boundedBy" || ln == "Envelope") {
      continue;
    }
    if (ln == "members" || ln == "member" || ln == "imember" ||
        ln == "featureMember" || ln == "informationMember" ||
        ln == "spatialMember") {
      for (pugi::xml_node m : c.children()) {
        if (m.type() == pugi::node_element) {
          raw_members.push_back({m, ln});
        }
      }
    } else {
      raw_members.push_back({c, {}});
    }
  }

  const bool is_update_dataset = (report.identification.dataset_purpose == "Update");

  // 5) Evaluate each member
  for (const auto& rm : raw_members) {
    const pugi::xml_node& mnode = rm.node;
    GmlMemberSummary ms;
    ms.local_name = local_name_of(mnode.name());
    ms.gml_id = find_attr_by_local(mnode, "id");

    if (ms.local_name == "geometry" || ms.local_name == "Dataset") {
      add_diag(report, "ReservedElementName", GmlIssueSeverity::Invalid,
               ms.local_name,
               "Member element name '" + ms.local_name +
                   "' is reserved in S-100 Part 10b");
    }

    // Classify member kind
    if (is_geometry_local_name(ms.local_name) || rm.wrapper_local == "spatialMember") {
      ms.kind = GmlMemberKind::Spatial;
      ++report.spatial_count;
    } else if (rm.wrapper_local == "imember" || rm.wrapper_local == "informationMember") {
      ms.kind = GmlMemberKind::Information;
      ++report.information_count;
    } else if (rm.wrapper_local == "member" || rm.wrapper_local == "featureMember") {
      ms.kind = GmlMemberKind::Feature;
      ++report.feature_count;
    } else if (!node_has_geometry_property(mnode) && is_information_name_hint(ms.local_name)) {
      ms.kind = GmlMemberKind::Information;
      ++report.information_count;
    } else {
      ms.kind = GmlMemberKind::Feature;
      ++report.feature_count;
    }

    const std::string subj =
        ms.gml_id.empty() ? ms.local_name : (ms.local_name + "#" + ms.gml_id);

    if (is_update_dataset &&
        (ms.kind == GmlMemberKind::Feature || ms.kind == GmlMemberKind::Information) &&
        ms.gml_id.empty()) {
      add_diag(report, "MissingUpdateGmlId", GmlIssueSeverity::Invalid, subj,
               "Update dataset Feature/Information member must carry non-empty gml:id");
    }

    if (ms.kind == GmlMemberKind::Spatial) {
      std::string own_srs;
      collect_geom_details(mnode, ms, report, own_srs);
      ms.effective_srs_name = own_srs.empty() ? report.envelope.srs_name : own_srs;
      if (ms.effective_srs_name.empty()) {
        add_diag(report, "MissingSrsName", GmlIssueSeverity::Invalid, subj,
                 "Spatial object has neither own srsName nor inherited Envelope srsName");
      } else if (!own_srs.empty() && !is_ogc_crs_uri(own_srs)) {
        add_diag(report, "NonStandardSrsUri", GmlIssueSeverity::Warning, subj,
                 "Spatial srsName is not an OGC CRS URI: '" + own_srs + "'");
      }
      report.members.push_back(std::move(ms));
      continue;
    }

    // Feature or Information properties
    for (pugi::xml_node prop : mnode.children()) {
      if (prop.type() != pugi::node_element) continue;
      const std::string pln = local_name_of(prop.name());
      const std::string prop_href = find_attr_by_local(prop, "href");

      // Detect geometry property
      pugi::xml_node inline_geom;
      for (pugi::xml_node gc : prop.children()) {
        if (gc.type() == pugi::node_element &&
            is_geometry_local_name(local_name_of(gc.name()))) {
          inline_geom = gc;
          break;
        }
      }
      bool href_targets_spatial = false;
      pugi::xml_node ref_spatial_node;
      if (!prop_href.empty() && prop_href[0] == '#') {
        auto it = id_map.find(prop_href.substr(1));
        if (it != id_map.end() &&
            is_geometry_local_name(local_name_of(it->second.name()))) {
          href_targets_spatial = true;
          ref_spatial_node = it->second;
        }
      }

      const bool is_geom_prop =
          (pln == "geometry") || static_cast<bool>(inline_geom) || href_targets_spatial;

      if (is_geom_prop) {
        // scaleMinimum / scaleMaximum
        if (has_attr_by_local(prop, "scaleMinimum") ||
            has_attr_by_local(prop, "scaleMaximum") ||
            find_child_by_local(prop, "scaleMinimum") ||
            find_child_by_local(prop, "scaleMaximum")) {
          ++ms.scaled_geometry_count;
        }
        // maskReference
        if (has_attr_by_local(prop, "maskReference") ||
            find_child_by_local(prop, "maskReference")) {
          ++ms.masked_geometry_count;
          for (pugi::xml_node mc : prop.children()) {
            if (mc.type() == pugi::node_element &&
                local_name_of(mc.name()) == "maskReference") {
              const std::string mhref = find_attr_by_local(mc, "href");
              if (!mhref.empty() && mhref[0] == '#' &&
                  gml_ids.count(mhref.substr(1)) == 0) {
                add_diag(report, "UnresolvedReference", GmlIssueSeverity::Invalid,
                         subj + "." + pln,
                         "Unresolved maskReference xlink:href='" + mhref + "'");
              }
            }
          }
        }

        // Inline takes precedence over by-reference when both are present (§10b-10.1.4)
        if (inline_geom) {
          ++ms.inline_geometry_count;
          std::string own_srs;
          collect_geom_details(inline_geom, ms, report, own_srs);
          const std::string eff = own_srs.empty() ? report.envelope.srs_name : own_srs;
          if (ms.effective_srs_name.empty()) ms.effective_srs_name = eff;
          if (eff.empty()) {
            add_diag(report, "MissingSrsName", GmlIssueSeverity::Invalid,
                     subj + "." + pln,
                     "Inline geometry has neither own srsName nor inherited Envelope srsName");
          } else if (!own_srs.empty() && !is_ogc_crs_uri(own_srs)) {
            add_diag(report, "NonStandardSrsUri", GmlIssueSeverity::Warning,
                     subj + "." + pln,
                     "Inline geometry srsName is not an OGC CRS URI: '" + own_srs + "'");
          }
        } else if (!prop_href.empty()) {
          ++ms.ref_geometry_count;
          if (prop_href[0] == '#') {
            const std::string target_id = prop_href.substr(1);
            if (gml_ids.count(target_id) == 0) {
              add_diag(report, "UnresolvedReference", GmlIssueSeverity::Invalid,
                       subj + "." + pln,
                       "Unresolved geometry reference xlink:href='" + prop_href + "'");
            } else if (ref_spatial_node) {
              std::string ref_srs;
              collect_geom_details(ref_spatial_node, ms, report, ref_srs);
              const std::string eff =
                  ref_srs.empty() ? report.envelope.srs_name : ref_srs;
              if (ms.effective_srs_name.empty()) ms.effective_srs_name = eff;
            }
          }
        } else {
          // Empty geometry wrapper with neither inline nor href
          const std::string eff = report.envelope.srs_name;
          if (eff.empty()) {
            add_diag(report, "MissingSrsName", GmlIssueSeverity::Invalid,
                     subj + "." + pln,
                     "Geometry property has no srsName and no Envelope srsName");
          }
        }
        continue;
      }

      // Detect association property (direct xlink:href OR GML 3.3 intermediate class)
      pugi::xml_node inter_class;
      pugi::xml_node nested_href_node;
      if (!prop_href.empty()) {
        for (pugi::xml_node c : prop.children()) {
          if (c.type() == pugi::node_element) {
            inter_class = c;
            break;
          }
        }
      } else {
        // Pattern B: <prop><AssocClass gml:id="..."><target xlink:href="#..."/></AssocClass></prop>
        for (pugi::xml_node c : prop.children()) {
          if (c.type() != pugi::node_element) continue;
          for (pugi::xml_node gc : c.children()) {
            if (gc.type() == pugi::node_element && has_attr_by_local(gc, "href")) {
              inter_class = c;
              nested_href_node = gc;
              break;
            }
          }
          if (inter_class) break;
        }
      }

      if (!prop_href.empty() || inter_class) {
        GmlAssociationSummary assoc;
        assoc.property_name = pln;
        if (!prop_href.empty()) {
          assoc.href = prop_href;
          assoc.role = find_attr_by_local(prop, "role");
          assoc.arcrole = find_attr_by_local(prop, "arcrole");
        } else {
          assoc.href = find_attr_by_local(nested_href_node, "href");
          assoc.role = find_attr_by_local(nested_href_node, "role");
          assoc.arcrole = find_attr_by_local(nested_href_node, "arcrole");
          if (assoc.role.empty()) assoc.role = find_attr_by_local(prop, "role");
          if (assoc.arcrole.empty()) assoc.arcrole = find_attr_by_local(prop, "arcrole");
        }

        if (inter_class) {
          assoc.has_intermediate_class = true;
          assoc.intermediate_class_name = local_name_of(inter_class.name());
          assoc.intermediate_gml_id = find_attr_by_local(inter_class, "id");
          ++report.intermediate_association_class_count;
        }

        if (!assoc.href.empty() && assoc.href[0] == '#') {
          assoc.is_internal_ref = true;
          assoc.resolved = (gml_ids.count(assoc.href.substr(1)) > 0);
          if (!assoc.resolved) {
            add_diag(report, "UnresolvedReference", GmlIssueSeverity::Invalid,
                     subj + "." + pln,
                     "Unresolved association xlink:href='" + assoc.href + "'");
          }
        }
        if (assoc.role.empty() && assoc.arcrole.empty()) {
          add_diag(report, "MissingAssociationRole", GmlIssueSeverity::Warning,
                   subj + "." + pln,
                   "Association property '" + pln +
                       "' is missing both xlink:role and xlink:arcrole");
        }
        ++report.association_count;
        ms.associations.push_back(std::move(assoc));
        continue;
      }

      // Regular simple or complex attribute
      if (has_element_children(prop)) {
        ++ms.complex_attribute_count;
      } else {
        ++ms.simple_attribute_count;
      }
    }

    report.members.push_back(std::move(ms));
  }

  finalize_report(report);
  return report;
}

bool load_and_validate_gml_dataset(const std::filesystem::path& path,
                                   GmlDatasetReport* out,
                                   std::string* io_error) {
  if (!out) {
    if (io_error) *io_error = "output report pointer is null";
    return false;
  }
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (io_error) *io_error = "failed to open GML dataset file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  if (!ifs.good() && !ifs.eof()) {
    if (io_error) *io_error = "failed to read GML dataset file: " + path.string();
    return false;
  }
  *out = parse_and_validate_gml_dataset(oss.str());
  return true;
}

std::string format_gml_dataset_text(const GmlDatasetReport& report) {
  auto verdict_str = [](GmlVerdict v) -> const char* {
    switch (v) {
      case GmlVerdict::Valid: return "VALID";
      case GmlVerdict::Warning: return "WARNING";
      case GmlVerdict::Invalid: return "INVALID";
    }
    return "INVALID";
  };
  auto kind_str = [](GmlMemberKind k) -> const char* {
    switch (k) {
      case GmlMemberKind::Feature: return "Feature";
      case GmlMemberKind::Information: return "Information";
      case GmlMemberKind::Spatial: return "Spatial";
    }
    return "Feature";
  };

  std::ostringstream oss;
  oss << "S-100 Part 10b GML Dataset Audit\n";
  oss << "Verdict: " << verdict_str(report.verdict) << "\n";
  oss << "ComplianceLevel: " << report.compliance_level << "\n";
  oss << "RootElement: " << (report.root_local_name.empty() ? "-" : report.root_local_name) << "\n";
  if (report.identification.present) {
    oss << "Product: " << report.identification.product_identifier
        << " Edition " << report.identification.product_edition << "\n";
    oss << "Purpose: " << report.identification.dataset_purpose
        << " Profile=" << report.identification.application_profile
        << " UpdateNumber=" << report.identification.update_number << "\n";
    oss << "FileIdentifier: " << report.identification.dataset_file_identifier << "\n";
    oss << "Title: " << report.identification.dataset_title << "\n";
    oss << "ReferenceDate: " << report.identification.dataset_reference_date
        << " Language: " << report.identification.dataset_language << "\n";
  } else {
    oss << "Identification: MISSING\n";
  }
  if (report.envelope.present) {
    oss << "EnvelopeSRS: " << (report.envelope.srs_name.empty() ? "-" : report.envelope.srs_name)
        << " Dim=" << report.envelope.srs_dimension << "\n";
  } else {
    oss << "EnvelopeSRS: NONE\n";
  }
  oss << "Counts: features=" << report.feature_count
      << " information=" << report.information_count
      << " spatial=" << report.spatial_count
      << " associations=" << report.association_count
      << " intermediate_classes=" << report.intermediate_association_class_count << "\n";
  oss << "Issues: invalid=" << report.invalid_issue_count
      << " warning=" << report.warning_issue_count << "\n";

  for (const auto& m : report.members) {
    oss << "Member [" << kind_str(m.kind) << "] " << m.local_name
        << " id=" << (m.gml_id.empty() ? "-" : m.gml_id)
        << " attrs=" << m.simple_attribute_count << "/" << m.complex_attribute_count
        << " geom_inline=" << m.inline_geometry_count
        << " geom_ref=" << m.ref_geometry_count
        << " scaled=" << m.scaled_geometry_count
        << " masked=" << m.masked_geometry_count
        << " assoc=" << m.associations.size() << "\n";
  }
  for (const auto& d : report.diagnostics) {
    oss << "Diag [" << (d.severity == GmlIssueSeverity::Invalid ? "INVALID" : "WARNING")
        << "] " << d.code << " (" << d.subject << "): " << d.detail << "\n";
  }
  return oss.str();
}

} // namespace s100
