import { describe, expect, it, vi } from "vitest";

import type { ActiveExtrudeAction } from "./appState";
import { syncExtrudeProfileSelection } from "./extrudeProfileSync";

function pendingAction(): ActiveExtrudeAction {
  return {
    phase: "pending",
    featureId: null,
    featureIds: [],
    profileIds: ["profile-1"],
    automaticMode: false,
    initialDepth: 10,
    initialMode: "new_body",
    initialParameters: null,
    initialTargetBodyId: null,
    profileCount: 1,
    originalSnapshot: null,
  };
}

function contextFor(ref: { current: string }) {
  return {
    document: null,
    selectedSketchProfileIds: [] as string[],
    selectedSketchProfileIdsKey: "",
    selectedExtrudableFaceId: "feature-2:face:0" as string | null,
    lastExtrudeProfileUpdateRef: ref,
    getDefaultExtrudeSettings: () => ({
      mode: "new_body" as const,
      targetBodyId: null,
    }),
    createExtrudeFromSelectedFace: vi.fn(async () => {}),
    createExtrudeFromSelectedProfiles: vi.fn(async () => {}),
    updateExtrudeProfiles: vi.fn(async () => {}),
    setExtrudeAction: vi.fn(),
    runAction: async (action: () => Promise<void>) => {
      await action();
    },
  };
}

describe("syncExtrudeProfileSelection", () => {
  // Reported: deselecting the extruded surface left the panel on "0 surfaces
  // selected" while a body appeared and the preview kept sending requests. With a
  // face still selected, the pending branch re-created the extrude from that face
  // on every pass.
  it("creates the face extrude once when the profile selection empties", () => {
    const ref = { current: "profile-1" };
    const context = contextFor(ref);

    syncExtrudeProfileSelection({ extrudeAction: pendingAction(), ...context });
    syncExtrudeProfileSelection({ extrudeAction: pendingAction(), ...context });
    syncExtrudeProfileSelection({ extrudeAction: pendingAction(), ...context });

    expect(context.createExtrudeFromSelectedFace).toHaveBeenCalledTimes(1);
    expect(ref.current).toBe("");
  });

  it("takes the face input again after a new profile selection", () => {
    const ref = { current: "profile-1" };
    const context = contextFor(ref);

    syncExtrudeProfileSelection({ extrudeAction: pendingAction(), ...context });
    ref.current = "profile-9"; // a different profile was selected meanwhile
    syncExtrudeProfileSelection({ extrudeAction: pendingAction(), ...context });

    expect(context.createExtrudeFromSelectedFace).toHaveBeenCalledTimes(2);
  });

  it("does nothing while nothing is selected and no face is available", () => {
    const ref = { current: "profile-1" };
    const context = { ...contextFor(ref), selectedExtrudableFaceId: null };

    syncExtrudeProfileSelection({ extrudeAction: pendingAction(), ...context });

    expect(context.createExtrudeFromSelectedFace).not.toHaveBeenCalled();
    expect(context.createExtrudeFromSelectedProfiles).not.toHaveBeenCalled();
  });

  // Reported: "I can still deselect the surface and no error and the body shows
  // up." Emptying the feature rebuilds the body without the cut, so the material
  // it removed comes back. An edit session must keep its committed surfaces
  // instead of pushing an empty profile list.
  it("keeps the feature intact when an edit session empties its selection", () => {
    const ref = { current: "profile-1" };
    const context = contextFor(ref);
    const action: ActiveExtrudeAction = {
      ...pendingAction(),
      phase: "active",
      featureId: "feature-7",
      featureIds: ["feature-7"],
    };

    syncExtrudeProfileSelection({ extrudeAction: action, ...context });

    expect(context.updateExtrudeProfiles).not.toHaveBeenCalled();
    const update = context.setExtrudeAction.mock.calls.at(-1)?.[0];
    expect(update).toBeTypeOf("function");
    const next = update(action);
    expect(next?.profileCount).toBe(0);
    expect(next?.profileIds).toEqual([]);
  });
});
