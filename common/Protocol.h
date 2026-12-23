#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QPair>
#include <QString>
#include <QVector>
#include <QMetaType>

struct Quote
{
    QString symbol;
    double usd = 0.0;
    double rub = 0.0;
    QDateTime ts;
};
Q_DECLARE_METATYPE(Quote)

struct RateRequest
{
    QString cmd;
    QString symbol;
    QString from;
    QString to;
    double amount = 0.0;
};

struct RateMessage
{
    QString type;
    QVector<Quote> quotes;
    QString symbol;
    QVector<QPair<QDateTime, double>> points;
    double result = 0.0;
    QString msg;
};
Q_DECLARE_METATYPE(RateMessage)

class Protocol
{
public:
    static QList<QByteArray> takeLines(QByteArray &buffer);

    static QByteArray encodeRatesRequest();
    static QByteArray encodeHistoryRequest(const QString &symbol);
    static QByteArray encodeConvertRequest(const QString &from, const QString &to, double amount);

    static QByteArray encodeRates(const QVector<Quote> &quotes);
    static QByteArray encodeHistory(const QString &symbol, const QVector<QPair<QDateTime, double>> &points);
    static QByteArray encodeConvert(double result);
    static QByteArray encodeError(const QString &msg);

    static bool decodeRequest(const QByteArray &line, RateRequest &request);
    static bool decodeMessage(const QByteArray &line, RateMessage &message);

private:
    static QByteArray toLine(const QJsonObject &object);
    static bool parseObject(const QByteArray &line, QJsonObject &object);
};