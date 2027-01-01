# Hatch boundary inventory

This inventory records hatch source and topology after H1, DXF/DWG
hatch import status after H2, source-preserving export/reopen work
for H3, hatch transform/action work for H4, and integration plus
independent-reader qualification for H5. H2 is implemented on
`cursor/offset-hatch-import-4f9f`. H3 is in progress on
`cursor/offset-hatch-reopen-4f9f`. H4 is implemented on
`cursor/offset-hatch-transform-4f9f` at
`25d3fe2b5243ce589b7f3f09f2ae8a5cb9d4d0a8` and stays uncredited.
H5 is in progress on `cursor/offset-hatch-nodwg-4f9f`, from
documentation head `5d7a15ea02de0c329785e1affcedaa6ff28a606c`. The
verified LibreDWG DXF reopen remains
`cursor/offset-hatch-libredwg-dxf-4f9f` at
`4f3f18150128bade48981e369341adac07c05675`. The H5 integration parent
is `cursor/offset-hatch-integration-4f9f` at
`4f2e8c6cef8e5f72db11aa7883664c8142ae8b00`. It does not close H or
advance H1–H5 credit. A passing subset of hatch cases is not H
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

## Integration and independent readers

H5 reopens a mixed quadratic spline and line hatch from DXF and from
DWG R2000, R2004, R2007, R2010, R2013 and R2018. Reopen keeps degree
2, the authored knots and weights, the independent locus and the
finite area. LibreDWG 0.15 reads each of those DWG files and reports
the same spline degree, knots and weights. ODA File Converter 27.1.0.0
converts the six DWG files to DXF and converts the source DXF to
R2018 DWG; LibreCAD reopens those seven files with a hatch whose area
is finite. LibreDWG 0.15 DXF conversion of the same DWG files, and
`spline8.dxf`, reopen in LibreCAD. Reopen keeps degree 2, the authored
knots, weights `1`, `2.5`, `1`, and the independent locus. Those
conversions repeat standard LTYPE records `BYBLOCK` handle `F` and
`BYLAYER` handle `10`. The reader keeps the first of those records.
A reused LTYPE handle with a different name is still refused. The
same conversions write hatch spline weights as group 40. R2004 and
later conversions write DIMSTYLE colors 176-178 as packed ByBlock
`0xC1000000`. Empty hatch boundaries and a `5e-11` gap still fail
DXF file status and keep the sibling lines. CMake option
`DWGSUPPORT` defaults on. `-DDWGSUPPORT=OFF` builds a no-DWG
RelWithDebInfo tree whose compile flags omit `DWGSUPPORT`. qmake
keeps DWG on unless it is given `DWGSUPPORT=false`. Hatch and DXF
tests that do not require DWG pass on that no-DWG build. DWG-only
cases are absent. AutoCAD is not installed. Hosted platform CI
and F2/F3 review stay unavailable without an official pull request.
External-reader acceptance maps to U3 and stays uncredited.

H remains open. Closed-spline source retention, rectangle joins, hatch
import refusal, source-preserving reopen cases, staged hatch
transforms and this integration run do not close H1–H5.

## Qualification receipt

These commands ran on code and test SHA
`34726635b923d8e4459c2c13482d02aafcc4eb50`, parent H4 head
`25d3fe2b5243ce589b7f3f09f2ae8a5cb9d4d0a8`. This receipt does not close H
or advance H1–H5 credit.

Platform: Darwin arm64, macOS 27.3.1, Apple clang 21.0.0, Qt 6.12.1.
Catch2 3.16.1. Independent readers: GNU LibreDWG `dwgread` 0.15 and
ODA File Converter 27.1.0.0. AutoCAD is not installed. Hosted platform
CI is unavailable without an official pull request.

