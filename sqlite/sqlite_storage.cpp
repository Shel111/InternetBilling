#include "sqlite_storage.h"
#include "sqlite3.h"
#include "util.h"
#include <algorithm>
#include <limits>

namespace
{
[[noreturn]] void fail(sqlite3* db)
{
    switch (sqlite3_extended_errcode(db))
    {
    case SQLITE_CONSTRAINT_PRIMARYKEY:
    case SQLITE_CONSTRAINT_UNIQUE:
        throw std::runtime_error("Дублирование записи. Проверьте имя тарифа, номер счёта или месяц.");
    case SQLITE_BUSY:
        throw std::runtime_error("База занята. Повторите операцию.");
    default:
        throw std::runtime_error(sqlite3_errmsg(db));
    }
}

void run(sqlite3* db, const char* sql)
{
    if (sqlite3_exec(db, sql, nullptr, nullptr, nullptr) != SQLITE_OK)
        fail(db);
}

class SQLiteTransaction final : public Transaction
{
    sqlite3* db;
    bool committed = false;

  public:
    explicit SQLiteTransaction(sqlite3* db) : db(db) { run(db, "BEGIN IMMEDIATE"); }
    SQLiteTransaction(const SQLiteTransaction&) = delete;
    SQLiteTransaction& operator=(const SQLiteTransaction&) = delete;
    void commit() override
    {
        run(db, "COMMIT");
        committed = true;
    }
    ~SQLiteTransaction() override
    {
        if (!committed)
            sqlite3_exec(db, "ROLLBACK", nullptr, nullptr, nullptr);
    }
};

class Statement
{
    sqlite3* db;
    sqlite3_stmt* stmt = nullptr;
    void check(int rc)
    {
        if (rc != SQLITE_OK)
            fail(db);
    }
    void bind(int i, const std::string& s)
    {
        check(sqlite3_bind_text(stmt, i, s.c_str(), -1, SQLITE_TRANSIENT));
    }
    void bind(int i, std::int64_t n) { check(sqlite3_bind_int64(stmt, i, n)); }

  public:
    Statement(sqlite3* db, const char* sql) : db(db)
    {
        check(sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr));
    }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;
    ~Statement() { sqlite3_finalize(stmt); }
    template <class... Args> Statement& params(const Args&... args)
    {
        int i = 0;
        (bind(++i, args), ...);
        return *this;
    }
    bool next()
    {
        const auto rc = sqlite3_step(stmt);
        if (rc == SQLITE_ROW)
            return true;
        if (rc == SQLITE_DONE)
            return false;
        fail(db);
    }
    std::int64_t number(int i) const { return sqlite3_column_int64(stmt, i); }
    std::string text(int i) const
    {
        auto p = sqlite3_column_text(stmt, i);
        return p ? reinterpret_cast<const char*>(p) : "";
    }
};

std::string fullName(const std::string& value)
{
    std::string result;
    bool gap = false;
    for (char c : trim(value))
    {
        if (std::string_view(" \t\n\r\f\v").find(c) != std::string_view::npos)
            gap = true;
        else
        {
            if (gap)
                result += ' ';
            result += c;
            gap = false;
        }
    }
    return result;
}

void validateTariff(const Tariff& t)
{
    if (trim(t.name).empty() || t.speedMbps <= 0 || t.rateKopecks < 0 || t.rateKopecks > 99999999 ||
        int(t.kind) < 0 || int(t.kind) > 2)
        throw std::invalid_argument("Проверьте название, скорость, тип и цену тарифа.");
}
} // namespace

SQLiteStorage::SQLiteStorage(const std::string& path)
{
    try
    {
        if (path.empty())
            throw std::invalid_argument("Не задан путь к базе.");
        if (sqlite3_open(path.c_str(), &db) != SQLITE_OK)
            fail(db);
        sqlite3_busy_timeout(db, 3000);
        initialize();
    }
    catch (...)
    {
        sqlite3_close(db);
        throw;
    }
}
SQLiteStorage::~SQLiteStorage()
{
    sqlite3_close(db);
}

