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

Покрытие измеряется gcov по исполняемым строкам `src`, `apps/cli` и `include/achievements`.
Скрипт объединяет строки из разных единиц трансляции, исключает тестовый и сторонний
код и завершает работу с ошибкой при результате ниже 70%. Это покрытие строк,
не всех ветвей, шаблонных типов и возможных состояний потоков.

Бенчмарк выполняет пять прогонов: 10 000 элементов в контейнере и 8000 событий
на 1/2/4/8 потоках. Счётчик `ordinary_new_calls` измеряет обычные вызовы `new`,
а не все системные malloc и не специальные выровненные выделения.
Время включает инструментирование аллокаций. Выводы относятся к этому стенду.

## Где читать код

Начни с [карты проекта и пошагового разбора](docs/architecture.txt).
В ней объяснены зависимости модулей, CMake и путь события через функции.

| Каталог или файл | Назначение |
|---|---|
| `apps/cli/main.cpp` | точка входа, вызывает `cli::run` |
| `apps/cli/command_line.cpp` | команды, ввод чисел, сообщения и shell |
| `include/achievements/manager.hpp` | публичный API менеджера |
| `include/achievements/achievement.hpp` | Achievement, атомарный State и обычный View |
| `include/achievements/event.hpp` | события Kill и Complete |
| `include/achievements/result.hpp` | результат операции или ошибка |
| `include/achievements/rules.hpp` | общие правила, концепты и constexpr-функции |
| `include/achievements/catalog.hpp` | конкретные достижения и их метаданные |
| `src/manager.cpp` | счётчики, однократная выдача, владение и синхронизация |
| `src/persistence/json_store.cpp` | чтение, проверка и запись JSON |
| `include/achievements/containers` | собственные вектор и список |
| `include/achievements/memory` | пул, арена и учебные указатели |
| `tests` | отдельные тесты менеджера, правил, контейнеров и памяти |
| `support` | общий счётчик выделений для тестов и бенчмарка |
| `benchmarks` | измерения времени и выделений |
| `cmake` | зависимости и параметры компиляции |
| `tools` | проверочные и документирующие скрипты |
| `docs/defense.txt` | упражнения и план защиты |
| `docs/requirements.tsv` | сопоставление методички с реализацией |
| `output` | документы и фактические результаты проверок |

Корневой CMake подключает компоненты через `add_subdirectory`; каждый компонент
описывает свои исходники и зависимости. `ach::library` - псевдоним `achievements_lib`.
Готовые exe остаются в корне папки сборки, поэтому команды запуска сохраняются.

Для сборки только приложения добавь `-DACH_TESTS=OFF -DACH_BENCHMARKS=OFF`.
В таком режиме не нужны Catch2 и инструментирование глобальных `new/delete`.

Основа организации: [CMake tutorial](https://cmake.org/cmake/help/latest/guide/tutorial/Getting%20Started%20with%20CMake.html)
и [C++ Core Guidelines, Source files](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#sf-source-files).
Разделение по обязанностям выбрано для данного проекта; единственного обязательного
дерева каталогов для всех C++-программ нет.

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

Проект опубликован: [GitHub](https://github.com/kla1m3n/kursach-proga).
[Подтверждённый запуск CI](https://github.com/kla1m3n/kursach-proga/actions/runs/50741352128)
успешно выполнил сборку и тесты Windows и Linux через Conan/CMake и анализ clang-tidy.
Проверенная версия исходников и задания записаны в `output/ci-status.json`.
Локальные измерения Windows хранятся отдельно в `output`; их процент покрытия
не выдаётся за измерение Linux.

## Документы для сдачи и обучения

- [Пояснительная записка, 30 страниц](output/coursework.pdf).
- [Руководство пользователя, 8 страниц](output/user_manual.pdf).
- [Презентация по шаблону ИШИТР, 10 слайдов](output/achievements-defense.pptx).
- [Текст выступления примерно на 6 минут](output/defense_speech.pdf).
- [Редактируемый текст выступления](output/defense_speech.txt).
- [Структура и пошаговое объяснение кода](docs/architecture.txt).
- [Подготовка к защите](docs/defense.txt).
- [Что ещё требуется для окончательной сдачи](docs/next_steps.txt).

Тексты доступны отдельно в `output/*_text.txt`, исходник содержания - в
`tools/report_content.py`. Генерация PDF: `python tools/build_documents.py`
с установленным `reportlab`. На Windows используются Times New Roman и Consolas.
Повторная генерация берёт результаты из актуальных CSV и JSON в `output`.
Изменение текста не меняет PDF автоматически: после правки нужно запустить генератор.

Содержание слайдов и заметок хранится в `tools/presentation_content.json`.
`python tools/build_defense_speech.py` обновляет текст выступления и его PDF.
В PowerPoint текст для каждого слайда находится в заметках докладчика.

Лицензия собственного кода: MIT.
