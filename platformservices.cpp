#include "platformservices.h"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QIcon>
#include <QKeySequence>
#include <QLocale>
#include <QMenu>
#include <QStandardPaths>
#include <QStringList>
#include <QStyle>
#include <QSystemTrayIcon>

PlatformServices::PlatformServices(QObject *parent)
    : QObject(parent)
{
}

PlatformServices::~PlatformServices()
{
    delete m_trayMenu;
}

QString PlatformServices::platformName()
{
#if defined(Q_OS_WIN)
    return QStringLiteral("Windows");
#elif defined(Q_OS_MACOS)
    return QStringLiteral("macOS");
#elif defined(Q_OS_LINUX)
    return QStringLiteral("Linux");
#elif defined(Q_OS_UNIX)
    return QStringLiteral("другая Unix-система");
#else
    return QStringLiteral("неизвестная платформа");
#endif
}

QString PlatformServices::pathReport()
{
    QStringList lines;
    lines << QStringLiteral("Разделитель каталога: %1").arg(QString(QDir::separator()));
    lines << QStringLiteral("Путь в виде системы: %1")
                 .arg(QDir::toNativeSeparators(QStringLiteral("папка/подпапка/файл.txt")));
    lines << QStringLiteral("Данные приложения: %1")
                 .arg(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    lines << QStringLiteral("Конфигурация: %1")
                 .arg(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation));
    lines << QStringLiteral("Временные файлы: %1")
                 .arg(QStandardPaths::writableLocation(QStandardPaths::TempLocation));
    return lines.join(QLatin1Char('\n'));
}

QString PlatformServices::encodingReport()
{
    const QString sample = QStringLiteral("Проверка кодировки: ёж, номер 5");
    const QByteArray utf8 = sample.toUtf8();
    const QByteArray local = sample.toLocal8Bit();

    QStringList lines;
    lines << QStringLiteral("Исходная строка: %1").arg(sample);
    lines << QStringLiteral("Байт в UTF-8: %1").arg(utf8.size());
    lines << QStringLiteral("Байт в локальной кодировке: %1").arg(local.size());
    lines << QStringLiteral("Обратное чтение из UTF-8: %1").arg(QString::fromUtf8(utf8));
    lines << QStringLiteral("Системная локаль: %1").arg(QLocale::system().name());
    return lines.join(QLatin1Char('\n'));
}

QString PlatformServices::hotkeyHint()
{
    const QString save =
        QKeySequence(QKeySequence::Save).toString(QKeySequence::NativeText);
    const QString quit =
        QKeySequence(QKeySequence::Quit).toString(QKeySequence::NativeText);

#if defined(Q_OS_MACOS)
    const QString note = QStringLiteral("macOS: стандартные сочетания отображаются с Cmd");
#elif defined(Q_OS_WIN)
    const QString note = QStringLiteral("Windows: стандартные сочетания отображаются с Ctrl");
#else
    const QString note = QStringLiteral("Linux: стандартные сочетания отображаются с Ctrl");
#endif

    return QStringLiteral("Сохранить: %1 | Выход: %2 | %3").arg(save, quit, note);
}

void PlatformServices::initTray()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        emit logLine(QStringLiteral("Трей недоступен в этой сессии: уведомления пойдут "
                                    "запасным путём"));
        return;
    }

    QIcon icon = QApplication::style()->standardIcon(QStyle::SP_ComputerIcon);
    m_tray = new QSystemTrayIcon(icon, this);
    m_trayMenu = new QMenu();

    QAction *showAction = m_trayMenu->addAction(QStringLiteral("Показать окно"));
    QAction *noteAction = m_trayMenu->addAction(QStringLiteral("Проверочное уведомление"));
    QAction *quitAction = m_trayMenu->addAction(QStringLiteral("Выход"));

    connect(showAction, &QAction::triggered, this, &PlatformServices::showRequested);
    connect(noteAction, &QAction::triggered, this, [this] {
        notify(QStringLiteral("CocktailCollection"),
               QStringLiteral("Уведомление из системного трея"));
    });
    connect(quitAction, &QAction::triggered, this, &PlatformServices::quitRequested);
    connect(m_tray, &QSystemTrayIcon::activated, this,
            [this](QSystemTrayIcon::ActivationReason reason) {
                if (reason == QSystemTrayIcon::Trigger
                    || reason == QSystemTrayIcon::DoubleClick) {
                    emit showRequested();
                }
            });

    m_tray->setContextMenu(m_trayMenu);
    m_tray->show();
    emit logLine(QStringLiteral("Системный трей инициализирован"));
}

bool PlatformServices::trayAvailable() const
{
    return m_tray != nullptr;
}

void PlatformServices::notify(const QString &title, const QString &text)
{
    if (m_tray) {
        m_tray->showMessage(title, text, m_tray->icon(), 5000);
        emit logLine(QStringLiteral("Уведомление показано через системный трей"));
        return;
    }

    qInfo().noquote() << QStringLiteral("[УВЕДОМЛЕНИЕ] %1: %2").arg(title, text);
    emit logLine(QStringLiteral("Уведомление выведено в консоль: трей недоступен"));
}
