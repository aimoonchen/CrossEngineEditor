# CrossEngineEditor 独立对抗审查与 Luban 接入

2026-12-15 · Windows x64 · 以 `G:/o3de` 的 `e56f924240` 工作树为基线。本文路径未标盘符时，`Source/` 指 `Gems/CrossEngineEditor/Code/Source/`。复核修订版。行号引用初审快照，修订后按类名和函数名定位。第 8 节区分早期复现与修订后的回归。

## 1. 裁决

**有条件保留 Strategy B 的独立宿主，完整编辑器验收仍不通过。** CEE 已复用 O3DE 的反射、工具服务和多种控件。当前仍有三类阻断项。部分后端写回可能遗漏内容或写错路径，撤销不能完整恢复原生对象，宿主与原版的面板和动作协议仍有缺口。`--engine=o3de` 也尚未实现。建议仅用可恢复的项目副本试用。

用户给出的目标高于 `Progress.md:14–18` 中“只做现代 EC/Prefab 工作流”的阶段范围。建议同时保留两条可量化的验收线。

1. **宿主完整性**。同一份资产在同一后端，用户能通过菜单、Outliner、快捷键、属性面板或视口完成同一个操作。选择、撤销、重开、删除、错误提示必须一致。控件、样式、工具布局和快捷键对照原版 Editor 建立差异清单。
2. **运行时唯一性**。进程启动确定一个后端，切换需重启。一个活动项目、一份权威场景、一个帧驱动者。允许同引擎的材质预览视图，不允许为了预览再起另一个引擎。编辑器自身保留 AzCore、AzFramework、AzToolsFramework、AzQtComponents 等必要基础设施。`--engine=o3de` 仍需真正的运行时适配器，不能把空壳 Prefab 或 Null 计作 O3DE。

`Plan.md` A0/A6 的引擎原生内容、统一编辑坐标和重启切换值得保留。C1 要从“所有情形排除 Atom”改成“宿主和非 O3DE 运行时禁止加载 Atom”。若未来 O3DE 需要 Atom，就把它限制在明确选中的 O3DE 适配器中。否则该选项和现有 C1 无法同时满足。O3DE 适配器绝不能再启动一套 ToolsApplication、Qt 消息泵或重复注册全局服务。

**宿主方案需要一次对照验证。** 先从 `Code/Editor/MainWindow.cpp::RegisterStdViewClasses` 的标准面板和 `NotifyRegisterViews` 扩展事件、`QtViewPaneManager.h` 的 OpenPane / SaveLayout / GetRegisteredPanes、`Core/EditorActionsHandler.cpp` 的菜单和动作逐项建表。动作内部可见 `GetIEditor()->GetDocument()`、`GetUndoManager()` 和 `GetGameEngine()`。在同一个 Outliner＋Inspector 工作流上，比较抽取原版服务并替换这些调用与继续补齐 ADS 宿主的成本。两条路线都要测插件注册、布局迁移、焦点与快捷键、撤销、视觉以及非 O3DE 进程的模块清单。在有这组证据前，不应把自行重写所有宿主行为定为既定方向。

### 证据与范围

独立检查了 Plan、Progress 及 filament/godot/rbfx/material 四份迁移文档中的目标、接口与验收主张，以源码、生成工程、实际产物和下文实验裁定。没有采用其他 AI 的评审结论。没有把“上游存在 API”计为 CEE 已接通，也没有用单一进程存活推断渲染正确。未涉及 Unreal 的接入，故不引用其实现作结论。

| 本机证据 | 实际状态 |
|---|---|
| O3DE | 源码基线 `e56f924240`，本机 CMake 4.4.2、VS 18、MSVC 19.52，配置 `profile` |
| Qt | `build/windows/CMakeCache.txt` 与 `bin/profile/Qt6Core.dll` 均为 **6.11.1**。未验证 6.12.1，不应声称新版本视觉与行为相同 |
| rbfx / Godot | `I:/rbfx` 的 `b1c13d4fd`，配置报告 dirty。`I:/godot` 的 `469659e061`，DLL 和头的实际 ABI 仍需配套验证 |
| Filament | 当前 `I:/filament` 为 `d42f15d6b`，与 9 月的本机库不匹配。构建恢复过程见第 8 节 |
| Luban | `I:/luban` 的 `cd2ed21`，`build/windows-ninja/lib/RelWithDebInfo`，只读消费。没有修改引擎仓库 |

## 2. 宿主复用到底到了哪一层

