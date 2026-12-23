#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "s100/tidal_stream_panel.hpp"

namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void check(bool cond, const std::string& msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << "\n";
    ++g_failures;
  }
}

s100::Attribute mk_attr(const std::string& code,
                        const std::string& value,
                        std::uint16_t parent = 0,
                        std::uint16_t idx = 1) {
  s100::Attribute a;
  a.code = code;
  a.value = value;
  a.parent = parent;
  a.index = idx;
  return a;
}

}  // namespace

int main() {
  // 1) Feature / Dataset 1-based PAIX extraction:
  //    - featureName fallback when stationName absent
  //    - two tidalStreamPanelValues on one feature (High Water/Springs + Low Water/Neaps)
  //    - nested orientation->orientationValue AND flat orientationValue
  //    - sub-hourly unsorted timeRelativeToTide -> stable ascending sort
  //    - missing streamDepth on table 2 -> std::nullopt
  s100::Dataset ds;
  s100::Feature f;
  f.id = 42;
  f.feature_type = "TidalStreamPanelData";
  // 1-based indices:
  // 1: featureName (complex)
  f.attributes.push_back(mk_attr("featureName", "", 0, 1));
  // 2: name under featureName(1)
  f.attributes.push_back(mk_attr("name", "Plymouth Devonport", 1, 1));
  // 3: stationNumber
  f.attributes.push_back(mk_attr("stationNumber", "0014", 0, 1));
  // 4: tidalStreamPanelValues #1
  f.attributes.push_back(mk_attr("tidalStreamPanelValues", "", 0, 1));
  // 5: referenceTide = 1 (HighWater)
  f.attributes.push_back(mk_attr("referenceTide", "1", 4, 1));
  // 6: referenceTideType = 1 (Springs)
  f.attributes.push_back(mk_attr("referenceTideType", "1", 4, 1));
  // 7: streamDepth = 1.0
  f.attributes.push_back(mk_attr("streamDepth", "1.0", 4, 1));
  // 8: tidalStreamValue #1 (+1.5h, nested orientation)
  f.attributes.push_back(mk_attr("tidalStreamValue", "", 4, 1));
  f.attributes.push_back(mk_attr("timeRelativeToTide", "1.5", 8, 1));  // 9
  f.attributes.push_back(mk_attr("orientation", "", 8, 1));            // 10
  f.attributes.push_back(mk_attr("orientationValue", "120", 10, 1));   // 11
  f.attributes.push_back(mk_attr("orientationUncertainty", "5", 10, 1)); // 12
  f.attributes.push_back(mk_attr("speedMaximum", "1.1", 8, 1));        // 13
  // 14: tidalStreamValue #2 (-0.5h, flat orientationValue)
  f.attributes.push_back(mk_attr("tidalStreamValue", "", 4, 2));
  f.attributes.push_back(mk_attr("timeRelativeToTide", "-0.5", 14, 1)); // 15
  f.attributes.push_back(mk_attr("orientationValue", "317", 14, 1));    // 16
  f.attributes.push_back(mk_attr("speedMaximum", "0.4", 14, 1));        // 17
  // 18: tidalStreamValue #3 (0h, at high water)
  f.attributes.push_back(mk_attr("tidalStreamValue", "", 4, 3));
  f.attributes.push_back(mk_attr("timeRelativeToTide", "0", 18, 1));    // 19
  f.attributes.push_back(mk_attr("orientationValue", "113", 18, 1));    // 20
  f.attributes.push_back(mk_attr("speedMaximum", "0.1", 18, 1));        // 21
  // 22: tidalStreamPanelValues #2 (Low Water / Neaps, no streamDepth)
  f.attributes.push_back(mk_attr("tidalStreamPanelValues", "", 0, 2));
  f.attributes.push_back(mk_attr("referenceTide", "Low Water", 22, 1)); // 23
  f.attributes.push_back(mk_attr("referenceTideType", "Neaps", 22, 1)); // 24
  f.attributes.push_back(mk_attr("tidalStreamValue", "", 22, 1));       // 25
  f.attributes.push_back(mk_attr("timeRelativeToTide", "0", 25, 1));    // 26
  f.attributes.push_back(mk_attr("orientationValue", "270", 25, 1));    // 27
  f.attributes.push_back(mk_attr("speedMaximum", "0.6", 25, 1));        // 28

  ds.features.push_back(f);

  const auto col = s100::extract_tidal_stream_panels(ds);
  check(col.ok && col.diagnostics.empty(), "clean PAIX extraction has 0 diagnostics");
  check(col.tables.size() == 2, "two independent tables extracted from one feature");
  if (col.tables.size() == 2) {
    const auto& t1 = col.tables[0];
    check(t1.station_name == "Plymouth Devonport", "featureName fallback worked");
    check(t1.station_number == "0014", "stationNumber extracted");
    check(t1.reference_tide == s100::ReferenceTide::HighWater, "t1 HighWater");
    check(t1.reference_tide_type == s100::ReferenceTideType::Springs, "t1 Springs");
    check(t1.stream_depth_metres.has_value() && std::fabs(*t1.stream_depth_metres - 1.0) < 1e-6,
          "t1 streamDepth = 1.0");
    check(t1.entries.size() == 3, "t1 has 3 entries");
    if (t1.entries.size() == 3) {
      check(t1.entries[0].time_relative_to_tide == -0.5, "sorted entry 0 == -0.5");
      check(t1.entries[1].time_relative_to_tide == 0.0, "sorted entry 1 == 0.0");
      check(t1.entries[2].time_relative_to_tide == 1.5, "sorted entry 2 == 1.5");
      check(t1.entries[2].orientation_uncertainty_degrees.has_value() &&
                *t1.entries[2].orientation_uncertainty_degrees == 5.0,
            "nested orientationUncertainty extracted");
    }

    const auto& t2 = col.tables[1];
    check(t2.reference_tide == s100::ReferenceTide::LowWater, "t2 LowWater");
    check(t2.reference_tide_type == s100::ReferenceTideType::Neaps, "t2 Neaps");
    check(!t2.stream_depth_metres.has_value(), "t2 streamDepth absent -> nullopt");
  }

  // 2) Structured diagnostics on invalid values (zero crash).
  {
    s100::Feature bad;
    bad.id = 99;
    bad.feature_type = "TidalStreamPanelData";
    bad.attributes.push_back(mk_attr("tidalStreamPanelValues", "", 0, 1)); // 1
    bad.attributes.push_back(mk_attr("referenceTide", "99", 1, 1));        // 2 invalid enum
    bad.attributes.push_back(mk_attr("referenceTideType", "bad", 1, 1));   // 3 invalid enum
    bad.attributes.push_back(mk_attr("tidalStreamValue", "", 1, 1));       // 4 missing time
    bad.attributes.push_back(mk_attr("orientationValue", "100", 4, 1));    // 5
    bad.attributes.push_back(mk_attr("speedMaximum", "1.0", 4, 1));        // 6
    bad.attributes.push_back(mk_attr("tidalStreamValue", "", 1, 2));       // 7 invalid dir
    bad.attributes.push_back(mk_attr("timeRelativeToTide", "1", 7, 1));    // 8
    bad.attributes.push_back(mk_attr("orientationValue", "420", 7, 1));    // 9
    bad.attributes.push_back(mk_attr("speedMaximum", "1.0", 7, 1));        // 10
    bad.attributes.push_back(mk_attr("tidalStreamValue", "", 1, 3));       // 11 neg speed
    bad.attributes.push_back(mk_attr("timeRelativeToTide", "2", 11, 1));   // 12
    bad.attributes.push_back(mk_attr("orientationValue", "90", 11, 1));    // 13
    bad.attributes.push_back(mk_attr("speedMaximum", "-0.5", 11, 1));      // 14
    const auto bcol = s100::extract_tidal_stream_panels(bad);
    check(bcol.diagnostics.size() >= 5, "all 5 invalid cases produced diagnostics");
    check(bcol.tables.size() == 1 && bcol.tables[0].entries.empty(),
          "invalid rows skipped safely");
  }

  // 3) Offline INI parser (S-98 Table 6 Plymouth Devonport / 0014 + second table) & deterministic text.
  const std::string ini = R"(
# S-98 §15.4 Table 6 fixture
[table]
station_name = Plymouth Devonport
station_number = 0014
data_from = S-101
reference_tide = High Water
reference_tide_type = Springs
stream_depth = 1.0
entry = 0, 113, 0.1
entry = -6, 317, 1.1
entry = 6, 305, 0.9

[table]
station_name = Falmouth Bay
station_number = 0021
data_from = S-101
reference_tide = Low Water
reference_tide_type = Neaps
entry = -1, 085, 0.5
entry = 0, 092, 0.2
entry = 1, 260, 0.7
)";

  const auto parsed = s100::parse_tidal_stream_panel_text(ini);
  check(parsed.ok && parsed.tables.size() == 2, "parsed 2 independent tables from INI");
  const std::string txt1 = s100::format_tidal_stream_collection_text(parsed);
  const std::string txt2 = s100::format_tidal_stream_collection_text(parsed);
  check(txt1 == txt2, "format_tidal_stream_collection_text is deterministic");
  check(txt1.find("Tables: 2 | Stations: 2") != std::string::npos, "summary header present");
  check(txt1.find("=== Table 1/2 ===") != std::string::npos, "Table 1/2 separator present");
  check(txt1.find("=== Table 2/2 ===") != std::string::npos, "Table 2/2 separator present");
  check(txt1.find("Tidal Station: Plymouth Devonport") != std::string::npos, "Plymouth header");
  check(txt1.find("Tidal Station Identifier: 0014") != std::string::npos, "0014 id");
  check(txt1.find("high water") != std::string::npos, "high water phase label");
  check(txt1.find("low water") != std::string::npos, "low water phase label");
  check(txt1.find("Rates (knots, springs)") != std::string::npos, "springs column header");
  check(txt1.find("Rates (knots, neaps)") != std::string::npos, "neaps column header");

  // Station filter
  const std::string filtered = s100::format_tidal_stream_collection_text(parsed, "0014");
  check(filtered.find("Tables: 1 | Stations: 1") != std::string::npos, "station filter isolates 0014");
  check(filtered.find("Falmouth Bay") == std::string::npos, "station filter excludes Falmouth");

  // Missing file error
  const auto missing = s100::load_tidal_stream_panel_file(
      fs::temp_directory_path() / "does_not_exist_tidal_panel.ini");
  check(!missing.ok && !missing.diagnostics.empty(), "missing file sets ok=false with diagnostic");

  if (g_failures > 0) {
    std::cerr << "s100_tidal_stream_panel: " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "s100_tidal_stream_panel: ALL CHECKS PASSED\n";
  return 0;
}
