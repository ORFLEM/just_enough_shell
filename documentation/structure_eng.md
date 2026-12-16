# *JES* Architecture and Module Structure

## Architectural principles
- **Separation of UI and logic**: Facet describes rendering and input; native C++ controllers handle module state, IPC and system integration.
- **Purpose-based modularity**: Each UI component (bar, launcher, notifications, etc.) is isolated in its own folder with minimal cross-dependencies.
- **Event-driven model (subscribe)**: Prefer long-lived subscriptions to WM and system events over repeatedly launching processes.
- **Stable shell layer**: Scripts are written in POSIX sh/bash. No dependency on fish/zsh runtime, plugins or interactive features.
- **Dynamic theme**: Spectralium extracts colors from the wallpaper and shares semantic roles across modules. External program themes use [templates and hooks](./spectralium_eng.md#templates).

## -- Project working tree and module purposes --:
```text
./
├── src/
│   ├── main.cpp, vars.*       # JES / VW
│   ├── jes-cli, jes-ipc.cpp   # CLI / IPC
│   ├── bar/, launch/          # Bar, WM, Launcher, Clipboard
│   ├── wallpaper/, shaders/   # Wallpaper picker, video, shaders
│   ├── notifications/, osd/   # Notifications and on-screen indicators
│   ├── jwindow/, power/       # Jwindow and session menu
│   ├── minimap/, btime/       # Workspace map and time widgets
│   ├── screenpicker/, lock/   # Capture selection and lock UI
│   ├── roundCorners/, utils/  # Shared UI utilities
│   ├── jes_lib/, CoreAura/    # Shared widgets, Spectralium, system notices
│   ├── scripts/               # Service and compositor scripts
│   └── helpers/native/        # Native C++ helpers
├── packaging/                # Nix-independent distro package recipes
├── documentation/            # User and developer guides
├── CMakeLists.txt            # Shared configure/build/install entry
├── flake.nix, flake.lock     # Nix
├── LICENSE
└── README.md
```

## -- Data flow and IPC --:
1. **Initialization**: `src/main.cpp` loads the configuration, constructs controllers and connects Facet layouts to native C++ components.
2. **Data collection**: Controllers read system and compositor data. Where helper processes are used, they relay text or JSON over stdout.
3. **Delivery to UI**: Native controllers update their state; the affected views are redrawn using VW.
4. **Feedback loop**: Clicks and commands such as `jes-cli toggleLauncher` reach the controllers, which dispatch the associated action.

## -- Stack and optimization --:
| Layer | Technology | Role |
|------|------------|------|
| WM | Wayland; adapters for Sway/SwayFX, DriftWM, Hyprland, Niri and ZWWM | Tiling, effects, compositor IPC |
| UI | VW (Vulkan) + Facet | Rendering, animations, input |
| Backend | C++ and helper programs | Module state and data processing |
| Shell | POSIX sh / Bash | Helper scripts and CLI |
| Theme | Spectralium | Wallpaper-derived semantic colors and external templates |
| Audio | PipeWire (native `audio listen`) + JES music service | Volume display, audio settings backend, MPRIS |

The CPU/RAM figures from the Quickshell guide are historical, not VW measurements.

## -- WM compatibility layer --:
JES runs inside an existing Wayland compositor; the profile only connects compositor-specific feeds/actions. `[settings].wm = "auto"` uses the first built-in match in colon-separated `$XDG_CURRENT_DESKTOP` (case-insensitive) or falls back to Sway. Use the exact lower-case stock name or the exact registered external key for an explicit choice; unmatched explicit names start no WM feed. `wm_type` chooses the bar presentation without changing IPC. [The WM adapter guide](./wm_eng.md) lists the stock feeds/actions, the native DriftWM subscription and the separate API v1.0.0 external registry.

## -- How to extend --:
1. **New widget**: Add a native state/controller and Facet view in a module directory and wire it into the host. For a Plugin Center tile or Jwindow tab, the runtime plug-in system does not require rebuilding JES.
2. **Theme change**: Adjust the wallpaper engine/profile; see [Spectralium](./spectralium_eng.md). Keep external program-specific formatting in templates.
3. **Adding a WM**: Implement a compositor event subscription and a profile; use the adapter guide below.
4. **Optimization**: Prefer a persistent subscription or state change over polling; redraw only when the view changes.

## -- Other --:
- The JES source code and scripts are distributed under the [BSD 3-Clause License](../LICENSE).
- Persistent output from scripts/binaries is preferred to improve performance.
- [Full Quickshell architecture reference](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/structure_eng.md): QML, `JsonListen`/`JsonPoll`, old Go backends, Matugen/base16 and old benchmarks.

## -- Plugins --:
### Installation
Put each VW plugin in its own directory under `~/.config/JES/plugins/` (or `[settings].directory`) and register it in `~/.config/JES/config.toml`:

```toml
[[plugin]]
name = "about-tile"
active = true
```

Live widgets and plug-in events do not add data collectors to JES. See [host and add-on responsibilities](plugin-api-architecture.md).

### [Detailed plugin creation guide](./plugins_eng.md)
### [WM adapter creation guide](./wm_eng.md)
