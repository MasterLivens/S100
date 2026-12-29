#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class PrIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class PrVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class PrItemType : std::uint8_t {
  Pixmap = 1,
  ColourValue = 2,
  ColourToken = 3,
  ColourPalette = 4,
  Symbol = 5,
  LineStyle = 6,
  AreaFill = 7,
  Font = 8,
  ViewingGroup = 9,
  ViewingGroupLayer = 10,
  DisplayMode = 11,
  DisplayPlane = 12,
  ContextParameter = 13,
  SymbolSchema = 14,
  LineStyleSchema = 15,
  AreaFillSchema = 16,
  PixmapSchema = 17,
  ColourProfileSchema = 18,
  DrawingPriority = 19,
  Alert = 20,
  AlertMessage = 21,
  AlertHighlight = 22
};

enum class PrFileType : std::uint8_t { Docx = 1, Zip = 2, Xlsx = 3 };
enum class PrFontType : std::uint8_t { Ttf = 1 };
enum class PrImageType : std::uint8_t { Jpg = 1, Png = 2, Tif = 3 };

enum class PrAlertPriorityType : std::uint8_t {
  Alarm = 1,
  Warning = 2,
  Caution = 3,
  Indication = 4
};

enum class PrParameterType : std::uint8_t {
  Boolean = 1,
  Integer = 2,
  Double = 3,
  String = 4,
  Date = 5
};

enum class PrHighlightStyle : std::uint8_t {
  AlarmHighlight = 1,
  CautionHighlight = 2
};

struct PrNationalLanguageString {
  std::string text;
  std::string language{"eng"};
};

struct PrRegisterMeta {
  std::string name;
  std::string owner_short_name;
  std::string owner_full_name;
  std::string domain_name;
  std::string domain_description;
  bool ecdis_intended{true};
};

struct PrItemSchema {
  std::string xml_id;
  PrItemType schema_type{PrItemType::SymbolSchema};
  std::string xml_schema_ref;
  std::string description;
};

struct PrVisualItem {
  std::string xml_id;
  PrItemType kind{PrItemType::Symbol};
  std::string item_schema_xml_id;
  std::string item_detail_ref;
  std::string preview_image_ref;
  bool has_preview_type{false};
  PrImageType preview_type{PrImageType::Png};
  std::string engineering_image_ref;
  bool has_engineering_image_type{false};
  PrImageType engineering_image_type{PrImageType::Png};
  std::vector<std::string> colour_token_xml_ids;
  std::vector<std::string> symbol_xml_ids;
  std::string description;
};

struct PrSRGBValue {
  int red{0};
  int green{0};
  int blue{0};
};

struct PrCIEValue {
  double x{0.0};
  double y{0.0};
  double L{0.0};
};

struct PrColourValue {
  std::string xml_id;
  bool has_srgb{false};
  PrSRGBValue srgb;
  bool has_cie{false};
  PrCIEValue cie;
  std::string description;
};

struct PrColourPalette {
  std::string xml_id;
  std::string description;
};

struct PrPaletteItem {
  std::string colour_value_xml_id;
  std::vector<std::string> palette_xml_ids;
  double transparency{0.0};
};

struct PrColourToken {
  std::string xml_id;
  std::string token;
  std::vector<PrPaletteItem> values;
  std::string description;
};

struct PrFont {
  std::string xml_id;
  std::string font_file_ref;
  std::string font_type_raw{"ttf"};
  std::string description;
};

struct PrDisplayMode {
  std::string xml_id;
  std::string description;
};

struct PrViewingGroupLayer {
  std::string xml_id;
  std::vector<std::string> display_mode_xml_ids;
  std::string description;
};

struct PrViewingGroup {
  std::string xml_id;
  bool foundation_mode{false};
  std::vector<std::string> viewing_group_layer_xml_ids;
  std::string description;
};

struct PrDisplayPlane {
  std::string xml_id;
  bool has_order{false};
  int order{0};
  std::string description;
};

struct PrDrawingPriority {
  std::string xml_id;
  bool has_priority{false};
  int priority{0};
  std::string description;
};

struct PrContextParameter {
  std::string xml_id;
  PrParameterType parameter_type{PrParameterType::Boolean};
  bool has_default_value{false};
  std::string default_value;
  std::string description;
};

struct PrAlertMessage {
  std::string xml_id;
  std::vector<PrNationalLanguageString> texts;
  std::string icon_symbol_xml_id;
};

struct PrAlertHighlight {
  std::string xml_id;
  bool has_style{false};
  PrHighlightStyle style{PrHighlightStyle::CautionHighlight};
  bool optional_flag{false};
  std::vector<std::string> viewing_group_xml_ids;
  std::string msg_xml_id;
};

struct PrAlertPriority {
  PrAlertPriorityType priority{PrAlertPriorityType::Caution};
  bool is_default{false};
  bool is_optional{false};
};

struct PrAlertInfo {
  std::vector<PrAlertPriority> priorities;
  std::string msg_xml_id;
  std::string highlight_xml_id;
};

struct PrAlert {
  std::string xml_id;
  std::vector<PrAlertInfo> route_monitor;
  std::vector<PrAlertInfo> route_plan;
  std::string description;
};

struct PortrayalRegister {
  PrRegisterMeta meta;
  std::vector<PrItemSchema> schemas;
  std::vector<PrVisualItem> visual_items;
  std::vector<PrColourValue> colour_values;
  std::vector<PrColourPalette> colour_palettes;
  std::vector<PrColourToken> colour_tokens;
  std::vector<PrFont> fonts;
  std::vector<PrDisplayMode> display_modes;
  std::vector<PrViewingGroupLayer> viewing_group_layers;
  std::vector<PrViewingGroup> viewing_groups;
  std::vector<PrDisplayPlane> display_planes;
  std::vector<PrDrawingPriority> drawing_priorities;
  std::vector<PrContextParameter> context_parameters;
  std::vector<PrAlertMessage> alert_messages;
  std::vector<PrAlertHighlight> alert_highlights;
  std::vector<PrAlert> alerts;
};

struct PrValidationIssue {
  PrIssueSeverity severity{PrIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct PortrayalRegisterReport {
  PrVerdict verdict{PrVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  int total_items{0};
  int schema_count{0};
  int visual_item_count{0};
  int colour_value_count{0};
  int colour_palette_count{0};
  int colour_token_count{0};
  int font_count{0};
  int display_control_count{0};
  int alert_component_count{0};
  std::vector<PrValidationIssue> issues;
};

bool is_valid_portrayal_xml_id(std::string_view id);
PrHighlightStyle infer_highlight_style(PrAlertPriorityType priority);

const char* pr_verdict_name(PrVerdict v);
const char* pr_item_type_name(PrItemType t);
const char* pr_file_type_name(PrFileType t);
const char* pr_font_type_name(PrFontType t);
const char* pr_image_type_name(PrImageType t);
const char* pr_alert_priority_name(PrAlertPriorityType t);
const char* pr_parameter_type_name(PrParameterType t);
const char* pr_highlight_style_name(PrHighlightStyle s);

PortrayalRegisterReport validate_portrayal_register(const PortrayalRegister& reg);
bool parse_portrayal_register_ini(std::string_view text, PortrayalRegister& out, std::string& error);
bool load_portrayal_register_file(const std::string& path, PortrayalRegister& out, std::string& error);
std::string format_portrayal_register_summary(const PortrayalRegisterReport& report);

} // namespace s100
