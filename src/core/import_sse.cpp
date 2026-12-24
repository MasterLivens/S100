#include "s100/import_sse.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <unordered_set>

namespace s100 {

namespace {

std::string trim(const std::string& s) {
  std::size_t b = 0;
  while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  std::size_t e = s.size();
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

std::string to_lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

bool parse_bool(const std::string& v, bool* out) {
  const std::string lv = to_lower(trim(v));
  if (lv == "1" || lv == "true" || lv == "yes" || lv == "on") {
    *out = true;
    return true;
  }
  if (lv == "0" || lv == "false" || lv == "no" || lv == "off") {
    *out = false;
    return true;
  }
  return false;
}

bool parse_int(const std::string& v, int* out) {
  const std::string tv = trim(v);
  if (tv.empty()) return false;
  char* end = nullptr;
  const long val = std::strtol(tv.c_str(), &end, 10);
  if (end == tv.c_str() || *end != '\0') return false;
  *out = static_cast<int>(val);
  return true;
}

bool parse_size(const std::string& v, std::size_t* out) {
  int tmp = 0;
  if (!parse_int(v, &tmp) || tmp < 0) return false;
  *out = static_cast<std::size_t>(tmp);
  return true;
}

void replace_all(std::string& str, const std::string& from, const std::string& to) {
  if (from.empty()) return;
  std::size_t pos = 0;
  while ((pos = str.find(from, pos)) != std::string::npos) {
    str.replace(pos, from.size(), to);
    pos += to.size();
  }
}

const char* verdict_str(ExchangeSetVerdict v) {
  switch (v) {
    case ExchangeSetVerdict::Accepted: return "ACCEPTED";
    case ExchangeSetVerdict::ViewWithPermanentWarning: return "VIEW_WITH_WARNING";
    case ExchangeSetVerdict::Rejected: return "REJECTED";
  }
  return "REJECTED";
}

const char* stage_str(ImportStage st) {
  switch (st) {
    case ImportStage::None: return "NONE";
    case ImportStage::Stage1_CatalogAndSaTrust: return "STAGE_1";
    case ImportStage::Stage2_PermitAndClock: return "STAGE_2";
    case ImportStage::Stage3_ResourceMultiSig: return "STAGE_3";
    case ImportStage::Stage4_SchemaAndCatalogue: return "STAGE_4";
    case ImportStage::Stage5_UpdateAndCurrency: return "STAGE_5";
  }
  return "NONE";
}

const char* disposition_str(SseDisposition d) {
  switch (d) {
    case SseDisposition::RejectImport: return "REJECT_IMPORT";
    case SseDisposition::RejectResource: return "REJECT_RESOURCE";
    case SseDisposition::PermanentNavWarning: return "PERM_WARN";
    case SseDisposition::Warning: return "WARN";
  }
  return "REJECT_RESOURCE";
}

}  // namespace

const std::vector<SseSpec>& all_sse_specs() {
  static const std::vector<SseSpec> kSpecs = {
      {SseCode::SSE101, "SSE 101", "Invalid input parameter", SseScope::DataServerOrSa,
       SseDisposition::RejectImport},
      {SseCode::SSE102, "SSE 102", "Invalid certificate", SseScope::DataServerOrSa,
       SseDisposition::RejectImport},
      {SseCode::SSE103, "SSE 103", "Digital signature missing for <name>", SseScope::EcdisClient,
       SseDisposition::RejectResource},
      {SseCode::SSE104, "SSE 104", "Invalid signature format", SseScope::DataServerOrSa,
       SseDisposition::RejectImport},
      {SseCode::SSE105, "SSE 105", "The SA certificate is not available", SseScope::EcdisClient,
       SseDisposition::RejectImport},
      {SseCode::SSE106, "SSE 106", "Certificate chain verification failed", SseScope::EcdisClient,
       SseDisposition::RejectImport},
      {SseCode::SSE107, "SSE 107", "Data Server certificate is not available", SseScope::EcdisClient,
       SseDisposition::RejectImport},
      {SseCode::SSE108, "SSE 108", "The SA certificate is invalid", SseScope::EcdisClient,
       SseDisposition::RejectImport},
      {SseCode::SSE109, "SSE 109",
       "Dataset <dataset name> cannot be authenticated because the digital signature is invalid",
       SseScope::EcdisClient, SseDisposition::RejectResource},
      {SseCode::SSE110, "SSE 110", "Data Server permit is not available for <dataset name>",
       SseScope::EcdisClient, SseDisposition::RejectResource},
      {SseCode::SSE111, "SSE 111", "Dataset permit is not available for <dataset name>",
       SseScope::EcdisClient, SseDisposition::RejectResource},
      {SseCode::SSE113, "SSE 113", "Cell permit CRC check failed for <dataset name>",
       SseScope::EcdisClient, SseDisposition::RejectResource},
      {SseCode::SSE114, "SSE 114",
       "System clock is invalid or cannot be verified against a reliable date source",
       SseScope::EcdisClient, SseDisposition::RejectImport},
      {SseCode::SSE115, "SSE 115", "Subscription service has expired for <dataset name>",
       SseScope::EcdisClient, SseDisposition::RejectResource},
      {SseCode::SSE117, "SSE 117", "Invalid HW_ID or M_KEY", SseScope::DataServerOrSa,
       SseDisposition::RejectImport},
      {SseCode::SSE118, "SSE 118", "Invalid permit format", SseScope::DataServerOrSa,
       SseDisposition::RejectImport},
      {SseCode::SSE120, "SSE 120", "Subscription for <dataset name> will expire within 30 days",
       SseScope::EcdisClient, SseDisposition::Warning},
      {SseCode::SSE121, "SSE 121", "Invalid decryption key for <dataset name>",
       SseScope::EcdisClient, SseDisposition::RejectResource},
      {SseCode::SSE122, "SSE 122", "The SA or Domain Controller certificate has expired",
       SseScope::EcdisClient, SseDisposition::RejectImport},
      {SseCode::SSE123, "SSE 123",
       "Non-sequential update for <dataset name>; update terminated and dataset may be out of date",
       SseScope::EcdisClient, SseDisposition::PermanentNavWarning},
      {SseCode::SSE125, "SSE 125",
       "The permit for dataset <name> has expired. This dataset may be out of date and MUST NOT be used for Primary NAVIGATION",
       SseScope::EcdisClient, SseDisposition::PermanentNavWarning},
      {SseCode::SSE126, "SSE 126", "Domain Controller certificate is invalid for <name>",
       SseScope::EcdisClient, SseDisposition::RejectResource},
      {SseCode::SSE127, "SSE 127",
       "Dataset <dataset name> is missing a required New Edition or Re-issue and MUST NOT be used for Primary NAVIGATION",
       SseScope::EcdisClient, SseDisposition::PermanentNavWarning},
      {SseCode::SSE128, "SSE 128", "File <file name> does not conform to the required XML schema",
       SseScope::EcdisClient, SseDisposition::RejectResource},
      {SseCode::SSE129, "SSE 129", "Catalogue <catalogue> is not authenticated directly by the SA",
       SseScope::EcdisClient, SseDisposition::RejectResource},
      {SseCode::SSE130, "SSE 130", "Dataset <dataset name> may be out of date",
       SseScope::EcdisClient, SseDisposition::Warning},
      {SseCode::SSE131, "SSE 131", "Required catalogue <catalogue> is not installed for <dataset>",
       SseScope::EcdisClient, SseDisposition::RejectResource},
      {SseCode::SSE132, "SSE 132",
       "Certificate chain for <name> is not anchored to the SA root certificate",
       SseScope::EcdisClient, SseDisposition::RejectResource},
      {SseCode::SSE133, "SSE 133",
       "Catalogue <catalogue> version <catalogue version> is incompatible with <product> dataset <dataset>",
       SseScope::EcdisClient, SseDisposition::RejectResource},
      {SseCode::SSE134, "SSE 134", "CATALOG.XML cannot be authenticated against CATALOG.SIGN",
       SseScope::EcdisClient, SseDisposition::RejectImport},
      {SseCode::SSE135, "SSE 135", "PERMIT.XML cannot be authenticated against PERMIT.SIGN",
       SseScope::EcdisClient, SseDisposition::RejectImport},
  };
  return kSpecs;
}

std::optional<SseSpec> lookup_sse_spec(int code) {
  for (const auto& spec : all_sse_specs()) {
    if (static_cast<int>(spec.code) == code) {
      return spec;
    }
  }
  return std::nullopt;
}

SseSpec get_sse_spec(SseCode code) {
  const auto found = lookup_sse_spec(static_cast<int>(code));
  if (found.has_value()) return *found;
  return all_sse_specs().front();
}

std::string format_sse_message(SseCode code, const SseMessageContext& ctx) {
  const SseSpec spec = get_sse_spec(code);
  std::string out = spec.message_template;
  const std::string fallback = "<unknown>";

  const std::string name_val = ctx.name.empty() ? fallback : ctx.name;
  const std::string file_val =
      !ctx.file_name.empty() ? ctx.file_name : (!ctx.name.empty() ? ctx.name : fallback);
  const std::string cat_val = ctx.catalogue.empty() ? fallback : ctx.catalogue;
  const std::string cat_ver_val = ctx.catalogue_version.empty() ? fallback : ctx.catalogue_version;
  const std::string prod_val = ctx.product.empty() ? fallback : ctx.product;

  replace_all(out, "<dataset name>", name_val);
  replace_all(out, "<dataset>", name_val);
  replace_all(out, "<name>", name_val);
  replace_all(out, "<file name>", file_val);
  replace_all(out, "<catalogue version>", cat_ver_val);
  replace_all(out, "<catalogue>", cat_val);
  replace_all(out, "<product>", prod_val);
  return out;
}

ImportSseReport evaluate_import_sse(const ImportSseScenario& scenario) {
  ImportSseReport report;
  const auto& ex = scenario.exchange_set;
  report.exchange_set_id = ex.id.empty() ? "EXCHANGE_SET" : ex.id;

  auto emit = [&](ImportStage stage, SseCode code, SseDisposition disp,
                  const std::string& target, const SseMessageContext& ctx) {
    ImportSseDiagnostic d;
    d.stage = stage;
    d.code = code;
    d.disposition = disp;
    d.target = target;
    d.formatted_message = format_sse_message(code, ctx);
    report.diagnostics.push_back(d);
    if (disp == SseDisposition::PermanentNavWarning) {
      ++report.permanent_warning_count;
      report.permanent_warning_banners.push_back(
          std::string(get_sse_spec(code).canonical_code) + ": " + d.formatted_message);
    } else if (disp == SseDisposition::Warning) {
      ++report.warning_count;
    }
  };

  // Stage 1: CATALOG.SIGN & SA Trust Chain (Fig 5) — any failure halts whole Exchange Set.
  SseMessageContext ex_ctx;
  ex_ctx.name = report.exchange_set_id;
  bool stage1_failed = false;
  if (!ex.sa_cert_available) {
    emit(ImportStage::Stage1_CatalogAndSaTrust, SseCode::SSE105, SseDisposition::RejectImport,
         report.exchange_set_id, ex_ctx);
    stage1_failed = true;
  }
  if (!ex.sa_cert_valid_format) {
    emit(ImportStage::Stage1_CatalogAndSaTrust, SseCode::SSE108, SseDisposition::RejectImport,
         report.exchange_set_id, ex_ctx);
    stage1_failed = true;
  }
  if (ex.sa_or_dc_cert_expired) {
    emit(ImportStage::Stage1_CatalogAndSaTrust, SseCode::SSE122, SseDisposition::RejectImport,
         report.exchange_set_id, ex_ctx);
    stage1_failed = true;
  }
  if (!ex.sa_root_anchored) {
    emit(ImportStage::Stage1_CatalogAndSaTrust, SseCode::SSE132, SseDisposition::RejectImport,
         report.exchange_set_id, ex_ctx);
    stage1_failed = true;
  }
  if (!ex.dc_cert_valid) {
    emit(ImportStage::Stage1_CatalogAndSaTrust, SseCode::SSE126, SseDisposition::RejectImport,
         report.exchange_set_id, ex_ctx);
    stage1_failed = true;
  }
  if (!ex.cert_chain_valid) {
    emit(ImportStage::Stage1_CatalogAndSaTrust, SseCode::SSE106, SseDisposition::RejectImport,
         report.exchange_set_id, ex_ctx);
    stage1_failed = true;
  }
  if (!ex.ds_cert_available) {
    emit(ImportStage::Stage1_CatalogAndSaTrust, SseCode::SSE107, SseDisposition::RejectImport,
         report.exchange_set_id, ex_ctx);
    stage1_failed = true;
  }
  if (!ex.catalog_sign_valid) {
    emit(ImportStage::Stage1_CatalogAndSaTrust, SseCode::SSE134, SseDisposition::RejectImport,
         report.exchange_set_id, ex_ctx);
    stage1_failed = true;
  }

  if (stage1_failed) {
    report.exchange_set_accepted = false;
    report.verdict = ExchangeSetVerdict::Rejected;
    report.halted_at_stage = ImportStage::Stage1_CatalogAndSaTrust;
    report.rejected_count = 1;
    return report;
  }

  // Stage 2: Permit, Clock, CRC, Decryption & Expiry (Fig 7).
  bool stage2_halted = false;
  if (!ex.permit_sign_valid) {
    emit(ImportStage::Stage2_PermitAndClock, SseCode::SSE135, SseDisposition::RejectImport,
         report.exchange_set_id, ex_ctx);
    stage2_halted = true;
  }
  if (!ex.system_clock_valid) {
    emit(ImportStage::Stage2_PermitAndClock, SseCode::SSE114, SseDisposition::RejectImport,
         report.exchange_set_id, ex_ctx);
    stage2_halted = true;
  }
  if (stage2_halted) {
    report.exchange_set_accepted = false;
    report.verdict = ExchangeSetVerdict::Rejected;
    report.halted_at_stage = ImportStage::Stage2_PermitAndClock;
    report.rejected_count = 1;
    return report;
  }

  std::unordered_set<std::string> rejected_permit_datasets;
  for (const auto& p : scenario.permits) {
    const std::string ds = p.dataset_id.empty() ? "<unknown>" : p.dataset_id;
    SseMessageContext pctx;
    pctx.name = ds;

    if (p.stored_expired_permit) {
      emit(ImportStage::Stage2_PermitAndClock, SseCode::SSE125, SseDisposition::PermanentNavWarning,
           ds, pctx);
      ++report.viewable_with_warning_count;
      continue;
    }

    bool permit_rejected = false;
    if (!p.ds_permit_available) {
      emit(ImportStage::Stage2_PermitAndClock, SseCode::SSE110, SseDisposition::RejectResource, ds,
           pctx);
      permit_rejected = true;
    }
    if (!p.dataset_permit_available) {
      emit(ImportStage::Stage2_PermitAndClock, SseCode::SSE111, SseDisposition::RejectResource, ds,
           pctx);
      permit_rejected = true;
    }
    if (!p.crc_valid) {
      emit(ImportStage::Stage2_PermitAndClock, SseCode::SSE113, SseDisposition::RejectResource, ds,
           pctx);
      permit_rejected = true;
    }
    if (!p.decryption_key_valid) {
      emit(ImportStage::Stage2_PermitAndClock, SseCode::SSE121, SseDisposition::RejectResource, ds,
           pctx);
      permit_rejected = true;
    }
    if (p.subscription_days_remaining < 0) {
      emit(ImportStage::Stage2_PermitAndClock, SseCode::SSE115, SseDisposition::RejectResource, ds,
           pctx);
      permit_rejected = true;
    } else if (!permit_rejected && p.subscription_days_remaining <= 30) {
      emit(ImportStage::Stage2_PermitAndClock, SseCode::SSE120, SseDisposition::Warning, ds, pctx);
    }

    if (permit_rejected) {
      rejected_permit_datasets.insert(ds);
      ++report.rejected_count;
    }
  }

  // Stage 4 (Catalogues): Direct SA authentication & XML Schema validation (Fig 9).
  for (const auto& cat : scenario.catalogues) {
    const std::string cid = cat.id.empty() ? "<unknown>" : cat.id;
    SseMessageContext cctx;
    cctx.name = cid;
    cctx.file_name = cid;
    cctx.catalogue = cid;
    cctx.catalogue_version = cat.version;
    cctx.product = cat.product;

    bool cat_rejected = false;
    if (!cat.direct_sa_authenticated) {
      emit(ImportStage::Stage4_SchemaAndCatalogue, SseCode::SSE129, SseDisposition::RejectResource,
           cid, cctx);
      cat_rejected = true;
    }
    if (!cat.schema_valid) {
      emit(ImportStage::Stage4_SchemaAndCatalogue, SseCode::SSE128, SseDisposition::RejectResource,
           cid, cctx);
      cat_rejected = true;
    }

    if (cat_rejected) {
      ++report.rejected_count;
    } else {
      ++report.accepted_count;
    }
  }

  // Stage 3, 4 & 5 for each Resource (dataset or support file).
  for (const auto& r : scenario.resources) {
    const std::string rid = r.id.empty() ? "<unknown>" : r.id;
    if (rejected_permit_datasets.count(rid) > 0) {
      continue;
    }

    SseMessageContext rctx;
    rctx.name = rid;
    rctx.file_name = r.file_name.empty() ? rid : r.file_name;
    rctx.catalogue = r.required_catalogue_name;
    rctx.catalogue_version = r.required_catalogue_version;
    rctx.product = r.product;

    // Stage 3: Multi-signature all-must-pass (Fig 8).
    bool res_rejected = false;
    if (r.signature_count == 0) {
      emit(ImportStage::Stage3_ResourceMultiSig, SseCode::SSE103, SseDisposition::RejectResource,
           rid, rctx);
      res_rejected = true;
    } else if (r.valid_signature_count < r.signature_count) {
      emit(ImportStage::Stage3_ResourceMultiSig, SseCode::SSE109, SseDisposition::RejectResource,
           rid, rctx);
      res_rejected = true;
    }
    if (!r.dc_cert_valid) {
      emit(ImportStage::Stage3_ResourceMultiSig, SseCode::SSE126, SseDisposition::RejectResource,
           rid, rctx);
      res_rejected = true;
    }
    if (!r.all_signatures_sa_anchored) {
      emit(ImportStage::Stage3_ResourceMultiSig, SseCode::SSE132, SseDisposition::RejectResource,
           rid, rctx);
      res_rejected = true;
    }
    if (res_rejected) {
      ++report.rejected_count;
      continue;
    }

    // Stage 4: Schema & Catalogue gate (Fig 9).
    if (!r.schema_valid) {
      emit(ImportStage::Stage4_SchemaAndCatalogue, SseCode::SSE128, SseDisposition::RejectResource,
           rid, rctx);
      res_rejected = true;
    }
    if (!r.required_catalogue_installed) {
      emit(ImportStage::Stage4_SchemaAndCatalogue, SseCode::SSE131, SseDisposition::RejectResource,
           rid, rctx);
      res_rejected = true;
    } else if (!r.catalogue_version_compatible) {
      emit(ImportStage::Stage4_SchemaAndCatalogue, SseCode::SSE133, SseDisposition::RejectResource,
           rid, rctx);
      res_rejected = true;
    }
    if (res_rejected) {
      ++report.rejected_count;
      continue;
    }

    // Stage 5: Update sequentiality & currency (Fig 9).
    bool update_terminated = false;
    bool has_perm_warning = false;
    if (r.is_update && r.update_number != r.installed_update_number + 1) {
      emit(ImportStage::Stage5_UpdateAndCurrency, SseCode::SSE123,
           SseDisposition::PermanentNavWarning, rid, rctx);
      update_terminated = true;
      has_perm_warning = true;
    }
    if (r.missing_new_edition_or_reissue) {
      emit(ImportStage::Stage5_UpdateAndCurrency, SseCode::SSE127,
           SseDisposition::PermanentNavWarning, rid, rctx);
      has_perm_warning = true;
    }
    if (r.out_of_date_warning) {
      emit(ImportStage::Stage5_UpdateAndCurrency, SseCode::SSE130, SseDisposition::Warning, rid,
           rctx);
    }

    if (update_terminated) {
      ++report.rejected_count;
    } else if (has_perm_warning) {
      ++report.viewable_with_warning_count;
    } else {
      ++report.accepted_count;
    }
  }

  report.exchange_set_accepted = true;
  if (report.permanent_warning_count > 0 || report.viewable_with_warning_count > 0) {
    report.verdict = ExchangeSetVerdict::ViewWithPermanentWarning;
  } else if (report.accepted_count == 0 && report.rejected_count > 0) {
    report.verdict = ExchangeSetVerdict::Rejected;
  } else {
    report.verdict = ExchangeSetVerdict::Accepted;
  }
  return report;
}

bool parse_import_sse_spec_text(const std::string& text,
                                ImportSseScenario* out,
                                std::string* error) {
  if (!out) {
    if (error) *error = "null output scenario pointer";
    return false;
  }
  ImportSseScenario sc;
  bool has_exchange_set = false;
  std::string section;

  std::istringstream iss(text);
  std::string raw_line;
  int line_no = 0;

  while (std::getline(iss, raw_line)) {
    ++line_no;
    if (line_no == 1 && raw_line.size() >= 3 &&
        static_cast<unsigned char>(raw_line[0]) == 0xEF &&
        static_cast<unsigned char>(raw_line[1]) == 0xBB &&
        static_cast<unsigned char>(raw_line[2]) == 0xBF) {
      raw_line.erase(0, 3);
    }
    std::string line = trim(raw_line);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      section = to_lower(trim(line.substr(1, line.size() - 2)));
      if (section == "exchange_set") {
        has_exchange_set = true;
      } else if (section == "permit") {
        sc.permits.emplace_back();
      } else if (section == "catalogue") {
        sc.catalogues.emplace_back();
      } else if (section == "resource") {
        sc.resources.emplace_back();
      } else {
        if (error) {
          *error = "line " + std::to_string(line_no) + ": unknown section [" + section + "]";
        }
        return false;
      }
      continue;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos || section.empty()) {
      if (error) *error = "line " + std::to_string(line_no) + ": malformed key=value";
      return false;
    }
    const std::string key = to_lower(trim(line.substr(0, eq)));
    const std::string val = trim(line.substr(eq + 1));

    auto bad_val = [&]() {
      if (error) {
        *error = "line " + std::to_string(line_no) + ": invalid value for '" + key + "'";
      }
      return false;
    };

    if (section == "exchange_set") {
      auto& ex = sc.exchange_set;
      if (key == "id") {
        ex.id = val;
      } else if (key == "sa_cert_available") {
        if (!parse_bool(val, &ex.sa_cert_available)) return bad_val();
      } else if (key == "sa_cert_valid_format") {
        if (!parse_bool(val, &ex.sa_cert_valid_format)) return bad_val();
      } else if (key == "sa_or_dc_cert_expired") {
        if (!parse_bool(val, &ex.sa_or_dc_cert_expired)) return bad_val();
      } else if (key == "sa_root_anchored") {
        if (!parse_bool(val, &ex.sa_root_anchored)) return bad_val();
      } else if (key == "cert_chain_valid") {
        if (!parse_bool(val, &ex.cert_chain_valid)) return bad_val();
      } else if (key == "dc_cert_valid") {
        if (!parse_bool(val, &ex.dc_cert_valid)) return bad_val();
      } else if (key == "ds_cert_available") {
        if (!parse_bool(val, &ex.ds_cert_available)) return bad_val();
      } else if (key == "catalog_sign_valid") {
        if (!parse_bool(val, &ex.catalog_sign_valid)) return bad_val();
      } else if (key == "permit_sign_valid") {
        if (!parse_bool(val, &ex.permit_sign_valid)) return bad_val();
      } else if (key == "system_clock_valid") {
        if (!parse_bool(val, &ex.system_clock_valid)) return bad_val();
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown key '" + key + "'";
        return false;
      }
    } else if (section == "permit") {
      auto& p = sc.permits.back();
      if (key == "dataset_id") {
        p.dataset_id = val;
      } else if (key == "ds_permit") {
        if (!parse_bool(val, &p.ds_permit_available)) return bad_val();
      } else if (key == "dataset_permit") {
        if (!parse_bool(val, &p.dataset_permit_available)) return bad_val();
      } else if (key == "crc_valid") {
        if (!parse_bool(val, &p.crc_valid)) return bad_val();
      } else if (key == "decryption_valid") {
        if (!parse_bool(val, &p.decryption_key_valid)) return bad_val();
      } else if (key == "days_remaining") {
        if (!parse_int(val, &p.subscription_days_remaining)) return bad_val();
      } else if (key == "stored_expired") {
        if (!parse_bool(val, &p.stored_expired_permit)) return bad_val();
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown key '" + key + "'";
        return false;
      }
    } else if (section == "catalogue") {
      auto& c = sc.catalogues.back();
      if (key == "id") {
        c.id = val;
      } else if (key == "product") {
        c.product = val;
      } else if (key == "version") {
        c.version = val;
      } else if (key == "direct_sa") {
        if (!parse_bool(val, &c.direct_sa_authenticated)) return bad_val();
      } else if (key == "schema_valid") {
        if (!parse_bool(val, &c.schema_valid)) return bad_val();
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown key '" + key + "'";
        return false;
      }
    } else if (section == "resource") {
      auto& r = sc.resources.back();
      if (key == "id") {
        r.id = val;
      } else if (key == "file_name") {
        r.file_name = val;
      } else if (key == "product") {
        r.product = val;
      } else if (key == "support_file") {
        if (!parse_bool(val, &r.is_support_file)) return bad_val();
      } else if (key == "sig_count") {
        if (!parse_size(val, &r.signature_count)) return bad_val();
      } else if (key == "valid_sig_count") {
        if (!parse_size(val, &r.valid_signature_count)) return bad_val();
      } else if (key == "sa_anchored") {
        if (!parse_bool(val, &r.all_signatures_sa_anchored)) return bad_val();
      } else if (key == "dc_valid") {
        if (!parse_bool(val, &r.dc_cert_valid)) return bad_val();
      } else if (key == "schema_valid") {
        if (!parse_bool(val, &r.schema_valid)) return bad_val();
      } else if (key == "cat_installed") {
        if (!parse_bool(val, &r.required_catalogue_installed)) return bad_val();
      } else if (key == "cat_name") {
        r.required_catalogue_name = val;
      } else if (key == "cat_version") {
        r.required_catalogue_version = val;
      } else if (key == "cat_compatible") {
        if (!parse_bool(val, &r.catalogue_version_compatible)) return bad_val();
      } else if (key == "is_update") {
        if (!parse_bool(val, &r.is_update)) return bad_val();
      } else if (key == "installed_update") {
        if (!parse_int(val, &r.installed_update_number)) return bad_val();
      } else if (key == "update_number") {
        if (!parse_int(val, &r.update_number)) return bad_val();
      } else if (key == "missing_ne") {
        if (!parse_bool(val, &r.missing_new_edition_or_reissue)) return bad_val();
      } else if (key == "out_of_date") {
        if (!parse_bool(val, &r.out_of_date_warning)) return bad_val();
      } else {
        if (error) *error = "line " + std::to_string(line_no) + ": unknown key '" + key + "'";
        return false;
      }
    }
  }

