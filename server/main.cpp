#include <QCommandLineParser>
#include <QCoreApplication>
#include <QSslSocket>
#include <QtGlobal>

#include "server/Server.h"

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("rate-tracker-server"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Rate tracker TCP server"));
    parser.addHelpOption();

    const QCommandLineOption portOption(
        QStringList{QStringLiteral("p"), QStringLiteral("port")},
        QStringLiteral("TCP port to listen on"),
        QStringLiteral("port"),
        QString::number(Server::DefaultPort));
    parser.addOption(portOption);
    parser.process(app);

    bool ok = false;
    const uint parsed = parser.value(portOption).toUInt(&ok);
    quint16 port = Server::DefaultPort;
    if (ok && parsed > 0 && parsed <= 65535) {
        port = static_cast<quint16>(parsed);
    }

    qInfo() << "TLS available:" << QSslSocket::supportsSsl();

    Server server;
    if (!server.listen(port)) {
        qCritical() << "cannot listen on port" << port;
        return 1;
    }

    qInfo() << "listening on 127.0.0.1:" << server.port();
    server.startPolling();

    return app.exec();
}