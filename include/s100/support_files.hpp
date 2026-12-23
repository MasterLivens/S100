#pragma once

#include <cstddef>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "s100/dataset.hpp"

namespace s100 {

enum class SupportFileRevisionStatus {
  New,
  Replacement,
  Deletion,
};

enum class SupportFileFormat {
  TxtUtf8,
  Jpeg2000,
  Html,
  Xml,
  Xslt,
  Video,
  Tiff,
  PdfAorUa,
  Lua,
  Other,
};

enum class SupportFileEntryStatus {
  Active,
  Replaced,
  RetainedInUse,
  Deleted,
};

struct SupportFileDiscovery {
  std::string file_name;
  std::filesystem::path resolved_path;
  SupportFileRevisionStatus revision_status = SupportFileRevisionStatus::New;
  int edition_number = 1;
  std::string issue_date;
  std::string data_type;
  SupportFileFormat format = SupportFileFormat::Other;
  std::string other_data_type_description;
  std::string comment;
  bool compression_flag = false;
  std::string default_locale;
  std::vector<std::string> supported_resources;
  std::string resource_purpose;
};

struct SupportFileRecord {
  std::string key;  // normalized lowercase basename
  std::string file_name;
  std::filesystem::path resolved_path;
  int edition_number = 1;
  std::string issue_date;
  std::string data_type;
  SupportFileFormat format = SupportFileFormat::Other;
  std::string other_data_type_description;
  std::string comment;
  bool compression_flag = false;
  std::string default_locale;
  std::string resource_purpose;
  SupportFileEntryStatus status = SupportFileEntryStatus::Active;
  std::set<std::string> referrers;
  std::vector<std::string> diagnostics;
};

struct SupportFileContentInspection {
  bool exists = false;
  std::size_t file_size = 0;
  std::string sniffed_format;  // "TIFF", "JPEG2000", "PNG", "JPEG", "PDF", "TEXT", "UNKNOWN"
  bool format_consistent = true;
  bool valid_utf8 = true;
  bool truncated = false;
  bool night_vision_warning = false;
  std::string summary;
  std::string sanitized_text;
};

std::string support_file_format_name(SupportFileFormat fmt);
std::string support_file_status_name(SupportFileEntryStatus status);
std::string support_file_revision_name(SupportFileRevisionStatus rev);

// Namespace-tolerant CATALOG.XML parser extracting all
// S100_SupportFileDiscoveryMetadata / supportFileDiscoveryMetadata entries.
bool parse_support_file_catalog(const std::filesystem::path& catalog_or_dir,
                                std::vector<SupportFileDiscovery>& out,
                                LoadError* err = nullptr);

class SupportFileStore {
 public:
  bool apply_catalog(const std::filesystem::path& catalog_or_dir,
                     LoadError* err = nullptr);
  void apply_discoveries(const std::vector<SupportFileDiscovery>& discoveries);

  void add_feature_reference(const std::string& file_name,
                             const std::string& referrer);
  void remove_dataset_references(const std::string& referrer);

  const SupportFileRecord* find(const std::string& file_name) const;
  std::vector<const SupportFileRecord*> active_records() const;
  std::vector<const SupportFileRecord*> all_records() const;

 private:
  std::map<std::string, SupportFileRecord> records_;
};

// Case-insensitive feature-attribute lookup (fileReference,
// pictorialRepresentation, textContent, supportFile).
std::vector<const SupportFileRecord*> find_support_files_for_attributes(
    const SupportFileStore& store,
    const std::map<std::string, std::string>& attributes);

std::vector<const SupportFileRecord*> find_support_files_for_attributes(
    const SupportFileStore& store,
    const std::vector<std::pair<std::string, std::string>>& attributes);

// Safe UTF-8 text reading, magic-byte sniffing (zero external image libs),
// PDF night-vision warning, and safe metadata-only degradation.
SupportFileContentInspection inspect_support_file_content(
    const SupportFileRecord& record,
    std::size_t max_text_bytes = 65536);

// Deterministic sorted summary of the store.
std::string format_support_files_text(const SupportFileStore& store);

}  // namespace s100
