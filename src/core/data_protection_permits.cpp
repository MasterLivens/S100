#include "s100/data_protection_permits.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <tuple>
#include <utility>

namespace s100 {
namespace {

constexpr std::array<std::uint8_t, 256> kSbox = {
    0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,
    0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,
    0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,
    0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,
    0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,
    0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,
    0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,
    0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,
    0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,
    0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,
    0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,
    0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,
    0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,
    0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,
    0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,
    0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16
};

constexpr std::array<std::uint8_t, 256> kInvSbox = {
    0x52,0x09,0x6a,0xd5,0x30,0x36,0xa5,0x38,0xbf,0x40,0xa3,0x9e,0x81,0xf3,0xd7,0xfb,
    0x7c,0xe3,0x39,0x82,0x9b,0x2f,0xff,0x87,0x34,0x8e,0x43,0x44,0xc4,0xde,0xe9,0xcb,
    0x54,0x7b,0x94,0x32,0xa6,0xc2,0x23,0x3d,0xee,0x4c,0x95,0x0b,0x42,0xfa,0xc3,0x4e,
    0x08,0x2e,0xa1,0x66,0x28,0xd9,0x24,0xb2,0x76,0x5b,0xa2,0x49,0x6d,0x8b,0xd1,0x25,
    0x72,0xf8,0xf6,0x64,0x86,0x68,0x98,0x16,0xd4,0xa4,0x5c,0xcc,0x5d,0x65,0xb6,0x92,
    0x6c,0x70,0x48,0x50,0xfd,0xed,0xb9,0xda,0x5e,0x15,0x46,0x57,0xa7,0x8d,0x9d,0x84,
    0x90,0xd8,0xab,0x00,0x8c,0xbc,0xd3,0x0a,0xf7,0xe4,0x58,0x05,0xb8,0xb3,0x45,0x06,
    0xd0,0x2c,0x1e,0x8f,0xca,0x3f,0x0f,0x02,0xc1,0xaf,0xbd,0x03,0x01,0x13,0x8a,0x6b,
    0x3a,0x91,0x11,0x41,0x4f,0x67,0xdc,0xea,0x97,0xf2,0xcf,0xce,0xf0,0xb4,0xe6,0x73,
    0x96,0xac,0x74,0x22,0xe7,0xad,0x35,0x85,0xe2,0xf9,0x37,0xe8,0x1c,0x75,0xdf,0x6e,
    0x47,0xf1,0x1a,0x71,0x1d,0x29,0xc5,0x89,0x6f,0xb7,0x62,0x0e,0xaa,0x18,0xbe,0x1b,
    0xfc,0x56,0x3e,0x4b,0xc6,0xd2,0x79,0x20,0x9a,0xdb,0xc0,0xfe,0x78,0xcd,0x5a,0xf4,
    0x1f,0xdd,0xa8,0x33,0x88,0x07,0xc7,0x31,0xb1,0x12,0x10,0x59,0x27,0x80,0xec,0x5f,
    0x60,0x51,0x7f,0xa9,0x19,0xb5,0x4a,0x0d,0x2d,0xe5,0x7a,0x9f,0x93,0xc9,0x9c,0xef,
    0xa0,0xe0,0x3b,0x4d,0xae,0x2a,0xf5,0xb0,0xc8,0xeb,0xbb,0x3c,0x83,0x53,0x99,0x61,
    0x17,0x2b,0x04,0x7e,0xba,0x77,0xd6,0x26,0xe1,0x69,0x14,0x63,0x55,0x21,0x0c,0x7d
};

constexpr std::array<std::uint8_t, 10> kRcon = {
    0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1b, 0x36
};

std::uint8_t xtime(std::uint8_t x) {
  return static_cast<std::uint8_t>((x << 1) ^ ((x & 0x80) ? 0x1b : 0x00));
}

std::uint8_t gmul(std::uint8_t a, std::uint8_t b) {
  std::uint8_t p = 0;
  for (int i = 0; i < 8; ++i) {
    if (b & 1) p ^= a;
    a = xtime(a);
    b >>= 1;
  }
  return p;
}

std::array<std::uint8_t, 176> aes128_expand_key(const Aes128Block& key) {
  std::array<std::uint8_t, 176> rk{};
  std::copy(key.begin(), key.end(), rk.begin());
  for (std::size_t i = 4; i < 44; ++i) {
    std::uint8_t t[4] = {rk[(i - 1) * 4 + 0], rk[(i - 1) * 4 + 1],
                         rk[(i - 1) * 4 + 2], rk[(i - 1) * 4 + 3]};
    if (i % 4 == 0) {
      const std::uint8_t tmp = t[0];
      t[0] = kSbox[t[1]] ^ kRcon[i / 4 - 1];
      t[1] = kSbox[t[2]];
      t[2] = kSbox[t[3]];
      t[3] = kSbox[tmp];
    }
    for (int j = 0; j < 4; ++j) {
      rk[i * 4 + j] = rk[(i - 4) * 4 + j] ^ t[j];
    }
  }
  return rk;
}

void add_round_key(Aes128Block& s, const std::array<std::uint8_t, 176>& rk, int round) {
  for (int i = 0; i < 16; ++i) s[i] ^= rk[round * 16 + i];
}

void shift_rows(Aes128Block& s) {
  std::uint8_t t;
  t = s[1]; s[1] = s[5]; s[5] = s[9]; s[9] = s[13]; s[13] = t;
  std::swap(s[2], s[10]); std::swap(s[6], s[14]);
  t = s[15]; s[15] = s[11]; s[11] = s[7]; s[7] = s[3]; s[3] = t;
}

void inv_shift_rows(Aes128Block& s) {
  std::uint8_t t;
  t = s[13]; s[13] = s[9]; s[9] = s[5]; s[5] = s[1]; s[1] = t;
  std::swap(s[2], s[10]); std::swap(s[6], s[14]);
  t = s[3]; s[3] = s[7]; s[7] = s[11]; s[11] = s[15]; s[15] = t;
}

void mix_columns(Aes128Block& s) {
  for (int c = 0; c < 4; ++c) {
    const std::uint8_t a0 = s[c * 4 + 0], a1 = s[c * 4 + 1],
                       a2 = s[c * 4 + 2], a3 = s[c * 4 + 3];
    s[c * 4 + 0] = gmul(a0, 2) ^ gmul(a1, 3) ^ a2 ^ a3;
    s[c * 4 + 1] = a0 ^ gmul(a1, 2) ^ gmul(a2, 3) ^ a3;
    s[c * 4 + 2] = a0 ^ a1 ^ gmul(a2, 2) ^ gmul(a3, 3);
    s[c * 4 + 3] = gmul(a0, 3) ^ a1 ^ a2 ^ gmul(a3, 2);
  }
}

void inv_mix_columns(Aes128Block& s) {
  for (int c = 0; c < 4; ++c) {
    const std::uint8_t a0 = s[c * 4 + 0], a1 = s[c * 4 + 1],
                       a2 = s[c * 4 + 2], a3 = s[c * 4 + 3];
    s[c * 4 + 0] = gmul(a0, 14) ^ gmul(a1, 11) ^ gmul(a2, 13) ^ gmul(a3, 9);
    s[c * 4 + 1] = gmul(a0, 9) ^ gmul(a1, 14) ^ gmul(a2, 11) ^ gmul(a3, 13);
    s[c * 4 + 2] = gmul(a0, 13) ^ gmul(a1, 9) ^ gmul(a2, 14) ^ gmul(a3, 11);
    s[c * 4 + 3] = gmul(a0, 11) ^ gmul(a1, 13) ^ gmul(a2, 9) ^ gmul(a3, 14);
  }
}

std::string trim_copy(std::string_view s) {
  std::size_t a = 0;
  while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  std::size_t b = s.size();
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return std::string(s.substr(a, b - a));
}

std::string bytes_to_upper_hex(const std::uint8_t* data, std::size_t n) {
  static constexpr char kHex[] = "0123456789ABCDEF";
  std::string out;
  out.reserve(n * 2);
  for (std::size_t i = 0; i < n; ++i) {
    out.push_back(kHex[(data[i] >> 4) & 0x0F]);
    out.push_back(kHex[data[i] & 0x0F]);
  }
  return out;
}

int hex_nibble(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

bool hex_to_bytes(std::string_view hex, std::vector<std::uint8_t>* out,
                  bool require_upper = false) {
  if (hex.size() % 2 != 0) return false;
  out->clear();
  out->reserve(hex.size() / 2);
  for (std::size_t i = 0; i < hex.size(); i += 2) {
    if (require_upper && ((hex[i] >= 'a' && hex[i] <= 'f') ||
                          (hex[i + 1] >= 'a' && hex[i + 1] <= 'f'))) {
      return false;
    }
    const int hi = hex_nibble(hex[i]);
    const int lo = hex_nibble(hex[i + 1]);
    if (hi < 0 || lo < 0) return false;
    out->push_back(static_cast<std::uint8_t>((hi << 4) | lo));
  }
  return true;
}

bool hex_to_block(std::string_view hex, Aes128Block* out, bool require_upper = false) {
  if (hex.size() != 32) return false;
  std::vector<std::uint8_t> bytes;
  if (!hex_to_bytes(hex, &bytes, require_upper) || bytes.size() != 16) return false;
  std::copy(bytes.begin(), bytes.end(), out->begin());
  return true;
}

// Civil days from 1970-01-01 (Howard Hinnant algorithm)
bool parse_xs_date_days(std::string_view s, int* out_days) {
  if (s.size() == 11 && (s[10] == 'Z' || s[10] == 'z')) {
    s = s.substr(0, 10);
  }
  if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
  for (int idx : {0, 1, 2, 3, 5, 6, 8, 9}) {
    if (!std::isdigit(static_cast<unsigned char>(s[idx]))) return false;
  }
  const int y = std::stoi(std::string(s.substr(0, 4)));
  const int m = std::stoi(std::string(s.substr(5, 2)));
  const int d = std::stoi(std::string(s.substr(8, 2)));
  if (m < 1 || m > 12 || d < 1 || d > 31) return false;
  static constexpr int kDim[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
  const bool leap = (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0));
  const int max_d = kDim[m - 1] + (m == 2 && leap ? 1 : 0);
  if (d > max_d) return false;
  int yr = y - (m <= 2 ? 1 : 0);
  const int era = (yr >= 0 ? yr : yr - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(yr - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + static_cast<unsigned>(d) - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  *out_days = era * 146097 + static_cast<int>(doe) - 719468;
  return true;
}

bool is_valid_semver(std::string_view v) {
  std::size_t p1 = v.find('.');
  if (p1 == std::string_view::npos || p1 == 0) return false;
  std::size_t p2 = v.find('.', p1 + 1);
  if (p2 == std::string_view::npos || p2 == p1 + 1 || p2 + 1 >= v.size()) return false;
  if (v.find('.', p2 + 1) != std::string_view::npos) return false;
  auto all_dig = [](std::string_view x) {
    for (char c : x) if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    return !x.empty();
  };
  return all_dig(v.substr(0, p1)) &&
         all_dig(v.substr(p1 + 1, p2 - p1 - 1)) &&
         all_dig(v.substr(p2 + 1));
}

bool is_valid_m_id(std::string_view m_id) {
  if (m_id.size() != 6) return false;
  for (char c : m_id) {
    if (!std::isalnum(static_cast<unsigned char>(c))) return false;
  }
  return true;
}

bool parse_int_strict(std::string_view sv, int* out) {
  const std::string t = trim_copy(sv);
  if (t.empty()) return false;
  std::size_t idx = 0;
  try {
    const long long v = std::stoll(t, &idx, 10);
    if (idx != t.size()) return false;
    *out = static_cast<int>(v);
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_bool_strict(std::string_view sv, bool* out) {
  std::string t = trim_copy(sv);
  std::transform(t.begin(), t.end(), t.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  if (t == "true" || t == "1" || t == "yes") { *out = true; return true; }
  if (t == "false" || t == "0" || t == "no") { *out = false; return true; }
  return false;
}

const char* verdict_str(PermitVerdict v) {
  switch (v) {
    case PermitVerdict::Valid: return "VALID";
    case PermitVerdict::Warning: return "WARNING";
    case PermitVerdict::Blocked: return "BLOCKED";
    case PermitVerdict::Invalid: return "INVALID";
  }
  return "VALID";
}

const char* status_str(PermitEntryStatus s) {
  switch (s) {
    case PermitEntryStatus::Valid: return "VALID";
    case PermitEntryStatus::ExpiringSoon: return "EXPIRING_SOON";
    case PermitEntryStatus::Expired: return "EXPIRED";
    case PermitEntryStatus::Blocked: return "BLOCKED";
    case PermitEntryStatus::Invalid: return "INVALID";
  }
  return "VALID";
}

}  // namespace

Aes128Block aes128_encrypt_block(const Aes128Block& key, const Aes128Block& plaintext) {
  const auto rk = aes128_expand_key(key);
  Aes128Block s = plaintext;
  add_round_key(s, rk, 0);
  for (int r = 1; r <= 9; ++r) {
    for (auto& b : s) b = kSbox[b];
    shift_rows(s);
    mix_columns(s);
    add_round_key(s, rk, r);
  }
  for (auto& b : s) b = kSbox[b];
  shift_rows(s);
  add_round_key(s, rk, 10);
  return s;
}

Aes128Block aes128_decrypt_block(const Aes128Block& key, const Aes128Block& ciphertext) {
  const auto rk = aes128_expand_key(key);
  Aes128Block s = ciphertext;
  add_round_key(s, rk, 10);
  for (int r = 9; r >= 1; --r) {
    inv_shift_rows(s);
    for (auto& b : s) b = kInvSbox[b];
    add_round_key(s, rk, r);
    inv_mix_columns(s);
  }
  inv_shift_rows(s);
  for (auto& b : s) b = kInvSbox[b];
  add_round_key(s, rk, 0);
  return s;
}

bool pkcs7_pad_16(const std::vector<std::uint8_t>& plaintext, std::vector<std::uint8_t>* out) {
  if (!out) return false;
  const std::uint8_t pad = static_cast<std::uint8_t>(16 - (plaintext.size() % 16));
  *out = plaintext;
  out->insert(out->end(), pad, pad);
  return true;
}

bool pkcs7_unpad_16(const std::vector<std::uint8_t>& padded, std::vector<std::uint8_t>* out) {
  if (!out || padded.empty() || padded.size() % 16 != 0) return false;
  const std::uint8_t pad = padded.back();
  if (pad < 1 || pad > 16 || pad > padded.size()) return false;
  for (std::size_t i = padded.size() - pad; i < padded.size(); ++i) {
    if (padded[i] != pad) return false;
  }
  out->assign(padded.begin(), padded.end() - pad);
  return true;
}

bool s100_modified_cbc_encrypt(const Aes128Block& key,
                               const Aes128Block& iv,
                               const Aes128Block& random_prefix_block,
                               const std::vector<std::uint8_t>& plaintext,
                               std::vector<std::uint8_t>* out_ciphertext) {
  if (!out_ciphertext) return false;
  std::vector<std::uint8_t> combined;
  combined.reserve(16 + plaintext.size() + 16);
  combined.insert(combined.end(), random_prefix_block.begin(), random_prefix_block.end());
  combined.insert(combined.end(), plaintext.begin(), plaintext.end());

  std::vector<std::uint8_t> padded;
  if (!pkcs7_pad_16(combined, &padded)) return false;

  out_ciphertext->clear();
  out_ciphertext->reserve(padded.size());
  Aes128Block prev = iv;
  for (std::size_t off = 0; off < padded.size(); off += 16) {
    Aes128Block blk{};
    for (int i = 0; i < 16; ++i) blk[i] = padded[off + i] ^ prev[i];
    const Aes128Block enc = aes128_encrypt_block(key, blk);
    out_ciphertext->insert(out_ciphertext->end(), enc.begin(), enc.end());
    prev = enc;
  }
  return true;
}

bool s100_modified_cbc_decrypt(const Aes128Block& key,
                               const std::vector<std::uint8_t>& ciphertext,
                               std::vector<std::uint8_t>* out_plaintext,
                               std::string* error) {
  if (!out_plaintext) return false;
  if (ciphertext.size() < 32 || ciphertext.size() % 16 != 0) {
    if (error) *error = "ciphertext must be >= 32 bytes and a multiple of 16";
    return false;
  }
  std::vector<std::uint8_t> decrypted;
  decrypted.reserve(ciphertext.size());
  Aes128Block prev{};  // All-zero IV per §15-6.2.4
  for (std::size_t off = 0; off < ciphertext.size(); off += 16) {
    Aes128Block cblk{};
    std::copy_n(ciphertext.begin() + off, 16, cblk.begin());
    const Aes128Block pblk = aes128_decrypt_block(key, cblk);
    for (int i = 0; i < 16; ++i) decrypted.push_back(pblk[i] ^ prev[i]);
    prev = cblk;
  }
  std::vector<std::uint8_t> unpadded;
  if (!pkcs7_unpad_16(decrypted, &unpadded)) {
    if (error) *error = "InvalidPkcs7Padding";
    return false;
  }
  if (unpadded.size() < 16) {
    if (error) *error = "decrypted payload shorter than 16-byte prefix block";
    return false;
  }
  out_plaintext->assign(unpadded.begin() + 16, unpadded.end());
  return true;
}

std::uint32_t ieee_crc32(std::string_view ascii_bytes) {
  std::uint32_t crc = 0xFFFFFFFFu;
  for (unsigned char b : ascii_bytes) {
    crc ^= b;
    for (int i = 0; i < 8; ++i) {
      crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
    }
  }
  return crc ^ 0xFFFFFFFFu;
}

bool generate_user_permit(const Aes128Block& m_key,
                          const Aes128Block& hw_id,
                          std::string_view m_id,
                          std::string* out_user_permit,
                          std::string* error) {
  if (!out_user_permit) return false;
  if (!is_valid_m_id(m_id)) {
    if (error) *error = "M_ID must be 6 ASCII alphanumeric characters";
    return false;
  }
  const Aes128Block enc = aes128_encrypt_block(m_key, hw_id);
  const std::string enc_hex = bytes_to_upper_hex(enc.data(), enc.size());
  const std::uint32_t crc = ieee_crc32(enc_hex);
  char crc_buf[16];
  std::snprintf(crc_buf, sizeof(crc_buf), "%08X", crc);
  *out_user_permit = enc_hex + crc_buf + std::string(m_id);
  return true;
}

bool validate_and_decode_user_permit(std::string_view user_permit,
                                     const Aes128Block& m_key,
                                     Aes128Block* out_hw_id,
                                     std::string* out_m_id,
                                     std::string* error) {
  if (user_permit.size() != 46) {
    if (error) *error = "InvalidUserPermitFormat: length must be 46";
    return false;
  }
  const std::string_view enc_hex = user_permit.substr(0, 32);
  const std::string_view crc_hex = user_permit.substr(32, 8);
  const std::string_view mid = user_permit.substr(40, 6);
  Aes128Block enc_blk{};
  if (!hex_to_block(enc_hex, &enc_blk, true)) {
    if (error) *error = "InvalidUserPermitFormat: first 32 chars must be uppercase hex";
    return false;
  }
  for (char c : crc_hex) {
    if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'))) {
      if (error) *error = "InvalidUserPermitFormat: CRC32 must be 8 uppercase hex";
      return false;
    }
  }
  if (!is_valid_m_id(mid)) {
    if (error) *error = "InvalidUserPermitFormat: M_ID must be 6 ASCII alphanumeric";
    return false;
  }
  const std::uint32_t expected_crc = ieee_crc32(enc_hex);
  char expected_buf[16];
  std::snprintf(expected_buf, sizeof(expected_buf), "%08X", expected_crc);
  if (crc_hex != std::string_view(expected_buf, 8)) {
    if (error) *error = "InvalidUserPermitCrc";
    return false;
  }
  if (out_hw_id) *out_hw_id = aes128_decrypt_block(m_key, enc_blk);
  if (out_m_id) *out_m_id = std::string(mid);
  return true;
}

DataProtectionPermitsReport evaluate_data_protection_permits(const DataProtectionPermitsSpec& spec) {
  DataProtectionPermitsReport report;
  report.m_id = spec.m_id;
  report.total_files = spec.permit_files.size();

  auto add_issue = [&report](const std::string& scope, const std::string& code,
                             PermitIssueSeverity sev, const std::string& detail) {
    report.issues.push_back(PermitAuditIssue{scope, code, sev, detail});
    if (sev == PermitIssueSeverity::Invalid) ++report.invalid_issue_count;
    else if (sev == PermitIssueSeverity::Blocked) ++report.blocked_issue_count;
    else ++report.warning_issue_count;
  };

  Aes128Block hw_id{}, m_key{};
  const bool hw_ok = hex_to_block(spec.hw_id_hex, &hw_id, true);
  const bool mk_ok = hex_to_block(spec.m_key_hex, &m_key, true);
  int eval_days = 0;
  const bool eval_date_ok = parse_xs_date_days(spec.evaluation_date, &eval_days);
  if (!eval_date_ok) {
    add_issue("station", "InvalidPermitHeader", PermitIssueSeverity::Invalid,
              "Invalid station evaluation_date");
  }
  if (hw_ok && mk_ok) {
    std::string up_err;
    if (generate_user_permit(m_key, hw_id, spec.m_id, &report.generated_user_permit, &up_err)) {
      report.user_permit_valid = true;
    } else {
      add_issue("station", "InvalidUserPermitFormat", PermitIssueSeverity::Invalid, up_err);
    }
  } else {
    add_issue("station", "InvalidUserPermitFormat", PermitIssueSeverity::Invalid,
              "Station hw_id_hex and m_key_hex must be 32 uppercase hex");
  }

  // Cipher self-checks
  for (const auto& cc : spec.cipher_checks) {
    Aes128Block ck{};
    std::vector<std::uint8_t> ct, exp_pt, dec_pt;
    std::string derr;
    if (!hex_to_block(cc.key_hex, &ck, false) ||
        !hex_to_bytes(cc.ciphertext_hex, &ct, false) ||
        !hex_to_bytes(cc.expected_plaintext_hex, &exp_pt, false)) {
      report.cipher_checks_passed = false;
      add_issue(cc.label, "CipherSelfCheckFailed", PermitIssueSeverity::Invalid,
                "Invalid hex in cipher self-check");
    } else if (!s100_modified_cbc_decrypt(ck, ct, &dec_pt, &derr)) {
      report.cipher_checks_passed = false;
      add_issue(cc.label, derr == "InvalidPkcs7Padding" ? "InvalidPkcs7Padding" : "CipherSelfCheckFailed",
                PermitIssueSeverity::Invalid, derr);
    } else if (dec_pt != exp_pt) {
      report.cipher_checks_passed = false;
      add_issue(cc.label, "CipherSelfCheckFailed", PermitIssueSeverity::Invalid,
                "Decrypted plaintext mismatch");
    }
  }

  // Track (product_id, filename, edition) -> decrypted DK for cross-dataserver conflict check
  std::map<std::tuple<std::string, std::string, int>, std::string> seen_dk;

  for (const auto& pf : spec.permit_files) {
    int file_issue_days = 0;
    const bool hdr_ok = parse_xs_date_days(pf.issue_date, &file_issue_days) &&
                        !trim_copy(pf.dataserver_name).empty() &&
                        !trim_copy(pf.dataserver_id).empty() &&
                        is_valid_semver(pf.version);
    if (!hdr_ok) {
      add_issue(pf.file_id, "InvalidPermitHeader", PermitIssueSeverity::Invalid,
                "Invalid PERMIT.XML header fields");
    }

    bool target_up_ok = false;
    if (mk_ok) {
      std::string up_err;
      Aes128Block tmp_hw{};
      if (!validate_and_decode_user_permit(pf.target_user_permit, m_key, &tmp_hw, nullptr, &up_err)) {
        const std::string code = (up_err == "InvalidUserPermitCrc") ? "InvalidUserPermitCrc" : "InvalidUserPermitFormat";
        add_issue(pf.file_id, code, PermitIssueSeverity::Invalid, up_err);
      } else if (report.user_permit_valid && pf.target_user_permit != report.generated_user_permit) {
        add_issue(pf.file_id, "UserPermitMismatch", PermitIssueSeverity::Invalid,
                  "PERMIT.XML target_user_permit does not match this station");
      } else {
        target_up_ok = true;
      }
    }

    const bool sign_ok = pf.sign_file_present && pf.sign_verified;
    if (!sign_ok) {
      add_issue(pf.file_id, "UnauthenticatedPermitFile", PermitIssueSeverity::Blocked,
                "Missing or unverified .SIGN file for PERMIT.XML");
    }

    for (const auto& pe : pf.entries) {
      ++report.total_entries;
      EvaluatedPermitEntry ev;
      ev.file_id = pf.file_id;
      ev.dataserver_id = pf.dataserver_id;
      ev.product_id = pe.product_id;
      ev.filename = pe.filename;
      ev.edition_number = pe.edition_number;
      ev.has_edition_number = pe.has_edition_number;
      ev.expiry_date = pe.expiry_date;

      bool entry_invalid = !hdr_ok || !target_up_ok;
      if (trim_copy(pe.filename).empty() ||
          pe.filename.find('/') != std::string::npos ||
          pe.filename.find('\\') != std::string::npos ||
          pe.filename.find("..") != std::string::npos) {
        entry_invalid = true;
        add_issue(pf.file_id + ":" + pe.filename, "InvalidPermitFilename",
                  PermitIssueSeverity::Invalid, "Permit filename empty or contains path traversal");
      }
      if (pe.has_edition_number && pe.edition_number <= 0) {
        entry_invalid = true;
        add_issue(pf.file_id + ":" + pe.filename, "InvalidPermitHeader",
                  PermitIssueSeverity::Invalid, "edition_number must be > 0");
      }

      Aes128Block ek_blk{};
      const bool ek_ok = hex_to_block(pe.encrypted_key_hex, &ek_blk, true);
      if (!ek_ok) {
        entry_invalid = true;
        add_issue(pf.file_id + ":" + pe.filename, "InvalidEncryptedKey",
                  PermitIssueSeverity::Invalid, "encrypted_key_hex must be 32 uppercase hex");
      } else if (hw_ok) {
        const Aes128Block dk_blk = aes128_decrypt_block(hw_id, ek_blk);
        ev.decrypted_dk_hex = bytes_to_upper_hex(dk_blk.data(), dk_blk.size());
      }

      int exp_days = 0;
      const bool exp_ok = parse_xs_date_days(pe.expiry_date, &exp_days);
      int iss_days = 0;
      const bool has_iss = !pe.issue_date.empty();
      const bool iss_ok = !has_iss || parse_xs_date_days(pe.issue_date, &iss_days);
      if (!exp_ok || !iss_ok) {
        entry_invalid = true;
        add_issue(pf.file_id + ":" + pe.filename, "InvalidPermitHeader",
                  PermitIssueSeverity::Invalid, "Invalid permit expiry_date or issue_date");
      }

      // Cross-dataserver duplicate permit conflict check
      if (!ev.decrypted_dk_hex.empty()) {
        const auto key = std::make_tuple(pe.product_id, pe.filename, pe.has_edition_number ? pe.edition_number : 0);
        auto it = seen_dk.find(key);
        if (it == seen_dk.end()) {
          seen_dk[key] = ev.decrypted_dk_hex;
        } else if (it->second != ev.decrypted_dk_hex) {
          entry_invalid = true;
          add_issue(pf.file_id + ":" + pe.filename, "DuplicatePermitConflict",
                    PermitIssueSeverity::Invalid, "Conflicting decrypted DK for same dataset permit");
        }
      }

      if (exp_ok && eval_date_ok) {
        ev.days_until_expiry = exp_days - eval_days;
      }

      if (entry_invalid) {
        ev.status = PermitEntryStatus::Invalid;
        ev.detail = "Invalid permit";
        ++report.invalid_count;
      } else if (!sign_ok) {
        ev.status = PermitEntryStatus::Blocked;
        ev.detail = "Unauthenticated .SIGN";
        ++report.blocked_count;
      } else if ((eval_date_ok && eval_days > exp_days) || (has_iss && iss_days > exp_days)) {
        ev.status = PermitEntryStatus::Expired;
        ev.detail = "Expired";
        ++report.expired_count;
        add_issue(pf.file_id + ":" + pe.filename, "PermitExpired",
                  PermitIssueSeverity::Blocked, "Permit expired on " + pe.expiry_date);
      } else if (ev.days_until_expiry >= 0 && ev.days_until_expiry <= spec.expiring_soon_days) {
        ev.status = PermitEntryStatus::ExpiringSoon;
        ev.detail = "Expiring in " + std::to_string(ev.days_until_expiry) + "d";
        ++report.expiring_soon_count;
        add_issue(pf.file_id + ":" + pe.filename, "ExpiringSoon",
                  PermitIssueSeverity::Warning, "Permit expires within threshold");
      } else {
        ev.status = PermitEntryStatus::Valid;
        ev.detail = "Valid";
        ++report.valid_count;
      }

      report.entries.push_back(std::move(ev));
    }
  }

  if (report.invalid_issue_count > 0) {
    report.verdict = PermitVerdict::Invalid;
  } else if (report.blocked_issue_count > 0) {
    report.verdict = PermitVerdict::Blocked;
  } else if (report.warning_issue_count > 0) {
    report.verdict = PermitVerdict::Warning;
  } else {
    report.verdict = PermitVerdict::Valid;
  }

  return report;
}

bool parse_data_protection_permits_ini(std::string_view text,
                                       DataProtectionPermitsSpec* out,
                                       std::string* error) {
  if (!out) {
    if (error) *error = "null output pointer";
    return false;
  }
  auto fail = [error](const std::string& msg) {
    if (error) *error = msg;
    return false;
  };

  struct RawSection {
    std::string kind;
    std::string id;
    std::map<std::string, std::string> kv;
  };
  std::vector<RawSection> sections;
  RawSection* cur = nullptr;

  std::size_t pos = 0;
  int line_no = 0;
  while (pos <= text.size()) {
    const std::size_t nl = text.find('\n', pos);
    std::string_view raw_line =
        (nl == std::string_view::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
    ++line_no;
    if (!raw_line.empty() && raw_line.back() == '\r') raw_line.remove_suffix(1);
    const std::string line = trim_copy(raw_line);
    if (!line.empty() && line[0] != '#' && line[0] != ';') {
      if (line.front() == '[' && line.back() == ']') {
        const std::string hdr = trim_copy(std::string_view(line).substr(1, line.size() - 2));
        if (hdr == "station") {
          sections.push_back(RawSection{"station", "", {}});
          cur = &sections.back();
        } else {
          const std::size_t dot = hdr.find('.');
          if (dot == std::string::npos || dot == 0 || dot + 1 >= hdr.size()) {
            return fail("line " + std::to_string(line_no) + ": invalid section [" + hdr + "]");
          }
          const std::string kind = hdr.substr(0, dot);
          const std::string id = hdr.substr(dot + 1);
          if (kind != "permit_file" && kind != "permit" && kind != "cipher_check") {
            return fail("line " + std::to_string(line_no) + ": unknown section [" + hdr + "]");
          }
          sections.push_back(RawSection{kind, id, {}});
          cur = &sections.back();
        }
      } else {
        if (!cur) return fail("line " + std::to_string(line_no) + ": key outside section");
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) return fail("line " + std::to_string(line_no) + ": missing '='");
        const std::string key = trim_copy(std::string_view(line).substr(0, eq));
        const std::string val = trim_copy(std::string_view(line).substr(eq + 1));
        if (key.empty()) return fail("line " + std::to_string(line_no) + ": empty key");
        cur->kv[key] = val;
      }
    }
    if (nl == std::string_view::npos) break;
    pos = nl + 1;
  }

  DataProtectionPermitsSpec spec;
  bool has_station = false;
  std::map<std::string, std::size_t> file_idx;

  for (const auto& sec : sections) {
    if (sec.kind == "station") {
      has_station = true;
      for (const auto& [k, v] : sec.kv) {
        if (k == "hw_id") spec.hw_id_hex = v;
        else if (k == "m_key") spec.m_key_hex = v;
        else if (k == "m_id") spec.m_id = v;
        else if (k == "evaluation_date") spec.evaluation_date = v;
        else if (k == "expiring_soon_days") {
          if (!parse_int_strict(v, &spec.expiring_soon_days) || spec.expiring_soon_days < 0) {
            return fail("invalid expiring_soon_days: " + v);
          }
        } else return fail("unknown key in [station]: " + k);
      }
    } else if (sec.kind == "permit_file") {
      if (file_idx.count(sec.id) > 0) return fail("duplicate permit_file id: " + sec.id);
      PermitFileInput pf;
      pf.file_id = sec.id;
      for (const auto& [k, v] : sec.kv) {
        if (k == "issue_date") pf.issue_date = v;
        else if (k == "dataserver_name") pf.dataserver_name = v;
        else if (k == "dataserver_id") pf.dataserver_id = v;
        else if (k == "version") pf.version = v;
        else if (k == "target_user_permit") pf.target_user_permit = v;
        else if (k == "sign_file_present") {
          if (!parse_bool_strict(v, &pf.sign_file_present)) return fail("invalid sign_file_present: " + v);
        } else if (k == "sign_verified") {
          if (!parse_bool_strict(v, &pf.sign_verified)) return fail("invalid sign_verified: " + v);
        } else return fail("unknown key in [permit_file." + sec.id + "]: " + k);
      }
      file_idx[sec.id] = spec.permit_files.size();
      spec.permit_files.push_back(std::move(pf));
    } else if (sec.kind == "cipher_check") {
      CipherSelfCheckInput cc;
      cc.label = sec.id;
      for (const auto& [k, v] : sec.kv) {
        if (k == "key_hex") cc.key_hex = v;
        else if (k == "ciphertext_hex") cc.ciphertext_hex = v;
        else if (k == "expected_plaintext_hex") cc.expected_plaintext_hex = v;
        else return fail("unknown key in [cipher_check." + sec.id + "]: " + k);
      }
      spec.cipher_checks.push_back(std::move(cc));
    }
  }

  if (!has_station) return fail("missing [station] section");

  for (const auto& sec : sections) {
    if (sec.kind != "permit") continue;
    auto fit = sec.kv.find("file");
    if (fit == sec.kv.end() || file_idx.count(fit->second) == 0) {
      return fail("permit." + sec.id + " references unknown permit_file");
    }
    PermitEntryInput pe;
    for (const auto& [k, v] : sec.kv) {
      if (k == "file") continue;
      else if (k == "product_id") pe.product_id = v;
      else if (k == "filename") pe.filename = v;
      else if (k == "edition_number") {
        if (!parse_int_strict(v, &pe.edition_number)) return fail("invalid edition_number: " + v);
        pe.has_edition_number = true;
      } else if (k == "issue_date") pe.issue_date = v;
      else if (k == "expiry_date") pe.expiry_date = v;
      else if (k == "encrypted_key_hex") pe.encrypted_key_hex = v;
      else return fail("unknown key in [permit." + sec.id + "]: " + k);
    }
    spec.permit_files[file_idx[fit->second]].entries.push_back(std::move(pe));
  }

  *out = std::move(spec);
  return true;
}

bool load_data_protection_permits_spec(const std::filesystem::path& path,
                                       DataProtectionPermitsSpec* out,
                                       std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) {
    if (error) *error = "cannot open file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_data_protection_permits_ini(oss.str(), out, error);
}

std::string format_data_protection_permits_text(const DataProtectionPermitsReport& report) {
  std::ostringstream oss;
  oss << "S-100 Part 15 Data Protection & Permits Report\n";
  oss << "verdict=" << verdict_str(report.verdict)
      << " m_id=" << report.m_id
      << " user_permit=" << report.generated_user_permit
      << " up_valid=" << (report.user_permit_valid ? "true" : "false")
      << " cipher_ok=" << (report.cipher_checks_passed ? "true" : "false") << "\n";
  oss << "files=" << report.total_files
      << " entries=" << report.total_entries
      << " valid=" << report.valid_count
      << " expiring_soon=" << report.expiring_soon_count
      << " expired=" << report.expired_count
      << " blocked=" << report.blocked_count
      << " invalid=" << report.invalid_count << "\n";
  for (const auto& e : report.entries) {
    oss << "permit file=" << e.file_id
        << " prod=" << e.product_id
        << " fn=" << e.filename
        << " ed=" << (e.has_edition_number ? std::to_string(e.edition_number) : "-")
        << " exp=" << e.expiry_date
        << " dk=" << (e.decrypted_dk_hex.empty() ? "-" : e.decrypted_dk_hex)
        << " status=" << status_str(e.status) << "\n";
  }
  for (const auto& i : report.issues) {
    oss << "issue[" << (i.severity == PermitIssueSeverity::Invalid
                            ? "INVALID"
                            : (i.severity == PermitIssueSeverity::Blocked ? "BLOCKED" : "WARN"))
        << "] " << i.scope_id << " " << i.code << ": " << i.detail << "\n";
  }
  return oss.str();
}

}  // namespace s100
