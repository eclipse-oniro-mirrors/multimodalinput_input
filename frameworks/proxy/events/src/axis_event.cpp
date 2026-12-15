/*
 * Copyright (c) 2021-2022 Huawei Device Co., Ltd.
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

#include "axis_event.h"

#include "mmi_log.h"

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "AxisEvent"

namespace OHOS {
namespace MMI {
std::shared_ptr<AxisEvent> AxisEvent::from(std::shared_ptr<InputEvent> inputEvent)
{
    if (inputEvent == nullptr || inputEvent->GetEventType() != InputEvent::EVENT_TYPE_AXIS) {
        return nullptr;
    }
    return std::static_pointer_cast<AxisEvent>(inputEvent);
}

AxisEvent::AxisEvent(int32_t eventType) : InputEvent(eventType) {}

AxisEvent::~AxisEvent() {}

std::shared_ptr<AxisEvent> AxisEvent::Create()
{
    auto event = std::shared_ptr<AxisEvent>(new (std::nothrow) AxisEvent(InputEvent::EVENT_TYPE_AXIS));
    CHKPP(event);
    return event;
}

int32_t AxisEvent::GetAxisAction()
{
    return axisAction_;
}

void AxisEvent::SetAxisAction(int32_t axisAction)
{
    axisAction_ = axisAction;
}

int32_t AxisEvent::GetAxisType() const
{
    return axisType_;
}

void AxisEvent::SetAxisType(int32_t axisType)
{
    axisType_ = axisType;
}

int32_t AxisEvent::GetAxisValue() const
{
    return axisValue_;
}

void AxisEvent::SetAxisValue(int32_t axisValue)
{
    axisValue_ = axisValue;
}

std::string_view AxisEvent::ActionToShortStr(int32_t action)
{
    switch (action) {
        case AxisEvent::AXIS_ACTION_CANCEL:
            return "A:C:";
        case AxisEvent::AXIS_ACTION_START:
            return "A:S:";
        case AxisEvent::AXIS_ACTION_UPDATE:
            return "A:U:";
        case AxisEvent::AXIS_ACTION_END:
            return "A:E:";
        case AxisEvent::AXIS_ACTION_UNKNOWN:
            return "A:UK:";
        default:
            return "A:?:";
    }
}
bool AxisEvent::WriteToParcel(Parcel &out) const
{
    if (!InputEvent::WriteToParcel(out)) {
        return false;
    }
    WRITEINT32(out, axisAction_);
    WRITEINT32(out, axisType_);
    WRITEINT32(out, axisValue_);
    return true;
}

bool AxisEvent::Marshalling(Parcel &out) const
{
    return WriteToParcel(out);
}

bool AxisEvent::ReadFromParcel(Parcel &in)
{
    if (!InputEvent::ReadFromParcel(in)) {
        return false;
    }
    READINT32(in, axisAction_);
    READINT32(in, axisType_);
    READINT32(in, axisValue_);
    return true;
}

AxisEvent *AxisEvent::Unmarshalling(Parcel &in)
{
    AxisEvent *data = new (std::nothrow) AxisEvent(InputEvent::EVENT_TYPE_AXIS);
    if (data && !data->ReadFromParcel(in)) {
        delete data;
        data = nullptr;
    }
    return data;
}

} // namespace MMI
} // namespace OHOS
