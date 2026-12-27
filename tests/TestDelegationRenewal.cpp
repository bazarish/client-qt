// Bazarish project (c) 2026
#include "DelegationRenewal.hpp"
#include "TestUtil.hpp"

#include <cstdio>

using namespace bazarish;

namespace {

void aFreshDelegationIsNotDueAtAnyTerm()
{
    for (std::int64_t days = kMinDelegationDays; days <= kMaxDelegationDays; ++days) {
        const std::int64_t term = days * kSecondsPerDay;
        CHECK(app::delegationRenewLead(days, 0.0) <= term / 2);
        CHECK(app::delegationRenewLead(days, 1.0) > kSecondsPerHour);
    }
}

void aLongTermKeepsItsFiveDays()
{
    CHECK(app::delegationRenewLead(kDefaultDelegationDays, 0.0) == app::kDelegationRenewLeadSeconds);
    CHECK(app::delegationRenewLead(kMaxDelegationDays, 1.0)
        == app::kDelegationRenewLeadSeconds - app::kDelegationJitterSeconds);
}

}  // namespace

int main()
try {
    aFreshDelegationIsNotDueAtAnyTerm();
    aLongTermKeepsItsFiveDays();
    std::printf("TestDelegationRenewal: ok\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
