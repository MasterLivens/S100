#include "s100/language_packs.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <tuple>
#include <unordered_map>

namespace s100 {

namespace {

std::string trim(std::string_view sv) {
  std::size_t a = 0;
  while (a < sv.size() && std::isspace(static_cast<unsigned char>(sv[a]))) ++a;
  std::size_t b = sv.size();
  while (b > a && std::isspace(static_cast<unsigned char>(sv[b - 1]))) --b;
  return std::string(sv.substr(a, b - a));
}

std::string to_lower(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

bool parse_item_status(const std::string& v, LpItemStatus* out) {
  const std::string low = to_lower(trim(v));
  if (low == "translated") { *out = LpItemStatus::Translated; return true; }
  if (low == "new") { *out = LpItemStatus::New; return true; }
  if (low == "modified") { *out = LpItemStatus::Modified; return true; }
  if (low == "deleted") { *out = LpItemStatus::Deleted; return true; }
  return false;
}

const char* verdict_name(LpVerdict v) {
  switch (v) {
    case LpVerdict::Pass: return "PASS";
    case LpVerdict::PartialFallback: return "PARTIAL_FALLBACK";
    case LpVerdict::FallbackToSource: return "FALLBACK_TO_SOURCE";
    case LpVerdict::ConflictDetected: return "CONFLICT_DETECTED";
  }
  return "PASS";
}

const char* disposition_name(LpItemDisposition d) {
  switch (d) {
    case LpItemDisposition::Applied: return "Applied";
    case LpItemDisposition::SourceFallback: return "SourceFallback";
    case LpItemDisposition::SkippedNew: return "SkippedNew";
    case LpItemDisposition::SkippedModified: return "SkippedModified";
    case LpItemDisposition::SkippedDeleted: return "SkippedDeleted";
    case LpItemDisposition::OriginalTextDrift: return "OriginalTextDrift";
    case LpItemDisposition::EmptyTranslation: return "EmptyTranslation";
    case LpItemDisposition::PathNotFound: return "PathNotFound";
    case LpItemDisposition::AmbiguousPath: return "AmbiguousPath";
    case LpItemDisposition::ResourceMismatch: return "ResourceMismatch";
    case LpItemDisposition::DuplicatePackRejected: return "DuplicatePackRejected";
  }
  return "SourceFallback";
}

}  // namespace

bool is_valid_iso639_2t(std::string_view code) {
  if (code.size() != 3) return false;
  for (char c : code) {
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) return false;
  }
  return true;
}

LanguagePacksReport evaluate_language_packs(const LanguagePacksSpec& spec) {
  LanguagePacksReport rep;
  rep.requested_language = to_lower(trim(spec.requested_language));
  rep.fallback_language = to_lower(trim(spec.fallback_language));

  // Index all (resource_id, normalized_language) -> list of (package_id, const LpSourceFile*)
  struct SfRef {
    std::string package_id;
    const LpSourceFile* sf{nullptr};
  };
  std::map<std::pair<std::string, std::string>, std::vector<SfRef>> sf_index;
  for (const auto& pkg : spec.packages) {
    const std::string lang = to_lower(trim(pkg.language));
    for (const auto& sf : pkg.source_files) {
      sf_index[{sf.resource_id, lang}].push_back({pkg.package_id, &sf});
    }
  }

  for (const auto& res : spec.resources) {
    const std::string src_lang = to_lower(trim(res.source_language));
    rep.total_source_nodes += res.nodes.size();

    // Build initial resolved nodes for this resource (all SourceFallback by default).
    std::vector<LpResolvedNode> res_nodes;
    res_nodes.reserve(res.nodes.size());
    std::unordered_map<std::string, std::vector<std::size_t>> path_to_indices;
    for (std::size_t i = 0; i < res.nodes.size(); ++i) {
      LpResolvedNode rn;
      rn.resource_id = res.resource_id;
      rn.path = res.nodes[i].path;
      rn.source_text = res.nodes[i].text;
      rn.final_text = res.nodes[i].text;
      rn.disposition = LpItemDisposition::SourceFallback;
      path_to_indices[res.nodes[i].path].push_back(i);
      res_nodes.push_back(std::move(rn));
    }

    auto commit_nodes = [&]() {
      for (auto& rn : res_nodes) {
        if (rn.disposition == LpItemDisposition::SourceFallback) {
          ++rep.fallback_count;
        }
        rep.resolved_nodes.push_back(std::move(rn));
      }
    };

    // If requested language equals source language -> direct source pass-through.
    if (rep.requested_language == src_lang) {
      commit_nodes();
      continue;
    }

    auto sit = sf_index.find({res.resource_id, rep.requested_language});
    if (sit == sf_index.end() || sit->second.empty()) {
      commit_nodes();
      continue;
    }

    // §18-5.2 Uniqueness check: >= 2 language packs for same (resource_id, language) -> DuplicatePackRejected.
    if (sit->second.size() >= 2) {
      ++rep.duplicate_pack_conflicts;
      for (const auto& ref : sit->second) {
        LpAuditEntry ae;
        ae.resource_id = res.resource_id;
        ae.package_id = ref.package_id;
        ae.path = "*";
        ae.disposition = LpItemDisposition::DuplicatePackRejected;
        ae.detail = "Duplicate language pack for (" + res.resource_id + ", " + rep.requested_language + ")";
        rep.audit_entries.push_back(std::move(ae));
      }
      commit_nodes();
      continue;
    }

    const std::string& pkg_id = sit->second[0].package_id;
    const LpSourceFile& sf = *sit->second[0].sf;

    // §18-4.3–§18-4.4 ResourceIdentification assertion verification.
    bool ident_ok = true;
    for (const auto& id_check : sf.identifications) {
      auto pit = path_to_indices.find(id_check.path);
      if (pit == path_to_indices.end() || pit->second.size() != 1 ||
          res.nodes[pit->second[0]].text != id_check.expected_value) {
        ident_ok = false;
        LpAuditEntry ae;
        ae.resource_id = res.resource_id;
        ae.package_id = pkg_id;
        ae.path = id_check.path;
        ae.disposition = LpItemDisposition::ResourceMismatch;
        if (pit == path_to_indices.end() || pit->second.empty()) {
          ae.detail = "Identification path not found in source resource";
        } else if (pit->second.size() > 1) {
          ae.detail = "Identification path is ambiguous in source resource";
        } else {
          ae.detail = "Expected '" + id_check.expected_value + "', found '" +
                      res.nodes[pit->second[0]].text + "'";
        }
        rep.audit_entries.push_back(std::move(ae));
      }
    }
    if (!ident_ok) {
      ++rep.resource_mismatch_count;
      commit_nodes();
      continue;
    }

    // §18-4.5–§18-4.6 Translation items: unique XPath, status lifecycle, drift protection.
    for (const auto& item : sf.items) {
      auto pit = path_to_indices.find(item.path);
      if (pit == path_to_indices.end() || pit->second.empty()) {
        ++rep.unresolved_path_count;
        rep.audit_entries.push_back({res.resource_id, pkg_id, item.path,
                                     LpItemDisposition::PathNotFound,
                                     "XPath matched 0 source nodes"});
        continue;
      }
      if (pit->second.size() >= 2) {
        ++rep.unresolved_path_count;
        rep.audit_entries.push_back({res.resource_id, pkg_id, item.path,
                                     LpItemDisposition::AmbiguousPath,
                                     "XPath matched multiple source nodes"});
        continue;
      }

      const std::size_t ni = pit->second[0];
      auto& rn = res_nodes[ni];
      rn.package_id = pkg_id;
      const LpItemStatus eff_status = item.has_status ? item.status : LpItemStatus::Translated;

      if (eff_status == LpItemStatus::New) {
        rn.disposition = LpItemDisposition::SkippedNew;
        rn.detail = "Translation item status is New";
        ++rep.skipped_status_count;
      } else if (eff_status == LpItemStatus::Modified) {
        rn.disposition = LpItemDisposition::SkippedModified;
        rn.detail = "Translation item status is Modified";
        ++rep.skipped_status_count;
      } else if (eff_status == LpItemStatus::Deleted) {
        rn.disposition = LpItemDisposition::SkippedDeleted;
        rn.detail = "Translation item status is Deleted";
        ++rep.skipped_status_count;
      } else {
        // Translated (explicit or omitted)
        if (!item.original.empty() && item.original != rn.source_text) {
          rn.disposition = LpItemDisposition::OriginalTextDrift;
          rn.detail = "Source text drifted from expected original";
          ++rep.drift_count;
        } else if (trim(item.translation).empty()) {
          rn.disposition = LpItemDisposition::EmptyTranslation;
          rn.detail = "Empty translation text; retaining source";
          ++rep.fallback_count;
        } else {
          rn.final_text = item.translation;
          rn.disposition = LpItemDisposition::Applied;
          ++rep.applied_count;
        }
      }
    }

    commit_nodes();
  }

  rep.coverage_pct = (rep.total_source_nodes == 0)
                         ? 100.0
                         : (100.0 * static_cast<double>(rep.applied_count) /
                            static_cast<double>(rep.total_source_nodes));

  std::sort(rep.resolved_nodes.begin(), rep.resolved_nodes.end(),
            [](const LpResolvedNode& a, const LpResolvedNode& b) {
              return std::tie(a.resource_id, a.path) < std::tie(b.resource_id, b.path);
            });
  std::sort(rep.audit_entries.begin(), rep.audit_entries.end(),
            [](const LpAuditEntry& a, const LpAuditEntry& b) {
              return std::tie(a.resource_id, a.path, a.package_id) <
                     std::tie(b.resource_id, b.path, b.package_id);
            });

  // Deterministic LpVerdict priority (§3.4).
  if (rep.duplicate_pack_conflicts > 0 || rep.resource_mismatch_count > 0) {
    rep.verdict = LpVerdict::ConflictDetected;
  } else if (rep.applied_count == 0) {
    rep.verdict = LpVerdict::FallbackToSource;
  } else if (rep.applied_count < rep.total_source_nodes ||
             rep.unresolved_path_count > 0 ||
             rep.drift_count > 0 ||
             rep.skipped_status_count > 0) {
    rep.verdict = LpVerdict::PartialFallback;
  } else {
    rep.verdict = LpVerdict::Pass;
  }

  return rep;
}

bool parse_language_packs_ini(std::string_view text,
                              LanguagePacksSpec* out,
                              std::string* error) {
  if (!out) {
    if (error) *error = "null LanguagePacksSpec output pointer";
    return false;
  }

  std::string body(text);
  if (body.size() >= 3 &&
      static_cast<unsigned char>(body[0]) == 0xEF &&
      static_cast<unsigned char>(body[1]) == 0xBB &&
      static_cast<unsigned char>(body[2]) == 0xBF) {
    body.erase(0, 3);
  }

  LanguagePacksSpec spec;
  bool seen_request = false;
  bool seen_req_lang = false;

  struct RawNode { std::string resource; std::string path; std::string text; };
  struct RawSf { std::string sec_id; std::string package; std::string resource_id; };
  struct RawIdent { std::string source_file; std::string path; std::string expected_value; };
  struct RawItem { std::string source_file; LpTranslationItem item; };

  std::vector<RawNode> raw_nodes;
  std::vector<RawSf> raw_sfs;
  std::vector<RawIdent> raw_idents;
  std::vector<RawItem> raw_items;

  enum class Sec { None, Request, Resource, Node, Package, SourceFile, Ident, Item };
  Sec sec = Sec::None;
  LpSourceResource cur_res;
  RawNode cur_node;
  LpTranslationPackage cur_pkg;
  RawSf cur_sf;
  RawIdent cur_ident;
  RawItem cur_item;

  auto flush = [&]() -> bool {
    if (sec == Sec::Resource) {
      if (cur_res.resource_id.empty() || !is_valid_iso639_2t(cur_res.source_language)) {
        if (error) *error = "[resource.*] invalid resource_id or source_language";
        return false;
      }
      cur_res.source_language = to_lower(cur_res.source_language);
      spec.resources.push_back(cur_res);
    } else if (sec == Sec::Node) {
      if (cur_node.resource.empty() || cur_node.path.empty()) {
        if (error) *error = "[node.*] missing resource or path";
        return false;
      }
      raw_nodes.push_back(cur_node);
    } else if (sec == Sec::Package) {
      if (cur_pkg.package_id.empty() || !is_valid_iso639_2t(cur_pkg.language) ||
          cur_pkg.issue_date.empty()) {
        if (error) *error = "[package.*] missing/invalid package_id, language, or issue_date";
        return false;
      }
      cur_pkg.language = to_lower(cur_pkg.language);
      spec.packages.push_back(cur_pkg);
    } else if (sec == Sec::SourceFile) {
      if (cur_sf.package.empty() || cur_sf.resource_id.empty()) {
        if (error) *error = "[source_file.*] missing package or resource_id";
        return false;
      }
      raw_sfs.push_back(cur_sf);
    } else if (sec == Sec::Ident) {
      if (cur_ident.source_file.empty() || cur_ident.path.empty()) {
        if (error) *error = "[ident.*] missing source_file or path";
        return false;
      }
      raw_idents.push_back(cur_ident);
    } else if (sec == Sec::Item) {
      if (cur_item.source_file.empty() || cur_item.item.path.empty()) {
        if (error) *error = "[item.*] missing source_file or path";
        return false;
      }
      raw_items.push_back(cur_item);
    }
    return true;
  };

  std::istringstream iss(body);
  std::string raw_line;
  int line_no = 0;
  while (std::getline(iss, raw_line)) {
    ++line_no;
    const std::string line = trim(raw_line);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      if (!flush()) return false;
      const std::string raw_sec = trim(std::string_view(line).substr(1, line.size() - 2));
      const std::string low_sec = to_lower(raw_sec);
      if (low_sec == "request") {
        if (seen_request) {
          if (error) *error = "duplicate [request] section at line " + std::to_string(line_no);
          return false;
        }
        seen_request = true;
        sec = Sec::Request;
      } else if (low_sec.rfind("resource.", 0) == 0 && raw_sec.size() > 9) {
        sec = Sec::Resource;
        cur_res = LpSourceResource{};
        cur_res.resource_id = raw_sec.substr(9);
      } else if (low_sec.rfind("node.", 0) == 0 && raw_sec.size() > 5) {
        sec = Sec::Node;
        cur_node = RawNode{};
      } else if (low_sec.rfind("package.", 0) == 0 && raw_sec.size() > 8) {
        sec = Sec::Package;
        cur_pkg = LpTranslationPackage{};
        cur_pkg.package_id = raw_sec.substr(8);
      } else if (low_sec.rfind("source_file.", 0) == 0 && raw_sec.size() > 12) {
        sec = Sec::SourceFile;
        cur_sf = RawSf{};
        cur_sf.sec_id = raw_sec.substr(12);
      } else if (low_sec.rfind("ident.", 0) == 0 && raw_sec.size() > 6) {
        sec = Sec::Ident;
        cur_ident = RawIdent{};
      } else if (low_sec.rfind("item.", 0) == 0 && raw_sec.size() > 5) {
        sec = Sec::Item;
        cur_item = RawItem{};
      } else {
        if (error) *error = "unknown section [" + raw_sec + "] at line " + std::to_string(line_no);
        return false;
      }
      continue;
    }

    if (sec == Sec::None) {
      if (error) *error = "key-value outside section at line " + std::to_string(line_no);
      return false;
    }
    const std::size_t eq = line.find('=');
    if (eq == std::string::npos) {
      if (error) *error = "malformed line (missing '=') at line " + std::to_string(line_no);
      return false;
    }
    const std::string key = to_lower(trim(std::string_view(line).substr(0, eq)));
    const std::string val = trim(std::string_view(line).substr(eq + 1));

    if (sec == Sec::Request) {
      if (key == "requested_language") {
        if (!is_valid_iso639_2t(val)) {
          if (error) *error = "invalid requested_language '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
        spec.requested_language = to_lower(val);
        seen_req_lang = true;
      } else if (key == "fallback_language") {
        if (!is_valid_iso639_2t(val)) {
          if (error) *error = "invalid fallback_language '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
        spec.fallback_language = to_lower(val);
      } else {
        if (error) *error = "unknown [request] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Sec::Resource) {
      if (key == "resource_id") cur_res.resource_id = val;
      else if (key == "source_language") cur_res.source_language = val;
      else {
        if (error) *error = "unknown [resource.*] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Sec::Node) {
      if (key == "resource") cur_node.resource = val;
      else if (key == "path") cur_node.path = val;
      else if (key == "text") cur_node.text = val;
      else {
        if (error) *error = "unknown [node.*] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Sec::Package) {
      if (key == "package_id") cur_pkg.package_id = val;
      else if (key == "language") cur_pkg.language = val;
      else if (key == "issue_date") cur_pkg.issue_date = val;
      else if (key == "issue_time") cur_pkg.issue_time = val;
      else if (key == "party") {
        const std::size_t bar = val.find('|');
        if (bar == std::string::npos) {
          cur_pkg.parties.push_back({val, ""});
        } else {
          cur_pkg.parties.push_back({trim(std::string_view(val).substr(0, bar)),
                                     trim(std::string_view(val).substr(bar + 1))});
        }
      } else {
        if (error) *error = "unknown [package.*] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Sec::SourceFile) {
      if (key == "package") cur_sf.package = val;
      else if (key == "resource_id") cur_sf.resource_id = val;
      else {
        if (error) *error = "unknown [source_file.*] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Sec::Ident) {
      if (key == "source_file") cur_ident.source_file = val;
      else if (key == "path") cur_ident.path = val;
      else if (key == "expected_value") cur_ident.expected_value = val;
      else {
        if (error) *error = "unknown [ident.*] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    } else if (sec == Sec::Item) {
      if (key == "source_file") cur_item.source_file = val;
      else if (key == "path") cur_item.item.path = val;
      else if (key == "original") cur_item.item.original = val;
      else if (key == "status") {
        if (!parse_item_status(val, &cur_item.item.status)) {
          if (error) *error = "invalid item status '" + val + "' at line " + std::to_string(line_no);
          return false;
        }
        cur_item.item.has_status = true;
      } else if (key == "translation") {
        cur_item.item.translation = val;
      } else {
        if (error) *error = "unknown [item.*] key '" + key + "' at line " + std::to_string(line_no);
        return false;
      }
    }
  }

  if (!flush()) return false;
  if (!seen_request || !seen_req_lang) {
    if (error) *error = "missing required [request] section or requested_language";
    return false;
  }
  if (spec.resources.empty()) {
    if (error) *error = "missing required [resource.*] section (at least one required)";
    return false;
  }

  // Link nodes to resources
  std::unordered_map<std::string, std::size_t> res_idx;
  for (std::size_t i = 0; i < spec.resources.size(); ++i) {
    res_idx[spec.resources[i].resource_id] = i;
  }
  for (const auto& rn : raw_nodes) {
    auto it = res_idx.find(rn.resource);
    if (it == res_idx.end()) {
      if (error) *error = "node references unknown resource '" + rn.resource + "'";
      return false;
    }
    spec.resources[it->second].nodes.push_back({rn.path, rn.text});
  }

  // Link source_files to packages, and idents/items to source_files
  std::unordered_map<std::string, std::size_t> pkg_idx;
  for (std::size_t i = 0; i < spec.packages.size(); ++i) {
    pkg_idx[spec.packages[i].package_id] = i;
  }
  std::unordered_map<std::string, std::pair<std::size_t, std::size_t>> sf_loc;
  for (const auto& rsf : raw_sfs) {
    auto pit = pkg_idx.find(rsf.package);
    if (pit == pkg_idx.end()) {
      if (error) *error = "source_file '" + rsf.sec_id + "' references unknown package '" + rsf.package + "'";
      return false;
    }
    auto& sfs = spec.packages[pit->second].source_files;
    const std::size_t sfi = sfs.size();
    LpSourceFile sf;
    sf.resource_id = rsf.resource_id;
    sfs.push_back(std::move(sf));
    sf_loc[rsf.sec_id] = {pit->second, sfi};
  }
  for (const auto& id : raw_idents) {
    auto it = sf_loc.find(id.source_file);
    if (it == sf_loc.end()) {
      if (error) *error = "ident references unknown source_file '" + id.source_file + "'";
      return false;
    }
    spec.packages[it->second.first].source_files[it->second.second].identifications.push_back(
        {id.path, id.expected_value});
  }
  for (const auto& itm : raw_items) {
    auto it = sf_loc.find(itm.source_file);
    if (it == sf_loc.end()) {
      if (error) *error = "item references unknown source_file '" + itm.source_file + "'";
      return false;
    }
    spec.packages[it->second.first].source_files[it->second.second].items.push_back(itm.item);
  }

  *out = std::move(spec);
  return true;
}

bool load_language_packs_spec(const std::filesystem::path& path,
                              LanguagePacksSpec* out,
                              std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    if (error) *error = "unable to open language packs spec file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_language_packs_ini(oss.str(), out, error);
}

std::string format_language_packs_text(const LanguagePacksReport& report) {
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(1);
  oss << "IHO S-100 LANGUAGE PACKS REPORT\n";
  oss << "requested_language=" << report.requested_language
      << " fallback_language=" << report.fallback_language
      << " verdict=" << verdict_name(report.verdict)
      << " coverage_pct=" << report.coverage_pct << "\n";
  oss << "counts total=" << report.total_source_nodes
      << " applied=" << report.applied_count
      << " fallback=" << report.fallback_count
      << " drift=" << report.drift_count
      << " skipped=" << report.skipped_status_count
      << " unresolved=" << report.unresolved_path_count
      << " dup_conflicts=" << report.duplicate_pack_conflicts
      << " resource_mismatch=" << report.resource_mismatch_count << "\n";
  for (const auto& rn : report.resolved_nodes) {
    oss << "node resource=" << rn.resource_id
        << " path=" << rn.path
        << " disp=" << disposition_name(rn.disposition)
        << " text=\"" << rn.final_text << "\"\n";
  }
  for (const auto& ae : report.audit_entries) {
    oss << "audit resource=" << ae.resource_id
        << " package=" << ae.package_id
        << " path=" << ae.path
        << " disp=" << disposition_name(ae.disposition)
        << " detail=\"" << ae.detail << "\"\n";
  }
  return oss.str();
}

}  // namespace s100
