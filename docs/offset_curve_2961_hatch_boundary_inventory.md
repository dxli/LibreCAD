# Hatch boundary inventory

This inventory records hatch source and topology under retained drawing
state after the H1 preserve-or-refuse change. It does not close H or
advance H1–H5 credit. A passing subset of hatch cases is not H1 closure.

H1 requires retained degree, knots, weights, periodicity, edge direction,
full-multiplicity limits and source-to-loop association for multiple edges
and holes. It also requires preservation or explicit refusal at unsupported
geometry, and it forbids welding a representable gap or inserting a
synthetic chord.

Parent retained-dimension qualification is
`cursor/offset-retained-qualification-4f9f` at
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
| Exact coincident joins | Validate succeeds when the two joined endpoints coincide within 8 ulps of those endpoints | Keep coincident joins |
| `5e-11` rectangle gap | `validate()` refuses; source endpoints stay at the authored gap | Never weld a representable gap |
| `5e-11` origin gap on a rectangle that also reaches `1e6` | `validate()` refuses; the far corner does not widen the origin join; source endpoints stay at the authored gap | Never weld a representable gap |
| `1e-6` rectangle gap | `validate()` refuses with `HATCH_INVALID_CONTOUR` | Explicit refusal is allowed |
| Nonfinite edge | `validate()` refuses without a valid fill | Explicit refusal is allowed |
| Near-flat bulge whose arc endpoints miss the neighbouring vertices by more than 8 ulps | `validate()` refuses and leaves the source edges unmoved | Never weld a representable gap |
| Copy, paste and clone of a closed spline hatch | Keep degree, knots or weights, and the closed flag | Keep retained source through copy |
| Import `snapSplineEdgeEndpoints` | Leaves a nonzero `LC_SplinePoints`–line seam open | Do not weld a representable gap |
| Full-multiplicity limits | Retained `RS_Spline` degree stays in `1..MaxSupportedDegree` (6); a closed spline keeps its stored knot vector, including the wrapped repeats | Specify retained limits |
| DXF/DWG save and reopen of mixed edges, holes and multiple splines | Existing closed-spline and near-unit export cases pass; mixed, hole and multi-spline reopen is not qualified here | H3, not H1 closure |
| Hosted platform CI | Unavailable without an official pull request | Record exact-head CI when a PR exists |

Join coincidence is 8 ulps of the two endpoints being joined. A far vertex
on the same loop does not widen that bound. `hatchTolerance` remains the
fill and classification band. It is no longer a weld window. A `4 x 3`
rectangle still has `hatchTolerance` `1e-8`, and a `5e-11` gap is refused
on that rectangle and on a rectangle from `(0,0)` to `(1e6, 3)`.

## Unsupported rows

- A near-flat polyline bulge whose reconstructed arc endpoints miss the
  neighbouring vertices by more than 8 ulps is refused.
- Mixed-edge, hole and multi-spline DXF/DWG reopen is not qualified on this
  branch.
- Hosted platform CI on this branch is unavailable without an official pull
  request.
- Fit-intent decisions that need a maintainer are unchanged.

H remains open. Closed-spline source retention, rectangle joins and a
subset of export passes do not close H1–H5.

## Qualification receipt

These commands ran on code and test SHA
`08c08f524784897bb6b278967bc0cbecac26c913`, parent inventory
`104073149ef008cf83c69e2d4cb1992602f86737`. This receipt does not close H
or advance H1–H5 credit.

Platform: Darwin arm64, macOS 27.3.1, Apple clang 21.0.0, Qt 6.12.1.
Catch2 skips: 0 on every suite below. Hosted platform CI is unavailable
without an official pull request.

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
| `build/librecad_tests` | `66863a8eb15105da81ada95ddff0d824be756edd7c48efddc5f4e1409f178498` |
| `build/librecad_hatch_tests` | `cc16c0d92f377eb88b8490c1b02c594bc43b5ba9034c799ae2ed8d716ef4191a` |
| `CMakeLists.txt` | `74f4e92fa3f6361961d7071d0038c58e36e72e50de1e9a5d60f1fb2f9c7199e3` |
| `lc_hatch_boundary_contract_tests.cpp` | `7c8a7610ca9608bc40964ab17929a0306a8b60949fa19e676615c9022034f2c8` |
| `rs_hatch.cpp` | `400085c5ed0eb8db6d450dc693722bd6004554aa70b667c8cb9c79d774fa1acf` |
| `rs_hatch.h` | `efa08baa2d99779a68245dce6e2146ecb7055fb3cb1e24deb4c29dcb24065623` |
| `lc_looputils.cpp` | `a667d801eab146d80533d376f2de865838873b71981bc79e5c5923b2d820e65a` |
| `lc_looputils.h` | `de6fe51ac6424c1397eaa75be9318e3911976cac0a7fd167b97040cda96a494d` |
| `lc_loopclassifier.cpp` | `1532be90a968f78e5d2d99e2c377fab38472c462695d5eb5c825d43f9995be83` |
| `lc_pathbuilder.cpp` | `198898eb0a5d4c559d9042de8125a08cdbe651bca16b5d20a181a3914024c4c3` |
| `rs_entitycontainer.cpp` | `faa4c1dfc2667b15ce683d31260a0493e75b4e3e68550b462d49a640fa986d91` |
| `lc_filterdxfrwimportannotations.cpp` | `28b06fe900e9bdff0cfcbd947dc972d35d2b2d8c1c2b71ee4486ef131206095f` |
| `rs_hatch_tests.cpp` | `193c648b9bef893db55d10edb8e68d78958b4fca5ce00caea2e5b274814b935c` |
| `lc_looputils_tests.cpp` | `be2ff395fd0d208bcfa0ac248973e9bee75e47a230683e3757c17fe522873377` |

