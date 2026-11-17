# CH340G 驱动替换核查（2026-11-16）

**2026-11-17 实物补充：** 原定官方驱动已打开本次 `1A86:7523` 模块，阶段 1 握手/同步及阶段 2 TEST 数据/LCD→LED 通过；没有采用初始化实验补丁。UART 电平未实测，独立掉电和物理 USB 热插拔仍未验收。准确版本与证据见 [当日记录](HARDWARE_SESSION_2026-11-17.md)，电气条件见 [UART_ELECTRICAL](UART_ELECTRICAL.md)。下方发布包与主机测试保留原日期，不将它们冒充硬件测试。

基线提交 `136d5fcd23eaa523436c884c3f50785aadffec4f` 的 CP2102N 通信路径已按用户现有模块改为 **Korvo USB-A Host → CH340G USB 转 TTL → STM32 USART1**。STM32 固件、115200/8N1 和上层应用协议沿用。

## 官方发布包

实际下载并检查 [Espressif CH34x 2.2.1](https://components.espressif.com/components/espressif/usb_host_ch34x_vcp/versions/2.2.1) 的头文件、C 实现、manifest、CHANGELOG 和 Apache-2.0 LICENSE。发布包声明源码提交 [`1a7c5aa`](https://github.com/espressif/esp-usb/tree/1a7c5aa53c24f927cded80a9ea9a5f6a051dabcc/host/class/cdc/usb_host_ch34x_vcp)，不是按 master 猜接口。2.2.1 修复 DTR/RTS 极性。

| 项目 | 当前选择 |
| --- | --- |
| C API | `ch34x_vcp_open(CH340_PID_1, 0, ...)` |
| USB 身份 / 接口 | `1A86:7523` / 0 |
| 易错常量 | 发布头文件中 `CH340_PID=0x7522`，`CH340_PID_1=0x7523` |
| UART | 115200 baud，8 数据位，无校验，1 停止位，无 RTS/CTS 流控 |
| DTR / RTS | false / false，均不接 STM32 |
| 收发 | 由 CH34x 的厂商请求实现串口设置，继续使用 `cdc_acm_host` 数据接口 |

归档的 SHA-256、逐文件 SHA-256 与 registry component hash 记录于 [ch340g-evidence.json](ch340g-evidence.json)。用官方 Component Manager 对实际解压目录重新计算 component hash，与 registry 元数据及依赖锁一致。依赖锁用 Component Manager 更新，已检查其余所有组件记录与基线完全一致；ESP-IDF/BSP 不升级。

## 接线与验证边界

| CH340G 模块 | STM32 |
| --- | --- |
| TXD | PA10 / USART1_RX |
| RXD | PA9 / USART1_TX |
| GND | GND |
| VCC / 5V / 3V3 / DTR / RTS | 不连接 |

先按 [HARDWARE](HARDWARE.md)核对模块电路、TXD 空闲高电平和 RXD 输入门限；模块供电输出跳帽不能证明 UART 电平。电脑识别模块时使用 [WCH CH341SER Windows 驱动](https://www.wch.cn/downloads/CH341SER_EXE.html)，Korvo 固件使用上面的 Espressif Host 驱动；两者不是同一个安装位置。

主机新增测试编译并执行实际 `main/home_usb.c`，只对 FreeRTOS、BSP 和 USB API 使用替身，验证匹配 PID、串口参数、分包收帧、接收时间戳、断开清队列、重连退避、UART 设置失败和 TX 失败。替身不是 USB 控制器、CH340G 芯片或电气仿真；2026-11-16 核查时真机项目均为 NOT RUN，后续结果见 [VALIDATION](VALIDATION.md)。

旧 CP210x 包、手册及编译结果继续保存在历史证据文件中，不能替代本次 CH340G 的编译或实物验证。
