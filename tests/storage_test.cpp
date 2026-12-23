#include "demo.h"
#include "state.h"
#include "facade.h"
#include "pricing.h"
#include "report.h"
#include <QtTest>
#include <QSqlQuery>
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
        QCOMPARE(store.tariffs().at(0).rateKopecks, 39999LL);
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
    void migration()
    {
        auto old = QSqlDatabase::addDatabase("QSQLITE", "legacy");
        old.setDatabaseName(":memory:");
        QVERIFY(old.open());
        QSqlQuery q(old);
        QVERIFY(q.exec("CREATE TABLE tariffs(id INTEGER PRIMARY KEY,name TEXT UNIQUE,speed INTEGER,fee INTEGER)"));
        QVERIFY(q.exec("CREATE TABLE subscribers(account TEXT PRIMARY KEY,full_name TEXT,tariff_id INTEGER,balance INTEGER)"));
        QVERIFY(q.exec("INSERT INTO tariffs VALUES(1,'Дом',100,55555)"));
        QVERIFY(q.exec("INSERT INTO subscribers VALUES('001','Анна',1,2300)"));
        Storage store(old);
        store.initialize();
        store.initialize();
        QCOMPARE(store.tariffs().first().kind, Kind::Monthly);
        QCOMPARE(store.subscribers().first().balanceKopecks, 2300LL);
        QVERIFY(!store.subscribers().first().registered.isValid());
    }

    void rates()
    {
        QCOMPARE(BillingService::calculate({1,"A",1,50000}, 0), 50000LL);
        QCOMPARE(BillingService::calculate({1,"B",1,500,Kind::Hour}, 150), 750LL);
        QCOMPARE(BillingService::calculate({1,"C",1,1000,Kind::Traffic}, 3500), 35000LL);
        QCOMPARE(BillingService::calculate({1,"D",1,1,Kind::Hour}, 50), 1LL);
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument,
            BillingService::calculate({1,"D",1,1,Kind::Hour}, -1));
    }

    void ledger()
    {
        Storage store(db);
        store.addTariff({0,"A",10,50000});
        store.addTariff({0,"B",20,1000,Kind::Traffic});
        auto plans = store.tariffs();
        store.addSubscriber({"01","Анна",plans[0].id});
        PaymentService pay(store);
        BillingService bill(store);
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, pay.pay("01",-100,"Карта"));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, pay.pay("01",0,"Карта"));
        pay.pay("01",20000,"Карта");
        pay.pay("01",10000,"Карта");
        bill.charge({"01",{2026,1,1},100}, plans[0]);
        auto s = store.subscribers().first();
        QCOMPARE(s.balanceKopecks, -20000LL);
        s.tariffId = plans[1].id;
        s.address = "Дом 1";
        store.updateSubscriber(s);
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, bill.charge({"01",{2026,1,31},200}, plans[1]));
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, bill.charge({"01",{2026,2,1},250}, plans[1]));
        pay.pay("01",20000,"Карта");
        bill.charge({"01",{2026,2,1},250}, plans[1]);
        QCOMPARE(store.history().size(), 5);
        QCOMPARE(store.history().first().balanceAfter, -2500LL);
        QCOMPARE(store.subscribers().first().address, "Дом 1");
        plans[1].archived = true;
        store.updateTariff(plans[1]);
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, store.addSubscriber({"02","Пётр",plans[1].id}));
        store.updateSubscriber(s);
        QCOMPARE(store.subscribers().first().balanceKopecks, -2500LL);
    }

    void batch()
    {
        Storage store(db);
        store.addTariff({0,"A",10,125});
        store.addTariff({0,"B",10,500,Kind::Hour});
        auto plans = store.tariffs();
        store.addSubscriber({"1","А",plans[0].id});
        store.addSubscriber({"2","Б",plans[0].id});
        store.addSubscriber({"3","В",plans[1].id});
        BillingService bill(store);
        QCOMPARE(bill.chargeMonthly({2026,1,1}), 2);
        QCOMPARE(bill.chargeMonthly({2026,1,10}), 0);
        QCOMPARE(store.subscribers().last().balanceKopecks, 0LL);
        bill.charge({"3",{2026,1,1},125}, plans[1]);
        QCOMPARE(store.subscribers().last().balanceKopecks, -625LL);
    }

    void suspensionAndSignals()
    {
        Storage store(db);
        BillingFacade app(store);
        QSignalSpy changes(&app, &BillingFacade::dataChanged);
        app.saveTariff({0, "Дом", 10, 500});
        const auto plan = app.tariffs().first();
        app.saveSubscriber({"001", "Анна", plan.id}, false);
        app.charge({"001", {2026,1,1}, 100}, plan);
        QCOMPARE(changes.size(), 3);
        QVERIFY(!ServiceState::forBalance(app.subscribers().first().balanceKopecks).allowsCharge());
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, app.charge({"001",{2026,2,1},100}, plan));
        QCOMPARE(app.chargeMonthly({2026,2,1}), 0);
        QCOMPARE(changes.size(), 3);
        app.pay("001", 499, "Карта");
        QCOMPARE(app.chargeMonthly({2026,2,1}), 0);
        app.pay("001", 1, "Карта");
        QVERIFY(ServiceState::forBalance(app.subscribers().first().balanceKopecks).allowsCharge());
        QCOMPARE(app.chargeMonthly({2026,2,1}), 1);
        QCOMPARE(changes.size(), 6);
        QCOMPARE(app.history().size(), 4);
    }

    void dateRangeAndCsv()
    {
        const QList<Subscriber> people{{"001","Анна; \"А\"",1,-50}, {"002","=1+1",1,100}};
        const QList<Operation> ops{
            {"001","2026-03-01T10:00:00","","Карта",200,200},
            {"001","2026-03-31T23:59:59","2026-02","Тариф",-250,-50},
            {"002","2026-04-01T00:00:00","","Карта",100,100}};
        const QDate from(2026,3,1), to(2026,3,31);
        auto report = Report::build(people, ops, from, to);
        QCOMPARE(report.paid, 200LL);
        QVERIFY(report.buckets.size() <= 14);
        QCOMPARE(report.buckets.first().paid, 200LL);
        QCOMPARE(report.buckets.last().charged, 250LL);
        QCOMPARE(report.buckets.last().last, to);
        QCOMPARE(Report::build(people, ops, to, to).buckets.size(), 1);
        QCOMPARE(report.charged, 250LL);
        QCOMPARE(report.debt, 50LL);
        QCOMPARE(report.blocked, 1);
        QCOMPARE(report.rows.last().paid, 0LL);
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, Report::build(people, ops, to, from));
        QFile csv(directory.filePath("report.csv"));
        report.saveCsv(csv.fileName());
        QVERIFY(csv.open(QIODevice::ReadOnly));
        const auto text = QString::fromUtf8(csv.readAll());
        QVERIFY(text.contains("\"Анна; \"\"А\"\"\";2,00;2,50;-0,50;Заблокирован"));
        QVERIFY(text.contains("\"'=1+1\""));
    }

    void isolatedDemo()
    {
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, loadDemo(db));
        QVERIFY(Storage(db).tariffs().isEmpty());
        auto sample = QSqlDatabase::addDatabase("QSQLITE", "demo");
        sample.setDatabaseName(":memory:");
        QVERIFY(sample.open());
        Storage s(sample);
        s.initialize();
        loadDemo(sample);
        QCOMPARE(s.subscribers().size(), 24);
        QCOMPARE(s.tariffs().size(), 4);
        QCOMPARE(s.history().size(), 48);
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, loadDemo(sample));
        QVERIFY(Storage(db).subscribers().isEmpty());
    }

    void rollback()
    {
        Storage store(db);
        store.addTariff({0,"A",10,100});
        const auto plan = store.tariffs().first();
        store.addSubscriber({"01","Анна",plan.id});
        QSqlQuery q(db);
        QVERIFY(q.exec("CREATE TRIGGER fail BEFORE INSERT ON usage_records "
                       "BEGIN SELECT RAISE(ABORT,'test'); END"));
        BillingService bill(store);
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, bill.charge({"01",{2026,1,1},100}, plan));
        QVERIFY(store.history().isEmpty());
        QCOMPARE(store.subscribers().first().balanceKopecks, 0LL);
    }
};
QTEST_GUILESS_MAIN(StorageTest)
#include "storage_test.moc"
