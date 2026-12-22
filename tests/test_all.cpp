#include "test_all.h"

#include <QtTest>
#include <QStringList>
#include "common/Protocol.h"
#include "server/RateApi.h"

static Quote findQuote(const QVector<Quote> &quotes, const QString &symbol)
{
    for (const Quote &quote : quotes) {
        if (quote.symbol == symbol)
            return quote;
    }
    return Quote();
}

void TestAll::initTestCase() {}
void TestAll::cleanupTestCase() {}
void TestAll::init() {}
void TestAll::cleanup() {}

void TestAll::takeLines_data()
{
    QTest::addColumn<QByteArray>("input");
    QTest::addColumn<QStringList>("lines");
    QTest::addColumn<QByteArray>("tail");

    QTest::newRow("empty") << QByteArray("") << QStringList{} << QByteArray("");
    QTest::newRow("partial") << QByteArray("abc") << QStringList{} << QByteArray("abc");
    QTest::newRow("one") << QByteArray("abc\n") << QStringList{"abc"} << QByteArray("");
    QTest::newRow("two") << QByteArray("abc\ndef\n") << QStringList{"abc", "def"} << QByteArray("");
    QTest::newRow("two and tail") << QByteArray("abc\ndef\ngh") << QStringList{"abc", "def"} << QByteArray("gh");
    QTest::newRow("crlf") << QByteArray("abc\r\ndef\r\n") << QStringList{"abc", "def"} << QByteArray("");
    QTest::newRow("blank lines") << QByteArray("\n\nabc\n\n") << QStringList{"abc"} << QByteArray("");
    QTest::newRow("spaces only") << QByteArray("   \nabc\n") << QStringList{"abc"} << QByteArray("");
}

void TestAll::takeLines()
{
    QFETCH(QByteArray, input);
    QFETCH(QStringList, lines);
    QFETCH(QByteArray, tail);

    QByteArray buffer = input;
    const QList<QByteArray> taken = Protocol::takeLines(buffer);

    QStringList actual;
    for (const QByteArray &line : taken)
        actual.append(QString::fromUtf8(line));

    QCOMPARE(actual, lines);
    QCOMPARE(buffer, tail);

    const QByteArray before = buffer;
    QCOMPARE(int(Protocol::takeLines(buffer).size()), 0);
    QCOMPARE(buffer, before);
}

void TestAll::requestRoundTrip_data()
{
    QTest::addColumn<QString>("cmd");
    QTest::addColumn<QString>("symbol");
    QTest::addColumn<QString>("from");
    QTest::addColumn<QString>("to");
    QTest::addColumn<double>("amount");

    QTest::newRow("rates") << QStringLiteral("rates") << QString() << QString() << QString() << 0.0;
    QTest::newRow("history") << QStringLiteral("history") << QStringLiteral("BTC") << QString() << QString() << 0.0;
    QTest::newRow("convert crypto") << QStringLiteral("convert") << QString() << QStringLiteral("BTC") << QStringLiteral("RUB") << 2.5;
    QTest::newRow("convert fiat") << QStringLiteral("convert") << QString() << QStringLiteral("USD") << QStringLiteral("EUR") << 100.0;
}

void TestAll::requestRoundTrip()
{
    QFETCH(QString, cmd);
    QFETCH(QString, symbol);
    QFETCH(QString, from);
    QFETCH(QString, to);
    QFETCH(double, amount);

    QByteArray line;
    if (cmd == QStringLiteral("rates"))
        line = Protocol::encodeRatesRequest();
    else if (cmd == QStringLiteral("history"))
        line = Protocol::encodeHistoryRequest(symbol);
    else
        line = Protocol::encodeConvertRequest(from, to, amount);

    QVERIFY(line.endsWith('\n'));

    RateRequest request;
    QVERIFY(Protocol::decodeRequest(line, request));
    QCOMPARE(request.cmd, cmd);
    QCOMPARE(request.symbol, symbol);
    QCOMPARE(request.from, from);
    QCOMPARE(request.to, to);
    QVERIFY(qAbs(request.amount - amount) < 1e-9);
}

