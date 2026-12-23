#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "s100/dataset.hpp"

namespace s100 {

struct CalibrationRgb {
  std::uint8_t r = 0;
  std::uint8_t g = 0;
  std::uint8_t b = 0;

  bool operator==(const CalibrationRgb& o) const {
    return r == o.r && g == o.g && b == o.b;
  }
  bool operator!=(const CalibrationRgb& o) const { return !(*this == o); }
};

struct CalibrationCie {
  double x = 0.0;
  double y = 0.0;
  double L = 0.0;
};

struct ColorProfileItem {
  std::string token;
  CalibrationRgb srgb;
  std::optional<CalibrationCie> cie;
};

struct ColorProfilePalette {
  std::string name;
  std::string css;
  std::map<std::string, ColorProfileItem> items;
};

struct ColorProfile {
  std::filesystem::path source_path;
  std::map<std::string, ColorProfilePalette> palettes;

  const ColorProfileItem* find_color(const std::string& palette_name,
                                     const std::string& token) const;
};

struct ColourDiffSquareSpec {
  int number = 0;  // 1..20 (5x4 layout: row = (number-1)/5, col = (number-1)%5)
  int row = 0;     // 0..3
  int col = 0;     // 0..4
  std::string bg_token;
  std::string fg_token;
};

struct ColourDiffSquareResult {
  ColourDiffSquareSpec spec;
  bool bg_found = false;
  bool fg_found = false;
  CalibrationRgb bg_rgb;
  CalibrationRgb fg_rgb;
  std::optional<double> bg_cie_L;
  std::optional<double> fg_cie_L;
  double rel_luma_delta = 0.0;  // |rel_luma(fg) - rel_luma(bg)| in [0, 1]
  double srgb_distance = 0.0;   // Euclidean distance in [0, 441.67]
  bool distinguishable = false;
};

struct BlackLevelCheckResult {
  bool svg_exists = false;
  std::filesystem::path svg_path;
  bool bkaj1_found = false;
  bool bkaj2_found = false;
  CalibrationRgb bkaj1_rgb;
  CalibrationRgb bkaj2_rgb;
  std::optional<double> bkaj1_cie_L;
  std::optional<double> bkaj2_cie_L;
  double rel_luma_delta = 0.0;
  double srgb_distance = 0.0;
  bool contrast_ok = false;
  double outer_mm = 20.0;
  double inner_mm = 12.0;
  double outer_px = 0.0;
  double inner_px = 0.0;
};

struct SymbolSizeCheckResult {
  bool svg_exists = false;
  std::filesystem::path svg_path;
  bool chblk_found = false;
  bool outlw_found = false;
  CalibrationRgb chblk_rgb;
  CalibrationRgb outlw_rgb;
  double size_mm = 5.0;
  double size_px = 0.0;
  double diagonal_mm = 0.64;
  double diagonal_px = 2.0;  // S-98 §19.6.2 minimum 2 px floor
};

struct DisplayCalibrationReport {
  std::string product_id;
  std::string pc_version;
  std::string palette_name;
  std::filesystem::path color_profile_path;
  double dpi = 96.0;
  std::vector<ColourDiffSquareResult> squares;
  int distinguishable_count = 0;
  BlackLevelCheckResult blkadj;
  SymbolSizeCheckResult chksym;
  bool all_checks_ok = false;
};

// S-98 §19.6.2 exact 20-square Colour Differentiation Test Diagram matrix.
const std::vector<ColourDiffSquareSpec>& colour_differentiation_squares();

// Pure C++17 namespace-tolerant ColorProfiles/colorProfile.xml loader.
bool load_color_profile(const std::filesystem::path& xml_path,
                        ColorProfile& out,
                        LoadError* err = nullptr);

// Resolve ColorProfiles/colorProfile.xml under a Portrayal Catalogue root.
bool load_color_profile_for_pc(const std::filesystem::path& pc_root,
                               ColorProfile& out,
                               LoadError* err = nullptr);

// Evaluate all 20 S-98 §19.6.2 squares, BLKADJ01 black-level contrast, and
// CHKSYM01 physical size check at the given DPI (read-only; never alters
// global mm_to_px or catalogues/).
bool build_display_calibration_report(const std::filesystem::path& pc_root,
                                      const std::string& palette_name,
                                      double dpi,
                                      DisplayCalibrationReport& out,
                                      LoadError* err = nullptr);

// Deterministic human-readable text report for CLI --dump-calibration & panel.
std::string format_display_calibration_text(
    const DisplayCalibrationReport& report);

}  // namespace s100
