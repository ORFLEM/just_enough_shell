<div align="center">
	<img src="https://img.shields.io/github/last-commit/ORFLEM/just_enough_shell?&style=for-the-badge&color=bbbbbb&label=Последний%20коммит&logo=git&logoColor=D9E0EE&labelColor=1E202B" alt="GitHub last commit">
  <img src="https://img.shields.io/github/repo-size/ORFLEM/just_enough_shell?color=bbbbbb&label=Размер%20проекта&logo=protondrive&style=for-the-badge&logoColor=D9E0EE&labelColor=1E202B" alt="Repository size">
  <img src="https://img.shields.io/github/stars/ORFLEM/just_enough_shell?color=bbbbbb&label=Звёзды%20проекта&logo=andela&style=for-the-badge&logoColor=D9E0EE&labelColor=1E202B" alt="Repository size">
	<h1>&gt; Just Enough Shell _</h1>
	<p>Создан для повседневности, не для картинок.</p>
    <a href="./rus.md">rus</a> &nbsp;|&nbsp; <a href="./eng.md">eng</a> &nbsp;|&nbsp; <a href="./deu.md">deu</a>
</div>

***

<div align="left">
	<h3>-- О проекте -- :</h3>
	<p>
	<i>JES</i> — rolling release desktop shell для Wayland. Текущая оболочка использует <a href="https://github.com/binarylinuxx/vw">VW</a> (C++/Vulkan) и Facet. DriftWM — основная среда разработки; полнота интеграции зависит от композитора, его протоколов и адаптеров.<br>
	JES обновляется по rolling release. <b>v1.0</b> — версия движка Spectralium, а не оболочки. Рабочая ветка VW не использует Quickshell для основного процесса. Старый проект сохранён на <a href="https://github.com/ORFLEM/just_enough_shell/tree/old-quickshell-jes">old-quickshell-jes</a>.<br>
	<b>Производительность JES на VW.</b> В рабочей сессии DriftWM с обоями 3440×1440 (статичное изображение): ориентировочно 1–2,5% общей мощности ЦП и около 170 МБ ОЗУ по PSS для процесса JES. Замер только на AMD Ryzen 7 5700X; это не гарантия для других конфигураций.<br>
	</p>
	<b>Модули JES:</b>
	<ul>
	<li>Панель управления (bar) с компонентной системой виджетов</li>
	<li>Лаунчер приложений</li>
	<li>Выбор обоев (wallpaper picker) и встроенный wallpaper engine со шейдерами</li>
	<li>Медиапроигрыватель с эквалайзером cava</li>
	<li>Календарь</li>
	<li>Меню питания</li>
	<li>Мини-карта (map)</li>
	<li>Jwindow — адаптивное окно под контент</li>
	<li>Превью и редактор локскрина (не блокирует сеанс)</li>
	<li>Popup громкости и яркости</li>
	<li>Screen picker — утилита скриншотов</li>
	<li>Виджет погоды</li>
	<li>Плагины VW/Facet и Plugin Center; прежние QML-плагины несовместимы</li>
	<li>jes-cli — управление шеллом из терминала</li>
	<li>CoreAura — оверлей с опциональными событиями журнала systemd</li>
	</ul>
	<p>
	Интерфейс рассчитан прежде всего на рабочий стол. FHD и выше были ориентиром оригинала; поведение VW при таком разрешении, на ноутбуках и нескольких экранах зависит от окружения и не проверено для всех конфигураций.<br>
	Проект перешёл с Eww на Quickshell и теперь на VW. Он связан с повседневной работой автора и продолжает развиваться с учётом обратной связи.<br>
  <i>JES ориентирован не на тренды, а на практичность в повседневности и удобство.</i><br>
	</p>
	<h3>-- Поддержка проекта --:</h3>
	Основная поддержка - мотивационная поддержка автора указанием проекта в readme проектов (например, в блок community в wm) или обратный фитбек о проекте, такой, как плагин или совет, да даже простой issue радует автора.<br>
	Вторичная поддержки нету, ибо автор пока не видит смысла в монетизационной поддержке, она появится только если будут запросы на эту поддержку, и не парочку.
	<h3>-- благодарности --:</h3>
	<p>
	Спасибо <b><a href="https://github.com/binarylinuxx/dots">Blxshell</a> и его автору</b> за создание движка <b><a href="https://github.com/binarylinuxx/vw">VW</a></b> и помощь в его освоении.<br>
	Спасибо <b><a href="https://github.com/f026/">f026</a></b> за <a href="https://github.com/f026/activate-linux-plugin">первый плагин</a> для JES.<br>
	Спасибо <b><a href="https://github.com/malbiruk/driftwm">автору DriftWM (malbiruk)</a></b> за помощь с IPC DriftWM, добавлением новых функций в WM для JES и в принципе лояльности к проекту.<br>
  Спасибо <b><a href="https://github.com/frosti-4">frosti-4</a></b> за скрипт для Arch linux.<br>
  Спасибо <b><a href="https://github.com/Gegs8">Gegs8</a></b> за нахождение багов установщика.<br>
	</p>
	<h3>-- Дальнейший вектор --:</h3>
	<p>
	<b>[i]</b> Развитие комьюнити и инфраструктурной части<br>
	c = completed; n = not completed; i = in progress; p = planned.<br>
	</p>
