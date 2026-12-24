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

#ifndef RAW_EVENT_HANDLER_H
#define RAW_EVENT_HANDLER_H

#include "device_observer.h"
#include "event_dispatch_handler.h"
#include "event_filter_handler.h"
#include "event_interceptor_handler.h"
#include "event_monitor_handler.h"
#include "event_normalize_handler.h"
#include "input_active_subscriber_handler.h"
#include "key_command_handler.h"
#include "key_subscriber_handler.h"
#ifdef OHOS_BUILD_ENABLE_POINTER
#include "mouse_event_normalize.h"
#endif // OHOS_BUILD_ENABLE_POINTER
// #ifdef OHOS_BUILD_ENABLE_SWITCH
#include "switch_subscriber_handler.h"
// #endif // OHOS_BUILD_ENABLE_SWITCH
#include "event_pre_monitor_handler.h"

#include "input_mapper.h"
#include "raw_event_transfer_process.h"
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <string>
#include "raw_event_reader.h"
#include "i_delegate_interface.h"

namespace OHOS {
namespace MMI {
struct RawEvent {
    // Time when the event happened
    int64_t when;
    // Time when the event was read by EventHub. Only populated for input events.
    // For other events (device added/removed/etc), this value is undefined and should not be read.
    int64_t readTime;
    int32_t deviceId;
    int32_t type;
    int32_t code;
    int32_t value;
};

class RawEventHandler : public std::enable_shared_from_this<RawEventHandler> {
    DECLARE_DELAYED_SINGLETON(RawEventHandler);

public:
    DISALLOW_COPY_AND_MOVE(RawEventHandler);

    void Init(UDSServer &udsServer, std::shared_ptr<IDelegateInterface> delegate);
    bool PostEvents(const std::vector<HdfRawInputEvent> &events, std::function<void()> complete);
    void PostDeviceChange(uint32_t hdfDeviceId, uint64_t generation, bool added);
    bool GetDeviceInfo(int32_t inputDeviceId, DeviceInfo &devInfo);
    bool IsDeviceMapped(int32_t inputDeviceId);
    int32_t SetLedState(int32_t inputDeviceId, uint32_t ledCode, bool enable);
    void OnEvent(void *event, int64_t frameTime);
    UDSServer *GetUDSServer() const;
    int32_t SetMoveEventFilters(bool flag);
    int32_t GetIntervalSinceLastInput(int64_t &timeInterval);

    std::shared_ptr<EventNormalizeHandler> GetEventNormalizeHandler() const;
    std::shared_ptr<EventInterceptorHandler> GetInterceptorHandler() const;
    std::shared_ptr<KeySubscriberHandler> GetSubscriberHandler() const;
    std::shared_ptr<SwitchSubscriberHandler> GetSwitchSubscriberHandler() const;
    std::shared_ptr<KeyCommandHandler> GetKeyCommandHandler() const;
    std::shared_ptr<EventMonitorHandler> GetMonitorHandler() const;
    std::shared_ptr<EventFilterHandler> GetFilterHandler() const;
    std::shared_ptr<EventDispatchHandler> GetEventDispatchHandler() const;
    std::shared_ptr<EventPreMonitorHandler> GetEventPreMonitorHandler() const;
    std::shared_ptr<InputActiveSubscriberHandler> GetInputActiveSubscriberHandler() const;
    std::shared_ptr<RawEventTransferProcess> GetRawEventTransProcess() const;

private:
    struct DeviceTypeCacheEntry {
        RawInputDeviceClass type{ RawInputDeviceClass::DEVICE_UNKNOWN };
        std::string devName;
    };

    struct DeviceMapping {
        int32_t inputDeviceId{ -1 };
        uint64_t generation{ 0 };
        const void *rawDevice{ nullptr };
        uint64_t hdfEpoch{ 0 };
        uint64_t inputEpoch{ 0 };
        RawInputDeviceClass type{ RawInputDeviceClass::DEVICE_UNKNOWN };
    };

    struct ResolutionCacheEntry {
        uint64_t generation{ 0 };
        uint64_t hdfEpoch{ 0 };
        uint64_t inputEpoch{ 0 };
        int32_t inputDeviceId{ -1 };
    };

