#include "s100/tidal_stream_panel.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>
#include <string_view>

namespace s100 {
namespace {

std::string trim_ascii(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string to_lower_ascii(std::string s) {
  for (char& c : s) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return s;
}

bool parse_double_strict(const std::string& raw, double& out) {
  const std::string t = trim_ascii(raw);
  if (t.empty()) return false;
  char* endp = nullptr;
  const double v = std::strtod(t.c_str(), &endp);
  if (endp == t.c_str() || *endp != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool parse_reference_tide(const std::string& raw, ReferenceTide& out) {
  const std::string low = to_lower_ascii(trim_ascii(raw));
  if (low == "1" || low == "high water" || low == "highwater" ||
      low == "high_water" || low == "hw") {
    out = ReferenceTide::HighWater;
    return true;
  }
  if (low == "2" || low == "low water" || low == "lowwater" ||
      low == "low_water" || low == "lw") {
    out = ReferenceTide::LowWater;
    return true;
  }
  out = ReferenceTide::Unknown;
  return false;
}

bool parse_reference_tide_type(const std::string& raw, ReferenceTideType& out) {
  const std::string low = to_lower_ascii(trim_ascii(raw));
  if (low == "1" || low == "springs" || low == "spring") {
    out = ReferenceTideType::Springs;
    return true;
  }
  if (low == "2" || low == "neaps" || low == "neap") {
    out = ReferenceTideType::Neaps;
    return true;
  }
  if (low == "3" || low == "mean") {
    out = ReferenceTideType::Mean;
    return true;
  }
  out = ReferenceTideType::Unknown;
  return false;
}

std::string format_hours(double h) {
  if (std::fabs(h) < 1e-9) return "0";
  const double rounded = std::round(h);
  if (std::fabs(h - rounded) < 1e-9) {
    return std::to_string(static_cast<long long>(rounded));
  }
  std::ostringstream os;
  os << std::fixed << std::setprecision(2) << h;
  std::string s = os.str();
  while (!s.empty() && s.back() == '0') s.pop_back();
  if (!s.empty() && s.back() == '.') s.pop_back();
  return s;
}

std::string format_direction(double deg) {
  const double rounded = std::round(deg);
  if (std::fabs(deg - rounded) < 1e-9) {
    return std::to_string(static_cast<long long>(rounded));
  }
  std::ostringstream os;
  os << std::fixed << std::setprecision(1) << deg;
  return os.str();
}

std::string format_fixed_1(double v) {
  std::ostringstream os;
  os << std::fixed << std::setprecision(1) << v;
  return os.str();
}

void sort_entries_stable(std::vector<TidalStreamEntry>& entries) {
  std::stable_sort(entries.begin(), entries.end(),
                   [](const TidalStreamEntry& a, const TidalStreamEntry& b) {
                     return a.time_relative_to_tide < b.time_relative_to_tide;
                   });
}

std::vector<std::string> split_csv(const std::string& s) {
  std::vector<std::string> parts;
  std::size_t start = 0;
  while (start <= s.size()) {
    const auto pos = s.find(',', start);
    if (pos == std::string::npos) {
      parts.push_back(trim_ascii(std::string_view(s).substr(start)));
      break;
    }
    parts.push_back(trim_ascii(std::string_view(s).substr(start, pos - start)));
    start = pos + 1;
  }
  return parts;
}

bool table_matches_filter(const TidalStreamTable& t,
                          const std::string& filter_lower) {
  if (filter_lower.empty()) return true;
  const std::string num = to_lower_ascii(t.station_number);
  const std::string name = to_lower_ascii(t.station_name);
  return num == filter_lower || name == filter_lower ||
         name.find(filter_lower) != std::string::npos ||
         num.find(filter_lower) != std::string::npos;
}

}  // namespace

TidalPhase classify_tidal_phase(double time_relative_to_tide) {
  if (time_relative_to_tide < -1e-9) return TidalPhase::Before;
  if (time_relative_to_tide > 1e-9) return TidalPhase::After;
  return TidalPhase::AtReferenceTide;
}

std::string format_tidal_phase_label(TidalPhase phase, ReferenceTide ref_tide) {
  switch (phase) {
    case TidalPhase::Before: return "Before";
    case TidalPhase::After: return "After";
    case TidalPhase::AtReferenceTide:
      if (ref_tide == ReferenceTide::LowWater) return "low water";
      return "high water";
  }
  return "high water";
}

std::string format_reference_tide_type_label(ReferenceTideType type) {
  switch (type) {
    case ReferenceTideType::Springs: return "springs";
    case ReferenceTideType::Neaps: return "neaps";
    case ReferenceTideType::Mean: return "mean";
    case ReferenceTideType::Unknown: return "unknown";
  }
  return "unknown";
}

TidalStreamCollection extract_tidal_stream_panels(
    const Feature& feature,
    const std::string& data_from) {
  TidalStreamCollection out;
  if (feature.feature_type != "TidalStreamPanelData") {
    return out;
  }

  const std::string resolved_from = data_from.empty() ? "S-101" : data_from;
  const auto& attrs = feature.attributes;

  // Build parent -> children index map (1-based PAIX).
  std::vector<std::vector<std::size_t>> children(attrs.size() + 1);
  for (std::size_t i = 0; i < attrs.size(); ++i) {
    const std::size_t p = attrs[i].parent;
    if (p <= attrs.size()) {
      children[p].push_back(i);
    }
  }

  // Extract top-level station metadata.
  std::string station_name;
  std::string station_number;
  std::string fallback_feature_name;
  std::vector<std::size_t> panel_indices;

  for (std::size_t idx : children[0]) {
    const auto& a = attrs[idx];
    if (a.code == "stationName" && !a.value.empty()) {
      station_name = trim_ascii(a.value);
    } else if (a.code == "stationNumber" && !a.value.empty()) {
      station_number = trim_ascii(a.value);
    } else if (a.code == "featureName") {
      if (!a.value.empty() && fallback_feature_name.empty()) {
        fallback_feature_name = trim_ascii(a.value);
      }
      for (std::size_t cidx : children[idx + 1]) {
        if (attrs[cidx].code == "name" && !attrs[cidx].value.empty() &&
            fallback_feature_name.empty()) {
          fallback_feature_name = trim_ascii(attrs[cidx].value);
        }
      }
    } else if (a.code == "tidalStreamPanelValues") {
      panel_indices.push_back(idx);
    }
  }

  if (station_name.empty()) {
    station_name = fallback_feature_name;
  }

  if (panel_indices.empty()) {
    out.diagnostics.push_back(
        {"missing_panel_values",
         "TidalStreamPanelData feature has no tidalStreamPanelValues attribute",
         0});
    return out;
  }

  for (std::size_t pidx : panel_indices) {
    TidalStreamTable table;
    table.station_name = station_name;
    table.station_number = station_number;
    table.data_from = resolved_from;
    table.source_feature_id = feature.id;

    for (std::size_t cidx : children[pidx + 1]) {
      const auto& ca = attrs[cidx];
      if (ca.code == "referenceTide") {
        ReferenceTide rt = ReferenceTide::Unknown;
        if (!parse_reference_tide(ca.value, rt)) {
          out.diagnostics.push_back(
              {"invalid_reference_tide",
               "invalid referenceTide value: '" + ca.value + "'", 0});
        }
        table.reference_tide = rt;
      } else if (ca.code == "referenceTideType") {
        ReferenceTideType rtt = ReferenceTideType::Unknown;
        if (!parse_reference_tide_type(ca.value, rtt)) {
          out.diagnostics.push_back(
              {"invalid_reference_tide_type",
               "invalid referenceTideType value: '" + ca.value + "'", 0});
        }
        table.reference_tide_type = rtt;
      } else if (ca.code == "streamDepth") {
        double d = 0.0;
        if (parse_double_strict(ca.value, d)) {
          table.stream_depth_metres = d;
        } else if (!trim_ascii(ca.value).empty()) {
          out.diagnostics.push_back(
              {"invalid_number", "invalid streamDepth value: '" + ca.value + "'", 0});
        }
      } else if (ca.code == "tidalStreamValue") {
        bool has_time = false;
        bool has_dir = false;
        bool has_speed = false;
        double t_val = 0.0;
        double dir_val = 0.0;
        double spd_val = 0.0;
        std::optional<double> unc_val;
        bool row_valid = true;

        for (std::size_t vidx : children[cidx + 1]) {
          const auto& va = attrs[vidx];
          if (va.code == "timeRelativeToTide") {
            if (parse_double_strict(va.value, t_val)) {
              has_time = true;
            } else {
              out.diagnostics.push_back(
                  {"invalid_number",
                   "invalid timeRelativeToTide: '" + va.value + "'", 0});
              row_valid = false;
            }
          } else if (va.code == "orientationValue") {
            if (parse_double_strict(va.value, dir_val)) {
              has_dir = true;
            } else {
              out.diagnostics.push_back(
                  {"invalid_number",
                   "invalid orientationValue: '" + va.value + "'", 0});
              row_valid = false;
            }
          } else if (va.code == "orientationUncertainty") {
            double u = 0.0;
            if (parse_double_strict(va.value, u)) unc_val = u;
          } else if (va.code == "orientation") {
            for (std::size_t oidx : children[vidx + 1]) {
              const auto& oa = attrs[oidx];
              if (oa.code == "orientationValue") {
                if (parse_double_strict(oa.value, dir_val)) {
                  has_dir = true;
                } else {
                  out.diagnostics.push_back(
                      {"invalid_number",
                       "invalid nested orientationValue: '" + oa.value + "'", 0});
                  row_valid = false;
                }
              } else if (oa.code == "orientationUncertainty") {
                double u = 0.0;
                if (parse_double_strict(oa.value, u)) unc_val = u;
              }
            }
          } else if (va.code == "speedMaximum") {
            if (parse_double_strict(va.value, spd_val)) {
              has_speed = true;
            } else {
              out.diagnostics.push_back(
                  {"invalid_number",
                   "invalid speedMaximum: '" + va.value + "'", 0});
              row_valid = false;
            }
          }
        }

        if (!has_time) {
          out.diagnostics.push_back(
              {"missing_time", "tidalStreamValue missing timeRelativeToTide", 0});
          continue;
        }
        if (!row_valid || !has_dir || !has_speed) {
          if (row_valid && !has_dir) {
            out.diagnostics.push_back(
                {"invalid_direction", "tidalStreamValue missing orientationValue", 0});
          }
          if (row_valid && !has_speed) {
            out.diagnostics.push_back(
                {"invalid_number", "tidalStreamValue missing speedMaximum", 0});
          }
          continue;
        }
        if (dir_val < 0.0 || dir_val > 360.0) {
          out.diagnostics.push_back(
              {"invalid_direction",
               "direction out of [0, 360]: " + std::to_string(dir_val), 0});
          continue;
        }
        if (spd_val < 0.0) {
          out.diagnostics.push_back(
              {"negative_speed",
               "negative speedMaximum: " + std::to_string(spd_val), 0});
          continue;
        }

        TidalStreamEntry entry;
        entry.time_relative_to_tide = t_val;
        entry.direction_degrees = dir_val;
        entry.speed_knots = spd_val;
        entry.orientation_uncertainty_degrees = unc_val;
        table.entries.push_back(entry);
      }
    }

    sort_entries_stable(table.entries);
    out.tables.push_back(std::move(table));
  }

  return out;
}

TidalStreamCollection extract_tidal_stream_panels(
    const Dataset& dataset,
    const std::string& data_from) {
  TidalStreamCollection out;
  const std::string resolved_from = data_from.empty() ? "S-101" : data_from;
  for (const Feature& f : dataset.features) {
    if (f.feature_type != "TidalStreamPanelData") continue;
    auto sub = extract_tidal_stream_panels(f, resolved_from);
    for (auto& t : sub.tables) out.tables.push_back(std::move(t));
    for (auto& d : sub.diagnostics) out.diagnostics.push_back(std::move(d));
  }
  return out;
}

TidalStreamCollection parse_tidal_stream_panel_text(
    const std::string& text,
    const std::string& default_data_from) {
  TidalStreamCollection out;
  const std::string fallback_from =
      default_data_from.empty() ? "S-101" : default_data_from;

  std::istringstream iss(text);
  std::string line;
  std::size_t line_no = 0;
  bool in_table = false;
  TidalStreamTable current;

  auto flush_table = [&]() {
    if (in_table) {
      sort_entries_stable(current.entries);
      out.tables.push_back(std::move(current));
      current = TidalStreamTable{};
      in_table = false;
    }
  };

  while (std::getline(iss, line)) {
    ++line_no;
    const std::string t = trim_ascii(line);
    if (t.empty() || t[0] == '#' || t[0] == ';') continue;

    if (t.front() == '[' && t.back() == ']') {
      const std::string sec = to_lower_ascii(trim_ascii(
          std::string_view(t).substr(1, t.size() - 2)));
      if (sec == "table" || sec == "panel") {
        flush_table();
        in_table = true;
        current = TidalStreamTable{};
        current.data_from = fallback_from;
      } else {
        out.diagnostics.push_back(
            {"parse_error", "unknown section '[" + sec + "]'", line_no});
        out.ok = false;
      }
      continue;
    }

    if (!in_table) {
      out.diagnostics.push_back(
          {"parse_error", "content outside [table] section", line_no});
      out.ok = false;
      continue;
    }

    const auto eq = t.find('=');
    if (eq == std::string::npos) {
      out.diagnostics.push_back(
          {"parse_error", "expected 'key = value'", line_no});
      out.ok = false;
      continue;
    }

    const std::string key =
        to_lower_ascii(trim_ascii(std::string_view(t).substr(0, eq)));
    const std::string val =
        trim_ascii(std::string_view(t).substr(eq + 1));

    if (key == "station_name") {
      current.station_name = val;
    } else if (key == "station_number") {
      current.station_number = val;
    } else if (key == "data_from") {
      current.data_from = val.empty() ? fallback_from : val;
    } else if (key == "reference_tide") {
      ReferenceTide rt = ReferenceTide::Unknown;
      if (!parse_reference_tide(val, rt)) {
        out.diagnostics.push_back(
            {"invalid_reference_tide",
             "invalid reference_tide: '" + val + "'", line_no});
      }
      current.reference_tide = rt;
    } else if (key == "reference_tide_type") {
      ReferenceTideType rtt = ReferenceTideType::Unknown;
      if (!parse_reference_tide_type(val, rtt)) {
        out.diagnostics.push_back(
            {"invalid_reference_tide_type",
             "invalid reference_tide_type: '" + val + "'", line_no});
      }
      current.reference_tide_type = rtt;
    } else if (key == "stream_depth") {
      if (val.empty() || val == "-") {
        current.stream_depth_metres.reset();
      } else {
        double d = 0.0;
        if (parse_double_strict(val, d)) {
          current.stream_depth_metres = d;
        } else {
          out.diagnostics.push_back(
              {"invalid_number", "invalid stream_depth: '" + val + "'", line_no});
        }
      }
    } else if (key == "entry") {
      const auto parts = split_csv(val);
      if (parts.size() < 3 || parts.size() > 4) {
        out.diagnostics.push_back(
            {"parse_error",
             "entry requires hours,direction,speed[,uncertainty]", line_no});
        continue;
      }
      double h = 0.0, dir = 0.0, spd = 0.0;
      if (parts[0].empty()) {
        out.diagnostics.push_back({"missing_time", "entry missing hours", line_no});
        continue;
      }
      if (!parse_double_strict(parts[0], h) ||
          !parse_double_strict(parts[1], dir) ||
          !parse_double_strict(parts[2], spd)) {
        out.diagnostics.push_back(
            {"invalid_number", "non-numeric entry field: '" + val + "'", line_no});
        continue;
      }
      if (dir < 0.0 || dir > 360.0) {
        out.diagnostics.push_back(
            {"invalid_direction",
             "direction out of [0, 360]: " + parts[1], line_no});
        continue;
      }
      if (spd < 0.0) {
        out.diagnostics.push_back(
            {"negative_speed", "negative speed: " + parts[2], line_no});
        continue;
      }
      TidalStreamEntry e;
      e.time_relative_to_tide = h;
      e.direction_degrees = dir;
      e.speed_knots = spd;
      if (parts.size() == 4 && !parts[3].empty()) {
        double u = 0.0;
        if (parse_double_strict(parts[3], u)) {
          e.orientation_uncertainty_degrees = u;
        } else {
          out.diagnostics.push_back(
              {"invalid_number", "invalid uncertainty: '" + parts[3] + "'", line_no});
        }
      }
      current.entries.push_back(e);
    } else {
      out.diagnostics.push_back(
          {"parse_error", "unknown key '" + key + "'", line_no});
    }
  }

  flush_table();

  if (out.tables.empty()) {
    out.ok = false;
    out.diagnostics.push_back(
        {"parse_error", "no valid [table] sections found", 0});
  }
  return out;
}

TidalStreamCollection load_tidal_stream_panel_file(
    const std::filesystem::path& path,
    const std::string& default_data_from) {
  TidalStreamCollection out;
  if (!std::filesystem::is_regular_file(path)) {
    out.ok = false;
    out.diagnostics.push_back(
        {"io_error", "tidal stream panel file not found: " + path.string(), 0});
    return out;
  }
  std::ifstream ifs(path);
  if (!ifs) {
    out.ok = false;
    out.diagnostics.push_back(
        {"io_error", "failed to open tidal stream panel file: " + path.string(), 0});
    return out;
  }
  std::ostringstream buf;
  buf << ifs.rdbuf();
  return parse_tidal_stream_panel_text(buf.str(), default_data_from);
}

std::string format_tidal_stream_table_text(const TidalStreamTable& table) {
  const std::string station_id =
      table.station_number.empty() ? "-" : table.station_number;
  const std::string from =
      table.data_from.empty() ? "S-101" : table.data_from;
  const std::string rate_hdr =
      "Rates (knots, " + format_reference_tide_type_label(table.reference_tide_type) + ")";
  const std::string depth_str = table.stream_depth_metres.has_value()
                                    ? format_fixed_1(*table.stream_depth_metres)
                                    : "-";

  std::ostringstream os;
  os << "Tidal Station: " << table.station_name << "\n";
  os << "Tidal Station Identifier: " << station_id << "\n";
  os << "Data From: " << from << "\n";
  os << std::left << std::setw(12) << "Phase" << " | "
     << std::right << std::setw(6) << "Hours" << " | "
     << std::right << std::setw(29) << "Direction of Stream (degrees)" << " | "
     << std::right << std::setw(22) << rate_hdr << " | "
     << std::right << std::setw(21) << "Stream Depth (metres)" << "\n";
  os << std::string(102, '-') << "\n";

  for (const auto& e : table.entries) {
    const auto phase = classify_tidal_phase(e.time_relative_to_tide);
    const std::string phase_lbl =
        format_tidal_phase_label(phase, table.reference_tide);
    os << std::left << std::setw(12) << phase_lbl << " | "
       << std::right << std::setw(6) << format_hours(e.time_relative_to_tide) << " | "
       << std::right << std::setw(29) << format_direction(e.direction_degrees) << " | "
       << std::right << std::setw(22) << format_fixed_1(e.speed_knots) << " | "
       << std::right << std::setw(21) << depth_str << "\n";
  }
  return os.str();
}

std::string format_tidal_stream_collection_text(
    const TidalStreamCollection& collection,
    const std::string& station_filter) {
  const std::string filter_lower = to_lower_ascii(trim_ascii(station_filter));
  std::vector<const TidalStreamTable*> selected;
  for (const auto& t : collection.tables) {
    if (table_matches_filter(t, filter_lower)) {
      selected.push_back(&t);
    }
  }

  std::stable_sort(
      selected.begin(), selected.end(),
      [](const TidalStreamTable* a, const TidalStreamTable* b) {
        if (a->station_number != b->station_number)
          return a->station_number < b->station_number;
        if (a->station_name != b->station_name)
          return a->station_name < b->station_name;
        if (a->reference_tide != b->reference_tide)
          return static_cast<int>(a->reference_tide) <
                 static_cast<int>(b->reference_tide);
        if (a->reference_tide_type != b->reference_tide_type)
          return static_cast<int>(a->reference_tide_type) <
                 static_cast<int>(b->reference_tide_type);
        return a->source_feature_id < b->source_feature_id;
      });

  std::set<std::string> unique_stations;
  for (const auto* t : selected) {
    unique_stations.insert(t->station_number + "|" + t->station_name);
  }

  std::ostringstream os;
  os << "Tidal Stream Data Panels (S-98 §15.4 Table 6)\n";
  os << "Tables: " << selected.size()
     << " | Stations: " << unique_stations.size() << "\n";

  for (std::size_t i = 0; i < selected.size(); ++i) {
    os << "\n=== Table " << (i + 1) << "/" << selected.size() << " ===\n";
    os << format_tidal_stream_table_text(*selected[i]);
  }
  return os.str();
}

}  // namespace s100
