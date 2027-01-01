# Hatch boundary inventory

This inventory records hatch source and topology after H1, DXF/DWG
hatch import status after H2, source-preserving export/reopen work
for H3, and hatch transform/action work for H4. H2 is implemented on
`cursor/offset-hatch-import-4f9f`. H3 is in progress on
`cursor/offset-hatch-reopen-4f9f`. H4 is in progress on
`cursor/offset-hatch-transform-4f9f`. It does not close H or advance
H1–H5 credit. A passing subset of hatch cases is not H closure.

H1 requires retained degree, knots, weights, periodicity, edge direction,
full-multiplicity limits and source-to-loop association for multiple edges
and holes. It also requires preservation or explicit refusal at unsupported
geometry, and it forbids welding a representable gap or inserting a
synthetic chord.

H2 traces DXF and DWG `addHatch` through file status. A lost hatch must
not leave a successful import. Loops and ownership are staged before
attachment.

Parent hatch head is `cursor/offset-hatch-import-4f9f` at
`d0098d73c0a39cc22743999e119ca27b6a999c31`. H1 parent is
`cursor/offset-hatch-boundary-4f9f` at
`29c03485f158706a71b1e751c014e4f4e44fec91`. Parent retained-dimension
qualification is `cursor/offset-retained-qualification-4f9f` at
`5cc363b1b4ec47741bcc3e69a129e51a3f690c06`. D remains open. This hatch
inventory is independent of D.

## Current source and topology

| Boundary | Current behavior | H1 requirement |
| --- | --- | --- |
| Closed rational spline source | `update()` keeps degree, knots, weights, closed flag and control-point count | Retain those source fields |
| Closed polynomial spline source | `update()` keeps degree, knots and the closed flag; weights stay 1 | Retain those source fields |
| Rational vs polynomial loci | After `update()`, the kept sources still produce distinct stroke samples | Keep independent loci |
| Validated loops | `validate()` keeps an `RS_Spline` edge and does not replace it with chord lines | Do not insert a synthetic chord |
| `exportLoops` of one closed spline | The exported loop clones the source spline | Preserve the source |
| `exportLoops` of one spline plus a line remainder | The exported loop clones the source spline and the source line | Preserve mixed source edges |
| `exportLoops` of two spline loops | Both exported loops clone their source spline edges | Preserve every spline edge |
| `exportLoops` of mixed ellipse and line edges | The exported loop clones the authored ellipse and lines, including direction | Preserve mixed source edges |
| Outer loop and hole | Source keeps two containers; `countLoops()` is 1 and `countAllLoops()` is 2 | Keep source-to-loop association |
| Reversed rectangle edges | Validate succeeds; source start and end stay in the authored direction | Keep edge direction |
| Exact coincident joins | Validate succeeds when each axis of the two joined endpoints coincides within 8 ulps of that axis | Keep coincident joins |
| `5e-11` rectangle gap | `validate()` refuses; source endpoints stay at the authored gap | Never weld a representable gap |
| `5e-11` origin gap on a rectangle that also reaches `1e6` | `validate()` refuses; the far corner does not widen the origin join; source endpoints stay at the authored gap | Never weld a representable gap |
| `5e-11` gap when the joined endpoints sit at `1e6` | A closed rectangle from `(1e6, 0)` to `(1e6+4, 3)` validates. The same rectangle whose last edge ends at `(1e6, 5e-11)` refuses; source endpoints stay at the authored gap | Never weld a representable gap |
| `1e-6` rectangle gap | `validate()` refuses with `HATCH_INVALID_CONTOUR` | Explicit refusal is allowed |
| Nonfinite edge | `validate()` refuses without a valid fill | Explicit refusal is allowed |
| Near-flat bulge whose arc endpoints miss the neighbouring vertices by more than the per-axis 8-ulp bound | `validate()` refuses and leaves the source edges unmoved | Never weld a representable gap |
| Copy, paste and clone of a closed spline hatch | Keep degree, knots or weights, and the closed flag | Keep retained source through copy |
| Import `snapSplineEdgeEndpoints` | Leaves a nonzero `LC_SplinePoints`–line seam open | Do not weld a representable gap |
| Full-multiplicity limits | Retained `RS_Spline` degree stays in `1..MaxSupportedDegree` (6); a closed spline keeps its stored knot vector, including the wrapped repeats | Specify retained limits |
| DXF/DWG save and reopen of mixed edges, holes and multiple splines | H3 cases on this branch reopen mixed ellipse–line sectors, holes, and two spline loops in DXF and DWG. Coordinator verification is still required | H3, not H1 closure |
| Hosted platform CI | Unavailable without an official pull request | Record exact-head CI when a PR exists |

