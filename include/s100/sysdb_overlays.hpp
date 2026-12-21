#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "s100/product.hpp"
#include "s100/sysdb.hpp"
#include "s100/types.hpp"

namespace s100 {

/** Independent visibility toggles for non-ENC overlay products (S-98 §8.1.1 / §12.12).
 *  S-101 ENC is the permanent base layer and cannot be toggled off. */
struct OverlayVisibility {
  bool s102{true};
  bool s104{true};
  bool s111{true};
  bool s124{true};

  bool is_enabled(ProductId product) const noexcept {
    switch (product) {
      case ProductId::S102:
        return s102;
      case ProductId::S104:
        return s104;
      case ProductId::S111:
        return s111;
      case ProductId::S124:
        return s124;
      default:
        return false;
    }
  }
};

/** Fixed bottom-to-top draw rank for non-ENC overlay products:
 *  S-102 (1) < S-104 (2) < S-111 (3) < S-124 (4); 0 for non-overlay products. */
int overlay_draw_rank(ProductId product) noexcept;

/** True iff `product` is one of the 4 supported non-ENC overlay products (S-102/104/111/124). */
bool is_non_enc_overlay_product(ProductId product) noexcept;

/** S-98 §12.2 display scale interval test for a non-ENC coverage record.
 *  - `msvs_denom == 0` skips scale filtering (returns true).
 *  - `minimum_display_scale` present and > 0 requires `msvs_denom <= *minimum_display_scale`.
 *  - `maximum_display_scale` present and > 0 requires `msvs_denom >= *maximum_display_scale`.
 *  - Absent or zero scale bounds match by default. */
bool overlay_scale_matches(const SysdbCoverageRecord& rec, std::uint64_t msvs_denom) noexcept;

struct SelectedOverlay {
  std::string dataset_key;
  ProductId product{ProductId::Unknown};
  int edition{0};
  int applied_update{0};
  Bounds bounds;
  std::optional<std::uint64_t> minimum_display_scale;
  std::optional<std::uint64_t> maximum_display_scale;
};

struct OverlaySelectionResult {
  std::vector<SelectedOverlay> overlays;
};

/** Pure C++17 non-ENC overlay selection over an arbitrary coverage record list.
 *  - Filters to enabled non-ENC products (`S102`, `S104`, `S111`, `S124`).
 *  - Requires valid coverage & viewport bounds that intersect (tolerance 1e-9 deg).
 *  - Enforces S-98 §12.2 scale interval via `overlay_scale_matches`.
 *  - Deduplicates by `dataset_key` (keeping all distinct qualifying datasets).
 *  - Sorts deterministically by `(overlay_draw_rank(product), dataset_key ascending)`. */
OverlaySelectionResult select_sysdb_overlays(const std::vector<SysdbCoverageRecord>& coverages,
                                             const Bounds& viewport,
                                             std::uint64_t msvs_denom,
                                             const OverlayVisibility& visibility = {});

/** Read-only SystemDatabase entry point (cancelled series are already excluded by `db.coverages()`). */
OverlaySelectionResult select_sysdb_overlays(const SystemDatabase& db,
                                             const Bounds& viewport,
                                             std::uint64_t msvs_denom,
                                             const OverlayVisibility& visibility = {});

/** Parse comma-separated CLI overlay toggle tokens (`s102`, `s104`, `s111`, `s124`, `all`,
 *  case-insensitive) and apply `enable` to `visibility`.
 *  Rejects empty lists, `s101` (base layer cannot be turned off), and unknown tokens. */
bool parse_overlay_toggle_list(std::string_view csv,
                               bool enable,
                               OverlayVisibility& visibility,
                               std::string* err = nullptr);

}  // namespace s100
