# Canopus 模块接入指南 (`docs/module-api.md`)

其他 Canopus ABI 2 模块（C 或 Rust）可通过本指南接入 LuminKit，无需静态链接 LuminKit 符号，也无需在调用方中硬编码任何固件地址。

---

## 1. 引入公共头文件

从 `LuminKit/include/` 引入以下头文件：

- [`luminkit_abi.h`](../include/luminkit_abi.h) — 二进制 ABI v1.5 类型定义、容量上限、错误码、总线主题（Bus Topics）、渐变与 2D 矢量绘图指令、超级岛扩展字段、定时任务描述符以及 `struct luminkit_service_v1`。
- [`luminkit_client.h`](../include/luminkit_client.h) — Header-only C 客户端辅助封装，提供同步/异步发现、生命周期绑定及类型安全的接口调用。
- [`luminkit_widget_dsl.h`](../include/luminkit_widget_dsl.h) — Header-only ABI 1.3/1.4 自由画布、原生渐变、2D 矢量绘图指令与局部节点刷新 DSL 构建器。
- [`luminkit_widget_presets.h`](../include/luminkit_widget_presets.h) — 系统内置小组件参数化复刻预设集（覆盖 `p67` 全部 25 款与 `q66` 全部 23 款内置小组件样式）。

在调用方模块的 `Canopus.toml` 中添加头文件路径：

```toml
[build]
include_dirs = ["../LuminKit/include"]
```

---

## 2. 发现并绑定 LuminKit（与加载顺序无关）

由于 Canopus 模块的激活顺序不固定，调用方模块必须**同时**支持：
1. **同步发现**（`luminkit` 已先行激活：`luminkit_client_discover`）；
2. **异步就绪绑定**（`luminkit` 随后激活：订阅 `LUMINKIT_BUS_TOPIC_READY` 并调用 `luminkit_client_bind_ready_event`）。

```c
#include "canopus_module_entry.h"
#include "luminkit_client.h"

static struct luminkit_client s_lk;
static int32_t s_ready_sub = -1;
static int32_t s_stop_sub = -1;

static void on_luminkit_ready(const struct canopus_context_v1 *ctx,
                              const char *topic,
                              const void *payload,
                              uint32_t len,
                              void *user_data)
{
    (void)ctx; (void)topic; (void)user_data;
    /* 在总线回调内安全执行：此函数不会递归调用 ctx->bus->publish */
    if (luminkit_client_bind_ready_event(payload, len, &s_lk) == LUMINKIT_OK) {
        /* 绑定成功后即可直接通过 C vtable 调用 luminkit_query_caps(&s_lk, ...) 等接口 */
    }
}

static void on_luminkit_stopping(const struct canopus_context_v1 *ctx,
                                 const char *topic,
                                 const void *payload,
                                 uint32_t len,
                                 void *user_data)
{
    (void)ctx; (void)topic; (void)payload; (void)len; (void)user_data;
    luminkit_client_reset(&s_lk);
}

static int32_t my_activate(const struct canopus_context_v1 *ctx)
{
    s_ready_sub = ctx->bus->subscribe(ctx, LUMINKIT_BUS_TOPIC_READY, on_luminkit_ready, 0);
    s_stop_sub = ctx->bus->subscribe(ctx, LUMINKIT_BUS_TOPIC_STOPPING, on_luminkit_stopping, 0);

    if (luminkit_client_discover(ctx, &s_lk) == LUMINKIT_OK) {
        /* LuminKit 已处于激活状态并完成绑定 */
    }
    return 0;
}

static int32_t my_deactivate(const struct canopus_context_v1 *ctx)
{
    if (luminkit_client_is_bound(&s_lk)) {
        (void)luminkit_unregister_owner(&s_lk, "my_module");
    }
    if (s_stop_sub >= 0) (void)ctx->bus->unsubscribe(ctx, s_stop_sub);
    if (s_ready_sub >= 0) (void)ctx->bus->unsubscribe(ctx, s_ready_sub);
    luminkit_client_reset(&s_lk);
    return 0;
}
```

---

## 3. 查询设备能力与后端就绪状态

调用具体能力域前，建议先调用 `luminkit_query_caps()` 确认当前固件上的后端实现等级与开关状态：

