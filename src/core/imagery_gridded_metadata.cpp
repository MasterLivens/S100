#include "s100/imagery_gridded_metadata.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <sstream>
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

void add_diag(ImageryGriddedMetadataReport& r,
              const std::string& code,
              ImIssueSeverity sev,
              const std::string& subject,
              const std::string& detail) {
  ImDiagnostic d;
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

} // namespace

const std::vector<ImPackageDescriptor>& part4b_package_registry() {
  static const std::vector<ImPackageDescriptor> kRegistry = {
      {"MD", "ISO 19115-1"},
      {"MI", "ISO 19115-2"},
      {"DQ", "ISO 19157"},
      {"QE", "ISO 19115-2"},
      {"CI", "ISO 19115-1"},
      {"LI", "ISO 19115-1"},
      {"LE", "ISO 19115-2"},
      {"EX", "ISO 19115-1"},
      {"GM", "ISO 19107"},
      {"MX", "ISO 19139"},
      {"PT", "ISO 19139"},
      {"RS", "ISO 19115-1"},
      {"SC", "ISO 19111"},
      {"SV", "ISO 19115-1"},
  };
  return kRegistry;
}

bool lookup_part4b_package(std::string_view prefix, ImPackageDescriptor* out) {
  for (const auto& pkg : part4b_package_registry()) {
    if (pkg.prefix == prefix) {
      if (out) *out = pkg;
      return true;
    }
  }
  return false;
}

