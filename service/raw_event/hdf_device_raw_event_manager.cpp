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

#include "hdf_device_raw_event_manager.h"
#include "hdf_event_callback.h"
#include "raw_input_capability.h"
#include "mmi_log.h"
#include "device_event_lable.h"
#include <fcntl.h>
#include "linux/input.h"
#include "raw_event_handler.h"
#include <unistd.h>

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "HdfDeviceRawEventManager"

namespace OHOS {
namespace MMI {
namespace {
constexpr char INPUT_DEVICE_DIR[] = "/dev/input";
constexpr char INPUT_EVENT_PREFIX[] = "event";
constexpr size_t INPUT_DEVICE_NAME_LEN = 256;
constexpr size_t LED_MASK_BYTE_COUNT = (LED_CNT + 7) / 8;
constexpr int32_t BITS_PER_BYTE = 8;

using RawInputCapability::IsBitSet;

inline bool TestBit(uint32_t bit, const uint8_t *array)
{
    return ((array[bit / BITS_PER_BYTE]) & (1U << (bit % BITS_PER_BYTE))) != 0;
}

bool HasLedSupport(const DeviceInfo &devInfo, uint32_t ledCode)
{
    const auto &ability = devInfo.abilitySet;
    if (!IsBitSet(ability.eventType, EV_LED)) {
        return false;
    }
    return IsBitSet(ability.ledCode, static_cast<int32_t>(ledCode)) ||
        IsBitSet(ability.ledType, static_cast<int32_t>(ledCode));
}

bool MatchInputId(const input_id &inputId, const DevIdentify &devIdentify)
{
    return inputId.bustype == devIdentify.busType && inputId.vendor == devIdentify.vendor &&
        inputId.product == devIdentify.product && inputId.version == devIdentify.version;
}

bool IsMatchingDeviceNode(int32_t fd, const DeviceInfo &devInfo, uint32_t ledCode)
{
    char deviceName[INPUT_DEVICE_NAME_LEN]{};
    if (ioctl(fd, EVIOCGNAME(sizeof(deviceName) - 1), &deviceName) < 1) {
        return false;
    }
    if (devInfo.attrSet.devName != deviceName) {
        return false;
    }

    struct input_id inputId {};
    if (ioctl(fd, EVIOCGID, &inputId) != 0) {
        return false;
    }
    if (!MatchInputId(inputId, devInfo.attrSet.id)) {
        return false;
    }

    uint8_t ledMask[LED_MASK_BYTE_COUNT]{};
    if (ioctl(fd, EVIOCGBIT(EV_LED, sizeof(ledMask)), &ledMask) < 0) {
        return false;
    }
    return ledCode < LED_CNT && TestBit(ledCode, ledMask);
}

bool TryOpenMatchingDeviceNode(const std::string &nodePath, const DeviceInfo &devInfo, uint32_t ledCode, int32_t &fd)
{
    fd = open(nodePath.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        return false;
    }
    if (IsMatchingDeviceNode(fd, devInfo, ledCode)) {
        return true;
    }
    close(fd);
    fd = -1;
    return false;
}

int32_t WriteLedEvent(int32_t fd, uint32_t ledCode, bool enable)
{
    struct input_event events[2]{};
    events[0].type = EV_LED;
    events[0].code = static_cast<uint16_t>(ledCode);
    events[0].value = enable ? 1 : 0;
    events[1].type = EV_SYN;
    events[1].code = SYN_REPORT;
    events[1].value = 0;

    ssize_t expectedSize = static_cast<ssize_t>(sizeof(events));
    ssize_t writeSize = write(fd, events, sizeof(events));
    if (writeSize != expectedSize) {
        return HDF_FAILURE;
    }
    return HDF_SUCCESS;
}
} // namespace

HdfDeviceRawEventManager &HdfDeviceRawEventManager::GetInstance()
{
    static HdfDeviceRawEventManager instance;
    return instance;
}

HdfDeviceRawEventManager::~HdfDeviceRawEventManager()
{
    rawEventReader_.Stop();
    if (workThread_.joinable()) {
        workThread_.join();
    }
}

void HdfDeviceRawEventManager::ConnectHDFInit()
{
    std::lock_guard<std::mutex> initGuard(initMutex_);
    if (workThread_.joinable()) {
        return;
    }
    inputInterface_ = IInputInterfaces::Get(true);
    if (inputInterface_ == nullptr) {
        MMI_HILOGE("The inputInterface_ is nullptr");
        return;
    }
    callback_ = new (std::nothrow) HdfEventCallback();
    if (callback_ == nullptr) {
        MMI_HILOGE("The callback_ is nullptr");
        return;
    }
    workThread_ = std::thread([this] { rawEventReader_.ConsumerFunc(); });
    pthread_setname_np(workThread_.native_handle(), "mmi-device-hdf");
    for (uint32_t devIndex = 0; devIndex < MAX_INPUT_DEV_NUM; ++devIndex) {
        if (OpenInputDevice(devIndex) != HDF_SUCCESS) {
            continue;
        }
        DeviceInfo devInfo{};
        if (GetInputDevice(devIndex, devInfo) != HDF_SUCCESS) {
            CloseInputDevice(devIndex);
            continue;
        }
        AddDeviceinfo(devIndex, devInfo);
        if (RegisterReportCallback(devIndex) != HDF_SUCCESS) {
            RemoveDeviceinfo(devIndex);
            CloseInputDevice(devIndex);
        }
    }
    int32_t ret = inputInterface_->RegisterHotPlugCallback(callback_);
    if (ret != HDF_SUCCESS) {
        MMI_HILOGE("Register hotplug callback failed, ret:%{public}d", ret);
    }
}

bool HdfDeviceRawEventManager::QueueEvents(const std::vector<HdfRawInputEvent> &events)
{
    return rawEventReader_.WriteEvents(events);
}

int32_t HdfDeviceRawEventManager::OpenInputDevice(uint32_t devIndex)
{
    if (inputInterface_ == nullptr) {
        MMI_HILOGE("The inputInterface_ is nullptr");
        return HDF_FAILURE;
    }
    int32_t ret = inputInterface_->OpenInputDevice(devIndex);
    if (ret != HDF_SUCCESS) {
        MMI_HILOGE("Open input device failed, ret:%{public}d", ret);
    }
    return ret;
}

int32_t HdfDeviceRawEventManager::CloseInputDevice(uint32_t devIndex)
{
    if (inputInterface_ == nullptr) {
        MMI_HILOGE("The inputInterface_ is nullptr");
        return HDF_FAILURE;
    }
    int32_t ret = inputInterface_->CloseInputDevice(devIndex);
    if (ret != HDF_SUCCESS) {
        MMI_HILOGE("Close input device failed, ret:%{public}d", ret);
    }
    return ret;
}

int32_t HdfDeviceRawEventManager::GetInputDevice(uint32_t devIndex, DeviceInfo &devInfo)
{
    if (inputInterface_ == nullptr) {
        MMI_HILOGE("The inputInterface_ is nullptr");
        return HDF_FAILURE;
    }

    int32_t ret = inputInterface_->GetInputDevice(devIndex, devInfo);
    if (ret != HDF_SUCCESS) {
        MMI_HILOGE("Get input device failed, ret:%{public}d", ret);
        return ret;
    }

    DeviceEventLable &iDeviceEventLable = DeviceEventLable::GetInstance();

    MMI_HILOGI("Supported Event Types: ");
    LogSupportedBits(devInfo.abilitySet.eventType, EV_CNT,
        iDeviceEventLable.ev_labels, "EV");

    LogAxisInfo(devInfo, iDeviceEventLable);

    MMI_HILOGI("Supported Key Codes:");
    LogSupportedBits(devInfo.abilitySet.keyCode, KEY_CNT,
        iDeviceEventLable.key_labels, "KEY");

    MMI_HILOGI("Supported Relative Codes:");
    LogSupportedBits(devInfo.abilitySet.relCode, REL_CNT,
        iDeviceEventLable.rel_labels, "REL");

    MMI_HILOGI("Supported Device Properties:");
    LogSupportedBits(devInfo.abilitySet.devProp, INPUT_PROP_CNT,
        iDeviceEventLable.input_prop_labels, "INPUT_PROP");

    MMI_HILOGI("Supported Miscellaneous Codes:");
    LogSupportedBits(devInfo.abilitySet.miscCode, MSC_CNT,
        iDeviceEventLable.msc_labels, "MSC");

    return ret;
}

void HdfDeviceRawEventManager::LogSupportedBits(const std::vector<uint64_t> &bitset, uint32_t count,
    const std::vector<DeviceEventLable::Label> &labels, const char *prefix)
{
    for (uint32_t i = 0; i < count; i++) {
        if (IsBitSet(bitset, static_cast<int32_t>(i))) {
            const char *label = DeviceEventLable::GetInstance().GetLabel(labels, i);
            MMI_HILOGI("  %{public}s_%{public}u %{public}s supported", prefix, i, label != nullptr ? label : "UNKNOWN");
        }
    }
}

void HdfDeviceRawEventManager::LogAxisInfo(const DeviceInfo &devInfo, DeviceEventLable &lable)
{
    MMI_HILOGI("Supported ABS Codes and Axis Info:");
    for (uint32_t i = 0; i < ABS_CNT; i++) {
        if (IsBitSet(devInfo.abilitySet.absCode, static_cast<int32_t>(i)) &&
            i < devInfo.attrSet.axisInfo.size()) {
            const DimensionInfo &info = devInfo.attrSet.axisInfo[i];
            const char *label = lable.GetLabel(lable.abs_labels, i);
            MMI_HILOGI("  ABS_%{public}u %{public}s : min=%{public}d, max=%{public}d, fuzz=%{public}d, "
                       "flat=%{public}d, range=%{public}d",
                i, label != nullptr ? label : "UNKNOWN", info.min, info.max, info.fuzz,
                info.flat, info.range);
        }
    }
}

int32_t HdfDeviceRawEventManager::SetLedState(uint32_t hdfDeviceId, int32_t inputDeviceId,
    uint32_t ledCode, bool enable)
{
    if (inputDeviceId < 0 || ledCode >= LED_CNT) {
        return HDF_FAILURE;
    }
    DeviceInfo devInfo{};
    if (!GetDeviceinfo(hdfDeviceId, devInfo) || !HasLedSupport(devInfo, ledCode)) {
        return HDF_FAILURE;
    }

    int32_t fd = -1;
    const std::string nodePath = std::string(INPUT_DEVICE_DIR) + "/" + INPUT_EVENT_PREFIX +
        std::to_string(inputDeviceId);
    if (!TryOpenMatchingDeviceNode(nodePath, devInfo, ledCode, fd)) {
        MMI_HILOGD("Cannot open mapped LED device, hdfDeviceId:%{public}u inputDeviceId:%{public}d",
            hdfDeviceId, inputDeviceId);
        return HDF_FAILURE;
    }
    int32_t ret = WriteLedEvent(fd, ledCode, enable);
    if (close(fd) < 0) {
        MMI_HILOGD("Close mapped LED device failed, inputDeviceId:%{public}d", inputDeviceId);
    }
    return ret;
}

int32_t HdfDeviceRawEventManager::RegisterReportCallback(uint32_t devIndex)
{
    if (inputInterface_ == nullptr) {
        MMI_HILOGE("The inputInterface_ is nullptr");
        return HDF_FAILURE;
    }

    int32_t ret = inputInterface_->RegisterReportCallback(devIndex, callback_);
    if (ret != HDF_SUCCESS) {
        MMI_HILOGE("Register report callback failed, ret:%{public}d", ret);
    }
    return ret;
}

int32_t HdfDeviceRawEventManager::UnregisterReportCallback(uint32_t devIndex)
{
    if (inputInterface_ == nullptr) {
        MMI_HILOGE("The inputInterface_ is nullptr");
        return HDF_FAILURE;
    }
    int32_t ret = inputInterface_->UnregisterReportCallback(devIndex);
    if (ret != HDF_SUCCESS) {
        MMI_HILOGE("Unregister report callback failed, ret:%{public}d", ret);
    }
    return ret;
}

bool HdfDeviceRawEventManager::GetDeviceinfo(uint32_t devIndex, DeviceInfo &devInfo)
{
    std::lock_guard<std::mutex> guard(deviceInfoMutex_);
    auto it = deviceInfoMap_.find(devIndex);
    if (it == deviceInfoMap_.end()) {
        return false;
    }

    devInfo = it->second;
    return true;
}

bool HdfDeviceRawEventManager::GetDeviceSnapshot(uint32_t devIndex, DeviceInfo &devInfo, uint64_t &generation)
{
    std::lock_guard<std::mutex> guard(deviceInfoMutex_);
    auto info = deviceInfoMap_.find(devIndex);
    auto token = deviceGenerations_.find(devIndex);
    if (info == deviceInfoMap_.end() || token == deviceGenerations_.end()) {
        return false;
    }
    devInfo = info->second;
    generation = token->second;
    return true;
}

bool HdfDeviceRawEventManager::GetDeviceGeneration(uint32_t devIndex, uint64_t &generation) const
{
    std::lock_guard<std::mutex> guard(deviceInfoMutex_);
    auto token = deviceGenerations_.find(devIndex);
    if (token == deviceGenerations_.end()) {
        return false;
    }
    generation = token->second;
    return true;
}

uint64_t HdfDeviceRawEventManager::GetTopologyEpoch() const
{
    return topologyEpoch_.load(std::memory_order_acquire);
}

bool HdfDeviceRawEventManager::AddDeviceinfo(uint32_t devIndex, DeviceInfo &devInfo)
{
    uint64_t generation;
    {
        std::lock_guard<std::mutex> guard(deviceInfoMutex_);
        deviceInfoMap_[devIndex] = devInfo;
        generation = ++generationSeed_;
        deviceGenerations_[devIndex] = generation;
        topologyEpoch_.fetch_add(1, std::memory_order_release);
    }
    RAW_EVENT_HANDLER->PostDeviceChange(devIndex, generation, true);
    return true;
}

bool HdfDeviceRawEventManager::RemoveDeviceinfo(uint32_t devIndex)
{
    uint64_t generation;
    {
        std::lock_guard<std::mutex> guard(deviceInfoMutex_);
        auto token = deviceGenerations_.find(devIndex);
        if (token == deviceGenerations_.end()) {
            return false;
        }
        generation = token->second;
        deviceGenerations_.erase(token);
        deviceInfoMap_.erase(devIndex);
        topologyEpoch_.fetch_add(1, std::memory_order_release);
    }
    RAW_EVENT_HANDLER->PostDeviceChange(devIndex, generation, false);
    return true;
}

std::map<uint32_t, DeviceInfo> HdfDeviceRawEventManager::GetAllDeviceInfo() const
{
    std::lock_guard<std::mutex> guard(deviceInfoMutex_);
    return deviceInfoMap_;
}
} // namespace MMI
} // namespace OHOS
