#include "s100/data_protection_permits.hpp"

#include <cstdio>
#include <string>
#include <vector>

#define CHECK(cond)                                                               \
  do {                                                                            \
    if (!(cond)) {                                                                \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__,     \
                   #cond);                                                        \
      return 1;                                                                   \
    }                                                                             \
  } while (0)

namespace {

s100::Aes128Block from_hex_blk(const char* hex) {
  s100::Aes128Block b{};
  for (int i = 0; i < 16; ++i) {
    unsigned int v = 0;
    std::sscanf(hex + i * 2, "%2x", &v);
    b[i] = static_cast<std::uint8_t>(v);
  }
  return b;
}

std::vector<std::uint8_t> from_hex_vec(const std::string& hex) {
  std::vector<std::uint8_t> out;
  out.reserve(hex.size() / 2);
  for (std::size_t i = 0; i < hex.size(); i += 2) {
    unsigned int v = 0;
    std::sscanf(hex.c_str() + i, "%2x", &v);
    out.push_back(static_cast<std::uint8_t>(v));
  }
  return out;
}

bool has_issue(const s100::DataProtectionPermitsReport& r, const char* code) {
  for (const auto& i : r.issues) {
    if (i.code == code) return true;
  }
  return false;
}

}  // namespace

int main() {
  // 1. FIPS-197 AES-128 single-block test vector
  {
    const auto k = from_hex_blk("000102030405060708090a0b0c0d0e0f");
    const auto p = from_hex_blk("00112233445566778899aabbccddeeff");
    const auto exp_c = from_hex_blk("69c4e0d86a7b0430d8cdb78070b4c55a");
    const auto c = s100::aes128_encrypt_block(k, p);
    CHECK(c == exp_c);
    const auto p2 = s100::aes128_decrypt_block(k, c);
    CHECK(p2 == p);
  }

  // 2. PKCS#7 boundary (16-byte plaintext -> 32-byte padded) & corrupted pad rejection
  {
    std::vector<std::uint8_t> p16(16, 0x42);
    std::vector<std::uint8_t> padded, unpadded;
    CHECK(s100::pkcs7_pad_16(p16, &padded));
    CHECK(padded.size() == 32);
    for (std::size_t i = 16; i < 32; ++i) CHECK(padded[i] == 0x10);
    CHECK(s100::pkcs7_unpad_16(padded, &unpadded));
    CHECK(unpadded == p16);

    padded[31] = 0x11;  // invalid pad > 16
    CHECK(!s100::pkcs7_unpad_16(padded, &unpadded));
    padded[31] = 0x04;
    padded[30] = 0x03;  // inconsistent pad byte
    CHECK(!s100::pkcs7_unpad_16(padded, &unpadded));
  }

  // 3. S-100 §15-6.2.5 official Modified CBC test vector + round-trip
  {
    const auto k = from_hex_blk("123456789abcdef0123456789abcdef0");
    const auto ct = from_hex_vec("ba45ee0602a629357ae3902c224dd9d5dd3b073b847f4d432871194397d9a603");
    const auto exp_pt = from_hex_vec("fedcba9876543210");
    std::vector<std::uint8_t> pt;
    std::string err;
    CHECK(s100::s100_modified_cbc_decrypt(k, ct, &pt, &err));
    CHECK(pt == exp_pt);

    const auto iv = from_hex_blk("11223344556677889900aabbccddeeff");
    const auto rnd = from_hex_blk("aabbccddeeff00112233445566778899");
    std::vector<std::uint8_t> ct2, pt2;
    CHECK(s100::s100_modified_cbc_encrypt(k, iv, rnd, exp_pt, &ct2));
    CHECK(s100::s100_modified_cbc_decrypt(k, ct2, &pt2, &err));
    CHECK(pt2 == exp_pt);
  }

  // 4. S-100 Table 15-4 official 46-char User Permit test vector + CRC tamper
  {
    const auto m_key = from_hex_blk("4D5A79677065774A7343705272664F72");
    const auto hw_id = from_hex_blk("40384B45B54596201114FE9904220101");
    std::string up, err;
    CHECK(s100::generate_user_permit(m_key, hw_id, "859868", &up, &err));
    CHECK(up == "AD1DAD797C966EC9F6A55B66ED98281599B3C7B1859868");

    s100::Aes128Block dec_hw{};
    std::string dec_mid;
    CHECK(s100::validate_and_decode_user_permit(up, m_key, &dec_hw, &dec_mid, &err));
    CHECK(dec_hw == hw_id);
    CHECK(dec_mid == "859868");

    std::string tampered = up;
    tampered[32] = (tampered[32] == '9') ? '8' : '9';
    CHECK(!s100::validate_and_decode_user_permit(tampered, m_key, &dec_hw, &dec_mid, &err));
    CHECK(err == "InvalidUserPermitCrc");
  }

  // 5. PERMIT.XML evaluation: Valid, ExpiringSoon, Expired, Unauthenticated .SIGN,
  //    UserPermitMismatch, DuplicatePermitConflict, EK->DK decryption
  {
    const std::string m_key_hex = "4D5A79677065774A7343705272664F72";
    const std::string hw_id_hex = "40384B45B54596201114FE9904220101";
    const std::string up = "AD1DAD797C966EC9F6A55B66ED98281599B3C7B1859868";
    const auto hw_blk = from_hex_blk(hw_id_hex.c_str());
    const auto dk_blk = from_hex_blk("0123456789ABCDEF0123456789ABCDEF");
    const auto ek_blk = s100::aes128_encrypt_block(hw_blk, dk_blk);
    char ek_hex[33];
    for (int i = 0; i < 16; ++i) std::snprintf(ek_hex + i * 2, 3, "%02X", ek_blk[i]);

    // 5a. Valid + ExpiringSoon -> Warning verdict
    s100::DataProtectionPermitsSpec spec;
    spec.hw_id_hex = hw_id_hex;
    spec.m_key_hex = m_key_hex;
    spec.m_id = "859868";
    spec.evaluation_date = "2026-12-24";
    spec.expiring_soon_days = 30;
    spec.cipher_checks.push_back({
        "s100_15_6_2_5",
        "123456789abcdef0123456789abcdef0",
        "ba45ee0602a629357ae3902c224dd9d5dd3b073b847f4d432871194397d9a603",
        "fedcba9876543210"});

    s100::PermitFileInput pf1;
    pf1.file_id = "ds_a";
    pf1.issue_date = "2026-01-01";
    pf1.dataserver_name = "HO DataServer A";
    pf1.dataserver_id = "DSA";
    pf1.version = "1.0.0";
    pf1.target_user_permit = up;
    pf1.entries.push_back({"S-101", "101AA00DS0008.000", 1, true, "2026-01-01", "2027-06-30", ek_hex});
    pf1.entries.push_back({"S-101", "101AA00DS0009.000", 1, true, "2026-01-01", "2027-01-10", ek_hex});
    spec.permit_files.push_back(pf1);

    const auto r1 = s100::evaluate_data_protection_permits(spec);
    CHECK(r1.verdict == s100::PermitVerdict::Warning);
    CHECK(r1.user_permit_valid);
    CHECK(r1.cipher_checks_passed);
    CHECK(r1.valid_count == 1);
    CHECK(r1.expiring_soon_count == 1);
    CHECK(r1.entries[0].decrypted_dk_hex == "0123456789ABCDEF0123456789ABCDEF");
    CHECK(has_issue(r1, "ExpiringSoon"));

    // 5b. Expired + Unauthenticated .SIGN -> Blocked verdict
    s100::PermitFileInput pf2 = pf1;
    pf2.file_id = "ds_b";
    pf2.sign_verified = false;
    pf2.entries = {{"S-104", "104AA00DS0001.h5", 1, true, "2026-01-01", "2027-06-30", ek_hex}};
    spec.permit_files[0].entries.push_back({"S-102", "102AA00DS0001.h5", 1, true, "2026-01-01", "2026-12-01", ek_hex});
    spec.permit_files.push_back(pf2);

    const auto r2 = s100::evaluate_data_protection_permits(spec);
    CHECK(r2.verdict == s100::PermitVerdict::Blocked);
    CHECK(r2.expired_count == 1);
    CHECK(r2.blocked_count == 1);
    CHECK(has_issue(r2, "PermitExpired"));
    CHECK(has_issue(r2, "UnauthenticatedPermitFile"));

    // 5c. DuplicatePermitConflict across dataservers -> Invalid verdict
    s100::PermitFileInput pf3 = pf1;
    pf3.file_id = "ds_c";
    pf3.dataserver_id = "DSC";
    pf3.entries = {{"S-101", "101AA00DS0008.000", 1, true, "2026-01-01", "2027-06-30",
                    "00000000000000000000000000000000"}};
    spec.permit_files.push_back(pf3);
    const auto r3 = s100::evaluate_data_protection_permits(spec);
    CHECK(r3.verdict == s100::PermitVerdict::Invalid);
    CHECK(has_issue(r3, "DuplicatePermitConflict"));

    const std::string txt = s100::format_data_protection_permits_text(r1);
    CHECK(txt.find("verdict=WARNING") != std::string::npos);
    CHECK(txt.find("AD1DAD797C966EC9F6A55B66ED98281599B3C7B1859868") != std::string::npos);
  }

  // 6. INI valid & invalid paths
  {
    const std::string ini = R"(
[station]
hw_id = 40384B45B54596201114FE9904220101
m_key = 4D5A79677065774A7343705272664F72
m_id = 859868
evaluation_date = 2026-12-24
expiring_soon_days = 30

[cipher_check.s100_vec]
key_hex = 123456789abcdef0123456789abcdef0
ciphertext_hex = ba45ee0602a629357ae3902c224dd9d5dd3b073b847f4d432871194397d9a603
expected_plaintext_hex = fedcba9876543210

[permit_file.ho1]
issue_date = 2026-01-01
dataserver_name = HO Primary
dataserver_id = HO1
version = 1.0.0
target_user_permit = AD1DAD797C966EC9F6A55B66ED98281599B3C7B1859868
sign_file_present = true
sign_verified = true

[permit.p1]
file = ho1
product_id = S-101
filename = 101AA00DS0008.000
edition_number = 1
expiry_date = 2027-06-30
encrypted_key_hex = 00112233445566778899AABBCCDDEEFF
)";
    s100::DataProtectionPermitsSpec spec;
    std::string err;
    CHECK(s100::parse_data_protection_permits_ini(ini, &spec, &err));
    const auto r = s100::evaluate_data_protection_permits(spec);
    CHECK(r.verdict == s100::PermitVerdict::Valid);
    CHECK(r.valid_count == 1);

    CHECK(!s100::parse_data_protection_permits_ini("[bogus.x]\na=1\n", &spec, &err));
    CHECK(!s100::parse_data_protection_permits_ini("[station]\nhw_id=AA\n[permit.p1]\nfile=missing\n", &spec, &err));
    CHECK(!s100::load_data_protection_permits_spec("/nonexistent/permit_spec.ini", &spec, &err));
  }

  std::printf("s100_data_protection_permits: ALL CHECKS PASSED\n");
  return 0;
}
