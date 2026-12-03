// `operation: "auto"` - the core decides between cut and join from the geometry.
//
// Reported gap against SolidCraft/Fusion: an extrude that goes INTO a body
// should cut it, and one that does not should join what it meets, without the
// user choosing. PolySmith had the rule but not the name: passing "auto" left
// the feature with `mode == "auto"`, which the compiler met as an unknown
// boolean mode, warned about, and dropped - a healthy-looking feature that
// built nothing. It also asked "does it touch?" before "does it go into?", so a
// pocket whose walls met the body's read as a Join.
//
// The rule the tests pin: volume overlap with a body is a CUT; a prism that only
// rests on a face is a JOIN; a prism that meets nothing is a new body.

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>

#include "core/document/document.h"
#include "core/geometry/body_compiler.h"

namespace {

using polysmith::core::DocumentManager;
using polysmith::core::DocumentState;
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

const FeatureEntry* last_extrude(const DocumentState& document) {
  const FeatureEntry* found = nullptr;
  for (const auto& feature : document.feature_history) {
    if (feature.kind == "extrude") {
      found = &feature;
    }
  }
  return found;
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

// A 40 x 40 x 10 plate on the XY plane.
std::string add_plate(DocumentManager& manager, DocumentState& document) {
  document =
      manager.add_box_feature({.width = 40.0, .height = 40.0, .depth = 10.0});
  const auto compiled = polysmith::core::compile_bodies(document);
  return compiled.bodies.empty() ? std::string{} : compiled.bodies[0].id;
}

// ── auto: a prism through the plate cuts it ────────────────────────────────
void test_auto_cuts_where_it_goes_into_the_body() {
  std::cout << "auto: an extrude that goes into the body\n";
  DocumentManager manager;
  manager.create_document();
  DocumentState document;
  const std::string body_id = add_plate(manager, document);
  if (!expect(!body_id.empty(), "fixture: the plate is a body")) {
    return;
  }
  const double before = body_volume(document);

  // A circle right on the plate, extruded 30 mm through it: it starts on the
  // plate's face and goes INTO the material.
  document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(20.0, 20.0, 5.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);
  document = manager.extrude_profiles(profiles, 30.0, "auto", body_id,
                                      std::nullopt);

  const FeatureEntry* extrude = last_extrude(document);
  if (!expect(extrude != nullptr && extrude->extrude_parameters.has_value(),
              "fixture: the extrude carries parameters")) {
    return;
  }
  const auto& parameters = extrude->extrude_parameters.value();
  expect(parameters.mode == "cut",
         "auto resolves to cut (mode is '" + parameters.mode + "')");
  expect(parameters.operation == "cut",
         "the operation says cut too ('" + parameters.operation + "')");
  expect(parameters.target_body_id == body_id,
         "the cut targets the body it goes into");

  const double after = body_volume(document);
  const double hole = kPi * 25.0 * 10.0;
  expect(std::abs((before - after) - hole) < 1.0,
         "the body lost a 10 mm deep hole (expected " +
             std::to_string(hole) + " mm3, removed " +
             std::to_string(before - after) + ")");
}

// ── auto: a prism resting on the plate joins it ────────────────────────────
void test_auto_joins_where_it_rests_on_the_body() {
  std::cout << "auto: an extrude that only rests on the body\n";
  DocumentManager manager;
  manager.create_document();
  DocumentState document;
  const std::string body_id = add_plate(manager, document);
  if (!expect(!body_id.empty(), "fixture: the plate is a body")) {
    return;
  }
  const double before = body_volume(document);

  // The same circle, started 10 mm up: the plate's top face. The prism stands
  // on the plate and shares no volume with it.
  document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(20.0, 20.0, 5.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);
  polysmith::core::ExtrudeFeatureParameters parameters{};
  parameters.depth = 5.0;
  parameters.side1.distance = 5.0;
  parameters.side1.start_offset = 10.0;
  document = manager.extrude_profiles(profiles, 5.0, "auto", body_id,
                                      parameters);

  const FeatureEntry* extrude = last_extrude(document);
  if (!expect(extrude != nullptr && extrude->extrude_parameters.has_value(),
              "fixture: the extrude carries parameters")) {
    return;
  }
  const auto& resolved = extrude->extrude_parameters.value();
  expect(resolved.mode == "join",
         "auto resolves to join (mode is '" + resolved.mode + "')");
  expect(resolved.target_body_id == body_id,
         "the join targets the body it rests on");

  const double after = body_volume(document);
  const double added = kPi * 25.0 * 5.0;
  expect(std::abs((after - before) - added) < 1.0,
         "the plate gained the boss (expected " + std::to_string(added) +
             " mm3, added " + std::to_string(after - before) + ")");
}

// ── auto: a prism that meets nothing is a new body ─────────────────────────
void test_auto_new_body_when_it_meets_nothing() {
  std::cout << "auto: an extrude that meets nothing\n";
  DocumentManager manager;
  manager.create_document();
  DocumentState document;
  const std::string body_id = add_plate(manager, document);
  if (!expect(!body_id.empty(), "fixture: the plate is a body")) {
    return;
  }

  // A circle well clear of the plate, extruded upwards.
  document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(200.0, 200.0, 5.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);
  document = manager.extrude_profiles(profiles, 10.0, "auto", body_id,
                                      std::nullopt);

  const FeatureEntry* extrude = last_extrude(document);
  if (!expect(extrude != nullptr && extrude->extrude_parameters.has_value(),
              "fixture: the extrude carries parameters")) {
    return;
  }
  const auto& parameters = extrude->extrude_parameters.value();
  expect(parameters.mode == "new_body",
         "auto leaves it a new body (mode is '" + parameters.mode + "')");
  expect(polysmith::core::compile_bodies(document).bodies.size() == 2,
         "both bodies are in the model");
}

}  // namespace

int main() {
  test_auto_cuts_where_it_goes_into_the_body();
  test_auto_joins_where_it_rests_on_the_body();
  test_auto_new_body_when_it_meets_nothing();

  std::cout << (failures == 0 ? "\nPASS\n" : "\nFAILURES\n");
  return failures == 0 ? 0 : 1;
}
