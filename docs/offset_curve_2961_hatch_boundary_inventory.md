# Hatch boundary inventory

This inventory records hatch source and topology after H1, and DXF/DWG
hatch import status after H2. It does not close H or advance H1–H5
credit. A passing subset of hatch cases is not H closure.

H1 requires retained degree, knots, weights, periodicity, edge direction,
full-multiplicity limits and source-to-loop association for multiple edges
and holes. It also requires preservation or explicit refusal at unsupported
geometry, and it forbids welding a representable gap or inserting a
synthetic chord.

H2 traces DXF and DWG `addHatch` through file status. A lost hatch must
not leave a successful import. Loops and ownership are staged before
attachment.

Parent hatch head is `cursor/offset-hatch-boundary-4f9f` at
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
| `exportLoops` of one closed spline | The extracted loop keeps the spline edge | Preserve the source |
| `exportLoops` of one spline plus a line remainder | The extracted loop keeps the spline and the line | Preserve mixed source edges |
| `exportLoops` of two spline loops | Both exported loops keep their spline edges | Preserve every spline edge |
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
| DXF/DWG save and reopen of mixed edges, holes and multiple splines | Existing closed-spline and near-unit export cases pass; mixed, hole and multi-spline reopen is not qualified here | H3, not H1 closure |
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

## Unsupported rows

- A near-flat polyline bulge whose reconstructed arc endpoints miss the
  neighbouring vertices by more than the per-axis 8-ulp bound is refused.
- Mixed-edge, hole and multi-spline DXF/DWG reopen is not qualified on this
  branch.
- Hosted platform CI on this branch is unavailable without an official pull
  request.
- Fit-intent decisions that need a maintainer are unchanged.
- `librecad_tests "[lc-hatchfix]"` still fails two cases that already
  dropped a hatch on the H1 parent: elliptic-arc sector angles, and the
  ODA MPOLYGON DWG. On H1 those imports returned success after the hatch
  was removed. H2 now returns a failed file status for the same lost
  hatch. Join coincidence is unchanged.

H remains open. Closed-spline source retention, rectangle joins, hatch
import refusal and a subset of export passes do not close H1–H5.

## Qualification receipt

These commands ran on code and test SHA
`0968b5fc16bd6d04f1a71d02e260a41df86a9646`, parent hatch head
`29c03485f158706a71b1e751c014e4f4e44fec91`. This receipt does not close H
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
| `build/librecad_tests` | `b2737a611c1fa68350f84209a69df1c666b931a0076c22c30dfa4863c07dbf14` |
| `build/librecad_hatch_tests` | `a99447f311e8374594341a601bff47248fc8d23f503d876651e73d8abc987e44` |
| `build/librecad_dxf_fast_tests` | `efbbd6e384123e18468763ae4193d03abe82a588a14d9936b05b93bfaa853a2d` |
| `CMakeLists.txt` | `08d29cb095ad2a567394dbb5ec7221334bc2ac938bc341f08ded58967a9afd23` |
| `lc_filterdxfrwimportannotations.cpp` | `0aacb89101bb9a5cfe969f533070138f6270b21fb6e2f8b16342d6646f872e73` |
| `rs_filterdxfrw.cpp` | `a8d06566b927d5dd9a379c31546ce2d94774521a72f2782f1469c56501144e67` |
| `rs_filterdxfrw.h` | `a2cdd30a7cd153cb9af22d1d06e0d6d81fdc4c2194e26c4c30e11ffa5a496908` |
| `lc_hatch_import_transaction_tests.cpp` | `fb89b0c03026d67925155dd9c0ea26778016ced3916746a4c7e36d2b7ed8434a` |