| 领域 | 可复核事实 | 结论与验收方式 |
|---|---|---|
| 应用与样式 | `Application/CrossEngineEditorApplication.cpp:96–116,165–236` 走 AzQtApplication、ToolsApplication、StyleManager、WindowDecorationWrapper。O3DE `Code/Framework/AzToolsFramework/AzToolsFramework/Application/ToolsApplication.cpp:198–207` 注册静态模块和必需组件 | 保留。禁用项目动态 Gem 和移除编辑器基础设施是两个独立动作。验证启动、关窗、二次启动、工作区恢复 |
| 主窗和插件扩展 | 对照 `Code/Editor/MainWindow.cpp:231–246,430–432,691` 的 QtViewPaneManager、标准面板注册，与 `Window/EditorMainWindow.cpp:199–419`、`ViewPaneRegistry`。CEE 采用 ADS，自行创建面板和菜单，`Code/CMakeLists.txt` 强制链接 ADS | 原版扩展点和布局协议未完整迁移。要列出上游标准面板清单、注册/关闭/持久化钩子及替代品。把原版布局导入和视觉一致性分别验收。`Plan.md` A2 提及的 FancyDocking 回退已经过时 |
| ActionManager / EditorRequests | `Window/CeeActionsHandler.cpp:174–202,443–465` 已有菜单和动作。`Application/CrossEngineEditorApplication.cpp:446–479` 的 BrowseForAssets 只显示面板，IsLevelDocumentOpen 总返回 true，CreateNewEntity 忽略 parentId | `Plan.md` A2 的“零注册”已过期。右键“在父节点下创建”应准确落在所选父节点，资产选择器应将实际选择回填给调用者。仅打开面板不达标 |
| Outliner / Inspector | `Application/EntityMirrorBridge.cpp:42–88` 走 EditorEntityContext，`Framework/EngineNodeComponent.cpp:50–60,208–212` 使用组件反射、Bounds、选择与绘制总线 | 真实复用。尚缺原生对象身份、父子变更、重命名和 undo 的一致性保证。用父子同名、两份同类型组件、固定 Inspector 和多选做回归 |
| 资源 | `Window/CeeAssetBrowserPanel.cpp:154–206` 复用 model、filter、search、tree，`226–281` 自建根和递归枚举，`301–347` 依据后缀分派 | 只能确认复用了浏览控件。扫描、导入、产品映射、依赖重载、缩略图、拾取回填、路径合法性仍需单独验收。`rbfx_migration.md` §2 的 100% 应限定到对应控件 |
| 视口 | `Viewport/EditorViewportWidget.cpp:217–243,336–378` 使用 QWindow 容器、统一相机与调试显示。`GenericDebugDisplay.cpp:83–93,749–759` 分深度批次，文本走 Qt 覆盖层。Gizmo、网格、相机和交互是自建部分 | 保留三个绘制原语。视觉对齐仍需同一场景的基准截图、拾取误差与操作录制。不能从使用 Qt 或实现线段就推出像素一致 |
| 子编辑器 | `MaterialEditor/Vendor/AtomToolsFramework` 是本地副本，实际采用 DynamicProperty、文档总线和 Inspector。`Scripts/check_no_atom.ps1` 的 vendor 检查是计数 | 当前可证实的是材质编辑器骨架。没有证据表明动画、粒子、地形、脚本、图编辑等原版工具均已移植。逐项记录宿主可复用部分、原生数据提供者、完成定义及无此能力时的 UI |

**视觉回归基线**。锁定 Qt 版本、字体、调色板、同分辨率和相同面板几何，对照原版 Editor 采集 100%、150%、200% DPI 下的主窗、菜单、树展开/多选、Inspector 编辑中/只读/错误、拖浮、停靠预览、工具提示与暗色标题栏。切屏后复测命中点、焦点、快捷键、缩放和布局恢复。单独标注 ADS 和自绘 Gizmo 的有意差异。未做这些对照前，保留“未验收”状态。

## 3. 最先要防住的失败

下列优先级按可破坏的内容和可恢复性排序。**已改**仅表示本次改动，验证范围另见第 8 节。其余为未修复的源码发现或明确标注的风险。

### P0-1 · 运行时隔离的原检查存在盲区（已改宿主）

基线 `main.cpp` 调用 `app.Start({}, {})`。`AZ::ComponentApplication::StartupParameters` 默认加载动态模块（`Code/Framework/AzCore/AzCore/Component/ComponentApplication.h:152–154`）。`ComponentApplication.cpp:1465–1477,1492–1578` 枚举激活的 Gem，按 AutoLoad 和 Modules 决定加载。原 `Code/CMakeLists.txt` 还请求 Tools 变体。实测原生成的 `build/windows/bin/profile/Registry/cmake_dependencies.crossengineeditor.setreg` 有 **40** 个 Modules 条目，包含 `Atom_RHI_DX12.Private.dll`、`Atom_RPI.Editor.dll`、`CommonFeaturesAtom.Editor.dll`、`LmbrCentral.Editor.dll`。同一构建目录内 `check_no_atom.ps1` 可以通过。清单证明存在加载路径，不能据此断言每个 DLL 已实际加载。

本次取消宿主请求整组 Tools Gem，保留目标设置特化。`main.cpp` 显式关闭项目动态模块自动加载，保留静态框架模块。代价是依赖原项目自动加载的工具 Gem 也不能直接出现。后续逐个登记需要的编辑器扩展，并审计其传递依赖。用生成注册表、最终导入表、运行期模块和实例创建计数四项联合验收。尤其 rbfx、Filament 是静态链接，单看 DLL 名无法证明进程中无其代码。

修订后 `BackendAPI/EngineSession.h` 在 Qt 主线程锁定启动选择。Luban 工厂、rbfx Context、Godot 实例和 Filament Engine 的入口均检查所属后端，首次启动后禁止再次启动。`OnIdle` 开始新帧，每个周期只接受一次受控的主帧调用。退出记录启动尝试、释放、帧入口及违规数。初始化失败也要清理。Null 和 Diligent 不创建这四种引擎实例。计数覆盖的是已接线入口，无法发现绕过它们直接创建的第三方对象，也不等于成功呈现次数。

### P0-2 · 原生场景路由与壳 Prefab 的破坏性重置（已加保护，仍有边界）

基线 New/Open/Recent 走 Prefab，Save 先调用原生 SaveScene，任何 false 都退回 Prefab，文件打不开时部分分支仍返回 true，序列化失败也可清脏。镜像 `nodeHandle` 是瞬时标识，`Framework/EngineNodeComponent.cpp:50–60` 却允许其进入反射归档。把这样一份 Prefab 当原生场景保存，让用户在“保存成功”后仍可能丢失改动。

`BackendAPI/IEntityMirror.h` 区分编辑器壳和原生场景。Null 与 Diligent 保留 Prefab，Luban 走原生 New/Open/Recent/Save，其余真实后端仍主要依赖启动参数选择原生场景。初审把 UI 没有清除 dirty 误判为加载失败时旧场景仍在。`Code/Framework/AzToolsFramework/AzToolsFramework/Entity/PrefabEditorEntityOwnershipService.cpp::LoadFromStream` 第一条语句就是 `Reset()`，早于读取和解析。`SaveToStream` 也先变更源路径再写文件。

修订后 `Application/PrefabLevelIO.h` 先完整读入、检查 JSON 形状、实体 ID 与嵌套实例来源、快照旧模板，使用独立路径预载以绕开同名缓存，拒绝带加载错误的模板。正式安装失败时尝试恢复旧模板、路径和模板 dirty，恢复也失败时明确报错。保存先序列化并用 `QSaveFile` 提交，再改路径与脏标记。所有权服务的 `Initialize` 已创建带有效模板 ID 的占位根，单看 ID 会误判首次启动。修订后首次运行 `CreateNewLevelPrefab` 并保存空模板，菜单新建复用该模板，避免把当前实例重新序列化为“新关卡”。

