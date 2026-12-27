#include "report.h"
#include "state.h"
#include "util.h"
#include <fstream>
#include <limits>
#include <unordered_map>

namespace
{
void add(std::int64_t& sum, std::int64_t value)
{
    if (value < 0 || sum > INT64_MAX - value)
        throw std::overflow_error("Переполнение суммы.");
    sum += value;
}
std::int64_t magnitude(std::int64_t value)
{
    if (value == INT64_MIN || value > 0)
        throw std::overflow_error("Недопустимая сумма.");
    return -value;
}
std::string cell(const std::string& s)
{
    std::string out = "\"";
    const auto clean = trim(s);
    if ((!clean.empty() && std::string("=+-@").find(clean.front()) != std::string::npos) ||
        s.starts_with('\t'))
        out += "'";
    for (char c : s)
    {
        if (c == '"')
            out += c;
        out += c;
    }
    return out + '"';
}
} // namespace

Report Report::build(const std::vector<Subscriber>& people, const std::vector<Operation>& operations,
                     Date from, Date to)
{
    using namespace std::chrono;
    if (!from.ok() || !to.ok() || from > to)
        throw std::invalid_argument("Проверьте даты отчёта.");
    Report result;
    const auto count = (sys_days(to) - sys_days(from)).count() + 1;
    const auto step = (count + 13) / 14;
    for (auto offset = 0; offset < count; offset += step)
        result.buckets.push_back({Date(sys_days(from) + days(offset)),
                                  Date(std::min(sys_days(to), sys_days(from) + days(offset + step - 1)))});
    std::unordered_map<std::string, size_t> index;
    for (const auto& s : people)
    {
        index.emplace(s.account, result.rows.size());
        result.rows.push_back({s.account, s.fullName, 0, 0, s.balanceKopecks});
        if (!ServiceState::forBalance(s.balanceKopecks).allowsCharge())
        {
            ++result.blocked;
            add(result.debt, magnitude(s.balanceKopecks));
        }
    }
    for (const auto& op : operations)
    {
        auto date = readDate(op.created.substr(0, 10));
        if (!date.ok() || date < from || date > to || !index.contains(op.account))
            continue;
        auto& row = result.rows.at(index.at(op.account));
        auto& interval = result.buckets.at((sys_days(date) - sys_days(from)).count() / step);
        if (op.period.empty())
        {
            add(result.paid, op.amount);
            add(row.paid, op.amount);
            add(interval.paid, op.amount);
        }
        else
        {
            const auto cost = magnitude(op.amount);
            add(result.charged, cost);
            add(row.charged, cost);
            add(interval.charged, cost);
        }
    }
    return result;
}

void Report::saveCsv(const std::filesystem::path& fileName) const
{
    namespace fs = std::filesystem;
    auto tmp = fileName;
    tmp += ".tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    try
    {
        std::ofstream out;
        out.exceptions(std::ios::badbit | std::ios::failbit);
        out.open(tmp, std::ios::binary);
        out << "\xEF\xBB\xBF"
               "Счёт;ФИО;Платежи, ₽;Начисления, ₽;Текущий баланс, ₽;Статус\r\n";
        for (const auto& r : rows)
            out << cell(r.account) << ';' << cell(r.name) << ';' << decimal(r.paid, ',') << ';'
                << decimal(r.charged, ',') << ';' << decimal(r.balance, ',') << ';'
                << ServiceState::forBalance(r.balance).title() << "\r\n";
        out.close();
        fs::rename(tmp, fileName);
    }
    catch (...)
    {
        std::error_code ec;
        fs::remove(tmp, ec);
        throw std::runtime_error("Не удалось записать CSV.");
    }
}
