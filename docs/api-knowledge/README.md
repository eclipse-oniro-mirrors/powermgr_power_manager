# power_manager API知识库

面向SDD需求开发的API知识导航，回答四类问题：本模块**提供哪些API**、每个API的**契约与约束**、典型需求场景**如何组合API**、新增/修改API要遵守**什么规范**。docs/knowledge/ 存在（含 architecture/business-context/coding-standards/glossary/Entity/Technology），提供内部实现机制知识库；本目录聚焦 API 层面知识——api-knowledge 聚焦"API怎么用、怎么改"。

> 源码基线：`653de43f392cea924799701c1dee4320c11cf37e` | 生成日期：2026-12-01 | 代码路径均相对仓根解析
> 文档与源码冲突时以源码为准，并应同步更新本目录文档。

## 按问题路由

| 问题 | 先读 |
|---|---|
| 本模块对外有哪些API面？各面的消费者与稳定性？ | [API清单](api-inventory.md) |
| 某个API的签名、语义、错误码、线程与权限约束？ | [API实体知识](power_manager-Api.md) |
| 一类需求场景应组合哪些API？用法骨架是什么？ | [API场景用法](power_manager-Api-Usage.md) |
| 新增/修改API的命名、错误码、兼容性与评审要求？ | [API设计与变更约束](api-conventions.md) |

## 模块概览

power_manager（`@ohos/power_manager`，subsystem powermgr）提供系统电源状态管理、状态转换、休眠唤醒、亮灭屏与运行锁管理。对外 API 面 5 类、17 组：

- **A1 Inner API（C++）**：PowerMgrClient 电源状态控制单例、RunningLock 运行锁、6 类状态/模式/运行锁回调、ShutdownClient/Suspend/Hibernate/ULSR 回调组、IProximityController/IScreenCommonEventController 抽象接口。
- **A2 SA IPC**：`IPowerMgr.idl`（SA 3301）主契约 + 13 个回调 `*_ipc_interface_code.h`。
- **A5 NAPI/ArkTS**：@ohos.power / @ohos.runningLock（含 taihe FFI、Cangjie FFI）。
- **A7 CLI**：ohos-powerManager 命令行工具。
- **A8 配置声明**：sa_profile、para、cfg、bundle.json features、hisysevent yaml。

## 与其他知识的关系

| 依赖 | 说明 |
|---|---|
| docs/knowledge/ | 存在（含 architecture/business-context/coding-standards/glossary/Entity/Technology），提供术语/架构/机制知识库 |
| AGENTS.md | 代码修改的路由入口；本目录可作为其中"API知识路由"的补充章节 |
| bundle.json / sa_profile | API面的事实来源之一；清单以 interfaces 实际目录为准，声明与目录不一致时注明差异 |

## 维护规则

- **变更同步**：新增/修改/删除API（头文件、IDL、d.ts、IPC接口码、配置格式）的代码合入时，同步更新对应条目；[API清单](api-inventory.md)每个大版本后复查一次。
- **基线更新**：整目录重新生成时刷新源码基线与生成日期；单条目维护不动基线，但在条目内注明核实日期。
- **禁止编造**：所有条目必须落到真实代码路径；无法定位来源的写"待核实"并说明原因，不得臆测。
