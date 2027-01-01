# Retained dimension compatibility inventory

This inventory reconciles D.1 dimension classes with the current copy/paste
contract. It does not close D or advance D.1–D.8 credit. Cached-dimension
support is limited to the rows marked retained. Regeneration of a selected
root is not retained-cache support.

D.1 recorded the pre-integration baseline on
`cursor/offset-retained-dimension-4f9f` at `4b1a60a2ec1b72ae82e14213c5d79ef37819c4f9`.
That baseline regenerated a selected stale aligned display, refused a disabled
INSERT whose cached children did not match the block, and accepted most
selected built-in subtypes through the ordinary clone path.

## Selected roots

| Class | Copy/paste | Display | Notes |
| --- | --- | --- | --- |
| Aligned | Retained | Stale definition, label, arrows and glyph visibility stay with the transformed cache | Unresolved override names refuse before publication. Nonuniform scale, shear, singular and nonfinite transforms refuse. Custom arrow-block INSERTs in the cache refuse. |
| Linear | Retained | Same retained contract as aligned | Same transform and resource limits. |
| Angular | Not retained | Selected copy still uses the ordinary clone path | `cloneRetainedTransformedForCopy` refuses. |
| Diametric | Not retained | Selected copy still uses the ordinary clone path | `cloneRetainedTransformedForCopy` refuses. |
| Radial | Not retained | Selected copy still uses the ordinary clone path | `cloneRetainedTransformedForCopy` refuses. A disabled INSERT cache refuses and a later sibling still copies. |
| Ordinate | Refused | Selected rendered ordinate copy stays refused | Same D.1 refusal. |
| Arc length | Not retained | Selected copy still uses the ordinary clone path | `cloneRetainedTransformedForCopy` refuses. |
| Derived aligned or linear subclass | Not retained | Selected copy currently slices to exact `RS_DimAligned` or `RS_DimLinear` through the ordinary path | `cloneRetainedTransformedForCopy` refuses a derived type. No production subclass exists in this tree; a test-only derived type records the observed slice. |

## Disabled INSERT caches

| Cache contents | Copy | Notes |
| --- | --- | --- |
| Aligned or linear retained cache | Admitted when the rest of the INSERT contract holds | |
| Angular, diametric, radial, ordinate or arc cache | Refused; a later independent sibling still copies | |
| Cached children that do not match the block, including the D.1 hidden-glyph INSERT | Refused | |
| Derived aligned or linear block child | Currently copies after INSERT update slices the cache to exact aligned or linear | The block definition still holds the derived type. This is not retained support for that subclass. |

## Persistence

Retained copy and paste are an in-memory clipboard contract. This inventory
does not qualify DXF or DWG save/reopen of a stale retained display.

## Unsupported transforms and resources

- Nonuniform scale, shear, zero scale and nonfinite rotation refuse retained aligned/linear staging.
- Missing styles, linetypes, text styles, fonts or arrow blocks refuse without publishing those names.
- Destination same-name definitions win and stay in place.
- After a table record is published, a later failure keeps that record and refuses the rest of the same copy batch.
- Angular, diametric, radial and arc selected copies still regenerate through the ordinary clone path.
- Derived aligned and linear selected copies currently slice to the exact base type.
- Disabled INSERT caches of derived aligned or linear block children currently copy after that slice.
- DXF or DWG save/reopen of a stale retained display is not qualified.
- Hosted platform CI on this branch is unavailable without an official pull request.

D remains open. Aligned and linear retained passes do not close the other dimension classes.

## Qualification receipt

These commands ran on code and test SHA
`58a9370353e2ab15f567182c940e98302ae15f4f`, parent D.7
`84987b17916a21c7b937be5fd1c92296aaa606fa`. This receipt does not close D
or advance D.1–D.8 credit.

Platform: Darwin arm64, macOS 27.3.1, Apple clang 21.0.0, Qt 6.12.1.
Catch2 skips: 0 on every suite below. Hosted platform CI is unavailable
without an official pull request.

