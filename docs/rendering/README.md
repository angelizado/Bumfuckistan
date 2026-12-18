# Rendering workstream: status

Owner: rendering / visual asset loading. Physics is owned separately and is
not touched by anything here.

| Doc | Contents |
|---|---|
| [VIEWER.md](VIEWER.md) | Build, run, controls, inspection modes, local asset prep |
| [COORDINATES.md](COORDINATES.md) | Authored → view → clip conventions and evidence |
| [VISUAL_ASSETS.md](VISUAL_ASSETS.md) | Research: original visual map chain, `.skate`, licences, plan |
| [PHYSICS_TESTING.md](PHYSICS_TESTING.md) | **Use the renderer for physics testing**: embeddable `DebugViewer`, debug draw, body snapshots |
| [SKATER_ASSETS.md](SKATER_ASSETS.md) | Default CAS skater/board asset preparation and first physics-playtest milestone |
| [PHYSICS_PLAYTEST.md](PHYSICS_PLAYTEST.md) | XInput-controlled movement prototype and run instructions |
| [RENDER_SNAPSHOT_INTERFACE.md](RENDER_SNAPSHOT_INTERFACE.md) | Snapshot interface design (implemented as `skate3/render/snapshot.hpp`) |
| [SHADER_REBUILD_PLAN.md](SHADER_REBUILD_PLAN.md) / [TRANSLATOR.md](TRANSLATOR.md) / [RX2_WORLD.md](RX2_WORLD.md) | Original-shader path, vendored translator, native map reader |
| [HANDOFF.md](HANDOFF.md) | Ready-to-paste handoff prompt for a new session |

## Implemented (milestone 1: diagnostic collision viewer)

- `viewer/`: a standalone CMake project and Win32 window with a Vulkan 1.3
  swapchain (dynamic rendering, synchronization2, reverse-Z depth).
- Loads `*.s3collision` through the existing read-only `load_collision_asset`
  / `CollisionWorld`. It doesn't fork, copy or modify skate3_core sources.
- Free-fly debug camera, original collision triangles, world axes, authored
  spawn and heading arrow, and map bounds.
- Inspection modes:
  - colour by shaded / surface ID / group ID / mesh / sidedness / raw edge bytes
  - wireframe off / overlay / only
  - click to pick through `debug_raycast`
  - isolate one surface/group/mesh
- Screenshots (`--screenshot`), scripted resize/minimise test, clean-shutdown
  report, and optional validation layers (a run fails with exit 5 if the layer
  reports anything).
- `tests/rendering`: headless camera/packing/gizmo/PNG/resolution-policy
  tests, plus an optional University fingerprint check.
- Internal render resolution is separate from the window: **parity 1280x720**
  by default, or **native**, where every pass renders at the output size
  (never an upscaled 720p image). Presentation is a separate blit, and
  captures always read the unscaled internal image. See VIEWER.md
  "Render resolution".

## Recovered vs approximated in this viewer

| Item | Status |
|---|---|
| Collision positions, surface/group IDs, edge bytes, sidedness, mesh names | Original data via the existing decoder (unchanged) |
| Coordinates | Authored space, no conversion. Right-handed, Y-up interpretation is REFERENCE (Rust), not TU3-verified |
| Heading arrow direction | Rust-reference convention, unverified |
| Edge-byte meaning, edge index ↔ corner pairing | Raw bytes only. Semantics not decoded; the edge k = corner k→k+1 pairing is an assumption |
| Shading, colours, background | Diagnostic only, not Skate 3 lighting/material/colour |
| Mesh filtering | Rust bridge policy (`--include-surfaceless` shows all) |

## Not implemented / next

1. **Basic visual map render: done, from the converted `.skate` intermediate**
   (`assets/`). It gives textured geometry with lightmaps, alpha test and
   blend, and basic albedo × lightmap shading; see VIEWER.md. It is a working
   base, **not** the parity path.
   Next for parity, per VISUAL_ASSETS.md §4b: a native loader for the original
   BIG v3 → SFIL/RefPack → RX2 arenas (meshes, materials by GUID, BC textures
   with Xenon untiling and the original mips), then the original Xenos
   shaders translated through ReXGlue's BSD-3 translator.
2. **Licence:** the project chose GPL-3.0. `assets/src/skate_map.cpp` and its
   header are a port of the GPL-3.0 Rust reader and carry SPDX headers and
   attribution. The zlib inflater is original code. A root `LICENSE` file has
   not been added yet; that needs the repo owner's agreement. No Skate3Recomp
   or Skate 1 code is used.
3. Lighting/material reproduction needs independent analysis of the user's
   own TU3 shaders. No visual parity is claimed.
4. The viewer can inspect local character assets, and the XInput kinematic
   prototype supports early movement experiments. The default play launcher
   uses proxy bodies while stock CAS assembly, animation and native gameplay
   controls are integrated; see [SKATER_ASSETS.md](SKATER_ASSETS.md).

## Dependencies

| Dependency | Use | Licence | Scope |
|---|---|---|---|
| zlib inflater (`assets/src/zlib_inflate.cpp`) | `.skate` block decompression | original code in this repo | `skate3_assets` |
| LunarG Vulkan SDK 1.3+ (headers, `vulkan-1` loader lib, `glslc`, validation layer) | GPU API, shader compile, debugging | Apache-2.0 / MIT components (see SDK) | `skate3_renderer` / `skate3_viewer` only |
| Win32 API (Windows SDK) | Window, input | Windows SDK | `skate3_viewer` only |

Nothing is downloaded at build time. No dependency or flag is added to
`skate3_core`. The renderer *inherits* core's `/W4 /WX /fp:strict /permissive-`
through the `skate3_core` link and does not relax them.