void TestAll::decodeRequestInvalid_data()
{
    QTest::addColumn<QByteArray>("line");

    QTest::newRow("empty") << QByteArray("");
    QTest::newRow("not json") << QByteArray("not json");
    QTest::newRow("array") << QByteArray("[]");
    QTest::newRow("no cmd") << QByteArray(R"({"symbol":"BTC"})");
    QTest::newRow("cmd number") << QByteArray(R"({"cmd":1})");
    QTest::newRow("unknown cmd") << QByteArray(R"({"cmd":"ping"})");
    QTest::newRow("history no symbol") << QByteArray(R"({"cmd":"history"})");
    QTest::newRow("history empty symbol") << QByteArray(R"({"cmd":"history","symbol":""})");
    QTest::newRow("history symbol number") << QByteArray(R"({"cmd":"history","symbol":5})");
    QTest::newRow("convert no amount") << QByteArray(R"({"cmd":"convert","from":"BTC","to":"RUB"})");
    QTest::newRow("convert empty from") << QByteArray(R"({"cmd":"convert","from":"","to":"RUB","amount":1})");
    QTest::newRow("convert empty to") << QByteArray(R"({"cmd":"convert","from":"BTC","to":"","amount":1})");
    QTest::newRow("convert amount string") << QByteArray(R"({"cmd":"convert","from":"BTC","to":"RUB","amount":"1"})");
    QTest::newRow("convert amount infinite") << QByteArray(R"({"cmd":"convert","from":"BTC","to":"RUB","amount":1e400})");
}

void TestAll::decodeRequestInvalid()
{
    QFETCH(QByteArray, line);
    RateRequest request;
    QVERIFY(!Protocol::decodeRequest(line, request));
}

void TestAll::ratesRoundTrip()
{
    const QDateTime ts = QDateTime::fromString(QStringLiteral("2026-12-22T12:00:00Z"), Qt::ISODate);

    Quote btc;
    btc.symbol = QStringLiteral("BTC");
    btc.usd = 97000.0;
    btc.rub = 8900000.0;
    btc.ts = ts;

    Quote eur;
    eur.symbol = QStringLiteral("EUR");
    eur.usd = 1.0810810810810811;
    eur.rub = 100.0;
    eur.ts = ts;

    const QVector<Quote> quotes{btc, eur};
    const QByteArray line = Protocol::encodeRates(quotes);

    RateMessage message;
    QVERIFY(Protocol::decodeMessage(line, message));
    QCOMPARE(message.type, QStringLiteral("rates"));
    QCOMPARE(int(message.quotes.size()), 2);
    QCOMPARE(message.quotes[0].symbol, btc.symbol);
    QCOMPARE(message.quotes[0].ts, ts);
    QVERIFY(qAbs(message.quotes[0].usd - btc.usd) < 1e-6);
    QVERIFY(qAbs(message.quotes[0].rub - btc.rub) < 1e-6);
    QCOMPARE(message.quotes[1].symbol, eur.symbol);
    QVERIFY(qAbs(message.quotes[1].usd - eur.usd) < 1e-12);
    QVERIFY(qAbs(message.quotes[1].rub - eur.rub) < 1e-12);
}

void TestAll::emptyRates()
{
    const QByteArray line = Protocol::encodeRates(QVector<Quote>{});
    RateMessage message;
    QVERIFY(Protocol::decodeMessage(line, message));
    QCOMPARE(message.type, QStringLiteral("rates"));
    QCOMPARE(int(message.quotes.size()), 0);
}

void TestAll::historyRoundTrip()
{
    const QDateTime t0 = QDateTime::fromString(QStringLiteral("2026-12-22T12:00:00Z"), Qt::ISODate);
    const QVector<QPair<QDateTime, double>> points{
        qMakePair(t0, 97000.0),
        qMakePair(t0.addSecs(120), 97100.5),
        qMakePair(t0.addSecs(240), 96900.25)};

    const QByteArray line = Protocol::encodeHistory(QStringLiteral("BTC"), points);

    RateMessage message;
    QVERIFY(Protocol::decodeMessage(line, message));
    QCOMPARE(message.type, QStringLiteral("history"));
    QCOMPARE(message.symbol, QStringLiteral("BTC"));
    QCOMPARE(int(message.points.size()), 3);
    for (int i = 0; i < 3; ++i) {
        QCOMPARE(message.points[i].first, points[i].first);
        QVERIFY(qAbs(message.points[i].second - points[i].second) < 1e-9);
    }
}

