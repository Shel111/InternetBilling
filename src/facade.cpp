#include "facade.h"

void BillingFacade::saveTariff(const Tariff &t)
{
    if (t.id)
        storage.updateTariff(t);
    else
        storage.addTariff(t);
    emit dataChanged();
}

void BillingFacade::saveSubscriber(const Subscriber &s, bool editing)
{
    if (editing)
        storage.updateSubscriber(s);
    else
        storage.addSubscriber(s);
    emit dataChanged();
}

void BillingFacade::pay(const QString &account, qint64 amount, const QString &method)
{
    payments.pay(account, amount, method);
    emit dataChanged();
}

void BillingFacade::charge(const UsageRecord &record, const Tariff &plan)
{
    billing.charge(record, plan);
    emit dataChanged();
}

int BillingFacade::chargeMonthly(QDate month)
{
    const int count = billing.chargeMonthly(month);
    if (count)
        emit dataChanged();
    return count;
}
