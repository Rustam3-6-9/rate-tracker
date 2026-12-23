#pragma once

#include <QDateTime>
#include <QMainWindow>
#include <QPair>
#include <QVector>

#include "client/Client.h"

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    ~MainWindow() override;

    static constexpr quint16 DefaultPort = 9000;

    void connectToServer(const QString &host, quint16 port);

public slots:
    void applyMessage(const RateMessage &message);
    void showError(const QString &text);

protected:
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void onConnectClicked();
    void onDisconnectClicked();
    void onConvertClicked();
    void onSelectionChanged();
    void onConnected();
    void onDisconnected();

private:
    void updateRates(const QVector<Quote> &quotes);
    void updateChart();
    QString selectedSymbol() const;

    Client m_client;
    QLineEdit *m_host = nullptr;
    QSpinBox *m_port = nullptr;
    QPushButton *m_connectButton = nullptr;
    QPushButton *m_disconnectButton = nullptr;
    QTableWidget *m_table = nullptr;
    QComboBox *m_from = nullptr;
    QComboBox *m_to = nullptr;
    QDoubleSpinBox *m_amount = nullptr;
    QPushButton *m_convertButton = nullptr;
    QLabel *m_result = nullptr;
    QLabel *m_chart = nullptr;
    QString m_chartSymbol;
    QVector<QPair<QDateTime, double>> m_points;
};

