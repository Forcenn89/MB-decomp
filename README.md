# MB-decomp

**English** | [Русский](#русский)

MageBros for Linux and Windows, built with C++ and Vulkan. The Linux port uses SDL2. The current published release is v154; the source tree is being prepared for v155.

**Testing status:** The entire project is still in testing. Bugs and incomplete features are possible.

## Features

- Launcher with original game data import and automatic creation of missing Enhanced files.
- Beta map editor for creating and editing custom maps. Custom Maps lets you select and play them.
- Player skins and magic wand selection.
- Dynamic lighting and shadows, ambient occlusion, FXAA and SMAA, and optional HD textures.
- Keyboard and controller mapping, fullscreen and resolution settings.
- MIDI playback and conversion to MP3 using GeneralUser GS.

## Download and run

The v154 archives retain the old MageBros file names. Download the Linux ZIP from [Releases](https://github.com/Forcenn89/MB-decomp/releases), extract it and run:

~~~bash
chmod +x MageBros.sh MageBros_Launcher
./MageBros.sh
~~~

In the launcher, select the original game folder containing MageBros.exe and Music01.mid through Music06.mid, then start the game. Original game data and saves are not included. The executable is read for resources and is never run. A Vulkan driver, SDL2, SDL2_mixer and SDL2_ttf are required. Folder selection uses kdialog or zenity.

## Windows build with GitHub Actions

Open [Build Windows x64](https://github.com/Forcenn89/MB-decomp/actions/workflows/windows-build.yml), choose Run workflow and enter an existing release tag such as v155 (after that release exists). The workflow builds with MSVC and the Vulkan SDK, saves a build artifact and attaches the Windows ZIP to that release. Source changes on main also trigger a Windows build with an Actions artifact.

Download MageBros-Windows-v154.zip from [Releases](https://github.com/Forcenn89/MB-decomp/releases), extract it and run MageBros_Launcher.exe. A Vulkan-capable graphics driver is required.

## Build on CachyOS / Arch

~~~bash
sudo pacman -S --needed base-devel cmake ninja pkgconf vulkan-headers vulkan-icd-loader shaderc sdl2-compat sdl2_mixer sdl2_ttf ttf-dejavu
./build_linux.sh
cd dist
./MB-decomp.sh
~~~

The source build installs MB-decomp.sh and MB-decomp. The build downloads GeneralUser GS on first configuration. Set MAGEBROS_SOUNDFONT to an absolute SF2 path to use a local bank. To install elsewhere, pass the destination to build_linux.sh. For MP3 conversion install FluidSynth and FFmpeg and run convert_music.sh from the installed directory. Converted tracks go to Enhanced/music. Existing Enhanced files are preserved.

Third-party licenses are in recovered/vulkan/third_party. Original game materials belong to their respective owners.

---

# Русский

MageBros для Linux и Windows на C++ и Vulkan. Linux-порт использует SDL2. Текущий опубликованный релиз — v154; исходники готовятся к версии v155.

**Статус:** весь проект пока находится на стадии тестирования. Возможны ошибки и недоработки.

## Возможности

- Лончер с импортом оригинальных игровых данных и автоматическим созданием недостающих файлов Enhanced.
- Бета-редактор для создания и редактирования карт. В Custom Maps можно выбрать карту для игры.
- Выбор скинов персонажа и магических посохов (wands).
- Динамический свет и тени, ambient occlusion, FXAA и SMAA, опциональные HD-текстуры.
- Настройка клавиатуры и геймпада, полноэкранного режима и разрешения.
- Воспроизведение MIDI и конвертация в MP3 с GeneralUser GS.

## Запуск

В релизе v154 файлы пока имеют прежнее название MageBros. Скачай Linux ZIP из [Releases](https://github.com/Forcenn89/MB-decomp/releases), распакуй и запусти:

~~~bash
chmod +x MageBros.sh MageBros_Launcher
./MageBros.sh
~~~

В лончере выбери папку оригинальной игры с MageBros.exe и файлами Music01.mid — Music06.mid, затем нажми Start. Оригинальные данные и сохранения в архив не входят. EXE используется для чтения ресурсов. Нужны драйвер Vulkan, SDL2, SDL2_mixer и SDL2_ttf. Для выбора папки используется kdialog или zenity.

## Сборка Windows через GitHub Actions

Открой [Build Windows x64](https://github.com/Forcenn89/MB-decomp/actions/workflows/windows-build.yml), нажми Run workflow и укажи существующий тег релиза, например v155 (после создания релиза). Процесс соберёт игру с MSVC и Vulkan SDK, сохранит артефакт и прикрепит ZIP к релизу. Изменения исходников в main также запускают Windows-сборку с артефактом в Actions.

Скачай MageBros-Windows-v154.zip из [Releases](https://github.com/Forcenn89/MB-decomp/releases), распакуй и запусти MageBros_Launcher.exe. Нужен драйвер видеокарты с поддержкой Vulkan.

## Сборка на CachyOS / Arch

~~~bash
sudo pacman -S --needed base-devel cmake ninja pkgconf vulkan-headers vulkan-icd-loader shaderc sdl2-compat sdl2_mixer sdl2_ttf ttf-dejavu
./build_linux.sh
cd dist
./MB-decomp.sh
~~~

При сборке из исходников создаются MB-decomp.sh и MB-decomp. При первой настройке скачивается GeneralUser GS. Для локального SF2 укажи абсолютный путь в MAGEBROS_SOUNDFONT. Можно передать build_linux.sh путь установки. Для конвертации музыки установи FluidSynth и FFmpeg и запусти convert_music.sh из папки установки. MP3 сохраняются в Enhanced/music. Существующие файлы Enhanced сохраняются.

Лицензии сторонних компонентов находятся в recovered/vulkan/third_party. Права на оригинальные материалы принадлежат их владельцам.