Join coincidence is 8 ulps of each axis of the two endpoints being joined.
Each axis scale is at least 1, so origin evaluation noise still joins.
A far vertex on the same loop, and a large coordinate on the other axis,
do not widen that bound. `hatchTolerance` remains the fill and
classification band. It is no longer a weld window. A `4 x 3` rectangle
still has `hatchTolerance` `1e-8`, and a `5e-11` gap is refused on that
rectangle, on a rectangle from `(0,0)` to `(1e6, 3)`, and on a rectangle
from `(1e6, 0)` to `(1e6+4, 3)` whose last edge ends at `(1e6, 5e-11)`.

## Hatch import status

Chosen H2 behavior:

- Object level: refuse the failed hatch. Do not attach it. Keep existing
  entities and later valid siblings, including hatches and lines in the
  same block or a nested block.
- Whole file: `fileImport` returns false when any hatch was lost.
  `lastError` names the lost hatches. `lastErrorCode` is
  `DRW::BAD_READ_ENTITIES`. `commandMessage` reports the same text.
- Partial import: siblings stay in the drawing. `RS_FileIO` calls the
  error callback with `partial=true` when the graphic is not empty.
- Staging: `addHatch` builds the hatch with a null parent, fills loops,
  updates while detached, then `setParent` and `appendEntity` only after
  a successful update.
- Empty loops, an unsupported spline degree, a failed edge build, and an
  open `5e-11` seam refuse before attachment. Import snap still leaves a
  nonzero spline–line seam open, so that hatch now fails file status.
- `HATCH_TOO_DENSE`, `HATCH_TOO_SMALL` and `HATCH_PATTERN_NOT_FOUND` keep
  the hatch. Those fills stay in the drawing.

| Import case | Current behavior |
| --- | --- |
| Valid DXF or DWG hatch plus a sibling line | Import succeeds; hatch and line stay |
| DXF or DWG hatch with a `5e-11` rectangle gap | Hatch refused; sibling lines stay; file status fails |
| Empty hatch boundary | Hatch refused; sibling line stays; file status fails |
| Degree-4 hatch spline edge | Hatch refused before attachment; sibling line stays |
| Closed spline–line hatch | Import succeeds |
| Spline–line hatch whose line starts at `5e-11` | Hatch refused; sibling line stays; file status fails |
| Valid hatch, refused hatch, later valid hatch | Two valid hatches stay; file status fails |
| Refused hatch in a block | Insert and block line stay; block hatch is absent; file status fails |
| Refused hatch in nested `INNER`/`OUTER` blocks | Outer insert and line stay; inner hatch is absent; file status fails |
| Existing line, then a gapped hatch import | Existing line stays; undo cycle count stays unchanged |
| `RS_FileIO` callback on a gapped hatch plus a line | Callback sees `partial=true` and a hatch error |

## Hatch export and reopen status

H2 remains in force: a lost hatch fails file status, and a refused hatch
is not attached.

H3 keeps authored source edges through clone, move, loop extraction and
export. `exportLoops` still takes depth and order from the extracted
tree. When a source container has the same edge count as an extracted
loop, export clones that container. When one source container holds an
island, export clones the matching source edges into each extracted
loop. Ellipse hatch export writes polar angles from the authored
endpoints, then picks a nearby degree whose reader reconstruction stays
closest to that endpoint. A wrapped source sweep writes the unwrapped
end angle. Adding 360 degrees does not move the reconstructed endpoint.
DXF and DWG reopen restore a control-net hatch spline as `RS_Spline`
with the file degree, knots, weights, closed or periodic flag, and
control order. Fit-point-only hatch edges stay `LC_SplinePoints`.
A closed spline whose source closed and periodic flags were both false
reopens with the periodic flag set, because hatch export writes both
bits. `isClosed()` stays true. The join rule is unchanged.
This does not weld a representable gap and does not insert a synthetic
chord.

