#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#include "s100/support_files.hpp"

namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void check(bool cond, const std::string& msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << "\n";
    ++g_failures;
  }
}

void write_bytes(const fs::path& p, const std::vector<unsigned char>& data) {
  fs::create_directories(p.parent_path());
  std::ofstream ofs(p, std::ios::binary);
  ofs.write(reinterpret_cast<const char*>(data.data()),
            static_cast<std::streamsize>(data.size()));
}

void write_text(const fs::path& p, const std::string& txt) {
  fs::create_directories(p.parent_path());
  std::ofstream ofs(p, std::ios::binary);
  ofs.write(txt.data(), static_cast<std::streamsize>(txt.size()));
}

}  // namespace

int main() {
  const fs::path base =
      fs::temp_directory_path() / "s100_support_files_unit_test";
  std::error_code ec;
  fs::remove_all(base, ec);
  fs::create_directories(base);

  const fs::path ex1 = base / "ex1";
  const fs::path ex2 = base / "ex2";

  // Synthetic support files in Exchange Set 1:
  // 1) TXT_UTF-8 with unsafe control characters (\x01, \x07) to verify sanitization.
  write_text(ex1 / "SupportFiles/NOTES.TXT",
             "Pilotage Note:\x01\x07\nKeep clear of berth 4.\tOK");
  // 2) TIFF magic bytes (II*\0)
  write_bytes(ex1 / "SupportFiles/CHART_DIAG.TIF",
              {'I', 'I', 0x2A, 0x00, 0x08, 0x00, 0x00, 0x00});
  // 3) JPEG2000 JP2 signature box
  write_bytes(ex1 / "SupportFiles/PORT_VIEW.JP2",
              {0x00, 0x00, 0x00, 0x0C, 0x6A, 0x50, 0x20, 0x20, 0x0D, 0x0A});
  // 4) PDF/AorUA
  write_text(ex1 / "SupportFiles/SAILING_DIR.PDF", "%PDF-1.7\n%%EOF\n");
  // 5) Shared text file referenced by two datasets (DS_A and DS_B)
  write_text(ex1 / "SupportFiles/SHARED_RULE.TXT", "Shared harbor regulation v1.");

  write_text(ex1 / "CATALOG.XML", R"(<?xml version="1.0" encoding="UTF-8"?>
<S100XC:S100_ExchangeCatalogue xmlns:S100XC="http://www.iho.int/s100/xc/5.2">
  <S100XC:supportFiles>
    <S100XC:S100_SupportFileDiscoveryMetadata>
      <S100XC:fileName>file:/SupportFiles/NOTES.TXT</S100XC:fileName>
      <S100XC:revisionStatus>new</S100XC:revisionStatus>
      <S100XC:editionNumber>1</S100XC:editionNumber>
      <S100XC:issueDate>2026-12-01</S100XC:issueDate>
      <S100XC:dataType>TXT_UTF-8</S100XC:dataType>
      <S100XC:supportedResource>101AA00DS0001.000</S100XC:supportedResource>
    </S100XC:S100_SupportFileDiscoveryMetadata>
    <S100XC:S100_SupportFileDiscoveryMetadata>
      <S100XC:fileName>SupportFiles/CHART_DIAG.TIF</S100XC:fileName>
      <S100XC:revisionStatus>new</S100XC:revisionStatus>
      <S100XC:editionNumber>1</S100XC:editionNumber>
      <S100XC:dataType>TIFF</S100XC:dataType>
      <S100XC:supportedResource>101AA00DS0001.000</S100XC:supportedResource>
    </S100XC:S100_SupportFileDiscoveryMetadata>
    <S100XC:S100_SupportFileDiscoveryMetadata>
      <S100XC:fileName>SupportFiles/PORT_VIEW.JP2</S100XC:fileName>
      <S100XC:revisionStatus>new</S100XC:revisionStatus>
      <S100XC:editionNumber>1</S100XC:editionNumber>
      <S100XC:dataType>JPEG2000</S100XC:dataType>
      <S100XC:supportedResource>101AA00DS0001.000</S100XC:supportedResource>
    </S100XC:S100_SupportFileDiscoveryMetadata>
    <S100XC:S100_SupportFileDiscoveryMetadata>
      <S100XC:fileName>SupportFiles/SAILING_DIR.PDF</S100XC:fileName>
      <S100XC:revisionStatus>new</S100XC:revisionStatus>
      <S100XC:editionNumber>1</S100XC:editionNumber>
      <S100XC:dataType>PDF/AorUA</S100XC:dataType>
      <S100XC:supportedResource>101AA00DS0001.000</S100XC:supportedResource>
    </S100XC:S100_SupportFileDiscoveryMetadata>
    <S100XC:S100_SupportFileDiscoveryMetadata>
      <S100XC:fileName>SupportFiles/SHARED_RULE.TXT</S100XC:fileName>
      <S100XC:revisionStatus>new</S100XC:revisionStatus>
      <S100XC:editionNumber>1</S100XC:editionNumber>
      <S100XC:dataType>TXT_UTF-8</S100XC:dataType>
      <S100XC:supportedResource>101AA00DS0001.000</S100XC:supportedResource>
      <S100XC:supportedResource>101AA00DS0002.000</S100XC:supportedResource>
    </S100XC:S100_SupportFileDiscoveryMetadata>
  </S100XC:supportFiles>
</S100XC:S100_ExchangeCatalogue>
)");

  // Exchange Set 2:
  // - replacement of NOTES.TXT -> edition 2
  // - deletion of SHARED_RULE.TXT for DS0001 only (DS0002 still references -> RetainedInUse!)
  write_text(ex2 / "SupportFiles/NOTES.TXT", "Pilotage Note v2:\nUpdated berth 4.");
  write_text(ex2 / "CATALOG.XML", R"(<?xml version="1.0" encoding="UTF-8"?>
<S100_ExchangeCatalogue>
  <supportFiles>
    <S100_SupportFileDiscoveryMetadata>
      <fileName>SupportFiles/NOTES.TXT</fileName>
      <revisionStatus>replacement</revisionStatus>
      <editionNumber>2</editionNumber>
      <dataType>TXT_UTF-8</dataType>
      <supportedResource>101AA00DS0001.000</supportedResource>
    </S100_SupportFileDiscoveryMetadata>
    <S100_SupportFileDiscoveryMetadata>
      <fileName>SupportFiles/SHARED_RULE.TXT</fileName>
      <revisionStatus>deletion</revisionStatus>
      <editionNumber>1</editionNumber>
      <dataType>TXT_UTF-8</dataType>
      <supportedResource>101AA00DS0001.000</supportedResource>
    </S100_SupportFileDiscoveryMetadata>
  </supportFiles>
</S100_ExchangeCatalogue>
)");

  // 1) Parse & apply Exchange Set 1.
  s100::SupportFileStore store;
  s100::LoadError err;
  check(store.apply_catalog(ex1, &err), "apply ex1: " + err.message);
  check(store.active_records().size() == 5, "5 active support files after ex1");

  // Verify UTF-8 sanitization on ex1 NOTES.TXT before replacement.
  if (const auto* n1 = store.find("NOTES.TXT")) {
    const auto insp = s100::inspect_support_file_content(*n1);
    check(insp.exists && insp.valid_utf8, "NOTES.TXT exists & valid UTF-8");
    check(insp.sanitized_text == "Pilotage Note:\nKeep clear of berth 4.\tOK",
          "control chars stripped while keeping \\n and \\t");
  } else {
    check(false, "NOTES.TXT found after ex1");
  }

  // Verify TIFF, JPEG2000 sniffing & PDF night-vision warning.
  if (const auto* tif = store.find("CHART_DIAG.TIF")) {
    const auto insp = s100::inspect_support_file_content(*tif);
    check(insp.sniffed_format == "TIFF" && insp.format_consistent,
          "TIFF magic sniffed & consistent");
  } else {
    check(false, "CHART_DIAG.TIF found");
  }
  if (const auto* jp2 = store.find("PORT_VIEW.JP2")) {
    const auto insp = s100::inspect_support_file_content(*jp2);
    check(insp.sniffed_format == "JPEG2000" && insp.format_consistent,
          "JPEG2000 JP2 magic sniffed & consistent");
  } else {
    check(false, "PORT_VIEW.JP2 found");
  }
  if (const auto* pdf = store.find("SAILING_DIR.PDF")) {
    const auto insp = s100::inspect_support_file_content(*pdf);
    check(insp.sniffed_format == "PDF" && insp.night_vision_warning,
          "PDF sniffed & emits S-100 Part 17 night-vision warning");
  } else {
    check(false, "SAILING_DIR.PDF found");
  }

  // 2) Apply Exchange Set 2: replacement + S-98 §21.2 shared deletion protection.
  check(store.apply_catalog(ex2, &err), "apply ex2: " + err.message);
  if (const auto* n2 = store.find("NOTES.TXT")) {
    check(n2->edition_number == 2, "NOTES.TXT upgraded to edition 2");
    check(n2->status == s100::SupportFileEntryStatus::Replaced,
          "NOTES.TXT status == Replaced");
  }
  if (const auto* sh = store.find("SHARED_RULE.TXT")) {
    check(sh->status == s100::SupportFileEntryStatus::RetainedInUse,
          "SHARED_RULE.TXT retained in use while DS0002 still references it");
    check(sh->referrers.size() == 1 && sh->referrers.count("101AA00DS0002.000") == 1,
          "remaining referrer is DS0002");
  } else {
    check(false, "SHARED_RULE.TXT present");
  }

  // 3) Feature-attribute reverse lookup (case-insensitive).
  const std::map<std::string, std::string> attrs = {
      {"fileReference", "notes.txt"},
      {"pictorialRepresentation", "CHART_DIAG.TIF"},
      {"textContent", "shared_rule.txt"},
      {"unrelatedAttr", "ignored.txt"},
  };
  const auto matched = s100::find_support_files_for_attributes(store, attrs);
  check(matched.size() == 3, "attribute lookup matched 3 active support files");

  // 4) Remove last referrer -> RetainedInUse transitions to Deleted.
  store.remove_dataset_references("101AA00DS0002.000");
  if (const auto* sh = store.find("SHARED_RULE.TXT")) {
    check(sh->status == s100::SupportFileEntryStatus::Deleted,
          "SHARED_RULE.TXT transitions to Deleted when last referrer removed");
    check(sh->referrers.empty(), "SHARED_RULE.TXT referrers empty");
  }
  check(store.active_records().size() == 4, "4 active records after final deletion");
  check(store.all_records().size() == 5, "5 total records in audit log");

  // 5) Deterministic text output.
  const std::string dump1 = s100::format_support_files_text(store);
  const std::string dump2 = s100::format_support_files_text(store);
  check(dump1 == dump2, "format_support_files_text is deterministic");
  check(dump1.find("Support Files (S-98") != std::string::npos, "header present");
  check(dump1.find("Deleted: 1") != std::string::npos, "deleted count present");
  check(dump1.find("Replaced: 1") != std::string::npos, "replaced count present");

  // 6) Missing catalog returns error cleanly.
  s100::SupportFileStore bad_store;
  check(!bad_store.apply_catalog(base / "does_not_exist", &err),
        "missing catalog fails cleanly");

  fs::remove_all(base, ec);

  if (g_failures > 0) {
    std::cerr << "s100_support_files: " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "s100_support_files: ALL CHECKS PASSED\n";
  return 0;
}