**剩余风险**。预载仍使用共享模板注册表。嵌套依赖、异步传播、未进入模板的修改、选择和撤销栈均不在快照保证内。需故障注入磁盘写满、嵌套模板错误和二次安装失败，再核对根实体、依赖、路径、dirty、历史及文件内容。

### P0-3 · 剪切和反馈回写（已改部分）

`Window/EditorMainWindow.cpp:646–773` 的基线 Cut 在 Copy 失败后仍 Delete。`BackendAPI/IEngineBackend.h` 的 InvokeCustom 默认 false，Godot、Filament、Luban 都没有该剪贴板协议。即使在 rbfx，`Backends/RbfxBackend.cpp:1380–1406` 也只序列化第一棵子树。现在只允许单选且已验证剪贴板内容相符才删除，Paste 和 Duplicate 失败不重建、不置脏。多选剪切需要真正的批量协议和事务。

`Application/EntityMirrorBridge.cpp:42–115,188–253` 原先只对属性和置脏检查 `m_syncing`，变换仍可在初始化/销毁时反向写入。现在抑制建镜像和拆镜像期间的变换回写，并过滤非镜像实体。尚需测延迟总线通知和 undo 回放。验收用非单位缩放的父子层级，打开后未编辑即保存，校验原生变换不变。


### P0-4 · Filament 无改动保存也可能丢节点

- **读写集合不同**。`Source/Backends/FilamentBackend.cpp:1003–1026` 在没有默认场景时回退到第一场景。`SaveScene:1494–1555,1648–1685,1741–1787` 以默认场景的根为主重建节点集，补入部分骨骼与动画引用，给所有场景重映射时只保留存在于新索引的根。没有默认场景和有多个不相交场景均会触及错误路径。无场景时新增节点还可能仅告警就丢弃。
- **身份不唯一**。`:736–825` 的特征匹配无法可靠区分两个同名、同 TRS、同类型但子树不同的对象。当前层级重排后仍可能把编辑应用到另一对象。`:229,692,1974` 的项目路径与文档寻址也没有形成统一约定。
- **完成条件偏弱**。本机 `I:/filament/third_party/cgltf/cgltf_write.h:1222–1266` 的文件写入没有完整验证短写和关闭错误。应使用内存序列化，完整写入同目录临时文件，重解析并用节点、引用、扩展清单做差异验证，最后提交。应保留原始索引映射和非活动场景的全部数据。未支持的结构在写之前拒绝。
- **反例**。两场景分别含 A、B，只有 A 是默认场景，再去掉顶层 `scene` 字段测一次。每份都执行打开、只移动 A、保存、独立重读。B、蒙皮、动画、扩展、外部资源 URI 都应保持。另测 GLB、仅节点 glTF、磁盘写满和同名同变换兄弟。先在副本复现，未执行覆盖原资产实验。

### P0-5 · Godot 在编辑时可见的新增节点可能不进 PackedScene

`Backends/GodotBackend.cpp:1255–1288` 的创建路径调用 `add_child`，没有对新增普通节点设置可持久化的 owner。`:1313` 起走 pack。`I:/godot/scene/main/node.cpp:1711,2303` 将挂接和所有权分开，`scene/resources/packed_scene.cpp:880` 筛掉不符合所有权条件的子节点。简单场景下应在挂接后设置正确的场景 owner。嵌套实例需保留实例边界与可编辑子节点的规则，不能把整个实例重新归属给根。

`GodotBackend.cpp:1372–1428` 从场景路径构造临时名，并跨用 Godot ResourceSaver 与 AZ SystemFile。`res://` 不属于 Windows 文件系统路径。`I:/godot/core/io/resource_saver.cpp:74–80,117` 还依赖扩展名选择保存器。应保留真实后缀，在同一文件系统命名空间提交，并验证资源路径、UID 和依赖不因临时名而变化。测试在普通根和嵌套实例下分别新增节点，保存后彻底退出，启动独立 Godot 重载并断言 owner、实例引用和属性。依赖内存缓存重读不能作为通过条件。

### P0-6 · rbfx 读写位置可能不同，加载失败仍可进入编辑

`Backends/RbfxBackend.cpp:469–494` 加载失败只警告，初始化仍可能成功。`:1092–1116` 的保存按项目目录与场景名拼物理路径，而 `I:/rbfx/Source/Urho3D/Resource/Resource.cpp:153–158` 使用 VFS。实查样本在 `I:/rbfx/bin/Data/Scenes/RenderingShowcase_0.xml`，项目根下 `bin/Scenes/RenderingShowcase_0.xml` 不存在。对 `Scenes/...` 这样的资源名，可能报错或写出一个重启时不会读取的文件。还应核对 `.scene` 与 `.xml` 都走 SaveXML 的格式约束。先改名为备份再改回目标有进程中断窗口。

修复要求打开时记录资源标识、实际挂载点、可写源路径和格式。找不到明确指定的场景时停止进入可写状态。只读包要求另存。测试同名多挂载点、错误场景、保存过程中断、编辑器相机是否被写入，再由原 VFS 独立装载，检查只有预期源文件变化。

### P0-7 · Qt 原生窗口的寿命不能决定场景寿命

`Viewport/EngineViewportWindow.cpp` 的 PlatformSurface 事件可触发重绑。初审 rbfx 在销毁表面时销毁引擎，从磁盘重新载入，但宿主的 `m_engineSynced` 仅同步一次。曾在同一进程观察到两次场景加载和两次 SDL 退出。该现象证明发生重建，未实证编辑丢失。

修订后 Windows 上的 `RbfxSceneRenderer` 把 SDL 绑定到独立子 HWND，表面销毁时隐藏并脱离父窗口，重建只重绑与调整尺寸，Shutdown 才释放引擎。Godot 脱离旧 HWND 时清除宿主与重绑标记，无表面暂停 iteration。Filament 仍独立管理交换链。验收还需在未保存编辑后跨屏浮动、最小化和重建各二十次，核对选择、输入、dirty、撤销和映射。若无法重绑，应显式报告失败并保留会话，禁止静默重启引擎。

