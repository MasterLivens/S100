/** IHO-S100-SYSDB-IMPORT / CTest s100_sysdb_import — format A persistent System Database.
 *  Signed exchange sets used for edition / update cases are built in a temp directory.
 *  Tracked fixtures are not modified. Signature policy stays Enforce. */
#include "s100/sysdb.hpp"
#include "s100/security/verify.hpp"

#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

#define CHECK(cond)                                                                \
  do {                                                                             \
    if (!(cond)) {                                                                 \
      std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << " " << #cond << "\n"; \
      std::exit(1);                                                                \
    }                                                                              \
  } while (0)

namespace {

fs::path src_root() { return fs::path(S100_SOURCE_DIR); }
fs::path sig_root() { return src_root() / "testdata/s101/signatures"; }

s100::security::VerifyOptions fixed_opts() {
  s100::security::VerifyOptions o;
  o.verify_time = std::chrono::system_clock::from_time_t(static_cast<std::time_t>(1768435200));
  o.test_mode = true;
  return o;
}

s100::security::TrustStore test_trust() {
  return s100::security::TrustStore::for_tests(sig_root() / "keys" / "test_sa.crt");
}

std::string read_file(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  CHECK(static_cast<bool>(in));
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

void write_file(const fs::path& p, const std::string& data) {
  fs::create_directories(p.parent_path());
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  CHECK(static_cast<bool>(out));
  out.write(data.data(), static_cast<std::streamsize>(data.size()));
  CHECK(static_cast<bool>(out));
}

std::string sign_bytes(const std::string& data) {
  const fs::path key = sig_root() / "keys" / "test_ds_TEST-ONLY.pem";
  BIO* bio = BIO_new_file(key.string().c_str(), "r");
  CHECK(bio != nullptr);
  EVP_PKEY* pkey = PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr);
  BIO_free(bio);
  CHECK(pkey != nullptr);
  EVP_MD_CTX* ctx = EVP_MD_CTX_new();
  CHECK(ctx != nullptr);
  CHECK(EVP_DigestSignInit(ctx, nullptr, EVP_sha384(), nullptr, pkey) > 0);
  CHECK(EVP_DigestSignUpdate(ctx, data.data(), data.size()) > 0);
  size_t len = 0;
  CHECK(EVP_DigestSignFinal(ctx, nullptr, &len) > 0);
  std::vector<unsigned char> sig(len);
  CHECK(EVP_DigestSignFinal(ctx, sig.data(), &len) > 0);
  sig.resize(len);
  std::string b64(4 * ((len + 2) / 3) + 1, '\0');
  const int n = EVP_EncodeBlock(reinterpret_cast<unsigned char*>(&b64[0]), sig.data(),
                                static_cast<int>(sig.size()));
  CHECK(n > 0);
  b64.resize(static_cast<size_t>(n));
  EVP_MD_CTX_free(ctx);
  EVP_PKEY_free(pkey);
  return b64;
}

std::string certificates_block() {
  const std::string sign = read_file(sig_root() / "positive" / "CATALOG.SIGN");
  const std::string open = "<S100SE:certificates>";
  const std::string close = "</S100SE:certificates>";
  const auto a = sign.find(open);
  const auto b = sign.find(close);
  CHECK(a != std::string::npos && b != std::string::npos && b > a);
  return sign.substr(a, b + close.size() - a);
}

struct Member {
  fs::path source;
  std::string rel;       // path inside the exchange set, e.g. cells/101AA00DS0003.000
  std::string purpose;   // newEdition / update / reissue
  int edition{0};
  int update{0};
  bool alter_title{false};
};

std::string file_id(const std::string& rel) {
  return fs::path(rel).stem().string();
}

void build_signed_set(const fs::path& root, const std::vector<Member>& members) {
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root, ec);
  const std::string certs = certificates_block();

  std::ostringstream entries;
  for (const auto& m : members) {
    std::string bytes = read_file(m.source);
    if (m.alter_title) {
      const std::string needle = "Test Dataset 003";
      const auto at = bytes.find(needle);
      CHECK(at != std::string::npos);
      bytes[at + needle.size() - 1] = '4';  // 003 -> 004, still a loadable same-edition cell
    }
    write_file(root / m.rel, bytes);
    const std::string sig = sign_bytes(bytes);
    entries << "    <S100XC:S100_DatasetDiscoveryMetadata>\n"
            << "      <S100XC:fileName>file:/" << m.rel << "</S100XC:fileName>\n"
            << "      <S100XC:purpose>" << m.purpose << "</S100XC:purpose>\n"
            << "      <S100XC:editionNumber>" << m.edition << "</S100XC:editionNumber>\n"
            << "      <S100XC:updateNumber>" << m.update << "</S100XC:updateNumber>\n"
            << "      <S100XC:productSpecification>\n"
            << "        <S100XC:productIdentifier>S-101</S100XC:productIdentifier>\n"
            << "        <S100XC:version>2.0.0</S100XC:version>\n"
            << "      </S100XC:productSpecification>\n"
            << "      <S100XC:digitalSignatureReference>ECDSA-384-SHA2</S100XC:digitalSignatureReference>\n"
            << "      <S100XC:digitalSignatureValue>\n"
            << "        <S100SE:S100_SE_SignatureOnData dataStatus=\"unencrypted\" id=\""
            << file_id(m.rel) << "\" certificateRef=\"urn:mrn:iho:99ZZ:90001\">" << sig
            << "</S100SE:S100_SE_SignatureOnData>\n"
            << "      </S100XC:digitalSignatureValue>\n"
            << "    </S100XC:S100_DatasetDiscoveryMetadata>\n";
  }

