#include "client/MainWindow.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPixmap>
#include <QPolygonF>
#include <QPushButton>
#include <QSpinBox>
#include <QStatusBar>
#include <QStringList>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Rate Tracker"));
    resize(900, 650);

    m_host = new QLineEdit(QStringLiteral("127.0.0.1"), this);
    m_host->setObjectName(QStringLiteral("host"));
    m_host->setMaximumWidth(140);

    m_port = new QSpinBox(this);
    m_port->setObjectName(QStringLiteral("port"));
    m_port->setRange(1, 65535);
    m_port->setValue(DefaultPort);

    m_connectButton = new QPushButton(QStringLiteral("Connect"), this);
    m_connectButton->setObjectName(QStringLiteral("connect"));
    m_disconnectButton = new QPushButton(QStringLiteral("Disconnect"), this);
    m_disconnectButton->setObjectName(QStringLiteral("disconnect"));

    QHBoxLayout *connectionRow = new QHBoxLayout;
    connectionRow->addWidget(new QLabel(QStringLiteral("Host:"), this));
    connectionRow->addWidget(m_host);
    connectionRow->addWidget(new QLabel(QStringLiteral("Port:"), this));
    connectionRow->addWidget(m_port);
    connectionRow->addWidget(m_connectButton);
    connectionRow->addWidget(m_disconnectButton);
    connectionRow->addStretch();

    m_table = new QTableWidget(0, 4, this);
    m_table->setObjectName(QStringLiteral("table"));
    m_table->setHorizontalHeaderLabels(QStringList{QStringLiteral("Symbol"),
                                                   QStringLiteral("USD"),
                                                   QStringLiteral("RUB"),
                                                   QStringLiteral("Updated")});
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->horizontalHeader()->setStretchLastSection(true);

    m_from = new QComboBox(this);
    m_from->setObjectName(QStringLiteral("from"));
    m_to = new QComboBox(this);
    m_to->setObjectName(QStringLiteral("to"));

    m_amount = new QDoubleSpinBox(this);
    m_amount->setObjectName(QStringLiteral("amount"));
    m_amount->setDecimals(6);
    m_amount->setRange(0.000001, 1000000000.0);
    m_amount->setValue(1.0);

    m_convertButton = new QPushButton(QStringLiteral("Convert"), this);
    m_convertButton->setObjectName(QStringLiteral("convert"));
    m_convertButton->setEnabled(false);

    m_result = new QLabel(QStringLiteral("-"), this);
    m_result->setObjectName(QStringLiteral("result"));

    QHBoxLayout *convertRow = new QHBoxLayout;
    convertRow->addWidget(new QLabel(QStringLiteral("Amount:"), this));
    convertRow->addWidget(m_amount);
    convertRow->addWidget(m_from);
    convertRow->addWidget(new QLabel(QStringLiteral("->"), this));
    convertRow->addWidget(m_to);
    convertRow->addWidget(m_convertButton);
    convertRow->addWidget(m_result);
    convertRow->addStretch();

    m_chart = new QLabel(this);
    m_chart->setObjectName(QStringLiteral("chart"));
    m_chart->setMinimumSize(200, 120);
    m_chart->setAlignment(Qt::AlignCenter);

    QVBoxLayout *layout = new QVBoxLayout;
    layout->addLayout(connectionRow);
    layout->addWidget(m_table, 3);
    layout->addLayout(convertRow);
    layout->addWidget(m_chart, 2);

    QWidget *central = new QWidget(this);
    central->setLayout(layout);
    setCentralWidget(central);

    connect(m_connectButton, &QPushButton::clicked, this, &MainWindow::onConnectClicked);
    connect(m_disconnectButton, &QPushButton::clicked, this, &MainWindow::onDisconnectClicked);
    connect(m_convertButton, &QPushButton::clicked, this, &MainWindow::onConvertClicked);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, &MainWindow::onSelectionChanged);
    connect(&m_client, &Client::connected, this, &MainWindow::onConnected);
    connect(&m_client, &Client::disconnected, this, &MainWindow::onDisconnected);
    connect(&m_client, &Client::messageReceived, this, &MainWindow::applyMessage);
    connect(&m_client, &Client::errorOccurred, this, &MainWindow::showError);

    statusBar()->showMessage(QStringLiteral("Not connected"));
    updateChart();
}

MainWindow::~MainWindow()
{
    m_table->disconnect(this);
    m_connectButton->disconnect(this);
    m_disconnectButton->disconnect(this);
    m_convertButton->disconnect(this);
}

void MainWindow::connectToServer(const QString &host, quint16 port)
{
    m_host->setText(host);
    m_port->setValue(port);
    m_client.connectToServer(host, port);
}

void MainWindow::onConnectClicked()
{
    m_client.connectToServer(m_host->text().trimmed(), quint16(m_port->value()));
}

void MainWindow::onDisconnectClicked()
{
    m_client.disconnectFromServer();
}

void MainWindow::onConvertClicked()
{
    if (!m_client.isConnected()) {
        showError(QStringLiteral("Not connected to server"));
        return;
    }
    m_result->setText(QStringLiteral("..."));
    m_client.requestConvert(m_from->currentText(), m_to->currentText(), m_amount->value());
}

void MainWindow::onSelectionChanged()
{
    const QString symbol = selectedSymbol();
    if (symbol == m_chartSymbol)
        return;

    m_chartSymbol = symbol;
    m_points.clear();
    updateChart();

    if (!symbol.isEmpty() && m_client.isConnected())
        m_client.requestHistory(symbol);
}

