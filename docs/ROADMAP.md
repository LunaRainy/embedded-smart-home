# 实施与验收顺序 / Implementation and acceptance order

目标是完成一个简单、可接线、可解释、可重复演示的双板环境监测与控制系统。代码可包含后续阶段，但真机验收必须从阶段 1 开始。2026-11-17 已完成 Korvo 单板和阶段 1 的部分桌面联调；编译、主机测试、已测与待测实物结果以 [VALIDATION](VALIDATION.md) 为准，电气工况边界见 [UART_ELECTRICAL](UART_ELECTRICAL.md)。

The goal is a simple, wireable, understandable two-board system. Later-stage code can be present, but hardware acceptance starts at stage 1. Korvo standalone and part of the stage-1 powered bench checks passed on 2026-11-17. See [VALIDATION](VALIDATION.md) for separate results and [UART_ELECTRICAL](UART_ELECTRICAL.md) for unverified electrical conditions.

| 顺序 / Order | 范围 / Scope | 完成依据 / Evidence needed | 真机状态 / Hardware status |
| --- | --- | --- | --- |
| ① 最小通信 / Minimum link | USB Host + CH340G + UART；握手、双向消息、失联 / Handshake, responses, disconnect | 实际枚举身份、握手日志、拔插结果 / Enumeration and link logs | PARTIAL PASS：打开、握手/同步、调试暂停失联/恢复；电平/物理拔插未验 / Level and physical unplugging unverified |
| ② 测试数据 + LED / Test data + LED | STM32 明确 TEST；LCD 控制板载 LED 并应答 | 版本、TEST、实际 LED、ACK | PASS（本次供电条件）：用户确认 LCD/LED，串口 ACK 一致；非真实采集 |
| ③ 真实传感器 / Real sensors | SHT3x、BH1750，约 1Hz；独立有效性 / Real readings, independent validity | 趋势、断开/恢复和原始数据 / Trends, fault/recovery, raw data | NOT RUN |
| ④ 实际负载 / Real loads | 灯/低压风扇驱动；手动、自动、滞回 / Drivers, manual, auto, hysteresis | GPIO 返回和实际动作分别记录 / Returned state plus physical observation | NOT RUN |
| ⑤ 保存与异常 / Persistence/faults | NVS、同步、超时、过期、基础连续运行 / NVS, sync, timeout, expiry, running | 重启/重连/断线/运行记录 / Reboot, reconnect, fault and run logs | PARTIAL：Korvo 保存/复位恢复、运行时阈值同步通过；物理掉电/负载超时/连续运行未验 / Remaining fault and run checks unrun |
| ⑥ 网络扩展 / Network | MQTT 上传、微信小程序同网段控制 / MQTT upload, LAN phone controls | IP、订阅消息、手机 ACK 与真实动作、网络故障记录 / Network logs and physical observations | NOT RUN |

详细可执行步骤见 [ACCEPTANCE](ACCEPTANCE.md)，接线只按 [HARDWARE](HARDWARE.md)。STM32 使用 `STAGE=1..4` 控制启用范围，不把“所有模块一起接好”作为第一次运行前提。

Follow [ACCEPTANCE](ACCEPTANCE.md) and [HARDWARE](HARDWARE.md). STM32 `STAGE=1..4` limits enabled peripherals; the first run does not require all devices to be connected.

## 当前下一步 / Immediate next step

2026-11-17 已通过阶段 2 TEST 与 LCD→LED。当前缺少 SHT3x/BH1750，先按 [当日记录](HARDWARE_SESSION_2026-11-17.md)准备两种 3.3V I²C 成品模块，再进入阶段 3。用户现有 DHT11 和资料目录不能直接替代现有驱动；暂不接外部负载。物理掉电隔离仍待落实。

Stage-2 labelled TEST data and LCD-to-LED checks passed. Obtain the specified SHT3x/BH1750 modules before stage 3; keep external loads disconnected and power-loss checks unrun. See the [current session](HARDWARE_SESSION_2026-11-17.md).

## 连续运行与论文材料 / Running evidence and report material

先做 30 分钟异常排查，再记录 2 小时连续运行；需要更长论文样本时另做 8 小时。记录开始/结束、实际时长、供电、复位、通信中断、传感器故障、阈值切换和操作响应。没有做过的项目保持 NOT RUN。

Start with a 30-minute functional run and then record two hours. An eight-hour run can be a later additional dataset. Record actual duration, power, resets, disconnects, sensor faults, threshold transitions and response. Leave unrun checks marked NOT RUN.

论文可围绕需求、双板分工、接线、驱动、简单协议、状态归属、滞回、异常处理和逐步联调展开。测试数据只证明链路和界面；真实采集、GPIO 状态、实际负载动作分别给证据。已有音频/内存/板载 I2C 等自检可以作为附录，不扩大基础验收。

The report can focus on requirements, board roles, wiring, drivers, protocol, ownership, hysteresis, failure handling and staged integration. Test data demonstrates the link/UI; real acquisition, GPIO state and physical loads require separate evidence. Existing optional diagnostics can be an appendix.

2026-11-12 按最新需求增加 MQTT 和微信小程序，配置与验证见 [NETWORK](NETWORK.md)。仍不增加 AI、语音识别、云平台、独立手机 App、Matter、OTA、自研 PCB、摄像头视频、风扇 PWM 或转速反馈，也不维护第二套 STM32 工具链。

The latest scope adds MQTT and a WeChat mini program. AI, voice recognition, cloud platforms, standalone phone apps, Matter, OTA, custom PCB, camera video, fan PWM/tachometer feedback and a second STM32 toolchain remain excluded.
