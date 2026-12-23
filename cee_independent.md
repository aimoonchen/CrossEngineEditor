# CrossEngineEditor 独立迁移执行方案

2026-12-23 · Windows x64 · Qt 6.11 · 实施主树 `G:/CrossEngineEditor`

**目标是让用户打开 CEE 就能按原版 O3DE Sandbox 的方式工作。** 主窗、默认布局、菜单与快捷键、通用面板、视口操作、编辑流程、Qt 样式、字体、图标和依赖的公共模块都按原版核对。渲染和原生场景交给选中的后端。继续采用 CEE 已落地的 Qt 6.11、AzQtComponents、Qt Advanced Docking System（ADS）及 ActionManager。缺少专用引擎服务的功能按第 5 节单列。

**迁移前基线**　独立主程序和五个框架已有可运行版本。原版面板注册探针未调用工厂，原版菜单直接引用的 44 个动作 ID 注册了 0 个，291 个 Qt 资源路径可读 0 个，Null 创建失败仍标脏。以上来自前次临时观测程序。实施进度以第 0.1 节和实际验证结果为准。依据见 [合并复审与逐项取舍](cee_independent_review.md)、[首启截图](Docs/SandboxReview/cee-null.png) 和 [运行记录](Docs/SandboxReview/runtime.txt)。

## 0. AI 执行入口与续做记录

**本文件是独立迁移方案与进度的唯一维护入口。** 下次会话使用 [prompt.md](prompt.md)。先按 0.1 核对 Git、构建和最新证据，再按 0.4 推进里程碑二。本期仅做 Luban 后端生产化，交付版须默认启动 Luban。若从 `G:/o3de/cee_independent.md` 进入，先打开 `G:/CrossEngineEditor/cee_independent.md`。收到实施指令后直接修改代码、构建、测试并记录结果。用户仅要求评审、答疑或改文档时，按该次要求执行。

**保留现有 `G:/CrossEngineEditor`，在原目录增量迁移。** 不删除或重建项目，不重新导入整个 Gem。保留五个公共框架、独立 CMake、Qt 6.11、ADS、后端和材质编辑器。在现有主窗上分步改造 `EditorMainWindow`、`ViewPaneRegistry`、`CeeActionsHandler`。原版通用源码可解耦时，优先同路径迁入并替换简化实现。先验证既有跨引擎功能，再移除被替代的代码。

### 0.1 每次进入先确认现场

```powershell
Set-Location -LiteralPath G:/CrossEngineEditor -ErrorAction Stop
git rev-parse --show-toplevel
git status --short --branch
git branch --list
git tag --list baseline-independent milestone-1-sandbox-parity
git log -1 --oneline milestone-1-sandbox-parity
git log -6 --oneline --all
git check-ignore -v build/windows 3rdParty/packages CMakeUserPresets.json
```

核对仓库根、分支、标签、已有提交和未提交改动。对照下表、代码、测试日志确定最早尚未通过且可执行的步骤。保留用户改动和上次未完成的实现。记录与现场冲突时先核实，缺验证就补测，已通过且未受影响的工作不重复实施。

| 记录项 | 当前状态（下次执行时原位更新） |
| --- | --- |
| 最近核对 | 2026-12-23，`G:/CrossEngineEditor`，`feature/sandbox-parity`，进入时 `67505d6` 干净。保留 `baseline-independent`、`milestone-1-sandbox-parity`。Qt 6.11.1、VS 18 x64。`G:/o3de`、Qt 源码和 `I:/luban` 只读，交付 SDK 使用本树内匹配副本。 |
| 已验收任务 | 0.2、A0 `4efd2bb`、A1 宿主与路径 `b165848`、A2 首批资源 `8c4a1de`、A3 共享模型和资产窗口 `af134c6`、`902c450`、A4 面板和布局 `4630c12`、`1781378`、`8d7f824`、`964c32b`。A5 键位迁移 `9e43f6c`，菜单 `ff04e5b`，历史路由 `145351f`、`d8a0224`。A6 创建删除、契约、属性与变换、延迟同步 `2321f01`、`dbccef1`、`22c77a8`、`3911fc7`。A7 自动回归 `8f1151c`，三档缩放 `140dfd4`。B1–B2 Luban 快照、回放、子树 `3594809`、`2897e69`、`8581638`。B3 通用界面 `a390fcc`、`7954ba3`、`282da55`、`4fa23f7`、`f2f33e2`、`3ab2930`、`e73bb1c`，A2 图标 `094b831`。B4 只读重读 `6cc2f7c`，Godot 材质 `e7dbe80`，Luban 格式保护 `a4282cf`。B3 拾取与去重 `6053c8a`，B1 Esc `6956f54`，B4 扩展冒烟 `0253338`、锁定与恢复副本 `15ed4b3`、双屏各 20 轮 `b8dbb1d`。B1 部分回放修复 `b44b8a3`。上轮回归 Null 11/11，原生 14/14。本轮详见下行。 |
| 034ab4c 及此前收尾证据 | 依次为 F5 `8d319c9`、F3 `a83e9a1`、F6 `bffbe1b`、B1 性能 `f4b7d0e`、F7 `75bc1e7`、F1 `9c47ae4`、F2 `8119e86`、F4 `d734626`、F8 [验收报告与后端清单](Docs/SandboxReview/M1/acceptance.md)。各项通过范围见 6.3 顶部，本次提交用 `git log --oneline 07d937a..HEAD` 查找。 |
| 进行中与下一步 | 本期已收尾。M1 `66d7a5e`，M2-1 `97b32f9`、M2-2 `5d94386`、M2-3 `8785780`、M2-4 `9c5b1a3`、M2-5 通过，验收提交用 `git log -1 --oneline --grep=^M2-5` 查询。默认启动 `build/m2-native/bin/profile/CrossEngineEditor.exe`。无未完成的本期必验项，不自动扩大后端或写入范围。 |
| F6 双屏 | 2026-12-23 用户取消运行中物理断屏、断电验收，不执行。系统 150% / 200% 和 Qt 指定 100% / 200% 均验证双向标题栏拖动、Inspector 跨屏拖靠、坐标与焦点、越界恢复、重启。详见 6.3。 |
| 验证证据与阻塞 | [M1 验收报告](Docs/SandboxReview/M1/acceptance.md) 和 [M2 验收报告](Docs/SandboxReview/M2/acceptance.md)。M2 见 6.3 和各树 `evidence/M2/round1`。Null 13/13、原生 19/19，零跳过。十万节点完整重建 56.77 秒，未承诺大场景实时性。历史 Manual3 留存。 |
| Luban 引擎支持 | 无已确认需用户补齐的引擎能力。`7a0562f` 同父排序由 CEE 通过队列解除再挂回复原。材质导入、物理射线 API 存在，当前可写场景没有这两类组件。现有样例工程未找到场景产品，使用 SDK 构造场景并保留真实工程资产，详见 6.3。 |

### 0.2 首次实施先保存现状

1. **仅首次建立基线。** 若没有提交，先检查 `.gitignore`、`git ls-files --others --exclude-standard` 和 `git ls-files --others --ignored --exclude-standard -- Code Assets External Registry Scripts TestAssets Docs cmake`。核对源码、资源、许可、构建脚本、测试和文档，检查嵌套忽略规则是否遗漏构建必需文件。按审核后的路径执行 `git add -- <路径>`，用 `git diff --cached --stat` 和 `git diff --cached --name-status` 复核。只纳入当前独立项目的基线，不混入无关文件、个人配置和构建产物。
2. **保存本地基线。** 在空历史的 `main` 上提交 `git commit -m "Baseline independent CrossEngineEditor before Sandbox migration"`。核实提交成功后，依次执行 `git tag baseline-independent HEAD`、`git switch -c feature/sandbox-parity baseline-independent`。标签只记录迁移前现状，无需先修复 A0 测出的缺陷。
3. **恢复已有进度。** 有历史时保留原提交。缺标签时先从历史确认迁移前的提交，再为该提交补标签。已有标签不得移动。已有实施分支时核对其历史和工作区，继续原分支，不从标签重建。若仅有标签，先检查有无后续实施提交，确保保留后续工作再建分支。切换会覆盖本地改动时先保留现场。不得强制切换、清空工作树、重写历史或自动推送。
4. **保留基准环境。** `build/windows` 的可运行程序、`build/logs`、`build/review`、`build/samples`、`Docs/SandboxReview` 和原有构建目录保留供比对。`3rdParty` 依赖与 SDK 快照、`CMakeUserPresets.json` 保留在本机。Git 标签不包含被忽略的内容，不能代替这些文件的备份。

### 0.3 实施、验证与交接

- **隔离构建。** 首次分别用 `build/sandbox-null`、`build/sandbox-native`，需要 rbfx 时用 `build/sandbox-engines`。后续复用已核实的同配置目录做增量构建。缓存来源、Qt 或 SDK 不匹配时另建目录并记录。第 6 节命令显式指定新目录，避免默认预设或脚本写回旧目录。
- **按任务连续推进。** 依第 1 节顺序执行，先复现问题，再做最小可验证修改并重跑相关测试。A3 的窗口接入按 A4 的明确依赖交叉完成。某项受阻时记录失败命令、原因和未过条件，继续不依赖它的任务。不得因单个后端不可用而停下其余通用工作。
- **通过后分步提交。** 每个可独立验收的任务通过后，更新 0.1 表，复核差异并在实施分支按任务单独提交，仅纳入本次改动。提交标题以任务号开头，例如 `A1 Separate host, project and user paths`。A7、B4 分别做阶段回归。未通过项保留现场，不能标记完成。用户另有提交要求时按用户要求执行。
- **交接可直接续做。** 每次停止前更新 0.1 表，写明日期、分支、已通过的任务号、正在修改的文件与剩余问题、实际运行的命令和结果、日志路径以及下一步具体操作。已有提交可填短哈希，本次提交按任务号从 Git 查找。报告本次实际变更和未验证项。无需为每个任务重新请求开工指令。

### 0.4 已确认的收尾顺序与两个里程碑

**里程碑一已通过。** 下表保留通用编辑器的验收依据。Luban 场景和 Godot `StandardMaterial3D` 是当时的真实样本。仅在改动影响已有能力时复测相应路径。

| 顺序 | 任务 | 操作与验收依据 |
| --- | --- | --- |
| 1 | F5 异常保护 | 在临时副本上从 Luban 保存失败用例开始。用受控故障注入或隔离的限额测试卷模拟空间不足，再测提交中断及原生回滚本身失败。核对原件、恢复副本、实际场景、选择、历史、脏状态与重试结果。不要填满工作盘。 |
| 2 | F3 真实交互 | 以鼠标和键盘操作 Outliner 拖放换父、系统剪贴板剪切复制粘贴、移动旋转缩放、吸附和 Esc。检查菜单、工具栏、热键及焦点切换，每次操作只产生一条预期命令。区分 Qt 合成事件与实际输入。 |
| 3 | F6 布局恢复 | 在已有双屏测试上补浮窗越界、混合 DPI 拖放及重启恢复，验证窗口可达、焦点、拾取和输入坐标。2026-12-23 用户取消实机断屏、断电测试及验收要求，保留模拟越界回归。 |
| 4 | B1 性能测量 | 用可丢弃的 1,000、10,000、100,000 节点场景逐级测量，记录连续 100 次编辑的内存增长及拖动、撤销、重做、镜像重建耗时。记录实测可达规模与限制，据数据决定是否优化快照或限制历史。 |
| 5 | F7 动作、资源与窗口 | 复核 `Docs/SandboxReview/actions-cee.csv` 的 44 项及动态入口，逐条核实禁用原因。按 A2、B3 和第 4 节核对资源归属、实际操作和关闭重开，补齐已有服务可支持的通用功能。 |
| 6 | F1 原版基准 | 按用户最新确认使用官方 Qt 5.15 系列发布版，独立展开并核对发布来源、与 `359c297830` 的关系和实际加载的 Qt。保持 `G:/o3de` 只读。缺样本时保留 F2 原版对照待验，继续 F4 和可执行的回归。 |
| 7 | F2 界面对照 | 按 6.3 固定语言、字体、空设置和窗口尺寸，对照 100%、150%、200% 及混合 DPI 下的首启布局、样式、图标、工具栏、浮窗、资产选择、材质与重启。归档成对截图、差异及修复复测结果。 |
| 8 | F4 编辑往返 | 按 A6、B1、B2 用 Luban 样本实际完成建子节点、改属性、移动、换父、复制、删除、逐步撤销重做，再测取消关闭、保存失败及重试。退出后用独立进程重读核对。按 B4 复核 Godot 材质创建、预览、撤销、保存与重开。 |
| 9 | F8 最终验收 | 按第 6 节完成 Null 和原生全量回归、依赖检查、只读搬迁及后端冒烟。归档验收报告和后端能力清单，分列通过、失败、缺服务后置和未验证项。仅在 A7、B4 均通过后，给验收提交建立本地里程碑标签，不移动已有标签，不自动推送。 |

**里程碑二只做 Luban 生产化。** 2026-12-23 用户确认，本期方案以 Luban 默认启动和第 5.2 节验收通过为收尾条件。保留跨引擎契约、已有后端和显式选择能力。Godot、Filament、rbfx、独立 Diligent 等后端的生产化暂缓，不作为本期前置或验收门槛。第 5.1 节继续后置。

从下表第一项尚未通过且可执行的工作开始。每项按 0.3 先复现、修复、验证，再更新本文 0.1 的进度和 6.3 的证据并独立提交。复用未受影响的证据。遇到引擎阻塞按 5.2 交接，同时继续其他可执行项。

| 顺序 | 任务 | 验收要点 |
| --- | --- | --- |
| M2-1 | 默认启动 Luban | 在含 Luban 的构建中验证无参数启动、只指定工程和场景、显式选引擎、错误参数和启动失败。保留 Null 专用测试构建。 |
| M2-2 | 核对并统一 Luban SDK | 记录 SDK、源码和运行时版本，保留可运行基线。用匹配版本构建、链接、启动并复测原生往返。 |
| M2-3 | 验证 Luban 原生编辑与数据保真 | 对照实际 SDK 和真实样本核清可读、可编辑、可写范围。修复 CEE 接入问题，验证场景编辑、引用、历史与独立读回。 |
| M2-4 | 保存保护与运行稳定性 | 复核失败恢复、自动保存、表面重建、跨屏输入和性能。对变更影响的路径补测。 |
| M2-5 | 最终验收 | 按第 6 节执行 Null 与含 Luban 的原生配置回归、依赖检查、只读搬迁、默认启动和 Luban 实际往返。汇总支持范围、版本、命令、日志、未通过与后置项。仅在必验项全部通过后收尾，保留里程碑一标签，不自动推送。 |

**源码与实际依赖。** 只在 `G:/CrossEngineEditor` 开发。先核对 [Luban 构建配置](Code/Editor/cmake/Luban.cmake) 与当前构建树的 `CMakeCache.txt`，再查对应版本的源码。

| 用途 | 路径与核对方法 |
| --- | --- |
| CEE 适配与测试 | `Code/Editor/Source/Backends/LubanBackend.cpp`、`LubanRuntime.cpp`，以及 [RunLuban.cmake](Code/Editor/Tests/RunLuban.cmake)、[LubanRuntimeTests.cpp](Code/Editor/Tests/LubanRuntimeTests.cpp) |
| Luban 源码及 SDK | 只读参照 `I:/luban`，核对 HEAD 为 `7a0562f`。交付使用 `3rdParty/luban-7a0562f`、其 DiligentCore 与 `build/luban-7a0562f`。原 `sandbox-native` 的 cd2ed21、bb821b7 与 `I:/luban/build/windows-ninja` 只留历史复现。配置时按 6.2 覆盖旧预设。 |
| Qt 与 O3DE | 只读参照 `G:/Qt/6.11.1/Src`、`G:/o3de`。官方界面对照样本在 `I:/CEE-F1-Official-2605`。 |
| 其他只读参考 | `I:/filament`、`I:/godot`、`I:/UnrealEngine`、`I:/rbfx`。按需查阅，不扩大本期生产化范围。 |

## 1. 从哪里开始

| 顺序 | 交付内容 | 通过后可以声明 |
| --- | --- | --- |
| A0 → A1 → A2 | 固定基线与测试入口，分开三类路径，编入原版首批资源 | 资源可部署、可读，程序目录可以只读 |
| A3 → A4 | 先接通共享资产模型和选择器，再验证通知、面板、默认布局与恢复，最后挂原版资产窗口 | 面板扩展和资源选择契约可用 |
| A5 → A6 → A7 | 统一命令，修正编辑结果与文档路由，用 Null 和真实样本验收 | **阶段 A（P0）** 主窗与基础编辑契约通过 |
| B1 → B2 → B3 → B4 | 属性和变换撤销、结构撤销、通用工具、交互与原生读回 | **阶段 B（P1）** 通用编辑层通过，并列明实际通过的后端与格式 |
| M2-1 → M2-5 | Luban 默认启动、SDK、原生写回、数据保真、表面重绑与最终回归 | 本期方案收尾，只对已验证的 Luban 格式和操作声明可用 |

首次完成 0.2 后从 A0 开始，后续按 0.1 续做。上一项的失败用例保留到下一项，禁止为通过测试删除断言。遇到某个引擎缺少能力时隔离该入口，继续做无关的通用工作。A 和 B 均通过才完成本期通用编辑器迁移。场景撤销仍禁用、没有真实后端往返或缺原版界面对照时，明确列出未过项。

### 1.1 基准、归属与构建边界

- `G:/CrossEngineEditor` 是唯一产品开发树。`G:/o3de` 及 `Gems/CrossEngineEditor` 是只读源码参照，按需核对版本后单向复制。原仓库根的同名文档为评审副本，产品不回写 Gem，不使用联接、子模块或 O3DE SDK。旧 `Plan.md`、`Progress.md`、`editor_polish.md` 和各后端迁移记录保留历史上下文。旧决策与本文冲突时，以本文为准。
- **行为基准**按 2026-12-22 用户确认改为官方 Windows O3DE 26.05 的 Qt 5.15 系列预编译版。保留 `359c297830` 作版本核对，不要求精确匹配该提交或 Qt 补丁号。**源码基准**为 `G:/o3de` 的 `8b6d1afa618d44462524d50c91483e2df3f16821` 工作树，包含 Qt 6 升级和 HiDPI 修正。复制前核查未提交差异。Qt 6.11.1 用同套私有头、DLL、插件和 moc/uic/rcc。保留 `AzQtApplication::InitializeDpiScaling`、`WindowDecorationWrapper` 和 Qt 6 事件签名，坐标在 Qt 与渲染边界只换算一次。
- **一套进程服务。** 一个 Qt 事件循环、一个 ToolsApplication、一个选中的后端。换引擎重启。`main.cpp` 保留 `m_loadDynamicModules=false`。宿主与各后端禁止链接或加载 Atom RHI/RPI、CrySystem、旧 EditorLib 或未选引擎运行时。现有材质文档、动态属性和 Inspector 所用 `Vendor/AtomToolsFramework` 子集保留并核查实际依赖。
- **文档归属。** 原生场景由后端读写，AZ 实体、反射和工具 Prefab 承载编辑交互。按 `UsesEditorPrefab()` 分流。原生场景保存失败、无可写路径或未实现保存时，禁止退回壳 Prefab 写盘。材质文档独立处理脏状态、撤销和关闭。
- 下文 `O/` 指 `G:/o3de/Code/Editor/`，`E/` 指独立项目 `Code/Editor/`，`C/` 指 `E/Source/`，`T/` 指 `Code/Framework/AzToolsFramework/AzToolsFramework/`。程序构建、测试与运行只从独立项目开始。只有读取上游与复制源文件时需要原仓库。

### 1.2 源码放置与复用规则

| 源码 | 操作和边界 |
| --- | --- |
| `Code/Framework/{AzCore,AzNetworking,AzFramework,AzQtComponents,AzToolsFramework}` | 已有实体源码副本，继续用上游清单和独立 CMake 目标。保留平台文件、许可证、原有命名空间及公共 API。同步时保护独立启动、Qt 6 和构建适配差异 |
| `Assets/Editor`、`E/Style`、`O/MainWindow.qrc`、`O/AzAssetBrowser`、通用对话框与控件 | 原文件在新树保持相同相对路径、文件名、资源前缀和别名。复制所依赖的头、实现、`.ui`、QRC 及实际文件，保留版权。仅做 Qt 6、去引擎耦合、宿主接线所需的最小改动 |
| `O/MainWindow.cpp`、`Core/EditorActionsHandler.cpp`、`QtViewPaneManager.cpp`、`Plugins/ComponentEntityEditorPlugin` | 核对初始化顺序、对外接口、动作和编辑语义，提取独立可用的源文件。保留 CEE 主窗、ADS 和动作处理器。禁止整体引入 `Legacy::EditorCore`、旧插件或 FancyDocking 管理器 |
| `C/{Application,Window,Viewport,BackendAPI,Backends,MaterialEditor}` | CEE 扩展与适配留在这里。应用管理服务寿命，注册表管理面板，桥接层管理镜像，后端管理场景。主窗组织控件和连接，避免把业务服务全部写进 `EditorMainWindow.cpp` |

新增源码列入 `E/crossengineeditor_files.cmake` 或已有对应目标的清单，由 `E/CMakeLists.txt` 的 `cee_sources`、`cee_qt` 处理。禁止复制生成头、AZ 二进制、旧构建缓存或项目用户数据。每批核对预编译头、传递包含、链接、总线处理器与 DLL 加载。不要仅凭去掉 `EditorDefs.h` 就认定解耦完成。

## 2. 阶段 A 的实施步骤

### A0　复现基线并先放入失败用例

1. 核实 0.2 的基线标签和实施分支后运行第 6.1 节。保留现有 `build/windows` 和 [原始证据](Docs/SandboxReview/runtime.txt)，新建独立构建目录。记录提交、工作树差异、Qt 和 SDK 版本、后端开关、屏幕缩放以及测试样本副本位置。
2. 用 `O/editor_core_files.cmake`、`editor_headers_files.cmake`、`editor_lib_files.cmake`、`editor_files.cmake`、平台清单、插件注册和 `RegisterStdViewClasses` 核对 [文件](Docs/SandboxReview/editor-files.csv)、[动作](Docs/SandboxReview/actions.csv)、[资源](Docs/SandboxReview/resources.csv)。在本批变更里标记源文件与依赖、目标路径、负责服务、对应测试、A/B/后续状态。保留原始 CSV 作为对照，新增结果写入构建目录。
3. 在 `E/Tests/CeeDocumentTests.cpp` 内复用 Qt 进程内断言和定时启动方式，先把 A2–A6 的反例做成可重复测试。事件监听器要在主窗初始化之前连接，计时器只负责读取结果。桌面探针只控制进程与窗口。先验证一个通过通知注册的测试面板和一个最小选择模型，避免一次搬入多个业务窗口后才排查宿主问题。

**出口**　基线 `session`、`documents` 和依赖检查可复现。把已知缺口的预期失败与原有回归测试分开记录，后续实现通过后纳入常规回归。新用例能指出具体缺失的资源、动作、回调、选择结果或失败标脏，不用替换对象文件。现有历史探针只作为输入。

### A1　分开程序资源、工作项目和用户数据

| 位置 | 修改 | 必测 |
| --- | --- | --- |
| 程序目录 | `SettingsRegistryMergeUtils.cpp` 的独立分支保留框架启动用的 EngineRoot、ProjectPath 和 `ToolsApplication::Start` 校验。只读加载 `Assets`、`Registry`、Qt 插件和 QRC。沿用 `CeeDocumentTests.cpp:60–61` 的框架根检查 | 从非程序工作目录和带空格的只读安装副本启动，父目录有其他引擎清单也不影响定位 |
| 工作项目 | `C/Application/CrossEngineEditorApplication.cpp` 已传 `BackendInitParams::m_projectPath`。在 `C/Backends/NullBackend.*` 保存已验证的显式路径，移除 `NullAssetSource::EnumerateRoot` 对框架 ProjectPath 的回退。各后端仍按各自 VFS 和场景规范解析 | 无项目 Null 为空，不扫描程序目录或当前目录。显式有效目录仅显示其内容，不循环跟随目录链接。非法路径有诊断，禁止悄悄改用其他根 |
| 用户数据 | Windows 默认 `%LOCALAPPDATA%/CrossEngineEditor`。在框架合并路径前确定，测试允许新加 `CEE_USER_ROOT` 临时覆盖。核对 `FilePathKey_O3deManifestRootFolder`、ProjectUserPath、CacheProjectRootFolder、CacheRootFolder、ProjectLogPath、写入别名和 `QSettings`。避免给 AzCore 引入 Qt 依赖 | 日志、设置、缓存、恢复副本均可写。原 `Session`、`Workspaces`、`HotKeys` 和偏好设置可读。迁移旧存储前备份，已有新值优先，重复启动不覆盖 |

