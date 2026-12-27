#include "services.h"
#include "pricing.h"
#include "state.h"
#include "util.h"
#include <unordered_map>

void PaymentService::pay(const std::string& account, std::int64_t amount, const std::string& method)
{
    if (amount <= 0 || amount > 99999999 || trim(method).empty())
        throw std::invalid_argument("Укажите положительную сумму и способ оплаты.");
    auto transaction = store.beginTransaction();
    store.post(account, amount, trim(method));
    transaction->commit();
}

std::int64_t BillingService::calculate(const Tariff& t, int units)
{
    return TariffCalculator::forKind(t.kind).calculate(t.rateKopecks, units);
}

bool BillingService::apply(const UsageRecord& r, const Tariff& t, bool skipBilled)
{
    const auto period = iso(r.month).substr(0, 7);
    if (store.billed(r.account, period))
    {
        if (skipBilled)
            return false;
        throw std::runtime_error("За этот месяц уже выполнено начисление.");
    }
    const auto balance = store.checkedBalance(r.account, t);
    if (!ServiceState::forBalance(balance).allowsCharge())
    {
        if (skipBilled)
            return false;
        throw std::runtime_error("Счёт заблокирован. Погасите задолженность.");
    }
    const auto pricing = TariffCalculator::forKind(t.kind).createStrategy();
    const auto cost = pricing->amount(t.rateKopecks, r.hundredths);
    const int units = pricing->quantity(r.hundredths);
    auto detail =
        t.name + " · " + decimal(units) + " " + pricing->unit() + " × " + decimal(t.rateKopecks) + " ₽";
    auto id = store.post(r.account, -cost, detail, period);
    store.recordUsage(id, t, units);
    return true;
}

void BillingService::charge(const UsageRecord& r, const Tariff& expected)
{
    auto transaction = store.beginTransaction();
    apply(r, expected, false);
    transaction->commit();
}

int BillingService::chargeMonthly(Date month)
{
    iso(month);
    auto transaction = store.beginTransaction();
    std::unordered_map<int, Tariff> plans;
    for (const auto& t : store.tariffs())
        plans.emplace(t.id, t);
    int count = 0;
    for (const auto& person : store.subscribers())
    {
        const auto& t = plans.at(person.tariffId);
        if (t.kind == Kind::Monthly && apply({person.account, month, 100}, t, true))
            ++count;
    }
    transaction->commit();
    return count;
}
