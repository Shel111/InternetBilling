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
}

void Storage::addTariff(const Tariff &t)
{
    if (t.name.trimmed().isEmpty() || t.speedMbps <= 0 || t.monthlyKopecks < 0)
        throw std::invalid_argument("Проверь название, скорость и цену тарифа.");
    run(db, "INSERT INTO tariffs(name,speed,fee) VALUES(?,?,?)",
        {t.name.trimmed(), t.speedMbps, t.monthlyKopecks});
}

void Storage::addSubscriber(const Subscriber &s)
{
    if (s.account.trimmed().isEmpty() || s.fullName.trimmed().isEmpty())
        throw std::invalid_argument("Заполни лицевой счёт и ФИО.");
    run(db, "INSERT INTO subscribers(account,full_name,tariff_id,balance) VALUES(?,?,?,?)",
        {s.account.trimmed(), s.fullName.simplified(), s.tariffId, s.balanceKopecks});
}

QList<Tariff> Storage::tariffs() const
{
    QList<Tariff> result;
    auto q = run(db, "SELECT id,name,speed,fee FROM tariffs ORDER BY name");
    while (q.next())
        result.append(Tariff{q.value(0).toInt(), q.value(1).toString(),
                             q.value(2).toInt(), q.value(3).toLongLong()});
    return result;
}

QList<Subscriber> Storage::subscribers() const
{
    QList<Subscriber> result;
    auto q = run(db, "SELECT account,full_name,tariff_id,balance FROM subscribers ORDER BY account");
    while (q.next())
        result.append(Subscriber{q.value(0).toString(), q.value(1).toString(),
                                 q.value(2).toInt(), q.value(3).toLongLong()});
    return result;
}
