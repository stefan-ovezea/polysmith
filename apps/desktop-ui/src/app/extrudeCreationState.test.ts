import { describe, expect, it } from "vitest";

import type { DocumentState, ViewportState } from "../types/ipc";
import {
  booleanTargetBodies,
  extrudeOperationAvailability,
  initialSideDistance,
  pendingExtrudeActionFromSelection,
} from "./extrudeCreationState";

describe("pendingExtrudeActionFromSelection", () => {
  // The panel renders the operation dropdown from `initialMode` (see
  // ExtrudePreviewPanel -> advanced.operation). `automaticMode: true` made the
  // create path send `mode: null`, so the dropdown said "New body" while the
  // core decided join/cut per profile group: 56 selected faces produced 20+
  // extrude blocks and no new bodies (the prisms were cut into the existing
  // plate). The action must carry the mode it displays.
  it("sends the mode the panel displays instead of asking the core to decide", () => {
    const action = pendingExtrudeActionFromSelection({
      selectedSketchProfileIds: ["profile-circle-circle-1"],
      selectedExtrudableFaceId: null,
      selectedSketchEntityIds: [],
      defaultSettings: { mode: "new_body", targetBodyId: null },
    });

    expect(action.automaticMode).toBe(false);
    expect(action.initialMode).toBe("new_body");
    expect(action.profileIds).toEqual(["profile-circle-circle-1"]);
  });

  it("keeps the resolved join target for a sketch on a body face", () => {
    const action = pendingExtrudeActionFromSelection({
      selectedSketchProfileIds: ["profile-circle-circle-1"],
      selectedExtrudableFaceId: null,
      selectedSketchEntityIds: [],
      defaultSettings: { mode: "join", targetBodyId: "feature-7" },
    });

    expect(action.automaticMode).toBe(false);
    expect(action.initialMode).toBe("join");
    expect(action.initialTargetBodyId).toBe("feature-7");
  });
});

describe("booleanTargetBodies", () => {
  // Reported: extruding a plug into the imported MESH body left the plug as a
  // third, unjoined body sitting on both ("I just plugged one hole but now it is
  // plugged on both"). A mesh_import body is a surface, so it is not offered as
  // a boolean target; the core refuses one too (extrude_profiles).
  const document = {
    feature_history: [
      { feature_id: "feature-5", kind: "mesh_import", name: "Mesh Import" },
      { feature_id: "feature-6", kind: "mesh_to_body", name: "Convert Mesh" },
      { feature_id: "feature-7", kind: "box", name: "Box" },
    ],
  } as unknown as DocumentState;
  const viewport = {
    bodies: [
      { id: "feature-5", label: "Mesh Import" },
      { id: "feature-6", label: "Convert Mesh" },
      { id: "feature-7", label: "Box" },
    ],
  } as unknown as ViewportState;

  it("omits mesh bodies, which cannot take a boolean", () => {
    expect(
      booleanTargetBodies(document, viewport).map((body) => body.id),
    ).toEqual(["feature-6", "feature-7"]);
  });

  it("still honours the caller's exclusions", () => {
    expect(
      booleanTargetBodies(document, viewport, ["feature-7"]).map((b) => b.id),
    ).toEqual(["feature-6"]);
  });
});

describe("initialSideDistance", () => {
  // Reported: "the extrude panel does not keep the sign. I put -3 to cut and the
  // operation went OK but re editing the operation from timeline it comes up
  // without the sign." The core stores depth = -3 with side1.distance = 3, so
  // the field showed 3 while the feature stayed correct.
  it("shows the signed depth for a one-sided extrude", () => {
    expect(initialSideDistance(3, -3, "one_side")).toBe(-3);
  });

  it("leaves a positive one-sided extrude alone", () => {
    expect(initialSideDistance(3, 3, "one_side")).toBe(3);
  });

  it("keeps per-side distances for two-sided extents", () => {
    expect(initialSideDistance(3, -3, "two_sides")).toBe(3);
    expect(initialSideDistance(3, -3, "symmetric")).toBe(3);
  });

  it("does not rewrite a side distance that disagrees with depth", () => {
    expect(initialSideDistance(7, -3, "one_side")).toBe(7);
  });
});

describe("extrudeOperationAvailability", () => {
  // Reported: "I cannot choose any operation from the dropdown except New body.
  // The Join operation is automatically chosen on selecting a new surface to
  // extrude." The document was one STEP import plus a sketch on its face: the
  // old availability test looked for a box, a cylinder or an extrude in the
  // feature history, so a perfectly good imported solid disabled Cut and
  // Intersect outright and the dropdown ignored them while a picked face had
  // already resolved the mode to Join.
  const stepDocument = {
    feature_history: [
      { feature_id: "feature-11", kind: "step_import", name: "STEP Import" },
      { feature_id: "feature-12", kind: "sketch", name: "Sketch" },
    ],
  } as unknown as DocumentState;
  const stepViewport = {
    bodies: [{ id: "feature-11", label: "STEP Import" }],
  } as unknown as ViewportState;

  it("offers join, cut and intersect when the only body is an imported solid", () => {
    const bodies = booleanTargetBodies(stepDocument, stepViewport);

    expect(bodies.map((body) => body.id)).toEqual(["feature-11"]);
    expect(extrudeOperationAvailability(bodies.length, 1)).toEqual({
      new_body: true,
      join: true,
      cut: true,
      intersect: true,
    });
  });

  it("keeps join available for touching profiles with no target at all", () => {
    expect(extrudeOperationAvailability(0, 3)).toEqual({
      new_body: true,
      join: true,
      cut: false,
      intersect: false,
    });
  });

  it("offers only a new body when there is nothing to combine with", () => {
    expect(extrudeOperationAvailability(0, 1)).toEqual({
      new_body: true,
      join: false,
      cut: false,
      intersect: false,
    });
  });
});
