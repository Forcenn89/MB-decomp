Патч 151 для Linux поверх 150.

Распакуйте с заменой в корень исходников MageBros-Linux (рядом с build_linux.sh).
assets/Enhanced содержит игровые дополнения из предоставленного MB. Архивы
backup.rar и default.rar и Windows-скрипт PNG_to_BMP.bat не включены.
При сборке defaults устанавливаются в MB/linux-data/enhanced-defaults.
При запуске лончер создаёт Enhanced/textures, models/player, models/wands,
music, maps и копирует недостающие файлы из defaults. Существующие файлы
не перезаписываются. Для восстановления удалённого файла перезапустите игру.
Для обновления изменённого файла удалите его вручную перед запуском.

./build_linux.sh /полный/путь/к/MB
cd /полный/путь/к/MB
./MageBros.sh

Для GitHub добавьте assets/Enhanced и изменённые исходники в коммит.
Проверьте права на распространение материалов перед публикацией.
