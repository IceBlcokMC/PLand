#include "TwoPointSelector.h"
#include "pland/PLand.h"
#include "pland/aabb/LandAABB.h"
#include "pland/drawer/DrawHandleManager.h"
#include "pland/drawer/GeoId.h"
#include "pland/selector/SelectorBase.h"

#include <mc/deps/core/math/Color.h>
#include <mc/network/packet/SetTitlePacket.h>
#include <mc/network/packet/SetTitlePacketPayload.h>
#include <mc/world/actor/player/Player.h>
#include <mc/world/level/BlockPos.h>

#include <optional>
#include <utility>

namespace land {


struct TwoPointSelector::Impl {
    // options
    Options options_{}; // 选项

    // state
    std::optional<BlockPos>      p1_{}, p2_{};   // 两个点
    std::optional<drawer::GeoId> renderBoxId_{}; // 渲染的框

    //! 标题仅首次基于 Options 初始化，后续热修改不同步回 Options
    std::optional<SetTitlePacket> mainTitlePkt_{}, subTitlePkt_{}, actionbarPkt_{};

    static void reinitPacket(
        std::optional<std::string> const& text,
        std::optional<SetTitlePacket>&    pkt,
        SetTitlePacket::TitleType         type
    ) {
        if (!text.has_value()) {
            pkt.reset();
            return;
        }
        if (!pkt.has_value()) {
            pkt.emplace(SetTitlePacketPayload{type, text.value(), std::nullopt});
            return;
        }

        if (pkt->mType != type) pkt->mType = type;
        if (pkt->mTitleText.get() != text.value()) pkt->mTitleText = text.value();
    }

    void init(Player& player [[maybe_unused]], Options const& options) {
        options_ = options; // 拷贝一份配置存储

        reinitPacket(options.mainTitleText, mainTitlePkt_, SetTitlePacket::TitleType::Title);
        reinitPacket(options.subTitleText, subTitlePkt_, SetTitlePacket::TitleType::Subtitle);
        reinitPacket(options.actionbarText, actionbarPkt_, SetTitlePacket::TitleType::Actionbar);
    }

    static auto getDrawerHandle(Player& player) {
        return PLand::getInstance().getDrawHandleManager()->getOrCreateHandle(player);
    }

    void cleanRenderedBox(Player& player) {
        if (renderBoxId_.has_value()) {
            getDrawerHandle(player)->remove(renderBoxId_.value());
        }
    }

