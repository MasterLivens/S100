#include "s100/concept_data_dictionary.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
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

bool is_ascii_upper(char c) { return c >= 'A' && c <= 'Z'; }
bool is_ascii_lower(char c) { return c >= 'a' && c <= 'z'; }
bool is_ascii_alpha(char c) { return is_ascii_upper(c) || is_ascii_lower(c); }
bool is_ascii_digit(char c) { return c >= '0' && c <= '9'; }

bool is_valid_camel_case(std::string_view s, bool require_lower_start) {
  if (s.empty()) return false;
  if (require_lower_start) {
    if (!is_ascii_lower(s[0])) return false;
  } else {
    if (!is_ascii_alpha(s[0])) return false;
  }
  for (char c : s) {
    if (!is_ascii_alpha(c) && !is_ascii_digit(c)) return false;
  }
  return true;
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

bool parse_int(std::string_view raw, int* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (end == s.c_str() || *end != '\0') return false;
  *out = static_cast<int>(v);
  return true;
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

bool parse_feature_use_type(std::string_view raw, CdFeatureUseType* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "geographic") { *out = CdFeatureUseType::Geographic; return true; }
  if (s == "meta") { *out = CdFeatureUseType::Meta; return true; }
  if (s == "cartographic") { *out = CdFeatureUseType::Cartographic; return true; }
  if (s == "theme") { *out = CdFeatureUseType::Theme; return true; }
  return false;
}

bool parse_quantity_spec(std::string_view raw, CdQuantitySpecification* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s.empty() || s == "none") { *out = CdQuantitySpecification::None; return true; }
  if (s == "angularvelocity" || s == "angular_velocity") { *out = CdQuantitySpecification::AngularVelocity; return true; }
  if (s == "area") { *out = CdQuantitySpecification::Area; return true; }
  if (s == "density") { *out = CdQuantitySpecification::Density; return true; }
  if (s == "duration") { *out = CdQuantitySpecification::Duration; return true; }
  if (s == "frequency") { *out = CdQuantitySpecification::Frequency; return true; }
  if (s == "length") { *out = CdQuantitySpecification::Length; return true; }
  if (s == "mass") { *out = CdQuantitySpecification::Mass; return true; }
  if (s == "planeangle" || s == "plane_angle") { *out = CdQuantitySpecification::PlaneAngle; return true; }
  if (s == "power") { *out = CdQuantitySpecification::Power; return true; }
  if (s == "pressure") { *out = CdQuantitySpecification::Pressure; return true; }
  if (s == "salinity") { *out = CdQuantitySpecification::Salinity; return true; }
  if (s == "speed") { *out = CdQuantitySpecification::Speed; return true; }
  if (s == "temperature") { *out = CdQuantitySpecification::Temperature; return true; }
  if (s == "volume") { *out = CdQuantitySpecification::Volume; return true; }
  if (s == "weight") { *out = CdQuantitySpecification::Weight; return true; }
  if (s == "otherquantity" || s == "other_quantity") { *out = CdQuantitySpecification::OtherQuantity; return true; }
  return false;
}

bool parse_value_type(std::string_view raw, CdAttributeValueType* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "boolean") { *out = CdAttributeValueType::Boolean; return true; }
  if (s == "enumeration") { *out = CdAttributeValueType::Enumeration; return true; }
  if (s == "integer") { *out = CdAttributeValueType::Integer; return true; }
  if (s == "real") { *out = CdAttributeValueType::Real; return true; }
  if (s == "text") { *out = CdAttributeValueType::Text; return true; }
  if (s == "date") { *out = CdAttributeValueType::Date; return true; }
  if (s == "time") { *out = CdAttributeValueType::Time; return true; }
  if (s == "datetime" || s == "date_time") { *out = CdAttributeValueType::DateTime; return true; }
  if (s == "uri") { *out = CdAttributeValueType::Uri; return true; }
  if (s == "url") { *out = CdAttributeValueType::Url; return true; }
  if (s == "urn") { *out = CdAttributeValueType::Urn; return true; }
  if (s == "s100codelist" || s == "s100_codelist") { *out = CdAttributeValueType::S100CodeList; return true; }
  if (s == "s100truncateddate" || s == "s100_truncateddate" || s == "s100_truncated_date") {
    *out = CdAttributeValueType::S100TruncatedDate;
    return true;
  }
  return false;
}

