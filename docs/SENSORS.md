# 温湿度、光照与中文触控面板 · v0.4.0

**先让两板显示 S2 测试数据，再用 S3 接入传感器。** 两个阶段都只控制既有 PC13 低有效板载灯。本版没有要求接入风扇、电机、继电器或市电负载。阶段 2 的固定读数不能用于论文中的真实采集实验。

## 1. 买什么

| 数量 | 选择 | 确认事项 |
| --- | --- | --- |
| 1 | SHT30-DIS 温湿度 I²C 模块，SHT31-DIS 也可 | 选已焊针、整板支持 3.3 V、地址 0x44 的版本。避免模拟输出款 |
| 1 | BH1750FVI 光照 I²C 模块，常见 GY-302 | 选整板支持 3.3 V、地址 0x23 的版本。不要用光敏电阻板替代 |
| 若干 | 短杜邦线、面包板 | 两模块并联。先核对板载上拉，缺少时为 SCL、SDA 各补一只约 4.7 kΩ 到 3.3 V |

两块模块覆盖温度、相对湿度和照度，共用两根信号线，省去模拟标定。没有加入 DHT11 或其他额外驱动。芯片资料见 [Sensirion SHT3x-DIS](https://admin.sensirion.com/media/documents/213E6A3B/63A5A569/Datasheet_SHT3x_DIS.pdf) 与 [ROHM BH1750FVI 数据手册镜像](https://www.laskakit.cz/user/related_files/bh1750fvi-e-186247.pdf)。成品模块稳压、电平和地址焊盘仍以实际电路为准。

## 2. 接线

沿用 STM32F103C8T6、ESP32-S31-Korvo-1 V1.1 及 CH340G。先取下 UART 两根信号线，再给两板断电改线。不得用单侧掉电的方式测试断线，避免经信号脚反向供电。参见 [UART 电气条件](UART_ELECTRICAL.md)。

| STM32 丝印 | SHT30 | BH1750 | 说明 |
| --- | --- | --- | --- |
| 3V3 | VCC/VIN | VCC/VIN | 确认两板均支持 3.3 V，信号上拉也只能到 3.3 V |
| GND | GND | GND | 共同参考地 |
| PB6 | SCL | SCL | 软件 I²C 时钟 |
| PB7 | SDA | SDA | 软件 I²C 数据 |

ADDR 按模块说明选择低电平地址。不要按排针的物理序号找 PB6/PB7。避免温湿度模块紧贴稳压器和屏幕，避免光照模块直对背光。两模块共用总线，单个器件把 SDA 持续拉低时可能导致两路都失败。

Korvo USB-A 插 CH340G。模块 TXD 接 PA10、RXD 接 PA9、GND 共地，保持 115200/8N1。只用已确认 3.3 V 的 UART 电平，不接模块 VCC、DTR 或 RTS。两侧都有正常供电、共地后再恢复信号线。电脑调试使用 Korvo 自己的 UART Type-C。

## 3. 上电验收

1. 若模块尚未到货，先用阶段 2。首页应显示“S2 / 测试数据”、30.0 °C、55.0 %、50 lx。点板载灯，核对 PC13 和诊断页 ACK，确认手动模式。点自动，恢复阈值控制。S2、S3 均不能开启风扇。
2. 接好两模块后只需换 STM32 阶段 3，Korvo 继续使用同一个固件。等到“S3 / 实时采集”和“USB 已同步”。新一轮从约 185 ms 后才有结果。调试串口输入 `home status`，应有 `stage=3 online=1 synced=1 stale=0`、`source=2` 和 `faults(T/H/L)=0/0/0`。间歇的 pending 可能来自心跳。
3. 遮住光照模块数秒再移开，确认照度随之变化。手靠近温湿度模块观察趋势，不触摸敏感面或向其吹水汽。曲线保留最近 24 秒，每秒一格，当前格随读数更新。各通道独立缩放，底部列出窗口最小和最大值。缺测留空，不补零。
4. 默认自动模式下照度 ≤100 lx 开灯、≥200 lx 关灯，中间保持原状态。若现场无法达到该范围，在“阈值设置”中按实测亮暗选择两个门限。开灯值必须低于关灯值，风扇开启温度必须高于关闭温度。S3 允许配置风扇阈值，只有 S4 驱动风扇。点“应用设置”后先看保存结果，再看 USB 已同步。重新启动后检查数值是否保持。旧 NVS 可能已有不同配置。
5. 分别断电移除其中一块模块后重启。缺失通道应显示故障和 --，另一块应继续更新。恢复接线后应自行重新采集。自动模式下光照失效关灯，温度失效关闭对应风扇输出。手动模式按用户命令工作。
6. 双板保持供电，用原有调试暂停方式测试失联。ESP 应显示离线、读数无效并禁用控制。手动控制超过 5 秒没有新有效命令或心跳，STM32 关闭输出。重新握手可能更早关断。自动模式在已有有效配置后独立继续。恢复连接应重新同步阈值，不重放旧操作。ACK 仅表示控制器接受命令，不能证明负载实际动作。

## 4. 双板时序和排错

STM32 约每秒启动一轮 BH1750 单次高分辨率转换与 SHT3x 高重复性转换。返回主循环处理 UART 和控制任务，等待期结束后分别读取并检查温湿度两段 CRC。I²C 位操作仍为同步，原有总线恢复和时钟拉伸超时继续生效。读取成功或失败都在本轮完成时发布 STATUS。样本年龄从本轮开始算，包含转换时间。默认 5000 ms 过期，过期阈值若设为 1000 ms，可能在两轮之间短暂过期。

| 现象 | 优先检查 |
| --- | --- |
| 一直离线 | CH340G 是否为 1A86:7523、TX/RX 交叉、共地、面包板是否同组、两个板子是否都有电 |
| 一直显示 S2 | 当前运行的是测试固件，核对 STM32 烧录文件和复位结果 |
| 温湿度同时故障 | SHT3x 是否为数字接口、地址是否 0x44、供电与接触、CRC 读错 |
| 只有照度故障 | BH1750 地址是否 0x23、供电、SCL/SDA |
| 三路都故障 | 两线是否接反、空闲电平、上拉、电源，断电后分别单接模块排查 |
| USB 正常但 Wi-Fi 离线 | 默认镜像未填网络凭据，采集和本地面板不依赖联网 |

按 [网络章节](NETWORK.md) 配好 LAN API 并重新编译后可采集验收记录。将示例 IP 换成诊断页显示的实际地址，令牌交互输入，文件名须未使用过。

```powershell
python tools/live_check.py --stage 3 --ip 192.168.1.88 --seconds 60 --output stage3.jsonl
```

默认不带参数仍按阶段 4 验收。阶段 3 要求真实来源、有效三路数据、链路在线同步、样本未过期且风扇为关。此工具检查回报，精度需要独立参考仪器。

## 5. 构建与主机复现

以下在源码根目录执行，固件工具和 SDK 版本见 [工程说明](../README.md)。Korvo 需已激活固定 S31 ESP-IDF 环境。电脑的原生编译器与芯片交叉编译器应分开使用。

```powershell
cmake -S stm32 -B stm32/build-stage3 -G Ninja -DSTAGE=3 -DLED_PORT=C -DLED_PIN=13 -DLED_ACTIVE_LOW=1
cmake --build stm32/build-stage3
idf.py --preview build
python tools/fetch_test_deps.py
python tools/test_host.py
python -m unittest discover -s tests -p test_live_check.py -v
node tests/test_miniprogram.cjs
python tools/build_bridge_fixture.py
npm ci --prefix tools/network-test
npm test --prefix tools/network-test
```

在安装好原生 GCC、G++、CMake 和 Ninja 的终端下，使用 ESP 已获取的 LVGL 9.6.0~1 和上一步 cJSON 测试依赖。生成的 raw 文件是 800×480 小端 RGB565 帧缓冲，内容来自测试夹具。

```powershell
cmake -S tests/lvgl -B build-ui-test -G Ninja
cmake --build build-ui-test -j 8
ctest --test-dir build-ui-test -V --timeout 40
```

Windows + MinGW 下还会生成 `build-ui-test/HomePreview.exe`，可直接运行。上半部分复用实际 LVGL 屏幕，下方按钮或数字键 1–5 分别模拟遮光、升温、温湿度断开、光照断开和双板断开，再按一次恢复。屏幕中的 USB、S3 与数据源反映模拟链路，只在内存里应用设置。程序不访问串口、网络和实际设备。运行 `HomePreview.exe --self-test` 可无窗口检查两端与面板的联合行为。

中文点阵采用 [Noto Sans SC](https://github.com/google/fonts/tree/main/ofl/notosanssc)，授权见 [OFL](../main/home_cn.OFL.txt)。源可变字体 SHA-256 为 `a3041811a78c361b1de50f953c805e0244951c21c5bd412f7232ef0d899af0da`。用 fontTools varLib.instancer 固定 wght=500，再用 lv_font_conv 1.5.3 按 main/home_cn.c 头部参数生成。更改中文文案时同步更新字形子集，保留授权。
