# power_manager API清单

本模块全部对外API面的盘点。power_manager 提供 4 类 API 面（A1 Inner API、A2 SA IPC、A5 NAPI/ArkTS、A8 配置声明）外加 1 个调试 CLI 工具（A7），共 17 个 API 组，覆盖电源状态机控制、运行锁、关机/休眠/ULSR 回调、近距控制与屏幕公共事件等子系统。

> 源码基线：`653de43f392cea924799701c1dee4320c11cf37e`。每组的契约详情见 [API实体知识](power_manager-Api.md)；本页只回答"有什么、给谁用、多稳定"。

## API分类总览

| API类别 | 覆盖内容（目录/头文件） | 主要消费者 | 稳定性 | 详细条目 |
|---|---|---|---|---|
| A1 Inner API（C++） | `interfaces/inner_api/native/include`（power/runninglock/shutdown/suspend/hibernate/ulsr 子目录） | 系统服务/框架/NAPI 桥 | 自由演进 | PowerMgrClient、RunningLock、IPowerStateCallback、IPowerModeCallback、IScreenOffPreCallback、IPowerRunninglockCallback、IRunningLockChangedCallback、ShutdownClient组、SuspendCallback组、ISyncHibernateCallback、IUlsrCallback、IProximityController、IScreenCommonEventController |
| A2 SA IPC接口码 | `interfaces/inner_api/IPowerMgr.idl`、`interfaces/inner_api/native/include/*_ipc_interface_code.h`（13 个回调接口码头文件） | 跨进程调用方 | IPC码冻结 | IPowerMgr SA IPC契约 |
| A5 NAPI / ArkTS | `frameworks/napi/power`、`frameworks/napi/runninglock`、`frameworks/cj`、`frameworks/ets/taihe`（d.ts 本体在跨仓 interface/sdk_c） | 三方应用/系统应用 | API评审冻结 | @ohos.power NAPI/ArkTS |
| A7 CLI / 工具 | `tools/ohos-powerManager` | 开发者/调试 | 视工具定 | ohos-powerManager CLI |
| A8 配置声明格式 | `sa_profile/3301.json`、`etc/para`、`etc/init/powermgr.cfg`、`bundle.json` | 配置编写者/解析方 | 视格式定 | 配置声明格式 |

## 各API面明细

### 1. A1 Inner API（C++ innerkits）

`interfaces/inner_api/native/include` 目录为唯一对外头文件根（`bundle.json` 的 inner_kits 声明 header_base 指向此目录）。库目标为 `powermgr_client`（`libpowermgr_client.z.so`），见 `interfaces/inner_api/BUILD.gn`，innerapi_tags 为 `platformsdk` 与 `sasdk`。

