#pragma once
#include <QSqlDatabase>
#include <QList>

#include <QDate>
#include <functional>

enum class Kind { Monthly, Hour, Traffic };

struct Tariff {
    int id;
    QString name;
    int speedMbps;
    qint64 monthlyKopecks; // цена единицы в копейках, для абонентского тарифа — месяца
    Kind kind = Kind::Monthly;
    bool archived = false;
};

struct Subscriber {
    QString account;
    QString fullName;
    int tariffId;
    qint64 balanceKopecks = 0;
    QString phone, address;
    QDate registered = QDate::currentDate();
};

class Storage {
public:
    explicit Storage(QSqlDatabase connection) : db(connection) {}
    void initialize();
    void addTariff(const Tariff &tariff);
    void addSubscriber(const Subscriber &subscriber);
    void updateTariff(const Tariff &t);
    void updateSubscriber(const Subscriber &s);
    QList<Tariff> tariffs() const;
    QList<Subscriber> subscribers() const;
private:
    void atomic(const std::function<void()> &work);
    QSqlDatabase db;
};
