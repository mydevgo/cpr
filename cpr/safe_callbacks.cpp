/**
 * @file safe_callbacks.cpp
 * @brief 检查 C 回调长度并隔离所有 C++ 异常。
 * @author 黄凯
 * @date 2026-11-25
 */
#include "detail/safe_callbacks.h"
#include <limits>
#include <memory>
#include <new>
#ifdef CPR_BUILD_QT_HTTP_SAFETY_TESTS
#include "../test/qt_http_safety/FaultInjection.h"
#endif

namespace cpr::detail {
void RecordCallbackFailure(CallbackFailure* failure, CallbackFailure value) noexcept {
    if (failure && *failure == CallbackFailure::None) {
        *failure = value;
    }
}

bool CheckedCallbackSize(size_t size, size_t count, size_t& bytes, CallbackFailure* failure) noexcept {
    if (size != 0 && count > (std::numeric_limits<size_t>::max)() / size) {
        RecordCallbackFailure(failure, CallbackFailure::SizeOverflow);
        return false;
    }
    bytes = size * count;
    return true;
}

size_t SafeRead(char* data, size_t size, size_t count, ReadCallbackContext* context) noexcept {
    size_t capacity{};
    if (!CheckedCallbackSize(size, count, capacity, context->failure))
        return CURL_READFUNC_ABORT;
    size_t bytes = capacity;
    try {
        if (!(*context->callback)(data, bytes))
            return CURL_READFUNC_ABORT;
        if (bytes > capacity) {
            RecordCallbackFailure(context->failure, CallbackFailure::InvalidReadSize);
            return CURL_READFUNC_ABORT;
        }
        return bytes;
    } catch (...) {
        RecordCallbackFailure(context->failure, CallbackFailure::Exception);
        return CURL_READFUNC_ABORT;
    }
}

size_t SafeHeader(char* data, size_t size, size_t count, HeaderCallbackContext* context) noexcept {
    size_t bytes{};
    if (!CheckedCallbackSize(size, count, bytes, context->failure))
        return 0;
    try {
        return (*context->callback)(std::string_view{data, bytes}) ? bytes : 0;
    } catch (...) {
        RecordCallbackFailure(context->failure, CallbackFailure::Exception);
        return 0;
    }
}

size_t SafeWrite(char* data, size_t size, size_t count, WriteCallbackContext* context) noexcept {
    size_t bytes{};
    if (!CheckedCallbackSize(size, count, bytes, context->failure))
        return 0;
    try {
        return (*context->callback)(std::string_view{data, bytes}) ? bytes : 0;
    } catch (...) {
        RecordCallbackFailure(context->failure, CallbackFailure::Exception);
        return 0;
    }
}

size_t SafeStringWrite(char* data, size_t size, size_t count, StringCallbackContext* context) noexcept {
    size_t bytes{};
    if (!CheckedCallbackSize(size, count, bytes, context->failure))
        return 0;
    try {
#ifdef CPR_BUILD_QT_HTTP_SAFETY_TESTS
        if (testing::AllocationFails(testing::FailurePoint::StringAppend))
            throw std::bad_alloc{};
#endif
        context->callback->append(data, bytes);
        return bytes;
    } catch (...) {
        RecordCallbackFailure(context->failure, CallbackFailure::Exception);
        return 0;
    }
}

size_t SafeFileWrite(char* data, size_t size, size_t count, FileCallbackContext* context) noexcept {
    size_t bytes{};
    if (!CheckedCallbackSize(size, count, bytes, context->failure))
        return 0;
    if (bytes > static_cast<size_t>((std::numeric_limits<std::streamsize>::max)())) {
        RecordCallbackFailure(context->failure, CallbackFailure::SizeOverflow);
        return 0;
    }
    try {
        context->callback->write(data, static_cast<std::streamsize>(bytes));
        if (!*context->callback) {
            RecordCallbackFailure(context->failure, CallbackFailure::FileWrite);
            return 0;
        }
        return bytes;
    } catch (...) {
        RecordCallbackFailure(context->failure, CallbackFailure::FileWrite);
        return 0;
    }
}

size_t SafeSseWrite(char* data, size_t size, size_t count, SseCallbackContext* context) noexcept {
    size_t bytes{};
    if (!CheckedCallbackSize(size, count, bytes, context->failure))
        return 0;
    try {
        return context->callback->handleData(std::string_view{data, bytes}) ? bytes : 0;
    } catch (...) {
        RecordCallbackFailure(context->failure, CallbackFailure::Exception);
        return 0;
    }
}

int SafeDebug(CURL*, curl_infotype type, char* data, size_t bytes, DebugCallbackContext* context) noexcept {
    try {
        (*context->callback)(static_cast<DebugCallback::InfoType>(type), std::string_view{data, bytes});
    } catch (...) {
        RecordCallbackFailure(context->failure, CallbackFailure::Exception);
    }
    return 0;
}

size_t SafeMultipartRead(char* data, size_t size, size_t count, void* context) noexcept {
    MultipartCallbackContext& stream = *static_cast<MultipartCallbackContext*>(context);
    ReadCallbackContext read{&stream.stream.read, stream.failure};
    return SafeRead(data, size, count, &read);
}

int SafeMultipartSeek(void* context, curl_off_t offset, int origin) noexcept {
    MultipartCallbackContext& stream = *static_cast<MultipartCallbackContext*>(context);
    try {
        return stream.stream.seek && stream.stream.seek(offset, origin) ? CURL_SEEKFUNC_OK : CURL_SEEKFUNC_FAIL;
    } catch (...) {
        RecordCallbackFailure(stream.failure, CallbackFailure::Exception);
        return CURL_SEEKFUNC_FAIL;
    }
}

void FreeMultipartContext(void* context) noexcept {
    const std::unique_ptr<MultipartCallbackContext> stream{static_cast<MultipartCallbackContext*>(context)};
}
} // namespace cpr::detail
