# 验证记录 / Validation record

## 2026-12-29 · v0.4.0 采集与面板

- 初版 00efcbe 的 GitHub Actions [六项检查](https://github.com/LunaRainy/embedded-smart-home/actions/runs/52470604783)通过。随后发现新数据在同一秒内到达时，曲线比数值更新慢。已让当前时间格跟随数值更新，增加 RGB565 像素回归，覆盖同秒照度变化及其他两路曲线不受影响。
- Korvo 目标为 esp32s31，BSP 1.0.1，SDK 固定在 d35ea023029363d97c42565f85e0db23486f26b2。Windows 本机构建只使用本工程需要的组件，跳过了 SDK 全递归子模块检查，独立运行 tools/check_environment.py 仍报告部分子模块未齐。完整 SDK 环境与 CI 构建结果须单独核对。
- STM32F103C8T6 四阶段使用 Arm GNU 14.2.1、CMake 3.31.5 与 Ninja 1.12.1 构建。Flash 分别为 5284 / 5676 / 6744 / 6784 字节，静态 RAM 各 2576 字节。阶段 2 和 3 使用 PC13 低有效。实机仍以 11 月的旧固件记录为限。
- 主机 C 测试覆盖采集命令、双传感器转换等待期间握手、CRC、NACK、读失败、断开与恢复、计数器回绕、重复 ACK、重复命令以及手动控制超时边界。验收工具 9 项 Python 测试通过。小程序页面测试、HTTP 测试服务与本机 MQTT 发布、订阅、遗嘱联测通过，测试端对外仍明确标识 test。
- LVGL 9.6.0~1 主机 RGB565 缓冲和模拟指针测试覆盖首页、阶段限制、灯控、阈值冲突、断连禁用与 300 次刷新。Windows 预览的自动测试使用模拟 I²C、实际采集代码和 H1 编解码、双板状态机及 LVGL 触控。复现见 [传感器与面板](SENSORS.md)。
- 尚未烧录此次更新。传感器实物、温湿度和照度精度、USB 物理故障、屏幕触控、NVS 掉电保存、外部负载、真实联网和长时间稳定性均未在本版硬件上验证。

## 2026-11-17 阶段 2 TEST 数据与 LCD→LED 实物闭环

Korvo 仍为 `f5c1de0`，STM32 已更新至 `282c043` 阶段 2 并经 ST-Link 下载/校验成功。实际收到明确 TEST 的 30°C、55%RH、50 lux；用户确认 LCD 两次 Light toggle 使板载 LED 亮、灭。on/off 的 STM32 ACK 与回报一致，阶段 2 风扇请求被拒绝；已有 TEST 数据后的 10 s 调试暂停触发失联/过期，恢复后自动握手同步。该源码六项 CI 均通过，本地 STM32 四阶段编译通过。**真实传感器和外部风扇尚未接入。**

完整版本、哈希、观察依据、下载复现、PC13 开漏依据和当前库存/采购见 [当日实物记录](HARDWARE_SESSION_2026-11-17.md)及 [证据索引](hardware-session-2026-11-17.json)。下方条目按发生顺序保留，不把后续结果写回当时的 NOT RUN。用户电脑睡眠后重接的是 ST-Link→PC 和 Korvo→PC，不是 CH340G 单独热插拔测试。

## 2026-11-17 STM32 烧录与阶段 1 双板桌面联调

**本次通过的是两端稳定供电条件下的阶段 1 通信与逻辑失联恢复；不等于所有电气工况或整机验收通过。** Korvo 运行实机已验证的 `f5c1de00c325c17576c6d337ff091e287a0f98cb` 默认固件；STM32 阶段 1 从 `8b3e7dd7a8140c4f3627cd2ddf66c8834c830025` 源码重新构建。下方同日 Korvo 单板记录发生在此次双板测试之前，保留其当时状态和首次 LCD 失败。最新电平、供电与热插拔限制统一见 [UART_ELECTRICAL](UART_ELECTRICAL.md)。

### STM32 实物、备份与运行

- 实际探针为 ST-Link **V2J37S7 / `0483:3748`**，工具报告目标电压 **3.26～3.29 V**；这是探针读数，不是万用表实测。
- 使用 **OpenOCD 0.12.0-esp32-20260424** 的原生 `stlink` / `stm32f1x` 路径，读取 `DPIDR=0x1ba01477`、`DBG_IDCODE=0x6410`、Flash **64 KiB**。本轮 STM32 仅由 ST-Link 供电，板上 Type-C 已拔下。
- 写入前已 dump 原 Flash **65,536 bytes**，并 verify 一致，SHA-256 为 `1e7da0044e24f0ebfe6c3d96e4cacc8d871169354c6b60ccb6a983a235f5dcbb`。备份仅在本地私有留存，不提交到公开仓库；未做恢复演练。
- 本地 **Arm GNU 14.2.1 + CMake/Ninja** 全新阶段 1 构建成功，报告 **Flash 5,260 bytes、RAM 2,576 bytes**；镜像初始 `SP=0x20005000`、Reset 向量 `0x08000131`。OpenOCD `program ELF verify reset exit` 成功。
- 实际运行 1,200 ms 后，`milliseconds` 从 **89,637 增至 90,839**（增量 1,202）；另读得 `USART_BRR=0x45`、`USART_CR1=0x202c`、`VTOR=0x08000000`。这只证明本次调度计时与寄存器配置，不是 UART 波特率或时钟精度的仪器测量。

### 实际闭环与故障注入结果

| 实测项目 | 结果与边界 |
| --- | --- |
| Korvo USB 打开桥接器 | **PASS**：日志 `CH340G 1A86:7523 opened, 115200 8N1; awaiting STM32`；此日志本身只证明桥接驱动打开成功 |
| 握手、双向应答与参数同步 | **PASS**：最终 `stage=1 online=1 synced=1 stale=1 pending=0`。阶段 1 无环境样本，`stale=1` 正常；不能把它填成真实环境采集通过 |
| 阶段限制 | **PASS（协议与返回状态）**：`home light on` 收到 STM32 ACK `result=3`（本阶段不支持），灯/风扇报告仍为 OFF；没有接实际负载，未验证物理动作 |
| 运行时阈值副本 | **PASS**：29/27°C、80/180 lux 同步成功，再恢复 28/26°C、100/200 lux 并同步成功；本次两次改动均未 `save`，不算新增 NVS 掉电验证 |
| 通信停止与自动恢复 | **PASS（调试暂停注入）**：保持两端上电，用 ST-Link 暂停 STM32 CPU 10 s；Korvo 变为 `online=0 synced=0 stale=1`，恢复 CPU 后自动回到 `stage=1 online=1 synced=1` |
| 物理 USB 拔插、单板掉电、负载超时关闭 | **NOT RUN**：调试暂停不是物理拔插或单板掉电；未验证约 5 s 手动负载超时，也没有验证自动规则持续运行 |

最初桥接器已打开但没有握手；用户按面包板 A10/A9 对应的同组五孔复核并重接后，**原固件**握手成功。这个操作前后记录不足以单独确定全部故障原因。期间研究了 CH340 初始化请求差异，但实验补丁没有烧录或发布，已撤回；不能将它声称为本次修复或根因。

**电气验收仍未完成：** 用户没有万用表，模块 TXD 电压和 RXD 输入门限未实测；本次仅为两端稳定供电、STM32 PA10 按 FT 数字浮空输入配置的有界桌面测试，不能推出掉电时仍容许外部高电平。双电源回灌保护尚未落实，物理 USB 拔插须先按 [UART_ELECTRICAL](UART_ELECTRICAL.md) 落实保护与测试条件，不标为“完整安全热插拔通过”。板载 LED 引脚/极性、阶段 2 测试数据/LED、真实传感器、灯/风扇、SD、网络/手机及连续运行仍未验收。

## 2026-11-17 首次 Korvo 单板实机验证与 LCD 故障修复

本页按日期保留历史结果。**下方旧条目中的“全部真机项目 NOT RUN”等表述是当时的验证状态；本次只更新实际完成的 Korvo 单板项目，不覆盖此前失败，也不提前将双板、传感器或负载验收改为通过。**

### 实物识别与出厂固件备份

用户确认 `COM10` 是 Korvo 的调试串口，LCD 最初运行出厂程序。使用 esptool **5.6.0** 实际执行 `flash-id`，识别结果为 **ESP32-S31 revision 0.0、16 MB Flash、40 MHz 晶振**。

在写入本工程前，执行 `read-flash 0 ALL` 读取整片 **16,777,216 bytes**，耗时 **409.1 s**；再对备份执行整片 `verify-flash`，结果为 **digest matched**。备份 SHA-256：

```text
277226633be8818292d8d3ca13937e1348fb22f67d86a796fc27d398777420bc
```

出厂 Flash 备份仅在本地私有保留，不提交到公开仓库。备份与校验通过不等于已做过恢复演练。

### 首次烧录与保留的失败结果

首次使用提交 [`5158d444401e3ed17700058886734dfa826a331a`](https://github.com/xuan511/embedded-smart-home/commit/5158d444401e3ed17700058886734dfa826a331a) 的默认真实模式固件：[CI run 43801843993](https://github.com/xuan511/embedded-smart-home/actions/runs/43801843993)，artifact **14197015797**，ZIP SHA-256 为 `9ca65e4d7905d5b56281e0d89809466e8ed8b8537f938771df6bbd946eaca8d4`。按照该产物的刷写参数写入 bootloader `0x2000`、分区表 `0x8000`、应用 `0x10000`，三段刷写均完成 hash 校验。

| 实测项目 | 结果与证据边界 |
| --- | --- |
| Korvo 启动、串口输入与返回 | **PASS**：`home help`、`home status` 返回正常；未接 STM32 时实际为 `stage=0 online=0 synced=0 stale=1 outputs_known=0`，未切换成模拟数据 |
| PSRAM | 启动识别 **16 MB / 200 MHz**；ESP-IDF 启动日志为 `SPI SRAM memory test OK`。未执行本工程 `home test memory`，也不据此声称已逐字节测试全部 PSRAM |
| LCD 初始版本 | **FAIL**：RGB 驱动打印 `Display initialized with resolution 800x480` 后，LVGL 报 `lvgl_port_add_disp_priv(389): Not enough memory for LVGL buffer (buf2) allocation!`，应用随后报告 `LCD/touch: ESP_FAIL` |
| LCD 画面与触摸 | 上述驱动日志不能证明主页已显示或触摸可用；初始版本没有通过此项验收 |
| NVS、SD、Wi-Fi/MQTT、手机 | 首次烧录阶段未测试；后续 NVS 复位恢复见下表，其他仍未验收 |

### 修复代码、准确提交与复测结果

修复提交 [`f5c1de00c325c17576c6d337ff091e287a0f98cb`](https://github.com/xuan511/embedded-smart-home/commit/f5c1de00c325c17576c6d337ff091e287a0f98cb) 保持 SDK、BSP、屏幕时序和引脚不变，改用 `bsp_display_start_with_config()`：**800×40 像素、单块 PSRAM 绘图缓冲、`buff_dma=false`、`buff_spiram=true`、不启用软件旋转**。RGB565 绘图缓冲占 64,000 bytes；RGB 驱动自身的整屏 framebuffer 仍由 BSP 放在 PSRAM。另将该板背光 API 的 `ESP_ERR_NOT_SUPPORTED` 作为不具备软件亮度控制的正常结果处理，不再误报为 LCD 初始化失败。

依据为固定 [BSP 显示实现](https://github.com/espressif/esp-bsp/blob/6db6acb86a7dd56d17bf42093d2119dd9b0c14f5/bsp/esp32_s31_korvo_1/src/bsp_display.c)、[BSP 配置/API 定义](https://github.com/espressif/esp-bsp/blob/6db6acb86a7dd56d17bf42093d2119dd9b0c14f5/bsp/esp32_s31_korvo_1/include/bsp/esp32_s31_korvo_1.h) 和 [LVGL port 2.9.0 的缓冲分配与 RGB partial flush 实现](https://github.com/espressif/esp-bsp/blob/6db6acb86a7dd56d17bf42093d2119dd9b0c14f5/components/esp_lvgl_port/src/lvgl9/esp_lvgl_port_disp.c)。原默认值要求两块各 160,000 bytes 的 DMA 绘图缓冲，不能以“PSRAM 总量充足”推断该分配必然成功。

该修复准确提交的 [CI run 43910095626](https://github.com/xuan511/embedded-smart-home/actions/runs/43910095626) **6 项任务全部成功**，覆盖 ESP 四配置、STM32 四阶段和主机测试。修复版 default artifact 为 **14248255873**，ZIP SHA-256 为 `aed85c82da83c29404499fb6b44a02bea5d6dddb2886d9edcd751cfccef4eeca`。

修复版随后已实际烧录，三段均完成 hash 校验；应用 `.bin` 的 SHA-256 为 `86af46de7910ece4beba0bd8f016ac4ac7340b9e3deb5345952ccc502f880521`，启动日志的 ELF SHA-256 前缀为 `72595fdf1`。

| 修复后实测项目 | 结果与证据边界 |
| --- | --- |
| 串口与离线状态 | **PASS**：`home help`、`home status` 正常返回，仍为 `stage=0 online=0 synced=0 stale=1 outputs_known=0` |
| PSRAM | **PASS（SDK 启动检查）**：识别 16 MB，启动日志 `SPI SRAM memory test OK`；本工程 `home test memory` 未运行，未做完整 PSRAM 长期压力测试 |
| 显示与触摸驱动初始化 | **PASS（串口日志）**：RGB 初始化为 800×480，触摸驱动打印 `GT1158_000101(Patch)_0102(Mask)_00(SensorID)`；未再出现 buf2 分配失败或 `LCD/touch: ESP_FAIL`。背光亮度不支持的 WARN 属于该板能力限制，应用正常继续 |
| LCD 实际可见主页 | **PASS（用户实物照片）**：照片显示 SMART HOME、WAITING / NO DATA、stage 0、读数 -- / STALE、输出 UNKNOWN 和四个按钮；这不代替长期显示稳定性测试 |
| 实际触摸输入与界面响应 | **PASS（定向操作与用户确认）**：先用串口将原数值 28/26、100/200 再设为 RAM 副本，底部明确变为 `Thresholds changed in RAM`；随后要求只点击实物 LCD 的 `Light toggle`，不按实体按键，用户确认底部变回 `Request REJECTED`。此前串口也捕获多次离线拒绝。这验证触摸→请求队列→离线处理，不代表已控制 STM32 或外部负载 |
| NVS 保存与复位恢复 | **PASS（串口原始记录）**：改为 29/27°C、80/180 lux，`home save` 返回 `NVS save: ESP_OK`，经 RTS/EN 复位后读取 Desired 值仍一致；再恢复原 28/26°C、100/200 lux，保存 ESP_OK 并第二次复位核对通过。未执行 STM32 同步或物理拔电测试 |

NVS 物理断电恢复、SD、真实 Wi-Fi/MQTT 与手机仍未验收。CH340G 实物枚举/电平/收发、STM32、真实传感器、灯和风扇、双板断线重连及连续运行仍为 **NOT RUN**。本机完整 SDK 安装仍未通过（递归子模块/工具有缺项），本次使用上述固定 SDK 的 CI 已构建产物；不把成功烧录冒充本地完整编译环境已就绪。

## 2026-11-16 CH340G USB 转 TTL 替换

基于 `136d5fcd23eaa523436c884c3f50785aadffec4f`，改用官方 `usb_host_ch34x_vcp ==2.2.1`，限定 `1A86:7523` / 接口 0，保留 115200/8N1、STM32 协议与接线信号。UART 波特率/格式或 DTR/RTS 设置失败时立即关闭设备、清空 RX 队列并延迟重试，不能先显示已连接。实际发布包、校验和与源码对应见 [CH340G_EVIDENCE](CH340G_EVIDENCE.md)。

本地七套 C 测试通过（包括新增实际 `home_usb.c` + SDK/USB 主机替身测试），8 个 Python 记录工具测试和小程序页面回归通过。USB 替身覆盖固定 PID、115200/8N1、DTR/RTS、收帧时间戳、断开清队列、重连及配置/TX 失败；不模拟枚举或芯片厂商控制请求。依赖锁经官方 Component Manager 校验，其他依赖记录与基线逐项相同。另以 `ASAN_OPTIONS=detect_leaks=0 SANITIZE=1 python tools/test_host.py` 通过 ASan/UBSan；当前沙箱的 ptrace 环境不支持 LeakSanitizer，因此本地未作泄漏检测，CI 仍保持原有完整 sanitizer 配置。

当前执行环境未安装 ESP32-S31 SDK / RISC-V 编译器，本地不宣称固件编译通过。固件的 default/external/simulation/network 四配置、STM32 四阶段及完整 host checks 由此次提交的 [GitHub Actions](https://github.com/xuan511/embedded-smart-home/actions)执行，结果应匹配准确提交 SHA，不沿用下方旧 CP210x 构建结果。

**实物 CH340G VID/PID、3.3V UART 电平、USB 枚举/收发/拔插仍为 NOT RUN。** 请从 [阶段①](ACCEPTANCE.md)重新验收。

## 2026-11-13 开源对照、联网诊断与从零行动清单

在 `a1300be` 上继续开发。实际对照六个作者仓库的固定文件与许可证，来源/采用的模式/不照搬的引脚和平台见 [OPEN_SOURCE_REFERENCES](OPEN_SOURCE_REFERENCES.md) 和 manifest；保留固定 SDK/BSP 与单一 STM32 构建方式，没有导入第三方项目代码或新运行平台。

新增 Wi-Fi 最近断线原因、MQTT 传输错误/连接拒绝/认证拒绝分层、原始数字码与事件计数；串口、JSON、LCD 和手机共用提示。MQTT 错误回调按 error_type 只复制相关整数，不保留 SDK 指针；恢复连接后当前 online 优先于历史错误。错误提示是检查方向，不声称自动定位具体密码或硬件问题。真实 ESP Wi-Fi/MQTT 事件运行仍未验证。

主机测试实际通过网络提示优先级、未配置/连接中/错误/恢复、数字码保留与最大状态 JSON（维持 2048-byte 上限）。手机增加相应提示测试。六套 C、8 个 Python、页面回归与本机 MQTT 集成沿用并重新运行；准确固件/CI结果以本轮提交的 [PR checks](https://github.com/xuan511/embedded-smart-home/pull/1/checks) 为准，不用旧提交替代新构建结果。

新增 [START_HERE](START_HERE.zh-CN.md)，按用户要求当前先做离线环境、构建与主机测试；板型、VID/PID、供电确认后置到实物接线/烧录前。所有真机项目仍为 NOT RUN，行动清单中的预期现象不是已观察结果。

## 2026-11-12 教程与可靠性复核 / Beginner documentation and reliability review

本轮在 `a2cb09e` 上继续开发。该基线的 [六项 CI](https://github.com/xuan511/embedded-smart-home/actions/runs/43064970263) 已实际通过（ESP 默认/SD/模拟/完整网络配置、STM32 四阶段、主机测试），此处只作为基线记录，不替代下面修订的准确提交 checks。

新增零基础完整教程、文档导航、官方手册与实现对应表、资料获取 manifest、毕设需求/演示/实验模板；厂商资料和工程自定规则分别归属。失效/重定向的资料不伪造已下载结果，ROHM 原文通过 Adafruit 官方指向的分销商镜像核对，获取方式保留在 manifest。

修复小程序换设备暂沿用旧状态、迟到回调影响当前请求、退出页面后回调和在途 POST 的并发状态；保守计入 HTTP 往返/等待造成的样本与链路增龄，3 秒无新状态不保留可控假象。JSON 增加兼容字段 `stale_ms`、`link_age_ms`；服务器读取快照也真实更新链路年龄。错误 bool/source/读数类型不作为有效快照。

只读实机记录工具现在严格拒绝布尔/非有限/空/超范围读数、故障、错误阶段、TEST/模拟、过期样本和链路，保守计入 HTTP 耗时，保留观察到的 Korvo uptime 复位、停滞、失败类型与主动中断。它仍不能验证传感器精度、STM32 复位次数或实际风扇动作。

本地实际验证：六套 C 测试通过；8 个 Python 记录工具回归通过；新增小程序生命周期/切换/类型/增龄/应答测试通过；本机真实 MQTT 发布/订阅/遗嘱与协议/控制集成通过；JS/JSON/WXML 结构、文档本地链接及围栏检查通过。这些是主机验证，**微信官方编译器、手机、两块实物板、I2C/风扇及连续实机运行仍为 NOT RUN**。新代码已加入 CI 的主机步骤，最终构建结果以 [当前 PR checks](https://github.com/xuan511/embedded-smart-home/pull/1/checks) 的准确 SHA 为准。

本地补全官方 SDK 子模块的尝试仍遇到 GitHub 网络错误，未冒充完整 Windows SDK 安装通过；ESP 固件复验继续使用 CI 中固定 SDK、完整子模块和官方安装/构建流程。

## 2026-11-12 网络扩展 / Network extension

新增 Wi-Fi STA、官方 ESP-MQTT 1.0.0、带令牌 LAN HTTP 接口、微信小程序及共享 JSON 校验。没有升级 ESP-IDF/BSP、没有改变 USB-UART 接线。实现提交 `61275fabba536838bd9bf751f1b75e866a1fba5d` 的 [CI 实际结果](https://github.com/xuan511/embedded-smart-home/actions/runs/43062818208) 五个 job 全部 success：默认/SD/模拟 ESP 配置、STM32 四阶段、主机测试。随后平面 JSON 预校验、HTTP 错误关闭连接及依赖锁文件的收尾修订，必须以对应新提交的 PR checks 为准，不借用前一提交的成功。

已读取 job 原始日志核对：SDK `d35ea023029363d97c42565f85e0db23486f26b2`、完整递归子模块 OK、GCC 16.1.0、环境检查 PASS、cJSON 1.7.19、MQTT 1.0.0、Project build complete。新依赖锁文件取自本次外设配置 CI 产物，其 ZIP SHA256 为 `98529653731dbcc639437505af3d81278250def5896f1a3c88746714edb5f04b`。

| 本轮范围 | 代码完成 | 编译通过 | 主机测试通过 | 真机验证通过 |
| --- | --- | --- | --- | --- |
| Korvo Wi-Fi/HTTP/ESP-MQTT/LCD 扩展 | YES | CI 三配置 PASS（以上提交） | JSON 与状态交互 PASS；ESP 网络运行时未运行 | NOT RUN |
| STM32 传感器、风扇/灯及规则 | YES，沿用真实驱动 | 本地 Arm GNU 14.2.1 阶段 4 PASS，CI 四阶段 PASS | 控制/协议 PASS；电气驱动未测试 | NOT RUN |
| 微信小程序客户端 | YES | JS 语法/JSON 静态检查；未在微信工具编译预览 | 实际 client.js 经本机 HTTP/MQTT 夹具 PASS | NOT RUN |
| MQTT 数据传输 | YES | 已进入 ESP 固件构建 | 实际本机 TCP 发布/订阅、异常断线遗嘱 PASS | NOT RUN（ESP-MQTT 运行时） |
| 手机阈值保存 | YES，NVS 成功后再修改/同步 | ESP CI PASS | 量化/校验/运行时同步 PASS；NVS 不模拟为已验证 | NOT RUN |
| 连续运行、手机实机、负载实际动作 | 有验收方法和只读日志工具 | 工具可语法检查 | 不据夹具宣布实物成功 | NOT RUN |

本地已实际运行六套 C 测试，GCC 14.2.0、C11、Wall/Wextra/Werror/pedantic；CI 同时执行 ASan/UBSan。新增 `test_gateway` 检查重复键、非法字段、类型、溢出、嵌套、过长体、NUL、尾随数据、阈值量化、坏/过期值 null 和 physical_feedback=false。`tools/network-test` 使用真实 MQTT 连接、真实小程序客户端和实际生产 C 编解码/状态机；传感器输入始终为 TEST，HTTP/UART/时钟属于主机夹具。

主机未运行 USB Host 枚举、Wi-Fi 射频、ESP httpd/ESP-MQTT 任务、LCD/触摸、NVS 掉电、传感器 I2C、实际风扇和微信运行时。本机串口枚举无设备，未烧录。`live_check.py` 提供真实 HTTP 状态抓取，但当前未对实物运行；不把语法检查当成实机验收。

## 以下为此前双板实现的历史记录 / Earlier two-board history

日期 / Date: **2026-10-27**。本页对应双板版本；原提交 `bd7967a` 的 2026-10-26 编译记录是旧单板架构的历史结果，不能用作本轮双板编译或硬件证据。

This record is for the two-board revision. Historical build claims in `bd7967a` do not validate this revision or any physical hardware.

## 本次支持性复核与修订

官方能力与精确源码映射见 [SUPPORT_EVIDENCE](SUPPORT_EVIDENCE.md)，发布包及原理图字节标识见 [evidence-sources.json](evidence-sources.json)。下方原始大小/哈希专属实现提交 `7c69b1b26b6e7930b22a171229bde06f165ccb85`，不冒充本次时间修复后的新固件字节。

已重新查询该提交 [PR CI](https://github.com/xuan511/embedded-smart-home/actions/runs/40497571500)：三个 ESP 配置、主机测试、STM32 共五个 job 及其编译/测试步骤均 success。实际 job 日志确认固定 SDK、完整递归子模块、官方 install/export/idf.py 命令；host 日志显示 SANITIZE=1 和五套测试通过。

本修订修复 USB 队列丢失真实接收时间而可能把旧 STATUS 再次视为新数据的问题，新增延迟 STATUS/READY/ACK 与时钟回绕测试，五套本地主机测试通过。STM32 代码和线上格式未变；本次固件复验采用 CI 的完整官方安装流程。新提交结果按其准确 SHA 查看 [PR checks](https://github.com/xuan511/embedded-smart-home/pull/1/checks)，不能由旧提交的成功替代。

严格环境检查已加入 CI：精确 SDK 提交、未改动的 SDK 跟踪源码、完整匹配的递归子模块、禁用检查绕过、GCC 16.1.0。本机先前的下载优化仅保留为历史记录，不充当完整官方安装验证。所有真机项目仍为 NOT RUN。

## 原始实现提交的分项状态 / Implementation revision results

| 范围 / Scope | 代码完成 / Implemented | 编译通过 / Built | 主机测试通过 / Host-tested | 真机验证通过 / Hardware-tested |
| --- | --- | --- | --- | --- |
| 共享协议、滞回、有效性 / Protocol and control | YES | YES, host + STM32 | PASS | NOT RUN |
| Korvo 会话、阈值同步、过期状态 / Session, sync, stale handling | YES | PASS, ESP + host | PASS | NOT RUN |
| STM32 阶段 1 / Link-only stage | YES | PASS | Endpoint PASS | NOT RUN |
| STM32 阶段 2 / Test data + LED | YES | PASS | Endpoint PASS | NOT RUN |
| STM32 阶段 3 / Actual sensor drivers + LED | YES | PASS | Rules/CRC PASS; electrical I/O not host tested | NOT RUN |
| STM32 阶段 4 / Real sensor and GPIO drivers | YES | PASS | Endpoint/integration PASS; electrical I/O not host tested | NOT RUN |
| Korvo USB/LCD/NVS/optional SD integration | YES | PASS, 3 configurations | State/protocol PASS; USB/LCD/NVS/SD not host tested | NOT RUN |
| 连续运行 / Continuous operation | Test procedure provided | — | — | NOT RUN |

## 本轮已实际运行 / Checks actually run

`python tools/test_host.py` 在 Windows 的 GCC 14.2.0 上，以 C11、`-Wall -Wextra -Werror -pedantic` 编译并运行五套生产代码测试：

- `test_core`：启动、滞回边界、通道独立故障、过期、模式、配置、SHT CRC/换算。
- `test_link`：分包/粘包、超长、字段数量与范围、整数溢出、半帧超时、换行恢复、往返编码。
- `test_stm32_controller`：握手/CONFIG 顺序、ACK、会话与重放、手动失联、自动运行、阶段限制、新会话手动关断。
- `test_remote`：旧 ACK、配置在途更新、请求不提前改状态、数据年龄、毫秒回绕、序号耗尽、阈值量化。
- `test_integration`：生产编解码连接两端状态机，覆盖读数、操作/应答、断线、重连、自动独立运行、单向断线。

All five suites pass. These execute actual shared C code on the host; they do not emulate USB enumeration, sensor electrical behavior, LCD/touch, NVS flash or load movement. Sanitizers were **not run in this Windows check**; the old container sanitizer result is not reused.

STM32 实际交叉编译器 / Actual compiler: **Arm GNU 14.2.1**。四阶段均 CMake + Ninja、`-Wall -Wextra -Werror`，Flash 链接上限 65536 bytes、SRAM 20480 bytes：

| Stage | Flash bytes | Static data/BSS bytes | Reserved stack bytes | Result |
| --- | --- | --- | --- | --- |
| 1 | 5260 | 528 | 2048 | PASS |
| 2 | 5648 | 528 | 2048 | PASS |
| 3 | 6652 | 528 | 2048 | PASS |
| 4 | 6692 | 528 | 2048 | PASS |

栈预算来自链接预留及编译 `.su` 静态分析，不是实测运行时栈峰值；无堆分配。默认 LED 配置 PC13 低有效仅为待核默认，编译通过不证明学习板 LED 接在这里。

The stack reserve is a build budget, not a measured high-water mark. The default LED mapping remains unconfirmed for the user's learning board.

## ESP32 固定构建环境 / ESP32 build baseline

- Target: `esp32s31`.
- ESP-IDF: `d35ea023029363d97c42565f85e0db23486f26b2` (6.2-dev), unchanged from the repository baseline.
- RISC-V toolchain: `esp-16.1.0_20260609`, GCC 16.1.0.
- BSP 1.0.1, LVGL 9.6.0~1, USB 1.6.0, CP210x VCP 2.2.0, CDC ACM 2.4.1. Existing locked dependencies retained; only the two selected USB driver dependencies were added.
- Python 3.11.0; CMake 3.31.5; Ninja 1.13.2 for the final builds. Initial Ninja 1.12.1 builds hit the Windows 260-character path limit in optional configurations; no firmware/SDK source patch was used to bypass it.

本机使用工作目录中的独立 SDK/tool 环境，没有改动用户原 SDK。必要 SDK 子模块均按 gitlink 精确提交获取；本机仅跳过无关目标子模块的自动下载检查，未改官方驱动或替换硬件函数。正常用户按 README 完整初始化所有子模块即可，无需该本地下载优化。

The local SDK/tool environment is isolated. Required submodules use exact pinned commits. Only automatic fetching/checking of unrelated target submodules is skipped locally; SDK sources/drivers are not patched. Normal users should initialize all submodules as documented.

## ESP32 实际构建结果 / Actual ESP32 builds

所有配置均保留 LCD/触摸，`BSP_SD_FORMAT_ON_MOUNT_FAIL=n`。USB 配置不使用 Korvo 的外接 GPIO；模拟配置明确关闭真实链路。

| Profile | LCD/touch | USB | SD logging | Simulation | App bytes | Result |
| --- | --- | --- | --- | --- | --- | --- |
| Default | ON | ON | OFF | OFF | 1444496 | PASS |
| external.defaults | ON | ON | ON | OFF | 1547008 | PASS |
| simulation.defaults | ON | OFF | OFF | ON | 1436544 | PASS |

应用 BIN SHA-256 / Application hashes:

- Default: `8bdef836383c9b44d917e3bec93296fb0175cc1cb2b835c37aba5720dae1771f`
- SD: `9119b07d0d315d2aedc184d0b80297633add965f420dd19b1b466bbc3c544732`
- Simulation: `77b5153ce1489f75d33ea0e03dae48cd1f23cc6088bbdccce2e54e84191f9276`

本轮最终三个 Ninja 构建进程退出码均为 0，应用和 bootloader 分区大小检查通过。交付包 evidence 目录保留主机测试及最终编译日志；firmware 目录提供对应配置和固件。不同目录/构建时间可能产生不同 BIN 字节，哈希只标识本次产物，不是跨环境可重复哈希保证。

All three build processes exited 0 and passed partition-size checks. Hashes identify those artifacts; paths/build times may change rebuilt bytes. The implementation commit CI was independently rechecked: [PR run 40497571500](https://github.com/xuan511/embedded-smart-home/actions/runs/40497571500) and [push run 40497527431](https://github.com/xuan511/embedded-smart-home/actions/runs/40497527431) completed successfully. These are results for that exact commit, not proof of hardware operation or of later revisions.

复现（已激活固定 SDK 的工程根目录）/ Reproduce from the activated fixed SDK:

```powershell
idf.py --preview set-target esp32s31
idf.py --preview build
idf.py --preview -B build-sd -D SDKCONFIG=build-sd/sdkconfig -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;configs/external.defaults" build
idf.py --preview -B build-sim -D SDKCONFIG=build-sim/sdkconfig -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;configs/simulation.defaults" build
python tools/test_host.py
cmake -S stm32 -B stm32/build-stage1 -G Ninja -DSTAGE=1
cmake --build stm32/build-stage1
```

STM32 阶段 2/3/4 用独立目录和对应 `-DSTAGE=N`。验收仍须在实物完成，不能由上表替代。

## 真机验证与下一步 / Hardware and next action

**本轮没有执行实物烧录或联调；所有真机结果 NOT RUN。** 未验证 USB 枚举/拔插、LCD/触摸、microSD 并行使用、UART 电平/时序、学习板 LED、真实传感器、驱动/负载动作、断电默认状态、NVS 掉电保存和连续运行。

No physical flashing or hardware integration was performed. All hardware checks remain NOT RUN. Do not describe an ON report as verified physical fan rotation.

下一步只做 [ACCEPTANCE 阶段①](ACCEPTANCE.md)：核实转串口芯片、电平及 STM32 供电/SWD，烧录 link-only 固件，记录握手、断线、重连。通过后再推进测试数据/LED、传感器、负载和保存/连续运行。
