# metro360-redux

[English](README.md) | **Русский**

Мод для **стокового дашборда Xbox 360 Metro (`2.0.17559.0`)** под консоли с **RGH / JTAG / BadUpdate (Freeboot)** — полностью в оперативной памяти, **без изменения файлов во flash/NAND**.

Полный список реализованных и планируемых возможностей доступен в **[FEATURES_RU.md](FEATURES_RU.md)**.

## О проекте

`metro360-redux` сохраняет скорость и внешний вид родного интерфейса Xbox 360 Metro, заменяя рекламу и нерабочие онлайн-плитки Xbox Live на настраиваемый главный экран, интеграцию своих игр и приложений прямо в стандартные разделы библиотеки, настройку акцентного цвета всей консоли и удобные редакторы как на самой консоли, так и на ПК.

## Структура репозитория

- [`plugin/`](plugin/README.md) — системный **DashLaunch-плагин** (`metro360-redux.xex`), собираемый открытым тулчейном **`xenosworks/xsdk`** (GCC 15.3, без Microsoft XDK, без FPU/VMX): устанавливает PowerPC-хуки в оперативной памяти при загрузке `dash.xex 2.0.17559.0`, добавляет свои игры/приложения и акцентный цвет, а также поднимает изолированный сервер `LayoutSync` (`TCP/UDP 36088`).
- [`editor_app/`](editor_app/) — нативный **редактор на Xbox 360 (60 FPS)** (`MetroLayoutEditor.xex`), собираемый на **`xenosworks/xsdk`** (прямой рендер на Xenos GPU + GLSL + `stb_truetype`/`stb_image`) для настройки макета, цвета акцента и библиотеки игр/приложений с геймпада.
- [`studio/`](studio/) — кроссплатформенное десктоп-приложение **Metro360 Studio** (C# + Avalonia 11 + SkiaSharp, `.NET 10`) для визуального редактирования макета, подбора обложек и прямой синхронизации по сети без XBDM.
- [`store_app/`](store_app/README.md) — планируемое автономное **приложение каталога/магазина** (`.xex`) в стиле Metro с поддержкой пользовательских JSON-каталогов.
- [`tools/`](tools/) — девелоперский XBDM-клиент (`xbdm_ctl.py`) для отладки и деплоя сборок во время разработки.

> **Примечание:** редактор макета есть и прямо на консоли (`MetroLayoutEditor.xex`) для быстрых правок, но он более ограниченный и уступает **Metro360 Studio** на ПК. Для полноценного редактирования макетов и библиотеки проще и удобнее использовать **Metro360 Studio**.

## Требования

- **Консоль:** Xbox 360 с RGH / JTAG или BadUpdate (Freeboot) и установленным DashLaunch.
- **Сборка `.xex`:** открытый тулчейн **[`xenosworks/xsdk`](https://github.com/xenosworks/xsdk)** (`powerpc-xsdk-elf` GCC 15.3 + CMake + Ninja + Python 3 + `glslang`) на Linux/WSL — **Microsoft XDK не нужен**.
- **Metro360 Studio:** `.NET 10` SDK (для локальной сборки через `studio/build_release.ps1`).

## Быстрый старт

1. **Автосборка в GitHub Actions CI:**
   - Один раз запустите workflow **Build xsdk Toolchain** (`workflow_dispatch`), чтобы собрать и сохранить готовый `powerpc-xsdk-elf` тулчейн в релиз/кэш.
   - При каждом push в `main` автоматически собираются `metro360-redux.xex`, `MetroLayoutEditor.xex`, `metro360-redux-xbox360.zip` и архивы **Metro360 Studio** (Windows / Linux) на `ubuntu-latest`.
   - При push тега `v*` создаётся GitHub Release с `SHA256SUMS.txt`.
2. **Локальная сборка `.xex` (Linux / WSL с `xsdk`):**
   ```bash
   cmake -S plugin -B build/plugin -G Ninja -DCMAKE_TOOLCHAIN_FILE="$HOME/xsdk/cmake/xsdk.cmake"
   cmake --build build/plugin

   cmake -S editor_app -B build/editor -G Ninja -DCMAKE_TOOLCHAIN_FILE="$HOME/xsdk/cmake/xsdk.cmake"
   cmake --build build/editor

   python3 scripts/package_xbox.py \
     --plugin build/plugin/metro360-redux.xex \
     --editor build/editor/MetroLayoutEditor.xex \
     --out dist/metro360-redux-xbox360.zip
   ```
3. **Разверните на HDD консоли:**
   - Распакуйте папку `Plugins` из `dist/metro360-redux-xbox360.zip` в корень `Hdd1:\`.
   - Пропишите плагин в `launch.ini`:
     ```ini
     [Plugins]
     plugin1 = Hdd1:\Plugins\metro360-redux.xex
     ```
4. **Опционально — соберите Metro360 Studio локально** (Windows / Linux / macOS):
   ```powershell
   .\studio\build_release.ps1
   ```

## Лицензия и чистая разработка

Проект распространяется под лицензией [MIT](LICENSE) и содержит **только собственный исходный код и документацию**. В репозиторий **не включаются**:
- бинарные файлы Microsoft (`dash.xex`, `*.lex`, `*.xzp`, `*.xtt`, дампы `$SystemUpdate`);
- заголовки, библиотеки и инструменты Xbox 360 XDK;
- защищённый авторским правом контент и коммерческие каталоги.
