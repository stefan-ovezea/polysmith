// Regression test for the linked-extrude refresh.
//
// Reported defect (wiki/Sketch-Defect-Log.md D-001b): editing a sketch silently
// changed the extrude that consumed it — a 0.287 mm circle-radius edit halved
// the body (side1.distance reset from 20 to its 10 mm "unset" sentinel) and
// split it into three bodies (operation reset from join to new_body), and the
// resulting degenerate profile then blanked the window when the extrude panel
// was opened (D-001c).
//
// Cause: `refresh_linked_extrude_features` replaced the whole
// ExtrudeFeatureParameters struct with one carrying only the profile-derived
// fields, restoring `mode` and `target_body_id` and nothing else. It now copies
// the existing parameters and lets `preserve_extrude_source_geometry` overwrite
// only what the profile determines.
//
// The assertions are deliberately split: the parameter ones name the exact
// fields that were lost, and the geometry one proves the body keeps its depth
// (volume would otherwise drop by half).

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include <BRepBndLib.hxx>
#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>

#include "core/document/document.h"
#include "core/geometry/body_compiler.h"

namespace {

using polysmith::core::compile_bodies;
using polysmith::core::DocumentManager;
using polysmith::core::DocumentState;
using polysmith::core::FeatureEntry;

constexpr double kDepth = 20.0;
constexpr double kRectangleWidth = 80.0;
constexpr double kRectangleHeight = 60.0;

bool expect(bool condition, const char* message) {
  if (condition) return true;
  std::cerr << message << "\n";
  return false;
}

const FeatureEntry* find_feature_of_kind(const DocumentState& document,
                                         const std::string& kind) {
  for (const auto& feature : document.feature_history) {
    if (feature.kind == kind) {
      return &feature;
    }
  }
  return nullptr;
}

const FeatureEntry* find_sketch(const DocumentState& document) {
  const FeatureEntry* found = nullptr;
  for (const auto& feature : document.feature_history) {
    if (feature.sketch_parameters.has_value()) {
      found = &feature;
    }
  }
  return found;
}

std::vector<std::string> profile_ids_of(const DocumentState& document) {
  std::vector<std::string> ids;
  const FeatureEntry* sketch = find_sketch(document);
  if (sketch == nullptr) {
    return ids;
  }
  for (const auto& profile : sketch->sketch_parameters->profiles) {
    ids.push_back(profile.id);
  }
  return ids;
}

// Rectangle 0,0 → 80,60 with two circles inside it: the plate-with-holes region
// plus the two discs, i.e. three profiles whose union is a solid slab.
DocumentState build_three_profile_extrude(DocumentManager& manager,
                                          std::string* sketch_id,
                                          std::string* extrude_id) {
  manager.create_document();
  manager.start_sketch_on_plane("ref-plane-xy");
  manager.add_sketch_rectangle(0.0, 0.0, kRectangleWidth, kRectangleHeight);
  manager.add_sketch_circle(20.0, 30.0, 10.0);
  DocumentState document = manager.add_sketch_circle(55.0, 30.0, 10.0);
  document = manager.finish_sketch();

  const std::vector<std::string> profiles = profile_ids_of(document);
  expect(profiles.size() == 3,
         "fixture: a rectangle with two circles must yield 3 profiles");

  document = manager.extrude_profiles(profiles, kDepth, "join");

  const FeatureEntry* sketch = find_sketch(document);
  const FeatureEntry* extrude = find_feature_of_kind(document, "extrude");
  if (sketch_id != nullptr && sketch != nullptr) {
    *sketch_id = sketch->id;
  }
  if (extrude_id != nullptr && extrude != nullptr) {
    *extrude_id = extrude->id;
  }
  return document;
}

// The exact fields that the refresh used to reset.
bool test_extrude_parameters_survive_a_sketch_edit() {
  DocumentManager manager;
  std::string sketch_id;
  std::string extrude_id;
  DocumentState document =
      build_three_profile_extrude(manager, &sketch_id, &extrude_id);
  if (!expect(!sketch_id.empty() && !extrude_id.empty(),
              "fixture: sketch and extrude ids resolved")) {
    return false;
  }

  const FeatureEntry* extrude = find_feature_of_kind(document, "extrude");
  if (!expect(extrude != nullptr && extrude->extrude_parameters.has_value(),
              "before: extrude carries parameters")) {
    return false;
  }
  const double side1_before = extrude->extrude_parameters->side1.distance;
  const std::string operation_before =
      extrude->extrude_parameters->operation;
  const std::string extent_mode_before =
      extrude->extrude_parameters->extent_mode;
  if (!expect(std::abs(side1_before - kDepth) < 1e-9,
              "before: side1.distance equals the requested depth")) {
    return false;
  }
  if (!expect(operation_before == "join",
              "before: operation is join")) {
    return false;
  }

  // The reported edit: one circle's radius changed by 0.287 mm.
  document = manager.reenter_sketch(sketch_id);
  document = manager.update_sketch_circle("circle-2", 55.0, 30.0, 9.0);

  extrude = find_feature_of_kind(document, "extrude");
  if (!expect(extrude != nullptr && extrude->extrude_parameters.has_value(),
              "after edit: extrude still present")) {
    return false;
  }
  const auto& parameters = *extrude->extrude_parameters;
  if (!expect(std::abs(parameters.side1.distance - side1_before) < 1e-9,
              "after edit: side1.distance preserved (regression: reset to the "
              "10 mm sentinel, halving the body)")) {
    return false;
  }
  if (!expect(parameters.operation == operation_before,
              "after edit: operation preserved (regression: reset to new_body, "
              "splitting one body into three)")) {
    return false;
  }
  if (!expect(parameters.extent_mode == extent_mode_before,
              "after edit: extent_mode preserved")) {
    return false;
  }
  if (!expect(std::abs(parameters.depth - kDepth) < 1e-9,
              "after edit: depth preserved")) {
    return false;
  }
  return expect(!extrude->dependency_broken,
                "after edit: the sketch edit leaves the extrude healthy");
}

// The same defect seen in geometry: the body must keep its full depth.
bool test_body_keeps_its_depth_after_a_sketch_edit() {
  DocumentManager manager;
  std::string sketch_id;
  std::string extrude_id;
  DocumentState document =
      build_three_profile_extrude(manager, &sketch_id, &extrude_id);
  if (!expect(!sketch_id.empty(), "fixture: sketch id resolved")) {
    return false;
  }

  document = manager.reenter_sketch(sketch_id);
  document = manager.update_sketch_circle("circle-2", 55.0, 30.0, 9.0);

  const auto compiled = compile_bodies(document);
  if (!expect(compiled.bodies.size() == 1,
              "after edit: exactly one body still compiles (regression: three "
              "bodies appeared)")) {
    return false;
  }

  Bnd_Box box;
  BRepBndLib::Add(compiled.bodies.front().shape, box);
  double xmin = 0.0, ymin = 0.0, zmin = 0.0, xmax = 0.0, ymax = 0.0, zmax = 0.0;
  box.Get(xmin, ymin, zmin, xmax, ymax, zmax);
  if (!expect(std::abs((zmax - zmin) - kDepth) < 0.05,
              "after edit: the body spans the full depth (regression: 10 mm "
              "instead of 20 mm — the visible 'thin wall')")) {
    return false;
  }

  GProp_GProps properties;
  BRepGProp::VolumeProperties(compiled.bodies.front().shape, properties);
  const double volume = std::abs(properties.Mass());
  // Three profiles whose union is the full slab, i.e. the holes are filled by
  // the discs: W · H · depth.
  const double expected = kRectangleWidth * kRectangleHeight * kDepth;
  if (!expect(std::abs(volume - expected) / expected < 0.01,
              "after edit: the body volume matches the full slab (regression: "
              "about half of it)")) {
    std::cerr << "  volume=" << volume << " expected≈" << expected << "\n";
    return false;
  }
  return true;
}

// The document payload ships extrude parameters without their derived profile
// geometry. The extrude panel therefore round-trips empty arrays when it
// restores its snapshot (cancel), which used to be rejected with
// "Polygon extrude requires at least three profile points" (2026-10-23).
bool test_update_tolerates_stripped_profile_geometry() {
  DocumentManager manager;
  std::string sketch_id;
  std::string extrude_id;
  DocumentState document =
      build_three_profile_extrude(manager, &sketch_id, &extrude_id);
  if (!expect(!extrude_id.empty(), "fixture: extrude id resolved")) {
    return false;
  }

  const FeatureEntry* extrude = find_feature_of_kind(document, "extrude");
  if (!expect(extrude != nullptr && extrude->extrude_parameters.has_value(),
              "before: extrude carries parameters")) {
    return false;
  }

  // Exactly what the renderer-facing payload contains: everything that is not
  // derived survives, the profile geometry does not.
  polysmith::core::ExtrudeFeatureParameters stripped =
      *extrude->extrude_parameters;
  stripped.profile_points.clear();
  stripped.inner_loops.clear();
  stripped.boundary_edges.clear();
  stripped.inner_loop_edges.clear();
  stripped.sketch_edge_ids.clear();
  stripped.additional_profile_points.clear();
  stripped.additional_inner_loops.clear();
  stripped.additional_boundary_edges.clear();
  stripped.sketch_lines.clear();
  stripped.sketch_arcs.clear();
  stripped.sketch_circles.clear();
  stripped.arc_descriptors.clear();

  try {
    document = manager.update_extrude_parameters(extrude_id, stripped);
  } catch (const std::exception& error) {
    std::cerr << "update threw: " << error.what() << "\n";
    return expect(false,
                  "stripped-geometry update must re-derive, not throw");
  }

  extrude = find_feature_of_kind(document, "extrude");
  if (!expect(extrude != nullptr && extrude->extrude_parameters.has_value(),
              "after update: extrude carries parameters")) {
    return false;
  }
  const auto& parameters = *extrude->extrude_parameters;
  if (!expect(parameters.profile_points.size() >= 3,
              "after update: profile geometry re-derived from the profile "
              "ids")) {
    return false;
  }
  if (!expect(std::abs(parameters.side1.distance - kDepth) < 1e-9,
              "after update: side1.distance still the requested depth")) {
    return false;
  }
  if (!expect(parameters.operation == "join",
              "after update: operation preserved")) {
    return false;
  }

  const auto compiled = compile_bodies(document);
  return expect(compiled.bodies.size() == 1,
                "after update: the body still compiles");
}

// Re-binding profiles is the repair path for a feature that lost a source
// region. It must clear the stale failure state (otherwise the body stays
// suppressed and "confirm" looks inert) and must not reset the extent.
bool test_rebinding_profiles_heals_a_broken_extrude() {
  DocumentManager manager;
  std::string sketch_id;
  std::string extrude_id;
  DocumentState document =
      build_three_profile_extrude(manager, &sketch_id, &extrude_id);
  if (!expect(!sketch_id.empty() && !extrude_id.empty(),
              "fixture: sketch and extrude ids resolved")) {
    return false;
  }

  // Delete one of the two circles. S30b changed what that means: the extrude no
  // longer breaks - it rebuilds from the profiles that survive and reports the
  // shortfall (see extrude_profile_degrade_test.cpp). Assert that here, then
  // mark the feature broken directly, because THIS test is about the repair
  // path (re-binding profiles), not about how a feature got broken.
  document = manager.reenter_sketch(sketch_id);
  document = manager.delete_sketch_selection({"circle-1"}, {}, {});
  const FeatureEntry* degraded = find_feature_of_kind(document, "extrude");
  if (!expect(degraded != nullptr && !degraded->dependency_broken &&
                  degraded->status == "warning",
              "fixture: deleting a source circle degrades the extrude instead "
              "of breaking it (S30b)")) {
    return false;
  }
  for (auto& feature : document.feature_history) {
    if (feature.kind != "extrude") continue;
    feature.dependency_broken = true;
    feature.status = "warning";
    feature.dependency_warning = "simulated broken dependency";
  }
  const FeatureEntry* broken = find_feature_of_kind(document, "extrude");
  if (!expect(broken != nullptr && broken->dependency_broken,
              "fixture: the extrude is broken and needs re-binding")) {
    return false;
  }

  // Re-bind to the regions that survive: the plate (now one hole) and the
  // remaining circle.
  const std::vector<std::string> surviving = profile_ids_of(document);
  if (!expect(surviving.size() == 2,
              "fixture: two regions survive the deletion")) {
    return false;
  }
  document = manager.update_extrude_profiles(extrude_id, surviving);

  const FeatureEntry* healed = find_feature_of_kind(document, "extrude");
  if (!expect(healed != nullptr && healed->extrude_parameters.has_value(),
              "after re-bind: extrude carries parameters")) {
    return false;
  }
  if (!expect(!healed->dependency_broken,
              "after re-bind: the stale dependency_broken flag is cleared "
              "(regression: the body stays suppressed and Confirm looks "
              "inert)")) {
    return false;
  }
  if (!expect(std::abs(healed->extrude_parameters->side1.distance - kDepth) <
                  1e-9,
              "after re-bind: side1.distance preserved")) {
    return false;
  }

  const auto compiled = compile_bodies(document);
  return expect(compiled.bodies.size() == 1,
                "after re-bind: a body compiles again");
}

// A sketch edit that REWRITES a region's id must not delete the body.
//
// Reported: "I extruded the main surface and then I edited the sketch again.
// The extrude block disappeared. I think still exist but cannot be show because
// I added additional circles on the initial sketch." A circle that crosses the
// plate outline adds an arc to the region's boundary, and a polygon profile id
// embeds its boundary entity ids — so the stored id stopped naming the region.
// The refresh resolved nothing, flagged the feature "Source profile unavailable"
// and the body compiler skips a `dependency_broken` feature, so the solid
// vanished. It never came back: nothing rewrites a stale stored id by itself, so
// the loss survived every later edit and a save/load.
//
// The stored id is a reference, not the geometry. The refresh now falls back to
// the overlap resolution the creation path already uses, re-binds, and heals the
// id (so the next refresh matches exactly again).
bool test_an_outline_crossing_circle_keeps_the_extrude_body() {
  DocumentManager manager;
  manager.create_document();
  manager.start_sketch_on_plane("ref-plane-xy");
  manager.add_sketch_rectangle(0.0, 0.0, 100.0, 60.0);
  DocumentState document = manager.add_sketch_circle(30.0, 30.0, 8.0);
  document = manager.finish_sketch();

  const FeatureEntry* sketch = find_sketch(document);
  if (!expect(sketch != nullptr, "fixture: sketch resolved")) {
    return false;
  }
  const std::string sketch_id = sketch->id;

  // The plate: the polygon region bounded by the rectangle's four lines.
  std::string plate_id;
  for (const auto& profile : sketch->sketch_parameters->profiles) {
    if (profile.kind == "polygon" && profile.line_ids.size() == 4) {
      plate_id = profile.id;
    }
  }
  if (!expect(!plate_id.empty(), "fixture: the plate region was detected")) {
    return false;
  }
  document = manager.extrude_profiles({plate_id}, 5.0, "new_body");

  const auto compiled_before = compile_bodies(document);
  if (!expect(compiled_before.bodies.size() == 1,
              "before edit: the plate extrusion compiles")) {
    return false;
  }

  // The reported edit: a circle that crosses the outline, cutting its corner.
  document = manager.reenter_sketch(sketch_id);
  document = manager.add_sketch_circle(100.0, 60.0, 10.0);

  const FeatureEntry* extrude = find_feature_of_kind(document, "extrude");
  if (!expect(extrude != nullptr && extrude->extrude_parameters.has_value(),
              "after edit: the extrude feature still exists")) {
    return false;
  }
  if (!expect(!extrude->dependency_broken,
              "after edit: the extrude is not flagged broken (regression: "
              "\"Source profile unavailable\", body suppressed for good)")) {
    return false;
  }
  if (!expect(extrude->status != "warning",
              "after edit: the extrude is not degraded to warning")) {
    return false;
  }

  const auto compiled_after = compile_bodies(document);
  if (!expect(compiled_after.bodies.size() == 1,
              "after edit: the extruded body is still there (regression: it "
              "disappeared from the viewport)")) {
    return false;
  }

  Bnd_Box box;
  BRepBndLib::Add(compiled_after.bodies.front().shape, box);
  double xmin = 0.0, ymin = 0.0, zmin = 0.0, xmax = 0.0, ymax = 0.0, zmax = 0.0;
  box.Get(xmin, ymin, zmin, xmax, ymax, zmax);
  // 0.15 mm, not 0.05: the region now carries a trimmed arc and OCCT reports
  // the shape's face tolerance in the bounding box (measured ±0.048 on every
  // axis). A depth regression would be whole millimetres, not tenths.
  if (!expect(std::abs((zmax - zmin) - 5.0) < 0.15,
              "after edit: the body keeps its 5 mm depth")) {
    std::cerr << "  bbox=" << xmin << "," << ymin << "," << zmin << " .. "
              << xmax << "," << ymax << "," << zmax << "\n";
    return false;
  }

  // The refresh must have re-bound the feature to the region's CURRENT id, so a
  // second edit matches exactly instead of relying on the overlap fallback.
  const std::vector<std::string> live_ids = profile_ids_of(document);
  const std::string stored_id = extrude->extrude_parameters->profile_id;
  return expect(std::find(live_ids.begin(), live_ids.end(), stored_id) !=
                    live_ids.end(),
                "after edit: the stored profile id was healed to the live one");
}

// An extrude whose profile selection was emptied on purpose still has a depth.
//
// Reported: "OCCT failed to create an extruded shape" while dragging the depth
// slider. `update_extrude_profiles` with an empty list empties the feature by
// DESIGN (the panel's "0 selected" state), and the body compiler skips it — but
// `update_extrude_depth` re-validated the shape, `build_extrude_shape` returned
// null for the empty feature, and the validator blamed the kernel. Nothing was
// wrong with the geometry; the error was the validator mistaking "nothing to
// extrude yet" for an OCCT failure.
bool test_depth_update_tolerates_an_emptied_extrude() {
  DocumentManager manager;
  manager.create_document();
  manager.start_sketch_on_plane("ref-plane-xy");
  manager.add_sketch_rectangle(-20.0, -20.0, 20.0, 20.0);
  auto document = manager.get_document().value();
  const std::vector<std::string> profiles = profile_ids_of(document);
  if (!expect(profiles.size() == 1, "fixture: the rectangle profile exists")) {
    return false;
  }

  document = manager.extrude_profiles({profiles.front()}, 8.0, "new_body");
  const FeatureEntry* extrude = find_feature_of_kind(document, "extrude");
  if (!expect(extrude != nullptr, "fixture: the extrude exists")) {
    return false;
  }
  const std::string extrude_id = extrude->id;

  document = manager.update_extrude_profiles(extrude_id, {});
  const FeatureEntry* emptied = find_feature_of_kind(document, "extrude");
  if (!expect(emptied != nullptr && emptied->extrude_parameters.has_value() &&
                  emptied->extrude_parameters->profile_ids.empty(),
              "after deselect: the feature is emptied on purpose")) {
    return false;
  }
  // An emptied extrude builds nothing, so it must SAY so - an emptied CUT puts
  // the material back, and the timeline showed no warning at all.
  if (!expect(emptied->status == "warning" &&
                  !emptied->dependency_warning.empty(),
              "after deselect: the emptied extrude carries a warning")) {
    std::cerr << "  status=" << emptied->status
              << " warning=" << emptied->dependency_warning << "\n";
    return false;
  }
  // ...and re-selecting surfaces clears it again.
  document = manager.update_extrude_profiles(extrude_id, profiles);
  const FeatureEntry* rearmed = find_feature_of_kind(document, "extrude");
  if (!expect(rearmed != nullptr && rearmed->status == "healthy" &&
                  rearmed->dependency_warning.empty(),
              "re-select: the warning is cleared")) {
    return false;
  }

  // The regression: this threw "OCCT failed to create an extruded shape".
  try {
    document = manager.update_extrude_depth(extrude_id, 12.0);
  } catch (const std::exception& error) {
    std::cerr << "  update_extrude_depth threw: " << error.what() << "\n";
    return expect(false,
                  "depth update on an emptied extrude does not throw");
  }

  const FeatureEntry* updated = find_feature_of_kind(document, "extrude");
  if (!expect(updated != nullptr && updated->extrude_parameters.has_value() &&
                  std::abs(updated->extrude_parameters->depth - 12.0) < 1e-9,
              "the new depth is stored on the emptied extrude")) {
    return false;
  }

  // It must still compile once the profiles come back.
  document = manager.update_extrude_profiles(extrude_id, profiles);
  const auto compiled = compile_bodies(document);
  return expect(compiled.bodies.size() == 1,
                "re-selecting the profile brings the body back");
}

// Reported: "the extrusion creates separate body instead of Join", with the
// saved feature carrying mode = "new_body" while operation = "join".
//
// A Join with no explicit target means "the most recent body" - the body
// compiler falls back to it (see compile_bodies_feature_insert), and the panel's
// target row says exactly that. The create path downgraded every targetless
// join to `new_body`, so the joined prism landed BESIDE the body instead of in
// it. Only a MULTI-group extrude may do that, to keep unrelated prisms apart.
bool test_join_without_a_target_joins_the_existing_body() {
  DocumentManager manager;
  manager.create_document();
  manager.start_sketch_on_plane("ref-plane-xy");
  manager.add_sketch_rectangle(0.0, 0.0, 40.0, 40.0);
  DocumentState document = manager.finish_sketch();
  document = manager.extrude_profiles(profile_ids_of(document), 5.0, "new_body");
  const std::string base_body_id = document.feature_history.back().id;

  manager.start_sketch_on_plane("ref-plane-xy");
  manager.add_sketch_rectangle(10.0, 10.0, 30.0, 30.0);
  document = manager.finish_sketch();
  const std::vector<std::string> profiles = profile_ids_of(document);
  if (!expect(profiles.size() == 1, "join-no-target: one profile")) {
    return false;
  }
  document = manager.extrude_profiles(profiles, 5.0, "join");

  const FeatureEntry* join = nullptr;
  for (const auto& feature : document.feature_history) {
    if (feature.kind == "extrude") {
      join = &feature;
    }
  }
  if (!expect(join != nullptr && join->extrude_parameters.has_value(),
              "join-no-target: extrude feature present")) {
    return false;
  }
  if (!expect(join->extrude_parameters->mode == "join" &&
                  join->extrude_parameters->operation == "join",
              "join-no-target: mode and operation both stay join")) {
    std::cerr << "  mode=" << join->extrude_parameters->mode
              << " operation=" << join->extrude_parameters->operation << "\n";
    return false;
  }

  const polysmith::core::CompiledBodies compiled =
      compile_bodies(document, false);
  if (!expect(compiled.bodies.size() == 1,
              "join-no-target: the result is one body, not two")) {
    std::cerr << "  bodies=" << compiled.bodies.size() << "\n";
    return false;
  }
  return expect(compiled.bodies.front().id == base_body_id,
                "join-no-target: the surviving body is the one joined into");
}

// The Extent dropdown (one side / symmetric / two sides) has to reach the core
// and change the body. It did not: the panel's advanced block sends only the
// fields it changed, and `update_extrude_parameters` rejected the whole command
// for the missing identity fields ("Missing field: sketch_feature_id"), so every
// extent other than "one side" rebuilt nothing. This pins the geometry side -
// symmetric straddles the sketch plane, two-sided keeps its own distances - so
// the behaviour cannot regress silently again.
bool test_extent_modes_build_both_sides() {
  DocumentManager manager;
  manager.create_document();
  manager.start_sketch_on_plane("ref-plane-xy");
  manager.add_sketch_rectangle(0.0, 0.0, 40.0, 20.0);
  DocumentState document = manager.finish_sketch();
  document = manager.extrude_profiles(profile_ids_of(document), 10.0, "new_body");
  const std::string extrude_id = document.feature_history.back().id;

  const auto z_range = [](const DocumentState& state) {
    const auto compiled = compile_bodies(state, false);
    Bnd_Box box;
    for (const auto& body : compiled.bodies) {
      BRepBndLib::Add(body.shape, box);
    }
    return std::pair<double, double>{box.CornerMin().Z(), box.CornerMax().Z()};
  };

  const auto base = document.feature_history.back().extrude_parameters.value();

  auto symmetric = base;
  symmetric.extent_mode = "symmetric";
  symmetric.side1.distance = 20.0;
  symmetric.side2 = base.side1;
  symmetric.side2->distance = 20.0;
  symmetric.depth = 20.0;
  document = manager.update_extrude_parameters(extrude_id, symmetric);
  auto range = z_range(document);
  if (!expect(std::abs(range.first + 10.0) < 1e-4 &&
                  std::abs(range.second - 10.0) < 1e-4,
              "extent: symmetric straddles the sketch plane")) {
    std::cerr << "  z=" << range.first << ".." << range.second << "\n";
    return false;
  }

  // Editing the depth must NOT change the extent. `update_extrude_depth` used to
  // force "one_side" and drop side2, so a symmetric or two-sided extrude quietly
  // became one sided the moment its value was edited during a preview.
  document = manager.update_extrude_depth(extrude_id, 30.0);
  range = z_range(document);
  const auto extent_after_depth = [&]() {
    for (const auto& feature : document.feature_history) {
      if (feature.id == extrude_id && feature.extrude_parameters.has_value()) {
        return feature.extrude_parameters->extent_mode;
      }
    }
    return std::string{"<missing>"};
  }();
  if (!expect(extent_after_depth == "symmetric" &&
                  std::abs(range.first + 15.0) < 1e-4 &&
                  std::abs(range.second - 15.0) < 1e-4,
              "extent: a depth edit keeps symmetric")) {
    std::cerr << "  extent=" << extent_after_depth << " z=" << range.first << ".."
              << range.second << "\n";
    return false;
  }

  auto two_sides = base;
  two_sides.extent_mode = "two_sides";
  two_sides.side1.distance = 20.0;
  two_sides.side2 = base.side1;
  two_sides.side2->distance = 5.0;
  two_sides.depth = 20.0;
  document = manager.update_extrude_parameters(extrude_id, two_sides);
  range = z_range(document);
  if (!expect(std::abs(range.first + 5.0) < 1e-4 &&
                  std::abs(range.second - 20.0) < 1e-4,
              "extent: two sides keep their own distances")) {
    std::cerr << "  z=" << range.first << ".." << range.second << "\n";
    return false;
  }
  return true;
}

}  // namespace

int main() {
  if (!test_extrude_parameters_survive_a_sketch_edit()) return 1;
  if (!test_body_keeps_its_depth_after_a_sketch_edit()) return 1;
  if (!test_update_tolerates_stripped_profile_geometry()) return 1;
  if (!test_rebinding_profiles_heals_a_broken_extrude()) return 1;
  if (!test_an_outline_crossing_circle_keeps_the_extrude_body()) return 1;
  if (!test_depth_update_tolerates_an_emptied_extrude()) return 1;
  if (!test_join_without_a_target_joins_the_existing_body()) return 1;
  if (!test_extent_modes_build_both_sides()) return 1;
  std::cout << "extrude_refresh_test passed\n";
  return 0;
}
