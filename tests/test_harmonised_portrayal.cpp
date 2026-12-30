#include "s100/harmonised_portrayal.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

#define CHECK(cond)                                                           \
  do {                                                                        \
    if (!(cond)) {                                                            \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, \
                   #cond);                                                    \
      std::exit(1);                                                           \
    }                                                                         \
  } while (0)

namespace {

bool has_issue(const s100::HarmonisedPortrayalReport& r, const std::string& code,
               s100::HpIssueSeverity sev) {
  for (const auto& i : r.issues) {
    if (i.code == code && i.severity == sev) return true;
  }
  return false;
}

s100::HpHarmonisedProfile make_valid() {
  s100::HpHarmonisedProfile prof;
  prof.profile_name = "ECDIS Route Monitoring Multi-Product";
  prof.system_class = s100::HpSystemClass::Ecdis;
  prof.operation_mode = s100::HpOperationMode::RouteMonitoring;
  prof.layer_set_model = s100::HpLayerSetModel::Fixed;
  prof.display.width_mm = 300.0;
  prof.display.height_mm = 280.0;
  prof.display.r_steps = 256;
  prof.display.g_steps = 256;
  prof.display.b_steps = 256;
  prof.display.blacker_than_black_supported = true;
  prof.display.colour_discrimination_verified = true;

  s100::HpProductEntry s101;
  s101.product_id = "S-101";
  s101.visible = true;
  s101.screen_layer_priority = 100;
  s101.uses_scale_min_max = true;
  s101.scale_min_denominator = 50000;
  s101.scale_max_denominator = 5000;
  s101.symbol_source = s100::HpSymbolSource::IhoS4;

  s100::HpProductEntry s102;
  s102.product_id = "S-102";
  s102.visible = true;
  s102.screen_layer_priority = 80;
  s102.uses_interop_catalogue = true;
  s102.symbol_source = s100::HpSymbolSource::ImoSn243;

  prof.products = {s101, s102};
  prof.shared_colour_tokens = {
      {"S-101", "DepthArea", "DEPVS"},
      {"S-102", "DepthArea", "DEPVS"},
  };
  prof.significant_features = {
      {"S-101", "SafetyContour", true, false},
  };
  prof.pick_report_product_order = {"S-101", "S-102"};
  return prof;
}

} // namespace

