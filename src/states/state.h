#pragma once
#include <QString>

class ServiceState {
public:
    virtual ~ServiceState() = default;
    virtual QString title() const = 0;
    virtual bool allowsCharge() const = 0;
    static const ServiceState &forBalance(qint64 balance);
};
