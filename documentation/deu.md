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
	JES bleibt ein Rolling Release. <b>v1.0</b> bezeichnet die Spectralium-Engine, nicht die Shell. Der VW-Hauptprozess verwendet kein Quickshell. Die Vorgängerversion bleibt unter <a href="https://github.com/ORFLEM/just_enough_shell/tree/old-quickshell-jes">old-quickshell-jes</a> erhalten.<br>
	<b>Leistung von JES auf VW.</b> In einer normalen DriftWM-Sitzung mit statischem Hintergrund bei 3440×1440: rund 1–2,5 % der gesamten CPU-Kapazität und etwa 170 MB RAM (PSS des JES-Prozesses). Gemessen nur auf einem AMD Ryzen 7 5700X; andere Konfigurationen können abweichen.<br>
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

Datei: `~/.config/JES/config.toml`.

- `wm / wm_type` — `auto / auto`: WM-Adapter; Typ auto, workspaces oder coordinates.
- `mainRad / barHeight / barOnTop` — `10 / 30 / true`: Radius, Höhe und Position der Leiste.
- `minibar / minibar-size` — `false / 1920`: zentrierte kompakte Leiste und ihre Breite in logischen Pixeln (begrenzt durch Bildschirm und Ränder).
- `bar-position`: Bildschirmkante (`top`, `bottom`, `left`, `right`). Ohne Angabe gilt `barOnTop`. Bei einer vertikalen Leiste bestimmt `barHeight` die Dicke und `minibar-size` die vertikale Länge.
- `jwindow_button = true` zeigt eine Schaltfläche neben der Hintergrundauswahl. Sie öffnet und schließt dasselbe Jwindow wie das Tastenkürzel, ohne seine Position zu ändern. Standardmäßig aus.
- `autoWS / showWS / maxWS` — `false / 5 / 10`: manuell `showWS` Plätze (1 bis `maxWS`); automatisch erscheinen belegte Arbeitsflächen, die aktive und bei Platz eine leere. Weitere fahren beim Darüberfahren aus. `maxWS` (1–15) begrenzt die Plätze; die aktive bleibt auch darüber hinaus sichtbar. Nicht vorhandene Niri-Plätze und ZWWM-Tags über 9 bleiben verborgen. Fehlt Platz, legt sich die ausgeklappte Leiste über benachbarte Blöcke, ohne sie zu verschieben. Bei Platzmangel blendet die Uhr die Sekunden aus.
- `fontSize / fontFamily / iconFamily` — `17 / Mononoki Nerd Font Propo / fontFamily`: Text und Symbole.
- `wtw / spacing / margins` — `6 / 3 / 3`: Widget-Abstand, Blockabstand und Einzüge.
- `animation / disableCorners / doNotDisturb` — `1.0 / false / false`: Animationstempo, Bildschirmecken und Ruhemodus.
- `custom_wallpaper_engine / enable_base16` — `false / false`: interne Hintergrundbilder deaktivieren; manuelle Base16-Palette bevorzugen.
- `theme_mode / remember_ui` — `dark / true`: light, dark oder auto; UI-Zustand merken.
- `nanoPlayer / nanoPlrSize` — `false / 200`: kompakter Player und seine Größe.
- `disableCava / cava_type` — `false / stereospec`: Equalizer; widespect als Alternative.


Unter `[wallpaper-engine]` in `config.toml` stehen `static-dirs` und `video-dirs`. Beim ersten Start sowie mit `jes-cli initConf` entstehen Config v2 und eine separate `plugins.toml`; bestehende Profile werden nicht überschrieben. `jes-cli configRef` und `jes-cli configRef plugins` zeigen die Pfade der installierten Beispiele. Bei älteren Profilen öffnet `jes-cli editConf wallpaper` weiterhin `wallpaper.toml`.

Für eine eigene JES-Zeitzone trage `timezone = "Asia/Tomsk"` in die vorhandene Tabelle `[other]` ein und führe `jes-cli reload-daemon` aus. Eine leere Zeichenkette behält die Zeitzone der Sitzung bei. Nur den Wetterort änderst du mit `JES_WEATHER_CITY` in der Startumgebung von JES.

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

