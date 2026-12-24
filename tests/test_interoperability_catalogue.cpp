#include "s100/interoperability_catalogue.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::cerr << "CHECK failed at " << __FILE__ << ":" << __LINE__ << ": " \
                << #cond << "\n";                                            \
      std::exit(1);                                                          \
    }                                                                        \
  } while (0)

namespace {

s100::InteroperabilitySpec make_rich_spec() {
  s100::InteroperabilitySpec sp;
  sp.catalogue_id = "IHO-IC-2026";
  sp.catalogue_edition = "1.0.0";
  sp.requested_level = 3;
  sp.radar_overlay_on = true;
  sp.loaded_products = {"S-101", "S-102", "S-124"};
  sp.declared_products = {"S-101", "S-102", "S-124"};

  sp.display_planes = {
      {"PL_BASE", "Base Bathy", -2, "Below radar"},
      {"PL_NAV", "Nav Overlay", 2, "Above radar"},
      {"PL_HYB", "Hybrid Safety", 3, "Top above radar"},
  };
  sp.plane_rules = {
      {"PR_S102", "S-102", "BathymetryCoverage", "PL_BASE", 10},
      {"PR_S124", "S-124", "NavigationalWarning", "PL_NAV", 20},
  };
  sp.class_suppression_rules = {
      {"CS_DEPTH", 2, "S-102", "BathymetryCoverage", "S-101", "DepthArea", "S-102 replaces S-101 DepthArea"},
  };
  sp.instance_suppression_rules = {
      {"IS_RESTR", 2, "S-124", "NavigationalWarning", "S-101", "RestrictedArea",
       s100::IcSpatialPrimitive::Surface, "categoryOfRestrictedArea", {"4", "7"}, "NavWarn supersedes restricted area"},
  };
  sp.hybrid_rules = {
      {"HYB_UKC", 3, {"S-101", "S-102"}, {"Sounding", "BathymetryCoverage"},
       "HybridDepthContour", "FC_HYB_1.0", "PC_HYB_1.0", "PL_HYB", 5, true,
       {{"confidence", "high"}, {"source", "S-101+S-102"}}},
  };
  sp.combinations = {
      {"PDC_L1", "Basic Interleave", "", "", 1, {"S-101", "S-102", "S-124"},
       {"PR_S102", "PR_S124"}, {}, {}, {}},
      {"PDC_L3", "Full L3 Combo", "", "", 3, {"S-101", "S-102", "S-124"},
       {"PR_S102", "PR_S124"}, {"CS_DEPTH"}, {"IS_RESTR"}, {"HYB_UKC"}},
  };
  sp.input_features = {
      {"F_DEPTH", "S-101", "DepthArea", s100::IcSpatialPrimitive::Surface, "PL_ORIG", -1, 10, {}},
      {"F_RESTR_MATCH", "S-101", "RestrictedArea", s100::IcSpatialPrimitive::Surface, "PL_ORIG", -1, 15,
       {{"categoryOfRestrictedArea", "4"}}},
      {"F_RESTR_KEEP", "S-101", "RestrictedArea", s100::IcSpatialPrimitive::Surface, "PL_ORIG", -1, 16,
       {{"categoryOfRestrictedArea", "9"}}},
      {"F_SOUND", "S-101", "Sounding", s100::IcSpatialPrimitive::Point, "PL_ORIG", -1, 12, {}},
      {"F_BATHY", "S-102", "BathymetryCoverage", s100::IcSpatialPrimitive::Surface, "PL_ORIG", -1, 5, {}},
      {"F_WARN", "S-124", "NavigationalWarning", s100::IcSpatialPrimitive::Surface, "PL_ORIG", -1, 30, {}},
      {"F_NON_DECL", "S-999", "CustomOverlay", s100::IcSpatialPrimitive::Point, "PL_CUSTOM", 1, 99, {}},
  };
  return sp;
}

}  // namespace

