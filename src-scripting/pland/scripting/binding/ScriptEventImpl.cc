#include "pland/scripting/EngineHelper.h"
#include "pland/scripting/binding/Helper.h"
#include "pland/scripting/binding/Modules.h"
#include "pland/scripting/pch.h"

#include "ll/api/event/EventBus.h"
#include <ll/api/Expected.h>
#include <ll/api/event/Cancellable.h>
#include <ll/api/event/player/PlayerEvent.h>
#include <ll/api/mod/Mod.h>

#include <fmt/format.h>

#include "pland/events/Helper.h"
#include "pland/land/Land.h"
#include "pland/reflect/TypeName.h"

// minecraft events
#include "ll/api/event/player/PlayerChatEvent.h"
#include "ll/api/event/player/PlayerDieEvent.h"
#include "ll/api/event/player/PlayerDisconnectEvent.h"
#include "ll/api/event/player/PlayerJoinEvent.h"
#include "ll/api/event/player/PlayerRespawnEvent.h"

/// land events
#include "pland/events/domain/ConfigReloadEvent.h"
#include "pland/events/domain/LandOwnershipChangedEvent.h"
#include "pland/events/domain/LandRecycleEvent.h"
#include "pland/events/domain/LandResizedEvent.h"
#include "pland/events/domain/LandStateChangedEvent.h"
#include "pland/events/domain/MemberChangedEvent.h"
#include "pland/events/domain/OwnerChangedEvent.h"
#include "pland/events/economy/LandRefundFailedEvent.h"
#include "pland/events/player/PlayerApplyLandRangeChangeEvent.h"
#include "pland/events/player/PlayerBuyLandEvent.h"
#include "pland/events/player/PlayerChangeLandMemberEvent.h"
#include "pland/events/player/PlayerChangeLandNameEvent.h"
#include "pland/events/player/PlayerDeleteLandEvent.h"
#include "pland/events/player/PlayerLeaseLandEvent.h"
#include "pland/events/player/PlayerMoveEvent.h"
#include "pland/events/player/PlayerRenewLandEvent.h"
#include "pland/events/player/PlayerRequestChangeLandRangeEvent.h"
#include "pland/events/player/PlayerRequestCreateLandEvent.h"
#include "pland/events/player/PlayerTransferLandEvent.h"


namespace land::scripting {

namespace channel {

// A: new ScriptEvent('type', { }) -> eventBus.emit(event) -> EventBus::publish(event) -> EventBus::Impl -|
//                                                                                                       /
// B: eventBus.subscribe('ScriptEvent', callback) -> EventBus::addListener(event, callback) ------------/
//                                          |                                       |
//    /---------- toJs(ScriptEvent&) <------/---------------------------------------/
//    |-> (ev: ScriptEvent)=>void -> call ev.payload -> native:structuredClone -> toJs.
//
// Global<T>::~Global() -> EngineScope{} -> reset
class ScriptEvent final : public ll::event::Cancellable<ll::event::Event>, public jspp::ITrackedHandle {
    std::string   mPubPluginName;             // the name of the plugin that published this event
    std::string   mType;                      // the type of the event
    jspp::Engine& mPubEngine;                 // the engine that published this event
    uint8_t*      mPubPayloadBuffer{nullptr}; // the payload of the event
    size_t        mPubPayloadSize{0};         // the size of the payload

    void cleanup() {
        helper::unsafe_StructuredCloneFreeBuffer(mPubEngine, mPubPayloadBuffer); // free payload
        mPubPayloadBuffer = nullptr;
        mPubPayloadSize   = 0;
    }

    void onEngineDestroy() override { cleanup(); }

    struct BufferTransfer {
        uint8_t*      buffer{nullptr};
        size_t        size{0};
        jspp::Engine& engine;

        BufferTransfer(BufferTransfer const&)            = delete;
        BufferTransfer& operator=(BufferTransfer const&) = delete;

        inline void release() {
            buffer = nullptr;
            size   = 0;
        }

        BufferTransfer(BufferTransfer&& mv) noexcept : buffer(mv.buffer), size(mv.size), engine(mv.engine) {
            mv.release();
        }
        BufferTransfer& operator=(BufferTransfer&&) = delete;

