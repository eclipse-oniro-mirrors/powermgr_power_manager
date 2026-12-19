/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef SYSTEM_SUSPEND_CONTROLLER_NATIVE_TEST_H
#define SYSTEM_SUSPEND_CONTROLLER_NATIVE_TEST_H

#include <gtest/gtest.h>

namespace OHOS {
namespace PowerMgr {
// Fixture for SystemSuspendController (the HDI-facing suspend dispatcher in
// services/native/src/actions/default). Drives the real public entry
// ResumeSuspendAfterHdiRestart() (added for issue #18: power_host death/restart
// must rebuild the suspend loop) with an injected MockPowerInterface so HDI calls
// (StartSuspend/...) become observable. allowSleepTask_ is driven through the
// public AllowAutoSleep()/DisallowAutoSleep() seam; needResumeSuspend_ and
// powerInterface_ are injected through the POWERMGR_GTEST private-access seam.
class SystemSuspendControllerNativeTest : public testing::Test {
public:
    static void SetUpTestCase() {}
    static void TearDownTestCase() {}
    void SetUp();
    void TearDown();
};
} // namespace PowerMgr
} // namespace OHOS

#endif // SYSTEM_SUSPEND_CONTROLLER_NATIVE_TEST_H
