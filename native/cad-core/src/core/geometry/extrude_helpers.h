#pragma once

#include <optional>
#include <string>
#include <utility>

#include <TopoDS_Shape.hxx>
#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>

#include "core/document/body_feature_types.h"
#include "core/document/document.h"
#include "core/geometry/body_compiler.h"

namespace polysmith::core {

// ── Extrude extent resolution ───────────────────────────────────────────
gp_Vec extrude_normal_vector(const ExtrudeFeatureParameters& params,
                             double side_sign);
gp_Pnt extrude_plane_origin(const ExtrudeFeatureParameters& params);
std::optional<std::pair<double, double>> body_projection_range(
    const TopoDS_Shape& shape, const gp_Pnt& origin, const gp_Vec& direction);
std::optional<double> distance_to_body_boundary(
    const CompiledBodies& compiled, const std::optional<std::string>& body_id,
    const gp_Pnt& origin, const gp_Vec& direction, double start_offset,
    bool through_all);
std::optional<double> distance_to_face_plane(const DocumentState& document,
                                             const std::string& face_id,
                                             const gp_Pnt& origin,
                                             const gp_Vec& direction,
                                             double start_offset);
// The same measurement without the "must be ahead of the origin" filter, so a
// face behind the sketch plane gives a negative offset: that is where a side
// starts for From Object.
//
// `through` is the point the level is taken through. A face at a slant to the
// extrusion is met at a different level by every point of the profile, so the
// point decides where the solid starts: From Object passes the profile's own
// middle, which is SolidCraft's `from_level`. Without it the face frame's origin
// stands in - an arbitrary point on the face, which made a slanted face start at
// a level that did not depend on where the profile was drawn.
std::optional<double> signed_distance_to_face_plane(
    const DocumentState& document,
    const std::string& face_id,
    const gp_Pnt& origin,
    const gp_Vec& direction,
    const std::optional<gp_Pnt>& through = std::nullopt);
// End a prism on a face that is NOT planar - a cylinder, cone, sphere or torus -
// by trimming it at the face's surface carried past the face's edges
// (`extend_to_face`). No distance can express that end: the surface crosses the
// prism at a different place for every point of the profile.
//
// The prism is built long enough to pass the surface, split by a face made of
// that surface, and the piece on the `origin` side of the first crossing is
// kept. Throws when the surface never crosses the prism, so the feature reports
// a reason instead of keeping the untrimmed solid.
// Takes the face already resolved: the compiler calls this from inside its own
// compile pass, so it must not resolve a face the usual way (that recompiles).
TopoDS_Shape trim_prism_at_face_surface(const TopoDS_Face& face,
                                        const TopoDS_Shape& prism,
                                        const gp_Pnt& origin,
                                        const gp_Vec& direction);
void resolve_extrude_side_extent(const DocumentState& document,
                                 ExtrudeFeatureParameters& params,
                                 ExtrudeFeatureParameters::SideParameters& side,
                                 double side_sign);
void normalize_extrude_parameters(const DocumentState& document,
                                  ExtrudeFeatureParameters& params);

// ── Extrude body-contact detection ──────────────────────────────────────
bool shapes_intersect_with_volume(const TopoDS_Shape& a, const TopoDS_Shape& b);
bool shapes_touch_without_volume(const TopoDS_Shape& a, const TopoDS_Shape& b);
// The body the extrude's material goes INTO - they share volume, not merely a
// face - for `operation: auto`. Empty when it goes into nothing, so the caller
// joins instead. Unlike shapes_intersect_with_volume this never answers from
// bounding boxes: a tool that merely sits inside the body's box does not count.
std::optional<std::string> find_body_entered_by_extrude(
    const DocumentState& document, const ExtrudeFeatureParameters& parameters);
std::optional<std::string> find_intersecting_body_for_extrude(
    const DocumentState& document, const ExtrudeFeatureParameters& parameters);
std::optional<std::string> find_touching_body_for_extrude(
    const DocumentState& document, const ExtrudeFeatureParameters& parameters);

}  // namespace polysmith::core
