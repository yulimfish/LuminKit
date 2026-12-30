# LuminKit 架构设计说明书 (`docs/architecture.md`)

## 1. 设计目标与非目标约束

**LuminKit (`luminkit`)** 是面向 Xiaomi Vela 穿戴固件、基于 **Canopus ABI 2** 的底层无界面能力基座模块。它为四类系统注入表面提供统一的运行时注册表、参数校验层、生命周期守卫与精确固件目标适配边界：

1. **小组件 (`widget`)** — 支持经典模板卡片与 ABI 1.3/1.4 自由画布 + 原生渐变 + 2D 矢量绘图，按机型差异适配卡片流（`p67`）或“一页一小组件”（`q66`）。
2. **普通通知 (`notification`)** — 负责通知投递、Tag 替换与配额管理（基于 `ctx->notify` 提供基础桥接，与超级岛完全独立）。
3. **超级岛 / 焦点通知 (`super_island`)** — 负责 Focus V2 实时胶囊与展开卡片的发布、更新、震动提醒、动态双图标同步及撤销，并可选精确时间戳定时触发。
4. **控制中心快捷按钮 (`quick_tile`)** — 负责快捷开关注册、状态同步、单击切换/跳页及长按进页（`open_page`）。

### 架构非目标（不可违背的红线）

- **零原生应用注册**：LuminKit 严禁声明桌面图标、严禁设置 `CANOPUS_FLAG_HAS_NATIVE_APP`、严禁调用 `ctx->launcher->register_app`（`descriptor.flags = 0u`）。
- **无独立终端用户 UI**：模块仅在 **Canopus 管理器** 内部通过 `ctx->ui->set_entry` 暴露配置与诊断页；功能演示与集成调试由伴生 Demo（[`demo/luminkit_demo/`](../demo/luminkit_demo/) 与 [`demo/quickapp-demo/`](../demo/quickapp-demo/)）承载。
- **严禁跨固件猜测地址**：每个目标固件拥有独立且经过 SHA-256 钉死的适配器（`targets/<target_id>/adapter.c`）；未实现的能力域默认 fail-closed 返回 `LUMINKIT_ERR_NOT_IMPLEMENTED` 或 `LUMINKIT_ERR_UNSUPPORTED`。

---

## 2. 分层架构

```text
+-----------------------------------------------------------------------------+
|                                  调用方 (Consumers)                          |
|  +----------------------------------+  +---------------------------------+  |
|  | 其他 Canopus 模块 (C / Rust)      |  | Vela 快应用 (JS)                 |  |
|  | luminkit_abi.h + luminkit_client |  | $app_require$("@app-module/     |  |
|  | (ctx->bus 发现 + vtable 直调)     |  | luminkit") 或 JSON 信箱 SDK       |  |
|  +----------------+-----------------+  +----------------+----------------+  |
+-------------------|-------------------------------------|-------------------+
                    | ctx->bus                            | ADR-CAN-014 /
                    | luminkit/discover, ready, cmd       | JSON 信箱轮询
                    v                                     v
+-----------------------------------------------------------------------------+
|                       LuminKit 模块 (`luminkit`)                             |
|                                                                             |
|  +-----------------------+  +--------------------+  +--------------------+  |
|  | 总线桥接               |  | 快应用与信箱桥接    |  | Manager 配置页     |  |
|  | src/bus_bridge.c      |  | src/quickapp_      |  | src/manager_ui.c   |  |
|  |                       |  | bridge.c / ipc_    |  | (仅 Canopus 内部)  |  |
|  |                       |  | mailbox.c          |  |                    |  |
|  +-----------+-----------+  +---------+----------+  +---------+----------+  |
|              |                        |                       |             |
|              +------------+-----------+-----------------------+             |
|                           v                                                 |
|  +-----------------------------------------------------------------------+  |
|  | 可移植核心运行时 (`src/core.c`, `config.c`, `widget_layout.c`,        |  |
|  |                    `widget_draw.c`, `focus_backend.c`, `sched.c`)     |  |
|  | - Generation Guard（停用或重载后自动令旧消费者句柄失效）               |  |
|  | - 持久化能力总开关 (`ctx->kv`)                                         |  |
|  | - 有界槽位表: widgets[16] | notifs[16] | islands[8] | tiles[16]       |  |
|  |              sched[16] | widget_nodes[96] | draw_cmds[96]             |  |
|  | - 事务性提交与后端失败回滚                                            |  |
|  | - 二进制状态回执（`LMK1` 40 字节，`descriptor.query`）                  |  |
|  +-----------------------------------+-----------------------------------+  |
|                                      | struct luminkit_target_ops           |
|                                      v                                      |
|  +-----------------------------------------------------------------------+  |
|  | 精确目标固件适配层 (`targets/<target_id>/adapter.c`)                   |  |
|  | - xiaomi-band-10-pro-3.101.043 (p67) · xiaomi-band-11-4.100.211 (q66) |  |
|  | - xiaomi-band-11-4.100.230 (q66ys)   · xiaomi-band-10-3.1.33 / 3.1.28 |  |
|  | - xiaomi-band-9-pro-3.1.190 (n67)                                     |  |
|  +-----------------------------------+-----------------------------------+  |
+--------------------------------------|--------------------------------------+
                                       v
                        Canopus Supervisor 服务 &
                        精确目标 Vela 固件原生钩子
```

