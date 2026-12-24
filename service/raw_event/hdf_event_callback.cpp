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

#include "hdf_event_callback.h"
#include "raw_event_handler.h"
#include "raw_event_reader.h"
#include "hdf_device_raw_event_manager.h"
#include "util.h"

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "HdfDeviceRawEventManager"

namespace OHOS {
namespace MMI {
const unsigned int RETRY_SLEEP_US = 100000;

int32_t HdfEventCallback::EventPkgCallback(const std::vector<EventPackage> &pkgs, uint32_t devIndex)
{
    if (devIndex >= MAX_INPUT_DEV_NUM) {
        return HDF_FAILURE;
    }
    auto &manager = HdfDeviceRawEventManager::GetInstance();
    uint64_t generation;
    if (!manager.GetDeviceGeneration(devIndex, generation)) {
        return HDF_SUCCESS;
    }
    std::vector<HdfRawInputEvent> events;
    events.reserve(pkgs.size());
    for (const auto &item : pkgs) {
        events.push_back({ static_cast<int32_t>(devIndex), static_cast<int32_t>(item.type),
            static_cast<int32_t>(item.code), item.value, item.timestamp, GetSysClockTime(), generation });
    }
    return manager.QueueEvents(events) ? HDF_SUCCESS : HDF_FAILURE;
}


int32_t HdfEventCallback::HotPlugCallback(const HotPlugEvent &event)
{
    auto &manager = HdfDeviceRawEventManager::GetInstance();
    if (event.status != 0) {
        // Invalidate queued events even when the HAL can no longer unregister a removed device.
        manager.RemoveDeviceinfo(event.devIndex);
        int32_t unregisterRet = manager.UnregisterReportCallback(event.devIndex);
        int32_t closeRet = manager.CloseInputDevice(event.devIndex);
        return unregisterRet != HDF_SUCCESS ? unregisterRet : closeRet;
    }
    constexpr int32_t maxRetries = 10;
    int32_t ret = HDF_FAILURE;
    for (int32_t retry = 0; retry < maxRetries; ++retry) {
        ret = manager.OpenInputDevice(event.devIndex);
        if (ret == HDF_SUCCESS) {
            break;
        }
        if (retry + 1 < maxRetries) {
            usleep(RETRY_SLEEP_US);
        }
    }
    if (ret != HDF_SUCCESS) {
        return ret;
    }
    DeviceInfo devInfo{};
    ret = manager.GetInputDevice(event.devIndex, devInfo);
    if (ret == HDF_SUCCESS) {
        manager.AddDeviceinfo(event.devIndex, devInfo);
        ret = manager.RegisterReportCallback(event.devIndex);
    }
    if (ret != HDF_SUCCESS) {
        manager.RemoveDeviceinfo(event.devIndex);
        manager.CloseInputDevice(event.devIndex);
    }
    return ret;
}


HdfEventCallback::HdfEventCallback() {}
}
}