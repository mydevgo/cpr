/**
 * @file setup_error.h
 * @brief 请求准备失败的受控错误，不保存请求数据。
 * @author 黄凯
 * @date 2026-11-25
 */
#pragma once

#include <curl/curl.h>
#include <stdexcept>

namespace cpr {
enum class SetupStage {
    Handle, ///< easy handle 创建。
    Option, ///< curl 选项设置。
    Header, ///< 头或解析列表追加。
    Mime    ///< MIME 创建与字段设置。
};

class SetupError : public std::runtime_error {
  public:
    /**
     * @brief 创建固定描述的准备错误，不保存敏感参数值。
     * @param stage 失败阶段。
     * @param code 原始 curl 错误。
     * @param option 失败选项，非选项错误时为零。
     */
    explicit SetupError(SetupStage stage, CURLcode code, CURLoption option = static_cast<CURLoption>(0)) : std::runtime_error("cpr request setup failed"), stage_(stage), code_(code), option_(option) {}
    /** @brief 获取失败阶段。 */
    [[nodiscard]] SetupStage GetStage() const noexcept {
        return stage_;
    }
    /** @brief 获取原始 curl 错误码。 */
    [[nodiscard]] CURLcode GetCurlCode() const noexcept {
        return code_;
    }
    /** @brief 获取失败选项，非选项错误返回零。 */
    [[nodiscard]] CURLoption GetOption() const noexcept {
        return option_;
    }

  private:
    SetupStage stage_;  ///< 失败阶段。
    CURLcode code_;     ///< 原始错误码。
    CURLoption option_; ///< 失败选项。
};
} // namespace cpr
