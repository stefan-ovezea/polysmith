// To Object with `to_offset`: stop a distance past the face, or short of it.
//
// Reported gap against SolidCraft's `to_offset` / `to_offset2` ("past it;
// negative stops short"). PolySmith's To Object ended exactly on the face's
// plane, so a boss that should run 5 mm into the body above it, or a pocket that
// should stop 2 mm short, had to be expressed as a hand-measured distance that no
// longer followed the face.
//
// The rule the test pins: the extruded solid's end moves by the offset, in the
// direction it grows, and the face still says where "zero" is.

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

#include "app/command_context.h"
#include "core/document/document.h"
#include "core/extrude/extrude_types.h"
#include "core/geometry/body_compiler.h"

namespace {

using polysmith::core::CompiledBody;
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

double z_max_of(const CompiledBody& body) {
  Bnd_Box box;
  BRepBndLib::Add(body.shape, box);
  if (box.IsVoid()) {
    return 0.0;
  }
  double x1 = 0, y1 = 0, z1 = 0, x2 = 0, y2 = 0, z2 = 0;
  box.Get(x1, y1, z1, x2, y2, z2);
  return z2;
}

double z_min_of(const CompiledBody& body) {
  Bnd_Box box;
  BRepBndLib::Add(body.shape, box);
  if (box.IsVoid()) {
    return 0.0;
  }
  double x1 = 0, y1 = 0, z1 = 0, x2 = 0, y2 = 0, z2 = 0;
  box.Get(x1, y1, z1, x2, y2, z2);
  return z1;
}

// A circle on the sketch plane at z = 0, extruded To Object at the 10 mm plate's
// top face with `offset` past it.
double end_z_for_offset(double offset, bool& built) {
  DocumentManager manager;
  manager.create_document();
  DocumentState document =
      manager.add_box_feature({.width = 40.0, .height = 40.0, .depth = 10.0});
  const auto plate = polysmith::core::compile_bodies(document);
  const std::string plate_id = plate.bodies[0].id;
  const int top = upward_face_at(plate.bodies[0], 10.0);
  if (top < 0) {
    built = false;
    return 0.0;
  }

  document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(20.0, 20.0, 5.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);

  ExtrudeFeatureParameters parameters{};
  parameters.depth = 20.0;
  parameters.side1.distance = 20.0;
  parameters.side1.extent_type = "to_object";
  parameters.side1.target_reference_id =
      plate_id + ":face:" + std::to_string(top);
  parameters.side1.to_offset = offset;
  document = manager.extrude_profiles(profiles, 20.0, "new_body", std::nullopt,
                                      parameters);

  const auto compiled = polysmith::core::compile_bodies(document);
  built = compiled.bodies.size() == 2;
  return built ? z_max_of(compiled.bodies.back()) : 0.0;
}

// From Object with `extend_to_face` through the same patch path the panel uses:
// this is a reachability check, not a geometry one (the geometry is pinned by
// cad_core_extrude_extend_to_face_test).
void expect_patch_path_keeps_the_new_side_fields() {
  std::cout << "patch path keeps the newer side fields\n";
  // Exactly the patch path the panel's advanced block takes.
  polysmith::protocol::json payload = {
      {"side1",
       {
           {"extent_type", "to_object"},
           {"target_reference_id", "b:face:3"},
           {"from_reference_id", "b:face:1"},
           {"extend_to_face", true},
           {"to_offset", 2.5},
       }},
  };
  const auto read = polysmith::read_extrude_side(
      payload, "side1",
      polysmith::core::ExtrudeFeatureParameters::SideParameters{});
  expect(read.from_reference_id.has_value() &&
             read.from_reference_id.value() == "b:face:1",
         "from_reference_id survives the patch path");
  expect(read.extend_to_face, "extend_to_face survives the patch path");
  expect(std::abs(read.to_offset - 2.5) < 1e-9,
         "to_offset survives the patch path");
}

}  // namespace

int main() {
  std::cout << "to object with an offset\n";

  bool built = false;
  const double exact = end_z_for_offset(0.0, built);
  if (!expect(built, "fixture: To Object builds")) {
    std::cout << "\nFAILURES\n";
    return 1;
  }
  expect(std::abs(exact - 10.0) < 0.05,
         "with no offset the solid ends on the face (z " +
             std::to_string(exact) + ")");

  const double past = end_z_for_offset(5.0, built);
  expect(std::abs(past - 15.0) < 0.05,
         "a positive offset runs past the face (z " + std::to_string(past) +
             ", expected 15)");

  const double short_of = end_z_for_offset(-4.0, built);
  expect(std::abs(short_of - 6.0) < 0.05,
         "a negative offset stops short of it (z " +
             std::to_string(short_of) + ", expected 6)");

  expect_patch_path_keeps_the_new_side_fields();

  std::cout << (failures == 0 ? "\nPASS\n" : "\nFAILURES\n");
  return failures == 0 ? 0 : 1;
}
