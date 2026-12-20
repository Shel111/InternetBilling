#include "mainwindow.h"
#include <QApplication>
#include <QDir>
#include <QMessageBox>
#include <QSqlError>
#include <QStandardPaths>
#include <stdexcept>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("InternetBilling");
    try {
        const QDir dir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
        if (!dir.mkpath("."))
            throw std::runtime_error("Не удалось создать каталог данных.");
        auto db = QSqlDatabase::addDatabase("QSQLITE");
        db.setDatabaseName(dir.filePath("billing.sqlite"));
        if (!db.open())
            throw std::runtime_error(db.lastError().text().toStdString());
        Storage storage(db);
        storage.initialize();
        MainWindow window(storage);
        window.show();
        return app.exec();
    } catch (const std::exception &e) {
        QMessageBox::critical(nullptr, "Ошибка запуска", QString::fromUtf8(e.what()));
        return 1;
    }
}
