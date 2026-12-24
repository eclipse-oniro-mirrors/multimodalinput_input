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

#ifndef HDF_DEVICE_EVENT_LABLE_H
#define HDF_DEVICE_EVENT_LABLE_H

#include "v1_0/iinput_interfaces.h"

#include <linux/input-event-codes.h>
#include <map>
#include <vector>
#include <memory>

#define KERNEL_LONG_BIT 64

/* * Maximum number of input devices */
#define MAX_INPUT_DEV_NUM 32

namespace OHOS {
namespace MMI {
class DeviceEventLable {
public:
    struct Label {
        const char *name;
        int value;
    };

    static DeviceEventLable &GetInstance();

    const char *GetLabel(const std::vector<Label> &labels, int value);

    enum InputDevType {
        INDEV_TYPE_TOUCH,
        INDEV_TYPE_KEY,
        INDEV_TYPE_BUTTON,
        INDEV_TYPE_CROWN,
        INDEV_TYPE_HID_BEGIN_POS = 33,
        INDEV_TYPE_ENCODER,
        INDEV_TYPE_MOUSE,
        INDEV_TYPE_KEYBOARD,
        INDEV_TYPE_ROCKER,
        INDEV_TYPE_TRACKBALL,
        INDEV_TYPE_TOUCHPAD,
        INDEV_TYPE_TOUCHSCREEN,
        INDEV_TYPE_JOYSTICK,
        INDEV_TYPE_GAMEPAD,
        INDEV_TYPE_UNKNOWN,
    };

    static const std::vector<Label> key_value_labels;
    static const std::vector<Label> input_prop_labels;
    static const std::vector<Label> ev_labels;
    static const std::vector<Label> syn_labels;
    static const std::vector<Label> key_labels;
    static const std::vector<Label> rel_labels;
    static const std::vector<Label> abs_labels;
    static const std::vector<Label> sw_labels;
    static const std::vector<Label> msc_labels;
    static const std::vector<Label> led_labels;
    static const std::vector<Label> rep_labels;
    static const std::vector<Label> snd_labels;
    static const std::vector<Label> mt_tool_labels;
    static const std::vector<Label> ff_status_labels;
    static const std::vector<Label> ff_labels;

private:
    DeviceEventLable() = default;
    ~DeviceEventLable() = default;

private:
};
} // namespace MMI
} // namespace OHOS

#endif