RelWithDebInfo configure:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTS=ON -DQt6_DIR=/opt/homebrew/lib/cmake/Qt6
cmake --build build --target librecad_tests librecad_offset_creation_action_tests librecad_text_source_tests -j 8
```

ASan/UBSan configure:

```
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTS=ON -DQt6_DIR=/opt/homebrew/lib/cmake/Qt6 -DCMAKE_C_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-asan --target librecad_tests librecad_offset_creation_action_tests librecad_text_source_tests -j 8
```

ASan filtered runs used
`ASAN_OPTIONS=detect_container_overflow=0:halt_on_error=1:abort_on_error=1`
and `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`. Without
`detect_container_overflow=0`, Catch2 aborted in `Catch::trim` while
copying the filter argument, before any test ran. The unfiltered
`librecad_text_source_tests` ASan run passed with default ASan options.

### RelWithDebInfo identities

| Artifact | SHA-256 |
| --- | --- |
| `build/librecad_tests` | `9b7bbf4e99e1aead0c5e045f5be13f444200f93d882449133e7425d2956728ed` |
| `build/librecad_offset_creation_action_tests` | `235ba2a88c33e0271b588be1436adacb843380a9e3d84850a544020e06accf9a` |
| `build/librecad_text_source_tests` | `bcf21b4feb57bab38dd27c341d707dc3fc07331f3fe7a859752f354b41c23df9` |
| `CMakeLists.txt` | `0a233b818b46c64ac81972c7b2bbfdc9e8933b9f7f1b6951f5927b0ba812ed40` |
| `lc_dimension_retained_copy_tests.cpp` | `4647d6a2b865ac2e0e916c9b80768d32e6564bee720d9bb42fc171df996c4691` |
| `lc_retained_dimension_qualification_tests.cpp` | `08a66561c44fcc2651033fac459bcced0c06d9830f52d0a6d1280466ead8d521` |
| `lc_copyutils.cpp` | `753ffc487749c17d9d7a1774fca1543f4c226feceae20e60e0f0df7a84ee5e43` |
| `lc_copyutils.h` | `e4ca04bfa1ba9bc0579cea119c4668894277d61570a684ea79f8c65e37e21071` |
| `lc_copypublicationfault.cpp` | `858aa287bf57bebd63e99c661b19fe4338c2d40f15ae9c657bd8a597177a20e2` |
| `lc_copypublicationfault.h` | `d00be8e5e240a4ef9d9c9c7011f9e23b56f7d0b883b0e5b23edd87499522b555` |

### RelWithDebInfo commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build/librecad_tests "[d2]"` | 3 | 631 | `11e069c1902da54eb282c7efc3843671ac89527f566880f3f649d0810cd47efd` |
| `./build/librecad_text_source_tests "[d3]"` | 1 | 32 | `d6436346c894ef4ed8825842531abe0ef06bff7d247664eb8a4103698f7df7c0` |
| `./build/librecad_text_source_tests "[d4]"` | 1 | 93 | `de6434fb4f2d3c3d23d746ff4936c0bcb619ddefd1beb8027ef6c9b4c8ebb556` |
| `./build/librecad_text_source_tests "[d5]"` | 3 | 57 | `57f4676680abac60339d0908daa14e7b8cbc1892b23da696f8838d8a9b48db5b` |
| `./build/librecad_tests "[d6]"` | 10 | 132 | `f42c0905013363ff6e23f07fd25536bbb4e53901e5a0dd506387cf8606919bb1` |
| `./build/librecad_tests "[d7]"` | 8 | 86 | `18809d06027fbce82e8ea14c9316bc183c6b794e931d22a55e3079627b490800` |
| `./build/librecad_tests "[d8]"` | 7 | 185 | `de73751e0109896d7c043a53d6da524e3a9042c7f730aad03d8afe26cefbb8fe` |
| `./build/librecad_tests "[retained][characterization]"` | 5 | 210 | `37efa32b0f7233f6231de651a14be573ac8c316867bc958526c5b2696afb8e0a` |
| `./build/librecad_tests "[dimension][arrow]"` | 13 | 1467 | `b553e46f630e791a0c6852c3e43fcc0e5dd554c5eea1ce42e1e2205e9bde6d5b` |
| `./build/librecad_tests "[dimension][clipboard]"` | 6 | 89 | `6bf7f64bf1aa26f76d611de6d7f1095fbc44b7e1ea31e0573a7fb0c46596bc0e` |
| `./build/librecad_tests "[copy][insert]"` | 76 | 5890 | `7c5cb2adeb9b4f173b56189400a1819bbec9294bb9397ec0792095f2478fc4c6` |
| `./build/librecad_tests "[copy][paste]"` | 85 | 6130 | `0a6ba4ed662df4bad1bdb95c3c27833cc796cd9923b6099a5f1734c6abea2448` |
| `./build/librecad_tests "[copy][dimension]"` | 32 | 771 | `4860620dba9c611f5d24f9747b68783282f0fff983f5b3c79876c4ca10724150` |
| `./build/librecad_tests "[modification]"` | 109 | 98945 | `d659844900e28344cdc0528976ffeba47bc0de3d3c3d1b1c83389a206d5c8a51` |
| `./build/librecad_text_source_tests` | 39 | 3236 | `8f1290611d189c0833418230ba11b30d1314a3ca103e1b7776e1ba14132d6127` |
| `./build/librecad_offset_creation_action_tests "[d6]"` | 10 | 132 | `2de4a11dab9c9787dfe2c49a7c4908fb7e22cbdc7768050faff655e0d5751c13` |
| `./build/librecad_offset_creation_action_tests "[d7]"` | 8 | 86 | `3db23df2b31ec4e30584b3a3fb566de771e78ef823fb7232cf0fc07cc0f3d252` |
| `./build/librecad_offset_creation_action_tests "[d8]"` | 7 | 185 | `ecb3e148eba503f0050f7e9efef1c9bd457bd63a1735088348360eb179aad1a9` |
| `./build/librecad_offset_creation_action_tests "[copy][insert]"` | 76 | 5890 | `36444ee3f1457c3d7a2f8a41f9fd8e557578b136b6d538f2b186b272087c59d9` |

