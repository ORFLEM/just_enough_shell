# Dycon

Dycon is the vector icon system used by JES. It draws shell-owned icons in
the bar and panels. Application icons, media artwork, user avatars and
plugin-provided artwork are not replaced. The separate web workbench is
for authoring and is not required by the shell. Native Facet plugins can reuse the
runtime icons through [JES.dycon](dycon-api.md).

## Icon behavior

| Component | Behavior |
| --- | --- |
| Clock / calendar | The short hand follows the hour; the long hand advances every five minutes. Each has 12 anchor positions. The hands approach their next position along the shortest arc, including across 12. The clock frame morphs into the calendar when toggled. |
| Play / pause | The triangle and pause bars share two matched paths. The bar and player popup use one recipe. |
| Volume | Mute shows a cross. 0–25% shows the speaker alone; 26–50%, 51–75%, and above 75% show one, two, and three waves. Numeric 0% is not mute. The speaker body stays fixed within the icon while its wave layers animate independently. |
| Power | The bar sign morphs to the conventional power symbol on hover. The power menu has its own action icons. Device percentages and actions are unchanged. |
| Weather | Missing temperature hides the bar tile; a valid 0 °C is shown. Current-condition changes can transition. Continuous precipitation is limited to the visible weather popup. No additional weather service is introduced. |

JES uses the normal animation setting. In `config.toml`, set
`[settings].animation = 0` to skip transitions. Resizing uses the same
setting: horizontal blocks resize by width and vertical blocks by height.
The bar does not keep a date-sized empty slot beside the time. On a live config reload,
`spacing`, `margins`, `wtw` and `barHeight` transition together.

## Authoring

- Start on a 24×24 grid. Use a 2-unit centered stroke and round caps, as in
  the [Lucide icon specification](https://lucide.dev/contribute/icons/specification).
- Keep meaningful common parts in place. For a morph, match paths with an
  explicit point order. For appearance/disappearance, animate the affected
  part rather than fading or offsetting the whole icon.
- Check empty space and the silhouette at 16, 18 and 24 px, in both themes.
  Inspect endpoints and midpoints. A mathematically centered rotation can
  still look wrong for an asymmetric shape.
- Use finite motion for state changes and hover. Make sure a rapid
  reversal does not jump to a different outline or leave a loop running.
- The [shared recipes](../src/dycon/recipes/) describe play/pause,
  clock/calendar and volume. When an artwork recipe changes, regenerate its
  C++ table with the corresponding `generate_*.cmake` script. CMake
  rejects a stale generated table. Native C++ paints the vector paths to
  antialiased bitmaps and caches them for VW; there is no separate runtime
  renderer to install.

The [reference directory](../src/dycon/reference/) records the upstream
Lucide `rotate-cw` drawing and attribution. Using Lucide conventions
does not imply that every custom JES icon meets every upstream rule.

## Verify

```sh
nix build --no-link 'path:.#jes-shell'
c++ -std=c++23 -O2 -Isrc src/dycon/dycon_test.cpp -o /tmp/jes-dycon-test
/tmp/jes-dycon-test
```

With a configured CMake build, `cmake --build build --target check-dycon`
runs the same geometry checks. For a live test, use an isolated Wayland
session with its own HOME and XDG runtime. Do not start a second
experimental JES in the running desktop session.
