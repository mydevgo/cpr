/**
 * @file checked_curl.h
 * @brief curl 准备调用的检查与资源所有权边界。
 * @author 黄凯
 * @date 2026-11-25
 */
#pragma once

#include "cpr/setup_error.h"
#include <memory>
#include <utility>
#ifdef CPR_BUILD_QT_HTTP_SAFETY_TESTS
#include "../../test/qt_http_safety/FaultInjection.h"
#endif

namespace cpr::detail {
using SlistOwner = std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)>;
using MimeOwner = std::unique_ptr<curl_mime, decltype(&curl_mime_free)>;

/**
 * @brief 检查每个选项设置结果，失败停止准备且不保存参数值。
 * @throws SetupError 底层选项设置失败。
 */
template <typename T>
void CheckedSetOpt(CURL* handle, CURLoption option, T value) {
    CURLcode code = CURLE_OK;
#ifdef CPR_BUILD_QT_HTTP_SAFETY_TESTS
    code = testing::SetOptFailure(option);
    if (code == CURLE_OK)
#endif
    {
        code = curl_easy_setopt(handle, option, value);
    }
    if (code != CURLE_OK) {
        throw SetupError(SetupStage::Option, code, option);
    }
}

/** @brief 创建 easy handle；失败抛出 SetupError，不返回空句柄。 */
CURL* CheckedEasyInit();
/** @brief 追加成功才转移列表所有权；失败保留列表供守卫释放。 */
void AppendHeader(SlistOwner& owner, const char* value);
/** @brief MIME 初始化失败抛错，返回的资源立即交给守卫。 */
MimeOwner CheckedMimeInit(CURL* handle);
/** @brief 添加部件失败抛错，部件所有权仍归 MIME。 */
curl_mimepart* CheckedMimeAddPart(curl_mime* mime);

/**
 * @brief 检查字段调用；流所有权仅能在本函数成功后交给 curl。
 * @throws SetupError 字段设置失败。
 */
template <typename Function, typename... Args>
void CheckedMimeField(Function function, Args&&... args) {
    CURLcode code = CURLE_OK;
#ifdef CPR_BUILD_QT_HTTP_SAFETY_TESTS
    if (testing::AllocationFails(testing::FailurePoint::MimeField)) {
        code = CURLE_OUT_OF_MEMORY;
    } else
#endif
    {
        code = function(std::forward<Args>(args)...);
    }
    if (code != CURLE_OK) {
        throw SetupError(SetupStage::Mime, code);
    }
}
} // namespace cpr::detail
