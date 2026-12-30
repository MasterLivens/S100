#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class HpIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class HpVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

// §16a-4.2 / §16a-7.1 Target display system class
enum class HpSystemClass : std::uint8_t {
  Ecdis = 1,
  Ins = 2,
  NavigationImo = 3,
  BridgeNonImo = 4,
  Other = 5
};

// §16a-5.2 / §16a-12.1 Active operational context
enum class HpOperationMode : std::uint8_t {
  RouteMonitoring = 1,
  RoutePlanning = 2,
  OtherOperation = 3
};

// §16a-5.2 Layer set selection model
enum class HpLayerSetModel : std::uint8_t {
  Fixed = 1,
  Flexible = 2
};

// §16a-5.1 Navigation symbol source
enum class HpSymbolSource : std::uint8_t {
  ImoSn243 = 1,
  IhoS4 = 2,
  NewSymbology = 3
};

// §16a-12.1 & §16a-12.2 Display screen specifications
struct HpDisplaySpec {
  double width_mm{270.0};                    // ECDIS RouteMonitoring >= 270.0
  double height_mm{270.0};                   // ECDIS RouteMonitoring >= 270.0
  int r_steps{256};                          // >= 256
  int g_steps{256};                          // >= 256
  int b_steps{256};                          // >= 256
  bool blacker_than_black_supported{true};   // Required for IMO nav systems
  bool colour_discrimination_verified{true}; // Required for IMO nav systems
};

// Participating S-100 product in a harmonised multi-product portrayal
struct HpProductEntry {
  std::string product_id; // Required non-empty, unique (e.g. "S-101", "S-102")
  bool visible{true};
  int screen_layer_priority{0};                     // Higher value = higher priority in screen & pick report
  bool conforms_s98_colours{true};                  // §16a-7.1
  bool supports_day{true};                          // §16a-6.1
  bool supports_dusk{true};                         // §16a-6.1
  bool supports_night{true};                        // §16a-6.1
  bool uses_red_night_symbols{false};               // §16a-7
  bool red_symbols_have_distinguishing_shape{true}; // §16a-7
  bool uses_scale_bands{false};                     // §16a-5.3
  bool uses_scale_min_max{false};                   // §16a-5.3
  int scale_min_denominator{0};                     // Optional (>0; >= scale_max_denominator when both >0)
  int scale_max_denominator{0};                     // Optional (>0)
  bool uses_interop_catalogue{false};               // §16a-5.3
  HpSymbolSource symbol_source{HpSymbolSource::IhoS4}; // §16a-5.1
  bool ncwg_coordinated{true};                      // §16a-5.1 for NewSymbology
  bool combination_tested{true};                    // §16a-5.1 for NewSymbology
  bool has_text_conflict{false};                    // §16a-8
  bool has_alerts{false};                           // §16a-10
  bool alerts_iho_coordinated{true};                // §16a-10
};

// §16a-7.2 Cross-product shared feature colour token mapping
struct HpSharedColourToken {
  std::string product_id;      // Must resolve to a registered product_id
  std::string feature_concept; // Required non-empty (e.g. "DepthArea", "LandArea")
  std::string colour_token;    // Required non-empty (e.g. "DEPVS", "LANDA")
};

// §16a-5.2 Significant feature (Display Base equivalent) protection status
struct HpSignificantFeature {
  std::string product_id;   // Must resolve to a registered product_id
  std::string feature_name; // Required non-empty
  bool enabled{true};       // Must be true during RouteMonitoring
  bool obscured{false};     // Must be false during RouteMonitoring
};

struct HpHarmonisedProfile {
  std::string profile_name;
  HpSystemClass system_class{HpSystemClass::Ecdis};
  HpOperationMode operation_mode{HpOperationMode::RouteMonitoring};
  HpLayerSetModel layer_set_model{HpLayerSetModel::Fixed};
  HpDisplaySpec display;
  std::vector<HpProductEntry> products;
  std::vector<HpSharedColourToken> shared_colour_tokens;
  std::vector<HpSignificantFeature> significant_features;
  std::vector<std::string> pick_report_product_order; // §16a-9 descending priority order
};

struct HpValidationIssue {
  HpIssueSeverity severity{HpIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct HarmonisedPortrayalReport {
  HpVerdict verdict{HpVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  HpSystemClass system_class{HpSystemClass::Ecdis};
  HpOperationMode operation_mode{HpOperationMode::RouteMonitoring};
  HpLayerSetModel layer_set_model{HpLayerSetModel::Fixed};
  int product_count{0};
  int visible_product_count{0};
  int shared_token_count{0};
  int significant_feature_count{0};
  int pick_order_count{0};
  std::vector<HpValidationIssue> issues;
};

const char* hp_verdict_name(HpVerdict v);
const char* hp_system_class_name(HpSystemClass c);
const char* hp_operation_mode_name(HpOperationMode m);
const char* hp_layer_set_model_name(HpLayerSetModel m);
const char* hp_symbol_source_name(HpSymbolSource s);

HarmonisedPortrayalReport validate_harmonised_portrayal(const HpHarmonisedProfile& profile);
bool parse_harmonised_portrayal_ini(std::string_view text, HpHarmonisedProfile& out, std::string& error);
bool load_harmonised_portrayal_file(const std::string& path, HpHarmonisedProfile& out, std::string& error);
std::string format_harmonised_portrayal_summary(const HarmonisedPortrayalReport& report);

} // namespace s100
