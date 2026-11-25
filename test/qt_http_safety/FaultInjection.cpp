/**
 * @file FaultInjection.cpp
 * @brief 故障状态按调用线程隔离，正式构建不编译本文件。
 * @author 黄凯
 * @date 2026-11-25
 */
#include "FaultInjection.h"
#include <array>

namespace cpr::testing {
namespace {
thread_local CURLoption s_option = static_cast<CURLoption>(0);
thread_local CURLcode s_code = CURLE_OK;
thread_local std::array<int, 6> s_counts{};
} // namespace
void FailSetOpt(CURLoption option, CURLcode code) {
    s_option = option;
    s_code = code;
}
void FailNthAllocation(FailurePoint point, int count) {
    s_counts.at(static_cast<size_t>(point)) = count;
}
void ResetFailures() {
    s_option = static_cast<CURLoption>(0);
    s_code = CURLE_OK;
    s_counts.fill(0);
}
CURLcode SetOptFailure(CURLoption option) {
    return option == s_option ? s_code : CURLE_OK;
}
bool AllocationFails(FailurePoint point) {
    int& count = s_counts.at(static_cast<size_t>(point));
    return count > 0 && --count == 0;
}
} // namespace cpr::testing
