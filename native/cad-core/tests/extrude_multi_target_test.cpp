// One boolean, several target bodies.
//
// Reported gap against SolidCraft: its booleans take `targets: [body...]`, so one
// cut goes through an assembly's parts. PolySmith's extrude named a single
// `target_body_id`, so a cut through two parts took two features and the second
// one retargeted to whatever body happened to be most recent.
//
// The rule the test pins: `target_body_ids` applies the boolean to each body
// named, and the ones it does not reach are left exactly as they were.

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
using polysmith::core::FeatureEntry;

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

double volume_of(const DocumentState& document) {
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

constexpr double kPi = 3.14159265358979323846;

}  // namespace

int main() {
  std::cout << "several target bodies\n";

  DocumentManager manager;
  manager.create_document();
  DocumentState document =
      manager.add_box_feature({.width = 20.0, .height = 20.0, .depth = 10.0});
  // A second, separate plate 60 mm away: a body of its own.
  document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_rectangle(60.0, 0.0, 80.0, 20.0);
  {
    const std::vector<std::string> far_profiles = last_sketch_profiles(document);
    document = manager.extrude_profiles(far_profiles, 10.0, "new_body",
                                        std::nullopt);
  }

  auto compiled = polysmith::core::compile_bodies(document);
  if (!expect(compiled.bodies.size() == 2,
              "fixture: two bodies (" + std::to_string(compiled.bodies.size()) +
                  ")")) {
    std::cout << "\nFAILURES\n";
    return 1;
  }
  const std::string first = compiled.bodies[0].id;
  const std::string second = compiled.bodies[1].id;
  const double before = volume_of(document);

  // A 3 mm circle over the FIRST plate only. The cut names BOTH bodies: the
  // second one is nowhere near the tool, so it must keep every bit of material.
  document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(10.0, 10.0, 3.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);

  ExtrudeFeatureParameters parameters{};
  parameters.depth = 20.0;
  parameters.side1.distance = 20.0;
  parameters.target_body_ids = {first, second};
  document = manager.extrude_profiles(profiles, 20.0, "cut", std::nullopt,
                                     parameters);

  compiled = polysmith::core::compile_bodies(document);
  expect(compiled.bodies.size() == 2,
         "both bodies survive the cut (" +
             std::to_string(compiled.bodies.size()) + ")");

  const double after = volume_of(document);
  const double expected_hole = kPi * 9.0 * 10.0;
  const double removed = before - after;
  expect(std::abs(removed - expected_hole) < 1.0,
         "the cut removed one hole, not two (expected " +
             std::to_string(expected_hole) + " mm3, removed " +
             std::to_string(removed) + ")");

  // The far body is untouched: 20 x 20 x 10.
  double far_volume = 0.0;
  for (const auto& body : compiled.bodies) {
    if (body.id == second && !body.shape.IsNull()) {
      GProp_GProps properties;
      BRepGProp::VolumeProperties(body.shape, properties);
      far_volume = std::abs(properties.Mass());
    }
  }
  expect(std::abs(far_volume - 4000.0) < 1.0,
         "the body the tool misses keeps all its material (" +
             std::to_string(far_volume) + " mm3, expected 4000)");

  std::cout << (failures == 0 ? "\nPASS\n" : "\nFAILURES\n");
  return failures == 0 ? 0 : 1;
}
