#include "state.h"

namespace {
class Active final : public ServiceState {
public:
    QString title() const override { return "Активен"; }
    bool allowsCharge() const override { return true; }
};

class Suspended final : public ServiceState {
public:
    QString title() const override { return "Заблокирован"; }
    bool allowsCharge() const override { return false; }
};
}

const ServiceState &ServiceState::forBalance(qint64 balance)
{
    static const Active active;
    static const Suspended suspended;
    if (balance < 0)
        return suspended;
    return active;
}
