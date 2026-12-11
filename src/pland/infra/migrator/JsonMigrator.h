#pragma once
#include "DataMigrator.h"

#include <nlohmann/json.hpp>
#include <span>
#include <string_view>

namespace land::infra {

template <typename J>
struct JsonVersionAccessor {
    inline static constexpr std::string_view kVersionKey = "version";
    inline static int32_t                    getVersion(J const& j) { return j.value(kVersionKey, 0); }
    inline static void                       setVersion(J& j, int32_t version) { j[kVersionKey] = version; }
};

template <typename J = nlohmann::json>
class JsonMigrator : public DataMigrator<J, JsonVersionAccessor<J>> {
public:
    using Base = DataMigrator<J, JsonVersionAccessor<J>>;

    struct JsonNodeReMapper {
        std::string_view src;
        std::string_view dst;
    };

    /**
     * @brief 将 JSON 数据中 src 指向的节点移动到 dst
     *
     * @param root JSON 数据的引用，将被就地修改
     * @param src 源路径，RFC 6901 JSON Pointer
     * @param dst 目标路径，RFC 6901 JSON Pointer
     */
    inline static void mapPath(Base::container_t& root, std::string_view src, std::string_view dst) {
        using Ptr = typename Base::container_t::json_pointer;

        auto srcPtr = Ptr(std::string(src));
        if (root.contains(srcPtr)) {
            root[Ptr(std::string(dst))] = std::move(root[srcPtr]);

            // 从 src 的父节点中删除 src 的最后一段 key（仅删这一层成员，
            // 不递归清理空父节点，也不删除父节点本身）
            auto parentPtr = srcPtr.parent_pointer();
            if (root.contains(parentPtr)) {
                root[parentPtr].erase(srcPtr.back());
            }
        }
    }

    inline static void mapPath(Base::container_t& root, JsonNodeReMapper const& remapper) {
        mapPath(root, remapper.src, remapper.dst);
    }

    inline static void mapPath(Base::container_t& root, std::span<JsonNodeReMapper const> remappers) {
        for (auto const& remapper : remappers) {
            mapPath(root, remapper);
        }
    }
};

} // namespace land::infra