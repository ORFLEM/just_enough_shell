<div align="center">
	<img src="https://img.shields.io/github/last-commit/ORFLEM/just_enough_shell?&style=for-the-badge&color=bbbbbb&label=Last%20commit&logo=git&logoColor=D9E0EE&labelColor=1E202B" alt="GitHub last commit">
  <img src="https://img.shields.io/github/repo-size/ORFLEM/just_enough_shell?color=bbbbbb&label=Project%20size&logo=protondrive&style=for-the-badge&logoColor=D9E0EE&labelColor=1E202B" alt="Repository size">
  <img src="https://img.shields.io/github/stars/ORFLEM/just_enough_shell?color=bbbbbb&label=Project%20stars&logo=andela&style=for-the-badge&logoColor=D9E0EE&labelColor=1E202B" alt="Repository size">
	<h1>&gt; Just Enough Shell _</h1>
	<p>Built for daily use, not for screenshots.</p>
    <a href="./rus.md">rus</a> &nbsp;|&nbsp; <a href="./eng.md">eng</a> &nbsp;|&nbsp; <a href="./deu.md">deu</a>
</div>

***

<div align="left">
	<h3>-- About -- :</h3>
	<p>
	<i>JES</i> is a rolling-release desktop shell for Wayland. The current shell uses <a href="https://github.com/binarylinuxx/vw">VW</a> (C++/Vulkan) and Facet. DriftWM is the development environment; compositor integrations depend on protocols and adapters.<br>
	JES is rolling release. <b>v1.0</b> names the Spectralium engine, not the shell. The VW main process does not use Quickshell. The previous shell is preserved on <a href="https://github.com/ORFLEM/just_enough_shell/tree/old-quickshell-jes">old-quickshell-jes</a>.<br>
	<b>JES on VW performance.</b> In a regular DriftWM session with a static wallpaper at 3440×1440: roughly 1–2.5% of total CPU capacity and about 170 MB of RAM (JES process PSS). Measured only on an AMD Ryzen 7 5700X; other setups may differ.<br>
	</p>
	<b>JES modules:</b>
	<ul>
	<li>Control panel (bar) with a component-based widget system</li>
	<li>Application launcher</li>
	<li>Wallpaper picker and built-in wallpaper engine with shaders</li>
	<li>Media player with cava equalizer</li>
	<li>Calendar</li>
	<li>Power menu</li>
	<li>Mini-map</li>
	<li>Jwindow — content-adaptive window</li>
	<li>Lockscreen preview and editor (does not lock)</li>
	<li>Volume and brightness popup</li>
	<li>Screen picker — screenshot utility</li>
	<li>Weather widget</li>
	<li>VW/Facet plugins and Plugin Center; old QML plugins do not run</li>
	<li>jes-cli — shell management from the terminal</li>
	<li>CoreAura overlay with optional systemd journal events</li>
	</ul>
	<p>
	The interface was designed primarily for desktop displays. FHD and above were the original reference; VW behavior on smaller screens, laptops and multi-output setups depends on the environment and has not been verified across all configurations.<br>
	The project moved from Eww to Quickshell and now to VW. It stays tied to the author’s daily desktop and continues to evolve with community feedback.<br>
  <i>JES is oriented not toward trends, but toward practicality in everyday use and convenience.</i><br>
	</p>
	<h3>-- Support the project -- :</h3>
	The main support is motivational support for the author — mentioning the project in the README of your projects (for example, in a community block in your WM) or feedback about the project, such as a plugin or a piece of advice, even a simple issue makes the author's day.<br>
	There is no secondary support, because the author sees no point in monetary support for now; it will appear only if there are requests for it, and not just a couple.
	<h3>-- Thanks -- :</h3>
	<p>
	Thanks to <b><a href="https://github.com/binarylinuxx/dots">Blxshell</a> and its author</b> for creating the <b><a href="https://github.com/binarylinuxx/vw">VW</a></b> engine and helping me learn to use it.<br>
	Thanks to <b><a href="https://github.com/f026/">f026</a></b> for the <a href="https://github.com/f026/activate-linux-plugin">first plugin</a> for JES.<br>
	Thanks to <b><a href="https://github.com/malbiruk/driftwm">DriftWM author (malbiruk)</a></b> for help with DriftWM IPC, adding new features to the WM for JES, and in general loyalty to the project.<br>
  Thanks to <b><a href="https://github.com/frosti-4">frosti-4</a></b> for the Arch Linux script.<br>
  Thanks to <b><a href="https://github.com/Gegs8">Gegs8</a></b> for finding installer bugs.<br>
	</p>
	<h3>-- Future direction -- :</h3>
	<p>
	<b>[i]</b> Community and infrastructure development<br>
	c = completed; n = not completed; i = in progress; p = planned.<br>
	</p>
