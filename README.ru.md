# Music Now Playing — плагин OBS (VK Музыка, Яндекс Музыка, Spotify)

[English](README.md) | **Русский**

Показывает зрителям обложку, исполнителя и название трека, который сейчас играет, и даёт вам
в OBS док-панель управления: выбор источника и ⏮ ⏯ ⏭.

Трек плагин берёт из медиаэлементов Windows (System Media Transport Controls): туда публикуют музыку
браузеры (Chrome, Edge, Firefox — VK Музыка, Яндекс Музыка, Spotify в любой вкладке) и приложения
Spotify / Яндекс Музыка. В браузер ничего ставить не нужно.

```
браузер / Spotify / Яндекс Музыка ──► медиаэлементы Windows ──► плагин в OBS
                    ▲                                              │
                    └──────────── ⏮ ⏯ ⏭ ◄── док-панель «Музыка» ◄───┤ (видите только вы)
                                                                   └──► источник «Музыка: сейчас играет» (видят зрители)
```

Плагин поднимает маленький локальный сервер внутри OBS только для чтения (страница оверлея,
трек, обложка). Он слушает `127.0.0.1`, снаружи недоступен, команд не принимает, а сайты в браузере
не могут читать его данные. Подробно — в [SECURITY.ru.md](SECURITY.ru.md).

## Внешний вид

В свойствах источника «Музыка: сейчас играет»:
- **Тема:** «Классика», «Северные викинги», «Лес», «Эльфийская», «Стекло», «Корпоративная»,
  «Полиция», «Ретровейв». У каждой есть подробный вариант со знаком «+» («Классика+», «Северные викинги+»…):
  у викингов — доски, плетение, руны, щит с секирами; у полиции — мигалка и жетон; у ретровейва — солнце,
  горы и бегущая сетка; у остальных — свои орнаменты и анимация. Темы — это CSS и нарисованные в коде SVG
  в `data/web/overlay.html`, без сторонних шрифтов и картинок.
- **Форма:** прямоугольник, квадрат (обложка на весь фон) или круг (обложка в круге, прогресс кольцом, текст под ним).
- **Чёткость 3×:** страница всегда рисуется втрое крупнее и уменьшается обратно,
  поэтому не мылится при увеличении источника.
- **Непрозрачность фона** 0–100 %: текст и обложка остаются непрозрачными.
- **Свои цвета** (акцент, фон, текст) вместо цветов темы.
- **Цвет** классической темы из палитры: список с цветными плитками в свойствах источника.
- **Свои скины:** `.css` файлы в папке скинов сами появляются в списке «Тема», `overlay.html` менять не нужно.
  См. [docs/SKINS.ru.md](docs/SKINS.ru.md), шаблон `data/skins/_template.css` и пример `data/skins/neon.css`.
- **Картинка фона**: PNG, JPEG, GIF, WebP или BMP до 10 МБ; её можно убрать кнопкой, уложить
  (заполнить, вписать, растянуть, плиткой), сдвинуть и увеличить. Плагин читает только выбранный файл
  и отдаёт его оверлею из памяти по `/background?id=…`; путей к файлам сервер не принимает.

## Установка

