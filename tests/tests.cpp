#include "pricing.h"
#include "state.h"
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include "report.h"
#include "services.h"
#include "util.h"
#include <fstream>
#include "facade.h"
#include "sqlite_storage.h"
#include "sqlite3.h"

using Test = void (*)();
std::map<std::string, Test> tests;
#define CASE(name)                                                                                           \
    void name();                                                                                             \
    const auto reg_##name = tests.emplace(#name, &name);                                                     \
    void name()
#define CHECK(expr)                                                                                          \
    do                                                                                                       \
    {                                                                                                        \
        if (!(expr))                                                                                         \
            throw std::runtime_error(#expr);                                                                 \
    } while (false)

template <class Error, class F> void rejects(F action)
{
    try
    {
        action();
    }
    catch (const Error&)
    {
        return;
    }
    throw std::runtime_error("Expected exception was not thrown");
}

int main(int argc, char** argv)
{
    try
    {
        if (argc == 2)
            tests.at(argv[1])();
        else
            for (auto [name, run] : tests)
            {
                std::cout << name << '\n';
                run();
            }
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}

auto price(Kind k, std::int64_t rate, int quantity)
{
    return TariffCalculator::forKind(k).calculate(rate, quantity);
}
CASE(monthly_fixed)
{
    CHECK(price(Kind::Monthly, 55025, 0) == 55025);
}
CASE(monthly_ignores_volume)
{
    CHECK(price(Kind::Monthly, 1, 737) == 1);
}
CASE(hour_fraction)
{
    CHECK(price(Kind::Hour, 1250, 275) == 3438);
}
CASE(hour_zero)
{
    CHECK(price(Kind::Hour, 1250, 0) == 0);
}
CASE(round_down)
{
    CHECK(price(Kind::Traffic, 1, 49) == 0);
}
CASE(round_half)
{
    CHECK(price(Kind::Hour, 1, 50) == 1);
}
CASE(round_above)
{
    CHECK(price(Kind::Traffic, 1, 51) == 1);
}
CASE(traffic_fraction)
{
    CHECK(price(Kind::Traffic, 320, 125) == 400);
}
CASE(free_tariff)
{
    CHECK(price(Kind::Hour, 0, 999) == 0);
}
CASE(max_product)
{
    CHECK(price(Kind::Traffic, 99999999, 99999999) == 99999998000000LL);
}
CASE(negative_volume)
{
    rejects<std::invalid_argument>([] { price(Kind::Hour, 500, -1); });
}
CASE(large_volume)
{
    rejects<std::invalid_argument>([] { price(Kind::Traffic, 500, 100000000); });
}
CASE(negative_rate)
{
    rejects<std::invalid_argument>([] { price(Kind::Monthly, -1, 100); });
}
CASE(large_rate)
{
    rejects<std::invalid_argument>([] { price(Kind::Hour, 100000000, 100); });
}
CASE(unknown_plan)
{
    rejects<std::invalid_argument>([] { price(Kind(8), 0, 100); });
}
CASE(month_unit)
{
    CHECK(TariffCalculator::forKind(Kind::Monthly).createStrategy()->unit() == "мес.");
}
CASE(hour_unit)
{
    CHECK(TariffCalculator::forKind(Kind::Hour).createStrategy()->unit() == "ч");
}
CASE(traffic_unit)
{
    CHECK(TariffCalculator::forKind(Kind::Traffic).createStrategy()->unit() == "ГБ");
}
CASE(zero_active)
{
    CHECK(ServiceState::forBalance(0).allowsCharge());
}
CASE(debt_blocks)
{
    CHECK(!ServiceState::forBalance(-1).allowsCharge());
}
CASE(positive_active)
{
    CHECK(ServiceState::forBalance(1).title() == "Активен");
}
CASE(blocked_label)
{
    CHECK(ServiceState::forBalance(-100).title() == "Заблокирован");
}
using namespace std::chrono;
constexpr auto jan = 2026y / 1 / 1;
constexpr auto feb = 2026y / 2 / 1;
constexpr auto mar = 2026y / 3 / 1;
CASE(iso_leap)
{
    CHECK(iso(2024y / 2 / 29) == "2024-02-29");
}
CASE(invalid_day)
{
    CHECK(!readDate("2026-02-29").ok());
}
CASE(short_date)
{
    CHECK(!readDate("2026-01").ok());
}
CASE(invalid_iso)
{
    rejects<std::invalid_argument>([] { iso(2026y / 13 / 1); });
}
CASE(negative_penny)
{
    CHECK(decimal(-1, ',') == "-0,01");
}
CASE(decimal_min)
{
    CHECK(decimal(INT64_MIN) == "-92233720368547758.08");
}
CASE(decimal_positive)
{
    CHECK(decimal(70000) == "700.00");
}
CASE(trim_method)
{
    CHECK(trim("\t Карта  ") == "Карта");
}
CASE(preview_price)
{
    CHECK(BillingService::calculate({1, "A", 1, 500, Kind::Hour}, 150) == 750);
}
CASE(single_day)
{
    CHECK(Report::build({}, {}, jan, jan).buckets.size() == 1);
}
CASE(two_weeks)
{
    CHECK(Report::build({}, {}, jan, 2026y / 1 / 14).buckets.size() == 14);
}
CASE(fifteen_days)
{
    CHECK(Report::build({}, {}, jan, 2026y / 1 / 15).buckets.size() == 8);
}
CASE(month_buckets)
{
    CHECK(Report::build({}, {}, jan, 2026y / 1 / 31).buckets.size() == 11);
}
CASE(last_day)
{
    CHECK(Report::build({}, {}, jan, mar).buckets.back().last == mar);
}
CASE(reversed_range)
{
    rejects<std::invalid_argument>([] { Report::build({}, {}, feb, jan); });
}
CASE(invalid_range)
{
    rejects<std::invalid_argument>([] { Report::build({}, {}, Date{}, jan); });
}

Report sample()
{
    return Report::build({{"01", "Иван", 1, -50}, {"02", "Анна", 2, 100}},
                         {{"01", "2026-01-01T00:00:00", "", "", 200, 200},
                          {"01", "2026-01-31T23:59:59", "2025-12", "", -250, -50},
                          {"02", "2026-02-01", "", "", 500, 600}},
                         jan, 2026y / 1 / 31);
}
CASE(report_debt)
{
    CHECK(sample().debt == 50);
}
CASE(report_blocked)
{
    CHECK(sample().blocked == 1);
}
CASE(report_created_not_period)
{
    CHECK(sample().charged == 250);
}
CASE(report_excludes_future)
{
    CHECK(sample().paid == 200);
}
CASE(inactive_account_visible)
{
    CHECK(sample().rows.at(1).paid == 0);
}
CASE(report_boundaries)
{
    CHECK(sample().buckets.front().paid == 200 && sample().buckets.back().charged == 250);
}
CASE(unknown_account)
{
    CHECK(Report::build({}, {{"x", "2026-01-01", "", "", 1, 1}}, jan, jan).paid == 0);
}
CASE(sum_overflow)
{
    rejects<std::overflow_error>(
        [] { Report::build({{"x", "", 1, -INT64_MAX}, {"y", "", 1, -1}}, {}, jan, jan); });
}
CASE(csv_cannot_write)
{
    rejects<std::runtime_error>([] { sample().saveCsv("missing-folder/invalid.csv"); });
}
CASE(csv_escaping)
{
    auto r = sample();
    r.rows[0].name = "=1+1";
    r.rows[1].name = "Анна; \"А\"";
    const auto p = std::filesystem::temp_directory_path() /
                   ("billing-" + std::to_string(steady_clock::now().time_since_epoch().count()) + ".csv");
    r.saveCsv(p);
    std::ifstream in(p, std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)), {});
    in.close();
    std::filesystem::remove(p);
    CHECK(text.find("\"'=1+1\";2,00;2,50;-0,50") != std::string::npos);
    CHECK(text.find("\"Анна; \"\"А\"\"\"") != std::string::npos);
}

