# JES.dycon for Facet plugins

## Shell configuration

```toml
[dycon]
monocolor-icons = ""
animated = true
transitions = true
```

`monocolor-icons` optionally points to a directory of monochrome SVGs. Paths
can be absolute, relative to `config.toml`, or start with `~/`. For Launcher,
the active-window module in any bar, and the minimap, JES tries a desktop
ID such as `org.mozilla.firefox.svg` and falls back to the built-in category
outline (e.g. `globe.svg`) if that application has no custom SVG. JES tints the SVG in the
current accent (or selection ink where the Launcher needs contrast).
An empty directory setting leaves the built-in icon pack in place.

`animated` controls effects such as rain, snow, and the settings gear spin.
`transitions` independently controls interpolation between icon states, such
as volume levels and play/pause. Neither setting changes the popup or bar
layout animations; `[spectralium].animation = 0` still disables both.


`JES.dycon` is a rendering module for **Plugin Center tiles** and **Facet
Jwindow tabs**. Import it alongside `JES.spectralium`. No permission,
separate executable, Nerd Font or Workbench is needed for these icons.
It does not expose host volume, player, weather, system time or commands.
Pass your own state into the component. JSON-only launcher and OSD slots
do not run Facet and cannot import this module.

A JES build with the module is required; older builds may accept the
same manifest version but do not know this import. This is additive:
keep `api: 1` and `api_version: "1.0.0"`. Existing plugins need no change.

## Quick start

```facet
let [ JES.spectralium as S, JES.dycon as D ] in

view Panel(width, height, pad, gap, font) {
  S.Rectangle(width: width, height: height, color: "bg2") {
    D.Icon(name: "clock", time: "09:40", size: 18, place: { x: pad, y: pad })
    D.Volume(tag: "level", level: settings["preview_volume"], size: 18,
             place: { x: pad + 18 + gap, y: pad })
  }
}
```

The [complete example](../examples/dycon-preview) includes the manifest.
Copy that folder as `dycon-preview` into your JES plugin folder and add:

```toml
[plugin."dycon-preview"]
active = true
preview_volume = 62
```

Open it with `jes-cli togglePlugin`. Change `preview_volume` to try
another pose. This example only draws an icon; it never changes actual
system volume. See [the plugin guide](plugins_eng.md) for installing,
registering and packaging a folder.

## Components

| Component | Input |
| --- | --- |
| `D.Icon` | `name` (defaults to `"app"`); optional `previous` and `progress` (0–1, defaults to 1); optional `time` for a clock endpoint, e.g. `"09:40"`. |
| `D.Volume` | `level` (0–150, defaults to 0); `muted` (boolean, defaults to false); optional stable `tag` to animate changes in a mounted view. Unset the tag for a static pose. |

Both take `size` (logical px, defaults to 18, clamped to 8–96),
`color` (a [Spectralium role](spectralium-guidelines.md#3-use-semantic-color-and-type),
defaults to `"accent"`) and `place: { x: …, y: … }`. They do not consume
clicks. Wrap the icon in a labeled control if it performs an action.

For an authored morph set, for example,
`D.Icon(name: "pause", previous: "play", progress: 0.5)`.
The view supplies the progress. Use related endpoints such as play/pause,
clock/calendar, or map-expand/map-shrink. An arbitrary pair is not a
guarantee of a continuous morph. A clock shows the time passed in, not a
new timer; updating the string does not start a hand tween. Weather names
are static icons here; the shell's animated precipitation remains in its
weather popup. Both components respect `animation = 0` and show the final
state immediately in that mode.

Mute is separate from zero. The volume pose is speaker only at 0–25,
one wave at 26–50, two at 51–75, and all three from 76 up. With a
nonempty tag (at most 80 characters), animated volume belongs to that
plugin view and output. Keep that tag stable and unique within the view.
An unknown glyph name falls back to `app`. Internal numeric IDs and
custom SVG/path ingestion are not part of this API.

## Show Dycon Icons

The opt-in [Show Dycon Icons plugin](../examples/show-dycon-icons) lists
the runtime catalog by category. Hover a tile marked with a transition
to see its intermediate shape; click to select the other endpoint.
Reduced motion skips the preview tween and keeps click-to-switch.
The installed package includes `share/my-widget/examples/show-dycon-icons.jes.pb`;
install it like a regular plugin bundle and activate it in `plugins.toml`.

For Facet previews, `D.Preview` takes `name`, `size`, `color`, `place`,
`width`, `height`, an optional `icon_y`, and an optional stable `tag`.
Only icons with a catalog partner or a local hover effect accept input. Preview state is local to
the mounted view and does not change devices or plugin settings.

## Public icon names

The [runtime catalog](../src/dycon/catalog.hpp) is the authoritative list of
public names, categories and authored pairs. Show Dycon Icons reads that
same list. It covers Navigation, Actions, Files, Status, Chat, Media, Session
and Weather. All icons draw only; even icons like `power` and `send` do not
perform the associated action.

Examples of authored pairs include `microphone`/ `microphone-muted`,
`send`/ `stop`, `chevron-up`/ `chevron-down`, play/pause, volume levels
and weather pairs sharing the same cloud. `D.Preview(partner: "...")` can
select a specific authored pair instead of the icon's default. All direction
changes within the arrow family and within the chevron family have authored
short rotations; the two families do not morph into each other.

`external-link` is an effect, not a second icon state: the arrow moves up and
right while the box stays fixed. In Show Dycon Icons, hover to extend the arrow
and click to replay the nudge. A Facet view can set `D.Icon(name: "external-link",
motion: …)` with a value between 0 and 1; disabled icon effects or reduced
motion draw the resting pose.

For the visual rules see [Spectralium guidelines](spectralium-guidelines.md)
and [Dycon authoring](dycon-mvp.md).
