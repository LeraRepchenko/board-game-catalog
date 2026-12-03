#include "mainwindow.h"
#include "game.h"

#include <QApplication>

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

    MainWindow window;
    window.show();

    return app.exec();
}
