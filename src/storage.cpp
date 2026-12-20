#include <QHash>
#include <QDateTime>
#include "storage.h"
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <stdexcept>

namespace {
QSqlQuery run(QSqlDatabase db, const QString &sql, const QVariantList &args = {})
{
    QSqlQuery query(db);
    if (!query.prepare(sql))
        throw std::runtime_error(query.lastError().text().toStdString());
    for (const auto &arg : args)
        query.addBindValue(arg);
    if (!query.exec()) {
        const auto error = query.lastError();
        if (error.text().contains("UNIQUE constraint failed"))
            throw std::runtime_error("Такое название тарифа или номер счёта уже существует.");
        if (error.text().contains("FOREIGN KEY constraint failed"))
            throw std::runtime_error("Выбранный тариф не найден.");
        throw std::runtime_error(error.text().toStdString());
    }
    return query;
}
}

void Storage::initialize()
{
    run(db, "PRAGMA foreign_keys = ON");
    run(db, "CREATE TABLE IF NOT EXISTS tariffs ("
            "id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE CHECK(length(trim(name))>0), "
            "speed INTEGER NOT NULL CHECK(speed>0), fee INTEGER NOT NULL CHECK(fee>=0))");
    run(db, "CREATE TABLE IF NOT EXISTS subscribers ("
            "account TEXT PRIMARY KEY NOT NULL CHECK(length(trim(account))>0), "
            "full_name TEXT NOT NULL CHECK(length(trim(full_name))>0), "
            "tariff_id INTEGER NOT NULL REFERENCES tariffs(id), balance INTEGER NOT NULL DEFAULT 0)");
    auto version = run(db, "PRAGMA user_version");
    version.next();
    const int schema = version.value(0).toInt();
    version.finish();
    if (schema > 2)
        throw std::runtime_error("База создана более новой версией программы.");
    if (schema == 2)
        return;
    atomic([&] {
        run(db, "ALTER TABLE tariffs ADD COLUMN kind INTEGER NOT NULL DEFAULT 0 CHECK(kind BETWEEN 0 AND 2)");
        run(db, "ALTER TABLE tariffs ADD COLUMN archived INTEGER NOT NULL DEFAULT 0");
        run(db, "ALTER TABLE subscribers ADD COLUMN phone TEXT DEFAULT ''");
        run(db, "ALTER TABLE subscribers ADD COLUMN address TEXT DEFAULT ''");
        run(db, "ALTER TABLE subscribers ADD COLUMN registered TEXT");
        run(db, R"(
            CREATE TABLE operations (
                id INTEGER PRIMARY KEY,
                account TEXT NOT NULL REFERENCES subscribers(account),
                created TEXT NOT NULL, period TEXT,
                amount INTEGER NOT NULL, balance_after INTEGER NOT NULL,
                detail TEXT NOT NULL,
                UNIQUE(account, period)
            ))");
        run(db, R"(
            CREATE TABLE usage_records (
                operation_id INTEGER PRIMARY KEY REFERENCES operations(id),
                tariff_id INTEGER NOT NULL REFERENCES tariffs(id),
                kind INTEGER NOT NULL, rate INTEGER NOT NULL, hundredths INTEGER NOT NULL
            ))");
        run(db, "PRAGMA user_version = 2");
    });
}

void Storage::atomic(const std::function<void()> &work)
{
    run(db, "BEGIN IMMEDIATE");
    try {
        work();
        run(db, "COMMIT");
    } catch (...) {
        run(db, "ROLLBACK");
        throw;
    }
}

namespace {
void validate(const Tariff &t)
{
    if (t.name.trimmed().isEmpty() || t.speedMbps <= 0 || t.rateKopecks < 0 ||
        t.rateKopecks > 99999999)
        throw std::invalid_argument("Проверьте название, скорость и цену тарифа.");
}

void validate(QSqlDatabase db, const Subscriber &s, bool editing)
{
    if (s.account.trimmed().isEmpty() || s.fullName.trimmed().isEmpty())
        throw std::invalid_argument("Заполните лицевой счёт и ФИО.");
    auto q = run(db, "SELECT archived FROM tariffs WHERE id=?", {s.tariffId});
    if (!q.next())
        throw std::runtime_error("Тариф не найден.");
    if (q.value(0).toBool() && (!editing ||
        !run(db, "SELECT 1 FROM subscribers WHERE account=? AND tariff_id=?",
             {s.account, s.tariffId}).next()))
        throw std::runtime_error("Подключение архивного тарифа недоступно.");
}
}

void Storage::addTariff(const Tariff &t)
{
    validate(t);
    run(db, "INSERT INTO tariffs(name,speed,fee,kind) VALUES(?,?,?,?)",
        {t.name.trimmed(), t.speedMbps, t.rateKopecks, int(t.kind)});
}

void Storage::updateTariff(const Tariff &t)
{
    validate(t);
    run(db, "UPDATE tariffs SET name=?,speed=?,fee=?,kind=?,archived=? WHERE id=?",
        {t.name.trimmed(), t.speedMbps, t.rateKopecks, int(t.kind), t.archived, t.id});
}

void Storage::addSubscriber(const Subscriber &s)
{
    validate(db, s, false);
    run(db, "INSERT INTO subscribers(account,full_name,tariff_id,phone,address,registered) "
            "VALUES(?,?,?,?,?,?)", {s.account.trimmed(), s.fullName.simplified(), s.tariffId,
            s.phone.trimmed(), s.address.trimmed(), QDate::currentDate().toString(Qt::ISODate)});
}

