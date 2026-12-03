#include "core/geometry/extrude_helpers.h"

#include <BRepAdaptor_Surface.hxx>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepAlgoAPI_Splitter.hxx>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRep_Tool.hxx>
#include <GeomAbs_SurfaceType.hxx>
#include <Geom_Surface.hxx>
#include <NCollection_List.hxx>
#include <Precision.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Vertex.hxx>
#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>
#include <Bnd_Box.hxx>
#include <TopAbs_ShapeEnum.hxx>
#include <TopExp_Explorer.hxx>

#include <array>
#include <cmath>
#include <limits>
#include <utility>

#include "core/geometry/face_geometry.h"
#include "core/geometry/feature_shape.h"

namespace polysmith::core {

gp_Vec extrude_normal_vector(const ExtrudeFeatureParameters& params,
                             double side_sign) {
  if (params.plane_frame.has_value()) {
    return gp_Vec(params.plane_frame->normal_x * side_sign,
                  params.plane_frame->normal_y * side_sign,
                  params.plane_frame->normal_z * side_sign);
  }
  if (params.plane_id == "ref-plane-xy") {
    return gp_Vec(0.0, 0.0, side_sign);
  }
  if (params.plane_id == "ref-plane-yz") {
    return gp_Vec(side_sign, 0.0, 0.0);
  }
  return gp_Vec(0.0, side_sign, 0.0);
}

gp_Pnt extrude_plane_origin(const ExtrudeFeatureParameters& params) {
  if (params.plane_frame.has_value()) {
    return gp_Pnt(params.plane_frame->origin_x,
                  params.plane_frame->origin_y,
                  params.plane_frame->origin_z);
  }
  return gp_Pnt(0.0, 0.0, 0.0);
}

std::optional<std::pair<double, double>> body_projection_range(
    const TopoDS_Shape& shape, const gp_Pnt& origin, const gp_Vec& direction) {
  if (shape.IsNull()) {
    return std::nullopt;
  }
  Bnd_Box box;
  BRepBndLib::Add(shape, box);
  if (box.IsVoid()) {
    return std::nullopt;
  }
  double xmin = 0.0;
  double ymin = 0.0;
  double zmin = 0.0;
  double xmax = 0.0;
  double ymax = 0.0;
  double zmax = 0.0;
  box.Get(xmin, ymin, zmin, xmax, ymax, zmax);
  const std::array<gp_Pnt, 8> corners = {
      gp_Pnt(xmin, ymin, zmin),
      gp_Pnt(xmin, ymin, zmax),
      gp_Pnt(xmin, ymax, zmin),
      gp_Pnt(xmin, ymax, zmax),
      gp_Pnt(xmax, ymin, zmin),
      gp_Pnt(xmax, ymin, zmax),
      gp_Pnt(xmax, ymax, zmin),
      gp_Pnt(xmax, ymax, zmax),
  };
  double min_projection = std::numeric_limits<double>::infinity();
  double max_projection = -std::numeric_limits<double>::infinity();
  for (const auto& corner : corners) {
    const gp_Vec delta(origin, corner);
    const double projection = delta.Dot(direction);
    min_projection = std::min(min_projection, projection);
    max_projection = std::max(max_projection, projection);
  }
  return std::make_pair(min_projection, max_projection);
}

std::optional<double> distance_to_body_boundary(
    const CompiledBodies& compiled, const std::optional<std::string>& body_id,
    const gp_Pnt& origin, const gp_Vec& direction, double start_offset,
    bool through_all) {
  std::optional<double> best;
  for (const auto& body : compiled.bodies) {
    if (body_id.has_value() && body.id != body_id.value()) {
      continue;
    }
    const auto range = body_projection_range(body.shape, origin, direction);
    if (!range.has_value()) {
      continue;
    }
    const double target =
        through_all ? range->second + std::max(1.0, range->second - range->first) * 0.05
                    : (range->first > start_offset ? range->first : range->second);
    const double distance = target - start_offset;
    if (distance <= 1.0e-6) {
      continue;
    }
    if (!best.has_value() || distance < best.value()) {
      best = distance;
    }
  }
  return best;
}

std::optional<double> signed_distance_to_face_plane(
    const DocumentState& document,
    const std::string& face_id,
    const gp_Pnt& origin,
    const gp_Vec& direction,
    const std::optional<gp_Pnt>& through) {
  const auto profile = compute_planar_face_profile(document, face_id);
  if (!profile.has_value()) {
    return std::nullopt;
  }
  const gp_Pnt plane_point(profile->plane_frame.origin_x,
                           profile->plane_frame.origin_y,
                           profile->plane_frame.origin_z);
  const gp_Vec plane_normal(profile->plane_frame.normal_x,
                            profile->plane_frame.normal_y,
                            profile->plane_frame.normal_z);
  const double denom = direction.Dot(plane_normal);
  if (std::abs(denom) <= 1.0e-8) {
    return std::nullopt;  // parallel: the face cannot say where to start
  }
  if (!through.has_value()) {
    // At the face frame's origin: the level the line through `origin` meets the
    // plane at.
    return gp_Vec(origin, plane_point).Dot(plane_normal) / denom;
  }
  // Through a given point: the line through `through` parallel to the extrusion
  // meets the plane at a step `s` along itself, and the start offset is how far
  // that point is along the extrusion plus `s`. For a face square to the
  // extrusion this is just the face's height, whatever point it is asked through
  // - which is why the face origin served in the first place; for a face at a
  // slant it is the level through that point, and no other.
  const double s = gp_Vec(through.value(), plane_point).Dot(plane_normal) / denom;
  return gp_Vec(origin, through.value()).Dot(direction) + s;
}

// The middle of the profile in world space: the point a slanted face's level is
// taken through. Empty when the profile says nothing about where its material
// is.
std::optional<gp_Pnt> profile_middle_in_world(
    const ExtrudeFeatureParameters& parameters) {
  double x = 0.0;
  double y = 0.0;
  if (!parameters.profile_points.empty()) {
    for (const auto& point : parameters.profile_points) {
      x += point.x;
      y += point.y;
    }
    const double count = static_cast<double>(parameters.profile_points.size());
    x /= count;
    y /= count;
  } else if (parameters.profile_kind == "circle") {
    // A circle carries its centre, not sample points.
    x = parameters.start_x;
    y = parameters.start_y;
  } else if (parameters.profile_kind == "rectangle") {
    x = parameters.start_x + parameters.width * 0.5;
    y = parameters.start_y + parameters.height * 0.5;
  } else {
    return std::nullopt;
  }
  if (parameters.plane_frame.has_value()) {
    const auto& frame = parameters.plane_frame.value();
    return gp_Pnt(frame.origin_x + frame.x_axis_x * x + frame.y_axis_x * y,
                  frame.origin_y + frame.x_axis_y * x + frame.y_axis_y * y,
                  frame.origin_z + frame.x_axis_z * x + frame.y_axis_z * y);
  }
  if (parameters.plane_id == "ref-plane-xy") {
    return gp_Pnt(x, y, 0.0);
  }
  if (parameters.plane_id == "ref-plane-yz") {
    return gp_Pnt(0.0, x, y);
  }
  return gp_Pnt(x, 0.0, y);
}

std::optional<double> distance_to_face_plane(
    const DocumentState& document,
    const std::string& face_id,
    const gp_Pnt& origin,
    const gp_Vec& direction,
    double start_offset) {
  const auto profile = compute_planar_face_profile(document, face_id);
  if (!profile.has_value()) {
    return std::nullopt;
  }
  const gp_Pnt target_origin(profile->plane_frame.origin_x,
                             profile->plane_frame.origin_y,
                             profile->plane_frame.origin_z);
  const gp_Vec target_normal(profile->plane_frame.normal_x,
                             profile->plane_frame.normal_y,
                             profile->plane_frame.normal_z);
  const double denom = direction.Dot(target_normal);
  if (std::abs(denom) <= 1.0e-8) {
    return std::nullopt;
  }
  const double t = gp_Vec(origin, target_origin).Dot(target_normal) / denom;
  const double distance = t - start_offset;
  return distance > 1.0e-6 ? std::optional<double>(distance) : std::nullopt;
}

TopoDS_Shape trim_prism_at_face_surface(const TopoDS_Face& face,
                                        const TopoDS_Shape& prism,
                                        const gp_Pnt& origin,
                                        const gp_Vec& direction) {
  if (prism.IsNull() || face.IsNull()) {
    throw std::runtime_error("To Object: there is no solid to end on the face");
  }
  BRepAdaptor_Surface adaptor(face);
  if (adaptor.GetType() == GeomAbs_Plane) {
    return prism;  // a plane needs no trim: a distance says the same thing
  }
  const Handle(Geom_Surface) surface = BRep_Tool::Surface(face);
  if (surface.IsNull()) {
    throw std::runtime_error("To Object: the face carries no surface");
  }

  // A face big enough to cut the prism clean through: the face's own parameter
  // range widened a long way, but never past a natural bound (a sphere's
  // latitude only runs -pi/2 .. pi/2, a cylinder's longitude one turn).
  double natural_u1 = 0.0, natural_u2 = 0.0, natural_v1 = 0.0, natural_v2 = 0.0;
  surface->Bounds(natural_u1, natural_u2, natural_v1, natural_v2);
  const auto widen = [](double low, double high, double natural_low,
                        double natural_high) {
    const double span = std::max(high - low, 1.0e-3);
    const double pad = std::max(span * 10.0, 1.0);
    double widened_low = low - pad;
    double widened_high = high + pad;
    // 1e100 is how OCCT spells "unbounded" (an infinite cylinder's v).
    if (std::abs(natural_low) < 1.0e100) {
      widened_low = std::max(widened_low, natural_low);
    }
    if (std::abs(natural_high) < 1.0e100) {
      widened_high = std::min(widened_high, natural_high);
    }
    return std::pair<double, double>{widened_low, widened_high};
  };
  const auto [u1, u2] =
      widen(adaptor.FirstUParameter(), adaptor.LastUParameter(), natural_u1,
            natural_u2);
  const auto [v1, v2] =
      widen(adaptor.FirstVParameter(), adaptor.LastVParameter(), natural_v1,
            natural_v2);

  TopoDS_Shape splitter_tool;
  try {
    BRepBuilderAPI_MakeFace big_face(surface, u1, u2, v1, v2,
                                     Precision::Confusion());
    if (!big_face.IsDone()) {
      throw std::runtime_error("the face's surface could not be extended");
    }
    splitter_tool = big_face.Face();
  } catch (const std::exception& error) {
    throw std::runtime_error(
        std::string("To Object: the face's surface could not be extended (") +
        error.what() + ")");
  }

  NCollection_List<TopoDS_Shape> arguments;
  arguments.Append(prism);
  NCollection_List<TopoDS_Shape> tools;
  tools.Append(splitter_tool);
  BRepAlgoAPI_Splitter splitter;
  splitter.SetArguments(arguments);
  splitter.SetTools(tools);
  splitter.Build();
  if (!splitter.IsDone() || splitter.Shape().IsNull()) {
    throw std::runtime_error(
        "To Object: the solid could not be ended on the face's surface");
  }

  // Keep the piece on the origin side of the first crossing: the one whose
  // nearest point along the extrusion is nearest the sketch plane. That is the
  // piece the profile sits in, for every ordinary (one-crossing) case.
  TopoDS_Shape kept;
  double kept_projection = std::numeric_limits<double>::infinity();
  for (TopExp_Explorer solid(splitter.Shape(), TopAbs_SOLID); solid.More();
       solid.Next()) {
    double nearest = std::numeric_limits<double>::infinity();
    for (TopExp_Explorer vertex(solid.Current(), TopAbs_VERTEX); vertex.More();
         vertex.Next()) {
      const gp_Pnt point = BRep_Tool::Pnt(TopoDS::Vertex(vertex.Current()));
      nearest = std::min(nearest, gp_Vec(origin, point).Dot(direction));
    }
    if (std::isfinite(nearest) && nearest < kept_projection) {
      kept_projection = nearest;
      kept = solid.Current();
    }
  }
  if (kept.IsNull()) {
    throw std::runtime_error(
        "To Object: the face's surface does not cross the extrusion, so there "
        "is nothing to end on. Move the profile so it runs into the face, or "
        "choose another To Object face");
  }
  return kept;
}

void resolve_extrude_side_extent(
    const DocumentState& document, ExtrudeFeatureParameters& params,
    ExtrudeFeatureParameters::SideParameters& side, double side_sign) {
  // From Object: the side starts at a picked face rather than at the sketch
  // plane. The face is re-resolved here on every rebuild, so the start follows
  // the face when the model changes instead of freezing a distance. A face
  // behind the plane gives a negative start, which the shape builder already
  // handles (it translates the prism along the extrusion).
  if (side.from_reference_id.has_value() &&
      !side.from_reference_id->empty()) {
    const gp_Pnt origin = extrude_plane_origin(params);
    const gp_Vec direction = extrude_normal_vector(params, side_sign);
    // Through the profile's own middle: on a face at a slant the level differs
    // for every point of it, and the middle is the middle of the material the
    // user drew (SolidCraft's `from_level`). A face square to the extrusion
    // gives the same level either way.
    const auto start = signed_distance_to_face_plane(
        document, side.from_reference_id.value(), origin, direction,
        profile_middle_in_world(params));
    if (!start.has_value()) {
      throw std::runtime_error(
          "From Object: the face is parallel to the extrude direction, so it "
          "cannot say where the solid starts");
    }
    side.start_offset = start.value();
  }

  if (side.extent_type == "distance") {
    return;
  }

  const CompiledBodies compiled = compile_bodies(document, /*include_meshes=*/false);
  const gp_Pnt origin = extrude_plane_origin(params);
  const gp_Vec direction = extrude_normal_vector(params, side_sign);
  std::optional<double> distance;

  if (side.extent_type == "to_object" && side.target_reference_id.has_value() &&
      side.target_reference_id->find(":face:") != std::string::npos) {
    distance =
        distance_to_face_plane(document, side.target_reference_id.value(),
                               origin, direction, side.start_offset);
    if (!distance.has_value() && side.extend_to_face) {
      // A face that is not planar cannot say where the end is with one number:
      // the surface crosses the profile at a different place at every point.
      // Run the side well past the body and mark it to be trimmed at the
      // surface when the solid is built (see trim_prism_at_face_surface).
      const std::string& face_id = side.target_reference_id.value();
      const std::string owner = face_id.substr(0, face_id.find(":face:"));
      const auto reach = distance_to_body_boundary(
          compiled, owner, origin, direction, side.start_offset,
          /*through_all=*/true);
      if (!reach.has_value()) {
        throw std::runtime_error(
            "To Object: the face's body is not ahead of the extrusion");
      }
      side.distance = reach.value();
      side.trim_face_id = face_id;
      return;
    }
    if (!distance.has_value() && !side.extend_to_face) {
      throw std::runtime_error(
          "To Object: the face is not planar, so its surface would have to be "
          "carried past its edges to end the solid. That face is a curved one "
          "(cylinder, cone, sphere or torus): set extend_to_face to end on its "
          "surface.");
    }
  } else if (side.extent_type == "through_all" ||
             side.extent_type == "to_object") {
    const std::optional<std::string> body_id =
        side.target_reference_id.has_value()
            ? side.target_reference_id
            : params.target_body_id;
    if (side.extent_type == "through_all" && !body_id.has_value()) {
      throw std::runtime_error("Through All extrude requires a target body");
    }
    distance = distance_to_body_boundary(compiled,
                                         body_id,
                                         origin,
                                         direction,
                                         side.start_offset,
                                         side.extent_type == "through_all");
  } else if (side.extent_type == "to_next") {
    distance = distance_to_body_boundary(compiled,
                                         std::nullopt,
                                         origin,
                                         direction,
                                         side.start_offset,
                                         false);
  }

  if (!distance.has_value()) {
    throw std::runtime_error("Unable to resolve extrude extent: " +
                             side.extent_type);
  }
  // To Object can stop a distance past the face it ends on, or short of it
  // (SolidCraft's `to_offset`). Only a finite end has that freedom: on a curved
  // face the solid is trimmed at the surface, where "past it" has no meaning.
  double resolved = distance.value();
  if (side.extent_type == "to_object" && std::abs(side.to_offset) > 1.0e-9) {
    resolved += side.to_offset;
  }
  side.distance = resolved;
}

void normalize_extrude_parameters(const DocumentState& document,
                                  ExtrudeFeatureParameters& params) {
  const double abs_depth = std::abs(params.depth);
  const bool default_side =
      params.side1.extent_type == "distance" &&
      params.side1.distance == 10.0 &&
      params.side1.start_offset == 0.0 &&
      params.side1.taper_angle_degrees == 0.0 &&
      !params.side1.target_reference_id.has_value();
  if (default_side) {
    params.side1.distance = abs_depth > 0.0 ? abs_depth : 10.0;
  }
  // `mode` is NOT derived from `operation` here.
  //
  // This function had its own copy of that rule - including "a join without a
  // target becomes new_body" - and it ran after every
  // `normalize_extrude_operation_mode` call, overriding it. That is why a
  // single-profile Join still became a separate body after the first fix: the
  // duplicated rule silently downgraded it again. The rule now lives in exactly
  // one place (`normalize_extrude_operation_mode`, document layer), where it can
  // tell the multi-profile split from a real join.
  if (params.operation.empty()) {
    params.operation = params.mode.empty() ? "new_body" : params.mode;
  }

  if (params.extent_mode != "one_side" && params.extent_mode != "symmetric" &&
      params.extent_mode != "two_sides") {
    params.extent_mode = "one_side";
  }
  if (params.extent_mode == "symmetric" && !params.side2.has_value()) {
    params.side2 = params.side1;
  }
  if (params.extent_mode == "two_sides" && !params.side2.has_value()) {
    params.side2 = params.side1;
  }

  resolve_extrude_side_extent(document, params, params.side1, params.depth < 0 ? -1.0 : 1.0);
  if (params.side2.has_value()) {
    resolve_extrude_side_extent(document, params, params.side2.value(), params.depth < 0 ? 1.0 : -1.0);
  }

  if (params.extent_mode == "symmetric") {
    params.depth = (params.depth < 0.0 ? -1.0 : 1.0) * params.side1.distance;
  } else {
    params.depth = (params.depth < 0.0 ? -1.0 : 1.0) * params.side1.distance;
  }
}

bool shapes_intersect_with_volume(const TopoDS_Shape& a,
                                  const TopoDS_Shape& b) {
  if (a.IsNull() || b.IsNull()) {
    return false;
  }
  try {
    BRepAlgoAPI_Common common(a, b);
    common.Build();
    if (!common.IsDone()) {
      return false;
    }
    const TopoDS_Shape result = common.Shape();
    if (result.IsNull()) {
      return false;
    }
    if (TopExp_Explorer(result, TopAbs_SOLID).More()) {
      return true;
    }
  } catch (const std::exception&) {
  }
  Bnd_Box box_a;
  BRepBndLib::Add(a, box_a);
  Bnd_Box box_b;
  BRepBndLib::Add(b, box_b);
  const double overlap_x =
      std::min(box_a.CornerMax().X(), box_b.CornerMax().X()) -
      std::max(box_a.CornerMin().X(), box_b.CornerMin().X());
  const double overlap_y =
      std::min(box_a.CornerMax().Y(), box_b.CornerMax().Y()) -
      std::max(box_a.CornerMin().Y(), box_b.CornerMin().Y());
  const double overlap_z =
      std::min(box_a.CornerMax().Z(), box_b.CornerMax().Z()) -
      std::max(box_a.CornerMin().Z(), box_b.CornerMin().Z());
  if (overlap_x <= 0.0 || overlap_y <= 0.0 || overlap_z <= 0.0) {
    return false;
  }
  return overlap_x * overlap_y * overlap_z > 1e-3;
}

bool shapes_touch_without_volume(const TopoDS_Shape& a,
                                 const TopoDS_Shape& b) {
  if (a.IsNull() || b.IsNull()) {
    return false;
  }
  try {
    BRepAlgoAPI_Common common(a, b);
    common.Build();
    if (!common.IsDone()) {
      return false;
    }
    const TopoDS_Shape result = common.Shape();
    if (result.IsNull()) {
      return false;
    }
    const bool has_solid = TopExp_Explorer(result, TopAbs_SOLID).More();
    const bool has_face = TopExp_Explorer(result, TopAbs_FACE).More();
    const bool has_edge = TopExp_Explorer(result, TopAbs_EDGE).More();
    const bool has_vertex = TopExp_Explorer(result, TopAbs_VERTEX).More();
    if (has_solid) {
      Bnd_Box box_a;
      BRepBndLib::Add(a, box_a);
      Bnd_Box box_b;
      BRepBndLib::Add(b, box_b);
      const double overlap_x =
          std::min(box_a.CornerMax().X(), box_b.CornerMax().X()) -
          std::max(box_a.CornerMin().X(), box_b.CornerMin().X());
      const double overlap_y =
          std::min(box_a.CornerMax().Y(), box_b.CornerMax().Y()) -
          std::max(box_a.CornerMin().Y(), box_b.CornerMin().Y());
      const double overlap_z =
          std::min(box_a.CornerMax().Z(), box_b.CornerMax().Z()) -
          std::max(box_a.CornerMin().Z(), box_b.CornerMin().Z());
      const double overlap_volume =
          overlap_x > 0.0 && overlap_y > 0.0 && overlap_z > 0.0
              ? overlap_x * overlap_y * overlap_z
              : 0.0;
      const bool genuine_overlap = overlap_volume > 1e-3;
      return !genuine_overlap;
    }
    if (has_face || has_edge || has_vertex) {
      return true;
    }
  } catch (const std::exception&) {
  }
  Bnd_Box box_a;
  BRepBndLib::Add(a, box_a);
  Bnd_Box box_b;
  BRepBndLib::Add(b, box_b);
  const double overlap_x =
      std::min(box_a.CornerMax().X(), box_b.CornerMax().X()) -
      std::max(box_a.CornerMin().X(), box_b.CornerMin().X());
  const double overlap_y =
      std::min(box_a.CornerMax().Y(), box_b.CornerMax().Y()) -
      std::max(box_a.CornerMin().Y(), box_b.CornerMin().Y());
  const double overlap_z =
      std::min(box_a.CornerMax().Z(), box_b.CornerMax().Z()) -
      std::max(box_a.CornerMin().Z(), box_b.CornerMin().Z());
  const double overlap_volume =
      overlap_x > 0.0 && overlap_y > 0.0 && overlap_z > 0.0
          ? overlap_x * overlap_y * overlap_z
          : 0.0;
  const double gap_x =
      std::max(box_a.CornerMin().X(), box_b.CornerMin().X()) -
      std::min(box_a.CornerMax().X(), box_b.CornerMax().X());
  const double gap_y =
      std::max(box_a.CornerMin().Y(), box_b.CornerMin().Y()) -
      std::min(box_a.CornerMax().Y(), box_b.CornerMax().Y());
  const double gap_z =
      std::max(box_a.CornerMin().Z(), box_b.CornerMin().Z()) -
      std::min(box_a.CornerMax().Z(), box_b.CornerMax().Z());
  const double gap = std::max(gap_x, std::max(gap_y, gap_z));
  constexpr double kTouchTolerance = 1e-4;
  return overlap_volume <= 1e-3 && gap <= kTouchTolerance;
}

std::optional<std::string> find_intersecting_body_for_extrude(
    const DocumentState& document, const ExtrudeFeatureParameters& parameters) {
  TopoDS_Shape candidate;
  try {
    candidate = build_extrude_shape(parameters);
  } catch (const std::exception&) {
    return std::nullopt;
  }
  if (candidate.IsNull()) {
    return std::nullopt;
  }

  const CompiledBodies compiled = compile_bodies(document, /*include_meshes=*/false);
  for (const auto& body : compiled.bodies) {
    if (body.shape.IsNull()) {
      continue;
    }
    if (shapes_intersect_with_volume(body.shape, candidate)) {
      return body.id;
    }
  }
  return std::nullopt;
}

// Whether the two shapes share VOLUME - not merely a face - decided by the
// boolean's own result. Deliberately without the bounding-box fallback
// shapes_intersect_with_volume has: that answers "their boxes meet", which is
// true for a prism standing beside a body inside its box, and `operation: auto`
// would then cut a body it only shares space with.
bool shapes_share_volume(const TopoDS_Shape& a, const TopoDS_Shape& b) {
  if (a.IsNull() || b.IsNull()) {
    return false;
  }
  try {
    BRepAlgoAPI_Common common(a, b);
    common.Build();
    if (!common.IsDone()) {
      return false;
    }
    for (TopExp_Explorer solid(common.Shape(), TopAbs_SOLID); solid.More();
         solid.Next()) {
      GProp_GProps properties;
      BRepGProp::VolumeProperties(solid.Current(), properties);
      if (std::abs(properties.Mass()) > 1.0e-9) {
        return true;
      }
    }
  } catch (const std::exception&) {
  }
  return false;
}

std::optional<std::string> find_body_entered_by_extrude(
    const DocumentState& document, const ExtrudeFeatureParameters& parameters) {
  TopoDS_Shape candidate;
  try {
    candidate = build_extrude_shape(parameters);
  } catch (const std::exception&) {
    return std::nullopt;
  }
  if (candidate.IsNull()) {
    return std::nullopt;
  }

  const CompiledBodies compiled =
      compile_bodies(document, /*include_meshes=*/false);
  for (const auto& body : compiled.bodies) {
    if (body.shape.IsNull()) {
      continue;
    }
    if (shapes_share_volume(body.shape, candidate)) {
      return body.id;
    }
  }
  return std::nullopt;
}

std::optional<std::string> find_touching_body_for_extrude(
    const DocumentState& document, const ExtrudeFeatureParameters& parameters) {
  TopoDS_Shape candidate;
  try {
    candidate = build_extrude_shape(parameters);
  } catch (const std::exception&) {
    return std::nullopt;
  }
  if (candidate.IsNull()) {
    return std::nullopt;
  }

  const CompiledBodies compiled = compile_bodies(document, /*include_meshes=*/false);
  for (const auto& body : compiled.bodies) {
    if (body.shape.IsNull()) {
      continue;
    }
    if (shapes_touch_without_volume(body.shape, candidate)) {
      return body.id;
    }
  }
  return std::nullopt;
}

}  // namespace polysmith::core
