#pragma once
// IHO S-98 Ed 2.0.0 §12.13: S-124 Navigational Warnings management, relevance
// filtering, explicit & self-cancelling suppression, sorting, 24h new indication,
// and NAVWARNAreaAffected highlight selection (docs/navwarn-mgmt-contract.md).
// Pure C++17, Qt-free.

#include "s100/nav_warning.hpp"
#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace s100 {

enum class NavWarnRelevance {
  OnChart = 0,
  OffChart = 1,
  Information = 2,
};

enum class NavWarnSortKey {
  ReceivedTime = 0,
  IssueTime = 1,
  WarningType = 2,
  Producer = 3,
  Series = 4,
  Classification = 5,
};

struct NavWarnListEntry {
  std::string dataset_key;
  std::size_t import_index{0};
  NavWarning warning;
  NavWarnRelevance relevance{NavWarnRelevance::OnChart};
  bool effectively_cancelled{false};
  bool visualized_on_chart{true};
  bool acknowledged{false};
  bool is_new_unacked{false};
  std::string abbreviated_summary;
};

// Strict CLI/config parsers. Return false on empty or unknown values.
bool parse_navwarn_relevance(std::string_view token, NavWarnRelevance& out);
bool parse_navwarn_sort_key(std::string_view token, NavWarnSortKey& out);
bool parse_navwarn_tag_arg(std::string_view arg, std::string& out_id, NavWarnRelevance& out_rel);

std::string navwarn_relevance_name(NavWarnRelevance r);
std::string navwarn_relevance_badge(NavWarnRelevance r);
std::string navwarn_sort_key_name(NavWarnSortKey k);

// S-98 §12.13.2 Ex. 1 & §12.13.3: true iff w.cancelled OR
// (valid ISO-8601 UTC ref_time_iso & cancellation_date_iso with ref_time >= cancellation_date).
bool is_effectively_cancelled(const NavWarning& w, std::string_view ref_time_iso = {});

// Optional fixedDateRange [date_start_iso, date_end_iso] check when ref_time_iso is supplied.
bool is_within_fixed_date_range(const NavWarning& w, std::string_view ref_time_iso = {});

// S-98 §12.13.2: true iff !effectively_cancelled && relevance == OnChart && within fixedDateRange.
bool is_visualized_on_chart(const NavWarning& w, NavWarnRelevance relevance,
                            std::string_view ref_time_iso = {});
bool is_visualized_on_chart(const NavWarnListEntry& entry, std::string_view ref_time_iso = {});

// Pure C++17 NAVWARN manager for --sysdb S-124 datasets.
class NavWarnManager {
 public:
  void clear();

  // Register warnings from an S-124 dataset, preserving dataset_key and deterministic import_index.
  void register_dataset(std::string_view dataset_key, const NavWarningDataset& ds);

  // Per-warning relevance classification (default: OnChart).
  void set_relevance(std::string_view id, NavWarnRelevance rel);
  NavWarnRelevance relevance_of(std::string_view id) const;

  // Acknowledgement state for S-98 §12.13.1 24-hour new-warning indication.
  void acknowledge(std::string_view id);
  bool is_acknowledged(std::string_view id) const;

  // Returns a filtered copy of ds containing only chart-visualized warnings so
  // suppressed warnings and their associated TextPlacement DIs are omitted from portrayal.
  NavWarningDataset build_filtered_s124_dataset(const NavWarningDataset& ds,
                                                std::string_view ref_time_iso = {}) const;

  // Returns ALL registered warnings (including OffChart, Information, Cancelled) sorted by
  // sort_key with deterministic tie-break (id asc, import_index asc).
  std::vector<NavWarnListEntry> list_warnings(NavWarnSortKey sort_key = NavWarnSortKey::IssueTime,
                                              bool ascending = true,
                                              std::string_view ref_time_iso = {}) const;

  // S-98 §12.13.4: returns area_affected when non-empty, else warning geometries.
  std::vector<Geometry> highlight_geometries(std::string_view id) const;

 private:
  struct StoredWarning {
    std::string dataset_key;
    std::size_t import_index{0};
    NavWarning warning;
  };

  std::vector<StoredWarning> warnings_;
  std::unordered_map<std::string, NavWarnRelevance> relevance_overrides_;
  std::unordered_set<std::string> acknowledged_ids_;
};

// Deterministic plain-text formatting for the on-demand list panel and --dump-navwarn-list.
std::string format_navwarn_list_text(const std::vector<NavWarnListEntry>& entries,
                                     NavWarnSortKey sort_key = NavWarnSortKey::IssueTime,
                                     std::string_view ref_time_iso = {});

}  // namespace s100
