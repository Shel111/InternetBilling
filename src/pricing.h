#pragma once
#include "domain.h"
#include <memory>

class PricingStrategy {
public:
    virtual ~PricingStrategy() = default;
    virtual QString unit() const = 0;
    virtual int quantity(int entered) const = 0;
    qint64 amount(qint64 rate, int entered) const;
};

class TariffCalculator {
public:
    virtual ~TariffCalculator() = default;
    virtual std::unique_ptr<PricingStrategy> createStrategy() const = 0;
    qint64 calculate(qint64 rate, int entered) const;
    static const TariffCalculator &forKind(Kind kind);
};

class ServiceState {
public:
    virtual ~ServiceState() = default;
    virtual QString title() const = 0;
    virtual bool allowsCharge() const = 0;
    static const ServiceState &forBalance(qint64 balance);
};
