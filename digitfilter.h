#ifndef DIGITFILTER_H
#define DIGITFILTER_H

#include <QObject>
#include <QString>

// Фильтр «только цифры» для поля года издания (ЛР7).
// Устанавливается на QLineEdit через installEventFilter().
class DigitFilter : public QObject
{
    Q_OBJECT

public:
    explicit DigitFilter(QObject *parent = nullptr);

    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void inputBlocked(const QString &reason);

private:
    static bool isDigitsOnly(const QString &text);
};

#endif // DIGITFILTER_H