int main() {
  CHECK(std::string(s100::hp_verdict_name(s100::HpVerdict::Valid)) == "Valid");
  CHECK(std::string(s100::hp_system_class_name(s100::HpSystemClass::Ecdis)) == "ECDIS");
  CHECK(std::string(s100::hp_operation_mode_name(s100::HpOperationMode::RouteMonitoring)) == "RouteMonitoring");
  CHECK(std::string(s100::hp_layer_set_model_name(s100::HpLayerSetModel::Flexible)) == "Flexible");
  CHECK(std::string(s100::hp_symbol_source_name(s100::HpSymbolSource::NewSymbology)) == "NewSymbology");

  // Valid baseline
  {
    const auto rep = s100::validate_harmonised_portrayal(make_valid());
    CHECK(rep.verdict == s100::HpVerdict::Valid);
    CHECK(rep.invalid_count == 0 && rep.warning_count == 0);
    CHECK(rep.product_count == 2 && rep.visible_product_count == 2);
  }

  // Invalid rules 1, 2, 3, 4, 5, 6
  {
    auto p = make_valid();
    p.products[0].conforms_s98_colours = false;
    p.products[0].supports_night = false;
    p.products[0].scale_min_denominator = 1000;
    p.products[0].scale_max_denominator = 5000;
    p.products[0].has_text_conflict = true;
    p.shared_colour_tokens.push_back({"S-999", "LandArea", "LANDA"});
    p.significant_features[0].obscured = true;
    const auto rep = s100::validate_harmonised_portrayal(p);
    CHECK(rep.verdict == s100::HpVerdict::Invalid);
    CHECK(has_issue(rep, "InvalidProductRef", s100::HpIssueSeverity::Invalid));
    CHECK(has_issue(rep, "S98ColourNonConformance", s100::HpIssueSeverity::Invalid));
    CHECK(has_issue(rep, "MissingAmbientColourMode", s100::HpIssueSeverity::Invalid));
    CHECK(has_issue(rep, "SignificantFeatureCompromised", s100::HpIssueSeverity::Invalid));
    CHECK(has_issue(rep, "InvalidScaleMinMax", s100::HpIssueSeverity::Invalid));
    CHECK(has_issue(rep, "TextTerminologyConflict", s100::HpIssueSeverity::Invalid));
  }

  // Invalid rules 7 (pick report), 8 (display area), 9 (RGB steps), 10 (night black level)
  {
    auto p = make_valid();
    p.pick_report_product_order = {"S-102", "S-101", "S-999", "S-101"};
    p.products.push_back(s100::HpProductEntry{"S-104", true, 60});
    p.display.width_mm = 250.0;
    p.display.g_steps = 128;
    p.display.blacker_than_black_supported = false;
    const auto rep = s100::validate_harmonised_portrayal(p);
    CHECK(rep.verdict == s100::HpVerdict::Invalid);
    CHECK(has_issue(rep, "PickReportInvalidOrder", s100::HpIssueSeverity::Invalid));
    CHECK(has_issue(rep, "PickReportMissingProduct", s100::HpIssueSeverity::Invalid));
    CHECK(has_issue(rep, "PickReportPriorityMismatch", s100::HpIssueSeverity::Invalid));
    CHECK(has_issue(rep, "DisplayAreaTooSmall", s100::HpIssueSeverity::Invalid));
    CHECK(has_issue(rep, "InsufficientRgbLuminanceSteps", s100::HpIssueSeverity::Invalid));
    CHECK(has_issue(rep, "MissingNightBlackLevelControl", s100::HpIssueSeverity::Invalid));
  }

  // All 6 frozen Warnings (verdict == Warning, 0 Invalid)
  {
    auto p = make_valid();
    p.system_class = s100::HpSystemClass::BridgeNonImo;
    p.products[0].conforms_s98_colours = false;                 // BridgeNonImoS98Departure
    p.shared_colour_tokens[1].colour_token = "DEPMD";           // ConflictingSharedColourToken
    p.products[0].uses_red_night_symbols = true;
    p.products[0].red_symbols_have_distinguishing_shape = false; // NightRedSymbolAmbiguity
    p.products[1].uses_interop_catalogue = false;                // MissingDeclutterStrategy
    p.products[0].symbol_source = s100::HpSymbolSource::NewSymbology;
    p.products[0].ncwg_coordinated = false;                      // UncoordinatedNewSymbology
    p.products[1].has_alerts = true;
    p.products[1].alerts_iho_coordinated = false;                // UncoordinatedAlertSpec
    const auto rep = s100::validate_harmonised_portrayal(p);
    CHECK(rep.verdict == s100::HpVerdict::Warning);
    CHECK(rep.invalid_count == 0);
    CHECK(rep.warning_count == 6);
    CHECK(has_issue(rep, "BridgeNonImoS98Departure", s100::HpIssueSeverity::Warning));
    CHECK(has_issue(rep, "ConflictingSharedColourToken", s100::HpIssueSeverity::Warning));
    CHECK(has_issue(rep, "NightRedSymbolAmbiguity", s100::HpIssueSeverity::Warning));
    CHECK(has_issue(rep, "MissingDeclutterStrategy", s100::HpIssueSeverity::Warning));
    CHECK(has_issue(rep, "UncoordinatedNewSymbology", s100::HpIssueSeverity::Warning));
    CHECK(has_issue(rep, "UncoordinatedAlertSpec", s100::HpIssueSeverity::Warning));
  }

  // INI parser + deterministic summary + negative cases
  {
    const std::string ini =
        "\xEF\xBB\xBF# S-100 Part 16a sample\n"
        "[profile]\n"
        "profile_name=ECDIS Multi-Product\n"
        "system_class=ECDIS\n"
        "operation_mode=RouteMonitoring\n"
        "layer_set_model=Fixed\n"
        "width_mm=280.0\n"
        "height_mm=280.0\n"
        "r_steps=256\n"
        "g_steps=256\n"
        "b_steps=256\n"
        "blacker_than_black_supported=true\n"
        "colour_discrimination_verified=true\n"
        "pick_report_order=S-101,S-102\n"
        "[product]\n"
        "product_id=S-101\n"
        "visible=true\n"
        "screen_layer_priority=100\n"
        "uses_scale_min_max=true\n"
        "scale_min_denominator=50000\n"
        "scale_max_denominator=5000\n"
        "symbol_source=IHO_S4\n"
        "[product]\n"
        "product_id=S-102\n"
        "visible=true\n"
        "screen_layer_priority=80\n"
        "uses_interop_catalogue=true\n"
        "symbol_source=IMO_SN243\n"
        "[shared_token]\n"
        "product_id=S-101\n"
        "feature_concept=DepthArea\n"
        "colour_token=DEPVS\n"
        "[shared_token]\n"
        "product_id=S-102\n"
        "feature_concept=DepthArea\n"
        "colour_token=DEPVS\n"
        "[significant_feature]\n"
        "product_id=S-101\n"
        "feature_name=SafetyContour\n"
        "enabled=true\n"
        "obscured=false\n";
    s100::HpHarmonisedProfile parsed;
    std::string err;
    CHECK(s100::parse_harmonised_portrayal_ini(ini, parsed, err));
    const auto rep = s100::validate_harmonised_portrayal(parsed);
    CHECK(rep.verdict == s100::HpVerdict::Valid);
    const std::string t1 = s100::format_harmonised_portrayal_summary(rep);
    const std::string t2 = s100::format_harmonised_portrayal_summary(rep);
    CHECK(t1 == t2);
    CHECK(t1.find("verdict=Valid") != std::string::npos);

    s100::HpHarmonisedProfile bad;
    CHECK(!s100::parse_harmonised_portrayal_ini("[bogus]\na=b\n", bad, err));
    CHECK(!err.empty());
    CHECK(!s100::parse_harmonised_portrayal_ini("[profile]\nsystem_class=ecdis\n", bad, err));
    CHECK(!s100::load_harmonised_portrayal_file("/nonexistent/hp.ini", bad, err));
  }

  std::printf("s100_harmonised_portrayal: ALL CHECKS PASSED\n");
  return 0;
}
