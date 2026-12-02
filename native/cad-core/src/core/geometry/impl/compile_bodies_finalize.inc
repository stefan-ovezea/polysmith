  for (const auto& body_id : body_order) {
    CompiledBody body{};
    body.id = body_id;
    body.shape = body_shapes[body_id];
    const auto frame_it = body_frames.find(body_id);
    body.local_frame = frame_it != body_frames.end()
                           ? frame_it->second
                           : default_body_local_frame();
    const auto pick_it = body_pick_shapes.find(body_id);
    if (pick_it != body_pick_shapes.end()) {
      body.pick_shape = pick_it->second;
    }
    result.bodies.push_back(body);
  }

  if (!any_boolean || !include_meshes) {
    return result;
  }

  // Tessellate every body — including independent ones — so the viewport
  // can render them all consistently when at least one boolean op is in
  // play. (Mixing legacy primitives and meshes for the same scene is
  // jarring, and the cost is dominated by the boolean op anyway.)
  // Meshes built so far, by body id: a converted mesh body falls back to its
  // source mesh when the mesher cannot triangulate the converted solid.
  std::unordered_map<std::string, std::size_t> mesh_index_by_body;
  for (const auto& body : result.bodies) {
    BodyMesh mesh{};
    mesh.body_id = body.id;
    bool tessellation_failed = false;
    std::string tessellation_error;
    try {
      tessellate_shape(body.shape, mesh);
    } catch (const std::exception& error) {
      // Skip the failing body rather than aborting the whole viewport
      // build; users will see other bodies render correctly. Say so,
      // though: a body that loses its surface with no trace is
      // indistinguishable from a modelling bug.
      tessellation_failed = true;
      tessellation_error = error.what();
      mesh.vertices.clear();
      mesh.indices.clear();
      mesh.normals.clear();
    }
    if (mesh.vertices.empty() || mesh.indices.empty()) {
      // Recovery for a conversion: the converted solid is the source mesh's
      // geometry, so the source's triangles are the correct surface for it.
      const auto feature_it = std::find_if(
          document.feature_history.begin(), document.feature_history.end(),
          [&](const FeatureEntry& feature) { return feature.id == body.id; });
      if (feature_it != document.feature_history.end() &&
          feature_it->kind == "mesh_to_body" &&
          feature_it->mesh_to_body_parameters.has_value()) {
        const std::string& source_id =
            feature_it->mesh_to_body_parameters->source_body_id;
        const auto source_mesh = mesh_index_by_body.find(source_id);
        if (source_mesh != mesh_index_by_body.end()) {
          const BodyMesh& donor = result.meshes[source_mesh->second];
          mesh.vertices = donor.vertices;
          mesh.indices = donor.indices;
          mesh.normals = donor.normals;
          mesh.vertex_faces = donor.vertex_faces;
          mesh.body_id = body.id;
          log_info("body_compile",
                   "Converted body '" + body.id +
                       "' reuses the mesh of its source '" + source_id +
                       "' (" + std::to_string(donor.indices.size() / 3) +
                       " triangles) because tessellating the converted solid " +
                       (tessellation_failed ? "failed: " + tessellation_error
                                            : "produced no triangles"));
        }
      }
    }
    if (!mesh.vertices.empty() && !mesh.indices.empty()) {
      mesh_index_by_body.emplace(body.id, result.meshes.size());
      result.meshes.push_back(std::move(mesh));
      // Once a mesh exists for this body, suppress the legacy primitive
      // for its root feature so we don't double-render.
      result.consumed_feature_ids.insert(body.id);
    } else {
      log_warn("body_compile",
               "Body '" + body.id + "' has no surface: " +
                   (tessellation_failed
                        ? "tessellation failed: " + tessellation_error
                        : "tessellation produced no triangles"));
    }
  }

  return result;
