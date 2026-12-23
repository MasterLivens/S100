#pragma once
// S-98 Ed 2.0.0 §12.10 IMO Presentation Elements & §12.11 ECDIS Legend
// (docs/imo-legend-contract.md, case id: IHO-S100-IMO-LEGEND).
// Pure C++17, Qt-free core module.

#include "s100/dataset.hpp"
#include "s100/date_dependent.hpp"
#include "s100/product.hpp"
#include "s100/types.hpp"
#include "s100/water_level_adjustment.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

// ---------------------------------------------------------------------------
// S-98 §12.10 IMO Presentation Elements & Graticule
// ---------------------------------------------------------------------------

enum class ScaleBarKind {
  ScaleB10,  // > 1:80,000 (denom < 80000): 1 NM = 1852 m
  ScaleB11,  // <= 1:80,000 (denom >= 80000): 10 NM = 18520 m
};

struct ImoElementsLayout {
  ScaleBarKind scale_bar_kind{ScaleBarKind::ScaleB10};
  std::string scale_bar_symbol{"SCALEB10"};
  double scale_bar_distance_nm{1.0};
  double scale_bar_distance_m{1852.0};

  double left_margin_px{0.0};            // 3.0 * px_per_mm
  double scale_bar_x_px{0.0};            // center X of scale bar
  double scale_bar_half_width_px{0.0};   // half width of scale bar
  double scale_bar_top_y_px{0.0};        // top Y of scale bar
  double scale_bar_bottom_y_px{0.0};     // bottom Y (bottom-justified)
  double scale_bar_height_px{0.0};       // clamped drawable pixel height
  double scale_bar_unclamped_height_px{0.0};

  std::string north_arrow_symbol{"NORTHAR1"};
  double north_arrow_x_px{0.0};          // top-left, strictly clear of scale bar
  double north_arrow_y_px{0.0};
  double north_arrow_rotation_deg{0.0};  // -heading_deg

  std::string display_mode_label{"Standard"};
  long display_scale_denom{0};
};

/** Compute S-98 §12.10.1–12.10.4 geometry & placement for SCALEB10/SCALEB11,
 *  NORTHAR1 (top-left, strictly inner/clear of scale bar even at full height),
 *  and Display Mode indication. */
ImoElementsLayout compute_imo_elements_layout(
    long display_scale_denom,
    const Bounds& viewport_bounds,
    double viewport_w_px,
    double viewport_h_px,
    double px_per_mm,
    double heading_deg = 0.0,
    std::string_view display_mode_label = "Standard");

struct GraticuleLine {
  double coord_deg{0.0};
  std::string label;
};

struct GraticuleGrid {
  double step_deg{1.0};
  std::vector<GraticuleLine> meridians;  // longitude lines
  std::vector<GraticuleLine> parallels;  // latitude lines
};

/** Format a latitude or longitude in clean DMS (`DD°MM'N/S` or `DD°MM'E/W`). */
std::string format_graticule_label(double deg, bool is_lat);

/** Compute adaptive, non-cluttered graticule lines for `viewport_bounds`
 *  (clean DMS/degree steps: 1', 2', 5', 10', 15', 30', 1°, 2°, 5°, 10°, 15°, 30°). */
GraticuleGrid compute_graticule_grid(const Bounds& viewport_bounds, int target_lines = 6);

// ---------------------------------------------------------------------------
// S-98 §12.11 Table 9 ECDIS Legend
// ---------------------------------------------------------------------------

struct LegendEncDatasetInfo {
  const Dataset* dataset{nullptr};  // optional loaded S-101 Dataset for feature extraction
  std::string dataset_name;
  int edition_number{0};
  std::string issue_date;           // YYYY-MM-DD or YYYYMMDD (empty if unknown)
  int update_number{0};
  std::string update_date;          // YYYY-MM-DD or YYYYMMDD (empty if unknown)
};

