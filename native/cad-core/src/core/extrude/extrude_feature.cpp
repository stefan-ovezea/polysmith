#include "core/extrude/extrude_feature.h"

#include <cmath>
#include <sstream>
#include <stdexcept>

#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>
#include <TopoDS_Shape.hxx>

#include "core/geometry/feature_shape.h"

namespace polysmith::core {
namespace {

void validate_parameters(const ExtrudeFeatureParameters& parameters) {
  // Depth may be positive (extrude in +normal direction) or negative
  // (extrude in -normal direction). Zero depth is rejected because it
  // would build a degenerate face-only shape with no volume to boolean
  // against.
  if (parameters.depth == 0.0) {
    throw std::runtime_error("Extrude depth must be non-zero");
  }
  const auto validate_side = [](const ExtrudeFeatureParameters::SideParameters& side,
                                const std::string& label) {
    // Zero distance would build a degenerate face-only shape with no
    // volume to boolean against. Negative distances are allowed —
    // resolved_side_distance() treats them as a signal to fall back
    // to std::abs(depth) so the user can flip extrusion direction
    // by entering a negative depth value.
    if (side.distance == 0.0) {
      throw std::runtime_error(label + " distance must be greater than zero");
    }
    // A start offset may be NEGATIVE: From Object resolves one from a face at a
    // slant to the extrusion, and that face can sit behind the sketch plane at
    // the profile's middle. The shape builder translates the prism by the
    // offset, so a negative one starts the solid on the far side.
    if (std::abs(side.taper_angle_degrees) >= 89.0) {
      throw std::runtime_error(label + " taper angle must be less than 89 degrees");
    }
  };
  validate_side(parameters.side1, "Extrude side 1");
  if (parameters.extent_mode == "two_sides" ||
      parameters.extent_mode == "symmetric") {
    if (parameters.side2.has_value()) {
      validate_side(parameters.side2.value(), "Extrude side 2");
    }
  }
  if (parameters.thin.enabled) {
    if (parameters.thin.thickness <= 0.0) {
      throw std::runtime_error("Thin extrude thickness must be greater than zero");
    }
    if (parameters.thin.placement != "center" &&
        parameters.thin.placement != "inside" &&
        parameters.thin.placement != "outside" &&
        parameters.thin.placement != "two_sides") {
      throw std::runtime_error("Unsupported thin extrude placement: " +
                               parameters.thin.placement);
    }
    if (parameters.thin.placement == "two_sides" &&
        parameters.thin.thickness2 < 0.0) {
      throw std::runtime_error(
          "Thin extrude: the second side's thickness cannot be negative");
    }
  }
  if (parameters.extent_mode != "one_side" &&
      parameters.extent_mode != "symmetric" &&
      parameters.extent_mode != "two_sides") {
    throw std::runtime_error("Unsupported extrude extent mode: " +
                             parameters.extent_mode);
  }

  if (parameters.profile_kind == "open_chain") {
    if (!parameters.thin.enabled || parameters.profile_points.size() < 2) {
      throw std::runtime_error("Open-chain extrude requires thin mode and at least two points");
    }
    return;
  }

  if (parameters.profile_kind == "rectangle") {
    if (parameters.width <= 0.0 || parameters.height <= 0.0) {
      throw std::runtime_error("Rectangle extrude dimensions must be greater than zero");
    }
    return;
  }

  if (parameters.profile_kind == "circle") {
    if (parameters.radius <= 0.0) {
      throw std::runtime_error("Circle extrude radius must be greater than zero");
    }
    return;
  }

  if (parameters.profile_kind == "polygon") {
    if (parameters.profile_points.size() < 3) {
      throw std::runtime_error("Polygon extrude requires at least three profile points");
    }
    return;
  }

  if (parameters.profile_kind == "ellipse") {
    // The exact wire path consumes boundary_edges; the ellipse edge
    // carries the analytic geometry.
    if (parameters.boundary_edges.empty()) {
      throw std::runtime_error("Ellipse extrude requires exact boundary edges");
    }
    return;
  }

  throw std::runtime_error("Unsupported extrude profile kind: " + parameters.profile_kind);
}

// Does this feature have anything to extrude yet?
//
// An extrude whose profile selection was emptied on purpose (the panel's "0
// selected" state, or every surface deselected) has no shape BY DESIGN — the
// body compiler skips it. Re-validation must not treat that as a kernel failure,
// which is what produced "OCCT failed to create an extruded shape" while the
// user was only dragging the depth slider on an emptied feature.
bool has_extrude_profile(const ExtrudeFeatureParameters& parameters) {
  return !parameters.profile_ids.empty() ||
         parameters.profile_kind == "open_chain";
}

void validate_occt_shape(const ExtrudeFeatureParameters& parameters) {
  if (!has_extrude_profile(parameters)) {
    return;
  }
  const TopoDS_Shape shape = build_extrude_shape(parameters);
  if (shape.IsNull()) {
    throw std::runtime_error(
        "Extrude produced no solid. The profile may be degenerate or "
        "self-intersecting; try a simpler outline or a different depth");
  }
}

std::string make_parameters_summary(const ExtrudeFeatureParameters& parameters) {
  std::ostringstream stream;
  stream << parameters.profile_id << " · " << parameters.depth << " mm";
  return stream.str();
}

std::string make_default_name(const ExtrudeFeatureParameters& parameters) {
  return parameters.mode == "new_body" ? "Body" : "Extrude";
}

}  // namespace

FeatureEntry create_extrude_feature(int feature_index,
                                    const ExtrudeFeatureParameters& parameters) {
  validate_parameters(parameters);
  validate_occt_shape(parameters);

  return FeatureEntry{
      .id = "feature-" + std::to_string(feature_index),
      .kind = "extrude",
      .name = make_default_name(parameters),
      .status = "healthy",
      .parameters_summary = make_parameters_summary(parameters),
      .box_parameters = std::nullopt,
      .cylinder_parameters = std::nullopt,
      .extrude_parameters = parameters,
      .sketch_parameters = std::nullopt,
  };
}

void update_extrude_depth(FeatureEntry& feature, double depth) {
  if (feature.kind != "extrude") {
    throw std::runtime_error(
        "Only extrude features can be updated with extrude depth");
  }

  if (!feature.extrude_parameters.has_value()) {
    throw std::runtime_error("Extrude feature is missing parameters");
  }

  ExtrudeFeatureParameters next = feature.extrude_parameters.value();
  next.depth = depth;

  // An apparently emptied extrude has nothing to validate — see
  // has_extrude_profile. Running either validator on it is the bug: the depth
  // slider of a feature whose profiles were all deselected used to fail with
  // "Polygon extrude requires at least three profile points" or "OCCT failed to
  // create an extruded shape", neither of which is about the depth.
  if (has_extrude_profile(next)) {
    validate_parameters(next);
    validate_occt_shape(next);
  }

  feature.parameters_summary = make_parameters_summary(next);
  feature.extrude_parameters = next;
}

}  // namespace polysmith::core
