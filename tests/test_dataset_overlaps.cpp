#include "s100/dataset_overlaps.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check(bool cond, const char* msg, int line) {
  if (!cond) {
    std::cerr << "FAIL [line " << line << "]: " << msg << "\n";
    ++g_failures;
  }
}

#define CHECK(cond, msg) check((cond), (msg), __LINE__)

s100::Bounds make_bounds(double w, double s, double e, double n) {
  s100::Bounds b;
  b.west = w;
  b.south = s;
  b.east = e;
  b.north = n;
  b.valid = true;
  return b;
}

}  // namespace

int main() {
  // 1. Metric overlap computation & ENC <= 5.0 m buffer tolerance
  {
    // At equator (lat ~0), 0.00003 deg ~= 3.34 m (<= 5.0 m)
    s100::OverlapDatasetEntry e1;
    e1.dataset_id = "101GB00BUF_A";
    e1.product = "S-101";
    e1.producer_code = "GB";
    e1.optimum_display_scale = 22000;
    e1.bounds = make_bounds(1.00000, 0.00000, 1.01000, 0.01000);

    s100::OverlapDatasetEntry e2 = e1;
    e2.dataset_id = "101GB00BUF_B";
    e2.bounds = make_bounds(1.00997, 0.00000, 1.02000, 0.01000);  // 0.00003 deg ~= 3.34 m

    const auto rep = s100::analyze_dataset_overlaps({e1, e2});
    CHECK(rep.overlaps.size() == 1, "ENC buffer pair produces 1 assessment");
    if (!rep.overlaps.empty()) {
      CHECK(rep.overlaps[0].penetration_depth_m > 3.0 && rep.overlaps[0].penetration_depth_m <= 5.0,
            "ENC buffer overlap depth ~3.34 m <= 5.0 m");
      CHECK(rep.overlaps[0].status == s100::OverlapStatus::BufferAllowed,
            "ENC <= 5.0 m classified as BufferAllowed");
      CHECK(rep.overlaps[0].indication_kind == s100::OverlapIndicationKind::None,
            "ENC <= 5.0 m has no indication");
      CHECK(rep.overlaps[0].indication_text.empty(), "ENC <= 5.0 m indication text empty");
    }
    CHECK(rep.permanent_indications.empty(), "ENC <= 5.0 m yields zero permanent indications");
    CHECK(rep.on_demand_indications.empty(), "ENC <= 5.0 m yields zero on-demand indications");
  }

  // 2. ENC > 5.0 m permanent "overlap" + deterministic single-dataset selection
  {
    // Larger scale wins (12000 beats 22000 in same band or overlapping bands via min_scale)
    s100::OverlapDatasetEntry a;
    a.dataset_id = "101GB00OVL_A";
    a.product = "s-101";  // verify case normalization
    a.producer_code = "GB";
    a.minimum_display_scale = 45000;
    a.optimum_display_scale = 22000;
    a.edition = 3;
    a.update_number = 5;
    a.bounds = make_bounds(1.0000, 50.0000, 1.0100, 50.0100);

    s100::OverlapDatasetEntry b = a;
    b.dataset_id = "101GB00OVL_B";
    b.optimum_display_scale = 12000;  // larger scale -> wins even with lower edition
    b.edition = 1;
    b.update_number = 0;
    b.bounds = make_bounds(1.0080, 50.0000, 1.0180, 50.0100);  // ~143 m at 50N

    const auto rep = s100::analyze_dataset_overlaps({a, b});
    CHECK(rep.overlaps.size() == 1, "ENC > 5m produces 1 assessment");
    if (!rep.overlaps.empty()) {
      CHECK(rep.overlaps[0].penetration_depth_m > 100.0, "ENC > 5m depth > 100 m");
      CHECK(rep.overlaps[0].status == s100::OverlapStatus::PermanentOverlap,
            "ENC > 5m classified as PermanentOverlap");
      CHECK(rep.overlaps[0].indication_kind == s100::OverlapIndicationKind::Permanent,
            "ENC > 5m indication kind Permanent");
      CHECK(rep.overlaps[0].indication_text == "overlap", "ENC > 5m indication text is 'overlap'");
      CHECK(rep.overlaps[0].selected_dataset_id == "101GB00OVL_B",
            "Larger scale dataset wins selection");
      CHECK(rep.overlaps[0].suppressed_dataset_id == "101GB00OVL_A",
            "Smaller scale dataset is suppressed");
    }
    CHECK(rep.permanent_indications.size() == 1 && rep.permanent_indications[0] == "overlap",
          "Permanent indications contains 'overlap'");

    // Tie-break: same scale -> higher edition wins; same edition -> higher update; same update -> smaller id
    s100::OverlapDatasetEntry c = a;
    c.dataset_id = "101GB00TIE_Z";
    c.edition = 4;
    c.update_number = 1;
    s100::OverlapDatasetEntry d = a;
    d.dataset_id = "101GB00TIE_A";
    d.edition = 3;
    d.update_number = 9;
    const auto rep_ed = s100::analyze_dataset_overlaps({c, d});
    CHECK(rep_ed.overlaps.size() == 1 && rep_ed.overlaps[0].selected_dataset_id == "101GB00TIE_Z",
          "Higher edition wins over higher update");

    d.edition = 4;
    const auto rep_upd = s100::analyze_dataset_overlaps({c, d});
    CHECK(rep_upd.overlaps.size() == 1 && rep_upd.overlaps[0].selected_dataset_id == "101GB00TIE_A",
          "Higher update wins when scale and edition equal");

    d.update_number = 1;
    const auto rep_id = s100::analyze_dataset_overlaps({c, d});
    CHECK(rep_id.overlaps.size() == 1 && rep_id.overlaps[0].selected_dataset_id == "101GB00TIE_A",
          "Lexicographically smaller dataset_id wins final tie-break");
  }

  // 3. Non-ENC (S-111, S-124, non-WLA S-102) same-scale overlap -> OnDemandOverlap
  {
    s100::OverlapDatasetEntry s111_a;
    s111_a.dataset_id = "111US0001";
    s111_a.product = "S-111";
    s111_a.optimum_display_scale = 45000;
    s111_a.bounds = make_bounds(2.00, 51.00, 2.02, 51.02);

    s100::OverlapDatasetEntry s111_b = s111_a;
    s111_b.dataset_id = "111US0002";
    s111_b.bounds = make_bounds(2.01, 51.00, 2.03, 51.02);

    s100::OverlapDatasetEntry s124_a = s111_a;
    s124_a.dataset_id = "124GB0001";
    s124_a.product = "S-124";
    s100::OverlapDatasetEntry s124_b = s111_b;
    s124_b.dataset_id = "124GB0002";
    s124_b.product = "S-124";

    const auto rep = s100::analyze_dataset_overlaps({s111_a, s111_b, s124_a, s124_b});
    CHECK(rep.overlaps.size() == 2, "S-111 and S-124 pairs each assessed");
    CHECK(rep.permanent_indications.empty(), "Non-ENC non-WLA produces no permanent indication");
    CHECK(rep.on_demand_indications.size() == 2, "2 on-demand indications produced");
    if (rep.on_demand_indications.size() == 2) {
      CHECK(rep.on_demand_indications[0] == "Overlap in S-111 data",
            "On-demand S-111 indication exact text");
      CHECK(rep.on_demand_indications[1] == "Overlap in S-124 data",
            "On-demand S-124 indication exact text");
    }
    CHECK(rep.suppressed_cross_product_overlaps == 4,
          "4 cross-product pairs (S-111 x S-124) counted as suppressed cross-product overlaps");
  }

  // 4. S-102 and S-104 WLA exception -> PermanentOverlap + single winner
  {
    s100::OverlapDatasetEntry b1;
    b1.dataset_id = "102GB00WLA_1";
    b1.product = "S-102";
    b1.optimum_display_scale = 22000;
    b1.edition = 1;
    b1.used_for_wla = true;
    b1.bounds = make_bounds(3.00, 52.00, 3.02, 52.02);

    s100::OverlapDatasetEntry b2 = b1;
    b2.dataset_id = "102GB00WLA_2";
    b2.edition = 2;
    b2.bounds = make_bounds(3.01, 52.00, 3.03, 52.02);

    s100::OverlapDatasetEntry wl1 = b1;
    wl1.dataset_id = "104GB00WLA_1";
    wl1.product = "S-104";
    wl1.edition = 3;
    s100::OverlapDatasetEntry wl2 = b2;
    wl2.dataset_id = "104GB00WLA_2";
    wl2.product = "S-104";
    wl2.edition = 1;

    const auto rep = s100::analyze_dataset_overlaps({b1, b2, wl1, wl2});
    CHECK(rep.overlaps.size() == 2, "WLA S-102 and S-104 pairs assessed");
    for (const auto& p : rep.overlaps) {
      CHECK(p.wla_exception, "WLA exception flag set");
      CHECK(p.status == s100::OverlapStatus::PermanentOverlap, "WLA pair promoted to PermanentOverlap");
      CHECK(p.indication_text == "overlap", "WLA pair permanent indication is 'overlap'");
      CHECK(!p.selected_dataset_id.empty() && !p.suppressed_dataset_id.empty(),
            "WLA pair has single winner and suppressed dataset");
    }
    CHECK(rep.permanent_indications.size() == 1 && rep.permanent_indications[0] == "overlap",
          "Deduplicated permanent indication is 'overlap'");
    CHECK(rep.on_demand_indications.empty(), "WLA pairs do not emit on-demand indications");
  }

  // 5. Suppressions: Non-ENC gap, Cross-product overlap, Cross-scale overlap -> ZERO indications
  {
    s100::OverlapDatasetEntry gap_a;
    gap_a.dataset_id = "111FR00GAP_A";
    gap_a.product = "S-111";
    gap_a.producer_code = "FR";
    gap_a.optimum_display_scale = 45000;
    gap_a.bounds = make_bounds(10.00, 40.00, 10.01, 40.01);

    s100::OverlapDatasetEntry gap_b = gap_a;
    gap_b.dataset_id = "111FR00GAP_B";
    gap_b.bounds = make_bounds(10.05, 40.00, 10.06, 40.01);  // disjoint -> non-ENC gap

    s100::OverlapDatasetEntry xprod;
    xprod.dataset_id = "101GB00XPROD";
    xprod.product = "S-101";
    xprod.producer_code = "GB";
    xprod.minimum_display_scale = 90000;
    xprod.optimum_display_scale = 45000;
    xprod.bounds = make_bounds(10.00, 40.00, 10.01, 40.01);  // overlaps gap_a across products

    s100::OverlapDatasetEntry xscale = xprod;
    xscale.dataset_id = "101GB00XSCALE";
    xscale.minimum_display_scale = 3000000;
    xscale.optimum_display_scale = 1500000;  // different Annex E scale band

    const auto rep = s100::analyze_dataset_overlaps({gap_a, gap_b, xprod, xscale});
    CHECK(rep.overlaps.empty(), "Suppressed scenarios produce 0 evaluated overlaps");
    CHECK(rep.permanent_indications.empty() && rep.on_demand_indications.empty(),
          "Suppressed scenarios produce 0 indications");
    CHECK(rep.suppressed_non_enc_gaps == 1, "suppressed_non_enc_gaps == 1");
    CHECK(rep.suppressed_cross_product_overlaps == 2, "suppressed_cross_product_overlaps == 2");
    CHECK(rep.suppressed_cross_scale_overlaps == 1, "suppressed_cross_scale_overlaps == 1");
  }

  // 6. Spec parser valid/invalid error paths & deterministic text formatting
  {
    const std::string valid_spec = R"(
# S-98 §20.3 multi-product test scenario
[dataset]
id = 101GB001
product = S-101
producer = GB
opt_scale = 22000
edition = 2
update = 1
bounds = 1.000, 50.000, 1.010, 50.010

[dataset]
id = 101GB002
product = S-101
producer = GB
opt_scale = 22000
edition = 1
update = 0
bounds = 1.008, 50.000, 1.018, 50.010
)";
    std::vector<s100::OverlapDatasetEntry> parsed;
    std::string err;
    CHECK(s100::parse_overlap_spec_text(valid_spec, &parsed, &err), "valid INI parses cleanly");
    CHECK(parsed.size() == 2, "2 datasets parsed");

    const auto rep = s100::analyze_dataset_overlaps(parsed);
    const std::string txt = s100::format_dataset_overlaps_text(rep);
    CHECK(txt.find("Datasets: 2") != std::string::npos, "text contains Datasets: 2");
    CHECK(txt.find("overlap") != std::string::npos, "text contains 'overlap'");
    CHECK(txt.find("selected=101GB001") != std::string::npos, "text contains selected winner");
    CHECK(txt.find("Non-Indication Suppressions") != std::string::npos,
          "text contains Non-Indication Suppressions section");

    // File load round-trip
    const auto tmp = std::filesystem::temp_directory_path() / "s100_test_overlaps_valid.ini";
    {
      std::ofstream ofs(tmp);
      ofs << valid_spec;
    }
    std::vector<s100::OverlapDatasetEntry> from_file;
    CHECK(s100::load_overlap_spec_file(tmp, &from_file, &err) && from_file.size() == 2,
          "load_overlap_spec_file succeeds");
    std::error_code ec;
    std::filesystem::remove(tmp, ec);

    // Invalid cases
    std::vector<s100::OverlapDatasetEntry> bad;
    CHECK(!s100::load_overlap_spec_file("/nonexistent/path/overlaps.ini", &bad, &err) && !err.empty(),
          "missing file fails with error");
    CHECK(!s100::parse_overlap_spec_text("", &bad, &err) && !err.empty(),
          "empty spec fails");
    CHECK(!s100::parse_overlap_spec_text("[dataset]\nid = A\nproduct = S-101\nopt_scale = 22000\nbounds = 2,1,1,2\n",
                                         &bad, &err) && !err.empty(),
          "inverted bounds fails");
    CHECK(!s100::parse_overlap_spec_text("[dataset]\nid = A\nproduct = S-101\nopt_scale = 0\nbounds = 1,1,2,2\n",
                                         &bad, &err) && !err.empty(),
          "zero opt_scale fails");
    CHECK(!s100::parse_overlap_spec_text("[unknown]\nid = A\n", &bad, &err) && !err.empty(),
          "unknown section fails");
  }

  if (g_failures == 0) {
    std::cout << "s100_dataset_overlaps: ALL CHECKS PASSED\n";
    return 0;
  }
  std::cerr << "s100_dataset_overlaps: " << g_failures << " FAILED\n";
  return 1;
}
