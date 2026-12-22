---
description: Proposed implementation plan, concerns, and questions for Kprop.
scope: A 1D WLED usermod for replicating one effect across identical props.
---

# Kprop implementation plan

| Date | Summary |
| --- | --- |
| 2026-12-22 | Initial plan for review. |

## Contents

- [Kprop implementation plan](#kprop-implementation-plan)
  - [Contents](#contents)
  - [Scope](#scope)
  - [Implementation](#implementation)
  - [Validation](#validation)
  - [Concerns](#concerns)
  - [Questions](#questions)

## Scope

Implement the behavior in [README.md](README.md) as a **1D usermod**. HexMask
is a reference for hidden source segments and the overlay hook, not for 2D
rendering.

Keep the implementation in `usermods/Kprop/`. Do not rearchitect WLED, change
its core or build configuration, create commits, or make GitHub changes.

## Implementation

1. **Usermod and configuration**
   - Add the usermod and its `library.json`, following existing usermod
     registration and configuration patterns.
   - Expose the geometry filename, source and output segment IDs, starting
     pixel relative to the output segment, and prop count on the usermod
     configuration page.
   - Load the selected geometry file from the device filesystem. Report
     invalid configuration on the usermod configuration page.

2. **Geometry and replication**
   - Read the `prop` array and named permutations from the JSON file.
     Check that mappings have the correct length and contain each index once.
   - Proposed mapping convention: each array position is an output LED within
     a prop, and its value is the source LED index to copy. `prop` is the
     unpermuted mapping; a named permutation is an alternative mapping. For
     the README's `reverse` example, output LED 0 reads source LED 5.
   - Read one prop's pixels from the hidden 1D source segment, then write them
     into consecutive, equal-sized prop blocks in the output segment using
     `handleOverlayDraw()`.
   - Check the configured segments and output range before rendering.

3. **State and meta-effects**
   - Implement the documented `Kprop` JSON state variables using
     `addToJsonState()` and `readFromJsonState()`, so custom JSON presets can
     select them. Save State UI capture is not required.
   - Implement plain replication, a simple black-background chase, alternating
     permutation, and a shared animated color-wheel rotation. Use the
     parameters listed in the README and existing WLED color functions.
   - Reject invalid settings instead of using them, with useful feedback.

4. **Documentation**
   - Update [README.md](README.md) with the actual JSON format, configuration
     and state examples, defaults, and any implementation limits.

## Validation

- Check replication and named permutations, including alternating props,
  chase width and spacing, and color-wheel speed.
- Check geometry and segment errors, JSON state changes, and preset recall.
- Run `npm test` and the web build before the required ESP32 firmware build.
  Also compile a configuration that actually includes Kprop; a plain
  `esp32dev` build alone would not necessarily compile the usermod.
- Hardware testing on the cube and dodecahedron installations remains for
  the owner. Compilation alone cannot verify the wiring or visible effects.

## Concerns

- The sample geometry does not define the complete JSON format or actual
  cube/dodecahedron permutation tables. Do not invent geometric rotations from
  the shape names.
- The source must remain hidden while its rendered pixels are readable. The
  HexMask pattern is relevant here; use 1D indexing for Kprop.
- The overlay writes to the final frame, so segment boundaries and normal
  output on/off and brightness behavior need to be respected.
- Hue rotation should leave black and gray unchanged and preserve any white
  channel. The target installations include up to 64 props, so do not impose
  a smaller prop-count limit.
- WLED reads usermod configuration before `setup()` and can receive state
  changes while rendering. Follow existing WLED patterns when loading
  configuration and updating shared state; do not introduce a new core
  architecture.
- An ESP32 build without Kprop enabled cannot establish that the usermod
  compiles. Preserve the existing local PlatformIO override when setting up a
  Kprop-specific build.

## Questions

1. **Named geometry permutations:** Should the initial implementation include
   only an illustrative identity/reverse geometry file, leaving other named
   permutations to be supplied later? The physical clockwise-to-bottom
   wiring is accepted as given; I do not have the index arrays for additional
   permutations.
   A: Permutations are defined in json as name:list_of_permuted_indices.
   The software does not have a seperate source of information for this.

2. **Segment options:** Is it sufficient for the first version to use ordinary
   1D source and output segments without grouping, spacing, mirroring, or
   reversal? Supporting those segment options may affect how the segment's
   indices map to the final output.
   A: I don't know how those options are presented to the usermod.
      I have no plan to use them.  Is there are problem if they are used inadvertently?  Can they be ignored?