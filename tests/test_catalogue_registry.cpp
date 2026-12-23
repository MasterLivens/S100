#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "s100/catalogue_registry.hpp"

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

void write_text(const fs::path& p, const std::string& txt) {
  fs::create_directories(p.parent_path());
  std::ofstream ofs(p, std::ios::binary);
  ofs.write(txt.data(), static_cast<std::streamsize>(txt.size()));
}

}  // namespace

int main() {
  // 1) Version & DatasetProductSpec parsing.
  {
    std::string err;
    const auto v1 = s100::parse_catalogue_version("2.0.0", &err);
    check(v1.has_value() && v1->edition == 2 && v1->revision == 0 &&
              v1->clarification == 0 && v1->has_clarification,
          "parse 2.0.0");
    const auto v2 = s100::parse_catalogue_version("1.4", &err);
    check(v2.has_value() && v2->edition == 1 && v2->revision == 4 &&
              v2->clarification == 0 && !v2->has_clarification &&
              v2->to_string() == "1.4",
          "parse 1.4 without clarification");
    check(!s100::parse_catalogue_version("2", &err).has_value(), "reject 1-part version");
    check(!s100::parse_catalogue_version("2.-1.0", &err).has_value(), "reject negative version");
    check(!s100::parse_catalogue_version("2.0.0.1", &err).has_value(), "reject 4-part version");

    const auto sp1 = s100::parse_dataset_product_spec("int.iho.s-101.2.0.1", &err);
    check(sp1.has_value() && sp1->product_id == "S-101" &&
              sp1->version.to_string() == "2.0.1",
          "parse case-insensitive INT.IHO.S-101.2.0.1");
    check(!s100::parse_dataset_product_spec("BAD.SPEC", &err).has_value(),
          "reject invalid dataset spec");
  }

  // 2) Read-only scan of the real repository catalogues/ tree.
  {
    s100::CatalogueRegistry reg;
    std::vector<s100::CatalogueScanDiagnostic> diags;
    check(reg.scan_directory(src_root() / "catalogues", &diags),
          "scan real catalogues/ directory");
    check(reg.entries().size() >= 9,
          "scanned at least 9 FC/PC entries from catalogues/ (got " +
              std::to_string(reg.entries().size()) + ")");

    // S-101 2.0.0, S-102 3.0.0, S-111 2.0.0, S-124 2.0.0 -> Compatible
    for (const char* ok_spec : {"INT.IHO.S-101.2.0.0", "INT.IHO.S-102.3.0.0",
                                "INT.IHO.S-111.2.0.0", "INT.IHO.S-124.2.0.0"}) {
      const auto sp = s100::parse_dataset_product_spec(ok_spec);
      check(sp.has_value(), std::string("parse ") + ok_spec);
      const auto res = reg.evaluate_compatibility(*sp);
      check(res.code == s100::CatalogueCompatibilityCode::Compatible,
            std::string(ok_spec) + " compatible (reason: " + res.reason + ")");
    }

    // Cross-clarification: S-101 2.0.1 -> Compatible with 2.0.0 + cross_clarification flags
    {
      const auto sp = s100::parse_dataset_product_spec("INT.IHO.S-101.2.0.1");
      const auto res = reg.evaluate_compatibility(*sp);
      check(res.code == s100::CatalogueCompatibilityCode::Compatible &&
                res.cross_clarification_fc && res.cross_clarification_pc,
            "S-101 2.0.1 cross-clarification compatible with 2.0.0");
    }

    // S-104 2.0.0 lacks PC in real catalogues/ -> natural SSE 131
    {
      const auto sp = s100::parse_dataset_product_spec("INT.IHO.S-104.2.0.0");
      const auto res = reg.evaluate_compatibility(*sp);
      check(res.code == s100::CatalogueCompatibilityCode::Sse131MissingCatalogue &&
                res.missing_pc && !res.missing_fc,
            "S-104 2.0.0 triggers SSE 131 (missing PC)");
    }

    // S-101 1.4.0 -> SSE 133 (incompatible edition.revision)
    {
      const auto sp = s100::parse_dataset_product_spec("INT.IHO.S-101.1.4.0");
      const auto res = reg.evaluate_compatibility(*sp);
      check(res.code == s100::CatalogueCompatibilityCode::Sse133IncompatibleVersion &&
                res.incompatible_fc && res.incompatible_pc,
            "S-101 1.4.0 triggers SSE 133");
    }

    // Pairing summary & deterministic text
    const auto pairings = reg.pairing_summary();
    check(!pairings.empty(), "pairing_summary non-empty");
    std::vector<s100::DatasetCompatibilityResult> checks;
    checks.push_back(reg.evaluate_compatibility(*s100::parse_dataset_product_spec("INT.IHO.S-101.2.0.1")));
    checks.push_back(reg.evaluate_compatibility(*s100::parse_dataset_product_spec("INT.IHO.S-104.2.0.0")));
    checks.push_back(reg.evaluate_compatibility(*s100::parse_dataset_product_spec("INT.IHO.S-101.1.4.0")));
    const std::string t1 = s100::format_catalogue_registry_text(reg, checks);
    const std::string t2 = s100::format_catalogue_registry_text(reg, checks);
    check(t1 == t2, "format_catalogue_registry_text is deterministic");
    check(t1.find("SSE 131") != std::string::npos, "report includes SSE 131");
    check(t1.find("SSE 133") != std::string::npos, "report includes SSE 133");
    check(t1.find("UNPAIRED (missing PC)") != std::string::npos, "report shows S-104 UNPAIRED");
  }

  // 3) Synthetic multi-version tree: highest Clarification preference, missing FC (SSE 131),
  //    PC-only mismatch (SSE 133), UTF-8 BOM + multiline comments + non-catalogue XML skipped.
  {
    const fs::path tmp = fs::temp_directory_path() / "s100_catalogue_registry_unit_test";
    std::error_code ec;
    fs::remove_all(tmp, ec);
    write_text(tmp / "fc_200.xml",
               "\xEF\xBB\xBF<?xml version=\"1.0\"?>\n"
               "<?xml-model href=\"test.sch\"?>\n"
               "<S100FC:S100_FC_FeatureCatalogue xmlns:S100FC=\"urn:fc\">\n"
               "  <S100FC:productId>S-101</S100FC:productId>\n"
               "  <S100FC:versionNumber>2.0.0</S100FC:versionNumber>\n"
               "</S100FC:S100_FC_FeatureCatalogue>\n");
    write_text(tmp / "fc_202.xml",
               "<S100_FC_FeatureCatalogue>\n"
               "  <productId>S-101</productId>\n"
               "  <versionNumber>2.0.2</versionNumber>\n"
               "</S100_FC_FeatureCatalogue>\n");
    write_text(tmp / "pc_200.xml",
               "<?xml version=\"1.0\"?>\n"
               "<!-- multi\n line\n comment -->\n"
               "<pc:portrayalCatalog\n  productId=\"S-101\"\n  version=\"2.0.0\">\n"
               "</pc:portrayalCatalog>\n");
    write_text(tmp / "pc_202.xml",
               "<portrayalCatalogue productId=\"S-101\" version=\"2.0.2\"/>\n");
    write_text(tmp / "s105_pc_only.xml",
               "<portrayalCatalog productId=\"S-105\" version=\"1.0.0\"/>\n");
    write_text(tmp / "s106_fc.xml",
               "<S100_FC_FeatureCatalogue><productId>S-106</productId>"
               "<versionNumber>2.0.0</versionNumber></S100_FC_FeatureCatalogue>\n");
    write_text(tmp / "s106_pc_old.xml",
               "<portrayalCatalog productId=\"S-106\" version=\"1.0.0\"/>\n");
    write_text(tmp / "alert_ignore.xml",
               "<ac:alertCatalog version=\"1.2\"/>\n");

    s100::CatalogueRegistry reg;
    check(reg.scan_directory(tmp), "scan synthetic multi-version tree");

    // Highest Clarification 2.0.2 preferred over 2.0.0
    {
      const auto sp = s100::parse_dataset_product_spec("INT.IHO.S-101.2.0.1");
      const auto res = reg.evaluate_compatibility(*sp);
      check(res.code == s100::CatalogueCompatibilityCode::Compatible &&
                res.matched_fc && res.matched_fc->version.to_string() == "2.0.2" &&
                res.matched_pc && res.matched_pc->version.to_string() == "2.0.2",
            "highest Clarification 2.0.2 preferred for both FC and PC");
    }
    // Missing FC only -> SSE 131
    {
      const auto sp = s100::parse_dataset_product_spec("INT.IHO.S-105.1.0.0");
      const auto res = reg.evaluate_compatibility(*sp);
      check(res.code == s100::CatalogueCompatibilityCode::Sse131MissingCatalogue &&
                res.missing_fc && !res.missing_pc,
            "missing FC triggers SSE 131");
    }
    // PC-only version mismatch -> SSE 133
    {
      const auto sp = s100::parse_dataset_product_spec("INT.IHO.S-106.2.0.0");
      const auto res = reg.evaluate_compatibility(*sp);
      check(res.code == s100::CatalogueCompatibilityCode::Sse133IncompatibleVersion &&
                !res.incompatible_fc && res.incompatible_pc,
            "PC-only version mismatch triggers SSE 133");
    }
    // Non-existent dir returns false
    check(!reg.scan_directory(tmp / "no_such_dir"), "non-existent root returns false");

    fs::remove_all(tmp, ec);
  }

  if (g_failures > 0) {
    std::cerr << "s100_catalogue_registry: " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "s100_catalogue_registry: ALL CHECKS PASSED\n";
  return 0;
}
