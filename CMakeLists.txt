cmake_minimum_required(VERSION 3.16)
project(s100-chart VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(S100_BUILD_VIEWER "Build Qt6 map viewer" ON)
option(S100_ENCDOTNET_ORACLE "Optional EncDotNet soft-oracle ctest (warn-only; OFF in CI)" OFF)

add_subdirectory(third_party)

# Prefer HDF Group config package (Windows zip); fall back to FindHDF5 module (Linux apt).
find_package(HDF5 CONFIG QUIET COMPONENTS C shared)
if(HDF5_FOUND)
  set(S100_HDF5_LIBS hdf5::hdf5-shared)
else()
  find_package(HDF5 REQUIRED COMPONENTS C)
  set(S100_HDF5_LIBS ${HDF5_LIBRARIES})
  include_directories(${HDF5_INCLUDE_DIRS})
endif()

# IHO-S164-SIG — S-100 Part 15 signature verification (docs/part15-signature-contract.md).
find_package(OpenSSL 3.0 REQUIRED COMPONENTS Crypto)
add_library(s100_security
  src/security/sse_map.cpp
  src/security/trust_store.cpp
  src/security/openssl_certs.cpp
  src/security/iho_root_embed.cpp
  src/security/verify.cpp
)
target_include_directories(s100_security PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_include_directories(s100_security PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/security)
target_link_libraries(s100_security PUBLIC OpenSSL::Crypto PRIVATE s100_pugixml)
target_compile_definitions(s100_security PRIVATE
  OPENSSL_API_COMPAT=30000
  OPENSSL_NO_DEPRECATED)

add_library(s100_core
  src/core/iso8211.cpp
  src/core/layer.cpp
  src/core/pick.cpp
  src/core/load.cpp
  src/core/hdf5_product.cpp
  src/core/hdf5_s104.cpp
  src/core/hdf5_s111.cpp
  src/core/gml_s124.cpp
  src/core/feature_catalogue.cpp
  src/core/portrayal_catalogue.cpp
  src/core/drawing_instructions.cpp
  src/core/scale_filter.cpp
  src/core/draw_order.cpp
  src/core/viewing_group_filter.cpp
  src/core/timeline.cpp
  src/core/host_adapter.cpp
  src/core/portrayal_engine.cpp
  src/core/exchange_set.cpp
  src/core/s101_update.cpp
  src/core/session.cpp
  src/core/sysdb.cpp
  src/core/dataset_selection.cpp
  src/core/dataset_masks.cpp
  src/core/dataset_render_plan.cpp
  src/core/overscale_nodata.cpp
  src/core/sysdb_overlays.cpp
  src/core/enhanced_safety_contour.cpp
  src/core/water_level_adjustment.cpp
  src/core/sysdb_pick_report.cpp
  src/core/date_dependent.cpp
  src/core/gridded_temporal_thinning.cpp
  src/core/navwarn_manager.cpp
  src/core/imo_legend.cpp
  src/core/update_status_report.cpp
  src/core/update_review.cpp
  src/core/graphical_index.cpp
  src/core/alerts.cpp
  src/core/display_calibration.cpp
  src/core/support_files.cpp
  src/core/tidal_stream_panel.cpp
  src/core/catalogue_registry.cpp
  src/core/context_parameters.cpp
  src/core/dataset_overlaps.cpp
  src/core/projected_data.cpp
  src/core/dual_fuel.cpp
  src/core/language_selection.cpp
  src/core/official_priority.cpp
  src/core/data_limits.cpp
  src/core/pick_governance.cpp
  src/core/wla_route.cpp
  src/core/check_area_extension.cpp
  src/core/import_sse.cpp
  src/core/colour_tolerance.cpp
  src/core/physical_display.cpp
  src/core/manual_update_catalogue.cpp
  src/core/display_controls.cpp
  src/core/dataset_updating.cpp
  src/core/interoperability_catalogue.cpp
  src/core/language_packs.cpp
  src/core/online_data_exchange.cpp
  src/core/data_quality.cpp
  src/core/crs.cpp
  src/core/data_protection_permits.cpp
  src/core/gml_data_format.cpp
  src/core/imagery_gridded_metadata.cpp
  src/core/core_metadata.cpp
  src/core/spatial_schema.cpp
  src/core/gfm.cpp
  src/core/imagery_gridded_data.cpp
  src/core/conceptual_schema.cpp
  src/core/product_specifications.cpp
  src/core/register_management.cpp
  src/core/concept_data_dictionary.cpp
  src/core/portrayal_register.cpp
  src/core/maintenance_procedures.cpp
  src/core/harmonised_portrayal.cpp
  src/core/geodetic_accuracy.cpp
  src/core/invalid_features.cpp
  src/core/largest_scale_hazards.cpp
  src/core/polar_regions.cpp
  src/core/special_conditions.cpp
  src/core/safety_contour_detection.cpp
  src/core/dual_fuel_testing.cpp
  src/core/safety_contour_wla.cpp
  src/core/mariner_selections.cpp
  src/core/safety_contour_display.cpp
  src/core/safety_depth_shallow_labels.cpp
  src/core/scale_nav_purpose.cpp
  src/core/wla_display_operation.cpp
  src/core/mode_orientation_bars.cpp
  src/core/symbols_redraw_legend.cpp
  src/core/feature_info_pick.cpp
  src/core/radar_overlay_chart1.cpp
  src/core/nav_hazards_basic.cpp
  src/core/interop_portrayal.cpp
  src/core/dual_fuel_display_pick.cpp
  src/core/display_priorities.cpp
  src/core/date_dependent_display.cpp
  src/core/display_settings_extras.cpp
  src/core/enc_viewing_groups.cpp
  src/core/data_services_status.cpp
  src/core/multi_provider_permits.cpp
  src/core/manual_updates_audit.cpp
  src/core/senc_permit_lifecycle.cpp
  src/core/catalogue_loading_audit.cpp
  src/core/unencrypted_dataset_updates.cpp
  src/core/s104_dcf_validation.cpp
  src/core/s111_dcf_validation.cpp
  src/core/s124_gml_governance.cpp
  src/core/s102_tiling_governance.cpp
  src/core/s101_ps_governance.cpp
  src/core/powerup.cpp
)
target_include_directories(s100_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(s100_core PUBLIC s100_security PRIVATE s100_pugixml s100_lua ${S100_HDF5_LIBS})  # Qt-free (contract rule 4)
target_compile_definitions(s100_core PUBLIC
  S100_VERSION="${PROJECT_VERSION}"
  S100_CATALOGUE_ROOT="${CMAKE_SOURCE_DIR}"
  S100_POWERUP_SMOKE_EXCHANGE="${CMAKE_SOURCE_DIR}/testdata/s101/signatures/positive"
  S100_POWERUP_TEST_SA="${CMAKE_SOURCE_DIR}/testdata/s101/signatures/keys/test_sa.crt")
if(DEFINED HDF5_DEFINITIONS)
  target_compile_definitions(s100_core PRIVATE ${HDF5_DEFINITIONS})
endif()
if(HDF5_FOUND AND TARGET hdf5::hdf5-shared)
  # CONFIG package already carries includes
elseif(HDF5_INCLUDE_DIRS)
  target_include_directories(s100_core PRIVATE ${HDF5_INCLUDE_DIRS})
endif()

add_executable(s100_cli src/cli/main.cpp)
target_link_libraries(s100_cli PRIVATE s100_core)
# Relative to resolve_catalogue_root() (IHO-S164-POWERUP-INSTALL-PREFIX).
target_compile_definitions(s100_cli PRIVATE
  S100_DEFAULT_FC="catalogues/S-101/S-101_FC_2.0.0.xml"
  S100_DEFAULT_PC="catalogues/S-101/PC_2.0.0"
  S100_DEFAULT_S111_FC="catalogues/S-111/S-111_FC_2.0.0.xml"
  S100_DEFAULT_S111_PC="catalogues/S-111/PC_2.0.0"
  S100_DEFAULT_S124_FC="catalogues/S-124/S-124_FC_2.0.0.xml"
  S100_DEFAULT_S124_PC="catalogues/S-124/PC_2.0.0")

enable_testing()
add_executable(s100_tests
  tests/test_load.cpp
  tests/test_pick.cpp
  tests/test_layers.cpp
  tests/test_fixtures_pick.cpp
  tests/test_aggregates.cpp
  tests/test_chs_bounds.cpp
  tests/test_fc_primitives.cpp
  tests/test_layers_all_cells.cpp
  tests/test_attributes.cpp
  tests/test_soundings.cpp
  tests/test_feature_catalogue.cpp
  tests/test_exchange_set.cpp
  tests/test_s101_font_size.cpp
  tests/test_s101_font_unit.cpp
  tests/test_sysdb_import.cpp
  tests/test_coverage_scale.cpp
  tests/test_annex_e_select.cpp
  tests/test_annex_e_masks.cpp
  tests/test_annex_e_render.cpp
  tests/test_overscale_nodata.cpp
  tests/test_sysdb_overlays.cpp
  tests/test_enhanced_safety_contour.cpp
  tests/test_water_level_adjustment.cpp
  tests/test_sysdb_pick_report.cpp
  tests/test_date_dependent.cpp
  tests/test_s102.cpp
  tests/test_s104.cpp
  tests/test_s111.cpp
  tests/test_s124.cpp
  tests/test_pc_wire_111_124.cpp
  tests/test_session_pick.cpp
  tests/test_associations.cpp
  tests/test_scamin_filter.cpp
  tests/test_display_priority_order.cpp
  tests/test_timeline_ui.cpp
  tests/test_update_robustness.cpp
  tests/test_cancel_reissue.cpp
  tests/test_edition_hardening.cpp
  tests/test_exchange_signature.cpp
  tests/test_exchange_signature_producer.cpp
  tests/test_exchange_signature_cn_shape.cpp
  tests/test_exchange_signature_aggregator.cpp
  tests/test_powerup_self_check.cpp
  tests/test_powerup_install_prefix.cpp
  tests/support/dataset_digest.cpp
  tests/support/sha256.cpp
)
target_link_libraries(s100_tests PRIVATE s100_core ${S100_HDF5_LIBS})
if(DEFINED HDF5_DEFINITIONS)
  target_compile_definitions(s100_tests PRIVATE ${HDF5_DEFINITIONS})
endif()
if(HDF5_FOUND AND TARGET hdf5::hdf5-shared)
  # CONFIG package already carries includes
elseif(HDF5_INCLUDE_DIRS)
  target_include_directories(s100_tests PRIVATE ${HDF5_INCLUDE_DIRS})
endif()
target_include_directories(s100_tests PRIVATE ${CMAKE_SOURCE_DIR}/tests)
target_compile_definitions(s100_tests PRIVATE CMAKE_SOURCE_DIR_STR="${CMAKE_SOURCE_DIR}")
target_compile_definitions(s100_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
target_compile_definitions(s100_tests PRIVATE "S100_CLI_PATH=\"$<TARGET_FILE:s100_cli>\"")
add_dependencies(s100_tests s100_cli)
add_test(NAME timeline_ui COMMAND s100_tests timeline_ui)
add_test(NAME s100_tests COMMAND s100_tests)
add_test(NAME s101_font_size COMMAND s100_tests s101_font_size)
add_test(NAME s101_font_unit COMMAND s100_tests s101_font_unit)
# IHO-S100-SYSDB-IMPORT — MUST NOT SKIP, Linux + Windows.
add_test(NAME s100_sysdb_import COMMAND s100_tests s100_sysdb_import)
# IHO-S100-COVERAGE-SCALE — MUST NOT SKIP, Linux + Windows.
add_test(NAME s100_coverage_scale COMMAND s100_tests s100_coverage_scale)
add_test(NAME s100_annex_e_select COMMAND s100_tests s100_annex_e_select)
add_test(NAME s100_annex_e_masks COMMAND s100_tests s100_annex_e_masks)
add_test(NAME s100_annex_e_render COMMAND s100_tests s100_annex_e_render)
add_test(NAME s100_overscale_nodata COMMAND s100_tests s100_overscale_nodata)
add_test(NAME s100_sysdb_overlays COMMAND s100_tests s100_sysdb_overlays)
add_test(NAME s100_enhanced_safety_contour COMMAND s100_tests s100_enhanced_safety_contour)
add_test(NAME s100_water_level_adjustment COMMAND s100_tests s100_water_level_adjustment)
add_test(NAME s100_sysdb_pick_report COMMAND s100_tests s100_sysdb_pick_report)
add_test(NAME s100_date_dependent COMMAND s100_tests s100_date_dependent)
add_executable(s100_gridded_temporal_thinning_tests tests/test_gridded_temporal_thinning.cpp)
target_link_libraries(s100_gridded_temporal_thinning_tests PRIVATE s100_core ${S100_HDF5_LIBS})
target_compile_definitions(s100_gridded_temporal_thinning_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
if(DEFINED HDF5_DEFINITIONS)
  target_compile_definitions(s100_gridded_temporal_thinning_tests PRIVATE ${HDF5_DEFINITIONS})
endif()
if(HDF5_FOUND AND TARGET hdf5::hdf5-shared)
  # CONFIG package already carries includes
elseif(HDF5_INCLUDE_DIRS)
  target_include_directories(s100_gridded_temporal_thinning_tests PRIVATE ${HDF5_INCLUDE_DIRS})
endif()
add_test(NAME s100_gridded_temporal_thinning COMMAND $<TARGET_FILE:s100_gridded_temporal_thinning_tests>)
add_executable(s100_navwarn_mgmt_tests tests/test_navwarn_mgmt.cpp)
target_link_libraries(s100_navwarn_mgmt_tests PRIVATE s100_core)
target_compile_definitions(s100_navwarn_mgmt_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME s100_navwarn_mgmt COMMAND $<TARGET_FILE:s100_navwarn_mgmt_tests>)
add_executable(s100_imo_legend_tests tests/test_imo_legend.cpp)
target_link_libraries(s100_imo_legend_tests PRIVATE s100_core)
target_compile_definitions(s100_imo_legend_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME s100_imo_legend COMMAND $<TARGET_FILE:s100_imo_legend_tests>)
add_executable(s100_update_status_report_tests tests/test_update_status_report.cpp)
target_link_libraries(s100_update_status_report_tests PRIVATE s100_core)
target_compile_definitions(s100_update_status_report_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME s100_update_status_report COMMAND $<TARGET_FILE:s100_update_status_report_tests>)

add_executable(s100_update_review_tests tests/test_update_review.cpp)
target_link_libraries(s100_update_review_tests PRIVATE s100_core)
target_compile_definitions(s100_update_review_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME s100_update_review COMMAND $<TARGET_FILE:s100_update_review_tests>)

add_executable(s100_graphical_index_tests tests/test_graphical_index.cpp)
target_link_libraries(s100_graphical_index_tests PRIVATE s100_core)
target_compile_definitions(s100_graphical_index_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME s100_graphical_index COMMAND $<TARGET_FILE:s100_graphical_index_tests>)

add_executable(s100_alerts_route_check_tests tests/test_alerts_route_check.cpp)
target_link_libraries(s100_alerts_route_check_tests PRIVATE s100_core)
target_compile_definitions(s100_alerts_route_check_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME s100_alerts_route_check COMMAND $<TARGET_FILE:s100_alerts_route_check_tests>)

add_executable(s100_display_calibration_tests tests/test_display_calibration.cpp)
target_link_libraries(s100_display_calibration_tests PRIVATE s100_core)
target_compile_definitions(s100_display_calibration_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME s100_display_calibration COMMAND $<TARGET_FILE:s100_display_calibration_tests>)

add_executable(s100_support_files_tests tests/test_support_files.cpp)
target_link_libraries(s100_support_files_tests PRIVATE s100_core)
target_compile_definitions(s100_support_files_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME s100_support_files COMMAND $<TARGET_FILE:s100_support_files_tests>)

add_executable(s100_tidal_stream_panel_tests tests/test_tidal_stream_panel.cpp)
target_link_libraries(s100_tidal_stream_panel_tests PRIVATE s100_core)
target_compile_definitions(s100_tidal_stream_panel_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME s100_tidal_stream_panel COMMAND $<TARGET_FILE:s100_tidal_stream_panel_tests>)

add_executable(s100_catalogue_registry_tests tests/test_catalogue_registry.cpp)
target_link_libraries(s100_catalogue_registry_tests PRIVATE s100_core)
target_compile_definitions(s100_catalogue_registry_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME s100_catalogue_registry COMMAND $<TARGET_FILE:s100_catalogue_registry_tests>)

add_executable(s100_context_parameters_tests tests/test_context_parameters.cpp)
target_link_libraries(s100_context_parameters_tests PRIVATE s100_core)
target_compile_definitions(s100_context_parameters_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME s100_context_parameters COMMAND $<TARGET_FILE:s100_context_parameters_tests>)
add_executable(s100_dataset_overlaps_tests tests/test_dataset_overlaps.cpp)
target_link_libraries(s100_dataset_overlaps_tests PRIVATE s100_core)
add_test(NAME s100_dataset_overlaps COMMAND $<TARGET_FILE:s100_dataset_overlaps_tests>)

add_executable(s100_projected_data_tests tests/test_projected_data.cpp)
target_link_libraries(s100_projected_data_tests PRIVATE s100_core)
add_test(NAME s100_projected_data COMMAND $<TARGET_FILE:s100_projected_data_tests>)

add_executable(s100_dual_fuel_tests tests/test_dual_fuel.cpp)
target_link_libraries(s100_dual_fuel_tests PRIVATE s100_core)
add_test(NAME s100_dual_fuel COMMAND $<TARGET_FILE:s100_dual_fuel_tests>)

add_executable(s100_language_selection_tests tests/test_language_selection.cpp)
target_link_libraries(s100_language_selection_tests PRIVATE s100_core)
add_test(NAME s100_language_selection COMMAND $<TARGET_FILE:s100_language_selection_tests>)

add_executable(s100_official_priority_tests tests/test_official_priority.cpp)
target_link_libraries(s100_official_priority_tests PRIVATE s100_core)
add_test(NAME s100_official_priority COMMAND $<TARGET_FILE:s100_official_priority_tests>)

add_executable(s100_data_limits_tests tests/test_data_limits.cpp)
target_link_libraries(s100_data_limits_tests PRIVATE s100_core)
add_test(NAME s100_data_limits COMMAND $<TARGET_FILE:s100_data_limits_tests>)

add_executable(s100_pick_governance_tests tests/test_pick_governance.cpp)
target_link_libraries(s100_pick_governance_tests PRIVATE s100_core)
add_test(NAME s100_pick_governance COMMAND $<TARGET_FILE:s100_pick_governance_tests>)

add_executable(s100_wla_route_tests tests/test_wla_route.cpp)
target_link_libraries(s100_wla_route_tests PRIVATE s100_core)
add_test(NAME s100_wla_route COMMAND $<TARGET_FILE:s100_wla_route_tests>)

add_executable(s100_check_area_extension_tests tests/test_check_area_extension.cpp)
target_link_libraries(s100_check_area_extension_tests PRIVATE s100_core)
add_test(NAME s100_check_area_extension COMMAND $<TARGET_FILE:s100_check_area_extension_tests>)

add_executable(s100_import_sse_tests tests/test_import_sse.cpp)
target_link_libraries(s100_import_sse_tests PRIVATE s100_core)
add_test(NAME s100_import_sse COMMAND $<TARGET_FILE:s100_import_sse_tests>)

add_executable(s100_colour_tolerance_tests tests/test_colour_tolerance.cpp)
target_link_libraries(s100_colour_tolerance_tests PRIVATE s100_core)
add_test(NAME s100_colour_tolerance COMMAND $<TARGET_FILE:s100_colour_tolerance_tests>)
set_tests_properties(s100_colour_tolerance PROPERTIES
  ENVIRONMENT "S100_CATALOGUES_DIR=${CMAKE_SOURCE_DIR}/catalogues")

add_executable(s100_physical_display_tests tests/test_physical_display.cpp)
target_link_libraries(s100_physical_display_tests PRIVATE s100_core)
add_test(NAME s100_physical_display COMMAND $<TARGET_FILE:s100_physical_display_tests>)

add_executable(s100_manual_updates_tests tests/test_manual_updates.cpp)
target_link_libraries(s100_manual_updates_tests PRIVATE s100_core)
add_test(NAME s100_manual_updates COMMAND $<TARGET_FILE:s100_manual_updates_tests>)

add_executable(s100_display_controls_tests tests/test_display_controls.cpp)
target_link_libraries(s100_display_controls_tests PRIVATE s100_core)
add_test(NAME s100_display_controls COMMAND $<TARGET_FILE:s100_display_controls_tests>)

add_executable(s100_dataset_updating_tests tests/test_dataset_updating.cpp)
target_link_libraries(s100_dataset_updating_tests PRIVATE s100_core)
add_test(NAME s100_dataset_updating COMMAND $<TARGET_FILE:s100_dataset_updating_tests>)

add_executable(s100_interoperability_catalogue_tests tests/test_interoperability_catalogue.cpp)
target_link_libraries(s100_interoperability_catalogue_tests PRIVATE s100_core)
add_test(NAME s100_interoperability_catalogue COMMAND $<TARGET_FILE:s100_interoperability_catalogue_tests>)

add_executable(s100_language_packs_tests tests/test_language_packs.cpp)
target_link_libraries(s100_language_packs_tests PRIVATE s100_core)
add_test(NAME s100_language_packs COMMAND $<TARGET_FILE:s100_language_packs_tests>)

add_executable(s100_online_data_exchange_tests tests/test_online_data_exchange.cpp)
target_link_libraries(s100_online_data_exchange_tests PRIVATE s100_core)
add_test(NAME s100_online_data_exchange COMMAND $<TARGET_FILE:s100_online_data_exchange_tests>)

add_executable(s100_data_quality_tests tests/test_data_quality.cpp)
target_link_libraries(s100_data_quality_tests PRIVATE s100_core)
add_test(NAME s100_data_quality COMMAND $<TARGET_FILE:s100_data_quality_tests>)

add_executable(s100_crs_tests tests/test_crs.cpp)
target_link_libraries(s100_crs_tests PRIVATE s100_core)
add_test(NAME s100_crs COMMAND $<TARGET_FILE:s100_crs_tests>)

add_executable(s100_data_protection_permits_tests tests/test_data_protection_permits.cpp)
target_link_libraries(s100_data_protection_permits_tests PRIVATE s100_core)
add_test(NAME s100_data_protection_permits COMMAND $<TARGET_FILE:s100_data_protection_permits_tests>)

add_executable(s100_gml_data_format_tests tests/test_gml_data_format.cpp)
target_link_libraries(s100_gml_data_format_tests PRIVATE s100_core)
add_test(NAME s100_gml_data_format COMMAND $<TARGET_FILE:s100_gml_data_format_tests>)

add_executable(s100_imagery_gridded_metadata_tests tests/test_imagery_gridded_metadata.cpp)
target_link_libraries(s100_imagery_gridded_metadata_tests PRIVATE s100_core)
add_test(NAME s100_imagery_gridded_metadata COMMAND $<TARGET_FILE:s100_imagery_gridded_metadata_tests>)

add_executable(s100_core_metadata_tests tests/test_core_metadata.cpp)
target_link_libraries(s100_core_metadata_tests PRIVATE s100_core)
add_test(NAME s100_core_metadata COMMAND $<TARGET_FILE:s100_core_metadata_tests>)
add_executable(s100_spatial_schema_tests tests/test_spatial_schema.cpp)
target_link_libraries(s100_spatial_schema_tests PRIVATE s100_core)
add_test(NAME s100_spatial_schema COMMAND $<TARGET_FILE:s100_spatial_schema_tests>)
add_executable(s100_gfm_tests tests/test_gfm.cpp)
target_link_libraries(s100_gfm_tests PRIVATE s100_core)
add_test(NAME s100_gfm COMMAND $<TARGET_FILE:s100_gfm_tests>)
add_executable(s100_imagery_gridded_data_tests tests/test_imagery_gridded_data.cpp)
target_link_libraries(s100_imagery_gridded_data_tests PRIVATE s100_core)
add_test(NAME s100_imagery_gridded_data COMMAND $<TARGET_FILE:s100_imagery_gridded_data_tests>)
add_executable(s100_conceptual_schema_tests tests/test_conceptual_schema.cpp)
target_link_libraries(s100_conceptual_schema_tests PRIVATE s100_core)
add_test(NAME s100_conceptual_schema COMMAND $<TARGET_FILE:s100_conceptual_schema_tests>)
add_executable(s100_product_specifications_tests tests/test_product_specifications.cpp)
target_link_libraries(s100_product_specifications_tests PRIVATE s100_core)
add_test(NAME s100_product_specifications COMMAND $<TARGET_FILE:s100_product_specifications_tests>)
add_executable(s100_register_management_tests tests/test_register_management.cpp)
target_link_libraries(s100_register_management_tests PRIVATE s100_core)
add_test(NAME s100_register_management COMMAND $<TARGET_FILE:s100_register_management_tests>)
add_executable(s100_concept_data_dictionary_tests tests/test_concept_data_dictionary.cpp)
target_link_libraries(s100_concept_data_dictionary_tests PRIVATE s100_core)
add_test(NAME s100_concept_data_dictionary COMMAND $<TARGET_FILE:s100_concept_data_dictionary_tests>)
add_executable(s100_portrayal_register_tests tests/test_portrayal_register.cpp)
target_link_libraries(s100_portrayal_register_tests PRIVATE s100_core)
add_test(NAME s100_portrayal_register COMMAND $<TARGET_FILE:s100_portrayal_register_tests>)
add_executable(s100_maintenance_procedures_tests tests/test_maintenance_procedures.cpp)
target_link_libraries(s100_maintenance_procedures_tests PRIVATE s100_core)
add_test(NAME s100_maintenance_procedures COMMAND $<TARGET_FILE:s100_maintenance_procedures_tests>)
add_executable(s100_harmonised_portrayal_tests tests/test_harmonised_portrayal.cpp)
target_link_libraries(s100_harmonised_portrayal_tests PRIVATE s100_core)
add_test(NAME s100_harmonised_portrayal COMMAND $<TARGET_FILE:s100_harmonised_portrayal_tests>)
add_executable(s164_geodetic_accuracy_tests tests/test_geodetic_accuracy.cpp)
target_link_libraries(s164_geodetic_accuracy_tests PRIVATE s100_core)
add_test(NAME s164_geodetic_accuracy COMMAND $<TARGET_FILE:s164_geodetic_accuracy_tests>)

add_executable(s164_invalid_features_tests tests/test_invalid_features.cpp)
target_link_libraries(s164_invalid_features_tests PRIVATE s100_core)
add_test(NAME s164_invalid_features COMMAND $<TARGET_FILE:s164_invalid_features_tests>)

add_executable(s164_largest_scale_hazards_tests tests/test_largest_scale_hazards.cpp)
target_link_libraries(s164_largest_scale_hazards_tests PRIVATE s100_core)
add_test(NAME s164_largest_scale_hazards COMMAND $<TARGET_FILE:s164_largest_scale_hazards_tests>)

add_executable(s164_polar_regions_tests tests/test_polar_regions.cpp)
target_link_libraries(s164_polar_regions_tests PRIVATE s100_core)
add_test(NAME s164_polar_regions COMMAND $<TARGET_FILE:s164_polar_regions_tests>)

add_executable(s164_special_conditions_tests tests/test_special_conditions.cpp)
target_link_libraries(s164_special_conditions_tests PRIVATE s100_core)
add_test(NAME s164_special_conditions COMMAND $<TARGET_FILE:s164_special_conditions_tests>)

add_executable(s164_safety_contour_detection_tests tests/test_safety_contour_detection.cpp)
target_link_libraries(s164_safety_contour_detection_tests PRIVATE s100_core)
add_test(NAME s164_safety_contour_detection COMMAND $<TARGET_FILE:s164_safety_contour_detection_tests>)

add_executable(s164_dual_fuel_testing_tests tests/test_dual_fuel_testing.cpp)
target_link_libraries(s164_dual_fuel_testing_tests PRIVATE s100_core)
add_test(NAME s164_dual_fuel_testing COMMAND $<TARGET_FILE:s164_dual_fuel_testing_tests>)

add_executable(s164_safety_contour_wla_tests tests/test_safety_contour_wla.cpp)
target_link_libraries(s164_safety_contour_wla_tests PRIVATE s100_core)
add_test(NAME s164_safety_contour_wla COMMAND $<TARGET_FILE:s164_safety_contour_wla_tests>)

add_executable(s164_mariner_selections_tests tests/test_mariner_selections.cpp)
target_link_libraries(s164_mariner_selections_tests PRIVATE s100_core)
add_test(NAME s164_mariner_selections COMMAND $<TARGET_FILE:s164_mariner_selections_tests>)

add_executable(s164_safety_contour_display_tests tests/test_safety_contour_display.cpp)
target_link_libraries(s164_safety_contour_display_tests PRIVATE s100_core)
add_test(NAME s164_safety_contour_display COMMAND $<TARGET_FILE:s164_safety_contour_display_tests>)

add_executable(s164_safety_depth_shallow_labels_tests tests/test_safety_depth_shallow_labels.cpp)
target_link_libraries(s164_safety_depth_shallow_labels_tests PRIVATE s100_core)
add_test(NAME s164_safety_depth_shallow_labels COMMAND $<TARGET_FILE:s164_safety_depth_shallow_labels_tests>)

add_executable(s164_scale_nav_purpose_tests tests/test_scale_nav_purpose.cpp)
target_link_libraries(s164_scale_nav_purpose_tests PRIVATE s100_core)
add_test(NAME s164_scale_nav_purpose COMMAND $<TARGET_FILE:s164_scale_nav_purpose_tests>)

add_executable(s164_wla_display_operation_tests tests/test_wla_display_operation.cpp)
target_link_libraries(s164_wla_display_operation_tests PRIVATE s100_core)
add_test(NAME s164_wla_display_operation COMMAND $<TARGET_FILE:s164_wla_display_operation_tests>)

add_executable(s164_mode_orientation_bars_tests tests/test_mode_orientation_bars.cpp)
target_link_libraries(s164_mode_orientation_bars_tests PRIVATE s100_core)
add_test(NAME s164_mode_orientation_bars COMMAND $<TARGET_FILE:s164_mode_orientation_bars_tests>)

add_executable(s164_symbols_redraw_legend_tests tests/test_symbols_redraw_legend.cpp)
target_link_libraries(s164_symbols_redraw_legend_tests PRIVATE s100_core)
add_test(NAME s164_symbols_redraw_legend COMMAND $<TARGET_FILE:s164_symbols_redraw_legend_tests>)

add_executable(s164_feature_info_pick_tests tests/test_feature_info_pick.cpp)
target_link_libraries(s164_feature_info_pick_tests PRIVATE s100_core)
add_test(NAME s164_feature_info_pick COMMAND $<TARGET_FILE:s164_feature_info_pick_tests>)

add_executable(s164_radar_overlay_chart1_tests tests/test_radar_overlay_chart1.cpp)
target_link_libraries(s164_radar_overlay_chart1_tests PRIVATE s100_core)
add_test(NAME s164_radar_overlay_chart1 COMMAND $<TARGET_FILE:s164_radar_overlay_chart1_tests>)

add_executable(s164_nav_hazards_basic_tests tests/test_nav_hazards_basic.cpp)
target_link_libraries(s164_nav_hazards_basic_tests PRIVATE s100_core)
add_test(NAME s164_nav_hazards_basic COMMAND $<TARGET_FILE:s164_nav_hazards_basic_tests>)

add_executable(s164_interop_portrayal_tests tests/test_interop_portrayal.cpp)
target_link_libraries(s164_interop_portrayal_tests PRIVATE s100_core)
add_test(NAME s164_interop_portrayal COMMAND $<TARGET_FILE:s164_interop_portrayal_tests>)

add_executable(s164_dual_fuel_display_pick_tests tests/test_dual_fuel_display_pick.cpp)
target_link_libraries(s164_dual_fuel_display_pick_tests PRIVATE s100_core)
add_test(NAME s164_dual_fuel_display_pick COMMAND $<TARGET_FILE:s164_dual_fuel_display_pick_tests>)

add_executable(s164_display_priorities_tests tests/test_display_priorities.cpp)
target_link_libraries(s164_display_priorities_tests PRIVATE s100_core)
add_test(NAME s164_display_priorities COMMAND $<TARGET_FILE:s164_display_priorities_tests>)

add_executable(s164_date_dependent_display_tests tests/test_date_dependent_display.cpp)
target_link_libraries(s164_date_dependent_display_tests PRIVATE s100_core)
add_test(NAME s164_date_dependent_display COMMAND $<TARGET_FILE:s164_date_dependent_display_tests>)
add_executable(s164_display_settings_extras_tests tests/test_display_settings_extras.cpp)
target_link_libraries(s164_display_settings_extras_tests PRIVATE s100_core)
add_test(NAME s164_display_settings_extras COMMAND $<TARGET_FILE:s164_display_settings_extras_tests>)
add_executable(s164_enc_viewing_groups_tests tests/test_enc_viewing_groups.cpp)
target_link_libraries(s164_enc_viewing_groups_tests PRIVATE s100_core)
add_test(NAME s164_enc_viewing_groups COMMAND $<TARGET_FILE:s164_enc_viewing_groups_tests>)
add_executable(s164_data_services_status_tests tests/test_data_services_status.cpp)
target_link_libraries(s164_data_services_status_tests PRIVATE s100_core)
add_test(NAME s164_data_services_status COMMAND $<TARGET_FILE:s164_data_services_status_tests>)
add_executable(s164_multi_provider_permits_tests tests/test_multi_provider_permits.cpp)
target_link_libraries(s164_multi_provider_permits_tests PRIVATE s100_core)
add_test(NAME s164_multi_provider_permits COMMAND $<TARGET_FILE:s164_multi_provider_permits_tests>)
add_executable(s164_manual_updates_audit_tests tests/test_manual_updates_audit.cpp)
target_link_libraries(s164_manual_updates_audit_tests PRIVATE s100_core)
add_test(NAME s164_manual_updates_audit COMMAND $<TARGET_FILE:s164_manual_updates_audit_tests>)
add_executable(s164_senc_permit_lifecycle_tests tests/test_senc_permit_lifecycle.cpp)
target_link_libraries(s164_senc_permit_lifecycle_tests PRIVATE s100_core)
add_test(NAME s164_senc_permit_lifecycle COMMAND $<TARGET_FILE:s164_senc_permit_lifecycle_tests>)
add_executable(s164_catalogue_loading_audit_tests tests/test_catalogue_loading_audit.cpp)
target_link_libraries(s164_catalogue_loading_audit_tests PRIVATE s100_core)
add_test(NAME s164_catalogue_loading_audit COMMAND $<TARGET_FILE:s164_catalogue_loading_audit_tests>)
add_executable(s164_unencrypted_dataset_updates_tests tests/test_unencrypted_dataset_updates.cpp)
target_link_libraries(s164_unencrypted_dataset_updates_tests PRIVATE s100_core)
add_test(NAME s164_unencrypted_dataset_updates COMMAND $<TARGET_FILE:s164_unencrypted_dataset_updates_tests>)
add_executable(s104_dcf_validation_tests tests/test_s104_dcf_validation.cpp)
target_link_libraries(s104_dcf_validation_tests PRIVATE s100_core)
add_test(NAME s104_dcf_validation COMMAND $<TARGET_FILE:s104_dcf_validation_tests>)
add_executable(s111_dcf_validation_tests tests/test_s111_dcf_validation.cpp)
target_link_libraries(s111_dcf_validation_tests PRIVATE s100_core)
add_test(NAME s111_dcf_validation COMMAND $<TARGET_FILE:s111_dcf_validation_tests>)
add_executable(s124_gml_governance_tests tests/test_s124_gml_governance.cpp)
target_link_libraries(s124_gml_governance_tests PRIVATE s100_core)
add_test(NAME s124_gml_governance COMMAND $<TARGET_FILE:s124_gml_governance_tests>)

add_executable(s102_tiling_governance_tests tests/test_s102_tiling_governance.cpp)
target_link_libraries(s102_tiling_governance_tests PRIVATE s100_core)
add_test(NAME s102_tiling_governance COMMAND $<TARGET_FILE:s102_tiling_governance_tests>)

add_executable(s101_ps_governance_tests tests/test_s101_ps_governance.cpp)
target_link_libraries(s101_ps_governance_tests PRIVATE s100_core)
add_test(NAME s101_ps_governance COMMAND $<TARGET_FILE:s101_ps_governance_tests>)
add_test(NAME s102_deepen_multigrid COMMAND s100_tests s102_deepen_multigrid)
add_test(NAME s102_uncertainty COMMAND s100_tests s102_uncertainty)
add_test(NAME s102_qbc_meta COMMAND s100_tests s102_qbc_meta)
add_test(NAME s102_qbc_multigrid COMMAND s100_tests s102_qbc_multigrid)
add_test(NAME s104_open_frame COMMAND s100_tests s104_open_frame)
add_test(NAME s111_open_frame COMMAND s100_tests s111_open_frame)
add_test(NAME s124_open_list COMMAND s100_tests s124_open_list)
add_test(NAME session_pick_unified COMMAND s100_tests session_pick_unified)
add_test(NAME scamin_filter COMMAND s100_tests scamin_filter)
add_test(NAME display_priority_order COMMAND s100_tests display_priority_order)
add_test(NAME pc_wire_111_124 COMMAND s100_tests pc_wire_111_124)
# IHO-S164-UPD-SEQ / IHO-S164-UPD-CORRUPT (docs/update-robustness-contract.md rev 1.2) —
# MUST NOT SKIP, no platform guard. Python3 is REQUIRED so a missing interpreter fails configure
# instead of skipping the reproducibility oracle.
add_test(NAME exchange_update_robustness COMMAND s100_tests exchange_update_robustness)
# IHO-S164-CANCEL-REISSUE (docs/cancel-reissue-contract.md rev 2.1) — MUST NOT SKIP, no guard.
add_test(NAME exchange_cancel_reissue COMMAND s100_tests exchange_cancel_reissue)
# IHO-S164-EDITION-HARDEN (docs/edition-hardening-contract.md rev 1) — MUST NOT SKIP, no guard.
add_test(NAME exchange_edition_hardening COMMAND s100_tests exchange_edition_hardening)
# IHO-S164-SIG (docs/part15-signature-contract.md) — MUST NOT SKIP, Linux + Windows.
add_test(NAME exchange_signature COMMAND s100_tests exchange_signature)
# IHO-S164-SIG-PRODUCER (docs/part15-producer-code-contract.md rev1) — MUST NOT SKIP, Linux + Windows.
add_test(NAME exchange_signature_producer COMMAND s100_tests exchange_signature_producer)
# IHO-S164-SIG-CN-SHAPE (docs/part15-cn-shape-contract.md rev1) — MUST NOT SKIP, Linux + Windows.
add_test(NAME exchange_signature_cn_shape COMMAND s100_tests exchange_signature_cn_shape)
# IHO-S164-SIG-AGGREGATOR (docs/part15-aggregator-producer-contract.md rev1) — MUST NOT SKIP, Linux + Windows.
add_test(NAME exchange_signature_aggregator COMMAND s100_tests exchange_signature_aggregator)
# IHO-S164-POWERUP (docs/powerup-self-check-contract.md rev1) — MUST NOT SKIP, Linux + Windows.
add_test(NAME powerup_self_check COMMAND s100_tests powerup_self_check)
# IHO-S164-POWERUP-INSTALL-PREFIX (docs/powerup-install-prefix-contract.md rev1) —
# MUST NOT SKIP, no platform guard. cmake --install into temp prefix then PU-2 oracle.
add_test(NAME powerup_install_prefix
  COMMAND ${CMAKE_COMMAND}
    -DSRC=${CMAKE_SOURCE_DIR} -DBIN=${CMAKE_BINARY_DIR}
    -DCONFIG=$<CONFIG>
    -P ${CMAKE_SOURCE_DIR}/tests/check_powerup_install_prefix.cmake)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME signature_fixtures_reproducible
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/check_signature_fixtures.py
          ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/signature_fixtures_repro)
add_test(NAME update_fixtures_reproducible
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/check_update_fixtures.py
          ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/update_fixtures_repro)
add_test(NAME third_party_provenance COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_SOURCE_DIR} -P ${CMAKE_SOURCE_DIR}/tests/check_third_party.cmake)
add_test(NAME catalogue_provenance COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_SOURCE_DIR} -P ${CMAKE_SOURCE_DIR}/tests/check_catalogues.cmake)
add_executable(s100_portrayal_tests tests/test_portrayal.cpp tests/test_bridge_render.cpp)
target_link_libraries(s100_portrayal_tests PRIVATE s100_core s100_lua)
target_include_directories(s100_portrayal_tests PRIVATE ${CMAKE_SOURCE_DIR}/third_party/lua-5.1.5/src)
target_compile_definitions(s100_portrayal_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
foreach(c portrayal_all_cells host_functions_static host_missing_function safety_contour s102_engine drawing_instruction_parser spatial_reference_resolve colour_tokens_symbolic association_host_query association_spatial_host_signatures)
  add_test(NAME portrayal.${c} COMMAND s100_portrayal_tests ${c})
endforeach()
# IHO-S101-BRIDGE-RENDER (docs/bridge-render-contract.md rev 2.1) — MUST NOT SKIP, Linux + Windows.
# fasc_bridge_render is the contract name; bridge_render is the rev-1 name kept as an alias.
add_test(NAME fasc_bridge_render COMMAND s100_portrayal_tests bridge_render)
add_test(NAME bridge_render COMMAND s100_portrayal_tests bridge_render)
set_tests_properties(s100_tests PROPERTIES
  ENVIRONMENT "S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata/s101"
)

if(S100_BUILD_VIEWER)
  find_package(Qt6 REQUIRED COMPONENTS Widgets Svg)
  qt_standard_project_setup()
  add_executable(s100_viewer src/viewer/main.cpp)
  target_link_libraries(s100_viewer PRIVATE s100_core Qt6::Widgets Qt6::Svg)
  if(MSVC)
    target_compile_options(s100_viewer PRIVATE /bigobj)
  endif()
  target_compile_definitions(s100_viewer PRIVATE
    S100_DEFAULT_FC="catalogues/S-101/S-101_FC_2.0.0.xml"
    S100_DEFAULT_PC="catalogues/S-101/PC_2.0.0"
    S100_DEFAULT_S102_FC="catalogues/S-102/S-102_FC_3.0.0.xml"
    S100_DEFAULT_S102_PC="catalogues/S-102/PC_3.0.0"
    S100_DEFAULT_S111_FC="catalogues/S-111/S-111_FC_2.0.0.xml"
    S100_DEFAULT_S111_PC="catalogues/S-111/PC_2.0.0"
    S100_DEFAULT_S124_FC="catalogues/S-124/S-124_FC_2.0.0.xml"
    S100_DEFAULT_S124_PC="catalogues/S-124/PC_2.0.0")
  # Offscreen smoke: paints DrawingInstructions and writes a PNG (no display required).
  add_test(NAME viewer_snapshot
    COMMAND s100_viewer
      "${CMAKE_SOURCE_DIR}/testdata/s101/101AA00DS0003.000"
      --no-text-collision
      --snapshot "${CMAKE_BINARY_DIR}/viewer_snapshot.png")
  set_tests_properties(viewer_snapshot PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata/s101"
    TIMEOUT 90)
  add_test(NAME viewer_golden
    COMMAND ${CMAKE_COMMAND}
      -DSRC=${CMAKE_SOURCE_DIR} -DBIN=${CMAKE_BINARY_DIR}
      -P ${CMAKE_SOURCE_DIR}/tests/check_viewer_golden.cmake)
  add_test(NAME viewer_palettes
    COMMAND ${CMAKE_COMMAND}
      -DSRC=${CMAKE_SOURCE_DIR} -DBIN=${CMAKE_BINARY_DIR}
      -P ${CMAKE_SOURCE_DIR}/tests/check_viewer_palettes.cmake)
  set_tests_properties(viewer_golden viewer_palettes PROPERTIES TIMEOUT 90)
  add_test(NAME viewer_text_collision
    COMMAND ${CMAKE_COMMAND}
      -DSRC=${CMAKE_SOURCE_DIR} -DBIN=${CMAKE_BINARY_DIR}
      -P ${CMAKE_SOURCE_DIR}/tests/check_text_collision.cmake)
  set_tests_properties(viewer_text_collision PROPERTIES TIMEOUT 90)
  add_test(NAME viewer_point_label_collision
    COMMAND ${CMAKE_COMMAND}
      -DSRC=${CMAKE_SOURCE_DIR} -DBIN=${CMAKE_BINARY_DIR}
      -P ${CMAKE_SOURCE_DIR}/tests/check_point_label_collision.cmake)
  set_tests_properties(viewer_point_label_collision PROPERTIES TIMEOUT 90)
  add_executable(s100_viewer_annex_e_tests tests/test_viewer_annex_e.cpp)
  target_link_libraries(s100_viewer_annex_e_tests PRIVATE
    s100_core s100_security OpenSSL::Crypto Qt6::Widgets Qt6::Svg)
  target_compile_definitions(s100_viewer_annex_e_tests PRIVATE
    S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME viewer_annex_e
    COMMAND $<TARGET_FILE:s100_viewer_annex_e_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_annex_e PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata/s101"
    TIMEOUT 120)

  add_executable(s100_viewer_overscale_nodata_tests tests/test_viewer_overscale_nodata.cpp)
  target_link_libraries(s100_viewer_overscale_nodata_tests PRIVATE s100_core s100_security OpenSSL::Crypto Qt6::Widgets)
  add_test(NAME viewer_overscale_nodata
    COMMAND $<TARGET_FILE:s100_viewer_overscale_nodata_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_overscale_nodata PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata/s101"
    TIMEOUT 120)

  add_executable(s100_viewer_sysdb_overlays_tests tests/test_viewer_sysdb_overlays.cpp)
  target_link_libraries(s100_viewer_sysdb_overlays_tests PRIVATE s100_core s100_security OpenSSL::Crypto Qt6::Widgets)
  add_test(NAME viewer_sysdb_overlays
    COMMAND $<TARGET_FILE:s100_viewer_sysdb_overlays_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_sysdb_overlays PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata/s101"
    TIMEOUT 120)

  add_executable(s100_viewer_enhanced_safety_contour_tests tests/test_viewer_enhanced_safety_contour.cpp)
  target_link_libraries(s100_viewer_enhanced_safety_contour_tests PRIVATE s100_core s100_security OpenSSL::Crypto Qt6::Widgets ${S100_HDF5_LIBS})
  if(DEFINED HDF5_DEFINITIONS)
    target_compile_definitions(s100_viewer_enhanced_safety_contour_tests PRIVATE ${HDF5_DEFINITIONS})
  endif()
  if(HDF5_FOUND AND TARGET hdf5::hdf5-shared)
    # CONFIG package already carries includes
  elseif(HDF5_INCLUDE_DIRS)
    target_include_directories(s100_viewer_enhanced_safety_contour_tests PRIVATE ${HDF5_INCLUDE_DIRS})
  endif()
  add_test(NAME viewer_enhanced_safety_contour
    COMMAND $<TARGET_FILE:s100_viewer_enhanced_safety_contour_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_enhanced_safety_contour PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata/s101"
    TIMEOUT 120)

  add_executable(s100_viewer_water_level_adjustment_tests tests/test_viewer_water_level_adjustment.cpp)
  target_link_libraries(s100_viewer_water_level_adjustment_tests PRIVATE s100_core s100_security OpenSSL::Crypto Qt6::Widgets ${S100_HDF5_LIBS})
  if(DEFINED HDF5_DEFINITIONS)
    target_compile_definitions(s100_viewer_water_level_adjustment_tests PRIVATE ${HDF5_DEFINITIONS})
  endif()
  if(HDF5_FOUND AND TARGET hdf5::hdf5-shared)
    # CONFIG package already carries includes
  elseif(HDF5_INCLUDE_DIRS)
    target_include_directories(s100_viewer_water_level_adjustment_tests PRIVATE ${HDF5_INCLUDE_DIRS})
  endif()
  add_test(NAME viewer_water_level_adjustment
    COMMAND $<TARGET_FILE:s100_viewer_water_level_adjustment_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_water_level_adjustment PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata/s101"
    TIMEOUT 120)

  add_executable(s100_viewer_sysdb_pick_report_tests tests/test_viewer_sysdb_pick_report.cpp)
  target_link_libraries(s100_viewer_sysdb_pick_report_tests PRIVATE s100_core s100_security OpenSSL::Crypto Qt6::Widgets ${S100_HDF5_LIBS})
  if(DEFINED HDF5_DEFINITIONS)
    target_compile_definitions(s100_viewer_sysdb_pick_report_tests PRIVATE ${HDF5_DEFINITIONS})
  endif()
  if(HDF5_FOUND AND TARGET hdf5::hdf5-shared)
    # CONFIG package already carries includes
  elseif(HDF5_INCLUDE_DIRS)
    target_include_directories(s100_viewer_sysdb_pick_report_tests PRIVATE ${HDF5_INCLUDE_DIRS})
  endif()
  add_test(NAME viewer_sysdb_pick_report
    COMMAND $<TARGET_FILE:s100_viewer_sysdb_pick_report_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_sysdb_pick_report PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata/s101"
    TIMEOUT 120)

  add_executable(s100_viewer_date_dependent_tests tests/test_viewer_date_dependent.cpp)
  target_link_libraries(s100_viewer_date_dependent_tests PRIVATE s100_core Qt6::Widgets)
  add_test(NAME viewer_date_dependent
    COMMAND $<TARGET_FILE:s100_viewer_date_dependent_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_date_dependent PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata/s101"
    TIMEOUT 120)

  add_executable(s100_viewer_gridded_temporal_thinning_tests tests/test_viewer_gridded_temporal_thinning.cpp)
  target_link_libraries(s100_viewer_gridded_temporal_thinning_tests PRIVATE s100_core s100_security OpenSSL::Crypto Qt6::Widgets ${S100_HDF5_LIBS})
  target_compile_definitions(s100_viewer_gridded_temporal_thinning_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  if(DEFINED HDF5_DEFINITIONS)
    target_compile_definitions(s100_viewer_gridded_temporal_thinning_tests PRIVATE ${HDF5_DEFINITIONS})
  endif()
  if(HDF5_FOUND AND TARGET hdf5::hdf5-shared)
    # CONFIG package already carries includes
  elseif(HDF5_INCLUDE_DIRS)
    target_include_directories(s100_viewer_gridded_temporal_thinning_tests PRIVATE ${HDF5_INCLUDE_DIRS})
  endif()
  add_test(NAME viewer_gridded_temporal_thinning
    COMMAND $<TARGET_FILE:s100_viewer_gridded_temporal_thinning_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_gridded_temporal_thinning PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata/s101"
    TIMEOUT 120)

  add_executable(s100_viewer_navwarn_mgmt_tests tests/test_viewer_navwarn_mgmt.cpp)
  target_link_libraries(s100_viewer_navwarn_mgmt_tests PRIVATE s100_core s100_security OpenSSL::Crypto Qt6::Widgets)
  target_compile_definitions(s100_viewer_navwarn_mgmt_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME viewer_navwarn_mgmt
    COMMAND $<TARGET_FILE:s100_viewer_navwarn_mgmt_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_navwarn_mgmt PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata/s101"
    TIMEOUT 120)

  add_executable(s100_viewer_imo_legend_tests tests/test_viewer_imo_legend.cpp)
  target_link_libraries(s100_viewer_imo_legend_tests PRIVATE s100_core s100_security OpenSSL::Crypto Qt6::Widgets)
  target_compile_definitions(s100_viewer_imo_legend_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME viewer_imo_legend
    COMMAND $<TARGET_FILE:s100_viewer_imo_legend_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_imo_legend PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata/s101"
    TIMEOUT 120)

  add_executable(s100_viewer_update_status_report_tests tests/test_viewer_update_status_report.cpp)
  target_link_libraries(s100_viewer_update_status_report_tests PRIVATE s100_core s100_security OpenSSL::Crypto Qt6::Widgets)
  target_compile_definitions(s100_viewer_update_status_report_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME viewer_update_status_report
    COMMAND $<TARGET_FILE:s100_viewer_update_status_report_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_update_status_report PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata/s101"
    TIMEOUT 120)

  add_executable(s100_viewer_update_review_tests tests/test_viewer_update_review.cpp)
  target_link_libraries(s100_viewer_update_review_tests PRIVATE s100_core Qt6::Widgets)
  target_compile_definitions(s100_viewer_update_review_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME viewer_update_review
    COMMAND $<TARGET_FILE:s100_viewer_update_review_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_update_review PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata/s101"
    TIMEOUT 120)

  add_executable(s100_viewer_graphical_index_tests tests/test_viewer_graphical_index.cpp)
  target_link_libraries(s100_viewer_graphical_index_tests PRIVATE s100_core Qt6::Widgets OpenSSL::Crypto)
  target_compile_definitions(s100_viewer_graphical_index_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME viewer_graphical_index
    COMMAND $<TARGET_FILE:s100_viewer_graphical_index_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_graphical_index PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_alerts_route_check_tests tests/test_viewer_alerts_route_check.cpp)
  target_link_libraries(s100_viewer_alerts_route_check_tests PRIVATE Qt6::Widgets)
  target_compile_definitions(s100_viewer_alerts_route_check_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME viewer_alerts_route_check
    COMMAND $<TARGET_FILE:s100_viewer_alerts_route_check_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_alerts_route_check PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_display_calibration_tests tests/test_viewer_display_calibration.cpp)
  target_link_libraries(s100_viewer_display_calibration_tests PRIVATE Qt6::Widgets)
  target_compile_definitions(s100_viewer_display_calibration_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME viewer_display_calibration
    COMMAND $<TARGET_FILE:s100_viewer_display_calibration_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_display_calibration PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_support_files_tests tests/test_viewer_support_files.cpp)
  target_link_libraries(s100_viewer_support_files_tests PRIVATE Qt6::Widgets)
  target_compile_definitions(s100_viewer_support_files_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME viewer_support_files
    COMMAND $<TARGET_FILE:s100_viewer_support_files_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_support_files PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_tidal_stream_panel_tests tests/test_viewer_tidal_stream_panel.cpp)
  target_link_libraries(s100_viewer_tidal_stream_panel_tests PRIVATE Qt6::Widgets)
  target_compile_definitions(s100_viewer_tidal_stream_panel_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME viewer_tidal_stream_panel
    COMMAND $<TARGET_FILE:s100_viewer_tidal_stream_panel_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_tidal_stream_panel PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_catalogue_registry_tests tests/test_viewer_catalogue_registry.cpp)
  target_link_libraries(s100_viewer_catalogue_registry_tests PRIVATE Qt6::Widgets)
  target_compile_definitions(s100_viewer_catalogue_registry_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME viewer_catalogue_registry
    COMMAND $<TARGET_FILE:s100_viewer_catalogue_registry_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_catalogue_registry PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_context_parameters_tests tests/test_viewer_context_parameters.cpp)
  target_link_libraries(s100_viewer_context_parameters_tests PRIVATE Qt6::Widgets)
  target_compile_definitions(s100_viewer_context_parameters_tests PRIVATE S100_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME viewer_context_parameters
    COMMAND $<TARGET_FILE:s100_viewer_context_parameters_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_context_parameters PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_dataset_overlaps_tests tests/test_viewer_dataset_overlaps.cpp)
  target_link_libraries(s100_viewer_dataset_overlaps_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_dataset_overlaps
    COMMAND $<TARGET_FILE:s100_viewer_dataset_overlaps_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_dataset_overlaps PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_projected_data_tests tests/test_viewer_projected_data.cpp)
  target_link_libraries(s100_viewer_projected_data_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_projected_data
    COMMAND $<TARGET_FILE:s100_viewer_projected_data_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_projected_data PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_dual_fuel_tests tests/test_viewer_dual_fuel.cpp)
  target_link_libraries(s100_viewer_dual_fuel_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_dual_fuel
    COMMAND $<TARGET_FILE:s100_viewer_dual_fuel_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_dual_fuel PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_language_selection_tests tests/test_viewer_language_selection.cpp)
  target_link_libraries(s100_viewer_language_selection_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_language_selection
    COMMAND $<TARGET_FILE:s100_viewer_language_selection_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_language_selection PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_official_priority_tests tests/test_viewer_official_priority.cpp)
  target_link_libraries(s100_viewer_official_priority_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_official_priority
    COMMAND $<TARGET_FILE:s100_viewer_official_priority_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_official_priority PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_data_limits_tests tests/test_viewer_data_limits.cpp)
  target_link_libraries(s100_viewer_data_limits_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_data_limits
    COMMAND $<TARGET_FILE:s100_viewer_data_limits_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_data_limits PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_pick_governance_tests tests/test_viewer_pick_governance.cpp)
  target_link_libraries(s100_viewer_pick_governance_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_pick_governance
    COMMAND $<TARGET_FILE:s100_viewer_pick_governance_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_pick_governance PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_wla_route_tests tests/test_viewer_wla_route.cpp)
  target_link_libraries(s100_viewer_wla_route_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_wla_route
    COMMAND $<TARGET_FILE:s100_viewer_wla_route_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_wla_route PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_check_area_extension_tests tests/test_viewer_check_area_extension.cpp)
  target_link_libraries(s100_viewer_check_area_extension_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_check_area_extension
    COMMAND $<TARGET_FILE:s100_viewer_check_area_extension_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_check_area_extension PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_import_sse_tests tests/test_viewer_import_sse.cpp)
  target_link_libraries(s100_viewer_import_sse_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_import_sse
    COMMAND $<TARGET_FILE:s100_viewer_import_sse_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_import_sse PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_colour_tolerance_tests tests/test_viewer_colour_tolerance.cpp)
  target_link_libraries(s100_viewer_colour_tolerance_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_colour_tolerance
    COMMAND $<TARGET_FILE:s100_viewer_colour_tolerance_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_colour_tolerance PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_physical_display_tests tests/test_viewer_physical_display.cpp)
  target_link_libraries(s100_viewer_physical_display_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_physical_display
    COMMAND $<TARGET_FILE:s100_viewer_physical_display_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_physical_display PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_manual_updates_tests tests/test_viewer_manual_updates.cpp)
  target_link_libraries(s100_viewer_manual_updates_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_manual_updates
    COMMAND $<TARGET_FILE:s100_viewer_manual_updates_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_manual_updates PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_display_controls_tests tests/test_viewer_display_controls.cpp)
  target_link_libraries(s100_viewer_display_controls_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_display_controls
    COMMAND $<TARGET_FILE:s100_viewer_display_controls_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_display_controls PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_dataset_updating_tests tests/test_viewer_dataset_updating.cpp)
  target_link_libraries(s100_viewer_dataset_updating_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_dataset_updating
    COMMAND $<TARGET_FILE:s100_viewer_dataset_updating_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_dataset_updating PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_interoperability_catalogue_tests tests/test_viewer_interoperability_catalogue.cpp)
  target_link_libraries(s100_viewer_interoperability_catalogue_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_interoperability_catalogue
    COMMAND $<TARGET_FILE:s100_viewer_interoperability_catalogue_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_interoperability_catalogue PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_language_packs_tests tests/test_viewer_language_packs.cpp)
  target_link_libraries(s100_viewer_language_packs_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_language_packs
    COMMAND $<TARGET_FILE:s100_viewer_language_packs_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_language_packs PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_online_data_exchange_tests tests/test_viewer_online_data_exchange.cpp)
  target_link_libraries(s100_viewer_online_data_exchange_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_online_data_exchange
    COMMAND $<TARGET_FILE:s100_viewer_online_data_exchange_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_online_data_exchange PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_data_quality_tests tests/test_viewer_data_quality.cpp)
  target_link_libraries(s100_viewer_data_quality_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_data_quality
    COMMAND $<TARGET_FILE:s100_viewer_data_quality_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_data_quality PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_crs_tests tests/test_viewer_crs.cpp)
  target_link_libraries(s100_viewer_crs_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_crs
    COMMAND $<TARGET_FILE:s100_viewer_crs_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_crs PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_data_protection_permits_tests tests/test_viewer_data_protection_permits.cpp)
  target_link_libraries(s100_viewer_data_protection_permits_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_data_protection_permits
    COMMAND $<TARGET_FILE:s100_viewer_data_protection_permits_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_data_protection_permits PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_gml_data_format_tests tests/test_viewer_gml_data_format.cpp)
  target_link_libraries(s100_viewer_gml_data_format_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_gml_data_format
    COMMAND $<TARGET_FILE:s100_viewer_gml_data_format_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_gml_data_format PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_imagery_gridded_metadata_tests tests/test_viewer_imagery_gridded_metadata.cpp)
  target_link_libraries(s100_viewer_imagery_gridded_metadata_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_imagery_gridded_metadata
    COMMAND $<TARGET_FILE:s100_viewer_imagery_gridded_metadata_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_imagery_gridded_metadata PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_core_metadata_tests tests/test_viewer_core_metadata.cpp)
  target_link_libraries(s100_viewer_core_metadata_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_core_metadata
    COMMAND $<TARGET_FILE:s100_viewer_core_metadata_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_core_metadata PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_spatial_schema_tests tests/test_viewer_spatial_schema.cpp)
  target_link_libraries(s100_viewer_spatial_schema_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_spatial_schema
    COMMAND $<TARGET_FILE:s100_viewer_spatial_schema_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_spatial_schema PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_gfm_tests tests/test_viewer_gfm.cpp)
  target_link_libraries(s100_viewer_gfm_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_gfm
    COMMAND $<TARGET_FILE:s100_viewer_gfm_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_gfm PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_imagery_gridded_data_tests tests/test_viewer_imagery_gridded_data.cpp)
  target_link_libraries(s100_viewer_imagery_gridded_data_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_imagery_gridded_data
    COMMAND $<TARGET_FILE:s100_viewer_imagery_gridded_data_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_imagery_gridded_data PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_conceptual_schema_tests tests/test_viewer_conceptual_schema.cpp)
  target_link_libraries(s100_viewer_conceptual_schema_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_conceptual_schema
    COMMAND $<TARGET_FILE:s100_viewer_conceptual_schema_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_conceptual_schema PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_product_specifications_tests tests/test_viewer_product_specifications.cpp)
  target_link_libraries(s100_viewer_product_specifications_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_product_specifications
    COMMAND $<TARGET_FILE:s100_viewer_product_specifications_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_product_specifications PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_register_management_tests tests/test_viewer_register_management.cpp)
  target_link_libraries(s100_viewer_register_management_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_register_management
    COMMAND $<TARGET_FILE:s100_viewer_register_management_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_register_management PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_concept_data_dictionary_tests tests/test_viewer_concept_data_dictionary.cpp)
  target_link_libraries(s100_viewer_concept_data_dictionary_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_concept_data_dictionary
    COMMAND $<TARGET_FILE:s100_viewer_concept_data_dictionary_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_concept_data_dictionary PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_portrayal_register_tests tests/test_viewer_portrayal_register.cpp)
  target_link_libraries(s100_viewer_portrayal_register_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_portrayal_register
    COMMAND $<TARGET_FILE:s100_viewer_portrayal_register_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_portrayal_register PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_maintenance_procedures_tests tests/test_viewer_maintenance_procedures.cpp)
  target_link_libraries(s100_viewer_maintenance_procedures_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_maintenance_procedures
    COMMAND $<TARGET_FILE:s100_viewer_maintenance_procedures_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_maintenance_procedures PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_harmonised_portrayal_tests tests/test_viewer_harmonised_portrayal.cpp)
  target_link_libraries(s100_viewer_harmonised_portrayal_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_harmonised_portrayal
    COMMAND $<TARGET_FILE:s100_viewer_harmonised_portrayal_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_harmonised_portrayal PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_geodetic_accuracy_tests tests/test_viewer_geodetic_accuracy.cpp)
  target_link_libraries(s100_viewer_geodetic_accuracy_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_geodetic_accuracy
    COMMAND $<TARGET_FILE:s100_viewer_geodetic_accuracy_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_geodetic_accuracy PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_invalid_features_tests tests/test_viewer_invalid_features.cpp)
  target_link_libraries(s100_viewer_invalid_features_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_invalid_features
    COMMAND $<TARGET_FILE:s100_viewer_invalid_features_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_invalid_features PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_largest_scale_hazards_tests tests/test_viewer_largest_scale_hazards.cpp)
  target_link_libraries(s100_viewer_largest_scale_hazards_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_largest_scale_hazards
    COMMAND $<TARGET_FILE:s100_viewer_largest_scale_hazards_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_largest_scale_hazards PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_polar_regions_tests tests/test_viewer_polar_regions.cpp)
  target_link_libraries(s100_viewer_polar_regions_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_polar_regions
    COMMAND $<TARGET_FILE:s100_viewer_polar_regions_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_polar_regions PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_special_conditions_tests tests/test_viewer_special_conditions.cpp)
  target_link_libraries(s100_viewer_special_conditions_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_special_conditions
    COMMAND $<TARGET_FILE:s100_viewer_special_conditions_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_special_conditions PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_safety_contour_detection_tests tests/test_viewer_safety_contour_detection.cpp)
  target_link_libraries(s100_viewer_safety_contour_detection_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_safety_contour_detection
    COMMAND $<TARGET_FILE:s100_viewer_safety_contour_detection_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_safety_contour_detection PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_dual_fuel_testing_tests tests/test_viewer_dual_fuel_testing.cpp)
  target_link_libraries(s100_viewer_dual_fuel_testing_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_dual_fuel_testing
    COMMAND $<TARGET_FILE:s100_viewer_dual_fuel_testing_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_dual_fuel_testing PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_safety_contour_wla_tests tests/test_viewer_safety_contour_wla.cpp)
  target_link_libraries(s100_viewer_safety_contour_wla_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_safety_contour_wla
    COMMAND $<TARGET_FILE:s100_viewer_safety_contour_wla_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_safety_contour_wla PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_mariner_selections_tests tests/test_viewer_mariner_selections.cpp)
  target_link_libraries(s100_viewer_mariner_selections_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_mariner_selections
    COMMAND $<TARGET_FILE:s100_viewer_mariner_selections_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_mariner_selections PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_safety_contour_display_tests tests/test_viewer_safety_contour_display.cpp)
  target_link_libraries(s100_viewer_safety_contour_display_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_safety_contour_display
    COMMAND $<TARGET_FILE:s100_viewer_safety_contour_display_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_safety_contour_display PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_safety_depth_shallow_labels_tests tests/test_viewer_safety_depth_shallow_labels.cpp)
  target_link_libraries(s100_viewer_safety_depth_shallow_labels_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_safety_depth_shallow_labels
    COMMAND $<TARGET_FILE:s100_viewer_safety_depth_shallow_labels_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_safety_depth_shallow_labels PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_scale_nav_purpose_tests tests/test_viewer_scale_nav_purpose.cpp)
  target_link_libraries(s100_viewer_scale_nav_purpose_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_scale_nav_purpose
    COMMAND $<TARGET_FILE:s100_viewer_scale_nav_purpose_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_scale_nav_purpose PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_wla_display_operation_tests tests/test_viewer_wla_display_operation.cpp)
  target_link_libraries(s100_viewer_wla_display_operation_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_wla_display_operation
    COMMAND $<TARGET_FILE:s100_viewer_wla_display_operation_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_wla_display_operation PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_mode_orientation_bars_tests tests/test_viewer_mode_orientation_bars.cpp)
  target_link_libraries(s100_viewer_mode_orientation_bars_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_mode_orientation_bars
    COMMAND $<TARGET_FILE:s100_viewer_mode_orientation_bars_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_mode_orientation_bars PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_symbols_redraw_legend_tests tests/test_viewer_symbols_redraw_legend.cpp)
  target_link_libraries(s100_viewer_symbols_redraw_legend_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_symbols_redraw_legend
    COMMAND $<TARGET_FILE:s100_viewer_symbols_redraw_legend_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_symbols_redraw_legend PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_feature_info_pick_tests tests/test_viewer_feature_info_pick.cpp)
  target_link_libraries(s100_viewer_feature_info_pick_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_feature_info_pick
    COMMAND $<TARGET_FILE:s100_viewer_feature_info_pick_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_feature_info_pick PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_radar_overlay_chart1_tests tests/test_viewer_radar_overlay_chart1.cpp)
  target_link_libraries(s100_viewer_radar_overlay_chart1_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_radar_overlay_chart1
    COMMAND $<TARGET_FILE:s100_viewer_radar_overlay_chart1_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_radar_overlay_chart1 PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_nav_hazards_basic_tests tests/test_viewer_nav_hazards_basic.cpp)
  target_link_libraries(s100_viewer_nav_hazards_basic_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_nav_hazards_basic
    COMMAND $<TARGET_FILE:s100_viewer_nav_hazards_basic_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_nav_hazards_basic PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_interop_portrayal_tests tests/test_viewer_interop_portrayal.cpp)
  target_link_libraries(s100_viewer_interop_portrayal_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_interop_portrayal
    COMMAND $<TARGET_FILE:s100_viewer_interop_portrayal_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_interop_portrayal PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_dual_fuel_display_pick_tests tests/test_viewer_dual_fuel_display_pick.cpp)
  target_link_libraries(s100_viewer_dual_fuel_display_pick_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_dual_fuel_display_pick
    COMMAND $<TARGET_FILE:s100_viewer_dual_fuel_display_pick_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_dual_fuel_display_pick PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_display_priorities_tests tests/test_viewer_display_priorities.cpp)
  target_link_libraries(s100_viewer_display_priorities_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_display_priorities
    COMMAND $<TARGET_FILE:s100_viewer_display_priorities_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_display_priorities PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)

  add_executable(s100_viewer_date_dependent_display_tests tests/test_viewer_date_dependent_display.cpp)
  target_link_libraries(s100_viewer_date_dependent_display_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_date_dependent_display
    COMMAND $<TARGET_FILE:s100_viewer_date_dependent_display_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_date_dependent_display PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_display_settings_extras_tests tests/test_viewer_display_settings_extras.cpp)
  target_link_libraries(s100_viewer_display_settings_extras_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_display_settings_extras
    COMMAND $<TARGET_FILE:s100_viewer_display_settings_extras_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_display_settings_extras PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_enc_viewing_groups_tests tests/test_viewer_enc_viewing_groups.cpp)
  target_link_libraries(s100_viewer_enc_viewing_groups_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_enc_viewing_groups
    COMMAND $<TARGET_FILE:s100_viewer_enc_viewing_groups_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_enc_viewing_groups PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_data_services_status_tests tests/test_viewer_data_services_status.cpp)
  target_link_libraries(s100_viewer_data_services_status_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_data_services_status
    COMMAND $<TARGET_FILE:s100_viewer_data_services_status_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_data_services_status PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_multi_provider_permits_tests tests/test_viewer_multi_provider_permits.cpp)
  target_link_libraries(s100_viewer_multi_provider_permits_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_multi_provider_permits
    COMMAND $<TARGET_FILE:s100_viewer_multi_provider_permits_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_multi_provider_permits PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_manual_updates_audit_tests tests/test_viewer_manual_updates_audit.cpp)
  target_link_libraries(s100_viewer_manual_updates_audit_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_manual_updates_audit
    COMMAND $<TARGET_FILE:s100_viewer_manual_updates_audit_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_manual_updates_audit PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_senc_permit_lifecycle_tests tests/test_viewer_senc_permit_lifecycle.cpp)
  target_link_libraries(s100_viewer_senc_permit_lifecycle_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_senc_permit_lifecycle
    COMMAND $<TARGET_FILE:s100_viewer_senc_permit_lifecycle_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_senc_permit_lifecycle PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_catalogue_loading_audit_tests tests/test_viewer_catalogue_loading_audit.cpp)
  target_link_libraries(s100_viewer_catalogue_loading_audit_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_catalogue_loading_audit
    COMMAND $<TARGET_FILE:s100_viewer_catalogue_loading_audit_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_catalogue_loading_audit PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_unencrypted_dataset_updates_tests tests/test_viewer_unencrypted_dataset_updates.cpp)
  target_link_libraries(s100_viewer_unencrypted_dataset_updates_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_unencrypted_dataset_updates
    COMMAND $<TARGET_FILE:s100_viewer_unencrypted_dataset_updates_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_unencrypted_dataset_updates PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_s104_dcf_validation_tests tests/test_viewer_s104_dcf_validation.cpp)
  target_link_libraries(s100_viewer_s104_dcf_validation_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_s104_dcf_validation
    COMMAND $<TARGET_FILE:s100_viewer_s104_dcf_validation_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_s104_dcf_validation PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_s111_dcf_validation_tests tests/test_viewer_s111_dcf_validation.cpp)
  target_link_libraries(s100_viewer_s111_dcf_validation_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_s111_dcf_validation
    COMMAND $<TARGET_FILE:s100_viewer_s111_dcf_validation_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_s111_dcf_validation PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_s124_gml_governance_tests tests/test_viewer_s124_gml_governance.cpp)
  target_link_libraries(s100_viewer_s124_gml_governance_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_s124_gml_governance
    COMMAND $<TARGET_FILE:s100_viewer_s124_gml_governance_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_s124_gml_governance PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_s102_tiling_governance_tests tests/test_viewer_s102_tiling_governance.cpp)
  target_link_libraries(s100_viewer_s102_tiling_governance_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_s102_tiling_governance
    COMMAND $<TARGET_FILE:s100_viewer_s102_tiling_governance_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_s102_tiling_governance PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_executable(s100_viewer_s101_ps_governance_tests tests/test_viewer_s101_ps_governance.cpp)
  target_link_libraries(s100_viewer_s101_ps_governance_tests PRIVATE Qt6::Widgets)
  add_test(NAME viewer_s101_ps_governance
    COMMAND $<TARGET_FILE:s100_viewer_s101_ps_governance_tests> $<TARGET_FILE:s100_viewer>)
  set_tests_properties(viewer_s101_ps_governance PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata"
    TIMEOUT 120)
  add_test(NAME viewer_s164_display_compare
    COMMAND ${CMAKE_COMMAND}
      -DSRC=${CMAKE_SOURCE_DIR} -DBIN=${CMAKE_BINARY_DIR}
      -P ${CMAKE_SOURCE_DIR}/tests/check_s164_display_compare.cmake)
  set_tests_properties(viewer_s164_display_compare PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata/s101"
    TIMEOUT 120)

  add_test(NAME viewer_disp_ref_compare
    COMMAND ${CMAKE_COMMAND}
      -DSRC=${CMAKE_SOURCE_DIR} -DBIN=${CMAKE_BINARY_DIR}
      -P ${CMAKE_SOURCE_DIR}/tests/check_disp_ref_compare.cmake)
  set_tests_properties(viewer_disp_ref_compare PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_OPENGL=software;S100_TESTDATA=${CMAKE_SOURCE_DIR}/testdata/s101"
    TIMEOUT 180)

  if(S100_ENCDOTNET_ORACLE)
    add_test(NAME viewer_encdotnet_oracle
      COMMAND ${CMAKE_COMMAND}
        -DSRC=${CMAKE_SOURCE_DIR} -DBIN=${CMAKE_BINARY_DIR}
        -P ${CMAKE_SOURCE_DIR}/tests/check_encdotnet_oracle.cmake)
    set_tests_properties(viewer_encdotnet_oracle PROPERTIES TIMEOUT 180)
  endif()
endif()

install(TARGETS s100_core s100_security s100_cli RUNTIME DESTINATION bin LIBRARY DESTINATION lib ARCHIVE DESTINATION lib)
install(DIRECTORY include/s100 DESTINATION include)
# IHO-S164-POWERUP-INSTALL-PREFIX: product catalogue tree under share/s100 (no testdata/).
install(DIRECTORY catalogues DESTINATION share/s100)
