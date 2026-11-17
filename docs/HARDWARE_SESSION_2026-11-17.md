# 2026-11-17 实物联调记录与下一步

本页记录当前两块实物板的结果；其他人的同型号学习板仍须从 [验收表](ACCEPTANCE.md)重新核对。源码、编译、主机测试和实物观察分开记录，不将 TEST 常量当作真实环境读数。

## 当前烧录版本

| 项目 | 本次实际使用 |
| --- | --- |
| Korvo | [f5c1de0](https://github.com/xuan511/embedded-smart-home/commit/f5c1de00c325c17576c6d337ff091e287a0f98cb)，默认真实 USB 模式；原配 LCD/触摸保留 |
| STM32 当前 | [282c043](https://github.com/xuan511/embedded-smart-home/commit/282c04311075162d36c063db6d00f1ff8862a28f)，`STAGE=2 LED_PORT=C LED_PIN=13 LED_ACTIVE_LOW=1` |
| STM32 构建 | Arm GNU 14.2.1、CMake/Ninja；Flash 5,648 bytes，静态 RAM 2,576 bytes；64KB/20KB 链接限制 |
| STM32 ELF SHA-256 | `9a98bfb4438cacd7ce68badc1c5ccaed9e13d6febbd9f960570133ff1bf975ae` |
| STM32 BIN SHA-256 | `1e44fa67a52edc087d381157c43f6140466853e458e179ca5c925680a9049de7` |
| 下载工具 | 本机已有的 Espressif OpenOCD `0.12.0-esp32-20260424`，原生 ST-Link / `stm32f1x`；`program ELF verify reset exit` 返回 0、`Verified OK` |

该源码的 [CI run 44081668296](https://github.com/xuan511/embedded-smart-home/actions/runs/44081668296) 六项均 success：ESP 默认、external、simulation、network，STM32 四阶段构建，host 检查。本地亦已构建 STM32 四阶段：Flash 分别 5,260 / 5,648 / 6,652 / 6,692 bytes，静态 RAM 均 2,576 bytes。PC13 高有效配置的负向检查按预期被 CMake 拒绝。后续纯文档提交不改变本次烧录文件。

ESP 本机完整 SDK 安装尚未通过，实际烧录使用固定 SDK 的 CI 产物；不将成功烧录写成 Windows 本地完整 SDK 已就绪。此前备份、首次 LCD 失败和修复过程见 [VALIDATION](VALIDATION.md)。

## 实际连接与测试条件

- Korvo 调试串口为 COM10，CH340G 插 Korvo USB-A；模块 `TXD→PA10`、`RXD→PA9`、`GND→GND`，115200/8N1。模块电源输出及 DTR/RTS 不接 STM32。
- STM32 由当前 ST-Link 供电和 SWD 下载，板上 Type-C 已移除。本轮没有连接真实传感器、外部灯或风扇。
- 数据线接在面包板孔内；必须确认与目标 A10/A9 排针同组五孔相通，不能以“靠近排针”判断连通。
- 用户没有万用表。串口电平未实测，供电与 FT 输入的限定依据、掉电回灌问题和结束断线顺序见 [UART_ELECTRICAL](UART_ELECTRICAL.md)。本次功能测试不等于完整电气验收。
- 用户报告电脑睡眠后，拔插的是 **ST-Link→PC 和 Korvo→PC 两个连接**，随后恢复 ONLINE/SYNCED；这不是 CH340G 单独 USB 热插拔测试，没有受控记录其失电时序。

## 观察结果

| 项目 | 实际结果 | 验证边界 |
| --- | --- | --- |
| 阶段 1 最小链路 | CH340G `1A86:7523` 打开，`stage=1 online=1 synced=1`；双向应答、运行时阈值同步及调试暂停恢复通过 | 无环境样本，`stale=1` 正常；原固件完成握手，没有采用 CH340 初始化实验补丁 |
| 阶段 2 上传 | 串口为 `STM32 TEST DATA stage=2 online=1 synced=1 stale=0 pending=0`，30°C、55%RH、50 lux，`source=1`；用户确认 LCD TEST 显示正确 | 约每秒调度的固定测试值；没有真实环境测量或精度测试 |
| LCD→LED | 用户确认点击 Light toggle 后板载 LED 亮起，再点熄灭；串口也记录 SET 请求，独立 on/off 命令收到 `STM32 ACK result=0` 和 light=1/0 | 确认这块板的 PC13 低有效映射可工作；板上限流电阻及 LED 电流未测，不推广到其他板型 |
| 风扇阶段限制 | `home fan on` 收到 `result=3`，返回 light=0、fan=0 | 阶段 2 不支持风扇；没有连接或观察实际风扇 |
| 已有读数后的失联 | 两端继续供电，ST-Link 暂停 STM32 CPU 10 s；Korvo 为 online=0、synced=0、stale=1、faults=1/1/1、outputs_known=0；恢复后自动回到 stage=2、source=1、fresh | 实测状态字段；LCD 源码据 fault 显示 `-- [STALE]`，此次暂停期间未另行取得屏幕照片；不等于手动负载超时或物理断电测试 |
| 最终状态 | MANUAL，light=0、fan=0；阈值仍为 28/26°C、100/200 lux | 未新增保存或改动 NVS |

串口 `Last T=...` 是保留的历史数值；失联时必须同时看 faults、stale、source 和 outputs_known，不能单独抄作正常采样。测试脚本最初错误要求串口 Last 数值也变成 `--`，该断言失败已保留在本地；按实际接口检查故障/来源/已知状态后复测通过。产品 LCD 本身使用 `--` 隐藏故障读数。

原始日志、烧录文件和备份在本机私有 `outputs/stm32-hardware-2026-11-17` 留存；[证据索引](hardware-session-2026-11-17.json)记录关键文件哈希和本次结论。原 Flash 备份、探针序列号和硬件照片不上传公开仓库。

## LED 配置修改的官方依据

[ST DS5319 Rev20](https://www.st.com/resource/en/datasheet/stm32f103c8.pdf) 的 PC13～PC15 注释限定低电流、2MHz，并禁止作为 LED 电流源。当前低有效板载 LED 使用 **2MHz 开漏**：ON 下拉灌电流，OFF 释放；CMake 拒绝 PC13～PC15 高有效配置。实际板上仍须具有限流电路，软件配置不替代电阻/电流核对。

## 复现本次 ST-Link 下载

常规 Windows 安装与 CubeProgrammer 操作继续按 [完整教程第 6 节](BEGINNER_GUIDE.zh-CN.md#6-单独烧录-stm32-阶段-1)。本机没有找到 CubeProgrammer，本次使用已安装的官方 Espressif OpenOCD 执行 SWD 下载；这是下载工具的实测记录，STM32 仍只维护一套 GNU+CMake+Ninja 构建方式。

先构建阶段 2；以下路径必须换成自己确实存在的安装和工程位置，运行时关闭其他占用 ST-Link 的程序：

```powershell
cmake -S stm32 -B stm32/build-stage2 -G Ninja -DSTAGE=2 -DLED_PORT=C -DLED_PIN=13 -DLED_ACTIVE_LOW=1
cmake --build stm32/build-stage2
$probeTool = 'C:\Espressif\tools\openocd-esp32\v0.12.0-esp32-20260424\openocd-esp32'
$stageElf = (Resolve-Path 'stm32/build-stage2/home_stm32.elf').Path.Replace('\', '/')
& "$probeTool\bin\openocd.exe" -s "$probeTool\share\openocd\scripts" -f interface/stlink.cfg -c 'transport select swd' -f target/stm32f1x.cfg -c 'gdb port disabled' -c 'tcl port disabled' -c 'telnet port disabled' -c "program {$stageElf} verify reset exit"
```

依据：[OpenOCD adapter 配置](https://openocd.org/doc/html/Debug-Adapter-Configuration.html)、[Flash programming](https://openocd.org/doc/html/Flash-Programming.html)。应看到目标识别、Programming Finished、Verified OK、Resetting Target 和退出码 0；连接失败不执行解锁或批量擦除。ST-Link 不同型号的排针不能照搬。

## 下一步：只准备真实传感器

用户目前只有 DHT11，所给截图是包含光敏电阻、热敏电阻、TB6612 等名称的配套资料目录，不能据此确认实物电路。DHT11 与本工程 SHT3x 驱动不兼容；光敏电阻也不能直接套用 BH1750 的 lux 换算。为沿用已经构建和主机测试过的驱动，本轮不增加 DHT11/ADC 分支，推荐准备：

| 数量 | 模块 | 采购/接线前要确认 |
| --- | --- | --- |
| 1 | SHT30 或 SHT31 **I²C 成品模块** | 支持 3.3V、预焊排针或有现成线缆；SHT3x-DIS，地址可选 0x44 |
| 1 | BH1750 成品模块 | 支持 3.3V、预焊排针；地址可选 0x23；不能用普通光敏电阻板替代 |
| 按需 | 短杜邦线；两只 4.7kΩ 上拉电阻 | 模块已带上拉时先核对，无需重复堆加；上拉只能到 3.3V |

接线计划：两模块 `VCC→STM32 3V3`、`GND→GND`、`SCL→PB6`、`SDA→PB7`，ADDR 按模块电路选 GND 对应地址。模块排针顺序随板型变化，到手后按丝印和模块说明确认再接；PB6/PB7 不是排针“第 6/7 个孔”。先取下 UART TXD/RXD，再给两侧断电改线；恢复时按已核实的供电条件操作。

到手后只烧 `STAGE=3`，保持 PC13 低有效；确认来源变成 `STM32 SENSORS/source=2`，再做遮光趋势、温湿度响应及单传感器故障/恢复。**现在不烧阶段 3，也不接 TB6612、灯或风扇。** 传感器、驱动/实际负载、物理掉电、SD、MQTT、手机与长时间运行继续记 NOT RUN。

模块/器件依据：[Sensirion SHT3x-DIS](https://sensirion.com/media/documents/213E6A3B/63A5A569/Datasheet_SHT3x_DIS.pdf)、[Espressif BH1750 驱动](https://github.com/espressif/esp-iot-solution/tree/7a813417274c663226601f390668b9c8e5eec768/components/sensors/light_sensor/bh1750)。具体成品模块的稳压、上拉和 ADDR 电路仍以卖家/厂家该版本资料为准。
