// Symmetric extrude with a start offset: gap or shift.
//
// Reported gap against SolidCraft's `symmetric_offset`: "when symmetric extrude
// is offset, offset both directions symmetrically away from the sketch plane,
// leaving a clearance gap between the two sides". PolySmith always left the gap,
// so there was no way to ask for the other reading - the whole prism moved by the
// offset - which SolidCraft makes its default.
//
// The rule the test pins:
//   - absent  : the gap (what every design saved before the flag had),
//   - true    : the gap, asked for,
//   - false   : the whole prism shifted, one solid.
// The volume is the same in all three; what moves is where the material sits.

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include <BRepBndLib.hxx>
#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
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

constexpr double kPi = 3.14159265358979323846;

struct Result {
  double z_min = 0.0;
  double z_max = 0.0;
  int solids = 0;
  double volume = 0.0;
};

// A 5 mm circle on the sketch plane (z = 0), symmetric 20 mm total, started 5 mm
// off the plane.
Result symmetric_with_offset(std::optional<bool> symmetric_offset) {
  DocumentManager manager;
  manager.create_document();
  DocumentState document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(0.0, 0.0, 5.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);

  ExtrudeFeatureParameters parameters{};
  parameters.depth = 20.0;
  parameters.extent_mode = "symmetric";
  parameters.side1.distance = 20.0;
  parameters.side1.start_offset = 5.0;
  parameters.side2 = parameters.side1;
  parameters.symmetric_offset = symmetric_offset;
  document = manager.extrude_profiles(profiles, 20.0, "new_body", std::nullopt,
                                      parameters);

  Result result;
  for (const auto& body : polysmith::core::compile_bodies(document).bodies) {
    if (body.shape.IsNull()) {
      continue;
    }
    Bnd_Box box;
    BRepBndLib::Add(body.shape, box);
    if (!box.IsVoid()) {
      double x1 = 0, y1 = 0, z1 = 0, x2 = 0, y2 = 0, z2 = 0;
      box.Get(x1, y1, z1, x2, y2, z2);
      result.z_min = z1;
      result.z_max = z2;
    }
    for (TopExp_Explorer solid(body.shape, TopAbs_SOLID); solid.More();
         solid.Next()) {
      ++result.solids;
    }
    GProp_GProps properties;
    BRepGProp::VolumeProperties(body.shape, properties);
    result.volume += std::abs(properties.Mass());
  }
  return result;
}

}  // namespace

int main() {
  std::cout << "symmetric extrude with a start offset\n";

  const double expected_volume = kPi * 25.0 * 20.0;

  // Absent: the gap, as every design saved before the flag has it.
  const Result legacy = symmetric_with_offset(std::nullopt);
  expect(legacy.solids == 2, "no flag keeps the clearance gap (" +
                                 std::to_string(legacy.solids) + " solids)");
  expect(std::abs(legacy.z_min + 15.0) < 0.05 && std::abs(legacy.z_max - 15.0) < 0.05,
         "the two halves sit 5 mm either side of the plane (z " +
             std::to_string(legacy.z_min) + " .. " + std::to_string(legacy.z_max) +
             ")");

  const Result gap = symmetric_with_offset(true);
  expect(gap.solids == 2, "asked for, the gap is the same (" +
                              std::to_string(gap.solids) + " solids)");
  expect(std::abs(gap.z_min + 15.0) < 0.05,
         "and sits in the same place (z_min " + std::to_string(gap.z_min) + ")");

  // Explicitly false: one prism, moved by the offset.
  const Result shifted = symmetric_with_offset(false);
  expect(shifted.solids == 1,
         "symmetric_offset false moves the whole prism (" +
             std::to_string(shifted.solids) + " solids)");
  expect(std::abs(shifted.z_min + 5.0) < 0.05,
         "its low end is at -5, not -15 (z_min " + std::to_string(shifted.z_min) +
             ")");
  expect(std::abs(shifted.z_max - 15.0) < 0.05,
         "and its high end at 15 (z_max " + std::to_string(shifted.z_max) + ")");

  expect(std::abs(legacy.volume - expected_volume) < 1.0 &&
             std::abs(shifted.volume - expected_volume) < 1.0,
         "both readings carry the same material (" +
             std::to_string(legacy.volume) + " / " +
             std::to_string(shifted.volume) + ", expected " +
             std::to_string(expected_volume) + ")");

  std::cout << (failures == 0 ? "\nPASS\n" : "\nFAILURES\n");
  return failures == 0 ? 0 : 1;
}
