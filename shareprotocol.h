#ifndef SHAREPROTOCOL_H
#define SHAREPROTOCOL_H

#include <QByteArray>
#include <QJsonObject>
#include <QString>

namespace ShareProtocol {
constexpr quint16 kDefaultChatPort = 45454;
constexpr quint16 kDiscoveryPort = 45455;
constexpr int kMaxDatagramSize = 1400;

QByteArray encode(const QJsonObject &packet);
bool decode(const QByteArray &datagram, QJsonObject *packet, QString *error);
} // namespace ShareProtocol

#endif // SHAREPROTOCOL_H
