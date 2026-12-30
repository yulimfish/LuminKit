# Mirage 模拟器测试指南 (`docs/mirage-testing.md`)

LuminKit 的全部目标验证均基于真实 **Mirage** 模拟器（`/Volumes/Yulimfish/Mirage`）完成。

> **本地环境硬性约定**：所有 Mirage 固件库、固件下载包、构建产物与测试日志均必须放在外置盘（`/Volumes/Yulimfish/...`）目录下，严禁写入 `~/Library/Application Support/Mirage` 或 `/tmp`。

---

## 1. 前置依赖（外置盘）

1. **Mirage 工具链（`miragectl` + `qemu-system-arm` + `AstroBoxBridge`）**：
   - `miragectl`：`/Volumes/Yulimfish/Mirage/Packages/MirageKit/.build/debug/miragectl`
   - `qemu-system-arm`：`/Volumes/Yulimfish/Mirage/External/qemu-miwear/build/qemu-system-arm`（支持 `p67`、`q66`、`o66`、`n67` 仿真）
   - AstroBox 冒烟桥接器（`MAB_SMOKE`）：`/Volumes/Yulimfish/tmp/luminkit-bridge/target/smoke`
2. **Canopus CLI**：
   ```sh
   cd /Volumes/Yulimfish/Projects/Canopus
   CARGO_TARGET_DIR=/Volumes/Yulimfish/Projects/Canopus/target cargo build -p canopus-cli
   ```
3. **Facetory 表盘打包工具（`FACETORY_PACKAGER`，`q66` Band 11 等机型必需）**：
   - `/Volumes/Yulimfish/tmp/facetory/rust/target/debug/examples/package_lua_watchface`

---

## 2. 在外置盘下载与导入固件

设置位于外置盘的独立 `MIRAGE_LIBRARY`：

```sh
export MIRAGE_LIBRARY=/Volumes/Yulimfish/tmp/luminkit-mirage-library
export MIRAGECTL=/Volumes/Yulimfish/Mirage/Packages/MirageKit/.build/debug/miragectl
mkdir -p "$MIRAGE_LIBRARY/Downloads"
```

从 `AstralSightStudios/MiWearFirmwareArchives` 下载完整 OTA 包并导入到外置盘固件库（支持 `gh release download` + `miragectl firmware import`）：

```sh
# p67 (Xiaomi Band 10 Pro 3.101.043)
gh release download firmware-miwear.watch.p67tc-v3.101.043-feeb89d7 \
  -R AstralSightStudios/MiWearFirmwareArchives \
  -p "miwear.watch.p67tc_v3.101.043_full_a4ce8564.bin" \
  -D "$MIRAGE_LIBRARY/Downloads"

# q66 (Xiaomi Band 11 NFC/CN/TC 4.100.211)
gh release download firmware-miwear.watch.q66nfc-v4.100.211-4ef26795 \
  -R AstralSightStudios/MiWearFirmwareArchives \
  -p "miwear.watch.q66nfc_v4.100.211_full_ccb3eabf.bin" \
  -D "$MIRAGE_LIBRARY/Downloads"

# q66ys (Xiaomi Band 11 4.100.230)
gh release download firmware-miwear.watch.q66ys-v4.100.230-2cf807df \
  -R AstralSightStudios/MiWearFirmwareArchives \
  -p "miwear.watch.q66ys_v4.100.230_full_8935222e.bin" \
  -D "$MIRAGE_LIBRARY/Downloads"

# o66 (Xiaomi Band 10 3.1.33 / 3.1.28) 与 n67 (Xiaomi Band 9 Pro 3.1.190) 同理下载后批量导入：
for f in "$MIRAGE_LIBRARY"/Downloads/*.bin; do
  MIRAGE_LIBRARY="$MIRAGE_LIBRARY" "$MIRAGECTL" firmware import "$f"
done
MIRAGE_LIBRARY="$MIRAGE_LIBRARY" "$MIRAGECTL" firmware list
```

---

## 3. 运行端到端 Mirage 实机模拟验证

首先编译、校验并打包 `luminkit` 与伴生 `luminkit_demo`：

```sh
CANOPUS_ROOT=/Volumes/Yulimfish/Projects/Canopus sh scripts/package.sh --with-demo
```

随后按目标与测试场景执行端到端脚本：

```sh
# 1. 模块加载顺序无关 & Canopus Manager 配置页走查
python3 -u scripts/test-mirage.py 043
python3 -u scripts/test-mirage.py 043 --reverse-order
python3 -u scripts/test-mirage.py 211 --reverse-order
python3 -u scripts/test-mirage.py 230 --ui-walk

# 2. 控制中心快捷按钮（注册/点击切换/编辑模式移除恢复/长按进页）
python3 -u scripts/test-mirage.py 043 --tile-walk
python3 -u scripts/test-mirage.py 211 --tile-walk
python3 -u scripts/test-mirage.py 230 --tile-walk

# 3. 小组件注入与自由画布交互 / 全量内置系统小组件复刻展示
python3 -u scripts/test-mirage.py 043 --widget-walk
python3 -u scripts/test-mirage.py 043 --showcase-walk
python3 -u scripts/test-mirage.py 211 --widget-walk
python3 -u scripts/test-mirage.py 211 --showcase-walk
python3 -u scripts/test-mirage.py 230 --widget-walk
```

每次测试都会创建临时隔离模拟器实例，启动对应完整固件与 Canopus Supervisor，安装并激活 `luminkit` 与 `luminkit_demo`，验证 `PASS 8/8`、UI 交互与屏幕像素/截图，并在外置盘 `/Volumes/Yulimfish/tmp/luminkit-emu/<target>-<timestamp>/` 留存日志、截图与 `run.json` 证据后清理临时设备。

---

## 4. 证据边界声明

Mirage 测试用于验证 ELF 加载、Supervisor 服务注册、模块间总线发现、ABI 调用契约、控制中心/表盘小组件/通知/Focus V2 LVGL 渲染与持久化行为。其结论严格属于**模拟器级别实测证据**；在真机实测前，所有物理硬件状态一律标注为 `NOT_PROBED`。
