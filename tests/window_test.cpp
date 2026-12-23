#include <QtWidgets>
#include "demo.h"
#include "mainwindow.h"
#include <QtTest>

class WindowTest : public QObject
{
    Q_OBJECT
    void open(MainWindow &w, const char *name, std::function<void(QDialog *)> fill)
    {
        auto *button = w.findChild<QPushButton *>(name);
        QVERIFY(button && button->isEnabled());
        bool accepted = false;
        QTimer::singleShot(0, &w, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(d);
            fill(d);
            if (QString(name) == "pay" || QString(name) == "charge")
                QTimer::singleShot(0, d, [] {
                    auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                    QVERIFY(box);
                    box->button(QMessageBox::Yes)->click();
                });
            d->findChild<QPushButton *>("save")->click();
            accepted = d->result() == QDialog::Accepted;
            if (!accepted)
                d->reject();
        });
        button->click();
        QVERIFY(accepted);
    }

private slots:
    void sortedAccountsAndDemo()
    {
        auto db = QSqlDatabase::addDatabase("QSQLITE", "demo-ui");
        db.setDatabaseName(":memory:");
        QVERIFY(db.open());
        Storage storage(db);
        storage.initialize();
        loadDemo(db);
        if (qEnvironmentVariableIsSet("BILLING_SCREEN_DIR")) {
            QFile theme(":/styles/app.qss");
            QVERIFY(theme.open(QIODevice::ReadOnly));
            qApp->setStyle("Fusion");
            qApp->setStyleSheet(QString::fromUtf8(theme.readAll()));
        }
        MainWindow w(storage);
        w.resize(1120, 675);
        w.show();
        auto *table = w.findChild<QTableWidget *>("subscriberTable");
        QCOMPARE(table->rowCount(), 24);
        table->sortItems(0, Qt::DescendingOrder);
        QCOMPARE(table->item(0,0)->text(), "10024");
        table->selectRow(0);
        open(w, "subscriberEdit", [](QDialog *d) {
            QCOMPARE(d->findChild<QLineEdit *>("account")->text(), "10024");
            d->findChild<QLineEdit *>("phone")->setText("321");
        });
        QCOMPARE(storage.subscribers().last().phone, "321");
        QVERIFY(storage.subscribers().first().phone.isEmpty());
        auto *search = w.findChild<QLineEdit *>("search");
        search->setText("10024");
        QVERIFY(!table->isRowHidden(0));
        QVERIFY(table->isRowHidden(1));
        search->clear();
        table->selectRow(0);
        auto *tabs = w.findChild<QTabWidget *>("tabs");
        tabs->setCurrentIndex(2);
        const auto before = storage.subscribers().last().balanceKopecks;
        open(w, "pay", [](QDialog *d) {
            QCOMPARE(d->findChild<QComboBox *>("person")->currentData().toString(), "10024");
            d->findChild<QDoubleSpinBox *>("amount")->setValue(5);
        });
        QCOMPARE(storage.subscribers().last().balanceKopecks, before+500);
        tabs->setCurrentIndex(5);
        auto *dist = w.findChild<QTableWidget *>("distribution");
        QCOMPARE(dist->rowCount(), 4);
        int total = 0;
        for (int i=0; i<dist->rowCount(); ++i)
            total += dist->item(i,1)->text().toInt();
        QCOMPARE(total,24);
        QVERIFY(!w.grab().isNull());
        if (qEnvironmentVariableIsSet("BILLING_SCREEN_DIR")) {
            for (int i=0; i<tabs->count(); ++i) {
                tabs->setCurrentIndex(i);
                QApplication::processEvents();
                const auto dir = QDir(qEnvironmentVariable("BILLING_SCREEN_DIR"));
                QVERIFY(w.grab().save(dir.filePath(QString("tab%1.png").arg(i))));
            }
        }
    }

    void registrationAndBilling()
    {
        auto db = QSqlDatabase::addDatabase("QSQLITE");
        db.setDatabaseName(":memory:");
        QVERIFY(db.open());
        Storage storage(db);
        storage.initialize();
        MainWindow w(storage);
        w.show();
        auto *tabs = w.findChild<QTabWidget *>("tabs");
        QCOMPARE(tabs->count(), 6);
        QVERIFY(!w.findChild<QPushButton *>("subscriberAdd")->isEnabled());
        tabs->setCurrentIndex(1);
        open(w, "tariffAdd", [](QDialog *d) {
            d->findChild<QLineEdit *>("tariffName")->setText("Дом");
            d->findChild<QComboBox *>("kind")->setCurrentIndex(2);
            d->findChild<QDoubleSpinBox *>("price")->setValue(10.25);
        });
        tabs->setCurrentIndex(0);
        open(w, "subscriberAdd", [](QDialog *d) {
            d->findChild<QLineEdit *>("account")->setText("001");
            d->findChild<QLineEdit *>("fullName")->setText("Анна");
        });
        auto *table = w.findChild<QTableWidget *>("subscriberTable");
        QCOMPARE(table->rowCount(), 1);
        auto *search = w.findChild<QLineEdit *>("search");
        search->setText("другой");
        QVERIFY(table->isRowHidden(0));
        search->setText("анна");
        QVERIFY(!table->isRowHidden(0));
        table->selectRow(0);
        open(w, "subscriberEdit", [](QDialog *d) {
            d->findChild<QLineEdit *>("phone")->setText("123");
        });
        QCOMPARE(storage.subscribers().first().phone, "123");
        tabs->setCurrentIndex(2);
        open(w, "pay", [](QDialog *d) {
            d->findChild<QDoubleSpinBox *>("amount")->setValue(100);
        });
        tabs->setCurrentIndex(3);
        open(w, "charge", [](QDialog *d) {
            d->findChild<QDoubleSpinBox *>("usage")->setValue(2);
        });
        QCOMPARE(storage.subscribers().first().balanceKopecks, 7950LL);
        tabs->setCurrentIndex(4);
        auto *history = w.findChild<QTableWidget *>("historyTable");
        QCOMPARE(history->rowCount(), 2);
        w.findChild<QComboBox *>("filterKind")->setCurrentIndex(1);
        QCOMPARE(history->rowCount(), 1);
        QCOMPARE(history->item(0,2)->text(), "Платёж");
        w.findChild<QDateEdit *>("toDate")->setDate(QDate::currentDate().addDays(-1));
        QCOMPARE(history->rowCount(), 0);
        w.findChild<QPushButton *>("reset")->click();
        QCOMPARE(history->rowCount(), 2);
        tabs->setCurrentIndex(5);
        auto *report = w.findChild<QTableWidget *>("reportTable");
        QCOMPARE(report->rowCount(), 1);
        QCOMPARE(report->item(0,5)->text(), "Активен");
        auto *from = w.findChild<QDateEdit *>("reportFrom");
        from->setDate(QDate::currentDate().addDays(1));
        QVERIFY(!w.findChild<QPushButton *>("exportCsv")->isEnabled());
        from->setDate(QDate::currentDate());
        QVERIFY(w.findChild<QPushButton *>("exportCsv")->isEnabled());
        tabs->setCurrentIndex(3);
        open(w, "charge", [](QDialog *d) {
            d->findChild<QDateEdit *>("month")->setDate(QDate::currentDate().addMonths(1));
            d->findChild<QDoubleSpinBox *>("usage")->setValue(10);
        });
        QCOMPARE(report->item(0,5)->text(), "Заблокирован");
        QCOMPARE(table->item(0,7)->text(), "Заблокирован");
        tabs->setCurrentIndex(2);
        open(w, "pay", [](QDialog *d) {
            d->findChild<QDoubleSpinBox *>("amount")->setValue(23);
        });
        QCOMPARE(report->item(0,5)->text(), "Активен");
        QCOMPARE(storage.subscribers().first().balanceKopecks, 0LL);
    }
};
QTEST_MAIN(WindowTest)
#include "window_test.moc"
