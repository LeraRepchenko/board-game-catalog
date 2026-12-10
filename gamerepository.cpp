#include "gamerepository.h"

#include <QDebug>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QVariant>

GameRepository::GameRepository(const QString &connectionName)
    : m_name(connectionName)
{
}

GameRepository::~GameRepository()
{
    {
        QSqlDatabase db = QSqlDatabase::database(m_name, false);
        if (db.isOpen())
            db.close();
    } // локальная копия уничтожена, ссылка на соединение освобождена

    QSqlDatabase::removeDatabase(m_name);
    qDebug() << "[DB] соединение закрыто:" << m_name;
}

void GameRepository::setError(QString *error, const QString &text)
{
    if (error)
        *error = text;
}

QString GameRepository::dataDirectory()
{
    const QString override = qEnvironmentVariable("BOARDGAME_DATA_DIR");
    if (!override.isEmpty()) {
        QDir().mkpath(override);
        return override;
    }

    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir;
}

QString GameRepository::defaultPath()
{
    return QDir(dataDirectory()).filePath(QStringLiteral("boardgames.db"));
}

QSqlDatabase GameRepository::connection() const
{
    return QSqlDatabase::database(m_name);
}

bool GameRepository::open(QString *error)
{
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        setError(error, QStringLiteral("Драйвер QSQLITE недоступен. Доступные: %1")
                           .arg(QSqlDatabase::drivers().join(", ")));
        return false;
    }

    m_path = defaultPath();
    const QString dir = QFileInfo(m_path).absolutePath();
    if (!QDir().mkpath(dir)) {
        setError(error, QStringLiteral("Не удалось создать каталог данных: %1").arg(dir));
        return false;
    }

    QSqlDatabase db = QSqlDatabase::contains(m_name)
                          ? QSqlDatabase::database(m_name)
                          : QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_name);
    db.setDatabaseName(m_path);
    if (!db.open()) {
        setError(error, QStringLiteral("Не удалось открыть базу: %1")
                           .arg(db.lastError().text()));
        return false;
    }

    QSqlQuery pragma(db);
    pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON"));

    qDebug() << "[DB] база открыта:" << m_path;
    return true;
}

bool GameRepository::ensureSchema(QString *error)
{
    QSqlQuery query(connection());

    const QString createTable = QStringLiteral(
        "CREATE TABLE IF NOT EXISTS games ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "title TEXT NOT NULL,"
        "players INTEGER NOT NULL DEFAULT 2,"
        "time_minutes INTEGER NOT NULL DEFAULT 60,"
        "difficulty TEXT NOT NULL DEFAULT 'Лёгкая',"
        "year INTEGER NOT NULL DEFAULT 0,"
        "rating INTEGER NOT NULL DEFAULT 0,"
        "description TEXT,"
        "created_at TEXT NOT NULL)");
    if (!query.exec(createTable)) {
        setError(error, QStringLiteral("Не удалось создать таблицу games: %1")
                           .arg(query.lastError().text()));
        return false;
    }

    const QString createIndex = QStringLiteral(
        "CREATE INDEX IF NOT EXISTS idx_games_title ON games(title)");
    if (!query.exec(createIndex)) {
        setError(error, QStringLiteral("Не удалось создать индекс: %1")
                           .arg(query.lastError().text()));
        return false;
    }
    return true;
}

QList<Game> GameRepository::allGames(QString *error) const
{
    QList<Game> result;
    QSqlQuery query(connection());
    if (!query.exec(QStringLiteral(
            "SELECT id, title, players, time_minutes, difficulty, year, rating, description "
            "FROM games ORDER BY title COLLATE NOCASE"))) {
        setError(error, QStringLiteral("Не удалось прочитать игры: %1")
                           .arg(query.lastError().text()));
        return result;
    }

    while (query.next()) {
        Game game;
        game.id = query.value(0).toInt();
        game.title = query.value(1).toString();
        game.players = query.value(2).toInt();
        game.timeMinutes = query.value(3).toInt();
        game.difficulty = query.value(4).toString();
        game.year = query.value(5).toInt();
        game.rating = query.value(6).toInt();
        game.description = query.value(7).toString();
        result.append(game);
    }
    return result;
}

