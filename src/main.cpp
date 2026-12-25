#include <QApplication>

#include "filesystem/file_system.h"
#include "ui/main_window.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    FileSystem fileSystem(32);
    fileSystem.createDirectory("/Root", "Documents");
    fileSystem.createFile(
        "/Root/Documents",
        "notes",
        ".txt",
        "Hello from IntelliFS.");

    MainWindow window(fileSystem);
    window.setWindowTitle("IntelliFS");
    window.resize(1000, 650);
    window.show();

    return app.exec();
}
