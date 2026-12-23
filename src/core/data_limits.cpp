#include "s100/data_limits.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>
#include <utility>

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

bool valid_rect(const LimitsRect& r) {
  return std::isfinite(r.min_x) && std::isfinite(r.min_y) &&
         std::isfinite(r.max_x) && std::isfinite(r.max_y) &&
         r.max_x > r.min_x && r.max_y > r.min_y;
}

double rect_area(const LimitsRect& r) {
  if (!valid_rect(r)) return 0.0;
  return (r.max_x - r.min_x) * (r.max_y - r.min_y);
}

bool clip_rect(const LimitsRect& r, const LimitsRect& vp, LimitsRect* out) {
  if (!valid_rect(r) || !valid_rect(vp)) return false;
  const double x0 = std::max(r.min_x, vp.min_x);
  const double y0 = std::max(r.min_y, vp.min_y);
  const double x1 = std::min(r.max_x, vp.max_x);
  const double y1 = std::min(r.max_y, vp.max_y);
  if (x1 <= x0 || y1 <= y0) return false;
  if (out) {
    out->min_x = x0;
    out->min_y = y0;
    out->max_x = x1;
    out->max_y = y1;
  }
  return true;
}

double exact_union_area(const std::vector<LimitsRect>& rects) {
  if (rects.empty()) return 0.0;
  std::vector<double> xs;
  xs.reserve(rects.size() * 2);
  for (const auto& r : rects) {
    if (!valid_rect(r)) continue;
    xs.push_back(r.min_x);
    xs.push_back(r.max_x);
  }
  if (xs.size() < 2) return 0.0;
  std::sort(xs.begin(), xs.end());
  xs.erase(std::unique(xs.begin(), xs.end(),
                       [](double a, double b) { return std::abs(a - b) <= 1e-12; }),
           xs.end());
  double total = 0.0;
  std::vector<std::pair<double, double>> ys;
  for (std::size_t i = 0; i + 1 < xs.size(); ++i) {
    const double x0 = xs[i];
    const double x1 = xs[i + 1];
    const double dx = x1 - x0;
    if (dx <= 1e-12) continue;
    const double xm = 0.5 * (x0 + x1);
    ys.clear();
    for (const auto& r : rects) {
      if (r.min_x <= xm && xm <= r.max_x) {
        ys.emplace_back(r.min_y, r.max_y);
      }
    }
    if (ys.empty()) continue;
    std::sort(ys.begin(), ys.end());
    double y_sum = 0.0;
    double cur_lo = ys[0].first;
    double cur_hi = ys[0].second;
    for (std::size_t k = 1; k < ys.size(); ++k) {
      if (ys[k].first <= cur_hi) {
        cur_hi = std::max(cur_hi, ys[k].second);
      } else {
        y_sum += (cur_hi - cur_lo);
        cur_lo = ys[k].first;
        cur_hi = ys[k].second;
      }
    }
    y_sum += (cur_hi - cur_lo);
    total += dx * y_sum;
  }
  return total;
}

bool parse_bool(const std::string& raw, bool* out) {
  const std::string v = to_lower(trim(raw));
  if (v == "1" || v == "true" || v == "yes" || v == "on") {
    *out = true;
    return true;
  }
  if (v == "0" || v == "false" || v == "no" || v == "off") {
    *out = false;
    return true;
  }
  return false;
}

bool parse_double(const std::string& raw, double* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  char* endp = nullptr;
  const double v = std::strtod(s.c_str(), &endp);
  if (endp != s.c_str() + s.size() || !std::isfinite(v)) return false;
  *out = v;
  return true;
}

bool parse_size_t(const std::string& raw, std::size_t* out) {
  const std::string s = trim(raw);
  if (s.empty() || s[0] == '-') return false;
  char* endp = nullptr;
  const unsigned long long v = std::strtoull(s.c_str(), &endp, 10);
  if (endp != s.c_str() + s.size()) return false;
  *out = static_cast<std::size_t>(v);
  return true;
}

