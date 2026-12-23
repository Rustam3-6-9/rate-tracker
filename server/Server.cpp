#include "server/Server.h"

#include <QHostAddress>
#include <QTcpSocket>
#include <QtGlobal>
#include <algorithm>

Server::Server(QObject *parent)
    : QObject(parent)
{
    connect(&m_server, &QTcpServer::newConnection, this, &Server::onNewConnection);
    connect(&m_api, &RateApi::ratesReady, this, &Server::applyQuotes);
    connect(&m_api, &RateApi::statusChanged, this, [](const QString &text) {
        qInfo().noquote() << text;
    });
}

Server::~Server()
{
    for (QTcpSocket *socket : m_buffers.keys())
        socket->disconnect(this);
    m_server.disconnect(this);
    m_api.disconnect(this);
}

bool Server::listen(quint16 port)
{
    return m_server.listen(QHostAddress::LocalHost, port);
}

quint16 Server::port() const
{
    return m_server.serverPort();
}

void Server::startPolling()
{
    m_api.start();
}

void Server::onNewConnection()
{
    while (m_server.hasPendingConnections()) {
        QTcpSocket *socket = m_server.nextPendingConnection();
        m_buffers.insert(socket, QByteArray());
        connect(socket, &QTcpSocket::readyRead, this, &Server::onReadyRead);
        connect(socket, &QTcpSocket::disconnected, this, &Server::onDisconnected);
        qInfo() << "clients connected:" << m_buffers.size();
    }
}

void Server::onReadyRead()
{
    auto *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket)
        return;

    QByteArray &buffer = m_buffers[socket];
    buffer.append(socket->readAll());

    const QList<QByteArray> lines = Protocol::takeLines(buffer);
    for (const QByteArray &line : lines)
        socket->write(handleRequest(line));
}

void Server::onDisconnected()
{
    auto *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket)
        return;

    m_buffers.remove(socket);
    socket->deleteLater();
    qInfo() << "clients connected:" << m_buffers.size();
}

QByteArray Server::handleRequest(const QByteArray &line)
{
    RateRequest request;
    if (!Protocol::decodeRequest(line, request))
        return Protocol::encodeError(QStringLiteral("bad request"));

    if (request.cmd == QStringLiteral("rates"))
        return Protocol::encodeRates(sortedQuotes());

    if (request.cmd == QStringLiteral("history")) {
        const QString symbol = request.symbol.toUpper();
        if (!m_quotes.contains(symbol))
            return Protocol::encodeError(QStringLiteral("unknown symbol: ") + symbol);
        return Protocol::encodeHistory(symbol, m_history.value(symbol));
    }

    double result = 0.0;
    QString error;
    if (!convert(m_quotes, request.from, request.to, request.amount, result, error))
        return Protocol::encodeError(error);
    return Protocol::encodeConvert(result);
}

bool Server::convert(const QHash<QString, Quote> &quotes,
                     const QString &from, const QString &to,
                     double amount, double &result, QString &error)
{
    if (!qIsFinite(amount) || amount <= 0.0) {
        error = QStringLiteral("amount must be a positive number");
        return false;
    }

    const QString fromKey = from.toUpper();
    const QString toKey = to.toUpper();

    if (!quotes.contains(fromKey)) {
        error = QStringLiteral("unknown symbol: ") + fromKey;
        return false;
    }
    if (!quotes.contains(toKey)) {
        error = QStringLiteral("unknown symbol: ") + toKey;
        return false;
    }

    const double target = quotes.value(toKey).usd;
    if (target <= 0.0) {
        error = QStringLiteral("no rate for symbol: ") + toKey;
        return false;
    }

    result = amount * quotes.value(fromKey).usd / target;
    return true;
}

void Server::applyQuotes(const QVector<Quote> &quotes)
{
    for (const Quote &quote : quotes) {
        if (quote.symbol.isEmpty() || quote.usd <= 0.0)
            continue;

        m_quotes.insert(quote.symbol, quote);

        QVector<QPair<QDateTime, double>> &points = m_history[quote.symbol];
        points.append(qMakePair(quote.ts, quote.usd));
        while (points.size() > MaxHistoryPoints)
            points.removeFirst();
    }

    if (!m_quotes.isEmpty())
        broadcast(Protocol::encodeRates(sortedQuotes()));
}

QVector<Quote> Server::sortedQuotes() const
{
    QVector<Quote> quotes;
    quotes.reserve(m_quotes.size());
    for (const Quote &quote : m_quotes)
        quotes.append(quote);

    std::sort(quotes.begin(), quotes.end(), [](const Quote &a, const Quote &b) {
        return a.symbol < b.symbol;
    });
    return quotes;
}

void Server::broadcast(const QByteArray &line)
{
    for (QTcpSocket *socket : m_buffers.keys())
        socket->write(line);
}