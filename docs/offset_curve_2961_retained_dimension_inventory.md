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
