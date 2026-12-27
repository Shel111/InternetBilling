#pragma once
#include "domain.h"
#include <memory>

class PricingStrategy
{
  public:
    virtual ~PricingStrategy() = default;
    virtual std::string unit() const = 0;
    virtual int quantity(int entered) const = 0;
    std::int64_t amount(std::int64_t rate, int entered) const;
};

class TariffCalculator
{
  public:
    virtual ~TariffCalculator() = default;
    virtual std::unique_ptr<PricingStrategy> createStrategy() const = 0;
    std::int64_t calculate(std::int64_t rate, int entered) const;
    static const TariffCalculator& forKind(Kind kind);
};
