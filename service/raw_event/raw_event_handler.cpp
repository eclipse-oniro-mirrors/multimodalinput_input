/*
 * Copyright (c) 2026 Hunan OpenValley Digital Industry Development Co., Ltd.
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

#include "raw_event_handler.h"
#include "util.h"
#include "input_event_handler.h"
#include "input_device_manager.h"
#include <algorithm>
#include <dlfcn.h>
#include <functional>
#include <utility>
#include <unistd.h>
#include <string>
#include "hdf_device_raw_event_manager.h"

#undef MMI_LOG_DOMAIN
#define MMI_LOG_DOMAIN MMI_LOG_HANDLER
#undef MMI_LOG_TAG
#define MMI_LOG_TAG "RawEventHandler"

namespace OHOS {
namespace MMI {
RawEventHandler::RawEventHandler() {}

RawEventHandler::~RawEventHandler()
{
    if (deviceObserver_ != nullptr) {
        INPUT_DEV_MGR->Detach(deviceObserver_);
    }
}

namespace {
constexpr int64_t MAPPING_ERROR_INTERVAL_US = 1000000;

class InputDeviceTopologyObserver final : public IDeviceObserver {
public:
    explicit InputDeviceTopologyObserver(std::function<void(int32_t, bool)> onChange)
        : onChange_(std::move(onChange)) {}

    void OnDeviceAdded(int32_t deviceId) override
    {
        onChange_(deviceId, false);
    }

    void OnDeviceRemoved(int32_t deviceId) override
    {
        onChange_(deviceId, true);
    }

    void OnDeviceEnabled(int32_t deviceId) override
    {
        onChange_(deviceId, false);
    }

    void OnDeviceDisabled(int32_t deviceId) override
    {
        onChange_(deviceId, true);
    }

    void UpdatePointerDevice(bool, bool, bool) override {}

private:
    std::function<void(int32_t, bool)> onChange_;
};

bool SameDeviceIdentity(const DeviceInfo &left, const DeviceInfo &right)
{
    const auto &a = left.attrSet;
    const auto &b = right.attrSet;
    return !a.devName.empty() && a.devName == b.devName && a.id.busType == b.id.busType &&
        a.id.vendor == b.id.vendor && a.id.product == b.id.product && a.id.version == b.id.version;
}

bool SameDeviceIdentity(const DeviceInfo &hdf, const InputDevice &input)
{
    const auto &attr = hdf.attrSet;
    return !attr.devName.empty() && attr.devName == input.GetName() && attr.id.busType == input.GetBus() &&
        attr.id.vendor == input.GetVendor() && attr.id.product == input.GetProduct() &&
        attr.id.version == input.GetVersion();
}
bool FindUniqueDevice(const DeviceInfo &devInfo, int32_t &inputDeviceId, const void *&rawDevice)
{
    size_t hdfMatches = 0;
    for (const auto &[id, info] : HdfDeviceRawEventManager::GetInstance().GetAllDeviceInfo()) {
        if (SameDeviceIdentity(devInfo, info)) {
            ++hdfMatches;
        }
    }
    inputDeviceId = -1;
    rawDevice = nullptr;
    size_t inputMatches = 0;
    INPUT_DEV_MGR->ForEachDevice([&](int32_t id, const IInputDeviceManager::IInputDevice &device) {
        if (device.GetRawDevice() == nullptr) {
            return;
        }
        auto inputDevice = INPUT_DEV_MGR->GetInputDevice(id, false);
        if (inputDevice != nullptr && inputDevice->IsLocal() && !inputDevice->IsVirtual() &&
            SameDeviceIdentity(devInfo, *inputDevice)) {
            ++inputMatches;
            inputDeviceId = id;
            rawDevice = device.GetRawDevice();
        }
    });
    return hdfMatches == 1 && inputMatches == 1 && INPUT_DEV_MGR->GetInputDevice(inputDeviceId) != nullptr;
}
} // namespace


void RawEventHandler::Init(UDSServer &udsServer, std::shared_ptr<IDelegateInterface> delegate)
{
    udsServer_ = &udsServer;
    delegate_ = delegate;
    if (deviceObserver_ == nullptr) {
        deviceObserver_ = std::make_shared<InputDeviceTopologyObserver>([this](int32_t deviceId, bool resetState) {
            OnInputDeviceChange(deviceId, resetState);
        });
        INPUT_DEV_MGR->Attach(deviceObserver_);
    }
    ++inputDeviceEpoch_;
    resolutionCache_.clear();
    BuildInputHandlerChain();
}

bool RawEventHandler::PostEvents(const std::vector<HdfRawInputEvent> &events, std::function<void()> complete)
{
    if (delegate_ == nullptr) {
        return false;
    }
    auto task = [this, capturedBatch = std::vector<HdfRawInputEvent>(events), onComplete = std::move(complete)] {
        for (const auto &item : capturedBatch) {
            auto event = item;
            int64_t frameTime = event.readTime > 0 ? event.readTime : GetSysClockTime();
            OnEvent(&event, frameTime);
        }
        onComplete();
        return RET_OK;
    };
    return delegate_->OnPostAsyncTask(std::move(task)) == RET_OK;
}

void RawEventHandler::PostDeviceChange(uint32_t hdfDeviceId, uint64_t generation, bool added)
{
    if (delegate_ == nullptr) {
        return;
    }
    delegate_->OnPostAsyncTask([this, hdfDeviceId, generation, added] {
        OnDeviceChange(hdfDeviceId, generation, added);
        return RET_OK;
    });
}

void RawEventHandler::OnDeviceChange(uint32_t hdfDeviceId, uint64_t generation, bool added)
{
    if (!added) {
        auto mapping = deviceMappings_.find(hdfDeviceId);
        auto cached = resolutionCache_.find(hdfDeviceId);
        if ((mapping != deviceMappings_.end() && mapping->second.generation == generation) ||
            (cached != resolutionCache_.end() && cached->second.generation == generation)) {
            ClearDeviceMapping(hdfDeviceId);
            lastMappingErrorTime_.erase(hdfDeviceId);
        }
        return;
    }
    uint64_t currentGeneration;
    if (!HdfDeviceRawEventManager::GetInstance().GetDeviceGeneration(hdfDeviceId, currentGeneration) ||
        currentGeneration != generation) {
        return;
    }
    ResolveDeviceId(hdfDeviceId, generation);
}

void RawEventHandler::OnInputDeviceChange(int32_t inputDeviceId, bool resetState)
{
    ++inputDeviceEpoch_;
    if (resetState) {
        auto mapped = inputDeviceMappings_.find(inputDeviceId);
        if (mapped != inputDeviceMappings_.end()) {
            ClearDeviceMapping(mapped->second);
        }
    }
}

void RawEventHandler::ClearDeviceMapping(uint32_t hdfDeviceId)
{
    resolutionCache_.erase(hdfDeviceId);
    auto it = deviceMappings_.find(hdfDeviceId);
    if (it == deviceMappings_.end()) {
        return;
    }
    int32_t inputDeviceId = it->second.inputDeviceId;
    if (rawEventTransferProcess_ != nullptr) {
        rawEventTransferProcess_->ClearDeviceCache(inputDeviceId);
    }
    inputDeviceMappings_.erase(inputDeviceId);
    deviceTypeCache_.erase(inputDeviceId);
#ifdef OHOS_BUILD_ENABLE_KEYBOARD
    auto sharedKeyEvent = KeyEventHdr->GetKeyEvent();
    if (sharedKeyEvent != nullptr) {
        auto items = sharedKeyEvent->GetKeyItems();
        items.erase(std::remove_if(items.begin(), items.end(), [inputDeviceId](const auto &item) {
                return item.GetDeviceId() == inputDeviceId;
            }), items.end());
        sharedKeyEvent->SetKeyItem(items);
    }
#endif // OHOS_BUILD_ENABLE_KEYBOARD
    deviceMappings_.erase(it);
}

void RawEventHandler::ReportUnmappedDevice(uint32_t hdfDeviceId)
{
    int64_t now = GetSysClockTime();
    auto it = lastMappingErrorTime_.find(hdfDeviceId);
    if (it == lastMappingErrorTime_.end() || now - it->second >= MAPPING_ERROR_INTERVAL_US) {
        MMI_HILOGE("No unique enabled MMI device for HDI device:%{public}u, dropping raw event", hdfDeviceId);
        lastMappingErrorTime_[hdfDeviceId] = now;
    }
}

int32_t RawEventHandler::ResolveDeviceId(uint32_t hdfDeviceId, uint64_t generation)
{
    auto &manager = HdfDeviceRawEventManager::GetInstance();
    const uint64_t hdfEpoch = manager.GetTopologyEpoch();
    const uint64_t inputEpoch = inputDeviceEpoch_;
    auto cached = resolutionCache_.find(hdfDeviceId);
    if (cached != resolutionCache_.end() && cached->second.generation == generation &&
        cached->second.hdfEpoch == hdfEpoch && cached->second.inputEpoch == inputEpoch) {
        if (cached->second.inputDeviceId < 0) {
            ReportUnmappedDevice(hdfDeviceId);
            return -1;
        }
        auto mapping = deviceMappings_.find(hdfDeviceId);
        if (mapping != deviceMappings_.end() && INPUT_DEV_MGR->IsInputDeviceEnable(mapping->second.inputDeviceId) &&
            INPUT_DEV_MGR->GetLibinputDevice(mapping->second.inputDeviceId) == mapping->second.rawDevice) {
            return mapping->second.inputDeviceId;
        }
    }

    DeviceInfo devInfo;
    uint64_t currentGeneration;
    if (!manager.GetDeviceSnapshot(hdfDeviceId, devInfo, currentGeneration) || currentGeneration != generation) {
        return -1;
    }
    int32_t inputDeviceId;
    const void *rawDevice;
    const bool unique = FindUniqueDevice(devInfo, inputDeviceId, rawDevice);
    if (manager.GetTopologyEpoch() != hdfEpoch || inputDeviceEpoch_ != inputEpoch) {
        return -1;
    }
    if (!unique) {
        ClearDeviceMapping(hdfDeviceId);
        resolutionCache_[hdfDeviceId] = { generation, hdfEpoch, inputEpoch, -1 };
        ReportUnmappedDevice(hdfDeviceId);
        return -1;
    }
    UpdateDeviceMapping(hdfDeviceId, { generation, hdfEpoch, inputEpoch, inputDeviceId }, devInfo, rawDevice);
    return inputDeviceId;
}

void RawEventHandler::UpdateDeviceMapping(uint32_t hdfDeviceId, const ResolutionCacheEntry &entry,
    const DeviceInfo &devInfo, const void *rawDevice)
{
    const int32_t inputDeviceId = entry.inputDeviceId;
    auto it = deviceMappings_.find(hdfDeviceId);
    if (it != deviceMappings_.end() && (it->second.inputDeviceId != inputDeviceId ||
        it->second.generation != entry.generation || it->second.rawDevice != rawDevice)) {
        ClearDeviceMapping(hdfDeviceId);
    }
    if (deviceMappings_.find(hdfDeviceId) == deviceMappings_.end()) {
        deviceMappings_[hdfDeviceId] = { inputDeviceId, entry.generation, rawDevice };
        inputDeviceMappings_[inputDeviceId] = hdfDeviceId;
    }
    auto &mapping = deviceMappings_.at(hdfDeviceId);
    mapping.hdfEpoch = entry.hdfEpoch;
    mapping.inputEpoch = entry.inputEpoch;
    mapping.type = rawEventTransferProcess_->GetInputDeviceTypeByCapality(devInfo);
    resolutionCache_[hdfDeviceId] = entry;
    lastMappingErrorTime_.erase(hdfDeviceId);
}

bool RawEventHandler::GetDeviceInfo(int32_t inputDeviceId, DeviceInfo &devInfo)
{
    auto mapped = inputDeviceMappings_.find(inputDeviceId);
    if (mapped == inputDeviceMappings_.end() || !IsDeviceMapped(inputDeviceId)) {
        return false;
    }
    auto mapping = deviceMappings_.find(mapped->second);
    uint64_t generation;
    return mapping != deviceMappings_.end() &&
        HdfDeviceRawEventManager::GetInstance().GetDeviceSnapshot(mapped->second, devInfo, generation) &&
        generation == mapping->second.generation;
}

bool RawEventHandler::IsDeviceMapped(int32_t inputDeviceId)
{
    auto mapped = inputDeviceMappings_.find(inputDeviceId);
    if (mapped == inputDeviceMappings_.end()) {
        return false;
    }
    auto mapping = deviceMappings_.find(mapped->second);
    if (mapping == deviceMappings_.end()) {
        return false;
    }
    auto &manager = HdfDeviceRawEventManager::GetInstance();
    uint64_t generation;
    return manager.GetDeviceGeneration(mapped->second, generation) && generation == mapping->second.generation &&
        mapping->second.hdfEpoch == manager.GetTopologyEpoch() && mapping->second.inputEpoch == inputDeviceEpoch_ &&
        INPUT_DEV_MGR->IsInputDeviceEnable(inputDeviceId) &&
        INPUT_DEV_MGR->GetLibinputDevice(inputDeviceId) == mapping->second.rawDevice;
}

int32_t RawEventHandler::SetLedState(int32_t inputDeviceId, uint32_t ledCode, bool enable)
{
    auto mapped = inputDeviceMappings_.find(inputDeviceId);
    if (mapped == inputDeviceMappings_.end() || !IsDeviceMapped(inputDeviceId)) {
        return HDF_FAILURE;
    }
    return HdfDeviceRawEventManager::GetInstance().SetLedState(mapped->second, inputDeviceId, ledCode, enable);
}

void RawEventHandler::OnEvent(void *event, int64_t frameTime)
{
    auto *hdfEvent = static_cast<HdfRawInputEvent *>(event);
    if (hdfEvent == nullptr || hdfEvent->deviceId < 0 || rawEventTransferProcess_ == nullptr) {
        return;
    }
    uint32_t hdfDeviceId = static_cast<uint32_t>(hdfEvent->deviceId);
    int32_t inputDeviceId = ResolveDeviceId(hdfDeviceId, hdfEvent->deviceGeneration);
    if (inputDeviceId < 0) {
        return;
    }
    HdfRawInputEvent inputEvent = *hdfEvent;
    inputEvent.deviceId = inputDeviceId;
    lastEventBeginTime_ = frameTime;
    rawEventTransferProcess_->OnRawEvent(&inputEvent, deviceMappings_.at(hdfDeviceId).type);
}

UDSServer *RawEventHandler::GetUDSServer() const
{
    return udsServer_;
}

int32_t RawEventHandler::SetMoveEventFilters(bool flag)
{
    CALL_INFO_TRACE;
#ifdef OHOS_BUILD_ENABLE_MOVE_EVENT_FILTERS
    return InputHandler->SetMoveEventFilters(flag);
#else
    MMI_HILOGW("Set move event filters does not support");
    return ERROR_UNSUPPORT;
#endif \
    // OHOS_BUILD_ENABLE_MOVE_EVENT_FILTERS
}

int32_t RawEventHandler::GetIntervalSinceLastInput(int64_t &timeInterval)
{
    int64_t currentSystemTime = GetSysClockTime();
    timeInterval = currentSystemTime - lastEventBeginTime_;
    return RET_OK;
}

std::shared_ptr<EventNormalizeHandler> RawEventHandler::GetEventNormalizeHandler() const
{
    return eventNormalizeHandler_;
}

std::shared_ptr<EventInterceptorHandler> RawEventHandler::GetInterceptorHandler() const
{
    return eventInterceptorHandler_;
}

std::shared_ptr<KeySubscriberHandler> RawEventHandler::GetSubscriberHandler() const
{
    return eventSubscriberHandler_;
}

std::shared_ptr<SwitchSubscriberHandler> RawEventHandler::GetSwitchSubscriberHandler() const
{
    return switchEventSubscriberHandler_;
}

std::shared_ptr<KeyCommandHandler> RawEventHandler::GetKeyCommandHandler() const
{
    return eventKeyCommandHandler_;
}

std::shared_ptr<EventMonitorHandler> RawEventHandler::GetMonitorHandler() const
{
    return eventMonitorHandler_;
}

std::shared_ptr<EventFilterHandler> RawEventHandler::GetFilterHandler() const
{
    return eventFilterHandler_;
}

std::shared_ptr<EventDispatchHandler> RawEventHandler::GetEventDispatchHandler() const
{
    return eventDispatchHandler_;
}

std::shared_ptr<EventPreMonitorHandler> RawEventHandler::GetEventPreMonitorHandler() const
{
    return eventPreMonitorHandler_;
}

std::shared_ptr<InputActiveSubscriberHandler> RawEventHandler::GetInputActiveSubscriberHandler() const
{
    return inputActiveSubscriberHandler_;
}

std::shared_ptr<RawEventTransferProcess> RawEventHandler::GetRawEventTransProcess() const
{
    return rawEventTransferProcess_;
}

int32_t RawEventHandler::BuildInputHandlerChain()
{
    rawEventTransferProcess_ = std::make_shared<RawEventTransferProcess>();
    rawEventTransferProcess_->RegisterRawEventInputMapper();
    eventNormalizeHandler_ = InputHandler->GetEventNormalizeHandler();
    inputActiveSubscriberHandler_ = InputHandler->GetInputActiveSubscriberHandler();
    eventFilterHandler_ = InputHandler->GetFilterHandler();
    eventInterceptorHandler_ = InputHandler->GetInterceptorHandler();
    eventPreMonitorHandler_ = InputHandler->GetEventPreMonitorHandler();
    eventKeyCommandHandler_ = InputHandler->GetKeyCommandHandler();
    eventSubscriberHandler_ = InputHandler->GetSubscriberHandler();
    switchEventSubscriberHandler_ = InputHandler->GetSwitchSubscriberHandler();
    eventMonitorHandler_ = InputHandler->GetMonitorHandler();
    eventDispatchHandler_ = InputHandler->GetEventDispatchHandler();
    rawEventTransferProcess_->SetNext(eventNormalizeHandler_);
    return RET_OK;
}

} // namespace MMI
} // namespace OHOS
