#pragma once
#include "domain.h"
#include <QSqlDatabase>
#include <QList>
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
    bool billed(const QString &account, const QString &period) const;
    qint64 checkedBalance(const QString &account, const Tariff &expected) const;
    void recordUsage(qint64 operation, const Tariff &plan, int units);
    friend class BillingService;
    qint64 post(const QString &account, qint64 amount, const QString &detail,
                const QString &period = {});
    void atomic(const std::function<void()> &work);
    QSqlDatabase db;
};