Ein kompatibles VW/Facet-Plugin ins Plugin-Verzeichnis entpacken (standardmäßig `~/.config/JES/plugins/`, einstellbar über `[plugins].directory`) und in der über `[plugins].config` eingebundenen `plugins.toml` ausdrücklich aktivieren:

> JES VW lädt APIs 1.0 und 1.1. Der Entwurf für 1.2 ergänzt verankerte Karten, Live-Zeilen und Ereignis-OSD. [Vertrag für 1.2](plugin-bar-1.2-draft.md). Das Entpacken portiert kein altes QML-Plugin.

~~~toml
[plugin."Plugin name"]
uuid = "UUID from manifest"
active = true
~~~

Die UUID aus dem Manifest übernehmen. Plugin Center zeigt Kacheln; Add-on-Tabs befinden sich in Jwindow. Konfigurationsfehler erscheinen in einer separaten Leiste am unteren Bildschirmrand und sind auch mit `jes-cli getLog` sichtbar.

### [Ausführliche Anleitung zur Plugin-Erstellung](./plugins_deu.md)
### [Anleitung zur Erstellung von WM-Adaptern](./wm_deu.md)

- [Historisches Quickshell-Plugin-Repository](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/plugin_repo.md)
- [VW-Integrationen und Adapter](./wm_deu.md)

<a id="install-jes"></a>

## -- JES-Installation --:

