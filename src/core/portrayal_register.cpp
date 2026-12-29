#include "s100/portrayal_register.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

namespace s100 {
namespace {

std::string trim(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string lower(std::string_view sv) {
  std::string out;
  for (char c : sv) out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  return out;
}

std::vector<std::string> split_list(std::string_view raw) {
  std::vector<std::string> out;
  std::size_t pos = 0;
  while (pos <= raw.size()) {
    const std::size_t next = raw.find(',', pos);
    const std::string tok = trim(next == std::string_view::npos ? raw.substr(pos)
                                                               : raw.substr(pos, next - pos));
    if (!tok.empty()) out.push_back(tok);
    if (next == std::string_view::npos) break;
    pos = next + 1;
  }
  return out;
}

bool parse_int(std::string_view raw, int* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (end == s.c_str() || *end != '\0') return false;
  *out = static_cast<int>(v);
  return true;
}

bool parse_double(std::string_view raw, double* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end == s.c_str() || *end != '\0') return false;
  *out = v;
  return true;
}

bool parse_bool(std::string_view raw, bool* out) {
  const std::string s = lower(trim(raw));
  if (s == "true" || s == "1" || s == "yes") { *out = true; return true; }
  if (s == "false" || s == "0" || s == "no") { *out = false; return true; }
  return false;
}

bool is_schema_type(PrItemType t) {
  return t == PrItemType::SymbolSchema || t == PrItemType::LineStyleSchema ||
         t == PrItemType::AreaFillSchema || t == PrItemType::PixmapSchema ||
         t == PrItemType::ColourProfileSchema;
}

bool is_visual_kind(PrItemType t) {
  return t == PrItemType::Symbol || t == PrItemType::LineStyle ||
         t == PrItemType::AreaFill || t == PrItemType::Pixmap;
}

PrItemType expected_schema(PrItemType kind) {
  switch (kind) {
    case PrItemType::Symbol: return PrItemType::SymbolSchema;
    case PrItemType::LineStyle: return PrItemType::LineStyleSchema;
    case PrItemType::AreaFill: return PrItemType::AreaFillSchema;
    case PrItemType::Pixmap: return PrItemType::PixmapSchema;
    default: return PrItemType::ColourProfileSchema;
  }
}

bool parse_item_type(std::string_view raw, PrItemType* out) {
  const std::string s = lower(trim(raw));
  if (s == "pixmap") { *out = PrItemType::Pixmap; return true; }
  if (s == "colourvalue" || s == "colour_value") { *out = PrItemType::ColourValue; return true; }
  if (s == "colourtoken" || s == "colour_token") { *out = PrItemType::ColourToken; return true; }
  if (s == "colourpalette" || s == "colour_palette") { *out = PrItemType::ColourPalette; return true; }
  if (s == "symbol") { *out = PrItemType::Symbol; return true; }
  if (s == "linestyle" || s == "line_style") { *out = PrItemType::LineStyle; return true; }
  if (s == "areafill" || s == "area_fill") { *out = PrItemType::AreaFill; return true; }
  if (s == "font") { *out = PrItemType::Font; return true; }
  if (s == "viewinggroup" || s == "viewing_group") { *out = PrItemType::ViewingGroup; return true; }
  if (s == "viewinggrouplayer" || s == "viewing_group_layer") { *out = PrItemType::ViewingGroupLayer; return true; }
  if (s == "displaymode" || s == "display_mode") { *out = PrItemType::DisplayMode; return true; }
  if (s == "displayplane" || s == "display_plane") { *out = PrItemType::DisplayPlane; return true; }
  if (s == "contextparameter" || s == "context_parameter") { *out = PrItemType::ContextParameter; return true; }
  if (s == "symbolschema" || s == "symbol_schema") { *out = PrItemType::SymbolSchema; return true; }
  if (s == "linestyleschema" || s == "line_style_schema") { *out = PrItemType::LineStyleSchema; return true; }
  if (s == "areafillschema" || s == "area_fill_schema") { *out = PrItemType::AreaFillSchema; return true; }
  if (s == "pixmapschema" || s == "pixmap_schema") { *out = PrItemType::PixmapSchema; return true; }
  if (s == "colourprofileschema" || s == "colour_profile_schema") { *out = PrItemType::ColourProfileSchema; return true; }
  if (s == "drawingpriority" || s == "drawing_priority") { *out = PrItemType::DrawingPriority; return true; }
  if (s == "alert") { *out = PrItemType::Alert; return true; }
  if (s == "alertmessage" || s == "alert_message") { *out = PrItemType::AlertMessage; return true; }
  if (s == "alerthighlight" || s == "alert_highlight") { *out = PrItemType::AlertHighlight; return true; }
  return false;
}

bool parse_image_type(std::string_view raw, PrImageType* out) {
  const std::string s = lower(trim(raw));
  if (s == "jpg" || s == "jpeg") { *out = PrImageType::Jpg; return true; }
  if (s == "png") { *out = PrImageType::Png; return true; }
  if (s == "tif" || s == "tiff") { *out = PrImageType::Tif; return true; }
  return false;
}

bool parse_alert_priority(std::string_view raw, PrAlertPriorityType* out) {
  const std::string s = lower(trim(raw));
  if (s == "alarm") { *out = PrAlertPriorityType::Alarm; return true; }
  if (s == "warning") { *out = PrAlertPriorityType::Warning; return true; }
  if (s == "caution") { *out = PrAlertPriorityType::Caution; return true; }
  if (s == "indication") { *out = PrAlertPriorityType::Indication; return true; }
  return false;
}

bool parse_parameter_type(std::string_view raw, PrParameterType* out) {
  const std::string s = lower(trim(raw));
  if (s == "boolean" || s == "bool") { *out = PrParameterType::Boolean; return true; }
  if (s == "integer" || s == "int") { *out = PrParameterType::Integer; return true; }
  if (s == "double" || s == "real") { *out = PrParameterType::Double; return true; }
  if (s == "string" || s == "text") { *out = PrParameterType::String; return true; }
  if (s == "date") { *out = PrParameterType::Date; return true; }
  return false;
}

bool parse_highlight_style(std::string_view raw, PrHighlightStyle* out) {
  const std::string s = lower(trim(raw));
  if (s == "alarmhighlight" || s == "alarm_highlight" || s == "alarm") {
    *out = PrHighlightStyle::AlarmHighlight;
    return true;
  }
  if (s == "cautionhighlight" || s == "caution_highlight" || s == "caution") {
    *out = PrHighlightStyle::CautionHighlight;
    return true;
  }
  return false;
}

bool is_decimal_int(std::string_view raw) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  std::size_t i = 0;
  if (s[0] == '+' || s[0] == '-') ++i;
  if (i >= s.size()) return false;
  for (; i < s.size(); ++i) {
    if (s[i] < '0' || s[i] > '9') return false;
  }
  return true;
}

bool is_date_ymd(std::string_view raw) {
  const std::string s = trim(raw);
  if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
  for (std::size_t i : {0, 1, 2, 3, 5, 6, 8, 9}) {
    if (s[static_cast<std::size_t>(i)] < '0' || s[static_cast<std::size_t>(i)] > '9') return false;
  }
  const int m = std::stoi(s.substr(5, 2));
  const int d = std::stoi(s.substr(8, 2));
  return m >= 1 && m <= 12 && d >= 1 && d <= 31;
}

bool context_default_ok(PrParameterType t, const std::string& v) {
  switch (t) {
    case PrParameterType::Boolean: {
      const std::string s = lower(trim(v));
      return s == "true" || s == "false";
    }
    case PrParameterType::Integer:
      return is_decimal_int(v);
    case PrParameterType::Double: {
      double d = 0.0;
      return parse_double(v, &d) && std::isfinite(d);
    }
    case PrParameterType::String:
      return true;
    case PrParameterType::Date:
      return is_date_ymd(v);
  }
  return false;
}

bool is_lang3(const std::string& s) {
  if (s.size() != 3) return false;
  for (char c : s) {
    if (c < 'a' || c > 'z') return false;
  }
  return true;
}

} // namespace

