/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "system_suspend_controller_native_test.h"

// <gtest/gtest.h> is pulled in by the fixture header above, and gmock must be
// parsed with the real `private` keyword BEFORE the POWERMGR_GTEST macro below
// redefines it — so include gmock here, before the macro block.
#include <gmock/gmock.h>

#ifdef POWERMGR_GTEST
#define private public
#define protected public
#endif

#include "power_log.h"
#include "system_suspend_controller.h"
#include "mock_power_interface.h"

using namespace testing;
using namespace testing::ext;
using namespace OHOS::PowerMgr;
using namespace OHOS;

namespace {
// Reset the shared SystemSuspendController singleton to a clean, screen-on
// (auto-sleep disallowed) state with no cached HDI interface and no pending
// resume flag, so tests do not pollute each other through the DelayedRefSingleton.
static void ResetSuspendControllerState(SystemSuspendController& ctrl)
{
    // allowSleepTask_ = false (screen on / AWAKE): no auto suspend.
    ctrl.DisallowAutoSleep();
    // No pending "power_host lost, rebuild suspend" request.
    ctrl.needResumeSuspend_ = false;
    // Drop any injected mock or cached real interface. Assigning nullptr to the
    // sptr drops the refcount; if it held a MockPowerInterface, gmock verifies
    // expectations at destruction here.
    ctrl.powerInterface_ = nullptr;
}
} // namespace

void SystemSuspendControllerNativeTest::SetUp()
{
    auto& ctrl = SystemSuspendController::GetInstance();
    ResetSuspendControllerState(ctrl);
}

void SystemSuspendControllerNativeTest::TearDown()
{
    auto& ctrl = SystemSuspendController::GetInstance();
    ResetSuspendControllerState(ctrl);
}

