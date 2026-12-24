#include "s100/language_packs.hpp"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::cerr << "CHECK failed at " << __FILE__ << ":" << __LINE__ << ": " \
                << #cond << "\n";                                            \
      std::exit(1);                                                          \
    }                                                                        \
  } while (0)

int main() {
  // 1) ISO 639-2/T validation.
  CHECK(s100::is_valid_iso639_2t("eng"));
  CHECK(s100::is_valid_iso639_2t("ZHO"));
  CHECK(s100::is_valid_iso639_2t("fra"));
  CHECK(!s100::is_valid_iso639_2t("en"));
  CHECK(!s100::is_valid_iso639_2t("engl"));
  CHECK(!s100::is_valid_iso639_2t("z1o"));
  CHECK(!s100::is_valid_iso639_2t("zh-"));

  // 2) Full clean Pass (100% coverage, omitted status defaults to Translated, ResourceIdentification matches).
  {
    s100::LanguagePacksSpec sp;
    sp.requested_language = "ZHO";
    sp.fallback_language = "eng";
    sp.resources.push_back({"S101_FC_2.0", "eng", {
        {"/fc/version", "2.0.0"},
        {"/fc/DepthArea/name", "Depth Area"},
    }});
    s100::LpTranslationPackage pkg;
    pkg.package_id = "LP_ZHO_1";
    pkg.language = "zho";
    pkg.issue_date = "2026-12-24";
    s100::LpSourceFile sf;
    sf.resource_id = "S101_FC_2.0";
    sf.identifications.push_back({"/fc/version", "2.0.0"});
    sf.items.push_back({"/fc/version", "2.0.0", s100::LpItemStatus::Translated, false, "2.0.0"});
    sf.items.push_back({"/fc/DepthArea/name", "Depth Area", s100::LpItemStatus::Translated, true, "Shui Shen Qu"});
    pkg.source_files.push_back(sf);
    sp.packages.push_back(pkg);

    const auto rep = s100::evaluate_language_packs(sp);
    CHECK(rep.requested_language == "zho");
    CHECK(rep.verdict == s100::LpVerdict::Pass);
    CHECK(rep.applied_count == 2);
    CHECK(std::fabs(rep.coverage_pct - 100.0) < 1e-6);
    CHECK(rep.resolved_nodes.size() == 2);
    // Sorted by (resource_id, path): /fc/DepthArea/name before /fc/version
    CHECK(rep.resolved_nodes[0].path == "/fc/DepthArea/name");
    CHECK(rep.resolved_nodes[0].final_text == "Shui Shen Qu");
    CHECK(rep.resolved_nodes[0].disposition == s100::LpItemDisposition::Applied);
  }

  // 3) ResourceIdentification mismatch rejects whole SourceFile and falls back to source.
  {
    s100::LanguagePacksSpec sp;
    sp.requested_language = "fra";
    sp.resources.push_back({"S101_FC_2.0", "eng", {
        {"/fc/version", "2.0.0"},
        {"/fc/DepthArea/name", "Depth Area"},
    }});
    s100::LpTranslationPackage pkg;
    pkg.package_id = "LP_FRA_OLD";
    pkg.language = "fra";
    pkg.issue_date = "2026-12-01";
    s100::LpSourceFile sf;
    sf.resource_id = "S101_FC_2.0";
    sf.identifications.push_back({"/fc/version", "1.0.0"});  // Mismatch!
    sf.items.push_back({"/fc/DepthArea/name", "Depth Area", s100::LpItemStatus::Translated, true, "Zone de profondeur"});
    pkg.source_files.push_back(sf);
    sp.packages.push_back(pkg);

    const auto rep = s100::evaluate_language_packs(sp);
    CHECK(rep.verdict == s100::LpVerdict::ConflictDetected);
    CHECK(rep.resource_mismatch_count == 1);
    CHECK(rep.applied_count == 0);
    CHECK(rep.fallback_count == 2);
    CHECK(rep.resolved_nodes[0].final_text == "Depth Area");
    CHECK(rep.audit_entries.size() == 1);
    CHECK(rep.audit_entries[0].disposition == s100::LpItemDisposition::ResourceMismatch);
  }

  // 4) Duplicate (resource_id, language) in same Exchange Set -> DuplicatePackRejected conflict.
  {
    s100::LanguagePacksSpec sp;
    sp.requested_language = "zho";
    sp.resources.push_back({"S101_PC_2.0", "eng", {{"/pc/title", "Portrayal"}}});
    s100::LpTranslationPackage p1{"PKG_A", "zho", "2026-12-20", "", {}, {{"S101_PC_2.0", {}, {{"/pc/title", "", s100::LpItemStatus::Translated, true, "A"}}}}};
    s100::LpTranslationPackage p2{"PKG_B", "ZHO", "2026-12-24", "", {}, {{"S101_PC_2.0", {}, {{"/pc/title", "", s100::LpItemStatus::Translated, true, "B"}}}}};
    sp.packages = {p1, p2};

    const auto rep = s100::evaluate_language_packs(sp);
    CHECK(rep.verdict == s100::LpVerdict::ConflictDetected);
    CHECK(rep.duplicate_pack_conflicts == 1);
    CHECK(rep.applied_count == 0);
    CHECK(rep.resolved_nodes[0].final_text == "Portrayal");
    CHECK(rep.audit_entries.size() == 2);
    CHECK(rep.audit_entries[0].disposition == s100::LpItemDisposition::DuplicatePackRejected);
  }

  // 5) Lifecycle statuses (New/Modified/Deleted), drift, empty translation, PathNotFound, AmbiguousPath.
  {
    s100::LanguagePacksSpec sp;
    sp.requested_language = "deu";
    sp.resources.push_back({"RES1", "eng", {
        {"/n/ok", "Good"},
        {"/n/new", "Brand New"},
        {"/n/mod", "Changed"},
        {"/n/del", "Removed"},
        {"/n/drift", "Updated English"},
        {"/n/empty", "Keep Me"},
        {"/n/dup", "Dup1"},
        {"/n/dup", "Dup2"},
    }});
    s100::LpTranslationPackage pkg;
    pkg.package_id = "LP_DEU";
    pkg.language = "deu";
    pkg.issue_date = "2026-12-24";
    s100::LpSourceFile sf;
    sf.resource_id = "RES1";
    sf.items = {
        {"/n/ok", "Good", s100::LpItemStatus::Translated, true, "Gut"},
        {"/n/new", "Brand New", s100::LpItemStatus::New, true, "Neu"},
        {"/n/mod", "Changed", s100::LpItemStatus::Modified, true, "Geaendert"},
        {"/n/del", "Removed", s100::LpItemStatus::Deleted, true, "Entfernt"},
        {"/n/drift", "Old English", s100::LpItemStatus::Translated, true, "Alt"},
        {"/n/empty", "Keep Me", s100::LpItemStatus::Translated, true, "   "},
        {"/n/missing", "", s100::LpItemStatus::Translated, true, "N/A"},
        {"/n/dup", "", s100::LpItemStatus::Translated, true, "Ambig"},
    };
    pkg.source_files.push_back(sf);
    sp.packages.push_back(pkg);

    const auto rep = s100::evaluate_language_packs(sp);
    CHECK(rep.verdict == s100::LpVerdict::PartialFallback);
    CHECK(rep.applied_count == 1);
    CHECK(rep.skipped_status_count == 3);
    CHECK(rep.drift_count == 1);
    CHECK(rep.unresolved_path_count == 2);  // PathNotFound + AmbiguousPath
    CHECK(rep.audit_entries.size() == 2);
    CHECK(rep.audit_entries[0].disposition == s100::LpItemDisposition::AmbiguousPath);
    CHECK(rep.audit_entries[1].disposition == s100::LpItemDisposition::PathNotFound);
  }

  // 6) Requested == source language -> FallbackToSource.
  {
    s100::LanguagePacksSpec sp;
    sp.requested_language = "eng";
    sp.resources.push_back({"RES_EN", "eng", {{"/a", "Alpha"}}});
    const auto rep = s100::evaluate_language_packs(sp);
    CHECK(rep.verdict == s100::LpVerdict::FallbackToSource);
    CHECK(rep.applied_count == 0);
    CHECK(rep.fallback_count == 1);
    CHECK(rep.resolved_nodes[0].final_text == "Alpha");
  }

  // 7) INI loader (valid + invalid) & deterministic report formatting.
  {
    const std::string ini =
        "\xEF\xBB\xBF"
        "[request]\n"
        "requested_language = fra\n"
        "fallback_language = eng\n"
        "\n"
        "[resource.S101_FC]\n"
        "source_language = eng\n"
        "\n"
        "[node.n1]\n"
        "resource = S101_FC\n"
        "path = /fc/version\n"
        "text = 2.0.0\n"
        "\n"
        "[node.n2]\n"
        "resource = S101_FC\n"
        "path = /fc/DepthArea\n"
        "text = Depth Area\n"
        "\n"
        "[package.LP_FR]\n"
        "language = fra\n"
        "issue_date = 2026-12-24\n"
        "party = SHOM|originator\n"
        "\n"
        "[source_file.sf1]\n"
        "package = LP_FR\n"
        "resource_id = S101_FC\n"
        "\n"
        "[ident.id1]\n"
        "source_file = sf1\n"
        "path = /fc/version\n"
        "expected_value = 2.0.0\n"
        "\n"
        "[item.i1]\n"
        "source_file = sf1\n"
        "path = /fc/DepthArea\n"
        "original = Depth Area\n"
        "status = translated\n"
        "translation = Zone de profondeur\n";

    s100::LanguagePacksSpec sp;
    std::string err;
    CHECK(s100::parse_language_packs_ini(ini, &sp, &err));
    const auto rep = s100::evaluate_language_packs(sp);
    CHECK(rep.verdict == s100::LpVerdict::PartialFallback);
    CHECK(rep.applied_count == 1);

    const std::string t1 = s100::format_language_packs_text(rep);
    const std::string t2 = s100::format_language_packs_text(rep);
    CHECK(t1 == t2);
    CHECK(t1.find("IHO S-100 LANGUAGE PACKS REPORT") != std::string::npos);
    CHECK(t1.find("Zone de profondeur") != std::string::npos);

    const auto tmp = std::filesystem::temp_directory_path() / "s100_lp_test.ini";
    {
      std::ofstream ofs(tmp, std::ios::binary);
      ofs << ini;
    }
    s100::LanguagePacksSpec sp_file;
    CHECK(s100::load_language_packs_spec(tmp, &sp_file, &err));
    std::filesystem::remove(tmp);

    s100::LanguagePacksSpec bad;
    CHECK(!s100::parse_language_packs_ini("[unknown]\na=1\n", &bad, &err));
    CHECK(!s100::parse_language_packs_ini("[request]\nrequested_language=xx\n[resource.R1]\n", &bad, &err));
    CHECK(!s100::parse_language_packs_ini("[request]\nrequested_language=fra\n", &bad, &err));
    CHECK(!s100::parse_language_packs_ini(
        "[request]\nrequested_language=fra\n[resource.R1]\n[node.n1]\nresource=NOPE\npath=/a\ntext=x\n", &bad, &err));
    CHECK(!s100::load_language_packs_spec(
        std::filesystem::temp_directory_path() / "s100_lp_missing_999.ini", &bad, &err));
  }

  std::cout << "s100_language_packs: ALL CHECKS PASSED\n";
  return 0;
}
