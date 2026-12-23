#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace s100 {

struct CatalogueVersion {
  int edition{0};
  int revision{0};
  int clarification{0};
  bool has_clarification{true};

  std::string to_string() const;  // e.g. "2.0.0" (or "1.4" if !has_clarification)
  bool operator==(const CatalogueVersion& o) const;
  bool operator!=(const CatalogueVersion& o) const;
  bool operator<(const CatalogueVersion& o) const;  // strict total order on (edition, revision, clarification)
};

bool is_edition_revision_compatible(const CatalogueVersion& a, const CatalogueVersion& b);

std::optional<CatalogueVersion> parse_catalogue_version(
    const std::string& text,
    std::string* error = nullptr);

struct DatasetProductSpec {
  std::string raw_spec;     // original trimmed input
  std::string product_id;   // normalized, e.g. "S-101"
  CatalogueVersion version;
};

std::optional<DatasetProductSpec> parse_dataset_product_spec(
    const std::string& spec,
    std::string* error = nullptr);

enum class CatalogueKind : std::uint8_t {
  Feature = 1,    // FC
  Portrayal = 2   // PC
};

struct InstalledCatalogueEntry {
  std::string product_id;       // normalized, e.g. "S-101"
  CatalogueKind kind{CatalogueKind::Feature};
  CatalogueVersion version;
  std::string version_date;     // optional (from FC <versionDate>)
  std::string name;             // optional (from FC <name>)
  std::filesystem::path file_path;
};

struct CataloguePairingStatus {
  std::string product_id;
  CatalogueVersion edition_revision;  // clarification = 0 (represents A.B)
  std::vector<CatalogueVersion> fc_versions;  // ascending
  std::vector<CatalogueVersion> pc_versions;  // ascending
  bool paired{false};  // !fc_versions.empty() && !pc_versions.empty()
};

enum class CatalogueCompatibilityCode : std::uint8_t {
  Compatible = 0,
  Sse131MissingCatalogue = 131,      // product lacks installed FC or PC (or both)
  Sse133IncompatibleVersion = 133    // product has FC & PC installed, but A.B mismatch on FC and/or PC
};

struct DatasetCompatibilityResult {
  DatasetProductSpec spec;
  CatalogueCompatibilityCode code{CatalogueCompatibilityCode::Compatible};
  std::optional<InstalledCatalogueEntry> matched_fc;  // highest compatible Clarification
  std::optional<InstalledCatalogueEntry> matched_pc;  // highest compatible Clarification
  bool cross_clarification_fc{false};  // true when matched_fc.version != spec.version (same A.B)
  bool cross_clarification_pc{false};  // true when matched_pc.version != spec.version (same A.B)
  bool missing_fc{false};
  bool missing_pc{false};
  bool incompatible_fc{false};
  bool incompatible_pc{false};
  std::string reason;
};

struct CatalogueScanDiagnostic {
  std::string code;     // e.g. "io_error", "not_directory", "skipped_non_catalogue", "invalid_version", "missing_product_id"
  std::string message;
  std::filesystem::path path;
};

class CatalogueRegistry {
 public:
  // Recursively scans `root_dir` read-only. Returns false if `root_dir` does not exist or is not a directory.
  bool scan_directory(const std::filesystem::path& root_dir,
                      std::vector<CatalogueScanDiagnostic>* diagnostics = nullptr);

  // Inspects one XML file header read-only; returns entry if recognized as FC or PC.
  static std::optional<InstalledCatalogueEntry> inspect_catalogue_xml_file(
      const std::filesystem::path& xml_path,
      CatalogueScanDiagnostic* diagnostic = nullptr);

  // Adds a single entry (deduplicating by product_id + kind + version, keeping deterministic path order).
  void add_entry(const InstalledCatalogueEntry& entry);

  // Deterministic sorted list by (product_id, kind, version).
  const std::vector<InstalledCatalogueEntry>& entries() const;

  // FC-PC cross-pairing summary grouped by (product_id, edition, revision).
  std::vector<CataloguePairingStatus> pairing_summary() const;

  // S-98 §20.2 & Appendix B compatibility evaluation.
  DatasetCompatibilityResult evaluate_compatibility(const DatasetProductSpec& spec) const;

 private:
  std::vector<InstalledCatalogueEntry> entries_;
};

std::string format_catalogue_registry_text(
    const CatalogueRegistry& registry,
    const std::vector<DatasetCompatibilityResult>& checks = {});

}  // namespace s100
