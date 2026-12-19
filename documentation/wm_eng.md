# WM adapter creation guide

JES is a Wayland shell, not a compositor. The compositor must already be running. JES can run without a matching bar profile; compositor-specific indicators and actions then depend on what integrations are available.

## Built-in profiles

| `[settings].wm` | Default `wm_type` | Data available from this profile | Workspace click (1–10) |
|---|---|---|---|
| `hyprland` | `workspaces` | Workspaces, active window, keyboard layout | `hyprctl dispatch workspace N` |
| `sway` | `workspaces` | Workspaces, active window, keyboard layout | `swaymsg workspace number N` |
| `niri` | `workspaces` | Workspaces, active window, keyboard layout | `niri msg action focus-workspace N` |
| `driftwm` | `coordinates` | Camera/zoom, focused window, keyboard layout, minimap windows | No numbered workspace action |
| `zwwm` | `workspaces` | Workspaces, active window, keyboard layout, camera/zoom, minimap windows | `zwwmctl dispatch tag N` |

Each built-in profile uses one event-driven [wm-connect-*.sh](../src/scripts) and the same JSON protocol as external adapters. Actions are separate argv calls to the same script. The session needs the compositor IPC and client on PATH, plus Bash and jq; Hyprland also needs Python 3. For SwayFX with compatible IPC, select sway explicitly if autodetection misses it. [Adapter template](../wm-connect-base/).

## Selecting a profile

Merge these settings into `~/.config/JES/config.toml`:

```toml
[settings]
wm = "sway"
wm_type = "auto"
```

- Default `wm = "auto"`: JES scans the colon-separated tokens in `XDG_CURRENT_DESKTOP` from left to right, matches the first built-in name case-insensitively, and otherwise selects `sway`. An empty `wm` or the old `custom` value also uses this detection; neither is an external profile selector.
- Use the exact lower-case names above for built-ins (including workspace actions), or the exact case-sensitive profile key from an external adapter. An unmatched explicit selection does not fall back to Sway; it starts no WM stream.
- `wm_type = "auto"` uses the selected profile’s default. `"workspaces"` and `"coordinates"` override the **bar display**, not the IPC feeds or actions. For instance, setting ZWWM to `coordinates` shows its already-available camera readout; it does not switch the compositor. Leave `auto` unless the profile supplies the other kind of data.

## Writing an external adapter

- The old Quickshell `CustomBar` template (four scripts and a QML bar) remains in [the archive](https://github.com/ORFLEM/just_enough_shell/tree/old-quickshell-jes/for-quickshell). On VW an adapter provides a JSON-lines stream; it does not replace the bar view.
- The author accepts PRs into core, but whoever sends the PR is responsible for maintaining an adapter not written by the JES author. An [Issue](https://github.com/ORFLEM/just_enough_shell/issues/new) or PR describing your adapter and where it is maintained is recommended. If your compositor does not fit the two profile types, describe its IPC there instead of relying on the old proposed `custom` mode.

## Registering an external adapter

External adapters use the separate `manifest.json` registry, not the Plugin Center or Jwindow manifest. The registry row and cached `manifest.json` must both declare the exact string `"api_version": "1.0.0"`. JES also requires the active registry row to request `wm_connect` and an unambiguous active `[[plugin]]` entry (looked up by UUID, then name). For a folder, leave `[settings].enableFolders` on. A valid matching external profile is chosen before the built-in profile of the same name; its stream replaces the stock feeds. If an external profile has no workspace action, it does not inherit the stock action.

This test adapter emits a fixed workspace to show that the manifest, registry and stream are connected. It deliberately does not control a compositor. Create `~/.config/JES/plugins/workspace-demo/` and save:

**`manifest.json`**

```json
{
  "api_version": "1.0.0",
  "name": "workspace-demo",
  "uuid": "d1419236-00b4-478e-a508-044ee5359d52",
  "api_request": [
    "wm_connect"
  ],
  "wm_connect": {
    "profiles": {
      "workspace-demo": "profile.json"
    }
  }
}
```

**`profile.json`**

```json
{
  "type": "workspaces",
  "stream": [
    "sh",
    "-c",
    "printf '%s\\n' '{\"active_window\":\"com.example.App\",\"keyboard_layout\":\"us\",\"workspaces\":{\"ws1\":{\"class\":\"active\",\"icon\":\"1\"}}}'; exec sleep 3600"
  ]
}
```

Set these values in `~/.config/JES/config.toml`, merging into the existing `[settings]` table:

```toml
[settings]
directory = "~/.config/JES/plugins"
wm = "workspace-demo"
wm_type = "auto"

[[plugin]]
name = "workspace-demo"
uuid = "d1419236-00b4-478e-a508-044ee5359d52"
active = true
```

Run `jes-cli pluginBuild --force` to build the adapter registry, then `jes-cli reload-daemon` to apply the selected profile. Remove the test entry or restore the previous `wm` when done. Only install adapters whose scripts you trust: the stream and optional workspace action can execute commands as your user.

## Data sent to JES
- The profile `type` is `workspaces` or `coordinates`. If `wm_type` is `auto`, the profile's type is used.
- `stream` is a nonempty array of argument strings. Write one compact JSON object per line, flush promptly, and send a fresh snapshot after relevant compositor events.
- Supported keys: `active_window` (display text), optional `active_app_id` (unmodified desktop ID or WM class, used to pick an outline icon), `keyboard_layout` (string), `workspaces` (object with `ws1`, `ws2`, …), `camera` (object with numeric or string `x`, `y`, `zoom`), and `windows` (array for the map). Workspace objects use string `icon` and `class` (`active`, `urgent`, `occupied` or `empty`).
- The `windows` array uses numeric `position: [x,y]` (window center), numeric `size: [w,h]`, a non-negative integer `id`, and optional `app_id` and `is_focused`. Compare the sample [ZWWM map feed](../src/scripts/wm-connect-zwwm.sh). A workspace class of `invisible` hides the button.
- Optionally define an `actions.change_workspace` argument array. JES substitutes `{workspace}` with the clicked workspace number. If the command begins with `./`, its executable is resolved from the adapter folder; this also applies to the stream executable. A production adapter should subscribe to the WM's real IPC, not use the fixed sample.
- Optional minimap actions: `actions.focus_window` substitutes `{window}`; `actions.move_camera` substitutes `{x}` and `{y}`. These are argv arrays like the workspace action.
