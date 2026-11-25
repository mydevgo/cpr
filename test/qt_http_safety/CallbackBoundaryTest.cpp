/**
 * @file CallbackBoundaryTest.cpp
 * @brief 独立进程验证回调异常不穿越 curl C 边界。
 * @author 黄凯
 * @date 2026-11-25
 */
#include "FaultInjection.h"
#include "cpr/cpr.h"
#include "detail/safe_callbacks.h"
#include <cstring>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>

namespace {
/** @brief 为各回调安装确定性故障，不在测试入口吞掉失败当成通过。 */
void ConfigureCallback(cpr::Session& session, const std::string& scenario) {
    if (scenario == "write") {
        session.SetWriteCallback(cpr::WriteCallback{[](std::string_view, intptr_t) -> bool { throw std::runtime_error("marker"); }});
    } else if (scenario == "header") {
        session.SetHeaderCallback(cpr::HeaderCallback{[](std::string_view, intptr_t) -> bool { throw std::runtime_error("marker"); }});
    } else if (scenario == "progress" || scenario == "cancellation-progress") {
        if (scenario == "cancellation-progress")
            session.SetCancellationParam(std::make_shared<std::atomic_bool>(false));
        session.SetProgressCallback(cpr::ProgressCallback{[](cpr::cpr_pf_arg_t, cpr::cpr_pf_arg_t, cpr::cpr_pf_arg_t, cpr::cpr_pf_arg_t, intptr_t) -> bool { throw std::runtime_error("marker"); }});
    } else if (scenario == "debug") {
        session.SetDebugCallback(cpr::DebugCallback{[](cpr::DebugCallback::InfoType, std::string_view, intptr_t) { throw std::runtime_error("marker"); }});
    } else if (scenario == "allocation" || scenario == "allocation-body") {
        if (scenario == "allocation-body")
            session.SetHeaderCallback(cpr::HeaderCallback{[](std::string_view, intptr_t) { return true; }});
        cpr::testing::FailNthAllocation(cpr::testing::FailurePoint::StringAppend, 1);
    } else if (scenario == "read" || scenario == "oversize-read") {
        session.SetReadCallback(cpr::ReadCallback{6, [scenario](char*, size_t& size, intptr_t) -> bool {
                                                      if (scenario == "read")
                                                          throw std::runtime_error("marker");
                                                      ++size;
                                                      return true;
                                                  }});
    } else if (scenario == "multipart-read" || scenario == "multipart-seek" || scenario == "multipart-oversize") {
        cpr::ReadCallback read{6, [scenario, offset = size_t{0}](char* buffer, size_t& size, intptr_t) mutable {
                                   if (scenario == "multipart-read")
                                       throw std::runtime_error("marker");
                                   if (scenario == "multipart-oversize") {
                                       ++size;
                                       return true;
                                   }
                                   size = (std::min) (size, size_t{6} - offset);
                                   std::memcpy(buffer, "STREAM" + offset, size);
                                   offset += size;
                                   return true;
                               }};
        session.SetMultipart(cpr::Multipart{{"stream", cpr::MultipartStream{std::move(read), "stream.bin", [](cpr::cpr_off_t, int) -> bool { throw std::runtime_error("marker"); }}}});
    }
}

/** @brief 容量溢出必须在调用用户函数或触碰一个字节的缓冲区之前失败。 */
int CheckOverflow(const std::string& scenario) {
    // 准备。
    char byte{};
    const size_t maximum = (std::numeric_limits<size_t>::max)();
    cpr::CallbackFailure failure = cpr::CallbackFailure::None;
    size_t result{};
    // 执行。
    if (scenario == "overflow-read") {
        const cpr::ReadCallback callback{[](char*, size_t&, intptr_t) -> bool { throw 1; }};
        cpr::detail::ReadCallbackContext context{&callback, &failure};
        result = cpr::detail::SafeRead(&byte, maximum, 2, &context);
        CHECK_TEST(result == CURL_READFUNC_ABORT);
    } else if (scenario == "overflow-header") {
        const cpr::HeaderCallback callback{[](std::string_view, intptr_t) -> bool { throw 1; }};
        cpr::detail::HeaderCallbackContext context{&callback, &failure};
        result = cpr::detail::SafeHeader(&byte, maximum, 2, &context);
        CHECK_TEST(result == 0);
    } else if (scenario == "overflow-write") {
        const cpr::WriteCallback callback{[](std::string_view, intptr_t) -> bool { throw 1; }};
        cpr::detail::WriteCallbackContext context{&callback, &failure};
        result = cpr::detail::SafeWrite(&byte, maximum, 2, &context);
        CHECK_TEST(result == 0);
    } else if (scenario == "overflow-file") {
        std::ofstream file;
        cpr::detail::FileCallbackContext context{&file, &failure};
        result = cpr::detail::SafeFileWrite(&byte, maximum, 1, &context);
        CHECK_TEST(result == 0);
    } else {
        std::string target;
        cpr::detail::StringCallbackContext context{&target, &failure};
        result = cpr::detail::SafeStringWrite(&byte, maximum, 2, &context);
        CHECK_TEST(result == 0);
        CHECK_TEST(target.empty());
    }
    // 断言：不是由用户回调异常产生的假阳性。
    CHECK_TEST(failure == cpr::CallbackFailure::SizeOverflow);
    return 0;
}

/** @brief 默认文件流 failbit 和异常模式都报告独立本地错误。 */
int CheckFile(cpr::Session& session, const std::string& scenario) {
    // 准备：未打开的文件流确定性地产生写失败。
    std::ofstream file;
    if (scenario == "file-exception")
        file.exceptions(std::ios::badbit | std::ios::failbit);
    // 执行。
    const cpr::Response response = session.Download(file);
    // 断言。
    CHECK_TEST(response.error.code != cpr::ErrorCode::OK);
    CHECK_TEST(response.callback_failure == cpr::CallbackFailure::FileWrite);
    CHECK_TEST(file.fail());
    return 0;
}

/** @brief 旧 util 签名独立调用也必须隔离异常并检查长度。 */
int CheckLegacy() {
    // 准备。
    char byte{};
    const cpr::ReadCallback read{[](char*, size_t&, intptr_t) -> bool { throw 1; }};
    const cpr::WriteCallback write{[](std::string_view, intptr_t) -> bool { throw 1; }};
    const cpr::HeaderCallback header{[](std::string_view, intptr_t) -> bool { throw 1; }};
    const cpr::ProgressCallback progress{[](cpr::cpr_pf_arg_t, cpr::cpr_pf_arg_t, cpr::cpr_pf_arg_t, cpr::cpr_pf_arg_t, intptr_t) -> bool { throw 1; }};
    const cpr::DebugCallback debug{[](cpr::DebugCallback::InfoType, std::string_view, intptr_t) { throw 1; }};
    std::string target;
    std::ofstream file;
    // 执行与断言：返回中止值，无异常逃出。
    CHECK_TEST(cpr::util::readUserFunction(&byte, 1, 1, &read) == CURL_READFUNC_ABORT);
    CHECK_TEST(cpr::util::writeUserFunction(&byte, 1, 1, &write) == 0);
    CHECK_TEST(cpr::util::headerUserFunction(&byte, 1, 1, &header) == 0);
    CHECK_TEST(cpr::util::progressUserFunction(&progress, 0, 0, 0, 0) == 1);
    CHECK_TEST(cpr::util::debugUserFunction(nullptr, CURLINFO_TEXT, &byte, 1, &debug) == 0);
    CHECK_TEST(cpr::util::writeFileFunction(&byte, 1, 1, &file) == 0);
    CHECK_TEST(cpr::util::writeFunction(&byte, (std::numeric_limits<size_t>::max)(), 2, &target) == 0);
    CHECK_TEST(target.empty());
    return 0;
}
} // namespace