bool parse_winding(const std::string& raw, BoundaryWinding* out) {
  const std::string v = to_lower(trim(raw));
  if (v == "cw" || v == "clockwise") {
    *out = BoundaryWinding::Clockwise;
    return true;
  }
  if (v == "ccw" || v == "counterclockwise") {
    *out = BoundaryWinding::CounterClockwise;
    return true;
  }
  return false;
}

const char* winding_name(BoundaryWinding w) {
  return w == BoundaryWinding::Clockwise ? "Clockwise" : "CounterClockwise";
}

} // namespace

std::string product_limit_visual_token(const std::string& product) {
  const std::string u = to_upper(trim(product));
  if (u == "S-102" || u == "S102") return "LIM_S102_BATHY_DASH";
  if (u == "S-104" || u == "S104") return "LIM_S104_WL_DOT";
  if (u == "S-111" || u == "S111") return "LIM_S111_CURR_CHEVRON";
  if (u == "S-124" || u == "S124") return "LIM_S124_NAVWARN_FRAME";
  if (u == "S-129" || u == "S129") return "LIM_S129_UKC_HATCH";
  std::string alnum;
  for (char c : u) {
    if (std::isalnum(static_cast<unsigned char>(c))) alnum.push_back(c);
  }
  if (alnum.empty()) alnum = "UNKNOWN";
  return "LIM_" + alnum + "_CUSTOM";
}

