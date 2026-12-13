### CoreAura

CoreAura is part of the JES daemon. CPU load comes from changes to the aggregate Linux `/proc/stat` CPU counters; GPU load uses the highest available utilization from active DRM GPUs with `gpu_busy_percent`. On NVIDIA, one active DRM NVIDIA GPU can provide utilization through the host driver’s NVML library. If a driver does not provide utilization or the GPU is asleep, no load glyph is shown for it; utilization is not guessed. The sampler reads approximately once a second; the exit threshold is five points below the entry threshold.

Place the following in `~/.config/JES/config.toml` to change the defaults; keys are optional:

```toml
[CoreAura]
enabled = true
cpu = true
gpu = true
cpu_threshold = 85     # range 1–100%
gpu_threshold = 85     # range 1–100%
battery_health = true # sysfs health, or remaining capacity below 60% of design
full_charge = true    # green flash and persistent corner on Full
power_saver = true    # authoritative UPower power-saver profile, not a firmware hint
errors = true         # kernel/service events when systemd journal access is available
kernel_priority_max = 3 # 0–7: highest journal priority number to display
services = []         # systemd services to watch, e.g. ["pipewire", "sshd.service"]
dedup_window_sec = 30 # 0–600: suppress repeated errors within this interval
enableNotifGlif = false # opt-in: one flash for each new visible notification; suppressed by DND
red_over_25 = false   # opt-in: literal >25% red ring
plugin_file = ""      # optional absolute path or ~/path to a bounded JSON glyph feed
```

JES reads accessible kernel/service events through the systemd journal, in process, without Quickshell or a listener binary. On systems without the journal or without read access, the other glyphs still work; `jes-cli testCoreAura` previews a manually triggered error flash. It does not create an error. When supported by your compositor, fullscreen obscures the `top` layer (CPU/GPU); other system glyphs are drawn on `overlay`. No WM-specific fullscreen service is required. There is no shell command execution in the plugin feed.

Example plugin file (`top` is default; `overlay` is optional):

```json
{"glyphs":[{"zone":"top-left","length":32,"thickness":4,"color":"accent","layer":"overlay"}]}
```

Zones are the four corners and four edge centers. An optional `output` field matches the actual output name. System glyphs reserve occupied space; a plugin cannot override them. Length is capped at 96 and thickness at 12 logical pixels. Accepted color roles are `accent`, `accent2`, `font`, `base05`, `base09`, `base10`, `base12`, and `base15`.
