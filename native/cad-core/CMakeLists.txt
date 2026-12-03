cmake_minimum_required(VERSION 3.20)
project(cad_core LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# MSVC needs _USE_MATH_DEFINES for M_PI and /EHsc for exception
# handling — without it, Boost defines BOOST_NO_EXCEPTIONS which makes
# boost::throw_exception an unresolved external.
if(MSVC)
  add_compile_definitions(_USE_MATH_DEFINES)
  add_compile_options(/EHsc)
  # Sources are UTF-8 and contain non-ASCII string literals (e.g. "∞", "◎").
  # Without /utf-8, MSVC reads sources using the system codepage (e.g. 936)
  # and mis-parses multi-byte sequences as C2001 "newline in constant".
  add_compile_options(/utf-8)
  # Parallel per-TU compilation via MSBuild's multi-tool task scheduler:
  # one cl.exe per TU, total process count bounded by the /m value that
  # `cmake --build --parallel N` passes.  Do NOT combine with /MP — MTT
  # disables it, and cmake --build injects CL_MPCount=1 anyway.  Requires
  # MSBuild 16.4+ (VS 2019 16.4+); consumed only by the VS generator and
  # silently ignored by Makefiles/Ninja.
  set(CMAKE_VS_GLOBALS
    "UseMultiToolTask=true"
    "EnforceProcessCountAcrossBuilds=true"
  )
endif()

# Place binaries directly in build/ (not build/Release/) so Tauri finds them.
# Must be CACHE variables for Visual Studio multi-config generator.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
foreach(CONFIG IN LISTS CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CONFIG} ${CMAKE_BINARY_DIR} CACHE PATH "" FORCE)
endforeach()

# ---- OpenCASCADE ---------------------------------------------------------
# Self-built OCCT 8 at third_party/occt8-build.  Use a manual INTERFACE
# target — avoids cmake install issues (per-module target files are only
# generated during install, which partially failed due to locked DLLs).
set(OCCT_ROOT "${CMAKE_SOURCE_DIR}/../../third_party/occt8-build")
add_library(occt_iface INTERFACE)
# Build-tree header location is platform-specific: the Windows build
# tree puts headers flat under inc/; Linux/macOS OCCT nests them under
# include/opencascade/.  Neither requires cmake --install (which fails
# on Windows due to locked DLLs).
if(WIN32)
  target_include_directories(occt_iface INTERFACE "${OCCT_ROOT}/inc")
else()
  target_include_directories(occt_iface INTERFACE
                             "${OCCT_ROOT}/include/opencascade")
endif()
if(WIN32)
  target_link_directories(occt_iface INTERFACE "${OCCT_ROOT}/win64/vc14/lib")
elseif(APPLE)
  target_link_directories(occt_iface INTERFACE "${OCCT_ROOT}/mac64/clang/lib")
else()
  target_link_directories(occt_iface INTERFACE "${OCCT_ROOT}/lin64/gcc/lib")
endif()
target_link_libraries(occt_iface INTERFACE
  # FoundationClasses
  TKernel TKMath
  # ModelingData
  TKG2d TKG3d TKGeomBase TKBRep
  # ModelingAlgorithms
  TKGeomAlgo TKTopAlgo TKPrim TKBO TKShHealing TKBool
  TKHLR TKHelix TKFillet TKOffset TKFeat TKMesh TKExpress TKXMesh
  # ApplicationFramework
  TKCDF TKLCAF TKCAF TKBinL TKXmlL TKBin TKXml
  TKStdL TKStd TKTObj TKBinTObj TKXmlTObj TKVCAF
  # DataExchange
  TKDE TKXSBase TKDESTEP TKXCAF TKDEIGES TKDESTL TKDEVRML
  TKRWMesh TKDECascade TKBinXCAF TKXmlXCAF TKDEOBJ TKDEPLY
  # Visualization — TKService provides the font stack (Font_BRepFont /
  # Font_FTFont / Font_FontMgr, FreeType linked statically), TKV3d owns
  # StdPrs_BRepFont. Needed by the sketch text engine.
  TKService TKV3d
)
set(OpenCASCADE_LIBRARIES occt_iface)
find_package(Eigen3 REQUIRED)
# CMake 3.30+ removed FindBoost.cmake (CMP0167).  vcpkg provides
# BoostConfig.cmake, so use CONFIG mode explicitly.
if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.30")
  cmake_policy(SET CMP0167 NEW)
endif()
find_package(Boost CONFIG REQUIRED)

if(UNIX AND NOT APPLE)
  # Use RPATH instead of RUNPATH so transitive dependencies are found
  set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--disable-new-dtags")
endif()

