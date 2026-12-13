<div align="center">
	<img src="https://img.shields.io/github/last-commit/ORFLEM/just_enough_shell?&style=for-the-badge&color=bbbbbb&label=Letzter%20Commit&logo=git&logoColor=D9E0EE&labelColor=1E202B" alt="GitHub last commit">
  <img src="https://img.shields.io/github/repo-size/ORFLEM/just_enough_shell?color=bbbbbb&label=Projektgr%C3%B6%C3%9Fe&logo=protondrive&style=for-the-badge&logoColor=D9E0EE&labelColor=1E202B" alt="Repository size">
  <img src="https://img.shields.io/github/stars/ORFLEM/just_enough_shell?color=bbbbbb&label=Projekt-Sterne&logo=andela&style=for-the-badge&logoColor=D9E0EE&labelColor=1E202B" alt="Repository size">
	<h1>&gt; Just Enough Shell _</h1>
	<p>Für den Alltag gebaut, nicht für Screenshots.</p>
    <a href="./rus.md">rus</a> &nbsp;|&nbsp; <a href="./eng.md">eng</a> &nbsp;|&nbsp; <a href="./deu.md">deu</a>
</div>

***

<div align="left">
	<h3>-- Über -- :</h3>
	<p>
	<i>JES</i> ist eine Rolling-Release-Desktop-Shell für Wayland. Die aktuelle Shell verwendet <a href="https://github.com/binarylinuxx/vw">VW</a> (C++/Vulkan) und Facet. Entwickelt wird vor allem unter DriftWM; die Integration anderer Compositoren hängt von Protokollen und Adaptern ab.<br>
	JES bleibt ein Rolling Release. <b>v1.0 beta</b> bezeichnet die Spectralium-Engine, nicht die Shell. Der VW-Hauptprozess verwendet kein Quickshell. Die Vorgängerversion bleibt unter <a href="https://github.com/ORFLEM/just_enough_shell/tree/old-quickshell-jes">old-quickshell-jes</a> erhalten.<br>
	<b>Quickshell-Historie.</b> Der Autor berichtete 1–2% CPU-Auslastung im Leerlauf auf Ryzen 7 5700X und Ryzen 5 3600 und etwa 450 MB RAM. Das sind keine VW-Werte; die alten NVIDIA-Hinweise ersetzen keine VW-Treibertests.<br>
	</p>
	<b>JES-Module:</b>
	<ul>
	<li>Steuerleiste (bar) mit komponentenbasiertem Widget-System</li>
	<li>Anwendungsstarter</li>
	<li>Hintergrundbildauswahl und eingebaute Wallpaper-Engine mit Shadern</li>
	<li>Mediaplayer mit Cava-Equalizer</li>
	<li>Kalender</li>
	<li>Power-Menü</li>
	<li>Mini-Map</li>
	<li>Jwindow — inhaltlich adaptives Fenster</li>
	<li>Sperrbildschirmvorschau und Editor (ohne Sperre)</li>
	<li>Popup für Lautstärke und Helligkeit</li>
	<li>Screen Picker — Screenshot-Dienstprogramm</li>
	<li>Wetter-Widget</li>
	<li>VW/Facet-Plugins und Plugin Center; alte QML-Plugins sind inkompatibel</li>
	<li>jes-cli — Shell-Verwaltung vom Terminal aus</li>
	<li>CoreAura-Overlay mit optionalen Journal-Ereignissen</li>
	</ul>
	<p>
	Die Oberfläche wurde vor allem für Desktop-Bildschirme entwickelt. FHD und größer waren der ursprüngliche Bezugspunkt. Das VW-Verhalten hängt von der Umgebung ab und wurde nicht für alle Laptop-, Bildschirm- und Mehrmonitor-Konfigurationen geprüft.<br>
	JES wechselte von Eww zu Quickshell und jetzt zu VW. Das Projekt bleibt mit dem Alltag des Autors verbunden und entwickelt sich mit Rückmeldungen der Community weiter.<br>
  <i>JES orientiert sich nicht an Trends, sondern an Praktikabilität im Alltag und Bequemlichkeit.</i><br>
	</p>
	<h3>-- Projektunterstützung -- :</h3>
	Die Hauptsupportart ist die motivationale Unterstützung des Autors — die Nennung des Projekts in der README deiner Projekte (zum Beispiel in einem Community-Block in deinem WM) oder ein Feedback über das Projekt, wie ein Plugin oder ein Rat, sogar ein einfaches Issue freut den Autor.<br>
	Es gibt keine sekundäre Unterstützung, da der Autor derzeit keinen Sinn in monetärer Unterstützung sieht; sie wird erscheinen, nur wenn es entsprechende Anfragen gibt, und nicht nur ein paar.
	<h3>-- Danksagungen -- :</h3>
	<p>
	Danke an <b><a href="https://github.com/binarylinuxx/dots">Blxshell</a> und seinen Autor</b> für die Entwicklung der <b><a href="https://github.com/binarylinuxx/vw">VW</a></b>-Engine und die Hilfe bei der Einarbeitung.<br>
	Danke an <b><a href="https://github.com/f026/">f026</a></b> für das <a href="https://github.com/f026/activate-linux-plugin">erste Plugin</a> für JES.<br>
	Danke an den <b><a href="https://github.com/malbiruk/driftwm">Autor von DriftWM (malbiruk)</a></b> für die Hilfe mit DriftWM-IPC, das Hinzufügen neuer Funktionen zum WM für JES und im Allgemeinen die Loyalität zum Projekt.<br>
  Danke an <b><a href="https://github.com/frosti-4">frosti-4</a></b> für das Arch-Linux-Skript.<br>
  Danke an <b><a href="https://github.com/Gegs8">Gegs8</a></b> für das Finden von Installer-Bugs.<br>
	</p>
	<h3>-- Zukünftige Richtung -- :</h3>
	<p>
	<b>[i]</b> Entwicklung der Community und Infrastruktur<br>
	c = abgeschlossen; n = nicht abgeschlossen; i = in Arbeit; p = geplant.<br>
	</p>
