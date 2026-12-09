#include "s100/sysdb.hpp"

#include "s100/security/verify.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <map>
#include <sstream>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace s100 {
namespace {

namespace fs = std::filesystem;

std::string read_all(const fs::path& p, bool* ok) {
  std::ifstream in(p, std::ios::binary);
  if (!in) {
    if (ok) *ok = false;
    return {};
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  if (ok) *ok = static_cast<bool>(in) || in.eof();
  return ss.str();
}

bool write_all(const fs::path& p, const std::string& data) {
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  if (!out) return false;
  out.write(data.data(), static_cast<std::streamsize>(data.size()));
  out.flush();
  return static_cast<bool>(out);
}

bool replace_file(const fs::path& tmp, const fs::path& dest, std::string& err) {
#ifdef _WIN32
  if (!MoveFileExW(tmp.wstring().c_str(), dest.wstring().c_str(),
                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    err = "cannot replace " + dest.string();
    return false;
  }
  return true;
#else
  std::error_code ec;
  fs::rename(tmp, dest, ec);
  if (ec) {
    err = "cannot replace " + dest.string() + ": " + ec.message();
    return false;
  }
  return true;
#endif
}

bool copy_tree(const fs::path& src, const fs::path& dst, std::string& err) {
  std::error_code ec;
  fs::create_directories(dst, ec);
  if (ec) {
    err = "cannot create " + dst.string() + ": " + ec.message();
    return false;
  }
  fs::recursive_directory_iterator it(src, ec);
  if (ec) {
    err = "cannot read " + src.string() + ": " + ec.message();
    return false;
  }
  for (; it != fs::recursive_directory_iterator(); it.increment(ec)) {
    if (ec) {
      err = "cannot walk " + src.string() + ": " + ec.message();
      return false;
    }
    const fs::path rel = fs::relative(it->path(), src, ec);
    if (ec) {
      err = "cannot relativize " + it->path().string();
      return false;
    }
    const fs::path target = dst / rel;
    if (it->is_directory(ec)) {
      fs::create_directories(target, ec);
      if (ec) {
        err = "cannot create " + target.string();
        return false;
      }
    } else if (it->is_regular_file(ec)) {
      fs::create_directories(target.parent_path(), ec);
      fs::copy_file(it->path(), target, fs::copy_options::overwrite_existing, ec);
      if (ec) {
        err = "cannot copy " + it->path().string() + ": " + ec.message();
        return false;
      }
    }
  }
  return true;
}

fs::path exchange_root_of(const fs::path& path) {
  std::error_code ec;
  if (fs::is_directory(path, ec)) return path;
  if (path.filename() == "CATALOG.XML") return path.parent_path();
  return path;
}

std::string import_id_string(int n) {
  std::ostringstream ss;
  ss.width(6);
  ss.fill('0');
  ss << n;
  return ss.str();
}

std::string rel_key(const fs::path& root, const fs::path& file) {
  std::error_code ec;
  const fs::path rel = fs::relative(file, root, ec);
  if (ec || rel.empty()) return file.filename().generic_string();
  const std::string g = rel.generic_string();
  if (g == ".." || g.rfind("../", 0) == 0) return file.filename().generic_string();
  return g;
}

using FileMap = std::map<std::string, std::string>;

void add_file(FileMap& files, const fs::path& root, const fs::path& file) {
  if (file.empty()) return;
  bool ok = false;
  std::string bytes = read_all(file, &ok);
  if (!ok) return;
  files[rel_key(root, file)] = std::move(bytes);
}

FileMap series_files(const fs::path& exchange_root, const ExchangeCellSeries& s) {
  FileMap files;
  add_file(files, exchange_root, s.base);
  for (const auto& u : s.updates) add_file(files, exchange_root, u);
  for (const auto& u : s.superseded) add_file(files, exchange_root, u);
  return files;
}

bool is_subset(const FileMap& subset, const FileMap& big) {
  for (const auto& [k, v] : subset) {
    auto it = big.find(k);
    if (it == big.end() || it->second != v) return false;
  }
  return true;
}

bool same_bytes(const fs::path& a, const fs::path& b) {
  bool oka = false, okb = false;
  const std::string ba = read_all(a, &oka);
  const std::string bb = read_all(b, &okb);
  return oka && okb && ba == bb;
}

bool path_skipped(const std::vector<fs::path>& skipped, const fs::path& p) {
  if (p.empty()) return false;
  std::error_code ec1;
  const auto cp = fs::weakly_canonical(p, ec1);
  for (const auto& s : skipped) {
    std::error_code ec2;
    const auto cs = fs::weakly_canonical(s, ec2);
    if (!ec1 && !ec2 && cp == cs) return true;
    if (s.lexically_normal() == p.lexically_normal()) return true;
  }
  return false;
}

std::string product_token(ProductId id) { return std::string(product_name(id)); }

ProductId product_from_token(const std::string& s) {
  if (s == "S-101") return ProductId::S101;
  if (s == "S-102") return ProductId::S102;
  if (s == "S-104") return ProductId::S104;
  if (s == "S-111") return ProductId::S111;
  if (s == "S-124") return ProductId::S124;
  return ProductId::Unknown;
}

std::vector<std::string> split_tab(const std::string& line) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : line) {
    if (c == '\t') {
      out.push_back(cur);
      cur.clear();
    } else if (c != '\r') {
      cur.push_back(c);
    }
  }
  out.push_back(cur);
  return out;
}

std::string serialize_index(int next_import, const std::vector<std::string>& imports,
                            const std::vector<SysdbSeriesRecord>& series) {
  std::ostringstream out;
  out << "S100SYSDB\t1\n";
  out << "next\t" << next_import << "\n";
  for (const auto& id : imports) out << "import\t" << id << "\n";
  for (const auto& r : series) {
    out << "series\t" << r.key << "\t" << product_token(r.product) << "\t" << r.identity << "\t"
        << r.edition << "\t" << r.applied_update << "\t" << r.import_id << "\t"
        << (r.current ? "1" : "0") << "\t" << (r.cancelled ? "1" : "0") << "\n";
  }
  return out.str();
}

bool save_index(const fs::path& root, int next_import, const std::vector<std::string>& imports,
                const std::vector<SysdbSeriesRecord>& series, std::string& err) {
  const fs::path tmp = root / "index.tmp";
  const fs::path dest = root / "index";
  if (!write_all(tmp, serialize_index(next_import, imports, series))) {
    err = "cannot write " + tmp.string();
    return false;
  }
  return replace_file(tmp, dest, err);
}

fs::path stored_exchange_dir(const fs::path& root, const std::string& id) {
  return root / "imports" / id;
}

bool purpose_is_reissue(const ExchangeCellSeries& s) {
  return s.base_entry.purpose == "reissue";
}

}  // namespace

