# 概览

PLand 对外提供三类扩展方式，均围绕同一套领地数据与领地事件构建。

## 扩展方式

**C++ 附属插件**：通过 PLand SDK（XMake 包 `pland`）访问完整的 C++ API，覆盖领地查询、领地操作、经济、租赁与全部领地事件。性能最好，适合功能完整的附属插件，见[快速开始](/developer_guide/cpp/quickstart)。

**内置脚本引擎（Scripting）**：PLand 内置的 QuickJS 脚本运行时，脚本以 `pland-script` 类型随服务器分发。PLand 自身的部分功能也由该运行时的内置脚本实现，社区脚本与内置脚本使用相同的 API。适合只做领地相关的轻量扩展，见[Scripting 开发](/developer_guide/script/builtin/index)。

**LegacyScriptEngine（LSE）脚本**：通过 [PLand-LegacyRemoteCallApi](https://github.com/IceBlcokMC/PLand-LegacyRemoteCallApi) 在 LSE 中调用 PLand 接口。适合已有 LSE 脚本或熟悉 LSE 生态的开发者，见[LSE 脚本开发](/developer_guide/script/lrca/index)。

## 如何选择

需要完整 API、最佳性能或与 LeviLamina 深度集成时，使用 C++ 附属插件。只扩展领地功能且接受实验性 API 时，使用内置脚本引擎。已有 LSE 脚本需要读写领地数据时，使用 LSE 接口；LRCA 对接口做了句柄封装，高频调用场景存在额外开销，性能敏感时改用 C++ API。

::: warning 版本兼容
PLand 尚未进入 1.0.0，API 仍可能调整。接口文档中的版本引入与废弃标注以 Badge 标记，废弃接口不保证长期兼容性，随时可能移除。完整签名以对应版本的 SDK 头文件为准。
:::
