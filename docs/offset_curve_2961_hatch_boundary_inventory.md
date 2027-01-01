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
transform fails. A single max-offset copy is accepted with `HATCH_OK`
and a nan area. That accepted copy is not a valid hatch. The two-copy
refusal comes from the infinite second offset.

H remains open. Closed-spline source retention, rectangle joins, hatch
import refusal, source-preserving reopen cases and staged hatch
transforms do not close H1–H5.

## Qualification receipt

These commands ran on code and test SHA
`df64df42818dcd726d68437beaf7ffd6f2d85439`, parent hatch head
`9db354da266717dc2c50fa78a1fb2be99ad756b6`. This receipt does not close H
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
| `build/librecad_tests` | `a532721a41c9c113fe22d56beef532ed7d1e2078b9301831c547d395ffeebf2c` |
| `build/librecad_hatch_tests` | `bae0667bb5c98e53a0d59e6def37ad3b99a54180f174e2d456e0da67ec37724b` |
| `build/librecad_dxf_fast_tests` | `f1c4b5e8fd252184767e7b7fe1cf932d30ef5ac2d9a4e140f848c1c51730601e` |
| `CMakeLists.txt` | `a78a032c09d3bc8b8c417d728d42a116ffe2226f2862888453ce48efecd15d07` |
| `rs_hatch.cpp` | `5f89518db872bf676a992addc534ade3b84bb3f1fdcbcae607eed1d2e709affa` |
| `rs_hatch.h` | `e583e11c3fc795d5ad921c72f65bf395802b757d191dbf66e554c5af5f42bca5` |
| `lc_filterdxfrwannotationwriters.cpp` | `06eb172f3a897af3ba16c845966623eb71cb4a66451ad331e3196e4d943de077` |
| `lc_filterdxfrwimportannotations.cpp` | `0f0b13fddd0d41441a897bbe095234bb82507d836438b5de9c91612afce96d43` |
| `rs_filterdxfrw.h` | `efa1c1e4cd93dbd5bd67817246c0241f7f5f267d70dd935066f07ea4c179c567` |
| `lc_hatch_reopen_tests.cpp` | `e3b26bb497bcefc8427b45befe9c50205855bc8f364f7dafbdcdd2135249e908` |

### RelWithDebInfo commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build/librecad_tests "[h3]"` | 15 | 826 | `f65430a1f871d25ddc5a546fda06ceaf248a551050c01d583ae5d78307f6af7e` |
| `./build/librecad_hatch_tests "[h3]"` | 15 | 826 | `5db912dbbfe89b387e0c36e06a601382a265ca90c06183e855f2c2d75fc602ea` |
| `./build/librecad_dxf_fast_tests "[h3]"` | 15 | 826 | `ef540e83921f98f8a6f43abf92905fa83146053fd1306fca257b5f4cb31b8b1e` |
| `./build/librecad_tests "[h2]"` | 12 | 106 | `a05953a7534bde8e81e9ea6f76b1b554fb29adaeb2981333ba655e276eecaf2c` |
| `./build/librecad_hatch_tests "[h2]"` | 12 | 106 | `71e65f838a7c40feb8e6bbd012c185a775014c08db1da096c521a918b48e6173` |
| `./build/librecad_dxf_fast_tests "[h2]"` | 12 | 106 | `1c75567c204ace390b358ad81808ae36bbd2295bfae5351c00285040d67d6117` |
| `./build/librecad_tests "[h1]"` | 18 | 147 | `db7af3b14a3c1250e9161fe4ec115650c5877e4ed3716e698c5e972a360421dd` |
| `./build/librecad_hatch_tests "[h1]"` | 18 | 147 | `910adb8c237afb506aff62939e254891bd9f3c04cd760207cc5c3fcd32821b49` |
| `./build/librecad_tests "[rs_hatch]"` | 54 | 198 | `07d1ad3aef5f6d1fd5d6f72e258da9abb6640dd52eb85a8dcc6bac954cc43aa7` |
| `./build/librecad_hatch_tests` | 324 | 158585 | `774818250f6bc729372374bf960dd2f9ed7108662841d19bd66c082c60d46105` |
| `./build/librecad_tests "[copy][paste][hatch]"` | 5 | 106 | `175230ca7e66d89c8aede262ba3c7e5ec8cc10a5789be2d460fc3b0b192c84d0` |
| `./build/librecad_tests "[hatch][spline]"` | 36 | 26580 | `32836c0b745acd98fc1babbc8f1814bf602a19153b6878379a3801810a4bd169` |
| `./build/librecad_tests "[hatch][spline][dxf],[hatch][spline][dwg]"` | 10 | 1023 | `ebcd2aa95cfb622f0024d2c4cb36c84fae93328e0ec4811e9c795dc8af1a286b` |
| `./build/librecad_hatch_tests "[hatch][spline][near-unit]"` | 2 | 146 | `67fc55ae326ee00db1bb3d5f4d0931881fd4b37c311ae2e4ecad957ccb6304c2` |
| `./build/librecad_hatch_tests "[hatch][spline][periodic-net]"` | 9 | 21647 | `82b0494161d62f0e4721feec8670cdf653de6820acecb8dc74b9418c2a3957e7` |
| `./build/librecad_tests "[hatch-export]"` | 15 | 236 | `fca9515f9fe483e4d8549db1e7cd505359e32bc79dfc196193f7cc4ad4887070` |
| `./build/librecad_dxf_fast_tests "Elliptic arcs of a hatch boundary follow the DXF angles"` | 1 | 177 | `d88717cdd80fb7b31f9623f65a130e6c891324c31da1961ddc1ecf59d9cf5b3e` |

