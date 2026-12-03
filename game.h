#ifndef GAME_H
#define GAME_H

#include <QList>
#include <QMetaType>
#include <QString>

struct Game
{
    int id = -1;
    QString title;
    int players = 2;
    int timeMinutes = 60;
    QString difficulty = QStringLiteral("Лёгкая");
    int year = 0;
    int rating = 0;
    QString description;
};

Q_DECLARE_METATYPE(Game)
Q_DECLARE_METATYPE(QList<Game>)

#endif // GAME_H
