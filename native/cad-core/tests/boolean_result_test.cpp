// A boolean is applied first and judged from its result, not skipped by a guess
// made before it runs.
//
// The pre-flight gate in `compile_bodies_feature_insert.inc` asked a Common
// whether the tool "intersects with volume", and when that Common produced no
// solid it fell back to comparing bounding-box overlap. Bounding boxes say
// "overlap" for any two shapes whose boxes meet, so:
//
//   - a Join whose tool sits in a VOID inside the body's bounding box (a prism
//     in a through hole) reported a real overlap, was fused, and welded the
//     prism in as a floating lump - "a new body extruded in a wrong position";
//   - a Cut whose cylinder exactly matches an existing bore was also judged to
//     overlap, so the gate could not be relied on either way.
//
// The tests below pin the replacement contract: a Join that adds a solid instead
// of merging into one is refused, a Cut that removes no material leaves the body
// alone, and real booleans still work.

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>
#include <TopAbs_ShapeEnum.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS_Shape.hxx>

#include "core/document/document.h"
#include "core/geometry/body_compiler.h"

namespace {

using polysmith::core::CompiledBodies;
using polysmith::core::DocumentManager;
using polysmith::core::DocumentState;

int failures = 0;

bool expect(bool condition, const std::string& message) {
  std::cout << (condition ? "  ok   " : "  FAIL ") << message << "\n";
  if (!condition) {
    ++failures;
  }
  return condition;
}

// The profiles of the most recent sketch: the sketch the next extrude uses.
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

double volume_of(const CompiledBodies& compiled) {
  double total = 0.0;
  for (const auto& body : compiled.bodies) {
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

// A closed box 80 x 80 x 20 on the XY plane, its id.
std::string add_plate(DocumentManager& manager, DocumentState& document) {
  document = manager.add_box_feature({.width = 80.0, .height = 80.0, .depth = 20.0});
  const CompiledBodies compiled = polysmith::core::compile_bodies(document);
  return compiled.bodies.empty() ? std::string{} : compiled.bodies[0].id;
}

// Drill a through hole of radius `radius` at (40, 40) in the plate.
DocumentState drill_through_hole(DocumentManager& manager,
                                 const std::string& body_id, double radius) {
  DocumentState document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(40.0, 40.0, radius);
  const std::vector<std::string> profiles = last_sketch_profiles(document);
  // 25 mm through a 20 mm plate: past the far face, so no coplanar cap.
  return manager.extrude_profiles(profiles, 25.0, "cut", body_id, std::nullopt);
}

// ── A Join whose tool lies in a void is not welded in ───────────────────────
void test_join_into_a_void_does_not_weld_a_lump() {
  std::cout << "join into a void inside the body\n";
  DocumentManager manager;
  manager.create_document();
  DocumentState document;
  const std::string body_id = add_plate(manager, document);
  if (!expect(!body_id.empty(), "fixture: the plate is a body")) {
    return;
  }
  document = drill_through_hole(manager, body_id, 10.0);

  const double plate_with_hole = 80.0 * 80.0 * 20.0 - kPi * 100.0 * 20.0;
  const double after_cut = volume_of(polysmith::core::compile_bodies(document));
  expect(std::abs(after_cut - plate_with_hole) < 1.0,
         "fixture: the through hole removed its cylinder (" +
             std::to_string(after_cut) + " mm3)");

  // A 5 mm cylinder standing in the 10 mm hole: inside the plate's bounding box,
  // touching nothing.
  document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(40.0, 40.0, 5.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);
  document =
      manager.extrude_profiles(profiles, 20.0, "join", body_id, std::nullopt);

  const CompiledBodies compiled = polysmith::core::compile_bodies(document);
  const double after_join = volume_of(compiled);
  expect(std::abs(after_join - plate_with_hole) < 1.0,
         "the join adds no material: the plate is still " +
             std::to_string(plate_with_hole) + " mm3, got " +
             std::to_string(after_join));

  int solids = 0;
  for (const auto& body : compiled.bodies) {
    for (TopExp_Explorer explorer(body.shape, TopAbs_SOLID); explorer.More();
         explorer.Next()) {
      ++solids;
    }
  }
  expect(solids == 1, "the body is still one solid, not a lump welded to it (" +
                          std::to_string(solids) + ")");
}

// ── A Cut that removes nothing leaves the body alone ────────────────────────
void test_cut_into_the_void_keeps_the_body() {
  std::cout << "cut into a void inside the body\n";
  DocumentManager manager;
  manager.create_document();
  DocumentState document;
  const std::string body_id = add_plate(manager, document);
  if (!expect(!body_id.empty(), "fixture: the plate is a body")) {
    return;
  }
  document = drill_through_hole(manager, body_id, 10.0);
  const double before = volume_of(polysmith::core::compile_bodies(document));

  // Cutting the air in the middle of the hole: no material in the way.
  document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(40.0, 40.0, 5.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);
  document =
      manager.extrude_profiles(profiles, 20.0, "cut", body_id, std::nullopt);

  const CompiledBodies compiled = polysmith::core::compile_bodies(document);
  const double after = volume_of(compiled);
  expect(std::abs(after - before) < 1e-6,
         "a cut with no material in its path leaves the body unchanged (" +
             std::to_string(before) + " -> " + std::to_string(after) + " mm3)");
  expect(compiled.bodies.size() == 1,
         "the refused cut adds no body (" +
             std::to_string(compiled.bodies.size()) + ")");
}

// ── A real Cut still cuts ───────────────────────────────────────────────────
void test_cut_through_the_plate_removes_material() {
  std::cout << "cut through the plate\n";
  DocumentManager manager;
  manager.create_document();
  DocumentState document;
  const std::string body_id = add_plate(manager, document);
  if (!expect(!body_id.empty(), "fixture: the plate is a body")) {
    return;
  }
  document = drill_through_hole(manager, body_id, 10.0);

  const double expected = 80.0 * 80.0 * 20.0 - kPi * 100.0 * 20.0;
  const double got = volume_of(polysmith::core::compile_bodies(document));
  expect(std::abs(got - expected) < 1.0,
         "the cut removed pi*r^2*20 (expected " + std::to_string(expected) +
             " mm3, got " + std::to_string(got) + ")");
}

// ── A Cut that takes the whole body removes the body ───────────────────────
void test_cut_that_consumes_the_body_removes_it() {
  std::cout << "cut that consumes the whole body\n";
  DocumentManager manager;
  manager.create_document();
  DocumentState document;
  const std::string body_id = add_plate(manager, document);
  if (!expect(!body_id.empty(), "fixture: the plate is a body")) {
    return;
  }

  // A 60 mm cylinder over an 80 x 80 plate: its corners are 56.6 mm from the
  // centre, so this one covers the body completely and the cut leaves nothing.
  document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(40.0, 40.0, 60.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);
  document =
      manager.extrude_profiles(profiles, 25.0, "cut", body_id, std::nullopt);

  const CompiledBodies compiled = polysmith::core::compile_bodies(document);
  expect(compiled.bodies.empty(),
         "the body is gone, not left in the list empty (" +
             std::to_string(compiled.bodies.size()) + " bodies)");
  expect(compiled.consumed_feature_ids.count(body_id) == 1,
         "the removed body's primitive is not drawn by the legacy path");
}

}  // namespace

int main() {
  test_join_into_a_void_does_not_weld_a_lump();
  test_cut_into_the_void_keeps_the_body();
  test_cut_through_the_plate_removes_material();
  test_cut_that_consumes_the_body_removes_it();

  std::cout << (failures == 0 ? "\nPASS\n" : "\nFAILURES\n");
  return failures == 0 ? 0 : 1;
}