bool is_valid_portrayal_xml_id(std::string_view id) {
  if (id.empty()) return false;
  const unsigned char c0 = static_cast<unsigned char>(id[0]);
  if (!((c0 >= 'A' && c0 <= 'Z') || (c0 >= 'a' && c0 <= 'z') || c0 == '_')) return false;
  for (std::size_t i = 1; i < id.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(id[i]);
    const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                    (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-';
    if (!ok) return false;
  }
  return true;
}

PrHighlightStyle infer_highlight_style(PrAlertPriorityType priority) {
  return priority == PrAlertPriorityType::Alarm ? PrHighlightStyle::AlarmHighlight
                                                : PrHighlightStyle::CautionHighlight;
}

const char* pr_verdict_name(PrVerdict v) {
  switch (v) {
    case PrVerdict::Valid: return "Valid";
    case PrVerdict::Warning: return "Warning";
    case PrVerdict::Invalid: return "Invalid";
  }
  return "Invalid";
}

const char* pr_item_type_name(PrItemType t) {
  switch (t) {
    case PrItemType::Pixmap: return "Pixmap";
    case PrItemType::ColourValue: return "ColourValue";
    case PrItemType::ColourToken: return "ColourToken";
    case PrItemType::ColourPalette: return "ColourPalette";
    case PrItemType::Symbol: return "Symbol";
    case PrItemType::LineStyle: return "LineStyle";
    case PrItemType::AreaFill: return "AreaFill";
    case PrItemType::Font: return "Font";
    case PrItemType::ViewingGroup: return "ViewingGroup";
    case PrItemType::ViewingGroupLayer: return "ViewingGroupLayer";
    case PrItemType::DisplayMode: return "DisplayMode";
    case PrItemType::DisplayPlane: return "DisplayPlane";
    case PrItemType::ContextParameter: return "ContextParameter";
    case PrItemType::SymbolSchema: return "SymbolSchema";
    case PrItemType::LineStyleSchema: return "LineStyleSchema";
    case PrItemType::AreaFillSchema: return "AreaFillSchema";
    case PrItemType::PixmapSchema: return "PixmapSchema";
    case PrItemType::ColourProfileSchema: return "ColourProfileSchema";
    case PrItemType::DrawingPriority: return "DrawingPriority";
    case PrItemType::Alert: return "Alert";
    case PrItemType::AlertMessage: return "AlertMessage";
    case PrItemType::AlertHighlight: return "AlertHighlight";
  }
  return "Unknown";
}

const char* pr_file_type_name(PrFileType t) {
  switch (t) {
    case PrFileType::Docx: return "docx";
    case PrFileType::Zip: return "zip";
    case PrFileType::Xlsx: return "xlsx";
  }
  return "unknown";
}

const char* pr_font_type_name(PrFontType) { return "ttf"; }

const char* pr_image_type_name(PrImageType t) {
  switch (t) {
    case PrImageType::Jpg: return "jpg";
    case PrImageType::Png: return "png";
    case PrImageType::Tif: return "tif";
  }
  return "unknown";
}

const char* pr_alert_priority_name(PrAlertPriorityType t) {
  switch (t) {
    case PrAlertPriorityType::Alarm: return "alarm";
    case PrAlertPriorityType::Warning: return "warning";
    case PrAlertPriorityType::Caution: return "caution";
    case PrAlertPriorityType::Indication: return "indication";
  }
  return "unknown";
}

const char* pr_parameter_type_name(PrParameterType t) {
  switch (t) {
    case PrParameterType::Boolean: return "boolean";
    case PrParameterType::Integer: return "integer";
    case PrParameterType::Double: return "double";
    case PrParameterType::String: return "string";
    case PrParameterType::Date: return "date";
  }
  return "unknown";
}

const char* pr_highlight_style_name(PrHighlightStyle s) {
  switch (s) {
    case PrHighlightStyle::AlarmHighlight: return "alarmHighlight";
    case PrHighlightStyle::CautionHighlight: return "cautionHighlight";
  }
  return "unknown";
}

PortrayalRegisterReport validate_portrayal_register(const PortrayalRegister& reg) {
  PortrayalRegisterReport rep;
  rep.schema_count = static_cast<int>(reg.schemas.size());
  rep.visual_item_count = static_cast<int>(reg.visual_items.size());
  rep.colour_value_count = static_cast<int>(reg.colour_values.size());
  rep.colour_palette_count = static_cast<int>(reg.colour_palettes.size());
  rep.colour_token_count = static_cast<int>(reg.colour_tokens.size());
  rep.font_count = static_cast<int>(reg.fonts.size());
  rep.display_control_count = static_cast<int>(
      reg.display_modes.size() + reg.viewing_group_layers.size() + reg.viewing_groups.size() +
      reg.display_planes.size() + reg.drawing_priorities.size() + reg.context_parameters.size());
  rep.alert_component_count = static_cast<int>(
      reg.alerts.size() + reg.alert_messages.size() + reg.alert_highlights.size());
  rep.total_items = rep.schema_count + rep.visual_item_count + rep.colour_value_count +
                    rep.colour_palette_count + rep.colour_token_count + rep.font_count +
                    rep.display_control_count + rep.alert_component_count;

  auto add = [&](PrIssueSeverity sev, std::string code, std::string subject, std::string msg) {
    if (sev == PrIssueSeverity::Invalid) ++rep.invalid_count;
    else ++rep.warning_count;
    rep.issues.push_back({sev, std::move(code), std::move(subject), std::move(msg)});
  };

  if (trim(reg.meta.owner_short_name).empty() || trim(reg.meta.owner_full_name).empty() ||
      trim(reg.meta.domain_name).empty() || trim(reg.meta.domain_description).empty()) {
    add(PrIssueSeverity::Invalid, "MissingRegisterMeta", "register",
        "owner_short_name, owner_full_name, domain_name and domain_description are required");
  }

  std::map<std::string, int> id_counts;
  auto note_id = [&](const std::string& id, const std::string& subject) {
    if (!is_valid_portrayal_xml_id(id)) {
      add(PrIssueSeverity::Invalid, "InvalidXmlId", subject, "Invalid xmlID '" + id + "'");
    }
    if (!id.empty()) ++id_counts[id];
  };

  std::map<std::string, PrItemType> schemas;
  std::set<std::string> symbols, tokens, colour_values, palettes, modes, layers, groups, messages, highlights;

  for (const auto& s : reg.schemas) {
    note_id(s.xml_id, "schema." + s.xml_id);
    if (!is_schema_type(s.schema_type) || trim(s.xml_schema_ref).empty()) {
      add(PrIssueSeverity::Invalid, "InvalidSchemaItem", "schema." + s.xml_id,
          "Schema must be one of the five schema subtypes and have a non-empty xml_schema_ref");
    }
    schemas[s.xml_id] = s.schema_type;
  }
  for (const auto& v : reg.visual_items) {
    note_id(v.xml_id, "visual." + v.xml_id);
    if (v.kind == PrItemType::Symbol) symbols.insert(v.xml_id);
  }
  for (const auto& c : reg.colour_values) {
    note_id(c.xml_id, "colour_value." + c.xml_id);
    colour_values.insert(c.xml_id);
  }
  for (const auto& p : reg.colour_palettes) {
    note_id(p.xml_id, "colour_palette." + p.xml_id);
    palettes.insert(p.xml_id);
  }
  for (const auto& t : reg.colour_tokens) {
    note_id(t.xml_id, "colour_token." + t.xml_id);
    tokens.insert(t.xml_id);
  }
  for (const auto& f : reg.fonts) note_id(f.xml_id, "font." + f.xml_id);
  for (const auto& m : reg.display_modes) {
    note_id(m.xml_id, "display_mode." + m.xml_id);
    modes.insert(m.xml_id);
  }
  for (const auto& l : reg.viewing_group_layers) {
    note_id(l.xml_id, "viewing_group_layer." + l.xml_id);
    layers.insert(l.xml_id);
  }
  for (const auto& g : reg.viewing_groups) {
    note_id(g.xml_id, "viewing_group." + g.xml_id);
    groups.insert(g.xml_id);
  }
  for (const auto& p : reg.display_planes) note_id(p.xml_id, "display_plane." + p.xml_id);
  for (const auto& p : reg.drawing_priorities) note_id(p.xml_id, "drawing_priority." + p.xml_id);
  for (const auto& p : reg.context_parameters) note_id(p.xml_id, "context_parameter." + p.xml_id);
  for (const auto& m : reg.alert_messages) {
    note_id(m.xml_id, "alert_message." + m.xml_id);
    messages.insert(m.xml_id);
  }
  for (const auto& h : reg.alert_highlights) {
    note_id(h.xml_id, "alert_highlight." + h.xml_id);
    highlights.insert(h.xml_id);
  }
  for (const auto& a : reg.alerts) note_id(a.xml_id, "alert." + a.xml_id);

  for (const auto& kv : id_counts) {
    if (kv.second > 1) {
      add(PrIssueSeverity::Invalid, "DuplicateXmlId", kv.first,
          "Duplicate xmlID '" + kv.first + "'");
    }
  }

  for (const auto& v : reg.visual_items) {
    const std::string subj = "visual." + v.xml_id;
    if (!is_visual_kind(v.kind)) {
      add(PrIssueSeverity::Invalid, "VisualSchemaMismatch", subj,
          "Visual item kind must be Symbol, LineStyle, AreaFill or Pixmap");
    } else {
      auto it = schemas.find(v.item_schema_xml_id);
      if (trim(v.item_schema_xml_id).empty() || it == schemas.end() ||
          it->second != expected_schema(v.kind)) {
        add(PrIssueSeverity::Invalid, "VisualSchemaMismatch", subj,
            "item_schema_xml_id must resolve to the matching schema subtype");
      }
    }
    const bool pref = !trim(v.preview_image_ref).empty();
    if (pref != v.has_preview_type) {
      add(PrIssueSeverity::Invalid, "ImageTypePairingError", subj,
          "preview_image_ref and preview image type must be paired");
    }
    const bool eref = !trim(v.engineering_image_ref).empty();
    if (eref != v.has_engineering_image_type) {
      add(PrIssueSeverity::Invalid, "ImageTypePairingError", subj,
          "engineering_image_ref and engineering image type must be paired");
    }
    for (const auto& tok : v.colour_token_xml_ids) {
      if (tokens.find(tok) == tokens.end()) {
        add(PrIssueSeverity::Invalid, "UnresolvedColourToken", subj,
            "Unresolved colour token '" + tok + "'");
      }
    }
    if (!v.symbol_xml_ids.empty()) {
      if (v.kind != PrItemType::LineStyle && v.kind != PrItemType::AreaFill) {
        add(PrIssueSeverity::Invalid, "InvalidSymbolDependency", subj,
            "symbol dependencies are only allowed on LineStyle and AreaFill");
      } else {
        for (const auto& sid : v.symbol_xml_ids) {
          if (symbols.find(sid) == symbols.end()) {
            add(PrIssueSeverity::Invalid, "InvalidSymbolDependency", subj,
                "Unresolved symbol dependency '" + sid + "'");
          }
        }
      }
    }
  }

  for (const auto& c : reg.colour_values) {
    const std::string subj = "colour_value." + c.xml_id;
    if (!c.has_srgb && !c.has_cie) {
      add(PrIssueSeverity::Invalid, "EmptyColourValue", subj, "ColourValue requires sRGB or CIE");
    }
    if (c.has_srgb) {
      if (c.srgb.red < 0 || c.srgb.red > 255 || c.srgb.green < 0 || c.srgb.green > 255 ||
          c.srgb.blue < 0 || c.srgb.blue > 255) {
        add(PrIssueSeverity::Invalid, "SrgbOutOfRange", subj, "sRGB components must be in [0, 255]");
      }
    }
    if (c.has_cie) {
      if (!std::isfinite(c.cie.x) || !std::isfinite(c.cie.y) || !std::isfinite(c.cie.L) ||
          c.cie.x < 0.0 || c.cie.x > 1.0 || c.cie.y < 0.0 || c.cie.y > 1.0 || c.cie.L < 0.0) {
        add(PrIssueSeverity::Invalid, "CieOutOfRange", subj,
            "CIE x/y must be in [0, 1] and L must be >= 0");
      }
    }
  }

  for (const auto& t : reg.colour_tokens) {
    const std::string subj = "colour_token." + t.xml_id;
    if (trim(t.token).empty() || t.values.empty()) {
      add(PrIssueSeverity::Invalid, "InvalidColourToken", subj,
          "ColourToken requires a non-empty token and at least one palette value");
    }
    for (const auto& pi : t.values) {
      bool bad = false;
      if (colour_values.find(pi.colour_value_xml_id) == colour_values.end()) bad = true;
      if (pi.palette_xml_ids.empty()) bad = true;
      for (const auto& pid : pi.palette_xml_ids) {
        if (palettes.find(pid) == palettes.end()) bad = true;
      }
      if (!std::isfinite(pi.transparency) || pi.transparency < 0.0 || pi.transparency > 1.0) bad = true;
      if (bad) {
        add(PrIssueSeverity::Invalid, "InvalidPaletteItem", subj,
            "PaletteItem requires a registered colour value, registered palettes, and transparency in [0, 1]");
      }
    }
    if (reg.meta.ecdis_intended && t.values.size() >= 1 && t.values.size() < 3 &&
        !trim(t.token).empty()) {
      add(PrIssueSeverity::Warning, "EcdisColourTokenTooFewPalettes", subj,
          "ECDIS colour token should provide at least 3 palette values");
    }
  }

  for (const auto& f : reg.fonts) {
    if (trim(f.font_file_ref).empty() || f.font_type_raw != "ttf") {
      add(PrIssueSeverity::Invalid, "InvalidFont", "font." + f.xml_id,
          "Font requires font_file_ref and font_type 'ttf'");
    }
  }

  for (const auto& l : reg.viewing_group_layers) {
    for (const auto& mid : l.display_mode_xml_ids) {
      if (modes.find(mid) == modes.end()) {
        add(PrIssueSeverity::Invalid, "UnresolvedDisplayRef", "viewing_group_layer." + l.xml_id,
            "Unresolved display mode '" + mid + "'");
      }
    }
  }
  for (const auto& g : reg.viewing_groups) {
    for (const auto& lid : g.viewing_group_layer_xml_ids) {
      if (layers.find(lid) == layers.end()) {
        add(PrIssueSeverity::Invalid, "UnresolvedDisplayRef", "viewing_group." + g.xml_id,
            "Unresolved viewing group layer '" + lid + "'");
      }
    }
  }

  std::map<int, int> plane_orders;
  for (const auto& p : reg.display_planes) {
    if (!p.has_order) {
      add(PrIssueSeverity::Invalid, "MissingOrderOrPriority", "display_plane." + p.xml_id,
          "DisplayPlane requires order");
    } else {
      ++plane_orders[p.order];
    }
  }
  for (const auto& kv : plane_orders) {
    if (kv.second > 1) {
      add(PrIssueSeverity::Warning, "DuplicateDisplayPlaneOrder",
          "display_plane.order." + std::to_string(kv.first),
          "Multiple display planes share order " + std::to_string(kv.first));
    }
  }
  for (const auto& p : reg.drawing_priorities) {
    if (!p.has_priority) {
      add(PrIssueSeverity::Invalid, "MissingOrderOrPriority", "drawing_priority." + p.xml_id,
          "DrawingPriority requires priority");
    }
  }
  for (const auto& p : reg.context_parameters) {
    if (p.has_default_value && !context_default_ok(p.parameter_type, p.default_value)) {
      add(PrIssueSeverity::Invalid, "InvalidContextDefault", "context_parameter." + p.xml_id,
          "Default value is incompatible with parameter_type");
    }
  }

  for (const auto& m : reg.alert_messages) {
    const std::string subj = "alert_message." + m.xml_id;
    bool ok = !m.texts.empty();
    bool has_eng = false;
    for (const auto& t : m.texts) {
      if (trim(t.text).empty() || !is_lang3(t.language)) ok = false;
      if (t.language == "eng" && !trim(t.text).empty()) has_eng = true;
    }
    if (!has_eng) ok = false;
    if (!m.icon_symbol_xml_id.empty() && symbols.find(m.icon_symbol_xml_id) == symbols.end()) ok = false;
    if (!ok) {
      add(PrIssueSeverity::Invalid, "InvalidAlertMessage", subj,
          "AlertMessage requires texts, a 3-letter language, an English message, and a valid icon symbol");
    }
  }

  for (const auto& h : reg.alert_highlights) {
    const std::string subj = "alert_highlight." + h.xml_id;
    bool ok = !h.viewing_group_xml_ids.empty();
    for (const auto& gid : h.viewing_group_xml_ids) {
      if (groups.find(gid) == groups.end()) ok = false;
    }
    if (!h.msg_xml_id.empty() && messages.find(h.msg_xml_id) == messages.end()) ok = false;
    if (!ok) {
      add(PrIssueSeverity::Invalid, "InvalidAlertHighlight", subj,
          "AlertHighlight requires registered viewing groups and an optional registered message");
    }
  }

  auto check_info = [&](const PrAlertInfo& info, const std::string& subj) {
    bool ok = !info.priorities.empty() && !trim(info.msg_xml_id).empty() &&
              messages.find(info.msg_xml_id) != messages.end();
    if (!info.highlight_xml_id.empty() && highlights.find(info.highlight_xml_id) == highlights.end()) {
      ok = false;
    }
    if (!ok) {
      add(PrIssueSeverity::Invalid, "InvalidAlert", subj,
          "AlertInfo requires priorities and a registered alert message");
    }
  };
  for (const auto& a : reg.alerts) {
    const std::string subj = "alert." + a.xml_id;
    if (a.route_monitor.empty() && a.route_plan.empty()) {
      add(PrIssueSeverity::Invalid, "InvalidAlert", subj,
          "Alert requires route_monitor or route_plan");
    }
    for (const auto& info : a.route_monitor) check_info(info, subj);
    for (const auto& info : a.route_plan) check_info(info, subj);
  }

  if (rep.invalid_count > 0) rep.verdict = PrVerdict::Invalid;
  else if (rep.warning_count > 0) rep.verdict = PrVerdict::Warning;
  else rep.verdict = PrVerdict::Valid;
  return rep;
}

namespace {

std::vector<std::string> split_pipe(const std::string& s) {
  std::vector<std::string> out;
  std::size_t pos = 0;
  while (true) {
    const std::size_t n = s.find('|', pos);
    if (n == std::string::npos) {
      out.push_back(s.substr(pos));
      break;
    }
    out.push_back(s.substr(pos, n - pos));
    pos = n + 1;
  }
  return out;
}

bool parse_alert_info_line(const std::string& val, PrAlertInfo* info, std::string& error, std::size_t line_no) {
  const auto parts = split_pipe(val);
  if (parts.size() < 2) {
    error = "line " + std::to_string(line_no) + ": alert info requires priorities|msg";
    return false;
  }
  for (const auto& tok : split_list(parts[0])) {
    PrAlertPriority p;
    if (!parse_alert_priority(tok, &p.priority)) {
      error = "line " + std::to_string(line_no) + ": invalid alert priority '" + tok + "'";
      return false;
    }
    info->priorities.push_back(p);
  }
  info->msg_xml_id = trim(parts[1]);
  if (parts.size() >= 3) info->highlight_xml_id = trim(parts[2]);
  return true;
}

} // namespace

bool parse_portrayal_register_ini(std::string_view text, PortrayalRegister& out, std::string& error) {
  PortrayalRegister reg;
  std::string sec;
  std::size_t idx = 0;
  bool seen = false;
  if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  std::size_t pos = 0;
  std::size_t line_no = 0;
  while (pos <= text.size()) {
    const std::size_t nl = text.find('\n', pos);
    std::string line = trim(nl == std::string_view::npos ? text.substr(pos) : text.substr(pos, nl - pos));
    ++line_no;
    pos = (nl == std::string_view::npos) ? text.size() + 1 : nl + 1;
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      sec = trim(line.substr(1, line.size() - 2));
      seen = true;
      if (sec == "register") {
        continue;
      } else if (sec == "schema") {
        idx = reg.schemas.size();
        reg.schemas.push_back({});
      } else if (sec == "visual_item") {
        idx = reg.visual_items.size();
        reg.visual_items.push_back({});
      } else if (sec == "colour_value") {
        idx = reg.colour_values.size();
        reg.colour_values.push_back({});
      } else if (sec == "colour_palette") {
        idx = reg.colour_palettes.size();
        reg.colour_palettes.push_back({});
      } else if (sec == "colour_token") {
        idx = reg.colour_tokens.size();
        reg.colour_tokens.push_back({});
      } else if (sec == "font") {
        idx = reg.fonts.size();
        reg.fonts.push_back({});
      } else if (sec == "display_mode") {
        idx = reg.display_modes.size();
        reg.display_modes.push_back({});
      } else if (sec == "viewing_group_layer") {
        idx = reg.viewing_group_layers.size();
        reg.viewing_group_layers.push_back({});
      } else if (sec == "viewing_group") {
        idx = reg.viewing_groups.size();
        reg.viewing_groups.push_back({});
      } else if (sec == "display_plane") {
        idx = reg.display_planes.size();
        reg.display_planes.push_back({});
      } else if (sec == "drawing_priority") {
        idx = reg.drawing_priorities.size();
        reg.drawing_priorities.push_back({});
      } else if (sec == "context_parameter") {
        idx = reg.context_parameters.size();
        reg.context_parameters.push_back({});
      } else if (sec == "alert_message") {
        idx = reg.alert_messages.size();
        reg.alert_messages.push_back({});
      } else if (sec == "alert_highlight") {
        idx = reg.alert_highlights.size();
        reg.alert_highlights.push_back({});
      } else if (sec == "alert") {
        idx = reg.alerts.size();
        reg.alerts.push_back({});
      } else {
        error = "line " + std::to_string(line_no) + ": unknown section '[" + sec + "]'";
        return false;
      }
      continue;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos || sec.empty()) {
      error = "line " + std::to_string(line_no) + ": expected key=value inside a section";
      return false;
    }
    const std::string key = lower(trim(line.substr(0, eq)));
    const std::string val = trim(line.substr(eq + 1));
    auto bad = [&](const std::string& why) {
      error = "line " + std::to_string(line_no) + ": " + why;
      return false;
    };

    if (sec == "register") {
      if (key == "name") reg.meta.name = val;
      else if (key == "owner_short_name") reg.meta.owner_short_name = val;
      else if (key == "owner_full_name") reg.meta.owner_full_name = val;
      else if (key == "domain_name") reg.meta.domain_name = val;
      else if (key == "domain_description") reg.meta.domain_description = val;
      else if (key == "ecdis_intended") {
        if (!parse_bool(val, &reg.meta.ecdis_intended)) return bad("invalid bool");
      } else return bad("unknown register key '" + key + "'");
    } else if (sec == "schema") {
      auto& s = reg.schemas[idx];
      if (key == "xml_id") s.xml_id = val;
      else if (key == "schema_type" || key == "type") {
        if (!parse_item_type(val, &s.schema_type)) return bad("invalid schema_type");
      } else if (key == "xml_schema_ref") s.xml_schema_ref = val;
      else if (key == "description") s.description = val;
      else return bad("unknown schema key '" + key + "'");
    } else if (sec == "visual_item") {
      auto& v = reg.visual_items[idx];
      if (key == "xml_id") v.xml_id = val;
      else if (key == "kind" || key == "type") {
        if (!parse_item_type(val, &v.kind)) return bad("invalid visual kind");
      } else if (key == "item_schema_xml_id" || key == "item_schema") v.item_schema_xml_id = val;
      else if (key == "item_detail_ref") v.item_detail_ref = val;
      else if (key == "preview_image_ref") v.preview_image_ref = val;
      else if (key == "preview_type") {
        if (!parse_image_type(val, &v.preview_type)) return bad("invalid preview_type");
        v.has_preview_type = true;
      } else if (key == "engineering_image_ref") v.engineering_image_ref = val;
      else if (key == "engineering_image_type") {
        if (!parse_image_type(val, &v.engineering_image_type)) return bad("invalid engineering_image_type");
        v.has_engineering_image_type = true;
      } else if (key == "colour_tokens" || key == "colour_token_xml_ids") v.colour_token_xml_ids = split_list(val);
      else if (key == "symbols" || key == "symbol_xml_ids") v.symbol_xml_ids = split_list(val);
      else if (key == "description") v.description = val;
      else return bad("unknown visual_item key '" + key + "'");
    } else if (sec == "colour_value") {
      auto& c = reg.colour_values[idx];
      if (key == "xml_id") c.xml_id = val;
      else if (key == "srgb") {
        const auto p = split_list(val);
        if (p.size() != 3 || !parse_int(p[0], &c.srgb.red) || !parse_int(p[1], &c.srgb.green) ||
            !parse_int(p[2], &c.srgb.blue)) return bad("invalid srgb");
        c.has_srgb = true;
      } else if (key == "cie") {
        const auto p = split_list(val);
        if (p.size() != 3 || !parse_double(p[0], &c.cie.x) || !parse_double(p[1], &c.cie.y) ||
            !parse_double(p[2], &c.cie.L)) return bad("invalid cie");
        c.has_cie = true;
      } else if (key == "description") c.description = val;
      else return bad("unknown colour_value key '" + key + "'");
    } else if (sec == "colour_palette") {
      auto& p = reg.colour_palettes[idx];
      if (key == "xml_id") p.xml_id = val;
      else if (key == "description") p.description = val;
      else return bad("unknown colour_palette key '" + key + "'");
    } else if (sec == "colour_token") {
      auto& t = reg.colour_tokens[idx];
      if (key == "xml_id") t.xml_id = val;
      else if (key == "token") t.token = val;
      else if (key == "description") t.description = val;
      else if (key == "value") {
        const auto p = split_pipe(val);
        if (p.size() < 2) return bad("value requires colour|palettes");
        PrPaletteItem pi;
        pi.colour_value_xml_id = trim(p[0]);
        pi.palette_xml_ids = split_list(p[1]);
        if (p.size() >= 3 && !trim(p[2]).empty()) {
          if (!parse_double(p[2], &pi.transparency)) return bad("invalid transparency");
        }
        t.values.push_back(std::move(pi));
      } else return bad("unknown colour_token key '" + key + "'");
    } else if (sec == "font") {
      auto& f = reg.fonts[idx];
      if (key == "xml_id") f.xml_id = val;
      else if (key == "font_file_ref") f.font_file_ref = val;
      else if (key == "font_type" || key == "font_type_raw") f.font_type_raw = val;
      else if (key == "description") f.description = val;
      else return bad("unknown font key '" + key + "'");
    } else if (sec == "display_mode") {
      auto& m = reg.display_modes[idx];
      if (key == "xml_id") m.xml_id = val;
      else if (key == "description") m.description = val;
      else return bad("unknown display_mode key '" + key + "'");
    } else if (sec == "viewing_group_layer") {
      auto& l = reg.viewing_group_layers[idx];
      if (key == "xml_id") l.xml_id = val;
      else if (key == "display_modes") l.display_mode_xml_ids = split_list(val);
      else if (key == "description") l.description = val;
      else return bad("unknown viewing_group_layer key '" + key + "'");
    } else if (sec == "viewing_group") {
      auto& g = reg.viewing_groups[idx];
      if (key == "xml_id") g.xml_id = val;
      else if (key == "foundation_mode") {
        if (!parse_bool(val, &g.foundation_mode)) return bad("invalid bool");
      } else if (key == "viewing_group_layers") g.viewing_group_layer_xml_ids = split_list(val);
      else if (key == "description") g.description = val;
      else return bad("unknown viewing_group key '" + key + "'");
    } else if (sec == "display_plane") {
      auto& p = reg.display_planes[idx];
      if (key == "xml_id") p.xml_id = val;
      else if (key == "order") {
        if (!parse_int(val, &p.order)) return bad("invalid order");
        p.has_order = true;
      } else if (key == "description") p.description = val;
      else return bad("unknown display_plane key '" + key + "'");
    } else if (sec == "drawing_priority") {
      auto& p = reg.drawing_priorities[idx];
      if (key == "xml_id") p.xml_id = val;
      else if (key == "priority") {
        if (!parse_int(val, &p.priority)) return bad("invalid priority");
        p.has_priority = true;
      } else if (key == "description") p.description = val;
      else return bad("unknown drawing_priority key '" + key + "'");
    } else if (sec == "context_parameter") {
      auto& p = reg.context_parameters[idx];
      if (key == "xml_id") p.xml_id = val;
      else if (key == "parameter_type") {
        if (!parse_parameter_type(val, &p.parameter_type)) return bad("invalid parameter_type");
      } else if (key == "default_value") {
        p.default_value = val;
        p.has_default_value = true;
      } else if (key == "description") p.description = val;
      else return bad("unknown context_parameter key '" + key + "'");
    } else if (sec == "alert_message") {
      auto& m = reg.alert_messages[idx];
      if (key == "xml_id") m.xml_id = val;
      else if (key == "icon_symbol" || key == "icon_symbol_xml_id") m.icon_symbol_xml_id = val;
      else if (key == "text") {
        PrNationalLanguageString n;
        const auto bar = val.find('|');
        if (bar == std::string::npos) {
          n.language = "eng";
          n.text = val;
        } else {
          n.language = trim(val.substr(0, bar));
          n.text = trim(val.substr(bar + 1));
        }
        m.texts.push_back(std::move(n));
      } else return bad("unknown alert_message key '" + key + "'");
    } else if (sec == "alert_highlight") {
      auto& h = reg.alert_highlights[idx];
      if (key == "xml_id") h.xml_id = val;
      else if (key == "style") {
        if (!parse_highlight_style(val, &h.style)) return bad("invalid highlight style");
        h.has_style = true;
      } else if (key == "optional" || key == "optional_flag") {
        if (!parse_bool(val, &h.optional_flag)) return bad("invalid bool");
      } else if (key == "viewing_groups") h.viewing_group_xml_ids = split_list(val);
      else if (key == "msg" || key == "msg_xml_id") h.msg_xml_id = val;
      else return bad("unknown alert_highlight key '" + key + "'");
    } else if (sec == "alert") {
      auto& a = reg.alerts[idx];
      if (key == "xml_id") a.xml_id = val;
      else if (key == "description") a.description = val;
      else if (key == "route_monitor") {
        PrAlertInfo info;
        if (!parse_alert_info_line(val, &info, error, line_no)) return false;
        a.route_monitor.push_back(std::move(info));
      } else if (key == "route_plan") {
        PrAlertInfo info;
        if (!parse_alert_info_line(val, &info, error, line_no)) return false;
        a.route_plan.push_back(std::move(info));
      } else return bad("unknown alert key '" + key + "'");
    }
  }

  if (!seen) {
    error = "empty portrayal register INI";
    return false;
  }
  out = std::move(reg);
  return true;
}

