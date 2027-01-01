#include "s100/s102_tiling_governance.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <set>
#include <sstream>

namespace s100 {

namespace {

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

bool parse_double_strict(std::string_view sv, double& out) {
  const std::string s = trim_copy(sv);
  if (s.empty()) return false;
  char* end = nullptr;
  const double val = std::strtod(s.c_str(), &end);
  if (end == s.c_str() || *end != '\0' || !std::isfinite(val)) return false;
  out = val;
  return true;
}

bool parse_int_list_strict(std::string_view sv, std::vector<int>& out) {
  out.clear();
  const std::string s = trim_copy(sv);
  if (s.empty()) return true;
  std::size_t pos = 0;
  while (pos <= s.size()) {
    const std::size_t comma = s.find(',', pos);
    const std::string token = trim_copy(
        comma == std::string::npos ? std::string_view(s).substr(pos)
                                   : std::string_view(s).substr(pos, comma - pos));
    if (token.empty()) return false;
    int val = 0;
    if (!parse_int_strict(token, val)) return false;
    out.push_back(val);
    if (comma == std::string::npos) break;
    pos = comma + 1;
  }
  return true;
}

bool is_valid_s100_vertical_datum(int vd) {
  return (vd >= 1 && vd <= 30) || vd == 44;
}

void push_issue(S102TilingGovernanceReport& report,
                S2tIssueSeverity sev,
                std::string code,
                std::string subject,
                std::string message) {
  if (sev == S2tIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
  report.issues.push_back(S2tValidationIssue{
      sev, std::move(code), std::move(subject), std::move(message)});
}

}  // namespace

const char* s2t_verdict_name(S2tVerdict v) {
  switch (v) {
    case S2tVerdict::Valid:
      return "Valid";
    case S2tVerdict::Warning:
      return "Warning";
    case S2tVerdict::Invalid:
      return "Invalid";
  }
  return "Invalid";
}

S2tScenario builtin_s102_tiling_governance_scenario() {
  S2tScenario sc;
  sc.scenario_name = "IHO S-102 Ed.3.0.0 QoBC & Multi-Resolution Tiling Reference Suite";
  sc.max_resident_tiles = 4;
  sc.memory_budget_mb = 32.0;
  sc.eviction_or_lod_downgrade_active = false;

  {
    S2tCoverageInstanceCheck c1;
    c1.check_id = "COV-01";
    c1.dataset_id = "102GB00_HARBOUR_01";
    c1.product_specification = "INT.IHO.S-102.3.0";
    c1.instance_index = 1;
    c1.horizontal_crs = "EPSG:4326";
    c1.vertical_datum = 12;
    c1.positive_down_depth = true;
    c1.min_depth_m = 2.4;
    c1.max_depth_m = 28.6;
    c1.has_uncertainty_band = true;
    c1.uncertainty_all_nodata = false;
    c1.min_uncertainty_m = 0.15;
    sc.coverage_checks.push_back(std::move(c1));

    S2tCoverageInstanceCheck c2;
    c2.check_id = "COV-02";
    c2.dataset_id = "102GB00_APPROACH_02";
    c2.product_specification = "INT.IHO.S-102.3.0";
    c2.instance_index = 2;
    c2.horizontal_crs = "EPSG:4326";
    c2.vertical_datum = 44;
    c2.positive_down_depth = true;
    c2.min_depth_m = 8.0;
    c2.max_depth_m = 64.5;
    c2.has_uncertainty_band = false;
    c2.uncertainty_all_nodata = false;
    c2.min_uncertainty_m = -1.0;
    sc.coverage_checks.push_back(std::move(c2));
  }

  {
    S2tQobcRatCheck q1;
    q1.check_id = "QOBC-01";
    q1.dataset_id = "102GB00_HARBOUR_01";
    q1.group_name = "QualityOfBathymetryCoverage";
    q1.rat_ids = {1, 2, 3};
    q1.raster_quality_codes = {0, 1, 2, 3};
    q1.rat_required_columns_present = true;
    q1.pc3_coverage_fill_aligned = true;
    q1.pc3_qobc_null_instruction = true;
    sc.qobc_checks.push_back(std::move(q1));

    S2tQobcRatCheck q2;
    q2.check_id = "QOBC-02";
    q2.dataset_id = "102GB00_LEGACY_02";
    q2.group_name = "QualityOfSurvey";
    q2.rat_ids = {1, 2};
    q2.raster_quality_codes = {1, 2};
    q2.rat_required_columns_present = true;
    q2.pc3_coverage_fill_aligned = true;
    q2.pc3_qobc_null_instruction = true;
    sc.qobc_checks.push_back(std::move(q2));
  }

  {
    S2tTilePyramidCheck t1;
    t1.check_id = "TILE-01";
    t1.tile_id = "LOD0_R0C0";
    t1.lod_level = 0;
    t1.resolution_m = 1.0;
    t1.grid_cols = 256;
    t1.grid_rows = 256;
    t1.estimated_mb = 12.0;
    t1.viewport_scale = 10000.0;
    t1.active_in_viewport = true;
    sc.tile_checks.push_back(std::move(t1));

    S2tTilePyramidCheck t2;
    t2.check_id = "TILE-02";
    t2.tile_id = "LOD0_R0C1";
    t2.lod_level = 0;
    t2.resolution_m = 1.0;
    t2.grid_cols = 256;
    t2.grid_rows = 256;
    t2.estimated_mb = 12.0;
    t2.viewport_scale = 10000.0;
    t2.active_in_viewport = true;
    sc.tile_checks.push_back(std::move(t2));

    S2tTilePyramidCheck t3;
    t3.check_id = "TILE-03";
    t3.tile_id = "LOD1_R0C0";
    t3.lod_level = 1;
    t3.resolution_m = 4.0;
    t3.grid_cols = 256;
    t3.grid_rows = 256;
    t3.estimated_mb = 10.0;
    t3.viewport_scale = 25000.0;
    t3.active_in_viewport = true;
    sc.tile_checks.push_back(std::move(t3));

    S2tTilePyramidCheck t4;
    t4.check_id = "TILE-04";
    t4.tile_id = "LOD2_R0C0";
    t4.lod_level = 2;
    t4.resolution_m = 16.0;
    t4.grid_cols = 256;
    t4.grid_rows = 256;
    t4.estimated_mb = 6.0;
    t4.viewport_scale = 100000.0;
    t4.active_in_viewport = true;
    sc.tile_checks.push_back(std::move(t4));
  }

  return sc;
}

S102TilingGovernanceReport evaluate_s102_tiling_governance(const S2tScenario& scenario) {
  S102TilingGovernanceReport report;
  report.scenario_name = scenario.scenario_name.empty() ? "Unnamed S-102 Ed.3 Scenario" : scenario.scenario_name;
  report.coverage_check_count = static_cast<int>(scenario.coverage_checks.size());
  report.qobc_check_count = static_cast<int>(scenario.qobc_checks.size());
  report.tile_check_count = static_cast<int>(scenario.tile_checks.size());

  // 1. Scenario-level config checks
  if (scenario.coverage_checks.empty() && scenario.qobc_checks.empty() && scenario.tile_checks.empty()) {
    push_issue(report,
               S2tIssueSeverity::Invalid,
               "InvalidScenarioConfig",
               report.scenario_name,
               "Scenario contains no coverage, QoBC, or tile pyramid checks.");
  }
  if (scenario.max_resident_tiles <= 0) {
    push_issue(report,
               S2tIssueSeverity::Invalid,
               "InvalidScenarioConfig",
               report.scenario_name,
               "max_resident_tiles must be > 0.");
  }
  if (!std::isfinite(scenario.memory_budget_mb) || scenario.memory_budget_mb <= 0.0) {
    push_issue(report,
               S2tIssueSeverity::Invalid,
               "InvalidScenarioConfig",
               report.scenario_name,
               "memory_budget_mb must be finite and > 0.0.");
  }

  std::set<std::string> seen_check_ids;
  auto register_check_id = [&](const std::string& cid, const char* kind) {
    if (cid.empty()) {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "InvalidScenarioConfig",
                 kind,
                 std::string(kind) + " has empty check_id.");
      return;
    }
    if (!seen_check_ids.insert(cid).second) {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "InvalidScenarioConfig",
                 cid,
                 "Duplicate check_id across scenario checks: " + cid);
    }
  };