</div>

View past completed tasks — [completed.md (eng only)](./completed.md)


> **Who is *JES* for?**
> - Desktop PCs with FHD+ resolution (the author uses UWQHD - 3440x1440 and considers it the project benchmark)
> - Users of DriftWM or another Wayland compositor willing to check the required protocols and configure the appropriate adapter for tiling, workspaces and keyboard layout.
> - A WM developer who needs a basic environment for their WM without months of work with waybar, rofi and other programs
> - Those who value performance and architecture above trends
> - Anyone needing a pleasant and lightweight CPU/RAM interface
>
> If you fit this audience — welcome.
> If not — the project may not be for you, and that's okay.

## -- IMPORTANT -- :
- VW needs a Wayland compositor and working Vulkan. Do not infer NVIDIA or other driver compatibility from old Quickshell tests.
- Do not carry over QML plugins, the lock shortcut or autostart without testing. The preview does not lock the session.
- Report issues and suggestions in [Issues](https://github.com/ORFLEM/just_enough_shell/issues/new). Help with adapters and distro packaging is welcome. Installation is below.

## [JES structure](./structure_eng.md)

## -- What changes in *JES* --:

File: `~/.config/JES/config.toml`.

- `wm / wm_type` — `auto / auto`: WM adapter; type auto, workspaces or coordinates.
- `mainRad / barHeight / barOnTop` — `10 / 30 / true`: radius, panel height and position.
- `minibar / minibar-size` — `false / 1920`: centered compact bar and its width in logical pixels (limited by the screen and its margins).
- `bar-position`: screen edge (`top`, `bottom`, `left`, `right`). If unset, falls back to `barOnTop`. For a vertical bar, `barHeight` sets thickness and `minibar-size` the vertical length.
- `jwindow_button = true` adds a button next to the wallpaper picker. It toggles the same Jwindow as the keyboard shortcut without moving it. Off by default.
- `autoWS / showWS / maxWS` — `false / 5 / 10`: manually show `showWS` slots (1 to `maxWS`), or show occupied workspaces, the active one and one empty slot if there is room. More slide out on hover. `maxWS` (1–15) limits slots, but the active workspace stays visible beyond it. Nonexistent Niri slots and ZWWM tags above 9 are hidden. If space runs out, the expanded strip overlays its neighbors without moving them. In a tight bar the clock drops seconds.
- `fontSize / fontFamily / iconFamily` — `17 / Mononoki Nerd Font Propo / fontFamily`: text and icons.
- `wtw / spacing / margins` — `6 / 3 / 3`: widget separation, block gaps and nested insets.
- `animation / disableCorners / doNotDisturb` — `1.0 / false / false`: animation speed, screen corners and quiet mode.
- `custom_wallpaper_engine / enable_base16` — `false / false`: turn off built-in wallpapers; give the manual Base16 palette priority.
- `enableScreenshotNotif` (default: `true`): show a notification when Screenpicker saves a file, even in JES Do Not Disturb.
- `theme_mode / remember_ui` — `dark / true`: light, dark or auto; remember UI state.
- `nanoPlayer / nanoPlrSize` — `false / 200`: compact player and its size.
- `disableCava / cava_type` — `false / stereospec`: equalizer; widespect is the alternative.


In a new `config.toml`, set wallpaper roots with `[wallpaper-engine].static-dirs` and `video-dirs`. First launch and `jes-cli initConf` create Config v2 and a separate `plugins.toml`, without overwriting existing profiles. Use `jes-cli configRef` and `jes-cli configRef plugins` to locate the installed references. `jes-cli editConf wallpaper` still opens `wallpaper.toml` for legacy profiles.

To set the timezone for JES, add `timezone = "Asia/Tomsk"` to the existing `[other]` table and run `jes-cli reload-daemon`. An empty string keeps the session timezone. To set only the weather city, set `JES_WEATHER_CITY` in the JES startup environment.

## CoreAura

CoreAura draws mouse-transparent indicators along each screen's edges. System indicators adapt to the wallpaper edges when palette data is available.

- **Power:** a flash and corner mark on full charge, side marks for poor battery health or capacity below 60% of design, and a bottom stripe only when power-profiles-daemon reports the active `power-saver` profile, not `balanced` or a firmware hint. The optional outline appears **above** 25% while the battery is not full.
- **Notifications:** a brief mark on the right, aligned with the notification card. Off by default; Do Not Disturb suppresses it.
- **Load and errors:** JES samples CPU load and supported GPU counters itself. Three flashes indicate a kernel error; two indicate a watched service failure. These use the systemd journal when readable.
- **Custom marks:** a JSON file can place marks on edges and corners. Built-in effects take priority.

In `~/.config/JES/config.toml`:

```toml
[CoreAura]
enabled = true
cpu = true
gpu = true
cpu_threshold = 85
gpu_threshold = 85
battery_health = true
full_charge = true
power_saver = true
errors = true         # kernel/service events when systemd journal access is available
kernel_priority_max = 3 # 0–7: highest journal priority number to display
services = []         # systemd services to watch, e.g. ["pipewire", "sshd.service"]
dedup_window_sec = 30 # 0–600: suppress repeated errors within this interval
enableNotifGlif = false
red_over_25 = false
plugin_file = ""  # absolute path or ~/…; empty disables custom marks
```

Example `plugin_file`: `{"glyphs":[{"zone":"top-left","length":44,"thickness":4,"color":"accent","layer":"overlay"}]}`. Zones: `top-left`, `top`, `top-right`, `right`, `bottom-right`, `bottom`, `bottom-left`, `left`. Set `output` to a monitor name for the whole file or an individual mark. Length is 8–96 and thickness 2–12 logical pixels. Layers: `top` and `overlay`. Colors: `accent`, `accent2`, `font`, `base05`, `base09`, `base10`, `base12`, `base15`. Up to 16 marks in a regular file of up to 4 KiB; symlinks are not accepted.

Use `jes-cli testCoreAura` to try the flash. No separate CoreAura process is needed.

## -- What *JES* looks like --:

Spectralium is both the JES design system and its native palette generator. Geometry, spacing and interaction states stay consistent while the wallpaper sets the colors. [Concept, design and engine](./spectralium_eng.md).

<details>
<summary>Historical Quickshell screenshots (not the current VW interface)</summary>

### Control panel
Left-click volume for Audio, right-click for Network and middle-click for Bluetooth. Right-click power for Plugin Center.

![alt_image](https://github.com/ORFLEM/dots/blob/main/images/1.webp?raw=true)

### Wallpaper selection
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/3.webp?raw=true)

### Player
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/4.webp?raw=true)
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/5.webp?raw=true)

