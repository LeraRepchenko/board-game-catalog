#include "notificationwidget.h"

#include <QEasingCurve>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QPaintEvent>
#include <QPainter>
#include <QPauseAnimation>
#include <QPropertyAnimation>
#include <QSequentialAnimationGroup>
#include <QVBoxLayout>

NotificationWidget::NotificationWidget(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents, true);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 10, 14, 10);

    m_label = new QLabel(this);
    m_label->setWordWrap(true);
    m_label->setStyleSheet(QStringLiteral("color: white; background: transparent;"));
    layout->addWidget(m_label);

    m_opacity = new QGraphicsOpacityEffect(this);
    setGraphicsEffect(m_opacity);
    m_opacity->setOpacity(0.0);

    m_group = new QSequentialAnimationGroup(this);
    connect(m_group, &QSequentialAnimationGroup::finished, this, [this] {
        hide();
    });

    hide();
}

void NotificationWidget::showAnimated(const QString &text, int slideMs, int holdMs, int fadeMs)
{
    if (!parentWidget())
        return;

    m_label->setText(text);

    const int height = qMax(48, m_label->sizeHint().height() + 20);
    setFixedSize(320, height);

    const QRect target(parentWidget()->width() - width() - 16, 16, width(), height);
    const QRect offscreen(parentWidget()->width(), 16, width(), height);

    setGeometry(offscreen);
    m_opacity->setOpacity(1.0);
    raise();
    show();

    m_group->stop();
    m_group->clear();

    auto *slide = new QPropertyAnimation(this, "geometry");
    slide->setDuration(slideMs);
    slide->setStartValue(offscreen);
    slide->setEndValue(target);
    slide->setEasingCurve(QEasingCurve::OutCubic);

    auto *pause = new QPauseAnimation(holdMs);

    auto *fade = new QPropertyAnimation(m_opacity, "opacity");
    fade->setDuration(fadeMs);
    fade->setStartValue(1.0);
    fade->setEndValue(0.0);
    fade->setEasingCurve(QEasingCurve::InQuad);

    m_group->addAnimation(slide);
    m_group->addAnimation(pause);
    m_group->addAnimation(fade);
    m_group->start();
}

void NotificationWidget::paintEvent(QPaintEvent * /*event*/)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(44, 62, 80, 240));
    p.drawRoundedRect(rect(), 10, 10);
}