  std::ostringstream cat;
  cat << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
      << "<S100XC:S100_ExchangeCatalogue xmlns:S100XC=\"http://www.iho.int/s100/xc/5.2\"\n"
      << "  xmlns:S100SE=\"http://www.iho.int/s100/se/5.2\">\n"
      << "  <S100XC:identifier>\n"
      << "    <S100XC:identifier>sysdb signed temp fixture</S100XC:identifier>\n"
      << "    <S100XC:dateTime>2026-01-15T00:00:00Z</S100XC:dateTime>\n"
      << "  </S100XC:identifier>\n"
      << "  " << certs << "\n"
      << "  <S100XC:datasetDiscoveryMetadata>\n"
      << entries.str()
      << "  </S100XC:datasetDiscoveryMetadata>\n"
      << "</S100XC:S100_ExchangeCatalogue>\n";
  const std::string catalog = cat.str();
  write_file(root / "CATALOG.XML", catalog);

  std::ostringstream sign;
  sign << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
       << "<S100SE:StandaloneDigitalSignature xmlns:S100SE=\"http://www.iho.int/s100/se/5.2\">\n"
       << "  <S100SE:filename>CATALOG.XML</S100SE:filename>\n"
       << "  " << certs << "\n"
       << "  <S100SE:digitalSignature id=\"catalog\" certificateRef=\"urn:mrn:iho:99ZZ:90001\">"
       << sign_bytes(catalog) << "</S100SE:digitalSignature>\n"
       << "</S100SE:StandaloneDigitalSignature>\n";
  write_file(root / "CATALOG.SIGN", sign.str());
}

using Tree = std::map<std::string, std::string>;

Tree read_tree(const fs::path& root) {
  Tree out;
  std::error_code ec;
  for (auto it = fs::recursive_directory_iterator(root, ec);
       it != fs::recursive_directory_iterator(); it.increment(ec)) {
    CHECK(!ec);
    if (!it->is_regular_file()) continue;
    const fs::path rel = fs::relative(it->path(), root, ec);
    CHECK(!ec);
    out[rel.generic_string()] = read_file(it->path());
  }
  return out;
}

const s100::SysdbSeriesResult* find_series(const s100::SysdbImportResult& r, const std::string& key) {
  for (const auto& s : r.series) {
    if (s.key == key) return &s;
  }
  return nullptr;
}

void configure(s100::SystemDatabase& db) {
  db.set_verify_trust(test_trust());
  db.set_verify_options(fixed_opts());
}

}  // namespace

