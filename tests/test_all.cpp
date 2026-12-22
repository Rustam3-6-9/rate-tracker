#include "test_all.h"

#include <QtTest>
#include <QStringList>
#include "common/Protocol.h"

void TestProtocol::initTestCase() {}
void TestProtocol::cleanupTestCase() {}
void TestProtocol::init() {}
void TestProtocol::cleanup() {}

void TestProtocol::takeLines_data()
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

void TestProtocol::takeLines()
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

void TestProtocol::requestRoundTrip_data()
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

void TestProtocol::requestRoundTrip()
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

void TestProtocol::decodeRequestInvalid_data()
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

void TestProtocol::decodeRequestInvalid()
{
    QFETCH(QByteArray, line);
    RateRequest request;
    QVERIFY(!Protocol::decodeRequest(line, request));
}

void TestProtocol::ratesRoundTrip()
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

void TestProtocol::emptyRates()
{
    const QByteArray line = Protocol::encodeRates(QVector<Quote>{});
    RateMessage message;
    QVERIFY(Protocol::decodeMessage(line, message));
    QCOMPARE(message.type, QStringLiteral("rates"));
    QCOMPARE(int(message.quotes.size()), 0);
}

void TestProtocol::historyRoundTrip()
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

void TestProtocol::convertRoundTrip()
{
    const QByteArray line = Protocol::encodeConvert(17800000.0);
    RateMessage message;
    QVERIFY(Protocol::decodeMessage(line, message));
    QCOMPARE(message.type, QStringLiteral("convert"));
    QVERIFY(qAbs(message.result - 17800000.0) < 1e-6);
}

void TestProtocol::errorRoundTrip()
{
    const QByteArray line = Protocol::encodeError(QStringLiteral("unknown symbol"));
    RateMessage message;
    QVERIFY(Protocol::decodeMessage(line, message));
    QCOMPARE(message.type, QStringLiteral("error"));
    QCOMPARE(message.msg, QStringLiteral("unknown symbol"));
}

void TestProtocol::decodeMessageInvalid_data()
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

void TestProtocol::decodeMessageInvalid()
{
    QFETCH(QByteArray, line);
    RateMessage message;
    QVERIFY(!Protocol::decodeMessage(line, message));
}

void TestProtocol::messagesAreSingleLine()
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

void TestProtocol::escapedNewlines()
{
    const QString text = QStringLiteral("line1\nline2\r\nline3");
    const QByteArray line = Protocol::encodeError(text);
    QCOMPARE(int(line.count('\n')), 1);

    RateMessage message;
    QVERIFY(Protocol::decodeMessage(line, message));
    QCOMPARE(message.msg, text);
}

QTEST_GUILESS_MAIN(TestProtocol)