同步修改 `EditorMainWindow::OnAutosaveTimeout`，按后端、规范项目标识和文档键隔离恢复副本，使用安全文件名并保留真实扩展名。未命名文档用会话内唯一键。自动保存不得改变原路径、保存点或 dirty。后端尚不能独立保存副本时关闭该功能并提示。验证跨项目同名、中文、空格、只读和写失败，程序目录无新增写入，用户目录失效时给出可见错误。

### A2　恢复原版资源与 Qt 6 样式

首批用 `Style/resources.qrc`（已在树中，3 份 QSS）和 `MainWindow.qrc`（需复制，169 个 URL、168 个源文件）。原版 9 份 QRC 共 292 条、291 个不同 URL、290 个实际源文件。独立树基线缺 8 份 QRC 和 287 个文件。`Assets/Editor` 的 452 个磁盘文件单独验证。

下面命令在独立项目根运行。默认只核对源文件与差异，进入 A2 时将 `$apply` 改为 `$true`。只补缺失文件，目标有不同内容时先停下核对。

```powershell
Set-Location G:/CrossEngineEditor
$ErrorActionPreference = 'Stop'
$apply = $false
$from = (Resolve-Path 'G:/o3de/Code/Editor').Path
$to = (Resolve-Path './Code/Editor').Path
$files = foreach ($rel in 'Style/resources.qrc','MainWindow.qrc') {
    $qrc = Join-Path $from $rel
    $qrc
    $xml = [xml][IO.File]::ReadAllText($qrc)
    foreach ($item in $xml.SelectNodes('/RCC/qresource/file')) {
        [IO.Path]::GetFullPath((Join-Path (Split-Path $qrc -Parent) $item.InnerText))
    }
}
$files = @($files | Sort-Object -Unique)
if ($files.Count -ne 173) { throw "请复核资源版本和清单，共 $($files.Count) 项" }
$pending = foreach ($file in $files) {
    if (!$file.StartsWith($from + '\',[StringComparison]::OrdinalIgnoreCase) -or
        !(Test-Path -LiteralPath $file -PathType Leaf)) { throw $file }
    $target = Join-Path $to $file.Substring($from.Length + 1)
    if (!(Test-Path -LiteralPath $target)) {
        [pscustomobject]@{ Source = $file; Target = $target }
    } elseif ((Get-FileHash -LiteralPath $file).Hash -ne (Get-FileHash -LiteralPath $target).Hash) {
        throw "请核对独立树差异 $target"
    }
}
Write-Output "待复制 $(@($pending).Count) 项"
if ($apply) {
    foreach ($entry in $pending) {
        [IO.Directory]::CreateDirectory((Split-Path $entry.Target -Parent)) | Out-Null
        [IO.File]::Copy($entry.Source, $entry.Target, $false)
    }
}
```

1. 将这两份 QRC 加入 `E/crossengineeditor_files.cmake` 的主程序清单，使用已启用的 AUTORCC。保持 `prefix` 和 `alias`。若生成符号或同名资源冲突，给编译单元唯一名称，保持 Qt URL 不变。复查 `E/Style/Editor.qss` 中实际使用的嵌套资源。
2. 在 `C/Application/CrossEngineEditorApplication.cpp` 沿用现有 StyleManager 的全局主题。参照 `O/CryEdit.cpp:1545–1556` 在设置 wrapper 的 guest 后、显示前调用 `StyleManager::addSearchPaths` 注册 `style`、本地样式目录和 `:/Assets/Editor/Style`，再 `setStyleSheet(mainWindow, "style:Editor.qss")`。部署目录缺少源码时必须命中 QRC。恢复主窗 `MainWindow` 对象名或验证等效选择器，保留 A4 的 Dock 键。禁用旧 Qt 5 私有样式补丁。
3. 设置应用及窗口的 `:/Application/res/o3de_editor.ico`，另按 `O/EditorCryEdit.rc` 提取独立 Windows 图标资源并核对资源管理器图标。沿用 Fonts、Icons、Styles、UI 和翻译加载流程。按 `SandboxIntegration.cpp:699–819` 恢复组件反射图标与隐藏规则，缺产品转换时用已有通用图标。
4. 逐项检查 ADS 标签、选中、悬停、禁用、浮窗标题、关闭按钮、分隔条、停靠提示、自动隐藏及工具栏。`QDockWidget` 规则不会自动命中 ADS 的 `QFrame`，按实际 Qt 元对象名、属性和状态在 CEE 样式中补规则。保持原公共样式，避免复制出第二套主题。
5. `Controls/ConsoleSCB.qrc`、`LayoutConfigDialog.qrc`、`LevelFileDialog.qrc`、`NewLevelDialog.qrc`、`StartupLogoDialog.qrc`、`WelcomeScreen/WelcomeScreenDialog.qrc`、`TrackView/TrackViewDialog.qrc` 随对应窗口引入。若已迁窗口先用到其中资源，同批补齐。

**出口**　再次预检应为 0 项。进程内对 291 个 URL 输出 `QFile::exists` 结果，首批 172 个及已迁界面实际依赖必须全部可读。读出 QSS 并核对代表控件的实际显示，ICO 和 `:/Icons/Eye.svg` 的 `QIcon::pixmap` 非空。正常、禁用与高 DPI 状态和可移动部署都要验证。其余路径逐项记录所属窗口。

### A3　让资产窗口、属性选择器与材质工具共享同一个模型

1. 在 `C/Application` 增加由应用持有的 `AssetBrowserComponentRequestBus::Handler`。`T/AssetBrowser/AssetBrowserBus.h:69–91` 要求单处理器。后端初始化成功后、创建面板前接入，先验证无其他提供方。把 `CeeAssetBrowserPanel` 中的 `AssetBrowserModel`、根条目、图标提供者和建树逻辑移到该服务。继续从 `IAssetSource` 构建已有的 `CeeRootEntry`、`CeeFolderEntry`、`CeeSourceEntry`。窗口各自持有代理、筛选和选择状态。不要再启用绑定 AssetDatabase 的 `AssetBrowserComponent`。
2. 先完成下表，再把 `CrossEngineEditorApplication::BrowseForAssets` 改为传递原选择模型和父窗口。以 `AssetPickerDialog` 的实际过滤与接受结果为准，移除只调用 `ShowAssetBrowser` 的替代路径。

| 必须实现的接口 | 行为和断言 |
| --- | --- |
| `GetAssetBrowserModel` | 在挂载代理前设置根。窗口和选择器取得同一模型，关闭、重开面板不销毁它 |
| `AreEntriesReady` | 首次构建前为假，安装有效根后为真，空项目也可就绪。就绪时广播 `OnAssetBrowserComponentReady`。后续刷新使用正确的模型重置通知，保持可恢复的展开、选择和搜索 |
| `PickAssets` | 按原 `AssetSelectionModel&` 调用 `AssetPickerDialog`，保留展示过滤、结果过滤、预选和允许的选择数量。接受后由调用方读回结果。取消或窗口关闭清空本次结果，保持原属性值 |
| `GetStyledBusyLabel` | 同原组件在 GUI 线程创建并持有 `AzQtComponents::StyledBusyLabel`，设置忙状态。覆盖 `Views/EntryDelegate.cpp:195` 的缩略图加载分支 |

3. 处理条目寿命。选择器打开期间排队刷新，调用方消费结果后再换树。收藏按真实项目与稳定文件标识保存，重建后重新定位，不能保留悬空条目指针。复用 `AssetBrowserFavoritesManager` 时检查其 `GetProjectName()` 和缓存，防止固定宿主名导致项目串用。退出时先关选择器、窗口和代理，再断开总线、释放模型与忙碌控件，最后关闭后端。
4. 在 A4 测试面板跑通后，同路径迁入 `O/AzAssetBrowser/AzAssetBrowserWindow.{h,cpp,ui}` 和必要依赖。处理 `EditorDefs.h`、`LyViewPaneNames.h`、生成 UI、注册和两处 `AzAssetBrowserRequestHandler::OpenWithOS`。窗口第 502 行调用 `AzAssetBrowserMultiWindow::OpenNewAssetBrowserWindow`，其实现直接依赖 `QtViewPaneManager`，改用 A4 的 ADS 多实例接口并测试第二窗口。可用 Qt 6 的本地文件打开接口替换系统打开分支，保留 CEE 的材质打开、资源分配和拖放。补齐条目显示路径，验证后移除强制关闭 `ed_useNewAssetBrowserListView` 的逻辑。同一 Dock 只挂一个窗口。过渡面板可用于调试，不能据此签收原版窗口。

**出口**　Null 空态和有文件项目均能打开。用临时项目验证树、列表、表格、缩略图视图切换、刷新、搜索和收藏。通过真实属性或材质路径字段完成筛选、回填、取消及重开。核对 `AssetCompleterModel`，从材质 `PropertyStringBrowseEditCtrl.cpp:270` 经 `Util.cpp:330–381` 的 `GetOpenFilePathsFromDialog` 验证扩展名、预选和返回路径。`T/UI/PropertyEditor/PropertyAssetCtrl.cpp:854–888` 要求产品类型和有效 ID，缺少产品时明确不可选，不把文件路径冒充产品。预览只验已具备数据源的类型。

### A4　接通原版面板契约并恢复 Sandbox 布局

**初始化顺序**　调整 `C/Application/CrossEngineEditorApplication.cpp` 和 `C/Window/EditorMainWindow.cpp`。当前构造函数内执行 `BuildDockPanels` 与 `RestoreSessionLayout`，回调触发时应用可能还没拿到主窗。将注册、创建和恢复拆到赋值后的初始化步骤。

1. 保留构造控件前的 ActionContext 注册，准备 A3 服务、偏好和镜像桥。构造主窗，赋给 `m_mainWindow`，连接 wrapper 与窗口请求，确保 `GetMainWindow` 有效。建立唯一的 `ads::CDockManager` 和可写面板表。
2. 注册内置面板，对照 `O/MainWindow.cpp:691–709`。广播一次 `NotifyRegisterViews`，测试监听器在此注册面板。保存注册描述，此时不强制创建所有内容。
3. 建中心 `ViewportDock`，广播一次 `NotifyCentralWidgetInitialized`。`T/ViewportSelection/EditorInteractionSystemComponent.cpp:123` 会设默认处理器，随后调用 CEE 的 `SetHandler` 安装 `CrossEngineViewportSelection`。按后端是否需要表面执行初始同步。保证首次拾取使用 CEE 处理器。
4. 为所有已注册的可恢复面板和已存实例创建 `CDockWidget`。组装默认态，恢复会话，初始化状态栏与动作处理器，广播一次 `NotifyMainWindowInitialized`。另执行一次 `ActionManagerSystemComponent::TriggerRegistrationNotifications()`，应用键位和动作状态，完成材质服务与样式初始化后显示。依赖材质服务的内容延迟到其可用时创建，并回放当前文档状态。检查 `EnsureMaterialPreviewPanel` 与文档打开回调，避免隐藏面板造成预览失联。
5. 关闭时先处理拒绝关闭和保存，再保存有效布局、停止回调、解除动作和通知、销毁视图，最后释放底层服务。重开面板或切工作区不重复发初始化通知。

**面板接口**　扩展 `C/Window/ViewPaneRegistry.*` 和 `CrossEngineEditorApplication.h/.cpp`，按 `T/API/ToolsApplicationAPI.h:760–787` 实现普通工厂与 `RegisterCustomViewPane` 回调、打开或激活、查找内容、关闭、注销。`ViewPaneOptions` 中 `preferedDockingArea`、`paneRect`、`isDockable`、`saveKeyName`、`isDeletable`、`showInMenu`、`optionalMenuText`、`shortcut`、`showOnToolsToolbar` 和图标要有对应行为。按原版工具注册需求处理多实例。可删除内容按需销毁和重建，关闭被拒时保持原状。注销同步移除菜单、工具栏和快捷键。现有 `ActionManagerInterface` 无逐动作注销接口，动作回调按稳定键重新查注册表，未注册即禁用，不捕获已销毁的面板或插件工厂。重注册复用原动作，迟注册仅更新相关入口。

多实例以面板名和实例键查找内容 `QWidget*`，每个 ADS 容器有唯一稳定 `objectName`。持久实例保存描述，重启按描述重建，固定 Inspector 只在可重新解析对象时恢复绑定。旧 `InstanceViewPane` 需要 `QDockWidget*`，返回 `nullptr` 并记录诊断，无开窗副作用。迁移调用方使用上述内容接口，禁止指针强转或嵌套第二套 Dock。

| 布局场景 | 必须得到的结果 |
| --- | --- |
| 首启或显式恢复出厂布局 | 中央 `ViewportDock`，左 `OutlinerDock`，右 `InspectorDock`。下方 `AssetBrowserDock` 与 `ConsoleDock` 用 `addDockWidgetTabToArea` 合并，激活 Asset Browser。`MaterialInspectorDock`、`MaterialPreviewDock` 已注册且默认关闭，打开材质可正常显示 |
| 正常启动或命名工作区 | 保持六个原有工具 Dock 的键。有效 `Session` 自动恢复，`Workspaces/<name>` 只显式加载，用户的 `Default` 与出厂重置分开。保存主窗几何、ADS 状态、版本和实例清单。旧无清单的 CEE 数据按旧键尝试恢复 |
| 风险与回退 | 修改 `RestoreSessionLayout`、`RestoreWorkspaceLayout` 和 `RestoreWorkspace`。先留默认快照及当前有效快照，检查 `restoreGeometry` 与 `restoreState` 的返回值。ADS 可能跳过未知 Dock，再验证预期实例、可见性、标签和可用屏幕。版本不合、状态损坏、缺必要实例时保留原始数据和诊断，首启回到默认，手动加载失败恢复此前有效布局。退出时不得把失败回退值覆盖到原槽。失联副屏的浮窗移回可见区域 |

**出口**　在 `NotifyRegisterViews` 中注册的测试面板可通过 Tools、快捷键和 `OpenViewPane` 打开。同一实例重复打开只聚焦，查找返回内容，验证隐藏、销毁、取消关闭、注销、重复名、两个实例和固定 Inspector。保存退出再启动，测试缺面板、损坏和版本不匹配。核对三个通知的顺序、次数与选择器，检查原版标签、浮动、拖靠和自动隐藏的差异。最后完成 A3 第 4 步和 A2 的 ADS 样式验收。

### A5　恢复通用动作、菜单、工具栏和键位

对照 `O/Core/EditorActionsHandler.cpp:1803–2027` 修改 `C/Window/CeeActionIds.h`、`CeeActionsHandler.*`、`EditorMainWindow::OnActionManagerReady` 和 `CeePreferencesDialog.cpp`。一个通用命令只注册一次，菜单、工具栏、上下文菜单、命令面板和快捷键引用同一动作。先替换下表常量和引用，再逐项处理 [44 个原版 ID](Docs/SandboxReview/actions.csv)。

| 旧配置键 | 唯一动作 ID | 缺省键 |
| --- | --- | --- |
| `cee.action.file.newLevel` | `o3de.action.file.new` | Ctrl+N |
| `cee.action.file.openLevel` | `o3de.action.file.open` | Ctrl+O |
| `cee.action.file.saveLevel` | `o3de.action.file.save` | Ctrl+S |
| `cee.action.edit.undo` | `o3de.action.edit.undo` | Ctrl+Z |
| `cee.action.edit.redo` | `o3de.action.edit.redo` | Ctrl+Shift+Z |

- 按原始顺序、分隔、图标和排序恢复 File、Edit、Game、Tools、View、Help，以及 Tools、Play Controls 工具栏。恢复新建、打开、最近文件、保存、另存、退出、编辑、面板开关、`view.centerOnSelection`、`layout.save`、`layout.restoreDefault`、首选项与帮助入口。原版动态最近文件、面板动作、上下文菜单另验，不能只遍历字面量。保留 CEE 独有的工作区扩展、命令面板、材质及后端命令的 `cee.action.*`。
- 在读取 `HotKeys` 前一次迁移同语义键。保留原值备份，新键已有用户值时优先，迁移成功后写版本。检测重复绑定，禁止同时注册两套 ID。恢复默认只影响所选项。按选择、文档、焦点、面板和后端能力触发 updater。无服务的常驻命令禁用并说明原因，原版条件工具无服务时不注册。
- 将当前材质工具条的 `QShortcut` 与主窗 Undo/Redo 路由收敛为一个焦点决策。文本编辑器优先本地输入历史，材质面板使用活动文档 UUID，场景只操作当前场景栈。点击菜单或工具按钮时保留此前的编辑目标。没有可用历史时不得跨文档回退。

**出口**　上述 5 个原 ID 注册 5/5，旧 ID 无双重绑定。44 项逐行给出可用、带原因禁用、条件未注册或待完成，通用项不能用缺少 O3DE 渲染服务笼统豁免。验证菜单、工具栏与热键各触发一次，焦点切换不重复执行。使用旧自定义键位重启两次仍保留设置。

### A6　确认原生操作结果，修复父子创建和错误标脏

**先改契约再改调用方。** `C/BackendAPI/IEntityMirror.h` 的 `ObjectSpec` 只有类型、类别、资源路径和变换。新增可选目标父键，约定进入后端创建时使用父级局部变换，世界坐标输入在边界转换，传入 `parentId` 时必须先解析到当前文档的原生对象，明确根与解析失败的区别。`CreateObject` 改为返回有状态的结果，至少包含状态、原生对象键、可选的当前 `AZ::EntityId` 和失败原因。以下名称为拟实现的语义。

| 结果 | 调用方行为 |
| --- | --- |
| `Rejected` | 未改变原生场景。报告错误，保留之前的选择、文档路径、dirty 和历史，不刷新镜像，不产生空命令 |
| `CreatedPendingMirror` | 后端已确认创建，返回可关联的原生键。记录一次变更，等可同步后按键定位，禁止重复创建。同步失败时保留已修改事实，报告并限制进一步修改，允许重试同步 |
| `Created` | 原生对象和当前镜像均有效。按键验证父级和结果，选中新对象。若做过全量刷新，只能返回刷新后重新解析的 ID |

1. 修改 Null、Luban、rbfx、Godot、Filament 的声明、定义和调用点，Diligent 复核委托给 Null 的行为。优先调整现有签名。`DestroyObject`、`OnEditorTransformChanged`、`OnEditorPropertyChanged` 当前为 `void`，增加可核实的已更改、无变化、失败结果或等价原生读回。更改接口时同步编译所有实现，保留 `check_no_atom.ps1` 的契约检查，禁止以改计数掩盖遗漏。
2. 用 Luban 做首个实现。`C/Backends/LubanBackend.cpp:258–265` 目前固定调用 `Create(0, ...)` 并丢弃返回值。改传已解析的父键，核对 `LubanRuntime::Create` 返回的 `EditorNodeId` 和 `Nodes()`。零值表示失败。rbfx 按实际原生创建结果确认待镜像状态，不能以 `EntityId::IsValid()` 推断原生成功。无法确认结果时先关闭相应入口。
3. `CrossEngineEditorApplication` 补齐 `CreateNewEntity`、`CreateNewEntityAsChild`、`CreateNewEntityAtPosition`，对外保留原版签名。同步可完成时返回新 ID，延迟路径明确通知调用方等待定位。将 `EditorMainWindow::CreateEngineEntity`、类型菜单、`EntityMirrorBridge::SpawnAssetAtOrigin`、`EditorViewportWidget` 拖放、Outliner 和快捷键汇入同一操作。复查删除、剪切、粘贴和复制分支的实际结果。复制失败禁止删除。父子同时选中时去重，批处理失败要回滚或明确报告实际变更。
4. 在 `EntityMirrorBridge` 统一抑制由同步或回放引起的反馈。变换、属性写入失败时恢复控件与原生值，写相同值不标脏。只有确认变更才更新标题和动作。新建、切文档、关闭都先处理未保存内容。区分手工保存、另存和恢复副本，只有成功提交的手工保存更新保存点。载入失败保留原文档，可恢复失败显式提示。

**出口**　Null 明确禁用不支持的创建，直接调用 API 仍无星号和关闭弹框，原本已脏时保持脏。验证不存在的父级、拒绝写入、待镜像、延迟失败和实际成功。Luban 样本中从菜单和 Outliner 建子节点，修改属性与局部变换，保存后由新进程读回并核对父键与数值。A 阶段没有原生回放保证的场景 Undo/Redo 保持禁用，材质和文本编辑不受影响。

### A7　阶段 A 验收

- 用第 6 节的完整编译产物执行 Null、搬迁和至少一个实际后端测试，优先 Luban。A0–A6 的出口全部通过。记录原版与 CEE 的界面差异和可复现操作。单独列出尚无服务的功能。
- 只要首启布局、原版主题和图标、面板扩展、选择回填、动作入口、失败保护或真实样本有一项未过，就标 A 未通过。已有编译、会话帧数与临时程序截图不能代签。

## 3. 阶段 B 的实施步骤

### B1　先恢复属性和 Transform 撤销

以 `T/Undo/UndoSystem.h` 的 `URSequencePoint` 和既有 Undo 批次为基础。场景动作先检查文档、原生对象、可逆操作和栈顶有效性。命令保存后端、文档键与代次、稳定原生对象键、属性路径或变换空间以及前后值。不得只存临时 `AZ::EntityId`、裸指针或易失 `nodeHandle`。Luban 先验证持久化的 `scene::EditorNodeId`，只对能经读回保持身份的对象开放。

- 在编辑开始捕获原值，拖动期间预览，释放或确认时提交一次。取消恢复原值，无变化不入栈。排除同一修改由 AZ 快照和原生命令重复入栈。回放通过后端写入并核对结果，再更新镜像、选择、标题与前进后退状态。
- `RefreshFromEngine` 会销毁镜像并重建。刷新后按文档和对象键重新查找，无法绑定则废止相关历史并提示。切文档清理旧历史，未支持撤销的结构修改也须使不安全历史失效。`URSequencePoint::Undo/Redo` 返回 `void`，执行前先校验。运行中失败时终止该批，恢复已执行部分，待退出回调后清理不可用历史，核对原生状态，不能显示虚假成功。
- 验证一次拖动一条记录、改名、布尔值、父级变换下的局部坐标、取消、连续撤销重做、保存点往返、撤销后新分支、刷新和切文档。无法通过时仅禁用该后端与操作组合。

### B2　再恢复结构撤销

基于同一命令系统覆盖创建、删除、复制粘贴和换父。记录子树的原生载荷、稳定键、原父键、兄弟顺序、局部变换、必要引用与选择。后端须能验证并恢复原身份或完整重映射引用。禁止只复原 AZ 外壳。Luban 的现有 `Create` 会分配新键，须先在临时副本验证保留 ID 的原生恢复路径，再承诺删除撤销。拒绝无效父级、循环和无法表示的变换。

**出口**　菜单、快捷键、Outliner 每次仅产生一条业务命令。按“新增子节点 → 改属性 → 移动 → 换父 → 删除 → 逐步撤销 → 逐步重做 → 恢复保留子树的状态 → 保存 → 退出重读”验证对象键、父级、顺序、值和选择。加测同名兄弟、跨刷新、部分失败以及撤销到保存点的 dirty。B1、B2 至少有一个真实后端完整通过。

### B3　恢复剩余通用编辑界面

| 范围与原版参照 | 在 CEE 中实施 | 验收 |
| --- | --- | --- |
| `O/ViewportTitleDlg.cpp`、`EditorViewportWidget.cpp` | 在现有 `BuildViewportHeaderBar` 内恢复通用标题、编辑模式、吸附、相机速度、定位、书签和可独立工作的视口控件。保持一个中心视口，Blender / Unreal 操作柄作为选项 | 实际鼠标拾取、拖动、吸附、相机移动、切模式、焦点回收。只显示一个标题栏 |
| `O/Controls/ConsoleSCB.cpp` 和 `MainStatusBar` | 复用原版控件和资源，接回日志级别、筛选、历史、已有命令与补全。状态栏显示实际选择、项目、后端和连接状态 | 日志可搜索，命令执行一次，缺服务不显示伪连接 |
| `O/EditorPreferencesDialog.cpp`、`CustomizeKeyboardDialog.cpp` | 先审查传递依赖，迁可用设置页、搜索、应用与取消、快捷键冲突和重置。保留 CEE 现有扩展页 | 修改、取消、应用、重启及旧设置升级一致 |
| `O/MainWindow.cpp:691–709` 和插件注册 | 按第 4 节逐个接入工厂、菜单及原始资源 | 各工具至少一次真实操作和关闭重开。仅有空面板不计通过 |

### B4　阶段 B 验收

A 全量回归，B1–B3 均通过，再执行第 6.3 节完整操作与独立重读。给出通用编辑层结果和每个后端的支持范围。材质按文档创建、属性、预览、撤销、取消、保存、关闭、原生重开单独验收。只通过 Null 材质测试不能认定原生材质可靠。