void Storage::updateSubscriber(const Subscriber &s)
{
    validate(db, s, true);
    run(db, "UPDATE subscribers SET full_name=?,tariff_id=?,phone=?,address=? WHERE account=?",
        {s.fullName.simplified(), s.tariffId, s.phone.trimmed(), s.address.trimmed(), s.account});
}

QList<Tariff> Storage::tariffs() const
{
    QList<Tariff> result;
    auto q = run(db, "SELECT id,name,speed,fee,kind,archived FROM tariffs ORDER BY name");
    while (q.next())
        result.append(Tariff{q.value(0).toInt(), q.value(1).toString(), q.value(2).toInt(),
                             q.value(3).toLongLong(), Kind(q.value(4).toInt()), q.value(5).toBool()});
    return result;
}

QList<Subscriber> Storage::subscribers() const
{
    QList<Subscriber> result;
    auto q = run(db, "SELECT account,full_name,tariff_id,balance,phone,address,registered "
                     "FROM subscribers ORDER BY account");
    while (q.next())
        result.append(Subscriber{q.value(0).toString(), q.value(1).toString(), q.value(2).toInt(),
                                 q.value(3).toLongLong(), q.value(4).toString(), q.value(5).toString(),
                                 q.value(6).toDate()});
    return result;
}

qint64 Storage::post(const QString &account, qint64 amount, const QString &detail,
                     const QString &period)
{
    auto q = run(db, "SELECT balance FROM subscribers WHERE account=?", {account});
    if (!q.next())
        throw std::invalid_argument("Неизвестный лицевой счёт.");
    const qint64 before = q.value(0).toLongLong();
    q.finish();
    constexpr qint64 limit = 900000000000000LL;
    if (before > limit - amount || before < -limit - amount)
        throw std::overflow_error("Превышен допустимый баланс.");
    run(db, "UPDATE subscribers SET balance=? WHERE account=?", {before + amount, account});
    return run(db, "INSERT INTO operations(account,created,period,amount,balance_after,detail) "
                   "VALUES(?,?,?,?,?,?)",
               {account, QDateTime::currentDateTime().toString(Qt::ISODate),
                period.isEmpty() ? QVariant() : QVariant(period), amount, before + amount, detail})
        .lastInsertId().toLongLong();
}

void PaymentService::pay(const QString &account, qint64 amount, const QString &method)
{
    if (amount <= 0 || amount > 99999999 || method.trimmed().isEmpty())
        throw std::invalid_argument("Укажите положительную сумму и способ оплаты.");
    store.atomic([&] { store.post(account, amount, method.trimmed()); });
}

qint64 BillingService::calculate(const Tariff &plan, int hundredths)
{
    if (plan.rateKopecks < 0 || plan.rateKopecks > 99999999)
        throw std::invalid_argument("Недопустимая ставка.");
    if (plan.kind == Kind::Monthly)
        return plan.rateKopecks;
    if (hundredths < 0 || hundredths > 99999999)
        throw std::invalid_argument("Недопустимый объём услуг.");
    return (plan.rateKopecks * hundredths + 50) / 100;
}

bool BillingService::apply(const UsageRecord &r, const Tariff &plan, bool skipBilled)
{
    if (!r.month.isValid())
        throw std::invalid_argument("Выберите расчётный месяц.");
    const auto period = r.month.toString("yyyy-MM");
    auto db = store.db;
    if (run(db, "SELECT 1 FROM operations WHERE account=? AND period=?", {r.account, period}).next()) {
        if (skipBilled)
            return false;
        throw std::runtime_error("За этот месяц уже выполнено начисление.");
    }
    if (!run(db, "SELECT 1 FROM subscribers s JOIN tariffs t ON t.id=s.tariff_id "
                 "WHERE account=? AND t.id=? AND t.kind=? AND t.fee=? AND t.name=?",
             {r.account, plan.id, int(plan.kind), plan.rateKopecks, plan.name}).next())
        throw std::runtime_error("Данные тарифа изменились. Обновите список.");
    const int units = plan.kind == Kind::Monthly ? 100 : r.hundredths;
    const auto total = calculate(plan, units);
    const QString unit = plan.kind == Kind::Monthly ? "мес." : plan.kind == Kind::Hour ? "ч" : "ГБ";
    const auto detail = QString("%1 · %2 %3 × %4 ₽").arg(plan.name)
        .arg(units / 100.0, 0, 'f', 2).arg(unit).arg(plan.rateKopecks / 100.0, 0, 'f', 2);
    const auto id = store.post(r.account, -total, detail, period);
    run(db, "INSERT INTO usage_records(operation_id,tariff_id,kind,rate,hundredths) VALUES(?,?,?,?,?)",
        {id, plan.id, int(plan.kind), plan.rateKopecks, units});
    return true;
}

void BillingService::charge(const UsageRecord &record, const Tariff &expected)
{
    store.atomic([&] { apply(record, expected, false); });
}

int BillingService::chargeMonthly(QDate month)
{
    int count = 0;
    store.atomic([&] {
        QHash<int, Tariff> plans;
        for (const auto &plan : store.tariffs())
            plans.insert(plan.id, plan);
        for (const auto &person : store.subscribers()) {
            const auto plan = plans.value(person.tariffId);
            if (plan.kind == Kind::Monthly && apply({person.account, month, 100}, plan, true))
                ++count;
        }
    });
    return count;
}

QList<Operation> Storage::history() const
{
    QList<Operation> result;
    auto q = run(db, "SELECT account,created,period,detail,amount,balance_after "
                     "FROM operations ORDER BY id DESC");
    while (q.next())
        result.append(Operation{q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
                                q.value(3).toString(), q.value(4).toLongLong(), q.value(5).toLongLong()});
    return result;
}