int main() {
  // 1) Level 0 pass-through.
  {
    auto sp = make_rich_spec();
    sp.requested_level = 0;
    const auto rep = s100::evaluate_interoperability(sp);
    CHECK(rep.selection_status == s100::IcSelectionStatus::DisabledLevel0);
    CHECK(rep.verdict == s100::IcVerdict::Pass);
    CHECK(rep.effective_level == 0);
    CHECK(rep.emitted_count == sp.input_features.size());
    CHECK(rep.passed_through_count == sp.input_features.size());
    CHECK(rep.suppressed_features.empty());
  }

  // 2) Full Level 3: highest available level PDC, non-declared product forced PassedThrough,
  //    Level 1 radar plane order, Level 2 class + conditional instance suppression,
  //    Level 3 hybrid emission + source consumption, and deterministic sort order.
  {
    auto sp = make_rich_spec();
    const auto rep = s100::evaluate_interoperability(sp);
    CHECK(rep.selection_status == s100::IcSelectionStatus::MatchedSinglePdc);
    CHECK(rep.verdict == s100::IcVerdict::Pass);
    CHECK(rep.effective_level == 3);
    CHECK(rep.active_pdc_id == "PDC_L3");
    CHECK(rep.suppressed_class_count == 1);      // F_DEPTH
    CHECK(rep.suppressed_instance_count == 1);   // F_RESTR_MATCH (F_RESTR_KEEP preserved!)
    CHECK(rep.consumed_by_hybrid_count == 2);    // F_SOUND + F_BATHY
    CHECK(rep.hybrid_emitted_count == 1);        // HYB:HYB_UKC
    CHECK(rep.interleaved_count == 1);           // F_WARN -> PL_NAV (order +2, above_radar=true)
    CHECK(rep.passed_through_count == 2);        // F_RESTR_KEEP + F_NON_DECL
    CHECK(rep.emitted_count == 4);
    CHECK(rep.suppressed_features.size() == 4);

    // Verify deterministic sort by (plane_order, drawing_priority, feature_id):
    // F_RESTR_KEEP (-1, 16), F_NON_DECL (1, 99), F_WARN (2, 20), HYB:HYB_UKC (3, 5)
    CHECK(rep.output_features[0].feature_id == "F_RESTR_KEEP");
    CHECK(!rep.output_features[0].above_radar);
    CHECK(rep.output_features[1].feature_id == "F_NON_DECL");
    CHECK(rep.output_features[1].disposition == s100::IcFeatureDisposition::PassedThrough);
    CHECK(rep.output_features[1].above_radar);
    CHECK(rep.output_features[2].feature_id == "F_WARN");
    CHECK(rep.output_features[2].disposition == s100::IcFeatureDisposition::Interleaved);
    CHECK(rep.output_features[2].plane_order == 2 && rep.output_features[2].above_radar);
    CHECK(rep.output_features[3].feature_id == "HYB:HYB_UKC");
    CHECK(rep.output_features[3].disposition == s100::IcFeatureDisposition::EmittedHybrid);
    CHECK(rep.output_features[3].hybrid_fc_ref == "FC_HYB_1.0");
    CHECK(rep.output_features[3].hybrid_pc_ref == "PC_HYB_1.0");
    CHECK(rep.output_features[3].derived_attributes.size() == 2);
  }

  // 3) Hybrid with consume_sources = false preserves source features.
  {
    auto sp = make_rich_spec();
    sp.hybrid_rules[0].consume_sources = false;
    const auto rep = s100::evaluate_interoperability(sp);
    CHECK(rep.hybrid_emitted_count == 1);
    CHECK(rep.consumed_by_hybrid_count == 0);
    CHECK(rep.emitted_count == 6);  // +2 preserved sources (F_BATHY interleaved below radar, F_SOUND)
    CHECK(rep.output_features[0].feature_id == "F_BATHY");
    CHECK(rep.output_features[0].plane_order == -2 && !rep.output_features[0].above_radar);
  }

  // 4) PDC tie-break required, tie-break resolved, and no-matching-PDC fallback.
  {
    auto sp = make_rich_spec();
    auto pdc_b = sp.combinations[1];
    pdc_b.pdc_id = "PDC_L3_ALT";
    sp.combinations.push_back(pdc_b);

    // Without selected_pdc_id -> TieBreakRequired
    const auto rep_tie = s100::evaluate_interoperability(sp);
    CHECK(rep_tie.selection_status == s100::IcSelectionStatus::TieBreakRequired);
    CHECK(rep_tie.verdict == s100::IcVerdict::TieBreakNeeded);
    CHECK(rep_tie.effective_level == 0);
    CHECK(rep_tie.candidate_pdc_ids.size() == 2);
    CHECK(rep_tie.candidate_pdc_ids[0] == "PDC_L3");
    CHECK(rep_tie.candidate_pdc_ids[1] == "PDC_L3_ALT");

    // With selected_pdc_id -> MatchedByTieBreak
    sp.selected_pdc_id = "PDC_L3_ALT";
    const auto rep_tb = s100::evaluate_interoperability(sp);
    CHECK(rep_tb.selection_status == s100::IcSelectionStatus::MatchedByTieBreak);
    CHECK(rep_tb.verdict == s100::IcVerdict::Pass);
    CHECK(rep_tb.active_pdc_id == "PDC_L3_ALT");
    CHECK(rep_tb.effective_level == 3);

    // Unmatched loaded_products -> NoMatchingPdc / FallbackPassThrough
    sp.loaded_products = {"S-101", "S-111"};
    const auto rep_none = s100::evaluate_interoperability(sp);
    CHECK(rep_none.selection_status == s100::IcSelectionStatus::NoMatchingPdc);
    CHECK(rep_none.verdict == s100::IcVerdict::FallbackPassThrough);
    CHECK(rep_none.effective_level == 0);
    CHECK(rep_none.passed_through_count == sp.input_features.size());
  }

  // 5) INI parser (valid + invalid referential integrity) & deterministic text report.
  {
    const std::string ini =
        "\xEF\xBB\xBF"
        "[catalogue]\n"
        "catalogue_id = IC-DEMO\n"
        "catalogue_edition = 2.0\n"
        "requested_level = 3\n"
        "radar_overlay_on = true\n"
        "loaded_products = S-101, S-102\n"
        "declared_products = S-101, S-102\n"
        "\n"
        "[plane.PL_UNDER]\n"
        "name = Under Radar\n"
        "order = -2\n"
        "\n"
        "[plane.PL_OVER]\n"
        "name = Over Radar\n"
        "order = 2\n"
        "\n"
        "[plane_rule.PR1]\n"
        "product_spec = S-102\n"
        "feature_code = BathymetryCoverage\n"
        "target_plane_id = PL_UNDER\n"
        "revised_priority = 5\n"
        "\n"
        "[suppress_class.SC1]\n"
        "min_level = 2\n"
        "trigger_product = S-102\n"
        "trigger_feature_code = BathymetryCoverage\n"
        "suppressed_product = S-101\n"
        "suppressed_feature_code = DepthArea\n"
        "\n"
        "[hybrid.H1]\n"
        "min_level = 3\n"
        "source_products = S-101, S-102\n"
        "source_feature_codes = Sounding, BathymetryCoverage\n"
        "hybrid_feature_code = HybridDepth\n"
        "hybrid_fc_ref = FC_H1\n"
        "hybrid_pc_ref = PC_H1\n"
        "target_plane_id = PL_OVER\n"
        "revised_priority = 10\n"
        "consume_sources = true\n"
        "attr.quality = A1\n"
        "\n"
        "[pdc.PDC1]\n"
        "name = S101+S102 L3\n"
        "interoperability_level = 3\n"
        "products = S-101, S-102\n"
        "plane_rule_ids = PR1\n"
        "class_suppression_ids = SC1\n"
        "hybrid_rule_ids = H1\n"
        "\n"
        "[feature.F1]\n"
        "product_spec = S-101\n"
        "feature_code = DepthArea\n"
        "spatial_primitive = surface\n"
        "original_plane_id = PL_UNDER\n"
        "original_plane_order = -1\n"
        "original_priority = 10\n"
        "\n"
        "[feature.F2]\n"
        "product_spec = S-101\n"
        "feature_code = Sounding\n"
        "spatial_primitive = point\n"
        "original_plane_id = PL_UNDER\n"
        "original_plane_order = -1\n"
        "original_priority = 12\n"
        "\n"
        "[feature.F3]\n"
        "product_spec = S-102\n"
        "feature_code = BathymetryCoverage\n"
        "spatial_primitive = surface\n"
        "original_plane_id = PL_UNDER\n"
        "original_plane_order = -1\n"
        "original_priority = 8\n";

    s100::InteroperabilitySpec sp;
    std::string err;
    CHECK(s100::parse_interoperability_ini(ini, &sp, &err));
    const auto rep = s100::evaluate_interoperability(sp);
    CHECK(rep.verdict == s100::IcVerdict::Pass);
    CHECK(rep.hybrid_emitted_count == 1);
    CHECK(rep.suppressed_class_count == 1);
    CHECK(rep.consumed_by_hybrid_count == 2);

    const std::string t1 = s100::format_interoperability_text(rep);
    const std::string t2 = s100::format_interoperability_text(rep);
    CHECK(t1 == t2);
    CHECK(t1.find("IHO S-100 INTEROPERABILITY CATALOGUE REPORT") != std::string::npos);
    CHECK(t1.find("HYB:H1") != std::string::npos);

    const auto tmp = std::filesystem::temp_directory_path() / "s100_ic_test.ini";
    {
      std::ofstream ofs(tmp, std::ios::binary);
      ofs << ini;
    }
    s100::InteroperabilitySpec sp_file;
    CHECK(s100::load_interoperability_spec(tmp, &sp_file, &err));
    std::filesystem::remove(tmp);

    // Invalid INI checks
    s100::InteroperabilitySpec bad;
    CHECK(!s100::parse_interoperability_ini("[unknown]\na=1\n", &bad, &err));
    CHECK(!s100::parse_interoperability_ini("[catalogue]\nrequested_level=9\n", &bad, &err));
    CHECK(!s100::parse_interoperability_ini(
        "[catalogue]\nrequested_level=1\n[plane_rule.R1]\nproduct_spec=S-101\nfeature_code=A\ntarget_plane_id=NO_SUCH_PLANE\n",
        &bad, &err));
    CHECK(!s100::parse_interoperability_ini(
        "[catalogue]\nrequested_level=1\n[pdc.P1]\ninteroperability_level=1\nplane_rule_ids=MISSING_RULE\n",
        &bad, &err));
    CHECK(!s100::load_interoperability_spec(
        std::filesystem::temp_directory_path() / "s100_ic_missing_999.ini", &bad, &err));
  }

  std::cout << "s100_interoperability_catalogue: ALL CHECKS PASSED\n";
  return 0;
}
