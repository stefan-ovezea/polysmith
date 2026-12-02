// Thin wall `two_sides`: a wall of a different width each way from the path.
//
// Reported gap against SolidCraft's thin extrude, whose `side: two_sides` takes
// `thickness` inside the loop and `thickness2` outside. PolySmith could only put
// one width on one side of the path (center / inside / outside).
//
// The geometry is asserted by comparison rather than by formula: the profile
// offset is radial from the loop's centroid, so the exact area of an offset
// rectangle is not the textbook one. Three facts pin the behaviour:
//   - two_sides with no outside width IS `inside` (an exact identity),
//   - two_sides with an outside width is wider than every one-sided placement,
//   - and it grows when either width grows.

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>

#include "core/document/document.h"
#include "core/extrude/extrude_types.h"
#include "core/geometry/body_compiler.h"

namespace {

using polysmith::core::DocumentManager;
using polysmith::core::DocumentState;
using polysmith::core::ExtrudeFeatureParameters;

int failures = 0;

bool expect(bool condition, const std::string& message) {
  std::cout << (condition ? "  ok   " : "  FAIL ") << message << "\n";
  if (!condition) {
    ++failures;
  }
  return condition;
}

std::vector<std::string> last_sketch_profiles(const DocumentState& document) {
  std::vector<std::string> ids;
  for (const auto& feature : document.feature_history) {
    if (!feature.sketch_parameters.has_value()) {
      continue;
    }
    ids.clear();
    for (const auto& profile : feature.sketch_parameters->profiles) {
      ids.push_back(profile.id);
    }
  }
  return ids;
}

double body_volume(const DocumentState& document) {
  double total = 0.0;
  for (const auto& body : polysmith::core::compile_bodies(document).bodies) {
    if (body.shape.IsNull()) {
      continue;
    }
    GProp_GProps properties;
    BRepGProp::VolumeProperties(body.shape, properties);
    total += std::abs(properties.Mass());
  }
  return total;
}

// A thin wall around a circle of radius 15, extruded 10 mm up. A circle is used
// on purpose: a thin wall offsets the profile radially from its centroid, which
// is exact for a circle (and the reason the volumes below can be compared with
// pi r^2 h). A sketch POLYGON currently ignores thin mode altogether - the wire
// path builds the profile without the offset - which is a separate defect, so it
// is not what this test is about.
double thin_wall_volume(const std::string& placement, double thickness,
                        double thickness2 = 0.0) {
  DocumentManager manager;
  manager.create_document();
  DocumentState document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(0.0, 0.0, 15.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);

  ExtrudeFeatureParameters parameters{};
  parameters.depth = 10.0;
  parameters.side1.distance = 10.0;
  parameters.thin.enabled = true;
  parameters.thin.placement = placement;
  parameters.thin.thickness = thickness;
  parameters.thin.thickness2 = thickness2;
  document =
      manager.extrude_profiles(profiles, 10.0, "new_body", std::nullopt,
                               parameters);
  return body_volume(document);
}

}  // namespace

int main() {
  std::cout << "thin wall: two sides\n";

  const double inside = thin_wall_volume("inside", 2.0);
  const double outside = thin_wall_volume("outside", 2.0);
  const double centre = thin_wall_volume("center", 2.0);
  const double two_sides = thin_wall_volume("two_sides", 2.0, 3.0);
  const double two_sides_none_outside = thin_wall_volume("two_sides", 2.0, 0.0);

  expect(inside > 0.0 && outside > 0.0 && centre > 0.0,
         "fixture: the one-sided walls build (" + std::to_string(inside) +
             " / " + std::to_string(outside) + " / " + std::to_string(centre) +
             ")");

  expect(std::abs(two_sides_none_outside - inside) < 0.01,
         "two_sides with no outside width is the inside wall (" +
             std::to_string(two_sides_none_outside) + " vs " +
             std::to_string(inside) + ")");

  expect(two_sides > outside && two_sides > inside && two_sides > centre,
         "two_sides 2 inside / 3 outside is wider than any one-sided wall (" +
             std::to_string(two_sides) + ")");

  // Growing either width grows the wall, and each does so on its own side.
  const double wider_inside = thin_wall_volume("two_sides", 3.0, 3.0);
  const double wider_outside = thin_wall_volume("two_sides", 2.0, 4.0);
  expect(wider_inside > two_sides,
         "a thicker inside width adds material (" + std::to_string(wider_inside) +
             ")");
  expect(wider_outside > two_sides,
         "a thicker outside width adds material (" +
             std::to_string(wider_outside) + ")");

  std::cout << (failures == 0 ? "\nPASS\n" : "\nFAILURES\n");
  return failures == 0 ? 0 : 1;
}
