#include "s100/imagery_gridded_data.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unordered_set>

namespace s100 {

namespace {

std::string trim(std::string_view s) {
  std::size_t b = 0;
  while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  std::size_t e = s.size();
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return std::string(s.substr(b, e - b));
}

std::string to_lower_ascii(std::string_view s) {
  std::string out(s);
  for (char& c : out) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return out;
}

std::vector<std::string> split_trimmed(std::string_view s, char delim) {
  std::vector<std::string> out;
  std::size_t pos = 0;
  while (pos <= s.size()) {
    const std::size_t next = s.find(delim, pos);
    const std::string item = trim(next == std::string_view::npos
                                      ? s.substr(pos)
                                      : s.substr(pos, next - pos));
    if (!item.empty()) out.push_back(item);
    if (next == std::string_view::npos) break;
    pos = next + 1;
  }
  return out;
}

bool parse_bool(std::string_view raw, bool* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "true" || s == "1" || s == "yes") {
    *out = true;
    return true;
  }
  if (s == "false" || s == "0" || s == "no") {
    *out = false;
    return true;
  }
  return false;
}

bool parse_int(std::string_view raw, int* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (end != s.c_str() + s.size()) return false;
  *out = static_cast<int>(v);
  return true;
}

bool parse_int64(std::string_view raw, std::int64_t* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  char* end = nullptr;
  const long long v = std::strtoll(s.c_str(), &end, 10);
  if (end != s.c_str() + s.size()) return false;
  *out = static_cast<std::int64_t>(v);
  return true;
}

bool parse_double(std::string_view raw, double* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end != s.c_str() + s.size() || !std::isfinite(v)) return false;
  *out = v;
  return true;
}

bool parse_point3d(std::string_view raw, IgdPoint3D* out) {
  const auto parts = split_trimmed(raw, ',');
  if (parts.size() != 2 && parts.size() != 3) return false;
  double x = 0.0, y = 0.0, z = 0.0;
  if (!parse_double(parts[0], &x) || !parse_double(parts[1], &y)) return false;
  if (parts.size() == 3 && !parse_double(parts[2], &z)) return false;
  out->x = x;
  out->y = y;
  out->z = z;
  return true;
}

bool is_finite_point(const IgdPoint3D& p) {
  return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}

bool parse_range_fields(std::string_view raw, std::vector<IgdRangeField>* out) {
  out->clear();
  for (const auto& entry : split_trimmed(raw, ';')) {
    const std::size_t col = entry.find(':');
    IgdRangeField f;
    if (col == std::string::npos) {
      f.name = trim(entry);
      f.data_type = "real";
    } else {
      f.name = trim(std::string_view(entry).substr(0, col));
      f.data_type = trim(std::string_view(entry).substr(col + 1));
    }
    if (f.name.empty() || f.data_type.empty()) return false;
    out->push_back(std::move(f));
  }
  return !out->empty();
}

bool parse_common_point_rule(std::string_view raw, IgdCommonPointRule* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "average") { *out = IgdCommonPointRule::Average; return true; }
  if (s == "low") { *out = IgdCommonPointRule::Low; return true; }
  if (s == "high") { *out = IgdCommonPointRule::High; return true; }
  if (s == "all") { *out = IgdCommonPointRule::All; return true; }
  if (s == "start") { *out = IgdCommonPointRule::Start; return true; }
  if (s == "end") { *out = IgdCommonPointRule::End; return true; }
  return false;
}

bool parse_sequence_type(std::string_view raw, IgdSequenceType* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "linear") { *out = IgdSequenceType::Linear; return true; }
  if (s == "boustrophedonic") { *out = IgdSequenceType::Boustrophedonic; return true; }
  if (s == "cantordiagonal" || s == "cantor_diagonal") { *out = IgdSequenceType::CantorDiagonal; return true; }
  if (s == "spiral") { *out = IgdSequenceType::Spiral; return true; }
  if (s == "morton") { *out = IgdSequenceType::Morton; return true; }
  if (s == "hilbert") { *out = IgdSequenceType::Hilbert; return true; }
  return false;
}

bool parse_interpolation(std::string_view raw, IgdInterpolationMethod* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "nearestneighbor" || s == "nearest_neighbor") { *out = IgdInterpolationMethod::NearestNeighbor; return true; }
  if (s == "linear") { *out = IgdInterpolationMethod::Linear; return true; }
  if (s == "quadratic") { *out = IgdInterpolationMethod::Quadratic; return true; }
  if (s == "cubic") { *out = IgdInterpolationMethod::Cubic; return true; }
  if (s == "bilinear") { *out = IgdInterpolationMethod::Bilinear; return true; }
  if (s == "biquadratic") { *out = IgdInterpolationMethod::Biquadratic; return true; }
  if (s == "bicubic") { *out = IgdInterpolationMethod::Bicubic; return true; }
  if (s == "lostarea" || s == "lost_area") { *out = IgdInterpolationMethod::LostArea; return true; }
  if (s == "barycentric") { *out = IgdInterpolationMethod::Barycentric; return true; }
  if (s == "discrete") { *out = IgdInterpolationMethod::Discrete; return true; }
  return false;
}

