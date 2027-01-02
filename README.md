# ESP32-C3 CH2O 甲醛监测仪

基于 ESP32-C3（SuperMini / DevKitM-1）与 GB01-CH2O 甲醛传感器的便携式空气质量监测仪。设备本地拥有 128×64 OLED 实时显示、按键交互、电池/USB 供电检测与自动息屏；同时提供 Wi-Fi 热点配网与内嵌 Web 监控页，支持 1/5/12/24 小时历史趋势图与 1 小时滑动均线。

## 功能特性

- **实时甲醛浓度采集**：UART 按 GB01-CH2O 协议解析 9 字节数据帧（9600 8N1，自动校验帧头与校验和），换算为 `ug/m3`、`mg/m3`、`ppb`、`ppm`。
- **OLED 本地显示**：顶部状态栏（供电方式、网络徽章、静音标记、电量）、中央大号浓度数值、1h 均线小字、安全浓度进度条（0.08 警戒刻度）、底部状态徽章与时间。
- **报警与静音**：浓度超过 0.06 mg/m³ 自动唤醒屏幕；板载蓝灯正常短闪 35ms、超标长闪 150ms；支持按键静音。
- **电源管理**：12 位 ADC 采集电池电压并线性估算电量；检测 USB 接入；电池供电时低于 3.40V 闪烁低电提示，无操作 30s 自动息屏。
- **按键手势**：单键实现单击、双击、三击、长按，详见下方手势表。
- **Wi-Fi 配网**：未联网时自动开启 AP 热点，可通过网页扫描并保存 2.4G Wi-Fi 凭据（保存在 NVS），联网后自动关闭热点并同步 NTP 时间；断线 30s 自动重开热点兜底。
- **Web 监控页**：实时浓度/状态/电量卡片，1h 均线、时段峰值，SVG 历史趋势图（1h/5h/12h/24h 切换、1h 均线、0.080 警戒线、悬停查看数值）。纵坐标随数据上下限自适应；横坐标按实际已采集时长显示（未满所选时段时不会铺满）。
- **24 小时历史缓存**：每分钟聚合一次采样写入 1440 分钟环形缓存，重启后清空。

## 硬件与接线

| 功能 | ESP32-C3 引脚 | 说明 |
| --- | --- | --- |
| GB01-CH2O 传感器 | GPIO4 (RX) / GPIO5 (TX) | UART1，9600 8N1，交叉连接传感器 TX/RX |
| OLED SSD1306 | GPIO6 (SDA) / GPIO7 (SCL) | I2C，地址 `0x3C`，128×64 |
| 板载蓝灯 | GPIO8 | 低电平点亮 |
| 板载 BOOT 键 | GPIO9 | 上拉输入，按下为低电平 |
| USB 检测 | GPIO10 | 经 100k+100k 分压，数字输入 |
| 电池电压 ADC | GPIO0 | 经 100k+100k 分压，12 位 ADC，11dB 衰减 |

> 注意：ESP32-C3 GPIO0/GPIO2/GPIO9 等为启动配置脚，硬件上请确保上电时不拉低/拉高到异常电平，避免影响下载模式。

## 目录结构

```text
esp32-ch2o-monitor/
├── platformio.ini          # PlatformIO 工程配置（平台、板型、依赖、分区表）
├── partitions.csv          # 自定义分区表：app0 3.94MB
├── include/
│   ├── config.h            # 引脚、阈值、超时、Wi-Fi 等编译期配置
│   ├── ch2o_sensor.h       # 传感器采集与换算接口
│   ├── power_monitor.h     # 电池电压/电量/USB 检测接口
│   ├── oled_ui.h           # OLED 渲染与历史缓存接口
│   ├── button_handler.h    # 按键手势识别接口
│   └── web_server.h        # Wi-Fi 配网与 Web 服务接口
└── src/
    ├── main.cpp            # 程序入口与主循环调度
    ├── ch2o_sensor.cpp     # GB01-CH2O 串口协议解析与浓度换算
    ├── power_monitor.cpp   # 电源采集与电量估算
    ├── oled_ui.cpp         # OLED 界面渲染、分钟环形缓存、历史 JSON
    ├── button_handler.cpp  # 按键消抖与单击/双击/三击/长按识别
    └── web_server.cpp      # HTTP 服务、配网状态机与内嵌监控网页
```

