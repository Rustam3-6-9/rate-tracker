#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTcpSocket>
#include <QTimer>

#include "common/Protocol.h"

class Client : public QObject
{
    Q_OBJECT

public:
    explicit Client(QObject *parent = nullptr);
    ~Client() override;

    static constexpr int ReconnectIntervalMs = 3000;

    void connectToServer(const QString &host, quint16 port);
    void disconnectFromServer();
    bool isConnected() const;

    void requestRates();
    void requestHistory(const QString &symbol);
    void requestConvert(const QString &from, const QString &to, double amount);

signals:
    void connected();
    void disconnected();
    void messageReceived(const RateMessage &message);
    void errorOccurred(const QString &text);

private slots:
    void onConnected();
    void onDisconnected();
    void onReadyRead();
    void onSocketError(QAbstractSocket::SocketError error);

private:
    void send(const QByteArray &line);

    QTcpSocket m_socket;
    QTimer m_reconnectTimer;
    QByteArray m_buffer;
    QString m_host;
    quint16 m_port = 0;
    bool m_manualDisconnect = false;
};