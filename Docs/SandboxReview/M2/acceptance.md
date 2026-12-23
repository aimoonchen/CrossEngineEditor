# Luban 生产化验收

2026-12-23，Windows x64，`feature/sandbox-parity`。按 [主文档 5.2、6](../../../cee_independent.md) 验收，**M2-1 至 M2-5 通过**。范围为 Luban 默认启动、可保真编辑的场景子集及其保护和恢复。验收提交用 `git log -1 --oneline --grep="^M2-5"` 查询。

## 启动与版本

双击 `G:/CrossEngineEditor/build/m2-native/bin/profile/CrossEngineEditor.exe` 可打开 Luban 根场景。使用已有工程时，传入 `--project "工程目录" --scene scene.lbp`。无工程时不枚举工作目录。显式 `--engine` 或 `--backend` 优先。专用 Null 构建位于 `build/sandbox-null`。

| 项目 | 本轮实测 |
| --- | --- |
| 构建 | VS 18 x64、MSVC 14.52、Qt 6.11.1、profile。独立原生树开启 Luban，关闭独立 Diligent |
| SDK | Luban 0.1.0，`7a0562f38eaaab658f8a765866ca2c47bbbefb6c`。EnTT `85c6bba0`、DiligentCore `3a8e287e` 含同提交配套补丁，API 256021。Ninja Multi-Config，RelWithDebInfo |
| 产物 | EXE SHA256 `8E73507BE9EE630EA021AAA2DC0837E4016605098DAD18CE2B02F2FBDE1F3BA2`。运行时 DLL SHA256 `D8B48DFAC7CA93FEF9E7CACA461B128733AF5B0B801CA51AA4D6CACF18C4261A`，私有入口 `CreateCeeLubanV4`，须配套部署 |
| 默认启动 | 无参数、仅工程、仅场景、工程与场景分别 10、29、34、30 帧。镜像分别为 1、1、3、3 个节点。D3D12 首帧完成，每进程各一次启停、零违规 |
| 显式启动 | Luban 与兼容参数分别 43、48 帧。两种 Null 选择均无原生帧。重复、冲突、缺值、未知与不可用的引擎返回 2 |
| 故障启动 | 场景缺失时隐式和显式 Luban 均返回 2，1 次启动、1 次释放、0 帧。搬迁副本移除运行时后无参数返回 2，未开启原生会话，未发布其他后端 |

## 数据与可靠性

- 可写范围为 LBAP v2 的 `luban.scene` v1，含完整 Transform、可选名称、Disabled、层级、兄弟顺序和持久键。旧版无键场景在成功保存时升级。仅支持有限坐标、单位旋转和正统一缩放。未知组件、外部依赖、块数据、非法名称、损坏数据和无效键表拒绝打开及覆盖。
- 在上游目录 1,788 个 LBAP 产品中未找到场景类型。在 `samples/hellosteam` 真实工程副本中使用 SDK 生成的三节点场景，验证打开、父子创建、属性、改名、变换、排序、换父、复制、删除、分步撤销重做、保存、退出与重开。尝试用场景覆盖带引用的材质产品被拒，工程原有 90 个文件的 SHA256 全部保持一致。
- 覆盖关闭取消、受控短写、取消提交、只读与占用、重试、手动副本、重复自动保存和回放失败。三轮均由独立进程按键、父级、顺序、名称、禁用位和原生局部变换核对 5 个节点。混合缩放轮的原件、手动副本和恢复文件 SHA256 均为 `119771049BBC5BC86C8177061C4EEF7D15EF59F069735D85F4B377FDD267448D`。
- LG HDR 4K 与 DELL P2715Q，系统 150% 同倍率 20 轮，Qt 100%／200% 混合倍率 60 轮。保持未保存编辑跨屏浮动、最小化、重建表面和重新拾取，共 80 轮。分别 21、61 次视口初始化，编辑会话始终一次启停。输入分为 Qt 合成事件和 Windows 窗口消息。剪贴板使用非交互窗口站并在退出后独立读回。
- 1,000、10,000、100,000 节点均完成 100 次编辑。十万节点增长 878,075,904 字节，撤销 165 毫秒，重做 173 毫秒，完整镜像重建 56.77 秒。大场景结构编辑会出现长时间停顿。各档测量见主文档 6.3。

## 回归和证据

按主文档 6.1、6.2 配置，原生构建需要覆盖历史预设的三条 SDK 路径。以下日志均在对应构建树的 `evidence/M2/round1`。原生独立工程用例与压力测试的复现命令见 6.3。

| 检查 | 结果 | 日志 |
| --- | --- | --- |
| Null CTest | 13/13，123.09 秒 | `M2-null-all{,-last}.log` |
| 原生 CTest | 19/19，134.71 秒 | `M2-native-all{,-last}.log` |
| 依赖检查 | Null 8、原生 9 个 VS 工程通过 | `null-check_no_atom.log`、`M2-native-check_no_atom.log` |
| 只读搬迁 | 两套默认启动及 Null 资源、文档和动作通过，核对 AZ、Qt 与 Luban 模块位置 | `null-cee_smoke_portable.log`、`M2-native-cee_smoke_portable.log`，日志所指搬迁根的 `default.log`、`unavailable.log` |
| SDK 与启动 | 头、源、库和运行时核对，旧混用配置被拒 | `sdk-digests.txt`、`runtime-digests.txt`、`mismatch.log`、`M2-final-launch.log`、`cee-luban-4e7b8675…/*.err` |
| 往返和性能 | 真实工程副本、两种缩放与三档性能通过 | `M2-3-project`、`M2-4-stress`、`M2-4-mixed`、`roundtrip.log`、`M2-final-verify.log`、`M2-final-hashes.log`、`benchmark-*/{host,native}.log` |

```powershell
Set-Location G:/CrossEngineEditor
ctest --test-dir build/sandbox-null -C profile -j 2 --output-on-failure --no-tests=error
$env:CEE_REQUIRE_CLIPBOARD = '1'
$env:CEE_REUSE_CLIPBOARD_FIXTURE = '1'
ctest --test-dir build/m2-native -C profile -j 2 --output-on-failure --no-tests=error
foreach ($build in 'build/sandbox-null','build/m2-native') {
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/check_no_atom.ps1 -BuildDir $build
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/cee_smoke_portable.ps1 -BuildDir $build
}
# VS 18 x64 开发者 PowerShell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/cee_smoke_luban.ps1 -Bin build/m2-native/bin/profile -Documents
```

## 失败、跳过与边界

最终必验项零失败、零跳过。早期复现的默认 Null、SDK 混用、NVAPI 路径、SDL 链接、同父排序和名称截断均有复验。历史预编译库的精确提交无法证明，交付使用重建库。编译有 SQLite 调试符号缺失和 ADS 忽略返回值警告。

没有已确认需要用户补齐的 Luban 引擎接口。材质导入与物理射线 API 存在，当前 CEE 场景适配未接入材质创作、碰撞体或含引用组件的无损写回。保留这些操作限制。其他后端生产化及主文档 5.1 的服务后置。未验证上游自带的可编辑场景、实际满盘、硬件断电或本轮人工操作与 SendInput。物理断屏已取消。