DataLimitsReport evaluate_data_limits(const DataLimitsScenario& scenario) {
  DataLimitsReport rep;
  const double vp_area = rect_area(scenario.viewport.bounds);

  // 1. S-98 §12.5.1 Exact clipped ENC coverage ratio
  std::vector<LimitsRect> clipped_enc;
  clipped_enc.reserve(scenario.official_enc_regions.size());
  for (const auto& reg : scenario.official_enc_regions) {
    LimitsRect cr;
    if (clip_rect(reg.bounds, scenario.viewport.bounds, &cr)) {
      clipped_enc.push_back(cr);
    }
  }
  if (vp_area > 0.0) {
    const double covered = exact_union_area(clipped_enc);
    rep.enc_coverage_ratio = std::clamp(covered / vp_area, 0.0, 1.0);
  } else {
    rep.enc_coverage_ratio = 0.0;
  }

  if (rep.enc_coverage_ratio < 1.0 - 1e-9) {
    rep.has_enc_no_data = true;
    rep.nodata_fill_active = true;
    rep.nodata_pattern = "NODATA03";
    rep.nodata_color_token = "NODTA";
    if (scenario.viewport.has_waters) {
      rep.indication_no_enc_available = true;
    }
  }

  // 2. S-98 §12.5.2 Non-official S-101 boundary & one-sided NONHODAT orientation
  for (const auto& nr : scenario.non_official_regions) {
    LimitsRect cr;
    if (!clip_rect(nr.bounds, scenario.viewport.bounds, &cr)) continue;
    NonOfficialBoundaryDirective dir;
    dir.region_id = nr.id;
    dir.line_style = "NONHODAT";
    dir.input_winding = nr.input_winding;
    dir.normalized_winding = BoundaryWinding::Clockwise;
    dir.orientation_reversed = (nr.input_winding == BoundaryWinding::CounterClockwise);
    dir.stroke_on_non_official_side = true;
    if (dir.orientation_reversed) {
      ++rep.reversed_boundary_count;
    }
    rep.nonhodat_boundaries.push_back(std::move(dir));
  }

  // 3. S-98 §12.5.3 Non-ENC S-100 product independent limits & all-or-none consistency
  std::map<std::string, std::set<std::string>> token_products;
  std::vector<std::string> enabled_products;
  std::vector<std::string> disabled_products;
  bool any_non_enc_visible = false;

  for (const auto& spec : scenario.non_enc_products) {
    NonEncProductLimitAssessment asmt;
    asmt.spec = spec;
    asmt.visual_style_token = product_limit_visual_token(spec.product);
    token_products[asmt.visual_style_token].insert(to_upper(trim(spec.product)));

    if (spec.limit_governance_enabled) {
      enabled_products.push_back(spec.product);
    } else {
      disabled_products.push_back(spec.product);
    }

    if (spec.has_coverage_rect) {
      LimitsRect cr;
      if (clip_rect(spec.coverage_bounds, scenario.viewport.bounds, &cr)) {
        asmt.visible_in_viewport = true;
        const double cov_area = rect_area(cr);
        asmt.has_exterior_no_data = (vp_area > 0.0 && cov_area < vp_area - 1e-9);
      } else {
        asmt.visible_in_viewport = false;
        asmt.has_exterior_no_data = (vp_area > 0.0);
      }
    } else {
      asmt.visible_in_viewport = true;
      asmt.has_exterior_no_data = (vp_area > 0.0);
    }
    if (asmt.visible_in_viewport) {
      any_non_enc_visible = true;
    }

    asmt.interior_fill_ignored = (spec.is_gridded && spec.interior_fill_cell_count > 0);
    asmt.emit_no_data_limit =
        (spec.limit_governance_enabled && spec.show_no_data && asmt.has_exterior_no_data);
    asmt.emit_non_official_boundary =
        (spec.limit_governance_enabled && spec.show_non_official_boundary &&
         spec.has_non_official_data);

    rep.non_enc_assessments.push_back(std::move(asmt));
  }

  for (const auto& kv : token_products) {
    if (kv.second.size() > 1) {
      rep.visual_style_collisions += (kv.second.size() - 1);
    }
  }

  if (!enabled_products.empty() && !disabled_products.empty()) {
    rep.all_or_none_consistent = false;
    std::ostringstream oss;
    oss << "Inconsistent §12.5.3 all-or-none governance: enabled=[";
    for (std::size_t i = 0; i < enabled_products.size(); ++i) {
      if (i) oss << ",";
      oss << enabled_products[i];
    }
    oss << "] disabled=[";
    for (std::size_t i = 0; i < disabled_products.size(); ++i) {
      if (i) oss << ",";
      oss << disabled_products[i];
    }
    oss << "]";
    rep.consistency_detail = oss.str();
  } else {
    rep.all_or_none_consistent = true;
    if (enabled_products.empty() && disabled_products.empty()) {
      rep.consistency_detail = "Consistent (no non-ENC products)";
    } else if (!enabled_products.empty()) {
      rep.consistency_detail = "Consistent (all enabled)";
    } else {
      rep.consistency_detail = "Consistent (all disabled)";
    }
  }

  // 4. S-98 §12.5.1 "Refer to official chart" indication
  const bool has_nonhodat = !rep.nonhodat_boundaries.empty();
  const bool solely_non_official_or_non_enc =
      (rep.enc_coverage_ratio <= 1e-9) && (has_nonhodat || any_non_enc_visible);
  if (has_nonhodat && solely_non_official_or_non_enc) {
    rep.indication_refer_to_official = true;
    rep.refer_to_official_reason =
        "NONHODAT visible and display consists solely of non-official/non-ENC data";
  } else if (has_nonhodat) {
    rep.indication_refer_to_official = true;
    rep.refer_to_official_reason = "NONHODAT non-official boundary visible in viewport";
  } else if (solely_non_official_or_non_enc) {
    rep.indication_refer_to_official = true;
    rep.refer_to_official_reason = "Display consists solely of non-official or non-ENC data";
  }

  return rep;
}

