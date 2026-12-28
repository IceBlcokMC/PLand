#pragma once
#include <any>
#include <string>
#include <string_view>

namespace land::infra {

/**
 * @brief 错误分类接口
 *
 * 每个业务模块提供自己的分类实现，负责把模块错误码与上下文转换为本地化文案。
 */
class IErrorCategory {
public:
    virtual ~IErrorCategory() = default;

    [[nodiscard]] virtual std::string_view name() const noexcept = 0;

    [[nodiscard]] virtual std::string
    message(int value, std::any const& ctx, std::string_view locale) const noexcept = 0;
};

} // namespace land::infra
