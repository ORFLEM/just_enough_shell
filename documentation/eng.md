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
	<b>Quickshell history.</b> The author reported 1–2% CPU at idle on Ryzen 7 5700X and Ryzen 5 3600 and about 450 MB RAM. These are legacy observations, not VW performance claims; old NVIDIA warnings are not VW driver tests.<br>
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

File: `~/.config/JES/config.toml` ([settings]).

- `wm / wm_type` — `auto / auto`: WM adapter; type auto, workspaces or coordinates.
- `mainRad / barHeight / barOnTop` — `10 / 30 / true`: radius, panel height and position.
- `minibar / minibar-size` — `false / 1920`: centered compact bar and its width in logical pixels (limited by the screen and its margins).
- `bar-position`: screen edge (`top`, `bottom`, `left`, `right`). If unset, falls back to `barOnTop`. For a vertical bar, `barHeight` sets thickness and `minibar-size` the vertical length.
- `autoWS / showWS / maxWS` — `false / 5 / 10`: manually show `showWS` slots (1 to `maxWS`), or show occupied workspaces, the active one and one empty slot if there is room. More slide out on hover. `maxWS` (1–15) limits slots, but the active workspace stays visible beyond it. Nonexistent Niri slots and ZWWM tags above 9 are hidden. If space runs out, the expanded strip overlays its neighbors without moving them. In a tight bar the clock drops seconds.
- `fontSize / fontFamily / iconFamily` — `17 / Mononoki Nerd Font Propo / fontFamily`: text and icons.
- `wtw / spacing / margins` — `6 / 3 / 3`: widget separation, block gaps and nested insets.
- `animation / disableCorners / doNotDisturb` — `1.0 / false / false`: animation speed, screen corners and quiet mode.
- `custom_wallpaper_engine / enable_base16` — `false / false`: turn off built-in wallpapers; give the manual Base16 palette priority.
- `enableScreenshotNotif` (default: `true`): show a notification when Screenpicker saves a file, even in JES Do Not Disturb.
- `theme_mode / remember_ui` — `dark / true`: light, dark or auto; remember UI state.
- `nanoPlayer / nanoPlrSize` — `false / 200`: compact player and its size.
- `disableCava / cava_type` — `false / stereospec`: equalizer; widespect is the alternative.