  if (!has_exchange_set) {
    if (error) *error = "missing required [exchange_set] section";
    return false;
  }

  *out = std::move(sc);
  return true;
}

bool load_import_sse_spec_file(const std::filesystem::path& path,
                               ImportSseScenario* out,
                               std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "cannot open import SSE spec file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_import_sse_spec_text(oss.str(), out, error);
}

std::string format_import_sse_text(const ImportSseReport& report) {
  std::ostringstream oss;
  oss << "S-100 Import SSE Gate Report (S-98 Appendix B)\n";
  oss << "ExchangeSet: " << report.exchange_set_id << "\n";
  oss << "Verdict: " << verdict_str(report.verdict)
      << " | Accepted: " << (report.exchange_set_accepted ? "YES" : "NO")
      << " | HaltedAt: " << stage_str(report.halted_at_stage) << "\n";
  oss << "Counts: installed=" << report.accepted_count
      << " view_warn=" << report.viewable_with_warning_count
      << " rejected=" << report.rejected_count
      << " perm_warn=" << report.permanent_warning_count
      << " warn=" << report.warning_count << "\n";

  if (!report.permanent_warning_banners.empty()) {
    oss << "PermanentWarnings:\n";
    for (const auto& b : report.permanent_warning_banners) {
      oss << "  - " << b << "\n";
    }
  }

  oss << "Diagnostics (" << report.diagnostics.size() << "):\n";
  for (std::size_t i = 0; i < report.diagnostics.size(); ++i) {
    const auto& d = report.diagnostics[i];
    oss << "  [" << (i + 1) << "] " << get_sse_spec(d.code).canonical_code
        << " | " << stage_str(d.stage)
        << " | " << disposition_str(d.disposition)
        << " | target=" << d.target
        << " | " << d.formatted_message << "\n";
  }
  return oss.str();
}

}  // namespace s100
