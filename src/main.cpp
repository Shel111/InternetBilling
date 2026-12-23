#include "mainwindow.h"
#include "demo.h"
#include <QFile>
#include <QTimer>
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
    app.setApplicationVersion("1.0.0");
    app.setStyle("Fusion");
    QFile theme(":/styles/app.qss");
    if (theme.open(QIODevice::ReadOnly))
        app.setStyleSheet(QString::fromUtf8(theme.readAll()));
    const bool demo = app.arguments().contains("--demo");
    try {
        const QDir dir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
        if (!demo && !dir.mkpath("."))
            throw std::runtime_error("Не удалось создать каталог данных.");
        auto db = QSqlDatabase::addDatabase("QSQLITE");
        db.setDatabaseName(demo ? QString(":memory:") : dir.filePath("billing.sqlite"));
        if (!db.open())
            throw std::runtime_error(db.lastError().text().toStdString());
        Storage storage(db);
        storage.initialize();
        if (demo)
            loadDemo(db);
        MainWindow window(storage);
        window.show();
        if (demo && app.arguments().contains("--smoke-test")) {
            QTimer::singleShot(100, &app, [&] {
                const bool ready = window.isVisible() && storage.subscribers().size() == 24
                    && storage.history().size() == 48 && theme.isOpen();
                app.exit(ready ? 0 : 2);
            });
        }
        return app.exec();
    } catch (const std::exception &e) {
        if (app.arguments().contains("--smoke-test"))
            return 3;
        QMessageBox::critical(nullptr, "Ошибка запуска", QString::fromUtf8(e.what()));
        return 1;
    }
}
