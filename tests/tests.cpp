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
#include "report.h"
#include "services.h"
#include "util.h"
#include <fstream>
using namespace std::chrono;
constexpr auto jan=2026y/1/1;
constexpr auto feb=2026y/2/1;
constexpr auto mar=2026y/3/1;
CASE(iso_leap) { CHECK(iso(2024y/2/29)=="2024-02-29"); }
CASE(invalid_day) { CHECK(!readDate("2026-02-29").ok()); }
CASE(short_date) { CHECK(!readDate("2026-01").ok()); }
CASE(invalid_iso) { rejects<std::invalid_argument>([]{iso(2026y/13/1);}); }
CASE(negative_penny) { CHECK(decimal(-1,',')=="-0,01"); }
CASE(decimal_min) { CHECK(decimal(INT64_MIN)=="-92233720368547758.08"); }
CASE(decimal_positive) { CHECK(decimal(70000)=="700.00"); }
CASE(trim_method) { CHECK(trim("\t Карта  ")=="Карта"); }
CASE(preview_price) { CHECK(BillingService::calculate({1,"A",1,500,Kind::Hour},150)==750); }
CASE(single_day) { CHECK(Report::build({},{},jan,jan).buckets.size()==1); }
CASE(two_weeks) { CHECK(Report::build({},{},jan,2026y/1/14).buckets.size()==14); }
CASE(fifteen_days) { CHECK(Report::build({},{},jan,2026y/1/15).buckets.size()==8); }
CASE(month_buckets) { CHECK(Report::build({},{},jan,2026y/1/31).buckets.size()==11); }
CASE(last_day) { CHECK(Report::build({},{},jan,mar).buckets.back().last==mar); }
CASE(reversed_range) { rejects<std::invalid_argument>([]{Report::build({},{},feb,jan);}); }
CASE(invalid_range) { rejects<std::invalid_argument>([]{Report::build({},{},Date{},jan);}); }

Report sample() {
    return Report::build({{"01","Иван",1,-50},{"02","Анна",2,100}},
        {{"01","2026-01-01T00:00:00","","",200,200},
         {"01","2026-01-31T23:59:59","2025-12","",-250,-50},
         {"02","2026-02-01","","",500,600}},jan,2026y/1/31);
}
CASE(report_debt) { CHECK(sample().debt==50); }
CASE(report_blocked) { CHECK(sample().blocked==1); }
CASE(report_created_not_period) { CHECK(sample().charged==250); }
CASE(report_excludes_future) { CHECK(sample().paid==200); }
CASE(inactive_account_visible) { CHECK(sample().rows.at(1).paid==0); }
CASE(report_boundaries) { CHECK(sample().buckets.front().paid==200 && sample().buckets.back().charged==250); }
CASE(unknown_account) { CHECK(Report::build({},{{"x","2026-01-01","","",1,1}},jan,jan).paid==0); }
CASE(sum_overflow) {
    rejects<std::overflow_error>([]{Report::build({{"x","",1,-INT64_MAX},{"y","",1,-1}},{},jan,jan);});
}
CASE(csv_cannot_write) {
    rejects<std::runtime_error>([]{sample().saveCsv("missing-folder/invalid.csv");});
}
CASE(csv_escaping) {
    auto r=sample();
    r.rows[0].name="=1+1";
    r.rows[1].name="Анна; \"А\"";
    const auto p=std::filesystem::temp_directory_path()/("billing-"+std::to_string(steady_clock::now().time_since_epoch().count())+".csv");
    r.saveCsv(p);
    std::ifstream in(p,std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)),{});
    in.close();
    std::filesystem::remove(p);
    CHECK(text.find("\"'=1+1\";2,00;2,50;-0,50")!=std::string::npos);
    CHECK(text.find("\"Анна; \"\"А\"\"\"")!=std::string::npos);
}
