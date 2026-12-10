#include "mainwindow.h"

#include "catalogio.h"
#include "digitfilter.h"
#include "gameimportworker.h"
#include "gamedelegate.h"
#include "gameshare.h"
#include "hotkeyfilter.h"
#include "logger.h"
#include "notificationwidget.h"
#include "platformservices.h"
#include "shareprotocol.h"
#include "spinnerwidget.h"
#include "statswidget.h"
#include "weatherclient.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDate>
#include <QDateTime>
#include <QDebug>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QFileSystemWatcher>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QHostAddress>
#include <QItemSelectionModel>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListView>
#include <QLocale>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QPushButton>
#include <QSizePolicy>
#include <QSpinBox>
#include <QSplitter>
#include <QSqlError>
#include <QSqlTableModel>
#include <QStatusBar>
#include <QStringConverter>
#include <QStringListModel>
#include <QTabWidget>
#include <QTableView>
#include <QTextEdit>
#include <QTextStream>
#include <QThread>
#include <QTimer>
#include <QToolBar>
#include <QTreeView>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <cstdio>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    qRegisterMetaType<QList<Game>>("QList<Game>");

    setupUi();
    m_toast = new NotificationWidget(centralWidget());

    setupStatusBar();
    setupMenu();
    setupToolBar();
    setupImportThread();
    setupDatabase();
    setupFileTab();
    setupWeatherTab();
    setupShareTab();
    setupAutosave();

    m_hotkeyFilter = new HotkeyFilter(this);
    qApp->installEventFilter(m_hotkeyFilter);
    connect(m_hotkeyFilter, &HotkeyFilter::findRequested,
            this, &MainWindow::onFindRequested);

    m_yearFilter = new DigitFilter(this);
    m_yearEdit->installEventFilter(m_yearFilter);
    connect(m_yearFilter, &DigitFilter::inputBlocked,
            this, &MainWindow::onYearBlocked);

    m_services = new PlatformServices(this);
    connect(m_services, &PlatformServices::showRequested,
            this, &MainWindow::onTrayShow);
    connect(m_services, &PlatformServices::quitRequested,
            this, &MainWindow::onTrayQuit);
    connect(m_services, &PlatformServices::logLine, this, [this](const QString &line) {
        log(line);
    });
    m_services->initTray();

    log(QStringLiteral("[INIT] каталог настольных игр запущен"));
}

MainWindow::~MainWindow()
{
    shutdownImportThread();

    if (m_sqlView)
        m_sqlView->setModel(nullptr);
    delete m_sqlModel;
    m_sqlModel = nullptr;

    log(QStringLiteral("[DESTROY] MainWindow"));
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("Каталог настольных игр — сквозной проект"));
    resize(1180, 760);

    auto *central = new QWidget(this);
    setCentralWidget(central);

    auto *rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(14, 14, 14, 14);
    rootLayout->setSpacing(8);

    // Строка поиска.
    auto *searchRow = new QHBoxLayout();
    searchRow->addWidget(new QLabel(QStringLiteral("Поиск:"), central));
    m_searchEdit = new QLineEdit(central);
    m_searchEdit->setPlaceholderText(QStringLiteral("Название игры…"));
    m_searchEdit->setClearButtonEnabled(true);
    searchRow->addWidget(m_searchEdit, 1);

    auto *resetFiltersButton = new QPushButton(QStringLiteral("Сбросить фильтры"), central);
    searchRow->addWidget(resetFiltersButton);
    rootLayout->addLayout(searchRow);

    connect(m_searchEdit, &QLineEdit::textChanged,
            this, &MainWindow::onSearchChanged);
    connect(resetFiltersButton, &QPushButton::clicked, this, [this] {
        m_difficultyFilter.clear();
        m_stats->clearSelection();
        m_searchEdit->clear();
        applyFilters();
        log(QStringLiteral("[FILTER] фильтры сброшены"));
    });

    auto *splitter = new QSplitter(Qt::Horizontal, central);

    // Левая колонка: форма и список.
    auto *left = new QWidget(splitter);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(8);

    auto *formGroup = new QGroupBox(QStringLiteral("Карточка игры"), left);
    auto *formLayout = new QFormLayout(formGroup);
    formLayout->setContentsMargins(10, 10, 10, 10);
    formLayout->setSpacing(8);

    m_titleEdit = new QLineEdit(formGroup);
    m_titleEdit->setPlaceholderText(QStringLiteral("Название игры"));
    m_titleEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_titleEdit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("^[А-Яа-яЁёA-Za-z0-9][А-Яа-яЁёA-Za-z0-9 \\-':]{1,59}$")),
        m_titleEdit));
    connect(m_titleEdit, &QLineEdit::inputRejected, this, [] {
        qWarning() << "Отклонён ввод в поле «Название игры»";
    });
    formLayout->addRow(QStringLiteral("Название:"), m_titleEdit);

    m_yearEdit = new QLineEdit(formGroup);
    m_yearEdit->setPlaceholderText(QStringLiteral("Год издания, только цифры"));
    m_yearEdit->setMaxLength(4);
    m_yearEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    formLayout->addRow(QStringLiteral("Год:"), m_yearEdit);

    m_playersSpin = new QSpinBox(formGroup);
    m_playersSpin->setRange(1, 20);
    m_playersSpin->setValue(2);
    m_playersSpin->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    auto *playersRow = new QHBoxLayout();
    playersRow->addWidget(m_playersSpin);
    playersRow->addStretch();
    formLayout->addRow(QStringLiteral("Игроков:"), playersRow);

    m_timeSpin = new QSpinBox(formGroup);
    m_timeSpin->setRange(5, 600);
    m_timeSpin->setValue(60);
    m_timeSpin->setSuffix(QStringLiteral(" мин"));
    m_timeSpin->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    auto *timeRow = new QHBoxLayout();
    timeRow->addWidget(m_timeSpin);
    timeRow->addStretch();
    formLayout->addRow(QStringLiteral("Время партии:"), timeRow);

    m_difficultyCombo = new QComboBox(formGroup);
    m_difficultyCombo->addItems({QStringLiteral("Лёгкая"),
                                 QStringLiteral("Средняя"),
                                 QStringLiteral("Сложная")});
    m_difficultyCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    formLayout->addRow(QStringLiteral("Сложность:"), m_difficultyCombo);

    m_ratingSpin = new QSpinBox(formGroup);
    m_ratingSpin->setRange(0, 5);
    m_ratingSpin->setValue(0);
    m_ratingSpin->setSpecialValueText(QStringLiteral("Без оценки"));
    m_ratingSpin->setSuffix(QStringLiteral(" ★"));
    m_ratingSpin->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    auto *ratingRow = new QHBoxLayout();
    ratingRow->addWidget(m_ratingSpin);
    ratingRow->addStretch();
    formLayout->addRow(QStringLiteral("Оценка:"), ratingRow);

    m_descriptionEdit = new QTextEdit(formGroup);
    m_descriptionEdit->setPlaceholderText(QStringLiteral("Описание игры…"));
    m_descriptionEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_descriptionEdit->setMaximumHeight(110);
    formLayout->addRow(QStringLiteral("Описание:"), m_descriptionEdit);

    leftLayout->addWidget(formGroup);

    auto *listGroup = new QGroupBox(QStringLiteral("Список игр"), left);
    auto *listLayout = new QVBoxLayout(listGroup);
    listLayout->setContentsMargins(8, 8, 8, 8);

    m_gameList = new QListView(listGroup);
    m_gameModel = new QStringListModel(this);
    m_gameList->setModel(m_gameModel);
    m_gameList->setItemDelegate(new GameDelegate(m_gameList));
    m_gameList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_gameList->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_gameList->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    listLayout->addWidget(m_gameList);
    leftLayout->addWidget(listGroup, 1);

    splitter->addWidget(left);

    // Правая колонка: вкладки.
    m_rightTabs = new QTabWidget(splitter);

    // Статистика (ЛР6).
    auto *statsPage = new QWidget(m_rightTabs);
    auto *statsLayout = new QVBoxLayout(statsPage);
    m_stats = new StatsWidget(statsPage);
    statsLayout->addWidget(m_stats, 1);

    m_dbInfoLabel = new QLabel(statsPage);
    m_dbInfoLabel->setWordWrap(true);
    m_dbInfoLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    statsLayout->addWidget(m_dbInfoLabel);

    m_rightTabs->addTab(statsPage, QStringLiteral("Статистика"));

    // SQL-таблица (ЛР11).
    auto *sqlPage = new QWidget(m_rightTabs);
    auto *sqlLayout = new QVBoxLayout(sqlPage);
    m_sqlView = new QTableView(sqlPage);
    m_sqlView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_sqlView->setAlternatingRowColors(true);
    m_sqlView->horizontalHeader()->setStretchLastSection(true);
    sqlLayout->addWidget(m_sqlView, 1);

    auto *sqlButtons = new QHBoxLayout();
    auto *sqlSubmitButton = new QPushButton(QStringLiteral("Сохранить правки"), sqlPage);
    auto *sqlRevertButton = new QPushButton(QStringLiteral("Отменить правки"), sqlPage);
    auto *sqlRefreshButton = new QPushButton(QStringLiteral("Обновить"), sqlPage);
    sqlButtons->addWidget(sqlSubmitButton);
    sqlButtons->addWidget(sqlRevertButton);
    sqlButtons->addWidget(sqlRefreshButton);
    sqlButtons->addStretch();
    sqlLayout->addLayout(sqlButtons);

    connect(sqlSubmitButton, &QPushButton::clicked, this, &MainWindow::onSqlSubmit);
    connect(sqlRevertButton, &QPushButton::clicked, this, &MainWindow::onSqlRevert);
    connect(sqlRefreshButton, &QPushButton::clicked, this, [this] {
        refreshSqlModel(true);
        log(QStringLiteral("[SQL] таблица перечитана"));
    });

    m_rightTabs->addTab(sqlPage, QStringLiteral("База данных"));

    // Файлы проекта (ЛР10).
    auto *filesPage = new QWidget(m_rightTabs);
    auto *filesLayout = new QVBoxLayout(filesPage);
    m_fileTree = new QTreeView(filesPage);
    m_fileTree->setAlternatingRowColors(true);
    filesLayout->addWidget(m_fileTree, 1);

    m_fileInfoLabel = new QLabel(filesPage);
    m_fileInfoLabel->setWordWrap(true);
    m_fileInfoLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    filesLayout->addWidget(m_fileInfoLabel);

    auto *fileButtons = new QHBoxLayout();
    auto *fileRefreshButton = new QPushButton(QStringLiteral("Обновить"), filesPage);
    auto *backupButton = new QPushButton(QStringLiteral("Резервная копия"), filesPage);
    auto *openDirButton = new QPushButton(QStringLiteral("Открыть папку"), filesPage);
    fileButtons->addWidget(fileRefreshButton);
    fileButtons->addWidget(backupButton);
    fileButtons->addWidget(openDirButton);
    fileButtons->addStretch();
    filesLayout->addLayout(fileButtons);

    connect(fileRefreshButton, &QPushButton::clicked, this, &MainWindow::refreshFileTree);
    connect(backupButton, &QPushButton::clicked, this, &MainWindow::onBackup);
    connect(openDirButton, &QPushButton::clicked, this, &MainWindow::onOpenDataDir);

    m_rightTabs->addTab(filesPage, QStringLiteral("Файлы"));

    splitter->addWidget(m_rightTabs);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    rootLayout->addWidget(splitter, 1);

    // Нижняя панель действий.
    auto *buttonRow = new QHBoxLayout();
    m_addButton = new QPushButton(QStringLiteral("Добавить"), central);
    auto *deleteButton = new QPushButton(QStringLiteral("Удалить"), central);
    auto *saveButton = new QPushButton(QStringLiteral("Сохранить"), central);
    m_clearButton = new QPushButton(QStringLiteral("Очистить всё"), central);
    auto *settingsButton = new QPushButton(QStringLiteral("Настройки"), central);

    buttonRow->addWidget(m_addButton);
    buttonRow->addWidget(deleteButton);
    buttonRow->addWidget(saveButton);
    buttonRow->addWidget(m_clearButton);
    buttonRow->addWidget(settingsButton);
    buttonRow->addStretch();
    rootLayout->addLayout(buttonRow);

    connect(m_addButton, &QPushButton::clicked, this, &MainWindow::onAddGame);
    connect(deleteButton, &QPushButton::clicked, this, &MainWindow::onDelete);
    connect(saveButton, &QPushButton::clicked, this, &MainWindow::onSave);
    connect(m_clearButton, &QPushButton::clicked, this, &MainWindow::onClearAll);
    connect(settingsButton, &QPushButton::clicked, this, &MainWindow::onSettings);

    m_searchEdit->setFocus();
}

