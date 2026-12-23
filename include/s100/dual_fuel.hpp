#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace s100 {

enum class EncBaseKind : std::uint8_t {
  S101 = 1,
  S57 = 2
};

enum class DualFuelWindowMode : std::uint8_t {
  Empty = 0,
  PureS101 = 1,
  PureS57 = 2,
  MixedDualFuel = 3
};

enum class DualFuelFunctionDomain : std::uint8_t {
  ImoCommon = 1,      // ScaleBoundary, LimitsOfData, SafetyContour, DepthZones, UpdateIdentification, Legend
  S100Exclusive = 2,  // EnhancedSafetyContour, WaterLevelAdjustment, S100Interoperability, PreferredLanguage
  S57Exclusive = 3    // NationalLanguage (§10.2)
};

enum class FunctionGateStatus : std::uint8_t {
  Active = 1,
  InactiveByRequest = 2,  // Requested disabled
  Deactivated = 3,        // Forced off on S-57 per S-98 §18.2
  NotApplicable = 4       // S-57-only parameter on S-101 (e.g. NationalLanguage per §10.2)
};

enum class OverlayInteractionKind : std::uint8_t {
  DisplayOnly = 1,  // Pure non-interacting overlay
  Esc = 2,          // Requests Enhanced Safety Contour interaction
  Wla = 3           // Requests Water Level Adjustment interaction
};

enum class OverlayVerdict : std::uint8_t {
  FullInteroperability = 1,   // S-100 overlay over S-101 partition
  NonInteractingOverlay = 2,  // Pure non-interacting overlay allowed over S-57
  BlockedOverS57 = 3          // ESC/WLA interaction over S-57 strictly blocked per S-98 §18.2
};

enum class ViewingGroupScope : std::uint8_t {
  SharedS57AndS100 = 1,  // Unified toggle across S-57 and S-100
  S100Only = 2           // Applies to S-100 layers only; inactive on S-57
};

struct DualFuelPartition {
  std::string id;
  EncBaseKind base_kind{EncBaseKind::S101};
  std::string area_label;
};

struct DualFuelOverlay {
  std::string id;
  std::string product;               // normalized uppercase, e.g. "S-102", "S-104", "S-111", "S-124", "S-129"
  std::string target_partition_id;   // must match a partition id
  OverlayInteractionKind interaction{OverlayInteractionKind::DisplayOnly};
};

struct DualFuelFunctionRequest {
  std::string name;                  // canonical or case-insensitive name
  bool requested_enabled{true};
};

struct DualFuelViewingGroupRequest {
  std::string group_id;              // e.g. "11010", "21010", "31010", "27020"
  std::string label;
  ViewingGroupScope scope{ViewingGroupScope::SharedS57AndS100};
  bool enabled{true};
};

struct DualFuelScenario {
  std::string viewport_id;
  std::vector<DualFuelPartition> partitions;
  std::vector<DualFuelOverlay> overlays;
  std::vector<DualFuelFunctionRequest> functions;
  std::vector<DualFuelViewingGroupRequest> viewing_groups;
};

struct DualFuelFunctionAssessment {
  std::string function_name;
  DualFuelFunctionDomain domain{DualFuelFunctionDomain::ImoCommon};
  bool requested_enabled{true};
  FunctionGateStatus s101_status{FunctionGateStatus::NotApplicable};
  FunctionGateStatus s57_status{FunctionGateStatus::NotApplicable};
  std::string reason;
};

struct DualFuelOverlayAssessment {
  DualFuelOverlay overlay;
  EncBaseKind target_base_kind{EncBaseKind::S101};
  OverlayVerdict verdict{OverlayVerdict::FullInteroperability};
  std::string reason;
};

struct DualFuelViewingGroupAssessment {
  DualFuelViewingGroupRequest group;
  bool s100_effective_enabled{false};
  bool s57_effective_enabled{false};
  bool s57_applicable{false};
  bool synchronized{true};   // Always true for SharedS57AndS100
  std::string status_label;  // "SHARED_SYNC" or "S100_ONLY_INACTIVE_S57"
};

struct DualFuelReport {
  std::string viewport_id;
  DualFuelWindowMode mode{DualFuelWindowMode::Empty};
  std::vector<DualFuelPartition> partitions;
  std::size_t s101_partition_count{0};
  std::size_t s57_partition_count{0};
  std::vector<DualFuelFunctionAssessment> function_assessments;
  std::vector<DualFuelOverlayAssessment> overlay_assessments;
  std::vector<DualFuelViewingGroupAssessment> viewing_group_assessments;
  std::size_t s57_deactivated_function_count{0};
  std::size_t blocked_overlay_count{0};
  std::size_t non_interacting_overlay_count{0};
  std::size_t shared_viewing_group_count{0};
  bool all_shared_viewing_groups_synced{true};
};

// Classifies canonical function names into IMO Common / S-100 Exclusive / S-57 Exclusive.
// Unknown function names default to S100Exclusive (conservative S-98 §18.2 gating over S-57).
DualFuelFunctionDomain classify_dual_fuel_function(const std::string& name);

// Evaluates S-98 §18 & §10.2 dual-fuel governance rules deterministically.
DualFuelReport evaluate_dual_fuel(const DualFuelScenario& scenario);

// Zero-dependency INI parser for [viewport], [partition], [overlay], [function], [viewing_group].
bool parse_dual_fuel_spec_text(const std::string& text,
                               DualFuelScenario* out,
                               std::string* error = nullptr);
bool load_dual_fuel_spec_file(const std::filesystem::path& path,
                              DualFuelScenario* out,
                              std::string* error = nullptr);

// Deterministic text summary for CLI --dump-dual-fuel and CTest assertions.
std::string format_dual_fuel_text(const DualFuelReport& report);

}  // namespace s100
