import {
  sendCoreCommand,
  sendCoreCommandAwaited,
  startCadCore,
  makeCreateDocumentCommand,
  makeDrawingCreateCommand,
  makeDrawingDeleteCommand,
  makeDrawingSheetUpdateCommand,
  makeDrawingViewCreateCommand,
  makeDrawingViewDeleteCommand,
  makeDrawingViewMoveCommand,
  makeDrawingViewUpdateCommand,
  makeDrawingTemplateSaveCommand,
  makeDrawingTemplateLoadCommand,
  makeDrawingSectionUpdateCommand,
  makeDrawingTitleBlockUpdateCommand,
  makeDrawingExportCommand,
  makeDrawingDimensionCreateCommand,
  makeDrawingDimensionUpdateCommand,
  makeDrawingDimensionDeleteCommand,
  makeDrawingDimensionPreviewCommand,
  makeDrawingViewPreviewCommand,
  makeDrawingNoteCreateCommand,
  makeDrawingNoteUpdateCommand,
  makeDrawingNoteDeleteCommand,
  makeDrawingAnnotationCreateCommand,
  makeDrawingAnnotationUpdateCommand,
  makeDrawingAnnotationDeleteCommand,
  makeDrawingAnnotationPreviewCommand,
  makeCamSetupCreateCommand,
  makeCamSetupUpdateCommand,
  makeCamSetupDeleteCommand,
  makeCamMachineSettingsSetCommand,
  makeCamCaptureFaceReferenceCommand,
  makeCamCaptureEdgeReferenceCommand,
  makeCamCapturePointCommand,
  makeCamWcsSetFaceCommand,
  makeCamStockSetCommand,
  makeCamToolAddCommand,
  makeCamToolUpdateCommand,
  makeCamToolDeleteCommand,
  makeCamOperationCreateCommand,
  makeCamOperationUpdateCommand,
  makeCamOperationDeleteCommand,
  makeCamOperationSetScopeCommand,
  makeCamOperationGenerateCommand,
  makeCamOperationPreviewCommand,
  makeCamPostProcessorSetCommand,
  makeCamPostListCommand,
  makeCamPostImportCommand,
  makeCamMachineListCommand,
  makeCamMachineSaveCommand,
  makeCamToolLibraryListCommand,
  makeCamToolLibrarySaveCommand,
  makeCamToolParseTextCommand,
  makeCamToolExportTextCommand,
  makeCamToolParseFileCommand,
  makeCamToolImportFileCommand,
  makeCamToolExportFileCommand,
  makeCamExportGcodeCommand,
  makeCamExportGcodeTextCommand,
  makeAddBoxFeatureCommand,
  makeAddCylinderFeatureCommand,
  makeAddSketchArcCommand,
  makeAddSketchFilletCommand,
  makeAddSketchChamferCommand,
  makeUpdateSketchChamferCommand,
  makeDeleteSketchChamferCommand,
  makeAddSketchEllipseCommand,
  makeAddSketchSlotCommand,
  makeAddSketchSplineCommand,
  makeUpdateSketchSlotCommand,
  makeExtendSketchEntityCommand,
  makeOffsetSketchEntityCommand,
  makeTransformSketchEntitiesCommand,
  makeCreateLinearArrayCommand,
  makeCreateCircularArrayCommand,
  makeAddSketchTextCommand,
  makeAddSketchPointCommand,
  makeUpdateSketchFilletRadiusCommand,
  makeUpdateSketchTextCommand,
  makeDeleteSketchFilletCommand,
  makeMergeCoincidentSketchPointsCommand,
  makeDeleteSketchTextCommand,
  makeDeleteSketchDimensionCommand,
  makeToggleSketchDimensionDrivenCommand,
  makeTrimSketchEntityCommand,
  makeTrimSketchStrokeCommand,
  makeCornerTrimSketchEntitiesCommand,
  makeSplitSketchEntityCommand,
  makeUpdateSketchDimensionDisplayCommand,
  makeUpdateSketchDimensionLabelPositionCommand,
  makeAddParameterCommand,
  makeUpdateParameterCommand,
  makeDeleteParameterCommand,
  makeUpdateSelectionFilterCommand,
  makeDeleteSketchSelectionCommand,
  makeAddSketchCircleCommand,
  makeAddSketchPolygonCommand,
  makeAddSketchLineCommand,
  makeSetSketchLineConstructionCommand,
  makeSetSketchMidpointAnchorCommand,
  makeSetSketchVertexLineAnchorCommand,
  makeAddSketchAngleDimensionCommand,
  makeAddSketchDistanceDimensionCommand,
  makeAddSketchLineLengthDimensionCommand,
  makeAddSketchLineAngleDimensionCommand,
  makeAddSketchArcLengthDimensionCommand,
  makeAddSketchArcRadiusDimensionCommand,
  makeAddSketchCircleRadiusDimensionCommand,
  makeAddSketchVertexDistanceDimensionCommand,
  makeAddSketchPolygonRadiusDimensionCommand,
  makeAddSketchRectangleCommand,
  makeAddSketchRoundedRectangleCommand,
  makeClearSelectionCommand,
  makeDeleteFeatureCommand,
  makeExportBodyStlCommand,
  makeExportBodyStepCommand,
  makeExportDocumentCommand,
  makeExportDocumentStlCommand,
  makeExportDocumentDxfCommand,
  makeExportDocumentIgesCommand,
  makeImportStlCommand,
  makeImportDxfCommand,
  makeImportStepCommand,
  makeImportIgesCommand,
  makePcbCaptureLayerReferenceCommand,
  makePcbImportLayerCommand,
  makePcbRemoveLayerCommand,
  makePcbUpdateLayerCommand,
  makeConvertMeshToBodyCommand,
  makeDetachBodyProjectionsCommand,
  makeRemoveSketchProjectionsCommand,
  makeRedefineSketchPlaneCommand,
  makeLoadDocumentCommand,
  makeProjectEdgeIntoSketchCommand,
  makeProjectFaceIntoSketchCommand,
  makeProjectProfileIntoSketchCommand,
  makeProjectVertexIntoSketchCommand,
  makeProjectBodyIntoSketchCommand,
  makeSaveDocumentCommand,
  makeFinishSketchCommand,
  makeReenterSketchCommand,
  makeGetDocumentStateCommand,
  makeGetSessionStateCommand,
  makeGetViewportStateCommand,
  makeAutoConstrainSketchCommand,
  makePreviewAutoConstraintsCommand,
  makeGetSketchDiagnosticsCommand,
  makeGetSketchProfilesCommand,
  makePingCommand,
  makeRedoCommand,
  makeUndoManyCommand,
  makeUndoBeginGroupCommand,
  makeUndoEndGroupCommand,
  makeUndoAbortAllGroupsCommand,
  makeUndoAbortGroupCommand,
  makeSetUndoLimitCommand,
  makeSelectSketchProfileCommand,
  makeSelectSketchProfileByEntityCommand,
  makeSelectSketchDimensionCommand,
  makeSelectSketchEntityCommand,
  makeSelectSketchRectCommand,
  makeSelectSketchProfilesRectCommand,
  makeSelectSketchVertexCommand,
  makeSetTimelineCursorCommand,
  makeRenameFeatureCommand,
  makeSetFeatureSuppressedCommand,
  makeSelectFeatureCommand,
  makeSelectReferenceCommand,
  makeSelectFaceCommand,
  makeSelectEdgeCommand,
  makeSelectVertexCommand,
  makeSetBodyColorCommand,
  makeSetFaceColorCommand,
  makeClearBodyColorCommand,
  makeClearFaceColorCommand,
  makeClearAppearanceOverridesCommand,
  makeCreateFilletCommand,
  makeUpdateFilletEdgesCommand,
  makeUpdateFilletRadiusCommand,
  makeUpdateChamferEdgesCommand,
  makeCreateChamferCommand,
  makeUpdateChamferDistanceCommand,
  makeConfirmFilletCommand,
  makeConfirmChamferCommand,
  makeCreateShellCommand,
  makeUpdateShellThicknessCommand,
  makeConfirmShellCommand,
  makeCreateOffsetPlaneCommand,
  makeCreateMidplaneCommand,
  makeCreateTangentPlaneCommand,
  makeCreateAnglePlaneCommand,
  makeCreateConstructionAxisCommand,
  makeCreateConstructionPointCommand,
  makeCreateFastenerCommand,
  makeCreateHelixCommand,
  makeCreateHoleCommand,
  makeCreateBodyCopyCommand,
  makeCreateMoveCommand,
  makeCreateThreadCommand,
  makeConfirmHoleCommand,
  makeConfirmMoveCommand,
  makeConfirmThreadCommand,
  makeUpdateFastenerParametersCommand,
  makeUpdateHelixParametersCommand,
  makeUpdateHoleParametersCommand,
  makeUpdateMoveParametersCommand,
  makeUnlinkBodyCopyCommand,
  makeUpdateThreadParametersCommand,
  makeUpdateOffsetPlaneCommand,
  makeUpdateAnglePlaneCommand,
  makeSetSketchCoincidentConstraintCommand,
  makeDeleteSketchCoincidentConstraintCommand,
  makeSetSketchCollinearConstraintCommand,
  makeSetSketchSymmetricConstraintCommand,
  makeSetSketchTangentPairConstraintCommand,
  makeSetSketchEqualLengthConstraintCommand,
  makeSetSketchMidpointConstraintCommand,
  makeSetSketchParallelConstraintCommand,
  makeSetSketchPerpendicularConstraintCommand,
  makeSetSketchTangentConstraintCommand,
  makeStartMirrorPreviewCommand,
  makeUpdateMirrorPreviewAxisCommand,
  makeUpdateMirrorPreviewObjectsCommand,
  makeCommitMirrorPreviewCommand,
  makeCancelMirrorPreviewCommand,
  makeSetSketchVertexFixedCommand,
  makeExtrudeFaceCommand,
  makeExtrudeOpenEntitiesCommand,
  makeExtrudeProfileCommand,
  makeSetSketchLineConstraintCommand,
  makeClearSketchLineConstraintsCommand,
  makeSetSketchToolCommand,
  makeStartSketchOnPlaneCommand,
  makeStartSketchOnFaceCommand,
  makeUndoCommand,
  makeUpdateSketchArcRadiusCommand,
  makeUpdateSketchCircleCommand,
  makeUpdateSketchDimensionCommand,
  makeUpdateSketchLineCommand,
  makeUpdateSketchVertexCommand,
  makeMoveSketchEntitiesCommand,
  makeUpdateBoxFeatureCommand,
  makeUpdateCylinderFeatureCommand,
  makeUpdateExtrudeDepthCommand,
  makeUpdateExtrudeModeCommand,
  makeUpdateExtrudeParametersCommand,
  makeUpdateExtrudeProfilesCommand,
  makeUpdateExtrudeTargetBodyCommand,
  makeLoftProfilesCommand,
  makeRevolveProfileCommand,
  makeUpdateRevolveAngleCommand,
  makeUpdateRevolveAxisCommand,
  makeUpdateRevolveProfileCommand,
  makeSweepProfileCommand,
  makeUpdateSweepPathCommand,
  makeUpdateSweepProfileCommand,
  makeUpdateLoftProfilesCommand,
  makeUpdateLoftRuledCommand,
  makeUiLogEntry,
  writeLogToConsole,
} from "@/lib";
import type {
  AnnotationExtension,
  CamOperation,
  CamOperationPayload,
  CamSetup,
  CoreCommand,
  Drawing,
  DrawingAnnotationKind,
  DrawingAnnotationPreviewPayload,
  DrawingDimensionPreviewPayload,
  DrawingSheet,
  DrawingTemplate,
  DrawingView,
  DrawingViewPreviewPayload,
  SectionDefinition,
  TitleBlock,
  ExtrudeAdvancedParameters,
  EdgeAttestation,
  FaceAttestation,
  ExtrudeFeatureParameters,
  ExtrudeMode,
  FastenerFeatureParameters,
  HelixFeatureParameters,
  HoleFeatureParameters,
  LaserMachineSettings,
  PcbLayerAttestation,
  MachineDefinition,
  MoveFeatureParameters,
  PointAttestation,
  PostProcessor,
  SelectionFilterUpdate,
  StockDefinition,
  ThreadFeatureParameters,
  ToolEntry,
} from "@/types";