### P0-8 · rbfx 关闭窗口访问冲突（已改消息处理）

独立桌面向主窗发送 WM_CLOSE，初次超时，第二次 Windows Application Error 记录同一偏移 `0x5331c5` 的 `0xc0000005` 与 `0xc000041d`。调试器栈从 `OnIdle → TickRender → EndOverlayFrame → Engine::RunFrame → Input::HandleBeginFrame → Input::Update+0xc5`，出错指令访问空指针偏移 0x38。`I:/rbfx/Source/Urho3D/Input/Input.cpp:431–456` 在帧内调用 SDL_PollEvent 后继续访问图形对象。上游 `Source/ThirdParty/SDL/src/video/windows/SDL_windowsevents.c:1753–1764` 默认再取 Win32 消息，存在帧内重入窗口销毁逻辑的路径。`RbfxBackend.cpp::OnSurfaceAboutToBeDestroyed` 同步释放 scene、engine、context。栈、日志与对照实验均支持这个解释，未捕获释放对象的完整因果跟踪。

先在相同构建下单独设置 `SDL_WINDOWS_ENABLE_MESSAGELOOP=0`，可正常关闭。现由 Windows 版 `RbfxBackend::Initialize` 在引擎创建前设置对应 SDL hint，仅 Qt 负责派发 Win32 消息。表面寿命另见 P0-7。仍需复测键鼠、文本输入与跨屏拖动。

## 4. 编辑语义与可扩展性

| 优先级 | 对抗检查和证据 | 建议与通过条件 |
|---|---|---|
| P1 · 撤销 | `Window/CeeActionsHandler.cpp:174–202` 禁用 Undo/Redo。`EditorMainWindow.cpp` 删除先改引擎，`EntityMirrorBridge.cpp:91–115` 销毁重建编辑实体。即使打开 AZ 撤销动作，也没有原生逆操作 | 每次用户操作一个命令，携带文档 ID、稳定对象键、受影响的属性或子树快照。先由原生侧确认，再提交镜像和 dirty。撤销删除必须恢复原父级、顺序和引用。拖动 100 帧只有一个撤销点 |
| P1 · 选择与变换 | `Viewport/GizmoManager.cpp:155–172,414,475,526,581,632` 取最后选择并传无效组件 ID。上游 `AzToolsFramework/Manipulators/BaseManipulator.cpp:251–280` 会广播给所有组件，存在额外回写，不能据此断言拖动一定丢失。`EntityMirrorBridge.cpp:257` 只监听选中对象 | 使用变换组件 ID。绑定文档内的可编辑对象，覆盖固定 Inspector 编辑未选中节点。验证多选父子同移一次、改名、改父、拖放和取消。按来源过滤引擎刷新、用户命令与回放 |
| P1 · 坐标与缩放 | `Framework/EngineTransformConverter.h:69–104` 的通用路径只转换平移和旋转。`RbfxBackend.cpp:109,897–927` 和 `GodotBackend.cpp:163,169,1156–1172` 不能保证含缩放的双向闭环 | 规定 handedness、up、forward、单位和局部/世界空间。测非零父旋转、负轴、非均匀缩放、剪切。无法表达的属性应保留原值并禁用对应操作。Luban 单独保存正均匀缩放 |
| P1 · 能力与错误 | `BackendAPI/IEngineBackend.h` 的纯虚入口数量不能代表可用功能。`IEngineBackend.h` 注释所称的 15 个镜像纯虚方法与 `check_no_atom.ps1` 实测 7 个不符。`IEntityMirror` 输出 `AZ::Entity*`，创建返回无效 ID 有时代表待同步，有时代表失败。`InvokeCustom` 的字符串协议和可选接口无法表达哪些动作应禁用 | 引入每文档能力查询和结构化结果。区分成功含新键、不支持、用户取消、只读和具体失败。由统一命令入口控制菜单、拖放、右键和快捷键。`AZ::Entity*` 留在宿主内部，未来进程隔离需值类型数据和明确版本协议 |
| P1 · 编辑与运行 | `GodotBackend.cpp` 的迭代以及 `I:/rbfx/Source/Urho3D/Engine/Engine.cpp` 的 RunFrame 会进入引擎循环。不能把运行帧直接当编辑帧 | 明确编辑、预览、播放、暂停和单步的系统白名单。编辑模式不允许脚本或物理修改待保存场景。播放用同一引擎会话内的隔离场景或快照，停止后校验原文档哈希和 dirty |
| P2 · 大项目 | `Window/CeeAssetBrowserPanel.cpp:226–281` 递归填充模型，镜像增删触发整场景重建 | 记录 1k、10k、100k 对象的启动时间、主线程最长阻塞、拖动延迟、内存峰值和选择保留率。目录分页加载，后台只生成纯数据，GUI 线程增量应用并按文档代次丢弃过期结果 |

## 5. 材质迁移需要端到端验收

**实测启动断言，已修正**。原 `EditorMainWindow.cpp:282` 创建派生的 `CeeMaterialDocumentInspector` 时使用了基类 `AtomToolsDocumentInspector` 的专用分配器。profile 直接报告 `Size mismatch!`，实际请求 912 字节，基类为 496 字节，随后自动忽略断言并继续。`CeeInspectorGroupHeaderWidget` 有同样的继承问题。现在两处各自声明 `AZ_CLASS_ALLOCATOR`。该例也说明单看启动退出码会漏检严重错误。

**本轮新增的实际崩溃，已修正**。Null 后端打开两份材质后调用关闭，确认框的嵌套事件循环触发 RPE 刷新。Windows 转储 `0xc0000005` 的调用链为 `PropertyStringFilePathHandler::CreateGUI → BrowseEdit 构造 → Style::addClass → BrowseEdit::unpolish → QObject::findChild`。此时 `m_lineEdit` 仍为空。已在共享的 `Code/Framework/AzQtComponents/AzQtComponents/Components/Widgets/BrowseEdit.cpp` 将样式注册移到子控件创建后，保留原有皮肤和控件。该修复影响所有使用 BrowseEdit 的宿主，需要同步更新 AzQtComponents。

