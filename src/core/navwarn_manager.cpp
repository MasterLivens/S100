#include "s100/navwarn_manager.hpp"
#include "s100/gridded_temporal_thinning.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <sstream>
#include <string>

namespace s100 {
namespace {

std::string lower_trim(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  std::string out;
  out.reserve(e - b);
  for (std::size_t i = b; i < e; ++i) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(sv[i]))));
  }
  return out;
}

std::string trim_sv(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

bool parse_date_bound_utc(std::string_view sv, bool end_of_day, std::int64_t& out_sec) {
  const std::string t = trim_sv(sv);
  if (t.empty()) return false;
  if (parse_gridded_iso_utc(t, out_sec)) return true;

  // Support YYYY-MM-DD and YYYYMMDD for S-124 fixedDateRange bounds.
  std::string normalized;
  if (t.size() == 10 && t[4] == '-' && t[7] == '-') {
    normalized = t + (end_of_day ? "T23:59:59Z" : "T00:00:00Z");
  } else if (t.size() == 8 &&
             std::all_of(t.begin(), t.end(), [](unsigned char c) { return std::isdigit(c) != 0; })) {
    normalized = t.substr(0, 4) + "-" + t.substr(4, 2) + "-" + t.substr(6, 2) +
                 (end_of_day ? "T23:59:59Z" : "T00:00:00Z");
  } else {
    return false;
  }
  return parse_gridded_iso_utc(normalized, out_sec);
}

std::string effective_issue_iso(const NavWarning& w) {
  if (!w.publication_time_iso.empty()) return w.publication_time_iso;
  return w.time_iso;
}

std::string effective_received_iso(const NavWarning& w) {
  if (!w.received_time_iso.empty()) return w.received_time_iso;
  return effective_issue_iso(w);
}

std::string build_abbreviated_summary(const NavWarning& w) {
  std::ostringstream oss;
  if (!w.title.empty()) {
    oss << w.title;
  } else if (!w.id.empty()) {
    oss << w.id;
  } else {
    oss << "(untitled)";
  }
  if (!w.warning_type.empty()) oss << " | " << w.warning_type;
  if (!w.producer.empty()) oss << " | " << w.producer;
  if (!w.series.empty()) oss << " | " << w.series;
  if (!w.message.empty()) {
    std::string msg = trim_sv(w.message);
    for (char& c : msg) {
      if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    }
    if (msg.size() > 72) msg = msg.substr(0, 69) + "...";
    if (!msg.empty()) oss << " — " << msg;
  }
  return oss.str();
}

int compare_iso_or_lex(const std::string& a, const std::string& b) {
  std::int64_t ta = 0, tb = 0;
  const bool pa = !a.empty() && parse_gridded_iso_utc(a, ta);
  const bool pb = !b.empty() && parse_gridded_iso_utc(b, tb);
  if (pa && pb) {
    if (ta < tb) return -1;
    if (ta > tb) return 1;
    return 0;
  }
  if (pa != pb) return pa ? -1 : 1;  // valid timestamps sort before missing
  if (a < b) return -1;
  if (a > b) return 1;
  return 0;
}

int compare_ci_lex(const std::string& a, const std::string& b) {
  const std::string la = lower_trim(a);
  const std::string lb = lower_trim(b);
  if (la < lb) return -1;
  if (la > lb) return 1;
  if (a < b) return -1;
  if (a > b) return 1;
  return 0;
}

}  // namespace

bool parse_navwarn_relevance(std::string_view token, NavWarnRelevance& out) {
  const std::string t = lower_trim(token);
  if (t == "on-chart") {
    out = NavWarnRelevance::OnChart;
    return true;
  }
  if (t == "off-chart") {
    out = NavWarnRelevance::OffChart;
    return true;
  }
  if (t == "information") {
    out = NavWarnRelevance::Information;
    return true;
  }
  return false;
}

