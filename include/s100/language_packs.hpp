#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class LpItemStatus : std::uint8_t {
  Translated = 1, // Default when status is omitted (§18-6.1)
  New = 2,
  Modified = 3,
  Deleted = 4
};

enum class LpItemDisposition : std::uint8_t {
  Applied = 1,
  SourceFallback = 2,        // No translation item for node, or requested == source language
  SkippedNew = 3,
  SkippedModified = 4,
  SkippedDeleted = 5,
  OriginalTextDrift = 6,
  EmptyTranslation = 7,
  PathNotFound = 8,
  AmbiguousPath = 9,
  ResourceMismatch = 10,
  DuplicatePackRejected = 11
};

enum class LpVerdict : std::uint8_t {
  Pass = 1,
  PartialFallback = 2,
  FallbackToSource = 3,
  ConflictDetected = 4
};

struct LpSourceNode {
  std::string path;
  std::string text;
};

struct LpSourceResource {
  std::string resource_id;
  std::string source_language{"eng"};
  std::vector<LpSourceNode> nodes;
};

struct LpResourceIdentification {
  std::string path;
  std::string expected_value;
};

struct LpTranslationItem {
  std::string path;
  std::string original;
  LpItemStatus status{LpItemStatus::Translated};
  bool has_status{false};
  std::string translation;
};

struct LpSourceFile {
  std::string resource_id;
  std::vector<LpResourceIdentification> identifications;
  std::vector<LpTranslationItem> items;
};

struct LpResponsibleParty {
  std::string name;
  std::string role;
};

struct LpTranslationPackage {
  std::string package_id;
  std::string language;       // ISO 639-2/T 3 ASCII letters, normalized lowercase
  std::string issue_date;     // Required non-empty ISO date
  std::string issue_time;     // Optional
  std::vector<LpResponsibleParty> parties;
  std::vector<LpSourceFile> source_files;
};

struct LpResolvedNode {
  std::string resource_id;
  std::string path;
  std::string source_text;
  std::string final_text;
  std::string package_id;
  LpItemDisposition disposition{LpItemDisposition::SourceFallback};
  std::string detail;
};

struct LpAuditEntry {
  std::string resource_id;
  std::string package_id;
  std::string path;
  LpItemDisposition disposition{LpItemDisposition::PathNotFound};
  std::string detail;
};

struct LanguagePacksSpec {
  std::string requested_language{"eng"};
  std::string fallback_language{"eng"};
  std::vector<LpSourceResource> resources;
  std::vector<LpTranslationPackage> packages;
};

struct LanguagePacksReport {
  std::string requested_language;
  std::string fallback_language;
  LpVerdict verdict{LpVerdict::Pass};
  std::size_t total_source_nodes{0};
  std::size_t applied_count{0};
  std::size_t fallback_count{0};
  std::size_t drift_count{0};
  std::size_t skipped_status_count{0};
  std::size_t unresolved_path_count{0};
  std::size_t duplicate_pack_conflicts{0};
  std::size_t resource_mismatch_count{0};
  double coverage_pct{0.0};
  std::vector<LpResolvedNode> resolved_nodes; // Sorted by (resource_id ASC, path ASC)
  std::vector<LpAuditEntry> audit_entries;    // Sorted by (resource_id ASC, path ASC, package_id ASC)
};

bool is_valid_iso639_2t(std::string_view code);

LanguagePacksReport evaluate_language_packs(const LanguagePacksSpec& spec);

bool parse_language_packs_ini(std::string_view text,
                              LanguagePacksSpec* out,
                              std::string* error = nullptr);
bool load_language_packs_spec(const std::filesystem::path& path,
                              LanguagePacksSpec* out,
                              std::string* error = nullptr);

std::string format_language_packs_text(const LanguagePacksReport& report);

}  // namespace s100