    int32_t BuildInputHandlerChain();
    int32_t ResolveDeviceId(uint32_t hdfDeviceId, uint64_t generation);
    void UpdateDeviceMapping(uint32_t hdfDeviceId, const ResolutionCacheEntry &entry,
        const DeviceInfo &devInfo, const void *rawDevice);
    void OnInputDeviceChange(int32_t inputDeviceId, bool resetState);
    void OnDeviceChange(uint32_t hdfDeviceId, uint64_t generation, bool added);
    void ClearDeviceMapping(uint32_t hdfDeviceId);
    void ReportUnmappedDevice(uint32_t hdfDeviceId);
    std::unordered_map<uint32_t, DeviceMapping> deviceMappings_;
    std::unordered_map<int32_t, uint32_t> inputDeviceMappings_;
    std::unordered_map<uint32_t, ResolutionCacheEntry> resolutionCache_;
    std::shared_ptr<IDeviceObserver> deviceObserver_{ nullptr };
    uint64_t inputDeviceEpoch_{ 0 };
    std::unordered_map<uint32_t, int64_t> lastMappingErrorTime_;

    UDSServer *udsServer_{ nullptr };
    std::shared_ptr<IDelegateInterface> delegate_;
    std::shared_ptr<EventNormalizeHandler> eventNormalizeHandler_{ nullptr };
    std::shared_ptr<EventFilterHandler> eventFilterHandler_{ nullptr };
    std::shared_ptr<EventInterceptorHandler> eventInterceptorHandler_{ nullptr };
    std::shared_ptr<KeySubscriberHandler> eventSubscriberHandler_{ nullptr };
    std::shared_ptr<SwitchSubscriberHandler> switchEventSubscriberHandler_{ nullptr };
    std::shared_ptr<KeyCommandHandler> eventKeyCommandHandler_{ nullptr };
    std::shared_ptr<EventMonitorHandler> eventMonitorHandler_{ nullptr };
    std::shared_ptr<EventDispatchHandler> eventDispatchHandler_{ nullptr };
    std::shared_ptr<EventPreMonitorHandler> eventPreMonitorHandler_{ nullptr };
    std::shared_ptr<InputActiveSubscriberHandler> inputActiveSubscriberHandler_{ nullptr };

    uint64_t idSeed_{ 0 };

    std::shared_ptr<RawEventTransferProcess> rawEventTransferProcess_;

    // assumption:
    // 1. LIBINPUT_EVENT_TOUCHPAD_* and LIBINPUT_EVENT_POINTER_*_TOUCHPAD are in pairs
    // 2. LIBINPUT_EVENT_POINTER_*_TOUCHPAD always comes after LIBINPUT_EVENT_TOUCHPAD_*
    double touchpadEventDownAbsX_{ 0.0 };
    double touchpadEventDownAbsY_{ 0.0 };
    double touchpadEventAbsX_{ 0.0 };
    double touchpadEventAbsY_{ 0.0 };
    // disable-while-typing
    bool isDwtEdgeAreaForTouchpadMotionActing_{ false };
    bool isDwtEdgeAreaForTouchpadButtonActing_{ false };
    bool isDwtEdgeAreaForTouchpadTapActing_{ false };
    bool isButtonMistouch_{ false };
    bool isTapMistouch_{ false };
    int modifierPressedCount_{ 0 };
    static constexpr uint32_t touchKeyCount = 0x300;
    std::vector<bool> isKeyPressedWithAnyModifiers_ = std::vector<bool>(touchKeyCount, false); // keycode as index

    int64_t lastEventBeginTime_{ 0 };

    std::mutex deviceTypeCacheMutex_;
    std::unordered_map<int32_t, DeviceTypeCacheEntry> deviceTypeCache_;

    static constexpr double touchpadEdgeWidthRelease = 15.0;
};

#define RAW_EVENT_HANDLER ::OHOS::DelayedSingleton<RawEventHandler>::GetInstance()
} // namespace MMI
} // namespace OHOS
#endif