# --- planegcs static library (2D geometric constraint solver from FreeCAD) ---
set(PLANEGCS_DIR "${CMAKE_SOURCE_DIR}/../../third_party/planegcs/planegcs")
add_library(planegcs STATIC
  ${PLANEGCS_DIR}/GCS.cpp
  ${PLANEGCS_DIR}/Geo.cpp
  ${PLANEGCS_DIR}/Constraints.cpp
  ${PLANEGCS_DIR}/SubSystem.cpp
  ${PLANEGCS_DIR}/qp_eq.cpp
)
target_include_directories(planegcs PUBLIC
  ${PLANEGCS_DIR}
  ${CMAKE_SOURCE_DIR}/native_compat
  ${PLANEGCS_DIR}/headers
  ${Boost_INCLUDE_DIRS}
)
target_link_libraries(planegcs PUBLIC Eigen3::Eigen Boost::headers)
target_compile_definitions(planegcs PRIVATE BOOST_ALLOW_DEPRECATED_HEADERS)
# planegcs uses 'register' keyword (removed in C++17) in some Eigen internals
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  target_compile_options(planegcs PRIVATE -Wno-register)
endif()

# --- Vendored Clipper2 (PCB region assembly: polygon union/difference) ---
# Integer polygon clipping turns a layer's drawn primitives into non-overlapping
# cut contours (a macro pad is nine overlapping primitives).  Vendored in-tree
# like zlib/libharu; see third_party/clipper2/README.md.  Only the units the
# core uses are compiled, but the whole library is kept so a future need
# (offsetting for isolation routing, triangulation) needs no re-vendoring.
set(CLIPPER2_DIR "${CMAKE_SOURCE_DIR}/../../third_party/clipper2")
add_library(clipper2 STATIC
  ${CLIPPER2_DIR}/src/clipper.engine.cpp
  ${CLIPPER2_DIR}/src/clipper.offset.cpp
  ${CLIPPER2_DIR}/src/clipper.rectclip.cpp
)
target_include_directories(clipper2 PUBLIC ${CLIPPER2_DIR}/include)

