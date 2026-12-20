#pragma once
#include <QSqlDatabase>
#include <QList>

struct Tariff {
    int id;
    QString name;
    int speedMbps;
    qint64 monthlyKopecks;
};

struct Subscriber {
    QString account;
    QString fullName;
    int tariffId;
    qint64 balanceKopecks = 0;
};

class Storage {
public:
    explicit Storage(QSqlDatabase connection) : db(connection) {}
    void initialize();
    void addTariff(const Tariff &tariff);
    void addSubscriber(const Subscriber &subscriber);
    QList<Tariff> tariffs() const;
    QList<Subscriber> subscribers() const;
private:
    QSqlDatabase db;
};
