#include "billing_api.h"
#include "facade.h"
#include "sqlite_storage.h"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <memory>

#define REQUIRE(x)                                                                                           \
    if (!(x))                                                                                                \
    throw std::runtime_error(#x)
namespace
{
std::string value;
void balance(int n, const char* const* row)
{
    if (n == 8)
        value = row[3];
}
void total(int n, const char* const* row)
{
    if (n == 4)
        value = row[1];
}
} // namespace
int main()
{
    using namespace std::chrono;
    std::string file = "cross-" + std::to_string(steady_clock::now().time_since_epoch().count()) + ".sqlite";
    try
    {
        {
            SQLiteStorage s(file);
            BillingFacade app(s);
            app.saveTariff({0, "Часы", 100, 1250, Kind::Hour});
            app.saveSubscriber({"0015", "Анна", 1}, false);
            app.pay("0015", 10000, "Перевод");
        }
        {
            std::unique_ptr<BillingHandle, decltype(&billing_close)> db(billing_open(file.c_str()),
                                                                        billing_close);
            auto h = db.get();
            REQUIRE(h);
            REQUIRE(!billing_rows(h, 1, "", "", balance) && value == "100,00");
            int64_t result{};
            REQUIRE(!billing_preview(1, 1250, 275, &result) && result == 3438);
            REQUIRE(!billing_charge(h, "0015", "2026-01-01", 275, 1, "Часы", 1250, 1));
            REQUIRE(billing_charge(h, "0015", "2026-01-01", 275, 1, "Часы", 1250, 1) != 0);
            REQUIRE(std::string(billing_error()).find("месяц") != std::string::npos);
            REQUIRE(!billing_rows(h, 3, "2000-01-01", "9999-12-31", total) && value == "34,38");
        }
        {
            SQLiteStorage reopened(file);
            REQUIRE(reopened.subscribers().front().balanceKopecks == 6562);
            REQUIRE(reopened.history().size() == 2);
        }
        std::filesystem::remove(file);
        std::cout << "100.00 - 34.38 = 65.62\n";
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what();
        return 1;
    }
}