---

## 3. 线程与总线重入模型

1. **串行模块 / UI 所有者任务**：
   - 所有 `luminkit_service_v1` 调用、`ctx->bus` 回调、`ctx->kv` 读写、JSON 信箱定时探测以及 Canopus Manager 配置页回调，均在 Canopus 串行的模块/UI 所有者任务中执行。
2. **Canopus 总线重入约束**：
   - Canopus `svc_bus_publish` 禁止在总线回调内部递归调用 `publish()` 或 `subscribe()`（否则返回 `CANOPUS_SVC_ERR_BUSY`）。
   - LuminKit 在设计上规避了递归发布：
     - `luminkit/discover` 直接写入 `req->reply`，不触发新的 publish。
     - `luminkit/cmd` 同步执行并将结果写入 `msg->reply`，不触发新的 publish。
     - `luminkit/ready` 载荷直接携带 `const struct luminkit_service_v1 *service` 与 `generation`，调用方可在 `on_ready` 回调中直接绑定并调用 C 函数指针，无需再次发布总线消息。
3. **快应用 JS 任务隔离**：
   - 根据 ADR-CAN-014，快应用 Feature 回调在快应用各自的 JS 线程执行；修改任何固件 LVGL 对象或运行时状态时，均须经由 UI 线程定时器或投递队列串行化处理。

---

## 4. 生命周期与故障安全保障

- **生命周期类别**：`resident-after-activation`。满足 Canopus ADR-CAN-014（`ctx->quickapp->register_feature` 要求模块为常驻不可卸载状态）并保障调用方句柄长期有效。
- **代际守卫（Generation Guard）**：每次 `activate()` 与 `deactivate()` 都会递增 `generation`。调用方每次经 vtable 发起调用均需核对 `expected_gen`，过期句柄一律 fail-closed 返回 `LUMINKIT_ERR_STATE`。
- **目标身份校验**：`prepare()` 与 `activate()` 严格校验 `ctx->target_id` 与编译内嵌的目标 ID 是否一致；在 `p67` / `n67`（stock modlib）上，`CANOPUS_MODULE_ENTRY` 还会预先执行 `canopus_identity_guard()`。
- **事务性槽位提交**：底层适配器任意环节返回错误时，核心层立即回滚、绝不保留半初始化状态。
- **干跑验证标志（`*_FLAG_DRY_RUN`）**：各域均支持干跑模式用于纯内存校验与契约测试；带有干跑标记的槽位在注销或停用时不会误调原生固件释放钩子。
