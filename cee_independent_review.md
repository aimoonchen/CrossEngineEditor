# CrossEngineEditor 独立迁移复审与决策记录

2026-12-22 · Windows x64 · O3DE 工作树 `8b6d1afa618d44462524d50c91483e2df3f16821` · `G:/CrossEngineEditor` 未提交工作树

**独立构建和启动已有实测，Sandbox 通用编辑器尚未验收通过。** 以原版 Sandbox 的 Qt 框架、编辑流程、公共模块、样式与图标为目标。保留 CEE 的 Qt 6.11 技术选型、ADS 和跨引擎能力。下面记录差距和取舍，实施以 [cee_independent.md](cee_independent.md) 为准。

### 两份外部评审的处理结果

输入为 `G:/o3de/review_independent_gemini.md` 第三、四节和 `G:/o3de/review_independent_deepseek.md` 第三节 R1–R10。两份评审都支持原复审的六个 P0 发现。结合本地源码和既有观测，以下决定已写入对应条目，任务号指向执行方案。

| 建议 | 复核后决定 | 落点 |
| --- | --- | --- |
| Gemini 1、DeepSeek R1 | 采纳同路径复制和单一主树。按传递依赖及运行时服务判断能否直接复用，不能仅统计 `GetIEditor` 出现次数 | P0-1、A0 |
| Gemini 2、R2 | 通用动作直接采用原 ID，旧用户键位一次迁移。按 QRC 引用复制源文件，分别核查部署、编入、可读和解码 | P0-3、P0-4、A2、A5 |
| Gemini 3、R4 | 采纳先属性和变换、后结构的顺序。采用 R4 的保守开放条件，属性回放同样要能定位原生对象、确认写入 | P0-5、A6、B1、B2 |
| Gemini 4 | 分离程序资源、工作项目、用户数据。已观察到 Null 枚举程序目录，只读安装导致崩溃的断言缺少复现 | P0-6、A1 |
| Gemini 5、R5、R6 | 保留 ADS，补三个初始化通知、面板接口、恢复失败回退。先验证测试面板，再迁业务窗口。明确旧 `QDockWidget*` 接口限制 | P0-2、A4 |
| R3 | 先提供共享模型和选择总线，再迁原窗口。复用现有派生条目，按路径与产品 ID 分开验证。就绪状态随模型变化 | P0-6、A3 |
| Gemini 5、R7 | 本期恢复单视口通用交互，保留 CEE 操作柄选项。多表面及依赖特定引擎的叠层分别评估 | P1、第 4 节、B3 |
| Gemini 5、R8、R9 | 分开壳层、编辑能力和逐后端验收。纳入原生读写风险、SDK 和真实样本。进程内测 Qt 对象，桌面程序测进程生命周期 | 第 4–6 节、A7、B4 |
| R10 | 校正 ADS 提交来源、构建目标行号、资产管线交叉引用和观测程序身份 | 第 1、3、4、6 节 |

## 1. 迁移标准与阶段范围

### 1.1 两套基准各自回答什么问题

| 基准 | 源码证据 | 用途 |
| --- | --- | --- |
| 原版 Sandbox 的外观与行为 | 本地 Qt 6 升级提交 `ba9a6beab4` 的父提交 `359c297830`，`cmake/3rdParty/Platform/Windows/BuiltInPackages_windows.cmake:36` 指定 Qt 5.15.2 | 对照窗口组成、面板位置、停靠交互、动作语义、快捷键、编辑流程、样式、字体与图标。此处选用本仓库升级前的源码快照 |
| 迁入 CEE 的实现 | 当前 `G:/o3de` 已有 Qt 6 升级和 `9cc072f3f3` 的 HiDPI 修正。CEE 的 `cmake/Dependencies.cmake:32–33` 请求 Qt 6.11，[实测](Docs/SandboxReview/runtime.txt) 使用 6.11.1 | CEE 已有方案优先，对缺失的编辑功能优先复用本地已移植到 Qt 6 的 Sandbox 源码。按 CEE 的 Qt 6.11 工具链构建、部署和回归 |

前次复审对两个提交分别提取了 `Core/EditorActionsHandler.cpp` 中直接绑定到菜单的动作字符串，以及 `editor_files.cmake`、`editor_lib_files.cmake` 所列 QRC 的资源路径。两版都包含 **44 个不同动作 ID** 和 **291 个不同 Qt 资源路径**，逐项比对结果与上次留存清单一致。这些标识可继续作为对照依据。Qt 6.11 允许按需改写 Qt 5 特有实现，验收不要求源码逐字节一致、旧插件二进制兼容或布局字节流相同。

以下 `O/` 表示当前 `G:/o3de/Code/Editor/`，`C/` 表示 `G:/CrossEngineEditor/Code/Editor/Source/`。除明确标明的历史提交外，行号均引用当前源码快照。