```c
struct luminkit_capabilities_v1 caps = {0};
caps.struct_size = sizeof(caps);
if (luminkit_query_caps(&s_lk, &caps) == LUMINKIT_OK) {
    /* 检查各域后端等级：
     *   caps.widget_backend, caps.notify_backend,
     *   caps.island_backend, caps.tile_backend, caps.quickapp_backend
     * 检查在 Canopus 管理器中开启的权限掩码：caps.enabled_mask */
}
```

后端状态值（`enum luminkit_backend_state`）：
- `LUMINKIT_BACKEND_UNSUPPORTED` (`0`)：当前固件或 Supervisor 不支持该机制。
- `LUMINKIT_BACKEND_STUB` (`1`)：接口与内存槽位合同就绪，尚未落地原生固件注入（真实调用返回 `LUMINKIT_ERR_NOT_IMPLEMENTED`）。
- `LUMINKIT_BACKEND_BASELINE` (`2`)：由标准 Canopus Supervisor 服务承载（例如 `ctx->notify` 普通通知）。
- `LUMINKIT_BACKEND_NATIVE` (`3`)：已实现并验证目标固件的原生注入后端。

---

## 4. 四大能力域接口详解

### 4.1 小组件 (`widget_*`)

LuminKit 同时支持 **经典模板卡片** 与 **ABI 1.3/1.4 自由布局画布 + 2D 矢量绘图引擎**。

#### 4.1.1 经典模板小组件

- `luminkit_widget_register(&s_lk, &desc)` -> 成功返回正整数 `widget_id`，失败返回负错误码
- `luminkit_widget_update(&s_lk, widget_id, &upd)` -> `LUMINKIT_OK` 或负错误码
- `luminkit_widget_unregister(&s_lk, widget_id)` -> `LUMINKIT_OK` 或负错误码

关键约束与特性：
- `(owner_id, widget_key)` 必须唯一，重复注册返回 `LUMINKIT_ERR_EXIST`。
- 最大并发槽位数：`LUMINKIT_MAX_WIDGETS`（16）。
- 尺寸档位（`enum luminkit_widget_size`）：`COMPACT` (1)、`MEDIUM` (2)、`LARGE` (3)。
- 布局类型（`enum luminkit_widget_layout`）：`CARD` (1)、`METRIC` (2)、`LIST` (3)、`CUSTOM` (4)。对于 `METRIC` / `CARD`，`payload`（UTF-8 文本，`payload_len` 字节）会作为主数值/摘要文本渲染在 `title` 与 `subtitle` 下方，并可通过 `luminkit_widget_update()` 实时刷新。
- 交互回调：设置 `LUMINKIT_WIDGET_FLAG_INTERACTIVE` 并传入 `on_action(widget_id, action_code, user_data)`，即可在 LVGL UI 线程接收点击 `LUMINKIT_WIDGET_ACTION_CLICK` (`0u`) 与长按 `LUMINKIT_WIDGET_ACTION_LONG_PRESS` (`1u`)，在回调中实时刷新小组件或调用 `luminkit_open_page()` 跳转页面。
- 设置 `LUMINKIT_WIDGET_FLAG_DRY_RUN` 可仅测试内存槽位校验与生命周期，不在桌面上挂载真实卡片。

#### 4.1.2 自由声明式画布、原生渐变与 2D 矢量绘图（ABI 1.3 / 1.4）

创作者可先查询屏幕几何尺寸，再使用 [`include/luminkit_widget_dsl.h`](../include/luminkit_widget_dsl.h) 自由编排组件树，或直接使用 [`include/luminkit_widget_presets.h`](../include/luminkit_widget_presets.h) 提供的全套系统同款预设构建器：

