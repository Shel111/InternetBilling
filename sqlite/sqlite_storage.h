#pragma once
#include "storage.h"

struct sqlite3;
class SQLiteStorage final : public IStorage
{
  public:
    explicit SQLiteStorage(const std::string& path);
    ~SQLiteStorage() override;
    SQLiteStorage(const SQLiteStorage&) = delete;
    SQLiteStorage& operator=(const SQLiteStorage&) = delete;

    void addTariff(const Tariff&) override;
    void updateTariff(const Tariff&) override;
    void addSubscriber(const Subscriber&) override;
    void updateSubscriber(const Subscriber&) override;
    std::vector<Tariff> tariffs() const override;
    std::vector<Subscriber> subscribers() const override;
    std::vector<Operation> history() const override;

  private:
    sqlite3* db = nullptr;
    void initialize();
    void validate(const Subscriber&, bool editing) const;
    std::unique_ptr<Transaction> beginTransaction() override;
    bool billed(const std::string&, const std::string&) const override;
    std::int64_t checkedBalance(const std::string&, const Tariff&) const override;
    std::int64_t post(const std::string&, std::int64_t, const std::string&, const std::string&) override;
    void recordUsage(std::int64_t, const Tariff&, int) override;
};