void MainWindow::setupMenu()
{
    QMenu *fileMenu = menuBar()->addMenu(QStringLiteral("&Файл"));

    m_addAction = new QAction(QStringLiteral("Добавить игру"), this);
    m_addAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+N")));
    m_addAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(m_addAction, &QAction::triggered, this, &MainWindow::onAddGame);
    fileMenu->addAction(m_addAction);

    m_saveAction = new QAction(QStringLiteral("Сохранить"), this);
    m_saveAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+S")));
    m_saveAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(m_saveAction, &QAction::triggered, this, &MainWindow::onSave);
    fileMenu->addAction(m_saveAction);

    fileMenu->addSeparator();

    m_importCsvAction = new QAction(QStringLiteral("Импорт CSV…"), this);
    m_importCsvAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+O")));
    m_importCsvAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(m_importCsvAction, &QAction::triggered, this, &MainWindow::onImportCsv);
    fileMenu->addAction(m_importCsvAction);

    m_exportJsonAction = new QAction(QStringLiteral("Экспорт JSON…"), this);
    m_exportJsonAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+E")));
    m_exportJsonAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(m_exportJsonAction, &QAction::triggered, this, &MainWindow::onExportJson);
    fileMenu->addAction(m_exportJsonAction);

    m_exportCsvAction = new QAction(QStringLiteral("Экспорт CSV…"), this);
    connect(m_exportCsvAction, &QAction::triggered, this, &MainWindow::onExportCsv);
    fileMenu->addAction(m_exportCsvAction);

    m_importJsonAction = new QAction(QStringLiteral("Импорт JSON…"), this);
    connect(m_importJsonAction, &QAction::triggered, this, &MainWindow::onImportJson);
    fileMenu->addAction(m_importJsonAction);

    m_exportXmlAction = new QAction(QStringLiteral("Экспорт XML…"), this);
    connect(m_exportXmlAction, &QAction::triggered, this, &MainWindow::onExportXml);
    fileMenu->addAction(m_exportXmlAction);

    m_importXmlAction = new QAction(QStringLiteral("Импорт XML…"), this);
    connect(m_importXmlAction, &QAction::triggered, this, &MainWindow::onImportXml);
    fileMenu->addAction(m_importXmlAction);

    m_backupAction = new QAction(QStringLiteral("Резервная копия"), this);
    connect(m_backupAction, &QAction::triggered, this, &MainWindow::onBackup);
    fileMenu->addAction(m_backupAction);

    fileMenu->addSeparator();

    m_exitAction = new QAction(QStringLiteral("Выход"), this);
    m_exitAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Q")));
    m_exitAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(m_exitAction, &QAction::triggered, this, &MainWindow::close);
    fileMenu->addAction(m_exitAction);

    QMenu *editMenu = menuBar()->addMenu(QStringLiteral("&Правка"));

    m_deleteAction = new QAction(QStringLiteral("Удалить игру"), this);
    m_deleteAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+D")));
    m_deleteAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(m_deleteAction, &QAction::triggered, this, &MainWindow::onDelete);
    editMenu->addAction(m_deleteAction);

    m_clearAction = new QAction(QStringLiteral("Очистить каталог"), this);
    connect(m_clearAction, &QAction::triggered, this, &MainWindow::onClearAll);
    editMenu->addAction(m_clearAction);

    editMenu->addSeparator();

    m_findAction = new QAction(QStringLiteral("Поиск"), this);
    m_findAction->setToolTip(QStringLiteral("Ctrl+F"));
    connect(m_findAction, &QAction::triggered, this, &MainWindow::focusSearch);
    editMenu->addAction(m_findAction);

    m_cancelImportAction = new QAction(QStringLiteral("Отменить импорт"), this);
    connect(m_cancelImportAction, &QAction::triggered, this, &MainWindow::onCancelImport);
    m_cancelImportAction->setEnabled(false);
    editMenu->addAction(m_cancelImportAction);

    QMenu *helpMenu = menuBar()->addMenu(QStringLiteral("&Справка"));
    QAction *aboutAction = helpMenu->addAction(QStringLiteral("О программе"));
    connect(aboutAction, &QAction::triggered, this, &MainWindow::onAbout);
    QAction *platformAction = helpMenu->addAction(QStringLiteral("Сведения о платформе"));
    connect(platformAction, &QAction::triggered, this, &MainWindow::showPlatformInfo);
    QAction *trayAction = helpMenu->addAction(QStringLiteral("Свернуть в трей"));
    connect(trayAction, &QAction::triggered, this, &MainWindow::hideToTray);

    m_busyActions = {m_addAction, m_deleteAction, m_saveAction, m_clearAction,
                     m_importCsvAction, m_exportJsonAction, m_exportCsvAction,
                     m_importJsonAction, m_exportXmlAction, m_importXmlAction,
                     m_backupAction};
}

