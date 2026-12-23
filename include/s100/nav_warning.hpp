#pragma once
// S-124 navigational warnings: GML list + overlay (docs/s124-contract.md,
// docs/navwarn-mgmt-contract.md).
#include "s100/drawing_instructions.hpp"
#include "s100/feature_catalogue.hpp"
#include "s100/portrayal_catalogue.hpp"
#include "s100/product.hpp"
#include "s100/types.hpp"
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

struct LoadError;  // dataset.hpp

struct NavWarning {
  std::string id;
  std::string title;
  std::string message;   // may be empty
  std::string time_iso;  // UTC when present
  Bounds bounds;
  std::vector<Geometry> geometries;

  // Additive S-98 §12.13 / S-124 metadata (safe defaults preserve legacy minimal S-124 GML).
  std::string warning_type;
  std::string producer;
  std::string series;
  std::string publication_time_iso;
  std::string received_time_iso;
  std::string cancellation_date_iso;
  std::string date_start_iso;
  std::string date_end_iso;
  bool cancelled{false};
  std::vector<Geometry> area_affected;  // parsed from <NAVWARNAreaAffected> / <areaAffected>
};

struct NavWarningDataset {
  ProductId product{ProductId::S124};
  std::filesystem::path path;
  std::vector<NavWarning> warnings;

  Bounds bounds() const;  // union of warning bounds
  const NavWarning* find(std::string_view id) const;
};

/** Load S-124 GML. Empty/whitespace → Invalid; zero NW → Parse;
 *  wrong product → Invalid/Parse and leaves out empty. */
bool load_s124(const std::filesystem::path& path, NavWarningDataset& out, LoadError* err = nullptr);

/** Heuristic geom DI (Point/Line/Area) + Text title per warning; fill/line token CHYLW.
 *  Internal fallback only when PC path fails (docs/pc-wire-contract.md / s124-contract.md). */
bool portray_nav_warnings(const NavWarningDataset& nw, DrawingInstructions& out,
                          std::string* err = nullptr);

/** Official S-124 PC path: PortrayalEngine + S124HostAdapter (name locked).
 *  Returns false only with Host/Lua error string in *err. Prefer this when FC+PC load. */
bool portray_nav_warnings_pc(const NavWarningDataset& nw, const FeatureCatalogue& fc,
                             const PortrayalCatalogue& pc, DrawingInstructions& out,
                             PortrayalStats* stats = nullptr, std::string* err = nullptr);

}  // namespace s100
