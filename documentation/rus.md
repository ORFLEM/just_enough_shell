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
	JES обновляется по rolling release. <b>v1.0 beta</b> — версия движка Spectralium, а не оболочки. Рабочая ветка VW не использует Quickshell для основного процесса. Старый проект сохранён на <a href="https://github.com/ORFLEM/just_enough_shell/tree/old-quickshell-jes">old-quickshell-jes</a>.<br>
	<b>История Quickshell.</b> Автор замерял 1–2% ЦП в простое на Ryzen 7 5700X и Ryzen 5 3600 и ~450 МБ ОЗУ. Это старые наблюдения, не показатели VW; прежние предупреждения о NVIDIA также не заменяют тесты VW на конкретном драйвере.<br>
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

Файл: `~/.config/JES/config.toml` ([settings]).

- `wm / wm_type` — `auto / auto`: адаптер WM; тип auto, workspaces или coordinates.
- `mainRad / barHeight / barOnTop` — `10 / 30 / true`: радиус, высота и положение бара.
- `minibar / minibar-size` — `false / 1920`: центрированный компактный бар и его ширина в логических пикселях (не больше ширины экрана с учётом полей).
- `bar-position`: край экрана (`top`, `bottom`, `left`, `right`). Если не задан, работает старый `barOnTop`. Для вертикали `barHeight` задаёт толщину, а `minibar-size` — длину сверху вниз.
- `autoWS / showWS / maxWS` — `false / 5 / 10`: вручную `showWS` от 1 до `maxWS`; в авто видны занятые, активный и один доступный пустой, если есть место. Остальные выезжают при наведении. `maxWS` (1–15) ограничивает слоты, но активный вне диапазона остаётся видимым. Несуществующие слоты Niri и теги выше 9 в ZWWM скрыты. При нехватке места выезжающая часть закрывает соседние блоки, не сдвигая их; тесные часы показывают только часы и минуты.
- `fontSize / fontFamily / iconFamily` — `17 / Mononoki Nerd Font Propo / fontFamily`: текст и иконки.
- `wtw / spacing / margins` — `6 / 3 / 3`: разделение виджетов, расстояние между блоками и вложенные отступы.
- `animation / disableCorners / doNotDisturb` — `1.0 / false / false`: скорость анимаций, скругления экрана, тихий режим.
- `custom_wallpaper_engine / enable_base16` — `false / false`: отключение встроенных обоев; приоритет ручной палитры Base16.
- `theme_mode / remember_ui` — `dark / true`: режим light, dark или auto; запоминание UI.
- `nanoPlayer / nanoPlrSize` — `false / 200`: компактный плеер и его размер.
- `disableCava / cava_type` — `false / stereospec`: эквалайзер; альтернатива widespect.
- `user_matugen` — `false`: отдельный запуск Matugen для приложений.


