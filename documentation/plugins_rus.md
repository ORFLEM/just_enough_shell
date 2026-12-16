# Инструкция по созданию плагинов

Для новых плагинов используйте **Plugin API 1.1.0**: живые виджеты бара и открытие вкладки своего плагина. Плагины **1.0.0** по-прежнему загружаются; ABI воркера Jwindow не изменился. [Живой бар 1.1](plugin-bar-1.1.md) · [Граница ядра и плагина](plugin-api-architecture.md).

[Черновик API 1.2](plugin-bar-1.2-draft.md) экспериментальный и не нужен плагинам 1.1.

## Правило № 1
- Плагин **всегда** должен лежать в отдельной папке.

## Правило № 2
- Плагин **не должен** потреблять много ресурсов. Долгоживущая подписка на события лучше частых запусков подпроцессов.

## Правило № 3
- Имена файлов отражают назначение; в инструкции указывайте, какие файлы нужны. Представление Facet рисует содержимое своего слота, а не создаёт второе окно.

## Правило № 4
- Внутри плагина используйте относительные пути. Исходники Facet должны быть обычными файлами `.facet` в той же папке, что и манифест, без симлинков.

## Создание, сборка и разборка плагина

1. Запустите `jes-cli initPlugin about-tile` для нативной заготовки или создайте `~/.config/JES/plugins/about-tile/` и запишите три файла ниже. Текущая dev-сборка создаёт заготовку API 1.2.0; для 1.1.0 поставьте `"api_version": "1.1.0"` во всех сгенерированных манифестах и не используйте возможности 1.2.
2. Зарегистрируйте папку в `plugins.toml`, как показано в разделе регистрации. Центр открывается командой `jes-cli togglePlugin`.
3. Упакуйте проверенную папку командой `jes-cli makePlugin about-tile`. В каталоге плагинов появится обычный ZIP `about-tile.jes.pb`, с файлами в корне архива.
4. Чтобы установить доверенный архив, положите его в каталог плагинов, запустите `jes-cli debuildPlugin about-tile.jes.pb` и активируйте распакованную папку. Если целевая папка уже есть, команда извлечёт файлы отдельно; проверьте результат перед заменой.

Упаковка не компилирует Facet. VW загружает распакованные папки, а не ZIP напрямую. Распаковка старого QML-архива не портирует плагин.

Команда `jes-cli getPlugin [--json]` показывает отдельный реестр по `manifest.json`, который, например, создаёт `initPlugin`. Папку только с `center.plugin.json` или `addon.plugin.json` VW читает напрямую; её может не быть в списке. Проверяйте соответствующий слот и журнал JES.

## Визуальная составляющая

Используйте роли JES (`bg1`, `bg2`, `font`, `accent` и т. д.) вместо жёстких цветов Light/Dark. Импорт рантайма предоставляет `Rectangle`, `Text`, `Button` и `Clip`. Для интерактивных элементов задавайте стабильный тег и учитывайте переданные ширину, высоту, отступы, промежутки и шрифт. [Бар](../src/bar/hbar.facet) служит визуальным эталоном; свойства компонентов перечислены в [мосте рантайма](../src/jes_lib/runtime_spectralium.hpp).

[Гайдлайн Spectralium](spectralium-guidelines-ru.md) · [Справочник JES.dycon](dycon-api.md) · [Рабочий плагин с иконками](../examples/dycon-preview).

`JES.dycon` можно импортировать в Facet-плитках Plugin Center и вкладках Jwindow. Он только рисует значки и не даёт новых разрешений. Для старого билда может понадобиться обновление.

Сохраните пример как `entry.facet` в `about-tile/`:

```facet
let [ JES.spectralium as S ] in
view Panel(width,height,pad,gap,font) {
  S.Rectangle(width: width, height: height, color: "bg2") {
    S.Button(tag: "about", label: "About System", width: width,
             height: 24, on_click: openTab("about"))
  }
}
```

