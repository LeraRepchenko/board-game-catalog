#ifndef NOTIFICATIONWIDGET_H
#define NOTIFICATIONWIDGET_H

#include <QWidget>

class QGraphicsOpacityEffect;
class QLabel;
class QSequentialAnimationGroup;

// Всплывающее уведомление: выезд справа -> пауза -> исчезновение (ЛР8).
// Собственных сигналов и свойств нет, поэтому Q_OBJECT не требуется.
class NotificationWidget : public QWidget
{
public:
    explicit NotificationWidget(QWidget *parent = nullptr);

    void showAnimated(const QString &text,
                      int slideMs = 350,
                      int holdMs = 2200,
                      int fadeMs = 300);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QLabel *m_label = nullptr;
    QGraphicsOpacityEffect *m_opacity = nullptr;
    QSequentialAnimationGroup *m_group = nullptr;
};

#endif // NOTIFICATIONWIDGET_H
