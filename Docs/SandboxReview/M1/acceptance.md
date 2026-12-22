# 里程碑一验收报告

2026-12-22 · `feature/sandbox-parity` · 产品及测试代码 `b19c81c`，本轮起点 `034ab4c` · Windows x64 profile

**A7 未通过，B4 未通过。** 归一化后的主窗面板尺寸已经对齐，Luban 场景和 Godot 材质分别通过编辑、保存和新进程重读。Windows 窗口消息覆盖了部分操作。独占系统剪贴板跳过，物理键鼠、真实系统拖放和完整视觉一致性缺少通过证据。未建立里程碑标签，未推送。

## 验收依据

| 验收项 | 结论 | 证据和范围 |
| --- | --- | --- |
| A7 宿主、路径与部署 | 通过 | Null 13/13。原生 19 项中 18 项通过、1 项跳过、0 项失败。两套 profile 配置、构建、依赖检查与只读搬迁均通过。搬迁验证范围为 Null 宿主 |
| A7 原版对照、资源与默认布局 | 部分通过 | [四档成对截图与尺寸](comparison.md)。官方 Qt 5.15.1 与 CEE Qt 6.11.1 在 1600 × 900 内容区的左右栏、底栏和视口宽度逐组一致。新增首启与重启配对，仍有最大化外框、字形、面板控件和选择器差异 |
| A7 资产、面板和动作 | 自动化通过 | 资产选择与取消、过滤、两窗口、通知、动态工厂、布局损坏恢复、快捷键焦点和文档路由。[44 个动作](../actions-cee.csv) 中绑定 29 个，禁用 14 个，1 个只见于上游菜单。原始 URL 可读 174/291，独立磁盘资源 452 项与上游及部署一致 |
| A7 与 B4 失败保护 | 本次故障场景通过 | 临时文件短写、提交取消、原件被锁、原生回放和回滚同时失败。核对原始字节、恢复副本、存活对象选择、历史与重试。未实施物理断电或填盘 |
| B1 和 B2 原生编辑 | Luban 样本通过 | 在临时副本中创建子节点与孙节点、改属性及局部变换、换父、复制、删除。七条命令逐步撤销重做，重做第 4 步回到保存点。两次取消关闭、失败后重试、新进程重开。独立运行时只读核对原件和恢复文件各 5 个节点的键、父子、顺序、名称、禁用和局部变换 |
| B3 和 B4 交互 | 部分通过 | 窗口消息验证 Outliner 选行与 F2 改名、菜单创建、Ctrl+S、Ctrl+D、Delete、工具栏历史、视口拾取、吸附、旋转、缩放、平移与 Esc。两屏各 20 轮重建，副屏宿主和原生表面 DPR 均为 2.00。缩放互换重启通过。Outliner 换父投放仍使用 Qt 事件，移除副屏使用模拟列表 |
| B4 原生材质 | Godot 样本通过 | 通过文档服务新建 StandardMaterial3D，通过窗口消息在属性框键入 metallic=0.75，点击关闭并取消、撤销、重做、保存、关闭，独立进程重开再关闭。创建与重开时的 512 × 512 预览 SHA256 一致，四档 UI 检查文件名和五个工具按钮可见，关闭后切回场景 |
| B4 综合判定 | 未通过 | A7 是前置条件。还缺实际输入全流程与剪贴板正向证据。未把跳过折算为通过 |

## 本轮复核

| 构建 | CTest 实际通过 | 跳过 | 失败 | 依赖与只读搬迁 |
| --- | ---: | ---: | ---: | --- |
| sandbox-null | 13 | 0 | 0 | 均通过 |
| sandbox-native | 18 | 1 | 0 | 均通过 |

原生套件的 sandbox_clipboard 命中跳过规则。上表按单项状态计数。F8 的 Windows 消息样本中，Luban 原件和唯一恢复文件的 SHA256 都以 `5457FF92128D` 开头，完整哈希相同。Godot 保存文件含 `metallic = 0.75`，预览的两个完整哈希相同，前缀为 `138497E75408`。Luban 原件和恢复文件分别用独立的 LubanRuntimeTests --verify 核对。

## 后端能力清单

| 后端 | 已验证 | 边界 |
| --- | --- | --- |
| Null | 独立宿主、Prefab 和通用材质文档，拒绝无效修改 | 无原生场景读回承诺 |
| Luban | 受支持的 .lbp 子集，持久键、历史、保存、重开、旧版升级、失败保护，冒烟 56 帧 | 拒绝不支持的缩放及未知组件。SDK 头快照 cd2ed21，本地源码 7a0562f38eaa，发布前需统一版本 |
| Godot | 4.8.dev，挂载临时工程、场景镜像、StandardMaterial3D 的 .tres 往返，冒烟 87 帧 | 纹理、复杂依赖、UID、嵌套实例与场景写回留给里程碑二 |
| Filament | 带空格路径的 Box GLB 加载及资源准备，冒烟 565 帧 | 无多场景、动画、外部 URI 或复杂 glTF 写回结论 |
| rbfx | 本轮配置关闭 | 未验完整链接、VFS、XML 读写 |
| Diligent 独立后端 | 本轮配置关闭 | 不从 Luban 的图形依赖推断该入口可用 |
| o3de | 未实现的参数以退出码 2 拒绝 | 官方 Editor 仅供对照，不作为宿主运行时 |

