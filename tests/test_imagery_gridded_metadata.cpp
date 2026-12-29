#include "s100/imagery_gridded_metadata.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#define CHECK(cond)                                                               \
  do {                                                                            \
    if (!(cond)) {                                                                \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__,     \
                   #cond);                                                        \
      std::exit(1);                                                               \
    }                                                                             \
  } while (0)

namespace {

bool has_diag(const s100::ImageryGriddedMetadataReport& r, const std::string& code) {
  for (const auto& d : r.diagnostics) {
    if (d.code == code) return true;
  }
  return false;
}

} // namespace

int main() {
  // 1) Table 4b-1 14-prefix registry
  {
    const auto& reg = s100::part4b_package_registry();
    CHECK(reg.size() == 14);
    const std::vector<std::string> expected = {
        "MD", "MI", "DQ", "QE", "CI", "LI", "LE",
        "EX", "GM", "MX", "PT", "RS", "SC", "SV"};
    for (const auto& p : expected) {
      s100::ImPackageDescriptor desc;
      CHECK(s100::lookup_part4b_package(p, &desc));
      CHECK(desc.prefix == p);
      CHECK(!desc.standard.empty());
    }
    CHECK(!s100::lookup_part4b_package("ZZ", nullptr));
  }

  // 2) Valid full S-102 INI + deterministic text report
  {
    const std::string ini = R"INI(
[metadata]
file_identifier = 102AA00DS0001.H5
dataset_title = Singapore Strait High-Res Bathymetry
product_specification = S-102
metadata_standard_name = ISO 19115-2
date_stamp = 2026-12-29
reference_system = EPSG:4326
used_packages = MD, MI, QE, LE, SC

[georectified]
check_point_availability = true
cell_geometry = area
transformation_dimension_availability = true

[gcp.GCP_01]
grid_x = 0.0
grid_y = 0.0
geo_lon = 103.60
geo_lat = 1.15
accuracy_m = 0.25

[gcp.GCP_02]
grid_x = 1024.0
grid_y = 1024.0
geo_lon = 104.05
geo_lat = 1.35
accuracy_m = 0.30

[content]
kind = coverage
attribute_description = Bathymetric depth and uncertainty grid
content_type = physicalMeasurement
cloud_cover_percentage = 0.0

[band.DEPTH]
units = m
min_value = -5.0
max_value = 120.0
bits_per_value = 32
transfer_function = linear

[band.UNCERT]
units = m
min_value = 0.0
max_value = 5.0
bits_per_value = 32
transfer_function = linear

[range_element.QUALITY]
definition = Bathymetry quality flag
range_elements = catzocA1, catzocA2

[coverage_result.CR_1]
spatial_representation_type = grid
result_format = HDF5
result_file = 102AA00DS0001.H5

[usability.U_NAV]
target_application = ECDIS Under-Keel Clearance
suitability = suitable
summary = Survey meets S-44 Special Order

[process_step.PS_1]
description = Multibeam CUBE gridding
date_time = 2026-12-28T10:00:00Z
processing_id = PROC_CUBE_1
software_reference = Caris HIPS 11.4
algorithm_id = ALG_CUBE
source_id = SRC_MBES_01
source_processed_level = L1B
source_resolution_m = 0.5

[platform.RV_SGP1]
description = Hydrographic Survey Vessel 1

[instrument.MBES_EM2040]
instrument_type = Multibeam Echosounder
mounted_on_platform_id = RV_SGP1

[operation.OP_2026]
description = Strait Survey 2026
status = completed

[objective.OBJ_1]
objective_type = survey
function = bathymetry

[requirement.REQ_1]
priority = critical

[plan.PLAN_1]
plan_type = swath
status = completed

[event.EV_START]
trigger = preProgrammed
context = acquisition
sequence = start
time_iso = 2026-12-20T00:00:00Z

[platform_pass.PASS_01]
related_event_id = EV_START
)INI";

    s100::ImageryGriddedMetadataSpec spec;
    std::string err;
    CHECK(s100::parse_imagery_gridded_metadata_ini(ini, &spec, &err));
    const auto r = s100::evaluate_imagery_gridded_metadata(spec);
    CHECK(r.verdict == s100::ImVerdict::Valid);
    CHECK(r.resolved_packages.size() == 5);
    CHECK(r.gcp_count == 2);
    CHECK(r.band_count == 2);
    CHECK(r.range_element_count == 1);
    CHECK(r.process_step_count == 1);
    CHECK(r.platform_count == 1);
    CHECK(r.instrument_count == 1);
    CHECK(r.event_count == 1);
    CHECK(r.pass_count == 1);
    CHECK(r.invalid_issue_count == 0);
    CHECK(r.warning_issue_count == 0);

    const std::string t1 = s100::format_imagery_gridded_metadata_text(r);
    const std::string t2 = s100::format_imagery_gridded_metadata_text(r);
    CHECK(t1 == t2);
    CHECK(t1.find("Verdict: VALID") != std::string::npos);
    CHECK(t1.find("ProductSpecification: S-102") != std::string::npos);
  }

  // 3) MI_Georeferenceable valid & MissingGeolocationInfo + Warnings (MissingSpatialRepresentation, UnsuitableForApplication)
  {
    s100::ImageryGriddedMetadataSpec s_warn;
    s_warn.file_identifier = "111WARN.H5";
    s_warn.dataset_title = "Surface Currents";
    s_warn.product_specification = "S-111";
    s_warn.date_stamp = "2026-12-29";
    s_warn.used_packages = {"MI", "QE"};
    s100::ImUsability u;
    u.usability_id = "U1";
    u.target_application = "Berthing";
    u.suitability = s100::ImSuitability::Unsuitable;
    s_warn.usabilities.push_back(u);

    const auto r_warn = s100::evaluate_imagery_gridded_metadata(s_warn);
    CHECK(r_warn.verdict == s100::ImVerdict::Warning);
    CHECK(r_warn.invalid_issue_count == 0);
    CHECK(r_warn.warning_issue_count == 2);
    CHECK(has_diag(r_warn, "MissingSpatialRepresentation"));
    CHECK(has_diag(r_warn, "UnsuitableForApplication"));

    s100::ImageryGriddedMetadataSpec s_georef = s_warn;
    s_georef.usabilities.clear();
    s_georef.georeferenceable.present = true;
    s_georef.georeferenceable.control_point_availability = true;
    s_georef.georeferenceable.geolocation_info_id = "GEO_1";
    CHECK(s100::evaluate_imagery_gridded_metadata(s_georef).verdict == s100::ImVerdict::Valid);

    s_georef.georeferenceable.geolocation_info_id.clear();
    const auto r_miss_geo = s100::evaluate_imagery_gridded_metadata(s_georef);
    CHECK(r_miss_geo.verdict == s100::ImVerdict::Invalid);
    CHECK(has_diag(r_miss_geo, "MissingGeolocationInfo"));
  }

  // 4) All Invalid diagnostics
  {
    s100::ImageryGriddedMetadataSpec bad;
    bad.file_identifier = "";
    bad.dataset_title = "";
    bad.product_specification = "";
    bad.date_stamp = "2026-13-40";
    bad.used_packages = {"MI", "XX"};

    bad.georectified.present = true;
    bad.georectified.check_point_availability = true;
    // First check MissingCheckPoints with empty gcps
    const auto r_mcp = s100::evaluate_imagery_gridded_metadata(bad);
    CHECK(has_diag(r_mcp, "MissingHeaderField"));
    CHECK(has_diag(r_mcp, "InvalidDateStamp"));
    CHECK(has_diag(r_mcp, "UnknownPackagePrefix"));
    CHECK(has_diag(r_mcp, "MissingCheckPoints"));

    // Now add invalid GCP + duplicate GCP + invalid bands + cloud cover + range element + acquisition refs
    s100::ImGcp g1{"G1", 0, 0, 200.0, 95.0, true, -1.0};
    s100::ImGcp g2{"G1", 1, 1, 100.0, 1.0, false, 0.0};
    bad.georectified.gcps = {g1, g2};

    bad.content.present = true;
    bad.content.attribute_description = "Test";
    bad.content.has_cloud_cover = true;
    bad.content.cloud_cover_percentage = 120.0;
    s100::ImBand b1;
    b1.band_id = "B1";
    b1.bits_per_value = 0;
    b1.has_min_value = true;
    b1.min_value = 10.0;
    b1.has_max_value = true;
    b1.max_value = 5.0;
    bad.content.bands = {b1, b1};

    s100::ImRangeElementDescription re;
    re.name = "";
    re.definition = "";
    bad.content.range_elements.push_back(re);

    bad.acquisition.platforms.push_back({"P1", "Ship"});
    bad.acquisition.platforms.push_back({"P1", "Dup"});
    bad.acquisition.instruments.push_back({"I1", "Sonar", "P_MISSING"});
    bad.acquisition.events.push_back({"E1", "manual", "pass", "start", ""});
    bad.acquisition.passes.push_back({"PP1", "E_MISSING"});

    const auto r_bad = s100::evaluate_imagery_gridded_metadata(bad);
    CHECK(r_bad.verdict == s100::ImVerdict::Invalid);
    CHECK(has_diag(r_bad, "InvalidGcpCoordinate"));
    CHECK(has_diag(r_bad, "InvalidBandBits"));
    CHECK(has_diag(r_bad, "InvalidBandRange"));
    CHECK(has_diag(r_bad, "InvalidCloudCover"));
    CHECK(has_diag(r_bad, "InvalidRangeElement"));
    CHECK(has_diag(r_bad, "DuplicateIdentifier"));
    CHECK(has_diag(r_bad, "UnresolvedPlatformRef"));
    CHECK(has_diag(r_bad, "UnresolvedEventRef"));
  }

  // 5) Invalid INI syntax & missing file
  {
    s100::ImageryGriddedMetadataSpec spec;
    std::string err;
    CHECK(!s100::parse_imagery_gridded_metadata_ini("[unknown_section]\na=1\n", &spec, &err));
    CHECK(!err.empty());
    err.clear();
    CHECK(!s100::parse_imagery_gridded_metadata_ini("[georectified]\ncell_geometry=hex\n", &spec, &err));
    CHECK(!err.empty());
    err.clear();
    CHECK(!s100::parse_imagery_gridded_metadata_ini("[band.B1]\nbits_per_value=notanint\n", &spec, &err));
    CHECK(!err.empty());
    err.clear();
    CHECK(!s100::load_imagery_gridded_metadata_file("/nonexistent/part4b.ini", &spec, &err));
    CHECK(!err.empty());
  }

  std::printf("s100_imagery_gridded_metadata: ALL CHECKS PASSED\n");
  return 0;
}