## 4. 标准窗口逐项落位

以 `O/MainWindow.cpp:691–709` 的十项注册为起点，另计插件和事件扩展。下表的条件项先核对实际服务，具备条件即纳入相应阶段。原版无条件注册且当前服务缺失的窗口要保留可用的界面部分并说明受限操作。

| 原版入口 | 执行安排与通过依据 |
| --- | --- |
| `CTrackViewDialog` | 原版先查 `IMovieSystem`。目前后置，待有序列、播放和同步服务再连同 TrackView QRC 验收 |
| `CErrorReportDialog` | B3 复用报告视图和通用错误源，验证筛选、定位或复制。引擎专用报告等待提供方 |
| `CPythonScriptsDialog` | 按 `EditorPythonRunnerRequestBus::HasHandlers` 条件注册，脚本服务可用后验发现与执行 |
| `CScriptTermDialog` | B3 核查现有 `T/PythonTerminal` 的终端与设置。无运行器时禁用执行并说明原因。构建 Python 不能代替编辑器脚本服务 |
| `CConsoleSCB` | A4 注册 Console 标签，B3 恢复日志、输入、历史和补全 |
| `ConsoleVariableEditor` | B3 复用列表和筛选，绑定已提供的可读写变量。依赖旧 IConsole 的部分后置 |
| `CSettingsManagerDialog` | B3 恢复适用设置的导入、导出与错误处理。引擎专用配置不混入 CEE 设置 |
| `AzAssetBrowserWindow` | A3、A4 完成共享模型、选择器、窗口与收藏。核查 `createListenerForShowAssetEditorEvent` 只打开支持的类型 |
| `AssetEditorWindow` | B3 验证反射、可编辑类型和实际写入，复用通用界面。需要产品目录的类型按第 5 节处理 |
| `RegisterPaintBrushSettingsWindow` | B3 复用 `T/PaintBrush`，确认设置请求能取得有效对象后验证修改和通知。绘制需要具体工具提供方 |
| `ComponentEntityEditorPlugin` 及 `NotifyRegisterViews` 扩展 | A4 接回 Outliner、Inspector、固定 Inspector 和测试插件。A6/B1/B2 验选择联动、反射属性、层级与撤销。保留 CEE 材质面板为按需扩展 |

## 5. 后续范围与各后端的通过条件

### 5.1 缺少服务，后续单独规划

- **游戏和资产管线。** 保留 Game 和 Play Controls 的菜单组织。游戏、模拟、音频或连接状态调用需要对应运行时。AssetDatabase、Asset Processor、产品缩略图与依赖产品的预览在具备真实索引、类型和解析服务后再开放。已有后端提供的同类能力照常接入。
- **视口。** `ISceneRenderer` 目前按单表面工作。多视口布局等待多表面、多相机、输入归属及资源回收契约。需要 Atom 上下文、ViewportInfoDisplay、特定编辑模式反馈或 StreamingImage 的功能等待等价服务。独立的 Qt 控件和已有操纵逻辑仍按 B3 验收。
- **兼容性。** 本期保持已有 CEE 工作区和插件源码层可适配的契约。原版 `XmlNodeRef` 布局导入、必须拿到 `QDockWidget*` 的旧插件和旧二进制 ABI 单独评估。只有出现具体兼容需求并具备样本时才扩展，不为此恢复旧运行时。
- **`--engine=o3de`。** 当前未实现，按未知后端验退出码 2。若未来决定立项，再评估 O3DE 适配器和 C1 边界。现方案未授权引入 Atom。若将来允许，只能隔离在该适配器内部，不能给宿主或其他后端增加渲染依赖，也不能二次启动 Qt 或 ToolsApplication。

### 5.2 本期收尾条件，仅 Luban

**默认启动。** 交付版须包含 Luban。在编入 Luban 的编辑器中，双击或不带参数启动，以及只传 `--project`、`--scene` 等参数时，均默认选择 Luban。显式 `--engine` 或兼容参数 `--backend` 优先，保留 `--engine=null` 和其他已编入后端的显式入口。缺值、重复、冲突、未知或不可用的显式选项继续报错并返回 2。Luban 初始化失败要明确报错并释放会话，禁止静默切换后端。专用 Null 构建不引入 Luban 依赖。

从 `Code/Editor/Source/Application/CrossEngineEditorApplication.cpp` 的 `CreateBackendFromCommandLine()` 和 `Scripts/cee_smoke_luban.ps1` 入手。对照无参数、带场景但省略引擎、显式 Luban 和显式 Null 的进程日志。核对实际后端、首帧、镜像、启动和退出次数。无项目时不递归扫描启动目录，不覆盖用户文件。显式启动 Luban 的旧证据不能替代默认启动测试。

**SDK 与数据。** 核对 `Code/Editor/cmake/Luban.cmake`、本机构建缓存、`CeeLubanRuntime.dll` 和 `I:/luban` 的实际版本。按匹配提交核对头、库、工具、生成文件及配套依赖。历史头快照用于复现，发布前用一致版本重建并回归。新产物与证据留在独立项目内，保留原基线。

| 对象 | 当前限制与验证操作 | 通过条件 |
| --- | --- | --- |
| Luban | 首选真实样本。用 `LubanRuntimeTests.cpp` 产生三节点 `.lbp`，覆盖旧文件升级、同名节点、父子、持久键、非正或非均匀缩放、未知组件、损坏输入 | 受支持子集可编辑并由新运行时读回。无法保留的组件或变换明确拒绝，旧文件及当前场景不受损 |
| 编辑与写回 | 对真实工程副本执行创建、改名、改属性、变换、换父、同级排序、复制、删除、撤销重做、保存和重开。核查组件、资产引用和未修改节点 | 逐步核对持久键、父级、顺序、选择、历史、脏状态和原生结果。退出后由独立 Luban 运行时重读。未验证或不能保真的格式禁止覆盖写入 |
| 可靠性 | 针对可写路径验证只读、受控短写、取消、提交中断、保存副本、自动保存与恢复。未保存编辑时跨屏浮动、最小化、重建表面各 20 次，再正常退出 | 保持场景、选择、历史、脏状态和输入映射。重绑不得静默重载场景。失败保留原件或可恢复副本。实际会话启动和关闭各一次，无违规 |

**Luban 引擎支持交接。** `I:/luban` 只读，用户负责补齐引擎实现。先区分 CEE 适配遗漏、SDK 版本不匹配和引擎本身能力不足。前两类在独立项目内处理。查过对应版本的源码、接口和可复现样本后，将已确认的引擎缺口及影响的任务写入本文 0.1，并及时告诉用户。本文 6.3 记录源码与 SDK 版本、最小复现、日志、实际与预期行为、需用户补齐的最小接口或行为、当前保护与复验方法。未查实的只列为待核实。用户补齐后重新核对版本、构建、接入并独立读回，再更新状态。必验项受阻时不得签收，也不停止其他可执行任务。

**证据与边界。** 全部写入测试使用可丢弃副本。区分 Qt 合成事件、Windows 窗口消息、SendInput 和人工操作。优先自动化，剪贴板测试只用非交互窗口站，不改用户剪贴板。屏幕断电和运行中物理断开显示器已取消，不纳入验收。最终在 `Docs/SandboxReview/M2/acceptance.md` 记录实测能力、受限写入、引擎待补、失败、跳过与未验证项。不得用跳过或未验证结果签收。

### 5.3 后续后端储备，暂缓实施

以下保留 `review_new_editor_gpt.md` 第 4、6、7 节和原版独立构建记录中的验证要求。只有将来恢复相应后端生产化时才据此验收。现有自动化回归继续保留，共享代码改动造成的退化仍需修复。

| 对象 | 当前限制与验证操作 | 通过条件 |
| --- | --- | --- |
| Filament | `FilamentBackend.cpp` 核对非活动场景和匹配失败节点。测试两个不相交场景、缺省场景缺失、GLB、同名同变换兄弟、蒙皮、动画、扩展、外部 URI | 打开即保存和仅改一个节点都不丢其他根或引用，无法匹配时禁止误写。完整写入同目录临时文件并独立重解析后提交 |
| Godot | `GodotBackend.cpp` 对照 `I:/godot/scene/main/node.cpp`、`packed_scene.cpp` 和 `resource_saver.cpp`。测试普通子节点与嵌套实例、owner、`res://`、临时扩展名、UID 与依赖 | 用新 Godot 进程加载，新增和修改均保留，实例边界与 UID 未受损，不混用逻辑路径和系统文件路径 |
| rbfx | `RbfxBackend.cpp` 对照 `I:/rbfx/Source/Urho3D/Resource/Resource.cpp`。先全量链接，再测多挂载点、同名资源、只读包、错误场景、XML 格式和中断 | 加载失败不进入可写态。按原 VFS 独立读回，只有预期源文件改变，无编辑器相机污染，无关闭重入崩溃 |
| 所有声明可写的后端 | 覆盖只读、写满、取消、提交中断、保存副本和自动保存。编辑未保存时跨屏浮动、最小化、重建表面各 20 次，再正常退出 | 保持场景、选择、历史、dirty 和输入映射。表面重绑不能静默重载场景。失败保留原件或可恢复副本。选中运行时启动和关闭各一次，无会话违规 |

后续各后端也要按同一版本组合核对 SDK。现有 Filament 头快照仅用于复现，发布前用一致提交重建并回归。rbfx 的指定源文件编译不能替代链接和真实运行。具体快照和开关在附录。

## 6. 执行命令和验收证据

### 6.1 可立即运行的基线命令

本机使用 VS 18 2026 x64 开发者 PowerShell、CMake 4.4.2、MSVC 19.52、Qt 6.11.1、Python 3.14 和 Jinja2。按 `cmake/Dependencies.cmake` 准备包，默认 `3rdParty/packages`，或设置 `CEE_PACKAGES_DIR`。桌面测试需要已登录的 Windows 桌面会话。首次执行用专用测试用户或备份已有设置，A1 实现后为每次测试分配独立的用户根。逐条检查返回码，任一非零先排查对应步骤。

```powershell
Set-Location G:/CrossEngineEditor
cmake --list-presets=all
python -c "import jinja2"
cmake --preset windows -B build/sandbox-null -DCEE_ENABLE_DOCUMENT_TESTS=ON
cmake --build build/sandbox-null --config profile --target CrossEngineEditor --parallel 1
ctest --test-dir build/sandbox-null -C profile --output-on-failure --no-tests=error
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/check_no_atom.ps1 -BuildDir build/sandbox-null
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/cee_smoke_portable.ps1 -BuildDir build/sandbox-null
```

`windows` 在新目录默认不启用原生后端。检查 CMakeCache 中引擎开关，避免误用已增量开启三个后端的 `build/windows`。有效交付要从新目录构建，搬迁副本中验证 AZ DLL、Qt 插件、图标和 Registry 均来自部署目录。原版对照和读上游清单不能成为运行时依赖。

### 6.2 本机真实后端与可编辑样本

被 Git 忽略的 `CMakeUserPresets.json` 提供 `windows-native`（Luban、Godot、Filament、Tracy）和 `windows-engines`（再加 rbfx）。没有本机预设的机器按附录开关准备 SDK。预设原有的构建和测试目录分别是 `build/native` 和 `build/engines`。仅用配置预设读取参数，通过 `-B` 指定新目录，后续构建、CTest、脚本和启动都沿用该目录。

```powershell
Set-Location -LiteralPath G:/CrossEngineEditor -ErrorAction Stop
$nativeBuild = 'build/m2-native'
# 覆盖本机预设的三条旧 SDK 路径。源码副本与配套构建见 6.3 的 M2-2。
$sdkSource = 'G:/CrossEngineEditor/3rdParty/luban-7a0562f'
$sdkBuild = 'G:/CrossEngineEditor/build/luban-7a0562f'
cmake --preset windows-native -B $nativeBuild -DCEE_ENABLE_DOCUMENT_TESTS=ON -DCEE_MSVC_PARALLEL=12 `
    "-DCEE_LUBAN_ROOT=$sdkSource" "-DCEE_LUBAN_PREBUILT=$sdkBuild" `
    "-DCEE_LUBAN_DILIGENT_ROOT=$sdkSource/third_party/DiligentEngine/DiligentCore"
if ($LASTEXITCODE -ne 0) { throw '原生后端配置失败' }
cmake --build $nativeBuild --config profile --target CrossEngineEditor --parallel 1
if ($LASTEXITCODE -ne 0) { throw '原生后端构建失败' }
ctest --test-dir $nativeBuild -C profile --output-on-failure --no-tests=error
if ($LASTEXITCODE -ne 0) { throw '原生构建的 CTest 未通过' }
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/check_no_atom.ps1 -BuildDir $nativeBuild
if ($LASTEXITCODE -ne 0) { throw '依赖检查未通过' }
$nativeBin = (Resolve-Path -LiteralPath "$nativeBuild/bin/profile" -ErrorAction Stop).Path
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/cee_smoke_luban.ps1 -Bin $nativeBin -Documents |
    Tee-Object -Variable smokeOutput
if ($LASTEXITCODE -ne 0) { throw 'Luban 冒烟测试未通过' }
```

`LubanRuntimeTests` 会生成临时 `scene.lbp`，`-Documents` 运行的是 Null 文档测试。下一段在同一 PowerShell 会话中读取本次脚本输出，另取样本副本供交互测试使用。跨会话续做时从本次日志恢复 `$nativeBin` 与样本目录，勿猜测最近的临时目录。要测 rbfx，将配置预设改为 `windows-engines`，同时将 `$nativeBuild` 改为 `build/sandbox-engines`，脚本附加 `-RbfxProject` 指向包含测试场景的项目副本。Godot 和 Filament 可分别附加 `-GodotProject` 和 `-FilamentScene`。

```powershell
$prefix = 'Logs and test product in '
$sampleLine = $smokeOutput | Where-Object { $_.StartsWith($prefix) } | Select-Object -Last 1
if (!$sampleLine) { throw '未找到本次 Luban 测试样本目录，请核对脚本日志' }
$sample = $sampleLine.Substring($prefix.Length).Trim()
$testProject = Join-Path $env:TEMP ("CEE Edit " + [guid]::NewGuid())
New-Item -ItemType Directory -Path $testProject -ErrorAction Stop | Out-Null
Copy-Item -LiteralPath (Join-Path $sample 'scene.lbp') -Destination $testProject -ErrorAction Stop
Write-Output "Luban 测试副本 $testProject"
& (Join-Path $nativeBin 'CrossEngineEditor.exe') --engine=luban "--project=$testProject" --scene=scene.lbp
```

### 6.3 新增断言与人工对照

**M2-5 最终验收通过 · 2026-12-23**　见 [实测范围、限制与复现命令](Docs/SandboxReview/M2/acceptance.md)。按 6.1 用 `windows` 增量构建 `build/sandbox-null`。按 6.2 用 `windows-native` 在独立 `build/m2-native` 先构建不依赖 Luban 的框架，再用匹配路径开启 Luban 并构建完整 `CrossEngineEditor`，两套 profile 均使用 `--parallel 1`。全量 CTest 均加 `-j 2 --output-on-failure --no-tests=error`。Null `M2-null-all.log` 13/13、123.09 秒，原生 `M2-native-all.log` 19/19、134.71 秒，零失败、零跳过。`M2-native-all-last.log` 证实非交互窗口站只复用已核对的 CEE 测试数据，退出后剪贴板和剪切前后产品分别独立读回。Qt 和窗口消息两套 Luban 编辑后分别读回三个相同产品，哈希 `666d51ac41d1…` 和 `fcfd407e2896…`。`-VerifyScene` 再验混合倍率轮原件通过，见 `M2-final-{verify,hashes}.log`。

两套 `Scripts/check_no_atom.ps1` 和 `Scripts/cee_smoke_portable.ps1` 通过，日志前缀 `null-`、`M2-native-`。Null 搬迁 `relocation-e3fcae33…` 未引入 Luban，原生 `relocation-2533c138…` 缺 DLL 时退出 2，恢复本地 DLL 后只读无参数 16 帧。`Scripts/cee_smoke_luban.ps1 -Bin build/m2-native/bin/profile -Documents` 全部通过，`M2-final-launch.log` 和 `cee-luban-4e7b8675…` 的无参数、仅工程、仅场景、工程与场景、显式与兼容 Luban 分别为 10、29、34、30、43、48 帧。PowerShell 合并重定向时会将 SDK 的版本横幅标记为 NativeCommandError，已按实际退出码、逐进程日志和单独重定向的 `M2-final-verify.err` 核实。保留原构建、用户预设和里程碑一标签，无远程推送。

**本机临时文件**　初次复制 SDK 时误带上游构建缓存到 `3rdParty/luban-7a0562f/build`，共 5,235 个文件，约 9.65 GiB。自动审批以策略限制拒绝了目录清理及按哈希仅清理重复文件的操作，均未执行。核对结果在 `m2-native/evidence/M2/round1/temporary-copy-check.csv`，其中 5,233 个与上游文件相同。该目录已忽略，不参与构建、提交和交付。配套 SDK 产物实际在 `build/luban-7a0562f`。

**M2-4 保存保护、表面与性能通过 · 2026-12-23**　按 M2-3 同命令在 `M2-4-stress` 增设 `CEE_WINDOWS_INPUT=1`、`CEE_LUBAN_STRESS=1`，在 `M2-4-mixed` 再设 `CEE_MIXED_DPI=1`、`QT_SCREEN_SCALE_FACTORS=1;2`。LG HDR 4K 与 DELL P2715Q 的系统倍率 1.50/1.50，混合倍率 1.00/2.00。未保存时跨屏移动浮动 Inspector、主窗最小化和销毁重建表面各 20、60 轮，通过每轮重拾取、场景字节、选择、脏状态和可撤销检查，分别 21、61 次 D3D12 ready，含首次。编辑与重开 751/104、1898/92 帧，每进程一次启停、零违规。Windows 消息输入十步重做第七步回到干净保存点，Qt 合成路径七步。取消关闭、保存副本、重复自动保存、只读属性、锁定替换、受控短写、取消提交、失败重试、回放拒绝后恢复均通过。每轮三份文件新进程读回 5 节点，哈希组内一致，`roundtrip.log` 记录 `5c22fca661ee…`、`119771049bbc…` 和 M2-3 对照。两轮均比对真实工程 90 个文件。未执行物理断屏、硬件断电、实际填满磁盘或用户桌面输入。

`Scripts/cee_benchmark_luban.ps1 -BuildDir build/m2-native -Nodes N` 三档均退出 0，见 `M2-4-N.log`、`benchmark-N-*/{host,native}.log`。下表为编辑器实测，单次测量，计时单位毫秒。十万节点完整镜像重建有明显停顿，不能据此保证实时交互。十万节点的原生独立测试保留 200 份快照共 1,680,027,400 字节，100 次编辑 6243.120 毫秒。

| 节点数 | 连续 100 次编辑 | 私有内存增长（字节） | 拖动 10 步 | 撤销 | 重做 | 镜像重建 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 1,000 | 58.440 | 15,568,896 | 1.087 | 1.186 | 1.064 | 95.403 |
| 10,000 | 607.257 | 99,172,352 | 10.873 | 11.888 | 12.694 | 1368.906 |
| 100,000 | 7275.404 | 878,075,904 | 128.144 | 164.542 | 173.187 | 56774.180 |

**M2-3 编辑往返通过 · 2026-12-23**　`build/m2-native/evidence/M2/round1` 的 `framework.log`、`native-{config,build}.log`、`runtime-digests.txt` 记录独立新树和 V4 DLL `D8B48DFAC7CA…`。`ctest -C profile -R '^(luban_formats|session)$'` 2/2。以下命令在 `M2-3-project` 执行，见 `run.log`、`sandbox_Luban.log`、`sandbox_LubanRead.log`。在真实工程副本中加入生成的三节点场景，不把原生生成样本称为上游自带场景。用 Qt 合成事件创建父子、改名与禁用、移动和吸附、换父、复制、删除、逐次撤销重做、保存点与重开，核对选择、持久键、顺序和原生数据。用非场景材质执行打开和覆盖均被拒绝，90 个原有文件逐个比对 SHA256 不变。编辑与重开分别 229、109 帧，均一次启停、零违规。原件五节点独立读回通过，`3ec0e0f9e58b…`。同次宿主含 M2-4 新增保存断言，结果归入下一项。带 `Native undo rollback failed` 的警告为受控的第二次恢复拒绝测试，核对了实际场景与失效历史。

```powershell
$b = 'G:/CrossEngineEditor/build/m2-native'
cmake "-DPROBE=$b/tests/profile/CeeDesktopTests.exe" "-DBIN=$b/bin/profile" "-DFIXTURE=$b/tests/profile/LubanRuntimeTests.exe" -DPROJECT_FIXTURE=I:/luban/samples/hellosteam -DPROTECTED_PRODUCT=.luban/products/win64/2d96269d8742e705_00000000.lbp -P G:/CrossEngineEditor/Code/Editor/Tests/RunLuban.cmake
```

**M2-3 原生格式与样本 · 2026-12-23**　`build/m2-native/evidence/M2/round1` 的 `all-products.log` 记录对 `I:/luban` 只读执行 `rg --files -uu -g '*.lbp' -g '!.git/'` 后读取 LBAP 头偏移 8 的类型。1,788 个产品中 `AssetTraits<SceneData>::Id = 0x05d3e7890511e3a1` 为 0，材质 `0xb3a1291b2bc793ba` 有 380 个。`material-example.log` 的 `hellosteam` 材质 `2d96269d8742e705_00000000.lbp` 有一条依赖。7a0562f 的 `MaterialImporter.h` 从 `.mat.json` 和着色器等资源烘焙，`MaterialSystem.h` 在运行时实例化。`physics/src/Query.cpp:212` 无物理世界时 RayCast 返回空。当前 CEE 未接入上述资源生产流程和碰撞体，保留材质创建禁用与射线无命中。`scene/src/SceneData.cpp` 可跳过未知类型，`Bake.cpp` 只编码已注册组件，未知记录、依赖、块数据不能在该编辑路径保证往返，拒绝读取及覆盖。

`formats-red-formats.log` 第 103 行复现含内嵌 NUL 名称原先未拒绝。改为校验名称和目标产品，加载校验不发布临时场景，更新 DLL 私有接口至 `CreateCeeLubanV4`。`formats-keys-*` 已通过有效中文、非法 UTF-8、零键、部分键、重复键、错误旋转、非正和非均匀缩放、SDK 原生烘焙的未知组件和带依赖引用，拒绝时保留当前场景字节和键。`LubanRuntimeTests --generate`、`--verify` 独立三节点读取成功。

**M2-2 SDK 与原生往返通过 · 2026-12-23**　旧 `luban_scene.lib` 日期 11 月 16 日，哈希 `0321A994…`，无足够信息确认其提交。未沿用旧库。只读核对 `I:/luban` 的 `7a0562f38eaaab658f8a765866ca2c47bbbefb6c`、EnTT `85c6bba0`、SDL `c14d5390`、DiligentEngine `184e0dea`、DiligentCore `3a8e287e` 及 Luban 的 `DiligentCore.patch`。在 CEE 的 `3rdParty/luban-7a0562f` 使用同版本本地副本，构建输出 `build/luban-7a0562f`，不在引擎目录配置。初次复制误带的 `3rdParty/luban-7a0562f/build` 残留不参与构建，清理命令被自动审批拦截。紧接 6.2 的路径变量，在 VS 18 x64 开发环境重建 SDK 用下列命令，之后再执行 CEE 配置。原 `windows-native` 私有预设须用 6.2 显式覆盖旧 SDK 三路径，原样使用将触发已验证的混用拒绝。

```powershell
$env:GIT_CEILING_DIRECTORIES = 'G:\CrossEngineEditor\3rdParty'
cmake -S $sdkSource -B $sdkBuild -G "Ninja Multi-Config" -DCMAKE_CXX_COMPILER=cl -DCMAKE_C_COMPILER=cl -DLUBAN_BUILD_TESTS=OFF -DLUBAN_BUILD_APPS=OFF -DLUBAN_BUILD_SAMPLES=OFF -DLUBAN_EDITOR=OFF -DLUBAN_UI=OFF -DLUBAN_UI_RMLUI=OFF -DLUBAN_SCRIPT_LUA=OFF -DLUBAN_SCRIPT_PYTHON=OFF -DLUBAN_AUDIO=OFF -DLUBAN_EFFEKSEER=OFF -DLUBAN_SPINE=OFF -DLUBAN_STEAM=OFF -DDILIGENT_NVAPI_PATH=G:/CrossEngineEditor/3rdParty/nvapi -DDILIGENT_NO_GLSLANG=ON -DDILIGENT_NO_VULKAN=ON -DDILIGENT_NO_OPENGL=ON -DDILIGENT_NO_ARCHIVER=ON -DDILIGENT_NO_DIRECT3D11=ON
cmake --build $sdkBuild --config RelWithDebInfo --target luban_scene Diligent-GraphicsEngineD3D12-static --parallel 12
```

