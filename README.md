# MageBros Linux

Исходники проекта MageBros с нативным Linux-лаунчером, SDL2 и Vulkan. Текущее состояние включает изменения до патча 150.

## Сборка на CachyOS / Arch

Нужны CMake, Ninja, компилятор C++, pkg-config, Vulkan SDK/заголовки, glslc, SDL2, SDL2_mixer, SDL2_ttf и DejaVu Sans. На Arch имена пакетов обычно такие

```bash
sudo pacman -S --needed base-devel cmake ninja pkgconf vulkan-headers vulkan-icd-loader shaderc sdl2-compat sdl2_mixer sdl2_ttf ttf-dejavu
```

В зависимости от версии репозиториев SDL2 может предоставляться пакетом sdl2. Нужен также Vulkan-драйвер видеокарты.

Распакуйте свои игровые данные в отдельную папку MB. В ней должны находиться Extracted/resources и Extracted/midi. Сохранения и Enhanced можно оставить рядом. Игровые данные в репозиторий не входят.

Из корня исходников

```bash
./build_linux.sh /полный/путь/к/MB
cd /полный/путь/к/MB
./MageBros.sh
```

Сборка скачивает GeneralUser GS при первой конфигурации. Для локального банка

```bash
MAGEBROS_SOUNDFONT=/полный/путь/GeneralUser-GS.sf2 ./build_linux.sh /полный/путь/к/MB
```

При смене банка после предыдущей конфигурации удалите build-linux или передайте новый путь через CMake с параметром -DMAGEBROS_SOUNDFONT. Лицензия банка находится в recovered/vulkan/third_party/GENERALUSER-GS-LICENSE.txt.

Конвертация музыки отдельно требует fluidsynth и ffmpeg. После сборки в MB доступен ./convert_music.sh.

## Структура

- recovered/src и recovered/include — восстановленная логика.
- recovered/vulkan — рендерер, адаптеры, меню и Linux-платформа.
- recovered/vulkan/third_party — сторонние компоненты и лицензии.
- build_linux.sh — сборка и установка в выбранную папку MB.

Права на оригинальные игровые материалы принадлежат их владельцам. Перед публичным распространением проверьте права на восстановленный код и графические материалы. По умолчанию рекомендуется закрытый репозиторий.

## Публикация в личный GitHub

Установите Git и GitHub CLI (пакет gh). Из корня проекта выполните

```bash
gh auth login
git init -b main
git add .
git commit -m "Initial MageBros Linux source"
gh repo create MageBros-Linux --private --source=. --remote=origin --push
```

Команда создаёт новый закрытый репозиторий в аккаунте, выбранном при входе. Если Git попросит имя и адрес автора, задайте их через git config user.name и git config user.email. При существующем репозитории сначала проверьте его адрес и историю.
