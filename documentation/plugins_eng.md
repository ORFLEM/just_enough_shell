# Plugin creation guide

## Rule No. 1
- A plugin **must always** reside in its own separate folder.

## Rule No. 2
- A plugin **must not** consume a lot of device resources. Prefer a long-lived event subscription instead of repeated subprocess launches.

## Rule No. 3
- Use descriptive filenames and document the files the user must install. Facet views are loaded by the host; create only the content for the requested slot, not a second window.

## Rule No. 4
- Keep the plugin portable: use relative paths within its folder. Runtime Facet sources are regular `.facet` files in the same folder as the manifest, not symlinks.

## Creating, building and unpacking a plugin

1. Run `jes-cli initPlugin about-tile` for a native starter, or create `~/.config/JES/plugins/about-tile/` and write the two files below.
2. Register the folder in `config.toml` as shown under “Connecting a plugin to JES”. Open the center with `jes-cli togglePlugin`.
3. Pack the tested folder with `jes-cli makePlugin about-tile`. This creates an ordinary ZIP archive named `about-tile.jes.pb` in the plugin directory, with the files at the archive root.
4. To install a trusted archive, place it in the plugin directory, run `jes-cli debuildPlugin about-tile.jes.pb`, then activate the extracted folder. If the destination already exists, the command extracts to a separate directory; review the result before replacing an installed copy.

Packing does not compile Facet. The VW runtime loads extracted folders, not the ZIP directly. Unpacking an old QML archive does not port it.

`jes-cli getPlugin [--json]` reports the separate `manifest.json` registry, such as the one made by `initPlugin`. A folder containing only `center.plugin.json` or `addon.plugin.json` is read directly by VW and does not have to appear in that list. Check its slot in the UI and the JES log.

## Visual part

Use JES's semantic roles (`bg1`, `bg2`, `font`, `accent`, etc.) rather than hard-coding Light/Dark colors. The runtime import exposes `Rectangle`, `Text`, `Button` and `Clip`. Keep stable tags for interactive widgets and use the host's width, height, padding, spacing and font inputs. See [the bar](../src/bar/bar.facet) for the UI's visual style, and [the runtime bridge](../src/jes_lib/runtime_spectralium.hpp) for callable properties.

Save this as `entry.facet` in `about-tile/`:

```facet
let [ JES.spectralium as S ] in
view Panel(width,height,pad,gap,font) {
  S.Rectangle(width: width, height: height, color: "bg2") {
    S.Button(tag: "about", label: "About System", width: width,
             height: 24, on_click: openTab("about"))
  }
}
```

## Data delivery to the UI
- Center tiles receive live values from `system.cpu`, `system.memory` and `system.uptime`; `palette` contains entries with `role`, `name`, `hex`, `column` and `row`. `copied` briefly shows a copied color.
- Runtime Facet is not a shell. There is no QML `JsonListen`, `JsonPoll`, arbitrary process launch, or raw compositor IPC in a Facet view. Use a host adapter or an explicitly authorized native add-on if you need additional capabilities.

## JES libraries and available parameters
- The host calls `view Panel(width,height,pad,gap,font)` with five numeric layout inputs (the view name itself is chosen in the manifest).
- `settings` contains only keys the manifest declares in `required_settings`. User TOML values win over the manifest’s `settings` defaults; `secret_settings` entries and secret-like names are not exposed. For dotted keys use the full key, e.g. `settings["nested.display"]`. Prefer non-sensitive strings, numbers, booleans and short arrays in this interface.
- Plugin Center's `openTab()` and `copyColor()` require `jwindow.open` and `clipboard.palette` respectively, and act only during a click. `openTab("about")`, `openTab("lock")` and `openTab("addon:about-tile")` are examples (the last needs a matching Jwindow add-on). `copyColor("accent")` copies a current palette role, not arbitrary text. These helpers are specific to Center tiles.

## Plugin registration and tile manifest

> **Plugin API v1.0.0 is completely incompatible with all prior plugin API versions.** Port the manifest and reimplement the QML view in Facet; changing the version or repacking the archive does not make an old plugin work.

Save this real **`center.plugin.json`** alongside `entry.facet`:

