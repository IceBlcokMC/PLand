#include "MathExprEvaluator.h"

#include <cassert>
#include <cmath>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <fmt/format.h>

#pragma warning(disable : 4702)
#include "exprtk.hpp"
#include <magic_enum.hpp>
#pragma warning(default : 4702)

namespace land {

namespace {

// 表达式深度和局部容器大小上限，避免配置中的公式消耗过多资源
constexpr std::size_t kMaxStackDepth      = 200;
constexpr std::size_t kMaxNodeDepth       = 2000;
constexpr std::size_t kMaxLocalVectorSize = 4096;
constexpr std::size_t kMaxLoopIterations  = 10000;

std::mt19937& randomEngine() {
    thread_local std::mt19937 engine{std::random_device{}()};
    return engine;
}

/// 返回 [0, 1) 区间内的随机数
double randomNum() {
    thread_local std::uniform_real_distribution<double> distribution{0.0, 1.0};
    return distribution(randomEngine());
}

/// 返回 [min, max) 区间内的随机数；参数非法时返回 NaN
double randomNumRange(double min, double max) {
    if (!std::isfinite(min) || !std::isfinite(max)) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    if (min > max) {
        std::swap(min, max);
    }
    std::uniform_real_distribution<double> distribution{min, max};
    return distribution(randomEngine());
}

/// 限制循环最大执行次数，表达式无法无限循环
struct LoopRuntimeCheck final : exprtk::loop_runtime_check {
    LoopRuntimeCheck() {
        loop_set            = exprtk::loop_runtime_check::e_all_loops;
        max_loop_iterations = kMaxLoopIterations;
    }
};

/// 越界访问局部向量时抛出异常，由 evaluate 捕获
struct VectorRuntimeCheck final : exprtk::vector_access_runtime_check {};

/// 把自定义回调适配成 exprtk 可变参数函数
struct CustomFunctionAdapter final : exprtk::ivararg_function<double> {
    MathExprEvaluator::Function function;

    explicit CustomFunctionAdapter(MathExprEvaluator::Function fn) : function(std::move(fn)) {}

    double operator()(std::vector<double> const& args) override { return function(std::span<double const>{args}); }
};

} // namespace

struct MathExprEvaluator::Impl {
    using SymbolTable = exprtk::symbol_table<double>;
    using Expression  = exprtk::expression<double>;
    using Parser      = exprtk::parser<double>;
    using FunctionMap =
        std::unordered_map<std::string, std::unique_ptr<CustomFunctionAdapter>, StringHash, StringEqual>;

    InitFlags   flags{InitFlags::None};
    EntryMap    variables;
    EntryMap    constants;
    FunctionMap functions;

    /// symbol_table 保存运行时检查对象的指针，因此这两个对象需要先于 expression 创建、晚于它析构
    LoopRuntimeCheck   loopCheck;
    VectorRuntimeCheck vectorCheck;

    std::unique_ptr<SymbolTable> symbolTable;
    std::unique_ptr<Expression>  expression;
    std::string                  lastExpr;
    /// 是否成功编译过表达式并保存了 lastExpr
    bool hasCompiledExpr{false};
    /// 符号变化后旧表达式已丢弃，需要按 lastExpr 重新编译
    bool needsRecompile{false};

    explicit Impl(InitFlags initFlags) : flags(initFlags) {
        bool const ok = rebuildSymbolTable();
        assert(ok);
        (void)ok;
    }

    /// 丢弃旧表达式并标记需要重编；旧 AST 引用的符号表可能已变化，不能继续使用
    void markSymbolsChanged() {
        expression.reset();
        if (hasCompiledExpr) {
            needsRecompile = true;
        }
    }

    /// 清空所有编译状态；编译显式失败或从未成功编译时使用
    void clearCompiledState() {
        expression.reset();
        lastExpr.clear();
        hasCompiledExpr = false;
        needsRecompile  = false;
    }

