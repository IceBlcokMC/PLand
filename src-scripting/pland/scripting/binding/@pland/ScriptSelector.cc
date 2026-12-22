#include "pland/scripting/binding/Modules.h"
#include "pland/scripting/pch.h"

#include "pland/PLand.h"
#include "pland/aabb/LandAABB.h"
#include "pland/reflect/TypeName.h"
#include "pland/selector/ISelector.h"
#include "pland/selector/SelectorBase.h"
#include "pland/selector/SelectorId.h"
#include "pland/selector/SelectorManager.h"
#include "pland/selector/TwoPointSelector.h"

#include <mc/deps/core/string/HashedString.h>
#include <mc/world/actor/player/Player.h>

#include <optional>
#include <type_traits>
#include <utility>

namespace jspp::binding {

template <>
struct TypeConverter<land::TwoPointSelector::Options> {
    using type = land::TwoPointSelector::Options;

    static Local<Boolean>
    toJs(type const& /* options */, ReturnValuePolicy /* policy */, Local<Value> const& /* parent */) {
        // 没有代码对脚本返回 Options 对象的需求，也不应该进入到这个函数，所以直接抛出异常
        [[unlikely]] throw Exception("Cannot convert land::TwoPointSelector::Options to JavaScript");
    }

    static type toCpp(Local<Value> const& value) {
        if (!value->isObject()) {
            [[unlikely]] throw Exception{"TwoPointSelectorOptions must be an object", ExceptionType::TypeError};
        }

        type options{};
        setFields<
            &type::renderBoxOnCompleted,
            &type::renderBoxColor,
            &type::bindDimension,
            &type::strictDimensionSelection,
            &type::bindToolType,
            &type::mainTitleText,
            &type::subTitleText,
            &type::actionbarText>(value->asObject(), options);
        return options;
    }

private:
    template <auto... Fields>
    static void setFields(Local<Object> const& object, type& options) {
        (setFieldImpl<Fields>(object, options), ...);
    }

    template <auto Field = &type::renderBoxOnCompleted>
    static void setFieldImpl(Local<Object> const& object, type& options) {
        using ftype = decltype(Field);
        static_assert(std::is_member_object_pointer_v<ftype>);

        constexpr auto fieldName = land::reflect::getTemplateInnerLeafName<Field>();

        auto sfield = String::newString(fieldName);
        if (object->has(sfield)) {
            using trait      = adapter::MemberPointerTraits<ftype>;
            using value_type = typename trait::value_type;
            options.*Field   = binding::toCpp<value_type>(object->get(sfield));
        }
    }
};

} // namespace jspp::binding

namespace land::scripting {

namespace {

class ScriptAbstractSelector final : public SelectorBase, public jspp::enable_trampoline {
    std::optional<HashedString> bindToolType_{};

public:
    explicit ScriptAbstractSelector(Player& player) : SelectorBase(player) {}
    explicit ScriptAbstractSelector(Player& player, std::string const& toolType)
    : SelectorBase(player),
      bindToolType_(toolType) {}

    bool isValid() const override {
        return SelectorBase::isValid() && this->getEngine() != nullptr; // 未主动失效且引擎还活着
    }

    void setBindToolType(std::optional<std::string> const& toolType) { bindToolType_ = toolType; }

    bool matchesToolType(HashedString const& toolTypeName) const override {
        if (!bindToolType_.has_value()) return true;
        return bindToolType_.value() == toolTypeName;
    }

    void selectNext(Player& player, BlockPos const& p) override {
        JSPP_OVERRIDE_PURE(void, ISelector, "selectNext", selectNext, player, p);
    }
    void tick() override {
        JSPP_OVERRIDE_PURE(void, ISelector, "tick", tick); //
    }
};

// TwoPointSelector extends ISelector
class ScriptTwoPointSelector final : public TwoPointSelector, public jspp::enable_trampoline {
public:
    using TwoPointSelector::TwoPointSelector;