void MainWindow::setupToolBar()
{
    QToolBar *toolbar = addToolBar(QStringLiteral("Главная"));
    toolbar->setMovable(false);
    toolbar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    toolbar->addAction(m_addAction);
    toolbar->addAction(m_deleteAction);
    toolbar->addAction(m_saveAction);
    toolbar->addSeparator();
    toolbar->addAction(m_importCsvAction);
    toolbar->addAction(m_exportJsonAction);
    toolbar->addAction(m_exportXmlAction);
    toolbar->addAction(m_backupAction);
    toolbar->addSeparator();
    toolbar->addAction(m_cancelImportAction);
}

void MainWindow::setupStatusBar()
{
    statusBar()->showMessage(QStringLiteral("Готово."));

    m_spinner = new SpinnerWidget(this);
    m_spinner->setFixedSize(22, 22);
    statusBar()->addPermanentWidget(m_spinner);

    m_progress = new QProgressBar(this);
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    m_progress->setFixedWidth(180);
    m_progress->hide();
    statusBar()->addPermanentWidget(m_progress);
}

void MainWindow::setupAutosave()
{
    m_autosaveTimer = new QTimer(this);
    m_autosaveTimer->setInterval(60 * 1000);
    connect(m_autosaveTimer, &QTimer::timeout, this, &MainWindow::onAutosave);
    m_autosaveTimer->start();
    log(QStringLiteral("[TIMER] автосохранение запущено (интервал 60 сек)"));
}

void MainWindow::setupDatabase()
{
    QString error;
    if (!m_repository.open(&error) || !m_repository.ensureSchema(&error)) {
        QMessageBox::critical(this, QStringLiteral("База данных"), error);
        log(QStringLiteral("[DB] ошибка: %1").arg(error));
        return;
    }

    m_dbReady = true;

    m_sqlModel = new QSqlTableModel(this, m_repository.connection());
    m_sqlModel->setTable(QStringLiteral("games"));
    m_sqlModel->setEditStrategy(QSqlTableModel::OnManualSubmit);
    m_sqlModel->setHeaderData(0, Qt::Horizontal, QStringLiteral("Код"));
    m_sqlModel->setHeaderData(1, Qt::Horizontal, QStringLiteral("Название"));
    m_sqlModel->setHeaderData(2, Qt::Horizontal, QStringLiteral("Игроки"));
    m_sqlModel->setHeaderData(3, Qt::Horizontal, QStringLiteral("Время"));
    m_sqlModel->setHeaderData(4, Qt::Horizontal, QStringLiteral("Сложность"));
    m_sqlModel->setHeaderData(5, Qt::Horizontal, QStringLiteral("Год"));
    m_sqlModel->setHeaderData(6, Qt::Horizontal, QStringLiteral("Оценка"));
    m_sqlModel->setHeaderData(7, Qt::Horizontal, QStringLiteral("Описание"));
    m_sqlModel->setSort(1, Qt::AscendingOrder);
    m_sqlModel->select();

    m_sqlView->setModel(m_sqlModel);
    m_sqlView->setColumnHidden(0, true);
    m_sqlView->setColumnWidth(1, 170);
    m_sqlView->setColumnWidth(2, 70);
    m_sqlView->setColumnWidth(3, 70);
    m_sqlView->setColumnWidth(4, 90);
    m_sqlView->setColumnWidth(5, 60);
    m_sqlView->setColumnWidth(6, 60);
    m_sqlView->setSortingEnabled(true);

    reloadGames();
    refreshDbInfo();
    log(QStringLiteral("[DB] SQLite готов: %1").arg(m_repository.path()));
}

void MainWindow::setupImportThread()
{
    m_importThread = new QThread(this);
    m_importWorker = new GameImportWorker();
    m_importWorker->moveToThread(m_importThread);

    connect(m_importThread, &QThread::finished,
            m_importWorker, &QObject::deleteLater);
    connect(this, &MainWindow::startCsvImport,
            m_importWorker, &GameImportWorker::parseCsv);

    connect(m_importWorker, &GameImportWorker::progressChanged,
            this, &MainWindow::onImportProgress, Qt::QueuedConnection);
    connect(m_importWorker, &GameImportWorker::finished,
            this, &MainWindow::onImportFinished, Qt::QueuedConnection);
    connect(m_importWorker, &GameImportWorker::errorOccurred,
            this, &MainWindow::onImportError, Qt::QueuedConnection);
    connect(m_importWorker, &GameImportWorker::cancelled,
            this, &MainWindow::onImportCancelled, Qt::QueuedConnection);

    m_importThread->start();
    log(QStringLiteral("[IMPORT] рабочий поток запущен"));
}

void MainWindow::setupFileTab()
{
    const QString directory = CatalogIO::dataDirectory();

    m_fileModel = new QFileSystemModel(this);
    m_fileModel->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);
    m_fileModel->setRootPath(directory);

    m_fileTree->setModel(m_fileModel);
    m_fileTree->setRootIndex(m_fileModel->index(directory));
    m_fileTree->hideColumn(2); // тип
    m_fileTree->setColumnWidth(0, 230);
    m_fileTree->setColumnWidth(1, 90);
    m_fileTree->setColumnWidth(3, 140);

    connect(m_fileTree->selectionModel(), &QItemSelectionModel::currentChanged,
            this, &MainWindow::onFileSelectionChanged);

    m_fileInfoLabel->setText(CatalogIO::formatFileInfo(directory));

    m_dataWatcher = new QFileSystemWatcher(this);
    if (m_dataWatcher->addPath(directory)) {
        connect(m_dataWatcher, &QFileSystemWatcher::directoryChanged,
                this, &MainWindow::onDataDirectoryChanged);
        log(QStringLiteral("[WATCH] наблюдение за каталогом данных: %1").arg(directory));
    }
}

