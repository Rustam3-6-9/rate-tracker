#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVector>

#include "common/Protocol.h"

class QJsonObject;
class QNetworkReply;

class RateApi : public QObject
{
    Q_OBJECT

public:
    explicit RateApi(QObject *parent = nullptr);
    ~RateApi() override;

    static constexpr int BaseIntervalMs = 120000;
    static constexpr int MaxIntervalMs = 900000;
    static constexpr int TransferTimeoutMs = 10000;

    static QVector<Quote> parseFiat(const QByteArray &json, const QDateTime &ts);
    static QVector<Quote> parseCrypto(const QByteArray &json, const QDateTime &ts);
    static int nextBackoff(int currentMs, int retryAfterSeconds = 0);

    void start();

signals:
    void ratesReady(const QVector<Quote> &quotes);
    void statusChanged(const QString &text);

private slots:
    void fetchFiat();
    void fetchCrypto();
    void onFinished(QNetworkReply *reply);

private:
    void send(const QUrl &url, const QString &kind);
    static QString symbolForId(const QString &id);
    static double ratePerUnit(const QJsonObject &item);

    QNetworkAccessManager m_nam;
    QTimer m_fiatTimer;
    QTimer m_cryptoTimer;
};