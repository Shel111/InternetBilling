#include "pricing.h"
#include <stdexcept>

namespace {
class MonthlyPricing final : public PricingStrategy {
public:
    QString unit() const override { return "мес."; }
    int quantity(int) const override { return 100; }
};

class HourlyPricing final : public PricingStrategy {
public:
    QString unit() const override { return "ч"; }
    int quantity(int entered) const override { return entered; }
};

class TrafficPricing final : public PricingStrategy {
public:
    QString unit() const override { return "ГБ"; }
    int quantity(int entered) const override { return entered; }
};

template<class Strategy>
class Calculator final : public TariffCalculator {
public:
    std::unique_ptr<PricingStrategy> createStrategy() const override
    {
        return std::make_unique<Strategy>();
    }
};

class Active final : public ServiceState {
public:
    QString title() const override { return "Активен"; }
    bool allowsCharge() const override { return true; }
};

class Suspended final : public ServiceState {
public:
    QString title() const override { return "Заблокирован"; }
    bool allowsCharge() const override { return false; }
};
}

const ServiceState &ServiceState::forBalance(qint64 balance)
{
    static const Active active;
    static const Suspended suspended;
    if (balance < 0)
        return suspended;
    return active;
}

qint64 PricingStrategy::amount(qint64 rate, int entered) const
{
    const int units = quantity(entered);
    if (rate < 0 || rate > 99999999 || units < 0 || units > 99999999)
        throw std::invalid_argument("Недопустимая ставка или объём услуг.");
    return (rate * units + 50) / 100;
}

const TariffCalculator &TariffCalculator::forKind(Kind kind)
{
    static const Calculator<MonthlyPricing> monthly;
    static const Calculator<HourlyPricing> hourly;
    static const Calculator<TrafficPricing> traffic;
    switch (kind) {
    case Kind::Monthly: return monthly;
    case Kind::Hour: return hourly;
    case Kind::Traffic: return traffic;
    }
    throw std::invalid_argument("Неизвестный тип тарифа.");
}

qint64 TariffCalculator::calculate(qint64 rate, int entered) const
{
    return createStrategy()->amount(rate, entered);
}