import { useCadCoreStore } from "@/state";
import type { BusyOperationKind } from "@/state";
import {
  readSketchSnapshot,
  summarizeAutoConstrainRun,
} from "@/app/autoConstrainSummary";
import { SketchTool } from "@/types";
import type { DocumentState } from "@/types/ipc";
import {
  drawingTemplateSchema,
  drawingViewPreviewResultSchema,
} from "@/lib/schemas/ipc/drawingSchema";
import {
  sendAndRefreshSessionViewport,
  sendAndRefreshViewport,
  sendAndRefreshSession,
} from "./cadCoreCommandRefresh";
import { reportCoreError } from "./coreLogReporting";
import { useCadCoreEventBridge } from "./useCadCoreEventBridge";
import type { SketchPlaneFramePayload } from "@/lib/ipc/sketchCommands";
import { coalesceAsync } from "@/lib/coalesceAsync";
import { fileNameFromPath } from "@/utils/operationProgress";

// Let the browser paint the result before lifting the busy overlay: the
// command resolves when the payload arrives, which is before the scene has
// rebuilt, and an overlay that disappears onto a still-blank viewport reads
// as a crash rather than a finish.
function afterNextPaint(): Promise<void> {
  if (typeof requestAnimationFrame !== "function") {
    return Promise.resolve();
  }
  return new Promise((resolve) => {
    requestAnimationFrame(() => requestAnimationFrame(() => resolve()));
  });
}

// Wrap a long-running command so the window shows what it is waiting for.
// `sources` are the core log tags whose messages become the overlay's stage
// line ("Read 1091 solid(s): 1091 named, 359 coloured") while the command is
// still running.
async function runBusyOperation<T>(
  operation: {
    kind: BusyOperationKind;
    // Omitted for work with no file behind it (a mesh conversion); the
    // overlay then shows the kind's label alone.
    filePath?: string;
    sources?: string[];
  },
  run: () => Promise<T>,
): Promise<T> {
  useCadCoreStore.getState().beginBusyOperation({
    kind: operation.kind,
    fileName: operation.filePath ? fileNameFromPath(operation.filePath) : undefined,
    sources: operation.sources,
  });
  try {
    return await run();
  } finally {
    await afterNextPaint();
    useCadCoreStore.getState().endBusyOperation();
  }
}

// One core launch at a time, for the whole app.
//
// React 18 StrictMode mounts effects twice in development, so the auto-start in
// useAppLifecycleEffects fires twice with a few milliseconds between the calls,
// and the header's Start button can be clicked while a start is still in flight
// (its own comment notes the race). Each call reached Rust as its own
// `start_cad_core`, and the shell restarts a core that is already running — so
// the log showed "Starting cad_core from ..." twice with "cad_core already
// running — restarting with the current binary" between them: a wasted launch,
// the first core killed, and any command already sent to it lost.
//
// Module scope (not a ref) so the guard also covers the StrictMode remount.
const startCoreOnce = coalesceAsync(async () => {
  const { addLogEntry, addMessage, setStatus } = useCadCoreStore.getState();
  setStatus("starting");
  try {
    const result = await startCadCore();
    const entry = makeUiLogEntry("info", "desktop_ui", `start: ${result}`);
    writeLogToConsole(entry);
    addLogEntry(entry);
    addMessage(`start: ${result}`);
  } catch (error) {
    reportCoreError(
      { addLogEntry, addMessage, setStatus },
      "desktop_ui",
      `start failed: ${String(error)}`,
    );
  }
});

