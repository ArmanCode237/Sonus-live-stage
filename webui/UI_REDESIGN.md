# Sonus Live Stage — Studio UI redesign

Base: webui(2).rar, frontend package 30.0.0. No C++ backend is included in this update.

## Installation
The delivery ZIP contains `webui/` (source) and `ui/app/` (compiled assets). Back up those two directories in your current complete Live Stage project, then replace them with the corresponding directories in the ZIP. Keep your backend, presets, programs, mappings and user data unchanged. Do not merge the compiled asset directory with stale bundles. Restart the host. For a native production build, run `npm ci`, `npm run typecheck`, `npm test` and `npm run build` inside webui on your development machine. The Vite build writes to ../ui/app.

## Changes
- SYNTH now uses a full-size contextual canvas for eight workspaces: OSC/MIX (including DX7 and MT-32), filters/envelopes, LFO, matrix, expression, voice, sequencer, and inserts/EQ. No small lower editor or permanent wide global rail. Global output and macros are accessible from GLOBAL; the modulation source bar remains available above the canvas. The four layer selectors are prominent and the patch header separates preset tools from output controls.
- The new layout uses a single internal scroll area for dense editors; no intent to hide advanced parameters to eliminate scroll. Oscillators and filters are now on separate workspaces.
- New visual stylesheet studio-redesign.css refines the shared buttons, knobs, faders, LCD, header, module navigation and surfaces across the app, with more extensive synth-specific typography, graphs, sliders, modulation colors, selectors, and responsive geometry. Existing styles are retained as a base for legacy components. Other modules retain their functional layout and existing volume display.
- Existing DX7/MT-32 browsers and D-50 library are retained; instructional copy follows the new workspace names. The existing API, stores, parameter specifications, controls' event logic and dependencies were not edited. Static comparison confirms all previously present dynamic parameter-ID expressions and API references remain in SynthView and ModPanel; this is not a runtime guarantee.
- The existing offline builder was updated to bundle styles in import order and resolve local asset URLs, with hashed bundle names. Vite config is unchanged. Layout and selected smoke test selectors were adapted to the new workspaces.

## Validation
- TypeScript 5.6.3: `tsc -b --pretty false` passed using matching dependencies recovered from the previous complete project.
- Offline bundle: generated successfully, 106 modules, approximately 2.28 MiB JS, 270 KiB CSS, 12 local assets. `node --check` passed for the JS bundle and modified smoke/layout scripts.
- Vite build and Vitest: attempted, both blocked by missing native Linux Rollup package (`@rollup/rollup-linux-x64-gnu`); the available dependencies were Windows builds and fresh installation was unavailable. Standard Vite build and unit tests therefore remain pending.
- Browser validation: Chromium navigation blocked by environment administrator policy (`ERR_BLOCKED_BY_ADMINISTRATOR`). No real screenshots or visual execution results are claimed.
- No current C++ engine was supplied with webui(2).rar; real audio, MIDI/OSC, DSP, plugin host and backend integration tests are pending. Some existing smoke scripts target older engine features; verify their expectations against the current engine.
- Recommended next step: after installation, run `npm run audit:layout -- http://localhost:8080 --shots shots --routes /synth --sizes 960x600,1366x768,1440x900,1920x1080` with the actual host running. Test both themes, all four layers and engine types, drag-and-drop modulation, mapping, preset save/load and master/module volumes. The new layout audit iterates the eight synth tabs, checks their canvas and opens GLOBAL.