| Reopen case | Current behavior |
| --- | --- |
| Mixed elliptic sector, including 20/130 clockwise and 200/340 counter-clockwise | Source import keeps the hatch; DXF reopen keeps the hatch and the sector area |
| Wrapped 250/560 elliptic sector | Source import keeps the long sweep; export writes the unwrapped end; reopen keeps the hatch |
| Mixed spline and line | DXF and DWG reopen restore the `RS_Spline` degree, knots, weights, open flag and edge direction; the independent locus stays |
| Fit-point-only spline hatch | DXF import keeps the edge as `LC_SplinePoints`; a control-net spline hatch still imports as `RS_Spline` |
| Closed spline with both source flags false | Hatch export writes closed and periodic bits; reopen sets the periodic flag; `isClosed()` stays true |
| Rectangle island in one source container | Export writes two loops; DXF and DWG reopen keep two loops and area 32 |
| Outer loop and hole | DXF and DWG export write two paths; reopen keeps two loops and area 32 |
| Two spline loops, rational and polynomial | DXF and DWG reopen restore degree, knots, weights and the closed or periodic flag on every spline; independent loci stay |
| Clone, then DXF save and reopen | Mixed spline–line hatch stays as `RS_Spline` plus the line |
| Move, then DXF save and reopen | Mixed elliptic sector stays |
| `5e-11` rectangle gap | Hatch refused; sibling lines stay; file status fails |

## Unsupported rows

- A near-flat polyline bulge whose reconstructed arc endpoints miss the
  neighbouring vertices by more than the per-axis 8-ulp bound is refused.
- Hosted platform CI on this branch is unavailable without an official pull
  request.
- Fit-intent decisions that need a maintainer are unchanged.
- `librecad_tests "[lc-hatchfix]"` still fails the ODA MPOLYGON DWG
  import. That hatch was already dropped on the H1 parent. H2 returns a
  failed file status for the lost hatch. The elliptic-arc sector cases
  now reopen.
- Fit-point-only hatch spline edges still import as `LC_SplinePoints`.
  Control-net hatch spline edges reopen as `RS_Spline`.
- A closed spline whose source closed and periodic flags were both
  false reopens with the periodic flag set, because hatch export writes
  both bits. `isClosed()` stays true. The join rule is unchanged.

## Transform and action

H4 stages every requested move, rotate, rotate2 and moveRotate copy of
one source before publication. A second-copy failure refuses that
source, keeps the original in both keep-original modes, and reports
the refusal on the command line. A successful independent sibling
still publishes. Preview does not publish a refused copy. A dense
ANSI31 hatch loaded from the source pattern tree stays
`HATCH_TOO_DENSE` and still moves. Missing-pattern and disabled-update
hatches remain movable. Mirror and stretch stay on their own paths.
Move does not change relative zero or report success when the hatch
transform fails. A staged hatch whose area is not finite is refused.
A single max-offset copy publishes nothing, keeps the original in both
keep-original modes, and reports `Hatch transform refused`. Two copies
of that offset also publish nothing.

H remains open. Closed-spline source retention, rectangle joins, hatch
import refusal, source-preserving reopen cases and staged hatch
transforms do not close H1–H5.

## Qualification receipt

These commands ran on code and test SHA
`b20b9c06a87a7ece1fa753869fd09042ce4c11e3`, parent H3 head
`fc6903ac4f800d1d2a7a1398f6fc04b66ce102a2`. This receipt does not close H
or advance H1–H5 credit.

Platform: Darwin arm64, macOS 27.3.1, Apple clang 21.0.0, Qt 6.12.1.
Catch2 skips: 0 on every passing suite below. Hosted platform CI is
unavailable without an official pull request.

