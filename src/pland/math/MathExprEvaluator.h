#pragma once
#include "pland/Global.h"
#include "pland/utils/EnumUtils.h"

#include <ll/api/Expected.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>

namespace land {


/**
 * @brief 数学表达式求值器
 *
 * 先注册变量、常量、函数，再编译表达式，之后可反复修改数值并求值。
 * 符号变化后需要重新编译，严格模式下未重新编译就求值会返回错误。
 * 实例不可拷贝，非线程安全。
 */
class MathExprEvaluator {
    struct Impl;
    std::unique_ptr<Impl> impl;

public:
    MathExprEvaluator(MathExprEvaluator const&)            = delete;
    MathExprEvaluator& operator=(MathExprEvaluator const&) = delete;

    enum class InitFlags : std::uint8_t {
        None              = 0,
        WithoutRandomFunc = 1 << 0, ///< 不注册随机函数
        StrictSymbols     = 1 << 1, ///< 符号变化后未重新编译时求值报错
    };

    struct StringHash {
        using is_transparent = void;

        [[nodiscard]] std::size_t operator()(std::string_view value) const noexcept {
            return std::hash<std::string_view>{}(value);
        }
    };
    struct StringEqual {
        using is_transparent = void;

        [[nodiscard]] bool operator()(std::string_view lhs, std::string_view rhs) const noexcept { return lhs == rhs; }
    };
    using EntryMap = std::unordered_map<std::string, double, StringHash, StringEqual>;

    /**
     * @brief 自定义函数类型
     * @note 参数为按顺序传入的实参，返回值作为计算结果
     */
    using Function = std::function<double(std::span<double const>)>;

    LDAPI MathExprEvaluator();
    LDAPI explicit MathExprEvaluator(InitFlags flags);
    LDAPI ~MathExprEvaluator();

    LDAPI MathExprEvaluator(MathExprEvaluator&&) noexcept;

    LDAPI MathExprEvaluator& operator=(MathExprEvaluator&&) noexcept;

    /**
     * @brief 注册变量
     * @param name 变量名
     * @param initialValue 初始值
     * @return 成功返回 true，名字非法或重名返回 false
     */
    LDNDAPI bool addVariable(std::string_view name, double initialValue);

    /**
     * @brief 修改变量值
     * @param name 变量名
     * @param value 新值
     * @return 变量不存在返回 false
     */
    LDNDAPI bool setVariable(std::string_view name, double value);

    /**
     * @brief 查询变量值
     * @param name 变量名
     * @return 变量不存在时返回空
     */
    LDNDAPI std::optional<double> getVariable(std::string_view name) const;

    /**
     * @brief 获取全部变量
     */
    LDNDAPI EntryMap const& getVariables() const;

    /**
     * @brief 清空全部变量
     */
    LDAPI void clearVariables();

    /**
     * @brief 注册只读常量
     * @param name 常量名
     * @param value 常量值
     * @return 成功返回 true，名字非法或重名返回 false
     */
    LDNDAPI bool addConstant(std::string_view name, double value);

    /**
     * @brief 修改常量值
     * @param name 常量名
     * @param value 新值
     * @return 常量不存在返回 false
     */
    LDNDAPI bool setConstant(std::string_view name, double value);

    /**
     * @brief 查询常量值
     * @param name 常量名
     * @return 常量不存在时返回空
     */
    LDNDAPI std::optional<double> getConstant(std::string_view name) const;

    /**
     * @brief 获取全部常量
     */
    LDNDAPI EntryMap const& getConstants() const;

    /**
     * @brief 注册自定义函数
     * @param name 函数名
     * @param function 函数实现
     * @return 成功返回 true，名字非法、重名或回调为空返回 false
     */
    LDNDAPI bool addFunction(std::string_view name, Function function);

    /**
     * @brief 当前表达式是否已编译且可用
     */
    LDNDAPI bool isCompiled() const;

    /**
     * @brief 当前表达式是否因符号变化需要重新编译
     */
    LDNDAPI bool needsRecompile() const;

    /**
     * @brief 编译表达式
     * @param expr 表达式字符串
     * @return 失败时返回错误信息
     */
    LDNDAPI ll::Expected<> compile(std::string_view expr);

    /**
     * @brief 使用上次编译的表达式重新编译
     * @return 没有可重编的表达式或编译失败时返回错误
     */
    LDNDAPI ll::Expected<> recompile();

    /**
     * @brief 求值
     * @return 未编译、求值异常或结果非有限数时返回错误
     */
    LDNDAPI ll::Expected<double> evaluate();
};

LD_IMPL_ENUM_OPERATOR(MathExprEvaluator::InitFlags, |)
LD_IMPL_ENUM_OPERATOR(MathExprEvaluator::InitFlags, &)

} // namespace land