struct LegendNonEncProductInfo {
  ProductId product{ProductId::Unknown};
  std::string dataset_name;
  int edition_number{0};
  int update_number{0};
  std::optional<int> vertical_datum;
  std::string time_info;
};

struct LegendInput {
  Point query_pos{};                // mariner-selected position (lon, lat); default viewport centre
  long display_scale_denom{0};
  bool overscale{false};
  double overscale_factor{1.0};
  std::string display_mode_label{"Standard"};
  std::string display_projection{"Equirectangular (WGS84)"};

  double safety_depth_m{30.0};
  double selected_safety_contour_m{30.0};
  std::optional<double> displayed_safety_contour_m;  // if unset, equals selected_safety_contour_m

  ViewingDateSpec viewing_date{};   // for temporal CATZOC filtering
  WlaMode wla_mode{WlaMode::Off};
  WlaStatus wla_status{WlaStatus::Off};
  std::string wla_time_summary;     // optional time/period string

  std::optional<int> active_s102_vertical_datum;
  std::optional<int> active_s104_vertical_datum;

  std::vector<LegendEncDatasetInfo> enc_datasets;
  std::vector<LegendNonEncProductInfo> non_enc_products;
};

struct LegendEncSummary {
  std::string dataset_name;
  int edition_number{0};
  std::string issue_date;
  int update_number{0};
  std::string update_date;
};

struct EcdisLegend {
  Point query_pos{};
  std::string depth_units{"metres"};
  std::string height_units{"metres"};

  long display_scale_denom{0};
  bool overscale{false};
  double overscale_factor{1.0};
  std::string display_scale_text;

  std::string catzoc;                   // e.g. "ZOC A1", "ZOC B", "ZOC U", or "N/A"
  std::string non_bathy_quality;        // e.g. "HPU 5.0 m" or "N/A"

  std::optional<int> enc_sounding_datum;
  std::optional<int> enc_vertical_datum;
  std::optional<int> s102_vertical_datum;
  std::optional<int> s104_vertical_datum;
  bool vertical_datums_collapsed{false};
  std::string vertical_datum_text;

  std::string horizontal_datum{"WGS84"};
  double safety_depth_m{30.0};
  double selected_safety_contour_m{30.0};
  double displayed_safety_contour_m{30.0};
  bool safety_contour_differs{false};
  std::string safety_contour_text;

  std::string wla_method_text;
  std::string magnetic_variation_text;  // e.g. "4°15W 1990 (8'E)" or "N/A"

  std::vector<LegendEncSummary> enc_datasets;
  std::string display_projection;
  std::string display_mode_label;

  std::vector<LegendNonEncProductInfo> non_enc_products;
};

/** Human-readable name for an IHO S-101 verticalDatum code (e.g. 23 -> "LAT (23)"). */
std::string format_vertical_datum_code(int code);

/** Format MagneticVariation per S-98 §12.11 Table 9: `VALMAG RYRMGV (VALACM)`
 *  (e.g. valmag=-4.25, year="1990", valacm=8.0 -> `4°15W 1990 (8'E)`). */
std::string format_magnetic_variation_s98(double valmag_deg,
                                          std::string_view ref_year,
                                          std::optional<double> valacm_min_per_yr);

/** Strict CLI parser for `--legend-pos <lat>,<lon>`.
 *  Rejects missing comma, non-finite numbers, trailing garbage, lat outside [-90,90], lon outside [-180,180]. */
bool parse_legend_pos(std::string_view raw, double& out_lat, double& out_lon, std::string* err = nullptr);

/** Extract all 12 mandatory S-98 §12.11 Table 9 ECDIS Legend fields at `in.query_pos`. */
EcdisLegend build_ecdis_legend(const LegendInput& in);

/** Deterministic plain-text formatter for `--dump-legend` and Viewer `ECDIS Legend` panel.
 *  When `expand_non_enc == false`, non-ENC detail rows are suppressed (compact mode). */
std::string format_ecdis_legend_text(const EcdisLegend& legend, bool expand_non_enc = false);

}  // namespace s100
