#pragma once
#include "pland/Global.h"
#include "pland/math/LandAABB.h"
#include <unordered_map>

namespace land {


/**
 * @brief 价格计算类
 */
class [[deprecated("Use MathExprEvaluator instead")]] PriceCalculate {
public:
    PriceCalculate() = delete;

public:
    struct Variable {
        using Impl = std::unordered_map<std::string, double>;

        Impl mImpl;

        LDNDAPI Variable();

        LDNDAPI Impl&       get();
        LDNDAPI Impl const& get() const;

        LDNDAPI Impl* operator->();

        template <typename T>
        decltype(auto) operator[](T&& key) {
            return mImpl[std::forward<T>(key)];
        }

        LDNDAPI static Variable make(LandAABB const& landPos, int dimensionId);
        LDNDAPI static Variable make(int height, int width, int depth, int dimensionId);
    };

public:
    /**
     * @brief 计算价格
     */
    LDNDAPI static ll::Expected<double> eval(std::string const& code, Variable const& variables);

    /**
     * @brief 计算折扣价
     */
    LDNDAPI static int64_t calculateDiscountPrice(double originalPrice, double discountRate);

    /**
     * @brief 计算退款金额
     */
    LDNDAPI static int64_t calculateRefundsPrice(double originalPrice, double refundRate);
};


namespace internals {

LDNDAPI double random_num();
LDNDAPI double random_num_range(double min, double max);

} // namespace internals


} // namespace land
