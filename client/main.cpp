#include <QApplication>

#include "client/MainWindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("rate-tracker-client"));

    MainWindow window;
    window.show();

    return app.exec();
}