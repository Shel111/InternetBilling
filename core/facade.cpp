#include "facade.h"

void BillingFacade::saveTariff(const Tariff& t)
{
    if (t.id)
        storage.updateTariff(t);
    else
        storage.addTariff(t);
    notify();
}

void BillingFacade::saveSubscriber(const Subscriber& s, bool editing)
{
    if (editing)
        storage.updateSubscriber(s);
    else
        storage.addSubscriber(s);
    notify();
}

void BillingFacade::pay(const std::string& account, std::int64_t amount, const std::string& method)
{
    payments.pay(account, amount, method);
    notify();
}

void BillingFacade::charge(const UsageRecord& record, const Tariff& plan)
{
    billing.charge(record, plan);
    notify();
}

int BillingFacade::chargeMonthly(Date month)
{
    const int count = billing.chargeMonthly(month);
    if (count)
        notify();
    return count;
}

BillingFacade::Token BillingFacade::subscribe(std::function<void()> callback)
{
    observers.emplace(++next, std::move(callback));
    return next;
}

void BillingFacade::notify() noexcept
{
    // Ошибка подписчика после фиксации не должна выглядеть как отказ платежа.
    const auto last = next;
    Token visited = 0;
    while (true)
    {
        auto it = observers.upper_bound(visited);
        if (it == observers.end() || it->first > last)
            break;
        visited = it->first;
        try
        {
            auto callback = it->second;
            callback();
        }
        catch (...)
        { /* Сообщение об ошибке отображает сам интерфейс. */
        }
    }
}
