#pragma once

#include <QObject>

class TestProtocol : public QObject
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
};