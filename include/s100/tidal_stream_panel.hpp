#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "s100/dataset.hpp"

namespace s100 {

enum class ReferenceTide : std::uint8_t {
  Unknown = 0,
  HighWater = 1,  // S-101 FC referenceTide code 1
  LowWater = 2    // S-101 FC referenceTide code 2
};

enum class ReferenceTideType : std::uint8_t {
  Unknown = 0,
  Springs = 1,    // S-101 FC referenceTideType code 1
  Neaps = 2,      // S-101 FC referenceTideType code 2
  Mean = 3        // S-101 FC referenceTideType code 3
};

enum class TidalPhase : std::uint8_t {
  Before,
  AtReferenceTide,
  After
};

struct TidalStreamEntry {
  double time_relative_to_tide{0.0};  // hours, e.g. -6..0..+6, supports sub-hourly (-0.5, +1.5)
  double direction_degrees{0.0};      // [0, 360] degrees
  double speed_knots{0.0};            // >= 0 knots
  std::optional<double> orientation_uncertainty_degrees;
};

struct TidalStreamTable {
  std::string station_name;
  std::string station_number;
  std::string data_from{"S-101"};
  std::uint64_t source_feature_id{0};
  ReferenceTide reference_tide{ReferenceTide::HighWater};
  ReferenceTideType reference_tide_type{ReferenceTideType::Springs};
  std::optional<double> stream_depth_metres;
  std::vector<TidalStreamEntry> entries;  // sorted ascending by time_relative_to_tide
};

struct TidalStreamDiagnostic {
  std::string code;     // e.g. "io_error", "parse_error", "missing_panel_values",
                        // "missing_time", "invalid_number", "invalid_direction",
                        // "negative_speed", "invalid_reference_tide", "invalid_reference_tide_type"
  std::string message;
  std::size_t line{0};  // 1-based line number for text/file parsing; 0 for Feature/Dataset
};

struct TidalStreamCollection {
  std::vector<TidalStreamTable> tables;
  std::vector<TidalStreamDiagnostic> diagnostics;
  bool ok{true};
};

TidalPhase classify_tidal_phase(double time_relative_to_tide);
std::string format_tidal_phase_label(TidalPhase phase, ReferenceTide ref_tide);
std::string format_reference_tide_type_label(ReferenceTideType type);

TidalStreamCollection extract_tidal_stream_panels(
    const Feature& feature,
    const std::string& data_from = "S-101");

TidalStreamCollection extract_tidal_stream_panels(
    const Dataset& dataset,
    const std::string& data_from = "S-101");

TidalStreamCollection parse_tidal_stream_panel_text(
    const std::string& text,
    const std::string& default_data_from = "S-101");

TidalStreamCollection load_tidal_stream_panel_file(
    const std::filesystem::path& path,
    const std::string& default_data_from = "S-101");

std::string format_tidal_stream_table_text(const TidalStreamTable& table);

std::string format_tidal_stream_collection_text(
    const TidalStreamCollection& collection,
    const std::string& station_filter = {});

}  // namespace s100
