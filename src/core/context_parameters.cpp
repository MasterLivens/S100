#include "s100/context_parameters.hpp"

#include <pugixml.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string_view>
#include <tuple>

namespace s100 {
namespace {

std::string trim_ascii(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string to_lower_ascii(std::string s) {
  for (char& c : s) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return s;
}

std::string to_upper_ascii(std::string s) {
  for (char& c : s) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  }
  return s;
}

std::string normalize_product_id(std::string s) {
  return to_upper_ascii(trim_ascii(s));
}

std::string local_name(const char* raw) {
  if (!raw) return {};
  std::string_view sv(raw);
  const auto colon = sv.rfind(':');
  return std::string(colon == std::string_view::npos ? sv : sv.substr(colon + 1));
}

pugi::xml_node first_child_local(pugi::xml_node parent, const std::string& target_lower) {
  for (pugi::xml_node ch : parent.children()) {
    if (to_lower_ascii(local_name(ch.name())) == target_lower) return ch;
  }
  return {};
}

ContextParamType parse_param_type(const std::string& raw) {
  const std::string l = to_lower_ascii(trim_ascii(raw));
  if (l == "boolean") return ContextParamType::Boolean;
  if (l == "integer") return ContextParamType::Integer;
  if (l == "double" || l == "real") return ContextParamType::Double;
  if (l == "string") return ContextParamType::String;
  if (l == "date") return ContextParamType::Date;
  return ContextParamType::Unknown;
}

// Fast 8 KiB header check so scan_directory skips huge FC XMLs without full DOM parse.
bool looks_like_pc_xml(const std::filesystem::path& p) {
  std::ifstream ifs(p, std::ios::binary);
  if (!ifs) return false;
  std::string buf(8192, '\0');
  ifs.read(buf.data(), static_cast<std::streamsize>(buf.size()));
  buf.resize(static_cast<std::size_t>(ifs.gcount()));
  return buf.find("portrayalCatalog") != std::string::npos ||
         buf.find("portrayalCatalogue") != std::string::npos;
}

bool parse_double_strict(const std::string& raw, double& out) {
  const std::string t = trim_ascii(raw);
  if (t.empty()) return false;
  char* end = nullptr;
  out = std::strtod(t.c_str(), &end);
  if (end != t.c_str() + t.size()) return false;
  return std::isfinite(out);
}

bool parse_int64_strict(const std::string& raw, long long& out) {
  const std::string t = trim_ascii(raw);
  if (t.empty()) return false;
  char* end = nullptr;
  out = std::strtoll(t.c_str(), &end, 10);
  return end == t.c_str() + t.size();
}

bool is_valid_date_string(const std::string& raw) {
  const std::string t = trim_ascii(raw);
  int y = 0, m = 0, d = 0;
  if (t.size() == 10 && t[4] == '-' && t[7] == '-') {
    for (int i : {0, 1, 2, 3, 5, 6, 8, 9}) {
      if (!std::isdigit(static_cast<unsigned char>(t[i]))) return false;
    }
    y = std::stoi(t.substr(0, 4));
    m = std::stoi(t.substr(5, 2));
    d = std::stoi(t.substr(8, 2));
  } else if (t.size() == 8) {
    for (char c : t) {
      if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    }
    y = std::stoi(t.substr(0, 4));
    m = std::stoi(t.substr(4, 2));
    d = std::stoi(t.substr(6, 2));
  } else {
    return false;
  }
  return y >= 1 && m >= 1 && m <= 12 && d >= 1 && d <= 31;
}

bool normalize_and_check_type(ContextParamType type,
                              const std::string& raw_value,
                              std::string& normalized_out,
                              std::string& err_msg) {
  const std::string t = trim_ascii(raw_value);
  switch (type) {
    case ContextParamType::Boolean: {
      const std::string l = to_lower_ascii(t);
      if (l == "true" || l == "1") {
        normalized_out = "true";
        return true;
      }
      if (l == "false" || l == "0") {
        normalized_out = "false";
        return true;
      }
      err_msg = "expected Boolean (true/false/1/0), got '" + raw_value + "'";
      return false;
    }
    case ContextParamType::Integer: {
      long long iv = 0;
      if (!parse_int64_strict(t, iv)) {
        err_msg = "expected Integer, got '" + raw_value + "'";
        return false;
      }
      normalized_out = std::to_string(iv);
      return true;
    }
    case ContextParamType::Double: {
      double dv = 0.0;
      if (!parse_double_strict(t, dv)) {
        err_msg = "expected finite Double, got '" + raw_value + "'";
        return false;
      }
      normalized_out = t;
      return true;
    }
    case ContextParamType::Date: {
      if (!is_valid_date_string(t)) {
        err_msg = "expected Date (YYYY-MM-DD or YYYYMMDD), got '" + raw_value + "'";
        return false;
      }
      normalized_out = t;
      return true;
    }
    case ContextParamType::String:
    case ContextParamType::Unknown:
    default:
      normalized_out = raw_value;
      return true;
  }
}

bool values_equal_bool_aware(const std::string& lhs, const std::string& rhs) {
  const std::string a = to_lower_ascii(trim_ascii(lhs));
  const std::string b = to_lower_ascii(trim_ascii(rhs));
  if (a == b) return true;
  auto norm_bool = [](const std::string& s) -> int {
    if (s == "true" || s == "1") return 1;
    if (s == "false" || s == "0") return 0;
    return -1;
  };
  const int ba = norm_bool(a);
  const int bb = norm_bool(b);
  return ba >= 0 && bb >= 0 && ba == bb;
}

bool eval_enable_clause(const std::string& clause,
                        const std::map<std::string, std::string>& eff) {
  static const std::regex re(
      R"(^\s*//([A-Za-z0-9_.-]+)(?:\[\d+\])?\s*(!=|=)\s*['"]([^'"]*)['"]\s*$)");
  std::smatch m;
  if (!std::regex_match(clause, m, re)) return true;
  const std::string pid = m[1].str();
  const std::string op = m[2].str();
  const std::string rhs = m[3].str();
  const auto it = eff.find(pid);
  const std::string lhs = (it != eff.end()) ? it->second : std::string();
  const bool eq = values_equal_bool_aware(lhs, rhs);
  return (op == "=") ? eq : !eq;
}

std::vector<std::string> split_keyword(const std::string& expr, const std::string& kw) {
  std::vector<std::string> out;
  const std::string low = to_lower_ascii(expr);
  const std::string needle = " " + kw + " ";
  std::size_t pos = 0;
  while (pos <= expr.size()) {
    const auto f = low.find(needle, pos);
    if (f == std::string::npos) {
      out.push_back(trim_ascii(expr.substr(pos)));
      break;
    }
    out.push_back(trim_ascii(expr.substr(pos, f - pos)));
    pos = f + needle.size();
  }
  return out;
}

bool eval_enable_expr(const std::string& expr,
                      const std::map<std::string, std::string>& eff) {
  const std::string t = trim_ascii(expr);
  if (t.empty()) return true;
  // Disjunction of conjunctions: split by " or ", then each by " and ".
  const auto or_parts = split_keyword(t, "or");
  for (const auto& op : or_parts) {
    const auto and_parts = split_keyword(op, "and");
    bool all_ok = true;
    for (const auto& ap : and_parts) {
      if (!eval_enable_clause(ap, eff)) {
        all_ok = false;
        break;
      }
    }
    if (all_ok) return true;
  }
  return false;
}

bool eval_xpath_comparison(const std::string& xpath,
                           const std::map<std::string, std::string>& eff,
                           std::string* ref_a = nullptr,
                           std::string* ref_b = nullptr) {
  static const std::regex re(
      R"(^\s*//([A-Za-z0-9_.-]+)(?:\[\d+\])?\s*(<=|>=|!=|<|>|=)\s*//([A-Za-z0-9_.-]+)(?:\[\d+\])?\s*$)");
  std::smatch m;
  if (!std::regex_match(xpath, m, re)) return true;
  const std::string pa = m[1].str();
  const std::string op = m[2].str();
  const std::string pb = m[3].str();
  if (ref_a) *ref_a = pa;
  if (ref_b) *ref_b = pb;

  const auto ita = eff.find(pa);
  const auto itb = eff.find(pb);
  if (ita == eff.end() || itb == eff.end()) return true;
  double va = 0.0, vb = 0.0;
  if (!parse_double_strict(ita->second, va) || !parse_double_strict(itb->second, vb)) {
    return true;
  }
  if (op == "<=") return va <= vb;
  if (op == ">=") return va >= vb;
  if (op == "<") return va < vb;
  if (op == ">") return va > vb;
  if (op == "=") return va == vb;
  if (op == "!=") return va != vb;
  return true;
}

}  // namespace

ContextParamExposure classify_context_param_exposure(const std::string& param_id) {
  static const std::set<std::string> kEcdisBound = {
      "SafetyDepth",
      "SafetyContour",
      "FourShades",
      "ShallowContour",
      "DeepContour",
      "ShallowWaterDangers",
      "PlainBoundaries",
      "SimplifiedSymbols",
      "FullLightLines",
      "RadarOverlay",
      "IgnoreScaleMinimum",
  };
  return kEcdisBound.count(param_id) > 0 ? ContextParamExposure::EcdisBound
                                         : ContextParamExposure::MarinerExposed;
}

std::string format_context_param_type(ContextParamType type) {
  switch (type) {
    case ContextParamType::Boolean: return "Boolean";
    case ContextParamType::Integer: return "Integer";
    case ContextParamType::Double: return "Double";
    case ContextParamType::String: return "String";
    case ContextParamType::Date: return "Date";
    default: return "Unknown";
  }
}

std::string format_context_param_exposure(ContextParamExposure exposure) {
  return exposure == ContextParamExposure::EcdisBound ? "ECDIS-BOUND"
                                                      : "MARINER-EXPOSED";
}

bool ContextParameterStore::load_pc_xml_file(const std::filesystem::path& xml_path,
                                             std::string* error) {
  pugi::xml_document doc;
  const pugi::xml_parse_result pr = doc.load_file(xml_path.c_str());
  if (!pr) {
    if (error) *error = std::string("XML parse error: ") + pr.description();
    return false;
  }
  const pugi::xml_node root = doc.document_element();
  const std::string rname = local_name(root.name());
  if (rname != "portrayalCatalog" && rname != "portrayalCatalogue") {
    if (error) *error = "not a Portrayal Catalogue XML (root <" + rname + ">)";
    return false;
  }

  std::string product_id;
  std::string version;
  for (pugi::xml_attribute attr : root.attributes()) {
    const std::string k = to_lower_ascii(local_name(attr.name()));
    if (k == "productid") product_id = normalize_product_id(attr.value());
    else if (k == "version") version = trim_ascii(attr.value());
  }
  if (product_id.empty()) {
    if (error) *error = "PC XML missing productId attribute";
    return false;
  }

  ProductContextCatalogue cat;
  cat.product_id = product_id;
  cat.version = version;
  cat.file_path = xml_path;

  const pugi::xml_node ctx = first_child_local(root, "context");
  if (ctx) {
    for (pugi::xml_node pnode : ctx.children()) {
      if (to_lower_ascii(local_name(pnode.name())) != "parameter") continue;
      ContextParamDefinition def;
      def.id = trim_ascii(pnode.attribute("id").value());
      if (def.id.empty()) continue;
      def.enable_expr = trim_ascii(pnode.attribute("enable").value());
      def.exposure = classify_context_param_exposure(def.id);

      if (const pugi::xml_node dnode = first_child_local(pnode, "description")) {
        if (const pugi::xml_node n = first_child_local(dnode, "name")) {
          def.name = trim_ascii(n.child_value());
        }
        if (const pugi::xml_node d = first_child_local(dnode, "description")) {
          def.description = trim_ascii(d.child_value());
        }
        if (const pugi::xml_node l = first_child_local(dnode, "language")) {
          const std::string lang = trim_ascii(l.child_value());
          if (!lang.empty()) def.language = lang;
        }
      }
      if (const pugi::xml_node tnode = first_child_local(pnode, "type")) {
        def.type = parse_param_type(tnode.child_value());
      }
      if (const pugi::xml_node vnode = first_child_local(pnode, "default")) {
        def.default_value = trim_ascii(vnode.child_value());
        if (def.type == ContextParamType::Boolean) {
          std::string norm, ignore;
          if (normalize_and_check_type(def.type, def.default_value, norm, ignore)) {
            def.default_value = norm;
          }
        }
      }
      for (pugi::xml_node valnode : pnode.children()) {
        if (to_lower_ascii(local_name(valnode.name())) != "validate") continue;
        ContextParamValidationRule rule;
        if (const pugi::xml_node xp = first_child_local(valnode, "xpath")) {
          rule.xpath = trim_ascii(xp.child_value());
        }
        if (const pugi::xml_node rx = first_child_local(valnode, "regex")) {
          rule.regex = trim_ascii(rx.child_value());
        }
        if (const pugi::xml_node em = first_child_local(valnode, "errormessage")) {
          if (const pugi::xml_node txt = first_child_local(em, "text")) {
            rule.error_message = trim_ascii(txt.child_value());
          } else {
            rule.error_message = trim_ascii(em.child_value());
          }
        }
        if (!rule.xpath.empty() || !rule.regex.empty()) {
          def.validations.push_back(std::move(rule));
        }
      }
      cat.parameters.push_back(std::move(def));
    }
  }

  // Deduplicate by (product_id, version).
  bool replaced = false;
  for (auto& existing : products_) {
    if (existing.product_id == cat.product_id && existing.version == cat.version) {
      existing = std::move(cat);
      replaced = true;
      break;
    }
  }
  if (!replaced) {
    products_.push_back(std::move(cat));
    std::sort(products_.begin(), products_.end(),
              [](const ProductContextCatalogue& a, const ProductContextCatalogue& b) {
                return std::tie(a.product_id, a.version) <
                       std::tie(b.product_id, b.version);
              });
  }
  return true;
}

bool ContextParameterStore::scan_directory(const std::filesystem::path& root_dir,
                                           std::string* error) {
  std::error_code ec;
  if (!std::filesystem::exists(root_dir, ec) ||
      !std::filesystem::is_directory(root_dir, ec)) {
    if (error) *error = "directory does not exist or is not a directory: " + root_dir.string();
    return false;
  }

  std::vector<std::filesystem::path> xml_files;
  for (std::filesystem::recursive_directory_iterator it(root_dir, ec), end;
       it != end && !ec; it.increment(ec)) {
    if (!it->is_regular_file(ec)) continue;
    if (to_lower_ascii(it->path().extension().string()) == ".xml") {
      xml_files.push_back(it->path());
    }
  }
  std::sort(xml_files.begin(), xml_files.end());

  for (const auto& f : xml_files) {
    if (!looks_like_pc_xml(f)) continue;
    load_pc_xml_file(f, nullptr);
  }
  return true;
}

const std::vector<ProductContextCatalogue>& ContextParameterStore::products() const {
  return products_;
}

const ProductContextCatalogue* ContextParameterStore::find_product(
    const std::string& product_id) const {
  const std::string norm = normalize_product_id(product_id);
  const ProductContextCatalogue* best = nullptr;
  for (const auto& p : products_) {
    if (p.product_id == norm) best = &p;  // sorted ascending, so last is highest version
  }
  return best;
}

std::map<std::string, std::string> ContextParameterStore::build_effective_map(
    const ProductContextCatalogue& prod,
    const std::string* override_param,
    const std::string* override_val) const {
  std::map<std::string, std::string> eff;
  for (const auto& def : prod.parameters) {
    eff[def.id] = def.default_value;
  }
  const auto oit = overrides_.find(prod.product_id);
  if (oit != overrides_.end()) {
    for (const auto& kv : oit->second) {
      eff[kv.first] = kv.second;
    }
  }
  if (override_param && override_val) {
    eff[*override_param] = *override_val;
  }
  return eff;
}

bool ContextParameterStore::validate_product_rules(
    const ProductContextCatalogue& prod,
    const std::map<std::string, std::string>& eff,
    const std::string* only_param_or_referencing,
    std::vector<ContextParamValidationError>& out_errors) const {
  bool ok = true;
  for (const auto& def : prod.parameters) {
    const auto vit = eff.find(def.id);
    const std::string val = (vit != eff.end()) ? vit->second : def.default_value;

    for (const auto& rule : def.validations) {
      if (!rule.regex.empty()) {
        if (!only_param_or_referencing || *only_param_or_referencing == def.id) {
          try {
            const std::regex re(rule.regex);
            if (!std::regex_match(val, re)) {
              ok = false;
              out_errors.push_back(
                  {prod.product_id, def.id, "regex_failed",
                   rule.error_message.empty()
                       ? ("value '" + val + "' failed regex " + rule.regex)
                       : rule.error_message});
            }
          } catch (const std::regex_error&) {
            // Ignore malformed regex in external XML gracefully.
          }
        }
      }
      if (!rule.xpath.empty()) {
        std::string ref_a, ref_b;
        const bool pass = eval_xpath_comparison(rule.xpath, eff, &ref_a, &ref_b);
        const bool relevant =
            !only_param_or_referencing ||
            *only_param_or_referencing == def.id ||
            *only_param_or_referencing == ref_a ||
            *only_param_or_referencing == ref_b;
        if (relevant && !pass) {
          ok = false;
          out_errors.push_back(
              {prod.product_id, def.id, "xpath_failed",
               rule.error_message.empty()
                   ? ("xpath constraint failed: " + rule.xpath)
                   : rule.error_message});
        }
      }
    }
  }
  return ok;
}

bool ContextParameterStore::set_value(const std::string& product_id,
                                      const std::string& param_id,
                                      const std::string& raw_value,
                                      ContextParamValidationError* error) {
  const ProductContextCatalogue* prod = find_product(product_id);
  if (!prod) {
    if (error) {
      *error = {normalize_product_id(product_id), param_id, "unknown_product",
                "unknown product '" + product_id + "'"};
    }
    return false;
  }
  const ContextParamDefinition* def = nullptr;
  for (const auto& d : prod->parameters) {
    if (d.id == param_id) {
      def = &d;
      break;
    }
  }
  if (!def) {
    if (error) {
      *error = {prod->product_id, param_id, "unknown_param",
                "unknown parameter '" + param_id + "' for product " + prod->product_id};
    }
    return false;
  }

  std::string normalized;
  std::string type_err;
  if (!normalize_and_check_type(def->type, raw_value, normalized, type_err)) {
    if (error) {
      *error = {prod->product_id, param_id, "type_error", type_err};
    }
    return false;
  }

  const auto candidate_eff = build_effective_map(*prod, &param_id, &normalized);
  std::vector<ContextParamValidationError> errs;
  if (!validate_product_rules(*prod, candidate_eff, &param_id, errs)) {
    if (error && !errs.empty()) *error = errs.front();
    return false;
  }

  overrides_[prod->product_id][param_id] = normalized;
  return true;
}

bool ContextParameterStore::reset_value(const std::string& product_id,
                                        const std::string& param_id) {
  const std::string norm = normalize_product_id(product_id);
  auto pit = overrides_.find(norm);
  if (pit == overrides_.end()) return false;
  const bool erased = pit->second.erase(param_id) > 0;
  if (pit->second.empty()) overrides_.erase(pit);
  return erased;
}

bool ContextParameterStore::reset_product(const std::string& product_id) {
  return overrides_.erase(normalize_product_id(product_id)) > 0;
}

bool ContextParameterStore::is_enabled(const std::string& product_id,
                                       const std::string& param_id) const {
  const ProductContextCatalogue* prod = find_product(product_id);
  if (!prod) return false;
  const ContextParamDefinition* def = nullptr;
  for (const auto& d : prod->parameters) {
    if (d.id == param_id) {
      def = &d;
      break;
    }
  }
  if (!def) return false;
  if (def->enable_expr.empty()) return true;
  const auto eff = build_effective_map(*prod);
  return eval_enable_expr(def->enable_expr, eff);
}

std::vector<EffectiveContextParam> ContextParameterStore::effective_parameters(
    const std::string& product_id) const {
  std::vector<EffectiveContextParam> out;
  const std::string norm = normalize_product_id(product_id);
  for (const auto& prod : products_) {
    if (!norm.empty() && prod.product_id != norm) continue;
    const auto eff = build_effective_map(prod);
    const auto oit = overrides_.find(prod.product_id);
    for (const auto& def : prod.parameters) {
      EffectiveContextParam ep;
      ep.product_id = prod.product_id;
      ep.definition = def;
      const auto vit = eff.find(def.id);
      ep.effective_value = (vit != eff.end()) ? vit->second : def.default_value;
      ep.is_overridden =
          (oit != overrides_.end() && oit->second.count(def.id) > 0);
      ep.enabled = def.enable_expr.empty() ? true : eval_enable_expr(def.enable_expr, eff);
      out.push_back(std::move(ep));
    }
  }
  return out;
}

std::vector<ContextParamValidationError> ContextParameterStore::validate_all(
    const std::string& product_id) const {
  std::vector<ContextParamValidationError> errs;
  const std::string norm = normalize_product_id(product_id);
  for (const auto& prod : products_) {
    if (!norm.empty() && prod.product_id != norm) continue;
    const auto eff = build_effective_map(prod);
    validate_product_rules(prod, eff, nullptr, errs);
  }
  return errs;
}

std::map<std::string, std::string> ContextParameterStore::export_effective_values(
    const std::string& product_id) const {
  const ProductContextCatalogue* prod = find_product(product_id);
  if (!prod) return {};
  return build_effective_map(*prod);
}

std::map<std::string, std::string> ContextParameterStore::export_overrides(
    const std::string& product_id) const {
  const auto it = overrides_.find(normalize_product_id(product_id));
  if (it == overrides_.end()) return {};
  return it->second;
}

std::string format_context_parameters_text(const ContextParameterStore& store) {
  const auto& prods = store.products();
  const auto effs = store.effective_parameters();
  const auto errs = store.validate_all();

  int mariner_cnt = 0;
  int override_cnt = 0;
  for (const auto& e : effs) {
    if (e.definition.exposure == ContextParamExposure::MarinerExposed) ++mariner_cnt;
    if (e.is_overridden) ++override_cnt;
  }

  std::ostringstream os;
  os << "Context Parameters (S-98 §17)\n";
  os << "Products: " << prods.size()
     << " | Total Parameters: " << effs.size()
     << " | Mariner-Exposed: " << mariner_cnt
     << " | Overrides: " << override_cnt
     << " | Validation: "
     << (errs.empty() ? "OK" : ("FAILED (" + std::to_string(errs.size()) + ")"))
     << "\n";

  for (const auto& prod : prods) {
    os << "\n[" << prod.product_id << " PC " << prod.version << "]\n";
    if (prod.parameters.empty()) {
      os << " - (0 parameters)\n";
      continue;
    }
    const auto peffs = store.effective_parameters(prod.product_id);
    for (const auto& ep : peffs) {
      os << " - " << ep.definition.id
         << " | " << format_context_param_type(ep.definition.type)
         << " | " << ep.effective_value
         << (ep.is_overridden ? " [override]" : "")
         << " | " << (ep.enabled ? "ENABLED" : "DISABLED")
         << " | " << format_context_param_exposure(ep.definition.exposure)
         << "\n";
    }
  }

  os << "\n[Mariner-Exposed Parameters]\n";
  if (mariner_cnt == 0) {
    os << " - (none)\n";
  } else {
    for (const auto& ep : effs) {
      if (ep.definition.exposure != ContextParamExposure::MarinerExposed) continue;
      os << " - " << ep.product_id << ":" << ep.definition.id
         << " = " << ep.effective_value
         << (ep.is_overridden ? " [override]" : "") << "\n";
    }
  }

  if (!errs.empty()) {
    os << "\n[Validation Errors]\n";
    for (const auto& err : errs) {
      os << " - " << err.product_id << ":" << err.param_id
         << " [" << err.code << "] " << err.message << "\n";
    }
  }
  return os.str();
}

}  // namespace s100