void MainWindow::setupWeatherTab()
{
    auto *page = new QWidget(m_rightTabs);
    auto *layout = new QVBoxLayout(page);

    auto *cityRow = new QHBoxLayout();
    m_weatherCity = new QLineEdit(page);
    m_weatherCity->setPlaceholderText(QStringLiteral("Город, например Москва"));
    m_weatherCity->setText(QStringLiteral("Москва"));
    m_weatherFetchBtn = new QPushButton(QStringLiteral("Узнать погоду"), page);
    m_weatherCacheBtn = new QPushButton(QStringLiteral("Из кэша"), page);
    cityRow->addWidget(new QLabel(QStringLiteral("Город:"), page));
    cityRow->addWidget(m_weatherCity, 1);
    cityRow->addWidget(m_weatherFetchBtn);
    cityRow->addWidget(m_weatherCacheBtn);
    layout->addLayout(cityRow);

    m_weatherHeadline = new QLabel(QStringLiteral("Погода не загружена"), page);
    m_weatherHeadline->setStyleSheet(QStringLiteral("font-size:18px; font-weight:bold;"));
    m_weatherHeadline->setWordWrap(true);
    layout->addWidget(m_weatherHeadline);

    m_weatherDetails = new QLabel(page);
    m_weatherDetails->setWordWrap(true);
    layout->addWidget(m_weatherDetails);

    m_weatherSource = new QLabel(page);
    m_weatherSource->setWordWrap(true);
    layout->addWidget(m_weatherSource);

    m_weatherAdvice = new QLabel(page);
    m_weatherAdvice->setWordWrap(true);
    m_weatherAdvice->setStyleSheet(QStringLiteral("QLabel { background:#f0f4fa; padding:8px; }"));
    layout->addWidget(m_weatherAdvice);
    layout->addStretch();

    connect(m_weatherFetchBtn, &QPushButton::clicked,
            this, &MainWindow::onWeatherRequest);
    connect(m_weatherCacheBtn, &QPushButton::clicked,
            this, &MainWindow::onWeatherFromCache);

    m_rightTabs->addTab(page, QStringLiteral("Погода"));

    m_weather = new WeatherClient(this);
    connect(m_weather, &WeatherClient::weatherReceived,
            this, &MainWindow::onWeatherReceived);
    connect(m_weather, &WeatherClient::requestFailed,
            this, &MainWindow::onWeatherFailed);
    connect(m_weather, &WeatherClient::stageChanged, this, [this](const QString &stage) {
        statusBar()->showMessage(stage, 3000);
    });
    connect(m_weather, &WeatherClient::logLine, this, [this](const QString &line) {
        log(line);
    });
}

void MainWindow::setupShareTab()
{
    auto *page = new QWidget(m_rightTabs);
    auto *layout = new QVBoxLayout(page);

    auto *settingsRow = new QHBoxLayout();
    m_shareNameEdit = new QLineEdit(page);
    m_shareNameEdit->setText(QStringLiteral("Настольные игры"));
    m_sharePortSpin = new QSpinBox(page);
    m_sharePortSpin->setRange(1024, 65535);
    m_sharePortSpin->setValue(ShareProtocol::kDefaultChatPort);
    m_shareStartBtn = new QPushButton(QStringLiteral("Запустить"), page);
    m_shareStopBtn = new QPushButton(QStringLiteral("Остановить"), page);
    m_shareDiscoverBtn = new QPushButton(QStringLiteral("Найти соседей"), page);
    settingsRow->addWidget(new QLabel(QStringLiteral("Имя:"), page));
    settingsRow->addWidget(m_shareNameEdit, 1);
    settingsRow->addWidget(new QLabel(QStringLiteral("Порт:"), page));
    settingsRow->addWidget(m_sharePortSpin);
    settingsRow->addWidget(m_shareStartBtn);
    settingsRow->addWidget(m_shareStopBtn);
    settingsRow->addWidget(m_shareDiscoverBtn);
    layout->addLayout(settingsRow);

    m_sharePeers = new QListWidget(page);
    m_sharePeers->setMaximumHeight(100);
    layout->addWidget(new QLabel(QStringLiteral("Соседи в сети"), page));
    layout->addWidget(m_sharePeers);

    auto *targetRow = new QHBoxLayout();
    m_shareTargetEdit = new QLineEdit(page);
    m_shareTargetEdit->setPlaceholderText(QStringLiteral("IP адресата"));
    m_shareTargetPort = new QSpinBox(page);
    m_shareTargetPort->setRange(1024, 65535);
    m_shareTargetPort->setValue(ShareProtocol::kDefaultChatPort);
    targetRow->addWidget(new QLabel(QStringLiteral("Адресат:"), page));
    targetRow->addWidget(m_shareTargetEdit, 1);
    targetRow->addWidget(m_shareTargetPort);
    layout->addLayout(targetRow);

    auto *messageRow = new QHBoxLayout();
    m_shareMessageEdit = new QLineEdit(page);
    m_shareMessageEdit->setPlaceholderText(QStringLiteral("Текст сообщения или игры"));
    m_shareSendTextBtn = new QPushButton(QStringLiteral("Отправить текст"), page);
    m_shareSendGameBtn = new QPushButton(QStringLiteral("Отправить игру"), page);
    messageRow->addWidget(m_shareMessageEdit, 1);
    messageRow->addWidget(m_shareSendTextBtn);
    messageRow->addWidget(m_shareSendGameBtn);
    layout->addLayout(messageRow);

    m_shareLog = new QPlainTextEdit(page);
    m_shareLog->setReadOnly(true);
    m_shareLog->setPlaceholderText(QStringLiteral("Журнал обмена по UDP"));
    layout->addWidget(m_shareLog, 1);

    m_rightTabs->addTab(page, QStringLiteral("Сеть"));

    m_share = new GameShare(this);
    connect(m_shareStartBtn, &QPushButton::clicked, this, &MainWindow::onShareStart);
    connect(m_shareStopBtn, &QPushButton::clicked, this, &MainWindow::onShareStop);
    connect(m_shareDiscoverBtn, &QPushButton::clicked, this, &MainWindow::onShareDiscover);
    connect(m_shareSendTextBtn, &QPushButton::clicked, this, &MainWindow::onShareSendText);
    connect(m_shareSendGameBtn, &QPushButton::clicked, this, &MainWindow::onShareSendGame);
    connect(m_share, &GameShare::peerFound, this, &MainWindow::onSharePeerFound);
    connect(m_share, &GameShare::peerLeft, this, &MainWindow::onSharePeerLeft);
    connect(m_share, &GameShare::messageReceived,
            this, &MainWindow::onShareMessageReceived);
    connect(m_share, &GameShare::deliveryConfirmed,
            this, &MainWindow::onShareDeliveryConfirmed);
    connect(m_share, &GameShare::networkError, this, [this](const QString &message) {
        onShareLog(QStringLiteral("[ERROR] %1").arg(message));
    });
    connect(m_share, &GameShare::logLine, this, &MainWindow::onShareLog);

    m_shareStopBtn->setEnabled(false);
    m_shareDiscoverBtn->setEnabled(false);
    m_shareSendTextBtn->setEnabled(false);
    m_shareSendGameBtn->setEnabled(false);
}

void MainWindow::reloadGames()
{
    if (!m_dbReady)
        return;

    QString error;
    const QList<Game> games = m_repository.allGames(&error);
    if (!error.isEmpty()) {
        log(QStringLiteral("[DB] %1").arg(error));
        statusBar()->showMessage(error, 5000);
        return;
    }

    m_games = games;
    refreshStats();

    if (m_difficultyFilter != m_stats->selectedDifficulty())
        m_difficultyFilter = m_stats->selectedDifficulty();

    applyFilters();
    refreshDbInfo();
    refreshSqlModel(false);
}

