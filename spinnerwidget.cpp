#include "spinnerwidget.h"

#include <QEasingCurve>
#include <QGraphicsOpacityEffect>
#include <QPaintEvent>
#include <QPainter>
#include <QPropertyAnimation>

SpinnerWidget::SpinnerWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(18, 18);
    setFixedSize(24, 24);

    m_opacity = new QGraphicsOpacityEffect(this);
    setGraphicsEffect(m_opacity);
    m_opacity->setOpacity(0.0);

    m_spinAnimation = new QPropertyAnimation(this, "angle", this);
    m_spinAnimation->setStartValue(0);
    m_spinAnimation->setEndValue(360);
    m_spinAnimation->setDuration(1000);
    m_spinAnimation->setLoopCount(-1);
    m_spinAnimation->setEasingCurve(QEasingCurve::Linear);
}

void SpinnerWidget::setAngle(int angle)
{
    m_angle = angle;
    update(); // без update() свойство менялось бы, а картинка — нет
}

void SpinnerWidget::setSpinColor(const QColor &color)
{
    m_spinColor = color;
    update();
}

void SpinnerWidget::startSpin()
{
    if (m_spinAnimation->state() != QAbstractAnimation::Running)
        m_spinAnimation->start();
}

void SpinnerWidget::stopSpin()
{
    m_spinAnimation->stop();
}

bool SpinnerWidget::spinning() const
{
    return m_spinAnimation->state() == QAbstractAnimation::Running;
}

void SpinnerWidget::fadeIn(int ms)
{
    auto *animation = new QPropertyAnimation(m_opacity, "opacity", this);
    animation->setDuration(ms);
    animation->setStartValue(m_opacity->opacity());
    animation->setEndValue(1.0);
    animation->setEasingCurve(QEasingCurve::OutQuad);
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void SpinnerWidget::fadeOut(int ms)
{
    auto *animation = new QPropertyAnimation(m_opacity, "opacity", this);
    animation->setDuration(ms);
    animation->setStartValue(m_opacity->opacity());
    animation->setEndValue(0.0);
    animation->setEasingCurve(QEasingCurve::OutQuad);
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void SpinnerWidget::paintEvent(QPaintEvent * /*event*/)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const int side = qMin(width(), height());
    const int radius = qMax(3, int(side * 0.34));
    const int dot = qMax(2, side / 11);

    p.translate(rect().center());
    p.rotate(m_angle);

    for (int i = 0; i < 12; ++i) {
        p.save();
        p.rotate(i * 30);

        QColor color = m_spinColor;
        color.setAlpha(40 + (215 * i) / 11);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(QRect(-dot / 2, -radius - dot / 2, dot, dot));

        p.restore();
    }
}
