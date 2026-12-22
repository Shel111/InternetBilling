#pragma once
#include <QSqlDatabase>
#include <QList>

#include "domain.h"
#include <functional>

class Storage {
public:
    explicit Storage(QSqlDatabase connection) : db(connection) {}
    void initialize();
    void addTariff(const Tariff &tariff);
    void addSubscriber(const Subscriber &subscriber);
    void updateTariff(const Tariff &t);
    void updateSubscriber(const Subscriber &s);
    QList<Operation> history() const;
    QList<Tariff> tariffs() const;
    QList<Subscriber> subscribers() const;
private:
    friend class PaymentService;
    friend class BillingService;
    qint64 post(const QString &account, qint64 amount, const QString &detail,
                const QString &period = {});
    void atomic(const std::function<void()> &work);
    QSqlDatabase db;
};

class PaymentService {
public:
    explicit PaymentService(Storage &storage) : store(storage) {}
    void pay(const QString &account, qint64 amount, const QString &method);
private:
    Storage &store;
};

class BillingService {
public:
    explicit BillingService(Storage &storage) : store(storage) {}
    static qint64 calculate(const Tariff &plan, int hundredths);
    void charge(const UsageRecord &record, const Tariff &expected);
    int chargeMonthly(QDate month);
private:
    Storage &store;
    bool apply(const UsageRecord &record, const Tariff &expected, bool skipBilled);
};
