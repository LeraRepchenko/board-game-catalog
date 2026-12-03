#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QList>
#include <QMainWindow>
#include <QModelIndex>
#include <QPointer>
#include <QString>

#include "game.h"
#include "gamerepository.h"

class QAction;
class QCloseEvent;
class QComboBox;
class QFileSystemModel;
class QFileSystemWatcher;
class QLabel;
class QLineEdit;
class QListView;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QSqlTableModel;
class QTabWidget;
class QTableView;
class QTextEdit;
class QThread;
class QTimer;
class QTreeView;
class QStringListModel;
class DigitFilter;
class GameImportWorker;
class HotkeyFilter;
class NotificationWidget;
class SpinnerWidget;
class StatsWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

signals:
    // Запуск импорта сигналом: слот worker'а выполнится в рабочем потоке.
    void startCsvImport(const QString &path);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onAddGame();
    void onDelete();
    void onSave();
    void onSettings();
    void onClearAll();
    void onExit();
    void onAutosave();

    void onSearchChanged(const QString &text);
    void onStatsDifficultyClicked(const QString &difficulty);
    void onFindRequested();
    void onYearBlocked(const QString &reason);

    void onImportCsv();
    void onImportProgress(int percent);
    void onImportFinished(const QList<Game> &games, int skipped);
    void onImportError(const QString &message);
    void onImportCancelled();
    void onCancelImport();

    void onExportJson();
    void onImportJson();
    void onExportCsv();
    void onBackup();
    void onOpenDataDir();

    void onSqlSubmit();
    void onSqlRevert();
    void onFileSelectionChanged(const QModelIndex &current, const QModelIndex &previous);
    void onDataDirectoryChanged(const QString &path);
    void onAbout();

private:
    void setupUi();
    void setupMenu();
    void setupToolBar();
    void setupStatusBar();
    void setupAutosave();
    void setupDatabase();
    void setupImportThread();
    void setupFileTab();

    void reloadGames();
    void applyFilters();
    void updateGameList();
    void refreshStats();
    void refreshDbInfo();
    void refreshSqlModel(bool force = false);
    void refreshFileTree();
    void clearForm();
    bool readForm(Game *game, QString *error) const;
    bool currentGame(Game *game) const;
    void selectGameById(int id);
    void showToast(const QString &text);
    void setImportBusy(bool busy);
    void finishImport();
    void shutdownImportThread();
    void focusSearch();
    static QString stars(int rating);
    void log(const QString &message);

    // Данные
    GameRepository m_repository;
    QList<Game> m_games;
    QList<Game> m_visibleGames;
    QString m_difficultyFilter;
    bool m_dbReady = false;
    bool m_importing = false;

    // Форма
    QLineEdit *m_titleEdit = nullptr;
    QLineEdit *m_yearEdit = nullptr;
    QSpinBox *m_playersSpin = nullptr;
    QSpinBox *m_timeSpin = nullptr;
    QComboBox *m_difficultyCombo = nullptr;
    QSpinBox *m_ratingSpin = nullptr;
    QTextEdit *m_descriptionEdit = nullptr;
    QPushButton *m_addButton = nullptr;
    QPushButton *m_clearButton = nullptr;

    // Поиск и список
    QLineEdit *m_searchEdit = nullptr;
    QListView *m_gameList = nullptr;
    QStringListModel *m_gameModel = nullptr;

    // Правая панель
    QTabWidget *m_rightTabs = nullptr;
    StatsWidget *m_stats = nullptr;
    QLabel *m_dbInfoLabel = nullptr;
    QTableView *m_sqlView = nullptr;
    QSqlTableModel *m_sqlModel = nullptr;
    QTreeView *m_fileTree = nullptr;
    QFileSystemModel *m_fileModel = nullptr;
    QFileSystemWatcher *m_dataWatcher = nullptr;
    QLabel *m_fileInfoLabel = nullptr;

    // Статус и уведомления
    SpinnerWidget *m_spinner = nullptr;
    QProgressBar *m_progress = nullptr;
    NotificationWidget *m_toast = nullptr;

    // Импорт CSV в фоне
    QThread *m_importThread = nullptr;
    QPointer<GameImportWorker> m_importWorker;

    // Фильтры и хоткеи
    DigitFilter *m_yearFilter = nullptr;
    HotkeyFilter *m_hotkeyFilter = nullptr;

    // Действия
    QAction *m_addAction = nullptr;
    QAction *m_deleteAction = nullptr;
    QAction *m_saveAction = nullptr;
    QAction *m_clearAction = nullptr;
    QAction *m_importCsvAction = nullptr;
    QAction *m_exportJsonAction = nullptr;
    QAction *m_exportCsvAction = nullptr;
    QAction *m_importJsonAction = nullptr;
    QAction *m_backupAction = nullptr;
    QAction *m_cancelImportAction = nullptr;
    QAction *m_exitAction = nullptr;
    QAction *m_findAction = nullptr;
    QList<QAction *> m_busyActions;

    QTimer *m_autosaveTimer = nullptr;
};

#endif // MAINWINDOW_H
