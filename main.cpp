#include <QApplication>
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("TFTP 客户端");
    app.setApplicationVersion("1.0");

    MainWindow w;
    w.show();

    return app.exec();
}
