#include "s100/catalogue_registry.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <sstream>
#include <string_view>
#include <tuple>

namespace s100 {
namespace {

std::string trim_ascii(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string to_lower_ascii(std::string s) {
  for (char& c : s) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return s;
}

std::string to_upper_ascii(std::string s) {
  for (char& c : s) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  }
  return s;
}

bool parse_nonneg_int(std::string_view sv, int& out) {
  if (sv.empty()) return false;
  long long v = 0;
  for (char c : sv) {
    if (c < '0' || c > '9') return false;
    v = v * 10 + (c - '0');
    if (v > 1000000000LL) return false;
  }
  out = static_cast<int>(v);
  return true;
}

std::string normalize_product_id(std::string raw) {
  raw = to_upper_ascii(trim_ascii(raw));
  return raw;
}

bool is_valid_product_id(const std::string& pid) {
  if (pid.size() < 3) return false;
  if (pid[0] != 'S' || pid[1] != '-') return false;
  for (std::size_t i = 2; i < pid.size(); ++i) {
    if (!std::isdigit(static_cast<unsigned char>(pid[i]))) return false;
  }
  return true;
}

std::string local_tag_name(std::string_view raw) {
  const auto colon = raw.rfind(':');
  return std::string(colon == std::string_view::npos ? raw : raw.substr(colon + 1));
}

void skip_ws(const std::string& buf, std::size_t& pos) {
  while (pos < buf.size() && std::isspace(static_cast<unsigned char>(buf[pos]))) ++pos;
}

// Parse XML attributes from an opening tag's interior (after tag name, before '>' or '/>').
std::map<std::string, std::string> parse_xml_attributes(std::string_view attr_text) {
  std::map<std::string, std::string> attrs;
  std::size_t i = 0;
  const std::size_t n = attr_text.size();
  while (i < n) {
    while (i < n && (std::isspace(static_cast<unsigned char>(attr_text[i])) ||
                     attr_text[i] == '/')) {
      ++i;
    }
    if (i >= n) break;
    const std::size_t ks = i;
    while (i < n && !std::isspace(static_cast<unsigned char>(attr_text[i])) &&
           attr_text[i] != '=' && attr_text[i] != '/') {
      ++i;
    }
    const std::string key = to_lower_ascii(local_tag_name(attr_text.substr(ks, i - ks)));
    while (i < n && std::isspace(static_cast<unsigned char>(attr_text[i]))) ++i;
    if (i >= n || attr_text[i] != '=') continue;
    ++i;
    while (i < n && std::isspace(static_cast<unsigned char>(attr_text[i]))) ++i;
    if (i >= n) break;
    const char q = attr_text[i];
    if (q != '"' && q != '\'') continue;
    ++i;
    const std::size_t vs = i;
    while (i < n && attr_text[i] != q) ++i;
    const std::string val = trim_ascii(attr_text.substr(vs, i - vs));
    if (i < n && attr_text[i] == q) ++i;
    if (!key.empty()) attrs[key] = val;
  }
  return attrs;
}

// Extract direct child element text (first occurrence) for a given case-insensitive local name
// inside the header chunk after the root opening tag.
std::string find_child_text_in_header(const std::string& buf,
                                      std::size_t start_pos,
                                      const std::string& target_local_lower) {
  std::size_t pos = start_pos;
  const std::size_t n = buf.size();
  while (pos < n) {
    const auto lt = buf.find('<', pos);
    if (lt == std::string::npos) break;
    if (lt + 3 < n && buf.compare(lt, 4, "<!--") == 0) {
      const auto endc = buf.find("-->", lt + 4);
      if (endc == std::string::npos) break;
      pos = endc + 3;
      continue;
    }
    if (lt + 1 < n && (buf[lt + 1] == '?' || buf[lt + 1] == '!' || buf[lt + 1] == '/')) {
      const auto gt = buf.find('>', lt + 1);
      if (gt == std::string::npos) break;
      pos = gt + 1;
      continue;
    }
    // Parse tag name
    std::size_t p = lt + 1;
    while (p < n && !std::isspace(static_cast<unsigned char>(buf[p])) &&
           buf[p] != '>' && buf[p] != '/') {
      ++p;
    }
    const std::string lname = to_lower_ascii(local_tag_name(
        std::string_view(buf).substr(lt + 1, p - (lt + 1))));
    const auto gt = buf.find('>', p);
    if (gt == std::string::npos) break;
    const bool self_closing = (gt > lt && buf[gt - 1] == '/');
    if (lname == target_local_lower && !self_closing) {
      const auto next_lt = buf.find('<', gt + 1);
      if (next_lt == std::string::npos) break;
      return trim_ascii(std::string_view(buf).substr(gt + 1, next_lt - (gt + 1)));
    }
    pos = gt + 1;
  }
  return {};
}

std::string join_versions(const std::vector<InstalledCatalogueEntry>& list) {
  std::ostringstream os;
  for (std::size_t i = 0; i < list.size(); ++i) {
    if (i > 0) os << ", ";
    os << list[i].version.to_string();
  }
  return os.str();
}

}  // namespace

std::string CatalogueVersion::to_string() const {
  if (!has_clarification) {
    return std::to_string(edition) + "." + std::to_string(revision);
  }
  return std::to_string(edition) + "." + std::to_string(revision) + "." +
         std::to_string(clarification);
}

bool CatalogueVersion::operator==(const CatalogueVersion& o) const {
  return edition == o.edition && revision == o.revision &&
         clarification == o.clarification;
}

bool CatalogueVersion::operator!=(const CatalogueVersion& o) const {
  return !(*this == o);
}

bool CatalogueVersion::operator<(const CatalogueVersion& o) const {
  return std::tie(edition, revision, clarification) <
         std::tie(o.edition, o.revision, o.clarification);
}

bool is_edition_revision_compatible(const CatalogueVersion& a,
                                    const CatalogueVersion& b) {
  return a.edition == b.edition && a.revision == b.revision;
}

std::optional<CatalogueVersion> parse_catalogue_version(
    const std::string& text,
    std::string* error) {
  const std::string t = trim_ascii(text);
  if (t.empty()) {
    if (error) *error = "empty version string";
    return std::nullopt;
  }
  std::vector<std::string_view> parts;
  std::size_t start = 0;
  while (start <= t.size()) {
    const auto dot = t.find('.', start);
    if (dot == std::string::npos) {
      parts.push_back(std::string_view(t).substr(start));
      break;
    }
    parts.push_back(std::string_view(t).substr(start, dot - start));
    start = dot + 1;
  }
  if (parts.size() < 2 || parts.size() > 3) {
    if (error) *error = "version must have 2 or 3 dot-separated segments: '" + t + "'";
    return std::nullopt;
  }
  CatalogueVersion v;
  if (!parse_nonneg_int(parts[0], v.edition) ||
      !parse_nonneg_int(parts[1], v.revision)) {
    if (error) *error = "invalid numeric edition/revision in version: '" + t + "'";
    return std::nullopt;
  }
  if (parts.size() == 3) {
    if (!parse_nonneg_int(parts[2], v.clarification)) {
      if (error) *error = "invalid numeric clarification in version: '" + t + "'";
      return std::nullopt;
    }
    v.has_clarification = true;
  } else {
    v.clarification = 0;
    v.has_clarification = false;
  }
  return v;
}

std::optional<DatasetProductSpec> parse_dataset_product_spec(
    const std::string& spec,
    std::string* error) {
  const std::string t = trim_ascii(spec);
  if (t.empty()) {
    if (error) *error = "empty dataset product specification";
    return std::nullopt;
  }
  std::vector<std::string> parts;
  std::size_t start = 0;
  while (start <= t.size()) {
    const auto dot = t.find('.', start);
    if (dot == std::string::npos) {
      parts.push_back(t.substr(start));
      break;
    }
    parts.push_back(t.substr(start, dot - start));
    start = dot + 1;
  }
  if (parts.size() < 5 || parts.size() > 6) {
    if (error) {
      *error = "dataset spec must match INT.IHO.S-XXX.A.B[.C]: '" + t + "'";
    }
    return std::nullopt;
  }
  if (to_upper_ascii(parts[0]) != "INT" || to_upper_ascii(parts[1]) != "IHO") {
    if (error) *error = "dataset spec must start with INT.IHO.: '" + t + "'";
    return std::nullopt;
  }
  const std::string pid = normalize_product_id(parts[2]);
  if (!is_valid_product_id(pid)) {
    if (error) *error = "invalid product id in dataset spec: '" + parts[2] + "'";
    return std::nullopt;
  }
  std::string ver_str = parts[3] + "." + parts[4];
  if (parts.size() == 6) ver_str += "." + parts[5];
  std::string ver_err;
  const auto ver = parse_catalogue_version(ver_str, &ver_err);
  if (!ver.has_value()) {
    if (error) *error = ver_err;
    return std::nullopt;
  }

  DatasetProductSpec out;
  out.raw_spec = t;
  out.product_id = pid;
  out.version = *ver;
  return out;
}

std::optional<InstalledCatalogueEntry> CatalogueRegistry::inspect_catalogue_xml_file(
    const std::filesystem::path& xml_path,
    CatalogueScanDiagnostic* diagnostic) {
  std::ifstream ifs(xml_path, std::ios::binary);
  if (!ifs) {
    if (diagnostic) {
      *diagnostic = {"io_error", "failed to open XML file", xml_path};
    }
    return std::nullopt;
  }
  constexpr std::size_t kHeaderBytes = 65536;
  std::string buf(kHeaderBytes, '\0');
  ifs.read(buf.data(), static_cast<std::streamsize>(kHeaderBytes));
  buf.resize(static_cast<std::size_t>(ifs.gcount()));

  std::size_t pos = 0;
  // Skip UTF-8 BOM if present.
  if (buf.size() >= 3 && static_cast<unsigned char>(buf[0]) == 0xEF &&
      static_cast<unsigned char>(buf[1]) == 0xBB &&
      static_cast<unsigned char>(buf[2]) == 0xBF) {
    pos = 3;
  }

  // Advance to the root element opening tag, skipping whitespace, <?...?>, <!--...-->, <!DOCTYPE ...>.
  while (pos < buf.size()) {
    skip_ws(buf, pos);
    if (pos >= buf.size()) break;
    if (buf[pos] != '<') {
      const auto next_lt = buf.find('<', pos);
      if (next_lt == std::string::npos) break;
      pos = next_lt;
    }
    if (pos + 1 < buf.size() && buf[pos + 1] == '?') {
      const auto end_pi = buf.find("?>", pos + 2);
      if (end_pi == std::string::npos) break;
      pos = end_pi + 2;
      continue;
    }
    if (pos + 3 < buf.size() && buf.compare(pos, 4, "<!--") == 0) {
      const auto end_cm = buf.find("-->", pos + 4);
      if (end_cm == std::string::npos) break;
      pos = end_cm + 3;
      continue;
    }
    if (pos + 1 < buf.size() && buf[pos + 1] == '!') {
      const auto gt = buf.find('>', pos + 2);
      if (gt == std::string::npos) break;
      pos = gt + 1;
      continue;
    }
    break;
  }

  if (pos >= buf.size() || buf[pos] != '<') {
    if (diagnostic) {
      *diagnostic = {"skipped_non_catalogue", "no XML root element found", xml_path};
    }
    return std::nullopt;
  }

  // Extract root element name and opening tag end '>'.
  std::size_t name_start = pos + 1;
  std::size_t name_end = name_start;
  while (name_end < buf.size() &&
         !std::isspace(static_cast<unsigned char>(buf[name_end])) &&
         buf[name_end] != '>' && buf[name_end] != '/') {
    ++name_end;
  }
  const std::string root_local = local_tag_name(
      std::string_view(buf).substr(name_start, name_end - name_start));

  // Find matching '>' of root opening tag (respecting quotes).
  std::size_t gt = name_end;
  char in_quote = 0;
  while (gt < buf.size()) {
    const char c = buf[gt];
    if (in_quote) {
      if (c == in_quote) in_quote = 0;
    } else if (c == '"' || c == '\'') {
      in_quote = c;
    } else if (c == '>') {
      break;
    }
    ++gt;
  }
  if (gt >= buf.size()) {
    if (diagnostic) {
      *diagnostic = {"skipped_non_catalogue", "unterminated root tag", xml_path};
    }
    return std::nullopt;
  }

  if (root_local == "portrayalCatalog" || root_local == "portrayalCatalogue") {
    const auto attrs = parse_xml_attributes(
        std::string_view(buf).substr(name_end, gt - name_end));
    const auto pid_it = attrs.find("productid");
    const auto ver_it = attrs.find("version");
    if (pid_it == attrs.end() || pid_it->second.empty()) {
      if (diagnostic) {
        *diagnostic = {"missing_product_id", "PC root missing productId attribute", xml_path};
      }
      return std::nullopt;
    }
    if (ver_it == attrs.end() || ver_it->second.empty()) {
      if (diagnostic) {
        *diagnostic = {"invalid_version", "PC root missing version attribute", xml_path};
      }
      return std::nullopt;
    }
    std::string verr;
    const auto ver = parse_catalogue_version(ver_it->second, &verr);
    if (!ver.has_value()) {
      if (diagnostic) {
        *diagnostic = {"invalid_version", "PC invalid version: " + verr, xml_path};
      }
      return std::nullopt;
    }
    InstalledCatalogueEntry e;
    e.product_id = normalize_product_id(pid_it->second);
    e.kind = CatalogueKind::Portrayal;
    e.version = *ver;
    e.file_path = xml_path;
    return e;
  }

  if (root_local == "S100_FC_FeatureCatalogue") {
    const std::string pid_raw = find_child_text_in_header(buf, gt + 1, "productid");
    const std::string ver_raw = find_child_text_in_header(buf, gt + 1, "versionnumber");
    const std::string date_raw = find_child_text_in_header(buf, gt + 1, "versiondate");
    const std::string name_raw = find_child_text_in_header(buf, gt + 1, "name");
    if (pid_raw.empty()) {
      if (diagnostic) {
        *diagnostic = {"missing_product_id", "FC missing <productId>", xml_path};
      }
      return std::nullopt;
    }
    std::string verr;
    const auto ver = parse_catalogue_version(ver_raw, &verr);
    if (!ver.has_value()) {
      if (diagnostic) {
        *diagnostic = {"invalid_version", "FC invalid <versionNumber>: " + verr, xml_path};
      }
      return std::nullopt;
    }
    InstalledCatalogueEntry e;
    e.product_id = normalize_product_id(pid_raw);
    e.kind = CatalogueKind::Feature;
    e.version = *ver;
    e.version_date = date_raw;
    e.name = name_raw;
    e.file_path = xml_path;
    return e;
  }

  if (diagnostic) {
    *diagnostic = {"skipped_non_catalogue", "ignored non-catalogue XML root <" + root_local + ">", xml_path};
  }
  return std::nullopt;
}

bool CatalogueRegistry::scan_directory(
    const std::filesystem::path& root_dir,
    std::vector<CatalogueScanDiagnostic>* diagnostics) {
  std::error_code ec;
  if (!std::filesystem::exists(root_dir, ec) ||
      !std::filesystem::is_directory(root_dir, ec)) {
    if (diagnostics) {
      diagnostics->push_back(
          {"not_directory", "catalogue root does not exist or is not a directory", root_dir});
    }
    return false;
  }

  std::vector<std::filesystem::path> xml_files;
  for (std::filesystem::recursive_directory_iterator it(root_dir, ec), end;
       it != end && !ec; it.increment(ec)) {
    if (!it->is_regular_file(ec)) continue;
    const std::string ext = to_lower_ascii(it->path().extension().string());
    if (ext == ".xml") {
      xml_files.push_back(it->path());
    }
  }
  std::sort(xml_files.begin(), xml_files.end());

  for (const auto& f : xml_files) {
    CatalogueScanDiagnostic diag;
    const auto entry = inspect_catalogue_xml_file(f, &diag);
    if (entry.has_value()) {
      add_entry(*entry);
    } else if (diagnostics && !diag.code.empty()) {
      diagnostics->push_back(std::move(diag));
    }
  }
  return true;
}

void CatalogueRegistry::add_entry(const InstalledCatalogueEntry& entry) {
  InstalledCatalogueEntry norm = entry;
  norm.product_id = normalize_product_id(norm.product_id);
  for (auto& existing : entries_) {
    if (existing.product_id == norm.product_id && existing.kind == norm.kind &&
        existing.version == norm.version) {
      if (norm.file_path.generic_string() < existing.file_path.generic_string()) {
        existing = std::move(norm);
      }
      return;
    }
  }
  entries_.push_back(std::move(norm));
  std::sort(entries_.begin(), entries_.end(),
            [](const InstalledCatalogueEntry& a, const InstalledCatalogueEntry& b) {
              return std::tie(a.product_id, a.kind, a.version) <
                     std::tie(b.product_id, b.kind, b.version);
            });
}

const std::vector<InstalledCatalogueEntry>& CatalogueRegistry::entries() const {
  return entries_;
}

std::vector<CataloguePairingStatus> CatalogueRegistry::pairing_summary() const {
  using Key = std::tuple<std::string, int, int>;
  std::map<Key, CataloguePairingStatus> groups;
  for (const auto& e : entries_) {
    const Key k{e.product_id, e.version.edition, e.version.revision};
    auto& st = groups[k];
    st.product_id = e.product_id;
    st.edition_revision = {e.version.edition, e.version.revision, 0, false};
    if (e.kind == CatalogueKind::Feature) {
      st.fc_versions.push_back(e.version);
    } else {
      st.pc_versions.push_back(e.version);
    }
  }
  std::vector<CataloguePairingStatus> out;
  out.reserve(groups.size());
  for (auto& kv : groups) {
    auto& st = kv.second;
    std::sort(st.fc_versions.begin(), st.fc_versions.end());
    std::sort(st.pc_versions.begin(), st.pc_versions.end());
    st.paired = !st.fc_versions.empty() && !st.pc_versions.empty();
    out.push_back(std::move(st));
  }
  return out;
}

DatasetCompatibilityResult CatalogueRegistry::evaluate_compatibility(
    const DatasetProductSpec& spec) const {
  DatasetCompatibilityResult res;
  res.spec = spec;

  std::vector<InstalledCatalogueEntry> fcs;
  std::vector<InstalledCatalogueEntry> pcs;
  for (const auto& e : entries_) {
    if (e.product_id != spec.product_id) continue;
    if (e.kind == CatalogueKind::Feature) {
      fcs.push_back(e);
    } else {
      pcs.push_back(e);
    }
  }

  // Rule 1 (S-98 Appendix B SSE 131): product lacks installed FC or PC (or both).
  if (fcs.empty() || pcs.empty()) {
    res.code = CatalogueCompatibilityCode::Sse131MissingCatalogue;
    res.missing_fc = fcs.empty();
    res.missing_pc = pcs.empty();
    if (res.missing_fc && res.missing_pc) {
      res.reason = "SSE 131: missing Feature and Portrayal Catalogues for " +
                   spec.product_id;
    } else if (res.missing_fc) {
      res.reason = "SSE 131: missing Feature Catalogue for " + spec.product_id;
    } else {
      res.reason = "SSE 131: missing Portrayal Catalogue for " + spec.product_id;
    }
    return res;
  }

  // Rule 2 (S-98 §20.2): find highest Clarification matching (edition, revision).
  for (const auto& e : fcs) {
    if (is_edition_revision_compatible(e.version, spec.version)) {
      if (!res.matched_fc.has_value() || res.matched_fc->version < e.version) {
        res.matched_fc = e;
      }
    }
  }
  for (const auto& e : pcs) {
    if (is_edition_revision_compatible(e.version, spec.version)) {
      if (!res.matched_pc.has_value() || res.matched_pc->version < e.version) {
        res.matched_pc = e;
      }
    }
  }

  // Rule 3 (SSE 133): FC and/or PC edition.revision mismatch.
  if (!res.matched_fc.has_value() || !res.matched_pc.has_value()) {
    res.code = CatalogueCompatibilityCode::Sse133IncompatibleVersion;
    res.incompatible_fc = !res.matched_fc.has_value();
    res.incompatible_pc = !res.matched_pc.has_value();
    std::ostringstream oss;
    oss << "SSE 133: incompatible catalogue version for " << spec.product_id
        << " " << spec.version.to_string() << " (";
    if (res.incompatible_fc) oss << "FC installed: [" << join_versions(fcs) << "]";
    if (res.incompatible_fc && res.incompatible_pc) oss << "; ";
    if (res.incompatible_pc) oss << "PC installed: [" << join_versions(pcs) << "]";
    oss << ")";
    res.reason = oss.str();
    return res;
  }

  // Rule 4: Compatible (possibly cross-Clarification within same A.B).
  res.code = CatalogueCompatibilityCode::Compatible;
  res.cross_clarification_fc = (res.matched_fc->version != spec.version);
  res.cross_clarification_pc = (res.matched_pc->version != spec.version);
  std::ostringstream oss;
  oss << "Compatible (FC " << res.matched_fc->version.to_string()
      << ", PC " << res.matched_pc->version.to_string() << ")";
  if (res.cross_clarification_fc || res.cross_clarification_pc) {
    oss << " [cross-clarification]";
  }
  res.reason = oss.str();
  return res;
}

std::string format_catalogue_registry_text(
    const CatalogueRegistry& registry,
    const std::vector<DatasetCompatibilityResult>& checks) {
  const auto& all = registry.entries();
  int fc_count = 0, pc_count = 0;
  for (const auto& e : all) {
    if (e.kind == CatalogueKind::Feature) ++fc_count;
    else ++pc_count;
  }

  std::ostringstream os;
  os << "Catalogue Registry (S-98 §20.1 & §20.2 / SSE 131 & SSE 133)\n";
  os << "\n[Installed Catalogues]\n";
  os << "Total: " << all.size() << " (FC: " << fc_count
     << ", PC: " << pc_count << ")\n";
  for (const auto& e : all) {
    os << " - " << e.product_id
       << " | " << (e.kind == CatalogueKind::Feature ? "FC" : "PC")
       << " | " << e.version.to_string()
       << " | " << (e.version_date.empty() ? "-" : e.version_date)
       << " | " << e.file_path.generic_string() << "\n";
  }

  os << "\n[FC-PC Pairing]\n";
  const auto pairings = registry.pairing_summary();
  for (const auto& p : pairings) {
    os << " - " << p.product_id << " " << p.edition_revision.to_string()
       << " | ";
    if (p.paired) {
      os << "PAIRED";
    } else if (p.fc_versions.empty()) {
      os << "UNPAIRED (missing FC)";
    } else {
      os << "UNPAIRED (missing PC)";
    }
    os << "\n";
  }

  if (!checks.empty()) {
    os << "\n[Dataset Compatibility Checks]\n";
    for (const auto& c : checks) {
      std::string st = "OK";
      if (c.code == CatalogueCompatibilityCode::Sse131MissingCatalogue) {
        st = "SSE 131";
      } else if (c.code == CatalogueCompatibilityCode::Sse133IncompatibleVersion) {
        st = "SSE 133";
      }
      os << " - " << c.spec.raw_spec
         << " | " << st
         << " | FC=" << (c.matched_fc ? c.matched_fc->version.to_string() : "none")
         << " PC=" << (c.matched_pc ? c.matched_pc->version.to_string() : "none")
         << " | " << c.reason << "\n";
    }
  }
  return os.str();
}

}  // namespace s100
