# InternetBilling 2.0

Приложение на C++20 с клиентами Qt Widgets и Windows Forms. Правила тарификации, допустимость операций, отчётность и доступ к данным общие. Графические клиенты собираются по выбору. Установка Qt для ядра, тестов и WinForms не требуется.

## Каталоги

- core — модели, интерфейс IStorage, контракт Transaction, сервисы, шаблоны проектирования и отчёт.
- sqlite — реализация IStorage через SQLite C API. Транзакция фиксируется явно, деструктор откатывает незавершённую запись.
- vendor/sqlite — официальные sqlite3.c и sqlite3.h 3.55.0 из https://sqlite.org/2026/sqlite-amalgamation-3550000.zip. SHA3-256 архива d1ae05ff834bde94ce8d795034d3727ea12fae09711b96703539ba580b824214.
- gui/qt — пять форм Designer, таблицы и диаграмма. Здесь выполняются преобразования строк и дат Qt.
- interop — интерфейс C для BillingNative.dll. Контекст владеет соединением SQLite и фасадом. Строки UTF-8. Ошибки C++ возвращаются кодом и текстом, исключения не пересекают границу DLL.
- gui/winforms — C# и Windows Forms. Файлы .Designer.cs содержат формы. Сборка рассчитана на Windows x64, .NET 9 Desktop.
- tests — C++ без Qt Test, проверка правил, SQLite и границы DLL через CTest.
- docs/refactoring.html — этапы изменений, таблицы метрик и ссылки на редактируемые схемы в docs/uml.

## Сборка

Команды выполняются в каталоге с CMakeLists.txt. Для приведённого варианта нужен Developer PowerShell for VS 2022 с компилятором MSVC x64, CMake и Ninja в PATH. Первая строка добавляет CMake и Ninja из комплекта Qt в PATH. При отдельной установке этих инструментов она не требуется.

~~~powershell
$env:Path="C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;$env:Path"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_WINFORMS=ON -DBUILD_QT_GUI=OFF
cmake --build build
ctest --test-dir build --output-on-failure
.\build\winforms\InternetBillingWinForms.exe
~~~

Для проверки C++ без обоих GUI укажи -DBUILD_WINFORMS=OFF. Оба флага GUI по умолчанию выключены. Для отдельной сборки DLL нужна цель BillingNative. Проект WinForms при открытии из Visual Studio ожидает build\BillingNative.dll или явно заданное свойство BillingDll.

~~~powershell
cmake -S . -B build-qt -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_QT_GUI=ON -DCMAKE_PREFIX_PATH=C:\Qt\6.8.2\msvc2022_64
cmake --build build-qt
ctest --test-dir build-qt --output-on-failure
$env:Path="C:\Qt\6.8.2\msvc2022_64\bin;$env:Path"
.\build-qt\gui\qt\InternetBillingQt.exe
~~~

В Qt Creator открой корневой CMakeLists.txt и включи BUILD_QT_GUI в настройках CMake выбранного комплекта. Цель запуска InternetBillingQt. Файл .pro старой версии к этой копии не относится.

## Работа с файлами

По умолчанию оба клиента открывают %LOCALAPPDATA%\InternetBilling\billing.sqlite. Это тот же путь, что у версии 1.0. Схема SQLite user_version = 2 сохранена. Старые базы обновляются при открытии. Автоматического заполнения нет. Для отдельного каталога реальных данных задай переменную окружения INTERNETBILLING_DATA перед запуском обоих процессов. Каталог должен быть доступен для записи.

Уведомления фасада локальны для процесса. При показе двух интерфейсов по очереди закрой первый перед запуском второго либо обнови данные в WinForms. В уже открытом Qt-клиенте внешние изменения видны после повторного чтения или перезапуска. В WinForms доступны основные команды, табличная статистика и экспорт. Диаграмма по интервалам и распределение по тарифам отображаются в Qt.

## Проверки

Для вывода доступных сценариев подойдёт ctest --test-dir build -N. Для отдельного исполнения используй ctest --test-dir build -R batch_rollback -V. Проверки подготавливают собственные данные. Откат моделируется тестовым триггером в отдельной БД. Сценарий shared_database записывает платёж через C++ и начисление через экспортируемый API, затем повторно открывает файл.
