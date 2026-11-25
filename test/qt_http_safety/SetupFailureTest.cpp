/**
 * @file SetupFailureTest.cpp
 * @brief 每个准备故障在独立进程验证，失败不得发出降级请求。
 * @author 黄凯
 * @date 2026-11-25
 */
#include "FaultInjection.h"
#include "cpr/cpr.h"
#include "cpr/qt_http_safety.h"
#include "cpr/setup_error.h"
#include <cstring>
#include <fstream>
#include <string>

namespace {
cpr::Multipart BuildMultipart(const std::string& path) {
    cpr::ReadCallback read{6, [offset = size_t{0}](char* buffer, size_t& size, intptr_t) mutable {
                               size = (std::min) (size, size_t{6} - offset);
                               std::memcpy(buffer, "STREAM" + offset, size);
                               offset += size;
                               return true;
                           }};
    return cpr::Multipart{{"file", cpr::File{path, "file.bin"}, "application/octet-stream"}, {"buffer", cpr::Buffer{path.begin(), path.end(), cpr::fs::path{"buffer.bin"}}, "application/octet-stream"}, {"text", "TEXT", "text/plain"}, {"stream", cpr::MultipartStream{std::move(read), "stream.bin"}, "application/octet-stream"}};
}
cpr::Response Perform(cpr::Session& session, const std::string& method) {
    if (method == "HEAD")
        return session.Head();
    if (method == "POST")
        return session.Post();
    if (method == "PUT")
        return session.Put();
    if (method == "PATCH")
        return session.Patch();
    if (method == "DELETE")
        return session.Delete();
    if (method == "OPTIONS")
        return session.Options();
    return session.Get();
}
} // namespace

namespace {
/** @brief 先构造既有资源，再注入替换失败，覆盖旧资源和局部守卫的销毁。 */
cpr::SetupStage ConfigureFailure(cpr::Session& session, const std::string& scenario, const std::string& path) {
    using cpr::testing::FailNthAllocation;
    using cpr::testing::FailSetOpt;
    using cpr::testing::FailurePoint;
    cpr::SetupStage expected = cpr::SetupStage::Option;
    session.PrepareGet();
    if (scenario == "success-tls-default" || scenario.rfind("tls-", 0) == 0) {
        cpr::SslOptions options;
        if (scenario == "tls-status")
            options.verify_status = true;
        if (scenario == "success-tls-default")
            FailSetOpt(CURLOPT_SSL_VERIFYSTATUS, CURLE_OUT_OF_MEMORY);
        if (scenario == "tls-peer")
            FailSetOpt(CURLOPT_SSL_VERIFYPEER, CURLE_OUT_OF_MEMORY);
        if (scenario == "tls-host")
            FailSetOpt(CURLOPT_SSL_VERIFYHOST, CURLE_OUT_OF_MEMORY);
        if (scenario == "tls-option")
            FailSetOpt(CURLOPT_SSLVERSION, CURLE_OUT_OF_MEMORY);
        session.SetSslOptions(options);
    }
    if (scenario == "timeout") {
        FailSetOpt(CURLOPT_TIMEOUT_MS, CURLE_OUT_OF_MEMORY);
        session.SetTimeout(cpr::Timeout{100});
    }
    if (scenario == "prepare")
        FailSetOpt(CURLOPT_NOBODY, CURLE_OUT_OF_MEMORY);
    if (scenario == "header-option")
        FailSetOpt(CURLOPT_HTTPHEADER, CURLE_OUT_OF_MEMORY);
    if (scenario == "resolve") {
        FailNthAllocation(FailurePoint::HeaderAppend, 2);
        session.SetResolves({cpr::Resolve{"localhost", "127.0.0.1"}});
    }
    if (scenario.rfind("header-", 0) == 0 && scenario != "header-option") {
        expected = cpr::SetupStage::Header;
        FailNthAllocation(FailurePoint::HeaderAppend, std::stoi(scenario.substr(7)));
    }
    if (scenario.rfind("mime", 0) == 0 || scenario == "success-multipart") {
        session.SetMultipart(BuildMultipart(path));
        session.PreparePost();
        expected = cpr::SetupStage::Mime;
        if (scenario == "mime-init")
            FailNthAllocation(FailurePoint::MimeInit, 1);
        if (scenario.rfind("mime-part-", 0) == 0)
            FailNthAllocation(FailurePoint::MimeAddPart, std::stoi(scenario.substr(10)));
        if (scenario.rfind("mime-field-", 0) == 0)
            FailNthAllocation(FailurePoint::MimeField, std::stoi(scenario.substr(11)));
        if (scenario == "mime-option") {
            expected = cpr::SetupStage::Option;
            FailSetOpt(CURLOPT_MIMEPOST, CURLE_OUT_OF_MEMORY);
        }
    }
    return expected;
}
} // namespace

/** @brief 准备注入、执行请求、断言明确错误；Release 也执行全部检查。 */
int main(int argc, char** argv) {
    CHECK_TEST(argc == 5);
    const std::string scenario = argv[1];
    const std::string method = argv[3];
    const std::string path = argv[4];
    cpr::testing::ResetFailures();
    bool caught = false;
    cpr::SetupStage expected = scenario == "resolve" ? cpr::SetupStage::Header : cpr::SetupStage::Option;
    // 准备：创建失败必须在 Session 构造前注入。
    if (scenario == "easy") {
        expected = cpr::SetupStage::Handle;
        cpr::testing::FailNthAllocation(cpr::testing::FailurePoint::EasyInit, 1);
    }
    if (scenario == "constructor-option")
        cpr::testing::FailSetOpt(CURLOPT_USERAGENT, CURLE_OUT_OF_MEMORY);
    try {
        cpr::Session session;
        session.SetUrl(cpr::Url{argv[2]});
        session.SetTimeout(cpr::Timeout{2000});
        session.SetProxies(cpr::Proxies{{"http", ""}});
        session.SetHeader(cpr::Header{{"X-Safety-A", "ALPHA"}, {"X-Safety-B", "BETA"}});
        expected = ConfigureFailure(session, scenario, path);
        // 执行：故障发生于内部准备路径时也不得发送。
        const cpr::Response response = Perform(session, method);
        CHECK_TEST(scenario.rfind("success", 0) == 0);
        CHECK_TEST(response.status_code == 200);
        CHECK_TEST(response.error.code == cpr::ErrorCode::OK);
    } catch (const cpr::SetupError& error) {
        const CURLcode expectedCode = scenario == "tls-status" ? CURLE_NOT_BUILT_IN : CURLE_OUT_OF_MEMORY;
        caught = error.GetStage() == expected && error.GetCurlCode() == expectedCode;
        if (scenario == "tls-status")
            caught = caught && error.GetOption() == CURLOPT_SSL_VERIFYSTATUS;
        CHECK_TEST(std::string(error.what()) == "cpr request setup failed");
        if (scenario == "timeout")
            caught = caught && error.GetOption() == CURLOPT_TIMEOUT_MS;
    }
    // 断言：失败进程正常退出、资源销毁，且创建锁没有因异常泄漏。
    CHECK_TEST(scenario.rfind("success", 0) == 0 || caught);
    CHECK_TEST(std::string(cpr::GetQtHttpSafetyBuildId()).find("1.15.1+qt-http-safety.1;source=") == 0);
    cpr::testing::ResetFailures();
    const cpr::Session recovery;
    std::printf("%s\n", cpr::GetQtHttpSafetyBuildId());
    return 0;
}
