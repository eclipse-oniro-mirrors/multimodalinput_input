/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "account_manager.h"
#include "ffrt_inner.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace OHOS {
namespace MMI {
namespace {
constexpr auto EXIT_GRACE_PERIOD { std::chrono::milliseconds(100) };
}
static void CleanupAtExit()
{
    auto accountMgr = AccountManager::GetInstanceIfCreated();
    if (accountMgr != nullptr) {
        accountMgr->DetachAtExit();
    }
    // Waiting for in-transit tasks to be cleared
    std::this_thread::sleep_for(EXIT_GRACE_PERIOD);
    // Avoid losing logs and operational statistics
    std::fflush(nullptr);
    // Terminate the process and skip the subsequent (including ffrt) exit phase destructors
    // This avoids a race condition between the destructor and the ongoing commit
    std::_Exit(0);
}

__attribute__((constructor)) static void RegisterCleanup()
{
    std::make_shared<ffrt::queue>("MMI_Fuzz")->submit([] {});
    std::atexit(CleanupAtExit);
}

} // namespace MMI
} // namespace OHOS
