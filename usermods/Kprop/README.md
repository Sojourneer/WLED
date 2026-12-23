---
description: Requirements and preliminary design for the Kprop WLED usermod.
scope: Replication of one effect across identical LED props and prop-level effects.
---

# Kprop

| Date | Summary |
| --- | --- |
| 2026-12-22 | Initial requirements and design. |
| 2026-12-22 | Adopt HexMask's hidden-segment and JSON-state patterns. |
| 2026-12-22 | Clarify preset scope and consolidate outstanding questions. |
| 2026-12-22 | Incorporate geometry, configuration, and effect decisions. |
| 2026-12-22 | Clarify output addressing, palette rotation, and permutation phase. |
| 2026-12-22 | Simplify the color effect to an animated color-wheel offset. |
| 2026-12-22 | List usermod configuration parameters. |
| 2026-12-22 | Propose JSON state variables. |
| 2026-12-23 | Add Kprop enable control. |

## Contents

- [Kprop](#kprop)
  - [Contents](#contents)
  - [Overview](#overview)
  - [Requirements](#requirements)
    - [Rendering and layout](#rendering-and-layout)
    - [Geometry and permutations](#geometry-and-permutations)
    - [Meta-effects and state](#meta-effects-and-state)
  - [Design](#design)
    - [Data flow](#data-flow)
    - [Geometry file](#geometry-file)
    - [Usermod configuration](#usermod-configuration)
    - [JSON state](#json-state)
    - [WLED integration](#wled-integration)
    - [Chase and alternating permutation](#chase-and-alternating-permutation)
    - [Color-wheel effect](#color-wheel-effect)
  - [Validation](#validation)
  - [Status](#status)
  - [Open questions](#open-questions)

## Overview

Kprop is a proposed usermod for installations made up of identical LED props.
It renders a WLED effect for one prop, replicates the result across the props,
and applies optional transformations to whole props. Each prop acts as a
super-pixel for these meta-effects, while retaining the individual LED pattern
from the source effect.

The initial examples are cubes with six LEDs and dodecahedrons with twelve
LEDs, one LED per face. The existing props are wired clockwise from top to
bottom. Their actual wiring is the basis for the geometry definitions; no
additional face orientation or numbering is assumed here.

## Requirements

### Rendering and layout

- Use a separate source segment to run an ordinary WLED effect for one prop.
  The source must not be directly visible on physical LEDs; its pixel addresses
  may overlap the output segment.
- Replicate the rendered source to identical props on the output segment.
  Initially, all physical LEDs controlled by the WLED instance belong to the
  same prop installation. Supporting an output segment covering only a subset
  of the LEDs is a future enhancement.
- Props occupy consecutive, equal-sized blocks. Configure the starting pixel,
  prop count, source segment ID, and output segment ID on the usermod
  configuration page. The starting pixel is an offset within the output
  segment.
- Support the intended ESP32 installations of 16 six-LED cubes (96 LEDs) and
  64 twelve-LED dodecahedrons (768 LEDs).
- Preserve the source effect's per-LED pattern when replicating it, subject to
  the selected permutation and meta-effect.

### Geometry and permutations

- Load the relatively stable prop geometry and its named, geometry-specific
  LED permutations, such as reverse or counter-clockwise, from a JSON file.
  Select the filename on the usermod configuration page.
- Allow a preset to select a permutation by name. Normally it applies to every
  prop. An alternating permutation applies it to every second prop; the other
  props use the unpermuted ordering. Initially, the first prop uses the
  unpermuted ordering.
- Validate geometry, layout, and permutation data before using them. A
  permutation must contain each valid prop LED index exactly once.

### Meta-effects and state

- Implement named, predefined meta-effects in code, rather than defining
  executable effects in the geometry file. Only one meta-effect is active at a
  time.
- Start with a simple chase across props, analogous to a pixel chase and using
  black as the background; an alternating permutation; and a rainbow-like
  effect that animates a color-wheel offset and rotates the hue of the source
  pixel colors across whole props. Speed is the color effect's only parameter
  for now.
- Expose the meta-effect name, its parameters, and the selected permutation
  through JSON state so they can be specified in presets.
- Reject invalid settings rather than using them, and provide feedback on the
  usermod configuration page.
- A moving permutation chase is not required initially.

## Design

### Data flow

```text
source effect -> one-prop frame -> permutation and meta-effect -> output props
                      ^                     ^
                source segment       geometry + JSON state
```

The source effect produces one frame containing the LEDs of a single prop.
Kprop uses the geometry, configured starting pixel, and prop count to map that
frame onto consecutive output props. A permutation changes which source LED is
assigned to which prop LED. The selected meta-effect then determines how each
prop is treated over time.

### Geometry file

Geometry files are named `kprop<n>.json` and stored on the device filesystem.
The configuration page selects the filename. The following is an illustrative
fragment, not a finalized schema or a physical face map:

```json
{
  "prop": [0, 1, 2, 3, 4, 5],
  "permutations": {
    "reverse": [5, 4, 3, 2, 1, 0]
  }
}
```

Each instance has the same number of LEDs, determined by the selected
geometry; instances are consecutive blocks beginning at the configured
starting pixel. Index direction and the complete file schema remain to be
specified. Cube and dodecahedron permutation tables must reflect the actual
props rather than being inferred from their shape names.

### Usermod configuration

These settings are configured on the usermod configuration page:

| Parameter | Purpose |
| --- | --- |
| Enabled | Enable or disable Kprop's overlay. |
| Geometry filename | Select a `kprop<n>.json` file on the device filesystem. |
| Source segment ID | Select the separate, zero-opacity segment rendering one prop. |
| Output segment ID | Select the segment receiving the replicated output. |
| Starting pixel | Set the first prop's starting offset within the output segment. |
| Prop count | Set the number of consecutive, equal-sized props. |

The prop size comes from the geometry file. The selected geometry, source and
output segments, starting offset, and prop count must be compatible. Effect
selection, effect parameters, and the permutation name are JSON state, not
these configuration settings. Changing a Kprop configuration value resets the
running animation to its starting position but preserves the other JSON state. A prop
count smaller than the current chase width or spacing is rejected. If a
selected geometry lacks the current permutation, Kprop retains both settings,
reports the problem, and does not render until it is resolved.
The configuration checkbox and JSON state control the same enable setting.
When disabled, Kprop does not draw its overlay; normal segment output remains.

### JSON state

The following variables are available under a `Kprop` JSON state object.

| Variable | Type and values | Purpose |
| --- | --- | --- |
| `enabled` | Boolean | Enable or disable Kprop's overlay; defaults to `true`. |
| `effect` | String: `none`, `chase`, `alternating`, `color_wheel` | Select one meta-effect; `none` replicates without a meta-effect. |
| `permutation` | String: `none` or a name from the geometry file | Select a permutation; `none` uses the original ordering. |
| `speed` | Integer: 0-255 | Animation speed for `chase` and `color_wheel`; larger values are faster. |
| `width` | Integer: 1 to prop count | Number of consecutive lit props in the chase. |
| `spacing` | Integer: 0 to prop count | Number of black props between lit groups in the chase. |
| `direction` | String: `forward` or `reverse` | Direction of the chase across the prop sequence. |

`width`, `spacing`, and `direction` apply only to `chase`. `alternating`
uses the selected permutation and has no separate parameters. The name
`none` is reserved for the unpermuted ordering. Defaults are `none` for
`effect` and `permutation`, 128 for `speed`, 1 for `width` and `spacing`,
and `forward` for `direction`.

### WLED integration

Follow the [HexMask usermod](../HexMask/usermod_hex_mask.cpp): configure the
source segment with zero opacity so it renders without directly contributing to
the output, and read its rendered pixels in `handleOverlayDraw()` to compose
the output. As in [HexMask's setup](../HexMask/readme.md), the source may
share pixel addresses with the output segment. WLED calls the overlay hook
after segment effects and blending, before physical output
([`FX_fcn.cpp`](../../wled00/FX_fcn.cpp)).

Use `addToJsonState()` and `readFromJsonState()` to expose and receive Kprop
settings. Presets containing Kprop JSON are passed through state
deserialization when applied ([`presets.cpp`](../../wled00/presets.cpp)).
Custom JSON presets can specify Kprop state. Automatically capturing Kprop
state through the Save State UI is not required.

### Chase and alternating permutation

Implement a simple pixel-style chase at prop granularity, using black for the
background and exposing the applicable chase parameters through JSON state.
For alternating permutation, start with the first prop unpermuted and apply the
selected permutation to the second, continuing in that pattern. This can be
refined through experimentation.

### Color-wheel effect

Animate a single offset around the full color wheel and apply the same hue
rotation to the source pixel colors on all props. Speed controls the animation.
This does not require a palette and is not equivalent to shifting the source
effect's own palette sampling.

## Validation

- Verify each geometry and permutation against its actual prop wiring, and
  reject duplicate, missing, or out-of-range permutation indices.
- Check replication on both target sizes, including the first and last props;
  verify the source does not directly contribute to physical output.
- Exercise the chase, alternating permutation, and color-wheel effect across
  whole props, including speed changes, preset recall, and source colors with
  no hue.
- Test malformed geometry, invalid names, and mismatched segment lengths
  without silently producing misleading output.
- Build for the intended ESP32 target and validate behavior on hardware.

## Status

Requirements and design only. The usermod, geometry files, state schema, and
hardware behavior have not yet been implemented or verified.

## Open questions

None currently.