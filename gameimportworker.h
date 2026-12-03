#ifndef GAMEIMPORTWORKER_H
#define GAMEIMPORTWORKER_H

#include <QMutex>
#include <QObject>
#include <QStringList>

#include "game.h"

// Фоновый импорт CSV (ЛР9): живёт в отдельном потоке, GUI не трогает.
class GameImportWorker : public QObject
{
    Q_OBJECT

public:
    explicit GameImportWorker(QObject *parent = nullptr);

    // Потокобезопасная отмена: вызывается из GUI-потока.
    void cancel();

public slots:
    void parseCsv(const QString &path);

signals:
    void progressChanged(int percent);
    void finished(const QList<Game> &games, int skipped);
    void errorOccurred(const QString &message);
    void cancelled();

private:
    static QStringList splitCsvLine(const QString &line);

    mutable QMutex m_mutex;
    bool m_cancelRequested = false;
};

#endif // GAMEIMPORTWORKER_H
