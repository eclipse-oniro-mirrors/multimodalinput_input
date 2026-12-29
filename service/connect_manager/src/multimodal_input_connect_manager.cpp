/*
 * Copyright (c) 2021-2026 Huawei Device Co., Ltd.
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

#include "multimodal_input_connect_manager.h"

#include "iservice_registry.h"

#include "input_binder_client_server.h"
#include "multimodal_input_connect_death_recipient.h"
#include "pixel_map.h"
#include "mmi_event_map.h"
#include "mmi_log.h"
#include "error_multimodal.h"

#undef MMI_LOG_DOMAIN
#define MMI_LOG_DOMAIN MMI_LOG_SERVER
#undef MMI_LOG_TAG
#define MMI_LOG_TAG "MultimodalInputConnectManager"

namespace OHOS {
namespace MMI {
namespace {
constexpr const char* POWER_MANAGER_PROCESS = "powermgr";
} // namespace

// Singleton accessor using a "never-destruct" pattern.
// The shared_ptr itself is heap-allocated via new (not a global variable),
// so it is NOT destroyed during process exit(). The MultimodalInputConnectManager
// object remains valid for the entire process lifetime, eliminating the race
// between global destruction (on exit()) and EventRunner thread async tasks
// that previously caused heap-use-after-free.
// Thread safety: static local variable initialization is guaranteed by the
// C++ runtime to execute exactly once. After initialization, the shared_ptr
// pointed to by instance is read-only, so concurrent copies are safe.
// Connection note: ConnectMultimodalInputService() is called on EVERY GetInstance()
// (fast no-op while the service proxy is valid), so a connection that failed on
// first use - e.g. service not yet registered - is retried by later calls instead
// of leaving multimodalInputConnectService_ null for the whole process lifetime.
// Allocations use nothrow new per coding guidelines; on allocation failure
// GetInstance() returns nullptr.
std::shared_ptr<MultimodalInputConnectManager> MultimodalInputConnectManager::GetInstance()
{
    static std::shared_ptr<MultimodalInputConnectManager>* instance = []() {
        auto object = new (std::nothrow) MultimodalInputConnectManager();
        return new (std::nothrow) std::shared_ptr<MultimodalInputConnectManager>(object);
    }();
    if (instance == nullptr || *instance == nullptr) {
        MMI_HILOGE("instance is null");
        return nullptr;
    }
    auto manager = *instance;
    manager->ConnectMultimodalInputService();
    return manager;
}

int32_t MultimodalInputConnectManager::AllocSocketPair(const int32_t moduleType)
{
    CALL_DEBUG_ENTER;
    std::lock_guard<std::mutex> guard(lock_);
    CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
    const std::string programName(GetProgramName());
    int32_t result = multimodalInputConnectService_->AllocSocketFd(programName, moduleType, socketFd_, tokenType_);
    if (result != RET_OK) {
        MMI_HILOGE("AllocSocketFd has error:%{public}d", result);
        return RET_ERR;
    }
    MMI_HILOGD("AllocSocketPair success. socketFd_:%{public}d tokenType_:%{public}d", socketFd_, tokenType_);
    return RET_OK;
}

int32_t MultimodalInputConnectManager::GetClientSocketFdOfAllocedSocketPair() const
{
    CALL_DEBUG_ENTER;
    return socketFd_;
}

int32_t MultimodalInputConnectManager::GetDisplayBindInfo(DisplayBindInfos &infos)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    infos.clear();
    int32_t ret = multimodalInputConnectService->GetDisplayBindInfo(infos);
    return ret;
}

int32_t MultimodalInputConnectManager::GetAllMmiSubscribedEvents(std::map<std::tuple<int32_t, int32_t, std::string>,
    int32_t> &datas)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    struct MmiEventMap mmiEventMap;
    auto ret = multimodalInputConnectService->GetAllMmiSubscribedEvents(mmiEventMap);
    datas.clear();
    datas = std::move(mmiEventMap.datas);
    return ret;
}

int32_t MultimodalInputConnectManager::SetDisplayBind(int32_t deviceId, int32_t displayId, std::string &msg)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }

    int32_t ret = multimodalInputConnectService->SetDisplayBind(deviceId, displayId, msg);
    if (ret != RET_OK) {
        MMI_HILOGE("SetDisplayBind failed, ret:%{public}d", ret);
        return ret;
    }

    CacheDisplayBindRelationship(deviceId, displayId);
    MMI_HILOGI("SetDisplayBind success: deviceId:%{public}d, displayId:%{public}d", deviceId, displayId);
    return ret;
}

int32_t MultimodalInputConnectManager::BindToDisplay(int32_t deviceId, int32_t displayId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    int32_t ret = multimodalInputConnectService->BindToDisplay(deviceId, displayId);
    if (ret != RET_OK) {
        MMI_HILOGE("BindToDisplay failed, ret:%{public}d", ret);
    }
    return ret;
}

int32_t MultimodalInputConnectManager::GetWindowPid(int32_t windowId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    int32_t windowPid = INVALID_PID;
    multimodalInputConnectService->GetWindowPid(windowId, windowPid);
    return windowPid;
}

int32_t MultimodalInputConnectManager::AddInputEventFilter(sptr<IEventFilter> filter, int32_t filterId,
    int32_t priority, uint32_t deviceTags)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->AddInputEventFilter(filter, filterId, priority, deviceTags);
}

int32_t MultimodalInputConnectManager::NotifyNapOnline()
{
    // LCOV_EXCL_START
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->NotifyNapOnline();
    // LCOV_EXCL_STOP
}

int32_t MultimodalInputConnectManager::RemoveInputEventObserver()
{
    // LCOV_EXCL_START
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->RemoveInputEventObserver();
    // LCOV_EXCL_STOP
}

int32_t MultimodalInputConnectManager::RemoveInputEventFilter(int32_t filterId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->RemoveInputEventFilter(filterId);
}

int32_t MultimodalInputConnectManager::SetMouseScrollRows(int32_t rows)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetMouseScrollRows(rows);
}

int32_t MultimodalInputConnectManager::SetCustomCursor(int32_t windowId, int32_t focusX, int32_t focusY,
    void* pixelMap)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    CHKPR(pixelMap, ERR_INVALID_VALUE);
    CursorPixelMap curPixelMap {};
    curPixelMap.pixelMap = pixelMap;
    return multimodalInputConnectService->SetCustomCursorPixelMap(windowId, focusX, focusY, curPixelMap);
}

int32_t MultimodalInputConnectManager::SetMouseIcon(int32_t windowId, void* pixelMap)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    CHKPR(pixelMap, ERR_INVALID_VALUE);
    CursorPixelMap curPixelMap {};
    curPixelMap.pixelMap = pixelMap;
    return multimodalInputConnectService->SetMouseIcon(windowId, curPixelMap);
}

int32_t MultimodalInputConnectManager::SetMouseHotSpot(
    int32_t pid, int32_t windowId, int32_t hotSpotX, int32_t hotSpotY)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetMouseHotSpot(pid, windowId, hotSpotX, hotSpotY);
}

int32_t MultimodalInputConnectManager::GetMouseScrollRows(int32_t &rows)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetMouseScrollRows(rows);
}

int32_t MultimodalInputConnectManager::SetPointerSize(int32_t size)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetPointerSize(size);
}

int32_t MultimodalInputConnectManager::SetNapStatus(int32_t pid, int32_t uid,
    const std::string &bundleName, int32_t napStatus)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetNapStatus(pid, uid, bundleName, napStatus);
}

int32_t MultimodalInputConnectManager::GetPointerSize(int32_t &size)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetPointerSize(size);
}

int32_t MultimodalInputConnectManager::GetCursorSurfaceId(uint64_t &surfaceId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetCursorSurfaceId(surfaceId);
}

int32_t MultimodalInputConnectManager::SetMousePrimaryButton(int32_t primaryButton)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetMousePrimaryButton(primaryButton);
}

int32_t MultimodalInputConnectManager::GetMousePrimaryButton(int32_t &primaryButton)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetMousePrimaryButton(primaryButton);
}

int32_t MultimodalInputConnectManager::SetHoverScrollState(bool state)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetHoverScrollState(state);
}

int32_t MultimodalInputConnectManager::GetHoverScrollState(bool &state)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetHoverScrollState(state);
}

int32_t MultimodalInputConnectManager::SetPointerVisible(bool visible, int32_t priority)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetPointerVisible(visible, priority);
}

int32_t MultimodalInputConnectManager::IsPointerVisible(bool &visible)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->IsPointerVisible(visible);
}

int32_t MultimodalInputConnectManager::MarkProcessed(int32_t eventType, int32_t eventId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->MarkProcessed(eventType, eventId);
}

int32_t MultimodalInputConnectManager::SetPointerColor(int32_t color)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetPointerColor(color);
}

int32_t MultimodalInputConnectManager::GetPointerColor(int32_t &color)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetPointerColor(color);
}

int32_t MultimodalInputConnectManager::SetPointerSpeed(int32_t speed)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetPointerSpeed(speed);
}

int32_t MultimodalInputConnectManager::GetPointerSpeed(int32_t &speed)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetPointerSpeed(speed);
}

int32_t MultimodalInputConnectManager::SetPointerStyle(int32_t windowId, PointerStyle pointerStyle,
    const sptr<IRemoteObject> &token)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    if (token == nullptr) {
        return multimodalInputConnectService->SetPointerStyle(windowId, pointerStyle);
    } else {
        return multimodalInputConnectService->SetUIExtensionPointerStyle(windowId, pointerStyle, token);
    }
}

int32_t MultimodalInputConnectManager::ClearWindowPointerStyle(int32_t pid, int32_t windowId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->ClearWindowPointerStyle(pid, windowId);
}

int32_t MultimodalInputConnectManager::GetPointerStyle(int32_t windowId, PointerStyle &pointerStyle,
    const sptr<IRemoteObject> &token)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    if (token == nullptr) {
        return multimodalInputConnectService->GetPointerStyle(windowId, pointerStyle);
    } else {
        return multimodalInputConnectService->GetUIExtensionPointerStyle(windowId, pointerStyle, token);
    }
}

int32_t MultimodalInputConnectManager::RegisterDevListener()
{
    // LCOV_EXCL_START
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->RegisterDevListener();
    // LCOV_EXCL_STOP
}

int32_t MultimodalInputConnectManager::UnregisterDevListener()
{
    // LCOV_EXCL_START
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->UnregisterDevListener();
    // LCOV_EXCL_STOP
}

int32_t MultimodalInputConnectManager::SupportKeys(int32_t deviceId, std::vector<int32_t> &keys,
    std::vector<bool> &keystroke)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SupportKeys(deviceId, keys, keystroke);
}

int32_t MultimodalInputConnectManager::GetDeviceIds(std::vector<int32_t> &ids)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetDeviceIds(ids);
}

int32_t MultimodalInputConnectManager::GetDevice(int32_t deviceId, std::shared_ptr<InputDevice> &inputDevice)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    InputDevice device = {};
    auto ret = multimodalInputConnectService->GetDevice(deviceId, device);
    if (ret == RET_OK) {
        inputDevice = std::make_shared<InputDevice>(device);
        CHKPR(inputDevice, ERROR_NULL_POINTER);
    }
    return ret;
}

int32_t MultimodalInputConnectManager::GetKeyboardType(int32_t deviceId, int32_t &keyboardType)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetKeyboardType(deviceId, keyboardType);
}

int32_t MultimodalInputConnectManager::SetKeyboardRepeatDelay(int32_t delay)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetKeyboardRepeatDelay(delay);
}

int32_t MultimodalInputConnectManager::SetKeyboardRepeatRate(int32_t rate)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetKeyboardRepeatRate(rate);
}

int32_t MultimodalInputConnectManager::GetKeyboardRepeatDelay(int32_t &delay)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetKeyboardRepeatDelay(delay);
}

int32_t MultimodalInputConnectManager::GetKeyboardRepeatRate(int32_t &rate)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetKeyboardRepeatRate(rate);
}

int32_t MultimodalInputConnectManager::AddInputHandler(InputHandlerType handlerType, HandleEventType eventType,
    int32_t priority, uint32_t deviceTags, std::vector<int32_t> actionsType, bool isCapi)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->AddInputHandler(handlerType, eventType, priority, deviceTags, actionsType,
        isCapi);
}

int32_t MultimodalInputConnectManager::RemoveInputHandler(InputHandlerType handlerType, HandleEventType eventType,
    int32_t priority, uint32_t deviceTags, std::vector<int32_t> actionsType, bool isCapi)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->RemoveInputHandler(handlerType, eventType, priority, deviceTags,
        actionsType, isCapi);
}

int32_t MultimodalInputConnectManager::AddPreInputHandler(int32_t handlerId, HandleEventType eventType,
    std::vector<int32_t> keys)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->AddPreInputHandler(handlerId, eventType, keys);
}

int32_t MultimodalInputConnectManager::RemovePreInputHandler(int32_t handlerId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->RemovePreInputHandler(handlerId);
}

int32_t MultimodalInputConnectManager::AddGestureMonitor(InputHandlerType handlerType,
    HandleEventType eventType, TouchGestureType gestureType, int32_t fingers)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->AddGestureMonitor(handlerType, eventType, gestureType, fingers);
}

int32_t MultimodalInputConnectManager::RemoveGestureMonitor(InputHandlerType handlerType,
    HandleEventType eventType, TouchGestureType gestureType, int32_t fingers)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->RemoveGestureMonitor(handlerType, eventType, gestureType, fingers);
}

int32_t MultimodalInputConnectManager::MarkEventConsumed(int32_t eventId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->MarkEventConsumed(eventId);
}

int32_t MultimodalInputConnectManager::SubscribeKeyEvent(int32_t subscribeId, const std::shared_ptr<KeyOption> option)
{
    CHKPR(option, ERR_INVALID_VALUE);
    const std::string programName(GetProgramName());
    bool isPowerManager = (programName == POWER_MANAGER_PROCESS &&
        option->GetFinalKey() == KeyEvent::KEYCODE_POWER);
    if (!isPowerManager) {
        sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
        {
            std::lock_guard<std::mutex> guard(lock_);
            CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
            multimodalInputConnectService = multimodalInputConnectService_;
        }
        return multimodalInputConnectService->SubscribeKeyEvent(subscribeId, *option);
    }
    constexpr int32_t MAX_RETRY_COUNT = 5;
    constexpr int32_t RETRY_INTERVAL_MS = 1000;
    for (int32_t retryIndex = 0; retryIndex <= MAX_RETRY_COUNT; ++retryIndex) {
        int32_t ret = RET_ERR;
        sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
        {
            std::lock_guard<std::mutex> guard(lock_);
            CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
            multimodalInputConnectService = multimodalInputConnectService_;
        }
        ret = multimodalInputConnectService->SubscribeKeyEvent(subscribeId, *option);
        if (ret == RET_OK) {
            MMI_HILOGI("SubscribeKeyEvent success for power manager on attempt %{public}d", retryIndex);
            return ret;
        }
        if (retryIndex < MAX_RETRY_COUNT) {
            MMI_HILOGW("SubscribeKeyEvent retry for power manager (%{public}d/%{public}d), "
                "error:%{public}d, wait %{public}dms",
                retryIndex + 1, MAX_RETRY_COUNT, ret, RETRY_INTERVAL_MS);
            std::this_thread::sleep_for(std::chrono::milliseconds(RETRY_INTERVAL_MS));
        } else {
            MMI_HILOGE("SubscribeKeyEvent failed after %{public}d retries for power manager, "
                "final error:%{public}d", MAX_RETRY_COUNT, ret);
            return ret;
        }
    }
    return RET_ERR;
}

int32_t MultimodalInputConnectManager::UnsubscribeKeyEvent(int32_t subscribeId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->UnsubscribeKeyEvent(subscribeId);
}

int32_t MultimodalInputConnectManager::SubscribeHotkey(int32_t subscribeId, const std::shared_ptr<KeyOption> option)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    CHKPR(option, ERR_INVALID_VALUE);
    return multimodalInputConnectService->SubscribeHotkey(subscribeId, *option);
}

int32_t MultimodalInputConnectManager::UnsubscribeHotkey(int32_t subscribeId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->UnsubscribeHotkey(subscribeId);
}

#ifdef OHOS_BUILD_ENABLE_KEY_PRESSED_HANDLER
int32_t MultimodalInputConnectManager::SubscribeKeyMonitor(const KeyMonitorOption &keyOption)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SubscribeKeyMonitor(keyOption);
}

int32_t MultimodalInputConnectManager::UnsubscribeKeyMonitor(const KeyMonitorOption &keyOption)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->UnsubscribeKeyMonitor(keyOption);
}
#endif // OHOS_BUILD_ENABLE_KEY_PRESSED_HANDLER

int32_t MultimodalInputConnectManager::SubscribeSwitchEvent(int32_t subscribeId, int32_t switchType)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SubscribeSwitchEvent(subscribeId, switchType);
}

int32_t MultimodalInputConnectManager::UnsubscribeSwitchEvent(int32_t subscribeId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->UnsubscribeSwitchEvent(subscribeId);
}

int32_t MultimodalInputConnectManager::QuerySwitchStatus(int32_t switchType, int32_t& state)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->QuerySwitchStatus(switchType, state);
}

int32_t MultimodalInputConnectManager::SubscribeTabletProximity(int32_t subscribeId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SubscribeTabletProximity(subscribeId);
}

int32_t MultimodalInputConnectManager::UnsubscribetabletProximity(int32_t subscribeId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->UnsubscribetabletProximity(subscribeId);
}

int32_t MultimodalInputConnectManager::SubscribeLongPressEvent(int32_t subscribeId,
    const LongPressRequest &longPressRequest)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SubscribeLongPressEvent(subscribeId, longPressRequest);
}

int32_t MultimodalInputConnectManager::UnsubscribeLongPressEvent(int32_t subscribeId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->UnsubscribeLongPressEvent(subscribeId);
}

int32_t MultimodalInputConnectManager::MoveMouseEvent(int32_t offsetX, int32_t offsetY)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->MoveMouseEvent(offsetX, offsetY);
}

int32_t MultimodalInputConnectManager::InjectKeyEvent(const std::shared_ptr<KeyEvent> event, bool isNativeInject)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    CHKPR(event, ERR_INVALID_VALUE);
    return multimodalInputConnectService->InjectKeyEvent(*event, isNativeInject);
}

int32_t MultimodalInputConnectManager::InjectPointerEvent(const std::shared_ptr<PointerEvent> pointerEvent,
    bool isNativeInject, int32_t useCoordinate)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    CHKPR(pointerEvent, ERR_INVALID_VALUE);
    return multimodalInputConnectService->InjectPointerEvent(*pointerEvent, isNativeInject, useCoordinate);
}

int32_t MultimodalInputConnectManager::InjectTouchPadEvent(std::shared_ptr<PointerEvent> pointerEvent,
    const TouchpadCDG &touchpadCDG, bool isNativeInject)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    CHKPR(pointerEvent, ERR_INVALID_VALUE);
    return multimodalInputConnectService->InjectTouchPadEvent(*pointerEvent.get(), touchpadCDG, isNativeInject);
}

#ifdef OHOS_BUILD_ENABLE_CONTROLLER_INJECT
int32_t MultimodalInputConnectManager::CreateTouchController()
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->CreateTouchController();
}
#endif // OHOS_BUILD_ENABLE_CONTROLLER_INJECT

int32_t MultimodalInputConnectManager::CreateMouseController()
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->CreateMouseController();
}

int32_t MultimodalInputConnectManager::CreateKeyboardController()
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->CreateKeyboardController();
}

int32_t MultimodalInputConnectManager::SetAnrObserver()
{
    // LCOV_EXCL_START
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetAnrObserver();
    // LCOV_EXCL_STOP
}

int32_t MultimodalInputConnectManager::GetFunctionKeyState(int32_t funcKey, bool &state)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetFunctionKeyState(funcKey, state);
}

int32_t MultimodalInputConnectManager::SetFunctionKeyState(int32_t funcKey, bool enable)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetFunctionKeyState(funcKey, enable);
}

int32_t MultimodalInputConnectManager::SetPointerLocation(int32_t x, int32_t y, int32_t displayId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetPointerLocation(x, y, displayId);
}

int32_t MultimodalInputConnectManager::GetPointerLocation(int32_t &displayId, double &displayX, double &displayY)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetPointerLocation(displayId, displayX, displayY);
}

int32_t MultimodalInputConnectManager::GetGlobalCoordinates(int32_t displayId, int32_t displayX,
    int32_t displayY, int32_t &globalX, int32_t &globalY)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        if (multimodalInputConnectService_ == nullptr) {
            MMI_HILOGE("GetGlobalCoordinates failed, multimodalInputConnectService_ is null");
            return RET_ERR;
        }
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetGlobalCoordinates(displayId, displayX, displayY, globalX, globalY);
}

bool MultimodalInputConnectManager::ConnectMultimodalInputService() __attribute__((no_sanitize("cfi")))
{
    CALL_DEBUG_ENTER;
    std::lock_guard<std::mutex> guard(lock_);
    if (multimodalInputConnectService_ != nullptr) {
        return true;
    }
    auto sm = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    CHKPF(sm);
    auto sa = sm->CheckSystemAbility(MultimodalInputConnectManager::MULTIMODAL_INPUT_CONNECT_SERVICE_ID);
    CHKPF(sa);

    std::weak_ptr<MultimodalInputConnectManager> weakPtr = shared_from_this();
    auto deathCallback = [weakPtr](const wptr<IRemoteObject> &object) {
        auto sharedPtr = weakPtr.lock();
        if (sharedPtr != nullptr) {
            sharedPtr->OnDeath(object);
        }
    };

    multimodalInputConnectRecipient_ = new (std::nothrow) MultimodalInputConnectDeathRecipient(deathCallback);
    CHKPF(multimodalInputConnectRecipient_);
    if (!sa->AddDeathRecipient(multimodalInputConnectRecipient_)) {
        MMI_HILOGE("Failed to add death recipient");
        return false;
    }
    multimodalInputConnectService_ = iface_cast<IMultimodalInputConnect>(sa);
    CHKPF(multimodalInputConnectService_);
    sptr<IRemoteObject> remoteObject = INPUT_BINDER_CLIENT_SERVICE->GetClientSrv();
    CHKPF(remoteObject);
    multimodalInputConnectService_->TransferBinderClientSrv(remoteObject);
    MMI_HILOGD("Get multimodalinput service successful");
    return true;
}

void MultimodalInputConnectManager::OnDeath(const wptr<IRemoteObject> &remoteObj)
{
    CALL_DEBUG_ENTER;
    Clean(remoteObj);
    NotifyServiceDeath();
    NotifyDeath();

    MMI_HILOGI("Service died, triggering display bind restoration");
    OnServiceDiedCallback();
}

void MultimodalInputConnectManager::Clean(const wptr<IRemoteObject> &remoteObj)
{
    std::lock_guard<std::mutex> guard(lock_);
    if (multimodalInputConnectService_ != nullptr) {
        auto serviceObj = multimodalInputConnectService_->AsObject();
        if (serviceObj != nullptr) {
            if (serviceObj != remoteObj.promote()) {
                return;
            }
            if (multimodalInputConnectRecipient_ != nullptr) {
                MMI_HILOGI("Remove death recipient on service death");
                serviceObj->RemoveDeathRecipient(multimodalInputConnectRecipient_);
            }
        }
        MMI_HILOGI("Reset proxy on service death");
        multimodalInputConnectRecipient_ = nullptr;
        multimodalInputConnectService_ = nullptr;
    }
}

void MultimodalInputConnectManager::NotifyServiceDeath()
{
    // LCOV_EXCL_START
    std::vector<std::shared_ptr<IInputServiceWatcher>> watchers;
    {
        std::lock_guard<std::mutex> guard(lock_);
        watchers.assign(watchers_.begin(), watchers_.end());
    }
    for (const auto &watcher : watchers) {
        watcher->OnServiceDied();
    }
    // LCOV_EXCL_STOP
}

void MultimodalInputConnectManager::NotifyDeath()
{
    // LCOV_EXCL_START
    CALL_DEBUG_ENTER;
    int32_t retryCount = 50;
    do {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        if (ConnectMultimodalInputService()) {
            MMI_HILOGD("Connect multimodalinput service successful");
            return;
        }
    } while (--retryCount > 0);
    // LCOV_EXCL_STOP
}

int32_t MultimodalInputConnectManager::SetMouseCaptureMode(int32_t windowId, bool isCaptureMode)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetMouseCaptureMode(windowId, isCaptureMode);
}

int32_t MultimodalInputConnectManager::AppendExtraData(const ExtraData &extraData)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->AppendExtraData(extraData);
}

int32_t MultimodalInputConnectManager::EnableCombineKey(bool enable)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->EnableCombineKey(enable);
}

int32_t MultimodalInputConnectManager::EnableInputDevice(bool enable)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->EnableInputDevice(enable);
}

int32_t MultimodalInputConnectManager::SetKeyDownDuration(const std::string &businessId, int32_t delay)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetKeyDownDuration(businessId, delay);
}

int32_t MultimodalInputConnectManager::SetTouchpadScrollSwitch(bool switchFlag)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetTouchpadScrollSwitch(switchFlag);
}

int32_t MultimodalInputConnectManager::GetTouchpadScrollSwitch(bool &switchFlag)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetTouchpadScrollSwitch(switchFlag);
}

int32_t MultimodalInputConnectManager::SetTouchpadScrollDirection(bool state)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetTouchpadScrollDirection(state);
}

int32_t MultimodalInputConnectManager::GetTouchpadScrollDirection(bool &state)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetTouchpadScrollDirection(state);
}

int32_t MultimodalInputConnectManager::SetTouchpadTapSwitch(bool switchFlag)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetTouchpadTapSwitch(switchFlag);
}

int32_t MultimodalInputConnectManager::GetTouchpadTapSwitch(bool &switchFlag)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetTouchpadTapSwitch(switchFlag);
}

int32_t MultimodalInputConnectManager::SetTouchpadPointerSpeed(int32_t speed)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetTouchpadPointerSpeed(speed);
}

int32_t MultimodalInputConnectManager::GetTouchpadPointerSpeed(int32_t &speed)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetTouchpadPointerSpeed(speed);
}

int32_t MultimodalInputConnectManager::GetTouchpadCDG(TouchpadCDG &touchpadCDG)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetTouchpadCDG(touchpadCDG);
}

int32_t MultimodalInputConnectManager::SetTouchpadPinchSwitch(bool switchFlag)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetTouchpadPinchSwitch(switchFlag);
}

int32_t MultimodalInputConnectManager::GetTouchpadPinchSwitch(bool &switchFlag)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetTouchpadPinchSwitch(switchFlag);
}

int32_t MultimodalInputConnectManager::SetTouchpadSwipeSwitch(bool switchFlag)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetTouchpadSwipeSwitch(switchFlag);
}

int32_t MultimodalInputConnectManager::GetTouchpadSwipeSwitch(bool &switchFlag)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetTouchpadSwipeSwitch(switchFlag);
}

int32_t MultimodalInputConnectManager::SetTouchpadRightClickType(int32_t type)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetTouchpadRightClickType(type);
}

int32_t MultimodalInputConnectManager::GetTouchpadRightClickType(int32_t &type)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetTouchpadRightClickType(type);
}

int32_t MultimodalInputConnectManager::SetTouchpadRotateSwitch(bool rotateSwitch)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetTouchpadRotateSwitch(rotateSwitch);
}

int32_t MultimodalInputConnectManager::GetTouchpadRotateSwitch(bool &rotateSwitch)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetTouchpadRotateSwitch(rotateSwitch);
}

int32_t MultimodalInputConnectManager::SetTouchpadDoubleTapAndDragState(bool switchFlag)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetTouchpadDoubleTapAndDragState(switchFlag);
}

int32_t MultimodalInputConnectManager::GetTouchpadDoubleTapAndDragState(bool &switchFlag)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetTouchpadDoubleTapAndDragState(switchFlag);
}

int32_t MultimodalInputConnectManager::SetShieldStatus(int32_t shieldMode, bool isShield)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetShieldStatus(shieldMode, isShield);
}

int32_t MultimodalInputConnectManager::GetShieldStatus(int32_t shieldMode, bool &isShield)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetShieldStatus(shieldMode, isShield);
}

int32_t MultimodalInputConnectManager::GetKeyState(std::vector<int32_t> &pressedKeys,
    std::map<int32_t, int32_t> &specialKeysState)
{
    std::unordered_map<int32_t, int32_t> unorderedSpecialKeysState;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    auto ret = multimodalInputConnectService->GetKeyState(pressedKeys, unorderedSpecialKeysState);
    specialKeysState.clear();
    for (const auto& [key, value] : unorderedSpecialKeysState) {
        specialKeysState[key] = value;
    }
    return ret;
}

void MultimodalInputConnectManager::AddServiceWatcher(std::shared_ptr<IInputServiceWatcher> watcher)
{
    CHKPV(watcher);
    std::lock_guard<std::mutex> guard(lock_);
    watchers_.insert(watcher);
}

void MultimodalInputConnectManager::RemoveServiceWatcher(std::shared_ptr<IInputServiceWatcher> watcher)
{
    std::lock_guard<std::mutex> guard(lock_);
    watchers_.erase(watcher);
}

int32_t MultimodalInputConnectManager::Authorize(bool isAuthorize)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->Authorize(isAuthorize);
}

int32_t MultimodalInputConnectManager::CancelInjection()
{
    // LCOV_EXCL_START
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->CancelInjection();
    // LCOV_EXCL_STOP
}

int32_t MultimodalInputConnectManager::RequestInjection(int32_t &status, int32_t &reqId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->RequestInjection(status, reqId);
}

int32_t MultimodalInputConnectManager::QueryAuthorizedStatus(int32_t &status)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->QueryAuthorizedStatus(status);
}

int32_t MultimodalInputConnectManager::HasIrEmitter(bool &hasIrEmitter)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->HasIrEmitter(hasIrEmitter);
}

int32_t MultimodalInputConnectManager::GetInfraredFrequencies(std::vector<InfraredFrequency>& requencys)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    std::vector<InfraredFrequency> infos = {};
    auto ret = multimodalInputConnectService->GetInfraredFrequencies(infos);
    for (auto& info : infos) {
        requencys.push_back(info);
    }
    return ret;
}

int32_t MultimodalInputConnectManager::TransmitInfrared(int64_t number, std::vector<int64_t>& pattern)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->TransmitInfrared(number, pattern);
}

#ifdef OHOS_BUILD_ENABLE_VKEYBOARD
int32_t MultimodalInputConnectManager::CreateVKeyboardDevice(sptr<IRemoteObject> &vkeyboardDevice)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->CreateVKeyboardDevice(vkeyboardDevice);
}
#endif // OHOS_BUILD_ENABLE_VKEYBOARD

int32_t MultimodalInputConnectManager::SetPixelMapData(int32_t infoId, void* pixelMap)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    CHKPR(pixelMap, ERR_INVALID_VALUE);
    CursorPixelMap curPixelMap {};
    curPixelMap.pixelMap = pixelMap;
    return multimodalInputConnectService->SetPixelMapData(infoId, curPixelMap);
}

int32_t MultimodalInputConnectManager::SetCurrentUser(int32_t userId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetCurrentUser(userId);
}

int32_t MultimodalInputConnectManager::SetTouchpadRawEventSwitch(bool enable)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    if (multimodalInputConnectService == nullptr) {
        MMI_HILOGE("SetTouchpadRawEventSwitch failed, multimodalInputConnectService_ is nullptr");
        return INVALID_HANDLER_ID;
    }
    int32_t ret = multimodalInputConnectService->SetTouchpadRawEventSwitch(enable);
    if (ret == RET_OK) {
        rawEventSwitchCache_.store(enable);
    }
    return ret;
}

void MultimodalInputConnectManager::RestoreRawEventSwitch()
{
    // LCOV_EXCL_START
    if (!rawEventSwitchCache_.load()) {
        return;
    }
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    if (multimodalInputConnectService == nullptr) {
        MMI_HILOGE("RestoreRawEventSwitch failed, multimodalInputConnectService_ is nullptr");
        return;
    }
    int32_t ret = multimodalInputConnectService->SetTouchpadRawEventSwitch(true);
    if (ret != RET_OK) {
        MMI_HILOGE("Failed to restore touchpad raw event switch, ret:%{public}d", ret);
        return;
    }
    MMI_HILOGI("Touchpad raw event switch restoration completed");
    // LCOV_EXCL_STOP
}

int32_t MultimodalInputConnectManager::SetTouchpadThreeFingersTapSwitch(bool switchFlag)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetTouchpadThreeFingersTapSwitch(switchFlag);
}

int32_t MultimodalInputConnectManager::GetTouchpadThreeFingersTapSwitch(bool &switchFlag)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetTouchpadThreeFingersTapSwitch(switchFlag);
}

int32_t MultimodalInputConnectManager::SetMoveEventFilters(bool flag)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetMoveEventFilters(flag);
}

#ifdef OHOS_BUILD_ENABLE_MAGICCURSOR
int32_t MultimodalInputConnectManager::GetPointerSnapshot(void *pixelMapPtr)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    CursorPixelMap curPixelMap {};
    auto ret = multimodalInputConnectService->GetPointerSnapshot(curPixelMap);
    CHKPR(curPixelMap.pixelMap, ERR_INVALID_VALUE);
    pixelMapPtr = curPixelMap.pixelMap;
    return ret;
}
#endif // OHOS_BUILD_ENABLE_MAGICCURSOR

int32_t MultimodalInputConnectManager::SetTouchpadScrollRows(int32_t rows)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetTouchpadScrollRows(rows);
}

int32_t MultimodalInputConnectManager::GetTouchpadScrollRows(int32_t &rows)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetTouchpadScrollRows(rows);
}

int32_t MultimodalInputConnectManager::AddVirtualInputDevice(std::shared_ptr<InputDevice> device, int32_t &deviceId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    CHKPR(device, ERROR_NULL_POINTER);
    return multimodalInputConnectService->AddVirtualInputDevice(*device, deviceId);
}

int32_t MultimodalInputConnectManager::RemoveVirtualInputDevice(int32_t deviceId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->RemoveVirtualInputDevice(deviceId);
}

#ifdef OHOS_BUILD_ENABLE_ANCO
int32_t MultimodalInputConnectManager::AncoAddChannel(sptr<IAncoChannel> channel)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->AncoAddChannel(channel);
}

int32_t MultimodalInputConnectManager::AncoRemoveChannel(sptr<IAncoChannel> channel)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->AncoRemoveChannel(channel);
}

int32_t MultimodalInputConnectManager::CheckKnuckleEvent(float pointX, float pointY, bool &touchType)
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->CheckKnuckleEvent(pointX, pointY, touchType);
}
#endif // OHOS_BUILD_ENABLE_ANCO

int32_t MultimodalInputConnectManager::SkipPointerLayer(bool isSkip)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SkipPointerLayer(isSkip);
}

int32_t MultimodalInputConnectManager::SetClientInfo(int32_t pid, uint64_t readThreadId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetClientInfo(pid, readThreadId);
}

int32_t MultimodalInputConnectManager::GetIntervalSinceLastInput(int64_t &timeInterval)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetIntervalSinceLastInput(timeInterval);
}

int32_t MultimodalInputConnectManager::GetLastInputEventTimeByDisplay(int32_t displayId,
    int64_t &lastInputEventTime)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetLastInputEventTimeByDisplay(displayId, lastInputEventTime);
}

int32_t MultimodalInputConnectManager::GetAllSystemHotkeys(std::vector<std::unique_ptr<KeyOption>> &keyOptions)
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    std::vector<KeyOption> keyOptionsArray;
    auto ret = multimodalInputConnectService->GetAllSystemHotkeys(keyOptionsArray);
    for (auto& opt : keyOptionsArray) {
        keyOptions.push_back(std::make_unique<KeyOption>(std::move(opt)));
    }

    return ret;
}

int32_t MultimodalInputConnectManager::SetInputDeviceEnabled(int32_t deviceId, bool enable, int32_t index)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetInputDeviceEnabled(deviceId, enable, index);
}

int32_t MultimodalInputConnectManager::DisableInputEventDispatch(bool disabled)
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->DisableInputEventDispatch(disabled);
}

int32_t MultimodalInputConnectManager::EnableInputExtension(const std::string &uuid, bool enabled)
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->EnableInputExtension(uuid, enabled);
}

int32_t MultimodalInputConnectManager::GetPluginPolicies(const std::string &uuid, int32_t &enablePolicy)
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    if (multimodalInputConnectService == nullptr) {
        MMI_HILOGE("GetPluginPolicies failed, multimodalInputConnectService_ is nullptr");
        return INVALID_HANDLER_ID;
    }
    return multimodalInputConnectService->GetPluginPolicies(uuid, enablePolicy);
}

int32_t MultimodalInputConnectManager::EnablePluginById(const std::string &uuid)
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    if (multimodalInputConnectService == nullptr) {
        MMI_HILOGE("EnablePluginById failed, multimodalInputConnectService_ is nullptr");
        return INVALID_HANDLER_ID;
    }
    return multimodalInputConnectService->EnablePluginById(uuid);
}

int32_t MultimodalInputConnectManager::DisablePluginById(const std::string &uuid)
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    if (multimodalInputConnectService == nullptr) {
        MMI_HILOGE("DisablePluginById failed, multimodalInputConnectService_ is nullptr");
        return INVALID_HANDLER_ID;
    }
    return multimodalInputConnectService->DisablePluginById(uuid);
}

int32_t MultimodalInputConnectManager::SendPluginMessage(const std::string &uuid,
    const PluginMsgParcel &msgData)
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    if (multimodalInputConnectService == nullptr) {
        MMI_HILOGE("SendPluginMessage failed, multimodalInputConnectService_ is nullptr");
        return INVALID_HANDLER_ID;
    }
    return multimodalInputConnectService->SendPluginMessage(uuid, msgData);
}

int32_t MultimodalInputConnectManager::ShiftAppPointerEvent(const ShiftWindowParam &param, bool autoGenDown)
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->ShiftAppPointerEvent(param, autoGenDown);
}

int32_t MultimodalInputConnectManager::SetCustomCursor(int32_t windowId, CustomCursor cursor, CursorOptions options,
    const sptr<IRemoteObject> &token)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    CHKPR(cursor.pixelMap, RET_ERR);
    CustomCursorParcel curParcel(cursor.pixelMap, cursor.focusX, cursor.focusY);
    CursorOptionsParcel cOptionParcel {};
    cOptionParcel.followSystem = options.followSystem;
    if (token == nullptr) {
        return multimodalInputConnectService->SetCustomCursor(windowId, curParcel, cOptionParcel);
    } else {
        return multimodalInputConnectService->SetUIExtensionCustomCursor(windowId, curParcel, cOptionParcel, token);
    }
}

int32_t MultimodalInputConnectManager::SetGlobalPriorityCursor(const CustomCursor &cursor)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    CHKPR(cursor.pixelMap, RET_ERR);
    CustomCursorParcel curParcel(cursor.pixelMap, cursor.focusX, cursor.focusY);
    return multimodalInputConnectService->SetGlobalPriorityCursor(curParcel);
}

int32_t MultimodalInputConnectManager::UnsetGlobalPriorityCursor()
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->UnsetGlobalPriorityCursor();
}

int32_t MultimodalInputConnectManager::SetMultiWindowScreenId(uint64_t screenId, uint64_t displayNodeScreenId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetMultiWindowScreenId(screenId, displayNodeScreenId);
}

int32_t MultimodalInputConnectManager::SetKnuckleSwitch(bool knuckleSwitch)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetKnuckleSwitch(knuckleSwitch);
}

int32_t MultimodalInputConnectManager::GetKnuckleSwitch(bool &knuckleSwitch)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetKnuckleSwitch(knuckleSwitch);
}

int32_t MultimodalInputConnectManager::LaunchAiScreenAbility()
{
    // LCOV_EXCL_START
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->LaunchAiScreenAbility();
    // LCOV_EXCL_STOP
}

int32_t MultimodalInputConnectManager::GetMaxMultiTouchPointNum(int32_t &pointNum)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetMaxMultiTouchPointNum(pointNum);
}

int32_t MultimodalInputConnectManager::SubscribeInputActive(int32_t subscribeId, int64_t interval)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SubscribeInputActive(subscribeId, interval);
}

int32_t MultimodalInputConnectManager::UnsubscribeInputActive(int32_t subscribeId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->UnsubscribeInputActive(subscribeId);
}

int32_t MultimodalInputConnectManager::SetMouseAccelerateMotionSwitch(int32_t deviceId, bool enable)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetMouseAccelerateMotionSwitch(deviceId, enable);
}

int32_t MultimodalInputConnectManager::SwitchScreenCapturePermission(uint32_t permissionType, bool enable)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SwitchScreenCapturePermission(permissionType, enable);
}

int32_t MultimodalInputConnectManager::ClearMouseHideFlag(int32_t eventId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->ClearMouseHideFlag(eventId);
}

int32_t MultimodalInputConnectManager::QueryPointerRecord(
    int32_t count, std::vector<std::shared_ptr<PointerEvent>> &pointerList)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->QueryPointerRecord(count, pointerList);
}

int32_t MultimodalInputConnectManager::AddKeyEventHook(int32_t &hookId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->AddKeyEventHook(hookId);
}

int32_t MultimodalInputConnectManager::RemoveKeyEventHook(int32_t hookId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->RemoveKeyEventHook(hookId);
}

int32_t MultimodalInputConnectManager::DispatchToNextHandler(int32_t eventId)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->DispatchToNextHandler(eventId);
}

int32_t MultimodalInputConnectManager::NotifyHookEventResult(int32_t eventId, HookEventType hookEventType,
    bool isConsumed)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->NotifyHookEventResult(eventId, hookEventType, isConsumed);
}

int32_t MultimodalInputConnectManager::GetExternalObject(
    const std::string &pluginName, sptr<IRemoteObject> &pluginRemoteStub)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetExternalObject(pluginName, pluginRemoteStub);
}

int32_t MultimodalInputConnectManager::AddInputEventHook(HookEventType hookEventType)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->AddInputEventHook(hookEventType);
}

int32_t MultimodalInputConnectManager::RemoveInputEventHook(HookEventType hookEventType)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->RemoveInputEventHook(hookEventType);
}

int32_t MultimodalInputConnectManager::CheckHookPermission()
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->CheckHookPermission();
}

int32_t MultimodalInputConnectManager::SetKeyStatusRecord(bool enable, int32_t timeout)
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetKeyStatusRecord(enable, timeout);
}

int32_t MultimodalInputConnectManager::GetCurrentCursorInfo(bool& visible, PointerStyle& pointerStyle)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetCurrentCursorInfo(visible, pointerStyle);
}

int32_t MultimodalInputConnectManager::GetUserDefinedCursorPixelMap(void *pixelMapPtr)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    CHKPR(pixelMapPtr, ERROR_NULL_POINTER);
    std::shared_ptr<Media::PixelMap> *newPixelMapPtr = static_cast<std::shared_ptr<Media::PixelMap> *>(pixelMapPtr);
    return multimodalInputConnectService->GetUserDefinedCursorPixelMap(*newPixelMapPtr);
}

int32_t MultimodalInputConnectManager::IsPointerInit(bool &status)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->IsPointerInit(status);
}

#ifdef OHOS_BUILD_ENABLE_ANCO_GAME_EVENT_MAPPING
int32_t MultimodalInputConnectManager::ControlMouseEventToAnco(int32_t windowId, bool enable)
{
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        CHKPR(multimodalInputConnectService_, INVALID_HANDLER_ID);
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->ControlMouseEventToAnco(windowId, enable);
}
#endif // OHOS_BUILD_ENABLE_ANCO_GAME_EVENT_MAPPING

int32_t MultimodalInputConnectManager::DeliverNonce(const std::string &nonce)
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        if (multimodalInputConnectService_ == nullptr) {
            MMI_HILOGE("MultimodalInputConnectService_ is nullptr");
            return INVALID_HANDLER_ID;
        }
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->DeliverNonce(nonce);
}

int32_t MultimodalInputConnectManager::RedispatchInputEvent(std::shared_ptr<PointerEvent> pointerEvent)
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        if (multimodalInputConnectService_ == nullptr) {
            MMI_HILOGE("MultimodalInputConnectService_ is nullptr");
            return INVALID_HANDLER_ID;
        }
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->RedispatchInputEvent(*pointerEvent);
}

int32_t MultimodalInputConnectManager::SetMouseScrollDirection(bool state)
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        if (multimodalInputConnectService_ == nullptr) {
            MMI_HILOGE("MultimodalInputConnectService_ is nullptr");
            return INVALID_HANDLER_ID;
        }
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->SetMouseScrollDirection(state);
}

int32_t MultimodalInputConnectManager::GetMouseScrollDirection(bool &state)
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        if (multimodalInputConnectService_ == nullptr) {
            MMI_HILOGE("MultimodalInputConnectService_ is nullptr");
            return INVALID_HANDLER_ID;
        }
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->GetMouseScrollDirection(state);
}

int32_t MultimodalInputConnectManager::UpdateUIExtensionInfo(const std::vector<UIExtensionInfo> &uiExtensionInfos)
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        if (multimodalInputConnectService_ == nullptr) {
            MMI_HILOGE("MultimodalInputConnectService_ is nullptr");
            return INVALID_HANDLER_ID;
        }
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    return multimodalInputConnectService->UpdateUIExtensionInfo(uiExtensionInfos);
}

void MultimodalInputConnectManager::OnServiceDiedCallback()
{
    CALL_DEBUG_ENTER;
    sptr<IMultimodalInputConnect> multimodalInputConnectService = nullptr;
    {
        std::lock_guard<std::mutex> guard(lock_);
        if (multimodalInputConnectService_ == nullptr) {
            MMI_HILOGE("MultimodalInputConnectService_ is nullptr");
            return;
        }
        multimodalInputConnectService = multimodalInputConnectService_;
    }
    std::unordered_map<int32_t, int32_t> displayBindCache;
    {
        std::lock_guard<std::mutex> guard(displayBindMutex_);
        displayBindCache = displayBindCache_;
    }
    for (const auto& [deviceId, displayId] : displayBindCache) {
        std::string msg;
        int32_t ret = multimodalInputConnectService->SetDisplayBind(deviceId, displayId, msg);
        if (ret != RET_OK) {
            MMI_HILOGE("Failed to restore bind for deviceId:%{public}d, ret:%{public}d", deviceId, ret);
        }
    }
    MMI_HILOGI("Display bind relationships restoration completed");
}

void MultimodalInputConnectManager::CacheDisplayBindRelationship(int32_t deviceId, int32_t displayId)
{
    CALL_DEBUG_ENTER;
    std::lock_guard<std::mutex> lock(displayBindMutex_);
    displayBindCache_[deviceId] = displayId;
    MMI_HILOGI("Cached display bind: deviceId:%{public}d, displayId:%{public}d", deviceId, displayId);
}
} // namespace MMI
} // namespace OHOS
