// From Object: an extrude side can START at a picked face instead of at the
// sketch plane.
//
// Reported gap against SolidCraft: PolySmith's `to_object` says where a side
// ENDS, and `start_offset` can push the start along the normal, but there was no
// way to name the face the solid begins at - so the start was a frozen distance
// that no longer followed the face it was measured from.
//
// The rule the test pins: with `from_reference_id` set on a side, the side
// starts on that face's plane and runs its distance from there, and the face is
// re-resolved on the rebuild rather than stored as a number.

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include <BRepAdaptor_Surface.hxx>
#include <BRepBndLib.hxx>
#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <NCollection_IndexedMap.hxx>
#include <TopExp.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopTools_ShapeMapHasher.hxx>
#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>

#include "core/document/document.h"
#include "core/extrude/extrude_types.h"
#include "core/geometry/body_compiler.h"

namespace {

using polysmith::core::CompiledBody;
using polysmith::core::DocumentManager;
using polysmith::core::DocumentState;
using polysmith::core::ExtrudeFeatureParameters;
using polysmith::core::FeatureEntry;

int failures = 0;

void expect(bool condition, const std::string& message) {
  std::cout << (condition ? "  ok   " : "  FAIL ") << message << "\n";
  if (!condition) {
    ++failures;
  }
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

// Index of the body's upward-facing face at height `target_z`.
int upward_face_at(const CompiledBody& body, double target_z) {
  NCollection_IndexedMap<TopoDS_Shape, TopTools_ShapeMapHasher> faces;
  TopExp::MapShapes(body.shape, TopAbs_FACE, faces);
  for (int i = 1; i <= faces.Extent(); ++i) {
    const auto face = TopoDS::Face(faces(i));
    try {
      BRepAdaptor_Surface surface(face);
      const double u = 0.5 * (surface.FirstUParameter() + surface.LastUParameter());
      const double v = 0.5 * (surface.FirstVParameter() + surface.LastVParameter());
      gp_Pnt centre;
      gp_Vec du, dv;
      surface.D1(u, v, centre, du, dv);
      gp_Vec normal = du.Crossed(dv);
      if (normal.Magnitude() < 1e-12) {
        continue;
      }
      normal.Normalize();
      if (face.Orientation() == TopAbs_REVERSED) {
        normal.Reverse();
      }
      if (normal.Z() > 0.99 && std::abs(centre.Z() - target_z) < 0.01) {
        return i - 1;
      }
    } catch (const std::exception&) {
      continue;
    }
  }
  return -1;
}

bool body_z_range(const CompiledBody& body, double& z_min, double& z_max) {
  if (body.shape.IsNull()) {
    return false;
  }
  Bnd_Box box;
  BRepBndLib::Add(body.shape, box);
  if (box.IsVoid()) {
    return false;
  }
  double x1 = 0, y1 = 0, z1 = 0, x2 = 0, y2 = 0, z2 = 0;
  box.Get(x1, y1, z1, x2, y2, z2);
  z_min = z1;
  z_max = z2;
  return true;
}

double volume_of(const CompiledBody& body) {
  if (body.shape.IsNull()) {
    return 0.0;
  }
  GProp_GProps properties;
  BRepGProp::VolumeProperties(body.shape, properties);
  return std::abs(properties.Mass());
}

constexpr double kPi = 3.14159265358979323846;

}  // namespace

int main() {
  std::cout << "from object: a side that starts at a face\n";

  DocumentManager manager;
  manager.create_document();
  DocumentState document =
      manager.add_box_feature({.width = 40.0, .height = 40.0, .depth = 10.0});
  const auto plate = polysmith::core::compile_bodies(document);
  if (plate.bodies.empty()) {
    std::cout << "  FAIL fixture: the plate is a body\n";
    return 1;
  }
  const std::string plate_id = plate.bodies[0].id;
  const int top = upward_face_at(plate.bodies[0], 10.0);
  if (top < 0) {
    std::cout << "  FAIL fixture: the plate's top face is found\n";
    return 1;
  }
  const std::string top_face_id = plate_id + ":face:" + std::to_string(top);

  // A circle on the sketch plane (z = 0), started at the plate's TOP face and
  // running 5 mm: the boss stands on the plate, z = 10 .. 15.
  document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(20.0, 20.0, 5.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);

  ExtrudeFeatureParameters parameters{};
  parameters.depth = 5.0;
  parameters.side1.distance = 5.0;
  parameters.side1.from_reference_id = top_face_id;
  document = manager.extrude_profiles(profiles, 5.0, "new_body", std::nullopt,
                                     parameters);

  const auto compiled = polysmith::core::compile_bodies(document);
  expect(compiled.bodies.size() == 2,
         "the extrude is its own body (" +
             std::to_string(compiled.bodies.size()) + " bodies)");
  if (compiled.bodies.size() < 2) {
    std::cout << "\nFAILURES\n";
    return 1;
  }

  const CompiledBody& boss = compiled.bodies.back();
  double z_min = 0.0;
  double z_max = 0.0;
  expect(body_z_range(boss, z_min, z_max), "the boss has bounds");
  expect(std::abs(z_min - 10.0) < 0.05,
         "the solid STARTS on the face it names (z_min " +
             std::to_string(z_min) + ", expected 10)");
  expect(std::abs(z_max - 15.0) < 0.05,
         "it runs its distance from there (z_max " +
             std::to_string(z_max) + ", expected 15)");

  const double expected = kPi * 25.0 * 5.0;
  expect(std::abs(volume_of(boss) - expected) < 1.0,
         "the boss volume is unchanged by where it starts (" +
             std::to_string(volume_of(boss)) + " vs " +
             std::to_string(expected) + ")");

  std::cout << (failures == 0 ? "\nPASS\n" : "\nFAILURES\n");
  return failures == 0 ? 0 : 1;
}
