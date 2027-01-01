# Hatch boundary inventory

This inventory records hatch source and topology after H1, DXF/DWG
hatch import status after H2, and source-preserving export/reopen work
for H3. H2 is implemented on `cursor/offset-hatch-import-4f9f`. H3 is
in progress on `cursor/offset-hatch-reopen-4f9f`. It does not close H
or advance H1–H5 credit. A passing subset of hatch cases is not H
closure.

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
This does not weld a representable gap and does not insert a synthetic
chord.

| Reopen case | Current behavior |
| --- | --- |
| Mixed elliptic sector, including 20/130 clockwise and 200/340 counter-clockwise | Source import keeps the hatch; DXF reopen keeps the hatch and the sector area |
| Wrapped 250/560 elliptic sector | Source import keeps the long sweep; export writes the unwrapped end; reopen keeps the hatch |
| Mixed spline and line | DXF and DWG export keep the spline edge, knots and open flag; reopen keeps both edges |
| Outer loop and hole | DXF and DWG export write two paths; reopen keeps two loops and area 32 |
| Two spline loops, rational and polynomial | Export keeps knots, weights and the periodic flag; reopen keeps independent loci |
| Clone, then DXF save and reopen | Mixed spline–line hatch stays |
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
- Degree-2 hatch spline import still builds `LC_SplinePoints` from
  control points. Rational weights are checked on the exported DXF/DWG
  edge. Cubic import samples the NURBS, so reopen locus is compared
  against that sampled curve.

H remains open. Closed-spline source retention, rectangle joins, hatch
import refusal and source-preserving reopen cases do not close H1–H5.

## Qualification receipt

These commands ran on code and test SHA
`10d56cf37104bf478ae45dbd72bfee7488d5b4ec`, parent hatch head
`d0098d73c0a39cc22743999e119ca27b6a999c31`. This receipt does not close H
or advance H1–H5 credit.

Platform: Darwin arm64, macOS 27.3.1, Apple clang 21.0.0, Qt 6.12.1.
Catch2 skips: 0 on every passing suite below. Hosted platform CI is
unavailable without an official pull request.

RelWithDebInfo configure:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTS=ON -DQt6_DIR=/opt/homebrew/lib/cmake/Qt6
cmake --build build --target librecad_tests librecad_hatch_tests librecad_dxf_fast_tests -j 8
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
| `build/librecad_tests` | `ea65fefad848d51c2c250349f554c72f726e6b62b5b6a2436efe5f2c5e5b81e8` |
| `build/librecad_hatch_tests` | `3a30bff336c2361f7b9d6b80685efa220dd93a6ca318f8f84ca19bf465d45f99` |
| `build/librecad_dxf_fast_tests` | `5c4c279729a1a53f7ea3991d2680d7dc9ebc4c4e885e0522197ef569f78f66b3` |
| `CMakeLists.txt` | `a78a032c09d3bc8b8c417d728d42a116ffe2226f2862888453ce48efecd15d07` |
| `rs_hatch.cpp` | `5f89518db872bf676a992addc534ade3b84bb3f1fdcbcae607eed1d2e709affa` |
| `rs_hatch.h` | `e583e11c3fc795d5ad921c72f65bf395802b757d191dbf66e554c5af5f42bca5` |
| `lc_filterdxfrwannotationwriters.cpp` | `06eb172f3a897af3ba16c845966623eb71cb4a66451ad331e3196e4d943de077` |
| `lc_hatch_reopen_tests.cpp` | `a6166492ed6d021f3dca66df62dc3f1b8e26b6311de9fa504b976de161ab7f75` |

