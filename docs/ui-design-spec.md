# 手环界面代码设计规范（bracelet-ui/1）

本规范面向 STM32F103VET6 + ILI9341 240×320 项目的下载界面。任何符合本规范的 JSON
界面包都可以通过网页发布，服务器会用 MQTT retained `ui/notify` 通知手环；手环先校验
`bytes`、`sha256`、`schema`、`version`，再绘制 `temperature`、`humidity`、`steps` 三个实时值。

## 1. 画布与安全区

- 设计坐标固定为 **240×240**，左上角原点，x 向右、y 向下；**不做缩放**。
- 固件将它画在 240×320 屏幕的顶部 0..239；底部 240..319 是系统工具条
  （`LOCAL` 返回内置界面，`WiFi` 进入配网），设计元素不得覆盖/依赖该区域。
- 最多 24 个 elements；UTF-8 JSON 原始字节不超过 3072。建议 1.5–2 KB。
- 无图片、无脚本、无外部资源、无动画循环；只渲染静态元素 + 实时三个指标。

## 2. 顶层结构

```json
{
  "schema": "bracelet-ui/1",
  "version": "2.2.0",
  "name": "我的界面",
  "updated_at": "2026-12-21T20:55:00+08:00",
  "screen": {"width": 240, "height": 240, "background": "#061120"},
  "theme": {"text": "#eaf6ff", "muted": "#8fb3cc", "accent": "#57d7ff"},
  "refresh_ms": 2000,
  "values": {
    "temperature": {"label": "温度", "unit": "°C", "decimals": 1},
    "humidity": {"label": "湿度", "unit": "%", "decimals": 0},
    "steps": {"label": "步数", "unit": "步", "decimals": 0}
  },
  "elements": []
}
```

- `schema` 必须为 `bracelet-ui/1`；`version` 不能和已有版本重复。推荐语义化版本（如 2.2.0）。
- `screen.width`、`screen.height` 必须是 **240**。`background` / 颜色的格式为 `#RRGGBB`
  或 `#RRGGBBAA`（当前固件忽略 alpha）。
- `theme` 的 `text` / `muted` / `accent` 提供默认色；元素自己的 `color` 优先。
- `values` 必须同时包含 temperature、humidity、steps；`label`、`unit` 是字符串，
  `decimals` 为 0–3。无有效传感器数据时，温度和湿度主值显示 `--`；步数没有无效状态。
- `refresh_ms` 是建议刷新周期；当前显示任务在数值变化后最多约 300 ms 内重绘。

## 3. 元素（按数组顺序绘制，后画的覆盖先画的）

所有 x/y/w/h/font_size 均为 240×240 画布像素。颜色缺省时使用 `theme.text` /
`theme.muted` / `theme.accent`。

### text

```json
{"type":"text","text":"今日状态","x":16,"y":10,"font_size":12,"color":"#8fb3cc"}
```

单行文字，左上角锚点；没有自动换行。超出右边界或顶部 240px 的字符不画。
字体只支持 **ASCII 可见字符** 和这些内置汉字：

```
温 度 湿 中 文 华 氏 步 数 今 日 状 态 手 环 三 同 屏 经 典 版 目 标 ° ·
```

### metric

```json
{"type":"metric","value":"temperature","x":16,"y":30,"w":208,"h":80,
 "font_size":42,"color":"#d95f2f"}
```

- `value` 只能是 `temperature` / `humidity` / `steps`。
- 在 (x,y) 处先画一行小标签 `values[value].label`（字号约 0.34×font_size，最小 9px，
  颜色 `theme.muted`），下面画主值；主值字号 = font_size，颜色 `color`。
- 主值按 `decimals` 固定小数位并追加 `unit`（单位字号约 0.36×font_size，颜色 muted）。
- 当前固件以简单左对齐堆叠 label/value；`w`/`h` 视作设计边界提示，不会自动缩字号，
  请在发布前通过在线预览/自行计算宽度，避免超宽。`font_size` 不超过 48。

### progress

```json
{"type":"progress","value":"steps","max":8000,"x":16,"y":198,"w":208,"h":10,
 "color":"#e07a4c","background":"#e5d8c6"}
```

- 当前只支持 `value:"steps"`；`max` 必须为正数。
- 先填满 `background` 矩形，再按 `clamp(steps/max,0,1)` 绘制左侧 `color` 填充。
- 当前固件为直角矩形（圆角不用依赖）。

### divider

```json
{"type":"divider","x":16,"y":116,"w":208,"h":1,"color":"#d9c8b0"}
```

- 横向矩形线；缺省 h=1，缺省颜色 `theme.muted`。

未知 type 在服务器端会被拒绝；未知字段忽略，便于将来新增字段。

## 4. 数据与更新语义

- `temperature`、`humidity` 来自任务已有的真实 DHT11 读数；`steps` 来自 MPU6050 计步。
- 固件只下载/显示这些真实值；没有有效 DHT 数据时，温度/湿度显示 `--`，不得伪造。
- 服务器 notify 携带 `version`、`bytes`、`sha256`、`bundle_b64`。固件先 base64 解码，
  校验长度和 SHA-256，再校验 schema/version，全部通过才替换当前界面；失败保留旧界面。
- 成功后 UI watcher（≤5 秒）会 retained 广播新 notify；手环重启/重连后会从 retained
  notify 重新同步。当前界面存放在 RAM。

## 5. 发布与更换

1. 在 `https://8-146-229-13.sslip.io/#/bracelet` 的「网页发布 / 更换界面」选择 JSON，
   填网关管理员（`secrets/credentials.json` 的 `gateway` 账号密码），点击
   「校验并发布界面」；建议勾选发布后设为最新。
2. 也可点击「下发当前预览版本」把已有版本设为最新。
3. 服务器会校验：schema、version 唯一、240×240 screen、values 三项、elements ≤24、
   type/metric/value/max/text 等字段，然后原子写版本库并重发 MQTT notify。
4. 对当前项目，MQTT 传输使用服务器公开的 `ws://8.146.229.13/mqtt` 调试入口：板载
   ESP8266 512K 老 AT 固件无法承载 MQTT over TLS；HTTPS 只用于网页与 REST API。
   若后续升级/更换模组，可再启用 WSS + 证书校验。
