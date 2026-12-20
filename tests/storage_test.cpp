#include <QtTest>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

class StorageTest : public QObject
{
    Q_OBJECT
private slots:
    void sqliteAvailable()
    {
        auto db = QSqlDatabase::addDatabase("QSQLITE");
        db.setDatabaseName(":memory:");
        QVERIFY2(db.open(), qPrintable(db.lastError().text()));
        QSqlQuery query(db);
        QVERIFY(query.exec("SELECT 1"));
        QVERIFY(query.next());
        QCOMPARE(query.value(0).toInt(), 1);
    }
};
QTEST_GUILESS_MAIN(StorageTest)
#include "storage_test.moc"
