#include "s100/s101_ps_governance.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <set>
#include <sstream>

namespace s100 {

namespace {

constexpr std::uint64_t kMaxBaseDatasetBytes = 10485760ULL;    // 10 MB
constexpr std::uint64_t kMaxUpdateDatasetBytes = 204800ULL;    // 200 KB
constexpr std::uint64_t kAdvisoryUpdateBytes = 51200ULL;       // 50 KB

std::string trim_copy(std::string_view sv) {
  std::size_t start = 0;
  while (start < sv.size() && std::isspace(static_cast<unsigned char>(sv[start]))) {
    ++start;
  }
  std::size_t end = sv.size();
  while (end > start && std::isspace(static_cast<unsigned char>(sv[end - 1]))) {
    --end;
  }
  return std::string(sv.substr(start, end - start));
}

std::string lower_copy(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (char c : sv) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

bool parse_bool_strict(std::string_view sv, bool& out) {
  const std::string v = lower_copy(trim_copy(sv));
  if (v == "true" || v == "1" || v == "yes" || v == "on") {
    out = true;
    return true;
  }
  if (v == "false" || v == "0" || v == "no" || v == "off") {
    out = false;
    return true;
  }
  return false;
}

bool parse_int_strict(std::string_view sv, int& out) {
  const std::string s = trim_copy(sv);
  if (s.empty()) return false;
  char* end = nullptr;
  const long val = std::strtol(s.c_str(), &end, 10);
  if (end == s.c_str() || *end != '\0') return false;
  if (val < std::numeric_limits<int>::min() || val > std::numeric_limits<int>::max()) {
    return false;
  }
  out = static_cast<int>(val);
  return true;
}

bool parse_u64_strict(std::string_view sv, std::uint64_t& out) {
  const std::string s = trim_copy(sv);
  if (s.empty() || s[0] == '-') return false;
  char* end = nullptr;
  const unsigned long long val = std::strtoull(s.c_str(), &end, 10);
  if (end == s.c_str() || *end != '\0') return false;
  out = static_cast<std::uint64_t>(val);
  return true;
}

void push_issue(S101PsGovernanceReport& report,
                S1pIssueSeverity sev,
                std::string code,
                std::string subject,
                std::string message) {
  if (sev == S1pIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
  report.issues.push_back(S1pValidationIssue{
      sev, std::move(code), std::move(subject), std::move(message)});
}

}  // namespace

const char* s1p_verdict_name(S1pVerdict v) {
  switch (v) {
    case S1pVerdict::Valid:
      return "Valid";
    case S1pVerdict::Warning:
      return "Warning";
    case S1pVerdict::Invalid:
      return "Invalid";
  }
  return "Invalid";
}

bool s1p_is_valid_minimum_display_scale(int scale) {
  static constexpr int kDiscreteScales[] = {
      2000, 3000, 4000, 8000, 12000, 22000, 45000,
      90000, 180000, 350000, 700000, 1500000, 3500000, 10000000};
  for (int s : kDiscreteScales) {
    if (scale == s) return true;
  }
  return false;
}

bool s1p_is_group1_skin_feature_class(std::string_view feature_class) {
  return feature_class == "DepthArea" ||
         feature_class == "DredgedArea" ||
         feature_class == "LandArea" ||
         feature_class == "UnsurveyedArea" ||
         feature_class == "DockArea" ||
         feature_class == "LockBasin";
}

S1pScenario builtin_s101_ps_governance_scenario() {
  S1pScenario sc;
  sc.scenario_name = "IHO S-101 Ed.2.0.0 PS Governance Reference Suite";
  sc.msvs_scale = 8000;

  {
    S1pDatasetMetaCheck d1;
    d1.check_id = "DS-01";
    d1.dataset_id = "101GB00_HARBOUR_01";
    d1.purpose = 1;
    d1.size_bytes = 4200000ULL;
    d1.has_temporal_extent = true;
    d1.time_instant_begin = "2026-01-01T00:00:00Z";
    d1.time_instant_end = "2027-12-31T23:59:59Z";
    sc.dataset_checks.push_back(std::move(d1));

    S1pDatasetMetaCheck d2;
    d2.check_id = "DS-02";
    d2.dataset_id = "101GB00_HARBOUR_UPD";
    d2.purpose = 3;
    d2.size_bytes = 122880ULL;  // 120 KB => UpdateDatasetSizeAdvisory
    d2.has_temporal_extent = false;
    sc.dataset_checks.push_back(std::move(d2));
  }

  {
    S1pDataCoverageCheck c1;
    c1.check_id = "COV-01";
    c1.dataset_id = "101GB00_HARBOUR_01";
    c1.coverage_id = "DC-01";
    c1.region_id = "REG-CHANNEL";
    c1.maximum_display_scale = 4000;
    c1.optimum_display_scale = 8000;
    c1.minimum_display_scale = 45000;
    c1.drawing_index = 10;
    c1.dataset_optimum_display_scale = 8000;
    c1.larger_scale_available = false;
    sc.coverage_checks.push_back(std::move(c1));

    S1pDataCoverageCheck c2;
    c2.check_id = "COV-02";
    c2.dataset_id = "101GB00_HARBOUR_01";
    c2.coverage_id = "DC-02";
    c2.region_id = "REG-CHANNEL";
    c2.maximum_display_scale = 4000;
    c2.optimum_display_scale = 22000;
    c2.minimum_display_scale = 45000;
    c2.drawing_index = 10;
    c2.dataset_optimum_display_scale = 8000;
    c2.larger_scale_available = false;
    sc.coverage_checks.push_back(std::move(c2));

    S1pDataCoverageCheck c3;
    c3.check_id = "COV-03";
    c3.dataset_id = "101GB00_COASTAL_02";
    c3.coverage_id = "DC-03";
    c3.region_id = "REG-CHANNEL";
    c3.maximum_display_scale = 45000;
    c3.optimum_display_scale = 90000;
    c3.minimum_display_scale = 180000;
    c3.drawing_index = 5;
    c3.dataset_optimum_display_scale = 90000;
    c3.larger_scale_available = true;
    sc.coverage_checks.push_back(std::move(c3));
  }

  {
    S1pGeometrySkinCheck g1;
    g1.check_id = "GEO-01";
    g1.dataset_id = "101GB00_HARBOUR_01";
    g1.feature_class = "DepthArea";
    g1.is_group1_skin = true;
    sc.geometry_checks.push_back(std::move(g1));

    S1pGeometrySkinCheck g2;
    g2.check_id = "GEO-02";
    g2.dataset_id = "101GB00_HARBOUR_01";
    g2.feature_class = "LandArea";
    g2.is_group1_skin = true;
    sc.geometry_checks.push_back(std::move(g2));
  }

  return sc;
}

S101PsGovernanceReport evaluate_s101_ps_governance(const S1pScenario& scenario) {
  S101PsGovernanceReport report;
  report.scenario_name = scenario.scenario_name.empty() ? "Unnamed S-101 Ed.2 Scenario" : scenario.scenario_name;
  report.msvs_scale = scenario.msvs_scale;
  report.dataset_check_count = static_cast<int>(scenario.dataset_checks.size());
  report.coverage_check_count = static_cast<int>(scenario.coverage_checks.size());
  report.geometry_check_count = static_cast<int>(scenario.geometry_checks.size());

  // 1. Scenario config checks
  if (scenario.dataset_checks.empty() && scenario.coverage_checks.empty() && scenario.geometry_checks.empty()) {
    push_issue(report,
               S1pIssueSeverity::Invalid,
               "InvalidScenarioConfig",
               report.scenario_name,
               "Scenario contains no dataset, DataCoverage, or geometry/skin checks.");
  }
  if (scenario.msvs_scale <= 0) {
    push_issue(report,
               S1pIssueSeverity::Invalid,
               "InvalidScenarioConfig",
               report.scenario_name,
               "msvs_scale must be > 0.");
  }

  std::set<std::string> seen_check_ids;
  auto register_check_id = [&](const std::string& cid, const char* kind) {
    if (cid.empty()) {
      push_issue(report,
                 S1pIssueSeverity::Invalid,
                 "InvalidScenarioConfig",
                 kind,
                 std::string(kind) + " has empty check_id.");
      return;
    }
    if (!seen_check_ids.insert(cid).second) {
      push_issue(report,
                 S1pIssueSeverity::Invalid,
                 "InvalidScenarioConfig",
                 cid,
                 "Duplicate check_id across scenario checks: " + cid);
    }
  };

  // 2. Dataset size, S100_Purpose & S100_TemporalExtent
  for (const auto& d : scenario.dataset_checks) {
    register_check_id(d.check_id, "dataset");
    const std::string subj = d.check_id.empty() ? "dataset" : d.check_id;
    if (d.dataset_id.empty()) {
      push_issue(report,
                 S1pIssueSeverity::Invalid,
                 "InvalidScenarioConfig",
                 subj,
                 "Dataset check has empty dataset_id.");
    }
    if (d.purpose < 1 || d.purpose > 5) {
      push_issue(report,
                 S1pIssueSeverity::Invalid,
                 "DatasetSizePurposeOrTemporalViolation",
                 subj,
                 "S100_Purpose must be in 1..5 (got " + std::to_string(d.purpose) + ").");
    } else if (d.purpose == 3) {
      if (d.size_bytes > kMaxUpdateDatasetBytes) {
        push_issue(report,
                   S1pIssueSeverity::Invalid,
                   "DatasetSizePurposeOrTemporalViolation",
                   subj,
                   "Update dataset exceeds 200 KB hard limit (" + std::to_string(d.size_bytes) + " bytes).");
      } else if (d.size_bytes > kAdvisoryUpdateBytes) {
        ++report.update_size_warning_count;
        push_issue(report,
                   S1pIssueSeverity::Warning,
                   "UpdateDatasetSizeAdvisory",
                   subj,
                   "Update dataset size (" + std::to_string(d.size_bytes) + " bytes) exceeds 50 KB advisory threshold.");
      }
    } else {
      if (d.size_bytes > kMaxBaseDatasetBytes) {
        push_issue(report,
                   S1pIssueSeverity::Invalid,
                   "DatasetSizePurposeOrTemporalViolation",
                   subj,
                   "Base/reissue dataset exceeds 10 MB hard limit (" + std::to_string(d.size_bytes) + " bytes).");
      }
    }
    if (d.has_temporal_extent) {
      if (d.time_instant_begin.empty() && d.time_instant_end.empty()) {
        push_issue(report,
                   S1pIssueSeverity::Invalid,
                   "DatasetSizePurposeOrTemporalViolation",
                   subj,
                   "S100_TemporalExtent requires at least one of time_instant_begin or time_instant_end.");
      } else if (!d.time_instant_begin.empty() && !d.time_instant_end.empty() &&
                 d.time_instant_begin > d.time_instant_end) {
        push_issue(report,
                   S1pIssueSeverity::Invalid,
                   "DatasetSizePurposeOrTemporalViolation",
                   subj,
                   "S100_TemporalExtent begin (" + d.time_instant_begin +
                       ") is after end (" + d.time_instant_end + ").");
      }
    }
  }

  // 3. DataCoverage scales, per-dataset consistency, per-region overlap/gap, and MSVS advisory
  struct DatasetCovGroup {
    std::vector<const S1pDataCoverageCheck*> items;
  };
  std::map<std::string, DatasetCovGroup> ds_cov_groups;

  for (const auto& c : scenario.coverage_checks) {
    register_check_id(c.check_id, "coverage");
    const std::string subj = c.check_id.empty() ? "coverage" : c.check_id;
    if (c.dataset_id.empty() || c.coverage_id.empty() || c.region_id.empty()) {
      push_issue(report,
                 S1pIssueSeverity::Invalid,
                 "InvalidScenarioConfig",
                 subj,
                 "DataCoverage check has empty dataset_id, coverage_id, or region_id.");
    }
    bool scale_valid = true;
    if (c.maximum_display_scale <= 0 || c.optimum_display_scale <= 0) {
      scale_valid = false;
      push_issue(report,
                 S1pIssueSeverity::Invalid,
                 "DataCoverageScaleOrConsistencyViolation",
                 subj,
                 "maximum_display_scale and optimum_display_scale must be > 0.");
    }
    if (c.minimum_display_scale != 0 && !s1p_is_valid_minimum_display_scale(c.minimum_display_scale)) {
      scale_valid = false;
      push_issue(report,
                 S1pIssueSeverity::Invalid,
                 "DataCoverageScaleOrConsistencyViolation",
                 subj,
                 "minimum_display_scale (" + std::to_string(c.minimum_display_scale) +
                     ") is not one of the 14 S-101 Ed.2.0.0 discrete scales.");
    }
    if (scale_valid && c.maximum_display_scale > c.optimum_display_scale) {
      scale_valid = false;
      push_issue(report,
                 S1pIssueSeverity::Invalid,
                 "DataCoverageScaleOrConsistencyViolation",
                 subj,
                 "maximum_display_scale must be <= optimum_display_scale.");
    }
    if (scale_valid && c.minimum_display_scale > 0 && c.optimum_display_scale > c.minimum_display_scale) {
      scale_valid = false;
      push_issue(report,
                 S1pIssueSeverity::Invalid,
                 "DataCoverageScaleOrConsistencyViolation",
                 subj,
                 "optimum_display_scale must be <= minimum_display_scale.");
    }

    if (!c.dataset_id.empty()) {
      ds_cov_groups[c.dataset_id].items.push_back(&c);
    }

    // MSVS overscale / severe overscale / larger-scale available advisory
    if (scale_valid && scenario.msvs_scale > 0) {
      const bool overscale = (scenario.msvs_scale < c.optimum_display_scale);
      const bool severe = (scenario.msvs_scale < c.maximum_display_scale);
      const bool larger = c.larger_scale_available;
      if (overscale) ++report.overscale_count;
      if (severe) ++report.severe_overscale_count;
      if (larger) ++report.larger_scale_available_count;
      if (overscale || severe || larger) {
        ++report.overscale_warning_count;
        std::ostringstream oss;
        oss << "MSVS 1:" << scenario.msvs_scale;
        if (severe) {
          oss << " severe overscale (< max 1:" << c.maximum_display_scale << ", factor+pattern)";
        } else if (overscale) {
          oss << " overscale (< opt 1:" << c.optimum_display_scale << ")";
        }
        if (larger) {
          oss << (overscale || severe ? "; " : " ") << "larger-scale ENC available";
        }
        push_issue(report,
                   S1pIssueSeverity::Warning,
                   "MsvsOverscaleOrLargerScaleAdvisory",
                   subj,
                   oss.str());
      }
    }
  }

  // Per-dataset DataCoverage consistency + collect per-region dataset scale intervals
  struct RegionInterval {
    std::string dataset_id;
    int opt_scale{0};
    int min_scale{0};
  };
  std::map<std::string, std::vector<RegionInterval>> region_intervals;

  for (const auto& kv : ds_cov_groups) {
    const std::string& ds_id = kv.first;
    const auto& items = kv.second.items;
    if (items.empty()) continue;

    const int ref_min = items[0]->minimum_display_scale;
    int ref_draw_idx = 0;
    int computed_min_opt = std::numeric_limits<int>::max();
    bool min_mismatch = false;
    bool draw_mismatch = false;

    for (const auto* cp : items) {
      if (cp->minimum_display_scale != ref_min) {
        min_mismatch = true;
      }
      if (cp->drawing_index > 0) {
        if (ref_draw_idx == 0) {
          ref_draw_idx = cp->drawing_index;
        } else if (cp->drawing_index != ref_draw_idx) {
          draw_mismatch = true;
        }
      }
      if (cp->optimum_display_scale > 0) {
        computed_min_opt = std::min(computed_min_opt, cp->optimum_display_scale);
      }
    }

    if (min_mismatch) {
      push_issue(report,
                 S1pIssueSeverity::Invalid,
                 "DataCoverageScaleOrConsistencyViolation",
                 ds_id,
                 "Multiple DataCoverage instances in dataset '" + ds_id + "' disagree on minimumDisplayScale.");
    }
    if (draw_mismatch) {
      push_issue(report,
                 S1pIssueSeverity::Invalid,
                 "DataCoverageScaleOrConsistencyViolation",
                 ds_id,
                 "Multiple DataCoverage instances in dataset '" + ds_id + "' disagree on drawingIndex.");
    }
    if (computed_min_opt != std::numeric_limits<int>::max()) {
      for (const auto* cp : items) {
        if (cp->dataset_optimum_display_scale != computed_min_opt) {
          push_issue(report,
                     S1pIssueSeverity::Invalid,
                     "DataCoverageScaleOrConsistencyViolation",
                     cp->check_id.empty() ? ds_id : cp->check_id,
                     "dataset_optimum_display_scale (" + std::to_string(cp->dataset_optimum_display_scale) +
                         ") must equal min(optimumDisplayScale)=" + std::to_string(computed_min_opt) +
                         " across DataCoverage in dataset '" + ds_id + "'.");
          break;
        }
      }
      if (!min_mismatch && ref_min > 0 && computed_min_opt <= ref_min) {
        std::set<std::string> ds_regions;
        for (const auto* cp : items) {
          if (!cp->region_id.empty()) ds_regions.insert(cp->region_id);
        }
        for (const auto& reg : ds_regions) {
          region_intervals[reg].push_back(RegionInterval{ds_id, computed_min_opt, ref_min});
        }
      }
    }
  }

  // Per-region cross-dataset scale range overlap (Invalid) and non-contiguous gap (Warning)
  for (auto& kv : region_intervals) {
    const std::string& reg = kv.first;
    auto& intervals = kv.second;
    std::sort(intervals.begin(), intervals.end(), [](const RegionInterval& a, const RegionInterval& b) {
      if (a.opt_scale != b.opt_scale) return a.opt_scale < b.opt_scale;
      if (a.min_scale != b.min_scale) return a.min_scale < b.min_scale;
      return a.dataset_id < b.dataset_id;
    });

    for (std::size_t i = 0; i < intervals.size(); ++i) {
      for (std::size_t j = i + 1; j < intervals.size(); ++j) {
        const int lo = std::max(intervals[i].opt_scale, intervals[j].opt_scale);
        const int hi = std::min(intervals[i].min_scale, intervals[j].min_scale);
        if (lo < hi) {
          push_issue(report,
                     S1pIssueSeverity::Invalid,
                     "RegionScaleRangeOverlapViolation",
                     reg,
                     "Datasets '" + intervals[i].dataset_id + "' and '" + intervals[j].dataset_id +
                         "' overlap in region '" + reg + "' on scale range [" +
                         std::to_string(lo) + ", " + std::to_string(hi) + "].");
        }
      }
    }

    int running_max_min = intervals.empty() ? 0 : intervals[0].min_scale;
    for (std::size_t i = 1; i < intervals.size(); ++i) {
      if (running_max_min < intervals[i].opt_scale) {
        ++report.scale_gap_warning_count;
        push_issue(report,
                   S1pIssueSeverity::Warning,
                   "NonContiguousScaleRangeGap",
                   reg,
                   "Non-contiguous scale gap in region '" + reg + "' between 1:" +
                       std::to_string(running_max_min) + " and 1:" + std::to_string(intervals[i].opt_scale) + ".");
      }
      running_max_min = std::max(running_max_min, intervals[i].min_scale);
    }
  }

  // 4. Level 3a geometry & Group 1 Skin of the Earth
  for (const auto& g : scenario.geometry_checks) {
    register_check_id(g.check_id, "geometry");
    const std::string subj = g.check_id.empty() ? "geometry" : g.check_id;
    if (g.dataset_id.empty() || g.feature_class.empty()) {
      push_issue(report,
                 S1pIssueSeverity::Invalid,
                 "InvalidScenarioConfig",
                 subj,
                 "Geometry/skin check has empty dataset_id or feature_class.");
    }
    if (!g.curve_endpoints_valid || g.curve_self_intersecting || !g.exterior_ring_closed ||
        !g.interior_holes_contained || !g.interior_holes_disjoint) {
      push_issue(report,
                 S1pIssueSeverity::Invalid,
                 "Level3aGeometryOrSkinViolation",
                 subj,
                 "S-100 Level 3a geometry invariant violated (curve endpoints/self-intersection or surface ring/holes).");
    }
    if (g.is_group1_skin) {
      if (!s1p_is_group1_skin_feature_class(g.feature_class)) {
        push_issue(report,
                   S1pIssueSeverity::Invalid,
                   "Level3aGeometryOrSkinViolation",
                   subj,
                   "Feature class '" + g.feature_class + "' is not a valid S-101 Group 1 Skin of the Earth class.");
      }
      if (g.skin_has_uncovered_gap || g.skin_has_group1_overlap) {
        push_issue(report,
                   S1pIssueSeverity::Invalid,
                   "Level3aGeometryOrSkinViolation",
                   subj,
                   "Group 1 Skin of the Earth coverage has uncovered gap or overlap inside DataCoverage.");
      }
    }
  }

  if (report.invalid_count > 0) {
    report.verdict = S1pVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = S1pVerdict::Warning;
  } else {
    report.verdict = S1pVerdict::Valid;
  }
  return report;
}

bool parse_s101_ps_governance_ini(std::string_view text, S1pScenario& out, std::string& error) {
  error.clear();
  out = S1pScenario{};

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Dataset, Coverage, Geometry };
  Section current = Section::None;

  std::istringstream iss{std::string(text)};
  std::string line;
  int line_no = 0;

  while (std::getline(iss, line)) {
    ++line_no;
    const std::string trimmed = trim_copy(line);
    if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == ';') {
      continue;
    }
    if (trimmed.front() == '[' && trimmed.back() == ']') {
      const std::string sec = lower_copy(trim_copy(std::string_view(trimmed).substr(1, trimmed.size() - 2)));
      if (sec == "scenario") {
        current = Section::Scenario;
      } else if (sec == "dataset") {
        current = Section::Dataset;
        out.dataset_checks.emplace_back();
      } else if (sec == "coverage") {
        current = Section::Coverage;
        out.coverage_checks.emplace_back();
      } else if (sec == "geometry") {
        current = Section::Geometry;
        out.geometry_checks.emplace_back();
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown section '[" + sec + "]'";
        return false;
      }
      continue;
    }

    const std::size_t eq = trimmed.find('=');
    if (eq == std::string::npos) {
      error = "Line " + std::to_string(line_no) + ": expected key=value";
      return false;
    }
    const std::string key = lower_copy(trim_copy(std::string_view(trimmed).substr(0, eq)));
    const std::string val = trim_copy(std::string_view(trimmed).substr(eq + 1));

    if (current == Section::None) {
      error = "Line " + std::to_string(line_no) + ": key '" + key + "' outside of any section";
      return false;
    }

    if (current == Section::Scenario) {
      if (key == "scenario_name") {
        out.scenario_name = val;
      } else if (key == "msvs_scale") {
        if (!parse_int_strict(val, out.msvs_scale)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for msvs_scale";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown key '" + key + "' in [scenario]";
        return false;
      }
    } else if (current == Section::Dataset) {
      auto& d = out.dataset_checks.back();
      if (key == "check_id") {
        d.check_id = val;
      } else if (key == "dataset_id") {
        d.dataset_id = val;
      } else if (key == "purpose") {
        if (!parse_int_strict(val, d.purpose)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for purpose";
          return false;
        }
      } else if (key == "size_bytes") {
        if (!parse_u64_strict(val, d.size_bytes)) {
          error = "Line " + std::to_string(line_no) + ": invalid unsigned integer for size_bytes";
          return false;
        }
      } else if (key == "has_temporal_extent") {
        if (!parse_bool_strict(val, d.has_temporal_extent)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for has_temporal_extent";
          return false;
        }
      } else if (key == "time_instant_begin") {
        d.time_instant_begin = val;
      } else if (key == "time_instant_end") {
        d.time_instant_end = val;
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown key '" + key + "' in [dataset]";
        return false;
      }
    } else if (current == Section::Coverage) {
      auto& c = out.coverage_checks.back();
      if (key == "check_id") {
        c.check_id = val;
      } else if (key == "dataset_id") {
        c.dataset_id = val;
      } else if (key == "coverage_id") {
        c.coverage_id = val;
      } else if (key == "region_id") {
        c.region_id = val;
      } else if (key == "maximum_display_scale") {
        if (!parse_int_strict(val, c.maximum_display_scale)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for maximum_display_scale";
          return false;
        }
      } else if (key == "optimum_display_scale") {
        if (!parse_int_strict(val, c.optimum_display_scale)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for optimum_display_scale";
          return false;
        }
      } else if (key == "minimum_display_scale") {
        if (!parse_int_strict(val, c.minimum_display_scale)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for minimum_display_scale";
          return false;
        }
      } else if (key == "drawing_index") {
        if (!parse_int_strict(val, c.drawing_index)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for drawing_index";
          return false;
        }
      } else if (key == "dataset_optimum_display_scale") {
        if (!parse_int_strict(val, c.dataset_optimum_display_scale)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for dataset_optimum_display_scale";
          return false;
        }
      } else if (key == "larger_scale_available") {
        if (!parse_bool_strict(val, c.larger_scale_available)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for larger_scale_available";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown key '" + key + "' in [coverage]";
        return false;
      }
    } else if (current == Section::Geometry) {
      auto& g = out.geometry_checks.back();
      if (key == "check_id") {
        g.check_id = val;
      } else if (key == "dataset_id") {
        g.dataset_id = val;
      } else if (key == "feature_class") {
        g.feature_class = val;
      } else if (key == "is_group1_skin") {
        if (!parse_bool_strict(val, g.is_group1_skin)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for is_group1_skin";
          return false;
        }
      } else if (key == "curve_endpoints_valid") {
        if (!parse_bool_strict(val, g.curve_endpoints_valid)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for curve_endpoints_valid";
          return false;
        }
      } else if (key == "curve_self_intersecting") {
        if (!parse_bool_strict(val, g.curve_self_intersecting)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for curve_self_intersecting";
          return false;
        }
      } else if (key == "exterior_ring_closed") {
        if (!parse_bool_strict(val, g.exterior_ring_closed)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for exterior_ring_closed";
          return false;
        }
      } else if (key == "interior_holes_contained") {
        if (!parse_bool_strict(val, g.interior_holes_contained)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for interior_holes_contained";
          return false;
        }
      } else if (key == "interior_holes_disjoint") {
        if (!parse_bool_strict(val, g.interior_holes_disjoint)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for interior_holes_disjoint";
          return false;
        }
      } else if (key == "skin_has_uncovered_gap") {
        if (!parse_bool_strict(val, g.skin_has_uncovered_gap)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for skin_has_uncovered_gap";
          return false;
        }
      } else if (key == "skin_has_group1_overlap") {
        if (!parse_bool_strict(val, g.skin_has_group1_overlap)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for skin_has_group1_overlap";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown key '" + key + "' in [geometry]";
        return false;
      }
    }
  }

  return true;
}

bool load_s101_ps_governance_file(const std::string& path, S1pScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Failed to open S-101 PS governance file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_s101_ps_governance_ini(oss.str(), out, error);
}

std::string format_s101_ps_governance_summary(const S101PsGovernanceReport& report) {
  std::ostringstream oss;
  oss << "S-101 Ed.2.0.0 PS Governance [" << report.scenario_name << "]\n"
      << "Verdict: " << s1p_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n"
      << "MSVS: 1:" << report.msvs_scale
      << " | Checks: dataset=" << report.dataset_check_count
      << ", coverage=" << report.coverage_check_count
      << ", geometry=" << report.geometry_check_count << "\n"
      << "Advisories: overscale=" << report.overscale_count
      << ", severe_overscale=" << report.severe_overscale_count
      << ", larger_scale=" << report.larger_scale_available_count
      << " | Warnings: update_size=" << report.update_size_warning_count
      << ", scale_gap=" << report.scale_gap_warning_count
      << ", overscale_warn=" << report.overscale_warning_count << "\n";
  for (const auto& issue : report.issues) {
    oss << "  - [" << (issue.severity == S1pIssueSeverity::Invalid ? "INVALID" : "WARNING")
        << "] " << issue.code << " (" << issue.subject << "): " << issue.message << "\n";
  }
  return oss.str();
}

}  // namespace s100
