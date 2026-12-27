#include "billing_api.h"
#include "sqlite_storage.h"
#include "facade.h"
#include "state.h"
#include "report.h"
#include "util.h"
#include <cstdio>

struct BillingHandle
{
    SQLiteStorage store;
    BillingFacade app{store};
    explicit BillingHandle(const std::string& path) : store(path) {}
};

namespace
{
thread_local char lastError[2048]{};
template <class F> int protect(F f) noexcept
{
    lastError[0] = 0;
    try
    {
        f();
        return 0;
    }
    catch (const std::exception& e)
    {
        std::snprintf(lastError, sizeof lastError, "%s", e.what());
    }
    catch (...)
    {
        std::snprintf(lastError, sizeof lastError, "Ошибка библиотеки");
    }
    return -1;
}
std::string str(const char* s)
{
    if (!s)
        throw std::invalid_argument("Строка не задана.");
    return s;
}
BillingFacade& app(BillingHandle* handle)
{
    if (!handle)
        throw std::invalid_argument("База не открыта.");
    return handle->app;
}
void emitRow(ReceiveRow send, std::initializer_list<std::string> values)
{
    std::vector<const char*> ptrs;
    for (const auto& v : values)
        ptrs.push_back(v.c_str());
    send(static_cast<int>(ptrs.size()), ptrs.data());
}
Report report(BillingHandle* h, const char* from, const char* to)
{
    return Report::build(app(h).subscribers(), app(h).history(), readDate(str(from)), readDate(str(to)));
}
} // namespace

BillingHandle* billing_open(const char* path)
{
    BillingHandle* handle = nullptr;
    protect([&] { handle = new BillingHandle(str(path)); });
    return handle;
}
void billing_close(BillingHandle* handle)
{
    delete handle;
}
const char* billing_error()
{
    return lastError;
}

int billing_rows(BillingHandle* h, int table, const char* from, const char* to, ReceiveRow send)
{
    using std::to_string;
    return protect(
        [&]
        {
            if (!send)
                throw std::invalid_argument("Отсутствует получатель данных.");
            switch (table)
            {
            case 0:
                for (const auto& t : app(h).tariffs())
                    emitRow(send, {to_string(t.id), t.name, to_string(t.speedMbps), to_string(t.rateKopecks),
                                   to_string(int(t.kind)), to_string(t.archived)});
                break;
            case 1:
                for (const auto& s : app(h).subscribers())
                    emitRow(send,
                            {s.account, s.fullName, to_string(s.tariffId), decimal(s.balanceKopecks, ','),
                             ServiceState::forBalance(s.balanceKopecks).title(), s.phone, s.address,
                             s.registered.ok() ? iso(s.registered) : ""});
                break;
            case 2:
                for (const auto& o : app(h).history())
                    emitRow(send, {o.created, o.account, o.period.empty() ? "Платёж" : "Начисление",
                                   decimal(o.amount, ','), decimal(o.balanceAfter, ','), o.period, o.detail});
                break;
            case 3:
            {
                auto r = report(h, from, to);
                emitRow(send, {decimal(r.paid, ','), decimal(r.charged, ','), decimal(r.debt, ','),
                               to_string(r.blocked)});
                for (const auto& s : r.rows)
                    emitRow(send, {s.account, s.name, decimal(s.paid, ','), decimal(s.charged, ','),
                                   decimal(s.balance, ','), ServiceState::forBalance(s.balance).title()});
                break;
            }
            default:
                throw std::invalid_argument("Неизвестный список.");
            }
        });
}
int billing_tariff(BillingHandle* h, int id, const char* name, int speed, int64_t rate, int kind,
                   int archived)
{
    return protect([&] { app(h).saveTariff({id, str(name), speed, rate, Kind(kind), archived != 0}); });
}
int billing_person(BillingHandle* h, const char* number, const char* name, int tariff, const char* phone,
                   const char* address, int edit)
{
    return protect(
        [&]
        { app(h).saveSubscriber({str(number), str(name), tariff, 0, str(phone), str(address)}, edit != 0); });
}
int billing_pay(BillingHandle* h, const char* account, int64_t amount, const char* method)
{
    return protect([&] { app(h).pay(str(account), amount, str(method)); });
}
int billing_charge(BillingHandle* h, const char* account, const char* date, int volume, int id,
                   const char* name, int64_t rate, int kind)
{
    return protect(
        [&]
        {
            app(h).charge({str(account), readDate(str(date)), volume}, {id, str(name), 0, rate, Kind(kind)});
        });
}
int billing_preview(int kind, int64_t rate, int volume, int64_t* result)
{
    return protect(
        [&]
        {
            if (!result)
                throw std::invalid_argument("Пустой указатель.");
            *result = BillingService::calculate({0, "", 0, rate, Kind(kind)}, volume);
        });
}
int billing_batch(BillingHandle* h, const char* date, int* count)
{
    return protect(
        [&]
        {
            if (!count)
                throw std::invalid_argument("Пустой указатель.");
            *count = app(h).chargeMonthly(readDate(str(date)));
        });
}
int billing_csv(BillingHandle* h, const char* from, const char* to, const char* path)
{
    return protect(
        [&]
        {
            auto s = str(path);
            report(h, from, to).saveCsv(std::filesystem::u8path(s));
        });
}