    void onPoint1Changed(BlockPos const& p, bool isUpdate) override {
        JSPP_OVERRIDE_PURE(void, TwoPointSelector, "onPoint1Changed", onPoint1Changed, p, isUpdate);
    }
    void onPoint2Changed(BlockPos const& p, bool isUpdate) override {
        JSPP_OVERRIDE_PURE(void, TwoPointSelector, "onPoint2Changed", onPoint2Changed, p, isUpdate);
    }
    void onCompleted() override {
        JSPP_OVERRIDE_PURE(void, TwoPointSelector, "onCompleted", onCompleted); //
    }
    void onInteractionPostCompleted(Player& player, BlockPos const& p) override {
        JSPP_OVERRIDE(void, TwoPointSelector, "onInteractionPostCompleted", onInteractionPostCompleted, player, p);
    }
};

} // namespace

decltype(Modules::kScriptAbstractSelector) Modules::kScriptAbstractSelector = //
    jspp::binding::defClass<ScriptAbstractSelector, std::shared_ptr<ScriptAbstractSelector>>("AbstractSelector")
        .implements<SelectorBase>()
        .implements<ISelector>()
        .ctor<Player&>()
        .ctor<Player&, std::string>()
        .method("invalidate", &ScriptAbstractSelector::invalidate)
        .method("isValid", &ScriptAbstractSelector::isValid)
        .method("getId", [](ScriptAbstractSelector& self) { return self.getId().v; })
        .method("getPlayer", &ScriptAbstractSelector::getPlayer)
        .method("setBindToolType", &ScriptAbstractSelector::setBindToolType)
        .method("selectNext", &ScriptAbstractSelector::selectNext)
        .method("tick", &ScriptAbstractSelector::tick)
        .build();

decltype(Modules::kScriptTwoPointSelector) Modules::kScriptTwoPointSelector = //
    jspp::binding::defClass<ScriptTwoPointSelector, std::shared_ptr<ScriptTwoPointSelector>>("TwoPointSelector")
        .implements<TwoPointSelector>()
        .implements<SelectorBase>()
        .implements<ISelector>()
        .ctor<Player&, ScriptTwoPointSelector::Options>()
        .method("invalidate", &ScriptTwoPointSelector::invalidate)
        .method("isValid", &ScriptTwoPointSelector::isValid)
        .method("getId", [](ScriptTwoPointSelector& self) { return self.getId().v; })
        .method("point1HasValue", &ScriptTwoPointSelector::point1HasValue)
        .method("point2HasValue", &ScriptTwoPointSelector::point2HasValue)
        .method("isCompleted", &ScriptTwoPointSelector::isCompleted)
        .method("setPoint1", &ScriptTwoPointSelector::setPoint1)
        .method("setPoint2", &ScriptTwoPointSelector::setPoint2)
        .method("getPoint1", &ScriptTwoPointSelector::getPoint1)
        .method("getPoint2", &ScriptTwoPointSelector::getPoint2)
        .method("isRenderBoxOnCompleted", &ScriptTwoPointSelector::isRenderBoxOnCompleted)
        .method("setRenderBoxOnCompleted", &ScriptTwoPointSelector::setRenderBoxOnCompleted)
        .method("getRenderBoxColor", &ScriptTwoPointSelector::getRenderBoxColor)
        .method("setRenderBoxColor", &ScriptTwoPointSelector::setRenderBoxColor)
        .method("getBindDimension", &ScriptTwoPointSelector::getBindDimension)
        .method("setBindDimension", &ScriptTwoPointSelector::setBindDimension)
        .method("isStrictDimensionSelection", &ScriptTwoPointSelector::isStrictDimensionSelection)
        .method("setStrictDimensionSelection", &ScriptTwoPointSelector::setStrictDimensionSelection)
        .method("getBindToolType", &ScriptTwoPointSelector::getBindToolType)
        .method("setBindToolType", &ScriptTwoPointSelector::setBindToolType)
        .method("getMainTitleText", &ScriptTwoPointSelector::getMainTitleText)
        .method("setMainTitleText", &ScriptTwoPointSelector::setMainTitleText)
        .method("getSubTitleText", &ScriptTwoPointSelector::getSubTitleText)
        .method("setSubTitleText", &ScriptTwoPointSelector::setSubTitleText)
        .method("getActionbarText", &ScriptTwoPointSelector::getActionbarText)
        .method("setActionbarText", &ScriptTwoPointSelector::setActionbarText)
        .method("toLandAABB", &ScriptTwoPointSelector::toLandAABB)
        .method("onPoint1Changed", &ScriptTwoPointSelector::onPoint1Changed)
        .method("onPoint2Changed", &ScriptTwoPointSelector::onPoint2Changed)
        .method("onCompleted", &ScriptTwoPointSelector::onCompleted)
        .method("onInteractionPostCompleted", &ScriptTwoPointSelector::onInteractionPostCompleted)
        .method("getPlayer", &ScriptTwoPointSelector::getPlayer)
        .build();

decltype(Modules::kScriptSelectorManager) Modules::kScriptSelectorManager = //
    jspp::binding::defClass<void>("selectorManager")
        .instanceProvider([]() -> auto* { return PLand::getInstance().getSelectorManager(); })
        .func("hasSelector", static_cast<bool (SelectorManager::*)(SelectorId) const>(&SelectorManager::hasSelector))
        .func(
            "isSelectingByUUID",
            static_cast<bool (SelectorManager::*)(mce::UUID const&) const>(&SelectorManager::isSelecting)
        )
        .func(
            "isSelectingByPlayer",
            static_cast<bool (SelectorManager::*)(Player&) const>(&SelectorManager::isSelecting)
        )
        .func(
            "startSelection",
            [](SelectorManager& self, Player& player, SharedSelector selector) {
                return self.startSelection(player, std::move(selector));
            }
        )
        .func("stopSelection", static_cast<void (SelectorManager::*)(SelectorId)>(&SelectorManager::stopSelection))
        .func(
            "stopSelectionByUUID",
            static_cast<void (SelectorManager::*)(mce::UUID const&)>(&SelectorManager::stopSelection)
        )
        .func("stopSelectionByPlayer", static_cast<void (SelectorManager::*)(Player&)>(&SelectorManager::stopSelection))
        // getSelector 和 forEach 不提供，不知道具体的实例所有权关系
        .build();

} // namespace land::scripting