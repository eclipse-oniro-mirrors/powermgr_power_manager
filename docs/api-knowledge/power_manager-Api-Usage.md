# power_manager API场景用法

面向SDD需求开发的场景知识：**需求场景 → API组合 → 用法骨架 → 约束检查点**。每节回答"要做X需求，用哪些API、怎么组合、坑在哪"。场景选取标准：SDD需求开发中反复出现的调用模式（电源状态控制、运行锁持有、关机回调接入、状态订阅、NAPI 桥接）。

> 源码基线：`653de43f392cea924799701c1dee4320c11cf37e`。单API契约见 [API实体知识](power_manager-Api.md)；新增API规范见 [api-conventions.md](api-conventions.md)。

## 场景：作为系统服务控制电源状态（灭屏/唤醒/休眠）

| 子维度 | 内容 |
|---|---|
| 需求描述 | 系统服务需主动灭屏、唤醒或触发休眠（如超时灭屏、来电唤醒、模式切换）。SDD 设计时先确定三件事：调用方身份（须系统应用）、所需权限、同步/异步边界（SuspendDevice/WakeupDevice 同步返回结果；ForceSuspendDevice/Hibernate 为 oneway，结果经回调） |
| 涉及API | PowerMgrClient.SuspendDevice / WakeupDevice / WakeupDeviceAsync / Hibernate / ForceSuspendDevice / SetSuspendTag / GetState / IsScreenOn（见 [power_manager-Api.md](power_manager-Api.md) PowerMgrClient 节） |
| 用法骨架 | 见下方代码块 |
| 约束检查点 | 权限：SuspendDevice/WakeupDevice/Hibernate 需系统应用+`ohos.permission.POWER_MANAGER`（API19+）；异步方法（ForceSuspendDevice/Hibernate/WakeupDeviceAsync）受理返回≠执行完成，须配合 IPowerMgrAsync 或 IPowerStateCallback 感知结果；reason 取值须在 SuspendDeviceType/WakeupDeviceType 枚举内；detail 上限 128 字符；RefreshActivity 受 100ms 节流且需亮屏态 |
| 常见错误 | 误用 ForceSuspendDevice 后立即查 GetState 期望 SLEEP → 根因：oneway 未完成 → 正确做法：注册 IPowerStateCallback 等 OnPowerStateChanged(SLEEP)；非系统应用调 SuspendDevice → 表现 ERR_SYSTEM_API_DENIED(202) → 根因：未持系统身份 |

```cpp
#include "power_mgr_client.h"
using namespace OHOS::PowerMgr;

auto& client = PowerMgrClient::GetInstance();
// 同步灭屏（系统应用 + ohos.permission.POWER_MANAGER）
PowerErrors ret = client.SuspendDevice(SuspendDeviceType::SUSPEND_DEVICE_REASON_TIMEOUT, false);
if (ret != PowerErrors::ERR_OK) { /* 处理错误码，见 power_errors.h */ }

// 唤醒（同步）
ret = client.WakeupDevice(WakeupDeviceType::WAKEUP_DEVICE_APPLICATION, "incoming call");

// 异步唤醒（受理即返回，不等待）
client.WakeupDeviceAsync(WakeupDeviceType::WAKEUP_DEVICE_APPLICATION, "push notify");

// 状态查询
PowerState state = client.GetState();
bool on = client.IsScreenOn();
```

## 场景：持有运行锁保持亮屏或 CPU 运行

| 子维度 | 内容 |
|---|---|
| 需求描述 | 业务（如播放、导航、图传）需阻止系统灭屏或休眠。SDD 设计时先确定：锁类型（SCREEN/BACKGROUND/COORDINATION 等）、是否定时、是否多屏 |
| 涉及API | PowerMgrClient.CreateRunningLock / IsRunningLockTypeSupported / RunningLock.Lock / UnLock / IsUsed（见 [power_manager-Api.md](power_manager-Api.md) RunningLock 节） |
| 用法骨架 | 见下方代码块 |
| 约束检查点 | 权限：`ohos.permission.RUNNING_LOCK`；name 上限 256（MAX_NAME_LEN）；Lock(-1)/Lock(0) 为持久锁须显式 UnLock；Lock(n>0) 定时锁到点自动释放；BACKGROUND_USER_IDLE 不能阻止强睡且需监听 usual.event.ENTER_FORCE_SLEEP 后释放；多屏变体需 `POWER_MANAGER_LOCK_SUPPORT_MULTI_SCREEN`；服务死亡后客户端自动 RecoverRunningLocks 重建锁，但定时锁超时可能丢失 |
| 常见错误 | Lock() 后忘记 UnLock 导致长期不灭屏 → 正确做法：业务结束或异常路径必调 UnLock；用 BACKGROUND_USER_IDLE 期望阻止强睡 → 根因：该类型设计上不能阻止强睡 → 正确做法：改用 BACKGROUND 或监听强睡事件后释放 |

