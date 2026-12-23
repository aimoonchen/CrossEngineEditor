# 里程碑一验收报告

2026-12-23 · Windows x64 · feature/sandbox-parity · 续做起点 247c160

**A7 和 B4 未通过。** 四档首启宽度、双屏系统输入、Luban 和 Godot 编辑往返均有通过记录。Luban 人工第三份测试副本的持久化节点数从 3 降为 2。新版本可区分有效换父、无效拖放与删除后撤销，缺少当次触发命令的证据，无法把这次节点缺失判为已修复。未建里程碑标签，未推送。

## 验收依据

| 验收项 | 结果与证据 |
| --- | --- |
| A7 宿主、路径、部署 | 两套 profile 均已配置和构建，CTest、依赖和只读搬迁结果见下表。只读搬迁覆盖两套部署中的 Null 宿主 |
| A7 原版对照 | 见[四档成对截图与差异](comparison.md)。官方 O3DE 26.05、Qt 5.15.1 与 CEE Qt 6.11.1。100%、150%、200%、混合档首启左右栏均符合用户确认的官方宽度。普通窗口另查比例。浮窗目标尺寸和重启后的可达性通过。保留 ADS、工作区、工具分组、字形与独立材质工具差异。 |
| A7 资产、面板、动作 | 资产选择与取消、过滤、双实例、动态工厂、损坏布局恢复、焦点与动作路由见 F8。沿用未改动的 [44 个动作](../actions-cee.csv) 核对，绑定 29 项、禁用 14 项、1 项只见于上游菜单。原始 URL 可读 174/291，首批 172/172，部署资源 452 项 |
| F3 剪贴板 | 通过非交互 Windows 窗口站的系统剪贴板正向测试。Ctrl+C、Ctrl+V、Ctrl+X、两次 Ctrl+Z 每次一条动作，节点数依次 3、4、3、4、3，恢复干净文档。编辑器进程退出后独立 Win32 读回自定义格式并逐字节核对。未写入交互窗口站的剪贴板。复制、粘贴及剪切按 Windows 消息驱动。初次及中途有锁屏记录时出现 OpenClipboard 错误 5。最终复测时会话已解锁，无权限变更。不能仅凭伴随状态断定全部错误的来源 |
| F3 与 B3 交互 | 在隔离桌面分别验证 Outliner 选行、F2 和局部文本撤销、菜单、工具栏、按键、视口拾取、平移、三类手柄、吸附与 Esc。先以 IDataObject 调用 Qt 窗口注册的 IDropTarget，另保留 Qt 合成投放。上轮 round3/F3-input2 另用 SendInput 按住源行、移动到 Parent、释放，树收到 1 次拖入、6 次移动和 1 次投放。验证原生父键、选择和撤销重做。此路径未直接调用投放目标 |
| F6 恢复 | LG 3840 × 2160 位于 (0,0)，Windows 144 DPI。Dell P2715Q 同分辨率位于 (3840,8)，192 DPI。单独用系统 150% / 200% 和 Qt 1;2 做 SendInput 复验。Inspector 从 LG 拖出到 Dell，经浮窗原生标题栏拖回 LG 并与 Outliner 成组。主窗跨屏往返，视口中心和四角每轮共 15 点坐标逐像素一致，每点一次按下且有焦点。另用屏幕列表缺失、只剩 64 像素标题模拟恢复。用户已取消断电及物理断屏验收，未执行。 |
| B1、B2 Luban | 窗口消息和系统输入分别在 Parent 下连建两层，F2 改名、Disabled、Translate 三轴分别设为 3、-4、5，通过 Outliner 换父，再 Ctrl+D、Delete。共 10 步逐次比对历史和原生快照，第 7 步为保存点。取消关闭两次，Ctrl+S 失败后解锁重试，独立编辑器重开，再由 LubanRuntimeTests 只读核对原件和恢复副本各 5 个节点的键、顺序、父级、名称、禁用和局部变换。保留 7 步直接调用测试 |
| 失败保护 | 短写、提交中断、锁定目标、丢失镜像、回放和回滚同时失败。核对原件、恢复副本、选择、历史、脏状态和重试。未填盘或断电 |
| B4 Godot 材质 | 窗口消息和系统输入分别通过工具栏和 Qt 文件对话框新建 StandardMaterial3D，输入 Metallic 0.75，关闭并取消、撤销、重做、锁定保存失败、重试、关闭、独立编辑器进程用 Open 重读。锁定时保留 61 字节原件、历史和脏状态。两次预览一致。Windows 系统原生文件对话框未验 |
| B4 综合 | 通用编辑链和 Godot 材质往返已验证。Luban 实际样本仍有下述未归因异常，A7 暂未签收，因此不签收 B4。 |

