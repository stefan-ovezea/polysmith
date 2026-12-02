// The cut preview: while a cut extrude is selected, the viewport must emit the
// CUTTER as its own mesh (the translucent red volume), including the part that
// runs past the body. Reported: "during preview I lost the cut body view - I can
// see the effect on the body but the tool is not visible, so a 200 mm cutter
// through a 20 mm plate no longer shows its extension in red".
//
// The emission lives in viewport/impl/cut_preview_emit.inc and keys off
// `selected_feature_id` plus `mode == "cut"`, so this test drives the real
// build_viewport_state rather than the shape builder alone.

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include "core/document/document.h"
#include "core/viewport/viewport.h"

namespace {

using polysmith::core::DocumentManager;
using polysmith::core::DocumentState;
using polysmith::core::FeatureEntry;
using polysmith::core::ViewportState;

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

}  // namespace

int main() {
  std::cout << "cut preview: the cutter is emitted for a selected cut\n";

  DocumentManager manager;
  manager.create_document();
  DocumentState document =
      manager.add_box_feature({.width = 40.0, .height = 40.0, .depth = 10.0});
  const auto plate = polysmith::core::compile_bodies(document);
  if (plate.bodies.empty()) {
    std::cout << "  FAIL fixture: the plate is a body\n";
    return 1;
  }
  const std::string plate_id = plate.bodies[0].id;

  // A cut that runs FAR past the plate: 200 mm through a 10 mm body. The
  // extension is exactly what the red overlay exists to show.
  document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_circle(20.0, 20.0, 5.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);
  document =
      manager.extrude_profiles(profiles, 200.0, "cut", plate_id, std::nullopt);

  const FeatureEntry* cut = last_extrude(document);
  if (cut == nullptr || !cut->extrude_parameters.has_value()) {
    std::cout << "  FAIL fixture: the cut feature exists\n";
    return 1;
  }
  expect(cut->extrude_parameters->mode == "cut",
         "fixture: the feature is a cut ('" + cut->extrude_parameters->mode +
             "')");

  // Select it, as the floating panel does while the preview is live.
  DocumentState selected = document;
  selected.selected_feature_id = cut->id;
  const ViewportState viewport =
      polysmith::core::build_viewport_state(std::optional<DocumentState>(selected));

  expect(viewport.cut_previews.size() == 1,
         "the selected cut emits one preview (" +
             std::to_string(viewport.cut_previews.size()) + ")");
  if (viewport.cut_previews.empty()) {
    std::cout << "\nFAILURES\n";
    return 1;
  }

  const auto& preview = viewport.cut_previews.front();
  expect(!preview.positions.empty() && !preview.indices.empty(),
         "the preview carries triangles (" +
             std::to_string(preview.indices.size() / 3) + ")");

  // The cutter spans z = 0 .. 200: its top is far above the 10 mm plate, which is
  // the extension the user looks for.
  double z_max = -1e9;
  for (std::size_t i = 2; i < preview.positions.size(); i += 3) {
    z_max = std::max(z_max, preview.positions[i]);
  }
  expect(z_max > 150.0,
         "the preview shows the part that runs past the body (z_max " +
             std::to_string(z_max) + ", expected about 200)");

  // A cut that is NOT selected emits nothing: the overlay is a preview, not a
  // permanent body.
  DocumentState cleared = document;
  cleared.selected_feature_id = std::nullopt;
  const ViewportState unselected =
      polysmith::core::build_viewport_state(std::optional<DocumentState>(cleared));
  expect(unselected.cut_previews.empty(),
         "an unselected cut emits no preview (" +
             std::to_string(unselected.cut_previews.size()) + ")");

  // The live edit the report is about: the feature was made at 20 mm and the
  // user changes the depth to 200 through the panel. The overlay must survive
  // and grow with it.
  {
    DocumentManager editing;
    editing.create_document();
    DocumentState live =
        editing.add_box_feature({.width = 40.0, .height = 40.0, .depth = 10.0});
    const auto live_plate = polysmith::core::compile_bodies(live);
    live = editing.start_sketch_on_plane("ref-plane-xy");
    live = editing.add_sketch_circle(20.0, 20.0, 5.0);
    const std::vector<std::string> live_profiles = last_sketch_profiles(live);
    live = editing.extrude_profiles(live_profiles, 20.0, "cut",
                                    live_plate.bodies[0].id, std::nullopt);
    const FeatureEntry* live_cut = last_extrude(live);
    if (!expect(live_cut != nullptr, "live: the cut exists")) {
      std::cout << "\nFAILURES\n";
      return 1;
    }
    const std::string cut_id = live_cut->id;

    live = editing.update_extrude_depth(cut_id, 200.0);
    live.selected_feature_id = cut_id;  // the panel keeps it selected

    const ViewportState after = polysmith::core::build_viewport_state(
        std::optional<DocumentState>(live));
    expect(after.cut_previews.size() == 1,
           "the overlay survives the depth edit (" +
               std::to_string(after.cut_previews.size()) + ")");
    if (!after.cut_previews.empty()) {
      double edited_z_max = -1e9;
      for (std::size_t i = 2; i < after.cut_previews.front().positions.size();
           i += 3) {
        edited_z_max = std::max(edited_z_max,
                                after.cut_previews.front().positions[i]);
      }
      expect(edited_z_max > 150.0,
             "and it grows with the depth (z_max " +
                 std::to_string(edited_z_max) + ", expected about 200)");
    }
  }

  std::cout << (failures == 0 ? "\nPASS\n" : "\nFAILURES\n");
  return failures == 0 ? 0 : 1;
}