```cpp
#include "power_mgr_client.h"
using namespace OHOS::PowerMgr;

auto& client = PowerMgrClient::GetInstance();
// 先确认类型受支持（系统应用 + RUNNING_LOCK）
if (!client.IsRunningLockTypeSupported(RunningLockType::RUNNINGLOCK_SCREEN)) { return; }

// 创建并持锁（持久锁）
auto lock = client.CreateRunningLock("player_screen_on", RunningLockType::RUNNINGLOCK_SCREEN);
if (lock == nullptr) { return; }
lock->Lock();            // 持久锁，需 UnLock 释放
// 或定时锁：lock->Lock(60000);  // 60s 后自动释放

// 业务期间保持 ...
bool holding = lock->IsUsed();

// 释放（一次 UnLock 释放全部 Lock 调用）
lock->UnLock();
// 析构时自动 ReleaseRunningLockIpc
```

## 场景：注册关机/重启回调做关机前持久化与接管

| 子维度 | 内容 |
|---|---|
| 需求描述 | 关键系统服务需在关机/重启/休眠前做持久化，或按需接管（中断）关机流程。SDD 设计时先确定：回调类型（TakeOver 可中断 / Async 限时异步 / Sync 阻塞同步）、优先级、是否区分 reboot |
| 涉及API | ShutdownClient.RegisterShutdownCallback（三重载）/ UnRegisterShutdownCallback；ITakeOverShutdownCallback / IAsyncShutdownCallback / ISyncShutdownCallback（见 [power_manager-Api.md](power_manager-Api.md) ShutdownClient 节） |
| 用法骨架 | 见下方代码块 |
| 约束检查点 | 权限：三类回调经 ShutdownClient 注册需系统应用（IsSystem）；异步回调经 PowerMgrClient::RegisterAsyncShutdownCallback 路径额外需 `ohos.permission.REBOOT`；优先级普通消费方用 LOW/DEFAULT/HIGH，HIGHEST/LOWEST 系统内部保留；Async 回调最长 30s，超时强关；TakeOver 返回 true 中断关机（慎重，会影响 init 关机时序）；回调按优先级 HIGHEST→LOWEST 触发；OnAsyncShutdownOrReboot/OnSyncShutdownOrReboot 用 isReboot 区分关机与重启 |
| 常见错误 | TakeOver 无条件返回 true 导致无法关机 → 正确做法：仅在确需中断时返回 true，否则 false 放行；Async 回调内做超时操作被强杀 → 根因：超 30s 强关 → 正确做法：异步持久化或拆分；回调对象生命周期短于注册期 → 表现空回调/崩溃 → 正确做法：保持 sptr 存活至 UnRegister |

```cpp
#include "shutdown/shutdown_client.h"
#include "shutdown/itakeover_shutdown_callback.h"
using namespace OHOS::PowerMgr;

// 接管回调：可中断关机（如低电量弹窗）
class MyTakeOver : public IRemoteStub<ITakeOverShutdownCallback> {
    bool OnTakeOverShutdown(const TakeOverInfo& info) override {
        if (needInterrupt_) { return true; }   // 中断关机
        return false;                          // 放行
    }
    bool OnTakeOverHibernate(const TakeOverInfo& info) override { return false; }
    /* OnRemoteRequest 分发 CMD_ON_TAKEOVER_SHUTDOWN */
};
sptr<MyTakeOver> takeOver = sptr<MyTakeOver>::MakeSptr();
ShutdownClient::GetInstance().RegisterShutdownCallback(takeOver, ShutdownPriority::HIGH);

// 同步回调：关机前阻塞持久化
class MySync : public IRemoteStub<ISyncShutdownCallback> {
    void OnSyncShutdown() override { /* 同步持久化 */ }
    void OnSyncShutdownOrReboot(bool isReboot) override { /* 区分重启 */ }
};
ShutdownClient::GetInstance().RegisterShutdownCallback(sptr<MySync>::MakeSptr(), ShutdownPriority::DEFAULT);

// 注销（退出时）
ShutdownClient::GetInstance().UnRegisterShutdownCallback(takeOver);
```

## 场景：订阅电源状态变更与灭屏前置通知

