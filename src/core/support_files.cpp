#include "s100/support_files.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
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

std::string trim_ascii(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string normalize_key(const std::string& file_name) {
  std::string clean = trim_ascii(file_name);
  // Strip file:/ or file:/// prefix if present.
  const std::string low = to_lower_ascii(clean);
  if (low.rfind("file:///", 0) == 0) {
    clean = clean.substr(8);
  } else if (low.rfind("file:/", 0) == 0) {
    clean = clean.substr(6);
  }
  // Extract basename across both '/' and '\'.
  const auto slash = clean.find_last_of("/\\");
  if (slash != std::string::npos) {
    clean = clean.substr(slash + 1);
  }
  return to_lower_ascii(clean);
}

std::string strip_file_uri_prefix(const std::string& raw) {
  std::string s = trim_ascii(raw);
  const std::string low = to_lower_ascii(s);
  if (low.rfind("file:///", 0) == 0) {
    s = s.substr(8);
  } else if (low.rfind("file:/", 0) == 0) {
    s = s.substr(6);
  }
  while (!s.empty() && (s.front() == '/' || s.front() == '\\')) {
    s.erase(s.begin());
  }
  return s;
}

SupportFileRevisionStatus parse_revision_status(const std::string& raw) {
  const std::string low = to_lower_ascii(trim_ascii(raw));
  if (low == "replacement" || low == "replace" || low == "update") {
    return SupportFileRevisionStatus::Replacement;
  }
  if (low == "deletion" || low == "delete" || low == "remove") {
    return SupportFileRevisionStatus::Deletion;
  }
  return SupportFileRevisionStatus::New;
}

SupportFileFormat parse_format(const std::string& raw) {
  const std::string low = to_lower_ascii(trim_ascii(raw));
  if (low == "txt_utf-8" || low == "txt-utf-8" || low == "txt" || low == "text") {
    return SupportFileFormat::TxtUtf8;
  }
  if (low == "jpeg2000" || low == "jp2" || low == "j2k") {
    return SupportFileFormat::Jpeg2000;
  }
  if (low == "html" || low == "htm") return SupportFileFormat::Html;
  if (low == "xml") return SupportFileFormat::Xml;
  if (low == "xslt" || low == "xsl") return SupportFileFormat::Xslt;
  if (low == "video" || low == "mp4" || low == "mpeg") return SupportFileFormat::Video;
  if (low == "tiff" || low == "tif") return SupportFileFormat::Tiff;
  if (low == "pdf/aorua" || low == "pdf/a" || low == "pdf/ua" || low == "pdf") {
    return SupportFileFormat::PdfAorUa;
  }
  if (low == "lua") return SupportFileFormat::Lua;
  return SupportFileFormat::Other;
}

std::string child_text_local(const pugi::xml_node& parent, std::string_view lname) {
  for (pugi::xml_node child : parent.children()) {
    if (local_name(child.name()) == lname) {
      std::string direct = trim_ascii(child.text().as_string(""));
      if (!direct.empty()) return direct;
      // Handle nested CharacterString / text nodes (ISO 19115 / S-100 XML).
      for (pugi::xml_node gc : child.children()) {
        std::string gtxt = trim_ascii(gc.text().as_string(""));
        if (!gtxt.empty()) return gtxt;
      }
    }
  }
  return {};
}

void collect_support_nodes(const pugi::xml_node& node,
                           std::vector<pugi::xml_node>& out) {
  const auto ln = local_name(node.name());
  if (ln == "S100_SupportFileDiscoveryMetadata" ||
      ln == "supportFileDiscoveryMetadata") {
    // Prefer inner S100_SupportFileDiscoveryMetadata if wrapper contains one.
    bool has_nested = false;
    for (pugi::xml_node c : node.children()) {
      if (local_name(c.name()) == "S100_SupportFileDiscoveryMetadata") {
        has_nested = true;
        out.push_back(c);
      }
    }
    if (!has_nested) {
      out.push_back(node);
    }
    return;
  }
  for (pugi::xml_node child : node.children()) {
    collect_support_nodes(child, out);
  }
}

bool is_valid_utf8(std::string_view s) {
  std::size_t i = 0;
  const std::size_t n = s.size();
  while (i < n) {
    const auto c = static_cast<unsigned char>(s[i]);
    if (c <= 0x7F) {
      ++i;
    } else if ((c & 0xE0) == 0xC0) {
      if (i + 1 >= n) return false;
      const auto c1 = static_cast<unsigned char>(s[i + 1]);
      if ((c1 & 0xC0) != 0x80 || c < 0xC2) return false;
      i += 2;
    } else if ((c & 0xF0) == 0xE0) {
      if (i + 2 >= n) return false;
      const auto c1 = static_cast<unsigned char>(s[i + 1]);
      const auto c2 = static_cast<unsigned char>(s[i + 2]);
      if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80) return false;
      if (c == 0xE0 && c1 < 0xA0) return false;
      if (c == 0xED && c1 >= 0xA0) return false;
      i += 3;
    } else if ((c & 0xF8) == 0xF0) {
      if (i + 3 >= n) return false;
      const auto c1 = static_cast<unsigned char>(s[i + 1]);
      const auto c2 = static_cast<unsigned char>(s[i + 2]);
      const auto c3 = static_cast<unsigned char>(s[i + 3]);
      if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80) {
        return false;
      }
      if (c == 0xF0 && c1 < 0x90) return false;
      if (c > 0xF4 || (c == 0xF4 && c1 > 0x8F)) return false;
      i += 4;
    } else {
      return false;
    }
  }
  return true;
}