    /// 按当前变量、常量和函数重建符号表；调用前必须已丢弃引用旧符号表的表达式
    bool rebuildSymbolTable() {
        // 符号表设为不可变，公式中不能给变量或常量赋值
        auto table = std::make_unique<SymbolTable>(SymbolTable::e_immutable);
        bool ok    = true;

        for (auto const& [name, value] : constants) {
            if (!table->add_constant(name, value)) {
                ok = false;
            }
        }
        for (auto& [name, value] : variables) {
            if (!table->add_variable(name, value, false)) {
                ok = false;
            }
        }
        if (!hasFlag(flags, InitFlags::WithoutRandomFunc)) {
            if (!table->add_function("random_num", &randomNum)) {
                ok = false;
            }
            if (!table->add_function("random_num_range", &randomNumRange)) {
                ok = false;
            }
        }
        for (auto& [name, adapter] : functions) {
            if (!table->add_function(name, *adapter)) {
                ok = false;
            }
        }

        symbolTable = std::move(table);
        return ok;
    }
};

MathExprEvaluator::MathExprEvaluator() : MathExprEvaluator(InitFlags::None) {}
MathExprEvaluator::MathExprEvaluator(InitFlags flags) : impl(std::make_unique<Impl>(flags)) {}
MathExprEvaluator::~MathExprEvaluator()                                       = default;
MathExprEvaluator::MathExprEvaluator(MathExprEvaluator&&) noexcept            = default;
MathExprEvaluator& MathExprEvaluator::operator=(MathExprEvaluator&&) noexcept = default;

bool MathExprEvaluator::addVariable(std::string_view name, double initialValue) {
    if (!impl || name.empty()) {
        return false;
    }
    if (impl->variables.contains(name) || impl->constants.contains(name) || impl->functions.contains(name)) {
        return false;
    }

    auto [it, inserted] = impl->variables.emplace(std::string{name}, initialValue);
    if (!inserted) {
        return false;
    }
    // 绑定 map 中元素的引用；unordered_map 扩容不会使元素引用失效
    if (!impl->symbolTable->add_variable(it->first, it->second, false)) {
        impl->variables.erase(it);
        return false;
    }

    impl->markSymbolsChanged();
    return true;
}

bool MathExprEvaluator::setVariable(std::string_view name, double value) {
    if (!impl) {
        return false;
    }
    auto it = impl->variables.find(name);
    if (it == impl->variables.end()) {
        return false;
    }
    it->second = value;
    return true;
}

std::optional<double> MathExprEvaluator::getVariable(std::string_view name) const {
    if (!impl) {
        return std::nullopt;
    }
    auto it = impl->variables.find(name);
    if (it == impl->variables.end()) {
        return std::nullopt;
    }
    return it->second;
}

MathExprEvaluator::EntryMap const& MathExprEvaluator::getVariables() const {
    static EntryMap const empty;
    return impl ? impl->variables : empty;
}

void MathExprEvaluator::clearVariables() {
    if (!impl) {
        return;
    }
    // 先丢弃引用旧变量的表达式，再清空变量并重建符号表
    impl->markSymbolsChanged();
    impl->variables.clear();
    bool const ok = impl->rebuildSymbolTable();
    assert(ok);
    (void)ok;
}

bool MathExprEvaluator::addConstant(std::string_view name, double value) {
    if (!impl || name.empty()) {
        return false;
    }
    if (impl->variables.contains(name) || impl->constants.contains(name) || impl->functions.contains(name)) {
        return false;
    }

    auto [it, inserted] = impl->constants.emplace(std::string{name}, value);
    if (!inserted) {
        return false;
    }
    if (!impl->symbolTable->add_constant(it->first, value)) {
        impl->constants.erase(it);
        return false;
    }

    impl->markSymbolsChanged();
    return true;
}

bool MathExprEvaluator::setConstant(std::string_view name, double value) {
    if (!impl) {
        return false;
    }
    auto it = impl->constants.find(name);
    if (it == impl->constants.end()) {
        return false;
    }
    if (it->second == value) {
        return true;
    }
    it->second = value;
    // 常量值会在编译时折进表达式，修改后需要重新编译
    impl->markSymbolsChanged();
    return true;
}

std::optional<double> MathExprEvaluator::getConstant(std::string_view name) const {
    if (!impl) {
        return std::nullopt;
    }
    auto it = impl->constants.find(name);
    if (it == impl->constants.end()) {
        return std::nullopt;
    }
    return it->second;
}

MathExprEvaluator::EntryMap const& MathExprEvaluator::getConstants() const {
    static EntryMap const empty;
    return impl ? impl->constants : empty;
}

bool MathExprEvaluator::addFunction(std::string_view name, Function function) {
    if (!impl || name.empty() || !function) {
        return false;
    }
    if (impl->variables.contains(name) || impl->constants.contains(name) || impl->functions.contains(name)) {
        return false;
    }

    auto adapter = std::make_unique<CustomFunctionAdapter>(std::move(function));
    // symbol_table 保存适配器引用，适配器由 unique_ptr 持有，地址在 map 扩容时保持不变
    if (!impl->symbolTable->add_function(std::string{name}, *adapter)) {
        return false;
    }

    impl->functions.emplace(std::string{name}, std::move(adapter));
    impl->markSymbolsChanged();
    return true;
}

bool MathExprEvaluator::isCompiled() const {
    return impl && impl->hasCompiledExpr && !impl->needsRecompile && impl->expression != nullptr;
}

bool MathExprEvaluator::needsRecompile() const { return impl && impl->needsRecompile; }

ll::Expected<> MathExprEvaluator::compile(std::string_view expr) {
    if (!impl) {
        return ll::makeStringError("MathExprEvaluator is moved-from");
    }
    if (impl->hasCompiledExpr && !impl->needsRecompile && impl->expression
        && std::string_view{impl->lastExpr} == expr) {
        return {};
    }

    std::string code{expr};
    // 先丢弃旧表达式，再重建符号表，避免旧 AST 或旧符号引用失效地址
    impl->expression.reset();
    impl->needsRecompile = false;

    if (!impl->rebuildSymbolTable()) {
        impl->clearCompiledState();
        return ll::makeStringError("failed to rebuild symbol table");
    }

    auto expression = std::make_unique<Impl::Expression>();
    if (!expression->register_symbol_table(*impl->symbolTable)) {
        impl->clearCompiledState();
        return ll::makeStringError("failed to register symbol table");
    }

    Impl::Parser parser;
    auto&        settings = parser.settings();
    settings.set_max_stack_depth(kMaxStackDepth);
    settings.set_max_node_depth(kMaxNodeDepth);
    settings.set_max_local_vector_size(kMaxLocalVectorSize);
    parser.register_loop_runtime_check(impl->loopCheck);
    parser.register_vector_access_runtime_check(impl->vectorCheck);

    if (!parser.compile(code, *expression)) {
        std::string message;
        for (std::size_t i = 0; i < parser.error_count(); ++i) {
            auto error = parser.get_error(i);
            exprtk::parser_error::update_error(error, code);
            if (!message.empty()) {
                message += '\n';
            }
            message += fmt::format(
                "ExprTK error {}: type={}, pos={}, line={}, col={}, msg={}",
                i,
                magic_enum::enum_name(error.mode),
                error.token.position,
                error.line_no,
                error.column_no,
                error.diagnostic
            );
        }
        if (message.empty()) {
            message = "ExprTK error: unknown compile error";
        }
        impl->clearCompiledState();
        return ll::makeStringError(message);
    }

    impl->expression      = std::move(expression);
    impl->lastExpr        = std::move(code);
    impl->hasCompiledExpr = true;
    impl->needsRecompile  = false;
    return {};
}

ll::Expected<> MathExprEvaluator::recompile() {
    if (!impl) {
        return ll::makeStringError("MathExprEvaluator is moved-from");
    }
    if (impl->hasCompiledExpr && !impl->needsRecompile && impl->expression) {
        return {};
    }
    if (!impl->hasCompiledExpr) {
        return ll::makeStringError("no compiled expression to recompile");
    }
    std::string expr = impl->lastExpr;
    return compile(expr);
}

ll::Expected<double> MathExprEvaluator::evaluate() {
    if (!impl || !impl->hasCompiledExpr) {
        return ll::makeStringError("expression is not compiled");
    }

    if (impl->needsRecompile) {
        if (hasFlag(impl->flags, InitFlags::StrictSymbols)) {
            return ll::makeStringError("symbols modified since last compile; recompile required");
        }
        if (auto ok = recompile(); !ok) {
            return ll::forwardError(ok.error());
        }
    }

    if (!impl->expression) {
        return ll::makeStringError("expression is not compiled");
    }

    try {
        // 运行时检查通过抛异常报告违规，统一在这里转成错误返回值
        double const result = impl->expression->value();
        if (!std::isfinite(result)) {
            return ll::makeStringError("expression result is not finite");
        }
        return result;
    } catch (std::exception const& e) {
        return ll::makeStringError(fmt::format("expression evaluation failed: {}", e.what()));
    } catch (...) {
        return ll::makeStringError("expression evaluation failed: unknown exception");
    }
}

} // namespace land