# --- Vendored zlib + libharu (PDF export, P9) --------------------------
# libharu's only hard dependency is zlib; both are vendored so the
# core stays self-contained (the libdxfrw precedent).  The hpdf
# target is defined HERE (the planegcs pattern) instead of via
# add_subdirectory: libharu's own CMakeLists defaults
# BUILD_SHARED_LIBS ON, which would leak a shared-library default
# into this project's cache.  hpdf_config.h is generated from its
# .cmake template; PNG support stays off (no image export).
enable_language(C)
# zlib 1.4 renamed the examples switch to ZLIB_BUILD_TESTING and split the
# former single target into ZLIB_BUILD_SHARED / ZLIB_BUILD_STATIC.  Only the
# static library is linked, so the shared one is switched off rather than
# merely unused: on Windows its DLL resource/def rules otherwise become part
# of the configure step.  ZLIB_INSTALL is off because this tree has no install
# step — without it, zlib adds export sets to the project's install graph.
set(ZLIB_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(ZLIB_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(ZLIB_BUILD_STATIC ON CACHE BOOL "" FORCE)
set(ZLIB_INSTALL OFF CACHE BOOL "" FORCE)
# zlib lives outside the cad-core source tree — out-of-tree
# add_subdirectory requires an explicit binary dir.
add_subdirectory("${CMAKE_SOURCE_DIR}/../../third_party/zlib"
                 "${CMAKE_BINARY_DIR}/zlib" EXCLUDE_FROM_ALL)
set(HARU_DIR "${CMAKE_SOURCE_DIR}/../../third_party/libharu")
# libharu 2.4.6 reduced its config template to the feature switches: the old
# autoconf-style LIBHPDF_STDC_HEADERS / LIBHPDF_HAVE_*_H / LIBHPDF_PACKAGE_*
# entries are gone, so only LIBHPDF_HAVE_ZLIB is still substituted.
set(LIBHPDF_HAVE_ZLIB 1)
configure_file(
  "${HARU_DIR}/include/hpdf_config.h.cmake"
  "${CMAKE_BINARY_DIR}/include/libharu/hpdf_config.h")
add_library(hpdf STATIC
  ${HARU_DIR}/src/hpdf_annotation.c
  ${HARU_DIR}/src/hpdf_array.c
  ${HARU_DIR}/src/hpdf_binary.c
  ${HARU_DIR}/src/hpdf_boolean.c
  ${HARU_DIR}/src/hpdf_catalog.c
  ${HARU_DIR}/src/hpdf_destination.c
  ${HARU_DIR}/src/hpdf_dict.c
  ${HARU_DIR}/src/hpdf_direct.c
  ${HARU_DIR}/src/hpdf_doc.c
  ${HARU_DIR}/src/hpdf_doc_png.c
  ${HARU_DIR}/src/hpdf_encoder.c
  ${HARU_DIR}/src/hpdf_encoder_cns.c
  ${HARU_DIR}/src/hpdf_encoder_cnt.c
  ${HARU_DIR}/src/hpdf_encoder_jp.c
  ${HARU_DIR}/src/hpdf_encoder_kr.c
  ${HARU_DIR}/src/hpdf_encoder_utf.c
  ${HARU_DIR}/src/hpdf_encrypt.c
  ${HARU_DIR}/src/hpdf_encryptdict.c
  ${HARU_DIR}/src/hpdf_error.c
  ${HARU_DIR}/src/hpdf_ext_gstate.c
  ${HARU_DIR}/src/hpdf_font.c
  ${HARU_DIR}/src/hpdf_font_cid.c
  ${HARU_DIR}/src/hpdf_font_tt.c
  ${HARU_DIR}/src/hpdf_font_type1.c
  ${HARU_DIR}/src/hpdf_fontdef.c
  ${HARU_DIR}/src/hpdf_fontdef_base14.c
  ${HARU_DIR}/src/hpdf_fontdef_cid.c
  ${HARU_DIR}/src/hpdf_fontdef_cns.c
  ${HARU_DIR}/src/hpdf_fontdef_cnt.c
  ${HARU_DIR}/src/hpdf_fontdef_jp.c
  ${HARU_DIR}/src/hpdf_fontdef_kr.c
  ${HARU_DIR}/src/hpdf_fontdef_tt.c
  ${HARU_DIR}/src/hpdf_fontdef_type1.c
  ${HARU_DIR}/src/hpdf_gstate.c
  ${HARU_DIR}/src/hpdf_image.c
  ${HARU_DIR}/src/hpdf_image_ccitt.c
  ${HARU_DIR}/src/hpdf_image_png.c
  ${HARU_DIR}/src/hpdf_info.c
  ${HARU_DIR}/src/hpdf_list.c
  ${HARU_DIR}/src/hpdf_mmgr.c
  ${HARU_DIR}/src/hpdf_name.c
  ${HARU_DIR}/src/hpdf_namedict.c
  ${HARU_DIR}/src/hpdf_null.c
  ${HARU_DIR}/src/hpdf_number.c
  ${HARU_DIR}/src/hpdf_objects.c
  ${HARU_DIR}/src/hpdf_outline.c
  ${HARU_DIR}/src/hpdf_page_label.c
  ${HARU_DIR}/src/hpdf_page_operator.c
  ${HARU_DIR}/src/hpdf_pages.c
  ${HARU_DIR}/src/hpdf_real.c
  ${HARU_DIR}/src/hpdf_shading.c
  ${HARU_DIR}/src/hpdf_streams.c
  ${HARU_DIR}/src/hpdf_string.c
  ${HARU_DIR}/src/hpdf_u3d.c
  ${HARU_DIR}/src/hpdf_utils.c
  ${HARU_DIR}/src/hpdf_xref.c
  ${HARU_DIR}/src/hpdf_pdfa.c
  ${HARU_DIR}/src/hpdf_3dmeasure.c
  ${HARU_DIR}/src/hpdf_exdata.c
)
target_include_directories(hpdf PUBLIC
  "${HARU_DIR}/include"
  "${CMAKE_BINARY_DIR}/include/libharu"
)
if(MSVC)
  target_compile_definitions(hpdf PRIVATE
    _CRT_SECURE_NO_WARNINGS
    _CRT_SECURE_NO_DEPRECATE
  )
endif()
target_link_libraries(hpdf PUBLIC zlibstatic)

# --- libdxfrw static library (DXF read/write, DXF-only subset) ---
set(LIBDXFRW_DIR "${CMAKE_SOURCE_DIR}/../../third_party/libdxfrw")
add_library(dxfrw STATIC
  ${LIBDXFRW_DIR}/src/drw_classes.cpp
  ${LIBDXFRW_DIR}/src/drw_entities.cpp
  ${LIBDXFRW_DIR}/src/drw_header.cpp
  ${LIBDXFRW_DIR}/src/drw_objects.cpp
  ${LIBDXFRW_DIR}/src/intern/drw_dbg.cpp
  # dwgbuffer/dwgutil are plain byte-buffer/hex-string helpers the
  # entity classes reference from their (unused in DXF builds)
  # parseDwg paths — needed at link time once any DRW_Entity subclass
  # is actually consumed. No iconv or DWG-reader dependency.
  # (Lowercase filename: case-sensitive filesystems reject the
  # camelCase form.)
  ${LIBDXFRW_DIR}/src/intern/dwgbuffer.cpp
  ${LIBDXFRW_DIR}/src/intern/dwgutil.cpp
  ${LIBDXFRW_DIR}/src/intern/dxfreader.cpp
  ${LIBDXFRW_DIR}/src/intern/dxfwriter.cpp
  ${LIBDXFRW_DIR}/src/intern/rscodec.cpp
  ${LIBDXFRW_DIR}/src/libdxfrw.cpp
  # Stub replaces iconv-dependent drw_textcodec.cpp
  src/dxf/drw_textcodec_stub.cpp
)
target_include_directories(dxfrw PUBLIC ${LIBDXFRW_DIR}/src)

set(CAD_CORE_SOURCES
  src/core/cam/adaptive_clearing.cpp
  src/core/cam/cam2d.cpp
  src/core/cam/cam_export.cpp
  src/core/cam/cam_generate.cpp
  src/core/cam/cam_generators.cpp
  src/core/cam/cam_operation.cpp
  src/core/cam/cam_planning.cpp
  src/core/cam/cam_profile_reference.cpp
  src/core/cam/cam_refresh.cpp
  src/core/cam/cam_resolution.cpp
  src/core/cam/cam_runtime.cpp
  src/core/cam/cam_stock.cpp
  src/core/cam/contour_2d.cpp
  src/core/drawing/drawing_annotation_geometry.cpp
  src/core/drawing/drawing_detail_clip.cpp
  src/core/drawing/drawing_dimension_geometry.cpp
  src/core/drawing/drawing_projection.cpp
  src/core/drawing/drawing_refresh.cpp
  src/core/drawing/drawing_resolution.cpp
  src/core/drawing/drawing_runtime.cpp
  src/core/drawing/drawing_sheet.cpp
  src/core/drawing/drawing_templates.cpp
  src/core/drawing/drawing_text.cpp
  src/core/drawing/drawing_title_block.cpp
  src/core/drawing/export/drawing_export.cpp
  src/core/drawing/export/drawing_dxf_export.cpp
  src/core/drawing/export/drawing_pdf_export.cpp
  src/core/drawing/export/drawing_svg_export.cpp
  src/core/cam/drilling_generator.cpp
  src/core/cam/face_milling.cpp
  src/core/cam/laser/laser_fill.cpp
  src/core/cam/laser/laser_generate.cpp
  src/core/cam/laser/laser_leads.cpp
  src/core/cam/laser/laser_order.cpp
  src/core/cam/laser/laser_tabs.cpp
  src/core/cam/laser/laser_test_pattern.cpp
  src/core/cam/laser_cut.cpp
  src/core/cam/machine_library.cpp
  src/core/cam/milling_common.cpp
  src/core/cam/pocket_2d.cpp
  src/core/cam/post_processor.cpp
  src/core/cam/slot.cpp
  src/core/cam/engrave.cpp
  src/core/cam/tool_library.cpp
  src/core/cam/tool_table_io.cpp
  src/core/cam/toolpath_geometry.cpp
  src/core/construction/construction_plane_feature.cpp
  src/core/diagnostics/logger.cpp
  src/core/document/document.cpp
  src/core/document/document_lifecycle.cpp
  src/core/document/format/atomic_save.cpp
  src/core/document/format/journal.cpp
  src/core/document/format/migrations.cpp
  src/core/export/export.cpp
  src/dxf/dxf_export.cpp
  src/dxf/dxf_import.cpp
  src/core/extrude/extrude_feature.cpp
  src/core/geometry/body_compiler.cpp
  src/core/geometry/body_copy_commands.cpp
  src/core/geometry/extrude_helpers.cpp
  src/core/geometry/face_signature.cpp
  src/core/geometry/import_commands.cpp
  src/core/geometry/import_runtime.cpp
  src/core/geometry/mesh_commands.cpp
  src/core/geometry/edge_geometry.cpp
  src/core/geometry/face_geometry.cpp
  src/core/geometry/feature_shape.cpp
  src/core/geometry/import_sew_helpers.cpp
  src/core/geometry/mesh_import_helpers.cpp
  src/core/geometry/mesh_projection.cpp
  src/core/geometry/plane_frame_derivation.cpp
  src/core/geometry/refresh_dependents.cpp
  src/core/geometry/step_import_helpers.cpp
  src/core/geometry/iges_import_helpers.cpp
  src/core/loft/loft_feature.cpp
  src/core/pcb/gerber_parser.cpp
  src/core/pcb/gerber_polygonize.cpp
  src/core/pcb/excellon_parser.cpp
  src/core/pcb/pcb_layer_io.cpp
  src/core/pcb/pcb_region_assembly.cpp
  src/core/pcb/pcb_role.cpp
  src/core/plugin/plugin_feature.cpp
  src/core/primitive/box_feature.cpp
  src/core/primitive/cylinder_feature.cpp
  src/core/revolve/revolve_feature.cpp
  src/core/sketch/constraint_solver.cpp
  src/core/sketch/dof_counter.cpp
  src/core/sketch/formula_eval.cpp
  src/core/sketch/inference_engine.cpp
  src/core/sketch/sketch_feature.cpp
  src/core/sketch/sketch_profile.cpp
  src/core/sketch/sketch_curve.cpp
  src/core/sketch/spline_profile_occt.cpp
  src/core/sketch/trim_engine.cpp
  src/core/sweep/sweep_feature.cpp
  src/core/text_engine.cpp
  src/core/viewport/viewport.cpp
  src/protocol/ipc.cpp
  src/protocol/serialization.cpp
)

# ---- CAD core static library ------------------------------------------------
# All full-core test suites and the cad_core exe link this library instead of
# recompiling every source file per target (~35x fewer TU compilations per
# clean build).  Static-lib link semantics pull only referenced objects, so
# any future TU that self-registers via a static initializer would be
# silently dropped here — registration must stay explicit.
add_library(cad_core_lib STATIC ${CAD_CORE_SOURCES})

target_include_directories(cad_core_lib PUBLIC
  src
  ${CMAKE_SOURCE_DIR}/../../third_party
)

# zlibstatic is named explicitly: core/geometry/shape_snapshot.h compresses the
# B-rep snapshots with it. It also reaches here transitively through hpdf, but
# the core's own use should not depend on that.
target_link_libraries(cad_core_lib PUBLIC ${OpenCASCADE_LIBRARIES} planegcs dxfrw hpdf clipper2 zlibstatic)

add_executable(cad_core
  src/app.cpp
  src/main.cpp
  src/app/body_modifier_command_handlers.cpp
  src/app/cam_command_handlers.cpp
  src/app/construction_command_handlers.cpp
  src/app/corner_trim_command_handlers.cpp
  src/app/document_session_command_handlers.cpp
  src/app/drawing_command_handlers.cpp
  src/app/drawing_template_command_handlers.cpp
  src/app/extrude_command_handlers.cpp
  src/app/feature_command_handlers.cpp
  src/app/fillet_command_handlers.cpp
  src/app/import_command_handlers.cpp
  src/app/pcb_command_handlers.cpp
  src/app/sketch_create_command_handlers.cpp
  src/app/sketch_edit_command_handlers.cpp
  src/app/sketch_tool_command_handlers.cpp
  src/app/sketch_utility_command_handlers.cpp
  src/app/solid_feature_command_handlers.cpp
  src/app/threaded_command_handlers.cpp
  src/app/trim_preview_command_handlers.cpp
)

target_link_libraries(cad_core PRIVATE cad_core_lib)

# Tauri looks for cad_core.exe in build/ (not build/Release/).
add_custom_command(TARGET cad_core POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    $<TARGET_FILE:cad_core>
    ${CMAKE_BINARY_DIR}/$<TARGET_FILE_NAME:cad_core>
  COMMENT "Copying cad_core to build/ for Tauri"
)

# Full-core test suite: links cad_core_lib instead of recompiling
# ${CAD_CORE_SOURCES} per target.  The include list matches the old
# per-target block verbatim to preserve include order exactly.
function(polysmith_add_core_test NAME TEST_FILE)
  add_executable(${NAME} ${TEST_FILE})
  target_include_directories(${NAME} PRIVATE
    src
    ${CMAKE_SOURCE_DIR}/../../third_party
    ${PLANEGCS_DIR}
    ${CMAKE_SOURCE_DIR}/native_compat
    ${PLANEGCS_DIR}/headers
    ${Boost_INCLUDE_DIRS}
  )
  target_link_libraries(${NAME} PRIVATE cad_core_lib)
endfunction()

add_executable(cad_core_cam2d_test
  # cam2d + cam_planning only — no cad_core / protocol dependency, so
  # no logger stub needed.  cam_planning (wire sampling) links OCCT.
  src/core/cam/cam2d.cpp
  src/core/cam/cam_planning.cpp
  tests/cam2d_test.cpp
)

target_include_directories(cad_core_cam2d_test PRIVATE
  src
  ${CMAKE_SOURCE_DIR}/../../third_party
  ${CMAKE_SOURCE_DIR}/native_compat
  ${OCCT_ROOT}/inc
)

target_link_libraries(cad_core_cam2d_test PRIVATE
  ${OpenCASCADE_LIBRARIES}
)

add_executable(cad_core_sketch_profile_test
  # Sketch code logs through the structured logger (e.g. the
  # PS_TRACE_FACES face-walk trace); this target is built without the
  # protocol dependency chain, so tests/logger_stub.cpp supplies
  # the logger symbols as a plain stderr writer.  Spline profile
  # intersections DO need OCCT (spline_profile_occt.cpp), so this
  # target links the OCCT libraries like the full-core suites.
  tests/logger_stub.cpp
  tests/text_engine_stub.cpp
  src/core/sketch/constraint_solver.cpp
  src/core/sketch/dof_counter.cpp
  src/core/sketch/formula_eval.cpp
  src/core/sketch/inference_engine.cpp
  src/core/sketch/sketch_feature.cpp
  src/core/sketch/sketch_profile.cpp
  src/core/sketch/sketch_curve.cpp
  src/core/sketch/spline_profile_occt.cpp
  src/core/sketch/trim_engine.cpp
  tests/sketch_profile_test.cpp
)

target_include_directories(cad_core_sketch_profile_test PRIVATE
  src
  ${PLANEGCS_DIR}
  ${CMAKE_SOURCE_DIR}/native_compat
  ${PLANEGCS_DIR}/headers
  ${Boost_INCLUDE_DIRS}
  # feature.h → body_feature_types.h now includes TopoDS_Shape.hxx
  # (step_import parameters); header-only, so no link change.
  ${OCCT_ROOT}/inc
)

target_link_libraries(cad_core_sketch_profile_test PRIVATE
  planegcs
  ${OpenCASCADE_LIBRARIES}
)

polysmith_add_core_test(cad_core_multi_profile_extrude_test tests/multi_profile_extrude_test.cpp)

polysmith_add_core_test(cad_core_solver_radius_mapping_test tests/solver_radius_mapping_test.cpp)

polysmith_add_core_test(cad_core_cam_face_reference_test tests/cam_face_reference_test.cpp)

polysmith_add_core_test(cad_core_cam_save_load_test tests/cam_save_load_test.cpp)
polysmith_add_core_test(cad_core_format_version_test tests/cad_core_format_version_test.cpp)

polysmith_add_core_test(cad_core_cam_commands_test tests/cam_commands_test.cpp)

polysmith_add_core_test(cad_core_cam_machine_library_test tests/cam_machine_library_test.cpp)
polysmith_add_core_test(cad_core_tool_library_test tests/tool_library_test.cpp)
polysmith_add_core_test(cad_core_tool_table_io_test tests/tool_table_io_test.cpp)

polysmith_add_core_test(cad_core_cam_export_test tests/cam_export_test.cpp)

polysmith_add_core_test(cad_core_cam_profile_reference_test tests/cam_profile_reference_test.cpp)

polysmith_add_core_test(cad_core_cam_refresh_test tests/cam_refresh_test.cpp)

polysmith_add_core_test(cad_core_grbl_post_test tests/grbl_post_test.cpp)

polysmith_add_core_test(cad_core_lasergrbl_post_test tests/lasergrbl_post_test.cpp)

polysmith_add_core_test(cad_core_linuxcnc_post_test tests/linuxcnc_post_test.cpp)

polysmith_add_core_test(cad_core_cam_generators_test tests/cam_generators_test.cpp)

# 2D Pocket generator suite — outer-wire selection, hole/island
# subtraction, island-top levels, dependency degradation, payload.
polysmith_add_core_test(cad_core_pocket_2d_test tests/pocket_2d_test.cpp)

# 2D Contour generator suite — side × direction combos, on-line, exact
# arcs + polyline fallback, profile input, frame mirroring, precedence,
# defaults, error paths, payload round-trip.
polysmith_add_core_test(cad_core_contour_2d_test tests/contour_2d_test.cpp)

# Adaptive Clearing generator suite — concentric spiral families,
# climb directions, island/boss avoidance, stepdown levels, warnings,
# error paths, dependency degradation, payload round-trip.
polysmith_add_core_test(cad_core_adaptive_clearing_test tests/adaptive_clearing_test.cpp)

# Open Slot generator suite — edge → adjacent-top-face inward cut,
# climb/conventional walk, stepdown levels, multi-edge ordering, error
# paths, dependency degradation, guards, payload round-trip.
polysmith_add_core_test(cad_core_cam_slot_test tests/cam_slot_test.cpp)
polysmith_add_core_test(cad_core_cam_engrave_test tests/cam_engrave_test.cpp)

polysmith_add_core_test(cad_core_plugin_feature_test tests/plugin_feature_test.cpp)
polysmith_add_core_test(cad_core_boolean_cut_test tests/boolean_cut_test.cpp)
polysmith_add_core_test(cad_core_extrude_auto_operation_test tests/extrude_auto_operation_test.cpp)
polysmith_add_core_test(cad_core_extrude_from_object_test tests/extrude_from_object_test.cpp)
polysmith_add_core_test(cad_core_extrude_multi_target_test tests/extrude_multi_target_test.cpp)
polysmith_add_core_test(cad_core_extrude_extend_to_face_test tests/extrude_extend_to_face_test.cpp)
polysmith_add_core_test(cad_core_extrude_cut_preview_test tests/extrude_cut_preview_test.cpp)
polysmith_add_core_test(cad_core_extrude_join_touching_test tests/extrude_join_touching_test.cpp)
polysmith_add_core_test(cad_core_extrude_thin_two_sides_test tests/extrude_thin_two_sides_test.cpp)
polysmith_add_core_test(cad_core_extrude_to_offset_test tests/extrude_to_offset_test.cpp)
polysmith_add_core_test(cad_core_extrude_symmetric_offset_test tests/extrude_symmetric_offset_test.cpp)
polysmith_add_core_test(cad_core_extrude_all_bodies_test tests/extrude_all_bodies_test.cpp)
polysmith_add_core_test(cad_core_extrude_taper_corner_test tests/extrude_taper_corner_test.cpp)
polysmith_add_core_test(cad_core_extrude_from_level_test tests/extrude_from_level_test.cpp)
polysmith_add_core_test(cad_core_boolean_result_test tests/boolean_result_test.cpp)

polysmith_add_core_test(cad_core_extrude_quality_test tests/extrude_quality_test.cpp)

polysmith_add_core_test(cad_core_extrude_refresh_test tests/extrude_refresh_test.cpp)

polysmith_add_core_test(cad_core_sketch_rounded_rectangle_test tests/sketch_rounded_rectangle_test.cpp)

polysmith_add_core_test(cad_core_line_type_test tests/line_type_test.cpp)

polysmith_add_core_test(cad_core_sketch_partial_event_test tests/sketch_partial_event_test.cpp)

polysmith_add_core_test(cad_core_add_sketch_point_test tests/add_sketch_point_test.cpp)

polysmith_add_core_test(cad_core_sketch_move_test tests/sketch_move_test.cpp)

# Ellipse entity regression suite — creation, exact profile edge,
# extrude smoke, move preservation, construction exclusion.
polysmith_add_core_test(cad_core_ellipse_test tests/ellipse_test.cpp)

# Spline entity regression suite — control-point creation, pole drag
# re-fit, exact profile set, extrude smoke, move, trim rejection,
# save/load round-trip.
polysmith_add_core_test(cad_core_spline_test tests/spline_test.cpp)

# Slot entity regression suite — expansion to 2 lines + 2 arcs,
# exact profile set, param update re-expansion, generated-entity
# guards, move, extrude smoke.
polysmith_add_core_test(cad_core_slot_test tests/slot_test.cpp)

# Sketch chamfer regression suite — symmetric/asymmetric chamfers,
# distance edits (both epsilon sides), delete restores the corner,
# full profile set on a chamfered rectangle, fillet conflict.
polysmith_add_core_test(cad_core_sketch_chamfer_test tests/sketch_chamfer_test.cpp)

# Sketch fillet arc-operand regression suite — line-arc / arc-arc
# creation (hand-computed tangent-circle geometry), corner-at-END
# mutation, radius edit, delete restore, oversized/tangent/
# construction rejections, enforcement after operand edits, profile
# set, sibling cleanup, and the v1 line-line regression.
polysmith_add_core_test(cad_core_sketch_fillet_arc_test tests/sketch_fillet_arc_test.cpp)

# Sketch extend regression suite — line/arc extension both directions,
# closed-loop profile after extend, generated-entity rejection,
# constraint preservation, arc angle dim flips to driven.
polysmith_add_core_test(cad_core_extend_test tests/extend_test.cpp)

# Sketch offset regression suite — line/circle/arc offsets on both
# distance signs, sweep preservation, collapse/invert rejection,
# construction/generated/unsupported rejection.
polysmith_add_core_test(cad_core_offset_test tests/offset_test.cpp)

# Sketch transform regression suite — in-place scale (H/V preserved,
# radii scaled, dims flipped/re-measured), exploded copies (fresh
# ids, vertex topology preserved among copies, H/V stripped on
# rotated copies), single-undo, two-profile copy.
polysmith_add_core_test(cad_core_transform_test tests/transform_test.cpp)

# Circle creation-mode regression suite — two/three-point circles,
# tangent-to-lines with circle-slave radius re-derivation, incenter,
# both wedge sides, full profile set.
polysmith_add_core_test(cad_core_circle_modes_test tests/circle_modes_test.cpp)

# Dimension-completion regression suite — diameter display, arc
# angle sweeps, arc length driving.
polysmith_add_core_test(cad_core_dimension_completion_test tests/dimension_completion_test.cpp)

# Line-line angle dimension regression suite — normal driving, reflex
# target normalisation (the "solver flips the sketch" bug), T-junction
# dir_away measurement, and line_angle driving.
polysmith_add_core_test(cad_core_sketch_angle_dimension_test tests/sketch_angle_dimension_test.cpp)

# Sketch array regression suite — linear/circular exploded copies,
# unique ids, on-circle placement (1e-6), single-undo removal.
polysmith_add_core_test(cad_core_array_test tests/array_test.cpp)

# Intersecting-arcs extrude regression — the lobe between two arcs
# must cut its bottom-cap hole, not wire it as a giant complement
# region (the "thin wall" bug, res/part.json geometry).
polysmith_add_core_test(cad_core_intersecting_arcs_extrude_test tests/intersecting_arcs_extrude_test.cpp)

# Trim regression suite — the hovered segment index must decide the
# trim (not a re-derived click segment), and the arc-aware distance
# metric must replace the chord fallback for long arc segments.
polysmith_add_core_test(cad_core_trim_test tests/trim_test.cpp)

# Trim redesign — stage-isolated verification (--stage N / --list).
# Stage map: 1 Phase-0 behaviors, 2 constraint transfer, 3 driven dims
# + fillet cleanup, 4 projection pruning, 5 corner trim, 6 extend,
# 7 split, 8 drag-paint stroke with one undo entry.
polysmith_add_core_test(cad_core_trim_stages_test tests/trim_stages_test.cpp)
polysmith_add_core_test(cad_core_undo_stages_test tests/undo_stages_test.cpp)
polysmith_add_core_test(cad_core_collapsed_line_cleanup_test tests/collapsed_line_cleanup_test.cpp)
polysmith_add_core_test(cad_core_extrude_profile_degrade_test tests/extrude_profile_degrade_test.cpp)
polysmith_add_core_test(cad_core_sketch_diagnostics_test tests/sketch_diagnostics_test.cpp)
polysmith_add_core_test(cad_core_select_feature_profiles_test tests/select_feature_profiles_test.cpp)
polysmith_add_core_test(cad_core_axis_constraint_driven_test tests/axis_constraint_driven_test.cpp)
polysmith_add_core_test(cad_core_auto_constraint_detection_test tests/auto_constraint_detection_test.cpp)
polysmith_add_core_test(cad_core_auto_constrain_apply_test tests/auto_constrain_apply_test.cpp)

# What a rectangle IS as constraints — one horizontal, two parallel pairs, one
# 90 degree angle, DOF 4, and no coordinate drift when the relations already
# hold. Pinned separately from the tool so the contract survives refactors.
polysmith_add_core_test(cad_core_rectangle_constraints_test tests/rectangle_constraints_test.cpp)
polysmith_add_core_test(cad_core_solver_solution_check_test tests/solver_solution_check_test.cpp)
polysmith_add_core_test(cad_core_committed_attach_test tests/committed_attach_test.cpp)
polysmith_add_core_test(cad_core_point_on_circle_test tests/point_on_circle_test.cpp)

# Constraint-completion regression suite — symmetric, collinear,
# midpoint, tangent pairs, and parametric anchor-t enforcement.
polysmith_add_core_test(cad_core_constraint_completion_test tests/constraint_completion_test.cpp)

# Parametric arc regression suite — GCS::Arc solver integration: driving
# radius/angle dimensions, shared-endpoint drag, over-constraint fallback,
# complete profile sets for mixed line+arc loops.
polysmith_add_core_test(cad_core_parametric_arc_test tests/parametric_arc_test.cpp)

# Arc ↔ line shared-endpoint regression suite — real vs trimmed arcs with
# shared-end lines: centre-drag rigid-arc invariant (radius/sweep/on-circle
# preserved), commit convergence, and the is_fixed/ccw/vertex-id field diff.
polysmith_add_core_test(cad_core_sketch_arc_lines_test tests/sketch_arc_lines_test.cpp)

# Sketch tool whitelist regression suite — the two sketch-tool whitelists
# (validate_tool / is_supported_sketch_tool) must accept identical ids,
# and commands.schema.json must match the real command vocabulary.
polysmith_add_core_test(cad_core_tool_whitelist_test tests/tool_whitelist_test.cpp)

# Selection/highlight regression suite — stale selection clears and the
# central prune pass (feature/highlight).
polysmith_add_core_test(cad_core_selection_test tests/cad_core_selection_test.cpp)

# Face-projection arc recovery regression suite (feature/projection-arcs).
polysmith_add_core_test(cad_core_face_projection_arc_test tests/face_projection_arc_test.cpp)

polysmith_add_core_test(cad_core_stl_writer_test tests/stl_writer_test.cpp)

polysmith_add_core_test(cad_core_stl_import_test tests/stl_import_test.cpp)

polysmith_add_core_test(cad_core_dxf_import_export_test tests/dxf_import_export_test.cpp)

polysmith_add_core_test(cad_core_step_import_test tests/step_import_test.cpp)
polysmith_add_core_test(cad_core_step_assembly_tree_test tests/step_assembly_tree_test.cpp)
polysmith_add_core_test(cad_core_face_frame_derivation_test tests/face_frame_derivation_test.cpp)
polysmith_add_core_test(cad_core_pcb_gerber_test tests/pcb_gerber_test.cpp)
polysmith_add_core_test(cad_core_pcb_polygonize_test tests/pcb_polygonize_test.cpp)
polysmith_add_core_test(cad_core_pcb_excellon_test tests/pcb_excellon_test.cpp)
polysmith_add_core_test(cad_core_pcb_layer_test tests/pcb_layer_test.cpp)
polysmith_add_core_test(cad_core_pcb_layer_attestation_test tests/pcb_layer_attestation_test.cpp)
polysmith_add_core_test(cad_core_pcb_layer_cut_test tests/pcb_layer_cut_test.cpp)

polysmith_add_core_test(cad_core_viewport_seam_enumeration_test tests/viewport_seam_enumeration_test.cpp)

polysmith_add_core_test(cad_core_iges_import_export_test tests/iges_import_export_test.cpp)

# Text engine unit tests — links only the engine + OCCT font stack
# (no full CAD core), so font behavior is exercised in isolation.
add_executable(cad_core_text_engine_test
  tests/text_engine_test.cpp
  src/core/text_engine.cpp
  tests/logger_stub.cpp
)

target_include_directories(cad_core_text_engine_test PRIVATE
  src
  ${CMAKE_SOURCE_DIR}/../../third_party
)

target_link_libraries(cad_core_text_engine_test PRIVATE
  ${OpenCASCADE_LIBRARIES}
)

# Sketch text integration tests — drive the full DocumentManager like
# sketch_move_test: expansion, profiles, guards, extrude, save/load.
polysmith_add_core_test(cad_core_text_test tests/text_test.cpp)

# HLR provenance spike (ISO Drawing workbench P0) — verifies the
# DataStructure() → EdgeMap/EDataArray mapping that anchors projected
# drawing edges to source topology.
polysmith_add_core_test(cad_core_hlr_provenance_test tests/hlr_provenance_test.cpp)
polysmith_add_core_test(cad_core_drawing_save_load_test tests/cad_core_drawing_save_load_test.cpp)
polysmith_add_core_test(cad_core_drawing_template_test tests/cad_core_drawing_template_test.cpp)
polysmith_add_core_test(cad_core_drawing_projection_test tests/cad_core_drawing_projection_test.cpp)
polysmith_add_core_test(cad_core_drawing_section_test tests/cad_core_drawing_section_test.cpp)
polysmith_add_core_test(cad_core_drawing_detail_test tests/cad_core_drawing_detail_test.cpp)
polysmith_add_core_test(cad_core_drawing_sheet_test tests/cad_core_drawing_sheet_test.cpp)
polysmith_add_core_test(cad_core_drawing_dimension_test tests/cad_core_drawing_dimension_test.cpp)
polysmith_add_core_test(cad_core_drawing_title_block_test tests/cad_core_drawing_title_block_test.cpp)
polysmith_add_core_test(cad_core_drawing_export_test tests/cad_core_drawing_export_test.cpp)
polysmith_add_core_test(cad_core_drawing_pdf_export_test tests/cad_core_drawing_pdf_export_test.cpp)
polysmith_add_core_test(cad_core_drawing_note_test tests/cad_core_drawing_note_test.cpp)
polysmith_add_core_test(cad_core_drawing_annotation_test tests/cad_core_drawing_annotation_test.cpp)
