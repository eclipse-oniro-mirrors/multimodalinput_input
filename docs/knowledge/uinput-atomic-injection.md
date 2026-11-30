# uinput 原子化触屏注入知识

本文记录 `motion_down`/`motion_move`/`motion_up`/`motion_reset` 子命令的稳定设计事实与易错边界。

## 命令与状态模型

- 命令：`uinput motion_down|motion_move|motion_up <x> <y> [-f fingerId] [-s screenId]`、`uinput motion_reset`。fingerId 范围 0-9，screenId 非负，坐标非负，统一在 `ValidateParams` 校验。
- 手指状态机：同一 screenId+fingerId 至多一条按下记录；按下一次→移动多次→抬起一次，违反顺序直接拒绝（提示绑定状态文件检查）。
- 同屏事件自动携带其余按下手指：每次注入前从状态文件读取并组装完整多指 PointerEvent，多指完整性不依赖服务端。

## 状态文件与互斥

- 路径三件：数据 `/data/local/tmp/uinput_motion_state`、锁 `/data/local/tmp/uinput_motion_state.lock`、临时 `/data/local/tmp/uinput_motion_state.tmp`；mode 0666。
- 格式：每行 `fingerId screenId x y isDown downTime` 六字段；读取时 downTime 缺省 0（旧五字段文件前向兼容）。
- 锁是独立文件，数据文件用"写临时文件+rename 原子替换"，避免半行损坏；reset 对损坏数据文件容错清空。
- 互斥用 `flock(LOCK_EX|LOCK_NB)`：EWOULDBLOCK 与其余 errno 输出不同提示；锁为 advisory，进程退出内核自动释放。

## 注入链路语义（易错点）

- 顺序固定"先落盘意向，后注入，受理失败回滚"（`RollbackState`/`RollbackMoveState`/`RollbackUpState`）。反转顺序会在 kill 窗口产生服务端无法清理的幽灵手指。
- pointerId 原值保持：事件携带 `EVENT_FLAG_RAW_POINTER_ID`，代理层 `InputManagerImpl::HandleSimulateInputEvent` 对带标志的触屏事件跳过 +10000 偏移；其余注入调用方（-T/NAPI/CAPI）行为不变。uinput 走 shell（TOKEN_SHELL）注入，服务端 `FixTargetWindowId` 本就命中不偏移的 shell 分支。
- 事件字段语义对齐 controller：pointerItem 带 pressed/downTime（原始按下时刻）/originPointerId=fingerId/toolType=FINGER/displayXPos/deviceId=-2；事件带 actionTime，同屏首指 DOWN 补 actionStartTime。
- 仲裁身份：deviceId 复用 `VIRTUAL_TOUCH_DEVICE_ID(-2)`，与 controller 共享身份进入 TouchArbitrationManager（真实与虚拟触屏同屏冲突按后来者优先，旧来源逐指 CANCEL）；受 `OHOS_BUILD_ENABLE_TOUCH_ARBITRATION` 宏与 `input_touch_source_arbitration_enable` 特性门控。
- 服务端分发链路对注入事件不改坐标（SIMULATE 标志跳过越屏钳制；display transform、单手模式改写在常规板型均不生效）。应用侧观测到坐标差异时，先区分 windowX 与 displayX 语义再定位。
- 注入返回值只代表服务端受理（分发链路为 void 无端到端 ACK），受理成功但分发丢弃的残余落在状态文件侧，仍可被 up/reset 清理。

## 依赖与验证

- SELinux：uinput 运行于独立域，状态文件的 open/create/lock/rename/unlink 依赖 security_selinux 仓 `uinput.te` 策略；策略未合入时 enforcing 设备报 "failed to open state lock file"。
- UT：`tools/inject_event/test/input_motion_command_test.cpp`（36 用例，含前向兼容、回滚、仲裁标志、互斥语义）。
- 板侧验证按 `docs/knowledge/board-verification.md` 的流程执行。

## 修改约束

- 不修改既有 `-T -d/-m/-u/-c/-g` 命令逻辑；motion_* 与既有命令保持独立路由与独立实现。
- 用户可见错误文案与参数命名对齐：`-s screenId` 报 `invalid screenId`，`-D displayId` 报 `invalid displayId`。
- 成功时 stdout 静默（退出码 0），错误提示走 stderr。
