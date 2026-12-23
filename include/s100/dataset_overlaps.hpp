#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "s100/types.hpp"

namespace s100 {

inline constexpr double kEncOverlapBufferMetres = 5.0;

struct OverlapDatasetEntry {
  std::string dataset_id;
  std::string product;        // normalized uppercase, e.g. "S-101", "S-102", "S-104", "S-111", "S-124"
  std::string producer_code;  // e.g. "GB", "FR", "US"
  std::optional<std::uint64_t> minimum_display_scale;
  std::uint64_t optimum_display_scale{0};
  int edition{1};
  int update_number{0};
  bool used_for_wla{false};   // S-98 §20.3: S-102/S-104 used for Water Level Adjustment
  Bounds bounds;              // WGS84 west/south/east/north, valid = true
};

enum class OverlapStatus : std::uint8_t {
  BufferAllowed = 1,     // ENC same-scale overlap <= 5.0 m (no indication)
  PermanentOverlap = 2,  // ENC > 5.0 m, or WLA-active S-102/S-104 overlap -> permanent "overlap" + single winner
  OnDemandOverlap = 3    // Non-ENC (or non-WLA S-102/S-104) same-scale overlap -> on-demand "Overlap in <PRODUCT> data"
};

enum class OverlapIndicationKind : std::uint8_t {
  None = 0,
  Permanent = 1,   // text = "overlap"
  OnDemand = 2     // text = "Overlap in <PRODUCT> data"
};

struct OverlapPairAssessment {
  std::string product;
  std::string dataset_a;
  std::string dataset_b;
  std::vector<int> shared_scale_bands;
  Bounds overlap_bounds;
  double overlap_width_m{0.0};
  double overlap_height_m{0.0};
  double penetration_depth_m{0.0};  // min(overlap_width_m, overlap_height_m)
  bool wla_exception{false};
  OverlapStatus status{OverlapStatus::BufferAllowed};
  OverlapIndicationKind indication_kind{OverlapIndicationKind::None};
  std::string indication_text;      // "", "overlap", or "Overlap in <PRODUCT> data"
  std::string selected_dataset_id;  // non-empty for PermanentOverlap
  std::string suppressed_dataset_id;// non-empty for PermanentOverlap
};

struct OverlapAnalysisReport {
  std::vector<OverlapDatasetEntry> datasets;
  std::vector<OverlapPairAssessment> overlaps;
  std::vector<std::string> permanent_indications;  // deduplicated, e.g. {"overlap"}
  std::vector<std::string> on_demand_indications;  // deduplicated sorted, e.g. {"Overlap in S-111 data", "Overlap in S-124 data"}
  std::size_t suppressed_non_enc_gaps{0};
  std::size_t suppressed_cross_product_overlaps{0};
  std::size_t suppressed_cross_scale_overlaps{0};
};

// Computes WGS84 intersection bounds and metric dimensions at mid-latitude.
// Returns false if `a` and `b` have no positive-area overlap.
bool compute_overlap_metrics_m(const Bounds& a,
                               const Bounds& b,
                               Bounds* intersection_out,
                               double* width_m_out,
                               double* height_m_out,
                               double* depth_m_out);

// Evaluates S-98 §20.3 overlaps, single-dataset selection, and non-indication suppressions.
OverlapAnalysisReport analyze_dataset_overlaps(const std::vector<OverlapDatasetEntry>& datasets);

// Parses lightweight INI scenario text / file (zero external dependencies).
bool parse_overlap_spec_text(const std::string& text,
                             std::vector<OverlapDatasetEntry>* out,
                             std::string* error = nullptr);

bool load_overlap_spec_file(const std::filesystem::path& path,
                            std::vector<OverlapDatasetEntry>* out,
                            std::string* error = nullptr);

// Deterministic plain-text summary for CLI --dump-overlaps and CTest assertions.
std::string format_dataset_overlaps_text(const OverlapAnalysisReport& report);

}  // namespace s100
