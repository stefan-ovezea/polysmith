      {"extrude_parameters",
       feature.extrude_parameters.has_value()
           ? json{
                 {"sketch_feature_id",
                  feature.extrude_parameters->sketch_feature_id},
                 {"profile_id", feature.extrude_parameters->profile_id},
                 {"profile_ids",
                  [&feature]() {
                    json ids = json::array();
                    for (const auto& id : feature.extrude_parameters->profile_ids) {
                      ids.push_back(id);
                    }
                    return ids;
                  }()},
                 {"open_entity_ids",
                  [&feature]() {
                    json ids = json::array();
                    for (const auto& id :
                         feature.extrude_parameters->open_entity_ids) {
                      ids.push_back(id);
                    }
                    return ids;
                  }()},
                 {"plane_id", feature.extrude_parameters->plane_id},
                 {"plane_frame",
                  feature.extrude_parameters->plane_frame.has_value()
                      ? json{
                            {"origin",
                             {
                                 {"x", feature.extrude_parameters->plane_frame->origin_x},
                                 {"y", feature.extrude_parameters->plane_frame->origin_y},
                                 {"z", feature.extrude_parameters->plane_frame->origin_z},
                             }},
                            {"x_axis",
                             {
                                 {"x", feature.extrude_parameters->plane_frame->x_axis_x},
                                 {"y", feature.extrude_parameters->plane_frame->x_axis_y},
                                 {"z", feature.extrude_parameters->plane_frame->x_axis_z},
                             }},
                            {"y_axis",
                             {
                                 {"x", feature.extrude_parameters->plane_frame->y_axis_x},
                                 {"y", feature.extrude_parameters->plane_frame->y_axis_y},
                                 {"z", feature.extrude_parameters->plane_frame->y_axis_z},
                             }},
                            {"normal",
                             {
                                 {"x", feature.extrude_parameters->plane_frame->normal_x},
                                 {"y", feature.extrude_parameters->plane_frame->normal_y},
                                 {"z", feature.extrude_parameters->plane_frame->normal_z},
                             }},
                        }
                      : json(nullptr)},
                  {"sketch_edge_ids",
                   [&feature]() {
                     json ids = json::array();
                     for (const auto& id :
                          feature.extrude_parameters->sketch_edge_ids) {
                       ids.push_back(id);
                     }
                     return ids;
                   }()},
                  {"sketch_lines",
                   [&feature, include_opaque]() {
                     json lines = json::array();
                    // Profile snapshot: derived from the sketch this
                    // feature names, kept in saves so a reload can
                    // re-resolve profile references. Not on the wire.
                    if (!include_opaque) {
                      return lines;
                    }
                     for (const auto& line :
                          feature.extrude_parameters->sketch_lines) {
                       lines.push_back({
                           {"line_id", line.id},
                           {"start_x", line.start_x},
                           {"start_y", line.start_y},
                           {"end_x", line.end_x},
                           {"end_y", line.end_y},
                           {"start_vertex_id", line.start_vertex_id},
                           {"end_vertex_id", line.end_vertex_id},
                           {"is_construction", line.is_construction},
                           {"constraint", line.constraint},
                       });
                     }
                     return lines;
                   }()},
                  {"sketch_arcs",
                   [&feature, include_opaque]() {
                     json arcs = json::array();
                    // Profile snapshot: derived from the sketch this
                    // feature names, kept in saves so a reload can
                    // re-resolve profile references. Not on the wire.
                    if (!include_opaque) {
                      return arcs;
                    }
                     for (const auto& arc :
                          feature.extrude_parameters->sketch_arcs) {
                       arcs.push_back({
                           {"arc_id", arc.id},
                           {"center_x", arc.center_x},
                           {"center_y", arc.center_y},
                           {"start_x", arc.start_x},
                           {"start_y", arc.start_y},
                           {"end_x", arc.end_x},
                           {"end_y", arc.end_y},
                           {"radius", arc.radius},
                           {"ccw", arc.ccw},
                           {"is_construction", arc.is_construction},
                       });
                     }
                     return arcs;
                   }()},
                  {"sketch_circles",
                   [&feature, include_opaque]() {
                     json circles = json::array();
                    // Profile snapshot: derived from the sketch this
                    // feature names, kept in saves so a reload can
                    // re-resolve profile references. Not on the wire.
                    if (!include_opaque) {
                      return circles;
                    }
                     for (const auto& circ :
                          feature.extrude_parameters->sketch_circles) {
                       circles.push_back({
                           {"circle_id", circ.id},
                           {"center_x", circ.center_x},
                           {"center_y", circ.center_y},
                           {"radius", circ.radius},
                           {"is_construction", circ.is_construction},
                       });
                     }
                     return circles;
                   }()},
                  {"profile_kind", feature.extrude_parameters->profile_kind},
                 {"start_x", feature.extrude_parameters->start_x},
                 {"start_y", feature.extrude_parameters->start_y},
                 {"width", feature.extrude_parameters->width},
                 {"height", feature.extrude_parameters->height},
                 {"radius", feature.extrude_parameters->radius},
                 {"profile_points",
                  [&feature, include_opaque]() {
                    json points = json::array();
                    // Profile snapshot: derived from the sketch this
                    // feature names, kept in saves so a reload can
                    // re-resolve profile references. Not on the wire.
                    if (!include_opaque) {
                      return points;
                    }
                    for (const auto& point :
                         feature.extrude_parameters->profile_points) {
                      points.push_back({
                          {"x", point.x},
                          {"y", point.y},
                      });
                    }
                    return points;
                  }()},
                 {"inner_loops",
                  [&feature, include_opaque]() {
                    json loops = json::array();
                    // Profile snapshot: derived from the sketch this
                    // feature names, kept in saves so a reload can
                    // re-resolve profile references. Not on the wire.
                    if (!include_opaque) {
                      return loops;
                    }
                    for (const auto& loop :
                         feature.extrude_parameters->inner_loops) {
                      json loop_payload = json::array();
                      for (const auto& point : loop) {
                        loop_payload.push_back({{"x", point.x}, {"y", point.y}});
                      }
                      loops.push_back(loop_payload);
                    }
                    return loops;
                  }()},
                 {"additional_profile_points",
                  [&feature, include_opaque]() {
                    json profiles = json::array();
                    // Profile snapshot: derived from the sketch this
                    // feature names, kept in saves so a reload can
                    // re-resolve profile references. Not on the wire.
                    if (!include_opaque) {
                      return profiles;
                    }
                    for (const auto& profile :
                         feature.extrude_parameters->additional_profile_points) {
                      json points = json::array();
                      for (const auto& point : profile) {
                        points.push_back({{"x", point.x}, {"y", point.y}});
                      }
                      profiles.push_back(points);
                    }
                    return profiles;
                  }()},
                 {"additional_inner_loops",
                  [&feature, include_opaque]() {
                    json profiles = json::array();
                    // Profile snapshot: derived from the sketch this
                    // feature names, kept in saves so a reload can
                    // re-resolve profile references. Not on the wire.
                    if (!include_opaque) {
                      return profiles;
                    }
                    for (const auto& profile_loops :
                         feature.extrude_parameters->additional_inner_loops) {
                      json loops = json::array();
                      for (const auto& loop : profile_loops) {
                        json loop_payload = json::array();
                        for (const auto& point : loop) {
                          loop_payload.push_back({{"x", point.x}, {"y", point.y}});
                        }
                        loops.push_back(loop_payload);
                      }
                      profiles.push_back(loops);
                    }
                    return profiles;
                 }()},
                 {"additional_sketch_edge_ids",
                  [&feature]() {
                    json profiles = json::array();
                    for (const auto& ids :
                         feature.extrude_parameters->additional_sketch_edge_ids) {
                      json arr = json::array();
                      for (const auto& id : ids) arr.push_back(id);
                      profiles.push_back(arr);
                    }
                    return profiles;
                  }()},
                 {"additional_arc_descriptors",
                  [&feature]() {
                    json profiles = json::array();
                    for (const auto& descs :
                         feature.extrude_parameters->additional_arc_descriptors) {
                      json arr = json::array();
                      for (const auto& desc : descs) {
                        arr.push_back({
                            {"circle_id", desc.circle_id},
                            {"center_x", desc.center_x},
                            {"center_y", desc.center_y},
                            {"radius", desc.radius},
                            {"start_angle_rad", desc.start_angle_rad},
                            {"end_angle_rad", desc.end_angle_rad},
                            {"ccw", desc.ccw},
                        });
                      }
                      profiles.push_back(arr);
                    }
                    return profiles;
                  }()},
                 {"additional_boundary_edges",
                  [&feature, include_opaque]() {
                    json groups = json::array();
                    // Profile snapshot: derived from the sketch this
                    // feature names, kept in saves so a reload can
                    // re-resolve profile references. Not on the wire.
                    if (!include_opaque) {
                      return groups;
                    }
                    for (const auto& edges :
                         feature.extrude_parameters->additional_boundary_edges) {
                      json arr = json::array();
                      for (const auto& edge : edges) {
                        arr.push_back({
                            {"entity_id", edge.entity_id},
                            {"entity_kind", edge.entity_kind},
                            {"param_start", edge.param_start},
                            {"param_end", edge.param_end},
                            {"start_x", edge.start_x},
                            {"start_y", edge.start_y},
                            {"end_x", edge.end_x},
                            {"end_y", edge.end_y},
                            {"center_x", edge.center_x},
                            {"center_y", edge.center_y},
                            {"radius", edge.radius},
                            {"ccw", edge.ccw},
                        });
                      }
                      groups.push_back(arr);
                    }
                    return groups;
                  }()},
                 {"boundary_edges",
                  [&feature, include_opaque]() {
                    json arr = json::array();
                    // Profile snapshot: derived from the sketch this
                    // feature names, kept in saves so a reload can
                    // re-resolve profile references. Not on the wire.
                    if (!include_opaque) {
                      return arr;
                    }
                    for (const auto& edge :
                         feature.extrude_parameters->boundary_edges) {
                      arr.push_back({
                          {"entity_id", edge.entity_id},
                          {"entity_kind", edge.entity_kind},
                          {"param_start", edge.param_start},
                          {"param_end", edge.param_end},
                          {"start_x", edge.start_x},
                          {"start_y", edge.start_y},
                          {"end_x", edge.end_x},
                          {"end_y", edge.end_y},
                          {"center_x", edge.center_x},
                          {"center_y", edge.center_y},
                          {"radius", edge.radius},
                          {"ccw", edge.ccw},
                          {"spline_degree", edge.spline_degree},
                          {"spline_pole_xs", edge.spline_pole_xs},
                          {"spline_pole_ys", edge.spline_pole_ys},
                      });
                    }
                    return arr;
                  }()},
                 {"inner_loop_edges",
                  [&feature, include_opaque]() {
                    json loops = json::array();
                    // Profile snapshot: derived from the sketch this
                    // feature names, kept in saves so a reload can
                    // re-resolve profile references. Not on the wire.
                    if (!include_opaque) {
                      return loops;
                    }
                    for (const auto& edges :
                         feature.extrude_parameters->inner_loop_edges) {
                      json arr = json::array();
                      for (const auto& edge : edges) {
                        arr.push_back({
                            {"entity_id", edge.entity_id},
                            {"entity_kind", edge.entity_kind},
                            {"param_start", edge.param_start},
                            {"param_end", edge.param_end},
                            {"start_x", edge.start_x},
                            {"start_y", edge.start_y},
                            {"end_x", edge.end_x},
                            {"end_y", edge.end_y},
                            {"center_x", edge.center_x},
                            {"center_y", edge.center_y},
                            {"radius", edge.radius},
                            {"ccw", edge.ccw},
                            {"spline_degree", edge.spline_degree},
                            {"spline_pole_xs", edge.spline_pole_xs},
                            {"spline_pole_ys", edge.spline_pole_ys},
                        });
                      }
                      loops.push_back(arr);
                    }
                    return loops;
                  }()},
                 {"depth", feature.extrude_parameters->depth},
                 {"extent_mode", feature.extrude_parameters->extent_mode},
                 {"side1",
                  extrude_side_to_payload(feature.extrude_parameters->side1)},
                 {"side2",
                  feature.extrude_parameters->side2.has_value()
                      ? extrude_side_to_payload(
                            feature.extrude_parameters->side2.value())
                      : json(nullptr)},
                 {"thin",
                  {
                      {"enabled", feature.extrude_parameters->thin.enabled},
                      {"thickness", feature.extrude_parameters->thin.thickness},
                      {"placement", feature.extrude_parameters->thin.placement},
                      {"thickness2", feature.extrude_parameters->thin.thickness2},
                  }},
                 {"mode", feature.extrude_parameters->mode},
                 {"operation", feature.extrude_parameters->operation},
                 {"symmetric_offset",
                  feature.extrude_parameters->symmetric_offset.has_value()
                      ? json(feature.extrude_parameters->symmetric_offset.value())
                      : json(nullptr)},
                 {"intersect_result",
                  feature.extrude_parameters->intersect_result},
                 {"corner", feature.extrude_parameters->taper_corner},
                 {"target_all_bodies",
                  feature.extrude_parameters->target_all_bodies},
                 {"target_body_id",
                  feature.extrude_parameters->target_body_id.has_value()
                      ? json(feature.extrude_parameters->target_body_id.value())
                      : json(nullptr)},
             }
           : json(nullptr)},
