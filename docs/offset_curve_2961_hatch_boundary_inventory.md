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
| Exact coincident joins | Validate succeeds when endpoints coincide within 8 ulps of the hatch coordinate scale | Keep coincident joins |
| `5e-11` rectangle gap | `validate()` refuses; source endpoints stay at the authored gap | Never weld a representable gap |
| `1e-6` rectangle gap | `validate()` refuses with `HATCH_INVALID_CONTOUR` | Explicit refusal is allowed |
| Nonfinite edge | `validate()` refuses without a valid fill | Explicit refusal is allowed |
| Near-flat bulge whose arc endpoints miss the neighbouring vertices by more than 8 ulps | `validate()` refuses and leaves the source edges unmoved | Never weld a representable gap |
| Copy, paste and clone of a closed spline hatch | Keep degree, knots or weights, and the closed flag | Keep retained source through copy |
| Import `snapSplineEdgeEndpoints` | Leaves a nonzero `LC_SplinePoints`–line seam open | Do not weld a representable gap |
| Full-multiplicity limits | Retained `RS_Spline` degree stays in `1..MaxSupportedDegree` (6); a closed spline keeps its stored knot vector, including the wrapped repeats | Specify retained limits |
| DXF/DWG save and reopen of mixed edges, holes and multiple splines | Existing closed-spline and near-unit export cases pass; mixed, hole and multi-spline reopen is not qualified here | H3, not H1 closure |
| Hosted platform CI | Unavailable without an official pull request | Record exact-head CI when a PR exists |

Join coincidence is 8 ulps of the largest absolute hatch coordinate.
`hatchTolerance` remains the fill and classification band. It is no longer
a weld window. A `4 x 3` rectangle still has `hatchTolerance` `1e-8`, and a
`5e-11` gap is refused.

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
`083d24b3ea32d16e2bd07a3d48ac03af58f8be75`, parent characterization
`865af4add137dc5b35ee6ae6f1c74b850b5080fd`. This receipt does not close H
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
| `build/librecad_tests` | `5fa38e4f3af49a765ff2cf029d2d33c8a7f554944d002eabeb75853fc399ac20` |
| `build/librecad_hatch_tests` | `f6cbda9a15372263fde86ad0e95530d829e2d98118a728f8b9c7b4173b0c49b5` |
| `CMakeLists.txt` | `74f4e92fa3f6361961d7071d0038c58e36e72e50de1e9a5d60f1fb2f9c7199e3` |
| `lc_hatch_boundary_contract_tests.cpp` | `81d4eff6b85c8656472c5b3825f15934e3dd87c9d25fb5ccd6ef5124f6493b29` |
| `rs_hatch.cpp` | `b27211cc9d9a77af597db59f8056dd8b8466de9894d6abb675dd277d5dc1970c` |
| `rs_hatch.h` | `efa08baa2d99779a68245dce6e2146ecb7055fb3cb1e24deb4c29dcb24065623` |
| `lc_looputils.cpp` | `a6952b4d652f08f1a3abce6444b62de411391026956ebe6bd2f988d4bbf2b3eb` |
| `lc_looputils.h` | `d951178d147989aada097749d22e99564cb7174ac5a1349f214af7ada735eac0` |
| `lc_loopclassifier.cpp` | `1532be90a968f78e5d2d99e2c377fab38472c462695d5eb5c825d43f9995be83` |
| `lc_pathbuilder.cpp` | `198898eb0a5d4c559d9042de8125a08cdbe651bca16b5d20a181a3914024c4c3` |
| `rs_entitycontainer.cpp` | `faa4c1dfc2667b15ce683d31260a0493e75b4e3e68550b462d49a640fa986d91` |
| `lc_filterdxfrwimportannotations.cpp` | `28b06fe900e9bdff0cfcbd947dc972d35d2b2d8c1c2b71ee4486ef131206095f` |
| `rs_hatch_tests.cpp` | `193c648b9bef893db55d10edb8e68d78958b4fca5ce00caea2e5b274814b935c` |
| `lc_looputils_tests.cpp` | `be2ff395fd0d208bcfa0ac248973e9bee75e47a230683e3757c17fe522873377` |

