/** IHO-S101-FONT-SIZE / CTest s101_font_size — status-quo record (not a drawing change). */
#include "s100/drawing_instructions.hpp"
#include "s100/text_size.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

#define CHECK(cond)                                                                \
  do {                                                                             \
    if (!(cond)) {                                                                 \
      std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << " " << #cond << "\n"; \
      std::exit(1);                                                                \
    }                                                                              \
  } while (0)

void test_s101_font_size() {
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
  const double raw = s100::mm_to_px(10.0, kDpi);
  CHECK(raw == 10.0 * 96.0 / 25.4);
  CHECK(s100::applied_text_pixel_size(10.0, kDpi) == std::max(8, static_cast<int>(std::lround(raw))));
  CHECK(s100::applied_text_pixel_size(10.0, kDpi) == 38);
}
