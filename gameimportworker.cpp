#include "gameimportworker.h"

#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>
#include <QThread>

GameImportWorker::GameImportWorker(QObject *parent)
    : QObject(parent)
{
    qDebug() << "[IMPORT] worker создан в потоке" << QThread::currentThread();
}

void GameImportWorker::cancel()
{
    QMutexLocker locker(&m_mutex);
    m_cancelRequested = true;
}

QStringList GameImportWorker::splitCsvLine(const QString &line)
{
    QStringList fields;
    QString current;
    bool inQuotes = false;

    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (c == QLatin1Char('"')) {
            if (inQuotes && i + 1 < line.size() && line.at(i + 1) == QLatin1Char('"')) {
                current += QLatin1Char('"');
                ++i;
            } else {
                inQuotes = !inQuotes;
            }
        } else if (c == QLatin1Char(';') && !inQuotes) {
            fields.append(current);
            current.clear();
        } else {
            current += c;
        }
    }
    fields.append(current);

    for (QString &field : fields)
        field = field.trimmed();
    return fields;
}

void GameImportWorker::parseCsv(const QString &path)
{
    qDebug() << "[IMPORT] parseCsv() в потоке" << QThread::currentThread() << path;

    {
        QMutexLocker locker(&m_mutex);
        m_cancelRequested = false;
    }

    const QFileInfo info(path);
    if (!info.exists()) {
        emit errorOccurred(QStringLiteral("Файл не найден: %1").arg(path));
        return;
    }
    if (!info.isFile()) {
        emit errorOccurred(QStringLiteral("Указанный путь не является файлом: %1").arg(path));
        return;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        emit errorOccurred(QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString()));
        return;
    }

    const qint64 total = file.size();
    if (total == 0) {
        emit errorOccurred(QStringLiteral("Файл пуст: %1").arg(path));
        return;
    }

    QList<Game> games;
    int skipped = 0;
    int lastPercent = -1;
    qint64 readBytes = 0;
    int lineNumber = 0;
    bool firstLine = true;

    emit progressChanged(0);

    while (!file.atEnd()) {
        const QByteArray raw = file.readLine();
        if (raw.isEmpty())
            break;
        readBytes += raw.size();
        ++lineNumber;

        // Прогресс — по прочитанным байтам, даже если строки пропускаются.
        const int percent = int(readBytes * 100 / total);
        if (percent != lastPercent) {
            lastPercent = percent;
            emit progressChanged(percent);
        }

        // Отмена проверяется регулярно, независимо от валидности строк.
        if (lineNumber % 200 == 0) {
            bool stop = false;
            {
                QMutexLocker locker(&m_mutex);
                stop = m_cancelRequested;
            }
            if (stop) {
                qDebug() << "[IMPORT] отмена на" << lastPercent << "%";
                emit cancelled();
                return;
            }
        }

        const QString line = QString::fromUtf8(raw).trimmed();
        if (line.isEmpty())
            continue;

        if (firstLine) {
            firstLine = false;
            if (line.startsWith(QStringLiteral("title"), Qt::CaseInsensitive)
                || line.startsWith(QStringLiteral("название"), Qt::CaseInsensitive)) {
                continue; // заголовок CSV
            }
        }

        const QStringList fields = splitCsvLine(line);
        if (fields.size() < 7) {
            ++skipped;
            continue;
        }

        Game game;
        game.title = fields.at(0).trimmed();
        bool okPlayers = false;
        bool okTime = false;
        game.players = fields.at(1).toInt(&okPlayers);
        game.timeMinutes = fields.at(2).toInt(&okTime);
        game.difficulty = fields.at(3).trimmed();
        game.year = fields.at(4).toInt();
        game.rating = fields.at(5).toInt();
        game.description = fields.at(6).trimmed();

        const bool validDifficulty = game.difficulty == QStringLiteral("Лёгкая")
                                     || game.difficulty == QStringLiteral("Средняя")
                                     || game.difficulty == QStringLiteral("Сложная");
        if (game.title.isEmpty() || !okPlayers || !okTime || !validDifficulty
            || game.players < 1 || game.players > 20
            || game.timeMinutes < 5 || game.timeMinutes > 600
            || game.rating < 0 || game.rating > 5) {
            ++skipped;
            continue;
        }
        if (game.year < 1900 || game.year > 2100)
            game.year = 0;

        game.id = -1;
        games.append(game);
    }

    emit progressChanged(100);
    qDebug() << "[IMPORT] готово: игр" << games.size() << ", пропущено" << skipped;
    emit finished(games, skipped);
}
