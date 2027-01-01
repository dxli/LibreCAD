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

H remains open. Closed-spline source retention, rectangle joins, hatch
import refusal and source-preserving reopen cases do not close H1–H5.

## Qualification receipt

These commands ran on code and test SHA
`71b2b24e090c5a3dcad75540e8a0df4e93dcc69b`, parent hatch head
`09a9eaa6b9b963a84050a1f017067a6c4c4e08c3`. This receipt does not close H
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
| `build/librecad_tests` | `613cb5c836c4f957b30e357e6ae44527487366bd3631aa38c622ca79d959e4d6` |
| `build/librecad_hatch_tests` | `7f6f5df0fc6f369ba582e985058caa0bca278c092ac82b7f1a7a079b652ede0e` |
| `build/librecad_dxf_fast_tests` | `1b51dba7abdb34f803cabf054908294644ead9bc17c3ea17ada7a65675da3d23` |
| `CMakeLists.txt` | `a78a032c09d3bc8b8c417d728d42a116ffe2226f2862888453ce48efecd15d07` |
| `rs_hatch.cpp` | `5f89518db872bf676a992addc534ade3b84bb3f1fdcbcae607eed1d2e709affa` |
| `rs_hatch.h` | `e583e11c3fc795d5ad921c72f65bf395802b757d191dbf66e554c5af5f42bca5` |
| `lc_filterdxfrwannotationwriters.cpp` | `06eb172f3a897af3ba16c845966623eb71cb4a66451ad331e3196e4d943de077` |
| `lc_filterdxfrwimportannotations.cpp` | `0f0b13fddd0d41441a897bbe095234bb82507d836438b5de9c91612afce96d43` |
| `rs_filterdxfrw.h` | `efa1c1e4cd93dbd5bd67817246c0241f7f5f267d70dd935066f07ea4c179c567` |
| `lc_hatch_reopen_tests.cpp` | `37cd3ed028ab987da6a9b5fd81a5d3d5adcde884a79236a25f633c25757a0cf3` |

### RelWithDebInfo commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build/librecad_tests "[h3]"` | 14 | 795 | `4cc4431f12c0f3762b4a8a7517c0aeb5fbf5f3b88fbf5cdd9701c60656540899` |
| `./build/librecad_hatch_tests "[h3]"` | 14 | 795 | `3045a4eca6461e71fd7fda2046fac0ad7303b30f55e465f6548c984b4c91ca78` |
| `./build/librecad_dxf_fast_tests "[h3]"` | 14 | 795 | `342758f76b5bd1f5bc337d3f3a41d8b9853b5ebf240e437904fd1a765a520616` |
| `./build/librecad_tests "[h2]"` | 12 | 106 | `883a879371966406c1a966abc4b5c5de866ef628dcca42bf13781da6e3212f0c` |
| `./build/librecad_hatch_tests "[h2]"` | 12 | 106 | `92532124e6051ec94f0d2decb225bf032518558fa67d2df64604d883aa6cd4c2` |
| `./build/librecad_dxf_fast_tests "[h2]"` | 12 | 106 | `50f78afc044e525e01be0549c6861044dd0b8f7d7085537a387ef18445fac7a9` |
| `./build/librecad_tests "[h1]"` | 18 | 147 | `56f9d8e36e6adcadaf1a5591f40dadc05d680609227ef402f97e3b16fa714c4d` |
| `./build/librecad_hatch_tests "[h1]"` | 18 | 147 | `fc1533f05db8ec1fa18b676d4651f7e446ce526b1050d3e3d0f2cb54262eb8f9` |
| `./build/librecad_tests "[rs_hatch]"` | 54 | 198 | `22e60d4e41d10c9b963a6f24b7689b67f3198e121ce2b1f7669e68e568e90977` |
| `./build/librecad_hatch_tests` | 323 | 158554 | `d9c6c17d80ddb5ffe103400bcf297aadb84b55e94edcac87c3159e73ae5fb196` |
| `./build/librecad_tests "[copy][paste][hatch]"` | 5 | 106 | `448d2e7a9e050af92739f8a2180015fe38c4bbf4c812212709b4cb5ecb2557b1` |
| `./build/librecad_tests "[hatch][spline]"` | 35 | 26549 | `fb235e4ecf49b3f3365c91241ecfdd73477c3239f6b93c6957aeb8273878cce9` |
| `./build/librecad_tests "[hatch][spline][dxf],[hatch][spline][dwg]"` | 9 | 992 | `4a4b94e09685ba8f5dba961743f5c1c1479d19dc88104403756dc9bd07acfa9f` |
| `./build/librecad_hatch_tests "[hatch][spline][near-unit]"` | 2 | 146 | `8e1f376e50fa14cb4d077d0bd0415e1f07bb6fed5267a1f74cc8458f04f9c4de` |
| `./build/librecad_hatch_tests "[hatch][spline][periodic-net]"` | 9 | 21647 | `66ea7bcd43556b3d3d417bcadc7351daccb811069803901e75fd9ef141071ea7` |
| `./build/librecad_tests "[hatch-export]"` | 15 | 236 | `ef78e63901231f0cf77d90b929af5d95480337c83f3a0faaf8a3883bb3c36d90` |
| `./build/librecad_dxf_fast_tests "Elliptic arcs of a hatch boundary follow the DXF angles"` | 1 | 177 | `8f33ce4d58a1793e5562b9f16fe6e90d2d7bda1dd2245f1d15669d6fc97835c0` |