bool parse_usage_token(std::string_view tok, CdAttributeUsage* out) {
  // Format: <camelCase>:<lower>..<upper>[:sequential]
  const std::string s = trim(tok);
  const std::size_t c1 = s.find(':');
  if (c1 == std::string::npos || c1 == 0) return false;
  CdAttributeUsage u;
  u.sub_attribute_camel_case = trim(s.substr(0, c1));
  const std::size_t c2 = s.find(':', c1 + 1);
  const std::string mult = trim(c2 == std::string::npos
                                    ? s.substr(c1 + 1)
                                    : s.substr(c1 + 1, c2 - c1 - 1));
  const std::size_t dots = mult.find("..");
  if (dots == std::string::npos) {
    int n = 0;
    if (!parse_int(mult, &n)) return false;
    u.lower = n;
    u.upper = n;
    u.unbounded = false;
  } else {
    if (!parse_int(mult.substr(0, dots), &u.lower)) return false;
    const std::string up = trim(mult.substr(dots + 2));
    if (up == "*") {
      u.unbounded = true;
      u.upper = 0;
    } else {
      u.unbounded = false;
      if (!parse_int(up, &u.upper)) return false;
    }
  }
  if (c2 != std::string::npos) {
    const std::string flag = to_lower_ascii(trim(s.substr(c2 + 1)));
    if (flag == "sequential" || flag == "seq" || flag == "true") {
      u.sequential = true;
    } else if (flag == "false" || flag == "nonsequential" || flag.empty()) {
      u.sequential = false;
    } else {
      return false;
    }
  }
  *out = std::move(u);
  return true;
}

const char* verdict_str(CdVerdict v) {
  switch (v) {
    case CdVerdict::Valid: return "Valid";
    case CdVerdict::Warning: return "Warning";
    case CdVerdict::Invalid: return "Invalid";
  }
  return "Invalid";
}

const char* severity_str(CdIssueSeverity s) {
  switch (s) {
    case CdIssueSeverity::Invalid: return "Invalid";
    case CdIssueSeverity::Warning: return "Warning";
  }
  return "Invalid";
}

} // namespace

