#pragma once

#include <algorithm>
#include <cmath>

namespace s100 {

/** Status-quo millimetre-to-pixel conversion used by the viewer (`logicalDpiX`, default 96).
 *  Recorded by IHO-S101-FONT-SIZE; not a proven normative unit. Do not change the formula
 *  in this tip. */
inline double mm_to_px(double mm, double dpi) { return mm * dpi / 25.4; }

/** Status-quo applied text pixel size: FontSize<=0 substitutes 2.5 mm, then
 *  max(8, lround(mm_to_px(...))). Numeric results must stay identical to the viewer. */
inline int applied_text_pixel_size(double font_size, double dpi) {
  const double mm = font_size > 0 ? font_size : 2.5;
  const double px = mm_to_px(mm, dpi);
  return std::max(8, static_cast<int>(std::lround(px)));
}

}  // namespace s100