В `wallpaper.toml` задаются корневые `image_dirs` и `video_dirs` в `[dirs]` и `[state].theme_engine` (`matugen` по умолчанию, `spectralium` — штатная альтернатива). `templates.toml` включает [внешние шаблоны](./spectralium_rus.md#templates). При первом `jes-cli start-daemon` или `jes-cli initConf` создаются недостающие файлы. `jes-cli editConf` открывает основные настройки, `jes-cli editConf wallpaper` — папки обоев. Редактор выбирается по `$VISUAL` / `$EDITOR` или из установленных редакторов.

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

Распакуйте совместимый VW/Facet-плагин в каталог плагинов (по умолчанию `~/.config/JES/plugins/`, настраивается через `[settings].directory`) и явно включите его:

> **Важно:** JES Plugin API `v1.0.0` полностью несовместим со всеми предыдущими версиями API. `.jes.pb` остаётся форматом архива; распаковка не переносит QML-плагин на Facet.

~~~toml
[[plugin]]
name = "plugin name"
# uuid = "UUID from manifest"
active = true
~~~

Используйте идентификатор из манифеста. Старые QML-плагины не исполняются VW. В Plugin Center нет плагинов, пока вы их не зарегистрируете.

### [Подробная инструкция создания плагинов](./plugins_rus.md)
### [Инструкция создания адаптеров wm](./wm_rus.md)

- [Исторический репозиторий плагинов Quickshell](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/plugin_repo.md)
- [Интеграции VW и адаптеры](./wm_rus.md)

## -- Установка JES --:

### NixOS и Nix · VW

Текущий flake собирает JES на VW для `x86_64-linux`. Нужны Wayland-композитор и Vulkan. Чтобы установить JES в систему, добавьте его input и подключите модуль в списке `modules` вашего `nixosSystem`:

```nix
inputs.jes.url = "github:ORFLEM/just_enough_shell";

# nixosSystem.modules
modules = [
  ./configuration.nix
  jes.nixosModules.default
  { programs.jes.enable = true; }
];
```

Модуль добавляет `jes-cli` и остальные бинарники в PATH. Он не включает автозапуск, не копирует конфиги и не меняет блокировку экрана. Если нужен только пакет, вместо модуля подключите `nixpkgs.overlays = [ jes.overlays.default ];` и добавьте `pkgs.jes-shell` в `environment.systemPackages`.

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

**Зависимости:** C++23, CMake 3.25+, Go 1.25.2+, Ninja, VW/Facet, nlohmann/json, toml++, shaderc, pkg-config и makeWrapper. В flake также указаны Cava и sdbus-cpp. Для обоев нужен FFmpeg, для шейдеров — `glslc`. Matugen, Cava, звуковые инструменты, программы захвата и яркости нужны соответствующим интеграциям, а не для расчёта нативной палитры.

**Один список сборки.** Правила CMake используются Nix и рецептами Arch, Fedora, ALT и Debian/Ubuntu. Все устанавливают один набор файлов; обвязка зависимостей различается. См. [упаковку](../packaging/README.md).

> Историческая установка: Arch, Fedora, ALT, Debian/Ubuntu и прежний модуль NixOS относятся к Quickshell. Не применяйте их к VW. Оригинальные команды, ручная установка и ссылки на пакеты сохранены в [архивной инструкции](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/rus.md).

### Архив установки Quickshell

> Не применяйте эти инструкции к VW.

- [NixOS](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/rus.md#nixos)
- [Fedora](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/rus.md#fedora)
- [ALT Linux](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/rus.md#alt-linux)
- [Debian / Ubuntu](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/rus.md#debian--ubuntu)
- [Arch Linux](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/rus.md#arch-linux)
- [Ручная установка на Arch](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/rus.md#ручная-установка-на-arch-резервный-вариант)
- [После установки (кроме NixOS)](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/rus.md#после-установки-все-дистрибутивы-кроме-nixos)

<details>
<summary>Архив установки Quickshell: исходные команды и пакеты</summary>

> Только для `old-quickshell-jes`. Для VW используйте секцию выше.

### NixOS
- в `flake` укажите следующее:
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
- пересобeрите flake
- в `configuration.nix` укажите
```nix
programs.jes = {
  enable = true;
  # autoStart = true;  # default - false
};
```
- пересоберите NixOS

### Fedora
Готовые RPM (и SRPM) публикуются в [GitHub Releases](https://github.com/ORFLEM/just_enough_shell/releases) для каждого тега.
Сборка из исходников: `packaging/fedora/jes.spec`.

### ALT Linux
Готовые RPM (и SRPM) публикуются в [GitHub Releases](https://github.com/ORFLEM/just_enough_shell/releases) для каждого тега с пометкой alt1.
Сборка из исходников: `packaging/alt/jes-shell.spec`.

### Debian / Ubuntu
Готовый `.deb` публикуется в [GitHub Releases](https://github.com/ORFLEM/just_enough_shell/releases) для каждого тега.

### После установки (все дистрибутивы, кроме NixOS)
- запуск: `jes-cli start-daemon`
- автозапуск: `systemctl --user enable --now jes`

### Arch Linux
```bash
git clone --branch old-quickshell-jes https://github.com/ORFLEM/just_enough_shell.git
cd just_enough_shell/packaging/arch
makepkg -si
```

### Ручная установка на Arch (резервный вариант)
```
1. Установите Arch Linux (для простоты советую EndeavourOS)
2. Установите yay или paru (yay: git clone https://aur.archlinux.org/yay.git && cd yay && makepkg -si)
3. Установите официальный софт (sudo pacman -Syu && pacman -S $(cat ./installer/arch_official.txt))
4. Установите юзер софт (yay -S $(cat ./installer/arch_aur.txt))
5. Склонируете .local, .config в соответствующие папки
6. из for-quickshell собирите весь go софт, посмотреть что куда можно в flake.nix
```

</details>

## -- Соседние проекты --:
- [blxshell](https://github.com/binarylinuxx/dots/tree/main) - dots like desktop shell от автора ZWWM

## -- Лицензия --:

Конфигурации и код JES распространяются по лицензии [BSD 3-Clause](../LICENSE). Сохраняйте требуемые уведомления при распространении; не используйте имя автора или участников для продвижения производных продуктов без разрешения.

##### Created by [\_ORFLEM\_](https://github.com/ORFLEM)
