#include "pricing.h"
#include <stdexcept>

namespace
{
class MonthlyPricing final : public PricingStrategy
{
  public:
    std::string unit() const override { return "мес."; }
    int quantity(int) const override { return 100; }
};

class HourlyPricing final : public PricingStrategy
{
  public:
    std::string unit() const override { return "ч"; }
    int quantity(int entered) const override { return entered; }
};

class TrafficPricing final : public PricingStrategy
{
  public:
    std::string unit() const override { return "ГБ"; }
    int quantity(int entered) const override { return entered; }
};

template <class Strategy> class Calculator final : public TariffCalculator
{
  public:
    std::unique_ptr<PricingStrategy> createStrategy() const override { return std::make_unique<Strategy>(); }
};

} // namespace

std::int64_t PricingStrategy::amount(std::int64_t rate, int entered) const
{
    const int units = quantity(entered);
    if (rate < 0 || rate > 99999999 || units < 0 || units > 99999999)
        throw std::invalid_argument("Недопустимая ставка или объём услуг.");
    return (rate * units + 50) / 100;
}

const TariffCalculator& TariffCalculator::forKind(Kind kind)
{
    static const Calculator<MonthlyPricing> monthly;
    static const Calculator<HourlyPricing> hourly;
    static const Calculator<TrafficPricing> traffic;
    switch (kind)
    {
    case Kind::Monthly:
        return monthly;
    case Kind::Hour:
        return hourly;
    case Kind::Traffic:
        return traffic;
    }
    throw std::invalid_argument("Неизвестный тип тарифа.");
}

std::int64_t TariffCalculator::calculate(std::int64_t rate, int entered) const
{
    return createStrategy()->amount(rate, entered);
}
