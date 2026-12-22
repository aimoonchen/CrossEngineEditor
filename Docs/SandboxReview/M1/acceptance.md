# 里程碑一验收报告

2026-12-22 · Windows x64 profile · `feature/sandbox-parity` · 从 `dde462c` 续做 · 产品和测试截至 `cf7b88c`

**A7 未通过，B4 未通过。** 本轮修正了系统剪贴板验证、浮窗恢复、首启外框与选择器尺寸、原生属性显示和材质保存。系统输入已覆盖 Luban 和 Godot 两条编辑链路。仍缺人工键鼠复核、跨屏拖靠、运行中物理断屏和部分视觉一致性证据。按用户要求将后续双屏测试留至下次会话。未建立里程碑标签，未推送。

## 验收依据

| 验收项 | 结果与证据 |
| --- | --- |
| A7 宿主、路径、部署 | 两套 profile 均已配置和构建，CTest、依赖和只读搬迁结果见下表。只读搬迁覆盖两套部署中的 Null 宿主 |
| A7 原版对照 | [成对截图与差异](comparison.md)。官方 26.05 / Qt 5.15.1 对照 CEE Qt 6.11.1。三档首启物理外框均为 3840 × 2088，归一化后左右栏、底栏、视口与菜单六项宽度对齐。混合屏首启同为 2538 × 1370。四档普通窗口、浮窗、选择器和材质图外框与官方一致。保留旧布局检查要求的面板比例，100% 最大化左栏和右栏仍比官方宽 156 和 218 个逻辑像素。重启状态、停靠按钮、工具分组、视口和材质工具仍有差异 |
| A7 资产、面板、动作 | 资产选择与取消、过滤、双实例、动态工厂、损坏布局恢复、焦点与动作路由见 F8。沿用未改动的 [44 个动作](../actions-cee.csv) 核对，绑定 29 项、禁用 14 项、1 项只见于上游菜单。原始 URL 可读 174/291，首批 172/172，部署资源 452 项 |
| F3 剪贴板 | 通过非交互 Windows 窗口站的系统剪贴板正向测试。Ctrl+C、Ctrl+V、Ctrl+X、两次 Ctrl+Z 每次一条动作，节点数依次 3、4、3、4、3，恢复干净文档。编辑器进程退出后独立 Win32 读回自定义格式并逐字节核对。未写入交互窗口站的剪贴板。复制、粘贴及剪切按 Windows 消息驱动。初次及中途有锁屏记录时出现 OpenClipboard 错误 5。最终复测时会话已解锁，无权限变更。不能仅凭伴随状态断定全部错误的来源 |
| F3 与 B3 交互 | 在隔离桌面分别验证 Outliner 选行、F2 和局部文本撤销、菜单、工具栏、按键、视口拾取、平移、三类手柄、吸附与 Esc。先以 IDataObject 调用 Qt 窗口注册的 IDropTarget，另保留 Qt 合成投放。F3-input2 另用 SendInput 按住源行、移动到 Parent、释放，树收到 1 次拖入、6 次移动和 1 次投放。验证原生父键、选择和撤销重做。此路径未直接调用投放目标 |
| F6 恢复 | 先在双屏测试中以 Qt 指定倍率、程序移动、移除屏幕列表及 64 像素残留标题模拟越界，检查拾取和输入。两次真实单屏重启，其中 F8-single 复用本轮双屏布局的副本。Inspector 从 DELL P2715Q 2.00 的 (4599,256) 恢复至 S2719DGF 1.50 的 (1080,416)，400 × 530 外框全部可见。F6-dock1 另在单屏 DPR 2.00 上用系统鼠标拖出 Inspector，再通过原生标题栏拖回 Outliner 并确认分组，4.35 秒回切。尚缺系统级跨屏拖靠、实际系统混合缩放和运行中物理拔屏 |
| B1、B2 Luban | 窗口消息和系统输入分别在 Parent 下连建两层，F2 改名、Disabled、Translate 三轴分别设为 3、-4、5，通过 Outliner 换父，再 Ctrl+D、Delete。共 10 步逐次比对历史和原生快照，第 7 步为保存点。取消关闭两次，Ctrl+S 失败后解锁重试，独立编辑器重开，再由 LubanRuntimeTests 只读核对原件和恢复副本各 5 个节点的键、顺序、父级、名称、禁用和局部变换。保留 7 步直接调用测试 |
| 失败保护 | 短写、提交中断、锁定目标、丢失镜像、回放和回滚同时失败。核对原件、恢复副本、选择、历史、脏状态和重试。未填盘或断电 |
| B4 Godot 材质 | 窗口消息和系统输入分别通过工具栏和 Qt 文件对话框新建 StandardMaterial3D，输入 Metallic 0.75，关闭并取消、撤销、重做、锁定保存失败、重试、关闭、独立编辑器进程用 Open 重读。锁定时保留 61 字节原件、历史和脏状态。两次预览一致。Windows 系统原生文件对话框未验 |
| B4 综合 | A7 为前置条件，界面与实机全流程仍有未验项，维持未通过 |

