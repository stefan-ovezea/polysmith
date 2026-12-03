// The mesh delta: the core sends only bodies whose triangles changed, so the
// client has to merge the reply into what it already holds, and it must tell the
// core what it holds on each request. Both halves are pinned here because a
// regression in either produces a silently stale or empty viewport.
import { describe, expect, it, beforeEach } from "vitest";

import {
  beginViewportRequest,
  knownMeshRevisions,
  mergeViewportMeshes,
  resetViewportMeshCache,
} from "./viewportMeshCache";
import type { ViewportMeshPrimitive, ViewportState } from "@/types";

function mesh(id: string, selected = false): ViewportMeshPrimitive {
  return {
    primitive_id: id,
    positions: "",
    normals: "",
    indices: "",
    is_selected: selected,
    appearance_color: null,
  };
}

function viewport(overrides: Partial<ViewportState>): ViewportState {
  return { meshes: [], ...overrides } as ViewportState;
}

// The scene arrays are only counted in these tests, so a minimal stand-in is
// enough; the real element types would add noise.
function scenePayload(overrides: Record<string, unknown>): ViewportState {
  return { meshes: [], ...overrides } as unknown as ViewportState;
}

describe("viewport mesh cache", () => {
  beforeEach(() => resetViewportMeshCache());

  it("treats a payload without revisions as a full snapshot", () => {
    mergeViewportMeshes(viewport({ meshes: [mesh("a"), mesh("b")] }));
    expect(Object.keys(knownMeshRevisions())).toEqual([]);
    expect(knownMeshRevisions()).toEqual({});
  });

  it("never adopts a scene-unchanged reply as a full snapshot", () => {
    // Reported: after arming a sketch tool, every sketch entity and body
    // vanished; switching back to the select tool brought them back. Arming a
    // tool does not bump the viewport revision, so the core answers
    // `scene_unchanged: true` with EMPTY arrays (it omits the face table and the
    // overlay). If such a reply is taken as a full snapshot the scene becomes
    // empty - and because it carries the same revision, every later request is
    // answered the same way.
    const full = mergeViewportMeshes(
      scenePayload({
        meshes: [mesh("a")],
        mesh_revisions: { a: "1" },
        sketch_lines: [{ line_id: "line-1" }],
        solid_faces: [{ face_id: "a:face:0" }],
      }),
    );
    expect(full?.sketch_lines).toHaveLength(1);

    // No beginViewportRequest(): the request flag still carries the previous
    // value, exactly the state a mis-timed call leaves behind.
    const merged = mergeViewportMeshes(
      scenePayload({
        meshes: [],
        mesh_revisions: { a: "1" },
        scene_unchanged: true,
        sketch_lines: [],
        solid_faces: [],
      }),
    );

    expect(merged?.sketch_lines).toHaveLength(1);
    expect(merged?.solid_faces).toHaveLength(1);
    expect(merged?.meshes.map((m) => m.primitive_id)).toEqual(["a"]);
  });

  it("ignores a scene-unchanged reply it has no base for, and recovers", () => {
    resetViewportMeshCache();
    const merged = mergeViewportMeshes(
      scenePayload({
        meshes: [],
        mesh_revisions: { a: "1" },
        scene_unchanged: true,
        sketch_lines: [],
      }),
    );
    expect(merged).toBeNull();

    // With no base held, the next request must be a full one - not a second
    // delta that would leave the scene empty forever.
    expect(knownMeshRevisions()).toEqual({});
    const recovered = mergeViewportMeshes(
      scenePayload({
        meshes: [mesh("a")],
        mesh_revisions: { a: "1" },
        sketch_lines: [{ line_id: "line-1" }],
      }),
    );
    expect(recovered?.sketch_lines).toHaveLength(1);
  });

  it("merges a delta into what the client already holds", () => {
    const full = mergeViewportMeshes(
      viewport({
        meshes: [mesh("a"), mesh("b")],
        mesh_revisions: { a: "1", b: "1" },
        removed_meshes: [],
        body_states: {
          a: { is_selected: false, appearance_color: null },
          b: { is_selected: false, appearance_color: null },
        },
      }),
    );
    expect(full.meshes.map((m) => m.primitive_id).sort()).toEqual(["a", "b"]);
    expect(knownMeshRevisions()).toEqual({ a: "1", b: "1" });

    // Only `b` changed; `a` must survive from the cache.
    beginViewportRequest();
    const delta = mergeViewportMeshes(
      viewport({
        meshes: [mesh("b")],
        mesh_revisions: { a: "1", b: "2" },
        removed_meshes: [],
        body_states: {
          a: { is_selected: true, appearance_color: "#ff0000" },
          b: { is_selected: false, appearance_color: null },
        },
      }),
    );
    expect(delta.meshes.map((m) => m.primitive_id).sort()).toEqual(["a", "b"]);
    expect(knownMeshRevisions()).toEqual({ a: "1", b: "2" });
    // The small per-body state lands on the cached geometry.
    const a = delta.meshes.find((m) => m.primitive_id === "a")!;
    expect(a.is_selected).toBe(true);
    expect(a.appearance_color).toBe("#ff0000");
  });

  it("reuses the cached scene when the revision matched", () => {
    const full = mergeViewportMeshes(
      viewport({
        revision: 7,
        meshes: [mesh("a")],
        mesh_revisions: { a: "1" },
        removed_meshes: [],
        body_states: { a: { is_selected: false, appearance_color: null } },
        solid_faces: [
          { face_id: "f:face:0", is_selected: false },
          { face_id: "f:face:1", is_selected: false },
        ] as never,
        edges: [{ id: "e1" }] as never,
      }),
    );
    expect(full.solid_faces).toHaveLength(2);

    // Same revision: the core sent no faces and no edges, only the selection.
    beginViewportRequest();
    const delta = mergeViewportMeshes(
      viewport({
        revision: 7,
        scene_unchanged: true,
        selected_faces: ["f:face:1"],
        meshes: [],
        mesh_revisions: { a: "1" },
        removed_meshes: [],
        body_states: {},
        solid_faces: [] as never,
        edges: [] as never,
      }),
    );
    expect(delta.solid_faces).toHaveLength(2);
    expect(delta.edges).toHaveLength(1);
    expect(delta.solid_faces[0].is_selected).toBe(false);
    expect(delta.solid_faces[1].is_selected).toBe(true);
  });

  it("drops bodies the core reports as removed", () => {
    mergeViewportMeshes(
      viewport({
        meshes: [mesh("a"), mesh("b")],
        mesh_revisions: { a: "1", b: "1" },
        removed_meshes: [],
        body_states: {},
      }),
    );
    beginViewportRequest();
    const delta = mergeViewportMeshes(
      viewport({
        meshes: [],
        mesh_revisions: { a: "1" },
        removed_meshes: ["b"],
        body_states: {},
      }),
    );
    expect(delta.meshes.map((m) => m.primitive_id)).toEqual(["a"]);
  });

  it("replaces the cache when the request carried no fingerprints", () => {
    // First fetch: no fingerprints, so a full snapshot must REPLACE the cache -
    // merging it left the previous document's bodies behind as ghost geometry.
    beginViewportRequest();
    mergeViewportMeshes(
      viewport({
        meshes: [mesh("old-a"), mesh("old-b")],
        mesh_revisions: { "old-a": "1", "old-b": "1" },
        removed_meshes: [],
        body_states: {},
      }),
    );
    expect(Object.keys(knownMeshRevisions()).sort()).toEqual(["old-a", "old-b"]);

    // A new document reloads with different ids; the request sends no fingerprints
    // when the cache was reset, and the reply replaces everything.
    resetViewportMeshCache();
    beginViewportRequest();
    const replaced = mergeViewportMeshes(
      viewport({
        meshes: [mesh("new-a")],
        mesh_revisions: { "new-a": "1" },
        removed_meshes: [],
        body_states: {},
      }),
    );
    expect(replaced.meshes.map((m) => m.primitive_id)).toEqual(["new-a"]);
    expect(knownMeshRevisions()).toEqual({ "new-a": "1" });
  });

  it("keeps the cut overlay a scene-unchanged reply carries", () => {
    // Reported: selecting a cut extrude showed the body cut but never the red
    // cutter, so a 200 mm tool through a 20 mm plate showed no extension. The
    // overlay is emitted from what is SELECTED, not from scene geometry, so the
    // core sends it on a `scene_unchanged` reply too - and reusing the previous
    // reply's array here dropped exactly that.
    const full = mergeViewportMeshes(
      scenePayload({
        meshes: [mesh("a")],
        mesh_revisions: { a: "1" },
        solid_faces: [],
        selected_faces: [],
        cut_previews: [],
      }),
    );
    expect(full?.cut_previews).toEqual([]);

    const cutter = {
      id: "feature-2",
      positions: "cG9zaXRpb25z",
      normals: "",
      indices: "aW5kaWNlcw==",
    };
    const merged = mergeViewportMeshes(
      scenePayload({
        meshes: [],
        mesh_revisions: { a: "1" },
        scene_unchanged: true,
        solid_faces: [],
        selected_faces: [],
        cut_previews: [cutter],
      }),
    );

    expect(merged?.cut_previews).toEqual([cutter]);
    // The body still comes from the cache, not from the delta.
    expect(merged?.meshes.map((m) => m.primitive_id)).toEqual(["a"]);
  });

  it("clears the overlay when the cut is deselected", () => {
    // The other half: a scene-unchanged reply with no previews must take the
    // overlay away again, or the red tool would stay on screen after the panel
    // closes.
    mergeViewportMeshes(
      scenePayload({
        meshes: [mesh("a")],
        mesh_revisions: { a: "1" },
        solid_faces: [],
        selected_faces: [],
        cut_previews: [
          {
            id: "feature-2",
            positions: "cG9zaXRpb25z",
            normals: "",
            indices: "aW5kaWNlcw==",
          },
        ],
      }),
    );
    const merged = mergeViewportMeshes(
      scenePayload({
        meshes: [],
        mesh_revisions: { a: "1" },
        scene_unchanged: true,
        solid_faces: [],
        selected_faces: [],
        cut_previews: [],
      }),
    );
    expect(merged?.cut_previews).toEqual([]);
  });
});