const char* sysdb_series_decision_name(SysdbSeriesDecision decision) {
  switch (decision) {
    case SysdbSeriesDecision::Installed:
      return "Installed";
    case SysdbSeriesDecision::Idempotent:
      return "Idempotent";
    case SysdbSeriesDecision::Replaced:
      return "Replaced";
    case SysdbSeriesDecision::UpdateApplied:
      return "UpdateApplied";
    case SysdbSeriesDecision::RejectedDuplicate:
      return "RejectedDuplicate";
    case SysdbSeriesDecision::RejectedOlderEdition:
      return "RejectedOlderEdition";
    case SysdbSeriesDecision::RejectedUpdate:
      return "RejectedUpdate";
    case SysdbSeriesDecision::RejectedSkipped:
      return "RejectedSkipped";
    case SysdbSeriesDecision::RejectedBase:
      return "RejectedBase";
  }
  return "RejectedBase";
}

const SysdbSeriesRecord* SystemDatabase::current_series(const std::string& key) const {
  for (const auto& r : series_) {
    if (r.current && r.key == key) return &r;
  }
  return nullptr;
}

void SystemDatabase::close() {
  open_ = false;
  root_.clear();
  next_import_ = 1;
  import_ids_.clear();
  series_.clear();
}

bool SystemDatabase::open(const fs::path& root, LoadError* err) {
  close();
  std::error_code ec;
  fs::create_directories(root, ec);
  if (ec) {
    if (err) {
      err->kind = LoadErrorKind::Io;
      err->message = "cannot create store root " + root.string() + ": " + ec.message();
    }
    return false;
  }
  root_ = root;
  const fs::path index = root_ / "index";
  if (fs::exists(index, ec)) {
    bool ok = false;
    const std::string text = read_all(index, &ok);
    if (!ok) {
      if (err) {
        err->kind = LoadErrorKind::Io;
        err->message = "cannot read index " + index.string();
      }
      return false;
    }
    std::istringstream in(text);
    std::string line;
    bool header = false;
    while (std::getline(in, line)) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      if (line.empty()) continue;
      const auto cols = split_tab(line);
      if (!header) {
        if (cols.size() < 2 || cols[0] != "S100SYSDB" || cols[1] != "1") {
          if (err) {
            err->kind = LoadErrorKind::Invalid;
            err->message = "unrecognized system database index";
          }
          return false;
        }
        header = true;
        continue;
      }
      if (cols[0] == "next" && cols.size() >= 2) {
        next_import_ = std::stoi(cols[1]);
      } else if (cols[0] == "import" && cols.size() >= 2) {
        import_ids_.push_back(cols[1]);
      } else if (cols[0] == "series" && cols.size() >= 9) {
        SysdbSeriesRecord r;
        r.key = cols[1];
        r.product = product_from_token(cols[2]);
        r.identity = cols[3];
        r.edition = std::stoi(cols[4]);
        r.applied_update = std::stoi(cols[5]);
        r.import_id = cols[6];
        r.current = cols[7] == "1";
        r.cancelled = cols[8] == "1";
        series_.push_back(std::move(r));
      }
    }
    if (!header) {
      if (err) {
        err->kind = LoadErrorKind::Invalid;
        err->message = "empty system database index";
      }
      return false;
    }
  }
  open_ = true;
  return true;
}

