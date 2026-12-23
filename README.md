# MageBros Linux

**English** | [Русский](#русский)

MageBros Linux is a native Linux port of the MageBros project using C++, SDL2 and Vulkan. It includes a launcher, recovered gameplay logic and support for optional enhanced assets. The current development version includes patch 151.

## Requirements

CMake, Ninja, a C++17 compiler, pkg-config, Vulkan headers and loader, glslc, SDL2, SDL2_mixer, SDL2_ttf and DejaVu Sans. A working Vulkan graphics driver is required. Music conversion additionally requires FluidSynth and FFmpeg.

## Build on CachyOS / Arch

Typical package names are shown below. SDL2 package names may vary with the installed repositories.

```bash
sudo pacman -S --needed base-devel cmake ninja pkgconf vulkan-headers vulkan-icd-loader shaderc sdl2-compat sdl2_mixer sdl2_ttf ttf-dejavu
```

Prepare a separate MB directory with your original game data, including `Extracted/resources` and `Extracted/midi`. Original game data and saves are not distributed with the source.

From the source directory, run the following commands, replacing the path with your MB directory.

```bash
./build_linux.sh /absolute/path/to/MB
cd /absolute/path/to/MB
./MageBros.sh
```

The first configuration downloads GeneralUser GS. To use a local SoundFont instead, set `MAGEBROS_SOUNDFONT` to its absolute path when building.

```bash
MAGEBROS_SOUNDFONT=/absolute/path/GeneralUser-GS.sf2 ./build_linux.sh /absolute/path/to/MB
```

## Enhanced assets

Patch 151 installs the bundled defaults into `linux-data/enhanced-defaults` under MB. At startup, the launcher creates the `Enhanced` directory and copies missing files into `textures`, `models/player`, `models/wands`, `music` and `maps`. Existing files are preserved. To restore a default, remove the corresponding file and restart the launcher. HD textures can be toggled in the launcher or game options.

After installing FluidSynth and FFmpeg, run `./convert_music.sh` from MB to convert MIDI tracks to MP3 in `Enhanced/music`.

## Project layout

- `recovered/src` and `recovered/include` — recovered game logic and headers.
- `recovered/vulkan` — renderer, platform adapters, menus and shaders.
- `recovered/vulkan/linux` — Linux launcher and platform integration.
- `assets/Enhanced` — default enhanced assets.
- `recovered/vulkan/third_party` — third-party components and licenses.
- `build_linux.sh` — build and installation script.

## Rights and licenses

Original game materials belong to their respective owners. Third-party license texts are in `recovered/vulkan/third_party`. Check the rights to code and assets before public redistribution.

---

# Русский

MageBros Linux — нативный порт проекта MageBros для Linux на C++, SDL2 и Vulkan. В проект входят лончер, восстановленная игровая логика и поддержка дополнительных материалов Enhanced. Текущая версия разработки включает патч 151.

## Требования

Нужны CMake, Ninja, компилятор C++17, pkg-config, заголовки и загрузчик Vulkan, glslc, SDL2, SDL2_mixer, SDL2_ttf и DejaVu Sans. Также необходим рабочий драйвер Vulkan. Для конвертации музыки потребуются FluidSynth и FFmpeg.

## Сборка на CachyOS / Arch

Ниже приведены типичные названия пакетов. Названия пакетов SDL2 могут зависеть от подключённых репозиториев.

```bash
sudo pacman -S --needed base-devel cmake ninja pkgconf vulkan-headers vulkan-icd-loader shaderc sdl2-compat sdl2_mixer sdl2_ttf ttf-dejavu
```

Подготовь отдельную папку MB с оригинальными игровыми данными, включая `Extracted/resources` и `Extracted/midi`. Оригинальные данные и сохранения в репозиторий не входят.

Из папки исходников выполни команды, подставив путь к своей папке MB.

```bash
./build_linux.sh /полный/путь/к/MB
cd /полный/путь/к/MB
./MageBros.sh
```

При первой настройке сборка скачивает GeneralUser GS. Для локального банка укажи абсолютный путь в переменной `MAGEBROS_SOUNDFONT`.

```bash
MAGEBROS_SOUNDFONT=/полный/путь/GeneralUser-GS.sf2 ./build_linux.sh /полный/путь/к/MB
```

## Дополнительные материалы

Патч 151 устанавливает шаблоны в `linux-data/enhanced-defaults` внутри MB. При запуске лончер создаёт `Enhanced` и копирует недостающие файлы в `textures`, `models/player`, `models/wands`, `music` и `maps`. Существующие файлы сохраняются. Чтобы восстановить исходный файл, удали его и перезапусти лончер. HD-текстуры можно включать и выключать в лончере и игровых настройках.

После установки FluidSynth и FFmpeg запусти `./convert_music.sh` из папки MB. MP3 появятся в `Enhanced/music`.

## Структура проекта

- `recovered/src` и `recovered/include` — восстановленная логика игры и заголовки.
- `recovered/vulkan` — рендерер, адаптеры платформы, меню и шейдеры.
- `recovered/vulkan/linux` — лончер и интеграция с Linux.
- `assets/Enhanced` — дополнительные материалы по умолчанию.
- `recovered/vulkan/third_party` — сторонние компоненты и лицензии.
- `build_linux.sh` — скрипт сборки и установки.

## Права и лицензии

Права на оригинальные игровые материалы принадлежат их владельцам. Лицензии сторонних компонентов находятся в `recovered/vulkan/third_party`. Перед публичным распространением проверь права на код и материалы.
