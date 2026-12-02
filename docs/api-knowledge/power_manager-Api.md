# power_manager API实体知识

按API组组织，每组一张五维表：**接口定义、语义与场景、规格与约束、知识关联、代码与符号**。路径相对仓根；docs/knowledge/ 存在（含 architecture/business-context/coding-standards/glossary/Entity/Technology），提供内部实现机制参考；本页聚焦"对外契约"。

> 源码基线：`653de43f392cea924799701c1dee4320c11cf37e`。API分组与总览见 [api-inventory.md](api-inventory.md)；只摘录本模块**对外承诺**的方法，内部辅助函数不入本页。

## PowerMgrClient（电源状态控制）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/inner_api/native/include/power_mgr_client.h`（powermgr_client，`libpowermgr_client.z.so`） |
| 关键方法 | `static PowerMgrClient& GetInstance()` — 单例入口；`SuspendDevice(SuspendDeviceType reason, bool suspendImmed, const std::string& apiVersion)` — 灭屏并触发 suspend；`WakeupDevice(WakeupDeviceType reason, ...)` / `WakeupDeviceAsync(...)` — 唤醒亮屏（同步/异步）；`RebootDevice(reason)` / `ForceRebootDevice(reason)` / `ShutDownDevice(reason)` — 重启/强制重启/关机；`Hibernate(bool clearMemory, reason, apiVersion)` — 休眠到盘；`ForceSuspendDevice(apiVersion)` — 强制深睡（oneway，结果经 IPowerMgrAsync 回调）；`SetSuspendTag(tag)` — 设置内核 suspend tag；`RefreshActivity(UserActivityType type[, refreshReason])` — 刷新亮屏计时；`OverrideScreenOffTime(int64_t timeout)` / `RestoreScreenOffTime()` — 覆盖/恢复灭屏超时；`BlockScreenOff(reason)` / `UnblockScreenOff(reason)` — 阻塞/解除阻塞灭屏；`SetDeviceMode(PowerMode)` / `GetDeviceMode()` — 电源模式；`GetPowerConfig(sceneName, configVal)` / `SetPowerConfig(sceneName, configVal)` — 电源配置读写；`IsStandby(bool&)` — 待机态查询；`IsScreenOn()` / `IsFoldScreenOn()` / `IsCollaborationScreenOn()` / `IsForceSleeping()` / `GetState()` — 状态查询；`SetForceTimingOut(bool)` / `LockScreenAfterTimingOut(...)` / `LockScreenAfterTimingOutWithAppid(...)` — 灭屏后锁屏行为控制；`SetPowerKeyFilteringStrategy(strategy)` / `SetProxFilteringStrategy(strategy)` — 电源键/近距事件过滤策略；`GetShutdownReason(reason&)` — 取上次关机原因 |
| 数据类型 | `PowerState`（AWAKE/FREEZE/INACTIVE/STAND_BY/DOZE/SLEEP/HIBERNATE/SHUTDOWN/DIM/UNKNOWN，`power_state_machine_info.h`）；`SuspendDeviceType`、`WakeupDeviceType`、`UserActivityType`、`StateChangeReason`、`PowerKeyFilteringStrategy`、`ProxFilteringStrategy`、`InterfaceTimeoutType`（同文件）；`PowerMode`（`power_mode_info.h`，600~650）；`PowerErrors`（`power_errors.h`）；常量 `MAX_STRING_LENGTH=128`、`MIN_TIME_MS_BETWEEN_USERACTIVITIES=100` |
| 获取方式 | `PowerMgrClient::GetInstance()` 单例；内部经 `Connect()` 取 `sptr<IPowerMgr>` 代理（SA 3301），含死亡监听与最多 5 次×800ms 重连（`CONNECT_RETRY_COUNT`/`CONNECT_RETRY_MS`） |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 对电源状态机的统一控制入口：灭屏/唤醒/休眠/关机/重启/模式切换/运行锁代理。`ForceSuspendDevice` 与 `Hibernate` 为 oneway 异步——受理返回不等于执行完成，结果经 IPowerMgrAsync 回调通知；`WakeupDeviceAsync` 同理。同步方法（SuspendDevice/WakeupDevice 等）返回 `PowerErrors` 为"执行结果" |
| 典型调用流程 | 取单例 → Connect 取 IPowerMgr 代理 → Proxy 封包 IPC → Stub（power_mgr_stub，IDL 生成）分发 → PowerMgrService 校验权限/系统态 → 状态机/控制器执行 → 同步返回 PowerErrors 或异步经 IPowerMgrAsync 回调 |
| 前置条件 | 调用方需具备对应权限（见规格与约束）；服务进程 powermgr 已启动（sa_profile run-on-create=true）；多数写操作需系统应用身份（`Permission::IsSystem()`） |
| 后置状态 | 灭屏/唤醒改变 PowerState 并触发 IPowerStateCallback；关机/重启触发 ShutdownController；Hibernate 触发 ISyncHibernateCallback；失败路径一般无副作用，但关机/重启为不可逆操作，接管回调返回 true 会中断流程 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | `RebootDevice`/`ForceRebootDevice`/`ShutDownDevice`：系统应用 + `ohos.permission.REBOOT`；`GetPowerConfig`/`SetPowerConfig`：系统应用 + `ohos.permission.POWER_CONFIG`；`SuspendDevice`/`WakeupDevice`/`Hibernate`/`SetDeviceMode`/`GetDeviceMode`/`OverrideScreenOffTime`/`RestoreScreenOffTime`：系统应用（API19+ 需 `ohos.permission.POWER_MANAGER`）；`RefreshActivity`：系统应用 + `ohos.permission.REFRESH_USER_ACTION`；`SetForceTimingOut`/`LockScreenAfterTimingOut`/各类回调注册（PowerState/SyncSleep/PowerMode/RunningLockCallback 等）：`ohos.permission.POWER_MANAGER`；`LockScreenAfterTimingOutWithAppid`：系统应用 + `ohos.permission.TIMEOUT_SCREENOFF_DISABLE_LOCK`；`IsStandby`：系统应用 + `ohos.permission.POWER_OPTIMIZATION`；`SetPowerKeyFilteringStrategy`：系统应用 + `ohos.permission.POWER_MANAGER`；`SetProxFilteringStrategy`/`GetShutdownReason`：系统应用；`CreateRunningLock`/`Lock`/`UnLock`/`ProxyRunningLock(s)`/`ResetRunningLocks`/`IsRunningLockTypeSupported`：`ohos.permission.RUNNING_LOCK`（IsRunningLockTypeSupported 额外需系统应用） |
| 错误码 | `interfaces/inner_api/native/include/power_errors.h`：`ERR_OK=0`、`ERR_FAILURE=1`、`ERR_PERMISSION_DENIED=201`、`ERR_SYSTEM_API_DENIED=202`、`ERR_ENTERPRISE_POLICIES_DENIED=203`、`ERR_PARAM_INVALID=401`（基本类型校验）、`ERR_USER_PARAM_INVALID=4900400`（取值范围校验）、`ERR_CONNECTION_FAIL=4900101`、`ERR_FREQUENT_FUNCTION_CALL=4900201`、`ERR_POWER_MODE_TRANSIT_FAILED=4900301`、`ERR_SKIP_FUNCTION_CALL=4900401`、`ERR_READ_OPERATION_FAILED=4900501`、`ERR_WRITE_OPERATION_FAILED=4900601`、`ERR_SCREEN_OFF_BLOCKED=4900701`（灭屏被阻塞器拦截）、`ERR_CAPABILITY_NOT_SUPPORTED=801`；客户端另有 `GetError()` 取上次失败码、`error_` 成员缓存 |
| 线程与并发 | 单例线程安全（`std::mutex mutex_` 保护代理）；`Connect`/`ResetProxy` 加锁；`runningLocks_` 静态容器由 `runningLocksMutex_` 保护；IPC 调用可跨线程，回调所在线程由服务端 FFRT/Handler 决定；`RefreshActivity` 受 `MIN_TIME_MS_BETWEEN_USERACTIVITIES=100ms` 节流 |
| 容量与配额 | `RefreshActivity` 节流间隔 100ms（`MIN_TIME_MS_BETWEEN_USERACTIVITIES`/`MIN_TIME_MS_BETWEEN_MULTIMODEACTIVITIES`）；detail 字符串上限 `MAX_STRING_LENGTH=128`；重连 5 次×800ms；`GetShutdownReason` 返回最大 96 字节 |
| 稳定性等级 | innerapi（platformsdk/sasdk），本仓可演进；底层 IPC 码与 IDL 交易冻结，详见 [api-conventions.md](api-conventions.md) |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | samgr（SA 3301 查询）、ipc（IPC 框架）、safwk（SystemAbility 承载）、drivers_interface_power（HDI 电源代理，min_hdi_proxy_version 联动） |
| 下游影响 | 状态变更经 IPowerStateCallback 广播；模式变更经 IPowerModeCallback；关机/休眠/ULSR 各有专用回调链；HiSysEvent 上报（POWER domain，见 `powermanager.yaml`） |
| 平级关联 | `ShutdownClient`（关机回调专用客户端，与 PowerMgrClient 共享 IPowerMgr 代理）；`RunningLock`（运行锁对象，由 PowerMgrClient::CreateRunningLock 工厂创建） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/inner_api/native/include/power_mgr_client.h` |
| 实现入口 | 客户端：`frameworks/native/power_mgr_client.cpp`；服务端：`services/native/src/power_mgr_service.cpp`（PowerMgrService）；死亡监听：`PowerMgrClient::PowerMgrDeathRecipient` |
| IPC接口码/协议 | `interfaces/inner_api/IPowerMgr.idl`（生成 power_mgr_proxy/power_mgr_stub）；IPC 适配器 `services/native/src/power_mgr_service_ipc_adapter.cpp` |
| 测试参考 | `test/unittest/src/power_mgr_client_native_test.cpp`、`test/fuzztest/*_fuzzer`（约 50 个 fuzzer 覆盖各方法）、`test/apitest/inner_api` |

## RunningLock（运行锁与运行锁信息）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/inner_api/native/include/running_lock.h`、`running_lock_info.h`、`running_lock_token_stub.h`（powermgr_client） |
| 关键方法 | `RunningLock(wptr<IPowerMgr>& proxy, name, type, displayId=UINT64_MAX)` — 构造（一般不直接用，经 PowerMgrClient::CreateRunningLock 工厂）；`ErrCode Lock(int32_t timeOutMs=-1)` — 持锁（-1/0 为持久锁，>0 为定时锁，最后一次调用参数生效）；`ErrCode UnLock()` — 释放（一次调用释放全部）；`bool IsUsed()` — 是否持有中；`PowerErrors Init()` / `Recover(proxy)` — 初始化/服务重启后恢复；`ErrCode UpdateWorkSource(vector<int32_t> workSources)` — 更新工作源（oneway） |
| 数据类型 | `RunningLockType`（`running_lock_info.h`）：`RUNNINGLOCK_SCREEN=0`、`RUNNINGLOCK_BACKGROUND=1`、`RUNNINGLOCK_PROXIMITY_SCREEN_CONTROL=2`、`RUNNINGLOCK_COORDINATION=4`，及 BACKGROUND 派生子类型（PHONE/NOTIFICATION/AUDIO/SPORT/NAVIGATION/TASK/USER_IDLE，位运算组合）、`RUNNINGLOCK_BUTT`；`RunningLockInfo`（Parcelable：name/type/bundleName/pid/uid/displayId）；`VectorPair`（进程信息对序列化）；`IRunningLockToken`（token 远程 Broker，`running_lock_token_stub.h`） |
| 获取方式 | `PowerMgrClient::GetInstance().CreateRunningLock(name, type)` 返回 `shared_ptr<RunningLock>`；多屏变体 `CreateRunningLock(name, type, displayId)` 需 `POWER_MANAGER_LOCK_SUPPORT_MULTI_SCREEN` 宏；客户端静态维护 `runningLocks_` 容器并在服务死亡后 `RecoverRunningLocks()` 恢复 |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 阻止系统进入低功耗态：SCREEN 保持亮屏、BACKGROUND 保持 CPU 运行、PROXIMITY_SCREEN_CONTROL 近距控屏、COORDINATION 灭屏图传。`Lock(n)` 与 `Lock()` 后调用的参数生效；`UnLock()` 一次释放不论 Lock 次数。token 经 IPC 传服务端，服务死亡后客户端自动 Recover 重建 |
| 典型调用流程 | CreateRunningLock（IPC CreateRunningLockIpc 创建 token）→ Lock(timeoutMs)（IPC LockIpc）→ 业务运行 → UnLock()（IPC UnLockIpc）→ 对象析构 Release（IPC ReleaseRunningLockIpc） |
| 前置条件 | 调用方持 `ohos.permission.RUNNING_LOCK`；锁类型受支持（`IsRunningLockTypeSupported`，HAP 调用方有类型限制）；name 长度上限 `MAX_NAME_LEN=256` |
| 后置状态 | 持锁期间阻止对应低功耗；释放后若无可阻止项则状态机可推进；服务端 `runningLockMgr_` 维护锁表，超时锁到点自动释放并触发 IPowerRunninglockCallback 消息 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | CreateRunningLock/ReleaseRunningLock/Lock/UnLock/ProxyRunningLock(s)/ResetRunningLocks：`ohos.permission.RUNNING_LOCK`；IsRunningLockTypeSupported：系统应用 + `ohos.permission.RUNNING_LOCK`；QueryRunningLockLists/IsRunningLockEnabled：`ohos.permission.RUNNING_LOCK` |
| 错误码 | `ERR_PERMISSION_DENIED=201`（无 RUNNING_LOCK）、`ERR_PARAM_INVALID=401`（类型不支持）、`ERR_CONNECTION_FAIL=4900101`（代理不可用） |
| 线程与并发 | `RunningLock` 内部 `std::mutex mutex_` 保护状态；客户端 `runningLocksMutex_` 保护静态容器；Lock/UnLock 经 IPC 同步；UpdateWorkSource 为 oneway |
| 容量与配额 | name 上限 `MAX_NAME_LEN=256`；`CREATE_WITH_SCREEN_ON=0x10000000`（创建时亮屏标志）；BACKGROUND_USER_IDLE 类型需监听 `usual.event.ENTER_FORCE_SLEEP` 事件并在进入强睡后释放，且不能阻止强睡 |
| 稳定性等级 | innerapi；`RunningLockType` 枚举与 A_PMS 同源语义对齐（注释 "must sync with A_PMS"），变更需跨语义同步 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | IPowerMgr（创建/锁/释/代理 IPC）；NAPI runninglock 桥（`frameworks/napi/runninglock`） |
| 下游影响 | 持锁改变状态机灭屏/休眠判定；`IPowerRunninglockCallback` 通知锁消息；`IRunningLockChangedCallback` 通知锁状态变更（SCREEN 类，按 displayId） |
| 平级关联 | PowerMgrClient（工厂与代理入口）；`IPowerRunninglockCallback`（锁消息回调，与本组配合监听超时/异常） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/inner_api/native/include/running_lock.h`、`interfaces/inner_api/native/include/running_lock_info.h` |
| 实现入口 | 客户端：`frameworks/native/running_lock.cpp`；服务端锁管理：`services/native/src/runninglock/`（running_lock_mgr）；token Stub/Proxy：`running_lock_token_stub.h` |
| IPC接口码/协议 | `interfaces/inner_api/IPowerMgr.idl` 中 CreateRunningLockIpc/ReleaseRunningLockIpc/LockIpc/UnLockIpc/IsUsedIpc/QueryRunningLockListsIpc/ProxyRunningLockIpc/ResetRunningLocksIpc/UpdateWorkSourceIpc/IsRunningLockEnabledIpc |
| 测试参考 | `test/unittest/src/running_lock_native_test.cpp`、`running_lock_mock_test.cpp`、`running_lock_hub_native_test.cpp`、`test/fuzztest/createrunninglock_fuzzer`、`test/fuzztest/lockunlockisused_fuzzer` |

## IPowerStateCallback（电源状态变更回调）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/inner_api/native/include/ipower_state_callback.h`（powermgr_client） |
| 关键方法 | `virtual void OnPowerStateChanged(PowerState state)` — 同步电源状态变更通知；`virtual void OnAsyncPowerStateChanged(PowerState state)` — 异步电源状态变更通知 |
| 数据类型 | `PowerState`（`power_state_machine_info.h`）；`DECLARE_INTERFACE_DESCRIPTOR(u"ohos.powermgr.IPowerStateCallback")` |
| 获取方式 | 经 `PowerMgrClient::GetInstance().RegisterPowerStateCallback(callback, isSync=true)` 注册，`UnRegisterPowerStateCallback` 注销；isSync=true 走 OnPowerStateChanged，false 走 OnAsyncPowerStateChanged |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 监听电源状态机迁移（AWAKE/DIM/INACTIVE/SLEEP 等）。同步回调阻塞状态机流程直到返回，异步回调不阻塞 |
| 典型调用流程 | 实现 IPowerStateCallback 子类（继承 IRemoteStub）→ RegisterPowerStateCallback → 状态变更时服务端经 PowerStateCallbackProxy 回调 → OnPowerStateChanged/OnAsyncPowerStateChanged |
| 前置条件 | 调用方持 `ohos.permission.POWER_MANAGER`；callback 非空 |
| 后置状态 | 注册成功后持续接收通知直到 UnRegister 或代理死亡 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 注册/注销需 `ohos.permission.POWER_MANAGER`（`services/native/src/power_mgr_service.cpp` RegisterPowerStateCallback 校验） |
| 错误码 | 注册失败返回 false（bool）；权限不足不抛错码，静默拒绝 |
| 线程与并发 | 同步回调在状态机执行线程（阻塞）；异步回调经服务端 FFRT/Handler 派发；服务端 `stateMutex_` 保护回调表 |
| 容量与配额 | 无显式上限（待核实：是否存在监听器数量限制） |
| 稳定性等级 | innerapi；IPC 码 `PowerStateCallbackInterfaceCode` 冻结 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | PowerStateMachine（状态机触发） |
| 下游影响 | 消费方据此同步屏幕/业务状态 |
| 平级关联 | `IScreenOffPreCallback`（灭屏前置，按剩余时间提前触发，早于状态变更）；`IPowerModeCallback`（模式变更，正交维度） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/inner_api/native/include/ipower_state_callback.h` |
| 实现入口 | Proxy：`services/zidl/src/power_state_callback_proxy.cpp`；Stub：`services/zidl/src/power_state_callback_stub.cpp` |
| IPC接口码/协议 | `interfaces/inner_api/native/include/power_state_callback_ipc_interface_code.h`（PowerStateCallbackInterfaceCode：POWER_STATE_CHANGED=0、ASYNC_POWER_STATE_CHANGED=1） |
| 测试参考 | `test/unittest/src/power_client_callback_test.cpp`、`test/fuzztest/powerstatecallback_fuzzer` |

## IPowerModeCallback（电源模式变更回调）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/inner_api/native/include/ipower_mode_callback.h`（powermgr_client）；枚举 `interfaces/inner_api/native/include/power_mode_info.h` |
| 关键方法 | `virtual void OnPowerModeChanged(PowerMode mode)` — 电源模式变更通知 |
| 数据类型 | `PowerMode`（`power_mode_info.h`：NORMAL_MODE=600、POWER_SAVE_MODE、PERFORMANCE_MODE、EXTREME_POWER_SAVE_MODE、CUSTOM_POWER_SAVE_MODE=650）；`DECLARE_INTERFACE_DESCRIPTOR(u"ohos.powermgr.IPowerModeCallback")` |
| 获取方式 | `PowerMgrClient::GetInstance().RegisterPowerModeCallback(callback)` / `UnRegisterPowerModeCallback(callback)` |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 监听 `SetDeviceMode` 触发的电源模式切换通知 |
| 典型调用流程 | 实现 IPowerModeCallback → RegisterPowerModeCallback → SetDeviceMode 后服务端经 PowerModeCallbackProxy 回调 OnPowerModeChanged |
| 前置条件 | 调用方持 `ohos.permission.POWER_MANAGER` |
| 后置状态 | 持续接收直到注销 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 注册/注销需 `ohos.permission.POWER_MANAGER` |
| 错误码 | 注册失败返回 false |
| 线程与并发 | 回调经服务端派发；`lockMutex_`/模式控制器保护 |
| 容量与配额 | 无显式上限 |
| 稳定性等级 | innerapi；IPC 码冻结；PowerMode 枚举值域 600~650 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | PowerMgrService 模式控制器（`services/native/src/power_screen_saver`、setting） |
| 下游影响 | 消费方按模式调整自身功耗策略 |
| 平级关联 | `IPowerStateCallback`（状态变更，正交） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/inner_api/native/include/ipower_mode_callback.h`、`interfaces/inner_api/native/include/power_mode_info.h` |
| 实现入口 | Proxy：`services/zidl/src/power_mode_callback_proxy.cpp`；Stub：`services/zidl/src/power_mode_callback_stub.cpp` |
| IPC接口码/协议 | `interfaces/inner_api/native/include/power_mode_callback_ipc_interface_code.h`（PowerModeCallbackInterfaceCode：POWER_MODE_CHANGED=0） |
| 测试参考 | `test/unittest/src/power_register_callback_mode_test.cpp`、`test/fuzztest/powermodecallback_fuzzer` |

## IScreenOffPreCallback（灭屏前置回调）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/inner_api/native/include/iscreen_off_pre_callback.h`（powermgr_client） |
| 关键方法 | `virtual void OnScreenStateChanged(uint32_t state)` — 灭屏前按注册剩余时间提前触发 |
| 数据类型 | state 为屏幕状态码；`DECLARE_INTERFACE_DESCRIPTOR(u"ohos.powermgr.IScreenOffPreCallback")` |
| 获取方式 | `PowerMgrClient::GetInstance().RegisterScreenStateCallback(int32_t remainTime, callback)` — remainTime 为提前触发的剩余毫秒；`UnRegisterScreenStateCallback(callback)` |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 在灭屏计时到达前按指定剩余时间提前通知，供消费方做灭屏前准备（如保存状态、刷新 UI） |
| 典型调用流程 | RegisterScreenStateCallback(remainTime, cb) → 计时到 remainTime 时服务端经 ScreenOffPreCallbackProxy 回调 OnScreenStateChanged |
| 前置条件 | 调用方持 `ohos.permission.POWER_MANAGER`；remainTime 合法 |
| 后置状态 | 持续接收直到注销 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 注册/注销需 `ohos.permission.POWER_MANAGER` |
| 错误码 | 注册失败返回 false |
| 线程与并发 | 回调由 screenoffpre 控制器调度；待核实具体线程 |
| 容量与配额 | remainTime 取值边界待核实 |
| 稳定性等级 | innerapi；IPC 码冻结 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | screenoffpre 控制器（`services/native/src/screenoffpre`） |
| 下游影响 | 消费方灭屏前准备 |
| 平级关联 | `IPowerStateCallback`（状态变更回调，前置回调早于其触发） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/inner_api/native/include/iscreen_off_pre_callback.h` |
| 实现入口 | Proxy：`services/zidl/src/screen_off_pre_callback_proxy.cpp`；Stub：`services/zidl/src/screen_off_pre_callback_stub.cpp`；控制器：`services/native/src/screenoffpre` |
| IPC接口码/协议 | `interfaces/inner_api/native/include/screen_off_pre_callback_ipc_interface_code.h`（ScreenOffPreCallbackInterfaceCode：SCREEN_OFF_PRE_CHANGED=0） |
| 测试参考 | `test/fuzztest/screenstatecallback_fuzzer` |

## IPowerRunninglockCallback（运行锁消息回调）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/inner_api/native/include/ipower_runninglock_callback.h`（powermgr_client） |
| 关键方法 | `virtual void HandleRunningLockMessage(std::string message)` — 运行锁消息通知（超时、异常等） |
| 数据类型 | message 为字符串消息体；`DECLARE_INTERFACE_DESCRIPTOR(u"ohos.powermgr.IPowerRunninglockCallback")` |
| 获取方式 | `PowerMgrClient::GetInstance().RegisterRunningLockCallback(callback)` / `UnRegisterRunningLockCallback(callback)` |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 接收运行锁相关消息（如持锁超时 `APP_HOLD_RUNNINGLOCK_TIMEOUT` 上报前的通知），供持有方感知锁状态异常 |
| 典型调用流程 | RegisterRunningLockCallback → 运行锁超时/异常时服务端经 PowerRunninglockCallbackProxy 回调 HandleRunningLockMessage |
| 前置条件 | 调用方持 `ohos.permission.POWER_MANAGER` |
| 后置状态 | 持续接收直到注销 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 注册/注销需 `ohos.permission.POWER_MANAGER` |
| 错误码 | 注册失败返回 false |
| 线程与并发 | 回调经服务端 runningLockMgr 派发 |
| 容量与配额 | 无显式上限 |
| 稳定性等级 | innerapi；IPC 码冻结 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | RunningLockManager（`services/native/src/runninglock`） |
| 下游影响 | 持有方据此处理超时锁 |
| 平级关联 | `IRunningLockChangedCallback`（锁状态变更，按 displayId 过滤 SCREEN 锁）；`RunningLock`（锁对象） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/inner_api/native/include/ipower_runninglock_callback.h` |
| 实现入口 | Proxy：`services/zidl/src/power_runninglock_callback_proxy.cpp`；Stub：`services/zidl/src/power_runninglock_callback_stub.cpp` |
| IPC接口码/协议 | `interfaces/inner_api/native/include/power_runninglock_callback_ipc_interface_code.h`（PowerRunninglockCallbackInterfaceCode：POWER_RUNNINGLOCK_CHANGED=0） |
| 测试参考 | `test/fuzztest/runninglockcallback_fuzzer` |

## IRunningLockChangedCallback（运行锁状态变更回调）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/inner_api/native/include/irunning_lock_changed_callback.h`（powermgr_client） |
| 关键方法 | `virtual void OnAsyncScreenRunningLockChanged(RunningLockChangeState state, uint64_t displayId)` — SCREEN 类运行锁持/释状态异步通知（按 displayId 过滤） |
| 数据类型 | `RunningLockChangeState`（RUNNINGLOCK_STATE_LOCKED=0、RUNNINGLOCK_STATE_UNLOCKED=1）；`DECLARE_INTERFACE_DESCRIPTOR(u"ohos.powermgr.IRunningLockChangedCallback")` |
| 获取方式 | `PowerMgrClient::GetInstance().RegisterRunningLockChangedCallback(callback, displayId=UINT64_MAX)` / `UnRegisterRunningLockChangedCallback(callback, displayId=UINT64_MAX)`；注销时 displayId 须与注册一致 |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 异步通知 SCREEN 类运行锁的持有/释放变更，支持按 displayId 过滤（默认 UINT64_MAX 为全部屏幕） |
| 典型调用流程 | RegisterRunningLockChangedCallback(cb, displayId) → SCREEN 锁 Lock/UnLock 时服务端经 RunningLockChangedCallbackProxy 异步回调 OnAsyncScreenRunningLockChanged |
| 前置条件 | 调用方经 PowerMgrClient 注册；displayId 注册/注销须匹配 |
| 后置状态 | 持续接收直到注销 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 注册/注销需系统应用 + `ohos.permission.RUNNING_LOCK`（`services/native/src/power_mgr_service.cpp` 3199-3214），受 `POWER_MANAGER_ENABLE_MONITOR_RUNNING_LOCK_CHANGE` 宏门控；不满足返回 `ERR_SYSTEM_API_DENIED`/`ERR_PERMISSION_DENIED` |
| 错误码 | `ERR_SYSTEM_API_DENIED=202`（非系统应用）、`ERR_PERMISSION_DENIED=201`（无 RUNNING_LOCK）、`ERR_PARAM_INVALID=401`（callback 空）、`ERR_OK=0` |
| 线程与并发 | 异步回调，不阻塞锁流程 |
| 容量与配额 | 无显式上限 |
| 稳定性等级 | innerapi；IPC 码冻结 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | RunningLockManager（`services/native/src/runninglock`） |
| 下游影响 | 消费方按屏幕锁状态联动显示策略（需 `power_manager_feature_enable_monitor_running_lock_change`） |
| 平级关联 | `IPowerRunninglockCallback`（锁消息，不区分屏幕） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/inner_api/native/include/irunning_lock_changed_callback.h` |
| 实现入口 | Proxy：`services/zidl/src/running_lock_changed_callback_proxy.cpp`；Stub：`services/zidl/src/running_lock_changed_callback_stub.cpp` |
| IPC接口码/协议 | `interfaces/inner_api/native/include/running_lock_changed_callback_ipc_interface_code.h`（RunningLockChangedCallbackInterfaceCode：RUNNINGLOCK_STATE_CHANGED=0） |
| 测试参考 | `test/unittest/src/running_lock_changed_callback_proxy_test.cpp`、`running_lock_changed_callback_stub_test.cpp`、`test/fuzztest/registerrunninglockchangedcallback_fuzzer` |

## ShutdownClient（关机回调组）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/inner_api/native/include/shutdown/ishutdown_client.h`、`shutdown_client.h`、`isync_shutdown_callback.h`、`iasync_shutdown_callback.h`、`itakeover_shutdown_callback.h`、`shutdown_priority.h`、`takeover_info.h`（powermgr_client） |
| 关键方法 | `ShutdownClient::RegisterShutdownCallback(ITakeOverShutdownCallback&, ShutdownPriority)` / `RegisterShutdownCallback(IAsyncShutdownCallback&, priority)` / `RegisterShutdownCallback(ISyncShutdownCallback&, priority)` — 三类回调注册（重载）；对应 `UnRegisterShutdownCallback`；回调方法：`ITakeOverShutdownCallback::OnTakeOverShutdown(TakeOverInfo)` / `OnTakeOverHibernate(TakeOverInfo)`（返回 true 中断流程）；`IAsyncShutdownCallback::OnAsyncShutdown()` / `OnAsyncShutdownOrReboot(bool isReboot)`（30s 超时）；`ISyncShutdownCallback::OnSyncShutdown()` / `OnSyncShutdownOrReboot(bool isReboot)` |
| 数据类型 | `ShutdownPriority`（`shutdown_priority.h`：LOW=0、DEFAULT、HIGH、HIGHEST、LOWEST，后两者系统内部保留）；`TakeOverInfo`（Parcelable：reason_、intfParam_）；三个 Broker descriptor：`ohos.powermgr.ITakeOverShutdownCallback`/`IAsyncShutdownCallback`/`ISyncShutdownCallback`；`itake_over_shutdown_callback.h` 为 `itakeover_shutdown_callback.h` 的兼容别名头 |
| 获取方式 | `ShutdownClient::GetInstance()`（DelayedRefSingleton 单例，`shutdown_client.h`），内部 Connect 取 IPowerMgr 代理；亦可经 `PowerMgrClient::GetInstance().RegisterAsyncShutdownCallback(cb, priority)` 注册异步回调 |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 关机/重启/休眠流程的三阶段回调：TakeOver（可中断，返回 true 则中止关机）、Async（异步执行，最多等 30s 后强关）、Sync（同步执行，阻塞直至返回）。回调按优先级 HIGHEST→LOWEST 依次触发 |
| 典型调用流程 | 实现 X 回调子类（IRemoteStub）→ ShutdownClient::GetInstance().RegisterShutdownCallback(cb, priority) → 关机触发时服务端 ShutdownController 按优先级回调各 Broker Proxy → TakeOver 先行（可中断）→ Async（限时）→ Sync（阻塞）→ 实际关机 |
| 前置条件 | 三类回调经 ShutdownClient::RegisterShutdownCallback 注册需系统应用（IsSystem）；异步回调另可经 PowerMgrClient::RegisterAsyncShutdownCallback 路径注册（额外需 `ohos.permission.REBOOT`） |
| 后置状态 | TakeOver 返回 true 中断关机/休眠，流程不继续；Async 超时则强关；Sync 阻塞流程直至回调返回 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | TakeOver/Sync/Async 经 ShutdownClient::RegisterShutdownCallback 注册需系统应用（`Permission::IsSystem()`，RETURN_IF，`services/native/src/power_mgr_service.cpp` 2333-2387）；异步回调经 PowerMgrClient::RegisterAsyncShutdownCallback 注册需系统应用 + `ohos.permission.REBOOT`（3118-3167，返回 PowerErrors） |
| 错误码 | ShutdownClient 路径无 PowerErrors 返回（void，权限不足静默 RETURN_IF）；PowerMgrClient::RegisterAsyncShutdownCallback 路径返回 `ERR_SYSTEM_API_DENIED=202`/`ERR_PERMISSION_DENIED=201`/`ERR_PARAM_INVALID=401`（callback 空） |
| 线程与并发 | 回调在 ShutdownController 执行线程；async 限时 30s 后中断；sync 阻塞；服务端 `shutdownMutex_` 保护 |
| 容量与配额 | Async 回调最长执行 30s（超时强关）；HIGHEST/LOWEST 保留给系统内部，普通消费方用 LOW/DEFAULT/HIGH |
| 稳定性等级 | innerapi；三个 IPC 码枚举冻结 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | ShutdownController（`services/native/src/shutdown`）；PowerMgrService::ShutDownDevice/RebootDevice 触发 |
| 下游影响 | TakeOver 可中断关机影响 init 关机时序；Sync/Async 影响关机前持久化窗口 |
| 平级关联 | `ISyncHibernateCallback`（休眠到盘回调，OnTakeOverHibernate 复用 TakeOver 机制）；`ITakeOverSuspendCallback`（灭屏接管，粒度为灭屏而非关机） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/inner_api/native/include/shutdown/ishutdown_client.h`、`shutdown_client.h`、`isync_shutdown_callback.h`、`iasync_shutdown_callback.h`、`itakeover_shutdown_callback.h` |
| 实现入口 | 客户端：`frameworks/native/shutdown/shutdown_client.cpp`；Proxy/Stub：`services/zidl/src/shutdown/`（async/sync/takeover 各 proxy+stub）；控制器：`services/native/src/shutdown` |
| IPC接口码/协议 | `interfaces/inner_api/native/include/shutdown/async_shutdown_callback_ipc_interface_code.h`（CMD_ON_ASYNC_SHUTDOWN=0、CMD_ON_ASYNC_SHUTDOWN_OR_REBOOT=1）；`sync_shutdown_callback_ipc_interface_code.h`（CMD_ON_SYNC_SHUTDOWN=0、CMD_ON_SYNC_SHUTDOWN_OR_REBOOT=1）；`takeover_shutdown_callback_ipc_interface_code.h`（CMD_ON_TAKEOVER_SHUTDOWN=0） |
| 测试参考 | `test/apitest/inner_api/shutdown`、`test/unittest/src/power_mgr_mock_test.cpp`、`test/fuzztest/asyncshutdowncallback_fuzzer`、`test/fuzztest/syncshutdowncallback_fuzzer`、`test/fuzztest/takeovershutdowncallback_fuzzer` |

## SuspendCallback组（休眠/接管休眠回调）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/inner_api/native/include/suspend/isync_sleep_callback.h`、`itake_over_suspend_callback.h`、`sleep_priority.h`、`takeover_suspend_priority.h`（powermgr_client） |
| 关键方法 | `ISyncSleepCallback::OnSyncSleep(bool onForceSleep)` / `OnSyncWakeup(bool onForceSleep)` — 同步休眠/唤醒通知；`ITakeOverSuspendCallback::OnTakeOverSuspend(SuspendDeviceType type)` — 灭屏接管（返回 true 则由注册方自行触发后续灭屏流程） |
| 数据类型 | `SleepPriority`（`sleep_priority.h`：LOW/DEFAULT/HIGH）；`TakeOverSuspendPriority`（`takeover_suspend_priority.h`：LOW=0/DEFAULT=1/HIGH=2）；`SuspendDeviceType`；两个 Broker descriptor：`ohos.powermgr.ISyncSleepCallback`/`ITakeOverSuspendCallback` |
| 获取方式 | `PowerMgrClient::GetInstance().RegisterSyncSleepCallback(cb, SleepPriority priority)` / `UnRegisterSyncSleepCallback(cb)`；`RegisterSuspendTakeoverCallback(cb, TakeOverSuspendPriority priority)` / `UnRegisterSuspendTakeoverCallback(cb)` |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | ISyncSleepCallback：系统进入/退出深睡（S3 suspend to RAM）的同步通知，onForceSleep 区分强睡路径；ITakeOverSuspendCallback：灭屏流程接管，返回 true 后注册方负责触发后续灭屏（用于需要前置处理的场景） |
| 典型调用流程 | 注册 → SuspendController 进入/退出 suspend 时按优先级回调 ISyncSleepCallback Proxy → 灭屏触发时 TakeOver 回调先行，true 则交由注册方推进 |
| 前置条件 | 注册/注销需 `ohos.permission.POWER_MANAGER`；`RegisterSuspendTakeoverCallback` 受 `POWER_MANAGER_TAKEOVER_SUSPEND`（`power_manager_feature_surport_takeover_suspend`）特性门控，未开启返回 false |
| 后置状态 | 持续接收直到注销 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 注册/注销需 `ohos.permission.POWER_MANAGER`（`services/native/src/power_mgr_service.cpp` 1989-2056） |
| 错误码 | 注册失败返回 false（含特性未开启） |
| 线程与并发 | 同步回调在 SuspendController 线程阻塞；服务端 `suspendMutex_` 保护 |
| 容量与配额 | 无显式上限 |
| 稳定性等级 | innerapi；两个 IPC 码枚举冻结；TakeOver 受特性开关门控 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | SuspendController（`services/native/src/suspend`） |
| 下游影响 | SyncSleep 回调阻塞休眠流程，影响 suspend 时序；TakeOver 改变灭屏触发归属 |
| 平级关联 | `ISyncHibernateCallback`（休眠到盘，更深层级）；`ShutdownClient` TakeOver（关机接管，粒度更大） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/inner_api/native/include/suspend/isync_sleep_callback.h`、`itake_over_suspend_callback.h` |
| 实现入口 | Proxy：`services/zidl/src/sync_sleep_callback_proxy.cpp`、`takeover_suspend_callback_proxy.cpp`；Stub：`services/zidl/src/sync_sleep_callback_stub.cpp`、`takeover_suspend_callback_stub.cpp`；控制器：`services/native/src/suspend` |
| IPC接口码/协议 | `interfaces/inner_api/native/include/suspend/sync_sleep_callback_ipc_interface_code.h`（CMD_ON_SYNC_SLEEP=0、CMD_ON_SYNC_WAKEUP=1）；`take_over_callback_ipc_interface_code.h`（CMD_ON_TAKEOVER_SUSPEND=0） |
| 测试参考 | `test/unittest/src/power_state_level_framework_test.cpp`、`test/fuzztest/syncsleepcallback_fuzzer`、`test/fuzztest/registersuspendtakeovercallback_fuzzer` |

## ISyncHibernateCallback（休眠到盘回调）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/inner_api/native/include/hibernate/isync_hibernate_callback.h`、`hibernate_callback_priority.h`（powermgr_client） |
| 关键方法 | `virtual void OnSyncHibernate()` — 进入休眠到盘（S4 suspend to disk）同步通知；`virtual void OnSyncWakeup(bool hibernateResult=false)` — 从休眠到盘唤醒同步通知 |
| 数据类型 | `HibernateCallbackPriority`（`hibernate_callback_priority.h`：LOW/DEFAULT/HIGH）；Broker descriptor：`ohos.powermgr.ISyncHibernateCallback` |
| 获取方式 | `PowerMgrClient::GetInstance().RegisterSyncHibernateCallback(cb)` 或 `RegisterSyncHibernateCallback(cb, HibernateCallbackPriority priority)` / `UnRegisterSyncHibernateCallback(cb)` |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 监听 S4（suspend to disk）休眠/唤醒。OnSyncHibernate 在进入 S4 前同步触发；OnSyncWakeup 在从 S4 唤醒后触发，hibernateResult 标识上次休眠结果 |
| 典型调用流程 | 注册 → `Hibernate(clearMemory, reason)` 触发 S4 → HibernateController 按优先级回调 OnSyncHibernate → 唤醒后回调 OnSyncWakeup |
| 前置条件 | 受 `POWER_MANAGER_POWER_ENABLE_S4`（`power_manager_feature_enable_s4`，参数 `const.power.enable_s4=true`）特性门控，未开启返回 false；回调注册无独立权限校验（仅特性门控），Hibernate 触发本身需系统应用 + `ohos.permission.POWER_MANAGER` |
| 后置状态 | 持续接收直到注销 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 无独立权限校验（仅 S4 特性门控，未开启返回 false）；Hibernate 触发本身需系统应用 + `ohos.permission.POWER_MANAGER` |
| 错误码 | 注册失败返回 false（特性未开启）；注册为 bool 无 PowerErrors 返回 |
| 线程与并发 | 同步回调在 HibernateController 线程阻塞；`hibernateMutex_` 保护 |
| 容量与配额 | 无显式上限 |
| 稳定性等级 | innerapi；IPC 码冻结；受 S4 特性门控 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | HibernateController（`services/native/src/hibernate`）；PowerMgrService::Hibernate 触发 |
| 下游影响 | 消费方做 S4 前后状态保存/恢复 |
| 平级关联 | `ISyncSleepCallback`（S3 suspend to RAM，更浅层级）；`ShutdownClient` TakeOver（OnTakeOverHibernate 复用接管机制） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/inner_api/native/include/hibernate/isync_hibernate_callback.h`、`hibernate_callback_priority.h` |
| 实现入口 | Proxy：`services/zidl/src/sync_hibernate_callback_proxy.cpp`；Stub：`services/zidl/src/sync_hibernate_callback_stub.cpp`；控制器：`services/native/src/hibernate` |
| IPC接口码/协议 | `interfaces/inner_api/native/include/hibernate/sync_hibernate_callback_ipc_interface_code.h`（CMD_ON_SYNC_HIBERNATE=0、CMD_ON_SYNC_WAKEUP=1） |
| 测试参考 | `test/unittest/src/hibernate_controller_test.cpp`、`test/fuzztest/synchibernatecallback_fuzzer`、`test/fuzztest/hibernate_fuzzer` |

## IUlsrCallback（ULSR回调）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/inner_api/native/include/ulsr/iulsr_callback.h`（powermgr_client） |
| 关键方法 | `virtual void OnSyncUlsr()` — 进入 ULSR（超低待机）前同步触发（阻塞，默认 15s 超时）；`virtual void OnAsyncWakeup(bool ulsrResult=false)` — 从 ULSR 唤醒异步通知（不阻塞唤醒流程） |
| 数据类型 | `UlsrPriority`（同文件：LOW/DEFAULT/HIGH）；Broker descriptor：`ohos.powermgr.IUlsrCallback` |
| 获取方式 | `PowerMgrClient::GetInstance().RegisterUlsrCallback(cb, UlsrPriority priority=DEFAULT)` / `UnRegisterUlsrCallback(cb)`；返回 PowerErrors |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | ULSR（Ultra Low Standby Region/超低待机）进入/唤醒回调。OnSyncUlsr 同步阻塞进入流程（15s 超时）；OnAsyncWakeup 异步通知唤醒，不阻塞 |
| 典型调用流程 | RegisterUlsrCallback(cb, priority) → 系统进入 ULSR 前按优先级回调 OnSyncUlsr（同步，限时 15s）→ 从 ULSR 唤醒后异步回调 OnAsyncWakeup |
| 前置条件 | 受 `POWER_MANAGER_ENABLE_SUSPEND_WITH_TAG` 宏门控（未开启返回 `ERR_PARAM_INVALID`）；注册需系统应用身份 |
| 后置状态 | 持续接收直到注销 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 注册/注销需系统应用（`Permission::IsSystem()`，`services/native/src/power_mgr_service.cpp` 2087-2130），不满足返回 `ERR_SYSTEM_API_DENIED=202` |
| 错误码 | `ERR_SYSTEM_API_DENIED=202`（非系统应用）、`ERR_PARAM_INVALID=401`（特性 `POWER_MANAGER_ENABLE_SUSPEND_WITH_TAG` 未开启时返回）、`ERR_OK=0` |
| 线程与并发 | OnSyncUlsr 同步阻塞（15s 超时）；OnAsyncWakeup 异步不阻塞 |
| 容量与配额 | OnSyncUlsr 默认 15s 超时（注释明示） |
| 稳定性等级 | innerapi；IPC 码冻结；受 ULSR 特性门控 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | ULSR 控制器（`services/native/src/ulsr`） |
| 下游影响 | 消费方做 ULSR 前后资源调度 |
| 平级关联 | `ISyncHibernateCallback`（S4）、`ISyncSleepCallback`（S3）——ULSR 为更深层级待机 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/inner_api/native/include/ulsr/iulsr_callback.h` |
| 实现入口 | Proxy：`services/zidl/src/ulsr_callback_proxy.cpp`；Stub：`services/zidl/src/ulsr_callback_stub.cpp`；控制器：`services/native/src/ulsr` |
| IPC接口码/协议 | `interfaces/inner_api/native/include/ulsr/ulsr_callback_ipc_interface_code.h`（CMD_ON_SYNC_ULSR=0、CMD_ON_ASYNC_WAKEUP=1） |
| 测试参考 | `test/fuzztest/ulsrcallback_fuzzer` |

## IProximityController（近距控制器接口）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/inner_api/native/include/iproximity_controller.h`（powermgr_client） |
| 关键方法 | `virtual void Enable()` / `Disable()` — 启停近距控制；`virtual void OnClose()` / `OnAway()` — 近距接近/远离事件；内联状态接口：`SetEnabled`、`IsEnabled`、`SetSupported`、`IsSupported`、`SetClose`、`IsClose`、`SetStatus`、`GetStatus`、`Clear` |
| 数据类型 | enum `PROXIMITY_AWAY=0`、`PROXIMITY_CLOSE`；状态成员 enabled_/support_/isClose_/status_ |
| 获取方式 | 抽象基类，由服务端 `proximity_sensor_controller`（`services/native/src/proximity_sensor_controller`）实现；非直接面向消费方构造 |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 近距传感器控屏抽象：Enable 后监听近距事件，OnClose 触发灭屏（PROXIMITY_SCREEN_CONTROL 锁场景），OnAway 恢复 |
| 典型调用流程 | 服务端实例化实现类 → Enable → 传感器事件 → OnClose/OnAway → 联动 RunningLock 与状态机 |
| 前置条件 | 设备支持近距传感器（IsSupported） |
| 后置状态 | OnClose 改变 isClose_ 并联动控屏 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 无直接权限（服务内部接口）；外部经 `SetProxFilteringStrategy` 间接影响 |
| 错误码 | 无 |
| 线程与并发 | 待核实（传感器回调线程） |
| 容量与配额 | 无 |
| 稳定性等级 | innerapi（抽象接口，本仓演进） |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | sensor 组件、drivers_interface_power |
| 下游影响 | 联动 RunningLock（PROXIMITY_SCREEN_CONTROL）与状态机灭屏 |
| 平级关联 | `PowerMgrClient::SetProxFilteringStrategy`（近距事件过滤策略入口） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/inner_api/native/include/iproximity_controller.h` |
| 实现入口 | 服务端实现：`services/native/src/proximity_sensor_controller` |
| IPC接口码/协议 | 无（进程内抽象接口） |
| 测试参考 | `test/unittest/src/power_getcontroller_mock_test.cpp` |

## IScreenCommonEventController（屏幕公共事件接口）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/inner_api/native/include/iscreen_common_event_controller.h`（powermgr_client） |
| 关键方法 | `virtual uint32_t SetScreenOnCommonEventRules(StateChangeReason reason)` — 设置亮屏公共事件规则；`virtual uint32_t SendCustomizedScreenEvent(PowerState state, const set<string>& bundleNames)` — 发送定制屏幕事件给指定 bundle；`virtual uint32_t NotifyOperateEventAfterScreenOn()` — 亮屏后操作事件通知；`virtual uint32_t HandleTouchEvents(shared_ptr<MMI::PointerEvent>)` — 处理触摸事件 |
| 数据类型 | `StateChangeReason`、`PowerState`（`power_state_machine_info.h`）；`MMI::PointerEvent`（input 组件） |
| 获取方式 | 抽象基类，由服务端 `screen_common_event_customized`（`services/native/src/screen_common_event_customized`）实现 |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 屏幕公共事件的规则与定制分发：按亮屏原因设置事件规则、向指定 bundle 发送定制事件、处理亮屏后操作与触摸事件 |
| 典型调用流程 | 服务端实例化实现 → 状态变更时 SetScreenOnCommonEventRules/SendCustomizedScreenEvent → common_event_service 分发 |
| 前置条件 | 受 `power_manager_feature_watch_limit_screen_common_event_publish` 等特性门控 |
| 后置状态 | 发送公共事件给消费应用 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 无直接权限（服务内部接口） |
| 错误码 | 返回 uint32_t 结果码（待核实具体语义） |
| 线程与并发 | 待核实 |
| 容量与配额 | 无 |
| 稳定性等级 | innerapi（抽象接口，本仓演进） |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | common_event_service、input（MMI）、window_manager |
| 下游影响 | 消费应用经公共事件接收屏幕状态 |
| 平级关联 | `IPowerStateCallback`（状态变更回调，本组为其公共事件分发侧） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/inner_api/native/include/iscreen_common_event_controller.h` |
| 实现入口 | 服务端实现：`services/native/src/screen_common_event_customized` |
| IPC接口码/协议 | 无（进程内抽象接口） |
| 测试参考 | 待核实（未发现独立单测） |

## IPowerMgr SA IPC契约（A2）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/inner_api/IPowerMgr.idl`（idl_gen_interface 目标 `powermgr_interface`，生成 power_mgr_proxy/power_mgr_stub）；生成头 `ipower_mgr.h` 在 `${target_gen_dir}`；SA ID 3301（`sa_profile/3301.json`） |
| 关键方法 | IDL 声明约 82 个 IPC 交易（75 个不同方法），覆盖运行锁（CreateRunningLockIpc/ReleaseRunningLockIpc/LockIpc/UnLockIpc/IsUsedIpc/QueryRunningLockListsIpc/ProxyRunningLockIpc(s)/ResetRunningLocksIpc/UpdateWorkSourceIpc/IsRunningLockEnabledIpc）、状态机（RebootDeviceIpc/RebootDeviceForDeprecatedIpc/ForceRebootDeviceIpc/ShutDownDeviceIpc/SetSuspendTagIpc/SuspendDeviceIpc/WakeupDeviceIpc/WakeupDeviceAsyncIpc[oneway]/RefreshActivityIpc/OverrideScreenOffTimeIpc/RestoreScreenOffTimeIpc/GetStateIpc/IsScreenOnIpc/IsFoldScreenOnIpc/IsCollaborationScreenOnIpc/ForceSuspendDeviceIpc[oneway]/IsForceSleepingIpc）、回调注册（Register/UnRegister 各类回调）、模式/配置（SetDeviceModeIpc/GetDeviceModeIpc/HibernateIpc[oneway]/SetDisplaySuspendIpc/IsStandbyIpc/SetForceTimingOutIpc/LockScreenAfterTimingOutIpc/LockScreenAfterTimingOutWithAppidIpc/ShellDumpIpc）、关机回调（RegisterShutdownCallbackIpc 三重载/UnRegisterShutdownCallbackIpc/RegisterAsyncShutdownCallbackIpc/UnRegisterAsyncShutdownCallbackIpc）、策略（SetPowerKeyFilteringStrategyIpc/GetShutdownReasonIpc/SetProxFilteringStrategyIpc/GetPowerConfigIpc/SetPowerConfigIpc）、RunningLockChanged（Register/UnRegisterRunningLockChangedCallbackIpc）、BlockScreenOff（BlockScreenOffIpc/UnblockScreenOffIpc） |
| 数据类型 | 序列化类型：`RunningLockInfo`、`VectorPair`（IDL 中 sequenceable）、`IRemoteObject`（token/remoteObj）；回调 Broker：IPowerStateCallback/ISyncSleepCallback/ISyncHibernateCallback/IPowerModeCallback/IScreenOffPreCallback/ITakeOverShutdownCallback/IAsyncShutdownCallback/ISyncShutdownCallback/IPowerRunninglockCallback/IPowerMgrAsync/ITakeOverSuspendCallback/IUlsrCallback/IRunningLockChangedCallback；`IPowerMgrAsync`（`services/zidl/include/ipower_mgr_async.h`，oneway 异步结果回调通道，用于 ForceSuspendDevice/Hibernate） |
| 获取方式 | 客户端经 samgr 查 SA 3301 取 `sptr<IPowerMgr>` 代理（PowerMgrClient::Connect）；`CreateRunningLockIpc` 用 ipccode 0 且 `MessageOption::TF_IMAGE`；部分交易 oneway（WakeupDeviceAsyncIpc/ForceSuspendDeviceIpc/HibernateIpc/UpdateWorkSourceIpc） |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 电源服务对外的唯一 SA IPC 契约。Proxy 封包 → Stub 分发 → PowerMgrService 实现。所有 PowerMgrClient/ShutdownClient 方法最终经此 IDL 交易落地。oneway 交易受理即返回，结果经 IPowerMgrAsync 回调 |
| 典型调用流程 | PowerMgrClient::GetInstance() → Connect 取 IPowerMgr Proxy → 调用对应 *Ipc 方法 → Stub(power_mgr_stub) OnRemoteRequest → PowerMgrService 实现（权限校验+状态机）→ out 参数或 PowerErrors 返回 |
| 前置条件 | powermgr 服务进程已启动（sa_profile run-on-create=true，SA 3301） |
| 后置状态 | 同 PowerMgrClient 各方法语义 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 由 PowerMgrService 实现侧逐方法校验（见 PowerMgrClient 组规格与约束） |
| 错误码 | PowerErrors（out 参数 `[out] int powerError`） |
| 线程与并发 | IPC 同步交易在 Binder 线程；oneway 不阻塞；服务端各 mutex（shutdownMutex_/suspendMutex_/lockMutex_/stateMutex_/wakeupMutex_/hibernateMutex_）分段保护 |
| 容量与配额 | 见 PowerMgrClient 组 |
| 稳定性等级 | IPC 码冻结：IDL 交易列表与 ipccode 禁删改重排，新增只追加；序列化结构（RunningLockInfo/VectorPair/TakeOverInfo）变更须 Proxy/Stub 两侧同步 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | idl_tool（生成链）、ipc、samgr（SA 注册查询） |
| 下游影响 | 所有 A1/A5 消费方的底层通道；min_hdi_proxy_version 在 sa_profile 声明与 drivers_interface_power 联动 |
| 平级关联 | 13 个回调 Broker 各自的 *_ipc_interface_code.h（回调反向 IPC，由服务端 Proxy 主动调用客户端 Stub） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/inner_api/IPowerMgr.idl` |
| 实现入口 | 服务端：`services/native/src/power_mgr_service.cpp`（PowerMgrService 继承生成的 Stub）；IPC 适配：`services/native/src/power_mgr_service_ipc_adapter.cpp`；异步回调：`services/zidl/src/power_mgr_async_reply.cpp`（IPowerMgrAsync） |
| IPC接口码/协议 | IDL 生成 ipccode（`CreateRunningLockIpc` 为 0，其余自动分配）；回调码见各回调组 |
| 测试参考 | `test/unittest/src/interface_loader_test.cpp`、`test/unittest/src/interface_test`、`test/fuzztest/powermgrservice_fuzzer`、`test/fuzztest/shelldump_fuzzer` |

## @ohos.power NAPI/ArkTS（A5）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | NAPI：`frameworks/napi/power/power_module.cpp`、`frameworks/napi/runninglock/runninglock_module.cpp`（BUILD 目标 `power_napi`）；ArkTS taihe FFI：`frameworks/ets/taihe/power`、`frameworks/ets/taihe/runninglock`；Cangjie FFI：`frameworks/cj/power`、`frameworks/cj/runninglock`；d.ts 本体在跨仓 interface/sdk_c |
| 关键方法 | @ohos.power（`power_module.cpp` 导出）：`shutdownDevice`/`rebootDevice`/`isScreenOn`/`wakeupDevice`/`suspendDevice`（旧式回调 API）、`shutdown`/`reboot`/`isActive`/`wakeup`/`suspend`/`hibernate`/`setPowerMode`/`getPowerMode`/`getPowerConfig`/`setPowerConfig`/`isStandby`/`setScreenOffTime`/`refreshActivity`/`setPowerKeyFilteringStrategy`/`registerShutdownCallback`/`unregisterShutdownCallback`（Promise/回调 API）；@ohos.runningLock（`runninglock_module.cpp` 导出 RunningLock 类）：`create`/`hold`/`unhold`/`isHolding`/`isUsed`/`lock`/`unlock`、`RunningLockType` 枚举（BACKGROUND/PROXIMITY_SCREEN_CONTROL/BACKGROUND_USER_IDLE）；静态属性 `DevicePowerMode`、`PowerKeyFilteringStrategy` |
| 数据类型 | PowerMode/DevicePowerMode（映射 PowerMode 枚举）；RunningLockType（映射 C++ 枚举）；PowerKeyFilteringStrategy |
| 获取方式 | import @ohos.power / @ohos.runningLock（系统应用部分需 systemapi 标注）；底层桥接 PowerMgrClient::GetInstance() 与 RunningLock |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | JS/ArkTS 层电源控制与运行锁。旧式 API（shutdownDevice 等）为回调式，新式（shutdown/reboot 等）为 Promise。RunningLock.create 返回实例后 hold/unhold 控制持锁 |
| 典型调用流程 | import → 调用 NAPI 方法 → power_napi/runninglock_napi 桥接 → PowerMgrClient::GetInstance() → IPC → PowerMgrService |
| 前置条件 | 系统应用 API（reboot/shutdown/hibernate/setPowerMode 等）需系统应用身份与对应权限；公共 API（isScreenOn/RunningLock 部分）面向三方 |
| 后置状态 | 同底层 PowerMgrClient |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | reboot/rebootDevice/shutdownDevice/shutdown：`ohos.permission.REBOOT`；wakeup/suspend/hibernate/setPowerMode/getPowerConfig/setPowerConfig/setScreenOffTime/refreshActivity/setPowerKeyFilteringStrategy：`ohos.permission.POWER_MANAGER`（系统 API）；RunningLock：`ohos.permission.RUNNING_LOCK`；isStandby：`ohos.permission.POWER_OPTIMIZATION`（系统 API） |
| 错误码 | NAPI 层映射 PowerErrors：201（权限）、202（系统 API）、401（参数）、4900101（连接失败）等，见 `frameworks/napi/utils/napi_errors.cpp` |
| 线程与并发 | NAPI 异步任务经 napi_async_work 在工作线程执行 IPC，回调/Promise 在主线程；RunningLock 实例引用由 napi_ref 管理 |
| 容量与配额 | 同底层（detail 上限 128、RefreshActivity 节流 100ms 等） |
| 稳定性等级 | API评审冻结（d.ts 在跨仓 interface/sdk_c，新增/废弃走公共 API 评审与 @since 标注） |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | PowerMgrClient（A1）、napi 框架、taihe_ffi_gen |
| 下游影响 | 三方/系统应用电源控制入口 |
| 平级关联 | Cangjie FFI（`frameworks/cj`）与 ArkTS taihe FFI（`frameworks/ets/taihe`）为同语义不同语言桥 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | NAPI：`frameworks/napi/power/power.h`、`frameworks/napi/runninglock/runninglock_napi.h`；d.ts 跨仓 interface/sdk_c（不展开） |
| 实现入口 | `frameworks/napi/power/power_napi.cpp`、`frameworks/napi/runninglock/runninglock_napi.cpp`；错误码：`frameworks/napi/utils/napi_errors.cpp` |
| IPC接口码/协议 | 经 PowerMgrClient，间接用 IPowerMgr.idl |
| 测试参考 | `test/apitest`（JS API 测试）、`test/unittest/src/power_mode_module_native_test.cpp` |

## ohos-powerManager CLI（A7）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `tools/ohos-powerManager/include/power_cli_command.h`（BUILD 目标 `ohos-powerManager-cli`，`bundle.json` base_group）；入口 `tools/ohos-powerManager/src/main.cpp` |
| 关键方法 | 子命令（COMMAND_TABLE）：`suspend [--reason <type>] [--immediately]` — 灭屏；`wakeup [--reason <type>] [--detail <string>]` — 唤醒（detail 默认 "cli-call"，上限 128）；`set-power-mode --mode <mode>` — 设电源模式；`override-screen-off-time --timeout <ms>` — 覆盖灭屏超时；`restore-screen-off-time` — 恢复灭屏超时；各命令支持 `--help` |
| 数据类型 | 输出 JSON：成功结果含 type/status/data 三字段，失败结果含 type/status/errCode/errMsg/suggestion 字段（见 `power_cli_command.cpp` OutputSuccess/OutputError） |
| 获取方式 | 命令行 `ohos-powerManager <command> [options]`；底层经 PowerMgrClient::GetInstance() |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 开发/调试用电源命令行工具，封装常用 PowerMgrClient 操作并以 JSON 输出便于脚本解析 |
| 典型调用流程 | main → PowerCliCommand(argc,argv) → Execute → ParseArgs → COMMAND_TABLE 分发 → RunAsXxxCommand → PowerMgrClient → JSON 输出 |
| 前置条件 | 受 `power_manager_feature_support_power_cli` 特性门控；调用方需对应权限 |
| 后置状态 | 同底层 PowerMgrClient 各方法 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 同底层各命令对应权限（suspend/wakeup 需 POWER_MANAGER，set-power-mode 需 POWER_MANAGER 等）；受特性门控 |
| 错误码 | PowerErrors 映射为 errCode 字符串（`PowerErrorsToErrCode`）；内部错误用 ERR_FAILURE |
| 线程与并发 | 单进程命令行，同步执行 |
| 容量与配额 | detail 上限 128；mode/reason 经 `power_cli_enum_parser.cpp` 解析 |
| 稳定性等级 | 视工具定（调试工具，可随版本演进） |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | PowerMgrClient（A1）、cJSON |
| 下游影响 | 调试/自动化脚本 |
| 平级关联 | NAPI @ohos.power（同语义 JS 入口） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `tools/ohos-powerManager/include/power_cli_command.h`、`power_cli_enum_parser.h` |
| 实现入口 | `tools/ohos-powerManager/src/power_cli_command.cpp`、`power_cli_enum_parser.cpp`、`main.cpp` |
| IPC接口码/协议 | 经 PowerMgrClient |
| 测试参考 | `tools/ohos-powerManager/tests`（`bundle.json` test 段 cli-test 目标） |

## 配置声明格式（A8）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `sa_profile/3301.json`、`etc/init/powermgr.cfg`、`etc/para/powermgr.para`、`etc/para/powermgr.para.dac`、`bundle.json`（features）、`powermanager.yaml`、`powermanager_POWER_UE.yaml` |
| 关键方法 | sa_profile JSON：声明 SA 3301（process=powermgr、libpath=libpowermgrservice.z.so、run-on-create=true、distributed=false、dump_level=1、min_hdi_proxy_version=["libpower_proxy_1.3.z.so"]）；para：bootevent.powermgr.ready、persist.powermgr.stopservice、persist.dfx.* 、const.power.*（powerkey.down_duration=3000、enable_s4=true、enable_lid_check=false、external_screen_wakeup=false 等）；features：40+ `power_manager_feature_*` 编译期开关；yaml：POWER domain HiSysEvent 事件定义（RUNNINGLOCK/SCREEN/STATE/SCREEN_ON_TIMEOUT/SCREEN_OFF_TIMEOUT/STATE_CORRECTION/INTERFACE_CONSUMING_TIMEOUT/SCREEN_STATE_TRANSIT_FAILED/APP_HOLD_RUNNINGLOCK_TIMEOUT 等） |
| 数据类型 | JSON/cfg/para/yaml |
| 获取方式 | 由 samgr/safwk/init/syspara/hisysevent/编译系统解析 |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | SA 注册声明、服务启动配置、系统参数特性开关、HiSysEvent 事件 schema、编译特性开关——构成模块对外的非代码契约面 |
| 典型调用流程 | 编译期 features 经 config.gni 决定条件编译 → 启动期 init 读 cfg 启动 powermgr 进程 → safwk 读 sa_profile 注册 SA 3301 → 运行期 syspara 读 para 控制行为 → hisysevent 按 yaml 上报 |
| 前置条件 | 配置随部件安装（etc/sa_profile base_group） |
| 后置状态 | 特性开关决定 API 可用性（如 enable_s4 门控 Hibernate/S4 回调、support_power_cli 门控 CLI） |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | para.dac 定义参数读写 DAC；sa_profile 的 SA ID 3301 为固定标识 |
| 错误码 | 无（配置面） |
| 线程与并发 | 配置解析在启动期/编译期 |
| 容量与配额 | 无 |
| 稳定性等级 | sa_profile SA ID 与 libpath 变更需跨 samgr/safwk 同步；para 中 const.* 不可运行期改；features 变更影响编译特性边界 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | samgr、safwk、init、syspara、hisysevent、编译系统 |
| 下游影响 | features 决定 A1/A5/A7 各 API 组可用性；min_hdi_proxy_version 与 drivers_interface_power 联动 |
| 平级关联 | 无 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `sa_profile/3301.json`、`etc/init/powermgr.cfg`、`etc/para/powermgr.para`、`etc/para/powermgr.para.dac` |
| 实现入口 | 解析方：samgr/safwk（sa_profile）、init（cfg/para）、syspara（para）、编译系统（features）、hisysevent（yaml） |
| IPC接口码/协议 | 无 |
| 测试参考 | `test/unittest/src/power_config_parse_test.cpp` |