bool parse_navwarn_sort_key(std::string_view token, NavWarnSortKey& out) {
  const std::string t = lower_trim(token);
  if (t == "received") {
    out = NavWarnSortKey::ReceivedTime;
    return true;
  }
  if (t == "issue") {
    out = NavWarnSortKey::IssueTime;
    return true;
  }
  if (t == "type") {
    out = NavWarnSortKey::WarningType;
    return true;
  }
  if (t == "producer") {
    out = NavWarnSortKey::Producer;
    return true;
  }
  if (t == "series") {
    out = NavWarnSortKey::Series;
    return true;
  }
  if (t == "classification") {
    out = NavWarnSortKey::Classification;
    return true;
  }
  return false;
}

bool parse_navwarn_tag_arg(std::string_view arg, std::string& out_id, NavWarnRelevance& out_rel) {
  const std::size_t eq = arg.find('=');
  if (eq == std::string_view::npos) return false;
  const std::string id = trim_sv(arg.substr(0, eq));
  if (id.empty()) return false;
  NavWarnRelevance rel = NavWarnRelevance::OnChart;
  if (!parse_navwarn_relevance(arg.substr(eq + 1), rel)) return false;
  out_id = id;
  out_rel = rel;
  return true;
}

std::string navwarn_relevance_name(NavWarnRelevance r) {
  switch (r) {
    case NavWarnRelevance::OnChart:
      return "on-chart";
    case NavWarnRelevance::OffChart:
      return "off-chart";
    case NavWarnRelevance::Information:
      return "information";
  }
  return "on-chart";
}

std::string navwarn_relevance_badge(NavWarnRelevance r) {
  switch (r) {
    case NavWarnRelevance::OnChart:
      return "[ON CHART]";
    case NavWarnRelevance::OffChart:
      return "[OFF CHART]";
    case NavWarnRelevance::Information:
      return "[INFO]";
  }
  return "[ON CHART]";
}

std::string navwarn_sort_key_name(NavWarnSortKey k) {
  switch (k) {
    case NavWarnSortKey::ReceivedTime:
      return "received";
    case NavWarnSortKey::IssueTime:
      return "issue";
    case NavWarnSortKey::WarningType:
      return "type";
    case NavWarnSortKey::Producer:
      return "producer";
    case NavWarnSortKey::Series:
      return "series";
    case NavWarnSortKey::Classification:
      return "classification";
  }
  return "issue";
}

bool is_effectively_cancelled(const NavWarning& w, std::string_view ref_time_iso) {
  if (w.cancelled) return true;
  if (ref_time_iso.empty() || w.cancellation_date_iso.empty()) return false;
  std::int64_t ref_sec = 0;
  std::int64_t cancel_sec = 0;
  if (!parse_gridded_iso_utc(ref_time_iso, ref_sec)) return false;
  if (!parse_gridded_iso_utc(w.cancellation_date_iso, cancel_sec)) return false;
  return ref_sec >= cancel_sec;
}

bool is_within_fixed_date_range(const NavWarning& w, std::string_view ref_time_iso) {
  if (ref_time_iso.empty()) return true;
  if (w.date_start_iso.empty() && w.date_end_iso.empty()) return true;
  std::int64_t ref_sec = 0;
  if (!parse_gridded_iso_utc(ref_time_iso, ref_sec)) return true;
  if (!w.date_start_iso.empty()) {
    std::int64_t start_sec = 0;
    if (parse_date_bound_utc(w.date_start_iso, false, start_sec) && ref_sec < start_sec) {
      return false;
    }
  }
  if (!w.date_end_iso.empty()) {
    std::int64_t end_sec = 0;
    if (parse_date_bound_utc(w.date_end_iso, true, end_sec) && ref_sec > end_sec) {
      return false;
    }
  }
  return true;
}