std::unique_ptr<Transaction> SQLiteStorage::beginTransaction()
{
    return std::make_unique<SQLiteTransaction>(db);
}

void SQLiteStorage::initialize()
{
    run(db, "PRAGMA foreign_keys=ON");
    int version;
    {
        Statement s(db, "PRAGMA user_version");
        if (!s.next())
            fail(db);
        version = int(s.number(0));
    }
    if (version > 2)
        throw std::runtime_error("База создана более новой версией.");
    if (version == 2)
        return;
    auto transaction = beginTransaction();
    run(db, "CREATE TABLE IF NOT EXISTS tariffs ("
            "id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE CHECK(length(trim(name))>0), "
            "speed INTEGER NOT NULL CHECK(speed>0), fee INTEGER NOT NULL CHECK(fee>=0))");
    run(db, "CREATE TABLE IF NOT EXISTS subscribers ("
            "account TEXT PRIMARY KEY NOT NULL CHECK(length(trim(account))>0), "
            "full_name TEXT NOT NULL CHECK(length(trim(full_name))>0), "
            "tariff_id INTEGER NOT NULL REFERENCES tariffs(id), balance INTEGER NOT NULL DEFAULT 0)");
    run(db, "ALTER TABLE tariffs ADD COLUMN kind INTEGER NOT NULL DEFAULT 0 CHECK(kind BETWEEN 0 AND 2)");
    run(db, "ALTER TABLE tariffs ADD COLUMN archived INTEGER NOT NULL DEFAULT 0");
    run(db, "ALTER TABLE subscribers ADD COLUMN phone TEXT DEFAULT ''");
    run(db, "ALTER TABLE subscribers ADD COLUMN address TEXT DEFAULT ''");
    run(db, "ALTER TABLE subscribers ADD COLUMN registered TEXT");
    run(db, R"(
        CREATE TABLE operations (
            id INTEGER PRIMARY KEY,
            account TEXT NOT NULL REFERENCES subscribers(account),
            created TEXT NOT NULL, period TEXT,
            amount INTEGER NOT NULL, balance_after INTEGER NOT NULL,
            detail TEXT NOT NULL,
            UNIQUE(account, period)
        ))");
    run(db, R"(
        CREATE TABLE usage_records (
            operation_id INTEGER PRIMARY KEY REFERENCES operations(id),
            tariff_id INTEGER NOT NULL REFERENCES tariffs(id),
            kind INTEGER NOT NULL, rate INTEGER NOT NULL, hundredths INTEGER NOT NULL
        ))");
    run(db, "PRAGMA user_version = 2");
    transaction->commit();
}

void SQLiteStorage::validate(const Subscriber& s, bool editing) const
{
    if (trim(s.account).empty() || fullName(s.fullName).empty())
        throw std::invalid_argument("Заполните лицевой счёт и ФИО.");
    Statement plan(db, "SELECT archived FROM tariffs WHERE id=?");
    if (!plan.params(s.tariffId).next())
        throw std::runtime_error("Тариф не найден.");
    if (plan.number(0) &&
        (!editing || !Statement(db, "SELECT 1 FROM subscribers WHERE account=? AND tariff_id=?")
                          .params(s.account, s.tariffId)
                          .next()))
        throw std::runtime_error("Подключение архивного тарифа недоступно.");
}