        explicit BufferTransfer(uint8_t* buffer, size_t size, jspp::Engine& engine)
        : buffer(buffer),
          size(size),
          engine(engine) {}
        ~BufferTransfer() {
            if (buffer) {
                helper::unsafe_StructuredCloneFreeBuffer(engine, buffer);
            }
        }
    };

public:
    ScriptEvent(ScriptEvent const&)            = delete;
    ScriptEvent(ScriptEvent&&)                 = delete;
    ScriptEvent& operator=(ScriptEvent const&) = delete;
    ScriptEvent& operator=(ScriptEvent&&)      = delete;

    explicit ScriptEvent(std::string type, BufferTransfer&& trans)
    : mType(std::move(type)),
      mPubEngine(trans.engine),
      mPubPayloadBuffer(trans.buffer),
      mPubPayloadSize(trans.size) {
        trans.release(); // release buffer ownership

        auto data      = mPubEngine.getData<EngineOwnData>();
        mPubPluginName = data->pluginInst->getName();

        this->track(&mPubEngine); // track engine to free payload when engine is destroyed
    }
    ~ScriptEvent() override { cleanup(); }

    std::string const& pluginName() const { return mPubPluginName; }

    std::string const& type() const { return mType; }

    static jspp::Local<jspp::Value> data(jspp::InstancePayload& payload, jspp::Arguments const& args) {
        auto self   = payload.unwrap<ScriptEvent>();
        auto engine = args.engine(); // receiver engine

        if (!self->mPubPayloadBuffer) {
            return jspp::Null::newNull(); // 事件创建方引擎已销毁，返回空
        }

        jspp::Local<jspp::Value> val;
        helper::unsafe_StructuredCloneBufferToValue(
            self->mPubEngine,
            self->mPubPayloadBuffer,
            self->mPubPayloadSize,
            *engine,
            val,
            false
        );
        return val;
    }

    static jspp::Local<jspp::Value> updateData(jspp::InstancePayload& payload, jspp::Arguments const& args) {
        auto self   = payload.unwrap<ScriptEvent>();
        auto engine = args.engine();

        if (engine != &self->mPubEngine) [[unlikely]] {
            throw jspp::Exception("Only the publisher can update event data");
        }

        if (args.length() != 1) [[unlikely]] {
            throw jspp::Exception("updateData requires 1 argument");
        }

        auto   newPayload = args[0];
        size_t len{0};
        auto   buf = helper::unsafe_StructuredCloneToBuffer(*engine, newPayload, len);
        if (!buf) [[unlikely]] {
            throw jspp::Exception{"Failed to clone payload"};
        }

        if (self->mPubPayloadBuffer) {
            helper::unsafe_StructuredCloneFreeBuffer(self->mPubEngine, self->mPubPayloadBuffer);
        }

        self->mPubPayloadBuffer = buf;
        self->mPubPayloadSize   = len;
        return {};
    }

    // new ScriptEvent('type', { })
    static std::unique_ptr<jspp::NativeInstance> ctor(jspp::Arguments const& args) {
        auto argc = args.length();
        if (argc != 2) {
            throw jspp::Exception("ScriptEvent constructor requires 2 arguments");
        }
        auto type    = jspp::binding::toCpp<std::string>(args[0]);
        auto payload = args[1];
        auto engine  = args.engine();

        size_t len{0};
        auto   buf = helper::unsafe_StructuredCloneToBuffer(*engine, payload, len);
        if (!buf) [[unlikely]] {
            throw jspp::Exception{"Failed to clone payload"};
        }

        auto trans = BufferTransfer(buf, len, *engine);
        return jspp::binding::factory::newNativeInstanceFor<ScriptEvent>(type, std::move(trans));
    }
};

static_assert(jspp::binding::traits::isConstructorCallback_v<decltype(&ScriptEvent::ctor)>);
static_assert(jspp::binding::traits::isInstanceGetterCallback_v<decltype(&ScriptEvent::data)>);
static_assert(jspp::binding::traits::isInstanceGetterCallback_v<decltype(&ScriptEvent::updateData)>);

IMPLEMENT_EVENT_EMITTER(ScriptEvent);

} // namespace channel

namespace {

using namespace jspp;

/// 脚本可监听的事件
using ListenableEvent = std::tuple<
    // minecraft
    ll::event::PlayerJoinEvent,
    ll::event::PlayerDisconnectEvent,
    ll::event::PlayerDieEvent,
    ll::event::PlayerRespawnEvent,
    ll::event::PlayerChatEvent,