ConceptDataDictionaryReport evaluate_concept_data_dictionary(const ConceptDataDictionarySpec& spec) {
  ConceptDataDictionaryReport rep;
  rep.register_name = spec.register_name;
  rep.version = spec.version;
  rep.concept_count = spec.concepts.size();
  rep.feature_count = spec.features.size();
  rep.information_count = spec.informations.size();
  rep.simple_attribute_count = spec.simple_attributes.size();
  rep.complex_attribute_count = spec.complex_attributes.size();
  rep.enumerated_value_count = spec.enumerated_values.size();

  auto add_diag = [&rep](std::string code, CdIssueSeverity sev, std::string clause,
                         std::string subject, std::string detail) {
    if (sev == CdIssueSeverity::Invalid) {
      ++rep.invalid_issue_count;
    } else {
      ++rep.warning_issue_count;
    }
    rep.diagnostics.push_back(CdDiagnostic{std::move(code), sev, std::move(clause),
                                           std::move(subject), std::move(detail)});
  };

  // §2a-3.3 Register identity
  if (trim(spec.register_name).empty()) {
    add_diag("MissingRegisterIdentity", CdIssueSeverity::Invalid, "2a-3.3", "register.name",
             "Register name is required");
  }

  // Concept Register validation
  std::set<int> concept_ids;
  std::set<std::string> concept_camels;
  for (std::size_t i = 0; i < spec.concepts.size(); ++i) {
    const auto& c = spec.concepts[i];
    const std::string subj = c.item_identifier > 0
                                 ? ("concept." + std::to_string(c.item_identifier))
                                 : ("concept[" + std::to_string(i) + "]");
    if (c.item_identifier <= 0) {
      add_diag("InvalidConceptField", CdIssueSeverity::Invalid, "2a-4.2.15", subj,
               "Concept item_identifier must be > 0");
    } else if (!concept_ids.insert(c.item_identifier).second) {
      add_diag("DuplicateConceptId", CdIssueSeverity::Invalid, "2a-4.2.15", subj,
               "Duplicate Concept item_identifier " + std::to_string(c.item_identifier));
    }
    if (trim(c.name).empty() || trim(c.definition).empty()) {
      add_diag("InvalidConceptField", CdIssueSeverity::Invalid, "2a-4.2.15", subj,
               "Concept requires non-empty name and definition");
    }
    if (!is_valid_camel_case(c.camel_case, true)) {
      add_diag("InvalidCamelCase", CdIssueSeverity::Invalid, "2a-4.2.15", subj,
               "Concept camelCase '" + c.camel_case + "' must be ASCII alphanumeric starting lowercase");
    } else if (!concept_camels.insert(c.camel_case).second) {
      add_diag("DuplicateCamelCase", CdIssueSeverity::Invalid, "2a-4.2.15", subj,
               "Duplicate Concept camelCase '" + c.camel_case + "'");
    }
  }

  // §2a-3.4 Single-type unique concept registration buckets
  std::set<int> reg_feature_concepts;
  std::set<int> reg_info_concepts;
  std::set<int> reg_attr_concepts;
  std::set<int> reg_codelist_concepts;
  std::set<int> reg_enum_concepts;

  auto check_concept_ref = [&](int ref_id, std::set<int>& bucket, const std::string& kind_label,
                               const std::string& subj) {
    if (ref_id <= 0 || concept_ids.find(ref_id) == concept_ids.end()) {
      add_diag("UnresolvedConceptReference", CdIssueSeverity::Invalid, "2a-3.4", subj,
               "concept_reference " + std::to_string(ref_id) + " does not resolve to a registered Concept");
      return;
    }
    if (!bucket.insert(ref_id).second) {
      add_diag("DuplicateConceptRegistration", CdIssueSeverity::Invalid, "2a-3.4", subj,
               "Concept " + std::to_string(ref_id) + " registered more than once as " + kind_label);
    }
  };

  // Collect Data Dictionary camelCase uniqueness & lookup maps
  std::set<std::string> dd_camels;
  std::set<std::string> feature_camels;
  std::set<std::string> info_camels;
  std::unordered_map<std::string, const CdSimpleAttribute*> simple_attr_map;
  std::unordered_map<std::string, const CdComplexAttribute*> complex_attr_map;

  auto register_dd_camel = [&](const std::string& cc, const std::string& clause,
                               const std::string& subj) {
    if (!is_valid_camel_case(cc, false)) {
      add_diag("InvalidCamelCase", CdIssueSeverity::Invalid, clause, subj,
               "Invalid Data Dictionary camelCase '" + cc + "'");
    } else if (!dd_camels.insert(cc).second) {
      add_diag("DuplicateCamelCase", CdIssueSeverity::Invalid, clause, subj,
               "Duplicate Data Dictionary camelCase '" + cc + "'");
    }
  };

  for (const auto& f : spec.features) {
    if (!f.camel_case.empty()) feature_camels.insert(f.camel_case);
  }
  for (const auto& inf : spec.informations) {
    if (!inf.camel_case.empty()) info_camels.insert(inf.camel_case);
  }
  for (const auto& sa : spec.simple_attributes) {
    if (!sa.camel_case.empty()) simple_attr_map[sa.camel_case] = &sa;
  }
  for (const auto& ca : spec.complex_attributes) {
    if (!ca.camel_case.empty()) complex_attr_map[ca.camel_case] = &ca;
  }

  // Count enumerated values per associated_attribute
  std::unordered_map<std::string, std::size_t> enum_counts;
  for (const auto& ev : spec.enumerated_values) {
    if (!ev.associated_attribute.empty()) {
      ++enum_counts[ev.associated_attribute];
    }
  }

  // Features (§2a-4.2.4)
  for (std::size_t i = 0; i < spec.features.size(); ++i) {
    const auto& f = spec.features[i];
    const std::string subj = !f.camel_case.empty() ? ("feature." + f.camel_case)
                                                   : ("feature[" + std::to_string(i) + "]");
    register_dd_camel(f.camel_case, "2a-4.2.4", subj);
    check_concept_ref(f.concept_reference, reg_feature_concepts, "Feature", subj);
    for (const auto& dist : f.distinctions) {
      if (dist == f.camel_case || feature_camels.find(dist) == feature_camels.end()) {
        add_diag("InvalidDistinctionReference", CdIssueSeverity::Invalid, "2a-4.2.4", subj,
                 "Invalid or self feature distinction '" + dist + "'");
      }
    }
  }

  // Informations (§2a-4.2.14)
  for (std::size_t i = 0; i < spec.informations.size(); ++i) {
    const auto& inf = spec.informations[i];
    const std::string subj = !inf.camel_case.empty() ? ("information." + inf.camel_case)
                                                     : ("information[" + std::to_string(i) + "]");
    register_dd_camel(inf.camel_case, "2a-4.2.14", subj);
    check_concept_ref(inf.concept_reference, reg_info_concepts, "Information", subj);
    for (const auto& dist : inf.distinctions) {
      if (dist == inf.camel_case || info_camels.find(dist) == info_camels.end()) {
        add_diag("InvalidDistinctionReference", CdIssueSeverity::Invalid, "2a-4.2.14", subj,
                 "Invalid or self information distinction '" + dist + "'");
      }
    }
  }

  // SimpleAttributes (§2a-4.2.7 & §2a-4.2.10)
  for (std::size_t i = 0; i < spec.simple_attributes.size(); ++i) {
    const auto& sa = spec.simple_attributes[i];
    const std::string subj = !sa.camel_case.empty() ? ("simple_attribute." + sa.camel_case)
                                                    : ("simple_attribute[" + std::to_string(i) + "]");
    register_dd_camel(sa.camel_case, "2a-4.2.7", subj);
    if (sa.value_type == CdAttributeValueType::S100CodeList) {
      check_concept_ref(sa.concept_reference, reg_codelist_concepts, "Codelist", subj);
      const bool has_dict = !trim(sa.dictionary_reference).empty();
      const bool has_enums = enum_counts[sa.camel_case] > 0;
      if (has_dict == has_enums) {
        add_diag("CodeListXorViolation", CdIssueSeverity::Invalid, "2a-4.2.7", subj,
                 "S100_CodeList must specify either dictionary_reference OR enumerated values, not both or neither");
      }
    } else {
      check_concept_ref(sa.concept_reference, reg_attr_concepts, "Attribute", subj);
    }

    if (sa.value_type == CdAttributeValueType::Enumeration && enum_counts[sa.camel_case] == 0) {
      add_diag("EmptyEnumerationDomain", CdIssueSeverity::Warning, "2a-4.2.7", subj,
               "Enumeration simple attribute has no associated EnumeratedValue items");
    }

    // §2a-4.2.10 Constraints vs valueType
    const auto& c = sa.constraints;
    if (c.has_string_length) {
      if (sa.value_type != CdAttributeValueType::Text) {
        add_diag("ConstraintValueTypeMismatch", CdIssueSeverity::Invalid, "2a-4.2.10", subj,
                 "stringLength constraint is only valid for Text attributes");
      } else if (c.string_length <= 0) {
        add_diag("InvalidAttributeConstraint", CdIssueSeverity::Invalid, "2a-4.2.10", subj,
                 "stringLength must be > 0");
      }
    }
    if (!trim(c.text_pattern).empty() && sa.value_type != CdAttributeValueType::Text) {
      add_diag("ConstraintValueTypeMismatch", CdIssueSeverity::Invalid, "2a-4.2.10", subj,
               "textPattern constraint is only valid for Text attributes");
    }
    if (c.has_range) {
      if (sa.value_type != CdAttributeValueType::Integer &&
          sa.value_type != CdAttributeValueType::Real) {
        add_diag("ConstraintValueTypeMismatch", CdIssueSeverity::Invalid, "2a-4.2.10", subj,
                 "range constraint is only valid for Integer or Real attributes");
      } else if (c.has_range_lower && c.has_range_upper) {
        if (!std::isfinite(c.range_lower) || !std::isfinite(c.range_upper) ||
            c.range_lower > c.range_upper) {
          add_diag("InvalidAttributeConstraint", CdIssueSeverity::Invalid, "2a-4.2.10", subj,
                   "range_lower must be <= range_upper");
        } else if (c.range_lower == c.range_upper &&
                   to_lower_ascii(trim(c.range_closure)) != "closedinterval") {
          add_diag("InvalidAttributeConstraint", CdIssueSeverity::Invalid, "2a-4.2.10", subj,
                   "Single-point range requires closedInterval closure");
        }
      }
    }
    if (c.has_precision) {
      if (sa.value_type != CdAttributeValueType::Real) {
        add_diag("ConstraintValueTypeMismatch", CdIssueSeverity::Invalid, "2a-4.2.10", subj,
                 "precision constraint is only valid for Real attributes");
      } else if (c.precision < 0) {
        add_diag("InvalidAttributeConstraint", CdIssueSeverity::Invalid, "2a-4.2.10", subj,
                 "precision must be >= 0");
      }
    }
  }

  // ComplexAttributes (§2a-4.2.11) & AttributeUsage (§2a-4.2.12)
  for (std::size_t i = 0; i < spec.complex_attributes.size(); ++i) {
    const auto& ca = spec.complex_attributes[i];
    const std::string subj = !ca.camel_case.empty() ? ("complex_attribute." + ca.camel_case)
                                                    : ("complex_attribute[" + std::to_string(i) + "]");
    register_dd_camel(ca.camel_case, "2a-4.2.11", subj);
    check_concept_ref(ca.concept_reference, reg_attr_concepts, "Attribute", subj);

    if (ca.sub_attributes.empty()) {
      add_diag("InvalidComplexAttribute", CdIssueSeverity::Invalid, "2a-4.2.11", subj,
               "ComplexAttribute requires at least one sub-attribute");
      continue;
    }

    std::set<std::string> seen_subs;
    for (const auto& u : ca.sub_attributes) {
      if (u.sub_attribute_camel_case.empty() ||
          !seen_subs.insert(u.sub_attribute_camel_case).second) {
        add_diag("InvalidComplexAttribute", CdIssueSeverity::Invalid, "2a-4.2.11", subj,
                 "Duplicate or empty sub-attribute '" + u.sub_attribute_camel_case + "'");
      } else if (simple_attr_map.find(u.sub_attribute_camel_case) == simple_attr_map.end() &&
                 complex_attr_map.find(u.sub_attribute_camel_case) == complex_attr_map.end()) {
        add_diag("InvalidComplexAttribute", CdIssueSeverity::Invalid, "2a-4.2.11", subj,
                 "Unresolved sub-attribute '" + u.sub_attribute_camel_case + "'");
      }
      if (u.lower < 0 || (!u.unbounded && u.upper < u.lower)) {
        add_diag("InvalidMultiplicity", CdIssueSeverity::Invalid, "2a-4.2.12",
                 subj + "." + u.sub_attribute_camel_case,
                 "Invalid multiplicity bounds");
      }
      if (u.sequential && !u.unbounded && u.upper <= 1) {
        add_diag("SequentialNotApplicable", CdIssueSeverity::Warning, "2a-4.2.12",
                 subj + "." + u.sub_attribute_camel_case,
                 "sequential flag is only applicable when upper > 1 or unbounded");
      }
    }
  }

  // Acyclicity check for ComplexAttributes (3-color DFS)
  std::map<std::string, int> color; // 0=unvisited, 1=visiting, 2=visited
  std::set<std::string> reported_cycles;
  std::function<void(const std::string&)> dfs = [&](const std::string& node) {
    color[node] = 1;
    auto it = complex_attr_map.find(node);
    if (it != complex_attr_map.end()) {
      for (const auto& u : it->second->sub_attributes) {
        if (complex_attr_map.find(u.sub_attribute_camel_case) == complex_attr_map.end()) continue;
        const int c = color[u.sub_attribute_camel_case];
        if (c == 1) {
          if (reported_cycles.insert(node + "->" + u.sub_attribute_camel_case).second) {
            add_diag("CyclicComplexAttribute", CdIssueSeverity::Invalid, "2a-4.2.11",
                     "complex_attribute." + node,
                     "Cycle detected through '" + u.sub_attribute_camel_case + "'");
          }
        } else if (c == 0) {
          dfs(u.sub_attribute_camel_case);
        }
      }
    }
    color[node] = 2;
  };
  for (const auto& ca : spec.complex_attributes) {
    if (!ca.camel_case.empty() && color[ca.camel_case] == 0) {
      dfs(ca.camel_case);
    }
  }

  // EnumeratedValues (§2a-4.2.13)
  std::map<std::string, std::set<int>> used_codes_per_attr;
  for (std::size_t i = 0; i < spec.enumerated_values.size(); ++i) {
    const auto& ev = spec.enumerated_values[i];
    const std::string subj = ev.item_identifier > 0
                                 ? ("enumerated_value." + std::to_string(ev.item_identifier))
                                 : ("enumerated_value[" + std::to_string(i) + "]");
    check_concept_ref(ev.concept_reference, reg_enum_concepts, "EnumeratedValue", subj);
    if (trim(ev.name).empty() || ev.numeric_code <= 0 || trim(ev.associated_attribute).empty()) {
      add_diag("InvalidEnumeratedValue", CdIssueSeverity::Invalid, "2a-4.2.13", subj,
               "EnumeratedValue requires non-empty name, numeric_code > 0, and associated_attribute");
    } else {
      auto sit = simple_attr_map.find(ev.associated_attribute);
      if (sit == simple_attr_map.end() ||
          (sit->second->value_type != CdAttributeValueType::Enumeration &&
           sit->second->value_type != CdAttributeValueType::S100CodeList)) {
        add_diag("InvalidEnumeratedValue", CdIssueSeverity::Invalid, "2a-4.2.13", subj,
                 "associated_attribute '" + ev.associated_attribute +
                     "' must be an Enumeration or S100_CodeList SimpleAttribute");
      } else if (!used_codes_per_attr[ev.associated_attribute].insert(ev.numeric_code).second) {
        add_diag("DuplicateEnumeratedNumericCode", CdIssueSeverity::Invalid, "2a-4.2.13", subj,
                 "Duplicate numeric_code " + std::to_string(ev.numeric_code) +
                     " for attribute '" + ev.associated_attribute + "'");
      }
    }
  }

  // Deterministic verdict: Invalid > Warning > Valid
  if (rep.invalid_issue_count > 0) {
    rep.verdict = CdVerdict::Invalid;
  } else if (rep.warning_issue_count > 0) {
    rep.verdict = CdVerdict::Warning;
  } else {
    rep.verdict = CdVerdict::Valid;
  }
  return rep;
}

