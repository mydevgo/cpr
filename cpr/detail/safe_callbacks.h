/**
 * @file safe_callbacks.h
 * @brief C 回调的稳定上下文和异常隔离入口，不安装。
 * @author 黄凯
 * @date 2026-11-25
 */
#pragma once

#include "cpr/callback.h"
#include "cpr/error.h"
#include "cpr/multipart.h"
#include "cpr/sse.h"
#include <fstream>
#include <string>

namespace cpr::detail {
template <typename T>
struct CallbackContext {
    T* callback{};              ///< Session 持有的回调或接收器。
    CallbackFailure* failure{}; ///< 同一次传输的首个本地失败。
};
using ReadCallbackContext = CallbackContext<const ReadCallback>;
using HeaderCallbackContext = CallbackContext<const HeaderCallback>;
using WriteCallbackContext = CallbackContext<const WriteCallback>;
using StringCallbackContext = CallbackContext<std::string>;
using FileCallbackContext = CallbackContext<std::ofstream>;
using DebugCallbackContext = CallbackContext<const DebugCallback>;
using SseCallbackContext = CallbackContext<ServerSentEventCallback>;

struct MultipartCallbackContext {
    MultipartStream stream;     ///< MIME 独占的回调副本及其捕获资源。
    CallbackFailure* failure{}; ///< Session 回调状态，传输期间有效。
};

/** @brief 只保存首个失败，避免收尾阶段覆盖根因。 */
void RecordCallbackFailure(CallbackFailure* failure, CallbackFailure value) noexcept;
/**
 * @brief 在乘法前检查容量，失败不触碰数据指针。
 * @return 可表示时写入 bytes 并返回 true，否则保存失败原因。
 */
bool CheckedCallbackSize(size_t size, size_t count, size_t& bytes, CallbackFailure* failure) noexcept;
/**
 * @brief 安全读取，context 和接收缓冲区在调用期间有效。
 * @return 读取字节数，失败返回 CURL_READFUNC_ABORT。
 */
size_t SafeRead(char* data, size_t size, size_t count, ReadCallbackContext* context) noexcept;
/**
 * @brief 安全响应头回调，先检查容量再调用用户代码。
 * @return 已接收字节数，失败返回零。
 */
size_t SafeHeader(char* data, size_t size, size_t count, HeaderCallbackContext* context) noexcept;
/**
 * @brief 安全写回调，异常只记录在稳定上下文中。
 * @return 已接收字节数，失败返回零。
 */
size_t SafeWrite(char* data, size_t size, size_t count, WriteCallbackContext* context) noexcept;
/**
 * @brief 向上下文持有的字符串追加接收内容。
 * @return 已接收字节数，分配异常或溢出返回零。
 */
size_t SafeStringWrite(char* data, size_t size, size_t count, StringCallbackContext* context) noexcept;
/**
 * @brief 文件写入检查流状态与长度转换，不释放调用方的文件流。
 * @return 实际成功写入长度；流失败、异常或溢出返回零。
 */
size_t SafeFileWrite(char* data, size_t size, size_t count, FileCallbackContext* context) noexcept;
/**
 * @brief SSE 解析和用户回调的 C 边界。
 * @return 已消费字节数，解析或用户异常返回零。
 */
size_t SafeSseWrite(char* data, size_t size, size_t count, SseCallbackContext* context) noexcept;
/**
 * @brief debug 异常只记录并隔离，不承诺 curl 中止。
 * @return 始终为零，curl 不保证按此返回值中止。
 */
int SafeDebug(CURL* handle, curl_infotype type, char* data, size_t bytes, DebugCallbackContext* context) noexcept;
/**
 * @brief multipart 读取共用容量检查与首个失败状态。
 * @return 已读取长度，失败返回 CURL_READFUNC_ABORT。
 */
size_t SafeMultipartRead(char* data, size_t size, size_t count, void* context) noexcept;
/**
 * @brief multipart 定位异常隔离，不向 C 调用者传播异常。
 * @return CURL_SEEKFUNC_OK 或 CURL_SEEKFUNC_FAIL。
 */
int SafeMultipartSeek(void* context, curl_off_t offset, int origin) noexcept;
/** @brief curl 释放 MIME 时回收流的捕获资源。 */
void FreeMultipartContext(void* context) noexcept;

/**
 * @brief 进度与取消入口，异常不能跨越 curl C 栈。
 * @return 继续返回零，中止或异常返回 1。
 */
template <typename T>
int SafeProgress(CallbackContext<const T>* context, cpr_pf_arg_t totalDown, cpr_pf_arg_t down, cpr_pf_arg_t totalUp, cpr_pf_arg_t up) noexcept {
    try {
        return (*context->callback)(totalDown, down, totalUp, up) ? 0 : 1;
    } catch (...) {
        RecordCallbackFailure(context->failure, CallbackFailure::Exception);
        return 1;
    }
}

struct SafeCallbacks {
    CallbackFailure failure{CallbackFailure::None};           ///< 每次准备请求前重置。
    ReadCallbackContext read;                                 ///< 普通上传。
    HeaderCallbackContext header;                             ///< 用户响应头。
    WriteCallbackContext write;                               ///< 用户正文。
    CallbackContext<const ProgressCallback> progress;         ///< 普通进度。
    CallbackContext<const CancellationCallback> cancellation; ///< 取消与进度组合。
    DebugCallbackContext debug;                               ///< 受保护的调试输出。
    SseCallbackContext sse;                                   ///< SSE 消费。
    StringCallbackContext body;                               ///< 默认正文字符串。
    StringCallbackContext rawHeader;                          ///< 默认响应头字符串。
    FileCallbackContext file;                                 ///< 默认文件下载。
};
} // namespace cpr::detail
