# Session handoff — 2026-12-02

Compact state for continuing the mesh-import / mesh-conversion work. Read this
instead of replaying the conversation.

## Where the tree stands

- Branch `perf/body-compile-cache`, HEAD `4bbaeaf4` (2026-11-24).
- **Every change below is uncommitted.** Nothing was committed this session.
- Gates as of the last run: `pnpm core:rebuild` clean, `pnpm test:core` **94/94**,
  `pnpm test:ui` **24 files / 136 tests**, `tsc --noEmit` clean, `pnpm lint` clean.
- The app holds `native/cad-core/build/cad_core.exe` while it runs, so
  `pnpm core:build` fails its post-build copy until the app is closed. The
  `Release/` binary is current; close the app, then `pnpm core:rebuild && pnpm dev`.

## What this session changed (all uncommitted)

Trigger: importing a 36 960-triangle STL and "Convert Mesh" made the app
unusable, and the converted body could not be sketched on.

1. **Faceted conversion** — `convert_mesh_to_solid(feature_id, params)` in
   `core/geometry/mesh_import_helpers.{h,cpp}` now copies the mesh's own
   topology into a B-rep: one shared `TopoDS_Edge` per undirected mesh edge, one
   planar face per triangle with pcurves from
   `BRepLib::BuildPCurveForEdgeOnPlane`, one shell/solid per connected
   component (union-find). Sewing is only the fallback for a mesh that cannot
   close. The old 5-12 s sew+`UnifySameDomain` path and its face-count refusal
   are gone.
2. **Sketching on the converted body** — `kMaxUnifyFaceCount` 10 000 → 50 000 so
   the coplanar merge always makes real faces; above `kMaxPickFaceCount`
   (4 000) the viewport now emits the **largest `kSelectedPickFaceCount` (800)**
   faces by area (`viewport.cpp`, `body_face_helpers.inc`) instead of none.
   Pick targets exist again, so `start_sketch_on_face` works.
3. **Extrude into a mesh body is refused** — `extrude_profiles` rejects a
   boolean extrude whose explicit target is a `mesh_import` body (it used to
   leave the plug as a third, unjoined body). UI side:
   `booleanTargetBodies()` in `app/extrudeCreationState.ts` keeps mesh bodies out
   of the Extrude target list (both previews).
4. **Mesh-import read cache** — `build_mesh_import_shape(feature_id, params)`
   caches by feature id, validated against the STL's size + write time, so an
   unchanged file is read once per session (1.54 s/edit → 0.38 s).
5. **Converted-solid cache** — `mesh_to_body` keeps its live handle in
   `import_runtime` (the step_import pattern) instead of `BRepTools::Read` per
   compile.
6. **Snapshots compressed** — `shape_snapshot.h` stores
   `PSBR1:<bytes>:<base64 deflate>`; legacy ASCII files are upgraded **on load**
   (`document_lifecycle.cpp`). `test.polysmith` 36.4 MB → 14.65 MB. Note the
   base64 encoder must go through `unsigned char` (`static_cast<unsigned>(char)`
   sign-extends and silently corrupts every snapshot — test 25 pins all 256 byte
   values).
7. **Status machine fixed** — an `error` event no longer sets `status: "error"`
   (`cadCoreStore.ts`); the ribbon is `disabled={status !== "connected"}`, so a
   refused command used to grey out the whole app. `state/coreStatus.test.ts`.

Tests added in `native/cad-core/tests/stl_import_test.cpp` (23-27): faceted
conversion, read cache, snapshot container, sketch on a large converted body,
boolean-into-mesh refused.

## Measured on the reported file (`s20_FE_case_v4.stl`, 36 960 triangles)

| | |
|---|---|
| conversion | ~9 s end to end (build 4.4 s, merge 2.6 s), one **valid** solid |
| faces | 31 602 after the merge, largest **5 218 mm²** |
| selectable | 800 largest (sketch works; verified with a rectangle) |
| viewport | 4.9 s first, 0.14 s cached |
| per edit | ~3.3 s (tessellating the 31 602-face body) |
| project file | ~20 MB with that body (compressed snapshot) |

## Known limits (deliberate, not bugs)

