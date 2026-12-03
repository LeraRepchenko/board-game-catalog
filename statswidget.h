#ifndef STATSWIDGET_H
#define STATSWIDGET_H

#include <QColor>
#include <QList>
#include <QStringList>
#include <QWidget>

#include "game.h"

class QMouseEvent;
class QPaintEvent;

// Кастомный виджет статистики коллекции (ЛР6).
// Рисует диаграмму по сложности через QPainter/paintEvent,
// реагирует на мышь и сообщает окну выбранную сложность.
class StatsWidget : public QWidget
{
    Q_OBJECT

public:
    explicit StatsWidget(QWidget *parent = nullptr);

    void setGames(const QList<Game> &games);
    void clearSelection();
    QString selectedDifficulty() const;

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void difficultyClicked(const QString &difficulty);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    int barIndexAt(const QPoint &pos) const;
    QRect barRect(int index) const;
    int maxCount() const;

    QStringList m_labels;
    QList<QColor> m_colors;
    int m_counts[3] = {0, 0, 0};
    int m_total = 0;
    int m_selected = -1;
    int m_hover = -1;
};

#endif // STATSWIDGET_H
