# QingqiAuto · 本地自动灌溉

[main.c](main.c) 是本仓库唯一正式应用入口。STM32F103C8T6 使用寄存器驱动，复位后保持 HSI 8 MHz。实机使用本地热点配置，公开版本的 `JOIN` 留空。

> **自动控制默认开启**。先隔离泵供电再烧录。空中探头会被识别为干燥，暂停调试可能冻结软件计时。

## 在 Keil 5 中构建

1. 安装 ARM Compiler 5 和 Keil.STM32F1xx_DFP 2.4.1，打开 [QingqiAuto.uvprojx](QingqiAuto.uvprojx)。
2. 原工程的启动汇编使用本机绝对路径。若文件不可用，在工程组中将其重新指向设备包的 `Device/Source/ARM/startup_stm32f10x_md.s`。保留一份启动文件和本目录的 main.c。不要另加定义 SystemInit 的文件。
3. 按[接线表](../../README.md#硬件与接线)检查 PB0 高电平触发，确认继电器 H 档与常开触点。编译后选择自己的 ST-Link。先让感应端处于湿润状态，隔离负载观察输出。
4. 板端已实现自动回差与故障停泵。实机配对关闭，`ENABLE_RELAY=1`、`PAIRED=0`。不要把网站目录的模板加入此工程。

## 网络与调试

`#define JOIN ""` 使用 ESP 已保存的 2.4 GHz 热点。如果 ESP 未保存热点，在本地私有副本配置入网命令。不要提交含凭据的源码和编译产物。

| Keil Watch | 判断方法 |
| --- | --- |
| `soil_raw`、`soil_avg`、`fault` | 检查单次采样、三次有效均值和故障位。越界时立即关输出。 |
| `soil_humidity`、`pump_on`、`mode` | 有效均值 ≥3018 启动，≤2725 停止。模式 3 表示超时保护。 |
| `esp_ok`、`wifi_ok`、`tcp_ok`、`mqtt_ok` | 依次核对 AT 应答、入网、TCP、MQTT。 |
| `report_count`、`last_ack`、`rx_errors` | 检查回执增长和接收异常。断网期间本地控制继续。 |

## 离线验证

需要 Python 3、Unicorn 2.1.4 以及 ARMCC 的 fromelf。Keil 构建时启用 map 输出，确认生成 `Listings/QingqiAuto.map`。在本目录运行以下命令。

```sh
python -m pip install unicorn==2.1.4
fromelf --bin --output=Objects/QingqiAuto.bin Objects/QingqiAuto.axf
python check_auto.py
```

[仿真脚本](check_auto.py)直接运行编译后的 ARM 指令，检查 PB0 写入、回差边界、越界停泵、超时保持关闭与湿端恢复。超时用例通过设置计时变量覆盖临界值，无法据此确认泵真实流量或缺水状态。