void MainWindow::applyFilters()
{
    const QString needle = m_searchEdit ? m_searchEdit->text().trimmed() : QString();
    m_visibleGames.clear();

    for (const Game &game : m_games) {
        if (!m_difficultyFilter.isEmpty() && game.difficulty != m_difficultyFilter)
            continue;
        if (!needle.isEmpty() && !game.title.contains(needle, Qt::CaseInsensitive))
            continue;
        m_visibleGames.append(game);
    }

    updateGameList();
    statusBar()->showMessage(
        QStringLiteral("Показано %1 из %2").arg(m_visibleGames.size()).arg(m_games.size()),
        3000);
}

void MainWindow::updateGameList()
{
    QStringList items;
    for (const Game &game : m_visibleGames) {
        const QString year = game.year > 0 ? QString::number(game.year) : QStringLiteral("—");
        items << QStringLiteral("%1  |  %2  |  %3 игроков  |  %4 мин  |  %5  |  %6")
                     .arg(game.title, year)
                     .arg(game.players)
                     .arg(game.timeMinutes)
                     .arg(game.difficulty, stars(game.rating));
    }
    m_gameModel->setStringList(items);
}

QString MainWindow::stars(int rating)
{
    const int value = qBound(0, rating, 5);
    return QStringLiteral("★").repeated(value) + QStringLiteral("☆").repeated(5 - value);
}

void MainWindow::refreshStats()
{
    if (m_stats)
        m_stats->setGames(m_games);
}

void MainWindow::refreshDbInfo()
{
    if (!m_dbInfoLabel)
        return;

    if (!m_dbReady) {
        m_dbInfoLabel->setText(QStringLiteral("SQLite: база не подключена"));
        return;
    }

    const QFileInfo info(m_repository.path());
    m_dbInfoLabel->setText(
        QStringLiteral("SQLite: %1\nИгр в базе: %2\nФайл: %3 (%4)")
            .arg(m_repository.path())
            .arg(m_repository.count())
            .arg(info.fileName(), QLocale().formattedDataSize(info.size())));
}

void MainWindow::refreshSqlModel(bool force)
{
    if (!m_sqlModel)
        return;
    if (!force && m_sqlModel->isDirty())
        return;
    m_sqlModel->select();
}

void MainWindow::refreshFileTree()
{
    if (!m_fileModel)
        return;
    const QString directory = CatalogIO::dataDirectory();
    m_fileModel->setRootPath(directory);
    m_fileTree->setRootIndex(m_fileModel->index(directory));
    m_fileInfoLabel->setText(CatalogIO::formatFileInfo(directory));
}

void MainWindow::clearForm()
{
    m_titleEdit->clear();
    m_yearEdit->clear();
    m_playersSpin->setValue(2);
    m_timeSpin->setValue(60);
    m_difficultyCombo->setCurrentIndex(0);
    m_ratingSpin->setValue(0);
    m_descriptionEdit->clear();
    m_titleEdit->setFocus();
}

bool MainWindow::readForm(Game *game, QString *error) const
{
    if (!game)
        return false;
    if (error)
        error->clear();

    const QString title = m_titleEdit->text().trimmed();
    if (title.isEmpty()) {
        if (error)
            *error = QStringLiteral("Введите название игры.");
        return false;
    }

    int year = 0;
    const QString yearText = m_yearEdit->text().trimmed();
    if (!yearText.isEmpty()) {
        bool ok = false;
        year = yearText.toInt(&ok);
        const int maxYear = QDate::currentDate().year() + 1;
        if (!ok || year < 1900 || year > maxYear) {
            if (error)
                *error = QStringLiteral("Год должен быть числом от 1900 до %1.").arg(maxYear);
            return false;
        }
    }

    game->id = -1;
    game->title = title;
    game->year = year;
    game->players = m_playersSpin->value();
    game->timeMinutes = m_timeSpin->value();
    game->difficulty = m_difficultyCombo->currentText();
    game->rating = m_ratingSpin->value();
    game->description = m_descriptionEdit->toPlainText().trimmed();
    return true;
}

bool MainWindow::currentGame(Game *game) const
{
    if (!game)
        return false;
    const QModelIndex current = m_gameList->currentIndex();
    if (!current.isValid() || current.row() < 0 || current.row() >= m_visibleGames.size())
        return false;
    *game = m_visibleGames.at(current.row());
    return true;
}

void MainWindow::selectGameById(int id)
{
    for (int row = 0; row < m_visibleGames.size(); ++row) {
        if (m_visibleGames.at(row).id == id) {
            const QModelIndex index = m_gameModel->index(row, 0);
            m_gameList->setCurrentIndex(index);
            m_gameList->scrollTo(index);
            return;
        }
    }
}

void MainWindow::showToast(const QString &text)
{
    if (m_toast)
        m_toast->showAnimated(text);
    if (m_services)
        m_services->notify(QStringLiteral("BoardGameCatalog"), text);
}

void MainWindow::log(const QString &message)
{
    qInfo().noquote() << message;
}

void MainWindow::onAddGame()
{
    if (!m_dbReady || m_importing)
        return;

    Game game;
    QString error;
    if (!readForm(&game, &error)) {
        QMessageBox::warning(this, QStringLiteral("Проверка данных"), error);
        log(QStringLiteral("[VALIDATION] %1").arg(error));
        return;
    }

    int id = -1;
    if (!m_repository.addGame(game, &id, &error)) {
        QMessageBox::warning(this, QStringLiteral("Ошибка базы данных"), error);
        log(QStringLiteral("[DB] %1").arg(error));
        return;
    }

    reloadGames();
    selectGameById(id);
    clearForm();
    showToast(QStringLiteral("Игра «%1» добавлена").arg(game.title));
    log(QStringLiteral("[CRUD] добавлена игра «%1» (id %2)").arg(game.title).arg(id));
}

void MainWindow::onDelete()
{
    if (!m_dbReady || m_importing)
        return;

    Game game;
    if (!currentGame(&game)) {
        QMessageBox::warning(this, QStringLiteral("Удаление"),
                             QStringLiteral("Выберите игру в списке."));
        return;
    }

    if (QMessageBox::question(this, QStringLiteral("Удаление"),
                              QStringLiteral("Удалить игру «%1»?").arg(game.title))
        != QMessageBox::Yes)
        return;

    QString error;
    if (!m_repository.removeGame(game.id, &error)) {
        QMessageBox::warning(this, QStringLiteral("Ошибка базы данных"), error);
        return;
    }

    reloadGames();
    showToast(QStringLiteral("Игра «%1» удалена").arg(game.title));
    log(QStringLiteral("[CRUD] удалена игра «%1»").arg(game.title));
}

void MainWindow::onClearAll()
{
    if (!m_dbReady || m_importing)
        return;
    if (m_games.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Каталог"),
                                 QStringLiteral("Каталог уже пуст."));
        return;
    }

    if (QMessageBox::question(this, QStringLiteral("Очистка"),
                              QStringLiteral("Удалить все игры из каталога?"))
        != QMessageBox::Yes)
        return;

    QString error;
    if (!m_repository.clearAll(&error)) {
        QMessageBox::warning(this, QStringLiteral("Ошибка базы данных"), error);
        return;
    }

    reloadGames();
    showToast(QStringLiteral("Каталог очищен"));
    log(QStringLiteral("[CRUD] каталог очищен"));
}