std::string sanitize_control_chars(std::string_view raw) {
  std::string out;
  out.reserve(raw.size());
  for (std::size_t i = 0; i < raw.size(); ++i) {
    const auto c = static_cast<unsigned char>(raw[i]);
    if (c == '\r') {
      if (i + 1 < raw.size() && raw[i + 1] == '\n') continue;
      out.push_back('\n');
    } else if (c == '\n' || c == '\t') {
      out.push_back(static_cast<char>(c));
    } else if (c < 0x20 || c == 0x7F) {
      continue;  // strip unsafe control characters
    } else {
      out.push_back(static_cast<char>(c));
    }
  }
  return out;
}

std::string sniff_magic(const std::vector<unsigned char>& hdr) {
  const auto n = hdr.size();
  if (n >= 4) {
    if ((hdr[0] == 'I' && hdr[1] == 'I' && hdr[2] == 0x2A && hdr[3] == 0x00) ||
        (hdr[0] == 'M' && hdr[1] == 'M' && hdr[2] == 0x00 && hdr[3] == 0x2A)) {
      return "TIFF";
    }
    if (hdr[0] == 0xFF && hdr[1] == 0x4F && hdr[2] == 0xFF && hdr[3] == 0x51) {
      return "JPEG2000";
    }
  }
  if (n >= 8) {
    if (hdr[0] == 0x00 && hdr[1] == 0x00 && hdr[2] == 0x00 && hdr[3] == 0x0C &&
        hdr[4] == 0x6A && hdr[5] == 0x50 && hdr[6] == 0x20 && hdr[7] == 0x20) {
      return "JPEG2000";
    }
    if (hdr[0] == 0x89 && hdr[1] == 0x50 && hdr[2] == 0x4E && hdr[3] == 0x47 &&
        hdr[4] == 0x0D && hdr[5] == 0x0A && hdr[6] == 0x1A && hdr[7] == 0x0A) {
      return "PNG";
    }
  }
  if (n >= 3 && hdr[0] == 0xFF && hdr[1] == 0xD8 && hdr[2] == 0xFF) {
    return "JPEG";
  }
  if (n >= 5 && hdr[0] == '%' && hdr[1] == 'P' && hdr[2] == 'D' &&
      hdr[3] == 'F' && hdr[4] == '-') {
    return "PDF";
  }
  return "UNKNOWN";
}

bool is_support_attr_key(const std::string& key) {
  const std::string low = to_lower_ascii(trim_ascii(key));
  return low == "filereference" || low == "pictorialrepresentation" ||
         low == "textcontent" || low == "supportfile";
}

}  // namespace

std::string support_file_format_name(SupportFileFormat fmt) {
  switch (fmt) {
    case SupportFileFormat::TxtUtf8: return "TXT_UTF-8";
    case SupportFileFormat::Jpeg2000: return "JPEG2000";
    case SupportFileFormat::Html: return "HTML";
    case SupportFileFormat::Xml: return "XML";
    case SupportFileFormat::Xslt: return "XSLT";
    case SupportFileFormat::Video: return "VIDEO";
    case SupportFileFormat::Tiff: return "TIFF";
    case SupportFileFormat::PdfAorUa: return "PDF/AorUA";
    case SupportFileFormat::Lua: return "LUA";
    case SupportFileFormat::Other: return "other";
  }
  return "other";
}

