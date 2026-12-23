#include "state.h"
#include "report.h"
#include "pricing.h"
#include <QHash>
#include <QSaveFile>
#include <QTextStream>
#include <limits>
#include <stdexcept>

namespace {
void accumulateMoney(qint64 &sum, qint64 amount)
{
    if (amount < 0 || sum > std::numeric_limits<qint64>::max() - amount)
        throw std::overflow_error("Сумма превышает диапазон отчёта.");
    sum += amount;
}

QString cell(QString value)
{
    value.replace('"', "\"\"");
    if (QString("=+-@").contains(value.trimmed().left(1)) || value.startsWith('\t'))
        value.prepend("'");
    return '"' + value + '"';
}

QString rubles(qint64 value)
{
    const auto magnitude = qAbs(value);
    return (value < 0 ? "-" : "") + QString::number(magnitude / 100) + ","
        + QString::number(magnitude % 100).rightJustified(2, '0');
}
}

Report Report::build(const QList<Subscriber> &people, const QList<Operation> &operations,
                     QDate from, QDate to)
{
    if (!from.isValid() || !to.isValid() || from > to)
        throw std::invalid_argument("Начало периода должно быть не позднее окончания.");
    Report report;
    const qint64 days = from.daysTo(to) + 1;
    const qint64 span = (days + 13) / 14;
    for (qint64 offset=0; offset<days; offset+=span)
        report.buckets.append(Bucket{from.addDays(offset), qMin(to, from.addDays(offset+span-1))});
    QHash<QString, qsizetype> index;
    for (const auto &s : people) {
        index.insert(s.account, report.rows.size());
        report.rows.append(AccountSummary{s.account, s.fullName, 0, 0, s.balanceKopecks});
        if (!ServiceState::forBalance(s.balanceKopecks).allowsCharge()) {
            ++report.blocked;
            accumulateMoney(report.debt, -s.balanceKopecks);
        }
    }
    for (const auto &op : operations) {
        const auto day = QDate::fromString(op.created.left(10), Qt::ISODate);
        if (!day.isValid() || day < from || day > to || !index.contains(op.account))
            continue;
        auto &row = report.rows[index.value(op.account)];
        auto &bucket = report.buckets[from.daysTo(day) / span];
        if (op.period.isEmpty()) {
            accumulateMoney(bucket.paid, op.amount);
            accumulateMoney(row.paid, op.amount);
            accumulateMoney(report.paid, op.amount);
        } else {
            accumulateMoney(bucket.charged, -op.amount);
            accumulateMoney(row.charged, -op.amount);
            accumulateMoney(report.charged, -op.amount);
        }
    }
    return report;
}

void Report::saveCsv(const QString &fileName) const
{
    QSaveFile file(fileName);
    if (!file.open(QIODevice::WriteOnly))
        throw std::runtime_error(file.errorString().toStdString());
    QTextStream out(&file);
    out.setGenerateByteOrderMark(true);
    out << "Счёт;ФИО;Платежи, ₽;Начисления, ₽;Текущий баланс, ₽;Статус\r\n";
    for (const auto &r : rows)
        out << cell(r.account) << ';' << cell(r.name) << ';' << rubles(r.paid) << ';'
            << rubles(r.charged) << ';' << rubles(r.balance) << ';'
            << ServiceState::forBalance(r.balance).title() << "\r\n";
    out.flush();
    if (out.status() != QTextStream::Ok || !file.commit())
        throw std::runtime_error("Не удалось записать отчёт.");
}
