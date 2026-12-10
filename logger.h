#ifndef LOGGER_H
#define LOGGER_H

#include <QMessageLogContext>
#include <QString>

// Файловый журнал приложения: сообщения идут в файл и в консоль.
class Logger
{
public:
    static bool install(const QString &directory, QString *error = nullptr);
    static void shutdown();
    static QString filePath();

private:
    static void messageHandler(QtMsgType type,
                               const QMessageLogContext &context,
                               const QString &message);
    static QString levelName(QtMsgType type);
};

#endif // LOGGER_H