`m2-native/evidence/M2/round1` 中 `sdk-{config,build}.log`、`sdk-digests.txt` 记录 Ninja Multi-Config、MSVC 14.52、场景库 `9F6A9B9F…`、头源码和配套库哈希。先复现硬编码 NVAPI 路径失效、SDL 缺 24 个符号，改为从 SDK 缓存核对路径和 Diligent 开关，格式探针与 DLL 共用 SDK 链接声明。`mismatch.log` 确认旧混用被拒。`sdk-windows-runtime.log` 在 `SetChildOrder(root, reversed)` 失败，对照 `engine/scene/src/Scene.cpp:274` 后改为校验全排列再在同一批解除和追加，防止深度超限后访问空实体。`sdk-order-*` 通过原生生成、回放和独立读回。`build/m2-adapter` 先用 97b32f9 的宿主与框架，单独以 MSBuild profile 构建新模块 `EB5E8020…` 和写入探针，`ctest -C profile -R '^(luban_formats|sandbox_luban)$'` 2/2，原件和恢复副本分别读回。该树 `evidence/M2/round1/sdk-ui{,-last}.log` 和 `sdk-boot.log` 记录 `-Documents` 启动矩阵全部通过，默认 34 帧，实际 Luban 0.1.0、Diligent API 256021。完整新树回归由 M2-5 记录。

**M2-1 默认启动通过 · 2026-12-23**　按 6.1、6.2 增量构建 profile。下文日志均相对于相应构建树的 `evidence/M2/round1`。`sandbox-native` 的 `baseline.txt` 和同目录 EXE/DLL 留存原版本。先加脚本断言，旧程序 `cee-luban-1dd70600…/{default,projectScene}.err` 均选 Null，无参数探针因未加载 Luban 失败。仅在编入 Luban 且未指定引擎时默认创建 Luban，保留参数验证和原有显式后端。`Scripts/cee_smoke_luban.ps1 -Bin build/sandbox-native/bin/profile -Documents` 通过，见 `build1.log`、`launch-after.log` 与 `cee-luban-4bd55a4c…`。隔离桌面无参数、仅工程、仅场景、工程加场景、显式 Luban 和兼容参数分别 26、11、28、25、58、44 帧，镜像 1、1、3、3、3、3 节点，一次启停、零违规，场景哈希未改。无工程按 `m_browseProject` 禁止根枚举。两种显式 Null、非法参数、缺场景返回 2 与释放、三节点独立读回、文档测试均通过。`sandbox-null` 增量构建后 CTest `-R '^(session|documents|invalid_paths|sandbox_A1)$'` 4/4，见 `build1.log`、`M2-1.log`。

**2026-12-23 收尾范围更新。** 里程碑一验收提交为 `66d7a5e`。用户将本期里程碑二限定为 Luban，要求编辑器默认启动 Luban。已核对启动工厂和两套构建缓存，`sandbox-native` 启用 Luban、关闭独立 Diligent，`sandbox-null` 两者均关闭。当前源码只有显式选择 Luban 才创建该后端。此次仅更新方案与交接记录，默认启动尚待实施和实测。下方历史记录中的其他后端生产化安排由 0.4 和 5.2 取代。

**F8 里程碑一验收通过**　2026-12-23。从 f0649dd 继续，F3 afeb729、F2 f7d3f9d、F4 44f5618。本轮结论优先于下方 round4 和更早的记录。本轮用 windows 和 windows-native 重新配置，构建 profile。Null 在 44f5618 通过。仅 Godot 临时项目日志配置和检查发生变化后，原生在 165457c 重新配置、构建并完整执行。Null 用时 57.54 秒，原生 135.09 秒。两套 CTest 均零失败、零跳过。两套部署的只读搬迁均覆盖 Null 宿主。原生首轮 18/19 的失败保留在 F8-first。最终按原并发度 2 和原错误判定执行。Null 13/13、原生 19/19，check_no_atom 均通过。Luban、Godot、Filament 分别运行 50、85、572 帧，启动和关闭各一次，0 违规。原生 F8-last.log 独立读回剪贴板和场景，窗口消息原件与恢复副本 911614E86302… 一致，Godot 材质与两张预览一致。已复核[验收报告和后端清单](Docs/SandboxReview/M1/acceptance.md)与[四档对照](Docs/SandboxReview/M1/comparison.md)。A7、B4 按当前版本通过。历史 Manual3 的命令序列仍未知。未把物理断屏、缺服务功能或未测后端记为通过。

**F8 并发日志**　2026-12-23。原生 round5/F8-first 首轮 18/19，sandbox_windows_godot 因 user://logs/godot.log 打开失败而拒绝验收。Godot core/os/os.cpp 按项目名派生 user://，main/main.cpp 默认在该目录轮转日志，两个临时工程同名。RunGodot.cmake 为每份临时工程设置独立的 debug/file_logging/log_path，并检查日志实际生成，保留 ERROR 检查。F8-godot-isolated 的 Qt 与窗口消息两个项目并发创建和重开，分别生成独立日志，材质与预览哈希相同。未改变用户工程的 Godot 日志配置。

**F4 原生复验**　2026-12-23。本次 F4 以 f7d3f9d 的 profile 产物执行。round5/F4-luban 用 SystemInput.py --stage Luban --mixed，Qt 倍率 1 和 2。Luban 编辑进程接收 218 次系统输入请求，包含结构编辑、手柄、跨屏和故障用例。十步往返的第七步为干净保存点，换父一次投放。LubanRead 独立进程自动验证，未注入按键。原生运行时再分别核对原件和唯一恢复副本，均为 5 节点，SHA256 3876850FCC223959291DC03CCD1F516775FD16F667D47FFF471CB85C88B0379F。round5/F4-godot 用 --stage Godot，新建及重开两个进程分别接收 31、19 次系统输入请求。锁定失败保留原件，重试后 Metallic 为 0.75，材质 541EDA50EEBA…，两份预览 138497E75408…，创建和重开都能查到资产。四个编辑器阶段零失败、零会话违规。核对见 round5/F4-digests.log。

**F2 复核**　2026-12-23。F2-current、F2-menu 中 A3 错把菜单首项 New Folder 当成 New Material，未计通过。现按创建器 ID 断言。F2-actions 四档通过后复看图像，发现新建的 standard.tres 直到重启才出现，追加保存成功后按需刷新和索引断言。原生 round5/visual-all.ps1 F2-index，四档各执行 A2 首启和同用户重启、A3、Godot、GodotRead。verify-layout.py、dimensions.ps1、check-visual.py 核对宽屏严格尺寸、普通比例、图标、浮窗和材质，见[对照图](Docs/SandboxReview/M1/comparison.md)。Null F2-index 6/6，Luban 的无材质类型保护见 F2-capability，SystemInput.py --stage Dock --mixed 跨屏拖靠见 F6-after-ui。

**F3 当前版本复验**　2026-12-23。修正未选中行换父遗漏、Luban 同级排序和 QAction 重复派发。Luban 运行时工厂随接口升至 V3。profile 构建后 Null F3-check 4/4，原生 7/7，含非交互窗口站剪贴板剪切保存和撤销重存独立读回。SystemInput.py --stage Reparent --fixture build/sandbox-native/evidence/M1/round3/Manual/Luban --switch-desktop，见 round5/F3-delivery。F3-check 同批释放与 Ctrl+Z 的撤销断言失败，复验该批没有 Ctrl+Z 到达编辑器的 Windows 过滤器和 Qt，单独记录仅换父。另测拖放返回立即发键，两层都收到且只撤销一次。有效和无效拖放、焦点、连按、两种删除与恢复通过，原生独立核对 deleted、moved、scene 为 F06C2D3F…、9CF21E31…、07A5B4C9…。人工副本仍未归因。详见[验收记录](Docs/SandboxReview/M1/acceptance.md)。

**F3 复现与失败记录**　2026-12-23。原生 round5/F3-native 使用新运行时对独立副本重读，原始文件 91AC0CA4…、Manual 07A5B4C9…、Manual3 F06C2D3F… 分别 3、3、2 个节点。历史触发命令未知。F3-before 用原版产品逻辑，选 Parent 后直接拖其未选中的 Node（已改名 Manual）到 Scene，投放 1 次，界面已换父，原生和历史断言失败，Ctrl+Z 撤销 Rename。Outliner 允许拖非选中行，SetParent 在重选前发送属性通知，原桥只订阅选中行。另在 Null F3-actions-before 验出同一动作在控件与上下文中重复派发，显式 Qt ShortcutOverride 与会生成覆盖事件的 KeyPress 合计 4 次，另有一次 Shortcut 检查失败。Qt 6.11.1 的 QShortcutEvent 直接继承 QEvent，原有强转读取 QKeyEvent 的重复标志无效。

原生 F3-order 指针偏移中止。F3-order-b 临时尝试以 OpenClipboard(NULL) 锁定交互窗口站再发 Ctrl+X，实际发生一次 Cut，剪贴板序号改变，测试失败并自动回切。原有剪贴板内容可能被替换。已告知用户，撤掉该路径。后续只在非交互窗口站进行剪贴板测试。两次失败均保留，均未计通过。

**F8 完整回归与本轮结论**　2026-12-23。feature/sandbox-parity 自 247c160 续做，F6 5de90dd，F2 a096101、4206400、42f4acd、eb470fd，F3 127307b、b07c65c，F4 324e8cb。两套构建树 evidence/M1/round4 执行 6.1 和 6.2，VS 18 x64、windows 与 windows-native、profile、CEE_REQUIRE_CLIPBOARD=1、CEE_REUSE_CLIPBOARD_FIXTURE=1。Null 13/13、原生 19/19，零跳过、零失败，check_no_atom 两套通过。原生 F8-last.log 核对编辑器退出后独立读取一致的 CEE 子树。只读搬迁测试两套部署中的 Null 宿主，原生部署首轮 A3 超时未完成，保留 F8-portable-first*，未改时限及断言重新执行完整脚本，两套均通过。F8-digests.txt 中 Luban 原件和恢复副本 CA63C359D192… 相同，StandardMaterial3D 为 541EDA50EEBA…，两份 512 × 512 原生预览均为 138497E75408…。Luban、Godot、Filament 冒烟分别 45、59、511 帧，各一次启动退出，0 违规。已核对[验收报告与后端清单](Docs/SandboxReview/M1/acceptance.md)及[四档对照](Docs/SandboxReview/M1/comparison.md)的本地链接。生效的实机范围按 0.4，后文相同项为历史记录。实际 Luban 副本 Manual3 的键缺失尚无触发操作证据，未将自动复验等同于已查明该异常。A7 与 B4 均未通过，不建里程碑标签，不推送。

**F4 界面改动后复验**　2026-12-23。系统已恢复双屏 150%，SystemInput.py --stage Dock --mixed 见 F6-after-ui，Inspector 跨屏 421 → 421 并成功拖回。首次 F4-luban 首击未选中 Parent，后续 5 条断言失败。F4-godot 指针偏离，F4-godot-b 检测到鼠标或修饰键已按下，均退出且保留。增加点击前后物理位置检查和桌面激活前后的窗口几何、DPI 记录，未放宽前台、目标或超时检查。F4-luban-b 以 --stage Luban --mixed 通过，双批 20.41 和 22.52 秒，2131 和 91 帧。15 点逐像素检查，10 步编辑与历史链、取消、锁定、重试、原生验证两份五节点场景均通过，SHA256 F283433C94F0…。F4-godot-c 以 --stage Godot 通过，两批 11.09 和 2.34 秒，156 和 112 帧，工具栏创建、属性、撤销重做、取消、保存失败与重试、关闭、重开。文件 541EDA50EEBA…，两次预览均为 138497E75408…。见 round4/F4-system-digests.txt 和各自 run.log。全部成功批次已回到 Default，0 会话违规。

**F2 激活焦点与对照**　2026-12-23。选择器按焦点显示白底，Qt 激活测试桌面的模态顶层后检查焦点确实进入搜索框，取消分支对焦点控件发送 Qt 合成首字符。F2-active 四档的 A2 首启、同目录重启、A3、Godot 和 GodotRead 共 20 次均通过。最终截图时 Windows 已恢复双屏 150%，见 displays-restored.txt。见 round4/F2-active-{run.log,dimensions.txt,visual.log,digests.txt} 和[对照报告](Docs/SandboxReview/M1/comparison.md)。首启、普通窗口、选择器、浮窗和材质外框与官方基准相符。保留工作区重启、工具与插件分组、ADS 按钮和字形差异，不用官方独立材质工具替代 Godot 读回。

**F2 材质工具**　2026-12-23。修正两文档刷新丢失修改标记、路径提示、无文档仍能保存和关闭、旧预览残留。使用 UI20 的 Load 和小号的关闭图标。切换文档后重绘，ADS 在首次赋予材质标签名称后重新应用样式。预览增加透明网格、适应窗口和按显示像素缩放。两套构建最初在 F2-material 丢失星号，F2-refresh 的提示核对误把 AzQtComponents 换行用的 HTML 标签算进路径，改为核对原数据和显示文本。原生 F2-marker 2/2。Null 的 F2-active 仍运行重叠编译生成的旧测试对象，见 pre-marker-CeeDocumentTests.obj，移出构建目录后 F2-relinked 6/6。round4/F2-active 四组 Godot 的创建与重开均核对 512 × 512 原图、网格和缩放后内容区绘制变化及干净状态，八次均通过。

**F3 非法换父对照**　2026-12-23。复用 127307b 的 Reparent 和同一份三节点初始样本。初次连续点选和拖动同一行被 Windows 当作双击，F3-rejected 没有进入拖放，按失败保留。SystemInput.py 对起点相同的点击和拖动等待系统双击间隔。F3-rejected-b 通过，365 帧，0 违规。有效拖到 Scene 时进入 1 次，移动 7 次，放下 1 次，撤销 Reparent 后仍为 Manual。另将 Parent 拖向自己的子节点，进入 1 次，移动 6 次，放下 0 次，保存点、选择和重做分支不变。此时 Ctrl+Z 撤销 Rename，恢复 Node 和原始三节点快照，工具栏重做回到 Manual 及干净保存点。前后两个文件仍与对应的人工副本逐字节一致。能复现名称变化，不能把被拒拖放当作两节点文件的成因。

**F2 宿主与浮窗**　2026-12-23。保留上游 Editor.qss，单独为 CEE 主窗三条工具栏补 2 像素分界线，状态栏分隔后端和选择，长项目路径中间省略，移除速度框末尾多余分隔。资产选择器显示后将焦点交给搜索框。round4/F2-shell-{100,150,200,mixed}，四次 RunDocuments A2 首启、A2 同目录重启、A3、RunGodot 创建重开均通过，见 F2-shell-run.log、F2-shell-dimensions.txt。两屏系统 150% / 200%，单倍率组 Qt 进程设 1.5;1.5 后乘 2/3、1、4/3，混合组 1;2。单次 setGeometry 跨系统 DPI 的旧测试会带入源屏边框，实得 398 × 493，改为先移到目标屏再设定尺寸，每次和重启均断言 400 × 500。程序几何对照与 F6 系统拖动分开。搜索框的窗口焦点目标通过，隐藏桌面截图仍为灰底。

**F3 连续换父和撤销**　2026-12-23。人工仅 Luban。round4/Manual 首份副本原生读回保留三节点，第二次用户作废，Manual3 只剩 Scene 和 Parent，见 state.png、editor.err、node-missing.lbp 和 observed.txt，记录缺少触发命令。保留该文件，将第一份副本另存至 Manual3/restored/scene.lbp，LubanRuntimeTests --verify 读回 Parent 下的 Manual。按用户要求后续不重复人工操作。改名时禁用场景剪切和删除，撤销和重做提示实际命令，记录结构操作及回放。原生 profile 以 SystemInput.py --stage Reparent --fixture build/sandbox-native/evidence/M1/round3/Manual/Luban --switch-desktop 复跑，见 round4/F3-focus。隔离桌面 SendInput 操作 F2、全选、Delete、撤销文本、Esc、重新改名、拖到 Scene、直接 Ctrl+Z、工具栏 Redo、Edit 菜单 Undo。检查每步名称、父级、持久键、选中及可见性和原生快照。另做删除、保存、Ctrl+Z、保存并在进程外逐字段核对。主动删除的副本 F06C2D3F… 与人工缺节点文件完全相同，撤销后 07A5B4C9… 与三节点样本相同，不能据此推定历史操作。288 帧，0 违规。F3-focus-tests.log 中 A5、Luban、Godot 及各自的 Windows 消息用例、独占站剪贴板 7/7。

**F2 首启布局**　2026-12-23。用户确认宽屏按官方实测左右栏严格验收，普通尺寸保留比例检查。原生 profile 增量构建，round4/visual-all.ps1 F2-width 四档退出码均 0，F2-width-dimensions.txt 确认最大化与普通窗口左右栏分别为 323/421、323/421、323/384、323/421。3840 × 2088 首启动作为 323/421，旧值 479/639。分隔条取官方 #111111，工具标签按实测增宽。sandbox_A2、sandbox_A4、sandbox_layout、sandbox_scale_restart 4/4，F2-width-tests.log。原版来自既有四档官方 26.05 对照图。另有用户反馈换父撤销后叶节点丢失，实测 round4/Manual3/node-missing.lbp 独立重读仅剩两节点。该项回到 F3 排查。

**F6 系统双屏**　2026-12-23。原生 evidence/M1/round4/displays-mixed.txt 记录 DISPLAY1 LG HDR 4K，3840 × 2160，工作区 (0,0) 3840 × 2088，144 DPI。DISPLAY2 Dell P2715Q，3840 × 2160，工作区 (3840,8) 3840 × 2064，192 DPI。两套 profile 增量构建，F6-d-tests.log Null 6/6，F6-e-tests.log 原生 7/7。`python Code/Editor/Tests/SystemInput.py --build build/sandbox-native --stage Dock --native-dpi --output build/sandbox-native/evidence/M1/round4/F6-dock-windows-h --switch-desktop`。同一命令改用 Luban 和 F6-picks-b，另以 --mixed 取两组 Qt 指定倍率结果 F6-dock-qt、F6-picks-qt。各批自动回切。运行中断开显示器已按用户要求取消，未执行，未计通过。

F6-luban-a、F6-picks-a 复现吸附按钮溢出、浮窗遮挡、15 点中 11 点偏移 1 物理像素，主窗往返高度 933 → 905 → 875。查 Qt 6.11.1 QWindowsWindow::handleDpiScaledSize，修正自绘标题栏重复扣除边距，坐标保留 QPointF 到物理像素边界，恢复浮窗靠工作区右侧，吸附移至模式按钮后。F6-dock-windows-g 复现跨屏宽度 421 → 237，在 ADS 最终放置时按原始逻辑尺寸和目标工作区限制浮窗。复测两组宽度均为 421，原生标题栏反向拖回同一个 Outliner 组。系统 DPI 下主窗标题栏往返 1602 × 933 → 1602 × 934 → 1602 × 933。两组分别在主、副、恢复主屏各检查中心选中和四角空白，选择总线路由读取 15/15 物理点与焦点正确，平移、三类吸附手柄、Esc、单步撤销和恢复重启通过。两次进程各 2067/89、2104/90 帧，无协议违规。系统组原件与恢复副本均 B014FEDF5CE1…，独立五节点验证两次通过。移动主窗与浮出拖回使用 SendInput，起始定位、移除列表及 64 像素残留由程序布置。

**上轮 F8 回归**　2026-12-22，产品与测试截至 cf7b88c。按 6.1 和 6.2 使用 windows、windows-native，构建 profile 并执行 CTest、check_no_atom.ps1、cee_smoke_portable.ps1。单屏 Null 13/13、原生 19/19，均 0 失败、0 跳过，依赖与只读搬迁通过，搬迁只测两套部署中的 Null 宿主。CEE_REQUIRE_CLIPBOARD=1 与 CEE_REUSE_CLIPBOARD_FIXTURE=1，F8-last.log 确认编辑器退出后独立读到相同的 CEE 子树。F8-digests.txt 核对场景和恢复副本 9171c90e427f…，材质 541eda50eeba…，两张预览 138497e75408…。VS 18 x64 扩展冒烟 Luban、Godot、Filament 分别 28、86、556 帧，启动退出各一次，无违规。系统输入单独记录在本节和[验收报告与后端清单](Docs/SandboxReview/M1/acceptance.md)，[四档对照](Docs/SandboxReview/M1/comparison.md)仍有宽屏侧栏、工具组织、样式和重启差异。A7、B4 均未通过，未建里程碑标签，未推送。历史中相同项以此处为准。

**历史待办 · 2026-12-23 已更新范围和结果**　2026-12-22 用户明确将双屏测试留到下次。不要再把单屏或程序移动计入双屏签收。在已解锁、两台实际显示器均稳定在线的扩展桌面先记录设备、系统缩放、DPR 和工作区。按[验收报告的系统输入复现与实机步骤](Docs/SandboxReview/M1/acceptance.md)操作。首测 Inspector 从主屏拖出到副屏并反向拖回 Outliner，检查实际归组。其次跨屏移动主窗和浮窗，逐屏复测拾取、平移、变换、吸附、Esc、焦点与命令次数，核对物理客户区和视口像素。最后在运行中实际断开副屏，保留 screenRemoved、恢复前后几何与截图，再做单屏重启和反向复测。已有 --stage Dock --mixed 和 --stage Luban --mixed 入口，本轮未运行这两个系统输入分支。另有 CEE_OBSERVE_REMOVAL=1 的 A2 独立观察入口，未实测硬件断开。不得把程序设置几何、列表模拟或者切换远程会话记录成物理操作。

**F6 单屏缩放重启**　F6-input-*-test.log 的 sandbox_scale_restart 在 200% 单屏失败，首启与重启均实测 2.00。Qt 6.11.1 qhighdpiscaling.cpp 的 setScreenFactor 只在枚举到非 1 倍率时启用屏幕覆盖。RunScaleChange.cmake 使用全局 0.5 乘以每屏 2、4 以及 4、2，保留原恢复检查并验证实际 1.00 → 2.00。两套 F6-single-*-test.log 各 1/1，逻辑宽 3840 → 1920，浮窗完整可见。

**F6 同屏实际拖靠**　系统输入驱动按窗口原生坐标拖出 Inspector 标签，再通过浮窗原生标题栏拖回 Outliner 区域。`python Code/Editor/Tests/SystemInput.py --build build/sandbox-native --stage Dock --output build/sandbox-native/evidence/M1/round3/F6-dock1 --switch-desktop`。单屏 DISPLAY33、DPR 2.00 通过，浮动状态和回到同一个 ADS 组均为 1，4.35 秒回切。见 runner.log、Dock-*/sandbox_A2.log、undocked.png 和 redocked.png。本次不执行 --mixed 或真实移除模式，未把同屏结果用于跨屏签收。

**F4 原生样本系统输入与独立读回**　d2c2e77 的手动驱动分别执行 --stage Luban、Godot。F3-input2 有十步逐项撤销重做、Ctrl+S 三种失败及重试、两次取消关闭、重开和独立运行时原件与恢复文件五节点验证，668 和 108 帧。Godot 首次重开前 Windows 会话断开，另两次光标尚未准确到位，停止未通过。等到坐标严格相等再点击，同一按钮重复操作避开双击间隔。F4-input4 两批分别 6.73、2.29 秒，163 和 111 帧。SendInput 点击 New、Open、Qt 文件选择器，输入文件名与 Metallic 0.75、关闭取消、撤销重做、锁定失败、解除后保存及关闭，新进程打开成功。两轮 run.log 和 F4-system-digests.txt 显示场景与恢复副本相同，材质与预览重读一致。文件目录、关闭请求和故障注入由程序准备。未签收人工输入或系统原生文件选择器。

**F3 系统级输入与原生拖放**　经用户授权，新增仅手动启用的 Code/Editor/Tests/SystemInput.py（Python 3、psutil），独立进程核对测试进程链、程序路径、桌面和窗口，输入时限定前台与坐标，35 秒停止、独立看护 39 秒回切。CTest 不调用驱动。运行 `python Code/Editor/Tests/SystemInput.py --build build/sandbox-native --stage Luban --output build/sandbox-native/evidence/M1/round3/F3-input2 --switch-desktop`。实测 16.17 秒回到 Default。129 次 SendInput 请求，Outliner 鼠标按住移动释放，树收到 1 次拖入、6 次移动和 1 次投放，原生换父正确。选择、F2、文本 Ctrl+Z、工具栏、热键、菜单操作、三种吸附与变换、拾取、平移和 Esc 验证通过。场景 10 条历史，无重复。日志 F3-input2/runner.log 与 Luban-*/sandbox_Luban*.log。未用此驱动操作用户剪贴板。菜单弹出和部分焦点、相机与布局初始化仍由程序设置。系统输入和物理操作分别记录。常规回归 F3-system-*-test.log 原生 3/3，Null 1/1。

