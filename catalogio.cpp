#include "catalogio.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLocale>
#include <QSaveFile>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextStream>

namespace {
constexpr int kJsonVersion = 1;

QString csvEscape(QString value)
{
    if (value.contains(';') || value.contains('"') || value.contains('\n')
        || value.contains('\r')) {
        value.replace('"', QStringLiteral("\"\""));
        return '"' + value + '"';
    }
    return value;
}
} // namespace

QString CatalogIO::dataDirectory()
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

QString CatalogIO::defaultJsonPath()
{
    return QDir(dataDirectory()).filePath(QStringLiteral("boardgames_export.json"));
}

QString CatalogIO::defaultCsvPath()
{
    return QDir(dataDirectory()).filePath(QStringLiteral("boardgames_export.csv"));
}

QString CatalogIO::backupDirectory()
{
    const QString dir = QDir(dataDirectory()).filePath(QStringLiteral("backups"));
    QDir().mkpath(dir);
    return dir;
}

bool CatalogIO::exportJson(const QString &path, const QList<Game> &games, QString *error)
{
    QJsonArray array;
    for (const Game &game : games) {
        QJsonObject object;
        object["id"] = game.id;
        object["title"] = game.title;
        object["players"] = game.players;
        object["timeMinutes"] = game.timeMinutes;
        object["difficulty"] = game.difficulty;
        object["year"] = game.year;
        object["rating"] = game.rating;
        object["description"] = game.description;
        array.append(object);
    }

    QJsonObject root;
    root["formatVersion"] = kJsonVersion;
    root["application"] = QStringLiteral("BoardGameCatalog");
    root["exportedAt"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    root["count"] = games.size();
    root["items"] = array;

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = QStringLiteral("Не удалось открыть файл для записи: %1")
                         .arg(file.errorString());
        return false;
    }

    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(bytes) != bytes.size()) {
        if (error)
            *error = QStringLiteral("Запись не завершена: %1").arg(file.errorString());
        return false;
    }
    if (!file.commit()) {
        if (error)
            *error = QStringLiteral("Не удалось сохранить файл: %1").arg(file.errorString());
        return false;
    }
    return true;
}

bool CatalogIO::importJson(const QString &path, QList<Game> *games, QString *error)
{
    if (!games) {
        if (error)
            *error = QStringLiteral("Не передан приёмник данных");
        return false;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString());
        return false;
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error)
            *error = QStringLiteral("Ошибка разбора JSON: %1").arg(parseError.errorString());
        return false;
    }
    if (!document.isObject()) {
        if (error)
            *error = QStringLiteral("Ожидался JSON-объект верхнего уровня");
        return false;
    }

    const QJsonObject root = document.object();
    if (root.value("formatVersion").toInt() != kJsonVersion) {
        if (error)
            *error = QStringLiteral("Неподдерживаемая версия формата");
        return false;
    }
    if (!root.value("items").isArray()) {
        if (error)
            *error = QStringLiteral("Поле items отсутствует или не является массивом");
        return false;
    }

    QList<Game> loaded;
    const QJsonArray array = root.value("items").toArray();
    for (const QJsonValue &value : array) {
        const QJsonObject object = value.toObject();
        Game game;
        game.title = object.value("title").toString().trimmed();
        if (game.title.isEmpty())
            continue;
        game.players = object.value("players").toInt(2);
        game.timeMinutes = object.value("timeMinutes").toInt(60);
        game.difficulty = object.value("difficulty").toString(QStringLiteral("Лёгкая"));
        game.year = object.value("year").toInt(0);
        game.rating = object.value("rating").toInt(0);
        game.description = object.value("description").toString();
        loaded.append(game);
    }

    *games = loaded;
    return true;
}

bool CatalogIO::exportCsv(const QString &path, const QList<Game> &games, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        if (error)
            *error = QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString());
        return false;
    }

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << "title;players;time;difficulty;year;rating;description\n";
    for (const Game &game : games) {
        out << csvEscape(game.title) << ';'
            << game.players << ';'
            << game.timeMinutes << ';'
            << csvEscape(game.difficulty) << ';'
            << game.year << ';'
            << game.rating << ';'
            << csvEscape(game.description) << '\n';
    }
    out.flush();

    if (file.error() != QFile::NoError) {
        if (error)
            *error = QStringLiteral("Ошибка записи: %1").arg(file.errorString());
        return false;
    }
    return true;
}

bool CatalogIO::backupDatabase(const QSqlDatabase &db, QString *backupPath, QString *error)
{
    if (!db.isOpen()) {
        if (error)
            *error = QStringLiteral("База не открыта");
        return false;
    }

    const QString directory = backupDirectory();
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"));
    const QString path = QDir(directory).filePath(QStringLiteral("boardgames_%1.db").arg(stamp));

    // VACUUM INTO создаёт согласованный снимок без остановки приложения.
    QString sqlPath = QDir::fromNativeSeparators(path);
    sqlPath.replace(QLatin1Char('\''), QLatin1String("''"));

    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("VACUUM INTO '%1'").arg(sqlPath))) {
        if (error)
            *error = QStringLiteral("Не удалось создать резервную копию: %1")
                         .arg(query.lastError().text());
        return false;
    }

    if (backupPath)
        *backupPath = path;
    return true;
}

QString CatalogIO::formatFileInfo(const QString &path)
{
    const QFileInfo info(path);
    if (!info.exists())
        return QStringLiteral("Файл не найден: %1").arg(path);

    QString text;
    text += QStringLiteral("Имя: %1\n").arg(info.fileName());
    text += QStringLiteral("Путь: %1\n").arg(info.absoluteFilePath());
    text += QStringLiteral("Размер: %1\n").arg(QLocale().formattedDataSize(info.size()));
    text += QStringLiteral("Изменён: %1\n").arg(info.lastModified().toString(Qt::ISODate));
    text += QStringLiteral("Тип: %1\n")
                .arg(info.isDir() ? QStringLiteral("каталог") : QStringLiteral("файл"));
    return text;
}
