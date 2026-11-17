# Windows 独立烧录：复现已经验证的两板程序

本教程解释 2026-11-17 实际使用的工具，先复现 **阶段 2 TEST 数据 + LCD 控制 STM32 板载 LED**。芯片、固件和校验结果见 [实物记录](HARDWARE_SESSION_2026-11-17.md)。暂不连接真实灯或风扇。

| 板子 | 实际烧录工具 | 电脑到板子的通道 | 写入文件 |
| --- | --- | --- | --- |
| Korvo | 乐鑫 esptool **5.6.0** | PC → Korvo **UART Type-C**，本次 COM10 | bootloader、partition-table、应用，共三个 BIN |
| STM32 | 已安装的 Espressif OpenOCD **0.12.0-esp32-20260424** + ST-Link | PC → ST-Link → STM32 SWD | `home_stm32.elf` |

CH340G 插在 Korvo USB-A，用于两板运行时通信。STM32 的 Type-C 不参与此次下载。本次未用 CubeProgrammer 图形界面；[完整教程](BEGINNER_GUIDE.zh-CN.md)中的 CubeProgrammer 是另一种下载说明，不是此次实测工具。STM32 始终只采用 GNU+CMake+Ninja 构建。

**烧录与编译是两步。** 本次 Korvo 使用固定 SDK 的 CI 已编译产物，本机完整 ESP SDK 仍未就绪；STM32 使用本地 GNU 编译产物。以下操作不需要重新编译，也不安装或升级现有工具。换电脑时按完整教程安装环境，取得同一提交的固件后填写自己的路径；GitHub 源码 ZIP 本身不含这些本地二进制文件和工具。

## 1. 准备电脑、接线和路径

1. Windows 按 Win，搜索 **PowerShell** 并打开；正常用户权限即可。看到 `PS ...>` 后粘贴命令并按 Enter。命令前面的 `PS ...>` 是提示符，不需要输入。
2. 关闭其他串口助手和 monitor，释放 Korvo COM 口；关闭占用 ST-Link 的其他下载/调试程序。
3. Korvo 保持原配 LCD/触摸，UART Type-C 接电脑，Power Type-C 保持稳定 5V。设备管理器 → 端口中核对它的 COM 号，本次为 COM10。不要把独立 CH340G 的电脑端 COM 号填在这里。
4. STM32 保持本次已经验证的 ST-Link 接线：SWDIO→PA13、SWCLK→PA14、GND→GND，BOOT0=0；当前该探针的 3.3V 输出给学习板供电，STM32 Type-C 已移除。其他探针须查自己的排针/电源说明，不能照搬。
5. 当前 UART 两侧保持供电。如果需要重新接线或收工，先取下 CH340G 的 TXD/RXD，再关闭任一侧电源；具体条件见 [UART_ELECTRICAL](UART_ELECTRICAL.md)。

在 PowerShell **先填入自己的实际路径**。`$...` 是本窗口保存的变量；开新窗口须重新设置。`&` 用于运行变量指向的程序。

```powershell
$pythonTool = 'C:\实际Python目录\python.exe'
$korvoBuild = 'C:\实际Korvo固件目录\build'
$stm32Elf = 'C:\实际STM32固件目录\home_stm32.elf'
$probeRoot = 'C:\Espressif\tools\openocd-esp32\v0.12.0-esp32-20260424\openocd-esp32'
$korvoPort = 'COM10'
```

本次电脑上 Python 是会话目录下 `work/idf-tools/python_env/idf6.2_py3.11_env/Scripts/python.exe`；Korvo 固件目录是 `outputs/korvo-hardware-2026-11-17/firmware-default-f5c1de0/build`；STM32 ELF 是 `outputs/stm32-hardware-2026-11-17/stage2/home_stm32.elf`。这些 `work`、`outputs` 目录位于本次会话根目录，区别于其中的 `work/repo` Git 仓库。聊天中提供了这台电脑可以直接粘贴的绝对路径。

先检查工具和文件，此段不连接或写入板子：

```powershell
& $pythonTool -m esptool version
& "$probeRoot\bin\openocd.exe" --version
Test-Path "$korvoBuild\bootloader\bootloader.bin"
Test-Path "$korvoBuild\partition_table\partition-table.bin"
Test-Path "$korvoBuild\embedded_smart_home.bin"
Test-Path $stm32Elf
```

应分别看到版本 5.6.0、0.12.0-esp32-20260424，四个文件检查均为 `True`。有 `False` 或找不到程序就先修正路径。

## 2. 先重刷 STM32 阶段 2

以下命令开始真正写入 STM32，会复位该板。保持供电，不操作接线。ELF 已含 Flash 地址，无需另填 `0x08000000`。

```powershell
$stm32ElfForOcd = (Resolve-Path -LiteralPath $stm32Elf).Path.Replace('\', '/')
& "$probeRoot\bin\openocd.exe" -s "$probeRoot\share\openocd\scripts" -f interface/stlink.cfg -c 'transport select swd' -f target/stm32f1x.cfg -c 'gdb port disabled' -c 'tcl port disabled' -c 'telnet port disabled' -c "program {$stm32ElfForOcd} verify reset exit"
$LASTEXITCODE
```

