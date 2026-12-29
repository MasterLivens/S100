#include "s100/portrayal_register.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

#define CHECK(cond)                                                           \
  do {                                                                        \
    if (!(cond)) {                                                            \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, \
                   #cond);                                                    \
      std::exit(1);                                                           \
    }                                                                         \
  } while (0)

namespace {

bool has_issue(const s100::PortrayalRegisterReport& r, const std::string& code,
               s100::PrIssueSeverity sev) {
  for (const auto& i : r.issues) {
    if (i.code == code && i.severity == sev) return true;
  }
  return false;
}

s100::PortrayalRegister make_valid() {
  s100::PortrayalRegister r;
  r.meta.name = "IHO Portrayal Register";
  r.meta.owner_short_name = "IHO";
  r.meta.owner_full_name = "International Hydrographic Organization";
  r.meta.domain_name = "portrayal";
  r.meta.domain_description = "S-100 portrayal register";
  r.meta.ecdis_intended = true;

  r.schemas = {
      {"symSchema", s100::PrItemType::SymbolSchema, "symbol.xsd", ""},
      {"lineSchema", s100::PrItemType::LineStyleSchema, "line.xsd", ""},
      {"fillSchema", s100::PrItemType::AreaFillSchema, "fill.xsd", ""},
      {"pixSchema", s100::PrItemType::PixmapSchema, "pixmap.xsd", ""},
      {"colSchema", s100::PrItemType::ColourProfileSchema, "colour.xsd", ""},
  };

  s100::PrVisualItem sym;
  sym.xml_id = "symBoy";
  sym.kind = s100::PrItemType::Symbol;
  sym.item_schema_xml_id = "symSchema";
  sym.preview_image_ref = "boy.png";
  sym.has_preview_type = true;
  sym.preview_type = s100::PrImageType::Png;
  sym.colour_token_xml_ids = {"tokCHBLK"};

  s100::PrVisualItem line;
  line.xml_id = "lineDash";
  line.kind = s100::PrItemType::LineStyle;
  line.item_schema_xml_id = "lineSchema";
  line.symbol_xml_ids = {"symBoy"};

  s100::PrVisualItem fill;
  fill.xml_id = "fillPat";
  fill.kind = s100::PrItemType::AreaFill;
  fill.item_schema_xml_id = "fillSchema";
  fill.symbol_xml_ids = {"symBoy"};

  s100::PrVisualItem pix;
  pix.xml_id = "pixIcon";
  pix.kind = s100::PrItemType::Pixmap;
  pix.item_schema_xml_id = "pixSchema";
  pix.engineering_image_ref = "icon.tif";
  pix.has_engineering_image_type = true;
  pix.engineering_image_type = s100::PrImageType::Tif;
  r.visual_items = {sym, line, fill, pix};

  s100::PrColourValue cv;
  cv.xml_id = "cvBlack";
  cv.has_srgb = true;
  cv.srgb = {0, 0, 0};
  cv.has_cie = true;
  cv.cie = {0.3, 0.3, 1.0};
  r.colour_values = {cv};

  r.colour_palettes = {{"palDay", "Day"}, {"palDusk", "Dusk"}, {"palNight", "Night"}};

  s100::PrColourToken tok;
  tok.xml_id = "tokCHBLK";
  tok.token = "CHBLK";
  tok.values = {
      {"cvBlack", {"palDay"}, 0.0},
      {"cvBlack", {"palDusk"}, 0.0},
      {"cvBlack", {"palNight"}, 0.1},
  };
  r.colour_tokens = {tok};

  r.fonts = {{"fontSans", "sans.ttf", "ttf", ""}};
  r.display_modes = {{"dmStd", "Standard"}};
  r.viewing_group_layers = {{"vglBase", {"dmStd"}, ""}};
  r.viewing_groups = {{"vgBase", true, {"vglBase"}, ""}};
  s100::PrDisplayPlane dp1;
  dp1.xml_id = "dpUnder";
  dp1.has_order = true;
  dp1.order = 1;
  s100::PrDisplayPlane dp2;
  dp2.xml_id = "dpOver";
  dp2.has_order = true;
  dp2.order = 2;
  r.display_planes = {dp1, dp2};
  s100::PrDrawingPriority pr;
  pr.xml_id = "prio1";
  pr.has_priority = true;
  pr.priority = 5;
  r.drawing_priorities = {pr};
  s100::PrContextParameter cp;
  cp.xml_id = "cpSafety";
  cp.parameter_type = s100::PrParameterType::Double;
  cp.has_default_value = true;
  cp.default_value = "30.0";
  r.context_parameters = {cp};

  s100::PrAlertMessage msg;
  msg.xml_id = "msgDepth";
  msg.texts = {{"Safety contour", "eng"}, {"等深线", "zho"}};
  msg.icon_symbol_xml_id = "symBoy";
  r.alert_messages = {msg};

  s100::PrAlertHighlight hl;
  hl.xml_id = "hlDepth";
  hl.has_style = false;
  hl.viewing_group_xml_ids = {"vgBase"};
  hl.msg_xml_id = "msgDepth";
  r.alert_highlights = {hl};

  s100::PrAlert al;
  al.xml_id = "alertDepth";
  s100::PrAlertInfo info;
  info.priorities = {{s100::PrAlertPriorityType::Alarm, true, false}};
  info.msg_xml_id = "msgDepth";
  info.highlight_xml_id = "hlDepth";
  al.route_monitor = {info};
  r.alerts = {al};
  return r;
}

}  // namespace

