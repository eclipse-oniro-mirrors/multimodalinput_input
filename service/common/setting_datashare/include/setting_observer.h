/*
 * Copyright (c) 2023 Huawei Device Co., Ltd.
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

#ifndef SETTING_OBSERVER_H
#define SETTING_OBSERVER_H

#include <atomic>
#include <functional>
#include <memory>
#include <string>

#include "data_ability_observer_stub.h"

namespace OHOS {
namespace MMI {
class SettingObserver : public AAFwk::DataAbilityObserverStub {
public:
    SettingObserver();
    ~SettingObserver() override;
    void OnChange() override;

    void SetKey(const std::string& key);
    const std::string& GetKey();

    using UpdateFunc = std::function<void(const std::string&)>;
    void SetUpdateFunc(UpdateFunc& func);
    // Clear the callback slot atomically (non-blocking); an in-flight
    // OnChange keeps running on its private copy.
    void Detach();
    // Bounded wait for in-flight OnChange invocations (including their
    // copies' destruction) to finish — before the owning .so is unmapped.
    bool Drain();
private:
    std::string key_ {};
    // Atomic slot with copy-execute semantics: the last holder to release
    // destroys the function, so Detach never destroys under a running call.
    std::shared_ptr<UpdateFunc> update_;
    std::atomic<int32_t> active_ { 0 };
};
} // namespace MMI
} // namespace OHOS
#endif // SETTING_OBSERVER_H