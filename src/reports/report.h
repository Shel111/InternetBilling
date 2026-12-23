#pragma once
#include "domain.h"
#include <QList>

struct AccountSummary {
    QString account, name;
    qint64 paid = 0, charged = 0, balance = 0;
};

struct Bucket {
    QDate first, last;
    qint64 paid = 0, charged = 0;
};

struct Report {
    QList<Bucket> buckets;
    QList<AccountSummary> rows;
    int blocked = 0;
    qint64 paid = 0, charged = 0, debt = 0;
    static Report build(const QList<Subscriber> &people, const QList<Operation> &operations,
                        QDate from, QDate to);
    void saveCsv(const QString &fileName) const;
};