`material_migration.md` 选择复用文档系统、DynamicProperty、RPE 与后端材质源，方向合理。现在存在多条独立的中断路径。只有 `IMaterialSource` 纯虚函数个数吻合，不能证明用户能走完一次创建和保存。

1. **P0 · 关闭保护已统一**。初审漏掉了工具栏 Close → `EditorMainWindow` → `AtomToolsDocumentSystem::CloseDocument` → `AtomToolsDocument::Close/Clear` 这条直接丢弃路径。主窗原先也只检查活动文档，忽略保存结果，并在场景表决前销毁全部材质。现在先确认场景，单文档和批量关闭均先收集所有选择，再执行并核实保存，最后才关闭。读取状态失败视为有风险。取消或保存失败保留已打开文档。若多个保存中的后一个失败，已成功写盘的文件不会回滚。
2. **P1 · 新建和事件归属已修订**。`DemoPBR` 是材质类型名，文档类型为 `Cross-Engine Material`。New 取当前后端首选扩展名，要求未占用的目标文件，初始化后端对象并成功写入才打开。初审建议补调 `OpenSucceeded()` 会重复通知。Vendor `AtomToolsDocumentSystem::CreateDocumentFromFilePath / OpenDocument` 已负责首次打开及重新激活的 `OnDocumentOpened`。CEE 单独连接资产通知，保存成功更新快照后仅发送一次 `OnDocumentSaved`。程序更新下拉列表时屏蔽递归选择信号。
3. **P1 · 资产路由分裂**。`Window/CeeAssetBrowserPanel.cpp:319–347` 仅按 mat/material 判材质。rbfx StandardPBR 声明 xml/material，Godot 使用 tres/res，Filament 有 fmat.json。XML 还可能进入场景对象创建。按后端资源类型、内容识别及复合后缀共同分派。只有一个入口维护类型注册，覆盖双击、拖动和菜单打开。
4. **P1 · rbfx 生命周期已修订**。原材质服务在引擎初始化前捕获空 Context。现在 `RbfxMaterialSource::SetContext` 在 Engine 初始化后接入，释放前清理预览和句柄，材质实例持有强引用。仍需验证 ResourceCache 的路径、丢弃时运行时材质状态、真实预览和资源热重载。
5. **P1 · Godot 引用寿命**。`Backends/GodotMaterialSource.cpp:170–189` 从局部 Variant 提取 object 指针，`GodotMaterialSource.h:51–58` 保存裸对象，`GodotApi.h:61,82,323` 涉及 Variant 释放和对象提取。没有稳定强引用保障，是否实际悬空取决于外部引用。用持有引用的 Variant 或等效对象，先释放材质再终止引擎。用没有场景引用的资源反复载入、修改、关闭来验证。
6. **P1 · 保存语义与 Undo**。`SaveAsCopy` 只写副本，不更新原路径或 dirty 基线。`MaterialSchema::SaveToFile` 的 JSON 写入检查完整字节数及原子提交。后端自己的保存实现仍须分别验收。`EndEdit` 的差异跟踪对模式切换新增、删除的键及后端拒绝仍需补齐。还要验证属性回调内重建控件的安全性。

## 6. 本次 Luban 接入

### 6.1 选择与实现

`I:/luban/engine/scene/src/Scene.cpp` 提供实体层级、延迟销毁和 Tick。`scene/src/SceneData.cpp:73,122,193` 提供解析与实例化，未知组件可以被跳过。`scene/src/Bake.cpp` 和 `Serialize.cpp` 提供反向序列化。`engine/rhi/include/luban/rhi/Gpu.h:62` 的原生 GPU 创建依赖平台 Window，`Window.h:106` 的构造受限。为保留 Qt 的窗口所有权和单一事件循环，这次使用真实 Luban Scene 与 AssetManager，视口复用 CEE 的 Diligent D3D12 辅助绘制。没有启动第二个 SDL 应用，也没有把别的引擎当 Luban 运行。

- `Code/cmake/Luban.cmake` 可选编译 `CeeLubanRuntime.dll`。Windows MSVC 上检测到本地 SDK 时默认打开，也可以显式 OFF。只在选择 luban 时，`Backends/LubanBackend.cpp` 才从程序目录按绝对路径载入模块。两套 Diligent 的头、静态符号和全局状态隔离在不同链接单元。`Viewport/DiligentSceneRenderer.*` 由原 DiligentBackend 拆出，同一份源分别编译。
- `Backends/LubanRuntime.h/.cpp` 用 `CreateCeeLubanV2` 工厂（V1 的 32 位节点接口不兼容，必须成对部署）返回同工具链私有 C++ 接口，借用 span 与名字指针。析构顺序为视口、镜像、运行时、DLL。该接口要求一致的编译器、CRT 和构建配置，不能直接发布为跨版本 C ABI。尚需验证 Debug、安装包部署、其他平台、驱动缺失以及异常边界。
- 在隐藏窗口实验中，原宿主已进入 Qt 事件循环，未曝光的视口会一直阻塞首次镜像。`IEntityMirror::CanSyncWithoutSurface` 让已准备好 CPU 场景的后端在建立编辑器根之后直接同步。Luban 采用该路径，其他后端仍按原有方式等待表面。无需创建第二个运行时。
- `LubanBackend::SyncToEditor/FinishSync` 父节点优先创建镜像，第二阶段挂父子并设局部变换。初版把 EnTT 句柄加一当作 ID。删除兄弟节点后，重新实例化可重新编号，即使字节往返完全一致也会指向不同节点。现通过 Luban 的 `ComponentTraits` 持久化 64 位 `cee.scene.node_id`，0 保留，拒绝零值、重复和不完整的 ID 集合。旧文件首次加载分配 ID，首次保存后才可跨重开稳定。原生工具若不注册此类型，再烘焙可能丢掉它。该保证不涵盖 AZ 镜像实体 ID。`EngineTransformConverter.h` 把编辑器的 Z-up、+Y 前向转为 Luban 的 Y-up、−Z 前向，位置为 `(x,z,-y)`，局部旋转换基并单独保留正均匀缩放。`Name` 与 `Disabled` 进入 Inspector。节点通过已有辅助线框参与视口交互。根受到保护，删除子树后刷新延迟队列。名称回写请走 Inspector，通用 Outliner 改名和任意重挂仍需独立验证。
- 新建、打开、最近记录、手工保存使用 Luban SceneData 产品 `.lbp`。启动场景支持绝对路径或相对 `--project` 的路径。仅在明确提供项目目录时展示其文件树，跳过符号链接。加载先检查 LBAP 元信息、类型、版本、长度、正文哈希，解析到临时场景，成功后替换。拒绝依赖、bulk、Transform 和编辑器 ID 以外的组件和不支持的变换。保存前同样检查变换，再用 `scene::Bake` 和 `QSaveFile` 完整写入并提交。自动保存传入单独目标。
- **边界**。`engine/asset/include/luban/asset/Storage.h:44–51` 规定按资产 ID 查找的产品命名。任意名称的场景文件可由 CEE 直接打开，但不自动进入 Luban 的项目索引。新文档分配 GUID，重开保留原 ID，尚未对接源资产 .meta、导入、依赖跟踪和 Cooker。请用独立副本试用，避免覆盖自动生成的产品。整文件读取和全量镜像仍有内存成本。