## Передача данных в интерфейс
- Плитка центра получает `system.cpu`, `system.memory` и `system.uptime`. В `palette` у каждой записи есть `role`, `name`, `hex`, `column` и `row`; `copied` ненадолго показывает скопированный цвет.
- Facet-рантайм не является shell. В представлении нет QML `JsonListen`, `JsonPoll`, произвольного запуска команд или сырого IPC композитора. Для дополнительной логики используйте адаптер оболочки или явно разрешённый нативный модуль.

## Библиотеки и доступные параметры JES
- `projectId` — имя проекта-хоста только для чтения, с учётом регистра. JES передаёт `"Just Enough Shell"` в Facet-плитки Центра и вкладки Jwindow. Это не UUID плагина, не разрешение и не параметр TOML.
- Хост вызывает `view Panel(width,height,pad,gap,font)` с пятью числовыми параметрами (имя представления задаёт манифест).
- В `settings` попадают только ключи из `required_settings`. Пользовательский TOML имеет приоритет над значениями по умолчанию из `settings` манифеста. Ключи из `secret_settings` и имена, похожие на секреты, не передаются. Ключ с точкой читается целиком, например `settings["nested.display"]`. Используйте несекретные строки, числа, булевы значения и короткие массивы.
- В центре `openTab()` и `copyColor()` требуют разрешений `jwindow.open` и `clipboard.palette` соответственно и срабатывают только при клике. Примеры: `openTab("about")`, `openTab("lock")` и `openTab("addon:about-tile")` (последний требует соответствующей вкладки). `copyColor("accent")` копирует роль активной палитры, не произвольный текст. Эти функции относятся к плиткам центра.

## Регистрация плагина и манифест плиток

> **API плагинов v1.0.0 полностью несовместим со всеми предыдущими версиями API.** Портируйте манифест и замените QML-представление на Facet. Одна лишь смена номера или переупаковка старый плагин не запустит.

Сохраните рабочий **`center.plugin.json`** рядом с `entry.facet`:

```json
{
  "api_version": "1.1.0",
  "api": 1,
  "name": "about-tile",
  "uuid": "f272a1fd-d0a9-4faa-9aae-125be79ad952",
  "enabled": true,
  "permissions": [
    "jwindow.open"
  ],
  "tiles": [
    {
      "id": "about",
      "title": "About System",
      "source": "entry.facet",
      "view": "Panel",
      "colSpan": 1,
      "rowSpan": 1
    }
  ]
}
```

`api_version` — строка версии API плагинов JES, целое `api` — версия схемы нативного манифеста. В новых манифестах указывайте оба. `enabled` — булево значение, `permissions` — массив строк, `tiles` — массив объектов.

Сохраните этот файл как **`manifest.json`** в корне папки плагина. Упаковщик читает постоянный UUID из этого файла.

```json
{
  "api_version": "1.1.0",
  "plugin_version": "1.0",
  "name": "about-tile",
  "uuid": "f272a1fd-d0a9-4faa-9aae-125be79ad952",
  "api_request": [],
  "main_source": "entry.facet"
}
```

Используйте один постоянный UUID в манифестах и в TOML. Заголовок таблицы задаёт читаемое имя; отдельный ключ `name` не нужен. В `~/.config/JES/config.toml` укажите:

```toml
[plugins]
config = "plugins.toml"
name-fallback = false
```

В `~/.config/JES/plugins.toml` добавьте:

```toml
[plugin."About Tile"]
uuid = "f272a1fd-d0a9-4faa-9aae-125be79ad952"
active = true
```

`name-fallback = false` требует совпадения UUID. Включайте его только для старых манифестов без UUID. `active = false` отзывает доступ. Если файл из `[plugins].config` пропал или сломан, JES не берёт старые разрешения из основного конфига. За загрузку папок и корневой каталог отвечают `[plugins].enable-folders` и `[plugins].directory`.