void TestAll::convertRoundTrip()
{
    const QByteArray line = Protocol::encodeConvert(17800000.0);
    RateMessage message;
    QVERIFY(Protocol::decodeMessage(line, message));
    QCOMPARE(message.type, QStringLiteral("convert"));
    QVERIFY(qAbs(message.result - 17800000.0) < 1e-6);
}

void TestAll::errorRoundTrip()
{
    const QByteArray line = Protocol::encodeError(QStringLiteral("unknown symbol"));
    RateMessage message;
    QVERIFY(Protocol::decodeMessage(line, message));
    QCOMPARE(message.type, QStringLiteral("error"));
    QCOMPARE(message.msg, QStringLiteral("unknown symbol"));
}

void TestAll::decodeMessageInvalid_data()
{
    QTest::addColumn<QByteArray>("line");

    QTest::newRow("not json") << QByteArray("not json");
    QTest::newRow("array") << QByteArray("[]");
    QTest::newRow("no type") << QByteArray(R"({"data":[]})");
    QTest::newRow("unknown type") << QByteArray(R"({"type":"pong"})");
    QTest::newRow("rates no data") << QByteArray(R"({"type":"rates"})");
    QTest::newRow("rates data object") << QByteArray(R"({"type":"rates","data":{}})");
    QTest::newRow("rates item number") << QByteArray(R"({"type":"rates","data":[1]})");
    QTest::newRow("rates item no ts") << QByteArray(R"({"type":"rates","data":[{"s":"BTC","usd":1,"rub":2}]})");
    QTest::newRow("rates bad ts") << QByteArray(R"({"type":"rates","data":[{"s":"BTC","usd":1,"rub":2,"ts":"oops"}]})");
    QTest::newRow("history no data") << QByteArray(R"({"type":"history","symbol":"BTC"})");
    QTest::newRow("history item no p") << QByteArray(R"({"type":"history","symbol":"BTC","data":[{"t":"2026-12-22T12:00:00Z"}]})");
    QTest::newRow("convert result string") << QByteArray(R"({"type":"convert","result":"5"})");
    QTest::newRow("error no msg") << QByteArray(R"({"type":"error"})");
}

void TestAll::decodeMessageInvalid()
{
    QFETCH(QByteArray, line);
    RateMessage message;
    QVERIFY(!Protocol::decodeMessage(line, message));
}

void TestAll::messagesAreSingleLine()
{
    Quote quote;
    quote.symbol = QStringLiteral("BTC");
    quote.usd = 1.0;
    quote.rub = 90.0;
    quote.ts = QDateTime::fromString(QStringLiteral("2026-12-22T12:00:00Z"), Qt::ISODate);

    const QByteArray first = Protocol::encodeRates(QVector<Quote>{quote});
    const QByteArray second = Protocol::encodeConvert(90.0);
    const QByteArray third = Protocol::encodeError(QStringLiteral("oops"));

    QCOMPARE(int(first.count('\n')), 1);
    QCOMPARE(int(second.count('\n')), 1);
    QCOMPARE(int(third.count('\n')), 1);

    QByteArray buffer = first + second + third;
    const QList<QByteArray> lines = Protocol::takeLines(buffer);
    QCOMPARE(int(lines.size()), 3);
    QVERIFY(buffer.isEmpty());

    RateMessage message;
    QVERIFY(Protocol::decodeMessage(lines[0], message));
    QCOMPARE(message.type, QStringLiteral("rates"));
    QVERIFY(Protocol::decodeMessage(lines[1], message));
    QCOMPARE(message.type, QStringLiteral("convert"));
    QVERIFY(Protocol::decodeMessage(lines[2], message));
    QCOMPARE(message.type, QStringLiteral("error"));
}

void TestAll::escapedNewlines()
{
    const QString text = QStringLiteral("line1\nline2\r\nline3");
    const QByteArray line = Protocol::encodeError(text);
    QCOMPARE(int(line.count('\n')), 1);

    RateMessage message;
    QVERIFY(Protocol::decodeMessage(line, message));
    QCOMPARE(message.msg, text);
}

