<div align="center">
  <h1>&gt; Spectralium _</h1>
  <p>Design and wallpaper-driven color</p>
</div>

[JES](eng.md) · [Templates](#templates)

***

Spectralium is the desktop design system used by JES and the name of its native color engine. The system defines how to compose and read a dense interface; the engine supplies the palette. The workspace can become warmer, cooler or nearly monochrome while controls and nesting stay familiar.

**Building UI?** See the [Spectralium guidelines](spectralium-guidelines.md) for concrete rules and review checks.

***

## -- Concept: a desktop made of blocks --:

The **functional block** is the basic unit of *Spectralium*. A group has its own area and may contain buttons, rows, tabs or previews. Rows and columns align so you read the group first, then the control.

**In *JES*:**
- **Bar**: desktop context, time and weather, and system status have separate groups. The media controls have their own block.
- **Jwindow**: navigation sits apart from the content, with tabs inside the sidebar.
- **Wallpaper picker**: settings on the left, wide search and result grid on the right.

> A separate panel earns its place when it shows a functional boundary or a state. Related items often need only a shared surface, alignment, or a small gap.

***

## -- Philosophy: density without visual noise --:

**Soft color, strict shapes, high density.** Space in an always-visible panel should convey a state, make a group easier to read or offer a control.

- **Density**: a repeatable rhythm instead of extra borders, shadows and layers. Clocks, tabs and rows do different jobs but use the same set of parts. Density does not require smaller text or targets.
- **Wallpaper**: changes the mood without changing the controls. Fog leaves a faint warm or cool tint. A small colored feature can stay an accent.
- **States**: outline icons pick up the hue without filling the whole row. Hover and a committed selection should be distinguishable at a glance.

***

## -- Three independent layers --:

| Layer | Responsibility | What it does not do |
| --- | --- | --- |
| Geometry | `depth`, shared radii, insets and typography express logical nesting. | It does not choose surface colors or draw order. |
| Composition | The Facet tree groups, places and stacks blocks. | It does not derive colors from a wallpaper. |
| Color | Roles for surfaces, text, accents and selection; appearance and states. | It does not rearrange blocks when the palette changes. |

> **Example:** In Jwindow the frame uses `bg1`, the sidebar uses `bg2`, and ordinary tabs use `bg1` again. The active tab may use `selection` and `selectionInk` at the same depth as its siblings. Nesting level and selection state are independent. Tone, translucency or a gradient can separate surfaces where useful, but color is not a fixed sequence attached to depth.

```text
Jwindow (0, bg1)
└── Sidebar (1, bg2)
    ├── Regular tab (2, bg1)
    └── Active tab (2, selection + selectionInk)
```

### -- Rhythm, radii and long text --:

- `spacing` sets the rhythm between sibling blocks; `margins` measures nesting; `wtw` is used for edge and widget separation. Defaults are 3, 3 and 6 px, respectively; the base radius `mainRad` is 10 px. These are shared settings, not numbers to repeat in every module.
- The bar and Jwindow use a level-`0` frame and nested levels `1` and `2`. With defaults, `S.mar(2.0)` gives a 6 px inset and `S.rad(2.0)` a 4 px radius. `2.2` adds a 2 px sub-inset and subtracts it from the radius. The suffix marks a sub-level, for an inner fill for example; it is not a continuous scale or a license to reshape a rectangle into a pill.
- The media title can marquee within a fixed slot rather than shove nearby controls aside. The picker solves a related problem by putting parameters in a sidebar, giving search more width and keeping the gaps between repeated cards consistent.

### -- Relationship to Material 3 --:

> **Note:** Dynamic roles and soft tonal separation can resemble Material 3, and the token values can bring the appearance closer. Spectralium keeps its own desktop layout, density, nested shape rules and text overflow behavior. This is visual compatibility, not a component port or a claim of MD3 conformance.

***

## -- Origins --:

JES geometry grew out of Waybar and tiling, starting with the idea of logical depth rather than with Material 3. Early JES used Wallust for the accent alone. Matugen then introduced soft dynamic color roles at a similar visual brightness. The current native engine keeps the JES role vocabulary and makes its own decisions about when to stay neutral, retain a small accent, or use two hues.

***

## -- From wallpaper to palette --:

1. **Sample.** FFmpeg decodes a still or the first frame of the selected video. The engine analyzes a 96 × 96 RGB24 sample and, when needed, examines 384 × 384 to retain tiny colored features. For both still and video wallpapers, JES also analyzes the visible center-cover crop using the active output's aspect ratio. Auto picks Light at a sample brightness of 58% or above; shader/missing samples use Dark in Auto. The video palette is not recomputed on every frame.
2. **Find color families.** Convert sRGB to linear RGB and then to OKLab. In OKLCH, lightness, chroma and hue can vary independently. The base path groups eligible colors with a circular 72-bin hue histogram and weighs adjacent hue ranges. Additional checks use color coverage and coherence across the image, so a coherent muted field can win over a small, strongly saturated distraction.
3. **Choose the theme type.** The classifier uses color and spatial structure; it does not identify objects or describe pictures.
   - **Mono**: neutral palette.
   - **Mono +**: neutral surfaces with a small, coherent color accent.
   - **Foggy Mono**: a restrained surface tint. Lighter parts of the fog can supply a clearer, separate accent.
   - **Color**: one dominant hue family.
   - **Duo**: two substantial color regions receive different roles. Muted Duo has a separate check and is also listed as Duo.
4. **Assign the roles.** On qualifying Duo wallpapers in Auto accent mode, the bar footprint can help decide the surface family. A stable About System/Jwindow reference area is a fallback when the bar evidence is weak; popups do not vote dynamically. If neither zone is decisive, JES falls back to the image analysis. The manual Accent choice is separate. Balanced cases can blend toward Duo in OKLab instead of switching every role at once.
5. **Map and check.** When a role is outside the sRGB gamut, reduce chroma while keeping the requested lightness and hue, then quantize to 8-bit RGB. Palette construction checks relevant text and accent pairings at about 4.5:1 using sRGB relative luminance. Some paths also test representative translucent surfaces. These are checks on generated color pairs, not a guarantee for every rendered widget, wallpaper underlay, or external app.

**Classic / Vibrant** choose the palette’s intensity and treatment of selection. Dark Classic also reduces surface chroma in applicable paths. **Light / Dark / Auto** are chosen independently.

***

## -- Roles and export --:

| Roles | Purpose |
| --- | --- |
| `background1`, `backgroundAlt1` | Main and alternate surfaces (`bg1`, `bg2`). |
| `font`, `fontDark` | Ordinary foreground; the latter is ink on `accent`, not necessarily a dark color. |
| `accent`, `accent2` | Primary and secondary accent. |
| `selection`, `selectionInk` | Active/selected fill and the corresponding text color. |

JES writes the two completed `light` and `dark` palettes to `~/.local/state/JES_palettes.json` as `#rrggbb`, rather than exporting intermediate transition frames. External plugins or standalone tools may read this state. JES does not process application templates or run app-specific theming hooks.

***

## -- Scope and dependencies --:

The palette math and classifiers are C++. FFmpeg provides decoding and samples; nlohmann/json serializes palette and catalog data. No Matugen, ML model, Python runtime, or network service is needed to compute native colors. VW/Facet/Vulkan draw the shell, not the palette. See [JES build dependencies](eng.md#build-dependencies).

***

## -- Wallpapers and video --:

> **Note:** The picker uses the same catalog file for static rows and a separate `video_rows` array. The video palette and index share the first-frame classifier: Duo, Foggy Mono, Mono, Mono + and Color. The palette stays fixed during playback. After an upgrade or an aspect-ratio change, run **Test themes** in the Video tab to refresh the labels. Semantic tags and descriptions, including multi-scene review, are separate fields and are not generated by the palette engine.

Source: [wallpaper analysis](../src/wallpaper/wallpaper.cpp), [Spectralium tengine](../src/jes_lib/spectralium_tengine.cpp), [shared video frame classifier](../src/wallpaper/video_theme.hpp).
