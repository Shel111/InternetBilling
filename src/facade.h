#pragma once
#include "services.h"
#include <QObject>

class BillingFacade : public QObject {
    Q_OBJECT
public:
    explicit BillingFacade(Storage &source) : storage(source), payments(source), billing(source) {}
    QList<Tariff> tariffs() const { return storage.tariffs(); }
    QList<Subscriber> subscribers() const { return storage.subscribers(); }
    QList<Operation> history() const { return storage.history(); }
    void saveTariff(const Tariff &t);
    void saveSubscriber(const Subscriber &s, bool editing);
    void pay(const QString &account, qint64 amount, const QString &method);
    void charge(const UsageRecord &record, const Tariff &plan);
    int chargeMonthly(QDate month);
signals:
    void dataChanged();
private:
    Storage &storage;
    PaymentService payments;
    BillingService billing;
};