void MainWindow::onConnected()
{
    m_convertButton->setEnabled(true);
    statusBar()->showMessage(QStringLiteral("Connected to server"));
}

void MainWindow::onDisconnected()
{
    m_convertButton->setEnabled(false);
    statusBar()->showMessage(QStringLiteral("Disconnected"));
}

void MainWindow::applyMessage(const RateMessage &message)
{
    if (message.type == QStringLiteral("rates")) {
        updateRates(message.quotes);
        if (m_chartSymbol.isEmpty() && m_table->rowCount() > 0)
            m_table->selectRow(0);
        else if (!m_chartSymbol.isEmpty() && m_client.isConnected())
            m_client.requestHistory(m_chartSymbol);
        statusBar()->showMessage(QStringLiteral("Rates updated: %1 symbols")
                                     .arg(message.quotes.size()), 5000);
        return;
    }

    if (message.type == QStringLiteral("history")) {
        if (message.symbol != m_chartSymbol)
            return;
        m_points = message.points;
        updateChart();
        return;
    }

    if (message.type == QStringLiteral("convert")) {
        m_result->setText(QString::number(message.result, 'f', 6));
        return;
    }

    showError(message.msg);
}

void MainWindow::showError(const QString &text)
{
    statusBar()->showMessage(text);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    QTimer::singleShot(0, this, &MainWindow::updateChart);
}

QString MainWindow::selectedSymbol() const
{
    const int row = m_table->currentRow();
    if (row < 0)
        return QString();
    const QTableWidgetItem *item = m_table->item(row, 0);
    return item ? item->text() : QString();
}

void MainWindow::updateRates(const QVector<Quote> &quotes)
{
    const QString fromText = m_from->currentText();
    const QString toText = m_to->currentText();

    m_table->blockSignals(true);
    m_table->setRowCount(int(quotes.size()));
    for (int row = 0; row < int(quotes.size()); ++row) {
        const Quote &quote = quotes.at(row);
        m_table->setItem(row, 0, new QTableWidgetItem(quote.symbol));
        m_table->setItem(row, 1, new QTableWidgetItem(QString::number(quote.usd, 'f', 6)));
        m_table->setItem(row, 2, new QTableWidgetItem(QString::number(quote.rub, 'f', 4)));
        m_table->setItem(row, 3, new QTableWidgetItem(
                                     quote.ts.toLocalTime().toString(QStringLiteral("HH:mm:ss"))));
    }
    m_table->blockSignals(false);

    QStringList symbols;
    for (const Quote &quote : quotes)
        symbols.append(quote.symbol);

    m_from->blockSignals(true);
    m_to->blockSignals(true);
    m_from->clear();
    m_to->clear();
    m_from->addItems(symbols);
    m_to->addItems(symbols);
    const int fromIndex = m_from->findText(fromText);
    if (fromIndex >= 0)
        m_from->setCurrentIndex(fromIndex);
    const int toIndex = m_to->findText(toText);
    if (toIndex >= 0)
        m_to->setCurrentIndex(toIndex);
    m_from->blockSignals(false);
    m_to->blockSignals(false);

    if (!m_chartSymbol.isEmpty()) {
        const QList<QTableWidgetItem *> found = m_table->findItems(m_chartSymbol, Qt::MatchExactly);
        if (!found.isEmpty())
            m_table->setCurrentCell(found.first()->row(), 0);
    }
}

void MainWindow::updateChart()
{
    const QSize size = m_chart->size();
    if (size.width() < 120 || size.height() < 60)
        return;

    QPixmap pixmap(size);
    pixmap.fill(Qt::white);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(Qt::gray, 1));
    painter.drawRect(0, 0, size.width() - 1, size.height() - 1);

    if (m_points.size() < 2) {
        painter.setPen(Qt::darkGray);
        painter.drawText(pixmap.rect(), Qt::AlignCenter,
                         m_chartSymbol.isEmpty() ? QStringLiteral("Select a symbol")
                                                 : QStringLiteral("Not enough history yet"));
        m_chart->setPixmap(pixmap);
        return;
    }

    double minValue = m_points.first().second;
    double maxValue = minValue;
    const auto &points = m_points;
    for (const auto &point : points) {
        minValue = qMin(minValue, point.second);
        maxValue = qMax(maxValue, point.second);
    }
    const double span = (maxValue > minValue) ? (maxValue - minValue) : 1.0;

    const int left = 70;
    const int right = size.width() - 10;
    const int top = 10;
    const int bottom = size.height() - 25;

    QPolygonF polyline;
    for (int i = 0; i < int(m_points.size()); ++i) {
        const double x = left + double(right - left) * i / (m_points.size() - 1);
        const double y = bottom - (m_points.at(i).second - minValue) / span * (bottom - top);
        polyline << QPointF(x, y);
    }

    painter.setPen(QPen(Qt::darkBlue, 2));
    painter.drawPolyline(polyline);

    painter.setPen(Qt::black);
    painter.drawText(QRect(0, top, left - 5, 20), Qt::AlignRight | Qt::AlignVCenter,
                     QString::number(maxValue, 'f', 2));
    painter.drawText(QRect(0, bottom - 20, left - 5, 20), Qt::AlignRight | Qt::AlignVCenter,
                     QString::number(minValue, 'f', 2));
    painter.drawText(QRect(left, bottom, right - left, 25), Qt::AlignLeft | Qt::AlignVCenter,
                     m_chartSymbol + QStringLiteral(" / USD"));

    m_chart->setPixmap(pixmap);
}