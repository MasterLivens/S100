#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class ImIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class ImVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class ImCellGeometry : std::uint8_t {
  Point = 1,
  Area = 2,
  Voxel = 3
};

enum class ImContentKind : std::uint8_t {
  Coverage = 1,
  Image = 2
};

enum class ImTransferFunctionType : std::uint8_t {
  Unspecified = 0,
  Linear = 1,
  Logarithmic = 2,
  Exponential = 3
};

enum class ImSuitability : std::uint8_t {
  Suitable = 1,
  Conditional = 2,
  Unsuitable = 3
};

struct ImPackageDescriptor {
  std::string prefix;   // 14 Table 4b-1 bi-alpha codes: MD, MI, DQ, QE, CI, LI, LE, EX, GM, MX, PT, RS, SC, SV
  std::string standard; // e.g. "ISO 19115-1", "ISO 19115-2", "ISO 19157", ...
};

struct ImGcp {
  std::string gcp_id;
  double grid_x{0.0};
  double grid_y{0.0};
  double geo_lon{0.0};        // [-180, 180]
  double geo_lat{0.0};        // [-90, 90]
  bool has_accuracy_m{false};
  double accuracy_m{0.0};     // >= 0
};

struct ImGeorectified {
  bool present{false};
  bool check_point_availability{false};
  ImCellGeometry cell_geometry{ImCellGeometry::Area};
  bool transformation_dimension_availability{false};
  std::vector<ImGcp> gcps;
};

struct ImGeoreferenceable {
  bool present{false};
  bool control_point_availability{false};
  bool orientation_parameter_availability{false};
  std::string geolocation_info_id;
};

struct ImBand {
  std::string band_id;
  std::string units;
  bool has_min_value{false};
  double min_value{0.0};
  bool has_max_value{false};
  double max_value{0.0};
  int bits_per_value{0}; // Must be > 0
  bool has_peak_response{false};
  double peak_response{0.0};
  ImTransferFunctionType transfer_function{ImTransferFunctionType::Unspecified};
};

struct ImRangeElementDescription {
  std::string name;
  std::string definition;
  std::vector<std::string> range_elements; // >= 1
};

struct ImContentInfo {
  bool present{false};
  ImContentKind kind{ImContentKind::Coverage};
  std::string attribute_description; // Required
  std::string content_type;          // image | thematicClassification | physicalMeasurement |
                                     // auxilliaryInformation | qualityInformation | referenceInformation |
                                     // modelResult | coordinate
  bool has_cloud_cover{false};
  double cloud_cover_percentage{0.0}; // [0, 100]
  std::vector<ImBand> bands;
  std::vector<ImRangeElementDescription> range_elements;
};

struct ImCoverageResult {
  std::string result_id;
  std::string spatial_representation_type; // grid | vector | tin | stereoModel
  std::string result_format;
  std::string result_file;
};

struct ImUsability {
  std::string usability_id;
  std::string target_application;
  ImSuitability suitability{ImSuitability::Suitable};
  std::string summary;
};

struct ImProcessStep {
  std::string step_id;
  std::string description;
  std::string date_time; // ISO-8601
  // LE_Processing:
  std::string processing_id;
  std::string software_reference;
  std::string procedure_description;
  std::string runtime_parameters;
  // LE_Algorithm:
  std::string algorithm_id;
  std::string algorithm_citation;
  std::string algorithm_description;
  // LE_ProcessStepReport:
  std::string report_name;
  std::string report_file_type;
  // LE_Source:
  std::string source_id;
  std::string source_processed_level;
  bool has_source_resolution_m{false};
  double source_resolution_m{0.0};
};

struct ImPlatform {
  std::string platform_id;
  std::string description;
};

struct ImInstrument {
  std::string instrument_id;
  std::string instrument_type;
  std::string mounted_on_platform_id; // Must resolve to ImPlatform if non-empty
};

struct ImOperation {
  std::string operation_id;
  std::string description;
  std::string status; // completed | onGoing | planned | underDevelopment
};

