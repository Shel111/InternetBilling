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

struct Operation {
    QString account, created, period, detail;
    qint64 amount, balanceAfter;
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
    friend class PaymentService;
    qint64 post(const QString &account, qint64 amount, const QString &detail,
                const QString &period = {});
    void atomic(const std::function<void()> &work);
    QSqlDatabase db;
};

class PaymentService {
public:
    explicit PaymentService(Storage &storage) : store(storage) {}
    void pay(const QString &account, qint64 amount, const QString &method);
private:
    Storage &store;
};