**输入层级**　普通测试使用直接调用和 Qt 合成事件。`sandbox_windows_*` 及剪贴板长链在隔离桌面定向派发 Windows 消息，经过 qwindows。另行启用的 SystemInput.py 通过 Windows SendInput 发送系统级鼠标和按键，校验独立桌面、测试进程、前台及物理像素坐标，与常规 CTest 分开统计。部分焦点激活、菜单弹出、关闭请求、目录选择、视角、故障与场景布置由测试设置，错误提示由测试应答。没有用系统输入向用户剪贴板发送剪切粘贴快捷键。没有取得人工物理键鼠证据。

**独立桌面复验**　本次获准每批最长 45 秒。脚本有独立看护进程，35 秒截止输入，独立看护在 39 秒时检查并回切仍处于测试桌面的会话。F3-input2 的 Luban 批次 16.17 秒，编辑及重开 668、108 帧。F4-input4 的 Godot 两批分别 6.73、2.29 秒，163、111 帧。均已回到 Default。Luban 原件与恢复副本摘要均以 `42DDC7478061` 开头，Godot 重开前后材质和预览分别一致。详见 F4-system-digests.txt。原生消息、系统输入与人工操作分开验收。首轮窗口查找失败、重开前会话断开和光标未精确到达的尝试均保留在 F3-input1、F4-input1 至 F4-input3，未计为成功。

## F8 回归

| 构建 | 实际通过 | 跳过 | 失败 | 依赖检查 | 只读搬迁 |
| --- | ---: | ---: | ---: | --- | --- |
| sandbox-null | 13/13 | 0 | 0 | 通过 | 通过 |
| sandbox-native | 19/19 | 0 | 0 | 通过 | 通过 |

Windows 消息用例的 Luban 原件和唯一恢复副本 SHA256 都以 `9171C90E427F` 开头，完整值相等。Godot 文件为 `StandardMaterial3D`，含 `metallic = 0.75`。重开前后文件 SHA256 一致，前缀为 `541EDA50EEBA`，两张 512 × 512 预览 SHA256 均以 `138497E75408` 开头，完整值相等。见原生 F8-digests.txt 和 F8-digest-ui.log。

## 后端能力清单

| 后端 | 验证与限制 |
| --- | --- |
| Null | 独立宿主、Prefab、通用材质、拒绝无效修改 |
| Luban | 受支持的 .lbp 子集、持久键、历史、保存、重开、旧版升级及失败保护。拒绝不支持的缩放和未知组件。SDK 快照 cd2ed21 与 I:/luban 的 7a0562f 不同 |
| Godot | 4.8.dev 临时工程、场景镜像、StandardMaterial3D .tres。纹理、嵌套实例、UID 及场景写回留给里程碑二 |
| Filament | 带空格路径的 Box GLB 加载及资源准备。未覆盖多场景、动画、外部 URI 或复杂写回 |
| rbfx、独立 Diligent | 当前配置关闭。未验 rbfx 完整链接、VFS 和 XML 往返 |
| o3de | 未实现的参数以退出码 2 拒绝。官方 Editor 只用于比对 |

