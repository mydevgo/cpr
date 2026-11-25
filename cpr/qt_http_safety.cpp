/**
 * @file qt_http_safety.cpp
 * @brief 导出安全补丁构建身份。
 * @author 黄凯
 * @date 2026-11-25
 */
#include "cpr/qt_http_safety.h"

namespace cpr {
const char* GetQtHttpSafetyBuildId() noexcept {
    return "1.15.1+qt-http-safety.1;source=" CPR_QT_HTTP_SOURCE_COMMIT;
}
} // namespace cpr
