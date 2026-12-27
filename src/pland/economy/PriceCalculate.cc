#include "pland/economy/PriceCalculate.h"
#include "pland/aabb/LandAABB.h"


#pragma warning(disable : 4702)
#include "exprtk.hpp"

#include <magic_enum.hpp>
#pragma warning(default : 4702)

namespace land {

PriceCalculate::Variable::Variable() = default;
PriceCalculate::Variable::Impl*       PriceCalculate::Variable::operator->() { return &mImpl; }
PriceCalculate::Variable::Impl&       PriceCalculate::Variable::get() { return mImpl; }
PriceCalculate::Variable::Impl const& PriceCalculate::Variable::get() const { return mImpl; }


PriceCalculate::Variable PriceCalculate::Variable::make(LandAABB const& landPos, int dimensionId) {
    Variable result;
    result["height"]      = landPos.getBlockCountY();
    result["width"]       = landPos.getBlockCountZ();
    result["depth"]       = landPos.getBlockCountX();
    result["square"]      = static_cast<double>(landPos.getSquare());
    result["volume"]      = static_cast<double>(landPos.getVolume());
    result["dimensionId"] = static_cast<double>(dimensionId);
    return result;
}

PriceCalculate::Variable PriceCalculate::Variable::make(int height, int width, int depth, int dimensionId) {
    Variable result;
    result["height"]      = height;
    result["width"]       = width;
    result["depth"]       = depth;
    result["square"]      = width * depth;
    result["volume"]      = height * width * depth;
    result["dimensionId"] = (double)dimensionId; // 添加维度ID
    return result;
}


ll::Expected<double> PriceCalculate::eval(std::string const& code, Variable const& variables) {
    exprtk::symbol_table<double> symbols;

    for (auto& [key, value] : variables.get()) {
        symbols.add_constant(key, value);
    }

    symbols.add_function("random_num", &internals::random_num);
    symbols.add_function("random_num_range", &internals::random_num_range);

    // 解析表达式
    exprtk::expression<double> expr;
    expr.register_symbol_table(symbols);

    // 编译表达式
    exprtk::parser<double> parser;
    if (!parser.compile(code, expr)) {
        std::ostringstream oss;
        for (std::size_t i = 0; i < parser.error_count(); ++i) {
            auto const& error = parser.get_error(i);
            oss << fmt::format(
                "ExprTK error {}: type={}, pos={}, msg={}",
                i,
                magic_enum::enum_name(error.mode),
                error.token.position,
                error.diagnostic
            );
        }
        return ll::makeStringError(oss.str());
    }

    return expr.value(); // 计算结果
}


int64_t PriceCalculate::calculateDiscountPrice(double originalPrice, double discountRate) {
    // discountRate为1时表示原价，为0.9时表示打9折
    return static_cast<int64_t>(originalPrice * discountRate);
}

int64_t PriceCalculate::calculateRefundsPrice(double originalPrice, double refundRate) {
    // refundRate为1时表示全额退款，为0.9时表示退还90%
    return static_cast<int64_t>(originalPrice * refundRate);
}


namespace internals {

double random_num() {
    static std::random_device               rd;
    static std::mt19937                     gen(rd());
    static std::uniform_real_distribution<> dis(0.0, 1.0);
    return dis(gen);
}

double random_num_range(double min, double max) {
    static std::random_device        rd;
    static std::mt19937              gen(rd());
    std::uniform_real_distribution<> dis(min, max);
    return dis(gen);
}

} // namespace internals


} // namespace land