RelWithDebInfo configure:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTS=ON -DQt6_DIR=/opt/homebrew/lib/cmake/Qt6
cmake --build build --target librecad_tests librecad_hatch_tests -j 8
```

ASan/UBSan configure:

```
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTS=ON -DQt6_DIR=/opt/homebrew/lib/cmake/Qt6 -DCMAKE_C_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-asan --target librecad_tests librecad_hatch_tests -j 8
```

ASan filtered runs used
`ASAN_OPTIONS=detect_container_overflow=0:halt_on_error=1:abort_on_error=1`
and `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`.

### RelWithDebInfo identities

| Artifact | SHA-256 |
| --- | --- |
| `build/librecad_tests` | `c052d4b4874ad9f8e7061d98405d261735549953c4b351f499c79d03a55438ef` |
| `build/librecad_hatch_tests` | `8278d9dfb2b5e0fa28c25a4ff2317ab53b3004b301f53677bcdbb48fb43c4613` |
| `CMakeLists.txt` | `a74978342af19e48714391e891229f75b13f5a294f9b40929f71210875f954cc` |
| `rs_hatch.cpp` | `6a544de6df0f14524fedf612c7838c7f0f28cfe9ec3392420f1f973892d2a1bf` |
| `rs_hatch.h` | `e583e11c3fc795d5ad921c72f65bf395802b757d191dbf66e554c5af5f42bca5` |
| `rs_modification.cpp` | `94c0c06290e015cb4983ee35426cee6ea3d076460aca3fb3f4990efe858d1203` |
| `lc_hatch_transform_tests.cpp` | `efe5f830309d69208d8176a3f16fa8067705ef572e8d1e352604d21de6865f84` |
| `lc_action_modify_move_tests.cpp` | `58a7cbbc246d7ca0f0f4efff65c7a8555675b897104faaffc178f6c60ba998e4` |

### RelWithDebInfo commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build/librecad_tests "[h4]"` | 10 | 169 | `83c8ac4ba6ba9c8ebf533e5e6ce923543f98656f972c1cca314c8b8a59fd7d10` |
| `./build/librecad_hatch_tests "[h4]"` | 8 | 156 | `e396295e9b8eac62978c69872c46dc212a34adc130404ba304a5ac2a2e010c66` |
| `./build/librecad_hatch_tests` | 332 | 158741 | `78ca4cb7784ebdabce9b3d54dd0f7d76058837d6a5de15cfe975a591304e7f17` |
| `./build/librecad_tests "[h3]"` | 15 | 826 | `a5f61aad59cad462db0b111e7e125e81d356facc6d15bab89d121cf7d2d92eb1` |
| `./build/librecad_hatch_tests "[h3]"` | 15 | 826 | `68af6aac857813821c3534f01cad5722360c58fbde3d7039b66eee807916c0d3` |

### ASan/UBSan identities

| Artifact | SHA-256 |
| --- | --- |
| `build-asan/librecad_tests` | `c33b1f8f7813d603e11694fd360c25fbe396f731fad9c94eb1f01d69b474484c` |
| `build-asan/librecad_hatch_tests` | `4c5261e53eb984fa5f3d189c48130ad15c17045be69ac5be8a1e843d9ec0cc66` |

### ASan/UBSan commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build-asan/librecad_tests "[h4]"` | 10 | 169 | `8e7e9985d33f8ec1f78c5361d68297caecdb4218eaf7ca8786bb87ed04bed9e3` |
| `./build-asan/librecad_hatch_tests "[h4]"` | 8 | 156 | `dc734d73a92f7b15f78e315143ed22e034a8c211298fa38cf1565641bcb857aa` |
| `./build-asan/librecad_hatch_tests` | 332 | 158741 | `4a0ce8958186d2a85ee8420606a8c81360113129615a3afccf09edc20ecd6b8a` |
| `./build-asan/librecad_tests "[h3]"` | 15 | 826 | `0872b62e373d4b6fdd25566b4fd1aabf5b49a9bc087c09a6f84a613624230753` |
| `./build-asan/librecad_hatch_tests "[h3]"` | 15 | 826 | `5f0d5efd90ca40ae0c690d58e7f4eba15dbacd3d6b72baf94b6aff318b31277b` |

The `[h4]` tag matches the hatch transform and move-action cases. The
dense compatibility case loads ANSI31 from the source pattern tree and
requires `HATCH_TOO_DENSE` before the move. Rotate, rotate2 and
moveRotate refuse a second copy in both keep-original modes and report
`Hatch transform refused`. A single max-offset copy is accepted with
`HATCH_OK` and a nan area; that accepted copy is not a valid hatch.
The two-copy refusal comes from the infinite second offset. The `[h3]`
tag matches the hatch reopen cases. The full `librecad_hatch_tests`
binary is the broader hatch qualification. H4 remains in progress
pending coordinator verification. H stays 0/5. D stays 0/8. Plan
totals stay 26/63 milestones and 7/21 gates.
