# BoardGameCatalog

Сквозной проект. Вариант 16: **Каталог настольных игр**.

Приложение на Qt Widgets для ведения каталога настольных игр: добавление, хранение, поиск, редактирование, статистика, импорт/экспорт и резервные копии. Проект развивался этапами: сначала каркас и адаптивный интерфейс, затем Model-View, а на текущем этапе в него добавлены темы лабораторных работ №6–№11.

## Этапы 1–2 (что уже было)

### Этап 1. Каркас приложения

- **Главное окно (`QMainWindow`):** меню, панель инструментов, статус-бар.
- **Форма добавления игры:** название, число игроков, время партии, сложность, описание.
- **Валидация:** проверка пустого названия.
- **Горячие клавиши:** `Ctrl+N` (добавить), `Ctrl+Q` (выход).
- **Артефакт 1: автосохранение через `QTimer`** — таймер с интервалом 60 секунд вызывает `onAutosave()`.
- **Артефакт 2: логирование действий через лямбда-слоты** — действия пишутся в консоль в формате `[LOG] действие`.

### Этап 2. Адаптивный интерфейс и Model-View

- **`QFormLayout`:** поля формы в две колонки (метка — поле).
- **`QVBoxLayout` / `QHBoxLayout`:** главный слой окна вертикальный, панели кнопок — горизонтальные.
- **`QSizePolicy` и `addStretch()`:** описание тянется по обеим осям, короткие поля зафиксированы, кнопки прижаты вправо.
- **`QListView` + `QStringListModel`:** список игр отделён от данных.
- **`GameDelegate`:** кастомная отрисовка строк списка (`QStyledItemDelegate`, `QPainter`).

## Что добавлено из ЛР6–ЛР17

| ЛР | Что добавлено в сквозной проект | Основные файлы |
|----|----------------------------------|----------------|
| 6 | Кастомный виджет статистики коллекции на `QPainter`: диаграмма по сложности, наведение и клик для фильтрации списка | `statswidget.h/.cpp` |
| 7 | Фильтр «только цифры» для поля года, глобальные горячие клавиши, подтверждение выхода через `closeEvent()` | `digitfilter.h/.cpp`, `hotkeyfilter.h/.cpp`, `mainwindow.cpp` |
| 8 | Спиннер загрузки на `Q_PROPERTY`/`QPropertyAnimation` и всплывающие уведомления `slide → pause → fade` | `spinnerwidget.h/.cpp`, `notificationwidget.h/.cpp` |
| 9 | Фоновый импорт CSV в `QThread` через `moveToThread()`, прогресс, отмена, `Qt::QueuedConnection` | `gameimportworker.h/.cpp`, `mainwindow.cpp` |
| 10 | Экспорт/импорт JSON и CSV, атомарная запись `QSaveFile`, резервные копии SQLite, вкладка «Файлы» на `QFileSystemModel`/`QTreeView`, `QFileSystemWatcher` | `catalogio.h/.cpp`, `mainwindow.cpp` |
| 11 | Хранение каталога в SQLite, слой `GameRepository`, `QSqlTableModel` + `QTableView`, транзакционная пакетная вставка | `gamerepository.h/.cpp`, `game.h`, `mainwindow.cpp` |
| 12 | UDP-обмен играми: обнаружение соседей, сообщения, подтверждения доставки | `gameshare.h/.cpp`, `shareprotocol.h/.cpp` |
| 13 | Погода через HTTP + JSON: Open-Meteo, кэш, подсказка по погоде | `weatherclient.h/.cpp`, `weatherdata.h/.cpp` |
| 14 | Экспорт/импорт XML, сравнение JSON/XML, кэш с меткой времени | `catalogio.h/.cpp`, `weatherclient.cpp` |
| 15 | Файловый журнал, `QRegularExpressionValidator`, `Q_ASSERT`, логирование действий | `logger.h/.cpp`, `mainwindow.cpp`, `gamerepository.cpp` |
| 16 | CMake, явные ресурсы, `windeployqt`/`linuxdeployqt`, qmake-резерв | `CMakeLists.txt`, `deploy/` |
| 17 | Кроссплатформенный трей, уведомления, отчёты о путях и кодировках | `platformservices.h/.cpp` |

