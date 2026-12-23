#pragma once
#include <QDate>
#include <QString>

enum class Kind { Monthly, Hour, Traffic };

struct Tariff {
    int id;
    QString name;
    int speedMbps;
    qint64 rateKopecks; // цена единицы в копейках, для абонентского тарифа — месяца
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

struct UsageRecord {
    QString account;
    QDate month;
    int hundredths;
};
