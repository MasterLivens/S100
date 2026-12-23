#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace s100 {

struct LanguageSettings {
  std::vector<std::string> preferred_languages;  // Ordered normalized ISO 639-2/T codes (S-100 only)
  bool national_language{false};                 // Boolean (S-57 ENC only per S-98 §10.2)
};

struct FeatureNameEntry {
  std::string name;      // UTF-8 string
  std::string language;  // ISO 639-2/T lowercase (may be empty)
  int name_usage{1};     // 1 = default display, 2 = alternate display, 3 = not for chart display (pick-only)
};

struct InformationTextEntry {
  std::string language;  // ISO 639-2/T lowercase (may be empty)
  std::string text;      // UTF-8 string
  std::string headline;  // Optional UTF-8 headline
};

struct MultilingualFeature {
  std::string id;
  std::string product;        // Normalized uppercase, e.g. "S-101", "S-124", "S-57"
  std::string feature_class;  // e.g. "IslandGroup", "LightAllAround", "NavigationalWarning"
  std::vector<FeatureNameEntry> feature_names;
  std::vector<InformationTextEntry> information;
  // Optional S-57 fields (used only when product == "S-57")
  std::string s57_default_name;
  std::string s57_national_name;
};

enum class NameMatchSource : std::uint8_t {
  PreferredMatch = 1,            // S-100 matched PreferredLanguage
  DefaultUsage1 = 2,             // S-100 fallback to nameUsage == 1
  FallbackFirstDisplayable = 3,  // S-100 fallback to first displayable (usage != 3) non-empty name
  S57National = 4,               // S-57 NationalLanguage == true & s57_national_name non-empty
  S57Default = 5,                // S-57 default Latin name
  SuppressedOrEmpty = 6          // All names are nameUsage == 3 or empty (chart display suppressed)
};

struct ResolvedFeatureName {
  NameMatchSource source{NameMatchSource::SuppressedOrEmpty};
  std::string display_name;                 // Empty when SuppressedOrEmpty
  std::string matched_language;             // Language code of display_name (if any)
  int matched_preference_index{-1};         // 0-based index in preferred_languages, or -1
  std::vector<std::string> pick_only_names; // Preserved nameUsage == 3 names for Pick report
  std::size_t alternate_count{0};           // Other displayable names not chosen
};

enum class InfoMatchSource : std::uint8_t {
  None = 0,
  PreferredMatch = 1,
  FallbackEnglish = 2,
  FallbackFirstNonEmpty = 3
};

struct ResolvedInformationText {
  InfoMatchSource source{InfoMatchSource::None};
  std::string language;
  std::string text;
  std::string headline;
  int matched_preference_index{-1};
};

struct MultilingualFeatureAssessment {
  std::string feature_id;
  std::string product;
  std::string feature_class;
  bool is_s57{false};
  ResolvedFeatureName resolved_name;
  ResolvedInformationText resolved_info;
};

struct LanguageSelectionScenario {
  LanguageSettings settings;
  std::vector<MultilingualFeature> features;
};

struct LanguageSelectionReport {
  LanguageSettings normalized_settings;
  std::vector<MultilingualFeatureAssessment> assessments;
  std::size_t preferred_match_count{0};
  std::size_t default_usage1_count{0};
  std::size_t fallback_count{0};
  std::size_t s57_national_count{0};
  std::size_t s57_default_count{0};
  std::size_t suppressed_count{0};
  std::size_t info_preferred_match_count{0};
};

// Normalizes ordered language codes (trim, ASCII lowercase, deduplicate preserving first occurrence, drop empties).
std::vector<std::string> normalize_language_list(const std::vector<std::string>& raw);
std::vector<std::string> parse_preferred_languages_csv(const std::string& csv);

// Resolves S-98 §10.2 featureName & information/text deterministically.
ResolvedFeatureName resolve_feature_name(const MultilingualFeature& feature,
                                         const LanguageSettings& settings);
ResolvedInformationText resolve_information_text(const std::vector<InformationTextEntry>& entries,
                                                 const std::vector<std::string>& preferred_languages);

// Full scenario evaluation.
LanguageSelectionReport evaluate_language_selection(const LanguageSelectionScenario& scenario);

// Zero-dependency UTF-8 INI scenario parser.
bool parse_language_spec_text(const std::string& text,
                              LanguageSelectionScenario* out,
                              std::string* error = nullptr);
bool load_language_spec_file(const std::filesystem::path& path,
                             LanguageSelectionScenario* out,
                             std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-language and CTest assertions.
std::string format_language_selection_text(const LanguageSelectionReport& report);

}  // namespace s100
