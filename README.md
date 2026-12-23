# 1025Yizzy_STM32_study

STM32 学习笔记与例程代码库。基于 **STM32F103ZE**（Cortex-M3，Keil MDK / RVMDK uv4）的代码模板工程。

## 目录结构

| 目录 | 说明 |
| --- | --- |
| `User/` | 用户代码：`main.c`、中断服务 `stm32f10x_it.c`、`stm32f10x_conf.h` 等 |
| `Libraries/CMSIS/` | Cortex-M3 内核文件、启动文件（`startup_stm32f10x_*.s`）、`system_stm32f10x.c` |
| `Libraries/FWlib/` | STM32F10x 标准外设库（`inc/` 头文件，`src/` 源文件） |
| `Project/RVMDK（uv4）/` | Keil 工程文件 `iSO-STM32.uvprojx`，双击即可打开 |
| `Output/` | 编译输出（`.hex`、`.o`、`.crf` 等，已忽略，不入库） |
| `Listing/` | 编译列表文件（已忽略） |
| `keilkill.bat` | 清理 Keil 编译中间文件的批处理脚本 |

## 开发环境

- 芯片：STM32F103ZE（Flash 512 KB / RAM 64 KB）
- IDE：Keil MDK（uVision 4 及以上，工程为 `.uvprojx` 格式）
- 库：STM32F10x Standard Peripheral Library + CMSIS
- 调试器：J-Link（可选，`JLinkSettings.ini` 未入库）

## 使用方法

1. 克隆仓库：

   ```bash
   git clone https://github.com/zgnmxbh/1025Yizzy_STM32_study.git
   ```

2. 用 Keil 打开 `Project/RVMDK（uv4）/iSO-STM32.uvprojx`；
3. 编译后会在 `Output/` 生成 hex 文件，可下载到开发板运行。

## 联网、MQTT 与界面包（2026-12 新增）

- `User/mqtt_ws.c`：在 ESP8266 透传 TCP 之上直接实现 WebSocket + MQTT 3.1.1
  （CONNECT / SUBSCRIBE / PUBLISH QoS1 / PING），使用服务器的 `ws://` 调试入口。
  板载 ESP8266 512K 老 AT 固件不支持 MQTT AT / WSS，因此先使用该入口；HTTPS 只用于网站和 REST。
- `User/telemetry.c`：自适应上报。首次、温湿度快速变化（ΔT≥1°C 或 ΔRH≥3%）、
  静止→行走时立即上报；行走中每 5 秒；缓慢变化每 30 秒。数值来自真实 DHT11 和计步任务。
- `User/wifi_ui.c` + `User/esp8266.c`：WiFi 配置页右上角新增 **SCAN**。手环执行
  `AT+CWLAP`，按信号强度显示附近 WiFi（最多 8 个、每页 7 个，支持 UP/DOWN 翻页）；
  点选某一行会自动填入 SSID 并直接跳到密码输入框。列表中的 `*` 表示加密网络。
  扫描期间会临时退出 MQTT/透传，扫描完成后自动重连 MQTT。
  非 ASCII 的 SSID 在列表/输入框里用 `?` 显示，但选中的原始名称仍用于连接。
- 输入键盘底部：`Aa` 切换大小写（大写时绿色），`123` 切换数字/符号键盘
  （数字页时变绿并显示 `abc`，点它返回字母）；`DEL` 删除、`CONNECT` 连接、`BACK` 返回。
  密码框显示明文（不使用 `*` 遮挡），方便核对输入是否出错。
  底部功能键改为更大、连续的触控区域；键盘四周增加少量触摸容差，减少按偏。
- 上电后先显示 **触摸校准** 界面：4 列 × 3 行共 12 个点，必须按红色高亮顺序逐个触摸；
  固件用最小二乘拟合 X/Y 方向的两组仿射系数（比原来的固定系数更准），成功后自动进入主界面。
  每次上电都会重新校准，当前不写内部 Flash；校准过程/结果会通过串口输出。
- `User/ui_bundle.c`：从 MQTT retained notify 的 `bundle_b64` 解码界面 JSON，校验 bytes/sha256/schema/version；
  支持 text / metric / progress / divider，渲染在屏幕顶部 240×240，底部保留 LOCAL/WiFi 系统工具条。
  失败保留旧界面；重启后由 retained notify 重新同步。
- `User/ui_bundle.c` 还内置了 SHA-256 与 jsmn（版权说明在 `User/jsmn.h`、
  `User/LICENSE-sha256.txt`）。
- `docs/ui-design-spec.md`：界面设计规范与 JSON 示例。

### 设备凭据（不要提交）

复制 `User/mqtt_user_config.example.h` 为 `User/mqtt_user_config.h`，填入
`credentials.json` 中 `devices.band01` 的用户名/密码，并把 WiFi SSID/密码在屏幕的 WiFi 页输入。
`User/mqtt_user_config.h` 已被 `.gitignore` 忽略。

### 服务器入口

- 网站：<https://8-146-229-13.sslip.io/#/bracelet>
- 「网页发布 / 更换界面」：使用交接包 `secrets/credentials.json` 的 gateway 账号密码，
  上传 `bracelet-ui/1` JSON 或把已有版本设为最新；服务器通过 MQTT retained notify 通知手环。
- 当前线上界面：2.1.0 星夜、2.0.0 晨光、1.1.0 双列仪表、1.0.0 三数同屏。

## 说明

- 编译产物、Keil 用户界面布局文件（`*.uvgui.*`）、J-Link 本地配置等均已在 `.gitignore` 中排除。
- 提交规范：`git add .` → `git commit -m "说明"` → `git push`。

## License

本项目采用 **AGPL + NO CLAUDE License（AGPLNC-1.1）**：对除 Anthropic, PBC 及其关联方、人员、代理、爬虫和 Claude 产品等 Excluded Party 以外的被许可方，授予完整的 GNU Affero General Public License v3.0 条款（含第 13 条网络使用源代码披露义务）；同时附加 Part A 的 No Claude 排除及 Claude 产品处理限制。

- 完整许可正文：[LICENSE](LICENSE)（Part A 为 No Claude 附加条款，Part B 为 AGPL-3.0 正文）。
- 简短的 No Claude 说明：[NO-CLAUDE.md](NO-CLAUDE.md)。
- SPDX 标识：`LicenseRef-AGPLNC-1.1`。
- 许可模板来源：<https://github.com/chuyiyue/AGPLNC>。

AGPLNC-1.1 包含针对特定主体的限制，不属于 OSI 批准的开源许可，GitHub 可能将其显示为 Other / NOASSERTION。第三方文件（如 FreeRTOS、jsmn、SHA-256 等）仍保留各自的原有许可与版权说明，见对应目录中的许可文件。
