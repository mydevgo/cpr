/**
 * @file checked_curl.cpp
 * @brief 检查 curl 分配结果并维护部分构造资源。
 * @author 黄凯
 * @date 2026-11-25
 */
#include "checked_curl.h"

namespace cpr::detail {
CURL* CheckedEasyInit() {
    CURL* handle = nullptr;
#ifdef CPR_BUILD_QT_HTTP_SAFETY_TESTS
    if (!testing::AllocationFails(testing::FailurePoint::EasyInit))
#endif
    {
        handle = curl_easy_init();
    }
    if (!handle) {
        throw SetupError(SetupStage::Handle, CURLE_OUT_OF_MEMORY);
    }
    return handle;
}

void AppendHeader(SlistOwner& owner, const char* value) {
    curl_slist* next = nullptr;
#ifdef CPR_BUILD_QT_HTTP_SAFETY_TESTS
    if (!testing::AllocationFails(testing::FailurePoint::HeaderAppend))
#endif
    {
        next = curl_slist_append(owner.get(), value);
    }
    if (!next) {
        throw SetupError(SetupStage::Header, CURLE_OUT_OF_MEMORY);
    }
    // append 可能返回同一头指针，不可 reset 引发旧链表释放。
    (void) owner.release();
    owner.reset(next);
}

MimeOwner CheckedMimeInit(CURL* handle) {
    curl_mime* mime = nullptr;
#ifdef CPR_BUILD_QT_HTTP_SAFETY_TESTS
    if (!testing::AllocationFails(testing::FailurePoint::MimeInit))
#endif
    {
        mime = curl_mime_init(handle);
    }
    if (!mime) {
        throw SetupError(SetupStage::Mime, CURLE_OUT_OF_MEMORY);
    }
    return MimeOwner{mime, curl_mime_free};
}

curl_mimepart* CheckedMimeAddPart(curl_mime* mime) {
    curl_mimepart* part = nullptr;
#ifdef CPR_BUILD_QT_HTTP_SAFETY_TESTS
    if (!testing::AllocationFails(testing::FailurePoint::MimeAddPart))
#endif
    {
        part = curl_mime_addpart(mime);
    }
    if (!part) {
        throw SetupError(SetupStage::Mime, CURLE_OUT_OF_MEMORY);
    }
    return part;
}
} // namespace cpr::detail
