#include "s100/colour_tolerance.hpp"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

#define CHECK(cond)                                                              \
  do {                                                                           \
    if (!(cond)) {                                                               \
      std::cerr << "CHECK failed at " << __FILE__ << ":" << __LINE__ << ": "     \
                << #cond << "\n";                                                \
      std::exit(1);                                                              \
    }                                                                            \
  } while (0)

namespace {

std::filesystem::path find_s101_color_profile() {
  if (const char* env = std::getenv("S100_CATALOGUES_DIR")) {
    const auto p = std::filesystem::path(env) / "S-101/PC_2.0.0/ColorProfiles/colorProfile.xml";
    if (std::filesystem::exists(p)) return p;
  }
  const char* candidates[] = {
      "catalogues/S-101/PC_2.0.0/ColorProfiles/colorProfile.xml",
      "../catalogues/S-101/PC_2.0.0/ColorProfiles/colorProfile.xml",
      "../../catalogues/S-101/PC_2.0.0/ColorProfiles/colorProfile.xml",
  };
  for (const char* c : candidates) {
    const auto p = std::filesystem::path(c);
    if (std::filesystem::exists(p)) return p;
  }
  return {};
}

void test_xyl_to_luv_and_white_ref() {
  const s100::CieXyL white{0.28, 0.31, 80.0};
  double u0 = 0.0, v0 = 0.0;
  CHECK(s100::cie_xyl_to_uv_prime(white, &u0, &v0));
  const double denom = -2.0 * 0.28 + 12.0 * 0.31 + 3.0;
  CHECK(std::abs(u0 - (4.0 * 0.28 / denom)) < 1e-12);
  CHECK(std::abs(v0 - (9.0 * 0.31 / denom)) < 1e-12);

  const auto luv_w = s100::cie_xyl_to_luv(white, white);
  CHECK(luv_w.has_value());
  CHECK(std::abs(luv_w->L_star - 100.0) < 1e-9);
  CHECK(std::abs(luv_w->u_star) < 1e-9);
  CHECK(std::abs(luv_w->v_star) < 1e-9);

  // Black (L=0) -> L*=0, u*=0, v*=0.
  const auto luv_b = s100::cie_xyl_to_luv({0.28, 0.31, 0.0}, white);
  CHECK(luv_b.has_value());
  CHECK(std::abs(luv_b->L_star) < 1e-9);
  CHECK(std::abs(luv_b->u_star) < 1e-9);
  CHECK(std::abs(luv_b->v_star) < 1e-9);

  // Invalid denominator (-2x + 12y + 3 <= 0) and negative values rejected.
  CHECK(!s100::cie_xyl_to_uv_prime({2.0, 0.0, 10.0}, &u0, &v0));
  CHECK(!s100::cie_xyl_to_uv_prime({-0.1, 0.3, 10.0}, &u0, &v0));
  CHECK(!s100::cie_xyl_to_uv_prime({0.3, 0.3, -1.0}, &u0, &v0));

  // Auto vs explicit white_ref_token.
  s100::ColourToleranceScenario sc;
  sc.samples.push_back({"NODTA", {0.28, 0.31, 40.0}, {0.28, 0.31, 40.0}, false});
  sc.samples.push_back({"CHWHT", {0.28, 0.31, 80.0}, {0.28, 0.31, 80.0}, false});
  s100::ColourToleranceReport rep;
  std::string err;
  CHECK(s100::evaluate_colour_tolerance(sc, &rep, &err));
  CHECK(rep.white_ref_token == "CHWHT");
  CHECK(std::abs(rep.white_ref_defined.L - 80.0) < 1e-9);

  sc.white_ref_token = "NODTA";
  CHECK(s100::evaluate_colour_tolerance(sc, &rep, &err));
  CHECK(rep.white_ref_token == "NODTA");

  sc.white_ref_token = "MISSING";
  CHECK(!s100::evaluate_colour_tolerance(sc, &rep, &err));
}

void test_table7_and_pairwise_delta_e() {
  // All 4 Table 7 groups must be symmetric.
  CHECK(s100::table7_tolerance_exceptions().size() == 8);
  CHECK(s100::is_table7_exception_pair("DEPMD", "CHWHT"));
  CHECK(s100::is_table7_exception_pair("CHWHT", "DEPMD"));
  CHECK(s100::is_table7_exception_pair("DEPMD", "DEPDW"));
  CHECK(s100::is_table7_exception_pair("DEPMD", "UIBCK"));
  CHECK(s100::is_table7_exception_pair("CHBRN", "ADINF"));
  CHECK(s100::is_table7_exception_pair("ADINF", "CHBRN"));
  CHECK(s100::is_table7_exception_pair("DEPMS", "DEPVS"));
  CHECK(s100::is_table7_exception_pair("DEPMS", "UIAFD"));
  CHECK(s100::is_table7_exception_pair("DEPMD", "CHGRF"));
  CHECK(s100::is_table7_exception_pair("DEPMD", "NODTA"));
  CHECK(!s100::is_table7_exception_pair("CHRED", "CHGRN"));

  // Non-exempt pair with tabular ΔE* >= 20: measured ΔE* < 10 fails, >= 10 passes.
  s100::ColourToleranceScenario sc;
  sc.samples.push_back({"CHWHT", {0.28, 0.31, 80.0}, {0.28, 0.31, 80.0}, false});
  // Pair A & B with tabular ΔE* > 20, but measured collapses to near-identical (< 10).
  sc.samples.push_back({"TOKA", {0.28, 0.31, 50.0}, {0.28, 0.31, 45.0}, false});
  sc.samples.push_back({"TOKB", {0.28, 0.31, 20.0}, {0.28, 0.31, 42.0}, false});
  // Pair C & D with tabular ΔE* < 20 -> exempt even if measured ΔE* < 10.
  sc.samples.push_back({"TOKC", {0.28, 0.31, 60.0}, {0.28, 0.31, 59.0}, false});
  sc.samples.push_back({"TOKD", {0.28, 0.31, 55.0}, {0.28, 0.31, 58.0}, false});

  s100::ColourToleranceReport rep;
  std::string err;
  CHECK(s100::evaluate_colour_tolerance(sc, &rep, &err));
  CHECK(rep.verdict == s100::ColourToleranceVerdict::Fail);
  CHECK(rep.pairwise_fail_count >= 1);
  CHECK(rep.pairwise_exempt_count >= 1);

  bool saw_ab_fail = false;
  bool saw_cd_exempt = false;
  for (const auto& p : rep.pairwise_results) {
    if ((p.token_a == "TOKA" && p.token_b == "TOKB") && !p.pass) saw_ab_fail = true;
    if ((p.token_a == "TOKC" && p.token_b == "TOKD") &&
        p.exemption == s100::PairwiseExemptionReason::TabularDeltaEBelow20 && p.pass) {
      saw_cd_exempt = true;
    }
  }
  CHECK(saw_ab_fail);
  CHECK(saw_cd_exempt);
}

void test_integrated_vs_independent_chroma_boundary() {
  // Construct a sample whose measured chroma shift Δ(u*, v*) is ~11-12 (passes Integrated <=16, fails Independent <=8).
  s100::ColourToleranceScenario sc;
  sc.samples.push_back({"CHWHT", {0.28, 0.31, 80.0}, {0.28, 0.31, 80.0}, false});
  sc.samples.push_back({"CHRED", {0.48, 0.30, 40.0}, {0.495, 0.30, 40.0}, false});

  s100::ColourToleranceReport rep_int, rep_ind;
  std::string err;
  sc.method = s100::CalibrationTestMethod::IntegratedSystem;
  CHECK(s100::evaluate_colour_tolerance(sc, &rep_int, &err));
  const double duv = rep_int.token_results[1].delta_uv;
  CHECK(duv > 8.0 && duv < 16.0);
  CHECK(rep_int.verdict == s100::ColourToleranceVerdict::Pass);

  sc.method = s100::CalibrationTestMethod::IndependentMonitor;
  CHECK(s100::evaluate_colour_tolerance(sc, &rep_ind, &err));
  CHECK(rep_ind.verdict == s100::ColourToleranceVerdict::Fail);
  CHECK(!rep_ind.token_results[1].chroma_pass);
}

void test_luminance_20pct_and_black_052_and_night() {
  // Non-black ±20% & Black <= 0.52 pass.
  {
    s100::ColourToleranceScenario sc;
    sc.samples.push_back({"CHWHT", {0.28, 0.31, 80.0}, {0.28, 0.31, 80.0}, false});
    sc.samples.push_back({"NODTA", {0.28, 0.31, 40.0}, {0.28, 0.31, 48.0}, false});  // +20% exact
    sc.samples.push_back({"CHBLK", {0.28, 0.31, 0.0}, {0.28, 0.31, 0.52}, true});    // 0.52 exact
    s100::ColourToleranceReport rep;
    std::string err;
    CHECK(s100::evaluate_colour_tolerance(sc, &rep, &err));
    CHECK(rep.verdict == s100::ColourToleranceVerdict::Pass);
  }

  // Black 0.53 fails; +21% non-black fails.
  {
    s100::ColourToleranceScenario sc;
    sc.samples.push_back({"CHWHT", {0.28, 0.31, 80.0}, {0.28, 0.31, 80.0}, false});
    sc.samples.push_back({"NODTA", {0.28, 0.31, 40.0}, {0.28, 0.31, 48.5}, false});  // >20%
    sc.samples.push_back({"CHBLK", {0.28, 0.31, 0.0}, {0.28, 0.31, 0.53}, true});    // >0.52
    s100::ColourToleranceReport rep;
    std::string err;
    CHECK(s100::evaluate_colour_tolerance(sc, &rep, &err));
    CHECK(rep.verdict == s100::ColourToleranceVerdict::Fail);
    CHECK(rep.token_fail_count == 2);

    // Night palette -> NotApplicableNight exemption (no false fail).
    sc.palette = s100::ColourTolerancePalette::Night;
    CHECK(s100::evaluate_colour_tolerance(sc, &rep, &err));
    CHECK(rep.night_not_applicable);
    CHECK(rep.verdict == s100::ColourToleranceVerdict::NotApplicableNight);
  }
}

void test_real_s101_color_profile_readonly() {
  const auto xml_path = find_s101_color_profile();
  CHECK(!xml_path.empty());

  s100::ColourToleranceScenario sc;
  sc.palette = s100::ColourTolerancePalette::Day;
  sc.method = s100::CalibrationTestMethod::IndependentMonitor;
  sc.color_profile_path = xml_path.string();

  s100::ColourToleranceReport rep;
  std::string err;
  CHECK(s100::evaluate_colour_tolerance(sc, &rep, &err));
  CHECK(rep.token_results.size() >= 60);
  CHECK(rep.verdict == s100::ColourToleranceVerdict::Pass);
  CHECK(rep.token_fail_count == 0);
  CHECK(rep.pairwise_fail_count == 0);
  CHECK(rep.pairwise_exempt_count > 0);
  CHECK(rep.worst_delta_uv < 1e-9);
}

void test_ini_parse_and_determinism() {
  const std::string ini = R"(
[meta]
palette = Day
method = integrated
display_id = BRIDGE_ECDIS_01
white_ref_token = CHWHT

[sample]
token = CHWHT
defined_x = 0.28
defined_y = 0.31
defined_L = 80.0
measured_x = 0.28
measured_y = 0.31
measured_L = 80.0

[sample]
token = CHRED
defined_x = 0.48
defined_y = 0.30
defined_L = 40.0
measured_x = 0.485
measured_y = 0.30
measured_L = 42.0
)";

