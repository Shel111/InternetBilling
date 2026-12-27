#include "state.h"

namespace
{
class Active final : public ServiceState
{
  public:
    std::string title() const override { return "Активен"; }
    bool allowsCharge() const override { return true; }
};

class Suspended final : public ServiceState
{
  public:
    std::string title() const override { return "Заблокирован"; }
    bool allowsCharge() const override { return false; }
};
} // namespace

const ServiceState& ServiceState::forBalance(std::int64_t balance)
{
    static const Active active;
    static const Suspended suspended;
    if (balance < 0)
        return suspended;
    return active;
}
