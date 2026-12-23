# PLand 项目指南

## 1. 项目概述

PLand 是一个基于 LeviLamina(简称 LL) 加载器的 Minecraft Bedrock Dedicated Server (简称 BDS) 服务端插件项目(LL 称之为服务端侧模组)。

## 2. 项目结构

- `docs` - 项目文档
  - `design` - 部分模块设计文档
  - `user_guide` - 用户使用指南
  - `developer_guide` - 开发者使用指南
- `src` - 为领地核心代码, 处理完整的领地交互、存储、查询代码
- `src-devtool` - 为领地的 DevTool 工具源代码
- `src-scripting` - 领地脚本引擎绑定代码
- `src-scripts` - 领地脚本逻辑代码
- `tests` - 测试代码
- `TODO.md` - 跨模块待办与迁移备忘

> 领地无单元测试集，tests 下仅存放部分功能的验证代码，所有功能都基于人工手动验证，无任何单元测试保证

## 3. 构建

PLand 项目采用 xmake 构建系统, 由 xmake 管理所有依赖。

首次拉取本项目后需要拉取依赖并构建项目

```shell
xmake f -m debug -p windows -a x64
```

> 注意：无比指定平台和架构，否则在 mingw 等模拟终端环境下可能导致 xmake 探测系统错误，进而触发依赖重新下载、构建失败。

> 注意：请确保项目无配置的情况下执行配置项目，如果项目已配置，非必要不建议重新配置项目，因为全量构建可能耗时过长。

增量构建项目

```shell
xmake -y
```

## 4. 事件处理

1. 所有事件遵循 “预检查 -> before -> 处理业务 -> after -> 收尾” 顺序
2. 对于不可取消的通知类型事件，通常发布时许在 after 阶段。
3. 事件的发布要符合直觉，例如：玩家删除指定的领地，应该只对被删除的领地发布删除事件，而不是对所有受影响的领地发布事件，这会监听方导致状态不一致。

## 5. 异常处理

1. 非必要情况下，请勿在代码内引发任何异常，否则可能导致服务端崩溃。
2. 对于业务逻辑，返回值使用 `ll::Expected<T>` 显式携带异常信息比抛出C++异常和掩盖异常更好。
3. 对于 `ll::Expected<T>` 链式处理时，遇到异常提前返回遇到无法隐式转换时，使用 `ll::forwardError` 转发异常而不是拷贝异常消息。

## 6. 代码风格

1. 对于业务函数内的前置条件检查，如果返回 `ll::Expected` 的条件检查函数大于等于3个(early-return)，且连续时，请使用 `.and_then` 链式语法，由最后一个 `if` 返回。
2. 不要为了链式而链式的把所有业务逻辑串入 `.and_then` 中，否则会导致代码可读性下降，请根据业务逻辑和代码可读性选择合适的链式处理方式。
3. 禁止对简单直观的语义另起别名(函数就是函数，方法就是方法)，例如：把 XXXService 内的方法称之为命令，这会导致歧义和额外的理解成本（混淆了Minecraft 的命令和名词的别名）。
4. 修改领地业务行为时，请先检查 `docs` 内是否对此行为、功能存在承诺/约束/设计意图，如果存在请酌情修改，否则请保持原样。
5. 领地业务调用经济系统时，请尽可能确保操作一致性，如果存在返回值请检查操作的返回值，避免出现操作失败但经济依旧扣费的情况。
6. 如果配置文件未启用经济系统，对于依赖经济系统启用的代码，请使用检查启用状态，运行时隔离，例外情况：对于扣费、查询、转账等操作，无需额外检查，由经济系统挂载 `NullEconomy` (no-op) 处理。

## 7. 项目约定

1. 头文件：统一 `#pragma once`，优先前向声明而非包含。
2. API 可见性：`LDAPI` 导出，`LDNDAPI` 为 `[[nodiscard]] LDAPI`，`internal` 不导出。
3. 类模式：主要类使用 PIMPL，所有权类型使用 `LD_DISABLE_COPY` / `LD_DISABLE_COPY_AND_MOVE`。
4. 命名：类 PascalCase，方法/变量 camelCase，PIMPL 成员 `m` 前缀；命名空间 `land::`、`land::service::`、`land::internal::`。
5. i18n：`"_tr"` / `"_trl"`，语言文件在 `assets/lang/`（zh_CN、zh_TW、en_US、ru_RU），修改文案需同步全部语言文件。
6. 提交信息遵循 Conventional Commits，分支 `fix/xxx`、`feat/xxx`、`refactor/xxx`，PR 目标分支 `main`。
7. `LandContext` 是聚合结构，修改字段需递增 `LandSchemaVersion` 并在 `LandMigrator.cc` 添加迁移器。
8. 直接写 `Land` 租赁字段会绕过状态推导，应使用 `LeasingService`。
9. `LandRegistry::executeTransaction` 回调内禁止再次访问 `LandRegistry`（死锁）。