**输入层级**　普通测试使用直接调用和 Qt 合成事件。`sandbox_windows_*` 及剪贴板长链在隔离桌面定向派发 Windows 消息，经过 qwindows。另行启用的 SystemInput.py 通过 Windows SendInput 发送系统级鼠标和按键，校验独立桌面、测试进程、前台及物理像素坐标，与常规 CTest 分开统计。部分焦点激活、菜单弹出、关闭请求、目录选择、视角、故障与场景布置由测试设置，错误提示由测试应答。没有用系统输入向用户剪贴板发送剪切粘贴快捷键。人工物理操作只记录本轮的 Luban 副本和用户反馈。

**独立桌面复验**　SystemInput.py 仅对目标进程注入，单批 35 秒截止，独立看护在 39 秒检查回切。F6-after-ui、F4-luban-b、F4-godot-c 对应本轮界面修改后的通过记录。此前证据分别保存在 round3/F3-input2、F4-input4，未把失败尝试计为成功。

## 真实输入与人工副本

| 场景 | 证据与判定 |
| --- | --- |
| 有效换父 | round4/F3-rejected-b 复用 round3/Manual/Luban 同一份初始场景。F2、全选、Delete、文本撤销和 Esc 后改名。SendInput 拖 Manual 到 Scene，收到一次投放。无需切换焦点，Ctrl+Z 实际撤销 Reparent，原键、名称、父级、选择、可见行、场景快照均正确。工具栏 Redo、Edit 菜单 Undo 分别触发一次。 |
| 无效拖放 | Parent 拖至自己的子节点，树收到一次进入、六次移动、零次投放。保存点、选择和重做分支未变。Ctrl+Z 撤销上一次 Rename，Manual 恢复为 Node，仍是原键和三个节点。重做恢复 Manual。 |
| 显式删除 | Delete 后保存的两节点文件 F06C2D3F… 和人工缺节点副本相同。保存后再 Ctrl+Z 撤销 Delete，重存后与三节点副本 07A5B4C9… 完全相同。进程退出后用 LubanRuntimeTests --verify 验证。 |
| 人工物理操作 | 用户仅复核 Luban。第一份副本保留三节点，第二次由用户作废，第三份只剩 Scene 和 Parent。人工异常未通过。证据在 Manual3/state.png、editor.err、node-missing.lbp、observed.txt。另存至 Manual3/restored/scene.lbp 的三节点文件来自第一份副本，未修改失败样本。相同的文件结果不能证明当时按过 Delete 或执行过剪切。 |
| 保护与复查 | 文本编辑期间禁用场景删除和剪切，状态栏与工具提示显示真实撤销目标，日志区分删除、剪切及回放。重现时对照日志中的命令、投放次数和持久键。F3-rejected 的首轮拖动被识别成双击，未发生拖入。修正系统双击间隔后才计入通过。 |
| 最终系统复验 | F6-after-ui 拖出和拖回成功。F4-luban 首击未选中 Parent，F4-godot 光标偏移，F4-godot-b 检测到按键或鼠标未释放，全部保留为失败。记录桌面切换窗口几何并增加点击前后坐标校验后，F4-luban-b 与 F4-godot-c 分别在两个进程完成。Luban 2131、91 帧，Godot 156、112 帧。F4-system-digests.txt 中场景与恢复副本均为 F283433C94F0…，Godot 材质与预览哈希分别与下面 F8 的同类产物一致。 |

