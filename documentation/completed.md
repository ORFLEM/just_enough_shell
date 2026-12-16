# Completed work

## c = completed; n = not completed; i = in progress; p = planned.

### 17.12.2026
**[c]** Restore the read-only host project ID for Facet plugins and native Jwindow requests<br>
**[c]** Prepare JES 1.2.0 RC with Plugin API 1.2 beta and Config v2<br>
**[c]** Keep plugin grants in `plugins.toml` and document the UUID-based packaging flow<br>
**[c]** Move wallpaper settings into the main config and keep runtime state in the cache<br>
**[c]** Keep user templates self-contained with exact-revision trust and confirmed batch approval<br>
**[c]** Keep the player transport hit targets intact while separating hover fills by 2 px<br>

### 16.12.2026
**[c]** Implement the Plugin API 1.2 draft: anchored cards, live item rows with bounded icons, opt-in typed popup input and event OSD; keep Jwindow separate and leave SNI/metrics providers outside core<br>
**[c]** Use `fontFamily` for current temperature in the weather popup; fit long temperatures to the available column<br>
**[c]** Add Plugin API 1.1.0 with event-driven bar snapshots and same-addon Jwindow actions; keep API 1.0.0 compatible<br>
**[c]** Keep Plugin Center independent of weather and calendar; reserve non-overlapping lanes on smaller outputs<br>
**[c]** Apply coordinate readout size immediately while preserving other bar resize animations<br>
**[c]** Reuse prepared cover mipmaps while resizing the media player pop-up; avoid per-frame CPU resampling<br>
**[c]** Keep permanent plugin UUIDs and make legacy name fallback configurable<br>
**[c]** Install contextual jes-cli completion for Bash, Zsh and Fish<br>
**[c]** Use one JSON adapter per compositor with a standalone WM adapter template; remove unused shell scripts<br>
**[c]** Restore the last saved Spectralium palette before mounting surfaces, without changing live transitions<br>
**[c]** Remove bundled wallpaper shaders; keep custom wallpaper and launcher shaders supported<br>
**[c]** Move shipped audio, Bluetooth, calendar, media and network helpers to C++; remove the obsolete Cava wrapper and Go build dependencies<br>
**[c]** Keep daemon startup and wiring in main; split settings, actions, bar snapshots and presentation into their own components<br>
**[c]** Load source-only native Jwindow panels in a separate worker; reuse locally compiled artifacts and refuse old in-process libraries<br>

### 15.12.2026
**[c]** Bring Dycon to both bars and shell controls: animated clock/calendar, play/pause, five-state volume, weather and power menu<br>
**[c]** Expose `JES.dycon` to Plugin Center and Jwindow Facet views; ship a tested example and update the CLI scaffold and plugin guides<br>
**[c]** Animate bar content extents and live spacing/height changes; hide and restore docked popups around an animated move to another edge<br>
**[c]** Keep rounded rail and workspace masks concentric without clipping text, icons or the notification close control<br>
**[c]** Align launcher and player popup geometry with Spectralium tokens; separate volume scrolling from popup clicks<br>
**[c]** Use configured fonts in the production Wayland locker and keep the default when no override is set<br>
**[c]** Document Spectralium layout, palette roles, motion, Dycon authoring and plugin review checks<br>
**[c]** Keep Spectralium palette output in core; drop application templates, theming hooks and app-specific scripts from JES<br>
**[c]** Consolidate Spectralium into one palette engine shared by the shell and the wallpaper indexer<br>

