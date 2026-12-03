#ifndef SPINNERWIDGET_H
#define SPINNERWIDGET_H

#include <QColor>
#include <QWidget>

class QGraphicsOpacityEffect;
class QPropertyAnimation;

// Спиннер загрузки (ЛР8): анимирует собственное свойство angle.
class SpinnerWidget : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(int angle READ angle WRITE setAngle)
    Q_PROPERTY(QColor spinColor READ spinColor WRITE setSpinColor)

public:
    explicit SpinnerWidget(QWidget *parent = nullptr);

    int angle() const { return m_angle; }
    void setAngle(int angle);

    QColor spinColor() const { return m_spinColor; }
    void setSpinColor(const QColor &color);

    void startSpin();
    void stopSpin();
    bool spinning() const;

    void fadeIn(int ms = 250);
    void fadeOut(int ms = 250);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_angle = 0;
    QColor m_spinColor = QColor("#3498db");
    QPropertyAnimation *m_spinAnimation = nullptr;
    QGraphicsOpacityEffect *m_opacity = nullptr;
};

#endif // SPINNERWIDGET_H
