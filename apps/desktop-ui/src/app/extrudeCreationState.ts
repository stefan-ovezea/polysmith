import type {
  ExtrudeAdvancedParameters,
  ExtrudeExtentMode,
  ExtrudeMode,
} from "../types";
import type { DocumentState, ViewportState } from "../types/ipc";
import { DEFAULT_EXTRUDE_DEPTH, type ActiveExtrudeAction } from "./appState";
import type { DefaultExtrudeSettings } from "./extrudeDefaults";

type FeatureHistoryEntry = DocumentState["feature_history"][number];

// Bodies a boolean extrude (join / cut / intersect) may target.
//
// A `mesh_import` body is a shell of triangles, not a solid: OCCT cannot fuse
// or cut into it, and when one was targeted the result was a THIRD body sitting
// on top of both, unjoined — reported as "I just plugged one hole but now it is
// plugged on both". The core now refuses such a target outright
// (extrude_profiles); the panel must not offer it either, or the user picks the
// one entry that cannot work.
export function booleanTargetBodies(
  document: DocumentState | null,
  viewport: ViewportState | null,
  excludeIds: readonly string[] = [],
): ViewportState["bodies"] {
  const meshes = new Set<string>();
  for (const feature of document?.feature_history ?? []) {
    if (feature.kind === "mesh_import") {
      meshes.add(feature.feature_id);
    }
  }
  return (viewport?.bodies ?? []).filter(
    (body) => !meshes.has(body.id) && !excludeIds.includes(body.id),
  );
}

// Which operations the Extrude panel may offer, given how many boolean targets
// actually exist.
//
// This used to be a feature-kind allow-list ("the history contains a box, a
// cylinder or an extrude"). Any body from STEP import, Convert Mesh, revolve,
// loft, sweep or a copy therefore left Join/Cut/Intersect unselectable, while a
// picked face still auto-selected Join: on a document whose only body was an
// imported STEP solid the panel reported "I can only select New Body" and the
// dropdown silently ignored every other choice. Availability now follows the
// same body list the target dropdown shows, so the two cannot disagree.
export function extrudeOperationAvailability(
  booleanTargetCount: number,
  profileCount: number,
): Record<ExtrudeMode, boolean> {
  const hasTarget = booleanTargetCount > 0;
  return {
    new_body: true,
    // Several touching profiles can be merged into one body with no target at
    // all, so Join stays available for them.
    join: hasTarget || profileCount > 1,
    cut: hasTarget,
    intersect: hasTarget,
  };
}

// The bodies one boolean acts on: the target from the dropdown plus any extras
// ticked under it.
//
// "Several bodies" needs a list, and a list with one entry is just the dropdown,
// so the result is only worth sending when it names more than the primary target.
// An EMPTY list means "the most recent body" in the core, which is why this
// returns `null` rather than `[]` when nothing extra is picked: an empty list
// would silently re-route the boolean.
export function booleanTargetIds(
  primaryId: string | null,
  extraIds: readonly string[],
): string[] | null {
  const ids: string[] = [];
  if (primaryId) {
    ids.push(primaryId);
  }
  for (const id of extraIds) {
    if (id && !ids.includes(id)) {
      ids.push(id);
    }
  }
  return ids.length > 1 ? ids : null;
}
// The distance shown in the panel's field when an existing extrude is re-edited.
//
// The panel's distance IS the user's signed input (typing -3 flips the
// direction), but the core stores a MAGNITUDE in `side.distance` and keeps the
// direction in `depth` ("Negative distances are allowed —
// resolved_side_distance() treats them as a signal to fall back to
// std::abs(depth)"). So a cut entered as -3 came back as `depth = -3,
// side1.distance = 3` and the field showed 3: the feature was right, the panel
// dropped the sign. One-sided extents are the only case where the two describe
// the same distance, so that is the only case rewritten here.
export function initialSideDistance(
  distance: number,
  depth: number,
  extentMode: ExtrudeExtentMode,
): number {
  if (extentMode !== "one_side" || depth === 0) {
    return distance;
  }
  if (Math.abs(Math.abs(distance) - Math.abs(depth)) > 1e-6) {
    return distance;
  }
  return depth < 0 ? -Math.abs(distance) : Math.abs(distance);
}

