#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace s100 {

enum class SignedResourceKind : std::uint8_t {
  Dataset = 1,
  SupportResource = 2,
  S128Dataset = 3,
  FeatureCatalogue = 4,
  PortrayalCatalogue = 5
};

enum class OfficialTrustVerdict : std::uint8_t {
  Official = 1,
  NonOfficial = 2,
  RejectedUnsigned = 3,
  RejectedCatalogueAuthority = 4
};

enum class NonOfficialReason : std::uint8_t {
  None = 0,
  Unsigned = 1,
  MissingMandatoryField = 2,
  InvalidMrn = 3,
  ProducerCodeMismatch = 4,
  OtherDataProducer = 5,
  UnknownRole = 6,
  NonSchemeAdminCatalogue = 7
};

enum class NoteOrigin : std::uint8_t {
  Mariner = 1,       // S-98 §12.11.2: Orange
  Manufacturer = 2   // S-98 §12.11.2: Yellow
};

enum class PriorityLayerRank : std::uint8_t {
  EcdisAlerts = 1,               // 1. ECDIS visual alerts/indications
  OfficialFeaturesAndUpdates = 2,// 2. Official-data: Points/Curves/Surfaces + official updates
  NtmManualAndNavWarn = 3,       // 3. Notices to Mariners, manual input and Navigational Warnings
  OfficialCaution = 4,           // 4. Official-caution
  OfficialColorFillArea = 5,     // 5. Official-colour-fill area data
  OfficialOnDemandData = 6,      // 6. Official on demand data (water levels, currents, UKC)
  RadarAndAis = 7,               // 7. Radar and AIS information
  MarinerFeatures = 8,           // 8. Mariner's data: Points/lines and areas
  MarinerColorFillArea = 9       // 9. Mariner's colour-fill area data
};

enum class RadarPlacement : std::uint8_t {
  RadarOff = 0,
  BelowRadar = 1,
  RadarPlane = 2,
  AboveRadar = 3,
  BelowRadarElevated = 4  // Under temporary radar_priority_override (ship-position adjustment)
};

struct IhoMrnParts {
  bool valid{false};
  std::string alpha_code;
  std::string integer_code;     // raw digits
  std::uint64_t integer_value{0};
};

struct SignedResourceSpec {
  std::string id;
  std::string product;          // e.g. "S-101", "S-128", "S-102"
  SignedResourceKind kind{SignedResourceKind::Dataset};
  bool signed_present{false};
  std::string cert_c;           // ISO 2-letter country code
  std::string cert_st;          // Role code (e.g. DATA_PRODUCER, SCHEME_ADMINISTRATOR)
  std::string cert_o;           // Organisation
  std::string cert_cn;          // IHO MRN: urn:mrn:iho:<alpha>:<int>
  std::string dataset_producer_alpha;
  std::string dataset_producer_int;
  std::string catalog_producer_alpha;
  std::string catalog_producer_int;
  bool is_manual_update{false}; // Distinguishes ManualUpdate vs NonOfficialChartData in Pick
};

struct ResourceTrustAssessment {
  SignedResourceSpec spec;
  OfficialTrustVerdict verdict{OfficialTrustVerdict::RejectedUnsigned};
  NonOfficialReason reason{NonOfficialReason::Unsigned};
  std::string reason_detail;
  IhoMrnParts parsed_mrn;
  bool chcrid01_required{false};
  std::string point_symbol;     // "CHCRID01" when chcrid01_required
  std::string line_style;       // "CHCRID01" when chcrid01_required
  std::string provenance_tag;   // "OfficialData", "NonOfficialChartData", "ManualUpdate", or "Rejected"
  bool removed_by_filter{false};
};

struct AdditionalNoteSpec {
  std::string id;
  NoteOrigin origin{NoteOrigin::Mariner};
  std::string text;
};

struct AdditionalNoteAssessment {
  AdditionalNoteSpec spec;
  std::string color_name;       // "Orange" (Mariner) or "Yellow" (Manufacturer)
};

struct PriorityLayerSpec {
  std::string id;
  std::string label;
  PriorityLayerRank priority_layer{PriorityLayerRank::OfficialFeaturesAndUpdates};
  std::optional<int> pc_plane_order;
  bool is_non_official{false};
  int requested_draw_z{0};      // Higher Z = drawn later / on top
};

struct PriorityLayerPlacement {
  PriorityLayerSpec spec;
  int canonical_draw_index{0};  // 0 = bottom (drawn first), N-1 = top (drawn last)
  RadarPlacement radar_placement{RadarPlacement::RadarOff};
};

struct PriorityInversionViolation {
  std::string obscuring_layer_id;
  PriorityLayerRank obscuring_rank{PriorityLayerRank::MarinerColorFillArea};
  std::string obscured_layer_id;
  PriorityLayerRank obscured_rank{PriorityLayerRank::EcdisAlerts};
  std::string detail;
};

struct OfficialPriorityConfig {
  bool remove_non_official{false};
  bool radar_overlay{false};
  bool radar_priority_override{false};  // IMO MSC.530(106)/Rev.1 §11.4.18 temporary elevation
};

struct OfficialPriorityScenario {
  OfficialPriorityConfig config;
  std::vector<SignedResourceSpec> resources;
  std::vector<PriorityLayerSpec> layers;
  std::vector<AdditionalNoteSpec> notes;
};

struct OfficialPriorityReport {
  OfficialPriorityConfig config;
  std::vector<ResourceTrustAssessment> resource_assessments;
  std::vector<PriorityLayerPlacement> canonical_draw_stack;  // bottom-to-top
  std::vector<std::string> removed_non_official_layer_ids;
  std::vector<PriorityInversionViolation> inversions;
  std::vector<AdditionalNoteAssessment> note_assessments;
  std::size_t official_count{0};
  std::size_t non_official_count{0};
  std::size_t rejected_count{0};
  std::size_t removed_non_official_resource_count{0};
};

// Parses "urn:mrn:iho:<alpha>:<integer>" strictly.
IhoMrnParts parse_iho_mrn(const std::string& cn);

// Evaluates a single signed resource per S-98 §9.1.1 & §12.11.5.
ResourceTrustAssessment evaluate_resource_trust(const SignedResourceSpec& spec,
                                                bool remove_non_official = false);

// Evaluates full scenario: trust verdicts, CHCRID01/provenance, remove_non_official,
// 9-layer priority canonical stack, inversion detection, radar placement & note colours.
OfficialPriorityReport evaluate_official_priority(const OfficialPriorityScenario& scenario);

// Zero-dependency UTF-8 INI loader for [config], [resource], [layer], [note].
bool parse_official_priority_spec_text(const std::string& text,
                                       OfficialPriorityScenario* out,
                                       std::string* error = nullptr);
bool load_official_priority_spec_file(const std::filesystem::path& path,
                                      OfficialPriorityScenario* out,
                                      std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-official-priority & CTest.
std::string format_official_priority_text(const OfficialPriorityReport& report);

}  // namespace s100