### ЛР6. Кастомная статистика (`QPainter`)

Добавлен `StatsWidget` — собственный виджет, который рисует карточку статистики: общее число игр и три горизонтальные полосы по сложности («Лёгкая», «Средняя», «Сложная»).

Что демонстрирует:

- переопределённый `paintEvent()`, локальный `QPainter`;
- `QPen`, `QBrush`, `QColor`, `drawRoundedRect()`, `drawText()`;
- `setRenderHint(QPainter::Antialiasing, true)`;
- обработку `mouseMoveEvent()` (подсветка строки и курсор-рука) и `mousePressEvent()`;
- `update()` при изменении данных и наведении;
- собственный сигнал `difficultyClicked(QString)` — по клику на строку список фильтруется по сложности, повторный клик снимает фильтр.

Виджет находится на вкладке **«Статистика»** и обновляется после каждого добавления, удаления, импорта или правки в SQL-таблице.

### ЛР7. Фильтр ввода и глобальные горячие клавиши

- `DigitFilter` установлен на поле **«Год»**: буквы, знаки и вставка нецифрового текста блокируются, служебные клавиши (Backspace, стрелки, Tab и т. д.) и `Ctrl+C/X/A/Z` работают.
- Каждая блокировка пишется в консоль как `[BLOCK] год: ...` и показывается в статус-баре.
- `HotkeyFilter` установлен на `qApp` и ловит `Ctrl+F` независимо от фокуса — фокус переходит в строку поиска.
- Остальные горячие клавиши оформлены через `QAction` с `Qt::ApplicationShortcut`:
  - `Ctrl+N` — добавить игру;
  - `Ctrl+S` — сохранить (включая правки SQL-вкладки);
  - `Ctrl+O` — импорт CSV;
  - `Ctrl+E` — экспорт JSON;
  - `Ctrl+D` — удалить выбранную игру;
  - `Ctrl+Q` — выход.
- `closeEvent()` показывает подтверждение выхода и корректно останавливает фоновый импорт; `event->ignore()` оставляет окно открытым.

### ЛР8. Спиннер и анимационные уведомления

- `SpinnerWidget` — кастомный виджет с `Q_PROPERTY(int angle READ angle WRITE setAngle)`; бесконечная `QPropertyAnimation` (0→360, `Linear`, `loopCount(-1)`) вращает 12 точек. Сеттер вызывает `update()`. Прозрачность сделана через `QGraphicsOpacityEffect` (не `windowOpacity`, так как виджет дочерний).
- `NotificationWidget` — всплывающая плашка в правом верхнем углу: выезд (`geometry`, `OutCubic`) → пауза (`QPauseAnimation`) → исчезновение (`opacity`, `InQuad`), затем `hide()`.
- Спиннер живёт в статус-баре и включается на время импорта CSV; уведомления показываются после добавления, удаления, импорта, экспорта и создания резервной копии.
- Анимации не блокируют GUI: во время импорта можно печатать в поиске, переключать вкладки и двигать окно.

### ЛР9. Фоновый импорт CSV (`QThread`)

- `GameImportWorker` — рабочий `QObject` без родителя, перенесённый в `QThread` через `moveToThread()`.
- Запуск — сигналом `startCsvImport(path)`, а не прямым вызовом слота: соединение становится `Qt::QueuedConnection`.
- Прогресс приходит сигналом `progressChanged(int)` и обновляет `QProgressBar` в статус-баре.
- Отмена — потокобезопасным методом `cancel()` (флаг под `QMutex`), потому что queued-сигнал не дошёл бы до занятого парсингом потока.
- Ошибки файла и отмена приходят отдельными сигналами; GUI показывает сообщение и возвращает кнопки в исходное состояние.
- Завершение потока при выходе: `cancel → quit → wait`, worker удаляется через `QThread::finished → deleteLater`.
- Импорт вставляет данные одной транзакцией через `GameRepository::bulkInsert()`: либо все строки, либо ни одной.

### ЛР10. Файлы, JSON/CSV и резервные копии