Luban、Godot、Filament 冒烟分别为 28、86、556 帧，三个实际会话均启动、关闭各一次，协议违规数均为 0。会话负例日志的七次违规及无效场景的拒绝为预期。源控、Asset Processor、Track View 等缺少服务的功能按[主文档第 5 节](../../../cee_independent.md)后置。

- **性能与限制**　复用已通过的 B1 [三档实测](../../../cee_independent.md#63-新增断言与人工对照)。万节点变换撤销和重做由优化前 41.61 和 45.26 秒降至 12.647 和 13.082 毫秒。十万节点首次镜像 7.808 秒，撤销、重做 166.590 和 165.729 毫秒，完整重建 36.995 秒。100 次编辑私有内存增量依次为 15,945,728、100,741,120、881,872,896 字节。测量使用临时样本和单次计时。十万节点历史内存和结构重建仍然昂贵，未限制历史长度。
- **缺服务后置**　游戏、模拟、音频、完整产品资产索引和预览、多视口、电影与脚本等服务。117 个未部署 URL 分属 TrackView 102、多视口 9、关卡选择及新建各 2、启动图 2。未逐一人工访测外链、系统文件选择器或旧插件 ABI。

## 复现与证据

在本机 VS 18 x64 开发者 PowerShell 中，从仓库根目录执行。两套构建树的本轮日志均在 `evidence/M1/round3/`。本轮通过环境变量强制要求系统剪贴板可用。测试仅在非交互窗口站内执行，要求剪贴板为空或为逐字节匹配的无主 CEE 测试数据。无法确认时拒绝运行。请勿绕过检查或清空用户剪贴板。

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
$sample = Get-Content build/sandbox-native/evidence/M1/round3/F8-samples.txt -First 1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/cee_smoke_luban.ps1 -Bin $bin -Documents -GodotProject "$sample/Godot" -FilamentScene "$sample/Box with spaces.glb"
```

- 两套 `F8-{config,build,ctest,last,noatom,portable}.log` 记录各项结果。出厂比例及剪贴板首次回归失败记录保留在 F8-before-width。加入系统输入驱动前的完整回归保留在 F8-before-driver。原生 `F8-engines.log`、`F8-{luban,godot,filament}.err` 和 F8-samples.txt 记录三后端冒烟与临时样本位置。F8-session.err 的 rbfx 名称来自协议负例。
- 原生 `F3-read.log`、`F3-read-editor.log` 和 `F3-reopened.log` 为本轮系统剪贴板正向实测。重新核对时保持 Windows 登录并解锁，保留上述两个剪贴板变量，执行 `ctest --test-dir build/sandbox-native -C profile -R '^sandbox_clipboard$' -V --no-tests=error`。须看到一次复制、一次粘贴、一次剪切和两次各自独立的撤销，以及 `Independent clipboard read after editor exit: exact CEE subtree`。检查原生构建的 `Code/Editor/Tests/sandbox_Clipboard.log`，每次 triggered 均为 1。无法打开窗口站或剪贴板时保留失败并检查会话，不接触交互剪贴板。
- `F8-win-sandbox_*.log`、`F8-digests.txt` 保存原生窗口消息与读回摘要。F8-mixed 记录高负载下 Inspector 尚未就绪的失败。修复后 F8-mixed-final 与 F8-mixed-recheck 两次均通过 3 组各 20 轮的程序化移动与输入检查，最后一次 1906、85 帧，协议无违规。运行 RunLuban.cmake 时设 QT_SCREEN_SCALE_FACTORS 为 `1;2`，CEE_WINDOWS_INPUT、CEE_MIXED_DPI、CEE_LUBAN_STRESS 均为 1。真实单屏重启见 F6-displays 和 F8-single。原版分发与模块信息保留于原生 evidence/M1/ 的 F1-process.txt、F1-official-layout.log。
- **限制与警告**　Windows 标题栏使用 Qt 6.11.1 私有平台接口，升级 Qt 时应重测四档。部分链接缺 sqlite3.pdb，隔离桌面 Godot 报 Windows 公用控件初始化警告，部分日志有字体回退和线程优先级警告。原版设置在项目脚本启动后才重定向，原版材质工具曾两次普通关闭异常。详情见[对照记录](comparison.md)。

### 系统输入复现

仅在已获许可且可以暂停键鼠操作时使用，测试期间不要切换远程会话或移动鼠标。需要 Windows、Python 3 和 psutil。脚本使用现有 profile 工具、新建可丢弃目录，自动核对测试窗口和回切。任何目标不匹配均保留失败，不要关闭安全检查。

```powershell
$build = 'build/sandbox-native'
$driver = 'Code/Editor/Tests/SystemInput.py'
$output = "$build/evidence/M1/round3/Repeat"
python $driver --build $build --stage Luban --output $output --switch-desktop
python $driver --build $build --stage Godot --output $output --switch-desktop
python $driver --build $build --stage Dock --output $output --switch-desktop
# 下次会话待办。以下两项本轮未执行，需要两台显示器，进程内倍率分别为 1、2。
python $driver --build $build --stage Dock --mixed --output $output --switch-desktop
python $driver --build $build --stage Luban --mixed --output $output --switch-desktop
```

以各运行目录的 run.log、sandbox_*.log、截图及进程返回值判定。每次编辑和工具命令计数均应为 1，投放只发生一次，后端无会话违规。遇到会话断开、屏幕不够或输入被拒时停止该项。

### 下次会话的双屏待办

本次按用户要求暂缓后续双屏测试。上方两个 `--mixed` 命令留待下次，运行前需确认两个显示器均在线，记录 Windows 的实际倍率和设备布局。Dock 应先实测 Inspector 在副屏成为浮窗，再由原生标题栏拖回 Outliner 分组。Luban 的主窗口跨屏定位使用 Qt 几何接口，移除屏幕使用列表模拟，需另外在真实 Windows 混合缩放下手动完成跨屏拖动和断开。

独立的 A2 观察入口仅等待真实屏幕移除信号，不会改变显示设置。运行时将 Inspector 放在副屏，并在日志写入 `Waiting for real screen removal` 后等待 60 秒。此时由操作员在保留主屏的前提下断开该屏，保留设备名称、事件和可见矩形。环境变量只用于这次运行。

```powershell
$build = (Resolve-Path 'build/sandbox-native').Path
$tests = (Resolve-Path 'Code/Editor/Tests').Path
$out = New-Item -ItemType Directory "$build/evidence/M1/round3/Observe-$(New-Guid)"
Push-Location $out
try {
    $env:CEE_OBSERVE_REMOVAL = '1'
    $env:CEE_MIXED_DPI = '1'
    cmake "-DPROBE=$build/tests/profile/CeeDesktopTests.exe" "-DBIN=$build/bin/profile" -DSTAGE=A2 -P "$tests/RunDocuments.cmake"
} finally {
    Remove-Item Env:CEE_OBSERVE_REMOVAL,Env:CEE_MIXED_DPI -ErrorAction SilentlyContinue
    Pop-Location
}
```

在另一窗口查看观察目录内 sandbox_A2.log。目标显示器确实移除、主窗与浮窗均可达并且用例返回 0，方可记录观察项通过。观察用例在独立桌面运行，实机交互和断屏后再次拾取另按下节第 3 步完成。

## 仍需实机复核

为这台机器准备的初始样本在原生构建树 `evidence/M1/round3/Manual`，初始摘要见同级 Manual-initial.txt。Luban 生成后已用独立运行时只读核对，场景为 Scene → Parent → Node。执行下方命令时使用新的 PowerShell 会话，保持 Windows 解锁。请在专用测试账户的空白会话操作，剪贴板已有内容时不要在该会话做复制和剪切。下面命令只在工作区中创建新的测试副本。

```powershell
Set-Location G:/CrossEngineEditor
$build = (Resolve-Path build/sandbox-native).Path
$exe = "$build/bin/profile/CrossEngineEditor.exe"
$round = "$build/evidence/M1/round3"
$run = (New-Item -ItemType Directory "$round/Review-$(New-Guid)").FullName
Copy-Item -LiteralPath "$round/Manual/Luban","$round/Manual/Godot" -Destination $run -Recurse
$env:CEE_USER_ROOT = "$run/Luban-user"
& $exe --engine=luban "--project=$run/Luban" --scene=scene.lbp
```

1. 在 Outliner 选中 Node，F2 后输入文字、Ctrl+Z 和 Esc。只撤销文本，父子关系和场景脏标记不变。选中 Parent，在树中新建两个层级，拖最内层到 Parent 的行内释放。检查只移动该节点，一次撤销回到原父级与顺序，一次重做换父，选择不丢失。再试拖入自己的子树，应拒绝且不增加历史。
2. 在独占测试会话的空剪贴板上选中原有 Node 叶节点，用 Ctrl+C、Ctrl+V、Ctrl+X 和两次 Ctrl+Z。检查复制不改树，粘贴只增加一个副本，剪切移除选中的副本，两次撤销依次恢复副本和初始树。用菜单和工具栏各复测一次历史命令。依次切换搜索框、属性框、Outliner 与视口焦点。对每个已提交的平移、旋转、缩放或吸附拖动只需一次撤销，拖动时 Esc 不新增历史。
3. **下次会话**　使用 Windows 缩放不同的两台显示器，分别记录设备名、缩放和工作区。把 Inspector 浮出、跨屏拖靠再浮出，主窗口也拖到副屏。检查焦点、四角和中心拾取、手柄跟随及拖动量。保存布局并重启。运行中断开副屏，确认浮窗可见、标题可抓、能重新停靠，复测相同拾取和快捷键。再在单屏重启，恢复副屏后反向测试。保留操作录像、前后布局和任何误差。
4. 重新复制初始样本，在新副本里选中 Parent，用 Edit → Create → Empty Node 连建两层。把孙节点改为 CEE child，勾选 Disabled，分别输入 Translate 的 3、-4、5，取消关闭后，在下述文件锁测试中确认失败保护再重试保存。拖至 Parent 行换父、Ctrl+D、Delete，逐步撤销到原树再重做，重做第 7 步应回到保存点并清除脏标记。重做第 10 步后撤销 3 次，退回保存点退出，用同一命令重开核对父子、顺序、属性和变换。
5. 关闭场景进程后运行下方两行。打开 Material Inspector，新建 standard.tres，将 Metallic 改为 0.75，取消关闭、撤销、重做，按下述方法验证保存失败，再重试保存和关闭。重启该命令，通过 Open 选择文件，检查预览、数值和干净状态。保留两次预览、原生文件和命令次数记录。

```powershell
$env:CEE_USER_ROOT = "$run/Godot-user"
& $exe --engine=godot "--project=$run/Godot"
```

**实机保存失败检查**　在另一个 PowerShell 中只针对刚才生成的测试副本操作。将下方路径替换为实际的 scene.lbp 或已创建的 standard.tres。先保持编辑器打开、文档有未保存的修改。

```powershell
$file = (Resolve-Path -LiteralPath '测试副本的完整文件路径').Path
$before = (Get-FileHash -LiteralPath $file).Hash
$lock = [IO.File]::Open($file, 'Open', 'Read', 'Read')
try {
    Read-Host '在编辑器点保存并确认失败提示后按 Enter'
    if ((Get-FileHash -LiteralPath $file).Hash -ne $before) { throw '原件发生了变化' }
} finally {
    $lock.Dispose()
}
```

锁定时保存须失败，原文件字节不变，脏标记、选区和历史可用。释放锁后重试保存须成功、脏标记清除。原件应在新进程中读到刚保存的值。短写与提交中断用现有受控测试，不需要填盘或强制断电。