</div>

Vergangene abgeschlossene Aufgaben ansehen — [completed.md (nur englisch)](./completed.md)


> **Für wen ist *JES*?**
> - Desktop-PCs mit FHD+-Auflösung (der Autor nutzt UWQHD - 3440x1440 und betrachtet dies als Benchmark für das Projekt)
> - Nutzer von DriftWM oder anderen Wayland-Compositoren, die benötigte Protokolle prüfen und passende Adapter für Tiling, Arbeitsflächen und Tastaturlayout einrichten möchten.
> - Ein WM-Entwickler, der eine Basisumgebung für seinen WM braucht, ohne monatelang mit waybar, rofi und anderen Programmen zu arbeiten
> - Diejenigen, die Performance und Architektur über Trends stellen
> - Wer eine angenehme und für CPU/RAM leichtgewichtige Oberfläche braucht
>
> Wenn du zu dieser Zielgruppe gehörst — willkommen.
> Wenn nicht — das Projekt ist vielleicht nichts für dich, und das ist okay.

## -- WICHTIG -- :
- VW benötigt einen Wayland-Compositor und funktionierendes Vulkan. Ältere Quickshell-Tests sagen nichts über die aktuelle NVIDIA- oder sonstige Treiberkompatibilität aus.
- QML-Plugins, Sperrtastenkürzel und Autostart nicht ohne Prüfung übernehmen. Die Vorschau sperrt die Sitzung nicht.
- Probleme und Vorschläge bitte unter [Issues](https://github.com/ORFLEM/just_enough_shell/issues/new) melden. Hilfe bei Adaptern und Distributionspaketen ist willkommen. Die Installation steht weiter unten.

## [JES-Struktur](./structure_deu.md)

## -- Was sich in *JES* ändert --:

Datei: `~/.config/JES/config.toml` ([settings]).

- `wm / wm_type` — `auto / auto`: WM-Adapter; Typ auto, workspaces oder coordinates.
- `mainRad / barHeight / barOnTop` — `10 / 30 / true`: Radius, Höhe und Position der Leiste.
- `minibar / minibar-size` — `false / 1920`: zentrierte kompakte Leiste und ihre Breite in logischen Pixeln (begrenzt durch Bildschirm und Ränder).
- `bar-position`: Bildschirmkante (`top`, `bottom`, `left`, `right`). Ohne Angabe gilt `barOnTop`. Bei einer vertikalen Leiste bestimmt `barHeight` die Dicke und `minibar-size` die vertikale Länge.
- `autoWS / showWS / maxWS` — `false / 5 / 10`: manuell `showWS` Plätze (1 bis `maxWS`); automatisch erscheinen belegte Arbeitsflächen, die aktive und bei Platz eine leere. Weitere fahren beim Darüberfahren aus. `maxWS` (1–15) begrenzt die Plätze; die aktive bleibt auch darüber hinaus sichtbar. Nicht vorhandene Niri-Plätze und ZWWM-Tags über 9 bleiben verborgen. Fehlt Platz, legt sich die ausgeklappte Leiste über benachbarte Blöcke, ohne sie zu verschieben. Bei Platzmangel blendet die Uhr die Sekunden aus.
- `fontSize / fontFamily / iconFamily` — `17 / Mononoki Nerd Font Propo / fontFamily`: Text und Symbole.
- `wtw / spacing / margins` — `6 / 3 / 3`: Widget-Abstand, Blockabstand und Einzüge.
- `animation / disableCorners / doNotDisturb` — `1.0 / false / false`: Animationstempo, Bildschirmecken und Ruhemodus.
- `custom_wallpaper_engine / enable_base16` — `false / false`: interne Hintergrundbilder deaktivieren; manuelle Base16-Palette bevorzugen.
- `theme_mode / remember_ui` — `dark / true`: light, dark oder auto; UI-Zustand merken.
- `nanoPlayer / nanoPlrSize` — `false / 200`: kompakter Player und seine Größe.
- `disableCava / cava_type` — `false / stereospec`: Equalizer; widespect als Alternative.
- `user_matugen` — `false`: separater Matugen-Lauf für Anwendungen.


`image_dirs` und `video_dirs` unter `[dirs]` in `wallpaper.toml` setzen. `[state].theme_engine` ist standardmäßig `matugen`; `spectralium` aktiviert die native Engine. `templates.toml` steuert [externe Vorlagen](./spectralium_deu.md#templates). `jes-cli start-daemon` und `jes-cli initConf` legen fehlende Konfigurationen an. `jes-cli editConf wallpaper` bearbeitet die Hintergrundordner, `jes-cli editConf` die allgemeinen Einstellungen. Der Editor folgt `$VISUAL` / `$EDITOR`.

## CoreAura

CoreAura zeichnet Anzeigen an den Bildschirmrändern, ohne Mausereignisse abzufangen. Sofern Palettendaten vorliegen, passen sich die Systemanzeigen an die Ränder des Hintergrundbilds an.

- **Energie:** Aufblinken und Eckmarkierung bei voller Ladung, Seitenmarkierungen bei schlechtem Akkuzustand oder weniger als 60 % der Auslegungskapazität sowie ein unterer Streifen nur beim aktiven Profil `power-saver` von power-profiles-daemon, nicht bei `balanced` oder einem Firmware-Hinweis. Der optionale Rahmen erscheint **über** 25 %, solange der Akku nicht voll ist.
- **Benachrichtigungen:** Eine kurze Markierung rechts auf Höhe der Benachrichtigung. Standardmäßig aus; „Nicht stören“ unterdrückt sie.
- **Last und Fehler:** JES misst die CPU-Last und die Last unterstützter GPUs selbst. Drei Blitze zeigen einen Kernel-Fehler an, zwei den Ausfall eines überwachten Dienstes. Dafür muss das systemd-Journal lesbar sein.
- **Eigene Markierungen:** Eine JSON-Datei legt Markierungen an Kanten und Ecken fest. Systemanzeigen haben Vorrang.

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
errors = true         # Kernel-/Dienstfehler aus dem systemd-Journal
kernel_priority_max = 3 # 0–7: höchste angezeigte Prioritätsnummer
services = []         # überwachte Dienste, z. B. ["pipewire", "sshd.service"]
dedup_window_sec = 30 # 0–600 Sekunden: Wiederholungen unterdrücken
enableNotifGlif = false
red_over_25 = false
plugin_file = ""  # absoluter Pfad oder ~/…; leer deaktiviert eigene Markierungen
```

Beispiel für `plugin_file`: `{"glyphs":[{"zone":"top-left","length":44,"thickness":4,"color":"accent","layer":"overlay"}]}`. Zonen: `top-left`, `top`, `top-right`, `right`, `bottom-right`, `bottom`, `bottom-left`, `left`. Optional setzt `output` den Monitornamen für die gesamte Datei oder eine einzelne Markierung. Länge: 8–96; Dicke: 2–12 logische Pixel. Ebenen: `top` und `overlay`. Farben: `accent`, `accent2`, `font`, `base05`, `base09`, `base10`, `base12`, `base15`. Höchstens 16 Markierungen in einer regulären Datei bis 4 KiB; keine symbolischen Links.

`jes-cli testCoreAura` testet das Aufblinken. Ein separater CoreAura-Prozess ist nicht nötig.

## -- Wie *JES* aussieht --:

Spectralium ist das JES-Designsystem und der eigene Palettengenerator. Geometrie, Abstände und Zustände bleiben konsistent, das Hintergrundbild bestimmt die Farben. [Konzept, Gestaltung und Engine](./spectralium_deu.md).

<details>
<summary>Historische Quickshell-Screenshots (nicht die aktuelle VW-Oberfläche)</summary>

### Steuerleiste
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/1.webp?raw=true)

### Hintergrundbildauswahl
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/3.webp?raw=true)

### Player
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/4.webp?raw=true)
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/5.webp?raw=true)

### Power-Tasten
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/6.webp?raw=true)

### Jwindow
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/7.webp?raw=true)

### Popup für Lautstärke und Helligkeit
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/8.webp?raw=true)

### Anwendungsstarter
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/9.webp?raw=true)

### Sperrbildschirm
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/10.webp?raw=true)

\* Die Screenshots wurden auf den [Dotfiles des Autors](https://github.com/ORFLEM/dots) gemacht; die Basisvariante kann sich in Hintergrundbildern und im Launcher-Shader von den Screenshots unterscheiden

</details>

## -- Plugins --:
### Installation

Ein kompatibles VW/Facet-Plugin ins Plugin-Verzeichnis entpacken (standardmäßig `~/.config/JES/plugins/`, einstellbar über `[settings].directory`) und ausdrücklich aktivieren:

> **Wichtig:** JES Plugin API `v1.0.0` ist mit allen früheren API-Versionen inkompatibel. `.jes.pb` bleibt ein Archivformat; das Entpacken portiert kein QML-Plugin zu Facet.

~~~toml
[[plugin]]
name = "plugin name"
# uuid = "UUID from manifest"
active = true
~~~

Die Kennung aus dem Manifest übernehmen. VW führt keine alten QML-Plugins aus. Plugin Center bleibt ohne registrierte Plugins leer.

### [Ausführliche Anleitung zur Plugin-Erstellung](./plugins_deu.md)
### [Anleitung zur Erstellung von WM-Adaptern](./wm_deu.md)

- [Historisches Quickshell-Plugin-Repository](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/plugin_repo.md)
- [VW-Integrationen und Adapter](./wm_deu.md)

## -- JES-Installation --:

### NixOS und Nix · VW

Das Flake baut JES auf VW für `x86_64-linux`. Ein Wayland-Compositor und Vulkan werden benötigt. Für die Installation auf NixOS ergänze den Input und füge das Modul der Modulliste von `nixosSystem` hinzu:

```nix
inputs.jes.url = "github:ORFLEM/just_enough_shell";

# nixosSystem.modules
modules = [
  ./configuration.nix
  jes.nixosModules.default
  { programs.jes.enable = true; }
];
```

Das Modul stellt `jes-cli` und die übrigen Programme im PATH bereit. Es richtet keinen Autostart ein, kopiert keine Benutzerkonfiguration und ändert die Bildschirmsperre nicht. Wer nur das Paket möchte, setzt stattdessen `nixpkgs.overlays = [ jes.overlays.default ];` und fügt `pkgs.jes-shell` zu `environment.systemPackages` hinzu.

Für einen Test ohne Installation beende das bisherige JES in der Ziel-Wayland-Sitzung mit seinem eigenen Starter. Zum Zurückwechseln beende die Testversion und verwende den bisherigen Starter.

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

**Abhängigkeiten:** C++23, CMake 3.25+, Go 1.25.2+, Ninja, VW/Facet, nlohmann/json, toml++, shaderc, pkg-config und makeWrapper. Das Flake führt auch Cava und sdbus-cpp auf. FFmpeg wird für Hintergrundbilder und `glslc` für eigene Shader benötigt. Matugen, Cava sowie Audio-, Aufnahme- und Helligkeitsprogramme gehören zu ihren Integrationen und nicht zur nativen Palettenberechnung.

**Eine Build- und Installationsliste.** Nix sowie die Rezepte für Arch, Fedora, ALT und Debian/Ubuntu verwenden die CMake-Regeln. Der Paketinhalt ist gleich; die Abhängigkeiten bleiben distributionsspezifisch. Siehe [Paketierung](../packaging/README.md).

> Historische Installation: Die Pakete für Arch, Fedora, ALT, Debian/Ubuntu und das bisherige NixOS-Modul gehören zu Quickshell. Nicht für VW verwenden. Originalbefehle, manuelle Schritte und Paketlinks stehen in der [archivierten Installationsanleitung](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/deu.md).

### Quickshell-Installationsarchiv

> Nicht für VW verwenden.

- [NixOS](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/deu.md#nixos)
- [Fedora](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/deu.md#fedora)
- [ALT Linux](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/deu.md#alt-linux)
- [Debian / Ubuntu](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/deu.md#debian--ubuntu)
- [Arch Linux](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/deu.md#arch-linux)
- [Manuelle Arch-Installation](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/deu.md#manuelle-installation-auf-arch-reservevariante)
- [Nach der Installation (außer NixOS)](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/deu.md#nach-der-installation-alle-distributionen-außer-nixos)

<details>
<summary>Quickshell-Installationsarchiv: ursprüngliche Befehle und Pakete</summary>

> Nur für `old-quickshell-jes`. Für VW gilt der Abschnitt oben.

### NixOS
- im `flake` Folgendes angeben:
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
- Flake neu bauen
- in `configuration.nix` Folgendes angeben:
```nix
programs.jes = {
  enable = true;
  # autoStart = true;  # default - false
};
```
- NixOS neu bauen

### Fedora
Fertige RPMs (und SRPMs) werden für jeden Tag auf [GitHub Releases](https://github.com/ORFLEM/just_enough_shell/releases) veröffentlicht.
Build aus dem Quellcode: `packaging/fedora/jes.spec`.

### ALT Linux
Fertige RPMs (und SRPMs) werden für jeden Tag mit der Markierung alt1 auf [GitHub Releases](https://github.com/ORFLEM/just_enough_shell/releases) veröffentlicht.
Build aus dem Quellcode: `packaging/alt/jes-shell.spec`.

### Debian / Ubuntu
Ein fertiges `.deb` wird für jeden Tag auf [GitHub Releases](https://github.com/ORFLEM/just_enough_shell/releases) veröffentlicht.

### Nach der Installation (alle Distributionen außer NixOS)
- Start: `jes-cli start-daemon`
- Autostart: `systemctl --user enable --now jes`

### Arch Linux
```bash
git clone --branch old-quickshell-jes https://github.com/ORFLEM/just_enough_shell.git
cd just_enough_shell/packaging/arch
makepkg -si
```

### Manuelle Installation auf Arch (Reservevariante)
```
1. Arch Linux installieren (zur Vereinfachung empfehle ich EndeavourOS)
2. yay oder paru installieren (yay: git clone https://aur.archlinux.org/yay.git && cd yay && makepkg -si)
3. Offizielle Software installieren (sudo pacman -Syu && pacman -S $(cat ./installer/arch_official.txt))
4. Benutzer-Software installieren (yay -S $(cat ./installer/arch_aur.txt))
5. .local und .config in die entsprechenden Ordner klonen
6. Die gesamte Go-Software aus for-quickshell bauen; was wohin geht, siehe flake.nix
```

</details>

## -- Nachbarprojekte --:
- [blxshell](https://github.com/binarylinuxx/dots/tree/main) - dots like desktop shell vom Autor von ZWWM

## -- Lizenz --:

Die JES-Konfigurationen und der Quellcode stehen unter der [BSD 3-Clause License](../LICENSE). Bei Weitergabe die vorgeschriebenen Hinweise erhalten; Namen der Urheber oder Mitwirkenden nicht ohne Zustimmung zur Werbung für abgeleitete Produkte nutzen.

##### Created by [\_ORFLEM\_](https://github.com/ORFLEM)

##### Translated by [Kimi K3](https://www.kimi.com/en?chat_enter_method=new_chat)