export function pendingExtrudeActionFromSelection({
  selectedSketchProfileIds,
  selectedExtrudableFaceId,
  selectedSketchEntityIds,
  defaultSettings,
}: {
  selectedSketchProfileIds: readonly string[];
  selectedExtrudableFaceId: string | null;
  selectedSketchEntityIds: readonly string[];
  defaultSettings: DefaultExtrudeSettings;
}): ActiveExtrudeAction {
  return {
    phase: "pending",
    featureId: null,
    featureIds: [],
    profileIds: [...selectedSketchProfileIds],
    // The panel SHOWS `initialMode` ("New body" / "Join" — resolved from the
    // selection by resolveDefaultExtrudeSettings) and must SEND it. This used to
    // be `true`, so the create path passed `null` and the core ran its automatic
    // mode: with any body in the way, each disconnected profile group was
    // silently promoted to join/cut. Selecting 56 faces then produced 20+
    // extrude blocks and NO new bodies — the prisms were cut into the plate
    // instead of becoming solids, which reads as "more extrusions than bodies".
    // Fusion's rule is the honest one: what the dropdown says is what happens.
    automaticMode: false,
    initialDepth: DEFAULT_EXTRUDE_DEPTH,
    initialMode: defaultSettings.mode,
    initialParameters: null,
    initialTargetBodyId: defaultSettings.targetBodyId,
    profileCount: pendingExtrudeProfileCount({
      selectedSketchProfileIds,
      selectedExtrudableFaceId,
      selectedSketchEntityIds,
    }),
    originalSnapshot: null,
  };
}

function pendingExtrudeProfileCount({
  selectedSketchProfileIds,
  selectedExtrudableFaceId,
  selectedSketchEntityIds,
}: {
  selectedSketchProfileIds: readonly string[];
  selectedExtrudableFaceId: string | null;
  selectedSketchEntityIds: readonly string[];
}) {
  return (
    selectedSketchProfileIds.length ||
    (selectedExtrudableFaceId ? 1 : 0) ||
    selectedSketchEntityIds.length
  );
}

export function createdProfileExtrudeAction({
  createdFeature,
  createdFeatures,
  featureId,
  profileIds,
  depth,
  mode,
  targetBodyId,
}: {
  createdFeature: FeatureHistoryEntry | null | undefined;
  createdFeatures: readonly FeatureHistoryEntry[];
  featureId: string;
  profileIds: string[];
  depth: number;
  mode: ExtrudeMode | null;
  targetBodyId: string | null;
}): ActiveExtrudeAction {
  const createdParams = createdFeature?.extrude_parameters;
  return {
    phase: "active",
    featureId,
    featureIds: createdFeatures.map((feature) => feature.feature_id),
    profileIds,
    automaticMode: false,
    initialDepth: depth,
    initialMode: initialModeForCreatedProfileExtrude(createdParams, mode),
    initialParameters: createdParams ?? null,
    initialTargetBodyId: initialTargetBodyForCreatedProfileExtrude(
      createdParams,
      targetBodyId,
    ),
    profileCount: profileIds.length,
    originalSnapshot: null,
  };
}

function initialModeForCreatedProfileExtrude(
  createdParams: FeatureHistoryEntry["extrude_parameters"] | null | undefined,
  requestedMode: ExtrudeMode | null,
) {
  return createdParams?.mode ?? requestedMode ?? "new_body";
}

function initialTargetBodyForCreatedProfileExtrude(
  createdParams: FeatureHistoryEntry["extrude_parameters"] | null | undefined,
  requestedTargetBodyId: string | null,
) {
  return createdParams?.target_body_id ?? requestedTargetBodyId ?? null;
}

export function activeExtrudeAdvancedParameters(
  params: FeatureHistoryEntry["extrude_parameters"] | null | undefined,
  operation: ExtrudeMode,
): ExtrudeAdvancedParameters | null {
  if (!params) {
    return null;
  }
  // Every field the panel can change has to travel back with it, or re-editing a
  // feature silently drops what the panel does not carry: the side distance lost
  // its sign this way (see initialSideDistance above), and `corner` and the
  // several-body target list were missing here until they were added.
  return {
    extent_mode: params.extent_mode,
    side1: params.side1,
    side2: params.side2,
    thin: params.thin,
    operation,
    intersect_result: params.intersect_result,
    touching: params.touching ?? "separate",
    target_all_bodies: params.target_all_bodies ?? false,
    target_body_ids: params.target_body_ids ?? [],
    corner: params.corner ?? "preserve_curvature",
  };
}
