/**
 * @file FaultInjection.h
 * @brief 仅测试构建可用的确定性故障注入，不安装到开发包。
 * @author 黄凯
 * @date 2026-11-25
 */
#pragma once

#include "cpr/cprexport.h"
#include <cstdio>
#include <curl/curl.h>

#define CHECK_TEST(expression)                                                   \
    do {                                                                         \
        if (!(expression)) {                                                     \
            std::fprintf(stderr, "FAILED line=%d: %s\n", __LINE__, #expression); \
            return 1;                                                            \
        }                                                                        \
    } while (false)

namespace cpr::testing {
enum class FailurePoint { EasyInit, HeaderAppend, MimeInit, MimeAddPart, MimeField, StringAppend };
CPR_EXPORT void FailSetOpt(CURLoption option, CURLcode code);
CPR_EXPORT void FailNthAllocation(FailurePoint point, int count);
CPR_EXPORT void ResetFailures();
CPR_EXPORT CURLcode SetOptFailure(CURLoption option);
CPR_EXPORT bool AllocationFails(FailurePoint point);
} // namespace cpr::testing
