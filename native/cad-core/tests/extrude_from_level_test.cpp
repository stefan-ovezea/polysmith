// From Object on a face at a slant: the level the solid starts at.
//
// SolidCraft has `from_level` for this: "From Object on a face at a slant to the
// extrusion starts on a plane parallel to the sketch, at the level where the face
// meets the middle of the profiles".
//
// PolySmith already started From Object on a level plane - it measures to the
// face's plane, not to the face - but it took the level at the FACE FRAME's
// origin, an arbitrary point on the face. A plane at a slant is met at a
// different level by every point of the profile, so the solid started at a level
// that did not depend on where the profile was drawn.
//
// The property that fixes it, and that this test pins: on a slanted face, moving
// the profile moves the level the solid starts at. A face square to the extrusion
// gives the same level either way, which is why the face origin served in the
// first place - cad_core_extrude_from_object_test pins that side.

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include <BRepAdaptor_Surface.hxx>
#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <NCollection_IndexedMap.hxx>
#include <TopExp.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopTools_ShapeMapHasher.hxx>
#include <gp_Dir.hxx>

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

// A side face at 45 degrees to the extrusion: the plate below is a 40 x 40
// rectangle 10 mm tall, tapered 45 degrees, so each side face is neither square
// to the extrusion nor parallel to it.
int slanted_face_of(const DocumentState& document, const std::string& body_id) {
  for (const auto& body : polysmith::core::compile_bodies(document).bodies) {
    if (body.id != body_id || body.shape.IsNull()) {
      continue;
    }
    NCollection_IndexedMap<TopoDS_Shape, TopTools_ShapeMapHasher> faces;
    TopExp::MapShapes(body.shape, TopAbs_FACE, faces);
    for (int i = 1; i <= faces.Extent(); ++i) {
      const auto face = TopoDS::Face(faces(i));
      try {
        BRepAdaptor_Surface surface(face);
        if (surface.GetType() != GeomAbs_Plane) {
          continue;
        }
        const gp_Dir normal = surface.Plane().Axis().Direction();
        const double vertical = std::abs(normal.Z());
        if (vertical > 0.3 && vertical < 0.9) {
          return i - 1;
        }
      } catch (const std::exception&) {
        continue;
      }
    }
  }
  return -1;
}

DocumentState slanted_plate(DocumentManager& manager) {
  manager.create_document();
  DocumentState document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_rectangle(0.0, 0.0, 40.0, 40.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);
  ExtrudeFeatureParameters parameters{};
  parameters.depth = 10.0;
  parameters.side1.distance = 10.0;
  parameters.side1.taper_angle_degrees = 45.0;
  return manager.extrude_profiles(profiles, 10.0, "new_body", std::nullopt,
                                  parameters);
}

// A 3 mm circle at (at, at), started at the plate's slanted face. Returns the z
// the new solid starts at, or NAN when it could not be built.
double boss_start_level(double at) {
  DocumentManager manager;
  DocumentState document = slanted_plate(manager);
  const auto plate = polysmith::core::compile_bodies(document);
  if (plate.bodies.empty()) {
    return NAN;
  }
  const std::string plate_id = plate.bodies[0].id;
  const int face = slanted_face_of(document, plate_id);
  if (face < 0) {
    return NAN;
  }

  document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(at, at, 3.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);
  ExtrudeFeatureParameters parameters{};
  parameters.depth = 15.0;
  parameters.side1.distance = 15.0;
  parameters.side1.from_reference_id =
      plate_id + ":face:" + std::to_string(face);
  try {
    document = manager.extrude_profiles(profiles, 15.0, "new_body",
                                        std::nullopt, parameters);
  } catch (const std::exception& error) {
    std::cerr << "  extrude refused: " << error.what() << "\n";
    return NAN;
  }

  const auto compiled = polysmith::core::compile_bodies(document);
  if (compiled.bodies.size() < 2 || compiled.bodies.back().shape.IsNull()) {
    return NAN;
  }
  Bnd_Box box;
  BRepBndLib::Add(compiled.bodies.back().shape, box);
  if (box.IsVoid()) {
    return NAN;
  }
  double x1 = 0, y1 = 0, z1 = 0, x2 = 0, y2 = 0, z2 = 0;
  box.Get(x1, y1, z1, x2, y2, z2);
  return z1;
}

}  // namespace

int main() {
  std::cout << "from object on a slanted face\n";

  const double low = boss_start_level(10.0);
  const double high = boss_start_level(30.0);
  if (!expect(!std::isnan(low) && !std::isnan(high),
              "fixture: solids start at the slanted face")) {
    std::cout << "\nFAILURES\n";
    return 1;
  }

  expect(std::abs(low - high) > 0.5,
         "moving the profile moves the level it starts at (" +
             std::to_string(low) + " vs " + std::to_string(high) + ")");

  // For this fixture the 45 degree side face lies on the plane x = z, so the
  // extrusion line through the profile's middle meets it at a level equal to that
  // middle's x. The two profiles are 20 mm apart, so the levels are 20 mm apart -
  // which is also the check that each level is the one through ITS middle, not
  // one fixed number for the face.
  expect(std::abs(std::abs(low - high) - 20.0) < 1.0,
         "the levels differ by the step between the profiles (" +
             std::to_string(std::abs(low - high)) + ", expected 20)");
  expect(std::abs(low - 10.0) < 1.0 && std::abs(high - 30.0) < 1.0,
         "each level is the one through its own middle (" +
             std::to_string(low) + " ~ 10, " + std::to_string(high) + " ~ 30)");

  std::cout << (failures == 0 ? "\nPASS\n" : "\nFAILURES\n");
  return failures == 0 ? 0 : 1;
}
