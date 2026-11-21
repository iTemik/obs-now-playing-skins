# Сопровождение публичного репозитория

[English](MAINTAINING.md) | **Русский**

Как держать качество и безопасность, когда в проект приходят чужие pull request'ы.
Правила для контрибьюторов — в [CONTRIBUTING.ru.md](../CONTRIBUTING.ru.md), приём уязвимостей — в
[SECURITY.ru.md](../SECURITY.ru.md). Здесь — что настроить на GitHub и как выпускать релизы.

## Перед тем как открыть репозиторий

1. Проверить историю на секреты и личные данные: `git log -p | grep -iE "token|secret|password|@gmail"`.
   Сейчас в истории только заглушка `noreply@example.com` в `buildspec.json` — это нормально.
2. Закрепить сторонние actions по SHA коммита (сейчас стоят теги `@v4`, `@v3`):
   `pinact run` или `npx pin-github-action .github/workflows/*.yaml`. Dependabot потом будет
   обновлять SHA сам.
3. Первый прогон CI: убедиться, что Windows-сборка (`smtc.cpp` ещё ни разу не собирался под MSVC)
   и тесты зелёные.

4. Документация на двух языках: английский — `README.md`, `docs/*.md`, `CONTRIBUTING.md`, `SECURITY.md`;
   русский — те же имена с `.ru.md`. В начале каждого файла ссылка на другой язык. Меняя один, меняйте и второй.

## Настройки GitHub (Settings)

**General**
- Pull Requests: включить только *Squash merging*; *Always suggest updating pull request branches*;
  *Automatically delete head branches*.
- Features: Issues — да; Discussions — по желанию; Wiki — выкл.

**Actions → General**
- *Allow actions created by GitHub and select non-GitHub actions*: разрешить `softprops/action-gh-release`,
  `ossf/scorecard-action`.
- *Workflow permissions*: **Read repository contents** (по умолчанию только чтение; нужные права
  workflow запрашивают сами).
- *Fork pull request workflows*: **Require approval for all external contributors**.

**Branches → Ruleset для `main`** (Rules → Rulesets → New branch ruleset)
- Restrict deletions, Block force pushes.
- Require a pull request before merging: 1 approval, *Dismiss stale approvals when new commits are pushed*,
  *Require review from Code Owners*, *Require conversation resolution*.
- Require status checks to pass (*Require branches to be up to date*):
  `Tests 🧪 / Unit tests (ubuntu-asan) 🧪`, `Tests 🧪 / Unit tests (windows-msvc) 🧪`,
  `Check Formatting 🔍 / clang-format`, `Build Project 🧱 / Build for Windows 🪟`,
  `Analyze (c-cpp) 🔬`, `Analyze (actions) 🔬`.
- Require signed commits — по желанию (для себя удобно включить подпись через SSH-ключ).
- Bypass: никому, включая админа. Свои изменения тоже через PR: CI и история ревью видны всем.

**Rulesets для тегов `*`**: Restrict creations/updates/deletions — только владелец. Релиз собирается
из тега, поэтому тег = выпуск.

**Code security**
- Private vulnerability reporting — **вкл** (на это ссылается SECURITY.md).
- Dependabot alerts и security updates — вкл.
- Secret scanning и **Push protection** — вкл.
- Code scanning — CodeQL уже в `.github/workflows/codeql.yaml` (не включать ещё и «default setup»).

## Ревью чужих PR

- Смотреть дифф целиком, особенно `.github/`, `cmake/`, `deps/`, `buildspec.json` — там изменения
  влияют на то, что и откуда скачивается при сборке и что попадёт в релиз.
- Новые сетевые маршруты, POST, CORS, адрес/порт сервера — по умолчанию отклонять (см. CONTRIBUTING).
- Обновление `deps/httplib`: самому скачать файл с тега upstream и сравнить SHA-256.
- Хэши в `buildspec.json` (исходники OBS, obs-deps, Qt): менять только вместе с версией и проверять
  по официальным релизам obsproject.
- Перед ревью кода от новых людей — запустить их CI только после просмотра изменений workflow.

## Выпуск релиза

1. Все изменения в `main`, CI зелёный. Версия в `buildspec.json` и запись в `CHANGELOG.md` готовы.
2. Тег с версией: `git tag -s 0.7.0 -m "0.7.0" && git push origin 0.7.0` (подписанный тег).
3. Workflow `Push` собирает Windows/macOS/Linux, создаёт **черновик** релиза с файлами,
   `SHA256SUMS.txt` и аттестацией происхождения (`gh attestation verify …`).
4. Скачать Windows-архивы из черновика (`…-windows-x64.zip` для OBS 33+ и `…-windows-x64-legacy.zip`),
   проверить в OBS, опубликовать черновик. Если в черновике только один Windows-архив, поправить
   шаблон файлов в `.github/workflows/push.yaml` (строка `windows-x64;zip|exe`), чтобы попадали оба.

**Подпись exe/dll (Authenticode).** Без неё Windows SmartScreen и антивирусы иногда ругаются на DLL.
Бесплатный вариант для open source — [SignPath Foundation](https://signpath.org/); платный —
Azure Trusted Signing. Подключается отдельным шагом в `build-project.yaml` после сборки Windows.
Ключи — только в GitHub Secrets окружения `release`, доступного лишь workflow по тегу.