## F8 回归

| 构建 | 实际通过 | 跳过 | 失败 | 依赖检查 | 只读搬迁 |
| --- | ---: | ---: | ---: | --- | --- |
| sandbox-null | 13/13 | 0 | 0 | 通过 | 通过 |
| sandbox-native | 19/19 | 0 | 0 | 通过 | 通过 |

回归使用 324e8cb 的完整产物。两套 CTest 均零失败、零跳过。原生部署的首次只读搬迁在 A3 等待完成标记时达到探针时限，日志未出现完成标记，保留 F8-portable-first.log 和 F8-portable-first-A3.log。以同一构建、原超时和原断言重新完整运行 Scripts/cee_smoke_portable.ps1，两个部署最终均通过。只读搬迁只覆盖 Null 宿主。

F8-last.log 记录编辑器退出后独立读回匹配的 CEE 子树。Windows 消息用例的 Luban 原件和唯一恢复副本 SHA256 都为 CA63C359D1925C6FD379DF6C39CF3BFD170766F971FCFA5F6D7F48C1401D12C3。Godot 文件为 StandardMaterial3D，含 metallic = 0.75，重开前后哈希为 541EDA50EEBA…，两张 512 × 512 原生预览均为 138497E75408…。首次汇总脚本仍按旧用户目录查找 Godot 文件，已按 RunGodot.cmake 的项目 ID 重算并比对，见 F8-digests.txt、F8-digest-ui.log。

## 后端能力清单

| 后端 | 验证与限制 |
| --- | --- |
| Null | 独立宿主、Prefab、通用材质、拒绝无效修改 |
| Luban | 受支持的 .lbp 子集、持久键、历史、保存、重开、旧版升级及失败保护。拒绝不支持的缩放和未知组件。SDK 快照 cd2ed21 与 I:/luban 的 7a0562f 不同 |
| Godot | 4.8.dev 临时工程、场景镜像、StandardMaterial3D .tres。纹理、嵌套实例、UID 及场景写回留给里程碑二 |
| Filament | 带空格路径的 Box GLB 加载及资源准备。未覆盖多场景、动画、外部 URI 或复杂写回 |
| rbfx、独立 Diligent | 当前配置关闭。未验 rbfx 完整链接、VFS 和 XML 往返 |
| o3de | 未实现的参数以退出码 2 拒绝。官方 Editor 只用于比对 |

Luban、Godot、Filament 冒烟分别为 45、59、511 帧，三个实际会话均启动、关闭各一次，协议违规数均为 0。会话负例日志的七次违规及无效场景的拒绝为预期。源控、Asset Processor、Track View 等缺少服务的功能按[主文档第 5 节](../../../cee_independent.md)后置。

