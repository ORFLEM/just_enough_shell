# Spectralium UI guidelines

Spectralium is the visual language of JES. Use it for native UI and plugins:
dense layouts, clear state, and visual continuity when wallpapers, themes
or available space change. For the palette engine rather than authoring rules,
see [Spectralium](spectralium_eng.md). [Русская версия](spectralium-guidelines-ru.md).

## 1. Group by purpose

Give related controls one surface. Add a separate tile only when it marks
an independent action, state, or group. Use tone and spacing for hierarchy
before adding borders, shadows, or extra nested cards. The bar is compact;
a popup can reveal details that do not need to be visible all the time.

| Token | Use | Default |
| --- | --- | --- |
| `margins` | Edge to child content or between nested surfaces | 3 px |
| `spacing` | Gap between siblings, such as player info and controls | 3 px |
| `wtw` | Clearance at the screen edge and between floating widgets | 6 px |
| `mainRad` | Starting radius for the outer surface | 10 px |

Use the theme values, not the defaults as literals. `depth` describes
nesting, not stacking order or color. Start a main surface at `0`, its
contained surface at `1`, and the next level at `2`. A `.2` sublevel adds
a 2 px inset by default and subtracts it from the radius; use it for an
inner overlay, not to move a whole sibling. A selected tab stays at the
same depth; only its state and palette roles change.

## 2. Round surfaces, not content

Cap a radius at half the shorter dimension. For an inset rounded mask,
subtract the inset from the effective outer radius and cap again against
the inner size. A capsule can reach, but never exceed, that half-size.
For a workspace strip, round the shared strip once; do not make every
segment a little capsule.

Keep the backgrounds of the first and last vbar blocks one `margin` from
the rail. Use concentric corners, then protect only the ink that needs
clearance. Reserve enough space for an icon, label, avatar or close button
without shifting an entire block or cutting strokes. Use a separate,
rectangular content clip for changing extents. At rest, only deliberate
ellipsis or a marquee should truncate a long label.

A full bar can shorten symmetrically at large radii to clear rounded
screen corners. This does not change the short-axis thickness or justify
another inner margin. Test at the default radius, at half the bar's
thickness, and past that point.

## 3. Use semantic color and type

| Surface or state | Fill | Foreground |
| --- | --- | --- |
| Shell, card or popup | `bg1` | `font` |
| Contained well or sidebar | `bg2` | `font` |
| Selection or keyboard focus | `selection` | `selectionInk` |
| Accent-filled control | `accent` | `fontDark` |
| Destructive or error state | `dangerBg` | `dangerText` |

`fontDark` means ink on the current accent, not black. Never hard-code
white as an intermediate hover or selection color. Check readable text
against the **composited** surface, including transparency over a busy
wallpaper. Aim for 4.5:1 for ordinary text and 3:1 for essential non-text
controls; support meaning with a label, shape or position as well as color.

Use configured typography roles (`title`, `heading`, `body`, `label`,
`caption`) before custom sizes. `body` follows `fontSize`, 17 px by default.
Reserve captions for secondary information rather than reducing the
size of an important action. Light/Dark and wallpaper changes should
change color, not move the controls. Legacy background aliases do not
provide extra distinct levels in the current renderer.

## 4. Animate a change in state, not the whole scene

- Measure current content, not the widest possible label. If content changes
  mid-transition, continue from the current frame.
- Change a selected fill and its paired ink in the same frame. Keep
  shape animation independent of that color switch.
- No idle loops in permanently visible affordances. A useful exception
  is precipitation in the visible weather popup. `animation = 0` must
  reach the same final state immediately.

## 5. Design Dycon icons at actual size

Use the [Lucide specification](https://lucide.dev/contribute/icons/specification)
as the authoring baseline: 24×24 grid; 2-unit centered stroke; round caps
and joins; at least 1 unit from stroke to canvas edge; at least 2 units of
visible separation between distinct strokes. Check visual weight next to
a plain circle and square. Prefer simple geometry and intentional joins;
document exceptions. Test silhouettes at 16, 18 and 24 px, not just enlarged.
Application artwork and avatars do not need to be redrawn as Dycon.

Keep the recognizable body still and animate only the changing parts:
volume waves rather than the speaker, hands rather than the clock face.
Match corresponding paths in a morph; for rotation, check the optical
center at mid-frames. Check reversals and low-motion mode.
See [Dycon authoring](dycon-mvp.md) and [the Facet module](dycon-api.md).

Lucide is licensed under ISC. The Feather-derived icons are under MIT.
See the [license notices](https://github.com/lucide-icons/lucide/blob/main/LICENSE).

## 6. Plugin review checklist

- [ ] The plugin fits its assigned area, stays keyboard reachable, and
  does not alter the host layout, palette, or focus outside that area.
- [ ] Focus, selected, disabled, and missing-data states are distinct.
  Missing data isn't shown as a plausible value (`0 °C`, `0%`).
- [ ] At narrow width, use the short label first and a recognizable icon
  second; do not steal space from neighbors. At wide width, avoid empty
  reserves and unbounded text.
- [ ] Inspect Dark and Light on both plain and busy wallpapers, normal
  and compact bars, high radius, `animation = 0`, and fast retargets.
- [ ] Compare real-size captures: ink is not clipped, hit targets follow
  the visible control, and contrast does not flash on intermediate frames.
