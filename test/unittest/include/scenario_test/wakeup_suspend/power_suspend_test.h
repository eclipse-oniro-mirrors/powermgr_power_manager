/*
 * Copyright (c) 2023-2024 Huawei Device Co., Ltd.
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

#ifndef POWER_SUSPEND_TEST_H
#define POWER_SUSPEND_TEST_H

#include <gtest/gtest.h>
#include <string>
#include "power_log.h"
#include "syspara/parameters.h"
namespace OHOS {
namespace PowerMgr {
class PowerSuspendTest : public testing::Test {
public:
    static bool IsEmulatorDevice()
    {
        // x86_64_virt qemu emulator: kernel suspend never resumes, any suspend
        // freezes the VM permanently and kills hdc for all following suites.
        std::string abilist = system::GetParameter("const.product.cpu.abilist", "");
        return abilist.find("x86_64") != std::string::npos;
    }

    void SetUp() override
    {
        std::string abilist = system::GetParameter("const.product.cpu.abilist", "");
        POWER_HILOGI(LABEL_TEST, "PowerSuspendTest abilist: %{public}s", abilist.c_str());
        if (IsEmulatorDevice()) {
            GTEST_SKIP() << "x86_64 emulator cannot resume from kernel suspend, skip suspend scenario cases";
        }
    }
};
} // namespace PowerMgr
} // namespace OHOS
#endif // POWER_SUSPEND_TEST_H