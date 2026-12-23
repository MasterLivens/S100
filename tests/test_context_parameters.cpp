#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "s100/context_parameters.hpp"

namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void check(bool cond, const std::string& msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << "\n";
    ++g_failures;
  }
}

fs::path src_root() {
#ifdef S100_SOURCE_DIR
  return fs::path(S100_SOURCE_DIR);
#else
  return fs::current_path();
#endif
}

}  // namespace

int main() {
  // 1) Read-only scan of real repository catalogues/
  s100::ContextParameterStore store;
  std::string scan_err;
  check(store.scan_directory(src_root() / "catalogues", &scan_err),
        "scan real catalogues/ directory: " + scan_err);
  check(store.products().size() == 4,
        "loaded 4 PC products (S-101, S-102, S-111, S-124), got " +
            std::to_string(store.products().size()));

  check(store.effective_parameters("S-101").size() == 12,
        "S-101 has 12 context parameters (got " +
            std::to_string(store.effective_parameters("S-101").size()) + ")");
  check(store.effective_parameters("S-102").size() == 4,
        "S-102 has 4 context parameters");
  check(store.effective_parameters("S-111").empty(),
        "S-111 PC 2.0.0 has 0 context parameters");
  check(store.effective_parameters("S-124").size() == 1,
        "S-124 has 1 context parameter");

  // Exposure classification
  check(s100::classify_context_param_exposure("SafetyContour") ==
            s100::ContextParamExposure::EcdisBound,
        "SafetyContour is ECDIS-BOUND");
  check(s100::classify_context_param_exposure("NationalLanguage") ==
            s100::ContextParamExposure::MarinerExposed,
        "NationalLanguage is MARINER-EXPOSED");
  check(s100::classify_context_param_exposure("PreferredLanguage") ==
            s100::ContextParamExposure::MarinerExposed,
        "PreferredLanguage is MARINER-EXPOSED");
  check(s100::classify_context_param_exposure("CustomIceLayer") ==
            s100::ContextParamExposure::MarinerExposed,
        "unknown CustomIceLayer defaults to MARINER-EXPOSED");

  // 2) enable evaluation: FourShades false -> ShallowContour/DeepContour DISABLED, true -> ENABLED
  check(!store.is_enabled("S-101", "ShallowContour"),
        "S-101 ShallowContour disabled when FourShades=false");
  check(!store.is_enabled("S-101", "DeepContour"),
        "S-101 DeepContour disabled when FourShades=false");
  s100::ContextParamValidationError verr;
  check(store.set_value("S-101", "FourShades", "true", &verr),
        "set S-101 FourShades=true");
  check(store.is_enabled("S-101", "ShallowContour"),
        "S-101 ShallowContour enabled when FourShades=true");
  check(store.is_enabled("S-101", "DeepContour"),
        "S-101 DeepContour enabled when FourShades=true");

  // 3) <validate><regex> on S-101 NationalLanguage & S-124 PreferredLanguage
  check(store.set_value("S-101", "NationalLanguage", "zho", &verr),
        "S-101 NationalLanguage accepts zho");
  check(!store.set_value("S-101", "NationalLanguage", "EN", &verr) &&
            verr.code == "regex_failed" &&
            verr.message == "Must be three lower-case characters",
        "S-101 NationalLanguage rejects EN with PC errorMessage (got: " + verr.message + ")");
  check(!store.set_value("S-101", "NationalLanguage", "eng1", &verr) &&
            verr.code == "regex_failed",
        "S-101 NationalLanguage rejects eng1");
  check(store.set_value("S-124", "PreferredLanguage", "eng, zho", &verr),
        "S-124 PreferredLanguage accepts 'eng, zho'");
  check(!store.set_value("S-124", "PreferredLanguage", "123", &verr) &&
            verr.code == "regex_failed",
        "S-124 PreferredLanguage rejects '123'");

  // 4) <validate><xpath> forward & reverse cross-parameter checks
  check(!store.set_value("S-101", "ShallowContour", "40", &verr) &&
            verr.code == "xpath_failed" &&
            verr.message == "Must be <= safety contour value",
        "ShallowContour=40 (>30) rejected with XML-unescaped message (got: " + verr.message + ")");
  check(!store.set_value("S-101", "DeepContour", "10", &verr) &&
            verr.code == "xpath_failed" &&
            verr.message == "Must be >= safety contour value",
        "DeepContour=10 (<30) rejected with PC message (got: " + verr.message + ")");
  check(store.set_value("S-101", "ShallowContour", "20", &verr),
        "ShallowContour=20 accepted");
  check(!store.set_value("S-101", "SafetyContour", "10", &verr) &&
            verr.code == "xpath_failed" &&
            verr.message == "Must be <= safety contour value",
        "lowering SafetyContour to 10 (< ShallowContour 20) rejected and preserves old value");
  check(store.export_effective_values("S-101").at("SafetyContour") == "30",
        "SafetyContour remained 30 after rejected reverse-violation update");
  check(store.validate_all().empty(), "validate_all reports 0 errors on consistent store");

  // 5) Synthetic future PC update with unknown parameter CustomIceLayer
  {
    const fs::path tmp_xml = fs::temp_directory_path() / "s100_future_pc_test.xml";
    {
      std::ofstream ofs(tmp_xml, std::ios::binary);
      ofs << "\xEF\xBB\xBF<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
          << "<pc:portrayalCatalog xmlns:pc=\"http://www.iho.int/S100PortrayalCatalog/5.2\" "
          << "productId=\"S-411\" version=\"1.0.0\">\n"
          << "  <context>\n"
          << "    <parameter id=\"CustomIceLayer\">\n"
          << "      <description><name>Custom ice layer</name>"
          << "<description>Future PC param</description><language>eng</language></description>\n"
          << "      <type>Boolean</type>\n"
          << "      <default>false</default>\n"
          << "    </parameter>\n"
          << "  </context>\n"
          << "</pc:portrayalCatalog>\n";
    }
    std::string lerr;
    check(store.load_pc_xml_file(tmp_xml, &lerr), "load synthetic future PC XML: " + lerr);
    const auto s411 = store.effective_parameters("S-411");
    check(s411.size() == 1 &&
              s411.front().definition.exposure == s100::ContextParamExposure::MarinerExposed,
          "CustomIceLayer automatically classified as MARINER-EXPOSED");
    check(store.set_value("S-411", "CustomIceLayer", "1", &verr),
          "override CustomIceLayer=1 normalized to true");
    const auto ovr = store.export_overrides("S-411");
    check(ovr.size() == 1 && ovr.at("CustomIceLayer") == "true",
          "export_overrides contains CustomIceLayer=true");
    check(store.reset_value("S-411", "CustomIceLayer"), "reset_value CustomIceLayer");
    check(store.export_overrides("S-411").empty(), "overrides empty after reset_value");
    check(store.set_value("S-411", "CustomIceLayer", "true", &verr), "re-set CustomIceLayer");
    check(store.reset_product("S-411"), "reset_product S-411");
    check(store.export_overrides("S-411").empty(), "overrides empty after reset_product");
    std::error_code ec;
    fs::remove(tmp_xml, ec);
  }

  // 6) Deterministic text report
  const std::string t1 = s100::format_context_parameters_text(store);
  const std::string t2 = s100::format_context_parameters_text(store);
  check(t1 == t2, "format_context_parameters_text is deterministic");
  check(t1.find("Validation: OK") != std::string::npos, "report includes Validation: OK");
  check(t1.find("MARINER-EXPOSED") != std::string::npos, "report includes MARINER-EXPOSED");
  check(t1.find("(0 parameters)") != std::string::npos, "report lists S-111 (0 parameters)");
  check(t1.find("[override]") != std::string::npos, "report marks overridden params");

  if (g_failures > 0) {
    std::cerr << "s100_context_parameters: " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "s100_context_parameters: ALL CHECKS PASSED\n";
  return 0;
}