| 头文件 | 库（BUILD.gn目标） | 接口组/类 | 用途一句话 | 条目 |
|---|---|---|---|---|
| `interfaces/inner_api/native/include/power_mgr_client.h` | powermgr_client | PowerMgrClient | 电源状态机控制单例：灭屏/唤醒/重启/关机/休眠/模式/配置 | PowerMgrClient（电源状态控制） |
| `interfaces/inner_api/native/include/running_lock.h` | powermgr_client | RunningLock | 运行锁对象：Lock/UnLock/Recover | RunningLock（运行锁与运行锁信息） |
| `interfaces/inner_api/native/include/running_lock_info.h` | powermgr_client | RunningLockInfo/RunningLockType/VectorPair | 运行锁信息结构与类型枚举 | RunningLock（运行锁与运行锁信息） |
| `interfaces/inner_api/native/include/running_lock_token_stub.h` | powermgr_client | IRunningLockToken/RunningLockTokenStub | 运行锁 token 远程对象契约 | RunningLock（运行锁与运行锁信息） |
| `interfaces/inner_api/native/include/ipower_state_callback.h` | powermgr_client | IPowerStateCallback | 电源状态变更回调（同步/异步） | IPowerStateCallback（电源状态变更回调） |
| `interfaces/inner_api/native/include/ipower_mode_callback.h` | powermgr_client | IPowerModeCallback | 电源模式变更回调 | IPowerModeCallback（电源模式变更回调） |
| `interfaces/inner_api/native/include/iscreen_off_pre_callback.h` | powermgr_client | IScreenOffPreCallback | 灭屏前置回调（按剩余时间触发） | IScreenOffPreCallback（灭屏前置回调） |
| `interfaces/inner_api/native/include/ipower_runninglock_callback.h` | powermgr_client | IPowerRunninglockCallback | 运行锁消息回调 | IPowerRunninglockCallback（运行锁消息回调） |
| `interfaces/inner_api/native/include/irunning_lock_changed_callback.h` | powermgr_client | IRunningLockChangedCallback | 运行锁状态变更异步回调（按 displayId 过滤） | IRunningLockChangedCallback（运行锁状态变更回调） |
| `interfaces/inner_api/native/include/shutdown/ishutdown_client.h` | powermgr_client | IShutdownClient | 关机回调客户端抽象（三类回调注册） | ShutdownClient（关机回调组） |
| `interfaces/inner_api/native/include/shutdown/shutdown_client.h` | powermgr_client | ShutdownClient | 关机回调客户端单例（DelayedRefSingleton） | ShutdownClient（关机回调组） |
| `interfaces/inner_api/native/include/shutdown/isync_shutdown_callback.h` | powermgr_client | ISyncShutdownCallback | 同步关机/重启回调 | ShutdownClient（关机回调组） |
| `interfaces/inner_api/native/include/shutdown/iasync_shutdown_callback.h` | powermgr_client | IAsyncShutdownCallback | 异步关机/重启回调（30s 超时） | ShutdownClient（关机回调组） |
| `interfaces/inner_api/native/include/shutdown/itakeover_shutdown_callback.h` | powermgr_client | ITakeOverShutdownCallback | 关机/休眠接管回调（可中断流程） | ShutdownClient（关机回调组） |
| `interfaces/inner_api/native/include/shutdown/shutdown_priority.h` | powermgr_client | ShutdownPriority | 关机回调优先级枚举（LOW/DEFAULT/HIGH/HIGHEST/LOWEST） | ShutdownClient（关机回调组） |
| `interfaces/inner_api/native/include/shutdown/takeover_info.h` | powermgr_client | TakeOverInfo | 接管信息序列化结构 | ShutdownClient（关机回调组） |
| `interfaces/inner_api/native/include/suspend/isync_sleep_callback.h` | powermgr_client | ISyncSleepCallback | 同步休眠/唤醒回调 | SuspendCallback组（休眠/接管休眠回调） |
| `interfaces/inner_api/native/include/suspend/itake_over_suspend_callback.h` | powermgr_client | ITakeOverSuspendCallback | 灭屏接管回调（可中断灭屏流程） | SuspendCallback组（休眠/接管休眠回调） |
| `interfaces/inner_api/native/include/suspend/sleep_priority.h` | powermgr_client | SleepPriority | 同步休眠回调优先级 | SuspendCallback组（休眠/接管休眠回调） |
| `interfaces/inner_api/native/include/suspend/takeover_suspend_priority.h` | powermgr_client | TakeOverSuspendPriority | 接管灭屏优先级 | SuspendCallback组（休眠/接管休眠回调） |
| `interfaces/inner_api/native/include/hibernate/isync_hibernate_callback.h` | powermgr_client | ISyncHibernateCallback | 休眠到盘/唤醒回调 | ISyncHibernateCallback（休眠到盘回调） |
| `interfaces/inner_api/native/include/hibernate/hibernate_callback_priority.h` | powermgr_client | HibernateCallbackPriority | 休眠回调优先级 | ISyncHibernateCallback（休眠到盘回调） |
| `interfaces/inner_api/native/include/ulsr/iulsr_callback.h` | powermgr_client | IUlsrCallback/UlsrPriority | ULSR（超低待机）进入/唤醒回调 | IUlsrCallback（ULSR回调） |
| `interfaces/inner_api/native/include/iproximity_controller.h` | powermgr_client | IProximityController | 近距传感器控制抽象接口 | IProximityController（近距控制器接口） |
| `interfaces/inner_api/native/include/iscreen_common_event_controller.h` | powermgr_client | IScreenCommonEventController | 屏幕公共事件规则与定制事件接口 | IScreenCommonEventController（屏幕公共事件接口） |
| `interfaces/inner_api/native/include/power_state_machine_info.h` | powermgr_client | PowerState/WakeupDeviceType/SuspendDeviceType 等 | 电源状态机枚举与常量（事实类型源） | PowerMgrClient（电源状态控制） |
| `interfaces/inner_api/native/include/power_mode_info.h` | powermgr_client | PowerMode | 电源模式枚举 | IPowerModeCallback（电源模式变更回调） |
| `interfaces/inner_api/native/include/power_errors.h` | powermgr_client | PowerErrors | 错误码枚举与消息表 | 见 api-conventions.md 错误码节 |

