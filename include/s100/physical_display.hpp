#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace s100 {

enum class RedrawEventKind : std::uint8_t {
  RouteMonitoring = 1,  // Strictly < 5000 ms
  MarinerDemand = 2     // < 5000 ms, or >= 5000 ms iff mariner_informed && route_monitoring_continued
};

enum class RedrawVerdict : std::uint8_t {
  Pass = 1,
  PassWithNotice = 2,
  Fail = 3
};

struct DisplayGeometrySpec {
  std::string display_id;
  double width_mm{0.0};   // > 0
  double height_mm{0.0};  // > 0
  int width_px{0};        // > 0
  int height_px{0};       // > 0
};

struct ChksymMeasurementSpec {
  bool present{false};
  double target_mm{5.0};  // Standard 5.0 mm x 5.0 mm
  double measured_x_mm{0.0};
  double measured_y_mm{0.0};
};

struct SymbolPixelCheckSpec {
  std::string name;
  double nominal_mm{0.0};  // > 0
  double drawn_px{0.0};    // >= 0
};

struct ZoomCheckSpec {
  std::string label;
  double zoom_factor{1.0};  // > 0
  bool hold_constant_on_zoom_in{true};
  double nominal_symbol_mm{0.0};
  double observed_symbol_mm{0.0};
  double nominal_text_mm{0.0};
  double observed_text_mm{0.0};
};

struct RedrawCheckSpec {
  std::string label;
  RedrawEventKind kind{RedrawEventKind::RouteMonitoring};
  double elapsed_ms{0.0};  // >= 0
  bool mariner_informed{false};
  bool route_monitoring_continued{false};
};

struct PhysicalDisplayScenario {
  DisplayGeometrySpec display;
  ChksymMeasurementSpec chksym;
  std::vector<SymbolPixelCheckSpec> symbols;
  std::vector<ZoomCheckSpec> zooms;
  std::vector<RedrawCheckSpec> redraws;
};

struct SymbolPixelCheckResult {
  SymbolPixelCheckSpec spec;
  double min_required_px{0.0};  // nominal_mm * (864.0 / 270.0) = nominal_mm * 3.20
  bool pass{true};
};

struct ZoomCheckResult {
  ZoomCheckSpec spec;
  double expected_symbol_mm{0.0};
  double expected_text_mm{0.0};
  bool symbol_pass{true};
  bool text_pass{true};
  bool pass{true};
  std::string detail;
};

struct RedrawCheckResult {
  RedrawCheckSpec spec;
  RedrawVerdict verdict{RedrawVerdict::Pass};
  bool pass{true};
  std::string detail;
};

struct PhysicalDisplayReport {
  DisplayGeometrySpec display;
  double short_side_mm{0.0};       // s = min(width_mm, height_mm)
  double min_lines_per_mm{0.0};    // L = 864.0 / s
  double max_pixel_pitch_mm{0.0};  // s / 864.0
  double res_x_lines_per_mm{0.0};  // width_px / width_mm
  double res_y_lines_per_mm{0.0};  // height_px / height_mm
  double pitch_x_mm{0.0};          // width_mm / width_px
  double pitch_y_mm{0.0};          // height_mm / height_px
  bool size_ok{false};             // width_mm >= 270.0 && height_mm >= 270.0
  bool resolution_ok{false};       // res_x >= L && res_y >= L (with 1e-9 epsilon)
  bool chksym_checked{false};
  double chksym_err_x_px{0.0};
  double chksym_err_y_px{0.0};
  bool chksym_ok{true};            // err_x_px <= 1.0 && err_y_px <= 1.0 (with 1e-9 epsilon)
  std::vector<SymbolPixelCheckResult> symbol_results;
  std::vector<ZoomCheckResult> zoom_results;
  std::vector<RedrawCheckResult> redraw_results;
  std::size_t symbol_pass_count{0};
  std::size_t symbol_fail_count{0};
  std::size_t zoom_pass_count{0};
  std::size_t zoom_fail_count{0};
  std::size_t redraw_pass_count{0};
  std::size_t redraw_notice_count{0};
  std::size_t redraw_fail_count{0};
  bool overall_pass{false};
};

// S-98 §10.1.3 zoom effective size: never shrinks when zoom_factor <= 1.0.
double compute_zoom_effective_size(double nominal_mm,
                                   double zoom_factor,
                                   bool hold_constant_on_zoom_in);

// Evaluates S-98 §19.1 and §10.1.2-§10.1.3 physical display compliance.
bool evaluate_physical_display(const PhysicalDisplayScenario& scenario,
                               PhysicalDisplayReport* out,
                               std::string* error = nullptr);

// Zero-dependency UTF-8 INI loader for [display], [chksym], [symbol], [zoom], [redraw].
bool parse_physical_display_spec_text(const std::string& text,
                                      PhysicalDisplayScenario* out,
                                      std::string* error = nullptr);
bool load_physical_display_spec_file(const std::filesystem::path& path,
                                     PhysicalDisplayScenario* out,
                                     std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-physical-display & CTest.
std::string format_physical_display_text(const PhysicalDisplayReport& report);

}  // namespace s100