void test_sysdb_import() {
  const fs::path work = fs::temp_directory_path() / "s100_sysdb_import_test";
  std::error_code ec;
  fs::remove_all(work, ec);
  fs::create_directories(work, ec);

  const fs::path positive = sig_root() / "positive";
  const fs::path missing = sig_root() / "missing_sign";
  const std::string key3 = "S-101:101AA00DS0003";

  // MUST 1 + 2: signed positive set, close, reopen, restore byte-identical.
  {
    const fs::path store = work / "store_pos";
    s100::SystemDatabase db;
    configure(db);
    CHECK(db.open(store));
    s100::SysdbImportResult imp;
    CHECK(db.import_exchange_set(positive, imp));
    CHECK(imp.ok);
    CHECK(!imp.signature_rejected);
    CHECK(!imp.stored_import_id.empty());
    const auto* cur = db.current_series(key3);
    CHECK(cur != nullptr);
    const int edition = cur->edition;
    const int applied = cur->applied_update;
    const std::string import_id = cur->import_id;
    CHECK(edition == 9);
    CHECK(applied == 0);

    db.close();
    s100::SystemDatabase reopened;
    configure(reopened);
    CHECK(reopened.open(store));
    const auto* again = reopened.current_series(key3);
    CHECK(again != nullptr);
    CHECK(again->edition == edition);
    CHECK(again->applied_update == applied);
    CHECK(again->import_id == import_id);
    CHECK(reopened.stored_import_ids().size() == 1);

    const fs::path restored = work / "restored_pos";
    CHECK(reopened.restore_import(import_id, restored));
    const Tree src = read_tree(positive);
    const Tree dst = read_tree(restored);
    CHECK(src == dst);
    CHECK(src.count("CATALOG.XML") == 1);
    CHECK(src.count("CATALOG.SIGN") == 1);
    CHECK(dst.at("CATALOG.SIGN") == src.at("CATALOG.SIGN"));
  }

  // MUST 3: missing CATALOG.SIGN under Enforce writes nothing.
  {
    const fs::path store = work / "store_sigfail";
    s100::SystemDatabase db;
    configure(db);
    CHECK(db.open(store));
    s100::SysdbImportResult imp;
    CHECK(!db.import_exchange_set(missing, imp));
    CHECK(!imp.ok);
    CHECK(imp.signature_rejected);
    CHECK(imp.sse == 134);
    CHECK(imp.stored_import_id.empty());
    CHECK(db.stored_import_ids().empty());
    CHECK(db.index().empty());
    CHECK(!fs::exists(store / "index"));
  }

  // MUST 4: same signed set twice is idempotent, one stored copy.
  {
    const fs::path store = work / "store_idem";
    s100::SystemDatabase db;
    configure(db);
    CHECK(db.open(store));
    s100::SysdbImportResult first;
    CHECK(db.import_exchange_set(positive, first));
    CHECK(!first.stored_import_id.empty());
    s100::SysdbImportResult second;
    CHECK(db.import_exchange_set(positive, second));
    CHECK(second.ok);
    CHECK(second.stored_import_id.empty());
    CHECK(db.stored_import_ids().size() == 1);
    const auto* s = find_series(second, key3);
    CHECK(s != nullptr);
    CHECK(s->decision == s100::SysdbSeriesDecision::Idempotent);
  }

  // Build signed temp sets for edition, duplicate-bytes, and update cases.
  const fs::path base9 = sig_root() / "positive" / "cells" / "101AA00DS0003.000";
  const fs::path upd1 = src_root() / "testdata/s101/updates/seq/101AA00DS0003.001";
  const fs::path upd3 = src_root() / "testdata/s101/updates/seq/101AA00DS0003.003";
  const fs::path trunc = src_root() / "testdata/s101/updates/corrupt/trunc.001";
  const fs::path newed = src_root() / "testdata/s101/updates/newed/101AA00DS0003.000";
  const fs::path reissue = src_root() / "testdata/s101/updates/reissue/101AA00DS0003.000";

  const fs::path set_base = work / "set_base9";
  build_signed_set(set_base, {{base9, "cells/101AA00DS0003.000", "newEdition", 9, 0, false}});

  const fs::path set_diff = work / "set_diff_same_ed";
  build_signed_set(set_diff, {{base9, "cells/101AA00DS0003.000", "newEdition", 9, 0, true}});

  const fs::path set_newed = work / "set_newed10";
  build_signed_set(set_newed, {{newed, "cells/101AA00DS0003.000", "newEdition", 10, 0, false}});

  const fs::path set_reissue = work / "set_reissue";
  build_signed_set(set_reissue, {{reissue, "cells/101AA00DS0003.000", "reissue", 9, 2, false}});

  const fs::path set_cont = work / "set_cont1";
  build_signed_set(set_cont, {{base9, "cells/101AA00DS0003.000", "newDataset", 9, 0, false},
                              {upd1, "cells/101AA00DS0003.001", "update", 9, 1, false}});

  const fs::path set_ooo = work / "set_ooo";
  build_signed_set(set_ooo, {{base9, "cells/101AA00DS0003.000", "newDataset", 9, 0, false},
                             {upd3, "cells/101AA00DS0003.003", "update", 9, 3, false}});

  const fs::path set_trunc = work / "set_trunc";
  build_signed_set(set_trunc, {{base9, "cells/101AA00DS0003.000", "newDataset", 9, 0, false},
                               {trunc, "cells/101AA00DS0003.001", "update", 9, 1, false}});

  // Confirm generated sets verify under the test trust.
  for (const auto& p : {set_base, set_diff, set_newed, set_reissue, set_cont, set_ooo, set_trunc}) {
    const auto rep = s100::security::verify_exchange_set(p, test_trust(), fixed_opts());
    if (rep.status == s100::security::AuthStatus::RejectedExchange) {
      std::cerr << "generated set rejected " << p << " sse=" << rep.sse << " " << rep.message << "\n";
    }
    CHECK(rep.status != s100::security::AuthStatus::RejectedExchange);
  }

  // MUST 5: same dataset, same edition, differing bytes -> series rejected, current unchanged.
  {
    const fs::path store = work / "store_dup";
    s100::SystemDatabase db;
    configure(db);
    CHECK(db.open(store));
    s100::SysdbImportResult a;
    CHECK(db.import_exchange_set(set_base, a));
    const auto* before = db.current_series(key3);
    CHECK(before != nullptr);
    const std::string kept = before->import_id;
    s100::SysdbImportResult b;
    CHECK(db.import_exchange_set(set_diff, b));
    CHECK(b.ok);
    const auto* s = find_series(b, key3);
    CHECK(s != nullptr);
    CHECK(s->decision == s100::SysdbSeriesDecision::RejectedDuplicate);
    CHECK(b.stored_import_id.empty());
    CHECK(db.stored_import_ids().size() == 1);
    const auto* after = db.current_series(key3);
    CHECK(after != nullptr);
    CHECK(after->import_id == kept);
    CHECK(after->edition == 9);
  }

  // MUST 6: newer edition replaces current; older edition rejected.
  {
    const fs::path store = work / "store_ed";
    s100::SystemDatabase db;
    configure(db);
    CHECK(db.open(store));
    s100::SysdbImportResult a;
    CHECK(db.import_exchange_set(set_base, a));
    s100::SysdbImportResult newer;
    CHECK(db.import_exchange_set(set_newed, newer));
    const auto* ns = find_series(newer, key3);
    CHECK(ns != nullptr);
    CHECK(ns->decision == s100::SysdbSeriesDecision::Replaced);
    const auto* cur = db.current_series(key3);
    CHECK(cur != nullptr);
    CHECK(cur->edition == 10);
    const std::string newer_id = cur->import_id;

    s100::SysdbImportResult older;
    CHECK(db.import_exchange_set(set_base, older));
    const auto* os = find_series(older, key3);
    CHECK(os != nullptr);
    CHECK(os->decision == s100::SysdbSeriesDecision::RejectedOlderEdition);
    const auto* still = db.current_series(key3);
    CHECK(still != nullptr);
    CHECK(still->edition == 10);
    CHECK(still->import_id == newer_id);
  }

  // Re-issue at the same edition replaces current (Closed cancel/reissue rule).
  {
    const fs::path store = work / "store_reissue";
    s100::SystemDatabase db;
    configure(db);
    CHECK(db.open(store));
    s100::SysdbImportResult a;
    CHECK(db.import_exchange_set(set_base, a));
    s100::SysdbImportResult r;
    CHECK(db.import_exchange_set(set_reissue, r));
    const auto* s = find_series(r, key3);
    CHECK(s != nullptr);
    CHECK(s->decision == s100::SysdbSeriesDecision::Replaced);
  }

  // MUST 7: good continuation advances applied update; out-of-sequence / corrupt do not.
  {
    const fs::path store = work / "store_upd";
    s100::SystemDatabase db;
    configure(db);
    CHECK(db.open(store));
    s100::SysdbImportResult a;
    CHECK(db.import_exchange_set(set_base, a));
    CHECK(db.current_series(key3) != nullptr);
    CHECK(db.current_series(key3)->applied_update == 0);

    s100::SysdbImportResult cont;
    CHECK(db.import_exchange_set(set_cont, cont));
    const auto* cs = find_series(cont, key3);
    CHECK(cs != nullptr);
    CHECK(cs->decision == s100::SysdbSeriesDecision::UpdateApplied);
    CHECK(db.current_series(key3)->applied_update == 1);
  }

  {
    const fs::path store = work / "store_ooo";
    s100::SystemDatabase db;
    configure(db);
    CHECK(db.open(store));
    s100::SysdbImportResult a;
    CHECK(db.import_exchange_set(set_base, a));
    s100::SysdbImportResult ooo;
    CHECK(db.import_exchange_set(set_ooo, ooo));
    const auto* s = find_series(ooo, key3);
    CHECK(s != nullptr);
    CHECK(s->decision == s100::SysdbSeriesDecision::RejectedUpdate);
    CHECK(s->update_code == s100::UpdateRejectCode::OutOfSequence);
    CHECK(db.current_series(key3)->applied_update == 0);
  }

  {
    const fs::path store = work / "store_trunc";
    s100::SystemDatabase db;
    configure(db);
    CHECK(db.open(store));
    s100::SysdbImportResult a;
    CHECK(db.import_exchange_set(set_base, a));
    s100::SysdbImportResult bad;
    CHECK(db.import_exchange_set(set_trunc, bad));
    const auto* s = find_series(bad, key3);
    CHECK(s != nullptr);
    CHECK(s->decision == s100::SysdbSeriesDecision::RejectedUpdate);
    CHECK(s->update_code == s100::UpdateRejectCode::Truncated);
    CHECK(db.current_series(key3)->applied_update == 0);
  }

  std::cout << "s100_sysdb_import ok\n";
}
