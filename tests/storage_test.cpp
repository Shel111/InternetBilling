#include "storage.h"
#include <QtTest>
#include <stdexcept>

class StorageTest : public QObject
{
    Q_OBJECT
    QTemporaryDir directory;
    QSqlDatabase db;
private slots:
    void init()
    {
        db = QSqlDatabase::addDatabase("QSQLITE");
        db.setDatabaseName(directory.filePath(QString(QTest::currentTestFunction()) + ".sqlite"));
        QVERIFY(db.open());
        Storage(db).initialize();
    }
    void cleanup()
    {
        const auto name = db.connectionName();
        db.close();
        db = {};
        QSqlDatabase::removeDatabase(name);
    }
    void persistence()
    {
        Storage store(db);
        store.addTariff({0, " Дом ", 100, 39999});
        const auto id = store.tariffs().at(0).id;
        store.addSubscriber({"001", "О'Нил Анна", id});
        db.close();
        QVERIFY(db.open());
        store.initialize();
        QCOMPARE(store.tariffs().at(0).monthlyKopecks, 39999LL);
        const auto people = store.subscribers();
        QCOMPARE(people.size(), 1);
        QCOMPARE(people.first().account, "001");
        QCOMPARE(people.first().fullName, "О'Нил Анна");
        QCOMPARE(people.first().tariffId, id);
        QCOMPARE(people.first().balanceKopecks, 0LL);
    }
    void invalidData()
    {
        Storage store(db);
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, store.addTariff({0," ",1,0}));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, store.addTariff({0,"A",0,0}));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, store.addTariff({0,"A",1,-1}));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, store.addSubscriber({"1"," ",1}));
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, store.addSubscriber({"1","Иван",999}));
        QVERIFY(store.subscribers().isEmpty());
    }
    void duplicates()
    {
        Storage store(db);
        store.addTariff({0,"A",10,0});
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, store.addTariff({0," A ",20,0}));
        const auto id = store.tariffs().first().id;
        store.addSubscriber({"01","Иван",id});
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, store.addSubscriber({"01","Пётр",id}));
        QCOMPARE(store.subscribers().size(), 1);
    }
};
QTEST_GUILESS_MAIN(StorageTest)
#include "storage_test.moc"