三个真实后端冒烟均启动、关闭各一次，violations=0。模板与场景使用副本。F8-session.err 为故意触发七个会话违规的 EngineSessionTests，rbfx 字样不代表运行了原生 rbfx。F8-badScene.err 为故意拒绝错误的 Luban 输入。未承担主样本的后端不影响本期判定。

## 失败、后置与尚未验证

- **未通过**　首启最大化外框比官方图高 11–12 个物理像素，菜单字体回退、停靠标题、视口工具、选择器尺寸和材质工具组织形式仍有差异。官方进程在项目脚本启动后才使用空布局设置。官方重启仅 200% 保留浮窗，CEE 四组均保留。上次官方材质工具普通关闭两次异常，官方自动化退出成功。
- **未验证**　人工键鼠全链、真实 OLE 拖放换父、跨屏拖靠和物理断屏。测试在隔离桌面定向派发 Windows 消息，未向系统注入全局输入。部分建子节点、属性变换和换父仍经编辑器接口或 Qt 合成事件。弹框由测试应答。
- **跳过**　系统剪切复制粘贴和对应单次命令数。默认非交互窗口站已被占用，创建命名站返回 5。另以 CEE_REUSE_CLIPBOARD_FIXTURE=1 仅允许复用完全匹配、无主的旧 CEE 测试数据，OpenClipboard 返回 5。未改写交互剪贴板。需要可独占剪贴板的专用 Windows 会话复测。已修正 Cut 的写入确认、Paste 状态刷新和 Inspector 对无关剪贴板的阻塞读取。
- **性能与限制**　详见[三档实测](../../../cee_independent.md#63-新增断言与人工对照)。万节点变换撤销和重做由上轮 41.61 和 45.26 秒降至 12.647 和 13.082 毫秒。十万节点首次镜像 7.808 秒，撤销、重做 166.590 和 165.729 毫秒，完整重建 36.995 秒。100 次编辑私有内存增量依次为 15,945,728、100,741,120、881,872,896 字节。测量使用临时样本和单次计时。十万节点历史内存和结构重建仍然昂贵，未限制历史长度。
- **缺服务后置**　游戏、模拟、音频、完整产品资产索引和预览、多视口、电影与脚本等服务。117 个未部署 URL 分属 TrackView 102、多视口 9、关卡选择及新建各 2、启动图 2。未逐一人工访测外链、系统文件选择器或旧插件 ABI。
- **运行警告**　隔离桌面的 Godot 日志出现 Windows 公用控件初始化警告，部分运行有 QThread 设置优先级失败信息。日志保留原文。材质框输入、按钮和重开用例的实际结果见上表，未签收原生系统对话框。

## 命令与证据

从 `G:/CrossEngineEditor` 运行，两套构建树的本轮日志在 `evidence/M1/round2/`。保留原有 0.2 基线。配置启用文档测试，未重建独立项目。

```powershell
cmake --preset windows -B build/sandbox-null -DCEE_ENABLE_DOCUMENT_TESTS=ON
cmake --preset windows-native -B build/sandbox-native -DCEE_ENABLE_DOCUMENT_TESTS=ON
foreach ($tree in 'build/sandbox-null', 'build/sandbox-native') {
    cmake --build $tree --config profile --target CrossEngineEditor --parallel 1
    ctest --test-dir $tree -C profile --output-on-failure --no-tests=error
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/check_no_atom.ps1 -BuildDir $tree
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/cee_smoke_portable.ps1 -BuildDir $tree
}
$bin = (Resolve-Path build/sandbox-native/bin/profile).Path
$sample = Get-Content build/sandbox-native/evidence/M1/round2/F8-samples.txt -First 1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/cee_smoke_luban.ps1 -Bin $bin -Documents -GodotProject "$sample/Godot" -FilamentScene "$sample/Box with spaces.glb"
```

- 两套构建的 F8-config.log、F8-build.log、F8-ctest.log、F8-last.log、F8-noatom.log 和 F8-portable.log 分别记录配置、编译、全量结果、用例明细、依赖与搬迁验证。两套搬迁测试均仅取 Null 宿主所需文件，在拒写副本中验证文档、资源、资产浏览、面板及动作。
- 原生 F8-engines.log 与 F8-{luban,godot,filament}.err 记录 VS 18 x64 冒烟，F8-samples.txt 指向本次 Godot、Filament 和 Luban 编辑副本。F8-mixed/run.log 及其同目录 sandbox_Luban*.log 为 QT_SCREEN_SCALE_FACTORS 设置为 1、2 且 CEE_MIXED_DPI=1 的 RunLuban.cmake 补测，本次另启用 CEE_WINDOWS_INPUT=1，两个会话分别 534、81 帧。
- 关键反例与复现条件按[主记录第 6.3 节](../../../cee_independent.md) 的任务号检索。原生 F4-digests.txt 和 F8-digests.txt 记录两轮文件路径与哈希。F8-win-sandbox_*.log 和 F8-last.log 包含窗口消息用例，F8-clipboard.log 为额外的非交互站复测。F4-native-test.log、F4-win-sandbox_*.log 与 F4-handles-mixed/ 保留窗口消息、混合屏、单次命令数和两屏各 20 轮的复测。F4-stress/ 为旧坐标失败样例。原版分发、模块路径及 Qt 版本见上级目录的 F1-process.txt 和 F1-official-layout.log。官方对照目录为 `I:/CEE-F1-Official-2605`，SDK、测试项目、安装包及构建缓存均未提交。
