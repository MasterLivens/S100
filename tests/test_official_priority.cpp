#include "s100/official_priority.hpp"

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

s100::SignedResourceSpec make_valid_res(const std::string& id,
                                        const std::string& prod,
                                        s100::SignedResourceKind kind,
                                        const std::string& st) {
  s100::SignedResourceSpec r;
  r.id = id;
  r.product = prod;
  r.kind = kind;
  r.signed_present = true;
  r.cert_c = "GB";
  r.cert_st = st;
  r.cert_o = "UKHO";
  r.cert_cn = "urn:mrn:iho:GB00:00540";
  r.dataset_producer_alpha = "GB00";
  r.dataset_producer_int = "540";
  r.catalog_producer_alpha = "gb00";
  r.catalog_producer_int = "0540";
  return r;
}

}  // namespace

int main() {
  // 1. IHO MRN parser
  {
    const auto p = s100::parse_iho_mrn("URN:MRN:IHO:GB00:00540");
    CHECK(p.valid && p.alpha_code == "GB00" && p.integer_code == "00540" && p.integer_value == 540,
          "valid IHO MRN parsed with numeric value");
    CHECK(!s100::parse_iho_mrn("urn:mrn:iho:GB00:abc").valid, "non-digit MRN int rejected");
    CHECK(!s100::parse_iho_mrn("urn:mrn:other:GB00:540").valid, "non-iho MRN prefix rejected");
    CHECK(!s100::parse_iho_mrn("urn:mrn:iho:GB00:540:extra").valid, "extra colon MRN rejected");
  }

  // 2. Complete ST role matrix & mandatory fields / unsigned / mismatch
  {
    CHECK(s100::evaluate_resource_trust(
              make_valid_res("R1", "S-101", s100::SignedResourceKind::Dataset, "DATA_PRODUCER"))
              .verdict == s100::OfficialTrustVerdict::Official,
          "DATA_PRODUCER Dataset -> Official");
    CHECK(s100::evaluate_resource_trust(
              make_valid_res("R2", "S-101", s100::SignedResourceKind::SupportResource, "DATA_AGGREGATOR"))
              .verdict == s100::OfficialTrustVerdict::Official,
          "DATA_AGGREGATOR Support -> Official");
    CHECK(s100::evaluate_resource_trust(
              make_valid_res("R3", "S-128", s100::SignedResourceKind::S128Dataset, "AGGREGATOR"))
              .verdict == s100::OfficialTrustVerdict::Official,
          "AGGREGATOR S-128 -> Official");
    CHECK(s100::evaluate_resource_trust(
              make_valid_res("R4", "S-101", s100::SignedResourceKind::Dataset, "AGGREGATOR"))
              .verdict == s100::OfficialTrustVerdict::NonOfficial,
          "AGGREGATOR non-S-128 -> NonOfficial");
    CHECK(s100::evaluate_resource_trust(
              make_valid_res("R5", "S-101", s100::SignedResourceKind::FeatureCatalogue, "SCHEME_ADMINISTRATOR"))
              .verdict == s100::OfficialTrustVerdict::Official,
          "SCHEME_ADMINISTRATOR FC -> Official");
    CHECK(s100::evaluate_resource_trust(
              make_valid_res("R6", "S-101", s100::SignedResourceKind::PortrayalCatalogue, "DATA_PRODUCER"))
              .verdict == s100::OfficialTrustVerdict::RejectedCatalogueAuthority,
          "DATA_PRODUCER PC -> RejectedCatalogueAuthority");

    auto other = make_valid_res("R7", "S-101", s100::SignedResourceKind::Dataset, "OTHER_DATA_PRODUCER");
    const auto a_other = s100::evaluate_resource_trust(other);
    CHECK(a_other.verdict == s100::OfficialTrustVerdict::NonOfficial &&
              a_other.reason == s100::NonOfficialReason::OtherDataProducer &&
              a_other.chcrid01_required && a_other.point_symbol == "CHCRID01" &&
              a_other.line_style == "CHCRID01" && a_other.provenance_tag == "NonOfficialChartData",
          "OTHER_DATA_PRODUCER -> NonOfficial + CHCRID01 + NonOfficialChartData");

    other.is_manual_update = true;
    const auto a_man = s100::evaluate_resource_trust(other);
    CHECK(a_man.provenance_tag == "ManualUpdate" && a_man.chcrid01_required,
          "ManualUpdate provenance distinguished from NonOfficialChartData");

    auto unsig = make_valid_res("R8", "S-101", s100::SignedResourceKind::Dataset, "DATA_PRODUCER");
    unsig.signed_present = false;
    CHECK(s100::evaluate_resource_trust(unsig).verdict == s100::OfficialTrustVerdict::RejectedUnsigned,
          "Unsigned -> RejectedUnsigned");

    auto bad_c = make_valid_res("R9", "S-101", s100::SignedResourceKind::Dataset, "DATA_PRODUCER");
    bad_c.cert_c = "GBR";
    CHECK(s100::evaluate_resource_trust(bad_c).reason == s100::NonOfficialReason::MissingMandatoryField,
          "3-letter C -> MissingMandatoryField");

    auto mism = make_valid_res("R10", "S-101", s100::SignedResourceKind::Dataset, "DATA_PRODUCER");
    mism.catalog_producer_int = "999";
    CHECK(s100::evaluate_resource_trust(mism).reason == s100::NonOfficialReason::ProducerCodeMismatch,
          "CATALOG.XML producer mismatch -> ProducerCodeMismatch");
  }

  // 3. Full scenario: 9-layer priority stack, inversions, radar overlay & override, remove_non_official, notes
  {
    const std::string ini = R"(
[config]
remove_non_official = false
radar_overlay = true
radar_priority_override = false

[resource]
id = DS_OFF
product = S-101
kind = dataset
signed = true
c = GB
st = DATA_PRODUCER
o = UKHO
cn = urn:mrn:iho:GB00:00540
dataset_producer_alpha = GB00
dataset_producer_int = 540

[resource]
id = DS_PRIV
product = S-101
kind = dataset
signed = true
c = US
st = OTHER_DATA_PRODUCER
o = PrivateCharts
cn = urn:mrn:iho:PR01:100

[resource]
id = PC_BAD
product = S-101
kind = pc
signed = true
c = GB
st = DATA_PRODUCER
o = UKHO
cn = urn:mrn:iho:GB00:540

[layer]
id = L_ALERTS
label = ECDIS Alerts
priority = 1
pc_plane_order = 5
requested_z = 50

[layer]
id = L_OFF_FEAT
label = Official S-101
priority = 2
pc_plane_order = 1
requested_z = 40

[layer]
id = L_RADAR
label = Radar/AIS
priority = 7
pc_plane_order = 0
requested_z = 20

[layer]
id = L_BELOW_NEG
label = S-102 Bathy Under Radar
priority = 5
pc_plane_order = -1
requested_z = 30

[layer]
id = L_MARINER_FILL
label = Mariner Area Fill
priority = 9
non_official = true
requested_z = 60

[note]
id = N_MAR
origin = mariner
text = Keep clear of shoal

[note]
id = N_MFG
origin = manufacturer
text = System advisory
)";

    s100::OfficialPriorityScenario sc;
    std::string err;
    CHECK(s100::parse_official_priority_spec_text(ini, &sc, &err), "parse valid official-priority ini");
    const auto rep = s100::evaluate_official_priority(sc);

    CHECK(rep.official_count == 1 && rep.non_official_count == 1 && rep.rejected_count == 1,
          "trust counts 1/1/1");
    // Canonical stack bottom->top: P9, P7, P5, P2, P1
    CHECK(rep.canonical_draw_stack.size() == 5, "5 layers in canonical stack");
    CHECK(rep.canonical_draw_stack[0].spec.id == "L_MARINER_FILL" &&
              rep.canonical_draw_stack[0].radar_placement == s100::RadarPlacement::BelowRadar,
          "bottom is P9 BelowRadar");
    CHECK(rep.canonical_draw_stack[1].spec.id == "L_RADAR" &&
              rep.canonical_draw_stack[1].radar_placement == s100::RadarPlacement::RadarPlane,
          "P7 is RadarPlane");
    CHECK(rep.canonical_draw_stack[2].spec.id == "L_BELOW_NEG" &&
              rep.canonical_draw_stack[2].radar_placement == s100::RadarPlacement::BelowRadar,
          "pc_plane_order < 0 is BelowRadar");
    CHECK(rep.canonical_draw_stack[3].spec.id == "L_OFF_FEAT" &&
              rep.canonical_draw_stack[3].radar_placement == s100::RadarPlacement::AboveRadar,
          "pc_plane_order > 0 is AboveRadar");
    CHECK(rep.canonical_draw_stack[4].spec.id == "L_ALERTS" &&
              rep.canonical_draw_stack[4].radar_placement == s100::RadarPlacement::AboveRadar,
          "top is P1 AboveRadar");

    // Priority inversions: L_MARINER_FILL (P9, z=60) obscures all 4 higher-priority layers!
    CHECK(rep.inversions.size() == 4, "4 priority inversions detected for P9 z=60");

    // Notes: Mariner=Orange, Manufacturer=Yellow
    CHECK(rep.note_assessments.size() == 2 &&
              rep.note_assessments[0].color_name == "Orange" &&
              rep.note_assessments[1].color_name == "Yellow",
          "Mariner=Orange, Manufacturer=Yellow");

    // Deterministic text
    const std::string text = s100::format_official_priority_text(rep);
    CHECK(text.find("Official: 1 | NonOfficial: 1 | Rejected: 1") != std::string::npos, "text counts");
    CHECK(text.find("CHCRID01") != std::string::npos, "text has CHCRID01");
    CHECK(text.find("BELOW_RADAR") != std::string::npos && text.find("ABOVE_RADAR") != std::string::npos,
          "text has radar placements");

    // Test radar_priority_override: only P1 stays AboveRadar, P7 RadarPlane, rest BelowRadarElevated
    sc.config.radar_priority_override = true;
    const auto rep_ov = s100::evaluate_official_priority(sc);
    CHECK(rep_ov.canonical_draw_stack[4].radar_placement == s100::RadarPlacement::AboveRadar &&
              rep_ov.canonical_draw_stack[3].radar_placement == s100::RadarPlacement::BelowRadarElevated &&
              rep_ov.canonical_draw_stack[1].radar_placement == s100::RadarPlacement::RadarPlane,
          "radar_priority_override keeps only P1 AboveRadar");

    // Test remove_non_official: removes DS_PRIV and L_MARINER_FILL, clears all 4 inversions
    sc.config.remove_non_official = true;
    const auto rep_rm = s100::evaluate_official_priority(sc);
    CHECK(rep_rm.removed_non_official_resource_count == 1 &&
              rep_rm.removed_non_official_layer_ids.size() == 1 &&
              rep_rm.canonical_draw_stack.size() == 4 &&
              rep_rm.inversions.empty(),
          "remove_non_official filters non-official resource & layer cleanly");
  }

  // Invalid INI cases
  {
    s100::OfficialPriorityScenario bad;
    std::string err;
    CHECK(!s100::parse_official_priority_spec_text("", &bad, &err), "empty ini rejected");
    CHECK(!s100::parse_official_priority_spec_text("[unknown]\nk=v\n", &bad, &err), "unknown section rejected");
    CHECK(!s100::parse_official_priority_spec_text("[layer]\nid=L1\npriority=10\n", &bad, &err),
          "priority 10 rejected");
    CHECK(!s100::load_official_priority_spec_file("/nonexistent/op.ini", &bad, &err), "missing file rejected");
  }

  if (g_failures > 0) {
    std::cerr << "Total failures: " << g_failures << "\n";
    return 1;
  }
  std::cout << "s100_official_priority: ALL CHECKS PASSED\n";
  return 0;
}