std::string support_file_status_name(SupportFileEntryStatus status) {
  switch (status) {
    case SupportFileEntryStatus::Active: return "Active";
    case SupportFileEntryStatus::Replaced: return "Replaced";
    case SupportFileEntryStatus::RetainedInUse: return "RetainedInUse";
    case SupportFileEntryStatus::Deleted: return "Deleted";
  }
  return "Active";
}

std::string support_file_revision_name(SupportFileRevisionStatus rev) {
  switch (rev) {
    case SupportFileRevisionStatus::New: return "new";
    case SupportFileRevisionStatus::Replacement: return "replacement";
    case SupportFileRevisionStatus::Deletion: return "deletion";
  }
  return "new";
}

bool parse_support_file_catalog(const std::filesystem::path& catalog_or_dir,
                                std::vector<SupportFileDiscovery>& out,
                                LoadError* err) {
  out.clear();
  std::filesystem::path catalog_path = catalog_or_dir;
  if (std::filesystem::is_directory(catalog_or_dir)) {
    const auto upper = catalog_or_dir / "CATALOG.XML";
    const auto lower = catalog_or_dir / "catalog.xml";
    if (std::filesystem::is_regular_file(upper)) {
      catalog_path = upper;
    } else if (std::filesystem::is_regular_file(lower)) {
      catalog_path = lower;
    } else {
      if (err) {
        err->message = "CATALOG.XML not found in directory: " +
                       catalog_or_dir.string();
      }
      return false;
    }
  }

  if (!std::filesystem::is_regular_file(catalog_path)) {
    if (err) {
      err->message = "support file catalog not found: " + catalog_path.string();
    }
    return false;
  }

  pugi::xml_document doc;
  const pugi::xml_parse_result pres = doc.load_file(catalog_path.c_str());
  if (!pres) {
    if (err) {
      err->message = std::string("failed to parse CATALOG.XML: ") +
                     pres.description();
    }
    return false;
  }

  const std::filesystem::path root_dir = catalog_path.parent_path();
  std::vector<pugi::xml_node> nodes;
  collect_support_nodes(doc.document_element(), nodes);

  for (const pugi::xml_node& node : nodes) {
    SupportFileDiscovery d;
    d.file_name = child_text_local(node, "fileName");
    if (d.file_name.empty()) continue;

    const std::string rel = strip_file_uri_prefix(d.file_name);
    const std::filesystem::path direct = root_dir / rel;
    if (std::filesystem::is_regular_file(direct)) {
      d.resolved_path = direct;
    } else {
      const std::filesystem::path sub = root_dir / "SupportFiles" / rel;
      d.resolved_path = std::filesystem::is_regular_file(sub) ? sub : direct;
    }

    d.revision_status =
        parse_revision_status(child_text_local(node, "revisionStatus"));
    const std::string ed_str = child_text_local(node, "editionNumber");
    if (!ed_str.empty()) {
      try {
        d.edition_number = std::stoi(ed_str);
      } catch (...) {
        d.edition_number = 1;
      }
    }
    d.issue_date = child_text_local(node, "issueDate");
    d.data_type = child_text_local(node, "dataType");
    d.format = parse_format(d.data_type);
    d.other_data_type_description =
        child_text_local(node, "otherDataTypeDescription");
    d.comment = child_text_local(node, "comment");
    const std::string cf = to_lower_ascii(child_text_local(node, "compressionFlag"));
    d.compression_flag = (cf == "true" || cf == "1");
    d.default_locale = child_text_local(node, "defaultLocale");
    d.resource_purpose = child_text_local(node, "resourcePurpose");

    for (pugi::xml_node child : node.children()) {
      if (local_name(child.name()) == "supportedResource") {
        std::string res = trim_ascii(child.text().as_string(""));
        if (res.empty()) {
          for (pugi::xml_node gc : child.children()) {
            res = trim_ascii(gc.text().as_string(""));
            if (!res.empty()) break;
          }
        }
        if (!res.empty()) d.supported_resources.push_back(res);
      }
    }

    out.push_back(std::move(d));
  }

  return true;
}

bool SupportFileStore::apply_catalog(const std::filesystem::path& catalog_or_dir,
                                     LoadError* err) {
  std::vector<SupportFileDiscovery> discoveries;
  if (!parse_support_file_catalog(catalog_or_dir, discoveries, err)) {
    return false;
  }
  apply_discoveries(discoveries);
  return true;
}