    // land
    channel::ScriptEvent,
    event::ConfigReloadEvent,
    event::LandRecycleEvent,
    event::LandResizedEvent,
    event::LandStateChangedEvent,
    event::MemberChangedEvent,
    event::MembersClearedEvent,
    event::OwnerChangedEvent,
    event::LandOwnershipChangedEvent,
    event::LandRefundFailedEvent,
    event::PlayerApplyLandRangeChangeBeforeEvent,
    event::PlayerApplyLandRangeChangeAfterEvent,
    event::PlayerBuyLandBeforeEvent,
    event::PlayerBuyLandAfterEvent,
    event::PlayerChangeLandMemberBeforeEvent,
    event::PlayerChangeLandMemberAfterEvent,
    event::PlayerChangeLandNameBeforeEvent,
    event::PlayerChangeLandNameAfterEvent,
    event::PlayerDeleteLandBeforeEvent,
    event::PlayerDeleteLandAfterEvent,
    event::PlayerLeaseLandEvent,
    event::PlayerEnterLandEvent,
    event::PlayerLeaveLandEvent,
    event::PlayerRenewLandEvent,
    event::PlayerRequestChangeLandRangeBeforeEvent,
    event::PlayerRequestChangeLandRangeAfterEvent,
    event::PlayerRequestCreateLandEvent,
    event::PlayerTransferLandBeforeEvent,
    event::PlayerTransferLandAfterEvent>;

struct ScriptEventBusImpl {
    ScriptEventBusImpl() = delete;

private:
    /// 将脚本事件回调封装为底层事件监听器
    template <std::derived_from<ll::event::Event> T>
    static std::shared_ptr<ll::event::Listener<T>>
    wrapScriptListener(Local<Function> const& cb, ll::event::EventPriority p, std::shared_ptr<ll::mod::Mod>& mod) {
        auto handler = binding::adapter::wrapScriptCallback</* no-return */ void, /* event */ T&>(cb);
        return ll::event::Listener<T>::create(handler, p, mod);
    }

    /// 添加一个事件监听器
    template <std::derived_from<ll::event::Event> T>
    static std::optional<ll::event::ListenerId>
    addListenerImpl(Engine* engine, Local<Function> const& callback, ll::event::EventPriority priority) {
        auto data = engine->getData<EngineOwnData>();
        auto mod  = data->pluginInst;

        auto listener = wrapScriptListener<T>(callback, priority, mod);
        if (!ll::event::EventBus::getInstance().addListener<T>(listener)) {
            return std::nullopt;
        }
        data->eventListeners.push_back(listener->getId());
        return listener->getId();
    }

    template <std::derived_from<ll::event::Event>... Ts>
        requires(sizeof...(Ts) > 0)
    static std::optional<ll::event::ListenerId> dispatchEventImpl(
        std::string_view         eventName,
        Local<Function> const&   callback,
        ll::event::EventPriority priority,
        Engine*                  engine
    ) {
        using land::reflect::getTypeTemplateInnerLeafName;
        using ll::hash_utils::doHash;

        std::optional<ll::event::ListenerId> id = std::nullopt;

        auto const targetHash = doHash(eventName);

        bool matched =
            ((targetHash == doHash(getTypeTemplateInnerLeafName<Ts>())
                  ? (id = addListenerImpl<Ts>(engine, callback, priority), true)
                  : false)
             || ...);

        if (!matched) [[unlikely]] {
            throw Exception{fmt::format("EventBus: Unknown event type {}", eventName), ExceptionType::TypeError};
        }

        return id;
    }