- **性能与限制**　复用已通过的 B1 [三档实测](../../../cee_independent.md#63-新增断言与人工对照)。万节点变换撤销和重做由优化前 41.61 和 45.26 秒降至 12.647 和 13.082 毫秒。十万节点首次镜像 7.808 秒，撤销、重做 166.590 和 165.729 毫秒，完整重建 36.995 秒。100 次编辑私有内存增量依次为 15,945,728、100,741,120、881,872,896 字节。测量使用临时样本和单次计时。十万节点历史内存和结构重建仍然昂贵，未限制历史长度。
- **缺服务后置**　游戏、模拟、音频、完整产品资产索引和预览、多视口、电影与脚本等服务。117 个未部署 URL 分属 TrackView 102、多视口 9、关卡选择及新建各 2、启动图 2。未逐一人工访测外链、系统文件选择器或旧插件 ABI。

## 复现与证据

在本机 VS 18 x64 开发者 PowerShell 中，从仓库根目录执行。两套构建树的本轮日志均在 `evidence/M1/round4/`。本轮通过环境变量强制要求系统剪贴板可用。系统剪贴板专项测试仅在非交互窗口站内执行，要求剪贴板为空或为逐字节匹配的无主 CEE 测试数据。无法确认时拒绝运行。请勿绕过检查或清空用户剪贴板。

```powershell
Set-Location G:/CrossEngineEditor
cmake --list-presets=all
python -c "import jinja2"
$env:CL = '/MP6'
$env:CTEST_PARALLEL_LEVEL = '2'
$env:CEE_REQUIRE_CLIPBOARD = '1'
$env:CEE_REUSE_CLIPBOARD_FIXTURE = '1'
cmake --preset windows -B build/sandbox-null -DCEE_ENABLE_DOCUMENT_TESTS=ON
cmake --preset windows-native -B build/sandbox-native -DCEE_ENABLE_DOCUMENT_TESTS=ON
foreach ($tree in 'build/sandbox-null', 'build/sandbox-native') {
    cmake --build $tree --config profile --target CrossEngineEditor --parallel 1
    ctest --test-dir $tree -C profile --output-on-failure --no-tests=error
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/check_no_atom.ps1 -BuildDir $tree
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/cee_smoke_portable.ps1 -BuildDir $tree
}
$bin = (Resolve-Path build/sandbox-native/bin/profile).Path
$sample = Get-Content build/sandbox-native/evidence/M1/round4/F8-samples.txt -First 1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/cee_smoke_luban.ps1 -Bin $bin -Documents -GodotProject "$sample/Godot" -FilamentScene "$sample/Box with spaces.glb"
```

- F8-{config,build,ctest,last,noatom,portable}.log 分别记录两套构建与回归。原生 F8-engines.log、F8-{luban,godot,filament}.err、F8-samples.txt 收录额外冒烟。F8-digests.txt、F8-win-sandbox_*.log 记录重读结果。F8-last.log 必须出现编辑器退出后独立读回相同子树的标记。不能独占测试站时保留失败，不清空用户剪贴板。
- round4/displays-mixed.txt 和 F6-{dock-windows-h,picks-b,dock-qt,picks-qt} 为双屏证据。原生 round3 的单屏、剪贴板原始记录和 round2 的官方基准保留。Windows 标题栏使用 Qt 私有接口，升级后需复测。跨系统 DPI 程序移动过程中仍能看到 Windows 设置几何警告，以最终稳定后的客户区和实测坐标分别验收。

### 系统输入复现

在已解锁的交互会话里使用 SystemInput.py。脚本切至一次性测试桌面并自动返回，每次都创建新输出目录。默认不操作用户剪贴板。双屏命令需要真实的扩展显示器。--native-dpi 要求两个 Windows 系统缩放不同。--mixed 则使用 Qt 进程倍率 1;2。

```powershell
$build = (Resolve-Path build/sandbox-native).Path
$driver = 'Code/Editor/Tests/SystemInput.py'
$out = "$build/evidence/M1/recheck"
python $driver --build $build --output $out --stage Reparent --switch-desktop
python $driver --build $build --output $out --stage Godot --switch-desktop
foreach ($stage in 'Dock', 'Luban') {
    python $driver --build $build --output $out --stage $stage --native-dpi --switch-desktop
    python $driver --build $build --output $out --stage $stage --mixed --switch-desktop
}
```

复用此次相同的三个节点键时，在 Reparent 指令加 `--fixture build/sandbox-native/evidence/M1/round3/Manual/Luban`。驱动会复制到临时项目，原场景只读。人工物理操作的记载仅限用户报告和副本核验。Godot 未做人工物理操作。未进行屏幕断电、真实拔线、系统原生文件对话框、整盘耗尽或真实设备断电测试。