## 数据换算

- 传感器输出：`ug/m3`（原始值，取自帧 Byte4~Byte5）
- `mg/m3 = ug/m3 / 1000`
- `1 mg/m3 = 0.746 ppm = 746 ppb`（`ppb = ug/m3 × 0.746`）
- 阈值：`0.060 mg/m3` 为警告（约 60 ppb），`0.080 mg/m3` 为超标/国标限值

## 构建与烧录

环境要求：已安装 [PlatformIO CLI](https://docs.platformio.org/en/latest/core/installation/index.html) 或 VS Code PlatformIO IDE 插件。首次构建会下载 Espressif32 平台、RISC-V 工具链与 Arduino 框架。

```bash
# 编译
pio run

# 通过 USB-C 烧录（ESP32-C3 SuperMini）
pio run -t upload

# 查看串口调试日志（115200）
pio device monitor -b 115200
```

默认环境为 `esp32-c3-supermini`（板型定义 `esp32-c3-devkitm-1`），启用了 `ARDUINO_USB_MODE=1` 与 `ARDUINO_USB_CDC_ON_BOOT=1`，可通过芯片原生 USB 进行烧录与串口日志输出。

## 使用说明

### OLED 界面

- **状态栏**：左侧 `USB`/`BAT` 表示供电方式，电池电量低于 3.40V 时闪烁 `LOW BAT!`；中间徽章 `W`=已连接 Wi-Fi、`A`=AP 配网模式、`LP`=低功耗模式；`M` 表示已静音；右侧为电池图标与百分比。
- **数值行**：左侧显示当前单位（`CH2O mg/m3` 或 `CH2O ppb`），右侧显示 `1h` 均线；预热期显示 `WAIT...`，超时离线显示 `OFFLINE`。
- **进度条**：0 ~ 0.16 mg/m3 刻度，中线为 0.080 警戒位置。
- **底部徽章**：`Warming`（预热）/`Offline`（离线）/`Normal`/`Warning`（>0.06）/`HIGH !!`（>0.08）；右下角显示 NTP 时间，未同步时显示开机运行时长。

### 按键手势（BOOT 键）

| 手势 | 动作 |
| --- | --- |
| 任意按键（息屏时） | 唤醒屏幕 |
| 单击 | 切换 OLED 显示单位（mg/m3 ↔ ppb） |
| 双击 | 手动息屏 |
| 长按（≥1.2s） | 切换指示灯静音（`M`） |
| 三击 | 切换 Wi-Fi 低功耗模式（降低发射功率并启用 Modem-sleep），亮/灭屏同步切换 |

### Wi-Fi 配网与 Web 访问

1. 上电后设备默认开启热点：SSID `CH2O-Monitor`，密码 `12345678`。
2. 手机/电脑连接该热点后，浏览器访问 `http://192.168.4.1/`，点击页面底部 **Wi-Fi 配网**（`/wifi`）或直接访问 `/wifi`。
3. 在页面中选择 2.4G Wi-Fi 并输入密码，点击“保存并连接”。设备会保存凭据到 NVS 并重启。
4. 连接路由器成功后热点会自动关闭，设备通过 DHCP 获取 IP，可在路由器后台或串口日志 `[WiFi] Connected! IP: xxx` 中查看，随后用浏览器访问该 IP。
5. 若路由器断线超过 30 秒，设备会自动重新开启 `CH2O-Monitor` 热点以便重新配网。

也可在 `include/config.h` 中直接填写 `STA_SSID` / `STA_PASS` 作为编译期默认凭据（优先级低于网页保存的凭据）。

### Web 页面

- 每 2 秒自动刷新实时浓度、状态颜色、进度条、PPB、1h 均线与供电/电池信息。
- 历史趋势图每 15 秒刷新，可切换 `1h / 5h / 12h / 24h`；蓝线为浓度、橙线为 1h 滑动均线、红色虚线为 0.080 警戒线（当警戒值在纵轴范围内时显示）。
- 鼠标悬停或触摸图表可查看对应时间点的浓度与均线数值；图表的纵坐标上下限与横坐标时间范围均随实际数据自适应。

## HTTP 接口

### `GET /api/data`

返回实时数据 JSON：

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `mgm3` | string | 实时质量浓度（3 位小数，mg/m3） |
| `ppb` | number | 实时体积浓度（ppb） |
| `avg1h_mgm3` | string | 最近 1 小时均线（mg/m3） |
| `avg1h_ppb` | number | 最近 1 小时均线（ppb） |
| `status` | string | `Offline` / `Normal` / `Warning` / `HIGH (!)` |
| `color` | string | 状态对应主题色 |
| `power` | string | `USB 5V` 或 `Battery` |
| `bat_v` | string | 电池电压（V，2 位小数） |
| `bat_pct` | number | 电量百分比（0~100） |

### `GET /api/history?h=1|5|12|24`

返回历史趋势 JSON（`h` 非 1/5/12/24 时按 1 处理）：

| 字段 | 说明 |
| --- | --- |
| `h` | 请求的时间范围（小时） |
| `mins` | 实际已采集的分钟数（未满所选时段时小于 `h*60`） |
| `avg1h_ppb` | 1 小时均线（ppb） |
| `pts` | 浓度序列（ppb），按时间从旧到新 |
| `ma` | 每个时间点对应的过去 1 小时滑动均线（ppb） |

## 配置说明（`include/config.h`）

| 宏 | 默认值 | 说明 |
| --- | --- | --- |
| `PIN_CH2O_RX` / `PIN_CH2O_TX` | 4 / 5 | 传感器串口引脚 |
| `PIN_OLED_SDA` / `PIN_OLED_SCL` | 6 / 7 | OLED I2C 引脚 |
| `PIN_LED_BLUE` / `PIN_BTN_BOOT` | 8 / 9 | 板载蓝灯 / BOOT 按键 |
| `PIN_USB_DET` / `PIN_BAT_ADC` | 10 / 0 | USB 检测 / 电池 ADC |
| `CH2O_WARN_MGM3` / `CH2O_HIGH_MGM3` | 0.06f / 0.08f | 警告 / 超标阈值（mg/m3） |
| `SENSOR_TIMEOUT_MS` | 5000 | 传感器超时离线判定 |
| `AUTO_SLEEP_MS` | 30000 | 电池供电无操作自动息屏时间 |
| `LOW_BAT_VOLT` | 3.40f | 低电量提示阈值（V） |
| `AP_SSID` / `AP_PASS` | CH2O-Monitor / 12345678 | 配网热点 |
| `STA_SSID` / `STA_PASS` | 占位符 | 编译期默认 STA 凭据，保持占位符则不自动连接 |

## 分区表

`partitions.csv` 将应用分区 `app0` 扩大至 `0x3F0000`（约 3.94MB），NVS 为 `0x5000`，为内嵌网页与图形库留出充足空间。

## 开发提示

- 在 macOS 上使用 VS Code C/C++ 插件时，`.vscode/settings.json` 已配置 `"C_Cpp.default.intelliSenseMode": "linux-gcc-x86"`，避免插件误用 macOS 宏触发 ESP-IDF 头文件的 `mach-o/getsect.h` 分支导致 `Arduino.h` 报错。
- `.vscode/c_cpp_properties.json` 由 PlatformIO 自动生成并被 `.gitignore` 忽略，请勿手工修改。
