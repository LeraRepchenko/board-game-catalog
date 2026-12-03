#include "digitfilter.h"

#include <QClipboard>
#include <QEvent>
#include <QGuiApplication>
#include <QKeyEvent>

DigitFilter::DigitFilter(QObject *parent)
    : QObject(parent)
{
}

bool DigitFilter::isDigitsOnly(const QString &text)
{
    if (text.isEmpty())
        return false;

    for (const QChar &c : text) {
        if (!c.isDigit())
            return false;
    }
    return true;
}

bool DigitFilter::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(event);
        const int key = ke->key();
        const Qt::KeyboardModifiers mods = ke->modifiers();
        const QString text = ke->text();

        // Служебные клавиши и модификаторы не трогаем.
        switch (key) {
        case Qt::Key_Backspace:
        case Qt::Key_Delete:
        case Qt::Key_Left:
        case Qt::Key_Right:
        case Qt::Key_Up:
        case Qt::Key_Down:
        case Qt::Key_Home:
        case Qt::Key_End:
        case Qt::Key_Tab:
        case Qt::Key_Backtab:
        case Qt::Key_Return:
        case Qt::Key_Enter:
        case Qt::Key_Escape:
        case Qt::Key_Shift:
        case Qt::Key_Control:
        case Qt::Key_Alt:
        case Qt::Key_Meta:
        case Qt::Key_CapsLock:
        case Qt::Key_NumLock:
        case Qt::Key_ScrollLock:
            return false;
        }

        if (mods & Qt::ControlModifier) {
            if (key == Qt::Key_V) {
                const QString clip = QGuiApplication::clipboard()->text();
                if (clip.isEmpty() || isDigitsOnly(clip))
                    return false;
                emit inputBlocked(QStringLiteral("вставка «%1»").arg(clip));
                return true;
            }
            return false;
        }

        if ((mods & Qt::ShiftModifier) && key == Qt::Key_Insert) {
            const QString clip = QGuiApplication::clipboard()->text();
            if (clip.isEmpty() || isDigitsOnly(clip))
                return false;
            emit inputBlocked(QStringLiteral("вставка Shift+Insert «%1»").arg(clip));
            return true;
        }

        if (isDigitsOnly(text))
            return false;

        emit inputBlocked(text.isEmpty()
                              ? QStringLiteral("клавиша %1").arg(key)
                              : QStringLiteral("символ «%1»").arg(text));
        return true;
    }

    if (event->type() == QEvent::ContextMenu) {
        emit inputBlocked(QStringLiteral("контекстное меню"));
        return true;
    }

    if (event->type() == QEvent::Drop) {
        emit inputBlocked(QStringLiteral("drag&drop"));
        return true;
    }

    return QObject::eventFilter(watched, event);
}