void MainWindow::onSave()
{
    if (!m_dbReady || m_importing)
        return;

    if (m_sqlModel && m_sqlModel->isDirty()) {
        if (!m_sqlModel->submitAll()) {
            QMessageBox::warning(this, QStringLiteral("Сохранение"),
                                 m_sqlModel->lastError().text());
            return;
        }
        m_sqlModel->select();
        reloadGames();
    }

    refreshDbInfo();
    showToast(QStringLiteral("Каталог сохранён в SQLite"));
    statusBar()->showMessage(QStringLiteral("Сохранено в SQLite"), 3000);
    log(QStringLiteral("[SAVE] каталог сохранён, игр: %1").arg(m_games.size()));
}

void MainWindow::onSettings()
{
    const QString text =
        QStringLiteral("Каталог настольных игр\n\n"
                       "База данных:\n%1\n\n"
                       "Каталог данных:\n%2\n\n"
                       "Экспорт JSON по умолчанию:\n%3\n\n"
                       "Журнал приложения:\n%4\n\n"
                       "Платформа: %5\n\n"
                       "Формат CSV для импорта:\n"
                       "title;players;time;difficulty;year;rating;description")
            .arg(m_dbReady ? m_repository.path() : QStringLiteral("база не подключена"),
                 CatalogIO::dataDirectory(),
                 CatalogIO::defaultJsonPath(),
                 Logger::filePath(),
                 PlatformServices::platformName());
    QMessageBox::information(this, QStringLiteral("Настройки"), text);
}

void MainWindow::onExit()
{
    close();
}

void MainWindow::onAutosave()
{
    const QString message = QStringLiteral("[AUTOSAVE] каталог в SQLite, игр: %1")
                                .arg(m_dbReady ? m_repository.count() : 0);
    log(message);
    statusBar()->showMessage(QStringLiteral("Автосохранение: данные в SQLite"), 3000);
}

void MainWindow::onSearchChanged(const QString & /*text*/)
{
    applyFilters();
}

void MainWindow::onStatsDifficultyClicked(const QString &difficulty)
{
    m_difficultyFilter = difficulty;
    applyFilters();
    log(difficulty.isEmpty()
            ? QStringLiteral("[FILTER] сложность: все")
            : QStringLiteral("[FILTER] сложность: %1").arg(difficulty));
}

void MainWindow::onFindRequested()
{
    focusSearch();
}

void MainWindow::focusSearch()
{
    m_searchEdit->setFocus();
    m_searchEdit->selectAll();
}

void MainWindow::onYearBlocked(const QString &reason)
{
    statusBar()->showMessage(QStringLiteral("Год: %1").arg(reason), 3000);
    log(QStringLiteral("[BLOCK] год: %1").arg(reason));
}

void MainWindow::onImportCsv()
{
    if (!m_dbReady || m_importing)
        return;

    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Импорт CSV"), CatalogIO::dataDirectory(),
        QStringLiteral("CSV (*.csv);;Все файлы (*)"));
    if (path.isEmpty())
        return;

    m_importing = true;
    setImportBusy(true);
    m_progress->setValue(0);
    m_progress->show();
    m_spinner->startSpin();
    m_spinner->fadeIn();
    statusBar()->showMessage(QStringLiteral("Импорт CSV: %1").arg(QFileInfo(path).fileName()));

    log(QStringLiteral("[IMPORT] старт: %1").arg(path));
    emit startCsvImport(path);
}

void MainWindow::onImportProgress(int percent)
{
    if (!m_importing)
        return;
    m_progress->setValue(percent);
    statusBar()->showMessage(QStringLiteral("Импорт CSV: %1%").arg(percent));
}

void MainWindow::onImportFinished(const QList<Game> &games, int skipped)
{
    if (!m_importing)
        return;

    int inserted = 0;
    QString error;
    if (!m_repository.bulkInsert(games, &inserted, &error)) {
        QMessageBox::warning(this, QStringLiteral("Импорт CSV"), error);
        log(QStringLiteral("[IMPORT] ошибка: %1").arg(error));
        finishImport();
        return;
    }

    reloadGames();
    refreshFileTree();
    showToast(QStringLiteral("Импортировано %1 игр, пропущено %2")
                  .arg(inserted)
                  .arg(skipped));
    log(QStringLiteral("[IMPORT] готово: вставлено %1, пропущено %2")
            .arg(inserted)
            .arg(skipped));
    finishImport();
}

void MainWindow::onImportError(const QString &message)
{
    if (!m_importing)
        return;
    QMessageBox::warning(this, QStringLiteral("Импорт CSV"), message);
    log(QStringLiteral("[IMPORT] ошибка: %1").arg(message));
    finishImport();
}

void MainWindow::onImportCancelled()
{
    if (!m_importing)
        return;
    showToast(QStringLiteral("Импорт отменён"));
    log(QStringLiteral("[IMPORT] отменён пользователем"));
    finishImport();
}

void MainWindow::onCancelImport()
{
    if (!m_importing || m_importWorker.isNull())
        return;
    m_importWorker->cancel();
    m_cancelImportAction->setEnabled(false);
    statusBar()->showMessage(QStringLiteral("Отмена импорта…"));
    log(QStringLiteral("[IMPORT] запрошена отмена"));
}

void MainWindow::setImportBusy(bool busy)
{
    for (QAction *action : m_busyActions)
        action->setEnabled(!busy);
    m_cancelImportAction->setEnabled(busy);
    if (m_addButton)
        m_addButton->setEnabled(!busy);
    if (m_clearButton)
        m_clearButton->setEnabled(!busy);
}

void MainWindow::finishImport()
{
    m_importing = false;
    m_progress->hide();
    m_spinner->stopSpin();
    m_spinner->fadeOut();
    setImportBusy(false);
    statusBar()->showMessage(QStringLiteral("Импорт завершён"), 3000);
}

void MainWindow::shutdownImportThread()
{
    if (!m_importThread)
        return;

    if (m_importThread->isRunning()) {
        log(QStringLiteral("[SHUTDOWN] cancel -> quit -> wait"));
        if (!m_importWorker.isNull())
            m_importWorker->cancel();
        m_importThread->quit();
        if (!m_importThread->wait(5000)) {
            m_importThread->terminate();
            m_importThread->wait();
        }
    }
    m_importThread = nullptr;
}

void MainWindow::onExportJson()
{
    if (!m_dbReady || m_importing)
        return;

    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Экспорт JSON"), CatalogIO::defaultJsonPath(),
        QStringLiteral("JSON (*.json)"));
    if (path.isEmpty())
        return;

    QString error;
    if (!CatalogIO::exportJson(path, m_games, &error)) {
        QMessageBox::warning(this, QStringLiteral("Экспорт JSON"), error);
        return;
    }

    refreshFileTree();
    m_fileInfoLabel->setText(CatalogIO::formatFileInfo(path));
    showToast(QStringLiteral("Экспорт JSON: %1").arg(QFileInfo(path).fileName()));
    log(QStringLiteral("[EXPORT] JSON: %1").arg(path));
}

void MainWindow::onImportJson()
{
    if (!m_dbReady || m_importing)
        return;

    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Импорт JSON"), CatalogIO::dataDirectory(),
        QStringLiteral("JSON (*.json);;Все файлы (*)"));
    if (path.isEmpty())
        return;

    QList<Game> games;
    QString error;
    if (!CatalogIO::importJson(path, &games, &error)) {
        QMessageBox::warning(this, QStringLiteral("Импорт JSON"), error);
        return;
    }

    int inserted = 0;
    if (!m_repository.bulkInsert(games, &inserted, &error)) {
        QMessageBox::warning(this, QStringLiteral("Импорт JSON"), error);
        return;
    }

    reloadGames();
    refreshFileTree();
    showToast(QStringLiteral("Импортировано %1 игр из JSON").arg(inserted));
    log(QStringLiteral("[IMPORT] JSON: %1 игр").arg(inserted));
}