### 6.2 能力矩阵

下表记录可见代码路径。只把第 8 节明确列出的实验算作实际通过。

| 启动选择 | 原生会话与视口 | 场景与编辑 | 不能据此宣称的能力 |
|---|---|---|---|
| `rbfx` | Urho3D Context / Engine | 原生场景，镜像、节点剪贴板、XML 保存 | 全格式安全回存、材质预览和跨屏重建保真 |
| `filament` 或 `filement` | Filament 与 gltfio | glTF/GLB 相关场景和镜像 | 通用游戏世界、多场景无损保存 |
| `godot` | 嵌入式 Godot，加载依赖外部库 | 场景树、PackedScene 路径 | 完整编辑模式、所有权、资源引用与重载安全 |
| `luban` | 真实 Luban 场景和资产管理，D3D12 辅助视口 | 新建/打开/保存、持久节点 ID、层级、节点增删、TRS 子集、Name、Disabled | Forward+、模型/灯光/PBR、物理、原生材质预览、剪贴板、完整 Undo 和一般组件归档 |
| `null` 与 `diligent` | 测试和辅助绘制 | 保留编辑器壳 Prefab 路径 | O3DE 引擎后端 |
| `o3de` | **尚未实现**，显式请求时报错 | 现有 ToolsApplication 提供的是编辑器基建 | Atom 世界、完整原生项目运行与所有工具 Gem |

`--backend` 作为兼容拼写保留。支持空格与等号形式，未知、未编译、缺值、重复选择均报错。未指定时维持原来的 Diligent 或 Null 默认行为。Godot DLL 不可用时显式初始化失败。某些后端在 surface 建立时才完成 GPU 或引擎初始化，命令行成功仍不等于首帧和场景成功。建议后续用统一的启动状态区分选择完成、后端就绪、场景已读和首帧提交。首帧失败必须能明确退出或进入只读恢复。

## 7. 建议调整的计划与验收顺序

1. **先保数据**。让每个后端交付一个可由原生独立加载器校验的测试项目。打开即保存、编辑保存、取消、只读、写满、自动保存、覆盖前中断，每种测试同时检查原文件、dirty、文档路径、备份和重启读回。当前自动保存按显示名写入程序目录 `autosave`，跨项目同名文件可能覆盖恢复副本，绝对路径里的冒号在 Windows 还可能非法。改为用户可写目录加项目/文档键并保留扩展名。对暂不能保证保真的格式默认禁止覆盖原件。
2. **建立可验证的命令边界**。把场景的创建、打开、关闭、保存、另存、导出副本和自动保存从显示名与后缀推断迁到会话对象。复用 AZ Action 和 Undo 栈，但操作载荷保存原生事务与稳定 ID。编辑器镜像只保存用于交互的状态，不能再拥有另一份可独立保存的业务场景。保留 O3DE 自己的 Prefab 语义，其他引擎映射各自的实例、继承与覆盖能力。
3. **补齐宿主与生命周期**。引擎适配器按需加载，记录创建、初始化、加载、首帧、释放事件。宿主只启动一次 Qt/ToolsApplication。编辑器控件与原版逐项对照，建立菜单、视图、动作 ID、快捷键、图标、布局和扩展 API 表。首批必测一条流程是创建父子对象、框选、移动、固定 Inspector、改属性、撤销、重做、保存、完全退出再进。
4. **落实 O3DE 与项目配置**。给 `--engine=o3de` 单独增加适配器，按项目选择性启用原生工具组件、资产管线与渲染模块。把编辑器自身的框架项目目录和用户打开的引擎项目目录分离。命令行显式选择优先，项目配置其次，开发用演示默认值最后。一个进程只创建并登记一个匹配后端，冲突显式拒绝。允许按需启用工具扩展，逐个验证其隐式依赖。
5. **继续 Luban 与材质接入**。先与 Luban 约定可编辑源文档、GUID/.meta、产品映射和依赖重烘焙，防止 Cooker 重写编辑结果。再为 RHI 增加借用 Qt 原生窗口的入口，明确窗口、事件泵、设备和交换链各归谁释放，复用同一设备完成场景、叠加和预览。再接入 Mesh、灯光和材质。验证多资产依赖、重命名、热重载、表面重建、预览关闭和设备丢失。最后才以完整的原生项目做性能和视觉验收。

**建议的进度统计**。每个功能保留上游入口、可见 UI、原生写回、撤销、重启保真、自动测试六列。每格附对应版本、样本路径和日志。只有全链路通过才标记完成。控件移植率、可用编辑功能和视觉对齐度分别统计。对于只读、缺少运行时能力和未实现，菜单给出不同提示。

## 8. 本机复核与复现

### 构建条件