- `CatalogIO`:
  - `exportJson()` — атомарная запись через `QSaveFile`, версия формата и массив `items`;
  - `importJson()` — проверка `QJsonParseError`, версии и массива, устойчивость к ручной правке;
  - `exportCsv()` — UTF-8, разделитель `;`, экранирование кавычек;
  - `backupDatabase()` — согласованный снимок SQLite через `VACUUM INTO` в каталог `backups/`;
  - `formatFileInfo()` — имя, путь, размер, дата изменения.
- Вкладка **«Файлы»** использует `QFileSystemModel` + `QTreeView` и показывает содержимое каталога данных: базу, экспорт и резервные копии.
- `QFileSystemWatcher` следит за каталогом данных и обновляет вкладку при внешних изменениях.
- Все пути строятся через `QStandardPaths::AppDataLocation`; каталог создаётся `QDir::mkpath()`.
- Для переносимого запуска и тестов можно переопределить каталог данных переменной окружения `BOARDGAME_DATA_DIR`.

### ЛР11. SQLite и `QSqlTableModel`

- `GameRepository` — слой доступа к SQLite:
  - именованное соединение `QSQLITE`;
  - идемпотентная схема `CREATE TABLE IF NOT EXISTS games (...)`;
  - CRUD-операции, `allGames()`, `count()`;
  - `bulkInsert()` в транзакции с откатом при любой ошибке.
- Таблица `games`: `id`, `title`, `players`, `time_minutes`, `difficulty`, `year`, `rating`, `description`, `created_at`.
- Вкладка **«База данных»** показывает `QSqlTableModel` в `QTableView` со стратегией `OnManualSubmit`: правки можно сохранить (`submitAll()`) или отменить (`revertAll()`).
- После операций в основном списке SQL-модель перечитывается; после сохранения правок в таблице обновляются список, статистика и статус.
- Модель уничтожается раньше соединения — предупреждения `connection is still in use` при выходе нет.

### ЛР12. UDP-обмен играми (`QUdpSocket`)

- Вкладка **«Сеть»** и класс `GameShare`: два UDP-сокета (обмен и обнаружение), broadcast-поиск соседей, сообщения, подтверждения доставки, таймаут.
- Протокол `ShareProtocol` — компактный JSON с полями `type`, `id`, `name`, `port`, `msgId`, `text`, `ack`; размер датаграммы ограничен 1400 байт.
- Кнопка «Отправить игру» формирует текст из выбранной записи: название, игроки, время, сложность, год, оценка, описание.
- `closeEvent()` останавливает сетевой обмен.

```cpp
m_share->start(name, quint16(m_sharePortSpin->value()), &error);
m_share->sendMessage(address, port, text, true, &error);
```

### ЛР13. Погода через HTTP + JSON

- Вкладка **«Погода»** и классы `WeatherClient`/`WeatherData`.
- Два запроса: geocoding Open-Meteo (город → координаты), затем forecast (координаты → текущая погода).
- Ответы разбираются через `QJsonDocument` с проверкой `QJsonParseError` и обязательных полей.
- Кэш сохраняется в каталог данных; кнопка «Из кэша» работает без сети. По погоде выводится подсказка: короткие лёгкие игры в жару, большая стратегия в холод.

```cpp
request.setTransferTimeout(15000);
request.setAttribute(QNetworkRequest::User, tag);
m_pending = m_manager->get(makeRequest(url, tag));
```

### ЛР14. XML и кэширование

- `CatalogIO` дополнен `exportXml()`/`importXml()` на `QXmlStreamWriter`/`QXmlStreamReader` с версией формата.
- JSON, CSV и XML пишутся через `QSaveFile`; импорт пропускает повреждённые записи.
- Кэш погоды хранит `savedAt`, место и исходный ответ API; формат сравним с JSON по размеру и удобству.

```cpp
writer.writeStartElement(QStringLiteral("games"));
writer.writeAttribute(QStringLiteral("formatVersion"), QStringLiteral("1"));
writer.writeTextElement(QStringLiteral("title"), game.title);
```

### ЛР15. Отладка и валидация

