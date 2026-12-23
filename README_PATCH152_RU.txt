Патч 152 для Linux поверх 151

Распакуйте с заменой в корень MageBros-Linux, рядом с build_linux.sh.

Сборка без игровых данных:
  ./build_linux.sh
  cd dist
  ./MageBros.sh

В лончере нажмите Select original game folder и выберите папку,
в которой находятся оригинальный MageBros.exe и Music01.mid ... Music06.mid
(расширение .midi тоже поддерживается). EXE читается как файл ресурсов,
Windows-программа не запускается. После импорта нажмите Start.

Для окна выбора папки нужен kdialog или zenity.
При повторном импорте прежняя папка Extracted сохраняется рядом с именем
.Extracted-backup-<pid>. Enhanced и сохранения не заменяются.

Можно установить в другую папку:
  ./build_linux.sh /полный/путь/к/MB

Игровые ресурсы для сборки не нужны. Нужны обычные зависимости сборки
SDL2, Vulkan, glslc и другие из README. GeneralUser GS скачивается при
первой конфигурации, если не указан MAGEBROS_SOUNDFONT.
