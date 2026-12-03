import type {
  ExtrudeMode,
  ExtrudeOperation,
  ExtrudeExtentMode,
  ExtrudeSideParameters,
  ExtrudeThinParameters,
  SketchProfilePoint,
  Shape2D,
  PlaneFrame,
  Vector3,
} from "@/types";

export interface BoxFeatureParameters {
  width: number;
  height: number;
  depth: number;
}

export interface CylinderFeatureParameters {
  radius: number;
  height: number;
}

export interface ExtrudeFeatureParameters {
  sketch_feature_id: string;
  profile_id: string;
  profile_ids: string[];
  open_entity_ids: string[];
  plane_id: string;
  plane_frame: PlaneFrame | null;
  profile_kind: Shape2D | "open_chain";
  start_x: number;
  start_y: number;
  width: number;
  height: number;
  radius: number;
  profile_points: SketchProfilePoint[];
  inner_loops: SketchProfilePoint[][];
  additional_profile_points: SketchProfilePoint[][];
  additional_inner_loops: SketchProfilePoint[][][];
  depth: number;
  extent_mode: ExtrudeExtentMode;
  side1: ExtrudeSideParameters;
  side2: ExtrudeSideParameters | null;
  thin: ExtrudeThinParameters;
  mode: ExtrudeMode;
  operation: ExtrudeOperation;
  intersect_result: "replace_target" | "new_body";
  target_body_id: string | null;
  /** Cut into every body in the model. */
  target_all_bodies?: boolean;
  /** How a taper closes the corners it opens. */
  corner?: "preserve_curvature" | "tangent" | "round";
  /** Several bodies one boolean applies to (d886092e). */
  target_body_ids?: string[];
  /** What a Join makes of pieces that share no face. */
  touching?: "separate" | "one_body";
}

export interface LoftSectionParameters {
  sketch_feature_id: string;
  profile_id: string;
  plane_id: string;
  plane_frame: PlaneFrame | null;
  profile_points: SketchProfilePoint[];
}

export interface LoftFeatureParameters {
  sections: LoftSectionParameters[];
  ruled: boolean;
}

export interface RevolveFeatureParameters {
  sketch_feature_id: string;
  profile_id: string;
  plane_id: string;
  plane_frame: PlaneFrame | null;
  profile_kind: Shape2D;
  profile_points: SketchProfilePoint[];
  inner_loops: SketchProfilePoint[][];
  axis_sketch_feature_id: string;
  axis_entity_id: string;
  axis_start_x: number;
  axis_start_y: number;
  axis_start_z: number;
  axis_end_x: number;
  axis_end_y: number;
  axis_end_z: number;
  angle_degrees: number;
}

export interface SweepFeatureParameters {
  path_segments?: Array<{
    entity_id: string;
    kind: "line" | "arc";
    start_x: number;
    start_y: number;
    start_z: number;
    end_x: number;
    end_y: number;
    end_z: number;
    center_x: number;
    center_y: number;
    center_z: number;
    mid_x: number;
    mid_y: number;
    mid_z: number;
    radius: number;
    ccw: boolean;
  }>;
  sketch_feature_id: string;
  profile_id: string;
  plane_id: string;
  plane_frame: PlaneFrame | null;
  profile_kind: Shape2D;
  profile_points: SketchProfilePoint[];
  inner_loops: SketchProfilePoint[][];
  path_sketch_feature_id: string;
  path_entity_id: string;
  path_start_x: number;
  path_start_y: number;
  path_start_z: number;
  path_end_x: number;
  path_end_y: number;
  path_end_z: number;
}

export type HoleType = "simple" | "counterbore" | "countersink" | "spotface";
export type HoleExtentType = "blind" | "through_all";
export type HoleStandard = "custom" | "metric" | "imperial";
export type HoleFit = "clearance" | "tap_drill" | "threaded";
export type ThreadRepresentation = "cosmetic" | "modeled";

export interface HoleFeatureParameters {
  target_body_id: string;
  source_face_id: string;
  plane_frame: PlaneFrame;
  center_x: number;
  center_y: number;
  hole_type: HoleType;
  extent_type: HoleExtentType;
  diameter: number;
  depth: number;
  counterbore_diameter: number;
  counterbore_depth: number;
  countersink_diameter: number;
  countersink_angle_degrees: number;
  standard: HoleStandard;
  standard_size: string;
  hole_fit: HoleFit;
  thread_enabled: boolean;
  thread_spec: string;
  thread_pitch: number;
  major_diameter: number;
  minor_diameter: number;
  thread_depth: number;
  thread_representation: ThreadRepresentation;
  is_pending: boolean;
}

export interface HelixFeatureParameters {
  axis_source_id: string;
  axis_start: Vector3;
  axis_end: Vector3;
  radius: number;
  pitch: number;
  height: number;
  turns: number;
  handedness: "left" | "right";
  start_angle_degrees: number;
  points: number[];
}

export interface ThreadFeatureParameters {
  target_body_id: string;
  axis_source_id: string;
  mode: "external" | "internal";
  standard: "custom" | "metric" | "imperial";
  size: string;
  major_diameter: number;
  minor_diameter: number;
  pitch: number;
  length: number;
  thread_angle_degrees: number;
  start_offset: number;
  handedness: "left" | "right";
  representation: ThreadRepresentation;
  is_pending: boolean;
}

export interface FastenerFeatureParameters {
  standard: "metric" | "imperial" | "custom";
  size: string;
  diameter: number;
  minor_diameter: number;
  pitch: number;
  length: number;
  thread_length: number;
  head_type: "socket_head" | "button_head" | "flat" | "hex_bolt";
  drive_type: "none" | "hex_socket" | "phillips";
  thread_representation: ThreadRepresentation;
}

export interface MoveFeatureParameters {
  target_body_id: string;
  translation_x: number;
  translation_y: number;
  translation_z: number;
  rotation_x_degrees: number;
  rotation_y_degrees: number;
  rotation_z_degrees: number;
  is_pending: boolean;
}

export interface BodyCopyFeatureParameters {
  source_body_id: string;
  copy_mode: "linked" | "standalone";
  source_body_name: string;
  serialized_shape: string;
}