bool parse_feature_oriented_mode(std::string_view raw, IgdFeatureOrientedMode* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "none") { *out = IgdFeatureOrientedMode::None; return true; }
  if (s == "singlefeaturecode" || s == "single_feature_code") { *out = IgdFeatureOrientedMode::SingleFeatureCode; return true; }
  if (s == "compositemultifeature" || s == "composite_multi_feature") { *out = IgdFeatureOrientedMode::CompositeMultiFeature; return true; }
  return false;
}

void add_diag(ImageryGriddedDataReport* rep,
              const std::string& code,
              IgdIssueSeverity sev,
              const std::string& clause,
              const std::string& subject,
              const std::string& detail) {
  rep->diagnostics.push_back(IgdDiagnostic{code, sev, clause, subject, detail});
  if (sev == IgdIssueSeverity::Invalid) {
    ++rep->invalid_issue_count;
  } else {
    ++rep->warning_issue_count;
  }
}

bool check_common_point_rule(ImageryGriddedDataReport* rep,
                             IgdCommonPointRule rule,
                             const std::string& subject) {
  if (rule == IgdCommonPointRule::Start || rule == IgdCommonPointRule::End ||
      rule == IgdCommonPointRule::Unspecified) {
    add_diag(rep, "ProhibitedCommonPointRule", IgdIssueSeverity::Invalid, "8-7.7.1",
             subject, "CV_CommonPointRule start/end/unspecified is prohibited in S-100 Ed. 5.2.0");
    return false;
  }
  return true;
}

bool check_interpolation_allowed(ImageryGriddedDataReport* rep,
                                 IgdInterpolationMethod method,
                                 const std::string& subject) {
  if (method == IgdInterpolationMethod::Linear ||
      method == IgdInterpolationMethod::Quadratic ||
      method == IgdInterpolationMethod::Cubic ||
      method == IgdInterpolationMethod::LostArea ||
      method == IgdInterpolationMethod::Unspecified) {
    add_diag(rep, "ProhibitedInterpolationMethod", IgdIssueSeverity::Invalid, "8-7.7.3",
             subject, "S100_CV_InterpolationMethod linear/quadratic/cubic/lostarea is prohibited");
    return false;
  }
  return true;
}

bool has_range_field(const std::vector<IgdRangeField>& fields, const std::string& name) {
  for (const auto& f : fields) {
    if (f.name == name) return true;
  }
  return false;
}

} // namespace

bool interpolate_tin_barycentric(double i, double j, double k,
                                 double v1, double v2, double v3,
                                 double* out_value) {
  if (!out_value) return false;
  if (!std::isfinite(i) || !std::isfinite(j) || !std::isfinite(k) ||
      !std::isfinite(v1) || !std::isfinite(v2) || !std::isfinite(v3)) {
    return false;
  }
  if (i < -1e-12 || j < -1e-12 || k < -1e-12) return false;
  if (std::fabs((i + j + k) - 1.0) > 1e-9) return false;
  *out_value = i * v1 + j * v2 + k * v3;
  return std::isfinite(*out_value);
}

bool compute_georectified_position(const IgdGridCoverage& grid,
                                   const std::vector<double>& grid_coords,
                                   std::vector<double>* out_crs_coords) {
  if (!out_crs_coords) return false;
  if (grid.dimension < 2) return false;
  const std::size_t dim = static_cast<std::size_t>(grid.dimension);
  if (grid.origin.size() != dim || grid.offset_vectors.size() != dim ||
      grid_coords.size() != dim) {
    return false;
  }
  for (double v : grid.origin) {
    if (!std::isfinite(v)) return false;
  }
  for (double c : grid_coords) {
    if (!std::isfinite(c)) return false;
  }
  std::vector<double> res = grid.origin;
  for (std::size_t d = 0; d < dim; ++d) {
    if (grid.offset_vectors[d].size() != dim) return false;
    double norm2 = 0.0;
    for (std::size_t a = 0; a < dim; ++a) {
      const double ov = grid.offset_vectors[d][a];
      if (!std::isfinite(ov)) return false;
      norm2 += ov * ov;
      res[a] += grid_coords[d] * ov;
    }
    if (norm2 <= 0.0) return false;
  }
  *out_crs_coords = std::move(res);
  return true;
}

