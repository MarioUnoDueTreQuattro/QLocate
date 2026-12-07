#include "mainwindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QIcon>

int main(int argc, char *argv[])
{
    qunsetenv("LD_LIBRARY_PATH");
    qunsetenv("QT_PLUGIN_PATH");
    qunsetenv("QT_QPA_PLATFORM_PLUGIN_PATH");
    QApplication a(argc, argv);
    QCoreApplication::setOrganizationName("andreag");
    QCoreApplication::setApplicationName("QLocate");
    QGuiApplication::setDesktopFileName("QLocate");
    a.setWindowIcon(QIcon::fromTheme("QLocate"));
    MainWindow w;
    w.show();
    return a.exec();
}