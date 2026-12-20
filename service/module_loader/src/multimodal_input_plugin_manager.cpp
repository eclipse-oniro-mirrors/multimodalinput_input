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

#include <iostream>
#include <memory>
#include <filesystem>
#include <algorithm>
#include <vector>

#include "multimodal_input_plugin_manager.h"

#include "message_parcel.h"

#include "app_mgr_client.h"
#include "cJSON.h"
#include "ffrt.h"
#include "dfx_hisysevent.h"
#include "i_input_event_handler.h"
#include "input_event_handler.h"
#include "input_windows_manager.h"
#include "key_monitor_manager.h"
#include "plugin_lifecycle.h"
#include "libinput.h"
#include "touch_event_normalize.h"
#include "mmi_log.h"
#include "input_device_manager.h"
#include "account_manager.h"
#include "common_event_data.h"
#include "bytrace_adapter.h"
#include "i_setting_manager.h"
#include "util.h"
#include "setting_datashare.h"
#include "system_ability_definition.h"
#include "cursor_drawing_component.h"
#include "parameters.h"

#undef MMI_LOG_DOMAIN
#define MMI_LOG_DOMAIN MMI_LOG_SERVER
#undef MMI_LOG_TAG
#define MMI_LOG_TAG "MultiModalInputPluginManager"

