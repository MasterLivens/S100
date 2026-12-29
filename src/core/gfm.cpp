#include "s100/gfm.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace s100 {

namespace {

std::string trim(std::string_view s) {
  std::size_t b = 0;
  while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  std::size_t e = s.size();
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return std::string(s.substr(b, e - b));
}

std::string to_lower_ascii(std::string_view s) {
  std::string out(s);
  for (char& c : out) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return out;
}

bool is_ascii_alpha(char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

bool is_ascii_digit(char c) {
  return (c >= '0' && c <= '9');
}

bool is_ascii_alnum(char c) {
  return is_ascii_alpha(c) || is_ascii_digit(c);
}

bool is_ascii_hex(char c) {
  return is_ascii_digit(c) || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
}

bool is_rfc2141_other(char c) {
  switch (c) {
    case '(':
    case ')':
    case '+':
    case ',':
    case '-':
    case '.':
    case ':':
    case '=':
    case '@':
    case ';':
    case '$':
    case '_':
    case '!':
    case '*':
    case '\'':
      return true;
    default:
      return false;
  }
}

bool has_valid_dictionary_uri(std::string_view uri) {
  const std::string low = to_lower_ascii(trim(uri));
  if (low.size() >= 8 && low.rfind("https://", 0) == 0 && low.size() > 8) return true;
  if (low.size() >= 7 && low.rfind("http://", 0) == 0 && low.size() > 7) return true;
  if (low.size() >= 4 && low.rfind("urn:", 0) == 0 && low.size() > 4) return true;
  return false;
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

bool parse_int(std::string_view raw, int* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (end != s.c_str() + s.size()) return false;
  *out = static_cast<int>(v);
  return true;
}

bool parse_int64(std::string_view raw, std::int64_t* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  char* end = nullptr;
  const long long v = std::strtoll(s.c_str(), &end, 10);
  if (end != s.c_str() + s.size()) return false;
  *out = static_cast<std::int64_t>(v);
  return true;
}

std::vector<std::string> split_trimmed(std::string_view s, char delim) {
  std::vector<std::string> out;
  std::size_t pos = 0;
  while (pos <= s.size()) {
    const std::size_t next = s.find(delim, pos);
    const std::string item = trim(next == std::string_view::npos
                                      ? s.substr(pos)
                                      : s.substr(pos, next - pos));
    if (!item.empty()) out.push_back(item);
    if (next == std::string_view::npos) break;
    pos = next + 1;
  }
  return out;
}

bool parse_multiplicity(std::string_view raw, GfmMultiplicity* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  const std::size_t dots = s.find("..");
  if (dots == std::string::npos) {
    if (s == "*") {
      out->lower = 0;
      out->unbounded = true;
      out->upper = 0;
      return true;
    }
    int v = 0;
    if (!parse_int(s, &v)) return false;
    out->lower = v;
    out->unbounded = false;
    out->upper = v;
    return true;
  }
  const std::string lo_s = trim(std::string_view(s).substr(0, dots));
  const std::string hi_s = trim(std::string_view(s).substr(dots + 2));
  int lo = 0;
  if (!parse_int(lo_s, &lo)) return false;
  out->lower = lo;
  if (hi_s == "*") {
    out->unbounded = true;
    out->upper = 0;
    return true;
  }
  int hi = 0;
  if (!parse_int(hi_s, &hi)) return false;
  out->unbounded = false;
  out->upper = hi;
  return true;
}

bool is_valid_multiplicity(const GfmMultiplicity& m) {
  if (m.lower < 0) return false;
  if (!m.unbounded && m.lower > m.upper) return false;
  return true;
}

void add_diag(GfmReport* rep,
              const std::string& code,
              GfmIssueSeverity sev,
              const std::string& clause,
              const std::string& subject,
              const std::string& detail) {
  rep->diagnostics.push_back(GfmDiagnostic{code, sev, clause, subject, detail});
  if (sev == GfmIssueSeverity::Invalid) {
    ++rep->invalid_issue_count;
  } else {
    ++rep->warning_issue_count;
  }
}

} // namespace

bool is_valid_gfm_other_encoding(std::string_view value) {
  constexpr std::string_view kPrefix = "other: ";
  if (value.size() <= kPrefix.size()) return false;
  if (value.substr(0, kPrefix.size()) != kPrefix) return false;
  const std::string_view rest = value.substr(kPrefix.size());
  if (rest.empty()) return false;
  bool prev_space = true; // disallows leading space
  for (std::size_t i = 0; i < rest.size(); ++i) {
    const char c = rest[i];
    if (c == ' ') {
      if (prev_space) return false; // disallows consecutive spaces
      prev_space = true;
    } else if (is_ascii_alnum(c)) {
      prev_space = false;
    } else {
      return false;
    }
  }
  return !prev_space; // disallows trailing space
}

bool is_valid_mrn_urn(std::string_view value) {
  if (value.size() < 12) return false;
  const std::string low_prefix = to_lower_ascii(value.substr(0, 8));
  if (low_prefix != "urn:mrn:") return false;
  const std::string_view rest = value.substr(8);
  const std::size_t c1 = rest.find(':');
  if (c1 == std::string_view::npos || c1 == 0) return false;
  const std::string_view oid = rest.substr(0, c1);
  for (char c : oid) {
    if (!is_ascii_alnum(c)) return false;
  }
  const std::string_view after_oid = rest.substr(c1 + 1);
  const std::size_t c2 = after_oid.find(':');
  if (c2 == std::string_view::npos || c2 == 0) return false;
  const std::string_view osnid = after_oid.substr(0, c2);
  for (char c : osnid) {
    if (!is_ascii_alnum(c) && c != '-') return false;
  }
  const std::string_view osns = after_oid.substr(c2 + 1);
  if (osns.empty()) return false;
  for (std::size_t i = 0; i < osns.size(); ++i) {
    const char c = osns[i];
    if (c == '%') {
      if (i + 2 >= osns.size() || !is_ascii_hex(osns[i + 1]) ||
          !is_ascii_hex(osns[i + 2])) {
        return false;
      }
      i += 2;
    } else if (is_ascii_alnum(c) || is_rfc2141_other(c)) {
      continue;
    } else {
      return false;
    }
  }
  return true;
}

GfmReport evaluate_gfm_schema(const GfmSchemaSpec& spec) {
  GfmReport rep;
  rep.schema_name = spec.schema_name;
  rep.version = spec.version;
  rep.feature_type_count = spec.feature_types.size();
  rep.info_type_count = spec.info_types.size();
  rep.attribute_count = spec.attributes.size();
  rep.codelist_count = spec.codelists.size();
  rep.association_count = spec.associations.size();
  rep.constraint_count = spec.constraints.size();
  rep.instance_count = spec.instances.size();

  // 1) Schema identity (§3-6.2.3)
  if (trim(spec.schema_name).empty() || trim(spec.version).empty()) {
    add_diag(&rep, "MissingSchemaIdentity", GfmIssueSeverity::Invalid, "3-6.2.3",
             "schema", "schema_name and version are required");
  }

  // 2) Register attributes, codelists, feature_types, info_types, associations
  std::unordered_map<std::string, const GfmAttributeDef*> attr_map;
  for (const auto& a : spec.attributes) {
    if (trim(a.name).empty()) {
      add_diag(&rep, "DuplicateNamedType", GfmIssueSeverity::Invalid, "3-5.2.4",
               "attribute", "attribute name must not be empty");
    } else if (!attr_map.emplace(a.name, &a).second) {
      add_diag(&rep, "DuplicateNamedType", GfmIssueSeverity::Invalid, "3-5.2.4",
               "attribute:" + a.name, "duplicate attribute name");
    }
    if (trim(a.definition).empty()) {
      add_diag(&rep, "MissingDefinition", GfmIssueSeverity::Invalid, "3-5.2.4",
               "attribute:" + a.name, "attribute definition is required");
    }
    if (!is_valid_multiplicity(a.multiplicity)) {
      add_diag(&rep, "InvalidMultiplicity", GfmIssueSeverity::Invalid, "3-5.3.2",
               "attribute:" + a.name, "multiplicity lower < 0 or lower > upper");
    }
  }

  std::unordered_map<std::string, const GfmCodelistDef*> cl_map;
  for (const auto& cl : spec.codelists) {
    if (trim(cl.name).empty()) {
      add_diag(&rep, "DuplicateNamedType", GfmIssueSeverity::Invalid, "3-6.7",
               "codelist", "codelist name must not be empty");
    } else if (!cl_map.emplace(cl.name, &cl).second) {
      add_diag(&rep, "DuplicateNamedType", GfmIssueSeverity::Invalid, "3-6.7",
               "codelist:" + cl.name, "duplicate codelist name");
    }
    if (cl.type == GfmCodelistType::ClosedDictionary ||
        cl.type == GfmCodelistType::OpenDictionary) {
      if (!has_valid_dictionary_uri(cl.uri)) {
        add_diag(&rep, "InvalidCodelistDefinition", GfmIssueSeverity::Invalid, "3-6.7",
                 "codelist:" + cl.name,
                 "closed/open dictionary requires valid http://, https://, or urn: URI");
      }
    }
  }

  std::unordered_map<std::string, const GfmNamedTypeDef*> ft_map;
  std::unordered_map<std::string, const GfmNamedTypeDef*> it_map;
  std::unordered_set<std::string> all_named_types;

  for (const auto& ft : spec.feature_types) {
    if (trim(ft.name).empty()) {
      add_diag(&rep, "DuplicateNamedType", GfmIssueSeverity::Invalid, "3-5.2.4",
               "feature_type", "feature type name must not be empty");
    } else {
      if (!all_named_types.insert(ft.name).second) {
        add_diag(&rep, "DuplicateNamedType", GfmIssueSeverity::Invalid, "3-5.2.4",
                 "feature_type:" + ft.name, "duplicate named type in schema namespace");
      } else {
        ft_map[ft.name] = &ft;
      }
    }
    if (trim(ft.definition).empty()) {
      add_diag(&rep, "MissingDefinition", GfmIssueSeverity::Invalid, "3-5.2.4",
               "feature_type:" + ft.name, "feature type definition is required");
    }
  }

  for (const auto& it : spec.info_types) {
    if (trim(it.name).empty()) {
      add_diag(&rep, "DuplicateNamedType", GfmIssueSeverity::Invalid, "3-5.2.4",
               "info_type", "information type name must not be empty");
    } else {
      if (!all_named_types.insert(it.name).second) {
        add_diag(&rep, "DuplicateNamedType", GfmIssueSeverity::Invalid, "3-5.2.4",
                 "info_type:" + it.name, "duplicate named type in schema namespace");
      } else {
        it_map[it.name] = &it;
      }
    }
    if (trim(it.definition).empty()) {
      add_diag(&rep, "MissingDefinition", GfmIssueSeverity::Invalid, "3-5.2.4",
               "info_type:" + it.name, "information type definition is required");
    }
  }

  std::unordered_set<std::string> assoc_names;
  for (const auto& as : spec.associations) {
    if (trim(as.name).empty()) {
      add_diag(&rep, "DuplicateNamedType", GfmIssueSeverity::Invalid, "3-5.2.13",
               "association", "association name must not be empty");
    } else if (!assoc_names.insert(as.name).second) {
      add_diag(&rep, "DuplicateNamedType", GfmIssueSeverity::Invalid, "3-5.2.13",
               "association:" + as.name, "duplicate association name");
    }
    if (trim(as.definition).empty()) {
      add_diag(&rep, "MissingDefinition", GfmIssueSeverity::Invalid, "3-5.2.13",
               "association:" + as.name, "association definition is required");
    }
  }

  // 3) Attribute-level checks (complex composition, spatial & maskReference)
  for (const auto& a : spec.attributes) {
    if (!a.codelist_name.empty() && cl_map.find(a.codelist_name) == cl_map.end()) {
      add_diag(&rep, "InvalidCodelistDefinition", GfmIssueSeverity::Invalid, "3-6.7",
               "attribute:" + a.name,
               "referenced codelist '" + a.codelist_name + "' does not exist");
    }
    if (a.kind == GfmAttributeKind::Complex) {
      if (a.sub_attributes.empty()) {
        add_diag(&rep, "InvalidComplexAttribute", GfmIssueSeverity::Invalid, "3-5.3.3",
                 "attribute:" + a.name, "complex attribute requires >= 1 sub-attribute");
      }
      for (const auto& sub : a.sub_attributes) {
        if (attr_map.find(sub) == attr_map.end()) {
          add_diag(&rep, "InvalidAttributeReference", GfmIssueSeverity::Invalid, "3-5.3.3",
                   "attribute:" + a.name,
                   "sub-attribute '" + sub + "' is not registered");
        }
      }
      // DFS cycle detection from a.name
      std::unordered_set<std::string> visited;
      std::vector<std::string> stack = a.sub_attributes;
      bool has_cycle = false;
      while (!stack.empty()) {
        const std::string cur = stack.back();
        stack.pop_back();
        if (cur == a.name) {
          has_cycle = true;
          break;
        }
        if (!visited.insert(cur).second) continue;
        auto it = attr_map.find(cur);
        if (it != attr_map.end() && it->second->kind == GfmAttributeKind::Complex) {
          for (const auto& nxt : it->second->sub_attributes) {
            stack.push_back(nxt);
          }
        }
      }
      if (has_cycle) {
        add_diag(&rep, "InvalidComplexAttribute", GfmIssueSeverity::Invalid, "3-5.3.3",
                 "attribute:" + a.name, "cyclic complex attribute composition detected");
      }
    } else if (a.kind == GfmAttributeKind::Spatial) {
      const auto& sp = a.spatial;
      if (trim(sp.geometry_ref).empty()) {
        add_diag(&rep, "InvalidSpatialAttribute", GfmIssueSeverity::Invalid, "3-5.3.5",
                 "attribute:" + a.name, "spatial attribute requires non-empty geometry_ref");
      }
      if (sp.has_scale_minimum && sp.scale_minimum <= 0) {
        add_diag(&rep, "InvalidSpatialAttribute", GfmIssueSeverity::Invalid, "3-5.3.5",
                 "attribute:" + a.name, "scale_minimum must be > 0");
      }
      if (sp.has_scale_maximum && sp.scale_maximum <= 0) {
        add_diag(&rep, "InvalidSpatialAttribute", GfmIssueSeverity::Invalid, "3-5.3.5",
                 "attribute:" + a.name, "scale_maximum must be > 0");
      }
      if (sp.has_scale_minimum && sp.has_scale_maximum &&
          sp.scale_minimum < sp.scale_maximum) {
        add_diag(&rep, "InvalidSpatialAttribute", GfmIssueSeverity::Invalid, "3-5.3.5",
                 "attribute:" + a.name, "scale_minimum must be >= scale_maximum");
      }
      std::unordered_set<std::string> valid_refs(sp.component_refs.begin(),
                                                 sp.component_refs.end());
      if (!sp.geometry_ref.empty()) valid_refs.insert(sp.geometry_ref);
      for (const auto& m : sp.mask_references) {
        const bool ref_ok = !m.spatial_ref.empty() && valid_refs.count(m.spatial_ref) > 0;
        const bool ind_ok = (m.mask_indicator == GfmMaskIndicator::Truncated ||
                             m.mask_indicator == GfmMaskIndicator::Suppressed);
        if (!ref_ok || !ind_ok) {
          add_diag(&rep, "InvalidMaskReference", GfmIssueSeverity::Invalid, "3-5.3.5",
                   "attribute:" + a.name,
                   "maskReference must target a constituent spatialRef with truncated/suppressed");
        }
      }
      add_diag(&rep, "SpatialAttributePartialImplWarning", GfmIssueSeverity::Warning,
               "3-5.3.5", "attribute:" + a.name,
               "S-100 Ed. 5.2.0 §3-5.3.5 Note: explicit spatial attributes may be only partially implemented");
    }
  }

  // Helper to collect effective attributes along valid same-metaclass inheritance chain
  auto check_inheritance_and_attrs =
      [&](const GfmNamedTypeDef& td,
          const std::unordered_map<std::string, const GfmNamedTypeDef*>& same_map,
          const std::string& kind_label,
          bool is_info_type) -> std::vector<const GfmAttributeDef*> {
    if (!td.super_type.empty()) {
      auto sit = same_map.find(td.super_type);
      if (sit == same_map.end()) {
        add_diag(&rep, "InvalidInheritance", GfmIssueSeverity::Invalid, "3-5.2.6",
                 kind_label + ":" + td.name,
                 "super_type '" + td.super_type + "' not found in same metaclass");
      } else {
        std::unordered_set<std::string> seen;
        seen.insert(td.name);
        std::string cur = td.super_type;
        while (!cur.empty()) {
          if (!seen.insert(cur).second) {
            add_diag(&rep, "InvalidInheritance", GfmIssueSeverity::Invalid, "3-5.2.6",
                     kind_label + ":" + td.name, "inheritance cycle detected");
            break;
          }
          auto next_it = same_map.find(cur);
          if (next_it == same_map.end()) break;
          cur = next_it->second->super_type;
        }
      }
    }

    for (const auto& an : td.attributes) {
      if (attr_map.find(an) == attr_map.end()) {
        add_diag(&rep, "InvalidAttributeReference", GfmIssueSeverity::Invalid, "3-5.3.2",
                 kind_label + ":" + td.name,
                 "attribute '" + an + "' is not registered");
      }
    }

    // Effective attributes (self + ancestors without looping)
    std::vector<const GfmAttributeDef*> eff;
    std::unordered_set<std::string> visited_types;
    const GfmNamedTypeDef* cur = &td;
    while (cur != nullptr && visited_types.insert(cur->name).second) {
      for (const auto& an : cur->attributes) {
        auto ait = attr_map.find(an);
        if (ait != attr_map.end()) eff.push_back(ait->second);
      }
      if (cur->super_type.empty()) break;
      auto pit = same_map.find(cur->super_type);
      cur = (pit != same_map.end()) ? pit->second : nullptr;
    }

    if (is_info_type) {
      std::size_t thematic = 0;
      bool has_spatial = false;
      for (const auto* a : eff) {
        if (a->kind == GfmAttributeKind::Spatial) {
          has_spatial = true;
        } else {
          ++thematic;
        }
      }
      if (has_spatial || thematic < 1) {
        add_diag(&rep, "InvalidInformationType", GfmIssueSeverity::Invalid, "3-5.2.12",
                 kind_label + ":" + td.name,
                 has_spatial ? "InformationType must not carry spatial attributes"
                             : "InformationType requires >= 1 thematic attribute");
      }
    }
    return eff;
  };

  std::unordered_map<std::string, bool> type_has_interop_id;
  for (const auto& ft : spec.feature_types) {
    const auto eff = check_inheritance_and_attrs(ft, ft_map, "feature_type", false);
    bool has_iid = false;
    for (const auto* a : eff) {
      if (a->name == "interoperabilityIdentifier" &&
          to_lower_ascii(trim(a->value_type)) == "urn") {
        has_iid = true;
        break;
      }
    }
    type_has_interop_id[ft.name] = has_iid;
    if ((spec.co_identified || ft.co_identified) && !has_iid) {
      add_diag(&rep, "MissingInteroperabilityIdentifier", GfmIssueSeverity::Invalid,
               "3-10.1", "feature_type:" + ft.name,
               "co-identified type must define interoperabilityIdentifier (URN)");
    }
  }
  for (const auto& it : spec.info_types) {
    const auto eff = check_inheritance_and_attrs(it, it_map, "info_type", true);
    bool has_iid = false;
    for (const auto* a : eff) {
      if (a->name == "interoperabilityIdentifier" &&
          to_lower_ascii(trim(a->value_type)) == "urn") {
        has_iid = true;
        break;
      }
    }
    type_has_interop_id[it.name] = has_iid;
    if ((spec.co_identified || it.co_identified) && !has_iid) {
      add_diag(&rep, "MissingInteroperabilityIdentifier", GfmIssueSeverity::Invalid,
               "3-10.1", "info_type:" + it.name,
               "co-identified type must define interoperabilityIdentifier (URN)");
    }
  }

  // 4) Associations (§3-5.2.13, §3-5.2.14)
  for (const auto& as : spec.associations) {
    if (!is_valid_multiplicity(as.source_multiplicity) ||
        !is_valid_multiplicity(as.target_multiplicity)) {
      add_diag(&rep, "InvalidMultiplicity", GfmIssueSeverity::Invalid, "3-5.2.13",
               "association:" + as.name, "association end multiplicity is invalid");
    }
    for (const auto& an : as.attributes) {
      if (attr_map.find(an) == attr_map.end()) {
        add_diag(&rep, "InvalidAttributeReference", GfmIssueSeverity::Invalid, "3-5.2.13",
                 "association:" + as.name,
                 "attribute '" + an + "' is not registered");
      }
    }
    const bool roles_ok = !trim(as.source_role).empty() && !trim(as.target_role).empty();
    if (as.kind == GfmAssociationKind::FeatureAssociation) {
      const bool src_ok = ft_map.count(as.source_type) > 0;
      const bool tgt_ok = ft_map.count(as.target_type) > 0;
      if (!roles_ok || !src_ok || !tgt_ok) {
        add_diag(&rep, "InvalidAssociation", GfmIssueSeverity::Invalid, "3-5.2.13",
                 "association:" + as.name,
                 "FeatureAssociation requires FeatureType endpoints and non-empty roles");
      }
    } else {
      const bool src_ok = ft_map.count(as.source_type) > 0 || it_map.count(as.source_type) > 0;
      const bool tgt_ok = it_map.count(as.target_type) > 0;
      if (!roles_ok || !src_ok || !tgt_ok) {
        add_diag(&rep, "InvalidAssociation", GfmIssueSeverity::Invalid, "3-5.2.14",
                 "association:" + as.name,
                 "InformationAssociation requires InformationType target and non-empty roles");
      }
    }
  }

  // 5) Constraints (§3-5.2.15)
  for (const auto& c : spec.constraints) {
    const bool target_ok = ft_map.count(c.target_type) > 0 || it_map.count(c.target_type) > 0;
    if (!target_ok || trim(c.description).empty()) {
      add_diag(&rep, "InvalidConstraint", GfmIssueSeverity::Invalid, "3-5.2.15",
               "constraint:" + c.name,
               "constraint requires registered target_type and non-empty description");
    }
  }

  // 6) Instance samples (abstract guard, codelist values, MRN URN & co-identification)
  for (const auto& inst : spec.instances) {
    const GfmNamedTypeDef* tdef = nullptr;
    auto fit = ft_map.find(inst.type_name);
    if (fit != ft_map.end()) {
      tdef = fit->second;
    } else {
      auto iit = it_map.find(inst.type_name);
      if (iit != it_map.end()) tdef = iit->second;
    }
    if (tdef == nullptr || tdef->is_abstract) {
      add_diag(&rep, "AbstractTypeInstantiated", GfmIssueSeverity::Invalid, "3-5.2.4",
               "instance:" + inst.id,
               tdef == nullptr ? "instance references unregistered type '" + inst.type_name + "'"
                               : "cannot instantiate abstract type '" + inst.type_name + "'");
    }

    for (const auto& kv : inst.codelist_values) {
      auto cit = cl_map.find(kv.first);
      if (cit == cl_map.end()) {
        add_diag(&rep, "InvalidCodelistValue", GfmIssueSeverity::Invalid, "3-6.7",
                 "instance:" + inst.id,
                 "codelist '" + kv.first + "' is not registered");
        continue;
      }
      const GfmCodelistDef& cl = *cit->second;
      const bool known = std::find(cl.values.begin(), cl.values.end(), kv.second) != cl.values.end();
      if (known) continue;
      if (cl.type == GfmCodelistType::ClosedDictionary) {
        add_diag(&rep, "InvalidCodelistValue", GfmIssueSeverity::Invalid, "3-6.7",
                 "instance:" + inst.id,
                 "closedDictionary '" + cl.name + "' forbids unlisted value '" + kv.second + "'");
      } else if (!is_valid_gfm_other_encoding(kv.second)) {
        add_diag(&rep, "InvalidCodelistValue", GfmIssueSeverity::Invalid, "3-6.7",
                 "instance:" + inst.id,
                 "invalid 'other: [something]' encoding '" + kv.second + "' for codelist '" + cl.name + "'");
      }
    }

    const bool need_co_id = spec.co_identified || inst.co_identified ||
                            (tdef != nullptr && tdef->co_identified);
    if (need_co_id) {
      if (tdef != nullptr && !type_has_interop_id[tdef->name] &&
          !(spec.co_identified || tdef->co_identified)) {
        add_diag(&rep, "MissingInteroperabilityIdentifier", GfmIssueSeverity::Invalid,
                 "3-10.1", "instance:" + inst.id,
                 "type '" + tdef->name + "' lacks interoperabilityIdentifier (URN)");
      }
      if (trim(inst.interoperability_identifier).empty()) {
        add_diag(&rep, "MissingInteroperabilityIdentifier", GfmIssueSeverity::Invalid,
                 "3-10.1", "instance:" + inst.id,
                 "co-identified instance requires interoperability_identifier");
      } else if (!is_valid_mrn_urn(inst.interoperability_identifier)) {
        add_diag(&rep, "InvalidMrnUrn", GfmIssueSeverity::Invalid, "3-10",
                 "instance:" + inst.id,
                 "invalid MRN URN '" + inst.interoperability_identifier + "'");
      }
    } else if (!trim(inst.interoperability_identifier).empty() &&
               !is_valid_mrn_urn(inst.interoperability_identifier)) {
      add_diag(&rep, "InvalidMrnUrn", GfmIssueSeverity::Invalid, "3-10",
               "instance:" + inst.id,
               "invalid MRN URN '" + inst.interoperability_identifier + "'");
    }
  }

  // Deterministic verdict: Invalid > Warning > Valid
  if (rep.invalid_issue_count > 0) {
    rep.verdict = GfmVerdict::Invalid;
  } else if (rep.warning_issue_count > 0) {
    rep.verdict = GfmVerdict::Warning;
  } else {
    rep.verdict = GfmVerdict::Valid;
  }
  return rep;
}

bool parse_gfm_ini(std::string_view text, GfmSchemaSpec* out, std::string* error) {
  if (!out) return false;
  GfmSchemaSpec spec;

  enum class SecKind {
    None,
    Schema,
    Attribute,
    Codelist,
    FeatureType,
    InfoType,
    Association,
    Constraint,
    Instance
  };

  SecKind sec = SecKind::None;
  std::size_t idx = 0;

  std::istringstream iss{std::string(text)};
  std::string line;
  int line_no = 0;
  auto fail = [&](const std::string& msg) -> bool {
    if (error) *error = "line " + std::to_string(line_no) + ": " + msg;
    return false;
  };

  while (std::getline(iss, line)) {
    ++line_no;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const std::string t = trim(line);
    if (t.empty() || t[0] == '#' || t[0] == ';') continue;

    if (t.front() == '[' && t.back() == ']') {
      const std::string hdr = trim(std::string_view(t).substr(1, t.size() - 2));
      if (hdr == "schema") {
        sec = SecKind::Schema;
      } else if (hdr.rfind("attribute.", 0) == 0 && hdr.size() > 10) {
        GfmAttributeDef a;
        a.name = hdr.substr(10);
        spec.attributes.push_back(std::move(a));
        sec = SecKind::Attribute;
        idx = spec.attributes.size() - 1;
      } else if (hdr.rfind("codelist.", 0) == 0 && hdr.size() > 9) {
        GfmCodelistDef cl;
        cl.name = hdr.substr(9);
        spec.codelists.push_back(std::move(cl));
        sec = SecKind::Codelist;
        idx = spec.codelists.size() - 1;
      } else if (hdr.rfind("feature_type.", 0) == 0 && hdr.size() > 13) {
        GfmNamedTypeDef ft;
        ft.name = hdr.substr(13);
        spec.feature_types.push_back(std::move(ft));
        sec = SecKind::FeatureType;
        idx = spec.feature_types.size() - 1;
      } else if (hdr.rfind("info_type.", 0) == 0 && hdr.size() > 10) {
        GfmNamedTypeDef it;
        it.name = hdr.substr(10);
        spec.info_types.push_back(std::move(it));
        sec = SecKind::InfoType;
        idx = spec.info_types.size() - 1;
      } else if (hdr.rfind("association.", 0) == 0 && hdr.size() > 12) {
        GfmAssociationDef as;
        as.name = hdr.substr(12);
        spec.associations.push_back(std::move(as));
        sec = SecKind::Association;
        idx = spec.associations.size() - 1;
      } else if (hdr.rfind("constraint.", 0) == 0 && hdr.size() > 11) {
        GfmConstraintDef c;
        c.name = hdr.substr(11);
        spec.constraints.push_back(std::move(c));
        sec = SecKind::Constraint;
        idx = spec.constraints.size() - 1;
      } else if (hdr.rfind("instance.", 0) == 0 && hdr.size() > 9) {
        GfmInstanceSample inst;
        inst.id = hdr.substr(9);
        spec.instances.push_back(std::move(inst));
        sec = SecKind::Instance;
        idx = spec.instances.size() - 1;
      } else {
        return fail("unknown section '[" + hdr + "]'");
      }
      continue;
    }

    const std::size_t eq = t.find('=');
    if (eq == std::string::npos) return fail("expected key = value");
    const std::string key = to_lower_ascii(trim(std::string_view(t).substr(0, eq)));
    const std::string val = trim(std::string_view(t).substr(eq + 1));

    switch (sec) {
      case SecKind::None:
        return fail("key outside any section");
      case SecKind::Schema:
        if (key == "schema_name" || key == "name") {
          spec.schema_name = val;
        } else if (key == "version") {
          spec.version = val;
        } else if (key == "namespace_prefix") {
          spec.namespace_prefix = val;
        } else if (key == "co_identified") {
          if (!parse_bool(val, &spec.co_identified)) return fail("invalid boolean for co_identified");
        } else {
          return fail("unknown [schema] key '" + key + "'");
        }
        break;
      case SecKind::Attribute: {
        auto& a = spec.attributes[idx];
        if (key == "definition") {
          a.definition = val;
        } else if (key == "kind") {
          const std::string k = to_lower_ascii(val);
          if (k == "simple") a.kind = GfmAttributeKind::Simple;
          else if (k == "complex") a.kind = GfmAttributeKind::Complex;
          else if (k == "spatial") a.kind = GfmAttributeKind::Spatial;
          else return fail("invalid attribute kind '" + val + "'");
        } else if (key == "value_type") {
          a.value_type = val;
          if (to_lower_ascii(val).rfind("codelist:", 0) == 0 && a.codelist_name.empty()) {
            a.codelist_name = val.substr(9);
          }
        } else if (key == "codelist_name") {
          a.codelist_name = val;
        } else if (key == "multiplicity") {
          if (!parse_multiplicity(val, &a.multiplicity)) return fail("invalid multiplicity '" + val + "'");
        } else if (key == "sub_attributes") {
          a.sub_attributes = split_trimmed(val, ',');
        } else if (key == "geometry_ref") {
          a.spatial.geometry_ref = val;
        } else if (key == "component_refs") {
          a.spatial.component_refs = split_trimmed(val, ',');
        } else if (key == "scale_minimum") {
          if (!parse_int64(val, &a.spatial.scale_minimum)) return fail("invalid scale_minimum");
          a.spatial.has_scale_minimum = true;
        } else if (key == "scale_maximum") {
          if (!parse_int64(val, &a.spatial.scale_maximum)) return fail("invalid scale_maximum");
          a.spatial.has_scale_maximum = true;
        } else if (key == "mask_references") {
          for (const auto& entry : split_trimmed(val, ';')) {
            const std::size_t col = entry.find(':');
            if (col == std::string::npos) return fail("invalid mask_references entry '" + entry + "'");
            GfmMaskReference mr;
            mr.spatial_ref = trim(std::string_view(entry).substr(0, col));
            mr.raw_indicator = trim(std::string_view(entry).substr(col + 1));
            const std::string ind = to_lower_ascii(mr.raw_indicator);
            if (ind == "truncated" || ind == "1") mr.mask_indicator = GfmMaskIndicator::Truncated;
            else if (ind == "suppressed" || ind == "2") mr.mask_indicator = GfmMaskIndicator::Suppressed;
            else mr.mask_indicator = GfmMaskIndicator::InvalidValue;
            a.spatial.mask_references.push_back(std::move(mr));
          }
        } else {
          return fail("unknown [attribute] key '" + key + "'");
        }
        break;
      }
      case SecKind::Codelist: {
        auto& cl = spec.codelists[idx];
        if (key == "type") {
          const std::string k = to_lower_ascii(val);
          if (k == "openenumeration" || k == "open_enumeration") cl.type = GfmCodelistType::OpenEnumeration;
          else if (k == "closeddictionary" || k == "closed_dictionary") cl.type = GfmCodelistType::ClosedDictionary;
          else if (k == "opendictionary" || k == "open_dictionary") cl.type = GfmCodelistType::OpenDictionary;
          else return fail("invalid codelist type '" + val + "'");
        } else if (key == "uri") {
          cl.uri = val;
        } else if (key == "values") {
          cl.values = split_trimmed(val, ',');
        } else {
          return fail("unknown [codelist] key '" + key + "'");
        }
        break;
      }
      case SecKind::FeatureType:
      case SecKind::InfoType: {
        auto& td = (sec == SecKind::FeatureType) ? spec.feature_types[idx] : spec.info_types[idx];
        if (key == "definition") {
          td.definition = val;
        } else if (key == "is_abstract") {
          if (!parse_bool(val, &td.is_abstract)) return fail("invalid boolean for is_abstract");
        } else if (key == "super_type") {
          td.super_type = val;
        } else if (key == "attributes") {
          td.attributes = split_trimmed(val, ',');
        } else if (key == "co_identified") {
          if (!parse_bool(val, &td.co_identified)) return fail("invalid boolean for co_identified");
        } else {
          return fail("unknown type key '" + key + "'");
        }
        break;
      }
      case SecKind::Association: {
        auto& as = spec.associations[idx];
        if (key == "definition") {
          as.definition = val;
        } else if (key == "kind") {
          const std::string k = to_lower_ascii(val);
          if (k == "featureassociation" || k == "feature_association" || k == "feature") {
            as.kind = GfmAssociationKind::FeatureAssociation;
          } else if (k == "informationassociation" || k == "information_association" || k == "information") {
            as.kind = GfmAssociationKind::InformationAssociation;
          } else {
            return fail("invalid association kind '" + val + "'");
          }
        } else if (key == "source_type") {
          as.source_type = val;
        } else if (key == "source_role") {
          as.source_role = val;
        } else if (key == "source_multiplicity") {
          if (!parse_multiplicity(val, &as.source_multiplicity)) return fail("invalid source_multiplicity");
        } else if (key == "target_type") {
          as.target_type = val;
        } else if (key == "target_role") {
          as.target_role = val;
        } else if (key == "target_multiplicity") {
          if (!parse_multiplicity(val, &as.target_multiplicity)) return fail("invalid target_multiplicity");
        } else if (key == "attributes") {
          as.attributes = split_trimmed(val, ',');
        } else {
          return fail("unknown [association] key '" + key + "'");
        }
        break;
      }
      case SecKind::Constraint: {
        auto& c = spec.constraints[idx];
        if (key == "target_type") {
          c.target_type = val;
        } else if (key == "description") {
          c.description = val;
        } else {
          return fail("unknown [constraint] key '" + key + "'");
        }
        break;
      }
      case SecKind::Instance: {
        auto& inst = spec.instances[idx];
        if (key == "type_name" || key == "type") {
          inst.type_name = val;
        } else if (key == "co_identified") {
          if (!parse_bool(val, &inst.co_identified)) return fail("invalid boolean for co_identified");
        } else if (key == "interoperability_identifier") {
          inst.interoperability_identifier = val;
        } else if (key == "codelist_values") {
          for (const auto& entry : split_trimmed(val, ';')) {
            const std::size_t col = entry.find('=');
            if (col == std::string::npos) return fail("invalid codelist_values entry '" + entry + "'");
            inst.codelist_values.emplace_back(
                trim(std::string_view(entry).substr(0, col)),
                trim(std::string_view(entry).substr(col + 1)));
          }
        } else {
          return fail("unknown [instance] key '" + key + "'");
        }
        break;
      }
    }
  }

  *out = std::move(spec);
  return true;
}

bool load_gfm_file(const std::filesystem::path& path, GfmSchemaSpec* out, std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "cannot open file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_gfm_ini(oss.str(), out, error);
}

std::string format_gfm_text(const GfmReport& report) {
  std::ostringstream oss;
  const char* vstr = (report.verdict == GfmVerdict::Valid)
                         ? "VALID"
                         : (report.verdict == GfmVerdict::Warning ? "WARNING" : "INVALID");
  oss << "S-100 Part 3 General Feature Model (GFM) Audit\n";
  oss << "Schema: " << report.schema_name << " (Version: " << report.version << ")\n";
  oss << "Verdict: " << vstr << "\n";
  oss << "Counts: FeatureTypes=" << report.feature_type_count
      << " InfoTypes=" << report.info_type_count
      << " Attributes=" << report.attribute_count
      << " Codelists=" << report.codelist_count
      << " Associations=" << report.association_count
      << " Constraints=" << report.constraint_count
      << " Instances=" << report.instance_count << "\n";
  oss << "Issues: Invalid=" << report.invalid_issue_count
      << " Warning=" << report.warning_issue_count << "\n";
  for (const auto& d : report.diagnostics) {
    oss << "  [" << (d.severity == GfmIssueSeverity::Invalid ? "INVALID" : "WARNING")
        << "] " << d.code << " (§" << d.clause << ") " << d.subject
        << ": " << d.detail << "\n";
  }
  return oss.str();
}

} // namespace s100
