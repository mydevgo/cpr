#include "cpr/curlholder.h"
#include "cpr/secure_string.h"
#include "detail/checked_curl.h"
#include <cassert>
#include <curl/curl.h>
#include <curl/easy.h>
#include <string_view>

namespace cpr {
CurlHolder::CurlHolder() {
    /**
     * Allow multithreaded access to CPR by locking curl_easy_init().
     * curl_easy_init() is not thread safe.
     * References:
     * https://curl.haxx.se/libcurl/c/curl_easy_init.html
     * https://curl.haxx.se/libcurl/c/threadsafe.html
     **/
    const std::lock_guard<std::mutex> lock{curl_easy_init_mutex_()};
    // 创建失败时仍释放全局创建锁，其他 Session 可以继续创建。
    handle = detail::CheckedEasyInit();
}

CurlHolder::CurlHolder(CurlHolder&& old) noexcept : handle(old.handle), chunk(old.chunk), resolveCurlList(old.resolveCurlList), multipart(old.multipart), error(old.error) {
    // Avoid double free
    old.handle = nullptr;
    old.chunk = nullptr;
    old.resolveCurlList = nullptr;
    old.multipart = nullptr;
}

CurlHolder::~CurlHolder() {
    curl_slist_free_all(chunk);
    curl_slist_free_all(resolveCurlList);
    curl_mime_free(multipart);
    curl_easy_cleanup(handle);
}

CurlHolder& CurlHolder::operator=(CurlHolder&& old) noexcept {
    // Free the previous stuff
    curl_slist_free_all(chunk);
    curl_slist_free_all(resolveCurlList);
    curl_mime_free(multipart);
    curl_easy_cleanup(handle);

    // Move
    handle = old.handle;
    chunk = old.chunk;
    resolveCurlList = old.resolveCurlList;
    multipart = old.multipart;
    error = old.error;

    // Avoid double free
    old.handle = nullptr;
    old.chunk = nullptr;
    old.resolveCurlList = nullptr;
    old.multipart = nullptr;
    return *this;
}

util::SecureString CurlHolder::urlEncode(std::string_view s) const {
    assert(handle);
    char* output = curl_easy_escape(handle, s.data(), static_cast<int>(s.length()));
    if (output) {
        util::SecureString result = output;
        curl_free(output);
        return result;
    }
    return "";
}

util::SecureString CurlHolder::urlDecode(std::string_view s) const {
    assert(handle);
    char* output = curl_easy_unescape(handle, s.data(), static_cast<int>(s.length()), nullptr);
    if (output) {
        util::SecureString result = output;
        curl_free(output);
        return result;
    }
    return "";
}
} // namespace cpr