**F2 标签裁切**　100% 图中 Entity Outliner 与 Asset Browser 被截断。去除样式内缩后 Asset Browser 仍异常省略。对照 ADS ElidingLabel.cpp 与 Qt 6.11.1 qfontmetrics.cpp，QFontMetrics::horizontalAdvance 会四舍五入。已在项目内随附的 ADS 以 QFontMetricsF 向上取整，并将留白放在外层。原生 A2、visual-all.ps1 F2-tabs-final 四档均通过，F2-tabs-final-dimensions.txt 及预览哈希与 F2-margins 一致。对照主窗和材质图标题完整。并行双屏 F8-mixed-recheck 的 60 次循环无失败，1906、85 帧，独立读回通过。

**F2 选择器原生边距**　官方 26.05 独立桌面运行收集 round3/F2/life/probe.log，100% 档包装窗口显示后从 652 × 433 增至 652 × 447。对照只读上游 359c297830 和 Qt 6.11.1 qwindowswindow.cpp，创建前按 USER_DEFAULT_SCREEN_DPI 估算，在 Show 以 GetDpiForWindow 校正并保持 Windows 外框。不修改 .ui，也不加固定高度。两套 F2-frame-dpi-*-test.log 的 sandbox_A2、sandbox_A3、sandbox_layout、sandbox_scale_restart 各 4/4。原生 visual-all.ps1 F2-margins 四档成功，见 F2-margins-dimensions.txt 和 [成对截图](Docs/SandboxReview/M1/comparison.md)。初始、普通、浮窗、选择器和材质外框均与官方对应图相同，重启状态另计。

**F4 Inspector 载入时序**　原生 F8-mixed 在多进程同时运行时找不到 Disabled，失败截图随后已出现控件。CeeDocumentTests 对可见且可用的同一行控件计数，等到 1 个勾选框或 3 个坐标框再操作，上限 2.5 秒，未重复派发编辑。F4-wait-*-test.log 的 documents、sandbox_windows_A5 和原生 sandbox_windows_luban 分别通过 Null 2/2、原生 3/3。原生单测等待 Disabled 实测 102 毫秒，超过原常量。F8-mixed-final 以 QT_SCREEN_SCALE_FACTORS=1;2、CEE_MIXED_DPI、CEE_WINDOWS_INPUT、CEE_LUBAN_STRESS 各为 1 执行 RunLuban.cmake，LG HDR 4K、DELL P2715Q 分别 1.00、2.00。三组各 20 轮失败数均为 0，1894、100 帧，10 步历史与两次独立检查通过。属于 Windows 消息和程序化移动。

**F2 出厂比例与四档复测**　全量回归发现两套 sandbox_layout 失败，2560 逻辑宽时右栏固定 421，低于可用宽度的 1/6。调整 PaneLayout::SizeDefaultDocks，左右栏取紧凑尺寸并保留比例下限。两套 profile 重建，`ctest -C profile -R "^(sandbox_A2|sandbox_layout|sandbox_scale_restart)$"` 各 3/3，见 F2-width-*-test.log。原生 round3/visual-all.ps1 与 collect.ps1 再取 F2-width-final 四档，全部首启外框及普通窗口面板尺寸对齐，宽屏最大化侧栏与官方仍有差异，见 [对照表](Docs/SandboxReview/M1/comparison.md)。未降低既有断言。

**F2、F6 恢复双屏后复验**　使用 visual.ps1 F2-dual-mixed 和 QT_SCREEN_SCALE_FACTORS=1;2，主副屏实测 LG HDR 4K 1.00、DELL P2715Q 2.00。五次运行通过，首启 2538×1370、浮窗 800×1000 与官方一致，重启保留可见浮窗。见 F2-dual-dimensions.txt 及[对照](Docs/SandboxReview/M1/comparison.md)。另在 F4-live-mixed 以 CEE_MIXED_DPI、CEE_WINDOWS_INPUT、CEE_LUBAN_STRESS 均为 1 运行 RunLuban.cmake。主屏、副屏、恢复主屏各 20 轮，60/60 无失败，宿主和表面倍率一致，各位置重新拾取、移动、缩放、旋转、取消和撤销，两个进程 1905、97 帧，无会话违规。跨屏移动由 Qt 设置几何，进程内断屏用移除列表，未代签物理动作。

**F4 Luban 原生属性编辑与十步历史**　按 LegacyReflectionBridge::BeginNode 的实际遍历补齐 PropertyBag 容器反射，只显示值行，跳过无关元数据查询时不销毁同级编辑数据。初次实操截图只有 Class，补行后仍发现 Disabled 仅改镜像，F4-scene 原件独立读回为 false。按 EntityPropertyEditor::AfterPropertyModified 补 DPE 完成通知，等候 Outliner 提交、勾选和关闭对话框实际完成。ctest -C profile -R ^sandbox_windows_luban$ 1/1，见 F4-toggle-test.log。通过菜单鼠标/键盘各建一级、F2 混合大小写输入、Disabled、X/Y/Z、OLE 目标换父、复制与删除共十步，逐步撤销重做比对原生字节，重做第七步回到保存点。两次取消关闭，Ctrl+S 分别触发短写、提交中断、锁定和解锁重试。原件与唯一恢复副本 SHA256 均为 c9267b31bb06…，两个文件各由独立 LubanRuntimeTests --verify 核对五节点。保留普通接口七步用例。重建 AzToolsFramework 报 sqlite3.pdb 缺失 LNK4099，链接和运行成功。

**F3 视口工具栏**　Windows 用例将选择、移动、旋转、缩放及三种吸附的切换从直接调用改为向可见工具按钮的宿主派发鼠标窗口消息，每次检查一次 QAction::triggered。F4-toggle-test.log 的 sandbox_windows_luban 1/1，F4-toggle-sandbox_windows_luban-sandbox_Luban.log 记录网格 1.2、缩放 2.2 和角度 30、Esc 取消、逐手势一次撤销且无额外 AZ 手势命令。相机、世界空间、手柄风格和初始选择仍由夹具布置。未验证物理按键和鼠标。

**F4 原生材质只读保证**　RunGodot.cmake 在两次进程退出时分别读取 standard.tres 的 SHA256，并比较实际生成的 created.png 与 reopen.png。ctest -C profile -R "^sandbox_(windows_godot|godot)$" 2/2，见 F4-readonly-test.log。两种操作路径都得到 541eda50eeba… 的原件摘要和 138497e75408… 的预览摘要，独立重开未改文件。

**F6 单屏恢复补测**　此前的 MakeReachable 改动以实际可见外框复验。after.ps1 F6-displays 复制双屏保存的用户根，重新运行 RunDocuments.cmake 的 A2 restart。Windows 仅枚举 DISPLAY9，Qt 显示 displays=1，Inspector 从 DELL P2715Q 2.00 转到 S2719DGF 1.50，外框 (1080,416) 400×530，可见区域 400×530，标题可抓，测试通过。原始配置未改。记录见 F6-displays/{screens.txt,before.log,sandbox_A2.log}，不计作运行中热拔。

**F4 Godot 界面与失败保护**　修正 ResourceSaver 直接写目标的风险。同目录同扩展名暂存，校验读回长度后用 QSaveFile 提交，拒绝非 StandardMaterial3D。新增 Open 按钮及 Godot 资源浏览入口。ctest -C profile -R ^sandbox_windows_godot$ 1/1，自动补全弹窗最初截获 Open，关闭弹层后两次成功。Windows 窗口消息通过材质工具栏、Qt 文件对话框（测试指定初始目录）、属性、取消关闭、Undo、Redo、锁定拒写、重试及关闭，另一个进程用 Open 重读。失败时原始 61 字节、脏状态和可撤销性保留，错误提示由探针应答。F4-godot-test.log、F4-fields-sandbox_windows_godot-*.log、F4-godot-sha.txt。三档 F4-material-* 共 15 次启动通过。未验证 Windows 原生文件选择窗口及系统级输入。

**F2 三档窗口与交互面板、F6 跨配置重启**　复测官方菜单与选择器（round3/F2/{100,picker}/probe.log）。按 Qt 6.11.1 qwindowswindow.cpp 的实际接口修正标题栏边距、出厂面板尺寸、菜单回退、ADS 样式、刷新图标、搜索焦点及材质标签。两套 profile 的 A2 首次均报禁用色不符，修正后 ctest -C profile -R "^(sandbox_A2|sandbox_scale_restart)$" 各 2/2。A3、Windows A5、原生 Windows Luban/Godot 也通过。visual.ps1 三档共 15 次启动通过，首启 3840×2088 与菜单 6 项宽度已对齐。详见 [对照](Docs/SandboxReview/M1/comparison.md) 和 F2-aligned-dimensions.txt，选择器仍差 14–15 物理像素。21:54 双屏后 22:06 只见一屏，排除实际 DPR 1.50/1.50 的混合组。after.ps1 复制 round2 双屏配置，真实单屏重启从 DELL P2715Q 2.00 恢复到 S2719DGF 1.50，A2 通过（F6-after）。未观察运行中拔线。

**F3 系统剪贴板补测通过**　同一非交互站在 22:02 重试时恢复可访问，未更改系统权限或其他进程，错误 5 的实际占用方未确定。仅允许复用完全一致的无主 CEE 旧载荷。CEE_REUSE_CLIPBOARD_FIXTURE=1 和 CEE_REQUIRE_CLIPBOARD=1，ctest --test-dir build/sandbox-native -C profile -R "^sandbox_clipboard$" -V 两次 1/1。round3/F3-reopened*、F3-read*、F3-station-{recheck,after}.log。系统序号 10 → 20。Ctrl+C、Ctrl+V、Ctrl+X、两次 Ctrl+Z 以 Windows 消息各触发一次，原生场景 3 → 4 → 3 → 4 → 3，检查键、父级、选区、场景快照和最终无历史、无脏。新增 CeeDesktopTests 在编辑器退出后独立 OpenClipboard 和 GetClipboardData 验证实际字节及三种格式，输出 exact CEE subtree。没有写入 WinSta0。未据此签收物理输入。

**F6 混合屏恢复后输入通过，断屏为模拟**　核对 Qt 6.11.1 qwindowsysteminterface.cpp 的 screenRemoved 在 Qt 迁移遗留窗口前触发。旧逻辑只要 48 像素相交就保留浮窗。改为考虑标题按钮占宽、剩余屏幕和可用区域变更。原生 profile 重新编译，QT_SCREEN_SCALE_FACTORS=1;2，CEE_MIXED_DPI=1，ctest -R "^(sandbox_windows_luban|sandbox_layout|sandbox_scale_restart)$" -C profile -V 3/3。round3/F6-recover-* 记录两块实屏 Qt 倍率 1 和 2、几何移动、模拟移除及仅露出 64 像素时回收。主屏恢复的原生视口 1172 × 414，浮窗 360 × 365，HWND 客户区与 Qt 像素尺寸吻合。三次 Windows 消息拾取、Esc、吸附、旋转、缩放和撤销及新进程恢复均通过。F6-before 仅作调试，测试文件临时 /Od，F6-recover 已重新用 profile 编译。未执行系统级拖靠、改系统倍率或物理拔屏。

**F3 窗口消息、Outliner OLE 接收端通过，系统剪贴板未通过**　核对 main、baseline-independent 为 b7c2447，G:/o3de 为 8b6d1afa61，Luban 本地 7a0562f，沿用先前 SDK。两套缓存指向独立树和 Qt 6.11.1。按 6.2 原生 profile 构建，CEE_REUSE_CLIPBOARD_FIXTURE=1，ctest -C profile -R "^(sandbox_windows_luban|sandbox_windows_A5|sandbox_clipboard)$" -V。round3/F3-guard-* 中前两项通过。Outliner 模型数据经 IDataObject 送到本进程 qwindows 注册的 IDropTarget，屏幕 (273,298) 的 DragEnter/DragOver/Drop 均接受，hr=0。七次逐步撤销重做比较原生字节，F2 文本框 Ctrl+Z 只改文本。保留独立 Qt 合成投放。未执行系统拖动源循环或物理操作。F3-before/reuse/station/guard 日志复现非交互站已有桌面、独立子进程和 10 次 OpenClipboard 均失败 5，未写交互剪贴板。新增访问预检、剪切选区复核和显式拒绝非空未知内容。sandbox_clipboard 跳过，另设 CEE_REQUIRE_CLIPBOARD=1 时如实失败，F3-required.log。不能据此签收正向剪切、复制、粘贴或相应历史。

**F8 全量回归完成，A7、B4 均未通过**　回归代码 b19c81c，见[验收报告及后端清单](Docs/SandboxReview/M1/acceptance.md)和[成对截图](Docs/SandboxReview/M1/comparison.md)。按 6.1、6.2 执行两套配置、构建、CTest、check_no_atom.ps1、cee_smoke_portable.ps1。Null 13/13，原生 18 项通过、1 项跳过、0 项失败。依赖与只读搬迁均通过，搬迁测 Null 宿主。两树 evidence/M1/round2/F8-{config,build,ctest,last,noatom,portable}.log。原生 F8-last.log 记录独占站不可用，F8-clipboard.log 为带旧测试数据保护的额外复测，OpenClipboard 失败 5，没有写入交互剪贴板。F8-digests.txt 核对原件和恢复副本、Godot 创建和重开预览。F8-mixed 使用 1、2 倍和 Windows 消息，534、81 帧。VS 18 x64 执行 cee_smoke_luban.ps1 并传入 Godot 工程和带空格 GLB 副本，F8-engines.log 与 F8-{luban,godot,filament}.err 分别 56、87、565 帧，启动退出各一次，无会话违规。保留 F1、F5、F7 既有未受影响的结论。未打标签，未推送。

**F4 Windows 消息及双屏各 20 轮通过，物理输入未验**　隔离桌面派发 Windows 窗口消息，新增 sandbox_windows_A5、sandbox_windows_luban、sandbox_windows_godot，保留原 API 测试。源码核对 Qt 6.11.1 qwindowskeymapper.cpp、qwindowsmimeregistry.cpp、QAbstractItemView、Outliner 与 PropertyRowWidget。F4-row.log 记录错误的中间事件泵产生 leaveEvent，F4-input 和 F4-dispatch 留有失败证据。按正常按键翻译、单次点击与切换行后 F2 重测。Inspector 组件粘贴查询先检查 Windows 格式，F4-dispatch 中 154 条剪贴板重试在通过的 F4-win-sandbox_Luban.log 中为 0。两树 profile 构建通过，Null documents、sandbox_A6 和 Windows A5 3/3，原生三项 Windows 及 sandbox_luban 4/4。Luban 点击 Outliner、菜单创建，Ctrl+S、Ctrl+D、Delete、工具栏撤销重做和 F2 输入均核对结果，七次重做仅第 4 次干净。Godot 属性框键入 0.75，取消关闭后点撤销、重做、保存、关闭，新进程核值。原生 evidence/M1/round2/F4-digests.txt 中场景与恢复副本一致，预览创建与重开一致。子级 API、初始属性与变换、换父、故障注入与对话框应答仍有总线、Qt 事件或直接调用，未认定物理输入。 F4-stress 在窗口尺寸变化后使用旧坐标，重建第 20 轮后缩放、旋转失败。按新投影计算手柄和相机位置，原断言保留。CEE_WINDOWS_INPUT、CEE_LUBAN_STRESS、CEE_MIXED_DPI 均为 1，QT_SCREEN_SCALE_FACTORS=1;2。RunLuban.cmake 的 F4-handles-mixed 在两屏各 20 轮浮窗、最小化、表面重建和拾取后均测到 2.2 及 40 度，启动和重开分别 1243、103 帧，无会话违规，独立运行时两次只读核对通过。

**F2 四档归一化布局、材质与浮窗恢复通过，视觉仍有差异**　原生构建树 evidence/M1/round2/F2 使用既有官方 SDK，按 [F2 对照](Docs/SandboxReview/M1/comparison.md) 采集四组官方首启与重启，八次正常退出。项目脚本之后首启布局设置为空，官方仅 200% 重启保留浮窗。CEE 调整最大化、面板比例、字体和工具栏，修复 4K 下退出最大化后视口缩到 252、材质路径与按钮被截断等问题。profile 原生构建后 CTest A2、A5、sandbox_scale_restart 3/3，先前 F2-fit 含 sandbox_layout 与混合屏 Luban 5/5。visual.ps1 在四档分别执行 A2 首启和重启、A3、Godot 创建与新进程重开，F2-final-* 全部通过。1600 × 900 内容区四档左、右、底和视口尺寸逐项相符，主窗、浮窗、材质图物理大小逐组相同，F2-digests.txt 四组原生预览一致。首启外框、菜单字形、工具和选择器等差异见图，未签收全视觉一致。

**B1 三档性能与原生回放通过**　原生镜像直接加入根实例，经 HandleEntitiesAdded 初始化。Luban 构造期设置父级，镜像排序组件仅断开只处理旧流载入的全局通知，保留逐实体排序与 Prefab 传播接口。RestoreScene 完整读验后按稳定键、遍历顺序、父级、名称及禁用值决定能否仅刷新局部变换，结构与属性变化仍重建。B1-overlay 首次十万节点能进入宿主但撤销超时，B1-sample1.log、B1-delete.log 为本次进程取样。按 6.2 构建后 Scripts/cee_benchmark_luban.ps1 -Nodes N，三档均退出 0，未调高时限。见 round2/B1-batch-{1000,10000,100000}.log 首行对应 host.log 与 native.log。B1-cases-* 原生 ctest -R '^(sandbox_luban|luban_formats|sandbox_godot)$' 3/3，Null B1-tests.log 的 documents、sandbox_A6 为 2/2。

|节点数|宿主 100 次编辑私有内存增长 / 用时|十次 TransformBus 拖动更新|撤销 / 重做|完整重建|
|---|---:|---:|---:|---:|
|1,000|15,945,728 B / 60.290 ms|1.110 ms|1.154 / 1.067 ms|84.396 ms|
|10,000|100,741,120 B / 684.746 ms|12.156 ms|12.647 / 13.082 ms|1,255.601 ms|
|100,000|881,872,896 B / 8,422.593 ms|139.966 ms|166.590 / 165.729 ms|36,995.026 ms|

十万节点首次镜像 7.808 s，完整重建计入销毁，不含后续 Outliner 异步刷新。该次还对刷新采样，B1-remove.log。均为单次值，十万节点历史占用及结构重建仍高，未截断可撤销历史，也不据此认定实时交互流畅。

**F6 异倍率重启及双屏 Windows 消息通过**　原生构建 evidence/M1/round2/F6-before 中将 QT_SCREEN_SCALE_FACTORS 从 1;2 换到 2;1 再启动，原先 Session 被拒，浮窗消失。对照 F2-qwidget.cpp 与 ADS DockContainerWidget.cpp，仅在 Qt 拒绝且完整 v3 记录的宽度比例超界时，按当前工作区重新居中、再次交由 Qt 验证，保留损坏会话保护。F6-fixed 首测发现重复几何值，改为逐个处理后，按 6.2 profile 重建。CEE_MIXED_DPI=1、CEE_WINDOWS_INPUT=1、QT_SCREEN_SCALE_FACTORS=1;2 后 ctest -R '^(sandbox_scale_restart|sandbox_luban)$' -V 2/2，见 F6-restored-*。主窗内容 1600 × 900，Inspector 在 DELL P2715Q 从 2 到 1。两屏拾取、吸附、Esc、相机和撤销、模拟移除与重开通过。F6-scale-* 另测损坏布局、越界回收及保留原件。未物理断开显示器，未用硬件拖靠。

**F3 Windows 消息通过，独占剪贴板与硬件待验**　核实 main 和 baseline-independent 均为 b7c2447，G:/o3de 为 8b6d1afa61，I:/luban 已到 7a0562f38，本轮仍用 cd2ed21 头及原预编译库。按 6.2 构建 profile，CEE_WINDOWS_INPUT=1、CEE_REUSE_CLIPBOARD_FIXTURE=1 后 ctest -R '^(sandbox_A5|sandbox_luban|sandbox_clipboard)$' -V。round2/F3-win-*、F3-guard-* 记录 Windows HWND 消息触发菜单与工具栏、拾取、Esc、平移、移动 1.2、缩放 2.2、旋转 40° 和单次撤销。改用系统格式查询和写入序号及所有权检查，立即刷新 Paste，锁定时 Luban 的 OLE 重试日志由 252 减至 62。默认独占站被占用，另设显式复测仅接受非交互站上无主且字节完全相同的上次测试载荷。OpenClipboard 返回 5，仍跳过。未对交互剪贴板写入，未以 Windows 消息代签人工输入或 Outliner 系统拖放。

**F8 回归完成，A7 与 B4 未通过**　代码 d734626，执行 6.1、6.2，命令、范围、遗留问题见[验收报告与后端能力清单](Docs/SandboxReview/M1/acceptance.md)。两套构建树 evidence/M1/F8-{config,build,ctest,noatom,portable}.log 均有记录。Null 11/11，原生 14 项通过、1 项跳过、0 项失败。两套依赖和只读搬迁均通过，搬迁仅覆盖 Null 宿主。原生 F8-clipboard.log 显示无法取得独占窗口站，未操作用户剪贴板。F8-mixed 复测 Luban 编辑和独立重读通过，F8-engines.log 和 F8-*.err 记录三后端冒烟各 50、87、556 帧，无会话违规。以下时间较早的结论以本轮对应项为准。

**F4 真实后端自动化通过，人工输入待验**　6.2 增量构建，`ctest --test-dir build/sandbox-native -C profile -R "^(sandbox_luban|sandbox_godot)$" -V --no-tests=error` 2/2。真实 Luban 临时场景从三级树依次创建子与孙节点、改名和禁用、设置局部变换、换父、复制、删除。七次撤销和七次重做逐步比较原生字节，重做仅第 4 步干净。两处关闭取消通过，短写、取消提交、锁定失败和解锁后重存通过。新进程重开，再用原生 --verify 两次核对 5 个对象及顺序、键、属性、局部变换。Luban project hHf7HJ2rQJiD 中原件与恢复文件 SHA256 相同。Godot project mvAr48NHg8Td 中 StandardMaterial3D 创建、改 metallic、取消、撤销重做、保存、关闭及新进程读回 0.75，512 × 512 预览创建和重开哈希相同。见原生 `evidence/M1/F4-chain-*`、`F4-digests.txt`。使用动作、Qt 合成事件和工具总线，未实测物理键鼠全流程。

**F2 布局和自动化对照通过，完整视觉验收未通过**　[四组界面对照、差异及复现记录](Docs/SandboxReview/M1/comparison.md) 共 36 图。官方 Qt 5.15.1 与 CEE Qt 6.11.1 的主窗、浮动 Inspector、资产选择和材质四组各有配对，主窗内容区 1600 × 900。纠正 ADS 右下角和隐藏面板尺寸、首次 Expose 后反复丢失的标题栏高度、材质双列裁切。6.2 原生 profile 重建后 `ctest -R "^(documents|sandbox_A4|sandbox_layout|sandbox_godot)$"` 4/4。`RunDocuments.cmake` 的 A2 使用 CEE_VISUAL_CASE=first、restart 和同一 SHARED_USER_ROOT，四组 8 次均通过，A3 四组通过，`RunGodot.cmake` 四组创建和读回均通过。原生 evidence/M1/F2、F2-expose、F2-material 及相应 test.log。原版使用临时项目，未清除 HKCU 设置，未验同一浮窗跨进程恢复，Qt 抓图不含原生 DX12 表面。原版 MaterialEditor 两次关闭异常，改用自动化退出接口后通过。工具栏、标签、灰阶、字形及材质内容有差异，不能签收全视觉一致。