### 1.2 两个阶段与后续规划

- **阶段 A（P0）** 验收可独立运行的 Sandbox 主窗、资源、默认布局、面板扩展、通用命令、资产选择及已有编辑的结果与失败处理。要求 Null 和至少一个真实后端样本。此时未满足回放条件的场景撤销应保持禁用。
- **阶段 B（P1）** 继续恢复属性与结构撤销、单视口交互、首选项、快捷键、控制台、状态栏及其余通用工具。A 和 B 都通过才可声明通用编辑层完成。每个后端的读写保真和可发布范围单独给出。
- **后续规划** 缺少特定引擎服务或多表面契约的功能按第 4 节登记。可用公共库或已有后端实现的部分仍在 A、B 范围。本文“本阶段”指 A+B，前次后端评审的 P0/P1 保留其原有风险等级。

对原版按服务存在与否注册的窗口，沿用其条件注册行为。对常驻菜单和工具栏，保留原有位置与分组，按可用性控制命令状态。不得让空操作显示为可执行，或把入口存在计为完整功能。无需为尚未迁入的工具提前引入整套 O3DE 运行时。

### 1.3 按 Qt 6.11 实现原版行为

| 迁移点 | 本地可复用的 Qt 6 代码 | 本阶段验证 |
| --- | --- | --- |
| 构建与部署 | `cmake/EditorTargets.cmake:54–55` 启用 AUTOMOC、AUTOUIC、AUTORCC。`Code/Editor/CMakeLists.txt:173–177` 从本次 Qt 工具链部署 | 对迁入的 `.ui` 和 `.qrc` 用同一套 Qt 6.11 工具重新生成。核对组件、私有头、DLL 和插件配套，移出 SDK 搜索路径后验证 SVG、ICO 和窗口插件。保留原资源别名 |
| 样式和控件 | `AzQtComponents/Components/StyleManager.cpp:99–116,160–188,262–275` 已用 Qt 6 方式应用全局样式并刷新控件 | 沿用现有 StyleManager，接回 `O/CryEdit.cpp:1551–1556` 的专用样式搜索与主窗应用步骤。避免恢复 Qt 5 定制版的 `AA_ManualStyleSheetStyle` 或手工构造私有 `QStyleSheetStyle`。检查选择器命中、属性变化后的刷新、选中与禁用图标 |
| 停靠与布局 | `C/Window/EditorMainWindow.cpp:133–148,1712–1785` 使用 ADS。`O/QtViewPaneManager.cpp:792,1108–1205` 提供离屏恢复和默认布局的行为参照 | 保留现有 ADS 面板名、会话与命名工作区。验证停靠、标签、浮动、多实例、保存重启、旧 CEE 工作区和副屏断开恢复。Sandbox 历史布局导入单独评估 |
| 输入、DPI 和原生窗口 | `AzQtComponents/Application/AzQtApplication.cpp:30–32`、`C/Viewport/EditorViewportWidget.cpp:512–553,652`、`O/Platform/Windows/Editor/Core/QtEditorApplication_windows.cpp:39` | 使用 Qt 6 事件坐标和 `qintptr*` 原生事件签名。窗口逻辑坐标到渲染像素只在边界换算一次，分别检查 100%、150%、200% 和混合缩放下的拾取、拖放、浮窗、标题栏和图标 |
| 动作和焦点 | `C/Application/CrossEngineEditorApplication.cpp:212–225,295–303`、`O/Core/EditorActionsHandler.cpp:1803–2027` | 复用 ActionManager 的上下文和原版标识。验证菜单、工具栏和快捷键触发同一命令，输入框、材质文档与场景切换焦点后不重复响应 |

界面对照统一语言、逻辑窗口尺寸、缩放比例和配置，先看布局、可读性、控件状态和操作结果。Qt 版本造成的文字栅格化和平台绘制差异单独记录，缺图标、遮挡、点击偏移和原版交互丢失仍须修复。以上为验收要求，尚未做完全部运行验证。

### 1.4 已有 Qt 技术选型的处理原则

对 CEE 已实际使用且能承载目标行为的实现，保留其技术选型，优先补齐功能、接口和测试。对还没有迁入的能力，优先复用原版通用编辑源码。仅当可复现的兼容性或功能问题无法通过现有实现解决时，再评估局部替换。技术选型不同本身不构成缺陷，功能缺失也不会因选型已确定而自动通过。

**停靠系统保留 Qt Advanced Docking System（ADS）5.1.1，主窗只使用一套停靠管理器。** 前版建议完整恢复 QtViewPaneManager 和 FancyDocking 的做法撤回。原版管理器用于核对面板注册、布局、生命周期与快捷键行为。以下三处证据确认了 CEE 当前的实现。

