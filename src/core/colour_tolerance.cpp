#include "s100/colour_tolerance.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <unordered_map>

namespace s100 {

namespace {

std::string trim(const std::string& s) {
  std::size_t b = 0;
  while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  std::size_t e = s.size();
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

std::string to_lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::string to_upper(std::string s) {
  for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}

bool parse_double(const std::string& v, double* out) {
  const std::string tv = trim(v);
  if (tv.empty()) return false;
  char* end = nullptr;
  const double val = std::strtod(tv.c_str(), &end);
  if (end == tv.c_str() || *end != '\0' || !std::isfinite(val)) return false;
  *out = val;
  return true;
}

bool parse_bool(const std::string& v, bool* out) {
  const std::string lv = to_lower(trim(v));
  if (lv == "1" || lv == "true" || lv == "yes" || lv == "on") {
    *out = true;
    return true;
  }
  if (lv == "0" || lv == "false" || lv == "no" || lv == "off") {
    *out = false;
    return true;
  }
  return false;
}

const char* palette_name_str(ColourTolerancePalette p) {
  switch (p) {
    case ColourTolerancePalette::Day: return "Day";
    case ColourTolerancePalette::Dusk: return "Dusk";
    case ColourTolerancePalette::Night: return "Night";
  }
  return "Day";
}

const char* method_str(CalibrationTestMethod m) {
  switch (m) {
    case CalibrationTestMethod::IntegratedSystem: return "Integrated (<=16)";
    case CalibrationTestMethod::IndependentMonitor: return "Independent (<=8)";
  }
  return "Integrated (<=16)";
}

const char* verdict_str(ColourToleranceVerdict v) {
  switch (v) {
    case ColourToleranceVerdict::Pass: return "PASS";
    case ColourToleranceVerdict::Fail: return "FAIL";
    case ColourToleranceVerdict::NotApplicableNight: return "N/A (Night)";
  }
  return "FAIL";
}

const char* exemption_str(PairwiseExemptionReason r) {
  switch (r) {
    case PairwiseExemptionReason::None: return "NONE";
    case PairwiseExemptionReason::Table7: return "TABLE_7";
    case PairwiseExemptionReason::TabularDeltaEBelow20: return "TAB_DE_LT_20";
  }
  return "NONE";
}

bool extract_tag_value(const std::string& block, const std::string& tag, std::string* out) {
  const std::string open = "<" + tag + ">";
  const std::string close = "</" + tag + ">";
  const std::size_t p0 = block.find(open);
  if (p0 == std::string::npos) return false;
  const std::size_t v0 = p0 + open.size();
  const std::size_t p1 = block.find(close, v0);
  if (p1 == std::string::npos) return false;
  *out = trim(block.substr(v0, p1 - v0));
  return true;
}

}  // namespace

bool cie_xyl_to_uv_prime(const CieXyL& xyl, double* u_prime, double* v_prime) {
  if (!u_prime || !v_prime) return false;
  if (!std::isfinite(xyl.x) || !std::isfinite(xyl.y) || !std::isfinite(xyl.L)) return false;
  if (xyl.x < 0.0 || xyl.y < 0.0 || xyl.L < 0.0) return false;
  const double denom = -2.0 * xyl.x + 12.0 * xyl.y + 3.0;
  if (!(denom > 0.0)) return false;
  *u_prime = (4.0 * xyl.x) / denom;
  *v_prime = (9.0 * xyl.y) / denom;
  return std::isfinite(*u_prime) && std::isfinite(*v_prime);
}

std::optional<CieLuv> cie_xyl_to_luv(const CieXyL& xyl, const CieXyL& white_ref) {
  if (!(white_ref.L > 0.0)) return std::nullopt;
  double u_p = 0.0, v_p = 0.0;
  double u0_p = 0.0, v0_p = 0.0;
  if (!cie_xyl_to_uv_prime(xyl, &u_p, &v_p)) return std::nullopt;
  if (!cie_xyl_to_uv_prime(white_ref, &u0_p, &v0_p)) return std::nullopt;

  constexpr double kEps = 216.0 / 24389.0;
  constexpr double kKappa = 24389.0 / 27.0;

  double L_star = 0.0;
  if (xyl.L > 0.0) {
    const double yr = xyl.L / white_ref.L;
    if (yr > kEps) {
      L_star = 116.0 * std::cbrt(yr) - 16.0;
    } else {
      L_star = kKappa * yr;
    }
  }

  CieLuv out;
  out.L_star = L_star;
  out.u_prime = u_p;
  out.v_prime = v_p;
  out.u_star = 13.0 * L_star * (u_p - u0_p);
  out.v_star = 13.0 * L_star * (v_p - v0_p);
  return out;
}

double cie_luv_delta_uv(const CieLuv& a, const CieLuv& b) {
  return std::hypot(a.u_star - b.u_star, a.v_star - b.v_star);
}

double cie_luv_delta_e(const CieLuv& a, const CieLuv& b) {
  const double dL = a.L_star - b.L_star;
  const double du = a.u_star - b.u_star;
  const double dv = a.v_star - b.v_star;
  return std::sqrt(dL * dL + du * du + dv * dv);
}

const std::vector<Table7ExceptionPair>& table7_tolerance_exceptions() {
  static const std::vector<Table7ExceptionPair> kExceptions = {
      {"DEPMD", "CHWHT", 11.0},
      {"DEPMD", "DEPDW", 11.0},
      {"DEPMD", "UIBCK", 11.0},
      {"CHBRN", "ADINF", 14.0},
      {"DEPMS", "DEPVS", 17.0},
      {"DEPMS", "UIAFD", 17.0},
      {"DEPMD", "CHGRF", 18.0},
      {"DEPMD", "NODTA", 18.0},
  };
  return kExceptions;
}

bool is_table7_exception_pair(const std::string& token_a, const std::string& token_b) {
  const std::string a = to_upper(trim(token_a));
  const std::string b = to_upper(trim(token_b));
  for (const auto& ex : table7_tolerance_exceptions()) {
    if ((a == ex.token_a && b == ex.token_b) || (a == ex.token_b && b == ex.token_a)) {
      return true;
    }
  }
  return false;
}

bool load_s101_color_profile_defined_xyl(const std::filesystem::path& xml_path,
                                         ColourTolerancePalette palette,
                                         std::vector<ColourSampleSpec>* out_samples,
                                         std::string* error) {
  if (!out_samples) {
    if (error) *error = "null out_samples pointer";
    return false;
  }
  std::ifstream ifs(xml_path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "cannot open S-101 colorProfile.xml: " + xml_path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  const std::string xml = oss.str();

  const std::string pal_marker = std::string("<palette name=\"") + palette_name_str(palette) + "\"";
  const std::size_t pal_start = xml.find(pal_marker);
  if (pal_start == std::string::npos) {
    if (error) *error = std::string("palette '") + palette_name_str(palette) + "' not found in " + xml_path.string();
    return false;
  }
  const std::size_t pal_end = xml.find("</palette>", pal_start);
  if (pal_end == std::string::npos) {
    if (error) *error = "unterminated <palette> element in " + xml_path.string();
    return false;
  }

  const std::string pal_block = xml.substr(pal_start, pal_end - pal_start);
  std::vector<ColourSampleSpec> parsed;
  std::size_t pos = 0;
  while (true) {
    const std::size_t item_start = pal_block.find("<item ", pos);
    if (item_start == std::string::npos) break;
    const std::size_t item_end = pal_block.find("</item>", item_start);
    if (item_end == std::string::npos) break;
    const std::string item_block = pal_block.substr(item_start, item_end - item_start);
    pos = item_end + 7;

    const std::size_t tok_pos = item_block.find("token=\"");
    if (tok_pos == std::string::npos) continue;
    const std::size_t tok_v0 = tok_pos + 7;
    const std::size_t tok_v1 = item_block.find('"', tok_v0);
    if (tok_v1 == std::string::npos) continue;
    const std::string token = item_block.substr(tok_v0, tok_v1 - tok_v0);

    std::string sx, sy, sL;
    if (!extract_tag_value(item_block, "x", &sx) ||
        !extract_tag_value(item_block, "y", &sy) ||
        !extract_tag_value(item_block, "L", &sL)) {
      continue;
    }
    CieXyL xyl;
    if (!parse_double(sx, &xyl.x) || !parse_double(sy, &xyl.y) || !parse_double(sL, &xyl.L)) {
      if (error) *error = "invalid xyL numeric value for token " + token;
      return false;
    }
    ColourSampleSpec s;
    s.token = token;
    s.defined = xyl;
    s.measured = xyl;
    s.is_black = (xyl.L == 0.0 || to_upper(token) == "CHBLK");
    parsed.push_back(std::move(s));
  }

  if (parsed.empty()) {
    if (error) *error = "no xyL entries found in palette " + std::string(palette_name_str(palette));
    return false;
  }

  *out_samples = std::move(parsed);
  return true;
}

bool evaluate_colour_tolerance(const ColourToleranceScenario& scenario,
                               ColourToleranceReport* out,
                               std::string* error) {
  if (!out) {
    if (error) *error = "null output report pointer";
    return false;
  }

  std::vector<ColourSampleSpec> samples;
  if (!scenario.color_profile_path.empty()) {
    if (!load_s101_color_profile_defined_xyl(std::filesystem::path(scenario.color_profile_path),
                                             scenario.palette, &samples, error)) {
      return false;
    }
    std::unordered_map<std::string, std::size_t> idx_by_token;
    for (std::size_t i = 0; i < samples.size(); ++i) {
      idx_by_token[to_upper(samples[i].token)] = i;
    }
    for (const auto& ov : scenario.samples) {
      const std::string key = to_upper(ov.token);
      auto it = idx_by_token.find(key);
      if (it != idx_by_token.end()) {
        samples[it->second].measured = ov.measured;
        if (ov.defined.x > 0.0 || ov.defined.y > 0.0 || ov.defined.L > 0.0) {
          samples[it->second].defined = ov.defined;
        }
        if (ov.is_black) samples[it->second].is_black = true;
      } else {
        idx_by_token[key] = samples.size();
        samples.push_back(ov);
      }
    }
  } else {
    samples = scenario.samples;
  }

  if (samples.empty()) {
    if (error) *error = "scenario has no colour samples";
    return false;
  }

  // Select white reference (brightest defined token in the palette, never display white).
  std::size_t white_idx = samples.size();
  if (!scenario.white_ref_token.empty()) {
    const std::string want = to_upper(trim(scenario.white_ref_token));
    for (std::size_t i = 0; i < samples.size(); ++i) {
      if (to_upper(samples[i].token) == want) {
        white_idx = i;
        break;
      }
    }
    if (white_idx == samples.size()) {
      if (error) *error = "white_ref_token '" + scenario.white_ref_token + "' not found in samples";
      return false;
    }
    if (!(samples[white_idx].defined.L > 0.0)) {
      if (error) *error = "white_ref_token '" + scenario.white_ref_token + "' must have defined.L > 0";
      return false;
    }
  } else {
    auto white_pref = [](const std::string& tok) -> int {
      const std::string u = to_upper(tok);
      if (u == "CHWHT") return 3;
      if (u == "DEPDW") return 2;
      if (u == "UIBCK") return 1;
      return 0;
    };
    for (std::size_t i = 0; i < samples.size(); ++i) {
      if (white_idx == samples.size() ||
          samples[i].defined.L > samples[white_idx].defined.L + 1e-9 ||
          (std::abs(samples[i].defined.L - samples[white_idx].defined.L) <= 1e-9 &&
           white_pref(samples[i].token) > white_pref(samples[white_idx].token))) {
        white_idx = i;
      }
    }
    if (white_idx == samples.size() || !(samples[white_idx].defined.L > 0.0)) {
      if (error) *error = "cannot determine white reference: no sample with defined.L > 0";
      return false;
    }
  }

  ColourToleranceReport rep;
  rep.palette = scenario.palette;
  rep.method = scenario.method;
  rep.display_id = scenario.display_id.empty() ? "ECDIS_DISPLAY" : scenario.display_id;
  rep.white_ref_token = samples[white_idx].token;
  rep.white_ref_defined = samples[white_idx].defined;
  rep.max_delta_uv_allowed =
      (scenario.method == CalibrationTestMethod::IntegratedSystem) ? 16.0 : 8.0;

  rep.token_results.reserve(samples.size());
  for (const auto& s : samples) {
    const auto def_luv = cie_xyl_to_luv(s.defined, rep.white_ref_defined);
    if (!def_luv.has_value()) {
      if (error) *error = "invalid defined CIE xyL for token '" + s.token + "'";
      return false;
    }
    const auto meas_luv = cie_xyl_to_luv(s.measured, rep.white_ref_defined);
    if (!meas_luv.has_value()) {
      if (error) *error = "invalid measured CIE xyL for token '" + s.token + "'";
      return false;
    }

    TokenToleranceResult tr;
    tr.token = s.token;
    tr.is_black = s.is_black || (s.defined.L == 0.0) || (to_upper(s.token) == "CHBLK");
    tr.defined_luv = *def_luv;
    tr.measured_luv = *meas_luv;
    tr.delta_uv = cie_luv_delta_uv(tr.defined_luv, tr.measured_luv);
    tr.delta_e = cie_luv_delta_e(tr.defined_luv, tr.measured_luv);
    tr.max_delta_uv_allowed = rep.max_delta_uv_allowed;
    tr.chroma_pass = (tr.delta_uv <= rep.max_delta_uv_allowed + 1e-9);

    if (tr.is_black) {
      tr.luminance_pass = (s.measured.L <= 0.52 + 1e-9);
      tr.luminance_error_pct =
          (s.defined.L > 0.0) ? (std::abs(s.measured.L - s.defined.L) / s.defined.L * 100.0) : 0.0;
    } else {
      tr.luminance_error_pct = std::abs(s.measured.L - s.defined.L) / s.defined.L * 100.0;
      tr.luminance_pass = (std::abs(s.measured.L - s.defined.L) <= 0.20 * s.defined.L + 1e-9);
    }
    tr.overall_pass = tr.chroma_pass && tr.luminance_pass;

    if (tr.delta_uv > rep.worst_delta_uv) rep.worst_delta_uv = tr.delta_uv;
    if (!tr.is_black && tr.luminance_error_pct > rep.worst_luminance_error_pct) {
      rep.worst_luminance_error_pct = tr.luminance_error_pct;
    }
    if (tr.overall_pass) {
      ++rep.token_pass_count;
    } else {
      ++rep.token_fail_count;
    }
    rep.token_results.push_back(std::move(tr));
  }

  // Pairwise ΔE* >= 10.0 check (with Table 7 & tabular ΔE* < 20.0 exemptions).
  const std::size_t n = rep.token_results.size();
  for (std::size_t i = 0; i < n; ++i) {
    for (std::size_t j = i + 1; j < n; ++j) {
      PairwiseDeltaEResult pr;
      pr.token_a = rep.token_results[i].token;
      pr.token_b = rep.token_results[j].token;
      pr.tabular_delta_e =
          cie_luv_delta_e(rep.token_results[i].defined_luv, rep.token_results[j].defined_luv);
      pr.measured_delta_e =
          cie_luv_delta_e(rep.token_results[i].measured_luv, rep.token_results[j].measured_luv);

      if (is_table7_exception_pair(pr.token_a, pr.token_b)) {
        pr.exemption = PairwiseExemptionReason::Table7;
        pr.pass = true;
        ++rep.pairwise_exempt_count;
      } else if (pr.tabular_delta_e < 20.0 - 1e-9) {
        pr.exemption = PairwiseExemptionReason::TabularDeltaEBelow20;
        pr.pass = true;
        ++rep.pairwise_exempt_count;
      } else {
        pr.exemption = PairwiseExemptionReason::None;
        pr.pass = (pr.measured_delta_e >= 10.0 - 1e-9);
        if (!rep.has_tested_pairwise || pr.measured_delta_e < rep.min_tested_pairwise_delta_e) {
          rep.min_tested_pairwise_delta_e = pr.measured_delta_e;
          rep.has_tested_pairwise = true;
        }
        if (pr.pass) {
          ++rep.pairwise_pass_count;
        } else {
          ++rep.pairwise_fail_count;
        }
      }
      rep.pairwise_results.push_back(std::move(pr));
    }
  }

  if (scenario.palette == ColourTolerancePalette::Night) {
    rep.night_not_applicable = true;
    rep.verdict = ColourToleranceVerdict::NotApplicableNight;
  } else {
    rep.night_not_applicable = false;
    rep.verdict = (rep.token_fail_count == 0 && rep.pairwise_fail_count == 0)
                      ? ColourToleranceVerdict::Pass
                      : ColourToleranceVerdict::Fail;
  }

  *out = std::move(rep);
  return true;
}

bool parse_colour_tolerance_spec_text(const std::string& text,
                                      ColourToleranceScenario* out,
                                      std::string* error) {
  if (!out) {
    if (error) *error = "null output scenario pointer";
    return false;
  }
  ColourToleranceScenario sc;
  std::string section;
  std::istringstream iss(text);
  std::string raw_line;
  int line_no = 0;

  while (std::getline(iss, raw_line)) {
    ++line_no;
    if (line_no == 1 && raw_line.size() >= 3 &&
        static_cast<unsigned char>(raw_line[0]) == 0xEF &&
        static_cast<unsigned char>(raw_line[1]) == 0xBB &&
        static_cast<unsigned char>(raw_line[2]) == 0xBF) {
      raw_line.erase(0, 3);
    }
    const std::string line = trim(raw_line);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      section = to_lower(trim(line.substr(1, line.size() - 2)));
      if (section == "meta") {
        // OK
      } else if (section == "sample") {
        sc.samples.emplace_back();
      } else {
        if (error) {
          *error = "line " + std::to_string(line_no) + ": unknown section [" + section + "]";
        }
        return false;
      }
      continue;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos || section.empty()) {
      if (error) *error = "line " + std::to_string(line_no) + ": malformed key=value";
      return false;
    }
    const std::string key = to_lower(trim(line.substr(0, eq)));
    const std::string val = trim(line.substr(eq + 1));

    auto bad_val = [&]() {
      if (error) {
        *error = "line " + std::to_string(line_no) + ": invalid value for '" + key + "'";
      }
      return false;
    };

    if (section == "meta") {
      if (key == "palette") {
        const std::string lv = to_lower(val);
        if (lv == "day") sc.palette = ColourTolerancePalette::Day;
        else if (lv == "dusk") sc.palette = ColourTolerancePalette::Dusk;
        else if (lv == "night") sc.palette = ColourTolerancePalette::Night;
        else return bad_val();
      } else if (key == "method") {
        const std::string lv = to_lower(val);
        if (lv == "integrated" || lv == "integratedsystem") {
          sc.method = CalibrationTestMethod::IntegratedSystem;
        } else if (lv == "independent" || lv == "independentmonitor") {
          sc.method = CalibrationTestMethod::IndependentMonitor;
        } else {
          return bad_val();
        }
      } else if (key == "white_ref_token") {
        sc.white_ref_token = val;
      } else if (key == "display_id") {
        sc.display_id = val;
      } else if (key == "color_profile") {
        sc.color_profile_path = val;
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown key '" + key + "'";
        return false;
      }
    } else if (section == "sample") {
      auto& s = sc.samples.back();
      if (key == "token") {
        s.token = val;
      } else if (key == "defined_x") {
        if (!parse_double(val, &s.defined.x)) return bad_val();
      } else if (key == "defined_y") {
        if (!parse_double(val, &s.defined.y)) return bad_val();
      } else if (key == "defined_l") {
        if (!parse_double(val, &s.defined.L)) return bad_val();
      } else if (key == "measured_x") {
        if (!parse_double(val, &s.measured.x)) return bad_val();
      } else if (key == "measured_y") {
        if (!parse_double(val, &s.measured.y)) return bad_val();
      } else if (key == "measured_l") {
        if (!parse_double(val, &s.measured.L)) return bad_val();
      } else if (key == "is_black") {
        if (!parse_bool(val, &s.is_black)) return bad_val();
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown key '" + key + "'";
        return false;
      }
    }
  }

  if (sc.samples.empty() && sc.color_profile_path.empty()) {
    if (error) *error = "spec must contain at least one [sample] or color_profile";
    return false;
  }

  *out = std::move(sc);
  return true;
}

bool load_colour_tolerance_spec_file(const std::filesystem::path& path,
                                     ColourToleranceScenario* out,
                                     std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "cannot open colour tolerance spec file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  if (!parse_colour_tolerance_spec_text(oss.str(), out, error)) return false;
  if (!out->color_profile_path.empty()) {
    std::filesystem::path cp(out->color_profile_path);
    if (cp.is_relative() && !std::filesystem::exists(cp)) {
      const std::filesystem::path rel = path.parent_path() / cp;
      if (std::filesystem::exists(rel)) {
        out->color_profile_path = rel.string();
      }
    }
  }
  return true;
}

std::string format_colour_tolerance_text(const ColourToleranceReport& report) {
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(2);
  oss << "S-100 Colour Conversion Tolerance Report (S-98 §19.3.6)\n";
  oss << "Display: " << report.display_id
      << " | Palette: " << palette_name_str(report.palette)
      << " | Method: " << method_str(report.method) << "\n";
  oss << "WhiteRef: " << report.white_ref_token
      << " (Y0=" << report.white_ref_defined.L << " cd/m2, x="
      << report.white_ref_defined.x << ", y=" << report.white_ref_defined.y << ")\n";
  oss << "Verdict: " << verdict_str(report.verdict)
      << " | NightNA: " << (report.night_not_applicable ? "YES" : "NO") << "\n";
  oss << "Tokens: pass=" << report.token_pass_count
      << " fail=" << report.token_fail_count
      << " | Worst d(u*,v*)=" << report.worst_delta_uv
      << " | Worst dL%=" << report.worst_luminance_error_pct << "%\n";
  oss << "Pairwise: pass=" << report.pairwise_pass_count
      << " fail=" << report.pairwise_fail_count
      << " exempt=" << report.pairwise_exempt_count;
  if (report.has_tested_pairwise) {
    oss << " | MinTested dE*=" << report.min_tested_pairwise_delta_e;
  }
  oss << "\n";

  oss << "TokenResults (" << report.token_results.size() << "):\n";
  for (const auto& t : report.token_results) {
    oss << "  - " << t.token
        << (t.is_black ? " [BLACK]" : "")
        << " | d(u*,v*)=" << t.delta_uv << "/" << t.max_delta_uv_allowed
        << " | dL%=" << t.luminance_error_pct << "%"
        << " | " << (t.overall_pass ? "PASS" : "FAIL") << "\n";
  }

  oss << "PairwiseResults (" << report.pairwise_results.size() << "):\n";
  for (const auto& p : report.pairwise_results) {
    oss << "  - " << p.token_a << "<->" << p.token_b
        << " | tab_dE*=" << p.tabular_delta_e
        << " | meas_dE*=" << p.measured_delta_e
        << " | exempt=" << exemption_str(p.exemption)
        << " | " << (p.pass ? "PASS" : "FAIL") << "\n";
  }
  return oss.str();
}

}  // namespace s100