### RelWithDebInfo commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build/librecad_tests "[h1]"` | 16 | 135 | `bd7f400b79d6401d5d8169256f27a28f694cafc3f3fb3fb72bdf0c845f3791d8` |
| `./build/librecad_hatch_tests "[h1]"` | 16 | 135 | `b21a17e83289481fcf97433ca508b7b12c239126bb7827d8deb4f8aa327c2ae6` |
| `./build/librecad_tests "[rs_hatch]"` | 54 | 198 | `bc58ed4d3d005d539ad7af7c7b46329cd049523dece6b3ff1d56d12a80b11b95` |
| `./build/librecad_hatch_tests` | 296 | 157613 | `08a094de42cf0885700fb3ed902276d490363e667df9eb6f03e13d2d13825920` |
| `./build/librecad_hatch_tests "[lc-hatchfix]"` | 130 | 89303 | `334c7e16bb67540251bfce75582953cf09aa826e1e6b6d17864b90d5c6dd76dd` |
| `./build/librecad_tests "[copy][paste][hatch]"` | 5 | 106 | `fb6ec068cab1596f7010f49503eb3d7f6ffdbf7b949d6c44e29dc9b647177d5d` |
| `./build/librecad_tests "[hatch][spline]"` | 31 | 25980 | `bcd40e5962269f3d16ab032d2b608cc04e1d357faec0e809d54da44eff9db5eb` |
| `./build/librecad_tests "[hatch][spline][dxf],[hatch][spline][dwg]"` | 5 | 443 | `13792c133efb5968075a06dc064001b684ef050d8f18a6cd374d11eb49664527` |
| `./build/librecad_hatch_tests "[hatch][spline][near-unit]"` | 2 | 146 | `f39a3c4cedf236fad64289dc70df6c07d013e24b717655d58d586a4a24fb47e1` |
| `./build/librecad_hatch_tests "[hatch][spline][periodic-net]"` | 9 | 21627 | `2f5a9cda682e4ef4d8dd69d89ab4f266097c475ccf8cd117f03f422e8e6c27ac` |

### ASan/UBSan identities

| Artifact | SHA-256 |
| --- | --- |
| `build-asan/librecad_tests` | `d32878003cc0593e065f0e5ee67d556b74a342870314c9faa64e72059b03cb51` |
| `build-asan/librecad_hatch_tests` | `953ead7de0ca6c1f334c5857c5d4e5937df840e1c6650a408908f33f0b47dd31` |

### ASan/UBSan commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build-asan/librecad_tests "[h1]"` | 16 | 135 | `115fb615230dd8afc92a73b8900820776f434213731c3625b21f22d3d14f5724` |
| `./build-asan/librecad_hatch_tests "[h1]"` | 16 | 135 | `e095734e4a9eee5a3f6a2f374391e24ffe2a74a53a9ae785b336102e9b912dea` |
| `./build-asan/librecad_tests "[rs_hatch]"` | 54 | 198 | `b36b3252b4cdda465d14412c74b4372d189347297e54c6bf40a7605c80484bd3` |
| `./build-asan/librecad_hatch_tests` | 296 | 157613 | `3e491202b18de5841a256f01bdc758d22f38d71e3db5e8e4d8116f160b81536d` |
| `./build-asan/librecad_tests "[copy][paste][hatch]"` | 5 | 106 | `07c3edee7ba22bebcf0a3ba2804bb8d70d846c9543103c74de77c19a4da3abff` |
| `./build-asan/librecad_tests "[hatch][spline]"` | 31 | 25980 | `15c65b4a2f1e559c3df079c996ea58a2f73d8bb6944013c593e067092b3c5381` |

The `[h1]` tag matches the H1 contract cases. The full
`librecad_hatch_tests` binary is the broader hatch qualification.
Save/reopen of mixed edges, holes and multiple splines was not run as an
H1 closeout.
