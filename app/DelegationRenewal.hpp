// Bazarish project (c) 2026
#pragma once

#include <bazarish/Clock.hpp>
#include <bazarish/Limits.hpp>

#include <algorithm>
#include <cstdint>

namespace bazarish::app {

inline constexpr std::int64_t kDelegationRenewLeadSeconds = 5 * kSecondsPerDay;
inline constexpr std::int64_t kDelegationJitterSeconds = 6 * kSecondsPerHour;

inline std::int64_t delegationRenewLead(const std::int64_t termDays, const double jitterShare)
{
    const auto partOfTerm
        = static_cast<std::int64_t>(static_cast<double>(termDays * kSecondsPerDay) * kDelegationRenewAtFraction);
    return std::min(kDelegationRenewLeadSeconds, partOfTerm)
        - static_cast<std::int64_t>(jitterShare * static_cast<double>(kDelegationJitterSeconds));
}

}  // namespace bazarish::app