- `Logger` устанавливает `qInstallMessageHandler()`: файл `logs/app.log` + консоль, уровни, контекст файла/строки, ротация 1 МиБ.
- Название игры проверяется `QRegularExpressionValidator`; год — `DigitFilter`; отклонённый ввод пишется как `qWarning`.
- В `GameRepository::addGame()` добавлен `Q_ASSERT_X` на непустое название (Debug).
- Действия CRUD, импорта, экспорта и сети журналируются через `qInfo`.

```cpp
Q_ASSERT_X(!game.title.trimmed().isEmpty(),
           "GameRepository::addGame", "пустое название игры");
```

### ЛР16. CMake и deploy

- Добавлен `CMakeLists.txt`: `find_package(Qt6 ... Core Gui Widgets Sql Network)`, `qt_add_executable()`, `target_link_libraries()`.
- qmake-файл сохранён как резервный; оба варианта собирают один и тот же набор исходников.
- `deploy/deploy_windows.bat` использует `windeployqt --release --compiler-runtime`, `deploy/deploy_linux.sh` — `linuxdeployqt` при наличии.
- Для журнала задан `QT_MESSAGELOGCONTEXT`.

### ЛР17. Кроссплатформенность

- `PlatformServices` определяет платформу через `Q_OS_WIN`/`Q_OS_MACOS`/`Q_OS_LINUX`.
- Создаётся `QSystemTrayIcon` с меню «Показать», «Проверочное уведомление», «Выход»; при отсутствии трея уведомления идут в журнал.
- Отчёт о платформе показывает `QDir`/`QStandardPaths`, различия кодировок и `QKeySequence::NativeText`.
- Кнопка «Свернуть в трей» доступна в меню «Справка».

```cpp
if (!QSystemTrayIcon::isSystemTrayAvailable()) {
    emit logLine(QStringLiteral("Трей недоступен..."));
    return;
}
```

## Стек технологий

- Qt 6.11.2, MinGW 13.1.0, qmake + CMake, C++17.
- `QMainWindow`, `QMenuBar`, `QToolBar`, `QStatusBar`.
- `QFormLayout`, `QVBoxLayout`, `QHBoxLayout`, `QSplitter`, `QTabWidget`.
- `QListView`, `QStringListModel`, `QStyledItemDelegate`.
- `QPainter`, `QPropertyAnimation`, `QEasingCurve`, `QGraphicsOpacityEffect`.
- `QThread`, `moveToThread`, `QMutex`, `Qt::QueuedConnection`.
- `QFile`, `QDir`, `QFileInfo`, `QSaveFile`, `QFileSystemModel`, `QTreeView`, `QFileSystemWatcher`.
- `QUdpSocket`, `QHostAddress`, `QNetworkInterface`, `QNetworkAccessManager`, `QNetworkReply`.
- `QJsonDocument`, `QJsonObject`, `QJsonArray`, `QXmlStreamReader`, `QXmlStreamWriter`.
- `Qt SQL`: `QSQLITE`, `QSqlDatabase`, `QSqlQuery`, `QSqlTableModel`, `QTableView`.
- `QStandardPaths`, `qInstallMessageHandler`, `QSystemTrayIcon`, `QRegularExpressionValidator`.

## Структура проекта

```
BoardGameCatalog/
├── .gitignore
├── CMakeLists.txt              # сборка CMake (ЛР16)
├── README.md
├── BoardGameCatalog.pro        # сборка qmake
├── main.cpp
├── mainwindow.h/.cpp
├── game.h
├── gamedelegate.h/.cpp
├── gamerepository.h/.cpp       # SQLite (ЛР11)
├── catalogio.h/.cpp            # JSON/CSV/XML, backup (ЛР10, ЛР14)
├── gameimportworker.h/.cpp     # фоновый импорт CSV (ЛР9)
├── statswidget.h/.cpp          # статистика QPainter (ЛР6)
├── digitfilter.h/.cpp          # фильтр года (ЛР7)
├── hotkeyfilter.h/.cpp         # Ctrl+F на qApp (ЛР7)
├── spinnerwidget.h/.cpp        # спиннер (ЛР8)
├── notificationwidget.h/.cpp   # уведомления (ЛР8)
├── logger.h/.cpp               # журнал (ЛР15)
├── platformservices.h/.cpp     # трей/пути/кодировки (ЛР17)
├── weatherclient.h/.cpp        # HTTP + кэш (ЛР13)
├── weatherdata.h/.cpp          # разбор JSON погоды (ЛР13)
├── shareprotocol.h/.cpp        # протокол UDP (ЛР12)
├── gameshare.h/.cpp            # обмен играми (ЛР12)
├── deploy/
│   ├── deploy_windows.bat
│   ├── deploy_linux.sh
│   └── README.md
└── examples/
    └── sample_games.csv
```