```json
{
  "api_version": "1.0.0",
  "api": 1,
  "name": "about-tile",
  "enabled": true,
  "permissions": [
    "jwindow.open"
  ],
  "tiles": [
    {
      "id": "about",
      "title": "About System",
      "source": "entry.facet",
      "view": "Panel",
      "colSpan": 1,
      "rowSpan": 1
    }
  ]
}
```

`api_version` is the JES plugin API version string; integer `api` is the native manifest's schema marker. Declare both in new manifests. `enabled` is a boolean, `permissions` is an array of strings and `tiles` is an array of objects. Name and/or UUID identify the plugin (the folder name is the fallback). The plugin still needs user activation:

```toml
[[plugin]]
name = "about-tile"
active = true
```

Put this block in `~/.config/JES/config.toml` (see `[settings].directory` for a custom root; `enableFolders = false` disables folder add-ons). Keep names/UUIDs unambiguous. Remove the entry or set `active = false` to revoke access. Opening Plugin Center rechecks its files; a malformed edit can retain the last valid view. `jes-cli reload-daemon` re-reads configuration if you need a clean restart.

## Connecting a plugin to JES
Use **`addon.plugin.json`** for launcher and other add-on slots, not the Center manifest. Keep any combination of the `launcher`, `osd` and `jwindow` sections in that one file. This complete example includes all three; it needs the `jwindow.facet` below to show the tab.

```json
{
  "api_version": "1.0.0",
  "api": 1,
  "name": "about-tile",
  "enabled": true,
  "launcher": {
    "title": "JES",
    "placeholder": "Search GitHub…",
    "icon": "★",
    "search_url": "https://github.com/search?q={query}",
    "rows": [
      {
        "label": "JES on GitHub",
        "url": "https://github.com/ORFLEM/just_enough_shell"
      }
    ]
  },
  "osd": {
    "feeds": [
      {
        "id": "demo",
        "type": "text",
        "interval_seconds": 5,
        "samples": [
          {
            "text": "JES add-on active"
          }
        ]
      }
    ]
  },
  "jwindow": {
    "title": "Hello",
    "source": "jwindow.facet",
    "view": "Panel"
  }
}
```

Launcher `rows` have `label` and `url`; `icon` is an optional glyph. `search_url` accepts one `{query}` outside the host name (JES percent-encodes the query). URLs must be HTTPS and open only on a user action. This runtime slot is not the former `exec` / `$id` command interface.

## Connecting to the JES plugin center
The grid is **3 columns × 7 rows**. Each tile has a unique string `id`, a `title`, a relative `source` filename and the Facet `view` name. `colSpan` / `rowSpan` are integers within grid bounds, and optional integer `order` sorts tiles. Tile drawing and input are clipped to their slot; a tile cannot configure the host surface.

## Connecting to JES OSD
The `osd.feeds` example above is a declarative fixture, not a process-driven feed. In TOML, opt in by setting `osd = true` in the same `[[plugin]]` block. An `id` is unique within the add-on; `type` is `text` or `percent`. A `text` sample uses `text`, a `percent` sample uses `value` (integer 0–100) and `sign`. `interval_seconds` is an integer from 2 to 300. No `command` field is run.

## Connecting to JES Jwindow
Save this as `jwindow.facet` next to `addon.plugin.json`:

```facet
let [ JES.spectralium as S ] in
view Panel(width,height,pad,gap,font) {
  S.Rectangle(width: width, height: height, color: "bg2") {
    S.Text(text: "Hello from Facet", size: font, color: "font")
  }
}
```

For a compiled Jwindow extension the manifest instead declares `jwindow.native_library` and `jwindow.tabs` (each with `id`, `title`, optional `width`/`height`; optional `jwindow.group` groups the tabs). The user must explicitly set `native = "about-tile/module.so"` to match the actual directory and library name. This is native code in the JES process: install only trusted modules and build against the same JES and VW revision. The ABI is defined in [native_addon.hpp](../src/jes_lib/native_addon.hpp) and is separate from plugin API v1.0.0.

## Connecting other WMs to JES
Use a [WM adapter profile](./wm_eng.md): it is the separate `wm_connect` manifest/registry route, not a custom Facet bar replacement.

## Extending the JES API
Use the explicit runtime slots and actions above or add an integration to JES through a contribution; there is no general Facet `api_extending`/QML cache API. To port, retain portable assets, rewrite the view and map actions to the supported slots; consult the [full Quickshell guide](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/plugins_eng.md) for what the old plugin did.