Set `image_dirs` and `video_dirs` under `[dirs]` in `wallpaper.toml`. `templates.toml` configures [external templates](./spectralium_eng.md#templates). `jes-cli start-daemon` and `jes-cli initConf` create missing configs. Use `jes-cli editConf wallpaper` to edit wallpaper folders, or `jes-cli editConf` for general settings. The command uses `$VISUAL` / `$EDITOR`, or an available editor.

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

Extract a compatible VW/Facet plugin into the plugin directory (default `~/.config/JES/plugins/`, configured with `[settings].directory`) and explicitly enable it:

> **Important:** JES Plugin API `v1.0.0` is incompatible with all previous API versions. `.jes.pb` remains an archive format; extracting it does not port a QML plugin to Facet.

~~~toml
[[plugin]]
name = "plugin name"
# uuid = "UUID from manifest"
active = true
~~~

Use the identifier from the manifest. VW does not run old QML plugins. Plugin Center stays empty until you register plugins.

### [Detailed plugin creation guide](./plugins_eng.md)
### [WM adapter creation guide](./wm_eng.md)

- [Historical Quickshell plugin repository](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/plugin_repo.md)
- [VW integrations and adapters](./wm_eng.md)

## -- JES installation --:

### NixOS and Nix · VW

The flake builds JES on VW for `x86_64-linux`. A Wayland compositor and Vulkan are required. To install on NixOS, add the input and include the module in your `nixosSystem` module list:

```nix
inputs.jes.url = "github:ORFLEM/just_enough_shell";

# nixosSystem.modules
modules = [
  ./configuration.nix
  jes.nixosModules.default
  { programs.jes.enable = true; }
];
```

The module puts `jes-cli` and the other binaries on PATH. It does not configure autostart, copy user configuration, or change the screen lock. For only the package, use `nixpkgs.overlays = [ jes.overlays.default ];` instead and add `pkgs.jes-shell` to `environment.systemPackages`.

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

**Dependencies:** C++23, CMake 3.25+, Go 1.25.2+, Ninja, VW/Facet, nlohmann/json, toml++, shaderc, pkg-config and makeWrapper. The flake also lists Cava and sdbus-cpp. Wallpapers use FFmpeg; user shaders use `glslc`. Cava, audio, capture and brightness tools serve their own integrations and are not needed for native palette math.

**One build and install list.** Nix and the Arch, Fedora, ALT and Debian/Ubuntu recipes use the CMake rules. They install the same payload with distro-specific dependency handling. See [packaging](../packaging/README.md).

> Legacy installation: Arch, Fedora, ALT, Debian/Ubuntu packages and the previous NixOS module target Quickshell. Do not apply them to VW. The original commands, manual procedure and package locations are in the [archived installation guide](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/eng.md).

### Quickshell installation archive

> Do not apply these instructions to VW.

- [NixOS](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/eng.md#nixos)
- [Fedora](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/eng.md#fedora)
- [ALT Linux](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/eng.md#alt-linux)
- [Debian / Ubuntu](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/eng.md#debian--ubuntu)
- [Arch Linux](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/eng.md#arch-linux)
- [Manual Arch installation](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/eng.md#manual-installation-on-arch-fallback-option)
- [After installation (excluding NixOS)](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/eng.md#after-installation-all-distributions-except-nixos)

<details>
<summary>Quickshell install archive: original commands and packages</summary>

> For `old-quickshell-jes` only. For VW, use the section above.

### NixOS
- in `flake` add the following:
```nix
{
	inputs = {
    jes.url = "github:ORFLEM/just_enough_shell/old-quickshell-jes";
	}
	outputs = { your inputs, jes, ... }@inputs:
  let
    system = "x86_64-linux";
    hostname = "nixos";

    specialArgs = { inherit inputs system hostname; };

  in {
    nixosConfigurations.${hostname} = nixpkgs.lib.nixosSystem {
      inherit system specialArgs;
      modules = [
				jes.nixosModules.default
			];
		};
	};
}
```
- rebuild the flake
- in `configuration.nix` add:
```nix
programs.jes = {
  enable = true;
  # autoStart = true;  # default - false
};
```
- rebuild NixOS

### Fedora
Ready-made RPMs (and SRPMs) are published on [GitHub Releases](https://github.com/ORFLEM/just_enough_shell/releases) for every tag.
Building from source: `packaging/fedora/jes.spec`.

### ALT Linux
Ready-made RPMs (and SRPMs) are published on [GitHub Releases](https://github.com/ORFLEM/just_enough_shell/releases) for every tag marked alt1.
Building from source: `packaging/alt/jes-shell.spec`.

### Debian / Ubuntu
A ready-made `.deb` is published on [GitHub Releases](https://github.com/ORFLEM/just_enough_shell/releases) for every tag.

### After installation (all distributions except NixOS)
- start: `jes-cli start-daemon`
- autostart: `systemctl --user enable --now jes`

### Arch Linux
```bash
git clone --branch old-quickshell-jes https://github.com/ORFLEM/just_enough_shell.git
cd just_enough_shell/packaging/arch
makepkg -si
```

### Manual installation on Arch (fallback option)
```
1. Install Arch Linux (for simplicity I recommend EndeavourOS)
2. Install yay or paru (yay: git clone https://aur.archlinux.org/yay.git && cd yay && makepkg -si)
3. Install official software (sudo pacman -Syu && pacman -S $(cat ./installer/arch_official.txt))
4. Install user software (yay -S $(cat ./installer/arch_aur.txt))
5. Clone .local and .config into the corresponding folders
6. Build all the Go software from for-quickshell; see flake.nix for what goes where
```

</details>

## -- Neighboring projects --:
- [blxshell](https://github.com/binarylinuxx/dots/tree/main) - dots like desktop shell from the author of ZWWM

## -- License --:

The JES configurations and source are under the [BSD 3-Clause License](../LICENSE). Retain the required notices when redistributing; do not use the author’s or contributors’ names to endorse derived products without permission.

##### Created by [\_ORFLEM\_](https://github.com/ORFLEM)

##### Translated by [Kimi K3](https://www.kimi.com/en?chat_enter_method=new_chat)
