# Wallpaper configuration v2

Wallpaper options now live in `config.toml`. Preview, wallpaper selection and
picker controls are enabled together.

```toml
[wallpaper-engine]
enabled = true
static-dirs = ["wallpapers/static"]
video-dirs = ["wallpapers/video"]
shader-dirs = ["wallpapers/shaders"]
catalog-file = ""
catalog-root = "" # Empty uses the first static directory.
catalog-public-file = ""
catalog-video-file = ""
video-fps = 0     # 0 preserves the source rate; 1–60 requests a limit.
video-vaapi = true
```

Relative paths are relative to the main configuration directory; `~/` and
absolute paths are also accepted. `jes-cli editConf wallpaper` opens the main
configuration on v2. Absent keys can read the corresponding legacy options
from `wallpaper.toml` during migration. Map old `[dirs]` keys as follows:

- `image_dirs`, `video_dirs`, `shader_dir` → `static-dirs`, `video-dirs`,
  `shader-dirs` (put the old single shader directory in an array)
- `catalog_file`, `catalog_root`, `catalog_public_file`, `video_catalog_file`
  → `catalog-file`, `catalog-root`, `catalog-public-file`, `catalog-video-file`
- Old `[settings]` keys `video_fps`, `video_vaapi` → `video-fps`, `video-vaapi`.
- Old Go-only `static_type` is not used.

Legacy wallpaper state is imported from `[state]` into the private file
`~/.cache/JES/wallpaper-engine.json` on first load, if there is valid legacy
state. It is not rewritten into the old TOML file. Once options and state
are migrated, the old wallpaper file can be archived; no automatic deletion
or rewriting occurs. Global theme style and mode continue to live in
`[tengine]` when explicitly configured.
