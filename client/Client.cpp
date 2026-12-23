#include "client/Client.h"

Client::Client(QObject *parent)
    : QObject(parent)
{
    m_reconnectTimer.setSingleShot(true);
    m_reconnectTimer.setInterval(ReconnectIntervalMs);

    connect(&m_socket, &QTcpSocket::connected, this, &Client::onConnected);
    connect(&m_socket, &QTcpSocket::disconnected, this, &Client::onDisconnected);
    connect(&m_socket, &QTcpSocket::readyRead, this, &Client::onReadyRead);
    connect(&m_socket, &QAbstractSocket::errorOccurred, this, &Client::onSocketError);
    connect(&m_reconnectTimer, &QTimer::timeout, this, [this]() {
        m_socket.connectToHost(m_host, m_port);
    });
}

Client::~Client()
{
    m_socket.disconnect(this);
    m_reconnectTimer.disconnect(this);
}

void Client::connectToServer(const QString &host, quint16 port)
{
    m_host = host;
    m_port = port;
    m_manualDisconnect = false;
    m_buffer.clear();
    m_reconnectTimer.stop();
    if (m_socket.state() != QAbstractSocket::UnconnectedState)
        m_socket.abort();
    m_socket.connectToHost(m_host, m_port);
}

void Client::disconnectFromServer()
{
    m_manualDisconnect = true;
    m_reconnectTimer.stop();
    m_socket.disconnectFromHost();
}

bool Client::isConnected() const
{
    return m_socket.state() == QAbstractSocket::ConnectedState;
}

void Client::requestRates()
{
    send(Protocol::encodeRatesRequest());
}

void Client::requestHistory(const QString &symbol)
{
    send(Protocol::encodeHistoryRequest(symbol));
}

void Client::requestConvert(const QString &from, const QString &to, double amount)
{
    send(Protocol::encodeConvertRequest(from, to, amount));
}

void Client::send(const QByteArray &line)
{
    if (!isConnected()) {
        emit errorOccurred(QStringLiteral("not connected to server"));
        return;
    }
    m_socket.write(line);
}

void Client::onConnected()
{
    m_reconnectTimer.stop();
    m_buffer.clear();
    emit connected();
    requestRates();
}

void Client::onDisconnected()
{
    m_buffer.clear();
    emit disconnected();
    if (!m_manualDisconnect)
        m_reconnectTimer.start();
}

void Client::onReadyRead()
{
    m_buffer.append(m_socket.readAll());
    const QList<QByteArray> lines = Protocol::takeLines(m_buffer);
    for (const QByteArray &line : lines) {
        RateMessage message;
        if (Protocol::decodeMessage(line, message))
            emit messageReceived(message);
        else
            emit errorOccurred(QStringLiteral("malformed message from server"));
    }
}

void Client::onSocketError(QAbstractSocket::SocketError)
{
    emit errorOccurred(m_socket.errorString());
    if (!m_manualDisconnect && m_socket.state() == QAbstractSocket::UnconnectedState)
        m_reconnectTimer.start();
}