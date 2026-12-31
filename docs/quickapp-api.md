# Vela 快应用接入与适配指南 (`docs/quickapp-api.md`)

本指南面向 **Xiaomi Vela 快应用（JavaScript）** 开发者，说明如何在快应用中接入 LuminKit 的 **能力查询、普通通知、超级岛通知（Focus V2）、定时调度以及小组件 / 快捷按钮** 能力。

---

## 1. 接入方式与双通道传输机制

LuminKit 为快应用提供统一的双通道 SDK：[`sdk/quickapp/luminkit-sdk.js`](../sdk/quickapp/luminkit-sdk.js)，内部按优先级自动选择传输通道：

1. **优先尝试原生 QuickApp Feature（Canopus ADR-CAN-014）**
   ```javascript
   const luminkit = $app_require$('@app-module/luminkit');
   ```
   - 在 **`p67`（Xiaomi Band 10 Pro `3.101.043`）**：Canopus Supervisor 已提供 `CANOPUS_SVC_QUICKAPP`，LuminKit 已在启动期完成服务探测；原生 `FeatureDescription` 表绑定属于下一阶段联调里程碑（详见 [`HANDOFF.md`](../HANDOFF.md)）。
   - 在 **`q66`（Band 11）、`o66`（Band 10）、`n67`（Band 9 Pro）**：上游 Canopus ADR-CAN-014 尚未落地。
2. **自动降级为单文件覆盖写 JSON 信箱（Universal QuickApp SDK）**
   - 当原生 `@app-module/luminkit` 不可用时，`luminkit-sdk.js` 自动通过 `@system.file` 向快应用沙箱内的固定单文件写入请求（<= 4096 字节，`internal://files/luminkit_ipc_req.json` + `internal://cache/` 双写），并在 `luminkit_ipc_ack.json` 读取回执（已于 Mirage `q66ys 4.100.230` 实机端到端验证通过）。
   - LuminKit 后台每 **2 秒** 对已知快应用信箱做一次轻量 `stat()` 探测（无变更不读盘；在 `st.mtime == 0` 的文件系统如 Band 9 Pro `3.1.190` 上自动改用 FNV-1a 内容指纹检测同长度更新），并每 **30 秒**（外加激活时 1 次）自动扫描新安装的快应用信箱目录（同时覆盖 HyperOS 3/4 的 `<root>/<pkg>/files/luminkit_ipc_req.json` 与 Band 9 Pro 直连映射的 `/data/quickapp/{files,cache}/<pkg>/luminkit_ipc_req.json`）。
   - JSON 信箱目前已支持操作：`caps`、`notify.post`、`notify.cancel`、`notify.getQuota`、`island.publish`、`island.update`、`island.dismiss`、`sched.set`、`sched.cancel`。

### 核心设计原则

- **能力相互独立、无任何业务策略限制**：普通通知（`notification`）与超级岛（`superIsland`）互不互斥；定时接口（`schedule`）仅负责在指定 Unix 时间戳（UTC 秒）精确触发，**不包含提前提醒、过滤阈值等业务逻辑**，全部策略完全由接入方快应用掌控。
- **动态包名隔离**：原生 Feature 桥接会直接从运行时读取调用方快应用真实包名作为 `owner_id`；JSON 信箱模式则以快应用沙箱目录包名/传入 `appId` 校验，禁止跨应用伪造与越权注销。
- **开机先于用户快应用激活**：LuminKit 声明为 `resident-after-activation`，确保开机早于普通快应用启动。

---

## 2. 五分钟快速上手

### 第一步：引入 SDK

将仓库中的 [`sdk/quickapp/luminkit-sdk.js`](../sdk/quickapp/luminkit-sdk.js) 拷贝到你的快应用项目（例如 `src/common/luminkit-sdk.js`），并在页面或 `app.ux` 中引入：