- 源码来自 [Qt Advanced Docking System 5.1.1](https://github.com/githubuser0xFFFF/Qt-Advanced-Docking-System/commit/023ce95934fecfd4cf5c672c9c404fabe0f54923)。旧仓库的 `.gitmodules:1–3` 记录路径和 URL，版本依据是 `git -C G:/o3de ls-tree HEAD Gems/CrossEngineEditor/External/Qt-Advanced-Docking-System` 返回的 gitlink。独立项目 `External/Qt-Advanced-Docking-System` 保留的 110 个文件与该本地子模块逐文件一致，包含完整 `src`。
- [External/CMakeLists.txt](External/CMakeLists.txt) 第 8–18 行按 Qt 6 静态构建，主程序在 [Code/Editor/CMakeLists.txt](Code/Editor/CMakeLists.txt) 第 16 行链接 `ads::qtadvanceddocking`。生成的 profile 工程引用 `qtadvanceddocking-qt6_static.lib`。
- [EditorMainWindow.cpp](Code/Editor/Source/Window/EditorMainWindow.cpp) 第 133–148 行以 `AzQtComponents::DockMainWindow` 为主窗基类，创建 `ads::CDockManager`。第 411–417 行设置中心视口，第 1712–1785 行负责保存、恢复及添加面板。[运行记录](Docs/SandboxReview/runtime.txt) 第 72–91 行包含六个工具面板和一个中心视口，均为 `ads::CDockWidget`。公共库中仍编译 FancyDocking，不代表主窗在用它。

## 2. 原方案审查

本表中方案行号指 2026-12-21 版 `cee_independent.md`。旧版实测与 SDK 信息已收录到最终方案附录。

| 位置 | 发现 | 应如何修订 |
| --- | --- | --- |
| `cee_independent.md` 第 9–13、19–22 行 | 以原 Gem 的宿主和所用资源定义完整性，把原版 EditorLib 整体排除。第 13 行也承认原版面板和布局尚未完成 | 把“独立运行”单列为已完成的底层工作。从 `O/editor_core_files.cmake`、`editor_lib_files.cmake`、`editor_files.cmake`、平台清单和插件注册入口生成清单，包含 `.ui`、QRC 及其源文件，按依赖和用途划分阶段 |
| `Plan.md:7–9,26,163–164,284–286` 与 `review_new_editor_gpt.md:7–16` | 愿景要求完整复用，旧方案同时选择 ADS、自建面板表、CEE 动作 ID、精简状态栏和禁用撤销。上次评审已明确要求核对原版面板、布局和动作 | 沿用 ADS 和现有 ActionManager，扩展面板注册、动作兼容与状态更新。精简状态栏和禁用撤销仍属功能缺口。继续保留原生场景归属、单进程单后端和独立启动 |
| `cee_independent.md:34–37,97–114` | 将公共库可用、几个文件存在和会话测试通过归入迁移成果，这些结果不能覆盖宿主功能。第 34 行固定项目根的策略还影响了资源浏览 | 同时验证源码、CMake 目标、运行时可达性、操作结果和同条件截图。分开程序资源根、工作项目根及用户数据目录 |
| `Scripts/check_no_atom.ps1:41–49,76`、`Code/Editor/Tests/CeeDesktopTests.cpp:72–76` | 依赖检查按名字拒绝 EditorLib 等库，对防止误连旧引擎有用，但无法识别已拆分的编辑器代码，也不检查缺失的 UI | 继续禁止导入旧仓库的 DLL 和 Atom 渲染依赖。给独立编译的编辑器公共代码设置可核查的来源和依赖边界，按阶段增加面板、动作、资源与交互测试 |

## 3. 实现审查

### P0-1　公共框架已迁入，原版通用应用层仍缺失

- 原版 `O/CMakeLists.txt:15–41,45–58,72–124,156–189` 分别定义 EditorCore、Editor.Headers、EditorLib 和 Editor。`O/editor_core_files.cmake:9–56` 已包含面板管理、剪贴板、反射属性控件、错误处理和撤销等代码。`O/Plugins/EditorCommon` 和 `O/Plugins/ComponentEntityEditorPlugin` 另提供公共工具与集成。独立项目的 `Code/CMakeLists.txt` 和 `Code/Editor/CMakeLists.txt:7–16` 以旧 CEE 的源清单组装应用。
- 对原版 `Code/Editor` 的 1,208 个 Git 跟踪文件，在新项目整个 `Code/Editor` 中按字节匹配，仅 6 个 Style 文件相同。原版 257 个 `.cpp`、40 个 `.ui` 均无内容完全相同的副本。旧 Gem 的 `Code/Source` 则有 133 个文件全部找到，129 个字节相同。[逐文件清单](Docs/SandboxReview/editor-files.csv)
- 五个公共框架共 4,249 个同路径文件，4,242 个字节相同。7 个差异是五个根 CMakeLists、`SettingsRegistryMergeUtils.cpp` 和 `PerforceSettings.ui`。其余 617 个未拷贝的跟踪路径均在 Tests 目录。可继续用这套基础库。文件统计只说明来源和覆盖范围，不能折算成功能完成率。因 Qt 6 适配而修改过的文件按行为验收。这里的阻断项是下文实测缺失的通用宿主能力。
- **目录与复用。** `G:/CrossEngineEditor` 是唯一开发树。旧 Gem 和上游只作来源，手工核对、单向复制源码并保留许可和上游相对路径。CEE 专用胶合保留在 `Code/Editor/Source`。`O/CMakeLists.txt:33–41`、`O/Plugins/ComponentEntityEditorPlugin/CMakeLists.txt:25–39` 涉及 CryCommon、Atom 或 LmbrCentral，不能整体接回。主窗、动作、Dock 在 CEE 现有类中补行为。轻耦合窗口先检查头文件、生成代码、链接和服务，再复用。

### P0-2　保留 ADS，修复默认布局和面板扩展入口

原版 `O/MainWindow.cpp:300–311,405–445,691–709` 设置 `MainWindow` 对象名，使用独立 DockMainWindow、CLayoutWnd 和 MainStatusBar，注册标准窗口并广播 NotifyRegisterViews。`O/QtViewPaneManager.cpp:683,1108–1205,1216–1243` 使用 FancyDocking，默认左侧 Outliner、右侧 Inspector，底部 Asset Browser 与 Console 合并为标签且先显示 Asset Browser。布局会保存标签内的面板、主窗口状态和浮动几何。`O/LayoutWnd.cpp:253–385` 还支持多种视口布局。

当前 `C/Window/EditorMainWindow.cpp:133–176,245–268,393–429` 在构造期创建中心视口、六个工具面板并恢复布局。`C/Window/ViewPaneRegistry.h:9–15,45–58` 只管理名称、工厂与查找。首启两个材质面板在右侧同时展开，底部纵向叠放。按原版重设默认态，材质面板默认关闭，全部持久面板先创建 ADS 容器，内容可延迟到打开时创建。用 `addDockWidgetTabToArea` 合并底部标签。

**恢复风险。** `RestoreSessionLayout` 忽略 ADS 结果，`RestoreWorkspaceLayout` 已返回 ADS 结果，但上层 `RestoreWorkspace` 丢弃它，两处均不检查几何恢复。ADS 的 `src/DockAreaWidget.cpp:1074–1078` 和 `DockContainerWidget.cpp:1258` 对找不到的 Dock 可能跳过。只检查布尔值仍可能漏窗。先建默认快照，恢复前创建实例，恢复后检查关键面板与布局。保留有效旧工作区和损坏的原始数据，按 A4 回退。

原版 `O/Plugins/ComponentEntityEditorPlugin/ComponentEntityEditorPlugin.cpp:127–167` 为 Inspector、固定 Inspector 和 Outliner 注册可多开的窗口。`SandboxIntegration.cpp:852–890` 把请求转交 QtViewPaneManager。当前 `C/Application/CrossEngineEditorApplication.h:76–97` 没有对应覆写，继承 `AzToolsFramework/API/ToolsApplicationAPI.h:760–787` 的空实现。实测 GetMainWindow 返回正确主窗，用原版 API 注册、打开、查找一个测试面板，工厂调用 **0 次**，返回空指针。内置面板走 CEE 自己的查找和显示流程，见 `C/Window/EditorMainWindow.cpp:565–579`。

**接口适配。** 补齐 `EditorRequests` 到 `ViewPaneRegistry` 的工厂和回调注册、查找、开关、聚焦、注销及多实例操作。按 `ViewPaneOptions` 处理菜单、快捷键、位置、关闭否决和隐藏或销毁。`ToolsApplicationAPI.h:782` 的 `InstanceViewPane` 返回 `QDockWidget*`，ADS 的 `CDockWidget` 继承 `QFrame`。旧接口返回 `nullptr` 并记录诊断，不额外开窗。可迁调用点使用内容 `QWidget*` 和实例键。用 `O/Plugins/ComponentEntityEditorPlugin/SandboxIntegration.cpp:244–254` 和 `C/Window/EditorMainWindow.cpp:806–854` 的固定 Inspector 验多开、固定选择、关闭与恢复。暂不声明旧插件完全兼容。

**通知时序。** `O/MainWindow.cpp:427,430–462,691–709` 依次广播 `NotifyRegisterViews`、`NotifyCentralWidgetInitialized`、`NotifyMainWindowInitialized`。CEE 在 `C/Application/CrossEngineEditorApplication.cpp:234` 完成构造后才赋值主窗，当前只触发动作注册流程。拆出构造后的初始化，使回调能取到主窗。`EditorInteractionSystemComponent.cpp:123` 收到中心控件通知会安装默认选择器，必须随后再设置 CEE 选择器。三个通知与单次 `TriggerRegistrationNotifications` 分别验证。

[查看当前首启截图](Docs/SandboxReview/cee-null.png) · [窗口、控件和面板探测结果](Docs/SandboxReview/runtime.txt)

### P0-3　公共 Qt 主题有效，Sandbox 主窗专用样式和图标仍缺失

- `Assets/Editor` 中 Fonts 11、Icons 258、Styles 5、UI 178，共 452 个文件与原版和部署目录逐字节一致。`Code/Editor/Style` 的 6 个文件也与上游一致。`AzQtComponents/Components/resources.qrc:148–149` 已带基础样式。实测全局样式长度 58,309，Move、Select、Grid 与公共应用图标均可读。
- `O/editor_files.cmake:10–13` 编入 `Style/resources.qrc` 和 Windows 资源。`O/CryEdit.cpp:1545–1556` 注册 `style:` 搜索路径并向主窗应用 `Editor.qss`。它包含 Asset Browser、Component Palette、Prefab 属性覆盖提示等规则。`O/Core/QtEditorApplication.cpp:229,257–268` 设置原应用图标、加载翻译和过滤器。
- 当前 `Code/Editor/crossengineeditor_files.cmake:11,110` 仅列材质 schema 和 Inspector 的 QRC。`C/Application/CrossEngineEditorApplication.cpp:102–119,234–250` 使用另一枚图标，初始化全局主题和标题栏。主窗自身样式长度实测为 0。原版 `editor_files.cmake` 和 `editor_lib_files.cmake` 所列 9 份 QRC 共 292 条，去重后 291 个 Qt 路径，当前 Null 进程可读取 **0 个**。包括 `:/Assets/Editor/Style/Editor.qss`、`:/Application/res/o3de_editor.ico`、`:/Icons/Eye.svg`。本阶段先验收主窗和已迁窗口引用的资源。延后工具的专用资源仍保留清单，缺少这些路径不单独阻断本阶段。[逐项核查](Docs/SandboxReview/resources.csv)
- `C/Application/CrossEngineEditorApplication.cpp:520–540` 仅给 EngineNodeComponent 返回通用实体图标。原版 `SandboxIntegration.cpp:699–819` 解析组件反射属性和隐藏规则。恢复原始图标和属性解析时，应拆出对特定引擎图像产品的转换。QRC 可以单独编译，取用原版 ICO 不需要链接整套 EditorLib。
- 按 QRC 所在目录解析相对路径并去重，292 条对应 **290 个源文件**。独立树现有 `Style/resources.qrc` 及其 3 份 QSS，尚缺 **8 份 QRC、287 个源文件**。首批另迁 `MainWindow.qrc` 的 168 个源文件（169 个 URL），两份 QRC 合计 172 个 URL。其余 7 份随窗口迁入。ADS 标签与标题栏还要核对实际 Qt 类名、状态和选择器。

### P0-4　通用菜单、工具栏与原版动作协议尚未对齐

原版 `O/Core/EditorActionsHandler.cpp:1803–1997,1999–2027` 绑定 File、Edit、Game、Tools、View、Help，注册 Tools 和 Play Controls 工具栏。当前 `C/Window/CeeActionsHandler.cpp:380–488` 复用部分菜单 ID，省去 Game，改用自有命令。`C/Window/EditorMainWindow.cpp:1262–1289` 直接构造 Main 工具栏，含新建、打开、保存、撤销、重做。工作区、快捷键编辑和命令面板应当作为扩展保留，不能取代原菜单与布局操作。

从原版 `AddActionToMenu` 第二参数直接写出的字符串抽取 44 个不同动作 ID，包含子菜单和上下文菜单。逐个调用当前进程 `ActionManagerInterface::IsActionRegistered`，结果 **0/44**。另测 CEE 的新建、打开、保存、撤销、重做 ID，**5/5** 已注册。此结果衡量原 ID 兼容性，不能解释为 44 项功能全部不存在。首批对照的原版 ID 为 `o3de.action.file.new`、`o3de.action.file.open`、`o3de.action.file.save`、`o3de.action.edit.undo` 和 `o3de.action.edit.redo`。这五个标识在当前进程中均未注册。动态 ID 和延迟填充的内容另验，强依赖项按第 4 节处理。[动作、菜单和原始行号](Docs/SandboxReview/actions.csv)

**决定。** 修改 `C/Window/CeeActionIds.h`、`CeeActionsHandler.cpp` 和全部通用调用方，直接采用原版同语义 ID。`HotKeys` 中旧键只迁移一次，不双注册。CEE 专属工作区扩展、命令面板和材质动作保留独立标识。原版布局重置与加载用户工作区分开。

### P0-5　场景撤销被硬编码关闭，实体创建语义不同

1. `C/Window/CeeActionsHandler.cpp:174–203` 给场景 Undo、Redo 安装恒为 false 的回调。即使撤销栈有记录，主菜单这两个入口也不会启用。材质文档在 `EditorMainWindow.cpp:320–353` 使用单独的文档撤销接口。`C/Application/EntityMirrorBridge.cpp:91–115` 刷新会销毁带 EngineNodeComponent 的镜像再同步。直接打开按钮可能让旧命令引用失效对象，必须先验证原生对象身份、父子关系和重做结果。
2. 原版 `O/Plugins/ComponentEntityEditorPlugin/SandboxIntegration.cpp:429–454` 传递父节点并实现创建子节点。当前 `C/Application/CrossEngineEditorApplication.cpp:484–490` 忽略 parentId，且未覆盖 `CreateNewEntityAsChild`，框架默认返回无效 ID。`C/Window/EditorMainWindow.cpp:604–621` 调用 CreateObject 后必定标脏。Null 实现 `C/Backends/NullBackend.cpp:93–96` 返回无效 ID 且不创建对象。本次在空白 Null 会话调用一次 `EditorRequests::CreateNewEntity`，得到无效 ID，标题增加星号，关闭时弹出未保存场景确认框。[实际记录](Docs/SandboxReview/session.txt)
3. **A6 先修结果与父子关系。** 后端应区分拒绝、原生对象已创建待镜像、已取得有效对象。`C/Backends/LubanBackend.cpp:258–265` 将父键固定为 0，丢弃运行时 `Create` 的返回值，总是返回无效编辑器 ID。rbfx 也有延迟镜像语义。只检查 `IsValid()` 会误判。同步修改所有实现和调用点，不能把不支持的子节点创建退化为根节点创建。失败不得清除已有脏状态。
4. **B1/B2 再开放回放。** `C/BackendAPI/IEntityMirror.h:71–83` 的变换、属性和删除通知返回 `void`，无法证明执行成功。先有文档与原生对象稳定键、可确认的写入和反向操作，再分别放开属性与变换、创建与删除及换父。复用 AzToolsFramework 的 `UndoSystem::URSequencePoint`，禁止仅靠 AZ 快照或旧指针回放。A 阶段验证禁用、焦点隔离和失败分支，B 阶段验证真实撤销、重做和独立重开。

### P0-6　资产窗口与资源选择没有恢复原版流程

- `O/AzAssetBrowser/AzAssetBrowserWindow.cpp:298–309,543–555,732–780,1061` 组织树、列表、缩略图、表格、收藏和预览。`C/Window/CeeAssetBrowserPanel.cpp:160–201,227–265` 正确复用了 Model、FilterModel、SearchWidget 和 TreeView，但强制关闭新列表模式，自行组装搜索、刷新、树和后端条目。本阶段恢复通用窗口、筛选、收藏和选择流程。缩略图与预览按已接入的数据源验证，O3DE 专用资产产品见第 4 节。
- `O/Plugins/ComponentEntityEditorPlugin/SandboxIntegration.cpp:892–895` 将选择模型传给 PickAssets。`C/Application/CrossEngineEditorApplication.cpp:460–467` 忽略选择模型，仅显示面板。依赖该请求的属性选择器缺少筛选、接受和回填这条路径。
- `O/AzAssetBrowser/AzAssetBrowserWindow.cpp:111–114,856,980` 需要共享模型和 `AzAssetBrowserRequestHandler::OpenWithOS`。此外，窗口第 502 行调用 `AzAssetBrowserMultiWindow`，其实现第 11、30–43、65 行直接依赖 `QtViewPaneManager`，多窗口须改接 ADS。仅去掉 `EditorDefs.h` 或再替换系统打开分支仍不够。`C/Window/CeeAssetBrowserPanel.cpp:160–181` 把模型生命周期绑在面板上。复用现有 `CeeRootEntry/CeeFolderEntry/CeeSourceEntry`，把模型和刷新上移，单一处理器实现 `AssetBrowserBus.h:69–91` 的**全部四个纯虚方法**。除 R3 列出的 `GetAssetBrowserModel`、`AreEntriesReady`、`PickAssets`，还要实现 `GetStyledBusyLabel`，`Views/EntryDelegate.cpp:195` 会请求它。沿用 `AssetPickerDialog` 并验证业务调用，不启动原版依赖资产数据库的组件。
- `AzToolsFramework/UI/PropertyEditor/PropertyAssetCtrl.cpp:854–888` 要求产品类型与有效 ID。当前文件路径可以支持源文件选择，不能伪造产品。分别验证接受、取消、过滤、刷新与对象生命周期。
- 独立 `AzCore/AzCore/Settings/SettingsRegistryMergeUtils.cpp:624–630,1028–1042` 将框架项目根定到程序目录。`C/Backends/NullBackend.cpp:121–151,167–175` 直接枚举这个根。首启截图中可见 AzCore.dll、Qt DLL 和编辑器程序。该结果只针对 Null。应分离宿主资源定位和可浏览的项目内容，无项目时显示空状态。 `C/Window/EditorMainWindow.cpp:1604–1635` 还将自动保存写到程序旁。保留框架启动检查，分离可写目录并在只读安装副本验证。

### P1　本阶段其余通用编辑界面

| 范围 | 原版入口 | 当前差异和本阶段目标 |
| --- | --- | --- |
| 视口与编辑模式 | `O/EditorViewportWidget.cpp:82–85,801,895`、`ViewportTitleDlg.cpp:21,40–45`、`LayoutWnd.cpp:253–385` | 在 `C/Window/EditorMainWindow.cpp:402–417,432–546` 的单视口标题栏恢复通用编辑模式、吸附、相机与快捷键。保留 Blender / Unreal 操作柄选项。实测选取和拖动，按第 4 节拆分多视口和引擎叠层 |
| Console 与状态栏 | `O/Controls/ConsoleSCB.cpp:175–226,413–427`、`MainWindow.cpp:311,465–470` | `C/Window/EditorMainWindow.cpp:227–243,550–563` 使用日志面板和项目、后端标签。恢复控制台界面、日志、输入和已有命令的执行与补全，状态栏显示现有服务的真实状态 |
| 首选项与键位 | `O/EditorPreferencesDialog.cpp:69–75,175–191,315–329`、`CustomizeKeyboardDialog.cpp` | `C/Window/CeePreferencesDialog.cpp:92–117` 为 General / Shortcuts 两页。恢复通用设置页、搜索、应用与取消、键位持久化和扩展入口。只有具备相应服务的设置项才可操作 |
| 标准窗口和工具 | `O/MainWindow.cpp:691–709`、`O/Plugins` | 从 RegisterStdViewClasses 和 NotifyRegisterViews 追踪每个工具。如错误报告、设置管理、Asset Editor 和画笔设置，按工厂、服务、菜单与实际操作逐项评估。能独立迁入的编辑逻辑留在本阶段，缺少服务的部分按下表登记 |

## 4. 后续服务与原生后端风险

以下按当前源码中的调用点界定范围。后续规划不等于决定重新接入旧引擎。能否由已有后端或通用编辑服务接替，需要逐项评估。原版已按条件注册的工具，没有服务时可以不注册。

| 入口与证据 | 本阶段保留或验证 | 延后部分及重新纳入条件 |
| --- | --- | --- |
| Track View，`O/TrackView/TrackViewDialog.cpp:107–121` | 保留工具注册机制和资源来源。原版先查询 `IMovieSystem`，有服务才注册窗口 | 序列编辑、播放和与场景的同步。待有可用的动画序列服务和测试场景再验收 |
| Python Scripts，`O/Dialogs/PythonScriptsDialog.cpp:46–53` | 原版检查 `EditorPythonRunnerRequestBus::HasHandlers()`。验证无处理器时不出现不可执行入口 | 脚本发现和运行。待编辑器脚本服务接入。构建时使用的 Python 解释器不提供此服务 |
| Game 与 Play Controls，`O/Core/EditorActionsHandler.cpp:911–1009,1999–2027` | 保留原菜单和工具栏组织，将当前后端已支持的命令接入相应入口 | O3DE 游戏模式、模拟、玩家与相机同步等需要 GetGameEngine 的行为，待有对应运行时及启动、停止、回到编辑态的验证方案 |
| Console、CVar 与连接状态，`O/Controls/ConsoleSCB.cpp:175–226,597–661`、`O/MainWindow.cpp:135–166,465–470` | 保留通用控制台、日志和状态显示。未连接与不可用状态应清楚 | 依赖旧 IConsole 的命令、变量读写和 O3DE 资产处理器连接详情，待各自服务接入 |
| 视口及图像产品，`O/EditorViewportWidget.cpp:82–85,801`、`O/Plugins/ComponentEntityEditorPlugin/SandboxIntegration.cpp:783–825` | 保留编辑交互、组件反射、Qt 图标及已能独立运行的 ViewportUi 控件 | 需要 Atom 视口上下文、ViewportInfoDisplay、引擎模式反馈或 StreamingImage 的部分待有等价服务后接入 |
| 多视口，`O/LayoutWnd.cpp`、`C/BackendAPI/ISceneRenderer.h` | ADS 工具窗布局、单中心视口和跨屏重绑 | 当前渲染接口缺少多表面标识，待有多表面生命周期、多相机、独立输入和拾取契约 |
| 资产产品，`AzToolsFramework/AssetBrowser/AssetBrowserComponent.cpp` | 文件枚举、筛选、选择、已有后端缩略图和预览 | AssetDatabase、Asset Processor 产品索引、依赖产品 ID 的回填和预览待有真实提供方及类型校验 |

后续发现其他强依赖时，记录窗口、源码位置、缺失服务、仍可运行的部分和恢复条件。依赖不明标待核对，不能整窗延期。

### 承接 `review_new_editor_gpt.md` 第 4、7 节

| 风险 | 本次裁决 | 解除条件 |
| --- | --- | --- |
| 壳 Prefab 误写、剪切失败丢对象、镜像反馈、自动保存路径 | A1、A6 保护已有入口。不能安全保存的格式禁止覆盖和不安全的自动保存 | 测无效加载、复制失败、只读、磁盘写失败和同名项目，原件与历史不被误改 |
| 身份、撤销与场景归属 | A6 建立结果与路由，B1、B2 验证原生事务 | 跨刷新能重新绑定或显式失效。编辑、撤销、重做、保存、独立读回一致 |
| Filament 多场景与未匹配节点，Godot owner 和 ResourceSaver，rbfx VFS 与关闭重入 | 不阻断无关的壳层验收，阻断相应后端的可写或发布声明 | 按执行方案第 5 节的反例逐一复测，覆盖表面重绑和正常退出 |
| `--engine=o3de` 与 C1 | 当前没有此适配器，按未知引擎返回 2。Null 和工具 Prefab 都不能代表它。现阶段宿主和所有现有后端均不接入 Atom 渲染 | 是否另立 O3DE 适配器由后续范围决策确定。若未来批准 Atom，仅限该适配器内部，不得污染宿主或再启动 ToolsApplication、Qt 消息循环 |

## 5. 结论如何进入执行方案

1. A0 固定源码与测试基线。A1 分离三类目录。A2 编入首批 QRC。A3 验证共享模型和选择器，A4 以测试面板验证通知、样式、ADS 和恢复。随后接入原版资产窗口及其他通用面板。
2. A5 统一主菜单、工具栏和命令。A6 验证操作结果、父子关系和焦点。A7 用完整构建的 Null 与真实样本验证，允许签收主窗和基础契约。
3. B1、B2 在具备身份和回放保证的后端验收撤销。B3 补通用工具，B4 做实际输入和持久化往返。强依赖与每个后端的未验证项单列。执行步骤、停用条件和命令见 [最终方案](cee_independent.md)。

## 6. 复核方法与边界

- 本次合并更新复审与执行方案。核对了本地源码、资源引用和测试配置，以已有 `build/windows` 运行 `session` 及 `Scripts/check_no_atom.ps1`，两项通过。没有重新构建宿主或重新采集截图。下述界面数据沿用前次临时观察程序的结果。本机已有的 `Editor.exe` 和 `EditorLib.dll` 文件日期为 2026-08-14，现有构建缓存 `LY_PROJECTS` 为空，未把它们作为 12 月同版本的运行基准。没有运行历史 Qt 5 编辑器，也未完成两侧同条件的截图对照、混合 DPI 测试或历史布局文件导入试验。
- [观察代码](Docs/SandboxReview/observe.cpp.txt) 在 `build/review` 临时运行目录中替代 `CeeDocumentTests.obj` 重新链接，产物与正式应用程序不同。其余宿主对象和五个框架 DLL 取自 `build/windows` 的 profile 产物。使用独立桌面、空白 INI 设置、Qt 6.11.1、Null 后端，主窗 1600 × 900 逻辑像素，设备像素比 1.5。通过 QWidget 抓取初始窗口，随后探测面板、动作、Qt 资源并尝试一次空场景创建。测试仅丢弃该临时会话的空场景。首次处理关闭弹框时观察器没有找到消息框，改为枚举测试进程中的可见消息框后复测，获得确认框内容并正常退出。
- [运行记录](Docs/SandboxReview/runtime.txt) 第 1–14 行为资源与样式，第 15–93 行为菜单、工具栏和控件，第 94–95 行为面板调用，第 96–144 行为动作，其后为资源全表和创建结果。复现时将 `resources.csv` 中 Qt URL 列按原顺序逐行写入临时目录的 `upstream-paths.txt`，使用全新的测试设置目录。观察代码只用于空白测试副本。
- 本次没有对 Godot、Filament、Luban 或 rbfx 的场景写回、视觉、性能进行新验收。原迁移记录中的会话通过与此处的编辑器验收相互独立。不要将某个 Null 特有问题外推到其他引擎，也不能从基础框架存在推断应用层功能已接通。