`./build/librecad_tests "[lc-hatchfix]"` ran 181 cases, 179 passed, 1
failed, 1 skipped. The skip is `Hatch loop corpus dump` because
`LC_HATCH_CORPUS` and `LC_HATCH_CORPUS_OUT` were unset. The remaining
failure is the ODA MPOLYGON DWG import named above. Log SHA-256
`7064e0c037bddb16e4cc7601f958e575a51b995cc948b67a456cce984ffee006`.

### ASan/UBSan identities

| Artifact | SHA-256 |
| --- | --- |
| `build-asan/librecad_tests` | `ae7c59001f7811f6a2faed1358acc209b7a5f7d1244e3af56741692975f6abfd` |
| `build-asan/librecad_hatch_tests` | `6289a97d432ed2f7618d54aade615069ee74bc16bfce6a9b8952f595288df300` |

### ASan/UBSan commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build-asan/librecad_tests "[h3]"` | 14 | 795 | `85923d75fa9e46e134b9df4505a001bbe7024981f8578b9df1ed0a5a4339afc8` |
| `./build-asan/librecad_hatch_tests "[h3]"` | 14 | 795 | `82fe943d4e54232199b29c5445c0bb282a9d501050c22dba294a3c879abec796` |
| `./build-asan/librecad_tests "[h2]"` | 12 | 106 | `e3a89daadad76dd619645981a7852b8dc17cc745502986ed47a8be33445ec54d` |
| `./build-asan/librecad_hatch_tests "[h2]"` | 12 | 106 | `74be8c5d1aaa28599e1b0ba83cb41a8cc75f85b564b80f8b40a7d56f826d2968` |
| `./build-asan/librecad_tests "[h1]"` | 18 | 147 | `5af44f37571da493df18b082e0d38cd61fc1aa8a0554cbdb80c61b01c8e7e75c` |
| `./build-asan/librecad_hatch_tests "[h1]"` | 18 | 147 | `1e4c3091caf431cd356776dac1a64c7b4d25726586d50361f089a4fcf2ec2da5` |
| `./build-asan/librecad_tests "[rs_hatch]"` | 54 | 198 | `d5a788545ace13d578f90eb2b6ad26f31fd6303bd12d66149ee154a53cefc171` |
| `./build-asan/librecad_hatch_tests` | 323 | 158554 | `572c4c7619ca4ab90f01b29e92eec3fecba89a041f3be75584f21b61d5e1e96f` |
| `./build-asan/librecad_tests "[hatch][spline]"` | 35 | 26549 | `4f9717decb3a9381fa1aee5a99168426217229e99a40c25ba4df64a4ca601410` |

The `[h3]` tag matches the hatch reopen cases. The `[h2]` tag matches
the hatch import transaction cases, including the H3 gap check. The
`[h1]` tag matches the H1 contract cases. The full
`librecad_hatch_tests` binary is the broader hatch qualification. H3
remains in progress pending coordinator verification.
