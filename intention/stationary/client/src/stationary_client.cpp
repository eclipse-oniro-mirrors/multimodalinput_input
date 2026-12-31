/*
 * Copyright (c) 2024 Huawei Device Co., Ltd.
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

#include "stationary_client.h"

#include "default_params.h"
#include "devicestatus_define.h"
#include "stationary_params.h"

#undef LOG_TAG
#define LOG_TAG "StationaryClient"

namespace OHOS {
namespace Msdp {
namespace DeviceStatus {

int32_t StationaryClient::SubscribeCallback(ITunnelClient &tunnel, Type type, ActivityEvent event,
    ReportLatencyNs latency, sptr<IRemoteDevStaCallback> callback)
{
    SubscribeStationaryParam param { type, event, latency, callback };
    DefaultReply reply {};
    FI_HILOGI("SubscribeStationary(type:%{public}d,event:%{public}d,latency:%{public}d)", type, event, latency);
    int32_t ret = tunnel.AddWatch(Intention::STATIONARY, StationaryRequestID::SUBSCRIBE_STATIONARY, param, reply);
    if (ret != RET_OK) {
        FI_HILOGE("SubscribeStationary fail, error:%{public}d", ret);
        return ret;
    }
    std::lock_guard<std::mutex> guard(mtx_);
    for (auto &record : subscriptions_) {
        if ((record.type == type) && (record.event == event) && (record.callback == callback)) {
            // Same (type, event, callback) re-subscribed: keep the latest latency.
            record.latency = latency;
            return RET_OK;
        }
    }
    subscriptions_.push_back(SubscriptionRecord { type, event, latency, callback });
    return RET_OK;
}

int32_t StationaryClient::UnsubscribeCallback(ITunnelClient &tunnel, Type type, ActivityEvent event,
    sptr<IRemoteDevStaCallback> callback)
{
    UnsubscribeStationaryParam param { type, event, ReportLatencyNs::Latency_INVALID, callback };
    DefaultReply reply {};
    FI_HILOGI("UnsubscribeStationary(type:%{public}d,event:%{public}d)", type, event);
    int32_t ret = tunnel.RemoveWatch(Intention::STATIONARY, StationaryRequestID::UNSUBSCRIBE_STATIONARY, param, reply);
    if (ret != RET_OK) {
        FI_HILOGE("UnsubscribeStationary fail, error:%{public}d", ret);
        return ret;
    }
    std::lock_guard<std::mutex> guard(mtx_);
    for (auto iter = subscriptions_.begin(); iter != subscriptions_.end(); ++iter) {
        if ((iter->type == type) && (iter->event == event) && (iter->callback == callback)) {
            subscriptions_.erase(iter);
            break;
        }
    }
    return RET_OK;
}

Data StationaryClient::GetDeviceStatusData(ITunnelClient &tunnel, Type type)
{
    GetStaionaryDataParam param { type };
    GetStaionaryDataReply reply {};
    FI_HILOGI("GetDeviceStatusData(type:%{public}d)", type);
    int32_t ret = tunnel.GetParam(Intention::STATIONARY, StationaryRequestID::GET_STATIONARY_DATA, param, reply);
    if (ret != RET_OK) {
        FI_HILOGE("GetStationaryData fail, error:%{public}d", ret);
    }
    return reply.data_;
}

int32_t StationaryClient::RecoverSubscriptions(ITunnelClient &tunnel)
{
    CALL_DEBUG_ENTER;
    std::lock_guard<std::mutex> guard(mtx_);
    if (subscriptions_.empty()) {
        FI_HILOGD("No stationary subscription to recover");
        return RET_OK;
    }
    for (const auto &record : subscriptions_) {
        SubscribeStationaryParam param { record.type, record.event, record.latency, record.callback };
        DefaultReply reply {};
        int32_t ret = tunnel.AddWatch(Intention::STATIONARY, StationaryRequestID::SUBSCRIBE_STATIONARY, param, reply);
        if (ret != RET_OK) {
            FI_HILOGE("Recover stationary subscription fail, type:%{public}d, event:%{public}d, error:%{public}d",
                record.type, record.event, ret);
            return ret;
        }
    }
    FI_HILOGI("Recover stationary subscriptions success, count:%{public}zu", subscriptions_.size());
    return RET_OK;
}
} // namespace DeviceStatus
} // namespace Msdp
} // namespace OHOS