```javascript
const { createClient } = require('../common/luminkit-sdk.js');

const lk = createClient({
  appId: 'com.example.myapp', // 必填：与 manifest.json package 一致
  appName: '我的快应用'        // 可选：Focus V2 卡片显示的应用名
});

// 查看当前走的通道：'native' 或 'mailbox'
console.log('LuminKit transport:', lk.getTransport());
```

完整可运行示例工程见 [`demo/quickapp-demo/`](../demo/quickapp-demo/)（重点查看 [`demo/quickapp-demo/src/app.ux`](../demo/quickapp-demo/src/app.ux)）。

### 第二步：转换并随包携带动态图标（可选，强烈推荐）

LuminKit **不内置任何调用方图标**。如需在普通通知或超级岛胶囊/展开卡片上展示你的应用图标，请使用配套脚本 [`scripts/make_notify_icon.py`](../scripts/make_notify_icon.py) 将方形 PNG 转换为 Vela LVGL `.bin` 资源：

```sh
python3 scripts/make_notify_icon.py \
  --input ./assets/logo.png \
  --app-id com.example.myapp \
  --out-dir ./src/assets/icons
```

脚本会生成两个标准图标文件：
- `com_example_myapp.bin`（`96×96`，ARGB8888，用于普通通知与焦点卡片大图）
- `com_example_myapp_small.bin`（`48×48`，ARGB8888，用于超级岛顶部胶囊小图标）

在调用 `notification.post` / `superIsland.publish` 时传入 `iconPath`（及可选的 `smallIconPath`）绝对路径（如 `/data/quickapp/files/com.example.myapp/com_example_myapp.bin` 或随包解压后的实际路径），LuminKit 会自动将其同步至系统 `/data/app/notifications/{icon,small}/<sanitized_owner>.bin`，并在 Band 9 Pro（`3.1.190` / LVGL v8）上自动执行头格式转码（`cf=5` 4B 头）；其中 Band 9 Pro 普通通知与缺省 `smallIconPath` 的小图标还会将完整 `96×96` 图标自动下采样为固件 `notifications.res` 标准的 `48×48`（`9,220` B）。

---

## 3. JavaScript SDK 接口参考

> 以下异步方法均支持标准的快应用 `{ success(res), fail(err, code), complete() }` 回调约定；除 `sdk` 自动兼容的通道外，原生 Feature（`ADR-CAN-014`）就绪的固件还支持直接通过 `@app-module/luminkit` 调用 `widget` 与 `quickTile`。

### 3.1 查询设备能力 (`getCapabilities`)

```javascript
lk.getCapabilities({
  success(caps) {
    /*
    {
      abiMajor: 1,
      abiMinor: 5,
      targetId: "xiaomi-band-10-pro-3.101.043",
      deviceFamily: "p67",
      metrics: { screenWidth: 336, screenHeight: 480, deckWidth: 326, defaultRadius: 28 },
      backends: {
        widget: "stub" | "baseline" | "native" | "unsupported",
        notification: "stub" | "baseline" | "native" | "unsupported",
        superIsland: "stub" | "baseline" | "native" | "unsupported",
        quickTile: "stub" | "baseline" | "native" | "unsupported"
      },
      gates: {
        widget: true,
        notification: true,
        superIsland: true,
        quickTile: true
      }
    }
    */
  },
  fail(err, code) {}
});
```

### 3.2 普通通知 (`lk.notification`)

支持双通道（原生 + JSON 信箱），与超级岛通知互相独立：