### 2. A2 SA IPC接口码

SA ID 为 3301（见 `sa_profile/3301.json`）。主接口 `IPowerMgr` 由 `interfaces/inner_api/IPowerMgr.idl` 经 idl_tool 生成 Proxy/Stub；服务端实现为 `services/native/src/power_mgr_service.cpp`（PowerMgrService）。13 个回调接口码头文件（含 `parallel_shutdown_callback_ipc_interface_code.h`）随各回调组 Broker 的 Stub/Proxy 一起编译。

| 接口码枚举 | 交易（Stub分发） | 说明 | 条目 |
|---|---|---|---|
| `interfaces/inner_api/IPowerMgr.idl` | IPowerMgr 全部方法（约 82 个 IPC 交易 / 75 个不同方法） | 主 SA IPC 契约，idl_gen_interface 生成 power_mgr_proxy/power_mgr_stub | IPowerMgr SA IPC契约 |
| `interfaces/inner_api/native/include/power_state_callback_ipc_interface_code.h` | PowerStateCallbackInterfaceCode::POWER_STATE_CHANGED/ASYNC_POWER_STATE_CHANGED | 电源状态回调 IPC 码 | IPowerStateCallback（电源状态变更回调） |
| `interfaces/inner_api/native/include/power_mode_callback_ipc_interface_code.h` | PowerModeCallbackInterfaceCode::POWER_MODE_CHANGED | 电源模式回调 IPC 码 | IPowerModeCallback（电源模式变更回调） |
| `interfaces/inner_api/native/include/screen_off_pre_callback_ipc_interface_code.h` | ScreenOffPreCallbackInterfaceCode::SCREEN_OFF_PRE_CHANGED | 灭屏前置回调 IPC 码 | IScreenOffPreCallback（灭屏前置回调） |
| `interfaces/inner_api/native/include/power_runninglock_callback_ipc_interface_code.h` | PowerRunninglockCallbackInterfaceCode::POWER_RUNNINGLOCK_CHANGED | 运行锁消息回调 IPC 码 | IPowerRunninglockCallback（运行锁消息回调） |
| `interfaces/inner_api/native/include/running_lock_changed_callback_ipc_interface_code.h` | RunningLockChangedCallbackInterfaceCode::RUNNINGLOCK_STATE_CHANGED | 运行锁变更回调 IPC 码 | IRunningLockChangedCallback（运行锁状态变更回调） |
| `interfaces/inner_api/native/include/shutdown/async_shutdown_callback_ipc_interface_code.h` | AsyncShutdownCallbackInterfaceCode::CMD_ON_ASYNC_SHUTDOWN/CMD_ON_ASYNC_SHUTDOWN_OR_REBOOT | 异步关机回调 IPC 码 | ShutdownClient（关机回调组） |
| `interfaces/inner_api/native/include/shutdown/sync_shutdown_callback_ipc_interface_code.h` | SyncShutdownCallbackInterfaceCode::CMD_ON_SYNC_SHUTDOWN/CMD_ON_SYNC_SHUTDOWN_OR_REBOOT | 同步关机回调 IPC 码 | ShutdownClient（关机回调组） |
| `interfaces/inner_api/native/include/shutdown/takeover_shutdown_callback_ipc_interface_code.h` | TakeoverShutdownCallbackInterfaceCode::CMD_ON_TAKEOVER_SHUTDOWN | 关机接管回调 IPC 码 | ShutdownClient（关机回调组） |
| `interfaces/inner_api/native/include/suspend/sync_sleep_callback_ipc_interface_code.h` | SyncSleepCallbackInterfaceCode::CMD_ON_SYNC_SLEEP/CMD_ON_SYNC_WAKEUP | 同步休眠回调 IPC 码 | SuspendCallback组（休眠/接管休眠回调） |
| `interfaces/inner_api/native/include/suspend/take_over_callback_ipc_interface_code.h` | TakeOverSuspendCallbackInterfaceCode::CMD_ON_TAKEOVER_SUSPEND | 灭屏接管回调 IPC 码 | SuspendCallback组（休眠/接管休眠回调） |
| `interfaces/inner_api/native/include/hibernate/sync_hibernate_callback_ipc_interface_code.h` | SyncHibernateCallbackInterfaceCode::CMD_ON_SYNC_HIBERNATE/CMD_ON_SYNC_WAKEUP | 休眠到盘回调 IPC 码 | ISyncHibernateCallback（休眠到盘回调） |
| `interfaces/inner_api/native/include/ulsr/ulsr_callback_ipc_interface_code.h` | UlsrCallbackInterfaceCode::CMD_ON_SYNC_ULSR/CMD_ON_ASYNC_WAKEUP | ULSR 回调 IPC 码 | IUlsrCallback（ULSR回调） |