ImageryGriddedDataReport evaluate_imagery_gridded_data(const ImageryGriddedDataSpec& spec) {
  ImageryGriddedDataReport rep;
  rep.collection_id = spec.metadata.collection_id;
  rep.crs_id = spec.metadata.crs_id;
  rep.point_set_count = spec.point_sets.size();
  rep.point_coverage_count = spec.point_coverages.size();
  rep.tin_coverage_count = spec.tin_coverages.size();
  rep.grid_coverage_count = spec.grid_coverages.size();
  rep.tiling_scheme_count = spec.tiling_schemes.size();
  for (const auto& ts : spec.tiling_schemes) rep.tile_count += ts.tiles.size();

  bool fail_8a1 = false;
  bool fail_8a2 = false;
  bool fail_8a3 = false;
  bool fail_8a4 = false;
  bool fail_8a5 = false;
  bool fail_8a6 = false;
  bool fail_8a7 = false;
  bool fail_8a8 = false;
  bool has_regular_grid = false;
  bool has_quadtree_grid = false;
  bool has_feature_oriented = false;

  // 1) Collection metadata & member cardinality (§8-5.3)
  if (trim(spec.metadata.identification_metadata).empty() ||
      trim(spec.metadata.content_metadata).empty() ||
      trim(spec.metadata.crs_id).empty()) {
    add_diag(&rep, "MissingCollectionMetadata", IgdIssueSeverity::Invalid, "8-5.3",
             "collection", "identification_metadata, content_metadata, and crs_id are required");
    fail_8a1 = true;
  }
  const std::size_t total_members = spec.point_sets.size() + spec.point_coverages.size() +
                                    spec.tin_coverages.size() + spec.grid_coverages.size();
  if (total_members == 0) {
    add_diag(&rep, "EmptyCollection", IgdIssueSeverity::Invalid, "8-5.3",
             "collection", "collection must contain at least one spatial member");
    fail_8a1 = true;
  }

  std::unordered_set<std::string> member_ids;
  auto reg_member = [&](const std::string& id, const std::string& kind) {
    if (trim(id).empty() || !member_ids.insert(id).second) {
      add_diag(&rep, "DuplicateMemberId", IgdIssueSeverity::Invalid, "8-5.3",
               kind + ":" + id, "member id must be non-empty and unique within collection");
      fail_8a1 = true;
    }
  };

  // 2) PointSet (8-A-2)
  for (const auto& ps : spec.point_sets) {
    reg_member(ps.id, "point_set");
    const std::string subj = "point_set:" + ps.id;
    bool ok = true;
    if (ps.points.empty()) {
      ok = false;
    } else {
      for (const auto& pt : ps.points) {
        if (!is_finite_point(pt)) { ok = false; break; }
      }
    }
    if (!ps.crs_id.empty() && ps.crs_id != spec.metadata.crs_id) {
      ok = false;
    }
    if (!ok) {
      add_diag(&rep, "InvalidPointSet", IgdIssueSeverity::Invalid, "8-7.1",
               subj, "PointSet requires >= 1 finite 3D point and CRS consistent with collection");
      fail_8a2 = true;
    }
  }

  // 3) PointCoverage (8-A-3)
  for (const auto& pc : spec.point_coverages) {
    reg_member(pc.id, "point_coverage");
    const std::string subj = "point_coverage:" + pc.id;
    if (!check_common_point_rule(&rep, pc.common_point_rule, subj)) fail_8a3 = true;
    if (check_interpolation_allowed(&rep, pc.interpolation, subj)) {
      if (pc.interpolation != IgdInterpolationMethod::Discrete &&
          pc.interpolation != IgdInterpolationMethod::NearestNeighbor) {
        add_diag(&rep, "IncompatibleInterpolationForCoverage", IgdIssueSeverity::Invalid, "8-7.2",
                 subj, "PointCoverage allows only Discrete or NearestNeighbor interpolation");
        fail_8a3 = true;
      }
    } else {
      fail_8a3 = true;
    }
    bool range_ok = !pc.range_type.empty() && !pc.pairs.empty();
    if (range_ok) {
      for (const auto& pr : pc.pairs) {
        if (!is_finite_point(pr.point) || pr.values.size() != pc.range_type.size()) {
          range_ok = false;
          break;
        }
      }
    }
    if (!range_ok) {
      add_diag(&rep, "InvalidRangeType", IgdIssueSeverity::Invalid, "8-7.2",
               subj, "PointCoverage requires non-empty range_type and matching finite point-value pairs");
      fail_8a3 = true;
    }
    if (pc.feature_oriented_mode != IgdFeatureOrientedMode::None) {
      has_feature_oriented = true;
      if (pc.feature_oriented_mode == IgdFeatureOrientedMode::SingleFeatureCode &&
          (trim(pc.feature_code_attribute).empty() ||
           !has_range_field(pc.range_type, pc.feature_code_attribute))) {
        add_diag(&rep, "InvalidFeatureOrientedImage", IgdIssueSeverity::Invalid, "8-13",
                 subj, "SingleFeatureCode requires feature_code_attribute present in range_type");
        fail_8a8 = true;
      }
    }
  }

  // 4) TINCoverage (8-A-4)
  for (const auto& tc : spec.tin_coverages) {
    reg_member(tc.id, "tin_coverage");
    const std::string subj = "tin_coverage:" + tc.id;
    if (!check_common_point_rule(&rep, tc.common_point_rule, subj)) fail_8a4 = true;
    if (check_interpolation_allowed(&rep, tc.interpolation, subj)) {
      if (tc.interpolation != IgdInterpolationMethod::Barycentric) {
        add_diag(&rep, "IncompatibleInterpolationForCoverage", IgdIssueSeverity::Invalid, "8-7.3",
                 subj, "TINCoverage requires Barycentric interpolation");
        fail_8a4 = true;
      }
    } else {
      fail_8a4 = true;
    }
    if (tc.range_type.empty()) {
      add_diag(&rep, "InvalidRangeType", IgdIssueSeverity::Invalid, "8-7.3",
               subj, "TINCoverage requires non-empty range_type");
      fail_8a4 = true;
    }
    bool tin_ok = tc.vertices.size() >= 3 && !tc.triangles.empty();
    if (tin_ok) {
      for (const auto& v : tc.vertices) {
        if (!is_finite_point(v)) { tin_ok = false; break; }
      }
    }
    if (tin_ok) {
      for (const auto& tri : tc.triangles) {
        if (tri.v0 >= tc.vertices.size() || tri.v1 >= tc.vertices.size() ||
            tri.v2 >= tc.vertices.size() ||
            tri.v0 == tri.v1 || tri.v1 == tri.v2 || tri.v0 == tri.v2) {
          tin_ok = false;
          break;
        }
      }
    }
    if (!tin_ok) {
      add_diag(&rep, "InvalidTinGeometry", IgdIssueSeverity::Invalid, "8-7.3",
               subj, "TINCoverage requires >= 3 finite vertices and valid non-degenerate triangles");
      fail_8a4 = true;
    }
  }

  // 5) GridCoverage (8-A-5 / 8-A-6)
  for (const auto& gc : spec.grid_coverages) {
    reg_member(gc.id, "grid_coverage");
    const std::string subj = "grid_coverage:" + gc.id;
    const bool is_qt = (gc.grid_kind == IgdGridKind::VariableCellQuadTree);
    if (is_qt) has_quadtree_grid = true;
    else has_regular_grid = true;
    bool& grid_fail = is_qt ? fail_8a6 : fail_8a5;

    if (!check_common_point_rule(&rep, gc.common_point_rule, subj)) grid_fail = true;
    if (check_interpolation_allowed(&rep, gc.interpolation, subj)) {
      if (gc.interpolation == IgdInterpolationMethod::Barycentric) {
        add_diag(&rep, "IncompatibleInterpolationForCoverage", IgdIssueSeverity::Invalid, "8-7.4",
                 subj, "Barycentric interpolation is restricted to TINCoverage");
        grid_fail = true;
      }
    } else {
      grid_fail = true;
    }
    if (gc.range_type.empty()) {
      add_diag(&rep, "InvalidRangeType", IgdIssueSeverity::Invalid, "8-7.4",
               subj, "GridCoverage requires non-empty range_type");
      grid_fail = true;
    }
    const bool dim_ok = gc.dimension >= 2;
    const std::size_t dim = dim_ok ? static_cast<std::size_t>(gc.dimension) : 0;
    bool extent_ok = dim_ok && gc.axis_names.size() == dim &&
                     gc.extent_low.size() == dim && gc.extent_high.size() == dim;
    if (extent_ok) {
      for (std::size_t d = 0; d < dim; ++d) {
        if (trim(gc.axis_names[d]).empty() || gc.extent_low[d] > gc.extent_high[d]) {
          extent_ok = false;
          break;
        }
      }
    }
    if (!extent_ok) {
      add_diag(&rep, "InvalidGridExtent", IgdIssueSeverity::Invalid, "8-7.4",
               subj, "GridCoverage requires dimension >= 2, matching axis_names, and low <= high");
      grid_fail = true;
    }

    if (gc.sequencing_rule != IgdSequenceType::Linear &&
        gc.sequencing_rule != IgdSequenceType::Morton) {
      add_diag(&rep, "ProhibitedSequenceType", IgdIssueSeverity::Invalid, "8-7.7.2",
               subj, "S100_IF_Grid sequencingRule allows only linear or Morton");
      grid_fail = true;
    }

    if (is_qt) {
      if (gc.interpolation != IgdInterpolationMethod::NearestNeighbor ||
          gc.sequencing_rule != IgdSequenceType::Morton ||
          !gc.has_cell_index_field || !gc.has_aggregation_level_field) {
        add_diag(&rep, "InvalidQuadTreeGrid", IgdIssueSeverity::Invalid, "8-A-6",
                 subj, "VariableCellQuadTree requires NearestNeighbor, Morton, cell index & aggregation level");
        grid_fail = true;
      }
    }

    if (!gc.start_sequence.empty()) {
      bool ss_ok = extent_ok && gc.start_sequence.size() == dim;
      if (ss_ok) {
        for (std::size_t d = 0; d < dim; ++d) {
          if (gc.start_sequence[d] < gc.extent_low[d] ||
              gc.start_sequence[d] > gc.extent_high[d]) {
            ss_ok = false;
            break;
          }
        }
      }
      if (!ss_ok) {
        add_diag(&rep, "InvalidStartSequence", IgdIssueSeverity::Invalid, "8-7.4",
                 subj, "start_sequence must match dimension and lie within [extent_low, extent_high]");
        grid_fail = true;
      } else if (gc.sequencing_rule == IgdSequenceType::Linear &&
                 gc.scan_direction.size() == dim) {
        for (std::size_t d = 0; d < dim; ++d) {
          const std::string sd = trim(gc.scan_direction[d]);
          if (!sd.empty() && sd[0] == '+' &&
              gc.extent_low[d] < gc.extent_high[d] &&
              gc.start_sequence[d] == gc.extent_high[d]) {
            add_diag(&rep, "IncompatibleStartSequence", IgdIssueSeverity::Warning, "8-7.4",
                     subj, "linear positive scan direction starts at upper grid extent");
            break;
          }
        }
      }
    }

    if (!trim(gc.interpolation_parameters).empty() &&
        gc.interpolation != IgdInterpolationMethod::Biquadratic &&
        gc.interpolation != IgdInterpolationMethod::Bicubic) {
      add_diag(&rep, "UnexpectedInterpolationParameters", IgdIssueSeverity::Warning, "8-7.7.3",
               subj, "interpolationParameters applies only to biquadratic/bicubic interpolation");
    }

    if (gc.grid_kind == IgdGridKind::RegularGrid && gc.has_missing_values &&
        trim(gc.fill_value).empty()) {
      add_diag(&rep, "MissingFillValue", IgdIssueSeverity::Invalid, "8-7.4",
               subj, "RegularGrid with missing values requires non-empty fill_value");
      grid_fail = true;
    }

    if (gc.spatial_ref_kind == IgdSpatialRefKind::Georectified) {
      std::vector<double> test_out;
      const std::vector<double> zero_coords(dim_ok ? dim : 0, 0.0);
      if (!dim_ok || !compute_georectified_position(gc, zero_coords, &test_out)) {
        add_diag(&rep, "InvalidGeorectifiedTransform", IgdIssueSeverity::Invalid, "8-8.1",
                 subj, "Georectified grid requires matching finite origin and non-zero offset_vectors");
        grid_fail = true;
      }
    }

    if (gc.feature_oriented_mode != IgdFeatureOrientedMode::None) {
      has_feature_oriented = true;
      if (gc.feature_oriented_mode == IgdFeatureOrientedMode::SingleFeatureCode &&
          (trim(gc.feature_code_attribute).empty() ||
           !has_range_field(gc.range_type, gc.feature_code_attribute))) {
        add_diag(&rep, "InvalidFeatureOrientedImage", IgdIssueSeverity::Invalid, "8-13",
                 subj, "SingleFeatureCode requires feature_code_attribute present in range_type");
        fail_8a8 = true;
      }
    }
  }

  // 6) Tiling schemes (§8-6, 8-A-7)
  if (spec.tiling_schemes.size() > 1) {
    add_diag(&rep, "MultipleTilingSchemes", IgdIssueSeverity::Invalid, "8-6",
             "tiling_scheme", "at most one S100_TilingScheme is allowed per collection");
    fail_8a7 = true;
  }
  std::unordered_set<std::string> tile_ids;
  for (const auto& ts : spec.tiling_schemes) {
    for (const auto& tile : ts.tiles) {
      if (trim(tile.tile_id).empty()) {
        add_diag(&rep, "InvalidTileDefinition", IgdIssueSeverity::Invalid, "8-6",
                 "tile", "tile_id must not be empty");
        fail_8a7 = true;
      } else if (!tile_ids.insert(tile.tile_id).second) {
        add_diag(&rep, "DuplicateTileId", IgdIssueSeverity::Invalid, "8-6",
                 "tile:" + tile.tile_id, "duplicate tile_id within collection");
        fail_8a7 = true;
      }
      if (trim(tile.size_desc).empty() || trim(tile.position_desc).empty() ||
          trim(tile.density_desc).empty()) {
        add_diag(&rep, "InvalidTileDefinition", IgdIssueSeverity::Invalid, "8-6",
                 "tile:" + tile.tile_id, "tile requires non-empty size, position, and density descriptions");
        fail_8a7 = true;
      }
    }
  }

  // 7) Appendix 8-A summary (8-A-1 .. 8-A-8)
  auto st = [](bool present, bool failed) -> std::string {
    if (!present) return "NotApplicable";
    return failed ? "Fail" : "Pass";
  };
  rep.appendix_8a_summary = {
      {"8-A-1", "Collection Metadata", fail_8a1 ? "Fail" : "Pass"},
      {"8-A-2", "PointSet", st(!spec.point_sets.empty(), fail_8a2)},
      {"8-A-3", "PointCoverage", st(!spec.point_coverages.empty(), fail_8a3)},
      {"8-A-4", "TINCoverage", st(!spec.tin_coverages.empty(), fail_8a4)},
      {"8-A-5", "Regular GridCoverage", st(has_regular_grid, fail_8a5)},
      {"8-A-6", "QuadTree GridCoverage", st(has_quadtree_grid, fail_8a6)},
      {"8-A-7", "Tiling Scheme", st(!spec.tiling_schemes.empty(), fail_8a7)},
      {"8-A-8", "Feature-Oriented Imagery", st(has_feature_oriented, fail_8a8)},
  };

  if (rep.invalid_issue_count > 0) {
    rep.verdict = IgdVerdict::Invalid;
  } else if (rep.warning_issue_count > 0) {
    rep.verdict = IgdVerdict::Warning;
  } else {
    rep.verdict = IgdVerdict::Valid;
  }
  return rep;
}

