# LuminKit

> **面向 Xiaomi Vela / Canopus 生态的底层能力基座模块 (`luminkit`)**  
> 无原生桌面应用注册、仅在 **Canopus 管理器** 中可配置，为其他 Canopus 模块与快应用统一承载 **小组件、通知、超级岛通知、控制中心快捷按钮** 四大系统注入能力接口。

[![License: AGPL v3](https://img.shields.io/badge/License-AGPL_v3-blue.svg)](LICENSE)
[![Canopus ABI](https://img.shields.io/badge/Canopus_ABI-2-brightgreen.svg)](Canopus.toml)
[![LuminKit ABI](https://img.shields.io/badge/LuminKit_ABI-1.5-informational.svg)](include/luminkit_abi.h)

---

## 核心定位

- **无原生应用注册**：不注册桌面图标、不声明 `CANOPUS_FLAG_HAS_NATIVE_APP`、不调用 `ctx->launcher->register_app`。
- **仅在 Canopus 管理器中配置**：通过 Canopus `ctx->ui->set_entry` 在 Canopus 管理器模块详情页中提供配置与状态视图，使用 `ctx->kv` 持久化各项能力开关。
- **无独立终端用户 UI**：模块自身只提供接口、注册表、生命周期守卫与底层实现；调试和验收配套提供：
  - [`demo/luminkit_demo/`](demo/luminkit_demo/) — 伴生 Canopus 测试模块（用于联调模块间总线发现、能力查询与四域接口）
  - [`demo/quickapp-demo/`](demo/quickapp-demo/) — 伴生快应用调用示例（`@app-module/luminkit`）
- **四大能力域**：
  1. **小组件 (`widget`)**：支持模板卡片与 **ABI 1.4 自由画布 + 2D 矢量绘图与渐变引擎**（[`luminkit_widget_dsl.h`](include/luminkit_widget_dsl.h) / [`luminkit_widget_presets.h`](include/luminkit_widget_presets.h) — 卡片与组件原生线性渐变、嵌套 `BOX` 的 `ABSOLUTE` / `COLUMN` / `ROW` / `GRID` 布局、`LUMINKIT_WNODE_DRAW` 抗锯齿线段/折线填充/圆弧/径向光晕/柱状图与区间条；在 `p67` 上以 `326px` 竖向滚动卡片池渲染全部 25 款系统预设，在 `q66` 上以系统原生的“一页一个小组件” (`212×520`, `LUMINKIT_WMETRIC_FLAG_PAGE_PER_WIDGET`) 渲染全部 23 款全屏系统预设）
  2. **通知 (`notification`)**：发送 / 标签替换 / 取消 / 配额查询（`ctx->notify` 基础桥接，与超级岛/焦点通知完全独立、无互斥限制）
  3. **超级岛通知 / 焦点通知 (`super_island`)**：基于 Focus V2 原生接口（`luminkit_island_publish_ext`、`LUMINKIT_ISLAND_FLAG_VIBRATE`），支持发布 / 更新进度与配色 / 关闭实时胶囊、动态多应用图标同步（无内置图标），覆盖 `10 Pro (3.101.043)`、`11 (4.100.211)`、`10 (3.1.33)`、`9 Pro (3.1.190)`，并提供可选精确时间戳定时触发（ABI 1.5 `sched_*`）
  4. **控制中心快捷按钮 (`quick_tile`)**：注册 / 更新 / 状态同步 / 注销快捷开关，支持单击开关切换、长按进入页面、单击直接进入页面（`luminkit_open_page`）
- **快应用通用 SDK**：[`sdk/quickapp/luminkit-sdk.js`](sdk/quickapp/luminkit-sdk.js) 优先探测原生 `@app-module/luminkit`，在暂不支持的固件上自动降级为单文件覆盖写 JSON 信箱（`internal://files/luminkit_ipc_req.json` + `luminkit_ipc_ack.json`，2s 轻量 `stat` + 30s 自动发现新应用）。配套通用 PNG→`.bin` 图标转换工具 [`scripts/make_notify_icon.py`](scripts/make_notify_icon.py)。

---

## 架构概览

```text
+-------------------------------------------------------------------+
|  调用方: 其他 Canopus 模块 (C/Rust)      |  调用方: Vela 快应用 (JS) |
|  include/luminkit_abi.h + client.h       |  @app-module/luminkit  |
+----------------------+-------------------+------------+-----------+
                       | ctx->bus                       | ADR-CAN-014
                       | luminkit/discover, ready, cmd  | ctx->quickapp
                       v                                v
+-------------------------------------------------------------------+
|                  LuminKit (`luminkit`, Canopus ABI 2)             |
|  +-----------------+  +--------------------+  +-----------------+ |
|  | Bus Bridge      |  | QuickApp Bridge    |  | Manager UI      | |
|  | bus_bridge.c    |  | quickapp_bridge.c  |  | manager_ui.c    | |
|  +--------+--------+  +---------+----------+  +--------+--------+ |
|           +---------------------+----------------------+          |
|                                 v                                 |
|  +--------------------------------------------------------------+ |
|  | Portable Core (`src/core.c`, `widget_layout.c`, `widget_draw.c`) |
|  | Generation Guard · KV Gates · 96-Node/Draw Pool · 2D Vector Draw|
|  +------------------------------+-------------------------------+ |
|                                 | struct luminkit_target_ops      |
|                                 v                                 |
|  +--------------------------------------------------------------+ |
|  | Exact-Target Adapters (`targets/<target_id>/adapter.c`)      | |
|  | p67 (3.101.043) · q66 (4.100.211) · q66ys (4.100.230)        | |
|  +--------------------------------------------------------------+ |
+-------------------------------------------------------------------+
```

---

## 首批适配设备与固件（最新 Canopus 支持版本）

| 设备型号 | 代号 | Canopus Target ID | 状态 | 小组件 | 通知 | 超级岛 | 快捷按钮 | 快应用桥接 |
|---|---|---|---|---|---|---|---|---|
| **Xiaomi Band 10 Pro** | `p67` | [`xiaomi-band-10-pro-3.101.043`](targets/xiaomi-band-10-pro-3.101.043/README.md) | Mirage 全能力通过 (`8/8` + 快捷按钮 + 小组件/25 款 + 实时通知 + Focus V2 + Manager UI)，实机 `NOT_PROBED` | **原生注入 (Mirage 实测)** | 基础桥接 (`ctx->notify`, 实时实测；撤回仍为桩) | **原生 Focus V2 (`scene=2`, Mirage 实测)** | **原生注入 (Mirage 实测)** | 已探测 `ADR-CAN-014` (`STUB`) + JSON 信箱 SDK |
| **Xiaomi Band 11 (CN/NFC/TC)** | `q66` | [`xiaomi-band-11-4.100.211`](targets/xiaomi-band-11-4.100.211/README.md) | Mirage 全能力通过 (`8/8` + 快捷按钮 + 一页一小组件/23 款 + 实时通知 + Focus V2 + Manager UI)，`scene=1` 复测 `PENDING`，实机 `NOT_PROBED` | **原生注入 (Mirage 实测)** | 基础桥接 (`ctx->notify`, 实时实测；撤回仍为桩) | **原生 Focus V2 (`scene=1`, OS4 安全)** | **原生注入 (Mirage 实测)** | JSON 信箱 SDK |
| **Xiaomi Band 11 (q66ys)** | `q66` | [`xiaomi-band-11-4.100.230`](targets/xiaomi-band-11-4.100.230/README.md) | Mirage 通过 (`8/8` + Manager UI + 快捷按钮 + 小组件 + 实时通知 + Mailbox ACK)，实机 `NOT_PROBED` | **原生注入 (Mirage 实测)** | 基础桥接 (`ctx->notify`, 实时实测；撤回仍为桩) | 桩实现 (fail-closed `-39`) | **原生注入 (Mirage 实测)** | **JSON 信箱 SDK (`ipc_ack` 实测)** |
| **Xiaomi Band 10** | `xiaomi-band-10` | [`xiaomi-band-10-3.1.33`](targets/xiaomi-band-10-3.1.33/README.md) | Mirage 通过 (`8/8` + 实时通知 + Focus V2 实拍)，实机 `NOT_PROBED` | 不支持 (fail-closed) | 基础桥接 (`ctx->notify`, 实时实测) | **原生 Focus V2 (`analyze->insert`, Mirage 实测)** | 不支持 (fail-closed) | JSON 信箱 SDK |
| **Xiaomi Band 10** | `xiaomi-band-10` | [`xiaomi-band-10-3.1.28`](targets/xiaomi-band-10-3.1.28/README.md) | Mirage 通过 (`8/8` + 实时通知实拍)，实机 `NOT_PROBED` | 不支持 (fail-closed) | 基础桥接 (`ctx->notify`, 实时实测) | 不支持 (fail-closed) | 不支持 (fail-closed) | JSON 信箱 SDK |
| **Xiaomi Band 9 Pro** | `xiaomi-band-9-pro` | [`xiaomi-band-9-pro-3.1.190`](targets/xiaomi-band-9-pro-3.1.190/README.md) | Mirage 通过 (`8/8` + 实时通知 + Focus V2 + v8 图标自动转码实拍)，实机 `NOT_PROBED` | 不支持 (fail-closed) | 基础桥接 (`ctx->notify`, 实时实测) | **原生 Focus V2 (`scene=0` + LVGL v8, Mirage 实测)** | 不支持 (fail-closed) | JSON 信箱 SDK |

> **说明**：各固件目标使用精确 AP SHA-256 钉死与独立目标适配层，未实现的固件注入后端默认 fail-closed 返回 `LUMINKIT_ERR_NOT_IMPLEMENTED`，绝不猜测或越界调用未验证地址。Mirage 验收结果仅代表模拟器级证据，不等同于真机验收。

---

## 实机模拟器效果展示

> **证据边界说明**：以下截图均采集自 **真实 Mirage 模拟器 + 经 SHA-256 校验的官方固件** 上的端到端运行结果；全部 6 个目标的实体真机硬件目前均处于 `NOT_PROBED` 状态。

### Xiaomi Band 10 Pro (`p67` / `3.101.043`, `336×480`)

无独立应用图标、Canopus Manager 专属设置、快捷按钮直接位于「编辑」上方并接入原生编辑模式（红色 `-` / 绿色 `+` 角标）、自由画布小组件与全屏居中 Focus V2 焦点通知：

![Xiaomi Band 10 Pro 全能力 Mirage 实机模拟器验证](docs/images/p67-features.png)

`p67` 全部 25 款系统内置小组件参数化复刻（`326px` 卡片池）：

![Xiaomi Band 10 Pro 25 款系统小组件全集](docs/images/p67-all-25-widgets.png)

### Xiaomi Band 11 NFC (`q66` / `4.100.211`, `212×520`)

Manager 配置页、控制中心快捷按钮、「一页一个小组件」全屏页与多行全屏居中 Focus V2（表盘胶囊 + 全屏展开卡）：

![Xiaomi Band 11 NFC 全能力 Mirage 实机模拟器验证](docs/images/q66-211-features.png)

`q66` 全部 23 款系统内置小组件参数化复刻（`212×520` 一页一个小组件）：

![Xiaomi Band 11 23 款全屏系统小组件全集](docs/images/q66-all-23-widgets.png)

### Xiaomi Band 10 (`o66` / `3.1.33`, `3.1.28`) 与 Xiaomi Band 9 Pro (`n67` / `3.1.190`)

实时普通通知、`analyze->insert` Focus V2 三区卡片及 Band 9 Pro LVGL v9→v8 图标自动转码：

![Xiaomi Band 10 与 Band 9 Pro Mirage 实机模拟器验证](docs/images/o66-n67-features.png)

---

## 使用指南（开发者接入导航）

LuminKit 本身不提供直接面向终端用户的独立 UI；第三方模块或快应用可按所属开发栈查阅以下**全中文接入与适配指南**：

| 接入方向 | 目标读者 | 核心文档与源码入口 | 涵盖内容 |
|---|---|---|---|
| **Canopus 模块接入（C / Rust）** | 其他 Canopus ABI 2 模块开发者 | **[Canopus 模块接入指南 (`docs/module-api.md`)](docs/module-api.md)**<br>头文件：[`include/luminkit_abi.h`](include/luminkit_abi.h) · [`luminkit_client.h`](include/luminkit_client.h) · [`luminkit_widget_dsl.h`](include/luminkit_widget_dsl.h) · [`luminkit_widget_presets.h`](include/luminkit_widget_presets.h)<br>参考示例：[`demo/luminkit_demo/`](demo/luminkit_demo/) | 总线发现（`ctx->bus` 同步/异步就绪绑定）、快捷按钮与页面跳转（`luminkit_open_page`）、自由画布小组件 + 2D 矢量绘图与 25/23 款系统预设、普通通知、超级岛 Focus V2 与 `sched_*` 精确时间戳调度、代次守卫与重入规则 |
| **Vela 快应用接入（JS / UX）** | Xiaomi Vela 快应用开发者 | **[Vela 快应用接入与适配指南 (`docs/quickapp-api.md`)](docs/quickapp-api.md)**<br>双通道 SDK：[`sdk/quickapp/luminkit-sdk.js`](sdk/quickapp/luminkit-sdk.js)<br>图标转码：[`scripts/make_notify_icon.py`](scripts/make_notify_icon.py)<br>示例项目：[`demo/quickapp-demo/`](demo/quickapp-demo/) | 原生 `@app-module/luminkit` 与 JSON 信箱自动降级通道、能力探测 `caps`、超级岛 / 普通通知 / 精确时间戳定时调度、`.png`→LVGL `.bin` 图标转换、自由画布小组件与快捷按钮协议规范 |
| **新固件适配与模拟器验证** | 底层适配与 QA 协作者 | **[目标固件适配指南 (`docs/target-adaptation.md`)](docs/target-adaptation.md)** · **[Mirage 模拟器测试指南 (`docs/mirage-testing.md`)](docs/mirage-testing.md)** · **[架构设计 (`docs/architecture.md`)](docs/architecture.md)** | 精确 AP SHA-256 校验、fail-closed 后端桩实现、Canopus 守护态打包与外置盘 Mirage 全链路调试 |

---

## 快速构建与测试

> **外置盘约定**：本项目的所有操作、固件下载、Mirage Library、构建缓存均在外置盘路径（如 `/Volumes/Yulimfish/...`）执行，详见 [`Agent.md`](Agent.md)。

### 1. 运行宿主单元测试（ASan / UBSan）

```sh
CANOPUS_ROOT=/Volumes/Yulimfish/Projects/Canopus sh scripts/test-host.sh
```

### 2. 编译、校验全部目标 ELF 并打包 `.canopus`（含 Demo 模块）

```sh
CANOPUS_ROOT=/Volumes/Yulimfish/Projects/Canopus sh scripts/package.sh --with-demo
```

产物输出：
- `dist/luminkit-0.1.0.canopus`（含 6 目标 ELF、CMI2 回执及 `i18n.bin`）
- `demo/luminkit_demo/dist/luminkit_demo-0.1.0.canopus`

### 3. 基于真实 Mirage 模拟器运行端到端验证

```sh
# p67 (Xiaomi Band 10 Pro 3.101.043) — 快捷按钮 / 小组件 / 全套 25 款复刻演示
python3 -u scripts/test-mirage.py 043 --tile-walk
python3 -u scripts/test-mirage.py 043 --widget-walk
python3 -u scripts/test-mirage.py 043 --showcase-walk

# q66 (Xiaomi Band 11 4.100.211) — 快捷按钮 / 小组件 / 全套 23 款复刻演示
python3 -u scripts/test-mirage.py 211 --tile-walk
python3 -u scripts/test-mirage.py 211 --widget-walk
python3 -u scripts/test-mirage.py 211 --showcase-walk

# q66ys (Xiaomi Band 11 4.100.230) — 快捷按钮 / 小组件交互验证
python3 -u scripts/test-mirage.py 230 --tile-walk
python3 -u scripts/test-mirage.py 230 --widget-walk
```

详细固件下载、导入与模拟器调试流程见 [`docs/mirage-testing.md`](docs/mirage-testing.md)。

---

## 文档索引

- 🤝 **[协作规范与规则 (`Agent.md`)](Agent.md)** — 多人协作、外置盘规则、Mirage 实测要求、证据红线
- 📋 **[交接账本 (`HANDOFF.md`)](HANDOFF.md)** — 当前进度、实测矩阵、已知问题与下一步任务
- 🏗️ **[架构设计 (`docs/architecture.md`)](docs/architecture.md)** — 分层架构、线程与总线重入约束、生命周期与状态机
- 🔌 **[模块调用接口 (`docs/module-api.md`)](docs/module-api.md)** — C/Rust 模块通过 `ctx->bus` 发现与调用 LuminKit 指南
- 📱 **[快应用接口规范 (`docs/quickapp-api.md`)](docs/quickapp-api.md)** — `@app-module/luminkit` JS Feature 协议与错误码
- 🎯 **[目标固件适配指南 (`docs/target-adaptation.md`)](docs/target-adaptation.md)** — 新增目标固件与落地真实固件注入后端的步骤
- 🧪 **[Mirage 模拟器测试指南 (`docs/mirage-testing.md`)](docs/mirage-testing.md)** — 固件下载、外置盘隔离与端到端脚本

---

## 许可证

LuminKit 基于 [GNU Affero General Public License v3.0 (AGPL-3.0-only)](LICENSE) 开源发布。
