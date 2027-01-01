# Hatch boundary inventory

This inventory records current hatch source and topology under retained
drawing state. It does not close H or advance H1–H5 credit. A passing
subset of hatch cases is not H1 closure.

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
| Validated loops | `validate()` flattens a spline source to chord lines through `ResolveAll` | Do not insert a synthetic chord |
| `exportLoops` of one closed spline | Clones the source container, so the spline edge survives | Preserve the source |
| `exportLoops` of one spline plus a line remainder | Clones that source container; `holdsSingleRsSpline` admits one `RS_Spline` or `LC_OffsetCurve` plus lines | Preserve mixed source edges |
| `exportLoops` of two spline loops | Flattens both loops to lines | Preserve every spline edge |
| Outer loop and hole | Source keeps two containers; `countLoops()` is 1 and `countAllLoops()` is 2 | Keep source-to-loop association |
| Reversed rectangle edges | Validate succeeds; source start and end stay in the authored direction | Keep edge direction |
| Exact coincident joins | Validate succeeds; tolerance is `hatchTolerance(D, M)` | Keep coincident joins |
| `5e-11` rectangle gap | `validate()` succeeds because the gap is inside the weld window; source endpoints stay at the authored gap; the extracted boundary no longer carries the gap point | Never weld a representable gap |
| `1e-6` rectangle gap | `validate()` refuses with `HATCH_INVALID_CONTOUR` | Explicit refusal is allowed |
| Nonfinite edge | `validate()` refuses without a valid fill | Explicit refusal is allowed |
| Copy, paste and clone of a closed spline hatch | Keep degree, knots or weights, and the closed flag | Keep retained source through copy |
| Import `snapSplineEdgeEndpoints` | Snaps `LC_SplinePoints`–line seams inside `1e-7` | Do not weld a representable gap |
| Full-multiplicity limits | Not specified on the hatch path | Specify retained limits |
| DXF/DWG save and reopen of mixed edges, holes and multiple splines | Existing closed-spline and near-unit export cases pass; mixed, hole and multi-spline reopen is not qualified here | H3, not H1 closure |
| Hosted platform CI | Unavailable without an official pull request | Record exact-head CI when a PR exists |

`hatchTolerance` is `max(64*u*M, 1e-9*D, min(1e-8, 1e-6*D))`. On the
`4 x 3` rectangle that value is `1e-8`, so `5e-11` is welded and `1e-6`
is refused.

## Unsupported rows

- Validated hatch loops currently replace a spline source with chord lines.
- `exportLoops` currently flattens two spline loops.
- A representable `5e-11` gap is currently welded by `validate()`.
- Import currently snaps spline-points seams inside `1e-7`.
- Full-multiplicity hatch limits are unspecified.
- Mixed-edge, hole and multi-spline DXF/DWG reopen is not qualified on this branch.
- Hosted platform CI on this branch is unavailable without an official pull request.

H remains open. Closed-spline source retention, rectangle joins and a
subset of export passes do not close H1–H5.

## Qualification receipt

These commands ran on code and test SHA
`3d42d07c22af1ca953d6ef97666783ea277f85d3`, parent D.8
`5cc363b1b4ec47741bcc3e69a129e51a3f690c06`. This receipt does not close H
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
| `build/librecad_tests` | `e86382d5a9dacb8e85c272c0c8d2fc1bc8df98265f8a525c993f2d8c8a954677` |
| `build/librecad_hatch_tests` | `80828047f54f4c6f05f461c4736feb9d022ffce3e466503a4d3fe3f25546f943` |
| `CMakeLists.txt` | `74f4e92fa3f6361961d7071d0038c58e36e72e50de1e9a5d60f1fb2f9c7199e3` |
| `lc_hatch_boundary_contract_tests.cpp` | `3d2f2cf9f6764bd8ebeb0353a373cdd85326597dbd3bc03c598ccfbc3ab80001` |
| `rs_hatch.cpp` | `e2452e6c8b72d9dd20d21d081c2974b880ecef5508055cd36558b7962b197a4c` |
| `rs_hatch.h` | `efa08baa2d99779a68245dce6e2146ecb7055fb3cb1e24deb4c29dcb24065623` |
| `lc_looputils.cpp` | `21ee70e78a119809933d490471806d48224c4e716f7eef37ebebff56ab319206` |
| `lc_loopclassifier.cpp` | `0e1ad1eb7ca943f354d13789c56a29de0daf62e2d3d28232c1e6cf2d751a1721` |
| `lc_filterdxfrwimportannotations.cpp` | `f506d6c2650b2f294a087694158097703e26da10ccbf08c7250cb2d0d1781dfc` |

