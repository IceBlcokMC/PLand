#include "pland/scripting/binding/Helper.h"
#include "pland/scripting/binding/Modules.h"
#include "pland/scripting/pch.h"

#include "pland/PLand.h"
#include "pland/scripting/ScriptingBootstrap.h"
#include "pland/scripting/system/InteropHub.h"


namespace land::scripting {

namespace {

using namespace jspp;
using namespace jspp::binding;

InteropHub& getInteropHub() { return PLand::getInstance().getScriptingBootstrap().getInteropHub(); }

bool has(std::string const& identifier) { return getInteropHub().hasExport(identifier); }

Local<Value> exports(Arguments const& args) {
    if (args.length() != 2) {
        throw Exception("exports expects 2 arguments");
    }

    auto pendingExportObj = args[1];

    // 仅支持对象实例或函数
    // Proxy、Promise、Array 在 ECMA 规范中是对象，但其对象不支持跨引擎访问
    if (!pendingExportObj->isObject() && !pendingExportObj->isFunction()) [[unlikely]] {
        throw Exception("Unsupported type, the bridge only supports exporting class instances or functions");
    }
    bool const bad = pendingExportObj->isArray() || pendingExportObj->isPromise() || pendingExportObj->isProxy();
    if (bad) [[unlikely]] {
        throw Exception("Array / Promise / Proxy cannot be exported across engines");
    }

    auto identifier = toCpp<std::string>(args[0]);
    auto exportObj  = pendingExportObj->asObject();
    auto expected   = getInteropHub().registerExportObject(*args.engine(), identifier, exportObj);
    if (!expected) {
        throw Exception{expected.error().message()};
    }
    return {};
}

Local<Value> unexport(Arguments const& args) {
    if (args.length() != 1) {
        throw Exception("unexport expects 1 argument");
    }
    auto identifier = toCpp<std::string>(args[0]);
    auto res        = getInteropHub().unregisterExportObject(*args.engine(), identifier);
    return toJs(res);
}

/// ---------------- Cross Engine Call ----------------

void ensureRemoteHandle(TrackedExportObjectPtr& handle) {
    if (handle->getEngine() == nullptr || handle->getEngine()->isDestroying() || handle->handle().isEmpty()) {
        throw Exception(
            "Bridge call failed, the target class instance or function has been unexported",
            ExceptionType::ReferenceError
        );
    }
}

/**
 * @param call_args 调用参数(发起方)
 * @param remoteHandle 被调用的对象(被调用方)
 * @param property 被调用的属性名
 * @return 被调用函数的返回值(已转换到发起方的ctx)
 *
 * @note 无需额外处理 scope，保持 scope 为 caller 的 scope 即可
 */
Local<Value>
invokeRemoteFunc(Arguments const& call_args, TrackedExportObjectPtr& remoteHandle, std::string_view property = "") {
    auto& c_engine = *call_args.engine();
    auto& r_engine = *remoteHandle->getEngine();

    Local<Value> c_ret_val; // 给调用方的返回值
    bool         has_exception = false;

    // 处理调用参数
    struct ValueBuffer {
        size_t   len{0};
        uint8_t* buf{nullptr};
        Engine&  engine;

        explicit ValueBuffer(Engine& engine_) noexcept : engine(engine_) {}
        explicit ValueBuffer(Engine& engine_, uint8_t* buf, size_t len) noexcept
        : len(len),
          buf(buf),
          engine(engine_) {}
        ~ValueBuffer() noexcept { helper::structured_clone_free_buf(engine, buf); }

        ValueBuffer(ValueBuffer const&)                = delete;
        ValueBuffer& operator=(ValueBuffer const&)     = delete;
        ValueBuffer& operator=(ValueBuffer&&) noexcept = delete;

        ValueBuffer(ValueBuffer&& mv) noexcept
        : len(std::exchange(mv.len, 0)),
          buf(std::exchange(mv.buf, nullptr)),
          engine(mv.engine) {}
    };
    std::vector<ValueBuffer> c_argv; // 调用参数(已序列化)

    {
        ValueBuffer r_ret_val{r_engine}; // 被调用函数的返回值(被调用方)

        // 2阶段转换参数: 先转为引擎无关中间表示，避免意外的脚本资源跨 ctx 传递
        auto c_argc = call_args.length();
        c_argv.reserve(c_argc);
        for (size_t i = 0; i < c_argc; ++i) {
            auto c_arg = call_args[i];

            size_t len{0};
            auto   buf = helper::structured_clone_to_buf(c_engine, c_arg, len);
            if (!buf) {
                throw Exception{"Failed to serialize argument"}; // fast fail
            }
            c_argv.emplace_back(c_engine, buf, len);
        }

        {
            // 准备调用: 进入目标引擎作用域
            EngineScope r_enter{r_engine};

            Local<Value> r_result; // 调用结果
            try {
                // ! Local<T> 句柄的析构函数和引擎作用域绑定，请在匹配的引擎上下文中使用/释放 Local<T> 句柄

                std::vector<Local<Value>> r_apply_args{};
                r_apply_args.reserve(c_argc);
                for (auto& c_arg : c_argv) {
                    Local<Value> r_arg{};
                    helper::unsafe_structured_clone_buf_to_val(
                        c_arg.engine,
                        c_arg.buf,
                        c_arg.len,
                        r_engine,
                        r_arg,
                        false // 不立即释放缓冲区，交由 RAII 统一析构
                    );
                    r_apply_args.emplace_back(r_arg);
                }

                // 调用
                auto r_span_args = std::span{r_apply_args};
                auto r_handle    = remoteHandle->handle().get();
                if (property.empty()) {
                    auto r_func = r_handle->asFunction();
                    r_result    = r_func->call({}, r_span_args);
                } else {
                    auto r_this     = r_handle->asObject();
                    auto r_property = String::newString(property);
                    auto r_p_v      = r_this->get(r_property);
                    auto r_func     = r_p_v->asFunction();
                    r_result        = r_func->call(r_this, r_span_args);
                }
                r_apply_args.clear(); // 释放
            } catch (Exception const& e) {
                has_exception = true;
                // QuickJs 依赖 JS_EXCEPTION 标志来进行异常处理。但目前，由于没有目标引擎的 JS 栈帧，
                // QJS 不会处理抛出的异常，因此这里直接输出，而不是抛出。
                PLand::getInstance().getSelf().getLogger().error(
                    "An exception occurred while the bridge was calling the target: {}\n{}",
                    e.what(),
                    e.stacktrace()
                );
                goto finally;
            }

            {
                // 2 阶段转换返回值，避免异常/句柄跨引擎
                if (auto buf = helper::structured_clone_to_buf(r_engine, r_result, r_ret_val.len)) {
                    r_ret_val.buf = buf;
                } else {
                    // 转换返回值失败
                    has_exception = true;
                    // TODO: 改进异常信息
                    goto finally;
                }
            }
        }

        // RAII：回退到调用前的引擎作用域
        helper::unsafe_structured_clone_buf_to_val(
            r_ret_val.engine,
            r_ret_val.buf,
            r_ret_val.len,
            c_engine,
            c_ret_val,
            false
        );
    }

finally:
    c_argv.clear(); // 清理调用参数(不清也行? RAII)
    if (has_exception) {
        // 目标引擎异常，异常消息已从日志输出，这里直接抛出调用失败中断脚本代码执行
        throw Exception("An exception occurred while the bridge was calling the remote");
    }
    return c_ret_val;
}
Local<Function> newIsDestroyedWrapper(TrackedExportObjectPtr const& ptr) {
    return Function::newFunction([tracked = std::weak_ptr{ptr}](Arguments const&) -> Local<Value> {
        auto entry = tracked.lock();
        if (!entry || entry->getEngine() == nullptr || entry->getEngine()->isDestroying()
            || entry->handle().isEmpty()) {
            return toJs(true); // 链路已断 / 引擎正在死 / 句柄已重置 -> 直接短路返回 true
        }
        bool destroyed  = false;
        bool unexpected = false;
        {
            auto engine = entry->getEngine();

            EngineScope lock{engine};
            try {
                auto exportObj = entry->handle().get();
                if (auto payload = engine->getInstancePayload(exportObj)) {
                    destroyed = payload->getHolder().is_expired();
                }
            } catch (...) {
                unexpected = true;
            }
        }
        if (unexpected) [[unlikely]] {
            throw Exception("unexpected exception while checking $isDestroyed");
        }
        return toJs(destroyed);
    });
}
Local<Function> newFunctionWrapper(TrackedExportObjectPtr const& ptr) {
    auto fn      = Function::newFunction([handle = ptr](Arguments const& args) mutable -> Local<Value> {
        // bridge.imports("service") -> remote_func -> .call(args) -> invokeRemoteFunc
        ensureRemoteHandle(handle);
        return invokeRemoteFunc(args, handle);
    });
    auto checker = newIsDestroyedWrapper(ptr);
    (void)fn->defineOwnProperty(
        String::newString(jspp::kIsDestroyedName),
        checker,
        PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly
    );
    return fn;
}
Local<Function> newRemoteMethodWrapper(std::string property, TrackedExportObjectPtr ptr) {
    return Function::newFunction(
        [property = std::move(property), handle = std::move(ptr)](Arguments const& args) mutable -> Local<Value> {
            // bridge.imports("service") -> Proxy Object -> .method -> get_trap -> remote_func -> .call(args) ->
            // invokeRemoteFunc
            ensureRemoteHandle(handle);
            return invokeRemoteFunc(args, handle, property);
        }
    );
}
Local<Proxy> newProxyObject(TrackedExportObjectPtr ptr) {
    auto get_remote_func_trap =
        Function::newFunction([handle = std::move(ptr)](Arguments const& args) mutable -> Local<Value> {
            // args[0]: target
            // args[1]: property
            // args[2]: receiver
            if (args.length() != 3) [[unlikely]] {
                throw Exception("get trap expects 3 arguments");
            }
            auto property = toCpp<std::string>(args[1]);
            if (property.empty()) {
                throw Exception("get trap expects a non-empty property name");
            }
            if (property == jspp::kIsDestroyedName) {
                return newIsDestroyedWrapper(handle);
            }

            ensureRemoteHandle(handle);

            bool exitis        = false;
            bool is_func       = false;
            bool has_exception = false;
            {
                // ! Local<T> 句柄的析构函数和引擎作用域绑定，请在匹配的引擎上下文中使用/释放 Local<T> 句柄
                EngineScope lock{handle->getEngine()};
                try {
                    auto t_val      = handle->handle().get();
                    auto t_obj      = t_val->asObject();
                    auto t_property = String::newString(property);
                    exitis          = t_obj->has(t_property);
                    is_func         = t_obj->get(t_property)->isFunction();
                } catch (Exception const& e) {
                    has_exception = true;

                    // QuickJs 依赖 JS_EXCEPTION 标志来进行异常处理。但目前，由于没有目标引擎的 JS 栈帧，
                    // QJS 不会处理抛出的异常，因此这里直接输出，而不是抛出。
                    PLand::getInstance().getSelf().getLogger().error(
                        "An exception occurred while the bridge proxy object was checking the target object's property "
                        "{}: {}\n{}",
                        property,
                        e.what(),
                        e.stacktrace()
                    );
                }
            }
            if (has_exception) {
                throw Exception(
                    fmt::format(
                        "bridge call failed, an uncaught exception occurred while checking property {}",
                        property
                    )
                );
            }
            if (!exitis) {
                throw Exception(
                    fmt::format("bridge call failed, property '{}' does not exist on exported object", property)
                );
            }
            if (!is_func) {
                throw Exception(fmt::format("bridge call failed, property '{}' is not a function", property));
            }

            return newRemoteMethodWrapper(std::move(property), handle);
        });

    auto handlers = Object::newObject();
    handlers->set(String::newString("get"), get_remote_func_trap);

    auto target = Object::newObject(); // empty object
    auto p      = Proxy::newProxy(target, handlers);
    return p;
}
Local<Value> dispatchImport(TrackedExportObjectPtr const& ptr) {
    bool is_func = false;
    bool is_obj  = false;
    {
        auto engine = ptr->getEngine();

        EngineScope enter_remote{engine};

        auto local_obj = ptr->handle().get();
        is_func        = local_obj->isFunction();
        is_obj         = local_obj->isObject();
    }

    if (is_func && is_obj) {
        return newFunctionWrapper(ptr); // function object
    } else if (!is_func && is_obj) {
        return newProxyObject(ptr); // class object / object
    } else {
        throw jspp::Exception{"Consistency error: The remote engine exported an unsupported type."};
    }
}
Local<Value> imports(Arguments const& args) {
    if (args.length() != 1) [[unlikely]] {
        throw Exception("imports expects 1 argument");
    }

    auto identifier = toCpp<std::string>(args[0]);

    auto& hub = getInteropHub();
    auto  ptr = hub.getExportObject(identifier);
    if (!ptr) {
        return Null::newNull();
    }

    return dispatchImport(ptr);
}


static_assert(traits::isFunctionCallback_v<decltype(exports)>);
static_assert(traits::isFunctionCallback_v<decltype(unexport)>);
static_assert(traits::isFunctionCallback_v<decltype(imports)>);

} // namespace

decltype(Modules::kScriptBridge) Modules::kScriptBridge = //
    jspp::binding::defClass<void>("bridge")
        .func("has", has)
        .func("exports", exports)
        .func("unexport", unexport)
        .func("imports", imports)
        .build();

} // namespace land::scripting