### RelWithDebInfo commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build/librecad_tests "[h3]"` | 12 | 420 | `abf03e7fe9ec9e0d469e4e4bf30246289006be8f0aa14338c7b3d2ee3e2a6d77` |
| `./build/librecad_hatch_tests "[h3]"` | 12 | 420 | `35270d2b9d339662f103d7f2f77f612b60dbf06e5e7880d48911baa7598eb3e0` |
| `./build/librecad_dxf_fast_tests "[h3]"` | 12 | 420 | `c3fcefe104e51b5f11beb6463357f66a4a137d2f1f97695174a2c3d0467eb106` |
| `./build/librecad_tests "[h2]"` | 12 | 106 | `1a22096c6622506abf96bb02bdeeb3138525565b7f299007a1922d6ecc977a30` |
| `./build/librecad_hatch_tests "[h2]"` | 12 | 106 | `72b5fa1f4489b9c8c0ffd437960e965592bda6c959428191a3a769f54bbd25ca` |
| `./build/librecad_dxf_fast_tests "[h2]"` | 12 | 106 | `a158a720e4b18b78df266bb4c0872564e80f630d87e7819494f6a8a2286f3331` |
| `./build/librecad_tests "[h1]"` | 18 | 147 | `9b63c0db85e15fa0c366a60a00b901e22c34bbddbb4411dc1e9a3924f2f8feea` |
| `./build/librecad_hatch_tests "[h1]"` | 18 | 147 | `869ae96918ba6ad3559672d4d33ad45ce36fc7f656dca5095e11d5090b3d7a49` |
| `./build/librecad_tests "[rs_hatch]"` | 54 | 198 | `36a4f72c9fc35032eb635323b7dcc6b26157569694a94c640a7f76c12c86bfaa` |
| `./build/librecad_hatch_tests` | 321 | 158144 | `654c29d193e2d3f2f62161fe899b4e4fe3fc12a351f97517c801338ef8110441` |
| `./build/librecad_tests "[copy][paste][hatch]"` | 5 | 106 | `a011c0e9bfd008cb8e1c84d4aef40996e75361f4fac9b7494db9a1d5642f505d` |
| `./build/librecad_tests "[hatch][spline]"` | 35 | 26117 | `30192de946ef43da8c0cfb2d21c0fa7aed4cfb185fddad3e76de5018f5ad41cd` |
| `./build/librecad_tests "[hatch][spline][dxf],[hatch][spline][dwg]"` | 9 | 580 | `9a6d8e4174355a6251881266189a4e512ecc4a926fd9b00071bba9a66d1832b1` |
| `./build/librecad_hatch_tests "[hatch][spline][near-unit]"` | 2 | 146 | `86d43d61884407674ddcbd7bd5eeadbf5ff5afe80cc4e1cfe5f6eccf4309ac6a` |
| `./build/librecad_hatch_tests "[hatch][spline][periodic-net]"` | 9 | 21627 | `4d5c263111cac6b1162c51be912d7937b28058e3e75ada613707379021d0d439` |
| `./build/librecad_tests "[hatch-export]"` | 15 | 236 | `326fe641c0c16601e848934586db3face19be75c5c9f36dd3f956bcfdc71617f` |
| `./build/librecad_dxf_fast_tests "Elliptic arcs of a hatch boundary follow the DXF angles"` | 1 | 177 | `fd325272c08ffd885d3d425775cbc80f8fa57fa5e10e85a22defe15253b0d29c` |

`./build/librecad_tests "[lc-hatchfix]"` ran 181 cases, 179 passed, 1
failed, 1 skipped. The skip is `Hatch loop corpus dump` because
`LC_HATCH_CORPUS` and `LC_HATCH_CORPUS_OUT` were unset. The remaining
failure is the ODA MPOLYGON DWG import named above. Log SHA-256
`f1529b2e6f52ff269d8bfa6c0745bff77de22c9de908a9ca2eeda6dcd1f291ee`.

### ASan/UBSan identities

| Artifact | SHA-256 |
| --- | --- |
| `build-asan/librecad_tests` | `df5e2e9cf8fc921501414190c5b805119a22d3bc0ee012b6d4010215e419d6c8` |
| `build-asan/librecad_hatch_tests` | `25b477f70e93e91e088f4c1f800979a67da232cabd2ae9e5edf173815b849ed0` |

### ASan/UBSan commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build-asan/librecad_tests "[h3]"` | 12 | 420 | `1f6d56fcca5c9b36b59e480aeaab56ce595ad6ce1651ab26c1c2a86c40b12355` |
| `./build-asan/librecad_hatch_tests "[h3]"` | 12 | 420 | `521c12bea5a8bcce7a02bf14ac5a6860889f6cc90aade1624cfbf32f13de0919` |
| `./build-asan/librecad_tests "[h2]"` | 12 | 106 | `efc25a440c8a13983903e1d4217013667e16590b272529731f12bb84990a9ab1` |
| `./build-asan/librecad_hatch_tests "[h2]"` | 12 | 106 | `1727afa4b8a635d56808acfa6d85c74ffaa9db54d21db9c6d42a10af45ea9bca` |
| `./build-asan/librecad_tests "[h1]"` | 18 | 147 | `60c8a2925a22a4aa9c28a9ae105a114a14500dfad1a434b5a27a09bae1bdf807` |
| `./build-asan/librecad_hatch_tests "[h1]"` | 18 | 147 | `9936384e18a7c8395b8443a904472768ad01d7d9778f5599d1a24efbe94e43d3` |
| `./build-asan/librecad_tests "[rs_hatch]"` | 54 | 198 | `a152969d2e1b24bb1cfabaf0539176820aa63034caa1187a4e4b8bf42b47e0b6` |
| `./build-asan/librecad_hatch_tests` | 321 | 158144 | `857c78ff0a3120dc1f082056eeef31d01f9b309ed0112fd46b3c3435a0a8d903` |
| `./build-asan/librecad_tests "[hatch][spline]"` | 35 | 26117 | `3b9e8cd0bf68dee9734c3915e4c3319f8219b995feb7c2fda2343349c7f74d67` |

The `[h3]` tag matches the hatch reopen cases. The `[h2]` tag matches
the hatch import transaction cases, including the H3 gap check. The
`[h1]` tag matches the H1 contract cases. The full
`librecad_hatch_tests` binary is the broader hatch qualification. H3
remains in progress pending coordinator verification.
