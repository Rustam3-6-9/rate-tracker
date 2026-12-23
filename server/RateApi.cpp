#include "server/RateApi.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QtGlobal>

RateApi::RateApi(QObject *parent)
    : QObject(parent)
{
    connect(&m_nam, &QNetworkAccessManager::finished, this, &RateApi::onFinished);
    connect(&m_fiatTimer, &QTimer::timeout, this, &RateApi::fetchFiat);
    connect(&m_cryptoTimer, &QTimer::timeout, this, &RateApi::fetchCrypto);
}

RateApi::~RateApi()
{
    m_nam.disconnect(this);
}

void RateApi::start()
{
    m_fiatTimer.start(BaseIntervalMs);
    m_cryptoTimer.start(BaseIntervalMs);
    fetchFiat();
    fetchCrypto();
}

void RateApi::fetchFiat()
{
    send(QUrl(QStringLiteral("https://www.cbr-xml-daily.ru/daily_json.js")),
         QStringLiteral("fiat"));
}

void RateApi::fetchCrypto()
{
    send(QUrl(QStringLiteral("https://api.coingecko.com/api/v3/simple/price"
                             "?ids=bitcoin,ethereum,solana&vs_currencies=usd,rub")),
         QStringLiteral("crypto"));
}

void RateApi::send(const QUrl &url, const QString &kind)
{
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::User, kind);
    request.setTransferTimeout(TransferTimeoutMs);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("RateTracker/1.0"));
    m_nam.get(request);
}

void RateApi::onFinished(QNetworkReply *reply)
{
    reply->deleteLater();

    const QString kind = reply->request().attribute(QNetworkRequest::User).toString();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    QTimer *timer = (kind == QStringLiteral("crypto")) ? &m_cryptoTimer : &m_fiatTimer;

    if (status == 429) {
        const int retryAfter = reply->rawHeader("Retry-After").toInt();
        timer->setInterval(nextBackoff(timer->interval(), retryAfter));
        emit statusChanged(QStringLiteral("%1: 429, next attempt in %2 s")
                               .arg(kind)
                               .arg(timer->interval() / 1000));
        return;
    }

    if (reply->error() != QNetworkReply::NoError) {
        emit statusChanged(QStringLiteral("%1: %2").arg(kind, reply->errorString()));
        return;
    }

    const QByteArray body = reply->readAll();
    const QDateTime ts = QDateTime::currentDateTimeUtc();
    const QVector<Quote> quotes = (kind == QStringLiteral("crypto"))
                                      ? parseCrypto(body, ts)
                                      : parseFiat(body, ts);

    if (quotes.isEmpty()) {
        emit statusChanged(QStringLiteral("%1: no usable data in response").arg(kind));
        return;
    }

    timer->setInterval(BaseIntervalMs);
    emit statusChanged(QStringLiteral("%1: %2 quotes").arg(kind).arg(quotes.size()));
    emit ratesReady(quotes);
}

int RateApi::nextBackoff(int currentMs, int retryAfterSeconds)
{
    int interval = BaseIntervalMs;
    if (currentMs >= BaseIntervalMs)
        interval = qMin(currentMs * 2, MaxIntervalMs);
    if (retryAfterSeconds > 0)
        interval = qMax(interval, qMin(retryAfterSeconds, 3600) * 1000);
    return interval;
}

QString RateApi::symbolForId(const QString &id)
{
    if (id == QStringLiteral("bitcoin"))
        return QStringLiteral("BTC");
    if (id == QStringLiteral("ethereum"))
        return QStringLiteral("ETH");
    if (id == QStringLiteral("solana"))
        return QStringLiteral("SOL");
    return QString();
}

double RateApi::ratePerUnit(const QJsonObject &item)
{
    const QJsonValue value = item.value(QStringLiteral("Value"));
    const QJsonValue nominal = item.value(QStringLiteral("Nominal"));
    if (!value.isDouble() || !nominal.isDouble())
        return 0.0;
    const int units = nominal.toInt();
    if (units <= 0)
        return 0.0;
    return value.toDouble() / units;
}

QVector<Quote> RateApi::parseCrypto(const QByteArray &json, const QDateTime &ts)
{
    QVector<Quote> quotes;
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        return quotes;

    const QJsonObject root = document.object();
    for (auto it = root.begin(); it != root.end(); ++it) {
        const QString symbol = symbolForId(it.key());
        if (symbol.isEmpty() || !it.value().isObject())
            continue;

        const QJsonObject coin = it.value().toObject();
        const QJsonValue usd = coin.value(QStringLiteral("usd"));
        const QJsonValue rub = coin.value(QStringLiteral("rub"));
        if (!usd.isDouble() || !rub.isDouble())
            continue;
        if (usd.toDouble() <= 0.0 || rub.toDouble() <= 0.0)
            continue;

        Quote quote;
        quote.symbol = symbol;
        quote.usd = usd.toDouble();
        quote.rub = rub.toDouble();
        quote.ts = ts;
        quotes.append(quote);
    }
    return quotes;
}

QVector<Quote> RateApi::parseFiat(const QByteArray &json, const QDateTime &ts)
{
    QVector<Quote> quotes;
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        return quotes;

    const QJsonObject valute = document.object().value(QStringLiteral("Valute")).toObject();
    if (valute.isEmpty())
        return quotes;

    const QJsonValue usdValue = valute.value(QStringLiteral("USD"));
    if (!usdValue.isObject())
        return quotes;
    const double usdRub = ratePerUnit(usdValue.toObject());
    if (usdRub <= 0.0)
        return quotes;

    Quote rub;
    rub.symbol = QStringLiteral("RUB");
    rub.usd = 1.0 / usdRub;
    rub.rub = 1.0;
    rub.ts = ts;
    quotes.append(rub);

    for (auto it = valute.begin(); it != valute.end(); ++it) {
        if (!it.value().isObject())
            continue;
        const QJsonObject item = it.value().toObject();
        const QString code = item.value(QStringLiteral("CharCode")).toString();
        const double perUnit = ratePerUnit(item);
        if (code.isEmpty() || perUnit <= 0.0)
            continue;

        Quote quote;
        quote.symbol = code;
        quote.rub = perUnit;
        quote.usd = perUnit / usdRub;
        quote.ts = ts;
        quotes.append(quote);
    }
    return quotes;
}