RelWithDebInfo configure:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTS=ON -DQt6_DIR=/opt/homebrew/lib/cmake/Qt6
cmake --build build --target librecad_tests librecad_hatch_tests librecad_dxf_fast_tests librecad_dwg_write_fast_tests librecad_dwg_fast_tests -j 8
```

ASan/UBSan configure:

```
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTS=ON -DQt6_DIR=/opt/homebrew/lib/cmake/Qt6 -DCMAKE_C_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-asan --target librecad_tests librecad_hatch_tests librecad_dxf_fast_tests -j 8
```

ASan filtered runs used
`ASAN_OPTIONS=detect_container_overflow=0:halt_on_error=1:abort_on_error=1`
and `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`.

No-DWG attempt:

```
cmake -S . -B build-nodwg -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTS=ON -DQt6_DIR=/opt/homebrew/lib/cmake/Qt6
```

At that time CMake always defined `DWGSUPPORT`. After configure,
`DWGSUPPORT` was removed from the generated compile flags and
`-UDWGSUPPORT` was added.
`cmake --build build-nodwg --target librecad_hatch_tests -j 8` then
failed. That flags-only undefine is not the supported no-DWG build
recorded below.

### RelWithDebInfo identities

| Artifact | SHA-256 |
| --- | --- |
| `build/librecad_tests` | `ea898d1db098efab3ffd924c6f0786009408b7ea052b91e3306f779f34296aa3` |
| `build/librecad_hatch_tests` | `1e06e2bd791e88f9a7a80250e32a13f1c689e6ead51a40b90512514aaca83f8d` |
| `build/librecad_dxf_fast_tests` | `63e6ebf740d79051587f1bc9c37d0bda8f8149fa38b88cee11444b9cac8d11ad` |
| `build/librecad_dwg_write_fast_tests` | `bbae01e66ecebf78e62e48b390666117f84f0a6ba56c5b30d517eaf8db8a5e08` |
| `build/librecad_dwg_fast_tests` | `0d9859ef6c5a3a72ce66f136d0c481e9e6a4bad42d1ae5c460c8eeae4841592e` |
| `CMakeLists.txt` | `fa7aca70d1ecc0baed070d6a938cff5770f2d43d6755a3868b0399d8d65894f8` |
| `lc_hatch_integration_tests.cpp` | `c7af6ebe9f8d8636a8c6161e51f0e819068e7b4955bec923efeafa98a5b54bf8` |
| `rs_hatch.cpp` | `f4672269750b19c60e7bd2629aab950296a3246b782cdcee66d0d62da8719de6` |
| `rs_modification.cpp` | `2c592f0e197a1751ffeb351c3ec1391aaaa73981c8f7569900511da121137456` |

### RelWithDebInfo commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build/librecad_tests "[h5]"` | 4 | 191 | `964422c27e404ae4d03e2b0f185a1a638dd22e7be6deda3536657bb623de72ac` |
| `./build/librecad_hatch_tests "[h5]"` | 4 | 191 | `92990b8d54abcf98bc9109abc93999df48d26db26b43260d90b3ffe2d42a7312` |
| `./build/librecad_dxf_fast_tests "[h5]"` | 4 | 191 | `58fb9fc5dc93887b7c10d3097f8f3395839c2ccaa4a83716c3dc5c732e32e990` |
| `LC_H5_READER_DIR=.../reopen-oda ./build/librecad_hatch_tests "[h5-reader]"` | 1 | 30 | `239b850854795128a8510405fa2a2c487afc48d3643b3866a9c125eda582e058` |
| `./build/librecad_hatch_tests` | 338 | 158950 | `8cdc1d75ddb60f65c0801202969b31269b201b314f7d7e3528d0bc56ff3d0bf2` |
| `./build/librecad_tests "[hatch][spline]"` | 38 | 26759 | `e5d8e0c3b21bccccd0957964470c3b7041baeff203439d4045fea936262844e5` |
| `./build/librecad_tests "[hatch][spline][dxf],[hatch][spline][dwg]"` | 12 | 1202 | `acbe426b9331616111bf173e55888f632a5ebab1a141922ba14b6376456d2e42` |
| `./build/librecad_tests "[hatch][spline][periodic-net]"` | 9 | 21647 | `7b17633ad01f23d8eccae9b6f6bf7466ddd261aa0244abe59f0a87aac9365dc9` |
| `./build/librecad_hatch_tests "[hatch][spline][near-unit]"` | 2 | 146 | `3d0e15d40f5acb9f5047b33ca25141aad692c2125835cebfd85aa241c92fb7ab` |
| `./build/librecad_tests "[hatch-export]"` | 15 | 236 | `3d04c19b371efe171334cc998ea15fce2e8fd780db2ed56e19afcada951618b7` |
| `./build/librecad_dxf_fast_tests "[hatch]"` | 47 | 23234 | `272b84a56c0b856507ce980b6f319b67d4f4713fe236dd6fb203d2631c882478` |
| `./build/librecad_dwg_write_fast_tests` | 426 | 18652 | `53682fd7a8d372828f1d2edcad01deef354f6f9caccf3ebb9f5404e4f892e29e` |
| `./build/librecad_tests "[h1]"` | 18 | 147 | `38abf71ac0e88511666c019e10b8cf7f1711a521524d016a1beee4066cd9a319` |
| `./build/librecad_tests "[h2]"` | 12 | 106 | `a62b8ff3a34c57f8fbfbbaaea3d5620e1502745e65eca5f311efbc6bd3f5cc58` |
| `./build/librecad_tests "[h3]"` | 15 | 826 | `04bf87bde6255640c93d1373a3d55334e7c13c5c62b45de3ed782c7dd8210c86` |
| `./build/librecad_tests "[h4]"` | 11 | 187 | `4ac696dbba78ba5debc41bd2736ac2f2da90fe814fd16d152ddd180a95ebf96c` |
| `./build/librecad_hatch_tests "[h4]"` | 9 | 174 | `f0ea24dc8bc030a7e1322079b49e313559b9c890679a3606a13ae163fb07c9f9` |
| `./build/librecad_tests "[rs_hatch]"` | 54 | 198 | `b8a1bab7ae4b5b9410bd6f11ed2e8f515afe0c346fd275499f05f0aad25ea091` |
| `./build/librecad_tests "[copy][paste][hatch]"` | 5 | 106 | `75ba9e07ca0fab115c5574c826fadfab4ce96f10523094e9c27e516fe0e56d8d` |

