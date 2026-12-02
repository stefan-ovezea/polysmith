// One cut, every body.
//
// Reported gap against SolidCraft, whose booleans take `targets` and treat an
// empty list as "every body in the component" - so one cut goes through an
// assembly's parts. PolySmith needed one feature per body, or an explicit list
// the panel could not build.
//
// The rule the test pins: `target_all_bodies` applies a cut to every body there
// is, and a body the tool misses is left exactly as it was.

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

constexpr double kPi = 3.14159265358979323846;

// Two 20 x 20 x 10 plates 60 mm apart on the XY plane.
DocumentState two_plates(DocumentManager& manager, std::string& first,
                         std::string& second) {
  manager.create_document();
  DocumentState document =
      manager.add_box_feature({.width = 20.0, .height = 20.0, .depth = 10.0});
  auto compiled = polysmith::core::compile_bodies(document);
  first = compiled.bodies[0].id;

  document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_rectangle(60.0, 0.0, 80.0, 20.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);
  document = manager.extrude_profiles(profiles, 10.0, "new_body", std::nullopt);
  compiled = polysmith::core::compile_bodies(document);
  second = compiled.bodies.back().id;
  return document;
}

// A 3 mm circle over ONE of the plates, cut into every body.
DocumentState cut_every_body(DocumentManager& manager, double x,
                             bool all_bodies) {
  std::string first;
  std::string second;
  DocumentState document = two_plates(manager, first, second);

  document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(x, 10.0, 3.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);

  ExtrudeFeatureParameters parameters{};
  parameters.depth = 20.0;
  parameters.side1.distance = 20.0;
  parameters.target_all_bodies = all_bodies;
  // The named body goes as the argument: extrude_profiles sets target_body_id
  // from it, which is the contract the IPC path uses.
  return manager.extrude_profiles(profiles, 20.0, "cut",
                                  all_bodies ? std::nullopt
                                             : std::optional<std::string>(first),
                                  parameters);
}

}  // namespace

int main() {
  std::cout << "cut into every body\n";

  const double plates = 2.0 * (20.0 * 20.0 * 10.0);
  const double hole = kPi * 9.0 * 10.0;

  {
    // The tool sits over the FIRST plate; the far one is missed.
    DocumentManager manager;
    const auto document = cut_every_body(manager, 10.0, true);
    const auto compiled = polysmith::core::compile_bodies(document);
    expect(compiled.bodies.size() == 2,
           "both bodies survive (" + std::to_string(compiled.bodies.size()) +
               ")");
    const double volume = body_volume(document);
    expect(std::abs((plates - volume) - hole) < 1.0,
           "one hole was cut, in the plate the tool meets (" +
               std::to_string(plates - volume) + " mm3 removed, expected " +
               std::to_string(hole) + ")");
  }

  {
    // The same tool with the list read the old way: still one hole, but only
    // because exactly one body was named.
    DocumentManager manager;
    const auto document = cut_every_body(manager, 10.0, false);
    const double volume = body_volume(document);
    expect(std::abs((plates - volume) - hole) < 1.0,
           "naming one body cuts one body (" +
               std::to_string(plates - volume) + " mm3)");
  }

  {
    // A tool that spans BOTH plates cuts both, and leaves both standing: a
    // rectangle x 10..70, y 0..10 takes 10 x 10 x 10 from each.
    DocumentManager manager;
    std::string first;
    std::string second;
    DocumentState document = two_plates(manager, first, second);
    document = manager.start_sketch_on_plane("ref-plane-xy");
    document = manager.add_sketch_rectangle(10.0, 0.0, 70.0, 10.0);
    const std::vector<std::string> profiles = last_sketch_profiles(document);
    ExtrudeFeatureParameters parameters{};
    parameters.depth = 20.0;
    parameters.side1.distance = 20.0;
    parameters.target_all_bodies = true;
    document = manager.extrude_profiles(profiles, 20.0, "cut", std::nullopt,
                                        parameters);
    const auto compiled = polysmith::core::compile_bodies(document);
    expect(compiled.bodies.size() == 2,
           "both bodies survive a cut that spans them (" +
               std::to_string(compiled.bodies.size()) + ")");
    const double volume = body_volume(document);
    const double both = 2.0 * (10.0 * 10.0 * 10.0);
    expect(std::abs((plates - volume) - both) < 1.0,
           "material came from both (" + std::to_string(plates - volume) +
               " mm3 removed, expected " + std::to_string(both) + ")");
  }

  std::cout << (failures == 0 ? "\nPASS\n" : "\nFAILURES\n");
  return failures == 0 ? 0 : 1;
}