- `luminkit_widget_query_metrics(&s_lk, &metrics)`：获取当前机型的 `screen_width`、`screen_height`、`deck_width`（`p67` 为 `326px`，`q66` 为 `212px`）、`default_card_radius`、`flags`（`q66` 上带有 `LUMINKIT_WMETRIC_FLAG_PAGE_PER_WIDGET`，表示每个小组件独占一张 `212×520` 页面；`p67` 为 `0`，表示竖向滚动卡片流）、`max_nodes_per_widget`（`16`）以及全局共享节点池配额 `node_pool_free` / `node_pool_capacity`（`96`）。
- **挂载画布的方式**（二选一即可）：
  - **注册/更新时内联挂载**：设置 `wdesc.layout_kind = LUMINKIT_WIDGET_LAYOUT_CUSTOM`，`wdesc.payload = &canvas`，`wdesc.payload_len = sizeof(canvas)`（需确保 `canvas.magic == LUMINKIT_MAGIC_WIDGET_CANVAS`）。
  - **注册后独立挂载**：调用 `luminkit_widget_set_canvas(&s_lk, widget_id, &canvas)`。
- **卡片容器、线性渐变与并排排版**（`struct luminkit_widget_canvas_v1`）：
  - `width` / `height` 支持像素值、百分比 `LUMINKIT_WCOORD_PCT(1..100)` 以及 `LUMINKIT_WCOORD_AUTO`（自动匹配 `deck_width` 或默认高度）。
  - 样式与原生渐变：`bg_color`、`bg_opa`、`radius`、`luminkit_canvas_set_gradient(&canvas, grad_color, dir, main_stop, grad_stop)`（支持垂直 `VER`、水平 `HOR`、对角 `DIAG_TL_BR` / `DIAG_BL_TR`）、`border_color`、`border_width`、`border_opa`、`pad_*`、`margin_bottom`。
  - 标志位：`LUMINKIT_WCANVAS_FLAG_INLINE` 允许窄卡片（如 `LUMINKIT_WCOORD_PCT(48)`）在宽度允许时自动同一行并排排列；`LUMINKIT_WCANVAS_FLAG_NO_CLIP` 关闭圆角裁剪；`LUMINKIT_WCANVAS_FLAG_FULL_PAGE` 在“一页一小组件”设备（如 `q66`）上以全屏高度（`212×520`）展示。
- **多层级容器与布局模式**：
  - 每个小组件 `nodes[]` 最多包含 `LUMINKIT_WIDGET_MAX_NODES`（`16`）个节点，全局共享 `LUMINKIT_WIDGET_NODE_POOL_MAX`（`96`）个节点槽位。`parent_index` 必须满足 `-1 <= parent_index < current_index`，且父节点类型必须是 `LUMINKIT_WNODE_BOX`。
  - 容器 `layout_mode` 支持 `ABSOLUTE`（9 方位锚点 `LUMINKIT_WALIGN_*` + 偏移 `x`/`y`）、`COLUMN`、`ROW` 和 `GRID`（`grid_cols` `1..6`，带 `gap`、`row_gap`、`cross_align`）。
- **节点类型与 2D 矢量绘图引擎 (`LUMINKIT_WNODE_DRAW`)**：
  - 支持 `BOX`（嵌套渐变容器）、`LABEL`（`WFONT_SMALL`/`MEDIUM`/`LARGE` 字号与对齐）、`IMAGE`（LVGL 资源路径 + `scale_x`/`scale_y`，`256 = 1.0x`）、`BAR`（进度条，支持范围与渐变前景）、`BUTTON`（可点击渐变胶囊按钮）及 `LUMINKIT_WNODE_DRAW`（基于 [`src/widget_draw.c`](../src/widget_draw.c) 的定点 ARGB8888 抗锯齿矢量画布）。
  - 通过 `luminkit_canvas_set_draw_storage(&canvas, draws)` 绑定绘图指令缓冲区（单小组件最多 16 条指令），支持：`GRAD_RECT`（多方向渐变矩形）、`RADIAL_GLOW`（径向光晕）、`LINE`（实线/虚线/渐变线）、`POLYLINE`（折线 + 面积渐变填充 `AREA_FILL` + 顶点圆点 `DOTS` + `0..1000` 归一化坐标 `NORM_1000`）、`ARC`（渐变圆弧进度/圆环，支持圆角端点 `ROUND_CAP` 与底轨透明度）、`BARS`（柱状图/睡眠阶段多色柱/双端区间柱 `BAR_RANGE` + `STAGE_PALETTE`）以及 `CIRCLE`（实心圆/环形圆）。
  - 通过 `luminkit_canvas_add_button()` 或 `luminkit_node_set_actions()` 绑定节点独立的 `click_action` / `long_press_action` 动作码（例如 `10u`、`11u`），点击后将原样回调至 `wdesc.on_action`。
