# CURRENT - 2026-12-02: extrude fixes shipped; the cut defect is fixed

Branch `dev`, HEAD `08dc35ab` (pushed). Today's extrude/sketch/viewport work is
committed there; the vendored-library bumps (zlib 1.4, libharu 2.4.6, OCCT
V8_0_2, FreeType 2.15.0, planegcs 1.3) ride in the same commit.

## FIXED - a CUT that matches an existing bore removed nothing on a STEP body

The defect recorded below was **not** the boolean and **not** the imported
target. The two-sided cut's tool was built as two prisms fused at the sketch
plane, which leaves the lateral surface with a doubled seam and the mid circle
in its boundary wire; OCCT then drops that tool against a body whose bore lies
on the same cylinder. Measured on `projects/test.polysmith`: the same body cut
by a plainly built cylinder of the same radius lost 588.67 mm3, the feature's
own tool lost 0.

- `primitive_extrude_shapes.inc`: a symmetric or two-sided extrude is now ONE
  prism spanning both sides, offset by side 2. Fusing remains only where the
  sides are not one straight prism (a taper flips per side; a per-side start
  offset separates them).
- `compile_bodies_feature_insert.inc`: the pre-flight gate is gone. It asked a
  Common whether the tool "intersects with volume" and, when that Common gave no
  solid, fell back to bounding-box overlap - true for any two shapes whose boxes
  meet. It therefore missed the floating lump it was written for (a join into a
  void inside the body's box was welded in) and could not judge a cut. Booleans
  now run first and are judged from the result: a cut that changes no volume
  warns and leaves the body alone, a join that adds a solid instead of merging
  is refused. A failed boolean no longer replaces the body with the tool.
- A cut that takes the WHOLE body now removes the body instead of leaving an
  empty shell in the list (with its root primitive marked consumed, and its pick
  shape cleared). Guarded the way SolidCraft guards it (`tools_may_cover`,
  #15700 there): the removal is only accepted when the tool's box could cover
  the body, because a boolean that loses a body it could not cover is a kernel
  failure and deleting the part for it is the worst result available. A cut or
  intersect with no body left to act on no longer slips into the "new body"
  branch; a targetless JOIN still becomes one, by rule.
- Tests: `tests/boolean_cut_test.cpp` (the two-sided tool is one prism - fails
  on the fused construction) and `tests/boolean_result_test.cpp` (a join into a
  void is refused; a cut with nothing in its path is a no-op; a real cut cuts).
- Verified: `pnpm test:core` **96/96**; on the reported document the body goes
  35584.776 -> 34997.597 mm3, i.e. the cut now removes 587.18 mm3.

Remaining from this file: the earlier note below is kept for the record.

## The original report (superseded — kept for the record)

`projects/test.polysmith`: a cut whose cylinder has exactly the bore's radius
(9.6793) was a no-op — `BRepAlgoAPI_Cut` returned `IsDone() = 1` with the target
volume unchanged. Material really was across the bore: point-in-solid and a
3 mm box probe both find ~18 mm3 per probe point at `y = −19.5 … −18.0`.

What the original write-up got wrong, and the fix, are above. Two of its
ruled-out experiments are worth keeping as facts:

- fuzzy 1e-4 / 1e-3 / 1e-2, a tool grown up to 1 %, the compound path and
  per-solid cuts all left the volume identical — because the tool itself was
  dropped, not because the tolerance was too tight;
- the `Common(target, tool)` that "proved" there was no overlap returned 0.000000
  mm3 while the material was demonstrably there. Do not trust a Common to answer
  "is there anything to cut"; measure the result instead.

## Shipped on `dev` (2026-11-19/20)

1. **View cube, rebuilt** (squash of `fix/navigation-cube`): chamfered solid
   (6 faces + 12 edge strips + 8 corner triangles), light navigator palette in
   all seven themes, drag about the camera's own up axis, quarter-turn and
   60-degree corner snaps, Home/Fit/Backside/Menu buttons, orbit arrows, a view
   menu (menu glyph or right-click on the cube), double-click to frame. Reference:
   FreeCAD 1.1 `src/Gui/NaviCube.cpp` (`chamfer = 0.12`, 4/6 orientations, the
   button set) and SolidCraft's `docs/control-protocol.md`.
2. **G0 of the viewport-payload plan, both halves** (`IPC-Payload-Plan.md` §8):
   - *Per-face dedupe*: the body mesh carries `face_ids` (one face ordinal per
     triangle, base64 uint32) and the UI rebuilds each face pick proxy from it;
     `triangle_positions` / `triangle_indices` and the whole pick-budget path in
     `enumerate_body_faces` are gone.
   - *Packed face table*: five interned string tables, per-face enums as uint32
     indices, geometry as flat float32 blobs, `face_id`/`label` derived from the
     owner and the ordinal. `decodeSolidFaces()` runs in the schema transform, so
     every consumer still sees a decoded array.

Measured on `projects/laser board/LS ESP32 PRO V2.1_002.step` (292 bodies,
14,897 faces, 246,143 triangles): `get_viewport_state` **31.75 MB / 784 ms ->
20.13 MB / 284 ms**; `solid_faces` 15.04 MB -> ~1.6 MB; duplicated triangles on
the wire 3.07 MB + indices -> 0.

Two regressions found in the user's first test and fixed (`59ccf6ce`):
- `meshes[].face_ids` was missing from `viewportStateSchema`, and zod strips
  undeclared fields, so every face proxy fell back to a flat plane-frame
  rectangle and clicks resolved to the wrong face ("make sketch on the top,
  sketch on the side"). Guarded by `viewportStateSchema.test.ts`.
- `updateInitialCameraFrame` gated on `geometryKey`, which includes selection, so
  every face click re-framed the camera to the isometric ("the model keeps
  resetting to iso view"). It now gates on the model bounds.

User's verdict: **"it is still slow but usable for now."**

## Next (in order, all measured and written down)

1. **G1/G2 — split the viewport snapshot and make it incremental**: bodies (per
   body `mesh_revision`), overlay (sketch/reference), preview; request carries
   what the client has, reply carries only `body_updates` / `body_removals` /
   `overlay`. Targets: sketch open 61.6 MB -> < 0.2 MB; one-extrude commit -> one
   body. Design in `IPC-Payload-Plan.md` §8.
2. **One pick mesh per body** (UI only): 14,897 per-face BufferGeometries ->
   292, with a highlight proxy for the active face. Touches
   `sceneObjectPopulation.addSolidSceneObjects`, `pickModelTarget` (faceIndex ->
   `faceIds[faceIndex]`), `syncSolidFaceVisuals` and
   `addCamOriginPickMarkerObjects`.
3. **Phase H — stop recompiling every body**: `update_extrude_depth` spends 1 to
   2.6 s INSIDE the core for a 21 KB reply; dependency keys per body, reuse
   unchanged ones, with a cached-equals-cold rebuild assertion as the merge gate
   (`IPC-Payload-Plan.md` §9). This is the "you can do nothing but wait" cost,
   and no protocol change fixes it.
4. **G3/G4**: preview deltas, then binary arrays for what is left.

## Working notes

- Core rebuild after C++ changes: `pnpm core:rebuild && pnpm dev`. UI-only changes
  need `pnpm dev` but no core rebuild — except that face picking depends on fields
  the core emits, so a stale core silently degrades the UI (that is how the
  `face_ids` bug presented).
- Gates: `pnpm test:ui` 118/118, `pnpm test:core` 94/95 (the only failure is the
  orphan `cad_core_scratch_load_profiles_test.exe`, exit 3221226505, no source,
  not in CMake), `tsc --noEmit` clean, `pnpm lint` 0/0.
- `.tmptest/` holds the probes: `payload-fields.mjs` (per-field payload cost),
  `check-face-ids.mjs` (pick map covers every triangle), `check-face-pack.mjs`
  (packed table self-consistency), `flow-cost-probe.mjs` (sketch/extrude flows),
  `cube-theme-preview.py` + `cube-preview.py` (offline cube rasteriser).

# MERGED - dev @ e7324baf (view cube rebuilt on FreeCAD 1.1's navigator)

# MERGED - dev @ fce27782 (STEP assembly tree, colour and encoding fixes)

The user's verdict after that merge: **the assembly tree works, the app is still
far too slow** ("still very slow ... solidcraft is handle it without any delay
except when first time importing").

## TASK: make a 1,092-body import interactive (viewport payload + scene rebuild)

Measured baseline (`ESP32-P4C5-Module_Carrier_V1.5.step`, 1,092 bodies, 24,373
faces), core driven over IPC:

| call | size | time |
|---|---|---|
| `import_step` reply | 1.33 MB | 12-13 s (one-off, acceptable) |
| `get_document_state` | 1.33 MB | 89 ms |
| `get_viewport_state` | **61.6 MB** | **~6 s** |
| `select_feature` | ~0 | 35 ms |

`get_viewport_state` breakdown: `meshes` 32.18 MB (positions 7.95, normals 7.95,
vertex colours 7.95, indices 8.19); `solid_faces` 30.03 MB (per-face metadata
**19.15 MB** = 786 B x 24,373 faces, plus 10.88 MB of its own triangles which
duplicate the mesh geometry); `edges` 2.06; `bodies` 0.33.

Steps, in order (each one measurable on its own):

1. **Pack the per-face metadata.** 786 B per face of JSON (ids, plane frames,
   colours, per-face triangle lists) is the single largest block. One flat
   Float32/Int32 block per body plus a face-id index. Target: 19.15 MB -> 1-2 MB.
2. **One pick mesh per body instead of one per face.** 24,373 pick objects with
   their own geometry become ~1,092: keep one `u16` face id per mesh triangle and
   resolve a hit through that. Removes the 10.88 MB of duplicated triangles and
   the 24,373 scene objects (the scene-graph cost is what makes interaction
   sluggish, not just the transfer).
3. **Colour palette instead of per-vertex RGB.** The file uses ~50 colours; ship
   palette + one u8 per vertex. -8 MB.
4. **Drop normals, compute them client-side** where the core's are not needed
   (keep them where flat shading depends on them; measure first). -8 MB.

Acceptance:

- `get_viewport_state` well under 20 MB and under 1 s on the carrier;
- orbiting/panning the board does not rebuild the scene (it must not call it at
  all while only the camera moves);
- selecting a face/edge on the board stays under ~100 ms end to end;
- a second import of the same file does not re-send geometry the core already
  has (the UI keeps it; only the delta travels).

Files: `core/viewport/viewport.cpp` and `core/viewport/impl/*` (payload build),
`protocol/schema/events.schema.json` + `wiki/IPC-Protocol.md` (wire format),
`apps/desktop-ui/src/lib/viewportScene.ts` (scene build), `primitiveObjects.ts`
(pick meshes), `layout/viewport/sceneTargetPicking.ts` (hit resolution).

## Standing lessons from this round (do not re-learn)

**Colour:** imported bodies carry their paint in per-vertex colours, and a
material colour multiplies them. `applyPrimitiveVisualState` used to stamp the
theme body grey (`#45475a`, linear 0.06) on every body, a ~16x multiply that made
imported boards dark and blue. `PrimitiveVisual.usesVertexColors` now suppresses
that tint. Anything that writes `baseMaterial.color` must ask whether the body's
paint is vertex colours - both the geometry builder and the visual-state pass do.

**Encoding:** never rewrite a source file through PowerShell (`Get-Content -Raw`
+ `Set-Content`); it decodes UTF-8 as CP1252 and mangles every non-ASCII
character. `pnpm lint:architecture` fails on re-encoded sequences in
`apps/desktop-ui/src`, `native/cad-core/src`, `wiki` and `scripts`.

**Hooks:** a React hook below an early return unmounts the whole UI; `pnpm
lint:hooks` is the gate.

**Git:** commit only what the user approved; `projects/` and `.tmptest/` never
travel.

# DRAG DESIGN — write it down before writing it again (2026-11-06, end of day)

## Decisions taken (user, 2026-11-06)

1. **A refused drag says so ON THE CANVAS**, not only in the Logs panel. The core has to
   report the refusal with a reason; the viewport shows it as a transient notice.
2. **An end is an ordinary handle (option A).** A line's end is not special because the
   line is tangent: dragging it is a normal drag, and if a constraint (typically a
   length dimension) blocks it, the drag is refused with that reason on the canvas.
   The guard must therefore test whether the end really IS the contact point — the foot
   of the perpendicular from the circle's centre onto the line, within ~1e-3 — and not
   merely "this vertex is an end of a tangent line". test3's line-1 overruns its contact
   by 4.46 mm and was wrongly refused as "the contact point of a tangency".
   ORDER MATTERS: relaxing that guard without the feasibility gate re-opens the hole
   where the solver stretches the line and rewrites the dimension, so the gate comes
   first and the guard relaxation rides on top of it.

Today the drag path was patched live for hours and the result was churn: each fix made
one gesture right and broke another (the suite caught two regressions, the user three).
The user chose to **revert the whole day's uncommitted drag work**; the tree is now at
`8895a98e` and clean. The next attempt MUST be written first, from the rules measured
today, with one test per gesture.

## The rules the user stated, and the measurements behind them

1. **A constraint is applied; the other geometry complies.** "If line is constrained by
   dimensions it should not stretch but move the circle."
2. **A drag never writes a dimension.** Auto/readout dimensions may follow geometry;
   a driving dimension may only change through an explicit edit. (Root cause found:
   user dimensions were being demoted to `is_auto` on load — fixed in `6ce120fe`.)
3. **A drag moves the point as far as the constraints allow, then stops.** It must
   never hand the solver an unsatisfiable state: measured, six identical drags on one
   sketch produced line lengths 88.255 / 88.255 / 88.255 / 93.221 / 93.221 / 95.646 —
   the drag's own move was bit-identical, so the variance was entirely the solve.
4. **Fusion keeps the tangency no matter how you drag** (user tested it).

## Gestures that must each have a test

| gesture | expected |
|---|---|
| free end of a dimensioned line, no relations | whole line translates, dimension unchanged |
| free end of a dimensioned line bound to a circle | line translates, **circle translates with it**, dimension unchanged |
| free end of a dimensioned line **tangent** to a circle | line translates, **circle translates with it**, tangency exact, dimension unchanged |
| shared apex of TWO dimensioned tangent lines | both lines translate, circle moves once (each *vertex* once — double-apply moved the apex 2×delta), dimensions unchanged |
| the contact point of a tangency | refused with a message that says so |
| an end that OVERRUNS its contact (test3 line-1, 4.46 mm past) | ordinary drag — the guard must test the foot of the perpendicular, not "is an end of a tangent line" |
| circle dragged by its centre, tangent lines attached | lines carried with the circle; an UNDIMENSIONED tangent line may instead pivot about its start (`test_circle_tangent_drag_keeps_the_anchored_start`) |
| a drag that cannot move at all | refuse and say why — the user cannot see the Logs panel by default |

## Implementation shape (what the measurements point to)

- One entry point that computes the target delta, then **one** feasibility loop: try the
  full move, then ½, ¼ …; accept the first that leaves every driving dimension, every
  tangency and every point-on-curve binding satisfied; otherwise restore and report.
  `update_sketch_vertex`'s circle/arc centre branches need the same loop — today they
  have none, which is why "the circle drag stays behind and then stretches".
- No path may write a driving dimension: `auto_only` must apply everywhere in the drag
  path, including the refresh's post-solve sync for commands that only move geometry.
- Hand-rolled translations must be **idempotent per vertex** (shared apexes) and per
  circle (two tangent lines sharing one circle).
- The UI preview must mirror exactly this, or it will keep "stretching then bouncing".

## Known traps, measured

- `solver_touch_guard.inc`: DogLeg moves geometry no constraint can reach; the restore
  is a heuristic. Its closure does NOT seed a relation's circle (only the line) — fixed
  in the reverted work, must come back.
- planegcs holds a dimension to 1e-13 but a tangency only to ~0.08 mm on an
  underdetermined system; a tolerance of 0.1 mm is the practical gate for relations.
- Freezing the unreachable vertices before the solve made every drag infeasible (the
  closure is incomplete) — do not retry without building the closure from the
  constraints themselves.

# IN PROGRESS: next phase — H/V preview, tangent drag, first-vertex rule (2026-11-04)

User's instruction: *"log it and let's move to fix the T line and constraint line
move and fusion rule for first vertex."* The dimension finding is logged in the
target-policy section; this section tracks the three fixes.

## Done, uncommitted: the preview keeps H/V on the dragged line

`layout/viewport/endpointDrag.ts` — the preview used to strip `constraint` from
**every** line, so the dragged line rotated freely and the commit snapped it
back ("the line can be dragged out of horizontality but snaps back, and the
length is changed with the projection to the horizontal of the point where it
was committed"). Now the H/V constraint is kept on the line that owns the
dragged vertex, and only the other lines are stripped — Fusion keeps the line H
throughout the drag. `tsc --noEmit` clean, `pnpm test:ui` 25/25. **In-app
verification pending.**

## Done, uncommitted: Fusion rule 1 for dimension edits

`dimension_update.inc` — the `point_distance` placement already moved only the
SECONDARY point, but the solver's least-move then spread the change over every
free variable. The primary vertex (`dimension.entity_id`, the point the user drew
first) is now frozen for that refresh, so the edit lands on the other point and
the circle.

Measured on the user's `test2.polysmith`, dimension 80 → 90:

| | before | after |
|---|---|---|
| free end (first vertex) | −120.5704 (moved −7.30) | **−113.2672 (unmoved)** |
| bound end | −30.5704 (+2.70) | −23.2672 (**+10.00**) |
| circle centre | 3.4676 (+2.70) | 10.7708 (**+10.00**) |
| radius | 34.038 (fixed) | 34.038 (fixed) |

90 → 70 moves the centre −20 and the bound point −20, free end unmoved — the
circle translates by exactly the needed delta, radius untouched, and the drift no
longer accumulates. The circle DOF is the one the user confirmed for a dimension
edit ("160° observation is for changing the line dimension").

New test: `test_a_dimension_edit_keeps_the_first_vertex` (the same geometry the
IPC probe used; every assertion in it failed before the change — the free end
moved to (−71.468, 9.849) there). `pnpm test:core` 92/92.

**Still needs the core copy**: the running app locks `build/cad_core.exe`, so the
post-build copy fails while it is open — close the app before rebuilding.

## Done, uncommitted: the sketch can no longer be poisoned by a drag onto the centre

The user: *"Very important I drag the point on the circle to the circle center and
snapped. from that moment on the line can be stretched to a dimension and on
commit stays on that final dimension as before was snapping back"* — plus a wall
of `sketch solver failed … status=2` (dofs 3..8 and −3) in the Logs panel.

Measured on their saved file: `vertex-16` sat **0.0000 from the centre of an
r = 38.022 circle** — a 38 mm `point_on_circle` violation. `point_on_circle` has
no gradient at the centre, so the solve could never recover: **every** refresh
failed from then on, which also marked dimensions driven (`dim-…-vertex-19-vertex-20-x
driven=true`) so they stopped driving — hence the "no more snap-back" the user saw.

Two changes:

1. **Drag projects the point onto the rim first** (`update_vertex` in
   `sketch_line_vertex_update_commands.inc`): a curve-bound point is placed on its
   circle before the solve, so a drag toward the centre slides along the rim and the
   solver never sees the degenerate target (no failure line at all).
2. **New authority pass** `enforce_point_on_circle_constraints`
   (`anchor_relation_enforcement.inc`, declared next to the arc pass, called from
   `refresh_sketch_derived_state`): projects an off-rim bound point back radially,
   using the owning line's direction when the point sits exactly on the centre.
   It reads the point position from the LINE caches, not the vertex table — during
   a refresh the drag has already written the caches and the table is stale
   (measured: the pass first saw (10,0) while the line had moved to (0,0), and did
   nothing).

Verified over IPC: a drag to the centre leaves the point at (10,0) on the rim with
no solver failure · **the user's poisoned file heals on load** (violation 38.022 →
0.000, `vertex-16` → (5.181, 0)) and a dimension edit on it now produces **zero**
solver failures. A freshly loaded *broken* file still logs one failure, because the
repair runs after the solve; saving it clears that.

New test: `test_a_bound_point_dragged_to_the_circle_centre_is_repaired`.
`pnpm test:core` 92/92.

**Open:** the user also reported that a dimensioned line dragged by its free end
"stretches and snaps back … moving free and a circle center unpredictable". A
core-level drag currently REWRITES the dimension (measured earlier: 50 → 60 with
`line_length=60`), so there is nothing left to snap back — that report may be
collateral of the poisoned sketch above. **Re-test it after this fix** before
changing the drag/dimension policy; if it still misbehaves, implement the Fusion
rule (keep the dimension; the circle absorbs — translate or enlarge depending on
the line's creation direction).

## FIXED TODAY (2026-11-06): three real defects behind "the dimensions change / the solver fails"

Reproduced every step with the user's saved `projects/test.polysmith` (shared apex,
two lines tangent to one circle, both ends bound to the rim, equal length, two
DRIVING 223.0223 mm length dimensions; 7 equations, 2 freedoms = the apex).

1. **The load path demoted user dimensions to auto — THE root cause.**
   `feature_parameter_sketch_dimension_parser.inc` had a backward-compat fixup
   ("dimensions from older saves lack `is_auto`, guess from the id") that ran
   UNCONDITIONALLY: any id starting `dim-line-` was re-marked AUTO even when the
   file said `"is_auto": false`. A dimension created with the Dimension tool is
   exactly that (the auto one promoted in place, id kept), so every reload turned
   the user's driving dimensions into display-only readouts — removed from the
   solver, skipped by the drag path, free to be re-measured. Measured: the file
   holds `is_auto:false, value:223.0223`; after `load_document` the same
   dimensions read `is_auto:true`. The fallback now runs only when the payload
   really lacks the field.
2. **The equal-length pass renumbered the user's dimension before the solver ran.**
   `equal_length_relation_enforcement.inc` resizes the driven line to the
   reference length and then called `sync_line_dimension(parameters, line)` with
   the "re-measure everything" default: an apex drag of 10 mm was turned into
   223.0223 → 234.8618 mm of *dimension* while nothing had solved yet, and the
   solver then "enforced" the new number. It now passes `auto_only`.
3. **The rigid translation fired on relation-bound lines.**
   `update_sketch_vertex` translated any explicitly-dimensioned line, which on
   this sketch broke tangency + both rim bindings + both length dimensions at
   once, leaving the repair chain unable to recover — the `status=2, dofs=2` storm
   in the log. Such a line is now SOLVED, not translated: the translation is
   skipped when the line carries a tangent/equal-length/parallel/perpendicular
   relation or an anchored endpoint. Result: **0 solver failures** on every drag
   of that sketch.

Also: `enforce_tangent_line_circle_relations` now leaves a line that is ALREADY
tangent alone (scale-aware tolerance), instead of re-projecting its end onto the
contact point and overriding whatever pinned its length; and a failed solve logs
the sketch's whole constraint/dimension/relation inventory, so a report without
the document is diagnosable.

`pnpm test:core` 92/92 (after narrowing the circle/arc-centre drag back to
re-measuring, which `test_moving_a_circle_centre_does_not_push_the_dimensioned_free_end`
documents as intended).

**Remaining (measured, not yet fixed):** on that sketch the solve still leaves the
lines 0.30 mm off exact tangency (trace: after solve `d − r = -0.3049`), the
tangency pass then projects the ends, and the post-solve sync records the longer
length (223.022 → 228.406, +2.4 %). So the dimension still drifts by ~2 % on that
sketch, with no solver failure and no failure log. Next: why planegcs reports
success with a 0.3 mm residual for `addConstraintTangent` here — the trace shows
the radius written back unchanged (50.2283) while the tangent constraint implies
49.925.

## ROOT CAUSE FOUND: the "dimensions" that change are AUTO readouts (2026-11-04, end of session)

The user's saved `test.polysmith` (two tangent lines, equal length, a 96.526 mm label
on each) contains:

```
dim-line-line-1  line_length  96.526  driven=false  is_auto=TRUE
dim-line-line-2  line_length  96.526  driven=false  is_auto=TRUE
```

**They are automatic dimensions** — the readouts the core maintains on every line —
not constraints. So:

- dragging the circle makes the tangency re-projection change each line's length
  (geometry: for a tangent line L = √(d² − r²), so moving the circle changes it);
- the auto dimensions then follow, exactly as designed;
- nothing violated a constraint, which is why "it complies by changing the length".

Replaying the same drag through the core on that file: both lines end **exactly
tangent** (`d − r = 0.0000`), the circle moves by the drag delta, no solver failure
— only the auto readouts change.

The confusion is a UI one: **auto dimensions are drawn identically to real ones**
(same label, same style), so a 96.526 label reads as a constraint when it is a
measurement. That is the last thing to fix here, and it is a product decision:
hide auto dimensions by default, or render them visibly differently (grey /
parenthesised / dashed extension). **Not implemented — needs the user's call.**

Tried and reverted: re-measuring only auto dimensions in `sync_line_dimension`
(explicit ones never rewritten). Four suites broke (rectangle constraints, sketch
profile, transform, …) because trim/transform/the rectangle tool rely on the
dimension following the geometry they produce. Comment left in place.

## Done, uncommitted: the tangent line previews its projection

On a fully-constrained sketch the user saw *"one tangent disconnects"* during a
drag, with the log showing `rigid=true` for a tangent line: the preview translated
it, which breaks the tangency by definition, and the commit's
`enforce_tangent_line_circle_relations` then re-projected the end — the visible
"disconnects, then recovers".

The preview now mirrors the core: when the dragged line carries a
`tangent_line_circle` relation and the user drags its START (the far END is the
contact point, per the relation's contract), the END is re-projected onto the
tangent point using the same formula and the same nearest-branch choice as
`enforce_tangent_line_circle_relations`, and the circle is left where it is.

`tsc` clean · `pnpm test:ui` 28/28.

## Open: fully-constrained sketches still fight the solver

From the same log, two symptoms that are NOT preview-related:

- `sketch solver failed - solver failed to converge (status=2, dofs=2)` right after
  `auto-constrain: dofs 6 -> 3, added 1` — the auto-constrain result plus the
  tangencies/dimensions leaves the core solver without a solution;
- `solver moved unconstrained geometry by 201 / 99 / 80 / 57 / 50 mm; restored it`
  repeatedly while dragging a free line — the solver is moving geometry it should
  not touch, and the guard puts it back (so the user sees a jump that recovers).

Both need their own pass in the core (solver + guard), not more preview work.

## Done, uncommitted: preview = commit for rigid lines, labels and badges follow

After the deterministic preview landed the user reported: *"it works now for circle
and for line with dimension … the line keeps the angle as well. line to circle also
works"* — two cosmetics left, both fixed:

1. **Dimension label stayed behind** → `update_sketch_vertex` now shifts the stored
   `label_x`/`label_y` of every dimension measuring the affected line by the
   measured span's MIDPOINT displacement, so the annotation keeps its standoff
   under a translation *and* a stretch. Measured: line (10,60) → (20,70) with the
   label at (35,20) → label (45,20), value unchanged.
2. **Constraint badges did not follow** → `endpointDragConstraintDeltas` now uses
   the same rule as the preview/core: the far end's delta is the full delta for a
   dimensioned line, the off-axis part for an H/V line, zero for a free line; a
   line-mounted badge (H/V, tangency) moves by the midpoint average, and a
   `point_on_circle` badge on the far end moves by the far end's delta.

`pnpm test:core` 92/92 · `tsc` clean · `pnpm test:ui` 28/28. The temporary
`ipc_cmd` command trace is removed again; the one-line-per-drag `endpoint_drag`
log is kept until the drag work is signed off.

**Still to do:** the dimension label is not *previewed* — it stays put during the
drag and lands correctly on commit. Adding a label delta to the preview scene
update is a separate, mechanical change.

## Done, uncommitted: the preview lets the drag win over H/V too (2026-11-04)

Reported after the axis-carry change landed: *"the line does not stretch anymore but
allow me to rotate it and snaps back at the original angle … Horizontal constraint
does not allow to drag (actually move) in Y still."*

The core carries the far end, but the **preview** did not: with `horizontal_l`
applied and the dragged point left active, the WASM solve clamped it back onto the
axis (no visible Y motion — "does not allow to move in Y"), and for a line whose
other end is bound to a circle the solve failed, which falls back to moving the
dragged point alone ("rotates, then snaps back on commit").

`endpointDrag.ts` now freezes the dragged point for any line that is axis-locked
(H/V) or explicitly dimensioned, so the solver moves the FAR end — a translation,
which is what the core commits.

**Still open:** the dimension annotation's standoff from the line changes when the
line rotates ("rotating the line clockwise increases the distance, decreases the
other way") — reported as pre-existing. Needs to know whether it is visible in
committed geometry (move tool) or only in the drag preview, and which operation
reproduces it.

## Done, uncommitted: an H/V constraint moves the LINE, not just the point (2026-11-04)

The user: *"talking about H and V constrained lines in Fusion can also move x and y
direction in the same time. same like a line with dimension in Fusion."*

`propagate_connected_point_move` used to CLAMP the dragged point onto the line's
axis (`line.start_y = line.end_y`), so the vertical part of a diagonal drag was
silently discarded and the line never moved. The axis is an invariant, so it is now
honoured the same way a dimension is: **the far end takes the dragged point's
off-axis coordinate**, which translates the line along the constrained axis and
lets the drag stretch it along the other one. (Same branch as the circle-bound
case, so both now behave alike; a fixed far end still falls back to the clamp.)

Measured over IPC: line (0,0)→(100,0) with H, drag the end to (110,10) →
**(0,10)→(110,10)**: moved up 10 mm AND lengthened 10 mm, H kept, no solver
failure. A bound point on a circle now also lands at the circle point at the new
height instead of being pinned at the old one.

One existing test encoded the old clamp: `parametric_arc_test.cpp`'s H case
asserted the endpoint at (20,10) (the only circle point at the old height). It now
asserts **(28.660254, 5)** — on the r=10 circle at the drag's height, radius and H
both honoured, and 3.66 mm from the cursor instead of 7.07. The comment in the test
records both behaviours and why it changed.

`pnpm test:core` 92/92.

## Done, uncommitted: the drag preview ignored EVERY dimension (2026-11-04)

The user: *"the line does not translate but stretch and snaps to old direction
same like before with the line to circle … Now also the normal lines not connected
to circle are snapping"*, with a manually-created dimension.

**Root cause (UI, not the core).** `planegcsBridge` and `speculativeSolve` skipped
"auto" dimensions by testing `dim.expression.length === 0`, because "the TS type
doesn't carry is_auto". But `is_auto` was being **stripped by the zod schema**
(it was not declared), and a tool-created dimension also has an empty
`expression` — so the preview solve ran with **no dimensions at all**. The preview
stretched the line freely, the core then committed the rigid translation, and the
pair reads as "stretch, then snap".

Fixed:

- `documentStateSchema.ts`: declare `is_auto` (it was silently dropped).
- `types/geometry/sketch.ts`: `is_auto?: boolean` on `SketchDimensionEntry`.
- `planegcsBridge.ts` + `speculativeSolve.ts`: skip `dim.is_auto` instead of the
  empty-expression proxy.
- `endpointDrag.ts`: when the dragged line carries an explicit dimension, freeze
  the dragged point for the preview solve so the solver moves the far end (a
  translation) instead of pulling the cursor back.

Core verified separately, through the app's own binary (`build/cad_core.exe`),
for both dimension kinds the UI can create:

| dimension | drag the free end +10 | result |
|---|---|---|
| `line_length` (explicit) | (10,0)→(60,0) | → (20,0)→(70,0), circle (10,0), dim 50 |
| `point_distance` (explicit, x) | same | → (20,0)→(70,0), circle (10,0), dim 50 |

`tsc --noEmit` clean · `pnpm test:ui` 28/28 (7 files).

## Done, uncommitted: only the dragged line's badge moves (2026-11-04)

Reported: *"a totally unrelated line steals the H constraint during preview and
jumps back to its own line during commit"*.

Cause: `endpointDragConstraintDeltas` (`layout/viewport/endpointDrag.ts`) moved a
line-mounted badge by half the delta whenever
`lineContainsVertex && sketch.lines.some(line => line.line_id === constraint.entityId)`
— and that second test is true for **every** line in the sketch, so dragging any
vertex slid the H/V badge of every other line too. It now moves only the badges of
the line(s) that actually contain the dragged vertex (`draggedLineIds`).

Unit test added to `endpointDragConstraintDeltas.test.ts` ("moves only the dragged
line's H badge, never another line's"). **That test file was not listed in the
`test:ui` script at all**, so its two existing cases never ran — it is registered
now (`pnpm test:ui` 28/28, 7 files).

## Expected unreachable: the rigid-translation report (needs the document)

The user reports a horizontal line on a circle *not* translating: "stretch and
snaps to old direction". The app is running the 14:32 core (started 14:37), which
**does** contain the rigid rule, so the line did not qualify under it — i.e. its
dimension is `is_auto` or `driven`. Both are deliberately excluded: auto dimensions
exist on every line and making them rigid broke
`test_the_attached_end_follows_the_host`. **Ask for the saved sketch** to confirm
which flag that 60.44 dimension carries.

Note the UX tension this exposes: PolySmith *draws* auto dimensions, so a user
reads 60.44 as a constraint even when the core treats it as bookkeeping. Deciding
whether auto dimensions should be rigid (and if so, which drags stay free) is a
product call, not a bug fix.

## RESOLVED: the fork — Fusion's "the whole line moves" is implemented

The user checked Fusion again: *"I draw a line, make dimension and drag one end
[it] just moves the whole line"* — the dimension is parametric, so the drag cannot
change the length; the line travels instead. **That is what is implemented now**
(`update_sketch_vertex`):

- A line carrying an **explicit** (non-auto) driving dimension between its own two
  endpoints is translated as a whole: the far endpoint is carried by the same
  delta, so the length — and the dimension — are unchanged.
- **Auto dimensions do not count.** Every line gets an auto `line_length` at
  creation; treating those as constraints made *every* drag rigid and broke
  `test_the_attached_end_follows_the_host` ("got (110,0)" instead of (80,0)).
  Only a dimension the user created or edited (`is_auto == false`) makes a line
  rigid, so plain lines still stretch exactly as before.
- **The bound circle travels with the line**, and every *other* point bound to
  that circle rides it too (the user's sketch has two lines on one circle; without
  the ride the second point was left off the rim and the solver redistributed the
  drag — the free end lagged the cursor by 1.6 mm). This is the user's "moves the
  circle" plus "enlarges" observation, with the radius fixed.

Today's earlier `point_distance` sync (side A) is **reverted**;
`sync_line_dimension` re-measures `line_length` only, with a comment saying why.

Verified on a clean sketch over IPC: line (10,0)→(60,0) on an r=10 circle, driving
x-dimension 50; drag the free end +10 → line (20,0)→(70,0), **circle (10,0)**,
radius 10, **dimension still 50**. `pnpm test:core` 92/92. New tests:
`test_a_dimensioned_line_moves_as_a_whole`,
`test_a_dimensioned_line_on_a_circle_moves_the_circle`.

**Caveat found in the user's saved `test.polysmith`:** its driving dimension says
**57.72** while the geometry measures **74.82** — a leftover from the
centre-poisoning episode. That inconsistency makes the solver pull the line on
every drag (the free end lagged 17 mm in a probe), and no drag rule can fix a
dimension that is already violated. The dimension needs to be deleted and
re-created (or the sketch re-dimensioned) once.

## OPEN POLICY FORK (2026-11-04, late): does a drag rewrite a driving dimension?

The user: *"I am not sure I still want the line to stay at the new dimension. I
think if I want to stay parametric I should follow more closely Fusion."*

Everything else in this file now says **constraints are invariants** (a dimension
edit translates the circle, the tangent drag is refused, only trim removes), but
the drag path still says the opposite: a drag **rewrites** the dimension
(`5dede4e0`, plus the `point_distance` sync added today). Both cannot hold.

| | A — drag overrides the dimension (today) | B — Fusion: the dimension is invariant |
|---|---|---|
| drag a dimensioned line's free end | the line stretches and the dimension's value follows the drag | the line cannot stretch; the other geometry absorbs the drag (for a circle-bound line the circle translates or resizes, per the creation-direction rule) |
| stability | simple, and the user originally chose it because it "avoids the solver exploding my sketch" | needs the drag projected onto the constraint manifold — the harder path |
| consistency | differs from every other rule added today | matches them |

**If B is chosen, today's `point_distance` sync must be reverted** (it is the
opposite edit), and the free-end drag needs the DOF rule the user described:
circle→canvas drag moves the circle, canvas→circle drag enlarges it.

**State right now:** the `point_distance` sync (`sync_line_dimension`) is
implemented and passing — it sits on side A. It is small and isolated, so
reverting is cheap. **Waiting on the user's decision before touching it.**

## Done, uncommitted: a point-to-point dimensioned line follows a drag

A line drawn point-to-point carries a `point_distance` dimension instead of a
`line_length` one, and `sync_line_dimension` only re-measured `line_length` — so
on those lines a drag was undone by the solver (which dragged the circle centre
with it). `sync_line_dimension` now also re-measures a driving `point_distance`
whose two target vertices are that line's own endpoints (respecting `x` / `y` /
euclidean display). Measured: drag the free end 60 → 80 keeps the line at 80, the
dimension follows 50 → 70, the circle is untouched, no solver failures. New test
`test_a_point_distance_dimension_follows_a_free_end_drag`; `pnpm test:core` 92/92.

**This is side A of the fork above.**

## Done, uncommitted: the tangent contact point's drag is REFUSED (option B)

The user chose B: *"fusion refuse the drag and after removing the tangent
constraint then it behaves poorly … so I think B and tangent removed goes to C
that is very predictable."*

- Core: `update_sketch_vertex` returns the document unchanged when the dragged
  vertex is the contact point of a live `tangent_line_circle` relation, and logs
  `drag refused: the point is the contact point of a tangency (remove the tangent
  constraint to move it)` to the Logs panel. The relation is **kept** —
  `drop_tangent_relations_for_dragged_tangent_point` and its call are deleted.
  Once the user removes the tangency the guard no longer applies and the drag is
  ordinary (their "C").
- UI: the preview refuses the same drag (the dragged vertex stays where the
  sketch has it), so the point cannot animate to the cursor and snap back on
  commit.
- Test: `test_dragging_a_tangent_endpoint_lands_where_released` is replaced by
  `test_dragging_a_tangent_contact_point_is_refused` — the contact point does not
  move, the relation survives, and the free end is untouched.
- `pnpm test:core` 92/92 · `tsc --noEmit` clean · `pnpm test:ui` 25/25.

## Decided: the tangent ("T") line drag — option 2 (refuse), implemented above

The three options were: (1) keep the tangency by moving the line's start so the
contact point follows the cursor, (2) refuse the drag, (3) keep the old
"drop the relation" behaviour. **The user chose 2**, with the extra constraint
that the relation stays (their "B"), because after a manual removal the drag
falls back to their "C", which they called "very predictable".

## Decided: which circle DOF absorbs a dimension edit — translate, radius fixed

"160° observation is for changing the line dimension. the drag or enlarge is for
dragging from the free end of a line with dimension and the action depends of the
line direction when was created." So a **dimension edit translates the circle and
keeps the radius** (implemented), while the free-end-drag case (translate or
enlarge, depending on the line's creation direction) is still **not
implemented** — it belongs to the #3 drag-vs-dimension item.

## Order

1. H/V preview — done above.
2. Tangent drag (+ preview strip) — needs decision 1.
3. First-vertex rule for dimension edits — needs decision 2; the biggest of the
   three (it is the `test2.polysmith` drift).

---

# DONE (uncommitted): #5 — an H/V line onto a circle follows Fusion (2026-11-04)

Same branch. The one case the user carved out of the "rabbit hole": *"the
horizontal or vertical line to a circle though needs to be solved."* They then
checked Fusion and gave the rule:

> *"Fusion keeps the constraint and moves the line with the circle keeping the
> \"H\" if the circle moves vertical and stretch the line keeping the free end of
> the line fix if circle moves horizontal."*

## Both Fusion behaviours are one change

The clamp in `propagate_connected_point_move` forced a moved endpoint onto the
line's H/V axis. For a point bound to a curve (`point_on_circle` /
`point_on_arc`) that is unsatisfiable — the point may only exist ON the curve.
Measured before: circle r = 10 with a horizontal line from its rim, circle moved
up 5 mm → the point was left **1.18 mm off the circle** and the core logged
`sketch solver failed - solver failed to converge (status=2, dofs=1)`; the
document was left inconsistent with the "H" badge and the "O" badge both up.
(That is also case #13: the solver-failure path leaves partial geometry.)

Now a curve-bound moved point is not clamped; the axis is enforced on the
line's FREE end instead. That yields both Fusion behaviours from one rule:

- circle moved **perpendicular** to the line → the point rides, the free end's
  y follows the point → the line **translates**, "H" kept;
- circle moved **along** the line → the free end's off-axis coordinate does not
  change → the line **stretches**, the free end stays put.

## Verified (core, over IPC)

| step | result |
|---|---|
| H line (10,0)→(30,0) on r=10 circle, circle up 5 | line (10,5)→(30,5), `constraint="horizontal"`, point on circle, **no solver failure** |
| then circle right 5 | line (15,5)→(30,5): point rode, free end still x=30, "H" kept |
| drag the bound endpoint to (0,−10) (item A's case) | point lands at (0,−10) on the circle, **H kept**, far end carried to (30,−10) |

`pnpm test:core` **92/92** (90 real targets); two new tests in
`committed_attach_test.cpp`:
`test_moving_a_circle_vertically_carries_its_horizontal_line`,
`test_moving_a_circle_horizontally_stretches_its_horizontal_line`.

## What this changes vs item A

`release_axis_constraints_for_bound_vertex` is **gone** — a curve-bound drag no
longer drops the H/V badge at all; the line follows instead. The landing
position the user approved earlier (the point stays where released) is
unchanged and is still asserted by
`test_dragging_a_circle_bound_endpoint_lands_where_released`. **In-app
verification pending; nothing committed.**

**Not touched** (still the old "drop" behaviour, deliberately): #6 tangent
contact drag, #9 move tool, #3 drag-vs-dimension, #8 sliding a T.

---

# TARGET POLICY — **NOT ENFORCED** (2026-11-04, user's words)

> **Nothing below is implemented.** No code in this repo enforces it; the table
> records the user's target model so a later session does not have to re-derive
> it. The user's instruction when it was written: *"I think this is a rabbit
> hole I do not want to enter today. Leave the code where it is now from the
> point of view of constraints."* The three paths that contradict it (#5, #6, #9)
> still **drop** their constraint on purpose, and must not be extended.

## The rule

**An operation may only change what is free.** Length, angle, the position of a
fixed / dimensioned / anchored point, an on-curve binding and a tangency are
invariants; whatever remains free absorbs the delta. If nothing free can absorb
it, the drag does nothing — a constraint is never removed. **Trim is the only
operation allowed to remove one**, and only when the geometry becomes impossible
to solve.

The user's own phrasing of the same rule: *"if have constraints (like dimensions)
follow and if has not constraints stretch. If the circle moves vertical the line
should move and keep the point on circle."*

## The combinations

| # | dragging | under the rule | today | status |
|---|---|---|---|---|
| 1 | free endpoint | move it | moves | conforms |
| 2 | endpoint of an H/V line, far end **free** | keep H/V, point slides along the axis → *stretch* | clamps onto the axis | conforms |
| 3 | endpoint of an H/V line, **length dimensioned** | keep H/V **and** the length → the line *follows* (translates) | the drag **rewrites the dimension's value** | **decide** |
| 4 | endpoint, far end user-**FIXed** | clamp to the axis, far end stays | clamps | conforms |
| 5 | endpoint on a circle (O) **and** the line H/V | keep both → the axis is enforced on the free end, the point stays on the curve | **carries the far end: H kept** | **solved** (uncommitted) |
| 6 | **tangent contact point** | the drag is refused, the relation kept | the drag is refused, the relation kept | **done** (uncommitted) |
| 7 | T-junction point pulled off its host | the anchor wins, point holds on the host | holds | conforms |
| 8 | T-junction point dragged *along* its host | should it slide? | snaps back to the stored `t` | **decide** |
| 9 | whole tangent line (move tool) | translate, then re-project the contact point | **drops the T relation** | not now |
| 10 | any user-FIXed point | refuse the drag | throws "Cannot move a fixed sketch point" | conforms |
| 11 | circle centre (O / T bound points) | ride + keep tangency | ride + re-project | conforms (`176f6900`) |
| 12 | circle radius | bound point stays at its angle | radial re-projection | conforms |
| 13 | drag that cannot be satisfied at all | leave the geometry unchanged | solver may fail and leave it part-solved | open |
| 14 | trim | the only removal path | removes | conforms |

## Measured 2026-11-04 (user's `test2.polysmith`) — a dimension edit walks the circle

Logged, **not fixed**: the user asked to park it ("log it").

Setup in the file: circle centre (0.7708, 0) r = 34.038; line (−113.2672, 0) →
(−33.2672, 0) (length 80); one driving `point_distance` = 80 between the two
line vertices; the line's END carries `point_on_circle`. Note the centre is
*already* 0.7708, not 0 — it had drifted before the save.

Changing the dimension through the core:

| dimension | free end | bound end | centre | radius |
|---|---|---|---|---|
| 80 (saved) | −113.2672 | −33.2672 | 0.7708 | 34.038 |
| → 90 | −120.5704 (−7.30) | −30.5704 (+2.70) | 3.4676 (+2.70) | 34.038 |
| → 70 | −108.3931 (+12.18) | −38.3931 (−7.82) | −4.3550 (−7.82) | 34.038 |

- The **circle translates rigidly with its bound point** — the centre delta
  equals the bound end's delta in every edit, and the radius never moves.
- The delta is **split between the two points** (73/27 then 61/39) because
  nothing pins either end: a point-distance between two free vertices leaves
  "translate the circle and its point together" as a valid null direction, and
  the least-move step uses it. The split varies with the geometry, and repeated
  edits accumulate (centre walked 0 → 0.77 → 3.47 → −4.36).
- Same family as the documented `test_resizing_a_circle_keeps_the_centre_fixed`
  regression (DogLeg splitting a radius correction between the point and the
  centre).

**Fix direction (agreed in shape, not implemented):** the Fusion rule 1 —
freeze the dimension's PRIMARY vertex (the line's first point) for the solve so
only the second point moves and the circle absorbs the change. Open: whether the
circle should **translate** (the 160° observation) or **resize** (the
canvas→circle drag observation) when a dimension edit forces the bound point to
move.

## Fusion reference model — observed by the user 2026-11-04, **NOT implemented**Recorded because the user said *"we need to follow"* it. Nothing here is coded
except where the last column says so.

**Rules the user observed in Fusion**

1. **Drawing order privileges the first vertex.** "Fusion gives 'fix' privilege
   to the vertex from the beginning of the line … and changes the position of
   the last vertex of the line if dimension changes."
2. **A drag on the free end keeps the driving dimension** — the circle absorbs
   the movement instead of the dimension's value changing.
3. **Which circle DOF absorbs it depends on the drawing direction:**
   "If the line with dimension [was] started from the circle to canvas, on
   free-end drag [it] moves the circle; if the line starts from canvas to circle
   [it] enlarges the circle."
4. **A length-dimension change keeps H and keeps the free end fixed** — the bound
   point slides along the circle, which translates ("pushing the circle down").
5. **Fusion also has a "perpendicular to circle" constraint** (you can add it to
   a circle), so a line can be held radial to it and a drag keeps it true to the
   circle. PolySmith has no such constraint kind (tangent and point-on-circle
   only).

**Measured comparison against our core (IPC probes, 2026-11-04)**

| case | Fusion | PolySmith today |
|---|---|---|
| length 60 → 70 on an H line on a circle, contact at 160° | H kept, free end fixed, bound point slides, **circle translates** | H kept, **bound point fixed, free end moves** to (51.206, 6.840), circle untouched — matches rule 1 *for the order we drew* (start on the circle) |
| drag the free end with a driving length dimension (50 → 60) | dimension kept, **circle moves/enlarges** | **the drag rewrites the dimension** to 60 (`line_length=60`), circle untouched |
| drag an H line's bound endpoint off-axis | (not observed) | point lands where released, **H kept**, far end carried — done today |

So we already match rule 1 (for the draw order tested) and the H/axis behaviour;
the gap is **rule 2/3 — a drag must not rewrite a driving dimension, and the
circle must absorb the motion** (the two circle DOFs are the open question:
translate vs resize).

**Open question for the user:** in the app they also saw the length "snap back
to the initial dimension after commit" (and that snap-back dragged the circle).
A core-level drag rewrites the dimension instead, so that snap-back cannot come
from the dimension pass — it may be the known H/V-preview gap (#15) changing the
committed point. Resolving it needs the saved sketch: **ask for the file**, the
way `test.polysmith` cracked the tangency bug.

## Where the non-conforming paths live (do not "fix" these yet)

- **#9** the `transform_sketch_entities` loop drops `tangent_line_circle` on a
  move — `sketch_line_vertex_update_commands.inc` (the drag path no longer drops
  anything: #6 is done)
- **#13** the solver-failure path in `refresh_sketch_derived_state` (a bound
  point clamped off its curve used to trigger it; that case is now fixed for
  H/V, but the failure path itself is unchanged)

## Open decisions

- **#3 drag vs driving dimension.** Today a drag rewrites the dimension's value
  (deliberate, `5dede4e0`: "a drag overrides a driving dimension instead of
  fighting it"). The rule implies the opposite — the dimension is the invariant
  and the geometry moves. Affects every dimensioned sketch, so settle it before
  coding. **The Fusion reference model above is the spec to follow**, and the
  circle DOF to use (translate vs resize) is still open.
- **#8** sliding a T-junction along its host (anchor is parametric, stored `t`).

## Next

**#5 is done** (see the top section) — awaiting in-app verification. Everything
else here stays parked: the user called the full policy flip a rabbit hole for
now ("leave the code where it is now from the point of view of constraints").

Related, deferred to the same later phase: the drag preview strips H/V and
tangency (`endpointDrag.ts` solves with `constraint: null`), so a horizontal
line changes angle while dragging and snaps back on commit. The user wants that
aligned with Fusion together with the T-line work.

---

# IN PROGRESS: a circle drag must not break its tangent lines (2026-11-04)

Same branch. Found while verifying A/B/C in the app: the user's saved
`projects/test.polysmith` showed **two "T" badges on geometry that is not
tangent**. Both T lines cut *inside* the circle — d − r = −0.4807 mm and
−2.2958 mm on an r = 32.0156 circle — while their contact points sat exactly on
the boundary (radial − r = 0.0000). The badges are emitted from `line_relations`,
so the document claimed two tangencies it did not have.

## Root cause (measured over IPC on the user's file, not guessed)

`enforce_tangent_line_circle_relations` projects the contact point through
`propagate_connected_point_move`, and that refuses any `is_fixed` vertex
(`private_connected_point_move.inc`, the `vertex_is_fixed` guard). A
circle-centre drag marks **every riding `point_on_circle` point `is_fixed`**
around `refresh_sketch_derived_state` — explicitly "freeze ... for the solve,
then restore" — so the projection, which runs *after* the solve, silently
no-opped. Every centre drag therefore left the contact points at their old
relative angle and the error accumulated.

Proof the enforcement itself was fine: loading the same file (a refresh with no
freeze) projects both ends to d − r = 0.0000 exactly. Reproduced from scratch:
tangent tool → d − r = −0.0000; one centre drag → −0.0549 / −0.2244; a second →
−0.1752 / −0.7710, badges still up.

**The freeze is a solve-time guard, not the attachment.** The attachment is the
`point_on_circle` constraint, and the tangent point lies ON the circle by
construction — so leaving the contact point out of the freeze cannot detach the
line. *(The user asked exactly this before the change landed: "fixed vertex is
how the lines stay connected to the circle. removing that will detach the
lines." The assertions below are the answer.)*

## Fix

`sketch_line_vertex_update_commands.inc`, circle-centre branch: collect the
contact points of this circle's `tangent_line_circle` relations and exclude them
from `ride_ids`, so they are ridden (translated) but not frozen. They then ride,
the solver places them, and the projection lands on the true tangent point in
the same single refresh — no extra refresh, no new flag, and a genuine user FIX
is still honoured everywhere else (it blocks the projection exactly as before).

## Test

`test_dragging_a_circle_keeps_its_tangent_lines_tangent` in
`committed_attach_test.cpp`, failing first (`d-r=-0.054911`) and green after.
It asserts the whole contract, attachment included: the anchored start stays at
(−100,0), the contact point stays ON the circle, the relation survives, and
d − r = 0 after the drag.

## Verified

Incrementally rebuilt · `committed_attach_test` passes · `pnpm test:core`
**92/92** (90 declared targets + the 2 stale `cad_core_scratch_*` exes) ·
re-probed over IPC: two centre drags → d − r = 0.0000 both lines; the user's own
file, centre dragged → still exactly tangent, apex unmoved.

**Confirmed in-app by the user 2026-11-04**: "looks working very well now. I like
that the tangent constraint is kept and points are moving to solve it."

**Build note:** `pnpm core:build` could not copy the fresh core over
`build/cad_core.exe` while the app was running (the lock makes the post-build
copy fail); closing the app first is required.

**Not done:** if a contact point carries an explicit user FIX, the projection is
blocked (unchanged behaviour) and the T badge would still lie. Pinning that down
needs a way to tell the transient freeze from a user FIX; deliberately left out
of this diff.

---

# IN PROGRESS: tangent drag + line-to-line T junction (2026-11-03)

Branch `fix/tangent-drag-and-t-junction`. **A, B and C are implemented in the
core.** The two tests that were red on purpose are green,
`pnpm test:core` is 90/90 and `tsc --noEmit` is clean. Landed as `491ca00c`
(the reproduction) and `9efb1938` (the fix), pushed to the branch from the other
workstation; **in-app verification still pending.**

## Evidence (measured, not guessed)

`committed_attach_test.cpp` gained things while diagnosing this; the first two
were the reproduction for A/B and are green now:

- `test_dragging_a_circle_bound_endpoint_lands_where_released` — was RED: a line
  endpoint bound by `point_on_circle` only (no tangency), dragged from (10,0) to
  (0,-10) on a r=10 circle, **landed at (0,0)** — the circle's CENTRE — and the
  log printed `sketch solver failed - solver failed to converge (status=2,
  dofs=5)`. So "the point moves after drag" was NOT a tangency problem. **Cause
  found with `PS_TRACE_SKETCH_SOLVE=1`:** the trace's *before solve* line already
  read `line-1 (0,0)->(30,0)`, i.e. the drag input was corrupted before the
  solver ran. The line carries an inferred `horizontal` constraint and
  `propagate_connected_point_move` clamped the released y onto the line's other
  end — the circle's centre. `point_on_circle` has no gradient at the centre, so
  the solve failed and the clamped geometry stayed.
- `test_dragging_a_tangent_endpoint_lands_where_released` — was RED as well:
  `enforce_tangent_line_circle_relations` re-projects the line's END onto the
  tangent point **on every refresh** (its header comment says so), so a dragged
  tangent point was pulled back to the stale tangent point, and the relation — and
  therefore the "T" badge — survived even though the geometry was no longer
  tangent.

## User's design (binding for this task)

> **SUPERSEDED 2026-11-04** — see the "TARGET POLICY — NOT ENFORCED" section at
> the top of this file. The user reversed the first bullet below: *"I decide not
> to remove constraints automatically … only trim should be allowed to remove
> them if the geometry becomes impossible to solve."* The code on this branch
> still implements the old rule (a drag drops H/V; a tangent drag and the move
> tool drop `tangent_line_circle`; the preview strips both), and it was
> deliberately left that way — the user does not want a rework now. Do not
> extend the dropping behaviour in the meantime.

- **Constraints yield to the user's operation.** Trim and drag/move are offending
  operations: the constraint should be **removed** so the operation can happen.
  Moving a vertex to preserve tangency is wrong.
- **The badge must reflect reality**: "T" disappears when the tangency is broken,
  and may reappear during a preview when the geometry becomes tangent again
  (within an epsilon).
- **A line-to-line T junction must hold** (SolidCraft behaviour): the anchored
  point stays on its host line, the non-dragged line's free end stays put, and
  both lines may change length and orientation as the user drags. Fusion lets
  them separate; we do not want that.

## Fixes landed (code — uncommitted, not yet verified in-app)

**A — the plain circle-bound drag** (`sketch_line_vertex_update_commands.inc`).
New drag policy at the top of the file: a vertex the user dragged is
authoritative over an AXIS constraint that would put it back somewhere else.
`release_axis_constraints_for_bound_vertex` drops the H/V constraint of a line
whose dragged endpoint carries `point_on_circle` / `point_on_arc` when the
release point is off that axis (an on-axis drag keeps the badge). The line then
rotates to the release point and its bound end stays on the curve. The comment
records the measured failure and why the preview already strips H/V.
**SUPERSEDED 2026-11-04:** that helper is deleted. The axis is now enforced on
the line's free end (`moved_point_bound_to_curve` in
`private_connected_point_move.inc`), so the badge survives and the point still
lands where released — see the #5 section at the top of this file.

**B — tangency yields to drag/move** (`sketch_line_vertex_update_commands.inc`).
`drop_tangent_relations_for_dragged_tangent_point` removes a
**SUPERSEDED 2026-11-04 (evening):** the user chose Fusion's behaviour instead —
dragging a tangent CONTACT point is now **refused and the relation kept**
(`vertex_is_tangent_contact_point` guard); the drop helper is deleted. See the
"T line" section at the top. What remains of B's other half — the MOVE tool
dropping the relation — is still in place (item #9, parked).
`tangent_line_circle` relation when the dragged vertex is the relation's contact
point (the line's END — `set_sketch_tangent_constraint` guarantees the START is
the external anchor). `transform_sketch_entities` (the move tool) drops the
relation for every moved line for the same reason. The badge is emitted from
`line_relations`, so it disappears with the relation; moving the CIRCLE still
re-projects the end (that is what the re-projection exists for).
**Preview fix too** (`layout/viewport/endpointDrag.ts`): the WASM drag preview
was still feeding `tangent_line_circle` into the solver, so it pulled the
dragged contact point straight back onto the stale tangent point — the first
in-app report ("it still moves"). The preview now strips the relation for the
dragged contact point the same way it strips H/V, and the commit drops it, so
the point slides on the circle (its `point_on_circle` is still honoured) and the
"T" badge is gone after release.

**C — the line-to-line T junction** (`private_connected_point_move.inc`).
`propagate_connected_point_move` used to treat an anchored endpoint like a
shared rectangle corner: it CARRIED the line's other endpoint across the axis,
so stretching the host dragged the stem's free end along (measured: host
(0,0)-(100,0) → (0,0)-(160,0), stem anchored at t=0.3, free end (30,40) →
(48,40)). An anchored point belongs to its HOST: the far end now stays put and
the line pivots on the anchored point; if that takes it off its H/V axis the
axis constraint is dropped instead of clamping the point back off its host.

**New tests** in `committed_attach_test.cpp`:
`test_a_t_junction_rides_the_host_without_moving_the_free_end`,
`test_dragging_the_anchored_point_keeps_the_free_end`,
`test_moving_a_tangent_line_does_not_reproject_its_end`.

## Still open

- **User verifies in-app** (drag a circle-bound endpoint, drag a tangent point,
  drag a host and the stem of a T, move a tangent line) before anything is
  committed. Per AGENTS.md nothing is committed until the user has confirmed it.
- Item B's "bring the T back when a preview finds the line tangent again within
  epsilon" is UI-side polish and is NOT implemented: the relation is dropped, so
  the badge only comes back through the tangent tool.
- Dragging an anchored T point ALONG its host snaps it back to the stored `t`
  (the anchor is parametric). Sliding the junction along the host was not asked
  for and is not implemented.

## Where to look

- `native/cad-core/src/core/sketch/impl/sketch_line_vertex_update_commands.inc`
  — the vertex drag path (drag-policy helpers at the top; generic branch after
  the centre/point branches; tangent-relation drop in `move_sketch_entities`).
- `native/cad-core/src/core/sketch/impl/tangent_relation_enforcement.inc`
  — the per-refresh re-projection (item B; still correct for a CIRCLE move).
- `native/cad-core/src/core/sketch/impl/anchor_relation_enforcement.inc`
  — `enforce_midpoint_anchors` / `enforce_point_line_anchors` (item C).
- `native/cad-core/src/core/sketch/impl/private_connected_point_move.inc`
  — where the anchored far end used to be carried (item C).
- `native/cad-core/tests/committed_attach_test.cpp` — the A/B/C regression tests.

## Verify (done 2026-11-03)

`pnpm core:build` (built with the VS-bundled cmake — the sandbox blocked the pnpm
wrapper's cmake probe, see below) →
`native/cad-core/build/Release/cad_core_committed_attach_test.exe` passes
(28 tests, including the three new ones) → `pnpm test:core` **90/90** →
`pnpm --filter desktop-ui exec tsc --noEmit` clean.

Nothing is committed on this branch yet.

> **Environment note for the next session:** `pnpm core:build` / `pnpm test:core`
> failed at first because the repo folder had no write grant for the sandbox
> token while `C:\SRC` did. `scripts/find-cmake.mjs` also probes cmake with piped
> stdio (EPERM under the sandbox), which looks like "No CMake found". The repair
> script/rollback records live in `C:\SRC\acl-recovery`; only run builds after
> the session's file policy is `danger-full-access`.

---

# DONE: atomic commit + viewport — merged #98 (`dd651f4`) and #100 (`b1490bc`), 2026-11-03

Both halves are in and the user verified it in the app: a drag commit no longer
paints the pre-drag position for a frame, and the letter badges track correctly.

**Suite count, resolved:** the trackers used to say `pnpm test:core` is 92/92
while a fresh checkout reported 90/90. `native/cad-core/CMakeLists.txt` declares
exactly **90** test targets, so 90 is the truth; the 92 came from two stale test
executables left in the other workstation's `build/Release` by an older branch.
Trust the number of `add_executable(... _test ...)` targets, not the runner's
count of whatever binaries happen to be on disk.

## What shipped

**Protocol**
- `CommandMessage.include_viewport` — opt-in top-level envelope field
  (`protocol/ipc.h`, parsed in `ipc.cpp`). The dispatch loop emits ONE
  `viewport_state` with the same id after the handler returns (`app.cpp`), so
  every reply shape is covered, including `sketch_entities_changed`.
- `commands.schema.json` — the envelope is `additionalProperties: false`, so the
  flag had to be declared there.
- `ViewportState.revision` (the document `geometry_revision` it was built from),
  set in `viewport_state_return.inc`, emitted in
  `viewport_to_payload_state_basic_entries.inc`, typed + zod-validated + mapped
  into `ViewportScene`.

**UI — atomic pairing**
- `sendCoreCommand` takes `include_viewport` and registers the id
  (`markAtomicCommand` in `cadCoreStore.ts`).
- `handleCoreMessage` holds a `document_state` / `sketch_entities_changed` /
  `feature_changed` whose id is atomic, and merges it into the SAME `set()` as
  the matching `viewport_state`.
- `sceneSync` treats `viewport.revision >= document.geometry_revision` as
  "atomic, already current": it releases the preview and rebuilds immediately
  instead of latching. The sketch-hash latch remains only as the non-atomic
  fallback.
- The four drag commits send the flag and drop the redundant
  `get_viewport_state`: `update_sketch_vertex`, `update_sketch_circle`,
  `update_sketch_arc_radius`, `move_sketch_entities`.

## Badge fixes found while testing

- **T did not follow a circle-centre drag.** `endpointDragConstraintDeltas`
  handled `point_on_circle` but not `tangent_line_circle`. The T is mounted at
  the LINE's midpoint, and the line's attached end rides the circle by the full
  delta, so the midpoint moves by HALF. Added that case.
- **O jumped onto the vertex on a snap.** `updateSpriteScale` is gated by
  `screenSpaceSpriteUpdateKey`, which hashes sprite POSITIONS. The preview wrote
  `position = base + delta` (no nudge); on a snap a second preview update landed
  after the pass and stripped the 12 px nudge for that frame. Now the preview
  records only `userData.dragDelta` (never the position) and the pass is the sole
  writer (`base + dragDelta + nudge`); `objectListKey` hashes `dragDelta` so the
  pass still re-runs when the delta changes.

## Verification

`pnpm --filter desktop-ui exec tsc --noEmit` clean · `pnpm test:ui` 20/20 ·
`pnpm core:build` OK · `pnpm test:core` 92/92 · **user confirmed in-app**
(no commit flash; T rides; O stays offset through grid and endpoint snaps).

## Follow-ups closed (branch `fix/atomic-commit-followups`)

- The atomic decision is a pure helper now — `viewportDescribesCommit` in
  `layout/viewport/atomicCommitSync.ts` — with five vitest cases, instead of an
  inline comparison buried in the ~40-parameter `syncViewportScene`.
- `app.cpp` pairs a viewport with a reply only when the command actually CHANGED
  the document (revision compared before/after). A domain-error reply mutates
  nothing, so it no longer drags a viewport along — and the revision test needs
  no knowledge of the reply type. The before-document is captured only when the
  flag is set, so the hot path pays nothing.

Verified: `tsc --noEmit` clean · `pnpm test:ui` 25/25 · `pnpm core:build` ·
`pnpm test:core` 90/90.

---

# Active task: SKETCH ARC/LINE — merged to `dev` 2026-11-02

Shipped in PR #94 (squash `5bf3653`). Verified at merge: `pnpm test:core`
92/92, `tsc --noEmit` clean, plus five geometric regressions in
`native/cad-core/tests/sketch_arc_lines_test.cpp`.

## Session 2026-11-02 (evening) — PR #95 + #96 merged, `dev` @ `8217c46`

- **Arc span on the wire (PR #95).** `start_angle` + signed `sweep_angle` on the
  viewport primitive *and* the sketch arc entries; `chooseArcSweep` keeps the
  branch instead of re-deriving one from moving endpoints; the arc-centre drag
  preview freezes the junction instead of un-freezing it.
- **Arc geometry reconciled from its endpoints.** `reconcile_arc_geometry_from_endpoints`
  rebuilds centre + radius when the radius disagrees with the endpoint distances
  (the reported document had radius 80 with endpoints 103.65 / 219.79 — a 307 mm
  chord). Runs after `sync_entity_coords_from_vertices`, so it repairs on load.
- **Radius dimensions stay driving on trimmed arcs.** The trim's internal freeze
  is no longer mistaken for a user lock (a driven dimension silently ignores
  every later edit); `enforce_arc_dimensions` lifts the freeze for the move and
  restores it.
- **A curve host is not a line.** The point/midpoint anchor commands resolve the
  host first and skip a circle/arc instead of throwing `Sketch line not found`.
- **Arc radius resize shipped (old gap #1).** `update_sketch_arc_radius` command,
  handler, schema, TS client and the perimeter gesture — whose *call site* also
  had to admit `entityKind === "arc"`; extending the handler alone was
  unreachable.
- **Line anchors ride the line during a drag (PR #96).** `rideAnchoredPoints`
  adds the vertices anchored to a reshaped line to the preview solve's active
  set (the circle had this; the line never did).

## Next up — the one remaining gap from this branch

**The commit-flash hold is a UI workaround.** `sceneSync.ts` keeps the
preview-mutated scene until the viewport's SKETCH geometry changes (a hash of
`sceneData.sketchPoints`). The proper fix is protocol-level: return the viewport
state in the same response as the document revision bump, so there is never a
stale frame to hold against. Do this next time the IPC contract is touched.

## Bug-fix log from that branch (context for the next session)

- `resolveEndpointDragFrame` must guard `sketch.arcs` before `.find`: a
  circle-only sketch has no `arcs` key, and the unguarded call threw inside the
  preview solve, so lines attached to a circle only moved on commit.
- `sceneData.geometryKey` hashes only SOLID primitives — it is constant for a
  sketch-only document. Any "has the viewport caught up?" check must hash the
  sketch (`sketchGeometryKey` in `sceneSync.ts` is the pattern).
- A tangent line that overshoots its tangent point must be **truncated** at the
  tangent point in `trim_circle_split_crossing_lines.inc`, not split (splitting
  left the two small stubs).
- A trimmed arc's endpoints are frozen by the trim to protect the loop; a
  deliberate centre drag must lift that freeze for the translate and restore it
  (`sketch_line_vertex_update_commands.inc`).
- A plain arc does not participate in the solver; `point_on_arc` is held by the
  deterministic `enforce_point_on_arc_constraints` pass.

---

# Archived task: PCB / GERBER WORKSPACE — branch `gerber`

Design + plan: **[wiki/PCB-Workspace.md](wiki/PCB-Workspace.md)**. Coming from
`dev` @ `44a8101` (GRBL test-fire `$X` fix); `dev` is untouched by this work.

- **P0–P2c done, and USER-VERIFIED in-app (2026-10-16):** the whole chain works
  on the real board — import a KiCad Gerber set (13 files, 1–2 s) → the layer
  table reads every role from the files themselves → **Laser cut** on a layer
  (the button ensures a laser setup and mints the reference core-side) → CAM
  operation → post → GRBL workspace.  The user confirmed the resulting toolpath
  "looks much closer to the original KiCad with all the details" after the lead
  fix below.
- **What shipped since the plan:** region assembly with vendored **Clipper2**
  (drawn primitives → cuttable regions; copper 1,964 → 573, real `F_Cu`
  2,017 → 254, `B_Cu` → 122, 0 skipped), a silent-geometry bug fix in the laser
  duplicate-contour pass (`PlannedLoop::from_layer`), Or-opt ordering refinement,
  per-operation `layer_mode` (**regions** vs **stroke centre-lines**, so a
  hairline profile is cut once down the line instead of twice around the
  ribbon), and **open chains cut as open paths** (silkscreen text/logos).
- **Leads are 0 on layer cuts (fix, user-verified):** a contour shorter than
  twice the lead allowance is skipped, so the CAM default of 2 + 2 mm was
  silently dropping vias and mask openings.
- **The PCB workspace was retired (user's call, after the flow was verified):**
  import lives in CAD's File menu, the layer is a geometry source in the CAM
  operation panel, and the layer table became a right-click → Properties card on
  the feature (role + provenance, polarity, contents, size, mirror, warnings),
  with a new **Imports** hierarchy category.  Behaviour preserved: the "2D Cut"
  action still ensures a laser setup.
- **Next:** (a) the layer source in the contour/engrave panels (a layer is as
  much a milling source as a laser one); (b) the sketch half of open chains
  (chain attestation + armed pick); (c) `pcb_isolation` (2.5D milling, V-bit
  width from tip ⌀ + included angle + depth) and `pcb_drill`; (d) queued:
  extract the duplicated loop planning shared by the face path and the PCB path.
- **P6, partly done (2026-10-19):** the DXF importer no longer aborts on a dense
  sketch export.  A Fusion export whose 191 splines tessellate into 0.0048 mm
  steps used to collapse on the sketch's 0.01 mm coincidence tolerance and throw
  "Sketch lines must have non-zero length".  Fixed by emitting tessellations at
  the model's resolution (`kSampleSpacing` 0.011 mm), making imported geometry
  exact (`share_endpoints=false`), and dropping a collapsed segment instead of
  throwing — with the shortfall reported in the feature summary.  Still open:
  layer names are ignored (`addLayer` is an empty stub), TEXT/MTEXT and
  SOLID/HATCH are skipped, and blocks are dropped.
- **Interaction performance (investigation done, 2026-10-20):** a click on a big
  sketch is slow because **selection ships the whole document state — 1,219 KB**,
  of which **704 KB is `profiles` and 277 KB is `vertices`, both derived**; profile
  detection itself is 0.1 ms.  225 command handlers broadcast the full state, 11
  of them selection commands.  Plan in `wiki/Interaction-Performance.md`:
  **A** trim the wire format (derived caches only for the active sketch, counts
  elsewhere → ~250 KB), **B** a `selection_changed` event the UI patches
  (< 1 KB per click), **C** a region list in the extrude panel with hover
  highlight + isolate (48 regions from crossing curves cannot be picked by
  ray-casting).  Selection being core-owned state contradicts the project's own
  "document state, not interaction state" rule — B is the transport fix, moving
  ownership to the UI is the documented long-term direction.
- Fixture: real KiCad 10.0.4 4-layer board in `projects/EDM` (local, not
  committed; a trimmed subset is committed as `tests/data/pcb/`).  The
  polygonizer suite measures the full board when that directory is present.

---

# Active task: ISO DRAWING WORKBENCH — full implementation (2026-09-19)

## CURRENT SESSION (2026-09-20): feature/ISO-drawing-fix — dimension drag (VERIFIED) + PDF export fix + CREATE DRAWING dialog + templates

**Part 1 — whole-dimension drag + decimal dot: USER-VERIFIED in-app**
("dimension works now"). `text_offset` = placement point (perpendicular
drag moves the dim line + stretches extensions, parallel slides the
text, radius/diameter re-aim, angular arc clamps at 12); drag commits
ONE `drawing_dimension_update` per drop; `SheetText.annotation_id`
plumbing for hit-testing; decimal separator "." default + stored-","
migration. 63/63 suites incl. `whole_dimension_drag`, goldens unchanged.

**Part 1b — PDF export parse error: FIXED (user-reported, not yet
re-verified)**: `documentExportedEventSchema` format enum now includes
"svg"/"pdf" (drawing-sheet exports) + TS `DocumentExportResult` widened
— the awaited export completes instead of timing out.

**Part 2 — CREATE DRAWING dialog (Fusion-style) + templates (NOT
committed — awaiting user in-app verification):**
- Dialog: Drawing Type Automatic/Manual; Contents All/Selected/Pick…;
  collapsible Destination (Standard ISO, Units mm, Sheet Size +
  derived Width/Height, Orientation, Sheet Count 1–99, Projection
  angle, Base Document row, template browse + Save Template…); info
  tooltip + OK/Cancel; Enter/Escape with the `.cad-dropdown` guard.
- Automatic = create (N sheets) + auto front base view: create →
  awaitDocumentChange → awaitViewportChange (new store waiter) →
  `bestFitIsoScale` → ONE `drawing_view_update` (scale + centered
  position together). Manual = empty; Pick… = armBaseView.
- Templates: setup-only JSON {name, sheets[]} (title blocks in, ids
  out); new core commands `drawing_template_save`/`drawing_template_load`
  + result events + `POLYSMITH_TEMPLATES_DIR` (Tauri env,
  `<app_data>/templates`); hooks throw on error replies (errors
  RESOLVE awaited promises); loaded templates flow through the normal
  `drawing_create`.
- Gates: **64/64 core suites** (new cad_core_drawing_template_test),
  tsc clean, cargo check clean.

**Part 3 — ANNOTATE tab (Text + Leader Text) + shared annotation
infrastructure (USER-VERIFIED IN-APP "it is working" after fix round 1,
NOT committed):**
- The user reported GEOMETRY/SYMBOLS/ANNOTATE tabs dead; scoping
  answered: all three this round, same branch. Phase 1 = ANNOTATE
  (leader_text as the pilot kind of the generic command family).
- Core: `SheetNote` + `Drawing.notes`; 9 new `Annotation` kinds +
  `attach_param`; witness ladder extracted from `resolve_annotation`
  into a shared helper; refresh/flatten branch on
  `is_annotation_kind()`; new `drawing_annotation_geometry.h/.cpp`
  (P1: leader_text emitter — arrow + leader + offset-anchored text);
  `drawing_note_create/update/delete` +
  `drawing_annotation_create/update/delete/preview` (7 commands,
  pick→preview→Enter, `placement` → `text_offset` via a zero-offset
  probe); DXF layers purpose "annotation" on ANNOTATION.
- UI: ANNOTATE tab real tools (Text/Leader Text); NotePanel +
  AnnotationPanel floating panels; drag generalized to
  owner dimension|annotation|note (+sheetIndex for note drops);
  annotation preview prop threaded App → ViewportPanel → sceneSync →
  `drawing-overlay-annotation` overlay sub-group.
- Gates so far: `cad_core_drawing_note_test` 10/10 +
  `cad_core_drawing_annotation_test` 9/9 + all prior drawing suites
  green (goldens unchanged); tsc clean. Wiki IPC-Protocol +
  AI-CAD-Command-Language + Implementation-Log updated.
- **Fix round 1 (user in-app report: panel "only confirm/cancel",
  invisible instructions, drag duplicated the note):** (1) the shell's
  theme bootstrap only seeded stored themes when absent — the user's
  stored themes predate `--cad-muted`/`--cad-danger`/`--cad-drawing-*`,
  so every floating-panel hint rendered with unresolved vars.
  `app_config.rs` now BACKFILLS missing color keys from the bundled
  theme (user edits preserved) — next app start updates the stored
  themes. (2) AnnotationPanel gained the Text input (content →
  `text_override`; typing re-requests the preview live; carried by
  create). (3) Text-tool flow: a press on committed text wins over the
  armed placement (no more duplicate notes), placing a note DISARMS the
  tool + opens the edit panel (Fusion flow), unchanged confirms skip
  the no-op update. Gates: tsc + cargo check clean.

**Part 4 — GEOMETRY + SYMBOLS tabs (Phases 2+3, IMPLEMENTED — NOT
committed):**
- Core: 8 emitters in drawing_annotation_geometry.cpp (center cross,
  pre-dashed chain line ±3 mm overshoot, 5 mm edge extension from the
  SNAPPED end, ISO 1302 check, ISO 2553 reference line, ISO 1101
  14×7 frame, filled datum triangle + letter box, balloon circle);
  centerline rejects concentric circles; resolve_pick gained
  prefer_witness_source (real edge wins over a coincident silhouette;
  dimensions keep the strict rule).
- UI: GEOMETRY + SYMBOLS ribbon tabs live (8 tools), shared
  `armAnnotationTool` (balloon auto-increments the next number),
  centerline pick-two hint.
- Gates: annotation suite 9 → 18 tests + 8 new goldens; full
  `pnpm test:core` **66/66**; tsc clean. Wiki + Implementation-Log
  updated.

**Part 5 — DETAIL VIEWS (ISO 128-3 §4.12, per the approved plan
`optimized-stargazing-pie.md`): CORE DONE + UI IMPLEMENTED — NOT
committed (awaiting user in-app verification):**
- Core: `DetailDefinition` + kind `"detail"`; refresh second pass
  clips the parent's cached projection (`drawing_detail_clip.{h,cpp}`:
  analytic line∩circle, sampled+bisected arc spans with seam unwrap,
  keep-inside ellipse heuristic, witnesses verbatim); flatten emits
  detail boundary circle + `"<letter> (<scale>)"` (purposes
  `detail_boundary`/`detail_label`) + parent marker circle + bare
  letter; bounds = circle extent; DXF ANNOTATION layer; validation
  (parent = plain projection, radius > 0) + cascade delete + no
  dims/annotations on details; serialization both ways.
- Tests: new `cad_core_drawing_detail_test` 9/9 + golden
  `drawing_detail_box.txt`; clip caught 3 real bugs (seam span
  unwrap, cosine sign early-outs, unbisected transitions). Full
  gate **67/67 core suites** (2026-09-21).
- UI: `detail_view` tool (hook gesture state, stays armed after a
  commit); VIEWS ribbon + strip hint; ViewportPanel circle drag on
  projection-view CONTENT bounds (frames/texts keep their drags);
  `drawing-overlay-detail` ghost sub-group (dashed circle + center
  cross + letter); App commit = letter from detail count, ISO scale ≥
  parent×2, slot right of parent via `clampSheetPosition`. tsc clean.
- Wiki IPC-Protocol + AI-CAD-Command-Language + Implementation-Log
  updated.

**Next session checklist:**
- User verifies Part 1b (PDF export reports success) and Part 2 (dialog
  layout per the Fusion screenshot: A3 landscape → 420×297; Automatic
  → centered best-fit front view, nothing armed; Selected gate; Pick…
  arms; Manual empty; Sheet Count N; Save/Browse template round-trip;
  broken template file → error, dialog usable; Enter/Escape +
  dropdown guard; existing "drawing already exists" guard).
- User verifies Part 4 (Phases 2+3): GEOMETRY → Center Mark on a bore
  (cross on the center, no text), Centerline between two holes (chain
  line, two picks), Edge Extension from the nearest end; SYMBOLS →
  each of the five renders per ISO, the panel Text edits the content
  live, drag repositions (leader/circle follows); DXF export shows the
  ANNOTATION layer; delete the source body → dependency_broken, no
  crash.
- User verifies Part 5 (detail views): VIEWS → Detail View → press-drag
  a circle on the box front view → dashed circle + center cross + letter
  ghost → release → enlarged view lands right of the parent with
  boundary circle + "A (2:1)"; parent shows marker circle + "A"; drag
  the detail frame; delete the parent view → detail disappears; delete
  the source body → both degrade (stale), undo restores; save/reload
  keeps details; DXF export shows the ANNOTATION layer circles.
- Then commit the parts (approval needed, no Co-Authored-By) —
  messages name cad_core_drawing_dimension_test + drawing_template_test
  + drawing_note_test + drawing_annotation_test + drawing_detail_test +
  save_load + full test:core + tsc + cargo check.

## SESSION (2026-09-19): R1 MERGED to dev as PR #90 (`aa9c4ba`) — AWAITING USER IN-APP VERIFICATION

> **R1 of the Fusion-style drawing workspace rework** (per the user-
> approved plan `C:\Users\ThinkPad\.claude\plans\serialized-stirring-frog.md`
> and `wiki/Drawing-Workspace-UI-Study.md`) — UI-only, NO core changes
> (custom_frame/axonometric were already core-ready end-to-end).

**What landed:**
- **Six-tab ribbon** (`layout/header/DrawingRibbon.tsx`, replaces the
  deleted DrawingToolbar; tabs render in AppHeader's existing nav with
  `drawingWorkspaces` = views|geometry|dimension|symbols|annotate|modify).
  GEOMETRY/SYMBOLS/ANNOTATE show their planned tools DISABLED with a
  "next phase" hint (user decision); VIEWS = New Drawing (setup dialog
  KEPT) / Base View / Projected View / Section / Delete View; DIMENSION
  opens the existing panel; MODIFY = Move / Delete / Sheet… / Delete
  Drawing…; exports (SVG/DXF/DXF annotated/PDF) on the row's right.
- **`drawingTool` state machine** — `app/drawing/useDrawingTool.ts`
  (hook, UI-side interaction state): idle | base_view | projected_view |
  section | move | delete_view. Types in `types/drawingTool.ts`, pure
  math in `lib/drawingViewMath.ts` (standard-view table mirror, iso
  frames current-orientation-relative, 8-sector classification,
  projected-child derivation with first/third-angle sign flip,
  `horizontalXFor` x_direction rule, slot math, clamp). IPC stays in
  App (callbacks); App dispatches through `drawingToolApiRef`.
- **Base View tool**: strip (6 standard + NE/NW/SE/SW + "Current 3D
  view" | scale | hidden | body) inline in the ribbon; ghost follows
  the cursor; click places (6 px guard) → auto-arms projected mode on
  the new view (Fusion base→projected flow). New Drawing now AUTO-ARMS
  the tool (user decision — no auto-created front view).
- **Projected mode**: 8 cursor sectors from the parent center (dead
  zone = parent bounds +10 mm); ortho = adjacent standard view per the
  sheet's angle, diagonal = iso custom frame; child inherits
  scale/hidden/bodies; slot = parent bounds + 20 mm gap, center-aligned
  on the fixed axis; EXACT slotting via one-time origin→min offset
  learning (cache per parent+sector+scale+hidden+angle, corrected flag
  prevents loops; the same learning clamps the base ghost). Standalone
  Projected View tool = frame click picks the parent (auto-parents the
  first view when none picked).
- **"Current 3D view"** = LAST CAD-viewport camera snapshot
  (`cameraFrameCaptureRef` — ViewportPanel records controls change
  while the model shows, never the sheet camera; normal =
  target−position, x = camera-right projected onto the view plane;
  origin = chosen bodies' center). Button disabled + hint until the
  user has oriented the 3D viewport at least once.
- **BUG FIXED (found by plan review):** view-frame drag drop never
  fired — the drag press returned before `setPointerDown`, so
  finishClickPointerUp bailed (null pointerDown) AND its 4 px pan guard
  would swallow a real drag. The drop now fires in an early pointer-up
  branch in ViewportPanel before `handleViewportPointerUp`; the dead
  viewDragActive/drawingViewDrop params are removed from
  viewportPointerUp.ts.
- **InsertViewPanel deleted**; its section mode is the new
  `SectionViewPanel` (cutting plane/hatch/label + cursor-follow +
  click-to-place; the committed-view SectionPanel stays). Dimension/
  Sheet/TitleBlock panels unchanged. Escape cancels the armed tool
  (cancelActiveTool prepend + `drawingToolArmed` in the hotkey
  actions); workspace-leave and drawing-delete reset the tool; an
  undone parent cancels projected mode (fresh-store check).
- **Delete View** (included, not dropped): VIEWS/MODIFY button arms
  delete_view; a frame click selects (highlight = 2×-width
  `--cad-drawing-preview` frame ribbon via `drawingSelectedViewId`
  through sceneSync); Delete/Backspace deletes (`drawing_view_delete`);
  Esc cancels.
- i18n: new `drawing.ribbon.*`/`drawing.strip.*`/`drawing.sectionCreatePanel.*`
  keys; dead insertPanel/category/toolbar keys pruned. No core/schema/
  IPC-doc changes (payloads unchanged).

**Gates:** `tsc --noEmit` clean (every step) + **63/63 core suites**
(`pnpm test:core`, regression safety) + en.json validated. NOT
committed — user verifies in-app first (no untested commits).

**In-app verification script (user, `pnpm dev`):** see the R1 section
of the session message; essentials: ribbon tabs + disabled
placeholders → New Drawing arms Base View (front ghost) → strip
orientation/scale/hidden/body update the ghost live → click places →
auto-projected ortho + diagonal iso ghosts snap to slots → click
places, Esc ends → iso + "Current 3D view" (orient in CAD first) →
view drag now moves on drop → Section panel flow → Dimension/Sheet/
TitleBlock/exports unchanged → workspace switch mid-tool resets.

## ROUND 2b — user re-report (2026-09-19): still very slow + the projected view is STILL pinned at the parent's level ("the base view can be anywhere in the page but the projected view still stays clamped on top")

> **USER-VERIFIED IN-APP 2026-09-19: "well it is working now".**
> Smooth ghost (local frame + content translation), projected views
> follow the cursor downward, all R1 flows re-verified.  The whole
> R1 + rounds 1/2/2b work is still uncommitted on feature/iso-drawing.

Root causes found in re-analysis:
1. **The projected ghost was slot-PINNED by design**: `pending` used
   `projectedSlotMin` (parent-adjacent slot) — the ghost never
   followed the cursor at all, so it could never be lowered.  And
   every visible ghost update waited on a core round-trip (80 ms
   debounce → HLR/cache → flatten → JSON → overlay rebuild), so the
   ghost could only crawl at reply frequency — the "very very slow".
2. Fixes (all UI, core cache kept as the per-orientation fast path):
   - **Local ghost frame (`GhostFrame` in types/drawingTool.ts)**:
     the hook derives the placement frame (min/max/label/scale) from
     the cursor + the learned content size — NO round-trip.  The
     scene renders it in a dedicated `drawing-overlay-viewframe`
     group positioned every sync (dashed rect at local coords +
     label).
   - **Content translation**: the preview CURVES are exact for any
     position (the flatten is a pure offset) — the overlay translates
     the last reply's curves onto the ghost frame's min via a group
     position, so the whole ghost (frame + content) rides the mouse
     at cursor speed.  The content signature is position-independent
     (label | warning | curve count | size) — position changes never
     rebuild ribbons.
   - **Projected follow-cursor placement**: the child center rides
     the sector's alignment line through the parent center
     (Fusion-like), distance = max(slot floor = supports + 20 mm gap,
     cursor projection) — the ghost travels down/up/sideways with the
     mouse; the clamp's direction-preserving fallback handles
     near-page-size children.  `projectedSlotMin` deleted.
   - **One preview per orientation/sector**: the hook exposes
     `previewNeeded` (placement-cache miss); the App sends
     `drawing_view_preview` ONLY then.  The offset learning matches
     by SENT KEY (lastSentKeyRef) instead of position, and learns
     from the reply's own min−origin (position-independent).
     `cancel()` clears the placement cache so re-arming always
     refreshes content.
   - **Dead-zone keep**: with a ghost-anchored tool, a null pending
     (dead zone / off-sheet) hides the overlay but KEEPS the payload;
     real cancels clear it.
   - **rAF coalescing** for the insert-move dispatch in
     ViewportPanel (one App update per frame with the latest point,
     not per pointermove event).
   - Section-panel flow unchanged (ghostAnchored=false → content +
     reply-drawn frame at the replied position).

Gates: `tsc --noEmit` green; core untouched this round (the 63/63 +
Test 10 from round 2 still stand).

Re-test script (user, `pnpm dev`): New Drawing (A3) → base ghost
tracks the mouse smoothly with frame + content following instantly →
place → move BELOW the parent: the projected ghost follows the cursor
downward (alignment-locked under the parent) → place → drag a view →
Section panel unchanged.

## ROUND 2 — user report: "very very slow and jercky moving" + projected view "cannot be lowered on the page" (FIXED, awaiting re-verification)

Root causes:
1. **Preview request backlog**: every cursor move debounced into a
   `drawing_view_preview` round-trip (full HLR), and every reply
   REBUILT THE WHOLE SHEET SCENE — replies arrived seconds late and
   the ghost crawled the queue (jerky).  Fixes:
   - **Core preview cache** (`drawing_runtime.h/.cpp` +
     `drawing_sheet.cpp::preview_view_geometry`): the projection is a
     pure function of everything EXCEPT sheet_position (flatten
     offset) and scale (applied by the flatten) — it is now keyed by
     a serialized projection key (frame, hidden, section, bodies,
     sibling cutting planes) + revision-stamped in
     `PerDocument::preview_projection`; a cursor move re-flattens the
     cached projection instead of re-running HLR.  `invalidate()`
     clears it.  NEW regression test: **Test 10
     `test_preview_projection_cache`** in the projection suite —
     same def at a new position translates the bounds; a box resize
     bumps the revision and the bounds follow the new size (fails if
     the cache leaks a stale projection).
   - **Preview coalescing (App.tsx `drawingViewPreviewAction`)**: at
     most ONE round-trip in flight (`drawingPreviewInFlightRef`); a
     newer definition replaces `drawingPreviewTrailingRef` and
     re-sends once the reply lands; stale replies are dropped (no
     ghost flash); the null path kills in-flight + trailing.
   - **Scene overlay split** (`drawingSceneObjects.ts` +
     `sceneSync.ts`): dedicated `drawing-overlay-preview` /
     `drawing-overlay-drag` groups under the first sheet, registered
     via new refs (`drawingPreviewGroupRef`/`drawingDragGroupRef`) and
     repainted IN PLACE by the new exported `syncDrawingOverlays`
     (signature compare on `group.userData.signature`).  The
     `preview:`/`viewpreview:`/`viewdrag:` entries are REMOVED from
     `viewportSceneBuildKey` — a preview reply no longer rebuilds the
     sheet scene at all.
2. **Direction loss in the clamp**: with an A3 sheet + near-page-size
   part the child cannot fit inside the margins, and the round-1
   edge-to-edge fallback pinned it to the paper's top strip — the
   projected view could never be lowered below the parent.  Fix:
   `clampAxis`'s fallback is now DIRECTION PRESERVING —
   `clamp(value, margin − viewSize, sheetSize − margin)` keeps at
   least 10 mm on-sheet on the side the cursor pushes toward and lets
   the opposite side bleed.  The hook's `childFits` raw-slot escape
   was REMOVED (always clamp — the fixed clamp already follows the
   cursor).

Gates: `pnpm core:rebuild` — compile+link OK (exe fresh 2026-09-19
21:50); the applocal.ps1 vcpkg-DLL post-build step fails on this
machine (known env issue, wrapper `/tmp/vsbuild.sh` exists) — the
MSB3073 tail does NOT mean a compile error.  `pnpm test:core` must
stay 63/63 with the new Test 10; `tsc --noEmit` green.

Re-test script (user, `pnpm dev`): New Drawing (A3) → move the base
ghost fast — it tracks the cursor smoothly, no crawl → place → move
the cursor BELOW the parent — the projected ghost follows all the way
down (top bleed is fine) → place → redo at the same level → drag a
view, undo → Section panel still previews.

## ROUND 1 — user report: A3 + near-page-size part — "view has a mind of its own, does not like to be dragged" (FIXED, awaiting re-verification)

Root causes:
1. **Corner teleport**: `clampSheetPosition`'s margin range is EMPTY
   for near-page-size content; the old `Math.max(margin, …)` fallback
   collapsed it to the single point (10,10) — the ghost/commit pinned
   to the corner regardless of the cursor, and projected slots from
   all 8 sectors stacked onto the same spot.  Fix: the clamp now
   degrades edge-to-edge when the content can't fit within the
   margins (`clampAxis` in `lib/drawingViewMath.ts`); the BASE ghost
   follows the cursor UNCLAMPED (only the commit clamps); projected
   slots keep their RAW directional slot when the child can't fit
   (partially off-sheet, Fusion-like) instead of collapsing.
2. **Drag vs tool-armed conflict**: frames were draggable only in
   idle/move — after a base placement the auto-armed projected tool
   turned frame presses into parent picks, and in base_view a frame
   press even committed a view on top (the insert-commit path).
   Fix: a unified press gesture in ViewportPanel — `framePressRef`
   click-vs-drag: press + ≥4 px movement = drag (available in EVERY
   drawing mode), stationary release = the mode's frame pick
   (projected parent / delete selection).  App: `drawingViewDragArmed
   = workspaceView === "drawing"` (no tool restriction).

Gates re-run: tsc clean. User re-verifies: drag a view in every mode
(idle, projected armed, base armed); place/commit a near-page-size
view — it lands at the cursor, not the corner; projected ghosts for a
page-sized child go off-sheet in the sector direction instead of
piling on the parent.  (If the part truly fills the sheet, scale it
down with the strip's Scale dropdown — the ghost is honest about
where it is.)


>
> **User's new mandate (verbatim):** "I think the scaffolding is good.
> However the UI is very rudimentary... I want 2026 feel of the UI.
> I want Fusion feeling with tools that I can call from the toolbar
> instead of the stupid floating windows... keep the first one 'new
> drawing' like a setup window and then should be same like a sketch
> where I can add projections, dimensions etc... drag the body in the
> 3 iso projection and in the 4th iso view... in the menu pick up
> sections, annotations, symbols (welding, roughness, tolerance).
> Make a study and let's do it."
>
> **The study is written:** `wiki/Drawing-Workspace-UI-Study.md` —
> Fusion 360 drawing workspace distilled (ribbon tabs, base view +
> orientation cube, projected-view drag incl. diagonal = isometric,
> section/detail drag placement, dimension drag-and-place, symbols,
> move/edit), PolySmith gap analysis (custom_frame/axonometric
> CORE-READY, annotation extensions designed for symbols), and a
> phased plan R1–R5.
>
> **Start R1** (ribbon + tool state machine + Base/Projected view
> tools): `drawingTool` state like `activeSketchTool`; DrawingToolbar
> stub → tabbed ribbon (VIEWS | GEOMETRY | DIMENSION | SYMBOLS |
> ANNOTATE | MODIFY); toolbar strip replaces Insert View / Dimension /
> Sheet floating panels (New Drawing dialog stays); Base View
> orientation control incl. "Current 3D view" → capture CAD viewport
> camera into `DrawingViewFrame.custom_frame`; auto-projected mode
> after placement with ortho + diagonal-iso ghosts. Reuse the existing
> ghost/cursor/click plumbing. Gates per plan; user verifies in-app.
>
> **Branch:** `feature/iso-drawing`, HEAD 567fcb5. Untracked user data
> (NEVER stage): `projects/laser board/`,
> `projects/part-stefan-new.polysmith`, `projects/untitled-part.polysmith`,
> `tmp-camschema.cjs`.
>
> **Commit policy recap (binding):** no Co-Authored-By trailer; ask
> before every commit/branch/rebase; never commit untested code; the
> user verifies in-app first.

## 2026-09-19: P0–P9 history (committed)

> **Branch:** `feature/iso-drawing` (== `dev` at 0edb147, clean except
> this tracker + untracked user data: `projects/laser board/`,
> `projects/part-stefan-new.polysmith`, `tmp-camschema.cjs`).
>
> **User request (verbatim):** "I want to develop the ISO drawing
> workbench for my cad program. This is very important issue for me as
> I want to have a propper implementation according to the industry
> standard... Drawing from solid is for me very important and many
> other programs lack or do not have a strong implementation of this
> feature. I do not want to end up like freecad where was to late for
> a propper implementation. So far I am the only decision maker for
> the project so let's take advantage to make a full implementation.
> There are no drawings or projects to keep us to be back compliant
> with other drawings or whatwhever. I want you to use as many agents
> as you need and study the industry standard and the general
> implementation in my program in general."
>
> **User decisions (AskUserQuestion, 2026-09-19):**
> - Projection: first-angle default, per-sheet override (ISO 5456
>   symbol always shown)
> - V1 scope: EVERYTHING — views, hidden lines, sections + hatching,
>   ISO 129-1 dimensions, ISO 5457 sheets, ISO 7200 title block,
>   DXF + PDF + SVG export (AP242/PMI deferred, model must not preclude)
> - Storage: drawings embedded in the .polysmith document
>   (document_state.drawing, parallel to .cam)
>
> **Research (2026-09-19, 4 agents) — COMPLETE:**
> 1. ISO standards: concrete normative values for ISO 128/129-1/3098/
>    5455/5456-2/5457/7200/13715 + 30-item conformance checklist +
>    annotation data model must anchor to persistent topology IDs.
> 2. Codebase map: placeholder = 4 UI touch points, no core state, no
>    App.tsx drawing branch; CAM workbench = the vertical slice to
>    copy (camCommands.ts → useCadCore → cam_commands.inc →
>    session_cam_commands.inc → cam_types.h → serialization →
>    viewport emit → sceneSync); TKHLR ALREADY LINKED; libdxfrw
>    ALREADY vendored (writer has TEXT/DIMENSION/HATCH/BLOCK paths).
> 3. OCCT audit (OCCT 8.0.1): HLRBRep_Algo headless exact; TKDXF does
>    not exist in 8.0 (commercial) — libdxfrw covers DXF; text via
>    existing text_engine (Font_BRepFont vector glyphs); dimensions
>    built on gp/Geom2d (no OCCT generator); zero OCCT build changes.
> 4. Prior art: TechDraw's failure was discarding provenance at the
>    HLR boundary (→ DrawProjectSplit heuristics + broken dims);
>    Onshape detached/dangling states; SolidWorks detached drawings;
>    PDF via libharu (vendored) behind ISheetPdfBackend; DXF AC1027
>    two modes; shared flattened sheet primitive stream.
>
> **Plan:** approved via plan mode (file:
> `C:\Users\ThinkPad\.claude\plans\vivid-sleeping-rainbow.md`).
> Phases P0–P10, checkpoint commits C0–C10, gates per phase:
> `pnpm core:build` + `pnpm test:core` + `tsc --noEmit`.

## P0 — HLR provenance spike (C0) — DONE, gates green

**Result: the design bet is PROVEN, with one architecture improvement
discovered by the spike.** `tests/hlr_provenance_test.cpp`
(`cad_core_hlr_provenance_test`, registered in CMakeLists) — 7 tests:

1. Box front projection: 4 visible sharp (front face) + 8 hidden
   (back + depth) records, each with its exact source edge.
2. Cylinder off-axis: 9 edge records (rim arcs → ellipses with source
   edges) + 2 silhouette curves (no source edge → the record schema's
   FaceAttestation bucket).
3. Partial occlusion: one visible record for the slab edge, status
   interval maps exactly to x∈[40,100] (both via Status intervals and
   emitted geometry).
4. Parameter mapping round-trip + view projection consistency.
5. Coincident bodies: 8 visible records → 4 unique signatures, merged
   groups carry distinct source edges.
6. Hidden lines: occluded box hidden, front box visible.
7. Determinism: canonical sorted record stream byte-identical.

**Key spike findings (binding for P2):**
- **Architecture: iterate the EDataArray DIRECTLY** — each entry is
  (source edge via EdgeMap, HLRAlgo_EdgeStatus visible intervals,
  HLRBRep_Curve projected geometry). Build records with
  `HLRBRep::MakeEdge(gc, s, e)` per visible part; hidden complement =
  status bounds minus visible parts. Provenance is BORN with the
  record — NO output↔entry matching heuristics (matching HLRToShape
  compounds back was attempted and abandoned: output edges are
  re-parametrized in 2D space via Parameter2d, and analytic vs
  pointwise projections disagree ~0.002–0.016 mm).
- Silhouettes come from `OutLineVCompound` (face-wire path, not edge
  entries) — no source edge, FaceAttestation/bodily provenance.
- Curve classes per entry flags: sharp | smooth (Rg1Line) | seam
  (RgNLine) | outline — ISO filtering in P2/P5.
- Depth edges (parallel to view) land hidden — filter in P2.
- Multi-body coincident edges duplicate — signature de-dupe with
  concatenated sources (test 5 pins it).
- `BRepLib::SameParameter(compound, Precision::PConfusion(), false)`
  on extracted compounds (canonical HLR post-processing).

**Gates:** full `pnpm core:build` clean + **55/55 suites pass**
(`pnpm test:core`; 55th = cad_core_hlr_provenance_test,
auto-discovered). No TS changes.

**Committed as C0** (`0999243`): test file + CMakeLists only.

## P1 — data model + document plumbing (C1) — DONE, gates green

**C++ (all new unless noted):**
- `core/drawing/drawing_types.h` — full data model:
  `DrawingDocumentData{drawings, active_drawing_id, selected_view_id,
  selected_annotation_id, decimal_separator(",")}`,
  `Drawing{drawing_id, name, sheets, views, annotations}` (flat lists,
  sheets own view ordering — CAM setup/op precedent),
  `DrawingSheet{paper_size, orientation, projection_angle,
  view_ids, TitleBlock}` (8 ISO 7200 fields + revision_rows),
  `DrawingView{kind projection|section|axonometric, standard_view,
  custom_frame, source_body_ids, scale, sheet_position, show_hidden,
  section, broken_ref, warning}`,
  `SectionDefinition`, `SourceEdgeWitness` (TNP witness + param_range),
  `Annotation` (ISO 129-1 kinds + extensions[] door for ISO 1101/5459/
  1302/AP242), `ProjectionResult/ProjectedEdgeRecord/HatchRegion`
  (runtime-only, variant source: witness | FaceAttestation).
- `core/drawing/drawing_runtime.h/.cpp` — cam_runtime clone
  (cached/at, store/at, drop_stale, invalidate, per-document registry).
- `document_state.h` += `drawing` member; `document_manager.h` +=
  `document_manager_drawing_commands.inc`; `document.cpp` +=
  `session_drawing_commands.inc` + drawing_runtime include;
  `app.cpp` += `app/impl/drawing_commands.inc`.
- Id counters `next_drawing_{id,sheet_id,view_id,annotation_id,
  edge_ref_id}_` in `document_manager_private_state.inc`, restored on
  load via `trailing_integer` (session_cam_commands.inc).
- Runtime invalidation wired at every branch-switch site: undo/redo/
  undo_many (undo_redo_commands.inc), undo-group cancel/abort
  (undo_group_commands.inc), create_document (document_create_commands.inc).
- Mutators `session_drawing_commands.inc`: drawing_create (mints ids,
  sets active), drawing_delete, drawing_set_active,
  drawing_sheet_create (view-id validation BEFORE the undo push),
  drawing_sheet_delete (cascades views + annotations, clears dead
  selection ids). Canonical shape everywhere.
- Serialization: `protocol/impl/drawing_payloads.inc` +
  `drawing_from_payload.inc` (per-type lenient defaults), document-level
  `"drawing"` key in document_session_to_payload.inc +
  document_from_payload.inc, declarations in serialization.h.
- Commands in `app/impl/drawing_commands.inc`: drawing_create/delete/
  set_active/sheet_create/sheet_delete (+ names in commands.schema.json).

**TS:**
- `types/geometry/drawing.ts` (type mirrors), `types/ipc/drawingCommands.ts`
  (payload contracts, added to the CoreCommand union),
  `lib/schemas/ipc/drawingSchema.ts` (lenient zod, catch→empty —
  camSchema convention), `lib/ipc/drawingCommands.ts` (factories),
  documentStateSchema += drawing, types/ipc.ts += drawing member,
  types/index.ts + ipcProtocol.ts re-exports.

**Docs:** wiki/IPC-Protocol.md + wiki/AI-CAD-Command-Language.md —
drawing command sections (schema+wiki in the same change, per plan).

**Test:** `cad_core_drawing_save_load_test` — 5 tests: document
round-trip deep-equality (incl. ⌀ prefix, section, revision rows,
extensions) + payload-never-carries-projections, file round-trip +
counter restore (drawing-2 / drawing-sheet-3 minted post-load),
mutator shape (mint/cascade/validate-before-undo-push),
undo/redo invalidate the runtime cache, missing-key defaults.

**Gates:** `pnpm core:build` clean + **56/56 suites pass** +
`tsc --noEmit` clean.

**Deviation from plan (noted):** the `refresh_drawing_dependencies`
call in bump_geometry_revision is deferred to P2 — the refresh pass
itself (drawing_refresh.cpp) lands with the projection engine; an
empty hook now would be dead code.

**Committed as C1** (`0025cf9`): 35 files, P1 complete.

## P2 — projection engine (C2) — DONE, gates green

**Engine (`core/drawing/drawing_projection.h/.cpp`, promoted from P0):**
- `project(ProjectionInput{SourceBody{body_id, shape}[], frame,
  show_hidden, source_revision}) → ProjectionResult` — direct
  EDataArray iteration (binding P0 finding), records per visible part
  via HLRBRep::MakeEdge, hidden complement from status gaps,
  silhouettes from OutLineVCompound with body-level FaceAttestation,
  deterministic sort (class rank, curve class, geometry key, source
  identity), exact-duplicate collapse.
- **HLR splits source edges** (rim circles → silhouette-bounded arcs
  with NEW TShapes) — IsSame matching fails on them.  Fixed with
  `match_body_edge`: IsSame first, then curve-geometry equality
  (line/circle/ellipse within 1e-7); BSpline copies stay honestly
  "unresolved" (empty body_id witness).
- **Depth edges filtered**: degenerate projections (NaN / zero
  length) are un-drawable — dropped (the P0 "depth edges land hidden"
  finding, production-fied).
- `build_source_edge_witness(body_id, shape, edge_index)` — the
  capture_edge_reference precedent; circle witness for circles AND
  arcs; param_range = source curve range (status intervals live in
  source-param space — P0 finding).
- `standard_view_frame()`: pinned convention — front = +X face; side
  views keep view-Y = +Z; top/bottom keep view-Y = -X (first-angle:
  part's back up on the sheet); right view shows front pointing LEFT.

**Refresh (`core/drawing/drawing_refresh.cpp`):**
- `refresh_drawing_dependencies(document, target_revision)` called
  from bump_geometry_revision right after refresh_cam_dependencies
  (manager_state_helpers.inc).  drop_stale → per-view: skip if cached
  at target revision; resolve frame (standard/custom); compile bodies
  once (shape-only); missing body → `broken_ref` + `warning` +
  **last-known result marked stale** (drawing_runtime gained a
  `last_known` retention map — drop_stale moves pruned entries there,
  invalidate clears it); sections hold last-known with a P4 warning.
- Views valid: projection (standard_view or custom_frame) +
  axonometric (custom_frame); `section` rejected until P4 (never
  silently project the uncut body).

**Commands:** drawing_view_create/update/delete/move (mutators in
session_drawing_commands.inc, handlers in drawing_commands.inc,
schema enum, TS payload contracts + factories, wiki both files).

**Test `cad_core_drawing_projection_test` — 7 tests:** standard-view
frame convention, box front exact record set (4 visible + 4 hidden,
depth edges filtered) with full witness assertions, cylinder
silhouette FaceAttestation + circle→ellipse witness, hidden toggle,
refresh-on-edit (resize → view X extent follows) + broken body →
stale last-known + undo/redo, view mutator shape, determinism +
**golden files** (tests/golden/, POLYSMITH_UPDATE_GOLDEN=1
regeneration — new infra).
- P1 save/load test 4 updated for the new semantics: undo now
  re-projects through the refresh; the invalidate contract is pinned
  via abandoned-revision absence + empty last_known.

**Gates:** `pnpm core:build` clean + **57/57 suites pass** +
`tsc --noEmit` clean.

**Committed as C2** (`4ac44f5`): 24 files, P2 complete.

## P3 — drawing workspace UI (C3) — DONE, gates green, needs in-app verification

**Core emission:**
- `ProjectedEdgeRecord` += renderable curve geometry (circle
  center/radius, ellipse center/major-dir/radii, angular params) —
  exact arcs for the flattened stream, populated in the engine.
- `viewport_drawing_primitives.h` (ViewportDrawingCurve/View/Sheet in
  sheet-mm) + `drawing_sheet_emit.inc` — active drawing's sheets,
  curves transformed by scale + sheet_position, view bounds +
  stale/warning, A0–A4 dims; ViewportState.drawing_sheets +
  serialization + TS mirrors + zod.
- **New test 8** (viewport sheet emission): A4 dims, 4 visible
  curves, bounds [30,40]x[40,45] at scale 0.5, no hidden curves.

**UI:**
- `drawingSceneObjects.ts` — sheet paper + border, ISO line groups as
  RIBBON MESHES (0.5 mm thick / 0.25 thin — Windows ignores
  linewidth), circle/ellipse arcs tessellated exactly, view frames +
  canvas-sprite labels (stale views tinted), fitCameraToDrawingSheet.
- sceneSync: drawingGroup + showDrawingSheet branch — drawing
  workspace renders sheets ONLY (workspace-leak discipline), build
  key carries the sheet signature.
- ViewportPanel: drawingGroup + fit-to-sheet effect on workspace
  entry.
- DrawingToolbar (real): New Drawing (auto front view of the
  selected/first body), Insert View, Delete + view count.
- InsertViewPanel (contextual): 6 direction buttons, ISO 5455 scale
  list, hidden-edge toggle, Enter/Escape.
- App.tsx: drawingCreate/ViewCreate/Delete actions via useCadCore
  wrappers, activeDrawing/bodyIds/nextSheetPosition memos, panel
  state; AppTopBar/AppHeader pass-through.
- en.json drawing.toolbar/insertPanel keys; 6 drawing tokens in every
  theme JSON (paper stays white; border/label/stale per theme).

**Gates:** `pnpm core:build` clean + **57/57 suites pass** +
`tsc --noEmit` clean.

**NEEDS IN-APP VERIFICATION (the C3 milestone):** `pnpm dev` → add a
box → Drawing workspace → New Drawing → live front view on an A4
sheet; Insert View (top/right, scale 0.5, hidden edges) → sheet
updates; edit the model → views update; Delete → sheet clears;
undo/redo.  Commit C3 after the user confirms.

## P4 — sections + hatching (C4) — DONE, gates green

**Engine (`drawing_projection.cpp`):**
- `ProjectionInput` += `section` (this view IS a section view) +
  `section_traces` (sibling sections whose cutting plane this view
  sees edge-on).  Section pre-pass: per-source `BRepAlgoAPI_Cut` with
  a `BRepPrimAPI_MakeHalfSpace` halfspace; hidden edges suppressed
  entirely (ISO 128-3 §7).  `cut_away = false` → uncut body + hatch
  from `BRepAlgoAPI_Section` wires.
- **Two OCCT behaviors pinned empirically (in-test probes, now
  production rules):** (1) this OCCT build's
  `MakeHalfSpace(face, ref)` treats the ref as OUTSIDE the material —
  the halfspace keeps the side OPPOSITE the ref, so the engine's ref
  = cutting_plane_point + normal (cut removes the normal side); (2)
  boolean output repeats edges inside a face wire (both directions) —
  hatch loops are built by TShape-dedupe + geometric endpoint
  chaining (`chain_into_loops`), never by wire-walk order.
- Hatch regions: the cut face's planar faces lying ON the cutting
  plane (outer wire = largest |area|, the rest = holes), tessellated
  48-seg curved edges + projected via `HLRAlgo_Projector::Project`.
- Cutting-plane traces: `BRepAlgoAPI_Section(body, plane face)` per
  source, projected extremes → one `curve_class "cutting_plane"`
  record per body (dedupe collapses overlaps).
- `compute_hatch_segments(region, angle, spacing)` — the shared
  scanline hatcher (even-odd across outer + holes, half-open crossing
  test), reused by the emit now, the P5 flatten and the export
  backends later.
- **Two HLR blind spots fixed:** (a) the cut face sits exactly AT the
  projection plane (depth 0) → HLR drops part of it (a rim circle +
  one edge vanished in the hole-box test) — the frame origin is
  shifted 1e-3 mm along the normal (projected x/y unchanged, depth
  becomes ε); (b) FULL circles have start == end → the depth-edge
  degenerate filter dropped them — closed circle/ellipse loops are
  now exempt.  `record_key` += circle center/radius + ellipse
  geometry (full-circle start==end under-identifies otherwise).

**Refresh:** section frames derive from the cutting plane (origin =
  plane point, normal = plane normal, view-X = world +X projected
  onto the plane); sibling sections collect into `section_traces`.
**Mutators:** `drawing_section_update` (P4 command #10); kind
  "section" accepted by `validate_view_definition` (requires a
  section definition, non-degenerate normal, positive hatch spacing;
  standard/custom frames must NOT override).
**Emission:** hatch scanlines as `curve_class "hatch"` thin visible
  curves; UI renders hatch thin + cutting-plane as a light
  chain-dash (`buildDashedRibbon`; the full ISO 128-2 pattern with
  dots + thick ends lands in P5).
**UI:** InsertViewPanel gains a Section mode (cutting-plane axis
  buttons, cut-away, label, hatch angle 30/45/60, spacing 0.7–3) +
  the SectionPanel stays open bound to the committed section view
  (label/cut-away/reverse/hatch, drawing_section_update, Enter/Escape).
  Cutting plane passes through the referenced bodies' center.
**Tests:** new `cad_core_drawing_section_test` (7 tests): box hatch
  (area 200, hidden suppressed, show_hidden ignored), through-hole
  donut hatch (outer 200 + π·9 hole, rim circle record), cut
  direction via a boss (max view-Y 10 vs 14), traces on every
  edge-on view + none on parallel views, mutators/update/undo,
  scanline hatcher (determinism, hole reduces length), emission
  (hatch + trace curves).  4 new goldens.
**Gates:** `pnpm core:build` clean + **58/58 suites pass** (existing
  goldens unchanged) + `tsc --noEmit` clean.

**Known P4 carry-overs (documented, not silent):** the A–A label +
  arrows on the parent view wait for the P7 text engine
  (`SectionDefinition.label` exists from day one — no migration);
  the cutting-plane trace appears on EVERY edge-on view of the
  drawing, not only the parent (no parent link in the data model —
  sections reference the MODEL); multi-part hatching
  (adjacent-part mirroring, thin-section black fill) is P5+.

**NEEDS IN-APP VERIFICATION (C3+C4 together):** `pnpm dev` → drawing
  workspace → Insert View → Section → +X cut of a box → hatched view
  on the sheet + chain line on the front view; Section panel: label /
  reverse / hatch angle+spacing update live; edit the model → section
  re-cuts; undo/redo.  Commit C4 after the user confirms.

## P5 — ISO 5457 sheets + flattened stream (C5) — DONE, gates green

**Core (`core/drawing/drawing_sheet.h/.cpp`, new):**
- `SheetPrimitive{kind line|circle|ellipse, p0/p1, center/radius,
  major_dir/radii, start/end angle, style, purpose, line_class}` +
  `SheetViewBounds` + `SheetPrimitiveStream{sheet_id, drawing_id,
  width_mm, height_mm, primitives, views}`; `paper_size_mm()`
  (exact trimmed ISO 5457 dims; landscape swaps).
- Furniture: frame 0.7 mm at (20,10)–(w−10,h−10); 4 centring marks
  (5 mm outward, 0.5 wide); grid-reference ticks (long counts
  24/16/12/8/6 A0→A4 on the longer side, short 16/12/8/6/4; 5 mm
  inside the frame); ISO 5456-2 projection symbol (frustum + two
  concentric circles, H=10/hh=5, first-angle = near base high, far
  low; centered over the P7 title-block reservation above
  bottom-right).
- ISO 128-2 line styles APPLIED IN CORE: `dash_spans` Annex-A corner
  rule — every dash sequence starts with a dash and the final dash
  extends to the corner (12d/3d dashed, 24d/3d/dot d/3d chain);
  `emit_dashed_line/arc` re-derive sub-arc endpoints; hidden → dashed
  thin, cutting_plane → chain thin, seam → continuous thin, else
  thick (group 0.5).
- `flatten_sheet`: furniture first, then views collect UNDASHED
  primitives (smooth transitions dropped per ISO 128-24) →
  coincidence de-dupe by exact geometry key with priority visible >
  hidden > cutting_plane > hatch → support-overlap check drops
  cutting-plane traces lying on visible/hidden lines → THEN dashing;
  hatches emitted last.  Deterministic (golden-pinned).
- **Fix (mid-phase):** the coincidence dedupe had run on DASHED
  pieces, so a dashed hidden edge never collapsed against its solid
  visible twin and the y=0 trace's dashes escaped — restructured to
  collect undashed first (see above).

**Mutator:** `drawing_sheet_update{drawing_id, sheet_id, paper_size,
orientation, projection_angle, name}` — enum validation (A0–A4 /
portrait|landscape / first_angle|third_angle) BEFORE the undo push;
the bump re-flattens.  Schema + TS payload/factory/hook wrapper +
wiki both files.

**Emission:** `drawing_sheet_emit.inc` rewritten to consume
`flatten_sheet` (SheetPrimitive → ViewportDrawingCurve with
`purpose` + `width_mm`; SheetViewBounds → ViewportDrawingView);
viewport payload + zod + TS types carry the new fields.
**UI:** drawingSceneObjects drops `buildDashedRibbon` (the core
flatten applies dashes) and draws continuous ribbons at the
stream's width; furniture purposes render in the border color;
`SheetPanel` (name / paper size / orientation / projection angle,
selects commit live, Enter/Escape) + toolbar "Sheet…" button;
InsertViewPanel places projection views around the front view per
the sheet's projection angle (first: top below, right left;
third: mirrored; grid fallback otherwise).

**Tests:** new `cad_core_drawing_sheet_test` (7 tests): paper
sizes, furniture (frame/centring/grid 16 ticks A4/symbol), view
flatten + dash spans (hidden 10 mm edge → 3 segments with the
Annex-A corner rule), chain + priority (chain spans; y=0 trace
dropped by support overlap), symbol orientation (near base height
10 vs 5), sheet_update mutator (A3 landscape 420×297, 24 ticks),
determinism + golden (drawing_sheet_a4_full.txt).  Section test 7
updated (trace now dashes into 3 chain segments).  Projection test
6/8 updated for the flattened payload.
**Gates:** `pnpm core:build` clean + **59/59 suites pass** +
`tsc --noEmit` clean.

**Known P5 carry-overs (documented, not silent):** the title-block
reservation is empty furniture space (P7 fills it); A–A labels /
arrows on the parent view wait for the P7 text engine; first/third-
angle flip re-flattens the sheet but existing views keep their
stored positions (the Insert panel places NEW views by angle).

**NEEDS IN-APP VERIFICATION (C3+C4+C5 together):** `pnpm dev` →
drawing workspace → sheet shows the 0.7 mm frame, centring marks,
grid ticks and the first-angle symbol; Insert View right/top land
per first angle, toggle third angle in Sheet… → symbol flips + new
views mirror; hidden edges dashed, section trace chain; Sheet…
paper A3 landscape resizes the sheet; section panel + hatch live
updates; edit the model → everything updates; undo/redo.  Commit C5
after the user confirms.

## P6 — ISO 129-1 dimensions (C6) — DONE, gates green

**Resolution (`core/drawing/drawing_resolution.h/.cpp`, new):**
- `measure_from_picks()` — preview/create: picks (sheet-mm) resolve
  to the nearest visible record (`resolve_pick` — point-to-line /
  |dist−r| / sampled ellipse); a pick is never a stored ordinal.
  Kind rules: linear = edge length / two-edge distance (parallel
  lines perpendicular distance, circles center distance, line+circle
  center distance); radius always; diameter arcs > 180° only (full
  circles store start==end → sweep 2π); angular = two non-parallel
  lines (smaller sector).  Coincident edges from different sources
  refuse the pick (ambiguity — never silently substitute).
- `resolve_annotation()` — the refresh ladder: **identity pass
  (body + edge index + kind — the topology-stable fast path, minted
  through the same deterministic compile pipeline so parametric
  edits follow)** → strict body+geometry 0.01 mm → relaxed 0.1 mm
  (re-created features) → ambiguous → not found.  Failure =
  dependency_broken + warning + the last-known value kept, marked
  stale (runtime cache, memory-only — the projection contract).
  Split-edge records from the SAME source merge (longest span).
- ISO 129-1 formatting: round 0.01, strip trailing zeros, decimal
  separator, ° on angles; defaults ⌀ diameter / R radius.
**Graphics (`core/drawing/drawing_dimension_geometry.h/.cpp`, new):**
extension lines (2 mm gap + 2 mm overshoot = 8× the thin 0.25),
closed filled 30° arrowheads as sheet-mm `filled_poly` primitives
(new stream kind), unbroken dimension line, text record (3.5 mm
lettering, unidirectional — always horizontal), radius/diameter
leaders, angular arc (12 mm radius, tangential arrows).  All
offsets SHEET-mm constants (annotation scale independent of view
scale).  Cosmetic fields (text_offset, arrow_flip) steer placement
only — never re-project.
**Stream:** `SheetPrimitive.kind += "filled_poly"` (+points);
`SheetText{text, position, height_mm, angle_deg, h_align, purpose,
stale}`; `SheetPrimitiveStream.texts[]`; viewport payload + zod + TS
carry both.
**Runtime:** `drawing_runtime` += dimension entries
(cached_dimension[_at]/store_dimension_at/last_known_dimension/
erase_dimension; drop_stale prunes into last_known; invalidate
clears; the cascade deletes erase).
**Refresh:** `store_broken_result` degrades a broken view's
annotations with it; `refresh_view_annotations` re-resolves each
view's annotations against the fresh projection right after
`project()`.
**Commands:** `drawing_dimension_create` (picks + optional
annotation_id = REPAIR — witness/kind re-captured, cosmetics kept;
mints `drawing-edge-N` via the reserved counter), `_update`
(cosmetic only), `_delete`, non-mutating `drawing_dimension_preview`
→ `drawing_dimension_preview` event {value, text_value, curves[],
text, error}.  Schema + TS payloads/factories/wrappers + wiki both
files.
**UI:** toolbar Dimension button → DimensionPanel (kind buttons,
pick count, live value/error) + armed sheet pick (ViewportPanel
ray→z=0 plane, `drawingPickArmed`/`onDrawingPick`); the preview
payload renders on the sheet via sceneSync (rebuild-key carries
the preview signature); filled_poly → THREE.Shape, texts → canvas
sprites at the record's height; workspace-leak cleanup on leaving
drawing.  **Fix: `--cad-muted`/`--cad-danger` theme aliases added
to all 6 theme JSONs (the drawing panels' muted text was silently
unresolved).**
**Tests:** new `cad_core_drawing_dimension_test` (11 tests): create
from pick (witness/edge-ref/value/text/5 dimension primitives +
text record), **fail-before: box resize 20→30 → value follows
through the identity pass**, delete body → broken + last-known
value stale (still drawn), radius/diameter rules + the >180° gate +
"R7,5"/"⌀15" texts, distance 10 + angular 45° + same-edge-twice
refusal, ambiguity refuses, cosmetic update (⌀M40 override, flip,
text offset) + no re-projection, save/load round-trip, undo/redo
(cache cleared + re-resolved), formatting ("12,5", "40", "0",
"45°"), golden (drawing_dimension_linear.txt).
**Gates:** `pnpm core:build` clean + **60/60 suites pass** +
`tsc --noEmit` clean.

**Deviation from plan (noted):** the create command takes PICKS
(sheet-mm), not a `record_id` — record identity is runtime-cache
state and the TNP doctrine forbids trusting it across recomputes;
the pick re-resolves at command time (same class of robustness as
the CAM face pick).  `drawing_annotation_repair` is folded into
`drawing_dimension_create` with an `annotation_id` (re-pick the
edge; cosmetics survive).  Dimension text renders as canvas sprites
until P7 vectorizes glyphs; the DXF backend will emit DRW_Text from
the same `SheetText` records.

**Known P6 carry-overs (documented, not silent):** baseline/chain
and ordinate dimension chains; dims on ellipse/bspline edges;
drag-to-move dimension text (text_offset is panel-set only);
per-drawing arrow style picker (the closed-filled style is fixed,
per ISO 129-1 one style per drawing).

**NEEDS IN-APP VERIFICATION (C3+C4+C5+C6 together):** `pnpm dev` →
drawing workspace → Dimension → click an edge → live value on the
sheet; second edge → distance/angle; Enter commits → the dimension
draws with arrowheads + 3.5 mm text; edit the model → the value
updates; delete the body → dimension stays with the stale tint +
warning; undo/redo; decimal comma on fractional values.  Commit C6
after the user confirms.

## P7 — ISO 7200 title block + drawing text (C7) — DONE, gates green
- **Font**: OSIFONT vendored at
  `apps/desktop-ui/src-tauri/resources/fonts/osifont-lgpl3fe.ttf`
  (+ `FONT-LICENSE.txt` — LGPL v3 + font-embedding exception).
  `TextEngine::bundled_iso3098_font_path()` (env
  `POLYSMITH_DRAWING_FONT_PATH` — the Tauri shell sets it to the
  packaged resource) + repo-relative fallbacks.
- **Drawing text**: `core/drawing/drawing_text.{h,cpp}` —
  `drawing_text_glyphs(SheetText)` lays out via the text engine and
  emits "text_glyph" line primitives (thin continuous).  Layouts
  cached per (font, text, height, angle, h_align); contours sorted by
  a geometric key because OCCT's StdPrs_BRepFont face order is
  hash-dependent (multi-part glyphs like "i" flip across runs — the
  sort makes the stream/golden reproducible).
- **Title block**: `core/drawing/drawing_title_block.{h,cpp}` —
  `flatten_title_block` fills the 180×63 mm block bottom-right inside
  the frame: 8 mandatory fields (segment/sheet number auto-filled
  "x/y"), scale auto-filled from the sheet's FIRST view (ISO 5455,
  decimal separator honored), "Dimensions in millimetres" + ISO 8015
  note, revision table (zone/rev/description/date/approved) above the
  block while rows exist, and the projection symbol MOVED inside the
  top-right cell (P5's provisional above-block placement replaced —
  the sheet/dimension goldens regenerated accordingly).
- **Section labels (P4 carry-over)**: the trace pass populates
  `ProjectedEdgeRecord.section_label` + `trace_sight_dir` (the sight
  direction = −cutting-plane normal projected into the view plane);
  the flatten emits the label letter + a filled arrow at BOTH ends of
  every surviving cutting-plane trace (purpose "section_label").
- **Command**: `drawing_title_block_update{drawing_id, sheet_id,
  title_block}` — mutator (canonical shape), app handler, schema,
  TS types/factory/hook.  UI: `TitleBlockPanel` (all 8 fields +
  revision-row editor), opened from the SheetPanel "Title block…"
  button; workspace-leak cleanup closes it.
- **UI scene**: SheetText sprites removed — the sheet renders the
  core's vector glyphs (purpose "text_glyph"); view-label sprites and
  the dimension-preview sprite stay.
- **Tests**: `cad_core_drawing_title_block_test` (8 tests: fields +
  auto-fills render, scale auto-fill from the first view incl. "1:2,5"
  decimal comma, sheet x/y, revision rows, glyph determinism golden,
  section labels + arrows, save/load, undo/redo).  Golden
  `drawing_title_block_glyphs.txt` pins the OSIFONT glyph stream
  (verified stable across 4 runs).  Dimension/sheet tests updated for
  the by-purpose text lookup + the symbol's new position; their
  goldens filter "text_glyph" (pinned by the glyph golden).
- Gates: `pnpm core:build` ✓ · `pnpm test:core` 61/61 ✓ (×2, no
  update) · tsc ✓ · cargo check ✓.
- **Deviations/notes**: the projection symbol moved from "centered
  above the block" (P5 provisional) to "inside the top-right cell" —
  ISO 7200 allows both, inside avoids the revision-table collision;
  revision rows stack UPWARD from the block top (newest nearest the
  header).  Glyph determinism needed a contour sort (OCCT upstream
  nondeterminism — documented in IPC-Protocol.md).

## P8 — SVG + DXF export (C8) — DONE, gates green
- **`core/drawing/export/drawing_export.{h,cpp}`** —
  `export_drawing_sheet(document, drawing_id, sheet_id, format,
  file_path)` — NON-mutating: flattens from the current runtime
  projections (no undo push, no bump; the revision stays untouched —
  test-pinned).  Unknown format/drawing/sheet/empty path throw.
- **SVG backend** (`drawing_svg_export.cpp`): mm `viewBox` at the
  sheet size, y-axis flipped to SVG's screen convention, `A` path
  segments for circle arcs (math-CCW = sweep **0** after the flip —
  first golden caught the inverted flag), tessellated ellipse arcs
  (48 segments), `<polygon>` arrowheads, glyph primitives render the
  text (records stay DATA — no `<text>` elements), 3-decimal fixed
  formatting.  Golden `drawing_svg_tiny.txt` pins a hand-built stream.
- **DXF backend** (`drawing_dxf_export.cpp`, ASCII R2013 AC1027):
  layers VISIBLE 0.5 / HIDDEN·CUTTING·HATCH·ANNOTATION·FURNITURE 0.25
  / FRAME 0.7 / TEXT 0.25 with per-entity lineweights; pre-dashed
  segments on CONTINUOUS layers (the ISO patterns are baked in by the
  core flatten — HIDDEN/CHAIN linetypes are still DEFINED for reuse
  and the P9 annotated mode); text records → real DRW_Text (VMiddle,
  HLeft/HCenter/HRight); glyph primitives SKIPPED (no double text);
  filled polys → fanned SOLID quads; the title block as the
  registered `POLYSMITH_TITLE_BLOCK` block + INSERT (writeBlockRecord
  before writeBlock — the libdxfrw UB trap).  Parse-back test reads
  the file through the libdxfrw READER (a counting DRW_Interface) and
  asserts per-layer entity counts, coordinates within 1e-4, the
  INSERT, and block contents.
- **Command**: `drawing_export{drawing_id, sheet_id, format,
  file_path}` → `document_exported` (handler in drawing_commands.inc,
  schema += drawing_export).  UI: DrawingToolbar "SVG…" / "DXF…"
  buttons → pickDrawingSvgPath/pickDrawingDxfPath save dialogs →
  `drawingExport` hook → export action with the addMessage pattern
  (AppTopBar's export precedent).
- **Tests**: `cad_core_drawing_export_test` (4 tests: SVG golden,
  DXF parse-back, SVG end-to-end, error paths + non-mutation).
- Gates: `pnpm core:build` ✓ · `pnpm test:core` 62/62 ✓ (×2, no
  update) · tsc ✓.
- **Deviations/notes**: no `ISheetStreamBackend` interface — the two
  backends share the STREAM, not sink code, so an abstract sink was a
  speculative abstraction (CLAUDE.md); the PDF backend (P9) gets its
  own `ISheetPdfBackend` seam per the plan.  The plan's DXF LTYPE
  assignment was adjusted: the core flatten pre-dashes (Annex-A), so
  assigning the HIDDEN/CHAIN linetypes to stream layers would
  double-dash — layers stay CONTINUOUS and the linetypes are defined
  but unassigned (documented in IPC-Protocol.md).

## P9 — PDF + annotated DXF (C9) — DONE, gates green

- **Vendored deps**: libharu 2.4.4 + zlib 1.3.1 under `third_party/`
  (codeload tarballs — github.com DNS fails on this machine,
  codeload works).  The `hpdf` target is self-defined in CMakeLists
  (the planegcs pattern): libharu's own CMakeLists defaults
  `BUILD_SHARED_LIBS ON`, which would leak a shared-library default
  into the cache.  zlib via `add_subdirectory` (EXCLUDE_FROM_ALL,
  explicit binary dir — out-of-tree source).  `enable_language(C)`
  added; `hpdf_config.h` generated from its .cmake template; PNG
  support off (no image export).  zlib's CMake renamed its shipped
  `zconf.h` → `zconf.h.included` (standard 1.3.1 in-tree behavior —
  committed in that state so fresh checkouts stay clean).
- **Build tooling fix**: a standalone CMake ≥ 4.4 on PATH (WinLibs
  MinGW) generates a BROKEN C-language compiler-ID test with the VS
  generator (writes the CXX id source into the C test →
  `enable_language(C)` fails with "A C compiler has been selected
  for C++").  `scripts/find-cmake.mjs` now prefers the VS-bundled
  CMake on Windows (documented in the header comment) — the pairing
  the generator is tested against.
- **PDF backend** (`drawing_pdf_export.cpp`, libharu): 1:1 sheet-mm
  (libharu's default unit is mm); error handler → std::runtime_error;
  HPDF_COMP_ALL; lines/circles/arcs as path operators (full circles
  via `HPDF_Page_Circle` — `HPDF_Page_Arc` rejects ≥360° sweeps;
  BOTH only append the path, so every primitive strokes explicitly;
  Arc goes CCW from ang1 when ang2>ang1, CW otherwise — sheet
  convention maps directly); ellipse arcs tessellated (48 segments,
  the SVG fidelity); filled polys as filled paths.  Text: the
  bundled OSIFONT loads subset-embedded (HPDF_TRUE) +
  `HPDF_UseUTFEncodings` → REAL selectable text (anchor is the text
  CENTER, libharu places the BASELINE → y − 0.35×height; width from
  `HPDF_Font_TextWidth` in 1/1000 em units ÷1000×height;
  h_align via measured width).  **Two backend bugs fixed during
  implementation**: (1) libharu raises a failed font load through
  the error handler — the flag is cleared or the glyph fallback
  would be dead code; (2) real-text mode requires EVERY record
  horizontal (libharu can't rotate a run) — otherwise the glyph
  primitives carry the whole sheet (nothing may vanish).
- **Annotated DXF** (`dxf_mode: "annotated"`): the flattened stream
  gained semantic records — `SheetDimension` (kind, def/text/def1/
  def2/arc/dim points, leader length, formatted text, style) and
  `SheetHatchRegion` (outer loop + holes in sheet-mm, angle,
  spacing) + the document's `decimal_separator` — populated by the
  SAME computations as the exploded graphics (the dimension graphics
  builder emits the semantic record alongside the primitives; the
  section flatten transforms the region loops).  The annotated
  backend skips the exploded dimension graphics/texts and hatch
  scanlines and writes: DIMENSION entities (linear → DIMALIGNED —
  the dim line runs PARALLEL to the feature, a DIMLINEAR measures an
  axis-aligned projection; radial/diametric with leader lengths;
  2-line angular) under DIMSTYLE `POLYSMITH_ISO` (dimasz 3, dimtxt
  3.5, dimexo/dimexe 2, dimtad 1 text-above, dimzin 8 no trailing
  zeros, dimdsep from the document, ByLayer colors) + HATCH entities
  (ANSI31 predefined at the section's angle; scale = spacing/3.175;
  boundary loops decomposed to DRW_Line edges — libdxfrw's polyline
  hatch loops are unimplemented, the plan's documented limit).
- **IPC/UI**: `drawing_export` payload += optional `dxf_mode`;
  format += "pdf"; TS types/factory/hook (DrawingExportFormat,
  DrawingDxfMode); `pickDrawingPdfPath`; DrawingToolbar "DXF
  Annotated…" + "PDF…" buttons; en.json labels; wiki IPC-Protocol +
  AI-CAD-Command-Language updated.
- **Tests**: P8 export suite extended (Tests 5-6: annotated DXF
  parse-back through the libdxfrw READER — 1 DIMENSION + DIMSTYLE
  POLYSMITH_ISO + 0 solids/0 stray texts; HATCH with 4 boundary
  edges; the old unknown-format test now uses "step" — "pdf" is
  valid).  New `cad_core_drawing_pdf_export_test` (3 tests): PDF
  envelope + MediaBox 210×297 + /FontFile2 + the ⌀12,5 UTF-16BE hex
  round-trip from the INFLATED content stream (zlib; binary-mode
  reads — 0x1A is a text-mode EOF on Windows; the hex-escape
  greediness trap), end-to-end + non-mutation, error path.  Both
  suites green locally.

**Gates:** `pnpm core:build` clean + **63/63 suites pass** + `tsc
--noEmit` clean.

**Committed as C9** (`495ad90`): 592 files (incl. the two vendored
trees), P9 complete.

NEXT: **P10 hardening** per the plan (TNP regression suite,
decimal-comma end-to-end, theme audit, perf caps, docs) + the
pending C3–C9 in-app verification.

---

# Active task: CAM TOOL TABLE — full implementation (2026-09-17)

> **Branch:** `cam/tools`, created from `dev` @ `d10cd3f` and pushed.
>
> **User request (verbatim):** "I want again a full implementation of
> the tool table for cam. make a study of the industry also. I want to
> have a default tool list from where to be able to select generic
> tools drils , mils etc. Also I want a propper edditor for the tools.
> A graphic floating window with a tool drawing and input windows for
> various parameter. Also I want to be able to import and export tools
> between linuxcnc and my program and verything you may think to add."
>
> **Working mode (user-approved):** autonomous full implementation
> with local checkpoint commits ("make local commits as you consider
> and if we need to debug we can get back commit by commit"); user
> available ~30 min at the start for plan questions.
>
> Research agents launched (2026-09-17, 3 parallel) — COMPLETE:
> 1. LinuxCNC tool table + FreeCAD/Fusion/ISO13399 formats
> 2. PolySmith CAM internals integration map (core + UI)
> 3. Tool-editor UX industry study (Fusion/FreeCAD/LinuxCNC)
>
> **User decisions (2026-09-17, AskUserQuestion):**
> - Library storage: DOCUMENT library + ON-DISK SHARED library
>   (POLYSMITH_TOOLS_DIR, clone machine_library pattern)
> - Machine scope: MILL + LASER + LATHE data (I/J/Q + angles as data)
> - Posts: EMIT T/M6 + spindle now (GRBL/FluidNC must NOT — gate by post)
> - Formats: PolySmith JSON + LinuxCNC .tbl (no CSV this round)
>
> **Key findings:** ToolEntry/tool_library/cam_tool_* CRUD exist
> end-to-end already; generators consume tool diameter + default
> feeds. Missing: tool numbers, on-disk library, editor UI, .tbl I/O,
> T/M6 post emission, tool-edit invalidation (precedent:
> cam_tool_delete), new types (v_bit/spot_drill), fields (flutes,
> helix/point/tip/taper angles, shoulder/length-below-holder,
> surface-speed/fz, description/vendor/product_id, pocket, guid,
> lathe front/back/orientation).
>
> **Checkpoint commits (each gated: build + suites + tsc):**
> C1 core ToolEntry schema + whitelist + payload/parse + save/load test
> C2 core tool_library.{h,cpp} on-disk lib + POLYSMITH_TOOLS_DIR +
>   cam_tool_library_list/save + generic catalog seeds + test suite
> C3 core .tbl + JSON parse/export text commands + round-trip tests
> C4 core tool-number auto-assign + uniqueness + update invalidation
> C5 core post T/M6 + spindle emission (linuxcnc yes, grbl no) + tests
> C6 TS types/zod/ipc + hooks for new fields/commands
> C7 TS lib: toolSchematic.ts, toolOptions.ts, camToolSelection
>   (replaces 16 scattered type-filter predicates; engrave accepts
>   V-bits, drilling accepts spot drills)
> C8 CamToolEditorPanel (floating, schematic SVG + fields + validation)
>   + --color-warning token (6 themes) + cad-panel-item CSS classes
> C9 CamToolLibraryDialog (3-pane, search/sort, duplicate/copy/delete,
>   editor entry, sidebar Tool Library row)
> C10 import/export (.tbl/JSON): core cam_tool_parse_file /
>   cam_tool_import_file (renumber|overwrite|skip, one undo step) /
>   cam_tool_export_file + UI conflict dialog + wiki docs
> C11 fix: save_tool_entry mints guid when absent
> Final: full gates + tracker + user verification checklist

## STATUS 2026-09-17: FULL IMPLEMENTATION COMPLETE — all local commits on `cam/tools`, gates green, AWAITING USER IN-APP VERIFICATION

**Commits:** df2606b (C1) → edff543 (C2) → ad606be (C3) →
7448396 (C5) → c38216e (C6) → 8af0688 (C7) → 685b14e (C8) →
f415a65 (C9) → 9f04f49 (C10) → 443e4b6 (C11).
NOT pushed (user pushes when asked).

**Gates run:** `pnpm core:build` clean + **54/54 C++ suites pass**
(`pnpm test:core`; new: tool_library 5, tool_table_io 8, import-batch
3b in cam_commands, linuxcnc-post tool-change emission) +
`tsc --noEmit` clean + `cargo check` clean.

**User verification checklist (in-app, `pnpm dev`):**
1. CAM workspace → sidebar **Tool Library** row → dialog opens; both
   Document and Shared Library tabs list tools; shared = 42 seeded
   generic tools (T1–T42).
2. Double-click a tool → floating editor with the schematic; change
   the diameter and watch the drawing rescale; validation errors block
   Save (e.g. clear the name).
3. New Tool → name it, Save → appears in the document library with an
   auto-assigned number.
4. In a mill setup: create an operation with two different tools and
   export G-code — the second operation must emit `T<n> M6` + `G43
   H<n>` (linuxcnc/mach3/mach4/fanuc posts only). NOTE: if the user's
   on-disk `posts/linuxcnc.json` predates this change it shadows the
   seeded post — delete or re-import it to see the tool-change lines.
5. Import: LinuxCNC `tool.tbl` from a real machine → preview lists
   dispositions; switch the conflict mode and watch the labels change;
   Import → Logs panel shows "added X, skipped Y, replaced Z".
6. Export → `tools.tbl` → re-import it in another document → tools
   reconcile by guid (renamed tools come back as replacements).

**Deferred (noted, not blocking):** Fusion-style parameter presets,
tool holders/assemblies, CSV format, per-shared-tool delete command
(dialog hides Delete in the shared tab; save overwrites the file
instead), lathe post/generator work (data + table fields only).

---

# COMPLETED: UNDO/REDO REWORK — merged as PR #87 (2026-09-17)

> **Branch:** `feature/undo-redo`, created from `dev` @ `01c5149`
> (the squash merge of the trim redesign) and pushed to origin.
>
> **User request (verbatim):** "undo and redo is working sporadic.
> this tools was also done very long time ago and is behind not
> knowing about many new tools and stuff. I want again in deep
> analysis and a good plan to bring it to general accepted cad
> standard. right now has a mind of its own and some times work some
> times does not. ... i want a full implementation. Probably need to
> be spitted between 2d and 3d implementation."
>
> **User decisions (approved via AskUserQuestion):** sketch undo
> model = **Session = one step** (Onshape model — per-action undo
> inside the open sketch; after exit the session collapses to ONE
> step; cancel rolls back the session with no trace); rollout =
> **All phases, one go** (implement P0→P5 now, staged test program,
> user verifies the full result in-app at the end).
>
> **Research (2026-09-17, 4 agents) — COMPLETE:** (1) core audit:
> 138 push sites / 56 files; undo swaps snapshots with NO refresh
> (revision goes backwards, CAM cache ambiguity); extrude pushes per
> tick ×N features; construction-plane previews clear redo with no
> push; `remove_sketch_projections`/DXF-import conditional entries.
> (2) UI: stale `can_undo`/`can_redo` (session_state only on
> request), fire-and-forget undo, cancel loops up to 10 undos,
> double-Escape, per-keystroke steps, no Ctrl+Y. (3) Standard:
> one-intent-one-step, named grouped transactions, previews never
> push/clear-redo, sketch session enter/exit/cancel semantics,
> session-scoped history + limits, undo-recomputes + toolpath
> invalidation. (4) History: machinery born 2026-04-16 root commit,
> only 1 real reported bug (round 25), 8/51 suites cover undo.
>
> **Spec:** `wiki/Undo-Redo-Redesign-Requirements.md` — decisions
> D1–D10, phases P0→P5, stage test program
> `cad_core_undo_stages_test`.
>
> ## MERGED as PR #87 → dev @ d10cd3f (2026-09-17). New branch `cam/tools` created from dev (pushed).
>
> ## STATUS 2026-09-17: ALL SIX PHASES IMPLEMENTED — gates green, AWAITING USER IN-APP VERIFICATION
>
> **Gates run:** core rebuild clean + **52/52 C++ suites pass**
> (52nd = `cad_core_undo_stages_test`, 9 stages: empty-stack
> contract, refresh pipeline, extrude session, plane-preview redo,
> projection grouping, scrub, session semantics, named steps + limit
> + undo_many, CAM invalidation) + tsc clean. NOTHING committed —
> user tests first (no untested commits).
>
> **What landed (P0–P5):**
> - Core: full-refresh undo/redo, EMPTY_UNDO_STACK/EMPTY_REDO_STACK
>   error codes, monotonic revision, preview sessions never push/clear
>   redo, timeline scrub + rename no-ops, CAM generate undoable +
>   toolpath invalidation on every restore.
> - Sketch sessions: enter opens a group (begin AFTER the opening
>   bump); per-action undo inside; finish = ONE named step; NEW
>   `undo_abort_all_groups` command + toolbar **Cancel Sketch** button
>   (confirm dialog) = roll back with no trace.
> - Groups/history: `undo_begin_group`/`undo_end_group`/
>   `undo_abort_group`/`undo_many`/`set_undo_limit` (default 30),
>   named steps via `std::source_location`, Edit menu `Undo <step>` +
>   Undo History dropdown with multi-step confirm, dimension drafts +
>   projection removes grouped.
> - UI: can_undo/can_redo + step names on every document_state, awaited
>   correlated undo, Ctrl+Y, global Ctrl+Z in focused inputs, ONE
>   Escape = one cancel (double-Escape fixed), extrude cancel = single
>   undo, extrude panel closes when its feature leaves the history,
>   revision-pinned pointer-up commits (M24), empty-stack no toast.
> - Docs: IPC-Protocol, AI-CAD-Command-Language, Glossary,
>   Implementation-Log, V1-Roadmap all updated.
>
> **In-app verification checklist (user):**
> 1. Sketch: draw several entities → Ctrl+Z steps back ONE entity at a
>    time inside the sketch → Finish Sketch → the whole session is ONE
>    undo step in the Edit menu (named "Sketch Edit") → Ctrl+Z removes
>    it all at once; Ctrl+Y restores it.
> 2. Cancel Sketch button (toolbar, next to Finish): confirm → the
>    sketch returns to its pre-edit state; NO trace in the history.
> 3. Re-enter a sketch and edit: each edit inside = one step; finish
>    collapses again.
> 4. Extrude panel: change depth/mode (live preview) → press Escape —
>    ONE undo step removes the whole preview; redo branch survives
>    preview edits (undo something before the extrude, change a preview
>    setting, redo still available).
> 5. Ctrl+Z with the cursor inside a numeric input (e.g. dimension
>    field) still undoes the document; Ctrl+Shift+Z / Ctrl+Y both redo.
> 6. Empty history: Ctrl+Z at the start — no error toast (silent
>    no-op), button disabled.
> 7. CAM: generate a toolpath → undo → toolpath disappears; redo →
>    toolpath returns (or shows needs-regenerate).
> 8. Edit menu → Undo History: named entries, multi-step undo asks for
>    confirmation.
>
> ## FREEZE-HUNT ROUND (2026-09-17) — dropdown freeze + dimension-persistence race FIXED, user-verified
>
> Reported as: line/circle tools kept auto-dimensions even without
> editing (draft-group sequencing race), then the app froze — user
> pinpointed: **opening the Edit/undo dropdown froze everything** (X
> dead, Ctrl+C from console only). Log showed repeated react_warning
> "Encountered two children with the same key... Delete Sketch
> Dimension" at the 2s heartbeat cadence.
>
> Root causes:
> 1. **Dimension persistence race (bug 1):** the combined post-commit
>    effect consumed `draftUndoGroupOpenRef` on the begin_group's own
>    document reply BEFORE `scheduleDimensionDeletion` ran (scheduled
>    after the await) → auto-dim deletion never fired → dims stayed.
>    Fix: drains run unconditionally; the flag is set after the
>    pending work is scheduled; the group closes only when BOTH
>    pending refs are drained.
> 2. **Dropdown freeze:** `MenuDropdown` keyed items by `item.label`
>    (AppHeader.tsx) and the undo history legitimately held duplicate
>    names — the CLICK-commit path (commitDraftPointerUp) deleted
>    auto-dims OUTSIDE the "Dimension" undo group (only the drag path
>    opened it), leaving one raw "Delete Sketch Dimension" step per
>    untyped click-drawn line. Duplicate React keys corrupted the
>    menu DOM; every heartbeat store update re-reconciled the broken
>    tree until the JS thread wedged. Fixes: unique keys
>    `key={`${index}-${item.label}`}`; new
>    `scheduleDimensionDeletionInGroup` wrapper in ViewportPanel —
>    the click path now opens the "Dimension" group idempotently
>    BEFORE the add command (every click commit schedules the
>    deletion ahead of the add), so click-drawn entities + their dim
>    cleanup collapse into ONE step like drags.
> 3. Also hardened during the hunt: trim/corner preview flood
>    (one-in-flight cap + pending-newest + 10s stuck-slot safety +
>    `notifyTrimPreviewResponse`/`notifyCornerTrimPreviewResponse`
>    from ViewportPanel on every response); save (async toBlob
>    thumbnail, one-save-at-a-time guard, progress messages). STEP
>    slowness explained (projection live-link refresh on every bump —
>    Unlink projections is the workflow fix; caching refresh is a
>    possible future perf round).
>
> TEMPORARY DIAGNOSTICS REMOVED: ui_heartbeat, keydown/sketch_keydown
> logs, draft_commit logs, scratch_trim_crash_repro.cpp + CMake entry.
> Gates re-run after removal: core rebuild clean + **52/52 suites** +
> tsc clean.
>
> **User in-app verification (2026-09-17):** "I have stressed enough
> and did not freeze. The log is clean" (the single "drained + end
> group" line was the temporary diagnostic, now removed).
>
> ## POST-COMMIT REGRESSION (2026-09-17, uncommitted) — dimension drain mis-attribution FIXED, awaiting user verification
>
> User after the commit: "first line i draw has dimmensions and the I
> draw another line. the first line loses the dimension but the new
> line has now dimensions." Root cause: the click-path group wrapper
> made the post-commit effect fire on the begin_group's own reply,
> and the deletion drain targeted "the last entity" + cleared the
> pending ref unconditionally — on the begin reply the previous line
> was still the last one, so ITS dims were deleted and the ref was
> consumed before the new line landed (new line keeps its dims; the
> group also closed early).
> Fix: `PendingDimensionDeletion` now carries `tool` + pre-add
> fromLineCount/fromCircleCount/fromPolygonCount (captured at
> schedule time); `deletePendingAutoDimensions` gates on
> `pendingEntityLanded` and keeps the pending ref until the entity
> lands — same pattern the expression drain already used. tsc clean.
> The earlier fix (unique dropdown keys) stays the freeze fix; the
> wrapper race was an independent regression it exposed.
>
> Previous task (trim redesign, merged as PR #86) — section below.

---

# COMPLETED: TRIM TOOL REDESIGN — MERGED as PR #86 (2026-09-17)

> **Branch:** `feature/trim` (from `dev` @ b32f9fb). **Committed
> `a54c6eb`, pushed, squash-merged as PR #86 → `dev` @ `01c5149`
> after user in-app verification ("OK it is working", 2026-09-17).
> Branch deleted (local + remote).**
> **Spec:** wiki/Trim-Tool-Redesign-Requirements.md (user approved
> D1–D5: FreeCAD-style constraint transfer, extend-to-intersection,
> no right-click cycling, circle keeps concentric/equal, rebuild in
> place). Research: 4 agents (industry semantics, engine deep-dive,
> architecture constraints, user history) — reports summarized in the
> spec.
>
> **Phases:** 0 engine rebuild (no behavior change) -> 1 constraint
> transfer + projection pruning -> 2 Corner/Extend/Split -> 3 drag-paint.
> Each phase gated: build + suites + tsc. **FINAL GATES 2026-09-17:
> 51/51 C++ suites + tsc clean** (51st = the new stage test) + user
> in-app verification.
>
> **Phase 0 progress (2026-09-17, all 50 suites green after each step):**
> - P0.1 DONE: freeze minted split points BEFORE the refresh solve
>   (sketch_trim_commands.inc pins them by scanning entity endpoints;
>   the old code froze after — the trim's own solve ran unfrozen).
> - P0.2 DONE: one cleanup pipeline (new trim_attachment_cleanup.inc,
>   trim_remove_entity_attachments) replaces the five divergent
>   erasures — isolated-delete and single-survivor paths no longer
>   leak relations/anchors/fillets/chamfers; the old line-only
>   trim_line_relation_cleanup.inc is deleted.
> - Line middle-split iterator invalidation fixed (re-locate after
>   push_back); spline trim re-fits into temporaries and commits only
>   when every span succeeds (no more throw-after-undo-push).
> - P0.3 VERIFIED-AS-EXISTING: the splitters already collapse degenerate
  pieces at source (line drops < kTrimCoincidentTolerance, circle
  returns nothing for tangent touches, kMinArcSpan) — command-level
  points_match guards stay as backstops; the global zero-length
  cleanup stays as the non-trim safety net (per spec).
- P0.4 SCOPED DOWN: quadrant ids stay legacy for now (the vertex-N
  migration is a derived-geometry modernization, not needed for the
  trim redesign); the legacy hardcodes are consolidated into ONE
  place (live_sketch_point_ids in trim_attachment_cleanup.inc) —
  the three ad-hoc safety nets (circle/arc/ellipse phases) and the
  line orphan net now share it.
- P0.6 DONE: preview payload symmetry — every kind now emits
  param_start/param_end + start/end per segment; a line with no
  intersections paints the whole line red (hovered_index 0, one
  [0..1] segment) instead of the old null payload (industry: the
  click deletes the whole entity, so the preview shows it). Schema
  already accepted all fields as optional — emission-only change.
- P0.7 DONE: intersection-dispatch unification — new
  trim_intersection_traversal.inc (for_each_trim_candidate,
  append_shared_curve_pairs, finish_trim_intersections); the five
  find_all_intersections overloads now keep only their per-kind
  analytic fast paths + endpoint-touch passes and share one
  traversal/sort/dedup tail.
- GHOST-CIRCLE BUG FIXED (2026-09-17, the user's vision report —
  "trimming one of two arcs between two crossing lines paints the
  whole circle red and the trim silently does nothing; the walk
  direction is wrong, it deletes the part of the arc that does not
  exist"). Root cause, traced with the new endpoint-only regression
  tests:
  1. split_arc_at_intersections' wrap fixups used `<=`/`>=`: an
     intersection sitting EXACTLY on the arc's own endpoint was
     shifted a full 2π, manufacturing ghost FULL-CIRCLE segments
     beside the real piece; the click landed in the ghost and the
     trim wrote the endpoint back onto itself — a silent no-op.
  2. arc_angles() returns both sweep ends WRAPPED — the end-unwrap
     + snap/clamp logic must compare against the UNWRAPPED end or
     interior angles collapse onto the wrapped end (one-piece
     result → whole arc deleted; killed the six-petal workflow).
  3. angular_gap's min(d, 2π-d) went NEGATIVE for d > 2π (angles on
     opposite unwrapped axes) and snapped everything.
  Fixes (arc splitter + partial/full-ellipse splitter + circle
  splitter): boundary-coincident intersections SNAP to the sweep
  edges (tol = kTrimCoincidentTolerance/r), wrap fixups are strict,
  the sweep end is unwrapped before comparing, angular_gap is
  fmod-normalized, and the degenerate-piece drop is DIMENSIONAL
  (span × r < kTrimCoincidentTolerance — the old 1e-9-rad floor
  kept ~1e-4-rad trig-roundtrip stubs). Arc/ellipse entity commands
  also gained a segments.size()==1 full-delete guard (the old code
  read segments[1] on a size-1 vector — UB). UI:
  trimPreviewHighlight.sampleFullCurve paints the arc's/partial
  ellipse's OWN sweep instead of 0..2π.
  Tests added: test_arc_with_endpoint_only_intersections_deletes_
  cleanly + test_partial_ellipse_with_endpoint_only_intersections_
  deletes_cleanly (both fail-before/pass-after). Gates: 50/50
  suites + tsc clean. AWAITING user in-app re-verification of the
  circle/2-lines scenario (line trim already confirmed by the user).

PHASE 0 COMPLETE — all suites + tsc green after every step. The
app-layer preview change (P0.6: whole-line red for no intersections)
and the ghost-circle fix were verified in-app by the user
("looks like is fix now").

## PHASES 1-3 COMPLETE (2026-09-17, uncommitted, awaiting in-app test)

**Phase 1 — constraint transfer + projection pruning (D1/D4):**
`capture_trim_constraint_transfer` before cleanup +
`apply_trim_constraint_transfer` after — H/V badge, whitelisted
relations (parallel/perpendicular/equal_length, deduped via
relation_exists), concentric re-target, driven-dim re-derivation
(`dim-trim-<kind>-<id>`, circle_radius→arc_radius remap),
point_line_anchor containment check, coincident re-application.

**COINCIDENT-RECORD BUG FOUND + FIXED (real Phase-1 defect, caught
by the stage test):** coincident records carry LINE ids in
`target_ids` and the merged POINT id in the constraint id
(`"constraint-coincident-<point_id>"`) — the transfer's position
lookup and every orphan sweep compared line ids against the live
POINT set, erasing every coincident constraint after any trim. New
helpers in trim_constraint_transfer.inc: `coincident_point_id`,
`line_references_point`, `coincident_record_alive`,
`sweep_orphan_coincident_constraints` (applied at transfer step 6 +
all six sweep sites: line/arc/circle/ellipse entity commands,
corner, split, stroke).

**Phase 2 — Corner trim (R2), Extend, Split (R4):**
- `corner_trim_commands.inc` — analytic virtual-corner math for
  line/line, line/circle, circle/circle (virtual corners are
  unbounded — extend's finite-segment helpers are the wrong domain);
  nearest candidate to click; new arc sweep joins the surviving
  pieces; A applied first so B adopts A's corner id; arc_angle dims
  flip driven; throws on collapse/inversion.
- Extend already existed — got hotkey (E) + help parity.
- `split_entity_commands.inc` — line/arc/partial-ellipse split at
  ALL intersections (boundary ids resolved first; piece 0 keeps the
  original id); circle/full-ellipse two-click → two CCW pieces
  sharing endpoints; spline re-fit into temporaries first (undo
  safety); transfer drops equal_length on splits; freeze-before-
  refresh.

**Phase 3 — drag-paint trim (R5):** `trim_stroke_commands.inc` —
ONE push_undo_state for the whole stroke; per-entry try/catch
(log_warn + skip); shared minted-vertex freeze; one refresh, one
bump. UI accumulates hovered segments while dragging and commits
the stroke on pointer-up.

**Stage test program (the requested isolation harness):**
`native/cad-core/tests/trim_stages_test.cpp` →
`cad_core_trim_stages_test` (`--stage N`, `--list`; auto-discovered
by scripts/run-core-tests.mjs — the 51st suite). 8 stages:
1 Phase-0 baseline trims, 2 D1 transfer (H badge, relations,
coincident record survival, equal_length partner re-solve, driven
dims), 3 projection pruning, 4 stroke on hand-built entities,
5 corner line-line, 6 extend line-arc, 7 split (line + circle
pieces share vertices), 8 stroke + ONE undo restores everything.
Run directly:
`PATH="third_party/occt8-install/win64/vc14/bin:$PATH" CSF_OCCTResourcePath=third_party/occt8/src build/cad_core_trim_stages_test --stage N`

**UI wiring (live, tsc clean):** Corner Trim button + hover ghost
(core preview → `polysmith-corner-trim-preview` event, orange ghost
group with sampled segments + corner cross), Split button, drag-
paint stroke on Trim, extend hotkey E + help entries for all four
tools; zod schema validation; corner/split IPC command builders;
i18n labels (en.json).

**Docs:** Glossary (Trim entry: click-to-delete wording, companion
tools, D1 link), V1-Roadmap (D1 transfer whitelist wording),
AI-CAD-Command-Language + IPC-Protocol (corner_trim_preview /
corner_trim_sketch_entities / split_sketch_entity /
trim_sketch_stroke).

## USER-VERIFIED IN-APP (2026-09-17) — "OK it is working"

1. Trim: click-to-delete AND drag-paint stroke; a stroke must undo
   as ONE step.
2. Corner Trim: pick A then B → hover ghost shows the virtual
   corner; click commits the corner (arc join).
3. Extend: E hotkey; stretch to the first intersection.
4. Split: one click splits at every intersection; circles/ellipses
   use the two-click rule.
5. Hover an isolated line with Trim → whole line red (P0.6).
6. Trim near coincident/constrained geometry → coincident
   constraints must survive (the fixed bug).

Merged as PR #86 (squash) → `dev` @ `01c5149`; `feature/trim` deleted
(local + remote). `projects/laser board/` was deliberately left
untracked (user data, not part of this change).

---

# (previous task — historical) sketch selection fixes + projection heal — COMMITTED (5f19fed); rounds 9-11 uncommitted: sketch-plane redefine, stray-point heal, broken-sketch extrude guard, screen-size sketch points, log filter, trim-log-flood fix, constraint-glyph toggle (2026-09-14)

> **Branch:** `fix/sketch` (from `dev` @ 69aa509)
> **Committed locally as `5f19fed` after user in-app verification
> ("It is working", "OK it is working") — no Co-Authored-By trailer.
> PR `fix/sketch` → `dev` (squash) + branch cleanup await approval.**
>
> **Rounds 9-11 (uncommitted, awaiting user verification):** round 9 —
> stray projected-point heal + `redefine_sketch_plane` + timeline
> sketch right-click menu + body-vertex-dot gating; round 10 — broken
> sketch extrude now REFUSES instead of silently producing no body,
> sketch points are constant screen size, Logs panel hides debug by
> default; round 11 — trim log flood removed (sketch sluggishness),
> constraint glyphs hidden by default with a toggle. See the Round
> 9-11 sections below.

## Round 9 — stray projected points, sketch-plane redefine, timeline menu (2026-09-14)

User: "does not generate correct surfaces... should be free of any
link or projection but the sketch is flagged", "stray projection as
vertex multiplied after array generation", "all the dots are
highlighted... very big", "I need a right click on the sketch to
allow me to choose another plane", "remove/unlink should also be
right click on the sketch (timeline)".

Findings:
1. The sketch flag was CORRECT — the user deleted the mesh_to_body
   feature (feature-15); the sketch's plane (`feature-15:face:0`) was
   gone. Kept as-is (user confirmed the error should stay); the
   recovery is the new redefine command.
2. The 36 stray purple "projected" vertices were `projected_points`
   entries left behind by "Unlink projections": the heal cleared the
   records but never the standalone-point list, and
   `rebuild_sketch_vertices` re-mints every entry as a
   kind-"projected" vertex on each bump (re-flagging is_projected).
   The array-copied arcs just happened to share positions with them.
3. "Extremely big dots": body vertex dots (round 6) draw with
   depthTest off at 4-5 px screen size — over a faceted fan they
   flood the sketch view.

Fixes:
- Core `remove_sketch_projections`: BOTH modes now sweep
  projection-derived `projected_points` (non-`dxf:` source_id; DXF
  points stay). Remove mode also sweeps orphans whose records were
  already gone.
- Core NEW command `redefine_sketch_plane { feature_id, plane_id }`:
  re-parents an existing sketch onto an origin plane / construction
  plane / body face; geometry keeps sketch-local coords; clears the
  alarm; walker re-validates on the next bump. Unresolvable planes
  rejected. Construction planes must be UPSTREAM in the timeline
  (parametric ordering — pinned by test).
- Core behaviour PINNED: body → construction plane → sketch, then
  deleting the body detaches the plane (frozen frame, NO alarm) and
  the sketch on it stays healthy.
- UI: DocumentHierarchyPanel sketch context menu — "Redefine sketch
  plane" submenu (XY/XZ/YZ + construction planes + "Pick a face…"
  which arms a viewport face pick, Esc cancels) + "Remove
  projections" / "Unlink projections" (shown when records OR stray
  points exist). IPC type/builder/hook wired through
  AppSidebar → App.
- UI: body vertex dots hidden while a sketch is active unless the
  Project tool is armed; 5/4 px → 4/3 px.

Tests (face_projection_arc_test): heal tests now assert
projected_points emptiness (fail-before: unlink leaves them);
`test_redefine_sketch_plane_reparents_and_clears_alarm`;
`test_construction_plane_shields_sketch_from_body_deletion`.

Gates: full rebuild + 46/46 C++ suites + tsc clean. Awaiting
in-app verification, then a second local commit.

## Round 10 — "no surface" + huge dots + 500 logs (2026-09-14)

User: "trim looks like worked well... just not generating a full
surface"; "re open the sketch and all the dots are huge again"; "I
have 500 of this info". Root causes (diagnosed with a scratch test on
the saved part, then removed):

1. **No surface** — `extrude_profiles` accepted a broken-sketch
   profile, but the compiler skips flagged features
   (`compile_bodies_modifier_replay.inc`), so the extrude silently
   compiled to 0 bodies. The user's file was also stale (plane
   `feature-15:face:0` broken, 36 stray projected_points — pre-round-9
   state; re-saving after the round-9 heal fixes it).
2. **Huge dots** — sketch point spheres are WORLD-sized (r 0.7-0.9),
   fine at far zoom, balloons at detail zoom. Body vertex dots (round
   6) were already screen-sized; sketch points were not.
3. **500 logs** — trim's "coincident circles" debug spam, one entry
   per pair per pointer move, with no level filter in the Logs panel.
4. **Blue stray dots** — arc/circle CENTER marks (kind "center",
   axis-blue by design) — normal, not projection leftovers.

Fixes:
- Core `extrude_profiles`: refuses a broken sketch with
  `"The sketch is flagged as broken — <warning> Fix the sketch before
  extruding."` (guard lives at the top, before any profile work).
- UI `ViewportPanel` render loop: sketch point meshes now scale to a
  constant SCREEN size each frame (3 px radius, 4 px hovered/selected
  — same as body vertex dots), normalized by each sphere's geometry
  radius. `paintSketchPointMaterials` no longer owns scale.
- UI `LogsWindow`: debug entries hidden by default; "Show debug" /
  "Hide debug" toggle in the header (i18n `logs.showDebug` /
  `logs.hideDebug`).
- Scratch `tests/scratch_partstefan_diag.cpp` + CMake entry REMOVED;
  stray 0-byte `src/app/app.cpp` (accidental redirect artifact) also
  removed.

Tests: `test_extrude_refused_on_broken_sketch`
(face_projection_arc_test) — box → sketch on top face → delete body
(flagged) → extrude must throw with the warning; suite runs 10/10.

Gates: full rebuild + **46/46 C++ suites** + tsc clean. Awaiting
in-app verification.

## Round 11 — sketch sluggish + FIX glyphs (2026-09-14)

User: "everything is so sluggish that is almost not usable. I cannot
make a line without waiting few seconds... I had 8K file with
thousands of lines and it was handled without delay" + "the FIX
constraint is stupidly random and makes no sense. I do not want to
see it in the screen."

1. **Sluggishness — root cause FOUND and FIXED (core).** Scratch
   perf test on the live file (projects/part-stefan.json): core
   add_sketch_line = **8.2 ms/line** — the core was never the
   bottleneck. The run emitted **15,972 structured log lines** for
   ~20 commands (~800/command): `intersect_circle_circle` in
   `trim_line_circle_intersections.inc` log_debug'd every pair of
   coincident SUPPORT circles, and the PROFILE face walk
   (`sketch_profile_exact.inc:313` → `sketch_curve_intersections`)
   calls it for every curve pair on EVERY geometry bump. The user's
   108 arrayed arcs are all concentric → ~800 debug lines per
   command → ~800 UI events + store updates per command → UI thread
   jank ("line takes seconds to appear"). Fix: the log is REMOVED
   (the NaN/UB guard stays; silent by design — coincident circles
   are routine). Verified: 0 log lines, 5.3 ms/line (logging itself
   cost ~3 ms/line).
   - UI store already bounded: consecutive-duplicate collapse + 500
     cap in cadCoreStore.addLogEntry — no store change needed.

2. **Constraint glyphs (Fix/H/V) hidden by default (UI).**
   - Config: `viewport.showConstraints` (types.ts + config.json
     default **false** + appConfig merge guard).
   - ViewportPanel render loop sets
     `obj.visible = showConstraintsRef.current` on every
     sketchConstraintObjects sprite each frame (covers rebuilt
     sprites); ref synced from config like showViewportGrid.
   - Bottom mini-toolbar: `GridToggleToolbar` gains an optional
     secondToggle (sketch mode only) — "Show/Hide constraints" with
     a new `ConstraintsMiniIcon` (ViewportOverlays.tsx); threaded
     through ViewportPanelShell → ViewportPanel
     (`onToggleConstraints`). i18n `viewport.showConstraints` /
     `viewport.hideConstraints`.

3. `projects/` directory staged for tracking (user-requested
   "track the projects/").

Gates: full rebuild + **46/46 C++ suites** + tsc clean. Awaiting
in-app verification (draw lines fast again; no FIX glyphs; the
bottom mini-toolbar shows a constraints toggle in sketch mode).

## Round 12 — 24 spoke arcs vanished from the wheel (2026-09-14)

User: "many geometries are missing... they are missing from sketch
now" (CAD screenshot with toolpaths). Timeline pinned by file
timestamps: screenshot 1 (wheel GOOD, 130 arcs) at 20:08; save at
20:57 (damaged, 108 arcs) — BEFORE the round-11 FIX build. User's
account: only drew test lines/arcs far from the wheel between the
two.

Findings (evidence-based):
1. **The 24 missing arcs are all in the wheel's top-left quadrant**
   (spoke arcs, r=67.7/69.2, start angles -60..-180) + 2 test arcs
   were added — clean diff between res/part-stefan.json (130 arcs)
   and projects/part-stefan.json (108 arcs).
2. **Clean deletion signature**: both files have 0 dangling vertex
   refs; the arcs + their 35 vertices were removed together — the
   Delete/marquee path or repeated no-intersection trims, NOT a
   data-corruption cascade (corruption would leave dangling refs).
3. **Repro attempt**: load res/ + add lines/arcs (the user's
   sequence) → arc count grows 130→132, survives save+reload. The
   adds do NOT delete spokes. The damage is not an add-entity bug.
4. The deletion happened during the round-11 log-flood lag (~800
   log events per command, seconds of UI stall) — a marquee+Delete
   could execute with the selection rectangle never rendered
   ("they just disappeared"). The flood is now fixed at the source,
   removing the condition.

Actions:
- **Geometry RESTORED**: scratch tool re-added the 24 arcs via
  `add_sketch_arc(..., "center_start_end")` (three_point
  circumcenter is unstable on nearly-collinear triples — 5/24
  mismatched at 0.5mm; center_start_end restored all 24 exactly,
  verified center/radius/endpoints). Saved to
  `projects/part-stefan-restored.json`: 132 arcs, 41 profiles (26 →
  41 — the missing sectors are back), extrude = 1 body / 650 faces.
- Open question (user suspicion): trim preview artifacts + whether
  trim can over-consume — needs a dedicated investigation round.
  `next_trim_entity_index` (max+1 id scheme) already guards id
  reuse after trims (comment in trim_entity_commands.inc).
- Proposed guard (not implemented): confirm dialog on large
  multi-entity sketch deletes so lag-invisible deletes can't happen.
- Scratch files (scratch_missing_diag / scratch_restore_tool /
  scratch_repro_damage) are marked SCRATCH — remove before commit.

## Round 12b — stale-selection delete guard (2026-09-14)

User: "I deleted the temporary lines or arcs I did. we might be back
to the bug of stale selection." File evidence supports it: the test
LINES were deleted together with the 24 spokes while the 2 test ARCS
survived — one Delete carried a stale selection.

Mechanism: `add_sketch_line` DOES clear the old entity selection
(verified in sketch_basic_entity_commands.inc), so the spokes were in
a marquee selection made DURING the laggy session — the selection
rectangle never rendered (UI stalled on the 800-log/command flood),
the user pressed Delete, and the hotkey path had NO confirmation
dialog at all. The flood is fixed at the source (round 11); this
round closes the remaining hole.

Fix (UI-only, all delete paths now confirm LARGE selections):
- `deleteConfirmations.ts`: `PendingSketchDeleteConfirmation` gains
  `entityCount`; `LARGE_SKETCH_DELETE_THRESHOLD = 5` exported;
  `confirmAndDeleteSketchSelectionFromContext` opens the pending
  dialog when dependents exist OR entityCount ≥ 5.
- `SketchDeleteConfirmationPanel.tsx`: large-selection branch
  (sketchDelete.manyTitle / manyBody i18n).
- `sketchHotkeys.ts`: hotkey delete now calls
  `confirmDeleteSketchSelectionRef` instead of raw
  deleteSketchSelection — `BindSketchHotkeysParams` +
  `handleSketchDeleteKey` threading.
- `ViewportPanel.tsx` + `viewportPanelTypes.ts`: new
  `onConfirmDeleteSketchSelection` prop/ref → bindSketchHotkeys.
- `App.tsx`: passes `() => confirmAndDeleteSketchSelection(undefined)`
  (no snapshot; count from freshest UI state; core resolves the live
  selection on confirm).
- i18n en.json: sketchDelete.manyTitle/manyBody.

Gates: core rebuild + **46/46 C++ suites** + tsc clean. Awaiting
in-app verification (restored file loads with the full wheel; hotkey
Delete on a big marquee asks first; small deletes stay instant).

## Round 13 — workspace mode leaks: sketch/CAM cross-contamination (2026-09-14)

User: (1) "the sketch is not closed but I can get in to CAM or other
operations — should either block or close it by default"; (2) "when
an operation is open in cam like setup or 2D contour and I can go in
sketch and I have the cam panels visible there"; (3) "I just lost the
ability to set/change in cam setup the origin — the square popping
out on the corners" (regression ~2-3 iterations ago).

Root cause — ONE bug explains all three: the workspace switch never
closed the sketch session, and starting a sketch never closed the CAM
context. With a sketch active in the CAM workspace, the pointer-move
handler's sketch branch returns BEFORE the CAM origin-pick branch
(ViewportPanel pointer-move: `if (activeSketchPlaneIdRef.current) …
return;` comes before the originPick/wcsPick/drillPick branch), so
the origin pick's snap square + click capture silently die — the
"lost" origin set/change.

Fix (UI-only, close-by-default):
- `App.tsx` — the `setWorkspaceView` passed to
  `useSlicerWorkspaceActions` now finishes the active sketch first
  when leaving `cad` (CAM/drawing/GRBL/slicer).
- `App.tsx` — new effect on the activeSketchPlaneId null→id
  transition: closes the CAM setup panel (disarms origin/WCS picks),
  closes the GRBL panel, clears the selected CAM operation and the
  profile repick, and switches the workspace back to `cad`.

Gates: tsc clean. Awaiting in-app verification (sketch closes when
entering CAM; CAM panels close + CAD workspace returns when opening a
sketch; origin pick shows the snap square + places the origin with
the sketch closed).

## Round 14 — G-code + extrusion verification (2026-09-14)

User: "the generated g-code is not correct... I think extruding is
also not going to be correct." Verified from projects/untitled-part.nc
(22:41) and the restored file:

1. **G-code is geometrically faithful.** Parsed all 1408 moves with
   I/J arc centers: G2/G3 sweeps match the sketch arcs exactly (an
   early 360−sweep "inversion" was MY parse bug — G2 sweeps are the
   correct short arcs). 50 laser-on loops, all close exactly
   (lead-in from pierce, chain returns to the contour start,
   lead-out). No duplicated bboxes; total cut length 4196mm vs
   sketch entity length 3460mm (1.21× = kerf offset + leads +
   joins — no double-cutting). The op saved in the file is the OLD
   one (stale region, fails generation with kerf self-intersect) —
   the user deleted it and made new ops in the running app; the new
   ops are not yet on disk.
2. **Extrusion is valid but scope-sensitive.** Extruding the PLATE
   region (the rectangle profile) = 1 body, 650 faces, 1 solid,
   **0 free edges** (closed/manifold). Extruding ALL 41 profiles =
   **31 bodies**: the plate + 30 loose small solids (the flexure
   pieces extruded standalone — the "not correct" look). The inner
   regions are holes of the plate region; they should not be
   extruded separately. User workflow: select the plate region (the
   rectangle interior) and extrude THAT. Possible future UX: mark
   hole-content regions so whole-sketch extrude skips them.

Gates: core rebuild + **46/46 C++ suites** + tsc clean.

## Round 15 — laser-op geometry selection UX (2026-09-14)

User: "the 2d laser operation has a buggy selection. In the drop down
menu I have only the sketch to select. there is a second option
'select geometry' or something but chosing that does not 'stick' and
I try to select individual geometries but there is only a visual clue
about the geometrys (no list or numbers of geometries)."

Root cause (all UI layer — the core chain was verified sound):
1. **Dropdown no-op:** `CamLaserCutPanel` scope Dropdown swallowed the
   empty ("Selected profiles") value (`if (value) onSetScope(...)`) —
   and re-picking the current option never fires onChange anyway.
   Choosing it did NOTHING, so the user never entered the armed
   re-pick state where clicks select profiles additively.
2. **Custom scope never sticks:** every captured region attests
   `sketch_feature_id` (cam_profile_reference.cpp
   append_captured_profile), so `laserOperationScopeSketchId` always
   resolves the sketch — even for a custom subset. The dropdown can
   never show "Selected profiles" after Apply.
3. **No numbers:** the counts exist (geometrySummary, repickHint,
   profilePicked/Removed toasts) but the user never reached the armed
   state, so clicks fell to `selectCamSketchFeature` (sketch feature
   highlight only, no count feedback).

Verified working in the code (no core change needed): clicks during
the arm route through three paths — screen-space line pick
(pickInactiveSketchLine), raycast entity hit (selectSketchEntity),
profile-fill hit (selectSketchProfile) — and App gates all three on
camProfilePickArmed → `reportCamProfileSelectionChange` →
`selectSketchProfileByEntity(id, true)` / `selectSketchProfile(id,
true)` — core toggles additive (profile_selection_commands.inc).
Arcs are covered (profile_owns_entity scans arcs; the raycaster
entity branch is unfiltered after the profile pick).

Fix (UI-only):
- `CamFloatingPanels.tsx` — `customScopeOperationIds` state +
  markCustomScope/clearCustomScope threaded into
  `buildOperationPanel` (it is a separate function scope, not a
  component). Marked on laser Apply (empty-regions update recaptures
  from the live selection), cleared on onSetScope.
- `CamLaserCutPanel.tsx` — new prop `customProfileScope`; dropdown
  value holds "" while armed or custom-scoped; onChange: value →
  onSetScope, empty → onStartRepick (arms the viewport pick);
  `scopeCustomNote` hint under the dropdown when a custom subset is
  active.
- `en.json` — `cam.laserCut.scopeCustomNote`.

Gates: tsc clean.

## Round 16 — Apply-flow fixes + persisted geometry_scope (2026-09-14)

User tested Round 15: "when I chose 'profiles' it stais now and i can
select profiles and they are liste but the old batch is not deleted
and no mater what I select the preview and generate does not change
nothing and the old full sketch path stais".

Root causes found:
1. **Silent apply failure.** `sendCoreCommand` is fire-and-forget —
   core errors (NO_PROFILE_SELECTION) never reject, so the old
   fire-and-forget Apply (empty regions → core reads its LIVE
   selection) marked "Selected profiles" and disarmed even when the
   core refused the capture → dropdown said profiles, whole-sketch
   regions stayed, path unchanged.
2. **Generate/Preview while armed used the STORED regions**, not the
   live picks — picking then Generate regenerated the old path.

Fixes (UI + one core payload field):
- **`selected_profile_ids` on cam_operation_update** (core
  cam_commands.inc): the Apply now rides the explicit ids — the
  capture no longer depends on the live document selection.
- **`camOperationApplySelection`** (useCadCore): awaited
  (`sendCoreCommandAwaited`); an `error` response rejects → visible
  "action error: …" instead of a silent no-op.
- **Shared `applyRepickSelection`** in buildOperationPanel (laser +
  contour + engrave): no picks → friendly message, op untouched;
  success → "Applied N profile(s)" + disarm. **Generate/Preview while
  armed commit the live selection first** (all three panels).
- **Persisted `geometry_scope`** on CamOperation ("sketch" |
  "selected", default "sketch"): cam_types.h + payload
  serialize/parse (absent → "sketch" for old files); set_scope sets
  "sketch"; create sets selected/sketch by capture mode; the update
  re-select gesture sets "selected"; cam_operation_set_generated
  preserves the stored value. TS CamOperation.geometry_scope
  (optional on create payload); panel derives `customProfileScope`
  from the field — the Round-15 session-state flag is REMOVED (core
  field is the single source of truth).
- en.json: applyRepickNoSelection, appliedProfiles.

Tests: cam_commands_test +1 (geometry_scope payload round-trip,
absent-field default, unknown-value passthrough; set_scope asserts
"sketch"), cam_save_load_test laser op carries "selected" + compared.
**46/46 suites pass**; tsc clean; core rebuilt.

Awaiting in-app verification: pick profiles → Apply (message + path
changes) AND pick → Generate directly (commits + regenerates); zero
picks → clear message, old regions intact; Ctrl+S → reload → dropdown
still shows "Selected profiles" for the custom op.

## Round 17 — scope UI split: sketch dropdown + cut-geometry dropdown (2026-09-15)

User: "now the profile selection works but if I generate another 2d
operation it says in the drop down 'not sketch selected'. I need to
select the sketch because is the only option and then I get also the
option for selected geometry. Probably is save to separate it: one
drop down selecting which sketch and another drop down or check box
like Face, Wholw sketch, geometries etc."

The single scope dropdown overloaded three states into one control
(empty = "No sketch selected" OR "Selected profiles" depending on the
op, AND choosing empty armed the re-pick). Split into two dropdowns
in all three panels (laser/contour/engrave):

1. **Reference sketch** — sketches only; empty = "No sketch
   selected"; picking one = whole-sketch capture (unchanged).
2. **Cut geometry** — "Whole sketch" | "Selected profiles"; disabled
   until a sketch is chosen; value from the persisted geometry_scope
   (armed re-pick reads "selected"). "Selected profiles" arms the
   viewport re-pick — this also fixes the round-15 no-op bug still
   present in the contour/engrave dropdowns (they never got the
   round-15 onChange fix).

Contour's Face input stays its own control (unchanged flow). New
customProfileScope prop on contour/engrave panels, fed from
`operation.geometry_scope === "selected"`. en.json: scopeModeLabel /
scopeModeNoSketch / scopeModeSketch / scopeModeSelected per
namespace; scopeCustomNote copy updated. tsc clean; UI-only change.

User also confirmed round-16 picking works in-app. Still pending:
Generate/Apply behavior in the new split UI, Ctrl+S reload persistence
check, and the Round-17 selection-semantics task (next-session item 0).

## Round 18 — WCS tab restored for sheet machines (2026-09-15)

User: "changing in setup to laser removes the wcs tab from laser. It
is available only in milling and it is strange." Verified: the WCS
tab was hidden for laser/plasma by design (CamSetupPanel
isSheetMachine — "the WCS is the sheet origin and there is no
model-body reference to pick"), BUT nothing else exposed the origin
for laser: the workspace origin pick wrote ONLY stock.origin
(App.tsx placeCamOriginFromPick), while the g-code export offsets by
setup.wcs_origin.position (cam_export.cpp) — which stayed 0,0,0 for
laser. The picked origin never reached the program.

Fix (UI-only):
- CamSetupPanel: WCS tab renders for ALL machine types. Sheet
  variant: "Sheet origin" bed-pick button (reuses onPickOrigin /
  originPickArmed) + X/Y/Z fields bound to wcsOrigin + explanatory
  note; face-anchor/orientation/safety/retract stay mill-only. The
  pickedOrigin effect mirrors the pick into wcsOrigin (+dirty) for
  sheet machines; the machine-tab fallback render for the wcs tab
  (old workaround) is removed.
- App.tsx placeCamOriginFromPick: for laser/plasma setups the pick
  ALSO writes wcs_origin {anchor: "point", position} — so workspace
  picks (not just the panel) set the laser program origin.
- en.json: cam.setup.wcsSheetAnchor + wcsSheetNote.

Gates: tsc clean. Awaiting in-app verification: laser setup → WCS tab
exists; pick a corner → X/Y/Z show it; export → coordinates are
relative to the picked origin; milling WCS tab unchanged
(face-anchor).

## Round 19 — g-code verification: geometry correct, two real defects (2026-09-15)

User: "check if all the geometries are cutted correct. If it is
correct cutted definitly the preview is wrong" (screenshot of the
toolpath preview). Historical: projected-geometry cuts destroyed the
machine (sharp angles, short arcs, short lines) while the preview
looked perfect.

Parsed projects/untitled-part.nc (01:03 export, whole-sketch 2D Cut,
1567 lines) with a true-geometry parser (arc lengths from I/J centers
and sweeps, closure vs pierce):

1. **All 50 geometries ARE cut, correctly**: 24 spokes (2 variants,
   59.4/65.7mm, radii 29.07/30.93/42.08/67.8/69.1), 11 outer-ring
   pieces (79.4mm, r 43.93/55.08), 9 tessellated mid-ring pieces
   (78-79mm), 1 hub loop (313mm), 4 corner circles (full-circle
   arcs r 2.172 — kerf INSIDE, correct hole semantics), 1 plate
   outline (803.6mm, r 0.075 corner rounds, 2mm lead). Every contour
   closes; the 4.0mm "closure" on spoke loops = the 2+2mm lead-in/
   out ramp (normal). Total 4268mm. No double cuts.
2. **Defect A — 279 sub-0.05mm moves (machine-killers, the user's
   historical complaint, still present)**: kerf-corner rounding
   (r 0.075 = kerf/2) at every near-collinear vertex of the
   tessellated ring pieces produces micro-arcs (sweep 0.3-1.7°,
   length 0.0004-0.02mm). Task: generator-side threshold — skip
   corner-rounding when the corner angle is below ~10-15° (a sharp
   near-collinear vertex is harmless; a micro-arc stalls GRBL). Needs
   a regression test asserting no move < 0.05mm.
3. **Defect B — the preview draws the 50 G0 TRAVEL moves as
   full-intensity cut lines** (vision analysis of the screenshot:
   "dense spiderweb-like network of red lines crisscrossing the
   central void", "long straight red lines from the workspace
   corners"). The g-code travels are correct (beam off) — the PREVIEW
   is what lies. Task: render rapid/travel moves distinctly
   (dashed/dimmed, or a toggle) so the cut path reads cleanly.
4. User also: stock-origin fields in the Stock tab and the new sheet
   WCS tab are conceptually the same for sheet machines — consider
   consolidating later.

All recorded as next-step tasks; nothing committed.

## Round 21 — CAM → CAD transition cleanup (2026-09-15)

User: "going back from cam to cad leave all the cam panels open like
setup or 2d if they were not closed and I keep seeing the cam path
and I cannot extrude... the gcode path still remaining visible in
cad. that is a mistake also" + "extrusion also does not work at least
not in preview and has also all the stupid dots visible with missing
parts from the geometry."

The CAM → CAD direction of the workspace leak (round 13 fixed the
sketch→CAM direction): armed CAM picks, panels, and the toolpath all
survived the switch. The origin-pick snap dots kept rendering AND
swallowed pointer clicks (blocking extrude profile selection), the
setup/operation panels overlaid the viewport, and the generated path
stayed drawn over the model.

Fix (UI-only):
- `viewportPanelTypes.ts` + `ViewportPanel.tsx` + `sceneSync.ts` —
  new `showCamToolpath` gate: the toolpath lines only render in the
  CAM workspace (the stock box already had `showStock &&
  workspaceView === "cam"`).
- `App.tsx` — a workspace-transition effect (CAM → CAD): closes the
  setup panel (disarming origin/wcs picks + clearing pickedOrigin),
  closes the GRBL panel, clears the selected operation, disarms the
  profile re-pick (finishCamProfileRepick when armed — also clears
  the leftover selection and re-hides the auto-shown sketch), and
  disarms pocket/contour/drill picks.

Gates: tsc clean. Awaiting in-app verification: CAM → CAD leaves no
panels, no dots, no path; extrude preview works immediately; stock
box/WCS marker hidden in CAD; CAM re-entry restores the path.

## Round 22 — exact hole edges end-to-end + slot cap fix (2026-09-15)

User: "Let's start with that... make that work with my sketch" — the
native sketch extruded polygonal surfaces and generated polygonal
holes, while the projected-body sketch worked. Root cause: profile
inner loops (holes) were stored ONLY as chord samples; non-circle
holes were cut/extruded polygonally. Now exact per-hole boundary
edges flow from the detector to the extrude wire builder and the
laser generator.

1. **Detector → data (`sketch_profile_exact.inc` + types):**
   `SketchProfileRegion::inner_loop_edges` — one exact
   `ProfileBoundaryEdge` list per `inner_loops` entry, in the hole's
   walk order; emitted by the shared `build_loop_edges` lambda for
   outer + every hole. Empty for legacy profiles (sampled fallback).
2. **Document round-trip:** sketch-profile payload and extrude
   parameters both serialize/parse `inner_loop_edges` (parser lambda
   `parse_boundary_edge` shared by boundary + per-hole lists).
3. **Extrude (`sketch_wire_extrude.inc`):** `make_wire_extrude_shape`
   builds hole wires from the exact edges
   (`make_wire_from_boundary_edges` — the generalized exact wire
   builder) when present; falls back to `make_profile_wire` (legacy).
   `make_extrude_parameters_for_profile(s)` + preserve helper carry
   the field; `wrap_with_additional_profiles` clears it for
   additional profiles (their holes keep the sampled path).
4. **Laser (`laser_generate.cpp` + cam_planning):** non-circle holes
   cut from `inner_loop_edges` (exact line/arc base segments) instead
   of the chord sample; new vector overload of
   `build_base_segments_from_edges`. Circle holes keep the
   circle_holes descriptor path.
5. **REAL BUG FOUND BY THE REGRESSION TEST — slot left cap swept the
   wrong half.** `slot_expansion.inc` stored the left cap as
   `ccw=false` (tl→bl): the sweep +90°→−90° passes through 0° — the
   EAST bulge through the slot interior (verified: sampled hole
   points went through (8,10) instead of (4,10)). UI + core agree on
   the convention, so slots were drawn wrong everywhere. Fix:
   `ccw=true` (sweep +90°→+270°, west bulge). Not the user's current
   sketch (0 slots in part-stefan.json) but a real latent bug.
6. **Tests:** sketch_profile_test trimmed-circle hole asserts
   `inner_loop_edges` = one exact full-circle edge (id/center/radius
   pinned); cam_generators_test **Test 67** — slot hole: sampled loop
   must pass through (4,10) (west cap pin) AND the generated toolpath
   must contain G2/G3 cap arcs (r ≈ 1.9 = 2 − kerf/2; kerf corner
   arcs r=0.1 excluded by band). Test 67 failed until BOTH the
   inner_loop_edges flow and the slot-cap fix landed.

Gates: `pnpm core:build` (ALL_BUILD — all test exes relinked) +
**46/46 suites** (incl. Test 67 PASS). No TS changes (tsc not
re-run). Awaiting in-app verification: extrude the user's plate
region → holes smooth/exact (no polygonal prisms); laser 2D cut →
hole contours as true arcs; slots drawn as proper rounded rects.

## Round 23 — extrusion of the exact-arc sketch FIXED (2026-09-15)

User (furious): the native sketch (4-6 lines + 108 arcs + 4 circles;
plate = 4-line outer + 22 holes) does NOT extrude — invalid body, 20
free edges, missing surfaces — while the projected polyline sketch
does. "why extrusion does not work?... it is not water tight."
Evidence-driven diagnosis with a scratch test loading
projects/part-stefan.json and building the plate face hole-by-hole
through the exact path (scratch removed after; see below).

Root causes — ALL in `make_wire_from_boundary_edges`
(sketch_wire_extrude.inc), each found and verified incrementally
(chain: holes 0-11 valid, hole 12 invalid even on a fresh face):

1. **Wrong-arc fallback.** The arc-sense disambiguation's midpoint
   tolerance `kMidTol = 1e-4 mm` was far below the ~0.0013-0.0017 mm
   midpoint mismatch caused by walk nodes carrying ~0.006 mm
   trim-engine error off the analytic circles. Correct short arcs
   were REJECTED and the fallback built the MAJOR arc → hole wire
   bow-tie → invalid face. Fix: `kMidTol = 0.5` mm (the wrong arc is
   tens of mm off — two orders of magnitude apart), comment updated.
2. **Edge tolerance never widened by the vertex snap.** The snap pass
   moves shared-joint vertices to the walk nodes (fixing the ~0.006 mm
   per-circle projection split) and widens VERTEX tolerance — but the
   EDGE tolerance stayed at ~1e-7. The face-level curve-on-surface
   check measures the snapped vertex against the edge's curve with
   the EDGE tolerance → every face with a snapped vertex = invalid,
   even though the wire itself is closed, valid, correctly oriented
   (proved: wire analyzer valid, BRepTools_WireExplorer CW, both
   as-is/reversed/SameParameter face variants invalid, topo-only
   check valid, geom check invalid — then widening edge tolerances to
   0.01 made the face VALID). Fix: the snap pass now also does
   `UpdateEdge(cur, max(edge_tol, best + 1e-4))`.

Verification (scratch, then removed):
- All 22 holes valid incrementally → final face VALID → prism VALID.
- Prism: 75 faces, 2 free edges = the circle-hole wall SEAM lines
  (GeomAbs_Line, refs=1 — normal OCCT cylinder seams; the original
  failure had 20 free edges from missing faces).
- `pnpm core:build` (ALL_BUILD) + **46/46 suites PASS**.
- Scratch `tests/scratch_partstefan_extrude_diag.cpp` + CMake entry
  REMOVED (required cleanup). No debug probes remain.

NOTE: the final copy of build/cad_core.exe FAILED (Permission denied)
because the user's running app holds the old core — the app must be
restarted to pick up the fix. Awaiting in-app verification: extrude
the plate region → one smooth watertight body, exact-arc hole walls.

## Round 24 — exact-arc surfaces end-to-end + CAM pick semantics (2026-09-15)

User (furious): "the core was OK as I am always doing pnpm core:rebuild
&& pnpm dev" — the app runs the CURRENT core, so the remaining
failures are real. "if I can select one surface at all it will be
polygons not arcs. The gcode works only if automatically detects the
whole sketch. If I want to do separate profiles I cannot select the
areas that I want."

Evidence (scratch diag on projects/part-stefan-restored.json, removed
after): detection = 41 regions ✓, plate extrude = healthy solid ✓
(core-side was fine), BUT `viewport_state.sketch_profiles[]` shipped
only the 48-point chord samples — the exact `boundary_edges` never
left the core, so every UI surface fill was a polygon. Whole-sketch
gcode was correct because it cuts the plate's EXACT hole edges; a
SELECTED spoke profile fell back to its chord sample. CAM outline
clicks toggled EVERY region sharing the outline (a spoke arc is also
a plate-hole edge) — the plate jumped in/out of the selection with
every click.

Fixes:
1. **Exact edges flow to the UI (core + TS).**
   - `PolygonSketchProfile` + `ViewportSketchProfilePrimitive` gain
     `boundary_edges` / `inner_loop_edges`; populated in
     detect_sketch_profiles + the profile primitive makers; serialized
     in `viewport_to_payload_sketch_primitives.inc` (same edge shape as
     the document payload).
   - TS: zod schemas (viewportStateSchema + documentStateSchema), types
     (viewport.ts ProfileBoundaryEdge, scene.ts ProfileBoundaryEdgeScene,
     geometry/sketch.ts), viewportScene.ts maps both scene makers.
   - Rendering: `sampleBoundaryEdges` (viewportScene.ts) resamples the
     exact line/arc edges at a 0.005mm sagitta bound;
     `exactProfileContour` + extended `smoothProfileHoleLoop` feed the
     fill mesh, the hover/selected edge loop, the display-hole
     contours, and the analytic pick fallback (sketchObjects.ts,
     sketchProfilePicking.ts). Legacy chord fallback everywhere.
2. **CAM outline click = smallest owning region.** Core
   `select_sketch_profile_by_entity` gains `smallest_only` (area
   ordering: πr² for circle regions, shoelace on sampled points
   otherwise); the CAM re-pick call sites pass it (App.tsx); CAD-mode
   behavior unchanged.
3. **Generator micro-arc machine-killer (round-19 Defect A) FIXED.**
   `offset_closed_loop` round-join mode: corners below a 10° turn
   (tessellated chord junctions) snap the offset ends instead of
   emitting a sliver join arc (GRBL stalls on sub-0.05mm arcs; the
   user's historical machine damage). Deviation ≤ d·tan(θ/2) ≈ 7µm at
   the threshold. Test 4 expectation updated (dent corners now snap).

Tests (all fail-before verified):
- `cad_core_selection_test`:
  `test_shared_boundary_click_smallest_only` — rectangle + divider at
  y=15 → default selects both regions, smallest_only selects the
  40×5 top region only.
- `face_projection_arc_test`:
  `test_viewport_profiles_carry_exact_boundary_edges` — rounded-rect
  profile primitive carries 4 line + 4 arc edges with radius/sense.
- `cam2d_test` Test 13 `test_no_micro_joins_on_near_collinear_corners`
  — 2° corners with d=0.075 produce no segment < 0.05mm (fails with
  the threshold disabled).
- Docs: wiki/AI-CAD-Command-Language.md + wiki/IPC-Protocol.md.

Gates: full rebuild + **46/46 suites** + tsc clean. Scratch
partstefan_profile_diag removed. Awaiting in-app verification:
selected surfaces render as smooth arc fills (not polygons), CAM
re-pick outline clicks select only the visible region, laser gcode
for the tessellated sketch has no sub-0.05mm moves.

## Round 25 — multi-profile extrude: cancel/OK failure chain (2026-09-15)

User: "Still not working. I try the extrusion and initially 'wire'
but incomplete and after adding some more surfaces all become
polygons. I try to cancel the operation and I cannot. Finally I press
OK and application crash" — log: repeated "Nothing to undo" then
"Feature not found: feature-18".

Evidence: scratch replay of the user's exact command sequence (load
part-stefan-restored.json → select plate → extrude_profiles automatic
→ additive-select 3 arc-bounded spokes → update_extrude_profiles) is
CORE-HEALTHY: status healthy, 3 additional profiles with exact
boundary edges, viewport 65 solid faces / 0 polygon_extrudes / 1
body; undo works. The failures are UI-state failures:

1. **Cancel never closed the panel.** `undoUntilExtrudePreviewRemoved`
   hammered undo (20×) while `awaitDocumentChange` (4s timeout,
   REJECTS on no event) ran inside `cancelActiveTool` — the rejection
   aborted the cancel chain, so `setExtrudeAction(null)` never ran.
   Fixes:
   - `extrudeFeatureActions.ts` — loop capped at 10; per-attempt
     `awaitDocumentChange(..., 1500)`; EARLY RETURN when the undo did
     not remove the preview (each failed undo emits no document
     event; retrying cannot help).
   - `toolCancellation.ts` — `cancelActiveToolFromContext` wraps each
     handler in try/catch (a failing handler can never abort cancel;
     message via `addMessage`, no console.log per CLAUDE.md);
     `cancelExtrudeTool` clears the panel in a `finally` block —
     the panel ALWAYS closes on Escape, even when the undo path
     failed (a failed undo already left the document untouched).
2. **"Feature not found: feature-18" storm.** The active preview
   panel kept issuing updates for feature ids that no longer exist
   after an undo race. Fix: `ActiveExtrudePreview.tsx`
   `updateExtrudeFeatures` now reads the FRESHEST document from the
   store and silently skips ids absent from `feature_history`.
3. **Polygon fallback invisible.** `wrap_with_additional_profiles`
   logged the wire-path failure at debug (hidden by default) — a
   fallback to polygon prisms changes the extruded geometry and must
   be visible. Now `log_warn` ("Additional profile wire path failed
   — falling back to polygon") so the Logs panel shows it during the
   retest.

Gates: tsc clean + `pnpm core:rebuild` (0 compile errors — only the
final copy of build/cad_core.exe FAILED: Permission denied because
the user's running app (PID 18416) locks it; compile + all test exes
succeeded) + **46/46 suites PASS**. Scratch
scratch_multiprofile_diag.cpp + CMake entry REMOVED.

Retest (user): CLOSE the running app, re-run `pnpm core:build` (the
copy step completes now), `pnpm dev`, then: extrude plate → add
spoke surfaces → if anything turns polygonal the Logs panel now
shows the warn with the reason; Escape MUST close the panel every
time; OK must not crash; no "Feature not found" spam. If polygons
persist, Ctrl+S so the live state can be inspected (the disk file
may lag the in-app sketch).

## Round 26 — gcode double-cut + kerf-skip analysis (2026-09-15)

User: "for gcode I keep getting this: A profile contour was skipped
... self-intersects after the kerf offset"; "I have a feeling that is
cutting 2 times as I have lead in and out both sides of surfaces."
Saved: untitled-part.nc (11:00) + part-stefan-restored.json (11:03).
The screenshot cannot be viewed in this session (harness returns
"unsupported image") — the extrude was verified from the saved part
instead: feature-20 healthy, plate = 4 line edges + 14 exact holes
(4 circles + 10 ring pieces), no polygons. NOTE: the user's running
core predates the session rebuild (copy step blocked by the running
app) — regenerate after the restart.

VERIFIED (core replay via generate_operation_toolpath on the saved
part reproduces the exported gcode exactly: 4 + 56 laser loops):

1. **Double cuts — the user's feeling is CORRECT.** Op cam-op-3
   (whole sketch) cuts 16 contours twice: the spokes/ring pieces are
   captured as STANDALONE regions AND cut again as the hub's/plate's
   HOLE loops. The generate-time detector found them and only
   WARNED: "16 selected profile(s) duplicate holes of other regions —
   they may be cut twice" (in the user's Logs panel). The
   capture-time dedupe (cam_profile_reference.cpp hole_signature /
   matches_hole: centroid + sqrt(area/π) vs mean point radius) fails
   for non-circular contours — elongated spoke shapes exceed the
   0.05 + 0.02·r tolerance, so NOTHING was deduped except the 4
   corner circles (41 − 4 = 37 regions). Plus the 4 corner circles
   are cut twice ACROSS ops (cam-op-2 selected circles + cam-op-3
   plate circle holes).
2. **Kerf skips are REAL.** cam-op-3: 3 profile contours + 16 hole
   contours SKIPPED with the self-intersection error (0.075mm
   offset). The 3 profiles = 2 three-arc spoke regions + the 5-arc
   ring piece — genuinely narrow flexure features whose offset
   collapses. Skipped contours are simply NOT CUT (missing pieces in
   the part).
3. **Leads are by design**: every loop has a 2mm arc lead-in + 2mm
   arc lead-out (pierce on the scrap side). The "lead on both sides"
   impression = the double cuts (2× leads per surface).
4. **The hub cut is CORRECT** — the hub's r=44 334° arc is emitted
   as a true major arc (G3 with correct I/J); my initial "minor arc"
   alarm was a Python parser artifact (chord 2r·sin(θ/2) is
   identical for θ and 2π−θ). offset_arc_sweep and the viewport
   linearizer both handle >π sweeps correctly.
5. Anomaly for follow-up: the plate's circle holes were cut at
   r EXACT (2.247, no kerf) while the same circles as standalone
   regions were cut at r+kerf/2 (2.322). The CURRENT source offsets
   circle holes (2.172 or 2.322 depending on the path) — the
   running core lags the source; re-verify after the restart.

PROPOSED FIXES (next session, core cam):
- Dedupe at generate time: the duplicate detector
  (laser_generate.cpp ~627) should REMOVE the duplicate group
  (prefer the standalone cut, drop the hole-loop copy) instead of
  only warning — exact-contour comparison (boundary edge arc sets),
  not centroid/radius.
- Degrade instead of skip: when the kerf offset self-intersects,
  fall back to cutting the centerline (offset 0) with a warning, so
  narrow features still get cut (currently they vanish from the
  part).
- Capture-time dedupe: replace hole_signature/matches_hole with an
  exact per-edge match for non-circular contours.
- Regression tests per CLAUDE.md (cam_generators_test): narrow
  feature falls back to centerline (not skipped); duplicate
  hole/standalone pair emits ONE loop.
- User-side check: the 2 skipped spoke regions + the 5-arc ring in
  the sketch are narrow (< ~2×kerf somewhere) — enlarging them
  avoids the skip entirely.
- The vision screenshot could not be viewed ("[Unsupported Image]"
  from the harness on a valid PNG) — extrude state verified from
  the saved part instead.

## Round 27 — kerf=0 still skips: the offset machinery, not the kerf (2026-09-15)

User: "I put the kerf =0 which suppose to cut on the line but still
have this alarms"; "3 skipped features are genuinely narrow in your
sketch but how to know which one is?"; requested: preview should
detect issues, kerf used in min-radius checks + exposed to the
operator, dedupe should offer the operator a choice, an "Analyze"
function with progress that stops per issue (batchable for
thousands-of-lines projections). Also: "for the angle it keeps
complaining about 90deg and says the closest values are 76 and 92" —
message NOT FOUND in the UI or core; needs the exact text/field from
the user.

VERIFIED (core replay with kerf forced to 0 on the saved part):
- **The saved whole-sketch op ALREADY has kerf=0.00** (the user's
  setting saved correctly), and the generator STILL skips the SAME
  16 contours (3 profile + 13 hole) at zero offset. The warning
  message "self-intersects after the kerf offset — the feature is
  narrower than the kerf width" is therefore MISLEADING at kerf=0:
  a zero-offset contour cannot be narrower than a zero kerf.
- Root-cause hypothesis: at d=0 the round-join path in
  offset_closed_loop still emits zero-radius join arcs at arc-arc
  corners with gaps > 1e-9 (trim-engine error), and
  sample_offset_loop turns a 0-radius arc into a single point at
  the vertex (radius 0 → toleranceRatio inf→1, sweep 0) — a spike
  in the sampled loop → false self-intersection → skip. Fix: when
  kerf==0 or kerf_side=="none", bypass the offset machinery
  entirely (planned loop = base segments, gap-snap only, no
  self-intersection gate), and reword the warn to name the contour.
- The 3 skipped PROFILES identified (the pieces that will be MISSING
  from the cut): two 3-arc spokes at sketch coords (−33.0, 42.0) and
  (−44.6, 73.8) — ids profile-poly-arc-44-arc-46-arc-59-… and
  profile-poly-arc-76-arc-77-arc-85-… — plus the 5-arc ring piece at
  (−57.6, 3.0), id profile-poly-arc-2-arc-25-arc-26-arc-30-… (the one
  with the tiny 2.4mm hole). Their boundaries do NOT self-intersect
  at offset 0 (Python exact check, 240 pts/edge) — confirming the
  false positive is in the generator's offset/sampling path.
- The double-cut 16 (round 26) are acknowledged user-caused for the
  4 circles (two overlapping ops) — but the 16 spoke/ring doubles
  are generator-side (whole-sketch capture + hole cuts).
- **Extrude verified from the saved part**: build_viewport_state →
  bodies=1, solid_faces=50, polygon_extrudes=0 — the plate + 14
  exact-arc holes compiles to one valid solid, no polygon fallback.
- Extrude feature-20: boundary 4 line edges + 14 inner_loop_edges
  (4 circles + 10 four-arc rings), healthy, new_body depth 20.

NEXT ROUND PLAN (CAM diagnostics UX — needs user sign-off before
coding; CLAUDE.md workflow):
1. kerf=0 / kerf_side "none" → bypass offset entirely (fixes the
   false skips; regression test: the 3 skipped regions generate at
   kerf 0).
2. NAME the skipped contour in the warning (attestation center +
   kind, or a profile label) so "which one" is answerable; same for
   the duplicate warning.
3. Preview pass must surface the same diagnostics (warnings shown on
   Preview, not only Generate) + highlight the affected contours in
   the viewport.
4. Kerf-aware minimum-radius check: min feature radius ≥ kerf/2
   (laser/plasma); expose the kerf value to the operator.
5. Dedupe with operator choice: keep hole version / standalone /
   both — per pair or bulk ("apply to all").
6. "Analyze" flow: progress-driven pass stopping per issue with
   accept/ignore decisions, bulk-apply for projection-heavy
   sketches (thousands of lines) — design as a panel, not a modal
   storm.
7. Locate the 90°/"76 and 92" complaint (need the exact message).
   NEW: user says the refusal appears as a FLOATING WINDOW on
   Generate in the 2D Cut panel — the panel's debounced param edit
   triggers a live onPreview generation and every core error
   surfaces a toast, so the "refuse" = the running core rejecting a
   live edit. NOT reproducible on the saved part with the CURRENT
   source (generate ok=1) — the message must come from the stale
   running core (no "closest/nearest/76/92" strings exist anywhere
   in the current core or UI). After the app restart: if the 90°
   refusal persists, the user saves + pastes the exact message (the
   76/92 numbers are computed from the live geometry).
8. NEW USER REQUEST: "option to skip the kerf" — laser can work
   without piercing and kerf on some materials, just more passes.
   kerf_side "none" + kerf_width 0 exist as parameters; the Round-27
   offset-bypass fix makes them actually work. ADD: a pierce-less
   mode (laser on at the contour start, no dwell/leads) to pair
   with it. Recorded for the CAM diagnostics round.
9. Round 25/26 leftovers: regenerate after app restart (running
   core still predates the session rebuild).

## User-reported problems (res/part-stefan.json — mesh→body face
projection, 910 projected lines, 55 profiles; the projected outline is
being replaced with simplified geometry, then deleted)

### 1 — "Surface detection" consumed clicks; inner geometry unselectable

- Root cause A (hover): Fusion highlights nothing on hover — surface
  detection belongs to the click.
- Root cause B (click): entity picks took `intersectObjects(...)[0]`.
  Three.js sorts line hits by along-ray t, NOT by distance to the
  click. Coplanar sketch geometry (head-on view) makes every t equal,
  so the stable sort keeps array order and the outer loop's line
  (emitted first by the projection) won over the inner geometry the
  user clicked; clicks that missed every line fell through to the
  profile pick.
- Root cause C (drag): marquee selection only started on empty space
  (`!hit`). Click-drag beginning on a profile or entity did nothing —
  in Fusion any click-drag is a marquee.

**Changes (UI only):**
- `sceneTargetPicking.ts` — new `nearestEntityIntersection()` helper:
  picks the hit with the smallest perpendicular distance
  (`raycaster.ray.distanceToPoint(hit.point)` — three sets `hit.point`
  on the segment). Used in both `pickActiveSketchTarget` entity
  branches and both inactive-scene entity picks.
- `pointerMoveHover.ts` — `applySelectToolHover` RESTORED the profile
  (surface) hover in round 3 (see below): the highlight is needed to
  make the click target visible, otherwise Delete invisibly targets
  the surface boundary.
- `selectPointerDown.ts` — marquee drag now also starts on
  `sketch_profile` / `sketch_entity` / `sketch_point` hits (projected
  vertices are fixed, so drags from them can't be endpoint moves); a
  plain click still falls through to the pointer-up click selection.

### 2 — Deleting projected geometry flagged the sketch "link deleted"

User rejected auto-unlink-on-delete (some projections must stay
linked; unlink would silently change projected styling). Agreed
solution: **keep the live link + the flag on partial delete**, and add
an explicit heal — right-click on sketch geometry →
**"Remove projections"** (deletes ALL projected entities — the user
covers the projection with own geometry and wants the small projected
arcs/lines gone in one shot) and **"Unlink projections"** (keeps
entities, drops only the live links).

**Changes (core):**
- NEW command `remove_sketch_projections { feature_id, keep_geometry }`:
  - `keep_geometry=false` ("Remove"): collects every generated id from
    the projection records, then reuses `delete_sketch_selection`
    (temporarily points active-sketch at the feature, restores after)
    so all cleanup rules apply (fillets/slots/texts, dimensions,
    constraints, anchors, record pruning). Clears `projected_sources`.
  - `keep_geometry=true` ("Unlink"): clears the records +
    `projected_sources`, refreshes derived state, then clears
    `is_projected` + source fields on all vertices (plain styling).
  - Both clear the dependency_broken alarm via the walker on the next
    bump.
  - Files: `project_face_commands.inc` (impl),
    `document_manager_projection_parameter_commands.inc` (decl),
    `sketch_create_projection_command_handlers.inc` (app dispatch),
    `commands.schema.json` (enum). Note: the app side had no
    `read_bool` reader — added to `app/impl/command_reader_basic_helpers.inc`
    (the protocol-side `json_helpers.inc` read_bool is only visible
    inside serialization.cpp).
- `sketch_delete_selection_commands.inc` — restored the original
  per-id pruning (record dropped when empty; partial delete keeps the
  link and may flag — accepted).
- Docs: `wiki/IPC-Protocol.md` + `wiki/AI-CAD-Command-Language.md`
  updated.

**Changes (UI):**
- `types/ipc.ts` `RemoveSketchProjectionsCommand`; `ipcProtocol.ts`
  builder; `useCadCore.ts` `removeSketchProjections(featureId,
  keepGeometry)`; `aiCommandPayloadSchemas.ts` + `aiCadPrompt.ts`.
- Right-click menu: `ViewportContextMenu.tsx` two entries
  ("Remove projections" / "Unlink projections", shown only when the
  active sketch has projections) wired through
  `viewportContextMenuActions.ts` → `ViewportPanelShell.tsx` →
  `ViewportPanel.tsx` (`removeSketchProjectionsRef` +
  `showSketchProjectionActions`) → `App.tsx` (handler resolves the
  active sketch id; visibility from `sketch_parameters.projections`).
- i18n: `sketch.removeProjections` / `sketch.unlinkProjections` in
  en.json (other locales fall back to English).

**Tests (`face_projection_arc_test.cpp`):**
- `ProjectionHealFixture` — rounded-rect extrude, top-face sketch,
  projected face (4 lines + 4 arcs) + one hand-drawn line.
- `test_remove_projections_deletes_projected_geometry` — remove mode:
  records gone, projected lines+arcs gone, hand-drawn line survives,
  no alarm.
- `test_unlink_projections_keeps_geometry_and_clears_alarm` — partial
  delete flags the sketch (pinned as accepted), unlink mode: records
  gone, entities stay, vertex styling cleared, alarm cleared.
---
# Active task: Laser machine bring-up — FluidNC board swap + first cut (2026-09-13)

> **Branch:** `cam/laser-testing` (checked out; pushes to origin with this update)
> **Previous sprint (GRBL transport, PR #80) is merged — this file now tracks the live-machine work.**
> **2026-09-13 (this machine): connection-loss investigation COMPLETE — root
> cause found and fixed in `gcode_sender.rs` + workspace; see "Root cause" below.
> UNCOMMITTED on `cam/laser-testing`; pending user in-app verification.**
> **2026-09-13 round 2 (this machine): GRBL workspace polish + gcode generation
> work — orientation cube consolidated, burned-color cut progress, big STOP
> button, laser cut from body faces with contour cleanup. All 46 core suites
> green + tsc clean. UNCOMMITTED; pending user verification on the machine.**
> **2026-09-13 round 3 (this machine): Douglas-Peucker base-loop
> simplification (0.03 mm deviation) wired into plan_loop; join-snap
> threshold raised 5° → 10°; Test 15 added, Tests 4/8d/14 re-pinned.
> All 46 core suites green. UNCOMMITTED; pending user verification on
> the machine. IN PARALLEL: user is flashing FluidNC 4.1.0 (Timed-engine
> fixes) — board config must be re-uploaded as `/config.yaml` afterwards
> (see Machine state).**

## ROOT CAUSE of the first-cut failures (found 2026-09-13, this machine)

The sender's status poll sent **`?` WITH a newline** every 500 ms. On this
FluidNC board a newline-terminated `?` is a LINE command: it answers with the
status AND an extra **ok**. Each spurious ok pops a real line's slot from the
127-byte window accounting → the window drifts open without bound → the sender
over-drives the board's input queue → dropped bytes (USB error:36 "I/J tail
dropped"), dropped TCP connections (~line 862), and the WS channel wedging
silently. Verified empirically on the board (bare `?` → status only, no ok;
`?\n` → status + ok) and by replay (a faithful sender replica with `?\n`
fails, with bare `?` the whole 1876-line dense synthetic job completes on
TCP AND WS). LaserGRBL's separate failure at ~raw 1700 is not this bug (it
polls with a bare byte) — likely the board planner + file density, TBD.

Fixes applied in this working tree (gcode_sender.rs, uncommitted):
1. **Poll sends the bare real-time byte** `?` (no newline) — never an ok.
2. **Stray-ok guard**: an ok with nothing in sent_lengths mid-job is logged
   and ignored, never acked against a line.
3. **Link-loss handling**: EOF or hard read error mid-job now aborts the job
   state, tries a last-ditch reset byte, emits a loud error event
   ("CONNECTION LOST mid-job … press Reset or cut power immediately") +
   disconnected. EOF no longer busy-spins the worker.
4. **WS final-ack fallback**: FluidNC's WS channel never acks the FINAL line
   of a job (verified: 3-line job gets 2 oks) — completion now also fires
   when all lines are sent and the board reports Idle for 1.5 s.
5. **React loop fixed**: `GrblWorkspace` memoizes the embeddedProgram object
   (was: fresh object every render → panel effect → setState → "Maximum
   update depth exceeded"); the panel effect now content-compares too.
6. **GRBL viewport orientation**: left-drag rotates, right-drag pans (the
   shared config disabled both), plus a mini orientation cube overlay
   (click a face to snap top/front/right/…; new tokens --cad-cube-x/y/z/edge
   in all 6 themes).

Diagnostic harness: `%TEMP%\grbl_replay.mjs` — faithful sender replica
(filter parity, 127-byte window, pump-on-ok, poll cadence) for TCP 23 and
WS 80 (hand-rolled WS client), synthetic dense-job generator (830 1° arcs +
G1 fill). Usage: `node grbl_replay.mjs [host] [port] [file|synthetic] [pollMs] [tcp|ws]`.
Board must be in CHECK MODE (`$C`, status shows `<Check|…>`) before use.

## Follow-up (not urgent)

- **Orientation cube duplication:** `app/grbl/grblOrientationCube.ts` is a
  second implementation next to the main viewport's
  `layout/viewport/viewCubeRender.ts` + `utils/viewCube.utils.ts`. The
  split is architectural (GRBL preview = own renderer/canvas, Z-up bed
  convention; main cube = render-target blit inside the CAD viewport's
  renderer, Y-up, animated snaps). Still ~80% of the face-texture /
  token / edge / picking logic is shared — extract a common
  `orientationCubeCore` (mesh build + picking, parameterized by up-axis
  and snap-vs-animate) and let both consume it. Do AFTER the cutting
  tests (touches the CAD viewport's cube).

## Next-session checklist

1. **User verification in the app** (binding): stream the real .nc over TCP
   and WS — it should complete now; watch for the stray-ok warnings in the
   console on any transport.
2. Re-test the real file on the OTHER station (the 3490-line one lives
   there); USB error:36 should be gone with the poll fix (the CH340 drop was
   our over-send, not the FIFO).
3. LaserGRBL's failure (~raw 1700) is separate — if it persists after our
   fixes, the board planner / file density is still a factor.
4. WS note: FluidNC never acks the final line over WS — jobs end via the
   Idle fallback now; TCP acks everything, so TCP remains the recommended
   transport for streaming on this board.
5. Commit after verification (no Co-Authored-By trailer).

- VS-wrapper build OK (document.cpp + app.cpp touched after .inc
  edits — stale-build trap)
- `pnpm test:core` (CAD_CORE_TEST_JOBS=1) — **46/46 suites**
- `pnpm --filter desktop-ui exec tsc --noEmit` — clean

### 3 — User round-2 findings (2026-09-14, after app testing)

- **"Delete not working / entities still visible":** NOT a code
  regression — the core delete was verified correct (scratch test
  loaded the user's saved file, selected interior polylines, deleted:
  they were removed cleanly). Root cause: the DOUBLED geometry. The
  saved file had two stacked projections (`projection-3` face 906
  lines + `projection-4` body-section 1180 lines). Deleting a line
  removed one of the two coincident copies; the other stayed rendered
  at the same position → "delete does nothing".
- **"Deleting inside geometry deletes the perimeter"** (the confirmed
  bug): a click on a region INTERIOR selects the PROFILE (surface);
  `select_sketch_profile` did not clear prior entity/vertex
  selections, so Delete removed BOTH the previously-selected inner
  geometry and the surface's boundary (the 4 perimeter lines — the
  "highlighted for one second then deleted" ones). With the surface
  hover restored, the user can now SEE what the click selects; the
  fix clears the stale entity selection so Delete only removes the
  surface boundary. (The "undo twice then it works" symptom: undo
  rebuilt state without the stale multi-selection.)
  **Fix:** `profile_selection_commands.inc` — non-additive
  `select_sketch_profile` now clears `selected_sketch_entity_ids` +
  `selected_sketch_vertex_ids`. Test:
  `cad_core_selection_test.cpp:test_profile_click_replaces_entity_selection`
  (verified fail-before/pass-after).
- **Double projection:** `project_body_into_sketch` had no guard
  against existing links — its same-source idempotency only matches
  `body:<id>:<mode>`, so a body-section re-projection stacked over the
  face projection (different source id) doubled the entities.
  **Fix:** after the same-source no-op, `project_body_into_sketch`
  now REFUSES when the sketch has any NON-BODY projection record
  (face/edge/vertex — `source_kind != "body"`). Scope matters: the
  first blanket guard broke `stl_import_test` "both modes coexist" —
  section + silhouette body projections coexist BY DESIGN. Body+body
  stays allowed; the targeted link blocks the whole-body
  re-projection.
- `app/impl/command_reader_basic_helpers.inc` — added app-side
  `read_bool` (the first full build failed with C3861; the
  protocol-side read_bool is only visible in serialization.cpp).
- Test: `test_body_projection_refused_over_targeted_projection` — box
  STL → convert_mesh_to_body → sketch ON the top face → face
  projection (the targeted link) → body projection REFUSED → heal →
  silhouette projection works again on the same sketch.

## Round-4 notes (2026-09-14, after user round-3 testing)

1. **Surface hover removed in sketch mode (Fusion behavior).**
   `applySelectToolHover` no longer sets the profile hover — over a
   dense projection it flickered on/off as the pointer crossed
   projected lines. The CLICK decides surface selection (pick order:
   entity/point first, profile fallback). Scene/3D-mode hover
   (`applySceneHover`) unchanged.

2. **Delete race — perimeter deleted "not all the time".** The hotkey
   delete built its payload from the UI document snapshot, which can
   lag the last marquee while its selection events are in flight. A
   stale snapshot contained a pre-marquee PROFILE selection → the core
   deleted the profile's boundary (the perimeter) while the marquee's
   entities survived. Fixes:
   - Core `delete_sketch_selection`: EMPTY id lists now resolve the
     CURRENT selection at command time (singular+plural for
     entity/vertex/profile). Explicit-id callers (context menu, trim,
     heal) unaffected.
   - UI: `deleteSelectedSketchItems` (sketchHotkeys) always calls the
     no-snapshot form; `confirmAndDeleteSketchSelectionFromContext`
     resolves the selection only for the dependents check and sends
     empty ids; the pending-confirmation dialog carries
     `deleteCurrentOnConfirm`.
   - Test: `cad_core_selection_test.cpp:
     test_delete_empty_ids_resolves_current_selection` — verified
     fail-before (empty delete = no-op) / pass-after.

3. **Edge + vertex projection for converted mesh bodies.** The
   viewport gate blocked edges/vertices for mesh_to_body (only
   full-face projection was available). Now mesh_to_body emits
   edges/vertices filtered to the SEMANTIC ones: new
   `core/viewport/facet_edge_filter.h` (FacetEdgeFilter) drops edges
   shared by coplanar faces (triangulation seams) — small meshes are
   already unified at conversion (ShapeUpgrade_UnifySameDomain), so
   the filter matters for parts above the 50k-face unify limit or
   failed unification, the exact payload-flood case. Vertex emission
   keeps only endpoints of kept edges (outline corners).
   - OCCT 8 gotcha: TopTools_* collection typedefs were removed —
     MapShapesAndAncestors fills
     `NCollection_IndexedDataMap<TopoDS_Shape,
     NCollection_List<TopoDS_Shape>, TopTools_ShapeMapHasher>`.
   - Tests (stl_import_test): test 21 converted body emits semantic
     edges/vertices + end-to-end edge/vertex projection into a sketch;
     test 22 FacetEdgeFilter contract on a hand-built split-top box
     (13 edges → 12 kept, the coplanar A-C seam dropped).
   - **Found + fixed while testing: `project_edge_into_sketch` never
     pushed its projection record** (the record is built, generated
     ids filled, vertices fixed — then never registered; the "record
     moves into the projections list" comment proves the lost
     push_back). Edge projections now create live links (alarm/heal/
     guard coverage).

4. Gates: 46/46 C++ suites + tsc clean (2026-09-14).

## Round 5 — projection performance (2026-09-14)

Edge projection took 10-15s on part-stefan. Measured with a scratch
timing test on the user's saved file: `build_viewport_state` = **8.7s**
per revision bump (cache hits 55ms — why zoom/rotate stay fast). The
new edge/vertex enumeration was the cost, specifically:
- `FacetEdgeFilter` built TWICE (edges + vertices passes) and computed
  a fresh surface adaptor + normal per edge-keep check.
- The per-vertex circle-seam probe (`is_nonsemantic_circle_seam_vertex`)
  rebuilds the WHOLE edge map per vertex — O(V×E), ~1.4s on 2360
  vertices. The per-edge seam-line probe is O(E×F) similarly.
- BRepGProp linear properties per kept edge (3516×).

Fixes: one shared filter instance with a per-face normal cache; seam
probes skipped for faceted (mesh_to_body) bodies (closed-surface seams
cannot exist on chorded STL solids); polyline-based edge length for
facet bodies. Result: **8.7s → ~0.46s** on the user's part (3516
edges / 2360 vertices / 1182 faces). Serialization ~70ms (5.4MB JSON
— dominated by face triangle data, pre-existing). All timing
scaffolding and the scratch test were removed after diagnosis.

5. Gates re-run: 46/46 C++ suites + tsc clean (2026-09-14).

## Round 6 — vertex projection invisible (2026-09-14)

User: face projection fast, edge OK, vertex "does not work or never
comes back". Verified the CORE path end-to-end on the user's saved
part (scratch repro: project_vertex_into_sketch on a viewport vertex
id lands the point + record). Root cause is UI-side: body vertex dots
are fixed WORLD-space spheres (radius 1 × 0.25 units) — sub-pixel on
a fan-panel-sized part, so corner clicks fall through to the adjacent
edge/face picks and the vertex target is effectively unhittable.
Fix: `ViewportPanel.render()` now scales every vertex mesh to a
constant SCREEN size (4px radius, 5px hovered/selected) via
worldUnitsPerPixel — same behavior as sketch points.

While diagnosing: `app.cpp` error events carried an EMPTY id — the UI
correlates responses by id, so a throwing command never settled the
awaited promise ("never comes back"). The run loop now parses the
command BEFORE the try and threads `command.id` into the error event.
(The store also toasts any error event, so failures now surface.)

6. Gates re-run: 46/46 C++ suites + tsc clean (2026-09-14).

## Round 7 — projected vertices invisible + sketch-on-face visibility (2026-09-14)

User: "I have projected 3 vertex but I cannot see them in the sketch
but the info panel says 3P" + the sketch on the part face "looks like
is on top and the sketch under" (grid only visible through the holes,
lines invisible over the body) + "I cannot start the selection square"
over the body, and a marquee started on empty sketch area "does not
select anything" over the body.

1. **Projected points never emitted (core).** The viewport emission
   skip set `projection_vertex_ids` is meant for line/arc/circle
   ENDPOINTS (derived bookkeeping — the line carries their visual).
   It ALSO contained `projection.generated_vertex_id` — for a
   standalone projected POINT that id IS the entity, with no line to
   carry it, so it was skipped → invisible while the info panel still
   counts it ("3P"). Fix: `sketch_feature_emit.inc` no longer puts
   `generated_vertex_id` into the skip set.
   - Test: stl_import_test test 21 extended — asserts the projected
     point's `generated_vertex_id` appears in
     `build_viewport_state().sketch_vertices` (fail-before/pass-after).

2. **Sketch grid invisible over the body (UI, render order).** The
   grid/axes/labels are line renderables; their renderOrder was set on
   the parent GROUP, and three's transparent sort reads renderOrder
   from each renderable — the group value never propagated, so
   children sorted at 0, UNDER the body face fills (4) → grid visible
   only through holes. Fix: `grid.ts` sets renderOrder on the
   renderables themselves (grid 6, axes 5, tick-label sprites 6 —
   above face fills 4, below sketch entities 7). Removed the
   ineffective group-level assignments from `dynamicGridUpdate.ts`.

3. **Contrast (the user's own diagnosis — "the color of the body").**
   Sketch entity resting colors were `--color-tertiary-plane-fill`
   (#fff7c0 dark / #fff3a6 light — the pale profile-FILL token).
   Switched the 6 entity base colors in `sketchObjects.ts` + the
   resting branch of `paintSketchEntityMaterials`
   (`viewportVisualState.ts`) to `--color-tertiary-plane-edge`
   (#ffe784 dark / #d9b600 light — the darker EDGE token). The profile
   fill material (`sketchObjects.ts` ~line 802) deliberately
   unchanged. Light-body themes: light.json grid tokens darkened
   (#c5d8df→#7d9aa6, #94aeb8→#5b7d8a, #5d7b86→#3e6272);
   catppuccin-latte likewise with palette colors
   (#ccd0da→#8c8fa1, #9ca0b0→#7c7f93, #8c8fa1→#6c6f85) — body is
   #bcc0cc there, the old grid was LIGHTER than the body.

4. **Marquee over the body.** With a sketch active, a pointer-down on
   BODY geometry (face/edge/vertex hit) now starts the marquee too
   (`selectPointerDown.ts`) — before, only empty space / sketch
   hits did, so the selection square couldn't start over the body on
   a sketch-on-face. 3D mode (no active sketch) keeps its own rules
   (marquee from empty space only). Note: the pointer-down on the
   body now marquees INSTEAD of the old body-targeting behavior in
   sketch mode — that's Fusion behavior; a plain click (no drag)
   still falls through to the click pick.

5. Gates re-run: 46/46 C++ suites + tsc clean (2026-09-14).

6. **Follow-up (user: "projected vertex does not take same color
   like the projected line").** Projected points were deliberately
   painted `--color-axis-z` blue ("derived from body vertex"
   convention). User wants them to match projected entities. Fix
   (UI-only): `buildSketchPointObject` (creation material) and
   `paintSketchPointMaterials` (interaction repaint) now use
   `--cad-sketch-projected` for `kind === "projected"`; center/
   quadrant points keep axis-blue. tsc clean; awaiting in-app
   confirmation.

## Round 8 — Array toolbar button (2026-09-14)

User: "I remember I have implemented array in the sketch but I
cannot find any button." Investigation: NOT lost — the array was
fully implemented and shipped:
- Core: `create_linear_array` / `create_circular_array` (exploded
  copies, count 2-100, Fusion-style circular spacing) + tests —
  commit cf39375 (#68, "sketch toolset finalization").
- UI: IPC types (`types/ipc/sketchCommands.ts:444`), builders
  (`lib/ipc/sketchCommands.ts:1042`), hooks (`useCadCore.ts:1185`),
  and `SketchTransformPanel` with Linear Array (dx/dy/count) +
  Circular Array (center/total-angle/count) sections wired to the
  core (`App.tsx` onApplyLinearArray/onApplyCircularArray).

The ONLY missing piece was discoverability: the panel opened
exclusively via right-click → Move/Copy. Fix (UI-only, no core
change): an Array toolbar button next to Mirror in the sketch
constraint group, opening the same panel:
- `types/geometry/contraints.ts` — `ConstraintType` gains `"array"`
  (same editing-op comment pattern as mirror).
- `ToolBarIcons.tsx` — `ArrayConstraintIcon` (3×2 dot grid) +
  `case "array"` in `ConstraintIcon`.
- `SketchConstraintControls.tsx` — Array button after Mirror; new
  props `isArrayPanelOpen` + `onStartArrayTool`.
- Prop chain threaded through `SketchToolbar` → `AppHeader` →
  `AppTopBar` (mirrors the `isMirrorToolOpen` pattern).
- `App.tsx` — the inline `onOpenTransformArray` handler extracted
  to a named `openTransformArrayPanel()` shared by the context-menu
  and toolbar entries; passes `isArrayPanelOpen={sketchTransformPanel
  !== null}` + `onStartArrayTool`.
- `i18n/en.json` — `toolbar.array` label.

Gates: tsc clean + en.json parses. Awaiting in-app verification
(button opens the panel, Linear/Circular Array still work from both
entries).
---
## G-code generation round (2026-09-13, uncommitted on this machine)

The burn-test file is terrible at the SOURCE: the part is mesh → body →
**projected sketch**, and the laser op cut the sketch profiles — the
projection/arrangement splits curves into ~1° arc fragments and duplicates
edges. Fix: cut the BODY directly (the laser generator already had a face
path) + heal every contour before the kerf offset.

- **Face-path exactness** (`laser/laser_generate.cpp`): the face path now
  builds `build_base_segments_from_wire` (exact line/circle edges → real
  G2/G3, one arc per circle) with the old sampled-polyline fallback for
  spline/ellipse wires. Full-circle loop area + orientation resolved via a
  wireLoopArea helper (shoelace is 0 for start == end).
- **Contour cleanup** (`cam2d.h/.cpp` — `cleanup_base_segments`): merges
  consecutive collinear lines (angle eps 1e-4 rad, both signs tested),
  consecutive co-circular arcs (center/radius eps 1e-4), drops consecutive
  exact duplicates, out-and-back spurs, and zero-length lines. Applied in
  `plan_loop` — one choke point for profile outers/holes AND face wires.
  One structured log line per generate: "contour cleanup: merged N lines…"
  (tag `cam_laser`, visible in the Logs panel).
- **UI** (`CamLaserCutPanel` + `CamFloatingPanels` + `App.tsx`): laser ops
  with a face region show "Cut from body face" + a **Pick face** armed pick
  (mirrors the contour op's face pick; TNP-safe capture, stock faces
  rejected). Face selection at 2D-Cut time already worked
  (`camLaserActions.ts`); this adds RE-picking for existing ops.
- **GRBL workspace polish (same uncommitted batch)**: orientation cube
  deduplicated into the shared `@/utils` cube core (GRBL shell only);
  executed toolpath segments render in the new `--cad-toolpath-burned`
  token (all 6 themes) — "Cut (burned)" legend; big STOP button in the
  workspace toolbar (bg-danger, grblReset + overlay clear, disabled when
  disconnected).
- **Tests**: `cam2d_test.cpp` Test 13 (cleanup unit rules, both epsilon
  signs); `cam_generators_test.cpp` Tests 8b (circular face → ONE exact
  arc, no chord polylines) + 8c (split sketch side merges into one cut).
  All 46 suites green (`pnpm test:core`), `tsc --noEmit` clean.

0.5. **CAM program polish (Round 18, user: "Check your facts and also
   add for the next step what is neccessary").** Verified facts +
   tasks:
   - **No explicit rapid from origin.** The laser program header is
     `(op name) / G21 / G90 / G94 / G17 / M5` and the first move is a
     G0 straight to the first loop's lead entry — the start position
     is the machine's wherever-it-is, there is NO `G0 X0 Y0` and no
     return-to-origin at the end (laser footer = `M5 / M2`). Applies
     to ALL laser ops, whole-sketch and selected-profiles alike.
     Task: post-template preamble/postamble — explicit origin start
     and end-of-program laser off + air off (M9 is already emitted
     when air was on) + return-to-origin, configurable in the post
     definition files (post_processor.cpp builtin templates).
   - **Multi-op export ALREADY combines**: `cam_export.cpp`
     post_document posts every ENABLED op in order into one file
     (footer on the last op; failed-generation ops are skipped with
     comments). The "saved separately" experience was separate
     exports at different times. Missing: a visible UI choice —
     "export all operations" (default) vs "selected operation only".
   - **Multi-setup origins exist**: each op exports through its own
     setup's WCS origin. Verify the setup-creation UX lets the user
     add consecutive setups (setup → ops → setup → ops) and that the
     combined file sequences them correctly.
   - **Toolbar machine-type bug (user-verified)**: the laser Cutting
     tab renders a Facing (face-milling) button — a mill op in laser
     mode (CamCuttingToolbar.tsx CamFaceOpButton, label
     common.faceOp). "2D Contour"/Pocket/Adaptive/Drill/Slot/Engrave
     live on the Milling tab; the tab follows machine-type changes in
     Setup but manual tab clicks can show mill tools on a laser
     machine. Task: remove Facing from the cutting toolbar; decide
     gating for manual tab switching (laser users should not see
     mill-only ops). Laser "engrave" = the Mode option inside the 2D
     Cut panel (cut/score/engrave) — not a separate toolbar button.

0. **NEW FIRST PRIORITY — sketch selection semantics (Round 17, user:
   "so bad and annoying").** Standard selection behavior:
   - A plain click on a new geometry REPLACES the current selection
     (deselect everything else); Ctrl (or Shift/Cmd) click adds.
   - Drawing a geometry must NOT leave it selected afterwards — "make
     a rectangle and the last line in the rectangle remain selected".
     CONFIRMED: every draw command sets the SINGULAR
     `selected_sketch_entity_id = ...back().id` and clears the plural
     list (sketch_basic_entity_commands.inc ~lines 36/90/234/268/297/
     330/361). The singular id feeds the dimension editor (auto-open
     on the new line's dimension) — decide whether to clear it after
     draw or keep it but exclude it from DELETE resolution.
   - Delete on 2 clicked arcs reported 9 geometries: the delete
     resolver merges the SINGULAR ids into the delete set
     (`sketchSelectionDelete.ts` `currentSketchDeleteSelection`
     dedupeSelectedIds) — a stale last-drawn entity (and projection
     batch-selections: after a projection every generated point stays
     selected, sketchHotkeys.ts comment) joins the clicked set.
   - Where the "9" accumulation really came from needs a repro FIRST
     (plan mode): candidate paths — UI additive flags (verify plain
     clicks send additive=false through pointerUpActiveSketch /
     pointerUpSceneSelection), the singular-id merge above, projection
     leftovers, and click-on-profile/vertex clearing asymmetries.
   - Regression tests per CLAUDE.md (cad_core_selection_test.cpp):
     click-replaces/Ctrl-adds, draw leaves nothing selected (or
     delete ignores it), delete set = clicked set only.
   - Memory: selection-highlight-follow-up.md updated with these
     requirements.
1. **User verification in the app (binding per CLAUDE.md):**
   - Round 16 (CAM laser selection): pick profiles → Generate commits
     + regenerates; Apply → "Applied N profile(s)" + path changes;
     zero picks → clear message, old regions intact; Ctrl+S + reload
     → dropdown still "Selected profiles".
   - Sketch mode: NO surface hover flicker; hovering lines/points
     only; a click on region interior selects the surface (boundary
     highlight shows on click); click-drag anywhere = marquee.
   - Window-select inner polylines → Delete immediately: only the
     polylines go, the 4 perimeter lines stay (repeat fast to hit the
     old race).
   - Converted body: hover/pick individual outline EDGES and corner
     VERTICES in Project mode; project an edge → line appears AND the
     link lives (delete it → sketch flags, heal clears); project a
     vertex → fixed point. **Projection should now land in well under
     a second** (was 10-15s; core viewport rebuild on this part went
     8.7s → 0.46s).
   - Vertex dots are now constant SCREEN size (like sketch points) —
     clicking a corner must hit the VERTEX, not the adjacent edge.
   - **Round 7:** projected vertices are VISIBLE as sketch points in
     the active sketch; on a sketch-on-face the grid + axes are
     readable OVER the body (not only through holes); sketch lines
     contrast against the body; the selection square can START on any
     sketch area including over the body, and the marquee over the
     body selects + highlights entities.
   - Full-face projection still available; the 3D-mode face hover
     behaves as before.
   - Body re-projection refused while targeted links exist; Remove/
     Unlink via right-click re-arms it and clears the alarm.
2. Commit with explicit user approval (no Co-Authored-By trailer),
   then PR `fix/sketch` → `dev` (squash), delete the branch.

## Known gaps (not fixed — scope)

- Trim/extend of projected entities still doesn't prune projection
  records (same count-mismatch alarm path); the heal command covers
  it.
- Scene mode (no active sketch): profile pick still runs before model
  pick — entity picking of inactive sketches stays gated behind
  `inactiveSketchEntityPickEnabled` (action modes / CAM).

## Round 28 — sketch fillet on arc operands (2026-09-15, in progress)

User: "I am trying to modify the sketch but I found out that the
fillet tool does not work on arcs". Scope confirmed via plan:
**fillet only** (chamfer stays line-line), **current radius UX kept**,
line-line behavior byte-identical.

Plan: C:\Users\ThinkPad\.claude\plans\delightful-snuggling-thunder.md
(user-approved). Three commits planned:

- **Commit A — API surface + fail-before tests (DONE, uncommitted).**
  `SketchFillet` gains optional `arc_a_id`/`arc_b_id` (kind derived:
  non-empty arc id ⇒ arc operand). Defaulted params threaded through
  `add_sketch_fillet` (feature decl, DocumentManager, entity command).
  Create command dispatches on kind: line-line falls through to the
  verbatim v1 body; arc cases threw "not yet supported" at this stage.
  New suite `tests/sketch_fillet_arc_test.cpp` (16 tests,
  hand-computed geometry: canonical line-arc r=2 → O=(37.746,2),
  arc-arc → O=(41.796,2.204), corner-at-END mutation, radius edits,
  delete restores, oversized/tangent/construction rejections,
  enforcement after far-end move + radius-dimension drive, profile
  set via profiles_match, trim/delete sibling cleanup, both-ends
  guard, v1 line-line regression). Verified fail-before: 12 arc
  tests threw the not-yet-supported error, 46 old suites green.

- **Commit B — solver + create/enforce/delete (DONE, uncommitted).**
  New `impl/private_fillet_arc_solver.inc` (included in the anon
  namespace before private_fillet_refresh.inc): shared
  tangent-circle solve for line-arc/arc-arc. Candidates = offset
  carriers (line ±r; concentric R±r, internal skipped when ≤ eps);
  fit rules = line foot within (ε, len−ε), arc trim angle within the
  walk-directed body sweep (corner-at-END flips the direction),
  distinct trim points; tie-break = minimal total trim (hugging the
  corner — load-bearing for wide-sweep arcs). Create: validation
  ladder (shared corner, non-construction/non-degenerate arcs,
  extended double-fillet guard, chamfer guard unchanged, tangent
  corner rejected via away tangents), operand mutation mirrors v1
  (arc corner endpoint swaps to the trim id). Enforcement
  (`enforce_sketch_fillet_arc`): corner re-derived (line×circle
  unclamped quadratic / circle×circle, nearest cached corner), arc
  far coords prefer a line sharing the far vertex (pass-ordering
  freshness), silent-continue contract preserved. Delete: restore_arc
  mirroring restore_line. Sibling cleanup predicates extended with
  arc_a/arc_b in trim_line_relation_cleanup.inc,
  trim_arc_entity_command.inc, sketch_delete_selection_commands.inc
  (zero-length-line cleanups need no change — line ids covered).
  Two bugs found via trace prints during bring-up, both fixed:
  corner-derivation roots evaluated with the UN-normalized direction
  (factor-of-len), and the line-arc corner branch read the arc from
  the wrong side (end() deref — inverted ternary). ALL 47 suites
  green including the new one.

- **Commit C — serialization + UI + AI + docs (DONE, uncommitted,
  awaiting user in-app verification).** Core payload writes arc_a_id/
  arc_b_id only when non-empty, reads via read_optional_string; app
  handler reads all four ids optionally. TS: SketchFilletEntry,
  AddSketchFilletCommand payload, documentStateSchema, command
  builder (omit empty arc ids), picker rewritten to accept any
  line+arc pair with kinds (generated entities excluded), plumbing
  threaded through useCadCore/App.tsx/viewportPanelTypes/
  viewportCallbackRefs/pointerUpActiveSketch; chamfer picker guard
  verified covered as-is. AI zod + prompt updated. Wiki IPC +
  AI-CAD docs updated. NEW serialization round-trip test added to the
  suite (payload → document_from_payload preserves arc operand ids +
  generated arc). Gates: tsc clean, 47/47 suites green.
  Payload: write arc ids only when non-empty; read with
  read_optional_string. App handler reads all four ids optionally.
  TS: documentStateSchema.ts fillets, geometry/sketch.ts
  SketchFilletEntry, types/ipc/sketchCommands.ts payload — optional
  arc_a_id/arc_b_id. Picker sketchFilletPicking.ts accepts
  line+arc pairs (excluding generated arcs), returns kinds;
  plumbing through makeAddSketchFilletCommand, useCadCore.ts,
  App.tsx, viewportPanelTypes.ts, viewportCallbackRefs.ts,
  ViewportPanel.tsx, pointerUpActiveSketch.ts; chamfer picker
  already-filleted guard extended. AI zod + prompt. Wiki docs.
  tsc clean, then user in-app verification.

NOTE: without Commit C, arc fillets lose their parametric relation on
save/load (ids not serialized) — the shape survives, the fillet
record degrades.

## Round 29 — split-vertex heal + tolerant fillet + id-counter collision fix (2026-09-15, in progress)

User: fillet refuses the 7 sharp corners in the flower center;
snap flip-flops "end point"/"intersection"; at max zoom 2 lines
visible; "the trim tool did this... I want to know if this was not
affecting also the extrude operation... I want the heal operation and
the fillet to but the cause need to be eliminated."

Diagnosis (scratch tests, removed):
- The 7 corners each hold TWO vertex ids a constant 1.31e-5 mm apart
  — arc-fit noise from the LEGACY projection build (two mint bursts,
  vertex-1188..1249 and vertex-1267..1297), before cross-record
  endpoint welding existed. TODAY'S trim/extend welds correctly
  (scratch cases proved it) — trim is innocent; the splits are legacy
  projection artifacts. Root cause already eliminated in the current
  core.
- **Extrude is NOT affected**: 7/7 split corners join in profile
  regions (the exact detector welds by coordinates at 0.01) — 41
  profiles, extrude healthy. Confirmed to the user with evidence.

Core changes (this round):
1. **Heal command** `merge_coincident_sketch_points { feature_id }`
   (new `sketch_merge_coincident_points_commands.inc`): union-find
   clustering of every referenced vertex within 0.01 mm (smallest id
   = representative, position from first occurrence), remaps line/
   arc/circle/ellipse/spline endpoints + centers, fillet/chamfer
   corner/trim ids, anchors, constraint target_ids; single undoable
   action; refresh + geometry bump. Included via
   sketch_entity_commands.inc, declared in
   document_manager_sketch_entity_commands.inc, handler in
   sketch_create_fillet_command_handlers.inc.
2. **Tolerant fillet weld** (`sketch_fillet_create_command.inc`
   generic path): corner resolution now accepts an operand endpoint
   within kCoincidentTolerance (0.01) of the corner VERTEX position
   (vertex-table lookup), then PERMANENTLY welds that endpoint's id +
   coords onto the canonical corner id — delete then restores both
   operands to one shared vertex.
3. **REAL PRE-EXISTING BUG FOUND + FIXED — sketch id-counter
   desync.** Sketch-layer minting (array copies, trims, offsets —
   all via `next_trim_entity_index`) never bumped the DocumentManager
   id counters, so a SAME-SESSION fillet/chamfer after any array
   copy/trim/offset minted a colliding id (test proved it: the array
   copy and the fillet arc both got `arc-3`; enforcement then
   overwrote the copy with fillet geometry). Fix:
   `sync_sketch_id_counters()` in manager_state_helpers.inc, called
   from `bump_geometry_revision` (every mutation) — monotonic max
   over live ids for all 12 sketch counters (never lowers, so
   undo/redo can't reuse freed ids). Mirrors the load-time restore.

Tests (sketch_fillet_arc_test.cpp, 25 total — 4 new):
- heal merges split corner (fabricated via zero-offset
  create_linear_array — the array copy path deliberately mints fresh
  vertex ids at coincident positions); heal leaves far vertices
  (>0.01) alone.
- fillet welds split arc-arc corner (canonical trims on the shared
  corner, delete restores both operands to one vertex); corner
  beyond tolerance rejected.

UI (this round):
- DocumentHierarchyPanel sketch context menu — "Merge coincident
  points" (i18n sketch.mergeCoincidentPoints); IPC type/builder/hook
  wired through AppSidebar → App.
- sketchFilletPicking.ts — picks across ALL vertices within the pick
  tolerance (split corners), dedups incident entities, returns entity
  A's nearest endpoint as the corner id; already-filleted guard
  matches any near vertex.

Gates: **49/49 C++ suites PASS**, tsc clean. Scratch tests
(scratch_trim_weld_test / scratch_load_profiles_test) + CMake entries
REMOVED. Awaiting user in-app verification: right-click sketch →
Merge coincident points → the 7 flower corners fillet; the flower
extrude still healthy; then commit (approval needed, no
Co-Authored-By).

## Round 30 — extrude hole-touch guard: refusal instead of silently broken body (2026-09-15, in progress)

User: "extrusion does not work... the body I see has many missing or
strange areas... I exported as dxf and imported in Fusion and has many
areas that cannot generate surface. The trim function working
different now?" — approved the fix plan ("yes go ahead").

Diagnosis (verified with BRepCheck on the saved file — user was
RIGHT, it was not a rendering problem):
- The plate's cap faces were INVALID: hole loops sharing welded
  vertices (flower petals drawn with sub-0.01 mm slits against the
  hub) — OCCT cannot build a planar cap whose hole wires touch. The
  DXF/Fusion failures were a faithful export of that broken state.
  Trim is unchanged (suite green); its leftover stubs plus the new
  closing arcs exposed the topology.
- The face walk itself was CORRECT (PS_TRACE_FACES 4-edge walks) —
  no detector change needed; task #18 (degenerate-hole rejection)
  DROPPED, the extrude-side guard catches the same cases.

Fix (`private_extrude_profile_parameter_helpers.inc`):
`validate_hole_separation()` — samples each hole loop (16 samples per
circular edge, endpoints for lines; `inner_loops` fallback when
`inner_loop_edges` is empty, e.g. circle_holes path), refuses gaps
< 0.05 mm against the outline AND between holes. Collects EVERY
violation and throws once: "Extrude refused: 3 pairs of holes touch
or overlap (smallest gap 0.000 mm). Separate the pieces by at least
0.05 mm and extrude again." (count-variant wording per UI copy
rules — no internal ids in the message; per-pair log_warn entries
carry loop indices). Called from polygon / ellipse /
multi-profile parameter builders.

Verified on the user's current file (projects/part-stefan-fillet.json,
now 4 lines / 144 arcs / 12 fillets / 41 profiles): the plate refuses
with 3 touching pairs — hub loop (arc-20/arc-98) touches petals
arc-3, arc-7, arc-119 (gaps 0.004 / ~0 / 0 mm). User must enlarge
those 3 slits to >= 0.05 mm, then the plate extrudes cleanly.

**Follow-up (user dispute → confirmed):** the user rejected the
"slits" explanation — CORRECTLY. scratch_touch_analysis proved the
petal INNER arcs are drawn EXACTLY ON the hub circle (same center
(-54.7,52.1), same r=44 as the hub's 334-degree arc-98: arcs 26, 32,
47, 52, 61, 70, 79, 92, …) — overlapping curves, the user's own
hypothesis. The 2 gap-0 pairs are coincident curves; only arc-3's
pair is a real 0.004 mm slit. Fix = draw the petal inner arcs at a
smaller radius (visible gap >= 0.05 mm) before the circular array;
then the hub stays solid, spokes connect it, extrude is valid. Their
laser design is fine as 2D cuts — the 3D extrude cannot represent
coincident hole wires. Suggested follow-up feature (not scheduled):
sketch warning for curves lying exactly on top of each other. DXF has
134 arcs vs sketch 144 (export predates last 10).

Tests (extrude_quality_test.cpp, 3 tests):
- touching hub+petal topology (the user's exact shape, minimized) →
  refusal with "touch" in the message
- same geometry separated 0.2 mm → healthy extrude
- TWO touching pairs in one plate → message names "2 pairs of holes
  touch or overlap" (one refusal round, not one per slit)

Gates: **49/49 C++ suites PASS** (extrude_quality rebuilt against the
new lib). Scratch diag (scratch_extrude_fillet_diag) + CMake entry
REMOVED. tsc unchanged this round (no TS edits). Awaiting user
in-app verification: extrude the plate → refusal naming all 3 pairs;
enlarge the 3 hub-petal slits ≥ 0.05 mm → extrude works; then commit
(approval needed, no Co-Authored-By).

## Round 31 — profile-walk fix: phantom major-arc half-edge (2026-09-15, done — awaiting in-app verification)

**Round 30's conclusion was wrong.** The user's dispute was RIGHT a
second time: nothing in the wheel sketch is drawn wrong. The "3 pairs
of touching holes" were an artifact of the face walk walking one hole
edge the LONG way around its circle. No sketch changes are needed.

Root cause (user's wheel, hub arc-98, ccw 26.08° on the r≈44 circle):
- The intersection solver computed a split on arc-98's carrier circle
  2 ULPs BELOW `sweep_start`. `exact_lift_to_sweep` lifted it +2π, so
  the seq contained a phantom point at sweep_start+2π.
- The unique-collapse kept the phantom (lowest after the -2π wrap) but
  dropped the arc's real endpoint — and the phantom produced a half-edge
  of 334° (the major arc), which the largest-cw-turn face walk PREFERS
  (5.44 rad of turn beats the correct 2.25).
- Result: the hub hole wire wrapped the whole circle, crossing the 11
  neighbouring petal loops; the point-sampling guard only caught 3 of
  the collisions. The exported DXF/Fusion breakage was a faithful
  export of that phantom wire.

Fix (`sketch_profile_exact.inc`, seq-building in build_exact_profiles):
- After the unique pass, filter split params against the arc's drawn
  sweep domain in LIFTED space (direction-aware valid window), drop
  out-of-sweep lifts, then re-push the arc's own endpoints
  unconditionally (a collapsed endpoint must never erase the endpoint).
- Circles/full ellipses keep the unconditional closing entry.

Regression test (`sketch_profile_test.cpp`,
test_hole_arc_walks_short_span_not_major_arc): the user's EXACT
17-digit hub-wire literals (arc-20/96/98/134) + a ±150 rect — fails
before ("walked arc span must stay below 180 degrees"), passes after;
asserts the full profile set and every hole-edge span < π. Rounded or
perturbed literals do NOT reproduce (the phantom needs the exact ulp
coincidence), hence full-precision literals.

All 4 temporary DIAG blocks in sketch_profile_exact.inc REMOVED
(ISECT/TOUCH/splits/DIAGHE).

Gates: **49/49 C++ suites PASS**. scratch_touch_analysis on the user's
file: 0 projections, 0 long-way edges, hub loop = 4 short arcs
(12°/26°/12°/27°), and the end-to-end `extrude_profiles` on the plate
now returns **status=healthy** (was "3 pairs of holes touch"). The
extrude guard (Round 30) stays — it is the safety net for genuinely
touching wires.

Next session checklist:
- Remove scratch_touch_analysis.cpp + its CMake entry before commit
  (kept until then as a diagnostic tool).
- Await user in-app verification: reload the wheel file → extrude the
  plate → healthy body, no refusal, hub/spokes continuous. Then commit
  (approval needed, no Co-Authored-By) — message should name
  cad_core_sketch_profile_test + the full test:core run.
- The user's "stupid surface detection algorithm" verdict: documented
  honestly — the walk now matches the drawn arcs.

## Round 32 — laser kerf offset: sharp arc corners + duplicate holes (2026-09-15, done — awaiting in-app verification)

User extruded the wheel successfully (Round 31 verified in-app), then
generated the laser gcode and hit 36 "A hole contour was skipped: A
hole contour self-intersects after the kerf offset" warnings — the
gcode was missing 36 of 40 hole cuts.

Root cause 1 (cam2d offset): `offset_closed_loop`'s arc-corner branch
assumed arc corners are tangent ("tangent by sketch construction") and
always drew a round join.  The wheel's trim corners turn toward the
offset side (right turns) — there the two offset curves cross ahead of
the corner, so the round join bulged into the stock, crossed the
neighbouring offset arc, and the self-intersection scan skipped the
whole hole.  Fix: compute the corner turn from the base tangents; when
turn·d < 0, miter-trim to the crossing of the two offset curves
(new line-circle / circle-circle intersection helpers, nearest the
corner, capped at 20·|d| so near-tangent corners can't spike); corners
that turn away keep the round join (rolling ball).  Also fixed
`append_round_join` to use |d| as the join radius — a signed radius
mirrored the arc onto the wrong side for negative offsets (kerf_side
"outside" on holes, conventional cuts) — pre-existing latent bug.

Root cause 2 (double cuts): with all holes cut, a new warning surfaced
— "36 selected profile(s) duplicate holes of other regions".  The
whole-sketch capture is supposed to skip standalone regions that
duplicate another region's holes, but `matches_hole` compared
sqrt(area/π) against the hole loop's mean point radius — for
non-circular holes (the user's lens-shaped petals) the two disagree
wildly, so every petal was captured twice (the saved op has
geometry_scope=sketch, 37 machining regions) and the generator traced
each petal a second time with the kerf offset on the WRONG side (into
the stock).  Fixes:
- generate-time: for sketch-scoped ops, drop the standalone outer and
  keep the hole cut ("...they are cut once" warning); explicitly
  selected regions keep the cut-both design (nested separate parts,
  Test 20 locks it) with the "may be cut twice" warning.
- capture-time: `matches_hole` now matches centroid + bounding box
  (the bbox is the discriminator for non-circular holes) so future
  whole-sketch captures don't record holes twice.

Tests:
- cam2d_test Test 14 (sharp arc corners miter-trim): lens hole (arc
  corners) — inward offset must not self-intersect, no join arcs at
  the tips, stays inside the lens; outward offset keeps 2 join arcs,
  stays outside; PLUS the user's exact wheel-hole literals offset
  cleanly at kerf.  Fail-before verified empirically via the scratch
  (SELF-INTERSECTS on the exact hole-4 arcs with the old code).
- cam_generators_test Test 68 (laser duplicate holes cut once):
  rect + circle, whole-sketch-scope capture of both → hole cut at
  9.9 exactly once, no 10.1 duplicate, "cut once" warning.
- cam_generators_test Test 69 (whole-sketch capture dedupes lens
  holes): rect + 2-arc lens → capture_profile_references_from_sketch
  keeps exactly ONE region (fail-before: 2 — the old radius heuristic
  misses lenses; real-world fail-before: the user's saved op with 37
  regions).

Gates: **49/49 C++ suites PASS**.  Scratch on the user's saved
project: 40/40 holes cut (was 4/40), warnings 108 → 73 (remaining are
pierce-placement notes: sharp arc corners pierce mid-segment),
toolpath 440 moves (each petal cut exactly once), extrude still
healthy.

Remaining pierce notes ("N sharp corner(s) excluded... Every corner is
sharper than the pierce threshold") fire one line per loop — dedupe
into a single summary line is a candidate polish, not scheduled.

Next session checklist:
- Await user in-app verification: regenerate the laser gcode → all 40
  holes present, no skip warnings, no double cuts; then commit with
  approval (no Co-Authored-By) — scratch_touch_analysis.cpp + its
  CMake entry must be removed first.

Round 32 addendum (pierce fallback + warning dedupe, same session):
the remaining pierce-note flood (72 lines) is now collapsed.  Two
changes: (1) the all-corners-sharp fallback scans ALL segments for
the longest edge and pierces mid-segment (arcs included — arc length
via offset_arc_sweep, mid at startAngle + sweep/2) — the old code
skipped arcs and fell through to the nearest corner vertex while the
message claimed "longest straight edge"; copy now says "longest edge".
(2) laser_generate collapses identical repeated warnings into one
counted line " (×N)" at the end (per-loop pierce notes otherwise
flood the Logs).  Tests: cam_generators Test 70 (two petal holes —
mid-arc pierce on the r=55 offset circle clear of all corners,
fallback + sharp-count warnings each appear once with ×2, no
"straight edge" copy).  Gates: 49/49 suites PASS; user's saved
project now emits FOUR warning lines total (dedupe note, 6-sharp ×12,
8-sharp ×24, every-corner ×36), 40/40 holes cut, extrude healthy.
Note: the app was running during the final rebuild — cad_core.exe
copy hit the known MSB3073 lock (harmless; test exes all rebuilt) —
the user must restart the app to pick up the pierce/dedupe core.
---
## Join-arc snap round (2026-09-13, after analyzing untitled-part2.nc)

The user regenerated: **untitled-part2.nc (1877 lines) vs
untitled-part.nc (3489)** — the face path + cleanup halved the file. File
analysis found the remaining noise: every G1 is followed by a **2-micron
G3 with radius 0.075 (= kerf/2) and 1.5–2° sweep** — degenerate
round-join arcs from `append_round_join`. They fire at REFLEX facet
corners where the miter crossing (distance ≈ d/sin θ) lands beyond the
short segment ends; convex corners miter at the corner point (t ≈ 1).
332 such G3s in part2.

Fix: `offset_closed_loop` now snaps the corner (current.end =
nextOffset.start) when |sweep| < 5° (kJoinSnapSweepRad) — the arc's
sagitta there is ~6 µm, far below the 150 µm kerf. Tests: cam2d Test 14
(reflex notch fixture, both sides of 5°: dy 0.02 → snap / dy 0.0225 →
one join in [5°,6°]) + cam_generators 8d (120-gon → ZERO arcs, pre-fix
it carried 120 degenerate joins). All 46 suites green.

Remaining in part2 after this fix (≈1545 lines): ~950 facet G1s ≥1 mm
(the mesh's own resolution) + ~320 micro-facets <0.2 mm at tight corners
(real model geometry). Optional next step: Douglas-Peucker polyline
simplification of the base loop at ~0.02–0.05 mm deviation.

## Douglas-Peucker round (2026-09-13, this machine, uncommitted)

- `cam2d.h/.cpp`: `simplify_polyline_dp(segments, epsilon)` — recursive
  DP over maximal runs of consecutive chained LINES; arcs are exact
  anchors (copied untouched, bound each run, so loop closure survives).
  A vertex drops only when its whole span lies within epsilon of the
  replacement edge (segment distance, `xy_point_segment_distance`).
  All-line loops form one cyclic run (closing edge re-emitted).
  `SimplifyStats { vertices_before, vertices_after }`.
- `laser/laser_generate.cpp`: wired into `plan_loop` after
  `cleanup_base_segments`, before the kerf offset — one choke point for
  profile outers, holes, AND face wires. `kDpSimplifyEpsilonMm = 0.03`
  (well below kerf/2 = 0.075 and arc_tolerance 0.05). Log line:
  "contour simplify: N points -> M (max deviation 0.03 mm)" (cam_laser).
- Tests: cam2d Test 15 (collinear chain collapses; both epsilon signs of
  a bulge vertex; arcs anchor runs + connectivity; closed all-line loop
  keeps corners/closure; zero epsilon = no-op). cam_generators 8d pin
  updated: 120-gon at r = 20 now posts `lines < facets` (pre-DP: one
  line per facet) and keeps ≥ facets/2 — the DP metric is the 2-facet
  span deviation r·(1−cos 3°) ≈ 0.027 mm < 0.03 mm at r = 20 (at the
  old r = 50 it was 0.069 mm and nothing simplified).
- **Join-snap threshold raised 5° → 10°** (kJoinSnapSweepRad, cam2d.cpp).
  WHY: DP re-spaces the surviving facet corners near 2·acos(1−eps/r) —
  ~6.3° at r = 20, eps = 0.03 — so the post-DP corners escaped the old
  5° snap and the degenerate-join noise class returned (8d saw 46 arcs
  at 6°). At 10° the snapped join's sagitta at kerf scale is still
  < 0.3 µm. Tests re-pinned: cam2d Test 14 (both sides of 10° — snap at
  θ ≈ 8.0°, dy 0.035, d 0.075; join kept at θ ≈ 11.4°, dy 0.05, d 0.15
  — d must be large enough that the miter crossing still lands beyond
  the 0.5 mm legs, else the corner miters instead of joining), Test 4
  (the 5.8° convex corner now snaps: 4 joins + 6 lines). All 46 suites
  green.

**User verification on the machine (binding):** RESTART the app (a
running `pnpm dev` locks cad_core.exe — MSB3073), select the mesh body's
top face → 2D Cut → Generate → check the Logs panel for the cleanup
counts → export (untitled-part3) + burn. Acceptance: no G3 noise, GRBL
runs it clean. With the DP round: regenerate (untitled-part4), expect
"contour simplify: N -> M (max deviation 0.03 mm)" in the Logs panel —
the acceptance test for the lost-steps/noise problem. After the 4.1.0
flash: re-upload the config (above), rejoin WiFi, re-zero XY, then burn.

## Machine state (all hardware verified in-hand)

- Old board MKS DLC32 (GRBL 1.1h) replaced by **MKS LS ESP32 PRO V2.1_002**,
  mainline FluidNC esp32s3-wifi, WiFi STA `192.168.1.19`. Was v4.0.3;
  **user is flashing 4.1.0 now (Timed-engine bug fixes)** — the flash
  erases the config, so re-upload after flashing, AS `/config.yaml`
  (the fresh build boots the default name; the old board used an
  alternate `$Config/Filename`):
  ```bash
  curl -F "path=/" -F "/config.yamlS=2234" -F "myfile[]=@C:/Users/PC/grbl_tools/laser-board.yaml;filename=/config.yaml" http://192.168.1.19/files
  ```
  Engine: the X/Y step pins (gpio.16/15, gpio.7/6) ARE RMT-routable on
  the S3 (RMT goes through the GPIO matrix — pins are NOT the problem).
  The blocker is firmware: FluidNC S3 RMT support was added in PR #1622,
  reverted in PR #1792, re-added in current rmt_engine.c — but the
  official builds still don't compile it. **Verified on the flashed
  4.1.0 (esp32s3-wifi, 2026-09-13): config.yaml with `engine: RMT`
  (2232 B) boots with the merged `$CD` dump showing `engine: Timed` —
  silent fallback, same as I2S_STREAM on 4.0.3. Runtime set also
  rejected ("Runtime setting of step_engine objects is not supported").
  RMT is dead on this board until someone compiles a custom S3 build.
  Final stack: `engine: Timed` + 4.1.0's Timed fixes + DP-simplified
  gcode.**
- Wiring: fully plug-and-play (DLC32 V2.1 shares XH connectors). Exceptions:
  - Dual-Y gantry: old PCB mirrored the Y2 pins, LS does NOT → swap BOTH
    phase pairs (A↔B) on ONE Y motor plug (verified working).
  - 2-pin power-switch port next to the DC jack must be jumpered (installed).
  - SPREAD jumpers ON (SpreadCycle — audible hum is normal).
  - No limit switches on this machine; Zero XY at the part corner before run.
- Live config: `C:\Users\PC\grbl_tools\laser-board.yaml` (uploaded to board):
  - `engine: Timed` — on v4.0.3, **I2S_STATIC caused "Configuration is
    invalid" error:152 on the S3 build; the I2S engines target the
    I2SO shift-register architecture and RMT needs physical pins this
    board doesn't wire — Timed is the only engine, on any version**.
    Runtime switch: `$X` then `$/Stepping/Engine=Timed` (case-sensitive).
  - X step/dir gpio.16/15, Y gpio.7/**6:low** (`:low` = direction invert —
    FluidNC inverts direction via the pin attribute, not a stepstick field),
    limits gpio.39/40 (unused), laser gpio.2, 80 steps/mm, 6000 feed,
    500 accel, `junction_deviation_mm: 0.03`, `arc_tolerance_mm: 0.05`,
    `planner_blocks: 60` (all tuned 2026-09-13, not yet proven by a full cut).
- HTTP upload protocol that works: `POST /files` multipart with `path=/`,
  `/<name>S=<size>`, `myfile[]=@<win-path>;filename=/<name>` (curl must use
  a Windows path — `/tmp` breaks; filename override is REQUIRED or the file
  lands under the local basename).

## First-cut failures (the open problem)

The job (`res/untitled-part.nc`, 3490 raw / 1875 filtered lines, 830 tiny
1°-step arcs) does not complete on ANY transport:

| Path | Failure |
|---|---|
| App USB (CH340, 115200) | FluidNC **error 36** "no offsets in plane" at ~line 468 — I/J tail of the arc line dropped. Old GRBL board had error 1 at the SAME line (same cause). |
| App TCP :23 | Board drops the connection at ~filtered line 862 (reproduced in check mode with the app's exact 127-byte window accounting). Board survives. |
| App WS :80 | Dies within the first ~3 holes. |
| LaserGRBL USB | Died ~raw line 1700 ("board died" = connection drop; board survives). |

Working theory, two stacked causes:
1. **CH340 USB has no flow control** (tiny FIFO) — 127-byte bursts drop bytes
   mid-line → the clean parse errors (36/1) at a repeatable spot.
2. **The dense file overwhelms FluidNC v4.0.3** (1° arc steps × tight
   tolerances → planner churn; user saw jerky motion right before failures).
   Connection drops at varying lines per transport; check-mode replay
   reproduced it over TCP.

Fixes applied so far: tolerance/planner tuning (above). Not yet verified.
**Discriminator test for the other station:** upload the .nc to the board FS
and run `$SD/Run=untitled-part.nc` (no host streaming). Completes → host
transports are the problem; dies → file/firmware. Also: stream a trivial
30-line square over each transport; try a FluidNC build newer than v4.0.3.

**Safety gap:** when a connection dies mid-job the board KEEPS CUTTING
(buffered lines + laser on). Hit Reset immediately. App bug: on link
EOF/error while a job is in flight, `gcode_sender.rs` run() just stops
reading — no abort, no loud error event. Fix alongside the React bug.

## React bug found 2026-09-13 — "Maximum update depth exceeded" (TCP)

- `apps/desktop-ui/src/app/GrblWorkspace.tsx` ~line 474:
  ```tsx
  embeddedProgram={
    loadedProgram?.source === "internal"
      ? { text: loadedProgram.text, label: loadedProgram.label }  // NEW OBJECT EVERY RENDER
      : embeddedProgram
  }
  ```
- `apps/desktop-ui/src/layout/CamGrblPanel.tsx` line 254:
  ```tsx
  useEffect(() => { if (embeddedProgram) setLoadedProgram(embeddedProgram); },
    [embeddedProgram]);
  ```
- Object identity changes every render → effect → setState → render → loop.
  TCP makes it hot: 5 Hz status events re-render the workspace.
- **Fix:** wrap the object in `useMemo(..., [loadedProgram, embeddedProgram])`
  in GrblWorkspace (canonical), or compare by content in the panel effect.

## Next-session checklist

1. Fix the React loop (useMemo) — verify by connecting TCP and watching for
   the warning to disappear.
2. Fix the connection-loss safety gap in gcode_sender.rs (emit error + abort).
3. Run the discriminator tests on the other station ($SD/Run, simple square,
   newer FluidNC).
4. CAM-side optimization (the real cam/laser-testing work): bigger arc spans
   (5–10°), merge collinear G1s, dedupe the 36 duplicate holes — a leaner
   file reduces load on every transport and fixes the jerky section.
5. First completed cut → calibration check (jog 100 mm vs ruler), laser power
   curve, then commit CAM changes with test coverage.

## Key files

- `apps/desktop-ui/src-tauri/src/gcode_sender.rs` — worker, ByteWindow(127),
  500 ms `?` poll, EOF handling gap
- `apps/desktop-ui/src/app/GrblWorkspace.tsx` — embeddedProgram loop source
- `apps/desktop-ui/src/layout/CamGrblPanel.tsx` — loop consumer (effect 254)
- `C:\Users\PC\grbl_tools\laser-board.yaml` — machine config (mirror of board)
- `res/untitled-part.nc` — the problem job (bounds 0..232.7 × 0..172.4)
---
# Active task: STEP import viewport perf — regression fix (2026-09-16)

> **Branch:** `step-import-viewport-perf` (checked out from origin — pushed
> from the other workstation). dev + 1 commit (873ff65, seam-analysis rewrite
> + step-2 pick threshold). Working tree clean on arrival.
> **Round 1 (this machine): oversized-import regression FIXED — decimated
> per-face pick proxies + projection routing. UNCOMMITTED; pending user
> in-app verification.**

## Round 1 — decimated face proxies + projection (2026-09-16)

Regression from step 2 (oversized imports > 8000 edges emitted NO face
pick entries): sketch-on-face placement and the Project tool on the board
both broke; both worked after step 1 (user-confirmed on the other station).

Fixes:
- Core `viewport.cpp` — oversized imports again call `enumerate_body_faces`,
  passing `decimate_pick_faces=oversized_import`; per-edge/per-vertex
  entries stay skipped (the 78k-line / 156k-sprite flood stays out).
- Core `body_face_helpers.inc` — `decimate_pick_faces` joins the
  `mesh_to_body` decimation condition (faces > 48 triangles only, small
  faces ship full). Planar faces emit the centroid fan (boundary strided
  to the 48 budget); NON-planar faces fall back to the strided subset
  (a fan through a curved surface's outer wire spans one cross-section
  and misses picks). Face ids + plane frames + surface kinds flow, so
  sketch-on-face / face selection / face features work again.
- UI `viewportFaceSelection.ts` — body-id clicks now project
  `step_import`/`iges_import` bodies (section/silhouette) like
  mesh imports.
- Tests `viewport_seam_enumeration_test` test 4 REWRITTEN:
  `test_oversized_import_decimated_face_proxies` — 900 boxes + cylinder
  + 100-gon prism compound (11103 edges): 5505 face proxies, every
  proxy ≤ 48 triangles, planar capped fan present, cylinder wall keeps
  surface_kind + radius witness. Verified FAIL-BEFORE (old gate → 0
  faces → suite red) / pass-after.

Gates: `pnpm core:build` + **50/50 suites** + `tsc --noEmit` clean.

Next-session checklist:
1. **In-app verification (binding, before any commit):** import the real
   PCB board STEP → (a) start a sketch on a board face, (b) Project tool
   → silhouette/section projection works, (c) payload stays bounded
   (Logs panel viewport event size; expect ~20 MB, not 47.5 MB), (d)
   small STEP imports unchanged (full face/edge/vertex picking).
2. Commit after the user confirms (no Co-Authored-By trailer).

## Key files (this branch)

- `native/cad-core/src/core/viewport/viewport.cpp` — oversized gate +
  decimate flag pass-through
- `native/cad-core/src/core/viewport/impl/body_face_helpers.inc` —
  fan/strided decimation, boundary cap, planar gate
- `apps/desktop-ui/src/app/viewportFaceSelection.ts` — step/iges
  projection routing
- `native/cad-core/tests/viewport_seam_enumeration_test.cpp` — test 4
- `STEP_IMPORT_VIEWPORT_PERF.md` — branch work notes (regression section
  updated)
---
# Active task: select-tool stale-delete race + marquee flood (2026-09-16)

> **Branch:** `fix/select-stale-delete` (from dev @ 4040c64). UNCOMMITTED;
> user verified the fixes in-app (right-click delete, sketch-point
> selector, circle dimension doubling) — commit awaits user approval.

## Round 7 — circle dimension doubling: the REAL root cause (2026-09-17)

Round 6's fix (remove the core's numeric /2) did NOT resolve the
doubling — "editing the circle dia alway double the real value".
TEMP DIAG stacks (dim_diag in useCadCore + Logs panel) showed the
cancel path (Escape) sending 10 → 20 → 40, one doubling per round.

Real root cause (code-proven): the document payload EMITS the
displayed value for circle_radius dims —
feature_to_payload_sketch_dimension_entries.inc multiplies value×2
when display_as != "radius" ("the payload carries the displayed
diameter", parser comment) — but the UI treated the payload value as
the RADIUS (dimensionValueDisplay.ts ×2//2 pair + cancel re-sending
originalValue.value). Removing the handler /2 (Round 6) left NO
conversion anywhere: payload diameter → UI → radius → grow ×2 per
round-trip. The pre-existing UI/payload disagreement also explains
the popup showing 4× the radius and the "mixed radius and dia" chaos.

Fix — ONE convention everywhere: IPC `value` = the DISPLAYED value.
- app/impl/sketch_dimension_update_command_handlers.inc: numeric
  branch halves circle_radius values again, gated on
  display_as != "radius" (Round 6's unconditional-removal reverted;
  the OLD unconditional /2 was itself the radius-mode bug). String
  branch: same display-mode gate.
- core/sketch/impl/dimension_expression_reify.inc: expression
  re-evaluation halves only in diameter mode (was unconditional).
- UI dimensionValueDisplay.ts: dimensionDisplayValue /
  dimensionCoreValue pass circle values through (doc value = the
  displayed value); only angle conversions remain.
- wiki/AI-CAD-Command-Language.md rewritten: value = displayed value
  (diameter by default, radius when display_as == "radius").

Regression tests (dimension_completion_test.cpp, +2):
test_circle_dimension_payload_carries_displayed_value (payload emits
×2 in dia mode, raw in radius mode, toggle round-trip) and
test_circle_expression_reify_respects_display_mode (dia-mode
expression → radius d/2; radius-mode → no halving — fails without the
reify gate). All 50/50 suites pass; tsc clean.

User verified in-app: "well looks like now it is working".

LESSON (hard): a vite dev serve IS type-stripped output + injected
preamble — the "June-era stale file" theory was a misread of esbuild
type-stripping (the inline source map's sourcesContent proved the
source was current). Before declaring stale serving, decode the
source map. Also: the temp dim_diag blocks in useCadCore.ts and
App.tsx are REMOVED.

## Round 6 — circle dimension radius/diameter double conversion (2026-09-17)

User: "the circle dimension ... has mixed radius and dia option and
when I edit the dimension either take radius instead of dia or the
other way around... during creation of the lower right one I
introduced 3.2 dia and it result 2 times smaller. I had to introduce
6.4 or something to make it 3.2."

Evidence from the saved file (laser board3.polysmith): circles all
r=1.6 (dia 3.2) while dim-circle-circle-138/-152 store value 3.2 with
display_as '' — the label renders value*2 = 6.4.

Root cause (code-proven): the `update_sketch_dimension` IPC handler
(app/impl/sketch_dimension_update_command_handlers.inc) divided
circle_radius NUMERIC values by 2 — but the UI's dimension editor
already converts display (diameter) → core (radius) before sending
(dimensionValueDisplay.ts dimensionCoreValue). Typed diameter was
divided twice (UI /2 then core /2 → radius = typed/4): typed 3.2 →
r 0.8 ("2 times smaller"), typed 6.4 → r 1.6 (the user's workaround).
Cancel also re-sent the stored radius and got halved. The core value
of a circle_radius dimension IS the radius (the solver enforces
radius == value).

Fix: the numeric branch no longer converts (comment explains); the
STRING expression branch keeps its /2 (expressions are authored as
diameters — the circle draft field is a diameter — and
reify_dimension_expressions.inc divides consistently).
Docs: wiki/AI-CAD-Command-Language.md — numeric value = radius
passed through; string expression = diameter.

Gates: core rebuild + 50/50 suites + tsc clean. In-app verification
(binding): edit a circle dim in diameter mode — typed 3.2 → dia 3.2
(label shows 3.2); radius mode — typed 3.2 → r 3.2; Escape/cancel
keeps the current radius; the stale 3.2-value dims in the saved file
retype cleanly (one edit re-syncs value = radius).

CORRECTED by Round 7 (below): this analysis was wrong — the UI/payload
convention disagreement was the real cause, and the Round-6 fix
doubled every Escape/Enter round-trip until Round 7 closed the loop.

## Round 5 — right-click select regression + sketch-point selector (2026-09-17)

User: "it works but now started to delete the lines again like
before" after Round 4. Cause: the Round-4 right-click replace-select
— a right-click on the SURFACE between the marquee'd circles flipped
the selection to the profile and the menu Delete killed the
perimeter. Fix: right-click opens the menu WITHOUT changing the
selection (opening a menu is not a selection action); the menu's
Delete always deletes the live selection; only when NOTHING is
selected does it first select the single clicked item (entity /
sketch point via select_sketch_point / profile) and then delete —
no snapshot ever rides the delete.

Second bug caught by the user ("Malformed vertex id: vertex-204"):
the fallback routed sketch vertex ids to the 3D select_vertex
("<body>:vertex:<n>" format). Fixed with a NEW onSelectSketchPoint
prop (select_sketch_vertex) wired App → ViewportPanel → menu actions
(viewportPanelTypes, ViewportPanel, viewportContextMenuActions).

User verified: "now it works". Fillet investigation followed
(separate — see Future work): the fillet rejection was correct
geometry (1 mm stubs cannot host r=2); after the user redrew the
corner it fit (max 2.034 mm).

## Future work recorded (2026-09-17, user-requested documentation)

1. **"Unify lines" tool** — merge collinear adjacent line segments
   (and co-circular arcs) into single entities. Motivation: STL/STEP
   projections and trims fragment contours into many small lines;
   the CAM cleanup already does this at generate time
   (cleanup_base_segments, cam2d) but the SKETCH keeps the fragments.
   Sketch-level merge must handle constraints/dimensions on the
   consumed segments + weld the joint vertices (same class of work
   as the zero-length cleanup in refresh_zero_length_line_cleanup.inc).
2. **Fusion-style consume-short-line fillet** — when one line is
   shorter than the fillet's trim distance, Fusion consumes it: the
   short line is deleted, the arc takes over to its far endpoint
   (welded onto the far vertex), the long line is trimmed. Needs:
   consume detection, constraint/dimension sweep on the consumed
   line, arc-endpoint weld to the far vertex id, fillet record
   remembering the consumed line for delete/undo restore (new
   optional payload field — forward-compatible), regression tests.
   NOTE: naive "allow trim == line length" is NOT cheap — the
   zero-length cleanup deletes the line AND the new fillet record
   (refresh_zero_length_line_cleanup.inc erases fillets referencing
   the deleted line). Until then: redraw short lines longer
   (accepted user discipline).
3. Zero-length / micro-line handling in sketches — generally fragile
   for CAD; to be addressed with the two features above.

## Round 4 — the user's selection rule, enforced everywhere (2026-09-16)

User: "the clicked-item snapshot only applies when nothing is
selected. I think this is stupid. Any selection action without Ctrl
should remove all the other items selected. I think this is the flaw
that we have combined with items that remain in state of selected.
I keep asking you to get rid of that phenomenon." — the recorded
Round 17 FIRST-PRIORITY semantics task, now implemented.

Changes:
- Core draw/trim/extend/update commands NO LONGER leave the new/
  affected entity selected (sketch_basic_entity_commands.inc 6 sites +
  sketch_circle_polygon_commands.inc circle+polygon +
  update_sketch_slot + sketch_trim_commands.inc +
  sketch_extend_commands.inc + sketch_update_geometry_commands.inc).
  The AUTO DIMENSION selection stays (line/rectangle/circle) so the
  dim editor still auto-opens.
- Core delete resolver: PLURAL lists win over the SINGULAR echo ids
  (the stale last-drawn entity used to join the delete set — "Delete
  on 2 clicked arcs deleted 9"). Singular falls back only when the
  plural list is empty. UI mirror in sketchSelectionDelete.ts
  (dedupeSelectedIds).
- UI right-click = a selection action: handleContextMenu replace-
  selects a single clicked sketch item when no Ctrl/Cmd/Shift is
  held, so the context menu's Delete ALWAYS acts on the live
  selection — the snapshot conditional (user: "stupid") is REMOVED
  (viewportContextMenuActions.deleteSketchSelection passes null
  unconditionally).
- Marquee additive: Ctrl/Cmd now also additive (was Shift only).
- Tests: test_draw_leaves_nothing_selected (line keeps the auto dim,
  circle keeps none/its auto dim) + test_delete_ignores_stale_singular
  _when_plural_present (via the load path). test_load_prunes_orphans
  re-pinned (explicit click-select instead of the draw auto-select).

Gates: core build + **50/50 suites** + tsc clean.

Next-session checklist:
1. **In-app verification (binding):** draw a line -> nothing stays
   highlighted; draw a rectangle -> no lingering selection; click an
   entity -> replaces; Ctrl-click -> adds; right-click an unselected
   entity -> it becomes selected, menu Delete removes the selection;
   marquee -> replace (Ctrl = add); Delete after drawing deletes
   nothing (nothing selected).
2. Commit after the user confirms (no Co-Authored-By trailer).

## Round 3 — the REAL bug: context-menu delete on the surface (2026-09-16)

User: "nothing changed" after round 2 (verified rebuild + restart).
The new rect command's select_diag logs during the reproduction
(07:51) showed the marquee selecting circles correctly and the delete
resolving ONLY circles — IT WORKS. The decisive delta was the
context-menu fix: with a live selection, the menu's Delete now passes
null (core resolves the selection at command time) instead of the
right-click snapshot. The user's right-click landed on the SURFACE
between the marquee'd circles — the snapshot carried the PROFILE, so
the delete removed the outside contour while the circles survived.
One-by-one worked because the right-click was ON the selected circle.

Fixes this round:
- viewportContextMenuActions.deleteSketchSelection: selection-aware —
  live selection -> null (empty ids); nothing selected -> the clicked
  item's snapshot. Ref type widened to accept null.
- TEMP DIAG select_diag logs REMOVED after the confirmation.

Gates: core build (compile + test exes; final copy blocked by the
running app — completes on the user's next core:rebuild) + **50/50
suites** + tsc clean. User in-app verification: "now it works" with
two marquee+delete cycles in the logs (circles only, profiles=0).

Next-session checklist:
1. Commit after the user confirms (no Co-Authored-By trailer).
2. Optional follow-up: the rect selection could skip construction
   circles too if the user ever complains.

## Round 2 — marquee selection moved INTO the core (2026-09-16)

Round 1 (batch command + Delete-during-drag guard) did NOT fix the
user's repro: the wrong delete persisted even though the marquee was
"done long time ago" — the bug was inside the multi-selection itself,
not a race. Core-side replay of every variant on the saved file (laser
board2.polysmith: 10 lines / 16 arcs / 150 circles / 155 profiles)
was CORRECT each time — the failure had to be in the UI's screen-space
marquee collection (stale scene data / projection math).

Fix: the marquee now resolves CORE-side.
- Core NEW command `select_sketch_rect { x1, y1, x2, y2, window_mode,
  additive? }` (DocumentManager::select_sketch_rect): sketch-local
  corners + the screen drag direction; window mode = fully inside,
  crossing mode = touching. Lines/arcs/ellipses skip construction;
  construction circles selectable (mirrors the old UI rules). Replaces
  or additive-toggles the entity selection, clears profile/vertex/
  dimension selections. Dispatch + commands.schema.json.
- UI `performRectangleSelect`: resolves BOTH drag corners to
  sketch-local coordinates via resolveSketchPlanePoint and sends the
  ONE rect command (no scene walk, no projection math). The old
  collectRectangleSelectionIds + its helpers are DELETED
  (selectionGeometry.ts now holds only the overlay + drag types).
  `batchSelectSketchEntities` hook removed (the select_sketch_entities
  core command + tests stay).
- Tests (cad_core_selection_test): `test_rect_select_window_and_crossing`
  (window mode picks only fully-inside circles; crossing mode adds the
  crossing divider) + `test_rect_select_then_delete_keeps_perimeter`
  (profile selected -> rect over circles -> empty delete removes the
  circles, perimeter survives — the user's exact regression).
- TEMP DIAG logs (select_diag) removed; scratch_board2_diag removed.
- Docs: wiki/IPC-Protocol.md + wiki/AI-CAD-Command-Language.md.

Gates: `pnpm core:build` + **50/50 suites** + `tsc --noEmit` clean.

Next-session checklist:
1. **In-app verification (binding, before any commit):** CLOSE the app,
   `pnpm dev` fresh; marquee over internal circles -> highlight
   near-instant; Delete -> circles gone, perimeter intact. Test both
   drag directions. One-by-one delete unchanged.
2. Commit after the user confirms (no Co-Authored-By trailer).

---

# TOOL LIBRARY WINDOW "STUCK" — FIXED (2026-09-18, uncommitted)

> **Branch:** `cam/tools`. **User report:** launching the tools menu
> opens a floating window that "gets stuck" — only killing the program
> got out.

**Diagnosis journey (all temporary diagnostics removed after):**
1. Core side verified healthy by direct repro: real `cad_core.exe` +
   the user's document + `cam_tool_library_list` → 0.5s, correct
   42-tool reply. No hang.
2. localStorage freeze-buffer + 1s heartbeat + input probe + rAF
   frame counter (survives a killed app; read back from the WebView2
   leveldb at `%LOCALAPPDATA%\org.sovezea.polysmith\EBWebView\...`):
   ticks never stopped, frames pumped at ~300/5s → **not a JS wedge,
   not a GPU stall**. Every click on the dialog area hit
   `CANVAS cad-viewport-canvas` — pure click-through.
3. Overlay geometry probe: `rect 0,0 1440x830 pos=fixed z=50
   **pe=none** hit@center=CANVAS`.

**Root cause:** `CamFloatingPanels` (App.tsx:4633) renders inside the
340px `pointer-events-none` floating-panel column (App.tsx:4203,
closes 4879). Every other panel in that column carries
`pointer-events-auto` on its root — the new tool-library dialog was
the one that missed the convention. It painted on top but inherited
`pointer-events: none`, so the mouse passed straight through to the
viewport canvas; only the keyboard (Escape) could reach it. The
"kill the program" step was never needed — Escape always worked.

**Fixes (CamToolLibraryDialog.tsx only, 13+/4-):**
1. `pointer-events-auto` on all three dialog overlays (library view,
   editor view, import preview) — the real fix.
2. Tool-list React key fallback `tool_id || guid ||
   "<number>-<name>"` — the 42 seeded shared tools load with
   `tool_id: ""` (catalog files carry no id); duplicate keys are the
   pattern that wedged the JS thread in the Edit-menu dropdown freeze
   (2026-09-17). Shared-tab rendering is now safe.

**Verified by the user in-app (2026-09-18):** "It works now and the
escape stays in cam" — clicks reach the dialog; Escape closes it
without leaving the CAM workspace (the earlier CAM→CAD report did not
reproduce).

**Gates:** `tsc --noEmit` clean. UI-only — no core rebuild needed.
**Diagnostics removed:** freeze buffer/heartbeat/input probe/frame
pump/boot restore (main.tsx back to committed state), dialog
lifecycle + overlay-probe logging (tool_library_diag).

## ROUND: operation panels bridge to the tool library (2026-09-18, uncommitted)

User: "the milling operation panels do not look like they have access
to the tools list... i chose drilling operation and the drop down I
have only 3mm default tool". Not a bug — the panels read only the
DOCUMENT library (the shared 42 live on disk), and the core auto-
creates its on-the-spot default (3mm drill) when the document has no
matching tool. The gap was DISCOVERY.

Fix (UI-only): new `CamToolPicker` in camPanelShared.tsx — the tool
dropdown + an always-visible "Tool Library…" ghost button that opens
the existing dialog + a hint when the document has no tools for the
operation. Wired `onOpenToolLibrary` through App →
CamFloatingPanels → buildOperationPanel into all 7 mill panels
(drilling/contour/pocket/face/adaptive/slot/engrave; laser panels
untouched). i18n keys cam.toolPicker.none/openLibrary. tsc clean.
User flow: picker → Tool Library… → Shared tab → Copy to Document →
the dropdown updates on its own (document prop).

AWAITING user in-app verification.

## ROUND: no more auto-created default tools + themed native selects (2026-09-18, uncommitted)

User: (1) the tool-library type-filter select renders WHITE (doesn't
follow the theme); (2) "the default tool is created added automatic
to the document... now that we have a full implementation is
confusing" — the core's on-the-spot "3mm drill (default)" /
"6mm flat endmill (default)" minting no longer makes sense with the
library + picker in place.

Fixes:
- Core session_cam_commands.inc: an operation with an empty tool_id
  now stays UNASSIGNED for mill/drill (the panel picker is the path
  to a tool); only LASER ops still auto-create their virtual default
  (laser panels never offer tool selection). Matching library tools
  are still picked automatically.
- Core cam_operation_update: an EMPTY tool_id is allowed ("not
  assigned yet") — previously every param edit threw "Unknown tool"
  before a tool was picked.
- Core cam_generate.cpp: empty tool_id → "This operation has no tool
  yet — pick one in the operation panel." (was the misleading "no
  longer exists").
- Test: test_drilling_creates_default_tool REPLACED by
  test_drilling_leaves_tool_unassigned (empty id, no minted tool,
  param update on the unassigned op succeeds, later library drill is
  picked automatically). Laser default-tool test unchanged.
- UI CamToolPicker: second hint "Select a tool for this operation."
  when tools exist but none is picked (cam.toolPicker.select).
- styles.css: color-scheme dark/light per theme — native select
  popups/checkboxes follow the app theme.

Gates: core rebuild clean + **54/54 suites** + tsc clean.
AWAITING user in-app verification (restart the app first — the
running core predates the rebuild).

## MERGED as PR #88 → dev @ c4fc0f5 (2026-09-18, user-approved)

All three verification rounds (tool window clicks, panel picker,
no-default-tool + themed selects) confirmed in-app by the user.
Committed as three checkpoints on cam/tools: f95d6b9 (pointer-events
fix + toolKey selection), 165ede6 (CamToolPicker bridge), 59b5b16
(no auto-minted defaults + color-scheme). Pushed, PR #88 squash-
merged to dev (c4fc0f5). Remote + local cam/tools deleted.

## ACTIVE: sketch/dimmensions — auto-dimension regression fix (2026-09-18)

Branch `sketch/dimmensions` from dev @ c4fc0f5. User report: the
auto-dimension preview window overlaps the line-end placement point
and swallows the click ("mouse pointer does not go through");
drag/slide jerkiness; arcs/ellipses get no good dimension during
preview. "It was fixed some time ago but regressed" — the a693745 /
f9da570 protections survived as logic but the 901d41f refactor
deleted their rationale comments, and the 2026-05-28 click-through
fix never covered the draft boxes (post-commit editor only).

Implemented (uncommitted):
- UI: draft badges pointer-events-none + render-loop proximity fade
  (160 px → 0.15 opacity, no per-move setState); focus-once guard in
  focusDraftField (kills the per-frame focus/select churn + I-beam
  flicker); rect-length box off the cursor; restored rationale
  comments.
- Arc: radius field (circumradius / center distance by mode), real
  radial preview dimension (shared computeArcPreviewGeometry),
  typed radius reshapes draft + commits; post-commit circle
  convention (auto dim deleted unless typed; expression applies via
  core update_sketch_dimension arc_radius path).
- Ellipse: radiusX/radiusY preview boxes (UI-only; typed values
  drive draft + commit; no persistent dim — core has none).
- Core: sketch_curve_polygon_emit.inc arc block explicit-first /
  auto-fallback (mirrors the circle fix).
- Tests: dimension_completion_test — arc auto-dim emitted
  (fail-before/pass-after verified) + radius update drives
  endpoints. Render-loop group rebuild cache added.

## ROUND 2 (2026-09-18): arc draft double-window investigation + fix

User report: during three_point arc creation (first point placed,
dragging to the second end) TWO dimension windows appear — one
non-editable showing the real distance "as info", one floating input
whose typed value is ignored. Full investigation done ("do not trust
anything — old and new code mixing"):

- **Old window** = `renderChordDraftDimension` in
  `draftPointerPreview.ts`: a scene-rendered dimension (extension
  lines + arrows + sprite label) between the first point and the
  cursor during three_point stage 1. Scene geometry, not HTML — never
  editable. Predates the draft-dimension session system; was never
  removed when the HTML badge was extended to arcs.
- **New window** = the `DraftDimensionFieldEditors` HTML badge
  (arc field = `length`), anchored at the first click.
- **Ignored value** = Enter at stage 1 was a silent no-op
  (`commitDraftDimensionSession` returned early without a
  `secondPoint`).
- Mixed-state evidence: wiki/log claimed arc field `radius` + a real
  radial scene dimension — the code has neither (field is `length`,
  `draftDimensionPreview.ts` returns no arc geometry); stale comments
  in `draftDimensionScreenPosition.ts`; temporary diagnostics
  (`draft_trace`, main.tsx localStorage crashlog) left in; duplicated
  line in the context-menu cancel. The pointer-events-none + fade
  work from the first round had already been reverted in-tree
  (click-through let the finishing click commit the draft mid-edit).

User decisions: stage 1 and stage 2 both = the editable badge only.

Implemented (uncommitted, UI-only):
- `renderChordDraftDimension` DELETED (function + call) — one window.
- `advanceArcDraftSession` extracted in draftCommit.ts (typed-chord
  re-projection + center_start_end lock clear), shared by the click
  commit and a new Enter path: **Enter at stage 1 places the second
  end at the typed distance** (previously nothing happened).
- Cleanup: draft_trace diagnostic removed, duplicated line fixed,
  stale comments corrected, unused "radius" screen-position key
  removed. main.tsx crashlog kept (ellipse crash not yet verified
  fixed). Wiki (Draft-Dimension-Visualization + Implementation-Log)
  amended to match the real code. Radial scene dimension for arc
  stage 2 deferred.

Gates: tsc clean. Full core build + test:core running (closes the
round-1 open gate on the emitter change).
AWAITING: suite result + user in-app verification (arc draft shows
ONE badge; typed value reshapes the draft; Enter places the second
end; no uneditable duplicate window).

## ROUND 3 (2026-09-18): radius badge restored + readout-replace typing

User: "the first dimension works but the second one (radius) does
not even show up" + typed digits appended to the readout. Fixed:

- Arc fields = ["length", "radius"]. Radius badge appears from
  stage 2 (circumradius for three_point via computeArcPreviewGeometry,
  center distance for center_start_end), anchored at the arc center,
  hidden when collinear/at stage 1.
- Typed radius reshapes the draft: three_point apex moves along the
  chord bisector to the typed circumradius (R ≥ c/2 guard, side
  preserved); center_start_end rescales session.secondPoint + clamps
  the end. secondPoint reshape flows through adjustedArcSecondPoint +
  commitArcDraft + Enter commit.
- First keystroke over a live readout selects it first → typing
  replaces instead of appending (all tool badges).
- Post-commit: applyArcExpression (was falling to the polygon
  branch!) + shouldDeleteArc honors the radius field.
- All 54 C++ suites pass (core untouched this round); tsc clean.

AWAITING user in-app verification: stage 2 shows BOTH badges (chord
+ radius); typing into either replaces the readout and reshapes the
draft; typed radius survives the commit (three_point + center modes).

## ROUND 4 (2026-09-18): stage-1 typed length executes instantly

User: radius badge works, but "the first dimension is not executed
instant like the second one". Root cause: at stage 1 the typed length
re-projects the aim along (current − start) — with the cursor still
at the first click (or snapped onto it) the direction is ZERO and the
reshape was a no-op; the value only executed on the next mouse move
(the lock re-applied it along the mouse direction). The stage-2
radius badge never hits this (geometry always exists). Fix: a
degenerate aim direction defaults to +X — same convention as the
line tool's angle field (degenerate angle = 0°). tsc clean.
AWAITING user in-app verification: click the first point, type a
length immediately (no drag) — the draft must extend instantly.

## ROUND 5 (2026-09-18): radius field must never silently ignore a value

User: "does not care what value I put in the second window... Enter
takes the original value". Root cause: the three_point circumradius
can never be smaller than HALF THE CHORD (both ends are fixed), and
the radius branch silently ignored any typed radius below that —
no live reshape, Enter committed the untouched geometry. Verified
with a temporary headless vitest suite (6/6 passed; removed after):
the reshape math itself was correct for valid values.
Fix: the apex clamps to the closest possible arc (a semicircle) so
the draft ALWAYS responds immediately, and
`handleDraftDimensionChange` logs a structured warn ("Arc radius X
is smaller than half the chord (Y) — clamped to a semicircle")
explaining why badge and geometry differ. tsc clean.
AWAITING user in-app verification: type a radius larger than half
the chord → instant reshape; type a smaller one → the arc clamps to
a semicircle + a warn appears in the Logs panel; Enter commits the
visible geometry.

## MERGED as PR #89 → dev @ 0edb147 (2026-09-19, user-approved)

User verified in-app ("it works now") after the round-5 clamp +
warn. All temporary diagnostics removed before commit (radius change
trace, arc commit trace, main.tsx localStorage crashlog block; the
pre-existing DiagnosticErrorBoundary class stays — it was committed
at HEAD). Committed ea26472 on sketch/dimmensions (16 files, no
Co-Authored-By trailer), pushed, squash-merged as PR #89 → dev
(0edb147). Remote + local-remote refs deleted. The LOCAL branch
sketch/dimmensions still exists on disk (user is on it) — delete it
after switching. Untracked user data left alone: projects/laser
board/, projects/part-stefan-new.polysmith, tmp-camschema.cjs.

## STEP import fidelity + viewport rendering (2026-11-18, merged to dev)

Merged as `221aef65` on `dev` (from `fix/tangent-drag-and-t-junction`):
per-part STEP bodies, per-face colours, the studio shading rig, and the ink
lift. Full findings and the open list are in
`wiki/STEP-Import-And-Viewport-Rendering.md`.

Done: one body per solid named from XCAF; face/solid/part colour resolution
(24,375 of 24,375 faces, 50 colours); `Surfaces` body for faces outside solids;
renormalized core normals; per-body adaptive tessellation (0.25 rad, linear 1 %
of the diagonal clamped to 0.02-0.1 mm); per-vertex colours (metalness 0);
SolidCraft's three-light + Reinhard studio rig, no ambient/env/shadows; engraved
ink lifted per body by measured recess + 30 um; black-dominant bodies treated as
unstyled; import busy overlay.

Open, in order: (1) USB-A/USB-C stamped detail still does not read - isolate one
housing and dump its faces rather than another global shading change; (2)
per-material PBR (conductor brass, clear coat) is the last structural gap vs
SolidCraft; (3) compress the B-rep snapshot on save (project is 34.6 MB, 99.5 %
snapshot, zlib already vendored) once the document format is final; (4) keep both
the snapshot and the original STEP for provenance - do not switch to a file
reference; (5) cut extrude does not make a hole on an imported body (cylinder
body can be added) - modelling bug, needs its own round; (6) perspective camera
last.

## 2026-11-18 - face pick and primitive-body booleans (three defects, measured)

Branch `fix/face-pick-and-cut-extrude`. Three real bugs behind "I cannot select
this surface" and "the cut does nothing", each measured on the ESP32-P4C5
carrier before being touched:

1. **Face pick lost to a world-space edge tolerance.** `pickModelTarget` tested
   edges before faces with `raycaster.params.Line.threshold = 1.2` - world
   millimetres, so on a PCB it was the size of a part: 17,304 of 17,660 planar
   faces (98 %) had their centre within 1.2 mm of an edge, on all 1,092 bodies.
   Now `EDGE_PICK_TOLERANCE_PX = 5` screen pixels (zoom-derived,
   `edgePickToleranceWorld`), leaving ~10,000 faces reachable, and a regression
   test (`sceneTargetPicking.test.ts`, fails at 1.2 mm, passes at 5 px).
2. **A boolean consumed a box/cylinder and left it with zero faces.** The legacy
   primitive emitter skips consumed features, and `append_cached_body_topology`
   also skipped those body kinds - so nothing published faces. Measured: cut on a
   cylinder gave `1 body, 0 faces`. Faces are now enumerated whenever the
   primitive emitter will not supply them.
3. **A cylinder's faces were one radius off its solid.** The solid is centred on
   its axis `(-r,-r)..(r,r)`, the analytic faces assumed the corner-origin box
   layout `(r,r)`, so a sketch on the "top" face landed on the rim and a cut
   removed nothing. The viewport was corrected to the solid's placement (no
   geometry moved, so no CAM/drawing golden changed). Verified: cylinder + circle
   + cut = 4 faces with an `r=2.5` hole wall.

Still open: primitives after the first are laid out in a row by the viewport
(`current_x_offset`) while their OCCT shape sits at the origin - measured one
slot (30 mm) apart for a second box, so booleans on it still miss. Baking the
layout into the shape was tried and reverted: it moved every multi-primitive
document's solid and broke five CAM/drawing suites. The fix is a stored position
in `BoxFeatureParameters`/`CylinderFeatureParameters` - a document format change,
needs approval. Details: `wiki/STEP-Import-And-Viewport-Rendering.md`.

### Follow-up the same day: "core did not respond to undo_end_group"

Not a dead core - a clock. Every awaited command had a flat 10 s deadline and the
core runs commands strictly in arrival order; importing this board's STEP takes
11.9 s, so an `undo_end_group` queued behind it was answered at 11.9 s, 100 ms
after the import finished, and the app had already failed it. Fire-and-forget
call sites turned that into an unhandled rejection.

- `cadCoreClient.ts`: the deadline is now core-idle based
  (`shouldFailPendingCommand`, 10 s of silence, 300 s cap) and every core event
  (including progress logs) resets it; `subscribeCoreActivity` shares the signal.
- `cadCoreStore.ts`: the four `await*Change` helpers (4 s flat, same flaw) use it
  too - 10 s of silence, 30 s cap.
- `feature_command_handlers.cpp`: five undo-group/settings handlers could answer
  nothing at all (they replied only when a document existed; `set_undo_limit`
  with no document was silent even on success). They now always reply via
  `reply_with_document_or_error` (`NO_ACTIVE_DOCUMENT` when there is none).
- `ViewportPanel.tsx`: the two fire-and-forget undo-group calls catch and log to
  the Logs panel instead of leaking an unhandled rejection.

### And: the core was being started twice

The dev log showed two "Starting cad_core from ..." lines with "cad_core already
running - restarting with the current binary" between them. StrictMode (dev) runs
mount effects twice, and `useAppLifecycleEffects` starts the core whenever
`status` is idle/stopped - the status flip is asynchronous, so both invocations
saw "idle" and each reached Rust as its own `start_cad_core`; the shell restarts
a running core by design (dev loop picks up a rebuilt binary), so the first core
was killed a few milliseconds after launch. Fixed with `coalesceAsync`
(`src/lib/coalesceAsync.ts`, 3 tests): `start` is now a module-level coalesced
function, so concurrent calls await one launch, a failed launch is retryable,
and the guard survives the StrictMode remount.

### And: imported colours were painted twice, the second time unlit

`ESP32-P4C5-Module_Enclosure_4inch_Front_V1.0.step` rendered as a flat sheet
while SolidCraft showed a shaded grey part. Cause, measured on the payload: all
158 faces carry `appearance_color "#FFFFFF"`, and `applySolidFaceVisualState`
filled each face with `opacity: 1` using a **MeshBasicMaterial** (unlit). The
colour already lives on the body - bodymesh per-vertex colours from the same
`face_colors` table, plus the lit body material - so the fill is now
highlight-only (0 idle / 0.08 hover / 0.5 selected). 1,083 of 1,092 board bodies
keep their paint from the mesh colours; the 9 without mesh colours have no
coloured faces either. Regression test `visualState.test.ts`. Offline shading
preview (numpy rasteriser reproducing the rig) lives in
`.tmptest/shading-preview.py` - promote to `tools/` if the shading work
continues.

### Follow-up: "colours are dull" - the importer stripped the file's black

Not lighting. Two rules in `step_import_helpers.cpp` (solid-level near-black, and
>=90 % near-black faces) turned a body's black into "unstyled" so it fell back to
the theme grey. They were added when the opaque UNLIT face fill hid black shells;
with that fill gone the shading is real and the file's black is correct. The rule
was hitting the PCB itself (#0D0D0D) and repainting the substrate light grey -
which is the whole washed-out look. Removed both: the board body is `#0D0D0D`
again and all 24,373 faces carry a style (0 colourless bodies, was 9). Verified
with the offline renderer against the SolidCraft reference. Roughness of the
vertex-coloured body material 0.65 -> 0.5 to match SolidCraft's default surface
(metallic 0, roughness 0.5, ior 1.5). Core suites 93/94 (stale exe only), UI
64/64.

### The dots on an imported part were vertex pick targets

264 small spheres (0.25 mm) on the enclosure - one per body vertex, so vertices
can be picked for projection/snapping - painted at idle opacity 0.95. They are
pick targets, not geometry: idle is now opacity 0, hover blue, selected orange.
Still raycastable, so vertex picking / CAM origin snap / WCS pick are unchanged.
UI 66/66.

### Two more from the same session

- **`window.confirm` is a broken shim.** tauri-plugin-dialog replaces it with
  `invoke("plugin:dialog|confirm")`, a command plugin-dialog 2.7 no longer has
  (allow-confirm/allow-ask are aliases of `message`) - so every call threw
  "dialog.confirm not allowed. Command not found" as an unhandled rejection, and
  because the shim returns a Promise (always truthy) the destructive branch ran
  anyway. `lib/confirmDialog.ts` wraps `ask()` (the `message` command) and treats
  a dialog that cannot be shown as "no"; all four call sites await it.
- **"OCCT failed to create an extruded shape" was not OCCT.** Only
  `validate_occt_shape` throws it, and only when the parameters have no profile
  ids - which `update_extrude_profiles` creates on purpose when the panel
  deselects every surface. Moving the depth slider then re-validated the emptied
  feature and threw. `update_extrude_depth` now skips validation when there is
  nothing to extrude (`has_extrude_profile`); polygon profiles had the same hole
  ("requires at least three profile points"). New C++ regression test
  `test_depth_update_tolerates_an_emptied_extrude`.

### An imported file is ONE operation (higher-level entity)

The provision existed and the importer did not use it: `FeatureEntry::operation_id`
groups one commit, `featureTimelineBlocks` folds a group into one row, and
`delete_feature` deletes the group as one undo step. `import_commands.cpp` now
stamps every body of one import (including the loose-face surface body) with one
operation id = the first body's feature id.

Measured on the ESP32-P4C5 carrier: 1,092 bodies, 1 distinct operation id, the
timeline shows ONE row, deleting any single body removes all 1,092 in one step,
and one undo restores all 1,092.

New UI: viewport right-click on a body offers "Find in Timeline" (selects the
owning feature; the timeline now scrolls the active row into view) and
"Delete Body"/"Delete N Bodies" (confirm names the body count:
`contextMenu.deleteBodyGroupConfirm`). New i18n keys under `contextMenu`.
Remaining, same shape, no new document concept: grouping in the hierarchy panel,
hide/show + material at group level, export/save-copy for the group.

### React hook order is a build gate now

A `useRef`/`useEffect` below `FeatureTimeline`'s `if (!document) return null;`
unmounted the whole UI ("Rendered more hooks than during the previous render")
while tsc and 67 unit tests were green. Fixed the component, then closed the
class: root devDeps `eslint` + `@typescript-eslint/parser` +
`eslint-plugin-react-hooks`, `eslint.config.mjs` (rules-of-hooks = error,
exhaustive-deps = warn, 50 warnings across 401 files), and
`scripts/lint-hooks.mjs` which lints the tree AND self-checks that a hook after
an early return is still reported. `pnpm lint` = architecture greps + hooks;
documented in AGENTS.md. Proven: reintroducing the bug made `pnpm lint:hooks`
exit 1 with two errors on the exact lines.

Then all 50 `exhaustive-deps` warnings were triaged to zero: two real fixes
(Insert View preview posted to the previous sheet when the drawing/sheet changed
mid-preview; `buildCamOperations` now takes the operations list so its memo depends
on what it reads), structural fixes (`finishCamProfileRepick` behind a ref,
`DocumentHierarchyPanel`'s seven memos keyed on a memoised `features`, drawing
sheet fit and plane-redefine pick keyed on plain values), a one-line reason on
each deliberate omission, and five stale pre-existing disables removed. Gate is
now 401 files / 0 errors / 0 warnings with no unused directives, so the next
warning is a signal.

### Browser: the import is now a node (not 1,092 rows under Bodies)

`DocumentHierarchyPanel` grouped nothing: STEP bodies (kind `step_import`) are in
`BODY_KINDS`, so the whole assembly landed in Bodies and the import itself had no
entry — nothing to select/hide/delete as a whole, while the timeline and the core
already treated it as one operation. New `layout/documentHierarchyGroups.ts`
groups the features sharing one `operation_id` into one node: file-name label
(from the feature summary), "N bodies", expanded by default with a chevron to
fold it, its bodies listed under it (each with its own eye and context menu), one
bulk visibility toggle
(`onSetFeaturesVisibility` in AppSidebar), and imported bodies removed from
Bodies. Five unit tests; 72 UI tests; lint 0/0.











