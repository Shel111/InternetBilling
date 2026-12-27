#pragma once
#include "domain.h"
#include <memory>

class Transaction
{
  public:
    virtual ~Transaction() = default; // Без commit реализация отменяет изменения.
    virtual void commit() = 0;
};

class IStorage
{
  public:
    virtual ~IStorage() = default;
    virtual void addTariff(const Tariff&) = 0;
    virtual void updateTariff(const Tariff&) = 0;
    virtual void addSubscriber(const Subscriber&) = 0;
    virtual void updateSubscriber(const Subscriber&) = 0;
    virtual std::vector<Tariff> tariffs() const = 0;
    virtual std::vector<Subscriber> subscribers() const = 0;
    virtual std::vector<Operation> history() const = 0;

  private:
    friend class PaymentService;
    friend class BillingService;
    virtual std::unique_ptr<Transaction> beginTransaction() = 0;
    virtual bool billed(const std::string&, const std::string&) const = 0;
    virtual std::int64_t checkedBalance(const std::string&, const Tariff&) const = 0;
    virtual std::int64_t post(const std::string&, std::int64_t, const std::string&,
                              const std::string& period = {}) = 0;
    virtual void recordUsage(std::int64_t, const Tariff&, int) = 0;
};
