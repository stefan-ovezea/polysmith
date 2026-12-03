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

    // To Object on a face that is not planar: the side was run past the body, so
    // end it on the face's surface here, where the document is at hand to
    // resolve the face. One trim per extrude - two would each keep the piece on
    // their own side of the same solid and could not both be right.
    if (feature.kind == "extrude" && feature.extrude_parameters.has_value()) {
      const auto& extrude = feature.extrude_parameters.value();
      const bool side1_trims = !extrude.side1.trim_face_id.empty();
      const bool side2_trims =
          extrude.side2.has_value() && !extrude.side2->trim_face_id.empty();
      if (side1_trims && side2_trims) {
        polysmith::core::log_warn(
            "body_compile",
            "feature " + feature.id +
                " (extrude): both sides cannot end on a curved face - only one "
                "side can be trimmed at a surface. The solid was not built.");
        continue;
      }
      if (side1_trims || side2_trims) {
        const auto& side = side1_trims ? extrude.side1 : extrude.side2.value();
        const double side_sign = extrude.depth < 0.0 ? -1.0 : 1.0;
        // Resolve the face against the body as it stands in THIS compile. The
        // document-level resolver would recompile, and we are inside that
        // compile: it recursed until the stack ran out.
        auto face_of = [&](const std::string& face_id)
            -> std::optional<TopoDS_Face> {
          const auto separator = face_id.find(":face:");
          if (separator == std::string::npos) {
            return std::nullopt;
          }
          const std::string owner = face_id.substr(0, separator);
          int index = -1;
          try {
            index = std::stoi(face_id.substr(separator + 6));
          } catch (const std::exception&) {
            return std::nullopt;
          }
          const auto body_it = body_shapes.find(owner);
          if (body_it == body_shapes.end() || body_it->second.IsNull() ||
              index < 0) {
            return std::nullopt;
          }
          NCollection_IndexedMap<TopoDS_Shape, TopTools_ShapeMapHasher> faces;
          TopExp::MapShapes(body_it->second, TopAbs_FACE, faces);
          if (index + 1 > faces.Extent()) {
            return std::nullopt;
          }
          return TopoDS::Face(faces(index + 1));
        };
        const auto trim_face = face_of(side.trim_face_id);
        if (!trim_face.has_value()) {
          polysmith::core::log_warn(
              "body_compile",
              "feature " + feature.id +
                  " (extrude, to_object): the To Object face no longer resolves "
                  "on its body - the solid was not built.");
          continue;
        }
        try {
          shape = polysmith::core::trim_prism_at_face_surface(
              trim_face.value(), shape,
              polysmith::core::extrude_plane_origin(extrude),
              polysmith::core::extrude_normal_vector(
                  extrude, side1_trims ? side_sign : -side_sign));
        } catch (const std::exception& error) {
          polysmith::core::log_warn(
              "body_compile", "feature " + feature.id +
                                  " (extrude, to_object): " + error.what());
          continue;
        }
      }
    }

    std::string mode = "new_body";    if (feature.kind == "extrude" && feature.extrude_parameters.has_value()) {
      mode = feature.extrude_parameters->mode;
    }

    if (mode != "new_body" && !body_order.empty()) {
      // Which bodies the boolean acts on.
      //
      // An explicit list (`target_body_ids`) applies the boolean to each of them
      // in turn, so one cut can go through an assembly's parts - SolidCraft's
      // `targets`. Otherwise an explicit `target_body_id`, otherwise the most
      // recent body (the panel's "Most recent body" row), which keeps boolean ops
      // well-defined even when prior body roots were consumed further upstream.
      std::vector<std::string> targets;
      if (mode == "cut" && feature.kind == "extrude" &&
          feature.extrude_parameters.has_value() &&
          feature.extrude_parameters->target_all_bodies) {
        // Every body, for a cut through an assembly: SolidCraft's "empty targets
        // means all bodies", made explicit here so an empty list keeps meaning
        // "the most recent body" for the designs that already rely on it.
        for (const auto& body_id : body_order) {
          if (body_shapes.find(body_id) != body_shapes.end()) {
            targets.push_back(body_id);
          }
        }
      }
      if (targets.empty() && feature.kind == "extrude" &&
          feature.extrude_parameters.has_value()) {
        for (const auto& requested :
             feature.extrude_parameters->target_body_ids) {
          if (body_shapes.find(requested) != body_shapes.end()) {
            targets.push_back(requested);
          }
        }
      }
      if (targets.empty()) {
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
        targets.push_back(target_id);
      }

      // Each target is its own boolean: one target that refuses does not stop
      // the others, which is what a cut through several parts needs.
      for (const std::string& target_id : targets) {
      const TopoDS_Shape target_shape = body_shapes[target_id];
      if (target_shape.IsNull()) {
        polysmith::core::log_warn(
            "body_compile",
            "feature " + feature.id + " (" + feature.kind + "): " + mode +
                " has no body to act on - body '" + target_id + "' is empty.");
        continue;
      }

      // Apply the boolean first, and judge it afterwards.
      //
      // A Cut needs no pre-flight test: a cut where there is no material is not
      // an error, it is a cut that removes nothing, and a Join may legitimately
      // be face-to-face. What must never happen is a tool that misses the body
      // being welded in as a floating lump - "a new body extruded in a wrong
      // position" - and that is a fact about the RESULT, not a guess that can be
      // made beforehand.
      //
      // The pre-flight gate this replaces asked a Common whether the tool
      // overlapped "with volume", and when that Common produced no solid it fell
      // back to comparing bounding-box overlap, which is true for any two shapes
      // whose boxes meet. It therefore reported an overlap for a cylinder
      // cutting a bore of exactly its own radius - the case in
      // wiki/Implementation-Log.md that returned the body unchanged - so it
      // neither caught the lump it was written for nor let that cut through.
      TopoDS_Shape combined = target_shape;

      // One tool solid at a time. A multi-profile extrusion wraps its prisms in
      // a compound: passing the whole compound to Fuse/Cut may only take the
      // first child and leave the rest as separate bodies. A single-solid tool
      // is the same loop with one child, so both paths now behave identically -
      // the single-solid path used to apply to `target_shape` instead of the
      // accumulated result, and to replace the body with the TOOL when the
      // operation threw.
      auto apply_tool = [&](const TopoDS_Shape& tool) -> bool {
        try {
          std::unique_ptr<BRepAlgoAPI_BooleanOperation> operation;
          if (mode == "join") {
            operation = std::make_unique<BRepAlgoAPI_Fuse>(combined, tool);
          } else if (mode == "cut") {
            operation = std::make_unique<BRepAlgoAPI_Cut>(combined, tool);
          } else if (mode == "intersect") {
            operation = std::make_unique<BRepAlgoAPI_Common>(combined, tool);
          } else {
            polysmith::core::log_error(
                "body_compile",
                "feature " + feature.id + " (" + feature.kind +
                    "): unknown boolean mode '" + mode + "'");
            return false;
          }
          operation->Build();
          if (!operation->IsDone()) {
            return false;
          }
          operation->SimplifyResult();
          const TopoDS_Shape next = operation->Shape();
          if (next.IsNull()) {
            return false;
          }
          combined = next;
          return true;
        } catch (const std::exception&) {
          return false;
        }
      };

      int tools_applied = 0;
      int tools_failed = 0;
      auto apply_and_count = [&](const TopoDS_Shape& tool) {
        if (apply_tool(tool)) {
          ++tools_applied;
        } else {
          ++tools_failed;
        }
      };
      if (shape.ShapeType() == TopAbs_COMPOUND) {
        for (TopExp_Explorer tool(shape, TopAbs_SOLID); tool.More();
             tool.Next()) {
          apply_and_count(tool.Current());
        }
        if (tools_applied + tools_failed == 0) {
          // A compound that carries no solid: the whole thing is the tool.
          apply_and_count(shape);
        }
      } else {
        apply_and_count(shape);
      }

      if (tools_applied == 0) {
        // Nothing ran. A Cut must never turn the part into the tool, so the body
        // is left exactly as it was; a Join still shows the prism it could not
        // merge, so the geometry the user built is not silently lost.
        polysmith::core::log_warn(
            "body_compile",
            "feature " + feature.id + " (" + feature.kind + "): " + mode +
                " failed on body '" + target_id +
                "' - the body is unchanged. The tool and the body may not meet, "
                "or the kernel refused the operation.");
        if (mode != "cut" && mode != "intersect") {
          body_shapes[feature.id] = shape;
          body_frames[feature.id] = initial_frame_for_feature(feature);
          body_order.push_back(feature.id);
        }
        continue;
      }
      if (tools_failed > 0) {
        polysmith::core::log_warn(
            "body_compile",
            "feature " + feature.id + " (" + feature.kind + "): " + mode +
                " skipped " + std::to_string(tools_failed) + " of the tool's " +
                std::to_string(tools_applied + tools_failed) +
                " solids on body '" + target_id + "'.");
      }

      combined = unify_same_domain(combined);

      // What the boolean actually did - read from the result.
      if (mode == "cut" && boolean_solid_count(combined) == 0) {
        // The cut took the whole body. A body cut away is gone: it does not
        // stay in the list as an empty shell, where it would show as a body with
        // nothing in it and take its face and edge ids with it.
        //
        // Accept that only when the tool could have covered the body. A boolean
        // that loses a body it could not possibly have covered is a kernel
        // failure, and deleting the user's part for it is the worst outcome
        // available here - keep the body and say so instead.
        if (!boolean_tools_may_cover(target_shape, shape)) {
          polysmith::core::log_warn(
              "body_compile",
              "feature " + feature.id +
                  " (extrude, cut): the cut failed - it would remove all of body "
                  "'" + target_id + "', which the tool does not cover. The body "
                  "is kept as it was.");
          continue;
        }
        const auto it = std::find(body_order.begin(), body_order.end(), target_id);
        if (it != body_order.end()) {
          body_order.erase(it);
        }
        body_shapes.erase(target_id);
        body_pick_shapes.erase(target_id);
        // The body's root primitive must not be drawn by the legacy path now
        // that no body carries it.
        result.consumed_feature_ids.insert(feature.id);
        result.consumed_feature_ids.insert(target_id);
        polysmith::core::log_info(
            "body_compile",
            "feature " + feature.id + " (extrude, cut): removed all of body '" +
                target_id + "', which is gone.");
        continue;
      }
      if (mode == "cut" && !boolean_changed_volume(target_shape, combined)) {
        // Not an error: cutting where there is no material is allowed, it just
        // removes nothing. Say so and leave the body alone, so its topology (and
        // every face and edge id bound to it) is not rebuilt for no reason.
        polysmith::core::log_warn(
            "body_compile",
            "feature " + feature.id +
                " (extrude, cut): removes no material from body '" + target_id +
                "', so the body is unchanged. Check that the profile lies over "
                "the material, and the cut's direction and depth.");
        continue;
      }
      if (mode == "join" && boolean_solid_count(combined) >
                                boolean_solid_count(target_shape)) {
        // The join added a solid instead of merging into one: the tool never
        // met the body. Keep the message the lump reports were filed under.
        //
        // `touching: one_body` is the other answer to that same fact - keep
        // every piece in one body rather than refuse it (SolidCraft's
        // `touching`). The body then holds both solids, which is what the user
        // asked for by setting it.
        const bool keep_pieces =
            feature.kind == "extrude" &&
            feature.extrude_parameters.has_value() &&
            feature.extrude_parameters->touching == "one_body";
        if (!keep_pieces) {
          polysmith::core::log_warn(
              "body_compile",
              "feature " + feature.id + " (" + feature.kind +
                  "): join does not reach body '" + target_id +
                  "' - nothing was merged. Move the profile onto the body, use "
                  "New Body, or set touching to one_body.");
          continue;
        }
      }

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
        // One result body: a second target would only overwrite it, so this
        // mode keeps the first target, as it did before targets could be many.
        break;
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
      }  // for each target body
    } else if (mode == "cut" || mode == "intersect") {
      // A cut or intersect with no body left to act on - every target consumed
      // by an earlier cut. It must not slip into the "new body" branch below and
      // reappear as the tool. A targetless JOIN is different: by rule it joins
      // the body it meets, and with no body at all it becomes one.
      polysmith::core::log_warn(
          "body_compile",
          "feature " + feature.id + " (" + feature.kind + "): " + mode +
              " has no body to act on - nothing was built.");
      continue;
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
