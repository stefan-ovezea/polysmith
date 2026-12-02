    // A feature that cannot produce geometry must not abort the whole scene:
    // warned-but-invalid parameters (a sketch edit left a degenerate profile)
    // throw out of the shape builders. Skipping keeps every other body alive —
    // but say so, and say WHY: a silently skipped feature is indistinguishable
    // from a missing body, which is how "the extrude did nothing" used to
    // present (a healthy feature in the timeline, no body, nothing in the Logs
    // panel).
    TopoDS_Shape shape;
    try {
      shape = build_feature_shape(feature);
    } catch (const std::exception& error) {
      polysmith::core::log_warn(
          "body_compile", "feature " + feature.id + " (" + feature.kind +
                              ") produced no body: " + error.what());
      continue;
    }
    if (shape.IsNull()) {
      // Only a feature that is SUPPOSED to produce a body is worth a line:
      // sketches, the root and construction geometry are null by definition, and
      // logging them made the panel print two lines per viewport rebuild.
      const std::string& kind = feature.kind;
      const bool expects_body =
          kind == "extrude" || kind == "box" || kind == "cylinder" ||
          kind == "polygon_extrude" || kind == "loft" || kind == "revolve" ||
          kind == "sweep" || kind == "fastener" || kind == "body_copy" ||
          kind == "mesh_import" || kind == "mesh_to_body" ||
          kind == "step_import" || kind == "iges_import" ||
          kind == "plugin";
      if (!expects_body) {
        continue;
      }
      // A boolean-mode extrude (cut / join / intersect) has no body of its own by
      // design — it is consumed into its target — so producing nothing is only
      // normal and needs no line at all. A feature that should have produced a
      // standalone body and did not is a body the user silently loses, which is a
      // warning with the mode and status attached.
      //
      // EXCEPTION: an extrude with no surfaces selected builds nothing whatever
      // its mode. An emptied CUT quietly restores the material it used to remove,
      // which reads as "the body came back" with no explanation - say it, even on
      // a plain reload of a document saved in that state.
      const bool surface_less_extrude =
          kind == "extrude" && feature.extrude_parameters.has_value() &&
          feature.extrude_parameters->profile_ids.empty() &&
          feature.extrude_parameters->profile_kind != "open_chain";
      if (surface_less_extrude) {
        polysmith::core::log_warn(
            "body_compile",
            "feature " + feature.id +
                " (extrude, " + feature.extrude_parameters->mode +
                "): no surfaces selected - nothing was built. Pick surfaces or "
                "delete the feature.");
        continue;
      }
      const bool boolean_extrude =
          kind == "extrude" && feature.extrude_parameters.has_value() &&
          feature.extrude_parameters->mode != "new_body";
      if (boolean_extrude) {
        continue;
      }
      polysmith::core::log_warn(
          "body_compile", "feature " + feature.id + " (" + kind +
                              ", status " + feature.status +
                              ") built no body: its shape is empty");
      continue;
    }

    std::string mode = "new_body";
    if (feature.kind == "extrude" && feature.extrude_parameters.has_value()) {
      mode = feature.extrude_parameters->mode;
    }

    if (mode != "new_body" && !body_order.empty()) {
      // Honor an explicit target_body_id when set and still present in
      // the current body set; otherwise fall back to the most recent
      // body. This keeps boolean ops well-defined even when prior body
      // roots were consumed by a more recent boolean further upstream.
      std::string target_id = body_order.back();
      if (feature.kind == "extrude" &&
          feature.extrude_parameters.has_value() &&
          feature.extrude_parameters->target_body_id.has_value()) {
        const std::string& requested =
            feature.extrude_parameters->target_body_id.value();
        if (body_shapes.find(requested) != body_shapes.end()) {
          target_id = requested;
        }
      }
      const TopoDS_Shape target_shape = body_shapes[target_id];

      TopoDS_Shape combined = target_shape;

      // A boolean whose tool never meets its target used to "succeed": OCCT
      // returns a compound holding both solids, so a prism that missed the body
      // appeared as a floating lump welded into it - reported as "a new body
      // extruded in a wrong position". Nothing is merged in that case, so skip
      // the operation and say why. (The reported lump came from an extrude that
      // had captured the PREVIOUS sketch's plane, so it was built 2 mm off.)
      //
      // A Cut must REMOVE material, so it needs a real volume overlap. A tool
      // that merely touches the body - a cylinder cutting exactly an existing
      // hole of the same radius, which is the "cutting the hole deforms the
      // surface" report - removes nothing and is the degenerate case the kernel
      // handles worst. A Join may legitimately be face-to-face, so touching is
      // enough there.
      const bool overlaps_with_volume =
          shapes_intersect_with_volume(target_shape, shape);
      const bool touches_only =
          shapes_touch_without_volume(target_shape, shape);
      const bool acts_on_target =
          mode == "cut" ? overlaps_with_volume
                        : (overlaps_with_volume || touches_only);
      if (!acts_on_target) {
        polysmith::core::log_warn(
            "body_compile",
            "feature " + feature.id + " (" + feature.kind + "): " + mode +
                " does not reach body '" + target_id +
                "' - nothing was merged. Move the profile onto the body, or use "
                "New Body.");
        continue;
      }

      // When shape is a compound (multi-profile extrusion wraps
      // primary + additional profile prisms together), explode and
      // apply the boolean for each child solid in sequence.  Passing
      // the whole compound to BRepAlgoAPI_Fuse/Cut may only fuse the
      // first child, leaving extra solids as separate bodies.
      if (shape.ShapeType() == TopAbs_COMPOUND) {
        TopExp_Explorer exp(shape, TopAbs_SOLID);
        for (; exp.More(); exp.Next()) {
          try {
            if (mode == "join") {
              BRepAlgoAPI_Fuse fuse_op(combined, exp.Current());
              fuse_op.SimplifyResult();
              combined = fuse_op.Shape();
            } else if (mode == "cut") {
              BRepAlgoAPI_Cut cut_op(combined, exp.Current());
              cut_op.SimplifyResult();
              combined = cut_op.Shape();
            } else if (mode == "intersect") {
              BRepAlgoAPI_Common common_op(combined, exp.Current());
              common_op.SimplifyResult();
              combined = common_op.Shape();
            } else {
              throw std::runtime_error("Unknown extrude mode: " + mode);
            }
          } catch (const std::exception&) {
            // skip failing child — don't lose the accumulated result
          }
        }
      } else {
        // Single-solid path (unchanged logic).
        try {
          if (mode == "join") {
            BRepAlgoAPI_Fuse fuse_op(target_shape, shape);
            fuse_op.SimplifyResult();
            combined = fuse_op.Shape();
          } else if (mode == "cut") {
            BRepAlgoAPI_Cut cut_op(target_shape, shape);
            cut_op.SimplifyResult();
            combined = cut_op.Shape();
          } else if (mode == "intersect") {
            BRepAlgoAPI_Common common_op(target_shape, shape);
            common_op.SimplifyResult();
            combined = common_op.Shape();
          } else {
            throw std::runtime_error("Unknown extrude mode: " + mode);
          }
        } catch (const std::exception&) {
          combined = shape;
        }
      }

      if (combined.IsNull()) {
        // Boolean failure: degrade to an independent body so the user
        // still sees the new geometry.
        body_shapes[feature.id] = shape;
        body_frames[feature.id] = initial_frame_for_feature(feature);
        body_order.push_back(feature.id);
        continue;
      }
      combined = unify_same_domain(combined);

      const bool intersect_as_new_body =
          mode == "intersect" &&
          feature.kind == "extrude" &&
          feature.extrude_parameters.has_value() &&
          feature.extrude_parameters->intersect_result == "new_body";
      if (intersect_as_new_body) {
        body_shapes[feature.id] = combined;
        body_frames[feature.id] = initial_frame_for_feature(feature);
        body_order.push_back(feature.id);
        result.consumed_feature_ids.insert(feature.id);
        continue;
      }

      body_shapes[target_id] = combined;
      // A boolean op replaced the body's topology, so any stale
      // pending-fillet pick shape no longer reflects what the user is
      // looking at. Clear it so edge picks resolve against the current
      // body shape from here on.
      body_pick_shapes.erase(target_id);
      result.consumed_feature_ids.insert(feature.id);
      result.consumed_feature_ids.insert(target_id);
      // The combined body is now the most recent body for the purpose
      // of "most recent" fallbacks downstream — bring its id to the
      // back of body_order if it's not already there.
      if (!body_order.empty() && body_order.back() != target_id) {
        for (auto it = body_order.begin(); it != body_order.end(); ++it) {
          if (*it == target_id) {
            body_order.erase(it);
            break;
          }
        }
        body_order.push_back(target_id);
      }
    } else {
      TopoDS_Shape final_shape = shape;
      if (final_shape.ShapeType() == TopAbs_COMPOUND) {
        // When shape is a compound (multi-profile or additional-profile
        // extrusion), fuse the children together into one solid so the
        // viewport, selection system, and downstream consumers see one
        // body instead of separate selectable prisms.
        TopExp_Explorer exp(final_shape, TopAbs_SOLID);
        if (exp.More()) {
          TopoDS_Shape fused = exp.Current();
          exp.Next();
          for (; exp.More(); exp.Next()) {
            try {
              BRepAlgoAPI_Fuse fuse_op(fused, exp.Current());
              fuse_op.SimplifyResult();
              TopoDS_Shape result = fuse_op.Shape();
              if (!result.IsNull()) {
                fused = result;
              }
            } catch (const std::exception&) {
              // keep the accumulated result, skip the failing child
            }
          }
          if (!fused.IsNull()) {
            final_shape = unify_same_domain(fused);
          }
        }
      }
      body_shapes[feature.id] = final_shape;
      body_frames[feature.id] = initial_frame_for_feature(feature);
      body_order.push_back(feature.id);
    }
  }