```javascript
lk.notification.post({
  tag: 'sync_done',          // 可选去重标签（replaceTag=true 时覆盖同名跟踪槽）
  title: '同步完成',          // 必填标题
  body: '已同步 3 条最新日程', // 必填正文
  iconPath: '/data/quickapp/files/com.example.myapp/com_example_myapp.bin', // 可选图标路径
  priority: 'default',       // 'low' | 'default' | 'high' | 'urgent'
  vibrate: true,             // 是否震动提醒（默认 true）
  replaceTag: true,          // 是否替换同 tag（默认 true）
  dryRun: false,             // 仅做内存校验与干跑测试
  success(res) { /* { ok: true, id: number } */ },
  fail(err, code) {}
});

lk.notification.cancel({
  id: 1,
  success() {},
  fail(err, code) {}
});

lk.notification.getQuota({
  success(q) { /* { postedTotal, activeTracked, maxTracked, backendState } */ },
  fail(err, code) {}
});
```

### 3.3 超级岛 / 焦点通知 (`lk.superIsland`)

支持双通道（原生 + JSON 信箱），在支持 Focus V2 的固件（`p67 3.101.043`、`q66 4.100.211`、`o66 3.1.33`、`n67 3.1.190`）上渲染顶部实时胶囊与全屏焦点卡片：

```javascript
lk.superIsland.publish({
  key: 'delivery',
  appName: '我的快应用',      // 可选：覆盖展示的应用名
  title: '骑士即将送达',
  subtitle: '距离您 200 米',
  shortText: '2分钟',         // 顶部胶囊短文本
  hintLabel: '预计送达',      // 三区焦点卡片右侧提示标签
  hintValue: '12:30',        // 三区焦点卡片右侧高亮数值
  iconPath: '/data/quickapp/files/com.example.myapp/com_example_myapp.bin',
  smallIconPath: '/data/quickapp/files/com.example.myapp/com_example_myapp_small.bin',
  accentColor: 0x22C55E,     // 主题高亮色 0xRRGGBB
  progress: 750,             // 可选进度千分比 0..1000
  priority: 1,
  vibrate: true,             // 发布时触发震动反馈（ABI 1.5）
  success(res) { /* { ok: true, id: number } */ },
  fail(err, code) {}
});

lk.superIsland.update({
  id: 1,
  shortText: '1分钟',
  subtitle: '即将到达楼下',
  progress: 900,
  success() {},
  fail(err, code) {}
});

lk.superIsland.dismiss({
  id: 1,
  success() {},
  fail(err, code) {}
});
```

### 3.4 精确时间戳定时触发 (`lk.schedule`, ABI 1.5)

通过 JSON 信箱或 ABI 1.5 服务注册按 UTC 秒精确触发的单次任务（到点即自动投递普通通知或超级岛通知）：

```javascript
lk.schedule.set({
  jobKey: 'meeting_1400',
  kind: 'island',             // 'notify' | 'island'
  triggerEpochSec: 1798610400,// UTC Unix 时间戳（秒），传 0 表示立即触发
  appName: '日程助手',
  title: '产品评审会',
  body: '3 号会议室',
  shortText: '14:00',
  hintLabel: '地点',
  hintValue: '3F-A',
  iconPath: '/data/quickapp/files/com.example.myapp/com_example_myapp.bin',
  smallIconPath: '/data/quickapp/files/com.example.myapp/com_example_myapp_small.bin',
  accentColor: 0x2A5BD7,
  vibrate: true,
  success(res) {},
  fail(err, code) {}
});

lk.schedule.cancel({
  jobKey: 'meeting_1400',
  success() {},
  fail(err, code) {}
});
```

### 3.5 小组件 (`luminkit.widget`, 原生 Feature 接口 / ABI 1.4)

当设备通过原生 `@app-module/luminkit` 提供 Feature 分发时，快应用可构造自由声明式画布、原生渐变与 2D 矢量绘图指令，或直接选用内置系统预设（`preset`）：

