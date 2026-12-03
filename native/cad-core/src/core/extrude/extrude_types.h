#pragma once

#include <optional>
#include <string>
#include <vector>

#include "core/document/plane_frame.h"
#include "core/sketch/sketch_geometry_types.h"
#include "core/sketch/sketch_types.h"

namespace polysmith::core {

struct ExtrudeFeatureParameters {
  struct SideParameters {
    // "distance", "through_all", "to_object", or "to_next".
    std::string extent_type = "distance";
    double distance = 10.0;
    double start_offset = 0.0;
    double taper_angle_degrees = 0.0;
    std::optional<std::string> target_reference_id;
    // To Object: stop this far past the face it ends on (negative: short of it).
    double to_offset = 0.0;
    // From Object: a face id this side STARTS at, instead of the sketch plane.
    // The distance is measured from that face along the extrusion, so the solid
    // begins there and the face is re-resolved on every rebuild.
    std::optional<std::string> from_reference_id;
    // To Object on a face that is not planar: end on the face's SURFACE carried
    // past its edges (SolidCraft's extend_to_face). A distance cannot express
    // that end, so the built solid is trimmed at the surface instead.
    bool extend_to_face = false;
    // Set by the resolver when a trim is owed: the side runs past the body and
    // the compiler trims the solid at this face's surface. Derived state, so it
    // is never written to the document.
    std::string trim_face_id;
  };

  struct ThinParameters {
    bool enabled = false;
    double thickness = 1.0;
    // "center", "inside", "outside", or "two_sides".
    std::string placement = "center";
    // two_sides: the thickness on the OTHER side of the path, so the wall can be
    // a different width each way (the `thickness` is then the inside one).
    double thickness2 = 0.0;
  };

  std::string sketch_feature_id;
  std::string profile_id;
  std::vector<std::string> profile_ids;
  std::vector<std::string> open_entity_ids;
  std::string plane_id;
  std::optional<PlaneFrame> plane_frame;
  std::string profile_kind;
  double start_x;
  double start_y;
  double width;
  double height;
  double radius;
  std::vector<SketchProfilePoint> profile_points;
  std::vector<std::vector<SketchProfilePoint>> inner_loops;
  std::vector<std::vector<SketchProfilePoint>> additional_profile_points;
  std::vector<std::vector<std::vector<SketchProfilePoint>>> additional_inner_loops;
  // Wire-path data for additional profiles — when non-empty,
  // wrap_with_additional_profiles uses the exact-curve wire builder
  // instead of polygon approximation for the corresponding profile.
  std::vector<std::vector<std::string>> additional_sketch_edge_ids;
  std::vector<std::vector<SketchArcDescriptor>> additional_arc_descriptors;
  std::vector<std::vector<ProfileBoundaryEdge>> additional_boundary_edges;
  // Sketch wire data — when non-empty, build_extrude_shape uses exact OCCT
  // curves (GC_MakeSegment / GC_MakeArcOfCircle / gp_Circ) instead of
  // polygon-approximating the boundary with BRepBuilderAPI_MakePolygon.
  std::vector<std::string> sketch_edge_ids;  // in boundary walk order
  std::vector<SketchLine> sketch_lines;
  std::vector<SketchArc> sketch_arcs;
  std::vector<SketchCircle> sketch_circles;
  // Exact arc descriptors for every contiguous run of circle edges in
  // sketch_edge_ids.  Populated by make_extrude_parameters_for_profile;
  // used by make_sketch_wire to build exact GC_MakeArcOfCircle edges
  // without guessing from polygon samples.
  std::vector<SketchArcDescriptor> arc_descriptors;
  std::vector<ProfileBoundaryEdge> boundary_edges;
  // Exact boundary edges per hole of the main profile (one entry per
  // inner_loops index, in walk order).  When empty (legacy profiles /
  // old saves), hole wires fall back to the sampled inner_loops
  // points — which is why hole cuts used to come out polygonal.
  std::vector<std::vector<ProfileBoundaryEdge>> inner_loop_edges;
  double depth;
  // "one_side", "symmetric", or "two_sides".
  std::string extent_mode = "one_side";
  // Symmetric only, with a start offset: move the WHOLE prism by the offset
  // (false, SolidCraft's default) or push both halves away from the sketch
  // plane, leaving a clearance gap (true). Absent means the gap, which is what
  // every design saved before the flag had, so those rebuild unchanged.
  std::optional<bool> symmetric_offset;
  SideParameters side1{};
  std::optional<SideParameters> side2;
  ThinParameters thin{};
  std::string mode = "new_body";
  std::string operation = "new_body";
  std::string intersect_result = "replace_target";
  // What a Join makes of pieces that share no face (SolidCraft's `touching`):
  // "separate" wants them apart, so a tool that only adds a detached lump is
  // refused; "one_body" keeps every piece in one body.
  std::string touching = "separate";
  // How a taper closes the corners its offset opens (SolidCraft's `corner`):
  // "preserve_curvature" (the default - each wall continues as itself),
  // "tangent" (each runs on along its end tangent) or "round" (an arc about the
  // corner). A taper that closes IN needs no rule: the offset corner is already
  // sharp there, whichever join is asked for.
  std::string taper_corner = "preserve_curvature";
  std::optional<std::string> target_body_id;
  // A boolean applied to EVERY body in the model (SolidCraft's "empty targets
  // means all bodies"). Explicit, because an empty list here has always meant
  // "the most recent body" and re-reading it would silently re-route every
  // existing design.
  bool target_all_bodies = false;
  // A boolean applied to several bodies at once (an empty list: the single
  // `target_body_id`, or the most recent body as before).
  std::vector<std::string> target_body_ids;
};

}  // namespace polysmith::core