struct ImObjective {
  std::string objective_id;
  std::string objective_type;
  std::string function;
};

struct ImRequirement {
  std::string requirement_id;
  std::string priority; // critical | highImportance | mediumImportance | lowImportance
};

struct ImPlan {
  std::string plan_type; // point | swath | area
  std::string status;
};

struct ImEvent {
  std::string event_id;
  std::string trigger;  // manual | preProgrammed | sensor
  std::string context;  // acquisition | pass | wayPoint
  std::string sequence; // instantaneous | start | end
  std::string time_iso;
};

struct ImPlatformPass {
  std::string pass_id;
  std::string related_event_id; // Must resolve to ImEvent if non-empty
};

struct ImAcquisitionInfo {
  std::vector<ImPlatform> platforms;
  std::vector<ImInstrument> instruments;
  std::vector<ImOperation> operations;
  std::vector<ImObjective> objectives;
  std::vector<ImRequirement> requirements;
  std::vector<ImPlan> plans;
  std::vector<ImEvent> events;
  std::vector<ImPlatformPass> passes;
};

struct ImageryGriddedMetadataSpec {
  std::string file_identifier;          // Required
  std::string dataset_title;            // Required
  std::string product_specification;    // Required (e.g. S-102, S-104, S-111, S-61)
  std::string metadata_standard_name{"ISO 19115-2"};
  std::string date_stamp;               // Required YYYY-MM-DD
  std::string reference_system;         // Optional
  std::vector<std::string> used_packages; // Validated against Table 4b-1 14 prefixes
  ImGeorectified georectified;
  ImGeoreferenceable georeferenceable;
  ImContentInfo content;
  std::vector<ImCoverageResult> coverage_results;
  std::vector<ImUsability> usabilities;
  std::vector<ImProcessStep> process_steps;
  ImAcquisitionInfo acquisition;
};

struct ImDiagnostic {
  std::string code; // UnknownPackagePrefix, MissingHeaderField, InvalidDateStamp,
                    // MissingSpatialRepresentation, MissingCheckPoints, InvalidGcpCoordinate,
                    // MissingGeolocationInfo, InvalidBandBits, InvalidBandRange, InvalidCloudCover,
                    // InvalidRangeElement, UnsuitableForApplication, DuplicateIdentifier,
                    // UnresolvedPlatformRef, UnresolvedEventRef
  ImIssueSeverity severity{ImIssueSeverity::Invalid};
  std::string subject;
  std::string detail;
};

struct ImageryGriddedMetadataReport {
  ImVerdict verdict{ImVerdict::Valid};
  std::string file_identifier;
  std::string dataset_title;
  std::string product_specification;
  std::string metadata_standard_name;
  std::string date_stamp;
  std::string reference_system;
  std::vector<ImPackageDescriptor> resolved_packages;
  std::size_t gcp_count{0};
  std::size_t band_count{0};
  std::size_t range_element_count{0};
  std::size_t process_step_count{0};
  std::size_t platform_count{0};
  std::size_t instrument_count{0};
  std::size_t event_count{0};
  std::size_t pass_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<ImDiagnostic> diagnostics;
};

// Table 4b-1 bi-alpha package registry lookup
bool lookup_part4b_package(std::string_view prefix, ImPackageDescriptor* out);
const std::vector<ImPackageDescriptor>& part4b_package_registry();

ImageryGriddedMetadataReport evaluate_imagery_gridded_metadata(const ImageryGriddedMetadataSpec& spec);

bool parse_imagery_gridded_metadata_ini(std::string_view text,
                                        ImageryGriddedMetadataSpec* out,
                                        std::string* error = nullptr);
bool load_imagery_gridded_metadata_file(const std::filesystem::path& path,
                                        ImageryGriddedMetadataSpec* out,
                                        std::string* error = nullptr);

std::string format_imagery_gridded_metadata_text(const ImageryGriddedMetadataReport& report);

} // namespace s100