ImageryGriddedMetadataReport evaluate_imagery_gridded_metadata(
    const ImageryGriddedMetadataSpec& spec) {
  ImageryGriddedMetadataReport report;
  report.file_identifier = spec.file_identifier;
  report.dataset_title = spec.dataset_title;
  report.product_specification = spec.product_specification;
  report.metadata_standard_name = spec.metadata_standard_name;
  report.date_stamp = spec.date_stamp;
  report.reference_system = spec.reference_system;

  // 1) Header fields (§4b-3.2.1)
  if (trim_ws(spec.file_identifier).empty()) {
    add_diag(report, "MissingHeaderField", ImIssueSeverity::Invalid,
             "file_identifier", "MI_Metadata file_identifier is required");
  }
  if (trim_ws(spec.dataset_title).empty()) {
    add_diag(report, "MissingHeaderField", ImIssueSeverity::Invalid,
             "dataset_title", "MI_Metadata dataset_title is required");
  }
  if (trim_ws(spec.product_specification).empty()) {
    add_diag(report, "MissingHeaderField", ImIssueSeverity::Invalid,
             "product_specification", "MI_Metadata product_specification is required");
  }
  if (trim_ws(spec.date_stamp).empty()) {
    add_diag(report, "MissingHeaderField", ImIssueSeverity::Invalid,
             "date_stamp", "MI_Metadata date_stamp is required");
  } else if (!is_valid_iso_date(spec.date_stamp)) {
    add_diag(report, "InvalidDateStamp", ImIssueSeverity::Invalid,
             "date_stamp", "date_stamp must be YYYY-MM-DD, got '" + spec.date_stamp + "'");
  }

  // 2) Table 4b-1 package prefixes
  std::unordered_set<std::string> seen_pkgs;
  for (const auto& raw_pref : spec.used_packages) {
    const std::string pref = trim_ws(raw_pref);
    if (pref.empty()) continue;
    ImPackageDescriptor desc;
    if (lookup_part4b_package(pref, &desc)) {
      if (seen_pkgs.insert(desc.prefix).second) {
        report.resolved_packages.push_back(std::move(desc));
      }
    } else {
      add_diag(report, "UnknownPackagePrefix", ImIssueSeverity::Invalid, pref,
               "Package prefix '" + pref + "' is not in S-100 Part 4b Table 4b-1");
    }
  }

  // 3) Spatial Representation (§4b-3.2.3)
  if (!spec.georectified.present && !spec.georeferenceable.present) {
    add_diag(report, "MissingSpatialRepresentation", ImIssueSeverity::Warning,
             "spatialRepresentation",
             "Neither MI_Georectified nor MI_Georeferenceable is provided");
  }
  if (spec.georectified.present) {
    report.gcp_count = spec.georectified.gcps.size();
    if (spec.georectified.check_point_availability && spec.georectified.gcps.empty()) {
      add_diag(report, "MissingCheckPoints", ImIssueSeverity::Invalid,
               "MI_Georectified",
               "check_point_availability is true but no MI_GCP entries were provided");
    }
    std::unordered_set<std::string> gcp_ids;
    for (const auto& gcp : spec.georectified.gcps) {
      const std::string gid = gcp.gcp_id.empty() ? "gcp" : gcp.gcp_id;
      if (!gcp.gcp_id.empty() && !gcp_ids.insert(gcp.gcp_id).second) {
        add_diag(report, "DuplicateIdentifier", ImIssueSeverity::Invalid,
                 "gcp:" + gcp.gcp_id, "Duplicate MI_GCP identifier '" + gcp.gcp_id + "'");
      }
      const bool coords_ok =
          std::isfinite(gcp.grid_x) && std::isfinite(gcp.grid_y) &&
          std::isfinite(gcp.geo_lon) && std::isfinite(gcp.geo_lat) &&
          gcp.geo_lon >= -180.0 && gcp.geo_lon <= 180.0 &&
          gcp.geo_lat >= -90.0 && gcp.geo_lat <= 90.0 &&
          (!gcp.has_accuracy_m || (std::isfinite(gcp.accuracy_m) && gcp.accuracy_m >= 0.0));
      if (!coords_ok) {
        add_diag(report, "InvalidGcpCoordinate", ImIssueSeverity::Invalid,
                 gid, "MI_GCP coordinates or accuracy_m out of valid range");
      }
    }
  }
  if (spec.georeferenceable.present) {
    if (spec.georeferenceable.control_point_availability &&
        trim_ws(spec.georeferenceable.geolocation_info_id).empty()) {
      add_diag(report, "MissingGeolocationInfo", ImIssueSeverity::Invalid,
               "MI_Georeferenceable",
               "control_point_availability is true but geolocation_info_id is empty");
    }
  }

  // 4) Content Info, Bands & Range Elements (§4b-3.2.4)
  if (spec.content.present) {
    if (trim_ws(spec.content.attribute_description).empty()) {
      add_diag(report, "MissingHeaderField", ImIssueSeverity::Invalid,
               "content.attribute_description",
               "MI_CoverageDescription attribute_description is required");
    }
    if (spec.content.has_cloud_cover) {
      if (!std::isfinite(spec.content.cloud_cover_percentage) ||
          spec.content.cloud_cover_percentage < 0.0 ||
          spec.content.cloud_cover_percentage > 100.0) {
        add_diag(report, "InvalidCloudCover", ImIssueSeverity::Invalid,
                 "MI_ImageDescription",
                 "cloud_cover_percentage must be within [0, 100]");
      }
    }
    report.band_count = spec.content.bands.size();
    std::unordered_set<std::string> band_ids;
    for (const auto& b : spec.content.bands) {
      const std::string bid = b.band_id.empty() ? "band" : b.band_id;
      if (!b.band_id.empty() && !band_ids.insert(b.band_id).second) {
        add_diag(report, "DuplicateIdentifier", ImIssueSeverity::Invalid,
                 "band:" + b.band_id, "Duplicate MI_Band identifier '" + b.band_id + "'");
      }
      if (b.bits_per_value <= 0) {
        add_diag(report, "InvalidBandBits", ImIssueSeverity::Invalid, bid,
                 "MI_Band bits_per_value must be > 0");
      }
      if (b.has_min_value && b.has_max_value && b.min_value > b.max_value) {
        add_diag(report, "InvalidBandRange", ImIssueSeverity::Invalid, bid,
                 "MI_Band min_value exceeds max_value");
      }
    }

    report.range_element_count = spec.content.range_elements.size();
    for (const auto& re : spec.content.range_elements) {
      if (trim_ws(re.name).empty() || trim_ws(re.definition).empty() ||
          re.range_elements.empty()) {
        add_diag(report, "InvalidRangeElement", ImIssueSeverity::Invalid,
                 re.name.empty() ? "MI_RangeElementDescription" : re.name,
                 "MI_RangeElementDescription requires non-empty name, definition, and >=1 range_elements");
      }
    }
  }

  // 5) Quality Usability & Lineage Process Steps (§4b-3.2.2)
  for (const auto& u : spec.usabilities) {
    if (u.suitability == ImSuitability::Unsuitable) {
      add_diag(report, "UnsuitableForApplication", ImIssueSeverity::Warning,
               u.usability_id.empty() ? u.target_application : u.usability_id,
               "QE_Usability marks dataset unsuitable for '" + u.target_application + "'");
    }
  }

  report.process_step_count = spec.process_steps.size();
  std::unordered_set<std::string> step_ids;
  for (const auto& ps : spec.process_steps) {
    if (!ps.step_id.empty() && !step_ids.insert(ps.step_id).second) {
      add_diag(report, "DuplicateIdentifier", ImIssueSeverity::Invalid,
               "process_step:" + ps.step_id,
               "Duplicate LE_ProcessStep identifier '" + ps.step_id + "'");
    }
  }

  // 6) Acquisition Information & cross-references (§4b-3.2.5)
  const auto& acq = spec.acquisition;
  report.platform_count = acq.platforms.size();
  report.instrument_count = acq.instruments.size();
  report.event_count = acq.events.size();
  report.pass_count = acq.passes.size();

  std::unordered_set<std::string> platform_ids;
  for (const auto& p : acq.platforms) {
    if (!p.platform_id.empty() && !platform_ids.insert(p.platform_id).second) {
      add_diag(report, "DuplicateIdentifier", ImIssueSeverity::Invalid,
               "platform:" + p.platform_id,
               "Duplicate MI_Platform identifier '" + p.platform_id + "'");
    }
  }

  std::unordered_set<std::string> instrument_ids;
  for (const auto& inst : acq.instruments) {
    if (!inst.instrument_id.empty() && !instrument_ids.insert(inst.instrument_id).second) {
      add_diag(report, "DuplicateIdentifier", ImIssueSeverity::Invalid,
               "instrument:" + inst.instrument_id,
               "Duplicate MI_Instrument identifier '" + inst.instrument_id + "'");
    }
    if (!inst.mounted_on_platform_id.empty() &&
        platform_ids.count(inst.mounted_on_platform_id) == 0) {
      add_diag(report, "UnresolvedPlatformRef", ImIssueSeverity::Invalid,
               inst.instrument_id.empty() ? "MI_Instrument" : inst.instrument_id,
               "mounted_on_platform_id '" + inst.mounted_on_platform_id +
                   "' does not match any declared MI_Platform");
    }
  }

  std::unordered_set<std::string> event_ids;
  for (const auto& ev : acq.events) {
    if (!ev.event_id.empty() && !event_ids.insert(ev.event_id).second) {
      add_diag(report, "DuplicateIdentifier", ImIssueSeverity::Invalid,
               "event:" + ev.event_id,
               "Duplicate MI_Event identifier '" + ev.event_id + "'");
    }
  }

  std::unordered_set<std::string> pass_ids;
  for (const auto& pass : acq.passes) {
    if (!pass.pass_id.empty() && !pass_ids.insert(pass.pass_id).second) {
      add_diag(report, "DuplicateIdentifier", ImIssueSeverity::Invalid,
               "platform_pass:" + pass.pass_id,
               "Duplicate MI_PlatformPass identifier '" + pass.pass_id + "'");
    }
    if (!pass.related_event_id.empty() && event_ids.count(pass.related_event_id) == 0) {
      add_diag(report, "UnresolvedEventRef", ImIssueSeverity::Invalid,
               pass.pass_id.empty() ? "MI_PlatformPass" : pass.pass_id,
               "related_event_id '" + pass.related_event_id +
                   "' does not match any declared MI_Event");
    }
  }

  // 7) Deterministic verdict: Invalid > Warning > Valid
  report.invalid_issue_count = 0;
  report.warning_issue_count = 0;
  for (const auto& d : report.diagnostics) {
    if (d.severity == ImIssueSeverity::Invalid) {
      ++report.invalid_issue_count;
    } else {
      ++report.warning_issue_count;
    }
  }
  if (report.invalid_issue_count > 0) {
    report.verdict = ImVerdict::Invalid;
  } else if (report.warning_issue_count > 0) {
    report.verdict = ImVerdict::Warning;
  } else {
    report.verdict = ImVerdict::Valid;
  }

  return report;
}