void MainWindow::onExportCsv()
{
    if (!m_dbReady || m_importing)
        return;

    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Экспорт CSV"), CatalogIO::defaultCsvPath(),
        QStringLiteral("CSV (*.csv)"));
    if (path.isEmpty())
        return;

    QString error;
    if (!CatalogIO::exportCsv(path, m_games, &error)) {
        QMessageBox::warning(this, QStringLiteral("Экспорт CSV"), error);
        return;
    }

    refreshFileTree();
    m_fileInfoLabel->setText(CatalogIO::formatFileInfo(path));
    showToast(QStringLiteral("Экспорт CSV: %1").arg(QFileInfo(path).fileName()));
    log(QStringLiteral("[EXPORT] CSV: %1").arg(path));
}

void MainWindow::onExportXml()
{
    if (!m_dbReady || m_importing)
        return;

    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Экспорт XML"), CatalogIO::defaultXmlPath(),
        QStringLiteral("XML (*.xml)"));
    if (path.isEmpty())
        return;

    QString error;
    if (!CatalogIO::exportXml(path, m_games, &error)) {
        QMessageBox::warning(this, QStringLiteral("Экспорт XML"), error);
        return;
    }

    refreshFileTree();
    m_fileInfoLabel->setText(CatalogIO::formatFileInfo(path));
    showToast(QStringLiteral("Экспорт XML: %1").arg(QFileInfo(path).fileName()));
    log(QStringLiteral("[EXPORT] XML: %1").arg(path));
}

void MainWindow::onImportXml()
{
    if (!m_dbReady || m_importing)
        return;

    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Импорт XML"), CatalogIO::dataDirectory(),
        QStringLiteral("XML (*.xml);;Все файлы (*)"));
    if (path.isEmpty())
        return;

    QList<Game> games;
    QString error;
    if (!CatalogIO::importXml(path, &games, &error)) {
        QMessageBox::warning(this, QStringLiteral("Импорт XML"), error);
        return;
    }

    int inserted = 0;
    if (!m_repository.bulkInsert(games, &inserted, &error)) {
        QMessageBox::warning(this, QStringLiteral("Импорт XML"), error);
        return;
    }

    reloadGames();
    refreshFileTree();
    showToast(QStringLiteral("Импортировано %1 игр из XML").arg(inserted));
    log(QStringLiteral("[IMPORT] XML: %1 игр").arg(inserted));
}

void MainWindow::onBackup()
{
    if (!m_dbReady)
        return;

    QString backupPath;
    QString error;
    if (!CatalogIO::backupDatabase(m_repository.connection(), &backupPath, &error)) {
        QMessageBox::warning(this, QStringLiteral("Резервная копия"), error);
        return;
    }

    refreshFileTree();
    m_fileInfoLabel->setText(CatalogIO::formatFileInfo(backupPath));
    showToast(QStringLiteral("Резервная копия создана"));
    log(QStringLiteral("[BACKUP] %1").arg(backupPath));
}

void MainWindow::onOpenDataDir()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(CatalogIO::dataDirectory()));
}

void MainWindow::onSqlSubmit()
{
    if (!m_sqlModel)
        return;
    if (!m_sqlModel->isDirty()) {
        log(QStringLiteral("[SQL] несохранённых правок нет"));
        return;
    }
    if (!m_sqlModel->submitAll()) {
        QMessageBox::warning(this, QStringLiteral("SQL"),
                             m_sqlModel->lastError().text());
        return;
    }
    m_sqlModel->select();
    reloadGames();
    showToast(QStringLiteral("Правки SQL сохранены"));
    log(QStringLiteral("[SQL] правки сохранены"));
}

void MainWindow::onSqlRevert()
{
    if (!m_sqlModel)
        return;
    m_sqlModel->revertAll();
    m_sqlModel->select();
    reloadGames();
    log(QStringLiteral("[SQL] правки отменены"));
}

void MainWindow::onFileSelectionChanged(const QModelIndex &current,
                                        const QModelIndex & /*previous*/)
{
    if (!m_fileModel || !current.isValid())
        return;
    const QString path = m_fileModel->filePath(current);
    m_fileInfoLabel->setText(CatalogIO::formatFileInfo(path));
}

void MainWindow::onDataDirectoryChanged(const QString &path)
{
    log(QStringLiteral("[WATCH] каталог данных изменён: %1").arg(path));
    refreshFileTree();
}

void MainWindow::onWeatherRequest()
{
    if (!m_weather)
        return;

    const QString city = m_weatherCity->text().trimmed();
    if (city.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Погода"),
                             QStringLiteral("Введите название города."));
        return;
    }

    m_weatherHeadline->setText(QStringLiteral("Загрузка погоды…"));
    m_weatherDetails->clear();
    m_weatherSource->setText(QStringLiteral("Выполняется HTTP-запрос"));
    m_weatherAdvice->clear();
    m_weather->requestWeather(city);
    log(QStringLiteral("[WEATHER] запрос для города %1").arg(city));
}

void MainWindow::onWeatherFromCache()
{
    if (!m_weather)
        return;

    const QString city = m_weatherCity->text().trimmed();
    WeatherData data;
    QString error;
    QDateTime savedAt;
    if (!m_weather->loadFromCache(city, &data, &error, &savedAt)) {
        QMessageBox::warning(this, QStringLiteral("Погода"), error);
        return;
    }

    onWeatherReceived(data, true);
    m_weatherSource->setText(
        QStringLiteral("Данные из кэша, сохранены %1")
            .arg(savedAt.toString(QStringLiteral("dd.MM.yyyy HH:mm"))));
}

void MainWindow::onWeatherReceived(const WeatherData &data, bool fromCache)
{
    if (!data.valid)
        return;

    m_weatherHeadline->setText(
        QStringLiteral("%1: %2 °C").arg(data.city,
                                         QLocale().toString(data.temperature, 'f', 1)));
    m_weatherDetails->setText(
        QStringLiteral("%1\nОщущается как %2 °C · влажность %3% · давление %4 гПа · "
                       "ветер %5 м/с\nНаблюдение: %6")
            .arg(data.description,
                 QLocale().toString(data.feelsLike, 'f', 1))
            .arg(data.humidity)
            .arg(QLocale().toString(data.pressure, 'f', 1))
            .arg(QLocale().toString(data.windSpeed, 'f', 1))
            .arg(data.observedAt.toString(QStringLiteral("dd.MM.yyyy HH:mm"))));
    m_weatherSource->setText(fromCache
                                 ? QStringLiteral("Источник: кэш (сеть недоступна)")
                                 : QStringLiteral("Источник: Open-Meteo (сеть)"));
    m_weatherAdvice->setText(QStringLiteral("Подсказка: %1").arg(data.advice()));
    log(QStringLiteral("[WEATHER] %1").arg(data.summary()));
}

void MainWindow::onWeatherFailed(const QString &message)
{
    m_weatherHeadline->setText(QStringLiteral("Погода недоступна"));
    m_weatherDetails->setText(message);
    m_weatherSource->setText(QStringLiteral("Можно нажать «Из кэша», если запрос уже "
                                            "выполнялся ранее"));
    m_weatherAdvice->clear();
    qWarning() << "Ошибка погоды:" << message;
}

void MainWindow::onShareStart()
{
    if (!m_share)
        return;

    QString error;
    const QString name = m_shareNameEdit->text().trimmed().isEmpty()
                             ? QStringLiteral("Настольные игры")
                             : m_shareNameEdit->text().trimmed();
    if (!m_share->start(name, quint16(m_sharePortSpin->value()), &error)) {
        QMessageBox::warning(this, QStringLiteral("Сеть"), error);
        onShareLog(QStringLiteral("[ERROR] %1").arg(error));
        return;
    }

    m_shareStartBtn->setEnabled(false);
    m_shareStopBtn->setEnabled(true);
    m_shareDiscoverBtn->setEnabled(true);
    m_shareSendTextBtn->setEnabled(true);
    m_shareSendGameBtn->setEnabled(true);
    onShareLog(QStringLiteral("[START] имя «%1», порт %2")
                   .arg(name)
                   .arg(m_sharePortSpin->value()));
    statusBar()->showMessage(QStringLiteral("Сетевой обмен запущен"), 3000);
}

