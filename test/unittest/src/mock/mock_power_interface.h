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

#ifndef POWER_MOCK_POWER_INTERFACE_H
#define POWER_MOCK_POWER_INTERFACE_H

#include <gmock/gmock.h>
#include <string>

#include "v1_3/ipower_interface.h"

namespace OHOS {
namespace PowerMgr {
// Mock of HDI V1_3::IPowerInterface used to make SystemSuspendController's HDI
// calls (StartSuspend/StopSuspend/...) observable in unit tests.
// It implements every pure virtual declared by V1_2::IPowerInterface and the
// V1_3 extension so it can be assigned to SystemSuspendController::powerInterface_
// (a sptr<V1_3::IPowerInterface>) via the POWERMGR_GTEST private-access seam.
class MockPowerInterface : public OHOS::HDI::Power::V1_3::IPowerInterface {
public:
    MockPowerInterface() = default;
    virtual ~MockPowerInterface() = default;

    // --- V1_2::IPowerInterface pure virtuals ---
    MOCK_METHOD(int32_t, RegisterCallback,
        (const sptr<OHOS::HDI::Power::V1_2::IPowerHdiCallback>& ipowerHdiCallback), (override));
    MOCK_METHOD(int32_t, StartSuspend, (), (override));
    MOCK_METHOD(int32_t, StopSuspend, (), (override));
    MOCK_METHOD(int32_t, ForceSuspend, (), (override));
    MOCK_METHOD(int32_t, SuspendBlock, (const std::string& name), (override));
    MOCK_METHOD(int32_t, SuspendUnblock, (const std::string& name), (override));
    MOCK_METHOD(int32_t, PowerDump, (std::string& info), (override));
    MOCK_METHOD(int32_t, HoldRunningLock,
        (const OHOS::HDI::Power::V1_2::RunningLockInfo& info), (override));
    MOCK_METHOD(int32_t, UnholdRunningLock,
        (const OHOS::HDI::Power::V1_2::RunningLockInfo& info), (override));
    MOCK_METHOD(int32_t, GetWakeupReason, (std::string& reason), (override));
    MOCK_METHOD(int32_t, HoldRunningLockExt,
        (const OHOS::HDI::Power::V1_2::RunningLockInfo& info, uint64_t lockid,
         const std::string& bundleName), (override));
    MOCK_METHOD(int32_t, UnholdRunningLockExt,
        (const OHOS::HDI::Power::V1_2::RunningLockInfo& info, uint64_t lockid,
         const std::string& bundleName), (override));
    MOCK_METHOD(int32_t, RegisterRunningLockCallback,
        (const sptr<OHOS::HDI::Power::V1_2::IPowerRunningLockCallback>& iPowerRunningLockCallback),
        (override));
    MOCK_METHOD(int32_t, UnRegisterRunningLockCallback, (), (override));
    MOCK_METHOD(int32_t, Hibernate, (), (override));
    MOCK_METHOD(int32_t, SetSuspendTag, (const std::string& tag), (override));
    MOCK_METHOD(int32_t, SetPowerConfig,
        (const std::string& scene, const std::string& value), (override));
    MOCK_METHOD(int32_t, GetPowerConfig,
        (const std::string& scene, std::string& value), (override));

    // --- V1_3::IPowerInterface extension pure virtuals ---
    MOCK_METHOD(int32_t, RegisterPowerCallbackExt,
        (const sptr<OHOS::HDI::Power::V1_3::IPowerHdiCallbackExt>& ipowerHdiCallback), (override));
    MOCK_METHOD(int32_t, UnRegisterPowerCallbackExt,
        (const sptr<OHOS::HDI::Power::V1_3::IPowerHdiCallbackExt>& ipowerHdiCallback), (override));
};
} // namespace PowerMgr
} // namespace OHOS

#endif // POWER_MOCK_POWER_INTERFACE_H