void SupportFileStore::apply_discoveries(
    const std::vector<SupportFileDiscovery>& discoveries) {
  for (const auto& d : discoveries) {
    const std::string key = normalize_key(d.file_name);
    if (key.empty()) continue;

    if (d.revision_status == SupportFileRevisionStatus::New) {
      auto& rec = records_[key];
      rec.key = key;
      rec.file_name = d.file_name;
      rec.resolved_path = d.resolved_path;
      rec.edition_number = d.edition_number;
      rec.issue_date = d.issue_date;
      rec.data_type = d.data_type;
      rec.format = d.format;
      rec.other_data_type_description = d.other_data_type_description;
      rec.comment = d.comment;
      rec.compression_flag = d.compression_flag;
      rec.default_locale = d.default_locale;
      rec.resource_purpose = d.resource_purpose;
      rec.status = SupportFileEntryStatus::Active;
      for (const auto& r : d.supported_resources) {
        rec.referrers.insert(r);
      }
      if (!std::filesystem::is_regular_file(rec.resolved_path)) {
        rec.diagnostics.push_back("missing file on disk: " +
                                  rec.resolved_path.string());
      }
    } else if (d.revision_status == SupportFileRevisionStatus::Replacement) {
      auto it = records_.find(key);
      if (it == records_.end()) {
        auto& rec = records_[key];
        rec.key = key;
        rec.file_name = d.file_name;
        rec.resolved_path = d.resolved_path;
        rec.edition_number = d.edition_number;
        rec.issue_date = d.issue_date;
        rec.data_type = d.data_type;
        rec.format = d.format;
        rec.other_data_type_description = d.other_data_type_description;
        rec.comment = d.comment;
        rec.compression_flag = d.compression_flag;
        rec.default_locale = d.default_locale;
        rec.resource_purpose = d.resource_purpose;
        rec.status = SupportFileEntryStatus::Replaced;
        for (const auto& r : d.supported_resources) rec.referrers.insert(r);
        rec.diagnostics.push_back("replacement received without prior new entry");
      } else {
        auto& rec = it->second;
        if (d.edition_number < rec.edition_number) {
          rec.diagnostics.push_back(
              "edition downgrade: " + std::to_string(rec.edition_number) +
              " -> " + std::to_string(d.edition_number));
        }
        rec.file_name = d.file_name;
        rec.resolved_path = d.resolved_path;
        rec.edition_number = d.edition_number;
        if (!d.issue_date.empty()) rec.issue_date = d.issue_date;
        if (!d.data_type.empty()) {
          rec.data_type = d.data_type;
          rec.format = d.format;
        }
        if (!d.other_data_type_description.empty()) {
          rec.other_data_type_description = d.other_data_type_description;
        }
        if (!d.comment.empty()) rec.comment = d.comment;
        rec.compression_flag = d.compression_flag;
        if (!d.default_locale.empty()) rec.default_locale = d.default_locale;
        if (!d.resource_purpose.empty()) rec.resource_purpose = d.resource_purpose;
        rec.status = SupportFileEntryStatus::Replaced;
        for (const auto& r : d.supported_resources) rec.referrers.insert(r);
        if (!std::filesystem::is_regular_file(rec.resolved_path)) {
          rec.diagnostics.push_back("replacement file missing on disk: " +
                                    rec.resolved_path.string());
        }
      }
    } else if (d.revision_status == SupportFileRevisionStatus::Deletion) {
      auto it = records_.find(key);
      if (it == records_.end()) {
        // Record audit trail for deletion of unknown file.
        auto& rec = records_[key];
        rec.key = key;
        rec.file_name = d.file_name;
        rec.resolved_path = d.resolved_path;
        rec.edition_number = d.edition_number;
        rec.issue_date = d.issue_date;
        rec.data_type = d.data_type;
        rec.format = d.format;
        rec.status = SupportFileEntryStatus::Deleted;
        rec.diagnostics.push_back("deletion received for unregistered file");
      } else {
        auto& rec = it->second;
        for (const auto& r : d.supported_resources) {
          rec.referrers.erase(r);
        }
        if (rec.referrers.empty()) {
          rec.status = SupportFileEntryStatus::Deleted;
        } else {
          // S-98 §21.2: retain support file if another dataset/feature still references it.
          rec.status = SupportFileEntryStatus::RetainedInUse;
          std::ostringstream oss;
          oss << "deletion blocked (S-98 §21.2): still referenced by ";
          bool first = true;
          for (const auto& rem : rec.referrers) {
            if (!first) oss << ", ";
            oss << rem;
            first = false;
          }
          rec.diagnostics.push_back(oss.str());
        }
      }
    }
  }
}