| Файл | Назначение |
|------|------------|
| `game.h` | модель `Game` (`id`, название, игроки, время, сложность, год, оценка, описание) |
| `mainwindow.*` | главное окно, форма, список, вкладки, горячие клавиши, импорт/экспорт |
| `gamedelegate.*` | делегат списка игр (ЛР5) |
| `gamerepository.*` | SQLite: схема, CRUD, пакетная вставка (ЛР11) |
| `catalogio.*` | JSON/CSV/XML и резервные копии (ЛР10, ЛР14) |
| `gameimportworker.*` | фоновый парсер CSV (ЛР9) |
| `statswidget.*` | кастомная статистика `QPainter` (ЛР6) |
| `digitfilter.*` | фильтр «только цифры» (ЛР7) |
| `hotkeyfilter.*` | глобальный `Ctrl+F` (ЛР7) |
| `spinnerwidget.*` | анимированный спиннер (ЛР8) |
| `notificationwidget.*` | всплывающие уведомления (ЛР8) |
| `logger.*` | файловый журнал (ЛР15) |
| `weatherclient.*`, `weatherdata.*` | погода HTTP + JSON (ЛР13) |
| `shareprotocol.*`, `gameshare.*` | UDP-обмен (ЛР12) |
| `platformservices.*` | трей, пути, кодировки (ЛР17) |
| `deploy/` | `windeployqt`/`linuxdeployqt` (ЛР16) |
| `examples/sample_games.csv` | пример файла для импорта |

## Сборка и запуск

### qmake (Qt Creator)

1. Открыть `BoardGameCatalog.pro` в Qt Creator.
2. Выбрать Kit Qt 6.x (проверено на Qt 6.11.2 MinGW 64-bit).
3. Собрать проект (молоток).
4. Запустить (зелёный треугольник).

Из консоли:

```bash
qmake BoardGameCatalog.pro
mingw32-make          # Linux/macOS: make; MSVC: nmake
```

### CMake

```bash
cmake -S . -B build-cmake -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_PREFIX_PATH=C:/Qt/6.11.2/mingw_64
cmake --build build-cmake --parallel
```

### Дистрибутив

```bat
deploy\deploy_windows.bat
```

```bash
chmod +x deploy/deploy_linux.sh
./deploy/deploy_linux.sh
```

В `.pro` подключены `sql` и `network`. Драйвер `QSQLITE` входит в поставку Qt; при переносе `.exe` скопируйте `sqldrivers/qsqlite.dll` или используйте `windeployqt`.

### Где хранятся данные

- Windows: `%APPDATA%/LeraRepchenko/BoardGameCatalog/boardgames.db`
- Linux: `~/.local/share/LeraRepchenko/BoardGameCatalog/boardgames.db`
- macOS: `~/Library/Application Support/LeraRepchenko/BoardGameCatalog/boardgames.db`

Рядом создаются:

- `logs/app.log` — журнал приложения;
- `cache/` — кэш погоды;
- `backups/` — резервные копии SQLite;
- файлы экспорта JSON/CSV/XML.

Для тестового/портативного запуска каталог можно переопределить:

```bash
set BOARDGAME_DATA_DIR=C:\temp\boardgame-data
BoardGameCatalog.exe
```

## Управление