成功依据：目标识别为 Cortex-M3，Flash 64 KiB，最后有 `Programming Finished`、`Verified OK`、`Resetting Target`，退出码为 **0**。过程暂停/复位 STM32 时 Korvo 暂时显示失联属于预期，运行恢复后应重新同步。连接成功的第一行不能代替最后的校验结果。

## 3. 再重刷 Korvo

以下是**本次已验证 f5c1de0 默认固件**的实际参数，来源为该产物的 `flasher_args.json`。仅在使用这组文件时原样使用；后续新固件要按自己的构建参数烧录，不能照搬 ESP32-S3 地址或混用不同提交的三个 BIN。

```powershell
Push-Location -LiteralPath $korvoBuild
try {
    & $pythonTool -m esptool --chip esp32s31 --port $korvoPort --baud 460800 --no-stub --before default-reset --after hard-reset write-flash --flash-mode dio --flash-size 16MB --flash-freq 80m 0x2000 bootloader/bootloader.bin 0x8000 partition_table/partition-table.bin 0x10000 embedded_smart_home.bin
    if ($LASTEXITCODE -ne 0) { throw 'Korvo flash failed; inspect the error above.' }
} finally {
    Pop-Location
}
```

成功依据：芯片识别为 **ESP32-S31**，三个区域写入后均有 `Hash of data verified.`，最后复位运行并回到 PowerShell。不要关闭窗口或让电脑睡眠；本次应用写入耗时约 48 秒，其他传输速度可能不同。只写所需区域，不执行整片 erase-flash，不清空现有 NVS。

## 4. 自己打开串口并验收

使用现有 Python 附带的 pyserial miniterm，115200/8N1，无流控，初始 DTR/RTS 关闭：

```powershell
& $pythonTool -m serial.tools.miniterm $korvoPort 115200 --eol CR --raw --dtr 0 --rts 0
```

此后在串口窗口按 Enter，再输入下列 **设备命令**。这些命令不在 PowerShell 提示符下输入；每次操作后等约 1 秒，pending 时继续等应答。

```text
home status
home light on
home status
home light off
home status
```

应看到 `STM32 TEST DATA stage=2 online=1 synced=1 stale=0`、30°C/55%RH/50 lux；灯操作后 `STM32 ACK ... result=0`，reported light 为 1/0，同时板载 LED 亮/灭。也可直接点击实物 LCD 的 Light toggle 两次观察。`Queued locally` 只表示请求已排队，须继续看 ACK、状态返回和 LED。

这些是固定 TEST 数据。阶段 2 没有真实环境采集，风扇命令返回不支持；不能把它当作传感器或外部风扇验收。按 **Ctrl+]**（Ctrl 加右方括号键）退出 miniterm，再烧录前先退出，释放 COM 口。

## 5. 常见错误与以后修改代码

| 现象 | 先处理 |
| --- | --- |
| 找不到路径/文件 | 回到第 1 步核对四个变量；不要把“仓库目录”当作“构建产物目录” |
| COM10 Access denied/无法打开 | 退出 miniterm/串口助手；设备管理器重新核对 Korvo UART 端口 |
| Korvo 一直 Connecting | 检查 UART 数据口和数据线；按住 BOOT，按一下 RESET，松开 BOOT，再重试；供电保持 |
| Korvo 连接成功但传输超时 | 保持其他参数不变，将 `--baud 460800` 改成 `--baud 115200` 重试；不要改芯片或地址 |
| OpenOCD 找不到 ST-Link | 检查探针 USB、设备管理器驱动和是否被其他程序占用；按原厂工具说明处理，不盲目替换驱动 |
| ST-Link 能找到、target 失败 | 检查目标供电、GND、SWDIO/SWCLK、BOOT0；不要先执行解锁/全片擦除 |
| 显示 stage 1、没有 TEST | STM32 刷入了 link-only ELF；核对选的是阶段 2 文件 |
| ONLINE 但 SYNCING | 保存完整状态/日志，先排查同步；不将“USB 打开”单独视为成功 |

以后只改 STM32 时，先在仓库根目录执行，成功后将 `$stm32Elf` 改为新构建文件，重复第 2 节即可：

```powershell
cmake -S stm32 -B stm32/build-stage2 -G Ninja -DSTAGE=2 -DLED_PORT=C -DLED_PIN=13 -DLED_ACTIVE_LOW=1
cmake --build stm32/build-stage2
$stm32Elf = (Resolve-Path 'stm32/build-stage2/home_stm32.elf').Path
```

以后改 Korvo 时，先按完整教程补齐并激活固定 SDK，`python tools/check_environment.py` 通过后再 `idf.py --preview build`。激活 SDK 的工程根目录可用 `idf.py --preview -p COM10 flash monitor`，工具会使用该次构建的下载参数。当前重刷旧产物不能证明新源码已编译或已生效。

官方依据：[乐鑫 ESP32-S31 esptool 写入文档](https://docs.espressif.com/projects/esptool/en/latest/esp32s31/esptool/basic-commands.html)、[OpenOCD program/verify/reset](https://openocd.org/doc/html/Flash-Programming.html)、[OpenOCD adapter 配置](https://openocd.org/doc/html/Debug-Adapter-Configuration.html)、[pyserial miniterm](https://pyserial.readthedocs.io/en/latest/tools.html#module-serial.tools.miniterm)。实际版本、命令和成功日志记录在当日实物记录中。
