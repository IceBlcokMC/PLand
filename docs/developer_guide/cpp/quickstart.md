# 快速开始

本篇从零创建一个 C++ 附属插件：玩家进出领地时向控制台输出日志。完成后可继续阅读[接口指南](/developer_guide/cpp/api)与[事件定义](/developer_guide/cpp/events)。

## 环境准备

- Git
- Visual Studio 2022（含「使用 C++ 的桌面开发」工作负载）
- XMake
- VS Code（可选）

::: warning 编译器要求
LeviLamina 26.20 及以上版本要求使用 LLVM clang-cl（22.x）构建。将其加入 PATH，或配置时通过 `xmake f --toolchain=clang-cl` 指定。
:::

本教程假设已掌握 C++，并熟悉 Git 与 XMake。

## 创建项目

LeviLamina 未提供 `xmake create` 模板，基于官方模板仓库创建：

1. 前往 [levilamina-mod-template](https://github.com/LiteLDev/levilamina-mod-template)，点击 **Use this template** 生成项目仓库
2. Clone 到本地
3. 在 `xmake.lua` 中修改 mod 名称与 LeviLamina 版本

更详细的创建步骤见 LeviLamina 官方文档：[创建项目](https://lamina.levimc.org/zh/developer_guides/tutorials/create_your_first_mod/)。

## 引入 PLand SDK

在 `xmake.lua` 顶部添加：

```lua
add_repositories("iceblcokmc https://github.com/IceBlcokMC/xmake-repo.git") -- PLand SDK 所在仓库

add_requires("pland") -- 声明依赖
```

在 target 中添加包：

```lua
target("xxx")
    add_packages("pland")
```

然后在项目根目录依次执行：

```bash
xmake repo -u
```

```bash
xmake f -y -p windows -a x64 -m release
```

```bash
xmake
```

::: warning 版本匹配
`pland` 包由 [IceBlcokMC/xmake-repo](https://github.com/IceBlcokMC/xmake-repo) 提供，声明的版本需与服务器上安装的 PLand 版本兼容。
:::

::: tip
依赖变更后重新执行一次配置与构建，clangd / IntelliSense 才能解析新的头文件。
:::

## 编写你的第一个插件

在 `src/` 下创建源文件（例如 `Main.cpp`）：

```cpp
#include "pland/PLand.h"
#include "pland/land/repo/LandRegistry.h"

#include "ll/api/mod/Mod.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/ListenerBase.h"

#include "pland/events/player/PlayerMoveEvent.h"

namespace my_land_plugin {

// emplaceListener 返回的监听器指针需要保存，否则会被回收
ll::event::ListenerPtr mEnterListener;
ll::event::ListenerPtr mLeaveListener;

void setup() {
    auto& bus      = ll::event::EventBus::getInstance();
    auto& registry = land::PLand::getInstance().getLandRegistry();

    // 玩家进入领地
    mEnterListener = bus.emplaceListener<land::event::PlayerEnterLandEvent>(
        [&](land::event::PlayerEnterLandEvent const& ev) {
            auto land = registry.getLand(ev.landId());
            if (!land) return;

            ll::mod::Mod::current()->getLogger().info("{} 进入了领地「{}」", ev.self().getName(), land->getName());
        }
    );

    // 玩家离开领地
    mLeaveListener = bus.emplaceListener<land::event::PlayerLeaveLandEvent>(
        [&](land::event::PlayerLeaveLandEvent const& ev) {
            auto land = registry.getLand(ev.landId());
            if (!land) return;

            ll::mod::Mod::current()->getLogger().info("{} 离开了领地「{}」", ev.self().getName(), land->getName());
        }
    );
}

} // namespace my_land_plugin
```

::: tip 头文件与命名空间
include 时使用 `pland/` 前缀，例如 `#include "pland/PLand.h"`；PLand 所有公开类和函数都在 `land` 命名空间下。
:::

最后把 `my_land_plugin::setup()` 接入 mod 生命周期（入口写法取决于项目模板，通常是 `LL_REGISTER_MOD` 宏，在 `load` 阶段调用即可）。

## 编译运行

```bash
xmake
```

将编译产物放入服务器的 `mods` 文件夹并启动服务器。玩家进出领地时，控制台会输出对应日志。

## 下一步

- 查询领地、操作领地、计算价格 → [接口指南](/developer_guide/cpp/api)
- 监听更多事件、取消操作 → [事件定义](/developer_guide/cpp/events)
- 不写 C++ 的轻量方案 → [Scripting 开发](/developer_guide/script/builtin/index)、[LSE 脚本开发](/developer_guide/script/lrca/index)