    void tryRenderBox(Player& player, LandAABB const& aabb) {
        if (!options_.renderBoxOnCompleted) return;
        cleanRenderedBox(player); // 清理之前的框
        this->renderBoxId_ = getDrawerHandle(player)->draw(
            aabb,
            options_.bindDimension.value_or(player.getDimensionId()),
            options_.renderBoxColor.value_or(mce::Color::WHITE())
        );
    }
};

TwoPointSelector::TwoPointSelector(Player& player, Options const& options)
: SelectorBase(player),
  impl_(std::make_unique<Impl>()) {
    impl_->init(player, options);
}
TwoPointSelector::~TwoPointSelector() {
    if (auto pl = getPlayer()) {
        impl_->cleanRenderedBox(*pl);
    }
}

TwoPointSelector::TwoPointSelector(TwoPointSelector&&) noexcept            = default;
TwoPointSelector& TwoPointSelector::operator=(TwoPointSelector&&) noexcept = default;

// ------------- apis -------------

void TwoPointSelector::invalidate() {
    SelectorBase::invalidate(); // 清理基类资源
    if (auto pl = getPlayer()) {
        impl_->cleanRenderedBox(*pl);
    }
}

bool TwoPointSelector::point1HasValue() const { return impl_->p1_.has_value(); }
bool TwoPointSelector::point2HasValue() const { return impl_->p2_.has_value(); }
bool TwoPointSelector::isCompleted() const { return point1HasValue() && point2HasValue(); }

void TwoPointSelector::setPoint1(BlockPos const& p) {
    auto const isUpdate = point1HasValue();
    impl_->p1_          = p;
    this->onPoint1Changed(p, isUpdate);
    if (isCompleted()) {
        this->onCompleted();
        if (auto player = getPlayer()) {
            impl_->tryRenderBox(*player, toLandAABB(true).value());
        }
    }
}
void TwoPointSelector::setPoint2(BlockPos const& p) {
    auto const isUpdate = point2HasValue();
    impl_->p2_          = p;
    this->onPoint2Changed(p, isUpdate);
    if (isCompleted()) {
        this->onCompleted();
        if (auto player = getPlayer()) {
            impl_->tryRenderBox(*player, toLandAABB(true).value());
        }
    }
}

std::optional<BlockPos> const& TwoPointSelector::getPoint1() const { return impl_->p1_; }
std::optional<BlockPos> const& TwoPointSelector::getPoint2() const { return impl_->p2_; }

bool TwoPointSelector::isRenderBoxOnCompleted() const { return impl_->options_.renderBoxOnCompleted; }
void TwoPointSelector::setRenderBoxOnCompleted(bool v) { impl_->options_.renderBoxOnCompleted = v; }

std::optional<mce::Color> const& TwoPointSelector::getRenderBoxColor() const { return impl_->options_.renderBoxColor; }
void TwoPointSelector::setRenderBoxColor(std::optional<mce::Color> v) { impl_->options_.renderBoxColor = v; }

std::optional<int> const& TwoPointSelector::getBindDimension() const { return impl_->options_.bindDimension; }
void TwoPointSelector::setBindDimension(std::optional<int> v) { impl_->options_.bindDimension = v; }

bool TwoPointSelector::isStrictDimensionSelection() const { return impl_->options_.strictDimensionSelection; }
void TwoPointSelector::setStrictDimensionSelection(bool v) { impl_->options_.strictDimensionSelection = v; }

std::optional<HashedString> const& TwoPointSelector::getBindToolType() const { return impl_->options_.bindToolType; }
void TwoPointSelector::setBindToolType(std::optional<HashedString> v) { impl_->options_.bindToolType = std::move(v); }

std::optional<std::string> TwoPointSelector::getMainTitleText() const {
    if (!impl_->mainTitlePkt_.has_value()) return std::nullopt;
    return impl_->mainTitlePkt_->mTitleText;
}
void TwoPointSelector::setMainTitleText(std::optional<std::string> const& v) {
    land::TwoPointSelector::Impl::reinitPacket(v, impl_->mainTitlePkt_, SetTitlePacket::TitleType::Title);
}

std::optional<std::string> TwoPointSelector::getSubTitleText() const {
    if (!impl_->subTitlePkt_.has_value()) return std::nullopt;
    return impl_->subTitlePkt_->mTitleText;
}
void TwoPointSelector::setSubTitleText(std::optional<std::string> const& v) {
    land::TwoPointSelector::Impl::reinitPacket(v, impl_->subTitlePkt_, SetTitlePacket::TitleType::Subtitle);
}

std::optional<std::string> TwoPointSelector::getActionbarText() const {
    if (!impl_->actionbarPkt_.has_value()) return std::nullopt;
    return impl_->actionbarPkt_->mTitleText;
}
void TwoPointSelector::setActionbarText(std::optional<std::string> const& v) {
    land::TwoPointSelector::Impl::reinitPacket(v, impl_->actionbarPkt_, SetTitlePacket::TitleType::Actionbar);
}

std::optional<LandAABB> TwoPointSelector::toLandAABB(bool canonicalizeInplace) const {
    if (!isCompleted()) return std::nullopt;
    auto aabb = LandAABB{};
    aabb.min  = impl_->p1_.value();
    aabb.max  = impl_->p2_.value();
    if (canonicalizeInplace) aabb.canonicalize();
    return aabb;
}

// ------------- overrides -------------
bool TwoPointSelector::matchesToolType(HashedString const& toolTypeName) const {
    if (!impl_->options_.bindToolType.has_value()) return true;
    return impl_->options_.bindToolType.value() == toolTypeName;
}

void TwoPointSelector::selectNext(Player& player [[maybe_unused]], BlockPos const& p) {
    if (
        impl_->options_.strictDimensionSelection &&                      // 开启严格维度选择
        impl_->options_.bindDimension.has_value() &&                     // 绑定了维度
        impl_->options_.bindDimension.value() != player.getDimensionId() // 当前玩家不在绑定的维度
    ) {
        return;
    }

    if (isCompleted()) {
        this->onInteractionPostCompleted(player, p); // 选区已完成，剩余的额外交互交给用户处理
        return;
    }

    if (!point1HasValue()) {
        setPoint1(p);
    } else if (!point2HasValue()) {
        setPoint2(p);
    }
}

void TwoPointSelector::tick() {
    if (auto player = this->getPlayer()) {
        if (impl_->mainTitlePkt_.has_value()) impl_->mainTitlePkt_->sendTo(*player);
        if (impl_->subTitlePkt_.has_value()) impl_->subTitlePkt_->sendTo(*player);
        if (impl_->actionbarPkt_.has_value()) impl_->actionbarPkt_->sendTo(*player);
    }
}

} // namespace land