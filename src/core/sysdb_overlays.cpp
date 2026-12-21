#include "s100/sysdb_overlays.hpp"

#include <algorithm>
#include <cctype>
#include <unordered_set>

namespace s100 {

namespace {

constexpr double kBoundsEps = 1e-9;

bool bounds_intersect(const Bounds& a, const Bounds& b) noexcept {
  if (!a.valid || !b.valid) return false;
  return !(a.east < b.west - kBoundsEps || b.east < a.west - kBoundsEps ||
           a.north < b.south - kBoundsEps || b.north < a.south - kBoundsEps);
}

std::string to_lower_trim(std::string_view sv) {
  std::size_t b = 0;
  std::size_t e = sv.size();
  while (b < e && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  std::string out;
  out.reserve(e - b);
  for (std::size_t i = b; i < e; ++i) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(sv[i]))));
  }
  return out;
}

}  // namespace

int overlay_draw_rank(ProductId product) noexcept {
  switch (product) {
    case ProductId::S102:
      return 1;
    case ProductId::S104:
      return 2;
    case ProductId::S111:
      return 3;
    case ProductId::S124:
      return 4;
    default:
      return 0;
  }
}

bool is_non_enc_overlay_product(ProductId product) noexcept {
  return overlay_draw_rank(product) > 0;
}

bool overlay_scale_matches(const SysdbCoverageRecord& rec, std::uint64_t msvs_denom) noexcept {
  if (msvs_denom == 0) return true;
  if (rec.minimum_display_scale.has_value() && *rec.minimum_display_scale > 0 &&
      msvs_denom > *rec.minimum_display_scale) {
    return false;
  }
  if (rec.maximum_display_scale.has_value() && *rec.maximum_display_scale > 0 &&
      msvs_denom < *rec.maximum_display_scale) {
    return false;
  }
  return true;
}

OverlaySelectionResult select_sysdb_overlays(const std::vector<SysdbCoverageRecord>& coverages,
                                             const Bounds& viewport,
                                             std::uint64_t msvs_denom,
                                             const OverlayVisibility& visibility) {
  OverlaySelectionResult out;
  if (!viewport.valid) return out;

  std::unordered_set<std::string> seen_keys;
  for (const auto& rec : coverages) {
    if (!is_non_enc_overlay_product(rec.product)) continue;
    if (!visibility.is_enabled(rec.product)) continue;
    if (!bounds_intersect(rec.bounds, viewport)) continue;
    if (!overlay_scale_matches(rec, msvs_denom)) continue;
    if (rec.key.empty()) continue;
    if (!seen_keys.insert(rec.key).second) continue;

    SelectedOverlay sel;
    sel.dataset_key = rec.key;
    sel.product = rec.product;
    sel.edition = rec.edition;
    sel.applied_update = rec.applied_update;
    sel.bounds = rec.bounds;
    sel.minimum_display_scale = rec.minimum_display_scale;
    sel.maximum_display_scale = rec.maximum_display_scale;
    out.overlays.push_back(std::move(sel));
  }

  std::sort(out.overlays.begin(), out.overlays.end(),
            [](const SelectedOverlay& a, const SelectedOverlay& b) {
              const int ra = overlay_draw_rank(a.product);
              const int rb = overlay_draw_rank(b.product);
              if (ra != rb) return ra < rb;
              return a.dataset_key < b.dataset_key;
            });

  return out;
}

OverlaySelectionResult select_sysdb_overlays(const SystemDatabase& db,
                                             const Bounds& viewport,
                                             std::uint64_t msvs_denom,
                                             const OverlayVisibility& visibility) {
  std::vector<SysdbCoverageRecord> primary_non_enc;
  for (const auto& rec : db.coverages()) {
    if (is_non_enc_overlay_product(rec.product) && rec.primary) {
      primary_non_enc.push_back(rec);
    }
  }
  return select_sysdb_overlays(primary_non_enc, viewport, msvs_denom, visibility);
}

bool parse_overlay_toggle_list(std::string_view csv,
                               bool enable,
                               OverlayVisibility& visibility,
                               std::string* err) {
  if (csv.empty()) {
    if (err) *err = "empty overlay list";
    return false;
  }

  OverlayVisibility next = visibility;
  std::size_t pos = 0;
  std::size_t count = 0;
  while (pos <= csv.size()) {
    const std::size_t comma = csv.find(',', pos);
    const std::string_view part =
        comma == std::string_view::npos ? csv.substr(pos) : csv.substr(pos, comma - pos);
    const std::string tok = to_lower_trim(part);
    if (tok.empty()) {
      if (err) *err = "empty token in overlay list";
      return false;
    }
    if (tok == "s101" || tok == "s-101") {
      if (err) *err = "S-101 ENC base layer is permanent and cannot be toggled";
      return false;
    }
    if (tok == "all") {
      next.s102 = enable;
      next.s104 = enable;
      next.s111 = enable;
      next.s124 = enable;
    } else if (tok == "s102" || tok == "s-102") {
      next.s102 = enable;
    } else if (tok == "s104" || tok == "s-104") {
      next.s104 = enable;
    } else if (tok == "s111" || tok == "s-111") {
      next.s111 = enable;
    } else if (tok == "s124" || tok == "s-124") {
      next.s124 = enable;
    } else {
      if (err) *err = "unknown overlay product token: " + tok;
      return false;
    }
    ++count;
    if (comma == std::string_view::npos) break;
    pos = comma + 1;
  }

  if (count == 0) {
    if (err) *err = "empty overlay list";
    return false;
  }
  visibility = next;
  return true;
}

}  // namespace s100
