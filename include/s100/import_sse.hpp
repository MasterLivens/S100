#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace s100 {

enum class SseCode : int {
  SSE101 = 101,
  SSE102 = 102,
  SSE103 = 103,
  SSE104 = 104,
  SSE105 = 105,
  SSE106 = 106,
  SSE107 = 107,
  SSE108 = 108,
  SSE109 = 109,
  SSE110 = 110,
  SSE111 = 111,
  /* 112 undefined in S-98 Appendix B Table B-1 */
  SSE113 = 113,
  SSE114 = 114,
  SSE115 = 115,
  /* 116 undefined in S-98 Appendix B Table B-1 */
  SSE117 = 117,
  SSE118 = 118,
  /* 119 undefined in S-98 Appendix B Table B-1 */
  SSE120 = 120,
  SSE121 = 121,
  SSE122 = 122,
  SSE123 = 123,
  /* 124 undefined in S-98 Appendix B Table B-1 */
  SSE125 = 125,
  SSE126 = 126,
  SSE127 = 127,
  SSE128 = 128,
  SSE129 = 129,
  SSE130 = 130,
  SSE131 = 131,
  SSE132 = 132,
  SSE133 = 133,
  SSE134 = 134,
  SSE135 = 135
};

enum class SseScope : std::uint8_t {
  EcdisClient = 1,
  DataServerOrSa = 2
};

enum class SseDisposition : std::uint8_t {
  RejectImport = 1,
  RejectResource = 2,
  PermanentNavWarning = 3,
  Warning = 4
};

enum class ImportStage : std::uint8_t {
  None = 0,
  Stage1_CatalogAndSaTrust = 1,
  Stage2_PermitAndClock = 2,
  Stage3_ResourceMultiSig = 3,
  Stage4_SchemaAndCatalogue = 4,
  Stage5_UpdateAndCurrency = 5
};

enum class ExchangeSetVerdict : std::uint8_t {
  Accepted = 1,
  ViewWithPermanentWarning = 2,
  Rejected = 3
};

struct SseSpec {
  SseCode code{SseCode::SSE101};
  const char* canonical_code{"SSE 101"};
  const char* message_template{""};
  SseScope scope{SseScope::EcdisClient};
  SseDisposition disposition{SseDisposition::RejectResource};
};

struct SseMessageContext {
  std::string name;               // <name> / <dataset name> / <dataset>
  std::string file_name;          // <file name>
  std::string catalogue;          // <catalogue>
  std::string catalogue_version;  // <catalogue version>
  std::string product;            // <product>
};

struct ExchangeSetTrustSpec {
  std::string id;
  bool sa_cert_available{true};
  bool sa_cert_valid_format{true};
  bool sa_or_dc_cert_expired{false};
  bool sa_root_anchored{true};
  bool cert_chain_valid{true};
  bool dc_cert_valid{true};
  bool ds_cert_available{true};
  bool catalog_sign_valid{true};
  bool permit_sign_valid{true};
  bool system_clock_valid{true};
};

struct PermitEntrySpec {
  std::string dataset_id;
  bool ds_permit_available{true};
  bool dataset_permit_available{true};
  bool crc_valid{true};
  bool decryption_key_valid{true};
  int subscription_days_remaining{365};  // < 0 => SSE 115; 0..30 => SSE 120
  bool stored_expired_permit{false};     // true => SSE 125 viewable with permanent warning
};

struct CatalogueImportSpec {
  std::string id;
  std::string product;
  std::string version;
  bool direct_sa_authenticated{true};  // false => SSE 129
  bool schema_valid{true};             // false => SSE 128
};

struct ResourceImportSpec {
  std::string id;
  std::string file_name;
  std::string product;
  bool is_support_file{false};
  std::size_t signature_count{1};           // 0 => SSE 103
  std::size_t valid_signature_count{1};     // < signature_count => SSE 109
  bool all_signatures_sa_anchored{true};    // false => SSE 132
  bool dc_cert_valid{true};                 // false => SSE 126
  bool schema_valid{true};                  // false => SSE 128
  bool required_catalogue_installed{true};  // false => SSE 131
  std::string required_catalogue_name;
  std::string required_catalogue_version;
  bool catalogue_version_compatible{true};  // false => SSE 133
  bool is_update{false};
  int installed_update_number{0};
  int update_number{0};                      // != installed + 1 => SSE 123
  bool missing_new_edition_or_reissue{false};  // true => SSE 127
  bool out_of_date_warning{false};             // true => SSE 130
};

struct ImportSseScenario {
  ExchangeSetTrustSpec exchange_set;
  std::vector<PermitEntrySpec> permits;
  std::vector<CatalogueImportSpec> catalogues;
  std::vector<ResourceImportSpec> resources;
};

struct ImportSseDiagnostic {
  ImportStage stage{ImportStage::Stage1_CatalogAndSaTrust};
  SseCode code{SseCode::SSE101};
  SseDisposition disposition{SseDisposition::RejectResource};
  std::string target;
  std::string formatted_message;
};

struct ImportSseReport {
  std::string exchange_set_id;
  ExchangeSetVerdict verdict{ExchangeSetVerdict::Accepted};
  ImportStage halted_at_stage{ImportStage::None};
  bool exchange_set_accepted{true};
  std::size_t accepted_count{0};
  std::size_t viewable_with_warning_count{0};
  std::size_t rejected_count{0};
  std::size_t permanent_warning_count{0};
  std::size_t warning_count{0};
  std::vector<std::string> permanent_warning_banners;
  std::vector<ImportSseDiagnostic> diagnostics;
};

// Complete 31-code S-98 Appendix B Table B-1 registry (ascending order, size == 31).
const std::vector<SseSpec>& all_sse_specs();

// Lookup by integer code; returns std::nullopt for undefined codes (112, 116, 119, 124, etc.).
std::optional<SseSpec> lookup_sse_spec(int code);
SseSpec get_sse_spec(SseCode code);

// Substitutes <name>, <dataset name>, <file name>, <dataset>, <catalogue>, <catalogue version>, <product>.
std::string format_sse_message(SseCode code, const SseMessageContext& ctx);

// Runs the 5-stage Figures 5-9 Exchange Set installation decision flow.
ImportSseReport evaluate_import_sse(const ImportSseScenario& scenario);

// Zero-dependency UTF-8 INI loader for [exchange_set], [permit], [catalogue], [resource].
bool parse_import_sse_spec_text(const std::string& text,
                                ImportSseScenario* out,
                                std::string* error = nullptr);
bool load_import_sse_spec_file(const std::filesystem::path& path,
                               ImportSseScenario* out,
                               std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-import-sse & CTest.
std::string format_import_sse_text(const ImportSseReport& report);

}  // namespace s100
