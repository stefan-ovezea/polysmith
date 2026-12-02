DocumentState DocumentManager::update_extrude_depth(
    const std::string& feature_id, double depth) {
  require_document();
  if (depth == 0.0) {
    return document_.value();
  }

  const auto feature_it = std::find_if(
      document_->feature_history.begin(),
      document_->feature_history.end(),
      [&](const FeatureEntry& feature) { return feature.id == feature_id; });

  if (feature_it == document_->feature_history.end()) {
    throw std::runtime_error("Feature not found: " + feature_id);
  }

  // No push here — the extrude panel session follows the create/update/
  // confirm triangle (D5): extrude_profiles pushed ONE entry when the
  // preview was created, every live update mutates silently, and
  // Cancel is a single undo.  Pushing per tick used to pollute the
  // undo stack with one step per keystroke (×N for multi-profile
  // groups) and destroyed the redo branch on every scrub.
  polysmith::core::update_extrude_depth(*feature_it, depth);
  if (feature_it->extrude_parameters.has_value()) {
    auto& parameters = feature_it->extrude_parameters.value();
    // A depth edit changes the DISTANCE, not the Extent. This used to force
    // "one_side" and drop side2, so editing the value during a preview silently
    // converted a symmetric or two-sided extrude back to one side - and the
    // re-edited feature then showed one side ("updating the value for dimension
    // changes the symmetric to one side in the background").
    parameters.side1.extent_type = "distance";
    parameters.side1.distance = std::abs(depth);
    if (parameters.extent_mode == "symmetric") {
      // Symmetric means one distance shared by both halves.
      parameters.side2 = parameters.side1;
    } else if (parameters.extent_mode == "one_side") {
      parameters.side2 = std::nullopt;
    }
    normalize_extrude_parameters(*document_, parameters);
    apply_extrude_parameters_with_preview_validation(*feature_it, parameters);
  }
  bump_geometry_revision();
  return document_.value();
}

DocumentState DocumentManager::update_extrude_mode(
    const std::string& feature_id, const std::string& mode) {
  require_document();

  if (mode != "new_body" && mode != "join" && mode != "cut" &&
      mode != "intersect") {
    throw std::runtime_error("Unsupported extrude mode: " + mode);
  }

  const auto feature_it = std::find_if(
      document_->feature_history.begin(),
      document_->feature_history.end(),
      [&](const FeatureEntry& feature) { return feature.id == feature_id; });

  if (feature_it == document_->feature_history.end()) {
    throw std::runtime_error("Feature not found: " + feature_id);
  }

  if (feature_it->kind != "extrude" ||
      !feature_it->extrude_parameters.has_value()) {
    throw std::runtime_error(
        "update_extrude_mode requires an extrude feature: " + feature_id);
  }

  // Preview-session update: no push, no redo-clear (D5 — the panel's
  // create already pushed one entry).
  feature_it->extrude_parameters->mode = mode;
  feature_it->extrude_parameters->operation = mode;
  // The user picked this operation explicitly: a targetless Join keeps its
  // fallback (the most recent body) instead of becoming a new body.
  normalize_extrude_operation_mode(feature_it->extrude_parameters.value(),
                                   /*keep_untargeted_join=*/true);
  normalize_extrude_parameters(*document_, feature_it->extrude_parameters.value());
  apply_extrude_parameters_with_preview_validation(
      *feature_it, feature_it->extrude_parameters.value());
  if (feature_it->name == "Extrude" || feature_it->name == "Body") {
    feature_it->name = mode == "new_body" ? "Body" : "Extrude";
  }
  bump_geometry_revision();
  return document_.value();
}

DocumentState DocumentManager::update_extrude_target_body(
    const std::string& feature_id,
    const std::optional<std::string>& target_body_id) {
  require_document();

  const auto feature_it = std::find_if(
      document_->feature_history.begin(),
      document_->feature_history.end(),
      [&](const FeatureEntry& feature) { return feature.id == feature_id; });

  if (feature_it == document_->feature_history.end()) {
    throw std::runtime_error("Feature not found: " + feature_id);
  }

  if (feature_it->kind != "extrude" ||
      !feature_it->extrude_parameters.has_value()) {
    throw std::runtime_error(
        "update_extrude_target_body requires an extrude feature: " +
        feature_id);
  }

  // Target ids that point at the extrude itself (or at a feature that
  // does not exist) are silently coerced to nullopt so the body compiler
  // simply falls back to "most recent body".
  std::optional<std::string> resolved = target_body_id;
  if (resolved.has_value()) {
    if (resolved.value() == feature_id) {
      resolved = std::nullopt;
    } else {
      bool exists = false;
      for (const auto& other : document_->feature_history) {
        if (other.id == resolved.value()) {
          exists = true;
          break;
        }
      }
      if (!exists) {
        resolved = std::nullopt;
      }
    }
  }

  // Preview-session update: no push, no redo-clear (D5).
  feature_it->extrude_parameters->target_body_id = resolved;
  // Clearing the target ("Most recent body") must not turn a chosen Join back
  // into a new body.
  normalize_extrude_operation_mode(feature_it->extrude_parameters.value(),
                                   /*keep_untargeted_join=*/true);
  normalize_extrude_parameters(*document_, feature_it->extrude_parameters.value());
  apply_extrude_parameters_with_preview_validation(
      *feature_it, feature_it->extrude_parameters.value());
  bump_geometry_revision();
  return document_.value();
}

DocumentState DocumentManager::update_extrude_parameters(
    const std::string& feature_id,
    const ExtrudeFeatureParameters& parameters) {
  require_document();

  const auto feature_it = std::find_if(
      document_->feature_history.begin(),
      document_->feature_history.end(),
      [&](const FeatureEntry& feature) { return feature.id == feature_id; });

  if (feature_it == document_->feature_history.end()) {
    throw std::runtime_error("Feature not found: " + feature_id);
  }
  if (feature_it->kind != "extrude" ||
      !feature_it->extrude_parameters.has_value()) {
    throw std::runtime_error(
        "update_extrude_parameters requires an extrude feature: " + feature_id);
  }

  ExtrudeFeatureParameters next = parameters;
  preserve_extrude_source_geometry(next, feature_it->extrude_parameters.value());
  // The payload strips the derived profile geometry, so a UI round-trip (the
  // extrude panel's cancel restoring its snapshot, say) arrives with empty
  // profile_points/boundary_edges. Rebuild them from the profile ids rather
  // than rejecting the update; falls back to whatever was already stored when
  // the sketch or the profiles no longer resolve.
  refresh_extrude_profile_geometry(*document_, next);
  if (next.depth == 0.0 || next.side1.distance == 0.0 ||
      (next.side2.has_value() && next.side2->distance == 0.0)) {
    return document_.value();
  }
  normalize_extrude_operation_mode(next, /*keep_untargeted_join=*/true);
  normalize_extrude_parameters(*document_, next);

  // Preview-session update: no push, no redo-clear (D5).
  apply_extrude_parameters_with_preview_validation(*feature_it, next);
  if (feature_it->name == "Extrude" || feature_it->name == "Body") {
    feature_it->name = next.mode == "new_body" ? "Body" : "Extrude";
  }
  bump_geometry_revision();
  return document_.value();
}
