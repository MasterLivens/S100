#pragma once

#include "s100/dataset.hpp"
#include "s100/exchange_set.hpp"
#include "s100/security/trust_store.hpp"
#include "s100/security/types.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace s100 {

/** Per-series result of one System Database import (docs/sysdb-import-contract.md). */
enum class SysdbSeriesDecision {
  Installed,              // series was not in the store
  Idempotent,             // same edition, series files byte-identical
  Replaced,               // newer edition or re-issue became current
  UpdateApplied,          // continuing update advanced the applied update
  RejectedDuplicate,      // same edition, series files differ
  RejectedOlderEdition,   // incoming edition older than stored current
  RejectedUpdate,         // continuing update rejected by the Closed update chain
  RejectedSkipped,        // resource skipped by Part 15 per-file verification
  RejectedBase            // base could not be loaded
};

const char* sysdb_series_decision_name(SysdbSeriesDecision decision);

struct SysdbSeriesResult {
  std::string key;  // exchange_member_key
  SysdbSeriesDecision decision{SysdbSeriesDecision::RejectedBase};
  UpdateRejectCode update_code{UpdateRejectCode::None};
  int edition{0};
  int applied_update{0};
  std::string message;
};

struct SysdbImportResult {
  bool ok{false};                   // false when the whole exchange set is rejected or I/O fails
  bool signature_rejected{false};   // whole-set Part 15 failure under Enforce
  int sse{0};
  std::string stored_import_id;     // empty when this call stored no new import
  std::string message;
  std::vector<SysdbSeriesResult> series;
};

struct SysdbSeriesRecord {
  std::string key;
  ProductId product{ProductId::Unknown};
  std::string identity;
  int edition{0};
  int applied_update{0};
  std::string import_id;
  bool current{false};
  bool cancelled{false};
};

/** Provenance of a stored System Database coverage record (docs/coverage-scale-contract.md). */
enum class SysdbCoverageSource {
  DatasetFeature,
  CatalogueDataCoverage,
  CatalogueBoundingBox,
  DatasetBounds
};

const char* sysdb_coverage_source_name(SysdbCoverageSource source);

/** Persistent coverage & display scale record bound to a current non-cancelled series. */
struct SysdbCoverageRecord {
  std::string key;
  ProductId product{ProductId::Unknown};
  int edition{0};
  int applied_update{0};
  SysdbCoverageSource source{SysdbCoverageSource::DatasetBounds};
  bool primary{false};
  std::vector<Ring> polygon;  // exterior + interior rings for polygon sources; empty for bbox-only sources
  Bounds bounds;              // valid WGS84 envelope
  std::optional<std::uint64_t> optimum_display_scale;
  std::optional<std::uint64_t> minimum_display_scale;
  std::optional<std::uint64_t> maximum_display_scale;
};

/** Persistent internal System Database, format A: verbatim exchange-set bytes + internal index.
 *  Signature policy is always VerifyPolicy::Enforce. There is no skip switch. */
class SystemDatabase {
 public:
  SystemDatabase() = default;
  SystemDatabase(const SystemDatabase&) = delete;
  SystemDatabase& operator=(const SystemDatabase&) = delete;
  SystemDatabase(SystemDatabase&&) noexcept = default;
  SystemDatabase& operator=(SystemDatabase&&) noexcept = default;

  /** Open or create `root` and load the index from disk. */
  bool open(const std::filesystem::path& root, LoadError* err = nullptr);
  /** Drop in-memory state. On-disk store is unchanged. */
  void close();
  bool is_open() const { return open_; }
  const std::filesystem::path& root() const { return root_; }

  void set_verify_trust(security::TrustStore trust) { trust_ = std::move(trust); }
  void set_verify_options(security::VerifyOptions options) { verify_options_ = std::move(options); }

  /** Import one Part 17 exchange set (directory or CATALOG.XML). Repeated calls import more sets. */
  bool import_exchange_set(const std::filesystem::path& exchange_set, SysdbImportResult& result,
                           LoadError* err = nullptr);

  /** Write a stored import out as an exchange-set directory, byte-identical to the source. */
  bool restore_import(const std::string& import_id, const std::filesystem::path& dest,
                      LoadError* err = nullptr);

  std::vector<std::string> stored_import_ids() const { return import_ids_; }
  const std::vector<SysdbSeriesRecord>& index() const { return series_; }

  /** Current row for `key`, or nullptr. */
  const SysdbSeriesRecord* current_series(const std::string& key) const;

  /** All current coverage & display scale records across active (non-cancelled) series. */
  const std::vector<SysdbCoverageRecord>& coverages() const { return coverages_; }

  /** All current coverage records for one series key (empty if absent or cancelled). */
  std::vector<SysdbCoverageRecord> coverages_for_series(const std::string& key) const;

 private:
  bool open_{false};
  std::filesystem::path root_;
  int next_import_{1};
  std::vector<std::string> import_ids_;
  std::vector<SysdbSeriesRecord> series_;
  std::vector<SysdbCoverageRecord> coverages_;
  security::TrustStore trust_{security::TrustStore::builtin_iho_52()};
  security::VerifyOptions verify_options_{};
};

}  // namespace s100
