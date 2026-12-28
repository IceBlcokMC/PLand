#include "pland/scripting/binding/Helper.h"
#include "pland/scripting/binding/Modules.h"
#include "pland/scripting/pch.h"

#include "pland/PLand.h"

#include "ll/api/form/CustomForm.h"
#include "ll/api/form/ModalForm.h"
#include "ll/api/form/SimpleForm.h"

namespace land::scripting {

namespace {

// 跨异步回调持有的 PromiseResolver；引擎销毁时由 jspp 跟踪句柄机制安全释放
class TrackedPromiseResolver final : public jspp::ITrackedHandle {
public:
    TrackedPromiseResolver(TrackedPromiseResolver const&)            = delete;
    TrackedPromiseResolver& operator=(TrackedPromiseResolver const&) = delete;
    TrackedPromiseResolver(TrackedPromiseResolver&&)                 = delete;
    TrackedPromiseResolver& operator=(TrackedPromiseResolver&&)      = delete;

    [[nodiscard]] static std::shared_ptr<TrackedPromiseResolver> create() {
        auto& engine   = jspp::EngineScope::currentEngineChecked();
        auto  resolver = jspp::PromiseResolver::newResolver();
        return std::shared_ptr<TrackedPromiseResolver>(new TrackedPromiseResolver(engine, std::move(resolver)));
    }

    ~TrackedPromiseResolver() override { this->reset(); }

    [[nodiscard]] jspp::Engine* engine() const { return getEngine(); }

    [[nodiscard]] jspp::PromiseResolver& resolver() { return mResolver; }

    [[nodiscard]] bool isValid() const {
        auto* engine = getEngine();
        return engine != nullptr && !engine->isDestroying() && !mResolver.isEmpty();
    }

protected:
    void onReset(jspp::Engine* queueEngine) override {
        if (mResolver.isEmpty()) {
            return;
        }
        if (queueEngine != nullptr) {
            deferOrRun(queueEngine, [r = std::make_shared<jspp::PromiseResolver>(std::move(mResolver))] {
                r->reset();
            });
            return;
        }
        mResolver.reset();
    }

private:
    TrackedPromiseResolver(jspp::Engine& engine, jspp::PromiseResolver resolver) : mResolver(std::move(resolver)) {
        this->track(&engine);
    }