bool parse_imagery_gridded_data_ini(std::string_view text,
                                    ImageryGriddedDataSpec* out,
                                    std::string* error) {
  if (!out) return false;
  ImageryGriddedDataSpec spec;

  enum class SecKind {
    None,
    Collection,
    PointSet,
    PointCoverage,
    TinCoverage,
    GridCoverage,
    TilingScheme,
    Tile
  };

  SecKind sec = SecKind::None;
  std::size_t idx = 0;
  std::size_t tile_scheme_idx = 0;
  std::size_t tile_idx = 0;

  std::istringstream iss{std::string(text)};
  std::string line;
  int line_no = 0;
  auto fail = [&](const std::string& msg) -> bool {
    if (error) *error = "line " + std::to_string(line_no) + ": " + msg;
    return false;
  };

  while (std::getline(iss, line)) {
    ++line_no;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const std::string t = trim(line);
    if (t.empty() || t[0] == '#' || t[0] == ';') continue;

    if (t.front() == '[' && t.back() == ']') {
      const std::string hdr = trim(std::string_view(t).substr(1, t.size() - 2));
      if (hdr == "collection") {
        sec = SecKind::Collection;
      } else if (hdr.rfind("point_set.", 0) == 0 && hdr.size() > 10) {
        IgdPointSet ps;
        ps.id = hdr.substr(10);
        spec.point_sets.push_back(std::move(ps));
        sec = SecKind::PointSet;
        idx = spec.point_sets.size() - 1;
      } else if (hdr.rfind("point_coverage.", 0) == 0 && hdr.size() > 15) {
        IgdPointCoverage pc;
        pc.id = hdr.substr(15);
        spec.point_coverages.push_back(std::move(pc));
        sec = SecKind::PointCoverage;
        idx = spec.point_coverages.size() - 1;
      } else if (hdr.rfind("tin_coverage.", 0) == 0 && hdr.size() > 13) {
        IgdTinCoverage tc;
        tc.id = hdr.substr(13);
        spec.tin_coverages.push_back(std::move(tc));
        sec = SecKind::TinCoverage;
        idx = spec.tin_coverages.size() - 1;
      } else if (hdr.rfind("grid_coverage.", 0) == 0 && hdr.size() > 14) {
        IgdGridCoverage gc;
        gc.id = hdr.substr(14);
        spec.grid_coverages.push_back(std::move(gc));
        sec = SecKind::GridCoverage;
        idx = spec.grid_coverages.size() - 1;
      } else if (hdr.rfind("tiling_scheme.", 0) == 0 && hdr.size() > 14) {
        IgdTilingScheme ts;
        ts.scheme_id = hdr.substr(14);
        spec.tiling_schemes.push_back(std::move(ts));
        sec = SecKind::TilingScheme;
        idx = spec.tiling_schemes.size() - 1;
      } else if (hdr.rfind("tile.", 0) == 0 && hdr.size() > 5) {
        if (spec.tiling_schemes.empty()) {
          IgdTilingScheme ts;
          ts.scheme_id = "default";
          spec.tiling_schemes.push_back(std::move(ts));
        }
        tile_scheme_idx = spec.tiling_schemes.size() - 1;
        IgdTile tile;
        tile.tile_id = hdr.substr(5);
        spec.tiling_schemes[tile_scheme_idx].tiles.push_back(std::move(tile));
        tile_idx = spec.tiling_schemes[tile_scheme_idx].tiles.size() - 1;
        sec = SecKind::Tile;
      } else {
        return fail("unknown section '[" + hdr + "]'");
      }
      continue;
    }

    const std::size_t eq = t.find('=');
    if (eq == std::string::npos) return fail("expected key = value");
    const std::string key = to_lower_ascii(trim(std::string_view(t).substr(0, eq)));
    const std::string val = trim(std::string_view(t).substr(eq + 1));

    switch (sec) {
      case SecKind::None:
        return fail("key outside any section");
      case SecKind::Collection:
        if (key == "collection_id") spec.metadata.collection_id = val;
        else if (key == "identification_metadata") spec.metadata.identification_metadata = val;
        else if (key == "content_metadata") spec.metadata.content_metadata = val;
        else if (key == "crs_id") spec.metadata.crs_id = val;
        else if (key == "structural_metadata") spec.metadata.structural_metadata = val;
        else if (key == "acquisition_metadata") spec.metadata.acquisition_metadata = val;
        else if (key == "quality_metadata") spec.metadata.quality_metadata = val;
        else return fail("unknown [collection] key '" + key + "'");
        break;
      case SecKind::PointSet: {
        auto& ps = spec.point_sets[idx];
        if (key == "crs_id") ps.crs_id = val;
        else if (key == "points") {
          for (const auto& entry : split_trimmed(val, ';')) {
            IgdPoint3D pt;
            if (!parse_point3d(entry, &pt)) return fail("invalid point '" + entry + "'");
            ps.points.push_back(pt);
          }
        } else return fail("unknown [point_set] key '" + key + "'");
        break;
      }
      case SecKind::PointCoverage: {
        auto& pc = spec.point_coverages[idx];
        if (key == "range_type") {
          if (!parse_range_fields(val, &pc.range_type)) return fail("invalid range_type");
        } else if (key == "common_point_rule") {
          if (!parse_common_point_rule(val, &pc.common_point_rule)) return fail("invalid common_point_rule");
        } else if (key == "interpolation") {
          if (!parse_interpolation(val, &pc.interpolation)) return fail("invalid interpolation");
        } else if (key == "domain_extent") {
          pc.domain_extent = val;
        } else if (key == "pairs") {
          for (const auto& entry : split_trimmed(val, ';')) {
            const std::size_t bar = entry.find('|');
            if (bar == std::string::npos) return fail("invalid pairs entry '" + entry + "'");
            IgdPointValuePair pr;
            if (!parse_point3d(std::string_view(entry).substr(0, bar), &pr.point)) {
              return fail("invalid pair point");
            }
            pr.values = split_trimmed(std::string_view(entry).substr(bar + 1), ',');
            pc.pairs.push_back(std::move(pr));
          }
        } else if (key == "feature_oriented_mode") {
          if (!parse_feature_oriented_mode(val, &pc.feature_oriented_mode)) return fail("invalid feature_oriented_mode");
        } else if (key == "feature_code_attribute") {
          pc.feature_code_attribute = val;
        } else return fail("unknown [point_coverage] key '" + key + "'");
        break;
      }
      case SecKind::TinCoverage: {
        auto& tc = spec.tin_coverages[idx];
        if (key == "range_type") {
          if (!parse_range_fields(val, &tc.range_type)) return fail("invalid range_type");
        } else if (key == "common_point_rule") {
          if (!parse_common_point_rule(val, &tc.common_point_rule)) return fail("invalid common_point_rule");
        } else if (key == "interpolation") {
          if (!parse_interpolation(val, &tc.interpolation)) return fail("invalid interpolation");
        } else if (key == "vertices") {
          for (const auto& entry : split_trimmed(val, ';')) {
            IgdPoint3D pt;
            if (!parse_point3d(entry, &pt)) return fail("invalid vertex '" + entry + "'");
            tc.vertices.push_back(pt);
          }
        } else if (key == "triangles") {
          for (const auto& entry : split_trimmed(val, ';')) {
            const auto parts = split_trimmed(entry, ',');
            if (parts.size() != 3) return fail("invalid triangle '" + entry + "'");
            int a = 0, b = 0, c = 0;
            if (!parse_int(parts[0], &a) || !parse_int(parts[1], &b) || !parse_int(parts[2], &c) ||
                a < 0 || b < 0 || c < 0) {
              return fail("invalid triangle indices");
            }
            tc.triangles.push_back(IgdTinTriangle{
                static_cast<std::size_t>(a), static_cast<std::size_t>(b), static_cast<std::size_t>(c)});
          }
        } else return fail("unknown [tin_coverage] key '" + key + "'");
        break;
      }
      case SecKind::GridCoverage: {
        auto& gc = spec.grid_coverages[idx];
        if (key == "grid_kind") {
          const std::string k = to_lower_ascii(val);
          if (k == "regulargrid" || k == "regular_grid" || k == "regular") gc.grid_kind = IgdGridKind::RegularGrid;
          else if (k == "variablecellquadtree" || k == "variable_cell_quad_tree" || k == "quadtree") gc.grid_kind = IgdGridKind::VariableCellQuadTree;
          else if (k == "georeferenceablegrid" || k == "georeferenceable_grid") gc.grid_kind = IgdGridKind::GeoreferenceableGrid;
          else return fail("invalid grid_kind '" + val + "'");
        } else if (key == "spatial_ref_kind") {
          const std::string k = to_lower_ascii(val);
          if (k == "georectified") gc.spatial_ref_kind = IgdSpatialRefKind::Georectified;
          else if (k == "georeferenced") gc.spatial_ref_kind = IgdSpatialRefKind::Georeferenced;
          else if (k == "georeferenceable") gc.spatial_ref_kind = IgdSpatialRefKind::Georeferenceable;
          else return fail("invalid spatial_ref_kind '" + val + "'");
        } else if (key == "dimension") {
          if (!parse_int(val, &gc.dimension)) return fail("invalid dimension");
        } else if (key == "axis_names") {
          gc.axis_names = split_trimmed(val, ',');
        } else if (key == "extent_low") {
          for (const auto& p : split_trimmed(val, ',')) {
            std::int64_t v = 0;
            if (!parse_int64(p, &v)) return fail("invalid extent_low");
            gc.extent_low.push_back(v);
          }
        } else if (key == "extent_high") {
          for (const auto& p : split_trimmed(val, ',')) {
            std::int64_t v = 0;
            if (!parse_int64(p, &v)) return fail("invalid extent_high");
            gc.extent_high.push_back(v);
          }
        } else if (key == "sequencing_rule") {
          if (!parse_sequence_type(val, &gc.sequencing_rule)) return fail("invalid sequencing_rule");
        } else if (key == "scan_direction") {
          gc.scan_direction = split_trimmed(val, ',');
        } else if (key == "start_sequence") {
          for (const auto& p : split_trimmed(val, ',')) {
            std::int64_t v = 0;
            if (!parse_int64(p, &v)) return fail("invalid start_sequence");
            gc.start_sequence.push_back(v);
          }
        } else if (key == "range_type") {
          if (!parse_range_fields(val, &gc.range_type)) return fail("invalid range_type");
        } else if (key == "common_point_rule") {
          if (!parse_common_point_rule(val, &gc.common_point_rule)) return fail("invalid common_point_rule");
        } else if (key == "interpolation") {
          if (!parse_interpolation(val, &gc.interpolation)) return fail("invalid interpolation");
        } else if (key == "interpolation_parameters") {
          gc.interpolation_parameters = val;
        } else if (key == "has_missing_values") {
          if (!parse_bool(val, &gc.has_missing_values)) return fail("invalid has_missing_values");
        } else if (key == "fill_value") {
          gc.fill_value = val;
        } else if (key == "origin") {
          for (const auto& p : split_trimmed(val, ',')) {
            double v = 0.0;
            if (!parse_double(p, &v)) return fail("invalid origin");
            gc.origin.push_back(v);
          }
        } else if (key == "offset_vectors") {
          for (const auto& vec_s : split_trimmed(val, ';')) {
            std::vector<double> vec;
            for (const auto& p : split_trimmed(vec_s, ',')) {
              double v = 0.0;
              if (!parse_double(p, &v)) return fail("invalid offset_vectors");
              vec.push_back(v);
            }
            gc.offset_vectors.push_back(std::move(vec));
          }
        } else if (key == "has_cell_index_field") {
          if (!parse_bool(val, &gc.has_cell_index_field)) return fail("invalid has_cell_index_field");
        } else if (key == "has_aggregation_level_field") {
          if (!parse_bool(val, &gc.has_aggregation_level_field)) return fail("invalid has_aggregation_level_field");
        } else if (key == "feature_oriented_mode") {
          if (!parse_feature_oriented_mode(val, &gc.feature_oriented_mode)) return fail("invalid feature_oriented_mode");
        } else if (key == "feature_code_attribute") {
          gc.feature_code_attribute = val;
        } else return fail("unknown [grid_coverage] key '" + key + "'");
        break;
      }
      case SecKind::TilingScheme: {
        auto& ts = spec.tiling_schemes[idx];
        if (key == "kind") {
          const std::string k = to_lower_ascii(val);
          if (k == "simplegrid" || k == "simple_grid") ts.kind = IgdTilingSchemeKind::SimpleGrid;
          else if (k == "variabledensitysimplegrid" || k == "variable_density_simple_grid") ts.kind = IgdTilingSchemeKind::VariableDensitySimpleGrid;
          else if (k == "variabletilesize" || k == "variable_tile_size") ts.kind = IgdTilingSchemeKind::VariableTileSize;
          else if (k == "polygonaltiles" || k == "polygonal_tiles") ts.kind = IgdTilingSchemeKind::PolygonalTiles;
          else return fail("invalid tiling scheme kind '" + val + "'");
        } else return fail("unknown [tiling_scheme] key '" + key + "'");
        break;
      }
      case SecKind::Tile: {
        auto& tile = spec.tiling_schemes[tile_scheme_idx].tiles[tile_idx];
        if (key == "size_desc") tile.size_desc = val;
        else if (key == "position_desc") tile.position_desc = val;
        else if (key == "density_desc") tile.density_desc = val;
        else return fail("unknown [tile] key '" + key + "'");
        break;
      }
    }
  }

  *out = std::move(spec);
  return true;
}