## Подключение плагина к JES
Для лаунчера и других слотов используйте **`addon.plugin.json`**, а не манифест плиток. Секции `launcher`, `osd`, `jwindow` и `bar` можно комбинировать. Пример ниже показывает первые три. Для вкладки нужен файл `jwindow.facet` ниже.

```json
{
  "api_version": "1.1.0",
  "api": 1,
  "name": "about-tile",
  "uuid": "f272a1fd-d0a9-4faa-9aae-125be79ad952",
  "enabled": true,
  "launcher": {
    "title": "JES",
    "placeholder": "Search GitHub…",
    "icon": "★",
    "search_url": "https://github.com/search?q={query}",
    "rows": [
      {
        "label": "JES on GitHub",
        "url": "https://github.com/ORFLEM/just_enough_shell"
      }
    ]
  },
  "osd": {
    "feeds": [
      {
        "id": "demo",
        "type": "text",
        "interval_seconds": 5,
        "samples": [
          {
            "text": "JES add-on active"
          }
        ]
      }
    ]
  },
  "jwindow": {
    "title": "Hello",
    "source": "jwindow.facet",
    "view": "Panel"
  }
}
```

В `rows` передаются `label` и `url`; `icon` — необязательный символ. В `search_url` допустима одна подстановка `{query}` вне имени хоста; JES кодирует запрос. Разрешены URL HTTPS, они открываются только по действию пользователя. Старый интерфейс команд `exec` / `$id` здесь не работает.

## Подключение к центру плагинов JES
Сетка **3 столбца × 7 строк**. У плитки уникальный строковый `id`, `title`, относительное имя файла `source` и имя представления `view`. `colSpan` и `rowSpan` — целые числа в границах сетки, необязательный целый `order` задаёт сортировку. Отрисовка и ввод ограничены границами плитки; плитка не может настроить поверхность хоста.

## Живой виджет бара
Для живого бара запросите `bar` в публичном `manifest.json`, объявите виджет в `addon.plugin.json → bar.widgets` и активируйте тот же UUID в TOML. На 1.1 доступны `text/icon/visible` из снимка и переход в свою вкладку Jwindow. [Формат и рабочий пример](plugin-bar-1.1.md).

## Подключение к OSD JES
Пример `osd.feeds` выше показывает заранее заданные данные, а не поток из команды. Для включения добавьте `osd = true` в ту же таблицу `[plugin."About Tile"]`. `id` уникален внутри дополнения; `type` — `text` или `percent`. Для `text` нужен `text`, для `percent` — `value` (целое 0–100) и `sign`. `interval_seconds` — целое от 2 до 300. Поле `command` не исполняется.

## Подключение к Jwindow JES
Сохраните этот код как `jwindow.facet` рядом с `addon.plugin.json`:

```facet
let [ JES.spectralium as S ] in
view Panel(width,height,pad,gap,font) {
  S.Rectangle(width: width, height: height, color: "bg2") {
    S.Text(text: "Hello from Facet", size: font, color: "font")
  }
}
```

Для новых нативных вкладок используйте [отдельный процесс](jwindow-native-worker.md). Старый ABI больше не запускается: перенесите модуль на SDK worker.

## Подключение других WM в JES
Используйте [профиль адаптера WM](./wm_rus.md): `wm_connect` подключается отдельным манифестом через реестр, а не заменяет Facet-бар.

## Расширение API JES
Подключайте поддерживаемые слоты и действия из этой инструкции или предлагайте новую интеграцию в ядро. Общего `api_extending` и API QML-кеша в Facet нет. При переносе оставьте переносимые ресурсы, перепишите представления и сопоставьте действия с доступными слотами. Назначение старых частей описано в [полной инструкции Quickshell](https://github.com/ORFLEM/just_enough_shell/blob/old-quickshell-jes/documentation/plugins_rus.md).
