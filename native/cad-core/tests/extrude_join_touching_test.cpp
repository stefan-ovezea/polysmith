// `touching`: what a Join makes of pieces that share no face.
//
// Reported gap against SolidCraft's `touching: separate|one_body`. A join whose
// tool never meets the body used to be welded in as a floating lump, so it was
// refused outright - any piece the tool added by touching along an edge or not
// at all was a second solid in the body, wanted or not. `one_body` is the other
// answer to the same fact: keep every piece in one body.
//
// The rule the test pins: the same disjoint prism is refused under `separate`
// (the body is untouched) and kept under `one_body` (the body holds both
// solids).

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>
#include <TopAbs_ShapeEnum.hxx>
#include <TopExp_Explorer.hxx>

#include "core/document/document.h"
#include "core/extrude/extrude_types.h"
#include "core/geometry/body_compiler.h"

namespace {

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

int solid_count(const DocumentState& document) {
  int total = 0;
  for (const auto& body : polysmith::core::compile_bodies(document).bodies) {
    for (TopExp_Explorer solid(body.shape, TopAbs_SOLID); solid.More();
         solid.Next()) {
      ++total;
    }
  }
  return total;
}

constexpr double kPi = 3.14159265358979323846;

// A 40 x 40 x 10 plate, then a 5 mm prism 100 mm away joined to it. The two
// never meet, so the join adds a piece and nothing merges.
DocumentState joined_beside_the_body(DocumentManager& manager,
                                     const std::string& touching) {
  manager.create_document();
  DocumentState document =
      manager.add_box_feature({.width = 40.0, .height = 40.0, .depth = 10.0});
  const auto plate = polysmith::core::compile_bodies(document);
  const std::string plate_id = plate.bodies[0].id;

  document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(100.0, 100.0, 5.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);

  ExtrudeFeatureParameters parameters{};
  parameters.depth = 10.0;
  parameters.side1.distance = 10.0;
  parameters.touching = touching;
  return manager.extrude_profiles(profiles, 10.0, "join", plate_id, parameters);
}

}  // namespace

int main() {
  std::cout << "join touching: separate or one body\n";

  const double plate_volume = 40.0 * 40.0 * 10.0;
  const double prism_volume = kPi * 25.0 * 10.0;

  {
    DocumentManager manager;
    const DocumentState document = joined_beside_the_body(manager, "separate");
    const double volume = body_volume(document);
    expect(std::abs(volume - plate_volume) < 1.0,
           "separate leaves the body untouched (" + std::to_string(volume) +
               " mm3, expected " + std::to_string(plate_volume) + ")");
    expect(solid_count(document) == 1,
           "and the body is still one solid (" +
               std::to_string(solid_count(document)) + ")");
  }

  {
    DocumentManager manager;
    const DocumentState document = joined_beside_the_body(manager, "one_body");
    const double volume = body_volume(document);
    expect(std::abs(volume - (plate_volume + prism_volume)) < 1.0,
           "one_body keeps the piece in the body (" + std::to_string(volume) +
               " mm3, expected " +
               std::to_string(plate_volume + prism_volume) + ")");
    expect(solid_count(document) == 2,
           "the one body holds both solids (" +
               std::to_string(solid_count(document)) + ")");
    expect(polysmith::core::compile_bodies(document).bodies.size() == 1,
           "and there is still one body, not two");
  }

  std::cout << (failures == 0 ? "\nPASS\n" : "\nFAILURES\n");
  return failures == 0 ? 0 : 1;
}