### 3. A5 NAPI / ArkTS

NAPI 实现在 `frameworks/napi/`（power 与 runninglock 两个子模块），d.ts 本体在跨仓 interface/sdk_c（跨仓不展开），本仓只登记 kit 归属与 NAPI 入口符号。ArkTS 侧另有 taihe FFI（`frameworks/ets/taihe`）与 Cangjie FFI（`frameworks/cj`），均桥接到同一 PowerMgrClient。

| d.ts / 头文件 | Kit归属 | syscap | 开放级别 | 条目 |
|---|---|---|---|---|
| @ohos.power.d.ts（跨仓 interface/sdk_c） | PowerKit | SystemCapability.PowerManager.PowerManager.Core | 公共API + 系统API混合（部分方法仅系统应用） | @ohos.power NAPI/ArkTS |
| @ohos.runningLock.d.ts（跨仓 interface/sdk_c） | PowerKit | SystemCapability.PowerManager.PowerManager.Core | 公共API + 系统API混合 | @ohos.power NAPI/ArkTS |
| NAPI 入口：`frameworks/napi/power/power_module.cpp` | PowerKit | 同上 | 系统API（reboot/shutdown/hibernate 等） | @ohos.power NAPI/ArkTS |
| NAPI 入口：`frameworks/napi/runninglock/runninglock_module.cpp` | PowerKit | 同上 | 公共API（lock/unhold）+ 系统API | @ohos.power NAPI/ArkTS |
| Cangjie FFI：`frameworks/cj/power`、`frameworks/cj/runninglock` | PowerKit | 同上 | 系统API | @ohos.power NAPI/ArkTS |
| ArkTS taihe FFI：`frameworks/ets/taihe/power`、`frameworks/ets/taihe/runninglock` | PowerKit | 同上 | 系统API | @ohos.power NAPI/ArkTS |

### 4. A7 CLI / 工具

| 工具 | 入口 | 子命令/用法 | 说明 | 条目 |
|---|---|---|---|---|
| ohos-powerManager | `tools/ohos-powerManager/src/main.cpp` | suspend / wakeup / set-power-mode / override-screen-off-time / restore-screen-off-time | 电源管理命令行工具，输出 JSON | ohos-powerManager CLI |