bool load_portrayal_register_file(const std::string& path, PortrayalRegister& out, std::string& error) {
  std::ifstream in(path, std::ios::in | std::ios::binary);
  if (!in.is_open()) {
    error = "cannot open file: " + path;
    return false;
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  return parse_portrayal_register_ini(ss.str(), out, error);
}

std::string format_portrayal_register_summary(const PortrayalRegisterReport& report) {
  std::ostringstream out;
  out << "S-100 Part 2b Portrayal Register Report\n";
  out << "verdict=" << pr_verdict_name(report.verdict) << "\n";
  out << "total_items=" << report.total_items << "\n";
  out << "schemas=" << report.schema_count << "\n";
  out << "visual_items=" << report.visual_item_count << "\n";
  out << "colour_values=" << report.colour_value_count << "\n";
  out << "colour_palettes=" << report.colour_palette_count << "\n";
  out << "colour_tokens=" << report.colour_token_count << "\n";
  out << "fonts=" << report.font_count << "\n";
  out << "display_controls=" << report.display_control_count << "\n";
  out << "alert_components=" << report.alert_component_count << "\n";
  out << "invalid_issues=" << report.invalid_count << "\n";
  out << "warning_issues=" << report.warning_count << "\n";
  for (const auto& i : report.issues) {
    out << "issue=" << (i.severity == PrIssueSeverity::Invalid ? "Invalid" : "Warning")
        << "|" << i.code << "|" << i.subject << "|" << i.message << "\n";
  }
  return out.str();
}

} // namespace s100
