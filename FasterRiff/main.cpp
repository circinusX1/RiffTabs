#include "MainWindow.h"
#include <QApplication>
#include <QIcon>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setOrganizationName("ghitara.com");
    app.setApplicationName("RiffTrain");
    app.setWindowIcon(QIcon(":/icons/app_icon.svg"));

    MainWindow window;
    window.show();
    return app.exec();
}
