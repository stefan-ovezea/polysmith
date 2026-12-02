import type { ActiveExtrudeAction } from "./appState";
import type { DefaultExtrudeSettings } from "./extrudeDefaults";
import type { ExtrudeMode } from "../types";
import type { DocumentState } from "../types/ipc";

interface MutableRef<T> {
  current: T;
}

type AsyncVoid = () => Promise<void>;
type RunAction = (action: AsyncVoid) => Promise<void>;

export interface ExtrudeProfileSelectionSyncContext {
  extrudeAction: ActiveExtrudeAction | null;
  document: DocumentState | null;
  selectedSketchProfileIds: readonly string[];
  selectedSketchProfileIdsKey: string;
  selectedExtrudableFaceId: string | null;
  lastExtrudeProfileUpdateRef: MutableRef<string>;
  getDefaultExtrudeSettings: (
    profileIds: readonly string[],
    faceIdOverride?: string | null,
  ) => DefaultExtrudeSettings;
  createExtrudeFromSelectedFace: (
    faceId: string,
    depth: number,
    mode: ExtrudeMode | null,
    targetBodyId: string | null,
  ) => Promise<void>;
  createExtrudeFromSelectedProfiles: (
    depth: number,
    mode: ExtrudeMode | null,
    targetBodyId: string | null,
  ) => Promise<void>;
  updateExtrudeProfiles: (
    featureId: string,
    profileIds: readonly string[],
  ) => Promise<void>;
  setExtrudeAction: (
    updater: (
      current: ActiveExtrudeAction | null,
    ) => ActiveExtrudeAction | null,
  ) => void;
  runAction: RunAction;
}

export function syncExtrudeProfileSelection({
  extrudeAction,
  ...context
}: ExtrudeProfileSelectionSyncContext) {
  if (!extrudeAction) {
    return;
  }
  if (context.selectedSketchProfileIds.length === 0) {
    if (extrudeAction.phase === "active") {
      syncActiveProfileExtrudeEmpty(extrudeAction, context);
    } else {
      syncPendingFaceExtrude(extrudeAction, context);
    }
    return;
  }
  if (extrudeAction.phase === "pending") {
    syncPendingProfileExtrude(extrudeAction, context);
    return;
  }
  syncActiveProfileExtrude(extrudeAction, context);
}

function syncActiveProfileExtrudeEmpty(
  extrudeAction: ActiveExtrudeAction,
  context: Omit<ExtrudeProfileSelectionSyncContext, "extrudeAction">,
) {
  if (!extrudeAction.featureId) {
    return;
  }
  // Guard against re-entry: updating the feature mutates the document, which
  // re-triggers this sync before the action's profileIds clear. Mark the ref
  // empty so a second pass bails instead of issuing a duplicate update.
  if (context.lastExtrudeProfileUpdateRef.current === "") {
    return;
  }
  context.lastExtrudeProfileUpdateRef.current = "";
  // Do NOT push an empty profile list to the core.
  //
  // Emptying the feature makes the body rebuild WITHOUT the operation, so an
  // emptied CUT gives back the material it removed - "I deselect the surface and
  // the body shows up", with nothing to explain it, and the panel was running a
  // preview with no surfaces at all ("the preview is still sending empty
  // request"). The feature keeps its committed surfaces until one is picked
  // again; the panel shows "No surfaces selected" and Confirm is disabled
  // meanwhile, and Cancel restores the selection.
  context.setExtrudeAction((current) =>
    current?.phase === "active" && current.featureId === extrudeAction.featureId
      ? { ...current, profileIds: [], profileCount: 0 }
      : current,
  );
}

function syncPendingFaceExtrude(
  extrudeAction: ActiveExtrudeAction,
  context: Omit<ExtrudeProfileSelectionSyncContext, "extrudeAction">,
) {
  if (extrudeAction.phase !== "pending" || !context.selectedExtrudableFaceId) {
    return;
  }
  // Switching to the face input must happen ONCE per emptied selection, not on
  // every pass: this branch re-created the extrude from the still-selected face
  // while the panel read "0 surfaces selected", which put a fresh body on screen
  // and kept issuing commands ("I deselected the extruded surface and the
  // corresponding body showed up ... the preview is still sending empty
  // requests"). The active branch already de-dupes the same way.
  if (context.lastExtrudeProfileUpdateRef.current === "") {
    return;
  }
  context.lastExtrudeProfileUpdateRef.current = "";
  const defaultSettings = context.getDefaultExtrudeSettings(
    [],
    context.selectedExtrudableFaceId,
  );
  const { mode, targetBodyId } = resolveInitialExtrudeTarget(
    extrudeAction,
    defaultSettings,
  );
  void context.createExtrudeFromSelectedFace(
    context.selectedExtrudableFaceId,
    extrudeAction.initialDepth,
    extrudeAction.automaticMode ? null : mode,
    extrudeAction.automaticMode ? null : targetBodyId,
  );
}

function syncPendingProfileExtrude(
  extrudeAction: ActiveExtrudeAction,
  context: Omit<ExtrudeProfileSelectionSyncContext, "extrudeAction">,
) {
  const defaultSettings = context.getDefaultExtrudeSettings(
    context.selectedSketchProfileIds,
  );
  const { mode, targetBodyId } = resolveInitialExtrudeTarget(
    extrudeAction,
    defaultSettings,
  );
  void context.createExtrudeFromSelectedProfiles(
    extrudeAction.initialDepth,
    extrudeAction.automaticMode ? null : mode,
    extrudeAction.automaticMode ? null : targetBodyId,
  );
}

function syncActiveProfileExtrude(
  extrudeAction: ActiveExtrudeAction,
  context: Omit<ExtrudeProfileSelectionSyncContext, "extrudeAction">,
) {
  if (!extrudeAction.featureId) {
    return;
  }
  // During cancel, an undo may remove the feature before we process
  // the pending profile-sync update.  When the feature is already gone
  // there is nothing to update — bail out silently.
  if (
    context.document &&
    !context.document.feature_history.some(
      (f) => f.feature_id === extrudeAction.featureId,
    )
  ) {
    return;
  }
  if (
    context.lastExtrudeProfileUpdateRef.current ===
    context.selectedSketchProfileIdsKey
  ) {
    return;
  }
  context.lastExtrudeProfileUpdateRef.current =
    context.selectedSketchProfileIdsKey;
  const nextCount = context.selectedSketchProfileIds.length;
  void context.runAction(async () => {
    await context.updateExtrudeProfiles(
      extrudeAction.featureId!,
      context.selectedSketchProfileIds,
    );
    context.setExtrudeAction((current) =>
      current?.phase === "active" && current.featureId === extrudeAction.featureId
        ? {
            ...current,
            profileIds: [...context.selectedSketchProfileIds],
            profileCount: nextCount,
          }
        : current,
    );
  });
}

function resolveInitialExtrudeTarget(
  extrudeAction: ActiveExtrudeAction,
  defaultSettings: DefaultExtrudeSettings,
) {
  const mode =
    extrudeAction.initialMode === "new_body"
      ? defaultSettings.mode
      : extrudeAction.initialMode;
  const targetBodyId =
    mode === "new_body"
      ? null
      : extrudeAction.initialTargetBodyId ?? defaultSettings.targetBodyId;
  return { mode, targetBodyId };
}
