#include "mainwindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    // Impostiamo le metainformazioni per l'applicazione
    // Verranno usate automaticamente da QSettings per salvare le preferenze in ~/.config/andreag/QLocate.conf
    QCoreApplication::setOrganizationName("andreag");
    QCoreApplication::setApplicationName("QLocate");
    QGuiApplication::setDesktopFileName("QLocate");
    a.setWindowIcon(QIcon::fromTheme("QLocate"));
    MainWindow w;
    w.show();
    return a.exec();
}