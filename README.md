# 基于 STM32 的智能灌溉与环境监测系统

STM32F103C8T6 根据土壤探头读数在本地控制水泵，通过 OLED 显示现场状态，并经 ESP-01S 向「青畦 QINGQI」上报环境数据。

<p align="center">
  <a href="docs/images/01-system-overview.jpg"><img src="docs/images/01-system-overview.jpg" width="520" alt="面包板原型全景，含主控、传感器、继电器与水泵"></a>
</p>

## 功能概览

| 环节 | 已实现的功能 |
| --- | --- |
| 采集与显示 | PA0 采集土壤探头模拟量，DHT11 读取空气温湿度。OLED 分行显示探头、温湿度、泵输出和 MQTT 状态。 |
| 自动灌溉 | 土壤相对湿度降至 **30%** 开泵，升至 **45%** 停泵。中间区间保持原状态，减少频繁切换。 |
| 本地保护 | 探头越界时停泵。连续运行满 60 秒截止，至少冷却 5 秒，检测到有效湿端后才解除超时保护。 |
| 联网与记录 | ESP-01S 约每 10 秒上报。网站提供实时面板、历史趋势、运行记录和 CSV 导出。**实机仅监测**。 |

## 系统架构

```text
土壤探头 ── ADC ──┐
                  ├─→ STM32F103C8T6 ── PB0 ──→ 继电器 ──→ 水泵
DHT11 ── 单总线 ──┘       ├── 软件 I²C ──→ OLED
                         └── USART2 ──→ ESP-01S ──→ MQTT ──→ 本地网站 ──→ SQLite
```

[主程序](firmware/QingqiAuto/main.c)独立执行采样、回差判断和保护逻辑。网络断开时本地控制继续，通信状态机自动重连。空气湿度只用于显示和记录。

ESP-01S 通过 AT 指令连接 2.4 GHz 热点，建立到 `broker.emqx.io:1883` 的 TCP 连接。STM32 组装 MQTT 3.1.1 报文，在公共主题 `zxy/stm32/irrigation` 上以 QoS 1 发布数据，收到对应的 PUBACK 后再安排下一次上报。

## 硬件与接线

主控采用 **STM32F103C8T6**，使用 **8 MHz HSI** 和寄存器编程。开发环境为 Keil 5、ARM Compiler 5，通过 ST-Link 下载。

| 模块 | 连接 | 说明 |
| --- | --- | --- |
| HW-390 电容式探头 | AOUT → PA0 | ADC1 通道 0 |
| DHT11 | DAT ↔ PB1 | 单总线 |
| OLED | SCL → PB6，SDA → PB7 | 通用开漏，软件 I²C |
| ESP-01S | PA2（STM32 TX）→ ESP RX，PA3（STM32 RX）← ESP TX | USART2，115200，3V3 和 EN 接 3.3 V，GND 共地 |
| 继电器 | PB0 → IN | 跳帽置 H，高电平吸合 |
| 5 V 水泵 | +5 V → COM，NO → 泵正极，泵负极 → 电源负极 | 使用常开触点，NC 留空 |

> **首次下载前隔离水泵电源。** 正式版自动控制已启用，探头悬空时可能立即触发开泵。不要带泵打断点，暂停处理器会影响软件计时。

## 实测数据与干湿证据

标定使用空气和清水两个参考点。干端原始值 **3604** 对应 0%，湿端 **1651** 对应 100%。读数越小表示越湿。这个相对指数不能直接换算成土壤体积含水率。

约每 50 ms 采一次。单次读数超出 1351–3904 时立即停泵，清空累加值并上报 `soil: null`。连续三次有效时取整数均值，按 `(3604 − 均值) × 100 / 1953` 四舍五入并限制在 0%–100%。控制直接比较均值，避免显示取整改变启停边界。

| 有效 ADC 均值 | 回差判断 | 正常自动模式下的动作 |
| ---: | --- | --- |
| ≥ 3018 | 到达或低于 30% 启动线 | 开泵 |
| 2726–3017 | 位于两线之间 | 保持原状态 |
| ≤ 2725 | 到达或高于 45% 停止线 | 停泵 |

| 探头浸水 · 停泵 | 擦干悬空 · 开泵 | 水泵运行 |
| :---: | :---: | :---: |
| [![湿端 OLED](docs/images/08-wet-probe-pump-off.jpg)](docs/images/08-wet-probe-pump-off.jpg) | [![干端 OLED](docs/images/09-dry-probe-pump-on.jpg)](docs/images/09-dry-probe-pump-on.jpg) | [![容器内的水泵](docs/images/10-pump-running.jpg)](docs/images/10-pump-running.jpg) |
| `S1847` · **90%** · `P0000` | `S3546` · **3%** · `P0001` | 现场观察出水 |

现场短测中，感应端在水中时泵停止，取出擦干后出水，放回清水随即停止。上图为不同时间的实拍。点击可查看原尺寸读数。两张 OLED 照片均显示 `M000`，记录的是本地控制状态，联网状态另见网站截图。

## OLED 与各模块