| 子维度 | 内容 |
|---|---|
| 需求描述 | 消费方需感知电源状态迁移（亮屏/灭屏/深睡）或在灭屏前按剩余时间提前准备。SDD 设计时先确定：同步还是异步通知、是否需要灭屏前置提前量 |
| 涉及API | PowerMgrClient.RegisterPowerStateCallback / UnRegisterPowerStateCallback（isSync）；RegisterScreenStateCallback（remainTime）；IPowerStateCallback / IScreenOffPreCallback（见 [power_manager-Api.md](power_manager-Api.md) IPowerStateCallback、IScreenOffPreCallback 节） |
| 用法骨架 | 见下方代码块 |
| 约束检查点 | 权限：注册需 `ohos.permission.POWER_MANAGER`；isSync=true 走 OnPowerStateChanged（阻塞状态机），false 走 OnAsyncPowerStateChanged（不阻塞）；IScreenOffPreCallback 的 OnScreenStateChanged 在灭屏前按 remainTime 提前触发（早于 IPowerStateCallback 的状态变更）；回调对象须存活至 UnRegister；服务死亡后注册可能丢失（客户端有 RecoverRunningLocks 但回调恢复待核实） |
| 常见错误 | 同步回调内做耗时操作阻塞状态机 → 正确做法：耗时逻辑用异步回调或转移出回调；ScreenOffPre 注册后未注销导致泄漏 → 正确做法：退出时 UnRegisterScreenStateCallback |

```cpp
#include "power_mgr_client.h"
#include "ipower_state_callback.h"
#include "iscreen_off_pre_callback.h"
using namespace OHOS::PowerMgr;

class MyStateCb : public IRemoteStub<IPowerStateCallback> {
    void OnPowerStateChanged(PowerState state) override {
        // 同步通知：state 迁移（阻塞，勿耗时）
    }
    void OnAsyncPowerStateChanged(PowerState state) override {
        // 异步通知：可做较重处理
    }
    /* OnRemoteRequest 分发 POWER_STATE_CHANGED/ASYNC_POWER_STATE_CHANGED */
};
sptr<MyStateCb> stateCb = sptr<MyStateCb>::MakeSptr();
PowerMgrClient::GetInstance().RegisterPowerStateCallback(stateCb, true);  // 同步

// 灭屏前 5s 提前通知
class MyPreCb : public IRemoteStub<IScreenOffPreCallback> {
    void OnScreenStateChanged(uint32_t state) override { /* 灭屏前准备 */ }
};
PowerMgrClient::GetInstance().RegisterScreenStateCallback(5000, sptr<MyPreCb>::MakeSptr());

// 注销
PowerMgrClient::GetInstance().UnRegisterPowerStateCallback(stateCb);
```

## 场景：作为系统应用经 NAPI 控制电源与运行锁

| 子维度 | 内容 |
|---|---|
| 需求描述 | 系统应用（如设置、电话）经 JS/ArkTS 控制电源状态或持有运行锁。SDD 设计时先确定：API 开放级别（系统 API vs 公共 API）、Promise 还是回调、对应权限声明 |
| 涉及API | @ohos.power（shutdown/reboot/wakeup/suspend/hibernate/setPowerMode/getPowerMode/isScreenOn/refreshActivity/setScreenOffTime/setPowerKeyFilteringStrategy/registerShutdownCallback 等）；@ohos.runningLock（create/hold/unhold/isHolding）；见 [power_manager-Api.md](power_manager-Api.md) @ohos.power NAPI/ArkTS 节 |
| 用法骨架 | 见下方代码块 |
| 约束检查点 | 权限：reboot/shutdown 需 `ohos.permission.REBOOT`；wakeup/suspend/hibernate/setPowerMode/refreshActivity 等需 `ohos.permission.POWER_MANAGER`（系统 API）；RunningLock.hold 需 `ohos.permission.RUNNING_LOCK`；系统 API 须在系统应用中调用（非系统应用得 202）；错误码 401 为参数校验失败、201 为权限拒绝、4900101 为服务连接失败；RunningLock 实例须 unhold 释放 |
| 常见错误 | 三方应用调 reboot → 202（系统 API 拒绝）；hold 后页面销毁未 unhold → 锁泄漏 → 正确做法：在 aboutToDisappear/unload 时 unhold；Promise 未 catch 导致 4900101 静默 → 正确做法：catch 并提示 |

```js
import power from '@ohos.power';
import runningLock from '@ohos.runningLock';

// 系统应用：唤醒（Promise）
power.wakeup(power.WakeupDeviceType.APP, 'incoming call')
  .then(() => { /* 成功 */ })
  .catch((err) => { /* err.code: 201/202/401/4900101 */ });

// 设置电源模式（系统 API + POWER_MANAGER）
power.setPowerMode(power.DevicePowerMode.MODE_POWER_SAVE);

// 查询亮屏（公共 API）
power.isScreenOn().then((on) => { /* on: boolean */ });

// 运行锁（需 RUNNING_LOCK）
const lock = runningLock.create('bg_task', runningLock.RunningLockType.BACKGROUND);
lock.hold(60000);   // 持有 60s
lock.unhold();      // 释放
```
