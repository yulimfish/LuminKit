# 目标固件适配与原生注入开发指南 (`docs/target-adaptation.md`)

本指南面向负责扩展新机型/新固件支持或落地原生固件注入后端的模块开发者。

---

## 1. 当前已支持的目标固件

| 设备系列与型号 | Canopus Target ID | 固件版本 | 钉死 AP SHA-256（前缀） | 加载模型 |
|---|---|---|---|---|
| `p67` (Xiaomi Band 10 Pro) | `xiaomi-band-10-pro-3.101.043` | `CONBINE_LTALM078_T3.101.043_08041658` | `519307675665…` | Stock NuttX modlib + CMR1 |
| `q66` (Xiaomi Band 11 NFC/CN/TC) | `xiaomi-band-11-4.100.211` | `user-4.100.211-cn-202611301900` | `88b17bc5b6f7…` | Canopus 分段自定义 ELF32 |
| `q66` (Xiaomi Band 11 q66ys) | `xiaomi-band-11-4.100.230` | `user-4.100.230-cn-202612072300` | `44388c5afac1…` | Canopus 分段自定义 ELF32 |
| `o66` (Xiaomi Band 10) | `xiaomi-band-10-3.1.33` | `3.1.33` | `f8d5e314c629…` | Canopus 分段自定义 ELF32 |
| `o66` (Xiaomi Band 10) | `xiaomi-band-10-3.1.28` | `3.1.28` | `fb726472416e…` | Canopus 分段自定义 ELF32 |
| `n67` (Xiaomi Band 9 Pro) | `xiaomi-band-9-pro-3.1.190` | `3.1.190` | `3e264bc26743…` | Stock NuttX modlib + CMR1 |

---

## 2. 如何新增一个固件目标

1. **确认 Canopus 目标包就绪**：检查 `$CANOPUS_ROOT/targets/<target_id>/` 下已存在 `target.toml` 与 `generated/` 头文件。
2. **创建 `targets/<target_id>/adapter.c` 与 `targets/<target_id>/README.md`**：
   - 精确钉死 `$CANOPUS_ROOT/targets/<target_id>/target.toml` 中的 `target_id` 与 `firmware_sha256`。
   - 如实声明五大能力域（`widget`、`notify`、`island`、`tile`、`quickapp`）的 `enum luminkit_backend_state` 状态。
   - 普通通知接入标准基础桥接 `luminkit_target_baseline_notify_dispatch`，尚未实现的能力域一律绑定 `luminkit_stub_*` 以保证 fail-closed。
3. **注册目标编译宏与打包配置**：
   - 在 `scripts/canopus-cc.py` 的 `TARGET_FLAGS` 中添加 `<target_id>`。
   - 在 `src/target_adapter.c` 中补充 `#elif defined(LUMINKIT_TARGET_...)` 分支。
   - 在 `Canopus.toml` 与 `demo/luminkit_demo/Canopus.toml` 的 `[targets].include` 中加入 `<target_id>`。
   - 在 `scripts/build.sh` 中登记 `<target_id>` 对应的钉死 SHA-256 校验值。
4. **验证并记录**：
   - 执行 `CANOPUS_ROOT=/Volumes/Yulimfish/Projects/Canopus sh scripts/package.sh --with-demo`（宿主单测 + `-Werror` 交叉编译 + `canopus verify` + `canopus package verify`）。
   - 将对应 OTA 完整固件下载至外置盘 Mirage 固件库并运行 `scripts/test-mirage.py`。
   - 更新 `targets/<target_id>/README.md` 与 `HANDOFF.md`。

---

## 3. 落地原生固件注入后端规范

为目标固件实现四大能力域（`widget`、`notification`、`super_island`、`quick_tile`）或快应用桥接时，须遵守以下工程约束：

1. **严格遵循证据阶梯（见 `Agent.md`）**：
   - 在外置盘提取 `vela_ap.bin`，核对 SHA-256 与目标包一致；反汇编定位的所有固件符号、SRAM 锚点与结构体偏移必须逐一记录到 `targets/<target_id>/README.md`。
   - 所有固件函数指针优先使用 Canopus 目标包头文件（`canopus_target_config.h` / `canopus_band11_addresses.h`）；其余经实机验证的辅助函数地址需符合 `canopus verify` 的 ELF 静态校验规则（如 Focus 后端通过 `luminkit_focus_parse_hex` 解析已验证偏移）。
2. **在 `targets/<target_id>/adapter.c` 中仅替换已验证域的回调指针**：
   - 小组件：`widget_attach`、`widget_refresh`、`widget_detach`、`widget_canvas_sync` -> 将 `widget_backend` 升级为 `LUMINKIT_BACKEND_NATIVE`。
   - 富通知/撤回：`notify_dispatch`、`notify_revoke` -> 升级 `notify_backend`。
   - 超级岛：`island_attach`、`island_attach_ext`、`island_refresh`、`island_detach` -> 将 `island_backend` 升级为 `LUMINKIT_BACKEND_NATIVE`。
   - 快捷按钮：`tile_attach`、`tile_refresh`、`tile_state_sync`、`tile_detach`、`open_page` -> 将 `tile_backend` 升级为 `LUMINKIT_BACKEND_NATIVE`。
   - 快应用桥接：`quickapp_bind`（通过 `ctx->quickapp->register_feature` 绑定与目标固件一致的 ferry `FeatureDescription` 表） -> 升级 `quickapp_backend`。
3. **保持事务性回滚语义**：若固件层注入半途失败，必须清理已分配的 LVGL 对象或消息句柄并返回负 `LUMINKIT_ERR_*`，确保 `src/core.c` 不会提交残缺槽位。
4. **先经 Mirage 验证再合入**：扩展 `demo/luminkit_demo` 实测非 `DRY_RUN` 真实链路，并通过 `miragectl screenshot` 留存实拍截图与结构化日志。