bool parse_imagery_gridded_metadata_ini(std::string_view text,
                                        ImageryGriddedMetadataSpec* out,
                                        std::string* error) {
  if (!out) {
    if (error) *error = "output spec pointer is null";
    return false;
  }
  ImageryGriddedMetadataSpec spec;
  std::string section;
  std::string section_type;
  std::string section_id;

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
      section_type.clear();
      section_id.clear();

      if (section == "metadata") {
        section_type = "metadata";
      } else if (section == "georectified") {
        section_type = "georectified";
        spec.georectified.present = true;
      } else if (section == "georeferenceable") {
        section_type = "georeferenceable";
        spec.georeferenceable.present = true;
      } else if (section == "content") {
        section_type = "content";
        spec.content.present = true;
      } else {
        const std::size_t dot = section.find('.');
        if (dot == std::string::npos || dot == 0 || dot + 1 >= section.size()) {
          return fail(line_no, "unknown section '[" + section + "]'");
        }
        section_type = section.substr(0, dot);
        section_id = section.substr(dot + 1);
        if (section_type == "gcp") {
          spec.georectified.present = true;
          ImGcp g;
          g.gcp_id = section_id;
          spec.georectified.gcps.push_back(std::move(g));
        } else if (section_type == "band") {
          spec.content.present = true;
          ImBand b;
          b.band_id = section_id;
          spec.content.bands.push_back(std::move(b));
        } else if (section_type == "range_element") {
          spec.content.present = true;
          ImRangeElementDescription r;
          r.name = section_id;
          spec.content.range_elements.push_back(std::move(r));
        } else if (section_type == "coverage_result") {
          ImCoverageResult c;
          c.result_id = section_id;
          spec.coverage_results.push_back(std::move(c));
        } else if (section_type == "usability") {
          ImUsability u;
          u.usability_id = section_id;
          spec.usabilities.push_back(std::move(u));
        } else if (section_type == "process_step") {
          ImProcessStep p;
          p.step_id = section_id;
          spec.process_steps.push_back(std::move(p));
        } else if (section_type == "platform") {
          ImPlatform p;
          p.platform_id = section_id;
          spec.acquisition.platforms.push_back(std::move(p));
        } else if (section_type == "instrument") {
          ImInstrument inst;
          inst.instrument_id = section_id;
          spec.acquisition.instruments.push_back(std::move(inst));
        } else if (section_type == "operation") {
          ImOperation op;
          op.operation_id = section_id;
          spec.acquisition.operations.push_back(std::move(op));
        } else if (section_type == "objective") {
          ImObjective obj;
          obj.objective_id = section_id;
          spec.acquisition.objectives.push_back(std::move(obj));
        } else if (section_type == "requirement") {
          ImRequirement req;
          req.requirement_id = section_id;
          spec.acquisition.requirements.push_back(std::move(req));
        } else if (section_type == "plan") {
          ImPlan pl;
          spec.acquisition.plans.push_back(std::move(pl));
        } else if (section_type == "event") {
          ImEvent ev;
          ev.event_id = section_id;
          spec.acquisition.events.push_back(std::move(ev));
        } else if (section_type == "platform_pass") {
          ImPlatformPass pp;
          pp.pass_id = section_id;
          spec.acquisition.passes.push_back(std::move(pp));
        } else {
          return fail(line_no, "unknown section '[" + section + "]'");
        }
      }
      continue;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos || section_type.empty()) {
      return fail(line_no, "expected key=value inside a valid section");
    }
    const std::string key = trim_ws(std::string_view(line).substr(0, eq));
    const std::string val = trim_ws(std::string_view(line).substr(eq + 1));

    if (section_type == "metadata") {
      if (key == "file_identifier") spec.file_identifier = val;
      else if (key == "dataset_title") spec.dataset_title = val;
      else if (key == "product_specification") spec.product_specification = val;
      else if (key == "metadata_standard_name") spec.metadata_standard_name = val;
      else if (key == "date_stamp") spec.date_stamp = val;
      else if (key == "reference_system") spec.reference_system = val;
      else if (key == "used_packages") spec.used_packages = split_csv(val);
      else return fail(line_no, "unknown key '" + key + "' in [metadata]");
    } else if (section_type == "georectified") {
      if (key == "present") {
        if (!parse_bool_strict(val, &spec.georectified.present))
          return fail(line_no, "invalid boolean for present");
      } else if (key == "check_point_availability") {
        if (!parse_bool_strict(val, &spec.georectified.check_point_availability))
          return fail(line_no, "invalid boolean for check_point_availability");
      } else if (key == "transformation_dimension_availability") {
        if (!parse_bool_strict(val, &spec.georectified.transformation_dimension_availability))
          return fail(line_no, "invalid boolean for transformation_dimension_availability");
      } else if (key == "cell_geometry") {
        const std::string low = to_lower_ascii(val);
        if (low == "point") spec.georectified.cell_geometry = ImCellGeometry::Point;
        else if (low == "area") spec.georectified.cell_geometry = ImCellGeometry::Area;
        else if (low == "voxel") spec.georectified.cell_geometry = ImCellGeometry::Voxel;
        else return fail(line_no, "invalid cell_geometry '" + val + "'");
      } else {
        return fail(line_no, "unknown key '" + key + "' in [georectified]");
      }
    } else if (section_type == "gcp") {
      auto& g = spec.georectified.gcps.back();
      if (key == "gcp_id") g.gcp_id = val;
      else if (key == "grid_x") {
        if (!parse_double_strict(val, &g.grid_x)) return fail(line_no, "invalid grid_x");
      } else if (key == "grid_y") {
        if (!parse_double_strict(val, &g.grid_y)) return fail(line_no, "invalid grid_y");
      } else if (key == "geo_lon") {
        if (!parse_double_strict(val, &g.geo_lon)) return fail(line_no, "invalid geo_lon");
      } else if (key == "geo_lat") {
        if (!parse_double_strict(val, &g.geo_lat)) return fail(line_no, "invalid geo_lat");
      } else if (key == "accuracy_m") {
        if (!parse_double_strict(val, &g.accuracy_m)) return fail(line_no, "invalid accuracy_m");
        g.has_accuracy_m = true;
      } else {
        return fail(line_no, "unknown key '" + key + "' in [gcp.*]");
      }
    } else if (section_type == "georeferenceable") {
      if (key == "present") {
        if (!parse_bool_strict(val, &spec.georeferenceable.present))
          return fail(line_no, "invalid boolean for present");
      } else if (key == "control_point_availability") {
        if (!parse_bool_strict(val, &spec.georeferenceable.control_point_availability))
          return fail(line_no, "invalid boolean for control_point_availability");
      } else if (key == "orientation_parameter_availability") {
        if (!parse_bool_strict(val, &spec.georeferenceable.orientation_parameter_availability))
          return fail(line_no, "invalid boolean for orientation_parameter_availability");
      } else if (key == "geolocation_info_id") {
        spec.georeferenceable.geolocation_info_id = val;
      } else {
        return fail(line_no, "unknown key '" + key + "' in [georeferenceable]");
      }
    } else if (section_type == "content") {
      if (key == "present") {
        if (!parse_bool_strict(val, &spec.content.present))
          return fail(line_no, "invalid boolean for present");
      } else if (key == "kind") {
        const std::string low = to_lower_ascii(val);
        if (low == "coverage") spec.content.kind = ImContentKind::Coverage;
        else if (low == "image") spec.content.kind = ImContentKind::Image;
        else return fail(line_no, "invalid content kind '" + val + "'");
      } else if (key == "attribute_description") {
        spec.content.attribute_description = val;
      } else if (key == "content_type") {
        spec.content.content_type = val;
      } else if (key == "cloud_cover_percentage") {
        if (!parse_double_strict(val, &spec.content.cloud_cover_percentage))
          return fail(line_no, "invalid cloud_cover_percentage");
        spec.content.has_cloud_cover = true;
      } else {
        return fail(line_no, "unknown key '" + key + "' in [content]");
      }
    } else if (section_type == "band") {
      auto& b = spec.content.bands.back();
      if (key == "band_id") b.band_id = val;
      else if (key == "units") b.units = val;
      else if (key == "min_value") {
        if (!parse_double_strict(val, &b.min_value)) return fail(line_no, "invalid min_value");
        b.has_min_value = true;
      } else if (key == "max_value") {
        if (!parse_double_strict(val, &b.max_value)) return fail(line_no, "invalid max_value");
        b.has_max_value = true;
      } else if (key == "bits_per_value") {
        if (!parse_int_strict(val, &b.bits_per_value)) return fail(line_no, "invalid bits_per_value");
      } else if (key == "peak_response") {
        if (!parse_double_strict(val, &b.peak_response)) return fail(line_no, "invalid peak_response");
        b.has_peak_response = true;
      } else if (key == "transfer_function") {
        const std::string low = to_lower_ascii(val);
        if (low == "unspecified") b.transfer_function = ImTransferFunctionType::Unspecified;
        else if (low == "linear") b.transfer_function = ImTransferFunctionType::Linear;
        else if (low == "logarithmic") b.transfer_function = ImTransferFunctionType::Logarithmic;
        else if (low == "exponential") b.transfer_function = ImTransferFunctionType::Exponential;
        else return fail(line_no, "invalid transfer_function '" + val + "'");
      } else {
        return fail(line_no, "unknown key '" + key + "' in [band.*]");
      }
    } else if (section_type == "range_element") {
      auto& r = spec.content.range_elements.back();
      if (key == "name") r.name = val;
      else if (key == "definition") r.definition = val;
      else if (key == "range_elements") r.range_elements = split_csv(val);
      else return fail(line_no, "unknown key '" + key + "' in [range_element.*]");
    } else if (section_type == "coverage_result") {
      auto& c = spec.coverage_results.back();
      if (key == "result_id") c.result_id = val;
      else if (key == "spatial_representation_type") c.spatial_representation_type = val;
      else if (key == "result_format") c.result_format = val;
      else if (key == "result_file") c.result_file = val;
      else return fail(line_no, "unknown key '" + key + "' in [coverage_result.*]");
    } else if (section_type == "usability") {
      auto& u = spec.usabilities.back();
      if (key == "usability_id") u.usability_id = val;
      else if (key == "target_application") u.target_application = val;
      else if (key == "summary") u.summary = val;
      else if (key == "suitability") {
        const std::string low = to_lower_ascii(val);
        if (low == "suitable") u.suitability = ImSuitability::Suitable;
        else if (low == "conditional") u.suitability = ImSuitability::Conditional;
        else if (low == "unsuitable") u.suitability = ImSuitability::Unsuitable;
        else return fail(line_no, "invalid suitability '" + val + "'");
      } else {
        return fail(line_no, "unknown key '" + key + "' in [usability.*]");
      }
    } else if (section_type == "process_step") {
      auto& p = spec.process_steps.back();
      if (key == "step_id") p.step_id = val;
      else if (key == "description") p.description = val;
      else if (key == "date_time") p.date_time = val;
      else if (key == "processing_id") p.processing_id = val;
      else if (key == "software_reference") p.software_reference = val;
      else if (key == "procedure_description") p.procedure_description = val;
      else if (key == "runtime_parameters") p.runtime_parameters = val;
      else if (key == "algorithm_id") p.algorithm_id = val;
      else if (key == "algorithm_citation") p.algorithm_citation = val;
      else if (key == "algorithm_description") p.algorithm_description = val;
      else if (key == "report_name") p.report_name = val;
      else if (key == "report_file_type") p.report_file_type = val;
      else if (key == "source_id") p.source_id = val;
      else if (key == "source_processed_level") p.source_processed_level = val;
      else if (key == "source_resolution_m") {
        if (!parse_double_strict(val, &p.source_resolution_m))
          return fail(line_no, "invalid source_resolution_m");
        p.has_source_resolution_m = true;
      } else {
        return fail(line_no, "unknown key '" + key + "' in [process_step.*]");
      }
    } else if (section_type == "platform") {
      auto& p = spec.acquisition.platforms.back();
      if (key == "platform_id") p.platform_id = val;
      else if (key == "description") p.description = val;
      else return fail(line_no, "unknown key '" + key + "' in [platform.*]");
    } else if (section_type == "instrument") {
      auto& inst = spec.acquisition.instruments.back();
      if (key == "instrument_id") inst.instrument_id = val;
      else if (key == "instrument_type") inst.instrument_type = val;
      else if (key == "mounted_on_platform_id") inst.mounted_on_platform_id = val;
      else return fail(line_no, "unknown key '" + key + "' in [instrument.*]");
    } else if (section_type == "operation") {
      auto& op = spec.acquisition.operations.back();
      if (key == "operation_id") op.operation_id = val;
      else if (key == "description") op.description = val;
      else if (key == "status") op.status = val;
      else return fail(line_no, "unknown key '" + key + "' in [operation.*]");
    } else if (section_type == "objective") {
      auto& obj = spec.acquisition.objectives.back();
      if (key == "objective_id") obj.objective_id = val;
      else if (key == "objective_type") obj.objective_type = val;
      else if (key == "function") obj.function = val;
      else return fail(line_no, "unknown key '" + key + "' in [objective.*]");
    } else if (section_type == "requirement") {
      auto& req = spec.acquisition.requirements.back();
      if (key == "requirement_id") req.requirement_id = val;
      else if (key == "priority") req.priority = val;
      else return fail(line_no, "unknown key '" + key + "' in [requirement.*]");
    } else if (section_type == "plan") {
      auto& pl = spec.acquisition.plans.back();
      if (key == "plan_type") pl.plan_type = val;
      else if (key == "status") pl.status = val;
      else return fail(line_no, "unknown key '" + key + "' in [plan.*]");
    } else if (section_type == "event") {
      auto& ev = spec.acquisition.events.back();
      if (key == "event_id") ev.event_id = val;
      else if (key == "trigger") ev.trigger = val;
      else if (key == "context") ev.context = val;
      else if (key == "sequence") ev.sequence = val;
      else if (key == "time_iso") ev.time_iso = val;
      else return fail(line_no, "unknown key '" + key + "' in [event.*]");
    } else if (section_type == "platform_pass") {
      auto& pp = spec.acquisition.passes.back();
      if (key == "pass_id") pp.pass_id = val;
      else if (key == "related_event_id") pp.related_event_id = val;
      else return fail(line_no, "unknown key '" + key + "' in [platform_pass.*]");
    }
  }

  *out = std::move(spec);
  return true;
}

