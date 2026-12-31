#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class DfdIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2,
};

enum class DfdVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3,
};

enum class DfdDataFormat : std::uint8_t {
  S101 = 1,
  S57 = 2,
};

struct DfdDisplayCheck {
  std::string check_id;                  // Unique non-empty ID
  int display_scale_den{45000};          // > 0 (e.g. 45000 or 22000)
  double center_lat_deg{60.9963};        // [-90, 90]
  double center_lon_deg{-32.4806};       // [-180, 180]
  bool s101_portrayed{true};
  bool s57_portrayed{false};
  bool older_format_notice_shown{false}; // Required true when s57_portrayed == true
  bool format_boundary_shown{false};     // Required true when s101_portrayed && s57_portrayed
  bool s100_overlays_on_s101{false};     // S-102/S-104/S-124 overlays over S-101 side
  bool s100_overlays_on_s57{false};      // true -> Invalid (S100OverlayOnS57Violation)
  std::string active_overlays;           // e.g. "S-102,S-104,S-124"
};

struct DfdPickEntry {
  DfdDataFormat format{DfdDataFormat::S101};
  std::string feature_class;             // e.g. "DRGARE", "DredgedArea"
  std::string source_cell;               // e.g. "GB5X01NW.000", "101AA00X01NW.000"
  bool provenance_shown{true};           // Must explicitly show format & cell attribution
};

struct DfdPickCheck {
  std::string check_id;                  // Unique non-empty ID
  int display_scale_den{45000};          // > 0
  double pick_lat_deg{60.9277};          // [-90, 90]
  double pick_lon_deg{-32.4966};         // [-180, 180]
  bool unified_display{true};            // false -> Invalid (DualFuelPickNotUnified)
  bool expect_both_formats{true};        // Requires both S57 and S101 entries present
  std::vector<DfdPickEntry> entries;
};

struct DfdScenario {
  std::string scenario_name;
  std::vector<DfdDisplayCheck> display_checks;
  std::vector<DfdPickCheck> pick_checks;
};

struct DfdValidationIssue {
  DfdIssueSeverity severity{DfdIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct DualFuelDisplayPickReport {
  DfdVerdict verdict{DfdVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int display_check_count{0};
  int pick_check_count{0};
  int side_by_side_count{0};
  int unified_mixed_pick_count{0};
  std::vector<DfdValidationIssue> issues;
};

const char* dfd_verdict_name(DfdVerdict v);
const char* dfd_format_name(DfdDataFormat f);
DfdScenario builtin_s164_dual_fuel_display_pick_scenario();
DualFuelDisplayPickReport evaluate_dual_fuel_display_pick(const DfdScenario& scenario);
bool parse_dual_fuel_display_pick_ini(std::string_view text, DfdScenario& out, std::string& error);
bool load_dual_fuel_display_pick_file(const std::string& path, DfdScenario& out, std::string& error);
std::string format_dual_fuel_display_pick_summary(const DualFuelDisplayPickReport& report);

} // namespace s100
