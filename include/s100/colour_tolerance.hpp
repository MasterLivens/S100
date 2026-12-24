#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace s100 {

enum class ColourTolerancePalette : std::uint8_t {
  Day = 1,
  Dusk = 2,
  Night = 3  // §19.3.6.1 Note: L*u*v* tolerances Not Applicable
};

enum class CalibrationTestMethod : std::uint8_t {
  IntegratedSystem = 1,   // Δ(u*, v*) <= 16.0
  IndependentMonitor = 2  // Δ(u*, v*) <= 8.0
};

enum class PairwiseExemptionReason : std::uint8_t {
  None = 0,
  Table7 = 1,
  TabularDeltaEBelow20 = 2
};

enum class ColourToleranceVerdict : std::uint8_t {
  Pass = 1,
  Fail = 2,
  NotApplicableNight = 3
};

struct CieXyL {
  double x{0.0};
  double y{0.0};
  double L{0.0};  // cd/m^2 (Y = L)
};

struct CieLuv {
  double L_star{0.0};
  double u_star{0.0};
  double v_star{0.0};
  double u_prime{0.0};
  double v_prime{0.0};
};

struct Table7ExceptionPair {
  const char* token_a{""};
  const char* token_b{""};
  double tabular_delta_e_ref{0.0};
};

struct ColourSampleSpec {
  std::string token;
  CieXyL defined;
  CieXyL measured;
  bool is_black{false};  // True if explicit or defined.L == 0.0 or token == "CHBLK"
};

struct ColourToleranceScenario {
  ColourTolerancePalette palette{ColourTolerancePalette::Day};
  CalibrationTestMethod method{CalibrationTestMethod::IntegratedSystem};
  std::string display_id;
  std::string white_ref_token;     // Optional; auto-selects max defined.L token when empty
  std::string color_profile_path;  // Optional read-only S-101 colorProfile.xml path
  std::vector<ColourSampleSpec> samples;
};

struct TokenToleranceResult {
  std::string token;
  bool is_black{false};
  CieLuv defined_luv;
  CieLuv measured_luv;
  double delta_uv{0.0};
  double delta_e{0.0};
  double luminance_error_pct{0.0};  // For non-black tokens
  double max_delta_uv_allowed{16.0};
  bool chroma_pass{true};
  bool luminance_pass{true};
  bool overall_pass{true};
};

struct PairwiseDeltaEResult {
  std::string token_a;
  std::string token_b;
  double tabular_delta_e{0.0};
  double measured_delta_e{0.0};
  PairwiseExemptionReason exemption{PairwiseExemptionReason::None};
  bool pass{true};
};

struct ColourToleranceReport {
  ColourTolerancePalette palette{ColourTolerancePalette::Day};
  CalibrationTestMethod method{CalibrationTestMethod::IntegratedSystem};
  std::string display_id;
  std::string white_ref_token;
  CieXyL white_ref_defined;
  double max_delta_uv_allowed{16.0};
  bool night_not_applicable{false};
  ColourToleranceVerdict verdict{ColourToleranceVerdict::Pass};
  std::vector<TokenToleranceResult> token_results;
  std::vector<PairwiseDeltaEResult> pairwise_results;
  std::size_t token_pass_count{0};
  std::size_t token_fail_count{0};
  std::size_t pairwise_pass_count{0};
  std::size_t pairwise_fail_count{0};
  std::size_t pairwise_exempt_count{0};
  double worst_delta_uv{0.0};
  double worst_luminance_error_pct{0.0};
  double min_tested_pairwise_delta_e{0.0};  // 0 if no non-exempt pair
  bool has_tested_pairwise{false};
};

// Validates CIE xyL coordinates (denominator -2x + 12y + 3 > 0, x>=0, y>=0, L>=0).
bool cie_xyl_to_uv_prime(const CieXyL& xyl, double* u_prime, double* v_prime);
std::optional<CieLuv> cie_xyl_to_luv(const CieXyL& xyl, const CieXyL& white_ref);
double cie_luv_delta_uv(const CieLuv& a, const CieLuv& b);
double cie_luv_delta_e(const CieLuv& a, const CieLuv& b);

// S-98 Table 7 tolerance exceptions (symmetric lookup).
const std::vector<Table7ExceptionPair>& table7_tolerance_exceptions();
bool is_table7_exception_pair(const std::string& token_a, const std::string& token_b);

// Read-only loader for S-101 ColorProfiles/colorProfile.xml palette defined CIE xyL entries.
bool load_s101_color_profile_defined_xyl(const std::filesystem::path& xml_path,
                                         ColourTolerancePalette palette,
                                         std::vector<ColourSampleSpec>* out_samples,
                                         std::string* error = nullptr);

// Evaluates S-98 §19.3.6.1 tolerances & §19.3.6.2 instrumental calibration verification.
bool evaluate_colour_tolerance(const ColourToleranceScenario& scenario,
                               ColourToleranceReport* out,
                               std::string* error = nullptr);

// Zero-dependency UTF-8 INI loader for [meta] and [sample].
bool parse_colour_tolerance_spec_text(const std::string& text,
                                      ColourToleranceScenario* out,
                                      std::string* error = nullptr);
bool load_colour_tolerance_spec_file(const std::filesystem::path& path,
                                     ColourToleranceScenario* out,
                                     std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-colour-tolerance & CTest.
std::string format_colour_tolerance_text(const ColourToleranceReport& report);

}  // namespace s100