Full `librecad_hatch_tests` skipped the independent-reader case because
`LC_H5_READER_DIR` was unset: 337 passed, 1 skipped.
`librecad_dxf_fast_tests "[hatch]"` skipped the same reader case: 46
passed, 1 skipped. `librecad_dwg_write_fast_tests` skipped 3 cases.

Known remaining failures, unchanged from the H1 parent:

| Command | Result | Log SHA-256 |
| --- | --- | --- |
| `./build/librecad_tests "[lc-hatchfix]"` | 181 cases, 179 passed, 1 failed, 1 skipped | `cd6492464701746f6699dd31981a889fc291f84755a60efe2235eb78bb045541` |
| `./build/librecad_dwg_fast_tests "[mpolygon]"` | 9 cases, 8 passed, 1 failed | `83924a0213538b4a761ec8c524e1916c0b3f3cdd27291bf1107005bbcd000c7c` |

Both failures are `An ODA MPOLYGON DWG opens as a pattern hatch with
its loops`: `importDrawing` returns false for `oda_bulge_two_ac1015.dwg`.

### ASan/UBSan identities

| Artifact | SHA-256 |
| --- | --- |
| `build-asan/librecad_tests` | `fbd10eed6a9122db347b127d9faabd5c81b779e2abd50de32185bf29ff10e2ea` |
| `build-asan/librecad_hatch_tests` | `bb3d0604135e928971e3187cf92d121bc1af9cfa2c67bc7ad715c9da5b99353d` |
| `build-asan/librecad_dxf_fast_tests` | `7061bcc355501499c38f7121a712fcd42b127768e41b10811fc6bd2a866229f8` |

### ASan/UBSan commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build-asan/librecad_hatch_tests` | 338 | 158950 | `1e1b427c68b8f0a425ac904384f1377cc6f750af1bbbb7c4071185f0f9e86ab9` |
| `./build-asan/librecad_tests "[h5]"` | 4 | 191 | `bf0b5cfd34541686760689d4d9558ad81f6ed101f9aa11d52bc016dbe2ef8730` |
| `./build-asan/librecad_hatch_tests "[h5]"` | 4 | 191 | `6ac997334a7c724ccc581e02840853b69cd406e7f73d49f2165f570702ab3c49` |
| `./build-asan/librecad_dxf_fast_tests "[h5]"` | 4 | 191 | `d42223292380799f4004e6927d6e3884f8482c8913275cee3c1ee08cf67cea04` |
| `LC_H5_READER_DIR=.../reopen-oda ./build-asan/librecad_hatch_tests "[h5-reader]"` | 1 | 30 | `09a5f7ed4330dae39076d6c108724f3057a123fa30de9769aac3408e87883b06` |
| `./build-asan/librecad_tests "[hatch][spline]"` | 38 | 26759 | `b9a1011406ad626fdca72424dc77d5bd9e2cbe59f422bf52fa531aabe5b99791` |
| `./build-asan/librecad_tests "[h4]"` | 11 | 187 | `86e4254bdf0f1aa397a9fe0e1c997a9fa43187b0aab16bf626e3683861739082` |
| `./build-asan/librecad_hatch_tests "[h4]"` | 9 | 174 | `33b73e7403619d1f08ebc3eab8fa321c8e79cf82a0216c058fe745761bbcad15` |
| `./build-asan/librecad_tests "[h3]"` | 15 | 826 | `371ffba00ac77eca2e0aaa8532fa9f5aae5229dec5498696f1066fd759cfdd52` |
| `./build-asan/librecad_hatch_tests "[h3]"` | 15 | 826 | `680cb582d199e9b3676f2f62c6f55ce6babb5e7c2a4b008240ec05266fdd56b6` |