`./build/librecad_tests "[lc-hatchfix]"` ran 181 cases, 179 passed, 1
failed, 1 skipped. The skip is `Hatch loop corpus dump` because
`LC_HATCH_CORPUS` and `LC_HATCH_CORPUS_OUT` were unset. The remaining
failure is the ODA MPOLYGON DWG import named above. Log SHA-256
`7d3d20bff18dc8bcaa88b3270454e240beed2a6b65b45427db983b33c490db7a`.

### ASan/UBSan identities

| Artifact | SHA-256 |
| --- | --- |
| `build-asan/librecad_tests` | `6080bee18238e20cf8200ea01e6d4cc92efade6490ae764e6199776865bd0010` |
| `build-asan/librecad_hatch_tests` | `38a063f7d6b227b7837d0501e54a4850e558ac9b1a183335feed55e54cac1e15` |

### ASan/UBSan commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build-asan/librecad_tests "[h3]"` | 15 | 826 | `8c0c56550f6069e89e7bf7dbfcf5f1dfab8bf25d63a867a5bcd2e37cf8fdccd8` |
| `./build-asan/librecad_hatch_tests "[h3]"` | 15 | 826 | `f49665817b282d101e170cfdd45afbf7a0c2fef05c275448c324d59f95ed055a` |
| `./build-asan/librecad_tests "[h2]"` | 12 | 106 | `f7f3b75a5205b2a74d0dcf90ed85bc8a7b2b960d2cd7bb42228185794f08d896` |
| `./build-asan/librecad_hatch_tests "[h2]"` | 12 | 106 | `533102d5c1973a2a2be2eb5aa4c95c7ea87331632263a11e64562bbbee097d3a` |
| `./build-asan/librecad_tests "[h1]"` | 18 | 147 | `bdf052435719e9fc85b1e2756804410b9b050ddb9fd9992a4e59b22fa066eb5e` |
| `./build-asan/librecad_hatch_tests "[h1]"` | 18 | 147 | `e1c923223f0a4f4e61603228ede9eb57a10809229671f72a178d00e9aa78c297` |
| `./build-asan/librecad_tests "[rs_hatch]"` | 54 | 198 | `4a62df0145a11ffc3142c9bb75c73af99f3b1af3670ba7dc9a8a90e2981a3ea7` |
| `./build-asan/librecad_hatch_tests` | 324 | 158585 | `ada15c0ead4a49bfe45411c2371eaa15ae16d3abcadb93aa8d75a7b864bd8a94` |
| `./build-asan/librecad_tests "[hatch][spline]"` | 36 | 26580 | `38e43d534f4d50a9417ab819d5e0aab7717fe4d13d4fabdd5c892ec71b873a2d` |

The `[h3]` tag matches the hatch reopen cases. The `[h2]` tag matches
the hatch import transaction cases, including the H3 gap check. The
`[h1]` tag matches the H1 contract cases. The full
`librecad_hatch_tests` binary is the broader hatch qualification. H3
remains in progress pending coordinator verification.