JES benötigt einen Wayland-Compositor und Vulkan. Fertige Pakete werden für `x86_64` gebaut (unter Debian `amd64`). Lade unter [Releases](https://github.com/ORFLEM/just_enough_shell/releases) aus dem Abschnitt Assets **ein** passendes Binärpaket herunter und führe die Befehle in diesem Verzeichnis aus. Wenn dort nur `Source code` steht, hat der Tag keine fertigen Pakete: [Baue JES aus dem Quellcode](../packaging/README.md#build-and-stage-the-same-payload-locally) oder verwende Nix.

### NixOS

Ergänze den Input `jes`, nimm `jes` in die Argumente von `outputs` auf und füge das Modul der Modulliste von `nixosSystem` hinzu:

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

Das Modul stellt `jes-cli` und die übrigen Programme im PATH bereit. Es richtet keinen Autostart ein, kopiert keine Benutzerkonfiguration und ändert die Bildschirmsperre nicht. Wer nur das Paket möchte, setzt stattdessen `nixpkgs.overlays = [ jes.overlays.default ];` und fügt `pkgs.jes-shell` zu `environment.systemPackages` hinzu.

Wende die Konfiguration aus dem Verzeichnis deines System-Flakes an (ersetze `HOST` durch den Namen unter `nixosConfigurations`):

```sh
sudo nixos-rebuild switch --flake .#HOST
```

### Nix auf anderen Linux-Distributionen

Sind Nix installiert und Flakes aktiviert, kannst du JES im Benutzerprofil installieren. Ältere Nix-Versionen verwenden `nix profile install` statt `nix profile add`. Auf dem Host müssen Wayland und Vulkan weiterhin funktionieren.

```sh
nix profile add 'github:ORFLEM/just_enough_shell#jes-shell'
```

### Arch Linux

Lade das Arch-Paket `.pkg.tar.zst` herunter, nicht das Debug-Paket.

```sh
sudo pacman -U ./jes-shell-*.pkg.tar.zst
```

### Fedora

Lade das binäre `.rpm` für deine Fedora-Version herunter, kein `.src.rpm`.

```sh
sudo dnf install ./jes-shell-*.x86_64.rpm
```

### ALT Linux (Sisyphus)

Lade das `.x86_64.rpm` mit der Revision `altN` herunter. CI baut auf Sisyphus; die Kompatibilität mit stabilen Zweigen ist nicht garantiert.

```sh
sudo apt-get install ./jes-shell-*alt*.x86_64.rpm
```

### Debian sid

Lade das `.deb` für `amd64` herunter. CI baut auf sid; unter Debian stable baust du das Paket mit dem [Debian-Rezept](../packaging/README.md#build-and-stage-the-same-payload-locally) in der Umgebung deiner Version.

```sh
sudo apt install ./jes-shell_*_amd64.deb
```

### Ubuntu

Es gibt kein eigenes Ubuntu-Binärpaket. Installiere nicht das `.deb` von Debian sid. Baue mit dem [Debian-/Ubuntu-Rezept](../packaging/README.md#build-and-stage-the-same-payload-locally) und einem kompatiblen VW/Facet-SDK ein `.deb` in der Umgebung deiner Ubuntu-Version. Installiere anschließend das erzeugte Paket. Fehlen in deiner Version Build-Abhängigkeiten, nutze stattdessen Nix.

```sh
sudo apt install ./jes-shell_*_amd64.deb
```

### Void Linux (glibc)

Lade das `.xbps` für `jes-shell` für `x86_64` mit glibc herunter (nicht musl). Lege einen lokalen Paketindex an und installiere daraus:

```sh
xbps-rindex -a ./jes-shell-*.x86_64.xbps
sudo xbps-install -R "$PWD" jes-shell
```

### Erster Start

Führe die Befehle als normaler Benutzer in einem Terminal deiner Wayland-Sitzung aus. Die Installation richtet keinen Autostart ein. `initConf` überschreibt keine vorhandene Konfiguration. Beende eine bereits laufende JES-Instanz, bevor du eine neue startest.

```sh
jes-cli --version
jes-cli initConf
jes-cli start-daemon --log
jes-cli ping
```

### Nix-Build ohne Installation testen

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

**Abhängigkeiten:** C++23, CMake 3.25+, Ninja, VW/Facet, nlohmann/json, toml++, shaderc, pkg-config und makeWrapper. Das Flake führt auch Cava und sdbus-cpp auf. FFmpeg wird für Hintergrundbilder und `glslc` für eigene Shader benötigt. Cava sowie Audio-, Aufnahme- und Helligkeitsprogramme gehören zu ihren Integrationen und nicht zur nativen Palettenberechnung.

**Eine Build- und Installationsliste.** Nix sowie die Rezepte für Arch, Fedora, ALT, Debian/Ubuntu und Void verwenden die CMake-Regeln. Der Paketinhalt ist gleich; die Abhängigkeiten bleiben distributionsspezifisch.

## -- Nachbarprojekte --:
- [blxshell](https://github.com/binarylinuxx/dots/tree/main) - Desktop-Shell von [binarylinuxx](https://github.com/binarylinuxx)

## -- Lizenz --:

Die JES-Konfigurationen und der Quellcode stehen unter der [BSD 3-Clause License](../LICENSE). Bei Weitergabe die vorgeschriebenen Hinweise erhalten; Namen der Urheber oder Mitwirkenden nicht ohne Zustimmung zur Werbung für abgeleitete Produkte nutzen.

##### Created by [\_ORFLEM\_](https://github.com/ORFLEM)

##### Translated by [Kimi K3](https://www.kimi.com/en?chat_enter_method=new_chat)

## Dynamische Symbole

[Dycon](./dycon-mvp.md) zeichnet JES-Systemsymbole in VW, mit kurzen Übergängen für Uhr/Kalender, Wiedergabe, Lautstärke und Energieoptionen. Ein externer Dienst oder Browser ist nicht nötig. Facet-Plugins können diese Symbole über [JES.dycon](dycon-api.md) verwenden.

Bei einer laufenden Änderung von `bar-position` werden angedockte Popups
ausgeblendet, beide Leisten bewegen sich gleichzeitig, danach erscheinen
die offenen Popups an der neuen Kante. Mit `animation = 0` wechselt die
Position sofort. Uhr und Lautstärke passen sich dem sichtbaren Text an;
die Lautstärke bleibt per Scrollrad bedienbar, ohne beim Klick ein Panel zu öffnen.

[Spectralium-Richtlinien](./spectralium-guidelines.md) · [JES.dycon-API](./dycon-api.md) · [Abgeschlossene Arbeiten](./completed.md).
