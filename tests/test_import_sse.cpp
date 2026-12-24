#include "s100/import_sse.hpp"

#include <cstdlib>
#include <iostream>
#include <set>
#include <string>

#define CHECK(cond)                                                              \
  do {                                                                           \
    if (!(cond)) {                                                               \
      std::cerr << "CHECK failed at " << __FILE__ << ":" << __LINE__ << ": "     \
                << #cond << "\n";                                                \
      std::exit(1);                                                              \
    }                                                                            \
  } while (0)

namespace {

void test_registry_31_codes() {
  const auto& specs = s100::all_sse_specs();
  CHECK(specs.size() == 31);

  std::set<int> codes;
  int prev = 0;
  for (const auto& s : specs) {
    const int c = static_cast<int>(s.code);
    CHECK(c > prev);
    prev = c;
    codes.insert(c);
    CHECK(s.canonical_code != nullptr);
    CHECK(s.message_template != nullptr && std::string(s.message_template).size() > 0);
    const auto looked = s100::lookup_sse_spec(c);
    CHECK(looked.has_value());
    CHECK(looked->code == s.code);
  }
  CHECK(codes.size() == 31);

  // Undefined codes in S-98 Appendix B Table B-1 must return std::nullopt.
  CHECK(!s100::lookup_sse_spec(100).has_value());
  CHECK(!s100::lookup_sse_spec(112).has_value());
  CHECK(!s100::lookup_sse_spec(116).has_value());
  CHECK(!s100::lookup_sse_spec(119).has_value());
  CHECK(!s100::lookup_sse_spec(124).has_value());
  CHECK(!s100::lookup_sse_spec(136).has_value());
  CHECK(!s100::lookup_sse_spec(-1).has_value());
}

void test_message_templates_and_fallbacks() {
  s100::SseMessageContext ctx;
  ctx.name = "101AA00DS0008.000";
  ctx.file_name = "CATALOG.XML";
  ctx.catalogue = "FC_S101";
  ctx.catalogue_version = "2.0.0";
  ctx.product = "S-101";

  const std::string m125 = s100::format_sse_message(s100::SseCode::SSE125, ctx);
  CHECK(m125 ==
        "The permit for dataset 101AA00DS0008.000 has expired. This dataset may be out of date "
        "and MUST NOT be used for Primary NAVIGATION");

  const std::string m133 = s100::format_sse_message(s100::SseCode::SSE133, ctx);
  CHECK(m133.find("FC_S101") != std::string::npos);
  CHECK(m133.find("2.0.0") != std::string::npos);
  CHECK(m133.find("S-101") != std::string::npos);
  CHECK(m133.find("101AA00DS0008.000") != std::string::npos);

  // Fallback "<unknown>" when context fields omitted.
  s100::SseMessageContext empty_ctx;
  const std::string m125_fb = s100::format_sse_message(s100::SseCode::SSE125, empty_ctx);
  CHECK(m125_fb.find("<unknown>") != std::string::npos);
  CHECK(m125_fb.find("<name>") == std::string::npos);

  const std::string m133_fb = s100::format_sse_message(s100::SseCode::SSE133, empty_ctx);
  CHECK(m133_fb.find("<unknown>") != std::string::npos);
  CHECK(m133_fb.find("<catalogue>") == std::string::npos);
  CHECK(m133_fb.find("<catalogue version>") == std::string::npos);
  CHECK(m133_fb.find("<product>") == std::string::npos);
  CHECK(m133_fb.find("<dataset>") == std::string::npos);
}

void test_stage1_whole_set_halt() {
  auto check_stage1 = [](auto mutator, s100::SseCode expected) {
    s100::ImportSseScenario sc;
    sc.exchange_set.id = "EX_STAGE1";
    s100::ResourceImportSpec r;
    r.id = "101AA0001";
    sc.resources.push_back(r);
    mutator(sc.exchange_set);
    const auto rep = s100::evaluate_import_sse(sc);
    CHECK(!rep.exchange_set_accepted);
    CHECK(rep.verdict == s100::ExchangeSetVerdict::Rejected);
    CHECK(rep.halted_at_stage == s100::ImportStage::Stage1_CatalogAndSaTrust);
    CHECK(rep.accepted_count == 0);
    CHECK(rep.diagnostics.size() == 1);
    CHECK(rep.diagnostics[0].code == expected);
    CHECK(rep.diagnostics[0].disposition == s100::SseDisposition::RejectImport);
  };

  check_stage1([](auto& e) { e.sa_cert_available = false; }, s100::SseCode::SSE105);
  check_stage1([](auto& e) { e.sa_cert_valid_format = false; }, s100::SseCode::SSE108);
  check_stage1([](auto& e) { e.sa_or_dc_cert_expired = true; }, s100::SseCode::SSE122);
  check_stage1([](auto& e) { e.catalog_sign_valid = false; }, s100::SseCode::SSE134);
}

void test_stage2_permit_clock_crc_expiry_and_sse125() {
  // System clock invalid -> SSE 114 whole-set halt.
  {
    s100::ImportSseScenario sc;
    sc.exchange_set.id = "EX_CLOCK";
    sc.exchange_set.system_clock_valid = false;
    const auto rep = s100::evaluate_import_sse(sc);
    CHECK(!rep.exchange_set_accepted);
    CHECK(rep.halted_at_stage == s100::ImportStage::Stage2_PermitAndClock);
    CHECK(rep.diagnostics.size() == 1);
    CHECK(rep.diagnostics[0].code == s100::SseCode::SSE114);
  }

  // CRC failure (113), expired subscription (115), 30-day warning boundary (120), stored expired (125).
  {
    s100::ImportSseScenario sc;
    sc.exchange_set.id = "EX_PERMITS";

    s100::PermitEntrySpec p_crc;
    p_crc.dataset_id = "DS_BAD_CRC";
    p_crc.crc_valid = false;
    sc.permits.push_back(p_crc);

    s100::PermitEntrySpec p_exp;
    p_exp.dataset_id = "DS_EXPIRED";
    p_exp.subscription_days_remaining = -1;
    sc.permits.push_back(p_exp);

    s100::PermitEntrySpec p_warn30;
    p_warn30.dataset_id = "DS_WARN_30D";
    p_warn30.subscription_days_remaining = 30;
    sc.permits.push_back(p_warn30);

    s100::PermitEntrySpec p_ok31;
    p_ok31.dataset_id = "DS_OK_31D";
    p_ok31.subscription_days_remaining = 31;
    sc.permits.push_back(p_ok31);

    s100::PermitEntrySpec p_stored;
    p_stored.dataset_id = "DS_STORED_EXP";
    p_stored.stored_expired_permit = true;
    sc.permits.push_back(p_stored);

    const auto rep = s100::evaluate_import_sse(sc);
    CHECK(rep.exchange_set_accepted);
    CHECK(rep.verdict == s100::ExchangeSetVerdict::ViewWithPermanentWarning);
    CHECK(rep.rejected_count == 2);
    CHECK(rep.warning_count == 1);
    CHECK(rep.permanent_warning_count == 1);
    CHECK(rep.viewable_with_warning_count == 1);
    CHECK(rep.permanent_warning_banners.size() == 1);
    CHECK(rep.permanent_warning_banners[0].find("MUST NOT be used for Primary NAVIGATION") !=
          std::string::npos);

    bool saw113 = false, saw115 = false, saw120 = false, saw125 = false;
    for (const auto& d : rep.diagnostics) {
      if (d.code == s100::SseCode::SSE113) saw113 = true;
      if (d.code == s100::SseCode::SSE115) saw115 = true;
      if (d.code == s100::SseCode::SSE120) saw120 = true;
      if (d.code == s100::SseCode::SSE125) saw125 = true;
    }
    CHECK(saw113 && saw115 && saw120 && saw125);
  }
}

void test_stage3_multisig_all_must_pass() {
  s100::ImportSseScenario sc;
  sc.exchange_set.id = "EX_SIG";

  s100::ResourceImportSpec r0;
  r0.id = "RES_NO_SIG";
  r0.signature_count = 0;
  r0.valid_signature_count = 0;
  sc.resources.push_back(r0);

  s100::ResourceImportSpec r1;
  r1.id = "RES_PARTIAL_SIG";
  r1.signature_count = 3;
  r1.valid_signature_count = 2;
  sc.resources.push_back(r1);

  s100::ResourceImportSpec r2;
  r2.id = "RES_UNANCHORED";
  r2.signature_count = 2;
  r2.valid_signature_count = 2;
  r2.all_signatures_sa_anchored = false;
  sc.resources.push_back(r2);

  s100::ResourceImportSpec r3;
  r3.id = "RES_GOOD_MULTI";
  r3.signature_count = 2;
  r3.valid_signature_count = 2;
  sc.resources.push_back(r3);

  const auto rep = s100::evaluate_import_sse(sc);
  CHECK(rep.exchange_set_accepted);
  CHECK(rep.accepted_count == 1);
  CHECK(rep.rejected_count == 3);

  bool saw103 = false, saw109 = false, saw132 = false;
  for (const auto& d : rep.diagnostics) {
    if (d.code == s100::SseCode::SSE103) saw103 = true;
    if (d.code == s100::SseCode::SSE109) saw109 = true;
    if (d.code == s100::SseCode::SSE132) saw132 = true;
  }
  CHECK(saw103 && saw109 && saw132);
}

void test_stage4_schema_and_catalogue_gate() {
  s100::ImportSseScenario sc;
  sc.exchange_set.id = "EX_CAT";

  s100::CatalogueImportSpec c_bad;
  c_bad.id = "PC_S101_UNAUTH";
  c_bad.product = "S-101";
  c_bad.version = "2.0.0";
  c_bad.direct_sa_authenticated = false;
  sc.catalogues.push_back(c_bad);

  s100::ResourceImportSpec r_schema;
  r_schema.id = "DS_BAD_XML";
  r_schema.file_name = "101AA001.XML";
  r_schema.schema_valid = false;
  sc.resources.push_back(r_schema);

  s100::ResourceImportSpec r_nocat;
  r_nocat.id = "DS_NO_CAT";
  r_nocat.required_catalogue_installed = false;
  r_nocat.required_catalogue_name = "FC_S102";
  sc.resources.push_back(r_nocat);

  s100::ResourceImportSpec r_incompat;
  r_incompat.id = "DS_OLD_CAT";
  r_incompat.product = "S-101";
  r_incompat.required_catalogue_name = "FC_S101";
  r_incompat.required_catalogue_version = "1.0.0";
  r_incompat.catalogue_version_compatible = false;
  sc.resources.push_back(r_incompat);

  const auto rep = s100::evaluate_import_sse(sc);
  CHECK(rep.rejected_count == 4);
  CHECK(rep.accepted_count == 0);

  bool saw128 = false, saw129 = false, saw131 = false, saw133 = false;
  for (const auto& d : rep.diagnostics) {
    if (d.code == s100::SseCode::SSE128) saw128 = true;
    if (d.code == s100::SseCode::SSE129) saw129 = true;
    if (d.code == s100::SseCode::SSE131) saw131 = true;
    if (d.code == s100::SseCode::SSE133) saw133 = true;
  }
  CHECK(saw128 && saw129 && saw131 && saw133);
}

void test_stage5_updates_and_currency() {
  s100::ImportSseScenario sc;
  sc.exchange_set.id = "EX_UPD";

  s100::ResourceImportSpec r_gap;
  r_gap.id = "DS_GAP_UPD";
  r_gap.is_update = true;
  r_gap.installed_update_number = 2;
  r_gap.update_number = 4;  // non-sequential -> SSE 123
  sc.resources.push_back(r_gap);

  s100::ResourceImportSpec r_ne;
  r_ne.id = "DS_MISS_NE";
  r_ne.missing_new_edition_or_reissue = true;  // SSE 127
  sc.resources.push_back(r_ne);

  s100::ResourceImportSpec r_ood;
  r_ood.id = "DS_OOD";
  r_ood.out_of_date_warning = true;  // SSE 130
  sc.resources.push_back(r_ood);

  const auto rep = s100::evaluate_import_sse(sc);
  CHECK(rep.verdict == s100::ExchangeSetVerdict::ViewWithPermanentWarning);
  CHECK(rep.rejected_count == 1);
  CHECK(rep.viewable_with_warning_count == 1);
  CHECK(rep.accepted_count == 1);
  CHECK(rep.permanent_warning_count == 2);
  CHECK(rep.warning_count == 1);

  bool saw123 = false, saw127 = false, saw130 = false;
  for (const auto& d : rep.diagnostics) {
    if (d.code == s100::SseCode::SSE123) saw123 = true;
    if (d.code == s100::SseCode::SSE127) saw127 = true;
    if (d.code == s100::SseCode::SSE130) saw130 = true;
  }
  CHECK(saw123 && saw127 && saw130);
}

void test_ini_parse_and_report_determinism() {
  const std::string ini = R"(
[exchange_set]
id = EX_S98_DEMO
sa_cert_available = true
catalog_sign_valid = true
permit_sign_valid = true
system_clock_valid = true

[permit]
dataset_id = 101AA00DS0008
stored_expired = true

[permit]
dataset_id = 101AA00DS0009
days_remaining = 14

[catalogue]
id = FC_S101_2.0
product = S-101
version = 2.0.0
direct_sa = false
schema_valid = true

[resource]
id = 101AA00DS0009
file_name = 101AA00DS0009.000
product = S-101
sig_count = 2
valid_sig_count = 2
is_update = true
installed_update = 1
update_number = 3
)";