### ASan/UBSan identities

| Artifact | SHA-256 |
| --- | --- |
| `build-asan/librecad_tests` | `befa438e1bf8f4c44bce9a3d8f0621c9ae949f546181a70ec49f8bd7768f2f7f` |
| `build-asan/librecad_offset_creation_action_tests` | `ecca2acf93a37dd17386d7f4d96da4ba8b747ad95969a75cbf84484be3761a1f` |
| `build-asan/librecad_text_source_tests` | `73e594a0c7ae8715c8bb5fd09e3a8f65c9699fe21585aae9b76fff5df3f6c732` |

### ASan/UBSan commands and counts

| Command | Cases | Assertions | Log SHA-256 |
| --- | --- | --- | --- |
| `./build-asan/librecad_tests "[d2]"` | 3 | 631 | `106e74d39e32ddfbf7a5533a85fe449c9bda63f3e80dca94300cf7997264eff2` |
| `./build-asan/librecad_text_source_tests "[d3]"` | 1 | 32 | `944deff7f9e9881369918ff7dc88f9da48609d5bd82d0e033854eaee046ce0d6` |
| `./build-asan/librecad_text_source_tests "[d4]"` | 1 | 93 | `33079c3d744600afcc3301e8caa888bdfa7932e2f0fe5b0e0aaa041a2ab7cd9f` |
| `./build-asan/librecad_text_source_tests "[d5]"` | 3 | 57 | `c521d66662c79553ba59ccfbe6f7a4ae392d2dbfe9854a9e022a3c1ea7adeb2e` |
| `./build-asan/librecad_tests "[d6]"` | 10 | 132 | `ad0b2e4f7e5c16ba2c298a15424299d0690ed1532b26cbc69e525d51d9e5dd30` |
| `./build-asan/librecad_tests "[d7]"` | 8 | 86 | `43ea09f0e447643edf48655b807a949395846a5524636f50fa3c1f1541c2bf9c` |
| `./build-asan/librecad_tests "[d8]"` | 7 | 185 | `491466e2ecee6cdbf0edda2e39ea0f00f4b77219ad665bc43d5598205c5b60f5` |
| `./build-asan/librecad_tests "[retained][characterization]"` | 5 | 210 | `579ab9ad3a7eb1cf8d497338f83c68814d0f32f9a74923ea90c58fe3451f52d0` |
| `./build-asan/librecad_tests "[dimension][arrow]"` | 13 | 1467 | `bc2f90bb7339cf8c20f5d620561465666469b3e51e9f558142b774b77cb3e6b5` |
| `./build-asan/librecad_tests "[dimension][clipboard]"` | 6 | 89 | `75cf0db4f95c336093b3401d540fceaa5039f9a9c48592ce64d59345f88225c5` |
| `./build-asan/librecad_tests "[copy][insert]"` | 76 | 5890 | `ca8eb2b9cc9272fb7da17d17eb5a3d09b675129bac3b8e475ab24c2adb133a16` |
| `./build-asan/librecad_tests "[copy][paste]"` | 85 | 6130 | `6c410a52c25be99450994d23ca17531e7d8cb15ede376a8992e995489d163127` |
| `./build-asan/librecad_tests "[copy][dimension]"` | 32 | 771 | `3b7d5928d31d1c76249d01a2dea6553dd7813b3578dce4b7614d8fdcd4cc960b` |
| `./build-asan/librecad_tests "[modification]"` | 109 | 98945 | `602cbe85defd27f191bf060ea13e3db9f68cae88e5a8cc3eeb1c14acbc47489d` |
| `./build-asan/librecad_text_source_tests` | 39 | 3236 | `6e9a4921212be09c8e6a0c63825c6b2dc70e78a564640b82d1208acad2743b5f` |
| `./build-asan/librecad_offset_creation_action_tests "[d6]"` | 10 | 132 | `616f0ed45bfbdd367cd0288c2ea69ca1eee8149ecdf3d846ac16fab89bb2f00e` |
| `./build-asan/librecad_offset_creation_action_tests "[d7]"` | 8 | 86 | `763fe4229224c50d960f1595c3fe12695a15edca89878c5d98c435e276a7947f` |
| `./build-asan/librecad_offset_creation_action_tests "[d8]"` | 7 | 185 | `1bf882a52b62817dda8af5e0088920ab7966a824dc3c63179ec10bae6f03cad1` |
| `./build-asan/librecad_offset_creation_action_tests "[copy][insert]"` | 76 | 5890 | `c43b42e38b456e64dbd3a88d875f95c170d59fe606b3a33f0e59e7a3652cb904` |

The `[d3]` tag matches one retained-text case. The full
`librecad_text_source_tests` binary is the focused text qualification.
Save/reopen was not run because persistence is outside this in-memory
clipboard contract.
