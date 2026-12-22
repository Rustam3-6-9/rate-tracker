#include "common/Protocol.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QtGlobal>

QList<QByteArray> Protocol::takeLines(QByteArray &buffer)
{
    QList<QByteArray> lines;
    int index = buffer.indexOf('\n');
    while (index >= 0) {
        QByteArray line = buffer.left(index);
        buffer.remove(0, index + 1);
        if (line.endsWith('\r'))
            line.chop(1);
        if (!line.trimmed().isEmpty())
            lines.append(line);
        index = buffer.indexOf('\n');
    }
    return lines;
}

QByteArray Protocol::encodeRatesRequest()
{
    return toLine(QJsonObject{{QStringLiteral("cmd"), QStringLiteral("rates")}});
}

QByteArray Protocol::encodeHistoryRequest(const QString &symbol)
{
    return toLine(QJsonObject{{QStringLiteral("cmd"), QStringLiteral("history")},
                              {QStringLiteral("symbol"), symbol}});
}

QByteArray Protocol::encodeConvertRequest(const QString &from, const QString &to, double amount)
{
    return toLine(QJsonObject{{QStringLiteral("cmd"), QStringLiteral("convert")},
                              {QStringLiteral("from"), from},
                              {QStringLiteral("to"), to},
                              {QStringLiteral("amount"), amount}});
}

QByteArray Protocol::encodeRates(const QVector<Quote> &quotes)
{
    QJsonArray data;
    for (const Quote &quote : quotes) {
        data.append(QJsonObject{{QStringLiteral("s"), quote.symbol},
                                {QStringLiteral("usd"), quote.usd},
                                {QStringLiteral("rub"), quote.rub},
                                {QStringLiteral("ts"), quote.ts.toString(Qt::ISODateWithMs)}});
    }
    return toLine(QJsonObject{{QStringLiteral("type"), QStringLiteral("rates")},
                              {QStringLiteral("data"), data}});
}

QByteArray Protocol::encodeHistory(const QString &symbol,
                                   const QVector<QPair<QDateTime, double>> &points)
{
    QJsonArray data;
    for (const auto &point : points) {
        data.append(QJsonObject{{QStringLiteral("t"), point.first.toString(Qt::ISODateWithMs)},
                                {QStringLiteral("p"), point.second}});
    }
    return toLine(QJsonObject{{QStringLiteral("type"), QStringLiteral("history")},
                              {QStringLiteral("symbol"), symbol},
                              {QStringLiteral("data"), data}});
}

QByteArray Protocol::encodeConvert(double result)
{
    return toLine(QJsonObject{{QStringLiteral("type"), QStringLiteral("convert")},
                              {QStringLiteral("result"), result}});
}

QByteArray Protocol::encodeError(const QString &msg)
{
    return toLine(QJsonObject{{QStringLiteral("type"), QStringLiteral("error")},
                              {QStringLiteral("msg"), msg}});
}

bool Protocol::decodeRequest(const QByteArray &line, RateRequest &request)
{
    QJsonObject object;
    if (!parseObject(line, object))
        return false;

    const QJsonValue cmd = object.value(QStringLiteral("cmd"));
    if (!cmd.isString())
        return false;

    RateRequest parsed;
    parsed.cmd = cmd.toString();

    if (parsed.cmd == QStringLiteral("rates")) {
        request = parsed;
        return true;
    }

    if (parsed.cmd == QStringLiteral("history")) {
        const QJsonValue symbol = object.value(QStringLiteral("symbol"));
        if (!symbol.isString() || symbol.toString().isEmpty())
            return false;
        parsed.symbol = symbol.toString();
        request = parsed;
        return true;
    }

    if (parsed.cmd == QStringLiteral("convert")) {
        const QJsonValue from = object.value(QStringLiteral("from"));
        const QJsonValue to = object.value(QStringLiteral("to"));
        const QJsonValue amount = object.value(QStringLiteral("amount"));
        if (!from.isString() || from.toString().isEmpty())
            return false;
        if (!to.isString() || to.toString().isEmpty())
            return false;
        if (!amount.isDouble() || !qIsFinite(amount.toDouble()))
            return false;
        parsed.from = from.toString();
        parsed.to = to.toString();
        parsed.amount = amount.toDouble();
        request = parsed;
        return true;
    }

    return false;
}

bool Protocol::decodeMessage(const QByteArray &line, RateMessage &message)
{
    QJsonObject object;
    if (!parseObject(line, object))
        return false;

    const QJsonValue type = object.value(QStringLiteral("type"));
    if (!type.isString())
        return false;

    RateMessage parsed;
    parsed.type = type.toString();

    if (parsed.type == QStringLiteral("rates")) {
        const QJsonValue data = object.value(QStringLiteral("data"));
        if (!data.isArray())
            return false;
        const QJsonArray array = data.toArray();
        for (const QJsonValue &value : array) {
            if (!value.isObject())
                return false;
            const QJsonObject item = value.toObject();
            const QJsonValue symbol = item.value(QStringLiteral("s"));
            const QJsonValue usd = item.value(QStringLiteral("usd"));
            const QJsonValue rub = item.value(QStringLiteral("rub"));
            const QJsonValue ts = item.value(QStringLiteral("ts"));
            if (!symbol.isString() || !usd.isDouble() || !rub.isDouble() || !ts.isString())
                return false;
            Quote quote;
            quote.symbol = symbol.toString();
            quote.usd = usd.toDouble();
            quote.rub = rub.toDouble();
            quote.ts = QDateTime::fromString(ts.toString(), Qt::ISODate);
            if (!quote.ts.isValid())
                return false;
            parsed.quotes.append(quote);
        }
        message = parsed;
        return true;
    }

    if (parsed.type == QStringLiteral("history")) {
        const QJsonValue symbol = object.value(QStringLiteral("symbol"));
        const QJsonValue data = object.value(QStringLiteral("data"));
        if (!symbol.isString() || !data.isArray())
            return false;
        const QJsonArray array = data.toArray();
        for (const QJsonValue &value : array) {
            if (!value.isObject())
                return false;
            const QJsonObject item = value.toObject();
            const QJsonValue t = item.value(QStringLiteral("t"));
            const QJsonValue p = item.value(QStringLiteral("p"));
            if (!t.isString() || !p.isDouble())
                return false;
            const QDateTime ts = QDateTime::fromString(t.toString(), Qt::ISODate);
            if (!ts.isValid())
                return false;
            parsed.points.append(qMakePair(ts, p.toDouble()));
        }
        parsed.symbol = symbol.toString();
        message = parsed;
        return true;
    }

    if (parsed.type == QStringLiteral("convert")) {
        const QJsonValue result = object.value(QStringLiteral("result"));
        if (!result.isDouble())
            return false;
        parsed.result = result.toDouble();
        message = parsed;
        return true;
    }

    if (parsed.type == QStringLiteral("error")) {
        const QJsonValue msg = object.value(QStringLiteral("msg"));
        if (!msg.isString())
            return false;
        parsed.msg = msg.toString();
        message = parsed;
        return true;
    }

    return false;
}

QByteArray Protocol::toLine(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
}

bool Protocol::parseObject(const QByteArray &line, QJsonObject &object)
{
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(line, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        return false;
    object = document.object();
    return true;
}