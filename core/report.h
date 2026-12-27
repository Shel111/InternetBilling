#pragma once
#include "domain.h"
#include <filesystem>

struct AccountSummary {
    std::string account, name;
    std::int64_t paid = 0, charged = 0, balance = 0;
};

struct Bucket {
    Date first, last;
    std::int64_t paid = 0, charged = 0;
};

struct Report {
    std::vector<Bucket> buckets;
    std::vector<AccountSummary> rows;
    int blocked = 0;
    std::int64_t paid = 0, charged = 0, debt = 0;
    static Report build(const std::vector<Subscriber> &people, const std::vector<Operation> &operations,
                        Date from, Date to);
    void saveCsv(const std::filesystem::path &fileName) const;
};
