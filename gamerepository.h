#ifndef GAMEREPOSITORY_H
#define GAMEREPOSITORY_H

#include <QList>
#include <QSqlDatabase>
#include <QString>

#include "game.h"

// Слой доступа к SQLite: схема, CRUD и пакетная вставка в транзакции.
// Класс не является QObject: сигналов, слотов и свойств он не вводит.
class GameRepository
{
public:
    explicit GameRepository(const QString &connectionName = QStringLiteral("boardgames"));
    ~GameRepository();

    bool open(QString *error = nullptr);
    bool ensureSchema(QString *error = nullptr);

    QList<Game> allGames(QString *error = nullptr) const;
    bool addGame(const Game &game, int *newId = nullptr, QString *error = nullptr);
    bool updateGame(const Game &game, QString *error = nullptr);
    bool removeGame(int id, QString *error = nullptr);
    bool clearAll(QString *error = nullptr);
    bool bulkInsert(const QList<Game> &games, int *inserted = nullptr, QString *error = nullptr);

    int count() const;
    QSqlDatabase connection() const;
    QString path() const { return m_path; }

    static QString dataDirectory();
    static QString defaultPath();

private:
    Q_DISABLE_COPY(GameRepository)

    static void setError(QString *error, const QString &text);

    QString m_name;
    QString m_path;
};

#endif // GAMEREPOSITORY_H