  // 2. Coverage instance checks (S-102 Ed. 3.0.0)
  for (const auto& c : scenario.coverage_checks) {
    register_check_id(c.check_id, "coverage");
    const std::string subj = c.check_id.empty() ? "coverage" : c.check_id;
    if (c.dataset_id.empty()) {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "InvalidScenarioConfig",
                 subj,
                 "Coverage check has empty dataset_id.");
    }
    if (c.product_specification != "INT.IHO.S-102.3.0") {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "CoverageMetadataOrDepthViolation",
                 subj,
                 "product_specification must be INT.IHO.S-102.3.0 (got '" + c.product_specification + "').");
    }
    if (c.instance_index < 1) {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "CoverageMetadataOrDepthViolation",
                 subj,
                 "BathymetryCoverage instance_index must be >= 1.");
    }
    if (c.horizontal_crs.empty()) {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "CoverageMetadataOrDepthViolation",
                 subj,
                 "horizontal_crs must not be empty.");
    }
    if (!is_valid_s100_vertical_datum(c.vertical_datum)) {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "CoverageMetadataOrDepthViolation",
                 subj,
                 "vertical_datum must be in 1..30 or 44 (got " + std::to_string(c.vertical_datum) + ").");
    }
    if (!c.positive_down_depth) {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "CoverageMetadataOrDepthViolation",
                 subj,
                 "Depth sign convention must be positive-down (positive-up elevation rejected).");
    }
    if (!std::isfinite(c.min_depth_m) || !std::isfinite(c.max_depth_m) || c.min_depth_m > c.max_depth_m) {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "CoverageMetadataOrDepthViolation",
                 subj,
                 "Depth range must be finite with min_depth_m <= max_depth_m.");
    }
    if (!c.has_uncertainty_band || c.uncertainty_all_nodata) {
      ++report.uncertainty_warning_count;
      push_issue(report,
                 S2tIssueSeverity::Warning,
                 "UncertaintyMissingOrAllNodata",
                 subj,
                 !c.has_uncertainty_band
                     ? "Optional Band 2 uncertainty is absent; bathymetric uncertainty governance degraded."
                     : "Optional Band 2 uncertainty is all nodata/fill.");
    } else {
      if (!std::isfinite(c.min_uncertainty_m) ||
          (c.min_uncertainty_m < 0.0 && std::fabs(c.min_uncertainty_m - (-1.0)) > 1e-6)) {
        push_issue(report,
                   S2tIssueSeverity::Invalid,
                   "CoverageMetadataOrDepthViolation",
                   subj,
                   "Negative non-fill uncertainty value is invalid (must be >= 0.0 or fill -1.0).");
      }
    }
  }

  // 3. QualityOfBathymetryCoverage RAT & PC 3.0.0 checks
  for (const auto& q : scenario.qobc_checks) {
    register_check_id(q.check_id, "qobc");
    const std::string subj = q.check_id.empty() ? "qobc" : q.check_id;
    if (q.dataset_id.empty()) {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "InvalidScenarioConfig",
                 subj,
                 "QoBC check has empty dataset_id.");
    }
    if (q.group_name == "QualityOfSurvey") {
      ++report.legacy_qos_warning_count;
      push_issue(report,
                 S2tIssueSeverity::Warning,
                 "LegacyQualityOfSurveyGroupName",
                 subj,
                 "Legacy group name QualityOfSurvey used under S-102 Ed.3.0.0; migrate to QualityOfBathymetryCoverage.");
    } else if (q.group_name != "QualityOfBathymetryCoverage") {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "QobcRatOrPc3Violation",
                 subj,
                 "Invalid QoBC group_name '" + q.group_name +
                     "' (expected QualityOfBathymetryCoverage or legacy QualityOfSurvey).");
    }
    if (!q.rat_required_columns_present) {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "QobcRatOrPc3Violation",
                 subj,
                 "featureAttributeTable is missing required S-102 Ed.3.0.0 / S-44 quality columns.");
    }

    std::set<int> rat_id_set;
    if (q.rat_ids.empty()) {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "QobcRatOrPc3Violation",
                 subj,
                 "featureAttributeTable rat_ids must not be empty.");
    } else {
      bool rat_id_invalid = false;
      for (int id : q.rat_ids) {
        if (id <= 0 || !rat_id_set.insert(id).second) {
          rat_id_invalid = true;
          break;
        }
      }
      if (rat_id_invalid) {
        push_issue(report,
                   S2tIssueSeverity::Invalid,
                   "QobcRatOrPc3Violation",
                   subj,
                   "featureAttributeTable rat_ids must contain unique positive IDs.");
      }
    }

    for (int code : q.raster_quality_codes) {
      if (code == 0) continue;
      if (rat_id_set.find(code) == rat_id_set.end()) {
        push_issue(report,
                   S2tIssueSeverity::Invalid,
                   "QobcRatOrPc3Violation",
                   subj,
                   "Orphan raster quality code " + std::to_string(code) +
                       " has no matching id in featureAttributeTable.");
        break;
      }
    }

    if (!q.pc3_coverage_fill_aligned) {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "QobcRatOrPc3Violation",
                 subj,
                 "S-102 PC 3.0.0 BathymetryCoverage CoverageFill/LookupEntry alignment failed.");
    }
    if (!q.pc3_qobc_null_instruction) {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "QobcRatOrPc3Violation",
                 subj,
                 "S-102 PC 3.0.0 QualityOfBathymetryCoverage nullInstruction alignment failed.");
    }
  }

  // 4. Multi-resolution tile pyramid & streaming budget checks
  std::set<std::string> seen_tile_ids;
  struct LodResRange {
    double min_res{0.0};
    double max_res{0.0};
    std::string sample_subject;
  };
  std::map<int, LodResRange> lod_ranges;

  for (const auto& t : scenario.tile_checks) {
    register_check_id(t.check_id, "tile");
    const std::string subj = t.check_id.empty() ? "tile" : t.check_id;
    if (t.tile_id.empty()) {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "InvalidScenarioConfig",
                 subj,
                 "Tile check has empty tile_id.");
    } else if (!seen_tile_ids.insert(t.tile_id).second) {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "InvalidScenarioConfig",
                 subj,
                 "Duplicate tile_id: " + t.tile_id);
    }

    const bool struct_bad =
        t.lod_level < 0 || !std::isfinite(t.resolution_m) || t.resolution_m <= 0.0 ||
        t.grid_cols <= 0 || t.grid_rows <= 0 || !std::isfinite(t.estimated_mb) ||
        t.estimated_mb < 0.0 || !std::isfinite(t.viewport_scale) || t.viewport_scale <= 0.0;
    if (struct_bad) {
      push_issue(report,
                 S2tIssueSeverity::Invalid,
                 "TileStructureViolation",
                 subj,
                 "Tile has invalid LOD, resolution, grid dimensions, estimated_mb, or viewport_scale.");
    } else {
      auto it = lod_ranges.find(t.lod_level);
      if (it == lod_ranges.end()) {
        lod_ranges.emplace(t.lod_level, LodResRange{t.resolution_m, t.resolution_m, subj});
      } else {
        it->second.min_res = std::min(it->second.min_res, t.resolution_m);
        it->second.max_res = std::max(it->second.max_res, t.resolution_m);
      }
      if (t.active_in_viewport) {
        ++report.active_tile_count;
        report.active_memory_mb += t.estimated_mb;
      }
    }
  }

  // LOD monotonicity check: coarser LOD (lod_b > lod_a) must have strictly larger resolution
  bool has_prev_lod = false;
  int prev_lod = 0;
  double prev_max_res = 0.0;
  for (const auto& kv : lod_ranges) {
    const int lod = kv.first;
    const LodResRange& rng = kv.second;
    if (has_prev_lod) {
      if (rng.min_res <= prev_max_res) {
        push_issue(report,
                   S2tIssueSeverity::Invalid,
                   "LodMonotonicityViolation",
                   rng.sample_subject,
                   "LOD " + std::to_string(lod) + " resolution must be strictly greater than finer LOD " +
                       std::to_string(prev_lod) + ".");
      }
    }
    prev_lod = lod;
    prev_max_res = std::max(prev_max_res, rng.max_res);
    has_prev_lod = true;
  }

  // Streaming tile count / memory budget warning
  if (scenario.max_resident_tiles > 0 && std::isfinite(scenario.memory_budget_mb) &&
      scenario.memory_budget_mb > 0.0) {
    const bool count_over = report.active_tile_count > scenario.max_resident_tiles;
    const bool mem_over = report.active_memory_mb > scenario.memory_budget_mb;
    if ((count_over || mem_over) && !scenario.eviction_or_lod_downgrade_active) {
      ++report.budget_overrun_warning_count;
      std::ostringstream oss;
      oss << std::fixed << std::setprecision(1)
          << "Active viewport tiles (" << report.active_tile_count << "/" << scenario.max_resident_tiles
          << ") or memory (" << report.active_memory_mb << "/" << scenario.memory_budget_mb
          << " MB) exceeded budget without eviction or LOD downgrade.";
      push_issue(report,
                 S2tIssueSeverity::Warning,
                 "TileMemoryOrCountBudgetExceeded",
                 report.scenario_name,
                 oss.str());
    }
  }

  if (report.invalid_count > 0) {
    report.verdict = S2tVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = S2tVerdict::Warning;
  } else {
    report.verdict = S2tVerdict::Valid;
  }
  return report;
}