**F1 通过**　用户接受官方 Qt 5.15 系列。使用[官方 Windows 26.05 引导程序](https://o3debinaries.org/main/Latest/Windows/o3de_installer_2605_0.exe)，Authenticode Valid，SHA256 848099130A3DFF3FB473868052EE01E32F7DC12BA8710D5433A5281A8FCA4D8C。按清单下载 stabilization-26050/2026-05-23-8e750500f 下 MSI 和 29 个 CAB，30/30 大小及哈希符合，用 7z 按 MSI 表原位映射 16843 个文件至 `I:/CEE-F1-Official-2605/engine`，未安装系统产品。官方 [2605.0 标签](https://github.com/o3de/o3de/releases/tag/2605.0) 3db6943249 是 359c297830 的父提交，分别从标签和包路径标识 8e750500f 对 359c297830 做 `git diff --stat … 359c297830 -- Code cmake Assets` 无输出，不据此推断二进制构建提交相同。`python run_ref.py F1` 用独立桌面和 ScriptOnlyProject 副本，`Get-Process -Id 30260` 实测 Editor.exe SHA256 50CD634F4E5A33D1A284973FA68C73B5ABAAEAAEBB5157261D06B37AF45FCC4C，Qt5Core、Gui、Widgets 和 platforms/qwindows 均来自该 SDK，版本 5.15.1.0，Qt5Core 的 qVersion 为 5.15.1。见原生 `evidence/M1/F1-{process.txt,editor.log,official-layout.log,extract.py}`。旧版指定提交的隔离源码配置完成后未继续编译，没有替换官方 Qt。此项只验分发和实际装载，界面见 F2。

**F7 清单和窗口自动回归通过**　原生构建，`python Scripts/audit_sandbox.py G:/o3de build/sandbox-native/evidence/M1/F7-audit`，`ctest --test-dir build/sandbox-native -C profile -R "^(sandbox_A2|sandbox_A4|sandbox_A5|sandbox_hotkeys|sandbox_clipboard)$" -V --no-tests=error`。`F7-reopen-*` 前四项通过，独占剪贴板仍跳过。初版 Welcome 测试未找到装饰窗口内的消息框，超时见 `F7-test.log`。44 项与原菜单和 actions-cee.csv 一一比对，29 个已绑定，14 个禁用逐条核对原因，GameLift 仅有上游菜单引用。已测动态最近文件显示与清空、面板迟注册与注销、工具栏、Console 原图标打开已有变量动作并改值、Welcome 启动选项取消重开，以及 A5 各工具操作。设置导入导出沿用 A1 成功和拒绝记录，未操作系统文件选择器或逐一访问外链。新增两份原 QRC 和原图，174/291 可读。余下 117 为 TrackView 102、多视口 9、引擎关卡选择与新建各 2、启动图 2。`F7-audit/assets.csv` 记录 452 个独立磁盘文件与部署、上游一致，上游另 13 个为 Lambda、示例 Prefab 与图、脚本和 Script Canvas 翻译。无电影系统与 Python Runner，绘制工具、产品管线与游戏服务仍后置。

**B1 性能 两档宿主通过，十万节点超时**　原生 profile 用 `cmake --build build/sandbox-native --config profile --target CrossEngineEditor --parallel 1` 和 `ctest --test-dir build/sandbox-native -C profile -R "^(sandbox_luban|luban_formats)$" -V`，2/2。执行 `powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/cee_benchmark_luban.ps1 -Nodes N`，N 为 1000、10000、100000。证据在原生 `evidence/M1/B1-{shared-*,measure-*.log}` 及相应子目录 native.log、host.log。分支数 32 的临时树，每个编辑批次改一次选中节点局部平移，十帧拖动是连续十次 TransformBus 输入，不含显示等待。数值为单次测量，内存用进程 PrivateUsage 差值。

|节点数|原生模拟保留 200 份快照的字节数|宿主 100 次编辑增量 / 耗时|十帧拖动|撤销 / 重做 / 单独重建|
|---|---:|---|---|---|
|1,000|16,827,400|14,127,104 B / 58.19 ms|1.12 ms|481 / 510 / 532 ms|
|10,000|168,027,400|87,056,384 B / 698.49 ms|15.39 ms|41.61 / 45.26 / 46.97 s|
|100,000|1,680,027,400|宿主未到首帧|未测得|未测得|

原生 100,000 节点独立完成 100 次修改和双快照，11.22 s，Load 64.11 / 68.95 ms，Nodes 枚举 6.28 ms。完整宿主 180 秒内未完成首次镜像，探针终止，退出码 3。10,000 首轮总时限 180 秒不足，改为每阶段 180 秒后完成，性能仍不适合频繁回放。首轮 1,000 未选择节点，通知未连接，改为实际选择。按 UndoStack::GetTop 的当前游标，仅在代次、选择、字节完全相同时复用上条命令的不可变后态，无全局历史截断。后续重点是镜像批量装入和增量回放。

**F6 自动测试通过**　原生 6.2 增量构建，`QT_SCREEN_SCALE_FACTORS=1;2`，`CEE_MIXED_DPI=1` 后 `ctest --test-dir build/sandbox-native -C profile -R "^sandbox_luban$" -V --no-tests=error` 通过，移除后一个环境变量后 `-R "^sandbox_layout$"` 通过。主窗和原生表面实际从 DPR 1 到 DELL P2715Q 的 2，重新按坐标拾取、吸附位移 1.2、缩放 2.2、旋转 40°，逐一撤销。原布局代码只在恢复时纠偏，现在连接 QGuiApplication::screenRemoved。把副屏作为已移除传给同一处理函数，检查主窗、Inspector 标题可达、焦点与表面 DPR 回到主屏，复用用户根重启成功，另测越界及损坏布局。原生 `evidence/M1/F6-mixed-*`、`F6-layout-test.log`、`F6-recovered.png`。使用真实双屏、Qt 缩放及合成输入，未物理拔线或执行硬件拖靠。

**F3 部分通过**　原生 `cmake --build build/sandbox-native --config profile --target CrossEngineEditor --parallel 1` 后 `ctest --test-dir build/sandbox-native -C profile -R "^(sandbox_A5|sandbox_luban|sandbox_clipboard)$" -V --no-tests=error`，`evidence/M1/F3-final-*` 中 A5、Luban 通过。Qt 合成点击工具栏和菜单各触发一次，文本焦点恢复；Outliner 用原模型 MIME 及控件默认 CopyAction 投放给实体树，换父后一次撤销还原。移动、Esc、Unreal 旋转 40° 和缩放 2.2 均实测，AZ 栈未多写。`F3-input-sandbox_Clipboard.log` 首次独立 Windows 窗口站 Ctrl+C 修改了系统剪贴板，Ctrl+V 触发 0 次。已接入剪贴板变化刷新 Paste，复测窗口站被占，OpenClipboard 返回 5，见 `F3-station3-test.log`。新增测试只在独占非交互站运行，否则显示 Skipped，不能签收剪贴板修复。未用物理鼠标键盘，未验系统级拖动。

**F5 通过**　原生目录按 6.2 增量构建，`ctest --test-dir build/sandbox-native -C profile -R '^sandbox_luban$' -V --no-tests=error`。测试构建在真实 QSaveFile 临时文件只写一半模拟余量不足，完整刷新后 cancelWriting 模拟提交中断，另测文件被锁。对比原件、恢复文件、原生场景、选择、标题、dirty 和历史，解锁后重存、重开及两次只读核对成功。回放时先让选中键丢失，再让第二次原生 RestoreScene 返回失败。初测丢了仍有效的选择，修复为刷新后按存活原生键重选，验证实际两节点、清栈、标脏与再编辑撤销。见原生 `evidence/M1/F5-before-*`、`F5-*`，复测 1/1。未填盘、未模拟断电。现场主树起点 07d937a，Qt 6.11.1，Luban 沿用 cd2ed21 头及附录库，I:/luban 当前 5fbe26bcaa63，Godot 469659e06173 的 bin 与部署 DLL SHA256 相同。

**B4 阶段回归与交接**　2026-12-22，`feature/sandbox-parity`，回归代码 `b44b8a3`。下列结果覆盖本轮早期记录中对应的待测项。A7 与 B4 仍有未验条件。

| 结论 | 当前覆盖与边界 |
| --- | --- |
| 通过 | Null 11/11，原生 14/14。检查 8、9 个 VS 工程，`IEntityMirror` 7 个、`IMaterialSource` 8 个纯虚函数。Null 只读搬迁通过。Luban 已验证支持的变换场景、原生撤销、保存与独立读回。双屏同一缩放、Qt 混合缩放各 20 轮。Godot `StandardMaterial3D` 支持的样本完成编辑、预览及重开。 |
| 失败 | 最后两套 CTest 无失败。旧日志保留了本轮修复前的回放丢选择、拾取、历史重复、图标和材质等失败，见各条记录。 |
| 缺服务后置 | 第 5.1 节中的游戏与音频运行时、资产产品索引、序列、Python 执行器和具体绘制工具等。 |
| 未验证 | 上游 `G:/o3de/build/windows/bin/profile/Editor.exe` 配套 Qt 6.11.1，未找到指定的 Qt 5.15.2 可运行样本。尚缺同尺寸原版 UI、重启与物理鼠标键盘全流程对照。Qt 事件覆盖 Move 拾取、吸附、取消、撤销和相机平移，未逐一操作旋转、缩放、Outliner 拖放与系统剪贴板。尚缺磁盘写满、提交中断、原生回滚本身失败及大场景内存测量。Luban 用完整场景快照，开销随场景与历史增长。 |
| 其他后端 | Godot 带纹理材质、嵌套实例与 UID 场景写回，Filament 多场景和复杂 glTF 写回均未验收。rbfx 只编译了适配器，未完整链接和运行。加载冒烟仅验证样本启动和会话。 |

两套 `$dir` 分别取 `build/sandbox-null`、`build/sandbox-native`。在独立项目根执行，以下文件名均相对相应目录的 `evidence/B4/`。

```powershell
cmake --build $dir --config profile --target CrossEngineEditor --parallel 1  # rollback.log
ctest --test-dir $dir -C profile --output-on-failure --no-tests=error  # rollback-all.log
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/check_no_atom.ps1 -BuildDir $dir  # rollback-guard.log
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Scripts/cee_smoke_portable.ps1 -BuildDir build/sandbox-null  # rollback-portable.log
```

在 B1 部分回放修复前，`b8dbb1d` 的两套全量结果及搬迁、依赖见 `post-*.log`。原生 `b44b8a3` 在 VS 18 x64 下按 6.2 执行 `Scripts/cee_smoke_luban.ps1 -Bin $bin -Documents -GodotProject "$prefix/Godot" -FilamentScene "$prefix/Box with spaces.glb"`，Luban、Godot、Filament 和负例通过。样本路径及结果见 `rollback-samples.txt`、`rollback-engines.log`。三引擎分别 53、91、567 帧，启动和关闭各一次，violations=0，原始日志副本为 `rollback-{luban,godot,filament}.err`。`rollback-session.err` 单独来自 `EngineSessionTests` 的故意违规用例，按脚本第 47 行检查 7 次违规。

**B1 回放中途失败与选择**　2026-12-22。沿用延迟同步和过期回放后的临时场景，将仍有三个镜像的编辑器与旧版两节点产品短暂组合，让批次开始的选择指向该产品中不存在的节点。原生恢复成功，按键恢复选择失败。原实现回滚到三节点后又刷新一次，选择消失。`evidence/B4/rollback-before-test.log` 唯一失败为 `failed selection replay restores selection by stable key`。现在按执行撤销时抓取的状态回滚，已核实回滚成功时保留选择和此前的 dirty。仅在场景不匹配或回滚本身失败时另外重建镜像并标脏。两种失败都在退出 UndoStack 回调后清理历史。测试额外在提交后改选另一个节点，检查回滚后 AZ 实体已重建、原生键仍是改选对象、产品字节一致、场景仍脏、前进和后退均不可用。在原生目录重新构建并执行 `ctest --test-dir build/sandbox-native -C profile -R '^sandbox_luban$' --output-on-failure --no-tests=error`，1/1，见 `evidence/B4/rollback{,-test,-runtime}.log`。Null 全量 11/11，依赖检查和只读搬迁通过，见 Null `evidence/B4/rollback{,-all,-guard,-portable}.log`。未模拟原生恢复与回滚同时失败。

**B4 Luban 双屏与表面重建**　2026-12-22。`$env:CEE_LUBAN_STRESS='1'` 后 `ctest --test-dir build/sandbox-native -C profile -R '^sandbox_luban$' --output-on-failure --no-tests=error`，以默认缩放和另一个进程中的 `$env:QT_SCREEN_SCALE_FACTORS='1;2'` 各运行一次。两轮均使用真实的两台显示器和隔离桌面，LG HDR 4K 与 DELL P2715Q 默认实测 1.50/1.50，Qt 覆盖实测 1.00/2.00，未修改系统设置。每轮在拖动后、撤销前将 Inspector 浮窗移到另一块屏幕，最小化恢复主窗，销毁和创建视口 QWindow 的原生表面，确认交换链先释放再恢复，逐次比对场景字节、选择、dirty、可撤销并用 Qt 鼠标事件重新拾取。各 20 次，两个日志均 21 次 D3D12 ready（含首次），430/426 帧，均单次启动退出且 violations=0。随后实际撤销并完成独立重读。证据在原生 `evidence/B4/surfaces{,-test,-runtime}.log`、`mixed-{test,runtime}.log`。只确认 Luban 和这些事件，未代签其他后端、人工操作或原版 UI 对照。

**B4 Luban 恢复与失败保护**　2026-12-22。在生成的样本中改完节点后触发 SceneAutosave，核对仅一个恢复产品、原文件字节和标题未变、dirty 保持。Windows CRT 只读方式独占打开临时原件，手工保存失败，确认原件未改且保留修改，解锁后再存，逐字节比较手工保存和恢复副本。扩展 RunLuban.cmake 让两个文件分别由新原生运行时 `--verify` 读取，核对 5 个节点。与 B1 一起构建，`ctest --test-dir build/sandbox-native -C profile -R '^sandbox_luban$' --output-on-failure` 1/1，见原生 `evidence/B4/cancel2-test.log` 和 `cancel2-runtime.log`。另在 `Luban project EFy8WU4qai0M` 中单独验证两份文件，使用原生坐标清单，SHA256 均为 `D54FF8630C95A1A92B572B52AFB62FDAD696AB8E07119AFC5E12B5E25C7F2F17`，见 `locked-recovery.log`。未模拟卷空间耗尽、进程被杀或多显示器设备重建。

**B1 视口取消**　2026-12-22。参照 EditorTransformComponentSelection.cpp:1021，五种操作柄注册真实 TransformComponent ID，修正 BaseManipulator 退回通知所有组件的警告。拖动开始保留局部变换，Esc 先恢复局部值，原生快照若有差异则精确恢复并核实，再以鼠标释放结束操作柄批次。只恢复 AZ 变换的首轮仍产生历史，见原生 `evidence/B4/cancel-test.log`。增量构建和 `ctest --test-dir build/sandbox-native -C profile -R '^sandbox_luban$' --output-on-failure`，`cancel2-test.log` 1/1、`cancel2-runtime.log` 无原 Manipulators 警告。验证实时原生位移、Esc 后原生字节和 dirty 不变且无历史，再次拖动后单步撤销。自动输入覆盖 Move 轴向操作柄，未逐个验证旋转和缩放操作柄。

**B4 镜像改动后的后端冒烟**　2026-12-22。在 VS 18 x64 会话，原生 6053c8a 已链接版本，按 6.2 使用 `Scripts/cee_smoke_luban.ps1 -Bin $bin -Documents -GodotProject "$prefix/Godot" -FilamentScene "$prefix/Box with spaces.glb"`。样本从 build/samples 复制，前缀见原生 `evidence/B4/mirrors-samples.txt`，结果 `mirrors-engines.log`，运行明细在 `%TEMP%/cee-luban-f1ed4300-d453-428b-918a-2858dcab99c7`。三后端按 Luban、Godot、Filament 顺序分别 52、90、565 帧，均启动关闭各 1 次、violations=0，无 Trace::Assert/Error 和原生 ERROR。脚本也通过 Luban 旧版升级、只读验证、Null 文档及非法参数含 o3de 拒绝检查。此处只认定加载、帧和会话协议，场景编辑和材质按各自独立测试结论。

**B3 视口与镜像注册**　2026-12-22。使用临时 Luban 工程，在原生 QWindow 发送跨帧 Qt 鼠标事件。初测三档 DPR 均点击失败。诊断看到有效边界和一个缓存对象，但 visible=0；诊断时通过总线选中后能拖动，同时发现 AZ 栈多了一条记录。对照 EditorEntityModel::EntityRegistered 的上下文检查和 EditorEntityContextComponent::SetupEditorEntities，移除先于上下文的 Init。原生镜像用 ToolsApplication 的 AddIgnoredEntity 排除实体快照，在刷新、析构时移除，保留原生批次。移除诊断代选后重新构建，`ctest --test-dir build/sandbox-native -C profile -R '^sandbox_luban$' --output-on-failure` 1/1，原生 `evidence/B4/viewport{,2,3}*.log`。DPR 1.50，真实缓存可见、点击选中一个根节点，X 轴两帧拖动吸附至 (1.2,0,0)，一次撤销恢复同一场景字节且 AZ 栈顶未变，中键平移通过。仍有操作柄未绑定有效组件的警告，待单独修复。

**A6 延迟同步与过期回放**　2026-12-22。在新建的临时 Luban 场景暂缓主窗刷新，原生创建后验证 pending、dirty、阻止重复、重试失败保留字节、恢复回调后选择子节点，随后注入历史之外的原生场景替换。原来回放失败只清空历史，镜像仍可含旧实体。现在退出 UndoStack 回调后从当前后端重建镜像再废止历史，测试确认保留两个原生节点和 dirty，无旧历史。首轮测试友元被仅用于 main.cpp 的宏挡住，修正后原生 `ctest -C profile -R '^(sandbox_luban|sandbox_A6|luban_formats)$' --output-on-failure` 3/3，原生 `evidence/B4/delayed2*.log`。Null 全量 11/11，搬迁和依赖 8 项目通过，见 Null `evidence/B4/{host,all,portable,guard}.log`。本项测试的是原生状态已变化时拒绝历史，未模拟磁盘写满或恢复过程中断。

**A7 三档单屏缩放**　2026-12-22。原生构建 e7dbe80 的 Null 模式，独立桌面和空用户目录。分别取 `QT_SCALE_FACTOR=0.6666666667`、`1`、`1.3333333333`，在原生 `evidence/B4/DPR-<倍数>` 中对 A2、A3、A4 各执行 `cmake -DBIN=<bin/profile> -DPROBE=<tests/profile/CeeDesktopTests.exe> -DSTAGE=<阶段> -P <Code/Editor/Tests/RunDocuments.cmake>`。9/9 通过，无断言及会话违规，实际 DPR 1.00、1.50、2.00。三张 `sandbox_A2-*/window.png` 分别 1602×933、2403×1400、3204×1866。核对 100% 与 200% 图，单视口标题、两侧与底部标签和工具栏位置一致。Qt 6.11.1，未覆盖跨物理屏幕移动、原版运行对照和 CEE 材质浮窗。

**B4 Luban 格式保护**　2026-12-22。独立链接当前 SDK 与 `CEE_LUBAN_PREBUILT` 构建 LubanFormatTests。由测试可执行程序注册扩展组件并通过原生 scene::Bake 生成格式有效的输入，部署的 CeeLubanRuntime.dll 在独立的组件注册表中读取。先验证旧格式载入和升级后稳定键，依次拒绝非均匀、零、负缩放与未知组件，逐次比对当前场景完整字节和键不变。`cmake -S . -B build/sandbox-native`，增量构建后 `ctest --test-dir build/sandbox-native -C profile -R '^luban_formats$' -V --no-tests=error` 1/1，见 `evidence/B4/format-cmake.log`、`formats.log`。SDK 解析层的 skipping 1 record 为预期，编辑器拒绝接管该输入。

**B4 Godot 材质**　2026-12-22。`cmake --build build/sandbox-native --config profile --target CrossEngineEditor --parallel 1` 后 `ctest --test-dir build/sandbox-native -C profile -R '^sandbox_godot$' --output-on-failure`。初测 ResourceSaver 返回 31，修复后继续复现空纹理断言、视口材质失效、读回冲突，详见原生 `evidence/B4/godot-before*`、`godot*`。对照 I:/godot 的 Variant、SubViewport、Camera3D、Texture2D 与 Image 源码，持有文档及两个深度模式的强引用，卸载前释放，检查属性写入，空纹理用空路径，独立 World3D 和 Vector2i 尺寸，从纹理按实际格式取完整 RGBA8。`godot3-test.log` 1/1，Godot 4.8.dev 51105ccbe、OpenGL 3.3、DPR 1.50。新建、修改、取消关闭、撤销重做、保存退出后独立进程读取 StandardMaterial3D.metallic=0.75。`Code/Editor/Tests/Godot project 8XRDxoxyZXqy` 下 standard.tres、created.png 和 reopen.png 留存，两张图非空且 SHA256 相同，核对为球体。两个会话均无协议违规、无原生 ERROR。仍见隔离桌面 Windows 通用控件和线程优先级警告。未验纹理依赖和场景写回。

**B4 Luban 只读重读**　2026-12-22。在 VS x64 下按脚本 cl 参数构建 `LubanRuntimeTests`。保留原有生成入口，另加 `--generate scene.lbp nodes.txt [legacy.lbp]` 和 `--verify scene.lbp nodes.txt`。清单每行依次是十进制键、父键、禁用位、原生局部位置 XYZ、四元数 XYZW、统一缩放、带双引号的 UTF-8 名称，按广度优先与兄弟顺序。运行 `cmake -DBIN=... -DPROBE=... -DFIXTURE=... -P Code/Editor/Tests/RunLuban.cmake`，两次编辑器进程后以无 Qt 的新进程只读验证，初次清单误用编辑器坐标，按 EngineTransformConverter 确认 (3,-4,5) 对应原生 (3,5,4)，修正后 5 节点通过。`Scripts/cee_smoke_luban.ps1 -Bin $bin -VerifyScene $file -ExpectedNodes $manifest` 只读验证通过，错名反例被拒，两次核对 SHA256 未变。详见原生 `evidence/B4/read-only-ok.log`、`verify-script.log`、`reject-name.log` 与同目录样本。生成的三节点样本也已验证。

**A2 资产页图标**　2026-12-22。B3 的 A5 运行日志报 `:/Cards/img/UI20/Cards/warning.svg` 不存在。核对 AzQtComponents/Components/resources.qrc 后改为已注册的同名 PNG。原生增量构建，`ctest --test-dir build/sandbox-native -C profile -R '^(sandbox_A5|sandbox_godot)$' --output-on-failure` 中 A5 通过，`evidence/B4/asset-warning.log` 无原警告。新增 Godot 项失败另行处理，见 `evidence/B4/godot-before-test.log`。

**B3 通用资产编辑器**　2026-12-22。迁入 AssetEditorWindow.ui，复用 AzToolsFramework 的 AssetEditorWidget 与 AssetEditorTab。无 Asset Processor 时禁用依赖目录服务的打开操作，保留已注册类型的创建和另存。用 QSaveFile 核对写入和提交，修复指定路径时又弹出另存框、空页关闭递归、缺处理器和快捷键作用域。按 6.1、6.2 增量构建并运行 Null A4/A5/layout 3/3、原生 A4/A5/luban 3/3，见两套 `evidence/B3/assets*.log`。A5 新建 BenchmarkSettingsAsset，在中文路径写盘后独立反序列化核对 1024 字段并关闭重开面板。日志另见原版 AssetEditorTab 的 warning.svg 未打包，待改用现存资源。

**B3 控制台变量**　2026-12-22。按 ConsoleSCB.cpp 的 ConsoleVariableEditor 使用 QTableView 和代理筛选，改用当前 AZ::IConsole 枚举和读回。排除不可见命令，只读和受限变量不可编辑。两套 sandbox_A5 通过，用局部注册的真实整型变量从 7 改为 19，验证读回和重开。

**A5 工具栏焦点回归**　2026-12-22。新增可聚焦工具后，编辑器最后一次撤销会禁用有焦点的按钮，触发文本历史目标偏移。触发历史前先将工具栏焦点送回活动文本编辑器。两套 sandbox_A5 原始 toolbar retains text target 断言从 B3 tooling 失败到 panels 通过。

**B3 画笔和终端**　2026-12-22。原版 GlobalPaintBrushSettingsWindow 构造时直接解引用请求结果，先取得提供者再调原注册函数，保留绘制模式专用隐藏规则。复用 CScriptTermDialog 和原始 UI，无运行器时禁用 SCRIPT_INPUT 并给出原因。两套 B3 panels 的 sandbox_A5 实际开关窗口、修改并恢复画笔大小，核对一次通知和终端禁用状态。没有执行 Python，也未宣称绘制工具可用。

**B3 设置管理**　2026-12-22。对照 SettingsManagerDialog，接入四项通用设置的独立导入导出窗口。只导入类型、范围有效的副本，QSaveFile 提交成功才发布。随 B3 panels 回归，原生 sandbox_A1 验 UTF-8 路径导出、导入、拒绝无效设置与不可写目标，sandbox_A5 验原版入口和重开。

**B3 控制台、错误报告和活动页**　2026-12-22。复用 TracePrintFLogPanel 和 AZTracePrintFLogTab，按显示行筛选、复制，接 AZ::IConsole 单次执行、补全及会话历史。错误报告按需接已有和新增警告与错误。原版 ConsoleSCB 和 ErrorReportDialog 的旧 IConsole、游戏视口和引擎定位没有引入。新隐藏标签原先会把 Console 设为当前项（`evidence/B3/tooling-test.log`）。改为恢复标签组实际选中项。按 6.1、6.2 构建，和下列工具一起通过 Null sandbox_A4、sandbox_A5、sandbox_layout 3/3，原生 sandbox_A1、sandbox_A4、sandbox_A5、sandbox_luban 4/4，见两套 `evidence/B3/panels*.log`。测试向 AZ 注册临时命令，核对 Tab、执行一次、上下键、消息筛选与窗口关闭重开。

**B3 视口标题和状态栏**　2026-12-22。对照 EditorActionsHandler::InitializeViewBookmarkActions 和 LocalViewBookmarkLoader。沿用一个标题条和共用动作，恢复 12 组 Ctrl+F1…F12 保存和 Shift+F1…F12 定位，按后端、文档和用户隔离视角，直接作用已有相机，移动速度写回用户设置。状态栏从选集查询数量。两套 `evidence/B3/controls-test.log` 5/5、3/3，包含真实相机移位再恢复、速度配置、默认组合键、Luban 选中数量和原布局回归。尚未验真实鼠标与跨屏。

**B3 偏好设置**　2026-12-22。对照 EditorPreferencesDialog 和 CustomizeKeyboardDialog，通用设置通过反射控件编辑副本，Apply/OK 才发布。快捷键保留预览和冲突检查，Cancel 回到最后一次 Apply 的绑定及配置。搜索同时过滤反射树和快捷键表。与视口改动一同按 6.1、6.2 增量构建，分别执行 Null documents、sandbox_A2、sandbox_A5、sandbox_hotkeys、sandbox_layout 5/5 和原生 sandbox_A5、sandbox_hotkeys、sandbox_luban 3/3，见两套 `evidence/B3/controls*.log`。快捷键测试包含搜索、重置、取消、Apply 后重启和旧版迁移。

**B2 复制子树与换父**　2026-12-22。Luban 仅处理本运行时支持的变换场景。复制载荷以父级索引保留顺序，验证类型、变换与父索引后再写原生对象，失败清理新子树，粘贴和重复共用同一条编辑路径，按新原生键选择副本。重复改为同级。按 6.1、6.2 增量构建，原生 sandbox_luban 1/1，Null documents、sandbox_A5、sandbox_A6 3/3，见两套 `evidence/B2/clipboard*.log`。原生测试通过 SetParentRelative 换父并撤销重做，验证局部量和选择；重复一个两层子树，5→7→5→7→5，核对副本键、同名、禁用值及位置，拒绝坏载荷，最后独立进程重开。为保留用户剪贴板，自动测试走重复命令的同一序列化和粘贴路径。未代签桌面剪切粘贴、真实 Outliner 拖动或运行时中途失败。

**B1 原生撤销与保存点**　2026-12-22。核对 UndoSystem、ToolsApplication 根批次通知与 Luban Load/Bake。使用 URSequencePoint 和独立场景 UndoStack 保存编辑前后的完整原生产品及所选持久键。每次回放校验文档代次与产品，失败先尝试还原，在回调外废止失效历史。只对提供无损恢复的后端生成命令。菜单复用焦点路由，F2 通过 Outliner 请求进入改名。按 6.2 增量构建并运行 sandbox_luban，首次业务断言通过但捕获派生类分配器大小断言，`build/sandbox-native/evidence/B1/history-test.log`。SceneCommand 单独声明分配器后重建，`allocator-test.log` 1/1，包含连退连进、4 次预览合并、批次还原不入栈、改名分支、布尔与局部值、父子去重删除及反复恢复、保存点、切场景和独立重读。Null 同步版本（分配器修复前）documents、sandbox_A5、sandbox_A6 3/3，见 `build/sandbox-null/evidence/B1/history-test.log`，两套契约检查 `B1/check.log` 通过。实际手柄 Esc、回放故障注入及大场景开销待验。

**A7 自动回归**　2026-12-22，`22c77a8` 对应的代码，按 6.1、6.2 复用隔离目录。Null 重建、CTest 11/11、依赖及只读搬迁通过，见 `build/sandbox-null/evidence/A6/overlay*.log`。原生 profile 完整链接、CTest 12/12、依赖通过，见 `build/sandbox-native/evidence/A6/overlay.log`、`A6/after.log` 和 `A7/ctest.log`。VS x64 环境执行 `Scripts/cee_smoke_luban.ps1 -Bin build/sandbox-native/bin/profile -Documents`（实际传绝对路径）通过，见 `A7/smoke.log`，从该日志记录的样本另存交互副本，路径见 `A7/manual-copy.txt`。已检查本次 Null A2 首启截图，DPR 1.50，下方 Asset Browser 和 Console 同组，左右面板可见，视口工具栏右端有溢出菜单。与原版相比尚缺视口相机控件、状态栏选中数量等。无游戏运行时，Play 禁用。操作范围见 `Docs/SandboxReview/actions-cee.csv`。A7 未签收，未将进程自动化折算为真实鼠标建子节点、跨屏与原版视觉逐项验收。

**A6 原生写回、镜像和重读**　2026-12-22。按 6.1 和 6.2 构建。首次 Null 全量有 sandbox_layout 失败，测试保留启动通知监听，启动完成后才计时，重跑 11/11 和只读搬迁通过（`build/sandbox-null/evidence/A6/startup*`、`portable.log`）。原生编辑器首次完整链接见 `build/sandbox-native/evidence/A7/full.log`。新增 `ctest --test-dir build/sandbox-native -C profile -R ^sandbox_luban$ --output-on-failure`。初测真实父键相同但 AZ ID 在下一帧被更换（`evidence/A6/parent-test.log`）。核对 PrefabEditorEntityOwnershipService::AddEntities、PrefabUndoHelpers::UpdatePrefabInstance 和 InstanceUpdateExecutor。按批次接入实体，原生镜像排除自身过期模板回灌，保留其他实例传播。复测 `evidence/A6/overlay-test.log` 1/1。独立临时工程和用户根，菜单及 CreateNewEntityAsChild 建两层，非法父级拒绝、选择、名称、禁用、局部变换、相同值不标脏、保存后另一进程验证 5 个节点和稳定父子键。两进程均完成 D3D12 首帧且会话违规为零。

五套实现用 EditResult 回报变化，Luban 写回读验，失败恢复，桥接层抑制回声。三个构建的依赖检查 `evidence/A6/after.log` 通过。rbfx、Godot、Luban、Filament 另在 sandbox-engines 单独编译，见 `evidence/A6/*-edit*.log`。Filament 先生成 cee_filamat_resources 后复编通过。尚未验证所有后端拒绝回滚、延迟同步故障和真实鼠标操作，不能据此确认 A7。

**A6 依赖检查**　2026-12-22。`Scripts/check_no_atom.ps1` 旧匹配把 CreateResult 的普通字段初值 `m_key = 0;` 计成第八个纯虚函数，见 `build/sandbox-null/evidence/A6/guard.log`。改为匹配纯虚声明，除原有总数 7 外逐个按大小写检查全部七个方法名。对 sandbox-null、sandbox-native、sandbox-engines 执行 6.1 依赖检查分别 8、9、9 个工程通过，见各自 `evidence/A6/guard2.log`。

**B2 原生前置实验**　2026-12-22。A6 完整原生构建已经产出 CeeLubanRuntime.dll。按 Scripts/cee_smoke_luban.ps1 的 cl 参数，使用 VS 18 x64 开发环境，`cl.exe /nologo /std:c++latest /EHsc /MD /utf-8 /ICode/Editor/Source Code/Editor/Tests/LubanRuntimeTests.cpp`，输出到 `build/sandbox-native/evidence/B2-runtime/`，PATH 前置同配置 bin/profile，运行 `LubanRuntimeTests.exe scene.lbp`，compile.log 与 test.log 通过。在临时内存场景创建同名兄弟，按完整原生 Bake 和 Load 恢复删除前后两份场景，检查子树键、父键、顺序、标记及逐字节相等，拒绝使用已删除的父键。此项不代表编辑器回放通过。

**A6 创建和删除结果**　2026-12-22。IEntityMirror 保留七个纯虚函数。创建返回原生键、状态、镜像 ID 和诊断。桥接层按当前镜像解父键，拒绝不刷新，原生成功只创建一次，刷新后重定位并选择，待镜像时可从 Edit 重试。按 O/Plugins/ComponentEntityEditorPlugin/SandboxIntegration.cpp:429–455、551 处理显式父级局部坐标，视口投放用根级世界坐标。删除对选中父子去重，返回实际成功数量。Godot 按本地 node.cpp:2303 和 packed_scene.cpp:880 设置 owner。Filament 暂拒绝有父级的创建。

- 旧失败见 A5 的 followup-A6.log。按 6.1 增量构建后执行 `ctest --test-dir build/sandbox-null -C profile --output-on-failure --no-tests=error -R '^sandbox_A6$|^sandbox_A5$|^documents$'` 通过 3/3，见 `build/sandbox-null/evidence/A6/create2.log`、create2-test.log、rejection.log。初次缺测试接口头已修复。A6 已进入常规 CTest。按 A1 的 MSBuild ClCompile 分别单编四个后端。第一次 rbfx 编译需显式构造 EntityId，Filament 初次有返回类型错位，均已修复。见 `build/sandbox-engines/evidence/A6/{config,rbfx-create2}.log`、`build/sandbox-native/evidence/A6/{luban-create,godot-create,filament-create2}.log`。Diligent 委托 Null。真实创建与重读、待镜像异常和批量部分失败仍待验。

**A5 焦点与文档历史**　2026-12-22。移除材质面板两份 QShortcut，主菜单与工具栏动作共用焦点和历史可用性判断。焦点在输入框时只用本地历史，材质操作查活动 UUID，另一份文档的通知只更新自己的修改标记。场景暂禁用。按 6.1 增量构建并运行 `ctest --test-dir build/sandbox-null -C profile -R '^documents$|^sandbox_A5$' --output-on-failure --no-tests=error`。首轮 focus-test.log 的隔离桌面没有激活主窗口，保留三条失败，测试增加激活和焦点断言。最终 `build/sandbox-null/evidence/A5-menu/active.log`、active-test.log、active-documents.log、active-A5.log 通过 2/2，日志只对 b.json 各执行一次撤销、重做。浮动面板和原生材质未验证。

**A5 菜单与工具栏**　2026-12-22，`feature/sandbox-parity`。对照 O/Core/EditorActionsHandler.cpp:1803–2042 与 O/CryEdit.cpp:1909–1944。保留原 CSV，新增 [逐项记录](Docs/SandboxReview/actions-cee.csv)。bound 表示已绑定，未逐个打开外部网页。GameLift 仅有上游菜单引用。Show Log 打开实时日志，Welcome 和 About 使用独立宿主信息。单独保留 CEE 默认工作区命令。原生没有场景过滤器时限制新建、打开和另存。切换网格、角度与缩放吸附分别复用同一 QAction。键位迁移版本 2 追加定位、首选项及文档链接。

- 按 6.1 增量构建，`ctest --test-dir build/sandbox-null -C profile --output-on-failure --no-tests=error -R 'sandbox_A5|sandbox_hotkeys|sandbox_A4'` 通过 3/3。见 `build/sandbox-null/evidence/A5-menu/` 的 before-test.log（6/44，3 项失败）、first.log、first-test.log 和 actions.log（43/44）。原生 6.2 的完整构建写入 `build/sandbox-native/evidence/A7/full.log`。键位改绑、面板复用、播放禁用、吸附开关通过。命名布局、定位输入和帮助对话框尚未逐项操作。

**A5 五个共用动作及快捷键迁移**　2026-12-22，`feature/sandbox-parity`。对照 `O/Core/EditorActionsHandler.cpp:244–414、610–661`，在 `C/Window/CeeActionIds.h` 使用原版新建、打开、保存、撤销、重做 ID。ActionManager 的同一 QAction 在主菜单和主工具栏各出现一次。迁移前 `build/sandbox-null/evidence/A5/before-editor.log` 记录 1/44、10 个失败。现有 ID 6/44，含 A4 出厂布局。这里只核对注册、绑定和指针复用，完整 44 项分类和按焦点实际触发待做。

- `C/Window/CeeHotKeys.*` 在读取 HotKeys 前把旧值备份到 `HotKeysBackup/v0`，保留新键和用户显式清空的键，写入后同步，再移除旧键并置 `HotKeysVersion=1`。启动时已占用的默认快捷键优先，冲突的自定义值留在配置中，本次不绑定并写警告。首选项阻止重复键，只修改或恢复选中的命令。主窗先刷新注册菜单再收集命令，按 QAction 指针去重，加入主工具栏与上下文菜单。首选项两个 Card 使用 `setContentWidget`。
- 按 6.1 重新配置、构建并运行全套 CTest、依赖检查与只读搬迁。Null 证据在 `build/sandbox-null/evidence/A5/`。首轮 `bindings-first-edit.log`、`empty-table.log`、`empty-table.png` 记录空表。填充菜单后，`commands-conflict.log` 证实测试中原选 Ctrl+Alt+P 已被首选项占用，优先级用例改用 Ctrl+Alt+F10，保留 Ctrl+Z 冲突用例。最终 `migration.log`、`migration-ctest.log`（10/10）、`migration-A5.log`、`migration-guard.log` 和 `migration-portable.log` 通过。`sandbox_hotkeys` 用同一临时用户目录启动四次，核对备份和优先级、重启、真实首选项单项恢复、拒绝冲突并改键、再次重启，见 `hotkeys_*.log` 与 `shortcuts.png`。原生按 6.2 重新配置并按 A1 执行 ClCompile。初次单编缺 RTTI 头，补齐后 `CeeHotKeys.cpp`、`CeePreferencesDialog.cpp`、`CeeActionsHandler.cpp`、`EditorMainWindow.cpp` 通过，见 `build/sandbox-native/evidence/A5/` 的 `bindings2-*.log`、`commands-*.log`、`migration-*.log`。另用 6.3 的 `cmake ... -DSTAGE=A6 -P Code/Editor/Tests/RunDocuments.cmake` 复查失败用例，见 Null `evidence/A5/followup-A6.log` 和 `sandbox_A6.log`，拒绝创建后 dirty 和标题未保持，仍有 1 项失败。

**A3 第 4 步资产窗口**　2026-12-22，`feature/sandbox-parity`。按 `G:/o3de` 的 `8b6d1afa` 同路径迁入 `E/AzAssetBrowser/AzAssetBrowserWindow.{h,cpp,ui}`。接入 CMake 自动生成 UI 和 moc，验证后移除过渡面板。主窗保留材质和模型双击分流，其他本地文件由 Qt 6 打开。复用 `AssetBrowserDock` 和原版 1 至 9 的编号范围，额外窗口默认并排。按来源窗口处理收藏定位，额外窗口关闭释放内容，布局恢复重建。共享服务持有 TickBus，搜索结果高亮从当前列表取代理。文件源没有产品类型，保留文本搜索与收藏，未启用产品类型选择。项目根直接含文件，缩略图从实际根遍历，路径列以 `.` 表示项目根，子项由父目录生成路径。

- 按 6.1 配置、构建、CTest、依赖检查及只读搬迁。见 `build/sandbox-null/evidence/A3-window/`。接入前 `before-A3.log` 复现原版窗口和视图缺失。首轮消除表格重复布局。隔离桌面在绘制后才有缩略图几何，`views1-A3.log`、`views2-A3.log` 记录绘制前的失败。最终 `views3.log`、`views3-A3.log`、`views3-ctest.log`（8/8）、`views3-guard.log`、`views3-portable.log` 通过。见 `thumbnails.png`、`thumbnail-search.png`、`browsers.png`、`picker.png` 和 `layout_*.log`。测试覆盖 Null 空项目、嵌套文件、树选择恢复、表格、搜索列表、缩略图绘制、收藏重定位、第二窗口筛选与关闭重开、重启恢复、属性回填和取消。保留静态库 sqlite3 缺 PDB 的 LNK4099。
- 拖放只验证列表 MIME 含视口消费的本地 URL。测试进程为 Null 文档工厂额外注册 `.material` 后缀，双击打开一个 JSON 测试文档。尚未验收实际鼠标投放、真实材质格式、后端资源分配、系统关联程序和无数据源的预览。原生按 6.2 配置，以 `MSBuild.exe .../CrossEngineEditor_autogen.vcxproj /p:Configuration=profile /p:Platform=x64 /p:BuildProjectReferences=false` 生成 UI，按 A1 单编服务、窗口、主窗、注册表和布局，见 `build/sandbox-native/evidence/A3-window/` 的 `autogen.log`、`views-*.log`、`final-*.log` 和 `views3-guard.log`。未链接或运行原生编辑器。

**A4 固定 Inspector**　2026-12-22，`feature/sandbox-parity`。在 `EditorMainWindow` 和 `ViewPaneRegistry` 用 `InspectorDock` 的独立 ADS 实例取代原先的 Qt 工具窗。按上游 `Plugins/ComponentEntityEditorPlugin/SandboxIntegration.cpp:244–275` 调用 `SetOverrideEntityIds` 并更新标题。只接受当前能找到的实体，保留原有四个上限。额外实例使用独立 UUID。当前没有跨进程可验证的原生对象标识，退出不持久化运行时指针或 AZ 实体 ID。重启时移除失去绑定的空容器，保留其他布局。跨进程恢复具体对象仍需后端提供可重定位的标识。

- `build/sandbox-null/evidence/A4/pin-red.log` 记录旧实现没有独立 ADS 实例、外部关闭等待超时。使用第 6.1 节构建、测试、检查与只读搬迁命令，见 `pinned.log`、`pinned-test.log`、`pinned-ctest.log`（8/8）、`pinned-guard.log`、`pinned-portable.log`。新增用例经 EditorRequests 固定当前 Null 根实体，验证拒绝无效目标、锁定、释放、带固定窗口退出和重启后移除失效绑定。原生配置按 A1 分别编译 `EditorMainWindow.cpp` 和 `ViewPaneRegistry.cpp`，见 `build/sandbox-native/evidence/A4/pinned-*.log`，未链接或运行原生编辑器。
- 在 A4 的 `followup/` 下以 `RunDocuments.cmake` 单独运行 `-DSTAGE=A2`，按 A2 的 QT_SCALE_FACTOR 复测 DPR 1.00 和 2.00，通过。100% 截图中主标题已完整显示。A5、A6 分别仍有 10、1 个预期失败，原版动作 ID 目前 1/44，为出厂重置。实际鼠标拾取、拖靠、自动隐藏、原版和混合 DPI 对照待验。
- A3 第 4 步仅核对源码，尚未复制。上游 `AzAssetBrowserWindow.cpp:124` 把代理传给共享模型，`T/AssetBrowser/AssetBrowserModel.h:117` 只存一个裸指针，`Views/EntryDelegate.cpp:233` 从中取筛选器。多窗口应验证按视图查找筛选器，关闭任一窗口后其余窗口和选择器仍可搜索。保留 `CeeAssetBrowserPanel::OpenOrAssignEntry` 的跨引擎分流以及 `CeeAssetBrowserService` 的单模型。

**A4 布局与回退**　2026-12-22，`feature/sandbox-parity`。新增 `C/Window/PaneLayout.*`，按上游 `QtViewPaneManager.cpp:1137–1197` 的比例分配当前可用空间。主窗几何由 wrapper 保存，ADS 浮窗通过 `HasNoWindowDecorations` 保持顶层。保存前核对 ADS 的 XML、实际开关、分组、标签和浮动状态。按存储键和实例键重建，保留旧无清单数据入口。出厂动作 `o3de.action.layout.restoreDefault` 与手动 `Workspaces/Default` 分开。

- 按 6.1 增量构建。新增 `ctest --test-dir build/sandbox-null -C profile -R '^sandbox_layout$' --output-on-failure --no-tests=error`。同一临时用户根连续启动 7 次，保存、重启、旧格式、损坏、版本不符、缺失面板、错误几何全部通过。验证第二实例的内容、移出屏幕的浮窗回到可见区域、Console 活动标签、Material Preview、损坏工作区保持当前状态、显式加载和出厂重置。失败会话退出后比对四个原键，未覆盖。没有物理拔除显示器。
- 见 `build/sandbox-null/evidence/A4/`。实装前 `layout-red.log` 缺版本、清单和初始尺寸。实装后 `layout-test.log` 中手动失败用例混用 QVariant 和字符串，改为分别验证原始字节及布局。最终 `layout-check.log`、`layout-check-test.log`、`layout-ctest.log`（8/8）、`layout-guard.log`、`layout-portable.log` 通过。DPR 1.5 下左右宽 240/320，资产内容高 188 逻辑像素。见 `layout-window.png` 和 `layout_*.log`。重置过程中 Windows 报告一次 wrapper 请求高 1400、实际高 1355 物理像素，保留警告，混合 DPI 拖动待测。原生配置按 6.2 重新配置并按 A1 单编 `PaneLayout.cpp`、`EditorMainWindow.cpp`、`ViewPaneRegistry.cpp`，见 `build/sandbox-native/evidence/A4/layout-*.log`，9 工程依赖检查通过。

**A4 面板动作**　2026-12-22，`feature/sandbox-parity`。`CeeActionsHandler` 通过注册表回调增量更新 Tools、View 和 Tools 工具栏。ActionManager 保留动作，注销清空快捷键并禁用，重注册后按名称找到当前工厂。原版 `shortcut`、`optionalMenuText`、`showInMenu`、`showOnToolsToolbar` 和图标已接入。`CeeDocumentTests` 发送 `ShortcutOverride` 和 `KeyPress`，验证菜单和快捷键分别只调用一次工厂，以及迟注册、移除、复用与替换工厂。

- `build/sandbox-null/evidence/A4/unbound-editor.log` 记录实装前 7 个失败。按 6.1 增量构建和测试，`actions.log`、`bindings-editor.log`、`bindings-ctest.log`（7/7）、`bindings-guard.log`、`bindings-portable.log` 通过。按 A1 单独编译原生配置 `CeeActionsHandler.cpp` 与 `ViewPaneRegistry.cpp`，见 `build/sandbox-native/evidence/A4/actions-*.log`，依赖检查通过。A5 通用动作和焦点路由尚未修改。

**A4 启动与面板生命周期**　2026-12-22，`feature/sandbox-parity`。按 6.1 配置、构建和测试，增加常规 `sandbox_A4` 及只读搬迁用例。日志在 `build/sandbox-null/evidence/A4/`。用 6.3 的 `RunDocuments.cmake`（`-DSTAGE=A4`）复现 6 个失败，见 `before.log`。`first.log`、`extended.log`、`core-ctest.log`（7/7）、`core-A4.log`、`core-guard.log` 和 `core-portable.log` 通过。原生配置按 A1 的 MSBuild 命令分别编译 `CrossEngineEditorApplication.cpp`、`ViewPaneRegistry.cpp`、`EditorMainWindow.cpp`，见 `build/sandbox-native/evidence/A4/first-*.log`，9 工程依赖检查通过。

- 应用发布主窗后按 `RCW` 顺序各通知一次。实测中央 Dock 先于工具 Dock，主窗通知时 CEE Gizmo 总线已有处理器。ADS 下方为资产和 Console 标签组。材质两个 Dock 默认关闭，打开文档时创建内容并绑定预览，文档取消和保存回归通过。
- 覆盖普通工厂、按 WId 的回调、重复打开、销毁重建、隐藏、关闭拒绝、注销、重复名与存储键、两个实例及旧接口无副作用。`core-window.png` 中 DPR 1.5 的主标题可读，但底部仅约 63 逻辑像素，下一批按上游 `QtViewPaneManager::RestoreDefaultLayout` 的 25%、20%、15% 调整。尚未验证鼠标实际拾取、动态动作、跨进程恢复和固定 Inspector。

**A3 共享模型与选择器**　2026-12-22 按 6.1 增量构建。应用在创建主窗前注册唯一的 `C/Application/CeeAssetBrowserService`，保留一个根条目和模型。面板、选择器和属性自动补全共用后端文件树。原版选择器使用路径到文件条目的两张缓存表，编号只在本轮刷新中有效。收藏以规范工作项目和后端分组，按路径重建。未启用 AssetDatabase 或伪造产品 ID。

- `build/sandbox-null/evidence/A3/` 下 `multi.log`、`ctest.log`、`guard.log` 和 `portable.log` 均通过。执行 `ctest --test-dir build/sandbox-null -C profile -R '^sandbox_A3$' --output-on-failure --no-tests=error` 可单独复测。只读搬迁也运行选择器。复核旧注册表导出内容与 A0 启动前一致。原生配置用 A1 的命令分别编译 `CrossEngineEditorApplication.cpp` 和 `CeeAssetBrowserService.cpp`，9 个工程的依赖检查通过。
- `sandbox_A3.log` 与 `picker.png` 记录了三份 JSON 预选中间项、排除 TXT、多选三项、关闭清除结果和材质 `PropertyStringFilePathCtrl` 回填及取消。选择器内两次刷新合并到调用方读完结果后的一次模型重置，就绪通知仅一次，收藏重定位成功，源文件建议从 4 条变为 5 条，产品建议为 0。另以两个项目共用一份临时设置启动两次，`favorites.log` 记录两个不同的收藏分组。无本地设置提供方时，树视图只在内存保存快照。
- 初次构建暴露了材质工具缺少 BehaviorContext 头文件的问题，已显式包含并单独编译新服务。早期测试的后缀表达式不满足 `RegExpFilter` 全名匹配，离屏忙碌图标依赖窗口可见性，材质测试等待装饰窗口超时。修复后验证完整文件名、实际绘制和装饰窗口内的对话框。
- 仍使用过渡资产面板，保留旧树视图开关。原版多窗口、列表、表格、缩略图、搜索与展开状态跨重启、带真实产品的属性选择、浮动停靠和混合 DPI 未验收。主窗和选择器截图左上角的标题均有省略，A4 时核对。按 `RunDocuments.cmake` 单独重跑 A4–A6，仍有 6、10、1 个预期失败，见对应 `sandbox_A*.log`。

**A2 首批资源与样式**　2026-12-22 从原版补齐 169 项，原文件未覆盖。按第 2 节再次预检为 0。另复制原版单行 `EditorCryEdit.rc`。按 6.1 增量构建和回归，增加常规 `sandbox_A2`，搬迁副本也执行该测试。日志和截图在 `build/sandbox-null/evidence/A2/`。原生配置按 A1 的命令重编应用源文件并重跑依赖检查，见 `build/sandbox-native/evidence/A2/`。

- `verify.log`、`ctest.log`、`guard.log`、`portable.log` 均通过。按 A0 命令审计到 A2 目录，`resources.csv` 和 `sandbox_A2-150.log` 可逐项对照。291 个 URL 中，首批 172 个全部打开并读完。余下 119 个分别来自 ConsoleSCB 1、LayoutConfigDialog 9、LevelFileDialog 2、NewLevelDialog 2、StartupLogoDialog 2、WelcomeScreenDialog 1 和 TrackViewDialog 102，按第 2 节随窗口迁入。452 个独立树磁盘资源与上游和部署文件逐个比较一致，见 `assets.txt`。
- `ctest --test-dir build/sandbox-null -C profile -R '^sandbox_A2$' --output-on-failure --no-tests=error` 在当前桌面实测 DPR 1.50，另设进程级 `QT_SCALE_FACTOR` 为 `0.6666666666666666` 和 `1.3333333333333333` 得到 DPR 1.00 与 2.00。三组 `window-*.png` 和 `sandbox_A2-*.log` 均已归档。验证 QSS、ICO 和 SVG 正常与禁用解码、组件反射和隐藏、ADS 活动标签实际调色板。Windows `ExtractIconExW` 返回一个图标组，可提取大、小图标，见 `icon.log`。
- 未验收资源管理器人工对照、原版同尺寸 UI 和跨屏交互。100% 截图中标题显示为省略文字，需在 A4 检查标题栏和布局。单独通过 `RunDocuments.cmake` 重跑 A3–A6，分别有 6、6、10、1 个预期失败，详见 `sandbox_A3.log` 至 `sandbox_A6.log`。

**A1 路径与回归**　2026-12-22 按 6.1 在原隔离目录增量构建，清空 `CEE_SANDBOX_PROBES`。常规测试包含 `session`、`documents`、`sandbox_A1`、`invalid_paths`。日志在 `build/sandbox-null/evidence/A1/`，见 `material-rebuild.log`、`ctest.log`、`sandbox_A1.log`、`guard.log`、`portable.log` 和 `profile.log`。早期 `*-before-material-fix.log` 记录了材质只允许安装目录的旧限制。修复后中文项目、循环目录联接、空项目、拒绝无效路径、别名、设置迁移和恢复副本均通过。故意用同名目录阻挡恢复写入会报告一次警告。便携测试临时拒绝当前用户写入新复制的安装目录，从其他目录启动，退出后解除该限制。

- 默认用户根为 `%LOCALAPPDATA%/CrossEngineEditor`。首次从 HKCU、程序旁的 `cee_preferences.setreg` 及 `user/UserSettings.xml` 导入，备份在 `Legacy`，已有新值优先。用临时 LOCALAPPDATA 连续启动两次，备份与旧注册表未变。独立覆盖 `CEE_USER_ROOT` 必须是可写绝对路径，不从真实用户导入。材质使用显式工作项目，无项目用用户根的 `Materials`，Null 资产树仍为空。
- `Recovery` 下按后端、规范项目与文档分开。编辑器 Prefab 走快照。Luban 和 Godot 声明可向显式路径保存副本，原生读回待验。rbfx 的 `Scene::FinishSaving` 会改变文件名和校验值，Filament 外部资源相对路径缺少重定位保证，这两个后端暂时停用自动保存并提示。
- `cmake --preset windows-native -B build/sandbox-native` 后构建 `cee_filamat_resources`，再以 `MSBuild.exe /t:ClCompile /p:Configuration=profile /p:Platform=x64 /p:BuildProjectReferences=false /p:SelectedFiles=<绝对源路径>` 分别编译 Luban、Godot、Filament 适配器和应用源文件。依赖检查 9 个工程通过。SDK 快照不再向上查找 CEE 的 Git 标签。核对 `Engine.h` 与 `Scene.h` 分别匹配附录的 d15885c49 和 cd2ed21，仅证明该头文件一致。

**A0 基线和缺口复现**　2026-12-22 用 6.1 的工具链和新目录构建。Windows SDK 10.0.26100.0，Qt 6.11.1，MSVC 19.52，Qt 隔离桌面实测 DPR 1.50（PowerShell 的 GetDpiForSystem 返回 96），所有可选后端与 Tracy 关闭。原始 CSV 保持不变，清单复核与运行验证分开。下表列出本批范围和后续验收项。

| 任务 | 上游来源与依赖 | CEE 落点与测试 | 本批状态 |
| --- | --- | --- | --- |
| A2 | `Style/resources.qrc`、`MainWindow.qrc`、`CryEdit.cpp` 和 StyleManager | `E/Style`、`E/MainWindow.qrc`、应用与主窗，`sandbox_A2` | 首批 0/172，历史清单 0/291 |
| A3 | `AzAssetBrowser`、AssetSelectionModel、AssetPickerDialog | `C/Application` 共享模型与 `E/AzAssetBrowser`，`sandbox_A3` | 缺请求处理器、就绪通知和选择结果 |
| A4 | `MainWindow::RegisterStdViewClasses`、ComponentEntityEditorPlugin、EditorEvents | `C/Application`、`C/Window/ViewPaneRegistry`、ADS，`sandbox_A4` | 通知与测试面板工厂未触发，默认布局待改 |
| A5 | `Core/EditorActionsHandler.cpp` 和 ActionManager | `C/Window/CeeActionsHandler`、首选项，`sandbox_A5` | 原 ID 0/44，五个旧 ID 仍注册 |
| A6 | SandboxIntegration、EditorRequests 和 IEntityMirror | 应用、主窗、镜像与后端，`sandbox_A6` | Null 拒绝创建后 clean 变 dirty |
| B3 与后续 | 其余标准窗口、插件与条件服务依第 4、5 节 | 按窗口迁入原路径并补交互测试 | 尚未验收 |

在独立项目根使用以下命令复核。审计脚本只读取上游，输出 `files.csv`、`resources.csv`、`actions.csv`、`registrations.csv`。1,208 个跟踪路径、44 个字面动作的菜单和行号、原表 292 个资源条目与上游一致。另计 `ReflectedPropertyCtrl.qrc` 的 2 个 URL、EditorAssetImporter 的 7 个、ProjectSettingsTool 的 4 个，共 304 个不同 URL。另计项跟随所属窗口，不计入原表的 291 个。注册报告含十个标准入口、插件、总线实现和通知位置，行数不代表独立面板数。

```powershell
python Scripts/audit_sandbox.py G:/o3de build/sandbox-null/evidence/A0
cmake --preset windows -B build/sandbox-null -DCEE_ENABLE_DOCUMENT_TESTS=ON "-DCEE_SANDBOX_PROBES=A2;A3;A4;A5;A6"
cmake --build build/sandbox-null --config profile --target CrossEngineEditor --parallel 1
ctest --test-dir build/sandbox-null -C profile -R '^sandbox_A[2-6]$' --output-on-failure --no-tests=error
cmake --preset windows -B build/sandbox-null "-DCEE_SANDBOX_PROBES="
```

未实现的反例应返回失败。各次运行在 `build/sandbox-null/Code/Editor/Tests` 下创建独立目录，本轮 A2 截图已另存 `evidence/A0/window.png`，A3 测试项目在 `sandbox_A3-rcuw3cTNe2rR/Picker project`。新增测试按结果逐项转入常规 CTest。以下完整验收清单仍适用。

| 测试位置 | 应执行的检查 |
| --- | --- |
| `E/Tests/CeeDocumentTests.cpp` 与测试专用监听器 | A1 的三类路径，A2 的 URL 与图标解码，A3 的四个请求和取消，A4 的通知、工厂、多实例、默认布局及损坏恢复，A5 的五个 ID 和焦点，A6 的失败标脏。每个断言输出具体窗口、键或错误，全部通过才打印成功标记 |
| `E/Tests/CeeDesktopTests.cpp`、`RunDocuments.cmake`、`Tests/CMakeLists.txt` | 外部检测实际显示、模块位置、超时、退出码和日志。为布局保存与恢复启动两个进程，共用该用例独占的设置。对损坏值、缺面板和副屏断开分别建用例。进程内 Qt 断言通过标记和失败日志传给 CTest |
| `E/Tests/LubanRuntimeTests.cpp`、`Scripts/cee_smoke_luban.ps1` | 新增只读验证模式，输入 CEE 编辑后的文件和预期节点数据，禁止沿用现有生成模式覆盖被测文件。独立进程重新 Load，比较对象键、父键、顺序、属性和局部变换。补 `--engine=o3de` 返回 2 的回归用例 |
| 完整构建产物与实际输入 | 固定语言、字体、空设置和同一逻辑窗口大小，优先 1600 × 900。原版和 CEE 在 100%、150%、200% 及混合 DPI 对照首启、浮窗、材质、资产选择和重启，检查裁切、对齐、图标、焦点、拾取与拖放。记录 Qt 版本的字形差异。缺少原版运行样本时标为待验 |
| 实际编辑往返 | 使用样本副本，以鼠标和键盘完成 A6、B1、B2 的步骤，再测试取消关闭、保存失败、修复后保存、完全退出和重开，验证持久化值与可用动作。不可只比较帧数或标题星号 |

每个阶段在构建目录归档命令和日志、基线与结果截图、样本前后清单、原生读回、已知差异和未测项。结果按“通过、失败、缺服务后置、未验证”分别列出。**2026-12-22 方案合并时的验证记录**　当时仅复核源码和清单、试跑 A2 只读预检、核对本机预设和 CTest 清单，在既有 `build/windows` 上重跑 `session` 和 `check_no_atom.ps1`。未重新编译宿主、运行新 UI 或进行真实后端编辑验收。

## 附录　2026-12-21 独立构建基线

以下保留原版方案中已经执行的迁移、依赖版本和验收记录，便于复现与回归。记录对应当时的工作树，不能据此认定 A、B 已完成。旧程序位于 `build/windows/bin/profile/CrossEngineEditor.exe`，可带 `--engine=null` 启动。原生日志在 `build/logs` 和 `build/logs/desktop`。

### 已复制的源码与框架适配

| 新位置 | 来源及保留内容 | 独立化处理 |
| --- | --- | --- |
| `Code/Editor/Source`、`Tests`、`cmake` | 原 `Gems/CrossEngineEditor/Code` | 保持内部目录、头文件路径和源清单，原生 CMake 可执行目标，C++23 |
| `Code/Framework/{AzCore,AzNetworking,AzFramework,AzQtComponents,AzToolsFramework}` | 同名上游源码和平台目录 | 实体文件副本，继续使用上游 `*_files.cmake`，逐库声明目标，C++20 |
| `Code/Editor/Style` | 原版 Editor 样式 | 保持 `AzQtComponents/Components/resources.qrc` 的相对引用 |
| `Assets/Editor` | 原版 Fonts、Icons、Styles、UI | 构建同步到程序旁，保留磁盘图标和样式搜索路径 |
| `Assets/Engine` | include.filetag 和 exclude.filetag | 保留 AzFramework 文件标签服务激活时所需的默认规则 |
| `Assets/Filament`、`TestAssets/MaterialTypes` | CEE 材质和两份 schema | 修正 `MaterialSchemas.qrc` 相对路径，两份 JSON 通过 Qt 资源加载 |
| `Registry` | 上游 application_lifecycle_events、asset_browser_excludes、fileio、prefab、streamer | 只部署通用配置，排除 Tools Gem 清单与项目注册信息 |
| `cmake/AzAutoGen.py` | 上游生成器 | 从本地 XML 和 Jinja 模板生成 CorePackets，输出仅在构建树 |
| `External` | ADS、Tracy 客户端、Diligent D3D12 相关源码 | 保留各自版权文件，去掉原仓库的 Git 链接和运行时依赖遍历器 |
| `3rdParty` | 本机第三方包及可选 SDK 缓存 | Git 忽略，允许指定另一套包目录。没有 AZ 二进制依赖 |

1. `AzCore` 提供 AZStd、反射、序列化、EBus、分配器、路径和注册表。独立版在 `SettingsRegistryMergeUtils.cpp` 中使用程序目录解析框架根和项目根。跳过祖先目录和已注册引擎的匹配、全局 Gem 清单枚举，固定宿主名。保留 `ToolsApplication::Start` 的根目录检查。`ComponentApplication.cpp` 关闭用户级覆盖和启动配置读取，应用仍读取程序旁的 `Registry`。
2. `AzNetworking` 是 `AzFramework` 的传递静态依赖。`AzFramework.NativeUI` 保留本地窗口与输入服务。`AzFramework` 的通用实体、文件、资产与应用服务作为框架整体保留。没有把使用频率低的框架类逐个删掉。
3. `AzQtComponents` 提供 Qt 主题、控件、窗口装饰与资源。`AzToolsFramework.Static` 和 `AzToolsFramework` 提供工具服务、操作与面板。启用 AUTOMOC、AUTOUIC、AUTORCC，保留原清单中的 unity 排除项。Qt 6 的 uic 要求信号接收者使用对象名，`PerforceSettings.ui` 的两个按钮连接改为实际根对象 `PerforceSetting`。SQLite 的 Windows 静态库带有 LIBCMT 默认指令，AzToolsFramework 链接时排除这一项，沿用宿主的动态 CRT。
4. `Code/Editor/Source/main.cpp` 保留 `m_loadDynamicModules=false`。应用类继续按 `GetCurrentConfigurationName()` 设置特化，按命令行选择后端。材质编辑器的 `Vendor/AtomToolsFramework` 仅保留已经在 CEE 中使用的文档、动态属性与 Inspector 源码。没有导入 Atom 渲染库。

### 可选引擎和依赖

本机工具链为 CMake 4.4.2、Visual Studio 18 2026、MSVC 19.52、Qt 6.11.1、Python 3.14 和 Jinja2 3.1.2。预设使用 VS 18 的 x64 生成器。Qt 需要 Core、Gui、Widgets 的私有头以及 Svg、SvgWidgets、Xml、OpenGL、OpenGLWidgets、windeployqt。Qt 私有头与 DLL 必须来自同一构建。Windows 桌面测试需要可创建独立桌面的登录会话。

`cmake/Dependencies.cmake` 是依赖目录名的准确清单。除 Qt 外使用 Lua 5.4.4、RapidJSON 1.1.0、RapidXML 1.13、zlib 1.2.11、zstd 1.35、cityhash 1.1、lz4 1.9.4、OpenSSL 1.1.1o 和 SQLite 3.37.2 对应的发行包。它们提供各自的 Find 模块。保留 `3rdParty::` 和 `AZ::` CMake 名称以减少源码差异。Python 仅运行本地生成器，缺少 Jinja2 时可在同一解释器执行 `python -m pip install Jinja2`。

| 选项 | 依赖和行为 |
| --- | --- |
| `CEE_ENABLE_RBFX` | `CEE_RBFX_ROOT` 指向 rbfx 源码，构建 Urho3D。保留独立二进制目录和 D3D12。提前标记已有配置，防止其 Embree 将 profile 覆盖成 RelWithDebInfo |
| `CEE_ENABLE_GODOT` | `CEE_GODOT_ROOT` 指向已有 GDExtension 生成头和匹配 DLL 的 Godot 工程。读取 version.py 的主次版本，按后端搜索顺序复制 `godot.*` 或 `libgodot.*`。仅选中时加载 |
| `CEE_ENABLE_FILAMENT` | `CEE_FILAMENT_ROOT` 提供头，`CEE_FILAMENT_PREBUILT` 提供库、gltfio 生成头、matc、resgen。使用匹配配置的预编译 SDK，材质从本地 .mat 重新生成。Windows 目标显式链接 opengl32 和 shlwapi |
| `CEE_ENABLE_LUBAN` | `CEE_LUBAN_ROOT`、`CEE_LUBAN_PREBUILT` 和 `CEE_LUBAN_DILIGENT_ROOT` 指定源码、库和配套 DiligentCore 头。仅 `CeeLubanRuntime.dll` 链 Luban 库，选中时加载 |
| `CEE_ENABLE_DILIGENT` | 独立 D3D12 演示，与 rbfx 的同名 Diligent 目标互斥。可使用本地 `3rdParty/abseil-cpp` 与 `3rdParty/nvapi`。启用 rbfx 时沿用原策略关闭独立演示 |
| `CEE_ENABLE_TRACY` | 按需编译 `External/tracy/public/TracyClient.cpp`，采样默认关闭 |

VS 工程每个目标默认最多启动 6 个编译进程。内存紧张时可以配置 `-DCEE_MSVC_PARALLEL=3` 并使用 `--parallel 1`，避免同时构建两套大型框架。

本机预设引用 `I:/rbfx`、`I:/godot` 和 `I:/luban/build/windows-ninja`。没有变更这些引擎的源码。Filament 本机库和当前 `I:/filament` 头版本不同，沿用评审已定位的 d15885c49 头快照。本机 Luban 工作树 28f024c67872 已修改 AssetManager 和 Scene 等 API，而依赖库日期为 11 月 16 日。为兼容现有库，使用上次评审通过的 cd2ed21 公共头、其 EnTT 85c6bba0 及 bb821b7 的 DiligentCore 头快照。以上头文件、Filament 的第三方库、工具和生成头已转存到本项目 `3rdParty`，无需读取旧仓库。发布前应由相同提交重新构建配套 SDK。

第三方源码基线为 ADS `023ce95934fe`、Tracy `30997d5ca6bb`、DiligentEngine `f3efa990b180`、DiligentCore `b402aefa3638`。根目录保留 O3DE 许可文件。各第三方库与 Qt 的许可文件随相应源码或 SDK 保留。

### 旧版实测与限制

- `Scripts/check_no_atom.ps1` 检查宿主源码、声明、八个基本 VS 工程和可选 CeeLubanRuntime 的链接与工程引用、残留注册表、镜像及材质契约。默认缺少工程即失败。仅做源码检查可传 `-SourceOnly`。vendor 文件计数不能代替上游逐文件对比。
- `session` 覆盖七次非法会话操作和两次合法帧。`documents` 在独立桌面等待真实 Qt 主窗，检查五个框架 DLL 的加载位置、宿主根、Qt 样式、图标和材质 schema，复用 Prefab 拒绝无效写入、材质编辑、取消、保存和重开用例，最后正常关窗并核对会话计数。
- `Scripts/cee_smoke_portable.ps1` 单独复制宿主和必要 DLL，在带空格的目录中启动。上级放置无关的 engine.json 和 project.json，清空 SDK 搜索路径，强制使用部署的 Qt 平台插件，再执行文档测试。

| 验收项 | 12 月 21 日结果 | 证据和范围 |
| --- | --- | --- |
| 源码迁移 | 通过 | 五个框架目录对照 Git 清单，Tests 以外无漏拷文件。原 CEE 的 Code、Scripts、Assets、TestAssets 清单无缺项。逐个检查 Code 目录下的 qrc 引用。目录没有指向旧仓库的软链接或联接点 |
| 基础宿主 | 通过 | 新建 `build/windows`，实际编译五个本地框架 DLL、两个静态库、ADS 与 CEE。没有复制旧 AZ 构建结果，没有跳过工程引用。编译和重建记录在 `build.log`、`verify.log`、`deploy.log` |
| 静态守卫 | 通过 | `Scripts/check_no_atom.ps1` 对基础宿主、可选引擎工程执行。检查了 clean 的 8 个工程及 windows、native、engines 各 9 个工程。8 个材质纯虚方法和 7 个镜像纯虚方法通过检查 |
| CTest | 2/2 通过 | `session` 和 `documents`。首次文档用例通过但启动日志出现两条错误，定位到 ExcludeFileComponent 需要的 exclude.filetag。补齐资源后重测无 Trace::Error。见 `test.log` |
| 移动部署 | 通过 | `Scripts/cee_smoke_portable.ps1` 在新目录运行，加载的五个 AZ DLL 均来自该目录。真实窗口、文档断言与关闭成功。见 `portable.log` 和对应目录的 `documents.log` |
| 三个原生后端及 Tracy | 编译、链接和会话通过 | `build/windows` 增量构建。首次链接缺 WGL 和 PathIsRelativeA，修正后见 `native2.log`。CTest 再次 2/2 通过。移除可选动态库后，Null 搬迁测试再次通过。见 `native_test.log`、`native_portable.log` |
| Luban | 通过 | 原生场景往返和旧版样本、3 节点镜像、D3D12 首帧，最后一次 44 帧。无效参数、重复和冲突选项、缺失场景返回 2，失败启动后正常释放会话 |
| Godot | 通过，有警告 | 两个 Node3D 的样本镜像出两个实体，最后一次 90 帧。隔离桌面提示 Windows 通用控件初始化失败，未验收原生对话框 |
| Filament | 加载和会话通过，节点映射有限制 | OpenGL 加载 Box.glb 的带空格副本，2 节点，最后一次 561 帧。1 个根节点未匹配渲染实体，其视口编辑不会同步。独立脚本和联合脚本均已复测带空格的路径 |
| 干净配置 | 通过 | `build/clean` 和 `build/native` 均从本项目加载第三方包。clean 编译两项测试程序并运行 session。没有在这两个目录完整编译宿主 |
| rbfx、Godot、Luban、Filament、Tracy 组合 | 工程生成与指定源文件编译通过 | `build/engines` 保留 profile。用生成的 VS 工程分别编译 RbfxBackend.cpp、RbfxMaterialSource.cpp、CrossEngineEditorApplication.cpp，见 `engines_adapter.log`。另编译两个测试程序和 cee_filamat_resources，跑通会话测试。未全量链接 rbfx 或运行其场景 |
| 独立 Diligent 演示 | 工程生成与指定源文件编译通过 | `build/diligent` 离线配置，编译了 DiligentBackend、DiligentSceneRenderer 和 DiligentDebugRenderer，见 `diligent_objects.log`。没有链接或运行该演示 |

三个原生会话均启动和关闭各 1 次，违规次数均为 0。帧数是窗口打开期间的观察值，不用于衡量性能。见 `native_smoke.log` 和 `desktop/*.err`。在 VS x64 开发者 PowerShell 的项目根目录下可以重跑本机样本。样本位于被忽略的构建目录，Godot 使用临时创建的双节点场景，Filament 使用 `I:/filament/third_party/cgltf/fuzz/data/Box.glb` 的副本。

首个 `build/windows` 编译使用已有的第三方包缓存 `G:/o3de-packages/packages`。该缓存与旧引擎仓库分离。初次配置时 profile 优化参数为空，实测用于功能验证。后续干净配置的 profile 参数已经设置为 `/O2 /Ob2 /Zi /DNDEBUG`。`build/engines` 和 `build/diligent` 使用新项目的 `3rdParty/packages`，没有把缓存命中计为整套优化构建的实测。并行构建两套框架时可用虚拟内存不足，已停止第二套编译，改为在同一构建目录中按顺序验证。

独立桌面中 Qt 提示无法获取剪贴板，未验收剪贴板交互。日志里的 `Failed to save ... b.json` 是文档用例故意将目标替换为同名目录，确认写入失败能保留未保存状态。该用例随后会恢复路径并再次保存。以上测试不代表用户项目的内容保真或视觉一致性。