  s100::ColourToleranceScenario sc;
  std::string err;
  CHECK(s100::parse_colour_tolerance_spec_text(ini, &sc, &err));
  s100::ColourToleranceReport r1, r2;
  CHECK(s100::evaluate_colour_tolerance(sc, &r1, &err));
  CHECK(s100::evaluate_colour_tolerance(sc, &r2, &err));
  const std::string t1 = s100::format_colour_tolerance_text(r1);
  const std::string t2 = s100::format_colour_tolerance_text(r2);
  CHECK(t1 == t2);
  CHECK(t1.find("BRIDGE_ECDIS_01") != std::string::npos);
  CHECK(t1.find("PASS") != std::string::npos);

  // Malformed INI rejected.
  s100::ColourToleranceScenario bad;
  CHECK(!s100::parse_colour_tolerance_spec_text("[unknown]\na=1\n", &bad, &err));
  CHECK(!s100::parse_colour_tolerance_spec_text("[meta]\npalette=Sunset\n", &bad, &err));
  CHECK(!s100::parse_colour_tolerance_spec_text("[meta]\npalette=Day\n", &bad, &err));
}

}  // namespace

int main() {
  test_xyl_to_luv_and_white_ref();
  test_table7_and_pairwise_delta_e();
  test_integrated_vs_independent_chroma_boundary();
  test_luminance_20pct_and_black_052_and_night();
  test_real_s101_color_profile_readonly();
  test_ini_parse_and_determinism();
  std::cout << "s100_colour_tolerance: ALL CHECKS PASSED\n";
  return 0;
}