    static std::optional<ll::event::ListenerId> dispatchEvent(
        std::string_view         eventName,
        Local<Function> const&   callback,
        ll::event::EventPriority priority,
        Engine*                  engine
    ) {
        return [&]<typename... Ts>(std::tuple<Ts...>*) {
            return dispatchEventImpl<Ts...>(eventName, callback, priority, engine);
        }(static_cast<ListenableEvent*>(nullptr));
    }

public:
    static Local<Value> subscribe(Arguments const& args) {
        // subscribe(event, callback, priority)
        auto argc = args.length();
        if (argc < 2) {
            throw Exception{"eventBus.subscribe requires at least 2 arguments!", ExceptionType::TypeError};
        }

        auto event     = binding::toCpp<std::string>(args[0]);
        auto scallback = args[1]->asFunction();

        auto priority = ll::event::EventPriority::Normal;
        if (argc == 3) {
            priority = binding::toCpp<ll::event::EventPriority>(args[2]);
        }

        auto id = dispatchEvent(event, scallback, priority, args.engine());
        return binding::toJs(id);
    }
    static Local<Value> unsubscribe(Arguments const& args) {
        // unsubscribe(id)
        if (args.length() < 1) [[unlikely]] {
            throw Exception{"eventBus.unsubscribe requires at least 1 argument!", ExceptionType::TypeError};
        }

        auto id = binding::toCpp<ll::event::ListenerId>(args[0]);

        auto data = args.engine()->getData<EngineOwnData>();
        assert(data);
        std::erase(data->eventListeners, id);
        return binding::toJs(ll::event::EventBus::getInstance().removeListener(id));
    }