### 5. A8 配置声明格式

| 格式 | 典型文件位置 | 声明对象 | 解析方 | 条目 |
|---|---|---|---|---|
| sa_profile JSON | `sa_profile/3301.json` | SA 3301 注册（进程 powermgr、libpath、按需加载、HDI 代理版本） | samgr/safwk | 配置声明格式 |
| init cfg | `etc/init/powermgr.cfg` | powermgr 服务进程启动与权限 | init | 配置声明格式 |
| 系统参数 para | `etc/para/powermgr.para` | 电源特性开关与 const 参数（powerkey 时长、S4、lid 等） | init/syspara | 配置声明格式 |
| 系统参数 DAC | `etc/para/powermgr.para.dac` | 参数读写权限 DAC 配置 | init/syspara | 配置声明格式 |
| 部件特性 features | `bundle.json`（component.features） | 40+ 编译期特性开关（power_manager_feature_*） | 编译系统/GN | 配置声明格式 |
| hisysevent yaml | `powermanager.yaml`、`powermanager_POWER_UE.yaml` | HiSysEvent 事件定义（POWER domain） | hisysevent | 配置声明格式 |

## 消费者视图

| API面 | 已知主要消费方 | 跨仓同步点（如有） |
|---|---|---|
| A1 PowerMgrClient | NAPI 桥（`frameworks/napi`）、display_manager、thermal_manager、battery_manager、window_manager、input、资源调度等系统服务 | 无（本仓 innerkits 自包含） |
| A1 RunningLock | NAPI runninglock 桥、音频/导航/通知等后台任务管理 | RunningLockType 枚举需与 A_PMS（Android PowerManager 同源枚举）保持语义一致，注释标注 "must sync with A_PMS" |
| A1 关机/休眠/ULSR 回调组 | 关键系统服务（init、account、data、distributedschedule 等）做关机前持久化与接管 | 回调 IPC 码（13 个 enum，含 ParallelShutdownCallback）冻结，禁删改重排 |
| A2 IPowerMgr.idl | 所有跨进程调用 PowerMgrClient 的系统服务与 NAPI 桥 | IDL 生成物（power_mgr_proxy.cpp/power_mgr_stub.cpp）随本仓提交；min_hdi_proxy_version 在 sa_profile 声明 |
| A5 NAPI | @ohos.power / @ohos.runningLock 三方与系统应用 | d.ts 在跨仓 interface/sdk_c，新增 API 须跨仓同步评审 |
| A8 sa_profile | samgr、safwk | SA ID 3301 为本模块固定标识 |
| A8 features | 编译系统、config.gni 特性开关 | feature 名在 bundle.json 声明，GNI 侧 `powermgr.gni` 引用 |

## 稳定性与变更边界

- **自由演进**：A1 Inner API 头文件（power_mgr_client.h、各回调接口、枚举/结构）标记为 platformsdk/sasdk 但本仓内可演进；新增/修改方法需评估既有系统服务消费方影响。
- **需跨仓同步**：
  - `RunningLockType`、`WakeupDeviceType`、`SuspendDeviceType`、`UserActivityType`、`StateChangeReason` 等枚举与 A_PMS 同源语义对齐（`power_state_machine_info.h` 注释明示）。
  - NAPI/ArkTS 新增对外 API 须同步跨仓 interface/sdk_c 的 d.ts 并走 API 评审。
  - sa_profile 的 `min_hdi_proxy_version` 与 `drivers_interface_power` 的 proxy 版本联动。
- **IPC码冻结**：13 个 `*_ipc_interface_code.h` 枚举与 `IPowerMgr.idl` 交易列表禁止删除/重排/改值，新增只追加；序列化结构（RunningLockInfo、TakeOverInfo、VectorPair）变更须 Proxy/Stub 两侧同步。
- **API评审冻结**：@ohos.power / @ohos.runningLock 的 d.ts API 受系统 API 评审约束，@since 标注与废弃流程按公共 API 规范。