### Independent readers, versions and topology

The mixed hatch uses a degree-2 rational spline with knots
`0,0,0,1,1,1`, weights `1,2.5,1`, control points `(0,0)`, `(2,4)`,
`(4,0)`, and a closing line from `(4,0)` to `(0,0)`. LibreCAD reopen
from DXF 2013 and from DWG AC1015, AC1018, AC1021, AC1024, AC1027 and
AC1032 restores that spline as `RS_Spline`.

| Reader | Input | Result |
| --- | --- | --- |
| LibreDWG `dwgread` 0.15 | six hatch DWGs | `SUCCESS`; JSON keeps one SOLID hatch, spline degree 2, rational, knots `0,0,0,1,1,1`, weights `1,2.5,1` |
| ODA File Converter 27.1.0.0 | six hatch DWGs to ACAD2018 DXF | six DXF files, each with `AcDbHatch`; LibreCAD reopen keeps a hatch with finite area |
| ODA File Converter 27.1.0.0 | source DXF to ACAD2018 DWG | one DWG; LibreCAD reopen keeps a hatch with finite area |
| LibreDWG `dwgread -O DXF` 0.15 | six hatch DWGs and `spline8.dxf` | LibreCAD reopen keeps degree 2, knots `0,0,0,1,1,1`, weights `1,2.5,1`, and the independent locus |
| libdxfrw JSON dump of LibreDWG DXF | hatch DWG conversion | parse returns the hatch entity |

ODA ran with the cocoa Qt platform plugin. The inherited
`QT_QPA_PLATFORM=offscreen` setting is unavailable to that converter.

No-DWG compile log SHA-256:
`504efed0b61b937170287ceda60eec0adf6a4799d67749f5c14fdb48a9219509`.
The compile errors are `QMessageBox` in `rs_fileio.cpp` and
`printDwgVersion` plus `formatForDxfVersion` in `rs_filterdxfrw.cpp`.

The `[h5]` tag matches the DXF reopen, six DWG-version reopen,
malformed empty hatch and `5e-11` gap cases. The `[h5-reader]` tag
reopens ODA outputs. H5 remains in progress pending coordinator
verification. H4 stays uncredited. H stays 0/5. D stays 0/8. Plan
totals stay 26/63 milestones and 7/21 gates. Exact-head review maps
to F2/F3 and is unavailable without an official pull request.

## LibreDWG DXF reopen receipt

These commands ran on verified reopen head
`4f3f18150128bade48981e369341adac07c05675`, parent H5 head
`4f2e8c6cef8e5f72db11aa7883664c8142ae8b00`. This receipt does not
close H or advance H1–H5 credit. H5 stays in progress.

LibreCAD reopens the six LibreDWG DXF conversions and `spline8.dxf`.
Reopen keeps degree 2, knots, weights `1`, `2.5`, `1`, and locus.
The reader accepts three LibreDWG DXF quirks: repeated standard
LTYPE handles `BYBLOCK` `F` and `BYLAYER` `10`; hatch spline weights
as group 40; and R2004+ DIMSTYLE colors 176-178 as packed ByBlock
`0xC1000000`. A reused LTYPE handle with a different name is still
refused. Empty hatch boundaries and a `5e-11` gap still fail DXF
file status.

Verified counts:

| Command | Cases | Result | Assertions |
| --- | --- | --- | --- |
| `LC_H5_LIBREDWG_DIR=... ./build/librecad_hatch_tests "[h5]"` | 7 | 7 passed | 422 |
| `./build/librecad_hatch_tests "[h5]"` | 7 | 6 passed, 1 skipped | 255 |
| `./build/librecad_hatch_tests "[h3]"` | 15 | 15 passed | 826 |
| `LC_H5_LIBREDWG_DIR=... ./build/librecad_hatch_tests` | 341 | 340 passed, 1 skipped | 159181 |
| `LC_H5_LIBREDWG_DIR=... ./build-asan/librecad_hatch_tests` | 341 | 340 passed, 1 skipped | 159181 |

