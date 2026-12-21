#pragma once
// S-98 Ed 2.0.0 §15 Cursor Pick Reports & Appendix D-3 Depth/Clearance Substitution
// (docs/sysdb-pick-report-contract.md). Pure C++17, Qt-free.

#include "s100/coverage.hpp"
#include "s100/current.hpp"
#include "s100/dataset.hpp"
#include "s100/date_dependent.hpp"
#include "s100/dataset_masks.hpp"
#include "s100/drawing_instructions.hpp"
#include "s100/feature_catalogue.hpp"
#include "s100/nav_warning.hpp"
#include "s100/product.hpp"
#include "s100/types.hpp"
#include "s100/water_level.hpp"
#include "s100/water_level_adjustment.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

/** Readable S-100 vertical datum name (e.g. 3 -> "Mean Sea Level", 12 -> "Mean Lower Low Water").
 *  Unknown codes fall back to "Vertical Datum <code>". */
std::string vertical_datum_name(int code);

/** Format a numeric attribute value per S-98 §15.1 (strip insignificant trailing zeros). */
std::string format_s98_number(double value);

/** Format a date string (YYYYMMDD or YYYY-MM-DD) per S-98 §15.1 as DD-MMM-YYYY (JAN..DEC).
 *  Returns the original text unchanged if not a valid full date. */
std::string format_s98_date(std::string_view raw);

struct SysdbPickEncInput {
  std::string dataset_key;
  const Dataset* dataset{nullptr};
  /** Active/visible drawing instructions for this dataset; when non-null, only features present
   *  here are eligible for pick and their highest drawing_priority drives top-down ordering. */
  const DrawingInstructions* instructions{nullptr};
  /** Annex E obscuring mask (WGS84 lon/lat coordinates); masked points / obscured clicks are excluded. */
  const CoverageMask* obscuring_mask{nullptr};
  /** Optional dataset-level vertical/sounding datum code (e.g. 3=MSL, 12=MLLW, 23=LAT). */
  std::optional<int> vertical_datum;
};

struct SysdbPickS102Input {
  std::string dataset_key;
  const CoverageDataset* coverage{nullptr};
  const WaterLevelAdjustmentResult* wla_result{nullptr};
  bool visible{true};
};

struct SysdbPickS104Input {
  std::string dataset_key;
  const WaterLevelDataset* water_level{nullptr};
  std::uint64_t minimum_display_scale{0};
  std::uint64_t maximum_display_scale{0};
  bool visible{true};
};

struct SysdbPickS111Input {
  std::string dataset_key;
  const CurrentDataset* current{nullptr};
  bool visible{true};
};

struct SysdbPickS124Input {
  std::string dataset_key;
  const NavWarningDataset* nav_warnings{nullptr};
  bool visible{true};
};

struct SysdbPickRequest {
  double lon{0};
  double lat{0};
  double tol_deg{0.002};
  std::uint64_t msvs_denom{0};
  const FeatureCatalogue* fc{nullptr};
  WlaMode wla_mode{WlaMode::Off};
  std::string wla_time_iso;
  std::string wla_from_iso;
  std::string wla_to_iso;
  ViewingDateSpec viewing_date{};  // default Disabled
  std::vector<SysdbPickEncInput> encs;
  std::vector<SysdbPickS102Input> s102s;
  std::vector<SysdbPickS104Input> s104s;
  std::vector<SysdbPickS111Input> s111s;
  std::vector<SysdbPickS124Input> s124s;
};

struct PickAttributeLine {
  std::string code;
  std::string label;
  std::string formatted_value;
  std::string source_tag;
  bool substituted{false};
  bool wla_adjusted{false};
  bool datum_incompatible{false};
};

struct PickAssociationLine {
  std::string association_name;
  std::string role_name;
  std::string target_summary;
};

struct SysdbPickHit {
  enum class Kind {
    S101Feature,
    S102Sample,
    S104Sample,
    S111Sample,
    S124Warning,
  };

  Kind kind{Kind::S101Feature};
  ProductId product{ProductId::S101};
  std::string dataset_key;
  std::uint64_t feature_id{0};
  std::string feature_code;
  std::string feature_name;
  int drawing_priority{0};
  std::size_t render_order{0};
  std::vector<PickAttributeLine> attributes;
  std::vector<PickAssociationLine> associations;
  std::string summary;
};

struct SysdbPickReport {
  double lon{0};
  double lat{0};
  std::vector<SysdbPickHit> hits;

  /** Deterministic plain-text S-98 Pick Report formatting (for UI panel and headless dumps). */
  std::string format_plain_text() const;
};

/** Compute S-98 §15 + Appendix D-3 multi-product Pick Report at (req.lon, req.lat). */
SysdbPickReport compute_sysdb_pick_report(const SysdbPickRequest& req);

}  // namespace s100
