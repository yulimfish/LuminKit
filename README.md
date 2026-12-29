# LuminKit

> **面向 Xiaomi Vela / Canopus 生态的底层能力基座模块 (`luminkit`)**  
> 无原生桌面应用注册、仅在 **Canopus 管理器** 中可配置，为其他 Canopus 模块与快应用统一承载 **小组件、通知、超级岛通知、控制中心快捷按钮** 四大系统注入能力接口。

[![License: AGPL v3](https://img.shields.io/badge/License-AGPL_v3-blue.svg)](LICENSE)
[![Canopus ABI](https://img.shields.io/badge/Canopus_ABI-2-brightgreen.svg)](Canopus.toml)
[![LuminKit ABI](https://img.shields.io/badge/LuminKit_ABI-1.4-informational.svg)](include/luminkit_abi.h)

---

## 核心定位

- **无原生应用注册**：不注册桌面图标、不声明 `CANOPUS_FLAG_HAS_NATIVE_APP`、不调用 `ctx->launcher->register_app`。
- **仅在 Canopus 管理器中配置**：通过 Canopus `ctx->ui->set_entry` 在 Canopus 管理器模块详情页中提供配置与状态视图，使用 `ctx->kv` 持久化各项能力开关。
- **无独立终端用户 UI**：模块自身只提供接口、注册表、生命周期守卫与底层实现；调试和验收配套提供：
  - [`demo/luminkit_demo/`](demo/luminkit_demo/) — 伴生 Canopus 测试模块（用于联调模块间总线发现、能力查询与四域接口）
  - [`demo/quickapp-demo/`](demo/quickapp-demo/) — 伴生快应用调用示例（`@app-module/luminkit`）
- **四大能力域**：
  1. **小组件 (`widget`)**：支持模板卡片与 **ABI 1.4 自由画布 + 2D 矢量绘图与渐变引擎**（[`luminkit_widget_dsl.h`](include/luminkit_widget_dsl.h) / [`luminkit_widget_presets.h`](include/luminkit_widget_presets.h) — 卡片与组件原生线性渐变、嵌套 `BOX` 的 `ABSOLUTE` / `COLUMN` / `ROW` / `GRID` 布局、`LUMINKIT_WNODE_DRAW` 抗锯齿线段/折线填充/圆弧/径向光晕/柱状图与区间条；在 `p67` 上以 `326px` 竖向滚动卡片池渲染全部 25 款系统预设，在 `q66` 上以系统原生的“一页一个小组件” (`212×520`, `LUMINKIT_WMETRIC_FLAG_PAGE_PER_WIDGET`) 渲染全部 23 款全屏系统预设）
  2. **通知 (`notification`)**：发送 / 标签替换 / 取消 / 配额查询（当前已接入 Canopus `ctx->notify` 基础桥接）
  3. **超级岛通知 (`super_island`)**：发布 / 更新进度与配色 / 关闭实时胶囊
  4. **控制中心快捷按钮 (`quick_tile`)**：注册 / 更新 / 状态同步 / 注销快捷开关，支持单击开关切换、长按进入页面、单击直接进入页面（`luminkit_open_page`）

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
| **Xiaomi Band 10 Pro** | `p67` | [`xiaomi-band-10-pro-3.101.043`](targets/xiaomi-band-10-pro-3.101.043/README.md) | Mirage 通过 (`8/8` + 快捷按钮 + 小组件实测)，实机 `NOT_PROBED` | **原生注入 (Mirage 实测)** | 基础桥接 (`ctx->notify`) | 桩实现(接口就绪) | **原生注入 (Mirage 实测)** | 已探测 `ADR-CAN-014`（待绑定 Feature 描述） |
| **Xiaomi Band 11 (CN/NFC/TC)** | `q66` | [`xiaomi-band-11-4.100.211`](targets/xiaomi-band-11-4.100.211/README.md) | Mirage 通过 (`8/8` + 快捷按钮 + 小组件实测)，实机 `NOT_PROBED` | **原生注入 (Mirage 实测)** | 基础桥接 (`ctx->notify`) | 桩实现(接口就绪) | **原生注入 (Mirage 实测)** | 待上游 Canopus 支持 q66 `ADR-CAN-014` |
| **Xiaomi Band 11 (q66ys)** | `q66` | [`xiaomi-band-11-4.100.230`](targets/xiaomi-band-11-4.100.230/README.md) | Mirage 通过 (`8/8` + Manager UI + 快捷按钮 + 小组件实测)，实机 `NOT_PROBED` | **原生注入 (Mirage 实测)** | 基础桥接 (`ctx->notify`) | 桩实现(接口就绪) | **原生注入 (Mirage 实测)** | 待上游 Canopus 支持 q66 `ADR-CAN-014` |

> **说明**：各固件目标使用精确 AP SHA-256 钉死与独立目标适配层，未实现的固件注入后端默认 fail-closed 返回 `LUMINKIT_ERR_NOT_IMPLEMENTED`，绝不猜测或越界调用未验证地址。Mirage 验收结果仅代表模拟器级证据，不等同于真机验收。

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
- `dist/luminkit-0.1.0.canopus`（含 `043` / `211` / `230` 三目标 ELF、CMI2 回执及 `i18n.bin`）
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
