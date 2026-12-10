#include "gameshare.h"

#include "shareprotocol.h"

#include <QAbstractSocket>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>
#include <QUdpSocket>
#include <QUuid>

GameShare::GameShare(QObject *parent)
    : QObject(parent)
{
}

QStringList GameShare::localAddresses()
{
    QStringList result;
    const auto entries = QNetworkInterface::allAddresses();
    for (const QHostAddress &address : entries) {
        if (address.protocol() == QAbstractSocket::IPv4Protocol
            && !address.isLoopback()) {
            result << address.toString();
        }
    }
    return result;
}

QList<QHostAddress> GameShare::broadcastTargets()
{
    QList<QHostAddress> targets;
    const auto addTarget = [&targets](const QHostAddress &address) {
        if (!address.isNull() && !targets.contains(address))
            targets.append(address);
    };

    addTarget(QHostAddress::Broadcast);

    const auto interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &iface : interfaces) {
        const auto flags = iface.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning))
            continue;
        if (flags & QNetworkInterface::IsLoopBack)
            continue;
        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol)
                continue;
            addTarget(entry.broadcast());
        }
    }

    addTarget(QHostAddress::LocalHost);
    return targets;
}

bool GameShare::start(const QString &name, quint16 chatPort, QString *error)
{
    stop();

    m_name = name;
    m_id = QUuid::createUuid().toString(QUuid::WithoutBraces);

    m_chatSocket = new QUdpSocket(this);
    m_discoverySocket = new QUdpSocket(this);

    connect(m_chatSocket, &QUdpSocket::readyRead,
            this, &GameShare::readChatSocket);
    connect(m_discoverySocket, &QUdpSocket::readyRead,
            this, &GameShare::readDiscoverySocket);
    connect(m_chatSocket, &QUdpSocket::errorOccurred, this,
            [this](QAbstractSocket::SocketError) {
                emit networkError(QStringLiteral("Ошибка сокета обмена: %1")
                                      .arg(m_chatSocket->errorString()));
            });
    connect(m_discoverySocket, &QUdpSocket::errorOccurred, this,
            [this](QAbstractSocket::SocketError) {
                emit networkError(QStringLiteral("Ошибка сокета обнаружения: %1")
                                      .arg(m_discoverySocket->errorString()));
            });

    if (!m_chatSocket->bind(QHostAddress::AnyIPv4, chatPort,
                            QUdpSocket::DontShareAddress)) {
        if (error)
            *error = QStringLiteral("Порт %1 занят или недоступен: %2")
                         .arg(chatPort)
                         .arg(m_chatSocket->errorString());
        stop();
        return false;
    }

    if (!m_discoverySocket->bind(QHostAddress::AnyIPv4, ShareProtocol::kDiscoveryPort,
                                 QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        if (error)
            *error = QStringLiteral("Не удалось открыть порт обнаружения %1: %2")
                         .arg(ShareProtocol::kDiscoveryPort)
                         .arg(m_discoverySocket->errorString());
        stop();
        return false;
    }

    m_chatPort = chatPort;
    emit logLine(QStringLiteral("[BIND] обмен на порту %1, обнаружение на порту %2")
                     .arg(chatPort)
                     .arg(ShareProtocol::kDiscoveryPort));
    discover();
    return true;
}

void GameShare::stop()
{
    if (m_chatSocket)
        sendBye();

    if (m_chatSocket) {
        m_chatSocket->close();
        m_chatSocket->deleteLater();
        m_chatSocket = nullptr;
    }
    if (m_discoverySocket) {
        m_discoverySocket->close();
        m_discoverySocket->deleteLater();
        m_discoverySocket = nullptr;
    }
    m_chatPort = 0;
}

bool GameShare::isRunning() const
{
    return m_chatSocket && m_chatSocket->state() == QAbstractSocket::BoundState;
}

bool GameShare::send(const QJsonObject &packet, const QHostAddress &address,
                         quint16 port)
{
    if (!m_chatSocket) {
        emit networkError(QStringLiteral("Сокет не создан: сначала запустите сеть"));
        return false;
    }

    const QByteArray datagram = ShareProtocol::encode(packet);
    if (datagram.size() > ShareProtocol::kMaxDatagramSize) {
        emit networkError(QStringLiteral("Пакет размером %1 байт превышает лимит %2 байт")
                              .arg(datagram.size())
                              .arg(ShareProtocol::kMaxDatagramSize));
        return false;
    }

    const qint64 written = m_chatSocket->writeDatagram(datagram, address, port);
    if (written != datagram.size()) {
        emit networkError(QStringLiteral("Отправка на %1:%2 не выполнена: %3")
                              .arg(address.toString())
                              .arg(port)
                              .arg(m_chatSocket->errorString()));
        return false;
    }
    return true;
}

void GameShare::discover()
{
    if (!isRunning())
        return;

    QJsonObject packet;
    packet[QStringLiteral("type")] = QStringLiteral("hello");
    packet[QStringLiteral("id")] = m_id;
    packet[QStringLiteral("name")] = m_name;
    packet[QStringLiteral("port")] = int(m_chatPort);

    const auto targets = broadcastTargets();
    for (const QHostAddress &address : targets)
        send(packet, address, ShareProtocol::kDiscoveryPort);

    emit logLine(QStringLiteral("[DISCOVER] объявление разослано на %1 адресов")
                     .arg(targets.size()));
}

void GameShare::sendBye()
{
    if (!isRunning())
        return;

    QJsonObject packet;
    packet[QStringLiteral("type")] = QStringLiteral("bye");
    packet[QStringLiteral("id")] = m_id;
    packet[QStringLiteral("name")] = m_name;

    const auto targets = broadcastTargets();
    for (const QHostAddress &address : targets)
        send(packet, address, ShareProtocol::kDiscoveryPort);
    emit logLine(QStringLiteral("[BYE] отправлено прощание"));
}

QString GameShare::sendMessage(const QHostAddress &address, quint16 port,
                                   const QString &text, bool requestAck, QString *error)
{
    if (!isRunning()) {
        if (error)
            *error = QStringLiteral("Сеть не запущена");
        return {};
    }
    if (text.trimmed().isEmpty()) {
        if (error)
            *error = QStringLiteral("Пустое сообщение не отправляется");
        return {};
    }

    const QString messageId = QUuid::createUuid().toString(QUuid::WithoutBraces);

    QJsonObject packet;
    packet[QStringLiteral("type")] = QStringLiteral("msg");
    packet[QStringLiteral("id")] = m_id;
    packet[QStringLiteral("name")] = m_name;
    packet[QStringLiteral("port")] = int(m_chatPort);
    packet[QStringLiteral("msgId")] = messageId;
    packet[QStringLiteral("text")] = text;
    packet[QStringLiteral("ack")] = requestAck;

    if (!send(packet, address, port)) {
        if (error)
            *error = QStringLiteral("Сообщение не отправлено, подробности в журнале");
        return {};
    }

    emit logLine(QStringLiteral("[SEND] %1:%2, %3 байт, код %4")
                     .arg(address.toString())
                     .arg(port)
                     .arg(ShareProtocol::encode(packet).size())
                     .arg(messageId.left(8)));
    return messageId;
}

void GameShare::readChatSocket()
{
    readSocket(m_chatSocket);
}

void GameShare::readDiscoverySocket()
{
    readSocket(m_discoverySocket);
}

void GameShare::readSocket(QUdpSocket *socket)
{
    if (!socket)
        return;

    while (socket->hasPendingDatagrams()) {
        QByteArray buffer(int(socket->pendingDatagramSize()), Qt::Uninitialized);
        QHostAddress sender;
        quint16 senderPort = 0;
        const qint64 read = socket->readDatagram(buffer.data(), buffer.size(),
                                                 &sender, &senderPort);
        if (read < 0) {
            emit networkError(QStringLiteral("Приём не удался: %1")
                                  .arg(socket->errorString()));
            continue;
        }
        buffer.resize(int(read));

        QJsonObject packet;
        QString problem;
        if (!ShareProtocol::decode(buffer, &packet, &problem)) {
            emit logLine(QStringLiteral("[DROP] от %1: %2")
                             .arg(sender.toString(), problem));
            continue;
        }
        handlePacket(packet, sender, senderPort);
    }
}

void GameShare::handlePacket(const QJsonObject &packet, const QHostAddress &sender,
                                 quint16 senderPort)
{
    const QString senderId = packet.value(QStringLiteral("id")).toString();
    if (senderId == m_id)
        return;

    const QString type = packet.value(QStringLiteral("type")).toString();
    const QString senderName = packet.value(QStringLiteral("name")).toString();
    const int declaredPort = packet.value(QStringLiteral("port")).toInt(0);
    const quint16 senderChatPort =
        declaredPort > 0 ? quint16(declaredPort) : senderPort;

    if (type == QLatin1String("hello")) {
        emit peerFound(senderId, senderName, sender, senderChatPort);
        emit logLine(QStringLiteral("[HELLO] %1 (%2:%3)")
                         .arg(senderName, sender.toString())
                         .arg(senderChatPort));

        QJsonObject answer;
        answer[QStringLiteral("type")] = QStringLiteral("hello_ack");
        answer[QStringLiteral("id")] = m_id;
        answer[QStringLiteral("name")] = m_name;
        answer[QStringLiteral("port")] = int(m_chatPort);
        send(answer, sender, senderChatPort);
        return;
    }

    if (type == QLatin1String("hello_ack")) {
        emit peerFound(senderId, senderName, sender, senderChatPort);
        emit logLine(QStringLiteral("[HELLO_ACK] %1 (%2:%3)")
                         .arg(senderName, sender.toString())
                         .arg(senderChatPort));
        return;
    }

    if (type == QLatin1String("msg")) {
        const QString messageId = packet.value(QStringLiteral("msgId")).toString();
        emit messageReceived(senderName,
                             packet.value(QStringLiteral("text")).toString(),
                             sender, senderChatPort, messageId);
        emit logLine(QStringLiteral("[RECV] от %1, код %2")
                         .arg(senderName, messageId.left(8)));

        if (packet.value(QStringLiteral("ack")).toBool()) {
            QJsonObject confirmation;
            confirmation[QStringLiteral("type")] = QStringLiteral("ack");
            confirmation[QStringLiteral("id")] = m_id;
            confirmation[QStringLiteral("ackFor")] = messageId;
            send(confirmation, sender, senderChatPort);
        }
        return;
    }

    if (type == QLatin1String("ack")) {
        const QString messageId = packet.value(QStringLiteral("ackFor")).toString();
        emit deliveryConfirmed(messageId);
        emit logLine(QStringLiteral("[ACK] подтверждена доставка, код %1")
                         .arg(messageId.left(8)));
        return;
    }

    if (type == QLatin1String("bye")) {
        emit peerLeft(senderId, senderName);
        emit logLine(QStringLiteral("[BYE] %1 покинул сеть").arg(senderName));
        return;
    }

    emit logLine(QStringLiteral("[DROP] неизвестный тип пакета: %1").arg(type));
}