- 材质 JSON 位于 `TestAssets/MaterialTypes`。本次把两份文件作为 Qt 资源显式打包，仍要在干净检出上验证资源、工具集、第三方源码和预编译包清单。
- 旧缓存中有失效的 MSVC 14.51 工具路径，本轮刷新 ASM、MASM、AR、LINKER 指向已安装版本。`Code/Framework/AzToolsFramework/AzToolsFramework/UI/PropertyEditor/InstanceDataHierarchy.h` 去掉 MSVC 特判，依赖名采用与其他编译器相同的 `template ToString`，处理 MSVC 19.52 的 C4864 被 /WX 提升为错误。这是本次唯一改动的 Gem 外源码。
- Luban 本机 DiligentCore 源码是 `3a8e287` 加本地改动，声明 API 256021。首次运行中 D3D12 工厂实报静态库为 256020，视口创建失败，原生场景仍能镜像。按 10 月静态库对应的历史检出 `bb821b7` 导出匹配的 SDK 头，使用 `CEE_LUBAN_DILIGENT_ROOT` 指定，不修改引擎目录。工厂增加了启动时 API 核对，禁用不匹配的组合。`External/CMakeLists.txt:138–144` 在 rbfx 启用时会关闭独立 Diligent 演示后端，本机无参默认 Null，Luban 的模块仍有自己的 D3D12 绘制路径。
- Filament 初次链接有 8 个未解析符号。本机 `build/filament-standalone` 中库的时间为 2026-09-10，当前头晚于 `1320dad37` 的 Slice 等 API 变化。按本机 Git 历史导出 `d15885c49` 的相关头到临时构建目录，未切换或修改 `I:/filament`。版本时间只能用于定位，匹配头能链接也不保证运行时 ABI 全面兼容。发布时应由同一提交构建 SDK 和库。

以下从 `G:/o3de` 的 VS x64 Developer PowerShell 执行，复用本机已配置 O3DE 工程和预编译依赖。另一个工作区需先完成自己的 O3DE 项目、SDK 和包配置。已有与二进制匹配的 SDK 时可直接指定对应目录并省略归档步骤。 测试构建使用 `CEE_ENABLE_DOCUMENT_TESTS=ON`，默认关闭。脚本的 `-Documents` 只在独立桌面、显式 Null 后端运行文档用例。在复用依赖且跳过项目引用的构建中，需要先更新 `AzQtComponents` 和 `CeeLubanRuntime`。

```powershell
$headers = 'G:/o3de/build/filament-sdk-d15885c49'
New-Item -ItemType Directory -Force -Path $headers
git -C I:/filament archive --format=tar --output="$headers.tar" d15885c49 filament/include filament/backend/include libs/gltfio/include libs/filabridge/include libs/math/include libs/utils/include third_party/cgltf third_party/robin-map/include third_party/stb
tar -xf "$headers.tar" -C $headers
$dc = 'G:/o3de/build/luban-diligent-bb821b7'
New-Item -ItemType Directory -Force -Path $dc
git -C I:/luban/third_party/DiligentEngine/DiligentCore archive --format=tar --output="$dc.tar" bb821b7 Common Graphics Platforms Primitives
tar -xf "$dc.tar" -C $dc
cmake -S . -B build/windows "-DCEE_LUBAN_DILIGENT_ROOT=$dc" "-DCEE_FILAMENT_ROOT=$headers" -DCEE_FILAMENT_PREBUILT=G:/o3de/build/filament-standalone -DCEE_ENABLE_LUBAN=ON -DCEE_LUBAN_ROOT=I:/luban -DCEE_LUBAN_PREBUILT=I:/luban/build/windows-ninja -DCEE_ENABLE_DOCUMENT_TESTS=ON
cmake --build build/windows --config profile --target CrossEngineEditor
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Gems/CrossEngineEditor/Scripts/check_no_atom.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Gems/CrossEngineEditor/Scripts/cee_smoke_luban.ps1 -Documents
# 可选。使用现成的 rbfx 样本、最小 Godot 工程和独立 glb 副本
# 在同一条测试命令后追加 -RbfxProject I:/rbfx/bin -GodotProject <项目目录> -FilamentScene <glb副本绝对路径>
```

### 运行

```powershell
$editor = 'G:/o3de/build/windows/bin/profile/CrossEngineEditor.exe'
& $editor --engine=luban
```

无场景参数时创建空根，File 菜单可打开或保存支持的产品。使用测试脚本输出的临时目录作为项目，可再次打开生成的三节点场景。下例中的目录请替换为脚本报告的实际路径。

```powershell
& $editor --engine=luban --project "C:/path/to/test-project" --scene scene.lbp
```

### 实验记录

