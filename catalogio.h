#ifndef CATALOGIO_H
#define CATALOGIO_H

#include <QList>
#include <QSqlDatabase>
#include <QString>

#include "game.h"

// Файловые операции каталога (ЛР10): JSON/CSV, резервные копии, метаданные.
class CatalogIO
{
public:
    static bool exportJson(const QString &path, const QList<Game> &games, QString *error = nullptr);
    static bool importJson(const QString &path, QList<Game> *games, QString *error = nullptr);
    static bool exportCsv(const QString &path, const QList<Game> &games, QString *error = nullptr);
    static bool exportXml(const QString &path, const QList<Game> &games, QString *error = nullptr);
    static bool importXml(const QString &path, QList<Game> *games, QString *error = nullptr);

    static bool backupDatabase(const QSqlDatabase &db,
                               QString *backupPath = nullptr,
                               QString *error = nullptr);

    static QString dataDirectory();
    static QString defaultJsonPath();
    static QString defaultCsvPath();
    static QString defaultXmlPath();
    static QString backupDirectory();
    static QString formatFileInfo(const QString &path);
};

#endif // CATALOGIO_H