bool parse_s102_tiling_governance_ini(std::string_view text, S2tScenario& out, std::string& error) {
  error.clear();
  out = S2tScenario{};

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Scenario, Coverage, Qobc, Tile };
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
      } else if (sec == "coverage") {
        current = Section::Coverage;
        out.coverage_checks.emplace_back();
      } else if (sec == "qobc") {
        current = Section::Qobc;
        out.qobc_checks.emplace_back();
      } else if (sec == "tile") {
        current = Section::Tile;
        out.tile_checks.emplace_back();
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
      } else if (key == "max_resident_tiles") {
        if (!parse_int_strict(val, out.max_resident_tiles)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for max_resident_tiles";
          return false;
        }
      } else if (key == "memory_budget_mb") {
        if (!parse_double_strict(val, out.memory_budget_mb)) {
          error = "Line " + std::to_string(line_no) + ": invalid number for memory_budget_mb";
          return false;
        }
      } else if (key == "eviction_or_lod_downgrade_active") {
        if (!parse_bool_strict(val, out.eviction_or_lod_downgrade_active)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for eviction_or_lod_downgrade_active";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown key '" + key + "' in [scenario]";
        return false;
      }
    } else if (current == Section::Coverage) {
      auto& c = out.coverage_checks.back();
      if (key == "check_id") {
        c.check_id = val;
      } else if (key == "dataset_id") {
        c.dataset_id = val;
      } else if (key == "product_specification") {
        c.product_specification = val;
      } else if (key == "instance_index") {
        if (!parse_int_strict(val, c.instance_index)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for instance_index";
          return false;
        }
      } else if (key == "horizontal_crs") {
        c.horizontal_crs = val;
      } else if (key == "vertical_datum") {
        if (!parse_int_strict(val, c.vertical_datum)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for vertical_datum";
          return false;
        }
      } else if (key == "positive_down_depth") {
        if (!parse_bool_strict(val, c.positive_down_depth)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for positive_down_depth";
          return false;
        }
      } else if (key == "min_depth_m") {
        if (!parse_double_strict(val, c.min_depth_m)) {
          error = "Line " + std::to_string(line_no) + ": invalid number for min_depth_m";
          return false;
        }
      } else if (key == "max_depth_m") {
        if (!parse_double_strict(val, c.max_depth_m)) {
          error = "Line " + std::to_string(line_no) + ": invalid number for max_depth_m";
          return false;
        }
      } else if (key == "has_uncertainty_band") {
        if (!parse_bool_strict(val, c.has_uncertainty_band)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for has_uncertainty_band";
          return false;
        }
      } else if (key == "uncertainty_all_nodata") {
        if (!parse_bool_strict(val, c.uncertainty_all_nodata)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for uncertainty_all_nodata";
          return false;
        }
      } else if (key == "min_uncertainty_m") {
        if (!parse_double_strict(val, c.min_uncertainty_m)) {
          error = "Line " + std::to_string(line_no) + ": invalid number for min_uncertainty_m";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown key '" + key + "' in [coverage]";
        return false;
      }
    } else if (current == Section::Qobc) {
      auto& q = out.qobc_checks.back();
      if (key == "check_id") {
        q.check_id = val;
      } else if (key == "dataset_id") {
        q.dataset_id = val;
      } else if (key == "group_name") {
        q.group_name = val;
      } else if (key == "rat_ids") {
        if (!parse_int_list_strict(val, q.rat_ids)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer list for rat_ids";
          return false;
        }
      } else if (key == "raster_quality_codes") {
        if (!parse_int_list_strict(val, q.raster_quality_codes)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer list for raster_quality_codes";
          return false;
        }
      } else if (key == "rat_required_columns_present") {
        if (!parse_bool_strict(val, q.rat_required_columns_present)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for rat_required_columns_present";
          return false;
        }
      } else if (key == "pc3_coverage_fill_aligned") {
        if (!parse_bool_strict(val, q.pc3_coverage_fill_aligned)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for pc3_coverage_fill_aligned";
          return false;
        }
      } else if (key == "pc3_qobc_null_instruction") {
        if (!parse_bool_strict(val, q.pc3_qobc_null_instruction)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for pc3_qobc_null_instruction";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown key '" + key + "' in [qobc]";
        return false;
      }
    } else if (current == Section::Tile) {
      auto& t = out.tile_checks.back();
      if (key == "check_id") {
        t.check_id = val;
      } else if (key == "tile_id") {
        t.tile_id = val;
      } else if (key == "lod_level") {
        if (!parse_int_strict(val, t.lod_level)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for lod_level";
          return false;
        }
      } else if (key == "resolution_m") {
        if (!parse_double_strict(val, t.resolution_m)) {
          error = "Line " + std::to_string(line_no) + ": invalid number for resolution_m";
          return false;
        }
      } else if (key == "grid_cols") {
        if (!parse_int_strict(val, t.grid_cols)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for grid_cols";
          return false;
        }
      } else if (key == "grid_rows") {
        if (!parse_int_strict(val, t.grid_rows)) {
          error = "Line " + std::to_string(line_no) + ": invalid integer for grid_rows";
          return false;
        }
      } else if (key == "estimated_mb") {
        if (!parse_double_strict(val, t.estimated_mb)) {
          error = "Line " + std::to_string(line_no) + ": invalid number for estimated_mb";
          return false;
        }
      } else if (key == "viewport_scale") {
        if (!parse_double_strict(val, t.viewport_scale)) {
          error = "Line " + std::to_string(line_no) + ": invalid number for viewport_scale";
          return false;
        }
      } else if (key == "active_in_viewport") {
        if (!parse_bool_strict(val, t.active_in_viewport)) {
          error = "Line " + std::to_string(line_no) + ": invalid boolean for active_in_viewport";
          return false;
        }
      } else {
        error = "Line " + std::to_string(line_no) + ": unknown key '" + key + "' in [tile]";
        return false;
      }
    }
  }

  return true;
}

