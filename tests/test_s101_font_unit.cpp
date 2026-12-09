/** IHO-S101-FONT-UNIT / CTest s101_font_unit — points contract (unit decision A).
 *  FontSize is points (S-100 Part 9a). Working binding 1 pt = 1/72 inch is CSS 2.1
 *  adjacent, not an S-100 clause that literally states that length.
 *  Closed CTest s101_font_size keeps the pre-correction mm oracle (applied 38). */
#include "s100/drawing_instructions.hpp"
#include "s100/text_size.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>

#define CHECK(cond)                                                                \
  do {                                                                             \
    if (!(cond)) {                                                                 \
      std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << " " << #cond << "\n"; \
      std::exit(1);                                                                \
    }                                                                              \
  } while (0)

void test_s101_font_unit() {
  s100::DrawingInstructions with_size;
  s100::parse_drawing_instructions(1, "FontSize:10;TextInstruction:NAME", with_size);
  CHECK(with_size.size() == 1);
  CHECK(with_size[0].kind == s100::DrawingInstruction::Kind::Text);
  CHECK(with_size[0].text_style.font_size == 10);

  s100::DrawingInstructions documented_default;
  s100::parse_drawing_instructions(1, "TextInstruction:NAME", documented_default);
  CHECK(documented_default.size() == 1);
  CHECK(documented_default[0].text_style.font_size == 10);

  constexpr double kDpi = 96.0;
  const double raw = s100::pt_to_px(10.0, kDpi);
  CHECK(raw == 10.0 * 96.0 / 72.0);
  CHECK(s100::applied_text_pixel_size_points(10.0, kDpi) ==
        std::max(8, static_cast<int>(std::lround(raw))));
  CHECK(s100::applied_text_pixel_size_points(10.0, kDpi) == 13);

  // font_size <= 0 substitutes 10 points (Part 9a initial), then the same applied size.
  CHECK(s100::applied_text_pixel_size_points(0.0, kDpi) == 13);
  CHECK(s100::applied_text_pixel_size_points(-1.0, kDpi) == 13);

  // Closed status-quo oracle remains the millimetre interpretation.
  CHECK(s100::applied_text_pixel_size(10.0, kDpi) == 38);
}
