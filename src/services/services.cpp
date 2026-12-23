#include "state.h"
#include "services.h"
#include "pricing.h"
#include <QHash>
#include <stdexcept>

void PaymentService::pay(const QString &account, qint64 amount, const QString &method)
{
    if (amount <= 0 || amount > 99999999 || method.trimmed().isEmpty())
        throw std::invalid_argument("Укажите положительную сумму и способ оплаты.");
    store.atomic([&] { store.post(account, amount, method.trimmed()); });
}

qint64 BillingService::calculate(const Tariff &plan, int hundredths)
{
    return TariffCalculator::forKind(plan.kind).calculate(plan.rateKopecks, hundredths);
}

bool BillingService::apply(const UsageRecord &r, const Tariff &plan, bool skipBilled)
{
    if (!r.month.isValid())
        throw std::invalid_argument("Выберите расчётный месяц.");
    const auto period = r.month.toString("yyyy-MM");
    if (store.billed(r.account, period)) {
        if (skipBilled)
            return false;
        throw std::runtime_error("За этот месяц уже выполнено начисление.");
    }
    const auto &state = ServiceState::forBalance(store.checkedBalance(r.account, plan));
    if (!state.allowsCharge()) {
        if (skipBilled)
            return false;
        throw std::runtime_error("Счёт заблокирован. Погасите задолженность.");
    }
    const auto strategy = TariffCalculator::forKind(plan.kind).createStrategy();
    const int units = strategy->quantity(r.hundredths);
    const auto total = strategy->amount(plan.rateKopecks, r.hundredths);
    const auto unit = strategy->unit();
    const auto detail = QString("%1 · %2 %3 × %4 ₽").arg(plan.name)
        .arg(units / 100.0, 0, 'f', 2).arg(unit).arg(plan.rateKopecks / 100.0, 0, 'f', 2);
    const auto id = store.post(r.account, -total, detail, period);
    store.recordUsage(id, plan, units);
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
