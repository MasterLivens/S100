#include "s100/pick_governance.hpp"

#include <cstdio>
#include <string>

namespace {

int g_failures = 0;

#define CHECK(cond, msg)                                                       \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::fprintf(stderr, "FAIL [line %d]: %s\n", __LINE__, msg);             \
      ++g_failures;                                                            \
    }                                                                          \
  } while (0)

} // namespace

int main() {
  // 1. Numeric formatting: strip trailing zeros, no padding, -0.0 -> 0, + optional unit
  {
    CHECK(s100::format_pick_number("10.000000") == "10", "10.000000 -> 10");
    CHECK(s100::format_pick_number("12.5000", "kn") == "12.5 kn", "12.5000 + kn -> 12.5 kn");
    CHECK(s100::format_pick_number("-0.0") == "0", "-0.0 -> 0");
    CHECK(s100::format_pick_number("-0.0000", "m") == "0 m", "-0.0000 m -> 0 m");
    CHECK(s100::format_pick_number("+0015.2500", "m") == "15.25 m", "+0015.2500 m -> 15.25 m");
  }

  // 2. Date formatting: all 12 uppercase months + leap year + invalid dates rejected
  {
    const char* inputs[12] = {
        "2026-01-05", "2024-02-29", "20260315", "2026-04-30",
        "2026-05-01", "2026-06-12", "2026-07-04", "2026-08-22",
        "2026-09-09", "2026-10-31", "2026-11-11", "2026-12-24"};
    const char* expected[12] = {
        "05-JAN-2026", "29-FEB-2024", "15-MAR-2026", "30-APR-2026",
        "01-MAY-2026", "12-JUN-2026", "04-JUL-2026", "22-AUG-2026",
        "09-SEP-2026", "31-OCT-2026", "11-NOV-2026", "24-DEC-2026"};
    for (int i = 0; i < 12; ++i) {
      const auto d = s100::format_pick_date(inputs[i]);
      CHECK(d.has_value() && *d == expected[i], expected[i]);
    }
    CHECK(!s100::format_pick_date("2026-02-29").has_value(), "non-leap Feb 29 rejected");
    CHECK(!s100::format_pick_date("2026-13-01").has_value(), "month 13 rejected");
    CHECK(!s100::format_pick_date("2026-04-31").has_value(), "Apr 31 rejected");
    CHECK(!s100::format_pick_date("24-DEC-2026").has_value(), "non-ISO input rejected");
  }

  // 3-8. Full scenario: language pack, listed value, Private stripping, no_symbol,
  // spatial accuracy, 4 association kinds, interop merge, top-down draw-order sort
  // (ignoring non-intersecting high-priority instruction), FC desc & hover-over toggles.
  {
    s100::PickGovernanceScenario sc;
    sc.config.show_fc_descriptions = true;
    sc.config.hover_over_enabled = true;

    // F1: Low valid priority (P1/15), PLUS a non-intersecting high-priority instruction (P9/99) that MUST NOT affect sort
    s100::PickFeatureSpec f1;
    f1.id = "F_DEPTH";
    f1.product = "S-101";
    f1.full_name = "Depth Area";
    f1.translated_name = "水深区";
    f1.instructions.push_back({"I_LOW", true, true, true, false, 1, 15});
    f1.instructions.push_back({"I_HIGH_NO_HIT", true, true, false, false, 9, 99});
    f1.attributes.push_back({"Depth Range Value 1", "最小水深", s100::PickAttributeKind::Numeric,
                             "10.000000", "", "m", s100::PickAttributeVisibility::Unspecified,
                             "Minimum depth in area"});
    f1.attributes.push_back({"Internal Hash", "", s100::PickAttributeKind::Text,
                             "secret", "", "", s100::PickAttributeVisibility::Private, ""});
    f1.spatial_attributes.push_back({"Horizontal Position Uncertainty", "",
                                     s100::PickAttributeKind::Numeric, "1.500", "", "m",
                                     s100::PickAttributeVisibility::Public, "Spatial accuracy"});
    sc.features.push_back(f1);

    // F2 + F3: Same interoperability_id -> MUST merge, taking max valid (P4/60)
    s100::PickFeatureSpec f2;
    f2.id = "F_LIGHT_S101";
    f2.product = "S-101";
    f2.full_name = "Light All Around";
    f2.interoperability_id = "IOP-LIGHT-01";
    f2.instructions.push_back({"I_L1", true, true, true, false, 3, 40});
    f2.attributes.push_back({"Colour", "", s100::PickAttributeKind::ListedValue,
                             "3", "Red", "", s100::PickAttributeVisibility::Public, "Light colour"});
    f2.associations.push_back({s100::PickAssociationKind::Information, "provides", "INFO_1", "Nautical Info"});
    f2.associations.push_back({s100::PickAssociationKind::Feature, "structure", "STR_1", "Tower"});
    sc.features.push_back(f2);

    s100::PickFeatureSpec f3;
    f3.id = "F_LIGHT_S124";
    f3.product = "S-124";
    f3.full_name = "Navigational Warning";
    f3.interoperability_id = "IOP-LIGHT-01";
    f3.instructions.push_back({"I_L2", true, true, true, false, 4, 60});
    f3.attributes.push_back({"Issue Date", "", s100::PickAttributeKind::Date,
                             "2026-12-24", "", "", s100::PickAttributeVisibility::Public, "Date issued"});
    f3.associations.push_back({s100::PickAssociationKind::Aggregation, "memberOf", "AGG_1", "Warning Group"});
    f3.associations.push_back({s100::PickAssociationKind::Composition, "partOf", "CMP_1", "System"});
    sc.features.push_back(f3);

    // F4: no_symbol with viewing group ON and intersecting -> KEPT
    s100::PickFeatureSpec f4;
    f4.id = "F_NOSYM_KEEP";
    f4.product = "S-101";
    f4.full_name = "Quality of Bathymetric Data";
    f4.instructions.push_back({"I_NS1", true, true, true, true, 2, 20});
    sc.features.push_back(f4);

    // F5: no_symbol with viewing group OFF -> EXCLUDED
    s100::PickFeatureSpec f5;
    f5.id = "F_NOSYM_DROP";
    f5.product = "S-101";
    f5.full_name = "Hidden Meta";
    f5.instructions.push_back({"I_NS2", true, false, true, true, 8, 80});
    sc.features.push_back(f5);

    const auto rep = s100::evaluate_pick_governance(sc);
    CHECK(rep.visible_feature_count == 4, "4 visible features");
    CHECK(rep.excluded_feature_count == 1, "1 excluded feature");
    CHECK(rep.merged_group_count == 1, "1 merged interop group");
    CHECK(rep.stripped_private_attribute_count == 1, "1 private attribute stripped");
    CHECK(rep.entries.size() == 3, "3 sorted report entries after merge");

    // Top entry MUST be merged F_LIGHT (P4/60), NOT F_DEPTH (whose P9/99 did not intersect!)
    CHECK(rep.entries[0].primary_id == "F_LIGHT_S101" && rep.entries[0].is_merged, "top entry is merged light");
    CHECK(rep.entries[0].effective_display_plane_order == 4 && rep.entries[0].effective_drawing_priority == 60,
          "merged entry took max valid priority P4/60");
    CHECK(rep.entries[0].attributes[0].formatted_value == "Red", "listed value shows Red not 3");
    CHECK(rep.entries[0].attributes[1].formatted_value == "24-DEC-2026", "date formatted DD-MMM-YYYY");
    CHECK(rep.entries[0].associations.size() == 4, "all 4 association kinds preserved");

    // Second entry: F_NOSYM_KEEP (P2/20)
    CHECK(rep.entries[1].primary_id == "F_NOSYM_KEEP" && rep.entries[1].has_no_symbol,
          "no_symbol kept when viewing group ON");

    // Third entry: F_DEPTH (P1/15)
    CHECK(rep.entries[2].primary_id == "F_DEPTH", "F_DEPTH sorted by valid P1/15, ignoring non-intersecting P9/99");
    CHECK(rep.entries[2].member_display_names[0] == "水深区", "translated feature name used");
    CHECK(rep.entries[2].attributes.size() == 1 &&
              rep.entries[2].attributes[0].display_name == "最小水深" &&
              rep.entries[2].attributes[0].formatted_value == "10 m" &&
              rep.entries[2].attributes[0].fc_description == "Minimum depth in area",
          "translated attr + 10 m + FC description");
    CHECK(rep.entries[2].spatial_attributes.size() == 1 &&
              rep.entries[2].spatial_attributes[0].formatted_value == "1.5 m",
          "spatial accuracy preserved");

    CHECK(rep.hover_over_active && !rep.hover_over_summary.empty(), "hover-over active when enabled");

    // Turn off hover_over_enabled & show_fc_descriptions
    sc.config.hover_over_enabled = false;
    sc.config.show_fc_descriptions = false;
    const auto rep_off = s100::evaluate_pick_governance(sc);
    CHECK(!rep_off.hover_over_active && rep_off.hover_over_summary.empty(), "hover-over empty when OFF");
    CHECK(rep_off.entries[2].attributes[0].fc_description.empty(), "FC description hidden when OFF");
  }

  // 9. INI parsing (valid + invalid) and deterministic formatting
  {
    const std::string ini =
        "[config]\n"
        "show_fc_descriptions = true\n"
        "hover_over_enabled = true\n"
        "\n"
        "[feature]\n"
        "id = F1\n"
        "product = S-101\n"
        "name = Depth Area\n"
        "translated_name = 水深区\n"
        "instruction = I1|true|true|true|false|2|30\n"
        "attr = Depth|最小水深|numeric|12.5000||m|public|Min depth\n"
        "attr = Secret||text|xyz|||private|\n"
        "spatial_attr = PosUnc||numeric|2.000||m|default|Pos unc\n"
        "assoc = information|provides|INF1|Pilot Note\n";

    s100::PickGovernanceScenario sc;
    std::string err;
    CHECK(s100::parse_pick_governance_spec_text(ini, &sc, &err), "valid INI parses");
    const auto rep = s100::evaluate_pick_governance(sc);
    const std::string t1 = s100::format_pick_governance_text(rep);
    const std::string t2 = s100::format_pick_governance_text(rep);
    CHECK(t1 == t2, "format_pick_governance_text deterministic");
    CHECK(t1.find("12.5 m") != std::string::npos, "text contains 12.5 m");
    CHECK(t1.find("Stripped Private Attributes: 1") != std::string::npos, "text contains stripped private count");

    s100::PickGovernanceScenario bad;
    CHECK(!s100::parse_pick_governance_spec_text("[config]\nhover_over_enabled=true\n", &bad, &err),
          "INI without [feature] rejected");
    CHECK(!s100::parse_pick_governance_spec_text("[bogus]\nx=1\n", &bad, &err),
          "unknown section rejected");
    CHECK(!s100::parse_pick_governance_spec_text(
              "[feature]\nid=F1\nproduct=S-101\nname=X\nattr=D||date|2026-02-29|||public|\n",
              &bad, &err),
          "invalid date in INI rejected");
  }

  if (g_failures > 0) {
    std::fprintf(stderr, "Total failures: %d\n", g_failures);
    return 1;
  }
  std::printf("s100_pick_governance: ALL CHECKS PASSED\n");
  return 0;
}