struct Fixture
{
    SQLiteStorage store;
    BillingFacade app{store};
    Tariff plan;
    Fixture(Kind kind = Kind::Monthly, std::int64_t rate = 500, std::string path = ":memory:") : store(path)
    {
        app.saveTariff({0, "Дом", 100, rate, kind});
        plan = app.tariffs().front();
        app.saveSubscriber({"001", "О'Нил Анна", plan.id}, false);
    }
    Subscriber person() { return app.subscribers().front(); }
    void charge(Date date = jan, int amount = 100) { app.charge({"001", date, amount}, plan); }
    void pay(std::int64_t n = 500) { app.pay("001", n, "Карта"); }
};
CASE(empty_database)
{
    SQLiteStorage s(":memory:");
    CHECK(s.history().empty() && s.tariffs().empty() && s.subscribers().empty());
}
CASE(empty_path)
{
    rejects<std::invalid_argument>([] { SQLiteStorage s(""); });
}
CASE(blank_plan)
{
    Fixture f;
    rejects<std::invalid_argument>([&] { f.app.saveTariff({0, " ", 1, 0}); });
}
CASE(zero_speed)
{
    Fixture f;
    rejects<std::invalid_argument>([&] { f.app.saveTariff({0, "A", 0, 0}); });
}
CASE(bad_kind)
{
    Fixture f;
    rejects<std::invalid_argument>([&] { f.app.saveTariff({0, "A", 10, 0, Kind(9)}); });
}
CASE(duplicate_name)
{
    Fixture f;
    rejects<std::runtime_error>([&] { f.app.saveTariff({0, " Дом ", 1, 20}); });
}
CASE(rate_change)
{
    Fixture f;
    f.plan.rateKopecks = 123;
    f.app.saveTariff(f.plan);
    f.charge();
    CHECK(f.person().balanceKopecks == -123);
}
CASE(invalid_update)
{
    Fixture f;
    f.plan.rateKopecks = -1;
    rejects<std::invalid_argument>([&] { f.app.saveTariff(f.plan); });
}
CASE(missing_plan_edit)
{
    Fixture f;
    f.plan.id = 99;
    rejects<std::runtime_error>([&] { f.app.saveTariff(f.plan); });
}
CASE(empty_name)
{
    Fixture f;
    rejects<std::invalid_argument>([&] { f.app.saveSubscriber({"2", " ", 1}, false); });
}
CASE(empty_account)
{
    Fixture f;
    rejects<std::invalid_argument>([&] { f.app.saveSubscriber({" ", "А", 1}, false); });
}
CASE(unknown_plan_fk)
{
    Fixture f;
    rejects<std::runtime_error>([&] { f.app.saveSubscriber({"2", "А", 99}, false); });
}
CASE(duplicate_account)
{
    Fixture f;
    rejects<std::runtime_error>([&] { f.app.saveSubscriber({"001", "Б", 1}, false); });
    CHECK(f.app.subscribers().size() == 1);
}
CASE(cyrillic_quotes)
{
    Fixture f;
    CHECK(f.person().fullName == "О'Нил Анна");
}
CASE(leading_zeroes)
{
    Fixture f;
    f.app.saveSubscriber({"1", "А", 1}, false);
    CHECK(f.app.subscribers().size() == 2);
}
CASE(registration_date)
{
    Fixture f;
    CHECK(f.person().registered.ok());
}
CASE(stale_card_balance)
{
    Fixture f;
    auto s = f.person();
    f.pay();
    s.phone = "321";
    f.app.saveSubscriber(s, true);
    CHECK(f.person().balanceKopecks == 500 && f.person().phone == "321");
}
CASE(archive_blocks_new)
{
    Fixture f;
    f.plan.archived = true;
    f.app.saveTariff(f.plan);
    rejects<std::runtime_error>([&] { f.app.saveSubscriber({"2", "Иван", 1}, false); });
}
CASE(archive_keeps_old)
{
    Fixture f;
    f.plan.archived = true;
    f.app.saveTariff(f.plan);
    f.app.saveSubscriber(f.person(), true);
    f.charge();
    CHECK(f.person().balanceKopecks == -500);
}
CASE(unarchive)
{
    Fixture f;
    f.plan.archived = true;
    f.app.saveTariff(f.plan);
    f.plan.archived = false;
    f.app.saveTariff(f.plan);
    f.app.saveSubscriber({"2", "Иван", 1}, false);
    CHECK(f.app.subscribers().size() == 2);
}
CASE(payment_zero)
{
    Fixture f;
    rejects<std::invalid_argument>([&] { f.pay(0); });
}
CASE(payment_negative)
{
    Fixture f;
    rejects<std::invalid_argument>([&] { f.pay(-1); });
}
CASE(payment_max)
{
    Fixture f;
    f.pay(99999999);
    CHECK(f.person().balanceKopecks == 99999999);
}
CASE(payment_excess)
{
    Fixture f;
    rejects<std::invalid_argument>([&] { f.pay(100000000); });
}
CASE(payment_blank_method)
{
    Fixture f;
    rejects<std::invalid_argument>([&] { f.app.pay("001", 100, " "); });
}
CASE(payment_unknown_account)
{
    Fixture f;
    rejects<std::invalid_argument>([&] { f.app.pay("99", 1, "Карта"); });
    CHECK(f.app.history().empty());
}
CASE(two_payments)
{
    Fixture f;
    f.pay();
    f.pay();
    CHECK(f.app.history().size() == 2 && f.person().balanceKopecks == 1000);
}
CASE(payment_details)
{
    Fixture f;
    f.pay();
    auto o = f.app.history().front();
    CHECK(o.period.empty() && o.detail == "Карта" && o.amount == 500);
}
CASE(invalid_month)
{
    Fixture f;
    rejects<std::invalid_argument>([&] { f.charge(2026y / 2 / 30); });
}
CASE(hours_ledger)
{
    Fixture f(Kind::Hour, 1250);
    f.pay(10000);
    f.charge(jan, 275);
    CHECK(f.person().balanceKopecks == 6562 && f.app.history().front().amount == -3438);
}
CASE(traffic_ledger)
{
    Fixture f(Kind::Traffic, 320);
    f.charge(jan, 125);
    CHECK(f.app.history().front().balanceAfter == -400);
}
CASE(free_closes_period)
{
    Fixture f(Kind::Traffic);
    f.charge(jan, 0);
    CHECK(f.app.history().front().period == "2026-01");
    rejects<std::runtime_error>([&] { f.charge(); });
}
CASE(duplicate_month)
{
    Fixture f;
    f.pay(2000);
    f.charge();
    rejects<std::runtime_error>([&] { f.charge(2026y / 1 / 31); });
    CHECK(f.person().balanceKopecks == 1500);
}
CASE(year_matters)
{
    Fixture f;
    f.pay();
    f.charge();
    f.charge(2027y / 1 / 1);
    CHECK(f.person().balanceKopecks == -500);
}
CASE(debt_stops_charge)
{
    Fixture f;
    f.charge();
    f.pay(499);
    rejects<std::runtime_error>([&] { f.charge(feb); });
}
CASE(debt_cleared)
{
    Fixture f;
    f.charge();
    f.pay();
    f.charge(feb);
    CHECK(f.app.history().size() == 3);
}
CASE(stale_price)
{
    Fixture f;
    auto p = f.plan;
    ++p.rateKopecks;
    f.app.saveTariff(p);
    rejects<std::runtime_error>([&] { f.charge(); });
    CHECK(f.app.history().empty());
}
CASE(stale_name)
{
    Fixture f;
    auto p = f.plan;
    p.name = "Новый";
    f.app.saveTariff(p);
    rejects<std::runtime_error>([&] { f.charge(); });
}
CASE(plan_switch_duplicate)
{
    Fixture f;
    f.pay();
    f.charge();
    f.app.saveTariff({0, "Новый", 100, 100, Kind::Hour});
    auto s = f.person();
    s.tariffId = 2;
    f.app.saveSubscriber(s, true);
    rejects<std::runtime_error>([&] { f.app.charge({"001", jan, 150}, f.app.tariffs().back()); });
}
CASE(batch_skips_variable)
{
    Fixture f(Kind::Hour);
    CHECK(f.app.chargeMonthly(jan) == 0);
}
CASE(batch_skips_debt)
{
    Fixture f;
    f.charge();
    CHECK(f.app.chargeMonthly(feb) == 0);
}
CASE(batch_invalid)
{
    Fixture f;
    rejects<std::invalid_argument>([&] { f.app.chargeMonthly(Date{}); });
}
CASE(batch_repeat)
{
    Fixture f;
    f.pay(5000);
    CHECK(f.app.chargeMonthly(jan) == 1);
    CHECK(f.app.chargeMonthly(jan) == 0);
}
CASE(observer_batch_once)
{
    Fixture f;
    f.app.saveSubscriber({"002", "Б", 1}, false);
    int n = 0;
    f.app.subscribe([&] { ++n; });
    CHECK(f.app.chargeMonthly(jan) == 2);
    CHECK(f.app.chargeMonthly(jan) == 0);
    CHECK(n == 1);
}
CASE(observer_unsubscribe)
{
    Fixture f;
    int n = 0;
    auto token = f.app.subscribe([&] { ++n; });
    f.pay();
    f.app.unsubscribe(token);
    f.pay();
    CHECK(n == 1);
}
CASE(observer_failure)
{
    Fixture f;
    int n = 0;
    f.app.subscribe([&] { ++n; });
    rejects<std::invalid_argument>([&] { f.pay(-1); });
    CHECK(n == 0);
}
CASE(observer_exception)
{
    Fixture f;
    int n = 0;
    f.app.subscribe([] { throw 1; });
    f.app.subscribe([&] { ++n; });
    f.pay();
    CHECK(n == 1 && f.person().balanceKopecks == 500);
}

