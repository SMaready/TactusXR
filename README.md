# Tactus XR

**A modular VR interaction toolkit for Unreal Engine 5.7.** Build hands-on VR training procedures as data: grab objects, place them in slots, turn dials and open doors, and let a procedure runner track order, item state and mistakes, show instructions on an in-world dashboard, and export a scored session.

Built in C++ as an Unreal plugin, with every mechanism exposed to Blueprint. OpenXR-based and tested on Meta Quest 3 over Link (PC VR).

![Session export from the demo](Docs/images/json-results-export-example.png)

> **Demo:** a two-room hospital sterile processing simulator built entirely from this toolkit: rinse instruments, load a pass-through washer, run a cycle, then assemble a clean tray. Putting a clean instrument back in the sink re-contaminates it and costs points.


https://github.com/user-attachments/assets/8d2b35ad-8675-4c9b-84ba-5494368bfef6


---

## Features

- **Interaction contract.** Flat capability interfaces (`ITactusInteractable`, `ITactusGrabbable`, `ITactusActivatable`) that any actor can implement in C++ or Blueprint. Hover, grab and activate are separate phases, with per-hand hover counting.
- **Sockets with catch volumes.** Slots accept objects by tag. A shared box on the owner (a tray, a sink, a rack) defines where a released object is caught; the nearest free, matching slot takes it.
- **Constrained mechanisms.** One class for doors, drawers, dials, levers and buttons: linear or angular, one axis, normalized 0 to 1, with detents and threshold events.
- **Task graph.** Procedures are Data Assets. Steps have prerequisites and conditions (`SocketFilled`, `ValueAtLeast`, `ValueAtMost`, `Manual`), can require an item state, and can change item states when they complete. A runner re-evaluates the whole procedure against the world on every event.
- **Zone rules.** Generic, data-driven state changes, such as "an item placed on an actor tagged `Sink` loses `Clean`, gains `Dirty`, and counts as a violation". No domain logic in C++.
- **Scoring and export.** Order errors, state violations and invalidations are scored with weights set on the procedure. A JSON session file (summary, per-step timing, full event log) is written on completion.
- **Instruction dashboard.** A world-space UMG panel that shows the current step, instructions, errors, time, score and controls, driven entirely by the runner.
- **VR pawn.** Enhanced Input with semantic actions (no headset-specific code), smooth locomotion with snap turn, floor-plane movement, true-scale tracking.

## Requirements

- Unreal Engine **5.7**
- Plugins enabled: **OpenXR**, **XRBase**, **Enhanced Input**
- A PC VR headset (tested on Meta Quest 3 with Meta Quest Link)

## Installation

1. In your project, create a `Plugins` folder next to the `.uproject` if it does not exist.
2. Clone this repo into it as `Tactus`:
   ```
   git clone https://github.com/<your-username>/TactusXR.git Plugins/Tactus
   ```
3. Right-click the `.uproject`, choose **Generate Visual Studio project files**, and build the **Development Editor** target.
4. Open the project and confirm **Tactus XR** is enabled under **Edit > Plugins**.

`Plugins/Tactus/Content/Maps/TestBench` contains a small test level with a drawer, a dial, a tray and a three-step procedure.

## Building a procedure in five steps

1. **Place interactables.** Use `TactusInteractableProp` (or your own actor implementing the interfaces) and give each a tag, for example `Instrument`, plus a `TactusStateComponent` if it has states such as `Dirty`.
2. **Add sockets.** Add `TactusSocketComponent`s to a tray or container, set `Accepted Tag`, and add a Box Collision tagged `TactusCatch` covering the area that should catch released objects.
3. **Add mechanisms.** Create Blueprint presets of `TactusConstrainedActor` for doors and dials (axis, travel, detents, thresholds) and tag them, for example `WasherDoor`.
4. **Write the procedure.** Create a `TactusProcedure` Data Asset. Add steps that reference the tags above, with conditions, prerequisites, required item states and effects. Add zone rules for contamination-style mistakes.
5. **Run it.** Place a `TactusProcedureRunner` in the level and set its procedure, then place a `TactusDashboardActor`. Press Play.

Logging uses the `LogTactus` category. For detail (socket decisions, state changes), run `Log LogTactus Verbose` in the console.

## Architecture

See [Docs/architecture.md](Docs/architecture.md) for class and sequence diagrams of the interaction contract.

Design rule used throughout: **C++ for mechanism, Blueprint and Data Assets for configuration.** The plugin has no dependency on any demo content and contains no third-party assets.

| Part | Role |
| --- | --- |
| `UTactusInteractorComponent` | One per hand; finds the closest interactable and owns hover, grab and activate state |
| `UTactusSocketComponent` | Tag-matched slot; uses the owner's `TactusCatch` box, or a snap radius |
| `ATactusConstrainedActor` | One-axis linear or angular mechanism with detents and thresholds |
| `UTactusProcedure` | Data Asset: steps, zone rules, scoring weights |
| `UTactusStateComponent` | Item states such as Dirty and Clean, separate from identity tags |
| `ATactusProcedureRunner` | Evaluates steps against world state, records events |
| `UTactusDashboardWidget`, `ATactusDashboardActor` | World-space instruction panel |
| `UTactusSessionLibrary` | Session summary and JSON export |

## Known limitations

- Near interaction only: no ray pointer for distant objects or menus, no two-handed grab, no throwing.
- Held objects attach to the hand and can pass through walls.
- Tested as PC VR; Quest standalone builds compiled early in development but the toolkit has not been profiled there.

## About

Built by **Stephan Maready** as an independent study project at California State University, Fullerton.

## License

Released under the [MIT License](LICENSE). © 2026 Stephan Maready.