### RelWithDebInfo commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build/librecad_tests "[h1]"` | 17 | 140 | `5c6a0599d602a20260ff7308f9f5aaec2d7955f0e2b86bf6533139408ba6afae` |
| `./build/librecad_hatch_tests "[h1]"` | 17 | 140 | `660ae0f195fefd0146c9dc7a5143a6b73989787a397e812a14e234c36dcc49e5` |
| `./build/librecad_tests "[rs_hatch]"` | 54 | 198 | `363a6632d348cae2fdd1bbb0fee0fc6e83cac46b395b1d2109eb99270dba2e07` |
| `./build/librecad_hatch_tests` | 297 | 157618 | `bea7304429a1192dbd2f01c04d487b77c73073c83b09049a8f66ded411108723` |
| `./build/librecad_hatch_tests "[lc-hatchfix]"` | 130 | 89303 | `4057e261cca17c5ef1c687994aa78b079af88c5b0941ae8ef53dcfa87e1aca95` |
| `./build/librecad_tests "[copy][paste][hatch]"` | 5 | 106 | `9a291c477d2a709b0c996b449dbfcc4c059c4587200c18e56ee5df17bb18eab0` |
| `./build/librecad_tests "[hatch][spline]"` | 31 | 25980 | `0d20a8d0c2f08f07241a2ed2c3c1336300d8a9c8d733d0a66157b39c18faf9f7` |
| `./build/librecad_tests "[hatch][spline][dxf],[hatch][spline][dwg]"` | 5 | 443 | `7040551d96b1f0f63b37ea91b6f6f4078e496ed07de6594ec01064e433b01884` |
| `./build/librecad_hatch_tests "[hatch][spline][near-unit]"` | 2 | 146 | `e400ffb032eff4037beacbdcf3d4fa34c577afdfbd394689f908ec3b3c127aaf` |
| `./build/librecad_hatch_tests "[hatch][spline][periodic-net]"` | 9 | 21627 | `c840897655fa0b6c6dc93ed6fbef83526fd3ba5888804c544b3d19a6bf577a3b` |

### ASan/UBSan identities

| Artifact | SHA-256 |
| --- | --- |
| `build-asan/librecad_tests` | `a40f3f2256c29bcfbadc51c7a8a080ec27fb7ecf0e9a8b9460fd8adc5ea48876` |
| `build-asan/librecad_hatch_tests` | `23cbbe03ece623f284cdc05def675960a75d1830983f2ba79d7c006830152bbf` |

### ASan/UBSan commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build-asan/librecad_tests "[h1]"` | 17 | 140 | `c7f6f1ab092e5726f143f19b36a090d606f8f1c8eb39955def1486354bbd1e86` |
| `./build-asan/librecad_hatch_tests "[h1]"` | 17 | 140 | `07b1d9be3b40e3430734049b35d1b029f65a983ff21b90a20b45f273e0fb0470` |
| `./build-asan/librecad_tests "[rs_hatch]"` | 54 | 198 | `62157495d556d63606a8bf3ad5d35c56e324f446f992ee73e27d6c8c0dd80d3f` |
| `./build-asan/librecad_hatch_tests` | 297 | 157618 | `b15447a13fe6b2f14c4c13ad3a2fbdeef701309803af5d1650813f4d3478d7f8` |
| `./build-asan/librecad_tests "[copy][paste][hatch]"` | 5 | 106 | `d3ee598fe9e044ea21f47e704132070dc1429374db14b064519244f2961844b2` |
| `./build-asan/librecad_tests "[hatch][spline]"` | 31 | 25980 | `b4f61ce9687ddc26a0009dc5729260dffe2de2729a4a2fc82c1ed42a7b751d2f` |

The `[h1]` tag matches the H1 contract cases. The full
`librecad_hatch_tests` binary is the broader hatch qualification.
Save/reopen of mixed edges, holes and multiple splines was not run as an
H1 closeout.
