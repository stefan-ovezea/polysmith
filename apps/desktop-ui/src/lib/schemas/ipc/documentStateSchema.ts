import { z } from "zod";

import { camDocumentDataSchema } from "./camSchema";
import { planeFrameSchema } from "./common";
import { drawingDocumentDataSchema } from "./drawingSchema";

export const documentStateSchema = z.object({
  document_id: z.string(),
  name: z.string(),
  units: z.string(),
  revision: z.number(),
  // Shape revision (phase E2), defaulted for back-compat with older cores.
  geometry_revision: z.number().default(0),
  // Undo/redo availability + history step names travel with every
  // document state (D7/D8) so the toolbar buttons and hotkeys are
  // never stale. Defaulted for back-compat with older cores.
  can_undo: z.boolean().default(false),
  can_redo: z.boolean().default(false),
  undo_step_names: z.array(z.string()).default([]),
  redo_step_names: z.array(z.string()).default([]),
  selected_feature_id: z.string().nullable(),
  selected_reference_id: z.string().nullable(),
  selected_face_id: z.string().nullable(),
  // Multi-edge selection (Phase C). Older `.polysmith` saves used a
  // single `selected_edge_id`; the C++ loader migrates them to the
  // new array shape, so by the time the schema runs we always see an
  // array. Default `[]` keeps the schema lenient for tests that
  // hand-craft document payloads without selection state.
  selected_edge_ids: z.array(z.string()).default([]),
  // Multi-vertex selection: same shape and rationale as
  // `selected_edge_ids`. The C++ loader migrates legacy single-id
  // saves to the array form, so by the time we run we always see an
  // array. Default `[]` keeps the schema lenient.
  selected_vertex_ids: z.array(z.string()).default([]),
  active_sketch_plane_id: z.string().nullable(),
  active_sketch_face_id: z.string().nullable(),
  active_sketch_feature_id: z.string().nullable(),
  active_sketch_tool: z.string().nullable(),
  selected_sketch_vertex_id: z.string().nullable(),
  selected_sketch_entity_id: z.string().nullable(),
  selected_sketch_vertex_ids: z.array(z.string()).default([]),
  selected_sketch_entity_ids: z.array(z.string()).default([]),
  selected_sketch_dimension_id: z.string().nullable(),
  selected_sketch_profile_id: z.string().nullable(),
  selected_sketch_profile_ids: z.array(z.string()).default([]),
  timeline_cursor: z.number().int().nullable().default(null),
  feature_history: z.array(
    z.object({
      feature_id: z.string(),
      kind: z.string(),
      name: z.string(),
      status: z.string(),
      suppressed: z.boolean().default(false),
      // Set by the core when this feature references upstream
      // geometry that no longer exists (e.g. its sketch plane was a
      // face that got fillet'd away). The timeline shows a yellow
      // warning button when true; the message is the tooltip.
      dependency_broken: z.boolean().default(false),
      dependency_warning: z.string().default(""),
      // Re-bound-to-an-uncertain-match signal; still compiles but the
      // timeline shows a distinct (blue) "check me" warning.
      dependency_ambiguous: z.boolean().default(false),
      dependency_ambiguous_warning: z.string().default(""),
      parameters_summary: z.string(),
      // One user action == one timeline block. Older files predate the field.
      operation_id: z.string().default(""),
      box_parameters: z
        .object({
          width: z.number(),
          height: z.number(),
          depth: z.number(),
        })
        .nullable(),
      cylinder_parameters: z
        .object({
          radius: z.number(),
          height: z.number(),
        })
        .nullable(),
      extrude_parameters: z
        .object({
          sketch_feature_id: z.string(),
          profile_id: z.string(),
          profile_ids: z.array(z.string()).default([]),
          open_entity_ids: z.array(z.string()).default([]),
          plane_id: z.string(),
          plane_frame: z
            .object({
              origin: z.object({ x: z.number(), y: z.number(), z: z.number() }),
              x_axis: z.object({ x: z.number(), y: z.number(), z: z.number() }),
              y_axis: z.object({ x: z.number(), y: z.number(), z: z.number() }),
              normal: z.object({ x: z.number(), y: z.number(), z: z.number() }),
            })
            .nullable(),
          profile_kind: z.enum(["rectangle", "circle", "polygon", "open_chain"]),
          start_x: z.number(),
          start_y: z.number(),
          width: z.number(),
          height: z.number(),
          radius: z.number(),
          profile_points: z.array(
            z.object({
              x: z.number(),
              y: z.number(),
            }),
          ),
          inner_loops: z
            .array(z.array(z.object({ x: z.number(), y: z.number() })))
            .default([]),
          additional_profile_points: z
            .array(z.array(z.object({ x: z.number(), y: z.number() })))
            .default([]),
          additional_inner_loops: z
            .array(
              z.array(z.array(z.object({ x: z.number(), y: z.number() }))),
            )
            .default([]),
          depth: z.number(),
          extent_mode: z
            .enum(["one_side", "symmetric", "two_sides"])
            .default("one_side"),
          side1: z
            .object({
              extent_type: z
                .enum(["distance", "through_all", "to_object", "to_next"])
                .default("distance"),
              distance: z.number().default(10),
              start_offset: z.number().default(0),
              taper_angle_degrees: z.number().default(0),
              target_reference_id: z.string().nullable().default(null),
              // From Object: the face this side starts at, and whether a
              // non-planar To Object face ends the solid on its surface. Both
              // must survive the parse, or editing an extrude through the panel
              // silently dropped them when the parameters went back to the core.
              to_offset: z.number().default(0),
              from_reference_id: z.string().nullable().default(null),
              extend_to_face: z.boolean().default(false),
            })
            .default({
              extent_type: "distance",
              distance: 10,
              start_offset: 0,
              taper_angle_degrees: 0,
              target_reference_id: null,
              to_offset: 0,
              from_reference_id: null,
              extend_to_face: false,
            }),
          side2: z
            .object({
              extent_type: z
                .enum(["distance", "through_all", "to_object", "to_next"])
                .default("distance"),
              distance: z.number().default(10),
              start_offset: z.number().default(0),
              taper_angle_degrees: z.number().default(0),
              target_reference_id: z.string().nullable().default(null),
              to_offset: z.number().default(0),
              from_reference_id: z.string().nullable().default(null),
              extend_to_face: z.boolean().default(false),
            })
            .nullable()
            .default(null),
          thin: z
            .object({
              enabled: z.boolean().default(false),
              thickness: z.number().default(1),
              thickness2: z.number().default(0),
              placement: z
                .enum(["center", "inside", "outside", "two_sides"])
                .default("center"),
            })
            .default({
              enabled: false,
              thickness: 1,
              thickness2: 0,
              placement: "center",
            }),
          mode: z
            .enum(["new_body", "join", "cut", "intersect"])
            .default("new_body"),
          operation: z
            .enum(["new_body", "join", "cut", "intersect"])
            .default("new_body"),
          intersect_result: z
            .enum(["replace_target", "new_body"])
            .default("replace_target"),
          target_body_id: z.string().nullable().default(null),
          target_body_ids: z.array(z.string()).default([]),
          target_all_bodies: z.boolean().default(false),
          corner: z
            .enum(["preserve_curvature", "tangent", "round"])
            .default("preserve_curvature"),
          touching: z.enum(["separate", "one_body"]).default("separate"),
        })
        .nullable(),
      loft_parameters: z
        .object({
          ruled: z.boolean().default(false),
          sections: z.array(
            z.object({
              sketch_feature_id: z.string(),
              profile_id: z.string(),
              plane_id: z.string(),
              plane_frame: planeFrameSchema.nullable(),
              profile_points: z.array(
                z.object({
                  x: z.number(),
                  y: z.number(),
                }),
              ),
            }),
          ),
        })
        .nullable()
        .default(null),
      revolve_parameters: z
        .object({
          sketch_feature_id: z.string(),
          profile_id: z.string(),
          plane_id: z.string(),
          plane_frame: planeFrameSchema.nullable(),
          profile_kind: z.string(),
          profile_points: z.array(z.object({ x: z.number(), y: z.number() })),
          inner_loops: z
            .array(z.array(z.object({ x: z.number(), y: z.number() })))
            .default([]),
          axis_sketch_feature_id: z.string(),
          axis_entity_id: z.string(),
          axis_start_x: z.number(),
          axis_start_y: z.number(),
          axis_start_z: z.number(),
          axis_end_x: z.number(),
          axis_end_y: z.number(),
          axis_end_z: z.number(),
          angle_degrees: z.number(),
        })
        .nullable()
        .default(null),
      sweep_parameters: z
        .object({
          sketch_feature_id: z.string(),
          profile_id: z.string(),
          plane_id: z.string(),
          plane_frame: planeFrameSchema.nullable(),
          profile_kind: z.string(),
          profile_points: z.array(z.object({ x: z.number(), y: z.number() })),
          inner_loops: z
            .array(z.array(z.object({ x: z.number(), y: z.number() })))
            .default([]),
          path_sketch_feature_id: z.string(),
          path_entity_id: z.string(),
          path_start_x: z.number(),
          path_start_y: z.number(),
          path_start_z: z.number(),
          path_end_x: z.number(),
          path_end_y: z.number(),
          path_end_z: z.number(),
          path_segments: z
            .array(
              z.object({
                entity_id: z.string(),
                kind: z.enum(["line", "arc"]),
                start_x: z.number(),
                start_y: z.number(),
                start_z: z.number(),
                end_x: z.number(),
                end_y: z.number(),
                end_z: z.number(),
                center_x: z.number(),
                center_y: z.number(),
                center_z: z.number(),
                mid_x: z.number(),
                mid_y: z.number(),
                mid_z: z.number(),
                radius: z.number(),
                ccw: z.boolean(),
              }),
            )
            .default([]),
        })
        .nullable()
        .default(null),
      fillet_parameters: z
        .object({
          target_body_id: z.string(),
          edge_ids: z.array(z.string()),
          radius: z.number(),
          is_pending: z.boolean().default(false),
        })
        .nullable()
        .default(null),
      chamfer_parameters: z
        .object({
          target_body_id: z.string(),
          edge_ids: z.array(z.string()),
          distance: z.number(),
          is_pending: z.boolean().default(false),
        })
        .nullable()
        .default(null),
      shell_parameters: z
        .object({
          target_body_id: z.string(),
          removed_face_ids: z.array(z.string()),
          thickness: z.number(),
          is_pending: z.boolean().default(false),
        })
        .nullable()
        .default(null),
      // Parametric offset construction plane parameters. Defaulted
      // to null so older `.polysmith` saves (and messages from a
      // pre-construction-plane core) round-trip cleanly.
      construction_plane_parameters: z
        .object({
          // "detached" planes are frozen when their source feature is
          // deleted — the cached frame is authoritative.
          plane_type: z
            .enum(["offset", "midplane", "tangent", "angle", "detached"])
            .default("offset"),
          source_plane_id: z.string(),
          source_plane_ids: z.array(z.string()).default([]),
          source_axis_id: z.string().default(""),
          offset: z.number(),
          angle_degrees: z.number().default(0),
          plane_frame: z.object({
            origin: z.object({ x: z.number(), y: z.number(), z: z.number() }),
            x_axis: z.object({ x: z.number(), y: z.number(), z: z.number() }),
            y_axis: z.object({ x: z.number(), y: z.number(), z: z.number() }),
            normal: z.object({ x: z.number(), y: z.number(), z: z.number() }),
          }),
        })
        .nullable()
        .default(null),
      construction_axis_parameters: z
        .object({
          source_id: z.string(),
          source_kind: z.enum(["edge", "sketch_line", "construction_axis"]),
          start: z.object({ x: z.number(), y: z.number(), z: z.number() }),
          end: z.object({ x: z.number(), y: z.number(), z: z.number() }),
        })
        .nullable()
        .default(null),
      construction_point_parameters: z
        .object({
          source_id: z.string(),
          source_kind: z.enum(["vertex", "sketch_point"]),
          position: z.object({ x: z.number(), y: z.number(), z: z.number() }),
        })
        .nullable()
        .default(null),
      // Imported PCB fabrication layer (Gerber / Excellon). Summary only —
      // the rings live in the core and are re-derived from the source file.
      pcb_layer_parameters: z
        .object({
          file_path: z.string(),
          format: z.enum(["gerber", "excellon"]).default("gerber"),
          role: z.string().default("unknown"),
          file_polarity: z.string().default(""),
          file_function: z.string().default(""),
          role_from_attributes: z.boolean().default(false),
          mirror_x: z.boolean().default(false),
          ring_count: z.number().default(0),
          hit_count: z.number().default(0),
          tool_count: z.number().default(0),
          bounds_valid: z.boolean().default(false),
          min_x: z.number().default(0),
          min_y: z.number().default(0),
          max_x: z.number().default(0),
          max_y: z.number().default(0),
          warnings: z.array(z.string()).default([]),
        })
        .nullable()
        .default(null),
      hole_parameters: z
        .object({
          target_body_id: z.string(),
          source_face_id: z.string(),
          plane_frame: planeFrameSchema,
          center_x: z.number(),
          center_y: z.number(),
          hole_type: z
            .enum(["simple", "counterbore", "countersink", "spotface"])
            .default("simple"),
          extent_type: z.enum(["blind", "through_all"]).default("blind"),
          diameter: z.number(),
          depth: z.number(),
          counterbore_diameter: z.number(),
          counterbore_depth: z.number(),
          countersink_diameter: z.number(),
          countersink_angle_degrees: z.number(),
          standard: z.enum(["custom", "metric", "imperial"]).default("custom"),
          standard_size: z.string().default(""),
          hole_fit: z
            .enum(["clearance", "tap_drill", "threaded"])
            .default("clearance"),
          thread_enabled: z.boolean().default(false),
          thread_spec: z.string().default(""),
          thread_pitch: z.number().default(0),
          major_diameter: z.number().default(0),
          minor_diameter: z.number().default(0),
          thread_depth: z.number(),
          thread_representation: z.enum(["cosmetic", "modeled"]).default("cosmetic"),
          is_pending: z.boolean().default(false),
        })
        .nullable()
        .default(null),
      helix_parameters: z
        .object({
          axis_source_id: z.string(),
          axis_start: z.object({ x: z.number(), y: z.number(), z: z.number() }),
          axis_end: z.object({ x: z.number(), y: z.number(), z: z.number() }),
          radius: z.number(),
          pitch: z.number(),
          height: z.number(),
          turns: z.number(),
          handedness: z.enum(["left", "right"]).default("right"),
          start_angle_degrees: z.number(),
          points: z.array(z.number()).default([]),
        })
        .nullable()
        .default(null),
      thread_parameters: z
        .object({
          target_body_id: z.string(),
          axis_source_id: z.string(),
          mode: z.enum(["external", "internal"]).default("external"),
          standard: z.enum(["custom", "metric", "imperial"]).default("custom"),
          size: z.string().default(""),
          major_diameter: z.number(),
          minor_diameter: z.number(),
          pitch: z.number(),
          length: z.number(),
          thread_angle_degrees: z.number(),
          start_offset: z.number(),
          handedness: z.enum(["left", "right"]).default("right"),
          representation: z.enum(["cosmetic", "modeled"]).default("cosmetic"),
          is_pending: z.boolean().default(false),
        })
        .nullable()
        .default(null),
      fastener_parameters: z
        .object({
          standard: z.enum(["metric", "imperial", "custom"]).default("metric"),
          size: z.string(),
          diameter: z.number(),
          minor_diameter: z.number().default(4.2),
          pitch: z.number().default(0.8),
          length: z.number(),
          thread_length: z.number(),
          head_type: z
            .enum(["socket_head", "button_head", "flat", "hex_bolt"])
            .default("socket_head"),
          drive_type: z.enum(["none", "hex_socket", "phillips"]).default("hex_socket"),
          thread_representation: z.enum(["cosmetic", "modeled"]).default("cosmetic"),
        })
        .nullable()
        .default(null),
      move_parameters: z
        .object({
          target_body_id: z.string(),
          translation_x: z.number().default(0),
          translation_y: z.number().default(0),
          translation_z: z.number().default(0),
          rotation_x_degrees: z.number().default(0),
          rotation_y_degrees: z.number().default(0),
          rotation_z_degrees: z.number().default(0),
          is_pending: z.boolean().default(false),
        })
        .nullable()
        .default(null),
      body_copy_parameters: z
        .object({
          source_body_id: z.string(),
          copy_mode: z.enum(["linked", "standalone"]).default("linked"),
          source_body_name: z.string().default(""),
          serialized_shape: z.string().default(""),
          local_x_axis_x: z.number().default(1),
          local_x_axis_y: z.number().default(0),
          local_x_axis_z: z.number().default(0),
          local_y_axis_x: z.number().default(0),
          local_y_axis_y: z.number().default(1),
          local_y_axis_z: z.number().default(0),
          local_z_axis_x: z.number().default(0),
          local_z_axis_y: z.number().default(0),
          local_z_axis_z: z.number().default(1),
        })
        .nullable()
        .default(null),
      plugin_feature_parameters: z
        .object({
          plugin_id: z.string(),
          feature_type: z.string(),
          schema_version: z.number().int().default(1),
          is_pending: z.boolean().default(false),
          display_name: z.string().default("Plugin Feature"),
          parameters_summary: z.string().default(""),
          parameters: z.record(z.string(), z.unknown()).default({}),
          geometry: z
            .array(
              z.object({
                operation: z.enum(["add", "subtract"]).default("add"),
                primitive: z
                  .enum([
                    "box",
                    "rounded_box",
                    "tapered_rounded_box",
                    "cylinder",
                    "profile_extrude",
                    "rounded_rect_profile_sweep",
                  ])
                  .default("box"),
                x: z.number().default(0),
                y: z.number().default(0),
                z: z.number().default(0),
                width: z.number().default(1),
                depth: z.number().default(1),
                height: z.number().default(1),
                radius: z.number().optional().default(0),
                top_width: z.number().optional().default(0),
                top_depth: z.number().optional().default(0),
                top_radius: z.number().optional().default(0),
                top_offset_x: z.number().optional().default(0),
                top_offset_y: z.number().optional().default(0),
                profile_plane: z.enum(["xy", "xz", "yz"]).optional().default("xy"),
                extrude_x: z.number().optional().default(0),
                extrude_y: z.number().optional().default(0),
                extrude_z: z.number().optional().default(0),
                path_width: z.number().optional().default(0),
                path_depth: z.number().optional().default(0),
                path_radius: z.number().optional().default(0),
                profile_points: z
                  .array(
                    z.object({
                      u: z.number(),
                      v: z.number(),
                    }),
                  )
                  .optional()
                  .default([]),
              }),
            )
            .default([]),
        })
        .nullable()
        .default(null),
      sketch_parameters: z
        .object({
          plane_id: z.string(),
          plane_frame: z
            .object({
              origin: z.object({ x: z.number(), y: z.number(), z: z.number() }),
              x_axis: z.object({ x: z.number(), y: z.number(), z: z.number() }),
              y_axis: z.object({ x: z.number(), y: z.number(), z: z.number() }),
              normal: z.object({ x: z.number(), y: z.number(), z: z.number() }),
            })
            .nullable(),
          active_tool: z.string(),
          lines: z.array(
            z.object({
              line_id: z.string(),
              start_vertex_id: z.string(),
              end_vertex_id: z.string(),
              start_x: z.number(),
              start_y: z.number(),
              end_x: z.number(),
              end_y: z.number(),
              constraint: z.enum(["horizontal", "vertical"]).nullable(),
              // Reference-only construction lines render dashed and
              // are excluded from profile detection. Optional /
              // defaulted for back-compat with older saves.
              is_construction: z.boolean().default(false),
              // Reference-line flavour ("centerline" | "infinite"; "" for a
              // plain line). Absent on older saves / cores.
              line_type: z
                .enum(["centerline", "infinite", ""])
                .nullable()
                .optional(),
              // Set for glyph segments expanded from a sketch text
              // entry ("text:<text-id>"). Defaulted to null so older
              // saves / pre-text cores keep parsing cleanly.
              generated_by: z.string().nullable().default(null),
            }),
          ),
          // Midpoint anchors bind a sketch point (typically an
          // endpoint of some other line) to the midpoint of a host
          // line. The solver re-pulls the point on every edit so the
          // relation persists. Defaulted to empty for older saves.
          midpoint_anchors: z
            .array(
              z.object({
                anchor_id: z.string(),
                vertex_id: z.string(),
                line_id: z.string(),
              }),
            )
            .default([]),
          // Point-line anchors are the parametric generalization of
          // midpoint anchors: the bound point sits at fraction `t`
          // along the host line and rides with edits. Used by the
          // sub-segment midpoint snap and the line-body snap.
          // Defaulted to empty for older saves.
          point_line_anchors: z
            .array(
              z.object({
                anchor_id: z.string(),
                vertex_id: z.string(),
                line_id: z.string(),
                t: z.number(),
              }),
            )
            .default([]),
          // Standalone projected points placed by the Project tool.
          // Defaulted to [] so older saves / pre-Project cores keep
          // parsing cleanly.
          projected_points: z
            .array(
              z.object({
                vertex_id: z.string(),
                source_id: z.string(),
                x: z.number(),
                y: z.number(),
              }),
            )
            .default([]),
          // Standalone Point-tool points (T1.4). Like projected points they
          // are records the core re-emits into the vertex table; `point_id`
          // IS the vertex id. Defaulted to [] so older cores/saves parse.
          points: z
            .array(
              z.object({
                point_id: z.string(),
                x: z.number(),
                y: z.number(),
              }),
            )
            .default([]),
          // Body face / edge ids that have been projected onto this
          // sketch. Used for idempotency. Defaulted to [].
          projected_sources: z.array(z.string()).default([]),
          // Live-link records — see SketchProjectionEntry. Defaulted
          // to [] so older saves / pre-live-link cores parse cleanly.
          projections: z
            .array(
              z.object({
                projection_id: z.string(),
                source_id: z.string(),
                source_kind: z.enum([
                  "face",
                  "edge",
                  "vertex",
                  "profile",
                  // Mesh-body projection (Project Body on a converted
                  // mesh): the whole body silhouette arrives as one
                  // live-link record.
                  "body",
                ]),
                generated_line_ids: z.array(z.string()).default([]),
                generated_circle_ids: z.array(z.string()).default([]),
                generated_arc_ids: z.array(z.string()).default([]),
                generated_vertex_id: z.string().default(""),
                dependency_broken: z.boolean().default(false),
                dependency_warning: z.string().default(""),
              }),
            )
            .default([]),
          circles: z.array(
            z.object({
              circle_id: z.string(),
              center_vertex_id: z.string().optional().default(""),
              center_x: z.number(),
              center_y: z.number(),
              radius: z.number(),
              is_construction: z.boolean().default(false),
              // See `lines.generated_by` (reserved — the v1 text
              // expansion only emits lines).
              generated_by: z.string().nullable().default(null),
            }),
          ),
          // Sketch arcs in the document state. Defaulted to `[]`
          // so older saves (or messages from a core that pre-dates
          // arc support) don't fail validation.
          arcs: z
            .array(
              z.object({
                arc_id: z.string(),
                start_vertex_id: z.string(),
                end_vertex_id: z.string(),
                center_vertex_id: z.string().optional().default(""),
                center_x: z.number(),
                center_y: z.number(),
                radius: z.number(),
                start_x: z.number(),
                start_y: z.number(),
                end_x: z.number(),
                end_y: z.number(),
                ccw: z.boolean(),
                // The arc's intended span (see `ViewportSketchArc`).
                start_angle: z.number().optional(),
                sweep_angle: z.number().optional(),
                is_construction: z.boolean().default(false),
                // See `lines.generated_by` (reserved — the v1 text
                // expansion only emits lines).
                generated_by: z.string().nullable().default(null),
              }),
            )
            .default([]),
          // Parametric corner fillets. Defaulted to `[]` so older
          // saves (or messages from a core that pre-dates fillet
          // support) keep parsing cleanly.
          fillets: z
            .array(
              z.object({
                fillet_id: z.string(),
                corner_vertex_id: z.string(),
                corner_x: z.number(),
                corner_y: z.number(),
                line_a_id: z.string(),
                line_b_id: z.string(),
                // Arc operands (line-arc / arc-arc fillets) — optional;
                // line-line records and older cores omit them.
                arc_a_id: z.string().optional(),
                arc_b_id: z.string().optional(),
                trim_a_vertex_id: z.string(),
                trim_b_vertex_id: z.string(),
                arc_id: z.string(),
                radius: z.number(),
              }),
            )
            .default([]),
          // Parametric corner chamfers (line-line). Defaulted to `[]`
          // so older saves (or messages from a core that pre-dates
          // chamfer support) keep parsing cleanly.
          chamfers: z
            .array(
              z.object({
                chamfer_id: z.string(),
                corner_vertex_id: z.string(),
                corner_x: z.number(),
                corner_y: z.number(),
                line_a_id: z.string(),
                line_b_id: z.string(),
                trim_a_vertex_id: z.string(),
                trim_b_vertex_id: z.string(),
                chamfer_line_id: z.string(),
                distance_a: z.number(),
                distance_b: z.number(),
                // Creation mode; older saves omit it (two-distance).
                mode: z
                  .enum(["equal", "two_distance", "distance_angle"])
                  .optional(),
                angle_degrees: z.number().optional(),
              }),
            )
            .default([]),
          // Parametric sketch ellipses. Defaulted to `[]` so older
          // saves (or messages from a core that pre-dates ellipse
          // support) keep parsing cleanly.
          ellipses: z
            .array(
              z.object({
                ellipse_id: z.string(),
                center_vertex_id: z.string(),
                axis_a_vertex_id: z.string(),
                axis_b_vertex_id: z.string(),
                center_x: z.number(),
                center_y: z.number(),
                a: z.number(),
                b: z.number(),
                rotation: z.number(),
                is_construction: z.boolean().default(false),
                has_sweep: z.boolean().default(false),
                sweep_start_angle: z.number().default(0),
                sweep_end_angle: z.number().default(0),
                ccw: z.boolean().default(true),
                start_vertex_id: z.string().default(""),
                end_vertex_id: z.string().default(""),
                generated_by: z.string().nullable().default(null),
              }),
            )
            .default([]),
          // Control-point B-splines. Defaulted to `[]` so older
          // saves (or messages from a core that pre-dates spline
          // support) keep parsing cleanly.
          splines: z
            .array(
              z.object({
                spline_id: z.string(),
                pole_vertex_ids: z.array(z.string()),
                pole_xs: z.array(z.number()),
                pole_ys: z.array(z.number()),
                degree: z.number(),
                is_construction: z.boolean().default(false),
                generated_by: z.string().nullable().default(null),
              }),
            )
            .default([]),
          // Parametric sketch text entries. The glyph segments live in
          // `lines` (tagged via `generated_by`), so profile detection
          // and the viewport consume text with zero downstream
          // changes. Defaulted to `[]` so older saves (or messages
          // from a core that pre-dates text support) keep parsing
          // cleanly.
          texts: z
            .array(
              z.object({
                text_id: z.string(),
                text: z.string(),
                font_path: z.string().nullable(),
                height_mm: z.number(),
                angle_deg: z.number(),
                anchor_x: z.number(),
                anchor_y: z.number(),
                h_align: z.enum(["left", "center", "right"]),
                v_align: z.enum(["top", "middle", "bottom"]),
                char_spacing: z.number(),
                // Reserved for text-on-path (follow-up); the core
                // always serializes them, but default for safety.
                path_entity_id: z.string().nullable().default(null),
                path_offset: z.number().nullable().default(null),
              }),
            )
            .default([]),
          // Parametric straight slots (stadiums), expanded into
          // generated lines + arcs on recompute. Defaulted to `[]` so
          // older saves keep parsing cleanly.
          slots: z
            .array(
              z.object({
                slot_id: z.string(),
                center_vertex_id: z.string(),
                center_x: z.number(),
                center_y: z.number(),
                length: z.number(),
                radius: z.number(),
                rotation: z.number(),
                mode: z.string(),
                // T2.3 arc slots. Defaulted so saves that predate them (which
                // can only contain straight slots) parse cleanly.
                arc_radius: z.number().default(0),
                start_angle: z.number().default(0),
                sweep_angle: z.number().default(0),
                is_construction: z.boolean().default(false),
              }),
            )
            .default([]),
          // The core sends the vertex table only for the sketch the user has
          // open (it is a derived cache); every other sketch reports a count.
          vertex_count: z.number().int().nonnegative().optional(),
          vertices: z.array(
            z.object({
              vertex_id: z.string(),
              // "point" is a standalone Point-tool point (T1.4): a movable
              // vertex with no owning curve.
              kind: z.enum([
                "endpoint",
                "center",
                "projected",
                "fillet_corner",
                "point",
              ]),
              x: z.number(),
              y: z.number(),
              is_fixed: z.boolean(),
              // ── Vertex unification (Phase 1) ───────────────────────
              geometry_owner_ids: z.array(z.string()).optional().default([]),
              is_projected: z.boolean().optional().default(false),
              source_type: z.string().optional(),
              source_feature_id: z.string().optional(),
              source_edge_id: z.string().optional(),
            }).passthrough(),
          ).default([]),
          dimensions: z.array(
            z.object({
              dimension_id: z.string(),
              kind: z.enum([
                "line_length",
                "circle_radius",
                "arc_radius",
                "arc_length",
                "arc_angle",
                "polygon_radius",
                "angle",
                "line_angle",
                "line_line_distance",
                "circle_center_distance",
                "circle_line_distance",
                "point_distance",
              ]),
              entity_id: z.string(),
              // Empty string for unary dims; second line id for angle.
              secondary_entity_id: z.string().default(""),
              value: z.number(),
              expression: z.string().default(""),
              // Auto dimensions are bookkeeping the core writes on every line and
              // circle; only a dimension the user created or edited is a real
              // constraint. The solvers need this flag — they used to guess from an
              // empty `expression`, which is ALSO empty on tool-created dimensions,
              // so every preview silently ignored the user's dimensions.
              is_auto: z.boolean().default(false),
              driven: z.boolean().default(false),
              display_as: z.string().default(""),
              label_x: z.number().nullable().optional(),
              label_y: z.number().nullable().optional(),
            }),
          ),
          line_relations: z.array(
            z.object({
              relation_id: z.string(),
              kind: z.enum([
                "equal_length",
                "perpendicular",
                "parallel",
                // S1: collinear and line-line tangency are real line relations
                // (set_sketch_collinear_constraint / set_sketch_tangent_pair_constraint).
                // A kind missing here makes the parser reject the WHOLE
                // document_state reply, which silently freezes the UI (D-006).
                "collinear",
                "tangent_line_line",
                "tangent_line_circle",
                "tangent_circle_line",
              ]),
              first_line_id: z.string(),
              second_line_id: z.string(),
            }),
          ),
          // Detected regions are a derived cache: sent only for the open sketch.
          profile_count: z.number().int().nonnegative().optional(),
          profiles: z.array(
            z.object({
              profile_id: z.string(),
              // The exact arrangement emits ellipse / spline regions
              // for standalone full curves of those kinds (SK3 / SK7).
              kind: z.enum(["polygon", "circle", "ellipse", "spline"]),
              vertex_ids: z.array(z.string()),
              line_ids: z.array(z.string()),
              points: z.array(
                z.object({
                  x: z.number(),
                  y: z.number(),
                }),
              ),
              inner_loops: z
                .array(z.array(z.object({ x: z.number(), y: z.number() })))
                .default([]),
              circle_holes: z
                .array(
                  z.object({
                    loop_index: z.number(),
                    center_x: z.number(),
                    center_y: z.number(),
                    radius: z.number(),
                  }),
                )
                .default([]),
              // Exact boundary edges (line/arc) — the UI builds
              // arc-true profile fills from these.  Empty for legacy
              // profiles.
              boundary_edges: z
                .array(
                  z.object({
                    entity_id: z.string(),
                    entity_kind: z.string(),
                    param_start: z.number(),
                    param_end: z.number(),
                    start_x: z.number(),
                    start_y: z.number(),
                    end_x: z.number(),
                    end_y: z.number(),
                    center_x: z.number(),
                    center_y: z.number(),
                    radius: z.number(),
                    ccw: z.boolean(),
                    spline_degree: z.number(),
                    spline_pole_xs: z.array(z.number()),
                    spline_pole_ys: z.array(z.number()),
                  }),
                )
                .default([]),
              inner_loop_edges: z
                .array(
                  z.array(
                    z.object({
                      entity_id: z.string(),
                      entity_kind: z.string(),
                      param_start: z.number(),
                      param_end: z.number(),
                      start_x: z.number(),
                      start_y: z.number(),
                      end_x: z.number(),
                      end_y: z.number(),
                      center_x: z.number(),
                      center_y: z.number(),
                      radius: z.number(),
                      ccw: z.boolean(),
                      spline_degree: z.number(),
                      spline_pole_xs: z.array(z.number()),
                      spline_pole_ys: z.array(z.number()),
                    }),
                  ),
                )
                .default([]),
              source_circle_id: z.string().nullable(),
              center_x: z.number(),
              center_y: z.number(),
              radius: z.number(),
            }),
          ).default([]),
          // Optional pending mirror tool state. Present only while          // the user has the mirror tool open. The UI uses the
          // presence of this object to mount the floating panel.
          pending_mirror: z
            .object({
              axis_line_id: z.string().nullable(),
              object_ids: z.array(z.string()),
              generated_lines: z.array(
                z.object({
                  line_id: z.string(),
                  start_x: z.number(),
                  start_y: z.number(),
                  end_x: z.number(),
                  end_y: z.number(),
                  is_construction: z.boolean(),
                }),
              ),
              generated_circles: z.array(
                z.object({
                  circle_id: z.string(),
                  center_x: z.number(),
                  center_y: z.number(),
                  radius: z.number(),
                  is_construction: z.boolean().default(false),
                }),
              ),
            })
            .nullable()
            .default(null),
        })
        .nullable(),
    }),
  ),
  appearance: z
    .object({
      body_colors: z
        .array(
          z.object({
            body_id: z.string(),
            color: z.string(),
          }),
        )
        .default([]),
      face_colors: z
        .array(
          z.object({
            face_id: z.string(),
            owner_body_id: z.string(),
            signature: z.string(),
            color: z.string(),
          }),
        )
        .default([]),
    })
    .default({ body_colors: [], face_colors: [] }),
  parameters: z.array(
    z.object({
      name: z.string(),
      kind: z.string().default("length"),
      expression: z.string(),
      resolved_value: z.number(),
      has_error: z.boolean(),
      error_message: z.string().default(""),
    }),
  ).default([]),
  // CAM workspace data — setups, tool library, operations, post-processor,
  // and simulation.  Mirrors CamDocumentData in cam_types.h.
  cam: camDocumentDataSchema.default({
    setups: [],
    tool_library: [],
    operations: [],
    post_processor: null,
    machine_settings: null,
  }),
  // ISO drawing workspace data — mirrors DrawingDocumentData in
  // drawing_types.h.  Generated projections are memory-only and never
  // appear here.
  drawing: drawingDocumentDataSchema.default({
    drawings: [],
    active_drawing_id: null,
    selected_view_id: null,
    selected_annotation_id: null,
    decimal_separator: ".",
  }),
}).passthrough();