#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "s100/update_review.hpp"  // Reuses s100::ManualUpdateAction (Add/Delete/Modify)

namespace s100 {

enum class ManualUpdateGeometry : std::uint8_t {
  Point = 1,
  Curve = 2,
  Surface = 3
};

enum class ManualUpdateSymbolId : std::uint8_t {
  // Table 8 — Point (8)
  Depth = 1,
  Underwater = 2,
  Wreck = 3,
  Obstruction = 4,
  Beacon = 5,
  Buoy = 6,
  CautionVicinity = 7,
  CautionObjectMissing = 8,
  // Table 9 — Curve (3)
  DangerCurve = 9,
  CableCurve = 10,
  OtherCurve = 11,
  // Table 10 — Surface (3)
  RestrictedArea = 12,
  CautionArea = 13,
  OtherSurface = 14
};

enum class ManualUpdateAlertLevel : std::uint8_t {
  None = 0,
  Indication = 1,
  Warning = 2,
  Alarm = 3
};

struct ManualUpdateSymbolSpec {
  ManualUpdateSymbolId id{ManualUpdateSymbolId::Depth};
  const char* canonical_key{""};
  const char* display_name{""};
  ManualUpdateGeometry geometry{ManualUpdateGeometry::Point};
  const char* s101_attribute_guidance{""};
  bool requires_depth_value{false};
  bool requires_information_text{false};
};

struct ManualUpdateEntrySpec {
  std::string id;
  ManualUpdateAction action{ManualUpdateAction::Add};
  ManualUpdateGeometry geometry{ManualUpdateGeometry::Point};
  std::string symbol_key;
  std::string target_feature_id;  // Mandatory for Delete & Modify
  std::string source;             // Mandatory provenance (§12.12.1)
  std::string entered_by;         // Mandatory provenance (§12.12.1)
  std::string entered_utc;        // Mandatory provenance (§12.12.1)
  std::optional<double> depth_value_m;
  std::string water_level_effect;
  std::string information_text;
  std::size_t point_count{0};  // Point >= 1, Curve >= 2, Surface >= 3
  bool archived{false};
};

struct ManualUpdatesScenario {
  double safety_contour_m{10.0};  // Must be > 0
  std::string voyage_id;
  std::vector<ManualUpdateEntrySpec> updates;
};

struct ManualUpdateEntryResult {
  ManualUpdateEntrySpec spec;
  std::optional<ManualUpdateSymbolId> resolved_symbol;
  std::string resolved_symbol_name;
  bool valid{true};
  bool preserves_official_enc{true};  // Always true per §12.12.1
  bool displayed{false};              // false if archived or invalid
  ManualUpdateAlertLevel alert_level{ManualUpdateAlertLevel::None};
  std::string alert_category;
  std::vector<std::string> validation_errors;
};

struct ManualUpdatesReport {
  double safety_contour_m{10.0};
  std::string voyage_id;
  std::size_t catalogue_symbol_count{14};
  bool official_enc_preserved{true};
  std::size_t total_count{0};
  std::size_t active_count{0};
  std::size_t archived_count{0};
  std::size_t valid_count{0};
  std::size_t invalid_count{0};
  std::size_t alarm_count{0};
  std::size_t warning_count{0};
  std::size_t indication_count{0};
  std::vector<ManualUpdateEntryResult> results;
};

// Complete 14-symbol S-98 Appendix A Tables 8-10 registry (8 Point + 3 Curve + 3 Surface).
const std::vector<ManualUpdateSymbolSpec>& manual_update_symbol_registry();

// Lookup symbol by key or display name with strict geometry binding; returns std::nullopt on mismatch.
std::optional<ManualUpdateSymbolSpec> lookup_manual_update_symbol(
    const std::string& key_or_name,
    ManualUpdateGeometry geometry);

// Evaluates S-98 Appendix A & §12.12.1 manual update compliance, alerts & archival lifecycle.
bool evaluate_manual_updates(const ManualUpdatesScenario& scenario,
                             ManualUpdatesReport* out,
                             std::string* error = nullptr);

// Zero-dependency UTF-8 INI loader for [meta] and [update].
bool parse_manual_updates_spec_text(const std::string& text,
                                    ManualUpdatesScenario* out,
                                    std::string* error = nullptr);
bool load_manual_updates_spec_file(const std::filesystem::path& path,
                                   ManualUpdatesScenario* out,
                                   std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-manual-updates & CTest.
std::string format_manual_updates_text(const ManualUpdatesReport& report);

}  // namespace s100
