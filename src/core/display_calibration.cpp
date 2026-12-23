#include "s100/display_calibration.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iomanip>
#include <sstream>
#include <string_view>

#include <pugixml.hpp>

namespace s100 {
namespace {

std::string_view local_name(const char* name) {
  if (!name) return {};
  std::string_view sv(name);
  const auto pos = sv.rfind(':');
  return pos == std::string_view::npos ? sv : sv.substr(pos + 1);
}

std::string to_lower_ascii(std::string s) {
  for (char& c : s) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return s;
}

double srgb_to_linear(std::uint8_t c) {
  const double v = static_cast<double>(c) / 255.0;
  return v <= 0.04045 ? (v / 12.92) : std::pow((v + 0.055) / 1.055, 2.4);
}

double relative_luminance(const CalibrationRgb& rgb) {
  return 0.2126 * srgb_to_linear(rgb.r) +
         0.7152 * srgb_to_linear(rgb.g) +
         0.0722 * srgb_to_linear(rgb.b);
}

double srgb_euclidean(const CalibrationRgb& a, const CalibrationRgb& b) {
  const double dr = static_cast<double>(a.r) - static_cast<double>(b.r);
  const double dg = static_cast<double>(a.g) - static_cast<double>(b.g);
  const double db = static_cast<double>(a.b) - static_cast<double>(b.b);
  return std::sqrt(dr * dr + dg * dg + db * db);
}

double mm_to_px_readonly(double mm, double dpi) {
  const double safe_dpi = (dpi > 0.0 && std::isfinite(dpi)) ? dpi : 96.0;
  return (mm / 25.4) * safe_dpi;
}

std::string fmt_rgb(const CalibrationRgb& c) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "#%02X%02X%02X (%u,%u,%u)",
                static_cast<unsigned>(c.r), static_cast<unsigned>(c.g),
                static_cast<unsigned>(c.b), static_cast<unsigned>(c.r),
                static_cast<unsigned>(c.g), static_cast<unsigned>(c.b));
  return std::string(buf);
}

pugi::xml_node find_child_local(const pugi::xml_node& parent,
                                std::string_view lname) {
  for (pugi::xml_node child : parent.children()) {
    if (local_name(child.name()) == lname) return child;
  }
  return {};
}