bool parse_data_limits_spec_text(const std::string& text,
                                 DataLimitsScenario* out,
                                 std::string* error) {
  auto fail = [&](const std::string& msg) -> bool {
    if (error) *error = msg;
    return false;
  };
  if (!out) return fail("null output pointer");

  DataLimitsScenario sc;
  bool has_viewport = false;

  enum class Sec { None, Viewport, EncRegion, NonOfficialRegion, ProductLimit };
  Sec sec = Sec::None;

  // Per-section staging
  bool vp_mx0 = false, vp_my0 = false, vp_mx1 = false, vp_my1 = false;
  EncCoverageRegion cur_enc;
  bool enc_mx0 = false, enc_my0 = false, enc_mx1 = false, enc_my1 = false;
  NonOfficialChartRegion cur_no;
  bool no_mx0 = false, no_my0 = false, no_mx1 = false, no_my1 = false;
  NonEncProductLimitSpec cur_prod;
  bool prod_mx0 = false, prod_my0 = false, prod_mx1 = false, prod_my1 = false;

  auto flush_section = [&]() -> bool {
    if (sec == Sec::Viewport) {
      if (!(vp_mx0 && vp_my0 && vp_mx1 && vp_my1)) {
        return fail("[viewport] requires min_x, min_y, max_x, max_y");
      }
      if (!valid_rect(sc.viewport.bounds)) {
        return fail("[viewport] requires max_x > min_x and max_y > min_y");
      }
      has_viewport = true;
    } else if (sec == Sec::EncRegion) {
      if (cur_enc.id.empty()) return fail("[enc_region] missing id");
      if (!(enc_mx0 && enc_my0 && enc_mx1 && enc_my1) || !valid_rect(cur_enc.bounds)) {
        return fail("[enc_region] invalid rectangle bounds for " + cur_enc.id);
      }
      sc.official_enc_regions.push_back(std::move(cur_enc));
      cur_enc = EncCoverageRegion{};
      enc_mx0 = enc_my0 = enc_mx1 = enc_my1 = false;
    } else if (sec == Sec::NonOfficialRegion) {
      if (cur_no.id.empty()) return fail("[non_official_region] missing id");
      if (!(no_mx0 && no_my0 && no_mx1 && no_my1) || !valid_rect(cur_no.bounds)) {
        return fail("[non_official_region] invalid rectangle bounds for " + cur_no.id);
      }
      sc.non_official_regions.push_back(std::move(cur_no));
      cur_no = NonOfficialChartRegion{};
      no_mx0 = no_my0 = no_mx1 = no_my1 = false;
    } else if (sec == Sec::ProductLimit) {
      if (cur_prod.product.empty()) return fail("[product_limit] missing product");
      const bool any_coord = prod_mx0 || prod_my0 || prod_mx1 || prod_my1;
      if (any_coord) {
        if (!(prod_mx0 && prod_my0 && prod_mx1 && prod_my1) ||
            !valid_rect(cur_prod.coverage_bounds)) {
          return fail("[product_limit] invalid coverage bounds for " + cur_prod.product);
        }
        cur_prod.has_coverage_rect = true;
      }
      sc.non_enc_products.push_back(std::move(cur_prod));
      cur_prod = NonEncProductLimitSpec{};
      prod_mx0 = prod_my0 = prod_mx1 = prod_my1 = false;
    }
    return true;
  };

  std::istringstream iss(text);
  std::string line;
  int line_no = 0;
  while (std::getline(iss, line)) {
    ++line_no;
    if (line_no == 1 && line.size() >= 3 &&
        static_cast<unsigned char>(line[0]) == 0xEF &&
        static_cast<unsigned char>(line[1]) == 0xBB &&
        static_cast<unsigned char>(line[2]) == 0xBF) {
      line.erase(0, 3);
    }
    const std::string t = trim(line);
    if (t.empty() || t[0] == '#' || t[0] == ';') continue;

    if (t.front() == '[' && t.back() == ']') {
      if (!flush_section()) return false;
      const std::string name = to_lower(trim(t.substr(1, t.size() - 2)));
      if (name == "viewport") {
        sec = Sec::Viewport;
      } else if (name == "enc_region") {
        sec = Sec::EncRegion;
      } else if (name == "non_official_region") {
        sec = Sec::NonOfficialRegion;
      } else if (name == "product_limit") {
        sec = Sec::ProductLimit;
      } else {
        return fail("line " + std::to_string(line_no) + ": unknown section [" + name + "]");
      }
      continue;
    }

    if (sec == Sec::None) {
      return fail("line " + std::to_string(line_no) + ": key outside section");
    }
    const std::size_t eq = t.find('=');
    if (eq == std::string::npos) {
      return fail("line " + std::to_string(line_no) + ": expected key = value");
    }
    const std::string k = to_lower(trim(t.substr(0, eq)));
    const std::string v = trim(t.substr(eq + 1));

    if (sec == Sec::Viewport) {
      if (k == "min_x") { if (!parse_double(v, &sc.viewport.bounds.min_x)) return fail("invalid min_x"); vp_mx0 = true; }
      else if (k == "min_y") { if (!parse_double(v, &sc.viewport.bounds.min_y)) return fail("invalid min_y"); vp_my0 = true; }
      else if (k == "max_x") { if (!parse_double(v, &sc.viewport.bounds.max_x)) return fail("invalid max_x"); vp_mx1 = true; }
      else if (k == "max_y") { if (!parse_double(v, &sc.viewport.bounds.max_y)) return fail("invalid max_y"); vp_my1 = true; }
      else if (k == "has_waters") { if (!parse_bool(v, &sc.viewport.has_waters)) return fail("invalid has_waters"); }
      else return fail("line " + std::to_string(line_no) + ": unknown [viewport] key '" + k + "'");
    } else if (sec == Sec::EncRegion) {
      if (k == "id") cur_enc.id = v;
      else if (k == "min_x") { if (!parse_double(v, &cur_enc.bounds.min_x)) return fail("invalid min_x"); enc_mx0 = true; }
      else if (k == "min_y") { if (!parse_double(v, &cur_enc.bounds.min_y)) return fail("invalid min_y"); enc_my0 = true; }
      else if (k == "max_x") { if (!parse_double(v, &cur_enc.bounds.max_x)) return fail("invalid max_x"); enc_mx1 = true; }
      else if (k == "max_y") { if (!parse_double(v, &cur_enc.bounds.max_y)) return fail("invalid max_y"); enc_my1 = true; }
      else return fail("line " + std::to_string(line_no) + ": unknown [enc_region] key '" + k + "'");
    } else if (sec == Sec::NonOfficialRegion) {
      if (k == "id") cur_no.id = v;
      else if (k == "min_x") { if (!parse_double(v, &cur_no.bounds.min_x)) return fail("invalid min_x"); no_mx0 = true; }
      else if (k == "min_y") { if (!parse_double(v, &cur_no.bounds.min_y)) return fail("invalid min_y"); no_my0 = true; }
      else if (k == "max_x") { if (!parse_double(v, &cur_no.bounds.max_x)) return fail("invalid max_x"); no_mx1 = true; }
      else if (k == "max_y") { if (!parse_double(v, &cur_no.bounds.max_y)) return fail("invalid max_y"); no_my1 = true; }
      else if (k == "winding") { if (!parse_winding(v, &cur_no.input_winding)) return fail("invalid winding '" + v + "'"); }
      else return fail("line " + std::to_string(line_no) + ": unknown [non_official_region] key '" + k + "'");
    } else if (sec == Sec::ProductLimit) {
      if (k == "product") cur_prod.product = v;
      else if (k == "gridded") { if (!parse_bool(v, &cur_prod.is_gridded)) return fail("invalid gridded"); }
      else if (k == "governance_enabled") { if (!parse_bool(v, &cur_prod.limit_governance_enabled)) return fail("invalid governance_enabled"); }
      else if (k == "show_no_data") { if (!parse_bool(v, &cur_prod.show_no_data)) return fail("invalid show_no_data"); }
      else if (k == "show_non_official_boundary") { if (!parse_bool(v, &cur_prod.show_non_official_boundary)) return fail("invalid show_non_official_boundary"); }
      else if (k == "has_non_official_data") { if (!parse_bool(v, &cur_prod.has_non_official_data)) return fail("invalid has_non_official_data"); }
      else if (k == "interior_fill_cells") { if (!parse_size_t(v, &cur_prod.interior_fill_cell_count)) return fail("invalid interior_fill_cells"); }
      else if (k == "min_x") { if (!parse_double(v, &cur_prod.coverage_bounds.min_x)) return fail("invalid min_x"); prod_mx0 = true; }
      else if (k == "min_y") { if (!parse_double(v, &cur_prod.coverage_bounds.min_y)) return fail("invalid min_y"); prod_my0 = true; }
      else if (k == "max_x") { if (!parse_double(v, &cur_prod.coverage_bounds.max_x)) return fail("invalid max_x"); prod_mx1 = true; }
      else if (k == "max_y") { if (!parse_double(v, &cur_prod.coverage_bounds.max_y)) return fail("invalid max_y"); prod_my1 = true; }
      else return fail("line " + std::to_string(line_no) + ": unknown [product_limit] key '" + k + "'");
    }
  }

  if (!flush_section()) return false;
  if (!has_viewport) return fail("missing required [viewport] section");

  *out = std::move(sc);
  return true;
}

