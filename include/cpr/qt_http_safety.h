/**
 * @file qt_http_safety.h
 * @brief 安全补丁头文件和运行库身份。
 * @author 黄凯
 * @date 2026-11-25
 */
#pragma once

#include "cpr/cprexport.h"

#define CPR_QT_HTTP_SAFETY_VERSION 1

namespace cpr {
/** @brief 返回包含源码提交的安全补丁构建标识，存储期为进程生命期。 */
CPR_EXPORT const char* GetQtHttpSafetyBuildId() noexcept;
} // namespace cpr