int main() {
  CHECK(s100::is_valid_portrayal_xml_id("symBoy"));
  CHECK(s100::is_valid_portrayal_xml_id("_a.b-1"));
  CHECK(!s100::is_valid_portrayal_xml_id(""));
  CHECK(!s100::is_valid_portrayal_xml_id("1abc"));
  CHECK(!s100::is_valid_portrayal_xml_id("a b"));
  CHECK(!s100::is_valid_portrayal_xml_id("ns:id"));
  CHECK(s100::infer_highlight_style(s100::PrAlertPriorityType::Alarm) ==
        s100::PrHighlightStyle::AlarmHighlight);
  CHECK(s100::infer_highlight_style(s100::PrAlertPriorityType::Caution) ==
        s100::PrHighlightStyle::CautionHighlight);
  CHECK(std::string(s100::pr_font_type_name(s100::PrFontType::Ttf)) == "ttf");
  CHECK(std::string(s100::pr_file_type_name(s100::PrFileType::Zip)) == "zip");

  {
    const auto rep = s100::validate_portrayal_register(make_valid());
    CHECK(rep.verdict == s100::PrVerdict::Valid);
    CHECK(rep.invalid_count == 0);
    CHECK(rep.warning_count == 0);
    CHECK(rep.schema_count == 5);
    CHECK(rep.visual_item_count == 4);
  }

  {
    auto r = make_valid();
    r.meta.owner_short_name.clear();
    r.visual_items[0].xml_id = "bad id";
    r.fonts[0].xml_id = r.schemas[0].xml_id;
    const auto rep = s100::validate_portrayal_register(r);
    CHECK(rep.verdict == s100::PrVerdict::Invalid);
    CHECK(has_issue(rep, "MissingRegisterMeta", s100::PrIssueSeverity::Invalid));
    CHECK(has_issue(rep, "InvalidXmlId", s100::PrIssueSeverity::Invalid));
    CHECK(has_issue(rep, "DuplicateXmlId", s100::PrIssueSeverity::Invalid));
  }

  {
    auto r = make_valid();
    r.schemas[0].xml_schema_ref.clear();
    r.visual_items[0].item_schema_xml_id = "lineSchema";
    r.visual_items[0].has_preview_type = false;
    r.visual_items[0].colour_token_xml_ids = {"missingTok"};
    r.visual_items[0].symbol_xml_ids = {"symBoy"};
    const auto rep = s100::validate_portrayal_register(r);
    CHECK(has_issue(rep, "InvalidSchemaItem", s100::PrIssueSeverity::Invalid));
    CHECK(has_issue(rep, "VisualSchemaMismatch", s100::PrIssueSeverity::Invalid));
    CHECK(has_issue(rep, "ImageTypePairingError", s100::PrIssueSeverity::Invalid));
    CHECK(has_issue(rep, "UnresolvedColourToken", s100::PrIssueSeverity::Invalid));
    CHECK(has_issue(rep, "InvalidSymbolDependency", s100::PrIssueSeverity::Invalid));
  }

  {
    auto r = make_valid();
    r.colour_values[0].has_srgb = false;
    r.colour_values[0].has_cie = false;
    s100::PrColourValue bad;
    bad.xml_id = "cvBad";
    bad.has_srgb = true;
    bad.srgb = {300, 0, 0};
    bad.has_cie = true;
    bad.cie = {1.5, 0.2, -1.0};
    r.colour_values.push_back(bad);
    r.colour_tokens[0].token.clear();
    r.colour_tokens[0].values[0].transparency = 1.5;
    r.fonts[0].font_type_raw = "otf";
    const auto rep = s100::validate_portrayal_register(r);
    CHECK(has_issue(rep, "EmptyColourValue", s100::PrIssueSeverity::Invalid));
    CHECK(has_issue(rep, "SrgbOutOfRange", s100::PrIssueSeverity::Invalid));
    CHECK(has_issue(rep, "CieOutOfRange", s100::PrIssueSeverity::Invalid));
    CHECK(has_issue(rep, "InvalidColourToken", s100::PrIssueSeverity::Invalid));
    CHECK(has_issue(rep, "InvalidPaletteItem", s100::PrIssueSeverity::Invalid));
    CHECK(has_issue(rep, "InvalidFont", s100::PrIssueSeverity::Invalid));
  }

  {
    auto r = make_valid();
    r.viewing_group_layers[0].display_mode_xml_ids = {"nope"};
    r.viewing_groups[0].viewing_group_layer_xml_ids = {"nope"};
    r.display_planes[0].has_order = false;
    r.drawing_priorities[0].has_priority = false;
    r.context_parameters[0].default_value = "not-a-number";
    const auto rep = s100::validate_portrayal_register(r);
    CHECK(has_issue(rep, "UnresolvedDisplayRef", s100::PrIssueSeverity::Invalid));
    CHECK(has_issue(rep, "MissingOrderOrPriority", s100::PrIssueSeverity::Invalid));
    CHECK(has_issue(rep, "InvalidContextDefault", s100::PrIssueSeverity::Invalid));
  }

  {
    auto r = make_valid();
    r.alert_messages[0].texts = {{"仅中文", "zho"}};
    r.alert_highlights[0].viewing_group_xml_ids.clear();
    r.alerts[0].route_monitor.clear();
    r.alerts[0].route_plan.clear();
    const auto rep = s100::validate_portrayal_register(r);
    CHECK(has_issue(rep, "InvalidAlertMessage", s100::PrIssueSeverity::Invalid));
    CHECK(has_issue(rep, "InvalidAlertHighlight", s100::PrIssueSeverity::Invalid));
    CHECK(has_issue(rep, "InvalidAlert", s100::PrIssueSeverity::Invalid));
  }

  {
    auto r = make_valid();
    r.colour_tokens[0].values.resize(1);
    r.display_planes[1].order = 1;
    const auto rep = s100::validate_portrayal_register(r);
    CHECK(rep.verdict == s100::PrVerdict::Warning);
    CHECK(rep.invalid_count == 0);
    CHECK(has_issue(rep, "EcdisColourTokenTooFewPalettes", s100::PrIssueSeverity::Warning));
    CHECK(has_issue(rep, "DuplicateDisplayPlaneOrder", s100::PrIssueSeverity::Warning));
  }

  {
    const std::string ini =
        "[register]\n"
        "name=PR\n"
        "owner_short_name=IHO\n"
        "owner_full_name=International Hydrographic Organization\n"
        "domain_name=portrayal\n"
        "domain_description=Part 2b\n"
        "ecdis_intended=false\n"
        "[schema]\n"
        "xml_id=symSchema\n"
        "schema_type=SymbolSchema\n"
        "xml_schema_ref=symbol.xsd\n"
        "[visual_item]\n"
        "xml_id=symBoy\n"
        "kind=Symbol\n"
        "item_schema=symSchema\n"
        "[colour_value]\n"
        "xml_id=cvBlack\n"
        "srgb=0,0,0\n"
        "[colour_palette]\n"
        "xml_id=palDay\n"
        "[colour_token]\n"
        "xml_id=tokCHBLK\n"
        "token=CHBLK\n"
        "value=cvBlack|palDay|0.0\n"
        "[font]\n"
        "xml_id=fontSans\n"
        "font_file_ref=sans.ttf\n"
        "font_type=ttf\n"
        "[display_mode]\n"
        "xml_id=dmStd\n"
        "[viewing_group_layer]\n"
        "xml_id=vglBase\n"
        "display_modes=dmStd\n"
        "[viewing_group]\n"
        "xml_id=vgBase\n"
        "viewing_group_layers=vglBase\n"
        "[display_plane]\n"
        "xml_id=dpUnder\n"
        "order=1\n"
        "[drawing_priority]\n"
        "xml_id=prio1\n"
        "priority=3\n"
        "[context_parameter]\n"
        "xml_id=cpFlag\n"
        "parameter_type=boolean\n"
        "default_value=true\n"
        "[alert_message]\n"
        "xml_id=msgDepth\n"
        "text=eng|Depth alert\n"
        "[alert_highlight]\n"
        "xml_id=hlDepth\n"
        "viewing_groups=vgBase\n"
        "msg=msgDepth\n"
        "[alert]\n"
        "xml_id=alertDepth\n"
        "route_plan=caution|msgDepth|hlDepth\n";
    s100::PortrayalRegister parsed;
    std::string err;
    CHECK(s100::parse_portrayal_register_ini(ini, parsed, err));
    const auto rep = s100::validate_portrayal_register(parsed);
    CHECK(rep.verdict == s100::PrVerdict::Valid);
    const std::string t1 = s100::format_portrayal_register_summary(rep);
    const std::string t2 = s100::format_portrayal_register_summary(rep);
    CHECK(t1 == t2);
    CHECK(t1.find("verdict=Valid") != std::string::npos);

    s100::PortrayalRegister bad;
    CHECK(!s100::parse_portrayal_register_ini("[bogus]\na=b\n", bad, err));
    CHECK(!err.empty());
    CHECK(!s100::load_portrayal_register_file("/nonexistent/pr.ini", bad, err));
  }

  std::printf("s100_portrayal_register: ALL CHECKS PASSED\n");
  return 0;
}