  s100::ImportSseScenario sc;
  std::string err;
  CHECK(s100::parse_import_sse_spec_text(ini, &sc, &err));
  const auto rep1 = s100::evaluate_import_sse(sc);
  const auto rep2 = s100::evaluate_import_sse(sc);
  const std::string txt1 = s100::format_import_sse_text(rep1);
  const std::string txt2 = s100::format_import_sse_text(rep2);
  CHECK(txt1 == txt2);
  CHECK(txt1.find("EX_S98_DEMO") != std::string::npos);
  CHECK(txt1.find("SSE 125") != std::string::npos);
  CHECK(txt1.find("SSE 120") != std::string::npos);
  CHECK(txt1.find("SSE 129") != std::string::npos);
  CHECK(txt1.find("SSE 123") != std::string::npos);

  // Invalid INI cases.
  s100::ImportSseScenario bad;
  CHECK(!s100::parse_import_sse_spec_text("[unknown]\na=1\n", &bad, &err));
  CHECK(!s100::parse_import_sse_spec_text("[permit]\ndataset_id=X\n", &bad, &err));
  CHECK(!s100::parse_import_sse_spec_text("[exchange_set]\nsa_cert_available=maybe\n", &bad, &err));
}

}  // namespace

int main() {
  test_registry_31_codes();
  test_message_templates_and_fallbacks();
  test_stage1_whole_set_halt();
  test_stage2_permit_clock_crc_expiry_and_sse125();
  test_stage3_multisig_all_must_pass();
  test_stage4_schema_and_catalogue_gate();
  test_stage5_updates_and_currency();
  test_ini_parse_and_report_determinism();
  std::cout << "s100_import_sse: ALL CHECKS PASSED\n";
  return 0;
}
