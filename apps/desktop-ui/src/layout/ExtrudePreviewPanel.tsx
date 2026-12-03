import { useEffect, useRef, useState } from "react";
import { useTranslation } from "react-i18next";

import { Checkbox, Dropdown, ScrollArea } from "@/lib";
import {
  booleanTargetIds,
  extrudeOperationAvailability,
  initialSideDistance,
} from "@/app/extrudeCreationState";
import type {
  ExtrudeAdvancedParameters,
  ExtrudeExtentMode,
  ExtrudeExtentType,
  ExtrudeFeatureParameters,
  ExtrudeMode,
  ExtrudeSideParameters,
  ExtrudeThinPlacement,
} from "@/types";
import { readNumberInputValue } from "./numberInput";

interface ExtrudeTargetBodyOption {
  id: string;
  label: string;
}

interface ExtrudePreviewPanelProps {
  phase?: "pending" | "active";
  initialDepth: number;
  initialMode: ExtrudeMode;
  initialParameters?: ExtrudeFeatureParameters | null;
  selectedProfileCount?: number;
  availableTargetBodies: ExtrudeTargetBodyOption[];
  selectedFaceTargetId?: string | null;
  initialTargetBodyId: string | null;
  previewError?: string | null;
  /** False when the caller can repair the error with the current selection
   *  (a broken feature plus re-picked faces), so the message stays visible
   *  without blocking Confirm. */
  previewErrorBlocksConfirm?: boolean;
  disabled: boolean;
  onPreviewDepth: (depth: number) => Promise<void>;
  onPreviewMode: (mode: ExtrudeMode) => Promise<void>;
  onPreviewTargetBody: (targetBodyId: string | null) => Promise<void>;
  onPreviewParameters?: (
    parameters: ExtrudeFeatureParameters | ExtrudeAdvancedParameters,
  ) => Promise<void>;
  onConfirm: (
    depth: number,
    mode: ExtrudeMode,
    targetBodyId: string | null,
    parameters: ExtrudeAdvancedParameters,
  ) => void | Promise<void>;
  onCancel: () => Promise<void>;
}

function defaultSide(distance: number): ExtrudeSideParameters {
  return {
    extent_type: "distance",
    distance: Math.abs(distance),
    start_offset: 0,
    taper_angle_degrees: 0,
    target_reference_id: null,
  };
}

function advancedFromInitial(
  depth: number,
  params: ExtrudeFeatureParameters | null | undefined,
): ExtrudeAdvancedParameters {
  const extentMode = params?.extent_mode ?? "one_side";
  const side1 = params?.side1 ?? defaultSide(depth);
  return {
    extent_mode: extentMode,
    // Show the signed distance the user typed. The core keeps the direction in
    // `depth` and the magnitude in `side1.distance`, so without this a cut
    // entered as -3 reopened as 3 ("the panel does not keep the sign") even
    // though the feature was correct.
    side1: {
      ...side1,
      distance: initialSideDistance(side1.distance, depth, extentMode),
    },
    side2: params?.side2 ?? null,
    thin: params?.thin ?? {
      enabled: false,
      thickness: 1,
      thickness2: 0,
      placement: "center",
    },
    operation: params?.operation ?? params?.mode ?? "new_body",
    target_all_bodies: params?.target_all_bodies ?? false,
    corner: params?.corner ?? "preserve_curvature",
    intersect_result: params?.intersect_result ?? "replace_target",
    touching: params?.touching ?? "separate",
  };
}