bool load_imagery_gridded_data_file(const std::filesystem::path& path,
                                    ImageryGriddedDataSpec* out,
                                    std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "cannot open file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_imagery_gridded_data_ini(oss.str(), out, error);
}

std::string format_imagery_gridded_data_text(const ImageryGriddedDataReport& report) {
  std::ostringstream oss;
  const char* vstr = (report.verdict == IgdVerdict::Valid)
                         ? "VALID"
                         : (report.verdict == IgdVerdict::Warning ? "WARNING" : "INVALID");
  oss << "S-100 Part 8 Imagery & Gridded Data Audit\n";
  oss << "Collection: " << report.collection_id << " (CRS: " << report.crs_id << ")\n";
  oss << "Verdict: " << vstr << "\n";
  oss << "Members: PointSets=" << report.point_set_count
      << " PointCoverages=" << report.point_coverage_count
      << " TinCoverages=" << report.tin_coverage_count
      << " GridCoverages=" << report.grid_coverage_count
      << " TilingSchemes=" << report.tiling_scheme_count
      << " Tiles=" << report.tile_count << "\n";
  oss << "Issues: Invalid=" << report.invalid_issue_count
      << " Warning=" << report.warning_issue_count << "\n";
  oss << "Appendix 8-A:\n";
  for (const auto& c : report.appendix_8a_summary) {
    oss << "  " << c.id << " (" << c.title << "): " << c.status << "\n";
  }
  for (const auto& d : report.diagnostics) {
    oss << "  [" << (d.severity == IgdIssueSeverity::Invalid ? "INVALID" : "WARNING")
        << "] " << d.code << " (§" << d.clause << ") " << d.subject
        << ": " << d.detail << "\n";
  }
  return oss.str();
}

} // namespace s100