void TestAll::parseCryptoValid()
{
    const QDateTime ts = QDateTime::fromString(QStringLiteral("2026-12-23T12:00:00Z"), Qt::ISODate);
    const QByteArray json = R"({
        "bitcoin": {"usd": 45365, "rub": 3742589},
        "ethereum": {"usd": 1474.79, "rub": 121670},
        "solana": {"usd": 57.46, "rub": 4740.42}
    })";

    const QVector<Quote> quotes = RateApi::parseCrypto(json, ts);
    QCOMPARE(int(quotes.size()), 3);
    QCOMPARE(quotes[0].symbol, QStringLiteral("BTC"));
    QCOMPARE(quotes[1].symbol, QStringLiteral("ETH"));
    QCOMPARE(quotes[2].symbol, QStringLiteral("SOL"));
    QVERIFY(qAbs(quotes[0].usd - 45365.0) < 1e-9);
    QVERIFY(qAbs(quotes[0].rub - 3742589.0) < 1e-6);
    QVERIFY(qAbs(quotes[1].usd - 1474.79) < 1e-9);
    QVERIFY(qAbs(quotes[2].rub - 4740.42) < 1e-9);
    QCOMPARE(quotes[0].ts, ts);
}

void TestAll::parseCryptoSkipsBadEntries()
{
    const QDateTime ts = QDateTime::fromString(QStringLiteral("2026-12-23T12:00:00Z"), Qt::ISODate);
    const QByteArray json = R"({
        "bitcoin": {"usd": 45365, "rub": 3742589},
        "dogecoin": {"usd": 0.1, "rub": 8},
        "ethereum": {"usd": 1474.79},
        "solana": "oops"
    })";

    const QVector<Quote> quotes = RateApi::parseCrypto(json, ts);
    QCOMPARE(int(quotes.size()), 1);
    QCOMPARE(quotes[0].symbol, QStringLiteral("BTC"));
}

void TestAll::parseCryptoInvalid_data()
{
    QTest::addColumn<QByteArray>("json");

    QTest::newRow("empty") << QByteArray("");
    QTest::newRow("not json") << QByteArray("not json");
    QTest::newRow("array") << QByteArray("[]");
    QTest::newRow("empty object") << QByteArray("{}");
    QTest::newRow("value not object") << QByteArray(R"({"bitcoin":"oops"})");
    QTest::newRow("no rub") << QByteArray(R"({"bitcoin":{"usd":1}})");
    QTest::newRow("usd string") << QByteArray(R"({"bitcoin":{"usd":"1","rub":2}})");
    QTest::newRow("zero prices") << QByteArray(R"({"bitcoin":{"usd":0,"rub":0}})");
    QTest::newRow("negative price") << QByteArray(R"({"bitcoin":{"usd":-5,"rub":400}})");
    QTest::newRow("unknown id") << QByteArray(R"({"dogecoin":{"usd":1,"rub":80}})");
}

void TestAll::parseCryptoInvalid()
{
    QFETCH(QByteArray, json);
    const QDateTime ts = QDateTime::fromString(QStringLiteral("2026-12-23T12:00:00Z"), Qt::ISODate);
    QCOMPARE(int(RateApi::parseCrypto(json, ts).size()), 0);
}

void TestAll::parseFiatNominal()
{
    const QDateTime ts = QDateTime::fromString(QStringLiteral("2026-12-23T12:00:00Z"), Qt::ISODate);
    const QByteArray json = R"({
        "Timestamp": "2026-12-22T17:00:00+03:00",
        "Valute": {
            "USD": {"CharCode": "USD", "Nominal": 1, "Value": 92.5},
            "EUR": {"CharCode": "EUR", "Nominal": 1, "Value": 100.0},
            "JPY": {"CharCode": "JPY", "Nominal": 100, "Value": 60.0}
        }
    })";

    const QVector<Quote> quotes = RateApi::parseFiat(json, ts);
    QCOMPARE(int(quotes.size()), 4);

    const Quote usd = findQuote(quotes, QStringLiteral("USD"));
    QCOMPARE(usd.symbol, QStringLiteral("USD"));
    QVERIFY(qAbs(usd.rub - 92.5) < 1e-9);
    QVERIFY(qAbs(usd.usd - 1.0) < 1e-12);

    const Quote eur = findQuote(quotes, QStringLiteral("EUR"));
    QVERIFY(qAbs(eur.rub - 100.0) < 1e-9);
    QVERIFY(qAbs(eur.usd - 100.0 / 92.5) < 1e-12);

    const Quote jpy = findQuote(quotes, QStringLiteral("JPY"));
    QVERIFY(qAbs(jpy.rub - 0.6) < 1e-12);
    QVERIFY(qAbs(jpy.usd - 0.6 / 92.5) < 1e-12);

    const Quote rub = findQuote(quotes, QStringLiteral("RUB"));
    QCOMPARE(rub.symbol, QStringLiteral("RUB"));
    QVERIFY(qAbs(rub.rub - 1.0) < 1e-12);
    QVERIFY(qAbs(rub.usd - 1.0 / 92.5) < 1e-12);
    QCOMPARE(jpy.ts, ts);
}