```javascript
const luminkit = $app_require$('@app-module/luminkit');

// 1) 使用自由画布 + 线性渐变 + 2D 矢量绘图指令
luminkit.widget.register({
  key: 'weather_card',
  title: '北京天气',
  size: 'medium',
  layout: 'custom',        // 'card' | 'metric' | 'list' | 'custom'
  canvas: {
    width: 'auto',         // 'auto' | '48%' | 像素值
    height: 134,
    bgColor: 0x1C6DD0,
    bgGradColor: 0x0D356B,
    bgGradDir: 'ver',      // 'none' | 'ver' | 'hor'
    radius: 26,
    borderColor: 0x62AEFF,
    borderWidth: 1,
    padding: [10, 14, 10, 14],
    layout: 'column',
    gap: 4,
    nodes: [
      { id: 1, type: 'label', text: '北京 24°', fgColor: 0xFFFFFF },
      {
        id: 2, type: 'draw', width: 'auto', height: 42,
        drawCmds: [
          { op: 'radialGlow', cx: 260, cy: 18, r: 22, color0: 0xFFD43B, opa0: 240, color1: 0xFF922B, opa1: 0 },
          { op: 'polyline', norm1000: true, areaFill: true, dots: true, strokeWidth: 3,
            color0: 0xFFFFFF, color1: 0xFFE066, areaColor: 0xFFFFFF, areaOpa: 64,
            pts: [0, 700, 200, 480, 400, 260, 600, 320, 800, 560, 1000, 740] }
        ]
      }
    ]
  },
  // 或直接指定系统预设：preset: 'heartrate' / 'activities' / 'sleep' / 'weather' ... 并传入 params
  success(res) { /* { id: number } */ },
  fail(err, code) {}
});

luminkit.widget.patchNodes({
  id: 1,
  patches: [
    { nodeId: 1, text: '北京 25°' }
  ],
  success() {},
  fail(err, code) {}
});

luminkit.widget.unregister({ id: 1, success() {}, fail(err, code) {} });
```

### 3.6 控制中心快捷按钮 (`luminkit.quickTile`, 原生 Feature 接口)

```javascript
luminkit.quickTile.register({
  key: 'focus_toggle',
  label: '专注模式',
  subtitle: '已关闭',
  kind: 'toggle',           // 'toggle' | 'action' | 'cycle' | 'status'
  initialState: 'inactive', // 'inactive' | 'active' | 'busy' | 'unavailable'
  iconActive: '/data/quickapp/files/com.example.myapp/on.bin',
  iconInactive: '/data/quickapp/files/com.example.myapp/off.bin',
  onClick(ev) { /* { id, state } */ },
  success(res) { /* { id: number } */ },
  fail(err, code) {}
});

luminkit.quickTile.setState({ id: 1, state: 'active', success() {}, fail(err, code) {} });
luminkit.quickTile.unregister({ id: 1, success() {}, fail(err, code) {} });
```

---

## 4. 错误码映射表

C ABI 返回的负错误码会直接透传给 JS `fail(message, code)` 回调：

| C 错误码常量 | 数值 | 含义说明 |
|---|---:|---|
| `LUMINKIT_ERR_ARGUMENT` | `-22` | 参数无效或超出长度/数量上限 |
| `LUMINKIT_ERR_DISABLED` | `-13` | 对应能力开关在 Canopus 管理器中被关闭 |
| `LUMINKIT_ERR_UNSUPPORTED` | `-38` | 当前固件或 Supervisor 缺少底层能力支撑 |
| `LUMINKIT_ERR_NOT_IMPLEMENTED` | `-39` | 当前固件尚未实现该能力域的原生注入后端 |
| `LUMINKIT_ERR_NOMEM` | `-12` | 能力槽位或节点共享池已满 |
| `LUMINKIT_ERR_EXIST` | `-17` | 同一 `owner` 下 `key` 重复注册 |
| `LUMINKIT_ERR_NOTFOUND` | `-2` | 找不到对应的句柄 ID |
| `LUMINKIT_ERR_STATE` | `-16` | LuminKit 未激活或持有过期的 `generation` 句柄 |
| 通信超时 (仅信箱) | `-110` | 等待 `luminkit_ipc_ack.json` 超时（请确认 LuminKit 模块已激活） |