| 实验 | 结果与证据范围 |
|---|---|
| 编译与链接 | CMake 配置和生成通过。Windows x64 profile 的 `AzQtComponents.dll`、`CeeLubanRuntime.dll` 和 `CrossEngineEditor.exe` 增量构建完成，rbfx/Godot/Filament/Luban 同时编入可选项。本轮复用已有预编译依赖，最后的目标构建使用 `/p:BuildProjectReferences=false`，未验证全新检出从零构建。Luban 模块为上游依赖单独启用异常，MSVC 有 D9025 覆盖提示 |
| 依赖隔离 | `Scripts/check_no_atom.ps1` 通过。`dumpbin /dependents` 对宿主与 Luban DLL 的直接导入未见 Atom 渲染模块，宿主无 Luban 静态导入。旧构建目录中生成的 Tools setreg 仍在，不能只依赖删除 CMake 声明。运行时按模块列表另查 |
| 原生场景 | `Code/Tests/LubanRuntimeTests.cpp` 从部署目录加载 DLL。验证拒绝第二个同时存活的实例、释放后重建、删除兄弟节点制造编号空洞、重载逐个核对 ID 和父子关系、属性、变换、截断、坏哈希、无效缩放、根保护和循环重挂。V2 本机三节点样本 403 字节，同一场景往返逐字节一致。新节点随机分配 ID，不再使用固定文件哈希作为身份依据。旧版 327 字节样本用作迁移输入 |
| 启动拒绝 | 未知引擎、重复指定、`--engine` 与 `--backend` 冲突、空值和 Luban 文件缺失分别返回 2。未静默使用 Null 或其他运行时 |
| 图形进程 | `Code/Tests/CeeDesktopTests.cpp` 等待可见 Qt 窗口。按模块枚举条目计数，兼顾 `libgodot*` 与 `godot.*`。Luban 看到一份 `CeeLubanRuntime.dll`、三个镜像节点、D3D12 视口就绪和首次 Present 返回。Null 未加载该 DLL。两者均未见 Atom_、CommonFeaturesAtom、LmbrCentral 或 Godot，正常退出。快照不能排除静态代码、采样前瞬时加载或同一 DLL 内的多个实例，实例约束另查会话和工厂 |
| 会话拒绝 | `Code/Tests/EngineSessionTests.cpp` 在独立进程刻意重复选择、跨后端启动、重复启动、跨后端驱帧、同帧驱动两次、停止后重启及停止后驱帧。7 次全部拒绝，两个合法帧正常接受。与下表的正常应用会话分开计数 |
| 壳 Prefab | `Code/Tests/CeeDocumentTests.cpp` 通过真实所有权服务验证截断 JSON、缺容器、缺实体 ID、无效嵌套实例和不存在的写入目录。失败后旧模板序列化结果、模板 ID、路径和 dirty 保持不变。合法空关卡可以保存、清脏并按同名路径加载，随后新建恢复启动时的空模板路径。未覆盖多层嵌套及异步传播失败 |
| 材质文档 | Null 后端创建 A、B 并分别编辑。工具栏取消关闭、场景取消退出、批量先丢弃再取消均保留两份文档。将 B 的临时目标换成同名目录，捕获预期写入错误，未多发 Saved。恢复目标后两份均保存关闭，重开 A 验证 metallic 为 0.75。核对 Opened / Saved 次数。该用例经后端 API 设置属性，未模拟鼠标拖动属性控件 |

此前另测无项目和场景参数的 `--engine=luban`，观察到一个根节点、D3D12 首次 Present 和退出码 0。

### 额外的跨后端实测

均在独立 Windows 桌面进行，用临时测试工程或现有样本，未执行覆盖原场景保存。修订后用同一份宿主分别启动四个进程，逐次启动只选一个引擎。`Scripts/cee_smoke_luban.ps1` 检查启动、关闭、会话计数和异常日志。下列计数取自最终回归，帧数随启动耗时变化。汇总日志为 `build/cee_smoke.log`，脚本每次都会打印独立的临时日志目录。独立桌面出现 Qt 无法取得剪贴板的告警，未将剪贴板交互计为通过。

| 后端 | 启动 / 释放 | 主帧入口 | 违规 | 观察 |
|---|---|---:|---:|---|
| Luban | 1 / 1 | 29 | 0 | 3 个镜像节点，首次 Present 返回 |
| rbfx | 1 / 1 | 222 | 0 | 只加载一次示例 XML |
| Godot | 1 / 1 | 90 | 0 | 2 个镜像实体 |
| Filament | 1 / 1 | 553 | 0 | 别名生效，2 个节点，1 个根映射失败 |
| Null | 0 / 0 | 0 | 0 | 壳 Prefab 与材质用例 |
| Luban 缺失场景 | 1 / 1 | 0 | 0 | 初始化失败，清理后退出码 2 |

- **Filament**。将 `I:/filament/third_party/cgltf/fuzz/data/Box.glb` 复制到构建目录，用 `--engine=filement --scene=...` 启动，实际选择 filament，加载 2 个节点并正常退出。`BuildNodeEntityMap` 明确警告有 **1 个根未匹配**，对应的视口编辑不能驱动渲染。该告警不能单独证明具体失败原因是重复节点。初审还报告 Schema 读取失败，修订结果见下文。捕获日志 `build/cee_alias.log`。
- **Godot**。以最小的 Node3D 父子工程启动，观察到 2 个镜像实体，正常退出。运行库自报 `4.8.dev.custom_build.51105ccbe`，CEE 却称头为 4.7。`External/CMakeLists.txt:591–606` 从 `git describe` 推断版本，本机返回 `4.7-stable-3175-g469659e061`。检出目录的 `I:/godot/version.py` 实为 4.8 beta。可证实版本检测误报，不能从中推导 ABI 已一致。应改用构建头、引擎版本文件和实际 SDK 标识。Windows common controls 也出现告警，需在普通交互桌面复测。
- **rbfx**。`--engine=rbfx --project=I:/rbfx/bin --scene=Scenes/RenderingShowcase_0.xml` 实际挂载 CoreData/Data 并读取样本。初审在修复关闭崩溃后仍看到两次启动和两次 SDL 退出。本次重绑修订后，日志各有一次 `Initialized engine`、目标 XML 加载和 `Quitting SDL`。样本仍报 XML 属性 `Variable Names` 无法识别，无法据此确认读写保真。未做人工跨屏或未保存编辑恢复测试。
- **材质部署**。初审从 `bin/profile` 启动时，Filament 和 rbfx 的 `AZ::Utils::GetProjectPath()` 落在可执行目录，rbfx 还将 TestAssets 写成 Assets。现由 `MaterialEditor/MaterialSchemas.qrc` 将两份 JSON 编入宿主。复测两条加载错误均消失，安装包仍需复测。

### 未跨过的验收门槛

本轮未进行原版 Editor 与 CEE 的像素及交互对照、Qt 6.12.1 验证、人工拖拽和 Inspector 输入到文件的完整往返、生产项目全量保存、自动保存恢复、长时间 GPU 稳定性或独立安装包验证。Luban 的持久 ID 只在保留扩展组件的产品中验证。文档关闭测试使用 Null 材质源，无法证明各原生后端的材质保存与预览已经可靠。Filament、Godot 和 rbfx 的启动观察也不证明各自的保存路径可靠。

**最终建议**。保留当前编辑器框架投资。先用原生场景保真、稳定身份与可撤销命令、窗口与场景解耦这三项作为下一个里程碑，再扩大插件和子编辑器覆盖。现阶段适合用版本控制下的样本和副本验证，不建议直接编辑唯一的生产源文件。
