# Менеджер достижений на C++

Курсовой проект, вариант 15. Клименко Станислав Сергеевич, группа 8В51Т.
Преподаватель: Лебедев А.С. ОИТ ИШИТР, НИ ТПУ.

Консольная программа и отдельная библиотека: три достижения, правила `constexpr`,
состояние в JSON через Boost.PropertyTree, многопоточные события, C++23.

## Быстрый запуск на этом компьютере

Из папки проекта в PowerShell:

```powershell
.\build-release\achievements.exe --state demo.json reset
.\build-release\achievements.exe --state demo.json event kill 99
.\build-release\achievements.exe --state demo.json event kill
.\build-release\achievements.exe --state demo.json event complete 120
.\build-release\achievements.exe --state demo.json list
```

При 99 убийствах открывается `first_kill`, на следующем убийстве - `killer_100`.
Каждое достижение открывается один раз. `reset` начинает новый прогресс в выбранном файле.
Повторная команда `event kill` после открытия увеличит счётчик без повторной выдачи.

Без `--state` программа читает и сохраняет `state.json` в текущей рабочей папке.
`shell` включает интерактивный режим; `help` показывает команды, `quit` завершает его.
В оболочке пути к файлам должны быть без пробелов; отдельный запуск принимает путь в кавычках.
Нельзя одновременно изменять один файл из нескольких процессов программы.

## Сборка CMake и Conan 2

Нужны CMake >= 3.24, Ninja, Python 3.10+, Conan 2 и компилятор с `std::expected`
и `std::format` (GCC >= 13 с соответствующей libstdc++ или современный MSVC).
Локально проверяется GCC 15.2.0 из MSYS2. На Windows добавь `C:\msys64\mingw64\bin`
в PATH. Для MSVC выполняй команды в Developer PowerShell for VS 2022.

```powershell
python -m pip install 'conan>=2,<3' ninja
conan profile detect --force
conan install . -of deps -s build_type=Debug -s compiler.cppstd=23 -c tools.cmake.cmaketoolchain:generator=Ninja --build=missing
cmake -S . -B build-conan -G Ninja -DCMAKE_BUILD_TYPE=Debug "-DCMAKE_TOOLCHAIN_FILE=deps/build/Debug/generators/conan_toolchain.cmake" -DACH_OFFLINE_DEPS=OFF
cmake --build build-conan --parallel 4
ctest --test-dir build-conan --output-on-failure
```

Эти же команды подходят для Linux; исполняемый файл имеет имя `achievements` без `.exe`.
Boost 1.86.0 и Catch2 2.13.10 зафиксированы в `conanfile.py`.
Установленный Conan может предложить создать профиль; проверь, что он нашёл нужный компилятор.
Если нужен Release, замени Debug на Release в команде Conan, параметре CMake и пути toolchain.

## Сборка без Conan

Этот путь использован для первого локального запуска и работает без сети после загрузки заголовков:

```powershell
python tools/bootstrap.py
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DACH_COVERAGE=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
python tools/coverage.py
```

`bootstrap.py` скачивает официальные архивы и сверяет SHA-256. Сторонний код лежит
в `third_party`, исключён из Git и остаётся под лицензиями авторов.

## Тесты и замеры

```powershell
.\build\ach_tests.exe
python tools/test_cli.py build/achievements.exe
python tools/coverage.py --build build
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --parallel 4
.\build-release\ach_benchmark.exe | Set-Content -Encoding utf8 output/benchmark.csv
```

Покрытие измеряется gcov по исполняемым строкам `src` и `include/achievements`.
Скрипт объединяет строки из разных единиц трансляции, исключает тестовый и сторонний
код и завершает работу с ошибкой при результате ниже 70%. Это покрытие строк,
не всех ветвей, шаблонных типов и возможных состояний потоков.

Бенчмарк выполняет пять прогонов: 10 000 элементов в контейнере и 8000 событий
на 1/2/4/8 потоках. Счётчик `ordinary_new_calls` измеряет обычные вызовы `new`,
а не все системные malloc и не специальные выровненные выделения.
Время включает инструментирование аллокаций. Выводы относятся к этому стенду.

## Где читать код

| Файл | Назначение |
|---|---|
| `include/achievements/rules.hpp` | правила, концепты, метаданные и static_assert |
| `include/achievements/manager.hpp` | публичный API, Achievement и State |
| `src/manager.cpp` | события, атомики, блокировки и JSON |
| `src/main.cpp` | команды, проверка ввода, интерактивный режим |
| `include/achievements/vector.hpp` | собственный динамический массив |
| `include/achievements/list.hpp` | список с двунаправленным итератором |
| `include/achievements/memory.hpp` | Arena, Pool и адаптер аллокатора |
| `include/achievements/pointers.hpp` | учебные unique/shared/weak указатели |
| `tests` | unit-тесты Catch2 |
| `tools` | загрузка зависимостей, CLI-тесты, покрытие и документация |
| `docs/defense.txt` | последовательный разбор и вопросы для защиты |
| `docs/requirements.tsv` | сопоставление методички с файлами и проверками |
| `output` | записка, руководство и фактические результаты проверок |

## Ограничения и статус сдачи

Каталог правил компилируется вместе с программой. JSON хранит прогресс и описание,
но не исполняемый код. Чужие правила и неизвестные идентификаторы отвергаются.
Boost.PropertyTree записывает числа и bool строками; загрузчик принимает такой формат
и обычные JSON-числа/bool. Каталог использует английские названия по требованиям к интерфейсу.
Частичный корректный файл допустим; отсутствующие достижения получают начальное состояние.

`event` допускает параллельные вызовы в одном процессе. `load`, `save` и `list`
получают согласованный снимок через блокировку. `active()` сохраняет жизнь старого объекта
после загрузки; для согласованного снимка всех полей используй `list()` или `find()`.
После перемещения Manager объект-источник можно уничтожить либо заново присвоить.

Исходники Suik.dll не предоставлены. Проект сделан отдельно; необходимость интеграции
следует уточнить у преподавателя. Общий пример обработки BMP из раздела 2.7 не включён:
для варианта 15 многопоточность реализована на событиях достижений согласно приложению П.

Workflow `.github/workflows/ci.yml` подготовлен для Windows и Linux и clang-tidy.
Удалённый репозиторий не выбран, запуск GitHub Actions ещё не подтверждён.
Не представляй наличие YAML-файла как прошедший CI. Проверка Linux требует Linux-стенда
или фактического запуска workflow после публикации. Локальные результаты - в `output`.

## Документы для сдачи и обучения

- [Пояснительная записка, 30 страниц](output/coursework.pdf).
- [Руководство пользователя, 8 страниц](output/user_manual.pdf).
- [Разбор кода и подготовка к защите](docs/defense.txt).
- [Что ещё требуется для окончательной сдачи](docs/next_steps.txt).

Тексты доступны отдельно в `output/*_text.txt`, исходник содержания - в
`tools/report_content.py`. Генерация PDF: `python tools/build_documents.py`
с установленным `reportlab`. На Windows используются Times New Roman и Consolas.
Повторная генерация берёт результаты из актуальных CSV и JSON в `output`.
Изменение текста не меняет PDF автоматически: после правки нужно запустить генератор.

Лицензия собственного кода: MIT.
