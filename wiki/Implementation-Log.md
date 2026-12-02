# PolySmith Implementation Log

This document tracks concrete implementation milestones as they land in the codebase.

## 2026-12-02

### FIXED: a cut whose cylinder matches an existing bore, and booleans judged by their result

The defect recorded below is fixed. It was neither the boolean nor the imported
target — it was the **tool**.

A symmetric or two-sided extrude was built as two prisms, one per side, fused at
the sketch plane. That leaves the lateral surface with a doubled seam and the mid
circle in its boundary wire (17 TShapes, 5 surfaces, an 8-edge lateral wire,
against 13 / 3 / 4 for a plainly built cylinder), and OCCT then drops that tool
against a body whose face lies on the same cylinder. Measured on
`projects/test.polysmith` against the same body:

| tool | result |
|---|---|
| the feature's own two-sided tool | `Cut` removes 0.000105 mm3 (a no-op) |
| a freshly built cylinder, same radius/axis/height | removes **588.667 mm3** |
| the feature's tool against a plain 80 mm block | removes its whole volume, 11773.348 mm3 |

So the tool was well-formed on its own and wrong only in company — which is why
fuzzy values, a grown tool, the compound path and per-solid cuts all changed
nothing.

**Fix 1 — one prism.** `primitive_extrude_shapes.inc` builds a symmetric or
two-sided extrude as ONE prism spanning both sides, offset by side 2's distance.
Fusing is kept only where the sides are not one straight prism: a taper flips with
the side, and a per-side start offset means the sides no longer meet at the plane.

**Fix 2 — judge the result, not a guess.** `compile_bodies_feature_insert.inc` had
a pre-flight gate that asked a `Common` whether the tool "intersects with volume",
falling back to bounding-box overlap when the `Common` gave no solid. Bounding
boxes "overlap" for any two shapes whose boxes meet, so the gate reported an
overlap for a cylinder cutting a bore of its own radius, and it also missed the
floating lump it was written for: a Join whose tool sits in a void inside the
body's box was fused in as a lump. The gate is gone. Booleans now run first and
are judged from the result — a Cut that changes no volume says "removes no
material" and leaves the body (and its face and edge ids) alone; a Join that adds
a solid instead of merging is refused with the old message. A boolean that fails
no longer replaces the body with the tool, and one tool-solid loop serves the
compound and single-solid cases alike (the single-solid path used to cut
`target_shape` rather than the accumulated result).

Verified on the reported document, headless (`get_viewport_state`, volume from the
triangle soup): **35584.776 -> 34997.597 mm3**, i.e. the cut now removes
587.18 mm3, and the triangle count goes 36896 -> 36900 as the hole appears.

**Fix 3 — a body the cut consumes is removed, not emptied.** A cut that takes the
whole body used to leave it in the list with an empty shape: a body with nothing
in it, still holding face and edge ids. It is now dropped (with its pick shape
cleared and its root primitive marked consumed, so the legacy path does not draw
it). Removal is guarded the way SolidCraft guards it (their `tools_may_cover`,
#15700): accepted only when the tool's box could have covered the body. A boolean
that loses a body its tool could not cover is a kernel failure, and deleting the
user's part for it is the worst outcome available — the body is kept and the cut
warns instead. A cut or intersect with no body left to act on no longer slips
into the "new body" branch; a targetless Join still becomes one, by rule.

Tests: `tests/boolean_cut_test.cpp` builds the tool through the real builder and
asserts it is one prism (fails on the fused construction with two edges in the
sketch plane); `tests/boolean_result_test.cpp` pins a Join into a void being
refused (it welds a second solid on the old path: 121716.8 -> 123287.6 mm3), a Cut
with nothing in its path being a no-op, and a real Cut still cutting.
`pnpm test:core` **96/96**.

### OPEN DEFECT (fixed above): a CUT whose cylinder matches an existing bore removes nothing on an imported body

**Status: fixed — see the entry above.** The write-up is kept because its two
wrong conclusions are worth not repeating: the boolean was fine, and a
`Common` that returns nothing does not prove there is nothing to cut.

Reported: re-editing a cut on `projects/test.polysmith` (a STEP import plus a
joined plate) and switching it to **two sides** produces no hole. One side points
into the bore that is already open, the other into the imported body. The
expectation is Fusion's: a cut takes whatever is in its way, and cutting air is
not an error.

Measured facts, all reproducible from the saved document:

- The cutter is correct. Its preview is a Ø19.36 mm cylinder spanning
  `y = −37.51 … +2.49`, on the same axis as the bore (`x = 1.45`, `z = −3.55`,
  frame origin `y = −17.505`, normal `+Y`), and its radius equals the bore's
  radius exactly (9.679324884978216 mm, both taken from the same sketch circle).
- There IS material for the second side to remove. Ray-parity on the body mesh
  (cast `+X` from the axis at `z = −3.55`; an odd crossing count means inside)
  finds a solid web at **`y = −19.5 … −18.0`**, i.e. across the bore, inside the
  cutter.
- The boolean reports success and changes nothing: `BRepAlgoAPI_Cut` with
  `IsDone() = 1`, target volume 35 571.46 mm³, result 35 571.46 mm³ — identical.
  Deleting the cut feature leaves the document volume at the same number, so the
  feature contributes no geometry at all.
- The same operations on a plain body behave correctly: a 40×20×10 box cut with a
  Ø10 circle goes 8000 → 7373.3 mm³ (blind, 8 deep) and → 7216.6 mm³ (7 faces,
  through) when the extent is two-sided 20/20. So the extent math, the shape
  builder and the branch selection are not the problem.

What was tried in the core, none of which removed the web:

| attempt | result |
|---|---|
| `SetFuzzyValue` 1e-4, 1e-3, 1e-2 on the cut | unchanged volume |
| tool grown about its centre by 0.01 %, 0.1 %, 1 % | unchanged volume |
| compound (per-solid) path routed through the same robust cut | unchanged volume |
| cutting each solid of the imported body separately | unchanged volume |

Because the same cut works on a plain body, the suspicion is the imported target:
a STEP compound whose solids overlap or carry tolerances the BOP will not resolve
against a shell that shares faces with the cutter. Nothing is proven, and the
experiments were reverted rather than left to rot in the tree.

What was planned next — a minimal repro, `ShapeFix_Shape` on the target, `BOPAlgo`
with glue, subtracting `Common(target, tool)` — was tried; `ShapeFix_Solid` leaves
the tool unchanged (`IsSame` = 1) and none of the glue or tolerance variants
changed the outcome, because the tool was being dropped, not mis-tolerated.

Reproducing the measurement without the UI: load the document in the core, request
`get_viewport_state`, decode `meshes[0].positions` and `indices16`, and compute the
signed mesh volume; compare it with and without the cut feature. `.tmptest/cut-volume.mjs`
does exactly this.

### Extrude preview: deselecting every profile no longer re-creates a body

Reported: "during preview I deselected the extruded surface showing 0 surfaces
selected and the corresponding body shows up. The preview is still sending empty
request."

The core half is correct and was measured: emptying the profile list removes the
body (`bodies=0 meshes=0`), a second empty update is idempotent, and the delta
reply carries `removed_meshes: ["feature-3"]` plus an empty `mesh_revisions`, so
the client is explicitly told to drop the mesh.

The UI half had a repeat path. With no profile selected but a **face** still
selected, `syncExtrudeProfileSelection`'s pending branch called
`createExtrudeFromSelectedFace` on every pass - re-creating an extrude from that
face while the panel read "0 surfaces selected", which put a body back on screen
and issued a command per pass. It now runs once per emptied selection, using the
same marker the active branch already used, and re-arms when a profile is
selected again.

**The empty request itself was the real defect** (second report: "I can still
deselect the surface and no error and the body shows up"). An edit session used to
push an empty profile list to the core, which emptied the feature and rebuilt the
body WITHOUT the operation - so an emptied CUT gave back the material it had
removed, with nothing to explain it. An edit session no longer sends that update
at all: the feature keeps its committed surfaces until one is picked again, the
body does not change on deselect, the panel says "No surfaces selected. Pick at
least one surface, or cancel.", Confirm is disabled while the selection is empty,
and Cancel restores the selection.

Tests: `app/extrudeProfileSync.test.ts` - one face-extrude per emptied selection,
re-armed by a new profile selection, nothing at all when no face is available, and
an edit session that keeps the feature intact instead of pushing an empty list.
`pnpm test:ui` 26 files / 152 tests, `tsc --noEmit` and `pnpm lint` clean.

**The alarm**, following the same report ("no alarm or error ... and the same
after commit and re-edit"):

- `update_extrude_profiles` marks an emptied extrude `status = "warning"` with
  "No surfaces selected - this extrude builds nothing. Pick surfaces, or cancel
  the operation." The re-bind path already clears it when surfaces come back.
- The reload path (`refresh_linked_extrude_features`) used to describe an emptied
  extrude as "Extrude source profile no longer exists. Edit the source sketch ...",
  which sent the user hunting for a sketch problem that was not there. It now
  reports "No surfaces are selected for this extrude, so it builds nothing. Pick
  surfaces, or delete the feature." with `parameters_summary` "No surfaces
  selected".
- The body compiler logs the same thing once per build for any extrude with an
  empty profile list, **including boolean ones** - an emptied CUT silently
  restores the material it used to remove, which is what "the body comes back"
  was.

Verified on the reported document: reloading `projects/test.polysmith` now yields
`feature-28 status=warning broken=true "No surfaces are selected for this
extrude, so it builds nothing."`; the panel shows the message and the body keeps
its last valid shape. `pnpm test:core` **94/94**.

**The panel message.** While *editing*, an emptied selection showed the
sketch-side hint "No closed profile yet. If the sketch looks closed, open it and
check Loose ends …" - in an edit session nothing is wrong with the sketch, the
user simply deselected every surface, so it sent them hunting for loose ends. The
panel now picks the message by phase: an edit session says "No surfaces selected.
Pick at least one surface, or cancel." and the sketch hint stays for a new extrude
whose sketch really is open. Confirm is now disabled for an empty selection in
**both** phases - an emptied edit can only be committed as a no-op, so it must be
cancelled, which restores the surfaces.

### Extrude: editing the depth no longer throws the Extent away

Reported: "during preview with the extent symmetric, updating the value for
dimension changes the symmetric to one side in the background ... if I commit and
re edit it says one side."

Cause: `update_extrude_depth` set `extent_mode = "one_side"`, `side1.distance =
|depth|` and `side2 = nullopt` on every call. The panel's distance field drives
that command, so touching the value collapsed a symmetric or two-sided extrude
back to one side, and the re-edited feature read the collapsed parameters back.

Fix: a depth edit now changes the distance only. `side1.distance` follows the
value, symmetric mirrors it into `side2`, `one_side` clears any stale second
side, and `two_sides` keeps its own `side2` distance. `normalize_extrude_parameters`
then derives `depth`.

Verified through the core (same commands the panel sends):

| action | extent after | geometry |
|---|---|---|
| symmetric, 20 | symmetric | z −10..+10 |
| then depth 30 | **symmetric** | z −15..+15 |
| two sides 20 / 5 | two_sides | z −5..+20 |
| then depth 12 | **two_sides** | z −5..+12 |

Audited the rest of the panel for the same class of reset: Extent, start offset,
taper, thin wall and intersect result all travel in one `update_extrude_parameters`
patch (fixed above), the mode dropdown goes through `update_extrude_mode`, and the
target dropdown through `update_extrude_target_body` - neither touches
`extent_mode`. The depth input was the only control that did.

Tests: `test_extent_modes_build_both_sides` now also asserts the extent survives
`update_extrude_depth`. `pnpm test:core` **94/94**.

### Extrude advanced block: Extent / Taper / Thin were dropped before they arrived

Reported: "I have in the extrude panel 'Extent' drop down. I have the feeling that
only 'one side' is implemented because the others do not do anything."

They were right, and the geometry was never the problem: `build_extrude_shape`
already builds a second side for `symmetric` (half the distance either way) and
`two_sides` (its own distance per side). The command was rejected on arrival.

Cause: the panel's advanced block sends **only the fields it changed** - for a
new extrude it sends `{extent_mode, side1, side2, thin, operation}` and no
identity. `update_extrude_parameters` parsed that with the create-form parser,
which demands `sketch_feature_id`, `profile_id`, `plane_id`, `profile_kind`,
`start_x/start_y/width/height/radius/depth`, and answered
`INVALID_COMMAND: Missing field: sketch_feature_id`. Every Extent, start offset,
taper, thin-wall and intersect-result change died there: the panel showed the new
value while the body kept the old extent.

Changes:

1. `parse_extrude_parameters_from_payload` has a patch form: it starts from the
   feature's current parameters and overwrites only what the payload carries. The
   create form still requires the identity fields, so a malformed create payload
   still fails loudly.
2. `update_extrude_parameters` resolves the feature first and parses the payload
   as a patch on its parameters (falling back to the strict form when the feature
   is not found, where the update fails anyway).

Verified through the core with the same commands the panel sends (advanced fields
only), on a 40x20 plate:

| extent | before | after |
|---|---|---|
| one side, 10 | z 0..10 | z 0..10 |
| symmetric, 20 | z 0..10 (unchanged) | **z −10..+10** |
| two sides, 20 / 5 | z 0..10 (unchanged) | **z −5..+20** |

Tests: `test_extent_modes_build_both_sides` in `extrude_refresh_test.cpp` pins
both extra extents by bounding box. `pnpm test:core` **94/94**.

### Extrude Join: an untargeted Join joins the body instead of landing beside it

Reported: "the extrusion has problem and it creates separate body instead of
Join". `projects/test2.polysmith` stores the smoking gun: `feature-9` has
`mode = "new_body"` while `operation = "join"`, with no target body.

Cause: two functions normalised the same pair of fields, and only one of them
could tell the two meanings of "Join" apart. `normalize_extrude_operation_mode`
(document layer) downgrades a targetless join to `new_body` so several touching
profiles merge into ONE body; `normalize_extrude_parameters` (geometry layer)
carried a second copy of that rule and ran after it, so even a deliberate Join
was downgraded again. Over an existing body that turns the prism into a new body
beside the one it should have joined.

Changes:

1. The create path now resolves what an untargeted Join means: the body the
   solid touches, else the body it intersects, is stored as the target. Only a
   solid that meets nothing falls back to the profile-merge form
   (`mode` new_body, `operation` join) - which the multi-profile suites pin.
2. `normalize_extrude_parameters` no longer derives `mode` from `operation`. The
   rule lives only in `normalize_extrude_operation_mode`, where the profile-merge
   split is known: two copies disagreeing is what made the first fix look inert.
3. Explicit updates - `update_extrude_mode`, `update_extrude_parameters`,
   `update_extrude_target_body` and the face extrude - pass
   `keep_untargeted_join`, so picking Join, or clearing the target back to "Most
   recent body", no longer turns it into a new body.

Tests: `test_join_without_a_target_joins_the_existing_body` in
`extrude_refresh_test.cpp` - two overlapping plates, Join with no target, one
body and the feature keeping both `mode` and `operation` at join.
`pnpm test:core` **94/94**, including `multi_profile_extrude_test`, which pins
the profile-merge form and the automatic join/cut paths.

A document already saved with `mode = "new_body", operation = "join"` cannot be
told apart from a legitimate profile merge, so it is not repaired on load: pick
Join once more on that feature and it sticks.

### Viewport: a "scene unchanged" reply can no longer empty the screen

Reported: "trying a new sketch I draw a rectangle and it is not visible ... I
close the sketch and I can see both rectangles ... when I arm a tool all
geometries are invisible again."

Cause: `get_viewport_state` answers a client that already holds the current
revision with `scene_unchanged: true` and **empty arrays** — the face table and
the overlay are omitted on purpose. Arming a sketch tool does not bump the
viewport revision (the core's `set_sketch_tool` does not call
`bump_geometry_revision`), so arming a tool is exactly when such a reply arrives.
`mergeViewportMeshes` decided "delta or full snapshot?" from a module-level flag
set when the *request* was sent, so a reply could be classified against a
different request — and a scene-unchanged reply taken as a full snapshot replaces
the whole scene with nothing. It also carried the same revision, so every later
request was answered the same way: the sketch stayed invisible.

Changes:

1. A `scene_unchanged` reply is now **always** treated as a delta, whatever the
   request bookkeeping says.
2. With no base to merge into it is ignored entirely (`mergeViewportMeshes`
   returns null, the store keeps its current viewport) instead of adopting an
   empty scene, and because no base is recorded the next fetch is a full
   snapshot — so the state heals itself rather than sticking.
3. `cadCoreStore` respects the null and leaves the viewport alone.

Tests: two cases in `lib/viewportMeshCache.test.ts` — a scene-unchanged reply
arriving with a stale request flag must keep the sketch lines / faces / meshes,
and one arriving with no base must be ignored and followed by a successful full
fetch. Both failed before the fix (`expected [] to have a length of 1`).
`pnpm test:ui` 25 files / 148 tests, `tsc --noEmit` and `pnpm lint` clean.

The same mis-merge can explain the "twisted wall" seen in the viewport: the
branch reuses `lastViewport`'s face table while taking meshes from the reply, so
a stale intermediate state can be drawn over a correct body. The saved document
was measured clean (two coaxial 9.6793 mm cylinders, no B-spline surfaces, and a
display mesh with no vertex inside the bore), which is consistent with a display
state rather than geometry.

### Extrude panel: the distance field keeps its sign

Reported: "the extrude panel does not keep the sign. I put -3 to cut and the
operation went OK but re editing the operation from time line it comes up
without the sign."

Cause: the field is bound to `side1.distance`, but the core stores a MAGNITUDE
there and the direction in `depth` - `resolved_side_distance` explicitly falls
back to `std::abs(depth)` for a non-positive side distance. A cut entered as -3
was therefore saved as `depth = -3, side1.distance = 3`, and reopening the
feature showed 3. The feature itself was always correct; only the panel dropped
the sign, which reads as if the direction had been lost.

Fix: `initialSideDistance(distance, depth, extentMode)` in
`app/extrudeCreationState.ts` maps the stored pair back to the signed input, and
`advancedFromInitial` uses it for `side1`. Only one-sided extents are rewritten -
that is the case where the two fields describe the same distance; two-sided and
symmetric extents keep their per-side values. Covered by four cases in
`extrudeCreationState.test.ts`. `pnpm test:ui` 25 files / 146 tests,
`tsc --noEmit` and `pnpm lint` clean.

### Viewport grid: a nearly edge-on view no longer overflows the array

Reported as `uncaught error: Invalid array length` in the Logs panel, repeating
on every rendered frame right after a sketch plane was redefined.

Cause: `getGridViewBounds` projects the four viewport corners onto the grid plane
and takes their span. It rejected a ray only when `|normal · direction| <= 1e-6`,
so a view a thousandth of a degree off edge-on still projected the corners onto
hits ~1e8 mm away. At 0.1 mm spacing that is ~1e9 line pairs, and
`buildDynamicGrid` pushed until `Array.push` refused the length. Redefining a
sketch onto a face that is edge-on to the current camera is precisely how a view
lands there — the sketch was innocent, the grid was not.

Changes:

1. `GRID_MIN_PROJECTION_DOT` (0.05, about 3 degrees from edge-on): below it the
   plane is effectively edge-on and the grid falls back to the local grid around
   the target — the path that already handled exactly-parallel views. Projected
   bounds that come out non-finite fall back the same way.
2. `GRID_MAX_LINES_PER_AXIS` (2000): a hard cap in `buildDynamicGrid`, so a
   degenerate projection can cost one bounded frame instead of crashing the
   render loop. A legitimate grid needs a few hundred lines because the spacing
   tracks the view height, so the cap never clips a real grid. The step is
   guarded against 0 or NaN as well.

Tests: `src/layout/viewport/grid.test.ts` (registered in `test:ui`) — an
almost-edge-on camera must yield bounds under 1000 mm, absurd bounds must still
build at most 20 000 vertices, and a face-on camera must still cover a 200 mm
viewport. Verified red before the fix (1e8 mm span) and green after.
`pnpm test:ui` **25 files / 142 tests**, `tsc --noEmit` and `pnpm lint` clean.

### Sketch plane: coplanar faces are an exact binding, not an ambiguous one

Reported: a sketch showed the blue "Sketch plane re-bound to a near-identical
face" badge, and redefining the sketch plane would not clear it.

Cause: `resolve_face_fingerprint` matches a face by its PLANE, then treated any
tie within 95 % as ambiguous. An exact tie is not ambiguous, and it is common:
`projects/test.polysmith` imports
`ESP32-P4C5-Module_Enclosure_4inch_Back_V1.0.step`, whose 323 faces include
**three separate `PLANE` entities at the identical placement** (one per coplanar
patch of the face the sketch sits on). All three scored 1.0, so every refresh
re-raised `dependency_ambiguous`. Redefining to any of the three re-created the
same tie, which is why the badge survived the user's attempt to fix it.

Changes:

1. The resolver now classifies each candidate as **exact** (normal within
   1e-4 rad and perpendicular offset within 1 µm) or merely **near**. An exact
   match clears the flag and keeps the stored face index when it is still exact,
   so a rebuild no longer rewrites a face id for no reason. The 95 % tie rule now
   applies to the near set only. The offset is measured perpendicular to the
   plane: an in-plane offset is not a different plane, and coplanar pieces may
   carry their own plane origins.
2. `redefine_sketch_plane` clears `dependency_ambiguous` /
   `dependency_ambiguous_warning` along with the broken pair. Leaving them set is
   the same defect class as `update_extrude_profiles` keeping
   `dependency_broken` after a successful re-bind (Sketch-Defect-Log): the alarm
   outlived the fix. The following refresh re-raises them if the new binding is
   still fuzzy.
3. Documented as defense 6 in `wiki/Topological-Naming-Problem.md`, including
   why an exact tie is safe (a sketch depends on the plane, not the face).

Test: `test_coplanar_faces_keep_their_sketch_healthy` in
`tests/face_projection_arc_test.cpp` cuts a band through a plate so its top face
becomes two coplanar pieces, sketches on one and asserts no ambiguity. Verified
red before the fix (it reproduced the exact badge text) and green after.
`pnpm test:core` **94/94**. On the reported project the sketch loads with
`dependency_broken=false`, `dependency_ambiguous=false` and the badge text
cleared, while the downstream cut extrude stays healthy.

### Extrude: boolean operations follow the bodies, not a feature allow-list

Reported: "I cannot choose any operation from the dropdown except New Body. The
Join operation is automatically chosen on selecting a new surface to extrude."
On `projects/test.polysmith` (a `root_part` with a `step_import` body, a sketch
on its face and `extrude mode=join target=feature-11`) the join itself worked, so
the core was fine and the panel was not.

Cause: `canCombineExtrudeWithExistingBody` answered "is there a body to combine
with?" by scanning the feature history for a `box`, a `cylinder` or an `extrude`.
Every other way of owning a solid - STEP import, Convert Mesh, revolve, loft,
sweep, a copied body - therefore left Join/Cut/Intersect unselectable. Meanwhile
picking a face had already resolved the mode to Join, so the panel *showed* Join
while the dropdown silently rejected every choice except New Body. The 2026-11-26
mesh-import work had already added the correct predicate
(`booleanTargetBodies`: the live bodies the target dropdown offers, minus mesh
shells) - the operation gate was simply still asking the old question.

Changes:

1. `extrudeOperationAvailability(booleanTargetCount, profileCount)` in
   `app/extrudeCreationState.ts` is now the only source of truth for which
   operations the panel offers, fed from the same list the target dropdown
   renders. Join also stays available for several touching profiles with no
   target, which is how multi-profile merge already behaved.
2. The dropdown disables an unavailable operation instead of accepting the click
   and doing nothing - the silent no-op is what read as "the dropdown is broken".
3. Deleted the stale plumbing behind it: `canCombineExtrudeWithExistingBody`
   (appState), the `canCombineWithExistingBody` field on `ActiveExtrudeAction`
   and its four producers. Two predicates answering "can this join?" was the
   defect; keeping one is the fix.

Tests: `extrudeOperationAvailability` cases in
`app/extrudeCreationState.test.ts`, including the reporting document (a
`step_import` body with no box/cylinder/extrude in the history must still offer
Join, Cut and Intersect). `pnpm test:ui` 24 files / 139 tests, `tsc --noEmit`
clean, `pnpm lint` clean.

### Vendored libraries: zlib 1.4, libharu 2.4.6

Both are in-tree copies (not submodules), so this was a file replacement rather
than a SHA move. The trees were checked against the upstream tarballs first: the
vendored 1.3.1 / 2.4.4 copies were **byte-identical** to upstream, so no local
patch had to be preserved.

| | before | after |
|---|---|---|
| zlib | 1.3.1 | **1.4** (tarball SHA-256 matches zlib.net) |
| libharu | 2.4.4 | **2.4.6** |

Both sit on a real code path, which is why they were worth doing now: zlib
decompresses the B-rep snapshot container, and libharu parses the osifont TTF the
drawing export embeds. zlib 1.4 is the first release after the 7ASecurity audit
batch (1.3.2) that this tree skipped, so it lands the `inflateGetDictionary` /
`inflateSync` / `inflatePrime` / `deflatePrime` / `inflateBack` out-of-bounds
fixes at once; libharu 2.4.6's headline change is TTF parse hardening
(`hpdf_fontdef_tt.c`: glyph-count and metric-table validation, format-0/4 cmap
null checks, `units_per_em == 0` rejection).

Build integration (`native/cad-core/CMakeLists.txt`):

1. zlib 1.4 renamed `ZLIB_BUILD_EXAMPLES` to `ZLIB_BUILD_TESTING` and split the
   former single build into `ZLIB_BUILD_SHARED` / `ZLIB_BUILD_STATIC`. The shared
   one and `ZLIB_INSTALL` are now switched off explicitly (no install step here).
   The `zlibstatic` CMake target name is unchanged, so nothing else moved; only
   the produced MSVC file name becomes `libzs.lib` (1.3.x produced `zsd.lib`),
   which nothing in the tree names.
2. libharu 2.4.6 reduced `include/hpdf_config.h.cmake` to its four feature
   switches; `LIBHPDF_STDC_HEADERS` and the autoconf `LIBHPDF_HAVE_*_H` /
   `LIBHPDF_PACKAGE_*` entries are gone, so the stale
   `set(LIBHPDF_STDC_HEADERS 1)` was dropped. Its `src/*.c` list is unchanged (59
   files), so the hand-written source list still matches, and
   `cmake/modules/haru.cmake` (removed upstream) was never included by the core.
3. **zlib 1.4 generates `zconf.h` by reading `third_party/zlib/zconf.h`** (first
   245 bytes, then a `#cmakedefine` block, then the remainder) and caches the
   result behind `ZLIB_CONF_WRITTEN`. The 1.3.1 vendoring had no `zconf.h` in the
   tree - git's copy is `zconf.h.included` - and deleting it makes the configure
   fail. Worse, a configure that *fails* on the missing file still writes an
   empty `zconf.h.cmakein` and caches `ZLIB_CONF_WRITTEN=TRUE`, so the retry
   "succeeds" and silently builds against a 76-byte `zconf.h`. Clear that cache
   entry if it is ever suspect: `cmake ... -U ZLIB_CONF_WRITTEN -U
   ZLIB_DEF_WRITTEN -U ZLIB_MAP_WRITTEN`.
4. The tarballs carry CRLF in their docs and bindings; the trees are normalized
   to LF per `.gitattributes` (`* text=auto eol=lf`), which is how the previous
   copies were checked out. Genuinely binary files keep their bytes.

Verified with `pnpm core:build` (clean) and `pnpm test:core` **94/94**, including
`cad_core_drawing_pdf_export_test` (font embedding plus the deflated content
stream it inflates) and `stl_import_test` test 25 (snapshot container round-trip
over all 256 byte values, i.e. `compress2` / `uncompress` on the new zlib).

### Submodules: OCCT 8.0.2, FreeType 2.15.0, planegcs 1.3

| submodule | before | after |
|---|---|---|
| OCCT | `8.0.1.dev-37dd5686` (mirror `fovezea/OCCT8`) | **`V8_0_2`** = `83f9abe9` (official `Open-Cascade-SAS/OCCT`) |
| FreeType | `VER-2-14-3` = `0a0221a1` | **`VER-2-15-0`** = `37515cf5` |
| planegcs | `1.1.6-1-g5fd44688` | **`1.3`** = `1ac3ad9` |

- `.gitmodules` now points at the official OCCT repository. The mirror carried no
  tags at all, so a pinned release was not resolvable from it - and it turned out
  to be a pure copy of upstream (its head was OCCT's own "Bump version to
  8.0.1.dev", authored by `dpasukhi@opencascade.com`), so no local patch was lost
  in the move.
- 8.0.2 lands in areas this branch touches: boolean result handling, BREP read,
  mass properties, meshing and STEP. FreeType rides along as OCCT's text
  dependency and is rebuilt into `third_party/freetype-install` (2.15.0, static).
- planegcs 1.3 changes **nothing we compile**. The core builds the five solver
  units straight out of `third_party/planegcs/planegcs/`, and the 1.1.6..1.3 diff
  there is its WASM `CMakeLists.txt` plus TypeScript bindings - the solver
  sources are byte-identical. The pin is current, the code is the same.
- The OCCT rebuild is incremental and correct rather than skipped: 151 `.cxx` and
  7 headers changed between the two revisions, 1133 objects were rebuilt
  (template `.lxx` and header fan-out), and all 49 toolkit DLLs relinked.

The pins only become permanent once staged: until `git add third_party/occt8
third_party/freetype third_party/planegcs`, a `git submodule update` (and hence
`pnpm deps:sync` or `bootstrap`) resets them to the recorded SHAs.

Verified after the bump: `pnpm core:rebuild` clean and `pnpm test:core`
**94/94** again, including the STEP import/export, boolean, fillet and meshing
suites that exercise the changed kernel.

## 2026-11-26

### STL import and mesh conversion: measured, bounded, cached

Reported as "the conversion to body makes the program very slow". The comparison
that found the cause was SolidCraft's mesh path (`crates/io/src/lib.rs`,
`crates/kernel/src/meshbody.rs`, `crates/kernel/src/mesh_convert.rs`): an
imported STL there is a **mesh body** — positions + indices, no B-rep at all —
and its conversion reconstructs **only closed constant-section prisms**,
refusing everything else in bounded time. PolySmith imported the STL into OCCT
(one planar face per triangle) and then sewed *any* watertight mesh into a
first-class B-rep body.

Measured on the current core (`projects/caster.stl`, 10 480 triangles) and on
the saved `projects/test.polysmith`:

| | before | after |
|---|---|---|
| STL re-read + re-meshed per compile | 1.54 s | 0.38 s (one read, then a stat) |
| `convert_mesh_to_body`, 10 480 triangles | 5.51 s → a 5 988-face body | 0.9 s → a 2 400-face faceted body (see the section below) |
| viewport per geometry change, converted body | 3.44 s, 4 143 KB | the body is now built from the mesh topology, so the per-face cost is gone |
| `test.polysmith` on disk | 36.4 MB | **14.65 MB** (upgraded on load, no reconversion) |
| `test.polysmith` per geometry change | ~18 s extrapolated (31 602 faces enumerated) | **1.40 s**, ~4.5 MB before the mesh-delta cache |
| `test.polysmith` snapshot | 36.95 MB ASCII, 31 602 faces | 14.6 MB container, faces not selectable (warned once) |
| undo stack with that snapshot | 30 steps × 35.2 MB ≈ 1 GB | 30 × 14.6 MB ≈ 440 MB |

Changes:

1. **The conversion is bounded.** `convert_mesh_to_solid` returns a
   `MeshConversionOutcome` (shape + reason + face counts) and never runs
   `ShapeUpgrade_UnifySameDomain` on more than `kMaxUnifyFaceCount` faces, which
   is where the minutes went. What it does instead of refusing is the section
   "A faceted conversion instead of a refusal" below.
2. **The STL is read once.** `build_mesh_import_shape(feature_id, params)`
   caches the shape and validates it against the file's size and write time on
   every call: an unchanged file is read + meshed once per session, while an
   edited or deleted one still takes effect immediately (`dependency_broken`
   unchanged). 1.54 s per edit → the stat alone.
3. **The converted solid is parsed once.** `mesh_to_body` keeps its live handle
   in `import_runtime` (the `step_import` pattern) instead of running
   `BRepTools::Read` on the snapshot every compile. `clear_imported_shapes` +
   `clear_mesh_import_shape_cache` drop both on document create/load.
4. **Snapshots are compressed.** `shape_snapshot.h` stores B-rep snapshots as
   `PSBR1:<bytes>:<base64 deflate>` instead of raw BRepTools ASCII: 35.2 MB →
   10.98 MB deflated → 14.6 MB stored (base64 is required for a JSON string).
   A document saved before the container is upgraded **on load**
   (`shape_snapshot_upgrade`), so `test.polysmith` re-saves at 14.65 MB with no
   reconversion. Pre-container files still load — anything without the magic is
   treated as plain ASCII. Note the base64 encoder went through
   `unsigned char`: `static_cast<unsigned>(char)` sign-extends bytes ≥ 0x80 and
   silently corrupted every snapshot's first quartet while keeping its length —
   test 25 now round-trips all 256 byte values to pin that.
5. **A converted soup stops shipping faces.** `mesh_to_body` bodies above
   `kMaxPickFaceCount` (4000) emit no per-face pick records, exactly like a
   `mesh_import` body: they still render, export, measure and take booleans, and
   clicks resolve to the body. This is what heals an already-saved document
   (test.polysmith's 31 602-face body: ~18 s → 1.4 s per geometry change, with a
   one-time viewport warning naming the body and the limit).
6. **The conversion narrates itself and is awaited.** `convertMeshToBody` uses
   `runBusyOperation` + `sendCoreCommandAwaited` (the `importStep` pattern) with
   a new `busy.convert_mesh` label, and the core logs read / sew / merge timings
   under the `mesh_import` tag, so the 10 s silence watchdog sees progress
   instead of failing the commands queued behind it. A refusal now throws, so the
   context menu no longer reports "mesh converted to body" when nothing was made.
7. **The unify guard refuses instead of skipping.** Above the input cap the merge
   is not attempted (the old code skipped it and kept the faceted solid — exactly
   the body that caused the slowdown).

Tests: `stl_import_test` 23 (a 2 400-face soup is refused in bounded time with
the document unchanged), 24 (unchanged STL → same TShape; re-written → re-read;
deleted → null), 25 (container round-trip + legacy ASCII pass-through).

### The refusal greyed out the whole ribbon — that was the "crash"

Reported the same day: converting a dense STL shows the warning and then "the
app crashes".

**Not a crash, and not the core.** Driving the reported file
(`s20_FE_case_v4.stl`, 36 960 triangles) through the exact sequence — import,
convert, convert again, undo, redo, add a box, delete, save, load — the core
answers every command and stays alive (final exit 0). The app logged no
uncaught error, no unhandled rejection and no render error
(`%APPDATA%\polysmith\ui-errors.log` is empty for that window), and Windows
logged no application fault.

**The cause was the status machine.** `getStatusFromMessage` mapped *any*
`error` event to `status: "error"`, and `AppTopBar` passes
`disabled={status !== "connected"}` to the ribbon. A refused command sends no
follow-up commands, so no later event restored the status: the toolbar went
grey and stayed grey until the core was restarted — which is what read as a
crash, and restarting is what actually lost the document. Every failing command
had this latent bug; the refusal was simply the first one with nothing after it.

Fixes:

- an `error` event no longer moves the connection status (`return prevStatus`).
  A command that failed is not a broken connection: the core answered and goes
  on serving. Genuine connection failures still set `"error"`
  (`onCadCoreError`, `reportCoreError`). The failure is still surfaced — the
  error event is toasted and logged.
- regression test `apps/desktop-ui/src/state/coreStatus.test.ts` (refusal keeps
  `connected`; an unknown event keeps the previous status; a `log` re-asserts
  `connected`).

**Is refusing that file right?** Measured with the input cap lifted: 36 960
triangles sew in 9.6 s and merge to **31 602 faces** in 2.6 s — it is a faceted
surface, not a prismatic part, and it is the same 31 602-face body that made the
old `test.polysmith` slow.

That measurement was right; the conclusion drawn from it was not. Refusing cost
the user the only thing they wanted, a body, and "Fusion does it easily and it is
still fast" is the correct standard. What shipped is the section below.

### A faceted conversion instead of a refusal

Fusion's *faceted* mesh conversion does not sew or fit anything: it copies the
mesh's own topology into the B-rep. That is now the first tier of
`convert_mesh_to_solid` (`build_faceted_solid`):

- read the STL with `RWStl` (welded nodes + triangles) and weld the nodes on a
  quantized key;
- one `TopoDS_Edge` per undirected mesh edge, shared by both its triangles;
- one planar face per triangle, on a wire of those shared edges, with pcurves
  built per (edge, face) by `BRepLib::BuildPCurveForEdgeOnPlane` — a hand-built
  face has 3D edges but no 2D representation, which is
  `BRepCheck_NoCurveOnSurface` and which booleans trip over;
- one shell per **connected component** (union-find over the shared edges) and
  one solid per shell, so a multi-part STL gives a compound of solids;
- above `kMaxUnifyFaceCount` (10 000) the coplanar merge is skipped and the body
  stays faceted, which is a usable body.

Measured on the reported file (`s20_FE_case_v4.stl`, 36 960 triangles):

| | |
|---|---|
| faceted build | **4.4 s** (nodes 2 ms, 55 440 edges 52 ms, 36 960 faces with pcurves 861 ms, 1 solid 261 ms, then pre-meshing it) |
| `convert_mesh_to_body` end to end | **7.5 s** (the remainder is the creation snapshot and the undo copy) |
| result | **one valid solid, 31 602 faces after the merge** (largest face 5 218 mm2): booleans, measure, sections, export, CAM and **sketch on a face** |
| viewport after the conversion | 4.9 s once, 0.14 s cached; 800 faces selectable |
| per later edit | ~3.3 s, tessellating a 31 602-face body |

Smaller meshes are unchanged: a box STL still becomes a 6-face body, the L-shape
fixture 8, and a 4 800-triangle / 400-part STL becomes **400 valid solids in
0.42 s**.

Three defects the work surfaced, all pinned by test 23:

- `ShapeFix_Solid`'s general repair took **7.2 s** on 4 800 faces and fixed
  nothing; the real defect was the missing pcurves, which cost 109 ms to build.
- One shell spanning disconnected islands is `BRepCheck_NotConnected`, not a
  solid, so shells are built per component.
- A `BRepCheck_Result::Status()` list can be non-empty and still hold only
  `BRepCheck_NoError`; the first non-zero entry is the complaint.

The sew-and-merge path stays as the fallback for a mesh whose topology cannot
close (an open or non-manifold STL). The face-count refusal is gone.

### Sketching on the converted body (the reason to convert at all)

A body you cannot sketch on is not usable, and Fusion lets you. Two things stood
in the way, both now fixed:

1. **Faces have to be faces.** The coplanar merge is what turns a flat region
   into ONE face, so it is not tidiness - it is what makes the body sketchable.
   It now runs up to kMaxUnifyFaceCount = 50000 (2.6 s on the reported part,
   36 960 -> 31 602 faces). Its largest face is **5 218 mm2**, so the part does
   have real flat regions.
2. **Faces have to be pickable.** Above kMaxPickFaceCount (4 000) the viewport
   used to emit NO face records, which is why nothing could be selected. It now
   emits the **largest kSelectedPickFaceCount (800)** by area: a facet is not a
   sketch target, a flat region is. Ranking is by area from each face's own
   triangulation (~2 us per face, no surface adaptors), so it costs ~0.2 s per
   geometry change, not the 18 s full enumeration did.

Verified end to end on the reported STL: pick eature-3:face:15 (the largest
face, 5 218 mm2), start_sketch_on_face, draw a rectangle, finish - the sketch
lands on the converted body. Pinned by stl_import_test 26 (an 800-part body
emits 800 selectable faces and a rectangle lands on one).

### A boolean into the mesh body left a third body ("plugged on both")

Reported: after sketching on the converted body and extruding a plug, BOTH the
mesh and the converted body looked plugged, and hiding either one still showed
the plug. The saved document said why: `feature-5` (Mesh Import, 36 960
triangles) and `feature-6` (Convert Mesh) were both unchanged, and `feature-8`,
a 12-triangle solid, was a THIRD body. The extrude carried `mode: join` with
`target_body_id: feature-5` — the mesh body the Extrude panel offered — and the
compiler took its "boolean failed: degrade to an independent body" branch, so the
plug became its own body instead of joining into anything.

Fixes:

- **Core** (`extrude_profiles`): a boolean extrude whose explicit target is a
  `mesh_import` body is refused before anything is created, naming the body and
  saying what to do (Convert Mesh first, or New Body). A surface cannot take a
  boolean, and a silent third body is worse than an error.
- **UI** (`booleanTargetBodies` in `extrudeCreationState.ts`): mesh bodies are no
  longer listed as Extrude targets, in the pending preview and the active one
  alike. An entry that cannot work must not be offered.

Verified end to end on the reported STL: join into the mesh body → refused with
"Mesh body 'Mesh Import' is a surface, not a solid ..."; join into the converted
body → accepted, **two** bodies, the converted body growing 35 598 → 35 632
triangles. Tests: `stl_import_test` 27 plus two cases in
`extrudeCreationState.test.ts`.

## 2026-11-19

### View cube: it turns about the vertical axis now, and says which axis it means

Reported as three things at once: "I grab a corner of the cube and drag it to
right and the body starts rotating to the left", "the rotation is by a pivot and
the object jumps out of view", and "I think is more intuitive the way SolidWorks
named the orientations in Z, X and Y".

The reference was read properly this time — SolidCraft's own documentation, not
just its code:

- `docs/control-protocol.md`: Preferences -> Navigation offers **Signed axes**
  and **Cube**; "**face names follow the up-axis preference; the small X/Y/Z
  triad shows world axes**"; dragging either navigator orbits **around the view
  centre**; the Home button returns to isometric, the lower-right circle **fits
  the model**; the cube has **six face and eight corner targets, no edge
  targets**; inward arrows orbit 90 degrees, curved arrows roll 90 degrees.
- `docs/book/src/guide/ui-tour.md` and `reference/glossary.md`: angles turn about
  the **up axis** — yaw 0 is Front, 90 Left, -90 Right; pitch 90 is Top, -90
  Bottom; a positive roll turns the picture clockwise.
- `crates/render/src/camera.rs`: `orbit()` is `yaw += dx`, `pitch += dy`, pitch
  clamped to `+/-(90 - 1e-4)` degrees, and `navigation_cube.rs` routes its drag
  through the *same* call as the background (`orbit_drag`), so the two cannot
  disagree.

Fixes:

- **Drag direction.** `applyCubeDragOrbit` used three's `THREE.Spherical`, which
  measures theta about **+Y** — in a Z-up world that turned the model about a
  **horizontal** axis. Dragging right tipped the board sideways; dragging down
  slid the camera north instead of lifting it. It now maps the offset into a
  frame where `camera.up` is +Y (the quaternion pair OrbitControls itself uses),
  applies the delta there and maps back, so the cube drag matches dragging the
  background by construction. The pole clamp is now the docs' rule (never cross
  the up axis, `POLE_EPSILON = 0.01 rad`) instead of an arbitrary 0.05.
- **A drag left the viewport dead.** `controls.enabled = false` on pointer-down
  was only ever restored when an *animation* finished or a *click* hit nothing.
  A plain drag on the cube therefore disabled orbiting for the rest of the
  session. The drag branch now hands the controls back.
- **Pivot on a stale target.** `controls.target` was only derived on the first
  geometry, so importing into a document that already had a model left the pivot
  where the old model was and orbiting swung the new one out of the frustum.
  `targetLeftTheModel()` re-frames when the camera is looking at empty space
  (more than a quarter of the model's size away from its centre) — it cannot
  fire on panning, because the target travels with the view.
- **Naming (option A).** Each face now prints the world axis it looks along under
  its view name: `TOP · Z+`, `FRONT · Y-`, `RIGHT · X+`, with a new
  `--cad-viewcube-axis-label` token in all seven themes. That is the cheap half of
  SolidCraft's face-names-plus-triad convention; a clickable X/Y/Z triad is the
  remainder.
- **Snaps land in standard views (second round).** The up vector used to be
  quantized in 45° steps so the roll jumped as little as possible during the
  animation. The side effect was that a corner snap stored a DIAGONAL camera up,
  and every later face click inherited it: clicking TOP produced a top view rolled
  45°, with the model diagonal — "I get stuck in between axes at 45 degrees when
  looking straight from top, and I have no means to rotate to vertical". The
  documented rule is one quarter turn ("Top and bottom keep the nearest
  quarter-turn heading", `docs/control-protocol.md`), so the quantization is now
  90°: every snap is axis-aligned, and the heading is still preserved.

Tests: `viewCube.utils.test.ts` (10 cases: the eye keeps the model's height on a
horizontal drag, the model follows the pointer, a downward drag lifts the eye,
200 drags never reach the pole, a Y-up camera orbits about its own up, the six
axis labels, and four snap-orientation cases including "never returns a diagonal
up" over 72 rolled cameras), `targetLeftTheModel` (3 cases) in
`viewportMath.test.ts`. `pnpm test:ui` 94/94, `tsc` clean, `pnpm lint` 0/0.

Still open from the same documentation: Home and Fit (ours has neither), Shift
during a drag to snap to standard/diagonal views, the view-angle readout, and
matching SolidCraft's "no edge targets" (our cube's edge strips are clickable).

### The cube is a chamfered solid now (FreeCAD 1.1's shape)

Our cube was 6 flat panels with 12 box edges and 8 spheres on the corners; it
read as a box with knobs. FreeCAD 1.1's navigator (Jolbas's `NaviCube`, merged as
[PR #9356](https://github.com/FreeCAD/FreeCAD/pull/9356)) instead **chamfers the
cube** — `NaviCubeImplementation::chamfer`, 0.12 of the size by default — which
turns every corner into a **triangle between three faces** and every edge into a
narrow strip. That single change is most of why theirs looks modern.

- `chamferedCubeFacets()` (pure, exported, 26 facets) builds the cantellated
  cube: 6 face quads inset by the chamfer, 12 edge strips, 8 corner triangles,
  with each facet carrying the 1–3 faces it lies between and, for faces, the UV
  basis its label is drawn in. `buildViewCubeGroup` turns those into meshes with
  the existing `userData` contract, so hover/picking/raycast needed no change.
- FreeCAD's idle/active behaviour too: the widget sits at **0.5 opacity** until
  the pointer is over it, then comes to full strength and the picked facet takes
  the highlight colour. Both live in `applyCubeHover`/`clearCubeHover`.
- Face labels keep the axis line (`TOP · Z+`), which is our addition on top of
  the face name.

Tests: 5 new cases in `viewCube.utils.test.ts` — the 26-facet decomposition, the
inset arithmetic (0.5 − 0.12 = 0.38), each edge strip spanning two adjacent faces
with one coordinate on the outer plane, each corner triangle touching the outer
plane on three different axes, and the chamfer clamp. `pnpm test:ui` 99/99.

Still to take from FreeCAD: the buttons around the widget (four orbit arrows,
roll left/right, backside flip, Home, view menu), the 60° corner quantization
(ours is 90° everywhere), double-click to re-centre, and their light palette
(base `#E2E8EF`, highlight `#AAE2FF`) if we want the widget to stop being
dark-on-dark.

### Cube: Home and Fit buttons, 60° corners, double-click to frame

The rest of FreeCAD's navigator that we were missing, minus the menu:

- **Home** (top-left) frames the model from the CAD isometric, **Fit**
  (bottom-right) frames it from wherever you are looking — the first thing we
  have ever had for "I lost the model". Both are camera-space sprites positioned
  by `updateSketchRotationArrows`, so they stay in the widget's corners whatever
  the view does; they are hidden until that runs, because the GRBL preview reuses
  the same group for orientation only.
- `fitCameraToBounds()` (new, `viewport/viewportMath.ts`) is Fit's maths: same
  zoom arithmetic as `frameCamera`, direction and up untouched, pivot moved to
  the model's centre. Covered by two tests (direction preserved, zoom and
  distance follow the rule).
- **Double-click a facet** within 400 ms frames the model in that direction
  instead of re-orienting — FreeCAD's "double-click also recentres".
- **60° corner quantization**: corners are three-face directions and their
  chamfer facet is a triangle, so the roll quantizes sixfold; faces and edges
  stay fourfold (90°). A 90° step on a corner would leave the view rotated by
  30°. Test asserts the residual against the 60° grid is under 1e-3° over 52
  rolled cameras.

`pnpm test:ui` 102/102, `tsc --noEmit` clean, `pnpm lint` 0/0.

### Viewport: the per-face pick triangles are no longer shipped (G0, first half)

Every face used to carry its own world-space triangulation (`triangle_positions`
+ `triangle_indices`) purely so the UI could raycast it — a second copy of
geometry the body mesh already had. The body mesh now carries **`face_ids`**, one
face ordinal per triangle (base64 uint32), and `createViewportScene` carves each
face's pick proxy out of the mesh the renderer already uploaded. Nothing in the
interaction code changed: the proxies are still per-face BufferGeometries, they
are just built locally.

- Core: `ViewportMeshPrimitive::face_ids`, derived in the viewport working set
  from the tessellator's existing `BodyMesh::vertex_faces` (no re-tessellation);
  `ViewportSolidFace::triangle_positions/triangle_indices` deleted, along with
  the whole pick-budget/decimation path in `enumerate_body_faces` that existed
  only to keep the duplicated payload small.
- UI: `MeshScenePrimitive.faceIds`, `attachFacePickGeometry()` groups a body's
  triangles by ordinal and compacts each face's vertices so its geometry stays
  small; the schema and IPC type accept the old fields but ignore them.
- Measured on `projects/laser board/LS ESP32 PRO V2.1_002.step` (292 bodies,
  14,897 faces, 246,143 triangles): `get_viewport_state` **31.75 MB / 784 ms →
  27.50 MB / 684 ms**; `solid_faces` 15.04 → 9.54 MB; the map costs 1.25 MB.

Tests: `viewport_seam_enumeration_test` now asserts every body mesh's pick map
covers its triangles (and that no face ships a proxy); the new
`viewportSceneFacePick.test.ts` pins the derivation (per-face triangles, local
indices, a face with no triangle keeps an empty proxy). `pnpm test:ui` 110/110,
`pnpm test:core` 94/95 (the only failure is the orphan
`cad_core_scratch_load_profiles_test.exe`, exit 3221226505, which has no source
and is not in CMake — pre-existing), `pnpm lint` 0/0.

### Viewport: the face table is packed (G0, second half)

`solid_faces` cost 9.54 MB for 14,897 faces because every face carried six
strings (`face_id`, `owner_id`, `owner_kind`, `label`, `sketchability`,
`surface_kind`), four nested objects (`center`, `normal`, `plane_frame`, `size`)
whose KEY NAMES repeated 14,897 times, and an optional cylinder witness.

It is now one packed table: five interned string tables (owners, owner kinds,
sketchabilities, surface kinds, colours), the per-face enums as uint32 indices,
the geometry as flat float32 blobs (centre 3, normal 3, frame 12, size 3,
cylinder witness 7 for the few faces that have one), and a flags word for
selection and the witness. `face_id` and `label` are not sent at all — both are
derived from the owner and the ordinal, which is exactly what the core built.

- Core: `to_payload(const std::vector<ViewportSolidFace>&)` replaces the
  per-face object; strings are interned with a linear scan over five tiny tables.
- UI: `decodeSolidFaces()` lives with the other binary decoders and is applied by
  the **schema transform**, so `ViewportState.solid_faces` is still a decoded
  array at every consumer — no call site changed.
- Measured on `projects/laser board/LS ESP32 PRO V2.1_002.step`:
  `get_viewport_state` **27.50 MB / 684 ms -> 20.13 MB / 284 ms**. Against the
  start of G0 that is **31.75 MB / 784 ms -> 20.13 MB / 284 ms** for the whole
  snapshot, pick map included.

Tests: `solidFacesDecode.test.ts` (6 cases: id/label rebuilt from owner+ordinal,
frame unpacked as vectors, interned colour vs null, selection + cylinder witness
from the flags, sketchability/surface kind via the enum tables, empty table).
`pnpm test:ui` 116/116, `pnpm test:core` 94/95 (orphan only), `tsc` clean,
`pnpm lint` 0/0.

### Viewport: face picking restored, camera no longer re-frames on a click

Two regressions the first runtime test caught, both from the dedupe work:

- **The pick map never reached the UI.** `meshes[].face_ids` was sent by the core
  but not declared in `viewportStateSchema`, and zod strips undeclared fields.
  `faceIds` was therefore always empty, every face fell back to the legacy proxy
  (a flat rectangle in the face's plane frame), and clicks resolved to whichever
  rectangle the ray crossed — often a side of the board, which is why "make
  sketch" on the top produced a sketch on the side. `face_ids` is now declared
  (defaulted for old cores) and `viewportStateSchema.test.ts` pins it; that test
  guards the class of bug, a field the core sends and the parse boundary drops.
- **The camera re-framed on every selection.** `updateInitialCameraFrame` gated
  on `geometryKey`, which includes selection and highlight, so every face click
  re-ran the "did the pivot leave the model?" check and snapped the view to the
  isometric. It now gates on the model bounds: first geometry, and when the model
  itself moves — never on a selection change.

Verified at the same time on the real board (14,897 faces): the packed table is
self-consistent — `normal` equals the frame's normal exactly, every centre
finite, no duplicate `owner:ordinal` pairs — so the encoding was never the cause.

`pnpm test:ui` 118/118, `tsc --noEmit` clean, `pnpm lint` 0/0.

### Viewport: the mesh delta (G2, first half) — 20.16 MB → 3.95 MB per refetch

The snapshot re-sent every body's triangles on every refetch: ~16 MB of the
20 MB payload on the 28 MB board, spent again for a selection click or a sketch
edit, neither of which changes a triangle.

- **Core** fingerprints each body's geometry (sizes plus every 64th coordinate,
  which catches both a retessellation and a moved body) and reports the
  fingerprint map (`mesh_revisions`) plus the ids that disappeared
  (`removed_meshes`). The request may carry `known_meshes` — the fingerprints the
  client already holds — and bodies whose fingerprint matches are not sent.
  `body_states` carries the tiny per-body state (selection, colour) separately, so
  a click updates the highlight without re-sending geometry.
- **UI** keeps `lib/viewportMeshCache.ts`: every `get_viewport_state` sends what
  it holds, the reply is merged into the cache, and the whole snapshot is what
  React sees, so no other consumer knows about deltas.
- Measured: full snapshot 20.16 MB → **delta 3.95 MB with `meshes: 0`** (292
  revisions known, 292 body states, `removed_meshes` correct).

Tests: `viewportMeshCache.test.ts` (3 cases: a payload without revisions is a full
snapshot, a delta merges and lands the per-body state on cached geometry, removed
ids drop). `pnpm test:ui` 121/121, `pnpm test:core` 94/95 (orphan only).

### The busy overlay never appeared, and now shows progress

A 13 s import ran with no veil at all. Two causes:

- **`sendCoreCommand` does not await the core.** The Tauri command writes the
  line to the core's stdin and returns, so `runBusyOperation` around an import
  finished in milliseconds: the operation was set and cleared before the veil's
  350 ms show delay, while the real import ran afterwards. Import STEP, import
  IGES and load document now await their correlated replies
  (`sendCoreCommandAwaited`) - the document state first, then the viewport state,
  so the busy window covers the import AND the 5.2 s first viewport build.
- **The overlay's timers were keyed on the `busy` object**, which the store
  replaces on every core log line, so each line cancelled and re-armed the
  show-timer and the elapsed ticker. They are keyed to the operation's
  `startedAt` now.

With the window finally on screen, the overlay shows a real progress bar:

- a **determinate** bar with `273 / 1092` while the core writes bodies
  (`parseOperationProgress` reads the core's own "Writing part N/M" line);
- a sliding bar during the phases that are one opaque OCCT call (parse,
  transfer, viewport build), with the stage line saying which.

The core also logs the phase boundaries now ("Parsing STEP entities ...",
"Transferring geometry, colours and names ...") so the stage line moves during
the two long OCCT calls. `pnpm test:ui` 130/130 (4 cases for the parser: the
counter, spacing/case, opaque stages return null, divide-by-zero and a runaway
counter clamp).

### Viewport: the mesh payload narrowed (39.19 MB -> 28.39 MB on the carrier)

Measured on projects/ESP32-P4C5-Module_Carrier_V1.5.step (1,092 bodies, 24,373
faces, 2,047,956 triangles), the full snapshot was 39.19 MB and almost all of it
was index width: 2,047,956 triangles x 3 x uint32 = 24.6 MB, plus 12 MB of
float32 normals and 11 MB of uint32 pick map.

- **uint16 indices** whenever every index of a body fits: no body on the carrier
  exceeds 65,535 vertices (they average ~1,000), so the 24.6 MB becomes 12.3 MB
  with no change to the geometry. indices16 + index_bits say which form
  arrived; exactly one of indices/indices16 is filled.
- **int8 normals** (
ormals8, 
ormals_quantised): unit vectors only need
  direction for lighting, and the UI hands them to a normalised BufferAttribute.
  12 MB -> 3 MB.
- **uint16 pick map** (ace_ids16): the same narrowing for the per-triangle
  face ordinal, another 5.4 MB.

Result: full snapshot **39.19 MB / 541 ms -> 28.39 MB / 458 ms**; the mesh part
alone 39.19 -> 22.51 MB. Nothing visual changes: the indices are exact and 8-bit
normals are the standard GPU encoding.

Clicking is unchanged (100 KB / 196 ms), and the import is still 18.4 s - that is
OCCT reading a 1,092-solid STEP and tessellating it serially, which is a separate
job (parallel meshing, streamed progress).

### Viewport: the scene delta (G1/G2 complete) — 20.16 MB → 0.03 MB for a click

iewport.revision is the shape/overlay version: it does not change when the
selection moves (measured: 190 before and after select_feature), which makes it
exactly the right cache key for "the client already has this scene".

- The request may carry known_revision. When it matches, the core omits the
  face table and every overlay array (bodies, edges, vertices, sketches,
  references, dof/snap/toolpaths/drawings) and sends scene_unchanged: true plus
  selected_faces — the only thing that actually changed.
- 
eenter_sketch DOES bump the revision (5 → 6), so entering a sketch still
  delivers the overlay; the cache never shows a stale one.
- The UI caches the last full viewport in lib/viewportMeshCache.ts, reuses its
  arrays when scene_unchanged, and flips is_selected from selected_faces.
- Measured on the 28 MB board: full snapshot 20.16 MB / 284 ms → **0.03 MB /
  85 ms** for a refetch at the same revision, aces 0, edges 0.

Combined with the mesh delta, a refetch that changes nothing transfers ~30 KB
instead of 20 MB.

Tests: iewportMeshCache.test.ts (4 cases, the new one covering the
scene_unchanged merge and the selection flip). pnpm test:ui 122/122,
pnpm test:core 94/95 (orphan only), 	sc 0, lint 0/0.

Still open: the same treatment for the face table and the overlay (sketch
entities), which is the remaining ~4 MB of a no-geometry-change refetch.

Remaining in G0: the UI still builds one BufferGeometry per face (14,897
objects). That is local memory and object count, not payload — the next change is
one pick mesh per body plus a highlight proxy for the selected/hovered face only.

### Cube: the rest of FreeCAD's navigator (arrows, backside, menu, light palette)

Closing the parity list:

- **Four orbit arrows** around the cube (north/south/east/west). Camera-centric,
  like FreeCAD's `ArrowNorth/South/East/West`: the glyph points the way the eye
  will move, a click orbits a whole quarter turn about the eye's vertical or
  horizontal axis, the pivot and the eye distance are kept, and the elevation is
  clamped just short of the pole so `lookAt` never rolls the picture.
  `orbitCameraQuarterTurns()` is exported and covered by five tests (east/west
  around the vertical, north/south lift and drop, backside flip, pole clamp,
  pivot untouched).
- **Roll arrows** are always visible now (they used to appear only when the
  camera faced a cardinal direction), so a rolled view can always be straightened
  with one click.
- **Backside** button (bottom-left): two quarter turns about the vertical, i.e.
  look at the model from the opposite side.
- **View menu** (☰, top-right): a small popover under the widget with
  Isometric, Fit to model and the six standard views; the entries animate through
  the same snap path as clicking a face, and it closes on selection or on a click
  outside. Labels live under `viewCube.*` in `en.json`.
- **The widget is light now**, as FreeCAD's is: pale grey-blue faces with dark
  labels and a saturated blue highlight, replacing near-black faces with pale
  text. All seven themes carry the new `--cad-viewcube-*` values; Catppuccin
  keeps its own hues, only lightened for a pale widget. Verified by rasterising
  the real facets with the theme's actual token values.

`pnpm test:ui` 107/107, `tsc --noEmit` clean, `pnpm lint` 0/0.

### STEP assembly tree: the Browser now shows the file's product structure

The import node from the entry below still held a flat list of 1,092 bodies,
while the file itself is a hierarchy: `Board:1`, `P2:1 > 1001-4:1`, `U1:1 >
LLP-6_L2.0-W1.8-P0.50-BL-EP:1 > …`, `U4 (1):1 > ESP32P4…V1.2 v1:1 > U1 (1):1 >
QFN-104_10x10mm_ESP32P4:1`. SolidCraft shows that tree; a body list cannot,
because a board places the same part many times and only the occurrence name
(`U1:1`) says which placement is which.

- **Document structure** (`core/document/component.h`, new):
  `ComponentNode { id, name, parent_id, body_ids }` in
  `DocumentState::components`. It is *import provenance* — names and membership,
  no transforms or mates — so a future real assembly model (instances posed with
  the vendored OndselSolver) is not constrained by it.
- **Reader** (`geometry/step_import_helpers.cpp`): `assembly_from_xcaf` walks
  `GetComponents` / `GetReferredShape` from each free shape that `IsAssembly`,
  names nodes from the occurrence label, and collects solids only at leaves (an
  assembly's shape already contains its children's solids). Unusable branches are
  pruned, so a structure we cannot read degrades to the flat list rather than
  losing bodies. Solids are matched by **unlocated** shape: located identity
  matches nothing, because the compound and the component labels attach the same
  part's placement differently.
- **Import** (`geometry/import_commands.cpp`): the nodes become document
  components with a `component-N` id namespace, `parent_id` resolved, and
  `body_ids` mapped from the solids' bodies; `delete_feature` prunes dead body
  ids and collapses components left empty.
- **UI**: `componentHierarchy()` nests the flat list per import; component rows
  fold on click, their eye hides the whole subtree in one update, and bodies no
  component places stay directly under the import. Palette: no new concept — it
  is a group of existing bodies.

Measured on the carrier: **536 occurrences kept** (38 top level) placing **1,091
of 1,092 solids** (the leftover is the loose-face `Surfaces` body), `components`
adds **66.9 KB** to the document payload (1,299 → 1,366 KB, +5 %), the viewport
payload is unchanged, and import time is unchanged within noise (13.2 s).

Tests: `cad_core_step_assembly_tree_test` (new, 4 cases: reader structure incl.
nesting and per-occurrence ownership, document component nodes, save/load
round-trip, delete removes the tree) plus 4 unit tests for `componentHierarchy` /
`componentBodyIds` in `documentHierarchyGroups.test.ts`.

### Timeline: one history entry, the file's component icons inside it

The import was one timeline entry and nothing else, so the strip offered no way
to reach the parts it brought. An operation has to stay atomic for HISTORY (the
core's cursor counts features — rolling back "half an import" is not a thing),
but the strip is a place the user works in, so the components now live **inside
that one entry**: import block → fold chevron → one icon per top-level
occurrence → nested occurrences open in place → bodies as leaves. Bracketed runs
show depth; the section's chevron folds it back to the single entry.

- `componentAncestors()` (new, tested) gives the occurrence chain that holds a
  body, so "Find in Timeline" opens exactly the nodes it needs and scrolls the
  body's icon into view — the strip's scroll target is now a `data-feature-id`
  lookup instead of a single ref, because the row may not be rendered yet.
- A part that is more than one body gets a chevron too, or only its first body
  would be reachable.
- Glyphs are shared with the Browser (`ComponentIcon`, `ImportFileIcon` in
  `ToolBarIcons.tsx`) so a component, an import and a body look different and
  look the same in both places.

Tests: `documentHierarchyGroups.test.ts` 10 cases (nesting, import scoping,
ancestor chain); `tsc` clean, `pnpm lint` 0/0.

### Themed bodies: imported paint was being multiplied by the theme grey

An imported STEP board rendered dark, blue-tinted and flat — "the module lost its
colours and contrast". Imported bodies carry their paint in **per-vertex
colours**, and a material colour multiplies those; `buildPrimitiveObject` set
white for exactly that reason, then `applyPrimitiveVisualState` overwrote it with
the theme's body grey on every hover/selection sync. In the dark themes that grey
is `#45475a`, i.e. linear 0.06 — a ~16× multiply on every imported surface.

- `PrimitiveVisual` now carries `usesVertexColors`; the visual-state pass leaves
  such a body white (highlight stays on the edges and the per-face fill) and only
  applies a tint when the user explicitly assigned a body colour.
- Measured against our own offline reference render of the same viewport dump:
  shield 0.037 → 0.44 linear, connector shells 0.036 → 0.40, the gold contacts
  gold again instead of brown.
- Four regression cases in `visualState.test.ts` (white when idle/hovered/
  selected, still tinted for modelled bodies, explicit colour honoured).

### The tree chevrons rendered as garbage: a re-encoded source file

The Browser's fold arrows came out as three garbage characters — the CP1252
reading of the chevron's UTF-8 bytes (`U+00E2 U+2013 U+00BE`). That was not a UI
bug: the panel file itself had been rewritten through `Get-Content -Raw` +
`Set-Content -Encoding utf8`, which decodes UTF-8 as CP1252 and re-encodes it, so
**every** non-ASCII character in it became mojibake — the `▾`/`▸` chevrons and
the em dashes in the comments. The fix is to rewrite the bytes
(CP1252-encode → UTF-8-decode), never to retype the characters, and the same
cleanup was applied to three other files that had been through the same mill.

`pnpm lint:architecture` now fails any source file that contains a re-encoded
sequence ("source files are UTF-8, not re-encoded text", escape-built signatures
so the check does not match itself), scanning `apps/desktop-ui/src`,
`native/cad-core/src`, `wiki` and `scripts`. Proven by planting a mangled em dash
in a scratch file: FAIL with file and line, PASS once removed.

The chevrons themselves also got two fixes from the same screenshot: a component
row draws a chevron only when it has child occurrences (a leaf part used to show
one that folded nothing — clicking it now selects the part's first body), and
they are `text-[10px] leading-none` so the glyph cannot wrap inside its 20 px
button.

### Browser: an imported file is one node, with its bodies under it

A STEP assembly arrived as 1,092 bodies and the Browser listed every one of them
under **Bodies** — there was no entry for the import itself, so there was nothing
to select, hide or delete as a whole. (Fusion and SolidCraft both show the import
as a node whose children are its bodies.)

The importer already stamps one `operation_id` across all bodies of one import
(that is what folds the timeline into a single row and makes `delete_feature`
remove the assembly as one undo step); the tree simply did not use it. Now:

- the **Imports** category lists one node per import, labelled with the file name
  (read from the feature summary: the payload does not carry the path, and the
  first body is named after the STEP translator), with "N bodies" beside it;
- the node is **expanded by default** — the grouping is a title you can fold the
  bodies under, not a place bodies disappear into; the chevron collapses it and
  the state is per import. Each body is selectable with its own eye and context
  menu;
- its eye toggles the whole assembly in **one** state update
  (`onSetFeaturesVisibility`), rather than 1,092 toggles;
- imported bodies are **no longer listed under Bodies**, which now holds only
  modelled bodies (and mesh imports, which are a single body).

Grouping rules live in `layout/documentHierarchyGroups.ts` with five unit tests
(1,092 bodies → one node labelled with the file, two imports stay apart, a
standalone import gets its own node, import bodies excluded from Bodies, label
fallback when the summary names no file).

### React hook order is now a build gate (`pnpm lint:hooks`)

A `useRef`/`useEffect` pair added below a component's `if (!document) return
null;` guard rendered a different number of hooks between renders. React threw
"Rendered more hooks than during the previous render" and unmounted the entire
UI — while `tsc --noEmit` and all 67 UI unit tests stayed green. Nothing in the
toolchain looked at hook order.

ESLint now runs over `apps/desktop-ui/src` with
`react-hooks/rules-of-hooks` as an **error** (and `exhaustive-deps` as a
warning — the codebase carries deliberate partial dependency lists, so it is a
hint, not a gate). `scripts/lint-hooks.mjs` lints the tree **and self-checks**
that a known-bad snippet (hook after an early return) is still reported, because
a gate whose rule silently stops applying is worse than none. `pnpm lint` runs
the architecture greps plus this; it is part of the pre-commit checklist in
AGENTS.md.

Verified end to end: reintroducing the exact regression in `FeatureTimeline.tsx`
made `pnpm lint:hooks` exit 1 with two `rules-of-hooks` errors at the offending
lines, and reverting it went green again.

### Every exhaustive-deps warning triaged: 50 → 0

Turning `exhaustive-deps` on surfaced 50 warnings. They were audited one by one
against the code, not silenced wholesale:

- **Two real defects fixed.** (1) The Insert View ghost preview captured
  `activeDrawing` in a closure that the effect rebuilt only on tool-state
  changes, so switching drawing or sheet mid-preview posted to the previous
  sheet; the effect now keys on the drawing and sheet ids. (2) `buildCamOperations`
  took the whole document and read one field — it now takes the operations list,
  so its `useMemo` depends on exactly what it reads.
- **Structural / performance fixes.** `finishCamProfileRepick` moved behind a ref
  so its effect keys on the CAM operation instead of a per-render closure;
  `DocumentHierarchyPanel`'s seven `useMemo`s rebuilt on every render because
  `features` was an inline expression (now one `useMemo`); the drawing-sheet
  camera fit and the plane-redefinition pick key on plain values.
- **The rest are deliberate omissions**, and each now carries a one-line
  `// eslint-disable-next-line react-hooks/exhaustive-deps -- <reason>`: stable
  store setters, refs (whose identity never changes), per-render closures that
  would re-send a request or repaint the scene on every render, effects keyed on
  a `dimensionId` rather than the object (depending on the object steals the caret
  while typing), and two intentional invalidation signals.
- **Five pre-existing `eslint-disable` comments** no longer silenced anything and
  were removed, so the curated set is honest.

`pnpm lint:hooks` now reports **401 files, 0 errors, 0 warnings** with zero unused
disable directives, so the *next* warning is a real signal instead of one of
fifty.

## 2026-10-19

### DXF import: a dense sketch export no longer aborts the whole import

Reported: importing a Fusion 360 sketch export (`Sketch3.dxf`) failed with
"Sketch lines must have non-zero length" and produced no sketch at all.

Root cause, found by measuring the file rather than guessing: the export's
**191 splines** tessellate into 12,537 segments whose **shortest step is
0.0048 mm**.  The reader's own guard only rejects segments at or below
0.001 mm, so they all passed — and then `add_sketch_line`, which runs
`validate_line` **after** snapping endpoints to existing vertices, collapsed
each sub-0.01 mm segment onto a single vertex (`kCoincidentTolerance` is
0.01 mm), re-validated it, and **threw**.  One degenerate step in a tessellation
took the whole import down, and the sketch model cannot represent geometry finer
than its own tolerance, so no input-side patch alone is enough.

Three changes, in order of importance:

- **The reader emits curves at the model's resolution.**  `kSampleSpacing`
  (0.011 mm, just above the coincidence tolerance) decimates spline and ellipse
  tessellations against the last *emitted* point, including the last step — a
  short tail would collapse in the document instead.  The shape is unchanged
  within 0.01 mm; the segment count drops from 12,537 to 11,113.
- **Imported geometry is exact.**  `add_sketch_line` gained `share_endpoints`
  (default true); the DXF import passes false, which finally matches the
  comment that has always claimed imported geometry stays exact.  Endpoint
  coalescing is what collapses it — the call was unconditional.
- **A collapsing segment is dropped, never thrown.**  If a line still collapses
  after snapping, it is popped with a warning instead of aborting the caller.
  The manager's `add_sketch_line` wrapper had assumed a line always appears
  (`lines.back()` to build the auto-dimension id) — that assumption is now
  checked, because the core can legitimately add nothing.

Verified: the user's file imports and **10,738 of 11,113 representable
segments arrive (96.6 %)**; the shortfall is the sketch model merging geometry
finer than 0.01 mm, and it is now **reported** in the feature summary and the log
rather than lost.  Regression coverage: a fixture-gated case imports the real
export (skipped when it is absent), a synthetic 0.4 mm spline whose steps are
0.006 mm reproduces the failure without any fixture file, and a manager-level
case proves a collapsing segment is dropped.  All three fail on the previous
code and pass now.

### The zero-length flood: a repair reported as a failure, per line

With the import fixed, the user's log still filled with
`ERROR deleted zero-length line line-10843..` — 375 of them per import, written
straight to stderr (hence the `cad_core_stderr` source and a `react_warning`
echo of each).

That was the **zero-length cleanup pass**, doing its job: the 375 segments whose
endpoints welded within the 0.01 mm coincidence tolerance are exactly the count
the import already reports as "Merged 375 imported segment(s)".  So it was a
repair, logged as a failure, once per line, through the wrong channel.

Now: one structured `log_debug` summary — "removed N zero-length line(s) whose
endpoints welded to one vertex" — next to the import's warning.  Verified on the
real file: 0 per-line errors, 1 summary, and the two counts agree (375/375).
The annotated `validate_line` contexts added while chasing this stay: they make
any future zero-length rejection name the pass that produced it.

### Startup log no longer lies about the CAM generators

The startup line said "CAM generators registered (laser_cut, face_milling)" while
**nine** are registered — a hardcoded string, in the one message written to
confirm what the running binary actually has.  It is now built from the registry
(`cam_generator_types()`), so it reads:

```
CAM generators registered (9): adaptive_clearing, contour_2d, drilling,
engrave, face_milling, laser_cut, laser_test_pattern, pocket_2d, slot
```

### A 10.7k-line imported sketch was unusable: measured, then fixed by simplifying

Reported: importing the Fusion sketch, saving it and deleting a single line took
**more than 15 seconds**, so the sketch could not be edited at all.

Measured on the real file rather than guessed (all in the DXF suite, printed on
every run):

| | before | after |
|---|---|---|
| segments imported | 11,113 | **847** |
| import | 28.4 s | **0.21 s** |
| viewport refresh | 0.85 s | **0.011 s** |
| delete one line | 14.6 s | **0.11 s** |

Two findings, only one of which is about speed:

- **The refresh is superlinear in entity count** — 1,000 lines 0.21 s, 3,000
  1.33 s, 10,738 14.3 s — and the import pays it twice.  (Instrumenting the
  passes showed all of them at ~0 ms, so the quadratic term is either in a
  helper they call or in the pathological geometry itself: with the simplified
  sketch, 3,000 lines refresh in 0.10 s, i.e. the superlinearity disappeared with
  the dense near-coincident tessellation.  Worth revisiting with a profiler;
  the numbers above are the contract.)
- **A fixed 64-segment tessellation was mostly redundant points.**  191 short
  splines became 12.5k entities.  The reader now simplifies each tessellated
  spline and ellipse with **Douglas–Peucker at 0.02 mm** (twice the sketch's own
  coincidence resolution), so only the points that carry the shape survive.

Two test expectations were counting segments (64 exactly) and now assert the
invariants that matter instead: the curve is a **chained** polyline whose start
and end are the spline's, and the ellipse keeps its extents.  A deterministic
guard bounds the parsed segment count under 2,000, because wall-clock assertions
are flaky on other machines.

Also fixed along the way: `rebuild_sketch_vertices` and
`sync_entity_coords_from_vertices` used linear id scans per point (O(n²) with
21k vertices); both are indexed now.

**Still open:** the extrude refusal on this sketch ("4 pairs of holes touch or
overlap") is the source geometry's own topology — curves that touch — not a
regression from this change; the profile needs separated loops.

### Curves import as curves: no faceting, and no cost for it

The user's standing rule: **no faceting on curved surfaces**.  The DXF importer
violated it twice over — every `SPLINE` and elliptical `ELLIPSE` was tessellated
into lines, and that tessellation was then simplified with Douglas–Peucker at
0.02 mm (added the day before, for speed).  A tessellated import cannot produce a
smooth extrusion: the profile walk consumes polyline edges, so the B-rep ends up
faceted.

The sketch already has exact curves, and profile detection already carries them
into the B-rep (`ProfileBoundaryEdge::spline_degree/spline_pole_xs/ys`, ellipse
minor radius + rotation, `SketchEllipse::has_sweep`).  The importer now imports:

- **SPLINE → `SketchSpline`** when the curve is a clamped open-uniform B-spline of
  degree min(3, poles−1) — exactly what the model stores.  The reported file
  qualifies: 191 splines, all degree 2, 3 poles, knots `0,0,0,1,1,1`.
- **Full ELLIPSE → `SketchEllipse`** (centre plus axis points; the reader passes
  the minor axis perpendicular to the major at `ratio × |major|`).
- Arcs, circles and bulge arcs were already exact.
- Tessellation survives ONLY as the fallback for curves the model cannot
  represent (non-clamped knots, a degree it would have to change, a partial
  ellipse), and it warns per kind — faceting is never silent.

On the reported file: **847 tessellated lines → 313 lines + 191 splines**, and
`test_spline_profile_keeps_curve` asserts a region keeps a **spline boundary edge
with its poles** — the contract that keeps extrusions smooth.

**Exact curves cost nothing here**, because the profile engine had no
bounding-box prefilter: 567 curves meant ~160k pairs and every spline pair paid
for an OCCT intersection — **711 ms** per refresh.  Pairs whose boxes cannot
touch are skipped now (conservative boxes: full circle for an arc, control
polygon for a spline).  That is safe by construction: a skipped pair provably
cannot intersect, and an endpoint cannot lie outside its curve's box.

| | tessellated (before) | exact curves (now) |
|---|---|---|
| entities | 847 lines | 313 lines + 191 splines |
| import | 216 ms | **204 ms** |
| refresh (one edit) | 106 ms | **100 ms** |
| profile rebuild | 97 ms | **97 ms** (711 ms without the prefilter) |
| curve fidelity | ≤ 0.02 mm polyline | **exact** |

`pnpm test:core` 73/73 suites green — required, because
`sketch_profile_exact.inc` changed.  Everything landed on branch
`interaction-perf`, not `dev`.

**Still open in the DXF importer (P6):** layer names are ignored
(`addLayer` is an empty stub, so everything lands in one sketch), TEXT/MTEXT and
SOLID/HATCH are skipped with a count, and blocks are dropped.  A Fusion sketch
export carries no text normally, but an imported drawing does.

### Log window: diagnostics survive chatter

The Logs panel keeps the last 500 entries, and after a 191-spline import the
user watched the count reach 500 and then fall — entries were being evicted from
the front while the panel showed only the number it *held*.  Two fixes:

- **The import no longer floods**: tessellations are counted per kind
  (`splines_tessellated` / `ellipses_tessellated`) and logged once instead of
  once per entity, so that import costs two lines instead of ~400.
- **The window evicts chatter first** (`lib/logWindow.ts`, unit-tested): when it
  is full, the oldest debug/info entries go, and warnings and errors are only
  evicted once nothing else remains.  This app's only diagnostics surface is
  that panel, so a burst of info must never push out the warning that explains a
  failure.  The panel says so when the window is full.


## 2026-10-16

### PCB / Gerber workspace — design + Gerber X1 parser (branch `gerber`)

Fabrication data (Gerber + Excellon) has to become CAM operations for two
workflows: isolation routing on a mill and laser cutting.  This lands the plan
plus the format layer.

- **Workspace decision** ([PCB-Workspace](PCB-Workspace)): a sixth top-level
  `pcb` workspace that owns import, layer roles/polarity and PCB job
  parameters, and produces ordinary CAM operations.  It never emits G-code, so
  the project keeps one operation model, one preview pipeline and one post
  processor: `cad | cam | drawing | grbl | slicer | pcb`.
- **Parser** (`src/core/pcb/gerber_parser.{h,cpp}`, suite
  `cad_core_pcb_gerber_test`): `%FS`/`%MO` with all three zero-suppression
  modes, the aperture table, aperture macros **with** expression evaluation
  (`$n`, `+ - x /`, parentheses, in-order assignments), the modal command
  stream (move/line/arc/flash, `G36`/`G37` regions, `LPD`/`LPC`, `G90`/`G91`),
  and the X2 role attributes in both spellings (`%TF…%` and KiCad's
  `G04 #@! TF…*` comments).  Unsupported constructs (`%SR`, `%AB`, `G74`,
  `%IPNEG`) are recorded and skipped; malformed input returns diagnostics
  instead of throwing, with operation/statement caps for untrusted files.
- **Verified against a real board** (local KiCad 10.0.4 4-layer plot in
  `projects/EDM`, deliberately *not* committed): F_Cu imports 71 apertures,
  12 pours, 716 pad flashes and a ~16.5k-operation command stream with nothing
  unsupported; Edge_Cuts yields 10 multi-quadrant arcs.  The fixture case is
  path/env gated (`POLYSMITH_PCB_FIXTURE_DIR`), so the suite passes without it.
  The suite caught a real parser bug during development (`ADD<code>` read as
  `AD` + code, silently rejecting every aperture).
- **Gates:** `pnpm core:build` + `pnpm test:core` — 68/68 suites green
  (including the new one), no UI change.
- **Polygonizer** (`gerber_polygonize.{h,cpp}`, suite
  `cad_core_pcb_polygonize_test`): command stream → closed rings in mm, each
  tagged with the polarity in effect — circle/rect/obround/polygon flashes,
  capsule strokes for round apertures, exact flat-ended sweeps for rectangular
  ones, macro flashes expanded into their primitives, region contours, and
  tolerance-based arc sampling.  **Deliberately no set booleans**: cutting
  treats every ring as a loop regardless of polarity, and clear rings are
  tagged rather than dropped (§4 of the design doc).
- **Geometry engine decision revised:** the core already owns an arc-preserving
  loop offsetter (`cam2d::offset_closed_loop`, used for the laser kerf and
  face-milling inset) plus containment/clipping helpers, so isolation routing
  needs **no polygon-clipping dependency**; Clipper2 is demoted to a *candidate*
  for the narrow dense-copper trim case, pending board evidence.
  On the real board F_Cu polygonizes to 2017 rings with **0 skipped operations
  and 0 diagnostics**.
- **Fixture set committed:** `native/cad-core/tests/data/pcb/` — a 35 KB
  trimmed F_Cu slice (all 71 apertures, 716 pad flashes, traces, one pour),
  the board profile, a paste layer and both Excellon files, with a README
  recording provenance and the exact trimming recipe.  The untrimmed plot stays
  local behind `POLYSMITH_PCB_FIXTURE_DIR`.  Both suites now assert real-board
  behaviour in-repo: the trimmed copper polygonizes to 1964 rings, 1215 macro
  pad parts, 1 pour, 0 skipped, 0 diagnostics.
- **Isolation decided as a 2.5D milling operation, V-bit included** (§5 of the
  design doc): an earlier claim in that document — that the CAM had no
  plunge/step-down model — was **wrong**.  `stepdown_mm`,
  `plunge_feedrate_mm_per_min` and `plan_stepdown_levels()` already exist; the
  laser ops simply never move in Z.  A V-bit's effective width is
  `tip + 2·depth·tan(θ/2)`, so for a V-bit the Z levels *are* the width control
  (successive steps clear more copper), while a flat end mill stays a single-Z
  multi-offset pass.  `pcb_drill` likewise reuses the existing
  `drilling_generator` (G81/G83 + peck) instead of adding a generator.
- **Role-resolution detail found in the fixtures:** the three tiers disagree on
  vocabulary — `Paste,Bot` in the Gerber attribute vs `SolderPaste,Bot` in the
  `.gbrjob`, `Legend` vs `Silkscreen` — so the P2 resolver needs an alias
  table, not string equality.
- **Excellon drill parser** (`excellon_parser.{h,cpp}`, suite
  `cad_core_pcb_excellon_test`): `M48`/`FMAT,2`/`METRIC`/`INCH` headers,
  `TnC<diameter>` tool tables with KiCad's per-tool `TA.AperFunction`
  comments (via vs component drills), `TF.FileFunction` plated/non-plated,
  `G90`/`G91`, `G05`, `M71`/`M72`, `M30`, decimal **and** fixed-point
  coordinates, and `R<n>[X…][Y…]` repeats.  Against the committed fixtures:
  `pth.drl` → 13 tools / 511 holes / no diagnostics; `npth.drl` → a valid
  empty program (zero holes is not an error).
- **Three parser defects the tests caught before commit:** (1) `R<n>` repeats
  the *previous* hole `n` more times **stepping** by its `X`/`Y` — KiCad's own
  regression test documents `R07X5000` as 8 holes 5 mm apart — whereas the
  first implementation repeated in place and ignored the step (wrong holes
  drilled, pattern holes missing); (2) a file that writes one explicit decimal
  point is a decimal file, so a whole-millimetre hole appears as `X10`, not as
  a fixed-point `0.01 mm`; (3) the committed fixtures contain no point-less
  coordinates at all, so only the synthetic cases exercised that path.
- **P1 is complete** (parser, polygonizer, drill parser — all pure, tested and
  dependency-free).
- **`pcb_layer` document feature (P2 core slice, user-approved):**
  `import_pcb_layer` / `update_pcb_layer` / `remove_pcb_layer`
  (`document/impl/pcb_commands.inc`, suite `cad_core_pcb_layer_test`, 10
  cases).  The feature stores the source path **plus summary counts**, not the
  geometry: a copper layer is ~2k rings, and snapshotting that into every save
  (the STEP-import precedent) would add megabytes of re-derivable data.  The
  accepted consequence: a moved or deleted Gerber file marks the feature
  `dependency_broken` with a warning and keeps its last known counts, where a
  STEP import would still open.  It contributes no B-rep geometry, so the body
  compiler skips it exactly as it skips construction features (verified:
  `build_feature_shape` returns an empty shape for unknown kinds).
- **Role resolution by normalised keyword, never equality**
  (`pcb_role.{h,cpp}`): the tiers disagree on vocabulary — `Paste,Bot` (Gerber
  attribute) vs `SolderPaste,Bot` (job file), `Legend` vs `Silkscreen`,
  `Profile` vs `Edge_Cuts` — and `NonPlated` contains `Plated`, so drills are
  matched first.  The file's own attribute wins, the filename is the fallback,
  and an explicit user role overrides both (recorded as
  `role_from_attributes = false`).  Solder-mask polarity is **negative** (the
  file describes the openings) and is labelled as assumed when the file is
  silent.  Layer parameters survive a save/load round trip.
- **Two test-harness lessons:** a suite that forgets `create_document()` dies by
  uncaught exception (0xC0000409), and stdout to a pipe is block-buffered, so a
  case name must be flushed or a crash hides its own location.  Both fixed in
  `pcb_layer_test`.
- **P2b — `pcb_*` IPC commands + the thin PCB workspace:**
  `pcb_import_layer` / `pcb_update_layer` / `pcb_remove_layer`
  (`app/impl/pcb_command_handlers.inc`, schema names, TS types, command
  factories and senders), then a `pcb` workspace page
  (`app/PcbWorkspace.tsx`) with import, a layer table (role override,
  contents, polarity, mirror, warnings, remove) and the workspace switcher,
  label and render branch wired.  The workspace produces no G-code and no
  toolpaths: its only output is `pcb_layer` features, and the page says so.
- **One trap worth remembering:** the UI's feature schema is an explicit zod
  object, and zod strips unknown keys — so `pcb_layer_parameters` had to be
  declared in `documentStateSchema.ts` or the layer table would have rendered
  **empty with no error at all**.
- **USER-VERIFIED IN-APP** against the full EDM set (13 files, 1–2 s): all 12
  Gerber + drill files resolved their role **from the file's own attributes**
  (no filename guesses), both solder-mask rows came out **Negative** polarity,
  bottom-side layers defaulted to **Mirrored**, `Edge_Cuts` reported the
  99.9 × 99.9 mm board, `F_Cu` reported **2017 rings — the exact figure the
  polygonizer suite pins for that file**, and `NPTH.drl` came in as 0 tools /
  0 holes.
- **Navigation bug found by the same session:** the `pcb` entry landed on the
  Slicer page.  `AppTopBar`'s `onSetWorkspaceView` was an if-chain over the
  five known views with `showSlicerView()` as the **fallback**, so an
  unrecognised view silently became the slicer.  Fixed with an exhaustive
  `switch` plus a `never` assertion, so the next workspace added cannot land
  on someone else's page.  (A second, unrelated real bug was fixed on the way:
  leaving the Slicer workspace for CAM/drawing/GRBL/PCB left the *native*
  OrcaSlicer window mapped over the next page — only `showCadView()` ever
  unmapped it.)
- **PCB layer reference (P2c identity half):** `PcbLayerAttestation` — a
  CAM operation that cuts a layer references the WHOLE layer (feature id +
  ring count + bounds), because both workflows consume the complete ring set
  and one reference is a far smaller TNP surface than thousands of rings.
  Rings are re-derived from the source on every recompute; a re-plotted layer
  still cuts but reports `changed` so the user is warned, while a deleted
  feature or vanished source degrades with a reason naming what is missing.
  Drill layers resolve on their holes (511 hits / 13 tools for `pth.drl`).
  Witness survives the protocol round trip.  Suite
  `cad_core_pcb_layer_attestation_test` (5 cases).
- **Generation is guarded rather than silently empty:** `cam_generate` now
  fails with an explicit message when a resolved PCB layer reaches a generator
  that has no PCB branch yet, so the next slice cannot ship an operation that
  "succeeds" with no toolpath.  Removed when the laser branch lands.
- **A layer now cuts (P2c cutting half, core):** the laser generator grew a
  PCB-layer branch (`laser_generate.cpp`).  Each ring of a layer is an
  independent closed contour, so each becomes its own group — nesting across
  rings is not a hole relationship, it is two separate cuts.  Layer
  coordinates are used verbatim as world XY at the operation's plane offset.
  Suite `cad_core_pcb_layer_cut_test` proves it on the committed profile
  layer: **20 contours, one per ring**, kerf pushing the cut outside the drawn
  outline by no more than the kerf, nothing straying, a **drill-only layer
  failing with "no contours to cut"** plus a warning (never an empty
  "successful" toolpath), and a **deleted layer** degrading with a reason.
- **Parallel branch, not a shared helper — on purpose:** the face-outline path
  duplicates ~40 lines of loop planning, so a defect in the new branch cannot
  reach the production face/sketch paths.  The extraction into a shared helper
  is its own test-backed change, agreed with the user in advance.
- **Known limitation:** laser *fill* mode on a layer hatches each ring
  independently and applies no polarity/boolean assembly (a negative mask would
  fill its openings).  Contour cutting is exact; fill waits on the set-boolean
  decision.
- **Creating the cut from the layer table (P2c last mile):**
  `pcb_capture_layer_reference {feature_id}` mints the layer witness in the
  core from the layer's own summary and replies with
  `pcb_layer_attestation_result` — the `cam_capture_face_reference` doctrine
  (the renderer names a row; the core decides what identifies it).  The PCB
  workspace's per-row **Laser cut** button reuses the existing laser-cut action
  (it gained an optional `pcbLayerFeatureId` rather than a parallel path) and
  switches to CAM so the new operation's panel is in front of the user.  The
  chain is now complete end to end: import a Gerber set → Laser cut on a layer
  → CAM operation → post → GRBL workspace.
- **Region assembly with Clipper2 (the §4 decision, forced by evidence):** the
  committed copper layer is 1,964 drawn primitives, 1,215 of them macro parts —
  a KiCad `RoundRect` pad is nine overlapping primitives, so cutting it as drawn
  traced each pad nine times *including lines inside it*.  `third_party/clipper2`
  (vendored in-tree, BSL-1.0, commit f9c5eb6e / v2.0.1) now unions dark draws and
  subtracts clear draws **in file order** in `core/pcb/pcb_region_assembly`, so
  `PcbLayerGeometry` carries both views: `rings` (cuttable) and `drawn_rings`
  (as drawn).  Rings: copper 1,964 → **573**, full-board F_Cu 2,017 → **254**,
  Edge_Cuts 20 → **8**; rapid travel on the copper layer 3,533 → **1,833 mm**.
  Paths are normalized to one winding first: Clipper2 unions under NonZero, so
  mixed windings make an overlapping pad cancel instead of merge.
- **A silent geometry-destroying bug, found by the ring count:** the laser
  generator's duplicate-contour healing pass (legacy *sketch* captures) pairs
  loops whose centroids are within 0.05 mm and areas within 25 %.  The two sides
  of a thin ribbon satisfy both, so it deleted real contours on every hairline
  layer (8 profile rings cut as 5).  Layer loops now carry
  `PlannedLoop::from_layer` and are never paired.
- **Centre-line cut mode, per operation:** a board profile is drawn with a
  0.1 mm hairline aperture, so region assembly turns the outline into 0.1 mm
  ribbons and a laser traces both sides.  `LaserCutParameters::layer_mode`
  (`regions` | `centerline`, per the user's call: it sits on the 2D cut
  operation beside cut order and kerf side, not on the layer) now picks the
  interpretation: regions cuts assembled areas with the kerf; centre-lines
  follows each drawn stroke once with **no kerf and no leads**.  The polygonizer
  records every stroke's centre-line (`stroke_paths`, with aperture width) and
  chains the abutting ones into closed loops (`stroke_loops`), so a profile cut
  is one contour per outline instead of a pierce mark per drawn side.  Measured:
  the committed profile cuts as **4 contours** in centre-line mode against 8 in
  regions mode, staying inside the drawn extents rather than a kerf outside.
  Open chains (silkscreen text) are left out with a warning — cutting an open
  path needs an open cut path the emitter does not have yet.
- **Open chains cut as open paths (PCB layers):** Fusion-style "open chain"
  support, starting with line art.  Stroke centre-lines chain into `PcbChain`s
  with a `closed` flag, and centre-line mode cuts closed chains as loops and open
  chains as **open paths** (`PlannedLoop::is_open`): rapid to the first point,
  fire, walk, stop.  No pierce search, leads, kerf, closure or tabs — an open
  path has no seam.  A one-segment path is legitimate (silkscreen is full of
  them), so the three-sample minimum guarding the closed-loop machinery does not
  apply, and open chains are built DIRECTLY rather than through `plan_loop` (a
  closed-loop offsetting routine that collapses a two-point path to a single
  sample — the test caught exactly that: a laser-on move that went nowhere).
  Sketch geometry and text are the other half: sketch text is already expanded
  into plain lines tagged `generated_by: "text:<id>"`, so it is selectable
  geometry; what is missing is a chain attestation (endpoints, length, segment
  count, kinds) plus an armed open-chain pick in CAM.  Planned in
  `wiki/PCB-Workspace.md`; the emitter branch is shared, so it is not throwaway.
- **Leads off by default on layer cuts, and why it matters:** a contour shorter
  than twice the lead allowance is skipped, so the CAM default of 2 mm + 2 mm was
  silently dropping vias and mask openings on a PCB (warned in the log, invisible
  on screen).  Layer cuts now start with zero leads — pinned by
  `small_features_survive_without_leads` (2 mm leads cut 1 of 2 pads; no leads cut
  both).  Real-board measurements are now in the polygonizer suite: `B_Cu` 122
  assembled regions, `F_Cu` 254, `In1`/`In2` 180/92, masks 134/262, and
  `B_Silkscreen` 1,493 strokes → **207 chains (19 closed, 188 open)** at
  0.1–0.254 mm widths — i.e. KiCad's stroked text becomes exactly the open paths
  centre-line mode cuts.
- **USER-VERIFIED (2026-10-16):** after the zero-lead fix the user confirmed the
  generated path on the real board "looks much closer to the original KiCad with
  all the details" — region assembly, ordering and the lead rule all confirmed
  in-app on `B_Cu`.
- **The PCB workspace is gone (restructure, per the user's call):** it had become
  a workspace whose only job was importing, and importing twice is how two paths
  drift.  File → *Import PCB…* now lives with every other importer in CAD
  (multi-select, because a job is a SET and only a few of its files are needed);
  a layer is an ordinary geometry source in the CAM operation panel's Geometry
  block, next to the sketch scope it replaces, with *None (model geometry)* to
  switch back; and the layer table became a right-click → **Properties** card on
  the feature carrying role *and its provenance*, format, polarity, contents,
  size, mirror and the import warnings.  Two things found while doing it: a
  `pcb_layer` was invisible in the hierarchy (it has no B-rep shape, so it fell
  through every category and appeared only in the timeline — there is now an
  **Imports** category), and the layer picker could come up empty because it
  required the summary rather than the feature kind.  The laser-setup
  auto-ensure that lived on the workspace button moved to the CAM "2D Cut"
  action, so that behaviour survived the removal.
- **USER-VERIFIED (2026-10-19): the restructure works in-app.** After the
  properties card was portaled to `document.body` — `.cad-sidebar` sets
  `backdrop-filter`, which makes it a containing block for `position: fixed`
  descendants, so the card was rendered behind the sidebar overlays and clicks
  fell through to the sketch while its own buttons stayed unreachable — the user
  confirmed: "it is working now i can click and reacts".  Import → hierarchy →
  right-click Properties → CAM layer source is now the working path, with no PCB
  workspace.
- **Next:** the layer source in the contour/engrave panels (a Gerber layer is as
  much a milling source as a laser one — isolation routing on copper is a
  contour operation), then `pcb_isolation` and `pcb_drill`.

## 2026-09-24

### Bootstrap chain hardening — cross-platform build scripts (dev, uncommitted)

Fresh installs failed at different steps on different machines (a
`pnpm install` native crash — exit 3221226505, the Windows fail-fast
code — on one, and a guaranteed SyntaxError at `occt:configure` on
every machine), so the build chain got a robustness pass:

- **`occt:configure` was broken everywhere since `b1fd335`:** the
  find-cmake import (`import { cmake }`) collided with the script's
  own `cmake()` helper — an ESM duplicate-declaration SyntaxError, so
  every fresh bootstrap died at step 4. The local helper is now
  `cmakeConfigure()`.
- **No more `shell:true` + manual cmd.exe quoting** in the build
  scripts — a path containing `&`, `^`, `%` or `!` silently corrupted
  the command line. Shared `run()` / `runCmake()` / `findVcpkgRoot()`
  live in the new `scripts/cmake-utils.mjs`; node's own CreateProcess
  quoting handles the VS/CMake paths with spaces
  (configure-core / configure-occt / build-core all use it).
- **`occt:build` / `occt:install` no longer call bare `cmake`** —
  they run through the new `scripts/cmake-run.mjs` with the
  find-cmake resolution (VS-bundled CMake when none is on PATH), like
  every other CMake step.
- **The VS generator is no longer hardcoded to 2022**:
  configure-occt reuses the generator recorded in an existing
  CMakeCache, otherwise asks vswhere which VS is actually installed —
  VS-2026-only machines now configure instead of failing.
- **configure-core fails fast with install instructions when no vcpkg
  is found** instead of generating
  `-DCMAKE_TOOLCHAIN_FILE=/scripts/...` and dying mid-configure.
- **Test runner no longer depends on the vcpkg z-applocal post-build
  step on Windows**: run-core-tests now prepends the OCCT bin dirs
  (build, then install — the same dir Tauri uses when spawning the
  core) to PATH, so the suites find the OCCT DLLs even where applocal
  fails (after a fresh configure+build on this machine 59/65 suites
  died with DLL-not-found before this fix).  And on macOS it now uses
  `DYLD_LIBRARY_PATH` (macOS ignores `LD_LIBRARY_PATH` — the suites
  could not load the OCCT dylibs).
- **New `scripts/preflight.mjs` runs first in bootstrap**: reports
  platform, node, pnpm (warns on a mismatch with the packageManager
  pin), git, per-submodule init state, the resolved CMake path, and
  on Windows vcpkg + Visual Studio — hard blockers exit 1 BEFORE the
  ~40-minute chain starts, so environment failures are
  self-describing instead of surfacing as crashes or mid-build CMake
  errors.
- **packageManager pin 9.0.0 → 9.15.9** (last 9.x): two years of
  Windows crash fixes for the install step; stays on lockfile v9 and
  keeps dependency build scripts running (pnpm 10 would silently skip
  esbuild's postinstall on fresh installs without extra config).

## 2026-09-21

### Detail views (ISO 128-3 §4.12) — core complete + UI implemented (feature/ISO-drawing-fix, in progress)

The last real feature of the Drawing-Workspace-UI-Study (R3): circle-drag
a committed projection view and an enlarged view of that region appears
beside it, labeled `A (2:1)`, with a thin boundary circle + letter marker
on the parent.

- **Core:** `DetailDefinition {parent_view_id, center, radius, label}`
  (`center`/`radius` in the PARENT's view-mm) + `DrawingView.kind`
  `"detail"`. Refresh runs a second pass after the main view loop that
  clips the parent's cached projection to the circle
  (`drawing_detail_clip.{h,cpp}` — analytic line∩circle, sampled +
  bisected circle-arc spans with the seam unwrap, keep-inside heuristic
  for ellipses/bsplines) and stores it under the detail's own id;
  broken parents degrade the detail (`dependency_broken` + stale
  last-known, the shared TNP ladder). Flatten emits the detail's
  boundary circle + `"<letter> (<scale>)"` label (purposes
  `detail_boundary`/`detail_label`) with bounds = circle extent, and
  the parent's marker circle + bare letter; the viewport view label
  reuses the existing `label` field (no payload change). Validation:
  parent must be a plain projection, radius > 0, before the undo push;
  deleting a parent cascade-deletes detail children; dimensions/
  annotations refuse detail views (V1: no section parents, no
  detail-of-detail).
- **Tests:** new `cad_core_drawing_detail_test` — 9 tests (clip math
  incl. both arc-crossing sub-arcs with consistent angles+endpoints,
  create→refresh→flatten with boundary/marker/labels/bounds, 4
  validation throws, cascade delete, body-delete staleness + undo
  restore, save/load, golden `drawing_detail_box.txt`). The clip
  caught three real bugs before they shipped (seam-wrapped span
  claiming a 283° arc instead of 77°; wrong cosine sign in the
  two-circle early-outs; unbisected outside→inside transitions).
  Full gate: **67/67 core suites**.
- **UI:** `detail_view` tool in the hook's state machine (local
  gesture state, no core round-trip until the drop, tool stays armed);
  VIEWS ribbon tab += Detail View + strip hint; ViewportPanel
  press-drag on a projection view's CONTENT bounds (frames keep their
  drag, texts keep theirs) → dashed circle + center cross + label
  ghost in a new `drawing-overlay-detail` sub-group; release ≥ 2 mm
  commits: label letter from the detail count, scale = smallest ISO
  5455 ≥ parent×2 (Fusion 2:1 default), slot right of the parent
  bottom-aligned via `clampSheetPosition`, one `drawingViewCreate`.
  tsc clean.

## 2026-09-20

### Create Drawing dialog (Fusion-style) + templates (feature/ISO-drawing-fix, in progress)

The user's Fusion screenshot became the spec: the New Drawing panel is now
a CREATE DRAWING dialog — Drawing Type Automatic/Manual, Contents
(All/Selected/Pick…), a collapsible Destination section (Standard ISO,
Units mm, Sheet Size with derived Width/Height, Orientation, Sheet Count,
Projection angle), an info tooltip footer with OK/Cancel, and drawing
TEMPLATE create/load.

- **Automatic mode** auto-places a FRONT base view: `drawing_create` (N
  sheets in one payload — Sheet Count 1–99) → `drawing_view_create`
  (front, scale 1, provisional position) → `awaitViewportChange` for the
  fresh viewport_state → `bestFitIsoScale` (largest ISO 5455 scale
  fitting the sheet minus 20 mm margins, floor 0.1) → ONE
  `drawing_view_update` sets scale + centered position together (the
  command replaces the whole view definition). Manual = empty drawing;
  Pick… = R1 arm-the-Base-View-tool behavior.
- **Templates** (setup-only JSON `{name, sheets[]}` — title blocks
  included, ids stripped): new core commands `drawing_template_save` /
  `drawing_template_load` (the core owns the file I/O — the CAM tool
  table precedent; validation mirrors drawing_sheet_update's enums),
  result events, `POLYSMITH_TEMPLATES_DIR` (`<app_data>/templates`)
  exported by the Tauri shell as the picker default, and a
  `cad_core_drawing_template_test` suite (round-trip, enum rejections,
  missing-key defaults, file round-trip). Loaded templates flow back
  through the normal `drawing_create` (ids minted, per-sheet variance
  kept). The dialog cannot edit title blocks — templates saved from it
  carry empty ones, loaded ones keep theirs.
- **Plumbing**: `drawingViewUpdate` + `drawingTemplateSave/Load` hooks
  (awaited replies — the hooks THROW on `error` events, which resolve
  rather than reject), `awaitViewportChange` store waiter,
  `bestFitIsoScale`/`sheetSceneOffsetX` pure helpers, template event
  zod schemas, `common.ok` footer.
- **Gates**: 64/64 core suites (incl. the new template suite), goldens
  unchanged, `tsc --noEmit` clean, `cargo check` clean. In-app
  verification pending (never-commit-untested rule).

### Drawing: whole-dimension mouse drag + decimal dot (feature/ISO-drawing-fix, in progress)

The ISO drawing fix the user asked for: dimensions are draggable with the
mouse, and dimension values use the decimal DOT (33.74) instead of the
comma (33,74).

- **Placement-point semantics:** `Annotation.text_offset` is now the
  dimension's PLACEMENT POINT — the text lands at default + offset, and
  the dimension line / extension lines / leader / arc derive from it
  (linear single: the perpendicular component moves the dimension line
  and stretches the extension lines, the parallel component slides the
  text along the line; radius/diameter: the leader re-aims through the
  dragged text with the center fixed; angular: the arc radius follows
  the text, clamped to the 12 mm minimum). The no-offset path stays
  bit-identical (goldens unchanged); all seven emitters in
  `drawing_dimension_geometry.cpp` reworked with `has_value()` branches /
  delta formulation for that contract.
- **Drag interaction (UI):** a press on a dimension text hit-tests the
  sheet `texts[]` records (now carrying `annotation_id` through
  `SheetText` → viewport payload → zod) within 5 sheet-mm, drags a
  label-sprite ghost (`drawing-overlay-dimtext` sub-group, zero
  core round-trips per move), and commits ONE `drawing_dimension_update`
  per drop (≥ 0.5 mm guard, 0.01 mm rounding, one undo step) — the same
  pattern as the view-frame drag. The scene build key now includes
  dimension text positions so a committed drag re-renders.
- **Decimal separator:** core + UI defaults are now `"."`; on load a
  stored `","` is migrated (the field was never user-settable, so every
  stored comma is the old default). Consumers verified: DXF `dimdsep`,
  title-block Scale cell, dimension formatting.
- **Tests:** `cad_core_drawing_dimension_test` grew
  `whole_dimension_drag` (perpendicular/parallel linear, radius,
  diameter, angular incl. the 12 mm clamp); save/load gained a
  legacy-comma migration test; title-block test expects `1:2.5`.
  All 63 core suites green, goldens unchanged; UI type-check clean.
  In-app verification pending (per the never-commit-untested rule).

### Drawing ANNOTATE/GEOMETRY/SYMBOLS tabs — Phase 1: Text + Leader Text (feature/ISO-drawing-fix, in progress)

The user reported the GEOMETRY, SYMBOLS and ANNOTATE ribbon tabs as dead
(R1 placeholders). Phase 1 makes ANNOTATE functional and builds the shared
annotation infrastructure the other two tabs ride on (leader_text as the
pilot kind of the generic command family).

- **Data model:** `SheetNote` (sheet-anchored free text, absolute position,
  id `drawing-note-N`) + `Drawing.notes`; nine new `Annotation` kinds
  (`center_mark`, `centerline`, `edge_extension`, `leader_text`,
  `surface_finish`, `welding`, `tolerance_frame`, `datum`, `balloon`) with
  `attach_param` (0..1 fraction over the witness param range).
- **Resolution:** the witness ladder (identity → strict 0.01 mm → relaxed
  0.1 mm → broken) is extracted from `resolve_annotation` into a shared
  helper — dimensions and annotations share it; refresh/flatten branch on
  `is_annotation_kind()` so new kinds never enter the dimension measurer;
  broken annotations keep their last-known placement (stale) with
  `dependency_broken` + warning, graphics suppressed.
- **Commands:** `drawing_note_create/update/delete` +
  `drawing_annotation_create/update/delete/preview` — the pick→preview→
  Enter panel UX identical to dimensions; `placement` on create probes the
  graphics builder for the default text anchor and stores the delta as
  `text_offset`; the dimension text-drag now dispatches by owner
  (dimension/annotation/note, sheet-index-aware absolute drops for notes).
- **Graphics:** new `drawing_annotation_geometry.h/.cpp`
  (`build_annotation_graphics` — P1 dispatches leader_text: arrow + leader
  line + text at the offset anchor, default direction radial (circle) /
  edge-perpendicular (line), leader stops 2.75 mm short of the text);
  annotation primitives purpose `"annotation"` emitted after the dimension
  primitives; note texts purpose `"note"`; DXF layers `"annotation"` on
  ANNOTATION.
- **Tests:** new `cad_core_drawing_note_test` (10 tests) +
  `cad_core_drawing_annotation_test` (9 tests) incl. goldens
  `drawing_note_text` / `drawing_annotation_leader_text`; all prior
  drawing suites green (goldens unchanged). UI type-check clean. In-app
  verification pending (per the never-commit-untested rule).

### Drawing GEOMETRY + SYMBOLS tabs — Phases 2+3 (feature/ISO-drawing-fix, in progress)

The GEOMETRY tab (Center Mark / Centerline / Edge Extension) and the
SYMBOLS tab (Surface Finish / Welding / Tolerance Frame / Datum /
Balloon) are live — all eight ride the Phase 1 annotation pipeline
(no new commands).

- **Emitters** (`drawing_annotation_geometry.cpp`): the shared
  default-direction helper + `emit_chain_line` (ISO 128-2 chain,
  pre-dashed — annotation primitives bypass the view-geometry dashing
  pass; mirrors the flatten's Annex-A span math).  center_mark = cross
  ±2.5 mm; centerline = chain through both centers ±3 mm;
  edge_extension = 5 mm outward from the snapped end (attach_param
  0/1); surface_finish = ISO 1302 check + value; welding = arrow +
  ISO 2553 reference line + text above; tolerance_frame = ISO 1101
  14×7 frame + centered text; datum = filled triangle + letter box;
  balloon = circle r3.5 + leader + centered number.
- **Resolution** (`drawing_resolution.cpp`): centerline rejects
  concentric circles; edge_extension's preview root is the SNAPPED
  end (not the raw pick — preview/commit parity); `resolve_pick`
  gained `prefer_witness_source` — annotation picks take the REAL
  edge over a coincident silhouette (axis-view rim circles), the
  dimension measurer keeps the strict refusal.
- **UI:** GEOMETRY/SYMBOLS ribbon tools arm the shared annotation
  panel (`armAnnotationTool`); balloon prefills the next number (max
  numeric balloon text + 1); the centerline panel hints the second
  pick.  Symbol texts drag like dimensions (leader re-aims).
- **Tests:** `cad_core_drawing_annotation_test` 9 → 18 tests (center
  mark end-to-end on a cylinder top view incl. broken-on-delete,
  kind rejections, centerline validation + chain-span math, extension
  end-snapping, symbol create/flatten per kind, extensions round-trip)
  + 7 new goldens (`drawing_annotation_center_mark/_centerline/
  _edge_extension/_surface_finish/_welding/_tolerance_frame/_datum/
  _balloon`).  Full suite **66/66** green; tsc clean. In-app
  verification pending (per the never-commit-untested rule).
- **Deviation (noted):** centerline has no two-circle end-to-end
  mutator test (no fixture produces two circles in one view) — its
  validation + emitter are pinned at the resolution/graphics level
  and its graphics golden; the create mutator's second-witness mint
  is 3 lines shared with the covered witness path.

## 2026-09-17

### Undo/redo redesign — CAD-standard history (feature/undo-redo, in progress)

Full redesign per
[Undo-Redo-Redesign-Requirements](Undo-Redo-Redesign-Requirements)
(all six phases, one branch; core staged tests pass, in-app verification
pending). The old implementation swapped snapshots with no refresh and had
"a mind of its own": previews cleared redo without pushing, extrude previews
pushed per tick, empty-stack undo emitted `INVALID_COMMAND`, Ctrl+Z was dead
in focused inputs, and sketch edits produced one entry per keystroke.

- **Core engine:** undo/redo run the full refresh pipeline; empty-stack
  answers with structured `EMPTY_UNDO_STACK` / `EMPTY_REDO_STACK` codes;
  preview-session updates (extrude, construction planes) no longer push
  or clear the redo branch; timeline scrub is a view affordance (no
  history entry); rename no-ops guard against phantom steps.
- **Sketch sessions (D4):** entering a sketch opens a session group —
  per-action undo works inside the open sketch; `finish_sketch`
  collapses the session into ONE named step; Cancel Sketch
  (`undo_abort_all_groups`, new command + toolbar button with confirm)
  rolls the whole session back with no trace.
- **Named grouped steps (D2/D8):** `undo_begin_group` / `undo_end_group`
  / `undo_abort_group` / `undo_many` / `set_undo_limit` (default 30);
  dimension draft commits and projection removes are grouped; step names
  derive from the push site (`std::source_location`); the Edit menu shows
  `Undo <step>` and an Undo History dropdown with multi-step confirm.
- **Payload flags (D7):** every `document_state` carries `can_undo` /
  `can_redo` plus `undo_step_names[]` / `redo_step_names[]`; undo/redo
  are awaited and correlated; Ctrl+Y and global Ctrl+Z work inside
  focused inputs; one Escape = one cancel.
- **CAM correctness (D9):** generate is an undoable step stamped with
  the upcoming revision; every restore path invalidates cached
  toolpaths before the bump so abandoned branches can't resurrect.
- **Gesture safety (M24):** pointer-up commits are revision-pinned —
  endpoint drags and sketch tool clicks discard their commit when the
  document changed mid-gesture.
- **Stage test program:** `cad_core_undo_stages_test` (`--stage 1..9`)
  isolates each contract: empty-stack, refresh pipeline, extrude session,
  plane preview redo, projection grouping, scrub, session semantics,
  named steps + limit + undo_many, CAM invalidation.

### Trim tool redesign — corner trim, extend, split, drag-paint (feature/trim)

Full redesign per [Trim-Tool-Redesign-Requirements](Trim-Tool-Redesign-Requirements)
(all four phases, one branch, user-verified in-app):

- **Engine rebuild (P0):** unified intersection traversal, freeze
  minted split vertices BEFORE the planegcs solve, one attachment
  cleanup pipeline. Ghost-circle trim bug fixed (boundary-coincident
  intersections snap to sweep edges; degenerate pieces drop by
  dimensional span). Preview paints the whole curve red when there is
  nothing to split (the click deletes it).
- **Constraint transfer (P1, D1/D4):** surviving pieces inherit
  H/V badges, whitelisted relations (parallel/perpendicular/
  equal-length), surviving coincident pairs, point-on-object anchors;
  dimensions re-derive as DRIVEN; circle→arc keeps concentric.
  Fixed a latent bug: every trim erased coincident records because
  the records store line ids in `target_ids` but the point id in the
  constraint id — sweeps now check `coincident_record_alive`.
- **Corner trim (P2, R2):** analytic virtual-corner math (line/line,
  line/circle, circle/circle), nearest corner to the click, arc join,
  second-pick hover ghost via `corner_trim_preview`.
- **Extend:** existing tool gained the `E` hotkey + help entry.
- **Split (P2, R4):** one click divides at ALL intersections; circles/
  full ellipses use the two-click rule (two CCW pieces sharing
  endpoints); equal-length relations do not transfer.
- **Drag-paint trim (P3, R5):** `trim_sketch_stroke` — one stroke,
  ONE undo entry, per-entry fault tolerance.
- **Stage test program:** `cad_core_trim_stages_test` (`--stage 1..8`,
  `--list`) isolates each building stage; joins the auto-discovered
  gate run. Gates: 51/51 C++ suites + tsc clean + in-app verification.

## 2026-09-11

### Laser post-polish + LaserGRBL integration (laser/post-polish)

Real-machine feedback drove four laser fixes and full LaserGRBL
compatibility.  Five commits, one per phase (P1–P4 on the branch;
P5 below):

- **P1 — laser post correctness** (`6d55f67`): test-pattern ops now
  export as laser programs (synthesized `LaserCutParameters` — M3 for
  `engrave_grid`, M4+dynamic for `cut_grid`/`kerf_gauge`) instead of
  spindle programs; the first move of a laser program no longer
  carries a Z word; opt-in `laser_off_with_power` post flag emits
  `S0` before every `M5` (diode drivers latch the last S);
  test-pattern create gained the laser-machine gate + default laser
  tool.  Gates: core:rebuild + test:core (grbl_post Tests 19/20 +
  cam_generators Test 66).
- **P2 — lasergrbl post + machine seed** (`cda8a24`): built-in
  `lasergrbl` post (GRBL 1.1 laser dialect, M8/M9 air assist,
  S0-before-M5, `power_max` 1000, Z-free footer, no line numbers) +
  LaserGRBL machine seed (430×430); `PostProcessorType` union gained
  `lasergrbl` + the missing `smoothieware`; new
  `cad_core_lasergrbl_post_test` suite (7 tests).  Gates:
  core:rebuild + test:core + tsc.
- **P3 — export & open in LaserGRBL** (`14b18a7`): shell-side launch
  command (`laser_grbl.rs`, the OrcaSlicer external-launch pattern),
  LaserGRBL path in Settings, secondary "Export & open in LaserGRBL"
  buttons on the laser panels (missing path warns but still writes
  the file).  Gates: cargo check + tsc.
- **P4 — direct GRBL streaming** (`5120710`): `serialport = "4"`
  directly (no Tauri plugin — custom commands are not
  capability-gated); `gcode_sender.rs` worker owns the port with the
  ok/error:N handshake inside a 127-byte send window (GRBL RX buffer
  = 128), 500 ms status polling (≤ 5 Hz events), jog/home/unlock/
  pause/resume/reset; `grbl-stream` events; GRBL panel (port/baud/
  connect, status + MPos, stream via file dialog, progress, jog pad)
  opened from the Setup panel's Machine tab.  Safety: over-long lines
  rejected up front; Disconnect soft-resets a running job.  Gates:
  cargo check clean + tsc clean; desk items user-verified in-app;
  real-machine stream test deferred (tracked in active-task.md).
- **P5 — per-pass power ramp** (this commit): `pass_power_step_percent`
  on `LaserCutParameters` (default 0 = no ramp) — pass p cuts at
  `max(1, power_percent − p × step)`; leads and the pierce keep the
  base power; tab logic untouched; post engine untouched (it already
  renders mid-cut S changes).  Serde both directions; zod default;
  "Power step / pass (%)" field beside Passes + hint.  Tests:
  cam_generators_test 13b (3 passes × step 10 → 85/75/65, pierce +
  leads at 85, floor clamp at 1%) + lasergrbl_post_test 8 (golden
  S850 → S750 → S650 in order).  Gates: core:rebuild + test:core
  45/45 + tsc.

Docs: this log, CAM-Development.md (LaserGRBL integration section +
progress rows 19–21), IPC-Protocol.md (`pass_power_step_percent`,
`lasergrbl` built-in + seed, shell-side GRBL transport note).

### GRBL workspace with toolpath preview (feature/grbl)

Standalone **GRBL workspace** in the switcher (CAD/CAM/ISO Drawing
sibling): the GRBL machine panel embedded as a fixed left column
(CAM setup entry unchanged — both coexist) + a Three.js **toolpath
preview** with live progress and machine position.  Job sources: an
in-page open-file dialog and a CAM handoff ("Send to GRBL workspace"
on both laser panels — exports and jumps with the file loaded).

- **Pure G-code parser (Rust)** — `gcode_parser.rs` + `grbl_parse_file`
  command; filter parity with the sender so `move.line` maps 1:1 onto
  the stream progress counter; G0/G1/G2/G3 (I/J, full circles), G20/
  G91 scaling, G4 dwells, M3/M4/M5 laser state, N-prefixes + comments
  stripped, G92/R-arcs warn-and-skip.  The project's first Rust test
  module (7 tests incl. a golden fixture from a real export).
- **Preview** — pure THREE scene builders (`app/grbl/grblPreviewScene.ts`,
  self-contained viewport `GrblPreviewViewport.tsx` reusing the shared
  viewport helpers): bed grid + outline (machine settings or 430×430),
  dashed rapids, solid cuts, 0.01 mm arc tessellation, dwell pierce
  dots, executed-line highlight (new `--cad-toolpath-executed` token,
  all six themes), WCS crosshair from status reports; the camera
  frames the TOOLPATH bounds (exports can exceed the configured bed).
- **Load / Cycle Start split** — loading never sends; Cycle Start
  streams the loaded program (the laser workflow needs preview and
  origin zeroing between the two).
- **FluidNC v4.0.3 verified over serial traces** — WCO parsing
  (FluidNC reports the work-coordinate offset, not WPos: WPos =
  MPos − WCO), `ALARM:n` lines abort the job instead of fake-
  completing, Zero XY sends `$X` + `G92 X0 Y0` (one press, GRBL +
  FluidNC), mini command console, WCS/MCS DRO, alarm +
  outside-work-area hints (Home re-syncs a drifted MCS), panel
  scrolling.  `$20=0` and `G10 L20 P0` are rejected/no-op on FluidNC
  v4 — soft limits live in the board's config.yaml.

## 2026-09-10

### CAM Mill Engrave + Profile-button removal (cam/milling)

Binding decisions (user): **remove the Profile toolbar button** (2D
Contour is the V1 "profile finishing" op; the button was scaffolding)
and **new mill "engrave" op** — traces sketch profile geometry
ON-LINE (no offset, no leads) at a fixed depth below the sketch
plane, the milling twin of laser engrave.

- **Generator** (`engrave.{h,cpp}` + `impl/engrave_generate.inc`,
  registered in `cam_generators.cpp`): SketchProfileAttestation
  regions ONLY (mixed attestations rejected before the parallel
  profiles/sketches arrays are touched); EVERY profile traced in
  region order; per-region sketch frame + horizontal-plane guard;
  `cutZ = world_z(frame, {0,0}, −depth)`; exact arcs with chord
  fallback; standalone circles + circle holes synthesized as
  full-circle arcs; outer CCW / holes CW (all bases stored CCW, the
  hole flip makes the walk CW — the uniform-emission fix the tests
  caught); rapid-plunge-feed-rapid per loop; retract/cut/stock guards;
  depth ≤ 0 → "The engrave depth must be positive."
- **Serde** (`cam_types.h` + `basic_payloads_and_cam.inc` +
  `cam_from_payload.inc` + serialization.h): `EngraveParameters
  { depth_mm = 0.5 }` optional per-type block (absent key → defaults).
- **Gates**: cam_commands.inc create (:442) + update (:505) widened
  with `"engrave"`; session laser-machine guard mirror
  ("An engrave operation requires a milling machine setup"); the
  default-tool branch already resolves endmill_flat.
- **Tests** (`cam_engrave_test.cpp`, 12 tests): registry, rect + hole
  (11 moves, hole = one exact CW arc, laser off), standalone circle
  (CCW arc), depth validation, vertical-plane rejection, edge/empty
  input rejection, tool-axis guard, climb/conventional reversal +
  "mixed" warning, multi-profile region order (pinned dynamically —
  the sketch's profile vector is not creation-ordered), guards
  (raised-plane cutZ 9.5 pin + stock top/bottom warnings), broken
  profile attestation (refresh + generate degrade — the centroid-only
  corruption still clears the 0.7 threshold, so the test corrupts
  centroid AND area), payload round-trip. `cam_generators_test`
  registry gained the engrave-found assertion.
- **UI**: `camEngraveActions.ts` (sketch-selection trigger, no
  geometry references — core captures), `CamEngravePanel` (contour
  panel minus face/side/allowance; no stepdown — single pass),
  toolbar Engrave button enabled on setup + profile selection, i18n
  `cam.engrave.*`. **Profile removal ripple**: button + `onNotImplemented`
  + `cam.profile`/`cam.common.notImplemented` keys deleted; CamToolbar
  union loses "profile", gains "engrave" | "laserTestPattern" |
  "unknown"; `coreCamOperationTypeToUi` maps engrave and
  laser_test_pattern explicitly with `default: "unknown"` (kills the
  silent "Profile" fallback that mislabeled laser test-pattern ops);
  CamOperationPanel labels the three new kinds; App.tsx profile
  re-pick disarm condition widened with `"engrave"`.
- Gates: `core:build` clean (app closed), `test:core` 44/44 suites,
  `tsc --noEmit` clean.

### CAM Slot Milling: open-edge slots (cam/milling)

Binding design (user decisions): a picked STRAIGHT line edge is the
slot's **open side** — the tool cuts a tool-width groove from the
edge INTO the material, on the side of the adjacent horizontal top
face. Depth = `slot.depth_mm` below that face's Z; optional stepdown
multi-pass. Centerline/two-wall semantics, closed slots, and arc
edges are OUT. Selection-based input (no armed pick): the trigger
captures `selected_edge_ids`; Re-pick re-captures the current
selection.

- **Generator** (`slot.{h,cpp}` + `impl/slot_generate.inc`,
  registered in `cam_generators.cpp`): per resolved edge — live-edge
  re-open (drilling pattern), `GeomAbs_Line` guard, vertical guard,
  top-face find (`MapShapesAndAncestors` + steepest upward
  orientation-corrected normal ≥ `kMaxUpwardFaceTilt`), inward =
  face-COM probe stripped of the edge-parallel component, climb walk
  `W = (inward.y, −inward.x)` (material left; conventional flips),
  path = edge + tool radius × inward, `plan_stepdown_levels` from the
  stock top when stepdown set, CUT-major emission (each edge's levels
  contiguous: rapid-plunge-feed-rapid per pass). Retract guards
  ("below the face height" / "below the stock top"); non-positive
  depth → "The slot depth must be positive."
- **Edge resolution** (`cam_edge_reference_resolve.inc`): line
  witnesses now resolve (previously circle-only — the slot op is the
  first line-edge consumer). Endpoint proximity (0.5,
  orientation-agnostic pairing), length ratio (0.25), absolute
  direction dot (0.25); `kEdgeMaxEndpointDistance` = 5 mm. The circle
  path is untouched (drilling unaffected).
- **Serde** (`cam_types.h` + `basic_payloads_and_cam.inc` +
  `cam_from_payload.inc`): `SlotParameters { depth_mm = 5.0 }` as an
  optional per-type params block (the contour pattern — absent key
  falls back to struct defaults).
- **Tests** (`cam_slot_test.cpp`, 12 tests): registry, basic slot
  (4 moves, path y=3, plunge 600/feed 1200, laser off), climb/
  conventional walk flip + "mixed" warning, stepdown multipass
  (levels {8,6,5} — stock tops are CENTERED on the model bbox),
  multi-edge cut-major ordering, depth validation, full-circle rim
  rejected ("straight line edges"), bottom-face edge rejected
  ("horizontal face adjacent"), broken edge attestation (refresh AND
  generate degrade with "was not found"), retract guards, payload
  round-trip, material-side pin. `cam_generators_test` registry
  assertion flipped (slot registered).
- **UI**: `camSlotActions.ts` selection-based trigger +
  `CamSlotPanel` (edge rows + Re-pick, depth, clearable stepdown),
  toolbar button after Drill (open-slot glyph, gated on setup +
  selected edges), `CamToolbar`/`documentUiState`/`CamOperationPanel`/
  status-line unions, i18n `cam.slot.*` block. Zero driver/IPC
  changes — the existing `cam_capture_edge_reference` command and
  EdgeAttestation serde carry everything.
- Gates: `core:build` clean, `test:core` 43/43 suites, `tsc --noEmit`
  clean.

### CAM Adaptive Clearing: contour-parallel spiral (cam/milling)

Last milling-sprint milestone. v1 toolpath = concentric offset loops
(user decision — trochoidal deferred; `engagement_angle_deg` reserved
for the future upgrade).

- **Generator** (`adaptive_clearing.{h,cpp}` +
  `impl/adaptive_clearing_generate.inc`, registered in
  `cam_generators.cpp`): outer boundary inset by
  `rEff = radius + stock_allowance_mm`, then offset inward at
  `spacing = max(diameter × stepover%, 0.1)` until collapse (each loop
  validated against the family BASE: offset + sampling +
  self-intersection + min-distance probe; k=0 failure = hard error).
  Islands and floor bosses reuse the pocket's
  `classify_inner_wire`/`grow_avoidance_loop` paths and get their own
  outward-growing families. Climb-constant walks (outer CW, islands
  CCW — the contour direction rule); "conventional" flips both.
  Clipping: no segment enters a grown avoidance or the wall band;
  island loops additionally clip inside the CCW outer inset. Arc-aware
  (the grown corner quarter-discs leave notches machinable). Levels =
  the shared stepdown planner with island-top flush passes; retract,
  strategy, and direction warnings mirror the pocket.
- **Tests** (`adaptive_clearing_test.cpp`, 13 tests): registry,
  plain-box spiral (wall distances 3.2/6.2/9.2, CW climb pin, emission
  shape), stepover 100% (= diameter spacing), 0.1 mm min-spacing
  guard, island single-pass + corner-notch clip precision, island-top
  levels {15,14,12,10} + flush pass, centered boss (CCW climb pin),
  through-hole crossed, strategy/direction warnings, error paths,
  broken-island degradation (refresh + generate), retract guards,
  payload round-trip incl. engagement angle.
- **UI**: `camAdaptiveActions.ts` trigger + `CamAdaptivePanel` (pocket
  panel minus the zigzag field), toolbar button after Pocket
  (concentric-squares icon), i18n `cam.adaptive.*` block. The armed
  face/island pick is SHARED with the pocket (`kind` switches the
  toast copy). No new IPC or schema changes — the op type and params
  were already plumbed.
- Gates: `core:build` clean, `test:core` 42/42 suites, `tsc --noEmit`
  clean.

## 2026-09-08

### CAM pocket refinement: boss/hole classification + finishing contours (cam/milling)

Response to in-app feedback on 2D Pocket: a join boss on the pocket face
was avoided like a hole (wrong — the face's own inner wire was always
subtracted), the zigzag left linear scallops around round bosses, and
islands seemed to do nothing in single-pass mode.

- **Inner-wire boss/hole classification** (`pocket_2d_generate.inc`):
  each floor-face inner wire is probed via its adjacent walls
  (`TopExp::MapShapesAndAncestors` edge→face map, excluding the floor);
  any wall with centre of mass above the floor (`COM.z > faceZ + 0.1`)
  → the wire is a boss standing on the face → avoided (grown by the
  tool radius); all walls below/coplanar → an open hole through the
  floor → rows mill straight ACROSS it (clears the stock plug that
  would otherwise become a boss and block later drilling); no probe →
  conservative avoid.
- **Finishing contours**: after the rows at every level, closed climb
  contours around each active avoidance (CCW, as-is) and the outer
  inset wall (CW, reversed) clean the zigzag scallops and cut round
  walls with circular motion. Each contour segment is clipped against
  the other active avoidances (never itself), surviving pieces chain
  when endpoints touch and rapid-plunge-feed-rapid. Unconditional —
  also runs in single-pass mode.
- **Island single-pass hint**: the core warns when an island lies on a
  boss already owned by the pocket face (island only adds multi-pass
  flush levels); the UI shows `cam.pocket.islandSinglePassHint` beside
  the island list when islands exist without a stepdown.

Tests (pocket_2d_test, fail-before/pass-after where fixing a bug):
Test 2 rewritten — through-hole rows now CROSS the hole (segment
through the hole centre, unsplit at the grown boundary); 2b — boss
wire avoided + closed boss ring and outer-wall contours; 2c — boss +
hole mixed; 2d — single-pass island on a face boss warns; 3/4 —
island fixtures pinned the outer contour clipping against islands
(feed inside a grown near-wall island before the fix). Full gates:
`pnpm core:build` + `pnpm test:core` (40/40) + `tsc --noEmit` green;
user in-app verification pending before commit.

### 2D Contour operation: face + sketch input, exact arcs (cam/milling)

Third V1 milestone (§"3. 2D Contour" in CAM-Development.md): a
`contour_2d` generator following a single closed wire with the tool
center offset to one side.

- **Inputs, face wins**: a picked planar face (largest |signed area|
  outer wire, contoured at `faceZ − depth`) or selected sketch profiles
  (first boundary, `sketchZ − depth`); both → warning "uses the face".
  Create-time/update-time capture gates in `cam_commands.inc` widened
  from laser-only to `laser_cut || contour_2d`, so profile-based
  contour operations reuse the empty-region capture flow unchanged.
- **Exact arcs + polyline fallback**: wires are walked with
  `BRepTools_WireExplorer` + `BRepAdaptor_Curve::GetType()` —
  lines/circles become exact `BaseSegment`s (G2/G3 in every post),
  any other curve type falls back to chord-sampled polylines.  The
  laser wire builders (`build_base_segments_from_edges/_from_points`,
  `world_point`/`world_z`, `resolve_sketch_frame`, `kMaxCutPlaneTilt`)
  were hoisted from `laser_generate.cpp` into `cam_planning.h/.cpp`
  (charter: shared laser + face-milling helpers); the full laser suite
  is the hoist's behavioral pin.
- **Direction rule**: `reverse = (side=="inside") XOR
  (direction=="conventional")`, `d = conventional ? −r_eff : +r_eff`
  with `r_eff = tool_radius + stock_allowance_mm` — climb external =
  CCW, climb internal = CW (the pocket precedent).  `on_line` emits the
  base loop directly (no d=0 offset); allowance > 0 → warning + ignore.
  Guards: offset arc radius ≤ 0 → "tool does not fit inside the
  contour", `offset_loop_self_intersects` for tight inside offsets,
  retract-below-face/stock warnings.  Single pass only.
- **UI**: `camContourActions.ts` trigger (face witness capture or
  empty-region profile capture), `CamContourPanel` (input-kind-aware
  geometry row — face Re-pick vs profile scope dropdown + re-pick;
  side/depth/allowance/feedrate/plunge/spindle), contour face pick in
  App.tsx with mutual disarm across origin/WCS/pocket picks, Contour
  toolbar button (setup + face OR profiles), sidebar type label,
  `cam.contour.*` i18n block.  Zod `contourParametersSchema` is the
  single source of panel defaults.

Tests (`cad_core_contour_2d_test`, new suite, 17 cases): all four
side×direction combos pinned by exact corner sets + shoelace walk sign;
circle face pins exactly ONE FeedArcCCW/CW with radius + i/j
(center−start); left-handed sketch frame flips the sweep; ellipse edges
fall back to feeds with no arcs and every point outside the ellipse;
on-line + allowance warning; face-wins precedence; depth default;
empty-input and non-horizontal-face errors; multi-wire face ignores the
hole; params payload round-trip.  Gates: `pnpm core:build` +
`pnpm test:core` (41/41) + `tsc --noEmit` green; user in-app
verification pending before commit.

## 2026-09-05

### CAM milling UX: multi-pass face milling + stock-aware WCS picking (cam/milling)

Addresses the user's CAM workspace complaints — no negative Z, no pass
count, no snap on stock points, unpickable stock faces:

- **Multi-pass face milling** (`face_milling_generate.inc` +
  `cam_stock.h/.cpp`): with `stepdown_mm` set, passes plan from the
  STOCK TOP down to the face (first cut `stockTop − stepdown`, last
  level pinned to `faceZ`); unset/≤0 stepdown or unresolvable stock =
  the legacy single pass. Global zigzag row index across levels, 100-
  level cap + warning, new retract guard "below the stock top" for the
  multi-pass case (guard 1 "below the face height" unchanged).
- **WCS anchor model** (`cam_types.h` `WcsOrigin.anchor` /
  `stock_face`): `""` derived (legacy), `"face"` (TNP witness),
  `"stock_face"` (live stock extents), `"point"` (authoritative —
  fixes the refresh pass clobbering manual WCS X/Y/Z edits),
  `"stock_origin"`. Laser pointer offset applies only to non-`"point"`
  anchors. Serialization lenient — old docs load as derived.
- **Stock-face WCS picking** (`cam_commands.inc`): `cam_wcs_set_face`
  accepts `"stock:<face>"` ids (top/bottom/front/back/left/right) — no
  new IPC. Core resolves via `cam_stock::stock_face_center`, degrading
  to the stock origin with a warning.
- **Pick UX** (ViewportPanel / camSceneObjects / camOriginSnap /
  CamSetupPanel): the stock box mesh is face-tagged via
  `userData.stockFaceNames` (BoxGeometry group order 0-5 =
  right/left/front/back/top/bottom; cylinder side untagged) and feeds
  the WCS pick raycast. Routing: body face → TNP face anchor; stock
  intercept → stock-only snap (top AND bottom corners/midpoints,
  12 px) → `"point"`; no snap + named stock face → `"stock_face"`
  anchor; else bed-plane fallback (z = 0, 10 m guard). Both pick modes
  share snap markers and disarm each other. Setup panel X/Y/Z edits pin
  `"point"` only when actually edited (`wcsOriginDirty`). Stepdown is a
  clearable CamNumberField (empty = single pass).
- **Deviation (deliberate):** the plan listed a stock bottom-FACE
  CENTER snap candidate; it is not implemented (would need a new snap
  kind + i18n label — top face has no center either, and corners +
  edge midpoints cover the bottom face).

Tests (fail-before/pass-after): `cam_generators_test` 47-50
(multi-pass levels 21+20 for stock 23/face 20/step 2, no-stock single
pass, 100-level cap, retract-below-stock-top guard), `cam_refresh_test`
7-10 (point anchor survives refresh, stock_face resolves top/front,
degrades to stock origin, payload round-trip), `cam_commands_test`
stock_face round-trip through `cam_setup_update`. Full gates pending
user in-app verification before any commit.

## 2026-09-04

### Core build speedup: static cad_core_lib + parallel compile + parallel test runner (core-build-speedup)

Full core builds were slow for two structural reasons: all 35 full-core
test executables recompiled the entire `CAD_CORE_SOURCES` list (~57 TUs)
each (~2,100 TU compilations per clean build), and `cmake --build
--parallel 2` with serial in-project compilation (cmake injects
`CL_MPCount=1`) left a 12-core machine mostly idle.

- **Static library** — `native/cad-core/CMakeLists.txt` builds
  `cad_core_lib` (STATIC, `CAD_CORE_SOURCES`) once; the `cad_core` exe
  and all 35 full-core suites link it via a `polysmith_add_core_test()`
  helper (1 test TU + project reference per suite). The curated suites
  (`cam2d_test`, `sketch_profile_test`, `text_engine_test`) keep their
  deliberate source subsets. Clean rebuild: ~122 TU compiles instead of
  ~2,100.
- **Parallel compile** — `CMAKE_VS_GLOBALS` sets `UseMultiToolTask=true`
  + `EnforceProcessCountAcrossBuilds=true` (MSBuild 16.4+): one cl.exe
  per TU scheduled through MSBuild, total process count bounded by the
  `/m` value. Deliberately NOT `/MP` — it is inert under `cmake --build`
  (which injects `CL_MPCount=1`) and MTT disables it anyway; non-VS
  generators ignore the pair.
- **`scripts/build-core.mjs`** — `pnpm core:build` now runs this wrapper:
  jobs default to `os.cpus().length`, override with `CAD_CORE_JOBS`
  (memory valve for OCCT-heavy TUs). No `--target` (VS generator: `all`
  is not a solution project).
- **Parallel test runner** — `scripts/run-core-tests.mjs` runs suites
  concurrently (`CAD_CORE_TEST_JOBS`, default CPU count; `=1` restores
  serial order). Each suite gets a private temp dir exported as TMP/TEMP
  (Windows) / TMPDIR (POSIX) — several suites create fixed-name subdirs
  under `temp_directory_path()` and `remove_all` them on entry, so
  sharing the real temp root would race. Output is buffered per suite
  and printed on completion to avoid interleaving.

Measured on the dev machine (12 logical cores): clean `pnpm core:rebuild`
1m25s; `pnpm test:core` 38/38 green in ~1.7s wall (parallel), also green
in serial mode and on re-run; touching a protocol `.inc` recompiles the
owning TU and relinks dependents in ~4s (MSBuild tlog tracking unchanged).

### OCCT 8.0 deprecated containers → NCollection (core-build-speedup)

A clean-rebuild warning triage found 16 OCCT deprecation warnings, all
from our code (OCCT-library and planegcs warnings left alone): the
deprecated `TColgp_Array1OfPnt{,2d}` / `TColStd_Array1OfReal` /
`TColStd_Array1OfInteger` templates and the
`TopTools_IndexedDataMapOfShapeListOfShape` typedef.

- **Spline construction** (`feature_shape.cpp` via
  `sketch_wire_extrude.inc`, `spline_profile_occt.cpp`, `cam2d_test`
  fixture) now uses `NCollection_Array1<gp_Pnt|gp_Pnt2d|double|int>` —
  source-compatible (deprecated TCol types derive from
  NCollection_Array1) and accepted by OCCT 8.0's `Geom{,2d}_BSplineCurve`
  constructors.
- **Face-ancestor maps** (`export.cpp`, `stl_writer_test.cpp`) spell the
  underlying `NCollection_IndexedDataMap<TopoDS_Shape,
  NCollection_List<TopoDS_Shape>, TopTools_ShapeMapHasher>` accepted by
  `TopExp::MapShapesAndAncestors`.
- **CMakeLists.txt** drops the install-tree include dir
  (`third_party/occt8-install/inc`): it existed only for those deprecated
  TCol headers, which nothing includes anymore.

Verified: rebuild with zero warnings from our code; `pnpm test:core`
38/38 in parallel and serial modes.

### Milling M0 — 5-axis scaffolding + mill machine library (cam/milling)

First milestone of the CAM milling plan: the data model, toolpath IR,
posts, and machine definitions become 5-axis-ready up front, while every
generator stays 3-axis. No user-visible behavior change; the three new
machines are the only thing a user can notice.

- **Toolpath IR** — `ToolpathMove` gains optional `a/b/c` (degrees,
  absent = modal). Bounds/length/linearization deliberately ignore them
  until a rotary generator exists (commented in `toolpath_geometry.cpp`).
- **Machine definitions** — `MachineDefinition` gains
  `travel_x/y/z_mm` (0 = unset → UI falls back to `setup.machine_axes`),
  `kinematics` (`cartesian_3axis` | `rotary_table_a/b/c` | `head_table`
  | `table_table` | `head_head`), `axis_limits`, and
  `tool_change_position`. Parse is lenient both ways: old 8-field
  machine JSON files load with defaults, and new keys are always
  emitted. Validation covers the kinematics enum, axis letters, and
  min<=max.
- **Mill machine seeds (new slugs)** — GRBL CNC Router
  (`grbl-cnc-router`, 3_axis_mill, grbl), LinuxCNC Rotary 4-Axis
  (`linuxcnc-rotary-4axis`, 4_axis_mill, rotary_table_a, A 0–360),
  LinuxCNC 5-Axis Table-Table (`linuxcnc-5axis-table-table`,
  5_axis_mill, table_table, A −120–120 / C −360–360). Seeds never reuse
  an old slug — a stale user file shadows the seed by name and is never
  overwritten.
- **Post engine** — modal A/B/C words emitted on change only (mirrors
  Z); rapid and feed moves carry rotary words; `PostDefinition` gains
  `feed_inverse_time` + `inverse_time_word` (linuxcnc seed:
  `feed_inverse_time: true`) — a feed move carrying a rotary word prices
  F = feedrate / path length under G93, with G94 restored for plain
  3-axis moves. Toolpaths without rotary words never emit G93.
- **Per-op tool axis mode** — `CamOperationParameters.tool_axis_mode`
  (`"fixed_z"` today; `"3_plus_2"` / `"rotary_continuous"` reserved).
  A shared `milling::check_tool_axis_supported` guard rejects non-fixed
  modes with a clear error; face milling is the first consumer, every
  future generator calls it too.
- **Serialization** — protocol `.inc`s, TS types (`cam.ts`), and zod
  (`camSchema.ts`, `.default().passthrough()` pattern) carry the new
  fields; no IPC command/event changes.

Verified: `pnpm core:rebuild` green (new `cad_core_linuxcnc_post_test`
suite registered); `pnpm test:core` 39/39 (machine-library seeds +
round-trip + legacy-defaults + kinematics validation; new linuxcnc post
goldens — modal A words, no-G93-for-3-axis, inverse-time feed on the
rotary line, G94 restore; `tool_axis_mode` save/load round-trip; grbl
goldens unchanged); `tsc --noEmit` green.

## 2026-09-01

### Headless AI generation harness + DeepSeek cloud provider (feature/AI)

Test-driving the AI against local Ollama on CPU proved too slow (multi-minute
agent loops; scenarios killed mid-run), so two additions landed:

- **Headless harness** (`apps/desktop-ui/src/lib/ai/`):
  - `cadCoreHarness.ts` spawns the real `cad_core` binary with the
    `cad_core.rs` environment recipe (PATH DLL dirs, `CSF_OCCTResourcePath`,
    posts dir), id-correlated `send()` calls, latest document/viewport
    snapshots, stdin-close teardown.
  - `profileAssertions.ts` ports the C++ `profiles_match` oracle to the
    serialized `document_state` (complete region set, never presence).
    Empirically confirmed: full-circle regions serialize as
    `kind: "polygon"` with the circle id inside `line_ids` plus
    `source_circle_id` set; rectangle-with-hole keeps its 4-line boundary.
  - `runAiScenario.ts` runs the agent loop (prompt → envelope → validate →
    execute → bounded recovery → continue) reusing the in-app prompt
    builders, envelope parser and batch validation verbatim.
  - `cadCoreHarness.smoke.test.ts` (scripted, no model) and
    `aiSketchGeneration.integration.test.ts` (rectangle extrude — green on
    Ollama/gemma4:12b in 224 s; two-circle cut + slot scenarios pending
    verification), with 3-attempt flake retries and raw-envelope failure
    dumps. `pnpm test:ai` runs both.
  - `@types/node` added to desktop-ui devDependencies for the
    node-targeted harness code.
- **DeepSeek provider** — `AiConfig.provider` is now `"ollama" | "deepseek"`
  plus `apiKey` and `apiStyle` (`anthropic` | `openai`). `deepseekClient.ts`
  speaks both shapes of api.deepseek.com (`/anthropic/v1/messages` with
  x-api-key for `deepseek-v4-pro[1m]` — the same endpoint this repo's agent
  tooling uses — and `/chat/completions` with Bearer +
  `response_format: json_object` for `deepseek-chat`). Both endpoints were
  probed to echo permissive CORS headers, so the Tauri renderer calls them
  directly — no Rust proxy. `aiClient.ts` dispatches panel + harness;
  Settings gains provider / API key / API style fields; the integration
  suite switches providers via `AI_PROVIDER` / `AI_API_KEY` / `AI_MODEL` /
  `AI_BASE_URL` / `AI_API_STYLE`. Unit tests pin both wire formats
  (`deepseekClient.test.ts`, 6 tests).
- **Key storage** — per user requirement the DeepSeek key never enters the
  repo or the persisted app config. It lives in the user-owned
  `~/.polysmith` JSON file (`deepseek_api_key`), read by a new Rust command
  `read_ai_api_key` (`src-tauri/src/ai_key.rs`) for the app and directly by
  the node harness (env `AI_API_KEY` or the same file). The app config
  normalization forces `apiKey: ""` so stale configs can never carry a key;
  Settings shows a found/missing status instead of a key input.

## 2026-08-31

### AI assistant reliability pass — recovery loop, memory, auto-run, gemma4 fix (feature/AI)

First usability pass over the shipped AI assistant, driven by testing with
a local gemma4:12b on Ollama. All changes are UI-layer (`apps/desktop-ui`).

- **gemma4 thinking fix** — verified live: with thinking enabled, gemma4
  emits the envelope into `message.thinking` and returns an empty
  `content` field (`done_reason:"length"` after ~30 s). `requestOllamaChat`
  now sends `think: false` in the `/api/chat` body; accepted by both
  thinking-capable (gemma4) and non-thinking (gemma3) models on Ollama
  0.33+. The request also sets `num_ctx: 16384` — Ollama's 4096-token
  default truncated the growing prompt by the third agent step.
- **Prompt stop-short fix** — a replay of the real panel prompts against
  gemma4:12b showed the model stopping after `create_document` (or after
  the sketch start), reading the state-summary hint as its whole job. The
  system prompt now requires `create_document` + sketch start + requested
  geometry in one batch; the empty-document state summary was reworded to
  match. With both fixes the full rectangle→extrude flow completes in two
  batches on gemma4:12b (verified via prompt replay).
- **Face-extrude new_body guard** — in-app testing showed gemma choosing
  `extrude_face` with `mode: "new_body"` on a face of the existing body,
  which the core faithfully compiled as a second coincident solid
  ("seam / two bodies"). Headless repro against the real core confirmed
  the join path is clean (unify_same_domain merges the seam plane) — the
  artifact is the two-body new_body result, so the fix lives in the AI
  layer: the validator rejects `new_body` face extrudes of owned faces
  with a correction message, and the system prompt now requires
  `mode: "join"` + `target_body_id` for existing-body face extrudes.
  Prompt replay confirms the model emits join+target.
- **Error recovery loop** — a rejected or failed batch is fed back to the
  model as a compact recovery message (`formatAiCommandError`: zod issues
  mapped to `<path>: <message>` lines; core failures include the failed
  command label), bounded at 3 attempts per user turn. A fully executed
  batch resets the budget; recovery does not consume agent steps.
- **Multi-turn memory** — the panel replays prior raw user prompts and raw
  model envelopes (max 6 turns) as chat history; state summaries are never
  retained (stale-ID risk).
- **Envelope tolerance** — markdown-fenced JSON envelopes are stripped
  before parsing (small models emit fences despite `format:"json"`).
- **`previewBeforeRun` honored** — previously forced true in
  `normalizeAiConfig`; now a real setting with a Settings checkbox.
  Auto-run executes validated batches immediately through the same
  execute/continue/recovery machinery.
- **One-click enable** — enabling the AI assistant in Settings now
  auto-loads the Ollama model list (auto-selecting the first model).
  Default `maxAgentSteps` raised 5 → 8.
- **Tests** — new vitest suites: `aiCommandProtocol.test.ts` (envelope
  parsing + batch repair/deferral/construction-guard), `aiCadPrompt.test.ts`
  (prompt golden fragments), `ollamaClient.test.ts` (wire format pins
  `stream:false`/`format:"json"`/`think:false`). 23 tests, all green;
  tsc clean.
- Docs: `AI-CAD-Command-Language.md` envelope section extended (memory,
  recovery, auto-run, fence tolerance, `think:false`).

## 2026-08-29/30

### CAM usability rework — reference-sketch scope, profile re-pick, setup tree (cam/laser)

User-driven pass over the laser CAM workspace (commits `8eec847`,
`4aa9e67`, `a025e87`), each gated on the full test suite + tsc and
verified in-app by the user.

- **Reference sketch scope** — the 2D Cut panel gained a "Reference
  sketch" dropdown listing the document's sketches by name. New IPC
  `cam_operation_set_scope {op_id, kind, feature_id}` re-targets the
  operation at a sketch: the core captures fresh TNP-safe profile
  witnesses for every profile of that sketch into `machining_regions`
  (undo-covered, throws on unknown op/sketch, never half-retargets).
  `cam_operation_create` no longer errors `NO_PROFILE_SELECTION` for
  `laser_cut` — an empty-scope operation is created and filled in from
  the panel afterwards. The whole-sketch capture path was factored
  into `capture_profile_references_from_sketch()`.
- **Partial (per-profile) selection** — profile picking previously
  worked only on clicks in the profile *interior*; clicking a shape's
  outline did nothing in the CAM workspace. New
  `DocumentManager::select_sketch_profile_by_entity`: selects every
  profile whose boundary (`ordered_edge_ids` / `line_ids` /
  `boundary_edges` / `source_circle_id`) includes the clicked entity;
  shared edges select both regions, construction entities throw. The
  `select_sketch_profile` payload gained an `entity_id` variant. The
  re-select gesture now captures from the explicit profile ids only
  (`capture_profile_references_from_profile_ids`) — an emptied
  selection errors instead of silently falling back to the whole
  sketch.
- **Setup tree** — the CAM sidebar was a flat setup row list with
  operations in a separate flat section, and only the first setup was
  editable (the summary partition hardwired to `setups[0]`); there was
  no delete at all. The sidebar is now a tree: each setup is a row
  (caret, name, machine type, always-visible Edit, Delete) with its
  operations nested underneath, grouped by `op.setup_id` (legacy ops
  with an empty `setup_id` join the first setup). `CamSetupSummaryPanel`
  deleted. New `cam_setup_delete` command deletes the setup and its
  operations (legacy ops die with the first setup) in one undo step.
  "New setup" opens the setup panel immediately on the new setup and
  names it uniquely (no more duplicate "Setup 3").
- **Post-processor fixes** — a stale seeded post file predating
  `laser_footer_lines` made laser exports silently fall back to the
  milling footer, emitting a duplicate `M5` and a `G0 Z{safety_z}`
  lift a gantry laser may not have the axis for. Stale posts now reuse
  the generic footer minus the safety-Z line (posts that want a laser
  Z move declare the key), and the pre-footer laser/spindle off is
  skipped when the footer already starts with the same line.

## 2026-08-26

### Radial & arc dimension rendering + free 2D label placement (feature/sketch)

User report: arc dimensions sat at a fixed position, looked like "a very
ugly line", and only the value text moved, horizontally. SK6 had shipped
the dimension *values* (diameter conversion, arc-length measurement,
arc-angle update dispatch) but touched no viewport rendering file. Four
independent defects, all confirmed in the code:

- **The core emitters ignored the stored label.** `label_x/label_y` was
  honored by the linear, angle and polygon emitters but hardcoded away by
  `circle_radius`, `arc_radius` and `arc_length`. The drag updated a UI
  cache so it looked live, then the post-drag `get_viewport_state`
  refetch re-emitted the default and the label snapped back.
- **The leader was a bare degenerate segment.** The radius branch of
  `buildSketchDimensionGeometry` was a single `addSegment(anchorEnd,
  anchorStart)` with no arrowhead and no leader reaching the text
  (`labelPos` was computed and unused). For a circle that drew a
  horizontal chord straight through it with the text floating 8 mm to the
  side; for an arc, centre→arc with the text sitting on the line.
- **The drag was pinned** to a ring at `radius + 4`, so the text could be
  swung around the circle but never pushed away from it; `arc_radius`
  additionally fell through to the axis-constrained linear path.
- **Two dropped-event bugs.** The core emitted `kind:"arc_length"` while
  the zod viewport enum omitted it, so `parseCoreMessage` threw and
  `useCadCoreEventBridge` discarded the *entire* `viewport_state` event —
  the viewport stopped updating whenever an arc-length dim existed.
  Separately `documentStateSchema` omitted `arc_angle`, discarding every
  `document_state` event. `arc_angle` also had no viewport emitter at
  all, so it was invisible.

Fix: new `sketch_radial_dimension_primitives.inc` with emitters for arc
radius / arc length / arc angle plus a rewritten circle radius/diameter
emitter, all resolving the stored label. No new IPC fields — the radial
kinds reuse the existing `arc_center` / `arc_radius` / `arc_start_angle` /
`arc_end_angle` / `arc_ccw` fields, and `anchor_end` carries a rim point a
quarter turn from the contact so the renderer can recover an in-plane
direction (centre, contact and label are collinear, so there is no cross
product available). The landing under the text is derived in the renderer
rather than emitted: it is presentational, and a second implementation of
it would be one more thing for the drag preview and the re-emitted
geometry to disagree about. The two mirrored preview projections
(`shiftedCircleRadiusDimension` / `projectedCircleRadiusDimension`) were
collapsed into shared helpers that mirror the C++ math and constants
(`kLeaderJog` 4.0, `kArcLengthMinGap` 6.0, angle clamp [6, 500]), since
drift between them is exactly what makes a label jump on release. Label
re-gluing on value edits was extended to the radial kinds, anchored on
the circle/arc centre.

Suite: `dimension_completion` grew from 3 to 9 cases — label honored,
diameter through-centre tips, arc-radius contact clamped into the sweep
(both boundary signs plus the far boundary), arc-length extension radius
clamped on both sides, arc-angle emitting at all, and a
label-on-the-centre NaN guard. All 28 suites green, tsc clean,
user-verified in-app.

### Radial dimension follow-up (polygon + draft readouts)

User follow-up on the radial-dimension fix:

- **`polygon_radius` joined the free-2D radial leaders.**
  `make_polygon_radius_dimension_primitive` rides the shared
  `compute_radial_leader`; the old emitter projected the stored label
  onto a hardcoded `(0,1)` normal, so only the Y component of a drag
  ever survived. While testing, a pre-existing emitter bug surfaced and
  was fixed: `find_if` matched an entity's AUTO dimension first and the
  `!is_auto` guard then suppressed the explicit one — polygons and
  circles carry both, so the explicitly added dimension never rendered.
  The circle and polygon lookups now skip auto dimensions in the
  predicate.
- **Circle draft-diameter preview reworked** to the new field convention.
  It still emitted the old left/right-rim anchors without `arc_center`,
  which under the new renderer drew the leader across the whole circle
  from the far rim.
- **Arc draft preview gained a chord-length readout.** While placing the
  second point of a three-point arc, the draft now shows the dimension
  between the two end vertices (the readout that predated the arc tool
  rework). Radius draft readouts stay out deliberately — Fusion doesn't
  draw one either.
- `dimension_completion` grew to 10 cases. All 28 suites green, tsc
  clean.

### Extrude thin-wall regression — intersecting arcs (user-reported)

Two intersecting arcs enclosed by two lines extruded with part of an
arc as a thin wall (the geometry of `res/part.json`). Root cause: the
face walk assigned the arrangement's EXTERIOR cycle (area ~14372,
larger than the lobe itself) as the lobe's inner loop — the exterior's
probe point lies exactly on the lobe's own boundary and the ray-cast
rounded it onto the inside. The bogus hole cut the extruded lobe face
down to a thin sliver.

Fix: `exact_point_on_polygon_boundary` guard in the hole-assignment
loop of `sketch_profile_exact.inc` — a probe ON a candidate's boundary
is the exterior twin of that region, never a hole of it.

Tests: new suite `intersecting_arcs_extrude` (the exact part.json
geometry, full region set + no-hole assertion; fails pre-fix with hole
area 14372.5). One expectation correction in `multi_profile_extrude`:
the corner-touch new_body case now expects two solids inside the single
body entry — the old "one solid" was the spurious hole destroying the
first prism; two prisms touching along one edge legitimately stay two
solids (OCCT probe confirmed). All 29 suites green, tsc clean,
user-verified in-app.

## 2026-08-24

### Sketch toolset finalization — SK4..SK7 (feature/sketch)

- **SK4 editing tools** — `extend_sketch_entity` (line/arc extension to
  the nearest intersection, H/V preserved, arc angle dims flip to driven),
  `offset_sketch_entity` (signed single-entity offset via the creation
  constructors, construction/generated rejection), `transform_sketch_entities`
  (translate/rotate/uniform-scale + exploded copy mode with fresh ids;
  `move_sketch_entities` became a rigid wrapper), `create_linear_array` /
  `create_circular_array` (direct-commit exploded copies, one undo step —
  the pending-preview workflow is deferred). Suites: extend / offset /
  transform / array (22 cases total).
- **SK5 circle creation modes** — `add_sketch_circle` gained
  two_point / three_point / tangent_two_lines / tangent_three_lines
  (wrapper-side resolution to center+radius, bisector/incenter math),
  plus circle-slave `tangent_circle_line` relations enforced in the
  refresh pipeline (radius = min distance from the fixed center to the
  defining lines). Follow-ups: bisector absolute-projection fix
  (negative projections picked the wrong wedge) and the face-walk
  interior-tangent-node fix (enclosed region between a closed polygon
  and an inscribed tangent circle — `has_line_continuation` gate +
  straight-continuation override). Suite: circle_modes.
- **SK6 dimension completion** — diameter display via `display_as` on
  circle radius dims (STORED value stays the radius; the D/2 conversion
  lives at the IPC boundary — payload emits D, parser stores D/2, the
  numeric update halves, mirroring the expression path); arc length
  (`arc_length` kind: creation, update branch deriving sweep = L/r,
  driven re-measure, "L" viewport label); arc angle update dispatch
  branch. Dimension-tool dropdown modes radius/diameter/arc-length.
  Suite: dimension_completion.
- **SK7 control-point B-spline** — `SketchSpline` (poles = regular
  movable vertices, degree = min(3, n-1), clamped open-uniform knots),
  shared `spline_math.h` de Boor evaluation across the profile walk /
  viewport / draft preview / wire builder. Profile engine
  `ExactCurve::kSpline`: exact tangent/point/area, OCCT intersections
  via `spline_profile_occt.cpp` (separate TU so the walk stays
  OCCT-header-free), touch records, dangling-drop, boundary edges
  carrying the poles; extrude emits the exact `Geom_BSplineCurve`
  trimmed to the walked sub-span. Full lifecycle (IPC, whitelist,
  schemas, AI schemas, save/load incl. spline boundary edges inside
  extruded features, delete, trim/extend/offset rejection). UI: toolbar
  tool + icon + i18n; click-to-place draft with the REAL B-spline
  preview (TS de Boor) + control polygon; double-click / Enter /
  tool-switch commit, Escape cancel; rubber segment follows the cursor.
  Suite: spline (12 cases incl. complete-set region profiles and the
  closed-spline region + extrude).
- **Follow-up fixes (user-reported)** — rubber preview absent (the
  pointer-move preview path bailed on a null line-draft start; the
  spline now bypasses the gate); missing extrusion surface (part.json
  showed a 0.714 mm gap between the closing segment and the spline's
  end pole — an open region, correctly detected); closed-spline
  regions + the draft close gesture (click near the first pole, within
  the sketch snap distance, appends it as the final pole and commits).
- **Environment fixes** — OCCT's in-tree build dir (occt8-build/inc)
  lacks the deprecated TColStd/TColgp array templates (install-tree inc
  dir added to cad-core CMake); the vendored
  `Geom2dAPI_InterCurveCurve` has no parameter accessor (spline-side
  params re-derived via point projection; tangent overlaps processed
  via `Segment()` endpoints).

## 2026-08-22

### IGES import + export (feature/iges)

`import_iges { file_path }` and `export_document_iges { file_path }`
extend the STEP import work to the IGES format. Import mirrors the
`step_import` feature exactly (`iges_import` kind, parse-once,
self-contained B-rep snapshot in `part.json`, mm conversion via the
same `xstep.cascade.unit` static, source units read from the global
section, parse-before-mutate). Export is new: `IGESControl_Writer` in
**BRep mode** (`write.iges.brep.mode = 1` — the default Faces mode
exports surfaces only and the file would re-import without solids;
the static must be set AFTER `IGESControl_Controller::Init()`, whose
first call registers it with the Faces default).

- **Faces-only files sew into solids** (user-reported: a real
  surface-model IGES imported with 0 solids, silently gating off all
  booleans): when the transfer yields no solids, the faces are sewn
  (`BRepBuilderAPI_Sewing` at 1e-6, retried at 1e-4 for gap-tolerance
  files) and closed shells become solids — the mesh converter's
  sew→make-solid loop, minus the facet merge. **Orientation is
  normalized per solid** (IGES face orientations are frequently
  inconsistent — a sewn solid can come out inverted with negative
  volume, which breaks booleans; verified on a real user file that
  sewed to 4 inverted solids).
- **Tests**: new `cad_core_iges_import_export_test` (13 cases)
  mirroring the STEP suite plus the two real-world cases: box import,
  INCH-unit file (written via `write.iges.unit`), multi-solid single
  body, downstream cut extrude, cylinder, serialization round-trip
  incl. `include_opaque` gating, undo/redo, missing/garbage file
  parse-before-mutate, **export re-import round-trip** (IGES has no
  magic header, so re-importing the exported file and checking
  geometry is the strongest export assertion), source-file deletion,
  **Faces-mode file sews into a boolean-capable solid**,
  **inverted-faces file reoriented to positive volume**. The suite
  also accepts `probe <path>` to dump any file's transfer counts.
  All 15 C++ suites green.
- **UI**: File menu → "Import IGES..." / "Export IGES..."
  (`.iges`/`.igs`); `iges_import` registered in both `BODY_KINDS`
  sets from the start (the step_import lesson); `document_exported`
  `format` enum gains `"iges"`.
- v1 limitations: assembly structure/names/colors not read; faces
  that do not sew into solids (open shells) import and render but
  solid-only modifiers no-op on them. IGES export writes one file per
  document with every body as an MSBO (186) solid.

### STEP file import (feature/step)

New command `import_step { file_path }` reads an ISO-10303-21 STEP file
into a non-parametric `step_import` body feature — imported parts can
be referenced (sketch-on-face, booleans, CAM face references) and
modified by downstream parametric features, but carry no editable
history of their own.

- **Reader** (`core/geometry/step_import_helpers.{h,cpp}`):
  `read_step_file` uses the standard `STEPControl_Reader` (no CAF, no
  new OCCT libs — `TKDESTEP`/`TKXCAF` were already linked). Units are
  converted to mm on read via the `xstep.cascade.unit` static; the
  file's original unit name is reported through `reader.FileUnits`.
  Multi-root files (assemblies with several solids) come back as ONE
  compound via `OneShape()`. The shape is meshed immediately
  (`BRepMesh_IncrementalMesh` 0.1/0.5 — same deflections as
  `mesh_import_helpers`) so viewport/export see triangulations.
  Throws on missing/garbage files BEFORE any document mutation
  (the DXF import's parse-before-mutate guarantee).
- **Self-contained snapshot storage**: the file is parsed once at
  import time. The translated shape is kept as a live `TopoDS_Shape`
  handle in `StepImportFeatureParameters` (cheap refcounted copies on
  undo-stack pushes), and a B-rep snapshot (`BRepTools::Write`, the
  `serialized_shape` pattern shared with `mesh_to_body`/`body_copy`)
  is persisted into `part.json` gated by `include_opaque` — event
  payloads strip it, saves keep it. After a load the handle is null
  and the body compiler falls back to `deserialize_shape_snapshot`.
  The source path is provenance only: moving or deleting the .step
  never breaks the part (no `dependency_broken` machinery — unlike
  `mesh_import`, which re-reads from disk on every compile).
- **Compile integration** (`core/geometry/impl/`): a `step_import`
  block in `compile_bodies_modifier_replay.inc` inserts the shape into
  `body_shapes` directly (the `continue` keeps multi-solid compounds
  away from the generic fuse path), and
  `compile_bodies_mesh_requirement.inc` forces the native mesh path so
  imported bodies tessellate into viewport mesh primitives (they have
  no legacy primitive renderer). One body per feature —
  `CompiledBody.id == feature_id` is preserved, so multi-solid files
  stay a single body (no per-solid explosion in v1).
- **Downstream ops**: imported STEP shapes are real solids, so
  fillet/chamfer/shell/hole/boolean guards pass on them (unlike STL
  mesh compounds). Export (`collect_export_shapes`) and face/edge
  picking work with no changes — the existing face/edge witness
  system (TNP attestation) covers references to imported topology.
- **UI**: File menu → "Import STEP..." mirrors the DXF import chain
  (`pickImportStepPath`, `makeImportStepCommand`, `useCadCore.importStep`,
  i18n `header.importStep` / `dialogs.importStepTitle`, reuses
  `dialogs.stepFileType`). No Tauri/Rust changes (dialogs are
  frontend `tauri-plugin-dialog` calls).
- **Tests**: new `cad_core_step_import_test` suite (11 cases):
  box import (kind/body/faces/bounds/volume/viewport emission), a
  hand-assembled minimal AP203 fixture in INCHES (external-syntax +
  `CONVERSION_BASED_UNIT` handling, 25.4 mm conversion asserted),
  multi-solid compound stays one body, downstream cut extrude through
  the real `DocumentManager` path, curved-face import (cylinder;
  volume exact — BndLib inflates seam-split cylinder bounds by ~0.5%
  of the radius, a known bounds quirk, not a geometry defect),
  serialization round-trip incl. `include_opaque` gating, undo/redo,
  missing/garbage file errors (document untouched), re-export header,
  source-file deletion after import. All 14 suites green via
  `pnpm test:core`.
- **Same-bug audit (user-requested)**: the no-solids situation the
  IGES import hit was checked across the other imports. (1) STEP
  import now sews shells-only files the same way (shared
  `sew_faces_to_solids` in `core/geometry/import_sew_helpers`).
  (2) `convert_mesh_to_body` (STL conversion) did NOT normalize
  orientation — inverted STL winding produced negative-volume solids,
  breaking booleans; it now reverses per solid like the imports.
  (3) `mesh_import` itself stays a triangle mesh by design with the
  explicit "Convert to solid" action — no change. Regression tests:
  step_import test 12 (shells-only file sews + boolean cut),
  stl_import test 19 (inverted-winding STL converts to a
  positive-volume solid).
- v1 limitations: assembly structure, names, colors and layers are
  NOT read (plain `STEPControl_Reader`; `STEPCAFControl_Reader` is the
  follow-up if needed); faces that do not sew into solids (open
  shells) import and render, but solid-only modifiers no-op on them;
  parts are oriented as written (no Z-up conversion); B-rep snapshots
  grow `part.json` for large parts (same cost class as existing
  snapshots).

## 2026-08-21

### Arc recovery in face projections (feature/projection-arcs)

User-reported: projecting the top face of a rounded-rect extrude with
filleted corners and a through-hole produced 72 straight segments
(fillet arcs became chords, the hole circle a 64-segment polyline)
instead of exact `SketchArc`/`SketchCircle`. Pre-existing v1 behavior:
the face-projection pipeline discarded curve identity in
`sample_wire_loop`.

- **Curve identity through the outline**: `FaceOutline` gains
  `polygon_segment_arcs` / `inner_segment_arcs` (parallel to the corner
  lists; nullopt = line, set = `FaceOutlineArc` {start/end/center/axis/
  radius/mid}). New `walk_wire_loop` emits one corner per ordered edge
  and classifies `GeomAbs_Circle` partial edges as arcs (other curves
  fall back to the old endpoint chord); `circle_from_wire` now accepts
  seam-split circular wires (all edges circular, shared
  center/axis/radius, combined parameter span 2π) so hole circles and
  seam-split fillets become exact circles/arcs. `merge_outline_loop` is
  arc-aware (a corner adjacent to an arc never collapses) and
  Douglas-Peucker gains a `must_keep` mask so arc junctions survive
  decimation.
- **Emission** (`project_face_into_sketch` polygon branch): per-segment
  dispatch — lines as before, parallel-plane circular edges as
  `add_sketch_arc` (ccw derived from the sketch-local arc midpoint —
  orientation-proof against wire reversals), non-parallel circular
  edges fall back to a chord, and circular through-holes emit one
  `SketchCircle` each. `generated_arc_ids`/`generated_circle_ids`
  recorded; projected arc endpoints + centers and circle centers are
  fixed (the fix loops run BEFORE the projection record is moved into
  the projections list — a moved-from record has empty id vectors; the
  same move-order bug was fixed in the edge path, whose arcs were
  previously left unfixed).
- **Re-derivation** (`refresh_sketch_projections` face branch): count
  validation now covers lines + arcs + circles and the patch loops
  consume ids in emission order, patching arcs via `patch_sketch_arc`
  with the same parallelism predicate — fillet-radius edits move the
  projected arcs live; shape changes degrade to the existing
  dependency_broken "Re-project to update" contract.
- tests: new `cad_core_face_projection_arc_test` (3 cases — the exact
  user scenario: entity counts 4 lines / ≥4 arcs (seam splits allowed)
  / 1 circle, radii preserved, all projected vertices fixed, profile
  completeness, fillet-edit re-derivation, save/load round trip). All
  14 C++ suites green.
- Out of scope (documented): mesh-body section/silhouette post-hoc arc
  fitting (planar-faceted inputs only); ellipses remain chord fallbacks.
- FIXED (user-reported "!" alarm on a converted-mesh face projection
  after reload): Douglas-Peucker decimation drops corners while the
  parallel segment-arc lists kept their pre-simplify lengths, so the
  count validation in `refresh_sketch_projections` compared the record
  against a stale (longer) expected count and flagged "Projected face
  vertex count changed" on every reload even though the body never
  changed. `simplify_outline_polyline` now returns the kept indices and
  `outline_from_face` subsets the segment-arc lists in lockstep (arc
  entries stay aligned because arc-junction corners are must-keep).
  Verified against the user's saved document (910-line projection loads
  healthy). A regression test for the synthetic mesh-with-hole case is
  disabled in `face_projection_arc_test.cpp` — converting that mesh
  crashes in the test harness (pre-existing, tracked separately).

## 2026-08-21

### Stale selection/highlight fixes (feature/highlight)

User-reported (pre-dates the text feature): after tool cancel/confirm
and extrude/sketch-exit, sketch entities, points, profile fills, and
3D faces/edges stayed highlighted when they should not.

- **Central selection prune**: new `DocumentManager::prune_document_selection()`
  runs at the top of `bump_geometry_revision()` — builds the live
  sketch-id set (entities, endpoints, vertices, dimensions, fillets,
  texts, profiles, projected points) across every sketch feature and
  erases orphaned ids from all singular + plural `selected_sketch_*`
  fields (incl. `selected_sketch_text_id`), re-deriving the singular id
  from the pruned plural list. Pure id-set membership, no body
  compilation. Covers trim-as-delete, deleted dimensions/fillets/texts,
  fabricated dim ids, zero-length cleanup, and load (the load path
  already bumps). Undo/redo untouched — snapshots are pruned at push
  time and fillet-Cancel depends on restoring `selected_edge_ids`.
- **Per-mutator clears**: `extrude_profiles`/`extrude_open_entities`/
  `extrude_face` clear plural sketch selections + all 3D selections
  (the primary symptom: the finished sketch's profile fill stayed lit);
  `finish_sketch` and `start_sketch_on_face` clear 3D edge/vertex/face
  selections; `confirm_fillet`/`confirm_chamfer` clear
  `selected_edge_ids` (the pending session highlights its edges);
  `delete_feature` clears face/edge/vertex selections owned by the
  deleted feature (owner-prefix match); `clear_selection` now also
  clears `selected_sketch_text_id`.
- **UI visual-state fixes**: new `clearTrimHighlights` helper (extracted
  from `trimPointerMove`) clears the trim red overlay on Escape
  (`cancelActiveSketchDraft`), tool switch, and deterministically
  before each trim click (failed/no-op trims no longer leave the
  overlay); Escape also clears sketch-profile hover;
  `handlePointerLeave` clears body hover unconditionally (project-tool
  hover could stick across sketch sessions); the scene build key now
  includes `isSelected` for boxes/cylinders/polygon-extrudes/meshes and
  reference planes, so body/reference selection changes rebuild and
  repaint (previously the rebuild was skipped and stale maps kept the
  old highlight).
- tests: new `cad_core_selection_test` suite (11 cases: extrude/finish
  clears, fillet/chamfer confirm clears, trim-as-delete prune, deleted
  dimension prune, fabricated dim id lifecycle, delete_feature owner
  clears, clear_selection text, load prune with live-selection
  survival, negative control). All 12 C++ suites green; tsc clean;
  vitest 4 files / 35 tests green.

## 2026-08-20

### Sketch text on path (Fusion "Text on Path")

- `SketchText.path_entity_id` (reserved in the text commit) is now
  live: the expansion resolves it against the sketch's user lines/arcs
  (generated glyph segments can never be paths) and hands the engine a
  `TextPath` (line or arc descriptor). The engine places each glyph at
  its advance distance along the curve, rotated to the tangent, with
  `path_offset` (mm) shifting the baseline perpendicular and multi-line
  stacking one line-height to the right of travel; `h_align` aligns
  along the curve (start/center/end), `angle_deg`/`v_align`/anchor are
  ignored in path mode. The path geometry is re-read every recompute,
  so dragging the path entity moves the text with it; a missing path
  degrades to `render_error` (no geometry, no crash) and recovers when
  a real path is bound. Text longer than the curve overflows past the
  end (fit-to-path is a later polish).
- IPC: `add_sketch_text` / `update_sketch_text` accept
  `path_entity_id` (absent = keep, null = clear, string = bind) and
  `path_offset`.
- UI: the Text panel gains a Path section — Pick path (arms the picker;
  the next viewport click on a line/arc binds it), Clear, bound-path
  status, and an Offset (mm) input; angle and v-align disable while a
  path is bound (tooltips explain why).
- tests: engine suite +4 (vertical line rotates 90°, arc path hugs the
  circle, offset is an exact 10 mm perpendicular shift, center aligns
  on the curve midpoint); text suite +3 (line-path region completeness
  via profiles_match, arc-path radius bounds, bind/missing/recover
  lifecycle). All 11 suites green; tsc clean.
- FIXED (user-reported "can't pick a curve"): two stacked bugs, found
  with Logs-panel diagnostics after the first round went to toasts
  instead of the log (addMessage → messages, addLogEntry → Logs panel).
  (1) `makeUpdateSketchTextCommand` whitelisted patch keys and silently
  dropped `path_entity_id` / `path_offset` — path binds reached the
  core as empty patches, so the core re-expanded (looking like it
  worked) with the glyphs staying flat; the hook's spread elements
  skip TS excess-property checks, so tsc could not catch it. Builder
  now forwards both fields (string = bind, null = clear); pinned by a
  vitest regression (`sketchCommands.test.ts`, 3 cases on the wire
  format). (2) Snap resolving clicks to endpoints/midpoints: the picker
  now resolves the curve from the entity hit, the snapped vertex's
  geometry owners, or a 5 mm proximity search at the snapped position,
  and swallows invalid picks while armed. Bind success shows a
  "Path bound: <entity>" toast; the panel's Path row shows the bound
  entity id. User-verified working (glyphs ride the curve, offset
  shifts, Clear unbinds).

## 2026-08-19

### Sketch Text tool (Fusion-style parametric text)

- added a first-class **sketch text entity**: `SketchText` records
  (`sketch_parameters.texts[]` — string, font_path, height, angle,
  anchor, h/v alignment, char spacing, reserved `path_entity_id` /
  `path_offset` for text-on-path) expand into ordinary sketch lines on
  every recompute (`refresh_sketch_texts` at the top of
  `refresh_sketch_derived_state`). Generated lines carry deterministic
  ids `line-text-<id>-c<contour>-s<seg>` / `vertex-text-...` (outside
  the user id counters), `generated_by = "text:<id>"`, no constraints,
  always-fixed vertices (re-asserted after the flag sync) → glyph
  contours flow through profile detection, extrude, viewport, and
  STEP/STL export with zero downstream changes.
- new `TextEngine` (`core/text_engine.{h,cpp}`) wraps OCCT's
  `Font_BRepFont`/`Font_FTFont` (TKService + TKV3d added to the
  `occt_iface` link list; FreeType is linked statically). Glyph faces →
  wires → edges are classified (line/circle/B-Spline) and
  chordal-tessellated with tolerance `clamp(h/200, 0.01, 0.2)` mm;
  layout mirrors `Font_TextFormatter` math (`AdvanceX` kerning,
  `LineSpacing` for `\n`, bounds → H/V alignment, 2D angle rotation).
  Default font = the bundled path when present
  (`POLYSMITH_TEXT_FONT_PATH` env / repo-relative Liberation Sans),
  otherwise the OCCT font-manager fallback (system font — deterministic
  per machine); the embedded DejaVu WOFF is a last resort and needs a
  zlib-enabled FreeType build, which the vendored one is not.
- IPC: `add_sketch_text` / `update_sketch_text` (partial patch merge) /
  `delete_sketch_text`; undo follows the fillet precedent (per-command
  entries, UI debounce, Escape → delete). Text records and
  `generated_by` round-trip through save/load; `texts` absent on older
  saves → empty.
- generated-entity guards: update/trim/move/dimension/constraint/anchor
  commands reject glyph lines (`require_user_line` /
  `ensure_user_editable_entity`); `delete_sketch_selection` maps a
  pure-glyph selection to deleting the owning text (Fusion-style);
  generated lines report fully constrained in the DOF counter (fixed
  endpoints) so glyphs render in the fixed color.
- **TNP**: the id set is stable across height/angle/anchor/alignment/
  spacing edits (OCCT renders at fixed 72 pt and scales linearly, so
  the tessellation is scale-invariant). `find_equivalent_profile` now
  matches text-generated regions by **exact id-set equality** — the
  contour indices are reused across strings, so the existing
  containment fallback would have matched "O" to "A" (both use `c0`);
  exact-set matching re-snapshots extrudes on geometric edits and
  degrades them (`dependency_broken` + warning) on string/font edits.
  Extruding deactivates the sketch, so text edits require re-entering
  the sketch first (standard sketch behavior).
- UI: Text tool in the sketch toolbar (no hotkey — T is Trim's), click
  to place → floating `SketchTextPanel` (multi-line textarea, height /
  angle / spacing, H/V alignment segmented controls, font dropdown =
  default + user `.ttf` via the Tauri dialog plugin) with 250 ms
  debounced `update_sketch_text` live preview; Enter confirms, Escape
  deletes; clicking a glyph segment in Select mode reopens the panel
  for its owning text. `generated_by` threaded through viewport
  primitives so glyph lines are excluded from hover/selection.
- tests: new `cad_core_text_engine_test` (layout/determinism/tolerance/
  multi-line/spacing/angle/alignment/font-failure) and
  `cad_core_text_test` (14 cases: complete region sets for "O"/"AB"/
  multi-line via `profiles_match`, re-expansion stability, height-edit
  id stability + exact 1.5× scaling, string-edit id change, guard
  matrix, extrude-from-text ring prism with through-hole,
  delete-via-selection, save/load zero-drift round trip, TNP
  break-vs-survive matrix, undo, degenerate strings, 500-char cap).
  All 11 suites green via `pnpm test:core`; the lightweight
  `cad_core_sketch_profile_test` links a stub TextEngine
  (`tests/text_engine_stub.cpp`) so it stays OCCT-free.
- docs: `Text-Tool-Implementation-Plan` rewritten (design + TNP
  contract), new `Emboss-Deboss-Design` (emboss = normal text profile
  → exact-wire prism → fuse/cut via the existing body-compiler
  machinery; curved faces via normal projection as a follow-up).

### DXF import/export (libdxfrw)

- added `import_dxf { file_path, plane_id? }` — parses the file with the vendored libdxfrw (`src/dxf/dxf_import.cpp`, `DxfReadInterface`) and creates a NEW sketch feature on `ref-plane-xy` (or the given reference plane) filled with the imported 2D geometry, then activates it (select tool). The parse runs BEFORE any document mutation, so a bad file leaves the document untouched (error event); one undo entry covers the whole import.
- entity mapping: LINE → line, CIRCLE → circle, ARC → arc (libdxfrw stores angles in radians; equal start/end angles = full circle), LWPOLYLINE/POLYLINE → per-vertex segments with **bulge→arc conversion** (r = L·(1+b²)/(4|b|), center at signed height L·(1−b²)/(4b) from the chord midpoint along the left normal; b>0 = CCW), closed-flag closing segment; POINT → `projected_points` (survives the vertex rebuild); SPLINE → 64 straight segments via de Boor; ELLIPSE → circle when ratio≈1, else 64 segments (libdxfrw's `secPoint` is the major-axis vector relative to the center). TEXT/MTEXT/HATCH/INSERT/dimension/etc. and non-planar/degenerate entities are skipped and counted, reported via a structured-log warning and the feature's `parameters_summary` ("N entities · skipped M"). Entities inside block definitions are ignored; INSERTs are skipped (v1 — no block resolution).
- **imported geometry stays exact**: `add_sketch_line` gained an `infer_constraints` flag (default true — existing callers unchanged). DXF import passes false plus `snap_start=false`: without it, near-axis segments got an inferred H/V constraint that SNAPPED the coordinates axis-aligned, deforming tessellated splines/ellipses (found by the spline regression test). Shared exact endpoints still coalesce via `find_coincident_endpoint`, so polylines chain into profiles.
- **imported geometry stays editable**: unlike projection (which locks derived points), DXF import does NOT fix any vertices — fixed flags would clutter the canvas with fix badges on every endpoint and break later constraint edits ("Cannot make a line horizontal when both endpoints are fixed"). Imported POINTs ride the `projected_points` storage (the only standalone-point storage that survives the vertex rebuild) but are explicitly unfixed after the first refresh; `sync_fixed_point_flags` preserves the unfix across later refreshes. Pinned by the "no fixed vertices" assertions in the test suite.
- units: `$INSUNITS == 1` (inches) scales imported geometry ×25.4 into the mm document (logged); anything else imports raw. Export writes `$INSUNITS` from document units (mm→4, in→1) plus `$EXTMIN`/`$EXTMAX`.
- added `export_document_dxf { file_path }` — writes the ACTIVE sketch as an ASCII R2013 (AC1027) DXF (`src/dxf/dxf_export.cpp`, `DxfWriteInterface`): lines → LINE, circles → CIRCLE, arcs → ARC (start/end angles recomputed from cached endpoints via atan2, radians — the writer converts to degrees; CW sketch arcs are swapped to the DXF CCW convention), projected points → POINT. Polygon records are not re-emitted (they already exist as constituent lines). Throws "No active sketch" when nothing is active; `document_exported` carries `format: "dxf"` (TS event schema enum extended).
- build-system fix: the dxfrw static-lib target was missing `intern/dwgBuffer.cpp` and `intern/dwgutil.cpp` — plain byte-buffer/hex helpers the entity classes reference from their (unused in DXF builds) parseDwg paths. Previous builds only linked because a stale lib from an earlier source set was on disk; consuming any DRW_Entity subclass from the app exposed the missing symbols. Neither file has iconv/DWG-reader dependencies, so the DXF-only subset still holds.
- sanity gate: libdxfrw's ASCII `readCode()` runs `atoi()` on the first line, so arbitrary text "parses" as group-code 0 and read() reports success with zero entities — `import_dxf_geometry` now rejects files whose first non-empty line isn't numeric (or lacking the binary-DXF sentinel) up front.
- UI: File menu + header ribbon gain Import DXF (open dialog) and Export DXF (save dialog) items (`documentDialogs.ts`, `AppHeader.tsx`, `AppTopBar.tsx`, i18n `header.importDxf`/`header.exportDxf`/`dialogs.*`); `useCadCore` gains `importDxf`/`exportDocumentDxf`.
- tests: new `cad_core_dxf_import_export_test` suite (15 cases): basic entities, inches scaling, bulge arcs (both signs), closed LWPOLYLINE + legacy POLYLINE, spline tessellation endpoints, near-axis-line exactness, circular/elliptical ellipses, skipped-entity counting, projected-point persistence through refreshes, export/import round-trip (1e-6), export without sketch, missing/garbage files, save/load round-trip, custom plane id + invalid plane. Hand-assembled ASCII DXF fixtures (R12 group codes) in the temp directory — no external test files.
- v1 limitations (deliberate): TEXT/MTEXT/DIMENSION/LEADER annotations skipped (iconv-free textcodec stub passes system-codepage bytes); INSERT blocks not resolved (their internals are ignored); polygons export as constituent LINEs; SPLINE/ELLIPSE approximated by 64 segments; HATCH skipped.

## 2026-08-18

### STL/STEP export — replaced manual writers with the standard OCCT data-exchange path

- retested the OCCT 8.0 `StlAPI_Writer` and `STEPControl_Writer` against the self-built OCCT build tree: both work (the earlier crash came from the *precompiled* binary, whose unconfigured `CSF_OCCTResourcePath` the OCCT-8.0-Upgrade-Audit had flagged; the Tauri spawn already sets it for the app, and `scripts/run-core-tests.mjs` now sets it for tests too)
- replaced the hand-written binary STL serializer in `export.cpp` with `StlAPI_Writer` (binary mode); OCCT 8.0's writer only serializes existing face triangulations, so the export path keeps healing (`ShapeFix_Shape`) + tessellating (`BRepMesh_IncrementalMesh`, 0.1 mm linear / 0.5° angular) and the writer handles locations, orientation, and facet normals
- replaced the triangle-based AP203 STEP hack with `STEPControl_Writer` (`Transfer(STEPControl_AsIs)` per body, one file) — exports are now real B-rep geometry with units instead of tessellated polyline shells; multi-body documents still land in one file with one root per body
- dropped the per-shape pre-heal in the multi-body STL path (the compound is healed once in `write_stl_shape`)
- added `cad_core_stl_writer_test` (new suite): direct `StlAPI_Writer` binary/ASCII round-trips with header + triangle-count validation, a direct `STEPControl_Writer` transfer, and document-level `export_document_as_stl` / `export_document_as_step` checks

### STL import + mesh body features

- added `import_stl { file_path, scale? }` — a new `mesh_import` feature kind storing ONLY the source path (+ scale); the core re-reads the STL from disk on every compile (`build_mesh_import_shape`: `StlAPI_Reader` + `BRepMesh_IncrementalMesh` so every face carries a triangulation), and a missing file degrades the feature with `dependency_broken` + a timeline warning instead of crashing
- added `convert_mesh_to_body { body_id }` — a new `mesh_to_body` feature that converts the mesh into a regular solid body ALONGSIDE it (sew → `BRepBuilderAPI_MakeSolid` → `ShapeFix_Solid` → `ShapeUpgrade_UnifySameDomain` with a 50k-face guard); non-watertight meshes return a structured error. The converted solid is snapshotted at creation (the standalone body-copy pattern), so it is independent afterwards — the source mesh body can be deleted without losing the solid
- added `project_body_into_sketch { body_id, mode }` — projects a mesh body onto the active sketch plane as fixed-endpoint sketch lines with a live `SketchProjection` record (`source_kind = "body"`, source id encodes the mode so both modes coexist); works on origin ref-plane sketches via the legacy frame fallback
  - `section`: `BRepAlgoAPI_Section` between the mesh and the sketch plane, with a coplanar-face boundary fallback for bodies sitting flat in the plane
  - `silhouette`: mesh-native outline (adjacent-triangle normal sign test + boundary edges + collinear merging + duplicate-segment/polyline dedupe) projected along the plane normal — the exact `HLRBRep_Algo` pipeline crashed with memory corruption on mesh input, so the manual criterion is used instead
- body compiler: `mesh_import`/`mesh_to_body` force the native mesh path and insert via the modifier replay (never the compound-fuse path); fillet/chamfer/shell/hole target resolution now skips non-solid bodies so mesh shells can never reach solid-only operators
- serialization: both new parameter structs round-trip through `.polysmith`; dependency walker checks file existence (`mesh_import`) and source-body availability (`mesh_to_body`); `refresh_sketch_projections` gained the `body` branch and now materializes the origin frame for ref-plane sketches
- UI: Import Mesh button in the header ribbon + File menu (STL file dialog), mesh bodies appear in the Bodies browser (eye/rename/context menu) with a "Convert to Body" action, and the Project tool gains a Section | Silhouette segmented control — with the tool armed, clicking a mesh body projects the whole body
- added `cad_core_stl_import_test` (new suite, 8 cases): import/compile/viewport, section on ref-plane, coplanar-section fallback, silhouette outline, mode coexistence, conversion (solid + face unification), missing-file degradation + recovery, and save/load round-trip
- v1 limitations (deliberate): curved STL edges project as polylines (no arc recovery); mesh bodies are shells — no booleans/fillets/chamfers/holes on them; STL assumed mm (scale available on the command/AI path); no file drag-drop, no mesh editing

### Mesh-document performance pass

- `to_payload` gained an `include_opaque` flag (default false): `document_state` events strip the opaque B-rep shape snapshots (`mesh_to_body` and standalone `body_copy`) the UI never reads, while save/load passes true and persists them — a converted-body document went from a ~236 KB to ~104 KB event payload (measured against a real saved part), removing the per-command JSON parse/render cost that made the UI sluggish after importing and converting a mesh
- face outlines now merge collinear runs before projection (`merge_collinear_outline` in the face-outline wire helpers): converted-mesh faces carry one boundary edge per original triangle, so projecting such a face emitted one sketch line per triangle edge (75 lines for one face in the reported case) — collinear runs collapse back to the real corners (regression case: an L-shaped plate's bottom face merges to exactly 6 corners)
- note: existing face projections created before the merge change will flag "Re-project to update" on the next recompute (the outline corner count changed) — re-projecting once picks up the merged geometry
- added Douglas-Peucker simplification to face outlines (`simplify_outline_polyline`, 0.05 mm — below STL facet resolution and print tolerance) and to the mesh section/silhouette polylines, so chord-sampled curved outlines no longer flood sketches with dense lines (a 91-point quarter-circle decimates to ~27 points with every original point guaranteed within tolerance)
- added `detach_body_projections { body_id }` — removes every live projection link sourced from a body (face/edge/vertex/body projections) while keeping the generated fixed sketch lines, so the source body (e.g. a converted mesh body) can be deleted without breaking the sketches and extrudes built on the projection; exposed as "Detach Projections" in the body context menu when the body sources a projection
- projection paths now create sketch entities WITHOUT automatic dimensions (`auto_dimensions = false` on the sketch primitives): projected lines/circles/arcs are derived geometry with fixed endpoints, and the per-line length + angle auto-dimensions that user-drawn lines get were flooding projected sketches (a 75-line projection carried 150 driving dimensions) and over-constraining the planegcs solver — the source of the reported sluggishness after projecting a converted mesh
- deleting a feature now freezes construction planes that reference it: the plane keeps its cached frame, severs the source reference (`plane_type = "detached"`), and stays healthy, so sketches hosted on it survive (reported: deleting the converted body left the offset plane dangling). The construction-plane refresh also auto-freezes planes whose source feature no longer exists anywhere in the document, which repairs already-broken saved documents on their first edit after load
- the TS zod schema and type for `construction_plane_parameters.plane_type` accept the new "detached" value

### Projection performance pass (real-world STL, 1182-face converted panel)

Measured with a real fan-panel STL: projecting a face used to hang the core for 20+ minutes. Fixes:

- **Bulk insertion**: projection commands now add sketch entities with `refresh_immediately = false` and run two derived-state refreshes for the whole batch (one to build vertex records, one after fixing endpoints with `set_sketch_vertex_fixed(..., refresh_immediately = false)`) instead of one refresh per entity — per-entity refreshes made large outlines O(n²) and froze the core. All projection paths (face/edge/profile/body) share the pattern.
- **Complexity cap**: with bulk insertion the projection is near-linear and the planegcs solver is skipped entirely for constraint-free projected sketches, so the cap is a degenerate-case guard only (5000 corners). Measured end-to-end on the user's fan-panel STL: the 910-corner fan face projects in ~2.8s (910 lines, 0 dimensions, 41 profiles) and the re-project dedup is ~1ms.
- **Triangulations in the snapshot**: `convert_mesh_to_solid` meshes the result before the creation-time snapshot is taken (`UnifySameDomain` rebuilds faces and drops triangulations), so deserialized converted bodies skip re-meshing.
- **`compile_bodies(document, include_meshes = false)`**: shape-only consumers (face/edge resolution, dependency checks, export collection, selection/extrude helpers, the refresh walker's prefix compiles) skip the viewport tessellation pass — for a converted-mesh document that pass costs hundreds of ms per compile.
- Remaining known cost on this part: parsing the ~2.8MB ASCII B-rep snapshot per compile (cold ~600ms, warm ~70ms on the dev laptop) — a binary snapshot format is the natural follow-up.

### Viewport cost pass for faceted bodies (same fan panel)

The viewport state build was the next bottleneck after projecting (measured 17s cold). Fixes:

- `derive_face_frame` no longer runs `BRepGProp_Face::Normal` numerical integration for planar faces (it was discarded by the plane branch anyway) — the dominant per-face cost (17s → 8s on the fan panel).
- `mesh_to_body`/`mesh_import` bodies skip edge/vertex pick primitives (facet edges are useless for fillet picking). Face records are kept (sketch-on-face and face projection need them) but with decimated pick geometry: faces over 48 triangles emit a strided subset with positions compacted to the used nodes. Payload dropped from 10.7MB to ~6MB (the remainder is the rendered body mesh itself, which is inherent).
- face pick geometry for large mesh faces was first decimated by striding (only ~7% raycast coverage — clicks mostly missed), then rebuilt as a centroid fan over the face's outer wire: full-face coverage, exact for planar mesh faces, holes included
- `project_body_into_sketch` now also accepts `mesh_to_body` bodies (resolving their shape through the compiled bodies) — projecting the CONVERTED body's section/silhouette works (verified against the fan-panel STL: silhouette 3.8s, section 7.1s). The projection refresh handles converted sources the same way.
- a duplicate-segment guard makes a projection a no-op when every segment already exists in the sketch (e.g. an imported mesh and its converted solid share the same footprint) — inserting coincident lines corrupts the sketch's vertex rebuild. The old "both modes coexist" test expectation (coincident section+silhouette of a box) was updated to assert the no-op instead.
- RESOLVED (was a heap corruption, 0xC0000409, in the in-suite convert/no-op sequence): under an ASAN build the sequence now runs clean, and the in-suite test is restored (tests 14–18 pin the no-op behaviour across L-shape, coplanar, silhouette-first, and convert-first variants). The crash is attributed to the coincident-line corruption path below, now fixed.
- FIXED projection corruption (the "partial duplicate" leak): `compute_mesh_section_polylines` on a mesh body sitting flat on the sketch plane leaked INTERNAL coplanar edges (triangle diagonals, plate seams) — both from the BOP section (which emits every coincident face's wire) and from the coplanar-boundary fallback. The converted solid's unified face yields the clean outline, so projecting the converted body after the mesh body produced a PARTIAL duplicate: the no-op guard missed 2 of 6 segments and inserted all of them — coincident lines, corrupted sketch. The section now filters edges shared by two coplanar faces out of both sources and always unions the region-boundary walk with the BOP section (also fixes partly-coplanar bodies like the fan panel, whose coplanar outline was missing when the BOP found blade crossings). The mesh-native silhouette's edge-on distinct-normal threshold moved from 1e-24 to 1e-8 so float32 normal wobble (~1e-14) on coplanar triangles no longer leaks triangulation edges while real corners (~3e-4+) still pass.
- Measured after the fixes: projection 2.8s, viewport cold build ~7.7s, warm build <1ms — the identical topology code runs sub-millisecond when warm, so the cold number is dominated by laptop CPU throttling after the compile/tessellation burst rather than algorithmic cost.

## 2026-07-06

### Phase 0: CAM data structures — vertex unification groundwork

Added all target-schema CAM types and IPC plumbing as an additive,
zero-risk first step of the [Vertex Unification Plan](Vertex-Unification-Plan).

**C++ (`native/cad-core/src/core/cam/cam_types.h` — new):**
- `polysmith::core::cam` namespace with `CamSetup`, `ToolEntry`, `CamOperation`,
  `GeometryReference`, `FaceAttestation`, `EdgeAttestation`, `ToolpathCache`,
  `CamStockDefinition`, `MachineAxes`, `WcsOrigin`, `CamOperationParameters`,
  `CamOperationDependencies`, `ToolpathBounds` — all matching the target schema
  in `deepseek_json_20260706_beba85.json`.
- Types live in a `cam` sub-namespace to avoid collisions with the existing
  `CamSetup`/`CamStockDefinition`/`CamOperationEntry` types in `cam_operation.h`.

**C++ (`document_state.h`):**
- Added `std::vector<cam::CamSetup> cam_setups` (multiple setups, replaces
  single `cam_setup` optional once migration completes).
- Added `std::vector<cam::CamOperation> cam_operations_v2` alongside the
  legacy `cam_operations` vector.
- Legacy fields preserved — existing code continues to work unchanged.

**C++ serialization (`serialization.h`, `basic_payloads_and_cam.inc`,**
**`document_session_to_payload.inc`, `document_from_payload.inc`):**
- Full `to_payload` / `from_payload` for all `cam::` types (~250 lines).
- Document state events now emit `cam_setups` and `cam_operations_v2` arrays.
- Document loader reads both old and new formats; absent fields default to empty.

**TypeScript (`documentStateSchema.ts`, `types/ipc.ts`, `types/geometry/cam.ts`):**
- Zod validation for `cam_setups` and `cam_operations_v2` with full field defaults.
- `DocumentState` interface extended with `CamSetupV2[]` and `CamOperationV2[]`.
- Standalone `cam.ts` type definitions mirroring the C++ structs.

**Design:** All changes are purely additive — no existing code paths modified.
The new types sit alongside legacy types; migration will happen gradually through
Phases 1-6.

## 2026-07-07

### Vertex Unification — Phases 1-6 complete

The migration from `points[]` to `vertices[]` with `vertex-N` IDs, explicit
`geometry_owner_ids`, and `*_vertex_id` entity references has landed across
the entire codebase (88 files, 6 commits).

**Phase 1 — geometry_owner_ids + projection fields on SketchPoint:**
- `SketchPoint` gains `geometry_owner_ids`, `is_projected`, `source_type`,
  `source_feature_id`, `source_edge_id`.
- `rebuild_sketch_points` resolves projection metadata from `SketchProjection`
  records.
- Viewport primitives and feature serialization emit the new fields.
- TS types updated (`ViewportSketchVertex`, `SketchVertexScene`,
  `SketchVertexEntry`, Zod schema).

**Phase 2 — Populate geometry_owner_ids:**
- `rebuild_sketch_points` post-pass walks lines/arcs/circles, pushes owner
  IDs onto matching points. Shared endpoints accumulate multiple owners.
- `dimensionToolPicking.ts`: `geometryOwnerIds` as preferred resolution
  path before regex fallback.

**Phase 3 — constraint_id on SketchDimension:**
- Field added with empty default, emitted in serialization and parser.

**Phase 4 — vertex-N IDs:**
- `SketchVertex::vertex_id` assigned by `rebuild_sketch_points` using
  `next_vertex_index` counter on `SketchFeatureParameters`.
- Flows through viewport primitives, feature serialization, and all TS types.

**Phase 5 — *_vertex_id on entities:**
- `SketchLine::start_vertex_id` / `end_vertex_id`.
- `SketchCircle::center_vertex_id`.
- `SketchArc::start_vertex_id` / `end_vertex_id` / `center_vertex_id`.
- Populated in `rebuild_sketch_points` by looking up vertex IDs from points.

**Phase 6 — Rename points[] → vertices[], SketchPoint → SketchVertex:**
- Mechanical rename across ~36 C++ files and 6 TS files.
- `parameters.vertices`, `ViewportSketchVertexPrimitive`,
  `sketch_vertices`, `selected_sketch_vertex_id`.
- TS: `SketchVertexEntry`, `SketchVertexScene`, `ViewportSketchVertex`.

All changes additive — old coordinate fields preserved, new fields have
empty defaults. CAM types rewritten to target schema in Phase 0 rewrite
(`cam_types.h` with full `CamDocumentData`).

## 2026-07-01

### Toggle Driving — right-click context menu on dimensions

Right-click any sketch dimension in the viewport to toggle it between driving
and driven (reference-only).  Driven dimensions display in parentheses `(25 mm)`
and do not constrain the planegcs solver — they show the measured value for
reference.

**C++ (`sketch_dimension_toggle_driven_command.inc`):**
- `toggle_sketch_dimension_driven(feature, dimension_id)` toggles the `driven`
  flag and calls `refresh_sketch_derived_state`.
- New IPC command `toggle_sketch_dimension_driven` with full document-manager
  wrapper (undo/redo, geometry revision bump).

**TypeScript:**
- Context menu gains "Toggle Driving" button for dimensions.
- Full IPC wiring: command factory (`sketchCommands.ts`), hook
  (`useCadCore.ts`), context menu actions, and `ViewportContextMenu` component.

### Toggle Construction — right-click context menu on sketch lines

Right-click a sketch line to toggle its construction flag.  Construction is
now purely a visual/profile-exclusion toggle (Fusion 360 behaviour).

**C++ (`line_entity_commands.inc`):**
- `set_sketch_line_construction` simplified to just flip `is_construction` and
  refresh.  No more auto-dimension creation/deletion on toggle.
- Removed restrictions that blocked creating driving dimensions on construction
  lines, circles, and polygons (`sketch_dimension_create_commands.inc`).
  Dimensions keep their driving/driven status regardless of construction flag.

**TypeScript:**
- Context menu shows "Toggle Construction" when right-clicking a single line.
- `contextMenuState.ts` adds `lineId` to `ViewportContextMenuState` so the menu
  knows which line was clicked.
- Reads current state from the document rather than stale `sketchLinesRef`.

### H/V point ordering fix — prevent solver geometry flips

**C++ (`constraint_solver_dimension_constraints.inc`):**
- planegcs `ConstraintDifference::error()` is `param2 - param1 - difference`,
  so `addConstraintDifference(p1, p2, val)` enforces `p2 - p1 = val`.
- H/V point_distance dimensions stored `val = dim.value` (always absolute),
  but if current geometry had opposite sign, the solver would flip the point
  ordering — cascading through shared endpoints and corrupting the sketch.
- Fix: compute the signed difference from current solver-point positions and
  preserve its sign on the target value.  Makes the constraint trivially
  satisfied by the current geometry at creation time.

## 2026-06-28

### Circle radius/diameter toggle

- Circle dimension viewport label now toggles between `⌀ 20.00 mm` (diameter)
  and `R 10.00 mm` (radius) based on `display_as`.  Previously the label was
  always hardcoded as diameter regardless of the toggle state.
- C++: `make_circle_dimension_primitive` checks `dimension.display_as`.
- TS: context menu "Show Radius" / "Show Diameter" already had full wiring;
  only the C++ primitive label was missing.

### Constraint driven detection — wired for H/V constraints

- `set_sketch_line_constraint` now checks solver stats after applying an H/V
  constraint.  If over-constrained (`solver_conflicting_count > 0` etc.),
  sets `constraint_driven = true` → viewport renders `(H)` / `(V)`.
- `clear_sketch_line_constraints` resets `constraint_driven = false`.
- The `constraint_driven` field already existed on `SketchLine`, was emitted
  to TS primitives, and was checked in `count_driving_on_point_pair` — only
  the assignment was missing.

### circle_radius & polygon_radius — idempotent on duplicate

- `add_sketch_circle_radius_dimension` and `add_sketch_polygon_radius_dimension`
  no longer throw when the dimension already exists.  Instead they silently
  update the value to match current geometry (mirrors `line_length` behaviour).

### Point-pair fallback for distance dimensions

- `add_sketch_distance_dimension` now passes point pairs to
  `finalize_new_dimension`:
  - `line_line_distance` → `start_point_id` from each line
  - `circle_center_distance` → `"point-circle-{id}-center"` for each circle
- Lets `finalize_new_dimension`'s secondary check (>2 constraints on 2 DOF
  pair) catch cases the solver might miss.

### Angle ghost regression fix

- Auto-mode linear placement was intercepting all single-line clicks, preventing
  two-entity angle/distance picks.  `handlePointerMove` now checks for relation
  preview candidates (e.g. angle between two lines sharing an endpoint) alongside
  the linear placement preview.  `handlePointerUp` commits the relation if active,
  otherwise commits the linear placement.

## 2026-06-24

### Driven dimension system — unified architecture

Consolidated the driven/reference dimension detection into a single shared
function (`finalize_new_dimension`) used by every dimension creation command.
Previously each command duplicated ~30 lines of solver-check + fallback logic.

**C++ — Shared finalization (`dimensions.inc`):**
- `finalize_new_dimension(feature, params, dimId, [optional pointPair])` —
  single entry point for post-creation over-constraint detection.  Runs solver,
  checks `solver_conflicting_count` / `redundant_count` / `dofs < 0`, then
  falls back to point-pair counting for types that constrain a point pair
  (line_length, point_distance, circle_center_distance, etc.).
- `count_driving_on_point_pair` — counts both dimensions AND line H/V
  constraints on a point pair.  2 points have only 2 relative DOF; >2
  constraints means at least one is redundant.
- All creation commands (`add_sketch_line_length_dimension`,
  `add_sketch_point_distance_dimension`, `add_sketch_line_angle_dimension`,
  `add_sketch_circle_radius_dimension`, `add_sketch_polygon_radius_dimension`,
  `add_sketch_distance_dimension`) now call `finalize_new_dimension` instead
  of duplicating the pattern.

**C++ — Removed heuristic redundant detection (`state_and_create.inc`):**
- The old heuristic that counted constraints-per-point-pair *inside*
  `refresh_sketch_derived_state` was removed.  It marked arbitrary existing
  dimensions as driven, fired even when the solver reported 0 redundants,
  and conflicted with the per-command checks.  The per-command checks are
  now the sole authoritative mechanism.

**C++ — `sync_driven_dimensions` respects `display_as`:**
- `point_distance` driven dimensions with `display_as: "x"` now sync to
  `abs(dx)` instead of Euclidean distance.  Same for `display_as: "y"`.
  Previously all point_distance driven dims showed the line length.

**C++ — Constraint `driven` plumbing (`viewport_sketch_primitives.h`):**
- Added `bool driven = false` to `ViewportSketchConstraintPrimitive`.
- Added `bool constraint_driven = false` to `SketchLine`.
- `make_line_constraint_primitive` accepts optional `driven` parameter.
- IPC serialization includes `driven` for constraint primitives.
- (Detection of driven constraints not yet wired — plumbing is in place.)

**C++ — Unified linear dimension primitives:**
- `make_offset_dimension_primitive` — shared helper for all linear dimension
  types (line_length, point_distance, line_line_distance,
  circle_center_distance, circle_line_distance).  Handles offset computation,
  label placement, label-position-override from user drag, and struct
  population.  Eliminated ~200 lines of duplicated code.
- `make_point_distance_dimension_primitive`: Euclidean now always has a
  perpendicular offset (like line_length), fixing missing extension lines
  and arrows on freshly-created point-to-point dimensions.
- H/V point_distance dimensions build per-point projections to the dimension
  line (horizontal at constant Y, vertical at constant X).

**TypeScript — Driven rendering (`sketchObjects.ts`):**
- `buildSketchDimensionObject`: strips any existing parenthesization from
  the C++ label, then re-wraps based on the TS `driven` flag.  This makes
  the TS the single source of truth for parenthesization, robust against
  ordering issues between label generation and driven-flag setting.
- `buildSketchConstraintObject`: wraps constraint label in parentheses
  when `driven` is true (e.g. `(V)`, `(H)`).

**TypeScript — IPC schema (`viewportStateSchema.ts`):**
- Added `driven: z.boolean().default(false)` to constraint schema.
- Added `driven?: boolean` to `ViewportSketchConstraint` and
  `SketchConstraintScene` types.
- `makeSketchConstraint` copies `driven` from IPC payload.

**TypeScript — Picking fixes (`dimensionToolPicking.ts`):**
- `computePointDistanceAxis`: won't return `"x"` when horizontal distance is
  ~0, or `"y"` when vertical distance is ~0.  Fixes "Point distance dimension
  must be greater than zero" error when clicking two vertically-aligned
  endpoints in certain order.
- Point-to-point picking: if both points belong to the same line that already
  has a `line_length` dimension, selects the existing dimension for editing
  instead of creating a redundant `point_distance`.
- Linear mode: `hasUnaryDimension` check before starting linear placement;
  selects existing dimension if one already exists.

### Files changed

| File | Change |
|------|--------|
| `native/cad-core/src/core/sketch/impl/dimensions.inc` | +`finalize_new_dimension`, +`count_driving_on_point_pair` |
| `native/cad-core/src/core/sketch/impl/state_and_create.inc` | Removed heuristic redundant detection (~90 lines) |
| `native/cad-core/src/core/sketch/impl/sketch_dimension_create_commands.inc` | All creation commands use `finalize_new_dimension` |
| `native/cad-core/src/core/sketch/impl/dimension_distance_commands.inc` | Uses `finalize_new_dimension` |
| `native/cad-core/src/core/sketch/impl/private_dimension_relation_sync.inc` | `sync_driven_dimensions` respects `display_as` |
| `native/cad-core/src/core/sketch/sketch_geometry_types.h` | +`constraint_driven` on `SketchLine` |
| `native/cad-core/src/core/viewport/viewport_sketch_primitives.h` | +`driven` on constraint primitive |
| `native/cad-core/src/protocol/impl/viewport_to_payload_sketch_primitives.inc` | +`driven` in constraint serialization |
| `native/cad-core/src/core/viewport/impl/sketch_line_dimension_primitives.inc` | +`make_offset_dimension_primitive`; `make_line_dimension_primitive` delegates |
| `native/cad-core/src/core/viewport/impl/sketch_line_point_distance_dimension_primitives.inc` | `point_distance` + `line_line_distance` delegate to shared helper |
| `native/cad-core/src/core/viewport/impl/sketch_circle_distance_dimension_primitives.inc` | Circle distance primitives delegate to shared helper |
| `native/cad-core/src/core/viewport/impl/sketch_primitives.inc` | `make_line_constraint_primitive` accepts `driven` param |
| `native/cad-core/src/core/viewport/impl/sketch_line_primitives_emit.inc` | Passes `line.constraint_driven` |
| `apps/desktop-ui/src/types/viewport.ts` | +`driven` on `ViewportSketchConstraint` |
| `apps/desktop-ui/src/types/scene.ts` | +`driven` on `SketchConstraintScene` |
| `apps/desktop-ui/src/lib/schemas/ipc/viewportStateSchema.ts` | +`driven` in constraint schema |
| `apps/desktop-ui/src/lib/viewportScene.ts` | `makeSketchConstraint` copies `driven` |
| `apps/desktop-ui/src/utils/viewport/sketchObjects.ts` | Driven rendering: strip/re-wrap for dims, `(V)` for constraints |
| `apps/desktop-ui/src/layout/viewport/dimensionToolPicking.ts` | Axis fallback fix; duplicate-dimension blocking |

## 2026-06-15

### Point-to-point distance dimension — driving + label drag

Point-to-point distance dimensions (`point_distance`) were previously forced
driven-only (`driven: true` in C++) with no value editing and no label
placement drag.  They are now first-class driving dimensions, matching the
behaviour of other dimension kinds.

**C++ (`native/cad-core/src/core/sketch/impl/`):**
- `sketch_dimension_create_commands.inc`: changed `point_distance` from
  `driven: true` to default (driving).  Added over-constraint fallback:
  if the solver reports conflicts after creation, the dimension falls back
  to `driven: true` (same pattern as `line_length`, `circle_radius`, etc.).
- `private_sketch_require_helpers.inc`: added `require_point()` helper
  (same pattern as existing `require_line` / `require_circle`).
- `dimension_update.inc`: added `point_distance` update handler — moves
  `point_b` along the direction vector from `point_a` to satisfy the new
  distance, then calls `refresh_sketch_derived_state`.
- `constraint_solver_dimension_constraints.inc`: already had `point_distance`
  support via `addConstraintP2PDistance` — was previously skipped by the
  `driven` guard.

**C++ viewport primitive (`native/cad-core/src/core/viewport/impl/`):**
- `sketch_line_point_distance_dimension_primitives.inc`: updated
  `make_point_distance_dimension_primitive` to support stored `label_x` /
  `label_y` offsets, so the label can be dragged perpendicular to the
  point-to-point line (matching `circle_center_distance` etc.).

### Polygon radius dimension — label drag

**C++ viewport primitive (`native/cad-core/src/core/viewport/impl/`):**
- `sketch_curve_polygon_emit.inc`: updated the inline `polygon_radius`
  viewport primitive to support stored `label_x` / `label_y` offsets, so
  the label can be dragged perpendicular to the radius line.

### Zoom-aware thresholds — hit detection and dimension preview

Three fixed-world-unit thresholds in the TS layer caused intermittent
failures at low zoom levels (few world units per screen pixel).  All
three are now zoom-aware, matching the snap system's existing behaviour.

**TS (`apps/desktop-ui/src/layout/viewport/sceneTargetPicking.ts`):**
- `pickSketchPointByRayDistance`: `pickRadius` changed from fixed `1.8`
  world units to `Math.max(1.0, 12 * worldUnitsPerPixel)` — ~12 screen
  pixels at any zoom.
- `raycaster.params.Line.threshold`: changed from fixed `1.75` to
  `Math.max(0.75, 12 * worldUnitsPerPixel)` — same zoom-aware formula
  for line entity picking.
- `pickActiveSketchTarget`: for the dimension tool, sphere-based point
  picking is now enabled (`useSpherePointPicking: true`) so point
  detection is reliable even when the raycaster misses the tiny point
  mesh at moderate zoom.
- `worldUnitsPerPixel` computed once in `intersectViewportSceneTargets`
  from `getOrthographicViewHeight(camera) / renderer.clientHeight` and
  threaded through `pickActiveSketchTarget` → `pickSketchPointOrEntity`
  → `pickSketchPointByRayDistance`.

**TS (`apps/desktop-ui/src/layout/viewport/dimensionRelationPreviewSearch.ts` + callers):**
- Replaced fixed `SKETCH_SNAP_DISTANCE = 2.5` world units with zoom-aware
  `SKETCH_SNAP_DISTANCE_PX * worldUnitsPerPixel` (~20 px at any zoom).
- Affected functions: `parallelLineRelationScore`, `lineCircleRelationScore`,
  `circleCircleRelationScore`, `buildLineDimensionRelationPreview`,
  `buildCircleDimensionRelationPreview`.
- Added `worldUnitsPerPixel` to `PreviewSearchContext` and
  `PreviewBuildContext` interfaces; threaded through
  `dimensionRelationPreview.ts` and `dimensionRelationPreviewActions.ts`.
- Added `worldUnitsPerPixelRef` in ViewportPanel, updated on each
  `resolveSnappedSketchPoint` call.

**Threshold summary:**

All hit-detection and snap thresholds now use the user-configurable
`tolerance_px` from the Selection Filter (default 20 px), replacing the
previously hardcoded constants:

| System | Formula |
|---|---|
| Snap distance | `tolerance_px × wuPerPx` |
| Point hit detection | `max(1.0, tolerance_px × wuPerPx)` |
| Line entity hit | `max(0.75, tolerance_px × wuPerPx)` |
| Relation preview | `SKETCH_SNAP_DISTANCE_PX × wuPerPx` (still 20 px) |

### Snap tolerance wired to Selection Filter UI

The "Tolerance (px)" input in the Selection & Snap floating panel was
previously stored in the `SelectionFilter` but never read by the snap
system — the snap distance used a hardcoded `SKETCH_SNAP_DISTANCE_PX = 20`.
The hit-detection sphere picker used a separate hardcoded `12 px`, causing
a mismatch: when `tolerance_px` exceeded 12, snaps would resolve to points
the hit detector couldn't reach, making the dimension tool unreliable.

**TS (`apps/desktop-ui/src/layout/ViewportPanel.tsx`):**
- `sketchSnapDistance` changed from `SKETCH_SNAP_DISTANCE_PX * worldUnitsPerPixel`
  to `effectiveFilter.tolerance_px * worldUnitsPerPixel`.
- `intersectSceneTargets` now passes `readStoredFilter().tolerance_px` to
  `intersectViewportSceneTargets`.

**TS (`apps/desktop-ui/src/layout/selectionFilterState.ts`):**
- Default `tolerance_px` changed from 10 to 20 to match the previous
  hardcoded snap distance.

**TS (`apps/desktop-ui/src/layout/viewport/sceneTargetPicking.ts`):**
- `intersectViewportSceneTargets` accepts `tolerancePx` (default 20) and
  threads it through `pickActiveSketchTarget` → `pickSketchPointOrEntity`
  → `pickSketchPointByRayDistance`.
- `pickSketchPointByRayDistance`: `pickRadius` uses
  `max(1.0, tolerancePx * worldUnitsPerPixel)` instead of hardcoded `12`.
- `raycaster.params.Line.threshold`: uses `tolerancePx * worldUnitsPerPixel`
  instead of hardcoded `12`.

**TS (`apps/desktop-ui/src/layout/viewport/dimensionRelationPreviewSearch.ts`):**
- Relation preview still uses `SKETCH_SNAP_DISTANCE_PX` (20 px) — a
  follow-up could wire this to the filter's tolerance as well.

## 2026-06-04

### Angle dimension drag rewrite

**C++ (`native/cad-core/src/core/viewport.cpp`):**
- Unified all arc-radius caps at 500 (was 60/80 scattered across 3 locations)
- Removed `×0.42` label-radius multiplier from manual-adjustment path — label now sits at arc radius
- Removed `+3.0` default label offset — label no longer protrudes beyond arc on initial placement
- Both `line_angle` and `angle` kinds now consistent

**TS (`apps/desktop-ui/src/layout/ViewportPanel.tsx`, +251/−140):**
- Replaced directional control-point drag with radius-only state (`angleDragRadii`)
- Drag now stores a single `number` (clamped cursor-to-pivot distance) instead of a world-space control point whose direction didn't match the bisector
- Commit sends `pivot + bisector × radius` to C++ — exactly what's displayed, no drift
- Fixed fallthrough bug where null `angleDimensionFrame` shifted arc by arbitrary offset
- Added `arcRadius` field to drag override output
- Guarded angle dimensions from entering generic offset path

### TODO — Cleanup session (next)

**Dead code:**
- Remove `angleDimensionArcControlNearPoint` (~line 4150) — no longer called
- Remove its 3 former call sites (replaced inline)

**Unify draft vs committed:**
- `renderDraftDimensions` angle arc (~line 6615) uses zoom-aware `min(lineLen, zoomCap)`. Decide: adopt fixed clamp or make committed zoom-aware.

**Consolidate dimension state machine:**
- `pendingDimensionPlacementRef`, `pendingDimSourceEntityIdRef`, `dimensionToolFirstLineRef`, `dimensionRelationPreviewRef`, `pendingRelationPlacementLabelRef` et al. are set/reset across ~55 sites. Replace with single `useReducer`.

**Duplicate arc-radius logic:**
- `createLineAnglePreview` (~line 3508) duplicates the clamp. Extract shared `clampAngleRadius(distance)`.
- C++ `make_line_angle_dimension_primitive` and `make_angle_dimension_primitive` duplicate bisector/arc/anchor code.

**File size:**
- ViewportPanel.tsx is ~13,100 lines. Split into `useDimensionDrag.ts`, `useDraftDimensions.ts`, `useDimensionTool.ts`.

## 2026-05-30

> ⚠️ The snap-in-core work below is deprecated per [Core-UI-Design-Principles](Core-UI-Design-Principles). Snap and drag preview belong in the UI, not the core. `resolve_draft_snap` and `drag_sketch_point` were removed on 2026-06-03.

### Snap system — C++ migration (Phase 1–3) [DEPRECATED]

See `constraints` branch and `wiki/Snap-System-CPP-Migration.md` for the full plan.

- **New IPC**: `resolve_draft_snap` — C++ snap engine resolves all candidate types and returns the best match to the TS renderer
- **Dynamic collectors added to C++**: parallel direction lock, perpendicular direction lock, H/V axis lock
- **TS snap override**: `resolveSnappedSketchPoint` now reads a C++ snap cache (updated via custom event) before falling through to its local computation
- **Snap priority**: endpoint > center > midpoint > axis_lock > intersection > quadrant > perpendicular > perp_direction > tangent > parallel > polar > grid > grid_line > nearest
- **Remaining**: Phase 4 (remove dead TS snap code) and Phase 5 (constraint preview unification) deferred to a follow-up

### Start-point anchoring — prevented at 3 layers

The start point of a user-drawn line must never be auto‑merged with nearby geometry. Three independent code paths were creating anchors on the start point — all are now blocked:

| Layer | Path | Fix |
|---|---|---|
| C++ inference | `run_inference_on_new_line` merging start | Removed start-point check |
| C++ snap | `snap_line_endpoints_to_coincident_geometry` merging start | `snap_start=false` for user IPC path |
| TS post-add | Midpoint/point‑line anchor dispatch on start | Endpoint-only |

### Trim tool — known issues (revisit needed)

Trim can produce zero‑length lines when an intersection splits a segment at the same point. Guards added in first/last/middle‑segment paths to detect and delete collapsed lines (logged as `ERROR`), but the root cause in `trim_engine.cpp` intersection/splitting logic needs a dedicated investigation.

### Zero-length line detection

`refresh_sketch_derived_state` logs any zero‑length line as `ERROR` with entity ID, position, and constraint. The TS stderr handler now classifies lines starting with `ERROR` as error level (red in the log panel), `WARN` as warning, and everything else as info.

### Status line

Bottom-right viewport status now shows `3L · 1C · 0A · 6P` (lines, circles, arcs, points) for quick entity inventory.

### Constraint system fixes — atomic commit, badge stacking, clear-all, stay-armed

See `constraints` branch.

**Fixed:**
- **`clear_sketch_line_constraints` IPC command** — clears H/V + equal-length + perpendicular + parallel + tangent + midpoint anchors + point-line anchors in one call
- **Badge stacking** — H/V badges now render alongside relation badges (3× offset when line has relations) instead of being suppressed
- **Atomic perpendicular/parallel commit** — both setters save/restore full line state on enforcement failure; `drive_line_perpendicular_to_reference` and `drive_line_parallel_to_reference` skip silently (instead of throwing) when the driven line still carries H/V, so the reference line keeps its axis constraint
- **Stay-armed** — clear, coincident, equal-length, perpendicular, and parallel buttons all stay armed after a successful pick so the user can apply multiple constraints without re-clicking
- **Coincident** — now accepts all point kinds (was `endpoint`-only); stays armed
- **"/" (on‑line anchor) badge** — `clear_sketch_line_constraints` now removes `point_line_anchors` and `midpoint_anchors` referencing the cleared line

**Fixed — inference engine start‑point auto‑merge removed:**
`run_inference_on_new_line` no longer checks the start point for coincident proximity. The start point is a deliberate user placement and must not be auto‑merged with nearby geometry — merging it could pull the entire line onto an existing entity, making it invisible and creating a phantom point‑sink that collects future constraints. Only the *endpoint* of a newly drawn line is subject to coincident inference.

**Safety net — orphan anchor cleanup in refresh:**
`refresh_sketch_derived_state` now removes `midpoint_anchors` and `point_line_anchors` whose host line no longer exists, preventing stale viewport sprites after line deletion.

**Selection improvements needed (from testing):**
- Click-select on overlapping geometry is ambiguous — no way to cycle through stacked entities under the cursor
- Multi-select (`Ctrl+click`) not implemented — only single-entity selection
- Right-click context menu on selected entities has only "Delete" — missing common CAD operations (toggle construction, rename, isolate, etc.)

## 2026-05-29

### Endpoint drag — constraint investigation & development pause

**Perpendicular + H/V partial-failure bug discovered:**
- `set_sketch_perpendicular_constraint` (`sketch_feature.cpp:1975`) commits the perpendicular relation to `line_relations` (line 2004) and clears the driven line's H/V constraint (line 2002) **before** calling `enforce_perpendicular_relations` (line 2031).
- `enforce_perpendicular_relations` then tries to drive **both** lines in the relation pair. The reference line still holds its H/V constraint, so `drive_line_perpendicular_to_reference` (line 1300) throws: *"Cannot drive a perpendicular relation on a line that still has an axis constraint."*
- The error propagates to the UI, but the relation record is already persisted — the constraint partially applies. The viewport badge swaps from H/V to perpendicular because `relation_constraint_line_ids` (`viewport.cpp:3399`) suppresses H/V badges for lines in any relation.
- Fix target: make the relation commit and enforcement atomic (roll back on failure). Also, when a vertical and horizontal line share a coincident endpoint (rectangle corner), the 90° angle is implicit — the perpendicular relation should be recognized as redundant rather than throwing.

**Badge stacking issue:**
- When a line carries both an H/V constraint and a relation (perpendicular, equal-length, parallel, tangent), only the relation badge is rendered. The constraint-badge layout should show all active constraints.

**Constraint status audit (full pipeline check):**

| Constraint | C++ core | IPC | UI toolbar | Notes |
|---|---|---|---|---|
| Horizontal | ✓ | ✓ | ✓ | Auto-inferred at creation |
| Vertical | ✓ | ✓ | ✓ | Auto-inferred at creation |
| Coincident | ✓ | ✓ | ✓ | Two-pick flow, merges point IDs |
| Equal-length | ✓ | ✓ | ✓ | |
| Perpendicular | ✓ | ✓ | ✓ | Bug: partial-failure on H/V lines |
| Parallel | ✓ | ✓ | ✓ | |
| Tangent | ✓ | ✓ | — | Via snap at creation time only |
| Point-on-object | ✓ | — | — | Via midpoint/point-line anchors only |
| Concentric | — | — | — | Not yet implemented |

**Decision:** Line-drag development paused. Constraint-system work will resume in a dedicated branch (`constraints`). The constraint-interop bugs directly affect drag behaviour (what constraints are active determines which axis movement is allowed), so fixing them first avoids drag regressions. Once constraints are stable, line-drag will expand to **Point Drag** — dragging any sketch point (endpoints, shared coincident points at geometry intersections, circle centers, construction points).

## 2026-05-28

### Dimension Tool — Placement, Angle, and Drag Fixes

**Placement commit (click-to-accept):**
- `handlePointerUp` during placement now closes the editor immediately (`setIsDimensionEditorOpen(false)`) instead of focusing the input. The auto-detected value is accepted; edit later by double-clicking the label.
- Pointer capture (`setPointerCapture`) is set on the canvas during placement so the `pointerup` event always reaches the canvas handler, even when the cursor is over the editor input.
- The editor form and input now use `pointer-events-none` so clicks pass through to the canvas. The parameter suggestion dropdown retains `pointer-events-auto`.
- `handlePointerDown` sets `pointerDown` during placement so the entity click handler can run after placement commit (needed for two-pick angle/distance flows).

**Escape during placement:**
- The input's `onKeyDown` Escape handler now checks `dimensionLabelDragRef.current?.isPlacement`. During placement, Escape deletes the dimension entirely (matching the global handler). After placement, Escape restores the previous value and closes the editor.

**Point priority in dimension tool:**
- `intersectSceneTargets` now checks sketch points and entities BEFORE dimension labels when the dimension tool is active. This prevents existing dimension visuals (extension lines, arrows, sprites) from intercepting clicks meant for endpoints during point-to-point or two-entity workflows.

**Angle dimension — two-pick flow:**
- `dimCreateLine` now stages the entity via `dimensionToolFirstLineRef` so the second click can morph into an angle or distance dimension.
- The two-entity handler deletes the single-entity dimension (`dim-line-{id}`) before creating the two-entity dimension.
- After placement commit, `handlePointerUp` now falls through to entity handling instead of returning, so the second click in a two-pick flow is processed.

**Angle dimension — arc rendering (`viewport.utils.ts`):**
- Arc sweep normalized to (-π, π] and always uses `Math.abs()` — the (uAxis, vAxis) frame is already oriented so positive sweep = short path to endRay. Removed the `ccw` flip that was sending the arc the long way around.
- Arc always starts at angle 0 (= dimensionStart) instead of using the core's `startAngle` as an absolute offset in the (uAxis, vAxis) frame.

**Angle dimension — label dragging:**
- `angleDimensionFrame` fallback path now uses `dimension.arcCenter` (core-provided world-space pivot) instead of trying to compute the pivot from anchors — `anchorStart == dimensionStart` for angle dims, so the anchor-based computation always failed.
- Click-to-select: first click on a dimension label selects it (highlights); re-click on the already-selected dimension starts the drag.
- Minimum arc/label radius dropped from `anchorRadius + 1` (~5) to `2.0`.
- The stored drag position now represents the **label** position (not the arc control point). `displayedSketchDimensions` reverse-computes the arc radius from the label distance so the label tracks the cursor directly without cascading shrink.

**Known issue:** Angle dimension label drag doesn't perfectly follow the mouse cursor direction — the label moves in a slightly different direction than expected, reaching a limit and then going backwards. Needs further investigation.

**Help documentation:**
- Created `polysmith/help/dimension.md` — full reference for the Dimension tool (single-entity, two-entity, placement, editing, expressions).
- Updated `apps/desktop-ui/src/lib/help-index.ts` dimension entry with correct shortcuts and sections.

### Windows Build Fixes

The project was bootstrapped and built successfully on Windows (MSVC 14.44, NMake).
Several cross-platform issues were fixed:

**FreeType submodule** — FreeType 2.14.3 is now a first-class git submodule at
`third_party/freetype` (pinned to tag `VER-2-14-3` from `gitlab.freedesktop.org`).
The configure script (`scripts/configure-occt.mjs`) builds it into `third_party/freetype-build`
and installs to `third_party/freetype-install`, then links OCCT against it via
`-D3RDPARTY_FREETYPE_DIR`. The old manually-placed `third_party/occt/freetype-2.14.3/`
was removed. Run `pnpm deps:sync` to initialize the submodule.

**OCCT `const char*` → `const unsigned char*`** (`third_party/occt/src/StdPrs/StdPrs_BRepFont.cxx:460`) —
FreeType 2.14.3 declares `FT_Outline::tags` as `unsigned char*`, but OCCT 7.8 assigned it to
`const char*`. MSVC rejects the implicit conversion. Fixed to match the actual type.
Upstream OCCT fixed this in commit `7236e83d` (landed on `master`/`OCCT-7.9+` but not `OCCT-7.8`).

**`M_PI` undeclared** (`native/cad-core/CMakeLists.txt`) — MSVC doesn't define `M_PI` in `<cmath>`
without `_USE_MATH_DEFINES`. Added `add_compile_definitions(_USE_MATH_DEFINES)` for MSVC builds.

**Binary output path** (`native/cad-core/CMakeLists.txt`) — MSBuild places binaries in
`build/Debug/` by default. Added `CMAKE_RUNTIME_OUTPUT_DIRECTORY` to put them directly
in `build/`, and updated `build.rs` default path to `build/Debug/cad_core`.

**OCCT DLL PATH** (`apps/desktop-ui/src-tauri/src/cad_core.rs`) — At runtime, `cad_core.exe`
needs OCCT DLLs from `third_party/occt-install/win64/vc14/bin`. The Tauri spawn code now
prepends this directory to `PATH` for the child process on Windows.

**`windows_sys::BOOL`** (`apps/desktop-ui/src-tauri/src/orca_slicer.rs`) — In `windows-sys` 0.61.x,
`BOOL` moved from `Win32::Foundation` to `core::BOOL`. Updated the import.

## 2026-05-27

### 3D Move Timeline Feature

- added a semantic native `move` feature with `target_body_id`, local X/Y/Z
  translation, local X/Y/Z rotation, and `is_pending` parameters
- body replay now resolves the target compiled body, computes a pre-move
  bounding-box-center pivot, applies fixed-order local X/Y/Z rotations plus
  local translation, preserves the body id, and updates the emitted local frame
- added `create_move`, `update_move_parameters`, and `confirm_move` IPC commands
  plus save/load, TypeScript, Zod, and AI command validation/prompt coverage
- extended `viewport_state.bodies[]` with current body center, bounds size, and
  local-frame axes so the desktop UI can place a 3D transform manipulator
- enabled the Modify ribbon Move tool with the standard contextual flow:
  preselected body or pick-body pending panel, right-side numeric transform
  panel, live core preview, confirm/cancel, and timeline edit restore
- added themed viewport move helpers: local-axis translation handles, a free
  center handle, and local-axis rotation rings; drags are RAF-coalesced and go
  through `update_move_parameters`

### Snap Engine Completion & Wiring [DEPRECATED]

> ⚠️ Per [Core-UI-Design-Principles](Core-UI-Design-Principles), this work moves in the wrong direction. Snap is being pulled back to the UI.

**C++ snap engine (`snap_engine.cpp`):**
- added `collect_intersection_candidates` — line-line and line-arc intersection detection with segment clamping
- added `collect_quadrant_candidates` — 0°, 90°, 180°, 270° points on circles
- added `collect_perpendicular_candidates` — cursor-to-line foot projection, clamped to segment
- added `collect_tangent_candidates` — two tangent points per circle, cursor-outside-circle guard
- added `collect_grid_candidates` — nearest grid-intersection snap (1.0-unit grid spacing)
- wired all five new collectors into `resolve_snap()`, gated by the corresponding `SelectionFilter` flags

**C++ wiring (`viewport.h`, `viewport.cpp`, `serialization.cpp`):**
- added `std::vector<SnapCandidate> snap_candidates` to `ViewportState`
- `build_viewport_state()` now pre-computes all position-independent snap targets (endpoints, midpoints, centers) from the active sketch, gated by the document's `SelectionFilter`
- serialized `snap_candidates` as a JSON array in the viewport state payload, mirroring the `SnapCandidate` struct (kind, entity_id, point_id, local_x, local_y, label)

**TypeScript (`ViewportPanel.tsx`, `types/ipc.ts`, `ipcSchema.ts`):**
- added `SnapCandidateEntry` interface and updated `ViewportState` type
- added `snap_candidates` to the Zod schema for viewport state validation
- `sketchSnapCandidates` useMemo now prefers `viewport.snap_candidates` from the core when available; falls back to the legacy TS-side entity-walk builder when the core hasn't emitted candidates
- candidates carry `endpointHostLineId` (endpoints) and `hostLineId` + `tValue` (midpoints) from the core's `entity_id` field, preserving the existing perpendicular-foot and midpoint-anchor tooling

**Architecture impact:**
- snap target enumeration is now owned by the C++ core and gated by the document's `SelectionFilter`
- the TS panel's checkboxes reach the core through `update_selection_filter`; the core echoes the filter in `viewport_state.snap_candidates` and pre-filters candidates
- dynamic position-dependent snaps (tangent, perpendicular, axis lock) remain in TS, gated by the same filter read from `localStorage`

### Snap completeness — missing types added

**SelectionFilter extended (`feature.h`):**
- added `snap_grid_line` (lock to nearest grid line axis) and `snap_polar` (lock to polar angle increments)
- added `polar_angle_degrees` (default 15°) to the filter struct

**Pre-computed snap_candidates (`viewport.cpp`):**
- added `quadrant` — 4 fixed points per circle (0°, 90°, 180°, 270°)
- added `intersection` — all line-line and line-arc intersection points
- added `grid_line` — grid-axis anchors for axis-lock snapping

**Dynamic snap collectors (`snap_engine.cpp`):**
- added `collect_grid_line_candidates` — locks cursor to nearest vertical or horizontal grid line
- added `collect_polar_candidates` — locks cursor to nearest polar angle from a start point
- updated `resolve_snap()` signature with optional `start_x`/`start_y` for polar snap computation

**IPC + serialization (`app.cpp`, `serialization.cpp`):**
- wired `snap_grid_line`, `snap_polar`, `polar_angle_degrees` through `update_selection_filter` command handler
- serialized/deserialized new fields in document state and viewport state JSON

**UI (`SelectionFilterPanel.tsx`):**
- added Grid Line and Polar checkboxes with angle input (5°–90°, step 5°)
- updated `SelectionFilter` interface with new fields

### Dimension tool: point-to-point semantics

**TS (`ViewportPanel.tsx`):**
- clicking a line endpoint now stages the point and waits; clicking the
  *other* endpoint of the same line creates a line-length dimension
  (consistent with clicking the line body)
- clicking a point then a different entity creates a point-to-point
  distance: point→circle-center and point→polygon-center use the target's
  center point; point→other-point uses point_distance
- point→line-body still falls through to entity-to-entity (line_line_distance
  or angle), since line midpoints don't have persistent point IDs
- circle: first click stages the center point (no radius dimension created);
  re-click the same circle to create its radius dimension; click a different
  entity for two-entity distance
- same-line endpoint clicks now work even when the second click hits the
  line body rather than the endpoint sphere

### Trim arc point-ID continuity fix

**C++ (`sketch_feature.cpp`):**
- fixed circle trim: the arc created from a trimmed circle now calls
  `find_coincident_endpoint()` for both start and end positions, reusing
  existing point IDs from touching lines/arcs instead of always generating
  fresh IDs. This lets the profile loop detector chain arc edges with
  their neighbouring lines, so 2-lines-1-arc closed shapes (common after
  tangent-line + circle trim) are detected as extrudable profiles.

### Circle-nearest snap

**TS (`ViewportPanel.tsx`):**
- added circle-nearest snap in `resolveSnappedSketchPoint()`: projects the cursor
  radially onto the nearest circle's circumference. The nearest point is the
  intersection of the center→cursor ray with the circle edge. Gated by
  `snap_nearest` in the effective filter.

**C++ (`snap_engine.cpp`):**
- added `collect_circle_nearest_candidates` — same radial projection logic,
  wired into `resolve_snap()` under the `snap_nearest` gate

**i18n (`en.json`):**
- added `snap.onCircle` = "On circle" label

### Parallel snap + Alt-key object snap override

**Parallel snap (`ViewportPanel.tsx`):**
- added parallel-direction lock in `resolveSnappedSketchPoint()`: when
  `snap_parallel` is on and a line draft is in progress, finds the nearest
  existing line by angle and projects the cursor onto the parallel ray

**Object Snap Override (`ViewportPanel.tsx`):**
- Alt key inverts all snap toggles while held — disabled snap types become
  active and enabled ones become inactive

## 2026-05-26

### Sweep v1

- enhanced Sweep to resolve the selected path entity into a connected non-construction sketch line/arc chain, serialize ordered world-space path segments, and build curved/multi-segment sweeps with an OCCT pipe while preserving the existing straight-line prism path for legacy/simple sweeps
- added a core-owned `sweep` feature with `SweepFeatureParameters` storing the source profile, source path entity, cached path world coordinates, sampled profile loops, and source sketch ids
- implemented `sweep_profile`, `update_sweep_profile`, and `update_sweep_path` IPC commands for real OCCT preview geometry
- wired swept solids through the body compiler and viewport mesh path, plus serialization, IPC builders/hooks/types/schemas, AI command validation, and English UI strings
- added the Create > Sweep toolbar action, contextual Sweep panel, profile/path picking, timeline edit support, and dependency refresh that marks broken profile/path references with warnings instead of crashing
- updated `IPC-Protocol` and `AI-CAD-Command-Language` with the new sweep commands and serialized feature parameters

### Revolve v1

- added a core-owned `revolve` feature with `RevolveFeatureParameters` storing the source profile, source axis line, cached axis world coordinates, sampled profile loops, and angle
- implemented `revolve_profile`, `update_revolve_profile`, `update_revolve_axis`, and `update_revolve_angle` IPC commands for real OCCT preview geometry
- wired revolved solids through the body compiler and viewport mesh path so they behave like other timeline-created bodies
- added the Create > Revolve toolbar action, contextual Revolve panel, profile/axis picking, live angle preview, timeline edit support, IPC builders/hooks/types/schemas, AI command validation, and English UI strings
- extended dependency tracking so profile sketch or axis sketch edits re-resolve the revolve when possible and mark `dependency_broken` with a warning when the source profile or axis line can no longer be rebuilt
- updated `IPC-Protocol` and `AI-CAD-Command-Language` with the new revolve commands and serialized feature parameters

### Loft v1

- added a core-owned `loft` feature with `LoftFeatureParameters { sections[], ruled }`; sections store the source sketch/profile ids, plane frame, and sampled closed-loop profile points
- implemented `loft_profiles`, `update_loft_profiles`, and `update_loft_ruled` IPC commands; v1 supports two or more closed sketch profiles without holes, creates a new body, and uses smooth transitions by default with a ruled toggle
- wired loft solids through the native body compiler using OCCT `BRepOffsetAPI_ThruSections`, so viewport meshes and exports use the same compiled body path as other modeled solids
- extended sketch dependency refresh so dimension edits on source sketches re-resolve loft section profiles where possible; when a source profile disappears, gains unsupported holes, or cannot rebuild, the loft is marked `dependency_broken` with a warning instead of silently producing stale geometry
- added the Create > Loft toolbar action, floating contextual Loft panel, live smooth/ruled preview, timeline edit support, IPC builders/hooks/types/schemas, AI command validation, and English UI strings
- updated `IPC-Protocol` and `AI-CAD-Command-Language` with the new loft commands and serialized feature parameters

## 2026-05-20

### Parametric Parameters & Dimension Formulas

#### Goal
Add a document-scoped parameter table (name → formula expression → resolved value) and allow sketch dimensions to accept formula expressions referencing those parameters.

#### C++ Core
- `parameter.h`: new `ParameterEntry` struct (`name`, `expression`, `resolved_value`, `has_error`, `error_message`)
- `formula_eval.h/.cpp`: recursive-descent expression evaluator supporting `+`, `-`, `*`, `/`, parentheses, unary minus, and parameter name references. Cycle detection via a `resolving` set. `reify_parameters()` iterates parameters to fixpoint.
- `feature.h`: added `expression` field to `SketchDimension`. `DocumentState` gained `parameters` vector in `document.h`.
- `document.h/.cpp`: `add_parameter`, `update_parameter`, `delete_parameter` — CRUD with undo/redo, `reify_parameters`, `reify_dimension_expressions` per sketch, `refresh_history_dependencies`, and `bump_geometry_revision`.
- `sketch_feature.h/.cpp`: `update_sketch_dimension` now accepts optional `expression` parameter. `reify_dimension_expressions()` re-evaluates dimension expressions against the current parameter table.
- `app.cpp`: registered `add_parameter`, `update_parameter`, `delete_parameter` command handlers. Extended `update_sketch_dimension` to accept string expressions — evaluates them against current parameters, passes resolved value + expression to core.
- `serialization.cpp`: `expression` in sketch dimension serialization/deserialization (backward compat: absent → `""`). `parameters` array in `DocumentState` serialization/deserialization (backward compat: absent → `[]`).
- `CMakeLists.txt`: added `formula_eval.cpp`.

#### Protocol / Schema
- `protocol/schema/commands.schema.json`: `add_parameter`, `update_parameter`, `delete_parameter` in command enum.
- `IPC-Protocol`: documented parametric parameters section and dimension expressions.

#### TypeScript — Types & IPC
- `types/ipc.ts`: `ParameterEntry` interface, `AddParameterCommand`, `UpdateParameterCommand`, `DeleteParameterCommand`, extended `UpdateSketchDimensionCommand.value` to `number | string`. `DocumentState.parameters` field.
- `types/geometry/sketch.ts`: `expression` field on `SketchDimensionEntry`.
- `lib/ipcProtocol.ts`: `makeAddParameterCommand`, `makeUpdateParameterCommand`, `makeDeleteParameterCommand` builders. Updated `makeUpdateSketchDimensionCommand` to accept `number | string`.
- `hooks/useCadCore.ts`: `addParameter`, `updateParameter`, `deleteParameter` hooks. Updated `updateSketchDimension` to `number | string`.
- `lib/schemas/ipcSchema.ts`: `expression` on sketch dimension schema (default `""`). `parameters` array on document state schema (default `[]`).

#### Parameters Panel UI
- `layout/ParametersPanel.tsx`: self-contained floating panel with parameter table (Name / Expression / Value columns). Inline editing on click, commit on Enter/blur, escape to cancel. Delete button on hover. "Add Parameter" button creates inline row. Error state rendered in red with tooltip.
- `layout/header/AppHeader.tsx`: `f(x)` button to the right of workspace tabs (Create | Modify | Construct | Sketch). Toggles panel visibility via `parametersPanelOpen` prop.
- `App.tsx`: `parametersPanelOpen` state + `onToggleParametersPanel` wired through to `AppHeader`.
- `i18n/en.json`: `parameters.*` translation keys.

#### Dimension Formula Input
- `ViewportPanel.tsx`: `handleSubmitDimensionEdit` and `handleDimensionDraftChange` now accept both numeric and string values. Numeric values use the existing path; strings are sent as expressions through `updateSketchDimension` for core-side evaluation.

#### Bug Fixes & UX Polish (2026-05-21)

**Parameters panel — premature auto-commit.** The name field's `onBlur` fired when the user clicked into the expression field, sending `addParameter("name", "")` with an empty expression before the user could type a value. Fixed by removing `onBlur` from the name field. Additionally, a `useEffect` that auto-focused the name field was re-running on every `editing` keystroke, stealing focus from the expression field and triggering its `onBlur` → premature commit. Fixed to only focus when switching between rows or entering edit mode, not on every keystroke.

**Dimension editor — live preview flood.** `handleDimensionDraftChange` was sending every keystroke as an expression to the core. Typing a parameter name like "test" sent "t", "te", "tes", "test" in rapid succession, flooding the core with "Unknown parameter" errors for partial names. Originally fixed by only sending numeric values as live preview; expressions were held until Enter.

**Dimension expression live-preview keystroke — debounced.** The "hold until Enter" policy broke parameter-driven dimensioning during initial line/circle/arc/rectangle construction, because there is no Enter step during mouse-drag drafting — the user types a value and clicks to commit. The policy was relaxed to allow expression sends during typing, but partial parameter names flooded the core with "Unknown parameter" errors. Fixed by adding a 300ms debounce: each keystroke resets a timer, the expression is only sent when the user pauses for 300ms. Partial names like "my_" never reach the core; only the completed "my_angle" is sent. The timer is also cleared on cancel so a cancelled edit doesn't fire a stale send.

**Draft dimension parameter resolution.** The draft dimension system (`handleDraftDimensionChange` → `applyDraftDimensionFieldValue`) runs entirely client-side for live preview during line/circle/arc/rectangle construction. It only understood numeric input — typing a parameter name produced NaN, so the preview position never updated and stayed at the mouse-dragged location. Fixed by resolving parameter names against `document.parameters` in `handleDraftDimensionChange` before passing to `applyDraftDimensionField`: if the input matches a parameter name, its `resolved_value` is used for the numeric position computation and label display. The raw expression string is preserved for the persistent dimension editor path that takes over after commit.

**Draft dimension Enter exits line tool.** Pressing Enter in the draft dimension input commits the line, then switches the sketch tool to "select" mode — matching how industry-standard CAD programs end the line command when dimensions are explicitly typed. Mouse click (without Enter) still commits and keeps the line tool active for chained drafting.

**Double-click to break line chain.** Industry-standard CAD tools use double-click at the last endpoint to end the chain but stay in line tool (unchained) — the next click starts a fresh independent line. Two mechanisms: (1) zero-length line guard in the pointer-up handler — when the committed start and end are the same point (within 0.01 units), the line is dropped and the draft is cleared instead of calling `addSketchLine` with degenerate geometry. This prevents "Sketch lines must have non-zero length" errors. (2) `chainBreakRequestedRef` in `handlePointerDown` — tracks click timing and position; when two left-button clicks land within 300ms and 6px of each other while a line draft is active, the flag causes the pointer-up handler to clear the start instead of chaining. After either mechanism fires, the next click begins a fresh independent line.

**TODO: Make double-click timing configurable.** The 300ms threshold is hardcoded. It should be a user-facing setting so people with faster or slower click speeds can tune it to their preference.

**TODO: Right-click as "Enter" (configurable).** In industry-standard CAD, right-click often ends the active tool and returns to select mode. PolySmith should allow configuring right-click behavior (end tool / context menu / both) per tool context. Currently right-click only opens the context menu.

### Help System Foundation

**Help documentation per tool.** Created `help/line.md`, `help/circle.md`, `help/rectangle.md`, `help/parameters.md` — comprehensive user-facing documentation covering activation, interaction modes, dimension fields, keyboard shortcuts, parameter expressions, constraints, and internal implementation notes.

**Help index and popover component.** `apps/desktop-ui/src/lib/help-index.ts` exports a `helpRegistry` mapping tool IDs to structured `HelpEntry` objects (title, summary, sections, shortcuts, activation). `apps/desktop-ui/src/layout/HelpPopover.tsx` renders a floating popover with collapsible sections, a keyboard shortcut table with `<kbd>` styling, and minimal markdown-like rendering (**bold**, `code`). The popover auto-positions relative to an anchor element and flips if near viewport edges. Closes on outside click. Wired through a `?` hotkey.

**TODO: Wire HelpPopover into toolbar and status bar.** The component is built but not yet wired. Each toolbar button should show a small tooltip on hover (using `entry.summary` + `entry.activation`) and open the full popover on long-press or `?` key. The status bar should show the current tool name and be clickable to open help. Future workspace contexts (Slicer, CAM, Drawing) will need their own help entries registered in the helpRegistry.

**TODO: Workspace-aware help.** The top-left workspace dropdown ("Slicer" → future: "CAM", "2D Drawing", etc.) switches toolbars and the main viewport. Help entries should be contextualized per workspace so the help system shows relevant content for the active workspace.

**Dimension editor — `inputMode`.** Changed the persistent dimension editor's `inputMode` from `"decimal"` to `"text"` so `*` and letter characters can be typed for formula expressions.

**Dimension interaction model.** Changed from single-click-immediately-edits to a proper CAD convention:
- First click selects the dimension (highlights it), no editor
- Second click on the same dimension opens the inline value editor
- Right-click on any dimension shows a context menu with "Delete"
- Added `lastClickedDimensionRef` so rapid re-clicks work before the IPC selection round-trip completes
- Added `dimensionId` field to `ViewportContextMenuState` type
- Added `handleDeleteDimensionFromContextMenu` handler
- Added `handleDimensionClick` (renamed from `selectSketchDimensionForEdit`) with select-then-edit logic

### On-Demand Sketch Dimensions

#### Goal
Shapes created by mouse-only drag get **no automatic dimension**. Shapes created with a **typed value** (draft dimension input during preview) keep the dimension. Prevents sketch bloat and over-constraining.

#### Approach
Keep C++ auto-dimension creation, then delete from TypeScript when the user didn't type.

#### C++ Core
- `sketch_feature.h/cpp`: added `delete_sketch_dimension(FeatureEntry&, const std::string&)` — finds dimension by ID, erases from vector, refreshes derived state. Silently ignores missing dimensions (construction lines don't get auto-dims).
- `document.h/cpp`: added `DocumentManager::delete_sketch_dimension` wrapper with undo push, redo clear, core call, geometry revision bump.
- `app.cpp`: registered `delete_sketch_dimension` command handler reading `dimension_id` from payload.
- `serialization.cpp`: added `polygons` array to sketch parameters serialization and deserialization (was missing, causing `TypeError` on TS side).

#### TypeScript — IPC & Types
- `protocol/schema/commands.schema.json`: registered `delete_sketch_dimension` command.
- `types/ipc.ts`: added `DeleteSketchDimensionCommand` interface and `CoreCommand` union entry.
- `types/geometry/sketch.ts`: added `SketchPolygonEntry` type, `polygons` field to `SketchFeatureParameters`, `"polygon_radius"` to `SketchDimensionEntry.kind` union.
- `lib/ipcProtocol.ts`: added `makeDeleteSketchDimensionCommand(dimensionId)`.
- `hooks/useCadCore.ts`: added `deleteSketchDimension` hook.

#### TypeScript — Viewport Logic
- `App.tsx`: passed `onDeleteSketchDimension` callback to `ViewportPanel`.
- `ViewportPanel.tsx`:
  - Added `pendingDimensionDeletionRef`, `deleteSketchDimensionRef`, and `onDeleteSketchDimension` prop.
  - Created centralized `scheduleDimensionDeletion(tool, preCapturedSession?)` helper — single source of truth for the dimension deletion decision. Checks `lockedFields` on the draft session; uses `diameter` for circle (not `radius`, since the circle draft UI only has a diameter field).
  - Post-commit `useEffect` watches `sketchFeature` and deletes auto-dimensions for lines, circles, polygons, and rectangles using the **last entity** in the array (avoids stale-baseline race condition).
  - Set `scheduleDimensionDeletion` in ALL commit paths: `commitDraftDimensionSession`, line chaining snap path, all rectangle/circle/polygon snap variants, and the rectangle corner-corner/center-point snap path that was previously missing.
  - Added `!is_construction` guards so construction geometry (which has no auto-dim) isn't targeted.

#### Dimension ID Format
Auto-dimensions use `dim-<prefix>-<entity_id>`: `dim-line-line-1`, `dim-circle-circle-1`, `dim-polygon-polygon-1`.

#### Bugs Encountered and Fixed

1. **`polygons` missing from C++ serialization** — the `polygons` field was in the C++ struct but never serialized to JSON. TS access to `params.polygons.length` threw `TypeError`, crashing the commit function before the IPC was sent. Fixed by adding `polygons` to both `to_payload` and `from_payload` in `serialization.cpp`.

2. **Circle `lockedFields.radius` doesn't exist** — `draftSessionFields("circle")` returns only `["diameter"]`. Checking `!session.lockedFields.radius` was always true (radius is never locked), but the actual relevant field is `diameter`. Fixed by checking only `lockedFields.diameter` for circles.

3. **Null session for click-based commits** — for click-based creation (2-point circle, etc.), `draftDimensionSessionRef.current` can be null. The guard `dSession?.tool === "circle"` failed when `dSession` was null. Fixed by removing the tool check and using `!dSession?.lockedFields.<field>` directly — with null session this evaluates to `!undefined` = `true`.

4. **Line chaining used wrong session** — in the line chaining snap path, `draftDimensionSessionRef.current` was replaced with a fresh session BEFORE reading `lockedFields`. The new session always has `lockedFields: {}`, so deletion never triggered. Fixed by capturing `oldSession` before creating the replacement session and passing it as `preCapturedSession` to `scheduleDimensionDeletion`.

5. **Stale `fromLineCount` race condition** — the baseline entity count was captured from `sketchFeature` during the event handler, which reflects the CURRENT React render. When clicking rapidly (chained lines), React hadn't re-rendered from the previous commit, so `fromLineCount` was stale, targeting the wrong entity. Fixed by using the **last entity** in the array (`array[array.length - 1]`) instead of a baseline count.

6. **Split commit paths** — shape commits can go through `commitDraftDimensionSession` (Enter/submit) OR the snap handler in `handlePointerUp` (click-based). Initially only `commitDraftDimensionSession` was handled, causing clicks to silently bypass deletion. Fixed by calling `scheduleDimensionDeletion` from EVERY commit path. The centralized helper prevents drift between paths.

#### Documentation
- `Sketch-Tool-Implementation`: comprehensive guide for implementing new sketch tools, covering all files to touch, the two commit paths, dimension deletion integration, and all pitfalls discovered.

## 2026-05-19

### Sketcher UI Overhaul — Split Buttons, Rectangle/Circle/Polygon Variants

#### UI Framework
- created reusable `SplitToolButton` component with icon + chevron dropdown for tool variant selection
- redesigned SketchToolbar: rectangle (2-point / center-point / 3-point), circle (center+radius / 2-point / 3-point / tangent stubs), arc (3-point / center+start+end), polygon (circumscribed / inscribed / edge)
- added `PolygonIcon` SVG to ToolBarIcons

#### Polygon Tool (full-stack)
- C++ core: `SketchPolygon` struct in `feature.h`, `add_sketch_polygon` in `sketch_feature.cpp` with inscribed / circumscribed / edge math, `DocumentManager` wrapper, viewport primitive builder `make_sketch_polygon_primitive` computing world-space corners
- IPC: `add_sketch_polygon` command registered in `commands.schema.json`, dispatched in `app.cpp`
- TS types: `PolygonToolMode`, `ViewportSketchPolygon`, `SketchPolygonScene`
- Three.js rendering: `buildSketchPolygonObject` in `viewport.utils.ts`, closed `THREE.Line` loop from corner arrays
- Serialization: `to_payload` for `ViewportSketchPolygonPrimitive` + viewport state emission in `serialization.cpp`
- Zod schema: `sketch_polygons` field with `.default([])`, `active_sketch_tool` and `active_tool` enums extended with `"polygon"`
- Polygon radius dimension: `polygon_radius` kind created in `add_sketch_polygon`, emitted by viewport builder
- Polygon orientation: click-aligned for all three modes
- Viewport event handling: polygon tool added to `handlePointerDown` (sets lineDraftStartRef) and `handlePointerUp` (draft commit), also handled in drag session fallback
- Tool validation: `is_supported_sketch_tool` and `validate_tool` extended with `"polygon"`

#### Circle Tool
- 2-point circle: center = midpoint, radius = half distance between two diameter endpoints
- 3-point circle: circumcenter computed from three points via perpendicular bisectors
- tangent circles: dropdown entries reserved for future core support

#### Rectangle Tool
- 3-point rectangle: three-click flow — corner, second corner of first edge, perpendicular offset point

#### Bug Fixes
- `document.cpp` polygon handler was setting `active_sketch_tool = "circle"` (copy-paste error) → corrected to `"polygon"`
- `serialization.cpp` was missing `sketch_polygons` JSON emission → polygons invisible in viewport

#### Documentation
- `ai-cad-command-language.md`: documented `add_sketch_polygon` with all three modes
- `ipc-protocol.md`: added polygon command reference + viewport_state entry
- updated `sketcher-improvements.md` and `sketcher-progress-report.md` (working notes)

## 2026-04-16

### Architecture and Protocol

- established a strict JSON IPC path between UI and native core
- moved native CAD startup, document handling, and protocol logic out of `main.cpp`
- moved Tauri process management and protocol forwarding out of `main.rs`
- documented roadmap, protocol direction, and onboarding updates in `wiki/`

### Core Document Foundation

- added document creation and document state queries
- added session state queries
- made the native core the source of truth for document and feature history state

### First Modeling and Viewport Slices

- added `add_box_feature`
- added `update_box_feature`
- added viewport snapshots derived from core-owned feature data
- rendered viewport state in the UI as a lightweight SVG wireframe preview

### Selection and Editing Loop

- added core-owned feature selection
- synchronized selection between feature browser, timeline, and viewport
- added rename and delete behavior for features
- added undo and redo in the native core through snapshot history
- added a second primitive, `cylinder`, through the core, protocol, viewport, and UI forms

### UI Rebuild

- adopted the `Midnight Carbon` design direction from [Design-System](Design-System)
- added Tailwind-based styling and font setup
- rebuilt the desktop shell into a more CAD-like workspace layout
- introduced a top mode header, floating command bar, side panels, and bottom feature timeline

### Current Focus

- replaced the SVG debug viewport with a focused `three`-based 3D renderer spike in the UI
- added a renderer-facing scene adapter so the viewport still renders strictly from core-owned snapshot data
- kept viewport selection on the existing IPC feature-selection flow while adding orbit, pan, and zoom controls
- extended the viewport snapshot with core-owned primitive centers and scene bounds for renderer-facing camera framing
- added fit-view and hover feedback to make the 3D viewport feel more usable without moving behavior into React
- added core-owned origin reference planes and axes so the viewport can render CAD-style construction geometry
- added reference-plane selection and a first `start_sketch_on_plane` command stub to establish the sketch entry flow
- turned sketching into a real first-pass workflow by creating core-owned sketch features on planes
- added a first sketch entity, `line`, created from two viewport clicks and rendered back from the core snapshot
- extended sketching with core-owned tool state, viewport snapping, rectangle and circle creation, and selectable sketch entities
- added minimal inferred horizontal and vertical line hints in the core as a lightweight first step toward sketch constraints
- split sketch mode into explicit drawing and selection behavior, including chained line creation and `Escape` to return to selection mode
- added editable sketch lines and circles in the inspector, visible sketch points in the viewport, and first explicit horizontal/vertical line constraints
- added derived closed sketch profile detection in the core plus selectable profile overlays in the viewport
- added a first `extrude_profile` command that turns rectangular profiles into box-like extrudes and XY circular profiles into cylinders
- widened closed-profile detection from rectangle-only cases to arbitrary clean closed line loops and rendered those extrudes as polygonal prisms in the viewport
- added core-derived sketch dimensions to the viewport so active sketches now show line lengths and circle radii directly in the 3D sketch view
- promoted sketch dimensions into core-owned sketch data and added a first `update_sketch_dimension` IPC command for driving line length and circle radius
- kept the viewport on core-owned dimension snapshots while adding a minimal inspector path to edit those driving values from the UI
- added explicit core-owned sketch dimension selection plus a `select_sketch_dimension` IPC path so viewport overlays can be selected directly and highlighted
- added a first in-viewport dimension editor with autofocus and keyboard-friendly editing while reducing duplicate inspector dimension controls during viewport editing
- added a first solver-lite propagation pass for connected sketch lines so moving or redimensioning a shared endpoint also updates coincident neighbors and re-applies horizontal/vertical line constraints through that chain
- stabilized shared sketch corners further by snapping added, edited, constrained, and dimension-driven line endpoints onto existing coincident endpoints in the core before propagation runs
- promoted sketch line endpoint connectivity from coordinate-only inference to explicit internal point ids so connected redimensioning and constraint propagation can follow stable shared topology
- added a first cross-line `equal_length` sketch relation in the core and re-applied it through the existing line edit, constraint, and dimension-driving flows
- moved sketch line constraints into the top ribbon with a dedicated sketch constraints section, keeping the UI as intent-only while the core owns constraint and relation state
- shifted sketch constraints to an armed click flow in the UI so horizontal, vertical, clear, and equal-length constraints are chosen from the ribbon and then applied by clicking one or two sketch lines in the viewport
- added core-owned viewport constraint markers for sketch lines and equal-length relations, including direct badge-click clearing through the existing constraint commands
- tightened equal-length propagation so relation-driven updates also re-propagate shared start-point changes caused by snapping or connected geometry
- added a first solver-lite `perpendicular` sketch relation with the same armed two-line workflow as equal length and core-owned perpendicular viewport markers
- kept perpendicular behavior intentionally narrow by preserving the driven line start point and length while rejecting setups that conflict with direct horizontal or vertical axis constraints
- added a first solver-lite `parallel` sketch relation with the same armed two-line workflow and core-owned parallel viewport markers
- kept parallel behavior intentionally narrow by preserving the driven line start point and length while rejecting setups that conflict with direct horizontal or vertical axis constraints
- added an explicit endpoint-only `coincident` sketch tool so the UI can pick real core-owned endpoint ids and ask the native sketch core to merge those points through IPC
- kept coincidence solver-lite by making it a direct point-id merge in the native core, which now preserves connected redimensioning behavior without introducing a separate removable point-constraint model yet
- added a focused `export_document` IPC spike that writes a real STEP file from core-owned feature history
- kept export in the native core by rebuilding solid-producing OCCT shapes there and returning a `document_exported` event to the UI
- generalize the selected-feature inspector beyond box-only editing
- keep viewport data derived from the native core
- continue expanding the design system while preserving architecture boundaries
- added core-owned planar solid-face snapshots for primitive picking in the viewport
- added `select_face` and `start_sketch_on_face` IPC commands so the UI can select a face and start a sketch from core-owned face identity
- kept face-to-sketch placement in the native core by deriving a sketch plane frame from the selected face before creating the sketch feature
- fixed the face-sketch relay so the UI now passes the core-emitted face plane frame back into `start_sketch_on_face`, which keeps sketch clicks and dimension labels on the chosen face
- preserved the sketch plane frame through closed-profile detection and extrusion so face-based profile overlays and extruded bodies stay on the selected face instead of snapping to a perpendicular origin plane
- promoted polygon profile detection to use core-owned shared sketch point ids as the primary topology source, which makes closed-loop detection more robust when coincident endpoints stay connected through redimensioning and point merges
- promoted sketch points into explicit core-owned records and added `select_sketch_point` so the viewport can select stable point ids through IPC instead of fabricating point state in React
- promoted sketch profiles into stored core-owned region data on the sketch feature so selection, viewport rendering, and extrusion read cached regions instead of re-deriving them ad hoc
- kept redimensioning and coincident merges on the native side while rebuilding stored sketch points and profiles after sketch edits, which makes closed loops more resilient under parametric edits
- added a minimal core-owned fixed-point relation with `set_sketch_point_fixed`, fixed-point viewport badges, and point-aware inspector actions so point selection now drives a real parametric edit flow
- kept fixed-point behavior solver-lite in the native core by preserving fixed flags through point rebuilds and coincident merges while driving line-length edits from the unfixed endpoint whenever possible
- added point-driven sketch editing through `update_sketch_point`, tightened fixed-point preservation across line edits and solver-lite relations, and refreshed profile-linked extrude parameters when source sketch profiles change
- added editable extrude depth through a core-owned `update_extrude_depth` IPC command and an inspector form so a selected extrude feature can be redimensioned without rebuilding from the source sketch
- adopted a contextual modeling select-action-preview-confirm pattern across the UI: hoverable solid faces with face hover highlighting, double-click on any face to start a sketch, world-aligned camera framing on sketch entry, a subtle frameless inline dimension input that auto-dismisses on Enter, and an `E` hotkey that triggers a floating extrude preview panel driving live `update_extrude_depth` previews with confirm/cancel; documented the pattern as binding in `Contextual-Modeling-Workflow` so future contributions follow the same flow
- stabilized sketch UX further: the camera now reframes only on sketch plane transitions instead of every viewport snapshot, the extrude preview panel debounces depth previews so the inspector no longer needs its own depth form, profiles can be selected and extruded outside an active sketch via relaxed `select_sketch_profile` and `extrude_profile`, finished sketches can be reopened through a new `reenter_sketch` IPC command, and the document browser was rebuilt as a CAD-style collapsible hierarchy with Origin / Sketches / Bodies categories, compact icon-and-name rows, and per-row plus per-category eye toggles that drive UI-side viewport visibility filtering
- fixed the live extrude depth bug at its root: the Tauri IPC bridge is fire-and-forget, so reading the document store immediately after `await sendCoreCommand(...)` returned stale state and the floating Extrude panel was driving `update_extrude_depth` on the wrong feature id; introduced an `awaitDocumentChange` helper on the store and used it to capture the freshly-created extrude feature id before opening the action panel
- shipped binary STL export through a new core `export_document_as_stl` (BRepMesh_IncrementalMesh + StlAPI_Writer), an `export_document_stl` IPC command, and an Export STL button in the header; the existing `document_exported` reply distinguishes formats via its `format` field
- added Cmd/Ctrl+Z, Cmd/Ctrl+Shift+Z, and Cmd/Ctrl+Y hotkeys for undo/redo at the App level, gated by typing-target detection and core-reported `can_undo`/`can_redo` so users can iterate without reaching for the header buttons
- refreshed `V1-Roadmap` to reflect actual project state and a tiered next-feature plan (cut extrude, save/load, fillet/chamfer with edge selection, etc.)
- shipped native document persistence: a new `document_from_payload` deserializer mirrors the existing `to_payload`, `DocumentManager::save_document_to_path` / `load_document_from_path` write and reload `.polysmith` JSON files, ID counters are restored from the loaded feature/sketch ids, undo/redo stacks are cleared on load, and new `save_document` / `load_document` IPC commands plus an Open and Save header pair complete the flow end-to-end
- added a contextual modeling Project sketch tool: a new core `face_geometry` module computes world-space face outlines for extrude features that carry a `plane_frame` (rectangle and circle profiles, base/top and four side rectangles), `DocumentManager::project_face_into_sketch` projects the outline onto the active sketch plane and inserts fixed-endpoint sketch lines (or a sketch circle for circular caps), and the SketchToolPanel exposes a "Project selected face" button gated by face selection. Polygon-extrude side faces and legacy box/cylinder features are explicitly rejected for v1.
- compacted the AppHeader: File and Edit buttons collapsed into dropdown menus while Start Core and the session indicator stayed inline, freeing horizontal space for upcoming feature buttons.
- introduced cut/join extrude and a true mesh primitive end-to-end. New core modules `feature_shape` (shared OCCT solid builders) and `body_compiler` walk `feature_history`, compose bodies via `BRepAlgoAPI_Fuse` / `BRepAlgoAPI_Cut` based on each extrude's new `mode` field (`new_body | join | cut`), and tessellate the resulting bodies with `BRepMesh_IncrementalMesh`. `viewport.cpp` emits a new `ViewportMeshPrimitive` array and suppresses legacy primitives whose feature ids were consumed by booleans, so we never double-render. `export.cpp` now delegates shape collection to the same body compiler so STEP and STL exports honor cut/join. The IPC schema gained a new `update_extrude_mode` command and the `extrude_profile` command accepts an optional `mode` payload field; `ExtrudePreviewPanel` exposes a New body / Join / Cut segmented control wired through `useCadCore.updateExtrudeMode`. The three.js renderer ships a `MeshScenePrimitive` variant that uploads the core's positions/normals/indices straight into a `BufferGeometry`. v1 always targets the most recent body for booleans; explicit body picking remains a follow-up.
- shipped edge selection plumbing as the first slice of Tier 2 (prerequisite for fillet/chamfer/measure). The body compiler's per-body OCCT shapes are walked with `TopExp::MapShapes(TopAbs_EDGE)` and each unique edge is sampled into a flat world-space polyline (`BRepAdaptor_Curve` + `GCPnts_QuasiUniformDeflection`, with straight segments staying as 2-point lines). The viewport state grew a new `edges: [{id, owner_body_id, kind, points[], is_selected}]` array with stable ids of the form `<owner_body_id>:edge:<index>`. `DocumentState.selected_edge_id` and `DocumentManager::select_edge` round-trip through serializer + IPC schema + `select_edge` command + TS types/zod/builders/`useCadCore.selectEdge`. The viewport renderer materializes each edge as a `THREE.Line` with `userData.edgeId`, picks them with a tightened `Raycaster.params.Line.threshold` ahead of face raycasts (so edges that sit on faces stay grabbable), and dispatches `selectEdge` on click. Selection clears alongside face selection on every other selection-mutation path so nothing else accidentally lights up. Vertex selection and fillet/chamfer remain follow-ups.
- shipped vertex selection plumbing alongside fillet & chamfer features, closing Tier 2's selection layer and landing the first real body-modifying ops on top of edges. Vertex selection mirrors edge selection: the body compiler's per-body OCCT shapes are walked with `TopExp::MapShapes(TopAbs_VERTEX)` and each unique vertex is emitted as `viewport_state.vertices: [{id, owner_body_id, position, is_selected}]` with ids of the form `<owner_body_id>:vertex:<index>`; `DocumentState.selected_vertex_id` and `DocumentManager::select_vertex` round-trip through serializer + IPC schema + `select_vertex` command + TS types/zod/builders/`useCadCore.selectVertex`; the renderer materializes each vertex as a small `THREE.SphereGeometry` mesh (`renderOrder = 2`, `depthTest = false` so it always reads through edges and faces) and the raycaster picks vertices first, then edges, then faces. Fillet and chamfer arrived as new body-modifying feature kinds: `FilletFeatureParameters { target_body_id, edge_ids[], radius }` and `ChamferFeatureParameters { target_body_id, edge_ids[], distance }` round-trip through `to_payload` / `feature_entry_from_payload` and are applied during body compilation via `BRepFilletAPI_MakeFillet` / `BRepFilletAPI_MakeChamfer` against the target body's edges (re-resolved via `TopExp::MapShapes(TopAbs_EDGE)` on the live body shape; failures degrade to the unmodified body so the document keeps rendering). New `create_fillet` / `update_fillet_radius` / `create_chamfer` / `update_chamfer_distance` IPC commands feed `DocumentManager::create_fillet` / `update_fillet_radius` / `create_chamfer` / `update_chamfer_distance`. The UI exposes contextual modeling hotkey `F` (fillet) and `C` (chamfer) on a selected edge: the core synchronously creates the feature with a 1mm default and the `EdgeOpPreviewPanel` (a single shared component parameterized by title and value label) drives live preview via the update commands and Confirm / Cancel (cancel = undo). Edge ids inside fillet/chamfer features are preserved from the moment the user picked them; the body compiler resolves them on-demand against the body's current shape, which keeps later parametric edits (e.g. depth changes upstream) from invalidating the feature unless the topology genuinely shifts.
- shipped explicit target-body selection for boolean extrudes. `ExtrudeFeatureParameters` gained an optional `target_body_id`; the body compiler honors it when the requested body still exists in the current accumulator and otherwise falls back to the most recent body, and the targeted body is bumped to the front of the "most recent" queue so subsequent default-target booleans build on top of it. New `update_extrude_target_body` IPC command (with `extrude_profile` also accepting an optional `target_body_id`) and matching builder/hook entries thread the choice end-to-end. `viewport_state.bodies: [{id, label}]` exposes the available bodies (root feature ids, human-readable labels) so the `ExtrudePreviewPanel` can render a "Target body" dropdown when there's more than one candidate; the in-progress extrude itself is filtered out of the option list. Single-body workflows still see no picker and keep working unchanged.

## 2026-05-06

### Sketch Arcs (v1)

- shipped a first-class sketch arc primitive end-to-end. New core `SketchArc` struct stores `start_point_id` / `end_point_id` plus cached `(center, radius, ccw)` and the world-space endpoint coords; arc endpoints participate in the shared SketchPoint graph (rebuilt with `kind="endpoint"` and `is_fixed=true` for v1). `add_sketch_arc` constructor reuses `find_coincident_endpoint` so arcs and lines share endpoint ids when their endpoints meet — required for closed-loop profile detection.
- arc creation supports two contextual modeling modes via a single `add_sketch_arc { start, end, anchor, mode }` IPC command:
  - `three_point`: anchor lies on the arc; center is the circumcenter of (start, anchor, end). Default mode.
  - `center_start_end`: anchor is the center; end is snapped onto the resulting circle.
    Mode validation and degenerate-input rejection (colinear / zero radius) live in `DocumentManager::add_sketch_arc`.
- `sketch_profile.cpp` was generalized from a line-only walker to a `ProfileEdge` graph that walks lines and arcs uniformly. Arc edges sample interior points into `profile.points` so OCCT extrudes the resulting polygon as a clean curved boundary; sample order inverts when an arc is traversed end→start. New regression test `test_detects_polygon_loop_with_line_and_arc_edges` in `cad_core_sketch_profile_test` covers a stadium-half closed loop (3 lines + 1 semicircle).
- viewport emission added: `make_sketch_arc_primitive` ships a `ViewportSketchArcPrimitive` with world-space start/end/center, radius, ccw, plus the standard `is_selected` / `is_construction` / `is_preview` flags. The UI's `buildSketchArcObject` projects those world coords back into the sketch plane's local 2D frame to recover start/end angles, then samples 64 segments along the swept direction (matching `buildSketchCircleObject`'s resolution). Same plane-frame resolution as circles — face-based sketches use the live frame, ref-plane sketches fall back to the legacy axis mapping.
- UI tool flow: arc placement is three clicks. First click reuses `lineDraftStartRef` (so the start-snap pipeline is shared with line/rect/circle); second click stores the end in `arcSecondPointRef`; third click resolves the anchor and dispatches `addSketchArc`. State resets on tool switch and Escape. `SketchToolbar` enables the Arc button and renders a 3-point | Center segmented control (visible only while the arc tool is active); `arcToolMode` is owned by `App.tsx` and threaded through `AppHeader`.
- v1 limitations (deliberate): arc endpoints are `is_fixed=true` so they can't be dragged after creation — delete + redraw to reshape; no tangent / coincident / equal-radius constraints involving arcs; no construction-arc toggle in the UI yet (the kernel honors the field); Mirror tool ignores arcs; profile sampling uses a fixed `kArcSampleSegments=16`. Reshape, constraints, and dimension drive are natural follow-ups.

### Lessons for Future Agents — Schema Drift

While shipping arcs, three classes of bug surfaced in the Zod schemas at the IPC boundary; worth flagging because they will recur for every new entity / tool added in the future.

- `apps/desktop-ui/src/lib/schemas/ipcSchema.ts` is the source of truth on the UI side. **Zod silently strips object keys that aren't in the schema**, even when the underlying TS interface declares them, and the React tree will then crash on a `.filter()` over the resulting `undefined`. New viewport / document fields must be added to the schema _and_ the TS interface together. Always default new array fields to `[]` so older cores parse cleanly.
- Zod **rejects enum values not in the union** rather than passing them through. New `SketchTool` values, profile kinds, dimension kinds, etc. must be added to every relevant `z.enum([...])` site (often two: document-level and per-feature). When the enum reject happens on a _response_ (not a command), the UI silently keeps its previous state — which manifests as "the button click did nothing" rather than as a visible error.
- New sketch tool strings must also be added to the C++ allowlist in **two places**: `is_supported_sketch_tool` in `core/document.cpp` and `validate_tool` in `core/sketch_feature.cpp`. The first guards the IPC command boundary; the second guards the feature-level state mutation.

When adding a new entity, grep `ipcSchema.ts` for the union literally and walk every match. A future cross-checker test that diffs C++ `to_payload(...)` output keys against the Zod schema would prevent the strip-on-validate failure mode entirely; out of scope for now but flagged.

### Parametric Sketch Fillets (v1)

- shipped a parametric corner fillet for 2D sketches end-to-end. New core `SketchFillet` struct on `SketchFeatureParameters` carries `corner_point_id`, cached `corner_x`/`corner_y`, the two filleted line ids, the generated `trim_a_point_id` / `trim_b_point_id` / `arc_id`, and the user-controlled `radius`. Each fillet "owns" its generated arc and trim points but its inputs are still real `SketchLine`s — the recompute pass keeps them in sync.
- recompute is hooked into the existing post-edit pipeline: `enforce_sketch_fillets` runs inside `refresh_sketch_derived_state`, after the anchor / tangent passes (so it sees the latest line endpoints) and _before_ `rebuild_sketch_points` (so the rebuilt points table reads the up-to-date arc / trim coords). For each fillet it solves the virtual corner = intersection of the two filleted lines extended through their trim endpoints, recomputes trim distance `d = r / tan(theta/2)` and arc center along the angle bisector at `r / sin(theta/2)`, and writes the new geometry back onto the lines / arc. If the configuration becomes invalid (lines parallel, radius too large, near-180° angle) the pass _skips_ that fillet rather than corrupting partial state — the previous frame's geometry survives and the user can drag the lines back into validity. The fillet is preserved either way.
- `add_sketch_fillet` validates strictly (corner shared by both lines, lines distinct + non-parallel, radius fits, no other fillet already at this corner), allocates two new fixed `SketchPoint`s + a generated `SketchArc`, mutates each line's filleted endpoint to reference the new trim point, and records the fillet. `update_sketch_fillet_radius` is a one-liner that rewrites `radius` and re-runs the recompute. `delete_sketch_fillet` reads the fillet's cached corner coords and restores each line's filleted endpoint back to `corner_point_id` before removing the generated arc + the fillet record (the trim points fall off via the next `rebuild_sketch_points` pass).
- `corner_x`/`corner_y` are denormalized onto the fillet specifically so `rebuild_sketch_points` can re-emit the corner point even after `add_sketch_fillet` has mutated both lines to reference trim points instead. Without this cache the corner would silently drop out of the points table the moment no other entity referenced it (e.g. a 4-corner rectangle), and `delete_sketch_fillet` would have nowhere to read the restore coords from. The cache is refreshed by `enforce_sketch_fillets` on every recompute so the round-trip works under arbitrary line edits.
- IPC: `add_sketch_fillet`, `update_sketch_fillet_radius`, `delete_sketch_fillet` route through `app.cpp` to matching `DocumentManager` methods. `is_supported_sketch_tool` and `validate_tool` both gained `"fillet"`. Document state round-trips `feature_history[].sketch_parameters.fillets[]` (with all eight fields including the cached corner coords) so save / load preserves the parametric model. Tests in `cad_core_sketch_profile_test` cover create+trim, radius update re-deriving geometry, delete restoring the corner, and the oversized-radius rejection path.
- UI: new `SketchFilletEntry` interface + `fillets` field on the document state TS interface and Zod schema (`.default([])` so older cores parse cleanly). New `makeAddSketchFilletCommand` / `makeUpdateSketchFilletRadiusCommand` / `makeDeleteSketchFilletCommand` builders + `addSketchFillet` / `updateSketchFilletRadius` / `deleteSketchFillet` thin wrappers in `useCadCore`. `"fillet"` added to the `Shape2D` union (and therefore the `SketchTool` union) plus both `active_sketch_tool` enums in the Zod schema and both C++ allowlists. The Fillet button in `SketchToolbar` is enabled and shares the existing `FilletIcon` with the 3D fillet feature — the visual is identical and the tools are mutually exclusive (3D fillet requires an edge selection; 2D fillet requires an active sketch).
- Floating panel: new `SketchFilletPanel` mirrors `EdgeOpPreviewPanel`'s debounced-numeric-input pattern but is a separate component because the 2D fillet's input model is single-corner, not multi-edge. The `ViewportPanel`'s pointermove / click handler grew a `fillet`-tool branch that, on click, snaps to the nearest sketch point, finds incident non-construction lines, and rejects (silently) anything that isn't an exactly-two-line corner. Eligible clicks fire `addSketchFillet` with a 5mm default radius; `App.tsx` watches the next document update for a freshly added fillet and opens the panel pointing at its real id. Confirm closes; Cancel calls `deleteSketchFillet` to undo the create cleanly.
- v1 limitations (deliberate): only line-line corners (no line-arc, arc-arc); no live dashed pre-click preview while hovering corners (the create-then-edit flow gives a real-geometry preview as soon as the user clicks); no UI to edit an existing committed fillet (the panel only opens during the create flow — re-editing requires undo + redo for now); the default 5mm radius isn't smart-fit, so for tiny sketches the user must dial down before the core accepts the create. All natural follow-ups.

### Parametric Offset Construction Planes (v1)

- shipped a contextual modeling parametric offset construction plane end-to-end. New core `ConstructionPlaneFeatureParameters` struct on `FeatureEntry` carries `source_plane_id`, signed `offset` (mm), and a cached world-space `plane_frame`. New `core/construction_plane_feature.{h,cpp}` owns the creation / update / frame-derivation logic; the offset slides the source frame along its own normal, leaving the basis vectors aligned with the source.
- accepted source kinds: origin reference planes (`ref-plane-xy/yz/xz`), other construction-plane feature ids (chained offsets), and planar body face ids of the form `<body_id>:face:<index>`. Resolution lives in a new public `resolve_plane_source_frame(document, source_id)` helper exposed from `core/refresh_dependents.h`. The walker in `refresh_history_dependencies` now re-runs every construction plane's frame in topological order before the sketch pass, so chained planes / face-source planes update cleanly under any upstream geometry edit.
- new IPC commands: `create_offset_plane { source_plane_id, offset }` validates the source via the resolver and pushes a fresh `construction_plane` feature; `update_offset_plane { feature_id, offset }` rewrites the offset and re-derives the frame from the current source. `update_offset_plane` deliberately does _not_ push an undo step (mirrors `update_fillet_radius`), so a single `undo()` from the panel's Cancel rolls back the whole session.
- viewport: extended `ViewportReferencePlane` with an optional `plane_frame` and an `orientation = "custom"` value. Construction planes get emitted alongside the three origin planes, keeping selection / active-sketch-plane highlighting plumbing unchanged. The renderer's `buildReferencePlaneObject` builds a 4x4 basis matrix from the frame and applies it to the `PlaneGeometry`, so any orientation lands at the right world position without per-axis special cases.
- sketch integration: widened `is_origin_plane_reference` callsites (`select_reference`, `start_sketch_on_plane`) to a new `is_selectable_plane_reference(document, id)` predicate. When the user starts a sketch on a construction plane the core resolves the plane's frame and threads it into the sketch as `plane_frame`, so existing face-based-sketch machinery (profile detection on the frame, face-based extrudes, dimension placement) handles construction-plane sketches with no further changes.
- parametric chain: `refresh_history_dependencies` now walks `construction_plane → sketch → extrude` in one pass. Editing the offset on a construction plane re-derives every downstream sketch's plane frame, and that propagates into the consuming extrude's `extrude_parameters.plane_frame` via the existing extrude-from-sketch step. End result: editing the construction plane's offset moves its sketches and their extruded bodies in lockstep, matching the request "if I make a plane, then I make sketches and then I go back to move the plane again, my sketch should move with the plane".
- UI: new `Offset Plane` button in the Construct ribbon (replacing the disabled placeholder); new `OffsetPlanePanel` component (contextual modeling two-phase pending → active flow, debounced numeric input, Enter / Esc handlers). App-level state mirrors the fillet/chamfer pattern: clicking the button with no plane / face selected opens the panel in pending phase and the next plane / planar-face click in the viewport calls `create_offset_plane` with the currently-typed offset; an already-selected plane / face short-circuits straight to active phase. The panel's `sourceSummary` uses friendly names ("XY plane", "Top face", or the construction plane's user-facing label) per the AGENTS.md UI Copy Rules — internal ids never reach the user.
- extended offset construction planes to accept sketch profiles as sources. `resolve_plane_source_frame` now resolves a profile id to its owning sketch plane, centered on the profile region, so both select-then-invoke and pending-panel profile clicks create parametric offset planes without adding a separate IPC command.
- added Midplane and Tangent Plane construction tools. `ConstructionPlaneFeatureParameters` now carries a `plane_type` plus source id list so offset, midplane, and tangent planes share the same feature kind and viewport rendering path. New IPC commands `create_midplane` and `create_tangent_plane` create planes from two parallel plane-like sources or a body face tangent frame respectively; dependency refresh re-resolves their sources on recompute.
- added Plane at Angle as another `construction_plane` variant. The feature stores a plane-like source, a linear axis source, and `angle_degrees`; the core re-resolves sketch-line axes and body line-edge axes during dependency refresh, then derives the cached frame by rotating the source normal around the axis. New IPC commands `create_angle_plane` and `update_angle_plane` drive the contextual Construct toolbar flow.
- added the first Shell body-modifying feature. `ShellFeatureParameters` stores the target body, removed face ids, thickness, and pending flag; body compilation applies OCCT `BRepOffsetAPI_MakeThickSolid` against the current target shape and falls back to the unchanged body on offset failure. The Modify toolbar now opens a contextual Shell panel with pending face pick, live `update_shell_thickness`, `confirm_shell`, and cancel-through-undo.
- hierarchy: `DocumentHierarchyPanel` gained a new `Construction` category between `Origin` and `Sketches`, listing every `construction_plane` feature with a parallelogram glyph (new `ConstructionPlaneIcon` in `header/ToolBarIcons.tsx`). Clicking a construction plane in the hierarchy dispatches `select_reference` (not `select_feature`) so it lights up in the viewport and the Sketch button enables. The Construction category participates in per-category visibility hides; the per-feature visibility toggle hides the construction plane in the viewport and any sketches anchored on it follow via the existing `hiddenSketchPlaneIds` grouping.
- protocol / schema / docs: added the two new commands to `protocol/schema/commands.schema.json`, documented them and the new `viewport_state.reference_planes[].plane_frame` field in `IPC-Protocol`, and updated `findDependents` so deleting a construction plane (or any plane it sources from) surfaces a "this will break N downstream features" prompt. Round-trip serialization for `construction_plane_parameters` is symmetric with the other feature kinds; older `.polysmith` saves load cleanly because the field defaults to null.
- v1 limitations (deliberate): no in-panel "Edit" entry from the timeline yet (the user undoes + redoes to revisit the offset for now); no Mid-plane / Axis / Point construct features (still placeholders); the panel's Cancel collapses to a single `undo()` which won't separately revert older live offset edits if the panel is reopened — acceptable because v1 only opens the panel during creation. All natural follow-ups.

### Construction Axes and Points (v1)

- added `construction_axis` and `construction_point` feature kinds. Axes are created from sketch lines or straight body edges; points are created from sketch points or body vertices. Both feature kinds store their source id plus cached world-space geometry for rendering.
- dependency refresh re-resolves construction-axis and construction-point sources against the live prefix history. Missing / changed sources mark the feature `dependency_broken` and keep the last cached geometry instead of crashing or trusting stale topology.
- viewport protocol now emits construction axes through `reference_axes[]` with `axis: "custom"` and emits construction points through `reference_points[]`. The hierarchy lists planes, axes, and points together under Construction, with per-feature visibility preserved.
- UI: the Construct ribbon Axis and Point placeholders are now active contextual pick tools. Axis accepts body edges and sketch lines; Point accepts body vertices and sketch points.

### Modal Project Tool (face / edge / vertex)

- reshaped Project from a one-shot face-projection action into a contextual modeling modal sketch tool. While active (toggled via the `P` button in `SketchToolbar` or the `P` hotkey), every viewport face / edge / vertex click is routed to `project_*_into_sketch` instead of the normal selection. The tool stays armed across clicks; toggling Project again, picking a different sketch tool, or pressing `Esc` returns to Select.
- new core helpers in `native/cad-core/src/core/edge_geometry.{h,cpp}`: `compute_edge_geometry(document, edge_id)` parses `<body>:edge:<index>`, recompiles the OCCT body, walks `TopAbs_EDGE`, and classifies the edge with `BRepAdaptor_Curve` — returns `{ kind: "line"|"circle"|"arc"|"unsupported", start, end, center, axis, radius }`. `compute_vertex_position(document, vertex_id)` does the same shape for `<body>:vertex:<index>`. Both share a `parse_topology_id` helper.
- `DocumentManager::project_edge_into_sketch` and `DocumentManager::project_vertex_into_sketch` join the existing `project_face_into_sketch` next to a new shared `require_projection_target` validator. Linear edges become locked sketch lines; circular edges that lie in a plane parallel to the sketch normal become sketch circles or arcs (using the body-axis vs. sketch-normal dot product to determine winding). Edges that would project to ellipses or whose curve type is unsupported (B-splines, etc.) are rejected with a structured error so the UI can surface a transient toast — matches the user's "skip + show message" choice.
- vertex projection introduces a new `SketchProjectedPoint` struct on `SketchFeatureParameters`. The Project tool appends an entry per click; `rebuild_sketch_points` re-emits each as a `SketchPoint` of kind `"projected"`, and a new `enforce_projected_points_fixed` pass forces them locked on every recompute (so the user can't drag derived geometry off its source). `refresh_sketch_derived_state` was promoted out of the anonymous namespace so the new code path can re-run the recompute pipeline after appending to the projected-points vector.
- idempotency: a single `projected_sources: vector<string>` records every face / edge id already projected onto the sketch so a second click on the same source is a no-op. Vertex projections check `projected_points[*].source_id` directly. All three project paths share the same id-tracking convention.
- IPC: two new commands `project_edge_into_sketch { edge_id }` and `project_vertex_into_sketch { vertex_id }` in `commands.schema.json`, with matching builders, hooks, and `app.cpp` dispatch entries. `IPC-Protocol` documents the new commands, the supported-curve constraints, and the idempotency guarantees.
- UI: `SketchToolbar` lost its standalone "Project Face" button — Project now lives in the main tool row alongside Select/Line/Rectangle/Circle/Arc/Fillet, toggleable like any other modal tool. The `SketchTool` union grew a `"project"` member; the C++ `validate_tool` and `is_supported_sketch_tool` allowlists were widened in lockstep. The `P` hotkey toggles the tool instead of running a one-shot project. App.tsx intercepts the viewport's `onSelectFace` / `onSelectEdge` / `onSelectVertex` callbacks while the tool is active and dispatches the matching `project_*_into_sketch` IPC, with structured error messages routed to the existing message log. The `findDependents` walker still treats Project's outputs as derived geometry; nothing else needed updating because projected entities are stored as ordinary sketch lines / circles / arcs / points.
- renderer: standalone projected points get a slightly larger sphere in the Z-axis cyan so they read as derived geometry vs. user-drawn endpoints. The Zod schema and TS interfaces (`SketchPointScene`, `ViewportSketchPoint`, `SketchPointEntry`) all gained `"projected"` on their `kind` union; the schema for `sketch_parameters` ships `projected_points` and `projected_sources` fields with `default([])` so older saves keep loading cleanly.
- v1 limitations (deliberate): no live highlight differentiation while hovering with the Project tool active (the existing hover plumbing already lights up edges / faces / vertices, just not Project-specifically); curved edges whose plane isn't parallel to the sketch are rejected rather than projected as ellipses; projected geometry is "static" — moving the source body does not currently update the projection (matches the existing face-project semantics; live parametric link is a natural follow-up). Existing `project_face_into_sketch` polygon-side handling was unchanged; only the duplicate-click path it shares with the new methods was extended via `projected_sources`.

### Live-Linked Project Geometry (Contextual Modeling Re-Derivation)

- promoted Project from a "frozen at click time" tool to a live parametric link: every `project_face_into_sketch` / `project_edge_into_sketch` / `project_vertex_into_sketch` call now records a `SketchProjection` (new struct in `native/cad-core/src/core/feature.h`) carrying the body source id (`source_id`), its kind (`"face"|"edge"|"vertex"`), and the ids of every sketch entity it generated (`generated_line_ids`, `generated_circle_ids`, `generated_arc_ids`, `generated_point_id`). `SketchFeatureParameters` gained a `projections` vector to hold them; the legacy `projected_sources` ids-only field is kept for backwards-compatible deserialization but is no longer read at runtime.
- `bump_geometry_revision` (which fires after every mutator) drives the live-link path through `refresh_history_dependencies`. The sketch branch of the walker — right after the plane-frame resolution finishes — now compiles a fresh `prefix = document; prefix.feature_history.resize(i)` and calls a new `refresh_sketch_projections` pass. For each projection the pass re-resolves the source via `compute_face_outline` / `compute_edge_geometry` / `compute_vertex_position`, projects the resulting world-space geometry through the sketch's `plane_frame`, and patches the matching `lines[]` / `circles[]` / `arcs[]` / `projected_points[]` entries in place by id. After patching, `refresh_sketch_derived_state` runs so points, profiles, and dimensions pick up the new coords.
- end-to-end behaviour: editing a sketched line that was extruded into body B causes `refresh_history_dependencies` to recompile B in the same revision; when the walker reaches a _downstream_ sketch that projected one of B's faces / edges / vertices, the projection re-resolves against the freshly compiled B and the cached coords on its generated lines / circles / arcs / projected points are rewritten, so the projection follows the source through the chain. Same shape for chained construction-plane edits or any other upstream change that affects body topology.
- broken-source handling matches the rest of the dependency-broken machinery. `SketchProjection` carries its own `dependency_broken` + `dependency_warning`; if a source can't be re-resolved (deleted body, curve type that's no longer projectable, or the upstream face's vertex count changed and the captured `generated_line_ids` no longer cover the new outline) the per-projection flag is set, the generated geometry stays frozen on its last-known coords, and the parent sketch's feature-level `dependency_broken` / `dependency_warning` is set ("One or more projected entities reference a body source that no longer exists or changed shape. Re-project to restore the live link.") so the existing timeline warning button surfaces it. We deliberately don't auto-delete the generated entities — the user picks up the broken state in the timeline and either re-projects or removes the sketch entries manually.
- idempotency now walks `projections[*].source_id` instead of `projected_sources`. All three project methods share the same lookup, so face / edge / vertex sources can never collide on a duplicate id even though they share the same dedup vector. Vertex projections still carry their canonical record on `projected_points[]` (for the cached x, y) but their live-link record sits on `projections` like the other two; `refresh_sketch_projections` patches `projected_points[]` by `generated_point_id`.
- generated-id capture pattern: each project path snapshots `lines.size()` / `circles.size()` / `arcs.size()` immediately before its `add_sketch_*` calls and walks the trailing range to collect the new ids. That way the projection record only ever points at entities the same call actually emitted, and the standard `add_sketch_*` mutators don't need awareness of projections.
- serialization round-trips the new struct. `protocol/serialization.cpp` writes `projection_id`, `source_id`, `source_kind`, `generated_line_ids`, `generated_circle_ids`, `generated_arc_ids`, `generated_point_id`, `dependency_broken`, and `dependency_warning` under a new `projections` array on each sketch's `sketch_parameters` payload; the reader is gated behind a `payload.contains("projections")` guard so older `.polysmith` saves load cleanly (those documents lose the live link until the user re-projects, which is the previous behaviour). `load_document_from_path` extends the id-counter restoration loop to bump `next_sketch_projection_id_` past every loaded projection id.
- UI plumbing: `SketchFeatureParameters` (the TS interface) gained a `projections: SketchProjectionEntry[]` field with the same shape as the core struct; `lib/schemas/ipcSchema.ts` added a matching Zod object inside `sketch_parameters` with `default([])` so messages from a pre-live-link core also parse. The UI doesn't dispatch projections directly — the records ride along in the document state for round-trip + future "fix broken projection" UX. `IPC-Protocol` documents the new field, the live-link semantics, the `dependency_broken` flag, and the implicit migration story.
- v1 limitations (deliberate): polygon faces with a _different_ vertex count after upstream edits surface as broken rather than rebuilding the entity set (re-projecting solves it); circle / arc edges that flip their plane orientation (axis dot product changes sign) update CCW correctly but won't try to recover from "circle became a B-spline" — that path also flags broken; projection-broken sketches still render their last-known geometry so the user has something visible to grab. Wiring the live link through `findDependents` (so deleting an upstream feature warns about projection-broken downstream sketches) is a natural next step but not strictly required since the core already surfaces the broken state on the next recompute.

### Split Sketch Profiles, Hole Regions, And Multi-Profile Extrude

- started the multiple-face extrusion milestone by replacing the line-only profile detector's connected-component assumption with a planar line arrangement pass. Straight sketch lines are split at intersections and traced into bounded faces, so a rectangle cut by a crossing line now emits the two resulting selectable profile regions instead of rejecting the high-degree graph.
- added first hole profile semantics. When a sketch circle or nested closed polygon lies inside another polygon profile, the containing region now carries an `inner_loops[]` hole and the inner shape still emits as its own selectable profile. Selecting the outer region extrudes the outer area minus the inner shape; selecting the inner region extrudes only that inner shape; selecting both explicitly extrudes the full filled area.
- widened sketch profile selection to an ordered list. `select_sketch_profile` now accepts `additive=true` for Ctrl/Cmd/Shift-click toggling, document state emits `selected_sketch_profile_ids[]`, and the viewport highlights every selected profile while keeping the legacy `selected_sketch_profile_id` as the most recent selection for compatibility.
- widened `extrude_profile` to accept `profile_ids[]` while keeping the existing single `profile_id` payload working. The core validates all selected profiles come from the same sketch plane and creates one extrude feature with all selected regions. Multiple circular profiles are approximated as polygon loops for this first slice; single-circle extrudes still use the existing cylinder path.
- made the Create ribbon Extrude command invokable without a preselected profile or face. The UI now opens the Extrude panel immediately, shows the selected face count, and keeps profile clicks in toggle-selection mode while the panel is pending so the user can pick as many faces as needed before confirming. Confirm creates the native extrude through the new `profile_ids[]` payload.
- protocol/schema/UI types now round-trip `inner_loops[]`, `profile_ids[]`, and `selected_sketch_profile_ids[]`. The viewport renderer applies profile holes to the translucent selectable profile meshes, so the pick surface matches the core-owned region data.
- tightened the Extrude action flow so clicking Extrude / pressing E opens the panel in a pending state, then the first profile selection creates the native preview immediately. While the preview is active, additional profile selections dispatch `update_extrude_profiles { feature_id, profile_ids[] }`, preserving depth / mode / target and keeping the face count panel in sync with core-owned selection.
- fixed the legacy `polygon_extrudes` preview path to carry `inner_loops[]` into the scene object, geometry cache key, and `THREE.ExtrudeGeometry` holes. This keeps nested-profile previews from rendering the removed filled outer profile when the core emits an outer region with a hole.
- moved hole and multi-profile extrude previews onto the native tessellated mesh path instead of the legacy polygon primitive path, and keyed mesh rebuilds by buffer content rather than only vertex/index counts. This keeps ring walls / top faces visible and makes live preview updates invalidate correctly when depth or selected profiles change without changing topology size.
- made the viewport scene merge sketch profile regions from the core-owned document snapshot when they are missing from the viewport snapshot, so disconnected nested loops become selectable immediately after the sketch edit that created them instead of waiting for a later intersecting edit to refresh the viewport profile list.
- restyled the orbit view cube to use the Midnight Carbon palette instead of axis-colored faces, and added sketch-only 2D rotation arrows in the cube overlay. The arrows appear only when the camera is aligned to the active sketch plane and rotate the camera roll around that plane normal by 90 degrees without changing the sketch target.
- replaced the finite `THREE.GridHelper` floor with renderer-owned dynamic line grids that recenter around the camera target and step through millimetric spacing thresholds as the camera zooms. Sketch mode now also renders a matching back grid on the active sketch plane, giving the upcoming grid-snapping work a visible threshold ladder without moving any snapping/modeling state into React.
- extended the dynamic grid coverage from camera distance so shallow views keep the back grid filled across the viewport, and made sketch dimension labels / constraint badges screen-scaled sprites so they no longer balloon when the camera zooms close to the sketch.
- switched the main viewport camera to orthographic projection so cube face snaps and sketch-plane views read as true 2D CAD views. Cardinal view snaps now render the grid on the viewed plane instead of showing a receding floor grid, and active sketch mode suppresses the world floor grid so only the sketch-plane grid remains.
- reduced the screen footprint of sketch dimension labels and constraint badges in orthographic views, and added a renderer-only collision nudge for constraint badges that would otherwise overlap dimension labels.
- stabilized orbit-cube cardinal snaps by quantizing camera roll to the nearest 90-degree orientation for the clicked cube direction, and made the cube roll arrows available on all six cardinal face views.
- moved the desktop app's `cad_core` executable lookup behind generated Tauri build metadata, keeping dev builds pointed at the workspace core while release builds resolve the bundled resource path through Tauri.
- fixed circular-profile extrudes by forcing them onto the native OCCT mesh viewport path instead of the legacy world-Y cylinder primitive, so cylinders from face sketches render on arbitrary sketch planes.
- bound Escape in non-sketch 3D mode to the existing core-owned `clear_selection` IPC command so feature, face, edge, vertex, and reference selections can be dismissed from the keyboard.
- blocked deleting the sketch that is currently being edited: the UI now gives immediate feedback from hierarchy/timeline delete commands, and the native document mutator rejects the same `delete_feature` intent before state changes.
- changed default naming for extrusion-created standalone bodies so `new_body` extrudes appear as "Body", while join/cut extrusion features keep the "Extrude" action name.
- made face-based extrusion workflows default to Join by deriving the source body from the selected body face or from a sketch profile whose sketch plane is a body face; other sketches still default to New body.
- tuned viewport rendering by depth-biasing face overlays, drawing sketch geometry as an overlay so face-based drafts do not sink into body faces, and suppressing generated cylinder / native-mesh facet wireframes while recomputing mesh normals for smoother circular bodies.
- added draft dimension boxes for line, rectangle, and circle creation. While dragging, the viewport shows live editable dimensions (line length, rectangle width/length, circle diameter), supports Tab between rectangle fields, and Enter commits through the existing sketch IPC commands. Draft points now snap to the currently visible grid spacing when no stronger sketch-entity snap wins.
- tuned draft grid snapping to engage only within a small screen-space distance of the visible grid lines, and return focus to the canvas after committing a draft shape so the transient dimension field does not stay active.
- changed circle dimensions to present diameter in the viewport and editor (`D ... mm`) while preserving the core's existing radius-backed dimension storage and update path.
- moved sketch dimension presentation closer to contextual modeling drafting: default labels now render borderless until selected for editing, line dimensions draw arrowheads with slight extension-line overruns, rectangle sketches only display one width and one height dimension by default, and dimension label positions can be dragged closer/farther along the dimension normal as renderer-local presentation offsets.
- aligned sketch dimension labels to their dimension arrow line in screen space, and removed the boxed borders from sketch constraint glyphs.
- offset dimension labels a few pixels away from their dimension line, removed the selected-dimension label border state, and gave relation constraints display priority over basic horizontal / vertical badges.
- exposed the Dimension sketch tool in the toolbar next to Line, kept `D` as its hotkey, and expanded the flow so line / circle picks open focused dimension editing, second-line picks create angle dimensions, and circle-center to line / circle-center distance dimensions are created through a new core-owned `add_sketch_distance_dimension` IPC command.
- fixed the second-line Dimension tool path by routing connected line pairs to angle dimensions and separate parallel line pairs to core-owned line-to-line distance dimensions instead of sending every pair through the angle-only command.
- refined the Dimension tool placement/edit loop: after a two-pick dimension is created, the label stays attached to the cursor along the same perpendicular placement-axis behavior used by automatic line / rectangle dimensions until the edit is confirmed or cancelled, including distance dimensions whose initial extension offset is zero. Focused dimension edits now send live `update_sketch_dimension` previews while preserving Escape restore to the original core-owned value.
- fixed line-to-line distance edits so the driven line translates rigidly along the measured normal instead of skewing under endpoint-by-endpoint propagation, and cleared stale renderer-local dimension label offsets during live value edits so arrows re-center on the updated core geometry.
- adjusted Dimension tool placement so the second canvas click drops the dimension label but leaves the numeric editor focused, and live value edits preserve the placed dimension position instead of snapping the line back to its default location.
- corrected placed line-to-line dimension rendering so stored label placement preserves only the valid sideways offset; after a distance value changes, the dimension line and anchors are rebuilt between the updated sketch lines instead of keeping stale diagonal extension geometry.
- restored line-to-line distance extension lines by keeping anchors on the measured sketch lines while offsetting only the dimension bar/label, and changed angle dimensions to render as an arc between the two rays instead of a straight chord.
- refined angle dimension presentation so dragging changes the arc radius around the shared corner, live angle edits redraw that arc from the updated rays, and the degree label no longer inherits the linear-dimension chord rotation.
- fixed dragged angle dimension arcs by deriving the shared corner from the intersection of the two emitted angle rays instead of assuming the core's default arc radius, so resized arcs stay attached to the real sketch corner.
- made angle-dimension dragging size the arc from the cursor's radial distance to the shared corner, so the arc follows the mouse closely while the degree label remains cleanly placed on the angle bisector.
- adjusted angle-dimension dragging so the stored placement follows the cursor's actual radial direction from the corner, putting the outer arc under the mouse instead of forcing placement back onto the angle bisector.
- separated angle-dimension arc control from label placement: dragging now stores a cursor-following point on the outer arc perimeter while the degree label remains on the angle bisector closer to the corner.
- constrained stored linear-dimension label offsets to each dimension's valid perpendicular placement axis, preventing stale or off-axis offsets from skewing extension lines after edits or redraws.
- fixed nested circle profile detection by treating a circle that contains smaller circles as a polygon-style ring profile with sampled circular inner loops, while still emitting each inner circle as its own selectable profile. Plain circles without holes remain circle profiles.
- changed circular sampled loops back to the previous lightweight sampling budget and taught native extrusion shape building to recognize those loops as circles, emitting analytic circular OCCT wires for ring / circular-hole profiles instead of segmented topology.
- carried sketch plane frames on circle / arc viewport primitives so projected or face-based sketch circles render in the correct 3D plane even when their sketch is not the active sketch, and blocked dimension edits for projected circles because their diameter is driven by source geometry.
- added the first bottom-center viewport mini toolbar with a compact two-state grid button; it toggles both the dynamic three.js grid and the viewport grid-stage overlay without touching core CAD state. The grid control now uses the shared toolbar tooltip styling, theme-token hover colors, and a configurable `G` hotkey.
- fixed chained line drafting after the draft-dimension overlay landed: after a line segment commits, the transient preview session now resets its start to the segment's endpoint so the next preview matches the line that will actually be created.
- stopped click-to-finish sketch creation from leaving dimension inputs focused. Active line / rectangle / circle drafting still auto-focuses the transient draft field for immediate typed input, chained line drafting moves focus to each next segment's draft field, and commits suppress the persistent dimension editor's one-shot auto-open for generated dimensions; explicit dimension clicks still open the editor.
- routed Escape from the focused draft dimension input through the same sketch cancel path as the global Escape shortcut, so active line / rectangle / circle creation can be cancelled immediately without first blurring the input.
- replaced the old top-left Line options panel with a right-side sketch tool panel styled like the action panels. Line, Rectangle, Circle, and Arc now expose a construction toggle while active; Arc also exposes its creation mode there. The construction flag is sent through JSON IPC to the native core for line / rectangle / circle / arc creation, with construction circles and arcs owned by the core and excluded from profile detection.
- removed post-create construction conversion from the sketch tool panel so already-drawn geometry stays stable for downstream profiles / extrudes, and pinned the circle draft dimension box near the circle center instead of tracking the cursor.
- added sketch selection quality-of-life behavior: lines / circles / arcs and sketch vertices now highlight on hover, sketch vertices are directly selectable, and Ctrl/Cmd/Shift selection toggles multiple sketch entities or points through core-owned `selected_sketch_entity_ids[]` / `selected_sketch_point_ids[]` arrays.
- added sketch deletion through a new core-owned `delete_sketch_selection` IPC command. Delete / Backspace in sketch mode now removes selected sketch profiles, edges, or vertices, with profile / point deletion resolving to owned boundary or connected geometry in the native core; the core cleans related dimensions, constraints, anchors, projected links, and fillet-generated geometry, then recomputes profiles and linked extrudes. The UI shows the existing downstream-feature warning when the active sketch feeds later geometry before sending the delete intent.
- tightened dependent-geometry handling for sketch deletion: the confirmation prompt now appears only when the selected sketch profile / edge / vertex feeds an existing extrude, and deleting that source profile leaves the downstream extrude in history with `dependency_broken` warning state so both the feature timeline and hierarchy surface a warning instead of showing a healthy stale body.

### Pre-existing Test Failure (Not Introduced By This Work)

`cad_core_sketch_profile_test :: test_fixed_endpoint_stays_put_when_redimensioning` was failing on `main` before any fillet work landed (verified by `git stash` + rebuild). The test references the point id `point-line-1-end` which the current `add_sketch_rectangle` code path no longer emits — likely a casualty of an earlier refactor of how rectangle endpoints share point ids with the unified line counter. The fillet PR's new tests still pass; they were verified by temporarily reordering them ahead of the broken test in `main()`. Worth chasing as a separate cleanup.

## 2026-05-23

### Dimension Tool — Driven Dimensions & Radius/Diameter Toggle

#### Goal
Eliminate the global radius/diameter display hack (where `dimensionToolMode` multiplied/divided all circle dimensions by 2). Make radius vs diameter a per-dimension property, add the driven/reference dimension concept, and fix constrained-line angle dimensions to be driven instead of suppressed.

#### Driven Dimensions

**C++ Core:**
- `feature.h`: `SketchDimension` gained `bool driven = false` and `std::string display_as` fields.
- `sketch_feature.cpp`: `update_sketch_dimension` returns early for driven dimensions (silent no-op — they don't drive geometry).
- `sketch_feature.cpp`: new `sync_driven_dimensions()` runs during `refresh_sketch_derived_state`, re-measuring driven dimension values from current geometry for all 8 dimension kinds (`line_length`, `circle_radius`, `polygon_radius`, `angle`, `line_angle`, `line_line_distance`, `circle_center_distance`, `circle_line_distance`).
- `serialization.cpp`: `driven` and `display_as` serialized/deserialized with backward-compat defaults (`false` / `""`).

**line_angle Fix:**
- Previously: `line_angle` auto-dimensions were *skipped* for axis-constrained lines (horizontal/vertical) — a workaround to avoid driving a fixed constraint.
- Now: `line_angle` dimensions are *always* created for non-construction lines. Axis-constrained lines get `driven = true` so the angle is displayed but cannot be edited. The constraint still governs; the dimension just reflects it.
- Changed in both `add_sketch_line` and `set_sketch_line_construction`.

#### Per-Dimension Radius/Diameter Toggle

**The Problem:** Previously, `dimensionToolMode` was a global switch that multiplied/divided *all* circle dimensions. Switching modes changed every circle dimension on screen. This was a display hack, not a real feature.

**C++ Core:**
- `add_sketch_circle_radius_dimension` now accepts optional `display_as` parameter (`""` = diameter, `"radius"` = raw radius). Defaults to `""` for backward compat.
- `document.cpp`: new `update_sketch_dimension_display(dimension_id, display_as)` mutation with undo/redo support. Guards to `circle_radius` kind only.
- `app.cpp`: new `update_sketch_dimension_display` IPC command handler reads `dimension_id` + `display_as` from payload.

**TypeScript:**
- `types/geometry/sketch.ts`: `SketchDimensionEntry` gained optional `driven?: boolean` and `display_as?: string`.
- `lib/schemas/ipcSchema.ts`: both fields added to Zod schema with `.default(false)` / `.default("")`.
- `lib/ipcProtocol.ts`: `makeAddSketchCircleRadiusDimensionCommand` accepts optional `displayAs`; new `makeUpdateSketchDimensionDisplayCommand(dimensionId, displayAs)`.
- `hooks/useCadCore.ts`: `addSketchCircleRadiusDimension` accepts optional `displayAs`; new `updateSketchDimensionDisplay` hook. Both imported.

**UI — ViewportPanel:**
- `resolveDimensionDisplayAs(dimensionId)` looks up per-dimension `display_as` from the document state. Falls back to `""` (diameter) for missing/absent fields.
- `dimensionDisplayValue` / `dimensionCoreValue` now use per-dimension `display_as` instead of the global `dimensionToolMode`.
- Circle dimension creation passes the current tool mode as initial `display_as`: `"radius"` mode creates with `display_as = "radius"`, everything else defaults to diameter.
- Right-click context menu on circle dimensions: shows "Show Radius" or "Show Diameter" toggle button (reads current `display_as` from document state, calls `updateSketchDimensionDisplay`).

**Protocol:**
- `commands.schema.json`: `update_sketch_dimension_display` added to command enum.

#### Design Notes
- `display_as` is a pure presentation hint. It never affects geometry — only how the value is shown and parsed in the dimension editor.
- Circle dimensions default to diameter display (`display_as = ""`). Right-click → context menu → "Show Radius" / "Show Diameter" toggles the preference per-dimension.
- The `dimensionToolMode` dropdown was removed. The dimension tool auto-detects the appropriate dimension kind from the clicked geometry.
- Driven dimensions are re-evaluated every `refresh_sketch_derived_state` call, keeping their displayed values current without any driving side effects.

#### Known Issues & Follow-up
- **Raycasting order affects click reliability.** Sketch points are intersected before sketch entities. Clicks near shared line endpoints can resolve to a point instead of the line body. Improving the select/snap tool's point resolution and hover differentiation is a prerequisite for fully reliable dimension tool auto-detection.
- **Escape timing is brittle.** Relies on `pendingDimensionIdRef` being set pre-IPC and not cleared by React effects. A proper state machine for the dimension tool lifecycle would eliminate remaining edge cases.
- **Point-to-point distance is driven-only** (reference-only, cannot be edited to drive geometry).
- **Polygon deletion error** (`Sketch line not found: polygon-1`) — pre-existing bug in the sketch deletion handler, unrelated to the dimension tool.
- **i18n: translation files are incomplete.** Only `en.json` has full coverage. `es.json`, `ja.json`, `zh.json` only cover settings/header keys. Toolbar, viewport panels, sketch tool labels, and help tooltips fall back to English. Header is pinned to English via `{ lng: "en" }` in `AppHeader`. Language dropdown labels are hardcoded in English so users can always navigate back.

---

## 2026-05-23 / 2026-05-24

### Unified Sketch Interaction — Selection Filter, Snap Gating, DOF Coloring, Constraint Deletion

#### Goal
Build a unified sketch interaction system where constraints, snapping, and selection are controlled by a single user-facing checkbox panel. Add DOF counting and entity coloring for constraint status visualization. Add constraint badge selection and deletion via Delete key.

#### C++ Core — New Modules
- `snap_engine.h/.cpp` — snap resolution engine (endpoint, midpoint, center, nearest). Not yet wired to `viewport_state` (future Phase 2).
- `inference_engine.h/.cpp` — auto-detect coincident endpoints and concentric circles at entity-commit time. Populates `constraints[]` on `SketchFeatureParameters`.
- `dof_counter.h/.cpp` — DOF counting for every sketch entity. Reads inline constraints, `line_relations[]`, `constraints[]`, dimensions, fixed points, anchors, and shared endpoints. Produces `EntityDofResult` with `"under"`/`"full"`/`"over"` status.

#### C++ Core — Modified
- `feature.h`: `SketchConstraint` struct, `SelectionFilter` struct (16 boolean toggles), `constraints[]` on `SketchFeatureParameters`.
- `document.h/.cpp`: `selection_filter` on `DocumentState`, `update_selection_filter` with undo/redo.
- `app.cpp`: `update_selection_filter` IPC handler (reads all 16 payload fields).
- `viewport.h/.cpp`: `selection_filter` and `dof_statuses` on `ViewportState`. `count_sketch_dof()` called in `build_viewport_state` for active sketches.
- `serialization.cpp`: constraints, filter, and DOF statuses round-trip (backward-compat: absent → defaults).
- `sketch_feature.cpp`: calls inference engine in `add_sketch_line` / `add_sketch_circle`.
- `CMakeLists.txt`: 3 new source files added.

#### Protocol
- `commands.schema.json`: `update_selection_filter`.

#### TypeScript — Types, IPC, Hooks
- `types/ipc.ts`: `UpdateSelectionFilterCommand`, `dof_statuses` and `selection_filter` on `ViewportState`.
- `lib/ipcProtocol.ts`: `makeUpdateSelectionFilterCommand`.
- `hooks/useCadCore.ts`: `updateSelectionFilter` hook with viewport refresh.
- `lib/schemas/ipcSchema.ts`: zod schemas for `dof_statuses` and `selection_filter`.

#### Selection Filter Panel UI
- `layout/SelectionFilterPanel.tsx`: **NEW** — checkbox panel with 3 sections (Sketch Geometry, Snap Types, Global). Persists to localStorage. Instant snap gating (no IPC round trip).
- `AppHeader.tsx`: gear button next to `f(x)`, renders panel below button.
- `App.tsx`: `filterPanelOpen` state + IPC wiring.

#### Snap Gating
- `ViewportPanel.tsx` — `resolveSnappedSketchPoint()` reads filter from localStorage directly (instant response). Static candidates, grid, and perpendicular-foot snaps all gated.
- Grid snap shows `"Snap: Grid"` label when active, respects filter immediately.

#### DOF Coloring
- `ViewportPanel.tsx` — `paintSketchEntityMaterials()`: single-pass DOF integration. Priority: selected → hovered → projected → DOF-full (dark blue) → DOF-over (red) → default yellow.
- Status bar: selected entity shows `"Line · 3/4 DOF"` / `"Line · 4/4 DOF (fully constrained)"` / `"Line · 5/4 DOF (OVER-CONSTRAINED)"`.
- `i18n/en.json`: `entitySelectedDof`, `dofFull`, `dofOver`.

#### Constraint Deletion
- Constraint badges: scale 6 (was 4.4), raycaster `recursive: true`.
- Click badge → `selectedConstraint` state set → status bar `"Constraint: {kind} — Press Delete to remove"`.
- Delete/Backspace → calls `clearSketchConstraintRef` with stored kind/entityId/relatedEntityId.
- Escape / click elsewhere → deselects.
- `i18n/en.json`: `constraintSelected`.

#### Known Issues & Follow-up
- **Perpendicular snap**: general perpendicular-to-line parked. Perpendicular-foot (start-on-host-line) works.
- **Constraint badge highlight**: ✅ shipped 2026-05-24 — selected badges turn cyan + scale up via a dedicated useEffect. Right-click → Delete also works now.
- **Driven dimension proposal**: should offer driven dim when entity already fully constrained.
- **DOF color legend**: help menu entry needed (blue=full, red=over, yellow=under).
- **Line dimension tool redesign**: full specification in the 2026-05-24 section below. Three work items remain: post-creation endpoint drag (select tool), intent-based drag-direction detection (dimension tool), and perpendicular snap for dimension tool disambiguation.

## 2026-05-24

### Line Dimension Tool — Specification

> This is a behavioral specification for the line dimension tool, captured
> as the target design. It describes the full workflow: preview-phase
> dimension editing, post-creation drag, and intent-based dimension
> detection. Not yet implemented — the snap engine and DOF system are
> prerequisite foundations that are now finished.

#### Goal
The line dimension tool must handle the full lifecycle of a line's
dimensions: constrained dimensions entered during preview, post-creation
dimension addition via drag, and intent-based dimension type detection
based on the user's drag direction relative to the line.

#### Preview-Phase Dimension Editing (Line Creation)

During line creation, the preview shows 2 floating input fields: **length**
and **angle**. The user can Tab between them.

| User action | Result |
|---|---|
| Modify length → press Enter | Length becomes a **constrained** dimension on the line |
| Modify angle → press Enter | Angle becomes a **constrained** dimension on the line |
| Modify both → press Enter | Both become constrained dimensions |
| Do not modify either → click final point | Line is drawn. **No dimension or angle constraint** is created. Values are lost (driven, not visible). |
| Modify a value → drag the endpoint (mouse) | The manually-entered value is overridden by the drag. Reverts to unconstrained. |

**Key rule:** only explicitly entered values become constraints. A value
that appears pre-populated in the input but is never edited does NOT
create a constraint — it is a driven value that is invisible after commit.

**Flickering problem (implementation artifact):** During line preview,
the core creates auto-dimensions for the preview geometry. When the user
commits the line without editing the input fields (click-only commit),
`scheduleDimensionDeletion()` fires and deletes those auto-dimensions.
This causes the dimension to appear momentarily on screen (as a flash)
then disappear. Two impacts:

- **Visual**: the dimension label flashes in/out during commit, creating
  a distracting flicker.
- **IPC overhead**: a round-trip IPC command (`add_sketch_line` → core
  creates auto-dim → `delete_sketch_dimension` to remove it) per commit.

The flicker is benign but wasteful. A cleaner approach would be to
suppress auto-dimension creation during preview entirely and only create
the dimension on explicit user edit, but the current architecture ties
auto-dimension creation to entity push in the C++ core — there's no
"preview mode" flag to gate it.

#### Post-Creation Dimension Workflow

If no dimension was created during preview, the user can add one later
through the Dimension tool (`D`):

1. Activate Dimension tool (`D`)
2. Click on the line body → the tool offers a **single-entity line
   length dimension** (the `add_sketch_line_length_dimension` flow)
3. The dimension editor opens with the current length
4. User types a value → Enter → dimension becomes constrained

**Current bug (root cause):** clicking the line body immediately commits
to a single-entity dimension. This happens because:

1. `dimensionToolFirstLineRef` is `null` on the first click.
2. The code resolves the entity ID, sees no staged entity, and falls
   through to the entity-kind dispatch (line ~6540).
3. For a line with no existing `dim-line-{id}`, `dimCreateLine()` is
   called immediately — it sends `add_sketch_line_length_dimension` IPC
   and sets `pendingDimensionPlacementRef`.
4. `dimCreateLine()` does NOT stage the entity (`dimensionToolFirstLineRef`
   stays `null`) — only `dimSelectLine()` (called when dimension already
   exists) stages. So the first click on a dimension-less line both
   creates the dimension AND fails to stage for two-point follow-up.

**Consequence:** the first click steals the interaction. The user cannot
perform a two-point distance dimension from one endpoint of the line
because clicking anywhere on the line body immediately triggers the
single-entity dimension creation. The two-point `dimensionToolFirstLineRef`
staging is never reached.

**Example:** User wants to dimension the distance between one line endpoint
and an arbitrary point in space. Clicks near the endpoint → the raycast
hits the line body → `dimCreateLine` fires → single-entity dimension is
created. The user never gets a chance to pick the second point.

This also blocks the two-arbitrary-points distance dimension: clicking
near a line's endpoint resolves to the line entity (via point regex),
not to a point-distance pick.

#### Intent-Based Dimension Detection

When the user activates the Dimension tool and starts a drag on or near
a line, the tool should detect intent based on drag direction relative
to the line's geometry:

| Drag direction relative to line | Dimension type created |
|---|---|
| Perpendicular to the line (within ±15°) | **Line length dimension** — single entity, `dim-line-{id}` |
| Parallel to the line (within ±15°) from one endpoint | **Endpoint-to-endpoint distance** (diagonal if non-axis-aligned) — two-point, `dim-point-distance-{a}-{b}` |
| Diagonal / ambiguous (between the two zones) | Default to **line length dimension** |

**Cube diagonal scenario as example:** When the user has a cube wireframe
and clicks diagonal opposite points, the result should be:

- If the drag moves perpendicular to the line → line length dimension
- If the drag moves parallel along the line's direction → diagonal
  distance dimension (distance between the two endpoints)
- The tool must NOT immediately snap to one interpretation — it waits
  for sufficient mouse movement to disambiguate

**Commit-early-with-regroup model (correct design):**

The Dimension tool uses the snap engine's resolution on the first click
to jump to the most likely conclusion immediately, then allows the user
to "regroup" — pick a second point that overrides the initial choice.

**Principle:** Jump to conclusion from the first click when the snap type
strongly indicates intent. Save clicks in the common case. Allow
regrouping when the user contradicts the initial guess.

**First-click behavior (by snap target):**

| Snap target (first click) | Immediate action | Allows regroup? |
|---|---|---|
| **Line body** (snap on line) | Immediately create line length dimension + open editor. Stages the entity for two-entity follow-up. | Yes — if user clicks a second point or entity while the dimension editor is open, delete the line dimension and create a point-distance or two-entity dimension instead. |
| **Circle edge** (snap on circle circumference) | Immediately create diameter dimension + show preview. Stages the circle for two-entity follow-up. | Yes — if user clicks a second point, delete the circle dimension and create point-distance instead. |
| **Circle center / endpoint / sketch point** | **Wait.** Stage the point. Do not create a dimension yet. The next click determines: same entity → dimension, different entity → distance/angle, second point → point-to-point. | N/A — no dimension created yet, so no regroup needed. |
| **Polygon edge / polygon center** | Same as line/circle respectively. | Yes. |
| **Empty space** | Create a sketch-plane coordinate as the first point. Wait for second click → point-to-point distance. | N/A. |

**Acceptance without editing:**

After the first click creates a dimension and opens the editor, the user
can accept the current value as-is without typing anything:

| Method | Result |
|---|---|
| Click **empty canvas space** | Accept current value, close editor, dimension stays visible |
| **Right-click** | Interpreted as "Enter" — accept + close |
| **Enter** key | Accept + close (no text typed) |

The dimension stays with its measured value — it does NOT become a
constrained dimension (user didn't type), but it remains visible as a
reference/driven dimension for the sketch. The editor closes.

**Regrouping flow (the core mechanism):**

When a dimension was created on the first click but the user picks a
second point belonging to a **different** geometry (not the same entity):

```
1. First click on line body
   → dimCreateLine() fires
   → dimension `dim-line-{id}` created, editor opens
   → pendingDimensionPlacementRef = true

2. User clicks a point on a DIFFERENT entity (other line, circle, etc.)
   → Tool detects: dimension editor is open AND target != staged entity
   → delete_sketch_dimension(dim-line-{id})
   → clear pendingDimensionPlacementRef
   → create appropriate two-entity/two-point dimension

3. Entity-to-entity regroup:
   First click on line A → line dim created
   Second click on line B (different entity) → delete line dim → create
   angle or distance between A and B
```

**Contrast with acceptance:** If the second click is on empty space (not
on another entity), it's an acceptance — dimension stays.

**Why this is better than strict two-phase:**

- Common case (user wants line length) = 1 click, done. No waiting.
- Regroup is an error recovery path — delete the hasty dimension and
  create the correct one. The delete IPC is cheap compared to making the
  user always wait.
- Ties directly into the snap engine: the snap type on the first click
  IS the intent signal. Line body snap → length. Circle edge snap →
  diameter. Point snap → ambiguous, wait.

#### Line Drag After Creation

Lines created without a dimension constraint should be **draggable after
creation** to adjust their length/position. This belongs to the **select
tool** functionality (not the line tool or dimension tool):

1. Select tool active → hover over a line endpoint
2. Click and drag the endpoint → line resizes in real time
3. On release → the new geometry is committed (same IPC path as
   `update_sketch_line`)
4. If the line has existing constrained dimensions, they are **updated
   to driven** (since the direct drag overrides the constraint)
5. If the line has no constrained dimensions, it remains unconstrained
   after the drag

#### Polygon Dimension Treatment

Complex shapes (polygons, rectangles) should be treated as collections of
individual lines for dimensioning purposes. Each constituent line of a
polygon or rectangle should be individually dimensionable through the same
line dimension workflow. Deleting one line from a polygon results in
dimensions on remaining lines staying valid; any polygon-radius dimension
that referenced the polygon as a whole is treated as `dependency_broken`.

#### Prerequisites

- Snap engine finished ✅ (2026-05-23)
- DOF counting + coloring ✅ (2026-05-23)
- Single-entity dimension creation IPC ✅ (2026-05-24)
- Post-creation endpoint drag (select tool) — **not yet implemented**
- Intent-based drag-direction detection — **not yet implemented**
- Perpendicular snap for dimension tool — **not yet implemented** (see Known Issues)

#### Right-Click — Context-Sensitive Behavior

Professional CAD software uses right-click as a context-sensitive shortcut
whose function depends on the current tool/command state. PolySmith must
implement this as a first-class interaction primitive:

| State | Right-click behavior |
|---|---|
| **Active dimension editor** (value input open) | **Enter** — accept the current value, close editor. Same as pressing Enter key. |
| **Active tool mid-operation** (line being drawn, circle being placed) | **Escape** — cancel the current operation, exit the tool. Same as pressing Escape. |
| **No tool active** (select/idle mode) | **Repeat last tool** — re-launch the most recently used sketch or modeling tool. If last tool was Line, right-click starts drawing a new line. If last tool was Delete, right-click enters delete mode. |

**Implementation notes:**

- Right-click behavior must NOT be hardcoded to "context menu." The
  default browser/OS right-click context menu is suppressed in the Tauri
  shell — right-click is a first-class CAD input.
- During dimension editing, right-click is specifically "accept without
  editing" — the dimension stays with its measured value.
- During active drawing (line preview, circle preview), right-click means
  "abort" — discard the in-progress geometry.
- The "last tool" must persist across tool switches. If the user selected
  Dimension tool, closed it (Escape), then right-clicks → Dimension tool
  reactivates. Last tool is cleared when the user starts a new tool via
  toolbar click or hotkey (these are explicit choices, not repetition).

**Last-tool tracking:**

```
let lastActiveTool: SketchTool | null = null;

onToolActivate(tool):
    lastActiveTool = tool   // explicit choice records itself

onToolDeactivate():
    // tool exited via Escape or completion
    // lastActiveTool is preserved for right-click repeat

onRightClick(idle):
    if lastActiveTool:
        activateTool(lastActiveTool)
    else:
        // no previous tool — right-click is a no-op in idle state
```

---

### Session Summary — 2026-05-24 (second half)

**Shipped this session:**

| Item | Files |
|---|---|
| **Regroup-aware dimension tool** — clicking a different entity after a just-created dim now deletes the hasty dim and creates a two-entity dimension instead | `ViewportPanel.tsx` |
| **Point-snap → wait** — clicking a sketch point in Dimension tool stages and waits instead of resolving to entity and creating a dimension | `ViewportPanel.tsx` |
| **Empty-space acceptance** — clicking empty canvas while dimension editor is open keeps the dimension (clears pending refs) | `ViewportPanel.tsx` |
| **Escape fix** — existing dimensions are no longer deleted on Escape (`pendingDimensionIdRef` removed from `dimSelect*` functions) | `ViewportPanel.tsx` |
| **Constraint badge highlight** — selected badge turns cyan + scales up, driven by a `useEffect` on `selectedConstraint` state | `ViewportPanel.tsx` |
| **Constraint right-click → Delete** — new context menu branch for constraints, extending `ViewportContextMenuState` type | `ViewportPanel.tsx`, `types/viewport.ts` |
| **Delete key race fix** — reads selection from document directly instead of relying on async store round-trip; fixes projected-entity deletion (GitHub issue #4) | `ViewportPanel.tsx` |

**Remaining work items (unchanged):**

- Right-click context-sensitive behavior (Enter / Escape / repeat-last-tool)
- Post-creation endpoint drag (select tool)
- Perpendicular snap (needed for dimension tool disambiguation)
- Driven dimension proposal
- DOF color legend
- Pre-existing test failure (`test_fixed_endpoint_stays_put_when_redimensioning`)
- Flickering auto-dimensions during preview (low priority)

### Trim Tool — Planning (2026-05-24)

Full implementation plan written at [Trim-Tool-Implementation-Plan](Trim-Tool-Implementation-Plan).
Summary:

- **New core module:** `trim_engine.h/.cpp` — intersection detection, entity
  splitting, segment selection
- **Intersection types:** line-line, line-circle, line-arc, circle-circle,
  circle-arc, arc-arc (6 pairs, 3 algorithms: segment-segment, line-circle
  quadratic, circle-circle)
- **Entity transformations:** lines → shortened lines, circles → arcs, arcs →
  shortened arcs, polygon lines → independent lines (polygon dissolves)
- **Constraint handling:** re-evaluated by geometric checks where possible;
  `dependency_broken` for type-changing operations (circle→arc)
- **4 phases:** line trimming (MVP) → circle→arc → arc trimming → polish
- **Design decisions:** trim sees only segments — no entity-level logic.
  All constraints are destroyed. Every segment is independently deletable.
  Shared points are severed on trim. Polygon dissolves on any constituent
  line trim.
- **Bugs fixed:** iterator invalidation from `push_back` during split;
  zero-length endpoint segments; H/V constraint badge revival after
  relation deletion; fillet corner/trim point ID survival; TS `u`-parameter
  check missing; coordinate mismatch with `resolveSketchPlanePoint`

---

### Draft Dimension Visualization — Line Tool (2026-05-25)

Full design doc at [Draft Dimension Visualization](Draft-Dimension-Visualization).

#### Goal
Replace the HTML-only floating input boxes during line drafting with Three.js-rendered dimension geometry (length dimension lines, angle arc, reference lines, arrowheads) matching the visual language of committed sketch dimensions.

#### Performance fix — duplicate rendering path removed
The initial implementation had two code paths drawing the same cyan dimension geometry every frame: `renderDraftDimensions()` in the animation loop and a reusable `draftDimSceneObjRef` in
`handlePointerMove`. `clearDraftDimGroup()` destroyed the reusable object every frame;
`handlePointerMove` recreated it on every mouse move — a destroy/recreate cycle at 60 fps.
This caused flickering, GPU churn, and crashes when user input arrived mid-cycle. The
duplicate (~80 lines) was removed; only `renderDraftDimensions()` draws dimension
geometry now. This also eliminated the sluggishness that had been affecting line drafting.

#### Per-frame geometry leak removed
Two diagnostic magenta debug lines created new `THREE.BufferGeometry` +
`THREE.LineBasicMaterial` every frame with 100ms `setTimeout` cleanup — multiple
generations alive simultaneously, leaking ~120 geometry allocations + GPU buffer
uploads per second. Both removed.

#### Angle arc
- Arc centered at line start point (`sx, sy`), not sketch-plane origin (0,0) —
  fixes arc disappearing for chained lines
- Dotted reference line from start along reference angle (horizontal for first
  line, previous segment direction for chained)
- Dotted cursor extension line from cursor outward
- Zoom-aware arc cap: `max(8, min(lineLength, 480 × viewHeight / viewportHeight))`
  — arc hugs rubber band for short lines, caps at ~480px-equivalent for
  readability at any zoom
- `previousLineAngleRef` stores the 2D sketch angle of the last committed
  segment. Chained lines reference the previous segment direction instead of
  horizontal
- Arc arrowheads at both sweep endpoints

#### Length dimension
- Zoom-aware offset: `max(4, 30 × viewHeight / viewportHeight)` doubled
  (`-2 × zoomDimOffset`)
- Offset in `-perpDir` direction (opposite to angle arc) for visual separation

#### Input overlay fixes
- `draftFieldScreenPosition()` fallback updated for line tool: length at line
  midpoint, angle at start point
- Stale `draftDimScreenPositionsRef` values cleared on input change (`delete`)
  to prevent one-frame label jumps

#### Files changed
- `apps/desktop-ui/src/layout/ViewportPanel.tsx` — all changes
  (~95 lines net removed, ~50 lines changed)

### Committed Dimension Style Matching — Planning (2026-05-25)

Committed line dimensions currently use `buildSketchDimensionObject` which
renders fixed-size geometry from C++ core data. They lack the preview's
zoom-aware offsets, reference lines, and angle arc style.

**Two approaches evaluated:**

1. **C++ core approach** — extend IPC schema and core dimension computation to
   emit preview-style geometry (reference lines, zoom-aware offsets, arc data).
   Thorough but spans C++/protocol/TypeScript layers.

2. **Frontend approach (chosen)** — compute committed line dimension rendering
   client-side from existing `sceneData.sketchLines` + `displayedSketchDimensions`,
   reusing the same rendering pipeline built for the draft preview. No IPC changes,
   negligible perf (~1-5 dims per sketch vs preview's 60fps). Non-line dimensions
   (circle, rectangle) stay on the C++ path until their previews are modernized.

#### Original decision (under reconsideration)

Initially chose the frontend approach: render committed line-type dimensions
through the same zoom-aware pipeline as `renderDraftDimensions`, reusing
client-side data without IPC changes.

#### Reconsideration (2026-05-25)

Concerns with the frontend approach:

- **Architectural boundary.** The project rule is that React must not own
  CAD state or compute geometry. Having the frontend derive dimension
  geometry from scene data sets a precedent that breaks this boundary.
- **Consistency.** Every other dimension path (circle, rectangle, polygon,
  arcs, angle, distance) goes through the C++ core → IPC → `buildSketchDimensionObject`.
  A frontend-only path for line dimensions creates a split that future
  contributors will trip over.
- **Scaling.** On large projects with many committed dimensions, frontend
  recomputation at render time may regress vs the core's single-pass
  geometry emission.
- **Long-term advantage of core path.** The C++ core approach extends the
  IPC dimension schema once and benefits every dimension type uniformly,
  not just lines. It also enables the same zoom-aware rendering for
  non-draft-preview contexts (e.g. dimension-only view, printing,
  future 2D drawing workspace).

The core path remains the architecturally sound direction. The frontend
approach is noted as a quicker visual match to the draft preview but carries
long-term debt. Final decision pending further evaluation.

### Draft Dimension Visualization — Formal Specification (2026-05-25)

The draft preview rendering rules in `renderDraftDimensions()` were
extracted into a formal specification in
[Draft-Dimension-Visualization](Draft-Dimension-Visualization).
These rules must be the reference for any committed dimension
restyling — regardless of whether the implementation is C++ core or
frontend.

**Zoom formulas** (computed per frame):

```
viewH         = (camera.top - camera.bottom) / camera.zoom
vpH           = renderer.domElement.height
zoomDimOffset = max(4, 30 × viewH / vpH)      // ≈30 px
zoomCap       = max(20, 480 × viewH / vpH)     // ≈480 px
```

**Length dimension:**
- Offset direction: `-perpDir` (flipped toward camera) — opposite
  side from the angle arc
- Dimension line offset: `-2 × zoomDimOffset × perpDir` (~60 px)
- Extension lines from entity endpoints to dimension line endpoints
- Arrowheads at both ends, oriented inward
- Label at dimension line midpoint

**Angle arc:**
- Center: line start point (pivot)
- Radius: `max(8, min(lineLen, zoomCap))` — follows rubber band, clamps
  at zoom cap, hard minimum of 8
- Sweep: `refAngle → angleRad`, shorter path (normalised to [-π, π])
- CCW direction places arc opposite to length dimension
- Arrowheads at sweep endpoints, tangential to arc
- Label at arc midpoint

**Reference line (angle):** `max(12, lineLen × 0.28)` from start along
`refAngle`, dashed

**Cursor extension:** `max(12, lineLen × 0.35)` from cursor outward,
dashed

**Angle reference:** `previousLineAngleRef` — horizontal (0) for first
line, previous committed segment angle for chained lines

---

### C++ Core Arc Geometry — Committed Dimension Restyling Start (2026-05-25)

Extended the C++ core to emit enriched arc and reference-line geometry
for angle dimensions, and wired it through the full stack:

**C++ Core:**
- `viewport.h`: added 13 fields to `ViewportSketchDimensionPrimitive` —
  arc center/radius/start-angle/end-angle/ccw, reference-line start/end
- `viewport.cpp:make_line_angle_dimension_primitive`: computes arc sweep
  (cross-product sign for CCW), reference line along reference direction,
  arc center at pivot — all in world space
- `serialization.cpp`: serializes all new fields as IPC JSON

**TypeScript types & pipeline:**
- `viewport.ts`: `ViewportSketchDimension` interface with optional
  arc/reference-line fields
- `scene.ts`: `SketchDimensionScene` with matching optional camelCase fields
- `viewportScene.ts`: `makeSketchDimension` maps IPC snake_case → scene tuples
- `ipcSchema.ts`: Zod validator accepts new optional fields
- `viewport.utils.ts`: `buildSketchDimensionObject` prefers core-provided arc
  data when available (`arcRadius > 0 && arcCenter`), falls back to existing
  client-side collinear-ray reconstruction for legacy data

No TS regressions (same 26 pre-existing errors).

### Two-Line Angle Arc + Zoom-Aware Scaling (2026-05-25)

Extended the same arc/reference-line geometry to the two-line angle
dimension primitive (`make_angle_dimension_primitive` in `viewport.cpp`),
and added zoom-aware scaling for all committed dimension groups.

**C++ Core:**
- `viewport.cpp:make_angle_dimension_primitive` — computes arc sweep
  from line-A direction to line-B direction, reference line along
  line A, arc center at the shared pivot endpoint

**Zoom-aware scaling (frontend):**
- Every frame in `render()`, before `renderer.render()`: computes
  `zoomFactor = max(0.5, min(30 × viewH / vpH, 6.0))` from the
  orthographic camera and applies it uniformly to every committed
  dimension group via `obj.scale.setScalar(zoomFactor)`
- Label sprites are separate objects — not scaled
- The zoomFactor range [0.5, 6.0] prevents arrows from disappearing
  at extreme zoom-out and from overwhelming the canvas at zoom-in
- Formula matches the draft preview's `zoomDimOffset / 2` convention

#### Bugfix — zoom scaling reverted (2026-05-25)

Uniform scaling of dimension groups from origin `(0,0,0)` pushes
world-space geometry radially away — wrong for committed dimensions
whose geometry IS world-space position. The zoom-aware scaling
was reverted from the render loop. Zoom-aware committed dimensions
need a different mechanism (recompute offset in world space, not
scale).

#### Fix — arc radius proportional to line length

Committed angle dimensions now use a dynamic arc radius instead of
the fixed 6.0 world units:
- `make_line_angle_dimension_primitive`: `max(4, min(lineLength × 0.5, 30))`
- `make_angle_dimension_primitive`: `max(4, min(shorterLineLen × 0.5, 30))`
- `kLabelRadius` follows the arc (`kArcRadius + 3`) so the label stays
  outside the arc at any size.

#### Bugfix — raycaster recursion

Changed `raycaster.intersectObjects` call for dimension hit
detection from `recursive: false` to `recursive: true`, because
`buildSketchDimensionObject` now returns a `THREE.Group` (containing
LineSegments + optional arrow Mesh) instead of a bare
`THREE.LineSegments`. Both children carry `userData.sketchDimensionId`.

---

### Viewport Rectangle Selection — Planning (2026-05-26)

Design doc and implementation plan for rectangular drag selection in
the sketch viewport. Full plan at [Sketch-Selection-Controls](Sketch-Selection-Controls).

**Industry standard:**
- **Left → Right (window):** solid blue rectangle, selects fully enclosed entities
- **Right → Left (crossing):** dashed green rectangle, selects any touching/crossing entity

**Implementation approach:**
- All frontend — no core changes needed
- Existing IPC primitives: `clear_selection` + `select_sketch_entity { additive: true }`
- Selection rectangle: HTML `<div>` overlay (fast, no Three.js overhead)
- Selection algorithm: project 3D entity points to screen space via
  `projectWorldPointToViewport`, then 2D rectangle hit testing

**Entity hit test per mode:**

| Entity | Window (L→R) | Crossing (R→L) |
|---|---|---|
| Line | Both endpoints inside | Any endpoint inside, or segment crosses rect |
| Circle | Entire bounding box inside | Center or any quadrant inside |
| Arc | Both endpoints + midpoint inside | Any endpoint or arc crossing |
| Point | Point inside | Point inside |
| Polygon | All vertices inside | Any vertex or edge inside |

#### Status: implemented (2026-05-26)

Single file implementation in `ViewportPanel.tsx`:
- `handlePointerDown` starts drag on empty canvas (Select mode, no hit)
- `handlePointerMove` updates rectangle, disables orbit during drag
- `handlePointerUp` runs `performRectangleSelect` and sends IPC
- Canvas-space projection via `projectWorldPointToViewport`
- Segment intersection for crossing mode (Cohen-Sutherland variant)
- HTML overlay div with blue/green border and translucent fill

No TS regressions. No core changes needed.

#### Bugfixes (2026-05-26)

Three bugs fixed after initial implementation:

1. **Point field-name mismatch.** The point-testing loop used snake_case
   (`pt.position_x`, `pt.point_id`) but `SketchPointScene` uses camelCase
   (`pt.position`, `pt.pointId`). Resolved to `undefined`, causing
   `selected.push(undefined)` → `select_sketch_entity` without `entity_id`
   → C++ threw "missing string field 'entity_id'". Fixed field names.
   Additionally, the point loop was removed entirely — points are not
   rectangle-selectable per CAD standard and use a different IPC path
   (`pickSketchPoint`, not `selectSketchEntity`).

2. **Coordinate-space mismatch.** The drag rectangle used viewport coords
   (`event.clientX/Y`) but `projectWorldPointToViewport` returns
   canvas-relative coords. Window-select (L→R) requires both endpoints
   inside rect, which never matched with the offset. Fixed by offsetting
   the rect by `renderer.domElement.getBoundingClientRect()`.

3. **Serial batch select → parallel.** The batch callback looped
   `await selectSketchEntity(id, additive)` serially — each call is 2 IPC
   round-trips (select + getViewportState). For N entities that's 2N
   round-trips, ~0.5 s per entity. Added `batchSelectSketchEntities` to
   `useCadCore` that parallelizes all select commands via `Promise.all`
  and sends one final `getViewportState`. Also added `documentRef` in
  `ViewportPanel.tsx` so `handleContextMenu` always sees the latest
  document state after a batch select.

## Feature-Complete Extrude Parameter Model (2026-05-26)

- upgraded extrude parameters from a single `depth` into a side-based model:
  `extent_mode`, `side1`, optional `side2`, `thin`, `operation`, and
  `intersect_result`, while keeping legacy `depth`, `mode`, and
  `target_body_id` readable and writable
- added `update_extrude_parameters` for full live-preview edits; existing
  `update_extrude_depth`, `update_extrude_mode`, `update_extrude_target_body`,
  and `update_extrude_profiles` remain shorthand compatibility paths
- added core support for one-side, symmetric, two-side, per-side start offset,
  per-side taper, thin closed profiles, thin open sketch line/arc chains,
  Through All / To Object / To Next extent solving, Auto operation, and
  Intersect mode
- reworked the extrude floating panel into grouped controls for operation,
  intersect result, extents, side settings, thin placement, and targets, with
  timeline cancel restoring the complete saved extrude parameter snapshot

## Screws / Holes / Threading Foundation (2026-05-27)

- added semantic native feature kinds for `hole`, `helix`, `thread`, and
  `fastener`, with JSON serialization and IPC commands for create/update/confirm
  flows
- implemented first-pass core-owned Hole: planar face source, local center,
  simple / counterbore / countersink / spotface parameters, blind / through-all
  extent, cosmetic thread metadata, and boolean cut preview through the body
  compiler
- added dependency refresh for holes and helices: hole source faces re-resolve
  against the current body shape, helix axis sources re-resolve against sketch
  lines / construction axes / straight body edges, and failures degrade via
  `dependency_broken`
- added sampled construction helix viewport payloads in `viewport_state.helices[]`
  and a lightweight renderer path using theme construction colors
- exposed the Hole tool in the Create toolbar with the contextual workflow:
  select/invoke or invoke/select planar face, edit the floating panel, confirm or
  cancel with undo
- staged thread and fastener semantics without claiming modeled thread booleans
  are complete; modeled thread generation will build on the helix + sweep path

### Fastener Standards Pass (2026-05-27)

- added metric and imperial hole standard tables for common workshop sizes,
  covering metric M2-M12 and UNC/UNF imperial entries from small numbered
  screws through 1/2 inch
- extended `hole_parameters` with `standard`, `standard_size`, `hole_fit`,
  `thread_pitch`, `major_diameter`, and `minor_diameter` so saved files preserve
  the user’s standard-driven intent instead of only the resulting drill diameter
- updated the Hole panel with Custom / Metric / Imperial preset controls plus
  Clearance / Tap drill / Threaded fit selection; choosing a preset updates the
  drill diameter, counterbore, countersink, and cosmetic thread metadata

### Helix UI Pass (2026-05-27)

- exposed the core-owned Helix feature in the Construct toolbar with the same
  contextual workflow as the other construction tools: invoke/select or
  select/invoke an axis source, edit a floating panel, confirm to keep or cancel
  to undo the created feature
- allowed helix axis picking from inactive sketch lines and straight body edges;
  preselected construction-axis features can also seed the helix
- added live panel controls for radius, pitch, height, handedness, and start
  angle, all driven through `update_helix_parameters`

### Thread UI Pass (2026-05-27)

- exposed the semantic Thread feature in the Create toolbar with contextual
  body-target and axis-source picking
- added a floating Thread panel for external/internal mode, metric/imperial
  standard presets, size, diameter, pitch, length, start offset, handedness, and
  cosmetic representation
- kept modeled thread generation disabled in the UI until the helical
  sweep/boolean path is robust enough to generate real thread geometry
- added dependency refresh for thread target bodies and axis sources so broken
  references surface as `dependency_broken` warnings instead of stale metadata

### Fastener UI Pass (2026-05-27)

- exposed the semantic Fastener feature in the Create toolbar as an immediate
  core-owned generator with a live floating edit panel
- added metric / imperial / custom size controls, diameter, length, thread
  length, head type, and drive type fields driven through
  `update_fastener_parameters`
- kept thread and drive details as cosmetic/metadata for now; the native shape
  currently creates the shaft and head plus a lightweight cosmetic thread curve
  while modeled threads and recess geometry remain staged behind the thread
  modeling path
- added timeline edit support so existing fastener parameters can be reopened
  and cancelled back to their original values

### Cosmetic Thread Fixes (2026-05-27)

- fixed flat/countersunk fastener heads so the cone widens away from the shank
  instead of appearing inverted
- added viewport cosmetic thread helices for semantic `thread` features and
  fasteners that use cosmetic thread representation
- rendered helix/reference thread curves above solid geometry so cosmetic
  threads remain visible as visual markers instead of hidden metadata

### Modeled Fastener Thread First Pass (2026-05-27)

- added a modeled thread representation path for generated fasteners that
  cuts a V-profile external helical groove with OCCT pipe geometry into the
  shaft body
- kept cosmetic threads as the default for speed and compatibility, while the
  Fastener panel now lets users switch between cosmetic and modeled thread
  representations
- left drive recess geometry staged for a later pass; standalone body Thread
  booleans are handled in the modeled Thread feature pass below

### Modeled Thread Feature Pass (2026-05-27)

- enabled the standalone Thread panel's representation picker so users can
  choose Cosmetic or Modeled for a selected target body and axis source
- wired modeled Thread features through the native body compiler as a
  target-body modification: the compiler re-resolves the selected axis, builds
  a V-profile helical cutter, and cuts it from the target body
- kept cosmetic threads as lightweight viewport helices and preserved graceful
  fallback behavior when axis resolution or OCCT booleans fail

### Threading Completion Pass (2026-05-27)

- threaded holes now support the same cosmetic / modeled representation choice:
  cosmetic holes emit a viewport helix and modeled holes cut an internal
  V-profile helical groove after the drill hole
- generated fasteners now persist pitch and minor diameter alongside major
  diameter so standard-selected fastener threads are data-driven instead of
  diameter-estimated
- hex-socket and Phillips drive options now cut simple recess geometry into
  generated fastener heads instead of remaining metadata-only
- attempted to replace the fastener modeled-thread groove-cut experiment with
  an explicit faceted external thread shaft; manual QA later showed this path
  is still bugged and not production-ready

### Known Issue: Modeled Thread Geometry (2026-05-27)

- modeled thread geometry is currently experimental and visibly incorrect in
  manual QA. Generated fastener threads can lose the helical shaft, split into
  detached pieces, or export as incomplete screw geometry.
- cosmetic threads and semantic thread metadata are the reliable path for now.
  Treat modeled fastener threads, standalone modeled thread cuts, and modeled
  threaded holes as known-buggy until the native thread kernel is reworked.
- the follow-up should replace the current ad hoc pipe/cutter/faceted attempts
  with one robust core-owned thread construction path, validated against
  viewport display and exported STL/STEP geometry.

### Materials / Color Overrides (2026-05-27)

- added document-scoped appearance overrides for body and face colors. Body
  colors are keyed by body/root feature id; face colors store the emitted face
  id plus an appearance signature so the core does not blindly trust only a
  face index after recompute.
- added `set_body_color`, `set_face_color`, `clear_body_color`,
  `clear_face_color`, and `clear_appearance_overrides` IPC commands, with
  `.polysmith` save/load round-tripping under `document_state.appearance`.
- extended viewport payloads with optional `appearance_color` on meshes, legacy
  body primitives, and solid faces. The renderer keeps theme body colors as the
  default and applies custom colors only when an override resolves; face colors
  render above body colors.
- added a top-bar Materials popover with Body / Face paint modes, quick color
  swatches, HSV-style picker controls, hex input, apply, clear selected, and
  clear all actions.

### Body Context Move / Copy (2026-05-27)

- added a core-owned `body_copy` timeline feature and `create_body_copy` IPC
  command. Copies re-resolve their source body on recompute, emit a new body
  under the copy feature id, preserve the source local frame, and degrade with a
  dependency warning if the source disappears.
- added Move and Copy entries to body context menus in both the viewport and
  hierarchy. Copy creates the duplicate in place and immediately opens the Move
  panel/gizmo for placement.
- split body copy into linked and independent modes. Linked copies keep
  re-resolving the source body and show the source name in muted hierarchy text;
  independent copies store a frozen core shape snapshot and do not update when
  the source changes.
- added an irreversible-by-design Unlink action for linked body copies. The UI
  shows it only for linked copies, asks for confirmation, and the core converts
  the copy into a standalone snapshot while preserving normal undo support.

### Dimension Visual Snap Preview (2026-05-27)

- added UI-only muted relation previews while placing sketch dimensions near
  eligible second entities: parallel line distance, shared-endpoint line angle,
  and line-circle distance. The preview respects the existing sketch selection
  and snap filters and is rendered as non-pickable Three.js geometry.
- made the relation preview take precedence over the temporary unary dimension
  placement so the two visuals do not flicker against each other.
- added `update_sketch_dimension_label_position` and optional sketch-local
  dimension label placement metadata so confirmed dimension label placement can
  persist in `.polysmith` files. The first core rendering pass applies saved
  placement to line-line and circle-line distance dimensions.

### 2026-05-31 — Constraint & Trim Stabilisation

#### Core-Driven Drag Preview (ADR-0002)

- Removed ~200 lines of client-side constraint math and Three.js mesh mutation
  from `ViewportPanel.tsx` (`handlePointerMove` endpoint drag block).
- Drag preview now sends `update_sketch_point` IPC on every pointer-move. The
  core computes the constrained position (H/V, relations, dimensions, snaps)
  and emits a viewport snapshot.  The existing scene-rebuild effect renders the
  result.
- Added `inFlight` throttle (one IPC request at a time) to prevent queue
  buildup.
- Added incremental scene update path in the viewport rebuild effect: during
  active drag, existing Three.js meshes are updated in-place from the new
  `sceneData` instead of full dispose+rebuild.  Lines, circles, and points are
  patched by id.  On commit, the full rebuild runs.
- `endpointDragRef` is now cleared AFTER all new meshes are in the scene,
  eliminating the 1-frame flash of stale geometry.

#### Trim — Share Point IDs at New Endpoints

- `find_coincident_endpoint` now searches `params.arcs` in addition to
  `params.lines`.  Previously, arc endpoints were invisible, so trimmed-circle
  arcs got unique point IDs and profile loops broke.
- **Line trim:** replaced the "break all shared points" block with
  `find_coincident_endpoint` calls at new endpoint positions.  Endpoints match
  existing geometry → share ID.  Other lines sharing old point IDs: if still
  coincident → continue sharing; otherwise → orphan.  Mirrors the circle→arc
  path.
- **Arc trim:** new endpoints now use `find_coincident_endpoint` instead of
  always-fresh IDs.  Applies to start-trim, end-trim, and middle-split cases.
- **Circle & arc trim:** added orphaned coincident constraint safety net
  (previously only the line trim path had it).

#### Trim — Arc Deletion Bug

- `find_all_intersections` for arcs: endpoint filter could remove ALL
  intersections when they were all at the arc's own endpoints, causing the arc
  to be fully deleted.  Now preserves intersections if filtering would
  empty the results.

#### Trim — Core-Driven Preview IPC

- Added `trim_preview` IPC command (read-only query, no state mutation).
  Takes `entity_id`, `cursor_x`, `cursor_y` and runs the exact same
  `find_all_intersections` + `select_clicked_segment` math as
  `trim_sketch_entity`.  Returns segment data + hovered index.
- TS side: `trim_preview_result` dispatched as `polysmith-trim-preview`
  custom event.  `renderTrimPreviewHighlight()` converts core data to
  world-space Three.js geometry for lines, circles, and arcs.
- Hover sends IPC with 0.5mm throttle.  Local intersection math still runs
  for instant feedback; IPC response overrides.

#### Constraint Bug Fixes

- **Zero-length constraint flip guard:** `apply_line_constraint_respecting_fixed_points`
  now detects and clears H/V constraints that would produce zero-length lines
  (vertical→horizontal flip where X is already equal, and vice versa).
  Previously, the setter path lacked this guard (only `enforce_line_HV_constraints`
  had it), so a constraint flip could create a zero-length line that the
  zero-length cleanup in `refresh_sketch_derived_state` would then delete.
- **`enforce_line_HV_constraints` respects fixed endpoints:** now checks
  `point_is_fixed` before snapping.  If the end is fixed, the start moves to
  match, instead of always snapping end→start.  Matches the setter path
  behavior in `apply_line_constraint_respecting_fixed_points`.
- **`reconcile_shared_point_positions` canonical selection:** when multiple
  lines share a point and constraint enforcement drives them to different
  coordinates, the reconcile pass now picks the canonical position by priority:
  1) line with a fixed endpoint, 2) line with H/V constraint, 3) first
  reference (fallback).  Previously it always used the first reference,
  which could be the wrong one.
- **Canonical relation IDs:** `set_sketch_equal_length_constraint`,
  `set_sketch_perpendicular_constraint`, and `set_sketch_parallel_constraint`
  now use sorted-pair IDs (`rel-equal-length-A-B` where A < B).  Additionally,
   `remove_line_relations_for_line` is called for BOTH lines before inserting,
   guarding against file-load duplicates.

## 2026-07-06

### Point-distance dimension normalization

When the user places a dimension by clicking two endpoints of the same line
(method B: click point A → click point B → pull), the system now always
creates or updates a `line_length` dimension on that line instead of a
`point_distance` dimension.  Previously this conversion only happened when a
`line_length` dimension already existed on the line; otherwise a `point_distance`
was created, which had a separate (buggier) update path.

**File:** `native/cad-core/src/core/sketch/impl/sketch_dimension_create_commands.inc`

`add_sketch_point_distance_dimension` now delegates to
`add_sketch_line_length_dimension` whenever the two points are endpoints of
the same line and no axis (`x`/`y`) is specified.  The `line_length` path
already handles idempotency (updates existing, creates if missing) so there
is no duplicate risk.

### Point-distance update now respects fixed points and propagates moves

The `point_distance` dimension update path had three safety gaps compared to
the `line_length` path:

1. **No fixed-point check** — it blindly mutated `point_b` even when both
   points were fixed, accepting any value while the geometry stayed unchanged.
2. **No propagation** — after moving `point_b`, it never called
   `propagate_connected_point_move` to sync connected line endpoints.
3. **Mutated `points[]` instead of `lines[]`** — the canonical geometry
   storage is the line array; points are rebuilt from lines on every refresh.

**File:** `native/cad-core/src/core/sketch/impl/dimension_update.inc`

The Euclidean (no-axis) branch now:
- Checks `point_is_fixed` on both points before mutating.  If both are fixed
  and the value differs, throws `"Cannot drive a point distance when both
  points are fixed"` (matching `line_length` behaviour).
- If both are fixed but value matches, returns silently (no-op).
- After moving `point_b`, calls `propagate_connected_point_move` to keep
  coincident geometry in sync (matching the `line_length` and `line_angle`
  update patterns).

### Derived points: removed auto-fix, hide FIX badge for projected points

Circle quadrant points and arc endpoints no longer start with `is_fixed=true`.
Projected points remain locked internally but no longer show the FIX constraint
badge in the viewport.

**Rationale:** Quadrants and arc endpoints are derived geometry that the user
should be free to move or leave alone.  The previous auto-fix behaviour was
confusing — users couldn't remove the fix constraint (it was re-applied on
every sketch refresh by `enforce_derived_points_fixed`).

**Files:**
| File | Change |
|---|---|
| `private_point_profile_helpers.inc` | Circle quadrants: `is_fixed=false` (was `true`). `enforce_derived_points_fixed` now only locks `projected` points. |
| `curve_primitives.inc` | Removed the post-creation loop that set `is_fixed=true` on arc endpoints. |
| `sketch_point_constraint_emit.inc` | FIX badge emission now skips `projected` points (`point.kind != "projected"`). |
| `state_and_create.inc` | `enforce_derived_points_fixed` runs *before* `sync_fixed_point_flags` so explicit user unfix survives the refresh. |

**Related fix** — `state_and_create.inc` ordering: previously
`enforce_derived_points_fixed` ran *after* `sync_fixed_point_flags`,
unconditionally overwriting any user unfix.  Swapped so the user's explicit
choice (preserved by `sync_fixed_point_flags`) always wins.

## 2026-07-13

### Feature: Inference / tracking guide lines during line drafting

Added alignment inference snap showing dotted guide lines from existing sketch
vertices when the cursor aligns horizontally or vertically during line creation.
Inspired by the tracking/inference system found in parametric CAD sketchers.

**Snap logic (`snapResolution.ts`):**
- New `speculativeAlignmentInferenceSnap()` checking H/V alignment of cursor
  against all line endpoints and circle centers.
- Wired into `dynamicSnapCandidate()`, gated by `filter.snap_polar` and a new
  `inferenceSnapsEnabled` flag.
- Inference snap fires alongside axis-lock but never sets `snapAxisLock`
  (placement-only guidance, not a constraint).
- Axis-lock takes priority for snap coordinates; inference provides only the
  dotted guide lines. When both fire, axis-lock's result gets the inference
  guides attached so both the H/V badge and dotted lines display together.
- Inference guides collected independently and survive when a later snap
  (parallel, perpendicular) wins via `closerDynamicSnap`.
- `inferenceSnapsEnabled: false` passed during pointer-up commit so inference
  never pulls committed coordinates away from the user's click.

**Visual rendering:**
- `buildInferenceGuideLines()` in `draftLinePreview.ts` — dotted THREE.Line
  objects at 42% opacity with subtle dash pattern.
- Threaded through: `SketchPreviewPoint.inferenceLines` →
  `resolveDraftPointerMove` → `handleActiveSketchPointerMove` →
  `renderLinePointerPreview`.
- `previewInferenceRef` + `clearPreviewInference` wired through all cleanup
  paths.

### Feature: Snap cursor overlay

Replaced the full crosshair guide with a small square overlay when the cursor
snaps to a sketch point (endpoint, grid, midpoint, etc.).

- `SnapCursorOverlay` component in `ViewportOverlays.tsx` — 14×14px outlined
  square at the snap position.
- `CrosshairGuideOverlay` hides when snapping; `SnapCursorOverlay` shows.
- `isSnapping` boolean derived from `sketchSnapLabel !== null`, threaded
  through `computeViewportCrosshairState` → `ViewportPanelShell`.

### Fix: Crosshair follows all snap sources

`snapFeedbackCanvasPoint` previously only projected object snaps
(`snapFeedbackSource === "object"`) to canvas; grid snaps returned raw
cursor position. Now projects any snap source (truthy `snapFeedbackSource`).

### Fix: Static snaps active before line start

`handleDraftToolPointerMove` no longer returns when `draftStart` is null.
Snap resolution already runs in `resolveDraftPointerMove` (static snaps like
endpoint/grid work without draft start). Crosshair and snap label already
updated — just skipping the rubber-band preview.

### Fix: Grid snap only to intersections

`gridSnappedLocalPoint` previously snapped X and Y independently — if cursor X
was near a grid line, it snapped X regardless of Y. Now only snaps when BOTH
axes are within threshold, snapping to the nearest grid intersection.

### Fix: Remove dead `snap_grid_line` toggle

`snap_grid_line` was defined in types, serialized through C++ protocol, shown
in the UI panel as "Grid line", but never checked in any snap resolution code.
Removed from `SelectionFilterPanel` UI.

### Feature: Parallel angle threshold configurable

- Added `parallel_angle_degrees` to `SelectionFilter` type (default 8°, range
  1–45°) with UI input in the snap panel.
- `dynamicSnapCandidate` reads `filter.parallel_angle_degrees` instead of the
  hardcoded `8 * Math.PI / 180`.
- ZOD schema uses `.default(8)` so C++ core (which doesn't know this field)
  doesn't break deserialization.

### Fix: Parallel snap skips collinear host lines

`speculativeParallelSnap` now checks perpendicular distance from draft start
to each host line. If the start lies on the host line (distance ≤ 0.001mm),
the line is collinear — a parallel constraint would be redundant. Skips that
host. Covers both connected and non-connected collinear cases.

**Files changed (14):**
| File | Change |
|---|---|
| `types/viewport.ts` | Added `inferenceLines` to `SketchPreviewPoint` |
| `types/selectionFilter.ts` | Added `parallel_angle_degrees` |
| `snapResolution.ts` | Inference snap, collinear-skip, grid-intersection snap, parallel angle config |
| `draftLinePreview.ts` | `buildInferenceGuideLines()` |
| `draftPointerPreview.ts` | Inference line rendering + `previewInferenceRef` |
| `draftPointerMove.ts` | Grid snap projection fix |
| `activeSketchPointerMove.ts` | Snap before first click, inference data pass-through |
| `viewportPointerUp.ts` | `inferenceSnapsEnabled: false` on commit |
| `previewObjectCleanup.ts` | `clearPreviewInference()` |
| `viewportCrosshairState.ts` | `isSnapping` boolean |
| `ViewportOverlays.tsx` | `SnapCursorOverlay` component |
| `ViewportPanelShell.tsx` | Conditional crosshair vs snap cursor |
| `ViewportPanel.tsx` | Wiring for all of the above |
| `SelectionFilterPanel.tsx` | Parallel angle input, remove grid_line toggle |
| `selectionFilterState.ts` | Default `parallel_angle_degrees: 8` |
| `i18n/en.json` | `parallelAngle` label |
| `viewporStateSchema.ts` | `parallel_angle_degrees` with `.default(8)` |
| `styles.css` | `cad-snap-cursor` CSS |

## 2026-08-15

### Surface detection rebuild — exact-curve planar arrangement

The profile (surface) detection pipeline had accumulated overlapping patches
(polyline circle/arc approximation, quantized node keys, tangent tie-breaks,
curve-only face filters, circle-face synthesis, an edge-loop fallback) and
broke on small changes. It was replaced by a single exact-curve planar
arrangement in `sketch_profile_exact.inc`:

- **Exact geometry end-to-end.** Lines (t ∈ [0,1]), circles and arcs (angle,
  stored sweep) are never polygon-approximated. Split parameters come from
  the trim engine's analytic intersection functions plus endpoint-on-curve
  touch records; node identity uses (entity, param) pairs unified through
  shared intersection/touch records and shared vertex ids — no coordinate
  quantization.
- **Face walk.** Interior-on-left DCEL traversal with exact tangent
  directions. Two tangent-junction rules keep trim-corner wedges closing:
  a line arriving at a tangent point switches onto the tangent curve, and a
  candidate continuing the same curve wins near-ties (exact tangent
  directions differ by fractions of a degree at line-circle junctions).
  Signed area is integrated exactly (shoelace for lines, closed form for
  circular arcs); the exterior and degenerate tangent pairings are
  discarded.
- **Every bounded closed region is a profile.** The curve-only lens filter
  and the circle-profile synthesis hack are gone; the region between a
  remnant arc and a circle is a legitimate profile. Holes attach to the
  smallest-area containing face (clean-bore / boss-with-holes behaviour
  falls out naturally).
- **Exact boundary edges.** Profiles carry `boundary_edges` (entity id,
  curve kind, exact parameter range, endpoints, center/radius, walk
  direction). The wire builder (`make_sketch_wire_exact`) builds one exact
  OCCT edge per boundary edge — no entity dedup, descriptor matching, or
  hint guessing. The legacy grouping path is retained as a fallback for
  saved documents without `boundary_edges`.
- **Deleted files:** `sketch_profile_arrangement_faces.inc`,
  `sketch_profile_edge_loops.inc`, `sketch_profile_edge_helpers.inc`,
  `sketch_profile_polygon_circle_helpers.inc`,
  `sketch_profile_topology_types.inc`.

### Fixes landed alongside the rebuild

- **Trim entity-id collisions.** Trim-created entities were numbered with
  `entities.size() + 1`, which reuses ids after trims delete entities;
  duplicate ids corrupted wire/profile matching (open wires extruding as
  uncapped shells). Replaced with `next_trim_entity_index()` — one past the
  highest existing numeric suffix.
- **Selection: entities beat profiles near curves.** The fixed 2px
  circle/arc outline pick rule (which made trim-created arcs unselectable
  inside their bulge) was replaced by an exact 2D cursor-to-curve distance
  gate, zoom-aware and capped at r/2 so small-circle profiles stay
  reachable on interior hover. Trim keeps its entity-first priority.
- **Auto join/cut detection hardened.** The OCCT booleans used by
  `find_touching_body_for_extrude` / `find_intersecting_body_for_extrude`
  are flaky on compounds and exactly-touching faces (a face-to-face touch
  can be "absorbed" into a full-volume common, or miss compounds
  entirely). Both checks now fall back to bounding-box analysis: a
  non-degenerate box-overlap volume (above 1e-3 mm³ noise) means genuine
  overlap; a zero-volume coincident slab means touching.

**Known limitation:** coincident overlapping edges (e.g. two adjacent
rectangles sharing a side drawn as separate lines) are ambiguous for the
exact arrangement and may merge faces; the multi-profile tests use
corner-touching geometry instead.

**Tests:** all four C++ suites pass. `extrude_quality_test` gained
end-to-end coverage for the trimmed-corner sketch (detection + full-slab
extrusion + trim complement selection + trim id uniqueness); the lens test
now asserts the arc/circle region is a real profile; the multi-profile
tests use corner-touching rectangles per the limitation above.

## Trim tool modernization (2026-08)

**Trim rewritten across five stages.** The 2026-05 tool (line/circle/arc
only, private intersection math, size-based entity ids) is replaced by a
shared exact-curve layer and full entity-kind coverage:

- **Stage 1-2 — no silent deletes + deterministic point identity.**
  The endpoint filter compared a dimensionless parameter to a 0.01 mm
  tolerance (crossings near a line's ends vanished and the line was
  deleted as "isolated"); the parallel test was mm-vs-mm²; coincident
  circles produced 0/0 → NaN params (UB in the sort). All fixed.
  Split points resolve nearest-wins through `resolve_shared_point`,
  mint through one tracked helper, and are frozen against the solver
  pass; crossing-line splits reuse `next_trim_entity_index` instead of
  a size-based scheme that could alias a surviving line's id.
- **Stage 3 — shared curve layer.** `core/sketch/sketch_curve` owns
  the exact curve model, the coincidence tolerance and pair
  intersections (line/circle/arc analytic, line×ellipse analytic,
  splines and other ellipse pairs through OCCT). The profile walk and
  the trim engine consume it — they can no longer disagree. The walk
  gained ellipse touch records so curves ending on an ellipse weld.
- **Stage 4 — race elimination.** `trim_preview_result` carries the
  document revision; `trim_sketch_entity` accepts `expected_revision`
  and ignores a stale `segment_index` (falls back to the click point).
  The UI gained request/response correlation, one-frame preview
  coalescing and newest-request-only rendering. Profile kinds
  `ellipse`/`spline` added to the UI schemas (they had been emitted
  since SK3/SK7 — a parse-error source).
- **Stage 5 — ellipse and spline targets.** Full ellipses convert to
  partial elliptical arcs (`has_sweep` sweep fields, serialized,
  rendered, extruded as trimmed `Geom_Ellipse` edges); splines split
  via OCCT knot-insertion with exact cut ends. The walk's dangling
  pass now drops only dangling END pieces, so a line crossing a closed
  curve splits it into regions (ellipse-chord surfaces) — text path
  lines and construction curves keep the old exclusion semantics.
- **FIX badges** render only for explicit Fix-tool constraints;
  internally frozen points (trim/slot/ellipse) stay badge-free.

**Tests:** `cad_core_trim_test` 23 cases, ellipse trim-to-arc, spline
trim-split, four suite expectations updated to the new
crossing-line-splits-regions semantics; all 30 suites green; tsc clean;
user verified in-app (flower, ellipse trim + extrude, spline trim).

## 2D Pocket + laser pierce corner fix (2026-09-07)

Branch `cam/milling`, next CAM milestone after face milling.  Status:
core + tests + UI implemented; `pnpm test:core` all 40 suites green
(including the new `cad_core_pocket_2d_test` 9 cases); `tsc --noEmit`
clean; awaiting user in-app verification before commit.

### 2D pocket (`pocket_2d`)

- **Shared level helper** — `plan_stepdown_levels` extracted from the
  face-milling loop (stock top − stepdown descending, last level pinned
  at the face, extra levels inserted in (faceZ, stockTop), deduped,
  capped at 100 with a warning).  Face milling now calls it with empty
  extras — behavior pinned by cam_generators_test 47-50.
- **Generator** (`pocket_2d.cpp` + `impl/pocket_2d_generate.inc`):
  largest-|area| face wire as the outer loop (multi-wire faces allowed
  — face holes are pocketing's bread and butter), miter inset by the
  tool radius with face-milling validation; face inner wires +
  island footprints (`avoidance_regions`) grown by the tool radius
  (round joins); per-level island filter (`islandTopZ > levelZ + eps`);
  island-top levels inserted into multi-pass planning; face-milling row
  planner with per-piece clipping (a row splits into MULTIPLE pieces
  around holes/non-convex boundaries — every consecutive pair is
  emitted) and CW-loop subtraction via `clip_segment_to_polygon`.
- **Drivers** — `cam_generate.cpp` and `cam_refresh.cpp` now resolve
  `avoidance_regions` into witnesses with the same
  `resolve_geometry_reference` loop; a broken island fails generation
  AND degrades refresh to `error` (never silently cut into a boss).
- **CW clip pin** — `clip_segment_to_polygon` CCW-inside semantics
  pinned in cam2d_test before the generator was built on it.
- **Tests** — new `cad_core_pocket_2d_test` (9 cases): plain box fill,
  through-hole row splitting, island avoided below its top, island-top
  level insertion, single-pass + island, non-horizontal island error,
  broken island attestation (generate fail + refresh error), level cap
  + retract guards, avoidance payload round-trip.  `pnpm test:core`
  40/40 suites green.
- **UI** — `camPocketActions.ts` trigger (same witness-capture flow as
  face milling, no default stepdown = single pass); pocket button in
  CamMillingToolbar (gated like face milling); `CamPocketPanel` with
  tool dropdown, geometry section (pocket face re-pick, indexed island
  rows with remove, Add island), cutting params incl. clearable
  stepdown, status line; armed pocket face pick in App.tsx
  (`pocketPickArmed {opId, target: "outer"|"island"}`) — the next
  body-face click becomes the floor (machining_regions[0]) or an island
  (avoidance_regions appended); `stock:` faces rejected with a toast;
  mutual disarm with the origin/WCS pick arms; disarm on
  selected-operation change.  All copy via `cam.pocket.*` i18n keys.
  `tsc --noEmit` clean.

### Laser pierce corner fix (folded into the same working tree)

Test 25 exposed a pierce-selection regression: cam2d emits MITER joins
(no arc) at REFLEX corners with reachable miters, so the pierce corner
filter — which samples base-piece tangents on either side of a join arc
— saw no corner at all and returned π (candidate excluded as
"pointed").  `base_corner_interior` now has three branches: candidate
on a join arc → measure between the neighbouring base pieces; join arc
immediately before the candidate → measure across it; otherwise (miter)
→ measure between the two pieces meeting at the candidate.  Test 25's
fixture re-pinned to a real notch (a shallow dent's corners are
sub-60° pointed features the rule legitimately excludes) and Test 23's
comment corrected: the triangle tip's MATERIAL wedge is ~168.6° obtuse
(the ~11.4° figure is the walk's turn); the genuinely sharp corners are
the ~5.7° base corners, excluded by the both-wedges rule.  All 50
cam_generators cases green.

## 2026-09-16

### STEP import viewport performance (step-import-viewport-perf)

A real-world KiCad PCB assembly STEP (~30 MB, 291 solids, 14,898 faces,
78,167 unique edges) took ~30 minutes to appear in the viewport and left
the app sluggish afterwards.  Three commits:

- **Seam enumeration rewrite** (`873ff65`).  Two quadratic probes in
  `body_edge_vertex_helpers.inc` — per-edge face scans (O(E×F) ≈ 1.2B
  `IsClosed` calls) and per-vertex edge-map rebuilds (O(V×E) ≈ 12B
  ops) — were replaced by `BodySeamAnalysis`, one incidence pass per
  body with identical semantics.  Viewport rebuild on the board:
  1,879,387 ms → 2,861 ms; total import ~20–30 min → ~15 s.
- **Bounded pick entries for oversized imports** (same commit).
  STEP/IGES imports above 8,000 unique edges skip per-edge/per-vertex
  pick entries (78k edge lines + 156k vertex sprites had flooded the
  payload and scene graph).  Event size 47.5 MB → 16.8 MB, scene
  objects ~250,000 → 1.  Small imports unaffected.
- **Regression fix — decimated per-face pick proxies** (`41e925b`).
  The threshold broke sketch-on-face placement and body silhouette
  projection on the board (both worked after step 1; user-confirmed).
  Oversized imports now emit one pick proxy per face: a centroid fan
  over the outer wire (planar faces, boundary strided to the 48-
  triangle budget) or a strided triangulation subset (curved faces) —
  face ids, plane frames, and surface classification all flow, so
  sketch placement, face selection, and face-based features work while
  the payload stays bounded.  The UI's Project tool now routes body-id
  clicks on `step_import`/`iges_import` bodies to section/silhouette
  projection.
- **Tests** — new `viewport_seam_enumeration_test` suite: cylinder
  seam semantics, box keeps all, 600-solid tripwire (quadratic-
  regression tripwire), and the oversized-import proxy test (900 boxes
  + cylinder + 100-gon prism: 5,505 face proxies, every proxy within
  the triangle budget, verified fail-before/pass-after).  50/50 C++
  suites + `tsc --noEmit` clean; user-verified in-app.

## 2026-09-18

### Sketch auto-dimension regression fix (sketch/dimmensions)

The draft dimension badges regressed after the 2026-06 refactor: the
preview window could sit on top of the point where the user was placing
the end of a line and swallow the click (the 2026-05-28
`pointer-events-none` fix had been applied only to the post-commit
editor, never to the draft boxes); pointer moves re-focused +
re-selected the badge input every frame (focus flapping + OS cursor
flicker read as unexplained drag jerk); arcs showed a mislabelled
"length" badge and no dimension at all (the emitter skipped arc auto
dims unconditionally while the draft had one); ellipses had no preview
dimension whatsoever.

- **Click-through + fade** — NOTE: the `pointer-events-none` badge +
  pointer-proximity fade were tried and REVERTED during the session:
  click-through badges let a finishing click fall through to the canvas
  and commit the draft mid-edit (a three-point arc's third click).
  The badge form stays `pointer-events-auto`; placement safety comes
  from position (badges anchor away from the cursor). Focus-once guard
  in `focusDraftField` (no per-move focus/select churn) stayed.
- **Anchor restoration** — the rectangle length box moved off the
  cursor to the far edge midpoint (a693745 convention); the deleted
  rationale comments (f9da570 anti-trap, origin anchoring) restored.
- **Arc** — the draft badge is the arc's single dimension window: the
  `length` field shows the aim distance at stage 1 and the chord
  between the ends at stage 2 (`secondPoint`/`toolMode` carried on the
  session); typed values reshape the live draft and commit;
  post-commit follows the circle convention (auto dim deleted unless
  typed; typed/parameter value becomes a driving dim — the core's
  `update_sketch_dimension` arc_radius path, no new core command).
  The planned radial scene dimension (leader + arrowhead + label at
  the sweep mid-angle via a shared `computeArcPreviewGeometry`) was
  NOT landed — deferred.
- **Core emitter fix** — `sketch_curve_polygon_emit.inc` arc block now
  mirrors the circle block: explicit `arc_radius` wins, auto dim is
  the fallback, so a committed arc shows its radius dimension.
- **Ellipse (preview only)** — the ellipse draft got `radiusX` /
  `radiusY` boxes at the axis ends; typed values drive the live
  preview and the commit. No persistent ellipse dimension (the core
  has none) — UI-only by design decision.
- **Per-frame rebuild cache** — `renderDraftDimensions` skips the
  group dispose/rebuild when a key of all geometry inputs is
  unchanged (no more constant allocations while the pointer is idle).
- **Tests** — `cad_core_dimension_completion_test` gains
  `test_arc_auto_radius_dimension_emitted` (fail-before/pass-after on
  the emitter fix) and `test_arc_radius_update_drives_endpoints`.
  All C++ suites + `tsc --noEmit` clean.

### Arc draft double-window fix (sketch/dimmensions, same day)

User report during three_point arc creation (press first point, drag
toward the second end): TWO dimension windows appeared — one
non-editable showing the real distance "as info", one floating input
whose typed value was ignored. Investigation found the old/new mix:

1. **Old window** — `renderChordDraftDimension`
   (`draftPointerPreview.ts`) rendered a scene dimension (extension
   lines + arrows + sprite label) between the first point and the
   cursor for three_point stage 1. Scene geometry, not HTML — the
   uneditable "info" window. It predated the draft-dimension session
   system and was never removed when the HTML badge was extended to
   arcs.
2. **New window** — the `DraftDimensionFieldEditors` badge (the
   `length` field), anchored at the first click.
3. **Ignored value** — Enter at arc stage 1 was a silent no-op
   (`commitDraftDimensionSession` returned early without a
   `secondPoint`): type a value + Enter did nothing visible.

Fixes (UI-only, user-approved direction: one editable badge for both
stages):

- `renderChordDraftDimension` deleted (function + call) — the HTML
  badge is the arc's single dimension window.
- Stage-1 → stage-2 transition extracted as `advanceArcDraftSession`
  (`draftCommit.ts`), shared by the click commit and the new Enter
  path: the placed end re-projects onto the typed chord (direction
  preserved), the center_start_end lock clears (its stage-2 field
  means the chord), values recompute so the badge shows the chord
  that landed. **Enter at stage 1 now places the second end** instead
  of doing nothing.
- Stale mixed-state cleaned: the `draft_trace` arc diagnostic
  removed, the duplicated `circleTangentLineIdsRef` line fixed, the
  "radial dimension label" comments in
  `draftDimensionScreenPosition.ts` corrected, the unused `radius`
  screen-position key removed from `DraftDimensionScreenPositions`.
  The `main.tsx` localStorage crashlog stays until the ellipse crash
  is verified fixed.
- A radial scene dimension for arc stage 2 remains deferred.

Gates: `tsc --noEmit` clean; full `pnpm core:build` + `pnpm test:core`
re-run to close the previous session's open gate. AWAITING user
in-app verification (one badge during the arc draft, typed value +
Enter places the second end, no uneditable duplicate window).

### Arc radius badge restored (sketch/dimmensions, same day)

User: "the first dimension works but the second one (radius) does
not even show up." The double-window fix had left the arc with only
the chord/aim-distance field — the stage-2 radius readout the user
expected was missing entirely. Restored as the arc's second badge:

- `draftSessionFields("arc")` → `["length", "radius"]`. The radius
  value is live: circumradius of (start, secondPoint, current) via
  the shared `computeArcPreviewGeometry` for three_point, center
  distance start↔secondPoint for center_start_end; hidden (no screen
  position) at stage 1 and when the three points are collinear.
- Typed radius reshapes the draft: three_point moves the apex along
  the chord's perpendicular bisector until the circumradius matches
  (d = R + sqrt(R² − c²/4), apex side preserved; R < c/2 rejected);
  center_start_end rescales the session's arc-start point radially
  and re-clamps the end onto the new circle. The session's
  `secondPoint` now carries the reshape, so `adjustedArcSecondPoint`
  and `commitArcDraft` use it (the click-placed ref stays raw).
- Radius badge anchors at the arc center (circumcenter for
  three_point, first click for center_start_end, offset downward so
  it never overlaps the length badge).
- First keystroke over a live readout selects it first — typing "5"
  over "23.45" replaces instead of appending (shared with every
  other tool's badge).
- Post-commit: `applyArcExpression` applies a parameter expression
  typed into the radius field to the auto `dim-arc-<id>` dim (the
  arc previously fell through to the POLYGON branch);
  `shouldDeleteArc` keeps the auto dim when either field was typed.

Gates: `tsc --noEmit` clean (UI-only change; core untouched —
54/54 suites from the previous round stand). AWAITING user in-app
verification.

## 2026-09-19

### ISO drawing workbench — full implementation (PR #90, `aa9c4ba` on dev)

The drawing workbench landed end-to-end: core data model + HLR
projection engine + ISO 5457 sheets + sections + exports (P0–P9), and
the Fusion-style drawing workspace UI (R1).

- **Core (`core/drawing/`):** `DrawingDocumentData` (drawings → sheets →
  views → annotations, serialized in `.polysmith` files); projection
  engine iterating HLRBRep_Data directly with source-edge witnesses per
  visible interval (TNP-anchored; geometry-based matching because HLR
  splits circles at silhouettes and `IsSame` fails on the copies);
  revision-keyed `drawing_runtime` projection cache invalidated at every
  undo/redo branch switch and refreshed inside `bump_geometry_revision`;
  missing bodies degrade with `broken_ref` + warning + last-known
  projection marked stale. Section views cut with a half-space and
  hatch per ISO 128-3 (shared scanline hatcher, thin lines, 45°,
  0.7–3 mm); sheets carry the ISO 5457 furniture (frame, centring
  marks, grid-reference ticks, projection symbol) and an ISO 7200
  title block; `flatten_sheet` produces the deterministic
  `SheetPrimitiveStream` the viewport draws and the export backends
  consume (ISO 128-2 line styles applied in core, Annex-A corner rule).
- **Commands:** drawing_create/delete/set_active, sheet_create/delete/
  update, view_create/update/delete/move, section_update — schemas in
  `protocol/schema/`, TS mirrors, documented in
  [IPC-Protocol](IPC-Protocol) and
  [AI-CAD-Command-Language](AI-CAD-Command-Language).
- **UI:** six-tab ribbon (views/geometry/dimension/symbols/annotate/
  modify — geometry/symbols/annotate are disabled placeholders for the
  next phase); `drawingTool` state machine with Base View (orientation
  strip + iso + "Current 3D view" from the CAD camera), auto-projected
  mode (8 cursor sectors, slot math, exact-placement learning), section
  placement, move, delete; ghost previews ride the mouse with no
  round-trip per move (core-side preview cache); the workspace renders
  sheets only (workspace-leak discipline).
- **Exports:** SVG, DXF (libdxfrw), PDF (libharu). **New vendored
  deps:** libharu 2.4.4 + zlib 1.3.1 vendored in-tree (NOT submodules —
  the cad-core CMake builds both); osifont LGPL font bundled in
  `apps/desktop-ui/src-tauri/resources/fonts/`.
- **Tests:** 63/63 suites — hlr_provenance_test,
  cad_core_drawing_projection/section/sheet/title_block/dimension/
  save_load/export/pdf_export tests + golden files in `tests/golden/`
  (`POLYSMITH_UPDATE_GOLDEN=1` regeneration).

Gates: `pnpm core:build` + `pnpm test:core` clean per phase; `tsc
--noEmit` clean. AWAITING user in-app verification of the drawing
workspace milestone.
