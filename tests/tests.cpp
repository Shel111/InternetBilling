#include "pricing.h"
#include "state.h"
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>

using Test = void (*)();
std::map<std::string,Test> tests;
#define CASE(name) void name(); const auto reg_##name=tests.emplace(#name,&name); void name()
#define CHECK(expr) do { if(!(expr)) throw std::runtime_error(#expr); } while(false)

template<class Error, class F>
void rejects(F action) {
    try { action(); } catch(const Error&) { return; }
    throw std::runtime_error("Expected exception was not thrown");
}

int main(int argc, char** argv) {
    try {
        if(argc == 2) tests.at(argv[1])();
        else for(auto [name, run] : tests) { std::cout << name << '\n'; run(); }
        return 0;
    } catch(const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}

auto price(Kind k, std::int64_t rate, int quantity) {
    return TariffCalculator::forKind(k).calculate(rate,quantity);
}
CASE(monthly_fixed) { CHECK(price(Kind::Monthly,55025,0)==55025); }
CASE(monthly_ignores_volume) { CHECK(price(Kind::Monthly,1,737)==1); }
CASE(hour_fraction) { CHECK(price(Kind::Hour,1250,275)==3438); }
CASE(hour_zero) { CHECK(price(Kind::Hour,1250,0)==0); }
CASE(round_down) { CHECK(price(Kind::Traffic,1,49)==0); }
CASE(round_half) { CHECK(price(Kind::Hour,1,50)==1); }
CASE(round_above) { CHECK(price(Kind::Traffic,1,51)==1); }
CASE(traffic_fraction) { CHECK(price(Kind::Traffic,320,125)==400); }
CASE(free_tariff) { CHECK(price(Kind::Hour,0,999)==0); }
CASE(max_product) { CHECK(price(Kind::Traffic,99999999,99999999)==99999998000000LL); }
CASE(negative_volume) { rejects<std::invalid_argument>([]{price(Kind::Hour,500,-1);}); }
CASE(large_volume) { rejects<std::invalid_argument>([]{price(Kind::Traffic,500,100000000);}); }
CASE(negative_rate) { rejects<std::invalid_argument>([]{price(Kind::Monthly,-1,100);}); }
CASE(large_rate) { rejects<std::invalid_argument>([]{price(Kind::Hour,100000000,100);}); }
CASE(unknown_plan) { rejects<std::invalid_argument>([]{price(Kind(8),0,100);}); }
CASE(month_unit) { CHECK(TariffCalculator::forKind(Kind::Monthly).createStrategy()->unit()=="мес."); }
CASE(hour_unit) { CHECK(TariffCalculator::forKind(Kind::Hour).createStrategy()->unit()=="ч"); }
CASE(traffic_unit) { CHECK(TariffCalculator::forKind(Kind::Traffic).createStrategy()->unit()=="ГБ"); }
CASE(zero_active) { CHECK(ServiceState::forBalance(0).allowsCharge()); }
CASE(debt_blocks) { CHECK(!ServiceState::forBalance(-1).allowsCharge()); }
CASE(positive_active) { CHECK(ServiceState::forBalance(1).title()=="Активен"); }
CASE(blocked_label) { CHECK(ServiceState::forBalance(-100).title()=="Заблокирован"); }