void SupportFileStore::add_feature_reference(const std::string& file_name,
                                             const std::string& referrer) {
  const std::string key = normalize_key(file_name);
  auto it = records_.find(key);
  if (it != records_.end() && !referrer.empty()) {
    it->second.referrers.insert(referrer);
  }
}

void SupportFileStore::remove_dataset_references(const std::string& referrer) {
  for (auto& kv : records_) {
    auto& rec = kv.second;
    if (rec.referrers.erase(referrer) > 0) {
      if (rec.status == SupportFileEntryStatus::RetainedInUse &&
          rec.referrers.empty()) {
        rec.status = SupportFileEntryStatus::Deleted;
        rec.diagnostics.push_back(
            "last referrer removed; transitioned RetainedInUse -> Deleted");
      }
    }
  }
}

const SupportFileRecord* SupportFileStore::find(
    const std::string& file_name) const {
  const std::string key = normalize_key(file_name);
  const auto it = records_.find(key);
  return it == records_.end() ? nullptr : &it->second;
}

std::vector<const SupportFileRecord*> SupportFileStore::active_records() const {
  std::vector<const SupportFileRecord*> out;
  for (const auto& kv : records_) {
    if (kv.second.status != SupportFileEntryStatus::Deleted) {
      out.push_back(&kv.second);
    }
  }
  return out;
}

std::vector<const SupportFileRecord*> SupportFileStore::all_records() const {
  std::vector<const SupportFileRecord*> out;
  out.reserve(records_.size());
  for (const auto& kv : records_) {
    out.push_back(&kv.second);
  }
  return out;
}

std::vector<const SupportFileRecord*> find_support_files_for_attributes(
    const SupportFileStore& store,
    const std::map<std::string, std::string>& attributes) {
  std::vector<std::pair<std::string, std::string>> vec(attributes.begin(),
                                                       attributes.end());
  return find_support_files_for_attributes(store, vec);
}

std::vector<const SupportFileRecord*> find_support_files_for_attributes(
    const SupportFileStore& store,
    const std::vector<std::pair<std::string, std::string>>& attributes) {
  std::vector<const SupportFileRecord*> out;
  std::set<std::string> seen;
  for (const auto& kv : attributes) {
    if (!is_support_attr_key(kv.first)) continue;
    const std::string val = trim_ascii(kv.second);
    if (val.empty()) continue;
    const SupportFileRecord* rec = store.find(val);
    if (rec && rec->status != SupportFileEntryStatus::Deleted &&
        seen.insert(rec->key).second) {
      out.push_back(rec);
    }
  }
  return out;
}

