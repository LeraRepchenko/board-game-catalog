#include "mainwindow.h"
#include "game.h"
#include "logger.h"
#include "catalogio.h"

#include <QApplication>
#include <QDir>
#include <QStandardPaths>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

int main(int argc, char *argv[])
{
#ifdef Q_OS_WIN
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    QApplication app(argc, argv);

    QCoreApplication::setOrganizationName(QStringLiteral("LeraRepchenko"));
    QCoreApplication::setApplicationName(QStringLiteral("BoardGameCatalog"));

    qRegisterMetaType<Game>("Game");
    qRegisterMetaType<QList<Game>>("QList<Game>");
    qRegisterMetaType<WeatherData>("WeatherData");

    const QString logDirectory =
        QDir(CatalogIO::dataDirectory()).filePath(QStringLiteral("logs"));
    QString logError;
    if (!Logger::install(logDirectory, &logError))
        qWarning().noquote() << logError;
    else
        qInfo().noquote() << "[LOG] журнал:" << Logger::filePath();

    MainWindow window;
    window.show();

    const int code = app.exec();
    Logger::shutdown();
    return code;
}