export function useCadCore() {
  const addMessage = useCadCoreStore((state) => state.addMessage);
  const addLogEntry = useCadCoreStore((state) => state.addLogEntry);
  const setStatus = useCadCoreStore((state) => state.setStatus);

  useCadCoreEventBridge();

  return {
    start: startCoreOnce,
    ping: async () => {
      await sendCoreCommand(makePingCommand());
    },
    createDocument: async () => {
      await sendAndRefreshSessionViewport(makeCreateDocumentCommand());
    },
    refreshDocument: async () => {
      await sendCoreCommand(makeGetDocumentStateCommand());
    },
    refreshSession: async () => {
      await sendCoreCommand(makeGetSessionStateCommand());
    },
    refreshViewport: async () => {
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    exportDocument: async (filePath: string) => {
      await sendCoreCommand(makeExportDocumentCommand(filePath));
    },
    exportDocumentStl: async (filePath: string) => {
      await sendCoreCommand(makeExportDocumentStlCommand(filePath));
    },
    exportDocumentDxf: async (filePath: string) => {
      await sendCoreCommand(makeExportDocumentDxfCommand(filePath));
    },
    exportDocumentIges: async (filePath: string) => {
      await sendCoreCommand(makeExportDocumentIgesCommand(filePath));
    },
    exportBodyStl: async (filePath: string, bodyId: string) => {
      await sendCoreCommand(makeExportBodyStlCommand(filePath, bodyId));
    },
    exportBodyStep: async (filePath: string, bodyId: string) => {
      await sendCoreCommand(makeExportBodyStepCommand(filePath, bodyId));
    },
    saveDocument: async (filePath: string) => {
      await sendCoreCommand(makeSaveDocumentCommand(filePath));
    },
    loadDocument: async (filePath: string) => {
      await runBusyOperation(
        { kind: "load_document", filePath },
        async () => {
          // Awaited so the overlay covers the load (a saved 1,092-body board is
          // a 1 MB document plus a 28 MB viewport): `sendCoreCommand` only
          // writes to stdin and returns, which made this a millisecond.
          await sendCoreCommandAwaited(
            makeLoadDocumentCommand(filePath) as CoreCommand & { id: string },
          );
          await sendCoreCommand(makeGetSessionStateCommand());
          await sendCoreCommandAwaited(
            makeGetViewportStateCommand() as CoreCommand & { id: string },
          );
        },
      );
    },
    importStl: async (filePath: string, scale = 1.0) => {
      await runBusyOperation(
        { kind: "import_stl", filePath, sources: ["mesh_import"] },
        () =>
          sendAndRefreshSessionViewport(
            makeImportStlCommand(filePath, scale),
          ),
      );
    },
    importDxf: async (filePath: string, planeId?: string) => {
      await runBusyOperation(
        { kind: "import_dxf", filePath, sources: ["dxf_import"] },
        () =>
          sendAndRefreshSessionViewport(
            makeImportDxfCommand(filePath, planeId),
          ),
      );
    },
    importStep: async (filePath: string) => {
      // AWAITED, not fire-and-forget. `sendCoreCommand` only writes the line to
      // the core's stdin and resolves immediately, so a busy operation built on
      // it lasted milliseconds and the overlay never showed: the 13 s import ran
      // after the veil had already gone. Awaiting the correlated reply makes the
      // overlay cover exactly the work, including the viewport build.
      await runBusyOperation(
        { kind: "import_step", filePath, sources: ["step_import"] },
        async () => {
          await sendCoreCommandAwaited(
            makeImportStepCommand(filePath) as CoreCommand & { id: string },
          );
          await sendCoreCommand(makeGetSessionStateCommand());
          await sendCoreCommandAwaited(
            makeGetViewportStateCommand() as CoreCommand & { id: string },
          );
        },
      );
    },
    importIges: async (filePath: string) => {
      await runBusyOperation(
        { kind: "import_iges", filePath, sources: ["iges_import"] },
        async () => {
          await sendCoreCommandAwaited(
            makeImportIgesCommand(filePath) as CoreCommand & { id: string },
          );
          await sendCoreCommand(makeGetSessionStateCommand());
          await sendCoreCommandAwaited(
            makeGetViewportStateCommand() as CoreCommand & { id: string },
          );
        },
      );
    },
    // PCB fabrication layers. Imports are additive: the caller imports each
    // file of a Gerber set in turn, and the layer table reads the resulting
    // `pcb_layer` features back out of the document state.
    pcbImportLayer: async (filePath: string, role?: string) => {
      await runBusyOperation(
        { kind: "import_pcb", filePath, sources: ["pcb_import"] },
        () =>
          sendAndRefreshSessionViewport(
            makePcbImportLayerCommand(filePath, role),
          ),
      );
    },
    pcbUpdateLayer: async (
      featureId: string,
      options: { role?: string; mirrorX?: boolean } = {},
    ) => {
      await sendAndRefreshSessionViewport(
        makePcbUpdateLayerCommand(featureId, options),
      );
    },
    pcbRemoveLayer: async (featureId: string) => {
      await sendAndRefreshSessionViewport(
        makePcbRemoveLayerCommand(featureId),
      );
    },
    // Converting a mesh is the one mesh operation that can run for tens of
    // seconds: sewer + MakeSolid + ShapeFix_Solid + UnifySameDomain, measured
    // at 5.5 s for a single 10 480-triangle STL and far longer on a dense one.
    // It used to be fire-and-forget, so the window looked hung for the whole
    // time and the core's own narration never reached the overlay. Awaiting the
    // reply also lets a REFUSAL (a mesh too faceted to become an editable body,
    // see kMaxConvertedFaceCount in the core) throw instead of being reported
    // as a successful conversion.
    convertMeshToBody: async (bodyId: string) => {
      await runBusyOperation(
        { kind: "convert_mesh", sources: ["mesh_import"] },
        async () => {
          const response = await sendCoreCommandAwaited(
            makeConvertMeshToBodyCommand(bodyId) as CoreCommand & {
              id: string;
            },
          );
          // An error event arrives on the same id as a normal reply; the store
          // has already toasted it, this only stops the caller from claiming
          // success.
          if (response["type"] === "error") {
            const payload = response["payload"] as
              | { message?: string }
              | undefined;
            throw new Error(
              payload?.message ?? "The mesh could not be converted to a body",
            );
          }
          await sendCoreCommand(makeGetSessionStateCommand());
          await sendCoreCommandAwaited(
            makeGetViewportStateCommand() as CoreCommand & { id: string },
          );
        },
      );
    },
    detachBodyProjections: async (bodyId: string) => {
      await sendAndRefreshSessionViewport(
        makeDetachBodyProjectionsCommand(bodyId),
      );
    },
    projectBodyIntoSketch: async (
      bodyId: string,
      mode: "section" | "silhouette",
    ) => {
      await sendAndRefreshSessionViewport(
        makeProjectBodyIntoSketchCommand(bodyId, mode),
      );
    },
    projectFaceIntoSketch: async (faceId: string) => {
      await sendAndRefreshSessionViewport(
        makeProjectFaceIntoSketchCommand(faceId),
      );
    },
    projectProfileIntoSketch: async (profileId: string) => {
      await sendAndRefreshSessionViewport(
        makeProjectProfileIntoSketchCommand(profileId),
      );
    },
    projectEdgeIntoSketch: async (edgeId: string) => {
      await sendAndRefreshSessionViewport(
        makeProjectEdgeIntoSketchCommand(edgeId),
      );
    },
    projectVertexIntoSketch: async (vertexId: string) => {
      await sendAndRefreshSessionViewport(
        makeProjectVertexIntoSketchCommand(vertexId),
      );
    },
    addBoxFeature: async (width: number, height: number, depth: number) => {
      await sendAndRefreshSessionViewport(
        makeAddBoxFeatureCommand(width, height, depth),
      );
    },
    addCylinderFeature: async (radius: number, height: number) => {
      await sendAndRefreshSessionViewport(
        makeAddCylinderFeatureCommand(radius, height),
      );
    },
    updateBoxFeature: async (
      featureId: string,
      width: number,
      height: number,
      depth: number,
    ) => {
      await sendAndRefreshSessionViewport(
        makeUpdateBoxFeatureCommand(featureId, width, height, depth),
      );
    },
    updateCylinderFeature: async (
      featureId: string,
      radius: number,
      height: number,
    ) => {
      await sendAndRefreshSessionViewport(
        makeUpdateCylinderFeatureCommand(featureId, radius, height),
      );
    },
    updateExtrudeDepth: async (featureId: string, depth: number) => {
      await sendAndRefreshSessionViewport(
        makeUpdateExtrudeDepthCommand(featureId, depth),
      );
    },
    renameFeature: async (featureId: string, name: string) => {
      // Rename changes the body label, which the UI reads from the viewport
      // snapshot (selection readout + target pickers), so keep the viewport
      // refetch here.  The geometry_revision signal still marks it as
      // shape-unchanged for future consumers.
      await sendAndRefreshSessionViewport(
        makeRenameFeatureCommand(featureId, name),
      );
    },
    setFeatureSuppressed: async (featureId: string, suppressed: boolean) => {
      await sendAndRefreshSessionViewport(
        makeSetFeatureSuppressedCommand(featureId, suppressed),
      );
    },
    deleteFeature: async (featureId: string) => {
      await sendAndRefreshSessionViewport(makeDeleteFeatureCommand(featureId));
    },
    undo: async () => {
      // Awaited + correlated (D7): the undo's own document_state
      // reply settles this promise, so callers never read a stale
      // store copy. The viewport refresh follows fire-and-forget.
      await sendCoreCommandAwaited(
        makeUndoCommand() as CoreCommand & { id: string },
      );
      sendCoreCommand(makeGetViewportStateCommand());
    },
    redo: async () => {
      await sendCoreCommandAwaited(
        makeRedoCommand() as CoreCommand & { id: string },
      );
      sendCoreCommand(makeGetViewportStateCommand());
    },
    undoMany: async (count: number) => {
      // History-dropdown multi-undo; negative count = redo direction.
      await sendCoreCommandAwaited(
        makeUndoManyCommand(count) as CoreCommand & { id: string },
      );
      sendCoreCommand(makeGetViewportStateCommand());
    },
    beginUndoGroup: async (name: string) => {
      await sendCoreCommandAwaited(
        makeUndoBeginGroupCommand(name) as CoreCommand & { id: string },
      );
    },
    endUndoGroup: async () => {
      await sendCoreCommandAwaited(
        makeUndoEndGroupCommand() as CoreCommand & { id: string },
      );
      sendCoreCommand(makeGetViewportStateCommand());
    },
    abortUndoGroup: async () => {
      // Cancel semantics (D4): the group's start snapshot is restored
      // and the session leaves no trace.
      await sendCoreCommandAwaited(
        makeUndoAbortGroupCommand() as CoreCommand & { id: string },
      );
      sendCoreCommand(makeGetViewportStateCommand());
    },
    abortAllUndoGroups: async () => {
      // "Cancel Sketch" (D4): rolls back the entire sketch edit
      // session — nested draft groups included — to the snapshot taken
      // when the session was entered.  No trace in the history.
      await sendCoreCommandAwaited(
        makeUndoAbortAllGroupsCommand() as CoreCommand & { id: string },
      );
      sendCoreCommand(makeGetViewportStateCommand());
    },
    setUndoLimit: async (limit: number) => {
      await sendCoreCommandAwaited(
        makeSetUndoLimitCommand(limit) as CoreCommand & { id: string },
      );
    },
    setTimelineCursor: async (includedActionCount: number) => {
      await sendAndRefreshViewport(
        makeSetTimelineCursorCommand(includedActionCount),
      );
    },
    selectFeature: async (featureId: string) => {
      await sendAndRefreshViewport(makeSelectFeatureCommand(featureId));
    },
    selectReference: async (referenceId: string) => {
      await sendAndRefreshViewport(makeSelectReferenceCommand(referenceId));
    },
    selectFace: async (faceId: string) => {
      await sendAndRefreshViewport(makeSelectFaceCommand(faceId));
    },
    selectEdge: async (edgeId: string, additive: boolean = false) => {
      await sendAndRefreshViewport(makeSelectEdgeCommand(edgeId, additive));
    },
    selectVertex: async (vertexId: string, additive: boolean = false) => {
      await sendAndRefreshViewport(makeSelectVertexCommand(vertexId, additive));
    },
    setBodyColor: async (bodyId: string, color: string) => {
      await sendAndRefreshSession(makeSetBodyColorCommand(bodyId, color));
    },
    setFaceColor: async (faceId: string, color: string) => {
      await sendAndRefreshSession(makeSetFaceColorCommand(faceId, color));
    },
    clearBodyColor: async (bodyId: string) => {
      await sendAndRefreshSession(makeClearBodyColorCommand(bodyId));
    },
    clearFaceColor: async (faceId: string) => {
      await sendAndRefreshSession(makeClearFaceColorCommand(faceId));
    },
    clearAppearanceOverrides: async () => {
      await sendAndRefreshSession(makeClearAppearanceOverridesCommand());
    },
    createFillet: async (edgeIds: readonly string[], radius: number) => {
      await sendAndRefreshSessionViewport(
        makeCreateFilletCommand(edgeIds, radius),
      );
    },
    updateFilletRadius: async (featureId: string, radius: number) => {
      await sendAndRefreshSessionViewport(
        makeUpdateFilletRadiusCommand(featureId, radius),
      );
    },
    updateFilletEdges: async (
      featureId: string,
      edgeIds: readonly string[],
    ) => {
      await sendAndRefreshSessionViewport(
        makeUpdateFilletEdgesCommand(featureId, edgeIds),
      );
    },
    createChamfer: async (edgeIds: readonly string[], distance: number) => {
      await sendAndRefreshSessionViewport(
        makeCreateChamferCommand(edgeIds, distance),
      );
    },
    updateChamferDistance: async (featureId: string, distance: number) => {
      await sendAndRefreshSessionViewport(
        makeUpdateChamferDistanceCommand(featureId, distance),
      );
    },
    updateChamferEdges: async (
      featureId: string,
      edgeIds: readonly string[],
    ) => {
      await sendAndRefreshSessionViewport(
        makeUpdateChamferEdgesCommand(featureId, edgeIds),
      );
    },
    confirmFillet: async (featureId: string) => {
      await sendAndRefreshSessionViewport(makeConfirmFilletCommand(featureId));
    },
    confirmChamfer: async (featureId: string) => {
      await sendAndRefreshSessionViewport(makeConfirmChamferCommand(featureId));
    },
    createShell: async (faceId: string, thickness: number) => {
      await sendAndRefreshSessionViewport(
        makeCreateShellCommand(faceId, thickness),
      );
    },
    updateShellThickness: async (featureId: string, thickness: number) => {
      await sendAndRefreshSessionViewport(
        makeUpdateShellThicknessCommand(featureId, thickness),
      );
    },
    confirmShell: async (featureId: string) => {
      await sendAndRefreshSessionViewport(makeConfirmShellCommand(featureId));
    },
    createOffsetPlane: async (sourcePlaneId: string, offset: number) => {
      await sendAndRefreshSessionViewport(
        makeCreateOffsetPlaneCommand(sourcePlaneId, offset),
      );
    },
    createMidplane: async (sourcePlaneIds: [string, string]) => {
      await sendAndRefreshSessionViewport(
        makeCreateMidplaneCommand(sourcePlaneIds),
      );
    },
    createTangentPlane: async (sourceFaceId: string) => {
      await sendAndRefreshSessionViewport(
        makeCreateTangentPlaneCommand(sourceFaceId),
      );
    },
    createAnglePlane: async (
      sourcePlaneId: string,
      sourceAxisId: string,
      angleDegrees: number,
    ) => {
      await sendAndRefreshSessionViewport(
        makeCreateAnglePlaneCommand(sourcePlaneId, sourceAxisId, angleDegrees),
      );
    },
    createConstructionAxis: async (sourceId: string) => {
      await sendCoreCommand(makeCreateConstructionAxisCommand(sourceId));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    createConstructionPoint: async (sourceId: string) => {
      await sendCoreCommand(makeCreateConstructionPointCommand(sourceId));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    createHole: async (
      faceId: string,
      center: { x: number; y: number; z: number },
      parameters: Partial<HoleFeatureParameters> = {},
    ) => {
      await sendCoreCommand(makeCreateHoleCommand(faceId, center, parameters));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateHoleParameters: async (
      featureId: string,
      parameters: Partial<HoleFeatureParameters>,
    ) => {
      await sendCoreCommand(makeUpdateHoleParametersCommand(featureId, parameters));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    confirmHole: async (featureId: string) => {
      await sendCoreCommand(makeConfirmHoleCommand(featureId));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    createHelix: async (
      axisSourceId: string,
      parameters: Partial<HelixFeatureParameters> = {},
    ) => {
      await sendCoreCommand(makeCreateHelixCommand(axisSourceId, parameters));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateHelixParameters: async (
      featureId: string,
      parameters: Partial<HelixFeatureParameters>,
    ) => {
      await sendCoreCommand(makeUpdateHelixParametersCommand(featureId, parameters));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    createThread: async (parameters: Partial<ThreadFeatureParameters>) => {
      await sendCoreCommand(makeCreateThreadCommand(parameters));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateThreadParameters: async (
      featureId: string,
      parameters: Partial<ThreadFeatureParameters>,
    ) => {
      await sendCoreCommand(makeUpdateThreadParametersCommand(featureId, parameters));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    confirmThread: async (featureId: string) => {
      await sendCoreCommand(makeConfirmThreadCommand(featureId));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    createFastener: async (
      parameters: Partial<FastenerFeatureParameters> = {},
    ) => {
      await sendCoreCommand(makeCreateFastenerCommand(parameters));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateFastenerParameters: async (
      featureId: string,
      parameters: Partial<FastenerFeatureParameters>,
    ) => {
      await sendCoreCommand(
        makeUpdateFastenerParametersCommand(featureId, parameters),
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    createMove: async (
      targetBodyId: string,
      parameters: Partial<MoveFeatureParameters> = {},
    ) => {
      await sendCoreCommand(makeCreateMoveCommand(targetBodyId, parameters));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    createBodyCopy: async (
      sourceBodyId: string,
      copyMode: "linked" | "standalone" = "linked",
    ) => {
      await sendCoreCommand(makeCreateBodyCopyCommand(sourceBodyId, copyMode));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    unlinkBodyCopy: async (featureId: string) => {
      await sendCoreCommand(makeUnlinkBodyCopyCommand(featureId));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    removeSketchProjections: async (
      featureId: string,
      keepGeometry: boolean,
    ) => {
      await sendCoreCommand(
        makeRemoveSketchProjectionsCommand(featureId, keepGeometry),
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    redefineSketchPlane: async (featureId: string, planeId: string) => {
      await sendCoreCommand(
        makeRedefineSketchPlaneCommand(featureId, planeId),
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateMoveParameters: async (
      featureId: string,
      parameters: Partial<MoveFeatureParameters>,
    ) => {
      await sendCoreCommand(
        makeUpdateMoveParametersCommand(featureId, parameters),
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    confirmMove: async (featureId: string) => {
      await sendCoreCommand(makeConfirmMoveCommand(featureId));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateOffsetPlane: async (featureId: string, offset: number) => {
      await sendCoreCommand(makeUpdateOffsetPlaneCommand(featureId, offset));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateAnglePlane: async (featureId: string, angleDegrees: number) => {
      await sendCoreCommand(
        makeUpdateAnglePlaneCommand(featureId, angleDegrees),
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    startSketchOnPlane: async (referenceId: string) => {
      await sendCoreCommand(makeStartSketchOnPlaneCommand(referenceId));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    startSketchOnFace: async (
      faceId: string,
      planeFrame: SketchPlaneFramePayload,
    ) => {
      await sendCoreCommand(makeStartSketchOnFaceCommand(faceId, planeFrame));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    setSketchTool: async (tool: SketchTool) => {
      await sendCoreCommand(makeSetSketchToolCommand(tool));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateSketchLine: async (
      lineId: string,
      startX: number,
      startY: number,
      endX: number,
      endY: number,
    ) => {
      await sendCoreCommand(
        makeUpdateSketchLineCommand(lineId, startX, startY, endX, endY),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateSketchPoint: async (
      vertexId: string,
      x: number,
      y: number,
      bindToVertexId?: string,
    ) => {
      await sendCoreCommand({
        ...makeUpdateSketchVertexCommand(vertexId, x, y, bindToVertexId),
        include_viewport: true,
      });
      await sendCoreCommand(makeGetSessionStateCommand());
    },
    moveSketchEntities: async (params: {
      entityIds: string[];
      dx: number;
      dy: number;
      centerX: number;
      centerY: number;
      angleDeg: number;
    }) => {
      await sendCoreCommand({
        ...makeMoveSketchEntitiesCommand(params),
        include_viewport: true,
      });
      await sendCoreCommand(makeGetSessionStateCommand());
    },
    setSketchLineConstraint: async (
      lineId: string,
      constraint: "none" | "horizontal" | "vertical",
    ) => {
      await sendCoreCommand(
        makeSetSketchLineConstraintCommand(lineId, constraint),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    clearSketchLineConstraints: async (lineId: string) => {
      await sendCoreCommand(
        makeClearSketchLineConstraintsCommand(lineId),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    setSketchEqualLengthConstraint: async (
      lineId: string,
      otherLineId: string | null,
    ) => {
      await sendCoreCommand(
        makeSetSketchEqualLengthConstraintCommand(lineId, otherLineId),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    setSketchPerpendicularConstraint: async (
      lineId: string,
      otherLineId: string | null,
    ) => {
      await sendCoreCommand(
        makeSetSketchPerpendicularConstraintCommand(lineId, otherLineId),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    setSketchCollinearConstraint: async (
      lineId: string,
      otherLineId: string,
    ) => {
      await sendCoreCommand(
        makeSetSketchCollinearConstraintCommand(lineId, otherLineId),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    setSketchMidpointConstraint: async (
      vertexId: string,
      lineId: string,
    ) => {
      await sendCoreCommand(
        makeSetSketchMidpointConstraintCommand(vertexId, lineId),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },    setSketchSymmetricConstraint: async (
      pointId: string,
      otherPointId: string,
      axisLineId: string,
    ) => {
      await sendCoreCommand(
        makeSetSketchSymmetricConstraintCommand(
          pointId,
          otherPointId,
          axisLineId,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    setSketchTangentPairConstraint: async (firstId: string, secondId: string) => {
      await sendCoreCommand(
        makeSetSketchTangentPairConstraintCommand(firstId, secondId),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },    setSketchTangentConstraint: async (lineId: string, circleId: string) => {
      await sendCoreCommand(
        makeSetSketchTangentConstraintCommand(lineId, circleId),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    // Mirror tool — five-call lifecycle. Start opens the panel,
    // update_* drive the live preview, commit/cancel finish.
    startMirrorPreview: async () => {
      await sendCoreCommand(makeStartMirrorPreviewCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateMirrorPreviewAxis: async (axisLineId: string | null) => {
      await sendCoreCommand(makeUpdateMirrorPreviewAxisCommand(axisLineId));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateMirrorPreviewObjects: async (objectIds: string[]) => {
      await sendCoreCommand(makeUpdateMirrorPreviewObjectsCommand(objectIds));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    commitMirrorPreview: async (persistent: boolean = false) => {
      await sendCoreCommand(makeCommitMirrorPreviewCommand(persistent));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    cancelMirrorPreview: async () => {
      await sendCoreCommand(makeCancelMirrorPreviewCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    setSketchParallelConstraint: async (
      lineId: string,
      otherLineId: string | null,
    ) => {
      await sendCoreCommand(
        makeSetSketchParallelConstraintCommand(lineId, otherLineId),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    setSketchCoincidentConstraint: async (
      vertexId: string,
      otherVertexId: string,
    ) => {
      await sendCoreCommand(
        makeSetSketchCoincidentConstraintCommand(vertexId, otherVertexId),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    setSketchPointFixed: async (vertexId: string, isFixed: boolean) => {
      await sendCoreCommand(makeSetSketchVertexFixedCommand(vertexId, isFixed));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    deleteSketchCoincidentConstraint: async (constraintId: string) => {
      await sendCoreCommand(
        makeDeleteSketchCoincidentConstraintCommand(constraintId),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateSketchCircle: async (
      circleId: string,
      centerX: number,
      centerY: number,
      radius: number,
    ) => {
      await sendCoreCommand({
        ...makeUpdateSketchCircleCommand(circleId, centerX, centerY, radius),
        include_viewport: true,
      });
    },
    updateSketchArcRadius: async (arcId: string, radius: number) => {
      await sendCoreCommand({
        ...makeUpdateSketchArcRadiusCommand(arcId, radius),
        include_viewport: true,
      });
    },
    updateSketchDimension: async (dimensionId: string, value: number | string) => {
      await sendCoreCommand(
        makeUpdateSketchDimensionCommand(dimensionId, value),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateSketchDimensionLabelPosition: async (
      dimensionId: string,
      labelX: number,
      labelY: number,
    ) => {
      await sendCoreCommand(
        makeUpdateSketchDimensionLabelPositionCommand(
          dimensionId,
          labelX,
          labelY,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchLine: async (
      startX: number,
      startY: number,
      endX: number,
      endY: number,
      isConstruction = false,
      lineType?: "centerline" | "infinite" | "",
    ) => {
      await sendCoreCommand(
        makeAddSketchLineCommand(
          startX,
          startY,
          endX,
          endY,
          isConstruction,
          lineType,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    setSketchLineConstruction: async (
      lineId: string,
      isConstruction: boolean,
    ) => {
      await sendCoreCommand(
        makeSetSketchLineConstructionCommand(lineId, isConstruction),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    setSketchMidpointAnchor: async (vertexId: string, hostLineId: string) => {
      await sendCoreCommand(
        makeSetSketchMidpointAnchorCommand(vertexId, hostLineId),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    setSketchPointLineAnchor: async (
      vertexId: string,
      hostLineId: string,
      t: number,
    ) => {
      await sendCoreCommand(
        makeSetSketchVertexLineAnchorCommand(vertexId, hostLineId, t),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchAngleDimension: async (
      firstLineId: string,
      secondLineId: string,
      value?: number,
    ) => {
      await sendCoreCommand(
        makeAddSketchAngleDimensionCommand(firstLineId, secondLineId, value),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchVertexDistanceDimension: async (
      vertexAId: string,
      vertexBId: string,
      axis?: "x" | "y",
    ) => {
      await sendCoreCommand(
        makeAddSketchVertexDistanceDimensionCommand(vertexAId, vertexBId, axis),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchDistanceDimension: async (
      firstEntityId: string,
      secondEntityId: string,
    ) => {
      await sendCoreCommand(
        makeAddSketchDistanceDimensionCommand(firstEntityId, secondEntityId),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchLineLengthDimension: async (lineId: string) => {
      await sendCoreCommand(
        makeAddSketchLineLengthDimensionCommand(lineId),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchLineAngleDimension: async (lineId: string) => {
      await sendCoreCommand(
        makeAddSketchLineAngleDimensionCommand(lineId),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchCircleRadiusDimension: async (
      circleId: string,
      displayAs?: string,
    ) => {
      await sendCoreCommand(
        makeAddSketchCircleRadiusDimensionCommand(circleId, displayAs),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchArcLengthDimension: async (arcId: string) => {
      await sendCoreCommand(makeAddSketchArcLengthDimensionCommand(arcId));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchArcRadiusDimension: async (arcId: string) => {
      await sendCoreCommand(
        makeAddSketchArcRadiusDimensionCommand(arcId),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchPolygonRadiusDimension: async (polygonId: string) => {
      await sendCoreCommand(
        makeAddSketchPolygonRadiusDimensionCommand(polygonId),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchRectangle: async (
      startX: number,
      startY: number,
      endX: number,
      endY: number,
      isConstruction = false,
    ) => {
      await sendCoreCommand(
        makeAddSketchRectangleCommand(
          startX,
          startY,
          endX,
          endY,
          isConstruction,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchRoundedRectangle: async (
      startX: number,
      startY: number,
      endX: number,
      endY: number,
      radius: number,
      isConstruction = false,
    ) => {
      await sendCoreCommand(
        makeAddSketchRoundedRectangleCommand(
          startX,
          startY,
          endX,
          endY,
          radius,
          isConstruction,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchCircle: async (
      centerX: number,
      centerY: number,
      radius: number,
      isConstruction = false,
    ) => {
      await sendCoreCommand(
        makeAddSketchCircleCommand(centerX, centerY, radius, isConstruction),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchCircleMode: async (
      mode: string,
      isConstruction: boolean,
      inputs: {
        p1?: [number, number];
        p2?: [number, number];
        p3?: [number, number];
        lineAId?: string;
        lineBId?: string;
        lineCId?: string;
        hint?: [number, number];
      },
    ) => {
      await sendCoreCommand(
        makeAddSketchCircleCommand(0, 0, 0, isConstruction, mode, inputs),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchPolygon: async (
      sides: number,
      mode: string,
      startX: number,
      startY: number,
      endX: number,
      endY: number,
      isConstruction = false,
    ) => {
      await sendCoreCommand(
        makeAddSketchPolygonCommand(sides, mode, startX, startY, endX, endY, isConstruction),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchArc: async (
      startX: number,
      startY: number,
      endX: number,
      endY: number,
      anchorX: number,
      anchorY: number,
      mode: "three_point" | "center_start_end",
      isConstruction = false,
    ) => {
      await sendCoreCommand(
        makeAddSketchArcCommand(
          startX,
          startY,
          endX,
          endY,
          anchorX,
          anchorY,
          mode,
          isConstruction,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchFillet: async (
      cornerPointId: string,
      entityAId: string,
      entityAKind: "line" | "arc",
      entityBId: string,
      entityBKind: "line" | "arc",
      radius: number,
    ) => {
      await sendCoreCommand(
        makeAddSketchFilletCommand(
          cornerPointId,
          entityAKind === "line" ? entityAId : "",
          entityBKind === "line" ? entityBId : "",
          radius,
          entityAKind === "arc" ? entityAId : "",
          entityBKind === "arc" ? entityBId : "",
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateSketchFilletRadius: async (filletId: string, radius: number) => {
      await sendCoreCommand(
        makeUpdateSketchFilletRadiusCommand(filletId, radius),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    deleteSketchFillet: async (filletId: string) => {
      await sendCoreCommand(makeDeleteSketchFilletCommand(filletId));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    mergeCoincidentSketchPoints: async (featureId: string) => {
      await sendCoreCommand(makeMergeCoincidentSketchPointsCommand(featureId));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchChamfer: async (
      cornerPointId: string,
      lineAId: string,
      lineBId: string,
      distanceA: number,
      distanceB: number,
      mode?: import("@/types").ChamferToolMode,
      angleDegrees?: number,
    ) => {
      await sendCoreCommand(
        makeAddSketchChamferCommand(
          cornerPointId,
          lineAId,
          lineBId,
          distanceA,
          distanceB,
          mode,
          angleDegrees,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateSketchChamfer: async (
      chamferId: string,
      distanceA: number,
      distanceB: number,
      mode?: import("@/types").ChamferToolMode,
      angleDegrees?: number,
    ) => {
      await sendCoreCommand(
        makeUpdateSketchChamferCommand(
          chamferId,
          distanceA,
          distanceB,
          mode,
          angleDegrees,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    deleteSketchChamfer: async (chamferId: string) => {
      await sendCoreCommand(makeDeleteSketchChamferCommand(chamferId));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchEllipse: async (
      centerX: number,
      centerY: number,
      axisAX: number,
      axisAY: number,
      axisBX: number,
      axisBY: number,
      isConstruction: boolean,
    ) => {
      await sendCoreCommand(
        makeAddSketchEllipseCommand(
          centerX,
          centerY,
          axisAX,
          axisAY,
          axisBX,
          axisBY,
          isConstruction,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchSpline: async (
      points: Array<{ x: number; y: number }>,
      isConstruction: boolean,
      mode?: "control" | "fit",
      degree?: number,
    ) => {
      await sendCoreCommand(
        makeAddSketchSplineCommand(points, isConstruction, mode, degree),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchSlot: async (
      centerX: number,
      centerY: number,
      length: number,
      radius: number,
      rotation: number,
      isConstruction: boolean,
      options: {
        mode?: "straight" | "arc";
        arcRadius?: number;
        startAngle?: number;
        sweepAngle?: number;
      } = {},
    ) => {
      await sendCoreCommand(
        makeAddSketchSlotCommand(
          centerX,
          centerY,
          length,
          radius,
          rotation,
          isConstruction,
          options,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateSketchSlot: async (
      slotId: string,
      centerX: number,
      centerY: number,
      length: number,
      radius: number,
      rotation: number,
    ) => {
      await sendCoreCommand(
        makeUpdateSketchSlotCommand(
          slotId,
          centerX,
          centerY,
          length,
          radius,
          rotation,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    extendSketchEntity: async (
      entityId: string,
      clickX: number,
      clickY: number,
    ) => {
      await sendCoreCommand(
        makeExtendSketchEntityCommand(entityId, clickX, clickY),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    offsetSketchEntity: async (entityId: string, distance: number) => {
      await sendCoreCommand(
        makeOffsetSketchEntityCommand(entityId, distance),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    transformSketchEntities: async (
      entityIds: string[],
      dx: number,
      dy: number,
      centerX: number,
      centerY: number,
      angleDeg: number,
      scale: number,
      copy: boolean,
    ) => {
      await sendCoreCommand(
        makeTransformSketchEntitiesCommand(
          entityIds,
          dx,
          dy,
          centerX,
          centerY,
          angleDeg,
          scale,
          copy,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    createLinearArray: async (
      entityIds: string[],
      dx: number,
      dy: number,
      count: number,
    ) => {
      await sendCoreCommand(
        makeCreateLinearArrayCommand(entityIds, dx, dy, count),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    createCircularArray: async (
      entityIds: string[],
      centerX: number,
      centerY: number,
      count: number,
      totalAngleDeg: number,
    ) => {
      await sendCoreCommand(
        makeCreateCircularArrayCommand(
          entityIds,
          centerX,
          centerY,
          count,
          totalAngleDeg,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchPoint: async (x: number, y: number) => {
      await sendCoreCommand(makeAddSketchPointCommand(x, y));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addSketchText: async (params: {
      anchorX: number;
      anchorY: number;
      text?: string;
      fontPath?: string;
      heightMm?: number;
      angleDeg?: number;
      hAlign?: "left" | "center" | "right";
      vAlign?: "top" | "middle" | "bottom";
      charSpacing?: number;
    }) => {
      await sendCoreCommand(
        makeAddSketchTextCommand({
          anchor_x: params.anchorX,
          anchor_y: params.anchorY,
          ...(params.text !== undefined ? { text: params.text } : {}),
          ...(params.fontPath !== undefined
            ? { font_path: params.fontPath }
            : {}),
          ...(params.heightMm !== undefined
            ? { height_mm: params.heightMm }
            : {}),
          ...(params.angleDeg !== undefined
            ? { angle_deg: params.angleDeg }
            : {}),
          ...(params.hAlign !== undefined ? { h_align: params.hAlign } : {}),
          ...(params.vAlign !== undefined ? { v_align: params.vAlign } : {}),
          ...(params.charSpacing !== undefined
            ? { char_spacing: params.charSpacing }
            : {}),
        }),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateSketchText: async (
      textId: string,
      patch: {
        text?: string;
        fontPath?: string;
        heightMm?: number;
        angleDeg?: number;
        anchorX?: number;
        anchorY?: number;
        hAlign?: "left" | "center" | "right";
        vAlign?: "top" | "middle" | "bottom";
        charSpacing?: number;
        pathEntityId?: string | null;
        pathOffset?: number;
      },
    ) => {
      await sendCoreCommand(
        makeUpdateSketchTextCommand(textId, {
          ...(patch.text !== undefined ? { text: patch.text } : {}),
          ...(patch.fontPath !== undefined
            ? { font_path: patch.fontPath }
            : {}),
          ...(patch.heightMm !== undefined
            ? { height_mm: patch.heightMm }
            : {}),
          ...(patch.angleDeg !== undefined
            ? { angle_deg: patch.angleDeg }
            : {}),
          ...(patch.anchorX !== undefined ? { anchor_x: patch.anchorX } : {}),
          ...(patch.anchorY !== undefined ? { anchor_y: patch.anchorY } : {}),
          ...(patch.hAlign !== undefined ? { h_align: patch.hAlign } : {}),
          ...(patch.vAlign !== undefined ? { v_align: patch.vAlign } : {}),
          ...(patch.charSpacing !== undefined
            ? { char_spacing: patch.charSpacing }
            : {}),
          ...(patch.pathEntityId !== undefined
            ? { path_entity_id: patch.pathEntityId }
            : {}),
          ...(patch.pathOffset !== undefined
            ? { path_offset: patch.pathOffset }
            : {}),
        }),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    deleteSketchText: async (textId: string) => {
      await sendCoreCommand(makeDeleteSketchTextCommand(textId));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    deleteSketchDimension: async (dimensionId: string) => {
      await sendCoreCommand(makeDeleteSketchDimensionCommand(dimensionId));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    toggleSketchDimensionDriven: async (dimensionId: string) => {
      await sendCoreCommand(makeToggleSketchDimensionDrivenCommand(dimensionId));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateSketchDimensionDisplay: async (
      dimensionId: string,
      displayAs: string,
    ) => {
      await sendCoreCommand(
        makeUpdateSketchDimensionDisplayCommand(dimensionId, displayAs),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    addParameter: async (name: string, expression: string, kind: "length" | "angle" = "length") => {
      await sendCoreCommand(makeAddParameterCommand(name, expression, kind));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateParameter: async (name: string, expression: string, kind: "length" | "angle" = "length") => {
      await sendCoreCommand(makeUpdateParameterCommand(name, expression, kind));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateSelectionFilter: async (filter: SelectionFilterUpdate) => {
      await sendCoreCommand(makeUpdateSelectionFilterCommand(filter));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    deleteParameter: async (name: string) => {
      await sendCoreCommand(makeDeleteParameterCommand(name));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    trimSketchEntity: async (
      entityId: string,
      clickX: number,
      clickY: number,
      segmentIndex?: number,
      expectedRevision?: number,
      previewId?: string,
    ) => {
      await sendCoreCommand(
        makeTrimSketchEntityCommand(
          entityId,
          clickX,
          clickY,
          segmentIndex,
          expectedRevision,
          previewId,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    trimSketchStroke: async (
      entries: ReadonlyArray<{
        entity_id: string;
        click_x: number;
        click_y: number;
      }>,
    ) => {
      if (entries.length === 0) return;
      await sendCoreCommand(makeTrimSketchStrokeCommand(entries));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    cornerTrimSketchEntities: async (
      entityAId: string,
      entityBId: string,
      clickX: number,
      clickY: number,
    ) => {
      await sendCoreCommand(
        makeCornerTrimSketchEntitiesCommand(
          entityAId,
          entityBId,
          clickX,
          clickY,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    splitSketchEntity: async (
      entityId: string,
      clickX: number,
      clickY: number,
      split2X: number,
      split2Y: number,
    ) => {
      await sendCoreCommand(
        makeSplitSketchEntityCommand(
          entityId,
          clickX,
          clickY,
          split2X,
          split2Y,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    deleteSketchSelection: async (
      entityIds: readonly string[],
      vertexIds: readonly string[],
      profileIds: readonly string[],
    ) => {
      await sendCoreCommand(
        makeDeleteSketchSelectionCommand(entityIds, vertexIds, profileIds),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    selectSketchPoint: async (vertexId: string, additive = false) => {
      await sendCoreCommand(makeSelectSketchVertexCommand(vertexId, additive));
      // No viewport refetch after a selection: the geometry does not change and
      // the UI derives the highlight from document.selected_* .  A viewport
      // state is ~2 MB on an imported sketch, and this was paid per click.
    },
    selectSketchEntity: async (entityId: string, additive = false) => {
      await sendCoreCommand(makeSelectSketchEntityCommand(entityId, additive));
    },
    selectSketchDimension: async (dimensionId: string) => {
      await sendCoreCommand(makeSelectSketchDimensionCommand(dimensionId));
    },
    selectSketchProfile: async (profileId: string, additive = false) => {
      await sendCoreCommand(makeSelectSketchProfileCommand(profileId, additive));
      // Refresh the viewport so the summaries' is_selected (and the profile
      // highlight) update immediately — the marquee path already does this,
      // but a plain click only sent the selection delta and left the viewport
      // summaries stale until some other refresh.
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    selectSketchProfileByEntity: async (
      entityId: string,
      additive = false,
      smallestOnly = false,
    ) => {
      await sendCoreCommand(
        makeSelectSketchProfileByEntityCommand(
          entityId,
          additive,
          smallestOnly,
        ),
      );
    },
    extrudeProfile: async (
      profileIds: string | readonly string[],
      depth: number,
      mode: ExtrudeMode | null = null,
      targetBodyId: string | null = null,
      parameters: Partial<ExtrudeAdvancedParameters> | null = null,
    ) => {
      await sendCoreCommand(
        makeExtrudeProfileCommand(
          profileIds,
          depth,
          mode,
          targetBodyId,
          parameters,
        ),
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    extrudeOpenEntities: async (
      entityIds: readonly string[],
      depth: number,
      mode: ExtrudeMode | null = null,
      targetBodyId: string | null = null,
      parameters: Partial<ExtrudeAdvancedParameters> | null = null,
    ) => {
      await sendCoreCommand(
        makeExtrudeOpenEntitiesCommand(
          entityIds,
          depth,
          mode,
          targetBodyId,
          parameters,
        ),
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    extrudeFace: async (
      faceId: string,
      depth: number,
      mode: ExtrudeMode | null = null,
      targetBodyId: string | null = null,
      parameters: Partial<ExtrudeAdvancedParameters> | null = null,
    ) => {
      await sendCoreCommand(
        makeExtrudeFaceCommand(faceId, depth, mode, targetBodyId, parameters),
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateExtrudeMode: async (featureId: string, mode: ExtrudeMode) => {
      await sendCoreCommand(makeUpdateExtrudeModeCommand(featureId, mode));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateExtrudeTargetBody: async (
      featureId: string,
      targetBodyId: string | null,
    ) => {
      await sendCoreCommand(
        makeUpdateExtrudeTargetBodyCommand(featureId, targetBodyId),
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateExtrudeParameters: async (
      featureId: string,
      parameters: ExtrudeFeatureParameters,
    ) => {
      await sendCoreCommand(
        makeUpdateExtrudeParametersCommand(featureId, parameters),
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateExtrudeProfiles: async (
      featureId: string,
      profileIds: readonly string[],
    ) => {
      await sendCoreCommand(
        makeUpdateExtrudeProfilesCommand(featureId, profileIds),
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    loftProfiles: async (profileIds: readonly string[], ruled = false) => {
      await sendCoreCommand(makeLoftProfilesCommand(profileIds, ruled));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateLoftProfiles: async (
      featureId: string,
      profileIds: readonly string[],
    ) => {
      await sendCoreCommand(makeUpdateLoftProfilesCommand(featureId, profileIds));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateLoftRuled: async (featureId: string, ruled: boolean) => {
      await sendCoreCommand(makeUpdateLoftRuledCommand(featureId, ruled));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    revolveProfile: async (
      profileId: string,
      axisEntityId: string,
      angleDegrees = 360,
    ) => {
      await sendCoreCommand(
        makeRevolveProfileCommand(profileId, axisEntityId, angleDegrees),
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateRevolveProfile: async (featureId: string, profileId: string) => {
      await sendCoreCommand(makeUpdateRevolveProfileCommand(featureId, profileId));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateRevolveAxis: async (featureId: string, axisEntityId: string) => {
      await sendCoreCommand(makeUpdateRevolveAxisCommand(featureId, axisEntityId));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateRevolveAngle: async (featureId: string, angleDegrees: number) => {
      await sendCoreCommand(
        makeUpdateRevolveAngleCommand(featureId, angleDegrees),
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    sweepProfile: async (profileId: string, pathEntityId: string) => {
      await sendCoreCommand(makeSweepProfileCommand(profileId, pathEntityId));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateSweepProfile: async (featureId: string, profileId: string) => {
      await sendCoreCommand(makeUpdateSweepProfileCommand(featureId, profileId));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    updateSweepPath: async (featureId: string, pathEntityId: string) => {
      await sendCoreCommand(makeUpdateSweepPathCommand(featureId, pathEntityId));
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    finishSketch: async () => {
      await sendCoreCommand(makeFinishSketchCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    reenterSketch: async (featureId: string) => {
      await sendCoreCommand(makeReenterSketchCommand(featureId));
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    // Returns what the run changed, so the caller can say it out loud. The reply
    // is a document state with no counts (the core logs them for the Logs panel),
    // and adding a field to the reply would mean touching the zod schema, where an
    // undeclared field silently drops the whole reply - so the UI measures the
    // difference itself.
    autoConstrainSketch: async (options: {
      tolerance?: number;
      angleTolerance?: number;
      dimensions?: boolean;
    } = {}) => {
      const before = readSketchSnapshot(
        activeSketchFeature(useCadCoreStore.getState().document),
      );
      await sendAndRefreshViewport(makeAutoConstrainSketchCommand(options));
      const after = readSketchSnapshot(
        activeSketchFeature(useCadCoreStore.getState().document),
      );
      return summarizeAutoConstrainRun(before, after);
    },
    previewAutoConstraints: async (options: {
      featureId?: string;
      tolerance?: number;
      angleTolerance?: number;
    } = {}) => {
      await sendCoreCommand(makePreviewAutoConstraintsCommand(options));
    },
    getSketchDiagnostics: async (featureId: string) => {
      await sendCoreCommand(makeGetSketchDiagnosticsCommand(featureId));
    },
    getSketchProfiles: async (featureId: string) => {
      await sendCoreCommand(makeGetSketchProfilesCommand(featureId));
    },
    selectSketchRect: async (
      x1: number,
      y1: number,
      x2: number,
      y2: number,
      windowMode: boolean,
      additive: boolean,
    ) => {
      // The marquee is resolved CORE-side against the exact sketch
      // geometry (sketch-local corners) — one command, one payload.
      // The old UI-side screen-space collection could mis-collect
      // against stale scene data, and the even older per-entity
      // flood made highlights take seconds and widened the
      // stale-selection delete race.
      await sendCoreCommand(
        makeSelectSketchRectCommand(x1, y1, x2, y2, windowMode, additive),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    selectSketchProfilesRect: async (
      featureId: string,
      x1: number,
      y1: number,
      x2: number,
      y2: number,
      windowMode: boolean,
      additive: boolean,
    ) => {
      // Marquee over profile SURFACES, resolved CORE-side against the given
      // sketch's exact profile regions — one command selects the whole batch so
      // an N-surface extrude is one round trip.
      await sendCoreCommand(
        makeSelectSketchProfilesRectCommand(
          featureId,
          x1,
          y1,
          x2,
          y2,
          windowMode,
          additive,
        ),
      );
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    clearSelection: async () => {
      await sendCoreCommand(makeClearSelectionCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    camSetupCreate: async (camSetup: CamSetup) => {
      await sendAndRefreshSessionViewport(makeCamSetupCreateCommand(camSetup));
    },
    drawingCreate: async (drawing: Drawing) => {
      await sendAndRefreshSessionViewport(makeDrawingCreateCommand(drawing));
    },
    drawingDelete: async (drawingId: string) => {
      await sendAndRefreshSessionViewport(makeDrawingDeleteCommand(drawingId));
    },
    drawingViewCreate: async (
      drawingId: string,
      sheetId: string,
      view: DrawingView,
    ) => {
      await sendAndRefreshSessionViewport(
        makeDrawingViewCreateCommand(drawingId, sheetId, view),
      );
    },
    drawingViewDelete: async (drawingId: string, viewId: string) => {
      await sendAndRefreshSessionViewport(
        makeDrawingViewDeleteCommand(drawingId, viewId),
      );
    },
    drawingViewMove: async (
      drawingId: string,
      viewId: string,
      sheetPosition: [number, number],
    ) => {
      await sendAndRefreshSessionViewport(
        makeDrawingViewMoveCommand(drawingId, viewId, sheetPosition),
      );
    },
    drawingViewUpdate: async (drawingId: string, view: DrawingView) => {
      await sendAndRefreshSessionViewport(
        makeDrawingViewUpdateCommand(drawingId, view),
      );
    },
    drawingTemplateSave: async (
      filePath: string,
      template: { name: string; sheets: DrawingSheet[] },
    ) => {
      // Awaited: drawing_template_save_result carries { file_path }.
      // Error events RESOLVE the pending promise — inspect the type.
      const response = await sendCoreCommandAwaited(
        makeDrawingTemplateSaveCommand(filePath, template) as CoreCommand & {
          id: string;
        },
      );
      if (response.type === "error") {
        throw new Error(
          String(
            (response as { payload?: { message?: string } }).payload?.message ??
              "drawing template save failed",
          ),
        );
      }
      const payload = (
        response as { payload?: { file_path?: string } }
      ).payload;
      return payload?.file_path ?? filePath;
    },
    drawingTemplateLoad: async (filePath: string): Promise<DrawingTemplate> => {
      // Awaited: drawing_template_load_result carries { template } —
      // zod-validated here so the dialog never sees a bad template.
      const response = await sendCoreCommandAwaited(
        makeDrawingTemplateLoadCommand(filePath) as CoreCommand & {
          id: string;
        },
      );
      if (response.type === "error") {
        throw new Error(
          String(
            (response as { payload?: { message?: string } }).payload?.message ??
              "drawing template load failed",
          ),
        );
      }
      const template = (
        response as { payload?: { template?: unknown } }
      ).payload?.template;
      // Runtime-validated by zod; the cast bridges zod's `string`
      // inference to the literal-union PaperSize/Orientation types.
      return drawingTemplateSchema.parse(template) as unknown as DrawingTemplate;
    },
    drawingSheetUpdate: async (
      drawingId: string,
      sheetId: string,
      settings: {
        paper_size: "A0" | "A1" | "A2" | "A3" | "A4";
        orientation: "portrait" | "landscape";
        projection_angle: "first_angle" | "third_angle";
        name: string;
      },
    ) => {
      await sendAndRefreshSessionViewport(
        makeDrawingSheetUpdateCommand(drawingId, sheetId, settings),
      );
    },
    drawingSectionUpdate: async (
      drawingId: string,
      viewId: string,
      section: SectionDefinition,
    ) => {
      await sendAndRefreshSessionViewport(
        makeDrawingSectionUpdateCommand(drawingId, viewId, section),
      );
    },
    drawingTitleBlockUpdate: async (
      drawingId: string,
      sheetId: string,
      titleBlock: TitleBlock,
    ) => {
      await sendAndRefreshSessionViewport(
        makeDrawingTitleBlockUpdateCommand(drawingId, sheetId, titleBlock),
      );
    },
    drawingExport: async (
      drawingId: string,
      sheetId: string,
      format: "svg" | "dxf" | "pdf",
      filePath: string,
      dxfMode?: "geometry" | "annotated",
    ) => {
      // Non-mutating: the reply is the document_exported event.
      await sendCoreCommand(
        makeDrawingExportCommand({ drawingId, sheetId, format, filePath, dxfMode }),
      );
    },
    drawingDimensionCreate: async (params: {
      drawingId: string;
      viewId: string;
      dimType: "linear" | "angular" | "radius" | "diameter";
      pick: [number, number];
      pick2?: [number, number];
      annotationId?: string;
    }) => {
      await sendAndRefreshSessionViewport(
        makeDrawingDimensionCreateCommand(params),
      );
    },
    drawingDimensionUpdate: async (params: {
      drawingId: string;
      annotationId: string;
      textOverride?: string;
      prefix?: string;
      arrowFlip?: boolean;
      textOffset?: [number, number];
    }) => {
      await sendAndRefreshSessionViewport(
        makeDrawingDimensionUpdateCommand(params),
      );
    },
    drawingDimensionDelete: async (
      drawingId: string,
      annotationId: string,
    ) => {
      await sendAndRefreshSessionViewport(
        makeDrawingDimensionDeleteCommand(drawingId, annotationId),
      );
    },
    drawingDimensionPreview: async (params: {
      drawingId: string;
      viewId: string;
      dimType: "linear" | "angular" | "radius" | "diameter";
      pick: [number, number];
      pick2?: [number, number];
    }): Promise<DrawingDimensionPreviewPayload | null> => {
      // Awaited: the reply is the drawing_dimension_preview event
      // carrying the core-computed value + graphics (never mutates).
      const response = await sendCoreCommandAwaited(
        makeDrawingDimensionPreviewCommand(params) as CoreCommand & {
          id: string;
        },
      );
      const payload = (response as { payload?: DrawingDimensionPreviewPayload })
        .payload;
      return payload ?? null;
    },
    drawingViewPreview: async (params: {
      drawingId: string;
      sheetId: string;
      view: DrawingView;
    }): Promise<DrawingViewPreviewPayload | null> => {
      // Awaited: the reply is the drawing_view_preview_result event
      // carrying the ghost geometry (never mutates).  Zod-validated —
      // a schema mismatch degrades to no preview rather than garbage.
      const response = await sendCoreCommandAwaited(
        makeDrawingViewPreviewCommand(
          params.drawingId,
          params.sheetId,
          params.view,
        ) as CoreCommand & { id: string },
      );
      const raw = (response as { payload?: unknown }).payload;
      if (!raw) {
        return null;
      }
      const parsed = drawingViewPreviewResultSchema.safeParse(raw);
      return parsed.success
        ? (parsed.data as DrawingViewPreviewPayload)
        : null;
    },
    // ── Sheet notes (ANNOTATE → Text) ──────────────────────────────
    drawingNoteCreate: async (params: {
      drawingId: string;
      sheetId: string;
      text: string;
      position: [number, number];
      heightMm?: number;
      angleDeg?: number;
      hAlign?: "left" | "center" | "right";
    }) => {
      await sendAndRefreshSessionViewport(makeDrawingNoteCreateCommand(params));
    },
    drawingNoteUpdate: async (params: {
      drawingId: string;
      noteId: string;
      text?: string;
      position?: [number, number];
      heightMm?: number;
      angleDeg?: number;
      hAlign?: "left" | "center" | "right";
    }) => {
      await sendAndRefreshSessionViewport(makeDrawingNoteUpdateCommand(params));
    },
    drawingNoteDelete: async (drawingId: string, noteId: string) => {
      await sendAndRefreshSessionViewport(
        makeDrawingNoteDeleteCommand(drawingId, noteId),
      );
    },
    // ── Annotations (GEOMETRY / SYMBOLS / ANNOTATE tabs) ───────────
    drawingAnnotationCreate: async (params: {
      drawingId: string;
      viewId: string;
      kind: DrawingAnnotationKind;
      pick: [number, number];
      pick2?: [number, number];
      textOverride?: string;
      prefix?: string;
      extensions?: AnnotationExtension[];
      placement?: [number, number];
    }) => {
      await sendAndRefreshSessionViewport(
        makeDrawingAnnotationCreateCommand(params),
      );
    },
    drawingAnnotationUpdate: async (params: {
      drawingId: string;
      annotationId: string;
      textOverride?: string;
      prefix?: string;
      arrowFlip?: boolean;
      textOffset?: [number, number];
      extensions?: AnnotationExtension[];
      attachParam?: number;
    }) => {
      await sendAndRefreshSessionViewport(
        makeDrawingAnnotationUpdateCommand(params),
      );
    },
    drawingAnnotationDelete: async (drawingId: string, annotationId: string) => {
      await sendAndRefreshSessionViewport(
        makeDrawingAnnotationDeleteCommand(drawingId, annotationId),
      );
    },
    drawingAnnotationPreview: async (params: {
      drawingId: string;
      viewId: string;
      kind: DrawingAnnotationKind;
      pick: [number, number];
      pick2?: [number, number];
      textOverride?: string;
      prefix?: string;
    }): Promise<DrawingAnnotationPreviewPayload | null> => {
      // Awaited: the reply is the drawing_annotation_preview event
      // (never mutates).  Error events RESOLVE the pending promise —
      // treat them as a failed preview rather than a payload.
      const response = await sendCoreCommandAwaited(
        makeDrawingAnnotationPreviewCommand(params) as CoreCommand & {
          id: string;
        },
      );
      if (response.type === "error") {
        return null;
      }
      const payload = (
        response as { payload?: DrawingAnnotationPreviewPayload }
      ).payload;
      return payload ?? null;
    },
    camSetupUpdate: async (camSetup: CamSetup) => {
      await sendAndRefreshSessionViewport(makeCamSetupUpdateCommand(camSetup));
    },
    camSetupDelete: async (setupId: string) => {
      await sendAndRefreshSessionViewport(makeCamSetupDeleteCommand(setupId));
    },
    camMachineSettingsSet: async (machineSettings: LaserMachineSettings) => {
      await sendAndRefreshSessionViewport(
        makeCamMachineSettingsSetCommand(machineSettings),
      );
    },
    camWcsSetFace: async (faceId: string, setupId?: string) => {
      // Stores the face-anchored WCS witness on the target setup
      // (omitting setup_id = first setup, core legacy rule); the
      // refresh pass resolves the machine origin from the live face.
      await sendAndRefreshSessionViewport(
        makeCamWcsSetFaceCommand(faceId, setupId),
      );
    },
    pcbCaptureLayerReference: async (featureId: string) => {
      // Awaited: the core mints the layer witness and replies with a
      // pcb_layer_attestation_result event, so the renderer never invents
      // what identifies a layer.
      const response = await sendCoreCommandAwaited(
        makePcbCaptureLayerReferenceCommand(featureId) as CoreCommand & {
          id: string;
        },
      );
      return response as {
        payload?: {
          persistent_id: string;
          attestation: PcbLayerAttestation;
        };
      };
    },
    camCaptureFaceReference: async (faceId: string) => {
      // Awaited: the reply is a cam_face_attestation_result event
      // carrying the TNP-safe witness captured by the core.
      const response = await sendCoreCommandAwaited(
        makeCamCaptureFaceReferenceCommand(faceId) as CoreCommand & {
          id: string;
        },
      );
      return response as {
        payload?: {
          persistent_id: string;
          attestation: FaceAttestation;
        };
      };
    },
    camCaptureEdgeReference: async (edgeId: string) => {
      // Awaited: the reply is a cam_edge_attestation_result event
      // carrying the TNP-safe edge witness captured by the core.
      // Partial arcs and unsupported curves are rejected core-side.
      const response = await sendCoreCommandAwaited(
        makeCamCaptureEdgeReferenceCommand(edgeId) as CoreCommand & {
          id: string;
        },
      );
      return response as {
        payload?: {
          persistent_id: string;
          attestation: EdgeAttestation;
        };
      };
    },
    camCapturePoint: async (point: { x: number; y: number; z: number }) => {
      // Awaited: the reply is a cam_attestation_result event with the
      // core-minted persistent_id for the drilling point.
      const response = await sendCoreCommandAwaited(
        makeCamCapturePointCommand(point) as CoreCommand & { id: string },
      );
      return response as {
        payload?: {
          persistent_id: string;
          attestation: PointAttestation;
        };
      };
    },
    camStockSet: async (stock: StockDefinition) => {
      await sendAndRefreshSessionViewport(makeCamStockSetCommand(stock));
    },
    camToolAdd: async (tool: Omit<ToolEntry, "tool_id"> & { tool_id?: string }) => {
      // Awaited like camOperationCreate so callers can recover the
      // core-assigned tool_id from the reply.
      const response = await sendCoreCommandAwaited(
        makeCamToolAddCommand(tool) as CoreCommand & { id: string },
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
      return response;
    },
    camToolUpdate: async (toolId: string, tool: ToolEntry) => {
      await sendAndRefreshSessionViewport(makeCamToolUpdateCommand(toolId, tool));
    },
    camToolDelete: async (toolId: string) => {
      await sendAndRefreshSessionViewport(makeCamToolDeleteCommand(toolId));
    },
    // CAM operation create awaits the core's document_state reply so
    // the caller can locate the freshly assigned op_id. The reply
    // carries the command id, so the awaited response is the final
    // document state, not an intermediate progress event.
    camOperationCreate: async (operation: CamOperationPayload) => {
      const response = await sendCoreCommandAwaited(
        makeCamOperationCreateCommand(operation) as CoreCommand & {
          id: string;
        },
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
      return response;
    },
    camOperationUpdate: async (opId: string, partial: Partial<CamOperation>) => {
      await sendAndRefreshSessionViewport(makeCamOperationUpdateCommand(opId, partial));
    },
    // The laser/contour/engrave "Apply selection" commit: empties the
    // op's regions with the explicit profile ids attached, AWAITING the
    // core response so a NO_PROFILE_SELECTION rejection surfaces as an
    // error instead of silently keeping the old whole-sketch regions.
    camOperationApplySelection: async (
      opId: string,
      profileIds: string[],
    ): Promise<void> => {
      const response = await sendCoreCommandAwaited(
        makeCamOperationUpdateCommand(
          opId,
          {
            geometry_references: {
              machining_regions: [],
              avoidance_regions: [],
              guide_curves: [],
              check_surfaces: [],
            },
          },
          { selected_profile_ids: profileIds },
        ) as CoreCommand & { id: string },
      );
      if (response.type === "error") {
        const payload = response.payload as { message?: string } | undefined;
        throw new Error(
          payload?.message ?? "the core rejected the profile selection",
        );
      }
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    camOperationSetLayer: async (
      opId: string,
      layerFeatureId: string,
      parameters?: CamOperation["parameters"],
    ): Promise<void> => {
      // The core mints the layer witness from the layer's own import summary;
      // the renderer only names the row.  The same call carries the layer's
      // recommended parameters (centre-lines for line art, no leads), because
      // attaching a layer is an explicit choice by the user and the panel right
      // beside it shows every one of those values.
      const response = await sendCoreCommandAwaited(
        makeCamOperationUpdateCommand(
          opId,
          {
            geometry_references: {
              machining_regions: [],
              avoidance_regions: [],
              guide_curves: [],
              check_surfaces: [],
            },
            ...(parameters ? { parameters } : {}),
          },
          { layer_feature_id: layerFeatureId },
        ) as CoreCommand & { id: string },
      );
      if (response.type === "error") {
        const payload = response.payload as { message?: string } | undefined;
        throw new Error(payload?.message ?? "the core rejected the layer");
      }
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    camOperationDelete: async (opId: string) => {
      await sendAndRefreshSessionViewport(makeCamOperationDeleteCommand(opId));
    },
    camOperationSetScope: async (opId: string, featureId: string) => {
      await sendAndRefreshSessionViewport(
        makeCamOperationSetScopeCommand(opId, featureId),
      );
    },
    camPostProcessorSet: async (post: PostProcessor) => {
      await sendAndRefreshSessionViewport(makeCamPostProcessorSetCommand(post));
    },
    camPostList: async () => {
      // Awaited: the reply is a cam_post_list_result event carrying the
      // posts array.
      const response = await sendCoreCommandAwaited(
        makeCamPostListCommand() as CoreCommand & { id: string },
      );
      const posts = (response as { payload?: { posts?: Array<{ name: string; path: string }> } })
        .payload?.posts;
      return posts ?? [];
    },
    camPostImport: async (sourcePath: string) => {
      const response = await sendCoreCommandAwaited(
        makeCamPostImportCommand(sourcePath) as CoreCommand & { id: string },
      );
      const posts = (response as { payload?: { posts?: Array<{ name: string; path: string }> } })
        .payload?.posts;
      return posts ?? null;
    },
    camMachineList: async () => {
      // Awaited: the reply is a cam_machine_list_result event carrying
      // the machines array.
      const response = await sendCoreCommandAwaited(
        makeCamMachineListCommand() as CoreCommand & { id: string },
      );
      const machines = (
        response as {
          payload?: { machines?: MachineDefinition[] };
        }
      ).payload?.machines;
      return machines ?? [];
    },
    camMachineSave: async (machine: MachineDefinition) => {
      const response = await sendCoreCommandAwaited(
        makeCamMachineSaveCommand(machine) as CoreCommand & { id: string },
      );
      const machines = (
        response as {
          payload?: { machines?: MachineDefinition[] };
        }
      ).payload?.machines;
      return machines ?? null;
    },
    camToolLibraryList: async () => {
      // Awaited: the reply is a cam_tool_list_result event carrying the
      // shared on-disk library (generic catalog + user tool files).
      const response = await sendCoreCommandAwaited(
        makeCamToolLibraryListCommand() as CoreCommand & { id: string },
      );
      const tools = (
        response as { payload?: { tools?: ToolEntry[] } }
      ).payload?.tools;
      return tools ?? [];
    },
    camToolLibrarySave: async (tool: ToolEntry) => {
      // Awaited: success replies with the refreshed library; failure
      // rejects with CAM_TOOL_SAVE_FAILED (surfaced as an action error).
      const response = await sendCoreCommandAwaited(
        makeCamToolLibrarySaveCommand(tool) as CoreCommand & { id: string },
      );
      const tools = (
        response as { payload?: { tools?: ToolEntry[] } }
      ).payload?.tools;
      return tools ?? null;
    },
    camToolParseText: async (
      format: "linuxcnc_tbl" | "polysmith_json",
      text: string,
    ) => {
      // Awaited: cam_tool_parse_result carries { tools, warnings }.
      const response = await sendCoreCommandAwaited(
        makeCamToolParseTextCommand(format, text) as CoreCommand & {
          id: string;
        },
      );
      const payload = (
        response as {
          payload?: { tools?: ToolEntry[]; warnings?: string[] };
        }
      ).payload;
      return {
        tools: payload?.tools ?? [],
        warnings: payload?.warnings ?? [],
      };
    },
    camToolExportText: async (
      format: "linuxcnc_tbl" | "polysmith_json",
      toolNumbers?: number[],
    ) => {
      // Awaited: cam_tool_export_text_result carries { text, format }.
      const response = await sendCoreCommandAwaited(
        makeCamToolExportTextCommand(format, toolNumbers) as CoreCommand & {
          id: string;
        },
      );
      const payload = (
        response as { payload?: { text?: string; format?: string } }
      ).payload;
      return payload?.text ?? "";
    },
    camToolParseFile: async (sourcePath: string) => {
      // Awaited: cam_tool_parse_result carries { format, tools, warnings }
      // — the core reads the file (it owns file I/O).
      const response = await sendCoreCommandAwaited(
        makeCamToolParseFileCommand(sourcePath) as CoreCommand & { id: string },
      );
      const payload = (
        response as {
          payload?: {
            format?: string;
            tools?: ToolEntry[];
            warnings?: string[];
          };
        }
      ).payload;
      return {
        format: payload?.format ?? "",
        tools: payload?.tools ?? [],
        warnings: payload?.warnings ?? [],
      };
    },
    camToolImportFile: async (
      sourcePath: string,
      mode: "renumber" | "overwrite" | "skip",
    ) => {
      // Awaited: replies with the document state (like every mutator);
      // the added/skipped/replaced summary lands in the structured log.
      await sendCoreCommandAwaited(
        makeCamToolImportFileCommand(sourcePath, mode) as CoreCommand & {
          id: string;
        },
      );
    },
    camToolExportFile: async (filePath: string) => {
      // Awaited: cam_tool_export_file_result carries
      // { file_path, exported_count } — the core wrote the file.
      const response = await sendCoreCommandAwaited(
        makeCamToolExportFileCommand(filePath) as CoreCommand & { id: string },
      );
      const payload = (
        response as {
          payload?: { file_path?: string; exported_count?: number };
        }
      ).payload;
      return payload?.exported_count ?? 0;
    },
    camOperationGenerate: async (opId: string) => {
      await sendAndRefreshSessionViewport(makeCamOperationGenerateCommand(opId));
    },
    camOperationPreview: async (opId: string) => {
      await sendAndRefreshSessionViewport(makeCamOperationPreviewCommand(opId));
    },
    camExportGcode: async (filePath: string) => {
      await sendCoreCommandAwaited(
        makeCamExportGcodeCommand(filePath) as CoreCommand & { id: string },
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
    },
    camExportGcodeText: async () => {
      // Awaited: the reply is a cam_export_gcode_text_result event
      // carrying the posted program (no file written).
      const response = await sendCoreCommandAwaited(
        makeCamExportGcodeTextCommand() as CoreCommand & { id: string },
      );
      await sendCoreCommand(makeGetSessionStateCommand());
      await sendCoreCommand(makeGetViewportStateCommand());
      const payload = (
        response as {
          payload?: {
            text?: string;
            format?: string;
            exported_feature_count?: number;
          };
        }
      ).payload;
      return {
        text: payload?.text ?? "",
        format: payload?.format ?? "gcode",
        exported_feature_count: payload?.exported_feature_count ?? 0,
      };
    },
  };
}

/** The sketch the document is editing, or null. */
function activeSketchFeature(
  document: DocumentState | null,
): { sketch_parameters?: unknown } | null {
  const featureId = document?.active_sketch_feature_id ?? null;
  if (document === null || featureId === null) return null;
  const feature = document.feature_history.find(
    (entry) => entry.feature_id === featureId,
  );
  return feature === undefined
    ? null
    : { sketch_parameters: feature.sketch_parameters };
}