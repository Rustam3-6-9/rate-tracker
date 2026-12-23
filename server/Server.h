#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QPair>
#include <QTcpServer>
#include <QVector>

#include "common/Protocol.h"
#include "server/RateApi.h"

class QTcpSocket;

class Server : public QObject
{
    Q_OBJECT

public:
    explicit Server(QObject *parent = nullptr);
    ~Server() override;

    static constexpr quint16 DefaultPort = 9000;
    static constexpr int MaxHistoryPoints = 120;

    bool listen(quint16 port = DefaultPort);
    quint16 port() const;
    void startPolling();

    QByteArray handleRequest(const QByteArray &line);

    static bool convert(const QHash<QString, Quote> &quotes, const QString &from, const QString &to, double amount, double &result, QString &error);

public slots:
    void applyQuotes(const QVector<Quote> &quotes);

private slots:
    void onNewConnection();
    void onReadyRead();
    void onDisconnected();

private:
    QVector<Quote> sortedQuotes() const;
    void broadcast(const QByteArray &line);

    QTcpServer m_server;
    RateApi m_api;
    QHash<QTcpSocket *, QByteArray> m_buffers;
    QHash<QString, Quote> m_quotes;
    QHash<QString, QVector<QPair<QDateTime, double>>> m_history;
};