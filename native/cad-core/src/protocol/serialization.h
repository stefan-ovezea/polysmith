#pragma once

#include <nlohmann/json.hpp>

#include "core/cam/cam_operation.h"
#include "core/document/document.h"
#include "core/viewport/viewport.h"

namespace polysmith::protocol {

using json = nlohmann::json;

// When `include_opaque` is false (the default, used for document_state
// events), large opaque blobs the UI never reads — B-rep shape
// snapshots on mesh_to_body and standalone body copies — are omitted
// from the payload. Save/load passes true to persist them.
//
// `include_vertices` gates the sketch's vertex table, `include_profiles` its
// detected profiles.  Both are DERIVED: recomputed on every refresh and, on a
// dense sketch, 85 % of an edit's payload (measured: 916 KB profiles + 306 KB
// vertices of a 1.44 MB `document_state`).  They are not pushed on the event
// stream:
//
//  * vertices stay for the ACTIVE sketch only — hover, picking and drag read
//    them synchronously on the interaction path;
//  * profiles are never persisted — they are recomputed on load from the
//    sketch entities (their ids are deterministic), so save/load both strip
//    them.  Consumers that need them (region list, source labels, extrude
//    defaults) fetch them with `get_sketch_profiles`;
//  * `profile_count`/`vertex_count` are always reported, for presence checks and
//    to tell the client when to refetch.
json to_payload(const polysmith::core::FeatureEntry& feature,
                bool include_opaque = false,
                bool include_vertices = false,
                bool include_profiles = false);
// `include_all_sketch_vertices` keeps every sketch's vertex table, not just the
// open sketch's: the table is NOT re-derived on load, so a SAVE must use it or
// the file comes back with dangling vertex references (see the .inc).
json to_payload(const polysmith::core::DocumentState& document,
                bool include_opaque = false,
                bool include_all_sketch_vertices = false);
// Just the selection fields (see impl/selection_to_payload.inc): the payload a
// select_* command replies with instead of the whole document.
json to_selection_payload(const polysmith::core::DocumentState& document);
json to_payload(const polysmith::core::SessionState& session);
json to_payload(const polysmith::core::ViewportBoxPrimitive& primitive);
json to_payload(const polysmith::core::ViewportCylinderPrimitive& primitive);
json to_payload(const polysmith::core::ViewportPolygonExtrudePrimitive& primitive);
json to_payload(const polysmith::core::ViewportSolidFace& face);
json to_payload(const polysmith::core::ViewportSketchLinePrimitive& primitive);
json to_payload(const polysmith::core::ViewportSketchCirclePrimitive& primitive);
json to_payload(const polysmith::core::ViewportSketchArcPrimitive& primitive);
json to_payload(const polysmith::core::ViewportSketchVertexPrimitive& primitive);
json to_payload(const polysmith::core::ViewportSketchDimensionPrimitive& primitive);
json to_payload(const polysmith::core::ViewportSketchConstraintPrimitive& primitive);
json to_payload(const polysmith::core::ViewportSketchProfilePrimitive& primitive);
json to_payload(const polysmith::core::ViewportToolpathPrimitive& primitive);
json to_payload(const polysmith::core::ViewportDrawingCurve& curve);
json to_payload(const polysmith::core::ViewportDrawingText& text);
json to_payload(const polysmith::core::ViewportState& viewport);
// Delta form: bodies whose fingerprint matches `known_mesh_revisions` are not
// re-sent; `mesh_revisions` always carries every current body's fingerprint and
// `removed_meshes` the ids the client still has but the document no longer does.
json to_payload(
    const polysmith::core::ViewportState& viewport,
    const std::map<std::string, std::string>& known_mesh_revisions,
    int known_revision);

// ── CAM types (cam_types.h) ─────────────────────────────────────

json to_payload(const polysmith::core::Bounds3D& b);
json to_payload(const polysmith::core::FaceAttestation& att);
json to_payload(const polysmith::core::EdgeAttestation& att);
json to_payload(const polysmith::core::SketchProfileAttestation& att);
json to_payload(const polysmith::core::PcbLayerAttestation& att);
json to_payload(const polysmith::core::LaserCutParameters& laser);
json to_payload(const polysmith::core::LaserTestPatternParameters& pattern);
json to_payload(const polysmith::core::ContourParameters& contour);
json to_payload(const polysmith::core::SlotParameters& slot);
json to_payload(const polysmith::core::EngraveParameters& engrave);
json to_payload(const polysmith::core::LaserMachineSettings& machine);
json to_payload(const polysmith::core::GeometryReference& ref);
json to_payload(const polysmith::core::StockDefinition& s);
json to_payload(const polysmith::core::MachineAxes& ma);
json to_payload(const polysmith::core::WcsOrigin& wcs);
json to_payload(const polysmith::core::CamSetup& setup);
json to_payload(const polysmith::core::ToolEntry& tool);
json to_payload(const polysmith::core::CamGeometryReferences& geo);
json to_payload(const polysmith::core::CamOperationParameters& p);
json to_payload(const polysmith::core::CamOperationDependencies& d);
json to_payload(const polysmith::core::ExternalStorage& es);
json to_payload(const polysmith::core::ToolpathCache& tc);
json to_payload(const polysmith::core::CamOperation& op);
json to_payload(const polysmith::core::PostProcessor& pp);
json to_payload(const polysmith::core::MachineDefinition& machine);
json to_payload(const polysmith::core::CamDocumentData& cam);

polysmith::core::ExtrudeFeatureParameters extrude_parameters_from_payload(
    const json& payload);

// Patch form: fields absent from the payload keep their value in `base`. Used by
// `update_extrude_parameters`, whose caller (the extrude panel's advanced block)
// sends only the controls it changed.
polysmith::core::ExtrudeFeatureParameters extrude_parameters_from_payload(
    const json& payload,
    polysmith::core::ExtrudeFeatureParameters base);

// Inverse of `to_payload(DocumentState)`. Used when loading a saved
// `.polysmith` document back into the core. Throws std::runtime_error on
// malformed payloads.
polysmith::core::FeatureEntry feature_entry_from_payload(const json& payload);
polysmith::core::DocumentState document_from_payload(const json& payload);

// Inverse of to_payload(CamDocumentData). Missing fields fall back to
// struct defaults so documents saved before a field existed still load.
polysmith::core::CamDocumentData cam_document_data_from_payload(
    const json& payload);

// ── CAM per-type inverses (used by the app command handlers) ──────

polysmith::core::CamSetup cam_setup_from_payload(const json& payload);
polysmith::core::StockDefinition stock_definition_from_payload(
    const json& payload);
polysmith::core::ToolEntry tool_entry_from_payload(const json& payload);
polysmith::core::CamOperation cam_operation_from_payload(const json& payload);
polysmith::core::CamGeometryReferences cam_geometry_references_from_payload(
    const json& payload);
polysmith::core::CamOperationParameters cam_operation_parameters_from_payload(
    const json& payload);
polysmith::core::LaserTestPatternParameters
laser_test_pattern_parameters_from_payload(const json& payload);
polysmith::core::ContourParameters contour_parameters_from_payload(
    const json& payload);
polysmith::core::SlotParameters slot_parameters_from_payload(
    const json& payload);
polysmith::core::EngraveParameters engrave_parameters_from_payload(
    const json& payload);
polysmith::core::LaserMachineSettings laser_machine_settings_from_payload(
    const json& payload);
polysmith::core::CamOperationDependencies cam_operation_dependencies_from_payload(
    const json& payload);
polysmith::core::PostProcessor post_processor_from_payload(const json& payload);
polysmith::core::MachineDefinition machine_definition_from_payload(
    const json& payload);

// ── Drawing types (drawing_types.h) ───────────────────────────────
//
// ProjectionResult/ProjectedEdgeRecord are RUNTIME-ONLY and
// deliberately have NO to_payload overload — generated projections
// must never enter a saved document (the toolpath contract).

json to_payload(const polysmith::core::DrawingViewFrame& frame);
json to_payload(const polysmith::core::SourceEdgeWitness& witness);
json to_payload(const polysmith::core::SectionDefinition& section);
json to_payload(const polysmith::core::TitleBlock& title_block);
json to_payload(const polysmith::core::DrawingSheet& sheet);
json to_payload(const polysmith::core::AnnotationExtension& extension);
json to_payload(const polysmith::core::Annotation& annotation);
json to_payload(const polysmith::core::SheetNote& note);
json to_payload(const polysmith::core::DetailDefinition& detail);
json to_payload(const polysmith::core::DrawingView& view);
json to_payload(const polysmith::core::Drawing& drawing);
json to_payload(const polysmith::core::DrawingDocumentData& drawing);

// Inverse of to_payload(DrawingDocumentData).  Missing fields fall
// back to struct defaults so documents saved before a field existed
// still load.
polysmith::core::DrawingDocumentData drawing_document_data_from_payload(
    const json& payload);

// ── Drawing per-type inverses (used by the app command handlers) ──

polysmith::core::Drawing drawing_from_payload(const json& payload);
polysmith::core::DrawingSheet drawing_sheet_from_payload(const json& payload);
polysmith::core::DrawingView drawing_view_from_payload(const json& payload);
polysmith::core::SectionDefinition section_definition_from_payload(
    const json& payload);
polysmith::core::DetailDefinition detail_definition_from_payload(
    const json& payload);
polysmith::core::TitleBlock title_block_from_payload(const json& payload);
polysmith::core::AnnotationExtension annotation_extension_from_payload(
    const json& payload);

}  // namespace polysmith::protocol