bool load_data_limits_spec_file(const std::filesystem::path& path,
                                DataLimitsScenario* out,
                                std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "cannot open file: " + path.string();
    return false;
  }
  std::ostringstream ss;
  ss << ifs.rdbuf();
  return parse_data_limits_spec_text(ss.str(), out, error);
}

std::string format_data_limits_text(const DataLimitsReport& report) {
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(2);
  oss << "=== IHO S-98 §12.5 Data Limits Report ===\n";
  oss << "ENC Coverage: " << (report.enc_coverage_ratio * 100.0) << "%\n";
  oss << "NODATA03/NODTA: "
      << (report.nodata_fill_active
              ? ("ACTIVE (" + report.nodata_pattern + "/" + report.nodata_color_token + ")")
              : "INACTIVE")
      << "\n";
  oss << "Indication [No ENC Available]: "
      << (report.indication_no_enc_available ? "ACTIVE" : "OFF") << "\n";
  oss << "Indication [Refer to official chart]: "
      << (report.indication_refer_to_official ? "ACTIVE" : "OFF");
  if (!report.refer_to_official_reason.empty()) {
    oss << " (" << report.refer_to_official_reason << ")";
  }
  oss << "\n";
  oss << "NONHODAT Boundaries: " << report.nonhodat_boundaries.size() << "\n";
  oss << "Reversed Orientations: " << report.reversed_boundary_count << "\n";
  oss << "Non-ENC All-or-None Consistency: "
      << (report.all_or_none_consistent ? "CONSISTENT" : "INCONSISTENT")
      << " (" << report.consistency_detail << ")\n";
  oss << "Visual Style Collisions: " << report.visual_style_collisions << "\n";

  oss << "\n--- NONHODAT Boundaries ---\n";
  if (report.nonhodat_boundaries.empty()) {
    oss << "(none)\n";
  } else {
    for (const auto& b : report.nonhodat_boundaries) {
      oss << "- " << b.region_id << " | style=" << b.line_style
          << " | input=" << winding_name(b.input_winding)
          << " -> norm=" << winding_name(b.normalized_winding)
          << " | reversed=" << (b.orientation_reversed ? "YES" : "NO")
          << " | stroke_non_official_side=" << (b.stroke_on_non_official_side ? "YES" : "NO")
          << "\n";
    }
  }

  oss << "\n--- Non-ENC Product Limits (§12.5.3) ---\n";
  if (report.non_enc_assessments.empty()) {
    oss << "(none)\n";
  } else {
    for (const auto& a : report.non_enc_assessments) {
      oss << "- " << a.spec.product
          << " | token=" << a.visual_style_token
          << " | gov=" << (a.spec.limit_governance_enabled ? "ON" : "OFF")
          << " | no_data=" << (a.emit_no_data_limit ? "EMIT" : "OFF")
          << " | non_off=" << (a.emit_non_official_boundary ? "EMIT" : "OFF")
          << " | interior_fill_ignored=" << (a.interior_fill_ignored ? "YES" : "NO")
          << "\n";
    }
  }
  return oss.str();
}

} // namespace s100