bool load_s102_tiling_governance_file(const std::string& path, S2tScenario& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Failed to open S-102 tiling governance file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_s102_tiling_governance_ini(oss.str(), out, error);
}

std::string format_s102_tiling_governance_summary(const S102TilingGovernanceReport& report) {
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(1);
  oss << "S-102 Ed.3.0.0 QoBC & Tiling Governance [" << report.scenario_name << "]\n"
      << "Verdict: " << s2t_verdict_name(report.verdict)
      << " (invalid=" << report.invalid_count
      << ", warning=" << report.warning_count << ")\n"
      << "Checks: coverage=" << report.coverage_check_count
      << ", qobc=" << report.qobc_check_count
      << ", tile=" << report.tile_check_count
      << " | active_tiles=" << report.active_tile_count
      << ", active_memory_mb=" << report.active_memory_mb << "\n"
      << "Warnings: uncertainty=" << report.uncertainty_warning_count
      << ", legacy_qos=" << report.legacy_qos_warning_count
      << ", budget_overrun=" << report.budget_overrun_warning_count << "\n";
  for (const auto& issue : report.issues) {
    oss << "  - [" << (issue.severity == S2tIssueSeverity::Invalid ? "INVALID" : "WARNING")
        << "] " << issue.code << " (" << issue.subject << "): " << issue.message << "\n";
  }
  return oss.str();
}

}  // namespace s100
