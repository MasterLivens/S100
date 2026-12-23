#pragma once

#include "s100/dataset.hpp"
#include "s100/types.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

/** S-98 §12.12.3.1 automatic update change classification. */
enum class AutoUpdateChangeKind {
  Added,
  Deleted,
  Modified,
};

/** Simplified geometric primitive class for S-98 §12.12.3.1 / Appendix A symbol mapping. */
enum class UpdateGeometryKind {
  Point,
  Curve,
  Surface,
};

/** S-101 PC 2.0.0 highlight symbols / line styles assigned to an update item. */
struct HighlightSymbolSet {
  std::vector<std::string> point_symbols;  // e.g. CHRVID01, CHRVDEL1, CHCRID01, CHCRDEL1
  std::vector<std::string> line_styles;    // e.g. CHRVID02, CHRVDEL2, CHCRID01, CHCRDEL1
};

/** Exact S-98 §12.12.3.1 automatic update highlight mapping. */
HighlightSymbolSet auto_update_highlight_symbols(AutoUpdateChangeKind kind,
                                                 UpdateGeometryKind geom);

/** One automatic update diff item between a base ENC Dataset and an updated ENC Dataset. */
struct AutoUpdateDiffItem {
  std::string feature_key;
  std::uint64_t feature_id{0};
  std::string feature_type;
  AutoUpdateChangeKind change{AutoUpdateChangeKind::Added};
  UpdateGeometryKind geometry_kind{UpdateGeometryKind::Point};
  Geometry geometry;  // Preserved from base for Deleted; from updated for Added/Modified.
  Point anchor{};     // Centroid / midpoint / point coordinate for symbol placement.
  bool geometry_changed{false};
  bool attributes_changed{false};
  std::string summary;
  HighlightSymbolSet highlights;
};

/** Extracted S-101 UpdateInformation feature (S-98 §12.12.3.2). */
struct UpdateInformationItem {
  std::uint64_t feature_id{0};
  std::string update_description;
  std::string update_reference;
  std::string source_date;
  Point anchor{};
  Geometry geometry;
};

/** Full deterministic automatic update diff result. Official Datasets are strictly read-only. */
struct AutoUpdateDiffResult {
  std::string base_dataset_name;
  int base_edition{0};
  int base_update{0};
  std::string updated_dataset_name;
  int updated_edition{0};
  int updated_update{0};
  std::vector<AutoUpdateDiffItem> items;
  std::vector<UpdateInformationItem> update_information;
  std::size_t added_count{0};
  std::size_t deleted_count{0};
  std::size_t modified_count{0};
};

/** Diff two immutable official ENC Datasets (base vs updated) for on-demand Update Review. */
AutoUpdateDiffResult diff_enc_datasets(const Dataset& base, const Dataset& updated);

/** S-98 §12.12.1 / Appendix A manual update action. */
enum class ManualUpdateAction {
  Add,
  Delete,
  Modify,
};

/** Exact S-98 §12.12.1 / §12.12.4 manual update highlight mapping. */
HighlightSymbolSet manual_update_highlight_symbols(ManualUpdateAction action,
                                                   bool is_non_official = false);

/** One manual update or non-official chart info record stored separately from official ENC. */
struct ManualUpdateRecord {
  std::string id;
  ManualUpdateAction action{ManualUpdateAction::Add};
  UpdateGeometryKind geometry_type{UpdateGeometryKind::Point};
  std::vector<Point> coordinates;
  std::string feature_code;
  std::string target_feature_id;
  std::string source;
  std::string entered_by;
  std::string entered_utc;
  std::string description;
  bool archived{false};
  bool is_non_official{false};

  Point anchor() const;
  HighlightSymbolSet highlights() const;
};

/** S-98 §12.12.2 Additional Mariner's Information note kind. */
enum class MarinerNoteKind {
  CautionNote,
  InformationNote,
};

/** S-98 §12.12.2 note origin: Mariner (orange) vs Manufacturer (yellow). */
enum class MarinerNoteOrigin {
  Mariner,
  Manufacturer,
};

/** Simple sRGB colour triplet for Qt-free palette-aware note styling. */
struct NoteRgb {
  std::uint8_t r{0};
  std::uint8_t g{0};
  std::uint8_t b{0};
};

/** S-98 §12.12.2 colour rule: Mariner -> orange, Manufacturer -> yellow (Day/Dusk/Night). */
NoteRgb mariner_note_colour(MarinerNoteOrigin origin, std::string_view palette = "Day");

/** One Mariner or Manufacturer note record stored separately from official ENC. */
struct MarinerNoteRecord {
  std::string id;
  MarinerNoteKind kind{MarinerNoteKind::InformationNote};
  MarinerNoteOrigin origin{MarinerNoteOrigin::Mariner};
  double lon{0.0};
  double lat{0.0};
  std::string text;
  std::string entered_utc;
  bool archived{false};
};

/** Separate store for manual updates, non-official entries, and Mariner/Manufacturer notes. */
struct ManualUpdateStore {
  std::vector<ManualUpdateRecord> updates;
  std::vector<MarinerNoteRecord> notes;

  void add_update(ManualUpdateRecord rec);
  void add_note(MarinerNoteRecord rec);
  bool archive_update(std::string_view id, bool archived = true);
  bool archive_note(std::string_view id, bool archived = true);
  /** Remove all entries where is_non_official == true (§12.12.4); returns number removed. */
  std::size_t remove_all_non_official();

  std::vector<const ManualUpdateRecord*> active_updates() const;
  std::vector<const ManualUpdateRecord*> archived_updates() const;
  std::vector<const MarinerNoteRecord*> active_notes() const;
  std::vector<const MarinerNoteRecord*> archived_notes() const;
};

/** Additive cursor-pick hit for manual updates / non-official info (zero touch on pick.hpp/.cpp). */
struct ManualUpdatePickHit {
  std::string id;
  ManualUpdateAction action{ManualUpdateAction::Add};
  std::string feature_code;
  std::string target_feature_id;
  std::string source;
  std::string entered_by;
  std::string entered_utc;
  std::string description;
  bool archived{false};
  bool is_non_official{false};
  double distance_deg{0.0};
};

/** Distance-sorted additive cursor pick over ManualUpdateStore. Archived records excluded by default. */
std::vector<ManualUpdatePickHit> pick_manual_updates(const ManualUpdateStore& store,
                                                     double lon,
                                                     double lat,
                                                     double radius_deg,
                                                     bool include_archived = false);

/** Zero-dependency file loader for manual updates & Mariner/Manufacturer notes.
 *  Returns false and populates err on missing/unreadable/malformed file. */
bool load_manual_updates_file(const std::filesystem::path& path,
                              ManualUpdateStore& out,
                              std::string* err = nullptr);

/** String helpers for deterministic text formatting. */
std::string_view auto_change_kind_name(AutoUpdateChangeKind kind);
std::string_view update_geometry_kind_name(UpdateGeometryKind kind);
std::string_view manual_update_action_name(ManualUpdateAction action);
std::string_view mariner_note_kind_name(MarinerNoteKind kind);
std::string_view mariner_note_origin_name(MarinerNoteOrigin origin);

/** Deterministic text formatter for --dump-update-review and Viewer Update Review panel. */
std::string format_update_review_text(const AutoUpdateDiffResult* auto_diff,
                                      const ManualUpdateStore* manual_store,
                                      bool show_archived = false);

}  // namespace s100