The default `[h5]` skip is the LibreDWG conversion case, which needs
`LC_H5_LIBREDWG_DIR`. The full hatch suite skip is the independent
ODA reader case, which needs `LC_H5_READER_DIR`. ASan filtered runs
used `ASAN_OPTIONS=detect_container_overflow=0`.

The later no-DWG receipt records the supported configuration.
AutoCAD is not installed. External-reader acceptance
maps to U3 and stays uncredited. Exact-head review maps to F2/F3
and is unavailable without an official pull request. H stays 0/5.
D stays 0/8. Plan totals stay 26/63 milestones and 7/21 gates.

## No-DWG build receipt

This receipt records a supported no-DWG configuration on
`cursor/offset-hatch-nodwg-4f9f`, from documentation head
`5d7a15ea02de0c329785e1affcedaa6ff28a606c`. It does not close H or
advance H1–H5 credit. H5 stays in progress.

CMake option `DWGSUPPORT` defaults to ON. Configure with
`-DDWGSUPPORT=OFF` leaves `DWGSUPPORT` out of the generated compile
flags. That is a CMake configuration, not a `flags.make` edit that
only undefines `DWGSUPPORT`. qmake keeps `DEFINES += DWGSUPPORT`
unless it is given `DWGSUPPORT=false`. DXF import still compiles
`printDwgVersion` and `formatForDxfVersion`. `rs_fileio.cpp` includes
`QMessageBox` without DWG support.

No-DWG RelWithDebInfo configure:

```
cmake -S . -B build-nodwg -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTS=ON -DDWGSUPPORT=OFF -DQt6_DIR=/opt/homebrew/lib/cmake/Qt6
cmake --build build-nodwg --target librecad_hatch_tests librecad_dxf_fast_tests -j 8
```

| Command | Cases | Result | Assertions |
| --- | --- | --- | --- |
| `./build-nodwg/librecad_hatch_tests "[h5]"` | 6 | 5 passed, 1 skipped | 105 |
| `./build-nodwg/librecad_hatch_tests "[h3]"` | 10 | 10 passed | 534 |
| `./build-nodwg/librecad_hatch_tests` | 332 | 330 passed, 2 skipped | 154098 |
| `./build-nodwg/librecad_dxf_fast_tests` | 896 | 893 passed, 3 skipped | 57079 |

The no-DWG `[h5]` skip is the LibreDWG conversion case, which needs
`LC_H5_LIBREDWG_DIR`. The full hatch suite skips are that case and
the independent ODA reader case. The DXF skips are those two hatch
cases and the external `sample_AC1032_ascii.dxf` fixture. The DWG
version hatch reopen case is absent from the no-DWG `[h5]` list.

The normal DWG-enabled RelWithDebInfo tree still defines
`DWGSUPPORT`. On that tree, `[h5]` is 7 cases, 6 passed, 1 skipped,
255 assertions; `[h3]` is 15 cases and 826 assertions; the full hatch
suite is 341 cases, 339 passed, 2 skipped, 159014 assertions; and
`librecad_dxf_fast_tests` is 954 cases, 948 passed, 6 skipped,
109245 assertions. Those DWG-enabled skips are the unset reader
directories and the unset external DWG fixtures.

| Artifact | SHA-256 |
| --- | --- |
| `build-nodwg/librecad_hatch_tests` | `39a2d00671bdbb6b30dcc3b74c64f4007e920200b2e78b8a5a3c363cb5358f49` |
| `build-nodwg/librecad_dxf_fast_tests` | `5e45e636d1caad78df7c3248849f166a117fdd549723e8325ddeea7bf9432a0e` |
| `build/librecad_hatch_tests` | `39b74933c043c9931b03d079e3758edc61fd8dd632b6183279469a8c594a99af` |
| `build/librecad_dxf_fast_tests` | `d302b49dc2fd185c2714c8b66840965461ef63bba77e8dd65964213de8dc8dd8` |

AutoCAD is not installed. External-reader acceptance maps to U3 and
stays uncredited. Exact-head review maps to F2/F3 and is unavailable
without an official pull request. H stays 0/5. D stays 0/8. Plan
totals stay 26/63 milestones and 7/21 gates.