bool is_visualized_on_chart(const NavWarning& w, NavWarnRelevance relevance,
                            std::string_view ref_time_iso) {
  if (is_effectively_cancelled(w, ref_time_iso)) return false;
  if (relevance != NavWarnRelevance::OnChart) return false;
  if (!is_within_fixed_date_range(w, ref_time_iso)) return false;
  return true;
}

bool is_visualized_on_chart(const NavWarnListEntry& entry, std::string_view ref_time_iso) {
  return is_visualized_on_chart(entry.warning, entry.relevance, ref_time_iso);
}

void NavWarnManager::clear() {
  warnings_.clear();
  relevance_overrides_.clear();
  acknowledged_ids_.clear();
}

void NavWarnManager::register_dataset(std::string_view dataset_key, const NavWarningDataset& ds) {
  for (const auto& w : ds.warnings) {
    bool updated = false;
    for (auto& existing : warnings_) {
      if (existing.dataset_key == dataset_key && existing.warning.id == w.id) {
        existing.warning = w;
        updated = true;
        break;
      }
    }
    if (!updated) {
      StoredWarning sw;
      sw.dataset_key = std::string(dataset_key);
      sw.import_index = warnings_.size();
      sw.warning = w;
      warnings_.push_back(std::move(sw));
    }
  }
}

void NavWarnManager::set_relevance(std::string_view id, NavWarnRelevance rel) {
  if (id.empty()) return;
  relevance_overrides_[std::string(id)] = rel;
}

NavWarnRelevance NavWarnManager::relevance_of(std::string_view id) const {
  const auto it = relevance_overrides_.find(std::string(id));
  if (it != relevance_overrides_.end()) return it->second;
  return NavWarnRelevance::OnChart;
}

void NavWarnManager::acknowledge(std::string_view id) {
  if (id.empty()) return;
  acknowledged_ids_.insert(std::string(id));
}

bool NavWarnManager::is_acknowledged(std::string_view id) const {
  return acknowledged_ids_.find(std::string(id)) != acknowledged_ids_.end();
}

NavWarningDataset NavWarnManager::build_filtered_s124_dataset(const NavWarningDataset& ds,
                                                              std::string_view ref_time_iso) const {
  NavWarningDataset out;
  out.product = ds.product;
  out.path = ds.path;
  out.warnings.reserve(ds.warnings.size());
  for (const auto& w : ds.warnings) {
    if (is_visualized_on_chart(w, relevance_of(w.id), ref_time_iso)) {
      out.warnings.push_back(w);
    }
  }
  return out;
}