struct TempDatabase
{
    std::string name =
        "billing-test-" + std::to_string(steady_clock::now().time_since_epoch().count()) + ".sqlite";
    ~TempDatabase()
    {
        std::error_code ec;
        std::filesystem::remove(name, ec);
    }
    void sql(const char* query)
    {
        sqlite3* db = nullptr;
        CHECK(sqlite3_open(name.c_str(), &db) == SQLITE_OK);
        auto rc = sqlite3_exec(db, query, nullptr, nullptr, nullptr);
        sqlite3_close(db);
        CHECK(rc == SQLITE_OK);
    }
};
CASE(persistence)
{
    TempDatabase tmp;
    {
        Fixture f(Kind::Monthly, 500, tmp.name);
        f.pay(12345);
    }
    SQLiteStorage reopened(tmp.name);
    CHECK(reopened.subscribers().front().balanceKopecks == 12345);
    CHECK(reopened.history().front().account == "001");
}
CASE(legacy_migration)
{
    TempDatabase tmp;
    tmp.sql(
        "CREATE TABLE tariffs(id INTEGER PRIMARY KEY,name TEXT UNIQUE,speed INTEGER,fee INTEGER);"
        "CREATE TABLE subscribers(account TEXT PRIMARY KEY,full_name TEXT,tariff_id INTEGER,balance INTEGER);"
        "INSERT INTO tariffs VALUES(1,'Дом',100,55555);INSERT INTO subscribers VALUES('001','Анна',1,2300);");
    SQLiteStorage s(tmp.name);
    CHECK(s.tariffs().front().kind == Kind::Monthly && s.subscribers().front().balanceKopecks == 2300);
    CHECK(!s.subscribers().front().registered.ok());
}
CASE(newer_schema_refused)
{
    TempDatabase tmp;
    tmp.sql("PRAGMA user_version=9");
    rejects<std::runtime_error>([&] { SQLiteStorage s(tmp.name); });
}
CASE(rollback)
{
    TempDatabase tmp;
    Fixture f(Kind::Monthly, 500, tmp.name);
    tmp.sql("CREATE TRIGGER fail BEFORE INSERT ON usage_records BEGIN SELECT RAISE(ABORT,'test'); END");
    rejects<std::runtime_error>([&] { f.charge(); });
    CHECK(f.person().balanceKopecks == 0 && f.app.history().empty());
    tmp.sql("DROP TRIGGER fail");
    f.charge();
    CHECK(f.person().balanceKopecks == -500);
}
CASE(batch_rollback)
{
    TempDatabase tmp;
    Fixture f(Kind::Monthly, 500, tmp.name);
    f.app.saveSubscriber({"002", "Б", 1}, false);
    tmp.sql("CREATE TRIGGER fail BEFORE INSERT ON operations WHEN NEW.account='002' BEGIN SELECT "
            "RAISE(ABORT,'test'); END");
    rejects<std::runtime_error>([&] { f.app.chargeMonthly(jan); });
    CHECK(f.person().balanceKopecks == 0 && f.app.history().empty());
}
CASE(balance_limit)
{
    TempDatabase tmp;
    Fixture f(Kind::Monthly, 500, tmp.name);
    tmp.sql("UPDATE subscribers SET balance=900000000000000");
    rejects<std::overflow_error>([&] { f.pay(1); });
    CHECK(f.app.history().empty());
}
CASE(usage_snapshot)
{
    TempDatabase tmp;
    Fixture f(Kind::Hour, 1250, tmp.name);
    f.charge(jan, 275);
    f.plan.rateKopecks = 900;
    f.app.saveTariff(f.plan);
    tmp.sql("CREATE TEMP TABLE verify(ok INT NOT NULL CHECK(ok=1));"
            "INSERT INTO verify SELECT count(*) FROM usage_records WHERE rate=1250 AND hundredths=275 AND "
            "kind=1");
}
CASE(normalized_name)
{
    Fixture f;
    auto s = f.person();
    s.fullName = "  О'Нил    Анна  ";
    f.app.saveSubscriber(s, true);
    CHECK(f.person().fullName == "О'Нил Анна");
}
