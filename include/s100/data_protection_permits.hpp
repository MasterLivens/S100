#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

using Aes128Block = std::array<std::uint8_t, 16>;

enum class PermitIssueSeverity : std::uint8_t {
  Invalid = 1,
  Blocked = 2,
  Warning = 3
};

enum class PermitVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Blocked = 3,
  Invalid = 4
};

enum class PermitEntryStatus : std::uint8_t {
  Valid = 1,
  ExpiringSoon = 2,
  Expired = 3,
  Blocked = 4,
  Invalid = 5
};

struct PermitEntryInput {
  std::string product_id;         // e.g. "S-101"
  std::string filename;           // No path separators allowed
  int edition_number{0};          // Optional (> 0 if has_edition_number)
  bool has_edition_number{false};
  std::string issue_date;         // Optional xs:date (YYYY-MM-DD[Z])
  std::string expiry_date;        // Required xs:date (YYYY-MM-DD[Z])
  std::string encrypted_key_hex;  // Required 32 uppercase hex (EK)
};

struct PermitFileInput {
  std::string file_id;
  std::string issue_date;         // Required xs:date
  std::string dataserver_name;    // Required
  std::string dataserver_id;      // Required
  std::string version;            // Required X.Y.Z
  std::string target_user_permit; // Required 46-char User Permit
  bool sign_file_present{true};
  bool sign_verified{true};
  std::vector<PermitEntryInput> entries;
};

struct CipherSelfCheckInput {
  std::string label;
  std::string key_hex;            // 32 hex
  std::string ciphertext_hex;     // >= 32 bytes (multiple of 16 bytes)
  std::string expected_plaintext_hex;
};

struct DataProtectionPermitsSpec {
  std::string hw_id_hex;          // 32 uppercase hex (128-bit HW_ID)
  std::string m_key_hex;          // 32 uppercase hex (128-bit M_KEY)
  std::string m_id;               // 6 ASCII alphanumeric
  std::string evaluation_date;    // Required xs:date (YYYY-MM-DD)
  int expiring_soon_days{30};     // Frozen default = 30 days (>= 0)
  std::vector<PermitFileInput> permit_files;
  std::vector<CipherSelfCheckInput> cipher_checks;
};

struct PermitAuditIssue {
  std::string scope_id;
  std::string code;
  PermitIssueSeverity severity{PermitIssueSeverity::Invalid};
  std::string detail;
};

struct EvaluatedPermitEntry {
  std::string file_id;
  std::string dataserver_id;
  std::string product_id;
  std::string filename;
  int edition_number{0};
  bool has_edition_number{false};
  std::string expiry_date;
  int days_until_expiry{0};
  std::string decrypted_dk_hex;   // 32 uppercase hex when decrypted
  PermitEntryStatus status{PermitEntryStatus::Valid};
  std::string detail;
};

struct DataProtectionPermitsReport {
  PermitVerdict verdict{PermitVerdict::Valid};
  std::string m_id;
  std::string generated_user_permit;
  bool user_permit_valid{false};
  bool cipher_checks_passed{true};
  std::size_t total_files{0};
  std::size_t total_entries{0};
  std::size_t valid_count{0};
  std::size_t expiring_soon_count{0};
  std::size_t expired_count{0};
  std::size_t blocked_count{0};
  std::size_t invalid_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t blocked_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<PermitAuditIssue> issues;
  std::vector<EvaluatedPermitEntry> entries;
};

// Pure C++17 S-100 Part 15 §15-6 crypto & §15-7.3 User Permit primitives:
Aes128Block aes128_encrypt_block(const Aes128Block& key, const Aes128Block& plaintext);
Aes128Block aes128_decrypt_block(const Aes128Block& key, const Aes128Block& ciphertext);

bool pkcs7_pad_16(const std::vector<std::uint8_t>& plaintext, std::vector<std::uint8_t>* out);
bool pkcs7_unpad_16(const std::vector<std::uint8_t>& padded, std::vector<std::uint8_t>* out);

// §15-6.2.4 Modified CBC: encrypt prepends random_prefix_block, decrypt discards first 16 bytes using any IV (e.g. 00..00)
bool s100_modified_cbc_encrypt(const Aes128Block& key,
                               const Aes128Block& iv,
                               const Aes128Block& random_prefix_block,
                               const std::vector<std::uint8_t>& plaintext,
                               std::vector<std::uint8_t>* out_ciphertext);
bool s100_modified_cbc_decrypt(const Aes128Block& key,
                               const std::vector<std::uint8_t>& ciphertext,
                               std::vector<std::uint8_t>* out_plaintext,
                               std::string* error = nullptr);

std::uint32_t ieee_crc32(std::string_view ascii_bytes);

bool generate_user_permit(const Aes128Block& m_key,
                          const Aes128Block& hw_id,
                          std::string_view m_id,
                          std::string* out_user_permit,
                          std::string* error = nullptr);
bool validate_and_decode_user_permit(std::string_view user_permit,
                                     const Aes128Block& m_key,
                                     Aes128Block* out_hw_id,
                                     std::string* out_m_id = nullptr,
                                     std::string* error = nullptr);

DataProtectionPermitsReport evaluate_data_protection_permits(const DataProtectionPermitsSpec& spec);

bool parse_data_protection_permits_ini(std::string_view text,
                                       DataProtectionPermitsSpec* out,
                                       std::string* error = nullptr);
bool load_data_protection_permits_spec(const std::filesystem::path& path,
                                       DataProtectionPermitsSpec* out,
                                       std::string* error = nullptr);

std::string format_data_protection_permits_text(const DataProtectionPermitsReport& report);

}  // namespace s100
