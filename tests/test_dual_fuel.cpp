#include "s100/dual_fuel.hpp"

#include <iostream>
#include <string>

namespace {

int g_failures = 0;

void check(bool cond, const char* msg, int line) {
  if (!cond) {
    std::cerr << "FAIL [line " << line << "]: " << msg << "\n";
    ++g_failures;
  }
}

#define CHECK(cond, msg) check((cond), (msg), __LINE__)

}  // namespace

int main() {
  // 1. Window mode classification: Empty, PureS101, PureS57, MixedDualFuel
  {
    s100::DualFuelScenario empty;
    CHECK(s100::evaluate_dual_fuel(empty).mode == s100::DualFuelWindowMode::Empty, "Empty mode");

    s100::DualFuelScenario pure101;
    pure101.partitions.push_back({"P101", s100::EncBaseKind::S101, "West"});
    const auto r101 = s100::evaluate_dual_fuel(pure101);
    CHECK(r101.mode == s100::DualFuelWindowMode::PureS101 && r101.s101_partition_count == 1 && r101.s57_partition_count == 0,
          "PureS101 mode");

    s100::DualFuelScenario pure57;
    pure57.partitions.push_back({"P57", s100::EncBaseKind::S57, "East"});
    const auto r57 = s100::evaluate_dual_fuel(pure57);
    CHECK(r57.mode == s100::DualFuelWindowMode::PureS57 && r57.s57_partition_count == 1 && r57.s101_partition_count == 0,
          "PureS57 mode");
  }

  // 2. Function classification & domain rules
  {
    CHECK(s100::classify_dual_fuel_function("SafetyContour") == s100::DualFuelFunctionDomain::ImoCommon, "SafetyContour IMO");
    CHECK(s100::classify_dual_fuel_function("scale_boundary") == s100::DualFuelFunctionDomain::ImoCommon, "ScaleBoundary IMO");
    CHECK(s100::classify_dual_fuel_function("LimitsOfData") == s100::DualFuelFunctionDomain::ImoCommon, "LimitsOfData IMO");
    CHECK(s100::classify_dual_fuel_function("DepthZones") == s100::DualFuelFunctionDomain::ImoCommon, "DepthZones IMO");
    CHECK(s100::classify_dual_fuel_function("UpdateIdentification") == s100::DualFuelFunctionDomain::ImoCommon, "UpdateId IMO");
    CHECK(s100::classify_dual_fuel_function("Legend") == s100::DualFuelFunctionDomain::ImoCommon, "Legend IMO");

    CHECK(s100::classify_dual_fuel_function("EnhancedSafetyContour") == s100::DualFuelFunctionDomain::S100Exclusive, "ESC S100");
    CHECK(s100::classify_dual_fuel_function("ESC") == s100::DualFuelFunctionDomain::S100Exclusive, "ESC alias S100");
    CHECK(s100::classify_dual_fuel_function("WaterLevelAdjustment") == s100::DualFuelFunctionDomain::S100Exclusive, "WLA S100");
    CHECK(s100::classify_dual_fuel_function("WLA") == s100::DualFuelFunctionDomain::S100Exclusive, "WLA alias S100");
    CHECK(s100::classify_dual_fuel_function("S100Interoperability") == s100::DualFuelFunctionDomain::S100Exclusive, "Interop S100");
    CHECK(s100::classify_dual_fuel_function("PreferredLanguage") == s100::DualFuelFunctionDomain::S100Exclusive, "PrefLang S100");
    CHECK(s100::classify_dual_fuel_function("CustomFutureS100Feature") == s100::DualFuelFunctionDomain::S100Exclusive, "Unknown defaults S100");

    CHECK(s100::classify_dual_fuel_function("NationalLanguage") == s100::DualFuelFunctionDomain::S57Exclusive, "NatLang S57");
  }

  // 3-7. Full MixedDualFuel INI scenario: function gating, §10.2 language domains, overlays, viewing groups, deterministic text
  {
    const std::string valid_ini = R"(
# IHO S-98 §18 Dual-Fuel mixed viewport
[viewport]
id = STRAIT_MAIN

[partition]
id = ZONE_S101
base = S-101
area = West Approach

[partition]
id = ZONE_S57
base = S-57
area = East Channel

[function]
name = SafetyContour
enabled = true

[function]
name = ScaleBoundary
enabled = true

[function]
name = EnhancedSafetyContour
enabled = true

[function]
name = WaterLevelAdjustment
enabled = true

[function]
name = PreferredLanguage
enabled = true

[function]
name = NationalLanguage
enabled = true

[overlay]
id = OV_S102_101
product = S-102
target_partition = ZONE_S101
interaction = esc

[overlay]
id = OV_S124_57
product = S-124
target_partition = ZONE_S57
interaction = display_only

[overlay]
id = OV_S102_57_ESC
product = S-102
target_partition = ZONE_S57
interaction = esc

[overlay]
id = OV_S104_57_WLA
product = S-104
target_partition = ZONE_S57
interaction = wla

[viewing_group]
id = 11010
label = Display Base
scope = shared
enabled = true

[viewing_group]
id = 21010
label = Standard
scope = shared
enabled = false

[viewing_group]
id = 27020
label = S-100 Bathymetry
scope = s100_only
enabled = true
)";
    s100::DualFuelScenario sc;
    std::string err;
    CHECK(s100::parse_dual_fuel_spec_text(valid_ini, &sc, &err), "parse valid dual-fuel ini");

    const auto rep = s100::evaluate_dual_fuel(sc);
    CHECK(rep.mode == s100::DualFuelWindowMode::MixedDualFuel, "MixedDualFuel mode");
    CHECK(rep.s101_partition_count == 1 && rep.s57_partition_count == 1, "1 S-101 + 1 S-57 partition");

    // Function gating checks
    CHECK(rep.function_assessments.size() == 6, "6 function assessments");
    // SafetyContour & ScaleBoundary active on both
    CHECK(rep.function_assessments[0].s101_status == s100::FunctionGateStatus::Active &&
              rep.function_assessments[0].s57_status == s100::FunctionGateStatus::Active,
          "SafetyContour active on both");
    CHECK(rep.function_assessments[1].s101_status == s100::FunctionGateStatus::Active &&
              rep.function_assessments[1].s57_status == s100::FunctionGateStatus::Active,
          "ScaleBoundary active on both");
    // ESC & WLA active on S-101, Deactivated on S-57
    CHECK(rep.function_assessments[2].s101_status == s100::FunctionGateStatus::Active &&
              rep.function_assessments[2].s57_status == s100::FunctionGateStatus::Deactivated,
          "ESC active on S-101, Deactivated on S-57");
    CHECK(rep.function_assessments[3].s101_status == s100::FunctionGateStatus::Active &&
              rep.function_assessments[3].s57_status == s100::FunctionGateStatus::Deactivated,
          "WLA active on S-101, Deactivated on S-57");
    // §10.2 language domain segregation
    CHECK(rep.function_assessments[4].s101_status == s100::FunctionGateStatus::Active &&
              rep.function_assessments[4].s57_status == s100::FunctionGateStatus::Deactivated,
          "PreferredLanguage active on S-101, Deactivated on S-57");
    CHECK(rep.function_assessments[5].s101_status == s100::FunctionGateStatus::NotApplicable &&
              rep.function_assessments[5].s57_status == s100::FunctionGateStatus::Active,
          "NationalLanguage N/A on S-101, Active on S-57");
    CHECK(rep.s57_deactivated_function_count == 3, "3 S-57 deactivated functions (ESC, WLA, PreferredLanguage)");

    // Overlay verdicts
    CHECK(rep.overlay_assessments.size() == 4, "4 overlay assessments");
    CHECK(rep.overlay_assessments[0].verdict == s100::OverlayVerdict::FullInteroperability,
          "S-102 over S-101 -> FullInteroperability");
    CHECK(rep.overlay_assessments[1].verdict == s100::OverlayVerdict::NonInteractingOverlay,
          "S-124 display_only over S-57 -> NonInteractingOverlay");
    CHECK(rep.overlay_assessments[2].verdict == s100::OverlayVerdict::BlockedOverS57,
          "S-102 ESC over S-57 -> BlockedOverS57");
    CHECK(rep.overlay_assessments[3].verdict == s100::OverlayVerdict::BlockedOverS57,
          "S-104 WLA over S-57 -> BlockedOverS57");
    CHECK(rep.non_interacting_overlay_count == 1 && rep.blocked_overlay_count == 2,
          "1 non-interacting + 2 blocked overlays");

    // Combined viewing groups
    CHECK(rep.viewing_group_assessments.size() == 3, "3 viewing group assessments");
    CHECK(rep.viewing_group_assessments[0].s100_effective_enabled &&
              rep.viewing_group_assessments[0].s57_effective_enabled &&
              rep.viewing_group_assessments[0].status_label == "SHARED_SYNC",
          "Shared VG 11010 ON synced");
    CHECK(!rep.viewing_group_assessments[1].s100_effective_enabled &&
              !rep.viewing_group_assessments[1].s57_effective_enabled &&
              rep.viewing_group_assessments[1].status_label == "SHARED_SYNC",
          "Shared VG 21010 OFF synced");
    CHECK(rep.viewing_group_assessments[2].s100_effective_enabled &&
              !rep.viewing_group_assessments[2].s57_applicable &&
              !rep.viewing_group_assessments[2].s57_effective_enabled &&
              rep.viewing_group_assessments[2].status_label == "S100_ONLY_INACTIVE_S57",
          "S100Only VG 27020 inactive on S-57");
    CHECK(rep.shared_viewing_group_count == 2 && rep.all_shared_viewing_groups_synced,
          "All shared viewing groups synced");

    // Deterministic text output
    const std::string text = s100::format_dual_fuel_text(rep);
    CHECK(text.find("Viewport: STRAIT_MAIN | Mode: MIXED_DUAL_FUEL") != std::string::npos, "text has mode");
    CHECK(text.find("Partitions: S-101=1, S-57=1") != std::string::npos, "text has partition counts");
    CHECK(text.find("S-57 Deactivated Functions: 3") != std::string::npos, "text has deactivated count");
    CHECK(text.find("Blocked Overlays: 2") != std::string::npos, "text has blocked count");
    CHECK(text.find("Non-Interacting Overlays: 1") != std::string::npos, "text has non-interacting count");
    CHECK(text.find("Shared Viewing Groups Synced: YES (2)") != std::string::npos, "text has synced count");
    CHECK(text.find("EnhancedSafetyContour | S100_EXCLUSIVE | req=ON | S-101=ACTIVE | S-57=DEACTIVATED") != std::string::npos,
          "text has ESC gating");
    CHECK(text.find("NationalLanguage | S57_EXCLUSIVE | req=ON | S-101=N/A | S-57=ACTIVE") != std::string::npos,
          "text has NationalLanguage gating");
    CHECK(text.find("OV_S102_57_ESC | S-102 | target=ZONE_S57 (S-57) | ESC | BLOCKED_OVER_S57") != std::string::npos,
          "text has blocked ESC overlay");
    CHECK(text.find("27020 (S-100 Bathymetry) | S-100=ON | S-57=N/A | S100_ONLY_INACTIVE_S57") != std::string::npos,
          "text has S100Only VG");
  }

  // Invalid INI cases
  {
    s100::DualFuelScenario bad;
    std::string err;
    CHECK(!s100::parse_dual_fuel_spec_text("", &bad, &err), "empty ini rejected");
    CHECK(!s100::parse_dual_fuel_spec_text("[unknown]\nid=1\n", &bad, &err), "unknown section rejected");
    CHECK(!s100::parse_dual_fuel_spec_text("[viewport]\nid=V1\n", &bad, &err), "zero partitions rejected");
    CHECK(!s100::parse_dual_fuel_spec_text("[partition]\nid=P1\nbase=S-999\n", &bad, &err), "invalid base rejected");
    CHECK(!s100::parse_dual_fuel_spec_text(
              "[partition]\nid=P1\nbase=S-57\n[overlay]\nid=O1\nproduct=S-102\ntarget_partition=ORPHAN\n",
              &bad, &err),
          "orphan target_partition rejected");
    CHECK(!s100::load_dual_fuel_spec_file("/nonexistent/path/dual_fuel.ini", &bad, &err), "missing file rejected");
  }

  if (g_failures > 0) {
    std::cerr << "Total failures: " << g_failures << "\n";
    return 1;
  }
  std::cout << "s100_dual_fuel: ALL CHECKS PASSED\n";
  return 0;
}