void TestAll::parseFiatSkipsBadEntries()
{
    const QDateTime ts = QDateTime::fromString(QStringLiteral("2026-12-23T12:00:00Z"), Qt::ISODate);
    const QByteArray json = R"({
        "Valute": {
            "USD": {"CharCode": "USD", "Nominal": 1, "Value": 92.5},
            "BAD1": {"CharCode": "BAD", "Nominal": 0, "Value": 10},
            "BAD2": {"Nominal": 1, "Value": 10},
            "BAD3": "oops"
        }
    })";

    const QVector<Quote> quotes = RateApi::parseFiat(json, ts);
    QCOMPARE(int(quotes.size()), 2);
    QCOMPARE(findQuote(quotes, QStringLiteral("USD")).symbol, QStringLiteral("USD"));
    QCOMPARE(findQuote(quotes, QStringLiteral("RUB")).symbol, QStringLiteral("RUB"));
}

void TestAll::parseFiatInvalid_data()
{
    QTest::addColumn<QByteArray>("json");

    QTest::newRow("empty") << QByteArray("");
    QTest::newRow("not json") << QByteArray("not json");
    QTest::newRow("array") << QByteArray("[]");
    QTest::newRow("no valute") << QByteArray(R"({"Timestamp":"2026-12-22T17:00:00+03:00"})");
    QTest::newRow("valute empty") << QByteArray(R"({"Valute":{}})");
    QTest::newRow("valute array") << QByteArray(R"({"Valute":[]})");
    QTest::newRow("no usd") << QByteArray(R"({"Valute":{"EUR":{"CharCode":"EUR","Nominal":1,"Value":100}}})");
    QTest::newRow("usd zero") << QByteArray(R"({"Valute":{"USD":{"CharCode":"USD","Nominal":1,"Value":0}}})");
    QTest::newRow("usd nominal zero") << QByteArray(R"({"Valute":{"USD":{"CharCode":"USD","Nominal":0,"Value":92.5}}})");
    QTest::newRow("usd value string") << QByteArray(R"({"Valute":{"USD":{"CharCode":"USD","Nominal":1,"Value":"92.5"}}})");
}

void TestAll::parseFiatInvalid()
{
    QFETCH(QByteArray, json);
    const QDateTime ts = QDateTime::fromString(QStringLiteral("2026-12-23T12:00:00Z"), Qt::ISODate);
    QCOMPARE(int(RateApi::parseFiat(json, ts).size()), 0);
}

void TestAll::nextBackoff_data()
{
    QTest::addColumn<int>("currentMs");
    QTest::addColumn<int>("retryAfterSeconds");
    QTest::addColumn<int>("expectedMs");

    QTest::newRow("first") << 120000 << 0 << 240000;
    QTest::newRow("second") << 240000 << 0 << 480000;
    QTest::newRow("cap") << 480000 << 0 << 900000;
    QTest::newRow("at cap") << 900000 << 0 << 900000;
    QTest::newRow("zero current") << 0 << 0 << 120000;
    QTest::newRow("below base") << 60000 << 0 << 120000;
    QTest::newRow("retry after smaller") << 120000 << 30 << 240000;
    QTest::newRow("retry after larger") << 120000 << 600 << 600000;
    QTest::newRow("retry after clamped") << 900000 << 7200 << 3600000;
}

void TestAll::nextBackoff()
{
    QFETCH(int, currentMs);
    QFETCH(int, retryAfterSeconds);
    QFETCH(int, expectedMs);

    QCOMPARE(RateApi::nextBackoff(currentMs, retryAfterSeconds), expectedMs);
}

QTEST_GUILESS_MAIN(TestAll)