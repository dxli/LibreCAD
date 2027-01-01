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

## Unsupported rows

- A near-flat polyline bulge whose reconstructed arc endpoints miss the
  neighbouring vertices by more than the per-axis 8-ulp bound is refused.
- Mixed-edge, hole and multi-spline DXF/DWG reopen is not qualified on this
  branch.
- Hosted platform CI on this branch is unavailable without an official pull
  request.
- Fit-intent decisions that need a maintainer are unchanged.

H remains open. Closed-spline source retention, rectangle joins and a
subset of export passes do not close H1–H5.

## Qualification receipt

These commands ran on code and test SHA
`1cf836db4ac2bb6fbebd2249bf868f27537f139b`, parent inventory
`9be0c3a358269161f6779f9283d1538b1321b86d`. This receipt does not close H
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
| `build/librecad_tests` | `040dd03d6ddcd95bf7a7da2ea113c8c8ac9450ed2b261427f87523fdb66bf38e` |
| `build/librecad_hatch_tests` | `178ef171b62d82cf5eec36fa014fd0cf26e8f1e1435ef43fd82a2f2a12971b26` |
| `CMakeLists.txt` | `74f4e92fa3f6361961d7071d0038c58e36e72e50de1e9a5d60f1fb2f9c7199e3` |
| `lc_hatch_boundary_contract_tests.cpp` | `e4a090604611cb25a62c5180eb8b14a489de8de78894d40f8ce1627cb692ce47` |
| `rs_hatch.cpp` | `dc9a5af3ba475a9b75a4b921fc1b2c3c529b65d39ed81566f75d4f58c29c23d5` |
| `rs_hatch.h` | `efa08baa2d99779a68245dce6e2146ecb7055fb3cb1e24deb4c29dcb24065623` |
| `lc_looputils.cpp` | `f22b7ae31a9163009b22606cd5e146f728f4ad6dec2456587c8c633c07cf24cb` |
| `lc_looputils.h` | `eb4a66446b9f05123092b0f49ed7e7e6cb3b5e9e434d9a9b3a9ec1703e4cd481` |
| `lc_loopclassifier.cpp` | `1532be90a968f78e5d2d99e2c377fab38472c462695d5eb5c825d43f9995be83` |
| `lc_pathbuilder.cpp` | `198898eb0a5d4c559d9042de8125a08cdbe651bca16b5d20a181a3914024c4c3` |
| `rs_entitycontainer.cpp` | `faa4c1dfc2667b15ce683d31260a0493e75b4e3e68550b462d49a640fa986d91` |
| `lc_filterdxfrwimportannotations.cpp` | `28b06fe900e9bdff0cfcbd947dc972d35d2b2d8c1c2b71ee4486ef131206095f` |
| `rs_hatch_tests.cpp` | `193c648b9bef893db55d10edb8e68d78958b4fca5ce00caea2e5b274814b935c` |
| `lc_looputils_tests.cpp` | `be2ff395fd0d208bcfa0ac248973e9bee75e47a230683e3757c17fe522873377` |

### RelWithDebInfo commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build/librecad_tests "[h1]"` | 18 | 147 | `bfc029be9ad5e67687e6ab1bd6ef10af222ee3479c1efc9e14e573af62f601d9` |
| `./build/librecad_hatch_tests "[h1]"` | 18 | 147 | `d1d7a2860f6ac7bd0533c469e8710a6d4be0706744105b8c88a1e23b612e0e93` |
| `./build/librecad_tests "[rs_hatch]"` | 54 | 198 | `3ae433833542a14f10da76167d72d51971df76a460989d6c78b061c879d26329` |
| `./build/librecad_hatch_tests` | 298 | 157625 | `559af30bc2a6891b2403d6eba31ee04d3179a61b4772cc6c3a70ab60c1c5b84a` |
| `./build/librecad_hatch_tests "[lc-hatchfix]"` | 130 | 89303 | `04c95a34cb299a43a2aad0e696f0c316376944a8af5bfb913d4b08cbbf0986c5` |
| `./build/librecad_tests "[copy][paste][hatch]"` | 5 | 106 | `dbdd420ae3d866ad5a20a3ccc8b4a81dbf3bb1add97d0bcc59d425e297e6eb18` |
| `./build/librecad_tests "[hatch][spline]"` | 31 | 25980 | `9f9224847dc452f88d0cb1e784868e66b7c81c0cc97e947fb590dd37da62c444` |
| `./build/librecad_tests "[hatch][spline][dxf],[hatch][spline][dwg]"` | 5 | 443 | `bf72f5488b9e98bbb876f4084da34829b8f566afc3e1d21189705a75fde73759` |
| `./build/librecad_hatch_tests "[hatch][spline][near-unit]"` | 2 | 146 | `51dc01ace62e42e1999a2e5594e1c3625fa94f31b30473f5b51f01bb86e30a4b` |
| `./build/librecad_hatch_tests "[hatch][spline][periodic-net]"` | 9 | 21627 | `ad1653b6237d5c3072e00728f152abe9742b18a3765ded09705c4b3a33c79fb6` |

### ASan/UBSan identities

| Artifact | SHA-256 |
| --- | --- |
| `build-asan/librecad_tests` | `1bd5e1857549755bf5c9ce42b888a4c5bfa5524bd958907742ef7eb75571e00d` |
| `build-asan/librecad_hatch_tests` | `6196a09592835e4ca6497a2311bb59aadb944ed75a584cb21299bac37f41f66b` |

### ASan/UBSan commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build-asan/librecad_tests "[h1]"` | 18 | 147 | `22db38cf0a214e8054fce8b479a5a20775886427f99c8054f708a82c1a7453d2` |
| `./build-asan/librecad_hatch_tests "[h1]"` | 18 | 147 | `77d52c55868d17cddd83fb06729ad9a9eced0099a0e521db31dde7218e523fa1` |
| `./build-asan/librecad_tests "[rs_hatch]"` | 54 | 198 | `512606c7d5fce84a3b179b97599fb1ee14aaddefe4742c68623a751a779809ff` |
| `./build-asan/librecad_hatch_tests` | 298 | 157625 | `7bb1ac285b2d9d48628a2e9c98c0b22e6c75cfa0c7b0bf3823e947c48742d3b1` |
| `./build-asan/librecad_tests "[copy][paste][hatch]"` | 5 | 106 | `ed8d401d7f673ff6697e06e6319aec35a9086795331bb636e1cda8b0883c038b` |
| `./build-asan/librecad_tests "[hatch][spline]"` | 31 | 25980 | `20c8cd13952b546124b03f959067647f70ed6f0931e39d1fb07731321173bc80` |

The `[h1]` tag matches the H1 contract cases. The full
`librecad_hatch_tests` binary is the broader hatch qualification.
Save/reopen of mixed edges, holes and multiple splines was not run as an
H1 closeout.