    static void emit(ll::event::Event& ev) {
        ll::event::EventBus::getInstance().publish(ev, ev.getId()); //
    }
    static void emitTo(ll::event::Event& ev, std::string_view modName) {
        ll::event::EventBus::getInstance().publish(modName, ev, ev.getId());
    }
};

} // namespace

// impl @levilamina -------------------------------------------------------------------

decltype(Modules::kScriptEventBus) Modules::kScriptEventBus = //
    jspp::binding::defClass<void>("eventBus")
        .func("subscribe", &ScriptEventBusImpl::subscribe)
        .func("unsubscribe", &ScriptEventBusImpl::unsubscribe)
        .func("emit", &ScriptEventBusImpl::emit)
        .func("emitTo", &ScriptEventBusImpl::emitTo)
        .build();

decltype(Modules::kScriptEventPriority) Modules::kScriptEventPriority = //
    jspp::binding::defEnum<ll::event::EventPriority>("EventPriority")
        .value("Highest", ll::event::EventPriority::Highest)
        .value("High", ll::event::EventPriority::High)
        .value("Normal", ll::event::EventPriority::Normal)
        .value("Low", ll::event::EventPriority::Low)
        .value("Lowest", ll::event::EventPriority::Lowest)
        .build();

decltype(Modules::kScriptEvent) Modules::kScriptEvent = //
    jspp::binding::defClass<ll::event::Event>("Event")
        .ctor(nullptr)
        .method("getId", [](ll::event::Event& self) -> std::string { return self.getId().name; })
        .build();

namespace {

template <typename T>
concept IsCancellableEvent = requires(T& self) {
    { self.isCancelled() } -> std::convertible_to<bool>;
    self.setCancelled(true);
    self.cancel();
};
template <typename T>
concept HasLandEventMixin = requires(T& self) {
    { self.land() } -> std::convertible_to<std::shared_ptr<Land>>;
};

static_assert(IsCancellableEvent<channel::ScriptEvent>);
static_assert(land::reflect::getTypeTemplateInnerLeafName<channel::ScriptEvent>() == "ScriptEvent");

template <std::derived_from<ll::event::Event> T>
auto defEventClass() {
    constexpr auto className = land::reflect::getTypeTemplateInnerLeafName<T>();

    auto def = jspp::binding::defClass<T>(className);

    def.template inherit<ll::event::Event>(Modules::kScriptEvent);

    // ll::event::Cancellable<T>
    if constexpr (IsCancellableEvent<T>) {
        def.prop_readonly("isCancelled", &T::isCancelled);
        def.method("setCancelled", &T::setCancelled);
        def.method("cancel", &T::cancel);
    }
    // LandEventMixin<T>
    if constexpr (HasLandEventMixin<T>) {
        def.prop_readonly("land", &T::land);
    }
    // ll::event::PlayerEvent
    if constexpr (std::derived_from<T, ll::event::PlayerEvent>) {
        def.prop_readonly("player", &ll::event::PlayerEvent::self);
    }
    return def;
}

} // namespace

decltype(Modules::kScriptPlayerJoinEvent) Modules::kScriptPlayerJoinEvent = //
    defEventClass<ll::event::PlayerJoinEvent>().ctor(nullptr).build();

decltype(Modules::kScriptPlayerDisconnectEvent) Modules::kScriptPlayerDisconnectEvent = //
    defEventClass<ll::event::PlayerDisconnectEvent>().ctor(nullptr).build();

decltype(Modules::kScriptPlayerDieEvent) Modules::kScriptPlayerDieEvent = //
    defEventClass<ll::event::PlayerDieEvent>().ctor(nullptr).build();

decltype(Modules::kScriptPlayerRespawnEvent) Modules::kScriptPlayerRespawnEvent = //
    defEventClass<ll::event::PlayerRespawnEvent>().ctor(nullptr).build();

decltype(Modules::kScriptPlayerChatEvent) Modules::kScriptPlayerChatEvent = //
    defEventClass<ll::event::PlayerChatEvent>()
        .ctor(nullptr)
        .prop(
            "message",
            &ll::event::PlayerChatEvent::message, // copy
            [](ll::event::PlayerChatEvent& self, std::string_view msg) { self.message() = msg; }
        )
        .build();

// impl @pland -------------------------------------------------------------------

// script

decltype(Modules::kScriptToScriptEvent) Modules::kScriptToScriptEvent = //
    defEventClass<channel::ScriptEvent>()
        .ctor(channel::ScriptEvent::ctor)
        .prop_readonly("pluginName", &channel::ScriptEvent::pluginName)
        .prop_readonly("type", &channel::ScriptEvent::type)
        .prop_readonly("data", &channel::ScriptEvent::data)
        .method("updateData", &channel::ScriptEvent::updateData)
        .build();

// domain

decltype(Modules::kScriptConfigReloadEvent) Modules::kScriptConfigReloadEvent = //
    defEventClass<event::ConfigReloadEvent>().ctor(nullptr).build();

decltype(Modules::kScriptLandRecycleEvent) Modules::kScriptLandRecycleEvent = //
    defEventClass<event::LandRecycleEvent>()
        .ctor(nullptr)
        .prop_readonly("reason", &event::LandRecycleEvent::reason)
        .build();

decltype(Modules::kScriptLandResizedEvent) Modules::kScriptLandResizedEvent = //
    defEventClass<event::LandResizedEvent>()
        .ctor(nullptr)
        .prop_readonly(
            "newRange",
            &event::LandResizedEvent::newRange,
            jspp::binding::ReturnValuePolicy::kReferenceInternalPersistent
        )
        .build();

decltype(Modules::kScriptLandStateChangedEvent) Modules::kScriptLandStateChangedEvent = //
    defEventClass<event::LandStateChangedEvent>()
        .ctor(nullptr)
        .prop_readonly("oldState", &event::LandStateChangedEvent::oldState)
        .prop_readonly("newState", &event::LandStateChangedEvent::newState)
        .build();

decltype(Modules::kScriptMemberChangedEvent) Modules::kScriptMemberChangedEvent = //
    defEventClass<event::MemberChangedEvent>()
        .ctor(nullptr)
        .prop_readonly("target", &event::MemberChangedEvent::target)
        .prop_readonly("isAdd", &event::MemberChangedEvent::isAdd)
        .build();

decltype(Modules::kScriptMembersClearedEvent) Modules::kScriptMembersClearedEvent = //
    defEventClass<event::MembersClearedEvent>().ctor(nullptr).build();

decltype(Modules::kScriptOwnerChangedEvent) Modules::kScriptOwnerChangedEvent = //
    defEventClass<event::OwnerChangedEvent>()
        .ctor(nullptr)
        .prop_readonly("oldOwner", &event::OwnerChangedEvent::oldOwner)
        .prop_readonly("newOwner", &event::OwnerChangedEvent::newOwner)
        .build();

decltype(Modules::kScriptLandOwnershipChangedEvent) Modules::kScriptLandOwnershipChangedEvent = //
    defEventClass<event::LandOwnershipChangedEvent>()
        .ctor(nullptr)
        .prop_readonly("oldKind", &event::LandOwnershipChangedEvent::oldKind)
        .prop_readonly("newKind", &event::LandOwnershipChangedEvent::newKind)
        .build();

// economy

decltype(Modules::kScriptLandRefundFailedEvent) Modules::kScriptLandRefundFailedEvent = //
    defEventClass<event::LandRefundFailedEvent>()
        .ctor<std::shared_ptr<Land>, mce::UUID, int64_t>()
        .prop_readonly("targetPlayer", &event::LandRefundFailedEvent::targetPlayer)
        .prop_readonly("refundAmount", &event::LandRefundFailedEvent::refundAmount)
        .build();

// player

namespace {

template <std::derived_from<event::IPlayerApplyLandRangeChangeEvent> T>
auto defPlayerApplyLandRangeChangeEventClass() {
    return defEventClass<T>()
        .prop_readonly(
            "newRange",
            &event::IPlayerApplyLandRangeChangeEvent::newRange,
            jspp::binding::ReturnValuePolicy::kReferenceInternalPersistent
        )
        .prop_readonly("resizeSettlement", &event::IPlayerApplyLandRangeChangeEvent::resizeSettlement);
}

} // namespace

decltype(Modules::kScriptPlayerApplyLandRangeChangeBeforeEvent)
    Modules::kScriptPlayerApplyLandRangeChangeBeforeEvent = //
    defPlayerApplyLandRangeChangeEventClass<event::PlayerApplyLandRangeChangeBeforeEvent>().ctor(nullptr).build();

decltype(Modules::kScriptPlayerApplyLandRangeChangeAfterEvent) Modules::kScriptPlayerApplyLandRangeChangeAfterEvent = //
    defPlayerApplyLandRangeChangeEventClass<event::PlayerApplyLandRangeChangeAfterEvent>().ctor(nullptr).build();

decltype(Modules::kScriptPlayerBuyLandBeforeEvent) Modules::kScriptPlayerBuyLandBeforeEvent = //
    defEventClass<event::PlayerBuyLandBeforeEvent>()
        .ctor(nullptr)
        .prop_readonly("landType", &event::PlayerBuyLandBeforeEvent::landType)
        // payMoney 为可变引用，允许监听方在结算前修改应付金额
        .prop(
            "payMoney",
            [](event::PlayerBuyLandBeforeEvent& self) -> int64_t& { return self.payMoney(); },
            [](event::PlayerBuyLandBeforeEvent& self, int64_t value) { self.payMoney() = value; }
        )
        .build();

decltype(Modules::kScriptPlayerBuyLandAfterEvent) Modules::kScriptPlayerBuyLandAfterEvent = //
    defEventClass<event::PlayerBuyLandAfterEvent>()
        .ctor(nullptr)
        .prop_readonly("payMoney", &event::PlayerBuyLandAfterEvent::payMoney)
        .build();

decltype(Modules::kScriptPlayerChangeLandMemberBeforeEvent) Modules::kScriptPlayerChangeLandMemberBeforeEvent = //
    defEventClass<event::PlayerChangeLandMemberBeforeEvent>()
        .ctor(nullptr)
        .prop_readonly("target", &event::IPlayerChangeLandMemberEvent::target)
        .prop_readonly("isAdd", &event::IPlayerChangeLandMemberEvent::isAdd)
        .build();

decltype(Modules::kScriptPlayerChangeLandMemberAfterEvent) Modules::kScriptPlayerChangeLandMemberAfterEvent = //
    defEventClass<event::PlayerChangeLandMemberAfterEvent>()
        .ctor(nullptr)
        .prop_readonly("target", &event::IPlayerChangeLandMemberEvent::target)
        .prop_readonly("isAdd", &event::IPlayerChangeLandMemberEvent::isAdd)
        .build();

decltype(Modules::kScriptPlayerChangeLandNameBeforeEvent) Modules::kScriptPlayerChangeLandNameBeforeEvent = //
    defEventClass<event::PlayerChangeLandNameBeforeEvent>()
        .ctor(nullptr)
        // newName 为可变引用，允许监听方在生效前修改新名称
        .prop(
            "newName",
            [](event::PlayerChangeLandNameBeforeEvent& self) -> std::string& { return self.newName(); },
            [](event::PlayerChangeLandNameBeforeEvent& self, std::string value) { self.newName() = std::move(value); }
        )
        .build();

decltype(Modules::kScriptPlayerChangeLandNameAfterEvent) Modules::kScriptPlayerChangeLandNameAfterEvent = //
    defEventClass<event::PlayerChangeLandNameAfterEvent>()
        .ctor(nullptr)
        .prop_readonly("newName", &event::IPlayerChangeLandNameEvent::newName)
        .build();

decltype(Modules::kScriptPlayerDeleteLandBeforeEvent) Modules::kScriptPlayerDeleteLandBeforeEvent = //
    defEventClass<event::PlayerDeleteLandBeforeEvent>().ctor(nullptr).build();

decltype(Modules::kScriptPlayerDeleteLandAfterEvent) Modules::kScriptPlayerDeleteLandAfterEvent = //
    defEventClass<event::PlayerDeleteLandAfterEvent>().ctor(nullptr).build();

decltype(Modules::kScriptPlayerLeaseLandEvent) Modules::kScriptPlayerLeaseLandEvent = //
    defEventClass<event::PlayerLeaseLandEvent>()
        .ctor(nullptr)
        .prop_readonly("payMoney", &event::PlayerLeaseLandEvent::payMoney)
        .prop_readonly("days", &event::PlayerLeaseLandEvent::days)
        .build();

decltype(Modules::kScriptPlayerEnterLandEvent) Modules::kScriptPlayerEnterLandEvent = //
    defEventClass<event::PlayerEnterLandEvent>()
        .ctor(nullptr)
        .prop_readonly("landId", &event::IPlayerMoveEvent::landId)
        .build();

decltype(Modules::kScriptPlayerLeaveLandEvent) Modules::kScriptPlayerLeaveLandEvent = //
    defEventClass<event::PlayerLeaveLandEvent>()
        .ctor(nullptr)
        .prop_readonly("landId", &event::IPlayerMoveEvent::landId)
        .build();

decltype(Modules::kScriptPlayerRenewLandEvent) Modules::kScriptPlayerRenewLandEvent = //
    defEventClass<event::PlayerRenewLandEvent>()
        .ctor(nullptr)
        .prop_readonly("payMoney", &event::PlayerRenewLandEvent::payMoney)
        .prop_readonly("days", &event::PlayerRenewLandEvent::days)
        .build();

decltype(Modules::kScriptPlayerRequestChangeLandRangeBeforeEvent)
    Modules::kScriptPlayerRequestChangeLandRangeBeforeEvent = //
    defEventClass<event::PlayerRequestChangeLandRangeBeforeEvent>().ctor(nullptr).build();

decltype(Modules::kScriptPlayerRequestChangeLandRangeAfterEvent)
    Modules::kScriptPlayerRequestChangeLandRangeAfterEvent = //
    defEventClass<event::PlayerRequestChangeLandRangeAfterEvent>().ctor(nullptr).build();

decltype(Modules::kScriptPlayerRequestCreateLandEvent) Modules::kScriptPlayerRequestCreateLandEvent = //
    defEventClass<event::PlayerRequestCreateLandEvent>()
        .ctor(nullptr)
        .prop_readonly("type", &event::PlayerRequestCreateLandEvent::type)
        .build();

decltype(Modules::kScriptPlayerTransferLandBeforeEvent) Modules::kScriptPlayerTransferLandBeforeEvent = //
    defEventClass<event::PlayerTransferLandBeforeEvent>()
        .ctor(nullptr)
        .prop_readonly("newOwner", &event::IPlayerTransferLandEvent::newOwner)
        .build();

decltype(Modules::kScriptPlayerTransferLandAfterEvent) Modules::kScriptPlayerTransferLandAfterEvent = //
    defEventClass<event::PlayerTransferLandAfterEvent>()
        .ctor(nullptr)
        .prop_readonly("newOwner", &event::IPlayerTransferLandEvent::newOwner)
        .build();


} // namespace land::scripting
