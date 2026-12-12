# power_manager API设计与变更约束

新增或修改本模块API前必读。本页是**API层面的模块铁律**；docs/knowledge/ 存在（含 architecture/business-context/coding-standards/glossary/Entity/Technology）；通用编码约束参考 `docs/knowledge/coding-standards.md` 与 `AGENTS.md`，不重复。

> 源码基线：`653de43f392cea924799701c1dee4320c11cf37e`。本页规则从当前代码/构建配置核实得出；社区通用规范仅在与本仓实际一致时引用。

## 命名与风格

- 接口命名：C++ 接口类前缀 `I`（IPowerStateCallback、ISyncSleepCallback、ITakeOverShutdownCallback 等）；客户端类无前缀（PowerMgrClient、RunningLock、ShutdownClient）；回调方法以 `On` 开头（OnPowerStateChanged、OnSyncSleep、OnTakeOverShutdown）；Broker descriptor 统一 `ohos.powermgr.IXxx`（见各 `DECLARE_INTERFACE_DESCRIPTOR`）。
- 文件命名：头文件按接口族命名（`ipower_state_callback.h`、`ishutdown_client.h`）；子域按目录划分（`shutdown`、`suspend`、`hibernate`、`ulsr`）；IPC 码头文件统一 `*_ipc_interface_code.h`；枚举码命名 `<Domain>InterfaceCode`。
- 头文件放置规则：对外接口一律置于 `interfaces/inner_api/native/include`（含子目录），`bundle.json` inner_kits 的 header_base 指向此目录；内部实现置于 `services/native`、`frameworks/native`、`services/zidl`。`itake_over_shutdown_callback.h` 为 `itakeover_shutdown_callback.h` 的兼容别名头，新代码不应再依赖别名。
- IPC 码枚举追加规则：新增接口码只在枚举末尾追加新值，禁止重排、删除、改值、占用既有值；回调码枚举同此（见各 `*_ipc_interface_code.h`）。
- IDL 交易命名：`<Action>Ipc` 后缀（CreateRunningLockIpc、SuspendDeviceIpc）；oneway 交易在 IDL 标注 `[oneway]`；`[out]` 参数用于返回 PowerErrors 与结果。

## 错误码

- 错误码定义头文件：`interfaces/inner_api/native/include/power_errors.h`（`enum class PowerErrors : int32_t`），消息表 `GetErrorMessage` 同文件。
- 取值范围与含义：`ERR_OK=0`、`ERR_FAILURE=1`（通用失败）、`ERR_PERMISSION_DENIED=201`（权限拒绝）、`ERR_SYSTEM_API_DENIED=202`（非系统应用）、`ERR_ENTERPRISE_POLICIES_DENIED=203`（企业策略拒绝）、`ERR_PARAM_INVALID=401`（基本类型校验：null/undefined/类型不符）、`ERR_USER_PARAM_INVALID=4900400`（取值范围/合法值校验）、`ERR_CONNECTION_FAIL=4900101`（服务连接失败）、`ERR_FREQUENT_FUNCTION_CALL=4900201`（频繁调用，如 RefreshActivity 节流）、`ERR_POWER_MODE_TRANSIT_FAILED=4900301`（模式切换失败）、`ERR_SKIP_FUNCTION_CALL=4900401`（跳过执行）、`ERR_READ_OPERATION_FAILED=4900501`（读操作失败，如 GetPowerConfig）、`ERR_WRITE_OPERATION_FAILED=4900601`（写操作失败，如 SetPowerConfig）、`ERR_SCREEN_OFF_BLOCKED=4900701`（灭屏被阻塞器拦截）、`ERR_CAPABILITY_NOT_SUPPORTED=801`（能力不支持，如屏幕解耦态下 RefreshActivity）。
- 新增错误码规则：在 `power_errors.h` 枚举追加并同步 `GetErrorMessage` 消息表；值域遵循既有分段（公共错误码 201/202/203/401/801 为框架复用，490xxxx 为模块私有）；不复用既有码；区分 `ERR_PARAM_INVALID`(401，类型校验) 与 `ERR_USER_PARAM_INVALID`(4900400，值域校验)。
- CLI 错误码映射：`tools/ohos-powerManager/src/power_cli_command.cpp` 的 `PowerErrorsToErrCode` 将 PowerErrors 映射为字符串 errCode 输出，新增错误码须同步此映射与 `PowerErrorsToString`/`GetSuggestion`。

## 权限与安全