export function ExtrudePreviewPanel({
  phase = "active",
  initialDepth,
  initialMode,
  initialParameters = null,
  selectedProfileCount = 1,
  availableTargetBodies,
  selectedFaceTargetId = null,
  initialTargetBodyId,
  previewError = null,
  previewErrorBlocksConfirm = true,
  disabled,
  onPreviewDepth,
  onPreviewMode,
  onPreviewTargetBody,
  onPreviewParameters,
  onConfirm,
  onCancel,
}: ExtrudePreviewPanelProps) {
  const { t } = useTranslation();
  const [depth, setDepth] = useState(String(initialDepth));
  const [mode, setMode] = useState<ExtrudeMode>(initialMode);
  const [targetBodyId, setTargetBodyId] = useState<string | null>(
    initialTargetBodyId,
  );
  // Bodies ticked under "Also cut into": the dropdown names the first, this names
  // the rest, so one boolean can act on several bodies.
  const [extraTargetIds, setExtraTargetIds] = useState<string[]>(() =>
    (initialParameters?.target_body_ids ?? []).filter(
      (id) => id !== initialTargetBodyId,
    ),
  );
  const [advanced, setAdvanced] = useState<ExtrudeAdvancedParameters>(() =>
    advancedFromInitial(initialDepth, initialParameters),
  );
  const lastPreviewedRef = useRef<number>(initialDepth);
  const onPreviewDepthRef = useRef(onPreviewDepth);
  const advancedRef = useRef(advanced);
  const primaryDistanceInputRef = useRef<HTMLInputElement | null>(null);
  const didFocusDistanceRef = useRef(false);

  useEffect(() => {
    onPreviewDepthRef.current = onPreviewDepth;
  }, [onPreviewDepth]);

  useEffect(() => {
    if (disabled || didFocusDistanceRef.current) {
      return;
    }
    const input = primaryDistanceInputRef.current;
    if (!input) {
      return;
    }
    didFocusDistanceRef.current = true;
    input.focus();
    input.select();
  }, [disabled]);

  useEffect(() => {
    advancedRef.current = advanced;
  }, [advanced]);

  useEffect(() => {
    if (!selectedFaceTargetId) {
      return;
    }
    const next = { ...advancedRef.current };
    if (next.side1.extent_type === "to_object") {
      next.side1 = {
        ...next.side1,
        target_reference_id: selectedFaceTargetId,
      };
      updateAdvanced(next);
      return;
    }
    if (next.side2?.extent_type === "to_object") {
      next.side2 = {
        ...next.side2,
        target_reference_id: selectedFaceTargetId,
      };
      updateAdvanced(next);
    }
    // `updateAdvanced` is a per-render closure that pushes into the live preview;
    // the picked face target is the trigger this effect exists for.
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [selectedFaceTargetId]);

  function emitParameters(
    next: ExtrudeAdvancedParameters,
    depthOverride: number | null = null,
  ) {
    if (!onPreviewParameters) {
      return;
    }
    const parsedDepth = depthOverride ?? Number(depth);
    if (!Number.isFinite(parsedDepth) || parsedDepth === 0) {
      return;
    }
    if (next.side1.distance === 0 || next.side2?.distance === 0) {
      return;
    }
    if (initialParameters) {
      void onPreviewParameters({
        ...initialParameters,
        depth: parsedDepth,
        mode: next.operation,
        target_body_id: targetBodyId,
        target_body_ids: booleanTargetIds(targetBodyId, extraTargetIds) ?? [],
        ...next,
      });
    } else {
      void onPreviewParameters({
        ...next,
        target_body_ids: booleanTargetIds(targetBodyId, extraTargetIds) ?? [],
      });
    }
  }

  function updateAdvanced(
    next: ExtrudeAdvancedParameters,
    depthOverride: number | null = null,
  ) {
    setAdvanced(next);
    emitParameters(next, depthOverride);
  }

  function updateSide(
    sideKey: "side1" | "side2",
    patch: Partial<ExtrudeSideParameters>,
  ) {
    const currentSide = sideKey === "side1" ? advanced.side1 : advanced.side2;
    const nextSide = { ...(currentSide ?? advanced.side1), ...patch };
    const next = { ...advanced, [sideKey]: nextSide };
    if (sideKey === "side1" && advanced.extent_mode === "symmetric") {
      next.side2 = nextSide;
    }
    if (patch.distance !== undefined && sideKey === "side1") {
      // The user-typed distance already carries its own sign; the core
      // resolves negative side distances through resolved_side_distance()
      // which falls back to std::abs(depth) and uses depth < 0 for the
      // extrusion direction sign.
      const signedDistance = nextSide.distance;
      updateAdvanced(next, signedDistance);
      setDepth(String(signedDistance));
      if (phase === "active" && signedDistance !== 0) {
        void onPreviewDepthRef.current(signedDistance);
      }
      return;
    }
    updateAdvanced(next);
  }

  async function flushPendingDepth() {
    const parsed = Number(depth);
    if (!Number.isFinite(parsed) || parsed === 0) {
      return;
    }
    if (phase === "active" && parsed !== lastPreviewedRef.current) {
      lastPreviewedRef.current = parsed;
      await onPreviewDepthRef.current(parsed);
    }
  }

  async function handleConfirm() {
    await flushPendingDepth();
    const parsed = Number(depth);
    if (!Number.isFinite(parsed) || parsed === 0) {
      return;
    }
    await onConfirm(parsed, advanced.operation, targetBodyId, advanced);
  }

  const side2 =
    advanced.side2 ??
    ({
      ...advanced.side1,
      distance: advanced.side1.distance,
    } satisfies ExtrudeSideParameters);
  const activeMode = advanced.operation;
  // Availability comes from the bodies that can actually take a boolean, i.e.
  // the same list the target dropdown offers - not from a kind allow-list of
  // features in the history, which left every body that came from STEP import,
  // Convert Mesh, revolve, loft or sweep without Join/Cut/Intersect.
  const operationAvailability = extrudeOperationAvailability(
    availableTargetBodies.length,
    selectedProfileCount,
  );
  const hasBooleanTarget = availableTargetBodies.length > 0;
  const needsTarget =
    activeMode !== "new_body" &&
    (activeMode !== "join" || hasBooleanTarget);
  const hasPreviewError = Boolean(previewError);
  const problemInputClass = hasPreviewError
    ? "cad-input cad-input-error mt-2"
    : "cad-input mt-2";

  function canUseOperation(nextMode: ExtrudeMode) {
    return operationAvailability[nextMode];
  }

  function renderExtentTypeSelect(
    sideKey: "side1" | "side2",
    side: ExtrudeSideParameters,
  ) {
    return (
      <Dropdown
        className="mt-2 w-full"
        value={side.extent_type}
        label={t("panels.extrude.extentType")}
        options={[
          { value: "distance", label: t("panels.extrude.distance") },
          { value: "through_all", label: t("panels.extrude.throughAll") },
          { value: "to_object", label: t("panels.extrude.toObject") },
          { value: "to_next", label: t("panels.extrude.toNext") },
        ]}
        disabled={disabled}
        onChange={(value) => {
          updateSide(sideKey, {
            extent_type: value as ExtrudeExtentType,
          });
        }}
      />
    );
  }

  function renderSideControls(
    sideKey: "side1" | "side2",
    side: ExtrudeSideParameters,
    title: string,
  ) {
    return (
      <div className="rounded-md border border-outline-variant/70 p-3">
        <p className="cad-kicker">{title}</p>
        <label className="mt-3 block text-xs uppercase tracking-[0.18em] text-on-surface-muted">
          {t("panels.extrude.extentType")}
          {renderExtentTypeSelect(sideKey, side)}
        </label>
          {side.extent_type === "distance" ? (
            <label className="mt-3 block text-xs uppercase tracking-[0.18em] text-on-surface-muted">
              {t("forms.distanceMm")}
              <input
                ref={sideKey === "side1" ? primaryDistanceInputRef : undefined}
                className={problemInputClass}
                type="number"
                step="0.01"
                value={side.distance}
                disabled={disabled}
                onChange={(event) => {
                  updateSide(sideKey, {
                    distance: readNumberInputValue(event.currentTarget),
                  });
                }}
              />
          </label>
        ) : null}
        {(side.extent_type === "through_all" ||
          side.extent_type === "to_object") &&
        availableTargetBodies.length > 0 ? (
          <label className="mt-3 block text-xs uppercase tracking-[0.18em] text-on-surface-muted">
            {t("panels.extrude.targetBody")}
            {renderTargetBodyDropdown(
              side.target_reference_id ?? targetBodyId ?? "__recent",
              (nextValue) => {
                updateSide(sideKey, { target_reference_id: nextValue });
              },
            )}
          </label>
        ) : null}
        {side.extent_type === "to_object" ? (
          <div className="mt-3 grid grid-cols-2 gap-2">
            <label className="block text-xs uppercase tracking-[0.18em] text-on-surface-muted">
              {t("panels.extrude.toOffset")}
              <input
                className="cad-input mt-2"
                type="number"
                step="0.01"
                value={side.to_offset ?? 0}
                disabled={disabled}
                onChange={(event) => {
                  updateSide(sideKey, {
                    to_offset: readNumberInputValue(event.currentTarget),
                  });
                }}
              />
            </label>
            <label className="mt-6 flex items-start gap-2 text-[10px] tracking-wide text-on-surface-dim normal-case">
              <Checkbox
                checked={side.extend_to_face ?? false}
                disabled={disabled}
                ariaLabel={t("panels.extrude.extendToFace")}
                onCheckedChange={(checked) => {
                  updateSide(sideKey, { extend_to_face: checked });
                }}
              />
              <span>{t("panels.extrude.extendToFace")}</span>
            </label>
          </div>
        ) : null}
        {/* From Object: start the side on the face pick that is selected now,
            instead of a start offset measured by hand. */}
        <label className="mt-3 flex items-start gap-2 text-[10px] tracking-wide text-on-surface-dim normal-case">
          <Checkbox
            checked={Boolean(side.from_reference_id)}
            disabled={disabled || (!side.from_reference_id && !selectedFaceTargetId)}
            ariaLabel={t("panels.extrude.fromObject")}
            onCheckedChange={(checked) => {
              updateSide(sideKey, {
                from_reference_id: checked ? (selectedFaceTargetId ?? null) : null,
              });
            }}
          />
          <span>
            {t("panels.extrude.fromObject")}
            {side.from_reference_id && !selectedFaceTargetId
              ? ` - ${t("panels.extrude.fromObjectKept")}`
              : selectedFaceTargetId
                ? ""
                : ` - ${t("panels.extrude.fromObjectPickFace")}`}
          </span>
        </label>
        <div className="mt-3 grid grid-cols-2 gap-2">
          <label className="block text-xs uppercase tracking-[0.18em] text-on-surface-muted">
            {t("panels.extrude.startOffset")}
            <input
              className="cad-input mt-2"
              type="number"
              min="0"
              step="0.01"
              value={side.start_offset}
              disabled={disabled}
              onChange={(event) => {
                updateSide(sideKey, {
                  start_offset: readNumberInputValue(event.currentTarget),
                });
              }}
            />
          </label>
          <label className="block text-xs uppercase tracking-[0.18em] text-on-surface-muted">
            {t("panels.extrude.taper")}
            <input
              className={problemInputClass}
              type="number"
              step="0.1"
              value={side.taper_angle_degrees}
              disabled={disabled}
              onChange={(event) => {
                updateSide(sideKey, {
                  taper_angle_degrees: readNumberInputValue(event.currentTarget),
                });
              }}
            />
          </label>
        </div>
      </div>
    );
  }

  function renderTargetBodyDropdown(
    value: string,
    onChange: (targetBodyId: string | null) => void,
  ) {
    return (
      <Dropdown
        className="mt-2 w-full"
        value={value}
        label={t("panels.extrude.targetBody")}
        options={[
          { value: "__recent", label: t("panels.extrude.mostRecentBody") },
          ...availableTargetBodies.map((body) => ({
            value: body.id,
            label: body.label,
          })),
        ]}
        disabled={disabled}
        onChange={(selectedValue) => {
          onChange(selectedValue === "__recent" ? null : selectedValue);
        }}
      />
    );
  }

  return (
    <section className="pointer-events-auto cad-floating-panel flex max-h-full min-h-0 w-[340px] max-w-full flex-col overflow-hidden px-5 py-5">
      <p className="cad-kicker">{t("panels.extrude.title")}</p>
      <div className="mt-3 py-1 text-xs uppercase tracking-[0.16em] text-on-surface-muted">
        {selectedProfileCount === 1
          ? t("panels.extrude.faceSelected", { count: selectedProfileCount })
          : t("panels.extrude.facesSelected", { count: selectedProfileCount })}
      </div>
      <form
        className="mt-4 flex min-h-0 flex-1 flex-col overflow-hidden"
        onSubmit={(event) => {
          event.preventDefault();
          void handleConfirm();
        }}
        onKeyDown={(event) => {
          if (event.key === "Escape") {
            if ((event.target as HTMLElement | null)?.closest(".cad-dropdown")) {
              return;
            }
            event.preventDefault();
            void onCancel();
          }
        }}
      >
        <ScrollArea
          className="min-h-0 flex-1"
          viewportClassName="space-y-3 pr-4"
        >
          <label className="block text-xs uppercase tracking-[0.18em] text-on-surface-muted">
            {t("panels.extrude.operation")}
            <Dropdown
              className="mt-2 w-full"
              value={advanced.operation}
              label={t("panels.extrude.operation")}
              options={[
                { value: "new_body", label: t("panels.extrude.newBody") },
                {
                  value: "join",
                  label: t("panels.extrude.join"),
                  disabled: !operationAvailability.join,
                },
                {
                  value: "cut",
                  label: t("panels.extrude.cut"),
                  disabled: !operationAvailability.cut,
                },
                {
                  value: "intersect",
                  label: t("panels.extrude.intersect"),
                  disabled: !operationAvailability.intersect,
                },
              ]}
              disabled={disabled}
              onChange={(value) => {
                const nextMode = value as ExtrudeMode;
                if (!canUseOperation(nextMode)) {
                  return;
                }
                setMode(nextMode);
                updateAdvanced({ ...advanced, operation: nextMode });
                void onPreviewMode(nextMode);
              }}
            />
            {!hasBooleanTarget ? (
              <p className="mt-2 text-[10px] tracking-wide text-on-surface-dim normal-case">
                {t("panels.extrude.combineNeedsBody")}
              </p>
            ) : null}
          </label>

          {advanced.side1.taper_angle_degrees !== 0 ||
        (advanced.side2?.taper_angle_degrees ?? 0) !== 0 ? (
          <label className="block text-xs uppercase tracking-[0.18em] text-on-surface-muted">
            {t("panels.extrude.corner")}
            <Dropdown
              className="mt-2 w-full"
              value={advanced.corner ?? "preserve_curvature"}
              label={t("panels.extrude.corner")}
              options={[
                {
                  value: "preserve_curvature",
                  label: t("panels.extrude.cornerPreserve"),
                },
                { value: "tangent", label: t("panels.extrude.cornerTangent") },
                { value: "round", label: t("panels.extrude.cornerRound") },
              ]}
              disabled={disabled}
              onChange={(value) => {
                updateAdvanced({
                  ...advanced,
                  corner: value as "preserve_curvature" | "tangent" | "round",
                });
              }}
            />
            <span className="mt-2 block text-[10px] tracking-wide text-on-surface-dim normal-case">
              {t("panels.extrude.cornerHint")}
            </span>
          </label>
        ) : null}

        {advanced.operation === "cut" && availableTargetBodies.length > 1 ? (
          <label className="mt-3 flex items-start gap-2 text-[10px] tracking-wide text-on-surface-dim normal-case">
            <Checkbox
              checked={advanced.target_all_bodies ?? false}
              disabled={disabled}
              ariaLabel={t("panels.extrude.allBodies")}
              onCheckedChange={(checked) => {
                updateAdvanced({ ...advanced, target_all_bodies: checked });
              }}
            />
            <span>
              {t("panels.extrude.allBodies")} -{" "}
              {t("panels.extrude.allBodiesHint")}
            </span>
          </label>
        ) : null}

        {(advanced.operation === "cut" || advanced.operation === "intersect") &&
        availableTargetBodies.length > 1 &&
        !(advanced.target_all_bodies ?? false) ? (
          <div className="mt-3">
            <p className="text-xs uppercase tracking-[0.18em] text-on-surface-muted">
              {t("panels.extrude.alsoCut")}
            </p>
            <div className="mt-2 max-h-28 space-y-1 overflow-y-auto pr-1">
              {availableTargetBodies
                .filter((body) => body.id !== targetBodyId)
                .map((body) => (
                  <label
                    key={body.id}
                    className="flex items-center gap-2 text-[10px] tracking-wide text-on-surface-dim normal-case"
                  >
                    <Checkbox
                      checked={extraTargetIds.includes(body.id)}
                      disabled={disabled}
                      ariaLabel={body.label}
                      onCheckedChange={(checked) => {
                        const next = checked
                          ? [...extraTargetIds, body.id]
                          : extraTargetIds.filter((id) => id !== body.id);
                        setExtraTargetIds(next);
                        updateAdvanced({
                          ...advanced,
                          target_body_ids:
                            booleanTargetIds(targetBodyId, next) ?? [],
                        });
                      }}
                    />
                    <span className="truncate">{body.label}</span>
                  </label>
                ))}
            </div>
          </div>
        ) : null}
        {advanced.operation === "join" ? (
            <label className="block text-xs uppercase tracking-[0.18em] text-on-surface-muted">
              {t("panels.extrude.touching")}
              <Dropdown
                className="mt-2 w-full"
                value={advanced.touching ?? "separate"}
                label={t("panels.extrude.touching")}
                options={[
                  {
                    value: "separate",
                    label: t("panels.extrude.touchingSeparate"),
                  },
                  {
                    value: "one_body",
                    label: t("panels.extrude.touchingOneBody"),
                  },
                ]}
                disabled={disabled}
                onChange={(value) => {
                  updateAdvanced({
                    ...advanced,
                    touching: value as "separate" | "one_body",
                  });
                }}
              />
              <span className="mt-2 block text-[10px] tracking-wide text-on-surface-dim normal-case">
                {t("panels.extrude.touchingHint")}
              </span>
            </label>
          ) : null}

          {advanced.operation === "intersect" ? (
            <fieldset className="block text-xs uppercase tracking-[0.18em] text-on-surface-muted">
              <legend className="mb-2">{t("panels.extrude.result")}</legend>
              <div className="grid grid-cols-2 gap-2">
                {(["replace_target", "new_body"] as const).map((value) => (
                  <button
                    key={value}
                    type="button"
                    className={
                      advanced.intersect_result === value
                        ? "cad-action-primary"
                        : "cad-action-ghost"
                    }
                    disabled={disabled}
                    onClick={() => {
                      updateAdvanced({ ...advanced, intersect_result: value });
                    }}
                  >
                    {value === "replace_target"
                      ? t("panels.extrude.replaceTarget")
                      : t("panels.extrude.newBody")}
                  </button>
                ))}
              </div>
            </fieldset>
          ) : null}

          {needsTarget && availableTargetBodies.length > 1 ? (
            <label className="block text-xs uppercase tracking-[0.18em] text-on-surface-muted">
              {t("panels.extrude.targetBody")}
              {renderTargetBodyDropdown(targetBodyId ?? "__recent", (nextValue) => {
                setTargetBodyId(nextValue);
                void onPreviewTargetBody(nextValue);
              })}
            </label>
          ) : null}

          <label className="block text-xs uppercase tracking-[0.18em] text-on-surface-muted">
            {t("panels.extrude.extent")}
            <Dropdown
              className="mt-2 w-full"
              value={advanced.extent_mode}
              label={t("panels.extrude.extent")}
              options={[
                { value: "one_side", label: t("panels.extrude.oneSide") },
                { value: "symmetric", label: t("panels.extrude.symmetric") },
                { value: "two_sides", label: t("panels.extrude.twoSides") },
              ]}
              disabled={disabled}
              onChange={(value) => {
                const nextMode = value as ExtrudeExtentMode;
                updateAdvanced({
                  ...advanced,
                  extent_mode: nextMode,
                  side2:
                    nextMode === "one_side"
                      ? null
                      : advanced.side2 ?? advanced.side1,
                });
              }}
            />
          </label>

          <div className="space-y-3">
            {renderSideControls("side1", advanced.side1, t("panels.extrude.side1"))}
            {advanced.extent_mode === "two_sides"
              ? renderSideControls("side2", side2, t("panels.extrude.side2"))
              : null}
          </div>

          <fieldset className="rounded-md border border-outline-variant/70 p-3 text-xs uppercase tracking-[0.18em] text-on-surface-muted">
            <label className="flex items-center justify-between gap-3">
              <span>{t("panels.extrude.thin")}</span>
              <Checkbox
                checked={advanced.thin.enabled}
                disabled={disabled}
                ariaLabel={t("panels.extrude.thin")}
                onCheckedChange={(checked) => {
                  updateAdvanced({
                    ...advanced,
                    thin: { ...advanced.thin, enabled: checked },
                  });
                }}
              />
            </label>
            {advanced.thin.enabled ? (
              <div className="mt-3 space-y-3">
                <label className="block">
                  {t("panels.extrude.thickness")}
                  <input
                    className="cad-input mt-2"
                    type="number"
                    min="0.01"
                    step="0.01"
                    value={advanced.thin.thickness}
                    disabled={disabled}
                    onChange={(event) => {
                      updateAdvanced({
                        ...advanced,
                        thin: {
                          ...advanced.thin,
                          thickness: readNumberInputValue(event.currentTarget),
                        },
                      });
                    }}
                  />
                </label>
                <Dropdown
                  className="w-full"
                  value={advanced.thin.placement}
                  label={t("panels.extrude.thin")}
                  options={[
                    { value: "center", label: t("panels.extrude.center") },
                    { value: "inside", label: t("panels.extrude.inside") },
                    { value: "outside", label: t("panels.extrude.outside") },
                    {
                      value: "two_sides",
                      label: t("panels.extrude.twoSides"),
                    },
                  ]}
                  disabled={disabled}
                  onChange={(value) => {
                    updateAdvanced({
                      ...advanced,
                      thin: {
                        ...advanced.thin,
                        placement: value as ExtrudeThinPlacement,
                      },
                    });
                  }}
                />
                {advanced.thin.placement === "two_sides" ? (
                  <label className="block">
                    {t("panels.extrude.thickness2")}
                    <input
                      className="cad-input mt-2"
                      type="number"
                      min="0"
                      step="0.01"
                      value={advanced.thin.thickness2 ?? 0}
                      disabled={disabled}
                      onChange={(event) => {
                        updateAdvanced({
                          ...advanced,
                          thin: {
                            ...advanced.thin,
                            thickness2: readNumberInputValue(event.currentTarget),
                          },
                        });
                      }}
                    />
                  </label>
                ) : null}
              </div>
            ) : null}
          </fieldset>

          {previewError ? (
            <p className="rounded-md border border-danger/40 px-3 py-2 text-xs normal-case tracking-normal text-danger">
              {t("panels.extrude.previewFailed", { message: previewError })}
            </p>
          ) : null}

          {/* S5: the most common reason there is nothing to extrude is a sketch
              that only LOOKS closed. Point at the sketch panel, which names the
              exact ends (open / untied) and can tie them in one click.
              In an EDIT session (the feature exists) nothing is wrong with the
              sketch - the user simply deselected every surface, so say that
              instead: the sketch hint sent them looking for loose ends while the
              real problem was an empty selection. */}
          {selectedProfileCount === 0 ? (
            <p className="rounded-md border border-amber-400/30 bg-amber-400/5 px-3 py-2 text-xs normal-case tracking-normal text-on-surface/70">
              {phase === "active"
                ? t("panels.extrude.noSurfacesSelected")
                : t("panels.extrude.noProfileHint")}
            </p>
          ) : null}

        </ScrollArea>

        <div className="mt-4 flex shrink-0 gap-3">
          <button
            type="submit"
            className="cad-action-primary flex-1"
            disabled={
              disabled ||
              // An extrude with no surfaces builds nothing in EITHER phase: an
              // edit that emptied the selection must be cancelled (which restores
              // the surfaces), never committed as an empty no-op.
              selectedProfileCount === 0 ||
              Number(depth) === 0 ||
              !Number.isFinite(Number(depth)) ||
              (hasPreviewError && previewErrorBlocksConfirm !== false)
            }
          >
            {t("common.confirm")}
          </button>
          <button
            type="button"
            className="cad-action-ghost flex-1"
            disabled={disabled}
            onClick={() => {
              void onCancel();
            }}
          >
            {t("common.cancel")}
          </button>
        </div>
      </form>
    </section>
  );
}
