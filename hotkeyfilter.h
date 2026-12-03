#ifndef HOTKEYFILTER_H
#define HOTKEYFILTER_H

#include <QObject>

// Фильтр на qApp: ловит Ctrl+F независимо от фокуса (ЛР7).
class HotkeyFilter : public QObject
{
    Q_OBJECT

public:
    explicit HotkeyFilter(QObject *parent = nullptr);

    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void findRequested();
};

#endif // HOTKEYFILTER_H