- 权限清单（核实自 `services/native/src/power_mgr_service.cpp`）：
  - `ohos.permission.REBOOT`：RebootDevice/ForceRebootDevice/RebootDeviceForDeprecated/ShutDownDevice/RegisterAsyncShutdownCallback/UnRegisterAsyncShutdownCallback。
  - `ohos.permission.RUNNING_LOCK`：CreateRunningLock/ReleaseRunningLock/Lock/UnLock/ProxyRunningLock(s)/ResetRunningLocks/QueryRunningLockLists/IsRunningLockEnabled（IsRunningLockTypeSupported 额外需系统应用）。
  - `ohos.permission.POWER_MANAGER`：SuspendDevice/WakeupDevice/Hibernate/SetDeviceMode/GetDeviceMode/OverrideScreenOffTime/RestoreScreenOffTime/SetForceTimingOut/LockScreenAfterTimingOut/SetPowerKeyFilteringStrategy 及各类回调注册（PowerState/SyncSleep/SuspendTakeover/PowerMode/RunningLockCallback）。
  - `ohos.permission.POWER_CONFIG`：GetPowerConfig/SetPowerConfig。
  - `ohos.permission.REFRESH_USER_ACTION`：RefreshActivity（另需系统应用 `Permission::IsSystem()`）。
  - `ohos.permission.POWER_OPTIMIZATION`：IsStandby。
  - `ohos.permission.TIMEOUT_SCREENOFF_DISABLE_LOCK`：LockScreenAfterTimingOutWithAppid。
- 系统应用边界：多数写操作与查询（ShutDownDevice/RebootDevice/Hibernate/SuspendDevice/WakeupDevice/OverrideScreenOffTime/SetPowerKeyFilteringStrategy/SetProxFilteringStrategy/GetShutdownReason 等）需 `Permission::IsSystem()`，不满足返回 `ERR_SYSTEM_API_DENIED=202`；NAPI 侧对应 systemapi 标注。
- IPC 入口校验：服务端 `Permission::IsPermissionGranted` 经 AccessTokenKit 校验（`utils/permission/src/permission.cpp`），`Permission::IsSystem` 经 `TokenIdKit::IsSystemAppByFullTokenID`；API19+ 权限要求以 `version >= API19` 分支渐进引入（如 SuspendDevice/WakeupDevice/Hibernate/OverrideScreenOffTime）。
- 敏感信息约束：`GetShutdownReason` 取 `persist.dfx.shutdown_reason`（最大 96 字节）；日志中 pid/uid 以 `%{public}d` 输出，reason 视情 `%{public}s`；dump 经 `PowerMgrDumper` 控制输出。

## 兼容性与版本

- **IPC与序列化**：`interfaces/inner_api/IPowerMgr.idl` 交易列表与 ipccode 禁止删除/重排/改值，新增只追加（`CreateRunningLockIpc` 为 ipccode 0，其余 idl_tool 自动分配）；`[oneway]` 标注的交易不可改为同步（会破坏时序契约）；序列化结构 `RunningLockInfo`、`VectorPair`、`TakeOverInfo`（Parcelable，`running_lock_info.h`/`takeover_info.h`）字段变更须 Proxy/Stub 两侧同步且向前兼容；13 个回调 `*_ipc_interface_code.h` 枚举（含 `parallel_shutdown_callback_ipc_interface_code.h`）同样冻结。
- **枚举与ID**：`RunningLockType`、`WakeupDeviceType`、`SuspendDeviceType`、`UserActivityType`、`StateChangeReason`、`PowerState`、`DisplayState`、`PowerMode`、`ShutdownPriority`/`SleepPriority`/`HibernateCallbackPriority`/`UlsrPriority`/`TakeOverSuspendPriority` 等枚举值已发布，新增只追加不复用既有值；`RunningLockType` 与 `WakeupDeviceType`/`SuspendDeviceType`/`UserActivityType` 注释明示 "must sync with A_PMS"，变更须保持与 Android PowerManager 同源语义对齐；SA ID 3301 为固定标识（`sa_profile/3301.json`），不可变更。
- **HDI版本化**：本仓不直接定义 HDI IDL，但 `sa_profile/3301.json` 的 `min_hdi_proxy_version`（当前 `libpower_proxy_1.3.z.so`）与 `drivers_interface_power` 的 proxy 版本联动，升级 HDI 须同步此声明。
- **NDK/公共API**：@ohos.power / @ohos.runningLock 的 d.ts 在跨仓 interface/sdk_c（跨仓，不展开），新增对外 API 须跨仓同步 d.ts 并走系统 API 评审；`@since` 标注版本、废弃走 `@deprecated` + 替代说明；系统 API 与公共 API 边界以 systemapi 标注区分。

## syscap与产品适配

- syscap 声明：`bundle.json` component.syscap 为 `SystemCapability.PowerManager.PowerManager.Core`；新增 API 须评估是否需新增 syscap 子项。
- adapted_system_type：仅 `standard`（不支持 mini/small）。
- 特性开关：`bundle.json` component.features 声明 40+ `power_manager_feature_*` 编译期开关，经 `powermgr.gni`/config.gni 引用，门控 API 可用性：
  - `power_manager_feature_enable_s4`（参数 `const.power.enable_s4`）：门控 Hibernate/S4 与 ISyncHibernateCallback。
  - `power_manager_feature_surport_takeover_suspend`（`POWER_MANAGER_TAKEOVER_SUSPEND`）：门控 RegisterSuspendTakeoverCallback。
  - `power_manager_feature_enable_ulsr_plugin`：门控 IUlsrCallback。
  - `power_manager_feature_support_power_cli`：门控 ohos-powerManager CLI。
  - `power_manager_feature_runninglock`：门控运行锁整体。
  - `power_manager_feature_lock_screen_support_multi_screen`（`POWER_MANAGER_LOCK_SUPPORT_MULTI_SCREEN`）：门控多屏 CreateRunningLock 变体。
  - `power_manager_feature_enable_screen_decoupling`（`POWER_MANAGER_ENABLE_SCREEN_DECOUPLING`）：开启后 RefreshActivity 返回 `ERR_CAPABILITY_NOT_SUPPORTED`。
  - `power_manager_feature_enable_monitor_running_lock_change`：门控 IRunningLockChangedCallback。
  - 新增 API 若依赖特性开关，须在 features 声明并在 Api.md/conventions 注明门控关系。
