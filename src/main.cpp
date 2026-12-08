#include <QApplication>
#include <QWidget>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QWidget window;
    window.setWindowTitle("IntelliFS");
    window.resize(1000, 650);
    window.show();

    return app.exec();
}
