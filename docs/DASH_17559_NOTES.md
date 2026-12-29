# Исследование стокового `dash.xex` (`2.0.17559.0`)

Чистые технические заметки (без кода и ресурсов Microsoft) для разработки DashLaunch-плагина `metro360-redux`. Все адреса указаны относительно базового адреса загрузки `dash.xex` (`0x92000000`).

---

## 1. Внутренняя структура `dash.xex`
PE-образ содержит 10 секций (`.rdata`, `.pdata`, `.text`, `.data`, `.edata`, `.idata` и др.), а после них в файле приклеены **35 архивов формата `XUIZ` (v3)** с ресурсами, сценами (`.xur`), строками (`.xus`), XML-манифестами и байткодом Lua 5.1.

Ключевые `XUIZ`-архивы:
- **Базовые Lua-привязки** (`0x00A81080`, 35 `.lub`): обёртки XUI/HSM/User/XML.
- **UI дашборда** (`0x00ADE280`, 42 `.lub`): `HubChannel.lub`, `HubSlot.lub`, `AllGamesScene.lub`, `MeViewScene.lub`, `main.lub` и др.
- **Манифесты главного экрана** (`0x00BBC580`): `dashhome-offline.xml` (~31 КБ), `dashhome-kiosk.xml`, `config.xml`, `signup_landing.xml`.
- **Marketplace / библиотека** (`0x00F6A500`, 67 `.lub`): `Marketplace.Actions.lub`, `BrowseChannel.lub`, `StaticSlot.lub`, `PressHandler.lub` и др.
- **Пины и правила** (`0x00FD1E80`, 31 `.lub`): `PinService.lub`, `UserPin*.lub`, `Rules.*.lub`.
- **Сцена хабов** (`0x00FF6780`, 29 `.lub`): `HubScene.lub`, `ChannelInfo.lub`, `ChannelList.lub`, `ContinuousHorizonManager.lub`, `PagedHorizonManager.lub`.

Все **204 `.lub`-файла** — это стандартный незашифрованный **big-endian Lua 5.1** байткод (сигнатура `1B 4C 75 61 51 00 00 04`).

---

## 2. Как устроены плитки, реклама и офлайн-режим
- Вся раскладка вкладок **`HOME`**, **`GAMES`**, **`VIDEO`**, **`APPS`**, **`SETTINGS`** в офлайн-режиме описана **одним XML-манифестом** `dashhome-offline.xml`.
- Каждый элемент — `<slotgroup><slot>...</slot></slotgroup>` со свойствами:
  - `<metadata><property><name>enabled</name><value>no</value></property></metadata>` — отключение плитки;
  - `<condition>...</condition>` — условие показа (например, `EcoUserSignedIn()`, `EcoConnectedToLive()`, `EcoKinectAvailable()`);
  - `<deepasset>` / `<shallowimg>` — иконка/картинка плитки;
  - `<onclick><button>A</button><action>EpixCmd</action><cmd>...</cmd><param>...</param></onclick>` — действие по нажатию **A**.
- По умолчанию на вкладках `HOME`, `GAMES`, `VIDEO`, `APPS` вторым слотом стоит заглушка **`Connect to Live`** (`EcConnectToLive`), а слоты маркетплейса и поиска помечены `enabled=no`.
- Логика сцены хабов (`HubScene.lua`) использует провайдер по умолчанию **`Epix`**.

---

## 3. Таблица команд `EpixCmd` (`0x920310A8`)
В `.rdata` по адресу `0x920310A8` находится таблица из **49 пар `(const char* name, uint32_t id)`** (`0x00`..`0x30`), обслуживаемая диспетчером `0x92323FF0`.

Наиболее интересные встроенные команды:

