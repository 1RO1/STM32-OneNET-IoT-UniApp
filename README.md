# STM32 + ESP8266 + OneNET + Uni-App 物联网温湿度监控与远程控制系统

一套完整的 **“端—云—App”全链路物联网项目**：下位机基于 **STM32F103C8T6（HAL 库）+ ESP8266 + DHT11**，通过无锁环形缓冲与异步事件邮箱稳定接入 **OneNET MQTT 物模型**；移动端基于 **Uni-App（Vue）** 开发，支持实时温湿度监测、防回跳远程开关灯控制；并附带 **Python 鉴权 Token 生成工具**。

---

## 一、端—云—App 总体架构

```mermaid
flowchart LR
    subgraph Device["设备端 (STM32F103C8T6 + ESP8266)"]
        DHT["DHT11 单总线 (PA1)<br/>TIM2 微秒定时 + 临界区保护"] --> APP["app.c 状态机调度<br/>2s 采样 / 5s 上报 / 断线重连"]
        LED["LED 执行器 (PA0)"] <-- 远程控制 --> APP
        APP <--> ONENET["onenet.c 物模型层<br/>轻量级 JSON 组装与解析"]
        ONENET <--> ESP["esp8266.c AT 驱动<br/>1KB 环形缓冲 + 异步事件邮箱"]
    end

    subgraph Cloud["OneNET 物联网平台"]
        MQTT["MQTT Broker (1883)<br/>$sys/.../thing/property/post|set"]
        API["OneNET Open API (HTTPS)<br/>query/set-device-property"]
    end

    subgraph Mobile["移动端 (App_UniApp / Vue)"]
        UI["温湿度实时卡片 + 远程开关<br/>5s 轮询 + 防开关回跳保护"]
    end

    ESP <-->|USART1 115200 + Wi-Fi| MQTT
    MQTT <--> API
    API <-->|REST + Authorization Token| UI
```

---

## 二、核心亮点

1. **清晰的四层裸机固件架构（`User/`）**：
   - `esp8266.c`：USART1 RXNE 中断写入 **1024 字节 2 的幂次环形缓冲**，按行解析时自动分离 **AT 命令应答** 与 **异步主动上报（URC：`+MQTTSUBRECV` / `+MQTTDISCONNECTED` / `WIFI DISCONNECT`）** 并投递至 3 槽位 FIFO 事件邮箱，避免命令交互期间丢失云端下发指令；
   - `onenet.c`：零第三方依赖的轻量级 OneNET 物模型主题管理与 JSON 组装/解析器；
   - `dht11.c`：基于 `TIM2` 硬件微秒计数器的单总线驱动，数据采样期关闭全局中断保证 40µs 级时序精度，带 `uint8_t` 溢出安全校验和；
   - `app.c`：断线自动重连状态机（10s 退避）、收到平台 `property/set` 指令先回 `set_reply` 再控灯并立即回传最新状态。
2. **Uni-App 跨端手机 App（`App_UniApp/`）**：
   - 支持编译为 Android/iOS App、H5 或小程序；
   - 实时展示温度/湿度卡片与最近更新时间，下发 LED 开关后内置 `ledIgnoreUntil` 保护窗口，彻底消除云端状态同步延迟导致的开关 UI 回跳问题。
3. **Python 鉴权工具（`OneNET_token_generator.py`）**：
   - 一键按 OneNET 官方 HMAC-MD5/SHA1/SHA256 + Base64 + URL 编码规则生成设备级 Token（供 STM32）与用户级 Token（供 Uni-App）。

---

## 三、硬件连接

| 模块 | 引脚连接 | 说明 |
|---|---|---|
| ESP8266 | `USART1`：`PA9(TX)→RX`，`PA10(RX)←TX` | 115200bps，需烧录支持 `AT+MQTT*` 的 ESP-AT 固件 |
| DHT11 | `PA1` | 内部上拉单总线，微秒延时依赖 `TIM2` |
| 受控 LED | `PA0` | 推挽输出，高电平点亮 |
| 调试串口 | `USART2`：`PA2(TX)` | 输出运行与排错日志（可选） |

---

## 四、目录结构

```text
.
├── Core/                     # CubeMX 生成的 HAL 外设初始化与中断入口
├── User/
│   ├── config.h              # 唯一配置入口（Wi-Fi、OneNET 参数、上报周期）
│   ├── app.c/.h              # 联网状态机、传感器定时采样与云端指令调度
│   ├── esp8266.c/.h          # 环形缓冲 + 异步事件邮箱 + ESP-AT MQTT 驱动
│   ├── onenet.c/.h           # OneNET 物模型主题与轻量 JSON 编解码
│   ├── dht11.c/.h            # TIM2 微秒级 DHT11 温湿度驱动
│   └── debug.c/.h            # USART2 调试日志输出
├── App_UniApp/               # Uni-App 手机端源码（HBuilderX 打开）
│   ├── common/config.js      # App 端 OneNET 产品/设备/Token 配置
│   └── pages/index/index.vue # 温湿度监控与远程 LED 控制主页面
├── OneNET_token_generator.py # OneNET 设备级/用户级鉴权 Token 生成脚本
├── MDK-ARM/                  # Keil MDK-ARM 工程文件
└── Drivers/                  # STM32F1xx HAL 与 CMSIS 驱动
```

---

## 五、快速配置与运行

1. **生成 Token**：运行 `python OneNET_token_generator.py` 分别生成设备级与用户级 Token。
2. **固件配置**：修改 `User/config.h` 中的 `WIFI_SSID`、`WIFI_PASSWORD`、`ONENET_PRODUCT_ID`、`ONENET_DEVICE_NAME`、`ONENET_DEVICE_TOKEN`，用 Keil MDK 打开 `MDK-ARM/esp  test.uvprojx` 编译烧录。
3. **App 配置**：修改 `App_UniApp/common/config.js` 中的 `PRODUCT_ID`、`DEVICE_NAME`、`AUTH_INFO`，使用 HBuilderX 运行到手机或打包。