bool load_imagery_gridded_metadata_file(const std::filesystem::path& path,
                                        ImageryGriddedMetadataSpec* out,
                                        std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "failed to open imagery metadata file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  if (!ifs.good() && !ifs.eof()) {
    if (error) *error = "failed to read imagery metadata file: " + path.string();
    return false;
  }
  return parse_imagery_gridded_metadata_ini(oss.str(), out, error);
}

std::string format_imagery_gridded_metadata_text(
    const ImageryGriddedMetadataReport& report) {
  auto verdict_str = [](ImVerdict v) -> const char* {
    switch (v) {
      case ImVerdict::Valid: return "VALID";
      case ImVerdict::Warning: return "WARNING";
      case ImVerdict::Invalid: return "INVALID";
    }
    return "INVALID";
  };

  std::ostringstream oss;
  oss << "S-100 Part 4b Imagery & Gridded Metadata Audit\n";
  oss << "Verdict: " << verdict_str(report.verdict) << "\n";
  oss << "FileIdentifier: " << (report.file_identifier.empty() ? "-" : report.file_identifier) << "\n";
  oss << "DatasetTitle: " << (report.dataset_title.empty() ? "-" : report.dataset_title) << "\n";
  oss << "ProductSpecification: " << (report.product_specification.empty() ? "-" : report.product_specification) << "\n";
  oss << "MetadataStandard: " << (report.metadata_standard_name.empty() ? "-" : report.metadata_standard_name) << "\n";
  oss << "DateStamp: " << (report.date_stamp.empty() ? "-" : report.date_stamp) << "\n";
  if (!report.reference_system.empty()) {
    oss << "ReferenceSystem: " << report.reference_system << "\n";
  }
  oss << "Packages:";
  if (report.resolved_packages.empty()) {
    oss << " NONE";
  } else {
    for (const auto& pkg : report.resolved_packages) {
      oss << " " << pkg.prefix << "(" << pkg.standard << ")";
    }
  }
  oss << "\n";
  oss << "Counts: gcps=" << report.gcp_count
      << " bands=" << report.band_count
      << " range_elements=" << report.range_element_count
      << " process_steps=" << report.process_step_count
      << " platforms=" << report.platform_count
      << " instruments=" << report.instrument_count
      << " events=" << report.event_count
      << " passes=" << report.pass_count << "\n";
  oss << "Issues: invalid=" << report.invalid_issue_count
      << " warning=" << report.warning_issue_count << "\n";
  for (const auto& d : report.diagnostics) {
    oss << "Diag [" << (d.severity == ImIssueSeverity::Invalid ? "INVALID" : "WARNING")
        << "] " << d.code << " (" << d.subject << "): " << d.detail << "\n";
  }
  return oss.str();
}

} // namespace s100
