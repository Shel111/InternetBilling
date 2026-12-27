#include "mainwindow.h"
#include "sqlite_storage.h"
#include <QApplication>
#include <QFile>
#include <QMessageBox>
#include <QStandardPaths>
#include <QDir>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    app.setApplicationName("InternetBilling");
    app.setApplicationVersion("2.0.0");
    app.setStyle("Fusion");
    QFile theme(":/styles/app.qss");
    if (theme.open(QIODevice::ReadOnly))
        app.setStyleSheet(QString::fromUtf8(theme.readAll()));
    try
    {
        const auto root = qEnvironmentVariable(
            "INTERNETBILLING_DATA", QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
        QDir dir(root);
        if (!dir.mkpath("."))
            throw std::runtime_error("Не удалось создать каталог данных.");
        SQLiteStorage storage(dir.filePath("billing.sqlite").toStdString());
        app.setProperty("databasePath", dir.filePath("billing.sqlite"));
        MainWindow window(storage);
        window.show();
        return app.exec();
    }
    catch (const std::exception& e)
    {
        QMessageBox::critical(nullptr, "Ошибка запуска", QString::fromUtf8(e.what()));
        return 1;
    }
}