| Действие | Как вызвать |
|----------|-------------|
| Добавить игру | Форма → «Добавить» или `Ctrl+N` |
| Удалить игру | Выбрать в списке → «Удалить» или `Ctrl+D` |
| Сохранить | «Сохранить», `Ctrl+S` (данные и так пишутся в SQLite сразу) |
| Очистить каталог | «Очистить всё» |
| Найти игру | Поле «Поиск» или `Ctrl+F` |
| Фильтр по сложности | Клик по строке на вкладке «Статистика»; повторный клик снимает |
| Сбросить фильтры | «Сбросить фильтры» |
| Импорт CSV | «Файл → Импорт CSV…» или `Ctrl+O` |
| Экспорт JSON | «Файл → Экспорт JSON…» или `Ctrl+E` |
| Экспорт CSV | «Файл → Экспорт CSV…» |
| Импорт JSON | «Файл → Импорт JSON…» |
| Экспорт/импорт XML | «Файл → Экспорт XML…» / «Импорт XML…» |
| Резервная копия | «Файл → Резервная копия» |
| SQL-правки | Вкладка «База данных» → «Сохранить правки» / «Отменить правки» |
| Файлы проекта | Вкладка «Файлы» → «Обновить», «Резервная копия», «Открыть папку» |
| Погода | Вкладка «Погода» → город → «Узнать погоду» / «Из кэша» |
| Сетевой обмен | Вкладка «Сеть» → «Запустить» → «Найти соседей» → отправить текст/игру |
| Свернуть в трей | «Справка → Свернуть в трей» |
| Сведения о платформе | «Справка → Сведения о платформе» |
| Настройки/пути | Кнопка «Настройки» |
| Выход | `Ctrl+Q` или крестик; выход подтверждается |

## Формат CSV для импорта

Импорт выполняется в фоне и поддерживает файлы с разделителем `;`:

```csv
title;players;time;difficulty;year;rating;description
Каркассон;2;45;Лёгкая;2000;5;Классическая игра о выкладывании тайлов
Диксит;3;30;Средняя;2008;4;Ассоциативная игра с картами
```

Правила:

- первая строка-заголовок пропускается;
- поля можно заключать в двойные кавычки; кавычки внутри удваиваются;
- сложность — `Лёгкая`, `Средняя` или `Сложная`;
- игроки 1–20, время 5–600 минут, оценка 0–5, год 1900–2100 (иначе год сбрасывается в 0);
- некорректные строки пропускаются, их число показывается в уведомлении.

Готовый пример: [`examples/sample_games.csv`](examples/sample_games.csv).

### Формат XML

```xml
<games formatVersion="1">
  <game>
    <title>Каркассон</title>
    <players>2</players>
    <timeMinutes>45</timeMinutes>
    <difficulty>Лёгкая</difficulty>
    <year>2000</year>
    <rating>5</rating>
    <description>Классическая игра о выкладывании тайлов</description>
  </game>
</games>
```

XML читается потоково; при повреждённом файле выводится сообщение, приложение продолжает работу.

## Пример работы

### Запуск

```
[TIMER] автосохранение запущено (интервал 60 сек)
[DB] SQLite готов: C:/Users/user/AppData/Roaming/LeraRepchenko/BoardGameCatalog/boardgames.db
[WATCH] наблюдение за каталогом данных: .../BoardGameCatalog
[INIT] каталог настольных игр запущен
```

### Добавление игры

```
[CRUD] добавлена игра «Каркассон» (id 1)
```

На экране появляется уведомление «Игра «Каркассон» добавлена», статистика пересчитывается, запись сразу попадает в SQLite.

### Проверка года

При вводе буквы в поле «Год»:

```
[BLOCK] год: символ «a»
```

Символ не попадает в поле; в статус-баре показывается причина.

### Фильтр по статистике

```
[FILTER] сложность: Лёгкая
```

Список показывает только лёгкие игры; повторный клик по строке:

```
[FILTER] сложность: все
```

### Импорт CSV

```
[IMPORT] старт: .../sample_games.csv
[IMPORT] готово: вставлено 6, пропущено 0
```

Во время импорта в статус-баре виден прогресс и вращающийся спиннер; интерфейс не блокируется. Кнопка «Отменить импорт» доступна в панели инструментов.