std::vector<NavWarnListEntry> NavWarnManager::list_warnings(NavWarnSortKey sort_key,
                                                            bool ascending,
                                                            std::string_view ref_time_iso) const {
  std::int64_t ref_sec = 0;
  const bool have_ref_time = !ref_time_iso.empty() && parse_gridded_iso_utc(ref_time_iso, ref_sec);

  std::vector<NavWarnListEntry> out;
  out.reserve(warnings_.size());
  for (const auto& sw : warnings_) {
    NavWarnListEntry e;
    e.dataset_key = sw.dataset_key;
    e.import_index = sw.import_index;
    e.warning = sw.warning;
    e.relevance = relevance_of(sw.warning.id);
    e.effectively_cancelled = is_effectively_cancelled(sw.warning, ref_time_iso);
    e.visualized_on_chart = is_visualized_on_chart(sw.warning, e.relevance, ref_time_iso);
    e.acknowledged = is_acknowledged(sw.warning.id);
    e.abbreviated_summary = build_abbreviated_summary(sw.warning);

    if (e.acknowledged || e.effectively_cancelled) {
      e.is_new_unacked = false;
    } else if (have_ref_time) {
      const std::string rec_iso = effective_received_iso(sw.warning);
      std::int64_t rec_sec = 0;
      if (!rec_iso.empty() && parse_gridded_iso_utc(rec_iso, rec_sec)) {
        const std::int64_t age = ref_sec - rec_sec;
        e.is_new_unacked = (age >= 0 && age < 86400);
      } else {
        e.is_new_unacked = false;
      }
    } else {
      e.is_new_unacked = true;
    }
    out.push_back(std::move(e));
  }

  std::sort(out.begin(), out.end(), [&](const NavWarnListEntry& a, const NavWarnListEntry& b) {
    int cmp = 0;
    switch (sort_key) {
      case NavWarnSortKey::ReceivedTime:
        cmp = compare_iso_or_lex(effective_received_iso(a.warning),
                                 effective_received_iso(b.warning));
        break;
      case NavWarnSortKey::IssueTime:
        cmp = compare_iso_or_lex(effective_issue_iso(a.warning), effective_issue_iso(b.warning));
        break;
      case NavWarnSortKey::WarningType:
        cmp = compare_ci_lex(a.warning.warning_type, b.warning.warning_type);
        break;
      case NavWarnSortKey::Producer:
        cmp = compare_ci_lex(a.warning.producer, b.warning.producer);
        break;
      case NavWarnSortKey::Series:
        cmp = compare_ci_lex(a.warning.series, b.warning.series);
        break;
      case NavWarnSortKey::Classification: {
        const int ra = static_cast<int>(a.relevance);
        const int rb = static_cast<int>(b.relevance);
        cmp = (ra < rb) ? -1 : ((ra > rb) ? 1 : 0);
        break;
      }
    }
    if (cmp != 0) return ascending ? (cmp < 0) : (cmp > 0);
    // Deterministic tie-break: (id asc, import_index asc)
    if (a.warning.id != b.warning.id) return a.warning.id < b.warning.id;
    return a.import_index < b.import_index;
  });

  return out;
}

std::vector<Geometry> NavWarnManager::highlight_geometries(std::string_view id) const {
  for (const auto& sw : warnings_) {
    if (sw.warning.id == id) {
      if (!sw.warning.area_affected.empty()) return sw.warning.area_affected;
      return sw.warning.geometries;
    }
  }
  return {};
}

std::string format_navwarn_list_text(const std::vector<NavWarnListEntry>& entries,
                                     NavWarnSortKey sort_key, std::string_view ref_time_iso) {
  std::ostringstream oss;
  oss << "S-124 Navigational Warnings (" << entries.size()
      << ", sort=" << navwarn_sort_key_name(sort_key);
  if (!ref_time_iso.empty()) oss << ", ref=" << ref_time_iso;
  oss << ")\n";
  if (entries.empty()) {
    oss << "No S-124 warnings loaded.\n";
    return oss.str();
  }
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const auto& e = entries[i];
    oss << "\n[" << (i + 1) << "] " << navwarn_relevance_badge(e.relevance);
    if (e.effectively_cancelled) oss << " [CANCELLED]";
    if (e.is_new_unacked) oss << " [NEW]";
    oss << " " << e.warning.id << "\n";
    oss << "  Summary: " << e.abbreviated_summary << "\n";
    if (!e.warning.warning_type.empty()) oss << "  Type: " << e.warning.warning_type << "\n";
    if (!e.warning.producer.empty()) oss << "  Producer: " << e.warning.producer << "\n";
    if (!e.warning.series.empty()) oss << "  Series: " << e.warning.series << "\n";
    const std::string issue = effective_issue_iso(e.warning);
    if (!issue.empty()) oss << "  Issue: " << issue << "\n";
    const std::string rec = effective_received_iso(e.warning);
    if (!rec.empty() && rec != issue) oss << "  Received: " << rec << "\n";
    if (!e.warning.cancellation_date_iso.empty()) {
      oss << "  Cancellation: " << e.warning.cancellation_date_iso << "\n";
    }
    if (!e.warning.area_affected.empty()) {
      oss << "  AreaAffected: " << e.warning.area_affected.size() << " geometry(ies)\n";
    }
  }
  return oss.str();
}

}  // namespace s100