### RelWithDebInfo commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build/librecad_tests "[h1]"` | 14 | 115 | `4d95cc2230c2126f15024d503cec12724655ad9d6c1c480f63e6931d4b5f7284` |
| `./build/librecad_hatch_tests "[h1]"` | 14 | 115 | `9e472773bb45dbacbafe71ac122280c8c49639d74d22338deec052fa91c6d69a` |
| `./build/librecad_tests "[rs_hatch]"` | 54 | 197 | `efe30f812842f5902d7c68d0c44b9b8558c759ccbe872f913ad461a94a8777c8` |
| `./build/librecad_hatch_tests` | 294 | 157615 | `e67ba56b1a3b054d7d97d046aefcdd5069a3749361c14ee09822709f84eebee7` |
| `./build/librecad_tests "[copy][paste][hatch]"` | 5 | 106 | `85d4d256e62907eb75e6a45d56b16f70fe9fc9179379742c430b4309e789ba56` |
| `./build/librecad_tests "[hatch][spline]"` | 30 | 25966 | `00f4876efca81e5927852838307cb177d9fe3bac930a20d43b638159224398f5` |
| `./build/librecad_tests "[hatch][spline][dxf],[hatch][spline][dwg]"` | 5 | 443 | `62f3cf1d3699347bffe9e1cbcab53d59cce3379e5e46fcd264aa261fef1a1192` |
| `./build/librecad_hatch_tests "[hatch][spline][near-unit]"` | 2 | 146 | `da7ef898494e7be4772f4c2d0b8ace7a3d0c6069fedf7e0da91a6729cd475a3b` |
| `./build/librecad_hatch_tests "[hatch][spline][periodic-net]"` | 9 | 21627 | `17af87ce6641871bd7d3448b715b73672a4759ff39eb81961e478efbf6b6e59c` |

### ASan/UBSan identities

| Artifact | SHA-256 |
| --- | --- |
| `build-asan/librecad_tests` | `9c133dda2cce72289f600ecbb25fd365fcd148d885a3e816df0c9aa775a5474f` |
| `build-asan/librecad_hatch_tests` | `bf9e70a813f5a24118ebbf40227660f40925276822fcb79f3359b44a51f5a95a` |

### ASan/UBSan commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build-asan/librecad_tests "[h1]"` | 14 | 115 | `1b274741175ccd680503f5462621ed72f75fb64b83cefab8541be60f090f0764` |
| `./build-asan/librecad_hatch_tests "[h1]"` | 14 | 115 | `b1474bd94c695d11df292db836e0abc567933fa101631a3c2aaeb313e1ff81ee` |
| `./build-asan/librecad_tests "[rs_hatch]"` | 54 | 197 | `185d3f02c582567c5ead8d52a0309d0ee5aa5a399e1f447a94c2340b9514296c` |
| `./build-asan/librecad_hatch_tests` | 294 | 157615 | `7c1cfe47b0488430c5d8ae9ca785c9cc6b473d63e94248500e5e51fe3b4b601a` |
| `./build-asan/librecad_tests "[copy][paste][hatch]"` | 5 | 106 | `0c438aae787498cb6a09d5180d7427f8412ed99936fb26d9a0d1647f65c3698d` |
| `./build-asan/librecad_tests "[hatch][spline]"` | 30 | 25966 | `0c47434cecd137fb0e9ed2e2476605ef1c7c6a6b284a208b7c00f13b1b4ab543` |

The `[h1]` tag matches the new characterization cases. The full
`librecad_hatch_tests` binary is the broader hatch qualification.
Save/reopen of mixed edges, holes and multiple splines was not run as an
H1 closeout.