### Экспорт и резервная копия

```
[EXPORT] JSON: .../boardgames_export.json
[EXPORT] CSV: .../boardgames_export.csv
[BACKUP] .../backups/boardgames_20261203_191500.db
```

### SQL-вкладка

```
[SQL] правки сохранены
```

После `submitAll()` список и статистика перечитываются; после «Отменить правки» значения возвращаются к данным базы.

### XML

```
[EXPORT] XML: .../boardgames_export.xml
[IMPORT] XML: 6 игр
```

XML использует потоковые `QXmlStreamWriter`/`QXmlStreamReader`, версию формата и пропуск повреждённых записей.

### Погода

```
[HTTP] GET https://geocoding-api.open-meteo.com/v1/search?...
[HTTP] GET https://api.open-meteo.com/v1/forecast?...
[WEATHER] Москва: -3,4 °C, влажность 82%, Слабый снег
```

На вкладке показывается подсказка: в холод — большая стратегия, в жару — короткие лёгкие игры.

### Сетевой обмен

```
[START] имя «Настольные игры», порт 45454
[HELLO] BoardGames (192.168.1.10:45454)
[SEND] 192.168.1.10:45454 · Игра: Каркассон...
[ACK] доставлено, код 1a2b3c4d
```

### Автосохранение и выход

```
[AUTOSAVE] каталог в SQLite, игр: 6
[SHUTDOWN] cancel -> quit -> wait
```

Все изменения уже находятся в SQLite, поэтому автосохранение лишь подтверждает актуальность и обновляет статус.

## Что изменилось в существующем коде

- `Game` расширен полями `id`, `year`, `rating`; данные больше не теряются при перезапуске.
- `QList<Game>` остаётся моделью для списка, но заполняется из `GameRepository`, а не только из формы.
- `QStringListModel` и `GameDelegate` из ЛР5 сохранены — список по-прежнему строится на Model-View.
- `MainWindow` получил вкладки, поиск, статистику, фоновый импорт, файловые операции и SQL-модель.
- `BoardGameCatalog.pro` дополнен модулями `sql` и `network`, новыми исходниками; добавлен `CMakeLists.txt`.
- Автосохранение из этапа 1 сохранено как таймер, но фактическое хранение теперь в SQLite: каждая CRUD-операция сразу пишется в базу.
- Для журнала задан `QT_MESSAGELOGCONTEXT`; `Logger` пишет `logs/app.log` с контекстом.
- `PlatformServices` добавляет трей и отчёты о платформе, `GameShare` — UDP-обмен, `WeatherClient` — HTTP-погоду.
- Валидатор названия и `Q_ASSERT_X` в репозитории усиливают проверку данных.

## Проверка

Проект собран в Release на Qt 6.11.2 / MinGW 13.1 без предупреждений компилятора. Проверены:

- запуск и создание схемы SQLite;
- добавление, удаление, очистка и пакетная вставка игр;
- фильтрация по названию и сложности;
- импорт CSV в фоновом потоке (включая отмену и завершение);
- экспорт/импорт JSON и XML, экспорт CSV и `VACUUM INTO` для резервной копии;
- сохранение и отмена правок `QSqlTableModel`;
- разбор погодного JSON, кэш и протокол UDP (обнаружение, сообщение, ACK);
- корректное завершение фонового потока при выходе.

## План развития

| Этап | Что добавлено |
|------|----------------|
| 1 | Каркас, главное окно, автосохранение — выполнено |
| 2 | Адаптивный интерфейс, Model-View, делегат — выполнено |
| 3 | Кастомный виджет (`QPainter`), анимации — выполнено (ЛР6, ЛР8) |
| 4 | SQLite, JSON/CSV/XML, файловые операции — выполнено (ЛР10, ЛР11, ЛР14) |
| 5 | Многопоточность, UDP, HTTP — выполнено (ЛР9, ЛР12, ЛР13) |
| 6 | CMake, deploy, кроссплатформенность — выполнено (ЛР16, ЛР17) |

## Ссылка на Git-репозиторий

https://github.com/LeraRepchenko/board-game-catalog
