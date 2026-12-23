#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace s100 {

enum class ContextParamType : std::uint8_t {
  Unknown = 0,
  Boolean = 1,
  Integer = 2,
  Double = 3,
  String = 4,
  Date = 5
};

enum class ContextParamExposure : std::uint8_t {
  EcdisBound = 1,      // known standard ECDIS display-bound parameter
  MarinerExposed = 2   // S-98 §17: unbound or future PC-added parameter exposed to Mariner
};

struct ContextParamValidationRule {
  std::string xpath;          // e.g. "//ShallowContour <= //SafetyContour" (XML-unescaped)
  std::string regex;          // e.g. "^[a-z]{3}$"
  std::string error_message;  // from <errorMessage><text>...</text></errorMessage> (XML-unescaped)
};

struct ContextParamDefinition {
  std::string id;
  std::string name;
  std::string description;
  std::string language{"eng"};
  ContextParamType type{ContextParamType::Unknown};
  std::string default_value;
  std::string enable_expr;  // optional enable attribute, e.g. "//FourShades[1]='true' or //FourShades[1]='1'"
  std::vector<ContextParamValidationRule> validations;
  ContextParamExposure exposure{ContextParamExposure::MarinerExposed};
};

struct ProductContextCatalogue {
  std::string product_id;   // normalized, e.g. "S-101"
  std::string version;      // e.g. "2.0.0"
  std::filesystem::path file_path;
  std::vector<ContextParamDefinition> parameters;  // 0 for S-111 PC 2.0.0 is valid
};

struct ContextParamValidationError {
  std::string product_id;
  std::string param_id;
  std::string code;     // e.g. "unknown_product", "unknown_param", "type_error", "regex_failed", "xpath_failed"
  std::string message;  // preserves PC <errorMessage><text> when available
};

struct EffectiveContextParam {
  std::string product_id;
  ContextParamDefinition definition;
  std::string effective_value;
  bool is_overridden{false};
  bool enabled{true};
};

ContextParamExposure classify_context_param_exposure(const std::string& param_id);
std::string format_context_param_type(ContextParamType type);
std::string format_context_param_exposure(ContextParamExposure exposure);

class ContextParameterStore {
 public:
  // Parses one PC XML file read-only (handles BOM, PIs, comments, XML entities, full file for tail <context>).
  // Returns false if file cannot be read or is not a Portrayal Catalogue XML.
  bool load_pc_xml_file(const std::filesystem::path& xml_path,
                        std::string* error = nullptr);

  // Recursively scans `root_dir` read-only for PC XML files (skips FC / AlertCatalog / non-PC XML).
  // Returns false if `root_dir` does not exist or is not a directory.
  bool scan_directory(const std::filesystem::path& root_dir,
                      std::string* error = nullptr);

  // Deterministic list of loaded products sorted by (product_id, version).
  const std::vector<ProductContextCatalogue>& products() const;

  // Sets an override for (product_id, param_id) after type + regex + xpath validation.
  // On failure, leaves store unchanged and populates `error`.
  bool set_value(const std::string& product_id,
                 const std::string& param_id,
                 const std::string& raw_value,
                 ContextParamValidationError* error = nullptr);

  // Resets one parameter override or all overrides for a product.
  bool reset_value(const std::string& product_id, const std::string& param_id);
  bool reset_product(const std::string& product_id);

  // Evaluates `enable_expr` for a parameter under current effective values.
  bool is_enabled(const std::string& product_id, const std::string& param_id) const;

  // Returns current effective state of all parameters for one product (or all products).
  std::vector<EffectiveContextParam> effective_parameters(const std::string& product_id = {}) const;

  // Validates cross-parameter consistency across all loaded products (or one product).
  std::vector<ContextParamValidationError> validate_all(const std::string& product_id = {}) const;

  // Exports deterministic sorted (id -> effective_value) map for portrayal consumption.
  std::map<std::string, std::string> export_effective_values(const std::string& product_id) const;
  std::map<std::string, std::string> export_overrides(const std::string& product_id) const;

 private:
  const ProductContextCatalogue* find_product(const std::string& product_id) const;
  std::map<std::string, std::string> build_effective_map(
      const ProductContextCatalogue& prod,
      const std::string* override_param = nullptr,
      const std::string* override_val = nullptr) const;
  bool validate_product_rules(
      const ProductContextCatalogue& prod,
      const std::map<std::string, std::string>& eff,
      const std::string* only_param_or_referencing,
      std::vector<ContextParamValidationError>& out_errors) const;

  std::vector<ProductContextCatalogue> products_;
  // product_id -> (param_id -> override_value)
  std::map<std::string, std::map<std::string, std::string>> overrides_;
};

std::string format_context_parameters_text(const ContextParameterStore& store);

}  // namespace s100
