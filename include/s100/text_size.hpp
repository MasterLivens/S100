#pragma once

#include <algorithm>
#include <cmath>

namespace s100 {

/** Millimetre-to-pixel conversion for LocalOffset, symbols, and linework
 *  (`logicalDpiX`, default 96). IHO-S101-FONT-UNIT does not change this formula. */
inline double mm_to_px(double mm, double dpi) { return mm * dpi / 25.4; }

/** Pre-correction millimetre interpretation of text FontSize, recorded by Closed
 *  IHO-S101-FONT-SIZE / CTest s101_font_size (FontSize 10 @96 DPI applied 38).
 *  FontSize<=0 substitutes 2.5, then max(8, lround(mm_to_px(...))).
 *  The viewer text path no longer calls this; do not change its numeric result. */
inline int applied_text_pixel_size(double font_size, double dpi) {
  const double mm = font_size > 0 ? font_size : 2.5;
  const double px = mm_to_px(mm, dpi);
  return std::max(8, static_cast<int>(std::lround(px)));
}

/** Points-to-pixel conversion for text FontSize (IHO-S101-FONT-UNIT, unit decision A).
 *  FontSize is points (S-100 Part 9a). Working implementation binding: 1 pt = 1/72 inch
 *  (CSS 2.1, adjacent to Part 9 SVG/CSS profile references — not an S-100 clause that
 *  literally states "1 point = 1/72 inch"). */
inline double pt_to_px(double pt, double dpi) { return pt * dpi / 72.0; }

/** Applied text pixel size for the viewer text path: if font_size <= 0, substitute 10
 *  (Part 9a initial), then max(8, lround(pt_to_px(...))). At 96 DPI, FontSize 10 -> 13. */
inline int applied_text_pixel_size_points(double font_size, double dpi) {
  const double pt = font_size > 0 ? font_size : 10.0;
  const double px = pt_to_px(pt, dpi);
  return std::max(8, static_cast<int>(std::lround(px)));
}

}  // namespace s100