    jspp::PromiseResolver mResolver;
};

template <typename PayloadFn>
void resolveFormPromise(
    std::shared_ptr<TrackedPromiseResolver> const& handle,
    ll::form::FormCancelReason                     cancelReason,
    PayloadFn&&                                    fillPayload
) {
    if (!handle || !handle->isValid()) {
        return;
    }
    jspp::EngineScope lock{*handle->engine()};
    try {
        auto obj = jspp::Object::newObject();
        fillPayload(obj);
        obj->set(jspp::String::newString("cancelReason"), jspp::binding::toJs(cancelReason));
        handle->resolver().resolve(obj);
    } catch (jspp::Exception const& e) {
        PLand::getInstance().getSelf().getLogger().error(
            "An exception occurred while resolving form promise: {}\n{}",
            e.what(),
            e.stacktrace()
        );
    }
    handle->resolver().reset();
}

jspp::Local<jspp::Value> customFormSendTo(ll::form::CustomForm& self, Player& player) {
    auto handle  = TrackedPromiseResolver::create();
    auto promise = handle->resolver().promise();

    self.sendTo(
        player,
        [handle](Player&, ll::form::CustomFormResult const& result, ll::form::FormCancelReason cancelReason) {
            resolveFormPromise(handle, cancelReason, [&](jspp::Local<jspp::Object> const& obj) {
                obj->set(jspp::String::newString("result"), jspp::binding::toJs(result));
            });
        }
    );
    return promise;
}

jspp::Local<jspp::Value> modalFormSendTo(ll::form::ModalForm& self, Player& player) {
    auto handle  = TrackedPromiseResolver::create();
    auto promise = handle->resolver().promise();

    auto ok = self.sendTo(
        player,
        [handle](Player&, ll::form::ModalFormResult result, ll::form::FormCancelReason cancelReason) {
            resolveFormPromise(handle, cancelReason, [&](jspp::Local<jspp::Object> const& obj) {
                obj->set(jspp::String::newString("result"), jspp::binding::toJs(result));
            });
        }
    );
    if (!ok) {
        handle->resolver().reject(jspp::Exception{"Failed to send ModalForm"}.exception());
        handle->resolver().reset();
    }
    return promise;
}

jspp::Local<jspp::Value> simpleFormSendTo(ll::form::SimpleForm& self, Player& player) {
    auto handle  = TrackedPromiseResolver::create();
    auto promise = handle->resolver().promise();

    // https://github.com/LiteLDev/LeviLamina/issues/1897
    // https://github.com/LiteLDev/LeviLamina/commit/8f40d94229ee8103f8cd41d9b1672835c702d5f2
    self.sendTo(player, [handle](Player&, int index, ll::form::FormCancelReason cancelReason) {
        resolveFormPromise(handle, cancelReason, [&](jspp::Local<jspp::Object> const& obj) {
            obj->set(jspp::String::newString("index"), jspp::Number::newNumber(index));
        });
    });
    return promise;
}

} // namespace

using ll::form::CustomForm;
decltype(Modules::kScriptCustomForm) Modules::kScriptCustomForm = //
    jspp::binding::defClass<CustomForm>("CustomForm")
        .ctor<>()
        .ctor<std::string>()
        .method("setTitle", &CustomForm::setTitle)
        .method("setSubmitButton", &CustomForm::setSubmitButton)
        .method("appendHeader", &CustomForm::appendHeader)
        .method("appendLabel", &CustomForm::appendLabel)
        .method("appendDivider", &CustomForm::appendDivider)
        .method("appendInput", &CustomForm::appendInput)
        .method("appendToggle", &CustomForm::appendToggle)
        .method("appendDropdown", &CustomForm::appendDropdown)
        .method("appendSlider", &CustomForm::appendSlider)
        .method("appendStepSlider", &CustomForm::appendStepSlider)
        .method("sendTo", &customFormSendTo)
        .build();

using ll::form::ModalForm;
decltype(Modules::kScriptModalForm) Modules::kScriptModalForm = //
    jspp::binding::defClass<ModalForm>("ModalForm")
        .ctor<>()
        .method("setTitle", &ModalForm::setTitle)
        .method("setContent", &ModalForm::setContent)
        .method("setUpperButton", &ModalForm::setUpperButton)
        .method("setLowerButton", &ModalForm::setLowerButton)
        .method("sendTo", &modalFormSendTo)
        .build();

decltype(Modules::kScriptModalFormSelectedButton) Modules::kScriptModalFormSelectedButton = //
    helper::auto_gen_enum_def<ll::form::ModalFormSelectedButton>("ModalFormSelectedButton");

using ll::form::SimpleForm;
decltype(Modules::kScriptSimpleForm) Modules::kScriptSimpleForm = //
    jspp::binding::defClass<SimpleForm>("SimpleForm")
        .ctor<>()
        .method("setTitle", &SimpleForm::setTitle)
        .method("setContent", &SimpleForm::setContent)
        .method("appendHeader", &SimpleForm::appendHeader)
        .method("appendLabel", &SimpleForm::appendLabel)
        .method("appendDivider", &SimpleForm::appendDivider)
        .method(
            "appendButton",
            static_cast<SimpleForm& (SimpleForm::*)(
                std::string const&,
                std::string const&,
                std::string const&,
                SimpleForm::ButtonCallback
            )>(&SimpleForm::appendButton),
            static_cast<SimpleForm& (SimpleForm::*)(std::string const&, SimpleForm::ButtonCallback)>(
                &SimpleForm::appendButton
            )
        )
        .method("sendTo", &simpleFormSendTo)
        .build();

} // namespace land::scripting
