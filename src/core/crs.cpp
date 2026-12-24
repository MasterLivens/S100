#include "s100/crs.hpp"

#include <cctype>
#include <cmath>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <utility>

namespace s100 {
namespace {

std::string trim_copy(std::string_view s) {
  std::size_t start = 0;
  while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) ++start;
  std::size_t end = s.size();
  while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) --end;
  return std::string(s.substr(start, end - start));
}

std::string normalize_key(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    if (c == '_' || c == '-' || std::isspace(static_cast<unsigned char>(c))) continue;
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

std::vector<std::string> split_csv(std::string_view s) {
  std::vector<std::string> out;
  std::size_t p = 0;
  while (p <= s.size()) {
    const std::size_t c = s.find(',', p);
    const std::string_view part =
        (c == std::string_view::npos) ? s.substr(p) : s.substr(p, c - p);
    const std::string t = trim_copy(part);
    if (!t.empty()) out.push_back(t);
    if (c == std::string_view::npos) break;
    p = c + 1;
  }
  return out;
}

bool parse_double_strict(std::string_view sv, double* out) {
  const std::string t = trim_copy(sv);
  if (t.empty()) return false;
  std::size_t idx = 0;
  try {
    const double v = std::stod(t, &idx);
    if (idx != t.size()) return false;
    *out = v;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_int64_strict(std::string_view sv, std::int64_t* out) {
  const std::string t = trim_copy(sv);
  if (t.empty()) return false;
  std::size_t idx = 0;
  try {
    const long long v = std::stoll(t, &idx, 10);
    if (idx != t.size()) return false;
    *out = static_cast<std::int64_t>(v);
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_bool_strict(std::string_view sv, bool* out) {
  const std::string k = normalize_key(sv);
  if (k == "true" || k == "1" || k == "yes") { *out = true; return true; }
  if (k == "false" || k == "0" || k == "no") { *out = false; return true; }
  return false;
}

bool parse_crs_kind(std::string_view sv, CrsKind* out) {
  const std::string k = normalize_key(sv);
  if (k == "geodetic" || k == "geodeticcrs") { *out = CrsKind::Geodetic; return true; }
  if (k == "projected" || k == "projectedcrs") { *out = CrsKind::Projected; return true; }
  if (k == "vertical" || k == "verticalcrs") { *out = CrsKind::Vertical; return true; }
  if (k == "image" || k == "imagecrs") { *out = CrsKind::Image; return true; }
  if (k == "compound" || k == "compoundcrs") { *out = CrsKind::Compound; return true; }
  return false;
}

bool parse_cs_kind(std::string_view sv, CrsCsKind* out) {
  const std::string k = normalize_key(sv);
  if (k == "ellipsoidal" || k == "ellipsoidalcs") { *out = CrsCsKind::Ellipsoidal; return true; }
  if (k == "cartesian" || k == "cartesiancs") { *out = CrsCsKind::Cartesian; return true; }
  if (k == "vertical" || k == "verticalcs") { *out = CrsCsKind::Vertical; return true; }
  if (k == "affine" || k == "affinecs") { *out = CrsCsKind::Affine; return true; }
  return false;
}

bool parse_datum_kind(std::string_view sv, CrsDatumKind* out) {
  const std::string k = normalize_key(sv);
  if (k == "geodetic" || k == "geodeticdatum") { *out = CrsDatumKind::Geodetic; return true; }
  if (k == "vertical" || k == "verticaldatum") { *out = CrsDatumKind::Vertical; return true; }
  if (k == "image" || k == "imagedatum") { *out = CrsDatumKind::Image; return true; }
  return false;
}

bool parse_axis_dir(std::string_view sv, CrsAxisDirection* out) {
  const std::string k = normalize_key(sv);
  if (k == "north") { *out = CrsAxisDirection::North; return true; }
  if (k == "east") { *out = CrsAxisDirection::East; return true; }
  if (k == "south") { *out = CrsAxisDirection::South; return true; }
  if (k == "west") { *out = CrsAxisDirection::West; return true; }
  if (k == "up") { *out = CrsAxisDirection::Up; return true; }
  if (k == "down") { *out = CrsAxisDirection::Down; return true; }
  if (k == "geocentricx") { *out = CrsAxisDirection::GeocentricX; return true; }
  if (k == "geocentricy") { *out = CrsAxisDirection::GeocentricY; return true; }
  if (k == "geocentricz") { *out = CrsAxisDirection::GeocentricZ; return true; }
  if (k == "displayleft") { *out = CrsAxisDirection::DisplayLeft; return true; }
  if (k == "displayright") { *out = CrsAxisDirection::DisplayRight; return true; }
  if (k == "displayup") { *out = CrsAxisDirection::DisplayUp; return true; }
  if (k == "displaydown") { *out = CrsAxisDirection::DisplayDown; return true; }
  return false;
}

bool parse_range_meaning(std::string_view sv, CrsRangeMeaning* out) {
  const std::string k = normalize_key(sv);
  if (k.empty() || k == "unspecified") { *out = CrsRangeMeaning::Unspecified; return true; }
  if (k == "exact") { *out = CrsRangeMeaning::Exact; return true; }
  if (k == "wraparound") { *out = CrsRangeMeaning::WrapAround; return true; }
  return false;
}

bool parse_op_kind(std::string_view sv, CrsOperationKind* out) {
  const std::string k = normalize_key(sv);
  if (k == "conversion") { *out = CrsOperationKind::Conversion; return true; }
  if (k == "transformation") { *out = CrsOperationKind::Transformation; return true; }
  if (k == "concatenated" || k == "concatenatedoperation") {
    *out = CrsOperationKind::Concatenated; return true;
  }
  return false;
}

const char* verdict_to_str(CrsVerdict v) {
  switch (v) {
    case CrsVerdict::Valid: return "VALID";
    case CrsVerdict::Warning: return "WARNING";
    case CrsVerdict::Invalid: return "INVALID";
  }
  return "VALID";
}

const char* crs_kind_str(CrsKind k) {
  switch (k) {
    case CrsKind::Geodetic: return "GeodeticCRS";
    case CrsKind::Projected: return "ProjectedCRS";
    case CrsKind::Vertical: return "VerticalCRS";
    case CrsKind::Image: return "ImageCRS";
    case CrsKind::Compound: return "CompoundCRS";
  }
  return "GeodeticCRS";
}

const char* datum_kind_str(CrsDatumKind k) {
  switch (k) {
    case CrsDatumKind::Geodetic: return "GeodeticDatum";
    case CrsDatumKind::Vertical: return "VerticalDatum";
    case CrsDatumKind::Image: return "ImageDatum";
  }
  return "GeodeticDatum";
}

const char* op_kind_str(CrsOperationKind k) {
  switch (k) {
    case CrsOperationKind::Conversion: return "Conversion";
    case CrsOperationKind::Transformation: return "Transformation";
    case CrsOperationKind::Concatenated: return "ConcatenatedOp";
  }
  return "Conversion";
}

}  // namespace

CrsAuditReport evaluate_crs_audit(const CrsAuditSpec& spec) {
  CrsAuditReport report;
  report.crs_count = spec.crss.size();
  report.datum_count = spec.datums.size();
  report.operation_count = spec.operations.size();

  std::set<std::string> seen_ids;
  std::map<std::string, CrsVerdict> obj_status;

  auto add_issue = [&](const std::string& oid, const std::string& code,
                       CrsIssueSeverity sev, const std::string& detail) {
    report.issues.push_back(CrsAuditIssue{oid, code, sev, detail});
    auto& st = obj_status[oid];
    if (sev == CrsIssueSeverity::Invalid) {
      ++report.invalid_issue_count;
      st = CrsVerdict::Invalid;
    } else {
      ++report.warning_issue_count;
      if (st != CrsVerdict::Invalid) st = CrsVerdict::Warning;
    }
  };

  auto check_id_and_name = [&](const std::string& oid, const CrsIdentifier& name) {
    if (obj_status.find(oid) == obj_status.end()) obj_status[oid] = CrsVerdict::Valid;
    if (!seen_ids.insert(oid).second) {
      add_issue(oid, "DuplicateCrsObjectId", CrsIssueSeverity::Invalid,
                "Duplicate object id: " + oid);
    }
    if (trim_copy(name.code).empty()) {
      add_issue(oid, "MissingIdentifierCode", CrsIssueSeverity::Invalid,
                "IO_IdentifiedObject.name.code must be non-empty");
    }
  };

  std::map<std::string, const CrsPrimeMeridian*> pm_map;
  std::map<std::string, const CrsEllipsoid*> ell_map;
  std::map<std::string, const CrsDatum*> datum_map;
  std::map<std::string, const CrsCoordinateSystem*> cs_map;
  std::map<std::string, const CrsDefinition*> crs_map;
  std::map<std::string, const CrsCoordinateOperation*> op_map;

  // 1. Prime Meridians
  for (const auto& pm : spec.prime_meridians) {
    check_id_and_name(pm.id, pm.name);
    pm_map[pm.id] = &pm;
    if (!std::isfinite(pm.greenwich_longitude) ||
        pm.greenwich_longitude < -180.0 || pm.greenwich_longitude > 180.0) {
      add_issue(pm.id, "InvalidPrimeMeridian", CrsIssueSeverity::Invalid,
                "greenwichLongitude must be finite in [-180, 180]");
    }
  }

  // 2. Ellipsoids
  for (const auto& el : spec.ellipsoids) {
    check_id_and_name(el.id, el.name);
    ell_map[el.id] = &el;
    if (!std::isfinite(el.semi_major_axis) || el.semi_major_axis <= 0.0) {
      add_issue(el.id, "InvalidEllipsoidSemiMajorAxis", CrsIssueSeverity::Invalid,
                "semiMajorAxis must be finite and > 0");
    }
    const int second_cnt = (el.has_semi_minor_axis ? 1 : 0) +
                           (el.has_inverse_flattening ? 1 : 0) +
                           (el.is_sphere ? 1 : 0);
    if (second_cnt != 1) {
      add_issue(el.id, "InvalidEllipsoidSecondParameter", CrsIssueSeverity::Invalid,
                "Exactly one of semiMinorAxis, inverseFlattening, or isSphere must be set");
    } else if (el.has_semi_minor_axis) {
      if (!std::isfinite(el.semi_minor_axis) || el.semi_minor_axis <= 0.0 ||
          el.semi_minor_axis > el.semi_major_axis) {
        add_issue(el.id, "InvalidEllipsoidSecondParameter", CrsIssueSeverity::Invalid,
                  "semiMinorAxis must satisfy 0 < b <= a");
      }
    } else if (el.has_inverse_flattening) {
      if (!std::isfinite(el.inverse_flattening) || el.inverse_flattening <= 1.0) {
        add_issue(el.id, "InvalidEllipsoidSecondParameter", CrsIssueSeverity::Invalid,
                  "inverseFlattening must be finite and > 1.0");
      }
    }
  }

  // 3. Datums
  for (const auto& d : spec.datums) {
    check_id_and_name(d.id, d.name);
    datum_map[d.id] = &d;
    bool has_scope = false;
    for (const auto& sc : d.scopes) {
      if (!trim_copy(sc).empty()) has_scope = true;
    }
    if (!has_scope) {
      add_issue(d.id, "MissingDatumScope", CrsIssueSeverity::Invalid,
                "CD_Datum requires at least one non-empty scope");
    }
    if (d.kind == CrsDatumKind::Geodetic) {
      if (d.ellipsoid_id.empty() || ell_map.count(d.ellipsoid_id) == 0 ||
          d.prime_meridian_id.empty() || pm_map.count(d.prime_meridian_id) == 0) {
        add_issue(d.id, "MissingDatumReference", CrsIssueSeverity::Invalid,
                  "GeodeticDatum requires valid ellipsoid_id and prime_meridian_id");
      }
    }
    if (trim_copy(d.domain_of_validity).empty()) {
      add_issue(d.id, "MissingDomainOfValidity", CrsIssueSeverity::Warning,
                "Datum missing domainOfValidity");
    }
  }

  // 4. Coordinate Systems & Axes
  for (const auto& cs : spec.coordinate_systems) {
    check_id_and_name(cs.id, cs.name);
    cs_map[cs.id] = &cs;
    if (cs.kind == CrsCsKind::Vertical) {
      if (cs.axes.size() != 1 ||
          (cs.axes[0].direction != CrsAxisDirection::Up &&
           cs.axes[0].direction != CrsAxisDirection::Down)) {
        add_issue(cs.id, "InvalidCoordinateSystemAxes", CrsIssueSeverity::Invalid,
                  "VerticalCS must have 1 axis with direction Up or Down");
      }
    } else if (cs.kind == CrsCsKind::Ellipsoidal) {
      if (cs.axes.size() != 2 && cs.axes.size() != 3) {
        add_issue(cs.id, "InvalidCoordinateSystemAxes", CrsIssueSeverity::Invalid,
                  "EllipsoidalCS must have 2 or 3 axes");
      }
    } else if (cs.axes.empty()) {
      add_issue(cs.id, "InvalidCoordinateSystemAxes", CrsIssueSeverity::Invalid,
                "CoordinateSystem must define at least 1 axis");
    }

    for (const auto& ax : cs.axes) {
      if (trim_copy(ax.abbrev).empty() || trim_copy(ax.unit).empty()) {
        add_issue(cs.id, "InvalidCoordinateSystemAxes", CrsIssueSeverity::Invalid,
                  "Axis '" + ax.id + "' requires non-empty abbrev and unit");
      }
      if (ax.has_min_value && ax.has_max_value) {
        if (!std::isfinite(ax.min_value) || !std::isfinite(ax.max_value) ||
            ax.min_value >= ax.max_value) {
          add_issue(cs.id, "InvalidAxisRange", CrsIssueSeverity::Invalid,
                    "Axis '" + ax.id + "' requires min_value < max_value");
        }
      }
    }
  }

  // Pre-index CRSs and Operations
  for (const auto& c : spec.crss) crs_map[c.id] = &c;
  for (const auto& o : spec.operations) op_map[o.id] = &o;

  // 5. CRSs
  for (const auto& c : spec.crss) {
    check_id_and_name(c.id, c.name);
    if (c.kind == CrsKind::Geodetic) {
      auto cs_it = cs_map.find(c.cs_id);
      if (cs_it == cs_map.end()) {
        add_issue(c.id, "InvalidCoordinateSystemAxes", CrsIssueSeverity::Invalid,
                  "GeodeticCRS references unknown cs_id");
      } else {
        const auto* cs = cs_it->second;
        const bool ok_ell = (cs->kind == CrsCsKind::Ellipsoidal &&
                             (cs->axes.size() == 2 || cs->axes.size() == 3));
        const bool ok_cart = (cs->kind == CrsCsKind::Cartesian && cs->axes.size() == 3);
        if (!ok_ell && !ok_cart) {
          add_issue(c.id, "InvalidCoordinateSystemAxes", CrsIssueSeverity::Invalid,
                    "GeodeticCRS requires 2D/3D EllipsoidalCS or 3D CartesianCS");
        }
      }
      auto d_it = datum_map.find(c.datum_id);
      if (d_it == datum_map.end() || d_it->second->kind != CrsDatumKind::Geodetic) {
        add_issue(c.id, "MissingDatumReference", CrsIssueSeverity::Invalid,
                  "GeodeticCRS requires GeodeticDatum");
      }
    } else if (c.kind == CrsKind::Projected) {
      auto b_it = crs_map.find(c.base_crs_id);
      if (b_it == crs_map.end() || b_it->second->kind != CrsKind::Geodetic) {
        add_issue(c.id, "InvalidProjectedCrsBase", CrsIssueSeverity::Invalid,
                  "ProjectedCRS base_crs_id must reference a GeodeticCRS");
      }
      auto cs_it = cs_map.find(c.cs_id);
      if (cs_it == cs_map.end() || cs_it->second->kind != CrsCsKind::Cartesian ||
          cs_it->second->axes.size() != 2) {
        add_issue(c.id, "InvalidProjectedCrsCs", CrsIssueSeverity::Invalid,
                  "ProjectedCRS cs_id must reference a 2D CartesianCS");
      }
    } else if (c.kind == CrsKind::Vertical) {
      if (c.is_ellipsoidal_height) {
        add_issue(c.id, "EllipsoidalHeightInVerticalCrs", CrsIssueSeverity::Invalid,
                  "VerticalCRS must not represent ellipsoidal height (S-100 §6-4.3)");
      }
      auto cs_it = cs_map.find(c.cs_id);
      if (cs_it == cs_map.end() || cs_it->second->kind != CrsCsKind::Vertical) {
        add_issue(c.id, "InvalidCoordinateSystemAxes", CrsIssueSeverity::Invalid,
                  "VerticalCRS requires VerticalCS");
      }
      auto d_it = datum_map.find(c.datum_id);
      if (d_it == datum_map.end() || d_it->second->kind != CrsDatumKind::Vertical) {
        add_issue(c.id, "MissingDatumReference", CrsIssueSeverity::Invalid,
                  "VerticalCRS requires VerticalDatum");
      }
    } else if (c.kind == CrsKind::Image) {
      auto cs_it = cs_map.find(c.cs_id);
      if (cs_it == cs_map.end() ||
          (cs_it->second->kind != CrsCsKind::Cartesian &&
           cs_it->second->kind != CrsCsKind::Affine)) {
        add_issue(c.id, "InvalidCoordinateSystemAxes", CrsIssueSeverity::Invalid,
                  "ImageCRS requires CartesianCS or AffineCS");
      }
      auto d_it = datum_map.find(c.datum_id);
      if (d_it == datum_map.end() || d_it->second->kind != CrsDatumKind::Image) {
        add_issue(c.id, "MissingDatumReference", CrsIssueSeverity::Invalid,
                  "ImageCRS requires ImageDatum");
      }
    } else if (c.kind == CrsKind::Compound) {
      if (c.component_crs_ids.size() < 2) {
        add_issue(c.id, "InsufficientCompoundComponents", CrsIssueSeverity::Invalid,
                  "CompoundCRS requires at least 2 component CRSs");
      }
      int horiz_count = 0;
      int vert_count = 0;
      bool has_3d_geodetic = false;
      for (const auto& comp_id : c.component_crs_ids) {
        auto it = crs_map.find(comp_id);
        if (it == crs_map.end() || it->second->kind == CrsKind::Compound) {
          add_issue(c.id, "MissingComponentCrs", CrsIssueSeverity::Invalid,
                    "CompoundCRS component '" + comp_id + "' missing or not SingleCRS");
          continue;
        }
        const auto* comp = it->second;
        if (comp->kind == CrsKind::Geodetic || comp->kind == CrsKind::Projected) {
          ++horiz_count;
          if (comp->kind == CrsKind::Geodetic) {
            auto cs_it = cs_map.find(comp->cs_id);
            if (cs_it != cs_map.end() && cs_it->second->axes.size() >= 3) {
              has_3d_geodetic = true;
            }
          }
        } else if (comp->kind == CrsKind::Vertical) {
          ++vert_count;
        }
      }
      if (horiz_count > 1 || vert_count > 1 || (has_3d_geodetic && vert_count > 0)) {
        add_issue(c.id, "DependentCompoundComponents", CrsIssueSeverity::Invalid,
                  "CompoundCRS components are not independent");
      }
    }
  }

  // 6. Coordinate Operations
  for (const auto& op : spec.operations) {
    check_id_and_name(op.id, op.name);
    if (op.kind == CrsOperationKind::Transformation) {
      if (op.source_crs_id.empty() || op.target_crs_id.empty() ||
          op.source_crs_id == op.target_crs_id ||
          crs_map.count(op.source_crs_id) == 0 ||
          crs_map.count(op.target_crs_id) == 0) {
        add_issue(op.id, "InvalidOperationCrs", CrsIssueSeverity::Invalid,
                  "Transformation requires distinct existing source and target CRSs");
      }
      if (trim_copy(op.operation_version).empty()) {
        add_issue(op.id, "MissingOperationVersion", CrsIssueSeverity::Warning,
                  "Transformation missing operationVersion");
      }
    } else if (op.kind == CrsOperationKind::Concatenated) {
      if (op.sub_operation_ids.size() < 2) {
        add_issue(op.id, "InsufficientSubOperations", CrsIssueSeverity::Invalid,
                  "ConcatenatedOperation requires at least 2 sub-operations");
      } else {
        bool broken = false;
        const CrsCoordinateOperation* prev = nullptr;
        for (std::size_t i = 0; i < op.sub_operation_ids.size(); ++i) {
          auto it = op_map.find(op.sub_operation_ids[i]);
          if (it == op_map.end()) {
            broken = true;
            break;
          }
          const auto* cur = it->second;
          if (i == 0 && !op.source_crs_id.empty() && cur->source_crs_id != op.source_crs_id) {
            broken = true;
          }
          if (prev && prev->target_crs_id != cur->source_crs_id) {
            broken = true;
          }
          if (i + 1 == op.sub_operation_ids.size() && !op.target_crs_id.empty() &&
              cur->target_crs_id != op.target_crs_id) {
            broken = true;
          }
          prev = cur;
        }
        if (broken) {
          add_issue(op.id, "BrokenOperationChain", CrsIssueSeverity::Invalid,
                    "ConcatenatedOperation sub-operation chain does not match source/target CRSs");
        }
      }
    }

    if (trim_copy(op.domain_of_validity).empty()) {
      add_issue(op.id, "MissingDomainOfValidity", CrsIssueSeverity::Warning,
                "Operation missing domainOfValidity");
    }

    for (const auto& p : op.parameters) {
      const int ucnt = (p.has_measure ? 1 : 0) +
                       (p.has_string_value ? 1 : 0) +
                       (p.has_integer_value ? 1 : 0) +
                       (p.has_boolean_value ? 1 : 0) +
                       (p.has_value_file ? 1 : 0);
      if (ucnt != 1 || (p.has_measure && !std::isfinite(p.measure_value))) {
        add_issue(op.id, "InvalidParameterValueUnion", CrsIssueSeverity::Invalid,
                  "Parameter '" + p.name + "' must set exactly one of the 5 union fields");
      }
    }
  }

  // Build summaries for CRSs, Datums, Operations
  for (const auto& c : spec.crss) {
    const CrsVerdict st = obj_status[c.id];
    if (st == CrsVerdict::Valid) ++report.valid_object_count;
    std::string det = !c.datum_id.empty() ? c.datum_id
                                          : (!c.base_crs_id.empty() ? c.base_crs_id
                                                                    : (c.component_crs_ids.empty()
                                                                           ? "-"
                                                                           : c.component_crs_ids[0] + "+..."));
    report.summaries.push_back(CrsObjectSummary{c.id, "CRS", crs_kind_str(c.kind), det, st});
  }
  for (const auto& d : spec.datums) {
    const CrsVerdict st = obj_status[d.id];
    if (st == CrsVerdict::Valid) ++report.valid_object_count;
    const std::string det = d.ellipsoid_id.empty() ? "-" : d.ellipsoid_id;
    report.summaries.push_back(CrsObjectSummary{d.id, "Datum", datum_kind_str(d.kind), det, st});
  }
  for (const auto& o : spec.operations) {
    const CrsVerdict st = obj_status[o.id];
    if (st == CrsVerdict::Valid) ++report.valid_object_count;
    const std::string det = o.source_crs_id + "->" + o.target_crs_id;
    report.summaries.push_back(CrsObjectSummary{o.id, "Operation", op_kind_str(o.kind), det, st});
  }

  if (report.invalid_issue_count > 0) {
    report.verdict = CrsVerdict::Invalid;
  } else if (report.warning_issue_count > 0) {
    report.verdict = CrsVerdict::Warning;
  } else {
    report.verdict = CrsVerdict::Valid;
  }

  return report;
}

bool parse_crs_ini(std::string_view text, CrsAuditSpec* out, std::string* error) {
  if (!out) {
    if (error) *error = "null output pointer";
    return false;
  }
  auto fail = [error](const std::string& msg) {
    if (error) *error = msg;
    return false;
  };

  struct RawSection {
    std::string kind;
    std::string id;
    std::map<std::string, std::string> kv;
  };
  std::vector<RawSection> sections;
  RawSection* cur = nullptr;

  std::size_t pos = 0;
  int line_no = 0;
  while (pos <= text.size()) {
    const std::size_t nl = text.find('\n', pos);
    std::string_view raw_line =
        (nl == std::string_view::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
    ++line_no;
    if (!raw_line.empty() && raw_line.back() == '\r') raw_line.remove_suffix(1);
    const std::string line = trim_copy(raw_line);
    if (!line.empty() && line[0] != '#' && line[0] != ';') {
      if (line.front() == '[' && line.back() == ']') {
        const std::string hdr = trim_copy(std::string_view(line).substr(1, line.size() - 2));
        const std::size_t dot = hdr.find('.');
        if (dot == std::string::npos || dot == 0 || dot + 1 >= hdr.size()) {
          return fail("line " + std::to_string(line_no) + ": invalid section [" + hdr + "]");
        }
        const std::string kind = hdr.substr(0, dot);
        const std::string id = hdr.substr(dot + 1);
        if (kind != "prime_meridian" && kind != "ellipsoid" && kind != "datum" &&
            kind != "cs" && kind != "axis" && kind != "crs" &&
            kind != "operation" && kind != "param") {
          return fail("line " + std::to_string(line_no) + ": unknown section [" + hdr + "]");
        }
        sections.push_back(RawSection{kind, id, {}});
        cur = &sections.back();
      } else {
        if (!cur) return fail("line " + std::to_string(line_no) + ": key outside section");
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) return fail("line " + std::to_string(line_no) + ": missing '='");
        const std::string key = trim_copy(std::string_view(line).substr(0, eq));
        const std::string val = trim_copy(std::string_view(line).substr(eq + 1));
        if (key.empty()) return fail("line " + std::to_string(line_no) + ": empty key");
        cur->kv[key] = val;
      }
    }
    if (nl == std::string_view::npos) break;
    pos = nl + 1;
  }

  CrsAuditSpec spec;
  std::map<std::string, std::size_t> cs_idx;
  std::map<std::string, std::size_t> op_idx;

  auto apply_ident = [](const std::string& k, const std::string& v, CrsIdentifier* id) -> bool {
    if (k == "code") { id->code = v; return true; }
    if (k == "code_space") { id->code_space = v; return true; }
    if (k == "authority") { id->authority = v; return true; }
    if (k == "version") { id->version = v; return true; }
    return false;
  };

  // Pass 1: primary objects
  for (const auto& sec : sections) {
    if (sec.kind == "prime_meridian") {
      CrsPrimeMeridian pm;
      pm.id = sec.id;
      for (const auto& [k, v] : sec.kv) {
        if (apply_ident(k, v, &pm.name)) continue;
        if (k == "greenwich_longitude") {
          if (!parse_double_strict(v, &pm.greenwich_longitude)) {
            return fail("invalid greenwich_longitude: " + v);
          }
        } else return fail("unknown key in [prime_meridian." + sec.id + "]: " + k);
      }
      spec.prime_meridians.push_back(std::move(pm));
    } else if (sec.kind == "ellipsoid") {
      CrsEllipsoid el;
      el.id = sec.id;
      for (const auto& [k, v] : sec.kv) {
        if (apply_ident(k, v, &el.name)) continue;
        if (k == "semi_major_axis") {
          if (!parse_double_strict(v, &el.semi_major_axis)) return fail("invalid semi_major_axis: " + v);
        } else if (k == "semi_minor_axis") {
          if (!parse_double_strict(v, &el.semi_minor_axis)) return fail("invalid semi_minor_axis: " + v);
          el.has_semi_minor_axis = true;
        } else if (k == "inverse_flattening") {
          if (!parse_double_strict(v, &el.inverse_flattening)) return fail("invalid inverse_flattening: " + v);
          el.has_inverse_flattening = true;
        } else if (k == "is_sphere") {
          if (!parse_bool_strict(v, &el.is_sphere)) return fail("invalid is_sphere: " + v);
        } else return fail("unknown key in [ellipsoid." + sec.id + "]: " + k);
      }
      spec.ellipsoids.push_back(std::move(el));
    } else if (sec.kind == "datum") {
      CrsDatum d;
      d.id = sec.id;
      for (const auto& [k, v] : sec.kv) {
        if (apply_ident(k, v, &d.name)) continue;
        if (k == "kind") {
          if (!parse_datum_kind(v, &d.kind)) return fail("invalid datum kind: " + v);
        } else if (k == "scopes") d.scopes = split_csv(v);
        else if (k == "ellipsoid_id") d.ellipsoid_id = v;
        else if (k == "prime_meridian_id") d.prime_meridian_id = v;
        else if (k == "domain_of_validity") d.domain_of_validity = v;
        else return fail("unknown key in [datum." + sec.id + "]: " + k);
      }
      spec.datums.push_back(std::move(d));
    } else if (sec.kind == "cs") {
      CrsCoordinateSystem cs;
      cs.id = sec.id;
      for (const auto& [k, v] : sec.kv) {
        if (apply_ident(k, v, &cs.name)) continue;
        if (k == "kind") {
          if (!parse_cs_kind(v, &cs.kind)) return fail("invalid cs kind: " + v);
        } else return fail("unknown key in [cs." + sec.id + "]: " + k);
      }
      cs_idx[sec.id] = spec.coordinate_systems.size();
      spec.coordinate_systems.push_back(std::move(cs));
    } else if (sec.kind == "crs") {
      CrsDefinition c;
      c.id = sec.id;
      for (const auto& [k, v] : sec.kv) {
        if (apply_ident(k, v, &c.name)) continue;
        if (k == "kind") {
          if (!parse_crs_kind(v, &c.kind)) return fail("invalid crs kind: " + v);
        } else if (k == "cs_id") c.cs_id = v;
        else if (k == "datum_id") c.datum_id = v;
        else if (k == "base_crs_id") c.base_crs_id = v;
        else if (k == "conversion_id") c.conversion_id = v;
        else if (k == "is_ellipsoidal_height") {
          if (!parse_bool_strict(v, &c.is_ellipsoidal_height)) return fail("invalid is_ellipsoidal_height: " + v);
        } else if (k == "component_crs_ids") c.component_crs_ids = split_csv(v);
        else if (k == "domain_of_validity") c.domain_of_validity = v;
        else return fail("unknown key in [crs." + sec.id + "]: " + k);
      }
      spec.crss.push_back(std::move(c));
    } else if (sec.kind == "operation") {
      CrsCoordinateOperation op;
      op.id = sec.id;
      for (const auto& [k, v] : sec.kv) {
        if (apply_ident(k, v, &op.name)) continue;
        if (k == "kind") {
          if (!parse_op_kind(v, &op.kind)) return fail("invalid operation kind: " + v);
        } else if (k == "source_crs_id") op.source_crs_id = v;
        else if (k == "target_crs_id") op.target_crs_id = v;
        else if (k == "operation_version") op.operation_version = v;
        else if (k == "domain_of_validity") op.domain_of_validity = v;
        else if (k == "sub_operation_ids") op.sub_operation_ids = split_csv(v);
        else return fail("unknown key in [operation." + sec.id + "]: " + k);
      }
      op_idx[sec.id] = spec.operations.size();
      spec.operations.push_back(std::move(op));
    }
  }

  // Pass 2: [axis.*] and [param.*]
  for (const auto& sec : sections) {
    if (sec.kind == "axis") {
      auto cit = sec.kv.find("cs");
      if (cit == sec.kv.end() || cs_idx.count(cit->second) == 0) {
        return fail("axis." + sec.id + " references unknown cs");
      }
      CrsAxis ax;
      ax.id = sec.id;
      for (const auto& [k, v] : sec.kv) {
        if (k == "cs") continue;
        if (apply_ident(k, v, &ax.name)) continue;
        if (k == "abbrev") ax.abbrev = v;
        else if (k == "unit") ax.unit = v;
        else if (k == "direction") {
          if (!parse_axis_dir(v, &ax.direction)) return fail("invalid axis direction: " + v);
        } else if (k == "min_value") {
          if (!parse_double_strict(v, &ax.min_value)) return fail("invalid min_value: " + v);
          ax.has_min_value = true;
        } else if (k == "max_value") {
          if (!parse_double_strict(v, &ax.max_value)) return fail("invalid max_value: " + v);
          ax.has_max_value = true;
        } else if (k == "range_meaning") {
          if (!parse_range_meaning(v, &ax.range_meaning)) return fail("invalid range_meaning: " + v);
        } else return fail("unknown key in [axis." + sec.id + "]: " + k);
      }
      spec.coordinate_systems[cs_idx[cit->second]].axes.push_back(std::move(ax));
    } else if (sec.kind == "param") {
      auto oit = sec.kv.find("operation");
      if (oit == sec.kv.end() || op_idx.count(oit->second) == 0) {
        return fail("param." + sec.id + " references unknown operation");
      }
      CrsParameterValue p;
      p.name = sec.id;
      for (const auto& [k, v] : sec.kv) {
        if (k == "operation") continue;
        if (k == "name") p.name = v;
        else if (k == "measure_value") {
          if (!parse_double_strict(v, &p.measure_value)) return fail("invalid measure_value: " + v);
          p.has_measure = true;
        } else if (k == "measure_unit") p.measure_unit = v;
        else if (k == "string_value") {
          p.string_value = v;
          p.has_string_value = true;
        } else if (k == "integer_value") {
          if (!parse_int64_strict(v, &p.integer_value)) return fail("invalid integer_value: " + v);
          p.has_integer_value = true;
        } else if (k == "boolean_value") {
          if (!parse_bool_strict(v, &p.boolean_value)) return fail("invalid boolean_value: " + v);
          p.has_boolean_value = true;
        } else if (k == "value_file") {
          p.value_file = v;
          p.has_value_file = true;
        } else return fail("unknown key in [param." + sec.id + "]: " + k);
      }
      spec.operations[op_idx[oit->second]].parameters.push_back(std::move(p));
    }
  }

  *out = std::move(spec);
  return true;
}

bool load_crs_spec(const std::filesystem::path& path, CrsAuditSpec* out, std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    if (error) *error = "cannot open file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_crs_ini(oss.str(), out, error);
}

std::string format_crs_audit_text(const CrsAuditReport& report) {
  std::ostringstream oss;
  oss << "S-100 Part 6 Coordinate Reference Systems Report\n";
  oss << "verdict=" << verdict_to_str(report.verdict)
      << " crss=" << report.crs_count
      << " datums=" << report.datum_count
      << " operations=" << report.operation_count
      << " valid=" << report.valid_object_count
      << " invalid_issues=" << report.invalid_issue_count
      << " warnings=" << report.warning_issue_count << "\n";
  for (const auto& s : report.summaries) {
    oss << s.category << " id=" << s.id
        << " kind=" << s.kind_label
        << " detail=" << s.detail
        << " status=" << verdict_to_str(s.status) << "\n";
  }
  for (const auto& i : report.issues) {
    oss << "issue[" << (i.severity == CrsIssueSeverity::Invalid ? "INVALID" : "WARN") << "] "
        << i.object_id << " " << i.code << ": " << i.detail << "\n";
  }
  return oss.str();
}

}  // namespace s100
