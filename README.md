# MageBros Linux

**English** | [Русский](#русский)

Native Linux port of MageBros, built with C++, SDL2 and Vulkan. Current release target is 152.

## Features

- Launcher with original game data import and automatic creation of missing Enhanced files.
- Beta map editor for creating and editing custom maps. Custom Maps lets you select and play them.
- Player model and magic staff selection.
- Dynamic lighting and shadows, ambient occlusion, FXAA and SMAA, and optional HD textures.
- Keyboard and controller mapping, fullscreen and resolution settings.
- MIDI playback and conversion to MP3 using GeneralUser GS.

## Download and run

Download the Linux ZIP from [Releases](https://github.com/Forcenn89/MageBros-Linux/releases), extract it and run:

~~~bash
chmod +x MageBros.sh MageBros_Launcher
./MageBros.sh
~~~

In the launcher, select the original game folder containing MageBros.exe and Music01.mid through Music06.mid, then start the game. Original game data and saves are not included. The executable is read for resources and is never run. A Vulkan driver, SDL2, SDL2_mixer and SDL2_ttf are required. Folder selection uses kdialog or zenity.

## Build on CachyOS / Arch

~~~bash
sudo pacman -S --needed base-devel cmake ninja pkgconf vulkan-headers vulkan-icd-loader shaderc sdl2-compat sdl2_mixer sdl2_ttf ttf-dejavu
./build_linux.sh
cd dist
./MageBros.sh
~~~

The build downloads GeneralUser GS on first configuration. Set MAGEBROS_SOUNDFONT to an absolute SF2 path to use a local bank. To install elsewhere, pass the destination to build_linux.sh. For MP3 conversion install FluidSynth and FFmpeg and run convert_music.sh from the installed directory. Converted tracks go to Enhanced/music. Existing Enhanced files are preserved.

Third-party licenses are in recovered/vulkan/third_party. Original game materials belong to their respective owners.

---

# Русский

Нативный порт MageBros для Linux на C++, SDL2 и Vulkan. Целевая версия релиза — 152.

## Возможности

- Лончер с импортом оригинальных игровых данных и автоматическим созданием недостающих файлов Enhanced.
- Бета-редактор для создания и редактирования карт. В Custom Maps можно выбрать карту для игры.
- Выбор модели персонажа и магического посоха.
- Динамический свет и тени, ambient occlusion, FXAA и SMAA, опциональные HD-текстуры.
- Настройка клавиатуры и геймпада, полноэкранного режима и разрешения.
- Воспроизведение MIDI и конвертация в MP3 с GeneralUser GS.

## Запуск

Скачай Linux ZIP из [Releases](https://github.com/Forcenn89/MageBros-Linux/releases), распакуй и запусти:

~~~bash
chmod +x MageBros.sh MageBros_Launcher
./MageBros.sh
~~~

В лончере выбери папку оригинальной игры с MageBros.exe и файлами Music01.mid — Music06.mid, затем нажми Start. Оригинальные данные и сохранения в архив не входят. EXE используется для чтения ресурсов. Нужны драйвер Vulkan, SDL2, SDL2_mixer и SDL2_ttf. Для выбора папки используется kdialog или zenity.

## Сборка на CachyOS / Arch

~~~bash
sudo pacman -S --needed base-devel cmake ninja pkgconf vulkan-headers vulkan-icd-loader shaderc sdl2-compat sdl2_mixer sdl2_ttf ttf-dejavu
./build_linux.sh
cd dist
./MageBros.sh
~~~

При первой настройке скачивается GeneralUser GS. Для локального SF2 укажи абсолютный путь в MAGEBROS_SOUNDFONT. Можно передать build_linux.sh путь установки. Для конвертации музыки установи FluidSynth и FFmpeg и запусти convert_music.sh из папки установки. MP3 сохраняются в Enhanced/music. Существующие файлы Enhanced сохраняются.

Лицензии сторонних компонентов находятся в recovered/vulkan/third_party. Права на оригинальные материалы принадлежат их владельцам.