### 14.12.2026
**[c]** Show a matching media-art fallback in both bar orientations and the player popup<br>
**[c]** Use a 1.5:1 active workspace in the vertical bar while keeping the horizontal strip at 2:1<br>
**[c]** Support an optional video catalogue with General / Anime collections and tag / description search; preserve its privacy and duplicate filtering<br>
**[c]** Underline the focused wallpaper card in both Light and Dark<br>
**[c]** Switch the DriftWM MiniMap between native and outline icons and remember the choice<br>
**[c]** Pick and remember Btime ink from the wallpaper under the clock without changing the rest of the palette<br>
**[c]** Release Spectralium Tengine v1.0 out of beta<br>
**[c]** Coalesce relevant file-watch events and skip UI refreshes for unrelated state and cache writes<br>
**[c]** Consume expired VW refresh deadlines even for surfaces waiting on their next frame; avoid a zero-timeout polling loop<br>
**[c]** Apply the VW runtime fix to the pinned SDK in both Nix and native release builds<br>
**[c]** Verify the merged VW session-lock hotfix with both DMA-BUF and shared-memory presentation<br>
**[c]** Sample CoreAura load natively, share its battery reading with the bar and expose independent glyph options<br>
**[c]** Read CoreAura journal events in process, remove Quickshell helper autostart and rotate the launch log by inode<br>
**[c]** Animate whole screenpicker triangles from both sides and use a longer selection fade controlled by animation settings<br>
**[c]** Keep output from launched applications out of the JES daemon log<br>
**[c]** Bundle Mononoki Nerd Font Propo and bring back Faux Hanamin for the Btime desktop clock<br>
**[c]** Animate workspace resizing and hover expansion in both orientations; add automatic and manual workspace visibility<br>
**[c]** Use battery percentage without a desktop placeholder on the laptop-only vertical power button<br>
**[c]** Expand workspace tiles over neighbors when needed without shifting the bar; omit seconds in a tight clock<br>
**[c]** Restore GitHub Actions packaging for Debian, Fedora, ALT and Arch and add a Void glibc package<br>
**[c]** Document CoreAura effects, configuration and custom edge marks<br>
**[c]** Keep Cava and media out of the centered clock lane and center bar labels at taller heights<br>
**[c]** Show the CoreAura power-saving stripe only for the active power-saver profile<br>
**[c]** Keep inactive workspace indicators square and stretch the active one 2:1 along either bar, with one shared clip  
**[c]** Add keyboard selection to the wallpaper grid and use a first click to select and a second click to apply or launch in the picker and launcher  
**[c]** Keep wallpaper search text when switching media, and make Media, Appearance and Library controls accessible with Shift+arrow keys  
**[c]** Play a silent, center-cropped preview after three seconds on a selected video card  
**[c]** Switch Jwindow tabs with Shift+Up/Down; highlight Back and confirm it with Enter  
**[c]** Configure CoreAura under `[CoreAura]`, including the canonical `enableNotifGlif` key<br>
**[c]** Update VW to include [PR #5](https://github.com/binarylinuxx/vw/pull/5); prefer the compositor's GPU and enable the software Vulkan / `wl_shm` fallback in the JES package  

### 13.12.2026
**[c]** Package JES as `jes-shell` for NixOS with an optional NixOS module  
**[c]** Restore context-aware Tab completion for `jes-cli` commands, outputs and plugins  
**[c]** Add left and right bars with `bar-position`; keep the original horizontal Facet layout and adapt popups to each edge  
**[c]** Add responsive bars with `minibar-size`, a plugin widget carousel, square clipped workspaces and adaptive Cava  
**[c]** Show track art and scroll the title and artist together in the vertical bar; preserve JPEG cover proportions  
**[c]** Initialize `config.toml` and `wallpaper.toml` on first run; make `editConf` use the configured editor and remove machine-specific startup paths  
**[c]** Keep daemon restart working across Nix generations and save startup diagnostics to the log  
**[c]** Add battery, notification and plugin glyphs to CoreAura; adapt built-in colors to wallpaper edges and keep CPU and GPU glyphs on the top layer  

### 12.12.2026
**[c]** Move application sources under `src/`  
**[c]** Use one CMake build and install list for Nix, Arch, Fedora, ALT and Debian/Ubuntu  
**[c]** Build the six Go helpers from vendored sources  
**[c]** Switch JES Plugin API to `1.0.0`; reject older and unversioned plugins  
**[c]** Keep `.jes.pb` packaging and add a Facet plugin scaffold  
**[c]** Add separate light and dark templates for Foot, Zellij, Kakoune, btop, Helix and Cava  
**[c]** Keep a Zenburn-like ANSI palette in Foot; darken ANSI text colors in Light  
**[c]** Use `bg2` for Kakoune line numbers in both modes and reload the active editor theme  
**[c]** Add `templates.toml` for Spectralium output files and per-app `after_load` commands  
**[c]** Port the remaining Matugen templates (20 outputs in the private test setup)  
**[c]** Sync GTK Light/Dark and publish matching Qtct/Kvantum palettes  
**[c]** Add General / Anime collections and remember the selected collection  
**[c]** Restore `/d` for directory search  
**[c]** Add `/th` theme search, keyboard navigation and readable aliases such as `mono +`  
**[c]** Keep picker search text when switching between General and Anime  
**[c]** Add theme index generation without a catalog; hide metadata-only controls if the catalog is missing  
**[c]** Rework Wallpaper Picker: controls in a sidebar, wide search, three visible rows  
**[c]** Use the same `spacing` between picker cards on both axes; fix preview clipping and nested radii  
**[c]** Allow dragging the scrollbar thumb from a click anywhere on its track  
**[c]** Align Jwindow tab depth with the bar  
**[c]** Add video theme and metadata records to the wallpaper catalog; verify `/t` and `/a`  
**[c]** Add Duo and Foggy Mono for video with one first-frame classifier for the palette and `/th`  
**[c]** Test Spectralium Engine `v1.0 beta` in the rolling-release JES build  
**[c]** Archive the last Quickshell tree on [`old-quickshell-jes`](https://github.com/ORFLEM/just_enough_shell/tree/old-quickshell-jes) on GitHub and GitLab  

### 11.12.2026
**[c]** Add Catalog / A–Z views to Wallpaper Picker; keep private entries out of the public fallback  
**[c]** Complete still wallpaper catalog for local testing, including tags and descriptions  
**[c]** Reduce the picker’s in-memory preview retention  
**[c]** Strengthen the tint on blurred launcher image previews  
**[c]** Reduce video wallpaper stalls: tune FFmpeg buffering and VAAPI frame pacing  
**[c]** Use Lucide outline icons in the launcher with accent tint; keep original colored app icons  
**[c]** Use `app_id` instead of the changing active window title in the niri adapter  
**[c]** Add output crop, bar and Jwindow reference zones to the automatic Duo path in Spectralium `v0.9 RC2`  
**[c]** Add Foggy Mono and tune its accent and selection in Spectralium `v0.9 RC3`  
**[c]** Limit the decoded-image cache by retained bytes in [VW PR #3](https://github.com/binarylinuxx/vw/pull/3)  
**[c]** Make the local JES restart shortcut keep the active test build  
**[c]** Integrate native app templates in Spectralium Engine `v1.0 alpha` (private test)  
**[c]** Connect Foot, Zellij and Kakoune to the native palette  
**[c]** Add Foot theme hot-load for open terminal windows  

### 10.12.2026
**[c]** Load active Facet plugins from their folders instead of hard-coding Plugin Center tiles  
**[c]** Restore animated Plugin Center positioning and use `wtw` against the bar  
**[c]** Bring back the Bonsai Chat / Watch group as an external Facet plugin in Jwindow  
**[c]** Remember open widgets and the active Jwindow page across restarts  
**[c]** Fix Light picker hover painting over the preview image  
**[c]** Add Spectralium / Matugen selection to Wallpaper Picker  
**[c]** Improve Dark Vibrant selection in Spectralium `v0.5`  
**[c]** Detect small color accents more reliably in Spectralium `v0.6`  
**[c]** Add automatic Duo, Mono + and the alternative accent control in Spectralium `v0.7`  
**[c]** Add recursive roots for static and video wallpapers and keep the two lists separate  
**[c]** Tone down the Dark Classic surfaces and distinguish Light Vibrant hover from selection in Spectralium `v0.8`  
**[c]** Use a side indicator for the active launcher row in Dark  
**[c]** Rework the surface layers of Jwindow and the picker header  
**[c]** Smooth the transition from Color to automatic Duo in Spectralium `v0.9 RC1`  

### 09.12.2026
**[c]** Port the bar, launcher, media player, notifications, screen picker and volume/brightness popups to VW / Facet  
**[c]** Add Classic / Vibrant and Auto / Light / Dark switches to Wallpaper Picker  
**[c]** Fix hover layers in the picker and player; use dynamic foreground colors in Light  
**[c]** Add smooth palette transitions  
**[c]** Restore Jwindow and About System in VW  
**[c]** Port Btime with its original font and theme accent  
**[c]** Port Bonsai Chat message cards, expandable calls and auto-growing input with clipboard shortcuts  
**[c]** Port MiniMap controls, waypoints and expansion; use `wtw` between it and the bar  
**[c]** Port Plugin Center and test runtime Facet loading  
**[c]** Test the separate Wayland lockscreen build and its preview in an isolated session  

# QS swapped on VW

### 02.12.2026
**[c]** Merge Arch packaging fixes in the last Quickshell tree ([`f0e5ca4`](https://github.com/ORFLEM/just_enough_shell/commit/f0e5ca480aa930df80e1366a721243dc29766535))


### 20.10.2026
**[c]** Module `CoreAura` for PC state control (kernel errors, service crashes, load monitoring)

### 02.10.2026
**[c]** New method for connecting custom WM
**[c]** New plugin format

### 22.09.2026
**[c]** Add **ZWWM** support
**[c]** JES splited on [dots](https://github.com/ORFLEM/dots) and `desktop shell`

### 23.07.2026
**[c]** Weather widget creation
**[c]** Full API creation
**[c]** JES installation via flake
**[c]** Sub-panel rework

### 10.07.2026
**[c]** API development for working with launcher
**[c]** API development for working with plugin center

### 04.07.2026
**[c]** Add normal ui in full map

### 27.06.2026
**[c]** Add full map

### 26.06.2026
**[c]** Add waypoints to map

### 24.06.2026
**[c]** Popup minimap for **DriftWM**

### 23.06.2026
**[c]** Neutral / vibrant style toggle
**[n]** Dark/light theme selection

### 21.06.2026
**[c]** Multi-monitor support
**[c]** German docs

### 13.06.2026
**[c]** Do Not Disturb in JES
**[c]** Disabling JES wallpaper engine
**[c]** fix JES wallpaper engine on DirftWM
**[c]** Calendar widget

### 11.06.2026
**[c]** Add **DriftWM** support

### 06.06.2026
**[c]** Nice screen picker
**[c]** Soft Material You
**[c]** Protection against static wallpapers with wrong format in the wallpaper picker
**[c]** Display info for devices connected via KDE Connect

### 24.04.2026
**[c]** Add **Niri** support

### 20.04.2026
**[c]** base16 theme support in JES
**[c]** Add **Hyprland** support


