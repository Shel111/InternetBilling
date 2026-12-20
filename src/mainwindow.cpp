#include "ui_mainwindow.h"
#include "mainwindow.h"
#include <stdexcept>

namespace {
void appendRow(QTableWidget *table, const QStringList &values)
{
    const int row = table->rowCount();
    table->insertRow(row);
    for (int i = 0; i < values.size(); ++i)
        table->setItem(row, i, new QTableWidgetItem(values[i]));
}

QString rubles(qint64 kopecks)
{
    return QLocale().toString(kopecks / 100.0, 'f', 2);
}
}

MainWindow::~MainWindow() = default;

MainWindow::MainWindow(Storage &storage) : ui(std::make_unique<Ui::MainWindow>()), store(storage)
{
    ui->setupUi(this);
    connect(ui->tariffAdd, &QPushButton::clicked, this, &MainWindow::addTariff);
    connect(ui->subscriberAdd, &QPushButton::clicked, this, &MainWindow::addSubscriber);
    refresh();
}

void MainWindow::refresh()
{
    const auto plans = store.tariffs();
    const auto people = store.subscribers();
    const auto previous = ui->plan->currentData();
    ui->tariffTable->setRowCount(0);
    ui->subscriberTable->setRowCount(0);
    ui->plan->clear();
    QHash<int, QString> names;
    for (const auto &t : plans) {
        names.insert(t.id, t.name);
        ui->plan->addItem(t.name, t.id);
        appendRow(ui->tariffTable, {t.name, QString::number(t.speedMbps), rubles(t.monthlyKopecks)});
    }
    if (previous.isValid())
        ui->plan->setCurrentIndex(ui->plan->findData(previous));
    for (const auto &s : people)
        appendRow(ui->subscriberTable, {s.account, s.fullName, names.value(s.tariffId),
                                       rubles(s.balanceKopecks)});
    ui->subscriberAdd->setEnabled(!plans.isEmpty());
    ui->tariffTable->resizeColumnsToContents();
    ui->subscriberTable->resizeColumnsToContents();
    ui->notice->setText(plans.isEmpty() ? "Для регистрации абонента сначала добавь тариф."
                                       : "Абонентов: " + QString::number(people.size()));
}

void MainWindow::addTariff()
{
    try {
        store.addTariff({0, ui->tariffName->text(), ui->speed->value(),
                         qRound64(ui->price->value() * 100)});
        ui->tariffName->clear();
        refresh();
        ui->notice->setText("Тариф добавлен. Он доступен на вкладке «Абоненты».");
    } catch (const std::exception &e) {
        ui->notice->setText(QString::fromUtf8(e.what()));
    }
}

void MainWindow::addSubscriber()
{
    try {
        store.addSubscriber({ui->account->text(), ui->fullName->text(), ui->plan->currentData().toInt()});
        ui->account->clear();
        ui->fullName->clear();
        refresh();
        ui->notice->setText("Абонент зарегистрирован.");
    } catch (const std::exception &e) {
        ui->notice->setText(QString::fromUtf8(e.what()));
    }
}
