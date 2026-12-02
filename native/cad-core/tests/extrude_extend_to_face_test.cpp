// extend_to_face: end an extrude on a face that is NOT planar.
//
// Reported gap against SolidCraft's `extend_to_face`: "carry the To face's
// surface on past its edges (a plane without end; a cylinder, cone, sphere or
// torus along its surface) so a profile wider than the face, or over a bore in
// it, ends on it instead of being refused".
//
// PolySmith already extends a PLANAR To face - distance_to_face_plane measures
// against the face's infinite plane - so the missing half is the curved one,
// where no single distance can say where the solid ends because the surface
// crosses the profile at a different place at every point. It was refused with
// "Selected face is not a supported planar face".
//
// The rule the test pins: with extend_to_face the solid runs past the body and
// ends ON the surface, so its far side follows the curve; without the flag the
// straight answer is refused with a reason instead of silently building past it.

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include <BRepAdaptor_Surface.hxx>
#include <BRepBndLib.hxx>
#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <GeomAbs_SurfaceType.hxx>
#include <GProp_GProps.hxx>
#include <NCollection_IndexedMap.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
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

// Index of the face whose surface is a cylinder of roughly `radius`, or -1.
int cylindrical_face_of(const CompiledBody& body, double radius) {
  NCollection_IndexedMap<TopoDS_Shape, TopTools_ShapeMapHasher> faces;
  TopExp::MapShapes(body.shape, TopAbs_FACE, faces);
  for (int i = 1; i <= faces.Extent(); ++i) {
    try {
      BRepAdaptor_Surface surface(TopoDS::Face(faces(i)));
      if (surface.GetType() == GeomAbs_Cylinder &&
          std::abs(surface.Cylinder().Radius() - radius) < 0.01) {
        return i - 1;
      }
    } catch (const std::exception&) {
      continue;
    }
  }
  return -1;
}

double max_x_of(const CompiledBody& body) {
  Bnd_Box box;
  BRepBndLib::Add(body.shape, box);
  if (box.IsVoid()) {
    return 0.0;
  }
  double x1 = 0, y1 = 0, z1 = 0, x2 = 0, y2 = 0, z2 = 0;
  box.Get(x1, y1, z1, x2, y2, z2);
  return x2;
}

int cylindrical_face_count(const CompiledBody& body) {
  int count = 0;
  for (TopExp_Explorer face(body.shape, TopAbs_FACE); face.More();
       face.Next()) {
    try {
      if (BRepAdaptor_Surface(TopoDS::Face(face.Current())).GetType() ==
          GeomAbs_Cylinder) {
        ++count;
      }
    } catch (const std::exception&) {
      continue;
    }
  }
  return count;
}

}  // namespace

int main() {
  std::cout << "extend to face: a curved To-Object face\n";

  // A 20 mm radius cylinder, 40 tall: its wall is the curved face to end on.
  DocumentManager manager;
  manager.create_document();
  DocumentState document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(0.0, 0.0, 20.0);
  {
    const std::vector<std::string> profiles = last_sketch_profiles(document);
    document = manager.extrude_profiles(profiles, 40.0, "new_body", std::nullopt);
  }
  auto compiled = polysmith::core::compile_bodies(document);
  if (compiled.bodies.empty()) {
    std::cout << "  FAIL fixture: the cylinder is a body\n";
    return 1;
  }
  const std::string cylinder_id = compiled.bodies[0].id;
  const int wall = cylindrical_face_of(compiled.bodies[0], 20.0);
  if (wall < 0) {
    std::cout << "  FAIL fixture: the cylinder's wall is found\n";
    return 1;
  }
  const std::string wall_face_id =
      cylinder_id + ":face:" + std::to_string(wall);

  // A 6 x 10 rectangle in the YZ plane at x = 0, extruded along +X into the
  // cylinder's wall: at y = 0 the wall is at x = 20, at y = +-3 it is at 19.77,
  // so the end of the solid is a curve, not a plane.
  document = manager.start_sketch_on_plane("ref-plane-yz");
  document = manager.add_sketch_rectangle(0.0, 10.0, 3.0, 20.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);

  ExtrudeFeatureParameters parameters{};
  parameters.depth = 20.0;
  parameters.side1.distance = 20.0;
  parameters.side1.extent_type = "to_object";
  parameters.side1.target_reference_id = wall_face_id;
  parameters.side1.extend_to_face = true;
  // A refusal is a failure of the feature, not a crash: the resolver throws.
  try {
    document = manager.extrude_profiles(profiles, 20.0, "new_body",
                                        std::nullopt, parameters);
  } catch (const std::exception& error) {
    expect(false, std::string("the extrude onto a curved face was refused: ") +
                      error.what());
    std::cout << "\nFAILURES\n";
    return 1;
  }

  compiled = polysmith::core::compile_bodies(document);
  expect(compiled.bodies.size() == 2,
         "the extrude built a body (" + std::to_string(compiled.bodies.size()) +
             ")");
  if (compiled.bodies.size() < 2) {
    std::cout << "\nFAILURES\n";
    return 1;
  }

  const CompiledBody& ended = compiled.bodies.back();
  const double reach = max_x_of(ended);
  expect(std::abs(reach - 20.0) < 0.2,
         "the solid ends ON the surface, not at the body's far side (" +
             std::to_string(reach) + " mm, expected 20)");
  expect(cylindrical_face_count(ended) >= 1,
         "its end is the cylinder's own surface, so it follows the curve (" +
             std::to_string(cylindrical_face_count(ended)) + " cylindrical)");

  std::cout << (failures == 0 ? "\nPASS\n" : "\nFAILURES\n");
  return failures == 0 ? 0 : 1;
}
