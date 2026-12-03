DocumentState DocumentManager::extrude_profile(
    const std::string& profile_id,
    double depth,
    const std::string& mode,
    const std::optional<std::string>& target_body_id,
    const std::optional<ExtrudeFeatureParameters>& parameters) {
  return extrude_profiles({profile_id}, depth, mode, target_body_id, parameters);
}

DocumentState DocumentManager::extrude_profiles(
    const std::vector<std::string>& profile_ids,
    double depth,
    const std::string& requested_mode,
    const std::optional<std::string>& target_body_id,
    const std::optional<ExtrudeFeatureParameters>& parameters) {
  require_document();
  // "auto" means "decide from the geometry": it is the automatic path, which is
  // the empty mode.
  const std::string mode = normalize_extrude_mode_name(requested_mode);
  if (profile_ids.empty()) {
    throw std::runtime_error("No sketch profiles selected");
  }

  // Extrusion runs on any sketch profile in the document, even if its parent
  // sketch is finished (i.e. not the active sketch).
  const auto feature_it = find_sketch_feature_owning_profile(
      document_->feature_history, profile_ids.front());

  if (feature_it == document_->feature_history.end()) {
    throw std::runtime_error("Sketch profile not found: " + profile_ids.front());
  }

  // A broken sketch would compile to NO body (the compiler skips
  // flagged features) — refusing here with the sketch's own warning
  // beats a silently missing surface. Fix the sketch (redefine its
  // plane, or heal its projections) and extrude again.
  if (feature_it->dependency_broken) {
    throw std::runtime_error(
        "The sketch is flagged as broken" +
        (feature_it->dependency_warning.empty()
             ? std::string{"."}
             : std::string{" — "} + feature_it->dependency_warning) +
        " Fix the sketch before extruding.");
  }

  const auto& sketch = feature_it->sketch_parameters.value();
  std::vector<SketchProfileRegion> selected_profiles;
  for (const auto& profile_id : profile_ids) {
    const auto owner_it = find_sketch_feature_owning_profile(
        document_->feature_history, profile_id);
    if (owner_it == document_->feature_history.end() ||
        owner_it->id != feature_it->id) {
      throw std::runtime_error(
          "Selected profiles must belong to the same sketch plane");
    }
    // A stored id can predate an edit that rewrote the region's id, so resolve it
    // against the live set; the extrude then records the id the region has now.
    const SketchProfileRegion* profile_it = resolve_sketch_profile(
        sketch.profiles, profile_id);
    if (profile_it == nullptr) {
      throw std::runtime_error("Sketch profile not found: " + profile_id);
    }
    selected_profiles.push_back(*profile_it);
  }

  // A boolean extrude (join / cut / intersect) needs a SOLID target. A
  // `mesh_import` body is a shell of triangles: OCCT cannot fuse into it, and
  // the compiler's "degrade to an independent body" fallback then left a third,
  // unjoined body sitting on top of both — reported as "I just plugged one hole
  // but now it is plugged on both". Refuse before anything is created, naming
  // the body, so the user targets the converted body instead.
  if (!mode.empty() && mode != "new_body" && target_body_id.has_value()) {
    const auto target_it = std::find_if(
        document_->feature_history.begin(), document_->feature_history.end(),
        [&](const FeatureEntry& feature) {
          return feature.id == target_body_id.value();
        });
    if (target_it != document_->feature_history.end() &&
        target_it->kind == "mesh_import") {
      throw std::runtime_error(
          "Mesh body '" +
          (target_it->name.empty() ? target_body_id.value() : target_it->name) +
          "' is a surface, not a solid: it cannot be joined, cut or "
          "intersected. Convert it to a body first (Convert Mesh) and target "
          "that, or choose New Body.");
    }
  }

  const bool automatic_mode = mode.empty();
  // One shared rule with the live re-bind path, so picking surfaces before or
  // after arming Extrude builds the same model (see extrude_profile_groups).
  std::vector<std::vector<SketchProfileRegion>> profile_groups =
      extrude_profile_groups(selected_profiles, mode, target_body_id);

  std::vector<ExtrudeFeatureParameters> extrude_parameter_groups;
  extrude_parameter_groups.reserve(profile_groups.size());
  for (const auto& group : profile_groups) {
    std::optional<ExtrudeFeatureParameters> extrude_parameters =
        make_extrude_parameters_for_profiles(*feature_it, group, depth);
    if (!extrude_parameters.has_value()) {
      throw std::runtime_error("Sketch profile not found");
    }
    if (parameters.has_value()) {
      const auto source = *extrude_parameters;
      *extrude_parameters = parameters.value();
      preserve_extrude_source_geometry(*extrude_parameters, source);
    }
    extrude_parameters->depth = depth;
    extrude_parameters->side1.distance = std::abs(depth);
    extrude_parameters->target_body_id = target_body_id;
    if (automatic_mode) {
      apply_automatic_extrude_mode(*document_,
                                   extrude_parameters.value(),
                                   group.size() > 1);
    } else {
      // An untargeted Join means "join the body this solid meets" - the panel's
      // target row says exactly that ("Most recent body"). Resolve that body
      // here so the join keeps its mode: without it the prism landed BESIDE the
      // body ("the extrusion creates separate body instead of Join").
      //
      // Only a solid that meets nothing is the profile-merge form - several
      // touching profiles becoming one body - which stays mode "new_body" with
      // operation "join"; the multi-profile suites pin that.
      if (mode == "join" && !target_body_id.has_value()) {
        std::optional<std::string> resolved = find_touching_body_for_extrude(
            *document_, extrude_parameters.value());
        if (!resolved.has_value()) {
          resolved = find_intersecting_body_for_extrude(
              *document_, extrude_parameters.value());
        }
        extrude_parameters->target_body_id = resolved;
      }
      const bool split_join_without_target =
          mode == "join" && !extrude_parameters->target_body_id.has_value();
      extrude_parameters->mode = split_join_without_target ? "new_body" : mode;
      if (extrude_parameters->operation == "new_body" &&
          mode != "new_body") {
        extrude_parameters->operation = mode;
      }
      normalize_extrude_operation_mode(extrude_parameters.value(),
                                       !split_join_without_target);
    }
    normalize_extrude_parameters(*document_, extrude_parameters.value());
    extrude_parameter_groups.push_back(extrude_parameters.value());
  }

  push_undo_state();
  clear_redo_stack();
  const size_t first_new_feature = document_->feature_history.size();
  for (const auto& extrude_parameters : extrude_parameter_groups) {
    document_->feature_history.push_back(
        create_extrude_feature(next_feature_id_++, extrude_parameters));
  }
  // One gesture, one timeline operation. A multi-surface extrude makes one
  // feature (and therefore one body) per disconnected group, which used to
  // read as N unrelated operations the user could not connect to the single
  // Extrude they performed. Stamping them with a shared id lets the timeline
  // show ONE block — "Extrude · ×4" — while each body keeps its own feature
  // (and so its own fillet/CAM/face targets). The first member's id names the
  // group: no extra counter, and deleting a member leaves the rest grouped.
  if (document_->feature_history.size() > first_new_feature) {
    const std::string operation_id =
        document_->feature_history[first_new_feature].id;
    for (size_t i = first_new_feature; i < document_->feature_history.size();
         ++i) {
      document_->feature_history[i].operation_id = operation_id;
    }
    // New geometry must be visible. Creation appends at the END of the history,
    // so with the timeline rolled back the new feature sits BEYOND
    // `timeline_cursor`; compile_bodies stops at the cursor, so the feature
    // shows in the timeline, reports healthy, and produces no body at all —
    // and the cursor never recovers, because every later edit session records
    // "the cursor is set" and leaves it alone. Measured on the reporter's file:
    // cursor 2, three features, the third body missing. The marker moves to the
    // end, as Fusion's does when a feature is created while rolled back.
    document_->timeline_cursor = std::nullopt;
  }
  document_->selected_feature_id = document_->feature_history.back().id;
  document_->selected_reference_id = std::nullopt;
  document_->active_sketch_plane_id = std::nullopt;
  document_->active_sketch_feature_id = std::nullopt;
  document_->active_sketch_tool = std::nullopt;
  document_->selected_sketch_vertex_id = std::nullopt;
  document_->selected_sketch_entity_id = std::nullopt;
  document_->selected_sketch_dimension_id = std::nullopt;
  document_->selected_sketch_profile_id = std::nullopt;
  // Keep selected_sketch_profile_ids: the interactive extrude panel uses it to
  // toggle surfaces Fusion-style (click a selected face to deselect just that
  // one). Clearing it here left the document selection empty while the panel
  // still showed N selected, so the first toggle re-added a single surface and
  // looked like it deselected everything.
  document_->selected_sketch_entity_ids.clear();
  document_->selected_sketch_vertex_ids.clear();
  document_->selected_sketch_text_id = std::nullopt;
  document_->selected_face_id = std::nullopt;
  document_->selected_edge_ids.clear();
  document_->selected_vertex_ids.clear();
  bump_geometry_revision();
  return document_.value();
}