void SQLiteStorage::addTariff(const Tariff& t)
{
    validateTariff(t);
    Statement(db, "INSERT INTO tariffs(name,speed,fee,kind,archived) VALUES(?,?,?,?,?)")
        .params(trim(t.name), t.speedMbps, t.rateKopecks, int(t.kind), t.archived)
        .next();
}
void SQLiteStorage::updateTariff(const Tariff& t)
{
    validateTariff(t);
    Statement(db, "UPDATE tariffs SET name=?,speed=?,fee=?,kind=?,archived=? WHERE id=?")
        .params(trim(t.name), t.speedMbps, t.rateKopecks, int(t.kind), t.archived, t.id)
        .next();
    if (!sqlite3_changes(db))
        throw std::runtime_error("Тариф не найден.");
}
void SQLiteStorage::addSubscriber(const Subscriber& s)
{
    validate(s, false);
    Statement(db, "INSERT INTO subscribers(account,full_name,tariff_id,phone,address,registered)"
                  " VALUES(?,?,?,?,?,date('now','localtime'))")
        .params(trim(s.account), fullName(s.fullName), s.tariffId, trim(s.phone), trim(s.address))
        .next();
}
void SQLiteStorage::updateSubscriber(const Subscriber& s)
{
    validate(s, true);
    Statement(db, "UPDATE subscribers SET full_name=?,tariff_id=?,phone=?,address=? WHERE account=?")
        .params(fullName(s.fullName), s.tariffId, trim(s.phone), trim(s.address), s.account)
        .next();
    if (!sqlite3_changes(db))
        throw std::runtime_error("Абонент не найден.");
}
std::vector<Tariff> SQLiteStorage::tariffs() const
{
    Statement s(db, "SELECT id,name,speed,fee,kind,archived FROM tariffs ORDER BY name");
    std::vector<Tariff> rows;
    while (s.next())
        rows.push_back({int(s.number(0)), s.text(1), int(s.number(2)), s.number(3), Kind(s.number(4)),
                        bool(s.number(5))});
    return rows;
}
std::vector<Subscriber> SQLiteStorage::subscribers() const
{
    Statement s(db, "SELECT account,full_name,tariff_id,balance,phone,address,registered FROM subscribers "
                    "ORDER BY account");
    std::vector<Subscriber> rows;
    while (s.next())
        rows.push_back(
            {s.text(0), s.text(1), int(s.number(2)), s.number(3), s.text(4), s.text(5), readDate(s.text(6))});
    return rows;
}
std::vector<Operation> SQLiteStorage::history() const
{
    Statement s(db,
                "SELECT account,created,period,detail,amount,balance_after FROM operations ORDER BY id DESC");
    std::vector<Operation> rows;
    while (s.next())
        rows.push_back({s.text(0), s.text(1), s.text(2), s.text(3), s.number(4), s.number(5)});
    return rows;
}
bool SQLiteStorage::billed(const std::string& account, const std::string& period) const
{
    return Statement(db, "SELECT 1 FROM operations WHERE account=? AND period=?")
        .params(account, period)
        .next();
}
std::int64_t SQLiteStorage::checkedBalance(const std::string& account, const Tariff& t) const
{
    Statement s(db, "SELECT s.balance FROM subscribers s JOIN tariffs t ON t.id=s.tariff_id "
                    "WHERE account=? AND t.id=? AND t.kind=? AND t.fee=? AND t.name=?");
    if (!s.params(account, t.id, int(t.kind), t.rateKopecks, t.name).next())
        throw std::runtime_error("Условия тарифа изменились. Обновите список.");
    return s.number(0);
}
std::int64_t SQLiteStorage::post(const std::string& account, std::int64_t amount, const std::string& detail,
                                 const std::string& period)
{
    Statement s(db, "SELECT balance FROM subscribers WHERE account=?");
    if (!s.params(account).next())
        throw std::invalid_argument("Неизвестный счёт.");
    constexpr std::int64_t limit = 900000000000000LL;
    auto before = s.number(0);
    if (before > limit - amount || before < -limit - amount)
        throw std::overflow_error("Превышен допустимый баланс.");
    Statement(db, "UPDATE subscribers SET balance=? WHERE account=?").params(before + amount, account).next();
    Statement(db, "INSERT INTO operations(account,created,period,amount,balance_after,detail) "
                  "VALUES(?,strftime('%Y-%m-%dT%H:%M:%S','now','localtime'),NULLIF(?,''),?,?,?)")
        .params(account, period, amount, before + amount, detail)
        .next();
    return sqlite3_last_insert_rowid(db);
}
void SQLiteStorage::recordUsage(std::int64_t id, const Tariff& t, int units)
{
    Statement(db, "INSERT INTO usage_records(operation_id,tariff_id,kind,rate,hundredths) VALUES(?,?,?,?,?)")
        .params(id, t.id, int(t.kind), t.rateKopecks, units)
        .next();
}