### RelWithDebInfo commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build/librecad_tests "[h2]"` | 11 | 99 | `471f29c6842de377ff2d04af20db1c8d177f4e491b21934c13ac223b05baad0f` |
| `./build/librecad_hatch_tests "[h2]"` | 11 | 99 | `7e6dcea394012cd3f3fcae6fec23c9b9f2bc1d672028c9b44c4b99d1f0144b13` |
| `./build/librecad_dxf_fast_tests "[h2]"` | 11 | 99 | `960aa2590b1f4f1ea6f3ebea735eb1c26a6a415bda02800296a7e0a0e6d0df5d` |
| `./build/librecad_tests "[h1]"` | 18 | 147 | `2edc08d143c4de7b3acf56f3be64d899d0a2507793b5a2b585769ff75c40de8b` |
| `./build/librecad_hatch_tests "[h1]"` | 18 | 147 | `8d2ccd0c7c28a1fbcc9d270f54c6461b58a34887acd6c24723095382fafef5be` |
| `./build/librecad_tests "[rs_hatch]"` | 54 | 198 | `b99ef9874a2fa07e6445a337d362cce77ac0333abca27bdbc76ce2c0a89ad147` |
| `./build/librecad_hatch_tests` | 309 | 157724 | `85c9dd48348f2476a49434bcea5028ab3f0a88d98f417d8b521231b4f1d33a2f` |
| `./build/librecad_hatch_tests "[lc-hatchfix]"` | 130 | 89303 | `2eca8d2d4d9a9bcd93a28d2e1a59aed666b2f18dde43e147b6e7ad03d55d3672` |
| `./build/librecad_tests "[copy][paste][hatch]"` | 5 | 106 | `376a75e275927623fc94365d3d87de22a01695bcb31ece6330efb4e57ca3f5ea` |
| `./build/librecad_tests "[hatch][spline]"` | 31 | 25980 | `ba5ca531240baa7f88149e77475e594860975c6c8c695e5d736167d13ccc0548` |
| `./build/librecad_tests "[hatch][spline][dxf],[hatch][spline][dwg]"` | 5 | 443 | `07028a271d50830e98febe3378330f781bb86171ce26df17a2e17f524bb2613e` |
| `./build/librecad_hatch_tests "[hatch][spline][near-unit]"` | 2 | 146 | `5b318d027c933d2e15c12e7d9a5f750f65b86fb033870e98442e492d3f3c9c57` |
| `./build/librecad_hatch_tests "[hatch][spline][periodic-net]"` | 9 | 21627 | `18774cc652de0da382f8d687248ad67910fa86804ab3024f1c2bafd626efcd6a` |
| `./build/librecad_tests "[hatch-export]"` | 15 | 236 | `2f21278eea6b72a6827d72d665ea00ccc7bdc606eb12d0b5291d270e8a430513` |

`./build/librecad_tests "[lc-hatchfix]"` ran 181 cases, 178 passed, 2
failed, 1 skipped. The skip is `Hatch loop corpus dump` because
`LC_HATCH_CORPUS` and `LC_HATCH_CORPUS_OUT` were unset. The two failures
are the elliptic-arc sector import and the ODA MPOLYGON DWG import named
above. Log SHA-256
`beb6f5ab08b9d0eeb9296251f59eb1d29e216af42b098bd21de9076e46f8e2a6`.

### ASan/UBSan identities

| Artifact | SHA-256 |
| --- | --- |
| `build-asan/librecad_tests` | `cde52236b7d5a2c811c25114fdc959334279cc4646821edcbcb3fc1b18eb9333` |
| `build-asan/librecad_hatch_tests` | `fbc322be92e90e2565f1ab0825334eaccf4c52d8ce0424ef740f6c2bb1c7ac1b` |

### ASan/UBSan commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build-asan/librecad_tests "[h2]"` | 11 | 99 | `d6becacc741ffeb90b0a0422495cab0613e0481ff20241935d6649f963c0c473` |
| `./build-asan/librecad_hatch_tests "[h2]"` | 11 | 99 | `f33ff9781aa9b811090f130364ea1928087705fd57ccb18de20829e4c7858421` |
| `./build-asan/librecad_tests "[h1]"` | 18 | 147 | `52d7783840516a2adcea854e056abce72d98aa2d2fc074622284b9da73ffc129` |
| `./build-asan/librecad_hatch_tests "[h1]"` | 18 | 147 | `da6cef649d460d501618ffc5bc8a662d8768efc4d2212bdb0055c94e719fafbb` |
| `./build-asan/librecad_tests "[rs_hatch]"` | 54 | 198 | `6871b56e6f90b64d52ddd788a07f6b1bec509d9b71ccd7ca0d2a2cc9c6f3d976` |
| `./build-asan/librecad_hatch_tests` | 309 | 157724 | `471880f25d354d550e5fb1af0198df75e1fa2f60753f80b1463d0b2bb16fa30b` |
| `./build-asan/librecad_tests "[copy][paste][hatch]"` | 5 | 106 | `96ec245c0a3f3dffdd334eccf45692e78029f0cac0a2a6e9056d04d60c330c49` |
| `./build-asan/librecad_tests "[hatch][spline]"` | 31 | 25980 | `8ebf36f66fb2e678bfd08a80215ee674981306a0ba63e8f5eeeef57e7809d58c` |

The `[h2]` tag matches the hatch import transaction cases. The `[h1]` tag
matches the H1 contract cases. The full `librecad_hatch_tests` binary is
the broader hatch qualification. Save/reopen of mixed edges, holes and
multiple splines was not run as an H2 closeout.
