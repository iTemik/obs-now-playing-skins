# Сторонние компоненты

[English](THIRD-PARTY-NOTICES.md) | **Русский**

obs-vk-music распространяется по лицензии GNU General Public License версии 2 или (на ваш выбор)
любой более поздней версии ([LICENSE](LICENSE)). Плагин использует или собирается с такими сторонними компонентами.

| Компонент | Как используется | Лицензия |
|---|---|---|
| [cpp-httplib](https://github.com/yhirose/cpp-httplib) 0.60.1 | Копия в `deps/httplib/httplib.h`, компилируется в плагин | MIT, см. [deps/httplib/LICENSE](deps/httplib/LICENSE) |
| [OBS Studio](https://github.com/obsproject/obs-studio) (libobs, obs-frontend-api) | Плагин подключается к ним при работе; в архив плагина не входят | GPL-2.0-or-later |
| [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate) | Из него взяты сборочные скрипты в `cmake/`, `.github/` и `src/plugin-support.*` | GPL-2.0 |
| [Qt 6](https://www.qt.io/) | Док-панель использует библиотеки Qt, которые идут с OBS; в архив плагина Qt не входит | LGPL-3.0 |
| C++/WinRT и Windows SDK | Чтение медиаэлементов Windows (`src/smtc.cpp`) | Часть Windows SDK, по её лицензии |

Страница оверлея (`data/web/overlay.html`), темы и все рисунки — собственная работа проекта,
по той же лицензии GPL-2.0-or-later. Сторонних шрифтов, картинок и скриптов из интернета она не загружает.

«VK», «VK Музыка», «Яндекс Музыка», «Spotify», «YouTube» и «OBS» — товарные знаки их владельцев.
Проект с ними не связан и ими не одобрен; названия только поясняют, с чем работает плагин.