- 系统参数：`etc/para/powermgr.para` 的 `const.*` 为编译期常量（不可运行期改），`persist.*` 为持久化参数；`powermgr.para.dac` 定义读写权限。

## DFX要求

- HiSysEvent：事件定义在 `powermanager.yaml`（STATISTIC/FAULT/BEHAVIOR）与 `powermanager_POWER_UE.yaml`（POWER domain，UE 事件）；新增 API 的错误/耗时路径须按需上报，主要事件：`SCREEN_ON_TIMEOUT`(FAULT)、`SCREEN_OFF_TIMEOUT`(FAULT)、`STATE_CORRECTION`(FAULT)、`INTERFACE_CONSUMING_TIMEOUT`(BEHAVIOR，含 InterfaceTimeoutType)、`SCREEN_STATE_TRANSIT_FAILED`(FAULT)、`APP_HOLD_RUNNINGLOCK_TIMEOUT`(BEHAVIOR)、`RUNNINGLOCK`(STATISTIC)、`SCREEN`(STATISTIC)、`STATE`(STATISTIC)。
- HiLog：服务端 log domainid `0xD002902`、tag `PowerSvc`（`interfaces/inner_api/BUILD.gn` idl_gen_interface 声明）；各特性有专用 FEATURE_* 标签（FEATURE_SHUTDOWN/FEATURE_SUSPEND/FEATURE_WAKEUP/FEATURE_RUNNING_LOCK/FEATURE_ACTIVITY/FEATURE_INPUT/FEATURE_POWER_STATE 等）。
- HiCollie：`powermgr_client`/`powermgr_stub` 依赖 `hicollie:libhicollie`（见 `interfaces/inner_api/BUILD.gn` external_deps），用于 IPC 卡顿检测。
- dump 支持：`PowerMgrService::Dump` 经 `PowerMgrDumper` 输出（sa_profile dump_level=1）；`ShellDumpIpc` IDL 交易支持 IPC 远程 dump。
- 安全编译：inner_api 目标启用 `cfi`/`cfi_cross_dso`/`branch_protector_ret=pac_ret`/`branch_protector_frt=bti`；`powermgr_client` 使用 `version_script = "libpowermgr_client.map"` 控制对外符号边界。

## 变更检查清单

### 新增API

- [ ] 头文件置于 `interfaces/inner_api/native/include`（或对应子目录），已加入 `bundle.json` inner_kits header_files
- [ ] IPC 方法在 `interfaces/inner_api/IPowerMgr.idl` 追加交易（末尾追加，标注 oneway/out）；若新增回调，追加对应 `*_ipc_interface_code.h` 枚举值
- [ ] 错误码已在 `interfaces/inner_api/native/include/power_errors.h` 追加并同步 `GetErrorMessage`；CLI 映射同步
- [ ] 权限（`ohos.permission.*`）/系统应用身份已在 `services/native/src/power_mgr_service.cpp` 实现侧校验
- [ ] 特性开关（如需）已在 `bundle.json` features 声明并在 GNI 引用
- [ ] 序列化结构变更已同步 Proxy/Stub 两侧（`services/zidl`）
- [ ] 单测/fuzz 已新增（`test/unittest/src`、`test/fuzztest`，命名 `<feature>_fuzzer`）
- [ ] [api-inventory.md](api-inventory.md) 与 [power_manager-Api.md](power_manager-Api.md) 已同步新条目
- [ ] 跨仓同步点已处理：枚举与 A_PMS 语义对齐、d.ts 跨仓 interface/sdk_c、min_hdi_proxy_version

### 修改API

- [ ] 签名/语义/返回值变化的影响域已核对（PowerMgrClient/ShutdownClient/NAPI 各消费方）
- [ ] 兼容性评估完成（IPC 码/序列化结构/枚举值不可删改重排；oneway 不可改同步）
- [ ] 序列化/协议变更的两侧（Proxy/Stub，`services/zidl`）已同步
- [ ] 权限/错误码/特性门控变更已同步 [api-conventions.md](api-conventions.md) 与相关 [power_manager-Api.md](power_manager-Api.md) 条目
- [ ] 相关知识条目已更新到新语义

### 删除/废弃API

- [ ] 消费方已确认（无消费或已迁移）；`@deprecated` 标注与替代说明已给出
- [ ] IPC 码/IDL 交易/枚举值不可直接删除——改为废弃保留，避免破坏二进制兼容
- [ ] [api-inventory.md](api-inventory.md) 稳定性边界声明未违反（IPC码冻结、innerapi 演进约束）