SupportFileContentInspection inspect_support_file_content(
    const SupportFileRecord& record,
    std::size_t max_text_bytes) {
  SupportFileContentInspection out;
  if (!std::filesystem::is_regular_file(record.resolved_path)) {
    out.exists = false;
    out.sniffed_format = "UNKNOWN";
    out.format_consistent = false;
    out.summary = "File not found on disk: " + record.resolved_path.string();
    return out;
  }

  out.exists = true;
  std::error_code ec;
  out.file_size = static_cast<std::size_t>(
      std::filesystem::file_size(record.resolved_path, ec));

  std::ifstream ifs(record.resolved_path, std::ios::binary);
  if (!ifs) {
    out.exists = false;
    out.sniffed_format = "UNKNOWN";
    out.format_consistent = false;
    out.summary = "Failed to open support file";
    return out;
  }

  // Read magic header (up to 16 bytes)
  std::vector<unsigned char> hdr(16, 0);
  ifs.read(reinterpret_cast<char*>(hdr.data()), static_cast<std::streamsize>(hdr.size()));
  hdr.resize(static_cast<std::size_t>(ifs.gcount()));
  out.sniffed_format = sniff_magic(hdr);

  // Format-specific handling
  if (record.format == SupportFileFormat::TxtUtf8 ||
      record.format == SupportFileFormat::Xml ||
      record.format == SupportFileFormat::Html) {
    ifs.clear();
    ifs.seekg(0, std::ios::beg);
    const std::size_t to_read = std::min(out.file_size, max_text_bytes);
    std::string raw(to_read, '\0');
    if (to_read > 0) {
      ifs.read(raw.data(), static_cast<std::streamsize>(to_read));
      raw.resize(static_cast<std::size_t>(ifs.gcount()));
    }
    out.truncated = (out.file_size > max_text_bytes);
    out.valid_utf8 = is_valid_utf8(raw);
    out.sanitized_text = sanitize_control_chars(raw);
    if (out.sniffed_format == "UNKNOWN") {
      out.sniffed_format = "TEXT";
      out.format_consistent = true;
    } else {
      out.format_consistent = false;
    }
    std::ostringstream oss;
    oss << support_file_format_name(record.format) << " (" << out.file_size
        << " bytes, utf8=" << (out.valid_utf8 ? "ok" : "invalid") << ")";
    if (out.truncated) {
      oss << " [truncated to " << max_text_bytes << " bytes]";
    }
    out.summary = oss.str();
  } else if (record.format == SupportFileFormat::Tiff) {
    out.format_consistent = (out.sniffed_format == "TIFF");
    out.summary = "TIFF graphic (" + std::to_string(out.file_size) +
                  " bytes, sniff=" + out.sniffed_format + ")";
  } else if (record.format == SupportFileFormat::Jpeg2000) {
    out.format_consistent = (out.sniffed_format == "JPEG2000");
    out.summary = "JPEG2000 graphic (" + std::to_string(out.file_size) +
                  " bytes, sniff=" + out.sniffed_format + ")";
  } else if (record.format == SupportFileFormat::PdfAorUa) {
    out.format_consistent = (out.sniffed_format == "PDF");
    out.night_vision_warning = true;
    out.summary = "PDF/AorUA (" + std::to_string(out.file_size) +
                  " bytes) — S-100 Part 17 night-vision risk: bright PDF pages may impair night vision; metadata-only view.";
  } else if (record.format == SupportFileFormat::Video ||
             record.format == SupportFileFormat::Lua ||
             record.format == SupportFileFormat::Xslt) {
    out.format_consistent = true;
    out.summary = support_file_format_name(record.format) +
                  " (" + std::to_string(out.file_size) +
                  " bytes) — safe metadata-only summary (execution/playback disabled).";
  } else {
    // Other (e.g. PNG/JPEG or custom format)
    out.format_consistent = true;
    out.summary = "other (" + std::to_string(out.file_size) +
                  " bytes, sniff=" + out.sniffed_format + ")";
  }

  return out;
}

std::string format_support_files_text(const SupportFileStore& store) {
  const auto all = store.all_records();
  int c_active = 0, c_replaced = 0, c_retained = 0, c_deleted = 0;
  for (const auto* r : all) {
    switch (r->status) {
      case SupportFileEntryStatus::Active: ++c_active; break;
      case SupportFileEntryStatus::Replaced: ++c_replaced; break;
      case SupportFileEntryStatus::RetainedInUse: ++c_retained; break;
      case SupportFileEntryStatus::Deleted: ++c_deleted; break;
    }
  }

  std::ostringstream os;
  os << "Support Files (S-98 §21 & §15.2 / S-100 Part 17)\n";
  os << "Total: " << all.size()
     << " | Active: " << c_active
     << " | Replaced: " << c_replaced
     << " | RetainedInUse: " << c_retained
     << " | Deleted: " << c_deleted << "\n";

  for (const auto* r : all) {
    const auto insp = inspect_support_file_content(*r, 256);
    os << " - " << r->file_name
       << " | ed=" << r->edition_number
       << " | fmt=" << support_file_format_name(r->format)
       << " | status=" << support_file_status_name(r->status)
       << " | refs=" << r->referrers.size();
    if (!r->referrers.empty()) {
      os << " [";
      bool first = true;
      for (const auto& ref : r->referrers) {
        if (!first) os << ", ";
        os << ref;
        first = false;
      }
      os << "]";
    }
    os << "\n   " << insp.summary << "\n";
    if (!insp.sanitized_text.empty()) {
      std::string snippet = insp.sanitized_text;
      if (snippet.size() > 120) snippet = snippet.substr(0, 120) + "...";
      for (char& ch : snippet) {
        if (ch == '\n' || ch == '\t') ch = ' ';
      }
      os << "   preview: " << snippet << "\n";
    }
    for (const auto& diag : r->diagnostics) {
      os << "   diag: " << diag << "\n";
    }
  }
  return os.str();
}

}  // namespace s100
