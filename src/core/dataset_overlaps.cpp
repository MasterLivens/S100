#include "s100/dataset_overlaps.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>

#include "s100/dataset_selection.hpp"

namespace s100 {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kMetresPerDegree = 111320.0;

std::string trim(const std::string& s) {
  std::size_t b = 0;
  while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  std::size_t e = s.size();
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

std::string to_upper(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  }
  return s;
}

std::string to_lower(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

bool parse_u64_positive(const std::string& raw, std::uint64_t* out) {
  const std::string s = trim(raw);
  if (s.empty() || s[0] == '-' || s[0] == '+') return false;
  try {
    std::size_t idx = 0;
    const unsigned long long v = std::stoull(s, &idx, 10);
    if (idx != s.size() || v == 0ULL) return false;
    *out = static_cast<std::uint64_t>(v);
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_int_strict(const std::string& raw, int* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  try {
    std::size_t idx = 0;
    const int v = std::stoi(s, &idx, 10);
    if (idx != s.size()) return false;
    *out = v;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_bool_strict(const std::string& raw, bool* out) {
  const std::string s = to_lower(trim(raw));
  if (s == "true" || s == "1") {
    *out = true;
    return true;
  }
  if (s == "false" || s == "0") {
    *out = false;
    return true;
  }
  return false;
}

bool parse_double_strict(const std::string& raw, double* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  try {
    std::size_t idx = 0;
    const double v = std::stod(s, &idx);
    if (idx != s.size() || !std::isfinite(v)) return false;
    *out = v;
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_bounds_csv(const std::string& raw, Bounds* out) {
  std::vector<std::string> parts;
  std::stringstream ss(raw);
  std::string item;
  while (std::getline(ss, item, ',')) {
    parts.push_back(trim(item));
  }
  if (parts.size() != 4) return false;
  double w = 0.0, s = 0.0, e = 0.0, n = 0.0;
  if (!parse_double_strict(parts[0], &w) ||
      !parse_double_strict(parts[1], &s) ||
      !parse_double_strict(parts[2], &e) ||
      !parse_double_strict(parts[3], &n)) {
    return false;
  }
  if (w < -180.0 || e > 180.0 || s < -90.0 || n > 90.0) return false;
  if (!(e > w && n > s)) return false;
  out->west = w;
  out->south = s;
  out->east = e;
  out->north = n;
  out->valid = true;
  return true;
}

// Returns true if `a` wins single-dataset selection over `b` (S-98 §20.3).
bool wins_single_dataset_selection(const OverlapDatasetEntry& a,
                                   const OverlapDatasetEntry& b) {
  // 1. Larger scale (smaller positive optimum_display_scale denominator)
  const bool a_pos = a.optimum_display_scale > 0;
  const bool b_pos = b.optimum_display_scale > 0;
  if (a_pos != b_pos) return a_pos;
  if (a.optimum_display_scale != b.optimum_display_scale) {
    return a.optimum_display_scale < b.optimum_display_scale;
  }
  // 2. Higher edition
  if (a.edition != b.edition) return a.edition > b.edition;
  // 3. Higher update_number
  if (a.update_number != b.update_number) return a.update_number > b.update_number;
  // 4. Lexicographically smaller dataset_id
  return a.dataset_id < b.dataset_id;
}

std::vector<int> intersect_bands(const std::vector<int>& a,
                                 const std::vector<int>& b) {
  std::vector<int> out;
  for (int x : a) {
    if (std::binary_search(b.begin(), b.end(), x)) {
      if (out.empty() || out.back() != x) out.push_back(x);
    }
  }
  return out;
}

}  // namespace

bool compute_overlap_metrics_m(const Bounds& a,
                               const Bounds& b,
                               Bounds* intersection_out,
                               double* width_m_out,
                               double* height_m_out,
                               double* depth_m_out) {
  if (!a.valid || !b.valid) return false;
  const double west = std::max(a.west, b.west);
  const double east = std::min(a.east, b.east);
  const double south = std::max(a.south, b.south);
  const double north = std::min(a.north, b.north);
  if (!(east > west && north > south)) return false;

  const double mid_lat_rad = ((south + north) * 0.5) * (kPi / 180.0);
  const double height_m = (north - south) * kMetresPerDegree;
  const double width_m =
      (east - west) * kMetresPerDegree * std::max(0.0, std::cos(mid_lat_rad));
  const double depth_m = std::min(width_m, height_m);

  if (intersection_out) {
    intersection_out->west = west;
    intersection_out->south = south;
    intersection_out->east = east;
    intersection_out->north = north;
    intersection_out->valid = true;
  }
  if (width_m_out) *width_m_out = width_m;
  if (height_m_out) *height_m_out = height_m;
  if (depth_m_out) *depth_m_out = depth_m;
  return true;
}

OverlapAnalysisReport analyze_dataset_overlaps(
    const std::vector<OverlapDatasetEntry>& datasets) {
  OverlapAnalysisReport report;
  report.datasets = datasets;
  for (auto& d : report.datasets) {
    d.product = to_upper(trim(d.product));
    d.dataset_id = trim(d.dataset_id);
    d.producer_code = to_upper(trim(d.producer_code));
  }
  std::sort(report.datasets.begin(), report.datasets.end(),
            [](const OverlapDatasetEntry& a, const OverlapDatasetEntry& b) {
              if (a.dataset_id != b.dataset_id) return a.dataset_id < b.dataset_id;
              if (a.product != b.product) return a.product < b.product;
              if (a.optimum_display_scale != b.optimum_display_scale) {
                return a.optimum_display_scale < b.optimum_display_scale;
              }
              if (a.edition != b.edition) return a.edition > b.edition;
              return a.update_number > b.update_number;
            });

  const std::size_t n = report.datasets.size();
  std::vector<std::vector<int>> bands(n);
  for (std::size_t i = 0; i < n; ++i) {
    bands[i] = scale_bands(report.datasets[i].minimum_display_scale,
                           report.datasets[i].optimum_display_scale);
    std::sort(bands[i].begin(), bands[i].end());
    bands[i].erase(std::unique(bands[i].begin(), bands[i].end()), bands[i].end());
  }

  std::set<std::string> perm_set;
  std::set<std::string> on_demand_set;

  for (std::size_t i = 0; i < n; ++i) {
    for (std::size_t j = i + 1; j < n; ++j) {
      const auto& a = report.datasets[i];
      const auto& b = report.datasets[j];

      Bounds inter;
      double w_m = 0.0;
      double h_m = 0.0;
      double d_m = 0.0;
      const bool has_overlap =
          compute_overlap_metrics_m(a.bounds, b.bounds, &inter, &w_m, &h_m, &d_m);
      const std::vector<int> shared = intersect_bands(bands[i], bands[j]);

      // 1. Cross-product overlap: suppressed, zero indication
      if (a.product != b.product) {
        if (has_overlap) {
          ++report.suppressed_cross_product_overlaps;
        }
        continue;
      }

      // 2. Same-product disjoint: non-ENC same-scale gap is suppressed, zero indication
      if (!has_overlap) {
        if (a.product != "S-101" && !shared.empty()) {
          ++report.suppressed_non_enc_gaps;
        }
        continue;
      }

      // 3. Same-product overlap across different scale bands: suppressed, zero indication
      if (shared.empty()) {
        ++report.suppressed_cross_scale_overlaps;
        continue;
      }

      // 4. Same-product, same-scale, positive-area overlap
      OverlapPairAssessment p;
      p.product = a.product;
      p.dataset_a = a.dataset_id;
      p.dataset_b = b.dataset_id;
      p.shared_scale_bands = shared;
      p.overlap_bounds = inter;
      p.overlap_width_m = w_m;
      p.overlap_height_m = h_m;
      p.penetration_depth_m = d_m;

      const bool is_enc = (a.product == "S-101");
      const bool is_wla_pair =
          (a.product == "S-102" || a.product == "S-104") &&
          a.used_for_wla && b.used_for_wla;

      if (is_enc) {
        if (d_m <= kEncOverlapBufferMetres) {
          p.status = OverlapStatus::BufferAllowed;
          p.indication_kind = OverlapIndicationKind::None;
        } else {
          p.status = OverlapStatus::PermanentOverlap;
          p.indication_kind = OverlapIndicationKind::Permanent;
          p.indication_text = "overlap";
          if (wins_single_dataset_selection(a, b)) {
            p.selected_dataset_id = a.dataset_id;
            p.suppressed_dataset_id = b.dataset_id;
          } else {
            p.selected_dataset_id = b.dataset_id;
            p.suppressed_dataset_id = a.dataset_id;
          }
          perm_set.insert(p.indication_text);
        }
      } else if (is_wla_pair) {
        p.wla_exception = true;
        p.status = OverlapStatus::PermanentOverlap;
        p.indication_kind = OverlapIndicationKind::Permanent;
        p.indication_text = "overlap";
        if (wins_single_dataset_selection(a, b)) {
          p.selected_dataset_id = a.dataset_id;
          p.suppressed_dataset_id = b.dataset_id;
        } else {
          p.selected_dataset_id = b.dataset_id;
          p.suppressed_dataset_id = a.dataset_id;
        }
        perm_set.insert(p.indication_text);
      } else {
        p.status = OverlapStatus::OnDemandOverlap;
        p.indication_kind = OverlapIndicationKind::OnDemand;
        p.indication_text = "Overlap in " + a.product + " data";
        on_demand_set.insert(p.indication_text);
      }

      report.overlaps.push_back(std::move(p));
    }
  }

  report.permanent_indications.assign(perm_set.begin(), perm_set.end());
  report.on_demand_indications.assign(on_demand_set.begin(), on_demand_set.end());
  return report;
}

bool parse_overlap_spec_text(const std::string& text,
                             std::vector<OverlapDatasetEntry>* out,
                             std::string* error) {
  if (!out) {
    if (error) *error = "null output vector";
    return false;
  }
  out->clear();

  std::string body = text;
  if (body.size() >= 3 &&
      static_cast<unsigned char>(body[0]) == 0xEF &&
      static_cast<unsigned char>(body[1]) == 0xBB &&
      static_cast<unsigned char>(body[2]) == 0xBF) {
    body.erase(0, 3);
  }

  bool in_dataset = false;
  OverlapDatasetEntry cur;
  bool has_id = false;
  bool has_product = false;
  bool has_opt_scale = false;
  bool has_bounds = false;
  int section_index = 0;

  auto flush_current = [&]() -> bool {
    if (!in_dataset) return true;
    if (!has_id || cur.dataset_id.empty()) {
      if (error) *error = "dataset #" + std::to_string(section_index) + " missing required key 'id'";
      return false;
    }
    if (!has_product || cur.product.empty()) {
      if (error) *error = "dataset '" + cur.dataset_id + "' missing required key 'product'";
      return false;
    }
    if (!has_opt_scale || cur.optimum_display_scale == 0) {
      if (error) *error = "dataset '" + cur.dataset_id + "' missing required positive key 'opt_scale'";
      return false;
    }
    if (!has_bounds || !cur.bounds.valid) {
      if (error) *error = "dataset '" + cur.dataset_id + "' missing required key 'bounds'";
      return false;
    }
    out->push_back(cur);
    return true;
  };

  std::istringstream iss(body);
  std::string raw_line;
  int line_no = 0;
  while (std::getline(iss, raw_line)) {
    ++line_no;
    const std::string line = trim(raw_line);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      const std::string sec = to_lower(trim(line.substr(1, line.size() - 2)));
      if (sec != "dataset") {
        if (error) {
          *error = "line " + std::to_string(line_no) + ": unknown section [" + sec + "]";
        }
        return false;
      }
      if (!flush_current()) return false;
      in_dataset = true;
      ++section_index;
      cur = OverlapDatasetEntry{};
      has_id = false;
      has_product = false;
      has_opt_scale = false;
      has_bounds = false;
      continue;
    }

    if (!in_dataset) {
      if (error) {
        *error = "line " + std::to_string(line_no) + ": key/value outside [dataset] section";
      }
      return false;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos) {
      if (error) {
        *error = "line " + std::to_string(line_no) + ": expected key = value";
      }
      return false;
    }
    const std::string key = to_lower(trim(line.substr(0, eq)));
    const std::string val = trim(line.substr(eq + 1));

    if (key == "id") {
      cur.dataset_id = val;
      has_id = !val.empty();
    } else if (key == "product") {
      cur.product = to_upper(val);
      has_product = !cur.product.empty();
    } else if (key == "producer") {
      cur.producer_code = to_upper(val);
    } else if (key == "min_scale") {
      std::uint64_t ms = 0;
      if (!parse_u64_positive(val, &ms)) {
        if (error) *error = "line " + std::to_string(line_no) + ": invalid min_scale '" + val + "'";
        return false;
      }
      cur.minimum_display_scale = ms;
    } else if (key == "opt_scale") {
      std::uint64_t os = 0;
      if (!parse_u64_positive(val, &os)) {
        if (error) *error = "line " + std::to_string(line_no) + ": invalid opt_scale '" + val + "'";
        return false;
      }
      cur.optimum_display_scale = os;
      has_opt_scale = true;
    } else if (key == "edition") {
      int ed = 1;
      if (!parse_int_strict(val, &ed) || ed < 0) {
        if (error) *error = "line " + std::to_string(line_no) + ": invalid edition '" + val + "'";
        return false;
      }
      cur.edition = ed;
    } else if (key == "update") {
      int upd = 0;
      if (!parse_int_strict(val, &upd) || upd < 0) {
        if (error) *error = "line " + std::to_string(line_no) + ": invalid update '" + val + "'";
        return false;
      }
      cur.update_number = upd;
    } else if (key == "used_for_wla") {
      bool b = false;
      if (!parse_bool_strict(val, &b)) {
        if (error) *error = "line " + std::to_string(line_no) + ": invalid used_for_wla '" + val + "'";
        return false;
      }
      cur.used_for_wla = b;
    } else if (key == "bounds") {
      Bounds b;
      if (!parse_bounds_csv(val, &b)) {
        if (error) *error = "line " + std::to_string(line_no) + ": invalid bounds '" + val + "'";
        return false;
      }
      cur.bounds = b;
      has_bounds = true;
    } else {
      if (error) {
        *error = "line " + std::to_string(line_no) + ": unknown key '" + key + "'";
      }
      return false;
    }
  }

  if (!flush_current()) return false;
  if (out->empty()) {
    if (error) *error = "overlap spec contains no [dataset] entries";
    return false;
  }
  return true;
}

bool load_overlap_spec_file(const std::filesystem::path& path,
                            std::vector<OverlapDatasetEntry>* out,
                            std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "cannot open overlap spec file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_overlap_spec_text(oss.str(), out, error);
}

std::string format_dataset_overlaps_text(const OverlapAnalysisReport& report) {
  std::ostringstream oss;
  oss << "Datasets: " << report.datasets.size()
      << " | Evaluated Overlaps: " << report.overlaps.size()
      << " | Permanent Indications: " << report.permanent_indications.size()
      << " | On-Demand Indications: " << report.on_demand_indications.size() << "\n";

  oss << "\nPermanent Indications:\n";
  if (report.permanent_indications.empty()) {
    oss << "  (none)\n";
  } else {
    for (const auto& ind : report.permanent_indications) {
      oss << "  - " << ind << "\n";
    }
  }

  oss << "\nOn-Demand Indications:\n";
  if (report.on_demand_indications.empty()) {
    oss << "  (none)\n";
  } else {
    for (const auto& ind : report.on_demand_indications) {
      oss << "  - " << ind << "\n";
    }
  }

  oss << "\nOverlap Assessments:\n";
  if (report.overlaps.empty()) {
    oss << "  (none)\n";
  } else {
    for (const auto& p : report.overlaps) {
      std::string status_str;
      switch (p.status) {
        case OverlapStatus::BufferAllowed:
          status_str = "BUFFER_OK";
          break;
        case OverlapStatus::PermanentOverlap:
          status_str = p.wla_exception ? "PERMANENT_WLA" : "PERMANENT_OVERLAP";
          break;
        case OverlapStatus::OnDemandOverlap:
          status_str = "ON_DEMAND";
          break;
      }
      oss << "  " << p.product
          << " | " << p.dataset_a << " vs " << p.dataset_b
          << " | " << std::fixed << std::setprecision(1) << p.penetration_depth_m << " m"
          << " | " << status_str
          << " | " << (p.indication_text.empty() ? "(none)" : p.indication_text);
      if (!p.selected_dataset_id.empty()) {
        oss << " | selected=" << p.selected_dataset_id
            << " suppressed=" << p.suppressed_dataset_id;
      } else {
        oss << " | -";
      }
      oss << "\n";
    }
  }

  oss << "\nNon-Indication Suppressions (S-98 §20.3):\n"
      << "  Non-ENC Gaps: " << report.suppressed_non_enc_gaps << "\n"
      << "  Cross-Product Overlaps: " << report.suppressed_cross_product_overlaps << "\n"
      << "  Cross-Scale Overlaps: " << report.suppressed_cross_scale_overlaps << "\n";
  return oss.str();
}

}  // namespace s100
