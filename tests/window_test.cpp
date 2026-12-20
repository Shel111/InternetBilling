#include <QtWidgets>
#include "mainwindow.h"
#include <QtTest>

class WindowTest : public QObject
{
    Q_OBJECT
private slots:
    void registration()
    {
        auto db = QSqlDatabase::addDatabase("QSQLITE");
        db.setDatabaseName(":memory:");
        QVERIFY(db.open());
        Storage storage(db);
        storage.initialize();
        MainWindow w(storage);
        auto *add = w.findChild<QPushButton *>("subscriberAdd");
        QVERIFY(add && !add->isEnabled());
        w.findChild<QLineEdit *>("tariffName")->setText("Дом");
        w.findChild<QDoubleSpinBox *>("price")->setValue(550.25);
        w.findChild<QPushButton *>("tariffAdd")->click();
        QVERIFY(add->isEnabled());
        QCOMPARE(storage.tariffs().first().monthlyKopecks, 55025LL);
        w.findChild<QTabWidget *>("tabs")->setCurrentIndex(1);
        w.findChild<QLineEdit *>("account")->setText("001");
        w.findChild<QLineEdit *>("fullName")->setText("Тестовый абонент");
        add->click();
        auto *table = w.findChild<QTableWidget *>("subscriberTable");
        QCOMPARE(table->rowCount(), 1);
        QCOMPARE(table->item(0, 2)->text(), "Дом");
        QCOMPARE(storage.subscribers().first().account, "001");
    }
};
QTEST_MAIN(WindowTest)
#include "window_test.moc"