- **局部热更新（免整树重建）**：
  - `luminkit_widget_patch_nodes(&s_lk, widget_id, &patch)` 按非零 `node_id` 精准修改文字、进度条数值、颜色、边框、透明度、显隐、几何坐标或图片缩放（`LUMINKIT_WPATCH_*`）。
- **内置系统预设库 (`luminkit_widget_presets.h`)**：
  - 内含 `p67` 全部 25 款与 `q66` 全部 23 款内置小组件的参数化构造器：`activities`（活力三环）、`heartrate`（心率）、`sleep`（睡眠）、`spo2`（血氧）、`stress`（压力）、`weather`（天气）、`breath`（呼吸）、`sport`（运动）、`sport_record`（运动记录）、`sport_course`（课程）、`calendar`（日程）、`alarm`（闹钟）、`stopwatch`（秒表）、`timer`（计时器）、`worldclock`（世界时钟）、`music`（音乐）、`compass`（指南针）、`womenhealth`（女性健康）、`per_calendar`（万年历）、`aivs`（小爱同学）、`alipay`（支付宝）、`wxpay`（微信支付）、`nfccard`（卡包）以及 `p67` 专属的 `battery`（电量）与 `mijia`（米家）。

示例（使用 `luminkit_widget_dsl.h` 构造自定义交互小组件）：

```c
#include "luminkit_client.h"
#include "luminkit_widget_dsl.h"

struct luminkit_widget_canvas_v1 canvas;
struct luminkit_widget_node_v1 nodes[LUMINKIT_WIDGET_MAX_NODES];
int32_t hdr, row, lbl;

luminkit_canvas_init(&canvas, nodes, LUMINKIT_WCOORD_AUTO, 148);
luminkit_canvas_set_style(&canvas, 0x00141E30, 255u, 28u);
luminkit_canvas_set_border(&canvas, 0x002E5AAC, 2u, 255u);
luminkit_canvas_set_padding(&canvas, 14u, 12u, 14u, 12u);
luminkit_canvas_set_layout(&canvas, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_START, 10u, 0u, 0u);

hdr = luminkit_canvas_add_box(&canvas, -1, 0u, LUMINKIT_WCOORD_AUTO, 32, 0u, 0u, 0u);
luminkit_node_set_box_layout(&canvas, hdr, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 6u, 0u, 0u);
lbl = luminkit_canvas_add_label(&canvas, (int8_t)hdr, 0u, "自定义进度", 0x00FFFFFF, LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
luminkit_node_set_size(&canvas, lbl, LUMINKIT_WCOORD_PCT(60), 30);
lbl = luminkit_canvas_add_label(&canvas, (int8_t)hdr, 1u, "60%", 0x0018B87A, LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_RIGHT);
luminkit_node_set_size(&canvas, lbl, LUMINKIT_WCOORD_AUTO, 30);

(void)luminkit_canvas_add_bar(&canvas, -1, 2u, LUMINKIT_WCOORD_AUTO, 16, 0, 100, 60, 0x0022304A, 0x0018B87A, 8u);

row = luminkit_canvas_add_box(&canvas, -1, 0u, LUMINKIT_WCOORD_AUTO, 42, 0u, 0u, 0u);
luminkit_node_set_box_layout(&canvas, row, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 10u, 0u, 0u);
(void)luminkit_canvas_add_button(&canvas, (int8_t)row, 3u, "+20%", LUMINKIT_WCOORD_PCT(48), 40,
                                 0x00277AF7, 0x00FFFFFF, LUMINKIT_WFONT_SMALL, 18u, 10u);
(void)luminkit_canvas_add_button(&canvas, (int8_t)row, 4u, "打开页面", LUMINKIT_WCOORD_PCT(48), 40,
                                 0x00E68A00, 0x00FFFFFF, LUMINKIT_WFONT_SMALL, 18u, 11u);
```

---

### 4.2 普通通知 (`notify_*`)

- `luminkit_notify_post(&s_lk, &req)` -> 正整数 `notify_id` 或负错误码
- `luminkit_notify_cancel(&s_lk, notify_id)` -> `LUMINKIT_OK` 或负错误码
- `luminkit_notify_query_quota(&s_lk, &out_quota)` -> `LUMINKIT_OK` 或负错误码

