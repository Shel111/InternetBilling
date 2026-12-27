#pragma once
#include "services.h"
#include <functional>
#include <map>

class BillingFacade
{
  public:
    explicit BillingFacade(IStorage& source) : storage(source), payments(source), billing(source) {}
    BillingFacade(const BillingFacade&) = delete;
    BillingFacade& operator=(const BillingFacade&) = delete;
    auto tariffs() const { return storage.tariffs(); }
    auto subscribers() const { return storage.subscribers(); }
    auto history() const { return storage.history(); }
    void saveTariff(const Tariff&);
    void saveSubscriber(const Subscriber&, bool editing);
    void pay(const std::string&, std::int64_t, const std::string&);
    void charge(const UsageRecord&, const Tariff&);
    int chargeMonthly(Date);

    using Token = std::size_t;
    Token subscribe(std::function<void()> callback);
    void unsubscribe(Token token) { observers.erase(token); }

  private:
    void notify() noexcept;
    IStorage& storage;
    PaymentService payments;
    BillingService billing;
    Token next = 0;
    std::map<Token, std::function<void()>> observers;
};
