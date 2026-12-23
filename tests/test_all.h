#pragma once

#include <QObject>

class TestAll : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();
    void cleanup();

    void takeLines_data();
    void takeLines();
    void requestRoundTrip_data();
    void requestRoundTrip();
    void decodeRequestInvalid_data();
    void decodeRequestInvalid();
    void ratesRoundTrip();
    void emptyRates();
    void historyRoundTrip();
    void convertRoundTrip();
    void errorRoundTrip();
    void decodeMessageInvalid_data();
    void decodeMessageInvalid();
    void messagesAreSingleLine();
    void escapedNewlines();
    void parseCryptoValid();
    void parseCryptoSkipsBadEntries();
    void parseCryptoInvalid_data();
    void parseCryptoInvalid();
    void parseFiatNominal();
    void parseFiatSkipsBadEntries();
    void parseFiatInvalid_data();
    void parseFiatInvalid();
    void nextBackoff_data();
    void nextBackoff();
    void convertValid_data();
    void convertValid();
    void convertInvalid_data();
    void convertInvalid();
    void applyQuotesHistory();
    void historyTrimmed();
    void dispatchEmptyRates();
    void dispatchSortedQuotes();
    void dispatchConvert();
    void dispatchErrors_data();
    void dispatchErrors();
    void tcpRoundTrip();
    void tcpBroadcast();
    void clientRoundTrip();
    void clientBroadcast();
    void clientNotConnected();
    void clientReconnect();
    void windowShowsRates();
    void windowConvertEndToEnd();
    void windowChart();
    void windowError();
    void windowConnectButtons();
    void clientSignalsSpy();
};