namespace {
/**
 * @tc.name: FirstStart_SkipsEvenInSleep
 * @tc.desc: Issue #18 first-start gate. On the first power_host start (not a
 *           restart), needResumeSuspend_ is false, so ResumeSuspendAfterHdiRestart
 *           must skip even when the screen is off (SLEEP) — the suspend loop is
 *           established by the normal screen-off flow, not by this callback.
 *           Real entry: SystemSuspendController::GetInstance().ResumeSuspendAfterHdiRestart()
 *           driven after the public AllowAutoSleep() seam with needResumeSuspend_
 *           left false (simulating first start).
 * @tc.type: FUNC
 * @tc.require: issue1881
 */
HWTEST_F(SystemSuspendControllerNativeTest, FirstStart_SkipsEvenInSleep, TestSize.Level1)
{
    POWER_HILOGI(LABEL_TEST, "FirstStart_SkipsEvenInSleep start");
    auto& ctrl = SystemSuspendController::GetInstance();

    // Screen off / SLEEP, but needResumeSuspend_ stays false (first start).
    ctrl.AllowAutoSleep();
    auto* mock = new NiceMock<MockPowerInterface>();
    ctrl.powerInterface_ = mock;
    EXPECT_CALL(*mock, StartSuspend()).Times(0);

    ctrl.ResumeSuspendAfterHdiRestart();
    POWER_HILOGI(LABEL_TEST, "FirstStart_SkipsEvenInSleep end");
}

/**
 * @tc.name: RestartAndScreenOn_SkipsStartSuspend
 * @tc.desc: Issue #18 early-return branch. When power_host restarted
 *           (needResumeSuspend_ == true) but the screen is on (allowSleepTask_
 *           == false, i.e. DisallowAutoSleep was set by the state machine on
 *           wakeup), ResumeSuspendAfterHdiRestart() must NOT re-issue
 *           StartSuspend() — otherwise the device would be wrongly suspended
 *           while the screen is on.
 *           Real entry: ResumeSuspendAfterHdiRestart() driven after the public
 *           DisallowAutoSleep() seam with needResumeSuspend_ set true.
 * @tc.type: FUNC
 * @tc.require: issue1881
 */
HWTEST_F(SystemSuspendControllerNativeTest, RestartAndScreenOn_SkipsStartSuspend, TestSize.Level1)
{
    POWER_HILOGI(LABEL_TEST, "RestartAndScreenOn_SkipsStartSuspend start");
    auto& ctrl = SystemSuspendController::GetInstance();

    // Screen on: state machine would have called DisallowAutoSleep() on wakeup.
    ctrl.DisallowAutoSleep();
    // power_host was lost and just came back (restart, not first start).
    ctrl.needResumeSuspend_ = true;
    auto* mock = new NiceMock<MockPowerInterface>();
    ctrl.powerInterface_ = mock;
    EXPECT_CALL(*mock, StartSuspend()).Times(0);

    ctrl.ResumeSuspendAfterHdiRestart();
    POWER_HILOGI(LABEL_TEST, "RestartAndScreenOn_SkipsStartSuspend end");
}

/**
 * @tc.name: RestartAndScreenOff_ResumesStartSuspend
 * @tc.desc: Issue #18 resume branch. When power_host restarted
 *           (needResumeSuspend_ == true) and the screen is off (allowSleepTask_
 *           == true, SLEEP), ResumeSuspendAfterHdiRestart() must re-issue
 *           StartSuspend() through Suspend(...,false) to rebuild the suspend
 *           loop in the new power_host — the exact behaviour that was missing
 *           and caused "device never sleeps again".
 *           Real entry: ResumeSuspendAfterHdiRestart() driven after AllowAutoSleep()
 *           + needResumeSuspend_ set true, with the HDI interface injected so the
 *           StartSuspend() HDI call becomes observable.
 *           Covers Suspend(force=false) -> powerInterface->StartSuspend() (the
 *           line previously unreachable until a mock IPowerInterface existed).
 * @tc.type: FUNC
 * @tc.require: issue1881
 */
HWTEST_F(SystemSuspendControllerNativeTest, RestartAndScreenOff_ResumesStartSuspend, TestSize.Level1)
{
    POWER_HILOGI(LABEL_TEST, "RestartAndScreenOff_ResumesStartSuspend start");
    auto& ctrl = SystemSuspendController::GetInstance();

    // Screen off / SLEEP: state machine would have called AllowAutoSleep().
    ctrl.AllowAutoSleep();
    ctrl.needResumeSuspend_ = true;
    auto* mock = new NiceMock<MockPowerInterface>();
    ctrl.powerInterface_ = mock;
    EXPECT_CALL(*mock, StartSuspend()).Times(1).WillOnce(Return(HDF_SUCCESS));

    ctrl.ResumeSuspendAfterHdiRestart();
    Mock::VerifyAndClearExpectations(mock);
    POWER_HILOGI(LABEL_TEST, "RestartAndScreenOff_ResumesStartSuspend end");
}

/**
 * @tc.name: RestartAndScreenOff_NullInterface_NoCrash
 * @tc.desc: Issue #18 resume branch with no HDI interface available (power_host
 *           not yet reachable / IPowerInterface::Get() returns nullptr). The
 *           resume path must call into Suspend(), hit the null-interface guard
 *           and return without crashing and without calling StartSuspend().
 * @tc.type: FUNC
 * @tc.require: issue1881
 */
HWTEST_F(SystemSuspendControllerNativeTest, RestartAndScreenOff_NullInterface_NoCrash, TestSize.Level1)
{
    POWER_HILOGI(LABEL_TEST, "RestartAndScreenOff_NullInterface_NoCrash start");
    auto& ctrl = SystemSuspendController::GetInstance();

    // Screen off, but no interface cached (power_host gone and not yet re-Get-able).
    ctrl.AllowAutoSleep();
    ctrl.needResumeSuspend_ = true;

    ctrl.ResumeSuspendAfterHdiRestart();
    EXPECT_TRUE(ctrl.allowSleepTask_.load());
    POWER_HILOGI(LABEL_TEST, "RestartAndScreenOff_NullInterface_NoCrash end");
}

/**
 * @tc.name: FlagClearedAfterResume_SecondCallSkips
 * @tc.desc: Issue #18 idempotency. needResumeSuspend_ is consumed (exchanged to
 *           false) on the first ResumeSuspendAfterHdiRestart() that actually
 *           resumes, so a second call without a new power_host-loss event must
 *           skip — no double StartSuspend(). This guards the regression risk
 *           that a non-restart SERVIE_STATUS_START could double-issue suspend.
 * @tc.type: FUNC
 * @tc.require: issue1881
 */
HWTEST_F(SystemSuspendControllerNativeTest, FlagClearedAfterResume_SecondCallSkips, TestSize.Level1)
{
    POWER_HILOGI(LABEL_TEST, "FlagClearedAfterResume_SecondCallSkips start");
    auto& ctrl = SystemSuspendController::GetInstance();

    ctrl.AllowAutoSleep();
    ctrl.needResumeSuspend_ = true;
    auto* mock = new NiceMock<MockPowerInterface>();
    ctrl.powerInterface_ = mock;
    EXPECT_CALL(*mock, StartSuspend()).Times(1).WillOnce(Return(HDF_SUCCESS));

    ctrl.ResumeSuspendAfterHdiRestart();
    // Flag consumed by the first call; second call must be a no-op.
    EXPECT_FALSE(ctrl.needResumeSuspend_.load());
    ctrl.ResumeSuspendAfterHdiRestart();

    Mock::VerifyAndClearExpectations(mock);
    POWER_HILOGI(LABEL_TEST, "FlagClearedAfterResume_SecondCallSkips end");
}

/**
 * @tc.name: AllowDisallowSeam_DrivesEarlyReturn
 * @tc.desc: Verifies the public AllowAutoSleep()/DisallowAutoSleep() seam that
 *           ResumeSuspendAfterHdiRestart() gates on actually flips
 *           allowSleepTask_ — call AllowAutoSleep then DisallowAutoSleep, then
 *           ResumeSuspendAfterHdiRestart must take the early-return (StartSuspend
 *           not called) even though needResumeSuspend_ is true. This anchors the
 *           seam drivability that the row-level mapping relies on.
 * @tc.type: FUNC
 * @tc.require: issue1881
 */
HWTEST_F(SystemSuspendControllerNativeTest, AllowDisallowSeam_DrivesEarlyReturn, TestSize.Level1)
{
    POWER_HILOGI(LABEL_TEST, "AllowDisallowSeam_DrivesEarlyReturn start");
    auto& ctrl = SystemSuspendController::GetInstance();

    ctrl.AllowAutoSleep();
    // Flip back to screen-on after allowing: the latest setter wins.
    ctrl.DisallowAutoSleep();
    ctrl.needResumeSuspend_ = true;
    auto* mock = new NiceMock<MockPowerInterface>();
    ctrl.powerInterface_ = mock;
    EXPECT_CALL(*mock, StartSuspend()).Times(0);

    ctrl.ResumeSuspendAfterHdiRestart();
    POWER_HILOGI(LABEL_TEST, "AllowDisallowSeam_DrivesEarlyReturn end");
}

/**
 * @tc.name: ResetHandle_MarksNeedResumeSuspend
 * @tc.desc: devmgr/ServiceManager death is equivalent to power_host death (it
 *           takes power_host down with it). ResetHandle() — called by
 *           PowerMgrService on DEVICE_SERVICE_MANAGER removal — must set
 *           needResumeSuspend_ so that when power_host comes back (after devmgr
 *           restart re-registers the listener) the resume is not missed.
 *           Real entry: SystemSuspendController::GetInstance().ResetHandle().
 * @tc.type: FUNC
 * @tc.require: issue1881
 */
HWTEST_F(SystemSuspendControllerNativeTest, ResetHandle_MarksNeedResumeSuspend, TestSize.Level1)
{
    POWER_HILOGI(LABEL_TEST, "ResetHandle_MarksNeedResumeSuspend start");
    auto& ctrl = SystemSuspendController::GetInstance();

    ctrl.needResumeSuspend_ = false;
    ctrl.ResetHandle();
    EXPECT_TRUE(ctrl.needResumeSuspend_.load());
    POWER_HILOGI(LABEL_TEST, "ResetHandle_MarksNeedResumeSuspend end");
}
} // namespace
