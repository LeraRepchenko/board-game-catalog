#include "statswidget.h"

#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPen>

StatsWidget::StatsWidget(QWidget *parent)
    : QWidget(parent)
    , m_labels{QStringLiteral("Лёгкая"),
               QStringLiteral("Средняя"),
               QStringLiteral("Сложная")}
    , m_colors{QColor("#2ecc71"), QColor("#f39c12"), QColor("#e74c3c")}
{
    setMouseTracking(true);
    setMinimumHeight(230);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void StatsWidget::setGames(const QList<Game> &games)
{
    m_counts[0] = m_counts[1] = m_counts[2] = 0;
    m_total = games.size();

    for (const Game &game : games) {
        const int index = m_labels.indexOf(game.difficulty);
        if (index >= 0)
            ++m_counts[index];
    }

    if (m_selected >= 0 && m_counts[m_selected] == 0)
        m_selected = -1;

    update();
}

void StatsWidget::clearSelection()
{
    if (m_selected < 0)
        return;
    m_selected = -1;
    update();
}

QString StatsWidget::selectedDifficulty() const
{
    if (m_selected < 0 || m_selected >= m_labels.size())
        return {};
    return m_labels.at(m_selected);
}

QSize StatsWidget::sizeHint() const
{
    return QSize(360, 260);
}

QSize StatsWidget::minimumSizeHint() const
{
    return QSize(300, 230);
}

int StatsWidget::maxCount() const
{
    int maximum = 1;
    for (int count : m_counts)
        maximum = qMax(maximum, count);
    return maximum;
}

QRect StatsWidget::barRect(int index) const
{
    const int left = 104;
    const int right = qMax(left + 20, width() - 56);
    const int top = 80 + index * 44;
    return QRect(left, top, right - left, 26);
}

int StatsWidget::barIndexAt(const QPoint &pos) const
{
    for (int i = 0; i < 3; ++i) {
        if (barRect(i).adjusted(0, -6, 0, 6).contains(pos))
            return i;
    }
    return -1;
}

void StatsWidget::paintEvent(QPaintEvent * /*event*/)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    // Карточка.
    p.setPen(QPen(QColor("#dcdde1"), 1));
    p.setBrush(QColor("#ffffff"));
    p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 8, 8);

    // Заголовок.
    QFont titleFont = font();
    titleFont.setPointSize(titleFont.pointSize() + 1);
    titleFont.setBold(true);
    p.setFont(titleFont);
    p.setPen(QColor("#2c3e50"));
    p.drawText(QRect(16, 12, width() - 32, 24), Qt::AlignLeft | Qt::AlignVCenter,
               QStringLiteral("Коллекция"));

    QFont smallFont = font();
    smallFont.setPointSize(qMax(8, smallFont.pointSize() - 1));
    p.setFont(smallFont);
    p.setPen(QColor("#7f8c8d"));
    p.drawText(QRect(16, 38, width() - 32, 20), Qt::AlignLeft | Qt::AlignVCenter,
               QStringLiteral("Всего игр: %1").arg(m_total));

    if (m_total == 0) {
        p.setPen(QColor("#95a5a6"));
        p.drawText(rect().adjusted(20, 70, -20, -20), Qt::AlignCenter,
                   QStringLiteral("Добавьте первую игру —\nздесь появится статистика."));
        return;
    }

    const int maximum = maxCount();
    const int available = barRect(0).width();

    for (int i = 0; i < 3; ++i) {
        const QRect bar = barRect(i);

        p.setFont(smallFont);
        p.setPen(QColor("#34495e"));
        p.drawText(QRect(16, bar.top(), 84, bar.height()),
                   Qt::AlignLeft | Qt::AlignVCenter, m_labels.at(i));

        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#eef1f5"));
        p.drawRoundedRect(bar, 7, 7);

        const int width = qRound(available * double(m_counts[i]) / maximum);
        if (width > 0) {
            QRect fill = bar;
            fill.setWidth(qMax(6, width));
            QColor color = m_colors.at(i);
            if (m_hover == i)
                color = color.lighter(112);
            p.setBrush(color);
            p.drawRoundedRect(fill, 7, 7);
        }

        if (m_selected == i) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor("#2c3e50"), 2));
            p.drawRoundedRect(bar.adjusted(-2, -2, 2, 2), 8, 8);
        }

        p.setPen(QColor("#2c3e50"));
        p.drawText(QRect(bar.right() + 8, bar.top(), 40, bar.height()),
                   Qt::AlignRight | Qt::AlignVCenter, QString::number(m_counts[i]));
    }

    p.setPen(QColor("#95a5a6"));
    p.drawText(QRect(16, height() - 28, width() - 32, 20),
               Qt::AlignLeft | Qt::AlignVCenter,
               QStringLiteral("Нажмите на строку, чтобы отфильтровать список"));
}

void StatsWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }

    const int index = barIndexAt(event->position().toPoint());
    if (index < 0)
        return;

    if (m_selected == index) {
        m_selected = -1;
        emit difficultyClicked(QString());
    } else {
        m_selected = index;
        emit difficultyClicked(m_labels.at(index));
    }
    update();
}

void StatsWidget::mouseMoveEvent(QMouseEvent *event)
{
    const int index = barIndexAt(event->position().toPoint());
    if (index != m_hover) {
        m_hover = index;
        setCursor(index >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
    QWidget::mouseMoveEvent(event);
}

void StatsWidget::leaveEvent(QEvent *event)
{
    if (m_hover != -1) {
        m_hover = -1;
        setCursor(Qt::ArrowCursor);
        update();
    }
    QWidget::leaveEvent(event);
}
