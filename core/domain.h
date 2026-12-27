#pragma once
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

using Date = std::chrono::year_month_day;

enum class Kind
{
    Monthly,
    Hour,
    Traffic
};

struct Tariff
{
    int id{};
    std::string name;
    int speedMbps{};
    std::int64_t rateKopecks{}; // цена единицы в копейках, для абонентского тарифа — месяца
    Kind kind = Kind::Monthly;
    bool archived = false;
};

struct Subscriber
{
    std::string account;
    std::string fullName;
    int tariffId{};
    std::int64_t balanceKopecks = 0;
    std::string phone, address;
    Date registered{};
};

struct Operation
{
    std::string account, created, period, detail;
    std::int64_t amount{}, balanceAfter{};
};

struct UsageRecord
{
    std::string account;
    Date month;
    int hundredths{};
};