| ID | Команда | Назначение / заметки |
|---|---|---|
| `0x04` | `EcNavToSettings` | Открыть системные настройки |
| `0x0B` | `EcNavToEpixManifest` | Открыть удалённый EPIX-манифест |
| `0x10` | `EcLaunchContent` | Запуск контента |
| `0x11` | `EcLaunchNewImage` | Запуск другого образа/модуля |
| `0x19` | `EcNavToLocalEpixManifest` | Открыть **локальный** EPIX-манифест (проверяет бит `0x10` debug-флага) |
| `0x1B` | `EcLaunchLocalTitle` | Запуск **локального `.xex`** (`sub_923232A8`, также проверяет бит `0x10`) |
| `0x1C` | `EcNavToPamApp` | Открыть встроенное PAM-приложение (например, `dash.privacyui.xex`) |
| `0x21` | `EcShutdownConsole` | Меню выключения консоли |
| `0x22` | `EcNavToURI` | Навигация по внутреннему URI (`gameslibrary:`, `applibrary:`, `contentlibrary:`) |
| `0x2C` | `EcConnectToLive` | Заглушка «Connect to Live» (вызывает `0x92189BE8`) |

---

## 4. Ключевые адреса функций (`dash.xex` `2.0.17559.0`)
| Адрес | Роль |
|---|---|
| `0x92030718` | UTF-16BE строка `dashhome-offline.xml` |
| `0x92030744` | UTF-16BE строка `dashhome-kiosk.xml` |
| `0x9203076C` | UTF-16BE строка `dashhome.xml` |
| `0x92030788` | UTF-16BE строка `kiosk://dashhome-kiosk.xml` |
| `0x92030A6C` | UTF-16BE строка `file://DEVKIT:\` |
| `0x920310A8` | Таблица имён и ID команд `EpixCmd` |
| `0x92200360` | Открытие URI-ресурсов XUI (`XuiOpenUri`) |
| `0x9231A150` | Выбор имени офлайн/киоск манифеста (`dashhome-offline.xml` / `dashhome-kiosk.xml`) |
| `0x9231B900` | Выбор имени онлайн/киоск манифеста (`dashhome.xml` / `kiosk://dashhome-kiosk.xml`) |
| `0x9231BCF0` | Загрузка XML-манифеста |
| `0x9231C8F8` | Путь загрузки `dashhome-offline.xml` |
| `0x92320218` | Проверка флага `0x10` и подстановка `file://DEVKIT:\` |
| `0x923232A8` | Обработчик `EcLaunchLocalTitle` (с проверкой бита `0x10` по `*(u32*)0x920010C4`) |
| `0x92323FF0` | Диспетчер `EpixCmd` (switch по `id - 1` для `0..47`) |

---

## 5. Лучшая стратегия для плагина `metro360-redux`
Самый чистый и безопасный способ (без патча `dash.xex` во flash):
1. **Подмена манифеста в RAM** — перехватить `0x9231C8F8` / `0x9231BCF0` (или `0x92200360`), чтобы вместо встроенного `dashhome-offline.xml` дашборд читал наш файл с диска (например, `Hdd1:\Plugins\metro360\dashhome.xml`). Это сразу:
   - убирает плитки `Connect to Live` и рекламные заглушки;
   - позволяет менять состав и порядок плиток без пересборки плагина.
2. **Запуск `store_app` (или другого `.xex`) прямо с родной плитки** — перехватить `0x923232A8` (`EcLaunchLocalTitle`, сняв ограничение на debug-бит `0x10` и вызвав `XamLoaderLaunchTitle`) либо перехватить `0x92323FF0` для собственной команды/перенаправления `EcConnectToLive`.
3. **Опциональная подмена `.lub`/ресурсов** — при необходимости хук на `0x92200360` позволяет подкладывать изменённые Lua-скрипты и иконки с `Hdd1:\Plugins\metro360\`.

---

## 6. Заметки по системным `.xex`-плагинам (`xex.xml`)
По опыту существующих плагинов под `2.0.17559.0` (например, `Omni360Guide`):
- В `xex.xml` указывать `<sysdll/>`, `<mediatypes><flash/></mediatypes>`, `<version major="2" minor="0" build="0x4497" qfe="0"/>` и свободную базу `<baseaddr addr="0x81D00000"/>` (ниже `0x82000000`, где грузится основной тайтл; диапазон `0x9xxxxxxx` для `sysdll` отклоняется `imagexex`).
- Для доступа к папке плагина как из системных потоков, так и из потоков тайтла регистрировать симлинк сразу в `\System??\` и в `\??\`.
- Хуки импортов лучше ставить с проверкой сигнатуры инструкций (если её уже изменил другой плагин — ничего не патчить и писать предупреждение в лог).