### Power buttons
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/6.webp?raw=true)

### Jwindow
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/7.webp?raw=true)

### Volume and brightness popup
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/8.webp?raw=true)

### Application launcher
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/9.webp?raw=true)

### Lock screen
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/10.webp?raw=true)

\* Screenshots were taken on the [author's dotfiles](https://github.com/ORFLEM/dots); the base setup may differ from the screenshots in wallpapers and the launcher shader

</details>

## -- Plugins --:
### Installation

Extract a compatible VW/Facet plugin into the plugin directory (default `~/.config/JES/plugins/`, configured with `[plugins].directory`) and explicitly enable it in the `plugins.toml` selected by `[plugins].config`:

> JES VW loads APIs 1.0 and 1.1. The 1.2 draft adds anchored cards, live rows and event OSD. [See the 1.2 contract](plugin-bar-1.2-draft.md). Extracting an archive does not port an old QML plugin.

~~~toml
[plugin."Plugin name"]
uuid = "UUID from manifest"
active = true
~~~

Copy the UUID from the manifest. Plugin Center displays tiles; add-on tabs are in Jwindow. Configuration diagnostics appear in a separate banner along the bottom of the screen and through `jes-cli getLog`.

### [Detailed plugin creation guide](./plugins_eng.md)
### [WM adapter creation guide](./wm_eng.md)

- [Historical Quickshell plugin repository](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/plugin_repo.md)
- [VW integrations and adapters](./wm_eng.md)

<a id="install-jes"></a>

## -- JES installation --:

JES requires a Wayland compositor and Vulkan. Native packages are built for `x86_64` (`amd64` on Debian). Open [Releases](https://github.com/ORFLEM/just_enough_shell/releases), download **one** matching binary from Assets, and run the commands in that directory. If Assets only lists `Source code`, there are no binary packages for that tag: [build from source](../packaging/README.md#build-and-stage-the-same-payload-locally) or use Nix.

### NixOS

Add the `jes` input, include `jes` in your `outputs` arguments, and add the module to your `nixosSystem` module list:

```nix
{
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.11";
  inputs.jes.url = "github:ORFLEM/just_enough_shell";

  outputs = { nixpkgs, jes, ... }: {
    nixosConfigurations.HOST = nixpkgs.lib.nixosSystem {
      system = "x86_64-linux";
      modules = [
        ./configuration.nix
        jes.nixosModules.default
        { programs.jes.enable = true; }
      ];
    };
  };
}
```

The module puts `jes-cli` and the other binaries on PATH. It does not configure autostart, copy user configuration, or change the screen lock. For only the package, use `nixpkgs.overlays = [ jes.overlays.default ];` instead and add `pkgs.jes-shell` to `environment.systemPackages`.

Apply the configuration from your system flake directory (replace `HOST` with the name under `nixosConfigurations`):

```sh
sudo nixos-rebuild switch --flake .#HOST
```

### Nix on other Linux distributions

With Nix installed and flakes enabled, install JES in your user profile. Older Nix versions use `nix profile install` instead of `nix profile add`. The host still needs working Wayland and Vulkan.

```sh
nix profile add 'github:ORFLEM/just_enough_shell#jes-shell'
```

### Arch Linux

Download the Arch `.pkg.tar.zst` package, not the debug package.

```sh
sudo pacman -U ./jes-shell-*.pkg.tar.zst
```

### Fedora

Download the binary `.rpm` for your Fedora release, not a `.src.rpm`.

```sh
sudo dnf install ./jes-shell-*.x86_64.rpm
```

### ALT Linux (Sisyphus)

Download the `.x86_64.rpm` with an `altN` revision. CI builds on Sisyphus; compatibility with stable branches is not guaranteed.

```sh
sudo apt-get install ./jes-shell-*alt*.x86_64.rpm
```

### Debian sid

Download the `amd64` `.deb`. CI builds it on sid; on Debian stable, build in your own release environment using the [Debian recipe](../packaging/README.md#build-and-stage-the-same-payload-locally).

```sh
sudo apt install ./jes-shell_*_amd64.deb
```

### Ubuntu

There is no dedicated Ubuntu binary. Do not install the Debian sid `.deb`. Build a `.deb` in your Ubuntu release environment using the [Debian/Ubuntu recipe](../packaging/README.md#build-and-stage-the-same-payload-locally) and a compatible VW/Facet SDK, then install the resulting file. If your release lacks the build dependencies, use Nix instead.

```sh
sudo apt install ./jes-shell_*_amd64.deb
```

### Void Linux (glibc)

Download the `x86_64` glibc `.xbps` for `jes-shell` (not musl). Index it in a local repository, then install from that repository:

```sh
xbps-rindex -a ./jes-shell-*.x86_64.xbps
sudo xbps-install -R "$PWD" jes-shell
```

### First launch

Run this as your regular user in a terminal in your Wayland session. Installing the package does not configure autostart, and `initConf` does not overwrite your existing configuration. Stop an existing JES instance before launching another.

```sh
jes-cli --version
jes-cli initConf
jes-cli start-daemon --log
jes-cli ping
```

### Test a Nix build without installing

To test a checkout without installing it, stop the previous JES using its own launcher in the target Wayland session. To roll back, stop the test build and restore your previous launcher.

```sh
nix build .#jes-shell
./result/bin/jes-cli --help
./result/bin/jes-cli start-daemon --log
./result/bin/jes-cli ping
./result/bin/jes-cli toggleWallPicker
# Stop the test:
./result/bin/jes-cli stop-daemon
```

<a id="build-dependencies"></a>

**Dependencies:** C++23, CMake 3.25+, Ninja, VW/Facet, nlohmann/json, toml++, shaderc, pkg-config and makeWrapper. The flake also lists Cava and sdbus-cpp. Wallpapers use FFmpeg; user shaders use `glslc`. Cava, audio, capture and brightness tools serve their own integrations and are not needed for native palette math.

**One build and install list.** Nix and the Arch, Fedora, ALT, Debian/Ubuntu and Void recipes use the CMake rules. They install the same payload with distro-specific dependency handling.

## -- Neighboring projects --:
- [blxshell](https://github.com/binarylinuxx/dots/tree/main) - desktop shell by [binarylinuxx](https://github.com/binarylinuxx)

## -- License --:

The JES configurations and source are under the [BSD 3-Clause License](../LICENSE). Retain the required notices when redistributing; do not use the author’s or contributors’ names to endorse derived products without permission.

##### Created by [\_ORFLEM\_](https://github.com/ORFLEM)

##### Translated by [Kimi K3](https://www.kimi.com/en?chat_enter_method=new_chat)

## Dynamic icons

[Dycon](./dycon-mvp.md) renders JES system icons in VW, with short transitions for clock/calendar, play/pause, volume and power. It is built in; no extra icon daemon or browser is needed. Plugin authors can reuse these glyphs via [JES.dycon](dycon-api.md).

On a live `bar-position` change, docked popups hide, the old and new rails move together,
then the open popups return at the new edge. `animation = 0` switches immediately.
The clock and volume size to the displayed label; volume keeps scroll control without opening a panel on click.

[Spectralium guidelines](./spectralium-guidelines.md) · [JES.dycon API](./dycon-api.md) · [Completed work](./completed.md).
