#pragma once
#include <cstdint>
#include <string>

class ServiceState
{
  public:
    virtual ~ServiceState() = default;
    virtual std::string title() const = 0;
    virtual bool allowsCharge() const = 0;
    static const ServiceState& forBalance(std::int64_t balance);
};
