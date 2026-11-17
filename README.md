# Music Now Playing — плагин OBS (VK Музыка, Яндекс Музыка, Spotify)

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
не могут читать его данные. Подробно — в [SECURITY.md](SECURITY.md).

## Внешний вид

В свойствах источника «Музыка: сейчас играет»:
- **Скин:** классический, «Северные викинги», «Европейский лес», «Эльфийский (фэнтези)», «Стекло»,
  «Корпоративная классика». Скины — это CSS и нарисованные в коде SVG в `data/web/overlay.html`,
  без сторонних шрифтов и картинок.
- **Форма:** прямоугольник, квадрат (обложка на весь фон) или круг (обложка в круге, прогресс кольцом, текст под ним).
- **Детализация:** простая или подробная (у викингов — руны, Один, вороны, Мьёльнир; у остальных — свои орнаменты и анимация).
- **Непрозрачность фона** 0–100 %: текст и обложка остаются непрозрачными.
- **Свои цвета** (акцент, фон, текст) вместо цветов скина.
- **Картинка фона**: PNG, JPEG, GIF, WebP или BMP до 10 МБ. Плагин читает только выбранный файл
  и отдаёт его оверлею из памяти по `/background?id=…`; путей к файлам сервер не принимает.

## Установка

Полная инструкция на русском: [`packaging/INSTALL.txt`](packaging/INSTALL.txt).
Этот же файл кладётся в архив `release/obs-vk-music-<версия>-windows-x64.zip` при сборке `package`.

Коротко:
1. Закройте OBS и скопируйте всё содержимое архива (папки `obs-plugins` и `data`) в папку OBS,
   обычно `C:\Program Files\obs-studio`. Архив повторяет её структуру.
2. Источники → `+` → «Музыка: сейчас играет», меню «Док-панели → Музыка». Включите музыку.

## Как это работает

- `src/smtc.cpp` раз в секунду читает сессии `GlobalSystemMediaTransportControlsSessionManager`
  (C++/WinRT): название, исполнитель, альбом, обложка, статус, позиция. Каждая сессия — отдельный
  плеер с id `sys:<AppUserModelId>`; кнопки панели выполняются через `TryPlay/Pause/SkipNext…`.
- «Источник» в панели: «Авто» (играющий плеер; из нескольких — запущенный последним)
  или конкретное приложение. Выбор хранится в `settings.json` в папке настроек плагина.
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

Получится `release/obs-vk-music-<версия>-windows-x64.zip`: внутри `obs-plugins\64bit\obs-vk-music.dll`, `data\obs-plugins\obs-vk-music\` и `obs-vk-music-INSTALL.txt`
с короткой инструкцией. В VS Code (CMake Tools) выберите build preset «Windows x64: package».

Установить сразу в OBS, без архива (OBS закрыт, консоль от имени администратора):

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

Как предлагать изменения — [CONTRIBUTING.md](CONTRIBUTING.md). Итоги ревью перед публикацией —
[docs/REVIEW-2026-11.md](docs/REVIEW-2026-11.md), настройки репозитория — [docs/MAINTAINING.md](docs/MAINTAINING.md).

### CI

Проект основан на [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate).
Сборка для Windows / macOS / Ubuntu, тесты (Linux с ASan/UBSan, Windows MSVC), проверка
форматирования и CodeQL идут в GitHub Actions на каждый pull request и push в `main`;
тег вида `0.1.0` создаёт черновик релиза с `SHA256SUMS.txt` и аттестацией происхождения.

Локально на Ubuntu: `sudo apt install libobs-dev qt6-base-dev cmake ninja-build`, затем
`cmake -S . -B build && cmake --build build`.

HTTP-сервер: [cpp-httplib](https://github.com/yhirose/cpp-httplib) (MIT), лежит в `deps/httplib`
(версия и SHA-256 — в `deps/httplib/README.md`).
