#include "s100/language_selection.hpp"

#include <iostream>
#include <string>

namespace {

int g_failures = 0;

void check(bool cond, const char* msg, int line) {
  if (!cond) {
    std::cerr << "FAIL [line " << line << "]: " << msg << "\n";
    ++g_failures;
  }
}

#define CHECK(cond, msg) check((cond), (msg), __LINE__)

}  // namespace

int main() {
  // 1. Language list normalization & CSV parsing
  {
    const auto norm = s100::normalize_language_list({"  SMS ", "smn", "", "sms", "ENG", "  ", "SMN"});
    CHECK(norm.size() == 3 && norm[0] == "sms" && norm[1] == "smn" && norm[2] == "eng",
          "normalize_language_list trims, lowercases, deduplicates preserving order");

    const auto csv = s100::parse_preferred_languages_csv(" ZHO, eng ; zho,  ");
    CHECK(csv.size() == 2 && csv[0] == "zho" && csv[1] == "eng", "parse_preferred_languages_csv");
    CHECK(s100::parse_preferred_languages_csv("").empty(), "empty CSV -> empty list");
  }

  // 2. S-98 §10.2 IslandGroup canonical example (UTF-8 preservation)
  {
    s100::MultilingualFeature island;
    island.id = "ISLAND_01";
    island.product = "S-101";
    island.feature_class = "IslandGroup";
    island.feature_names = {
        {"Turvesaaret", "fin", 1},
        {"Lav\xC5\x8B" "esuolluuh", "smn", 2},
        {"L\xC3\xA2u'\xC5\x8B\xC5\x8B" "su\xC3\xB5llu", "sms", 2},
    };

    s100::LanguageSettings s1{{"sms", "smn"}, false};
    const auto r1 = s100::resolve_feature_name(island, s1);
    CHECK(r1.source == s100::NameMatchSource::PreferredMatch &&
              r1.display_name == "L\xC3\xA2u'\xC5\x8B\xC5\x8B" "su\xC3\xB5llu" &&
              r1.matched_language == "sms" && r1.matched_preference_index == 0 &&
              r1.alternate_count == 2,
          "IslandGroup [sms, smn] -> Skolt Sami");

    s100::LanguageSettings s2{{"smn", "sms"}, false};
    const auto r2 = s100::resolve_feature_name(island, s2);
    CHECK(r2.source == s100::NameMatchSource::PreferredMatch &&
              r2.display_name == "Lav\xC5\x8B" "esuolluuh" &&
              r2.matched_language == "smn" && r2.matched_preference_index == 0,
          "IslandGroup [smn, sms] -> Inari Sami");

    s100::LanguageSettings s3{{}, false};
    const auto r3 = s100::resolve_feature_name(island, s3);
    CHECK(r3.source == s100::NameMatchSource::DefaultUsage1 &&
              r3.display_name == "Turvesaaret" && r3.matched_language == "fin",
          "IslandGroup [] -> default usage 1 Turvesaaret");

    s100::LanguageSettings s4{{"fra"}, true};
    const auto r4 = s100::resolve_feature_name(island, s4);
    CHECK(r4.source == s100::NameMatchSource::DefaultUsage1 &&
              r4.display_name == "Turvesaaret",
          "IslandGroup [fra] -> fallback to usage 1 Turvesaaret (ignores NationalLanguage)");
  }

  // 3. nameUsage == 3 suppression & pick_only_names + FallbackFirstDisplayable
  {
    s100::MultilingualFeature supp;
    supp.id = "HIST_01";
    supp.product = "S-101";
    supp.feature_names = {
        {"Old Chart Name", "eng", 3},
        {"\xE5\x8E\x86\xE5\x8F\xB2\xE5\x90\x8D\xE7\xA7\xB0", "zho", 3},
    };
    const auto rs = s100::resolve_feature_name(supp, {{"zho", "eng"}, false});
    CHECK(rs.source == s100::NameMatchSource::SuppressedOrEmpty &&
              rs.display_name.empty() && rs.pick_only_names.size() == 2,
          "All usage=3 suppressed from chart, preserved in pick_only_names");

    s100::MultilingualFeature alt_only;
    alt_only.id = "ALT_01";
    alt_only.product = "S-101";
    alt_only.feature_names = {
        {"Internal Ref", "eng", 3},
        {"\xE4\xB8\x8A\xE6\xB5\xB7\xE6\xB8\xAF", "zho", 2},
        {"Shanghai Port", "eng", 2},
    };
    const auto ra = s100::resolve_feature_name(alt_only, {{"fra"}, false});
    CHECK(ra.source == s100::NameMatchSource::FallbackFirstDisplayable &&
              ra.display_name == "\xE4\xB8\x8A\xE6\xB5\xB7\xE6\xB8\xAF" &&
              ra.pick_only_names.size() == 1 && ra.pick_only_names[0] == "Internal Ref",
          "No usage=1 falls back to first displayable (usage!=3) while preserving usage=3");
  }

  // 4. information/text matching: PreferredMatch, FallbackEnglish, FallbackFirstNonEmpty
  {
    const std::vector<s100::InformationTextEntry> infos = {
        {"fra", "Zone de dragage active.", "Dragage"},
        {"eng", "Active dredging area.", "Dredging"},
        {"zho", "\xE6\xAD\xA3\xE5\x9C\xA8\xE7\x96\x8F\xE6\xB5\x9A\xE4\xBD\x9C\xE4\xB8\x9A\xE5\x8C\xBA", "\xE7\x96\x8F\xE6\xB5\x9A"},
    };
    const auto i1 = s100::resolve_information_text(infos, {"zho", "eng"});
    CHECK(i1.source == s100::InfoMatchSource::PreferredMatch && i1.language == "zho" &&
              i1.matched_preference_index == 0,
          "info preferred match zho");
    const auto i2 = s100::resolve_information_text(infos, {"deu"});
    CHECK(i2.source == s100::InfoMatchSource::FallbackEnglish && i2.language == "eng",
          "info fallback eng");

    const std::vector<s100::InformationTextEntry> no_eng = {
        {"fin", "Vain suomeksi", ""},
        {"swe", "Endast svenska", ""},
    };
    const auto i3 = s100::resolve_information_text(no_eng, {"deu"});
    CHECK(i3.source == s100::InfoMatchSource::FallbackFirstNonEmpty && i3.language == "fin",
          "info fallback first non-empty");
  }

  // 5. S-57 NationalLanguage domain segregation (ignores PreferredLanguage)
  {
    s100::MultilingualFeature s57;
    s57.id = "S57_01";
    s57.product = "S-57";
    s57.s57_default_name = "Singapore Strait";
    s57.s57_national_name = "\xE6\x96\xB0\xE5\x8A\xA0\xE5\x9D\xA1\xE6\xB5\xB7\xE5\xB3\xA1";

    const auto r_nat = s100::resolve_feature_name(s57, {{"fra"}, true});
    CHECK(r_nat.source == s100::NameMatchSource::S57National &&
              r_nat.display_name == "\xE6\x96\xB0\xE5\x8A\xA0\xE5\x9D\xA1\xE6\xB5\xB7\xE5\xB3\xA1",
          "S-57 NationalLanguage=true -> s57_national_name (ignores PreferredLanguage)");

    const auto r_def = s100::resolve_feature_name(s57, {{"zho"}, false});
    CHECK(r_def.source == s100::NameMatchSource::S57Default &&
              r_def.display_name == "Singapore Strait",
          "S-57 NationalLanguage=false -> s57_default_name (ignores PreferredLanguage)");
  }

  // 6. Full INI scenario parsing & deterministic report formatting
  {
    const std::string ini =
        "# S-98 §10.2 scenario\n"
        "[config]\n"
        "preferred_languages = sms, smn, zho\n"
        "national_language = true\n\n"
        "[feature]\n"
        "id = F_ISLAND\n"
        "product = S-101\n"
        "class = IslandGroup\n"
        "name = fin|1|Turvesaaret\n"
        "name = smn|2|Lav\xC5\x8B" "esuolluuh\n"
        "name = sms|2|L\xC3\xA2u'\xC5\x8B\xC5\x8B" "su\xC3\xB5llu\n"
        "name = eng|3|Legacy Island Ref\n"
        "info = eng|Caution|Rocky islets.\n"
        "info = zho|\xE6\xB3\xA8\xE6\x84\x8F|\xE7\xA4\x81\xE7\x9F\xB3\xE5\xB0\x8F\xE5\xB2\x9B\n\n"
        "[feature]\n"
        "id = F_S57\n"
        "product = S-57\n"
        "class = SeaArea\n"
        "s57_default_name = East Channel\n"
        "s57_national_name = \xE4\xB8\x9C\xE8\x88\xAA\xE9\x81\x93\n";

    s100::LanguageSelectionScenario sc;
    std::string err;
    CHECK(s100::parse_language_spec_text(ini, &sc, &err), "parse valid language ini");
    const auto rep = s100::evaluate_language_selection(sc);
    CHECK(rep.assessments.size() == 2, "2 feature assessments");
    CHECK(rep.preferred_match_count == 1 && rep.s57_national_count == 1 &&
              rep.info_preferred_match_count == 1,
          "report counts match");
    const std::string text = s100::format_language_selection_text(rep);
    CHECK(text.find("PreferredLanguage: sms, smn, zho") != std::string::npos, "text has PreferredLanguage");
    CHECK(text.find("NationalLanguage (S-57 only): ON") != std::string::npos, "text has NationalLanguage");
    CHECK(text.find("L\xC3\xA2u'\xC5\x8B\xC5\x8B" "su\xC3\xB5llu") != std::string::npos, "text preserves UTF-8 Sami");
    CHECK(text.find("PREF_MATCH") != std::string::npos && text.find("S57_NAT") != std::string::npos,
          "text has source tags");
    CHECK(text.find("pick_only=1") != std::string::npos, "text has pick_only count");
  }

  // Invalid INI cases
  {
    s100::LanguageSelectionScenario bad;
    std::string err;
    CHECK(!s100::parse_language_spec_text("", &bad, &err), "empty ini rejected");
    CHECK(!s100::parse_language_spec_text("[unknown]\nk=v\n", &bad, &err), "unknown section rejected");
    CHECK(!s100::parse_language_spec_text("[config]\npreferred_languages = eng\n", &bad, &err),
          "zero features rejected");
    CHECK(!s100::parse_language_spec_text(
              "[feature]\nid=F1\nproduct=S-101\nname=eng|9|BadUsage\n", &bad, &err),
          "invalid name_usage rejected");
    CHECK(!s100::load_language_spec_file("/nonexistent/path/lang.ini", &bad, &err),
          "missing file rejected");
  }

  if (g_failures > 0) {
    std::cerr << "Total failures: " << g_failures << "\n";
    return 1;
  }
  std::cout << "s100_language_selection: ALL CHECKS PASSED\n";
  return 0;
}