/** @brief 准备回调、执行真实 HTTP、断言错误类别和可回收的 Session。 */
int main(int argc, char** argv) {
    CHECK_TEST(argc >= 3);
    const std::string scenario = argv[1];
    try {
        if (scenario == "legacy")
            return CheckLegacy();
        if (scenario.rfind("overflow-", 0) == 0)
            return CheckOverflow(scenario);
        // 准备。
        cpr::Session session;
        session.SetUrl(cpr::Url{argv[2]});
        session.SetTimeout(cpr::Timeout{2000});
        session.SetProxies(cpr::Proxies{{"http", ""}});
        ConfigureCallback(session, scenario);
        if (scenario == "file" || scenario == "file-exception")
            return CheckFile(session, scenario);
        // 执行。
        const bool upload = scenario == "read" || scenario == "oversize-read" || scenario.rfind("multipart-", 0) == 0;
        const cpr::Response response = upload ? session.Post() : session.Get();
        // 断言。
        CHECK_TEST((scenario == "debug") == (response.error.code == cpr::ErrorCode::OK));
        const cpr::CallbackFailure expected = scenario == "oversize-read" || scenario == "multipart-oversize" ? cpr::CallbackFailure::InvalidReadSize : cpr::CallbackFailure::Exception;
        CHECK_TEST(response.callback_failure == expected);
        // 再次准备清除上一轮失败，成功响应不能继承错误类别。
        session.SetWriteCallback(cpr::WriteCallback{});
        session.SetHeaderCallback(cpr::HeaderCallback{});
        session.SetProgressCallback(cpr::ProgressCallback{});
        session.SetDebugCallback(cpr::DebugCallback{});
        session.SetReadCallback(cpr::ReadCallback{});
        session.RemoveContent();
        session.SetUrl(cpr::Url{std::string(argv[2]).substr(0, std::string(argv[2]).find_last_of('/')) + "/echo"});
        const cpr::Response recovery = session.Get();
        CHECK_TEST(recovery.error.code == cpr::ErrorCode::OK);
        CHECK_TEST(recovery.callback_failure == cpr::CallbackFailure::None);
    } catch (...) {
        std::fprintf(stderr, "异常穿越传输边界\n");
        return 2;
    }
    return 0;
}
