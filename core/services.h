#pragma once
#include "storage.h"

class PaymentService
{
  public:
    explicit PaymentService(IStorage& storage) : store(storage) {}
    void pay(const std::string& account, std::int64_t amount, const std::string& method);

  private:
    IStorage& store;
};

class BillingService
{
  public:
    explicit BillingService(IStorage& storage) : store(storage) {}
    static std::int64_t calculate(const Tariff& plan, int hundredths);
    void charge(const UsageRecord& record, const Tariff& expected);
    int chargeMonthly(Date month);

  private:
    IStorage& store;
    bool apply(const UsageRecord& record, const Tariff& expected, bool skipBilled);
};