Скачайте архив на странице [Releases](https://github.com/iTemik/obs-vk-music/releases) (или соберите сам, см. «Сборка»).
В каждом архиве инструкции `obs-vk-music-INSTALL-ru.txt` (по-русски) и `obs-vk-music-INSTALL.txt` (по-английски).

| Архив | OBS | Куда распаковать |
|---|---|---|
| `obs-vk-music-<версия>-windows-x64.zip` | 33 и новее | `C:\ProgramData\obs-studio\plugins` (портативный OBS: папка `plugins` в его папке) |
| `obs-vk-music-<версия>-windows-x64-legacy.zip` | 30–32 | `C:\Program Files\obs-studio` (портативный OBS: его папка) |

С OBS 33 плагины из `C:\Program Files\obs-studio\obs-plugins` считаются устаревшими: они ещё работают,
но в менеджере плагинов помечены «Legacy», а с OBS 34 загружаться не будут
([obsproject.com/kb/legacy-plugin-locations](https://obsproject.com/kb/legacy-plugin-locations)).
Новая раскладка: `plugins\obs-vk-music\obs-vk-music.dll` и `plugins\obs-vk-music\data\…`.

Инструкции: [`packaging/INSTALL.ru.txt`](packaging/INSTALL.ru.txt) (OBS 33+) и
[`packaging/INSTALL-legacy.ru.txt`](packaging/INSTALL-legacy.ru.txt) (OBS 30–32).

## Как это работает

- `src/smtc.cpp` раз в секунду читает сессии `GlobalSystemMediaTransportControlsSessionManager`
  (C++/WinRT): название, исполнитель, альбом, обложка, статус, позиция. Каждая сессия — отдельный
  плеер с id `sys:<AppUserModelId>`; кнопки панели выполняются через `TryPlay/Pause/SkipNext…`.
- «Источник» в панели: «Авто» (играющий плеер; из нескольких — запущенный последним)
  или конкретное приложение. Кнопка «Скрыть…» убирает отмеченные приложения из «Авто»
  (например, браузер с YouTube). Выбор и список скрытых хранятся в `settings.json` в папке настроек плагина.
- Браузер отдаёт Windows одну вкладку с медиа, поэтому YouTube и музыку лучше держать в разных браузерах.
- Источник — это обёртка над встроенным Browser Source OBS, показывающая страницу
  `http://127.0.0.1:8765/overlay`. Внешний вид меняется в `data/web/overlay.html`.

## Сборка

### Windows: сборка и архив для установки

Нужны Visual Studio 2022 («Разработка классических приложений на C++» + Windows 11 SDK) и CMake 3.28+.
При первой настройке CMake сам скачает исходники OBS, obs-deps и Qt6.

```
cmake --preset windows-x64
cmake --build --preset windows-x64-package
```

Получатся два архива в `release/` (см. «Установка»): `obs-vk-music-<версия>-windows-x64.zip`
для OBS 33+ и `obs-vk-music-<версия>-windows-x64-legacy.zip` для OBS 30–32. Второй собирает CPack
по правилам установки, первый — `packaging/make-packages.cmake` из тех же файлов. В VS Code (CMake Tools) выберите build preset «Windows x64: package».

Установить сразу в OBS, без архива, в старой раскладке (OBS закрыт, консоль от имени администратора; для OBS 33+ лучше архив):

```
cmake --install build_x64 --config RelWithDebInfo --prefix "C:/Program Files/obs-studio"
```

### Тесты

Логика без OBS (`src/core`: состояние плееров, JSON, HTTP-сервер) и страница оверлея покрыты тестами.
Нужны только CMake и компилятор C++17 (Node.js — для тестов страницы):

```
cmake -S tests -B build-tests
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

Как предлагать изменения — [CONTRIBUTING.ru.md](CONTRIBUTING.ru.md). Итоги ревью перед публикацией —
[docs/REVIEW-2026-11.md](docs/REVIEW-2026-11.md), настройки репозитория — [docs/MAINTAINING.ru.md](docs/MAINTAINING.ru.md).

### CI

Проект основан на [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate).
Сборка для Windows / macOS / Ubuntu, тесты (Linux с ASan/UBSan, Windows MSVC), проверка
форматирования и CodeQL идут в GitHub Actions на каждый pull request и push в `main`;
тег вида `0.1.0` создаёт черновик релиза с `SHA256SUMS.txt` и аттестацией происхождения.

Локально на Ubuntu: `sudo apt install libobs-dev qt6-base-dev cmake ninja-build`, затем
`cmake -S . -B build && cmake --build build`.

HTTP-сервер: [cpp-httplib](https://github.com/yhirose/cpp-httplib) (MIT), лежит в `deps/httplib`
(версия и SHA-256 — в `deps/httplib/README.md`).

## Лицензия

Плагин бесплатный и свободный: [GNU GPL версии 2 или новее](LICENSE), как и сам OBS Studio.
Пользоваться им может кто угодно и где угодно, в том числе на платных и коммерческих стримах,
без ограничений и без отчислений. Менять код и распространять свои версии тоже можно; условие одно:
если вы распространяете изменённую версию, откройте её исходный код под той же лицензией.

Сторонние компоненты и их лицензии — [THIRD-PARTY-NOTICES.ru.md](THIRD-PARTY-NOTICES.ru.md).
«VK», «Яндекс Музыка», «Spotify» и «OBS» — товарные знаки их владельцев; проект с ними не связан.
