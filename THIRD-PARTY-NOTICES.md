# Third-party notices

obs-now-playing-skins is licensed under the GNU General Public License, version 2 or (at your option)
any later version ([LICENSE](LICENSE)). It uses or is built with the following third-party software.

| Component | How it is used | License |
|---|---|---|
| [cpp-httplib](https://github.com/yhirose/cpp-httplib) 0.60.1 | Copied into `deps/httplib/httplib.h`, compiled into the plugin | MIT, see [deps/httplib/LICENSE](deps/httplib/LICENSE) |
| [OBS Studio](https://github.com/obsproject/obs-studio) (libobs, obs-frontend-api) | The plugin links to it at run time; it is not shipped with the plugin | GPL-2.0-or-later |
| [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate) | Build scripts in `cmake/`, `.github/` and `src/plugin-support.*` started from it | GPL-2.0 |
| [Qt 6](https://www.qt.io/) | The dock uses the Qt libraries that come with OBS; Qt is not shipped with the plugin | LGPL-3.0 |
| [Inno Setup](https://jrsoftware.org/isinfo.php) 6 | Builds the Windows installer; its setup program is part of the installer file | [Inno Setup License](https://jrsoftware.org/files/is/license.txt) |
| C++/WinRT and the Windows SDK | Reading Windows media sessions (`src/smtc.cpp`) | Part of the Windows SDK, used under its license |

The overlay page (`data/web/`), its themes and all drawings are original work of this
project, under the same GPL-2.0-or-later license. It loads no web fonts, images or scripts from other sites.

"VK", "VK Music", "Yandex Music", "Spotify", "YouTube" and "OBS" are trademarks of their owners.
This project is not affiliated with or endorsed by them; the names only describe what the plugin works with.
