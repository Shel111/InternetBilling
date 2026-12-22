#pragma once
#include "storage.h"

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
