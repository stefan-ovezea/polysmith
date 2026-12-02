#pragma once

#include <TopoDS_Shape.hxx>

#include "core/document/feature.h"

namespace polysmith::core {

// Build a world-space OCCT solid for any single feature kind that
// produces geometry. Throws std::runtime_error for unsupported features.
TopoDS_Shape build_box_shape(const BoxFeatureParameters& parameters);
TopoDS_Shape build_cylinder_shape(const CylinderFeatureParameters& parameters);
TopoDS_Shape build_extrude_shape(const ExtrudeFeatureParameters& parameters);
TopoDS_Shape build_loft_shape(const LoftFeatureParameters& parameters);
TopoDS_Shape build_revolve_shape(const RevolveFeatureParameters& parameters);
TopoDS_Shape build_sweep_shape(const SweepFeatureParameters& parameters);
TopoDS_Shape build_hole_cutter_shape(const HoleFeatureParameters& parameters);
TopoDS_Shape build_fastener_shape(const FastenerFeatureParameters& parameters);
TopoDS_Shape build_plugin_feature_shape(
    const PluginFeatureParameters& parameters);
TopoDS_Shape build_mesh_import_shape(
    const MeshImportFeatureParameters& parameters);
// Cached form: reads the STL once per session unless the file changed. See
// mesh_import_helpers.h.
TopoDS_Shape build_mesh_import_shape(
    const std::string& feature_id,
    const MeshImportFeatureParameters& parameters);
TopoDS_Shape build_step_import_shape(const std::string& feature_id);
TopoDS_Shape build_iges_import_shape(const std::string& feature_id);

// Convenience that dispatches on FeatureEntry::kind. Returns a null shape
// for non-solid features (e.g. sketches) instead of throwing, so callers
// can simply skip nulls.
TopoDS_Shape build_feature_shape(const FeatureEntry& feature);

}  // namespace polysmith::core