bool SystemDatabase::restore_import(const std::string& import_id, const fs::path& dest,
                                    LoadError* err) {
  if (!open_) {
    if (err) {
      err->kind = LoadErrorKind::Invalid;
      err->message = "system database is not open";
    }
    return false;
  }
  if (std::find(import_ids_.begin(), import_ids_.end(), import_id) == import_ids_.end()) {
    if (err) {
      err->kind = LoadErrorKind::Invalid;
      err->message = "unknown stored import: " + import_id;
    }
    return false;
  }
  const fs::path src = stored_exchange_dir(root_, import_id);
  std::error_code ec;
  if (!fs::is_directory(src, ec)) {
    if (err) {
      err->kind = LoadErrorKind::Io;
      err->message = "stored import missing: " + src.string();
    }
    return false;
  }
  if (fs::exists(dest, ec)) {
    if (!fs::is_directory(dest, ec) || !fs::is_empty(dest, ec)) {
      if (err) {
        err->kind = LoadErrorKind::Invalid;
        err->message = "restore destination is not an empty directory: " + dest.string();
      }
      return false;
    }
  }
  std::string why;
  if (!copy_tree(src, dest, why)) {
    if (err) {
      err->kind = LoadErrorKind::Io;
      err->message = why;
    }
    return false;
  }
  return true;
}