bool GameRepository::addGame(const Game &game, int *newId, QString *error)
{
    Q_ASSERT_X(!game.title.trimmed().isEmpty(),
               "GameRepository::addGame", "пустое название игры");

    QSqlQuery query(connection());
    query.prepare(QStringLiteral(
        "INSERT INTO games (title, players, time_minutes, difficulty, year, rating, "
        "description, created_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
    query.bindValue(0, game.title);
    query.bindValue(1, game.players);
    query.bindValue(2, game.timeMinutes);
    query.bindValue(3, game.difficulty);
    query.bindValue(4, game.year);
    query.bindValue(5, game.rating);
    query.bindValue(6, game.description);
    query.bindValue(7, QDateTime::currentDateTime().toString(Qt::ISODate));

    if (!query.exec()) {
        setError(error, QStringLiteral("Не удалось добавить игру: %1")
                           .arg(query.lastError().text()));
        return false;
    }
    if (newId)
        *newId = query.lastInsertId().toInt();
    return true;
}

bool GameRepository::updateGame(const Game &game, QString *error)
{
    if (game.id < 0) {
        setError(error, QStringLiteral("Не указан идентификатор игры"));
        return false;
    }

    QSqlQuery query(connection());
    query.prepare(QStringLiteral(
        "UPDATE games SET title = ?, players = ?, time_minutes = ?, difficulty = ?, "
        "year = ?, rating = ?, description = ? WHERE id = ?"));
    query.bindValue(0, game.title);
    query.bindValue(1, game.players);
    query.bindValue(2, game.timeMinutes);
    query.bindValue(3, game.difficulty);
    query.bindValue(4, game.year);
    query.bindValue(5, game.rating);
    query.bindValue(6, game.description);
    query.bindValue(7, game.id);

    if (!query.exec()) {
        setError(error, QStringLiteral("Не удалось обновить игру: %1")
                           .arg(query.lastError().text()));
        return false;
    }
    return true;
}

bool GameRepository::removeGame(int id, QString *error)
{
    QSqlQuery query(connection());
    query.prepare(QStringLiteral("DELETE FROM games WHERE id = ?"));
    query.bindValue(0, id);
    if (!query.exec()) {
        setError(error, QStringLiteral("Не удалось удалить игру: %1")
                           .arg(query.lastError().text()));
        return false;
    }
    return true;
}

bool GameRepository::clearAll(QString *error)
{
    QSqlQuery query(connection());
    if (!query.exec(QStringLiteral("DELETE FROM games"))) {
        setError(error, QStringLiteral("Не удалось очистить каталог: %1")
                           .arg(query.lastError().text()));
        return false;
    }
    query.exec(QStringLiteral("DELETE FROM sqlite_sequence WHERE name = 'games'"));
    return true;
}

bool GameRepository::bulkInsert(const QList<Game> &games, int *inserted, QString *error)
{
    if (games.isEmpty()) {
        if (inserted)
            *inserted = 0;
        return true;
    }

    QSqlDatabase db = connection();
    if (!db.isOpen()) {
        setError(error, QStringLiteral("База не открыта"));
        return false;
    }
    if (!db.transaction()) {
        setError(error, QStringLiteral("Не удалось начать транзакцию: %1")
                           .arg(db.lastError().text()));
        return false;
    }

    QSqlQuery query(db);
    if (!query.prepare(QStringLiteral(
            "INSERT INTO games (title, players, time_minutes, difficulty, year, rating, "
            "description, created_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?)"))) {
        const QString message = query.lastError().text();
        db.rollback();
        setError(error, message);
        return false;
    }

    const QString createdAt = QDateTime::currentDateTime().toString(Qt::ISODate);
    int count = 0;
    for (const Game &game : games) {
        query.bindValue(0, game.title);
        query.bindValue(1, game.players);
        query.bindValue(2, game.timeMinutes);
        query.bindValue(3, game.difficulty);
        query.bindValue(4, game.year);
        query.bindValue(5, game.rating);
        query.bindValue(6, game.description);
        query.bindValue(7, createdAt);

        if (!query.exec()) {
            const QString message = query.lastError().text();
            db.rollback();
            setError(error, QStringLiteral("Откат импорта: %1").arg(message));
            return false;
        }
        ++count;
    }

    if (!db.commit()) {
        const QString message = db.lastError().text();
        db.rollback();
        setError(error, QStringLiteral("Не удалось зафиксировать импорт: %1").arg(message));
        return false;
    }

    if (inserted)
        *inserted = count;
    return true;
}

int GameRepository::count() const
{
    QSqlQuery query(connection());
    if (query.exec(QStringLiteral("SELECT COUNT(*) FROM games")) && query.next())
        return query.value(0).toInt();
    return -1;
}