void MainWindow::onShareStop()
{
    if (!m_share)
        return;

    m_share->stop();
    m_sharePeers->clear();
    m_peerById.clear();
    m_shareStartBtn->setEnabled(true);
    m_shareStopBtn->setEnabled(false);
    m_shareDiscoverBtn->setEnabled(false);
    m_shareSendTextBtn->setEnabled(false);
    m_shareSendGameBtn->setEnabled(false);
    onShareLog(QStringLiteral("[STOP] сетевой обмен остановлен"));
    statusBar()->showMessage(QStringLiteral("Сетевой обмен остановлен"), 3000);
}

void MainWindow::onShareDiscover()
{
    if (m_share && m_share->isRunning()) {
        m_share->discover();
        onShareLog(QStringLiteral("[DISCOVER] поиск соседей"));
    }
}

void MainWindow::onShareSendText()
{
    if (!m_share || !m_share->isRunning()) {
        QMessageBox::warning(this, QStringLiteral("Сеть"),
                             QStringLiteral("Сначала запустите сетевой обмен."));
        return;
    }

    const QString text = m_shareMessageEdit->text().trimmed();
    if (text.isEmpty())
        return;

    QHostAddress address;
    quint16 port = quint16(m_shareTargetPort->value());

    if (!m_shareTargetEdit->text().trimmed().isEmpty()) {
        if (!address.setAddress(m_shareTargetEdit->text().trimmed())) {
            QMessageBox::warning(this, QStringLiteral("Сеть"),
                                 QStringLiteral("Некорректный IP-адрес."));
            return;
        }
    } else if (m_sharePeers->currentItem()) {
        const QString id = m_sharePeers->currentItem()->data(Qt::UserRole).toString();
        if (m_peerById.contains(id)) {
            const Peer peer = m_peerById.value(id);
            address = peer.address;
            port = peer.port;
        }
    }

    if (address.isNull()) {
        QMessageBox::warning(this, QStringLiteral("Сеть"),
                             QStringLiteral("Выберите соседа или введите IP-адрес."));
        return;
    }

    QString error;
    const QString id = m_share->sendMessage(address, port, text, true, &error);
    if (id.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Сеть"), error);
        return;
    }

    onShareLog(QStringLiteral("[SEND] %1:%2 · %3").arg(address.toString()).arg(port).arg(text));
    m_shareMessageEdit->clear();
}

void MainWindow::onShareSendGame()
{
    Game game;
    if (!currentGame(&game)) {
        QMessageBox::warning(this, QStringLiteral("Сеть"),
                             QStringLiteral("Выберите игру в списке."));
        return;
    }

    m_shareMessageEdit->setText(
        QStringLiteral("Игра: %1\nИгроки: %2\nВремя: %3 мин\nСложность: %4\n"
                       "Год: %5\nОценка: %6\nОписание: %7")
            .arg(game.title)
            .arg(game.players)
            .arg(game.timeMinutes)
            .arg(game.difficulty)
            .arg(game.year)
            .arg(stars(game.rating), game.description));
    onShareSendText();
}

void MainWindow::onSharePeerFound(const QString &id, const QString &name,
                                  const QHostAddress &address, quint16 port)
{
    const bool known = m_peerById.contains(id);
    m_peerById.insert(id, Peer{name, address, port});

    if (!known) {
        auto *item = new QListWidgetItem(
            QStringLiteral("%1 — %2:%3").arg(name, address.toString()).arg(port),
            m_sharePeers);
        item->setData(Qt::UserRole, id);
        onShareLog(QStringLiteral("[PEER] обнаружен %1 (%2:%3)")
                       .arg(name, address.toString())
                       .arg(port));
    }

    if (m_shareTargetEdit->text().trimmed().isEmpty()) {
        m_shareTargetEdit->setText(address.toString());
        m_shareTargetPort->setValue(port);
    }
}

void MainWindow::onSharePeerLeft(const QString &id, const QString &name)
{
    m_peerById.remove(id);
    for (int i = 0; i < m_sharePeers->count(); ++i) {
        if (m_sharePeers->item(i)->data(Qt::UserRole).toString() == id) {
            delete m_sharePeers->takeItem(i);
            break;
        }
    }
    onShareLog(QStringLiteral("[PEER] %1 вышел из сети").arg(name));
}

void MainWindow::onShareMessageReceived(const QString &fromName, const QString &text,
                                        const QHostAddress &sender, quint16 senderPort,
                                        const QString &messageId)
{
    Q_UNUSED(messageId)
    onShareLog(QStringLiteral("[RECV] %1 (%2:%3): %4")
                   .arg(fromName, sender.toString())
                   .arg(senderPort)
                   .arg(text));
    showToast(QStringLiteral("Сообщение от %1").arg(fromName));
}

void MainWindow::onShareDeliveryConfirmed(const QString &messageId)
{
    onShareLog(QStringLiteral("[ACK] доставлено, код %1").arg(messageId.left(8)));
}

void MainWindow::onShareLog(const QString &line)
{
    if (m_shareLog)
        m_shareLog->appendPlainText(line);
    log(line);
}

void MainWindow::showPlatformInfo()
{
    const QString text =
        QStringLiteral("Платформа: %1\n\n%2\n\n%3\n\n%4")
            .arg(PlatformServices::platformName(),
                 PlatformServices::pathReport(),
                 PlatformServices::encodingReport(),
                 PlatformServices::hotkeyHint());
    QMessageBox::information(this, QStringLiteral("Сведения о платформе"), text);
}

void MainWindow::hideToTray()
{
    if (m_services && m_services->trayAvailable()) {
        hide();
        m_services->notify(QStringLiteral("BoardGameCatalog"),
                           QStringLiteral("Окно свёрнуто в трей"));
        return;
    }

    statusBar()->showMessage(QStringLiteral("Системный трей недоступен"), 3000);
}

void MainWindow::onTrayShow()
{
    showNormal();
    raise();
    activateWindow();
}

void MainWindow::onTrayQuit()
{
    m_forceQuit = true;
    close();
}

void MainWindow::onAbout()
{
    QMessageBox::information(
        this, QStringLiteral("О программе"),
        QStringLiteral("Каталог настольных игр — сквозной проект.\n\n"
                       "ЛР6: QPainter-статистика\n"
                       "ЛР7: фильтр ввода и хоткеи\n"
                       "ЛР8: спиннер и анимационные уведомления\n"
                       "ЛР9: фоновый импорт CSV\n"
                       "ЛР10: JSON/CSV/XML, резервные копии и файлы\n"
                       "ЛР11: SQLite и QSqlTableModel\n"
                       "ЛР12: UDP-обмен играми\n"
                       "ЛР13: погода через HTTP+JSON\n"
                       "ЛР14: XML и кэш\n"
                       "ЛР15: журнал и валидаторы\n"
                       "ЛР16: CMake и deploy\n"
                       "ЛР17: трей и кроссплатформенность"));
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!m_forceQuit) {
        const QString question =
            m_importing
                ? QStringLiteral("Импорт ещё идёт. Отменить его и выйти?")
                : QStringLiteral("Завершить работу с каталогом?");
        if (QMessageBox::question(this, QStringLiteral("Выход"), question)
            != QMessageBox::Yes) {
            event->ignore();
            return;
        }
    }

    if (m_importing)
        onCancelImport();

    if (m_share)
        m_share->stop();

    if (m_sqlModel && m_sqlModel->isDirty())
        m_sqlModel->revertAll();

    shutdownImportThread();
    event->accept();
}