bool SystemDatabase::import_exchange_set(const fs::path& exchange_set, SysdbImportResult& result,
                                         LoadError* err) {
  result = SysdbImportResult{};
  if (!open_) {
    result.message = "system database is not open";
    if (err) {
      err->kind = LoadErrorKind::Invalid;
      err->message = result.message;
    }
    return false;
  }

  security::VerifyOptions opts = verify_options_;
  if (opts.verify_time == std::chrono::system_clock::time_point{}) {
    opts.verify_time = std::chrono::system_clock::now();
  }
  const auto report = security::verify_exchange_set(exchange_set, trust_, opts);
  if (report.status == security::AuthStatus::RejectedExchange) {
    result.signature_rejected = true;
    result.sse = report.sse;
    result.message = "SSE " + std::to_string(report.sse) + ": " + report.message;
    if (err) {
      err->kind = LoadErrorKind::Invalid;
      err->message = result.message;
    }
    return false;
  }

  ExchangeCatalogue cat;
  LoadError parse_err;
  if (!parse_exchange_catalogue(exchange_set, cat, &parse_err)) {
    result.message = parse_err.message;
    if (err) *err = parse_err;
    return false;
  }
  const fs::path src_root = exchange_root_of(exchange_set);
  const auto grouped = group_cell_series(cat);

  struct Pending {
    SysdbSeriesResult result;
    SysdbSeriesRecord record;
    bool accept{false};       // this series changes the current index
    bool new_row{false};      // append a new current row
    bool retire_old{false};   // mark previous current not current
  };
  std::vector<Pending> pending;
  bool any_accept = false;

  for (const auto& s : grouped) {
    Pending p;
    p.result.key = exchange_member_key(s.product, s.cell_name);
    p.record.key = p.result.key;
    p.record.product = s.product;
    p.record.identity = s.cell_name;

    if (path_skipped(report.skipped, s.base)) {
      p.result.decision = SysdbSeriesDecision::RejectedSkipped;
      p.result.message = "resource skipped by Part 15 verification";
      pending.push_back(std::move(p));
      continue;
    }

    Dataset ds;
    UpdateReport urep;
    LoadError load_err;
    const bool loaded =
        open_cell_series(s, ds, &load_err, &urep, security::VerifyPolicy::Off);
    const bool have_good_state =
        loaded || (urep.code != UpdateRejectCode::None && !ds.path.empty() && urep.rejected != s.base);
    if (!have_good_state) {
      p.result.decision = SysdbSeriesDecision::RejectedBase;
      p.result.update_code = urep.code;
      p.result.message = load_err.message;
      pending.push_back(std::move(p));
      continue;
    }

    p.result.edition = ds.edition_number;
    p.result.applied_update = ds.update_number;
    p.result.update_code = urep.code;
    p.record.edition = ds.edition_number;
    p.record.applied_update = ds.update_number;
    p.record.cancelled = ds.cancelled || urep.cancelled;

    const SysdbSeriesRecord* stored = current_series(p.result.key);
    const bool reissue = purpose_is_reissue(s) || (ds.update_number > 0 && s.base.extension() == ".000" &&
                                                   s.base_entry.update_number > 0);

    if (!stored) {
      p.result.decision = p.record.cancelled ? SysdbSeriesDecision::Installed
                                             : SysdbSeriesDecision::Installed;
      if (urep.code != UpdateRejectCode::None) {
        // New series: keep base + applied prefix, and report the existing reject code.
        p.result.decision = SysdbSeriesDecision::Installed;
      }
      p.accept = true;
      p.new_row = true;
      p.record.current = !p.record.cancelled;
      any_accept = true;
      pending.push_back(std::move(p));
      continue;
    }

    if (p.record.edition < stored->edition) {
      p.result.decision = SysdbSeriesDecision::RejectedOlderEdition;
      p.result.message = "older edition rejected";
      p.result.edition = stored->edition;
      p.result.applied_update = stored->applied_update;
      pending.push_back(std::move(p));
      continue;
    }

    if (p.record.edition > stored->edition) {
      p.result.decision = SysdbSeriesDecision::Replaced;
      p.accept = true;
      p.new_row = true;
      p.retire_old = true;
      p.record.current = !p.record.cancelled;
      any_accept = true;
      pending.push_back(std::move(p));
      continue;
    }

    // Same edition.
    const fs::path stored_root = stored_exchange_dir(root_, stored->import_id);
    ExchangeCatalogue stored_cat;
    FileMap stored_map;
    FileMap incoming_map = series_files(src_root, s);
    if (parse_exchange_catalogue(stored_root, stored_cat, nullptr)) {
      for (const auto& ss : group_cell_series(stored_cat)) {
        if (exchange_member_key(ss.product, ss.cell_name) == p.result.key) {
          stored_map = series_files(stored_root, ss);
          break;
        }
      }
    }

    if (stored_map == incoming_map) {
      p.result.decision = SysdbSeriesDecision::Idempotent;
      p.result.edition = stored->edition;
      p.result.applied_update = stored->applied_update;
      pending.push_back(std::move(p));
      continue;
    }

    if (reissue) {
      p.result.decision = SysdbSeriesDecision::Replaced;
      p.accept = true;
      p.new_row = true;
      p.retire_old = true;
      p.record.current = !p.record.cancelled;
      any_accept = true;
      pending.push_back(std::move(p));
      continue;
    }

    const bool continuation =
        !s.base.empty() && is_subset(stored_map, incoming_map) && stored_map.size() < incoming_map.size();
    // Base must match for a continuation. Compare base bytes if both present.
    bool base_same = false;
    if (!s.base.empty()) {
      // Find stored base by matching filename among stored series files is insufficient if
      // names collide. Compare the stored series base path reconstructed from catalogue.
      if (parse_exchange_catalogue(stored_root, stored_cat, nullptr)) {
        for (const auto& ss : group_cell_series(stored_cat)) {
          if (exchange_member_key(ss.product, ss.cell_name) == p.result.key) {
            base_same = same_bytes(ss.base, s.base);
            break;
          }
        }
      }
    }

    if (continuation && base_same) {
      if (urep.code != UpdateRejectCode::None && p.record.applied_update <= stored->applied_update &&
          !p.record.cancelled) {
        p.result.decision = SysdbSeriesDecision::RejectedUpdate;
        p.result.update_code = urep.code;
        p.result.message = urep.message;
        p.result.edition = stored->edition;
        p.result.applied_update = stored->applied_update;
        pending.push_back(std::move(p));
        continue;
      }
      if (p.record.applied_update > stored->applied_update || p.record.cancelled) {
        p.result.decision = SysdbSeriesDecision::UpdateApplied;
        p.accept = true;
        p.new_row = true;
        p.retire_old = true;
        p.record.current = !p.record.cancelled;
        any_accept = true;
        pending.push_back(std::move(p));
        continue;
      }
      p.result.decision = SysdbSeriesDecision::RejectedUpdate;
      p.result.update_code = urep.code;
      p.result.edition = stored->edition;
      p.result.applied_update = stored->applied_update;
      pending.push_back(std::move(p));
      continue;
    }

    p.result.decision = SysdbSeriesDecision::RejectedDuplicate;
    p.result.message = "same edition, series files differ";
    p.result.edition = stored->edition;
    p.result.applied_update = stored->applied_update;
    pending.push_back(std::move(p));
  }

  // Store the verbatim exchange set only when at least one series is accepted.
  std::string new_id;
  if (any_accept) {
    new_id = import_id_string(next_import_);
    const fs::path staging_parent = root_ / "staging";
    const fs::path staging = staging_parent / new_id;
    const fs::path final_dir = stored_exchange_dir(root_, new_id);
    std::error_code ec;
    fs::remove_all(staging, ec);
    fs::create_directories(staging_parent, ec);
    std::string why;
    if (!copy_tree(src_root, staging, why)) {
      fs::remove_all(staging, ec);
      result.message = why;
      if (err) {
        err->kind = LoadErrorKind::Io;
        err->message = why;
      }
      return false;
    }
    fs::create_directories(final_dir.parent_path(), ec);
    fs::rename(staging, final_dir, ec);
    if (ec) {
      fs::remove_all(staging, ec);
      result.message = "cannot place stored import: " + ec.message();
      if (err) {
        err->kind = LoadErrorKind::Io;
        err->message = result.message;
      }
      return false;
    }
  }

  auto next_series = series_;
  auto next_imports = import_ids_;
  int next_no = next_import_;
  if (any_accept) {
    next_imports.push_back(new_id);
    ++next_no;
  }

  for (auto& p : pending) {
    if (p.accept) {
      if (p.retire_old) {
        for (auto& r : next_series) {
          if (r.current && r.key == p.record.key) r.current = false;
        }
      }
      if (p.new_row) {
        p.record.import_id = new_id;
        next_series.push_back(p.record);
      }
    }
    result.series.push_back(p.result);
  }

  if (any_accept) {
    std::string why;
    if (!save_index(root_, next_no, next_imports, next_series, why)) {
      result.message = why;
      if (err) {
        err->kind = LoadErrorKind::Io;
        err->message = why;
      }
      return false;
    }
    series_ = std::move(next_series);
    import_ids_ = std::move(next_imports);
    next_import_ = next_no;
    result.stored_import_id = new_id;
  }

  result.ok = true;
  return true;
}

}  // namespace s100