bool parse_u8_text(const pugi::xml_node& node, std::uint8_t& out) {
  if (!node) return false;
  const char* txt = node.text().as_string(nullptr);
  if (!txt || !*txt) return false;
  try {
    const int val = std::stoi(txt);
    if (val < 0 || val > 255) return false;
    out = static_cast<std::uint8_t>(val);
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_double_text(const pugi::xml_node& node, double& out) {
  if (!node) return false;
  const char* txt = node.text().as_string(nullptr);
  if (!txt || !*txt) return false;
  try {
    out = std::stod(txt);
    return std::isfinite(out);
  } catch (...) {
    return false;
  }
}

std::filesystem::path resolve_pc_color_profile_path(
    const std::filesystem::path& pc_root,
    std::string* out_product_id,
    std::string* out_pc_version) {
  const auto pc_xml = pc_root / "portrayal_catalogue.xml";
  if (std::filesystem::is_regular_file(pc_xml)) {
    pugi::xml_document doc;
    if (doc.load_file(pc_xml.c_str())) {
      const pugi::xml_node root = doc.document_element();
      if (root) {
        if (out_product_id) {
          *out_product_id = root.attribute("productId").as_string("");
        }
        if (out_pc_version) {
          *out_pc_version = root.attribute("version").as_string("");
        }
        const pugi::xml_node cps = find_child_local(root, "colorProfiles");
        if (cps) {
          for (pugi::xml_node cp : cps.children()) {
            if (local_name(cp.name()) != "colorProfile") continue;
            const pugi::xml_node fn = find_child_local(cp, "fileName");
            if (fn) {
              const std::string fname = fn.text().as_string("");
              if (!fname.empty()) {
                const auto candidate = pc_root / "ColorProfiles" / fname;
                if (std::filesystem::is_regular_file(candidate)) {
                  return candidate;
                }
              }
            }
          }
        }
      }
    }
  }
  return pc_root / "ColorProfiles" / "colorProfile.xml";
}

}  // namespace

const ColorProfileItem* ColorProfile::find_color(
    const std::string& palette_name,
    const std::string& token) const {
  const auto pit = palettes.find(palette_name);
  if (pit != palettes.end()) {
    const auto it = pit->second.items.find(token);
    if (it != pit->second.items.end()) return &it->second;
    return nullptr;
  }
  const std::string want = to_lower_ascii(palette_name);
  for (const auto& kv : palettes) {
    if (to_lower_ascii(kv.first) == want) {
      const auto it = kv.second.items.find(token);
      if (it != kv.second.items.end()) return &it->second;
      return nullptr;
    }
  }
  return nullptr;
}

const std::vector<ColourDiffSquareSpec>& colour_differentiation_squares() {
  // Exact S-98 Ed 2.0.0 §19.6.2 20-square Colour Differentiation Test Diagram:
  // Backgrounds: DEPVS(3,5,11,15,18,20)=6, DEPDW(1,7,8,10,13,19)=6,
  //              LANDA(6,14,17)=3, NODTA(2,4,9,12,16)=5 -> total 20.
  // Foregrounds: DEPSC(3,10,17)=3, NINFO(5,8,14,16)=4, ADINF(12,15,19)=3,
  //              TRFCD(1,9,11)=3, RADLO(4,6,13,18)=4, RESBL(2,7,20)=3 -> total 20.
  static const std::vector<ColourDiffSquareSpec> kSquares = {
      {1,  0, 0, "DEPDW", "TRFCD"},
      {2,  0, 1, "NODTA", "RESBL"},
      {3,  0, 2, "DEPVS", "DEPSC"},
      {4,  0, 3, "NODTA", "RADLO"},
      {5,  0, 4, "DEPVS", "NINFO"},
      {6,  1, 0, "LANDA", "RADLO"},
      {7,  1, 1, "DEPDW", "RESBL"},
      {8,  1, 2, "DEPDW", "NINFO"},
      {9,  1, 3, "NODTA", "TRFCD"},
      {10, 1, 4, "DEPDW", "DEPSC"},
      {11, 2, 0, "DEPVS", "TRFCD"},
      {12, 2, 1, "NODTA", "ADINF"},
      {13, 2, 2, "DEPDW", "RADLO"},
      {14, 2, 3, "LANDA", "NINFO"},
      {15, 2, 4, "DEPVS", "ADINF"},
      {16, 3, 0, "NODTA", "NINFO"},
      {17, 3, 1, "LANDA", "DEPSC"},
      {18, 3, 2, "DEPVS", "RADLO"},
      {19, 3, 3, "DEPDW", "ADINF"},
      {20, 3, 4, "DEPVS", "RESBL"},
  };
  return kSquares;
}

bool load_color_profile(const std::filesystem::path& xml_path,
                        ColorProfile& out,
                        LoadError* err) {
  out = ColorProfile{};
  out.source_path = xml_path;

  if (!std::filesystem::is_regular_file(xml_path)) {
    if (err) {
      err->message = "colorProfile.xml not found: " + xml_path.string();
    }
    return false;
  }

  pugi::xml_document doc;
  const pugi::xml_parse_result pres = doc.load_file(xml_path.c_str());
  if (!pres) {
    if (err) {
      err->message = std::string("failed to parse colorProfile.xml: ") +
                     pres.description();
    }
    return false;
  }

  const pugi::xml_node root = doc.document_element();
  if (!root || local_name(root.name()) != "colorProfile") {
    if (err) {
      err->message = "colorProfile.xml root element is not colorProfile";
    }
    return false;
  }

  for (pugi::xml_node node : root.children()) {
    if (local_name(node.name()) != "palette") continue;
    ColorProfilePalette pal;
    pal.name = node.attribute("name").as_string("");
    pal.css = node.attribute("css").as_string("");
    if (pal.name.empty()) continue;

    for (pugi::xml_node item_node : node.children()) {
      if (local_name(item_node.name()) != "item") continue;
      const std::string token = item_node.attribute("token").as_string("");
      if (token.empty()) continue;

      const pugi::xml_node srgb_node = find_child_local(item_node, "srgb");
      if (!srgb_node) continue;

      ColorProfileItem item;
      item.token = token;
      const bool ok_r = parse_u8_text(find_child_local(srgb_node, "red"), item.srgb.r);
      const bool ok_g = parse_u8_text(find_child_local(srgb_node, "green"), item.srgb.g);
      const bool ok_b = parse_u8_text(find_child_local(srgb_node, "blue"), item.srgb.b);
      if (!ok_r || !ok_g || !ok_b) continue;

      const pugi::xml_node cie_node = find_child_local(item_node, "cie");
      if (cie_node) {
        const pugi::xml_node xyl_node = find_child_local(cie_node, "xyL");
        if (xyl_node) {
          CalibrationCie cie;
          if (parse_double_text(find_child_local(xyl_node, "x"), cie.x) &&
              parse_double_text(find_child_local(xyl_node, "y"), cie.y) &&
              parse_double_text(find_child_local(xyl_node, "L"), cie.L)) {
            item.cie = cie;
          }
        }
      }

      pal.items[token] = item;
    }

    if (!pal.items.empty()) {
      out.palettes[pal.name] = std::move(pal);
    }
  }

  if (out.palettes.empty()) {
    if (err) {
      err->message = "colorProfile.xml contains no valid palettes";
    }
    return false;
  }
  return true;
}

bool load_color_profile_for_pc(const std::filesystem::path& pc_root,
                               ColorProfile& out,
                               LoadError* err) {
  const auto cp_path = resolve_pc_color_profile_path(pc_root, nullptr, nullptr);
  return load_color_profile(cp_path, out, err);
}

bool build_display_calibration_report(const std::filesystem::path& pc_root,
                                      const std::string& palette_name,
                                      double dpi,
                                      DisplayCalibrationReport& out,
                                      LoadError* err) {
  out = DisplayCalibrationReport{};
  out.dpi = (dpi > 0.0 && std::isfinite(dpi)) ? dpi : 96.0;

  const auto cp_path =
      resolve_pc_color_profile_path(pc_root, &out.product_id, &out.pc_version);
  ColorProfile profile;
  if (!load_color_profile(cp_path, profile, err)) {
    return false;
  }
  out.color_profile_path = cp_path;

  // Resolve canonical palette name (case-insensitive match).
  std::string canonical_palette;
  const std::string want = to_lower_ascii(palette_name);
  for (const auto& kv : profile.palettes) {
    if (to_lower_ascii(kv.first) == want) {
      canonical_palette = kv.first;
      break;
    }
  }
  if (canonical_palette.empty()) {
    if (err) {
      err->message = "palette not found in colorProfile.xml: " + palette_name;
    }
    return false;
  }
  out.palette_name = canonical_palette;

  // 1) Evaluate all 20 S-98 §19.6.2 colour differentiation squares.
  const auto& specs = colour_differentiation_squares();
  out.squares.reserve(specs.size());
  int dist_ok = 0;
  for (const auto& sp : specs) {
    ColourDiffSquareResult res;
    res.spec = sp;
    const ColorProfileItem* bg = profile.find_color(canonical_palette, sp.bg_token);
    const ColorProfileItem* fg = profile.find_color(canonical_palette, sp.fg_token);
    if (bg) {
      res.bg_found = true;
      res.bg_rgb = bg->srgb;
      if (bg->cie) res.bg_cie_L = bg->cie->L;
    }
    if (fg) {
      res.fg_found = true;
      res.fg_rgb = fg->srgb;
      if (fg->cie) res.fg_cie_L = fg->cie->L;
    }
    if (res.bg_found && res.fg_found) {
      res.rel_luma_delta =
          std::fabs(relative_luminance(res.fg_rgb) - relative_luminance(res.bg_rgb));
      res.srgb_distance = srgb_euclidean(res.fg_rgb, res.bg_rgb);
      res.distinguishable = (res.fg_rgb != res.bg_rgb) && (res.srgb_distance > 0.0);
      if (res.distinguishable) ++dist_ok;
    }
    out.squares.push_back(std::move(res));
  }
  out.distinguishable_count = dist_ok;

  // 2) Verify BLKADJ01.svg & BKAJ1/BKAJ2 black-level contrast.
  out.blkadj.svg_path = pc_root / "Symbols" / "BLKADJ01.svg";
  out.blkadj.svg_exists = std::filesystem::is_regular_file(out.blkadj.svg_path);
  out.blkadj.outer_mm = 20.0;
  out.blkadj.inner_mm = 12.0;
  out.blkadj.outer_px = mm_to_px_readonly(out.blkadj.outer_mm, out.dpi);
  out.blkadj.inner_px = mm_to_px_readonly(out.blkadj.inner_mm, out.dpi);
  if (const auto* c1 = profile.find_color(canonical_palette, "BKAJ1")) {
    out.blkadj.bkaj1_found = true;
    out.blkadj.bkaj1_rgb = c1->srgb;
    if (c1->cie) out.blkadj.bkaj1_cie_L = c1->cie->L;
  }
  if (const auto* c2 = profile.find_color(canonical_palette, "BKAJ2")) {
    out.blkadj.bkaj2_found = true;
    out.blkadj.bkaj2_rgb = c2->srgb;
    if (c2->cie) out.blkadj.bkaj2_cie_L = c2->cie->L;
  }
  if (out.blkadj.bkaj1_found && out.blkadj.bkaj2_found) {
    out.blkadj.rel_luma_delta =
        std::fabs(relative_luminance(out.blkadj.bkaj2_rgb) -
                  relative_luminance(out.blkadj.bkaj1_rgb));
    out.blkadj.srgb_distance =
        srgb_euclidean(out.blkadj.bkaj2_rgb, out.blkadj.bkaj1_rgb);
    out.blkadj.contrast_ok =
        (out.blkadj.bkaj2_rgb != out.blkadj.bkaj1_rgb) &&
        (out.blkadj.srgb_distance > 0.0);
  }

  // 3) Verify CHKSYM01.svg & CHBLK/OUTLW physical size check.
  out.chksym.svg_path = pc_root / "Symbols" / "CHKSYM01.svg";
  out.chksym.svg_exists = std::filesystem::is_regular_file(out.chksym.svg_path);
  out.chksym.size_mm = 5.0;
  out.chksym.size_px = mm_to_px_readonly(out.chksym.size_mm, out.dpi);
  out.chksym.diagonal_mm = 0.64;
  out.chksym.diagonal_px =
      std::max(2.0, mm_to_px_readonly(out.chksym.diagonal_mm, out.dpi));
  if (const auto* chblk = profile.find_color(canonical_palette, "CHBLK")) {
    out.chksym.chblk_found = true;
    out.chksym.chblk_rgb = chblk->srgb;
  }
  if (const auto* outlw = profile.find_color(canonical_palette, "OUTLW")) {
    out.chksym.outlw_found = true;
    out.chksym.outlw_rgb = outlw->srgb;
  }

  out.all_checks_ok =
      (out.distinguishable_count == 20) &&
      out.blkadj.svg_exists && out.blkadj.contrast_ok &&
      out.chksym.svg_exists && out.chksym.chblk_found && out.chksym.outlw_found;

  return true;
}

std::string format_display_calibration_text(
    const DisplayCalibrationReport& report) {
  std::ostringstream os;
  os << std::fixed << std::setprecision(2);
  os << "Display Calibration (S-98 §19.3-19.6)\n";
  os << "PC: " << (report.product_id.empty() ? "S-101" : report.product_id)
     << " v" << (report.pc_version.empty() ? "unknown" : report.pc_version)
     << " | Palette: " << report.palette_name
     << " | DPI: " << std::setprecision(1) << report.dpi << "\n";
  os << "ColorProfile: " << report.color_profile_path.filename().string()
     << " | Status: " << (report.all_checks_ok ? "PASS" : "FAIL") << "\n";

  os << std::setprecision(2);
  os << "BLKADJ01 (20.0mm / 12.0mm): "
     << (report.blkadj.svg_exists ? "OK" : "MISSING")
     << " | px=" << report.blkadj.outer_px << "/" << report.blkadj.inner_px
     << " | BKAJ1=" << fmt_rgb(report.blkadj.bkaj1_rgb)
     << " BKAJ2=" << fmt_rgb(report.blkadj.bkaj2_rgb)
     << " | dist=" << report.blkadj.srgb_distance
     << " contrast=" << (report.blkadj.contrast_ok ? "OK" : "FAIL") << "\n";

  os << "CHKSYM01 (5.0mm x 5.0mm): "
     << (report.chksym.svg_exists ? "OK" : "MISSING")
     << " | px=" << report.chksym.size_px << "x" << report.chksym.size_px
     << " | diag(0.64mm)=" << report.chksym.diagonal_px << "px(min 2px)"
     << " | CHBLK=" << fmt_rgb(report.chksym.chblk_rgb)
     << " OUTLW=" << fmt_rgb(report.chksym.outlw_rgb) << "\n";

  os << "Colour Differentiation 20 Squares (5x4): "
     << report.distinguishable_count << "/" << report.squares.size()
     << " distinguishable\n";
  for (const auto& sq : report.squares) {
    os << "  #" << std::setw(2) << sq.spec.number
       << " [" << sq.spec.bg_token << " / " << sq.spec.fg_token << "]"
       << " bg=" << fmt_rgb(sq.bg_rgb)
       << " fg=" << fmt_rgb(sq.fg_rgb)
       << " dist=" << std::setprecision(1) << sq.srgb_distance
       << " dL=" << std::setprecision(4) << sq.rel_luma_delta
       << (sq.distinguishable ? " OK" : " FAIL") << "\n";
  }
  return os.str();
}

}  // namespace s100
