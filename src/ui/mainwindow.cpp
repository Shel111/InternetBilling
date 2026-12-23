#include "state.h"
#include "mainwindow.h"
#include "pricing.h"
#include <QFileDialog>
#include "ui_mainwindow.h"
#include "ui_subscriberdialog.h"
#include "ui_tariffdialog.h"
#include "ui_paymentdialog.h"
#include "ui_chargedialog.h"
#include <QMessageBox>
#include <QSignalBlocker>
#include <exception>
#include <QProcess>
#include <QApplication>
#include <QStyle>
#include <QStandardPaths>
#include <QDir>

namespace {
QString money(qint64 value)
{
    return QLocale().toString(value / 100.0, 'f', 2);
}

QString unit(Kind kind)
{
    return TariffCalculator::forKind(kind).createStrategy()->unit();
}

class Cell final : public QTableWidgetItem {
public:
    using QTableWidgetItem::QTableWidgetItem;
    bool operator<(const QTableWidgetItem &other) const override
    {
        const auto key = data(Qt::UserRole + 1);
        if (key.isValid())
            return key.toLongLong() < other.data(Qt::UserRole + 1).toLongLong();
        return QString::localeAwareCompare(text(), other.text()) < 0;
    }
};

int sourceRow(QTableWidget *table)
{
    const auto *cell = table->item(table->currentRow(), 0);
    return cell ? cell->data(Qt::UserRole).toInt() : -1;
}

void finishTable(QTableWidget *table)
{
    table->setSortingEnabled(true);
    table->resizeColumnsToContents();
    for (int i = 0; i < table->columnCount(); ++i) {
        const auto text = table->horizontalHeaderItem(i)->text();
        const int minimum = table->horizontalHeader()->fontMetrics().horizontalAdvance(text) + 42;
        table->setColumnWidth(i, qMax(minimum, qMin(380, table->columnWidth(i) + 8)));
    }
}

void append(QTableWidget *table, const QStringList &values)
{
    const int row = table->rowCount();
    table->insertRow(row);
    for (int i = 0; i < values.size(); ++i) {
        const auto &text = values.at(i);
        auto *cell = new Cell(text);
        cell->setData(Qt::UserRole, row);
        cell->setToolTip(text.toHtmlEscaped());
        const auto heading = table->horizontalHeaderItem(i)->text();
        if (heading.contains("₽") || heading.contains("Мбит") || heading == "Абонентов") {
            const auto number = QLocale().toDouble(text);
            cell->setData(Qt::UserRole + 1, qRound64(number * 100));
            cell->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            if (number < 0)
                cell->setForeground(QColor("#b2253e"));
        } else if (heading == "Регистрация" || heading == "Дата и время") {
            const auto format = heading == "Регистрация" ? "dd.MM.yyyy" : "dd.MM.yyyy HH:mm:ss";
            cell->setData(Qt::UserRole + 1, QDateTime::fromString(text, format).toMSecsSinceEpoch());
        } else if (heading == "Статус") {
            cell->setForeground(QColor(text == "Заблокирован" ? "#b2253e"
                                       : text == "Архив" ? "#606e83" : "#057064"));
            QFont font = cell->font();
            font.setBold(true);
            cell->setFont(font);
        }
        table->setItem(row, i, cell);
    }
}

template<class Form, class Save>
bool submit(QDialog &dialog, Form &form, Save save)
{
    QObject::connect(form.cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    QObject::connect(form.save, &QPushButton::clicked, &dialog, [&] {
        try {
            save();
            dialog.accept();
        } catch (const std::exception &e) {
            form.error->setText(QString::fromUtf8(e.what()));
        }
    });
    return dialog.exec() == QDialog::Accepted;
}

void fillPeople(QComboBox *box, const QList<Subscriber> &people, int selected)
{
    for (const auto &s : people)
        box->addItem(s.account + " · " + s.fullName, s.account);
    if (selected >= 0)
        box->setCurrentIndex(selected);
}
}

MainWindow::~MainWindow() = default;

MainWindow::MainWindow(Storage &storage)
    : ui(std::make_unique<Ui::MainWindow>()), facade(storage)
{
    ui->setupUi(this);
    const bool demo = QCoreApplication::arguments().contains("--demo");
    ui->mode->setText(demo ? "Демо · без сохранения" : "Локальная база");
    ui->demo->setVisible(!demo);
    ui->about->setIcon(style()->standardIcon(QStyle::SP_MessageBoxInformation));
    ui->demo->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    ui->exportCsv->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    ui->reset->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
    connect(ui->demo, &QPushButton::clicked, this, [this] {
        if (!QProcess::startDetached(QCoreApplication::applicationFilePath(), {"--demo"}))
            ui->notice->setText("Не удалось открыть демонстрационное окно.");
    });
    connect(ui->about, &QPushButton::clicked, this, [this, demo] {
        const auto path = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        QMessageBox::about(this, "О программе", QString("Интернет-биллинг 1.0.0 · Qt %1\\n"
            "Абоненты, тарифы, регистрация платежей и начислений.\\n\\n%2")
            .arg(qVersion(), demo ? QString("Демонстрационные данные хранятся в памяти.")
                                : QDir::toNativeSeparators(path + "/billing.sqlite")));
    });
    for (auto *table : findChildren<QTableWidget *>()) {
        table->setWordWrap(false);
        table->setShowGrid(false);
        table->verticalHeader()->setDefaultSectionSize(34);
        table->horizontalHeader()->setSortIndicator(-1, Qt::AscendingOrder);
        table->horizontalHeader()->setMinimumSectionSize(64);
        table->setTextElideMode(Qt::ElideRight);
        table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    }
    for (auto *date : findChildren<QDateEdit *>())
        if (date != ui->batchMonth)
            date->setDisplayFormat("dd.MM.yyyy");
    ui->batchMonth->setDate(QDate::currentDate());
    resetFilters();
    const auto today = QDate::currentDate();
    ui->reportFrom->setDate(today.addDays(-13));
    ui->reportTo->setDate(today);
    connect(ui->reportFrom, &QDateEdit::dateChanged, this, &MainWindow::updateReport);
    connect(ui->reportTo, &QDateEdit::dateChanged, this, &MainWindow::updateReport);
    connect(ui->exportCsv, &QPushButton::clicked, this, &MainWindow::exportReport);
    connect(&facade, &BillingFacade::dataChanged, this, [this] {
        try {
            refresh();
        } catch (const std::exception &e) {
            QMessageBox::warning(this, "Данные сохранены",
                "Не удалось обновить окно. Перезапустите программу. " + QString::fromUtf8(e.what()));
        }
    });
    connect(ui->search, &QLineEdit::textChanged, this, &MainWindow::filterPeople);
    connect(ui->tariffAdd, &QPushButton::clicked, this, [this] { editTariff(false); });
    connect(ui->tariffEdit, &QPushButton::clicked, this, [this] { editTariff(true); });
    connect(ui->archive, &QPushButton::clicked, this, &MainWindow::toggleArchive);
    connect(ui->subscriberAdd, &QPushButton::clicked, this, [this] { editSubscriber(false); });
    connect(ui->subscriberEdit, &QPushButton::clicked, this, [this] { editSubscriber(true); });
    connect(ui->pay, &QPushButton::clicked, this, &MainWindow::pay);
    connect(ui->charge, &QPushButton::clicked, this, &MainWindow::charge);
    connect(ui->batch, &QPushButton::clicked, this, &MainWindow::batch);
    connect(ui->filterAccount, &QComboBox::currentIndexChanged, this, &MainWindow::showHistory);
    connect(ui->filterKind, &QComboBox::currentIndexChanged, this, &MainWindow::showHistory);
    connect(ui->fromDate, &QDateEdit::dateChanged, this, &MainWindow::showHistory);
    connect(ui->toDate, &QDateEdit::dateChanged, this, &MainWindow::showHistory);
    connect(ui->reset, &QPushButton::clicked, this, &MainWindow::resetFilters);
    refresh();
}

void MainWindow::perform(const std::function<QString()> &action)
{
    try {
        const auto result = action();
        if (!result.isEmpty()) {
            ui->notice->setText(result);
        }
    } catch (const std::exception &e) {
        ui->notice->setText(QString::fromUtf8(e.what()));
    }
}

void MainWindow::refresh()
{
    plans = facade.tariffs();
    people = facade.subscribers();
    operations = facade.history();
    updateReport();
    ui->tariffTable->setSortingEnabled(false);
    ui->subscriberTable->setSortingEnabled(false);
    ui->tariffTable->setRowCount(0);
    ui->subscriberTable->setRowCount(0);
    QHash<int, QString> names;
    bool available = false;
    const QStringList kinds{"Безлимитный", "Повременный", "По трафику"};
    for (const auto &t : plans) {
        names.insert(t.id, t.name);
        available |= !t.archived;
        append(ui->tariffTable, {t.name, QString::number(t.speedMbps), kinds.at(int(t.kind)),
               money(t.rateKopecks), unit(t.kind), t.archived ? "Архив" : "Доступен"});
    }
    for (const auto &s : people)
        append(ui->subscriberTable, {s.account, s.fullName, s.phone, s.address,
               names.value(s.tariffId), money(s.balanceKopecks),
               s.registered.isValid() ? s.registered.toString("dd.MM.yyyy") : "—",
               ServiceState::forBalance(s.balanceKopecks).title()});
    ui->subscriberAdd->setEnabled(available);
    ui->subscriberEdit->setEnabled(!people.isEmpty());
    ui->pay->setEnabled(!people.isEmpty());
    ui->charge->setEnabled(!people.isEmpty());
    ui->batch->setEnabled(!people.isEmpty());
    ui->tariffEdit->setEnabled(!plans.isEmpty());
    ui->archive->setEnabled(!plans.isEmpty());
    const QSignalBlocker blocker(ui->filterAccount);
    const auto selected = ui->filterAccount->currentData();
    ui->filterAccount->clear();
    ui->filterAccount->addItem("Все абоненты");
    fillPeople(ui->filterAccount, people, -1);
    ui->filterAccount->setCurrentIndex(qMax(0, ui->filterAccount->findData(selected)));
    showHistory();
    for (auto *table : {ui->subscriberTable, ui->tariffTable})
        finishTable(table);
    filterPeople();
    ui->notice->setText(plans.isEmpty() ? "Сначала создайте тариф на вкладке «Тарифы»."
                                        : QString("Абонентов: %1 · Тарифов: %2").arg(people.size()).arg(plans.size()));
}

void MainWindow::filterPeople()
{
    const auto term = ui->search->text().trimmed();
    for (int i = 0; i < people.size(); ++i) {
        const auto &s = people.at(ui->subscriberTable->item(i, 0)->data(Qt::UserRole).toInt());
        ui->subscriberTable->setRowHidden(i, !s.account.contains(term, Qt::CaseInsensitive)
                                         && !s.fullName.contains(term, Qt::CaseInsensitive));
    }
    ui->subscriberTable->setCurrentCell(-1, -1);
}

void MainWindow::editTariff(bool editing)
{
    const int i = sourceRow(ui->tariffTable);
    if (editing && i < 0) {
        ui->notice->setText("Выберите тариф в таблице.");
        return;
    }
    QDialog dialog(this);
    Ui::TariffDialog f;
    f.setupUi(&dialog);
    auto t = editing ? plans.at(i) : Tariff{};
    connect(f.kind, &QComboBox::currentIndexChanged, &dialog, [&](int index) {
        f.unit->setText(unit(Kind(index)));
    });
    if (editing) {
        f.tariffName->setText(t.name);
        f.speed->setValue(t.speedMbps);
        f.price->setValue(t.rateKopecks / 100.0);
        f.kind->setCurrentIndex(int(t.kind));
    }
    perform([&] {
        return submit(dialog, f, [&] {
            t.name = f.tariffName->text();
            t.speedMbps = f.speed->value();
            t.rateKopecks = qRound64(f.price->value() * 100);
            t.kind = Kind(f.kind->currentIndex());
            facade.saveTariff(t);
        }) ? QString("Тариф сохранён.") : QString();
    });
}

void MainWindow::toggleArchive()
{
    const int i = sourceRow(ui->tariffTable);
    if (i < 0) {
        ui->notice->setText("Выберите тариф в таблице.");
        return;
    }
    auto t = plans.at(i);
    if (!t.archived && QMessageBox::question(this, "Архив тарифа",
        "Перенести тариф «" + t.name + "» в архив? Действующие подключения сохранятся.",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    perform([&] {
        t.archived = !t.archived;
        facade.saveTariff(t);
        return t.archived ? QString("Тариф в архиве. Текущие подключения сохранены.")
                          : QString("Тариф доступен для подключения.");
    });
}

void MainWindow::editSubscriber(bool editing)
{
    const int i = sourceRow(ui->subscriberTable);
    if (editing && i < 0) {
        ui->notice->setText("Выберите абонента в таблице.");
        return;
    }
    QDialog dialog(this);
    Ui::SubscriberDialog f;
    f.setupUi(&dialog);
    auto s = editing ? people.at(i) : Subscriber{};
    for (const auto &t : plans)
        if (!t.archived || t.id == s.tariffId)
            f.plan->addItem(t.name, t.id);
    if (editing) {
        f.account->setText(s.account);
        f.account->setReadOnly(true);
        f.fullName->setText(s.fullName);
        f.phone->setText(s.phone);
        f.address->setText(s.address);
        f.plan->setCurrentIndex(f.plan->findData(s.tariffId));
    }
    perform([&] {
        return submit(dialog, f, [&] {
            s.account = f.account->text();
            s.fullName = f.fullName->text();
            s.phone = f.phone->text();
            s.address = f.address->text();
            s.tariffId = f.plan->currentData().toInt();
            facade.saveSubscriber(s, editing);
            ui->search->clear();
        }) ? QString("Абонент сохранён.") : QString();
    });
}

void MainWindow::pay()
{
    QDialog dialog(this);
    Ui::PaymentDialog f;
    f.setupUi(&dialog);
    fillPeople(f.person, people, sourceRow(ui->subscriberTable));
    auto update = [&] {
        f.balance->setText(money(people.at(f.person->currentIndex()).balanceKopecks) + " ₽");
    };
    connect(f.person, &QComboBox::currentIndexChanged, &dialog, update);
    update();
    perform([&] {
        return submit(dialog, f, [&] {
            if (f.amount->value() > 0 && QMessageBox::question(&dialog, "Подтверждение платежа",
                "Зачислить " + money(qRound64(f.amount->value() * 100)) + " ₽ на счёт "
                + f.person->currentData().toString() + "?", QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No) != QMessageBox::Yes)
                throw std::runtime_error("Платёж не проведён.");
            facade.pay(f.person->currentData().toString(),
                                      qRound64(f.amount->value() * 100), f.method->currentText());
        }) ? QString("Платёж зачислен.") : QString();
    });
}

void MainWindow::charge()
{
    QDialog dialog(this);
    Ui::ChargeDialog f;
    f.setupUi(&dialog);
    f.month->setDate(QDate::currentDate());
    fillPeople(f.person, people, sourceRow(ui->subscriberTable));
    Tariff current{};
    auto preview = [&] {
        const auto total = BillingService::calculate(current, qRound(f.usage->value() * 100));
        f.total->setText(money(total) + " ₽");
    };
    auto update = [&] {
        const auto &s = people.at(f.person->currentIndex());
        const bool active = ServiceState::forBalance(s.balanceKopecks).allowsCharge();
        f.save->setEnabled(active);
        f.error->setText(active ? "" : "Счёт заблокирован до погашения долга.");
        for (const auto &t : plans)
            if (t.id == s.tariffId)
                current = t;
        f.rate->setText(current.name + " · " + money(current.rateKopecks) + " ₽/" + unit(current.kind));
        f.usage->setEnabled(current.kind != Kind::Monthly);
        f.usage->setSuffix(" " + unit(current.kind));
        f.usage->setValue(current.kind == Kind::Monthly ? 1 : 0);
        preview();
    };
    connect(f.person, &QComboBox::currentIndexChanged, &dialog, update);
    connect(f.usage, &QDoubleSpinBox::valueChanged, &dialog, preview);
    update();
    perform([&] {
        return submit(dialog, f, [&] {
            if (QMessageBox::question(&dialog, "Подтверждение начисления",
                "Списать " + f.total->text() + " со счёта " + f.person->currentData().toString()
                + " за " + f.month->date().toString("MM.yyyy") + "?",
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
                throw std::runtime_error("Начисление отменено.");
            facade.charge({f.person->currentData().toString(), f.month->date(),
                                          qRound(f.usage->value() * 100)}, current);
        }) ? QString("Начисление проведено.") : QString();
    });
}

void MainWindow::batch()
{
    const auto month = ui->batchMonth->date();
    if (QMessageBox::question(this, "Групповое начисление",
        "Списать плату за " + month.toString("MM.yyyy") +
        " у всех абонентов с безлимитным тарифом? Заблокированные и уже обработанные счета будут пропущены.",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    perform([&] {
        return QString("Начислено по счетам: %1").arg(facade.chargeMonthly(month));
    });
}

void MainWindow::resetFilters()
{
    ui->filterAccount->setCurrentIndex(0);
    ui->filterKind->setCurrentIndex(0);
    ui->fromDate->setDate(QDate(2000, 1, 1));
    ui->toDate->setDate(QDate::currentDate());
}

void MainWindow::showHistory()
{
    for (auto *table : {ui->historyTable, ui->paymentsTable, ui->chargesTable}) {
        table->setSortingEnabled(false);
        table->setRowCount(0);
    }
    const bool invalidDates = ui->fromDate->date() > ui->toDate->date();
    ui->fromLabel->setText(invalidDates ? "Проверьте даты · с" : "С");
    const auto account = ui->filterAccount->currentData().toString();
    const int kind = ui->filterKind->currentIndex();
    for (const auto &op : operations) {
        const auto date = QDateTime::fromString(op.created, Qt::ISODate);
        const bool payment = op.period.isEmpty();
        const QStringList row{date.toString("dd.MM.yyyy HH:mm:ss"), op.account,
            payment ? "Платёж" : "Начисление", money(op.amount), money(op.balanceAfter),
            op.period, op.detail};
        append(payment ? ui->paymentsTable : ui->chargesTable, row);
        if ((!account.isEmpty() && op.account != account) ||
            (kind != 0 && kind != (payment ? 1 : 2)) ||
            date.date() < ui->fromDate->date() || date.date() > ui->toDate->date())
            continue;
        append(ui->historyTable, row);
    }
    for (auto *table : {ui->historyTable, ui->paymentsTable, ui->chargesTable})
        finishTable(table);
}

void MainWindow::updateReport()
{
    ui->distribution->setSortingEnabled(false);
    ui->distribution->setRowCount(0);
    QHash<int,int> counts;
    for (const auto &s : people)
        ++counts[s.tariffId];
    for (const auto &t : plans)
        append(ui->distribution, {t.name, QString::number(counts.value(t.id))});
    finishTable(ui->distribution);
    ui->chart->setSeries({});
    ui->reportTable->setSortingEnabled(false);
    ui->reportTable->setRowCount(0);
    ui->exportCsv->setEnabled(false);
    try {
        report = Report::build(people, operations, ui->reportFrom->date(), ui->reportTo->date());
    } catch (const std::exception &e) {
        ui->reportSummary->setText(QString::fromUtf8(e.what()));
        return;
    }
    ui->chart->setSeries(report.buckets);
    ui->reportSummary->setText(
        QString("На сегодня: %1 абонентов · %2 активных · %3 заблокированных · Долг: %4 ₽"
                "\nЗа период: платежи %5 ₽ · начисления %6 ₽")
            .arg(report.rows.size()).arg(report.rows.size() - report.blocked).arg(report.blocked)
            .arg(money(report.debt), money(report.paid), money(report.charged)));
    for (const auto &r : report.rows)
        append(ui->reportTable, {r.account, r.name, money(r.paid), money(r.charged),
            money(r.balance), ServiceState::forBalance(r.balance).title()});
    finishTable(ui->reportTable);
    ui->exportCsv->setEnabled(!report.rows.isEmpty());
}

void MainWindow::exportReport()
{
    const QString name = QString("billing_%1_%2.csv")
        .arg(ui->reportFrom->date().toString(Qt::ISODate), ui->reportTo->date().toString(Qt::ISODate));
    const auto path = QFileDialog::getSaveFileName(this, "Экспорт отчёта", name, "CSV (*.csv)");
    if (path.isEmpty())
        return;
    try {
        report.saveCsv(path);
        ui->notice->setText("Отчёт сохранён: " + path);
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "Ошибка экспорта", QString::fromUtf8(e.what()));
    }
}