关键规则：
- 基础桥接模式委托给 Canopus `ctx->notify->post` / `post_with_icon` 发送系统实时通知，**与超级岛通知完全独立、无互斥限制**。
- 传入 `LUMINKIT_NOTIFY_FLAG_REPLACE_TAG` 时，相同 `(owner_id, tag)` 将复用跟踪槽位。
- 由于 `ctx->notify` 属于发后即忘（不可从系统通知栏撤回），当 16 个跟踪槽位均被基础通知占满时，LuminKit 会按 FIFO 淘汰最早的基础槽位，不会永久卡死返回 `LUMINKIT_ERR_NOMEM`；而 `DRY_RUN` 与原生可撤回槽位仍严格限制在 `LUMINKIT_MAX_NOTIFS`（16）以内。
- Canopus 返回 `CANOPUS_NOTIFY_HAPTIC_SKIPPED` 会被视作发布成功。
- 提示：普通通知支持通过 `icon_path` 指定自定义图标 `.bin` 路径（可用 [`scripts/make_notify_icon.py`](../scripts/make_notify_icon.py) 生成），在 Band 9 Pro（LVGL v8）上会自动转码兼容。

---

### 4.3 超级岛 / 焦点通知 (`island_*`)

- `luminkit_island_publish(&s_lk, &desc)` -> 正整数 `island_id` 或负错误码
- `luminkit_island_publish_ext(&s_lk, &desc, &ext)` *(ABI 1.5)* -> 支持附加扩展字段与动态图标
- `luminkit_island_update(&s_lk, island_id, &upd)` -> `LUMINKIT_OK` 或负错误码
- `luminkit_island_dismiss(&s_lk, island_id)` -> `LUMINKIT_OK` 或负错误码

关键规则：
- `progress_permille` 必须在 `0..1000` 范围内。
- `update_mask` 指定需要更新的数值字段（`LUMINKIT_ISLAND_UPD_ACCENT`、`LUMINKIT_ISLAND_UPD_PROGRESS`、`LUMINKIT_ISLAND_UPD_TTL`）。
- 并发容量上限：`LUMINKIT_MAX_ISLANDS`（8）。
- **ABI 1.5 扩展 (`luminkit_island_ext_v1`)**：支持自定义应用显示名 `app_name`、三区卡片右下角提示 `hint_label` / `hint_value`、胶囊小图标 `small_icon_path`（48×48），以及震动提醒标志 `LUMINKIT_ISLAND_FLAG_VIBRATE`。

---

### 4.4 控制中心快捷按钮 (`tile_*`) 与页面跳转 (`open_page`)

- `luminkit_tile_register(&s_lk, &desc)` -> 正整数 `tile_id` 或负错误码
- `luminkit_tile_update(&s_lk, tile_id, &upd)` -> `LUMINKIT_OK` 或负错误码
- `luminkit_tile_set_state(&s_lk, tile_id, new_state)` -> `LUMINKIT_OK` 或负错误码
- `luminkit_tile_unregister(&s_lk, tile_id)` -> `LUMINKIT_OK` 或负错误码
- `luminkit_open_page(&s_lk, app_id, page_id)` *(ABI 1.2)* -> `LUMINKIT_OK` 或负错误码

关键规则：
- 按钮状态：`INACTIVE` (0)、`ACTIVE` (1)、`BUSY` (2)、`UNAVAILABLE` (3)。
- 容量上限：`LUMINKIT_MAX_TILES`（16）。
- 常见交互模式：
  - **快捷开关（单击切换）**：使用 `LUMINKIT_TILE_KIND_TOGGLE`，在 `on_click` 中调用 `luminkit_tile_set_state` / `luminkit_tile_update`（若未传 `on_click`，LuminKit 将自动在 `INACTIVE <-> ACTIVE` 间切换）。
  - **长按进入页面**：设置 `LUMINKIT_TILE_FLAG_LONG_PRESS`，在 `on_long_press` 中调用 `luminkit_open_page(&s_lk, app_id, page_id)`（`app_id` 可为调用方通过 `ctx->launcher->register_app` 注册的模块页或系统内置应用名如 `"flashlight"`）。
  - **单击直接进入页面**：使用 `LUMINKIT_TILE_KIND_ACTION`，在 `on_click` 中直接调用 `luminkit_open_page(&s_lk, app_id, page_id)`。
