#include "hotkeyfilter.h"

#include <QEvent>
#include <QKeyEvent>

HotkeyFilter::HotkeyFilter(QObject *parent)
    : QObject(parent)
{
}

bool HotkeyFilter::eventFilter(QObject * /*watched*/, QEvent *event)
{
    // Быстрый отсев: фильтр на qApp видит все события приложения.
    if (event->type() != QEvent::KeyPress)
        return false;

    auto *ke = static_cast<QKeyEvent *>(event);
    if (ke->modifiers() == Qt::ControlModifier && ke->key() == Qt::Key_F) {
        emit findRequested();
        return true;
    }
    return false;
}