namespace OHOS {
namespace MMI {
namespace {
const char *FILE_EXTENSION = ".so";
const char *FOLDER_PATH = "/system/lib64/multimodalinput/autorun";
const char DYNAMIC_FOLDER_PATH[] { "/system/lib64/multimodalinput/dynamic" };
const char PLUGIN_CONFIG_FILE[] { "etc/multimodalinput/multimodal_input_plugins_config.json" };
const int32_t TIMEOUT_US = 300;
const int32_t TIMEOUT_USE_EVENT_US = 2500;
const int32_t MAX_TIMER = 3;
const std::string EDM_ADMIN_PLUGIN_UUID { "A1B2C3D4-E5F6-7890-ABCD-EF1234567890" };
const int32_t EDM_ADMIN_PLUGIN_UID { 6696 };
const std::string PARAM_EDM_ENABLE { "persist.edm.edm_enable" };
} // namespace

bool InputPluginManager::PluginConfig::IsValid() const
{
    if ((uuid_.empty()) || (name_.empty())) {
        return false;
    }
    // Mode/directory consistency: a declared plugin must be deployed in the
    // directory its mode implies (autorun → autorun folder scanned by Init,
    // dynamic → dynamic folder loaded on enable). A mismatch is rejected at
    // config-parse time, so undeclared or misdeployed plugins never enter
    // the new-API domain (spec EX-8).
    std::filesystem::path pluginPath;
    if (mode_ == "autorun") {
        pluginPath = FOLDER_PATH;
    } else if (mode_ == "dynamic") {
        pluginPath = DYNAMIC_FOLDER_PATH;
    } else {
        return false;
    }
    pluginPath /= name_;

    std::error_code ec;
    return std::filesystem::exists(pluginPath, ec);
}

InputPluginManager::~InputPluginManager()
{
    // LCOV_EXCL_START
    for (auto &[name, plugin] : dynamicPlugins_) {
        plugin->UnInit();
    }
    dynamicPlugins_.clear();
    plugins_.clear();
    if (instance_ != nullptr) {
        instance_ = nullptr;
    }
    MMI_HILOGI("~InputPluginManager");
    // LCOV_EXCL_STOP
}

InputPluginManager* InputPluginManager::GetInstance(const std::string &directory)
{
    std::call_once(init_flag_, [directory] {
        if (instance_ == nullptr) {
            MMI_HILOGI("New InputPluginManager");
            std::string dir = directory.empty() ? FOLDER_PATH : directory;
            instance_ = new InputPluginManager(dir);
        }
    });
    return instance_;
}

void InputPluginManager::AttachDelegateInterface(std::shared_ptr<IDelegateInterface> delegate)
{
    delegate_ = delegate;
    MMI_HILOGI("InputPluginManager attached delegate interface");
}

int32_t InputPluginManager::PostSyncTask(const DTaskCallback &cb)
{
    auto delegate = delegate_.lock();
    CHKPR(delegate, RET_ERR);
    return delegate->OnPostSyncTask(cb);
}

int32_t InputPluginManager::Init(UDSServer& udsServer)
{
    CALL_DEBUG_ENTER;
    udsServer_ = &udsServer;
    LoadPluginConfig();

    DIR *dir = opendir(directory_.c_str());
    if (!dir) {
        MMI_HILOGE("Failed to open error:%{private}s", strerror(errno));
        return RET_OK;
    }
    struct dirent *entry;
    while ((entry = readdir(dir)) != nullptr) {
        if ((entry->d_type != DT_REG) ||
            (std::string(entry->d_name) == ".") ||
            (std::string(entry->d_name) == "..")) {
            continue;
        }

        std::string path = directory_ + "/" + entry->d_name;
        if (path.length() >= strlen(FILE_EXTENSION) &&
            path.substr(path.size() - strlen(FILE_EXTENSION)) == FILE_EXTENSION) {
            auto plugin = LoadPlugin(path);
            if (plugin != nullptr) {
                AddPluginToStages(plugin);
                AddCallbackToPlugin(plugin);
                // Z plan: declared autorun plugins enter the new API domain
                // (autorunPlugins_ + state write-back) on the Init scan.
                RegisterAutorunPlugin(entry->d_name, plugin);
            }
        }
    }
    closedir(dir);
    PrintPlugins();
    CheckAndLoadEdmPluginAtStartup();
    return RET_OK;
}

void InputPluginManager::CheckAndLoadEdmPluginAtStartup()
{
    CALL_DEBUG_ENTER;
    if (OHOS::system::GetBoolParameter(PARAM_EDM_ENABLE, false)) {
        MMI_HILOGI("EDM Admin is enabled at startup");
        EnableEdmPlugin();
    } else {
        MMI_HILOGD("EDM Admin is not enabled at startup");
    }
}

void InputPluginManager::EnableEdmPlugin()
{
    CALL_DEBUG_ENTER;
    MMI_HILOGI("Enabling EDM Admin plugin");
    LoadDynamicPlugin(EDM_ADMIN_PLUGIN_UID, EDM_ADMIN_PLUGIN_UUID);
}

void InputPluginManager::DisableEdmPlugin()
{
    CALL_DEBUG_ENTER;
    MMI_HILOGI("Disabling EDM Admin plugin");
    UnloadDynamicPlugin(EDM_ADMIN_PLUGIN_UID, EDM_ADMIN_PLUGIN_UUID);
}

std::shared_ptr<InputPlugin> InputPluginManager::LoadPlugin(const std::string &path)
{
    CALL_DEBUG_ENTER;
    std::filesystem::path realPath { path };
    if (realPath.has_parent_path()) {
        std::error_code ec {};
        realPath = std::filesystem::canonical(realPath, ec);
        if (ec) {
            MMI_HILOGE("'%{private}s' is not real", path.c_str());
            return nullptr;
        }
    }

    void *handle = dlopen(realPath.string().c_str(), RTLD_LAZY);
    if (!handle) {
        MMI_HILOGE("Failed to load directory: %{private}s", dlerror());
        return nullptr;
    }

    std::shared_ptr<InputPlugin> cPin = std::make_shared<InputPlugin>(handle);
    if (!cPin) {
        dlclose(handle);
        return nullptr;
    }

    InitPlugin func = reinterpret_cast<InitPlugin>(dlsym(handle, "InitPlugin"));
    if (!func) {
        MMI_HILOGE("Failed to find symbol InitPlugin in: %{private}s", dlerror());
        return nullptr;
    }

    cPin->unintPlugin_ = reinterpret_cast<UnintPlugin>(dlsym(handle, "UnintPlugin"));
    if (!cPin->unintPlugin_) {
        MMI_HILOGE("Failed to find symbol UnintPlugin in: %{private}s", dlerror());
        return nullptr;
    }
    std::shared_ptr<IInputPlugin> iPin;
    int32_t ret = func(cPin, iPin);
    if (ret != 0 || !iPin) {
        MMI_HILOGE("Failed to InitPlugin plugin.");
        return nullptr;
    }
    ret = cPin->Init(iPin);
    if (ret != 0) {
        MMI_HILOGE("Failed to Init plugin.");
        return nullptr;
    }
    return cPin;
}

void InputPluginManager::AddPluginToStages(const std::shared_ptr<IPluginContext> &cPin)
{
    if (cPin == nullptr) {
        return;
    }
    auto iPin = cPin->GetPlugin();
    if (iPin == nullptr) {
        return;
    }
    for (const auto& stage : iPin->GetStages()) {
        auto result = plugins_.insert({stage, {cPin}});
        if (!result.second) {
            auto it = std::lower_bound(result.first->second.begin(), result.first->second.end(), cPin,
                [](const std::shared_ptr<IPluginContext> &a, const std::shared_ptr<IPluginContext> &b) {
                    return a->GetPriority() < b->GetPriority();
                });
            result.first->second.insert(it, cPin);
        }
    }
}

void InputPluginManager::PrintPlugins()
{
    // LCOV_EXCL_START
    for (const auto &stagePlugins : plugins_) {
        MMI_HILOGI("InputPluginManager InputPluginStage : %{public}d", stagePlugins.first);
        for (const auto &plugin : stagePlugins.second) {
            MMI_HILOGI("InputPluginManager : name:%{public}s prio_:%{public}d",
                plugin->GetName().c_str(), plugin->GetPriority());
        }
    }
    // LCOV_EXCL_STOP
}

void InputPluginManager::PluginAssignmentCallBack(
    std::function<void(PluginEventType, int64_t)> callback, InputPluginStage stage)
{
    CALL_DEBUG_ENTER;
    auto it = plugins_.find(stage);
    if (it == plugins_.end()) {
        MMI_HILOGI("plugins_ not stage:%{public}d.", stage);
        return;
    }
    for (auto &plugin : it->second) {
        plugin->SetCallback(callback);
    }
}

bool InputPluginManager::HasStagePlugins(InputPluginStage stage) const
{
    auto it = plugins_.find(stage);
    return (it != plugins_.end()) && !it->second.empty();
}

PluginResult InputPluginManager::ProcessEvent(
    PluginEventType event, std::shared_ptr<IPluginContext> iplugin, std::shared_ptr<IPluginData> data)
{
    int64_t beginTime = GetSysClockTime();
    std::string msg = "PluginManager::ProcessEvent, plugin Name is: ";
    msg += iplugin->GetName();
    BytraceAdapter::MMIServiceTraceStart(BytraceAdapter::MMI_THREAD_LOOP_DEPTH_THREE, msg);
    PluginResult result = std::visit(
        overloaded{
            [data, iplugin](libinput_event* evt) { return iplugin->HandleEvent(evt, data); },
            [data, iplugin](std::shared_ptr<PointerEvent> evt) { return iplugin->HandleEvent(evt, data); },
            [data, iplugin](std::shared_ptr<AxisEvent> evt) { return iplugin->HandleEvent(evt, data); },
            [data, iplugin](std::shared_ptr<KeyEvent> evt) { return iplugin->HandleEvent(evt, data); }
        }, event);
    BytraceAdapter::MMIServiceTraceStop();
    int64_t endTime = GetSysClockTime();
    int64_t lostTime = endTime - beginTime;
    int32_t timeout = result == PluginResult::UseNoNeedReissue ? TIMEOUT_USE_EVENT_US : TIMEOUT_US;
    if (lostTime >= timeout) {
        MMI_HILOGW("iplugin timeout name:%{public}s ,endTime:%{public}" PRId64 ",lostTime:%{public}" PRId64,
            iplugin->GetName().c_str(), endTime, lostTime);
        auto session = std::make_shared<UDSSession>(iplugin->GetName(), -1, -1, -1, ::getpid());
        DfxHisysevent::ApplicationBlockInput(session);
    }
    return result;
}

int32_t InputPluginManager::DoHandleEvent(
    PluginEventType event, std::shared_ptr<IPluginData> data, IPluginContext* iplugin)
{
    CALL_DEBUG_ENTER;
    InputPluginStage stage = data->stage;
    if (checkPluginEventNull(event)) {
        return RET_NOTDO;
    }
    auto it = plugins_.find(stage);
    if (it == plugins_.end()) {
        return RET_NOTDO;
    }

    auto &plugins = it->second;
    auto start_plugin = plugins.begin();
    if (iplugin != nullptr) {
        auto cur_plugin = std::find_if(plugins.begin(), plugins.end(),
            [iplugin](const std::shared_ptr<IPluginContext> &plugin) { return plugin.get() == iplugin; });
        if (cur_plugin == plugins.end()) {
            return RET_NOTDO;
        }
        start_plugin = std::next(cur_plugin);
    }
    PluginResult result;
    for (auto pluginIt = start_plugin; pluginIt != plugins.end(); ++pluginIt) {
        if ((*pluginIt) == nullptr) {
            continue;
        }
        result = ProcessEvent(event, *pluginIt, data);
        if (result == PluginResult::UseNeedReissue) {
            if (IntermediateEndEvent(event)) {
                MMI_HILOGE("pluginIt is intermediate or end event");
                continue;
            }
            return RET_DO;
        } else if (result == PluginResult::UseNoNeedReissue) {
            return RET_DO;
        } else if (result == PluginResult::Error) {
            MMI_HILOGE("pluginIt err name:%{public}s", (*pluginIt)->GetName().c_str());
        }
    }
    return RET_NOTDO;
}

int32_t InputPluginManager::HandleEvent(PluginEventType event, std::shared_ptr<IPluginData> data)
{
    return DoHandleEvent(event, data, nullptr);
}

// LIBINPUT_EVENT_TABLET_TOOL_BUTTON、LIBINPUT_EVENT_TABLET_PAD_BUTTON、LIBINPUT_EVENT_TABLET_PAD_KEY
// These few existence termination events are currently not used and will be supplemented after use
bool InputPluginManager::IntermediateEndEvent(PluginEventType pluginEvent)
{
    auto event = std::get_if<libinput_event*>(&pluginEvent);
    if (!event) {
        return false;
    }
    const libinput_event_type type = libinput_event_get_type(*event);
    switch (type) {
        case LIBINPUT_EVENT_POINTER_MOTION:
        case LIBINPUT_EVENT_POINTER_MOTION_ABSOLUTE:
        case LIBINPUT_EVENT_POINTER_AXIS:
        case LIBINPUT_EVENT_POINTER_SCROLL_FINGER:
        case LIBINPUT_EVENT_POINTER_SCROLL_CONTINUOUS:
        case LIBINPUT_EVENT_POINTER_MOTION_TOUCHPAD:
        case LIBINPUT_EVENT_POINTER_SCROLL_FINGER_END:
        case LIBINPUT_EVENT_JOYSTICK_AXIS:
        case LIBINPUT_EVENT_TOUCH_UP:
        case LIBINPUT_EVENT_TOUCH_MOTION:
        case LIBINPUT_EVENT_TOUCH_CANCEL:
        case LIBINPUT_EVENT_TOUCHPAD_UP:
        case LIBINPUT_EVENT_TOUCHPAD_MOTION:
        case LIBINPUT_EVENT_TABLET_TOOL_AXIS:
        case LIBINPUT_EVENT_TABLET_PAD_RING:
        case LIBINPUT_EVENT_TABLET_PAD_STRIP:
        case LIBINPUT_EVENT_GESTURE_SWIPE_UPDATE:
        case LIBINPUT_EVENT_GESTURE_SWIPE_END:
        case LIBINPUT_EVENT_GESTURE_PINCH_UPDATE:
        case LIBINPUT_EVENT_GESTURE_PINCH_END:
        case LIBINPUT_EVENT_GESTURE_HOLD_END:
            return true;
        case LIBINPUT_EVENT_KEYBOARD_KEY: {
            struct libinput_event_keyboard *keyboardEvent = libinput_event_get_keyboard_event(*event);
            CHKPR(keyboardEvent, false);
            return libinput_event_keyboard_get_key_state(keyboardEvent) == LIBINPUT_KEY_STATE_RELEASED;
        }
        case LIBINPUT_EVENT_POINTER_BUTTON:
        case LIBINPUT_EVENT_POINTER_TAP:
        case LIBINPUT_EVENT_POINTER_BUTTON_TOUCHPAD: {
            auto touchpadButtonEvent = libinput_event_get_pointer_event(*event);
            CHKPR(touchpadButtonEvent, false);
            return libinput_event_pointer_get_button_state(touchpadButtonEvent) == LIBINPUT_BUTTON_STATE_RELEASED;
        }
        case LIBINPUT_EVENT_JOYSTICK_BUTTON: {
            auto rawBtnEvent = libinput_event_get_joystick_button_event(*event);
            CHKPR(rawBtnEvent, false);
            return libinput_event_joystick_button_get_key_state(rawBtnEvent) == LIBINPUT_BUTTON_STATE_RELEASED;
        }
        case LIBINPUT_EVENT_TABLET_TOOL_PROXIMITY: {
            auto tabletEvent = libinput_event_get_tablet_tool_event(*event);
            CHKPR(tabletEvent, false);
            return libinput_event_tablet_tool_get_proximity_state(tabletEvent) ==
                   LIBINPUT_TABLET_TOOL_PROXIMITY_STATE_OUT;
        }
        case LIBINPUT_EVENT_TABLET_TOOL_TIP: {
            auto tabletEvent = libinput_event_get_tablet_tool_event(*event);
            CHKPR(tabletEvent, false);
            return libinput_event_tablet_tool_get_tip_state(tabletEvent) == LIBINPUT_TABLET_TOOL_TIP_UP;
        }
        default:
            break;
    }
    return false;
}

void InputPluginManager::LoadPluginConfig()
{
    CALL_DEBUG_ENTER;
    auto result = LoadConfig(PLUGIN_CONFIG_FILE,
        [this](const char *cfgPath, cJSON *jsonCfg) {
            return ParsePluginConfig(cfgPath, jsonCfg);
        });
    if (!result) {
        MMI_HILOGW("Failed to load plugin config from %{private}s", PLUGIN_CONFIG_FILE);
    }
}

bool InputPluginManager::ParsePluginConfig(const char *cfgPath, cJSON *jsonCfg)
{
    cJSON *plugins = cJSON_GetObjectItemCaseSensitive(jsonCfg, "input_plugins");
    if ((plugins == nullptr) || !cJSON_IsArray(plugins)) {
        MMI_HILOGE("No 'input_plugins' array in config");
        return false;
    }
    int32_t count = cJSON_GetArraySize(plugins);
    for (int32_t index = 0; index < count; ++index) {
        cJSON *item = cJSON_GetArrayItem(plugins, index);
        if (item == nullptr) {
            continue;
        }
        ParsePluginItem(item);
    }
    return true;
}

bool InputPluginManager::ReadStringField(cJSON *obj, const char *field, std::string &out)
{
    cJSON *json = cJSON_GetObjectItemCaseSensitive(obj, field);
    if ((json == nullptr) || !cJSON_IsString(json)) {
        MMI_HILOGE("Invalid or missing '%{public}s' field", field);
        return false;
    }
    char *str = cJSON_GetStringValue(json);
    if ((str == nullptr) || (std::strlen(str) == 0)) {
        MMI_HILOGE("Invalid or empty '%{public}s' value", field);
        return false;
    }
    out = str;
    return true;
}

bool InputPluginManager::ReadNumberField(cJSON *obj, const char *field, int32_t &out)
{
    cJSON *json = cJSON_GetObjectItemCaseSensitive(obj, field);
    if ((json == nullptr) || !cJSON_IsNumber(json)) {
        MMI_HILOGE("Invalid or missing '%{public}s' field", field);
        return false;
    }
    out = static_cast<int32_t>(cJSON_GetNumberValue(json));
    return true;
}

bool InputPluginManager::ParsePluginItem(cJSON *item)
{
    PluginConfig config {};
    if (!ReadStringField(item, "uuid", config.uuid_)) {
        return false;
    }
    if (!ReadNumberField(item, "uid", config.uid_)) {
        return false;
    }
    if (!ReadStringField(item, "name", config.name_)) {
        return false;
    }
    if (!ReadStringField(item, "mode", config.mode_)) {
        return false;
    }
    if (!config.IsValid()) {
        MMI_HILOGE("Invalid plugin config: uuid=%{private}s", config.uuid_.c_str());
        return false;
    }
    if (pluginConfigs_.find(config.uuid_) != pluginConfigs_.end()) {
        MMI_HILOGE("Duplicate plugin uuid: %{private}s", config.uuid_.c_str());
        return false;
    }
    MMI_HILOGI("Plugin config: uuid=%{private}s, uid=%{private}d, name=%{private}s, mode=%{public}s",
        config.uuid_.c_str(), config.uid_, config.name_.c_str(), config.mode_.c_str());
    pluginConfigs_[config.uuid_] = config;
    return true;
}

bool InputPluginManager::IsAuthorizedCaller(int32_t uid) const
{
    // Caller-level gate: authorized means "declared as the owning uid of at
    // least one plugin config" (pluginConfigs_ is read-only post-Init, so
    // the scan is a cheap const lookup over a handful of entries).
    for (const auto &item : pluginConfigs_) {
        if (item.second.uid_ == uid) {
            return true;
        }
    }
    return false;
}

InputPluginManager::PluginConfig* InputPluginManager::FindPluginConfig(const std::string &uuid)
{
    auto it = pluginConfigs_.find(uuid);
    if (it == pluginConfigs_.end()) {
        return nullptr;
    }
    return &it->second;
}

int32_t InputPluginManager::LoadDynamicPlugin(int32_t uid, const std::string &uuid,
    const std::shared_ptr<LoadSession> &session)
{
    CALL_DEBUG_ENTER;
    if (uuid.empty()) {
        MMI_HILOGE("Plugin uuid is empty");
        return PARAM_INPUT_INVALID;
    }
    // Legacy channel keeps its historical error-code semantics (BR-9):
    // param validation first — an undeclared uuid stays PARAM_INPUT_INVALID
    // for any caller; the per-plugin uid match below still rejects
    // unauthorized callers on declared plugins (AC-B3.1 core case).
    auto config = FindPluginConfig(uuid);
    if (config == nullptr) {
        MMI_HILOGE("Plugin config not found for uuid: %{private}s", uuid.c_str());
        return PARAM_INPUT_INVALID;
    }
    if (config->uid_ != uid) {
        MMI_HILOGE("Permission denied: uid=%{private}d, required=%{private}d", uid, config->uid_);
        return ERROR_NO_PERMISSION;
    }

    auto it = dynamicPlugins_.find(uuid);
    if (it != dynamicPlugins_.end()) {
        MMI_HILOGI("Plugin %{private}s already loaded", uuid.c_str());
        return RET_OK;
    }

    std::error_code ec {};
    std::filesystem::path pluginPath { DYNAMIC_FOLDER_PATH };
    pluginPath /= config->name_;

    if (!std::filesystem::exists(pluginPath, ec)) {
        MMI_HILOGE("Plugin file not found: %{private}s", pluginPath.string().c_str());
        return PARAM_INPUT_INVALID;
    }

    // Shared load base for both channels (design D-01: no parallel enable
    // path). A null session keeps the legacy fire-and-forget semantics; a
    // session carries the two-stage promise through to OnPluginLoaded.
    ffrt::submit([delegate = delegate_.lock(), uuid, pluginPath, session] {
        auto pluginMgr = InputPluginManager::GetInstance();
        if (pluginMgr == nullptr) {
            MMI_HILOGE("InputPluginManager is null");
            if (session != nullptr) {
                session->Settle(PARAM_INPUT_INVALID);
            }
            return;
        }
        if (pluginMgr->loading_.load()) {
            if (session != nullptr) {
                // New channel only: repost to the main thread (in-flight
                // state is main-thread data) and settle "in progress".
                delegate->OnPostSyncTask([pluginMgr, uuid, session]() {
                    pluginMgr->ClearInFlight(uuid);
                    session->Settle(ERR_PLUGIN_STATE_INVALID);
                    return RET_OK;
                });
            }
            return; // legacy channel keeps silent skip
        }

        pluginMgr->loading_.store(true);
        pluginMgr->LoadPluginAsync(delegate, uuid, pluginPath.string(), session);
        pluginMgr->loading_.store(false);
    });
    return RET_OK;
}

void InputPluginManager::LoadPluginAsync(std::shared_ptr<IDelegateInterface> delegate,
    const std::string &uuid, const std::string &pluginPath,
    const std::shared_ptr<LoadSession> &session)
{
    if (delegate == nullptr) {
        MMI_HILOGE("No delegate attached");
        if (session != nullptr) {
            session->Settle(PARAM_INPUT_INVALID);
        }
        return;
    }

    MMI_HILOGI("Start loading plugin (uuid:%{private}s, name:%{private}s)", uuid.c_str(), pluginPath.c_str());
    auto plugin = LoadPlugin(pluginPath);
    if (plugin == nullptr) {
        MMI_HILOGE("Failed to load dynamic plugin: %{private}s", uuid.c_str());
        // Legacy channel keeps fire-and-forget (null session); the new channel
        // reposts to the main thread for in-flight cleanup and error settle.
        if (session != nullptr) {
            delegate->OnPostSyncTask([this, uuid, session]() {
                ClearInFlight(uuid);
                session->Settle(PARAM_INPUT_INVALID);
                return RET_OK;
            });
        }
        return;
    }

    delegate->OnPostSyncTask([this, uuid, plugin, session]() {
        OnPluginLoaded(uuid, plugin, session);
        return RET_OK;
    });
}

void InputPluginManager::OnPluginLoaded(const std::string &uuid, std::shared_ptr<InputPlugin> plugin,
    const std::shared_ptr<LoadSession> &session)
{
    MMI_HILOGI("Dynamic plugin %{private}s loaded successfully", uuid.c_str());
    AddPluginToStages(plugin);
    AddCallbackToPlugin(plugin);
    dynamicPlugins_[uuid] = plugin;
    // Write-back point 2 (main thread): covers both channels — the legacy
    // path passes a null session, the new channel settles the promise here.
    TransitionState(uuid, PluginState::ENABLED);
    inFlightPlugins_.erase(uuid);
    if (session != nullptr) {
        session->Settle(RET_OK);
    }
    PrintPlugins();
}

void InputPluginManager::AddCallbackToPlugin(const std::shared_ptr<IPluginContext> &cPin)
{
    if (cPin == nullptr) {
        MMI_HILOGE("cPin is null");
        return;
    }
    auto iPin = cPin->GetPlugin();
    if (iPin == nullptr) {
        MMI_HILOGE("iPin is null");
        return;
    }
    for (const auto& stage : iPin->GetStages()) {
        if (stage != InputPluginStage::INPUT_BEFORE_LIBINPUT_ADAPTER_ON_EVENT) {
            continue;
        }
        auto callback = [](PluginEventType pluginEvent, int64_t frameTime) {
            auto event = std::get_if<libinput_event*>(&pluginEvent);
            if (!event) return;
            InputHandler->OnEvent(static_cast<void *>(*event), frameTime);
        };
        cPin->SetCallback(callback);
        return;
    }
}

int32_t InputPluginManager::GetPluginPolicy(int32_t uid, const std::string &uuid, int32_t &enablePolicy)
{
    CALL_DEBUG_ENTER;
    if (uuid.empty()) {
        MMI_HILOGE("Plugin uuid is empty");
        return PARAM_INPUT_INVALID;
    }
    if (!IsAuthorizedCaller(uid)) {
        MMI_HILOGE("Caller uid=%{private}d is not authorized for any plugin", uid);
        return ERROR_NO_PERMISSION;
    }
    auto config = FindPluginConfig(uuid);
    if (config == nullptr) {
        MMI_HILOGE("Plugin config not found for uuid: %{private}s", uuid.c_str());
        return PARAM_INPUT_INVALID;
    }
    if (config->uid_ != uid) {
        MMI_HILOGE("Permission denied: uid=%{private}d, required=%{private}d", uid, config->uid_);
        return ERROR_NO_PERMISSION;
    }
    enablePolicy = (config->mode_ == "autorun") ? static_cast<int32_t>(IPlugin::EnablePolicy::AUTO)
        : static_cast<int32_t>(IPlugin::EnablePolicy::MANUAL);
    MMI_HILOGI("GetPluginPolicy uuid:%{private}s, policy:%{public}d", uuid.c_str(), enablePolicy);
    return RET_OK;
}

int32_t InputPluginManager::TransitionState(const std::string &uuid, PluginState target)
{
    auto it = pluginStates_.find(uuid);
    PluginState current = (it == pluginStates_.end()) ? PluginState::DISABLED : it->second;
    if (current == target) {
        MMI_HILOGI("Plugin %{private}s state already %{public}d (idempotent)", uuid.c_str(),
            static_cast<int32_t>(target));
        return RET_OK;
    }
    if ((target == PluginState::ENABLED && current != PluginState::DISABLED) ||
        (target == PluginState::DISABLED && current != PluginState::ENABLED)) {
        MMI_HILOGE("Plugin %{private}s illegal transition %{public}d->%{public}d", uuid.c_str(),
            static_cast<int32_t>(current), static_cast<int32_t>(target));
        return ERR_PLUGIN_STATE_INVALID;
    }
    pluginStates_[uuid] = target;
    MMI_HILOGI("Plugin %{private}s state transitioned to %{public}d", uuid.c_str(),
        static_cast<int32_t>(target));
    return RET_OK;
}

void InputPluginManager::RegisterAutorunPlugin(const std::string &soName,
    const std::shared_ptr<InputPlugin> &plugin)
{
    // Z plan write point: only the Init full-scan path writes here, matching
    // the so file name against declared mode==autorun configs. Undeclared
    // plugins never enter the new API domain (legacy GetExternalObject world).
    if (soName.empty() || plugin == nullptr) {
        return;
    }
    for (auto &item : pluginConfigs_) {
        const auto &cfg = item.second;
        if (cfg.mode_ != "autorun" || cfg.name_ != soName) {
            continue;
        }
        if (autorunPlugins_.find(item.first) == autorunPlugins_.end()) {
            autorunPlugins_[item.first] = plugin;
            pluginStates_[item.first] = PluginState::ENABLED; // write-back point 1 (Init)
            MMI_HILOGI("Registered autorun plugin uuid:%{private}s, so:%{private}s",
                item.first.c_str(), soName.c_str());
        }
    }
}

std::shared_ptr<InputPlugin> InputPluginManager::FindLoadedPlugin(const std::string &uuid)
{
    // Single delivery lookup guard (dlclose safety boundary): dynamic first
    // (hot path), then declared autorun. A miss means "route unreachable".
    auto it = dynamicPlugins_.find(uuid);
    if (it != dynamicPlugins_.end()) {
        return it->second;
    }
    auto it2 = autorunPlugins_.find(uuid);
    if (it2 != autorunPlugins_.end()) {
        return it2->second;
    }
    return nullptr;
}

void InputPluginManager::ClearInFlight(const std::string &uuid)
{
    inFlightPlugins_.erase(uuid);
}

int32_t InputPluginManager::EnablePluginById(int32_t uid, const std::string &uuid,
    const std::shared_ptr<std::promise<int32_t>> &result)
{
    CALL_DEBUG_ENTER;
    auto settle = [&result](int32_t code) {
        if (result != nullptr) {
            result->set_value(code);
        }
        return code;
    };
    if (uuid.empty()) {
        return settle(PARAM_INPUT_INVALID);
    }
    if (!IsAuthorizedCaller(uid)) {
        MMI_HILOGE("Caller uid=%{private}d is not authorized for any plugin", uid);
        return settle(ERROR_NO_PERMISSION);
    }
    auto config = FindPluginConfig(uuid);
    if (config == nullptr) {
        MMI_HILOGE("Plugin config not found for uuid: %{private}s", uuid.c_str());
        return settle(PARAM_INPUT_INVALID);
    }
    if (config->mode_ == "autorun") {
        // Autorun control ops are auth-exempt (spec BR-4/AC-N2.3: state-machine
        // short-circuit precedes the per-plugin uid match — both ops are
        // side-effect-free for autorun: Enable is idempotent RET_OK, Disable
        // is rejected), EXCEPT when the config declares no uid at all: such
        // a plugin is outside the whole new-API domain (BR-4 closure).
        if (config->uid_ <= 0) {
            MMI_HILOGE("Autorun plugin %{private}s declares no uid: new API closed for it",
                uuid.c_str());
            return settle(ERROR_NO_PERMISSION);
        }
        if (FindLoadedPlugin(uuid) == nullptr) {
            // Declared autorun but not loaded by Init: the so is not deployed
            // in the autorun directory (mode/directory mismatch) — reject.
            MMI_HILOGE("Autorun plugin %{private}s not loaded at init (deployment mismatch)",
                uuid.c_str());
            return settle(PARAM_INPUT_INVALID);
        }
        return settle(RET_OK); // already loaded by Init — idempotent
    }
    if (config->uid_ != uid) {
        MMI_HILOGE("Permission denied: uid=%{private}d, required=%{private}d", uid, config->uid_);
        return settle(ERROR_NO_PERMISSION);
    }
    // Loaded = Enabled, idempotent (covers both channels: legacy loads land in
    // the same tables via the OnPluginLoaded write-back point).
    if (FindLoadedPlugin(uuid) != nullptr) {
        return settle(RET_OK);
    }
    if (inFlightPlugins_.find(uuid) != inFlightPlugins_.end()) {
        MMI_HILOGI("Plugin %{private}s operation in flight", uuid.c_str());
        return settle(ERR_PLUGIN_STATE_INVALID);
    }

    std::error_code ec {};
    std::filesystem::path pluginPath { DYNAMIC_FOLDER_PATH };
    pluginPath /= config->name_;
    if (!std::filesystem::exists(pluginPath, ec)) {
        MMI_HILOGE("Plugin file not found: %{private}s", pluginPath.string().c_str());
        return settle(PARAM_INPUT_INVALID);
    }

    // Stage 1 ends here: in-flight set, then delegate the load to the shared
    // base (LoadDynamicPlugin is the single ffrt submit path — design D-01:
    // no parallel enable path). The session settles the result promise when
    // the registration stage lands back on the main thread.
    auto delegate = delegate_.lock();
    if (delegate == nullptr) {
        // No main-thread repost channel: fail fast before touching in-flight.
        return settle(PARAM_INPUT_INVALID);
    }
    inFlightPlugins_.insert(uuid);
    auto session = std::make_shared<LoadSession>();
    session->result = result;
    session->settled = std::make_shared<std::atomic_bool>(false);
    int32_t ret = LoadDynamicPlugin(uid, uuid, session);
    if (ret != RET_OK) {
        // Synchronous base failure (pre-checked condition raced, e.g. the
        // plugin got loaded between the two checks): settle with the real
        // code so the binder thread does not wait 5s for a dead promise,
        // and clear in-flight here (we are on the main thread).
        session->Settle(ret);
        ClearInFlight(uuid);
    }
    return ret;
}

int32_t InputPluginManager::DisablePluginById(int32_t uid, const std::string &uuid)
{
    CALL_DEBUG_ENTER;
    if (uuid.empty()) {
        return PARAM_INPUT_INVALID;
    }
    if (!IsAuthorizedCaller(uid)) {
        MMI_HILOGE("Caller uid=%{private}d is not authorized for any plugin", uid);
        return ERROR_NO_PERMISSION;
    }
    auto config = FindPluginConfig(uuid);
    if (config == nullptr) {
        MMI_HILOGE("Plugin config not found for uuid: %{private}s", uuid.c_str());
        return PARAM_INPUT_INVALID;
    }
    if (config->mode_ == "autorun") {
        // Auth-exempt autorun short-circuit (spec BR-4/AC-N2.3): precedes the
        // per-plugin uid match; Disable on an always-loaded plugin is a pure
        // state rejection. A config with no uid closes the whole new-API
        // domain for the plugin (BR-4 closure).
        if (config->uid_ <= 0) {
            MMI_HILOGE("Autorun plugin %{private}s declares no uid: new API closed for it",
                uuid.c_str());
            return ERROR_NO_PERMISSION;
        }
        MMI_HILOGE("Cannot disable autorun plugin %{private}s", uuid.c_str());
        return ERR_PLUGIN_STATE_INVALID;
    }
    if (config->uid_ != uid) {
        MMI_HILOGE("Permission denied: uid=%{private}d, required=%{private}d", uid, config->uid_);
        return ERROR_NO_PERMISSION;
    }
    if (inFlightPlugins_.find(uuid) != inFlightPlugins_.end()) {
        MMI_HILOGI("Plugin %{private}s operation in flight", uuid.c_str());
        return ERR_PLUGIN_STATE_INVALID;
    }
    auto it = dynamicPlugins_.find(uuid);
    if (it == dynamicPlugins_.end()) {
        MMI_HILOGI("Plugin %{private}s already disabled (idempotent)", uuid.c_str());
        return RET_OK;
    }
    // Single stage on the main thread: unstage + UnInit (dlclose ownership
    // constraint — event handling on the main thread calls plugin code).
    auto &plugin = it->second;
    RemovePluginFromStages(plugin);
    // Order: UnInit first (UnintPlugin is the plugin's contractual
    // thread-stop barrier), then cleanup — a plugin thread still running
    // before UnintPlugin returns would race the id vectors otherwise.
    plugin->UnInit();
    plugin->CleanupFrameworkResources();
    dynamicPlugins_.erase(it);
    TransitionState(uuid, PluginState::DISABLED); // write-back point 3
    MMI_HILOGI("Plugin %{private}s disabled by new channel", uuid.c_str());
    PrintPlugins();
    return RET_OK;
}

int32_t InputPluginManager::SendPluginMessage(int32_t uid, const std::string &uuid,
    const AppExecFwk::PacMap &msgData, const sptr<IRemoteObject> &msgReply)
{
    CALL_DEBUG_ENTER;
    if (uuid.empty()) {
        return ERR_PLUGIN_MESSAGE_SEND_FAILED;
    }
    if (!IsAuthorizedCaller(uid)) {
        MMI_HILOGE("Caller uid=%{private}d is not authorized for any plugin", uid);
        return ERROR_NO_PERMISSION;
    }
    auto config = FindPluginConfig(uuid);
    if (config == nullptr) {
        MMI_HILOGE("Plugin config not found for uuid: %{private}s", uuid.c_str());
        return ERR_PLUGIN_MESSAGE_SEND_FAILED;
    }
    if (config->uid_ != uid) {
        MMI_HILOGE("Permission denied: uid=%{private}d, required=%{private}d", uid, config->uid_);
        // Spec AC-N2.2/EX-3: auth failure returns ERROR_NO_PERMISSION for all
        // four gated operations (GetPlugin/Enable/Disable/SendMessage, BR-4);
        // ERR_PLUGIN_MESSAGE_SEND_FAILED is reserved for routing/forwarding.
        return ERROR_NO_PERMISSION;
    }
    // Delivery lookup guard (dlclose safety boundary): never bypass with a
    // cached callback pointer — an unloaded plugin's code is gone.
    auto plugin = FindLoadedPlugin(uuid);
    if (plugin == nullptr) {
        MMI_HILOGE("Plugin %{private}s not loaded (route unreachable)", uuid.c_str());
        return ERR_PLUGIN_MESSAGE_SEND_FAILED;
    }
    return plugin->DeliverMessage(msgData, msgReply);
}

int32_t InputPluginManager::UnloadDynamicPlugin(int32_t uid, const std::string &uuid)
{
    CALL_DEBUG_ENTER;
    if (uuid.empty()) {
        MMI_HILOGE("Plugin uuid is empty");
        return PARAM_INPUT_INVALID;
    }
    // Legacy channel keeps its historical error-code semantics (BR-9),
    // same as LoadDynamicPlugin above.
    auto config = FindPluginConfig(uuid);
    if (config == nullptr) {
        MMI_HILOGE("Plugin config not found for uuid: %{private}s", uuid.c_str());
        return PARAM_INPUT_INVALID;
    }
    if (config->uid_ != uid) {
        MMI_HILOGE("Permission denied: uid=%{private}d, required=%{private}d", uid, config->uid_);
        return ERROR_NO_PERMISSION;
    }
    auto it = dynamicPlugins_.find(uuid);
    if (it == dynamicPlugins_.end()) {
        MMI_HILOGW("Dynamic plugin %{private}s not found", uuid.c_str());
        return RET_ERR;
    }
    auto &plugin = it->second;
    RemovePluginFromStages(plugin);
    // Same ordering as the new channel: UnInit (thread-stop barrier) before
    // cleanup — see DisablePluginById.
    plugin->UnInit();
    plugin->CleanupFrameworkResources();
    dynamicPlugins_.erase(it);
    // State-mirror write-back (point 3, shared by BOTH unload channels):
    // best-effort only — legacy return value and table behavior stay
    // untouched (BR-9); the observable source of truth is the load tables.
    (void)TransitionState(uuid, PluginState::DISABLED);
    MMI_HILOGI("Dynamic plugin %{private}s unloaded successfully", uuid.c_str());
    PrintPlugins();
    return RET_OK;
}

void InputPluginManager::RemovePluginFromStages(const std::shared_ptr<IPluginContext> &plugin)
{
    if (plugin == nullptr) {
        MMI_HILOGE("Plugin is nullptr");
        return;
    }
    for (auto &[stage, pluginList] : plugins_) {
        pluginList.remove_if([&plugin](const std::shared_ptr<IPluginContext> &item) {
            return (item.get() == plugin.get());
        });
    }
    RemoveDisplayCallbacksOf(plugin.get());
}

int32_t InputPluginManager::GetExternalObject(const std::string &pluginName, sptr<IRemoteObject> &pluginRemoteStub)
{
    MMI_HILOGD("Get stub from plugin: %{public}s start", pluginName.c_str());
    std::list<std::shared_ptr<IPluginContext>> allPluginList;
    for (auto &[stage, inputPluginList] : plugins_) {
        std::copy(inputPluginList.begin(), inputPluginList.end(), std::back_inserter(allPluginList));
    }
    std::list<std::shared_ptr<IPluginContext>>::iterator pluginIt =
        std::find_if(allPluginList.begin(), allPluginList.end(),
            [pluginName](std::shared_ptr<IPluginContext> iplugin) {
                return iplugin->GetPlugin()->GetName() == pluginName;
            });
    if (pluginIt == allPluginList.end()) {
        MMI_HILOGE("Get plugin stub failed due to there is no plugin named: %{public}s", pluginName.c_str());
        return ERROR_NULL_POINTER;
    }

    pluginRemoteStub = (*pluginIt)->GetPlugin()->GetExternalObject();
    if (!pluginRemoteStub) {
        MMI_HILOGE("Plugin named: %{public}s is not initialized", pluginName.c_str());
        return ERROR_NULL_POINTER;
    }
    return RET_OK;
}

std::shared_ptr<IPluginData> InputPluginManager::GetPluginDataFromLibInput(libinput_event* event)
{
    std::shared_ptr<IPluginData> data = std::make_shared<IPluginData>();
    auto touch = libinput_event_get_touch_event(event);
    if (!touch) {
        return data;
    }
    auto& libInputData = data->libInputEventData;
    libInputData.orientation = libinput_event_touch_get_orientation(touch);
    libInputData.toolType = libinput_event_touch_get_tool_type(touch);
    auto device = libinput_event_get_device(event);
    if (!device) {
        return data;
    }
    libInputData.deviceName = libinput_device_get_name(device);
    return data;
}

UDSServer* InputPluginManager::GetUdsServer()
{
    return udsServer_;
}

void InputPluginManager::HandleMonitorStatus(bool monitorStatus, const std::string &monitorType)
{
    CALL_DEBUG_ENTER;
    MMI_HILOGI("The monitorStatus:%{public}d, monitorType:%{public}s",
        monitorStatus, monitorType.c_str());
    auto it = plugins_.find(InputPluginStage::INPUT_BEFORE_KEYCOMMAND);
    if (it == plugins_.end()) {
        MMI_HILOGE("plugins_ not stage:%{public}d", InputPluginStage::INPUT_BEFORE_KEYCOMMAND);
        return;
    }
    for (auto &plugin : it->second) {
        if (plugin != nullptr) {
            plugin->HandleMonitorStatus(monitorStatus, monitorType);
        }
    }
}

bool InputPluginManager::HandleShortcutKey(const ShortcutKey &key)
{
    CALL_DEBUG_ENTER;
    IShortcutKey shortcutKey {
        .preKeys = key.preKeys,
        .finalKey = key.finalKey,
        .keyDownDuration = key.keyDownDuration,
        .triggerType = key.triggerType,
    };
    return ProcessShortcutKey(shortcutKey);
}

bool InputPluginManager::HandleShortcutKey(const KeyOption &option)
{
    CALL_DEBUG_ENTER;
    IShortcutKey shortcutKey {
        .preKeys = option.GetPreKeys(),
        .finalKey = option.GetFinalKey(),
        .keyDownDuration = option.GetFinalKeyDownDuration(),
        .triggerType = (option.IsFinalKeyDown() ? KeyEvent::KEY_ACTION_DOWN : KeyEvent::KEY_ACTION_UP),
    };
    return ProcessShortcutKey(shortcutKey);
}

bool InputPluginManager::ProcessShortcutKey(const IShortcutKey &shortcutKey)
{
    CALL_DEBUG_ENTER;
    for (const auto &[pluginStage, inputPluginList] : plugins_) {
        bool isConsumed = std::any_of(inputPluginList.begin(), inputPluginList.end(),
            [&shortcutKey](const std::shared_ptr<IPluginContext> &pluginContext) {
                if (pluginContext == nullptr) {
                    return false;
                }
                const auto &plugin = pluginContext->GetPlugin();
                if (plugin == nullptr) {
                    return false;
                }
                return plugin->HandleShortcutKey(shortcutKey);
            });
        if (isConsumed) {
            MMI_HILOGI("ShortcutKey is consumed by plugin");
            return true;
        }
    }
    MMI_HILOGD("ShortcutKey is not consumed by plugin");
    return false;
}

bool InputPluginManager::HandleSequenceKeys(const Sequence &sequence)
{
    CALL_DEBUG_ENTER;
    std::vector<ISequenceKey> sequenceKeys;
    sequenceKeys.reserve(sequence.sequenceKeys.size());
    for (const auto &key : sequence.sequenceKeys) {
        sequenceKeys.push_back({
            .keyCode = key.keyCode,
            .keyAction = key.keyAction,
            .actionTime = key.actionTime,
            .delay = key.delay,
        });
    }
    return ProcessSequenceKeys(sequenceKeys);
}

bool InputPluginManager::ProcessSequenceKeys(const std::vector<ISequenceKey> &sequenceKeys)
{
    CALL_DEBUG_ENTER;
    for (const auto &[pluginStage, inputPluginList] : plugins_) {
        bool isConsumed = std::any_of(inputPluginList.begin(), inputPluginList.end(),
            [&sequenceKeys](const std::shared_ptr<IPluginContext> &pluginContext) {
                if (pluginContext == nullptr) {
                    return false;
                }
                const auto &plugin = pluginContext->GetPlugin();
                if (plugin == nullptr) {
                    return false;
                }
                return plugin->HandleSequenceKeys(sequenceKeys);
            });
        if (isConsumed) {
            MMI_HILOGI("SequenceKeys is consumed by plugin");
            return true;
        }
    }
    MMI_HILOGD("SequenceKeys is not consumed by plugin");
    return false;
}

int32_t InputPlugin::Init(std::shared_ptr<IInputPlugin> pin)
{
    name_ = pin->GetName();
    prio_ = pin->GetPriority();
    stages_ = pin->GetStages();
    if (stages_.empty()) {
        MMI_HILOGE("Plugin returns empty stages.");
        return RET_ERR;
    }
    stage_ = stages_[0];
    plugin_ = pin;
    return RET_OK;
}

void InputPlugin::UnInit()
{
    // LCOV_EXCL_START
    CHKPV(plugin_);
    MMI_HILOGI("InputPlugin UnInit Start name:%{public}s.", name_.c_str());
    // UnintPlugin is the plugin's contractual thread-stop barrier: run it
    // first, then null the message callback so the clear is final against
    // registrations made by a still-running plugin thread. Must precede
    // dlclose (the target dangles after unload).
    if (unintPlugin_) {
        unintPlugin_(plugin_);
    }
    messageCallback_ = nullptr;
    // LCOV_EXCL_STOP
}

void InputPlugin::CleanupFrameworkResources()
{
    // Runtime-unload-only (see header); must run BEFORE UnInit/dlclose.
    for (int32_t id : timerIds_) {
        TimerMgr->RemoveTimer(id, name_);
    }
    timerIds_.clear();
    if (ACCOUNT_MGR != nullptr) {
        for (int32_t id : commonEventCallbackIds_) {
            ACCOUNT_MGR->UnRegisterCommonEventCallback(id);
        }
    }
    commonEventCallbackIds_.clear();
#ifdef OHOS_BUILD_ENABLE_KEY_PRESSED_HANDLER
    if (KEY_MONITOR_MGR != nullptr) {
        for (int32_t id : keyMonitorCallbackIds_) {
            KEY_MONITOR_MGR->UnregisterKeyMonitorCallback(id);
        }
    }
    keyMonitorCallbackIds_.clear();
#endif
}

int32_t InputPlugin::RegisterMessageCallback(const IPluginContext::PluginMessageCallback &callback)
{
    if (callback == nullptr) {
        MMI_HILOGE("Message callback is null");
        return PARAM_INPUT_INVALID;
    }
    messageCallback_ = callback;
    return RET_OK;
}

int32_t InputPlugin::DeliverMessage(const AppExecFwk::PacMap &data, const sptr<IRemoteObject> &reply)
{
    // Called on the main thread (same thread as HandleEvent): plugin callbacks
    // have no concurrency with event processing. Unregistered callback means
    // "plugin does not support messages".
    if (messageCallback_ == nullptr) {
        MMI_HILOGD("Plugin %{public}s has no message callback", name_.c_str());
        return ERR_PLUGIN_MESSAGE_SEND_FAILED;
    }
    messageCallback_(data, reply);
    return RET_OK;
}

int32_t InputPlugin::SendPluginMessage(const sptr<IRemoteObject> &target, const AppExecFwk::PacMap &data)
{
    // Plugin -> business side: oneway binder forwarding over the OnMessage
    // wire convention. Return means "submitted", not "executed" (dumb pipe).
    if (target == nullptr) {
        MMI_HILOGE("SendPluginMessage target is null");
        return ERR_PLUGIN_MESSAGE_SEND_FAILED;
    }
    MessageParcel parcel;
    if (!parcel.WriteParcelable(&data)) {
        MMI_HILOGE("Write message data failed");
        return ERR_PLUGIN_MESSAGE_SEND_FAILED;
    }
    MessageParcel reply;
    MessageOption option(MessageOption::TF_ASYNC);
    int32_t ret = target->SendRequest(static_cast<uint32_t>(IMessageBroker::MESSAGE_TRANSACT_CODE),
        parcel, reply, option);
    if (ret != ERR_NONE) {
        MMI_HILOGE("Forward message failed, ret:%{public}d", ret);
        return ERR_PLUGIN_MESSAGE_SEND_FAILED;
    }
    MMI_HILOGD("Forwarded message from plugin %{public}s", name_.c_str());
    return RET_OK;
}

int32_t InputPlugin::GetWindowTypeById(int32_t windowId, int32_t displayId, int32_t &windowType)
{
    if (WIN_MGR == nullptr) {
        MMI_HILOGE("Window manager is null");
        return RET_ERR;
    }
    // Pure lookup of the WMS-assigned value; GetWindowAndDisplayInfo covers
    // main windows and UIExtension sub-windows of the display with no
    // dispatch-ability filters (metadata semantics).
    std::optional<WindowInfo> info = WIN_MGR->GetWindowAndDisplayInfo(windowId, displayId);
    if (!info) {
        MMI_HILOGE("Window not found, windowId:%{public}d, displayId:%{public}d", windowId, displayId);
        return PARAM_INPUT_INVALID;
    }
    windowType = info->windowType;
    return RET_OK;
}

void InputPlugin::DispatchEvent(PluginEventType pluginEvent, int64_t frameTime)
{
    std::shared_ptr<IPluginData> data = std::make_shared<IPluginData>();
    data->frameTime = frameTime;
    data->stage = stage_;
    int32_t result = InputPluginManager::GetInstance()->DoHandleEvent(pluginEvent, data, this);
    if (result == RET_NOTDO) {
        CHKPV(callback_);
        callback_(pluginEvent, frameTime);
    }
}

void InputPlugin::DispatchEvent(PluginEventType pluginEvent, InputDispatchStage stage)
{
    std::shared_ptr<IInputEventHandler> eventHandler = nullptr;
    switch (stage) {
        case InputDispatchStage::Filter: {
#if defined(OHOS_BUILD_ENABLE_POINTER) || defined(OHOS_BUILD_ENABLE_TOUCH)
            eventHandler = InputHandler->GetFilterHandler();
            break;
#endif
        }
        case InputDispatchStage::Intercept: {
#ifdef OHOS_BUILD_ENABLE_INTERCEPTOR
            eventHandler = InputHandler->GetInterceptorHandler();
            break;
#endif
        }
        case InputDispatchStage::KeyCommand: {
#ifdef OHOS_BUILD_ENABLE_KEYBOARD
            eventHandler = InputHandler->GetKeyCommandHandler();
            break;
#endif
        }
        case InputDispatchStage::Monitor: {
#ifdef OHOS_BUILD_ENABLE_MONITOR
            eventHandler = InputHandler->GetMonitorHandler();
            break;
#endif
        }
        case InputDispatchStage::InputActiveSubscriber: {
            eventHandler = InputHandler->GetInputActiveSubscriberHandler();
            break;
        }
        default: {
            MMI_HILOGD("Abnormal input dispatch stage");
            return;
        }
    }

    if (eventHandler) {
        std::visit(overloaded{
        [&eventHandler](std::shared_ptr<KeyEvent> evt) { return eventHandler->HandleKeyEvent(evt); },
        [&eventHandler](std::shared_ptr<PointerEvent> evt) { return eventHandler->HandlePointerEvent(evt); },
        [](libinput_event* evt) { return; },
        [](std::shared_ptr<AxisEvent> evt) { return; }
        }, pluginEvent);
    }
}

void InputPlugin::DispatchEvent(NetPacket& pkt, int32_t pid)
{
    auto session = InputPluginManager::GetInstance()->GetUdsServer()->GetSessionByPid(pid);
    if (!session) {
        MMI_HILOGE("Get session from uds server failed when plugin dispatch event");
        return;
    }
    if (!session->SendMsg(pkt)) {
        MMI_HILOGE("Send message to pid: %{public}d failed, errCode: %{public}d", pid, MSG_SEND_FAIL);
    }
}

void InputPlugin::NotifyInputActive(std::shared_ptr<KeyEvent> keyEvent)
{
    if (keyEvent == nullptr) {
        MMI_HILOGE("keyEvent is null");
        return;
    }
    auto handler = InputHandler->GetInputActiveSubscriberHandler();
    if (handler == nullptr) {
        MMI_HILOGE("handler is null");
        return;
    }
    handler->NotifyInputActive(keyEvent);
}

void InputPlugin::NotifyInputActive(std::shared_ptr<PointerEvent> pointerEvent)
{
    if (pointerEvent == nullptr) {
        MMI_HILOGE("pointerEvent is null");
        return;
    }
    auto handler = InputHandler->GetInputActiveSubscriberHandler();
    if (handler == nullptr) {
        MMI_HILOGE("handler is null");
        return;
    }
    handler->NotifyInputActive(pointerEvent);
}

PluginResult InputPlugin::HandleEvent(libinput_event *event, std::shared_ptr<IPluginData> data)
{
    CHKPR(plugin_, PluginResult::NotUse);
    return plugin_->HandleEvent(event, data);
}

PluginResult InputPlugin::HandleEvent(std::shared_ptr<PointerEvent> pointerEvent, std::shared_ptr<IPluginData> data)
{
    CHKPR(plugin_, PluginResult::NotUse);
    return plugin_->HandleEvent(pointerEvent, data);
}

PluginResult InputPlugin::HandleEvent(std::shared_ptr<KeyEvent> keyEvent, std::shared_ptr<IPluginData> data)
{
    CHKPR(plugin_, PluginResult::NotUse);
    return plugin_->HandleEvent(keyEvent, data);
}

PluginResult InputPlugin::HandleEvent(std::shared_ptr<AxisEvent> axisEvent, std::shared_ptr<IPluginData> data)
{
    CHKPR(plugin_, PluginResult::NotUse);
    return plugin_->HandleEvent(axisEvent, data);
}

int32_t InputPlugin::AddTimer(std::function<void()> func, int32_t intervalMs, int32_t repeatCount)
{
    if (timerCnt_ >= MAX_TIMER) {
        return RET_ERR;
    }
    int32_t timerId = TimerMgr->AddTimerInternal(intervalMs, repeatCount, func, name_);
    if (timerId != -1) {
        timerCnt_++;
        timerIds_.push_back(timerId);
    }
    return timerId;
}

int32_t InputPlugin::RemoveTimer(int32_t id)
{
    int32_t result = TimerMgr->RemoveTimer(id, name_);
    if (timerCnt_ > 0) {
        timerCnt_--;
    }
    timerIds_.erase(std::remove(timerIds_.begin(), timerIds_.end(), id), timerIds_.end());
    return result;
}

std::string InputPlugin::GetName()
{
    return name_;
}

int32_t InputPlugin::GetPriority()
{
    return prio_;
}

void InputPlugin::SetCallback(std::function<void(PluginEventType, int64_t)> callback)
{
    callback_ = callback;
}

std::shared_ptr<IInputPlugin> InputPlugin::GetPlugin()
{
    return plugin_;
}

InputPlugin::InputPlugin(void *handle)
    : handle_(handle) {}

InputPlugin::~InputPlugin()
{
    // LCOV_EXCL_START
    // Reset every member that references plugin-.so code BEFORE dlclose:
    // member destructors run after this body, so a live plugin_ would
    // destroy the plugin object (control-block vtable and derived dtor
    // live in the .so) after the code is unmapped — same for std::function
    // members holding plugin-side targets. plugin_ goes first: its dtor may
    // still call ctx APIs, and the resets below catch re-registrations.
    plugin_.reset();
    unintPlugin_ = nullptr;
    messageCallback_ = nullptr;
    callback_ = nullptr;
    // Cleanup all observers before destruction
    {
        std::lock_guard<std::mutex> lock(observersMutex_);
        for (auto& [id, entry] : observers_) {
            if (entry.observer != nullptr && IsDataShareReady()) {
                auto& settingHelper = SettingDataShare::GetInstance(MULTIMODAL_INPUT_SERVICE_ID);
                settingHelper.UnregisterObserver(entry.observer, entry.uri);
            }
        }
        observers_.clear();
    }

    if (handle_ != nullptr) {
        dlclose(handle_);
        handle_ = nullptr;
    }
    MMI_HILOGI("~InputPlugin");
    // LCOV_EXCL_STOP
}

void InputPlugin::HandleMonitorStatus(bool monitorStatus, const std::string &monitorType)
{
    CHKPV(plugin_);
    MMI_HILOGI("The monitorStatus:%{public}d, monitorType:%{public}s",
        monitorStatus, monitorType.c_str());
    return plugin_->HandleMonitorStatus(monitorStatus, monitorType);
}

std::string InputPlugin::GetFocusedAppInfo()
{
    auto appMgrClient = DelayedSingleton<AppExecFwk::AppMgrClient>::GetInstance();
    if (!appMgrClient) {
        MMI_HILOGE("Get app manager client faield");
        return "";
    }
    int32_t appPid = WIN_MGR->GetFocusPid();
    if (appPid == -1) {
        MMI_HILOGE("Window manager get focused pid failed");
        return "";
    }

    AppExecFwk::RunningProcessInfo info;
    int32_t res = appMgrClient->GetRunningProcessInfoByPid(static_cast<pid_t>(appPid), info);
    if (res != RET_OK) {
        MMI_HILOGE("Get Running Process info by pid:%{private}d faied", appPid);
        return "";
    }
    return info.processName_;
}

bool InputPlugin::IsFingerPressed() const
{
    if (TOUCH_EVENT_HDR == nullptr) {
        return false;
    }
    return TOUCH_EVENT_HDR->IsFingerPressed();
}

const ISessionHandlerCollection *InputPlugin::GetMonitorCollection() const
{
#ifdef OHOS_BUILD_ENABLE_MONITOR
    if (InputHandler != nullptr) {
        auto eventMonitorHandler_ = InputHandler->GetMonitorHandler();
        if (eventMonitorHandler_ != nullptr) {
            return eventMonitorHandler_->GetMonitorCollection();
        }
    }
#endif // OHOS_BUILD_ENABLE_MONITOR
    return nullptr;
}

int32_t InputPlugin::GetFocusedPid() const
{
    if (WIN_MGR == nullptr) {
        return -1;
    }
    return WIN_MGR->GetFocusPid();
}

bool InputPlugin::AttachDeviceObserver(const std::shared_ptr<IDeviceObserver> &observer)
{
    if (INPUT_DEV_MGR == nullptr) {
        MMI_HILOGE("Input device manager is null");
        return false;
    }
    if (observer == nullptr) {
        MMI_HILOGE("observer is null");
        return false;
    }
    INPUT_DEV_MGR->Attach(observer);
    return true;
}

bool InputPlugin::DetachDeviceObserver(const std::shared_ptr<IDeviceObserver> &observer)
{
    if (INPUT_DEV_MGR == nullptr) {
        MMI_HILOGE("Input device manager is null");
        return false;
    }
    if (observer == nullptr) {
        MMI_HILOGE("observer is null");
        return false;
    }
    INPUT_DEV_MGR->Detach(observer);
    return true;
}

int32_t InputPlugin::GetCurrentAccountId() const
{
    if (ACCOUNT_MGR == nullptr) {
        MMI_HILOGE("Get account manager failed");
        return RET_ERR;
    }
    return ACCOUNT_MGR->GetCurrentAccountId();
}

int32_t InputPlugin::RegisterCommonEventCallback(
    const std::function<void(const EventFwk::CommonEventData &)> &callback)
{
    if (ACCOUNT_MGR == nullptr) {
        MMI_HILOGE("Get account manager failed");
        return RET_ERR;
    }
    int32_t callbackId = ACCOUNT_MGR->RegisterCommonEventCallback(callback);
    if (callbackId >= 0) {
        commonEventCallbackIds_.push_back(callbackId);
    }
    return callbackId;
}

bool InputPlugin::UnRegisterCommonEventCallback(int32_t callbackId)
{
    if (ACCOUNT_MGR == nullptr) {
        MMI_HILOGE("Get account manager failed");
        return false;
    }
    return ACCOUNT_MGR->UnRegisterCommonEventCallback(callbackId);
}

bool InputPlugin::GetSettingValue(const std::string& uri, const std::string& key, std::string& value)
{
    if (uri.empty() || key.empty()) {
        MMI_HILOGE("Invalid parameters: uri or key is empty");
        return false;
    }
    if (!IsDataShareReady()) {
        MMI_HILOGE("DatsShare is not ready");
        return false;
    }
    auto& settingHelper = SettingDataShare::GetInstance(MULTIMODAL_INPUT_SERVICE_ID);
    ErrCode ret = settingHelper.GetStringValue(key, value, uri);
    if (ret != ERR_OK) {
        MMI_HILOGW("Failed to get setting value for key: %{public}s, ret=%{public}d", key.c_str(), ret);
        return false;
    }
    return true;
}

int32_t InputPlugin::RegisterSettingObserver(const std::string& uri, const std::string& key,
    std::function<void(const std::string&)> callback)
{
    // Validate parameters
    if (uri.empty() || key.empty() || !callback) {
        MMI_HILOGE("Invalid parameters: uri or key is empty, or callback is null");
        return static_cast<int32_t>(ObserverError::INVALID_PARAM);
    }
    MMI_HILOGI("Plugin '%{public}s' registering observer: uri=%{public}s, key=%{public}s",
               name_.c_str(), uri.c_str(), key.c_str());
    if (!IsDataShareReady()) {
        MMI_HILOGE("DatsShare is not ready");
        return RET_ERR;
    }
    // Create observer
    auto& settingHelper = SettingDataShare::GetInstance(MULTIMODAL_INPUT_SERVICE_ID);
    sptr<SettingObserver> observer = settingHelper.CreateObserver(key, callback);
    if (observer == nullptr) {
        MMI_HILOGE("Failed to create observer for key: %{public}s", key.c_str());
        return static_cast<int32_t>(ObserverError::CREATE_FAILED);
    }

    // Register observer with DataShare
    ErrCode ret = settingHelper.RegisterObserver(observer, uri);
    if (ret != ERR_OK) {
        MMI_HILOGE("Failed to register observer with DataShare, error=%{public}d", ret);
        return static_cast<int32_t>(ObserverError::REGISTER_FAILED);
    }
    int32_t observerId;
    {
        std::lock_guard<std::mutex> lock(observersMutex_);

        if (nextObserverId_ < 0) {
            MMI_HILOGW("Observer ID overflow detected, resetting to 1");
            nextObserverId_ = 1;
        }
        observerId = nextObserverId_++;
        observers_[observerId] = {observer, uri};
    }

    MMI_HILOGI("Plugin '%{public}s' registered observer successfully, ID=%{public}d",
               name_.c_str(), observerId);
    return observerId;
}

bool InputPlugin::UnregisterSettingObserver(int32_t observerId)
{
    if (observerId < 0) {
        MMI_HILOGE("Invalid observer ID: %{public}d", observerId);
        return false;
    }
    if (!IsDataShareReady()) {
        MMI_HILOGE("DatsShare is not ready");
        return false;
    }
    ObserverEntry entry;
    {
        std::lock_guard<std::mutex> lock(observersMutex_);
        auto it = observers_.find(observerId);
        if (it == observers_.end()) {
            MMI_HILOGW("Observer ID not found: %{public}d", observerId);
            return false;
        }
        entry = it->second;
        observers_.erase(it);
    }

    auto& settingHelper = SettingDataShare::GetInstance(MULTIMODAL_INPUT_SERVICE_ID);
    ErrCode ret = settingHelper.UnregisterObserver(entry.observer, entry.uri);
    if (ret != ERR_OK) {
        MMI_HILOGW("Failed to unregister observer ID=%{public}d from DataShare, error=%{public}d",
                   observerId, ret);
        return false;
    }
    MMI_HILOGI("Plugin '%{public}s' unregistered observer ID=%{public}d successfully",
        name_.c_str(), observerId);
    return true;
}

bool InputPlugin::IsDataShareReady()
{
    auto settingMgr = INPUT_SETTING_MANAGER;
    if (settingMgr == nullptr) {
        MMI_HILOGE("Setting manager is null");
        return false;
    }
    return settingMgr->IsDatabaseReady();
}

void InputPlugin::HideMouseCursorTemporary()
{
    MMI_HILOGD("hide mouse in stylus mouse mode");
    auto& instance = CursorDrawingComponent::GetInstance();
    if (instance.GetMouseDisplayState()) {
        instance.SetMouseDisplayState(false);
    }
}

int32_t InputPlugin::CalculateTipPoint(libinput_event *event, int32_t &displayId, PhysicalCoordinate &coord)
{
    if (event == nullptr) {
        MMI_HILOGE("event is invalid");
        return RET_ERR;
    }
    libinput_event_tablet_tool *toolEvent = nullptr;
    toolEvent = libinput_event_get_tablet_tool_event(event);
    if (toolEvent == nullptr) {
        MMI_HILOGE("event is invalid");
        return RET_ERR;
    }
    auto inputDevice = libinput_event_get_device(event);
    if (inputDevice == nullptr || INPUT_DEV_MGR == nullptr) {
        MMI_HILOGE("inputDevice or INPUT_DEV_MGR is null");
        return RET_ERR;
    }
    auto deviceId = INPUT_DEV_MGR->FindInputDeviceId(inputDevice);
    if (deviceId < 0) {
        return RET_ERR;
    }
    PointerEvent::PointerItem item;
    item.SetPointerId(0);
    item.SetDeviceId(deviceId);
    item.SetToolType(PointerEvent::TOOL_TYPE_PEN);
    if (WIN_MGR == nullptr) {
        MMI_HILOGE("get WIN_MGR failed");
        return RET_ERR;
    }
    return WIN_MGR->CalculateTipPoint(toolEvent, displayId, coord, item, deviceId);
}

void InputPlugin::SetMouseAccelerateMotionSwitch(libinput_event *event, bool enable)
{
    if (event == nullptr) {
        MMI_HILOGE("event is invalid");
        return;
    }
    if (MouseEventHdr == nullptr) {
        MMI_HILOGE("get MouseEventHdr failed");
        return;
    }
    auto inputDevice = libinput_event_get_device(event);
    if (inputDevice == nullptr || INPUT_DEV_MGR == nullptr) {
        MMI_HILOGE("inputDevice or INPUT_DEV_MGR is null");
        return;
    }
    auto deviceId = INPUT_DEV_MGR->FindInputDeviceId(inputDevice);
    if (deviceId < 0) {
        return;
    }
    MouseEventHdr->SetMouseAccelerateMotionSwitch(deviceId, enable);
}

int32_t InputPlugin::GetCurrentMouseLocation(double &mouseX, double &mouseY)
{
    if (WIN_MGR == nullptr) {
        MMI_HILOGE("get WIN_MGR failed");
        return RET_ERR;
    }
    auto mouseLocation = WIN_MGR->GetMouseInfo();
    mouseX = mouseLocation.physicalX;
    mouseY = mouseLocation.physicalY;
    return RET_OK;
}

#ifdef OHOS_BUILD_ENABLE_KEY_PRESSED_HANDLER
std::vector<int32_t> InputPlugin::GetSubscribedKeysByPid(int32_t pid) const
{
    if (KEY_MONITOR_MGR == nullptr) {
        MMI_HILOGE("Key monitor manager is null");
        return {};
    }
    return KEY_MONITOR_MGR->GetSubscribedKeysByPid(pid);
}
 
int32_t InputPlugin::RegisterKeyMonitorCallback(
    const std::function<void(int32_t pid, int32_t keyCode, std::string bundleName, bool isAdd)> &callback) const
{
    if (KEY_MONITOR_MGR == nullptr) {
        MMI_HILOGE("RegisterKeyMonitorCallback failed: key monitor manager is null");
        return -1;
    }
    int32_t callbackId = KEY_MONITOR_MGR->RegisterKeyMonitorCallback(callback);
    if (callbackId >= 0) {
        keyMonitorCallbackIds_.push_back(callbackId);
    }
    return callbackId;
}
 
bool InputPlugin::UnregisterKeyMonitorCallback(int32_t callbackId) const
{
    if (KEY_MONITOR_MGR == nullptr) {
        MMI_HILOGE("UnregisterKeyMonitorCallback failed: key monitor manager is null");
        return false;
    }
    bool result = KEY_MONITOR_MGR->UnregisterKeyMonitorCallback(callbackId);
    keyMonitorCallbackIds_.erase(
        std::remove(keyMonitorCallbackIds_.begin(), keyMonitorCallbackIds_.end(), callbackId),
        keyMonitorCallbackIds_.end());
    return result;
}
#endif // OHOS_BUILD_ENABLE_KEY_PRESSED_HANDLER

void InputPlugin::AddFlagForDevice(libinput_event *event)
{
    if (event == nullptr) {
        MMI_HILOGE("event is invalid");
        return;
    }
    auto inputDevice = libinput_event_get_device(event);
    if (inputDevice == nullptr || INPUT_DEV_MGR == nullptr) {
        MMI_HILOGE("inputDevice or INPUT_DEV_MGR is null");
        return;
    }
    auto deviceId = INPUT_DEV_MGR->FindInputDeviceId(inputDevice);
    if (deviceId < 0) {
        MMI_HILOGE("deviceId is invalid");
        return;
    }
    INPUT_DEV_MGR->AddFlag(deviceId, InputEvent::EVENT_FLAG_STYLUS_MOUSE_MODE);
}

void InputPlugin::RemoveFlagForDevice(libinput_event *event)
{
    if (event == nullptr) {
        MMI_HILOGE("event is invalid");
        return;
    }
    auto inputDevice = libinput_event_get_device(event);
    if (inputDevice == nullptr || INPUT_DEV_MGR == nullptr) {
        MMI_HILOGE("inputDevice or INPUT_DEV_MGR is null");
        return;
    }
    auto deviceId = INPUT_DEV_MGR->FindInputDeviceId(inputDevice);
    if (deviceId < 0) {
        MMI_HILOGE("deviceId is invalid");
        return;
    }
    INPUT_DEV_MGR->RemoveFlag(deviceId);
}

std::vector<PluginDisplayGroupInfo> InputPlugin::GetDisplayGroupInfos() const
{
    if (WIN_MGR == nullptr) {
        MMI_HILOGE("Window manager is null");
        return {};
    }
    return WIN_MGR->GetDisplayGroupInfos();
}

std::vector<std::shared_ptr<InputDevice>> InputPlugin::GetInputDeviceInfos() const
{
    if (INPUT_DEV_MGR == nullptr) {
        MMI_HILOGE("Input device manager is null");
        return {};
    }
    return INPUT_DEV_MGR->GetInputDeviceInfosForPlugin();
}

int32_t InputPlugin::RegisterDisplayChangeCallback(const DisplayChangeCallback &callback)
{
    return InputPluginManager::GetInstance()->RegisterDisplayChangeCallback(callback, this);
}

bool InputPlugin::UnregisterDisplayChangeCallback(int32_t callbackId)
{
    return InputPluginManager::GetInstance()->UnregisterDisplayChangeCallback(callbackId);
}

int32_t InputPluginManager::RegisterDisplayChangeCallback(
    const IPluginContext::DisplayChangeCallback &callback, IPluginContext *owner)
{
    if (owner == nullptr) {
        MMI_HILOGE("Plugin owner is nullptr");
        return RET_ERR;
    }
    if (!callback) {
        MMI_HILOGE("Callback is null");
        return RET_ERR;
    }
    int32_t callbackId = RET_ERR;
    {
        std::lock_guard<std::mutex> lock(displayCallbacksMutex_);
        if (nextDisplayCallbackId_ < 0) {
            nextDisplayCallbackId_ = 1;
        }
        callbackId = nextDisplayCallbackId_++;
        displayCallbacks_[callbackId] = {callback, owner};
    }
    MMI_HILOGI("Registered display callback, ID=%{public}d", callbackId);
    return callbackId;
}

bool InputPluginManager::UnregisterDisplayChangeCallback(int32_t callbackId)
{
    if (callbackId < 0) {
        MMI_HILOGE("Invalid callback ID: %{public}d", callbackId);
        return false;
    }
    std::lock_guard<std::mutex> lock(displayCallbacksMutex_);
    auto it = displayCallbacks_.find(callbackId);
    if (it == displayCallbacks_.end()) {
        MMI_HILOGW("Display callback ID not found: %{public}d", callbackId);
        return false;
    }
    displayCallbacks_.erase(it);
    return true;
}

void InputPluginManager::RemoveDisplayCallbacksOf(IPluginContext *owner)
{
    if (owner == nullptr) {
        MMI_HILOGE("Plugin owner is nullptr");
        return;
    }
    std::lock_guard<std::mutex> lock(displayCallbacksMutex_);
    for (auto it = displayCallbacks_.begin(); it != displayCallbacks_.end();) {
        if (it->second.owner == owner) {
            it = displayCallbacks_.erase(it);
        } else {
            ++it;
        }
    }
}

int32_t InputPlugin::EnableInputDeviceForPlugin(int32_t deviceId)
{
    if (INPUT_DEV_MGR == nullptr) {
        MMI_HILOGE("Input device manager is null");
        return RET_ERR;
    }
    return INPUT_DEV_MGR->EnableInputDeviceForPlugin(deviceId);
}

int32_t InputPlugin::DisableInputDeviceForPlugin(int32_t deviceId)
{
    if (INPUT_DEV_MGR == nullptr) {
        MMI_HILOGE("Input device manager is null");
        return RET_ERR;
    }
    return INPUT_DEV_MGR->DisableInputDeviceForPlugin(deviceId);
}

void InputPluginManager::NotifyDisplayChange()
{
    std::vector<IPluginContext::DisplayChangeCallback> allCallbacks;
    {
        std::lock_guard<std::mutex> lock(displayCallbacksMutex_);
        allCallbacks.reserve(displayCallbacks_.size());
        for (auto &[id, entry] : displayCallbacks_) {
            allCallbacks.push_back(entry.callback);
        }
    }
    for (auto &callback : allCallbacks) {
        if (callback) {
            callback();
        }
    }
    MMI_HILOGI("Notified %{public}zu display change callbacks", allCallbacks.size());
}

double InputPlugin::ConvertVPToPX(double vp) const
{
    if (vp <= 0) {
        return 0.0;
    }
    if (WIN_MGR == nullptr) {
        MMI_HILOGE("Window manager is null");
        return 0.0;
    }
    auto displayInfo = WIN_MGR->GetDefaultDisplayInfo();
    if (displayInfo == nullptr) {
        MMI_HILOGE("displayInfo is null");
        return 0.0;
    }
    int32_t dpi = displayInfo->dpi;
    if (dpi <= 0) {
        return 0.0;
    }
    const double base = 160.0;
    return vp * (dpi / base);
}
} // namespace MMI
} // namespace OHOS