- 在 `p67 (3.101.043)` 上，LuminKit 快捷按钮直接融入系统控制中心的「编辑」按钮上方网格区，并支持进入控制中心编辑模式通过原生红色 `-` / 绿色 `+` 角标移除、添加及跨重启持久化保存。
- 所有交互回调均在 LVGL UI 线程执行；处于 `LUMINKIT_TILE_STATE_UNAVAILABLE` 的按钮会忽略点击与长按。

---

### 4.5 精确时间戳定时调度 (`sched_*`, ABI 1.5)

LuminKit 提供可选的、**零业务策略侵入**的精确时间戳触发器，到点后按请求原样触发普通通知或超级岛通知：

- `luminkit_sched_upsert(&s_lk, &job)`：注册或覆盖 `(owner_id, job_key)` 定时任务，在 `trigger_epoch_sec`（UTC Unix 秒，`0` 表示立即触发）触发 `LUMINKIT_SCHED_KIND_NOTIFY` 或 `LUMINKIT_SCHED_KIND_ISLAND`。
- `luminkit_sched_cancel(&s_lk, owner_id, job_key)`：取消指定定时任务。
- `luminkit_sched_clear_owner(&s_lk, owner_id)`：清空该 `owner_id` 名下的全部定时任务。

---

### 4.6 按 Owner 批量清理

- `luminkit_unregister_owner(&s_lk, owner_id)` 会一次性注销指定 `owner_id` 创建的所有小组件、超级岛、快捷按钮及通知跟踪槽位，并返回清理总数。**请务必在模块 `deactivate()` 中调用此接口。**

---

## 5. 总线命令信封回退 (`luminkit/cmd`)

对于不便持有 C vtable 指针的调用方（例如未做 C FFI 封装的 Rust 模块），可直接向主题 `LUMINKIT_BUS_TOPIC_CMD`（`"luminkit/cmd"`）发布 `struct luminkit_cmd_msg_v1`，LuminKit 会同步执行并将返回值写入 `msg.reply->result`。

**ABI 1.5** 已支持全部 23 个操作码：
`QUERY_CAPS` (1)、`WIDGET_REG` (2)、`WIDGET_UNREG` (3)、`NOTIFY_POST` (4)、`ISLAND_PUBLISH` (5)、`ISLAND_DISMISS` (6)、`TILE_REG` (7)、`TILE_SET_STATE` (8)、`TILE_UNREG` (9)、`UNREG_OWNER` (10)、`WIDGET_UPDATE` (11)、`NOTIFY_CANCEL` (12)、`NOTIFY_QUERY_QUOTA` (13)、`ISLAND_UPDATE` (14)、`TILE_UPDATE` (15)、`OPEN_PAGE` (16，传入 `struct luminkit_page_req_v1`)、`WIDGET_SET_CANVAS` (17)、`WIDGET_PATCH_NODES` (18)、`WIDGET_METRICS` (19)、`ISLAND_PUBLISH_EXT` (20，传入 `struct luminkit_island_ext_req_v1`)、`SCHED_UPSERT` (21，传入 `struct luminkit_sched_job_v1`)、`SCHED_CANCEL` (22，传入 `struct luminkit_sched_cancel_req_v1`)、`SCHED_CLEAR_OWNER` (23，传入 `owner_id` 字符串)。

> **总线重入禁忌**：严禁在 `ctx->bus` 回调函数（例如 `luminkit/ready` 回调）内部再次调用 `ctx->bus->publish("luminkit/cmd", ...)`——Canopus 会以 `CANOPUS_SVC_ERR_BUSY` 拒绝嵌套发布。请直接使用 `luminkit/ready` 载荷携带的 `struct luminkit_service_v1 *` C 指针调用或延后至定时器中执行。

---

## 6. 完整参考实现

完整且经过 `p67` / `q66` / `o66` / `n67` 真实 Mirage 模拟器全量实测的 Canopus 模块接入示例，请参考：
- [`demo/luminkit_demo/src/luminkit_demo.c`](../demo/luminkit_demo/src/luminkit_demo.c)