bool parse_concept_data_dictionary_ini(std::string_view text,
                                       ConceptDataDictionarySpec* out,
                                       std::string* error) {
  if (!out) {
    if (error) *error = "null output pointer";
    return false;
  }
  ConceptDataDictionarySpec spec;
  std::string sec_kind;
  std::size_t active_idx = 0;
  bool seen_any_section = false;

  std::size_t pos = 0;
  std::size_t line_no = 0;
  while (pos <= text.size()) {
    const std::size_t nl = text.find('\n', pos);
    std::string line = trim(nl == std::string_view::npos
                                ? text.substr(pos)
                                : text.substr(pos, nl - pos));
    ++line_no;
    pos = (nl == std::string_view::npos) ? (text.size() + 1) : (nl + 1);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      const std::string section = trim(line.substr(1, line.size() - 2));
      seen_any_section = true;
      sec_kind.clear();

      if (section == "register") {
        sec_kind = "register";
      } else if (section.rfind("concept.", 0) == 0 && section.size() > 8) {
        int id = 0;
        if (!parse_int(section.substr(8), &id)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid concept id";
          return false;
        }
        sec_kind = "concept";
        active_idx = spec.concepts.size();
        spec.concepts.push_back(CdConcept{});
        spec.concepts.back().item_identifier = id;
      } else if (section.rfind("feature.", 0) == 0 && section.size() > 8) {
        sec_kind = "feature";
        active_idx = spec.features.size();
        spec.features.push_back(CdFeature{});
        spec.features.back().camel_case = section.substr(8);
      } else if (section.rfind("information.", 0) == 0 && section.size() > 12) {
        sec_kind = "information";
        active_idx = spec.informations.size();
        spec.informations.push_back(CdInformation{});
        spec.informations.back().camel_case = section.substr(12);
      } else if (section.rfind("simple_attribute.", 0) == 0 && section.size() > 17) {
        sec_kind = "simple_attribute";
        active_idx = spec.simple_attributes.size();
        spec.simple_attributes.push_back(CdSimpleAttribute{});
        spec.simple_attributes.back().camel_case = section.substr(17);
      } else if (section.rfind("complex_attribute.", 0) == 0 && section.size() > 18) {
        sec_kind = "complex_attribute";
        active_idx = spec.complex_attributes.size();
        spec.complex_attributes.push_back(CdComplexAttribute{});
        spec.complex_attributes.back().camel_case = section.substr(18);
      } else if (section.rfind("enumerated_value.", 0) == 0 && section.size() > 17) {
        int id = 0;
        if (!parse_int(section.substr(17), &id)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid enumerated_value id";
          return false;
        }
        sec_kind = "enumerated_value";
        active_idx = spec.enumerated_values.size();
        spec.enumerated_values.push_back(CdEnumeratedValue{});
        spec.enumerated_values.back().item_identifier = id;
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

    if (sec_kind == "register") {
      if (key == "name" || key == "register_name") spec.register_name = val;
      else if (key == "version") spec.version = val;
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown register key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "concept") {
      auto& c = spec.concepts[active_idx];
      if (key == "item_identifier") {
        if (!parse_int(val, &c.item_identifier)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid item_identifier";
          return false;
        }
      } else if (key == "name") c.name = val;
      else if (key == "definition") c.definition = val;
      else if (key == "camel_case") c.camel_case = val;
      else if (key == "item_status") c.item_status = val;
      else if (key == "remarks") c.remarks = val;
      else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown concept key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "feature") {
      auto& f = spec.features[active_idx];
      if (key == "item_identifier") {
        if (!parse_int(val, &f.item_identifier)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid item_identifier";
          return false;
        }
      } else if (key == "name") f.name = val;
      else if (key == "definition") f.definition = val;
      else if (key == "camel_case") f.camel_case = val;
      else if (key == "feature_use_type") {
        if (!parse_feature_use_type(val, &f.feature_use_type)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid feature_use_type '" + val + "'";
          return false;
        }
      } else if (key == "distinctions") f.distinctions = split_list(val);
      else if (key == "concept_reference") {
        if (!parse_int(val, &f.concept_reference)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid concept_reference";
          return false;
        }
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown feature key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "information") {
      auto& inf = spec.informations[active_idx];
      if (key == "item_identifier") {
        if (!parse_int(val, &inf.item_identifier)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid item_identifier";
          return false;
        }
      } else if (key == "name") inf.name = val;
      else if (key == "definition") inf.definition = val;
      else if (key == "camel_case") inf.camel_case = val;
      else if (key == "distinctions") inf.distinctions = split_list(val);
      else if (key == "concept_reference") {
        if (!parse_int(val, &inf.concept_reference)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid concept_reference";
          return false;
        }
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown information key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "simple_attribute") {
      auto& sa = spec.simple_attributes[active_idx];
      if (key == "item_identifier") {
        if (!parse_int(val, &sa.item_identifier)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid item_identifier";
          return false;
        }
      } else if (key == "name") sa.name = val;
      else if (key == "definition") sa.definition = val;
      else if (key == "camel_case") sa.camel_case = val;
      else if (key == "concept_reference") {
        if (!parse_int(val, &sa.concept_reference)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid concept_reference";
          return false;
        }
      } else if (key == "value_type") {
        if (!parse_value_type(val, &sa.value_type)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid value_type '" + val + "'";
          return false;
        }
      } else if (key == "quantity_spec" || key == "quantity_specification") {
        if (!parse_quantity_spec(val, &sa.quantity_spec)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid quantity_spec '" + val + "'";
          return false;
        }
      } else if (key == "dictionary_reference") sa.dictionary_reference = val;
      else if (key == "string_length") {
        if (!parse_int(val, &sa.constraints.string_length)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid string_length";
          return false;
        }
        sa.constraints.has_string_length = true;
      } else if (key == "text_pattern") sa.constraints.text_pattern = val;
      else if (key == "range_lower") {
        if (!parse_double(val, &sa.constraints.range_lower)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid range_lower";
          return false;
        }
        sa.constraints.has_range = true;
        sa.constraints.has_range_lower = true;
      } else if (key == "range_upper") {
        if (!parse_double(val, &sa.constraints.range_upper)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid range_upper";
          return false;
        }
        sa.constraints.has_range = true;
        sa.constraints.has_range_upper = true;
      } else if (key == "range_closure") {
        sa.constraints.has_range = true;
        sa.constraints.range_closure = val;
      } else if (key == "precision") {
        if (!parse_int(val, &sa.constraints.precision)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid precision";
          return false;
        }
        sa.constraints.has_precision = true;
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown simple_attribute key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "complex_attribute") {
      auto& ca = spec.complex_attributes[active_idx];
      if (key == "item_identifier") {
        if (!parse_int(val, &ca.item_identifier)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid item_identifier";
          return false;
        }
      } else if (key == "name") ca.name = val;
      else if (key == "definition") ca.definition = val;
      else if (key == "camel_case") ca.camel_case = val;
      else if (key == "concept_reference") {
        if (!parse_int(val, &ca.concept_reference)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid concept_reference";
          return false;
        }
      } else if (key == "sub_attributes" || key == "sub_attribute") {
        for (const auto& tok : split_list(val)) {
          CdAttributeUsage u;
          if (!parse_usage_token(tok, &u)) {
            if (error) *error = "line " + std::to_string(line_no) + ": invalid sub_attribute usage '" + tok + "'";
            return false;
          }
          ca.sub_attributes.push_back(std::move(u));
        }
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown complex_attribute key '" + key + "'";
        return false;
      }
    } else if (sec_kind == "enumerated_value") {
      auto& ev = spec.enumerated_values[active_idx];
      if (key == "item_identifier") {
        if (!parse_int(val, &ev.item_identifier)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid item_identifier";
          return false;
        }
      } else if (key == "name") ev.name = val;
      else if (key == "definition") ev.definition = val;
      else if (key == "numeric_code") {
        if (!parse_int(val, &ev.numeric_code)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid numeric_code";
          return false;
        }
      } else if (key == "associated_attribute") ev.associated_attribute = val;
      else if (key == "concept_reference") {
        if (!parse_int(val, &ev.concept_reference)) {
          if (error) *error = "line " + std::to_string(line_no) + ": invalid concept_reference";
          return false;
        }
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown enumerated_value key '" + key + "'";
        return false;
      }
    }
  }

  if (!seen_any_section) {
    if (error) *error = "empty concept/data dictionary INI";
    return false;
  }

  *out = std::move(spec);
  return true;
}

bool load_concept_data_dictionary_file(const std::filesystem::path& path,
                                       ConceptDataDictionarySpec* out,
                                       std::string* error) {
  std::ifstream in(path, std::ios::in | std::ios::binary);
  if (!in.is_open()) {
    if (error) *error = "cannot open file: " + path.string();
    return false;
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  return parse_concept_data_dictionary_ini(ss.str(), out, error);
}

std::string format_concept_data_dictionary_text(const ConceptDataDictionaryReport& report) {
  std::ostringstream out;
  out << "S-100 Part 2a Concept & Data Dictionary Report\n";
  out << "verdict=" << verdict_str(report.verdict) << "\n";
  out << "register_name=" << report.register_name << "\n";
  out << "version=" << report.version << "\n";
  out << "concepts=" << report.concept_count << "\n";
  out << "features=" << report.feature_count << "\n";
  out << "informations=" << report.information_count << "\n";
  out << "simple_attributes=" << report.simple_attribute_count << "\n";
  out << "complex_attributes=" << report.complex_attribute_count << "\n";
  out << "enumerated_values=" << report.enumerated_value_count << "\n";
  out << "invalid_issues=" << report.invalid_issue_count << "\n";
  out << "warning_issues=" << report.warning_issue_count << "\n";
  for (const auto& d : report.diagnostics) {
    out << "diagnostic=" << severity_str(d.severity)
        << "|" << d.clause << "|" << d.code
        << "|" << d.subject << "|" << d.detail << "\n";
  }
  return out.str();
}

} // namespace s100