| STM32F103C8T6 最小系统板 | HW-390 土壤探头 | DHT11 温湿度模块 |
| :---: | :---: | :---: |
| ![主控板](docs/images/02-stm32f103-board.jpg) | ![电容式探头](docs/images/03-soil-moisture-sensor.jpg) | ![DHT11 模块](docs/images/04-dht11.jpg) |

| OLED 显示 | ESP-01S 通信 | 5 V 继电器 |
| :---: | :---: | :---: |
| ![OLED 四行显示](docs/images/05-oled-display.jpg) | ![ESP-01S](docs/images/06-esp01s.jpg) | ![继电器模块](docs/images/07-relay-module.jpg) |

读屏时先看 `S` 行的 ADC 均值和百分比，再看 `P` 行的输出。`T`、`H` 行左侧分别是空气温度和湿度，右侧是 DHT11 成功和失败计数。`M001` 表示 MQTT 已连接。OLED 特写用于展示字段布局，干湿联动以实测章节为准。

## 青畦 QINGQI · 本地 Web 监测

在线截图中，土壤指数为 9%，空气温度 16 °C，空气湿度 48%，控制器上报开泵信号。右侧实机控制区保持禁用。

![青畦在线实机面板](docs/images/12-website-dashboard-online.png)

切换到近 24 小时可查看历史变化。下面截图拍摄时设备正在等待上报，卡片保留历史值，水泵状态显示未知。曲线只统计有效采样，空档不补零。运行记录可按上报序号核对同一时刻的读数。

![青畦近 24 小时趋势及历史值](docs/images/11-website-history.png)

### 本地运行

安装 Node.js 24 和 pnpm 11，在仓库根目录执行以下命令。

```sh
cd web/irrigation-web
pnpm install --frozen-lockfile
node test.js
node server.js
```

安装依赖后，Windows 也可双击 [start.cmd](web/irrigation-web/start.cmd) 启动。保持服务运行，打开 [本机控制台](http://127.0.0.1:8787/)。首次启动使用本机生成的登录信息，详见[网站说明](web/irrigation-web/README.md)。停服期间没有采集的消息不会自动回填。

## 调试记录（问题与解决）

| 现象 | 排查与处理 |
| --- | --- |
| ADC 软件启动后 EOC 不置位 | 将常规组 EXTSEL 设置为 111，置位 EXTTRIG，再用 SWSTART 触发。 |
| ESP-01S 的原厂 AT 固件没有 MQTT 命令 | 用 AT 建立 TCP，由 STM32 手拼 CONNECT、PUBLISH，检查 CONNACK 和 PUBACK。 |
| PA9 串口通信异常 | 改用 USART2 的 PA2/PA3 后收到 AT 应答。没有足够证据判定 PA9 已损坏。 |
| 手机热点无法接入 | ESP-01S 仅支持 2.4 GHz Wi-Fi。将热点切换到 2.4 GHz 后再连接。 |
| OLED 黑屏 | PB6/PB7 曾误配为复用开漏，改为通用开漏后软件 I²C 正常显示。 |
| 空气中读数漂移，干端间歇报故障 | 旧标定为干端 3370、湿端 1947。空气 raw 曾升至 3632–3738，重新标定为 3604/1651，并同步更新回差和越界停泵判断。 |
| 公共主题无法确认发送者身份 | 实机仅监测，禁用下行。配对签名模板默认锁泵，未烧录实机。 |

## 演示视频

<p align="center">
  <a href="docs/video/hardware-demo.mp4"><img src="docs/images/13-hardware-demo-cover.jpg" width="300" alt="点击查看探头与水泵联动演示"></a>
</p>

- [实物演示 · 约 35 秒](docs/video/hardware-demo.mp4) · 观察探头入水、取出和水泵动作。
- [网站演示 · 70 秒](docs/video/website-demo-720p.mp4) · 观察面板读数、输出状态和历史趋势更新。

## 安全边界与未完成项

- **输出与水流**　`P0001` 代表开泵信号。系统没有水流或水位传感器，无法据此确认出水或检测缺水。短暂启停也可能落在两次上报之间。
- **超时保护**　主循环约 59.9 秒关泵，SysTick 另设 60 秒截止。冷却 5 秒后，仍需读到有效湿端才解除保护。重启会清除该状态。截止逻辑主要经过 ARM 仿真验证，未做缺水实测。
- **网络权限**　公共 MQTT 主题未认证，第三方可能读取或伪造消息。实机未启用远程开泵、停泵或阈值下发。模拟温室的操作只作用于本机模拟器。
- PCB 扩展底板归入[项目二](https://github.com/zxinyi467-jpg/pcb-oled-flash-2layer)，独立维护。

## 仓库目录说明

| 目录 | 用途 |
| --- | --- |
| [firmware/QingqiAuto](firmware/QingqiAuto/) | 唯一正式固件、Keil 工程、构建与仿真说明 |
| [web/irrigation-web](web/irrigation-web/) | 本机网站、MQTT 订阅、SQLite 存储与模拟测试 |
| [web/irrigation-web/firmware](web/irrigation-web/firmware/) | 配对开发模板，默认锁泵，未烧录实机 |
| [docs/images](docs/images/) · [docs/video](docs/video/) | 实拍、网页截图和两段演示 |