- Faces beyond the largest 800 are not pickable (cost bound).
- ~3.3 s per edit on a 31 000-face body; the fix is reusing the source mesh as
  the body's display mesh.
- The B-rep snapshot is ~20 MB for such a body; storing the mesh + parameters
  instead would cut it to ~2 MB.
- `test.polysmith` still contains the stray `Extrude` plug body; delete it and
  redo the plug with target **Convert Mesh**.

## Vendored library updates (DONE 2026-12-02, later in the session)

| library | was | now | note |
|---|---|---|---|
| zlib | 1.3.1 | **1.4** | in-tree; CMake options renamed (`ZLIB_BUILD_TESTING`, shared/static split); needs `third_party/zlib/zconf.h` in the tree |
| libharu | 2.4.4 | **2.4.6** | in-tree; config template lost the autoconf defines |
| OCCT | `8.0.1.dev-37dd5686` | **`V8_0_2`** = `83f9abe9` | `.gitmodules` now the official `Open-Cascade-SAS/OCCT` (the mirror had no tags) |
| FreeType | `VER-2-14-3` | **`VER-2-15-0`** | rebuilt into `third_party/freetype-install` |
| planegcs | `1.1.6+1` | **`1.3`** | a no-op for us: the C++ solver sources are byte-identical; only the WASM CMake/TS changed |
| nlohmann / Clipper2 / libdxfrw / OndselSolver | — | unchanged | still current / not built |

Verified after all of it: `pnpm core:build`, `pnpm test:core` **94/94** both before
and after the OCCT rebuild. Details and the zlib `ZLIB_CONF_WRITTEN` trap are in
`wiki/Implementation-Log.md` under 2026-12-02.

**The submodule pins are unstaged**, so `pnpm deps:sync` (or `bootstrap`) will
reset them to the old SHAs until they are `git add`-ed.

## Later fixes the same day (after this handoff was written)

Five user reports, all unrelated to the library work, all fixed and tested. The
last two came after this list was first written: the extrude Join landmine (two
copies of the "targetless join becomes new_body" rule) and the viewport
scene-unchanged merge that blanked the sketch while a tool was armed - both in
`wiki/Implementation-Log.md` under 2026-12-02.

1. **Extrude offered only "New body"** — `canCombineExtrudeWithExistingBody`
   allowed only box/cylinder/extrude features, so a STEP-import body (the
   reported `test.polysmith`) disabled Join/Cut/Intersect. Availability now
   derives from `booleanTargetBodies` (via `extrudeOperationAvailability`), the
   dropdown greys out what is unavailable, and the stale field/plumbing is gone.
2. **Permanent blue "Sketch plane re-bound to a near-identical face"** — the
   STEP import has three `PLANE` entities at one placement, so the 95 % tie rule
   fired forever and redefinition re-created it. The resolver now separates
   *exact* (1e-4 rad, 1 µm perpendicular) from *near-identical*; exact matches
   never warn and keep the stored index. Defence 6 in
   `wiki/Topological-Naming-Problem.md`.
3. **`RangeError: Invalid array length` from the viewport grid** — a
   near-edge-on camera projected the corners ~1e8 mm away; the grid loop then
   overflowed the array every frame. Bounds now fall back below a 0.05
   projection dot and `buildDynamicGrid` caps at 2000 lines per axis.
   `apps/desktop-ui/src/layout/viewport/grid.test.ts`.

## Next step, in order

1. Close the app, `pnpm core:rebuild && pnpm dev`, verify: convert the STL,
   sketch on a flat face, extrude-join into **Convert Mesh** (the mesh entry is
   gone from the target list). The kernel is now 8.0.2, so re-check booleans and
   STEP import too.
2. Stage the three submodule pins, then commit (both need the user's permission).
3. Remaining ideas from the last session: reuse the source mesh as the display
   mesh for converted bodies (~3.3 s per edit), and store mesh+params instead of
   the B-rep snapshot (~20 MB → ~2 MB).

## Not mine

`compile_bodies_finalize.inc`, `viewport_working_sets.inc` and the
`projects/*.json|.nc` files were already modified in the working tree before
this session.
