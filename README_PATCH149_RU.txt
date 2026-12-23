Патч 149 для Linux, устанавливается поверх патча 148.

Исправлена настройка языка C++ в CMake. GCC 16 по умолчанию использует более новую версию C++, в которой path::u8string() возвращает другой тип. Для целей Linux явно установлен C++17.

Распакуйте архив в /home/forcen/Desktop/MageBros/MageBros_stage12/ с заменой CMakeLists.txt, затем запустите:

cd /home/forcen/Desktop/MageBros/MageBros_stage12
./build_linux.sh /home/forcen/Desktop/MageBros/MB

После успешной сборки:
cd /home/forcen/Desktop/MageBros/MB
./MageBros.sh

Проверен синтаксис Linux-интеграции с GNU C++ 14 и явным -std=c++17 с временными объявлениями SDL. Полная компиляция и запуск с настоящими SDL и Vulkan здесь недоступны. На CachyOS возможны другие ошибки, которые выявятся после пересборки.
