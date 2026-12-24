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

#ifndef HDF_DEVICE_RAW_EVENT_MANAGER
#define HDF_DEVICE_RAW_EVENT_MANAGER

#include <atomic>
#include <cstdint>
#include <thread>
#include <map>
#include <mutex>

#include "v1_0/iinput_interfaces.h"
#include "raw_event_reader.h"
#include "device_event_lable.h"

namespace OHOS {
namespace MMI {
using namespace OHOS::HDI::Input::V1_0;

class HdfDeviceRawEventManager {
public:
    static HdfDeviceRawEventManager &GetInstance();

    void ConnectHDFInit();
    bool QueueEvents(const std::vector<HdfRawInputEvent> &events);
    int32_t OpenInputDevice(uint32_t devIndex);
    int32_t CloseInputDevice(uint32_t devIndex);
    int32_t GetInputDevice(uint32_t devIndex, DeviceInfo &devInfo);
    int32_t SetLedState(uint32_t hdfDeviceId, int32_t inputDeviceId, uint32_t ledCode, bool enable);
    int32_t RegisterReportCallback(uint32_t devIndex);
    int32_t UnregisterReportCallback(uint32_t devIndex);
    std::map<uint32_t, DeviceInfo> GetAllDeviceInfo() const;

    bool GetDeviceinfo(uint32_t devIndex, DeviceInfo &devInfo);
    bool GetDeviceSnapshot(uint32_t devIndex, DeviceInfo &devInfo, uint64_t &generation);
    bool GetDeviceGeneration(uint32_t devIndex, uint64_t &generation) const;
    uint64_t GetTopologyEpoch() const;
    bool AddDeviceinfo(uint32_t devIndex, DeviceInfo &devInfo);
    bool RemoveDeviceinfo(uint32_t devIndex);

private:
    HdfDeviceRawEventManager() = default;
    ~HdfDeviceRawEventManager();

    std::thread workThread_;
    std::mutex initMutex_;
    mutable std::mutex deviceInfoMutex_;

    void LogSupportedBits(const std::vector<uint64_t> &bitset, uint32_t count,
        const std::vector<DeviceEventLable::Label> &labels, const char *prefix);
    void LogAxisInfo(const DeviceInfo &devInfo, DeviceEventLable &lable);

    sptr<IInputInterfaces> inputInterface_{ nullptr };
    sptr<IInputCallback> callback_{ nullptr };
    std::map<uint32_t, DeviceInfo> deviceInfoMap_;
    std::map<uint32_t, uint64_t> deviceGenerations_;
    uint64_t generationSeed_{ 0 };
    std::atomic<uint64_t> topologyEpoch_{ 0 };

    RawEventReader rawEventReader_;
};
} // namespace MMI
} // namespace OHOS
#endif