</div>

Посмотреть прошлые задачи, выполненные - [completed.md (eng only)](./completed.md)


> **Для кого *JES*?** 
> - Стационарные ПК с разрешением FHD+ (автор использует UWQHD - 3440x1440 и считает его эталоном для проекта)
> - Пользователи DriftWM или другого Wayland-композитора, готовые проверить доступность нужных Wayland-протоколов и настроить WM-адаптер для тайлинга, рабочих пространств и раскладки.
> - Разработчик WM, которому нужно базовое окружение под wm без месячно работы с waybar, rofi и прочими программами
> - Те, кто ценит производительность и архитектуру выше трендов
> - Нужен приятный и легковесный для цп/озу интерфейс
> 
> Если вы попадаете в эту аудиторию — добро пожаловать. 
> Если нет — возможно, проект не для вас, и это нормально.

## -- ВАЖНО -- :
- Для VW нужен Wayland-композитор и работающий Vulkan. Поведение NVIDIA и других конфигураций не стоит выводить из старых тестов Quickshell.
- Не переносите старые QML-плагины, хоткеи блокировки и автозапуск на VW без проверки. Превью локскрина не блокирует компьютер.
- При проблемах и предложениях открывайте [Issue](https://github.com/ORFLEM/just_enough_shell/issues/new). Помощь с адаптерами и пакетированием приветствуется. Установка находится внизу.

## [структура *JES*](./structure_rus.md)

## -- Что меняется в *JES* --:

Файл: `~/.config/JES/config.toml`.

- `wm / wm_type` — `auto / auto`: адаптер WM; тип auto, workspaces или coordinates.
- `mainRad / barHeight / barOnTop` — `10 / 30 / true`: радиус, высота и положение бара.
- `minibar / minibar-size` — `false / 1920`: центрированный компактный бар и его ширина в логических пикселях (не больше ширины экрана с учётом полей).
- `bar-position`: край экрана (`top`, `bottom`, `left`, `right`). Если не задан, работает старый `barOnTop`. Для вертикали `barHeight` задаёт толщину, а `minibar-size` — длину сверху вниз.
- `jwindow_button = true` добавляет кнопку рядом с обоями. Она открывает тот же Jwindow, что и бинд; позиция окна не меняется. По умолчанию кнопки нет.
- `autoWS / showWS / maxWS` — `false / 5 / 10`: вручную `showWS` от 1 до `maxWS`; в авто видны занятые, активный и один доступный пустой, если есть место. Остальные выезжают при наведении. `maxWS` (1–15) ограничивает слоты, но активный вне диапазона остаётся видимым. Несуществующие слоты Niri и теги выше 9 в ZWWM скрыты. При нехватке места выезжающая часть закрывает соседние блоки, не сдвигая их; тесные часы показывают только часы и минуты.
- `fontSize / fontFamily / iconFamily` — `17 / Mononoki Nerd Font Propo / fontFamily`: текст и иконки.
- `wtw / spacing / margins` — `6 / 3 / 3`: разделение виджетов, расстояние между блоками и вложенные отступы.
- `animation / disableCorners / doNotDisturb` — `1.0 / false / false`: скорость анимаций, скругления экрана, тихий режим.
- `custom_wallpaper_engine / enable_base16` — `false / false`: отключение встроенных обоев; приоритет ручной палитры Base16.
- `theme_mode / remember_ui` — `dark / true`: режим light, dark или auto; запоминание UI.
- `nanoPlayer / nanoPlrSize` — `false / 200`: компактный плеер и его размер.
- `disableCava / cava_type` — `false / stereospec`: эквалайзер; альтернатива widespect.


В новом `config.toml` папки обоев задаются через `[wallpaper-engine].static-dirs` и `video-dirs`. Первый запуск и `jes-cli initConf` создают Config v2 и отдельный `plugins.toml`, не перезаписывая существующие профили. `jes-cli configRef` и `jes-cli configRef plugins` показывают пути к установленным примерам. Для старого профиля `jes-cli editConf wallpaper` по-прежнему открывает `wallpaper.toml`.

Чтобы задать таймзону для JES, укажите `timezone = "Asia/Tomsk"` в существующем блоке `[other]` и выполните `jes-cli reload-daemon`. Пустая строка сохраняет таймзону сеанса. Для выбора другого города, не меняя часы, задайте `JES_WEATHER_CITY` в окружении запуска JES.

## CoreAura

CoreAura рисует индикаторы по краям каждого экрана и не перехватывает мышь. Цвета системных индикаторов адаптируются к краям обоев, если доступны данные палитры.

- **Питание:** вспышка и уголок при полной зарядке, боковые метки при плохом состоянии батареи или ёмкости ниже 60% от проектной, нижняя полоска только при активном профиле `power-saver` в power-profiles-daemon (не в `balanced` и не по сигналу прошивки). Опциональная рамка работает при заряде **выше** 25%, пока батарея не полна.
- **Уведомления:** короткая метка справа на высоте карточки уведомления. По умолчанию выключена; режим «Не беспокоить» её подавляет.
- **Нагрузка и ошибки:** JES сам считывает нагрузку CPU и поддерживаемых GPU. Три вспышки показывают ошибку ядра, две — сбой отслеживаемой службы. События читаются из журнала systemd, если он доступен.
- **Свои метки:** внешний JSON может добавлять штрихи на сторонах или углах экрана. Системные эффекты имеют приоритет.

В `~/.config/JES/config.toml`:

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
errors = true         # ошибки ядра и служб из журнала systemd
kernel_priority_max = 3 # 0–7: максимальный номер приоритета
services = []         # отслеживаемые службы, например ["pipewire", "sshd.service"]
dedup_window_sec = 30 # 0–600 секунд: игнорировать повторы
enableNotifGlif = false
red_over_25 = false
plugin_file = ""  # абсолютный путь или ~/…; пустая строка отключает свои метки
```

Пример файла для `plugin_file`: `{"glyphs":[{"zone":"top-left","length":44,"thickness":4,"color":"accent","layer":"overlay"}]}`. Зоны: `top-left`, `top`, `top-right`, `right`, `bottom-right`, `bottom`, `bottom-left`, `left`. Можно задать `output` (имя монитора) для всего файла или отдельной метки. Размеры в логических пикселях: длина 8–96, толщина 2–12. Слои: `top` и `overlay`. Цвета: `accent`, `accent2`, `font`, `base05`, `base09`, `base10`, `base12`, `base15`. Лимит: 16 меток, 4 КиБ, обычный файл без симлинка.

`jes-cli testCoreAura` проверяет вспышку. Отдельный процесс CoreAura не нужен.

## -- Как выглядит *JES* --:

Spectralium — дизайн-система JES и его собственный генератор палитры. Общая геометрия, ритм отступов и состояния остаются прежними, а обои задают цвет. [Концепция, дизайн и движок](./spectralium_rus.md).

<details>
<summary>Исторические скриншоты Quickshell (не текущий VW)</summary>

### Панель управления
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/1.webp?raw=true)

### Выбор обоев
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/3.webp?raw=true)

### Проигрыватель
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/4.webp?raw=true)
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/5.webp?raw=true)

### Кнопки питания
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/6.webp?raw=true)

### Jwindow
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/7.webp?raw=true)

### popup громкости и звука
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/8.webp?raw=true)

### Лаунчер приложений
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/9.webp?raw=true)

### блокировка экрана
![alt_image](https://github.com/ORFLEM/dots/blob/main/images/10.webp?raw=true)

\* Скриншоты сделаны на [дотфайлах автора](https://github.com/ORFLEM/dots), базовый вариант может отличаться от скриншотов в обоях и шейдере в launcher

</details>

## -- Плагины --:
### Установка

Распакуйте совместимый VW/Facet-плагин в каталог плагинов (по умолчанию `~/.config/JES/plugins/`, настраивается через `[plugins].directory`) и явно включите его в `plugins.toml`, подключённом через `[plugins].config`:

> JES VW загружает API 1.0 и 1.1; в тестовом API 1.2 появились попапы бара, живые строки и событийный OSD. [Что доступно в 1.2](plugin-bar-1.2-draft.md). Старые QML-плагины распаковкой не портируются.

~~~toml
[plugin."Plugin name"]
uuid = "UUID from manifest"
active = true
~~~

Возьмите UUID из манифеста. В Plugin Center отображаются плитки, а вкладки аддонов находятся в Jwindow. Ошибки конфигурации видны в отдельной плашке внизу экрана и через `jes-cli getLog`.

### [Подробная инструкция создания плагинов](./plugins_rus.md)
### [Инструкция создания адаптеров wm](./wm_rus.md)

- [Исторический репозиторий плагинов Quickshell](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/plugin_repo.md)
- [Интеграции VW и адаптеры](./wm_rus.md)

<a id="install-jes"></a>

## -- Установка JES --:

JES нужен Wayland-композитор и Vulkan. Готовые пакеты собираются для `x86_64` (`amd64` в Debian). Откройте [Releases](https://github.com/ORFLEM/just_enough_shell/releases), скачайте **один** подходящий бинарный файл из Assets и выполняйте команды в каталоге с ним. Если в Assets есть только `Source code`, у этого тега нет готовых пакетов: используйте [сборку из исходников](../packaging/README.md#build-and-stage-the-same-payload-locally) или Nix.

### NixOS

Добавьте input `jes`, передайте `jes` в аргументы `outputs` и подключите модуль в списке `modules` вашего `nixosSystem`:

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

Модуль добавляет `jes-cli` и остальные бинарники в PATH. Он не включает автозапуск, не копирует конфиги и не меняет блокировку экрана. Если нужен только пакет, вместо модуля подключите `nixpkgs.overlays = [ jes.overlays.default ];` и добавьте `pkgs.jes-shell` в `environment.systemPackages`.

Из каталога вашего системного flake примените конфигурацию (`HOST` замените на имя из `nixosConfigurations`):

```sh
sudo nixos-rebuild switch --flake .#HOST
```

### Nix на другом Linux

С установленным Nix и включёнными flakes можно поставить JES в профиль пользователя. Старый Nix использует `nix profile install` вместо `nix profile add`. Для запуска хосту всё равно нужны рабочие Wayland и Vulkan.

```sh
nix profile add 'github:ORFLEM/just_enough_shell#jes-shell'
```

### Arch Linux

Скачайте архив `.pkg.tar.zst` для Arch, не `-debug`.

```sh
sudo pacman -U ./jes-shell-*.pkg.tar.zst
```

### Fedora

Скачайте бинарный `.rpm` для вашей версии Fedora, не пакет исходников `.src.rpm`.

```sh
sudo dnf install ./jes-shell-*.x86_64.rpm
```

### ALT Linux (Sisyphus)

Скачайте `.x86_64.rpm` с ревизией `altN`. CI собирает на Sisyphus; для стабильных веток совместимость не гарантируется.

```sh
sudo apt-get install ./jes-shell-*alt*.x86_64.rpm
```

### Debian sid

Скачайте `.deb` с архитектурой `amd64`. Пакет CI собран на sid; для Debian stable собирайте в окружении своей версии через [рецепт Debian](../packaging/README.md#build-and-stage-the-same-payload-locally).

```sh
sudo apt install ./jes-shell_*_amd64.deb
```

### Ubuntu

Отдельного бинарника для Ubuntu нет. Не ставьте `.deb` от Debian sid. Соберите `.deb` в окружении своей версии Ubuntu по [рецепту Debian/Ubuntu](../packaging/README.md#build-and-stage-the-same-payload-locally) с совместимым SDK VW/Facet, а затем установите полученный файл. Если в вашей версии не хватает зависимостей для сборки, используйте Nix.

```sh
sudo apt install ./jes-shell_*_amd64.deb
```

### Void Linux (glibc)

Скачайте `jes-shell` в формате `.xbps` для `x86_64` glibc (не musl). Создайте локальный индекс пакета и установите из него:

```sh
xbps-rindex -a ./jes-shell-*.x86_64.xbps
sudo xbps-install -R "$PWD" jes-shell
```

### Первый запуск

Выполните из терминала вашей Wayland-сессии от обычного пользователя. Установка сама не добавляет автозапуск, а `initConf` не перезаписывает существующий конфиг. Перед запуском остановите предыдущий экземпляр JES, если он ещё запущен.

```sh
jes-cli --version
jes-cli initConf
jes-cli start-daemon --log
jes-cli ping
```

### Тестовая сборка Nix без установки

Для тестовой сборки без установки остановите предыдущий JES штатным способом из целевой Wayland-сессии. Для отката остановите тестовую сборку и верните прежний способ запуска.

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

**Зависимости:** C++23, CMake 3.25+, Ninja, VW/Facet, nlohmann/json, toml++, shaderc, pkg-config и makeWrapper. В flake также указаны Cava и sdbus-cpp. Для обоев нужен FFmpeg, для шейдеров — `glslc`. Cava, звуковые инструменты, программы захвата и яркости нужны соответствующим интеграциям, а не для расчёта нативной палитры.

**Один список сборки.** Правила CMake используются Nix и рецептами Arch, Fedora, ALT, Debian/Ubuntu и Void. Все устанавливают один набор файлов; обвязка зависимостей различается.

## -- Соседние проекты --:
- [blxshell](https://github.com/binarylinuxx/dots/tree/main) - оболочка от [binarylinuxx](https://github.com/binarylinuxx)

## -- Лицензия --:

Конфигурации и код JES распространяются по лицензии [BSD 3-Clause](../LICENSE). Сохраняйте требуемые уведомления при распространении; не используйте имя автора или участников для продвижения производных продуктов без разрешения.

##### Created by [\_ORFLEM\_](https://github.com/ORFLEM)

## Динамические иконки

[Dycon](./dycon-mvp.md) рисует системные иконки JES в VW. У часов, плеера, громкости и питания есть короткие переходы без внешнего рендерера и браузера. Плагины на Facet могут использовать эти значки через [JES.dycon](dycon-api.md).

При смене `bar-position` открытые попапы прячутся, старый и новый бары
двигаются одновременно, затем попапы появляются у нового края.
`animation = 0` переключает положение без переезда. Часы и громкость
не держат запас под самую длинную подпись. Громкость прокручивается
над своим модулем, но клик по нему не открывает системную панель.

[Правила Spectralium](./spectralium-guidelines-ru.md) · [API JES.dycon](./dycon-api.md) · [Что сделано](./completed.md).
